#include <unity.h>

#include <cmath>
#include <limits>

#include "cell_learner.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

// One chain: charged full, `mah` taken out down to `lowPercent`, then put
// back on charge.
void runChain(CellLearner *learner, float mah, float lowPercent) {
  learner->onFullCharge();
  learner->onDischargeMah(mah);
  learner->observePercent(lowPercent);
  learner->onChargingStarted();
}

}  // namespace

// ---- the rest-voltage curve -------------------------------------------------

void test_rest_curve_is_the_load_curve_moved_up_by_the_sag() {
  // BatteryMonitor's curve puts 50% at 3.79 V under load.
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f, CellModel::percentForRestVolts(3.84f));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, CellModel::percentForRestVolts(4.2f));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, CellModel::percentForRestVolts(3.2f));
}

// ---- defaults ---------------------------------------------------------------

void test_nothing_learned_uses_the_defaults() {
  CellLearner learner;
  TEST_ASSERT_FALSE(learner.capacityLearned());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, CellModel::kDefaultCapacityMah,
                           learner.capacityMah());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, CellModel::kDefaultResistanceOhms,
                           learner.resistanceOhms());
}

// ---- capacity ---------------------------------------------------------------

void test_a_run_from_full_gives_a_capacity_sample() {
  CellLearner learner;
  runChain(&learner, 650.0f, 50.0f);  // half the cell
  TEST_ASSERT_TRUE(learner.capacityLearned());
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 1300.0f, learner.capacityMah());
  TEST_ASSERT_EQUAL(1, learner.profile().capacitySamples);
}

void test_a_short_run_gives_no_sample() {
  CellLearner learner;
  runChain(&learner, 300.0f, 75.0f);  // only 25% used
  TEST_ASSERT_FALSE(learner.capacityLearned());
}

void test_a_run_not_from_full_gives_no_sample() {
  CellLearner learner;
  learner.onBootRest(70.0f);  // a part-used cell
  learner.onDischargeMah(800.0f);
  learner.observePercent(10.0f);
  learner.onChargingStarted();
  TEST_ASSERT_FALSE(learner.capacityLearned());
}

void test_a_run_with_nothing_counted_gives_no_sample() {
  CellLearner learner;
  learner.onFullCharge();
  learner.observePercent(10.0f);
  learner.onChargingStarted();
  TEST_ASSERT_FALSE(learner.capacityLearned());
}

void test_the_lowest_level_pairs_with_the_charge_counted_then() {
  CellLearner learner;
  learner.onFullCharge();
  learner.onDischargeMah(650.0f);
  learner.observePercent(50.0f);
  // A higher level later (the voltage recovering) doesn't replace it.
  learner.onDischargeMah(20.0f);
  learner.observePercent(55.0f);
  learner.onChargingStarted();
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 1300.0f, learner.capacityMah());
}

void test_samples_are_averaged() {
  CellLearner learner;
  runChain(&learner, 650.0f, 50.0f);  // 1300
  runChain(&learner, 600.0f, 50.0f);  // 1200
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 1250.0f, learner.capacityMah());
  TEST_ASSERT_EQUAL(2, learner.profile().capacitySamples);
}

void test_an_outlier_is_thrown_out_once_there_are_a_few_samples() {
  CellLearner learner;
  runChain(&learner, 650.0f, 50.0f);   // 1300
  runChain(&learner, 650.0f, 50.0f);   // 1300
  runChain(&learner, 1000.0f, 50.0f);  // 2000: 54% off
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 1300.0f, learner.capacityMah());
  TEST_ASSERT_EQUAL(2, learner.profile().capacitySamples);
  runChain(&learner, 500.0f, 50.0f);  // 1000: 23% off, kept
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 1200.0f, learner.capacityMah());
}

void test_the_second_sample_is_never_an_outlier() {
  CellLearner learner;
  runChain(&learner, 650.0f, 50.0f);  // 1300
  runChain(&learner, 300.0f, 50.0f);  // 600: a new kind of cell
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 950.0f, learner.capacityMah());
}

void test_new_samples_keep_a_minimum_weight() {
  CellLearner learner;
  for (int i = 0; i < 20; ++i) runChain(&learner, 650.0f, 50.0f);
  // Switching to 1000 mAh cells: each sample moves it a fifth of the way.
  runChain(&learner, 500.0f, 50.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 1240.0f, learner.capacityMah());
}

void test_an_implausible_sample_is_ignored() {
  CellLearner learner;
  runChain(&learner, 20.0f, 50.0f);  // 40 mAh
  TEST_ASSERT_FALSE(learner.capacityLearned());
  runChain(&learner, 9000.0f, 50.0f);  // 18 Ah
  TEST_ASSERT_FALSE(learner.capacityLearned());
}

void test_the_sample_count_stops_at_255() {
  CellLearner learner;
  for (int i = 0; i < 300; ++i) runChain(&learner, 650.0f, 50.0f);
  TEST_ASSERT_EQUAL(255, learner.profile().capacitySamples);
}

