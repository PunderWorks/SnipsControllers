#include "ble_reconnect.h"

void BleReconnect::reset() {
  failures_ = 0;
  waiting_ = false;
  delayMs_ = 0;
}

bool BleReconnect::due(unsigned long nowMs) const {
  return !waiting_ || static_cast<long>(nowMs - nextAttemptMs_) >= 0;
}

void BleReconnect::onFailed(unsigned long nowMs) {
  schedule(nowMs);
  if (delayMs_ < kMaxRetryMs) ++failures_;
}

void BleReconnect::onDisconnected(unsigned long nowMs) {
  failures_ = 0;
  schedule(nowMs);
  ++failures_;
}

void BleReconnect::schedule(unsigned long nowMs) {
  delayMs_ = kFirstRetryMs << failures_;
  if (delayMs_ > kMaxRetryMs) delayMs_ = kMaxRetryMs;
  nextAttemptMs_ = nowMs + delayMs_;
  waiting_ = true;
}
