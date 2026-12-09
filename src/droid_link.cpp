#include "droid_link.h"

void DroidLinks::set(DroidLinkType type, DroidLink *link) {
  const int index = static_cast<int>(type);
  if (index < 0 || index >= static_cast<int>(DroidLinkType::kCount)) return;
  links_[index] = link;
}

DroidLink *DroidLinks::get(DroidLinkType type) const {
  const int index = static_cast<int>(type);
  if (index < 0 || index >= static_cast<int>(DroidLinkType::kCount)) {
    return nullptr;
  }
  return links_[index];
}

DroidSwitchResult DroidLinks::switchTo(const DroidEntry &droid) {
  return activate(droid, /*resuming=*/false);
}

DroidSwitchResult DroidLinks::resume(const DroidEntry &droid) {
  return activate(droid, /*resuming=*/true);
}

DroidSwitchResult DroidLinks::activate(const DroidEntry &droid,
                                       bool resuming) {
  DroidLink *target = get(droid.linkType);
  if (target == nullptr) return DroidSwitchResult::kNoTransport;
  if (!target->present()) return DroidSwitchResult::kNoTransport;

  const DroidLinkType previous = activeType_;
  // Switching needs the target radio on, whatever the power state; a
  // switch only happens from the menu, so the controller is in use.
  activeType_ = droid.linkType;
  asleep_ = false;
  applyPower();

  const DroidSwitchResult result =
      resuming ? target->resume(droid) : target->connect(droid);
  if (result != DroidSwitchResult::kSuccess) {
    activeType_ = previous;
    applyPower();
  }
  return result;
}

void DroidLinks::setAsleep(bool asleep) {
  if (asleep == asleep_) return;
  asleep_ = asleep;
  applyPower();
}

void DroidLinks::forgetAll() {
  for (DroidLink *link : links_) {
    if (link != nullptr) link->forget();
  }
  activeType_ = DroidLinkType::kXbee;
  applyPower();
}

// Off first, then on, so two radios are never on together.
void DroidLinks::applyPower() {
  for (int i = 0; i < static_cast<int>(DroidLinkType::kCount); ++i) {
    if (links_[i] != nullptr && i != static_cast<int>(activeType_)) {
      links_[i]->setEnabled(false);
    }
  }
  if (DroidLink *link = active()) link->setEnabled(!asleep_);
}
