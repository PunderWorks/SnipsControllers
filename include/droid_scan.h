#pragma once

#include <cstddef>
#include <cstdint>

#include "droid_store.h"

// One droid a scan found: the name it answered with, its address (12 hex
// digits, see mac_address.h) and, for ESP-NOW, its WiFi channel or, for
// Bluetooth, its address type (0 public, 1 random).
struct ScanResult {
  char name[DroidEntry::kMaxNameLength + 1] = {};
  char address[DroidEntry::kMaxAddressLength + 1] = {};
  uint8_t channel = 0;
  uint8_t addressType = 0;
};

// What a scan has found so far, one entry per address, in the order they
// first answered.
class ScanResults {
 public:
  static constexpr size_t kMaxResults = 8;

  void clear() { count_ = 0; }
  size_t count() const { return count_; }
  // Bounds-checked like DroidStore::at().
  const ScanResult &at(size_t index) const;

  // A droid answering again (same address) updates its name and channel
  // instead of adding a second entry. A new one past kMaxResults is
  // dropped. Names are cut to fit and anything outside printable ASCII
  // shows as '?', so a receiver can't put garbage on the screen.
  void add(const char *name, const char *address, uint8_t channel,
           uint8_t addressType = 0);

 private:
  ScanResult results_[kMaxResults];
  size_t count_ = 0;
};

// Finds droids for one link type, for Manage Droids' Find Droid screen.
// The real ones are the radio adapters (espnow_link.h); each moves its
// scan along from loop(), so these calls never block.
class DroidScanner {
 public:
  virtual ~DroidScanner() = default;
  // Clears the results and starts over.
  virtual void startScan() = 0;
  // Leaving the screen; the radio goes back to what it was doing.
  virtual void stopScan() = 0;
  virtual bool scanning() const = 0;
  virtual const ScanResults &results() const = 0;
};
