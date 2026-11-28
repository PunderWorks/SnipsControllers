#include "shutdown_screen.h"

#include "snips_logo_small_bitmap.h"
#include "status_font.h"

namespace {

constexpr int kW = FrameBuffer::kWidth;
constexpr int kH = FrameBuffer::kHeight;

constexpr unsigned long kCardMs = 700;
constexpr unsigned long kStepMs = 35;
constexpr unsigned long kDotMs = 120;

// The collapse, after the card. A positive value is a squash to that many
// rows; a negative one is the bright line at that width (-kW = full
// width); 0 is the dot.
constexpr int kSteps[] = {40, 20, 10, 4, -kW, -72, -32, -10, 0};
constexpr int kStepCount = sizeof(kSteps) / sizeof(kSteps[0]);

// Card, the steps above, then a blank frame.
constexpr int kFrameCount = 1 + kStepCount + 1;

constexpr int kLineThickness = 2;

void centerText(FrameBuffer *f, const char *text, int x, int width, int y,
                int size) {
  const int w = StatusFont::textWidth(text, size);
  StatusFont::drawText(f, x + (width - w) / 2, y, text, size);
}

void drawLine(FrameBuffer *f, int width) {
  f->fillRect((kW - width) / 2, kH / 2 - kLineThickness / 2, width,
              kLineThickness);
}

void drawDot(FrameBuffer *f) {
  f->fillRect(kW / 2 - 2, kH / 2 - 2, 4, 4);
}

}  // namespace

namespace ShutdownScreen {

int frameCount() { return kFrameCount; }

unsigned long frameDurationMs(int index) {
  if (index == 0) return kCardMs;
  if (index == kStepCount) return kDotMs;  // the dot lingers a moment
  return kStepMs;
}

void renderCard(FrameBuffer *f) {
  f->clear();
  // Logo on the left, the goodbye centered in the space beside it.
  const int logoX = 12;
  const int logoY = (kH - SnipsLogoSmall::kHeight) / 2;
  f->drawBitmap(logoX, logoY, SnipsLogoSmall::kBitmap, SnipsLogoSmall::kWidth,
                SnipsLogoSmall::kHeight);
  const int textX = logoX + SnipsLogoSmall::kWidth + 4;
  const int textW = kW - textX;
  centerText(f, "Bye!", textX, textW, 16, 2);
  centerText(f, "See you soon", textX, textW, 38, 1);
}

void squashVertical(const FrameBuffer &source, int height, FrameBuffer *out) {
  out->clear();
  if (height <= 0) return;
  if (height > kH) height = kH;
  const int top = (kH - height) / 2;
  for (int row = 0; row < height; ++row) {
    // Center of output row -> nearest source row.
    const int srcY = ((2 * row + 1) * kH) / (2 * height);
    for (int x = 0; x < kW; ++x) {
      if (source.pixel(x, srcY)) out->setPixel(x, top + row);
    }
  }
}

void renderFrame(int index, FrameBuffer *f) {
  f->clear();
  if (index == 0) {
    renderCard(f);
    return;
  }
  if (index < 1 || index > kStepCount) return;  // blank (incl. the last)
  const int step = kSteps[index - 1];
  if (step > 0) {
    FrameBuffer card;
    renderCard(&card);
    squashVertical(card, step, f);
  } else if (step < 0) {
    drawLine(f, -step);
  } else {
    drawDot(f);
  }
}

}  // namespace ShutdownScreen
