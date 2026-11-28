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
  if (!transport->leaveNetwork()) {
    return DroidSwitchResult::kLeaveFailed;
  }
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
