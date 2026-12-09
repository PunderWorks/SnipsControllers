#include <unity.h>

#include <cstring>

#include "ble_protocol.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

DroidEntry bluetoothDroid(const char *address, uint8_t type) {
  DroidEntry droid;
  droid.linkType = DroidLinkType::kBluetooth;
  std::strncpy(droid.bleAddress, address, DroidEntry::kMaxAddressLength);
  droid.bleAddressType = type;
  return droid;
}

}  // namespace

void test_peer_for_a_public_address() {
  BleProtocol::Peer peer;
  TEST_ASSERT_EQUAL(DroidSwitchResult::kSuccess,
                    BleProtocol::peerFor(bluetoothDroid("a1b2c3d4e5f6", 0),
                                         &peer));
  const uint8_t expected[6] = {0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, peer.address, 6);
  TEST_ASSERT_EQUAL_UINT8(BleProtocol::kPublicAddress, peer.addressType);
}

void test_peer_for_a_random_address() {
  BleProtocol::Peer peer;
  TEST_ASSERT_EQUAL(DroidSwitchResult::kSuccess,
                    BleProtocol::peerFor(bluetoothDroid("C0FFEE000001", 1),
                                         &peer));
  TEST_ASSERT_EQUAL_UINT8(BleProtocol::kRandomAddress, peer.addressType);
}

void test_peer_for_rejects_bad_addresses_and_leaves_peer_alone() {
  BleProtocol::Peer peer;
  peer.address[0] = 0x42;
  peer.addressType = 1;
  TEST_ASSERT_EQUAL(DroidSwitchResult::kInvalidAddress,
                    BleProtocol::peerFor(bluetoothDroid("", 0), &peer));
  TEST_ASSERT_EQUAL(DroidSwitchResult::kInvalidAddress,
                    BleProtocol::peerFor(bluetoothDroid("A1B2C3", 0), &peer));
  TEST_ASSERT_EQUAL(DroidSwitchResult::kInvalidAddress,
                    BleProtocol::peerFor(bluetoothDroid("A1B2C3D4E5GG", 0),
                                         &peer));
  TEST_ASSERT_EQUAL(DroidSwitchResult::kInvalidAddress,
                    BleProtocol::peerFor(bluetoothDroid("000000000000", 0),
                                         &peer));
  TEST_ASSERT_EQUAL(DroidSwitchResult::kInvalidAddress,
                    BleProtocol::peerFor(bluetoothDroid("A1B2C3D4E5F6", 2),
                                         &peer));
  TEST_ASSERT_EQUAL_UINT8(0x42, peer.address[0]);
  TEST_ASSERT_EQUAL_UINT8(1, peer.addressType);
}

void test_format_wire_address_reverses_the_byte_order() {
  const uint8_t wire[6] = {0xF6, 0xE5, 0xD4, 0xC3, 0xB2, 0xA1};
  char hex[13];
  BleProtocol::formatWireAddress(wire, hex);
  TEST_ASSERT_EQUAL_STRING("A1B2C3D4E5F6", hex);
}

void test_mtu_carries_the_downlink() {
  // 23-byte downlink + 3-byte ATT notification header.
  TEST_ASSERT_TRUE(BleProtocol::kRequestedMtu >= 26);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_peer_for_a_public_address);
  RUN_TEST(test_peer_for_a_random_address);
  RUN_TEST(test_peer_for_rejects_bad_addresses_and_leaves_peer_alone);
  RUN_TEST(test_format_wire_address_reverses_the_byte_order);
  RUN_TEST(test_mtu_carries_the_downlink);
  return UNITY_END();
}
