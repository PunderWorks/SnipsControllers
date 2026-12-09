#include "ble_protocol.h"

DroidSwitchResult BleProtocol::peerFor(const DroidEntry &droid, Peer *peer) {
  Peer result;
  if (!MacAddress::parse(droid.bleAddress, result.address) ||
      droid.bleAddressType > kRandomAddress) {
    return DroidSwitchResult::kInvalidAddress;
  }
  bool allZero = true;
  for (uint8_t byte : result.address) {
    if (byte != 0) allZero = false;
  }
  if (allZero) return DroidSwitchResult::kInvalidAddress;
  result.addressType = droid.bleAddressType;
  *peer = result;
  return DroidSwitchResult::kSuccess;
}

void BleProtocol::formatWireAddress(const uint8_t wire[MacAddress::kBytes],
                                    char out[MacAddress::kHexLength + 1]) {
  uint8_t display[MacAddress::kBytes];
  for (size_t i = 0; i < MacAddress::kBytes; ++i) {
    display[i] = wire[MacAddress::kBytes - 1 - i];
  }
  MacAddress::format(display, out);
}
