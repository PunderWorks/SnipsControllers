#include <unity.h>

#include "buttons.h"
#include "uplink_control_gate.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

// Every button, Left Up + Left Down included: they're ordinary buttons
// to the droid, not a menu combo.
constexpr uint16_t kFullButtons = 0x0FFF;

// Every control input active, plus battery and charge state.
UplinkPacket fullInput() {
  UplinkPacket packet;
  packet.buttonMask = kFullButtons;
  packet.triggerPercent = 80;
  packet.stickXPercent = -60;
  packet.stickYPercent = 90;
  packet.batteryPercent = 73;
  packet.chargeState = ChargeState::kCharging;
  packet.flags = UplinkPacket::kFlagShuttingDown;
  packet.imuFlags = UplinkPacket::kImuTiltValid | UplinkPacket::kImuRatesValid;
  packet.pitchDeg = 30;
  packet.rollDeg = -20;
  packet.rateDeciDps[0] = 900;
  packet.rateDeciDps[1] = -400;
  packet.rateDeciDps[2] = 1200;
  return packet;
}

void assertNoControls(const UplinkPacket &packet) {
  TEST_ASSERT_EQUAL_UINT16(0, packet.buttonMask);
  TEST_ASSERT_EQUAL_UINT8(0, packet.triggerPercent);
  TEST_ASSERT_EQUAL_INT8(0, packet.stickXPercent);
  TEST_ASSERT_EQUAL_INT8(0, packet.stickYPercent);
  TEST_ASSERT_EQUAL_UINT8(0, packet.imuFlags);
  TEST_ASSERT_EQUAL_INT8(0, packet.pitchDeg);
  TEST_ASSERT_EQUAL_INT8(0, packet.rollDeg);
  TEST_ASSERT_EQUAL_INT16(0, packet.rateDeciDps[0]);
  TEST_ASSERT_EQUAL_INT16(0, packet.rateDeciDps[1]);
  TEST_ASSERT_EQUAL_INT16(0, packet.rateDeciDps[2]);
}

}  // namespace

void test_controls_pass_through_with_menu_closed() {
  UplinkControlGate gate;
  UplinkPacket packet = fullInput();
  TEST_ASSERT_TRUE(gate.apply(&packet, /*menuOpen=*/false));
  TEST_ASSERT_FALSE(gate.blocking());
  TEST_ASSERT_EQUAL_UINT16(kFullButtons, packet.buttonMask);
  TEST_ASSERT_EQUAL_UINT8(80, packet.triggerPercent);
  TEST_ASSERT_EQUAL_INT8(-60, packet.stickXPercent);
  TEST_ASSERT_EQUAL_INT8(90, packet.stickYPercent);
  TEST_ASSERT_EQUAL_INT8(30, packet.pitchDeg);
  TEST_ASSERT_EQUAL_INT16(1200, packet.rateDeciDps[2]);
}

// The regression: scrolling menus with the stick drove the droid.
void test_menu_open_clears_every_control_input() {
  UplinkControlGate gate;
  UplinkPacket packet = fullInput();
  TEST_ASSERT_FALSE(gate.apply(&packet, /*menuOpen=*/true));
  TEST_ASSERT_TRUE(gate.blocking());
  assertNoControls(packet);
}

void test_menu_open_keeps_battery_charge_and_flags() {
  UplinkControlGate gate;
  UplinkPacket packet = fullInput();
  gate.apply(&packet, /*menuOpen=*/true);
  TEST_ASSERT_EQUAL_UINT8(73, packet.batteryPercent);
  TEST_ASSERT_TRUE(ChargeState::kCharging == packet.chargeState);
  TEST_ASSERT_EQUAL_UINT8(UplinkPacket::kFlagShuttingDown, packet.flags);
}

// Bumper closes the menu and is still held on the next tick: that press
// must not reach the droid.
void test_button_held_through_menu_close_stays_blocked() {
  UplinkControlGate gate;
  UplinkPacket packet;
  gate.apply(&packet, /*menuOpen=*/true);

  UplinkPacket bumperHeld;
  bumperHeld.buttonMask = 1u << Buttons::kBumper;
  TEST_ASSERT_FALSE(gate.apply(&bumperHeld, /*menuOpen=*/false));
  TEST_ASSERT_EQUAL_UINT16(0, bumperHeld.buttonMask);
}

