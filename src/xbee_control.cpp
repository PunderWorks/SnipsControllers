#include "xbee_control.h"

#include <Arduino.h>

namespace {
unsigned long clockMs() { return millis(); }
void idle() { yield(); }
}  // namespace

XbeeControl::XbeeControl() : api_(&link_, clockMs, idle) {}

bool XbeeControl::logged(bool ok) {
  if (!ok) {
    char text[40];
    api_.describeLastFailure(text, sizeof(text));
    if (text[0] != '\0') Serial.printf("XBee %s\n", text);
  }
  return ok;
}

namespace {

int hexNibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// Parses exactly byteCount*2 hex characters from hex into outBytes.
// Returns false (leaving outBytes untouched) on any non-hex character or
// a string shorter than expected.
bool hexStringToBytes(const char *hex, uint8_t *outBytes, size_t byteCount) {
  for (size_t i = 0; i < byteCount; i++) {
    const int hi = hexNibble(hex[i * 2]);
    const int lo = hi >= 0 ? hexNibble(hex[i * 2 + 1]) : -1;
    if (hi < 0 || lo < 0) return false;
    outBytes[i] = static_cast<uint8_t>((hi << 4) | lo);
  }
  return true;
}

void bytesToHexString(const uint8_t *bytes, size_t byteCount, char *outHex) {
  constexpr char kDigits[] = "0123456789ABCDEF";
  for (size_t i = 0; i < byteCount; i++) {
    outHex[i * 2] = kDigits[bytes[i] >> 4];
    outHex[i * 2 + 1] = kDigits[bytes[i] & 0x0F];
  }
  outHex[byteCount * 2] = '\0';
}

}  // namespace

bool XbeeControl::leaveNetwork() {
  // "NR0": local network reset — forces the module to leave its current
  // network and search again per its (about-to-change) ID setting.
  uint8_t value[] = {0};
  return logged(
      api_.sendAtCommand("NR", value, sizeof(value), nullptr, 0, nullptr));
}

bool XbeeControl::setEncryption(bool enabled, const char *linkKeyHex) {
  // "EE": Zigbee encryption on/off. "KY": the 128-bit link key, which
  // must match the droid's coordinator (write-only on the module). The
  // network key itself comes from the coordinator during the join.
  const uint8_t ee[] = {static_cast<uint8_t>(enabled ? 1 : 0)};
  if (!logged(api_.sendAtCommand("EE", ee, sizeof(ee), nullptr, 0, nullptr))) {
    return false;
  }
  if (!enabled) return true;
  uint8_t key[16];
  if (!hexStringToBytes(linkKeyHex, key, sizeof(key))) return false;
  return logged(
      api_.sendAtCommand("KY", key, sizeof(key), nullptr, 0, nullptr));
}

bool XbeeControl::setPanId(const char *panId) {
  uint8_t panIdBytes[8];
  if (!hexStringToBytes(panId, panIdBytes, sizeof(panIdBytes))) {
    return false;
  }
  if (!logged(api_.sendAtCommand("ID", panIdBytes, sizeof(panIdBytes),
                                 nullptr, 0, nullptr))) {
    return false;
  }
  // "WR": commit to the module's own flash. Once written, the module
  // remembers this PAN ID across power cycles on its own — nothing needs
  // to re-apply it at boot, and it never changes again until this method
  // is called again for a different droid.
  return logged(api_.sendAtCommand("WR", nullptr, 0, nullptr, 0, nullptr));
}

bool XbeeControl::rejoinNetwork() {
  // "AC": apply pending parameter changes now, triggering the module to
  // act on the new ID and (re)associate rather than waiting for its next
  // natural re-read of that setting.
  return logged(api_.sendAtCommand("AC", nullptr, 0, nullptr, 0, nullptr));
}

bool XbeeControl::queryByteParameter(const char *command,
                                     uint8_t *outValue) {
  uint8_t value[1];
  uint8_t valueLength = 0;
  if (!api_.sendAtCommand(command, nullptr, 0, value, sizeof(value),
                          &valueLength) ||
      valueLength != sizeof(value)) {
    return false;
  }
  *outValue = value[0];
  return true;
}

bool XbeeControl::writeByteParameter(const char *command, uint8_t value) {
  return api_.sendAtCommand(command, &value, sizeof(value), nullptr, 0,
                            nullptr);
}

bool XbeeControl::commitAndApply() {
  // "WR" so the settings survive power cycles, "AC" so they take effect
  // now.
  return api_.sendAtCommand("WR", nullptr, 0, nullptr, 0, nullptr) &&
         api_.sendAtCommand("AC", nullptr, 0, nullptr, 0, nullptr);
}

bool XbeeControl::querySerialLow(char *outHex, size_t outHexCapacity) {
  if (outHexCapacity < 9) {
    return false;  // 8 hex chars + null
  }
  uint8_t value[4];
  uint8_t valueLength = 0;
  if (!api_.sendAtCommand("SL", nullptr, 0, value, sizeof(value),
                          &valueLength) ||
      valueLength != sizeof(value)) {
    return false;
  }
  bytesToHexString(value, sizeof(value), outHex);
  return true;
}

bool XbeeControl::queryPanId(char *outHex, size_t outHexCapacity) {
  if (outHexCapacity < 17) {
    return false;  // 16 hex chars + null
  }
  uint8_t value[8];
  uint8_t valueLength = 0;
  if (!api_.sendAtCommand("ID", nullptr, 0, value, sizeof(value),
                          &valueLength) ||
      valueLength != sizeof(value)) {
    return false;
  }
  bytesToHexString(value, sizeof(value), outHex);
  return true;
}

bool XbeeControl::queryRaw(const char *command, uint8_t *outValue,
                           uint8_t capacity, uint8_t *outLength,
                           unsigned long timeoutMs) {
  return api_.sendAtCommand(command, nullptr, 0, outValue, capacity,
                            outLength, timeoutMs);
}

bool XbeeControl::queryLocalRssiDbm(int *outDbm) {
  uint8_t value[1];
  uint8_t valueLength = 0;
  // A local reply takes about a millisecond. This runs once a second in
  // loop(), which sends nothing while it waits, so don't wait long.
  constexpr unsigned long kRssiTimeoutMs = 30;
  if (!api_.sendAtCommand("DB", nullptr, 0, value, sizeof(value),
                          &valueLength, kRssiTimeoutMs) ||
      valueLength != sizeof(value)) {
    return false;
  }
  *outDbm = -static_cast<int>(value[0]);
  return true;
}
