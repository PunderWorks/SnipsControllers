#include <unity.h>

#include "power_button_gestures.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

// Drives the detector like loop() does: one update every 5 ms.
class Driver {
 public:
  // Starts with the button released, already past boot.
  Driver() { hold(false, 100); }

  // Feeds `pressed` for `ms`, returning true if a double press fired.
  bool hold(bool pressed, unsigned long ms) {
    bool fired = false;
    const unsigned long end = now_ + ms;
    for (; now_ < end; now_ += 5) {
      if (detector_.update(pressed, now_)) fired = true;
    }
    return fired;
  }

  PowerButtonDoublePress detector_;
  unsigned long now_ = 0;
};

// The debouncer needs 20 ms of a steady state, so allow a little extra on
// each edge. Durations below are as the user presses, not as debounced.
constexpr unsigned long kTap = 150;
constexpr unsigned long kShortGap = 150;

}  // namespace

void test_double_tap_fires_once_on_second_release() {
  Driver d;
  TEST_ASSERT_FALSE(d.hold(true, kTap));
  TEST_ASSERT_FALSE(d.hold(false, kShortGap));
  TEST_ASSERT_FALSE(d.hold(true, kTap));  // not yet: fires on release
  TEST_ASSERT_TRUE(d.hold(false, 100));
  TEST_ASSERT_FALSE(d.hold(false, 500));
}

void test_single_tap_does_nothing() {
  Driver d;
  d.hold(true, kTap);
  TEST_ASSERT_FALSE(d.hold(false, 2000));
}

void test_second_tap_too_late_does_not_fire() {
  Driver d;
  d.hold(true, kTap);
  d.hold(false, PowerButtonDoublePress::kMaxGapMs + 100);
  d.hold(true, kTap);
  TEST_ASSERT_FALSE(d.hold(false, 100));
}

// A late second tap starts a new attempt, so a third quick tap completes it.
void test_late_tap_becomes_the_first_of_a_new_double() {
  Driver d;
  d.hold(true, kTap);
  d.hold(false, PowerButtonDoublePress::kMaxGapMs + 100);
  d.hold(true, kTap);
  d.hold(false, kShortGap);
  d.hold(true, kTap);
  TEST_ASSERT_TRUE(d.hold(false, 100));
}

void test_long_first_press_does_not_count() {
  Driver d;
  d.hold(true, PowerButtonDoublePress::kMaxPressMs + 100);
  d.hold(false, kShortGap);
  d.hold(true, kTap);
  TEST_ASSERT_FALSE(d.hold(false, 100));
}

// A second press that turns into the 3 s shutdown hold never opens the
// menu on the way.
void test_second_press_held_long_does_not_fire() {
  Driver d;
  d.hold(true, kTap);
  d.hold(false, kShortGap);
  TEST_ASSERT_FALSE(d.hold(true, 3000));
  TEST_ASSERT_FALSE(d.hold(false, 100));
}

void test_three_quick_taps_fire_once() {
  Driver d;
  d.hold(true, kTap);
  d.hold(false, kShortGap);
  d.hold(true, kTap);
  TEST_ASSERT_TRUE(d.hold(false, kShortGap));
  d.hold(true, kTap);
  TEST_ASSERT_FALSE(d.hold(false, 500));
}

void test_two_double_taps_fire_twice() {
  Driver d;
  d.hold(true, kTap);
  d.hold(false, kShortGap);
  d.hold(true, kTap);
  TEST_ASSERT_TRUE(d.hold(false, 600));
  d.hold(true, kTap);
  d.hold(false, kShortGap);
  d.hold(true, kTap);
  TEST_ASSERT_TRUE(d.hold(false, 100));
}

// The press that powered the controller on is still held at boot; its
// release must not count as the first tap of a double press.
void test_boot_press_is_ignored() {
  PowerButtonDoublePress detector;
  unsigned long now = 0;
  bool fired = false;
  // Held from boot for a short while, as when switching on with a tap.
  for (; now < 100; now += 5) fired |= detector.update(true, now);
  for (unsigned long end = now + kShortGap; now < end; now += 5) {
    fired |= detector.update(false, now);
  }
  for (unsigned long end = now + kTap; now < end; now += 5) {
    fired |= detector.update(true, now);
  }
  for (unsigned long end = now + 100; now < end; now += 5) {
    fired |= detector.update(false, now);
  }
  TEST_ASSERT_FALSE(fired);
}

// Bouncing open briefly while the boot press is still held doesn't arm
// the detector early.
void test_bounce_during_boot_press_does_not_arm() {
  PowerButtonDoublePress detector;
  unsigned long now = 0;
  bool fired = false;
  auto run = [&](bool pressed, unsigned long ms) {
    for (unsigned long i = 0; i < ms; i += 5, now += 5) {
      fired |= detector.update(pressed, now);
    }
  };
  run(true, 30);
  run(false, 10);  // bounce
  run(true, 60);
  run(false, kShortGap);  // boot press released
  run(true, kTap);
  run(false, 100);
  TEST_ASSERT_FALSE(fired);
}

// Bounce shorter than the debounce time isn't read as extra taps.
void test_contact_bounce_is_not_a_double_press() {
  Driver d;
  d.hold(true, 10);
  d.hold(false, 5);
  d.hold(true, 10);
  d.hold(false, 5);
  d.hold(true, kTap);
  TEST_ASSERT_FALSE(d.hold(false, 600));
}

void test_works_across_millis_wraparound() {
  PowerButtonDoublePress detector;
  unsigned long now = static_cast<unsigned long>(-200);
  bool fired = false;
  auto run = [&](bool pressed, unsigned long ms) {
    for (unsigned long i = 0; i < ms; i += 5, now += 5) {
      fired |= detector.update(pressed, now);
    }
  };
  run(false, 100);
  run(true, kTap);
  run(false, kShortGap);
  run(true, kTap);
  run(false, 100);
  TEST_ASSERT_TRUE(fired);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_double_tap_fires_once_on_second_release);
  RUN_TEST(test_single_tap_does_nothing);
  RUN_TEST(test_second_tap_too_late_does_not_fire);
  RUN_TEST(test_late_tap_becomes_the_first_of_a_new_double);
  RUN_TEST(test_long_first_press_does_not_count);
  RUN_TEST(test_second_press_held_long_does_not_fire);
  RUN_TEST(test_three_quick_taps_fire_once);
  RUN_TEST(test_two_double_taps_fire_twice);
  RUN_TEST(test_boot_press_is_ignored);
  RUN_TEST(test_bounce_during_boot_press_does_not_arm);
  RUN_TEST(test_contact_bounce_is_not_a_double_press);
  RUN_TEST(test_works_across_millis_wraparound);
  return UNITY_END();
}
