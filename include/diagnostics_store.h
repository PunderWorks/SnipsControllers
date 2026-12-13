#pragma once

#include "diagnostics_log.h"

// Thin adapter persisting DiagnosticsLog's records to NVS (ESP32
// Preferences): the session in progress and the totals since Clear. No
// logic lives here — see diagnostics_log.h. Each record is one block with
// its kVersion and size; anything else (nothing saved yet, or a layout from
// another firmware) loads as empty. Excluded from native build/coverage
// (see platformio.ini's [env:native] build_src_filter).
namespace DiagnosticsStore {

DiagnosticsSession loadSession();
void saveSession(const DiagnosticsSession &session);

DiagnosticsTotals loadTotals();
void saveTotals(const DiagnosticsTotals &totals);

}  // namespace DiagnosticsStore
