#include <unity.h>

#include "battery_level_filter.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

// VSYS sense pin millivolts for a battery percent: the inverse of
// BatteryMonitor::percentExactForPinMillivolts, found by bisection so the
// test doesn't repeat battery.cpp's curve. The filter takes whole
// millivolts, like analogReadMilliVolts().
int millivoltsFor(float percent) {
  const BatteryMonitor monitor;
  float low = 1000.0f;   // 3.0 V: below the curve, 0%
  float high = 1400.0f;  // 4.2 V: above the curve, 100%
  for (int i = 0; i < 40; ++i) {
    const float mid = (low + high) / 2.0f;
    if (monitor.percentExactForPinMillivolts(mid) < percent) {
      low = mid;
    } else {
      high = mid;
    }
  }
  return static_cast<int>(high + 0.5f);
}

constexpr unsigned long kTickMs = 5;  // loop_pacer's pass period

// Feeds `millivolts` every tick for durationMs starting at *nowMs; returns the
// last reported percent and advances *nowMs.
int hold(BatteryLevelFilter &filter, int millivolts, unsigned long durationMs,
         unsigned long *nowMs) {
  int percent = filter.percent();
  for (unsigned long t = 0; t < durationMs; t += kTickMs) {
    *nowMs += kTickMs;
    percent = filter.update(millivolts, *nowMs);
  }
  return percent;
}

}  // namespace

void test_percent_is_zero_before_first_update() {
  BatteryLevelFilter filter;
  TEST_ASSERT_EQUAL_INT(0, filter.percent());
}

void test_first_reading_is_reported_immediately() {
  BatteryLevelFilter filter;
  TEST_ASSERT_EQUAL_INT(50, filter.update(millivoltsFor(50.0f), 1000));
  TEST_ASSERT_EQUAL_INT(50, filter.percent());
}

// The reported bug: a reading sitting near a rounding boundary flipped
// between two neighbouring percents.
void test_noise_across_a_rounding_boundary_does_not_flicker() {
  BatteryLevelFilter filter;
  unsigned long now = 0;
  filter.update(millivoltsFor(57.5f), now);
  const int first = filter.percent();
  // +/- 3% of ADC noise (12 mV), alternating every tick, for a minute.
  for (int i = 0; i < 12000; ++i) {
    now += kTickMs;
    const int millivolts = millivoltsFor(57.5f) + ((i % 2 == 0) ? 12 : -12);
    TEST_ASSERT_EQUAL_INT(first, filter.update(millivolts, now));
  }
}

void test_irregular_noise_holds_one_percent() {
  BatteryLevelFilter filter;
  unsigned long now = 0;
  filter.update(millivoltsFor(57.0f), now);
  const int offsets[] = {10, -7, 2, -11, 6, 0, -3, 9, -10, 4};  // mV
  for (int i = 0; i < 12000; ++i) {
    now += kTickMs;
    TEST_ASSERT_EQUAL_INT(
        57, filter.update(millivoltsFor(57.0f) + offsets[i % 10], now));
  }
}

void test_a_brief_transmit_sag_is_ignored() {
  BatteryLevelFilter filter;
  unsigned long now = 0;
  filter.update(millivoltsFor(60.0f), now);
  // 50 ms dip of 10% (XBee TX burst), then back.
  TEST_ASSERT_EQUAL_INT(60, hold(filter, millivoltsFor(50.0f), 50, &now));
  TEST_ASSERT_EQUAL_INT(60, hold(filter, millivoltsFor(60.0f), 5000, &now));
}

void test_a_real_drop_is_followed() {
  BatteryLevelFilter filter;
  unsigned long now = 0;
  filter.update(millivoltsFor(60.0f), now);
  TEST_ASSERT_EQUAL_INT(57, hold(filter, millivoltsFor(57.0f), 30000, &now));
}

void test_a_real_rise_is_followed() {
  BatteryLevelFilter filter;
  unsigned long now = 0;
  filter.update(millivoltsFor(40.0f), now);
  TEST_ASSERT_EQUAL_INT(45, hold(filter, millivoltsFor(45.0f), 30000, &now));
}

