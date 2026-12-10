#pragma once

#include "cell_learner.h"

// Thin adapter persisting the learned CellProfile to NVS (ESP32
// Preferences), so it survives reboots and cell swaps. No learning logic
// lives here — see cell_learner.h. The profile is stored as one block with
// its CellProfile::kVersion and size: anything else (nothing saved yet, or
// a layout from another firmware) loads as a fresh profile, and the
// learner sanitizes what it loads. Excluded from native build/coverage
// (see platformio.ini's [env:native] build_src_filter).
namespace CellProfileStore {

CellProfile load();

void save(const CellProfile &profile);

}  // namespace CellProfileStore
