#include "diagnostics_store.h"

#include <Preferences.h>

namespace {

constexpr const char *kNamespace = "snips_diag";
constexpr const char *kSessionVersionKey = "sess_ver";
constexpr const char *kSessionKey = "session";
constexpr const char *kTotalsVersionKey = "tot_ver";
constexpr const char *kTotalsKey = "totals";

template <typename Record>
Record load(const char *versionKey, const char *key) {
  Record record;
  Preferences prefs;
  // Not readOnly: avoids a misleading "nvs_open failed: NOT_FOUND" log on
  // a device that's never saved this namespace yet — see
  // calibration_store.cpp's load() for the full explanation.
  if (!prefs.begin(kNamespace, /*readOnly=*/false)) return record;
  if (prefs.getUChar(versionKey, 0) == Record::kVersion &&
      prefs.getBytesLength(key) == sizeof(Record)) {
    prefs.getBytes(key, &record, sizeof(record));
  }
  prefs.end();
  return record;
}

template <typename Record>
void save(const char *versionKey, const char *key, const Record &record) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, /*readOnly=*/false)) return;
  prefs.putUChar(versionKey, Record::kVersion);
  prefs.putBytes(key, &record, sizeof(record));
  prefs.end();
}

}  // namespace

DiagnosticsSession DiagnosticsStore::loadSession() {
  return load<DiagnosticsSession>(kSessionVersionKey, kSessionKey);
}

void DiagnosticsStore::saveSession(const DiagnosticsSession &session) {
  save(kSessionVersionKey, kSessionKey, session);
}

DiagnosticsTotals DiagnosticsStore::loadTotals() {
  return load<DiagnosticsTotals>(kTotalsVersionKey, kTotalsKey);
}

void DiagnosticsStore::saveTotals(const DiagnosticsTotals &totals) {
  save(kTotalsVersionKey, kTotalsKey, totals);
}
