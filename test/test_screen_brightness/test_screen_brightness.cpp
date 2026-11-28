#include <unity.h>

#include "screen_brightness.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

ScreenDrive full(int percent) { return screenDriveFor(percent, 60, false); }
ScreenDrive dim(int dimPercent, int brightness = 80) {
  return screenDriveFor(brightness, dimPercent, true);
}

// Brighter or equal on every knob, and brighter on at least one: more
// contrast, a longer precharge phase 2 (the high nibble, which sets how
// far each pixel charges), or a higher VCOMH. Phase 1 (discharge) is
// left out.
bool strictlyBrighter(const ScreenDrive &a, const ScreenDrive &b) {
  const int a2 = a.precharge >> 4, b2 = b.precharge >> 4;
  const bool noneDarker =
      a.contrast >= b.contrast && a2 >= b2 && a.vcomh >= b.vcomh;
  const bool oneBrighter =
      a.contrast > b.contrast || a2 > b2 || a.vcomh > b.vcomh;
  return noneDarker && oneBrighter;
}

}  // namespace

// ---- full brightness ------------------------------------------------------

void test_contrast_increases_every_step() {
  for (int percent = 20; percent <= 100; percent += 10) {
    TEST_ASSERT_TRUE(full(percent).contrast > full(percent - 10).contrast);
  }
}

void test_contrast_is_linear_up_to_full() {
  TEST_ASSERT_EQUAL_HEX8(0x1A, full(10).contrast);
  TEST_ASSERT_EQUAL_HEX8(0x80, full(50).contrast);
  TEST_ASSERT_EQUAL_HEX8(0xFF, full(100).contrast);
}

void test_default_80_percent_is_close_to_adafruit_default_contrast() {
  // Adafruit_SSD1306 sets 0xCF at begin(), the look before this setting.
  TEST_ASSERT_EQUAL_HEX8(0xCC, full(80).contrast);
}

void test_undimmed_keeps_adafruit_precharge_and_vcomh() {
  for (int percent = 10; percent <= 100; percent += 10) {
    TEST_ASSERT_EQUAL_HEX8(0xF1, full(percent).precharge);
    TEST_ASSERT_EQUAL_HEX8(0x40, full(percent).vcomh);
  }
}

void test_full_ignores_the_dim_setting() {
  for (int d = 10; d <= 100; d += 10) {
    TEST_ASSERT_TRUE(full(80) == screenDriveFor(80, d, false));
  }
}

void test_out_of_range_percent_is_clamped() {
  TEST_ASSERT_EQUAL_HEX8(0xFF, full(999).contrast);
  TEST_ASSERT_EQUAL_HEX8(0x1A, full(0).contrast);
}

// ---- dim ------------------------------------------------------------------

// Regression: a fixed dim drive looked fairly bright on one panel and like
// the screen was off on another. Every dim step must be brighter than the
// one below it, so the setting can always find a visible level.
void test_each_dim_step_is_brighter_than_the_last() {
  for (int d = 20; d <= 100; d += 10) {
    TEST_ASSERT_TRUE_MESSAGE(strictlyBrighter(dim(d, 100), dim(d - 10, 100)),
                             "dim step not brighter than the one below");
  }
}

void test_dim_bottom_is_the_darkest_drive_tried() {
  const ScreenDrive bottom = dim(10);
  TEST_ASSERT_EQUAL_HEX8(0x00, bottom.contrast);
  TEST_ASSERT_EQUAL_HEX8(0x11, bottom.precharge);
  TEST_ASSERT_EQUAL_HEX8(0x00, bottom.vcomh);
}

void test_dim_50_is_contrast_zero_alone() {
  const ScreenDrive mid = dim(50);
  TEST_ASSERT_EQUAL_HEX8(0x00, mid.contrast);
  TEST_ASSERT_EQUAL_HEX8(0xF1, mid.precharge);
  TEST_ASSERT_EQUAL_HEX8(0x40, mid.vcomh);
}

void test_dim_stays_well_below_the_default_full_brightness() {
  for (int d = 10; d <= 100; d += 10) {
    TEST_ASSERT_TRUE(dim(d).contrast < full(80).contrast / 2);
  }
}

void test_dim_never_brighter_than_the_full_setting() {
  // At 10% screen brightness (contrast 0x1A), the brighter dim steps are
  // capped to that contrast.
  for (int d = 10; d <= 100; d += 10) {
    TEST_ASSERT_TRUE(dim(d, 10).contrast <= full(10).contrast);
  }
  TEST_ASSERT_EQUAL_HEX8(full(10).contrast, dim(100, 10).contrast);
}

void test_dim_setting_is_sanitized() {
  TEST_ASSERT_TRUE(dim(10) == dim(0));
  TEST_ASSERT_TRUE(dim(100) == dim(250));
  TEST_ASSERT_TRUE(dim(60) == dim(57));
}

// ---- when to dim ----------------------------------------------------------

void test_dims_in_the_dim_stage_or_while_previewing() {
  TEST_ASSERT_TRUE(screenShouldDim(ScreenPower::kDim, false, false));
  TEST_ASSERT_TRUE(screenShouldDim(ScreenPower::kFull, true, false));
  TEST_ASSERT_FALSE(screenShouldDim(ScreenPower::kFull, false, false));
  TEST_ASSERT_FALSE(screenShouldDim(ScreenPower::kOff, false, false));
}

void test_low_battery_countdown_is_never_dimmed() {
  TEST_ASSERT_FALSE(screenShouldDim(ScreenPower::kDim, false, true));
  TEST_ASSERT_FALSE(screenShouldDim(ScreenPower::kFull, true, true));
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_contrast_increases_every_step);
  RUN_TEST(test_contrast_is_linear_up_to_full);
  RUN_TEST(test_default_80_percent_is_close_to_adafruit_default_contrast);
  RUN_TEST(test_undimmed_keeps_adafruit_precharge_and_vcomh);
  RUN_TEST(test_full_ignores_the_dim_setting);
  RUN_TEST(test_out_of_range_percent_is_clamped);
  RUN_TEST(test_each_dim_step_is_brighter_than_the_last);
  RUN_TEST(test_dim_bottom_is_the_darkest_drive_tried);
  RUN_TEST(test_dim_50_is_contrast_zero_alone);
  RUN_TEST(test_dim_stays_well_below_the_default_full_brightness);
  RUN_TEST(test_dim_never_brighter_than_the_full_setting);
  RUN_TEST(test_dim_setting_is_sanitized);
  RUN_TEST(test_dims_in_the_dim_stage_or_while_previewing);
  RUN_TEST(test_low_battery_countdown_is_never_dimmed);
  return UNITY_END();
}
