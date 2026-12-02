#include <unity.h>

#include "xbee_status.h"

void setUp(void) {}
void tearDown(void) {}

// Codes and meanings from Digi's XBee 3 Zigbee user guide, AI command.
void test_association_codes() {
  TEST_ASSERT_EQUAL_STRING("joined", XbeeStatus::associationText(0x00));
  TEST_ASSERT_EQUAL_STRING("scan found no PANs",
                           XbeeStatus::associationText(0x21));
  TEST_ASSERT_EQUAL_STRING("no valid PAN for SC and ID",
                           XbeeStatus::associationText(0x22));
  // The droid's coordinator closes its join window NJ seconds after it
  // starts (default 0xFE, 254 s).
  TEST_ASSERT_EQUAL_STRING("valid PAN found, but joining is disabled",
                           XbeeStatus::associationText(0x23));
  TEST_ASSERT_EQUAL_STRING("no joinable beacons found",
                           XbeeStatus::associationText(0x24));
  TEST_ASSERT_EQUAL_STRING("join attempt failed",
                           XbeeStatus::associationText(0x27));
  TEST_ASSERT_EQUAL_STRING("failed to start coordinator",
                           XbeeStatus::associationText(0x2A));
  TEST_ASSERT_EQUAL_STRING("checking for existing coordinator",
                           XbeeStatus::associationText(0x2B));
  TEST_ASSERT_EQUAL_STRING("secure join: attached, waiting for new link key",
                           XbeeStatus::associationText(0x40));
  TEST_ASSERT_EQUAL_STRING("secure join: received new link key",
                           XbeeStatus::associationText(0x41));
  TEST_ASSERT_EQUAL_STRING("secure join: failed to receive new link key",
                           XbeeStatus::associationText(0x44));
  TEST_ASSERT_EQUAL_STRING("joined device did not respond",
                           XbeeStatus::associationText(0xAB));
  TEST_ASSERT_EQUAL_STRING("secure join: no network key from trust center",
                           XbeeStatus::associationText(0xAD));
  TEST_ASSERT_EQUAL_STRING("secure join: preconfigured key required",
                           XbeeStatus::associationText(0xAF));
  TEST_ASSERT_EQUAL_STRING("initializing, no status yet",
                           XbeeStatus::associationText(0xFF));
}

void test_unlisted_code_is_unknown() {
  TEST_ASSERT_EQUAL_STRING("unknown status", XbeeStatus::associationText(0x01));
  TEST_ASSERT_EQUAL_STRING("unknown status", XbeeStatus::associationText(0x99));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_association_codes);
  RUN_TEST(test_unlisted_code_is_unknown);
  return UNITY_END();
}
