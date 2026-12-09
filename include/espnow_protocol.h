#pragma once

#include <cstddef>
#include <cstdint>

#include "droid_store.h"
#include "droid_switcher.h"
#include "mac_address.h"

// Snips over ESP-NOW: the frames on the air and the checks on a droid's
// saved settings. The full description, for anyone writing a receiver, is
// docs/wireless-protocol.md. Pure; the radio itself is espnow_link.h.
//
// Every frame starts with a 4-byte header: 'S', 'N', the version, the
// frame type. Then:
//   Probe        (controller -> broadcast): nothing more.
//   Probe reply  (receiver -> broadcast): its WiFi channel, then its name
//                as 16 bytes, zero-padded.
//   Uplink       (controller -> droid): the uplink packet (packet.h).
//   Downlink     (droid -> controller): the downlink packet (packet.h).
namespace EspNowProtocol {

constexpr uint8_t kMagic0 = 'S';
constexpr uint8_t kMagic1 = 'N';
constexpr uint8_t kVersion = 1;
constexpr size_t kHeaderSize = 4;
constexpr size_t kNameLength = 16;
constexpr size_t kProbeReplySize = kHeaderSize + 1 + kNameLength;
// ESP-NOW's own limit on one frame's data.
constexpr size_t kMaxFrameSize = 250;

constexpr uint8_t kMinChannel = 1;
constexpr uint8_t kMaxChannel = 13;

enum class FrameType : uint8_t {
  kProbe = 0x01,
  kProbeReply = 0x02,
  kUplink = 0x10,
  kDownlink = 0x11,
};

bool isValidChannel(int channel);

// Each returns the frame's length, or 0 if out can't hold it.
size_t encodeProbe(uint8_t *out, size_t capacity);
size_t encodeProbeReply(uint8_t channel, const char *name, uint8_t *out,
                        size_t capacity);
size_t encodeData(FrameType type, const uint8_t *payload, size_t length,
                  uint8_t *out, size_t capacity);

// The frame's type, or false if it isn't a Snips frame of this version.
bool frameType(const uint8_t *frame, size_t length, FrameType *outType);

// A probe reply's channel and name (null-terminated, outName needs
// kNameLength + 1 bytes). False if it isn't a well-formed reply or its
// channel isn't 1-13.
bool decodeProbeReply(const uint8_t *frame, size_t length,
                      uint8_t *outChannel, char *outName);

// Points at the payload after the header of an uplink or downlink frame
// of the expected type. False otherwise.
bool decodeData(const uint8_t *frame, size_t length, FrameType expected,
                const uint8_t **outPayload, size_t *outLength);

// What the radio needs to reach a droid.
struct Peer {
  uint8_t mac[MacAddress::kBytes] = {};
  uint8_t channel = 0;
  bool encrypted = false;
  // ESP-NOW's per-peer key (LMK): the droid's 128-bit link key, the same
  // 16 bytes the XBee uses as KY (link_key.h).
  uint8_t key[16] = {};
};

// Checks a saved ESP-NOW droid and fills in peer. kInvalidAddress for a
// MAC that isn't 12 hex digits of a single device or a channel outside
// 1-13; kInvalidLinkKey for an encrypted droid without a usable key.
DroidSwitchResult peerFor(const DroidEntry &droid, Peer *peer);

}  // namespace EspNowProtocol
