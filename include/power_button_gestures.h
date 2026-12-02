#pragma once

#include "buttons.h"

// Pure logic for the power button's double press, which opens and closes
// the on-device menu. Holding the button for 3 s is still the shutdown
// gesture (PowerOffDetector in power_latch.h); a single press does
// nothing while running, so a double press costs no waiting: it fires the
// moment the second press is released.
//
// A double press is two short presses (each released within
// kMaxPressMs), the second starting within kMaxGapMs of the first's
// release. It fires on the second release, so a second press that turns
// into the 3 s shutdown hold never opens the menu on the way.
//
// The press that powered the controller on is still held at boot; it is
// ignored: nothing counts until the button has read released for
// kArmAfterReleaseMs straight.
//
// Hardware-agnostic: callers feed in the raw (undebounced) button state
// and a monotonic timestamp (e.g. millis()).
class PowerButtonDoublePress {
 public:
  static constexpr unsigned long kMaxPressMs = 500;
  static constexpr unsigned long kMaxGapMs = 400;
  static constexpr unsigned long kArmAfterReleaseMs = 50;

  // Call every loop tick. Returns true on the single tick a double press
  // completes.
  bool update(bool rawPressed, unsigned long nowMs);

 private:
  enum class Stage {
    kWaitingForBootRelease,  // ignoring the press that powered us on
    kIdle,
    kFirstPress,
    kWaitingForSecond,
    kSecondPress,
  };

  ButtonDebouncer debouncer_;
  bool wasPressed_ = false;
  Stage stage_ = Stage::kWaitingForBootRelease;
  unsigned long pressStartMs_ = 0;
  unsigned long firstReleaseMs_ = 0;
  bool bootReleaseSeen_ = false;
  unsigned long bootReleaseStartMs_ = 0;
};
