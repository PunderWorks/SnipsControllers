#include "battery_gauge.h"

#include <cmath>

#include "low_battery.h"

namespace {

// Fraction of the way an exponential moving average moves toward a new
// value after elapsedMs, for a time constant in ms (same form as
// BatteryLevelFilter, so it behaves the same at any reading rate).
float smoothingFactor(unsigned long elapsedMs, unsigned long timeConstantMs) {
  return static_cast<float>(elapsedMs) /
         static_cast<float>(timeConstantMs + elapsedMs);
}

float clampPercent(float percent) {
  if (percent < 0.0f) return 0.0f;
  if (percent > 100.0f) return 100.0f;
  return percent;
}

int roundPercent(float percent) {
  return static_cast<int>(clampPercent(percent) + 0.5f);
}

}  // namespace

void BatteryGauge::setProfile(const CellProfile &profile) {
  learner_.setProfile(profile);
}

void BatteryGauge::begin(const PowerReading &boot, unsigned long nowMs) {
  if (!boot.valid) return;
  const float restPercent = CellModel::percentForRestVolts(
      boot.volts + boot.milliamps / 1000.0f * learner_.resistanceOhms());
  const bool sameCell = learner_.onBootRest(restPercent);

  level_ = restPercent;
  const CellProfile &profile = learner_.profile();
  if (sameCell && profile.chainFromFull && learner_.capacityLearned()) {
    const float counted =
        100.0f - profile.chainMah * 100.0f / learner_.capacityMah();
    if (std::fabs(counted - restPercent) <= kAnchorAgreementPercent) {
      level_ = clampPercent(counted);
    }
  }
  voltageLevel_ = restPercent;
  reported_ = roundPercent(level_);

  volts_ = boot.volts;
  lastMilliamps_ = boot.milliamps;
  shownMilliamps_ = boot.milliamps;
  averageMilliamps_ = boot.milliamps;
  lastMs_ = nowMs;
  started_ = true;
  markSaved(nowMs);
  // The boot reading uses the sensor's quicker boot averaging, so it isn't
  // a reference for a load step.
  stepReferenceValid_ = false;
}

void BatteryGauge::update(const PowerReading &reading,
                          ChargeState chargeState, unsigned long nowMs) {
  if (!started_ || !reading.valid) return;
  unsigned long elapsedMs = nowMs - lastMs_;
  if (elapsedMs == 0) return;
  if (elapsedMs > kMaxGapMs) elapsedMs = kMaxGapMs;
  const float milliamps = reading.milliamps;
  const bool charging = chargeState == ChargeState::kCharging;

  // Charge since the last reading (trapezoid: the average of the two).
  const float deltaMah = (lastMilliamps_ + milliamps) / 2.0f *
                         static_cast<float>(elapsedMs) / 3600000.0f;
  learner_.onDischargeMah(deltaMah);

  // Charging starting and stopping.
  if (chargeKnown_ && charging && !charging_) {
    learner_.onChargingStarted();
    fullCheckPending_ = false;
  }
  if (chargeKnown_ && !charging && charging_) {
    fullCheckPending_ = true;
    fullCheckAtMs_ = nowMs + kFullCheckDelayMs;
  }
  chargeKnown_ = true;
  charging_ = charging;
  if (fullCheckPending_ &&
      static_cast<long>(nowMs - fullCheckAtMs_) >= 0) {
    fullCheckPending_ = false;
    if (milliamps < kFullMilliamps) {
      learner_.onFullCharge();
      full_ = true;
    }
  }
  if (charging || milliamps >= kFullMilliamps) full_ = false;

  // A load step between the last reading and this one: the voltage moves
  // by the current change times the resistance.
  if (stepReferenceValid_ && nowMs - stepReferenceMs_ <= kMaxStepGapMs) {
    const float deltaMilliamps = milliamps - stepReferenceMilliamps_;
    if (std::fabs(deltaMilliamps) >= kStepMilliamps) {
      learner_.onResistanceSample(-(reading.volts - stepReferenceVolts_) /
                                  (deltaMilliamps / 1000.0f));
    }
  }
  stepReferenceValid_ = true;
  stepReferenceMs_ = nowMs;
  stepReferenceVolts_ = reading.volts;
  stepReferenceMilliamps_ = milliamps;

  // The level from the voltage, corrected for the load.
  const float corrected = CellModel::percentForRestVolts(
      reading.volts + milliamps / 1000.0f * learner_.resistanceOhms());
  voltageLevel_ +=
      smoothingFactor(elapsedMs, kLevelTimeConstantMs) *
      (corrected - voltageLevel_);
  const bool steady =
      std::fabs(milliamps - averageMilliamps_) < kSteadyMilliamps;
  if (!charging && steady) learner_.observePercent(voltageLevel_);

  if (learner_.capacityLearned()) {
    level_ -= deltaMah * 100.0f / learner_.capacityMah();
    if (!charging) {
      level_ += smoothingFactor(elapsedMs, kCorrectionTimeConstantMs) *
                (voltageLevel_ - level_);
      if (voltageLevel_ < kLowLevelPercent && level_ > voltageLevel_) {
        level_ = voltageLevel_;
      }
    }
  } else {
    level_ = voltageLevel_;
  }
  if (full_) level_ = 100.0f;
  level_ = clampPercent(level_);
  // Not full until the charger says so.
  if (charging && level_ > 99.0f) level_ = 99.0f;
  learner_.setLastPercent(level_);

  averageMilliamps_ += smoothingFactor(elapsedMs, kAverageTimeConstantMs) *
                       (milliamps - averageMilliamps_);
  shownMilliamps_ += smoothingFactor(elapsedMs, kShownTimeConstantMs) *
                     (milliamps - shownMilliamps_);
  volts_ = reading.volts;
  lastMilliamps_ = milliamps;
  lastMs_ = nowMs;

  const float distance = level_ - static_cast<float>(reported_);
  if (std::fabs(distance) >= 0.5f + kHysteresisPercent) {
    reported_ = roundPercent(level_);
  }
}

