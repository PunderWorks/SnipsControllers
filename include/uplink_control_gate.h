#pragma once

#include <cstdint>

#include "calibration.h"
#include "packet.h"

// Safety gate between the controller's inputs and what Amidala sees: while
// the on-device menu is open, no control input reaches the droid. The stick
// scrolls menus, the trigger and stick get calibrated, the controller gets
// waved around on Motion Test, and none of that may drive the droid.
//
// While blocked, uplinks still go out (so the link stays up and Amidala's
// downlinks keep the status screen current) but carry a neutral state: no
// buttons, trigger at 0, stick centered, IMU marked invalid. Battery,
// charge state and flags pass through.
//
// After the menu closes, controls stay blocked until every button is
// released and the trigger and stick are back at rest, so the Bumper press
// that closed the menu, or a stick still pushed from scrolling, doesn't
// reach the droid the moment the menu shuts. An uncalibrated trigger or
// stick is left out of that rest check (as in activity.h): its reading
// means nothing, and an uncalibrated trigger rests near 50%, which would
// otherwise keep every control blocked for good after one menu visit.
//
// The menu's open combo (Left Up + Left Down together) is held back too:
// once both are down, neither goes out until both are released, so
// holding the combo doesn't press them on the droid, and letting go of
// one first doesn't send the other alone.
class UplinkControlGate {
 public:
  // The trigger and each stick axis count as at rest at or below this, in
  // percent (the stick's own deadzone already zeroes it near center; the
  // trigger has no deadzone, so it gets a little slack).
  static constexpr int kRestPercent = 5;

  // Call at boot and after every calibration change. Until then both the
  // trigger and stick are treated as calibrated (the strict choice).
  void setCalibration(const CalibrationData &data);

  // Applies the gate to `packet` in place, given whether a menu screen is
  // open this tick. Call once per uplink built, with its control inputs
  // filled in. Returns true if the controls passed through.
  bool apply(UplinkPacket *packet, bool menuOpen);

  // True while control inputs are being held back.
  bool blocking() const { return blocking_; }

  // True while the Left Up + Left Down combo is being held back.
  bool holdingCombo() const { return comboHeld_; }

  // Clears `packet`'s buttons, trigger, stick and IMU fields.
  static void clearControls(UplinkPacket *packet);

  // True if no button is pressed and the trigger and stick are at rest,
  // counting each analog input only if it's calibrated.
  bool atRest(const UplinkPacket &packet) const;

 private:
  bool blocking_ = false;
  bool comboHeld_ = false;
  bool triggerCalibrated_ = true;
  bool stickCalibrated_ = true;
};
