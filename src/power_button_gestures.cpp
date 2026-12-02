#include "power_button_gestures.h"

bool PowerButtonDoublePress::update(bool rawPressed, unsigned long nowMs) {
  const bool pressed = debouncer_.update(rawPressed, nowMs);
  const bool pressEdge = pressed && !wasPressed_;
  const bool releaseEdge = !pressed && wasPressed_;
  wasPressed_ = pressed;

  if (stage_ == Stage::kWaitingForBootRelease) {
    // Goes by the raw reading: the debouncer starts out "released", so
    // its state on the first ticks says nothing about the boot press.
    if (rawPressed) {
      bootReleaseSeen_ = false;
    } else if (!bootReleaseSeen_) {
      bootReleaseSeen_ = true;
      bootReleaseStartMs_ = nowMs;
    } else if (nowMs - bootReleaseStartMs_ >= kArmAfterReleaseMs) {
      stage_ = Stage::kIdle;
    }
    return false;
  }

  if (pressEdge) {
    // Unsigned subtraction stays correct across millis() wraparound.
    const bool inGap = stage_ == Stage::kWaitingForSecond &&
                       nowMs - firstReleaseMs_ <= kMaxGapMs;
    stage_ = inGap ? Stage::kSecondPress : Stage::kFirstPress;
    pressStartMs_ = nowMs;
    return false;
  }

  if (releaseEdge) {
    const bool shortPress = nowMs - pressStartMs_ <= kMaxPressMs;
    if (!shortPress) {
      stage_ = Stage::kIdle;
      return false;
    }
    if (stage_ == Stage::kSecondPress) {
      stage_ = Stage::kIdle;
      return true;
    }
    if (stage_ == Stage::kFirstPress) {
      stage_ = Stage::kWaitingForSecond;
      firstReleaseMs_ = nowMs;
    }
  }
  return false;
}
