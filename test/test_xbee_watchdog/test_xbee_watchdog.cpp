#include <unity.h>

#include <cstring>

#include "xbee_watchdog.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

using Action = XbeeWatchdogAction;

// Runs update() each 100 ms from `from` until it asks for something,
// answering probes with `answer`. Returns the first reset and its time.
Action runUntilReset(XbeeWatchdog *watchdog, unsigned long from, bool answer,
                     unsigned long *outAt) {
  for (unsigned long now = from; now < from + 1000000; now += 100) {
    const Action action = watchdog->update(true, false, now);
    if (action == Action::kProbe) {
      watchdog->onProbeResult(answer, now);
    } else if (action != Action::kNone) {
      *outAt = now;
      return action;
    }
  }
  *outAt = 0;
  return Action::kNone;
}

}  // namespace

void test_does_nothing_while_downlinks_arrive() {
  XbeeWatchdog watchdog;
  for (unsigned long now = 0; now < 120000; now += 100) {
    TEST_ASSERT_EQUAL(Action::kNone, watchdog.update(true, true, now));
  }
}

void test_does_nothing_while_not_watching() {
  XbeeWatchdog watchdog;
  for (unsigned long now = 0; now < 120000; now += 100) {
    TEST_ASSERT_EQUAL(Action::kNone, watchdog.update(false, false, now));
  }
}

void test_probes_once_quiet_then_at_the_interval() {
  XbeeWatchdog watchdog;
  watchdog.update(true, true, 1000);
  TEST_ASSERT_EQUAL(Action::kNone, watchdog.update(true, false, 5999));
  TEST_ASSERT_EQUAL(Action::kProbe, watchdog.update(true, false, 6000));
  watchdog.onProbeResult(true, 6000);
  TEST_ASSERT_EQUAL(Action::kNone, watchdog.update(true, false, 10999));
  TEST_ASSERT_EQUAL(Action::kProbe, watchdog.update(true, false, 11000));
}

// The case from the first event: a module that stops answering stayed
// stuck until a power cycle.
void test_resets_a_module_that_stops_answering() {
  XbeeWatchdog watchdog;
  watchdog.update(true, true, 0);
  unsigned long at = 0;
  TEST_ASSERT_EQUAL(Action::kResetUnresponsive,
                    runUntilReset(&watchdog, 100, /*answer=*/false, &at));
  // Probes at 5 s and 10 s both missed.
  TEST_ASSERT_EQUAL_UINT32(10100, at);
  watchdog.onReset(XbeeResetReason::kUnresponsive, at);
  TEST_ASSERT_EQUAL_UINT32(1, watchdog.resetCount());
  TEST_ASSERT_EQUAL(XbeeResetReason::kUnresponsive, watchdog.lastResetReason());
}

void test_one_missed_probe_is_not_enough() {
  XbeeWatchdog watchdog;
  watchdog.update(true, true, 0);
  TEST_ASSERT_EQUAL(Action::kProbe, watchdog.update(true, false, 5000));
  watchdog.onProbeResult(false, 5000);
  TEST_ASSERT_EQUAL(Action::kProbe, watchdog.update(true, false, 10000));
  watchdog.onProbeResult(true, 10000);
  TEST_ASSERT_EQUAL(0, watchdog.missedProbes());
  TEST_ASSERT_EQUAL(Action::kNone, watchdog.update(true, false, 10100));
}

void test_resets_a_module_that_answers_but_brings_no_downlinks() {
  XbeeWatchdog watchdog;
  watchdog.update(true, true, 0);
  unsigned long at = 0;
  TEST_ASSERT_EQUAL(Action::kResetSilent,
                    runUntilReset(&watchdog, 100, /*answer=*/true, &at));
  TEST_ASSERT_EQUAL_UINT32(XbeeWatchdog::kSilentBeforeResetMs, at);
}

void test_repeated_resets_back_off_up_to_the_cap() {
  XbeeWatchdog watchdog;
  watchdog.update(true, true, 0);
  unsigned long start = 0;
  const unsigned long silentWaits[] = {30000, 60000, 120000, 240000, 240000};
  for (unsigned long wait : silentWaits) {
    unsigned long at = 0;
    TEST_ASSERT_EQUAL(Action::kResetSilent,
                      runUntilReset(&watchdog, start + 100, true, &at));
    TEST_ASSERT_EQUAL_UINT32(start + wait, at);
    watchdog.onReset(XbeeResetReason::kSilent, at);
    start = at;
  }
}

