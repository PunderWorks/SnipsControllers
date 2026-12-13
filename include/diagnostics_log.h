#pragma once

#include <cstdint>

#include "droid_store.h"
#include "xbee_watchdog.h"

// What the Diagnostics screen shows, so a problem at an event can be read
// off the controller afterwards with no USB cable. Three views:
// - this session (power-on to now),
// - the session before it, and how it ended (the reason the chip last
//   reset, plus whether the controller had switched itself off),
// - totals since Clear, across any number of power cycles.
// The session in progress is saved to NVS (diagnostics_store.h) as it goes,
// so it survives whatever ends it; at the next boot it becomes the previous
// session and is added to the totals.
//
// Both records are plain data, saved as one block each with their kVersion
// and size: a block from another layout loads as empty.
struct DiagnosticsSession {
  static constexpr uint8_t kVersion = 1;

  // Counts up per session, so a session is added to the totals only once
  // (see DiagnosticsTotals::lastAddedId). 0 = no record.
  uint32_t id = 0;
  uint32_t uptimeS = 0;
  // The longest time without a downlink after a drop, closed when the droid
  // came back or the radio went to sleep.
  uint32_t longestGapS = 0;
  // A droid that was heard, then went quiet while the radio was awake.
  uint16_t drops = 0;
  // XbeeWatchdog resets, by reason.
  uint16_t xbeeHungResets = 0;
  uint16_t xbeeSilentResets = 0;
  uint16_t minBatteryMv = 0;  // 0 = no reading yet
  uint8_t linkType = 0;       // DroidLinkType in use at the last save
  uint8_t cleanShutdown = 0;  // 1 once the controller powered itself off
};

struct DiagnosticsTotals {
  static constexpr uint8_t kVersion = 1;

  uint32_t lastAddedId = 0;
  uint32_t longestGapS = 0;
  uint16_t sessions = 0;
  uint16_t drops = 0;
  uint16_t xbeeHungResets = 0;
  uint16_t xbeeSilentResets = 0;
  uint16_t minBatteryMv = 0;
  // Sessions that ended badly (SessionEnd).
  uint16_t powerLost = 0;
  uint16_t brownouts = 0;
  uint16_t crashes = 0;  // crash or watchdog
};

// Why the chip last reset, from the ESP32's reset reason (mapped in
// SnipsController.ino).
enum class BootCause {
  kPowerOn,   // the rail came up from nothing
  kSoftware,  // the firmware restarted itself
  kPanic,     // a crash
  kWatchdog,  // any watchdog
  kBrownout,  // the supply sagged too low
  kOther,     // e.g. the USB reset that ends an upload
};

// How the previous session ended: the boot cause, with a power-on split by
// whether the controller had switched itself off.
enum class SessionEnd {
  kNone,        // no record
  kPoweredOff,  // power button, auto power-off or low battery
  kPowerLost,   // the rail dropped without a shutdown: cell, latch or a pull
  kBrownout,
  kWatchdog,
  kCrash,
  kRestarted,
  kReset,
};

SessionEnd sessionEndFor(BootCause cause, bool cleanShutdown);
const char *sessionEndText(SessionEnd end);

class DiagnosticsLog {
 public:
  // Session saves never come closer together than this, even with events
  // piling up, and come at least this often for the uptime and battery.
  static constexpr unsigned long kMinSaveGapMs = 10000;
  static constexpr unsigned long kPeriodicSaveMs = 300000;

  // Once at boot, with what the store held: the last saved session (the
  // one before this) and the totals. Adds that session to the totals if
  // it isn't in them yet; consumeTotalsSaveDue() then says so.
  void begin(const DiagnosticsSession &stored, const DiagnosticsTotals &totals,
             BootCause cause, unsigned long nowMs);

  // Once per loop. `linkExpected`: the radio is awake with a droid
  // selected. `connected`: a downlink arrived recently.
  void update(bool linkExpected, bool connected, DroidLinkType link,
              unsigned long nowMs);
  // A different droid was picked: the quiet time while it connects is not
  // a drop.
  void onDroidChanged();
  void onXbeeReset(XbeeResetReason reason);
  void onBatteryMillivolts(int millivolts);

  // The session as it would be saved now, uptime and any open gap
  // included.
  DiagnosticsSession current(unsigned long nowMs) const;
  // The same, marked as ended by the controller itself, to save on the
  // way down.
  DiagnosticsSession shutdownRecord(unsigned long nowMs) const;
  // True when the session in progress should be saved: at once after
  // begin(), then after an event (at most every kMinSaveGapMs) and every
  // kPeriodicSaveMs.
  bool consumeSaveDue(unsigned long nowMs);

  bool hasPrevious() const { return previous_.id != 0; }
  const DiagnosticsSession &previous() const { return previous_; }
  SessionEnd previousEnd() const { return previousEnd_; }

  // The saved totals, without this session (current() has it).
  const DiagnosticsTotals &totals() const { return totals_; }
  // True once after the totals change (begin() or clear()), to save them.
  bool consumeTotalsSaveDue();

  // Starts everything over from now: the totals, the previous session and
  // this session's counts. The uptime keeps going.
  void clear();

 private:
  void closeGap(unsigned long nowMs);
  uint32_t gapSecondsAt(unsigned long nowMs) const;

  DiagnosticsSession session_;
  DiagnosticsSession previous_;
  DiagnosticsTotals totals_;
  SessionEnd previousEnd_ = SessionEnd::kNone;
  unsigned long bootMs_ = 0;
  bool heard_ = false;  // connected since the radio woke or the droid changed
  bool inGap_ = false;
  unsigned long gapStartMs_ = 0;
  bool dirty_ = false;
  bool savedOnce_ = false;
  unsigned long lastSaveMs_ = 0;
  bool totalsDirty_ = false;
};

// Adds a finished session, ended as `end`, to the totals.
void addToTotals(const DiagnosticsSession &session, SessionEnd end,
                 DiagnosticsTotals *totals);
