#include <unity.h>

#include <string>

#include "droid_switcher.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

// Configurable fake so tests can force a failure at any step and verify
// the orchestration stops there instead of calling subsequent steps.
// `calls` records the order, e.g. "leave,enc,pan,rejoin".
class FakeTransport : public XbeeTransport {
 public:
  bool leaveResult = true;
  bool encryptionResult = true;
  bool setPanResult = true;
  bool rejoinResult = true;

  bool leaveCalled = false;
  bool encryptionCalled = false;
  bool setPanCalled = false;
  bool rejoinCalled = false;
  bool lastEncrypted = false;
  std::string lastLinkKey;
  std::string lastPanId;
  std::string calls;

  bool leaveNetwork() override {
    leaveCalled = true;
    log("leave");
    return leaveResult;
  }
  bool setEncryption(bool enabled, const char *linkKeyHex) override {
    encryptionCalled = true;
    lastEncrypted = enabled;
    lastLinkKey = enabled ? linkKeyHex : "";
    log("enc");
    return encryptionResult;
  }
  bool setPanId(const char *panId) override {
    setPanCalled = true;
    lastPanId = panId;
    log("pan");
    return setPanResult;
  }
  bool rejoinNetwork() override {
    rejoinCalled = true;
    log("rejoin");
    return rejoinResult;
  }

 private:
  void log(const char *step) {
    if (!calls.empty()) calls += ",";
    calls += step;
  }
};

DroidEntry droid(const char *panId, bool encrypted = false,
                 const char *linkKey = nullptr) {
  DroidStore store;
  store.add("R2-D2", panId, encrypted, linkKey);
  return store.at(0);
}

}  // namespace

void test_switch_succeeds_when_every_step_succeeds() {
  FakeTransport transport;
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess ==
                   DroidSwitcher::switchTo(droid("1111111111111111"),
                                           &transport));
  TEST_ASSERT_EQUAL_STRING("leave,enc,pan,rejoin", transport.calls.c_str());
  TEST_ASSERT_EQUAL_STRING("1111111111111111", transport.lastPanId.c_str());
  TEST_ASSERT_FALSE(transport.lastEncrypted);
}

void test_switch_with_null_transport_fails_without_crashing() {
  TEST_ASSERT_TRUE(DroidSwitchResult::kNoTransport ==
                   DroidSwitcher::switchTo(droid("1111111111111111"),
                                           nullptr));
}

// Regression: a controller not yet on any droid's network has nothing to
// leave, and the XBee can refuse NR then. The first switch to a droid
// stopped there with "Leave failed"; it must carry on and join.
void test_switch_continues_when_there_is_nothing_to_leave() {
  FakeTransport transport;
  transport.leaveResult = false;
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess ==
                   DroidSwitcher::switchTo(droid("1111111111111111"),
                                           &transport));
  TEST_ASSERT_EQUAL_STRING("leave,enc,pan,rejoin", transport.calls.c_str());
}

void test_switch_stops_after_encryption_failure() {
  FakeTransport transport;
  transport.encryptionResult = false;
  TEST_ASSERT_TRUE(DroidSwitchResult::kSetEncryptionFailed ==
                   DroidSwitcher::switchTo(droid("1111", true, "ABCD"),
                                           &transport));
  TEST_ASSERT_EQUAL_STRING("leave,enc", transport.calls.c_str());
}

void test_switch_stops_after_set_pan_failure() {
  FakeTransport transport;
  transport.setPanResult = false;
  TEST_ASSERT_TRUE(DroidSwitchResult::kSetPanFailed ==
                   DroidSwitcher::switchTo(droid("1111111111111111"),
                                           &transport));
  TEST_ASSERT_EQUAL_STRING("leave,enc,pan", transport.calls.c_str());
}

void test_switch_reports_rejoin_failure() {
  FakeTransport transport;
  transport.rejoinResult = false;
  TEST_ASSERT_TRUE(DroidSwitchResult::kRejoinFailed ==
                   DroidSwitcher::switchTo(droid("1111111111111111"),
                                           &transport));
}

