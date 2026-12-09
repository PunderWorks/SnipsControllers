#include <unity.h>

#include <cstring>
#include <string>

#include "droid_link.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

// Records calls into a log shared by every fake, so tests can check the
// order across radios ("xbee:off,espnow:on,espnow:connect").
std::string events;

class FakeLink : public DroidLink {
 public:
  explicit FakeLink(const char *name) : name_(name) {}

  bool present() const override { return isPresent; }
  DroidSwitchResult connect(const DroidEntry &droid) override {
    log("connect");
    lastDroid = droid;
    return connectResult;
  }
  DroidSwitchResult resume(const DroidEntry &droid) override {
    log("resume");
    lastDroid = droid;
    return connectResult;
  }
  void setEnabled(bool enabled) override {
    this->enabled = enabled;
    log(enabled ? "on" : "off");
  }
  void forget() override {
    forgotten = true;
    log("forget");
  }
  void send(const uint8_t *, uint16_t, bool) override {}
  bool poll(uint8_t *, uint16_t, uint16_t *) override { return false; }
  bool signalDbm(int *) override { return false; }

  bool isPresent = true;
  DroidSwitchResult connectResult = DroidSwitchResult::kSuccess;
  bool enabled = false;
  bool forgotten = false;
  DroidEntry lastDroid;

 private:
  void log(const char *what) {
    if (!events.empty()) events += ",";
    events += name_;
    events += ":";
    events += what;
  }
  const char *name_;
};

DroidEntry espNowDroid() {
  DroidEntry droid;
  std::strcpy(droid.name, "BB-8");
  droid.linkType = DroidLinkType::kEspNow;
  std::strcpy(droid.address, "AABBCCDDEEFF");
  droid.channel = 6;
  return droid;
}

DroidEntry xbeeDroid() {
  DroidEntry droid;
  std::strcpy(droid.name, "R2-D2");
  std::strcpy(droid.panId, "4133");
  return droid;
}

struct Rig {
  Rig() {
    links.set(DroidLinkType::kXbee, &xbee);
    links.set(DroidLinkType::kEspNow, &espNow);
    events.clear();
  }
  FakeLink xbee{"xbee"};
  FakeLink espNow{"espnow"};
  DroidLinks links;
};

}  // namespace

void test_xbee_is_active_by_default() {
  Rig rig;
  TEST_ASSERT_TRUE(DroidLinkType::kXbee == rig.links.activeType());
  TEST_ASSERT_EQUAL_PTR(&rig.xbee, rig.links.active());
  TEST_ASSERT_FALSE(rig.links.asleep());
}

void test_active_is_null_without_a_registered_link() {
  DroidLinks links;
  TEST_ASSERT_NULL(links.active());
  TEST_ASSERT_NULL(links.get(DroidLinkType::kEspNow));
  TEST_ASSERT_NULL(links.get(DroidLinkType::kCount));
  links.set(DroidLinkType::kCount, nullptr);  // ignored, no crash
}

void test_switching_link_turns_the_old_one_off_first() {
  Rig rig;
  const DroidSwitchResult result = rig.links.switchTo(espNowDroid());
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess == result);
  TEST_ASSERT_EQUAL_STRING("xbee:off,espnow:on,espnow:connect",
                           events.c_str());
  TEST_ASSERT_TRUE(DroidLinkType::kEspNow == rig.links.activeType());
  TEST_ASSERT_EQUAL_PTR(&rig.espNow, rig.links.active());
  TEST_ASSERT_EQUAL_STRING("AABBCCDDEEFF", rig.espNow.lastDroid.address);
}

void test_failed_switch_brings_the_previous_link_back() {
  Rig rig;
  rig.espNow.connectResult = DroidSwitchResult::kRadioFailed;
  const DroidSwitchResult result = rig.links.switchTo(espNowDroid());
  TEST_ASSERT_TRUE(DroidSwitchResult::kRadioFailed == result);
  TEST_ASSERT_TRUE(DroidLinkType::kXbee == rig.links.activeType());
  TEST_ASSERT_TRUE(rig.xbee.enabled);
  TEST_ASSERT_FALSE(rig.espNow.enabled);
}

