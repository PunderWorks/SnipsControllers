#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <esp_system.h>

#include <cstring>

#include "accelerometer.h"
#include "activity.h"
#include "battery.h"
#include "battery_gauge.h"
#include "battery_level_filter.h"
#include "battery_status.h"
#include "boot_screen.h"
#include "buttons.h"
#include "calibration.h"
#include "calibration_store.h"
#include "cell_profile_store.h"
#include "current_sensor.h"
#include "display_layout_store.h"
#include "droid_link.h"
#include "droid_persistence.h"
#include "espnow_link.h"
#include "ble_link.h"
#include "firmware_version.h"
#include "frame_buffer.h"
#include "icm42670p_registers.h"
#include "imu.h"
#include "ina226_registers.h"
#include "loop_pacer.h"
#include "low_battery.h"
#include "menu.h"
#include "oled.h"
#include "packet.h"
#include "pin_assignment.h"
#include "power_config_store.h"
#include "power_button_gestures.h"
#include "power_latch.h"
#include "power_management.h"
#include "rgb_led.h"
#include "screen.h"
#include "screen_brightness.h"
#include "sequence_banner.h"
#include "serial_command.h"
#include "shutdown_screen.h"
#include "status_led.h"
#include "status_screen.h"
#include "uplink_control_gate.h"
#include "uplink_scheduler.h"
#include "xbee_control.h"
#include "xbee_droid_link.h"
#include "xbee_status.h"
#include "xbee_watchdog.h"
#include "diagnostics_log.h"
#include "diagnostics_store.h"

// Pure entry point — wiring only. All real logic lives in dedicated
// subsystem files under src/ + include/; this file just owns real
// peripherals and feeds their raw readings into that logic each tick.

namespace {

PowerOffDetector powerOffDetector;
// Power button double press: opens and closes the menu.
PowerButtonDoublePress powerButtonDoublePress;
ButtonPanel buttonPanel;
OledDisplay oledDisplay;
RgbLed rgbLed;
StatusLedController statusLedController;
BatteryMonitor batteryMonitor;
// The voltage-only level, from VSYS: the battery level on boards without
// the INA226, and the fallback if it stops answering.
BatteryLevelFilter batteryLevelFilter;
// Battery current sense (INA226, PCB #175 on): absent on the first V2
// boards, where begin() finds nothing and the gauge never starts.
CurrentSensor currentSensor;
// The level from the current sense, learning the cells as it goes (see
// battery_gauge.h and cell_learner.h).
BatteryGauge batteryGauge;
// What the menu's Battery screen shows, refreshed every tick.
BatteryStatus batteryStatus;
// The INA226 averages over 282 ms (Ina226::kRunConfig), so reading it
// twice as often as that gains nothing.
constexpr unsigned long kPowerReadIntervalMs = 500;
unsigned long lastPowerReadMs = 0;
CalibrationData calibrationData;
MenuController menuController;
XbeeControl xbeeControl;
// The radios a droid can be reached over; only the active one is on (see
// droid_link.h).
XbeeDroidLink xbeeLink(&xbeeControl);
// Resets an XBee that's stopped answering or bringing downlinks (see
// xbee_watchdog.h).
XbeeWatchdog xbeeWatchdog;
// Drops, resets and how sessions ended, for the Diagnostics menu screen
// (diagnostics_log.h); the view is what that screen reads.
DiagnosticsLog diagnosticsLog;
DiagnosticsView diagnosticsView;
EspNowLink espNowLink;
BleLink bleLink;
DroidLinks droidLinks;
StatusLayout statusLayout = StatusLayout::kStatusBars;
StatusData statusData;
SequenceBanner sequenceBanner;
int signalDbm = 0;
bool signalKnown = false;  // distinguishes "0dBm" from "never queried"
// The link signalDbm came from: another link's reading means nothing.
DroidLinkType signalLinkType = DroidLinkType::kXbee;
Accelerometer accelerometer;
GyroBias gyroBias;
// The last uplink's gyro reading showed the controller being turned; counts
// as activity, since wake-on-motion is only relied on with the gyro off.
bool imuMoving = false;
UplinkPacket lastImuUplink;  // IMU fields of the latest uplink, for the log
ActivityDetector activityDetector;
PowerManager powerManager;
PowerConfig powerConfig;
PowerState previousPowerState;
// Bring-up logging, off after every boot; the `debug` serial command
// toggles it: the once-a-second telemetry, button presses, activity,
// power-state changes and each downlink packet. Saves, shutdowns and
// failures always print.
bool debugLogEnabled = false;
LowBatteryMonitor lowBatteryMonitor;
SerialCommandReader serialCommandReader;
bool wasInLowBatteryCountdown = false;
char deviceSerialLowBuf[9] = {};  // must outlive setup() — see its use below
char deviceMacBuf[13] = {};       // likewise
bool lastReportedPressed[Buttons::kCount] = {};
unsigned long lastTelemetryLogMs = 0;
constexpr unsigned long kTelemetryLogIntervalMs = 1000;
// When uplinks go out: the state stream plus sends on input changes (see
// uplink_scheduler.h).
UplinkScheduler uplinkScheduler;
// Holds control inputs back from the droid while a menu is open.
UplinkControlGate uplinkControlGate;
// Uplinks sent since the last `debug` telemetry line, by kind.
unsigned uplinkStreamCount = 0;
unsigned uplinkAnalogCount = 0;
unsigned uplinkButtonCount = 0;
// Motion Test's own IMU reads while the radio sleeps, at the stream rate.
constexpr unsigned long kUplinkSendIntervalMs =
    UplinkScheduler::kStreamIntervalMs;
unsigned long lastDownlinkMs = 0;  // 0 = never received one
constexpr unsigned long kConnectionTimeoutMs = 5000;
MenuScreen previousMenuScreen = MenuScreen::kInactive;
// Stick/Trigger/Motion Test (see isLiveMenuScreen()) redraw on this timer,
// and only when the text actually changed.
constexpr unsigned long kLiveScreenRefreshMs = 100;
unsigned long lastLiveScreenRefreshMs = 0;
ScreenBuffer lastMenuScreenShown;
// Motion Test reads the IMU itself while the radio sleeps (the uplink
// block, which normally reads it, doesn't run then).
unsigned long lastMotionTestReadMs = 0;
MainMenuItem previousMainMenuItem = MainMenuItem::kSwitchDroid;
// The status screen is re-rendered this often so downlink changes and the
// e-stop blink show promptly, but a frame only goes over I2C when it
// differs from the one already on the panel.
unsigned long lastStatusRefreshMs = 0;
constexpr unsigned long kStatusRefreshIntervalMs = 100;
constexpr unsigned long kEstopBlinkHalfPeriodMs = 500;
FrameBuffer shownStatusFrame;
bool statusFrameShown = false;  // false once anything else is drawn

void copyField(char *dest, size_t destCapacity, const char *src) {
  std::strncpy(dest, src, destCapacity - 1);
  dest[destCapacity - 1] = '\0';
}

bool droidConnected(unsigned long now) {
  return lastDownlinkMs != 0 && now - lastDownlinkMs < kConnectionTimeoutMs;
}

// Every text screen goes through here, so the status screen knows the
// panel no longer shows its last frame.
void showText(const ScreenBuffer &screen) {
  oledDisplay.render(screen);
  statusFrameShown = false;
}

void showMenuScreen() {
  renderMenuScreen(menuController, &lastMenuScreenShown);
  showText(lastMenuScreenShown);
}

// The power-on animation, ending on the boot card, which stays up until
// loop() draws the status screen (see boot_screen.h).
void playBootScreen() {
  FrameBuffer frame;
  for (int i = 0; i < BootScreen::frameCount(); ++i) {
    BootScreen::renderFrame(i, &frame);
    oledDisplay.render(frame);
    delay(BootScreen::frameDurationMs(i));
  }
}

// The "normal operating" screen, shown whenever the on-device menu is
// closed, in the layout picked on Display Config (see status_screen.h).
// With onlyIfChanged, a frame identical to the one on the panel is not
// sent again.
void showOperatingScreen(bool onlyIfChanged = false) {
  const unsigned long now = millis();
  statusData.connected = droidConnected(now);
  statusData.signalBars = signalBarsForDbm(signalDbm, signalKnown);
  statusData.estopSolidPhase = (now / kEstopBlinkHalfPeriodMs) % 2 == 0;
  statusData.sequenceVisible = sequenceBanner.visible(now);
  copyField(statusData.sequenceName, sizeof(statusData.sequenceName),
            sequenceBanner.name());
  statusData.sequenceProgressPercent = sequenceBanner.progressPercent();

  FrameBuffer frame;
  renderStatusScreen(statusData, statusLayout, &frame);
  if (onlyIfChanged && statusFrameShown && frame == shownStatusFrame) return;
  oledDisplay.render(frame);
  shownStatusFrame = frame;
  statusFrameShown = true;
}

bool oledOnFor(const PowerState &state) {
  return state.screen != ScreenPower::kOff;
}

// Applies a power state's OLED effects (see power_management.h) — called
// only on change, not every tick.
// The radio's sleep follows the state too, but through
// droidLinks.setAsleep() each tick, since the low-battery countdown also
// controls it.
void applyPowerState(const PowerState &state) {
  const bool oledShouldBeOn = oledOnFor(state);
  oledDisplay.setPowerOn(oledShouldBeOn);

  // Coming back from OLED-off: the panel's GDRAM still has whatever was
  // last drawn before it powered off, which is fine for the operating
  // screen (redrawn every second regardless) but could be a stale menu
  // screen if the user backed out while it was off. Force one fresh
  // redraw on wake to be safe.
  if (oledShouldBeOn) {
    if (menuController.currentScreen() != MenuScreen::kInactive) {
      showMenuScreen();
    } else {
      showOperatingScreen();
    }
  }
}

// One IMU sample in the board frame with the gyro bias removed (and
// learned from). False without the ICM-42670-P or with its gyro off.
bool readImuSample(ImuSample *out) {
  uint8_t imuBytes[Icm42670p::kSampleLength];
  if (!accelerometer.readSample(imuBytes)) return false;
  *out = imuSampleFromRaw(imuBytes, ImuMountings::kV2);
  gyroBias.update(*out);
  gyroBias.remove(out);
  return true;
}

// Light-sleep wake sources (see shouldLightSleep() in power_management.h):
// any button or the power button pressed (all active-low), or
// accelerometer motion (INT1, active-high and latched, so it stays high
// until loop() clears it via motionDetected()). Stick and trigger
// movement can't raise a GPIO wake; lightSleepFor()'s timer wake covers
// them.
void configureLightSleepWakeSources() {
  for (size_t i = 0; i < Buttons::kCount; ++i) {
    gpio_wakeup_enable(static_cast<gpio_num_t>(Buttons::kPins[i]),
                       GPIO_INTR_LOW_LEVEL);
  }
  gpio_wakeup_enable(
      static_cast<gpio_num_t>(PinAssignment::kPowerButtonSense),
      GPIO_INTR_LOW_LEVEL);
  // Only with the chip present: on boards without it, INT1's pin could
  // float high and wake the ESP32 constantly.
  if (accelerometer.isPresent()) {
    gpio_wakeup_enable(static_cast<gpio_num_t>(PinAssignment::kAccelInterrupt),
                       GPIO_INTR_HIGH_LEVEL);
  }
  esp_sleep_enable_gpio_wakeup();
}

// Light-sleeps for up to `ms`, returning early on any wake source above.
// millis() keeps counting through the sleep. The power latch and SLEEP_RQ
// are held at their current levels while asleep: the latch dropping would
// cut power, and SLEEP_RQ dropping would wake the XBee.
void lightSleepFor(unsigned long ms) {
  const auto latchPin = static_cast<gpio_num_t>(PinAssignment::kPowerLatchHold);
  const auto sleepRqPin = static_cast<gpio_num_t>(PinAssignment::kXbeeSleepRq);
  gpio_hold_en(latchPin);
  gpio_hold_en(sleepRqPin);
  esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(ms) * 1000ULL);
  esp_light_sleep_start();
  gpio_hold_dis(sleepRqPin);
  gpio_hold_dis(latchPin);
}

