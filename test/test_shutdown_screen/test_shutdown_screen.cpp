#include <unity.h>

#include "shutdown_screen.h"
#include "snips_logo_small_bitmap.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

int litPixels(const FrameBuffer &f) {
  int n = 0;
  for (int y = 0; y < FrameBuffer::kHeight; ++y) {
    for (int x = 0; x < FrameBuffer::kWidth; ++x) n += f.pixel(x, y) ? 1 : 0;
  }
  return n;
}

// Rows [top, bottom] that have any pixel lit; false if none.
bool litRowRange(const FrameBuffer &f, int *top, int *bottom) {
  *top = -1;
  *bottom = -1;
  for (int y = 0; y < FrameBuffer::kHeight; ++y) {
    for (int x = 0; x < FrameBuffer::kWidth; ++x) {
      if (f.pixel(x, y)) {
        if (*top < 0) *top = y;
        *bottom = y;
        break;
      }
    }
  }
  return *top >= 0;
}

// Columns [left, right] that have any pixel lit.
void litColumnRange(const FrameBuffer &f, int *left, int *right) {
  *left = -1;
  *right = -1;
  for (int x = 0; x < FrameBuffer::kWidth; ++x) {
    for (int y = 0; y < FrameBuffer::kHeight; ++y) {
      if (f.pixel(x, y)) {
        if (*left < 0) *left = x;
        *right = x;
        break;
      }
    }
  }
}

}  // namespace

void test_first_frame_is_the_card() {
  FrameBuffer card, first;
  ShutdownScreen::renderCard(&card);
  ShutdownScreen::renderFrame(0, &first);
  TEST_ASSERT_TRUE(card == first);
  TEST_ASSERT_TRUE(litPixels(card) > 100);
}

void test_card_shows_the_logo_on_the_left() {
  FrameBuffer card;
  ShutdownScreen::renderCard(&card);
  FrameBuffer logoOnly;
  logoOnly.drawBitmap(12, (64 - SnipsLogoSmall::kHeight) / 2,
                      SnipsLogoSmall::kBitmap, SnipsLogoSmall::kWidth,
                      SnipsLogoSmall::kHeight);
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 36; ++x) {
      TEST_ASSERT_EQUAL(logoOnly.pixel(x, y), card.pixel(x, y));
    }
  }
}

void test_last_frame_is_blank() {
  FrameBuffer f;
  f.fillRect(0, 0, 128, 64);
  ShutdownScreen::renderFrame(ShutdownScreen::frameCount() - 1, &f);
  TEST_ASSERT_EQUAL_INT(0, litPixels(f));
}

void test_out_of_range_frames_are_blank() {
  FrameBuffer f;
  ShutdownScreen::renderFrame(-1, &f);
  TEST_ASSERT_EQUAL_INT(0, litPixels(f));
  ShutdownScreen::renderFrame(ShutdownScreen::frameCount() + 3, &f);
  TEST_ASSERT_EQUAL_INT(0, litPixels(f));
}

void test_collapse_only_ever_gets_shorter_then_narrower() {
  int prevHeight = 64, prevWidth = 128, height = 64, width = 128;
  bool seenLine = false;
  for (int i = 1; i < ShutdownScreen::frameCount() - 1; ++i) {
    FrameBuffer f;
    ShutdownScreen::renderFrame(i, &f);
    int top, bottom, left, right;
    TEST_ASSERT_TRUE_MESSAGE(litRowRange(f, &top, &bottom),
                             "collapse frame is blank");
    litColumnRange(f, &left, &right);
    height = bottom - top + 1;
    width = right - left + 1;
    // Squashes shorter up to the line, then narrows (the dot is a little
    // taller than the line).
    if (!seenLine) TEST_ASSERT_TRUE(height <= prevHeight);
    // Once it's down to the line, it only narrows. (The full-width line
    // is wider than the squashed card before it, which doesn't reach the
    // screen edges.)
    if (seenLine) TEST_ASSERT_TRUE(width <= prevWidth);
    if (width == 128 && height <= 2) seenLine = true;
    // Collapses toward the middle: every frame inside the middle 40 rows,
    // and the line and dot inside the middle 4.
    TEST_ASSERT_TRUE(top >= 12 && bottom <= 51);
    if (height <= 4) TEST_ASSERT_TRUE(top >= 30 && bottom <= 33);
    prevHeight = height;
    prevWidth = width;
  }
  TEST_ASSERT_TRUE(seenLine);
  // Ends on a small dot in the middle.
  TEST_ASSERT_TRUE(prevWidth <= 4);
  TEST_ASSERT_TRUE(prevHeight <= 4);
}

