#pragma once

#include <cstdint>

// The channel hopping behind an ESP-NOW scan: a probe on each WiFi
// channel in turn, staying long enough for replies, twice over so a reply
// lost once still gets in. Pure timing; espnow_link.cpp does the radio
// work it asks for.
class EspNowScan {
 public:
  static constexpr unsigned long kDwellMs = 120;
  static constexpr int kPasses = 2;
  static constexpr int kChannels = 13;

  void start(unsigned long nowMs);
  void stop() { scanning_ = false; }
  bool scanning() const { return scanning_; }

  // Call every loop. Returns the channel (1-13) to tune to and send a
  // probe on when it's time to hop, 0 otherwise. The scan ends once the
  // last channel's dwell is over.
  uint8_t update(unsigned long nowMs);

 private:
  bool scanning_ = false;
  int step_ = 0;
  unsigned long hopAtMs_ = 0;
};
