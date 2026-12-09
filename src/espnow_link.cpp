#include "espnow_link.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#include <cstring>

#include "mac_address.h"

// The ESP-NOW callbacks run in the WiFi task, not loop(): they only copy
// into the slots below, under a spinlock, and loop() picks them up
// (poll(), update()). There's one EspNowLink, so the slots are file-wide.
namespace {
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

const uint8_t kBroadcast[MacAddress::kBytes] = {0xFF, 0xFF, 0xFF,
                                                0xFF, 0xFF, 0xFF};

// The droid's MAC, for filtering received frames.
uint8_t peerMac[MacAddress::kBytes] = {};
bool peerSet = false;

// The newest downlink only: an older one waiting behind it is stale.
uint8_t downlink[Packet::kDownlinkEncodedSize] = {};
uint16_t downlinkLength = 0;
bool downlinkWaiting = false;

// Probe replies since the last update().
struct Reply {
  uint8_t mac[MacAddress::kBytes];
  uint8_t channel;
  char name[EspNowProtocol::kNameLength + 1];
};
constexpr int kMaxReplies = 8;
Reply replies[kMaxReplies];
int replyCount = 0;

// From the 802.11 header of the droid's last frame (promiscuous mode).
int lastRssi = 0;
unsigned long lastRssiMs = 0;
bool rssiSeen = false;
constexpr unsigned long kRssiFreshMs = 2000;

unsigned sendFailures = 0;

void onReceive(const uint8_t *mac, const uint8_t *data, int length) {
  if (length <= 0) return;
  const size_t size = static_cast<size_t>(length);
  EspNowProtocol::FrameType type;
  if (!EspNowProtocol::frameType(data, size, &type)) return;

  if (type == EspNowProtocol::FrameType::kProbeReply) {
    Reply reply;
    if (!EspNowProtocol::decodeProbeReply(data, size, &reply.channel,
                                          reply.name)) {
      return;
    }
    std::memcpy(reply.mac, mac, MacAddress::kBytes);
    portENTER_CRITICAL(&lock);
    if (replyCount < kMaxReplies) replies[replyCount++] = reply;
    portEXIT_CRITICAL(&lock);
    return;
  }

  const uint8_t *payload = nullptr;
  size_t payloadLength = 0;
  if (!EspNowProtocol::decodeData(data, size,
                                  EspNowProtocol::FrameType::kDownlink,
                                  &payload, &payloadLength)) {
    return;
  }
  if (payloadLength > sizeof(downlink)) payloadLength = sizeof(downlink);
  portENTER_CRITICAL(&lock);
  if (peerSet && std::memcmp(mac, peerMac, MacAddress::kBytes) == 0) {
    std::memcpy(downlink, payload, payloadLength);
    downlinkLength = static_cast<uint16_t>(payloadLength);
    downlinkWaiting = true;
  }
  portEXIT_CRITICAL(&lock);
}

void onSent(const uint8_t *, esp_now_send_status_t status) {
  if (status != ESP_NOW_SEND_SUCCESS) {
    portENTER_CRITICAL(&lock);
    ++sendFailures;
    portEXIT_CRITICAL(&lock);
  }
}

// ESP-NOW frames are 802.11 action (management) frames; the sender's MAC
// is the header's second address, 10 bytes in.
void onPromiscuous(void *buffer, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT) return;
  const auto *packet = static_cast<const wifi_promiscuous_pkt_t *>(buffer);
  if (packet->rx_ctrl.sig_len < 16) return;
  const uint8_t *sender = packet->payload + 10;
  portENTER_CRITICAL(&lock);
  if (peerSet && std::memcmp(sender, peerMac, MacAddress::kBytes) == 0) {
    lastRssi = packet->rx_ctrl.rssi;
    lastRssiMs = millis();
    rssiSeen = true;
  }
  portEXIT_CRITICAL(&lock);
}
}  // namespace

bool EspNowLink::startRadio() {
  if (radioOn_) return true;
  WiFi.mode(WIFI_STA);
  // Power save would sleep the receiver between beacons, which ESP-NOW
  // without an access point never gets: frames would just be missed.
  esp_wifi_set_ps(WIFI_PS_NONE);
  if (esp_now_init() != ESP_OK) {
    WiFi.mode(WIFI_OFF);
    return false;
  }
  esp_now_register_recv_cb(&onReceive);
  esp_now_register_send_cb(&onSent);
  wifi_promiscuous_filter_t filter = {};
  filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;
  esp_wifi_set_promiscuous_filter(&filter);
  esp_wifi_set_promiscuous_rx_cb(&onPromiscuous);
  esp_wifi_set_promiscuous(true);
  radioOn_ = true;
  if (peerValid_) {
    tune(peer_.channel);
    addPeer();
  }
  return true;
}

void EspNowLink::stopRadio() {
  if (!radioOn_) return;
  esp_wifi_set_promiscuous(false);
  esp_now_deinit();
  WiFi.mode(WIFI_OFF);
  radioOn_ = false;
}

void EspNowLink::tune(uint8_t channel) {
  esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
}

bool EspNowLink::addPeer() {
  if (esp_now_is_peer_exist(peer_.mac)) esp_now_del_peer(peer_.mac);
  esp_now_peer_info_t info = {};
  std::memcpy(info.peer_addr, peer_.mac, MacAddress::kBytes);
  info.channel = peer_.channel;
  info.ifidx = WIFI_IF_STA;
  info.encrypt = peer_.encrypted;
  if (peer_.encrypted) std::memcpy(info.lmk, peer_.key, sizeof(info.lmk));
  return esp_now_add_peer(&info) == ESP_OK;
}