// The status color for `state` at the user's chosen LED brightness (see
// status_led.h).
RgbColor statusColor(SystemState state) {
  return scaleColor(statusLedController.colorFor(state),
                    ledBrightnessScale(powerConfig.ledBrightnessPercent));
}

// Notifies Amidala this controller is powering off intentionally (so it
// doesn't wait out a stale-connection timeout), plays the goodbye
// animation (shutdown_screen.h) if `animate`, then cuts power. Capped
// total duration (about 1.3 s animated, 300 ms otherwise) so a
// non-responsive radio can't hang the shutdown indefinitely.
void performGracefulShutdown(bool animate) {
  Serial.println("Shutting down...");

  // What was counted this session, and the level the next power-on
  // compares with to tell whether it's the same cell (cell_learner.h).
  if (batteryGauge.started()) CellProfileStore::save(batteryGauge.profile());
  // Marks this session as ended on purpose, so the next boot doesn't read
  // the power-on as power lost (diagnostics_log.h).
  DiagnosticsStore::saveSession(diagnosticsLog.shutdownRecord(millis()));

  FrameBuffer frame;
  if (animate) {
    oledDisplay.setPowerOn(true);
    ShutdownScreen::renderFrame(0, &frame);
    oledDisplay.render(frame);
  }

  // Wake the radio if it's asleep (radio sleep stage, or the low-battery
  // countdown), or the shutdown packets below never leave. The retry
  // delays give it time to wake (the XBee polls its parent).
  droidLinks.setAsleep(false);
  DroidLink *link = droidLinks.active();

  UplinkPacket shutdownPacket;
  shutdownPacket.flags = UplinkPacket::kFlagShuttingDown;
  uint8_t buf[Packet::kUplinkEncodedSize];
  const size_t length =
      Packet::encodeUplink(shutdownPacket, buf, sizeof(buf));

  constexpr int kShutdownRetries = 3;
  constexpr unsigned long kShutdownRetryDelayMs = 100;
  for (int i = 0; i < kShutdownRetries; ++i) {
    if (length > 0 && link != nullptr) {
      link->send(buf, static_cast<uint16_t>(length), /*reliable=*/true);
    }
    delay(kShutdownRetryDelayMs);
  }

  // The packets went out while the goodbye card was up; hold it for the
  // rest of its time, then play the collapse.
  if (animate) {
    const unsigned long sentMs = kShutdownRetries * kShutdownRetryDelayMs;
    const unsigned long cardMs = ShutdownScreen::frameDurationMs(0);
    if (cardMs > sentMs) delay(cardMs - sentMs);
    for (int i = 1; i < ShutdownScreen::frameCount(); ++i) {
      ShutdownScreen::renderFrame(i, &frame);
      oledDisplay.render(frame);
      delay(ShutdownScreen::frameDurationMs(i));
    }
  }

  // Off before the spin below: the rail can stay up for seconds while the
  // power button is still held, and a watchdog reset then would bring the
  // board straight back up (RXD0's pull-up re-holds the latch on V2).
  disableLoopWDT();
  digitalWrite(PinAssignment::kPowerLatchHold, LOW);
  // The rail should collapse almost immediately; spin here rather than
  // falling back into loop() in an undefined half-shutdown state in case
  // it doesn't.
  while (true) {
  }
}

const char *chargeStateName(ChargeState state) {
  switch (state) {
    case ChargeState::kDone: return "done";
    case ChargeState::kCharging: return "charging";
    case ChargeState::kRecoverableFault: return "recoverable-fault";
    case ChargeState::kLatchedFault: return "latched-fault";
    default: return "unknown";
  }
}

const char *resetReasonName(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "other watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return "other";  // includes the USB reset that ends an upload
  }
}

BootCause bootCauseFor(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return BootCause::kPowerOn;
    case ESP_RST_SW: return BootCause::kSoftware;
    case ESP_RST_PANIC: return BootCause::kPanic;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return BootCause::kWatchdog;
    case ESP_RST_BROWNOUT: return BootCause::kBrownout;
    default: return BootCause::kOther;
  }
}

