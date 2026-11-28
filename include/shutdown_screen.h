#pragma once

#include "frame_buffer.h"

// The power-down animation: a goodbye card (the Snips logo with "Bye!"),
// then the picture collapses like an old CRT switching off: squashed
// into a bright horizontal line, the line shrinks to a dot, and the
// screen goes dark. Pure: renders frame `index` into a FrameBuffer, and
// SnipsController.ino pushes the frames out while it sends the shutdown
// packets.
namespace ShutdownScreen {

// Number of frames, the last one blank.
int frameCount();

// How long frame `index` stays on screen.
unsigned long frameDurationMs(int index);

// Out-of-range indices render a blank frame.
void renderFrame(int index, FrameBuffer *frame);

// The goodbye card alone (frame 0).
void renderCard(FrameBuffer *frame);

// `source` squashed vertically into `height` rows centered on the
// screen, sampling the nearest source row (the CRT squash).
void squashVertical(const FrameBuffer &source, int height,
                    FrameBuffer *out);

}  // namespace ShutdownScreen
