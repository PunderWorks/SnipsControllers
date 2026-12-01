#include "battery_level_filter.h"

int BatteryLevelFilter::update(int pinMillivolts, unsigned long nowMs) {
  const float millivolts = static_cast<float>(pinMillivolts);
  if (!primed_) {
    primed_ = true;
    smoothedMillivolts_ = millivolts;
    lastMs_ = nowMs;
    reported_ = monitor_.percentForPinMillivolts(pinMillivolts);
    return reported_;
  }

  // Unsigned subtraction stays correct across millis() wraparound.
  const unsigned long elapsedMs = nowMs - lastMs_;
  lastMs_ = nowMs;
  const float alpha = static_cast<float>(elapsedMs) /
                      static_cast<float>(kTimeConstantMs + elapsedMs);
  smoothedMillivolts_ += alpha * (millivolts - smoothedMillivolts_);

  const float exact = monitor_.percentExactForPinMillivolts(smoothedMillivolts_);
  const float distance = exact - static_cast<float>(reported_);
  if (distance >= 0.5f + kHysteresisPercent ||
      distance <= -(0.5f + kHysteresisPercent)) {
    reported_ = static_cast<int>(exact + 0.5f);
  }
  return reported_;
}