void test_unanswered_probes_back_off_after_a_reset() {
  XbeeWatchdog watchdog;
  watchdog.update(true, true, 0);
  watchdog.onReset(XbeeResetReason::kUnresponsive, 0);
  // The first probe waits 10 s now, giving the module time to boot.
  TEST_ASSERT_EQUAL(Action::kNone, watchdog.update(true, false, 9999));
  TEST_ASSERT_EQUAL(Action::kProbe, watchdog.update(true, false, 10000));
}

void test_a_downlink_starts_the_waits_over() {
  XbeeWatchdog watchdog;
  watchdog.update(true, true, 0);
  watchdog.onReset(XbeeResetReason::kSilent, 30000);
  watchdog.onReset(XbeeResetReason::kSilent, 90000);
  watchdog.update(true, true, 100000);
  unsigned long at = 0;
  TEST_ASSERT_EQUAL(Action::kResetSilent,
                    runUntilReset(&watchdog, 100100, true, &at));
  TEST_ASSERT_EQUAL_UINT32(130000, at);
  // The count is a session total, kept for the `xbee` command.
  TEST_ASSERT_EQUAL_UINT32(2, watchdog.resetCount());
}

// Waking the radio, or picking a droid, starts the quiet time fresh instead
// of counting the time asleep.
void test_quiet_time_restarts_when_watching_resumes() {
  XbeeWatchdog watchdog;
  watchdog.update(true, true, 0);
  watchdog.update(false, false, 1000);
  TEST_ASSERT_EQUAL(Action::kNone, watchdog.update(true, false, 600000));
  TEST_ASSERT_EQUAL(Action::kNone, watchdog.update(true, false, 604999));
  TEST_ASSERT_EQUAL(Action::kProbe, watchdog.update(true, false, 605000));
}

void test_never_connected_still_recovers() {
  XbeeWatchdog watchdog;
  unsigned long at = 0;
  TEST_ASSERT_EQUAL(Action::kNone, watchdog.update(true, false, 0));
  TEST_ASSERT_EQUAL(Action::kResetUnresponsive,
                    runUntilReset(&watchdog, 100, false, &at));
}

void test_handles_millis_wraparound() {
  XbeeWatchdog watchdog;
  const unsigned long start = static_cast<unsigned long>(-2000);
  watchdog.update(true, true, start);
  TEST_ASSERT_EQUAL(Action::kNone, watchdog.update(true, false, start + 4999));
  TEST_ASSERT_EQUAL(Action::kProbe, watchdog.update(true, false, start + 5000));
}

void test_reason_text() {
  TEST_ASSERT_EQUAL_STRING("none",
                           XbeeWatchdog::reasonText(XbeeResetReason::kNone));
  TEST_ASSERT_EQUAL_STRING(
      "not answering", XbeeWatchdog::reasonText(XbeeResetReason::kUnresponsive));
  TEST_ASSERT_EQUAL_STRING("no downlinks",
                           XbeeWatchdog::reasonText(XbeeResetReason::kSilent));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_does_nothing_while_downlinks_arrive);
  RUN_TEST(test_does_nothing_while_not_watching);
  RUN_TEST(test_probes_once_quiet_then_at_the_interval);
  RUN_TEST(test_resets_a_module_that_stops_answering);
  RUN_TEST(test_one_missed_probe_is_not_enough);
  RUN_TEST(test_resets_a_module_that_answers_but_brings_no_downlinks);
  RUN_TEST(test_repeated_resets_back_off_up_to_the_cap);
  RUN_TEST(test_unanswered_probes_back_off_after_a_reset);
  RUN_TEST(test_a_downlink_starts_the_waits_over);
  RUN_TEST(test_quiet_time_restarts_when_watching_resumes);
  RUN_TEST(test_never_connected_still_recovers);
  RUN_TEST(test_handles_millis_wraparound);
  RUN_TEST(test_reason_text);
  return UNITY_END();
}
