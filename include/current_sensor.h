#pragma once

#include "power_sense.h"

// Thin I2C hardware adapter over the board's INA226 battery current sense
// (U_ISENSE1, see ina226_registers.h). The decoding and the
// is-this-really-an-INA226 check are in the pure power_sense.cpp.
//
// Gracefully absent: boards built before PCB #175 don't have the part.
// begin() returns false when nothing at 0x40 identifies as an INA226,
// and every other call is then a safe no-op returning an invalid reading,
// so the firmware keeps its voltage-only battery level.
// Excluded from native build/coverage (see platformio.ini's [env:native]
// build_src_filter).
class CurrentSensor {
 public:
  // Starts I2C, probes 0x40 and checks the ID registers. If it's an
  // INA226, sets the fast boot averaging (Ina226::kBootConfig): wait
  // Ina226::kBootSettleMs before the first read().
  bool begin();

  bool isPresent() const { return present_; }

  // Switches to the running averaging (Ina226::kRunConfig).
  void startRunning();

  // The latest averaged reading; invalid if absent or the I2C read fails.
  PowerReading read();

 private:
  bool present_ = false;
};
