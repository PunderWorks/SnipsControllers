#include "battery.h"

#include <cstddef>

UsbPower usbPowerFor(bool usbHostConnected, ChargeState chargeState) {
  if (usbHostConnected) return UsbPower::kHost;
  if (chargeState == ChargeState::kCharging) return UsbPower::kPowerOnly;
  return UsbPower::kNotDetected;
}

const char *usbPowerName(UsbPower usbPower) {
  switch (usbPower) {
    case UsbPower::kNotDetected: return "not detected";
    case UsbPower::kPowerOnly: return "power only";
    case UsbPower::kHost: return "host connected";
  }
  return "unknown";
}

ChargeState BatteryMonitor::chargeStateFor(bool stat1High,
                                            bool stat2High) const {
  if (stat1High && stat2High) return ChargeState::kDone;
  if (stat1High && !stat2High) return ChargeState::kCharging;
  if (!stat1High && stat2High) return ChargeState::kRecoverableFault;
  return ChargeState::kLatchedFault;
}

float BatteryMonitor::vsysVoltsFor(float pinMillivolts) const {
  if (pinMillivolts < 0.0f) pinMillivolts = 0.0f;
  return pinMillivolts / 1000.0f * kVsysDividerRatio;
}

int BatteryMonitor::percentForPinMillivolts(int pinMillivolts) const {
  return static_cast<int>(
      percentExactForPinMillivolts(static_cast<float>(pinMillivolts)) + 0.5f);
}

namespace {

struct CurvePoint {
  float vsysVolts;
  float percent;
};

// Single-cell Li-ion (4.2 V charge, as R_VSET1 selects on the bq25185)
// state of charge against VSYS while the controller runs. The shape is
// the usual Li-ion open-circuit curve, steep near full and empty and flat
// through the middle, moved down 50 mV to allow for the sag at the
// controller's ~100 mA load (cell resistance, its protection circuit and
// the charger's BATFET). It holds for any 4.2 V Li-ion or LiPo cell; only
// the chemistry matters, not the brand or capacity. Highest voltage first.
//
// The top is pulled down on purpose: 100% starts at 4.05 V, and 80-100%
// is spread evenly over 3.97-4.05 V. A freshly charged cell under load
// settled at 4.06 V on a board whose divider and ADC read about 1% low,
// and a full cell should show 100%. The cost is that a board reading high
// holds 100% a little longer, which is the better way round to be wrong.
constexpr CurvePoint kDischargeCurve[] = {
    {4.05f, 100.0f}, {4.01f, 90.0f},
    {3.97f, 80.0f},  {3.93f, 75.0f}, {3.90f, 70.0f}, {3.86f, 65.0f},
    {3.82f, 60.0f},  {3.80f, 55.0f}, {3.79f, 50.0f}, {3.77f, 45.0f},
    {3.75f, 40.0f},  {3.74f, 35.0f}, {3.72f, 30.0f}, {3.70f, 25.0f},
    {3.68f, 20.0f},  {3.66f, 15.0f}, {3.64f, 10.0f}, {3.56f, 5.0f},
    {3.22f, 0.0f},
};
constexpr size_t kCurvePoints = sizeof(kDischargeCurve) / sizeof(kDischargeCurve[0]);

}  // namespace

float BatteryMonitor::percentExactForPinMillivolts(float pinMillivolts) const {
  return percentExactForVsysVolts(vsysVoltsFor(pinMillivolts));
}

float BatteryMonitor::percentExactForVsysVolts(float volts) const {
  // Clamp at both ends, so nothing above the top point can read over 100%
  // and nothing below the bottom point under 0%.
  if (volts >= kDischargeCurve[0].vsysVolts) return 100.0f;
  if (volts <= kDischargeCurve[kCurvePoints - 1].vsysVolts) return 0.0f;
  for (size_t i = 1; i < kCurvePoints; ++i) {
    const CurvePoint &upper = kDischargeCurve[i - 1];
    const CurvePoint &lower = kDischargeCurve[i];
    if (volts >= lower.vsysVolts) {
      const float fraction =
          (volts - lower.vsysVolts) / (upper.vsysVolts - lower.vsysVolts);
      return lower.percent + fraction * (upper.percent - lower.percent);
    }
  }
  return 0.0f;  // unreachable: the bottom clamp above catches it
}