// Keeps the Diagnostics screen's view current, saves the records when
// they're due, and reads the XBee's join status once a second while its
// page is open.
void updateDiagnostics(bool radioAsleep, bool secondTick, unsigned long now) {
  diagnosticsLog.update(!radioAsleep && menuController.hasCurrentDroid(),
                        droidConnected(now), droidLinks.activeType(), now);
  if (menuController.consumeDiagnosticsClearConfirmed()) {
    diagnosticsLog.clear();
    Serial.println("Diagnostics cleared.");
  }
  if (diagnosticsLog.consumeSaveDue(now)) {
    DiagnosticsStore::saveSession(diagnosticsLog.current(now));
  }
  if (diagnosticsLog.consumeTotalsSaveDue()) {
    DiagnosticsStore::saveTotals(diagnosticsLog.totals());
  }

  if (menuController.currentScreen() != MenuScreen::kDiagnostics) return;
  diagnosticsView.session = diagnosticsLog.current(now);
  diagnosticsView.previous = diagnosticsLog.previous();
  diagnosticsView.previousEnd = diagnosticsLog.previousEnd();
  diagnosticsView.totals = diagnosticsLog.totals();
  diagnosticsView.xbeeFitted = xbeeControl.present();
  if (secondTick && menuController.selectedDiagnosticsPage() ==
                        DiagnosticsPage::kXbee) {
    uint8_t length = 0;
    diagnosticsView.xbeeAiKnown =
        xbeeControl.present() && !xbeeLink.sleepRequested() &&
        xbeeControl.queryRaw("AI", &diagnosticsView.xbeeAi, 1, &length, 30) &&
        length == 1;
  }
}

// "battery" command: one fresh VSYS reading, raw and calibrated, next to
// what the display shows, to compare with a multimeter on the cell.
void printBatteryReading() {
  const int raw = analogRead(PinAssignment::kVsysSense);
  const int pinMillivolts = analogReadMilliVolts(PinAssignment::kVsysSense);
  Serial.printf(
      "VSYS: raw %d, pin %d mV, VSYS %.3f V, %d%% now, %d%% shown\n", raw,
      pinMillivolts, batteryMonitor.vsysVoltsFor(pinMillivolts),
      batteryMonitor.percentForPinMillivolts(pinMillivolts),
      batteryLevelFilter.percent());
  if (!currentSensor.isPresent()) {
    Serial.println("INA226: not fitted on this board");
    return;
  }
  const PowerReading reading = currentSensor.read();
  const BatteryStatus status = batteryGauge.status();
  const CellProfile &profile = batteryGauge.profile();
  Serial.printf(
      "INA226: %s %.3f V, %.1f mA now, %.1f mA avg, %d%% shown (%s)\n",
      reading.valid ? "VBAT" : "no reading,", reading.volts,
      reading.milliamps, status.averageMilliamps, batteryGauge.percent(),
      batteryGauge.fresh(millis()) ? "gauge" : "VSYS fallback");
  Serial.printf(
      "Cell: %.0f mAh from %u run(s), R %.3f Ohm from %u step(s), chain %s "
      "%.0f mAh, low %.0f%%\n",
      status.capacityMah, static_cast<unsigned>(profile.capacitySamples),
      profile.resistanceOhms, static_cast<unsigned>(profile.resistanceSamples),
      profile.chainFromFull ? "from full" : "partial", profile.chainMah,
      profile.chainLowPercent);
}

// Probes and resets the XBee when downlinks stop (see xbee_watchdog.h).
// The probe blocks up to 300 ms, but only while no droid is heard anyway.
void checkXbeeWatchdog(bool radioAsleep, unsigned long now) {
  const bool watching = xbeeControl.present() &&
                        droidLinks.activeType() == DroidLinkType::kXbee &&
                        !radioAsleep && menuController.hasCurrentDroid();
  const XbeeWatchdogAction action =
      xbeeWatchdog.update(watching, droidConnected(now), now);
  switch (action) {
    case XbeeWatchdogAction::kNone:
      return;
    case XbeeWatchdogAction::kProbe: {
      uint8_t ai = 0;
      uint8_t length = 0;
      const bool answered =
          xbeeControl.queryRaw("AI", &ai, 1, &length, 300) && length == 1;
      xbeeWatchdog.onProbeResult(answered, now);
      if (answered) {
        Serial.printf("XBee watchdog: no downlinks, AI %02X: %s\n", ai,
                      XbeeStatus::associationText(ai));
      } else {
        Serial.println("XBee watchdog: no downlinks, XBee not answering.");
      }
      return;
    }
    case XbeeWatchdogAction::kResetUnresponsive:
    case XbeeWatchdogAction::kResetSilent: {
      const XbeeResetReason reason =
          action == XbeeWatchdogAction::kResetUnresponsive
              ? XbeeResetReason::kUnresponsive
              : XbeeResetReason::kSilent;
      Serial.printf("XBee watchdog: resetting the XBee (%s).\n",
                    XbeeWatchdog::reasonText(reason));
      xbeeControl.resetModule();
      xbeeWatchdog.onReset(reason, now);
      diagnosticsLog.onXbeeReset(reason);
      return;
    }
  }
}

// "xbee" command: why a droid shows "Searching...". AI says whether the
// radio joined and, if not, why (see xbee_status.h); CH 0 and MY FFFE also
// mean not joined. ID is the PAN this controller is set to, OP the one it's
// actually on.
void printXbeeHex(const char *command) {
  uint8_t value[8];
  uint8_t length = 0;
  Serial.printf(" %s ", command);
  if (!xbeeControl.queryRaw(command, value, sizeof(value), &length)) {
    Serial.print("?");
    return;
  }
  for (uint8_t i = 0; i < length; ++i) Serial.printf("%02X", value[i]);
}

void printXbeeStatus() {
  // The carrier's own status lines, read live: ON/SLEEP is high while the
  // XBee is awake, CTS low while it's ready to take bytes. SLEEP_RQ is our
  // output (low = stay awake), reported as last driven.
  Serial.printf("XBee pins: ON/SLEEP %s, CTS %s, SLEEP_RQ %s\n",
                digitalRead(PinAssignment::kXbeeOnSleep) == HIGH ? "high (awake)"
                                                                 : "low (asleep)",
                digitalRead(PinAssignment::kXbeeCts) == LOW ? "low (ready)"
                                                            : "high (not ready)",
                xbeeLink.sleepRequested() ? "high" : "low");
  Serial.printf("XBee watchdog resets: %u (last: %s)\n",
                static_cast<unsigned>(xbeeWatchdog.resetCount()),
                XbeeWatchdog::reasonText(xbeeWatchdog.lastResetReason()));
  uint8_t ai = 0;
  uint8_t length = 0;
  // A full second, well past any AT reply, so a slow answer still shows.
  if (!xbeeControl.queryRaw("AI", &ai, 1, &length, 1000) || length != 1) {
    char reason[40];
    xbeeControl.describeLastFailure(reason, sizeof(reason));
    Serial.printf("XBee: no answer (%s). Found at boot: %s. Sleep requested: "
                  "%s.\n",
                  reason[0] != '\0' ? reason : "unexpected reply length",
                  xbeeControl.present() ? "yes" : "no",
                  xbeeLink.sleepRequested() ? "yes" : "no");
    return;
  }
  Serial.printf("XBee AI %02X: %s\n", ai, XbeeStatus::associationText(ai));
  Serial.print("XBee");
  printXbeeHex("ID");
  printXbeeHex("OP");
  printXbeeHex("CH");
  printXbeeHex("MY");
  printXbeeHex("EE");
  Serial.println();
}

// Bring-up commands from the serial monitor (see serial_command.h).
void handleSerialCommands() {
  while (Serial.available() > 0) {
    const SerialCommand command =
        serialCommandReader.feed(static_cast<char>(Serial.read()));
    if (command == SerialCommand::kBattery) printBatteryReading();
    if (command == SerialCommand::kXbee) printXbeeStatus();
    if (command == SerialCommand::kDebug) {
      debugLogEnabled = !debugLogEnabled;
      Serial.println(debugLogEnabled ? "Debug log on." : "Debug log off.");
    }
    if (command == SerialCommand::kHang) {
      Serial.println("Hanging: the watchdog should reboot the board in 5 s.");
      while (true) {
      }
    }
  }
}

