#include "ble_link.h"

#include <Arduino.h>
#include <NimBLEDevice.h>

#include <cstring>

#include "packet.h"

// NimBLE's callbacks run in its host task, not loop(): they only copy into
// the slots below, under a spinlock, and update()/poll() pick them up.
// There's one BleLink, so the slots are file-wide.
namespace {
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

// The newest downlink only: an older one waiting behind it is stale.
uint8_t downlink[Packet::kDownlinkEncodedSize] = {};
uint16_t downlinkLength = 0;
bool downlinkWaiting = false;

bool connectedEvent = false;
bool connectFailedEvent = false;
bool disconnectedEvent = false;

// Receivers heard since the last update(), address in display order.
struct Found {
  char address[MacAddress::kHexLength + 1];
  uint8_t type;
  char name[DroidEntry::kMaxNameLength + 1];
};
constexpr int kMaxFound = 8;
Found found[kMaxFound];
int foundCount = 0;
bool scanEnded = false;

// How long one Find Droid scan listens.
constexpr uint32_t kScanMs = 4000;
// How long one connection attempt waits before giving up.
constexpr uint32_t kConnectTimeoutMs = 4000;

void onNotify(NimBLERemoteCharacteristic *, uint8_t *data, size_t length,
              bool) {
  if (length > sizeof(downlink)) length = sizeof(downlink);
  portENTER_CRITICAL(&lock);
  std::memcpy(downlink, data, length);
  downlinkLength = static_cast<uint16_t>(length);
  downlinkWaiting = true;
  portEXIT_CRITICAL(&lock);
}

class ClientEvents : public NimBLEClientCallbacks {
  void onConnect(NimBLEClient *) override {
    portENTER_CRITICAL(&lock);
    connectedEvent = true;
    portEXIT_CRITICAL(&lock);
  }
  void onConnectFail(NimBLEClient *, int) override {
    portENTER_CRITICAL(&lock);
    connectFailedEvent = true;
    portEXIT_CRITICAL(&lock);
  }
  void onDisconnect(NimBLEClient *, int) override {
    portENTER_CRITICAL(&lock);
    disconnectedEvent = true;
    portEXIT_CRITICAL(&lock);
  }
};
ClientEvents clientEvents;

class ScanEvents : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *device) override {
    if (!device->isAdvertisingService(
            NimBLEUUID(BleProtocol::kServiceUuid))) {
      return;
    }
    Found entry = {};
    BleProtocol::formatWireAddress(device->getAddress().getVal(),
                                   entry.address);
    entry.type = device->getAddress().getType();
    const std::string name = device->getName();
    std::strncpy(entry.name, name.c_str(), DroidEntry::kMaxNameLength);
    portENTER_CRITICAL(&lock);
    if (foundCount < kMaxFound) found[foundCount++] = entry;
    portEXIT_CRITICAL(&lock);
  }
  void onScanEnd(const NimBLEScanResults &, int) override {
    portENTER_CRITICAL(&lock);
    scanEnded = true;
    portEXIT_CRITICAL(&lock);
  }
};
ScanEvents scanEvents;
}  // namespace

bool BleLink::startStack() {
  if (client_ != nullptr) return true;
  if (!NimBLEDevice::isInitialized() && !NimBLEDevice::init("")) return false;
  NimBLEDevice::setMTU(BleProtocol::kRequestedMtu);
  client_ = NimBLEDevice::createClient();
  if (client_ == nullptr) return false;
  client_->setClientCallbacks(&clientEvents, /*deleteCallbacks=*/false);
  client_->setConnectTimeout(kConnectTimeoutMs);
  state_ = State::kIdle;
  reconnect_.reset();
  return true;
}

// deinit(true) frees the client too.
void BleLink::stopStack() {
  if (client_ == nullptr) return;
  dropConnection();
  NimBLEDevice::deinit(/*clearAll=*/true);
  client_ = nullptr;
  portENTER_CRITICAL(&lock);
  connectedEvent = connectFailedEvent = disconnectedEvent = false;
  portEXIT_CRITICAL(&lock);
}

void BleLink::dropConnection() {
  uplink_ = nullptr;
  if (client_ == nullptr) return;
  if (state_ == State::kConnecting) client_->cancelConnect();
  if (client_->isConnected()) client_->disconnect();
  state_ = State::kIdle;
}

DroidSwitchResult BleLink::connect(const DroidEntry &droid) {
  BleProtocol::Peer peer;
  const DroidSwitchResult checked = BleProtocol::peerFor(droid, &peer);
  if (checked != DroidSwitchResult::kSuccess) return checked;
  if (!startStack()) return DroidSwitchResult::kRadioFailed;
  dropConnection();  // any other droid
  peer_ = peer;
  peerValid_ = true;
  reconnect_.reset();
  portENTER_CRITICAL(&lock);
  downlinkWaiting = false;
  portEXIT_CRITICAL(&lock);
  return DroidSwitchResult::kSuccess;
}

