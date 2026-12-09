#pragma once

#include "droid_store.h"

// Abstraction over "the ability to control network membership on the
// XBee module" — leave the current network, set encryption and a new PAN
// ID, and rejoin. XbeeControl (xbee_control.h) is the real, hardware-dependent
// implementation; tests use a fake.
class XbeeTransport {
 public:
  virtual ~XbeeTransport() = default;
  virtual bool leaveNetwork() = 0;
  // EE (on/off) and, when enabled, KY. linkKeyHex is the full 32-digit
  // key (link_key.h) and ignored when disabled. Not committed until
  // setPanId()'s WR.
  virtual bool setEncryption(bool enabled, const char *linkKeyHex) = 0;
  virtual bool setPanId(const char *panId) = 0;
  virtual bool rejoinNetwork() = 0;
};

enum class DroidSwitchResult {
  kSuccess,
  kInvalidPanId,
  kInvalidLinkKey,
  kSetEncryptionFailed,
  kSetPanFailed,
  kRejoinFailed,
  kNoTransport,
  // ESP-NOW: a saved MAC address or channel that can't be used, or the
  // WiFi radio wouldn't start.
  kInvalidAddress,
  kRadioFailed,
};

// Pure orchestration of the leave/set-PAN/rejoin sequence — testable
// against any XbeeTransport, fake or real. Kept in its own file (separate
// from XbeeControl) so it stays compiled and covered natively even though
// XbeeControl itself is hardware-dependent and excluded from that build.
class DroidSwitcher {
 public:
  // Leave (best effort: there may be no network to leave), set encryption
  // (EE, and KY when encrypted), set the PAN ID (which commits with WR),
  // rejoin. The PAN ID and link key may be short
  // ("4133") — they're normalized to full width (pan_id.h, link_key.h)
  // before reaching the transport. An invalid PAN ID, or an invalid or
  // missing key on an encrypted droid, is rejected (kInvalidPanId /
  // kInvalidLinkKey) before touching the network. transport may be null
  // (returns kNoTransport without touching it).
  static DroidSwitchResult switchTo(const DroidEntry &droid,
                                    XbeeTransport *transport);

  // Factory Reset: leaves the network and clears encryption and the PAN
  // ID (to all zeros, Digi's "unconfigured"), committed by the PAN ID's
  // WR. Deliberately no rejoin: the radio should sit disconnected until a
  // droid is picked, not join whatever it finds. Null transport is a
  // no-op.
  static void forget(XbeeTransport *transport);
};
