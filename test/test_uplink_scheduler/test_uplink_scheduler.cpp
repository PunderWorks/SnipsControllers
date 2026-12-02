#include <unity.h>

#include "uplink_scheduler.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

// A scheduler that has already sent `sent` at time 1000.
UplinkScheduler afterSending(const UplinkPacket &sent) {
  UplinkScheduler scheduler;
  scheduler.markSent(sent, 1000);
  return scheduler;
}

}  // namespace

void test_first_call_sends() {
  UplinkScheduler scheduler;
  TEST_ASSERT_TRUE(UplinkSend::kStream == scheduler.decide(UplinkPacket(), 0));
}

void test_unchanged_state_streams_every_50_ms() {
  const UplinkPacket state;
  UplinkScheduler scheduler = afterSending(state);
  TEST_ASSERT_TRUE(UplinkSend::kNone == scheduler.decide(state, 1049));
  TEST_ASSERT_TRUE(UplinkSend::kStream == scheduler.decide(state, 1050));
}

// The point of the scheduler: a press goes out within the minimum gap,
// not at the next stream tick.
void test_button_change_sends_early_and_reliably() {
  UplinkScheduler scheduler = afterSending(UplinkPacket());
  UplinkPacket pressed;
  pressed.buttonMask = 0x0004;
  TEST_ASSERT_TRUE(UplinkSend::kNone == scheduler.decide(pressed, 1024));
  const UplinkSend send = scheduler.decide(pressed, 1025);
  TEST_ASSERT_TRUE(UplinkSend::kButtonChange == send);
  TEST_ASSERT_TRUE(UplinkScheduler::isReliable(send));
}

void test_stick_or_trigger_change_sends_early_unreliably() {
  UplinkScheduler scheduler = afterSending(UplinkPacket());
  UplinkPacket moved;
  moved.stickXPercent = -40;  // dome left
  UplinkSend send = scheduler.decide(moved, 1025);
  TEST_ASSERT_TRUE(UplinkSend::kAnalogChange == send);
  TEST_ASSERT_FALSE(UplinkScheduler::isReliable(send));

  UplinkPacket trigger;
  trigger.triggerPercent = 2;
  TEST_ASSERT_TRUE(UplinkSend::kAnalogChange ==
                   scheduler.decide(trigger, 1025));
  UplinkPacket stickY;
  stickY.stickYPercent = -2;
  TEST_ASSERT_TRUE(UplinkSend::kAnalogChange == scheduler.decide(stickY, 1025));
}

// A 1% wobble is read noise, not a change: it waits for the stream.
void test_small_analog_wobble_is_not_a_change() {
  UplinkPacket sent;
  sent.stickXPercent = 10;
  sent.triggerPercent = 50;
  UplinkScheduler scheduler = afterSending(sent);
  UplinkPacket wobble = sent;
  wobble.stickXPercent = 11;
  wobble.triggerPercent = 49;
  TEST_ASSERT_TRUE(UplinkSend::kNone == scheduler.decide(wobble, 1030));
  TEST_ASSERT_TRUE(UplinkSend::kStream == scheduler.decide(wobble, 1050));
}

// Changes are compared with the last *sent* state, so a slow, steady push
// still goes out once it has moved far enough in total.
void test_change_is_measured_from_the_last_sent_state() {
  UplinkScheduler scheduler = afterSending(UplinkPacket());
  UplinkPacket step;
  step.stickXPercent = 1;
  TEST_ASSERT_TRUE(UplinkSend::kNone == scheduler.decide(step, 1030));
  step.stickXPercent = 2;
  TEST_ASSERT_TRUE(UplinkSend::kAnalogChange == scheduler.decide(step, 1030));
}

// A moving stick can't send more than one packet per kMinGapMs.
void test_changes_are_spaced_by_the_minimum_gap() {
  UplinkScheduler scheduler;
  UplinkPacket state;
  unsigned long now = 0;
  int sends = 0;
  for (int i = 0; i < 1000; ++i) {  // 1 s of 1 ms passes, stick sweeping
    state.stickXPercent = static_cast<int8_t>((i / 2) % 100);
    if (scheduler.decide(state, now) != UplinkSend::kNone) {
      scheduler.markSent(state, now);
      ++sends;
    }
    ++now;
  }
  TEST_ASSERT_TRUE(sends <= 1000 / static_cast<int>(UplinkScheduler::kMinGapMs) + 1);
  TEST_ASSERT_TRUE(sends >= 1000 / static_cast<int>(UplinkScheduler::kMinGapMs) - 1);
}

void test_imu_and_battery_changes_ride_the_stream() {
  UplinkScheduler scheduler = afterSending(UplinkPacket());
  UplinkPacket other;
  other.batteryPercent = 99;
  other.pitchDeg = 30;
  other.rateDeciDps[2] = 500;
  TEST_ASSERT_TRUE(UplinkSend::kNone == scheduler.decide(other, 1030));
}

void test_button_change_wins_over_analog_in_the_same_pass() {
  UplinkScheduler scheduler = afterSending(UplinkPacket());
  UplinkPacket both;
  both.buttonMask = 0x0001;
  both.stickXPercent = 50;
  TEST_ASSERT_TRUE(UplinkSend::kButtonChange == scheduler.decide(both, 1025));
}

void test_millis_wraparound() {
  UplinkScheduler scheduler;
  const unsigned long nearWrap = static_cast<unsigned long>(-1) - 10;
  scheduler.markSent(UplinkPacket(), nearWrap);
  TEST_ASSERT_TRUE(UplinkSend::kNone == scheduler.decide(UplinkPacket(), nearWrap + 20));
  TEST_ASSERT_TRUE(UplinkSend::kStream == scheduler.decide(UplinkPacket(), nearWrap + 50));
}

void test_stream_is_not_reliable() {
  TEST_ASSERT_FALSE(UplinkScheduler::isReliable(UplinkSend::kStream));
  TEST_ASSERT_FALSE(UplinkScheduler::isReliable(UplinkSend::kNone));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_first_call_sends);
  RUN_TEST(test_unchanged_state_streams_every_50_ms);
  RUN_TEST(test_button_change_sends_early_and_reliably);
  RUN_TEST(test_stick_or_trigger_change_sends_early_unreliably);
  RUN_TEST(test_small_analog_wobble_is_not_a_change);
  RUN_TEST(test_change_is_measured_from_the_last_sent_state);
  RUN_TEST(test_changes_are_spaced_by_the_minimum_gap);
  RUN_TEST(test_imu_and_battery_changes_ride_the_stream);
  RUN_TEST(test_button_change_wins_over_analog_in_the_same_pass);
  RUN_TEST(test_millis_wraparound);
  RUN_TEST(test_stream_is_not_reliable);
  return UNITY_END();
}