void test_stick_pushed_through_menu_close_stays_blocked() {
  UplinkControlGate gate;
  UplinkPacket packet;
  gate.apply(&packet, /*menuOpen=*/true);

  UplinkPacket stickPushed;
  stickPushed.stickYPercent = -40;
  TEST_ASSERT_FALSE(gate.apply(&stickPushed, /*menuOpen=*/false));
  TEST_ASSERT_EQUAL_INT8(0, stickPushed.stickYPercent);
}

void test_trigger_pulled_through_menu_close_stays_blocked() {
  UplinkControlGate gate;
  UplinkPacket packet;
  gate.apply(&packet, /*menuOpen=*/true);

  UplinkPacket triggerPulled;
  triggerPulled.triggerPercent = 50;
  TEST_ASSERT_FALSE(gate.apply(&triggerPulled, /*menuOpen=*/false));
  TEST_ASSERT_EQUAL_UINT8(0, triggerPulled.triggerPercent);
}

void test_controls_return_once_everything_is_at_rest() {
  UplinkControlGate gate;
  UplinkPacket packet = fullInput();
  gate.apply(&packet, /*menuOpen=*/true);

  UplinkPacket stillHeld = fullInput();
  TEST_ASSERT_FALSE(gate.apply(&stillHeld, /*menuOpen=*/false));

  UplinkPacket released;
  released.triggerPercent = UplinkControlGate::kRestPercent;
  released.stickXPercent = -UplinkControlGate::kRestPercent;
  TEST_ASSERT_TRUE(gate.apply(&released, /*menuOpen=*/false));
  TEST_ASSERT_FALSE(gate.blocking());

  UplinkPacket next = fullInput();
  TEST_ASSERT_TRUE(gate.apply(&next, /*menuOpen=*/false));
  TEST_ASSERT_EQUAL_UINT16(kFullButtons, next.buttonMask);
}

// Being at rest while the menu is still open doesn't re-arm anything.
void test_rest_inside_menu_still_blocks() {
  UplinkControlGate gate;
  UplinkPacket rest;
  TEST_ASSERT_FALSE(gate.apply(&rest, /*menuOpen=*/true));
  UplinkPacket pushed = fullInput();
  TEST_ASSERT_FALSE(gate.apply(&pushed, /*menuOpen=*/true));
  assertNoControls(pushed);
}

// IMU motion alone (no buttons, sticks or trigger) doesn't hold the gate:
// the controller is never perfectly still in a hand.
void test_imu_motion_does_not_hold_the_gate_after_close() {
  UplinkControlGate gate;
  UplinkPacket packet;
  gate.apply(&packet, /*menuOpen=*/true);

  UplinkPacket tilted;
  tilted.imuFlags = UplinkPacket::kImuTiltValid;
  tilted.pitchDeg = 45;
  TEST_ASSERT_TRUE(gate.apply(&tilted, /*menuOpen=*/false));
  TEST_ASSERT_EQUAL_INT8(45, tilted.pitchDeg);
}

void test_at_rest_thresholds() {
  const UplinkControlGate gate;
  UplinkPacket packet;
  TEST_ASSERT_TRUE(gate.atRest(packet));
  packet.triggerPercent = UplinkControlGate::kRestPercent + 1;
  TEST_ASSERT_FALSE(gate.atRest(packet));
  packet.triggerPercent = 0;
  packet.stickXPercent = UplinkControlGate::kRestPercent + 1;
  TEST_ASSERT_FALSE(gate.atRest(packet));
  packet.stickXPercent = 0;
  packet.stickYPercent = -(UplinkControlGate::kRestPercent + 1);
  TEST_ASSERT_FALSE(gate.atRest(packet));
  packet.stickYPercent = 0;
  packet.buttonMask = 0x0001;
  TEST_ASSERT_FALSE(gate.atRest(packet));
}

