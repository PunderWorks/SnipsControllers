#include "xbee_watchdog.h"

void XbeeWatchdog::startQuiet(unsigned long nowMs) {
  quietSinceMs_ = nowMs;
  missedProbes_ = 0;
  nextProbeMs_ = nowMs + backedOff(kProbeAfterQuietMs);
}

XbeeWatchdogAction XbeeWatchdog::update(bool watching, bool connected,
                                        unsigned long nowMs) {
  if (!watching) {
    watching_ = false;
    return XbeeWatchdogAction::kNone;
  }
  if (connected) {
    watching_ = true;
    backoffSteps_ = 0;
    startQuiet(nowMs);
    return XbeeWatchdogAction::kNone;
  }
  // Just woke, or a droid was just picked: the quiet time starts now.
  if (!watching_) {
    watching_ = true;
    startQuiet(nowMs);
    return XbeeWatchdogAction::kNone;
  }

  if (missedProbes_ >= kMissedProbesBeforeReset) {
    return XbeeWatchdogAction::kResetUnresponsive;
  }
  if (nowMs - quietSinceMs_ >= backedOff(kSilentBeforeResetMs)) {
    return XbeeWatchdogAction::kResetSilent;
  }
  if (static_cast<long>(nowMs - nextProbeMs_) >= 0) {
    return XbeeWatchdogAction::kProbe;
  }
  return XbeeWatchdogAction::kNone;
}

void XbeeWatchdog::onProbeResult(bool answered, unsigned long nowMs) {
  missedProbes_ = answered ? 0 : missedProbes_ + 1;
  nextProbeMs_ = nowMs + kProbeIntervalMs;
}

void XbeeWatchdog::onReset(XbeeResetReason reason, unsigned long nowMs) {
  ++resetCount_;
  lastResetReason_ = reason;
  if (backoffSteps_ < kMaxBackoffSteps) ++backoffSteps_;
  // The module boots and rejoins before the next probe is due.
  startQuiet(nowMs);
}

const char *XbeeWatchdog::reasonText(XbeeResetReason reason) {
  switch (reason) {
    case XbeeResetReason::kUnresponsive:
      return "not answering";
    case XbeeResetReason::kSilent:
      return "no downlinks";
    case XbeeResetReason::kNone:
      break;
  }
  return "none";
}
