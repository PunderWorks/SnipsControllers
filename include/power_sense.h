#pragma once

#include <cstdint>

// Pure logic for the INA226 battery current sense (see ina226_registers.h):
// identifying the part and turning its raw register values into volts and
// milliamps. current_sensor.cpp does the I2C reads and passes the raw
// values in.

// One reading of the cell. Positive milliamps is current leaving the cell
// (discharge); negative is charge going in.
struct PowerReading {
  bool valid = false;
  float volts = 0.0f;
  float milliamps = 0.0f;
};

namespace PowerSense {

// The range a real 1-cell Li-ion reading can take, with margin: under 2 V
// or over 4.6 V means a misread (or no cell), not a battery.
constexpr float kMinPlausibleVolts = 2.0f;
constexpr float kMaxPlausibleVolts = 4.6f;

// True if the manufacturer and die ID registers are the INA226's. Another
// part answering at its address (a Qwiic board, say) fails this.
bool isIna226(uint16_t manufacturerId, uint16_t dieId);

// The shunt voltage register (two's complement, 2.5 uV per count) as
// milliamps through a shunt of `shuntMilliohms`.
float shuntMilliamps(uint16_t rawShunt, float shuntMilliohms);

// The bus voltage register (1.25 mV per count) as volts.
float busVolts(uint16_t rawBus);

// Both registers as a reading through R_SHUNT1; valid only when the
// voltage is plausible for a cell.
PowerReading decode(uint16_t rawShunt, uint16_t rawBus);

}  // namespace PowerSense
