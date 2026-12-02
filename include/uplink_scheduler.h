#pragma once

#include "packet.h"

// Pure timing logic for when to send an uplink. The full state goes out
// every kStreamIntervalMs regardless, and at once when an input changes,
// so a button press or a stick push doesn't wait for the next stream tick.
// Changes are spaced at least kMinGapMs apart so a moving stick can't
// flood the radio (Amidala answers every uplink with a downlink).
enum class UplinkSend {
  kNone,
  kStream,         // regular tick: unreliable (latest state wins)
  kAnalogChange,   // trigger or stick moved: unreliable, sent early
  kButtonChange,   // a button changed: reliable, so a quick tap isn't lost
};

class UplinkScheduler {
 public:
  static constexpr unsigned long kStreamIntervalMs = 50;
  static constexpr unsigned long kMinGapMs = 25;
  // How far the trigger or a stick axis must move, in percent, since the
  // last uplink to count as a change: above read-to-read noise.
  static constexpr int kAnalogStepPercent = 2;

  // What to send now, comparing `current`'s buttons, trigger and stick with
  // the last uplink sent. The first call always sends.
  UplinkSend decide(const UplinkPacket &current, unsigned long nowMs) const;

  // Call after actually sending `sent`.
  void markSent(const UplinkPacket &sent, unsigned long nowMs);

  // True for the sends that should use the radio's ACKs and retries.
  static bool isReliable(UplinkSend send) {
    return send == UplinkSend::kButtonChange;
  }

 private:
  bool sentAny_ = false;
  UplinkPacket last_;
  unsigned long lastMs_ = 0;
};
