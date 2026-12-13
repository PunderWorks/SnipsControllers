#include "diagnostics_log.h"

namespace {

void addCount(uint16_t *total, uint32_t count) {
  const uint32_t sum = *total + count;
  *total = static_cast<uint16_t>(sum > UINT16_MAX ? UINT16_MAX : sum);
}

void keepLowest(uint16_t *lowest, uint16_t reading) {
  if (reading != 0 && (*lowest == 0 || reading < *lowest)) *lowest = reading;
}

}  // namespace

SessionEnd sessionEndFor(BootCause cause, bool cleanShutdown) {
  switch (cause) {
    case BootCause::kPowerOn:
      return cleanShutdown ? SessionEnd::kPoweredOff : SessionEnd::kPowerLost;
    case BootCause::kBrownout:
      return SessionEnd::kBrownout;
    case BootCause::kWatchdog:
      return SessionEnd::kWatchdog;
    case BootCause::kPanic:
      return SessionEnd::kCrash;
    case BootCause::kSoftware:
      return SessionEnd::kRestarted;
    case BootCause::kOther:
      break;
  }
  return cleanShutdown ? SessionEnd::kPoweredOff : SessionEnd::kReset;
}

const char *sessionEndText(SessionEnd end) {
  switch (end) {
    case SessionEnd::kPoweredOff: return "Powered off";
    case SessionEnd::kPowerLost: return "Power lost";
    case SessionEnd::kBrownout: return "Brownout";
    case SessionEnd::kWatchdog: return "Watchdog";
    case SessionEnd::kCrash: return "Crash";
    case SessionEnd::kRestarted: return "Restarted";
    case SessionEnd::kReset: return "Reset";
    case SessionEnd::kNone: break;
  }
  return "No record";
}

void addToTotals(const DiagnosticsSession &session, SessionEnd end,
                 DiagnosticsTotals *totals) {
  totals->lastAddedId = session.id;
  addCount(&totals->sessions, 1);
  addCount(&totals->drops, session.drops);
  addCount(&totals->xbeeHungResets, session.xbeeHungResets);
  addCount(&totals->xbeeSilentResets, session.xbeeSilentResets);
  if (session.longestGapS > totals->longestGapS) {
    totals->longestGapS = session.longestGapS;
  }
  keepLowest(&totals->minBatteryMv, session.minBatteryMv);
  switch (end) {
    case SessionEnd::kPowerLost:
      addCount(&totals->powerLost, 1);
      break;
    case SessionEnd::kBrownout:
      addCount(&totals->brownouts, 1);
      break;
    case SessionEnd::kCrash:
    case SessionEnd::kWatchdog:
      addCount(&totals->crashes, 1);
      break;
    default:
      break;
  }
}

void DiagnosticsLog::begin(const DiagnosticsSession &stored,
                           const DiagnosticsTotals &totals, BootCause cause,
                           unsigned long nowMs) {
  previous_ = stored;
  totals_ = totals;
  previousEnd_ = stored.id != 0
                     ? sessionEndFor(cause, stored.cleanShutdown != 0)
                     : SessionEnd::kNone;
  totalsDirty_ = false;
  if (stored.id != 0 && stored.id != totals_.lastAddedId) {
    addToTotals(stored, previousEnd_, &totals_);
    totalsDirty_ = true;
  }

  session_ = DiagnosticsSession();
  const uint32_t lastId =
      stored.id > totals_.lastAddedId ? stored.id : totals_.lastAddedId;
  session_.id = lastId + 1 != 0 ? lastId + 1 : 1;
  bootMs_ = nowMs;
  heard_ = false;
  inGap_ = false;
  dirty_ = true;
  savedOnce_ = false;
  lastSaveMs_ = nowMs;
}

uint32_t DiagnosticsLog::gapSecondsAt(unsigned long nowMs) const {
  return static_cast<uint32_t>((nowMs - gapStartMs_) / 1000);
}

void DiagnosticsLog::closeGap(unsigned long nowMs) {
  if (!inGap_) return;
  inGap_ = false;
  const uint32_t seconds = gapSecondsAt(nowMs);
  if (seconds > session_.longestGapS) session_.longestGapS = seconds;
  dirty_ = true;
}

void DiagnosticsLog::update(bool linkExpected, bool connected,
                            DroidLinkType link, unsigned long nowMs) {
  session_.linkType = static_cast<uint8_t>(link);
  if (!linkExpected) {
    // Asleep or no droid: quiet is expected, and waking isn't a drop.
    closeGap(nowMs);
    heard_ = false;
    return;
  }
  if (connected) {
    closeGap(nowMs);
    heard_ = true;
    return;
  }
  if (heard_ && !inGap_) {
    addCount(&session_.drops, 1);
    inGap_ = true;
    gapStartMs_ = nowMs;
    dirty_ = true;
  }
}

void DiagnosticsLog::onDroidChanged() {
  inGap_ = false;
  heard_ = false;
}

void DiagnosticsLog::onXbeeReset(XbeeResetReason reason) {
  if (reason == XbeeResetReason::kUnresponsive) {
    addCount(&session_.xbeeHungResets, 1);
  } else {
    addCount(&session_.xbeeSilentResets, 1);
  }
  dirty_ = true;
}

void DiagnosticsLog::onBatteryMillivolts(int millivolts) {
  // Below this is no cell (or no reading), not a low one.
  constexpr int kMinPlausibleMv = 1000;
  if (millivolts < kMinPlausibleMv || millivolts > UINT16_MAX) return;
  keepLowest(&session_.minBatteryMv, static_cast<uint16_t>(millivolts));
}

DiagnosticsSession DiagnosticsLog::current(unsigned long nowMs) const {
  DiagnosticsSession out = session_;
  out.uptimeS = static_cast<uint32_t>((nowMs - bootMs_) / 1000);
  if (inGap_ && gapSecondsAt(nowMs) > out.longestGapS) {
    out.longestGapS = gapSecondsAt(nowMs);
  }
  return out;
}

DiagnosticsSession DiagnosticsLog::shutdownRecord(unsigned long nowMs) const {
  DiagnosticsSession out = current(nowMs);
  out.cleanShutdown = 1;
  return out;
}

bool DiagnosticsLog::consumeSaveDue(unsigned long nowMs) {
  const unsigned long sinceSave = nowMs - lastSaveMs_;
  const bool due = !savedOnce_ || (dirty_ && sinceSave >= kMinSaveGapMs) ||
                   sinceSave >= kPeriodicSaveMs;
  if (!due) return false;
  savedOnce_ = true;
  dirty_ = false;
  lastSaveMs_ = nowMs;
  return true;
}

bool DiagnosticsLog::consumeTotalsSaveDue() {
  const bool due = totalsDirty_;
  totalsDirty_ = false;
  return due;
}

void DiagnosticsLog::clear() {
  // Keep the ids counting up, so the cleared session isn't added again.
  const uint32_t id = session_.id;
  const uint8_t link = session_.linkType;
  totals_ = DiagnosticsTotals();
  totals_.lastAddedId = id - 1;
  previous_ = DiagnosticsSession();
  previousEnd_ = SessionEnd::kNone;
  session_ = DiagnosticsSession();
  session_.id = id;
  session_.linkType = link;
  inGap_ = false;
  dirty_ = true;
  totalsDirty_ = true;
  savedOnce_ = false;  // overwrite the stored session at once
}
