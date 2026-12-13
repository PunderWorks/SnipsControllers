// Host-side exporter that renders Snips's real firmware OLED screens
// (BootScreen, ShutdownScreen, StatusScreen layouts/alerts, LowBattery, and
// MenuController screens) to JSON with base64 128x64 row-major 1-bit frames.
// Compiled and invoked by scripts/export_oled_screens.py.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "battery_status.h"
#include "boot_screen.h"
#include "buttons.h"
#include "calibration.h"
#include "diagnostics_log.h"
#include "diagnostics_screen.h"
#include "droid_store.h"
#include "firmware_version.h"
#include "frame_buffer.h"
#include "imu.h"
#include "input_test_screens.h"
#include "low_battery.h"
#include "menu.h"
#include "motion_test.h"
#include "power_management.h"
#include "screen.h"
#include "shutdown_screen.h"
#include "status_screen.h"

namespace {

// Classic 5x7 ASCII font (0x20..0x7E) matching Adafruit_GFX's glcdfont.c
// used by OledDisplay::render(const ScreenBuffer &).
constexpr uint8_t kGlcdFont5x7[] = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5F, 0x00, 0x00, 0x00, 0x07, 0x00, 0x07, 0x00,
  0x14, 0x7F, 0x14, 0x7F, 0x14, 0x24, 0x2A, 0x7F, 0x2A, 0x12, 0x23, 0x13, 0x08, 0x64, 0x62,
  0x36, 0x49, 0x56, 0x20, 0x50, 0x00, 0x08, 0x07, 0x03, 0x00, 0x00, 0x1C, 0x22, 0x41, 0x00,
  0x00, 0x41, 0x22, 0x1C, 0x00, 0x2A, 0x1C, 0x7F, 0x1C, 0x2A, 0x08, 0x08, 0x3E, 0x08, 0x08,
  0x00, 0x80, 0x70, 0x30, 0x00, 0x08, 0x08, 0x08, 0x08, 0x08, 0x00, 0x00, 0x60, 0x60, 0x00,
  0x20, 0x10, 0x08, 0x04, 0x02, 0x3E, 0x51, 0x49, 0x45, 0x3E, 0x00, 0x42, 0x7F, 0x40, 0x00,
  0x72, 0x49, 0x49, 0x49, 0x46, 0x21, 0x41, 0x49, 0x4D, 0x33, 0x18, 0x14, 0x12, 0x7F, 0x10,
  0x27, 0x45, 0x45, 0x45, 0x39, 0x3C, 0x4A, 0x49, 0x49, 0x31, 0x41, 0x21, 0x11, 0x09, 0x07,
  0x36, 0x49, 0x49, 0x49, 0x36, 0x46, 0x49, 0x49, 0x29, 0x1E, 0x00, 0x00, 0x14, 0x00, 0x00,
  0x00, 0x40, 0x34, 0x00, 0x00, 0x00, 0x08, 0x14, 0x22, 0x41, 0x14, 0x14, 0x14, 0x14, 0x14,
  0x00, 0x41, 0x22, 0x14, 0x08, 0x02, 0x01, 0x59, 0x09, 0x06, 0x3E, 0x41, 0x5D, 0x59, 0x4E,
  0x7C, 0x12, 0x11, 0x12, 0x7C, 0x7F, 0x49, 0x49, 0x49, 0x36, 0x3E, 0x41, 0x41, 0x41, 0x22,
  0x7F, 0x41, 0x41, 0x41, 0x3E, 0x7F, 0x49, 0x49, 0x49, 0x41, 0x7F, 0x09, 0x09, 0x09, 0x01,
  0x3E, 0x41, 0x41, 0x51, 0x73, 0x7F, 0x08, 0x08, 0x08, 0x7F, 0x00, 0x41, 0x7F, 0x41, 0x00,
  0x20, 0x40, 0x41, 0x3F, 0x01, 0x7F, 0x08, 0x14, 0x22, 0x41, 0x7F, 0x40, 0x40, 0x40, 0x40,
  0x7F, 0x02, 0x1C, 0x02, 0x7F, 0x7F, 0x04, 0x08, 0x10, 0x7F, 0x3E, 0x41, 0x41, 0x41, 0x3E,
  0x7F, 0x09, 0x09, 0x09, 0x06, 0x3E, 0x41, 0x51, 0x21, 0x5E, 0x7F, 0x09, 0x19, 0x29, 0x46,
  0x26, 0x49, 0x49, 0x49, 0x32, 0x03, 0x01, 0x7F, 0x01, 0x03, 0x3F, 0x40, 0x40, 0x40, 0x3F,
  0x1F, 0x20, 0x40, 0x20, 0x1F, 0x3F, 0x40, 0x38, 0x40, 0x3F, 0x63, 0x14, 0x08, 0x14, 0x63,
  0x03, 0x04, 0x78, 0x04, 0x03, 0x61, 0x59, 0x49, 0x4D, 0x43, 0x00, 0x7F, 0x41, 0x41, 0x41,
  0x02, 0x04, 0x08, 0x10, 0x20, 0x00, 0x41, 0x41, 0x41, 0x7F, 0x04, 0x02, 0x01, 0x02, 0x04,
  0x40, 0x40, 0x40, 0x40, 0x40, 0x00, 0x03, 0x07, 0x08, 0x00, 0x20, 0x54, 0x54, 0x78, 0x40,
  0x7F, 0x28, 0x44, 0x44, 0x38, 0x38, 0x44, 0x44, 0x44, 0x28, 0x38, 0x44, 0x44, 0x28, 0x7F,
  0x38, 0x54, 0x54, 0x54, 0x18, 0x00, 0x08, 0x7E, 0x09, 0x02, 0x18, 0xA4, 0xA4, 0x9C, 0x78,
  0x7F, 0x08, 0x04, 0x04, 0x78, 0x00, 0x44, 0x7D, 0x40, 0x00, 0x20, 0x40, 0x40, 0x3D, 0x00,
  0x7F, 0x10, 0x28, 0x44, 0x00, 0x00, 0x41, 0x7F, 0x40, 0x00, 0x7C, 0x04, 0x78, 0x04, 0x78,
  0x7C, 0x08, 0x04, 0x04, 0x78, 0x38, 0x44, 0x44, 0x44, 0x38, 0xFC, 0x18, 0x24, 0x24, 0x18,
  0x18, 0x24, 0x24, 0x18, 0xFC, 0x7C, 0x08, 0x04, 0x04, 0x08, 0x48, 0x54, 0x54, 0x54, 0x24,
  0x04, 0x04, 0x3F, 0x44, 0x24, 0x3C, 0x40, 0x40, 0x20, 0x7C, 0x1C, 0x20, 0x40, 0x20, 0x1C,
  0x3C, 0x40, 0x30, 0x40, 0x3C, 0x44, 0x28, 0x10, 0x28, 0x44, 0x4C, 0x90, 0x90, 0x90, 0x7C,
  0x44, 0x64, 0x54, 0x4C, 0x44, 0x00, 0x08, 0x36, 0x41, 0x00, 0x00, 0x00, 0x77, 0x00, 0x00,
  0x00, 0x41, 0x36, 0x08, 0x00, 0x02, 0x01, 0x02, 0x04, 0x02,
};

