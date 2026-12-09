#pragma once

#include <cstddef>
#include <cstdint>

#include "droid_store.h"
#include "droid_switcher.h"
#include "mac_address.h"

// Snips over Bluetooth Low Energy: the GATT layout a receiver offers and
// the checks on a droid's saved address. The controller is the central;
// the receiver advertises kServiceUuid and the controller connects to it.
// The full description, for anyone writing a receiver, is
// docs/wireless-protocol.md. Pure; the radio itself is ble_link.h.
namespace BleProtocol {

// The Snips service, advertised by every receiver.
constexpr const char *kServiceUuid = "5a1c0001-8f1e-4c4b-9d2a-6e5f00c0ffee";
// Controller -> receiver: the uplink packet (packet.h), written without
// response.
constexpr const char *kUplinkUuid = "5a1c0002-8f1e-4c4b-9d2a-6e5f00c0ffee";
// Receiver -> controller: the downlink packet, as notifications.
constexpr const char *kDownlinkUuid = "5a1c0003-8f1e-4c4b-9d2a-6e5f00c0ffee";

// The 23-byte downlink needs an ATT MTU of at least 26 (3 bytes of
// header); the default 23 only carries 20. The controller asks for this
// much when it connects.
constexpr uint16_t kRequestedMtu = 64;

constexpr uint8_t kPublicAddress = 0;
constexpr uint8_t kRandomAddress = 1;

// What the radio needs to reach a droid. The address is in display
// order, most significant byte first.
struct Peer {
  uint8_t address[MacAddress::kBytes] = {};
  uint8_t addressType = kPublicAddress;
};

// Checks a saved Bluetooth droid and fills in peer: kInvalidAddress for an
// address that isn't 12 hex digits, is all zeros, or has an unknown type.
DroidSwitchResult peerFor(const DroidEntry &droid, Peer *peer);

// An address as the BLE stack hands it over (least significant byte
// first) -> 12 hex digits in display order, into out (13 bytes).
void formatWireAddress(const uint8_t wire[MacAddress::kBytes],
                       char out[MacAddress::kHexLength + 1]);

}  // namespace BleProtocol
