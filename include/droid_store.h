#pragma once

#include <cstddef>
#include <cstdint>

#include "link_key.h"
#include "pan_id.h"

// How the controller reaches a droid. Only one is in use at a time (see
// droid_link.h). Stored by number, so append new ones at the end.
enum class DroidLinkType : uint8_t {
  kXbee = 0,
  kEspNow,
  kBluetooth,  // Bluetooth Low Energy, the ESP32's own radio
  kCount,
};

// "XBee", "ESP-NOW", "Bluetooth", for the menu.
const char *droidLinkTypeName(DroidLinkType type);

// Pure in-memory droid list (name, connection and encryption settings), the data a user builds
// up via the Manage Droids menu screen. Knows nothing about persistence —
// see droid_persistence.h for the thin NVS adapter that saves/restores it.
struct DroidEntry {
  static constexpr size_t kMaxNameLength = 16;
  static constexpr size_t kMaxPanIdLength = PanId::kHexLength;

  static constexpr size_t kMaxLinkKeyLength = LinkKey::kHexLength;
  // A 48-bit radio address as 12 hex digits, no separators (see
  // mac_address.h).
  static constexpr size_t kMaxAddressLength = 12;

  char name[kMaxNameLength + 1] = {};
  DroidLinkType linkType = DroidLinkType::kXbee;
  // XBee: the droid's network.
  char panId[kMaxPanIdLength + 1] = {};
  // ESP-NOW: the droid's MAC address and WiFi channel (1-13), found by a
  // scan.
  char address[kMaxAddressLength + 1] = {};
  uint8_t channel = 0;
  // Bluetooth: the droid's device address and its type (0 public, 1
  // random), found by a scan. Separate from ESP-NOW's address, so
  // switching between the two keeps both.
  char bleAddress[kMaxAddressLength + 1] = {};
  uint8_t bleAddressType = 0;
  // Encryption: Zigbee EE/KY on the XBee, the peer key (LMK) on
  // ESP-NOW. The key is kept even while encryption is off, so turning it
  // back on doesn't need it typed again.
  bool encrypted = false;
  char linkKey[kMaxLinkKeyLength + 1] = {};
};

class DroidStore {
 public:
  static constexpr size_t kMaxDroids = 8;

  size_t count() const { return count_; }

  // Bounds-checked; returns a reference to a shared empty entry for an
  // out-of-range index rather than a null/dangling reference.
  const DroidEntry &at(size_t index) const;

  // Returns false (no-op) if already at kMaxDroids capacity. linkKey
  // may be null (no key).
  bool add(const char *name, const char *panId, bool encrypted = false,
           const char *linkKey = nullptr);
  // Any link type. Strings are cut to their field's length.
  bool add(const DroidEntry &entry);

  // Each returns false (no-op) if index is out of range. linkKey may be
  // null (clears it).
  bool rename(size_t index, const char *name);
  // Each switches the droid to that link type, keeping the other type's
  // settings, so switching back doesn't lose them.
  bool setXbee(size_t index, const char *panId);
  bool setEspNow(size_t index, const char *address, uint8_t channel);
  bool setBluetooth(size_t index, const char *address, uint8_t addressType);
  bool setEncrypted(size_t index, bool encrypted);
  bool setLinkKey(size_t index, const char *linkKey);

  // Returns false (no-op) if index is out of range.
  bool remove(size_t index);

  // Finds the first droid whose PAN ID is equivalent to panId (see
  // PanId::equivalent — "4133" matches "0000000000004133"), writing its
  // index to outIndex. Returns false, leaving outIndex untouched, if none.
  bool findByPanId(const char *panId, size_t *outIndex) const;

 private:
  DroidEntry entries_[kMaxDroids];
  size_t count_ = 0;
};
