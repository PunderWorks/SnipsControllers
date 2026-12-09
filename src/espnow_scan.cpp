#include "espnow_scan.h"

void EspNowScan::start(unsigned long nowMs) {
  scanning_ = true;
  step_ = 0;
  hopAtMs_ = nowMs;
}

uint8_t EspNowScan::update(unsigned long nowMs) {
  if (!scanning_ || static_cast<long>(nowMs - hopAtMs_) < 0) return 0;
  if (step_ >= kChannels * kPasses) {
    scanning_ = false;
    return 0;
  }
  const uint8_t channel = static_cast<uint8_t>(step_ % kChannels + 1);
  ++step_;
  hopAtMs_ = nowMs + kDwellMs;
  return channel;
}
