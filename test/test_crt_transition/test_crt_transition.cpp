#include <unity.h>

#include "crt_transition.h"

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
}  // namespace

void test_squash_to_full_height_is_a_copy() {
  FrameBuffer card, out;
  card.fillRect(10, 5, 30, 40);
  card.drawRect(60, 20, 50, 30);
  CrtTransition::squashVertical(card, 64, &out);
  TEST_ASSERT_TRUE(card == out);
  CrtTransition::squashVertical(card, 200, &out);  // clamped
  TEST_ASSERT_TRUE(card == out);
}

void test_squash_samples_nearest_rows_centered() {
  FrameBuffer source, out;
  source.fillRect(0, 0, 128, 32);  // top half lit
  CrtTransition::squashVertical(source, 4, &out);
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
  CrtTransition::squashVertical(source, 0, &out);
  TEST_ASSERT_EQUAL_INT(0, litPixels(out));
}

void test_steps_end_on_a_small_centered_dot() {
  FrameBuffer card, out;
  card.fillRect(0, 0, 128, 64);
  CrtTransition::renderStep(card, CrtTransition::stepCount() - 1, &out);
  TEST_ASSERT_EQUAL_INT(16, litPixels(out));
  TEST_ASSERT_TRUE(out.pixel(63, 31));
  TEST_ASSERT_TRUE(out.pixel(64, 32));
}

void test_a_step_is_the_full_width_line() {
  FrameBuffer card, out;
  for (int step = 0; step < CrtTransition::stepCount(); ++step) {
    CrtTransition::renderStep(card, step, &out);  // blank card: only lines
    if (litPixels(out) == 256 && out.pixel(0, 31) && out.pixel(127, 32)) {
      return;
    }
  }
  TEST_FAIL_MESSAGE("no full-width line step");
}

void test_out_of_range_steps_are_blank() {
  FrameBuffer card, out;
  card.fillRect(0, 0, 128, 64);
  CrtTransition::renderStep(card, -1, &out);
  TEST_ASSERT_EQUAL_INT(0, litPixels(out));
  CrtTransition::renderStep(card, CrtTransition::stepCount(), &out);
  TEST_ASSERT_EQUAL_INT(0, litPixels(out));
}

void test_only_the_dot_lingers() {
  const int last = CrtTransition::stepCount() - 1;
  for (int step = 0; step < last; ++step) {
    TEST_ASSERT_TRUE(CrtTransition::stepDurationMs(step) <
                     CrtTransition::stepDurationMs(last));
  }
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_squash_to_full_height_is_a_copy);
  RUN_TEST(test_squash_samples_nearest_rows_centered);
  RUN_TEST(test_squash_to_nothing_is_blank);
  RUN_TEST(test_steps_end_on_a_small_centered_dot);
  RUN_TEST(test_a_step_is_the_full_width_line);
  RUN_TEST(test_out_of_range_steps_are_blank);
  RUN_TEST(test_only_the_dot_lingers);
  return UNITY_END();
}