// Left Up + Left Down together used to open the menu and was held back
// from the droid; the power button opens it now, so both go out.
void test_left_up_and_down_together_pass_through() {
  UplinkControlGate gate;
  UplinkPacket packet;
  packet.buttonMask = (1u << Buttons::kLeftUp) | (1u << Buttons::kLeftDown);
  TEST_ASSERT_TRUE(gate.apply(&packet, /*menuOpen=*/false));
  TEST_ASSERT_EQUAL_UINT16((1u << Buttons::kLeftUp) | (1u << Buttons::kLeftDown),
                           packet.buttonMask);
}

namespace {

// Calibration with both the trigger and the stick calibrated.
CalibrationData fullyCalibrated() {
  CalibrationData data;
  data.triggerMin = 1000;
  data.triggerMax = 3000;
  data.stickXMin = 100;
  data.stickXMax = 3900;
  data.stickYMin = 100;
  data.stickYMax = 3900;
  data.stickXCenter = 2000;
  data.stickYCenter = 2010;
  return data;
}

// A gate that has seen the menu open and close, with `packet` arriving on
// the first tick after it closed.
bool rearmsWith(UplinkControlGate *gate, UplinkPacket packet) {
  UplinkPacket inMenu;
  gate->apply(&inMenu, /*menuOpen=*/true);
  return gate->apply(&packet, /*menuOpen=*/false);
}

}  // namespace

// The regression: an uncalibrated trigger rests near 50%, which kept
// every control (an Alt hold included) blocked after one menu visit.
void test_uncalibrated_trigger_does_not_hold_the_gate() {
  UplinkControlGate gate;
  gate.setCalibration(CalibrationData());
  UplinkPacket idle;
  idle.triggerPercent = 50;
  TEST_ASSERT_TRUE(rearmsWith(&gate, idle));
}

void test_uncalibrated_stick_does_not_hold_the_gate() {
  UplinkControlGate gate;
  gate.setCalibration(CalibrationData());
  UplinkPacket idle;
  idle.stickXPercent = 30;
  idle.stickYPercent = -30;
  TEST_ASSERT_TRUE(rearmsWith(&gate, idle));
}

void test_uncalibrated_analogs_still_wait_for_buttons() {
  UplinkControlGate gate;
  gate.setCalibration(CalibrationData());
  UplinkPacket held;
  held.buttonMask = 1u << Buttons::kBumper;
  TEST_ASSERT_FALSE(rearmsWith(&gate, held));
}

void test_calibrated_trigger_and_stick_still_hold_the_gate() {
  UplinkControlGate gate;
  gate.setCalibration(fullyCalibrated());
  UplinkPacket pulled;
  pulled.triggerPercent = 50;
  TEST_ASSERT_FALSE(rearmsWith(&gate, pulled));

  UplinkControlGate stickGate;
  stickGate.setCalibration(fullyCalibrated());
  UplinkPacket pushed;
  pushed.stickYPercent = 40;
  TEST_ASSERT_FALSE(rearmsWith(&stickGate, pushed));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_controls_pass_through_with_menu_closed);
  RUN_TEST(test_menu_open_clears_every_control_input);
  RUN_TEST(test_menu_open_keeps_battery_charge_and_flags);
  RUN_TEST(test_button_held_through_menu_close_stays_blocked);
  RUN_TEST(test_stick_pushed_through_menu_close_stays_blocked);
  RUN_TEST(test_trigger_pulled_through_menu_close_stays_blocked);
  RUN_TEST(test_controls_return_once_everything_is_at_rest);
  RUN_TEST(test_rest_inside_menu_still_blocks);
  RUN_TEST(test_imu_motion_does_not_hold_the_gate_after_close);
  RUN_TEST(test_at_rest_thresholds);
  RUN_TEST(test_left_up_and_down_together_pass_through);
  RUN_TEST(test_uncalibrated_trigger_does_not_hold_the_gate);
  RUN_TEST(test_uncalibrated_stick_does_not_hold_the_gate);
  RUN_TEST(test_uncalibrated_analogs_still_wait_for_buttons);
  RUN_TEST(test_calibrated_trigger_and_stick_still_hold_the_gate);
  return UNITY_END();
}
