#include "droid_switcher.h"

#include "link_key.h"
#include "pan_id.h"

DroidSwitchResult DroidSwitcher::switchTo(const DroidEntry &droid,
                                          XbeeTransport *transport) {
  if (transport == nullptr) {
    return DroidSwitchResult::kNoTransport;
  }
  char fullPanId[PanId::kHexLength + 1];
  if (!PanId::normalize(droid.panId, fullPanId)) {
    return DroidSwitchResult::kInvalidPanId;
  }
  char fullKey[LinkKey::kHexLength + 1] = {};
  if (droid.encrypted && !LinkKey::normalize(droid.linkKey, fullKey)) {
    return DroidSwitchResult::kInvalidLinkKey;
  }
  // Best effort: a controller that isn't on any droid's network yet (its
  // first connection, or after a factory reset) has nothing to leave, and
  // the XBee can refuse NR then. Setting the new PAN ID and applying it
  // moves the radio either way, and if the XBee really isn't answering,
  // the next step fails and says so.
  transport->leaveNetwork();
  if (!transport->setEncryption(droid.encrypted, fullKey)) {
    return DroidSwitchResult::kSetEncryptionFailed;
  }
  if (!transport->setPanId(fullPanId)) {
    return DroidSwitchResult::kSetPanFailed;
  }
  if (!transport->rejoinNetwork()) {
    return DroidSwitchResult::kRejoinFailed;
  }
  return DroidSwitchResult::kSuccess;
}

void DroidSwitcher::forget(XbeeTransport *transport) {
  if (transport == nullptr) return;
  transport->leaveNetwork();
  transport->setEncryption(false, nullptr);
  transport->setPanId("0000000000000000");
}
