#pragma once

#include "frame_buffer.h"

// The power-down animation: a goodbye card (the Snips logo with "Bye!"),
// then the CRT switch-off (crt_transition.h), then a blank screen. Pure:
// renders frame `index` into a FrameBuffer, and SnipsController.ino
// pushes the frames out while it sends the shutdown packets.
namespace ShutdownScreen {

// Number of frames, the last one blank.
int frameCount();

// How long frame `index` stays on screen.
unsigned long frameDurationMs(int index);

// Out-of-range indices render a blank frame.
void renderFrame(int index, FrameBuffer *frame);

// The goodbye card alone (frame 0).
void renderCard(FrameBuffer *frame);

}  // namespace ShutdownScreen
