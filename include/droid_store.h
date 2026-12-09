#pragma once

#include <cstddef>

#include "link_key.h"
#include "pan_id.h"

// Pure in-memory droid list (name, PAN ID and encryption settings), the data a user builds
// up via the Manage Droids menu screen. Knows nothing about persistence —
// see droid_persistence.h for the thin NVS adapter that saves/restores it.
struct DroidEntry {
  static constexpr size_t kMaxNameLength = 16;
  static constexpr size_t kMaxPanIdLength = PanId::kHexLength;

  static constexpr size_t kMaxLinkKeyLength = LinkKey::kHexLength;

  char name[kMaxNameLength + 1] = {};
  char panId[kMaxPanIdLength + 1] = {};
  // Zigbee encryption (XBee EE/KY) for this droid's network. The key is
  // kept even while encryption is off, so turning it back on doesn't
  // need it typed again.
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

  // Each returns false (no-op) if index is out of range. linkKey may be
  // null (clears it).
  bool rename(size_t index, const char *name);
  bool setPanId(size_t index, const char *panId);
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
