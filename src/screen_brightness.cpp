#include "screen_brightness.h"

#include "brightness_level.h"

namespace {

// SSD1306 contrast steps are much subtler than their numbers suggest
// (perceived brightness changes slowly with contrast). Tune on hardware.
constexpr int kMaxContrast = 0xFF;

// What Adafruit_SSD1306::begin(SSD1306_SWITCHCAPVCC) sets.
constexpr uint8_t kNormalPrecharge = 0xF1;
constexpr uint8_t kNormalVcomh = 0x40;

// The dim steps, 10% to 100%, each a little brighter than the one before.
// VCOMH 0x00 is ~0.65 x VCC, 0x20 ~0.77 x VCC, 0x40 is the normal level.
// Tune on hardware.
constexpr ScreenDrive kDimSteps[] = {
    {0x00, 0x11, 0x00},  // 10%: one-clock precharge phases, lowest VCOMH
    {0x00, 0x21, 0x00},  // 20%: two-clock phase 2 (phase 2 sets brightness)
    {0x00, kNormalPrecharge, 0x00},  // 30%: normal precharge
    {0x00, kNormalPrecharge, 0x20},  // 40%
    {0x00, kNormalPrecharge, kNormalVcomh},  // 50%: contrast 0 alone
    {0x08, kNormalPrecharge, kNormalVcomh},  // 60%
    {0x18, kNormalPrecharge, kNormalVcomh},  // 70%
    {0x30, kNormalPrecharge, kNormalVcomh},  // 80%
    {0x40, kNormalPrecharge, kNormalVcomh},  // 90%
    {0x58, kNormalPrecharge, kNormalVcomh},  // 100%: under half the default
};

uint8_t fullContrast(int brightnessPercent) {
  const int percent = BrightnessLevel::sanitize(brightnessPercent);
  return static_cast<uint8_t>(
      (kMaxContrast * percent + BrightnessLevel::kMaxPercent / 2) /
      BrightnessLevel::kMaxPercent);
}

}  // namespace

ScreenDrive screenDriveFor(int brightnessPercent, int dimPercent,
                           bool dimmed) {
  const uint8_t full = fullContrast(brightnessPercent);
  if (!dimmed) return {full, kNormalPrecharge, kNormalVcomh};
  const int index =
      BrightnessLevel::sanitize(dimPercent) / BrightnessLevel::kStepPercent - 1;
  ScreenDrive dim = kDimSteps[index];
  if (dim.contrast > full) dim.contrast = full;
  return dim;
}

bool screenShouldDim(ScreenPower screen, bool previewingDim,
                     bool inLowBatteryCountdown) {
  if (inLowBatteryCountdown) return false;
  return screen == ScreenPower::kDim || previewingDim;
}
