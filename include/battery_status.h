#pragma once

#include <cstddef>

#include "screen.h"

// What the menu's Battery screen (Power > Battery) shows. Filled each tick
// by SnipsController.ino: from BatteryGauge on boards with the INA226
// current sense, or from the VSYS reading on boards without it.
struct BatteryStatus {
  // False on boards built without the INA226: only the level, the VSYS
  // voltage and charging are known.
  bool currentSensePresent = false;
  int percent = 0;
  // The cell (VBAT) with the current sense, VSYS without.
  float volts = 0.0f;
  // Positive: discharging. Negative: charging.
  float milliamps = 0.0f;
  float averageMilliamps = 0.0f;
  bool charging = false;
  // Charged, and resting on USB power.
  bool full = false;
  // Until the low-battery shutdown, and until full while charging. -1
  // when unknown (no current sense, or too little current to tell).
  int minutesLeft = -1;
  int minutesToFull = -1;
  // The learned capacity, or the default one until a capacity is learned.
  int capacityMah = 0;
  bool capacityLearned = false;
  int capacitySamples = 0;
};

namespace BatteryStatusScreen {

// "8h40m", "45m", "0m"; ">99h" for 100 hours or more. Negative (unknown)
// is "--".
void formatDuration(int minutes, char *out, size_t size);

void render(const BatteryStatus &status, ScreenBuffer *screen);

}  // namespace BatteryStatusScreen
