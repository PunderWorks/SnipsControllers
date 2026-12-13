#pragma once

#include <cstdint>

// Brings a stuck XBee back without a power cycle. A controller that lost its
// droid could stay "Searching..." until it was switched off and on, which
// cuts the module's power: a module that hung (for example after a brownout
// through a marginal carrier joint) or never got back onto the network.
// Pulsing the carrier's RESET pin does the same as that power cycle; the
// module keeps its settings (API mode, baud, PAN, role) in its own flash.
//
// Pure timing and decisions; SnipsController.ino sends the AI probe and
// pulses RESET. It watches only while it's told to (the XBee is the active
// link, awake, with a droid selected), and only while no downlink has
// arrived recently:
// - From kProbeAfterQuietMs without a downlink, it asks for a probe (an AI
//   query) every kProbeIntervalMs. kMissedProbesBeforeReset unanswered
//   probes in a row mean the module isn't answering at all: reset.
// - A module that answers but still brings no downlinks for
//   kSilentBeforeResetMs is reset too.
// Each reset that doesn't bring the droid back doubles both waits before
// the next one (up to kMaxBackoffSteps doublings), so a droid that is just
// switched off costs an occasional reset, not a constant one. A downlink
// starts the waits over.
enum class XbeeWatchdogAction {
  kNone,
  kProbe,              // query AI and report it with onProbeResult()
  kResetUnresponsive,  // pulse RESET, then call onReset()
  kResetSilent,        // pulse RESET, then call onReset()
};

enum class XbeeResetReason { kNone, kUnresponsive, kSilent };

class XbeeWatchdog {
 public:
  static constexpr unsigned long kProbeAfterQuietMs = 5000;
  static constexpr unsigned long kProbeIntervalMs = 5000;
  static constexpr int kMissedProbesBeforeReset = 2;
  static constexpr unsigned long kSilentBeforeResetMs = 30000;
  static constexpr int kMaxBackoffSteps = 3;

  // Once per loop. `watching`: the XBee is the active link, awake, with a
  // droid selected. `connected`: a downlink arrived recently.
  XbeeWatchdogAction update(bool watching, bool connected,
                            unsigned long nowMs);
  void onProbeResult(bool answered, unsigned long nowMs);
  void onReset(XbeeResetReason reason, unsigned long nowMs);

  // For the `xbee` serial command.
  uint32_t resetCount() const { return resetCount_; }
  XbeeResetReason lastResetReason() const { return lastResetReason_; }
  int missedProbes() const { return missedProbes_; }

  static const char *reasonText(XbeeResetReason reason);

 private:
  void startQuiet(unsigned long nowMs);
  unsigned long backedOff(unsigned long baseMs) const {
    return baseMs << backoffSteps_;
  }

  bool watching_ = false;
  unsigned long quietSinceMs_ = 0;
  unsigned long nextProbeMs_ = 0;
  int missedProbes_ = 0;
  int backoffSteps_ = 0;
  uint32_t resetCount_ = 0;
  XbeeResetReason lastResetReason_ = XbeeResetReason::kNone;
};
