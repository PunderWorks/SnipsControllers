#include "droid_scan.h"

#include <cstring>

namespace {
const ScanResult kEmptyResult;

void copyPrintable(char *dest, const char *src, size_t maxLength) {
  size_t i = 0;
  for (; src != nullptr && i < maxLength && src[i] != '\0'; ++i) {
    const char c = src[i];
    dest[i] = (c >= 0x20 && c <= 0x7E) ? c : '?';
  }
  dest[i] = '\0';
}
}  // namespace

const ScanResult &ScanResults::at(size_t index) const {
  return index < count_ ? results_[index] : kEmptyResult;
}

void ScanResults::add(const char *name, const char *address,
                      uint8_t channel, uint8_t addressType) {
  ScanResult *slot = nullptr;
  for (size_t i = 0; i < count_; ++i) {
    if (std::strcmp(results_[i].address, address) == 0) {
      slot = &results_[i];
      break;
    }
  }
  if (slot == nullptr) {
    if (count_ >= kMaxResults) return;
    slot = &results_[count_++];
    copyPrintable(slot->address, address, DroidEntry::kMaxAddressLength);
  }
  copyPrintable(slot->name, name, DroidEntry::kMaxNameLength);
  slot->channel = channel;
  slot->addressType = addressType;
}
