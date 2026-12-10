#include "cell_profile_store.h"

#include <Preferences.h>

namespace {
constexpr const char *kNamespace = "snips_cell";
constexpr const char *kVersionKey = "ver";
constexpr const char *kProfileKey = "profile";
}  // namespace

CellProfile CellProfileStore::load() {
  CellProfile profile;  // nothing learned yet

  Preferences prefs;
  // Not readOnly: avoids a misleading "nvs_open failed: NOT_FOUND" log
  // on a device that's never saved this namespace yet — see
  // calibration_store.cpp's load() for the full explanation.
  if (!prefs.begin(kNamespace, /*readOnly=*/false)) {
    return profile;
  }
  if (prefs.getUChar(kVersionKey, 0) == CellProfile::kVersion &&
      prefs.getBytesLength(kProfileKey) == sizeof(CellProfile)) {
    prefs.getBytes(kProfileKey, &profile, sizeof(profile));
  }
  prefs.end();
  return profile;
}

void CellProfileStore::save(const CellProfile &profile) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, /*readOnly=*/false)) {
    return;
  }
  prefs.putUChar(kVersionKey, CellProfile::kVersion);
  prefs.putBytes(kProfileKey, &profile, sizeof(profile));
  prefs.end();
}
