#pragma once

// Pure logic for battery percentage and bq25185 charge-status decoding.
// Knows nothing about real ADC/GPIO reads — SnipsController.ino does the
// actual analogRead()/digitalRead() and passes raw values in.
enum class ChargeState {
  kDone,               // charge complete, sleep mode, or charging disabled
  kCharging,           // normal charging in progress (incl. auto-recharge)
  kRecoverableFault,   // VIN_OVP, TS hot/cold, or system short
  kLatchedFault,       // ILIM/ISET short, BATOCP, or safety timer expired
};

// Whether the controller is on USB, as far as the board can tell. VBUS
// reaches only the charger's IN pin (no GPIO senses it), so USB shows up
// only indirectly: a computer's USB host is seen by the ESP32-S3's
// native USB, and the charger reporting kCharging means VBUS is present.
// A power-only supply (wall charger, power bank) with the charger
// reporting done is indistinguishable from running on battery: STAT
// reads the same for "charge complete" and "no input power".
enum class UsbPower {
  kNotDetected,  // On battery, or USB power the board can't see.
  kPowerOnly,    // Charging, so VBUS is present, but no USB host.
  kHost,         // A USB host (computer) is connected.
};

UsbPower usbPowerFor(bool usbHostConnected, ChargeState chargeState);

// Short lowercase description for Serial logging, e.g. "host connected".
const char *usbPowerName(UsbPower usbPower);

class BatteryMonitor {
 public:
  // Truth table is bq25185 datasheet (SLUSF65A) Table 7-2 "Status Pins
  // State Table" — stat1High/stat2High are the STAT1/STAT2 pin states as
  // read directly (both are open-drain with an external pull-up to 3V3,
  // so HIGH/LOW here is the real electrical state, no polarity inversion).
  ChargeState chargeStateFor(bool stat1High, bool stat2High) const;

  // VSYS sense pin voltage in millivolts (from analogReadMilliVolts(),
  // which applies the ESP32-S3's factory ADC calibration) -> VSYS in
  // volts, through the divide-by-3 network (R_VSYS1/R_VSYS2, see
  // PCB/v2.x/snips/GPIO_table.md).
  float vsysVoltsFor(float pinMillivolts) const;

  // VSYS sense pin millivolts -> battery percentage (0-100), along a
  // Li-ion discharge curve (see kDischargeCurve in battery.cpp). Takes the
  // calibrated pin voltage, not a raw ADC count: raw counts on the S3 are
  // not a fixed fraction of 3.3 V, and their gain and offset vary from
  // chip to chip. Always 0-100: readings above the curve's top point
  // (4.05 V: a cell straight off the charger, or VSYS held at 4.5 V on
  // USB) are 100, and readings below its bottom point are 0.
  int percentForPinMillivolts(int pinMillivolts) const;

  // Same mapping as percentForPinMillivolts(), but unrounded (0.0-100.0)
  // and taking a fractional reading, so an averaged value keeps its
  // precision.
  float percentExactForPinMillivolts(float pinMillivolts) const;

  // The same curve by VSYS voltage under the controller's ~100 mA load
  // (0.0-100.0), for callers that already have volts rather than a sense
  // pin reading.
  float percentExactForVsysVolts(float vsysVolts) const;

 private:
  static constexpr float kVsysDividerRatio = 3.0f;
};
