#include <unity.h>
#include <cstring>

#include "droid_store.h"

void setUp(void) {}
void tearDown(void) {}

void test_starts_empty() {
  DroidStore store;
  TEST_ASSERT_EQUAL_INT(0, store.count());
}

void test_add_appends_entry() {
  DroidStore store;
  TEST_ASSERT_TRUE(store.add("R2-D2", "0013A20041A7B3C2"));
  TEST_ASSERT_EQUAL_INT(1, store.count());
  TEST_ASSERT_EQUAL_STRING("R2-D2", store.at(0).name);
  TEST_ASSERT_EQUAL_STRING("0013A20041A7B3C2", store.at(0).panId);
}

void test_add_multiple_preserves_order() {
  DroidStore store;
  store.add("R2-D2", "1111111111111111");
  store.add("BB-8", "2222222222222222");
  TEST_ASSERT_EQUAL_STRING("R2-D2", store.at(0).name);
  TEST_ASSERT_EQUAL_STRING("BB-8", store.at(1).name);
}

void test_add_truncates_overly_long_fields() {
  DroidStore store;
  store.add("ThisNameIsWayTooLongForTheField", "0");
  TEST_ASSERT_EQUAL_INT(DroidEntry::kMaxNameLength,
                        std::strlen(store.at(0).name));
}

void test_add_fails_past_capacity() {
  DroidStore store;
  for (size_t i = 0; i < DroidStore::kMaxDroids; ++i) {
    TEST_ASSERT_TRUE(store.add("X", "0"));
  }
  TEST_ASSERT_FALSE(store.add("Overflow", "0"));
  TEST_ASSERT_EQUAL_INT(DroidStore::kMaxDroids, store.count());
}

void test_at_out_of_range_returns_empty_entry() {
  DroidStore store;
  store.add("R2-D2", "1111111111111111");
  TEST_ASSERT_EQUAL_STRING("", store.at(5).name);
}

void test_remove_shifts_subsequent_entries_down() {
  DroidStore store;
  store.add("R2-D2", "1111111111111111");
  store.add("BB-8", "2222222222222222");
  store.add("C-3PO", "3333333333333333");

  TEST_ASSERT_TRUE(store.remove(0));
  TEST_ASSERT_EQUAL_INT(2, store.count());
  TEST_ASSERT_EQUAL_STRING("BB-8", store.at(0).name);
  TEST_ASSERT_EQUAL_STRING("C-3PO", store.at(1).name);
}

void test_remove_out_of_range_is_noop() {
  DroidStore store;
  store.add("R2-D2", "1111111111111111");
  TEST_ASSERT_FALSE(store.remove(5));
  TEST_ASSERT_EQUAL_INT(1, store.count());
}

void test_find_by_pan_id_matches_short_saved_id_against_padded_query() {
  // Regression: the XBee reports "0000000000004133" but the user saved
  // "4133", so the boot-time droid-name lookup never found it.
  DroidStore store;
  store.add("R2-D2", "1111111111111111");
  store.add("BB-8", "4133");
  size_t index = 99;
  TEST_ASSERT_TRUE(store.findByPanId("0000000000004133", &index));
  TEST_ASSERT_EQUAL_INT(1, index);
}

void test_find_by_pan_id_returns_false_when_absent() {
  DroidStore store;
  store.add("R2-D2", "1111111111111111");
  size_t index = 99;
  TEST_ASSERT_FALSE(store.findByPanId("0000000000004133", &index));
  TEST_ASSERT_EQUAL_INT(99, index);
}

void test_add_defaults_to_no_encryption() {
  DroidStore store;
  store.add("R2-D2", "4133");
  TEST_ASSERT_FALSE(store.at(0).encrypted);
  TEST_ASSERT_EQUAL_STRING("", store.at(0).linkKey);
}

void test_add_with_encryption_and_key() {
  DroidStore store;
  store.add("R2-D2", "4133", true, "C0FFEE");
  TEST_ASSERT_TRUE(store.at(0).encrypted);
  TEST_ASSERT_EQUAL_STRING("C0FFEE", store.at(0).linkKey);
}

void test_link_key_is_truncated_to_32_digits() {
  DroidStore store;
  store.add("R2", "1", true, "0123456789ABCDEF0123456789ABCDEFFF");
  TEST_ASSERT_EQUAL_STRING("0123456789ABCDEF0123456789ABCDEF",
                           store.at(0).linkKey);
}