DroidSwitchResult EspNowLink::connect(const DroidEntry &droid) {
  EspNowProtocol::Peer peer;
  const DroidSwitchResult checked = EspNowProtocol::peerFor(droid, &peer);
  if (checked != DroidSwitchResult::kSuccess) return checked;

  // A different droid's peer entry goes first.
  if (radioOn_ && peerValid_ && esp_now_is_peer_exist(peer_.mac)) {
    esp_now_del_peer(peer_.mac);
  }
  peer_ = peer;
  peerValid_ = true;
  portENTER_CRITICAL(&lock);
  std::memcpy(peerMac, peer_.mac, MacAddress::kBytes);
  peerSet = true;
  downlinkWaiting = false;
  rssiSeen = false;
  portEXIT_CRITICAL(&lock);

  if (!startRadio()) return DroidSwitchResult::kRadioFailed;
  tune(peer_.channel);
  return addPeer() ? DroidSwitchResult::kSuccess
                   : DroidSwitchResult::kRadioFailed;
}

void EspNowLink::setEnabled(bool enabled) {
  if (enabled == enabled_) return;
  enabled_ = enabled;
  if (enabled_) {
    startRadio();
  } else if (!scan_.scanning()) {
    stopRadio();
  }
}

void EspNowLink::forget() {
  if (radioOn_ && peerValid_ && esp_now_is_peer_exist(peer_.mac)) {
    esp_now_del_peer(peer_.mac);
  }
  peerValid_ = false;
  portENTER_CRITICAL(&lock);
  peerSet = false;
  downlinkWaiting = false;
  portEXIT_CRITICAL(&lock);
}

void EspNowLink::send(const uint8_t *payload, uint16_t length, bool) {
  if (!radioOn_ || !peerValid_ || scan_.scanning()) return;
  uint8_t frame[EspNowProtocol::kMaxFrameSize];
  const size_t frameLength = EspNowProtocol::encodeData(
      EspNowProtocol::FrameType::kUplink, payload, length, frame,
      sizeof(frame));
  if (frameLength > 0) esp_now_send(peer_.mac, frame, frameLength);
}

bool EspNowLink::poll(uint8_t *out, uint16_t capacity, uint16_t *outLength) {
  bool got = false;
  portENTER_CRITICAL(&lock);
  if (downlinkWaiting && downlinkLength <= capacity) {
    std::memcpy(out, downlink, downlinkLength);
    *outLength = downlinkLength;
    got = true;
  }
  downlinkWaiting = false;
  portEXIT_CRITICAL(&lock);
  return got;
}

bool EspNowLink::signalDbm(int *outDbm) {
  bool fresh = false;
  portENTER_CRITICAL(&lock);
  if (rssiSeen && millis() - lastRssiMs < kRssiFreshMs) {
    *outDbm = lastRssi;
    fresh = true;
  }
  portEXIT_CRITICAL(&lock);
  return fresh;
}

LinkStats EspNowLink::takeStats() {
  LinkStats stats;
  portENTER_CRITICAL(&lock);
  stats.failed = sendFailures;
  sendFailures = 0;
  portEXIT_CRITICAL(&lock);
  return stats;
}

void EspNowLink::startScan() {
  results_.clear();
  portENTER_CRITICAL(&lock);
  replyCount = 0;
  portEXIT_CRITICAL(&lock);
  if (!startRadio()) return;  // nothing found, says the screen
  if (!esp_now_is_peer_exist(kBroadcast)) {
    esp_now_peer_info_t info = {};
    std::memcpy(info.peer_addr, kBroadcast, MacAddress::kBytes);
    info.channel = 0;  // whatever channel the radio is on
    info.ifidx = WIFI_IF_STA;
    esp_now_add_peer(&info);
  }
  scan_.start(millis());
  wasScanning_ = true;
}

void EspNowLink::stopScan() {
  scan_.stop();
  endScanRadio();
}

void EspNowLink::endScanRadio() {
  if (!wasScanning_) return;
  wasScanning_ = false;
  if (!radioOn_) return;
  if (esp_now_is_peer_exist(kBroadcast)) esp_now_del_peer(kBroadcast);
  if (!enabled_) {
    stopRadio();
  } else if (peerValid_) {
    tune(peer_.channel);
  }
}

void EspNowLink::update(unsigned long nowMs) {
  if (!wasScanning_) return;

  Reply pending[kMaxReplies];
  int pendingCount = 0;
  portENTER_CRITICAL(&lock);
  pendingCount = replyCount;
  std::memcpy(pending, replies, sizeof(Reply) * pendingCount);
  replyCount = 0;
  portEXIT_CRITICAL(&lock);
  for (int i = 0; i < pendingCount; ++i) {
    char address[MacAddress::kHexLength + 1];
    MacAddress::format(pending[i].mac, address);
    results_.add(pending[i].name, address, pending[i].channel);
  }

  const uint8_t channel = scan_.update(nowMs);
  if (channel != 0) {
    tune(channel);
    uint8_t probe[EspNowProtocol::kHeaderSize];
    const size_t length = EspNowProtocol::encodeProbe(probe, sizeof(probe));
    esp_now_send(kBroadcast, probe, length);
  }
  if (!scan_.scanning()) endScanRadio();
}
