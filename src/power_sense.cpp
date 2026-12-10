#include "power_sense.h"

#include "ina226_registers.h"

bool PowerSense::isIna226(uint16_t manufacturerId, uint16_t dieId) {
  return manufacturerId == Ina226::kManufacturerId &&
         (dieId & Ina226::kDieIdMask) == Ina226::kDieId;
}

float PowerSense::shuntMilliamps(uint16_t rawShunt, float shuntMilliohms) {
  // Two's complement: the register's top bit is the sign.
  const int32_t counts =
      rawShunt >= 0x8000 ? static_cast<int32_t>(rawShunt) - 0x10000
                         : static_cast<int32_t>(rawShunt);
  const float microvolts =
      static_cast<float>(counts) * Ina226::kShuntLsbMicrovolts;
  // uV / mOhm = mA.
  return microvolts / shuntMilliohms;
}

float PowerSense::busVolts(uint16_t rawBus) {
  // D15 is always 0 (the bus voltage is never negative).
  return static_cast<float>(rawBus & 0x7FFF) * Ina226::kBusLsbMillivolts /
         1000.0f;
}

PowerReading PowerSense::decode(uint16_t rawShunt, uint16_t rawBus) {
  PowerReading reading;
  reading.volts = busVolts(rawBus);
  reading.milliamps = shuntMilliamps(rawShunt, Ina226::kShuntMilliohms);
  reading.valid = reading.volts >= kMinPlausibleVolts &&
                  reading.volts <= kMaxPlausibleVolts;
  return reading;
}
