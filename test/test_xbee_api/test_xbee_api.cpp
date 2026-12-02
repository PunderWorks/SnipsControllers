#include <unity.h>

#include <cstring>
#include <vector>

#include "xbee_api.h"
#include "xbee_frame.h"

// A link whose incoming frames are queued by the test and whose outgoing
// frames are recorded.
class FakeLink : public XbeeLink {
 public:
  std::vector<std::vector<uint8_t>> incoming;
  std::vector<std::vector<uint8_t>> written;
  int badFrames = 0;  // returned as 0 before the queued frames
  bool isReady = true;

  bool ready() const override { return isReady; }
  bool frameAvailable() override { return badFrames > 0 || !incoming.empty(); }
  int32_t readFrame(uint8_t *buf, uint16_t maxLen) override {
    if (badFrames > 0) {
      --badFrames;
      return 0;
    }
    if (incoming.empty()) return -1;
    std::vector<uint8_t> f = incoming.front();
    incoming.erase(incoming.begin());
    if (f.size() > maxLen) return 0;
    std::memcpy(buf, f.data(), f.size());
    return static_cast<int32_t>(f.size());
  }
  void writeFrame(const uint8_t *data, uint16_t length) override {
    written.emplace_back(data, data + length);
  }
};

static unsigned long gNow = 0;
static int gIdles = 0;
unsigned long fakeClock() { return gNow; }
void fakeIdle() {
  ++gIdles;
  gNow += 10;  // time passes while waiting
}

void setUp(void) {
  gNow = 0;
  gIdles = 0;
}
void tearDown(void) {}

std::vector<uint8_t> atResponse(uint8_t frameId, const char *cmd, uint8_t status,
                                std::vector<uint8_t> value = {}) {
  std::vector<uint8_t> f = {XbeeFrame::kFrameTypeAtCommandResponse, frameId,
                            static_cast<uint8_t>(cmd[0]), static_cast<uint8_t>(cmd[1]),
                            status};
  f.insert(f.end(), value.begin(), value.end());
  return f;
}

std::vector<uint8_t> receivePacket(std::vector<uint8_t> payload) {
  std::vector<uint8_t> f = {XbeeFrame::kFrameTypeReceivePacket, 0, 0, 0, 0, 0, 0, 0, 0,
                            0xFF, 0xFE, 0x01};
  f.insert(f.end(), payload.begin(), payload.end());
  return f;
}

// ---- AT commands ------------------------------------------------------------

void test_at_command_writes_request_and_returns_value() {
  FakeLink link;
  link.incoming.push_back(atResponse(0x01, "SL", 0, {0x41, 0x42, 0x43, 0x44}));
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t value[4];
  uint8_t length = 0;
  TEST_ASSERT_TRUE(api.sendAtCommand("SL", nullptr, 0, value, sizeof(value), &length));
  TEST_ASSERT_EQUAL_UINT8(4, length);
  TEST_ASSERT_EQUAL_HEX8(0x44, value[3]);
  TEST_ASSERT_EQUAL(1, (int)link.written.size());
  TEST_ASSERT_EQUAL_HEX8(XbeeFrame::kFrameTypeAtCommand, link.written[0][0]);
  TEST_ASSERT_EQUAL_HEX8('S', link.written[0][2]);
}

void test_at_command_skips_other_frames_and_ids() {
  FakeLink link;
  link.badFrames = 1;
  link.incoming.push_back(receivePacket({1, 2}));
  link.incoming.push_back(atResponse(0x07, "SL", 0, {9}));  // someone else's
  link.incoming.push_back(atResponse(0x01, "AP", 0, {1}));
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t value = 0;
  TEST_ASSERT_TRUE(api.sendAtCommand("AP", nullptr, 0, &value, 1, nullptr));
  TEST_ASSERT_EQUAL_UINT8(1, value);
}

void test_at_command_error_status_fails() {
  FakeLink link;
  link.incoming.push_back(atResponse(0x01, "ID", 2));
  XbeeApi api(&link, fakeClock, fakeIdle);
  TEST_ASSERT_FALSE(api.sendAtCommand("ID", nullptr, 0, nullptr, 0, nullptr));
}

