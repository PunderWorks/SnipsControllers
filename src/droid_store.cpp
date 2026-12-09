#include "droid_store.h"

#include <cstring>

namespace {
const DroidEntry kEmptyEntry;

void copyField(char *dest, const char *src, size_t maxLength) {
  std::strncpy(dest, src != nullptr ? src : "", maxLength);
  dest[maxLength] = '\0';
}
}  // namespace

const char *droidLinkTypeName(DroidLinkType type) {
  switch (type) {
    case DroidLinkType::kXbee: return "XBee";
    case DroidLinkType::kEspNow: return "ESP-NOW";
    case DroidLinkType::kBluetooth: return "Bluetooth";
    case DroidLinkType::kCount: break;
  }
  return "?";
}

const DroidEntry &DroidStore::at(size_t index) const {
  return index < count_ ? entries_[index] : kEmptyEntry;
}

namespace {
void copyLinkKey(DroidEntry *entry, const char *linkKey) {
  std::strncpy(entry->linkKey, linkKey != nullptr ? linkKey : "",
               DroidEntry::kMaxLinkKeyLength);
  entry->linkKey[DroidEntry::kMaxLinkKeyLength] = '\0';
}
}  // namespace

bool DroidStore::add(const char *name, const char *panId, bool encrypted,
                     const char *linkKey) {
  if (count_ >= kMaxDroids) {
    return false;
  }
  DroidEntry &entry = entries_[count_];
  std::strncpy(entry.name, name, DroidEntry::kMaxNameLength);
  entry.name[DroidEntry::kMaxNameLength] = '\0';
  std::strncpy(entry.panId, panId, DroidEntry::kMaxPanIdLength);
  entry.panId[DroidEntry::kMaxPanIdLength] = '\0';
  entry.encrypted = encrypted;
  copyLinkKey(&entry, linkKey);
  ++count_;
  return true;
}

bool DroidStore::rename(size_t index, const char *name) {
  if (index >= count_) return false;
  std::strncpy(entries_[index].name, name, DroidEntry::kMaxNameLength);
  entries_[index].name[DroidEntry::kMaxNameLength] = '\0';
  return true;
}

bool DroidStore::add(const DroidEntry &entry) {
  if (count_ >= kMaxDroids) return false;
  DroidEntry &copy = entries_[count_];
  copyField(copy.name, entry.name, DroidEntry::kMaxNameLength);
  copy.linkType = entry.linkType;
  copyField(copy.panId, entry.panId, DroidEntry::kMaxPanIdLength);
  copyField(copy.address, entry.address, DroidEntry::kMaxAddressLength);
  copy.channel = entry.channel;
  copyField(copy.bleAddress, entry.bleAddress, DroidEntry::kMaxAddressLength);
  copy.bleAddressType = entry.bleAddressType;
  copy.encrypted = entry.encrypted;
  copyLinkKey(&copy, entry.linkKey);
  ++count_;
  return true;
}

bool DroidStore::setXbee(size_t index, const char *panId) {
  if (index >= count_) return false;
  entries_[index].linkType = DroidLinkType::kXbee;
  copyField(entries_[index].panId, panId, DroidEntry::kMaxPanIdLength);
  return true;
}

bool DroidStore::setEspNow(size_t index, const char *address,
                           uint8_t channel) {
  if (index >= count_) return false;
  entries_[index].linkType = DroidLinkType::kEspNow;
  copyField(entries_[index].address, address, DroidEntry::kMaxAddressLength);
  entries_[index].channel = channel;
  return true;
}

bool DroidStore::setEncrypted(size_t index, bool encrypted) {
  if (index >= count_) return false;
  entries_[index].encrypted = encrypted;
  return true;
}

bool DroidStore::setLinkKey(size_t index, const char *linkKey) {
  if (index >= count_) return false;
  copyLinkKey(&entries_[index], linkKey);
  return true;
}

bool DroidStore::remove(size_t index) {
  if (index >= count_) {
    return false;
  }
  for (size_t i = index; i + 1 < count_; ++i) {
    entries_[i] = entries_[i + 1];
  }
  --count_;
  return true;
}

bool DroidStore::findByPanId(const char *panId, size_t *outIndex) const {
  for (size_t i = 0; i < count_; ++i) {
    if (PanId::equivalent(entries_[i].panId, panId)) {
      *outIndex = i;
      return true;
    }
  }
  return false;
}

bool DroidStore::setBluetooth(size_t index, const char *address,
                              uint8_t addressType) {
  if (index >= count_) return false;
  entries_[index].linkType = DroidLinkType::kBluetooth;
  copyField(entries_[index].bleAddress, address,
            DroidEntry::kMaxAddressLength);
  entries_[index].bleAddressType = addressType;
  return true;
}
