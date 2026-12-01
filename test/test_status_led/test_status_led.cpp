#include <unity.h>

#include "status_led.h"

void setUp(void) {}
void tearDown(void) {}

void test_booting_is_blue() {
  StatusLedController controller;
  RgbColor color = controller.colorFor(SystemState::kBooting);
  TEST_ASSERT_EQUAL_UINT8(0, color.r);
  TEST_ASSERT_EQUAL_UINT8(0, color.g);
  TEST_ASSERT_EQUAL_UINT8(255, color.b);
}

void test_battery_high_is_green() {
  StatusLedController controller;
  RgbColor color = controller.colorFor(SystemState::kBatteryHigh);
  TEST_ASSERT_EQUAL_UINT8(0, color.r);
  TEST_ASSERT_EQUAL_UINT8(255, color.g);
  TEST_ASSERT_EQUAL_UINT8(0, color.b);
}

void test_battery_medium_is_yellow() {
  StatusLedController controller;
  RgbColor color = controller.colorFor(SystemState::kBatteryMedium);
  TEST_ASSERT_EQUAL_UINT8(255, color.r);
  TEST_ASSERT_EQUAL_UINT8(255, color.g);
  TEST_ASSERT_EQUAL_UINT8(0, color.b);
}

void test_battery_low_is_red() {
  StatusLedController controller;
  RgbColor color = controller.colorFor(SystemState::kBatteryLow);
  TEST_ASSERT_EQUAL_UINT8(255, color.r);
  TEST_ASSERT_EQUAL_UINT8(0, color.g);
  TEST_ASSERT_EQUAL_UINT8(0, color.b);
}

// ---- battery gauge -----------------------------------------------------------

void test_battery_gauge_thresholds() {
  TEST_ASSERT_TRUE(SystemState::kBatteryHigh == batteryLevelState(100));
  TEST_ASSERT_TRUE(SystemState::kBatteryHigh == batteryLevelState(50));
  TEST_ASSERT_TRUE(SystemState::kBatteryMedium == batteryLevelState(49));
  TEST_ASSERT_TRUE(SystemState::kBatteryMedium == batteryLevelState(26));
  TEST_ASSERT_TRUE(SystemState::kBatteryLow == batteryLevelState(25));
  TEST_ASSERT_TRUE(SystemState::kBatteryLow == batteryLevelState(0));
}

namespace {
StatusLedInputs connectedAt(int percent) {
  StatusLedInputs inputs;
  inputs.droidConnected = true;
  inputs.batteryPercent = percent;
  return inputs;
}
}  // namespace

void test_connected_shows_steady_battery_color() {
  const StatusLedShow high = statusLedFor(connectedAt(80));
  TEST_ASSERT_TRUE(SystemState::kBatteryHigh == high.state);
  TEST_ASSERT_FALSE(high.blinking);
  TEST_ASSERT_TRUE(SystemState::kBatteryMedium ==
                   statusLedFor(connectedAt(40)).state);
  TEST_ASSERT_TRUE(SystemState::kBatteryLow ==
                   statusLedFor(connectedAt(20)).state);
}

void test_disconnected_blinks_the_battery_color() {
  StatusLedInputs inputs = connectedAt(80);
  inputs.droidConnected = false;
  const StatusLedShow led = statusLedFor(inputs);
  TEST_ASSERT_TRUE(SystemState::kBatteryHigh == led.state);
  TEST_ASSERT_TRUE(led.blinking);
}

void test_low_battery_alert_blinks_even_when_connected() {
  StatusLedInputs inputs = connectedAt(8);
  inputs.lowBatteryAlert = true;
  const StatusLedShow led = statusLedFor(inputs);
  TEST_ASSERT_TRUE(SystemState::kBatteryLow == led.state);
  TEST_ASSERT_TRUE(led.blinking);
}

void test_charging_is_steady_orange_whatever_the_battery() {
  StatusLedInputs inputs = connectedAt(10);
  inputs.droidConnected = false;  // would otherwise blink
  inputs.charging = true;
  const StatusLedShow led = statusLedFor(inputs);
  TEST_ASSERT_TRUE(SystemState::kCharging == led.state);
  TEST_ASSERT_FALSE(led.blinking);
}

void test_charger_fault_beats_charging() {
  StatusLedInputs inputs = connectedAt(90);
  inputs.charging = true;
  inputs.chargerFault = true;
  const StatusLedShow led = statusLedFor(inputs);
  TEST_ASSERT_TRUE(SystemState::kError == led.state);
  TEST_ASSERT_FALSE(led.blinking);
}

