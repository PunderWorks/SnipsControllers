#include <unity.h>

#include <string>

#include "logo_card.h"
#include "status_font.h"
#include "snips_logo_small_bitmap.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

// Lit rows [top, bottom] in columns [x0, x1).
void litRows(const FrameBuffer &f, int x0, int x1, int *top, int *bottom) {
  *top = -1;
  *bottom = -1;
  for (int y = 0; y < FrameBuffer::kHeight; ++y) {
    for (int x = x0; x < x1; ++x) {
      if (f.pixel(x, y)) {
        if (*top < 0) *top = y;
        *bottom = y;
        break;
      }
    }
  }
}

}  // namespace

void test_small_logo_is_the_status_logo() {
  const LogoCard::Logo logo = LogoCard::smallLogo();
  TEST_ASSERT_EQUAL_MEMORY(SnipsLogoSmall::kBitmap, logo.bitmap,
                          sizeof(SnipsLogoSmall::kBitmap));
  TEST_ASSERT_EQUAL_INT(SnipsLogoSmall::kWidth, logo.width);
  TEST_ASSERT_EQUAL_INT(SnipsLogoSmall::kHeight, logo.height);
}

void test_logo_is_drawn_on_the_left_vertically_centered() {
  const LogoCard::Logo logo = LogoCard::smallLogo();
  FrameBuffer card, expected;
  LogoCard::render(&card, logo, "", nullptr, nullptr);
  expected.drawBitmap(10, (64 - logo.height) / 2, logo.bitmap, logo.width,
                      logo.height);
  TEST_ASSERT_TRUE(card == expected);
}

void test_text_block_is_vertically_centered_for_each_line_count() {
  const LogoCard::Logo logo = LogoCard::smallLogo();
  const int textX = 10 + logo.width + 4;
  FrameBuffer card;
  int top, bottom;

  LogoCard::render(&card, logo, "Snips", nullptr, nullptr);
  litRows(card, textX, 128, &top, &bottom);
  TEST_ASSERT_INT_WITHIN(1, 63 - bottom, top);

  LogoCard::render(&card, logo, "Bye!", "See you soon", nullptr);
  litRows(card, textX, 128, &top, &bottom);
  TEST_ASSERT_INT_WITHIN(2, 63 - bottom, top);

  LogoCard::render(&card, logo, "Hi", "line one", "line two");
  litRows(card, textX, 128, &top, &bottom);
  TEST_ASSERT_INT_WITHIN(2, 63 - bottom, top);
}

void test_long_text_is_cut_to_fit_beside_the_logo() {
  const LogoCard::Logo logo = LogoCard::smallLogo();
  const int textW = 128 - (10 + logo.width + 4);
  const int big = StatusFont::maxChars(textW, 2);
  const int small = StatusFont::maxChars(textW, 1);
  std::string longBig(big + 5, 'W'), longSmall(small + 5, 'W');
  FrameBuffer cut, fitted;
  LogoCard::render(&cut, logo, longBig.c_str(), longSmall.c_str(), nullptr);
  LogoCard::render(&fitted, logo, longBig.substr(0, big).c_str(),
                   longSmall.substr(0, small).c_str(), nullptr);
  TEST_ASSERT_TRUE(cut == fitted);
  int top, bottom;
  litRows(cut, 0, 10, &top, &bottom);
  TEST_ASSERT_EQUAL_INT(-1, top);  // nothing spills left of the logo
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_small_logo_is_the_status_logo);
  RUN_TEST(test_logo_is_drawn_on_the_left_vertically_centered);
  RUN_TEST(test_text_block_is_vertically_centered_for_each_line_count);
  RUN_TEST(test_long_text_is_cut_to_fit_beside_the_logo);
  return UNITY_END();
}
