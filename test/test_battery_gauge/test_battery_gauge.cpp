#include <unity.h>

#include "battery_gauge.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

constexpr unsigned long kReadingMs = 500;  // SnipsController.ino's cadence

// The rest voltage for a charge level: the inverse of
// CellModel::percentForRestVolts, by bisection, so the test doesn't repeat
// the curve. The lowest voltage that reaches the level.
float restVoltsFor(float percent) {
  float low = 3.0f;
  float high = 4.4f;
  for (int i = 0; i < 40; ++i) {
    const float mid = (low + high) / 2.0f;
    if (CellModel::percentForRestVolts(mid) < percent) {
      low = mid;
    } else {
      high = mid;
    }
  }
  return high;
}

// What the INA226 reads for a cell at `percent` with `milliamps` flowing
// through `ohms` of cell resistance.
PowerReading readingAt(float percent, float milliamps,
                       float ohms = CellModel::kDefaultResistanceOhms) {
  PowerReading reading;
  reading.valid = true;
  reading.milliamps = milliamps;
  reading.volts = restVoltsFor(percent) - milliamps / 1000.0f * ohms;
  return reading;
}

// Feeds the same reading every kReadingMs for durationMs.
void hold(BatteryGauge *gauge, const PowerReading &reading, ChargeState state,
          unsigned long durationMs, unsigned long *nowMs) {
  for (unsigned long t = 0; t < durationMs; t += kReadingMs) {
    *nowMs += kReadingMs;
    gauge->update(reading, state, *nowMs);
  }
}

CellProfile learnedProfile(float capacityMah) {
  CellProfile profile;
  profile.capacityMah = capacityMah;
  profile.capacitySamples = 2;
  return profile;
}

}  // namespace

// ---- starting -----------------------------------------------------------------

void test_an_invalid_boot_reading_leaves_the_gauge_stopped() {
  BatteryGauge gauge;
  gauge.begin(PowerReading(), 0);
  TEST_ASSERT_FALSE(gauge.started());
  gauge.update(readingAt(50.0f, 100.0f), ChargeState::kDone, 500);
  TEST_ASSERT_EQUAL(0, gauge.percent());
}

void test_boot_level_comes_from_the_rest_voltage() {
  BatteryGauge gauge;
  gauge.begin(readingAt(60.0f, 0.0f), 0);
  TEST_ASSERT_TRUE(gauge.started());
  TEST_ASSERT_EQUAL(60, gauge.percent());
  const BatteryStatus status = gauge.status();
  TEST_ASSERT_TRUE(status.currentSensePresent);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, restVoltsFor(60.0f), status.volts);
  TEST_ASSERT_FALSE(status.capacityLearned);
  TEST_ASSERT_EQUAL(1300, status.capacityMah);
}

void test_boot_level_corrects_for_the_load_at_power_on() {
  BatteryGauge gauge;
  gauge.begin(readingAt(60.0f, 80.0f), 0);
  TEST_ASSERT_EQUAL(60, gauge.percent());
}

// ---- level from the voltage (nothing learned) -------------------------------

void test_a_load_does_not_drop_the_level() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(60.0f, 0.0f), now);
  hold(&gauge, readingAt(60.0f, 500.0f), ChargeState::kDone, 30000, &now);
  TEST_ASSERT_EQUAL(60, gauge.percent());
}

void test_without_a_learned_capacity_the_level_follows_the_voltage() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(60.0f, 0.0f), now);
  hold(&gauge, readingAt(50.0f, 100.0f), ChargeState::kDone, 180000, &now);
  TEST_ASSERT_EQUAL(50, gauge.percent());
}

void test_invalid_readings_are_skipped() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(60.0f, 0.0f), now);
  hold(&gauge, PowerReading(), ChargeState::kDone, 180000, &now);
  TEST_ASSERT_EQUAL(60, gauge.percent());
}

// ---- counting (capacity learned) --------------------------------------------

void test_with_a_learned_capacity_the_level_counts_the_charge() {
  BatteryGauge gauge;
  gauge.setProfile(learnedProfile(1000.0f));
  unsigned long now = 0;
  gauge.begin(readingAt(80.0f, 0.0f), now);
  // An hour at 100 mA is 10% of 1000 mAh; the voltage agrees.
  for (int i = 0; i < 7200; ++i) {
    now += kReadingMs;
    const float trueLevel = 80.0f - 10.0f * static_cast<float>(i) / 7200.0f;
    gauge.update(readingAt(trueLevel, 100.0f), ChargeState::kDone, now);
  }
  TEST_ASSERT_INT_WITHIN(1, 70, gauge.percent());
  // (70% - the 5% shutdown) of 1000 mAh at 100 mA: 6.5 h.
  TEST_ASSERT_INT_WITHIN(10, 390, gauge.status().minutesLeft);
}

