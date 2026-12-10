#include <unity.h>

#include "battery.h"

void setUp(void) {}
void tearDown(void) {}

// ---- chargeStateFor — bq25185 datasheet Table 7-2 -----------------------

void test_charge_state_both_high_is_done() {
  BatteryMonitor monitor;
  TEST_ASSERT_TRUE(ChargeState::kDone == monitor.chargeStateFor(true, true));
}

void test_charge_state_stat1_high_stat2_low_is_charging() {
  BatteryMonitor monitor;
  TEST_ASSERT_TRUE(ChargeState::kCharging ==
                    monitor.chargeStateFor(true, false));
}

void test_charge_state_stat1_low_stat2_high_is_recoverable_fault() {
  BatteryMonitor monitor;
  TEST_ASSERT_TRUE(ChargeState::kRecoverableFault ==
                    monitor.chargeStateFor(false, true));
}

void test_charge_state_both_low_is_latched_fault() {
  BatteryMonitor monitor;
  TEST_ASSERT_TRUE(ChargeState::kLatchedFault ==
                    monitor.chargeStateFor(false, false));
}

// ---- VSYS sense pin millivolts -> volts and percent -------------------------
// The pin sees VSYS / 3 (R_VSYS1 200k over R_VSYS2 100k). The percent
// follows battery.cpp's Li-ion curve: 100% at 4.05 V, 5% at 3.56 V, 0% at
// 3.22 V at VSYS.

void test_vsys_volts_is_three_times_the_pin() {
  BatteryMonitor monitor;
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.2f, monitor.vsysVoltsFor(1400.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.0f, monitor.vsysVoltsFor(1000.0f));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, monitor.vsysVoltsFor(-20.0f));
}

void test_percent_follows_the_curve_points() {
  BatteryMonitor monitor;
  // Pin millivolts are VSYS / 3; each check is one of the curve's points.
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f,
                           monitor.percentExactForPinMillivolts(4050.0f / 3));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 90.0f,
                           monitor.percentExactForPinMillivolts(4010.0f / 3));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 80.0f,
                           monitor.percentExactForPinMillivolts(3970.0f / 3));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f,
                           monitor.percentExactForPinMillivolts(3790.0f / 3));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 10.0f,
                           monitor.percentExactForPinMillivolts(3640.0f / 3));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 5.0f,
                           monitor.percentExactForPinMillivolts(3560.0f / 3));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f,
                           monitor.percentExactForPinMillivolts(3220.0f / 3));
}

void test_percent_interpolates_between_points() {
  BatteryMonitor monitor;
  // 3.60 V is halfway between the 3.64 V (10%) and 3.56 V (5%) points.
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 7.5f,
                           monitor.percentExactForPinMillivolts(1200.0f));
}

// Regression: a freshly charged cell showed about 74%. The percent came
// from raw ADC counts scaled as if the S3's ADC spanned exactly 0-3.3 V
// (that board read about 5% low), along a straight line that only reached
// 100% at exactly 4.2 V. With the calibrated reading it settled at 4.06 V
// under load, which must read 100%.
void test_full_cell_under_load_reads_full() {
  BatteryMonitor monitor;
  TEST_ASSERT_EQUAL_INT(100, monitor.percentForPinMillivolts(1353));  // 4.059 V
  TEST_ASSERT_EQUAL_INT(100, monitor.percentForPinMillivolts(1384));  // 4.152 V
  TEST_ASSERT_EQUAL_INT(100, monitor.percentForPinMillivolts(1400));  // 4.2 V
}

void test_critical_threshold_sits_near_the_end_of_the_cell() {
  BatteryMonitor monitor;
  // 5% (the safe-shutdown threshold) is about 3.56 V: well above the
  // bq25185's 3.0 V undervoltage cutoff.
  TEST_ASSERT_EQUAL_INT(5, monitor.percentForPinMillivolts(1187));  // 3.561 V
  TEST_ASSERT_EQUAL_INT(0, monitor.percentForPinMillivolts(1000));  // 3.0 V
}