// The hysteresis tests sit on the curve's 5-10% stretch, where one
// millivolt at the pin is under 0.2%, so whole-millivolt readings can land
// precisely either side of the hysteresis band.
void test_change_smaller_than_hysteresis_holds() {
  BatteryLevelFilter filter;
  unsigned long now = 0;
  filter.update(millivoltsFor(7.0f), now);
  // About 0.6% away: past the 7/8 rounding boundary but inside the
  // hysteresis.
  TEST_ASSERT_EQUAL_INT(7, hold(filter, millivoltsFor(7.6f), 60000, &now));
}

void test_change_past_the_hysteresis_moves() {
  BatteryLevelFilter filter;
  unsigned long now = 0;
  filter.update(millivoltsFor(7.0f), now);
  TEST_ASSERT_EQUAL_INT(8, hold(filter, millivoltsFor(8.2f), 60000, &now));
}

void test_large_step_is_smoothed_not_instant() {
  BatteryLevelFilter filter;
  unsigned long now = 0;
  filter.update(millivoltsFor(80.0f), now);
  const int after = hold(filter, millivoltsFor(20.0f), 500, &now);
  TEST_ASSERT_TRUE(after > 70);
  TEST_ASSERT_TRUE(after < 80);
}

void test_long_gap_catches_up_in_one_update() {
  BatteryLevelFilter filter;
  filter.update(millivoltsFor(80.0f), 0);
  // A minute of light sleep between readings: the average is weighted by
  // elapsed time, so it lands within about 7% of the new value at once.
  const int percent = filter.update(millivoltsFor(70.0f), 60000);
  TEST_ASSERT_TRUE(percent <= 71);
  TEST_ASSERT_TRUE(percent >= 70);
}

void test_same_timestamp_changes_nothing() {
  BatteryLevelFilter filter;
  filter.update(millivoltsFor(50.0f), 1000);
  TEST_ASSERT_EQUAL_INT(50, filter.update(millivoltsFor(10.0f), 1000));
  TEST_ASSERT_EQUAL_INT(50, filter.update(millivoltsFor(10.0f), 1000));
}

void test_millis_wraparound_is_a_small_step() {
  BatteryLevelFilter filter;
  const unsigned long nearWrap = static_cast<unsigned long>(-1) - 2;
  filter.update(millivoltsFor(80.0f), nearWrap);
  // 5 ms later, across the wrap: a tiny step, not a huge one.
  TEST_ASSERT_EQUAL_INT(80, filter.update(millivoltsFor(10.0f), nearWrap + 5));
}

void test_reaches_full_and_empty() {
  BatteryLevelFilter filter;
  unsigned long now = 0;
  filter.update(millivoltsFor(98.0f), now);
  TEST_ASSERT_EQUAL_INT(100, hold(filter, 3300, 60000, &now));
  TEST_ASSERT_EQUAL_INT(0, hold(filter, 0, 120000, &now));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_percent_is_zero_before_first_update);
  RUN_TEST(test_first_reading_is_reported_immediately);
  RUN_TEST(test_noise_across_a_rounding_boundary_does_not_flicker);
  RUN_TEST(test_irregular_noise_holds_one_percent);
  RUN_TEST(test_a_brief_transmit_sag_is_ignored);
  RUN_TEST(test_a_real_drop_is_followed);
  RUN_TEST(test_a_real_rise_is_followed);
  RUN_TEST(test_change_smaller_than_hysteresis_holds);
  RUN_TEST(test_change_past_the_hysteresis_moves);
  RUN_TEST(test_large_step_is_smoothed_not_instant);
  RUN_TEST(test_long_gap_catches_up_in_one_update);
  RUN_TEST(test_same_timestamp_changes_nothing);
  RUN_TEST(test_millis_wraparound_is_a_small_step);
  RUN_TEST(test_reaches_full_and_empty);
  return UNITY_END();
}