void renderScreenBuffer(const ScreenBuffer &sb, FrameBuffer *out) {
  out->clear();
  for (size_t row = 0; row < ScreenBuffer::lineCount(); ++row) {
    const char *text = sb.line(row);
    int x = 0;
    const int y = static_cast<int>(row * 8);
    for (size_t i = 0; text[i] != '\0'; ++i) {
      const unsigned char ch = static_cast<unsigned char>(text[i]);
      if (ch >= 0x20 && ch <= 0x7E) {
        const uint8_t *glyph = &kGlcdFont5x7[(ch - 0x20) * 5];
        for (int col = 0; col < 5; ++col) {
          const uint8_t bits = glyph[col];
          for (int bit = 0; bit < 8; ++bit) {
            if (bits & (1u << bit)) {
              out->setPixel(x + col, y + bit, true);
            }
          }
        }
      }
      x += 6;
    }
  }
}

std::string encodeFrameBase64(const FrameBuffer &fb) {
  static constexpr char kB64[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  uint8_t rowMajor[FrameBuffer::kByteCount] = {};
  for (int y = 0; y < FrameBuffer::kHeight; ++y) {
    for (int x = 0; x < FrameBuffer::kWidth; ++x) {
      if (fb.pixel(x, y)) {
        rowMajor[y * (FrameBuffer::kWidth / 8) + (x >> 3)] |=
            static_cast<uint8_t>(0x80u >> (x & 7));
      }
    }
  }

  std::string out;
  out.reserve((sizeof(rowMajor) + 2) / 3 * 4);
  for (size_t i = 0; i < sizeof(rowMajor); i += 3) {
    const uint32_t b0 = rowMajor[i];
    const uint32_t b1 = (i + 1 < sizeof(rowMajor)) ? rowMajor[i + 1] : 0;
    const uint32_t b2 = (i + 2 < sizeof(rowMajor)) ? rowMajor[i + 2] : 0;
    const uint32_t triple = (b0 << 16) | (b1 << 8) | b2;
    out.push_back(kB64[(triple >> 18) & 0x3F]);
    out.push_back(kB64[(triple >> 12) & 0x3F]);
    out.push_back((i + 1 < sizeof(rowMajor)) ? kB64[(triple >> 6) & 0x3F] : '=');
    out.push_back((i + 2 < sizeof(rowMajor)) ? kB64[triple & 0x3F] : '=');
  }
  return out;
}

std::string renderMenuB64(const MenuController &menu) {
  ScreenBuffer sb;
  renderMenuScreen(menu, &sb);
  FrameBuffer fb;
  renderScreenBuffer(sb, &fb);
  return encodeFrameBase64(fb);
}

MenuController makeConfiguredMenu(DroidStore *store, StatusLayout *layout,
                                  PowerConfig *power, BatteryStatus *batt,
                                  DiagnosticsView *diag) {
  store->add("R2-D2", "4133", true, "31323334");
  DroidEntry chopper;
  std::snprintf(chopper.name, sizeof(chopper.name), "Chopper");
  chopper.linkType = DroidLinkType::kEspNow;
  std::snprintf(chopper.address, sizeof(chopper.address), "AABBCCDDEEFF");
  chopper.channel = 6;
  store->add(chopper);

  DroidEntry bd1;
  std::snprintf(bd1.name, sizeof(bd1.name), "BD-1");
  bd1.linkType = DroidLinkType::kBluetooth;
  std::snprintf(bd1.bleAddress, sizeof(bd1.bleAddress), "112233445566");
  bd1.bleAddressType = 1;
  store->add(bd1);

  *layout = StatusLayout::kStatusBars;
  power->offTimeoutSec = 30;
  power->xbeeSleepTimeoutSec = 60;
  power->autoPoweroffTimeoutSec = 300;
  power->screenBrightnessPercent = 80;
  power->ledBrightnessPercent = 10;

  batt->percent = 84;
  batt->volts = 4.028f;
  batt->milliamps = 96.0f;
  batt->averageMilliamps = 92.0f;
  batt->minutesLeft = 695;
  batt->minutesToFull = -1;
  batt->charging = false;
  batt->full = false;
  batt->currentSensePresent = true;
  batt->capacityMah = 1320;
  batt->capacityLearned = true;
  batt->capacitySamples = 3;

  diag->xbeeFitted = true;
  diag->xbeeAiKnown = true;
  diag->xbeeAi = 0x00;
  diag->session.id = 14;
  diag->session.uptimeS = 2715;
  diag->session.linkType = static_cast<uint8_t>(DroidLinkType::kXbee);
  diag->session.drops = 1;
  diag->session.longestGapS = 3;
  diag->session.xbeeHungResets = 0;
  diag->session.xbeeSilentResets = 0;
  diag->session.minBatteryMv = 3890;

  diag->previousEnd = SessionEnd::kPoweredOff;
  diag->previous.id = 13;
  diag->previous.uptimeS = 4320;
  diag->previous.drops = 0;
  diag->previous.longestGapS = 0;
  diag->previous.xbeeHungResets = 0;
  diag->previous.minBatteryMv = 3740;

  diag->totals.lastAddedId = 13;
  diag->totals.sessions = 13;
  diag->totals.drops = 2;
  diag->totals.longestGapS = 4;
  diag->totals.xbeeHungResets = 0;
  diag->totals.xbeeSilentResets = 1;
  diag->totals.minBatteryMv = 3680;
  diag->totals.powerLost = 0;
  diag->totals.brownouts = 0;
  diag->totals.crashes = 0;

  MenuController menu;
  menu.setDroidStore(*store);
  menu.setCurrentDroidName("R2-D2");
  menu.setDeviceMac("A1B2C3D4E5F6");
  menu.setDeviceSerialLow("41A2B3C4");
  menu.setStatusLayout(layout);
  menu.setPowerConfig(power);
  menu.setBatteryStatus(batt);
  menu.setDiagnosticsView(diag);
  menu.setStickDeadzonePercent(3);
  return menu;
}

StatusData baseStatusData() {
  StatusData d;
  d.batteryPercent = 84;
  d.batteryVisible = true;
  d.charging = false;
  d.usbPower = UsbPower::kNotDetected;
  d.link = LinkType::kXbee;
  d.connected = true;
  d.signalBars = 4;
  d.handedness = DownlinkPacket::Handedness::kLeft;
  std::snprintf(d.droidName, sizeof(d.droidName), "R2-D2");
  d.volumePercent = 75;
  d.throttlePercent = 60;
  d.droidBatteryPercent = 91;
  d.estop = false;
  d.motorsDisabled = false;
  d.muse = true;
  d.autoDome = true;
  d.estopSolidPhase = true;
  d.sequenceVisible = false;
  return d;
}

}  // namespace

