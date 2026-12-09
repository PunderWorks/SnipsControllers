#include <unity.h>

#include "mac_address.h"

void setUp(void) {}
void tearDown(void) {}

void test_parse_and_format_round_trip() {
  uint8_t mac[6];
  TEST_ASSERT_TRUE(MacAddress::parse("a1B2c3D4e5F6", mac));
  const uint8_t expected[6] = {0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, mac, 6);
  char hex[13];
  MacAddress::format(mac, hex);
  TEST_ASSERT_EQUAL_STRING("A1B2C3D4E5F6", hex);
}

void test_parse_rejects_bad_input_and_leaves_out_alone() {
  uint8_t mac[6] = {1, 2, 3, 4, 5, 6};
  const uint8_t untouched[6] = {1, 2, 3, 4, 5, 6};
  TEST_ASSERT_FALSE(MacAddress::parse(nullptr, mac));
  TEST_ASSERT_FALSE(MacAddress::parse("", mac));
  TEST_ASSERT_FALSE(MacAddress::parse("A1B2C3D4E5", mac));      // short
  TEST_ASSERT_FALSE(MacAddress::parse("A1B2C3D4E5F6A", mac));   // long
  TEST_ASSERT_FALSE(MacAddress::parse("A1:B2:C3:D4:E5", mac));  // separators
  TEST_ASSERT_FALSE(MacAddress::parse("A1B2C3D4E5G6", mac));    // not hex
  TEST_ASSERT_FALSE(MacAddress::parse("A1B2C3D4E5FG", mac));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(untouched, mac, 6);
}

void test_is_unicast() {
  const uint8_t device[6] = {0x24, 0x0A, 0xC4, 0x00, 0x00, 0x01};
  const uint8_t zero[6] = {};
  const uint8_t broadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  const uint8_t multicast[6] = {0x01, 0x00, 0x5E, 0x00, 0x00, 0x01};
  TEST_ASSERT_TRUE(MacAddress::isUnicast(device));
  TEST_ASSERT_FALSE(MacAddress::isUnicast(zero));
  TEST_ASSERT_FALSE(MacAddress::isUnicast(broadcast));
  TEST_ASSERT_FALSE(MacAddress::isUnicast(multicast));
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_parse_and_format_round_trip);
  RUN_TEST(test_parse_rejects_bad_input_and_leaves_out_alone);
  RUN_TEST(test_is_unicast);
  return UNITY_END();
}
