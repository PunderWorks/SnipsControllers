#include "uplink_scheduler.h"

namespace {

bool movedPast(int a, int b, int step) {
  const int diff = a > b ? a - b : b - a;
  return diff >= step;
}

}  // namespace

UplinkSend UplinkScheduler::decide(const UplinkPacket &current,
                                   unsigned long nowMs) const {
  if (!sentAny_) return UplinkSend::kStream;
  // Unsigned subtraction stays correct across millis() wraparound.
  const unsigned long elapsed = nowMs - lastMs_;
  if (elapsed >= kMinGapMs) {
    if (current.buttonMask != last_.buttonMask) {
      return UplinkSend::kButtonChange;
    }
    if (movedPast(current.triggerPercent, last_.triggerPercent,
                  kAnalogStepPercent) ||
        movedPast(current.stickXPercent, last_.stickXPercent,
                  kAnalogStepPercent) ||
        movedPast(current.stickYPercent, last_.stickYPercent,
                  kAnalogStepPercent)) {
      return UplinkSend::kAnalogChange;
    }
  }
  if (elapsed >= kStreamIntervalMs) return UplinkSend::kStream;
  return UplinkSend::kNone;
}

void UplinkScheduler::markSent(const UplinkPacket &sent, unsigned long nowMs) {
  sentAny_ = true;
  last_ = sent;
  lastMs_ = nowMs;
}
