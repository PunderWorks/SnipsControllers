#include "droid_persistence.h"

#include <cstdio>

#include <Preferences.h>

namespace {
constexpr const char *kNamespace = "snips_droids";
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
  char name[DroidEntry::kMaxNameLength + 1];
  char panId[DroidEntry::kMaxPanIdLength + 1];
  char linkKey[DroidEntry::kMaxLinkKeyLength + 1];

  for (int i = 0; i < count && i < static_cast<int>(DroidStore::kMaxDroids);
       ++i) {
    std::snprintf(nameKey, sizeof(nameKey), "name%d", i);
    std::snprintf(panKey, sizeof(panKey), "pan%d", i);
    std::snprintf(encKey, sizeof(encKey), "enc%d", i);
    std::snprintf(linkKeyKey, sizeof(linkKeyKey), "key%d", i);
    prefs.getString(nameKey, name, sizeof(name));
    prefs.getString(panKey, panId, sizeof(panId));
    // Lists saved before encryption support have neither: off, no key.
    const bool encrypted = prefs.getBool(encKey, false);
    linkKey[0] = '\0';
    if (prefs.isKey(linkKeyKey)) {
      prefs.getString(linkKeyKey, linkKey, sizeof(linkKey));
    }
    store.add(name, panId, encrypted, linkKey);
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
  for (size_t i = 0; i < store.count(); ++i) {
    std::snprintf(nameKey, sizeof(nameKey), "name%zu", i);
    std::snprintf(panKey, sizeof(panKey), "pan%zu", i);
    std::snprintf(encKey, sizeof(encKey), "enc%zu", i);
    std::snprintf(linkKeyKey, sizeof(linkKeyKey), "key%zu", i);
    prefs.putString(nameKey, store.at(i).name);
    prefs.putString(panKey, store.at(i).panId);
    prefs.putBool(encKey, store.at(i).encrypted);
    prefs.putString(linkKeyKey, store.at(i).linkKey);
  }

  prefs.end();
}
