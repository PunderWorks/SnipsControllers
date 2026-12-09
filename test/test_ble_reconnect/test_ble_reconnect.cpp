#include <unity.h>

#include "ble_reconnect.h"

void setUp(void) {}
void tearDown(void) {}

void test_first_attempt_is_due_at_once() {
  BleReconnect reconnect;
  TEST_ASSERT_TRUE(reconnect.due(0));
  TEST_ASSERT_EQUAL_UINT32(0, reconnect.currentDelayMs());
}

void test_failures_back_off_doubling_up_to_the_cap() {
  BleReconnect reconnect;
  const unsigned long expected[] = {500, 1000, 2000, 4000, 8000, 8000, 8000};
  unsigned long now = 1000;
  for (unsigned long delay : expected) {
    reconnect.onFailed(now);
    TEST_ASSERT_EQUAL_UINT32(delay, reconnect.currentDelayMs());
    TEST_ASSERT_FALSE(reconnect.due(now + delay - 1));
    TEST_ASSERT_TRUE(reconnect.due(now + delay));
    now += delay;
  }
}

void test_a_drop_after_connecting_retries_soon() {
  BleReconnect reconnect;
  for (int i = 0; i < 5; ++i) reconnect.onFailed(0);
  reconnect.onConnected();
  reconnect.onDisconnected(10000);
  TEST_ASSERT_EQUAL_UINT32(BleReconnect::kFirstRetryMs,
                           reconnect.currentDelayMs());
  TEST_ASSERT_FALSE(reconnect.due(10499));
  TEST_ASSERT_TRUE(reconnect.due(10500));
  // And keeps backing off if the droid stays away.
  reconnect.onFailed(10500);
  TEST_ASSERT_EQUAL_UINT32(1000, reconnect.currentDelayMs());
}

void test_reset_makes_it_due_at_once() {
  BleReconnect reconnect;
  reconnect.onFailed(0);
  reconnect.onFailed(500);
  TEST_ASSERT_FALSE(reconnect.due(600));
  reconnect.reset();
  TEST_ASSERT_TRUE(reconnect.due(600));
  reconnect.onFailed(600);
  TEST_ASSERT_EQUAL_UINT32(500, reconnect.currentDelayMs());
}

void test_due_survives_millis_wrap() {
  BleReconnect reconnect;
  const unsigned long nearWrap = static_cast<unsigned long>(-1) - 100;
  reconnect.onFailed(nearWrap);
  TEST_ASSERT_FALSE(reconnect.due(nearWrap + 50));
  TEST_ASSERT_TRUE(reconnect.due(nearWrap + 500));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_first_attempt_is_due_at_once);
  RUN_TEST(test_failures_back_off_doubling_up_to_the_cap);
  RUN_TEST(test_a_drop_after_connecting_retries_soon);
  RUN_TEST(test_reset_makes_it_due_at_once);
  RUN_TEST(test_due_survives_millis_wrap);
  return UNITY_END();
}
