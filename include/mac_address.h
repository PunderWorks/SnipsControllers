#pragma once

#include <cstddef>
#include <cstdint>

// A 48-bit radio address (WiFi/ESP-NOW MAC, Bluetooth device address) as
// six bytes or as 12 hex digits with no separators, the way droid entries
// store it (droid_store.h).
namespace MacAddress {

constexpr size_t kBytes = 6;
constexpr size_t kHexLength = 12;

// Exactly 12 hex digits, either case. False (out untouched) otherwise.
bool parse(const char *hex, uint8_t out[kBytes]);

// 12 upper-case hex digits and a terminator into out (13 bytes).
void format(const uint8_t mac[kBytes], char out[kHexLength + 1]);

// A single device's address: not all zeros, and not a group (broadcast or
// multicast, the low bit of the first byte set).
bool isUnicast(const uint8_t mac[kBytes]);

}  // namespace MacAddress
