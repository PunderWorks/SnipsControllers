#include <unity.h>

#include <cstring>

#include "espnow_protocol.h"

using EspNowProtocol::FrameType;

void setUp(void) {}
void tearDown(void) {}

void test_probe_is_the_header_alone() {
  uint8_t frame[8];
  TEST_ASSERT_EQUAL_UINT(4, EspNowProtocol::encodeProbe(frame, sizeof(frame)));
  const uint8_t expected[4] = {'S', 'N', 1, 0x01};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, frame, 4);
  TEST_ASSERT_EQUAL_UINT(0, EspNowProtocol::encodeProbe(frame, 3));
  TEST_ASSERT_EQUAL_UINT(0, EspNowProtocol::encodeProbe(nullptr, 8));
}

void test_probe_reply_round_trip() {
  uint8_t frame[EspNowProtocol::kProbeReplySize];
  TEST_ASSERT_EQUAL_UINT(21, EspNowProtocol::encodeProbeReply(
                                 6, "R2-D2", frame, sizeof(frame)));
  // Zero-padded name field.
  TEST_ASSERT_EQUAL_UINT8(6, frame[4]);
  TEST_ASSERT_EQUAL_UINT8('R', frame[5]);
  TEST_ASSERT_EQUAL_UINT8(0, frame[10]);
  TEST_ASSERT_EQUAL_UINT8(0, frame[20]);

  uint8_t channel = 0;
  char name[EspNowProtocol::kNameLength + 1];
  TEST_ASSERT_TRUE(EspNowProtocol::decodeProbeReply(frame, sizeof(frame),
                                                    &channel, name));
  TEST_ASSERT_EQUAL_UINT8(6, channel);
  TEST_ASSERT_EQUAL_STRING("R2-D2", name);
}

void test_probe_reply_name_fills_all_16_bytes() {
  uint8_t frame[EspNowProtocol::kProbeReplySize];
  EspNowProtocol::encodeProbeReply(1, "ABCDEFGHIJKLMNOPQRS", frame,
                                   sizeof(frame));
  uint8_t channel = 0;
  char name[EspNowProtocol::kNameLength + 1];
  TEST_ASSERT_TRUE(EspNowProtocol::decodeProbeReply(frame, sizeof(frame),
                                                    &channel, name));
  TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNOP", name);
  TEST_ASSERT_EQUAL_UINT(0, EspNowProtocol::encodeProbeReply(1, "X", frame,
                                                             20));
  EspNowProtocol::encodeProbeReply(1, nullptr, frame, sizeof(frame));
  EspNowProtocol::decodeProbeReply(frame, sizeof(frame), &channel, name);
  TEST_ASSERT_EQUAL_STRING("", name);
}

void test_probe_reply_rejects_bad_frames() {
  uint8_t frame[EspNowProtocol::kProbeReplySize];
  uint8_t channel = 0;
  char name[EspNowProtocol::kNameLength + 1];
  EspNowProtocol::encodeProbeReply(14, "X", frame, sizeof(frame));
  TEST_ASSERT_FALSE(EspNowProtocol::decodeProbeReply(frame, sizeof(frame),
                                                     &channel, name));
  EspNowProtocol::encodeProbeReply(0, "X", frame, sizeof(frame));
  TEST_ASSERT_FALSE(EspNowProtocol::decodeProbeReply(frame, sizeof(frame),
                                                     &channel, name));
  EspNowProtocol::encodeProbeReply(6, "X", frame, sizeof(frame));
  TEST_ASSERT_FALSE(EspNowProtocol::decodeProbeReply(frame, 20, &channel,
                                                     name));  // short
  EspNowProtocol::encodeProbe(frame, sizeof(frame));
  TEST_ASSERT_FALSE(EspNowProtocol::decodeProbeReply(frame, sizeof(frame),
                                                     &channel, name));
}

void test_frame_type_checks_magic_and_version() {
  uint8_t frame[4] = {'S', 'N', 1, 0x10};
  FrameType type;
  TEST_ASSERT_TRUE(EspNowProtocol::frameType(frame, 4, &type));
  TEST_ASSERT_TRUE(FrameType::kUplink == type);
  TEST_ASSERT_FALSE(EspNowProtocol::frameType(frame, 3, &type));
  TEST_ASSERT_FALSE(EspNowProtocol::frameType(nullptr, 4, &type));
  frame[2] = 2;
  TEST_ASSERT_FALSE(EspNowProtocol::frameType(frame, 4, &type));
  frame[2] = 1;
  frame[0] = 'X';
  TEST_ASSERT_FALSE(EspNowProtocol::frameType(frame, 4, &type));
  frame[0] = 'S';
  frame[1] = 'X';
  TEST_ASSERT_FALSE(EspNowProtocol::frameType(frame, 4, &type));
}

