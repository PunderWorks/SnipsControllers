#include <unity.h>

#include "diagnostics_log.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

constexpr DroidLinkType kXbee = DroidLinkType::kXbee;

DiagnosticsLog freshLog(unsigned long nowMs = 0) {
  DiagnosticsLog log;
  log.begin(DiagnosticsSession(), DiagnosticsTotals(), BootCause::kPowerOn,
            nowMs);
  return log;
}

}  // namespace

void test_session_end_from_boot_cause() {
  TEST_ASSERT_EQUAL(SessionEnd::kPoweredOff,
                    sessionEndFor(BootCause::kPowerOn, true));
  // The rail came up from nothing with no shutdown first: the cell, the
  // latch or a pull, not the power button.
  TEST_ASSERT_EQUAL(SessionEnd::kPowerLost,
                    sessionEndFor(BootCause::kPowerOn, false));
  TEST_ASSERT_EQUAL(SessionEnd::kBrownout,
                    sessionEndFor(BootCause::kBrownout, false));
  TEST_ASSERT_EQUAL(SessionEnd::kWatchdog,
                    sessionEndFor(BootCause::kWatchdog, false));
  TEST_ASSERT_EQUAL(SessionEnd::kCrash, sessionEndFor(BootCause::kPanic, false));
  TEST_ASSERT_EQUAL(SessionEnd::kRestarted,
                    sessionEndFor(BootCause::kSoftware, false));
  TEST_ASSERT_EQUAL(SessionEnd::kReset, sessionEndFor(BootCause::kOther, false));
  TEST_ASSERT_EQUAL(SessionEnd::kPoweredOff,
                    sessionEndFor(BootCause::kOther, true));
}

void test_session_end_text() {
  TEST_ASSERT_EQUAL_STRING("No record", sessionEndText(SessionEnd::kNone));
  TEST_ASSERT_EQUAL_STRING("Powered off",
                           sessionEndText(SessionEnd::kPoweredOff));
  TEST_ASSERT_EQUAL_STRING("Power lost", sessionEndText(SessionEnd::kPowerLost));
  TEST_ASSERT_EQUAL_STRING("Brownout", sessionEndText(SessionEnd::kBrownout));
  TEST_ASSERT_EQUAL_STRING("Watchdog", sessionEndText(SessionEnd::kWatchdog));
  TEST_ASSERT_EQUAL_STRING("Crash", sessionEndText(SessionEnd::kCrash));
  TEST_ASSERT_EQUAL_STRING("Restarted", sessionEndText(SessionEnd::kRestarted));
  TEST_ASSERT_EQUAL_STRING("Reset", sessionEndText(SessionEnd::kReset));
}

void test_first_boot_has_no_previous_session() {
  DiagnosticsLog log = freshLog();
  TEST_ASSERT_FALSE(log.hasPrevious());
  TEST_ASSERT_EQUAL(SessionEnd::kNone, log.previousEnd());
  TEST_ASSERT_FALSE(log.consumeTotalsSaveDue());
  TEST_ASSERT_EQUAL_UINT32(1, log.current(0).id);
}

void test_counts_a_drop_only_after_the_droid_was_heard() {
  DiagnosticsLog log = freshLog();
  // Not heard yet: a droid that's off at power-on isn't a drop.
  for (unsigned long t = 0; t < 20000; t += 100) log.update(true, false, kXbee, t);
  TEST_ASSERT_EQUAL_UINT16(0, log.current(20000).drops);
  log.update(true, true, kXbee, 20000);
  log.update(true, false, kXbee, 25000);
  log.update(true, false, kXbee, 26000);
  TEST_ASSERT_EQUAL_UINT16(1, log.current(26000).drops);
}

void test_longest_gap_includes_an_open_gap_and_keeps_the_longest() {
  DiagnosticsLog log = freshLog();
  log.update(true, true, kXbee, 0);
  log.update(true, false, kXbee, 10000);
  // Still open: counted up to now.
  TEST_ASSERT_EQUAL_UINT32(7, log.current(17000).longestGapS);
  log.update(true, true, kXbee, 40000);  // 30 s gap
  log.update(true, false, kXbee, 50000);
  log.update(true, true, kXbee, 55000);  // 5 s gap
  const DiagnosticsSession s = log.current(60000);
  TEST_ASSERT_EQUAL_UINT16(2, s.drops);
  TEST_ASSERT_EQUAL_UINT32(30, s.longestGapS);
  TEST_ASSERT_EQUAL_UINT32(60, s.uptimeS);
}

