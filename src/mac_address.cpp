#include "mac_address.h"

#include <cstdio>

namespace {
int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}
}  // namespace

bool MacAddress::parse(const char *hex, uint8_t out[kBytes]) {
  if (hex == nullptr) return false;
  uint8_t bytes[kBytes];
  for (size_t i = 0; i < kBytes; ++i) {
    const int high = hexValue(hex[2 * i]);
    if (high < 0) return false;
    const int low = hexValue(hex[2 * i + 1]);
    if (low < 0) return false;
    bytes[i] = static_cast<uint8_t>(high * 16 + low);
  }
  if (hex[kHexLength] != '\0') return false;
  for (size_t i = 0; i < kBytes; ++i) out[i] = bytes[i];
  return true;
}

void MacAddress::format(const uint8_t mac[kBytes], char out[kHexLength + 1]) {
  for (size_t i = 0; i < kBytes; ++i) {
    std::snprintf(out + 2 * i, 3, "%02X", mac[i]);
  }
}

bool MacAddress::isUnicast(const uint8_t mac[kBytes]) {
  if ((mac[0] & 0x01) != 0) return false;
  for (size_t i = 0; i < kBytes; ++i) {
    if (mac[i] != 0) return true;
  }
  return false;
}
