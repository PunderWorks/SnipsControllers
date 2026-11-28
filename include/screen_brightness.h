#pragma once

#include <cstdint>

#include "power_management.h"

// The SSD1306 drive settings for a screen brightness. Knows nothing about
// the real display — OledDisplay::setDrive() sends them.
struct ScreenDrive {
  uint8_t contrast;   // 0x81 command, 0-255.
  uint8_t precharge;  // 0xD9 command: phase 2 in the high nibble, phase 1 low.
  uint8_t vcomh;      // 0xDB command: VCOMH deselect level.

  bool operator==(const ScreenDrive &other) const {
    return contrast == other.contrast && precharge == other.precharge &&
           vcomh == other.vcomh;
  }
  bool operator!=(const ScreenDrive &other) const { return !(*this == other); }
};

// The drive for the screen brightness setting (see brightness_level.h),
// or, when `dimmed`, for the dim level setting.
//
// Full: contrast scales linearly up to 0xFF at 100%; the default, 80%, is
// close to the 0xCF that Adafruit_SSD1306 sets at begin(). Precharge and
// VCOMH stay at Adafruit_SSD1306's internal-charge-pump values.
//
// Dim: panels differ a lot at the bottom of their range (on one, contrast
// 0 alone still looked fairly bright; on another, contrast 0 with the
// lowest VCOMH looked off), so the dim level is a setting, not a fixed
// drive. Its ten steps get brighter one knob at a time: shortened
// precharge and lowest VCOMH at 10%, the normal precharge from 30%, VCOMH
// back up to normal by 50% (contrast 0 alone), then rising contrast. Dim
// never gets brighter than the full setting's contrast. Off-grid or
// out-of-range percentages are sanitized first.
ScreenDrive screenDriveFor(int brightnessPercent, int dimPercent,
                           bool dimmed);

// Whether the screen should use its dim drive: in the dim idle stage, or
// while the Brightness menu's Dim row is selected (a live preview), but
// never during the low-battery countdown, which shows at full brightness.
bool screenShouldDim(ScreenPower screen, bool previewingDim,
                     bool inLowBatteryCountdown);