BatteryStatus BatteryGauge::status() const {
  BatteryStatus status;
  status.currentSensePresent = true;
  status.percent = reported_;
  status.volts = volts_;
  status.milliamps = shownMilliamps_;
  status.averageMilliamps = averageMilliamps_;
  status.charging = charging_;
  status.full = full_;
  const float capacity = learner_.capacityMah();
  if (!charging_ && averageMilliamps_ >= kMinEstimateMilliamps) {
    float usable =
        (level_ - static_cast<float>(BatteryThresholds::kCriticalPercent)) /
        100.0f * capacity;
    if (usable < 0.0f) usable = 0.0f;
    status.minutesLeft =
        static_cast<int>(usable / averageMilliamps_ * 60.0f);
  }
  if (charging_ && averageMilliamps_ <= -kMinEstimateMilliamps) {
    const float missing = (100.0f - level_) / 100.0f * capacity;
    status.minutesToFull =
        static_cast<int>(missing / -averageMilliamps_ * 60.0f);
  }
  status.capacityMah = static_cast<int>(std::lround(capacity));
  status.capacityLearned = learner_.capacityLearned();
  status.capacitySamples = learner_.profile().capacitySamples;
  return status;
}

bool BatteryGauge::consumeSaveDue(unsigned long nowMs) {
  if (learner_.consumeMilestone()) {
    markSaved(nowMs);
    return true;
  }
  if (nowMs - lastSaveMs_ < kPeriodicSaveMs) return false;
  const CellProfile &profile = learner_.profile();
  const bool changed =
      std::fabs(profile.chainMah - savedChainMah_) >= 1.0f ||
      std::fabs(profile.lastPercent - savedLastPercent_) >= 1.0f ||
      profile.resistanceSamples != savedResistanceSamples_;
  if (changed) {
    markSaved(nowMs);
  } else {
    lastSaveMs_ = nowMs;  // look again after another period
  }
  return changed;
}

void BatteryGauge::markSaved(unsigned long nowMs) {
  const CellProfile &profile = learner_.profile();
  lastSaveMs_ = nowMs;
  savedChainMah_ = profile.chainMah;
  savedLastPercent_ = profile.lastPercent;
  savedResistanceSamples_ = profile.resistanceSamples;
}
