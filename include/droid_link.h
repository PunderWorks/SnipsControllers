#pragma once

#include <cstdint>

#include "droid_store.h"
#include "droid_switcher.h"

// How the last stretch of uplinks went, for the `debug` telemetry line.
// Retries are only counted by radios that report them (the XBee).
struct LinkStats {
  unsigned retries = 0;
  unsigned failed = 0;
  uint8_t lastFailureStatus = 0;
};

// One radio path to a droid: the XBee, ESP-NOW or Bluetooth (see
// DroidLinkType). The real ones are thin hardware adapters
// (xbee_droid_link.h, espnow_link.h); tests use fakes.
class DroidLink {
 public:
  virtual ~DroidLink() = default;

  // False when the hardware isn't there (no XBee carrier fitted), so the
  // menu can say so instead of a switch failing part way.
  virtual bool present() const { return true; }

  // Joins `droid`, with the radio already enabled. A failure leaves the
  // link unusable until the next successful connect().
  virtual DroidSwitchResult connect(const DroidEntry &droid) = 0;

  // At boot, for the droid that was in use at power-off. The XBee keeps
  // its network settings in its own flash, so it needs nothing; the
  // others reconnect. Defaults to connect().
  virtual DroidSwitchResult resume(const DroidEntry &droid) {
    return connect(droid);
  }

  // Radio power. Off while another link is in use, and while the power
  // state puts the radio to sleep (shouldXbeeSleep() in
  // power_management.h). Turning it back on keeps the joined droid.
  virtual void setEnabled(bool enabled) = 0;

  // Factory Reset: drops every droid setting the radio holds, so it
  // doesn't stay joined to the last droid.
  virtual void forget() = 0;

  // The application payload only (packet.h); each link adds its own
  // framing. `reliable` asks for delivery confirmation where the radio
  // offers a choice (the XBee); others ignore it.
  virtual void send(const uint8_t *payload, uint16_t length,
                    bool reliable) = 0;

  // Non-blocking. True with a payload copied into out if one arrived.
  virtual bool poll(uint8_t *out, uint16_t capacity, uint16_t *outLength) = 0;

  // The signal from the droid, in dBm (negative). May block briefly (the
  // XBee asks its module), so call it about once a second. False if
  // there's no recent reading.
  virtual bool signalDbm(int *outDbm) = 0;

  virtual LinkStats takeStats() { return LinkStats(); }
};

// Which link carries the droid in use. Only one radio is on at a time:
// switching to a droid on another link turns the old one off. Pure
// bookkeeping over whichever DroidLinks are registered; holds no
// hardware itself.
class DroidLinks {
 public:
  // Registers the link for `type`. Unregistered types report
  // kNoTransport when switched to.
  void set(DroidLinkType type, DroidLink *link);
  DroidLink *get(DroidLinkType type) const;

  // The XBee until a droid on another link is switched to, so a
  // controller set up before other links existed keeps working.
  DroidLinkType activeType() const { return activeType_; }
  // Null if the active type has no link registered.
  DroidLink *active() const { return get(activeType_); }

  // Turns on the droid's link (every other link off) and connects. On
  // failure the previous link comes back on and stays active.
  DroidSwitchResult switchTo(const DroidEntry &droid);

  // Boot: the droid in use at power-off, through resume() instead of a
  // full connect(). Same on/off handling as switchTo().
  DroidSwitchResult resume(const DroidEntry &droid);

  // The power state's radio sleep. Only the active link is ever on.
  void setAsleep(bool asleep);
  bool asleep() const { return asleep_; }

  // Factory Reset: every link forgets its droid and goes off, and the
  // XBee is active again (on, with no droid).
  void forgetAll();

 private:
  DroidSwitchResult activate(const DroidEntry &droid, bool resuming);
  void applyPower();

  DroidLink *links_[static_cast<int>(DroidLinkType::kCount)] = {};
  DroidLinkType activeType_ = DroidLinkType::kXbee;
  bool asleep_ = false;
};