// ---- power-on: same cell or another -----------------------------------------

void test_first_power_on_with_a_full_cell_starts_a_chain_from_full() {
  CellLearner learner;
  TEST_ASSERT_FALSE(learner.onBootRest(99.0f));  // nothing to compare with
  TEST_ASSERT_TRUE(learner.profile().chainFromFull);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 99.0f, learner.profile().lastPercent);
}

void test_first_power_on_with_a_used_cell_starts_a_chain_not_from_full() {
  CellLearner learner;
  learner.onBootRest(60.0f);
  TEST_ASSERT_FALSE(learner.profile().chainFromFull);
}

void test_same_cell_carries_the_chain_on_with_the_rest_level() {
  CellLearner learner;
  learner.onFullCharge();
  learner.onDischargeMah(500.0f);
  learner.observePercent(58.0f);  // under load, a little low
  learner.setLastPercent(58.0f);
  // Power-on later: rested, it reads 62%.
  TEST_ASSERT_TRUE(learner.onBootRest(62.0f));
  TEST_ASSERT_TRUE(learner.profile().chainFromFull);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 62.0f, learner.profile().chainLowPercent);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 500.0f, learner.profile().chainMahAtLow);
}

void test_another_cell_ends_the_chain_and_keeps_its_sample() {
  CellLearner learner;
  // Run to the low-battery shutdown...
  learner.onFullCharge();
  learner.onDischargeMah(1170.0f);
  learner.observePercent(10.0f);
  learner.setLastPercent(10.0f);
  // ...then swap in a full cell.
  TEST_ASSERT_FALSE(learner.onBootRest(100.0f));
  TEST_ASSERT_TRUE(learner.capacityLearned());
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 1300.0f, learner.capacityMah());
  // The new cell's chain starts from full.
  TEST_ASSERT_TRUE(learner.profile().chainFromFull);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, learner.profile().chainMah);
}

void test_a_cell_charged_while_off_is_not_the_same_cell() {
  CellLearner learner;
  learner.onFullCharge();
  learner.onDischargeMah(700.0f);
  learner.setLastPercent(45.0f);
  // 45% + 8% is the most a rested cell rises.
  TEST_ASSERT_FALSE(learner.onBootRest(60.0f));
  TEST_ASSERT_FALSE(learner.profile().chainFromFull);
}

void test_a_cell_far_below_the_last_level_is_not_the_same_cell() {
  CellLearner learner;
  learner.setLastPercent(60.0f);
  TEST_ASSERT_TRUE(learner.onBootRest(48.5f));
  learner.setLastPercent(60.0f);
  TEST_ASSERT_FALSE(learner.onBootRest(47.0f));
}

// ---- charging ---------------------------------------------------------------

void test_full_charge_starts_a_chain_from_full() {
  CellLearner learner;
  learner.consumeMilestone();
  learner.onFullCharge();
  TEST_ASSERT_TRUE(learner.profile().chainFromFull);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, learner.profile().chainLowPercent);
  TEST_ASSERT_TRUE(learner.consumeMilestone());
  TEST_ASSERT_FALSE(learner.consumeMilestone());
}

void test_charging_ends_the_chain() {
  CellLearner learner;
  learner.onFullCharge();
  learner.onDischargeMah(100.0f);
  learner.onChargingStarted();
  TEST_ASSERT_FALSE(learner.profile().chainFromFull);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, learner.profile().chainMah);
}

void test_charge_going_in_never_makes_the_count_negative() {
  CellLearner learner;
  learner.onFullCharge();
  learner.onDischargeMah(10.0f);
  learner.observePercent(98.0f);
  learner.onDischargeMah(-25.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, learner.profile().chainMah);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, learner.profile().chainMahAtLow);
}

// ---- resistance -------------------------------------------------------------

void test_resistance_samples_are_averaged() {
  CellLearner learner;
  learner.onResistanceSample(0.30f);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.30f, learner.resistanceOhms());
  learner.onResistanceSample(0.20f);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.25f, learner.resistanceOhms());
  TEST_ASSERT_EQUAL(2, learner.profile().resistanceSamples);
}

void test_implausible_resistance_is_ignored() {
  CellLearner learner;
  learner.onResistanceSample(0.01f);
  learner.onResistanceSample(2.0f);
  learner.onResistanceSample(-0.2f);
  learner.onResistanceSample(std::numeric_limits<float>::quiet_NaN());
  TEST_ASSERT_EQUAL(0, learner.profile().resistanceSamples);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, CellModel::kDefaultResistanceOhms,
                           learner.resistanceOhms());
}

void test_resistance_keeps_a_minimum_weight() {
  CellLearner learner;
  for (int i = 0; i < 300; ++i) learner.onResistanceSample(0.2f);
  TEST_ASSERT_EQUAL(255, learner.profile().resistanceSamples);
  learner.onResistanceSample(0.3f);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.21f, learner.resistanceOhms());
}

