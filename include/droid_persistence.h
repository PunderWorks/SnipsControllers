#pragma once

#include "droid_store.h"

// Thin adapter persisting a DroidStore to NVS (ESP32 Preferences). No
// droid-list logic lives here — see droid_store.h. Excluded from native
// build/coverage (see platformio.ini's [env:native] build_src_filter).
namespace DroidPersistence {

// Returns the stored droid list, or an empty DroidStore if none has been
// saved yet.
DroidStore load();

void save(const DroidStore &store);

// The name of the droid in use (MenuController::currentDroidName()), so
// its link reconnects at boot. False if none was ever saved (a controller
// updated from firmware that didn't save it).
bool loadCurrent(char *outName, size_t capacity);
void saveCurrent(const char *name);

}  // namespace DroidPersistence

// Before loadCurrent() existed, the droid in use was worked out at boot
// from the XBee's PAN ID, which the module keeps in its own flash once
// XbeeControl::setPanId() commits it with WR. SnipsController.ino still
// falls back to that (XbeeControl::queryPanId() matched against the list)
// when nothing was saved.