// The droid in use at power-off, by the name saved when it changed, and
// its radio back on. A controller updated from firmware that didn't save
// the name works it out instead from the XBee's PAN ID, which the module
// keeps in its own flash (see droid_persistence.h); no match (first boot,
// or after a Factory Reset) leaves "(none)".
void restoreCurrentDroid() {
  const DroidStore &droidStore = menuController.droidStore();
  char savedName[DroidEntry::kMaxNameLength + 1] = {};
  if (DroidPersistence::loadCurrent(savedName, sizeof(savedName))) {
    for (size_t i = 0; i < droidStore.count(); ++i) {
      const DroidEntry &droid = droidStore.at(i);
      if (std::strcmp(droid.name, savedName) != 0) continue;
      menuController.setCurrentDroidName(droid.name);
      menuController.consumeCurrentDroidChanged();  // already saved
      const DroidSwitchResult result = droidLinks.resume(droid);
      if (result != DroidSwitchResult::kSuccess) {
        Serial.printf("Reconnecting to %s over %s failed (%d).\n", droid.name,
                      droidLinkTypeName(droid.linkType),
                      static_cast<int>(result));
      }
      return;
    }
  }

  char currentPanId[17];
  if (xbeeControl.queryPanId(currentPanId, sizeof(currentPanId))) {
    size_t matchIndex;
    if (droidStore.findByPanId(currentPanId, &matchIndex)) {
      // Saved on the first loop(), so later boots take the path above.
      menuController.setCurrentDroidName(droidStore.at(matchIndex).name);
    }
  } else {
    Serial.println("XBee PAN ID query failed at boot.");
  }
}

}  // namespace

void setup() {
  // Must be the very first thing that happens: the soft-latch circuit only
  // keeps the 3.3V rail up because the power button is physically held.
  // If this pin isn't driven HIGH before the user releases the button,
  // power collapses before the rest of setup() ever runs. See
  // PCB/v2.x/snips/README.md's "Power Architecture" section.
  pinMode(PinAssignment::kPowerLatchHold, OUTPUT);
  digitalWrite(PinAssignment::kPowerLatchHold, HIGH);

  // XBee SLEEP_RQ: must be driven low (stay awake) before anything else
  // touches it — see pin_assignment.h. Harmless with no XBee carrier
  // fitted (see PCB/v2.x/snips/GPIO_table.md).
  pinMode(PinAssignment::kXbeeSleepRq, OUTPUT);
  digitalWrite(PinAssignment::kXbeeSleepRq, LOW);

  // Status LED on straight away, so pressing power shows something at
  // once: the OLED only lights a few seconds later. It shows the color
  // loop() will (battery gauge, or orange/red for charging/a fault),
  // from one VSYS reading and the charger's STAT pins, steady until
  // loop() takes over. Needs the saved LED brightness first.
  powerConfig = PowerConfigStore::load();
  // bq25185 STAT1/STAT2: open-drain, external 10kOhm pull-up to 3V3 (see
  // PCB/v2.x/snips/GPIO_table.md) — plain INPUT, no internal pull needed.
  pinMode(PinAssignment::kChargeStat1, INPUT);
  pinMode(PinAssignment::kChargeStat2, INPUT);
  // Battery current sense, if this board has one (the first V2 boards
  // don't). Read once at boot, before the radio and display draw much, so
  // the gauge starts from a near-rest voltage (see BatteryGauge::begin()).
  const bool currentSensePresent = currentSensor.begin();
  if (currentSensePresent) {
    delay(Ina226::kBootSettleMs);
    batteryGauge.setProfile(CellProfileStore::load());
    batteryGauge.begin(currentSensor.read(), millis());
    currentSensor.startRunning();
  }
  // Calibrated millivolts, not a raw count: see battery.h. The gauge's
  // level when it started, the VSYS level otherwise.
  const int bootBatteryPercent =
      batteryGauge.started()
          ? batteryGauge.percent()
          : batteryMonitor.percentForPinMillivolts(
                analogReadMilliVolts(PinAssignment::kVsysSense));
  const ChargeState bootChargeState = batteryMonitor.chargeStateFor(
      digitalRead(PinAssignment::kChargeStat1) == HIGH,
      digitalRead(PinAssignment::kChargeStat2) == HIGH);
  StatusLedInputs bootLed;
  bootLed.chargerFault = bootChargeState == ChargeState::kLatchedFault;
  bootLed.charging = bootChargeState == ChargeState::kCharging;
  bootLed.batteryPercent = bootBatteryPercent;
  rgbLed.begin();
  rgbLed.show(statusColor(statusLedFor(bootLed).state));

  // 80 MHz instead of the default 240 MHz, the lowest WiFi (ESP-NOW)
  // runs at. Nothing here is compute-bound: the SPI, I2C, RMT and USB
  // peripherals run from the 80 MHz APB clock either way, so only the CPU
  // core slows down. 80 MHz is the lowest speed that keeps the APB at
  // 80 MHz (below it, peripheral clocks drop too).
  setCpuFrequencyMhz(80);

  Serial.begin(115200);

  // Bring-up aid: this board has no external USB-UART bridge chip (see
  // PCB/v2.x/snips/GPIO_table.md) — Serial goes over the
  // ESP32-S3's native USB-CDC peripheral, which has to fully
  // re-enumerate with the host after every reset, so the earliest boot
  // prints can be lost before a monitor reconnects. HWCDC's bool operator
  // reflects the real host-connection state, not just whether begin()
  // was called.
  //
  // Kept to about a second: the wait also runs on every power-on with no
  // computer attached, where it only delays the boot screen. It was 5 s,
  // which covered a slow laptop's reconnect (several seconds were seen on
  // one). At 1 s a slow host can miss the first boot lines (the build and
  // reset reason); everything after reconnecting still prints.
  constexpr unsigned long kSerialWaitMs = 1000;
  const unsigned long serialWaitStartMs = millis();
  while (!Serial && millis() - serialWaitStartMs < kSerialWaitMs) {
    delay(10);
  }

  // Proof of which build is flashed, and why the chip last reset (a
  // watchdog reset shows up here).
  Serial.printf("Snips Controller %s, firmware %s (%s), reset: %s\n",
                PinAssignment::kBoardName, Firmware::kVersion,
                Firmware::kCommit, resetReasonName(esp_reset_reason()));
  // The session saved last is the one before this; the reset reason says
  // how it ended (diagnostics_log.h).
  diagnosticsLog.begin(DiagnosticsStore::loadSession(),
                       DiagnosticsStore::loadTotals(),
                       bootCauseFor(esp_reset_reason()), millis());
  Serial.println(!currentSensePresent ? "Current sense: not fitted"
                 : batteryGauge.started()
                     ? "Current sense: INA226 found"
                     : "Current sense: INA226 found, no valid reading");

  // If the battery is already at/below the critical threshold the
  // instant the device is turned on (e.g. it sat unused long enough to
  // self-discharge), don't run a full boot — show a brief message and
  // cut power immediately rather than starting a session on a battery
  // that's already past the safe-shutdown line. No countdown here (see
  // low_battery.h): unlike the running-countdown case, no session has
  // started yet, so there's nothing to gracefully wind down.
  {
    if (bootBatteryPercent <= BatteryThresholds::kCriticalPercent) {
      Serial.println("Battery critical at boot -- powering off.");
      // Keep what the boot reading taught the learner (the cell's level).
      if (batteryGauge.started()) {
        CellProfileStore::save(batteryGauge.profile());
      }
      if (oledDisplay.begin()) {
        ScreenBuffer emptyScreen;
        renderBatteryEmptyScreen(&emptyScreen);
        showText(emptyScreen);
      }
      constexpr unsigned long kBatteryEmptyMessageMs = 3000;
      delay(kBatteryEmptyMessageMs);
      digitalWrite(PinAssignment::kPowerLatchHold, LOW);
      while (true) {
      }
    }
  }

  // Confirmed against real hardware during bring-up: this line idles HIGH
  // (external pull-up, per PCB/v2.x/snips/stackup/board.kdl)
  // and the switch pulls it to GND when held — active-low, same sense as
  // every other button, just via an external pull-up instead of the
  // internal one. The original active-high assumption had this backwards,
  // which read the button as continuously held from boot and triggered an
  // unwanted graceful-shutdown 3 seconds into every session.
  pinMode(PinAssignment::kPowerButtonSense, INPUT);

  // All buttons wire to GND with the internal pull-up enabled, so LOW =
  // pressed. No classification happens here — Amidala owns single/double/
  // long-press and alt semantics centrally; this firmware only reports
  // debounced raw press/release, via the uplink packet below.
  for (size_t i = 0; i < Buttons::kCount; ++i) {
    pinMode(Buttons::kPins[i], INPUT_PULLUP);
  }

  // Restores any previously-run trigger/stick calibration; defaults to an
  // uncalibrated full ADC range if none has been saved yet.
  calibrationData = CalibrationStore::load();
  activityDetector.setCalibration(calibrationData);
  uplinkControlGate.setCalibration(calibrationData);
  menuController.setStickDeadzonePercent(calibrationData.stickDeadzonePercent);

  // Restores any previously-saved droid list; defaults to empty if none
  // has been saved yet.
  menuController.setDroidStore(DroidPersistence::load());

  // Restores the status screen layout picked on Display Config; Status
  // bars if none has been saved.
  statusLayout = DisplayLayoutStore::load();
  menuController.setStatusLayout(&statusLayout);

  // Previously-saved power management settings (loaded at the top of
  // setup(), for the LED brightness); every idle stage defaults to Never
  // (no behavior change) if none has been saved yet.
  powerManager.setConfig(powerConfig);
  menuController.setPowerConfig(&powerConfig);
  menuController.setBatteryStatus(&batteryStatus);
  menuController.setDiagnosticsView(&diagnosticsView);

  // If the IMU doesn't answer, motion just never counts as activity — no
  // special-casing needed elsewhere.
  if (!accelerometer.begin()) {
    Serial.println("Accelerometer not found at boot (expected on boards "
                   "without it).");
  }

  // After the buttons' pinMode() and accelerometer.begin(), so the wake
  // pins are configured and isPresent() is known.
  configureLightSleepWakeSources();

  xbeeControl.begin();

  // A controller must join a droid's network as a sleepy end device —
  // see xbee_role.h for CE/SM/ET.
  switch (ensureSleepyEndDeviceRole(&xbeeControl)) {
    case XbeeRoleResult::kReconfigured:
      Serial.println("XBee reconfigured as a sleepy end device (CE/SM/ET).");
      break;
    case XbeeRoleResult::kQueryFailed:
      Serial.println("XBee role (CE/SM/ET) query failed at boot.");
      break;
    case XbeeRoleResult::kSetFailed:
      Serial.println("XBee role (CE/SM/ET) could not be set at boot.");
      break;
    case XbeeRoleResult::kAlreadyConfigured:
    case XbeeRoleResult::kNoTransport:
      break;
  }

  droidLinks.set(DroidLinkType::kXbee, &xbeeLink);
  droidLinks.set(DroidLinkType::kEspNow, &espNowLink);
  droidLinks.set(DroidLinkType::kBluetooth, &bleLink);
  menuController.setDroidLinks(&droidLinks);
  menuController.setScanner(DroidLinkType::kEspNow, &espNowLink);
  menuController.setScanner(DroidLinkType::kBluetooth, &bleLink);

  restoreCurrentDroid();

  // The STA MAC, which ESP-NOW sends from, read from eFuse without
  // starting WiFi.
  uint8_t mac[6];
  if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK) {
    std::snprintf(deviceMacBuf, sizeof(deviceMacBuf),
                  "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3],
                  mac[4], mac[5]);
    menuController.setDeviceMac(deviceMacBuf);
  }

  // The module's SL is fixed hardware, so querying it once at boot (for
  // the Device Info screen) is enough — no need to re-query per menu
  // visit. deviceSerialLowBuf must outlive setup() since MenuController
  // only stores the pointer it's given, not a copy.
  if (xbeeControl.querySerialLow(deviceSerialLowBuf,
                                 sizeof(deviceSerialLowBuf))) {
    menuController.setDeviceSerialLow(deviceSerialLowBuf);
  } else {
    Serial.println("XBee SL query failed at boot.");
  }

  // Power-on animation and boot card, so it's obvious the device is
  // booting rather than just dark/unresponsive. The card stays up through
  // the LED check below; loop() then takes over with the status screen.
  if (oledDisplay.begin()) {
    oledDisplay.setDrive(
        screenDriveFor(powerConfig.screenBrightnessPercent));
    playBootScreen();
    constexpr unsigned long kBootCardMs = 300;  // a beat after the last snip
    delay(kBootCardMs);
  } else {
    Serial.println("OLED not found at boot.");
  }

  // Reboots the board if loop() stops returning for 5 s (the task
  // watchdog's timeout and panic setting come from the Arduino core's
  // sdkconfig). Needed on V2 above all: with no reset button and RXD0's
  // pull-up holding the latch, a hung board otherwise stays on until USB
  // and the battery are removed. Started only now, since setup()'s XBee
  // configuration can block for several seconds.
  enableLoopWDT();
}