void test_set_encrypted_and_link_key() {
  DroidStore store;
  store.add("R2-D2", "4133");
  TEST_ASSERT_TRUE(store.setLinkKey(0, "ABCD"));
  TEST_ASSERT_TRUE(store.setEncrypted(0, true));
  TEST_ASSERT_TRUE(store.at(0).encrypted);
  TEST_ASSERT_EQUAL_STRING("ABCD", store.at(0).linkKey);
  TEST_ASSERT_TRUE(store.setEncrypted(0, false));
  TEST_ASSERT_FALSE(store.at(0).encrypted);
  TEST_ASSERT_EQUAL_STRING("ABCD", store.at(0).linkKey);  // kept
  TEST_ASSERT_TRUE(store.setLinkKey(0, nullptr));
  TEST_ASSERT_EQUAL_STRING("", store.at(0).linkKey);
}

void test_set_encryption_out_of_range_is_noop() {
  DroidStore store;
  TEST_ASSERT_FALSE(store.setEncrypted(0, true));
  TEST_ASSERT_FALSE(store.setLinkKey(3, "AB"));
}

void test_remove_keeps_each_droids_encryption() {
  DroidStore store;
  store.add("A", "1", true, "AA");
  store.add("B", "2", false, nullptr);
  store.add("C", "3", true, "CC");
  store.remove(1);
  TEST_ASSERT_EQUAL_STRING("C", store.at(1).name);
  TEST_ASSERT_TRUE(store.at(1).encrypted);
  TEST_ASSERT_EQUAL_STRING("CC", store.at(1).linkKey);
}


void test_rename_and_set_pan_id_keep_the_rest() {
  DroidStore store;
  store.add("R2-D2", "4133", true, "AB");
  TEST_ASSERT_TRUE(store.rename(0, "ARTOO"));
  TEST_ASSERT_TRUE(store.setPanId(0, "4134"));
  TEST_ASSERT_EQUAL_STRING("ARTOO", store.at(0).name);
  TEST_ASSERT_EQUAL_STRING("4134", store.at(0).panId);
  TEST_ASSERT_TRUE(store.at(0).encrypted);
  TEST_ASSERT_EQUAL_STRING("AB", store.at(0).linkKey);
}

void test_rename_and_set_pan_id_truncate() {
  DroidStore store;
  store.add("R2-D2", "4133");
  store.rename(0, "ABCDEFGHIJKLMNOPQRSTUVWXYZ");
  store.setPanId(0, "0123456789ABCDEF0123");
  TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNOP", store.at(0).name);
  TEST_ASSERT_EQUAL_STRING("0123456789ABCDEF", store.at(0).panId);
}

void test_rename_and_set_pan_id_out_of_range_are_noops() {
  DroidStore store;
  store.add("R2-D2", "4133");
  TEST_ASSERT_FALSE(store.rename(1, "X"));
  TEST_ASSERT_FALSE(store.setPanId(1, "1"));
  TEST_ASSERT_EQUAL_STRING("R2-D2", store.at(0).name);
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_starts_empty);
  RUN_TEST(test_add_appends_entry);
  RUN_TEST(test_add_multiple_preserves_order);
  RUN_TEST(test_add_truncates_overly_long_fields);
  RUN_TEST(test_add_fails_past_capacity);
  RUN_TEST(test_at_out_of_range_returns_empty_entry);
  RUN_TEST(test_remove_shifts_subsequent_entries_down);
  RUN_TEST(test_remove_out_of_range_is_noop);
  RUN_TEST(test_find_by_pan_id_matches_short_saved_id_against_padded_query);
  RUN_TEST(test_find_by_pan_id_returns_false_when_absent);
  RUN_TEST(test_add_defaults_to_no_encryption);
  RUN_TEST(test_add_with_encryption_and_key);
  RUN_TEST(test_link_key_is_truncated_to_32_digits);
  RUN_TEST(test_set_encrypted_and_link_key);
  RUN_TEST(test_set_encryption_out_of_range_is_noop);
  RUN_TEST(test_remove_keeps_each_droids_encryption);
  RUN_TEST(test_rename_and_set_pan_id_keep_the_rest);
  RUN_TEST(test_rename_and_set_pan_id_truncate);
  RUN_TEST(test_rename_and_set_pan_id_out_of_range_are_noops);
  return UNITY_END();
}
