#include "xbee_droid_link.h"

#include <Arduino.h>

#include "pin_assignment.h"

DroidSwitchResult XbeeDroidLink::connect(const DroidEntry &droid) {
  return DroidSwitcher::switchTo(droid, control_);
}

void XbeeDroidLink::setEnabled(bool enabled) {
  if (sleepRequested_ == !enabled) return;
  sleepRequested_ = !enabled;
  digitalWrite(PinAssignment::kXbeeSleepRq, sleepRequested_ ? HIGH : LOW);
}

void XbeeDroidLink::forget() { DroidSwitcher::forget(control_); }

void XbeeDroidLink::send(const uint8_t *payload, uint16_t length,
                         bool reliable) {
  control_->sendPacket(payload, length, reliable);
}

bool XbeeDroidLink::poll(uint8_t *out, uint16_t capacity,
                         uint16_t *outLength) {
  return control_->pollForPacket(out, capacity, outLength);
}

bool XbeeDroidLink::signalDbm(int *outDbm) {
  return !sleepRequested_ && control_->queryLocalRssiDbm(outDbm);
}

LinkStats XbeeDroidLink::takeStats() {
  const XbeeApi::UplinkStats xbee = control_->takeUplinkStats();
  LinkStats stats;
  stats.retries = xbee.retries;
  stats.failed = xbee.failed;
  stats.lastFailureStatus = xbee.lastFailureStatus;
  return stats;
}
