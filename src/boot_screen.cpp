#include "boot_screen.h"

#include "crt_transition.h"
#include "logo_card.h"
#include "snips_logo_snip_frames.h"

namespace {

// The card appears and rests a moment before the first snip.
constexpr unsigned long kRestBeforeSnipMs = 250;
constexpr unsigned long kSnipFrameMs = 70;

int crtSteps() { return CrtTransition::stepCount(); }

}  // namespace

namespace BootScreen {

// CRT steps backward (dot first), the resting card, then the remaining
// snip frames (the last of which is open again, at rest).
int frameCount() { return crtSteps() + SnipsLogoSnip::kFrameCount; }

unsigned long frameDurationMs(int index) {
  const int steps = crtSteps();
  if (index >= 0 && index < steps) {
    return CrtTransition::stepDurationMs(steps - 1 - index);
  }
  if (index == steps) return kRestBeforeSnipMs;
  if (index > steps && index < frameCount() - 1) return kSnipFrameMs;
  return 0;  // the last frame holds until something else is drawn
}

void renderCard(int snipFrame, FrameBuffer *f) {
  if (snipFrame < 0 || snipFrame >= SnipsLogoSnip::kFrameCount) snipFrame = 0;
  const LogoCard::Logo logo = {SnipsLogoSnip::kFrames[snipFrame],
                               SnipsLogoSnip::kWidth, SnipsLogoSnip::kHeight};
  LogoCard::render(f, logo, "Snips", nullptr, nullptr);
}

void renderFrame(int index, FrameBuffer *f) {
  const int steps = crtSteps();
  if (index >= 0 && index < steps) {
    FrameBuffer card;
    renderCard(0, &card);
    CrtTransition::renderStep(card, steps - 1 - index, f);
    return;
  }
  const int snipFrame =
      (index >= steps && index < frameCount()) ? index - steps : 0;
  renderCard(snipFrame, f);
}

}  // namespace BootScreen
