#include "crt_transition.h"

namespace {

constexpr int kW = FrameBuffer::kWidth;
constexpr int kH = FrameBuffer::kHeight;

constexpr unsigned long kStepMs = 35;
constexpr unsigned long kDotMs = 120;

// A positive value is a squash to that many rows; a negative one is the
// bright line at that width (-kW = full width); 0 is the dot.
constexpr int kSteps[] = {40, 20, 10, 4, -kW, -72, -32, -10, 0};
constexpr int kStepCount = sizeof(kSteps) / sizeof(kSteps[0]);

constexpr int kLineThickness = 2;

}  // namespace

namespace CrtTransition {

int stepCount() { return kStepCount; }

unsigned long stepDurationMs(int step) {
  return step == kStepCount - 1 ? kDotMs : kStepMs;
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

void renderStep(const FrameBuffer &card, int step, FrameBuffer *out) {
  out->clear();
  if (step < 0 || step >= kStepCount) return;
  const int value = kSteps[step];
  if (value > 0) {
    squashVertical(card, value, out);
  } else if (value < 0) {
    out->fillRect((kW + value) / 2, kH / 2 - kLineThickness / 2, -value,
                  kLineThickness);
  } else {
    out->fillRect(kW / 2 - 2, kH / 2 - 2, 4, 4);
  }
}

}  // namespace CrtTransition