void test_failed_switch_on_the_same_link_keeps_it_on() {
  Rig rig;
  rig.xbee.connectResult = DroidSwitchResult::kSetPanFailed;
  rig.links.switchTo(xbeeDroid());
  TEST_ASSERT_TRUE(DroidLinkType::kXbee == rig.links.activeType());
  TEST_ASSERT_TRUE(rig.xbee.enabled);
}

void test_switch_to_an_unregistered_link_changes_nothing() {
  DroidLinks links;
  FakeLink xbee("xbee");
  links.set(DroidLinkType::kXbee, &xbee);
  events.clear();
  TEST_ASSERT_TRUE(DroidSwitchResult::kNoTransport ==
                   links.switchTo(espNowDroid()));
  TEST_ASSERT_TRUE(DroidLinkType::kXbee == links.activeType());
  TEST_ASSERT_EQUAL_STRING("", events.c_str());
}

void test_switch_to_a_link_not_fitted_changes_nothing() {
  Rig rig;
  rig.xbee.isPresent = false;
  rig.links.switchTo(espNowDroid());
  events.clear();
  TEST_ASSERT_TRUE(DroidSwitchResult::kNoTransport ==
                   rig.links.switchTo(xbeeDroid()));
  TEST_ASSERT_TRUE(DroidLinkType::kEspNow == rig.links.activeType());
  TEST_ASSERT_EQUAL_STRING("", events.c_str());
}

void test_sleep_turns_only_the_active_link_off_and_on() {
  Rig rig;
  rig.links.switchTo(espNowDroid());
  events.clear();
  rig.links.setAsleep(true);
  TEST_ASSERT_TRUE(rig.links.asleep());
  TEST_ASSERT_FALSE(rig.espNow.enabled);
  TEST_ASSERT_FALSE(rig.xbee.enabled);
  rig.links.setAsleep(true);  // no change, no calls
  TEST_ASSERT_EQUAL_STRING("xbee:off,espnow:off", events.c_str());
  rig.links.setAsleep(false);
  TEST_ASSERT_TRUE(rig.espNow.enabled);
  TEST_ASSERT_FALSE(rig.xbee.enabled);
}

void test_switching_wakes_the_radio() {
  Rig rig;
  rig.links.setAsleep(true);
  rig.links.switchTo(espNowDroid());
  TEST_ASSERT_FALSE(rig.links.asleep());
  TEST_ASSERT_TRUE(rig.espNow.enabled);
}

void test_resume_uses_resume_not_connect() {
  Rig rig;
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess ==
                   rig.links.resume(espNowDroid()));
  TEST_ASSERT_EQUAL_STRING("xbee:off,espnow:on,espnow:resume",
                           events.c_str());
  TEST_ASSERT_TRUE(DroidLinkType::kEspNow == rig.links.activeType());
}

void test_forget_all_clears_every_link_and_returns_to_xbee() {
  Rig rig;
  rig.links.switchTo(espNowDroid());
  rig.links.forgetAll();
  TEST_ASSERT_TRUE(rig.xbee.forgotten);
  TEST_ASSERT_TRUE(rig.espNow.forgotten);
  TEST_ASSERT_TRUE(DroidLinkType::kXbee == rig.links.activeType());
  TEST_ASSERT_TRUE(rig.xbee.enabled);
  TEST_ASSERT_FALSE(rig.espNow.enabled);
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_xbee_is_active_by_default);
  RUN_TEST(test_active_is_null_without_a_registered_link);
  RUN_TEST(test_switching_link_turns_the_old_one_off_first);
  RUN_TEST(test_failed_switch_brings_the_previous_link_back);
  RUN_TEST(test_failed_switch_on_the_same_link_keeps_it_on);
  RUN_TEST(test_switch_to_an_unregistered_link_changes_nothing);
  RUN_TEST(test_switch_to_a_link_not_fitted_changes_nothing);
  RUN_TEST(test_sleep_turns_only_the_active_link_off_and_on);
  RUN_TEST(test_switching_wakes_the_radio);
  RUN_TEST(test_resume_uses_resume_not_connect);
  RUN_TEST(test_forget_all_clears_every_link_and_returns_to_xbee);
  return UNITY_END();
}
