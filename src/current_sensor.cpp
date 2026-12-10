#include "current_sensor.h"

#include <Arduino.h>
#include <Wire.h>

#include "ina226_registers.h"
#include "pin_assignment.h"

namespace {

// Same presence probe as accelerometer.cpp: an address-only write with a
// real stop, before any repeated-start register read (the ESP32 driver
// doesn't reliably report a missing ACK on the repeated start).
bool probe(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

// INA226 registers are 16 bits, MSB first.
bool readRegister(uint8_t reg, uint16_t *outValue) {
  Wire.beginTransmission(Ina226::kI2cAddress);
  Wire.write(reg);
  if (Wire.endTransmission(/*sendStop=*/false) != 0) return false;
  if (Wire.requestFrom(Ina226::kI2cAddress, static_cast<uint8_t>(2)) != 2) {
    return false;
  }
  const uint8_t high = static_cast<uint8_t>(Wire.read());
  const uint8_t low = static_cast<uint8_t>(Wire.read());
  *outValue = static_cast<uint16_t>((high << 8) | low);
  return true;
}

void writeRegister(uint8_t reg, uint16_t value) {
  Wire.beginTransmission(Ina226::kI2cAddress);
  Wire.write(reg);
  Wire.write(static_cast<uint8_t>(value >> 8));
  Wire.write(static_cast<uint8_t>(value & 0xFF));
  Wire.endTransmission();
}

}  // namespace

bool CurrentSensor::begin() {
  Wire.begin(PinAssignment::kI2cSda, PinAssignment::kI2cScl);

  uint16_t manufacturerId = 0;
  uint16_t dieId = 0;
  present_ = probe(Ina226::kI2cAddress) &&
             readRegister(Ina226::kRegManufacturerId, &manufacturerId) &&
             readRegister(Ina226::kRegDieId, &dieId) &&
             PowerSense::isIna226(manufacturerId, dieId);
  if (present_) writeRegister(Ina226::kRegConfig, Ina226::kBootConfig);
  return present_;
}

void CurrentSensor::startRunning() {
  if (present_) writeRegister(Ina226::kRegConfig, Ina226::kRunConfig);
}

PowerReading CurrentSensor::read() {
  uint16_t rawShunt = 0;
  uint16_t rawBus = 0;
  if (!present_ || !readRegister(Ina226::kRegShuntVoltage, &rawShunt) ||
      !readRegister(Ina226::kRegBusVoltage, &rawBus)) {
    return PowerReading();
  }
  return PowerSense::decode(rawShunt, rawBus);
}