void test_charging_is_orange() {
  StatusLedController controller;
  RgbColor color = controller.colorFor(SystemState::kCharging);
  TEST_ASSERT_EQUAL_UINT8(255, color.r);
  TEST_ASSERT_EQUAL_UINT8(165, color.g);
  TEST_ASSERT_EQUAL_UINT8(0, color.b);
}

void test_error_is_red() {
  StatusLedController controller;
  RgbColor color = controller.colorFor(SystemState::kError);
  TEST_ASSERT_EQUAL_UINT8(255, color.r);
  TEST_ASSERT_EQUAL_UINT8(0, color.g);
  TEST_ASSERT_EQUAL_UINT8(0, color.b);
}

void test_unknown_state_is_off() {
  StatusLedController controller;
  // A value outside the enum's defined range — the defensive fallback for
  // whatever calls colorFor() with something invalid.
  RgbColor color = controller.colorFor(static_cast<SystemState>(99));
  TEST_ASSERT_EQUAL_UINT8(0, color.r);
  TEST_ASSERT_EQUAL_UINT8(0, color.g);
  TEST_ASSERT_EQUAL_UINT8(0, color.b);
}

void test_led_brightness_scale_is_linear_up_to_a_cap_below_full() {
  TEST_ASSERT_EQUAL_UINT8(8, ledBrightnessScale(10));
  TEST_ASSERT_EQUAL_UINT8(39, ledBrightnessScale(50));
  TEST_ASSERT_EQUAL_UINT8(77, ledBrightnessScale(100));
}

void test_led_brightness_scale_increases_every_step() {
  for (int percent = 20; percent <= 100; percent += 10) {
    TEST_ASSERT_TRUE(ledBrightnessScale(percent) >
                     ledBrightnessScale(percent - 10));
  }
}

void test_out_of_range_led_brightness_is_clamped() {
  TEST_ASSERT_EQUAL_UINT8(8, ledBrightnessScale(0));
  TEST_ASSERT_EQUAL_UINT8(8, ledBrightnessScale(-40));
  TEST_ASSERT_EQUAL_UINT8(77, ledBrightnessScale(250));
}

void test_scale_color_full_scale_is_unchanged() {
  RgbColor color = scaleColor({255, 165, 0}, 255);
  TEST_ASSERT_EQUAL_UINT8(255, color.r);
  TEST_ASSERT_EQUAL_UINT8(165, color.g);
  TEST_ASSERT_EQUAL_UINT8(0, color.b);
}

void test_scale_color_rounds_each_channel() {
  // Orange at kLow: 255*51/255 = 51, 165*51/255 = 33.
  RgbColor color = scaleColor({255, 165, 0}, 51);
  TEST_ASSERT_EQUAL_UINT8(51, color.r);
  TEST_ASSERT_EQUAL_UINT8(33, color.g);
  TEST_ASSERT_EQUAL_UINT8(0, color.b);
  // 3*128/255 = 1.506, rounds up to 2.
  TEST_ASSERT_EQUAL_UINT8(2, scaleColor({3, 0, 0}, 128).r);
}

void test_scale_color_zero_scale_is_off() {
  RgbColor color = scaleColor({255, 255, 255}, 0);
  TEST_ASSERT_EQUAL_UINT8(0, color.r);
  TEST_ASSERT_EQUAL_UINT8(0, color.g);
  TEST_ASSERT_EQUAL_UINT8(0, color.b);
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_booting_is_blue);
  RUN_TEST(test_battery_high_is_green);
  RUN_TEST(test_battery_medium_is_yellow);
  RUN_TEST(test_battery_low_is_red);
  RUN_TEST(test_battery_gauge_thresholds);
  RUN_TEST(test_connected_shows_steady_battery_color);
  RUN_TEST(test_disconnected_blinks_the_battery_color);
  RUN_TEST(test_low_battery_alert_blinks_even_when_connected);
  RUN_TEST(test_charging_is_steady_orange_whatever_the_battery);
  RUN_TEST(test_charger_fault_beats_charging);
  RUN_TEST(test_charging_is_orange);
  RUN_TEST(test_error_is_red);
  RUN_TEST(test_unknown_state_is_off);
  RUN_TEST(test_led_brightness_scale_is_linear_up_to_a_cap_below_full);
  RUN_TEST(test_led_brightness_scale_increases_every_step);
  RUN_TEST(test_out_of_range_led_brightness_is_clamped);
  RUN_TEST(test_scale_color_full_scale_is_unchanged);
  RUN_TEST(test_scale_color_rounds_each_channel);
  RUN_TEST(test_scale_color_zero_scale_is_off);
  return UNITY_END();
}