void BleLink::setEnabled(bool enabled) {
  if (enabled == enabled_) return;
  enabled_ = enabled;
  if (enabled_) {
    startStack();
  } else if (!scanning_) {
    stopStack();
  } else {
    dropConnection();
  }
}

void BleLink::forget() {
  dropConnection();
  peerValid_ = false;
}

bool BleLink::setUpConnection() {
  NimBLERemoteService *service =
      client_->getService(NimBLEUUID(BleProtocol::kServiceUuid));
  NimBLERemoteCharacteristic *up =
      service != nullptr
          ? service->getCharacteristic(NimBLEUUID(BleProtocol::kUplinkUuid))
          : nullptr;
  NimBLERemoteCharacteristic *down =
      service != nullptr
          ? service->getCharacteristic(NimBLEUUID(BleProtocol::kDownlinkUuid))
          : nullptr;
  if (up == nullptr || down == nullptr || !down->canNotify() ||
      !down->subscribe(/*notifications=*/true, onNotify)) {
    client_->disconnect();
    return false;
  }
  uplink_ = up;
  return true;
}

void BleLink::update(unsigned long nowMs) {
  bool connected, failed, disconnected, ended;
  Found pending[kMaxFound];
  int pendingCount;
  portENTER_CRITICAL(&lock);
  connected = connectedEvent;
  failed = connectFailedEvent;
  disconnected = disconnectedEvent;
  connectedEvent = connectFailedEvent = disconnectedEvent = false;
  ended = scanEnded;
  scanEnded = false;
  pendingCount = foundCount;
  std::memcpy(pending, found, sizeof(Found) * pendingCount);
  foundCount = 0;
  portEXIT_CRITICAL(&lock);

  for (int i = 0; i < pendingCount; ++i) {
    results_.add(pending[i].name, pending[i].address, /*channel=*/0,
                 pending[i].type);
  }
  if (ended && scanning_) {
    scanning_ = false;
    if (!enabled_) stopStack();
  }
  if (client_ == nullptr) return;

  if (connected && state_ == State::kConnecting) {
    // Service discovery waits on the droid: a few hundred ms, once per
    // connection.
    if (setUpConnection()) {
      state_ = State::kReady;
      reconnect_.onConnected();
    } else {
      state_ = State::kIdle;
      reconnect_.onFailed(nowMs);
    }
  }
  if (failed && state_ == State::kConnecting) {
    state_ = State::kIdle;
    reconnect_.onFailed(nowMs);
  }
  if (disconnected) {
    uplink_ = nullptr;
    if (state_ == State::kReady) reconnect_.onDisconnected(nowMs);
    state_ = State::kIdle;
  }

  // A scan and a connection attempt can't share the radio; the scan wins
  // (it's what the user is looking at).
  if (enabled_ && peerValid_ && !scanning_ && state_ == State::kIdle &&
      reconnect_.due(nowMs)) {
    const NimBLEAddress address(peer_.address, peer_.addressType);
    if (client_->connect(address, /*deleteAttributes=*/true,
                         /*asyncConnect=*/true, /*exchangeMTU=*/true)) {
      state_ = State::kConnecting;
    } else {
      reconnect_.onFailed(nowMs);
    }
  }
}

void BleLink::send(const uint8_t *payload, uint16_t length, bool) {
  if (state_ != State::kReady || uplink_ == nullptr) return;
  uplink_->writeValue(payload, length, /*response=*/false);
}

bool BleLink::poll(uint8_t *out, uint16_t capacity, uint16_t *outLength) {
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

bool BleLink::signalDbm(int *outDbm) {
  if (state_ != State::kReady) return false;
  const int rssi = client_->getRssi();
  if (rssi == 0) return false;  // NimBLE's "couldn't read it"
  *outDbm = rssi;
  return true;
}

void BleLink::startScan() {
  results_.clear();
  portENTER_CRITICAL(&lock);
  foundCount = 0;
  scanEnded = false;
  portEXIT_CRITICAL(&lock);
  if (!startStack()) return;  // nothing found, says the screen
  if (state_ == State::kConnecting) {
    client_->cancelConnect();
    state_ = State::kIdle;
  }
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanEvents, /*wantDuplicates=*/false);
  // Active, so names sent in the scan response come in too.
  scan->setActiveScan(true);
  scanning_ = scan->start(kScanMs, /*isContinue=*/false, /*restart=*/true);
  if (!scanning_ && !enabled_) stopStack();
}

void BleLink::stopScan() {
  if (!scanning_) return;
  scanning_ = false;
  if (client_ != nullptr) NimBLEDevice::getScan()->stop();
  if (!enabled_) stopStack();
}
