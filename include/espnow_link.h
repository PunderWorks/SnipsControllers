#pragma once

#include <cstdint>

#include "droid_link.h"
#include "droid_scan.h"
#include "espnow_protocol.h"
#include "espnow_scan.h"
#include "packet.h"

// ESP-NOW over the ESP32's own WiFi radio, as a DroidLink (droid_link.h)
// and as the scanner behind Find Droid (droid_scan.h). The frames are
// espnow_protocol.h's, described for receivers in
// docs/wireless-protocol.md. Thin hardware adapter, excluded from the
// native build: the frame format, the settings checks and the scan
// timing it uses are pure and tested natively.
//
// The WiFi radio runs only while this link is in use (and awake) or a
// scan is going; otherwise WiFi is fully off.
class EspNowLink : public DroidLink, public DroidScanner {
 public:
  DroidSwitchResult connect(const DroidEntry &droid) override;
  void setEnabled(bool enabled) override;
  void forget() override;

  void send(const uint8_t *payload, uint16_t length, bool reliable) override;
  bool poll(uint8_t *out, uint16_t capacity, uint16_t *outLength) override;
  bool signalDbm(int *outDbm) override;
  LinkStats takeStats() override;

  void startScan() override;
  void stopScan() override;
  bool scanning() const override { return scan_.scanning(); }
  const ScanResults &results() const override { return results_; }

  // Call every loop(): moves a scan along and collects its replies.
  void update(unsigned long nowMs);

 private:
  bool startRadio();
  void stopRadio();
  void tune(uint8_t channel);
  bool addPeer();
  // After a scan: back to the droid's channel, or WiFi off if this link
  // isn't in use.
  void endScanRadio();


  EspNowProtocol::Peer peer_;
  bool peerValid_ = false;
  bool enabled_ = false;
  bool radioOn_ = false;
  EspNowScan scan_;
  bool wasScanning_ = false;
  ScanResults results_;
};
