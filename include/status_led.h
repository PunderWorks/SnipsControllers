#pragma once

#include <cstdint>

// Pure logic mapping overall system state to an RGB status color. Knows
// nothing about the real LED hardware — src/rgb_led.cpp is the thin
// adapter that actually drives it.
//
// Once running, the LED is a battery gauge (green, yellow, red), orange
// while charging, and red for a charger fault. Whether a droid is
// connected shows as a slow blink: steady when connected, blinking when
// not. See statusLedFor().
enum class SystemState {
  kBooting,         // blue, only during the boot color check
  kBatteryHigh,     // green
  kBatteryMedium,   // yellow
  kBatteryLow,      // red
  kCharging,        // orange
  kError,           // red: a latched charger fault
};

namespace StatusLedThresholds {
// Battery percent below which the LED turns yellow.
constexpr int kYellowBelowPercent = 50;
// Battery percent at or below which it turns red.
constexpr int kRedAtOrBelowPercent = 25;
}  // namespace StatusLedThresholds

// What the LED shows, from the state SnipsController.ino already tracks.
struct StatusLedInputs {
  bool chargerFault = false;    // bq25185 latched fault
  bool charging = false;        // bq25185 reports charging
  bool droidConnected = false;  // a downlink arrived recently
  int batteryPercent = 0;       // BatteryLevelFilter's reported percent
  bool lowBatteryAlert = false; // LowBatteryMonitor warning or countdown
};

struct StatusLedShow {
  SystemState state;
  // Flash the color on and off (in the low-battery monitor's blink phase)
  // rather than showing it steadily.
  bool blinking;
};

// A charger fault (steady red) beats charging (steady orange), which
// beats the battery color. The battery color blinks while no droid is
// connected, and also while the low-battery warning or shutdown
// countdown is running, so it stays in step with the on-screen battery
// indicator.
StatusLedShow statusLedFor(const StatusLedInputs &inputs);

// The battery gauge color alone: green at or above 50%, yellow below,
// red at or below 25%.
SystemState batteryLevelState(int batteryPercent);

struct RgbColor {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

class StatusLedController {
 public:
  RgbColor colorFor(SystemState state) const;
};

// The 0-255 scale factor a status LED brightness percentage (see
// brightness_level.h) applies to every channel. Full drive costs ~12-24
// mA depending on color (one or two LED channels lit), a large share of
// the whole controller's draw, and was too bright, so 100% is capped well
// below it (about 30% duty) and the default is 10%. Scales linearly in
// between. An off-grid or out-of-range percentage is sanitized first.
uint8_t ledBrightnessScale(int brightnessPercent);

// Scales each channel by scale/255, rounded to nearest. A scale of 255
// returns the color unchanged.
RgbColor scaleColor(const RgbColor &color, uint8_t scale);
