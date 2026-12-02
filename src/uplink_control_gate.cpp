#include "uplink_control_gate.h"

namespace {

int magnitude(int value) { return value < 0 ? -value : value; }

}  // namespace

bool UplinkControlGate::apply(UplinkPacket *packet, bool menuOpen) {
  if (menuOpen) {
    blocking_ = true;
  } else if (blocking_ && atRest(*packet)) {
    blocking_ = false;
  }
  if (blocking_) clearControls(packet);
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

bool UplinkControlGate::atRest(const UplinkPacket &packet) {
  return packet.buttonMask == 0 && packet.triggerPercent <= kRestPercent &&
         magnitude(packet.stickXPercent) <= kRestPercent &&
         magnitude(packet.stickYPercent) <= kRestPercent;
}
