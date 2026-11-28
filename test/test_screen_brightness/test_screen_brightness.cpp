#include <unity.h>

#include "screen_brightness.h"

void setUp(void) {}
void tearDown(void) {}

void test_contrast_increases_every_step() {
  for (int percent = 20; percent <= 100; percent += 10) {
    TEST_ASSERT_TRUE(screenDriveFor(percent).contrast >
                     screenDriveFor(percent - 10).contrast);
  }
}

void test_contrast_is_linear_up_to_full() {
  TEST_ASSERT_EQUAL_HEX8(0x1A, screenDriveFor(10).contrast);
  TEST_ASSERT_EQUAL_HEX8(0x80, screenDriveFor(50).contrast);
  TEST_ASSERT_EQUAL_HEX8(0xFF, screenDriveFor(100).contrast);
}

void test_default_80_percent_is_close_to_adafruit_default_contrast() {
  // Adafruit_SSD1306 sets 0xCF at begin(), the look before this setting.
  TEST_ASSERT_EQUAL_HEX8(0xCC, screenDriveFor(80).contrast);
}

void test_keeps_adafruit_precharge_and_vcomh() {
  for (int percent = 10; percent <= 100; percent += 10) {
    const ScreenDrive drive = screenDriveFor(percent);
    TEST_ASSERT_EQUAL_HEX8(0xF1, drive.precharge);
    TEST_ASSERT_EQUAL_HEX8(0x40, drive.vcomh);
  }
}

void test_out_of_range_percent_is_clamped() {
  TEST_ASSERT_EQUAL_HEX8(0xFF, screenDriveFor(999).contrast);
  TEST_ASSERT_EQUAL_HEX8(0x1A, screenDriveFor(0).contrast);
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_contrast_increases_every_step);
  RUN_TEST(test_contrast_is_linear_up_to_full);
  RUN_TEST(test_default_80_percent_is_close_to_adafruit_default_contrast);
  RUN_TEST(test_keeps_adafruit_precharge_and_vcomh);
  RUN_TEST(test_out_of_range_percent_is_clamped);
  return UNITY_END();
}