void test_sleep_closes_the_gap_and_waking_is_not_a_drop() {
  DiagnosticsLog log = freshLog();
  log.update(true, true, kXbee, 0);
  log.update(true, false, kXbee, 1000);
  log.update(false, false, kXbee, 4000);  // radio sleeps
  log.update(false, false, kXbee, 600000);
  TEST_ASSERT_EQUAL_UINT32(3, log.current(600000).longestGapS);
  log.update(true, false, kXbee, 600100);  // wakes, not heard yet
  TEST_ASSERT_EQUAL_UINT16(1, log.current(600100).drops);
}

void test_changing_droid_is_not_a_drop() {
  DiagnosticsLog log = freshLog();
  log.update(true, true, kXbee, 0);
  log.onDroidChanged();
  log.update(true, false, kXbee, 6000);
  TEST_ASSERT_EQUAL_UINT16(0, log.current(6000).drops);
}

void test_records_the_link_and_xbee_resets_by_reason() {
  DiagnosticsLog log = freshLog();
  log.update(true, true, DroidLinkType::kEspNow, 0);
  log.onXbeeReset(XbeeResetReason::kUnresponsive);
  log.onXbeeReset(XbeeResetReason::kUnresponsive);
  log.onXbeeReset(XbeeResetReason::kSilent);
  const DiagnosticsSession s = log.current(0);
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DroidLinkType::kEspNow),
                          s.linkType);
  TEST_ASSERT_EQUAL_UINT16(2, s.xbeeHungResets);
  TEST_ASSERT_EQUAL_UINT16(1, s.xbeeSilentResets);
}

void test_keeps_the_lowest_plausible_battery_reading() {
  DiagnosticsLog log = freshLog();
  log.onBatteryMillivolts(0);  // no reading
  TEST_ASSERT_EQUAL_UINT16(0, log.current(0).minBatteryMv);
  log.onBatteryMillivolts(3900);
  log.onBatteryMillivolts(3620);
  log.onBatteryMillivolts(3800);
  log.onBatteryMillivolts(500);     // not a cell
  log.onBatteryMillivolts(70000);   // nonsense
  TEST_ASSERT_EQUAL_UINT16(3620, log.current(0).minBatteryMv);
}

void test_shutdown_record_is_marked_clean() {
  DiagnosticsLog log = freshLog();
  TEST_ASSERT_EQUAL_UINT8(0, log.current(5000).cleanShutdown);
  const DiagnosticsSession s = log.shutdownRecord(5000);
  TEST_ASSERT_EQUAL_UINT8(1, s.cleanShutdown);
  TEST_ASSERT_EQUAL_UINT32(5, s.uptimeS);
}

void test_saves_at_once_then_after_events_and_periodically() {
  DiagnosticsLog log = freshLog(1000);
  // At once, so a crash early on doesn't leave the last session's record
  // looking like this one.
  TEST_ASSERT_TRUE(log.consumeSaveDue(1000));
  TEST_ASSERT_FALSE(log.consumeSaveDue(2000));
  // An event, but too soon after the last save.
  log.onXbeeReset(XbeeResetReason::kSilent);
  TEST_ASSERT_FALSE(log.consumeSaveDue(5000));
  TEST_ASSERT_TRUE(log.consumeSaveDue(11000));
  TEST_ASSERT_FALSE(log.consumeSaveDue(11000 + DiagnosticsLog::kPeriodicSaveMs - 1));
  TEST_ASSERT_TRUE(log.consumeSaveDue(11000 + DiagnosticsLog::kPeriodicSaveMs));
}

void test_previous_session_is_added_to_the_totals_once() {
  DiagnosticsSession stored;
  stored.id = 7;
  stored.drops = 3;
  stored.longestGapS = 90;
  stored.xbeeHungResets = 2;
  stored.xbeeSilentResets = 1;
  stored.minBatteryMv = 3500;
  DiagnosticsTotals totals;
  totals.lastAddedId = 6;
  totals.sessions = 4;
  totals.drops = 1;
  totals.longestGapS = 200;
  totals.minBatteryMv = 3700;

  DiagnosticsLog log;
  log.begin(stored, totals, BootCause::kBrownout, 0);
  TEST_ASSERT_TRUE(log.hasPrevious());
  TEST_ASSERT_EQUAL(SessionEnd::kBrownout, log.previousEnd());
  TEST_ASSERT_EQUAL_UINT16(3, log.previous().drops);
  TEST_ASSERT_TRUE(log.consumeTotalsSaveDue());
  TEST_ASSERT_FALSE(log.consumeTotalsSaveDue());
  const DiagnosticsTotals &t = log.totals();
  TEST_ASSERT_EQUAL_UINT32(7, t.lastAddedId);
  TEST_ASSERT_EQUAL_UINT16(5, t.sessions);
  TEST_ASSERT_EQUAL_UINT16(4, t.drops);
  TEST_ASSERT_EQUAL_UINT32(200, t.longestGapS);
  TEST_ASSERT_EQUAL_UINT16(2, t.xbeeHungResets);
  TEST_ASSERT_EQUAL_UINT16(1, t.xbeeSilentResets);
  TEST_ASSERT_EQUAL_UINT16(3500, t.minBatteryMv);
  TEST_ASSERT_EQUAL_UINT16(1, t.brownouts);
  TEST_ASSERT_EQUAL_UINT32(8, log.current(0).id);

  // A reset before this session was saved boots with the same record and
  // totals that already have it: not added twice.
  DiagnosticsLog again;
  again.begin(stored, log.totals(), BootCause::kPowerOn, 0);
  TEST_ASSERT_FALSE(again.consumeTotalsSaveDue());
  TEST_ASSERT_EQUAL_UINT16(5, again.totals().sessions);
  TEST_ASSERT_EQUAL_UINT32(8, again.current(0).id);
}