void loop() {
  const unsigned long now = millis();

  handleSerialCommands();

  const bool powerButtonHeld =
      digitalRead(PinAssignment::kPowerButtonSense) == LOW;

  if (powerOffDetector.update(powerButtonHeld, now)) {
    performGracefulShutdown(/*animate=*/true);  // never returns
  }

  // Read every tick (not just on the telemetry throttle below) — the menu
  // needs a fresh sample at the exact moment of each button press for
  // calibration, and the stick's "roll to extremes" step needs continuous
  // per-tick sampling.
  const int rawTrigger = analogRead(PinAssignment::kAnalogTrigger);
  const int rawStickX = analogRead(PinAssignment::kThumbstickX);
  const int rawStickY = analogRead(PinAssignment::kThumbstickY);

  // Calibrated early (rather than down with the rest of the telemetry
  // below) because the menu's stick-based navigation needs the
  // calibrated percentage, not the raw ADC reading, to pick a threshold
  // that means the same thing on every controller regardless of that
  // unit's own calibration.
  const int triggerPercent =
      AnalogCalibration::calibrateTrigger(rawTrigger, calibrationData);
  int stickXPercent = AnalogCalibration::calibrateStickAxis(
      rawStickX, calibrationData.stickXMin, calibrationData.stickXCenter,
      calibrationData.stickXMax, calibrationData.stickDeadzonePercent);
  int stickYPercent = AnalogCalibration::calibrateStickAxis(
      rawStickY, calibrationData.stickYMin, calibrationData.stickYCenter,
      calibrationData.stickYMax, calibrationData.stickDeadzonePercent);
  // A full corner reads 100/100, not 71/71, for the droid and for Stick
  // Test alike (see squareStick()).
  AnalogCalibration::squareStick(&stickXPercent, &stickYPercent);
  menuController.updateTriggerReading(rawTrigger, triggerPercent);

  bool justPressed[Buttons::kCount] = {};
  for (size_t i = 0; i < Buttons::kCount; ++i) {
    const bool rawPressed = digitalRead(Buttons::kPins[i]) == LOW;
    buttonPanel.update(i, rawPressed, now);

    const bool pressed = buttonPanel.isPressed(i);
    justPressed[i] = pressed && !lastReportedPressed[i];
    if (pressed != lastReportedPressed[i]) {
      lastReportedPressed[i] = pressed;
      if (debugLogEnabled) {
        Serial.print(Buttons::name(i));
        Serial.println(pressed ? " pressed" : " released");
      }
    }
  }

  // On-device menu: a double press of the power button opens it and
  // closes it again from any screen (power_button_gestures.h); once open,
  // Left Up/Down scroll, Stick Click confirms, Bumper backs out, and Macro1
  // confirms calibration and finishes text entry. While the menu is open
  // the uplink carries no control input at all (see uplinkControlGate
  // below), so menu use never reaches the droid.
  //
  // True if anything below actually calls a MenuController mutator this
  // tick — the only reliable way to know the active screen's content may
  // have changed. currentScreen()/selectedMainMenuItem() alone miss any
  // in-place change that doesn't also switch screens (list scrolling,
  // text-entry letter changes, calibration step progress, Display/Power
  // Config value cycling, Stick Deadzone's value, ...); this and
  // menuStateChanged below both feed the redraw decision that follows.
  bool menuInputHandled = false;

  if (powerButtonDoublePress.update(powerButtonHeld, now)) {
    menuController.toggle();
    menuInputHandled = true;
  }

  const bool stickNavFired =
      menuController.tick(rawStickX, rawStickY, stickXPercent, stickYPercent);
  if (stickNavFired) menuInputHandled = true;

  // Button Test (see menu.h's onButtonTestPress()) wants to see every raw
  // button press, including the four normally "stolen" for menu nav
  // below — so while it's active, route all of them there instead of
  // through the usual nav calls. Bumper is the one exception: it still
  // exits via onBack() same as every other screen, which doubles as the
  // test for Bumper itself.
  if (menuController.currentScreen() == MenuScreen::kButtonTest) {
    for (size_t i = 0; i < Buttons::kCount; ++i) {
      if (justPressed[i]) {
        menuController.onButtonTestPress(i);
        menuInputHandled = true;
      }
    }
  } else {
    if (justPressed[Buttons::kLeftUp]) {
      menuController.onUp();
      menuInputHandled = true;
    }
    if (justPressed[Buttons::kLeftDown]) {
      menuController.onDown();
      menuInputHandled = true;
    }
    // Calibration confirms with Macro1 instead of Stick Click: clicking
    // the stick itself risks nudging it right as its center/extreme
    // position is being captured, and there's no button actually
    // labeled "Enter" on this controller for Stick Click to stand in
    // for. Every other screen still confirms with Stick Click.
    const bool onCalibrationScreen =
        menuController.currentScreen() == MenuScreen::kCalibrateStick ||
        menuController.currentScreen() == MenuScreen::kCalibrateTrigger;
    const bool confirmPressed = onCalibrationScreen
                                    ? justPressed[Buttons::kMacro1]
                                    : justPressed[Buttons::kStickClick];
    if (confirmPressed) {
      menuController.onEnter(rawTrigger, rawStickX, rawStickY);
      menuInputHandled = true;
    }
    // Outside calibration, Macro1 finishes a text entry screen (the
    // stick click adds a letter there). onDone() ignores other screens.
    if (!onCalibrationScreen && justPressed[Buttons::kMacro1]) {
      menuController.onDone();
      menuInputHandled = true;
    }
  }
  if (justPressed[Buttons::kBumper]) {
    menuController.onBack();
    menuInputHandled = true;
  }

  int newTriggerMin, newTriggerMax;
  if (menuController.consumeNewTriggerCalibration(&newTriggerMin,
                                                  &newTriggerMax)) {
    calibrationData.triggerMin = newTriggerMin;
    calibrationData.triggerMax = newTriggerMax;
    CalibrationStore::save(calibrationData);
    activityDetector.setCalibration(calibrationData);
    uplinkControlGate.setCalibration(calibrationData);
    Serial.println("Trigger calibration saved.");
  }

  int newCenterX, newCenterY, newMinX, newMaxX, newMinY, newMaxY;
  if (menuController.consumeNewStickCalibration(&newCenterX, &newCenterY,
                                                &newMinX, &newMaxX, &newMinY,
                                                &newMaxY)) {
    calibrationData.stickXCenter = newCenterX;
    calibrationData.stickYCenter = newCenterY;
    calibrationData.stickXMin = newMinX;
    calibrationData.stickXMax = newMaxX;
    calibrationData.stickYMin = newMinY;
    calibrationData.stickYMax = newMaxY;
    CalibrationStore::save(calibrationData);
    activityDetector.setCalibration(calibrationData);
    uplinkControlGate.setCalibration(calibrationData);
    Serial.println("Stick calibration saved.");
  }

  if (menuController.consumeFactoryResetConfirmed()) {
    calibrationData = CalibrationData();
    CalibrationStore::save(calibrationData);
    activityDetector.setCalibration(calibrationData);
    uplinkControlGate.setCalibration(calibrationData);
    Serial.println("Factory reset: calibration cleared.");
    // The learned cell too; the save-due check in loop() stores it.
    batteryGauge.forget();
    diagnosticsLog.clear();
  }

  if (menuController.consumeForgetCellConfirmed()) {
    batteryGauge.forget();
    Serial.println("Learned cell forgotten.");
  }

  // MenuController clears its in-memory droid list as part of factory
  // reset too, and reports that here like any other droid-list change.
  if (menuController.consumeDroidStoreChanged()) {
    DroidPersistence::save(menuController.droidStore());
    Serial.println("Droid list saved.");
  }
  if (menuController.consumeCurrentDroidChanged()) {
    DroidPersistence::saveCurrent(menuController.currentDroidName());
    diagnosticsLog.onDroidChanged();
  }

  // Moves a Find Droid scan along (a no-op otherwise).
  espNowLink.update(now);
  bleLink.update(now);

  // Only touch the display when something actually changed — a full
  // redraw every tick would be needless I2C traffic for static text.
  // currentScreen()/selectedMainMenuItem() catch entering a new screen
  // (including the menu opening and closing); menuInputHandled catches everything
  // else that can change a screen's content without changing screens
  // (list scrolling, text-entry letters, calibration progress, Display/
  // Power Config/Stick Deadzone values, Button Test's last-pressed
  // button, ...). Relying on currentScreen()/selectedMainMenuItem()
  // alone missed all of those — a screen rendered once on entry and
  // then silently never updated again.
  const bool menuStateChanged =
      menuController.currentScreen() != previousMenuScreen ||
      menuController.selectedMainMenuItem() != previousMainMenuItem ||
      menuInputHandled;
  previousMenuScreen = menuController.currentScreen();
  previousMainMenuItem = menuController.selectedMainMenuItem();

  if (menuStateChanged) {
    if (menuController.currentScreen() != MenuScreen::kInactive) {
      showMenuScreen();
      lastLiveScreenRefreshMs = now;
    } else {
      showOperatingScreen();
    }
  } else if (isLiveMenuScreen(menuController.currentScreen()) &&
             now - lastLiveScreenRefreshMs >= kLiveScreenRefreshMs) {
    lastLiveScreenRefreshMs = now;
    ScreenBuffer liveScreen;
    renderMenuScreen(menuController, &liveScreen);
    if (liveScreen != lastMenuScreenShown) {
      lastMenuScreenShown = liveScreen;
      showText(lastMenuScreenShown);
    }
  }

  if (menuController.consumeStatusLayoutChanged()) {
    DisplayLayoutStore::save(statusLayout);
    Serial.println("Display layout saved.");
  }

  if (menuController.consumePowerConfigChanged()) {
    PowerConfigStore::save(powerConfig);
    powerManager.setConfig(powerConfig);
    // A Brightness menu change shows immediately (the LED picks its new
    // level up on its next once-a-second refresh).
    oledDisplay.setDrive(
        screenDriveFor(powerConfig.screenBrightnessPercent));
    Serial.println("Power config saved.");
  }

  if (menuController.consumeStickDeadzoneChanged()) {
    calibrationData.stickDeadzonePercent = menuController.stickDeadzonePercent();
    CalibrationStore::save(calibrationData);
    Serial.println("Stick deadzone saved.");
  }

  // Calibrated millivolts, not a raw count: see battery.h.
  const int vsysPinMillivolts = analogReadMilliVolts(PinAssignment::kVsysSense);
  const bool stat1High = digitalRead(PinAssignment::kChargeStat1) == HIGH;
  const bool stat2High = digitalRead(PinAssignment::kChargeStat2) == HIGH;

  // Low-power mode's idea of "activity" — see activity.h. Buttons use
  // level (isPressed), not just the press edge, so holding one down
  // doesn't let the screen turn off under a long press.
  ActivityInputs activityInputs;
  for (size_t i = 0; i < Buttons::kCount; ++i) {
    if (buttonPanel.isPressed(i)) {
      activityInputs.anyButtonHeld = true;
      break;
    }
  }
  activityInputs.rawStickX = rawStickX;
  activityInputs.rawStickY = rawStickY;
  activityInputs.stickXPercent = stickXPercent;
  activityInputs.stickYPercent = stickYPercent;
  activityInputs.triggerPercent = triggerPercent;
  activityInputs.motion =
      (accelerometer.isPresent() && accelerometer.motionDetected()) ||
      imuMoving;
  const uint8_t activeSources = activityDetector.update(activityInputs);
  powerManager.update(activeSources != 0, now);

  // Logged on each source's rising edge only, so a held input prints
  // once rather than every tick. Behind `debug`, like the button lines.
  if (debugLogEnabled && activityDetector.newlyActiveSources() != 0) {
    char sourcesText[40];
    describeActivitySources(activityDetector.newlyActiveSources(),
                            sourcesText, sizeof(sourcesText));
    Serial.print("Activity: ");
    Serial.println(sourcesText);
  }

  const PowerState currentPowerState = powerManager.currentState();
  if (currentPowerState != previousPowerState) {
    if (debugLogEnabled) {
      Serial.print("Power state: ");
      Serial.println(powerStateName(currentPowerState));
    }
    applyPowerState(currentPowerState);
    previousPowerState = currentPowerState;
  }

  if (powerManager.consumeShouldPowerOff()) {
    Serial.println("Idle timeout reached: powering off.");
    // Usually with the screen already off: don't light it up just to say
    // goodbye to nobody.
    performGracefulShutdown(oledOnFor(currentPowerState));  // never returns
  }

  // Smoothed, with hysteresis, so the reported percent doesn't flicker
  // between neighbours from ADC noise — see battery_level_filter.h. Kept
  // running with the current sense too, as its fallback.
  const int vsysBatteryPercent =
      batteryLevelFilter.update(vsysPinMillivolts, now);
  const ChargeState chargeState =
      batteryMonitor.chargeStateFor(stat1High, stat2High);

  // The current sense's level when it's working (see battery_gauge.h),
  // the VSYS level when the board has none or it stops answering.
  if (batteryGauge.started() &&
      now - lastPowerReadMs >= kPowerReadIntervalMs) {
    lastPowerReadMs = now;
    batteryGauge.update(currentSensor.read(), chargeState, now);
  }
  const bool gaugeFresh = batteryGauge.fresh(now);
  const int batteryPercent =
      gaugeFresh ? batteryGauge.percent() : vsysBatteryPercent;
  if (gaugeFresh) {
    batteryStatus = batteryGauge.status();
  } else {
    batteryStatus = BatteryStatus();
    batteryStatus.percent = batteryPercent;
    batteryStatus.volts = batteryMonitor.vsysVoltsFor(vsysPinMillivolts);
    batteryStatus.charging = chargeState == ChargeState::kCharging;
  }
  if (batteryGauge.started() && batteryGauge.consumeSaveDue(now)) {
    CellProfileStore::save(batteryGauge.profile());
  }

  // Low battery warning/safe-shutdown — see low_battery.h. Checked every
  // tick (not just the once-a-second block below) so the countdown's
  // poweroff fires promptly once it reaches zero.
  lowBatteryMonitor.update(batteryPercent,
                           chargeState == ChargeState::kCharging, now);
  if (lowBatteryMonitor.consumeShouldPowerOff()) {
    performGracefulShutdown(/*animate=*/true);  // never returns
  }

  const bool inLowBatteryCountdown = lowBatteryMonitor.isInShutdownCountdown();
  droidLinks.setAsleep(
      shouldXbeeSleep(currentPowerState, inLowBatteryCountdown));
  const bool radioAsleep = droidLinks.asleep();
  DroidLink *link = droidLinks.active();
  // The gyro feeds the uplink and the Motion Test screen, so it runs only
  // while uplinks go out or that screen is open (about 0.4 mA); with it
  // off the IMU is back in the low-power mode wake-on-motion was tuned in.
  const bool onMotionTest =
      menuController.currentScreen() == MenuScreen::kMotionTest;
  accelerometer.setGyroEnabled(!radioAsleep || onMotionTest);
  if (radioAsleep) imuMoving = false;
  if (onMotionTest && radioAsleep &&
      now - lastMotionTestReadMs >= kUplinkSendIntervalMs) {
    lastMotionTestReadMs = now;
    ImuSample imu;
    if (readImuSample(&imu)) {
      menuController.onImuSample(imu, now);
      // Moving the controller around is the activity on this screen.
      imuMoving = imuShowsMotion(imu);
    }
  }

  // Uplink: what Amidala actually sees. The full state goes out every
  // 50 ms, and at once when a button, the trigger or the stick changes
  // (uplink_scheduler.h), so a press doesn't wait for the next tick.
  // Nothing to send through while the radio sleeps; the droid sees the
  // controller go quiet, the same as if it were switched off.
  if (!radioAsleep && link != nullptr) {

    const bool menuActive =
        menuController.currentScreen() != MenuScreen::kInactive;

    UplinkPacket uplink;
    for (size_t i = 0; i < Buttons::kCount; ++i) {
      if (buttonPanel.isPressed(i)) {
        uplink.buttonMask |= static_cast<uint16_t>(1u << i);
      }
    }
    uplink.triggerPercent = static_cast<uint8_t>(triggerPercent);
    // X sign convention confirmed against this controller's own hardware
    // (positive = physically left, negative = right) but NOT against
    // what Amidala expects -- as of this writing, SnipsRemote just
    // stores stickXPercent as telemetry (see its header comment) and
    // nothing there actually reads it for steering yet, so there's no
    // established convention to match. Whoever wires this up to real
    // driving logic on that side needs to confirm which sign it wants,
    // and either that code or this line adapts -- not both silently
    // assuming different things.
    uplink.stickXPercent = static_cast<int8_t>(stickXPercent);
    uplink.stickYPercent = static_cast<int8_t>(stickYPercent);
    uplink.batteryPercent = static_cast<uint8_t>(batteryPercent);
    uplink.chargeState = chargeState;

    // Safety: no control input reaches the droid while a menu is open, nor
    // after it closes until everything is released (uplink_control_gate.h).
    const bool sendControls = uplinkControlGate.apply(&uplink, menuActive);

    const UplinkSend uplinkSend = uplinkScheduler.decide(uplink, now);
    if (uplinkSend != UplinkSend::kNone) {
      // Tilt and rotation for Amidala's bindings (see imu.h), read over I2C
      // only for a packet that's going out. Left at imuFlags 0 on boards
      // without the ICM-42670-P.
      // Still read while controls are held back: Motion Test and activity
      // detection use it, it just doesn't go out.
      ImuSample imu;
      if (readImuSample(&imu)) {
        menuController.onImuSample(imu, now);
        if (sendControls) fillUplinkImu(imu, &uplink);
        imuMoving = imuShowsMotion(imu);
        lastImuUplink = uplink;
      }

      uint8_t uplinkBuf[Packet::kUplinkEncodedSize];
      const size_t uplinkLength =
          Packet::encodeUplink(uplink, uplinkBuf, sizeof(uplinkBuf));
      if (uplinkLength > 0) {
        // The stream and analog changes go without ACKs or retries, so a
        // frame the radio can't deliver at once is dropped instead of
        // delaying the newer state behind it. Button changes are reliable.
        link->send(uplinkBuf, static_cast<uint16_t>(uplinkLength),
                   UplinkScheduler::isReliable(uplinkSend));
        uplinkScheduler.markSent(uplink, now);
        if (uplinkSend == UplinkSend::kStream) ++uplinkStreamCount;
        if (uplinkSend == UplinkSend::kAnalogChange) ++uplinkAnalogCount;
        if (uplinkSend == UplinkSend::kButtonChange) ++uplinkButtonCount;
      }
    }
  }

  // Downlink: non-blocking poll every tick. Amidala sends one after
  // every uplink; its droid fields stay on the status screen until a
  // newer downlink updates them.
  uint8_t downlinkBuf[Packet::kDownlinkEncodedSize];
  uint16_t downlinkLength = 0;
  if (link != nullptr &&
      link->poll(downlinkBuf, sizeof(downlinkBuf), &downlinkLength)) {
    DownlinkPacket downlink;
    if (Packet::decodeDownlink(downlinkBuf, downlinkLength, &downlink)) {
      lastDownlinkMs = now;
      applyDownlink(downlink, &statusData);
      sequenceBanner.update(downlink, now);
      if (debugLogEnabled) Serial.println("Downlink packet received.");
    }
  }

  checkXbeeWatchdog(radioAsleep, now);
  updateDiagnostics(radioAsleep,
                    now - lastTelemetryLogMs >= kTelemetryLogIntervalMs, now);

  // Feed the status screen every tick — cheap, and keeps its next
  // refresh (below) always showing current data.
  statusData.batteryPercent = batteryPercent;
  statusData.batteryVisible =
      !lowBatteryMonitor.isWarning() || lowBatteryMonitor.blinkOn();
  // `Serial` is true while a USB host is connected (see the serial wait
  // in setup()).
  const UsbPower usbPower =
      usbPowerFor(static_cast<bool>(Serial), chargeState);
  statusData.usbPower = usbPower;
  statusData.charging = chargeState == ChargeState::kCharging;
  copyField(statusData.droidName, sizeof(statusData.droidName),
            menuController.hasCurrentDroid() ? menuController.currentDroidName()
                                             : "");

  // Skipped while the menu, the low-battery countdown or a charging fault
  // owns the screen, and while the OLED is off (applyPowerState()
  // redraws on wake).
  if (now - lastStatusRefreshMs >= kStatusRefreshIntervalMs) {
    lastStatusRefreshMs = now;
    if (menuController.currentScreen() == MenuScreen::kInactive &&
        !inLowBatteryCountdown && oledOnFor(currentPowerState) &&
        chargeState != ChargeState::kLatchedFault) {
      showOperatingScreen(/*onlyIfChanged=*/true);
    }
  }

  // Once a second: query local signal strength (blocking, up to ~200ms —
  // too slow to do every tick), update the status LED, show a charging
  // fault, and log human-readable telemetry (not what Amidala sees, just
  // a bring-up check that the values above look right).
  if (now - lastTelemetryLogMs >= kTelemetryLogIntervalMs) {
    lastTelemetryLogMs = now;

    if (droidLinks.activeType() != signalLinkType) {
      signalLinkType = droidLinks.activeType();
      signalKnown = false;
    }
    int rssiDbm = 0;
    if (!radioAsleep && link != nullptr && link->signalDbm(&rssiDbm)) {
      signalDbm = rssiDbm;
      signalKnown = true;
    }
    diagnosticsLog.onBatteryMillivolts(
        static_cast<int>(batteryStatus.volts * 1000.0f));

    // Battery color, blinking while no droid is connected or the battery
    // is low (see status_led.h). Every blink uses the low-battery
    // monitor's phase, so the LED flashes in step with the on-screen
    // battery indicator.
    StatusLedInputs ledInputs;
    ledInputs.chargerFault = chargeState == ChargeState::kLatchedFault;
    ledInputs.charging = chargeState == ChargeState::kCharging;
    ledInputs.droidConnected = droidConnected(now);
    ledInputs.batteryPercent = batteryPercent;
    ledInputs.lowBatteryAlert = lowBatteryMonitor.isWarning() ||
                                lowBatteryMonitor.isInShutdownCountdown();
    const StatusLedShow led = statusLedFor(ledInputs);
    const bool ledOff = led.blinking && !lowBatteryMonitor.blinkOn();
    rgbLed.show(ledOff ? RgbColor{0, 0, 0} : statusColor(led.state));

    // A charging fault takes over the operating screen (but not active
    // menu navigation) for as long as it persists — this checks once a
    // second like the rest of this block rather than every tick, since
    // unlike the bounded 30-second countdown above, a fault can persist
    // for an entire session and redrawing every tick would hog I2C.
    // Skipped while the OLED is off: applyPowerState() redraws on wake.
    if (menuController.currentScreen() == MenuScreen::kInactive &&
        !inLowBatteryCountdown && oledOnFor(currentPowerState) &&
        chargeState == ChargeState::kLatchedFault) {
      ScreenBuffer faultScreen;
      renderChargingFaultScreen(&faultScreen);
      showText(faultScreen);
    }

    // How the last second's uplinks went: counts by kind, and for the
    // reliable ones (button changes) the radio's retries and failed
    // deliveries. Retries or failures here mean the radio link itself is
    // slow; none, with Amidala still lagging, puts the delay on its side.
    const LinkStats uplinkStats =
        link != nullptr ? link->takeStats() : LinkStats();
    const unsigned streamSent = uplinkStreamCount;
    const unsigned analogSent = uplinkAnalogCount;
    const unsigned buttonSent = uplinkButtonCount;
    uplinkStreamCount = uplinkAnalogCount = uplinkButtonCount = 0;

    // Telemetry for bring-up, off unless the `debug` serial command turned
    // it on: a line set every second otherwise buries everything else.
    if (debugLogEnabled) {
      Serial.printf("Uplink: %u stream, %u analog, %u button; %u retries, "
                    "%u failed",
                    streamSent, analogSent, buttonSent, uplinkStats.retries,
                    uplinkStats.failed);
      if (uplinkStats.failed > 0) {
        Serial.printf(" (last status 0x%02X)", uplinkStats.lastFailureStatus);
      }
      Serial.println();
      Serial.print("Battery ");
      Serial.print(batteryPercent);
      Serial.print("% (");
      Serial.print(chargeStateName(chargeState));
      Serial.print("), USB ");
      Serial.println(usbPowerName(usbPower));
      if (gaugeFresh) {
        Serial.printf("Cell %.3f V, %.1f mA (avg %.1f), %s\n",
                      batteryStatus.volts, batteryStatus.milliamps,
                      batteryStatus.averageMilliamps,
                      batteryStatus.capacityLearned ? "capacity learned"
                                                    : "learning capacity");
      }
      Serial.print("Trigger ");
      Serial.print(triggerPercent);
      Serial.println("%");
      Serial.print("Stick X ");
      Serial.print(stickXPercent);
      Serial.print(" Y ");
      Serial.println(stickYPercent);
      // Bench check for the IMU mounting in imu.h: raising the stick end
      // should read pitch +, the right edge roll +, and turning
      // counterclockwise on a table rate Z +.
      if (lastImuUplink.imuFlags != 0) {
        Serial.print("IMU pitch ");
        Serial.print(lastImuUplink.pitchDeg);
        Serial.print(" roll ");
        Serial.print(lastImuUplink.rollDeg);
        Serial.print(" rate X ");
        Serial.print(lastImuUplink.rateDeciDps[0] / 10.0f, 1);
        Serial.print(" Y ");
        Serial.print(lastImuUplink.rateDeciDps[1] / 10.0f, 1);
        Serial.print(" Z ");
        Serial.println(lastImuUplink.rateDeciDps[2] / 10.0f, 1);
      }

      // What low-power mode sees right now — the "Activity:" lines above
      // only print on a rising edge, so an input stuck active shows up
      // only here.
      char activeText[40];
      describeActivitySources(activeSources, activeText, sizeof(activeText));
      Serial.print("Power ");
      Serial.print(powerStateName(currentPowerState));
      Serial.print(", idle ");
      Serial.print(powerManager.idleMs(now) / 1000);
      Serial.print("s, active: ");
      Serial.println(activeText);
    }
  }

  // Low battery countdown takes over the display unconditionally, as the
  // very last thing that can touch it this tick — it must win over
  // anything the menu or the once-a-second operating-screen refresh
  // above just drew. Redrawn every tick (not just on change) rather than
  // tracked for cheapness; a few extra I2C writes for at most 30 seconds
  // is a non-issue.
  if (inLowBatteryCountdown) {
    if (!wasInLowBatteryCountdown) {
      // Force the OLED on, at the user's full brightness, regardless of
      // the current power state. The radio is already asleep: see
      // droidLinks.setAsleep() above.
      oledDisplay.setPowerOn(true);
      oledDisplay.setDrive(
          screenDriveFor(powerConfig.screenBrightnessPercent));
    }
    ScreenBuffer countdownScreen;
    renderLowBatteryCountdownScreen(lowBatteryMonitor.secondsRemaining(),
                                    &countdownScreen);
    showText(countdownScreen);
  } else if (wasInLowBatteryCountdown) {
    // Cancelled (charging plugged in, or the reading recovered) —
    // restore whatever the current power state and menu state say should
    // actually be showing/powered.
    applyPowerState(previousPowerState);
  }
  wasInLowBatteryCountdown = inLowBatteryCountdown;

  if (shouldLightSleep(currentPowerState, usbPower == UsbPower::kHost,
                       chargeState == ChargeState::kCharging,
                       inLowBatteryCountdown)) {
    lightSleepFor(kLightSleepPeriodMs);
  } else {
    // Idle out the rest of this pass's 5 ms slot (see loop_pacer.h).
    // delay() blocks this task, so the FreeRTOS idle task halts the CPU
    // until the next tick interrupt instead of spinning through loop().
    delay(LoopPacer::idleMsAfterPass(now, millis()));
  }
}
