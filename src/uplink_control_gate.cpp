#include "uplink_control_gate.h"

#include "activity.h"
#include "buttons.h"

namespace {

constexpr uint16_t kOpenComboMask =
    static_cast<uint16_t>((1u << Buttons::kLeftUp) | (1u << Buttons::kLeftDown));

int magnitude(int value) { return value < 0 ? -value : value; }

}  // namespace

void UplinkControlGate::setCalibration(const CalibrationData &data) {
  triggerCalibrated_ = isTriggerCalibrated(data);
  stickCalibrated_ = isStickCalibrated(data);
}

bool UplinkControlGate::apply(UplinkPacket *packet, bool menuOpen) {
  const uint16_t combo = packet->buttonMask & kOpenComboMask;
  if (combo == kOpenComboMask) {
    comboHeld_ = true;
  } else if (combo == 0) {
    comboHeld_ = false;
  }
  if (menuOpen) {
    blocking_ = true;
  } else if (blocking_ && atRest(*packet)) {
    blocking_ = false;
  }
  if (blocking_) {
    clearControls(packet);
  } else if (comboHeld_) {
    packet->buttonMask &= static_cast<uint16_t>(~kOpenComboMask);
  }
  return !blocking_;
}

void UplinkControlGate::clearControls(UplinkPacket *packet) {
  packet->buttonMask = 0;
  packet->triggerPercent = 0;
  packet->stickXPercent = 0;
  packet->stickYPercent = 0;
  packet->imuFlags = 0;
  packet->pitchDeg = 0;
  packet->rollDeg = 0;
  for (int16_t &rate : packet->rateDeciDps) rate = 0;
}

bool UplinkControlGate::atRest(const UplinkPacket &packet) const {
  if (packet.buttonMask != 0) return false;
  if (triggerCalibrated_ && packet.triggerPercent > kRestPercent) return false;
  if (stickCalibrated_ &&
      (magnitude(packet.stickXPercent) > kRestPercent ||
       magnitude(packet.stickYPercent) > kRestPercent)) {
    return false;
  }
  return true;
}