void test_bad_endings_are_counted() {
  DiagnosticsTotals t;
  DiagnosticsSession s;
  s.id = 1;
  s.longestGapS = 50;
  addToTotals(s, SessionEnd::kPowerLost, &t);
  addToTotals(s, SessionEnd::kCrash, &t);
  addToTotals(s, SessionEnd::kWatchdog, &t);
  addToTotals(s, SessionEnd::kPoweredOff, &t);
  TEST_ASSERT_EQUAL_UINT16(4, t.sessions);
  TEST_ASSERT_EQUAL_UINT16(1, t.powerLost);
  TEST_ASSERT_EQUAL_UINT16(2, t.crashes);
  TEST_ASSERT_EQUAL_UINT16(0, t.brownouts);
  TEST_ASSERT_EQUAL_UINT32(50, t.longestGapS);
}

void test_totals_saturate_instead_of_wrapping() {
  DiagnosticsTotals t;
  t.drops = UINT16_MAX - 1;
  DiagnosticsSession s;
  s.id = 1;
  s.drops = 10;
  addToTotals(s, SessionEnd::kNone, &t);
  TEST_ASSERT_EQUAL_UINT16(UINT16_MAX, t.drops);
}

void test_clear_starts_everything_over() {
  DiagnosticsSession stored;
  stored.id = 3;
  stored.drops = 4;
  DiagnosticsLog log;
  log.begin(stored, DiagnosticsTotals(), BootCause::kPowerOn, 0);
  log.consumeSaveDue(0);
  log.consumeTotalsSaveDue();
  log.update(true, true, kXbee, 0);
  log.update(true, false, kXbee, 1000);
  log.onXbeeReset(XbeeResetReason::kSilent);

  log.clear();
  TEST_ASSERT_FALSE(log.hasPrevious());
  TEST_ASSERT_EQUAL(SessionEnd::kNone, log.previousEnd());
  TEST_ASSERT_EQUAL_UINT16(0, log.totals().sessions);
  const DiagnosticsSession s = log.current(60000);
  TEST_ASSERT_EQUAL_UINT16(0, s.drops);
  TEST_ASSERT_EQUAL_UINT16(0, s.xbeeSilentResets);
  TEST_ASSERT_EQUAL_UINT32(0, s.longestGapS);
  TEST_ASSERT_EQUAL_UINT32(60, s.uptimeS);  // the uptime keeps going
  TEST_ASSERT_EQUAL_UINT32(4, s.id);
  // Both records are written again at once.
  TEST_ASSERT_TRUE(log.consumeTotalsSaveDue());
  TEST_ASSERT_TRUE(log.consumeSaveDue(60000));

  // Next boot: this session is added to the cleared totals as the only one.
  DiagnosticsLog next;
  next.begin(s, log.totals(), BootCause::kPowerOn, 0);
  TEST_ASSERT_EQUAL_UINT16(1, next.totals().sessions);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_session_end_from_boot_cause);
  RUN_TEST(test_session_end_text);
  RUN_TEST(test_first_boot_has_no_previous_session);
  RUN_TEST(test_counts_a_drop_only_after_the_droid_was_heard);
  RUN_TEST(test_longest_gap_includes_an_open_gap_and_keeps_the_longest);
  RUN_TEST(test_sleep_closes_the_gap_and_waking_is_not_a_drop);
  RUN_TEST(test_changing_droid_is_not_a_drop);
  RUN_TEST(test_records_the_link_and_xbee_resets_by_reason);
  RUN_TEST(test_keeps_the_lowest_plausible_battery_reading);
  RUN_TEST(test_shutdown_record_is_marked_clean);
  RUN_TEST(test_saves_at_once_then_after_events_and_periodically);
  RUN_TEST(test_previous_session_is_added_to_the_totals_once);
  RUN_TEST(test_bad_endings_are_counted);
  RUN_TEST(test_totals_saturate_instead_of_wrapping);
  RUN_TEST(test_clear_starts_everything_over);
  return UNITY_END();
}