void test_a_learned_capacity_holds_the_level_through_a_voltage_dip() {
  BatteryGauge learned;
  learned.setProfile(learnedProfile(1000.0f));
  BatteryGauge voltageOnly;
  unsigned long now = 0;
  learned.begin(readingAt(60.0f, 0.0f), now);
  voltageOnly.begin(readingAt(60.0f, 0.0f), now);
  // A minute where the voltage reads 10% low.
  for (unsigned long t = 0; t < 60000; t += kReadingMs) {
    now += kReadingMs;
    learned.update(readingAt(50.0f, 100.0f), ChargeState::kDone, now);
    voltageOnly.update(readingAt(50.0f, 100.0f), ChargeState::kDone, now);
  }
  TEST_ASSERT_INT_WITHIN(1, 60, learned.percent());
  TEST_ASSERT_TRUE(voltageOnly.percent() < 55);
}

void test_near_empty_the_level_is_never_above_the_voltage() {
  BatteryGauge gauge;
  gauge.setProfile(learnedProfile(1000.0f));
  unsigned long now = 0;
  gauge.begin(readingAt(30.0f, 0.0f), now);
  // The count says about 30%, but the cell is really at 10% (the learned
  // capacity is too high).
  hold(&gauge, readingAt(10.0f, 100.0f), ChargeState::kDone, 180000, &now);
  TEST_ASSERT_TRUE(gauge.percent() <= 11);
}

void test_boot_starts_from_the_count_when_it_agrees_with_the_rest_level() {
  CellProfile profile = learnedProfile(1000.0f);
  profile.chainFromFull = true;
  profile.chainMah = 420.0f;  // 58% left
  profile.chainLowPercent = 60.0f;
  profile.chainMahAtLow = 400.0f;
  profile.lastPercent = 60.0f;
  BatteryGauge gauge;
  gauge.setProfile(profile);
  gauge.begin(readingAt(61.0f, 0.0f), 0);
  TEST_ASSERT_EQUAL(58, gauge.percent());
}

void test_boot_uses_the_rest_level_when_the_count_disagrees() {
  CellProfile profile = learnedProfile(1000.0f);
  profile.chainFromFull = true;
  profile.chainMah = 100.0f;  // 90% left: far from what the cell says
  profile.chainLowPercent = 90.0f;
  profile.chainMahAtLow = 100.0f;
  profile.lastPercent = 60.0f;
  BatteryGauge gauge;
  gauge.setProfile(profile);
  gauge.begin(readingAt(61.0f, 0.0f), 0);
  TEST_ASSERT_EQUAL(61, gauge.percent());
}

// ---- charging ---------------------------------------------------------------

void test_charging_never_shows_full_before_the_charger_finishes() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(90.0f, 0.0f), now);
  // Long enough for the level to settle at the cell's 100%.
  hold(&gauge, readingAt(100.0f, -400.0f), ChargeState::kCharging, 300000,
       &now);
  TEST_ASSERT_EQUAL(99, gauge.percent());
  TEST_ASSERT_TRUE(gauge.status().charging);
}

void test_the_charger_finishing_is_full() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(90.0f, 0.0f), now);
  hold(&gauge, readingAt(98.0f, -100.0f), ChargeState::kCharging, 10000,
       &now);
  // Done: no current into or out of the cell, the controller runs on USB.
  hold(&gauge, readingAt(100.0f, -2.0f), ChargeState::kDone, 2000, &now);
  TEST_ASSERT_EQUAL(100, gauge.percent());
  const BatteryStatus status = gauge.status();
  TEST_ASSERT_TRUE(status.full);
  TEST_ASSERT_FALSE(status.charging);
  TEST_ASSERT_TRUE(gauge.profile().chainFromFull);
}

void test_unplugging_while_charging_is_not_full() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(60.0f, 0.0f), now);
  hold(&gauge, readingAt(62.0f, -400.0f), ChargeState::kCharging, 10000,
       &now);
  // The first reading after still averages some of the charge current.
  now += kReadingMs;
  gauge.update(readingAt(62.0f, -100.0f), ChargeState::kDone, now);
  hold(&gauge, readingAt(62.0f, 80.0f), ChargeState::kDone, 2000, &now);
  TEST_ASSERT_FALSE(gauge.status().full);
  TEST_ASSERT_FALSE(gauge.profile().chainFromFull);
}

void test_full_ends_when_the_cell_is_used_again() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(95.0f, 0.0f), now);
  hold(&gauge, readingAt(99.0f, -50.0f), ChargeState::kCharging, 2000, &now);
  hold(&gauge, readingAt(100.0f, 0.0f), ChargeState::kDone, 2000, &now);
  TEST_ASSERT_TRUE(gauge.status().full);
  hold(&gauge, readingAt(99.0f, 90.0f), ChargeState::kDone, 1000, &now);
  TEST_ASSERT_FALSE(gauge.status().full);
}