void test_at_command_times_out_with_no_reply() {
  FakeLink link;
  XbeeApi api(&link, fakeClock, fakeIdle);
  TEST_ASSERT_FALSE(api.sendAtCommand("ID", nullptr, 0, nullptr, 0, nullptr, 200));
  TEST_ASSERT_TRUE(gIdles >= 20);
}

// Regression: on a V2 board with no carrier, each AT command used to wait
// out its whole timeout, so the once-a-second RSSI query froze loop() for
// 200 ms every second.
void test_at_command_fails_at_once_when_link_not_ready() {
  FakeLink link;
  link.isReady = false;
  link.incoming.push_back(atResponse(0x01, "DB", 0, {0x2A}));
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t value = 0;
  TEST_ASSERT_FALSE(api.sendAtCommand("DB", nullptr, 0, &value, 1, nullptr, 200));
  TEST_ASSERT_EQUAL(0, gIdles);
  TEST_ASSERT_EQUAL(0, (int)link.written.size());
}

// Regression: every AT command uses frame ID 1, and a reply to an earlier
// command that timed out (the once-a-second DB query, which errors while
// not on a network) was read as the next command's answer. Switching to a
// droid then failed at its first step, NR, with "Leave failed".
void test_at_command_skips_a_late_reply_to_another_command() {
  FakeLink link;
  link.incoming.push_back(atResponse(0x01, "DB", 2));  // stale, error status
  link.incoming.push_back(atResponse(0x01, "NR", 0));  // ours
  XbeeApi api(&link, fakeClock, fakeIdle);
  const uint8_t zero[] = {0};
  TEST_ASSERT_TRUE(api.sendAtCommand("NR", zero, 1, nullptr, 0, nullptr));
  TEST_ASSERT_TRUE(XbeeApi::AtFailure::kNone == api.lastFailure());
}

void test_at_command_failure_reasons_are_recorded() {
  char text[32];
  {
    FakeLink link;
    link.incoming.push_back(atResponse(0x01, "NR", 3));
    XbeeApi api(&link, fakeClock, fakeIdle);
    TEST_ASSERT_FALSE(api.sendAtCommand("NR", nullptr, 0, nullptr, 0, nullptr));
    TEST_ASSERT_TRUE(XbeeApi::AtFailure::kErrorStatus == api.lastFailure());
    TEST_ASSERT_EQUAL_UINT8(3, api.lastErrorStatus());
    api.describeLastFailure(text, sizeof(text));
    TEST_ASSERT_EQUAL_STRING("NR: error status 3", text);
  }
  {
    FakeLink link;
    XbeeApi api(&link, fakeClock, fakeIdle);
    TEST_ASSERT_FALSE(api.sendAtCommand("AC", nullptr, 0, nullptr, 0, nullptr));
    TEST_ASSERT_TRUE(XbeeApi::AtFailure::kTimeout == api.lastFailure());
    api.describeLastFailure(text, sizeof(text));
    TEST_ASSERT_EQUAL_STRING("AC: timed out", text);
  }
  {
    FakeLink link;
    link.isReady = false;
    XbeeApi api(&link, fakeClock, fakeIdle);
    TEST_ASSERT_FALSE(api.sendAtCommand("EE", nullptr, 0, nullptr, 0, nullptr));
    TEST_ASSERT_TRUE(XbeeApi::AtFailure::kNotReady == api.lastFailure());
    api.describeLastFailure(text, sizeof(text));
    TEST_ASSERT_EQUAL_STRING("EE: XBee not ready", text);
  }
  {
    FakeLink link;
    XbeeApi api(&link, fakeClock, fakeIdle);
    const uint8_t tooLong[80] = {};
    TEST_ASSERT_FALSE(
        api.sendAtCommand("KY", tooLong, sizeof(tooLong), nullptr, 0, nullptr));
    TEST_ASSERT_TRUE(XbeeApi::AtFailure::kBuildFailed == api.lastFailure());
    api.describeLastFailure(text, sizeof(text));
    TEST_ASSERT_EQUAL_STRING("KY: request too long", text);
  }
}

