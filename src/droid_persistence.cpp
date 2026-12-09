#include "droid_persistence.h"

#include <cstdio>

#include <Preferences.h>

namespace {
constexpr const char *kNamespace = "snips_droids";
// Separate from the list, whose save() clears its whole namespace.
constexpr const char *kCurrentNamespace = "snips_current";
constexpr const char *kCurrentKey = "name";
}  // namespace

DroidStore DroidPersistence::load() {
  DroidStore store;

  Preferences prefs;
  // Not readOnly: avoids a misleading "nvs_open failed: NOT_FOUND" log
  // on a device that's never saved this namespace yet — see
  // calibration_store.cpp's load() for the full explanation.
  if (!prefs.begin(kNamespace, /*readOnly=*/false)) {
    return store;
  }

  const int count = prefs.getInt("count", 0);
  char nameKey[8];
  char panKey[8];
  char encKey[8];
  char linkKeyKey[8];
  char typeKey[8];
  char addressKey[8];
  char channelKey[8];
  char bleAddressKey[12];
  char bleTypeKey[12];

  for (int i = 0; i < count && i < static_cast<int>(DroidStore::kMaxDroids);
       ++i) {
    std::snprintf(nameKey, sizeof(nameKey), "name%d", i);
    std::snprintf(panKey, sizeof(panKey), "pan%d", i);
    std::snprintf(encKey, sizeof(encKey), "enc%d", i);
    std::snprintf(linkKeyKey, sizeof(linkKeyKey), "key%d", i);
    std::snprintf(typeKey, sizeof(typeKey), "type%d", i);
    std::snprintf(addressKey, sizeof(addressKey), "addr%d", i);
    std::snprintf(channelKey, sizeof(channelKey), "chan%d", i);
    std::snprintf(bleAddressKey, sizeof(bleAddressKey), "bleaddr%d", i);
    std::snprintf(bleTypeKey, sizeof(bleTypeKey), "bletype%d", i);
    DroidEntry entry;
    prefs.getString(nameKey, entry.name, sizeof(entry.name));
    prefs.getString(panKey, entry.panId, sizeof(entry.panId));
    // Lists saved before encryption support have neither: off, no key.
    entry.encrypted = prefs.getBool(encKey, false);
    if (prefs.isKey(linkKeyKey)) {
      prefs.getString(linkKeyKey, entry.linkKey, sizeof(entry.linkKey));
    }
    // Lists saved before other links existed are all XBee.
    const uint8_t type = prefs.getUChar(typeKey, 0);
    entry.linkType = type < static_cast<uint8_t>(DroidLinkType::kCount)
                         ? static_cast<DroidLinkType>(type)
                         : DroidLinkType::kXbee;
    if (prefs.isKey(addressKey)) {
      prefs.getString(addressKey, entry.address, sizeof(entry.address));
    }
    entry.channel = prefs.getUChar(channelKey, 0);
    if (prefs.isKey(bleAddressKey)) {
      prefs.getString(bleAddressKey, entry.bleAddress,
                      sizeof(entry.bleAddress));
    }
    entry.bleAddressType = prefs.getUChar(bleTypeKey, 0);
    store.add(entry);
  }

  prefs.end();
  return store;
}

void DroidPersistence::save(const DroidStore &store) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, /*readOnly=*/false)) {
    return;
  }

  prefs.clear();  // drop any entries from a previously-longer list
  prefs.putInt("count", static_cast<int>(store.count()));

  char nameKey[8];
  char panKey[8];
  char encKey[8];
  char linkKeyKey[8];
  char typeKey[8];
  char addressKey[8];
  char channelKey[8];
  char bleAddressKey[12];
  char bleTypeKey[12];
  for (size_t i = 0; i < store.count(); ++i) {
    std::snprintf(nameKey, sizeof(nameKey), "name%zu", i);
    std::snprintf(panKey, sizeof(panKey), "pan%zu", i);
    std::snprintf(encKey, sizeof(encKey), "enc%zu", i);
    std::snprintf(linkKeyKey, sizeof(linkKeyKey), "key%zu", i);
    std::snprintf(typeKey, sizeof(typeKey), "type%zu", i);
    std::snprintf(addressKey, sizeof(addressKey), "addr%zu", i);
    std::snprintf(channelKey, sizeof(channelKey), "chan%zu", i);
    std::snprintf(bleAddressKey, sizeof(bleAddressKey), "bleaddr%zu", i);
    std::snprintf(bleTypeKey, sizeof(bleTypeKey), "bletype%zu", i);
    const DroidEntry &entry = store.at(i);
    prefs.putString(nameKey, entry.name);
    prefs.putString(panKey, entry.panId);
    prefs.putBool(encKey, entry.encrypted);
    prefs.putString(linkKeyKey, entry.linkKey);
    prefs.putUChar(typeKey, static_cast<uint8_t>(entry.linkType));
    prefs.putString(addressKey, entry.address);
    prefs.putUChar(channelKey, entry.channel);
    prefs.putString(bleAddressKey, entry.bleAddress);
    prefs.putUChar(bleTypeKey, entry.bleAddressType);
  }

  prefs.end();
}

bool DroidPersistence::loadCurrent(char *outName, size_t capacity) {
  Preferences prefs;
  if (!prefs.begin(kCurrentNamespace, /*readOnly=*/false)) return false;
  const bool found = prefs.isKey(kCurrentKey);
  if (found) prefs.getString(kCurrentKey, outName, capacity);
  prefs.end();
  return found;
}

void DroidPersistence::saveCurrent(const char *name) {
  Preferences prefs;
  if (!prefs.begin(kCurrentNamespace, /*readOnly=*/false)) return;
  prefs.putString(kCurrentKey, name);
  prefs.end();
}
