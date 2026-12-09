#pragma once

// When the Bluetooth link tries to (re)connect to its droid: at once the
// first time, then after each failure a growing pause (0.5 s doubling up
// to 8 s), so a droid that's off or out of range doesn't keep the radio
// busy. A drop after a working connection starts over at the short pause.
// Pure timing; ble_link.cpp does the connecting.
class BleReconnect {
 public:
  static constexpr unsigned long kFirstRetryMs = 500;
  static constexpr unsigned long kMaxRetryMs = 8000;

  // A new droid, or the radio just turned on: try at once.
  void reset();
  bool due(unsigned long nowMs) const;
  void onFailed(unsigned long nowMs);
  void onConnected() { failures_ = 0; }
  void onDisconnected(unsigned long nowMs);

  // The pause before the next try, for tests and logs. 0 when due at once.
  unsigned long currentDelayMs() const { return delayMs_; }

 private:
  void schedule(unsigned long nowMs);

  int failures_ = 0;
  bool waiting_ = false;
  unsigned long delayMs_ = 0;
  unsigned long nextAttemptMs_ = 0;
};
