#include "logo_card.h"

#include <cstdio>

#include "snips_logo_small_bitmap.h"
#include "status_font.h"

namespace {

constexpr int kW = FrameBuffer::kWidth;
constexpr int kH = FrameBuffer::kHeight;
constexpr int kGap = 4;

// The logo's left margin: as wide as the gap beside it once the text
// column is centered, but never under 4 px.
int logoX(int logoWidth) {
  const int margin = (kW - logoWidth) / 10;
  return margin < 4 ? 4 : margin;
}

void centerText(FrameBuffer *f, const char *text, int x, int width, int y,
                int size) {
  char fitted[32];
  std::snprintf(fitted, sizeof(fitted), "%s", text);
  const int max = StatusFont::maxChars(width, size);
  if (max >= 0 && static_cast<size_t>(max) < sizeof(fitted)) {
    fitted[max] = '\0';
  }
  const int w = StatusFont::textWidth(fitted, size);
  StatusFont::drawText(f, x + (width - w) / 2, y, fitted, size);
}

}  // namespace

namespace LogoCard {

Logo smallLogo() {
  return {SnipsLogoSmall::kBitmap, SnipsLogoSmall::kWidth,
          SnipsLogoSmall::kHeight};
}

void render(FrameBuffer *f, const Logo &logo, const char *headline,
            const char *line1, const char *line2) {
  f->clear();
  const int x = logoX(logo.width);
  f->drawBitmap(x, (kH - logo.height) / 2, logo.bitmap, logo.width,
                logo.height);
  const int textX = x + logo.width + kGap;
  const int textW = kW - textX;
  // The text block (headline, then each small line 22 and 34 px below its
  // top) is centered vertically.
  const int blockHeight = line2 != nullptr ? 41 : line1 != nullptr ? 29 : 14;
  const int top = (kH - blockHeight) / 2;
  centerText(f, headline, textX, textW, top, 2);
  if (line1 != nullptr) centerText(f, line1, textX, textW, top + 22, 1);
  if (line2 != nullptr) centerText(f, line2, textX, textW, top + 34, 1);
}

}  // namespace LogoCard
