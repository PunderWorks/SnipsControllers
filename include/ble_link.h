#pragma once

#include <cstdint>

#include "ble_protocol.h"
#include "ble_reconnect.h"
#include "droid_link.h"
#include "droid_scan.h"

class NimBLEClient;
class NimBLERemoteCharacteristic;

// Bluetooth Low Energy over the ESP32's own radio, as a DroidLink
// (droid_link.h) and as the scanner behind Find Droid (droid_scan.h). The
// controller is the central and connects to the droid, which offers the
// GATT service in ble_protocol.h (described for receivers in
// docs/wireless-protocol.md). Thin hardware adapter over NimBLE, excluded
// from the native build: the address checks and reconnect timing it uses
// are pure and tested natively.
//
// connect() only records the droid; update() connects in the background
// (NimBLE's async connect), and again after a drop, so loop() never waits
// on the radio. The Bluetooth stack runs only while this link is in use
// (and awake) or a scan is going.
class BleLink : public DroidLink, public DroidScanner {
 public:
  DroidSwitchResult connect(const DroidEntry &droid) override;
  void setEnabled(bool enabled) override;
  void forget() override;

  void send(const uint8_t *payload, uint16_t length, bool reliable) override;
  bool poll(uint8_t *out, uint16_t capacity, uint16_t *outLength) override;
  bool signalDbm(int *outDbm) override;

  void startScan() override;
  void stopScan() override;
  bool scanning() const override { return scanning_; }
  const ScanResults &results() const override { return results_; }

  // Call every loop(): connects, handles connection events, and collects
  // scan results.
  void update(unsigned long nowMs);

 private:
  enum class State { kIdle, kConnecting, kReady };

  bool startStack();
  void stopStack();
  void dropConnection();
  // Finds the Snips service on a fresh connection and subscribes to
  // downlinks. False (and disconnects) if the droid doesn't offer it.
  bool setUpConnection();

  BleProtocol::Peer peer_;
  bool peerValid_ = false;
  bool enabled_ = false;
  bool scanning_ = false;
  State state_ = State::kIdle;
  BleReconnect reconnect_;
  NimBLEClient *client_ = nullptr;
  NimBLERemoteCharacteristic *uplink_ = nullptr;
  ScanResults results_;
};