void test_data_round_trip() {
  const uint8_t payload[3] = {7, 8, 9};
  uint8_t frame[16];
  const size_t length = EspNowProtocol::encodeData(
      FrameType::kDownlink, payload, sizeof(payload), frame, sizeof(frame));
  TEST_ASSERT_EQUAL_UINT(7, length);
  const uint8_t *out = nullptr;
  size_t outLength = 0;
  TEST_ASSERT_TRUE(EspNowProtocol::decodeData(frame, length,
                                              FrameType::kDownlink, &out,
                                              &outLength));
  TEST_ASSERT_EQUAL_UINT(3, outLength);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(payload, out, 3);
  // The wrong type isn't taken.
  TEST_ASSERT_FALSE(EspNowProtocol::decodeData(frame, length,
                                               FrameType::kUplink, &out,
                                               &outLength));
}

void test_data_refuses_what_does_not_fit() {
  uint8_t big[EspNowProtocol::kMaxFrameSize] = {};
  uint8_t frame[EspNowProtocol::kMaxFrameSize + 8];
  TEST_ASSERT_EQUAL_UINT(0, EspNowProtocol::encodeData(
                                FrameType::kUplink, big, sizeof(big), frame,
                                sizeof(frame)));  // over ESP-NOW's limit
  TEST_ASSERT_EQUAL_UINT(0, EspNowProtocol::encodeData(FrameType::kUplink,
                                                       big, 10, frame, 13));
  TEST_ASSERT_EQUAL_UINT(0, EspNowProtocol::encodeData(FrameType::kUplink,
                                                       nullptr, 1, frame,
                                                       sizeof(frame)));
  TEST_ASSERT_EQUAL_UINT(0, EspNowProtocol::encodeData(FrameType::kUplink,
                                                       big, 1, nullptr, 8));
  TEST_ASSERT_EQUAL_UINT(4, EspNowProtocol::encodeData(FrameType::kUplink,
                                                       nullptr, 0, frame,
                                                       sizeof(frame)));
}

namespace {
DroidEntry espNowDroid(const char *address, uint8_t channel) {
  DroidEntry droid;
  droid.linkType = DroidLinkType::kEspNow;
  std::strcpy(droid.address, address);
  droid.channel = channel;
  return droid;
}
}  // namespace

void test_peer_for_a_plain_droid() {
  EspNowProtocol::Peer peer;
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess ==
                   EspNowProtocol::peerFor(espNowDroid("240AC4000001", 6),
                                           &peer));
  const uint8_t mac[6] = {0x24, 0x0A, 0xC4, 0x00, 0x00, 0x01};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(mac, peer.mac, 6);
  TEST_ASSERT_EQUAL_UINT8(6, peer.channel);
  TEST_ASSERT_FALSE(peer.encrypted);
}

// The LMK is the same 16 bytes the XBee gets as KY: the key's hex,
// left-padded with zeros (link_key.h).
void test_peer_key_is_the_padded_link_key() {
  DroidEntry droid = espNowDroid("240AC4000001", 1);
  droid.encrypted = true;
  std::strcpy(droid.linkKey, "52324432");  // "R2D2"
  EspNowProtocol::Peer peer;
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess ==
                   EspNowProtocol::peerFor(droid, &peer));
  TEST_ASSERT_TRUE(peer.encrypted);
  const uint8_t key[16] = {0, 0, 0, 0, 0, 0, 0, 0,
                           0, 0, 0, 0, 0x52, 0x32, 0x44, 0x32};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(key, peer.key, 16);
}

void test_peer_rejects_bad_settings() {
  EspNowProtocol::Peer peer;
  peer.channel = 99;  // untouched on failure
  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidAddress ==
                   EspNowProtocol::peerFor(espNowDroid("", 6), &peer));
  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidAddress ==
                   EspNowProtocol::peerFor(espNowDroid("FFFFFFFFFFFF", 6),
                                           &peer));
  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidAddress ==
                   EspNowProtocol::peerFor(espNowDroid("240AC4000001", 0),
                                           &peer));
  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidAddress ==
                   EspNowProtocol::peerFor(espNowDroid("240AC4000001", 14),
                                           &peer));
  DroidEntry noKey = espNowDroid("240AC4000001", 6);
  noKey.encrypted = true;
  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidLinkKey ==
                   EspNowProtocol::peerFor(noKey, &peer));
  TEST_ASSERT_EQUAL_UINT8(99, peer.channel);
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_probe_is_the_header_alone);
  RUN_TEST(test_probe_reply_round_trip);
  RUN_TEST(test_probe_reply_name_fills_all_16_bytes);
  RUN_TEST(test_probe_reply_rejects_bad_frames);
  RUN_TEST(test_frame_type_checks_magic_and_version);
  RUN_TEST(test_data_round_trip);
  RUN_TEST(test_data_refuses_what_does_not_fit);
  RUN_TEST(test_peer_for_a_plain_droid);
  RUN_TEST(test_peer_key_is_the_padded_link_key);
  RUN_TEST(test_peer_rejects_bad_settings);
  return UNITY_END();
}
