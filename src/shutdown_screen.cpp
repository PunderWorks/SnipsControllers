#include "shutdown_screen.h"

#include "crt_transition.h"
#include "logo_card.h"

namespace {

constexpr unsigned long kCardMs = 700;

}  // namespace

namespace ShutdownScreen {

// Card, the CRT steps, then a blank frame.
int frameCount() { return 1 + CrtTransition::stepCount() + 1; }

unsigned long frameDurationMs(int index) {
  if (index == 0) return kCardMs;
  if (index >= 1 && index <= CrtTransition::stepCount()) {
    return CrtTransition::stepDurationMs(index - 1);
  }
  return CrtTransition::stepDurationMs(0);
}

void renderCard(FrameBuffer *f) {
  LogoCard::render(f, LogoCard::smallLogo(), "Bye!", "See you soon", nullptr);
}

void renderFrame(int index, FrameBuffer *f) {
  f->clear();
  if (index == 0) {
    renderCard(f);
    return;
  }
  FrameBuffer card;
  renderCard(&card);
  CrtTransition::renderStep(card, index - 1, f);  // blank past the dot
}

}  // namespace ShutdownScreen
