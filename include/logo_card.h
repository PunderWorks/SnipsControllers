#pragma once

#include <cstdint>

#include "frame_buffer.h"

// The branded card the boot and power-down screens share: a Snips logo
// bitmap on the left, a size-2 headline beside it, and up to two size-1
// lines under that, each centered in the space beside the logo and cut to
// fit, the whole block centered vertically. Either small line may be null.
namespace LogoCard {

struct Logo {
  const uint8_t *bitmap;  // row-major, MSB-first per byte
  int width;
  int height;
};

// The small status-screen logo (snips_logo_small_bitmap.h).
Logo smallLogo();

void render(FrameBuffer *frame, const Logo &logo, const char *headline,
            const char *line1, const char *line2);

}  // namespace LogoCard
