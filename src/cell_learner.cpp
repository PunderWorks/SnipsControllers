#include "cell_learner.h"

#include <cmath>

#include "battery.h"

float CellModel::percentForRestVolts(float volts) {
  const BatteryMonitor monitor;
  return monitor.percentExactForVsysVolts(volts - kCurveLoadSagVolts);
}

namespace {

bool inRange(float value, float low, float high) {
  return std::isfinite(value) && value >= low && value <= high;
}

}  // namespace

CellProfile sanitizeCellProfile(const CellProfile &profile) {
  CellProfile clean = profile;
  const CellProfile defaults;
  if (clean.capacitySamples == 0 ||
      !inRange(clean.capacityMah, CellLearner::kMinCapacityMah,
               CellLearner::kMaxCapacityMah)) {
    clean.capacityMah = defaults.capacityMah;
    clean.capacitySamples = 0;
  }
  if (clean.resistanceSamples == 0 ||
      !inRange(clean.resistanceOhms, CellLearner::kMinResistanceOhms,
               CellLearner::kMaxResistanceOhms)) {
    clean.resistanceOhms = defaults.resistanceOhms;
    clean.resistanceSamples = 0;
  }
  if (!inRange(clean.chainMah, 0.0f, CellLearner::kMaxCapacityMah) ||
      !inRange(clean.chainLowPercent, 0.0f, 100.0f) ||
      !inRange(clean.chainMahAtLow, 0.0f, clean.chainMah)) {
    clean.chainFromFull = defaults.chainFromFull;
    clean.chainMah = defaults.chainMah;
    clean.chainLowPercent = defaults.chainLowPercent;
    clean.chainMahAtLow = defaults.chainMahAtLow;
  }
  if (!inRange(clean.lastPercent, 0.0f, 100.0f)) {
    clean.lastPercent = defaults.lastPercent;
  }
  return clean;
}

void CellLearner::setProfile(const CellProfile &profile) {
  profile_ = sanitizeCellProfile(profile);
}

float CellLearner::capacityMah() const {
  return capacityLearned() ? profile_.capacityMah
                           : CellModel::kDefaultCapacityMah;
}

float CellLearner::resistanceOhms() const {
  return profile_.resistanceSamples > 0 ? profile_.resistanceOhms
                                        : CellModel::kDefaultResistanceOhms;
}

bool CellLearner::onBootRest(float restPercent) {
  const float last = profile_.lastPercent;
  const bool sameCell = last >= 0.0f &&
                        restPercent >= last - kSameCellBelowPercent &&
                        restPercent <= last + kSameCellAbovePercent;
  if (sameCell) {
    // The rest voltage beats the load-corrected levels seen while
    // running, and it's the furthest point of the chain so far.
    profile_.chainLowPercent = restPercent;
    profile_.chainMahAtLow = profile_.chainMah;
  } else {
    endChain();
    startChain(restPercent >= kFullRestPercent, restPercent);
  }
  profile_.lastPercent = restPercent;
  return sameCell;
}

void CellLearner::onDischargeMah(float mah) {
  profile_.chainMah += mah;
  if (profile_.chainMah < 0.0f) profile_.chainMah = 0.0f;
  if (profile_.chainMahAtLow > profile_.chainMah) {
    profile_.chainMahAtLow = profile_.chainMah;
  }
}

void CellLearner::observePercent(float percent) {
  if (percent < profile_.chainLowPercent) {
    profile_.chainLowPercent = percent;
    profile_.chainMahAtLow = profile_.chainMah;
  }
}

void CellLearner::onChargingStarted() {
  endChain();
  startChain(/*fromFull=*/false, 100.0f);
}

void CellLearner::onFullCharge() {
  endChain();
  startChain(/*fromFull=*/true, 100.0f);
}

void CellLearner::onResistanceSample(float ohms) {
  if (!inRange(ohms, kMinResistanceOhms, kMaxResistanceOhms)) return;
  const int count = profile_.resistanceSamples;
  if (count == 0) {
    profile_.resistanceOhms = ohms;
  } else {
    const int weight =
        count + 1 < kResistanceAverageCount ? count + 1
                                            : kResistanceAverageCount;
    profile_.resistanceOhms +=
        (ohms - profile_.resistanceOhms) / static_cast<float>(weight);
  }
  if (profile_.resistanceSamples < 255) ++profile_.resistanceSamples;
}

void CellLearner::setLastPercent(float percent) {
  profile_.lastPercent = percent;
}

void CellLearner::forget() {
  profile_ = CellProfile();
  milestone_ = true;
}

bool CellLearner::consumeMilestone() {
  const bool milestone = milestone_;
  milestone_ = false;
  return milestone;
}

void CellLearner::endChain() {
  const float span = 100.0f - profile_.chainLowPercent;
  if (!profile_.chainFromFull || span < kMinSampleSpanPercent ||
      profile_.chainMahAtLow <= 0.0f) {
    return;
  }
  const float sample = profile_.chainMahAtLow * 100.0f / span;
  if (!inRange(sample, kMinCapacityMah, kMaxCapacityMah)) return;

  const int count = profile_.capacitySamples;
  if (count == 0) {
    profile_.capacityMah = sample;
  } else {
    const float average = profile_.capacityMah;
    if (count >= kOutlierMinSamples &&
        std::fabs(sample - average) > kOutlierFraction * average) {
      return;
    }
    const int weight =
        count + 1 < kCapacityAverageCount ? count + 1 : kCapacityAverageCount;
    profile_.capacityMah += (sample - average) / static_cast<float>(weight);
  }
  if (profile_.capacitySamples < 255) ++profile_.capacitySamples;
  milestone_ = true;
}

void CellLearner::startChain(bool fromFull, float percent) {
  profile_.chainFromFull = fromFull;
  profile_.chainMah = 0.0f;
  profile_.chainLowPercent = percent;
  profile_.chainMahAtLow = 0.0f;
  milestone_ = true;
}
