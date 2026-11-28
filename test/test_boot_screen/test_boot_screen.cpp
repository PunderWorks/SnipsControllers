#include <unity.h>

#include "boot_screen.h"
#include "crt_transition.h"
#include "logo_card.h"
#include "snips_logo_snip_frames.h"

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

bool sameBitmap(int a, int b) {
  for (int i = 0; i < SnipsLogoSnip::kByteWidth * SnipsLogoSnip::kHeight; ++i) {
    if (SnipsLogoSnip::kFrames[a][i] != SnipsLogoSnip::kFrames[b][i]) {
      return false;
    }
  }
  return true;
}

}  // namespace

void test_starts_on_the_dot() {
  FrameBuffer f;
  BootScreen::renderFrame(0, &f);
  TEST_ASSERT_EQUAL_INT(16, litPixels(f));
  TEST_ASSERT_TRUE(f.pixel(64, 32));
}

void test_power_on_is_the_shutdown_collapse_in_reverse() {
  FrameBuffer card;
  BootScreen::renderCard(0, &card);
  const int steps = CrtTransition::stepCount();
  for (int i = 0; i < steps; ++i) {
    FrameBuffer boot, crt;
    BootScreen::renderFrame(i, &boot);
    CrtTransition::renderStep(card, steps - 1 - i, &crt);
    TEST_ASSERT_TRUE(boot == crt);
  }
}

void test_ends_on_the_resting_card() {
  FrameBuffer last, rest;
  BootScreen::renderFrame(BootScreen::frameCount() - 1, &last);
  BootScreen::renderCard(0, &rest);
  TEST_ASSERT_TRUE(last == rest);
  TEST_ASSERT_EQUAL_UINT32(
      0, BootScreen::frameDurationMs(BootScreen::frameCount() - 1));
}

void test_card_is_the_logo_and_name_only() {
  FrameBuffer card, expected;
  BootScreen::renderCard(0, &card);
  const LogoCard::Logo logo = {SnipsLogoSnip::kFrames[0],
                               SnipsLogoSnip::kWidth, SnipsLogoSnip::kHeight};
  LogoCard::render(&expected, logo, "Snips", nullptr, nullptr);
  TEST_ASSERT_TRUE(card == expected);
}

void test_logo_snips_twice() {
  // Open, closing, closed, opening, open, then the same again.
  TEST_ASSERT_EQUAL_INT(9, SnipsLogoSnip::kFrameCount);
  TEST_ASSERT_TRUE(sameBitmap(0, 4));
  TEST_ASSERT_TRUE(sameBitmap(0, 8));
  TEST_ASSERT_TRUE(sameBitmap(2, 6));
  TEST_ASSERT_TRUE(sameBitmap(1, 3));
  TEST_ASSERT_FALSE(sameBitmap(0, 2));
  TEST_ASSERT_FALSE(sameBitmap(0, 1));
  TEST_ASSERT_FALSE(sameBitmap(1, 2));

  // The card follows the logo frames after the power-on steps.
  const int steps = CrtTransition::stepCount();
  for (int k = 0; k < SnipsLogoSnip::kFrameCount; ++k) {
    FrameBuffer frame, card;
    BootScreen::renderFrame(steps + k, &frame);
    BootScreen::renderCard(k, &card);
    TEST_ASSERT_TRUE(frame == card);
  }
}

void test_out_of_range_renders_the_resting_card() {
  FrameBuffer rest, f;
  BootScreen::renderCard(0, &rest);
  BootScreen::renderFrame(-1, &f);
  TEST_ASSERT_TRUE(f == rest);
  BootScreen::renderFrame(BootScreen::frameCount() + 2, &f);
  TEST_ASSERT_TRUE(f == rest);
  BootScreen::renderCard(99, &f);
  TEST_ASSERT_TRUE(f == rest);
  BootScreen::renderCard(-3, &f);
  TEST_ASSERT_TRUE(f == rest);
}

void test_timing_rests_then_snips_quickly_and_stays_short() {
  const int steps = CrtTransition::stepCount();
  unsigned long total = 0;
  for (int i = 0; i < BootScreen::frameCount(); ++i) {
    total += BootScreen::frameDurationMs(i);
  }
  TEST_ASSERT_TRUE(total <= 1500);
  // The card rests longer before the first snip than each snip frame.
  TEST_ASSERT_TRUE(BootScreen::frameDurationMs(steps) >
                   BootScreen::frameDurationMs(steps + 1));
  // The dot (first frame) lingers like it does on power-down.
  TEST_ASSERT_EQUAL_UINT32(
      CrtTransition::stepDurationMs(steps - 1), BootScreen::frameDurationMs(0));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_starts_on_the_dot);
  RUN_TEST(test_power_on_is_the_shutdown_collapse_in_reverse);
  RUN_TEST(test_ends_on_the_resting_card);
  RUN_TEST(test_card_is_the_logo_and_name_only);
  RUN_TEST(test_logo_snips_twice);
  RUN_TEST(test_out_of_range_renders_the_resting_card);
  RUN_TEST(test_timing_rests_then_snips_quickly_and_stays_short);
  return UNITY_END();
}
