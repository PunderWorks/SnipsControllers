#include <unity.h>

#include "hex_field.h"
#include "link_key.h"

void setUp(void) {}
void tearDown(void) {}

void test_short_key_is_padded_and_uppercased() {
  char out[LinkKey::kHexLength + 1];
  TEST_ASSERT_TRUE(LinkKey::normalize("c0ffee", out));
  TEST_ASSERT_EQUAL_STRING("00000000000000000000000000C0FFEE", out);
}

void test_full_length_key_passes_through() {
  char out[LinkKey::kHexLength + 1];
  TEST_ASSERT_TRUE(
      LinkKey::normalize("0123456789abcdef0123456789ABCDEF", out));
  TEST_ASSERT_EQUAL_STRING("0123456789ABCDEF0123456789ABCDEF", out);
}

void test_rejects_bad_keys_and_leaves_output_alone() {
  char out[LinkKey::kHexLength + 1] = "untouched";
  TEST_ASSERT_FALSE(LinkKey::normalize(nullptr, out));
  TEST_ASSERT_FALSE(LinkKey::normalize("", out));
  TEST_ASSERT_FALSE(LinkKey::normalize("12G4", out));
  TEST_ASSERT_FALSE(
      LinkKey::normalize("0123456789ABCDEF0123456789ABCDEF0", out));  // 33
  TEST_ASSERT_EQUAL_STRING("untouched", out);
}

// KY=0 is the public well-known Zigbee key: no protection.
void test_all_zero_key_is_rejected() {
  char out[LinkKey::kHexLength + 1] = "untouched";
  TEST_ASSERT_FALSE(LinkKey::normalize("0", out));
  TEST_ASSERT_FALSE(LinkKey::normalize("00000000", out));
  TEST_ASSERT_EQUAL_STRING("untouched", out);
}

void test_hex_field_rejects_width_past_its_buffer() {
  char out[64];
  TEST_ASSERT_FALSE(HexField::normalize("1", HexField::kMaxWidth + 1, out));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_short_key_is_padded_and_uppercased);
  RUN_TEST(test_full_length_key_passes_through);
  RUN_TEST(test_rejects_bad_keys_and_leaves_output_alone);
  RUN_TEST(test_all_zero_key_is_rejected);
  RUN_TEST(test_hex_field_rejects_width_past_its_buffer);
  return UNITY_END();
}
