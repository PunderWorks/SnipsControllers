#pragma once

#include "frame_buffer.h"

// The power-on animation: the power-down CRT effect in reverse (a dot
// grows into a bright line that opens into the boot card: the Snips logo
// and "Snips"), then the logo snips twice. The last frame (scissors open,
// at rest) stays up while setup() finishes. Pure: renders frame `index`
// into a FrameBuffer.
namespace BootScreen {

int frameCount();

// How long frame `index` stays up before the next one; 0 for the last.
unsigned long frameDurationMs(int index);

// Out-of-range indices render the resting card.
void renderFrame(int index, FrameBuffer *frame);

// The card with the logo at snip frame `snipFrame`
// (snips_logo_snip_frames.h; 0 is open, at rest). Out of range renders 0.
void renderCard(int snipFrame, FrameBuffer *frame);

}  // namespace BootScreen