void test_charging_after_a_long_run_learns_the_capacity() {
  // A chain from full, 650 mAh taken out; the cell rests at 50%.
  CellProfile profile;
  profile.chainFromFull = true;
  profile.chainMah = 650.0f;
  profile.chainLowPercent = 52.0f;
  profile.chainMahAtLow = 640.0f;
  profile.lastPercent = 50.0f;
  BatteryGauge gauge;
  gauge.setProfile(profile);
  unsigned long now = 0;
  gauge.begin(readingAt(50.0f, 0.0f), now);
  hold(&gauge, readingAt(50.0f, 0.0f), ChargeState::kDone, 1000, &now);
  hold(&gauge, readingAt(51.0f, -400.0f), ChargeState::kCharging, 1000, &now);
  const BatteryStatus status = gauge.status();
  TEST_ASSERT_TRUE(status.capacityLearned);
  TEST_ASSERT_INT_WITHIN(5, 1300, status.capacityMah);
  TEST_ASSERT_EQUAL(1, status.capacitySamples);
  TEST_ASSERT_TRUE(gauge.consumeSaveDue(now));
}

void test_time_to_full_while_charging() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(50.0f, -500.0f), now);
  hold(&gauge, readingAt(50.0f, -500.0f), ChargeState::kCharging, 10000,
       &now);
  const BatteryStatus status = gauge.status();
  // Half of the default 1300 mAh at 500 mA: 78 minutes.
  TEST_ASSERT_INT_WITHIN(2, 78, status.minutesToFull);
  TEST_ASSERT_EQUAL(-1, status.minutesLeft);
}

// ---- resistance -------------------------------------------------------------

void test_load_steps_teach_the_resistance() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(60.0f, 50.0f, 0.35f), now);
  // Long enough for the level, which started from the default
  // resistance, to settle.
  for (int i = 0; i < 400; ++i) {
    now += kReadingMs;
    const float milliamps = (i % 2 == 0) ? 250.0f : 50.0f;
    gauge.update(readingAt(60.0f, milliamps, 0.35f), ChargeState::kDone, now);
  }
  TEST_ASSERT_TRUE(gauge.profile().resistanceSamples > 0);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.35f, gauge.profile().resistanceOhms);
  // With it learned, the level under either load is right.
  TEST_ASSERT_EQUAL(60, gauge.percent());
}

void test_readings_far_apart_are_not_a_load_step() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(60.0f, 50.0f), now);
  gauge.update(readingAt(60.0f, 50.0f), ChargeState::kDone, now += 500);
  gauge.update(readingAt(60.0f, 250.0f), ChargeState::kDone, now += 5000);
  TEST_ASSERT_EQUAL(0, gauge.profile().resistanceSamples);
}

// ---- timing details ---------------------------------------------------------

void test_the_gauge_goes_stale_without_valid_readings() {
  BatteryGauge gauge;
  TEST_ASSERT_FALSE(gauge.fresh(0));  // never started
  unsigned long now = 1000;
  gauge.begin(readingAt(60.0f, 100.0f), now);
  TEST_ASSERT_TRUE(gauge.fresh(now));
  hold(&gauge, PowerReading(), ChargeState::kDone, BatteryGauge::kStaleMs,
       &now);
  TEST_ASSERT_TRUE(gauge.fresh(now));
  TEST_ASSERT_FALSE(gauge.fresh(now + 1));
  gauge.update(readingAt(60.0f, 100.0f), ChargeState::kDone, now + 1);
  TEST_ASSERT_TRUE(gauge.fresh(now + 1));
}

void test_no_time_left_with_almost_no_current() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(60.0f, 1.0f), now);
  hold(&gauge, readingAt(60.0f, 1.0f), ChargeState::kDone, 10000, &now);
  TEST_ASSERT_EQUAL(-1, gauge.status().minutesLeft);
  TEST_ASSERT_EQUAL(-1, gauge.status().minutesToFull);
}

void test_a_long_gap_counts_as_kmaxgapms() {
  BatteryGauge gauge;
  gauge.begin(readingAt(60.0f, 360.0f), 0);
  const float before = gauge.profile().chainMah;
  gauge.update(readingAt(60.0f, 360.0f), ChargeState::kDone, 3600000);
  // 360 mA for 10 s is 1 mAh, not the 360 mAh of the full hour.
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.0f, gauge.profile().chainMah - before);
}