// ---- forget and sanitize ----------------------------------------------------

void test_forget_clears_everything() {
  CellLearner learner;
  runChain(&learner, 650.0f, 50.0f);
  learner.onResistanceSample(0.3f);
  learner.consumeMilestone();
  learner.forget();
  TEST_ASSERT_FALSE(learner.capacityLearned());
  TEST_ASSERT_EQUAL(0, learner.profile().resistanceSamples);
  TEST_ASSERT_FALSE(learner.profile().chainFromFull);
  TEST_ASSERT_TRUE(learner.consumeMilestone());
}

void test_a_good_profile_loads_unchanged() {
  CellProfile profile;
  profile.capacityMah = 1250.0f;
  profile.capacitySamples = 3;
  profile.resistanceOhms = 0.22f;
  profile.resistanceSamples = 9;
  profile.chainFromFull = true;
  profile.chainMah = 400.0f;
  profile.chainLowPercent = 70.0f;
  profile.chainMahAtLow = 380.0f;
  profile.lastPercent = 68.0f;
  CellLearner learner;
  learner.setProfile(profile);
  const CellProfile &loaded = learner.profile();
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1250.0f, loaded.capacityMah);
  TEST_ASSERT_EQUAL(3, loaded.capacitySamples);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.22f, loaded.resistanceOhms);
  TEST_ASSERT_TRUE(loaded.chainFromFull);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 400.0f, loaded.chainMah);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 380.0f, loaded.chainMahAtLow);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 68.0f, loaded.lastPercent);
}

void test_a_corrupted_profile_falls_back_to_defaults() {
  const float nan = std::numeric_limits<float>::quiet_NaN();
  CellProfile profile;
  profile.capacityMah = nan;
  profile.capacitySamples = 4;
  profile.resistanceOhms = 5.0f;
  profile.resistanceSamples = 2;
  profile.chainFromFull = true;
  profile.chainMah = 100.0f;
  profile.chainMahAtLow = 200.0f;  // more than counted: impossible
  profile.lastPercent = 140.0f;
  const CellProfile clean = sanitizeCellProfile(profile);
  TEST_ASSERT_EQUAL(0, clean.capacitySamples);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, clean.capacityMah);
  TEST_ASSERT_EQUAL(0, clean.resistanceSamples);
  TEST_ASSERT_FALSE(clean.chainFromFull);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, clean.chainMah);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -1.0f, clean.lastPercent);
}

void test_a_capacity_without_samples_is_not_learned() {
  CellProfile profile;
  profile.capacityMah = 1200.0f;
  profile.capacitySamples = 0;
  CellLearner learner;
  learner.setProfile(profile);
  TEST_ASSERT_FALSE(learner.capacityLearned());
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, learner.profile().capacityMah);
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_rest_curve_is_the_load_curve_moved_up_by_the_sag);
  RUN_TEST(test_nothing_learned_uses_the_defaults);
  RUN_TEST(test_a_run_from_full_gives_a_capacity_sample);
  RUN_TEST(test_a_short_run_gives_no_sample);
  RUN_TEST(test_a_run_not_from_full_gives_no_sample);
  RUN_TEST(test_a_run_with_nothing_counted_gives_no_sample);
  RUN_TEST(test_the_lowest_level_pairs_with_the_charge_counted_then);
  RUN_TEST(test_samples_are_averaged);
  RUN_TEST(test_an_outlier_is_thrown_out_once_there_are_a_few_samples);
  RUN_TEST(test_the_second_sample_is_never_an_outlier);
  RUN_TEST(test_new_samples_keep_a_minimum_weight);
  RUN_TEST(test_an_implausible_sample_is_ignored);
  RUN_TEST(test_the_sample_count_stops_at_255);
  RUN_TEST(test_first_power_on_with_a_full_cell_starts_a_chain_from_full);
  RUN_TEST(test_first_power_on_with_a_used_cell_starts_a_chain_not_from_full);
  RUN_TEST(test_same_cell_carries_the_chain_on_with_the_rest_level);
  RUN_TEST(test_another_cell_ends_the_chain_and_keeps_its_sample);
  RUN_TEST(test_a_cell_charged_while_off_is_not_the_same_cell);
  RUN_TEST(test_a_cell_far_below_the_last_level_is_not_the_same_cell);
  RUN_TEST(test_full_charge_starts_a_chain_from_full);
  RUN_TEST(test_charging_ends_the_chain);
  RUN_TEST(test_charge_going_in_never_makes_the_count_negative);
  RUN_TEST(test_resistance_samples_are_averaged);
  RUN_TEST(test_implausible_resistance_is_ignored);
  RUN_TEST(test_resistance_keeps_a_minimum_weight);
  RUN_TEST(test_forget_clears_everything);
  RUN_TEST(test_a_good_profile_loads_unchanged);
  RUN_TEST(test_a_corrupted_profile_falls_back_to_defaults);
  RUN_TEST(test_a_capacity_without_samples_is_not_learned);
  return UNITY_END();
}
