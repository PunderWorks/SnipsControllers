#include <unity.h>

#include "diagnostics_screen.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

ScreenBuffer render(DiagnosticsPage page, const DiagnosticsView &view,
                    bool confirmingClear = false) {
  ScreenBuffer screen;
  DiagnosticsScreen::render(page, view, confirmingClear, &screen);
  return screen;
}

}  // namespace

void test_format_seconds() {
  char out[12];
  DiagnosticsScreen::formatSeconds(45, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("45s", out);
  DiagnosticsScreen::formatSeconds(125, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("2m05s", out);
  DiagnosticsScreen::formatSeconds(3600 + 23 * 60 + 59, out, sizeof(out));
  TEST_ASSERT_EQUAL_STRING("1h23m", out);
}

void test_session_page() {
  DiagnosticsView view;
  view.session.uptimeS = 5000;
  view.session.linkType = static_cast<uint8_t>(DroidLinkType::kXbee);
  view.session.drops = 3;
  view.session.longestGapS = 45;
  view.session.xbeeHungResets = 2;
  view.session.minBatteryMv = 3625;
  const ScreenBuffer s = render(DiagnosticsPage::kSession, view);
  TEST_ASSERT_EQUAL_STRING("This session     1/4", s.line(0));
  TEST_ASSERT_EQUAL_STRING("Uptime: 1h23m", s.line(1));
  TEST_ASSERT_EQUAL_STRING("Link: XBee", s.line(2));
  TEST_ASSERT_EQUAL_STRING("Drops: 3", s.line(3));
  TEST_ASSERT_EQUAL_STRING("Longest gap: 45s", s.line(4));
  TEST_ASSERT_EQUAL_STRING("XBee hung: 2", s.line(5));
  TEST_ASSERT_EQUAL_STRING("Low battery: 3.62V", s.line(6));
  TEST_ASSERT_EQUAL_STRING("Up/Down: page", s.line(7));
}

void test_no_battery_reading_shows_dashes() {
  const ScreenBuffer s = render(DiagnosticsPage::kSession, DiagnosticsView());
  TEST_ASSERT_EQUAL_STRING("Low battery: --", s.line(6));
}

void test_xbee_page_without_a_carrier() {
  const ScreenBuffer s = render(DiagnosticsPage::kXbee, DiagnosticsView());
  TEST_ASSERT_EQUAL_STRING("XBee             2/4", s.line(0));
  TEST_ASSERT_EQUAL_STRING("Not fitted", s.line(1));
  TEST_ASSERT_EQUAL_STRING("", s.line(3));
}

void test_xbee_page_joined() {
  DiagnosticsView view;
  view.xbeeFitted = true;
  view.xbeeAiKnown = true;
  view.xbeeAi = 0x00;
  view.session.xbeeHungResets = 2;
  view.session.xbeeSilentResets = 1;
  const ScreenBuffer s = render(DiagnosticsPage::kXbee, view);
  TEST_ASSERT_EQUAL_STRING("AI 00: joined", s.line(1));
  TEST_ASSERT_EQUAL_STRING("", s.line(2));
  TEST_ASSERT_EQUAL_STRING("Resets this session", s.line(3));
  TEST_ASSERT_EQUAL_STRING("  Hung: 2", s.line(4));
  TEST_ASSERT_EQUAL_STRING("  Quiet: 1", s.line(5));
}

void test_xbee_page_wraps_a_long_status() {
  DiagnosticsView view;
  view.xbeeFitted = true;
  view.xbeeAiKnown = true;
  view.xbeeAi = 0x22;  // "no valid PAN for SC and ID"
  const ScreenBuffer s = render(DiagnosticsPage::kXbee, view);
  TEST_ASSERT_EQUAL_STRING("AI 22: no valid PAN", s.line(1));
  TEST_ASSERT_EQUAL_STRING("  for SC and ID", s.line(2));
}

void test_xbee_page_cuts_a_long_second_line() {
  DiagnosticsView view;
  view.xbeeFitted = true;
  view.xbeeAiKnown = true;
  view.xbeeAi = 0x40;  // "secure join: attached, waiting for new link key"
  const ScreenBuffer s = render(DiagnosticsPage::kXbee, view);
  TEST_ASSERT_EQUAL_STRING("AI 40: secure join:", s.line(1));
  TEST_ASSERT_EQUAL_STRING("  attached, waiting f", s.line(2));
}

void test_xbee_page_no_answer() {
  DiagnosticsView view;
  view.xbeeFitted = true;
  const ScreenBuffer s = render(DiagnosticsPage::kXbee, view);
  TEST_ASSERT_EQUAL_STRING("AI: no answer", s.line(1));
}

void test_previous_page_without_a_record() {
  const ScreenBuffer s = render(DiagnosticsPage::kPrevious, DiagnosticsView());
  TEST_ASSERT_EQUAL_STRING("Last session     3/4", s.line(0));
  TEST_ASSERT_EQUAL_STRING("No record", s.line(1));
}

void test_previous_page() {
  DiagnosticsView view;
  view.previousEnd = SessionEnd::kPowerLost;
  view.previous.id = 4;
  view.previous.uptimeS = 7800;
  view.previous.drops = 5;
  view.previous.longestGapS = 120;
  view.previous.xbeeHungResets = 1;
  view.previous.minBatteryMv = 3400;
  const ScreenBuffer s = render(DiagnosticsPage::kPrevious, view);
  TEST_ASSERT_EQUAL_STRING("Ended: Power lost", s.line(1));
  TEST_ASSERT_EQUAL_STRING("Uptime: 2h10m", s.line(2));
  TEST_ASSERT_EQUAL_STRING("Drops: 5", s.line(3));
  TEST_ASSERT_EQUAL_STRING("Longest gap: 2m00s", s.line(4));
  TEST_ASSERT_EQUAL_STRING("XBee hung: 1", s.line(5));
  TEST_ASSERT_EQUAL_STRING("Low battery: 3.40V", s.line(6));
}

void test_totals_page_includes_this_session() {
  DiagnosticsView view;
  view.totals.sessions = 5;
  view.totals.drops = 7;
  view.totals.longestGapS = 300;
  view.totals.xbeeHungResets = 3;
  view.totals.xbeeSilentResets = 4;
  view.totals.powerLost = 1;
  view.totals.brownouts = 2;
  view.totals.crashes = 0;
  view.totals.minBatteryMv = 3500;
  view.session.drops = 2;
  view.session.xbeeHungResets = 1;
  view.session.minBatteryMv = 3450;
  const ScreenBuffer s = render(DiagnosticsPage::kTotals, view);
  TEST_ASSERT_EQUAL_STRING("Since clear      4/4", s.line(0));
  TEST_ASSERT_EQUAL_STRING("Sessions 6, drops 9", s.line(1));
  TEST_ASSERT_EQUAL_STRING("Longest gap: 5m00s", s.line(2));
  TEST_ASSERT_EQUAL_STRING("XBee hung 4 quiet 4", s.line(3));
  TEST_ASSERT_EQUAL_STRING("Power lost: 1", s.line(4));
  TEST_ASSERT_EQUAL_STRING("Brownout 2, crash 0", s.line(5));
  TEST_ASSERT_EQUAL_STRING("Low battery: 3.45V", s.line(6));
  TEST_ASSERT_EQUAL_STRING("Enter: clear all", s.line(7));
}

void test_totals_page_asks_to_confirm_clear() {
  const ScreenBuffer s =
      render(DiagnosticsPage::kTotals, DiagnosticsView(), true);
  TEST_ASSERT_EQUAL_STRING("Enter again: clear", s.line(7));
}

void test_out_of_range_page_is_blank() {
  const ScreenBuffer s = render(DiagnosticsPage::kCount, DiagnosticsView());
  TEST_ASSERT_EQUAL_STRING("", s.line(0));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_format_seconds);
  RUN_TEST(test_session_page);
  RUN_TEST(test_no_battery_reading_shows_dashes);
  RUN_TEST(test_xbee_page_without_a_carrier);
  RUN_TEST(test_xbee_page_joined);
  RUN_TEST(test_xbee_page_wraps_a_long_status);
  RUN_TEST(test_xbee_page_cuts_a_long_second_line);
  RUN_TEST(test_xbee_page_no_answer);
  RUN_TEST(test_previous_page_without_a_record);
  RUN_TEST(test_previous_page);
  RUN_TEST(test_totals_page_includes_this_session);
  RUN_TEST(test_totals_page_asks_to_confirm_clear);
  RUN_TEST(test_out_of_range_page_is_blank);
  return UNITY_END();
}
