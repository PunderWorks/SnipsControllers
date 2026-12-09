#pragma once

#include "droid_link.h"
#include "xbee_control.h"

// The XBee as a DroidLink (droid_link.h): XbeeControl for the radio, and
// the carrier's SLEEP_RQ pin for power. Thin hardware adapter, excluded
// from the native build; the switching logic it calls is
// DroidSwitcher's, tested natively.
class XbeeDroidLink : public DroidLink {
 public:
  explicit XbeeDroidLink(XbeeControl *control) : control_(control) {}

  bool present() const override { return control_->present(); }
  DroidSwitchResult connect(const DroidEntry &droid) override;
  // The module rejoins its saved network on its own.
  DroidSwitchResult resume(const DroidEntry &) override {
    return DroidSwitchResult::kSuccess;
  }
  // Pin sleep (SM=1, see xbee_role.h): SLEEP_RQ high sleeps the module.
  // Harmless with no carrier fitted.
  void setEnabled(bool enabled) override;
  void forget() override;

  void send(const uint8_t *payload, uint16_t length, bool reliable) override;
  bool poll(uint8_t *out, uint16_t capacity, uint16_t *outLength) override;
  bool signalDbm(int *outDbm) override;
  LinkStats takeStats() override;

  // SLEEP_RQ as last driven, for the `xbee` serial command.
  bool sleepRequested() const { return sleepRequested_; }

 private:
  XbeeControl *control_;
  bool sleepRequested_ = false;
};
