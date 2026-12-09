#include <unity.h>

#include "espnow_scan.h"

void setUp(void) {}
void tearDown(void) {}

void test_idle_until_started() {
  EspNowScan scan;
  TEST_ASSERT_FALSE(scan.scanning());
  TEST_ASSERT_EQUAL_UINT8(0, scan.update(1000));
}

void test_hops_every_channel_twice_then_ends() {
  EspNowScan scan;
  unsigned long now = 5000;
  scan.start(now);
  TEST_ASSERT_TRUE(scan.scanning());
  for (int pass = 0; pass < EspNowScan::kPasses; ++pass) {
    for (int channel = 1; channel <= EspNowScan::kChannels; ++channel) {
      TEST_ASSERT_EQUAL_UINT8(channel, scan.update(now));
      // Stays put for the dwell.
      TEST_ASSERT_EQUAL_UINT8(0, scan.update(now + EspNowScan::kDwellMs - 1));
      now += EspNowScan::kDwellMs;
    }
  }
  TEST_ASSERT_TRUE(scan.scanning());  // the last channel's dwell just ended
  TEST_ASSERT_EQUAL_UINT8(0, scan.update(now));
  TEST_ASSERT_FALSE(scan.scanning());
}

void test_stop_ends_it_and_start_begins_again() {
  EspNowScan scan;
  scan.start(0);
  scan.update(0);
  scan.update(EspNowScan::kDwellMs);
  scan.stop();
  TEST_ASSERT_FALSE(scan.scanning());
  TEST_ASSERT_EQUAL_UINT8(0, scan.update(10 * EspNowScan::kDwellMs));
  scan.start(20000);
  TEST_ASSERT_EQUAL_UINT8(1, scan.update(20000));
}

// millis() wraps after about 49 days; the hop timing must not stall.
void test_hops_across_a_millis_wrap() {
  EspNowScan scan;
  const unsigned long start = static_cast<unsigned long>(-50);
  scan.start(start);
  TEST_ASSERT_EQUAL_UINT8(1, scan.update(start));
  TEST_ASSERT_EQUAL_UINT8(2, scan.update(start + EspNowScan::kDwellMs));
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_idle_until_started);
  RUN_TEST(test_hops_every_channel_twice_then_ends);
  RUN_TEST(test_stop_ends_it_and_start_begins_again);
  RUN_TEST(test_hops_across_a_millis_wrap);
  return UNITY_END();
}