void test_a_repeated_timestamp_is_ignored() {
  BatteryGauge gauge;
  gauge.begin(readingAt(60.0f, 100.0f), 1000);
  gauge.update(readingAt(60.0f, 100.0f), ChargeState::kDone, 1000);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, gauge.profile().chainMah);
}

// ---- saving -----------------------------------------------------------------

void test_saves_after_a_milestone_and_then_periodically() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(60.0f, 100.0f), now);  // first boot: a new chain
  TEST_ASSERT_TRUE(gauge.consumeSaveDue(now));
  TEST_ASSERT_FALSE(gauge.consumeSaveDue(now));
  // Charge counted: saved once the period is up, not before.
  hold(&gauge, readingAt(60.0f, 100.0f), ChargeState::kDone, 60000, &now);
  TEST_ASSERT_FALSE(gauge.consumeSaveDue(now));
  hold(&gauge, readingAt(60.0f, 100.0f), ChargeState::kDone,
       BatteryGauge::kPeriodicSaveMs, &now);
  TEST_ASSERT_TRUE(gauge.consumeSaveDue(now));
}

void test_no_periodic_save_when_nothing_changed() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(60.0f, 0.0f), now);
  gauge.consumeSaveDue(now);
  hold(&gauge, readingAt(60.0f, 0.0f), ChargeState::kDone,
       BatteryGauge::kPeriodicSaveMs + 1000, &now);
  TEST_ASSERT_FALSE(gauge.consumeSaveDue(now));
}

void test_small_changes_add_up_to_a_save() {
  BatteryGauge gauge;
  unsigned long now = 0;
  gauge.begin(readingAt(60.0f, 8.0f), now);
  gauge.consumeSaveDue(now);
  // 8 mA for a period is 0.67 mAh: not enough on its own...
  hold(&gauge, readingAt(60.0f, 8.0f), ChargeState::kDone,
       BatteryGauge::kPeriodicSaveMs, &now);
  TEST_ASSERT_FALSE(gauge.consumeSaveDue(now));
  // ...but two periods' worth is.
  hold(&gauge, readingAt(60.0f, 8.0f), ChargeState::kDone,
       BatteryGauge::kPeriodicSaveMs, &now);
  TEST_ASSERT_TRUE(gauge.consumeSaveDue(now));
}

void test_forget_drops_the_learned_capacity() {
  BatteryGauge gauge;
  gauge.setProfile(learnedProfile(1000.0f));
  gauge.begin(readingAt(60.0f, 0.0f), 0);
  gauge.consumeSaveDue(0);
  gauge.forget();
  TEST_ASSERT_FALSE(gauge.status().capacityLearned);
  TEST_ASSERT_TRUE(gauge.consumeSaveDue(0));
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_an_invalid_boot_reading_leaves_the_gauge_stopped);
  RUN_TEST(test_boot_level_comes_from_the_rest_voltage);
  RUN_TEST(test_boot_level_corrects_for_the_load_at_power_on);
  RUN_TEST(test_a_load_does_not_drop_the_level);
  RUN_TEST(test_without_a_learned_capacity_the_level_follows_the_voltage);
  RUN_TEST(test_invalid_readings_are_skipped);
  RUN_TEST(test_with_a_learned_capacity_the_level_counts_the_charge);
  RUN_TEST(test_a_learned_capacity_holds_the_level_through_a_voltage_dip);
  RUN_TEST(test_near_empty_the_level_is_never_above_the_voltage);
  RUN_TEST(test_boot_starts_from_the_count_when_it_agrees_with_the_rest_level);
  RUN_TEST(test_boot_uses_the_rest_level_when_the_count_disagrees);
  RUN_TEST(test_charging_never_shows_full_before_the_charger_finishes);
  RUN_TEST(test_the_charger_finishing_is_full);
  RUN_TEST(test_unplugging_while_charging_is_not_full);
  RUN_TEST(test_full_ends_when_the_cell_is_used_again);
  RUN_TEST(test_charging_after_a_long_run_learns_the_capacity);
  RUN_TEST(test_time_to_full_while_charging);
  RUN_TEST(test_load_steps_teach_the_resistance);
  RUN_TEST(test_readings_far_apart_are_not_a_load_step);
  RUN_TEST(test_the_gauge_goes_stale_without_valid_readings);
  RUN_TEST(test_no_time_left_with_almost_no_current);
  RUN_TEST(test_a_long_gap_counts_as_kmaxgapms);
  RUN_TEST(test_a_repeated_timestamp_is_ignored);
  RUN_TEST(test_saves_after_a_milestone_and_then_periodically);
  RUN_TEST(test_no_periodic_save_when_nothing_changed);
  RUN_TEST(test_small_changes_add_up_to_a_save);
  RUN_TEST(test_forget_drops_the_learned_capacity);
  return UNITY_END();
}