void test_success_clears_the_last_failure() {
  FakeLink link;
  XbeeApi api(&link, fakeClock, fakeIdle);
  TEST_ASSERT_FALSE(api.sendAtCommand("ID", nullptr, 0, nullptr, 0, nullptr));
  link.incoming.push_back(atResponse(0x01, "ID", 0));
  TEST_ASSERT_TRUE(api.sendAtCommand("ID", nullptr, 0, nullptr, 0, nullptr));
  TEST_ASSERT_TRUE(XbeeApi::AtFailure::kNone == api.lastFailure());
  char text[32] = "stale";
  api.describeLastFailure(text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("", text);
  api.describeLastFailure(nullptr, 0);  // tolerated
}

void test_at_command_truncates_value_to_capacity() {
  FakeLink link;
  link.incoming.push_back(atResponse(0x01, "ID", 0, {1, 2, 3, 4}));
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t value[2];
  uint8_t length = 0;
  TEST_ASSERT_TRUE(api.sendAtCommand("ID", nullptr, 0, value, sizeof(value), &length));
  TEST_ASSERT_EQUAL_UINT8(2, length);
}

// ---- packets ------------------------------------------------------------------

void test_send_packet_wraps_payload_in_transmit_request() {
  FakeLink link;
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t payload[17] = {};  // today's uplink size
  api.sendPacket(payload, sizeof(payload));
  TEST_ASSERT_EQUAL(1, (int)link.written.size());
  TEST_ASSERT_EQUAL_HEX8(XbeeFrame::kFrameTypeTransmitRequest, link.written[0][0]);
  TEST_ASSERT_EQUAL(14 + 17, (int)link.written[0].size());
}

// The regular stream goes once, with no ACK/retries and no status frame,
// so a frame the radio can't deliver can't hold up newer state.
void test_stream_packet_has_no_ack_and_no_status() {
  FakeLink link;
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t payload[17] = {};
  api.sendPacket(payload, sizeof(payload), /*reliable=*/false);
  TEST_ASSERT_EQUAL_HEX8(0x00, link.written[0][1]);  // frame ID 0: no status
  TEST_ASSERT_EQUAL_HEX8(XbeeFrame::kTxOptionDisableAck, link.written[0][13]);
  TEST_ASSERT_EQUAL_UINT(0, api.takeUplinkStats().reliableSent);
}

void test_reliable_packet_keeps_acks_and_asks_for_status() {
  FakeLink link;
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t payload[17] = {};
  api.sendPacket(payload, sizeof(payload));  // reliable by default
  TEST_ASSERT_EQUAL_HEX8(0x02, link.written[0][1]);
  TEST_ASSERT_EQUAL_HEX8(XbeeFrame::kTxOptionsDefault, link.written[0][13]);
  TEST_ASSERT_EQUAL_UINT(1, api.takeUplinkStats().reliableSent);
}

std::vector<uint8_t> transmitStatus(uint8_t retries, uint8_t delivery) {
  return {XbeeFrame::kFrameTypeTransmitStatus, 0x02, 0x00, 0x00, retries,
          delivery, 0x00};
}

// Everything waiting is read in one poll, and the newest packet wins:
// reading one frame per loop pass let them pile up behind each other.
void test_poll_reads_everything_waiting_and_keeps_the_newest() {
  FakeLink link;
  link.incoming.push_back(receivePacket({1}));
  link.incoming.push_back(transmitStatus(0, 0x00));
  link.incoming.push_back(receivePacket({2}));
  link.incoming.push_back(atResponse(0x01, "DB", 0, {40}));  // ignored
  link.incoming.push_back(receivePacket({3}));
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t out[4];
  uint16_t outLength = 0;
  TEST_ASSERT_TRUE(api.pollForPacket(out, sizeof(out), &outLength));
  TEST_ASSERT_EQUAL_UINT16(1, outLength);
  TEST_ASSERT_EQUAL_UINT8(3, out[0]);
  TEST_ASSERT_TRUE(link.incoming.empty());
}

void test_poll_reads_at_most_a_bounded_number_of_frames() {
  FakeLink link;
  for (int i = 0; i < XbeeApi::kMaxFramesPerPoll + 2; ++i) {
    link.incoming.push_back(receivePacket({static_cast<uint8_t>(i)}));
  }
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t out[4];
  uint16_t outLength = 0;
  TEST_ASSERT_TRUE(api.pollForPacket(out, sizeof(out), &outLength));
  TEST_ASSERT_EQUAL_UINT8(XbeeApi::kMaxFramesPerPoll - 1, out[0]);
  TEST_ASSERT_EQUAL(2, (int)link.incoming.size());  // left for next pass
}

void test_transmit_status_is_tallied_then_reset() {
  FakeLink link;
  link.incoming.push_back(transmitStatus(2, 0x00));
  link.incoming.push_back(transmitStatus(1, 0x21));  // network ACK failure
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t out[4];
  uint16_t outLength = 0;
  TEST_ASSERT_FALSE(api.pollForPacket(out, sizeof(out), &outLength));
  const XbeeApi::UplinkStats stats = api.takeUplinkStats();
  TEST_ASSERT_EQUAL_UINT(3, stats.retries);
  TEST_ASSERT_EQUAL_UINT(1, stats.failed);
  TEST_ASSERT_EQUAL_HEX8(0x21, stats.lastFailureStatus);
  const XbeeApi::UplinkStats again = api.takeUplinkStats();
  TEST_ASSERT_EQUAL_UINT(0, again.retries);
  TEST_ASSERT_EQUAL_UINT(0, again.failed);
}

void test_send_packet_drops_oversized_payload() {
  FakeLink link;
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t payload[64] = {};
  api.sendPacket(payload, sizeof(payload));
  TEST_ASSERT_EQUAL(0, (int)link.written.size());
}

void test_poll_returns_receive_packet_payload() {
  FakeLink link;
  link.incoming.push_back(receivePacket({0x10, 0x20, 0x30}));
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t out[8];
  uint16_t length = 0;
  TEST_ASSERT_TRUE(api.pollForPacket(out, sizeof(out), &length));
  TEST_ASSERT_EQUAL_UINT16(3, length);
  TEST_ASSERT_EQUAL_HEX8(0x30, out[2]);
}

void test_poll_ignores_other_frames_and_empty_link() {
  FakeLink link;
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t out[8];
  uint16_t length = 0;
  TEST_ASSERT_FALSE(api.pollForPacket(out, sizeof(out), &length));
  link.incoming.push_back(atResponse(0x01, "AP", 0, {1}));
  TEST_ASSERT_FALSE(api.pollForPacket(out, sizeof(out), &length));
  link.badFrames = 1;
  TEST_ASSERT_FALSE(api.pollForPacket(out, sizeof(out), &length));
}

void test_poll_truncates_to_capacity() {
  FakeLink link;
  link.incoming.push_back(receivePacket({1, 2, 3, 4, 5}));
  XbeeApi api(&link, fakeClock, fakeIdle);
  uint8_t out[2];
  uint16_t length = 0;
  TEST_ASSERT_TRUE(api.pollForPacket(out, sizeof(out), &length));
  TEST_ASSERT_EQUAL_UINT16(2, length);
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_at_command_writes_request_and_returns_value);
  RUN_TEST(test_at_command_skips_other_frames_and_ids);
  RUN_TEST(test_at_command_error_status_fails);
  RUN_TEST(test_at_command_times_out_with_no_reply);
  RUN_TEST(test_at_command_fails_at_once_when_link_not_ready);
  RUN_TEST(test_at_command_skips_a_late_reply_to_another_command);
  RUN_TEST(test_at_command_failure_reasons_are_recorded);
  RUN_TEST(test_success_clears_the_last_failure);
  RUN_TEST(test_at_command_truncates_value_to_capacity);
  RUN_TEST(test_send_packet_wraps_payload_in_transmit_request);
  RUN_TEST(test_stream_packet_has_no_ack_and_no_status);
  RUN_TEST(test_reliable_packet_keeps_acks_and_asks_for_status);
  RUN_TEST(test_poll_reads_everything_waiting_and_keeps_the_newest);
  RUN_TEST(test_poll_reads_at_most_a_bounded_number_of_frames);
  RUN_TEST(test_transmit_status_is_tallied_then_reset);
  RUN_TEST(test_send_packet_drops_oversized_payload);
  RUN_TEST(test_poll_returns_receive_packet_payload);
  RUN_TEST(test_poll_ignores_other_frames_and_empty_link);
  RUN_TEST(test_poll_truncates_to_capacity);
  return UNITY_END();
}