void test_switch_pads_short_pan_id_to_full_length() {
  // Regression: "4133" reached XbeeControl::setPanId as-is, which needs
  // exactly 16 hex digits, so switching failed with "Set PAN failed".
  FakeTransport transport;
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess ==
                   DroidSwitcher::switchTo(droid("4133"), &transport));
  TEST_ASSERT_EQUAL_STRING("0000000000004133", transport.lastPanId.c_str());
}

void test_switch_rejects_invalid_pan_id_before_touching_the_network() {
  FakeTransport transport;
  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidPanId ==
                   DroidSwitcher::switchTo(droid(""), &transport));
  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidPanId ==
                   DroidSwitcher::switchTo(droid("41G3"), &transport));
  TEST_ASSERT_TRUE(transport.calls.empty());
}

void test_encrypted_switch_sends_padded_key() {
  FakeTransport transport;
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess ==
                   DroidSwitcher::switchTo(droid("4133", true, "c0ffee"),
                                           &transport));
  TEST_ASSERT_TRUE(transport.lastEncrypted);
  TEST_ASSERT_EQUAL_STRING("00000000000000000000000000C0FFEE",
                           transport.lastLinkKey.c_str());
}

void test_encrypted_switch_with_missing_or_bad_key_touches_nothing() {
  FakeTransport transport;
  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidLinkKey ==
                   DroidSwitcher::switchTo(droid("4133", true, ""),
                                           &transport));
  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidLinkKey ==
                   DroidSwitcher::switchTo(droid("4133", true, "0000"),
                                           &transport));
  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidLinkKey ==
                   DroidSwitcher::switchTo(droid("4133", true, "XYZ"),
                                           &transport));
  TEST_ASSERT_TRUE(transport.calls.empty());
}

void test_unencrypted_droid_ignores_a_stored_key() {
  // Encryption turned off keeps the key for later, but doesn't send it.
  FakeTransport transport;
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess ==
                   DroidSwitcher::switchTo(droid("4133", false, "ABCD"),
                                           &transport));
  TEST_ASSERT_TRUE(transport.encryptionCalled);
  TEST_ASSERT_FALSE(transport.lastEncrypted);
}


void test_forget_leaves_and_clears_encryption_and_pan() {
  FakeTransport transport;
  DroidSwitcher::forget(&transport);
  TEST_ASSERT_EQUAL_STRING("leave,enc,pan", transport.calls.c_str());
  TEST_ASSERT_FALSE(transport.lastEncrypted);
  TEST_ASSERT_EQUAL_STRING("0000000000000000", transport.lastPanId.c_str());
  TEST_ASSERT_FALSE(transport.rejoinCalled);
}

void test_forget_without_transport_is_a_noop() {
  DroidSwitcher::forget(nullptr);  // must not crash
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_switch_succeeds_when_every_step_succeeds);
  RUN_TEST(test_switch_with_null_transport_fails_without_crashing);
  RUN_TEST(test_switch_continues_when_there_is_nothing_to_leave);
  RUN_TEST(test_switch_stops_after_encryption_failure);
  RUN_TEST(test_switch_stops_after_set_pan_failure);
  RUN_TEST(test_switch_reports_rejoin_failure);
  RUN_TEST(test_switch_pads_short_pan_id_to_full_length);
  RUN_TEST(test_switch_rejects_invalid_pan_id_before_touching_the_network);
  RUN_TEST(test_encrypted_switch_sends_padded_key);
  RUN_TEST(test_encrypted_switch_with_missing_or_bad_key_touches_nothing);
  RUN_TEST(test_unencrypted_droid_ignores_a_stored_key);
  RUN_TEST(test_forget_leaves_and_clears_encryption_and_pan);
  RUN_TEST(test_forget_without_transport_is_a_noop);
  return UNITY_END();
}