void test_line_frame_spans_the_screen() {
  // The first non-squash frame is the full-width bright line.
  for (int i = 1; i < ShutdownScreen::frameCount() - 1; ++i) {
    FrameBuffer f;
    ShutdownScreen::renderFrame(i, &f);
    int top, bottom, left, right;
    litRowRange(f, &top, &bottom);
    litColumnRange(f, &left, &right);
    if (bottom - top + 1 == 2 && left == 0 && right == 127) {
      TEST_ASSERT_EQUAL_INT(256, litPixels(f));
      return;
    }
  }
  TEST_FAIL_MESSAGE("no full-width line frame");
}

void test_squash_to_full_height_is_a_copy() {
  FrameBuffer card, out;
  ShutdownScreen::renderCard(&card);
  ShutdownScreen::squashVertical(card, 64, &out);
  TEST_ASSERT_TRUE(card == out);
  ShutdownScreen::squashVertical(card, 200, &out);  // clamped
  TEST_ASSERT_TRUE(card == out);
}

void test_squash_samples_nearest_rows_centered() {
  FrameBuffer source, out;
  source.fillRect(0, 0, 128, 32);  // top half lit
  ShutdownScreen::squashVertical(source, 4, &out);
  // Rows 30..33: the top two sample the lit half, the bottom two don't.
  TEST_ASSERT_TRUE(out.pixel(5, 30));
  TEST_ASSERT_TRUE(out.pixel(5, 31));
  TEST_ASSERT_FALSE(out.pixel(5, 32));
  TEST_ASSERT_FALSE(out.pixel(5, 33));
  TEST_ASSERT_EQUAL_INT(256, litPixels(out));
}

void test_squash_to_nothing_is_blank() {
  FrameBuffer source, out;
  source.fillRect(0, 0, 128, 64);
  ShutdownScreen::squashVertical(source, 0, &out);
  TEST_ASSERT_EQUAL_INT(0, litPixels(out));
}

void test_timing_card_holds_dot_lingers_total_is_short() {
  TEST_ASSERT_TRUE(ShutdownScreen::frameDurationMs(0) >= 500);
  unsigned long total = 0;
  unsigned long longestCollapse = 0;
  for (int i = 0; i < ShutdownScreen::frameCount(); ++i) {
    total += ShutdownScreen::frameDurationMs(i);
    if (i > 0 && ShutdownScreen::frameDurationMs(i) > longestCollapse) {
      longestCollapse = ShutdownScreen::frameDurationMs(i);
    }
  }
  TEST_ASSERT_TRUE(total <= 1500);
  // The dot (second-to-last frame) is the one collapse frame that lingers.
  TEST_ASSERT_EQUAL_UINT32(
      longestCollapse,
      ShutdownScreen::frameDurationMs(ShutdownScreen::frameCount() - 2));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_first_frame_is_the_card);
  RUN_TEST(test_card_shows_the_logo_on_the_left);
  RUN_TEST(test_last_frame_is_blank);
  RUN_TEST(test_out_of_range_frames_are_blank);
  RUN_TEST(test_collapse_only_ever_gets_shorter_then_narrower);
  RUN_TEST(test_line_frame_spans_the_screen);
  RUN_TEST(test_squash_to_full_height_is_a_copy);
  RUN_TEST(test_squash_samples_nearest_rows_centered);
  RUN_TEST(test_squash_to_nothing_is_blank);
  RUN_TEST(test_timing_card_holds_dot_lingers_total_is_short);
  return UNITY_END();
}
