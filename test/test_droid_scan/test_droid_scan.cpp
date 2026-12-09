#include <unity.h>

#include <cstdio>

#include "droid_scan.h"

void setUp(void) {}
void tearDown(void) {}

void test_adds_in_order() {
  ScanResults results;
  results.add("R2-D2", "AABBCCDDEEFF", 6);
  results.add("BB-8", "112233445566", 1);
  TEST_ASSERT_EQUAL_UINT(2, results.count());
  TEST_ASSERT_EQUAL_STRING("R2-D2", results.at(0).name);
  TEST_ASSERT_EQUAL_STRING("AABBCCDDEEFF", results.at(0).address);
  TEST_ASSERT_EQUAL_UINT8(6, results.at(0).channel);
  TEST_ASSERT_EQUAL_STRING("BB-8", results.at(1).name);
}

void test_address_type_defaults_to_public_and_updates() {
  ScanResults results;
  results.add("D-O", "C0FFEE000001", 0);
  TEST_ASSERT_EQUAL_UINT8(0, results.at(0).addressType);
  results.add("D-O", "C0FFEE000001", 0, 1);
  TEST_ASSERT_EQUAL_UINT(1, results.count());
  TEST_ASSERT_EQUAL_UINT8(1, results.at(0).addressType);
}

void test_same_address_updates_instead_of_adding() {
  ScanResults results;
  results.add("R2-D2", "AABBCCDDEEFF", 6);
  results.add("ARTOO", "AABBCCDDEEFF", 11);
  TEST_ASSERT_EQUAL_UINT(1, results.count());
  TEST_ASSERT_EQUAL_STRING("ARTOO", results.at(0).name);
  TEST_ASSERT_EQUAL_UINT8(11, results.at(0).channel);
}

void test_stops_at_capacity() {
  ScanResults results;
  char address[13];
  for (int i = 0; i < 10; ++i) {
    std::snprintf(address, sizeof(address), "0000000000%02d", i);
    results.add("D", address, 1);
  }
  TEST_ASSERT_EQUAL_UINT(ScanResults::kMaxResults, results.count());
  results.add("again", "000000000000", 2);  // a known one still updates
  TEST_ASSERT_EQUAL_STRING("again", results.at(0).name);
}

void test_names_are_cut_and_cleaned() {
  ScanResults results;
  results.add("ABCDEFGHIJKLMNOPQRSTUV", "AABBCCDDEEFF", 1);
  TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNOP", results.at(0).name);
  results.add("R2\x01\xFF", "112233445566", 1);
  TEST_ASSERT_EQUAL_STRING("R2??", results.at(1).name);
  results.add(nullptr, "223344556677", 1);
  TEST_ASSERT_EQUAL_STRING("", results.at(2).name);
}

void test_at_out_of_range_and_clear() {
  ScanResults results;
  results.add("R2-D2", "AABBCCDDEEFF", 6);
  TEST_ASSERT_EQUAL_STRING("", results.at(5).name);
  results.clear();
  TEST_ASSERT_EQUAL_UINT(0, results.count());
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_adds_in_order);
  RUN_TEST(test_address_type_defaults_to_public_and_updates);
  RUN_TEST(test_same_address_updates_instead_of_adding);
  RUN_TEST(test_stops_at_capacity);
  RUN_TEST(test_names_are_cut_and_cleaned);
  RUN_TEST(test_at_out_of_range_and_clear);
  return UNITY_END();
}
