#pragma once

#include "battery.h"
#include "battery_status.h"
#include "cell_learner.h"
#include "power_sense.h"

// The battery level on boards with the INA226 current sense, in place of
// the voltage-only BatteryLevelFilter. Pure logic: SnipsController.ino
// reads the sensor (current_sensor.h) and passes the readings in.
//
// The voltage is read at the cell and corrected for the load (rest
// voltage = reading + current x the cell's resistance), then mapped along
// the rest-voltage curve. That alone is better than VSYS through the ESP32
// ADC. Once CellLearner knows the cell's capacity, the level counts the
// charge in and out instead (coulomb counting), so it no longer dips
// while a radio transmits or jumps between sessions. The voltage then only
// nudges it slowly (kCorrectionTimeConstantMs) so a count error can't build
// up, and near empty the level is never above what the voltage says, so
// the low-battery shutdown (low_battery.h) still comes in time if the
// learned capacity is too high.
//
// Each power-on starts from the cell's rest voltage: the controller draws
// only microamps while off, so the cell has rested. When it's the same
// cell, counted down from full with a learned capacity, the count is used
// instead if the two agree to within kAnchorAgreementPercent.
class BatteryGauge {
 public:
  // Smoothing of the load-corrected level from the voltage.
  static constexpr unsigned long kLevelTimeConstantMs = 30000;
  // How fast the voltage corrects the counted level.
  static constexpr unsigned long kCorrectionTimeConstantMs = 30UL * 60000;
  // Below this the level is never above the voltage's.
  static constexpr float kLowLevelPercent = 20.0f;
  static constexpr float kAnchorAgreementPercent = 15.0f;
  // Average current for the time left: a minute, so a radio waking
  // doesn't swing it.
  static constexpr unsigned long kAverageTimeConstantMs = 60000;
  // The current shown, smoothed a little so it's readable.
  static constexpr unsigned long kShownTimeConstantMs = 3000;
  // Charging stopping with the cell current this small afterwards means
  // the charger finished (unplugging leaves the controller's own load on
  // the cell). Checked kFullCheckDelayMs after the change, so the
  // sensor's averaging has caught up.
  static constexpr float kFullMilliamps = 15.0f;
  static constexpr unsigned long kFullCheckDelayMs = 1000;
  // A current change at least this big between two readings at most
  // kMaxStepGapMs apart is a load step: a resistance measurement.
  static constexpr float kStepMilliamps = 60.0f;
  static constexpr unsigned long kMaxStepGapMs = 1500;
  // A reading this close to the average current counts as steady, so its
  // load-corrected level is trustworthy enough for learning.
  static constexpr float kSteadyMilliamps = 40.0f;
  // Longer gaps between readings (a stalled loop) are counted as this long.
  static constexpr unsigned long kMaxGapMs = 10000;
  // Below this average current, there's no time left estimate.
  static constexpr float kMinEstimateMilliamps = 3.0f;
  // With no valid reading for this long, the gauge is stale (fresh()).
  static constexpr unsigned long kStaleMs = 10000;
  // How long small changes (the charge counted) wait to be saved.
  static constexpr unsigned long kPeriodicSaveMs = 5UL * 60000;
  // The level shown only changes once it's this far past the rounding
  // boundary, like BatteryLevelFilter.
  static constexpr float kHysteresisPercent = 0.3f;

  // The profile saved last time, before begin().
  void setProfile(const CellProfile &profile);
  const CellProfile &profile() const { return learner_.profile(); }

  // The reading taken at power-on. An invalid one leaves the gauge
  // stopped: started() stays false and update() does nothing.
  void begin(const PowerReading &boot, unsigned long nowMs);
  bool started() const { return started_; }

  // Started, with a valid reading in the last kStaleMs. When it isn't,
  // SnipsController.ino falls back to the VSYS level rather than show
  // one that has stopped moving.
  bool fresh(unsigned long nowMs) const {
    return started_ && nowMs - lastMs_ <= kStaleMs;
  }

  // Each new reading (invalid ones are skipped), with the charger's
  // status.
  void update(const PowerReading &reading, ChargeState chargeState,
              unsigned long nowMs);

  // 0-100, to show and report.
  int percent() const { return reported_; }

  // The time left runs to the low-battery shutdown
  // (BatteryThresholds::kCriticalPercent), not to 0%.
  BatteryStatus status() const;

  // True when the profile should be saved now: straight after a
  // milestone (see CellLearner::consumeMilestone()), otherwise at most
  // every kPeriodicSaveMs when something changed.
  bool consumeSaveDue(unsigned long nowMs);

  // Forget everything learned (CellLearner::forget()).
  void forget() { learner_.forget(); }

 private:
  void markSaved(unsigned long nowMs);

  CellLearner learner_;
  bool started_ = false;
  unsigned long lastMs_ = 0;
  float lastMilliamps_ = 0.0f;
  float volts_ = 0.0f;
  float shownMilliamps_ = 0.0f;
  float averageMilliamps_ = 0.0f;
  float voltageLevel_ = 0.0f;  // smoothed, load-corrected
  float level_ = 0.0f;
  int reported_ = 0;
  bool chargeKnown_ = false;
  bool charging_ = false;
  bool full_ = false;
  bool fullCheckPending_ = false;
  unsigned long fullCheckAtMs_ = 0;
  bool stepReferenceValid_ = false;
  unsigned long stepReferenceMs_ = 0;
  float stepReferenceVolts_ = 0.0f;
  float stepReferenceMilliamps_ = 0.0f;
  unsigned long lastSaveMs_ = 0;
  float savedChainMah_ = 0.0f;
  float savedLastPercent_ = -1.0f;
  int savedResistanceSamples_ = 0;
};
