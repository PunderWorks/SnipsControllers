#pragma once

#include <cstdint>

// Thin I2C hardware adapter over the board's motion sensor, the TDK
// ICM-42670-P 6-axis IMU (LGA-14, I2C address 0x68, AP_AD0 tied to GND).
// It uses the chip's own wake-on-motion engine, mapped to INT1, rather than
// polling raw acceleration data; the values written are in
// icm42670p_registers.h. The interrupt is latched: INT1 stays high after
// motion until motionDetected() reads the status register to clear it, so a
// short movement can't be missed between loop passes or during light sleep.
//
// Thresholds are still being tuned on real hardware.
//
// Gracefully absent if the part doesn't answer: begin() returns false and
// every other call becomes a safe no-op, so callers can treat "no IMU" as
// just one more input source that never fires rather than a special case.
// Excluded from native build/coverage (see platformio.ini's [env:native]
// build_src_filter).
class Accelerometer {
 public:
  // Probes the I2C bus for the ICM-42670-P (a failed/NACKed transaction
  // means nothing answers at its address) and, if found, configures its
  // motion interrupt engine and starts sampling. Returns false (leaving
  // the bus otherwise untouched) if it doesn't respond.
  bool begin();

  bool isPresent() const { return present_; }

  // The gyroscope comes with the IMU.
  bool hasGyro() const { return present_; }

  // Turns the gyroscope on (6-axis low-noise mode) or off (back to the
  // accelerometer-only low-power mode wake-on-motion was tuned in). No-op
  // without a gyro. See icm42670p_registers.h's kPwrMgmt0SixAxis.
  void setGyroEnabled(bool enabled);

  // Reads the 12 raw data bytes (Icm42670p::kSampleLength) into `out`.
  // False with no gyro, with the gyro off, or if the read fails.
  bool readSample(uint8_t *out);

  // True if any motion has latched since the last call; clears the latch
  // (an I2C read, only when INT1 is high). Always false if begin() found
  // nothing (or was never called).
  bool motionDetected();

 private:
  bool present_ = false;
  bool gyroEnabled_ = false;
};