int main() {
  FrameBuffer fb;
  ScreenBuffer sb;

  std::printf("{\n");
  std::printf("  \"width\": %d,\n", FrameBuffer::kWidth);
  std::printf("  \"height\": %d,\n", FrameBuffer::kHeight);
  std::printf("  \"firmwareVersion\": \"%s\",\n", Firmware::kVersion);

  // 1. Boot sequence
  std::printf("  \"boot\": [\n");
  const int bootCount = BootScreen::frameCount();
  for (int i = 0; i < bootCount; ++i) {
    BootScreen::renderFrame(i, &fb);
    std::printf("    {\"durationMs\": %lu, \"frame\": \"%s\"}%s\n",
                BootScreen::frameDurationMs(i), encodeFrameBase64(fb).c_str(),
                (i + 1 < bootCount) ? "," : "");
  }
  std::printf("  ],\n");

  // 2. Shutdown sequence
  std::printf("  \"shutdown\": [\n");
  const int shutCount = ShutdownScreen::frameCount();
  for (int i = 0; i < shutCount; ++i) {
    ShutdownScreen::renderFrame(i, &fb);
    std::printf("    {\"durationMs\": %lu, \"frame\": \"%s\"}%s\n",
                ShutdownScreen::frameDurationMs(i), encodeFrameBase64(fb).c_str(),
                (i + 1 < shutCount) ? "," : "");
  }
  std::printf("  ],\n");

  // 3. Status layouts & states
  struct LayoutEntry {
    const char *key;
    StatusLayout layout;
  };
  const LayoutEntry layouts[] = {
      {"status_bars", StatusLayout::kStatusBars},
      {"throttle_first", StatusLayout::kThrottleFirst},
      {"side_gauges", StatusLayout::kSideGauges},
      {"logo", StatusLayout::kLogo},
  };
  std::printf("  \"status\": {\n");
  for (size_t li = 0; li < sizeof(layouts) / sizeof(layouts[0]); ++li) {
    const auto &le = layouts[li];
    std::printf("    \"%s\": {\n", le.key);

    auto emitStatus = [&](const char *stateKey, const StatusData &data,
                          bool last) {
      renderStatusScreen(data, le.layout, &fb);
      std::printf("      \"%s\": \"%s\"%s\n", stateKey,
                  encodeFrameBase64(fb).c_str(), last ? "" : ",");
    };

    StatusData d = baseStatusData();
    emitStatus("connected", d, false);

    StatusData searching = d;
    searching.connected = false;
    searching.signalBars = 0;
    searching.muse = false;
    searching.autoDome = false;
    emitStatus("searching", searching, false);

    StatusData estopSolid = d;
    estopSolid.estop = true;
    estopSolid.estopSolidPhase = true;
    emitStatus("estop_solid", estopSolid, false);

    StatusData estopOutline = d;
    estopOutline.estop = true;
    estopOutline.estopSolidPhase = false;
    emitStatus("estop_outline", estopOutline, false);

    StatusData motorsOff = d;
    motorsOff.motorsDisabled = true;
    emitStatus("motors_disabled", motorsOff, false);

    StatusData seq = d;
    seq.sequenceVisible = true;
    std::snprintf(seq.sequenceName, sizeof(seq.sequenceName), "Cantina");
    seq.sequenceProgressPercent = 65;
    emitStatus("sequence", seq, false);

    StatusData chg = d;
    chg.charging = true;
    chg.usbPower = UsbPower::kPowerOnly;
    chg.batteryPercent = 72;
    emitStatus("charging", chg, false);

    StatusData lowOn = d;
    lowOn.batteryPercent = 8;
    lowOn.batteryVisible = true;
    emitStatus("low_battery_on", lowOn, false);

    StatusData lowOff = d;
    lowOff.batteryPercent = 8;
    lowOff.batteryVisible = false;
    emitStatus("low_battery_off", lowOff, true);

    std::printf("    }%s\n",
                (li + 1 < sizeof(layouts) / sizeof(layouts[0])) ? "," : "");
  }
  std::printf("  },\n");

  // 4. Alerts
  std::printf("  \"alerts\": {\n");
  std::printf("    \"low_battery_countdown\": [\n");
  for (int sec = 30; sec >= 1; --sec) {
    renderLowBatteryCountdownScreen(sec, &sb);
    renderScreenBuffer(sb, &fb);
    std::printf("      {\"seconds\": %d, \"frame\": \"%s\"}%s\n", sec,
                encodeFrameBase64(fb).c_str(), (sec > 1) ? "," : "");
  }
  std::printf("    ],\n");

  renderBatteryEmptyScreen(&sb);
  renderScreenBuffer(sb, &fb);
  std::printf("    \"battery_empty\": \"%s\",\n",
              encodeFrameBase64(fb).c_str());

  renderChargingFaultScreen(&sb);
  renderScreenBuffer(sb, &fb);
  std::printf("    \"charging_fault\": \"%s\"\n",
              encodeFrameBase64(fb).c_str());
  std::printf("  },\n");

  // 5. Menu screens
  std::vector<std::pair<std::string, std::string>> menuFrames;
  auto addMenu = [&](const std::string &key, const MenuController &m) {
    menuFrames.emplace_back(key, renderMenuB64(m));
  };

  {
    DroidStore store;
    StatusLayout layout;
    PowerConfig power;
    BatteryStatus batt;
    DiagnosticsView diag;
    MenuController m = makeConfiguredMenu(&store, &layout, &power, &batt, &diag);
    m.toggle();  // open main menu
    for (int i = 0; i < static_cast<int>(MainMenuItem::kCount); ++i) {
      addMenu("main_" + std::to_string(i), m);
      m.onDown();
    }
  }

  // Switch Droid list (0..2)
  {
    DroidStore store;
    StatusLayout layout;
    PowerConfig power;
    BatteryStatus batt;
    DiagnosticsView diag;
    MenuController m = makeConfiguredMenu(&store, &layout, &power, &batt, &diag);
    m.toggle();
    m.onEnter(0, 2048, 2048);  // Switch Droid
    for (int i = 0; i < 3; ++i) {
      addMenu("switch_droid_" + std::to_string(i), m);
      m.onDown();
    }
  }

  // Manage Droids list (0..3)
  {
    DroidStore store;
    StatusLayout layout;
    PowerConfig power;
    BatteryStatus batt;
    DiagnosticsView diag;
    MenuController m = makeConfiguredMenu(&store, &layout, &power, &batt, &diag);
    m.toggle();
    m.onDown();
    m.onEnter(0, 2048, 2048);  // Manage Droids
    for (int i = 0; i < 4; ++i) {
      addMenu("manage_droids_" + std::to_string(i), m);
      m.onDown();
    }
  }

  // Device Info
  {
    DroidStore store;
    StatusLayout layout;
    PowerConfig power;
    BatteryStatus batt;
    DiagnosticsView diag;
    MenuController m = makeConfiguredMenu(&store, &layout, &power, &batt, &diag);
    m.toggle();
    for (int i = 0; i < 2; ++i) m.onDown();
    m.onEnter(0, 2048, 2048);
    addMenu("device_info", m);
  }

  // Diagnostics (0..3)
  {
    DroidStore store;
    StatusLayout layout;
    PowerConfig power;
    BatteryStatus batt;
    DiagnosticsView diag;
    MenuController m = makeConfiguredMenu(&store, &layout, &power, &batt, &diag);
    m.toggle();
    for (int i = 0; i < 3; ++i) m.onDown();
    m.onEnter(0, 2048, 2048);
    for (int i = 0; i < 4; ++i) {
      addMenu("diagnostics_" + std::to_string(i), m);
      m.onDown();
    }
  }

  // Power submenu & children
  {
    DroidStore store;
    StatusLayout layout;
    PowerConfig power;
    BatteryStatus batt;
    DiagnosticsView diag;
    MenuController m = makeConfiguredMenu(&store, &layout, &power, &batt, &diag);
    m.toggle();
    for (int i = 0; i < 4; ++i) m.onDown();
    m.onEnter(0, 2048, 2048);  // Power
    for (int i = 0; i < 3; ++i) {
      addMenu("power_menu_" + std::to_string(i), m);
      m.onDown();
    }
    m.onEnter(0, 2048, 2048);  // Battery
    addMenu("battery_status", m);
    m.onBack();
    m.onDown();
    m.onEnter(0, 2048, 2048);  // Power Management
    for (int i = 0; i < 3; ++i) {
      addMenu("power_config_" + std::to_string(i), m);
      m.onDown();
    }
    m.onBack();
    m.onDown();
    m.onEnter(0, 2048, 2048);  // Forget Learned Cell
    addMenu("forget_cell", m);
  }

  // Display submenu & children
  {
    DroidStore store;
    StatusLayout layout;
    PowerConfig power;
    BatteryStatus batt;
    DiagnosticsView diag;
    MenuController m = makeConfiguredMenu(&store, &layout, &power, &batt, &diag);
    m.toggle();
    for (int i = 0; i < 5; ++i) m.onDown();
    m.onEnter(0, 2048, 2048);  // Display
    addMenu("display_menu_0", m);
    m.onDown();
    addMenu("display_menu_1", m);
    m.onUp();
    m.onEnter(0, 2048, 2048);  // Brightness
    addMenu("brightness_0", m);
    m.onDown();
    addMenu("brightness_1", m);
    m.onBack();
    m.onDown();
    m.onEnter(0, 2048, 2048);  // Configuration
    for (int i = 0; i < 4; ++i) {
      addMenu("display_config_" + std::to_string(i), m);
      m.onDown();
    }
  }

  // Calibration submenu & children
  {
    DroidStore store;
    StatusLayout layout;
    PowerConfig power;
    BatteryStatus batt;
    DiagnosticsView diag;
    MenuController m = makeConfiguredMenu(&store, &layout, &power, &batt, &diag);
    m.toggle();
    for (int i = 0; i < 6; ++i) m.onDown();
    m.onEnter(0, 2048, 2048);  // Calibration
    for (int i = 0; i < 3; ++i) {
      addMenu("calibration_menu_" + std::to_string(i), m);
      m.onDown();
    }
    m.onEnter(0, 2048, 2048);  // Stick Calibration
    addMenu("calibrate_stick", m);
    m.onBack();
    m.onDown();
    m.onEnter(0, 2048, 2048);  // Stick Deadzone
    addMenu("stick_deadzone", m);
    m.onBack();
    m.onDown();
    m.onEnter(0, 2048, 2048);  // Trigger Calibration
    addMenu("calibrate_trigger", m);
  }

  // Tests submenu & children
  {
    DroidStore store;
    StatusLayout layout;
    PowerConfig power;
    BatteryStatus batt;
    DiagnosticsView diag;
    MenuController m = makeConfiguredMenu(&store, &layout, &power, &batt, &diag);
    m.toggle();
    for (int i = 0; i < 7; ++i) m.onDown();
    m.onEnter(0, 2048, 2048);  // Tests
    for (int i = 0; i < 4; ++i) {
      addMenu("tests_menu_" + std::to_string(i), m);
      m.onDown();
    }
    m.onEnter(0, 2048, 2048);  // Button Test
    m.onButtonTestPress(Buttons::kMacro1);
    addMenu("button_test", m);
    m.onBack();

    m.onDown();
    m.onEnter(0, 2048, 2048);  // Stick Test
    m.tick(3120, 2650, 52, 29);
    addMenu("stick_test", m);
    m.onBack();

    m.onDown();
    m.onEnter(0, 2048, 2048);  // Trigger Test
    m.updateTriggerReading(2890, 68);
    addMenu("trigger_test", m);
    m.onBack();

    m.onDown();
    m.onEnter(0, 2048, 2048);  // Motion Test
    ImuSample sample{};
    sample.accelG[0] = 0.08f;
    sample.accelG[1] = -0.17f;
    sample.accelG[2] = 0.98f;
    sample.gyroDps[0] = 2.0f;
    sample.gyroDps[1] = -4.0f;
    sample.gyroDps[2] = 12.0f;
    m.onImuSample(sample, 100);
    addMenu("motion_test", m);
  }

  // Factory Reset
  {
    DroidStore store;
    StatusLayout layout;
    PowerConfig power;
    BatteryStatus batt;
    DiagnosticsView diag;
    MenuController m = makeConfiguredMenu(&store, &layout, &power, &batt, &diag);
    m.toggle();
    for (int i = 0; i < 8; ++i) m.onDown();
    m.onEnter(0, 2048, 2048);  // Factory Reset
    addMenu("factory_reset", m);
  }

  std::printf("  \"menu\": {\n");
  for (size_t i = 0; i < menuFrames.size(); ++i) {
    std::printf("    \"%s\": \"%s\"%s\n", menuFrames[i].first.c_str(),
                menuFrames[i].second.c_str(),
                (i + 1 < menuFrames.size()) ? "," : "");
  }
  std::printf("  }\n");
  std::printf("}\n");
  return 0;
}
