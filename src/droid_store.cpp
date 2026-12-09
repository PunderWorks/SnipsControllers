#include "droid_store.h"

#include <cstring>

namespace {
const DroidEntry kEmptyEntry;
}  // namespace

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

bool DroidStore::setPanId(size_t index, const char *panId) {
  if (index >= count_) return false;
  std::strncpy(entries_[index].panId, panId, DroidEntry::kMaxPanIdLength);
  entries_[index].panId[DroidEntry::kMaxPanIdLength] = '\0';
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
