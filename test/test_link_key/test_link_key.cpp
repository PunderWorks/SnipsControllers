#include <unity.h>

#include <cstring>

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

// ---- text keys ----------------------------------------------------------------

void test_text_becomes_one_hex_byte_per_character() {
  char out[LinkKey::kHexLength + 1];
  TEST_ASSERT_TRUE(LinkKey::hexFromText("R2D2", out));
  TEST_ASSERT_EQUAL_STRING("52324432", out);
  TEST_ASSERT_TRUE(LinkKey::hexFromText("A B", out));  // inner space kept
  TEST_ASSERT_EQUAL_STRING("412042", out);
}

void test_sixteen_characters_fill_the_whole_key() {
  char out[LinkKey::kHexLength + 1];
  TEST_ASSERT_TRUE(LinkKey::hexFromText("ABCDEFGHIJKLMNOP", out));
  TEST_ASSERT_EQUAL_STRING("4142434445464748494A4B4C4D4E4F50", out);
  TEST_ASSERT_EQUAL_INT(LinkKey::kHexLength, std::strlen(out));
}

// An invisible trailing space must not make two keys differ.
void test_trailing_spaces_are_dropped() {
  char out[LinkKey::kHexLength + 1];
  TEST_ASSERT_TRUE(LinkKey::hexFromText("R2D2  ", out));
  TEST_ASSERT_EQUAL_STRING("52324432", out);
  // Sixteen characters plus trailing spaces still fit once trimmed.
  TEST_ASSERT_TRUE(LinkKey::hexFromText("ABCDEFGHIJKLMNOP ", out));
}

void test_bad_text_is_rejected_and_output_untouched() {
  char out[LinkKey::kHexLength + 1] = "untouched";
  TEST_ASSERT_FALSE(LinkKey::hexFromText(nullptr, out));
  TEST_ASSERT_FALSE(LinkKey::hexFromText("", out));
  TEST_ASSERT_FALSE(LinkKey::hexFromText("   ", out));
  TEST_ASSERT_FALSE(LinkKey::hexFromText("ABCDEFGHIJKLMNOPQ", out));  // 17
  TEST_ASSERT_EQUAL_STRING("untouched", out);
}

// Every key typed as text is a usable radio key (never all zero).
void test_text_keys_are_valid_radio_keys() {
  char hex[LinkKey::kHexLength + 1];
  char padded[LinkKey::kHexLength + 1];
  TEST_ASSERT_TRUE(LinkKey::hexFromText("0", hex));  // '0' is 0x30, not 0
  TEST_ASSERT_TRUE(LinkKey::normalize(hex, padded));
  TEST_ASSERT_EQUAL_STRING("00000000000000000000000000000030", padded);
}

void test_hex_reads_back_as_the_typed_text() {
  char text[LinkKey::kMaxTextLength + 1];
  TEST_ASSERT_TRUE(LinkKey::textFromHex("52324432", text));
  TEST_ASSERT_EQUAL_STRING("R2D2", text);
  TEST_ASSERT_TRUE(LinkKey::textFromHex("412042", text));
  TEST_ASSERT_EQUAL_STRING("A B", text);
  TEST_ASSERT_TRUE(LinkKey::textFromHex("5232", text));
  TEST_ASSERT_EQUAL_STRING("R2", text);
  TEST_ASSERT_TRUE(LinkKey::textFromHex("4a4b", text));  // lowercase hex ok
  TEST_ASSERT_EQUAL_STRING("JK", text);  // The dash is typeable too, so a key with one reads back as text.
  TEST_ASSERT_TRUE(LinkKey::textFromHex("52322D4432", text));
  TEST_ASSERT_EQUAL_STRING("R2-D2", text);
}

void test_round_trip_for_every_typeable_character() {
  const char typeable[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
  for (const char *c = typeable + 1; *c; ++c) {  // a lone space trims away
    char textIn[3] = {'X', *c, '\0'};
    char hex[LinkKey::kHexLength + 1];
    char textOut[LinkKey::kMaxTextLength + 1];
    TEST_ASSERT_TRUE(LinkKey::hexFromText(textIn, hex));
    TEST_ASSERT_TRUE(LinkKey::textFromHex(hex, textOut));
    TEST_ASSERT_EQUAL_STRING(textIn, textOut);
  }
}

// Keys saved as raw hex before text entry existed, which don't decode to
// typeable text, are shown as hex instead.
void test_hex_that_is_not_typed_text_is_refused() {
  char out[LinkKey::kMaxTextLength + 1] = "untouched";
  TEST_ASSERT_FALSE(LinkKey::textFromHex(nullptr, out));
  TEST_ASSERT_FALSE(LinkKey::textFromHex("", out));
  TEST_ASSERT_FALSE(LinkKey::textFromHex("C0FFEE", out));   // not printable
  TEST_ASSERT_FALSE(LinkKey::textFromHex("ABC", out));      // odd length
  TEST_ASSERT_FALSE(LinkKey::textFromHex("6162", out));     // "ab": lowercase
  TEST_ASSERT_FALSE(LinkKey::textFromHex("4120", out));     // trailing space
  TEST_ASSERT_FALSE(LinkKey::textFromHex("4G", out));       // not hex
  TEST_ASSERT_FALSE(
      LinkKey::textFromHex("414141414141414141414141414141414141", out));  // 36
  TEST_ASSERT_EQUAL_STRING("untouched", out);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_short_key_is_padded_and_uppercased);
  RUN_TEST(test_full_length_key_passes_through);
  RUN_TEST(test_rejects_bad_keys_and_leaves_output_alone);
  RUN_TEST(test_all_zero_key_is_rejected);
  RUN_TEST(test_hex_field_rejects_width_past_its_buffer);
  RUN_TEST(test_text_becomes_one_hex_byte_per_character);
  RUN_TEST(test_sixteen_characters_fill_the_whole_key);
  RUN_TEST(test_trailing_spaces_are_dropped);
  RUN_TEST(test_bad_text_is_rejected_and_output_untouched);
  RUN_TEST(test_text_keys_are_valid_radio_keys);
  RUN_TEST(test_hex_reads_back_as_the_typed_text);
  RUN_TEST(test_round_trip_for_every_typeable_character);
  RUN_TEST(test_hex_that_is_not_typed_text_is_refused);
  return UNITY_END();
}
