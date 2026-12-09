#include "espnow_protocol.h"

#include <cstring>

#include "link_key.h"

namespace {
void writeHeader(EspNowProtocol::FrameType type, uint8_t *out) {
  out[0] = EspNowProtocol::kMagic0;
  out[1] = EspNowProtocol::kMagic1;
  out[2] = EspNowProtocol::kVersion;
  out[3] = static_cast<uint8_t>(type);
}

// For LinkKey::normalize()'s output, which is only 0-9 and A-F.
uint8_t hexDigitValue(char c) {
  return static_cast<uint8_t>(c <= '9' ? c - '0' : c - 'A' + 10);
}
}  // namespace

bool EspNowProtocol::isValidChannel(int channel) {
  return channel >= kMinChannel && channel <= kMaxChannel;
}

size_t EspNowProtocol::encodeProbe(uint8_t *out, size_t capacity) {
  if (out == nullptr || capacity < kHeaderSize) return 0;
  writeHeader(FrameType::kProbe, out);
  return kHeaderSize;
}

size_t EspNowProtocol::encodeProbeReply(uint8_t channel, const char *name,
                                        uint8_t *out, size_t capacity) {
  if (out == nullptr || capacity < kProbeReplySize) return 0;
  writeHeader(FrameType::kProbeReply, out);
  out[kHeaderSize] = channel;
  uint8_t *nameField = out + kHeaderSize + 1;
  std::memset(nameField, 0, kNameLength);
  for (size_t i = 0; name != nullptr && i < kNameLength && name[i] != '\0';
       ++i) {
    nameField[i] = static_cast<uint8_t>(name[i]);
  }
  return kProbeReplySize;
}

size_t EspNowProtocol::encodeData(FrameType type, const uint8_t *payload,
                                  size_t length, uint8_t *out,
                                  size_t capacity) {
  const size_t total = kHeaderSize + length;
  if (out == nullptr || total > capacity || total > kMaxFrameSize) return 0;
  if (length > 0 && payload == nullptr) return 0;
  writeHeader(type, out);
  if (length > 0) std::memcpy(out + kHeaderSize, payload, length);
  return total;
}

bool EspNowProtocol::frameType(const uint8_t *frame, size_t length,
                               FrameType *outType) {
  if (frame == nullptr || length < kHeaderSize) return false;
  if (frame[0] != kMagic0 || frame[1] != kMagic1 || frame[2] != kVersion) {
    return false;
  }
  *outType = static_cast<FrameType>(frame[3]);
  return true;
}

bool EspNowProtocol::decodeProbeReply(const uint8_t *frame, size_t length,
                                      uint8_t *outChannel, char *outName) {
  FrameType type;
  if (!frameType(frame, length, &type) || type != FrameType::kProbeReply ||
      length < kProbeReplySize) {
    return false;
  }
  const uint8_t channel = frame[kHeaderSize];
  if (!isValidChannel(channel)) return false;
  *outChannel = channel;
  const uint8_t *nameField = frame + kHeaderSize + 1;
  size_t i = 0;
  for (; i < kNameLength && nameField[i] != 0; ++i) {
    outName[i] = static_cast<char>(nameField[i]);
  }
  outName[i] = '\0';
  return true;
}

bool EspNowProtocol::decodeData(const uint8_t *frame, size_t length,
                                FrameType expected,
                                const uint8_t **outPayload,
                                size_t *outLength) {
  FrameType type;
  if (!frameType(frame, length, &type) || type != expected) return false;
  *outPayload = frame + kHeaderSize;
  *outLength = length - kHeaderSize;
  return true;
}

DroidSwitchResult EspNowProtocol::peerFor(const DroidEntry &droid,
                                          Peer *peer) {
  Peer result;
  if (!MacAddress::parse(droid.address, result.mac) ||
      !MacAddress::isUnicast(result.mac) || !isValidChannel(droid.channel)) {
    return DroidSwitchResult::kInvalidAddress;
  }
  result.channel = droid.channel;
  result.encrypted = droid.encrypted;
  if (droid.encrypted) {
    char fullKey[LinkKey::kHexLength + 1];
    if (!LinkKey::normalize(droid.linkKey, fullKey)) {
      return DroidSwitchResult::kInvalidLinkKey;
    }
    for (size_t i = 0; i < sizeof(result.key); ++i) {
      result.key[i] = static_cast<uint8_t>(hexDigitValue(fullKey[2 * i]) * 16 +
                                           hexDigitValue(fullKey[2 * i + 1]));
    }
  }
  *peer = result;
  return DroidSwitchResult::kSuccess;
}
