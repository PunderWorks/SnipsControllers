#pragma once

#include "frame_buffer.h"

// The old-CRT switch-off effect, shared by the power-down screen (played
// forward: card squashes into a bright line, the line shrinks to a dot)
// and the boot screen (played backward: a dot grows into a line that
// opens into the card). Pure: renders into a FrameBuffer.
namespace CrtTransition {

// Number of steps from the card to the dot, not counting either the card
// or the blank screen after the dot.
int stepCount();

// Renders step `step` (0 = first squash after the card, stepCount() - 1 =
// the dot) of `card` into `out`. Out-of-range steps render blank.
void renderStep(const FrameBuffer &card, int step, FrameBuffer *out);

// How long step `step` stays up when played forward. The dot lingers a
// little longer than the rest.
unsigned long stepDurationMs(int step);

// `source` squashed vertically into `height` rows centered on the
// screen, sampling the nearest source row.
void squashVertical(const FrameBuffer &source, int height, FrameBuffer *out);

}  // namespace CrtTransition
