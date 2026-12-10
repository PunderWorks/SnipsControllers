#include <unity.h>

#include "battery_status.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

BatteryStatus discharging() {
  BatteryStatus status;
  status.currentSensePresent = true;
  status.percent = 64;
  status.volts = 3.871f;
  status.milliamps = 112.4f;
  status.averageMilliamps = 103.6f;
  status.minutesLeft = 425;
  status.capacityMah = 1287;
  status.capacityLearned = true;
  status.capacitySamples = 3;
  return status;
}

}  // namespace

// ---- formatDuration ---------------------------------------------------------

void test_durations() {
  char text[8];
  BatteryStatusScreen::formatDuration(0, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("0m", text);
  BatteryStatusScreen::formatDuration(45, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("45m", text);
  BatteryStatusScreen::formatDuration(60, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("1h00m", text);
  BatteryStatusScreen::formatDuration(520, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("8h40m", text);
  BatteryStatusScreen::formatDuration(99 * 60 + 59, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("99h59m", text);
  BatteryStatusScreen::formatDuration(100 * 60, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING(">99h", text);
  BatteryStatusScreen::formatDuration(-1, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("--", text);
}

// ---- with the current sense -------------------------------------------------

void test_render_discharging_with_a_learned_cell() {
  ScreenBuffer screen;
  BatteryStatusScreen::render(discharging(), &screen);
  TEST_ASSERT_EQUAL_STRING("Battery", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("64%  3.871V", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("Out 112mA avg 104mA", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("Left 7h05m", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("Cell 1287mAh", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("Learned from 3 runs", screen.line(6));
}

void test_render_one_run_is_singular() {
  BatteryStatus status = discharging();
  status.capacitySamples = 1;
  ScreenBuffer screen;
  BatteryStatusScreen::render(status, &screen);
  TEST_ASSERT_EQUAL_STRING("Learned from 1 run", screen.line(6));
}

void test_render_before_the_cell_is_learned_marks_the_time_as_rough() {
  BatteryStatus status = discharging();
  status.capacityLearned = false;
  status.capacitySamples = 0;
  status.capacityMah = 1300;
  ScreenBuffer screen;
  BatteryStatusScreen::render(status, &screen);
  TEST_ASSERT_EQUAL_STRING("Left ~7h05m", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("Cell: learning", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("Using 1300mAh for now", screen.line(6));
}

void test_render_unknown_time_left() {
  BatteryStatus status = discharging();
  status.capacityLearned = false;
  status.minutesLeft = -1;
  ScreenBuffer screen;
  BatteryStatusScreen::render(status, &screen);
  TEST_ASSERT_EQUAL_STRING("Left --", screen.line(3));
}

void test_render_charging_shows_the_current_in_and_time_to_full() {
  BatteryStatus status = discharging();
  status.charging = true;
  status.milliamps = -482.0f;
  status.averageMilliamps = -470.0f;
  status.minutesLeft = -1;
  status.minutesToFull = 65;
  ScreenBuffer screen;
  BatteryStatusScreen::render(status, &screen);
  TEST_ASSERT_EQUAL_STRING("In 482mA avg 470mA", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("Full in 1h05m", screen.line(3));
}

void test_render_charging_with_unknown_time_to_full() {
  BatteryStatus status = discharging();
  status.charging = true;
  status.capacityLearned = false;
  status.minutesToFull = -1;
  ScreenBuffer screen;
  BatteryStatusScreen::render(status, &screen);
  TEST_ASSERT_EQUAL_STRING("Full in --", screen.line(3));
}

void test_render_full() {
  BatteryStatus status = discharging();
  status.full = true;
  status.percent = 100;
  status.milliamps = 0.0f;
  status.averageMilliamps = 0.0f;
  ScreenBuffer screen;
  BatteryStatusScreen::render(status, &screen);
  TEST_ASSERT_EQUAL_STRING("100%  3.871V", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("Out 0mA avg 0mA", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("Charged", screen.line(3));
}

void test_render_large_currents_fit_the_line() {
  BatteryStatus status = discharging();
  status.milliamps = 1234.0f;
  status.averageMilliamps = 1234.0f;
  ScreenBuffer screen;
  BatteryStatusScreen::render(status, &screen);
  TEST_ASSERT_EQUAL_STRING("Out 1234mA avg 1234mA", screen.line(2));
}

// ---- without the current sense ----------------------------------------------

void test_render_without_the_current_sense() {
  BatteryStatus status;
  status.percent = 72;
  status.volts = 3.912f;
  ScreenBuffer screen;
  BatteryStatusScreen::render(status, &screen);
  TEST_ASSERT_EQUAL_STRING("Battery", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("72%  VSYS 3.912V", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("No current sensor", screen.line(4));
  TEST_ASSERT_EQUAL_STRING("on this board.", screen.line(5));
}

void test_render_without_the_current_sense_while_charging() {
  BatteryStatus status;
  status.percent = 100;
  status.volts = 4.5f;
  status.charging = true;
  ScreenBuffer screen;
  BatteryStatusScreen::render(status, &screen);
  TEST_ASSERT_EQUAL_STRING("Charging", screen.line(2));
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_durations);
  RUN_TEST(test_render_discharging_with_a_learned_cell);
  RUN_TEST(test_render_one_run_is_singular);
  RUN_TEST(test_render_before_the_cell_is_learned_marks_the_time_as_rough);
  RUN_TEST(test_render_unknown_time_left);
  RUN_TEST(test_render_charging_shows_the_current_in_and_time_to_full);
  RUN_TEST(test_render_charging_with_unknown_time_to_full);
  RUN_TEST(test_render_full);
  RUN_TEST(test_render_large_currents_fit_the_line);
  RUN_TEST(test_render_without_the_current_sense);
  RUN_TEST(test_render_without_the_current_sense_while_charging);
  return UNITY_END();
}