// Never above 100% or below 0%, for any reading the ADC can return:
// including VSYS held at 4.5 V by the charger on USB, and the ADC's
// full-scale and zero readings.
void test_percent_never_leaves_zero_to_hundred() {
  BatteryMonitor monitor;
  TEST_ASSERT_EQUAL_INT(100, monitor.percentForPinMillivolts(1500));  // 4.5 V
  TEST_ASSERT_EQUAL_INT(100, monitor.percentForPinMillivolts(3300));
  TEST_ASSERT_EQUAL_INT(100, monitor.percentForPinMillivolts(999999));
  TEST_ASSERT_EQUAL_INT(0, monitor.percentForPinMillivolts(0));
  TEST_ASSERT_EQUAL_INT(0, monitor.percentForPinMillivolts(-500));
  for (int mv = -100; mv <= 4000; ++mv) {
    const float exact = monitor.percentExactForPinMillivolts(mv);
    TEST_ASSERT_TRUE(exact >= 0.0f);
    TEST_ASSERT_TRUE(exact <= 100.0f);
    const int rounded = monitor.percentForPinMillivolts(mv);
    TEST_ASSERT_TRUE(rounded >= 0);
    TEST_ASSERT_TRUE(rounded <= 100);
  }
}

// A higher voltage never reads as less charge.
void test_percent_never_falls_as_voltage_rises() {
  BatteryMonitor monitor;
  float previous = monitor.percentExactForPinMillivolts(900.0f);
  for (float mv = 900.0f; mv <= 1500.0f; mv += 0.25f) {
    const float exact = monitor.percentExactForPinMillivolts(mv);
    TEST_ASSERT_TRUE(exact >= previous);
    previous = exact;
  }
}

void test_usb_host_is_detected_whatever_the_charger_says() {
  TEST_ASSERT_TRUE(UsbPower::kHost ==
                   usbPowerFor(true, ChargeState::kDone));
  TEST_ASSERT_TRUE(UsbPower::kHost ==
                   usbPowerFor(true, ChargeState::kCharging));
}

void test_charging_without_host_means_power_only_usb() {
  TEST_ASSERT_TRUE(UsbPower::kPowerOnly ==
                   usbPowerFor(false, ChargeState::kCharging));
}

void test_no_host_and_not_charging_is_not_detected() {
  // STAT reads "done" both on battery and on a finished USB charge.
  TEST_ASSERT_TRUE(UsbPower::kNotDetected ==
                   usbPowerFor(false, ChargeState::kDone));
  TEST_ASSERT_TRUE(UsbPower::kNotDetected ==
                   usbPowerFor(false, ChargeState::kRecoverableFault));
  TEST_ASSERT_TRUE(UsbPower::kNotDetected ==
                   usbPowerFor(false, ChargeState::kLatchedFault));
}

void test_usb_power_names() {
  TEST_ASSERT_EQUAL_STRING("not detected",
                           usbPowerName(UsbPower::kNotDetected));
  TEST_ASSERT_EQUAL_STRING("power only", usbPowerName(UsbPower::kPowerOnly));
  TEST_ASSERT_EQUAL_STRING("host connected", usbPowerName(UsbPower::kHost));
  TEST_ASSERT_EQUAL_STRING("unknown", usbPowerName(static_cast<UsbPower>(99)));
}

void test_percent_by_vsys_volts_matches_the_pin_reading() {
  BatteryMonitor monitor;
  // 1300 mV at the pin is 3.9 V at VSYS (divide by 3).
  TEST_ASSERT_FLOAT_WITHIN(0.001f,
                           monitor.percentExactForPinMillivolts(1300.0f),
                           monitor.percentExactForVsysVolts(3.9f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.0f,
                           monitor.percentExactForVsysVolts(4.2f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f,
                           monitor.percentExactForVsysVolts(3.0f));
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_charge_state_both_high_is_done);
  RUN_TEST(test_charge_state_stat1_high_stat2_low_is_charging);
  RUN_TEST(test_charge_state_stat1_low_stat2_high_is_recoverable_fault);
  RUN_TEST(test_charge_state_both_low_is_latched_fault);
  RUN_TEST(test_vsys_volts_is_three_times_the_pin);
  RUN_TEST(test_percent_follows_the_curve_points);
  RUN_TEST(test_percent_interpolates_between_points);
  RUN_TEST(test_full_cell_under_load_reads_full);
  RUN_TEST(test_critical_threshold_sits_near_the_end_of_the_cell);
  RUN_TEST(test_percent_never_leaves_zero_to_hundred);
  RUN_TEST(test_percent_never_falls_as_voltage_rises);
  RUN_TEST(test_usb_host_is_detected_whatever_the_charger_says);
  RUN_TEST(test_charging_without_host_means_power_only_usb);
  RUN_TEST(test_no_host_and_not_charging_is_not_detected);
  RUN_TEST(test_usb_power_names);
  RUN_TEST(test_percent_by_vsys_volts_matches_the_pin_reading);
  return UNITY_END();
}
