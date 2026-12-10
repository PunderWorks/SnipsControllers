#pragma once

#include <cstdint>

// Learns the battery cells a controller runs on, from the INA226 current
// sense (power_sense.h), and keeps what it learned across reboots and cell
// swaps (CellProfileStore saves the CellProfile to NVS). Snips owners tend
// to reuse one kind of cell, so one learned profile serves every cell they
// swap in. Two things are learned:
//
//  - Capacity, in mAh. A "chain" starts when the cell is known to be full
//    (the charger finished with the controller on, or a power-on found
//    the cell resting at the top of the curve) and counts the charge taken
//    out from then on, across power cycles, for as long as it's still the
//    same cell. The lowest charge level seen along the way, from the rest
//    voltage at power-on or the load-corrected voltage while running,
//    pairs with the charge counted up to that point. When the chain ends
//    (charging starts, another full cell, or a power-on finds a different
//    cell), a chain that went at least kMinSampleSpanPercent down gives
//    one capacity sample: mAh counted / fraction of the cell used. Samples
//    are averaged, and once there are a few, one far from the rest is
//    thrown out.
//  - Internal resistance, in ohms: the cell's own, plus its protection
//    circuit, the contacts, Q_REV1 and the shunt. A load step (a radio
//    waking, charging starting) moves the voltage by the current change
//    times this, and the gauge uses it to estimate the rest voltage from a
//    reading under load.
//
// Pure logic: BatteryGauge feeds it, and SnipsController.ino saves the
// profile.

// Open-circuit (resting) 1-cell Li-ion voltage -> charge level.
namespace CellModel {

// BatteryMonitor's curve (battery.cpp) is the rest curve moved down by
// the sag at the controller's ~100 mA load; this moves it back up.
constexpr float kCurveLoadSagVolts = 0.05f;

// Until a resistance is learned. A 14500's cell and protection circuit,
// Q_REV1, the shunt and the contacts add up to about this.
constexpr float kDefaultResistanceOhms = 0.20f;

// Until a capacity is learned: the Keeppower 1300 mAh 14500 the
// controller is documented with.
constexpr float kDefaultCapacityMah = 1300.0f;

// 0.0-100.0, clamped at both ends.
float percentForRestVolts(float volts);

}  // namespace CellModel

// Everything learned, plus the chain in progress. Saved to NVS as one
// block (CellProfileStore), so the layout only changes with kVersion.
struct CellProfile {
  static constexpr uint8_t kVersion = 1;

  float capacityMah = 0.0f;  // 0: not learned yet
  uint8_t capacitySamples = 0;
  float resistanceOhms = 0.0f;  // 0: not learned yet
  uint8_t resistanceSamples = 0;

  // The chain (see above). chainFromFull is false when there's no chain,
  // or the cell wasn't known to be full when it started: such a chain
  // never gives a sample.
  bool chainFromFull = false;
  float chainMah = 0.0f;           // taken out since the chain started
  float chainLowPercent = 100.0f;  // lowest level seen
  float chainMahAtLow = 0.0f;      // chainMah when it was seen
  // The charge level when last saved, to tell at power-on whether it's
  // still the same cell. Negative: nothing saved yet.
  float lastPercent = -1.0f;
};

// Replaces anything out of range (or not a number, from a corrupted
// save) with the default, so a bad profile can't skew the battery level.
CellProfile sanitizeCellProfile(const CellProfile &profile);

class CellLearner {
 public:
  // A power-on rest level at or above this is a full cell.
  static constexpr float kFullRestPercent = 97.0f;
  // A power-on rest level this far below or above the level last saved
  // means a different cell, or one charged while the controller was off.
  static constexpr float kSameCellBelowPercent = 12.0f;
  static constexpr float kSameCellAbovePercent = 8.0f;
  // A chain must use at least this much of the cell to give a sample: the
  // charge level is only known to a few percent, so a short chain would
  // give a poor one.
  static constexpr float kMinSampleSpanPercent = 40.0f;
  static constexpr float kMinCapacityMah = 100.0f;
  static constexpr float kMaxCapacityMah = 10000.0f;
  // Once there are kOutlierMinSamples samples, one more than this
  // fraction from the average is thrown out.
  static constexpr float kOutlierFraction = 0.35f;
  static constexpr int kOutlierMinSamples = 2;
  // The newest sample weighs at least 1/kCapacityAverageCount, so a change
  // of cell type is followed within a few cycles.
  static constexpr int kCapacityAverageCount = 5;
  static constexpr float kMinResistanceOhms = 0.03f;
  static constexpr float kMaxResistanceOhms = 1.0f;
  static constexpr int kResistanceAverageCount = 10;

  void setProfile(const CellProfile &profile);
  const CellProfile &profile() const { return profile_; }

  bool capacityLearned() const { return profile_.capacitySamples > 0; }
  // The learned capacity, or CellModel::kDefaultCapacityMah.
  float capacityMah() const;
  // The learned resistance, or CellModel::kDefaultResistanceOhms.
  float resistanceOhms() const;

  // The charge level from the rest voltage at power-on. Returns true if
  // it's the same cell as last time, not charged in between: the chain
  // carries on, with this as its newest (and most trustworthy) level.
  // Otherwise the old chain ends (giving its sample, if it has one: that
  // cell's run is still valid) and a new one starts.
  bool onBootRest(float restPercent);

  // Charge taken out (negative: put in) since the last call.
  void onDischargeMah(float mah);

  // A load-corrected charge level while discharging.
  void observePercent(float percent);

  // Charging ends the chain: the cell no longer follows the count.
  void onChargingStarted();

  // The charger finished: a new chain starts from full.
  void onFullCharge();

  // One resistance measurement from a load step. Implausible ones are
  // ignored.
  void onResistanceSample(float ohms);

  // The charge level to compare with at the next power-on.
  void setLastPercent(float percent);

  // Back to nothing learned (the menu's Forget Learned Cell, and Factory
  // Reset).
  void forget();

  // True once after a change worth saving straight away: a chain started
  // or ended, a sample was taken, or forget(). Small changes (the charge
  // counted, a resistance sample) wait for the gauge's periodic save.
  bool consumeMilestone();

 private:
  void endChain();
  void startChain(bool fromFull, float percent);

  CellProfile profile_;
  bool milestone_ = false;
};
