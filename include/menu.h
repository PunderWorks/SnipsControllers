#pragma once

#include "battery_status.h"
#include "calibration.h"
#include "droid_store.h"
#include "power_management.h"
#include "screen.h"
#include "status_screen.h"
#include "text_entry.h"
#include "droid_link.h"
#include "droid_scan.h"
#include "droid_switcher.h"
#include "diagnostics_screen.h"
#include "input_test_screens.h"
#include "motion_test.h"

// Pure on-device menu state machine. Knows nothing about real buttons or
// the display — SnipsController.ino translates physical button edges into
// the nav calls below (and the power button's double press into toggle()),
// and renderMenuScreen() turns the current state into a ScreenBuffer for
// the (already-existing, hardware-touching) OledDisplay to draw.
enum class MenuScreen {
  kInactive,
  kMainMenu,
  // Submenus of the main menu: lists of leaf screens, like kMainMenu.
  kDisplayMenu,
  kCalibrationMenu,
  kTestsMenu,
  kPowerMenu,
  kSwitchDroidList,
  kSwitchDroidResult,
  kManageDroidsList,
  kManageDroidsEnterName,
  // How the droid is reached (DroidLinkType), then its address: a PAN ID
  // for the XBee, a scan (kManageDroidsScan) for ESP-NOW.
  kManageDroidsChooseLink,
  kManageDroidsEnterPanId,
  kManageDroidsScan,
  kManageDroidsEnterEncryption,
  kManageDroidsEnterLinkKey,
  kManageDroidsOptions,
  kManageDroidsDeleteConfirm,
  kCalibrateStick,
  kStickDeadzone,
  kCalibrateTrigger,
  kDisplayConfig,
  kBrightness,
  kPowerConfig,
  // Power > Battery: live level, voltage, current and time left.
  kBatteryStatus,
  kForgetCellConfirm,
  kDeviceInfo,
  // Pages of what went wrong, this session and before (diagnostics_screen.h).
  kDiagnostics,
  kButtonTest,
  kStickTest,
  kTriggerTest,
  kMotionTest,
  kFactoryResetConfirm,
};

// The main menu, in display order. kPower, kDisplay, kCalibration and
// kTests open submenus; the rest open their screen directly.
enum class MainMenuItem {
  kSwitchDroid = 0,
  kManageDroids,
  kDeviceInfo,
  kDiagnostics,
  kPower,
  kDisplay,
  kCalibration,
  kTests,
  kFactoryReset,
  kCount,
};

// The Display submenu.
enum class DisplayMenuItem {
  kBrightness = 0,
  kConfiguration,  // the status screen layout (kDisplayConfig)
  kCount,
};

// The Calibration submenu.
enum class CalibrationMenuItem {
  kStickCalibration = 0,
  kStickDeadzone,
  kTriggerCalibration,
  kCount,
};

// The Power submenu.
enum class PowerMenuItem {
  kBattery = 0,
  kPowerManagement,  // the idle timeouts (kPowerConfig)
  kForgetCell,       // clears what was learned about the cells
  kCount,
};

// The Tests submenu.
enum class TestsMenuItem {
  kButtonTest = 0,
  kStickTest,
  kTriggerTest,
  kMotionTest,
  kCount,
};

// The two choices on the Factory Reset confirmation screen. Up/Down move
// between them, Enter acts on the selected one, Back cancels. Cancel is
// selected when the screen opens, so a stray Enter can't wipe the device.
enum class FactoryResetChoice {
  kReset = 0,
  kCancel,
  kCount,
};

// The two choices on the Forget Learned Cell confirmation screen, like
// Factory Reset's: Cancel is selected when it opens.
enum class ForgetCellChoice {
  kForget = 0,
  kCancel,
  kCount,
};

// One row of a saved droid's options screen (Manage Droids, then pick a
// droid). Up/Down select a row, Enter acts on it.
enum class DroidOptionsRow {
  kRename = 0,      // edit the name, starting from the current one
  kConnection,      // pick the link type, then its address
  kAddress,         // XBee: edit the PAN ID; ESP-NOW/Bluetooth: scan again
  kEncryption,      // toggles; turning on with no key asks for one first
  kLinkKey,         // type a new key (also turns encryption on)
  kDelete,
  kCount,
};

// The options a droid's screen shows, in order, into rows (room for
// kCount); returns how many. Bluetooth droids have no encryption yet, so
// they skip Encryption and Set link key.
int droidOptionsRows(const DroidEntry &droid, DroidOptionsRow *rows);

// One row of the Power Config screen — Up/Down select a row, Enter
// cycles that row's value.
enum class PowerConfigRow {
  kOffTimeout = 0,
  kXbeeSleepTimeout,
  kAutoPoweroffTimeout,
  kCount,
};

// One row of the Brightness screen. Up/Down select a row like Power
// Config, but Left/Right step its percentage down/up by 10, stopping at
// 10% and 100%, and Enter steps up, wrapping 100% back to 10%. Both
// values live in PowerConfig.
enum class BrightnessRow {
  kScreen = 0,
  kLed,
  kCount,
};

const char *mainMenuItemLabel(MainMenuItem item);
const char *displayMenuItemLabel(DisplayMenuItem item);
const char *calibrationMenuItemLabel(CalibrationMenuItem item);
const char *testsMenuItemLabel(TestsMenuItem item);
const char *powerMenuItemLabel(PowerMenuItem item);

// The list a screen returns to on Back (and on finishing, for screens
// that finish on their own): a submenu for the screens inside one, the
// main menu for the rest, kInactive for the main menu itself.
MenuScreen parentMenuScreen(MenuScreen screen);

// True for screens that show live readings (Stick/Trigger/Motion Test,
// Battery),
// which SnipsController.ino redraws on a timer instead of only on input.
bool isLiveMenuScreen(MenuScreen screen);

class MenuController {
 public:
  MenuScreen currentScreen() const { return screen_; }
  MainMenuItem selectedMainMenuItem() const;
  DisplayMenuItem selectedDisplayMenuItem() const {
    return static_cast<DisplayMenuItem>(displayMenuIndex_);
  }
  CalibrationMenuItem selectedCalibrationMenuItem() const {
    return static_cast<CalibrationMenuItem>(calibrationMenuIndex_);
  }
  TestsMenuItem selectedTestsMenuItem() const {
    return static_cast<TestsMenuItem>(testsMenuIndex_);
  }
  FactoryResetChoice selectedFactoryResetChoice() const {
    return static_cast<FactoryResetChoice>(factoryResetChoiceIndex_);
  }
  PowerMenuItem selectedPowerMenuItem() const {
    return static_cast<PowerMenuItem>(powerMenuIndex_);
  }
  ForgetCellChoice selectedForgetCellChoice() const {
    return static_cast<ForgetCellChoice>(forgetCellChoiceIndex_);
  }

  // The power button's double press (power_button_gestures.h): opens the
  // main menu from kInactive, or closes the menu from any screen. Closing
  // backs out one screen at a time, as Bumper would, so each screen's own
  // Back handling (e.g. discarding a calibration in progress) still runs.
  void toggle();

  // Discrete nav events — call at most once per tick, only on a fresh
  // button-press edge (not while held). Meaning depends on the current
  // screen: list navigation on list screens, character scroll on text
  // entry screens.
  void onUp();
  void onDown();
  void onBack();
  // There are no Left/Right buttons; they come from the stick (see
  // tick()). Left/Right step values on the Brightness screen, and Left
  // deletes the last character on the text entry screens.
  void onLeft();
  void onRight();

  // Finishes the text entry screen being shown (Macro1 — see
  // SnipsController.ino): the droid name moves on to the connection
  // choice, the PAN ID to the encryption choice, and the link key is
  // saved (entry starts over if it's empty). An empty name or PAN ID is
  // refused: entry stays open. While editing a saved droid
  // (editingDroid()), the name or PAN ID is saved on its own and the
  // droid's options come back. No-op on other screens.
  void onDone();

  // Enter needs the current raw analog readings so the calibration
  // screens can capture a sample at the moment of confirmation; ignored
  // by every other screen.
  void onEnter(int rawTrigger, int rawStickX, int rawStickY);

  // Call every loop tick regardless of button edges. Two independent
  // things happen here:
  //  - Stick calibration's "roll to extremes" step continuously tracks
  //    min/max from the raw readings — no-op unless currentScreen() ==
  //    kCalibrateStick and its internal flow is in the rolling step.
  //  - The stick doubles as menu navigation via stickXPercent and
  //    stickYPercent, the already-calibrated readings: Up/Down (same
  //    effect as the Left Up/Down buttons) and Left/Right. A threshold
  //    push along whichever axis is pushed further counts as one
  //    discrete nav event, and the stick must return near center before
  //    it can fire again, so holding it doesn't spam repeated scrolls
  //    or brightness steps. Skipped entirely on
  //    kCalibrateStick and kStickTest, where stick position is the data
  //    being captured or shown, not a nav input.
  // Returns true if it fired a nav event, or if stick calibration's
  // rolling progress (sides with enough range) changed, this call —
  // SnipsController.ino needs this to know when to redraw (see its
  // menuStateChanged comment).
  bool tick(int rawStickX, int rawStickY, int stickXPercent,
            int stickYPercent);

  TriggerCalibrationFlow::Step triggerCalibrationStep() const {
    return triggerFlow_.currentStep();
  }
  StickCalibrationFlow::Step stickCalibrationStep() const {
    return stickFlow_.currentStep();
  }
  bool stickCalibrationHasEnoughRange() const {
    return stickFlow_.hasEnoughRange();
  }
  int stickCalibrationSidesDone() const {
    return stickFlow_.sidesWithEnoughRange();
  }

  // Each returns true exactly once, the tick a new result becomes ready
  // to persist, and writes it into the output params.
  bool consumeNewTriggerCalibration(int *outMin, int *outMax);
  bool consumeNewStickCalibration(int *outCenterX, int *outCenterY,
                                   int *outMinX, int *outMaxX, int *outMinY,
                                   int *outMaxY);
  bool consumeFactoryResetConfirmed();
  // True once after Forget Learned Cell is confirmed: SnipsController.ino
  // clears the learned cell profile (cell_learner.h).
  bool consumeForgetCellConfirmed();

  // Button Test screen (bring-up/support tool — see PCB/v2.x/snips/README.md's
  // Bringup Sequence, step 6): records the most recent raw button press
  // for display, by index into Buttons::Index. While this screen is
  // active, SnipsController.ino routes every button's press edge here
  // instead of through the usual nav calls (onUp()/onDown()/onEnter()),
  // including the ones normally "stolen" for nav everywhere else —
  // except Bumper, which still exits the screen via onBack() same as any
  // other screen; that exit is itself the test for Bumper. No-op unless
  // this screen is active. -1 means "nothing pressed yet since the
  // screen was opened".
  void onButtonTestPress(size_t buttonIndex);
  int lastTestedButtonIndex() const { return lastTestedButtonIndex_; }

  // Live readings for the Stick/Trigger/Motion Test screens. The stick
  // readings come from tick(), which also stops stick navigation on
  // Stick Test, so moving the stick there only moves the dot. Call
  // updateTriggerReading() every tick and onImuSample() with each
  // bias-corrected IMU sample (only tracked while Motion Test is open;
  // entering it, or Enter on it, starts the yaw and max-g over).
  void updateTriggerReading(int raw, int percent);
  void onImuSample(const ImuSample &sample, unsigned long nowMs);
  const StickTestReading &stickTestReading() const { return stickReading_; }
  const TriggerTestReading &triggerTestReading() const {
    return triggerReading_;
  }
  const MotionTestTracker &motionTest() const { return motionTest_; }

  // Droid management — the store is owned here so rendering/navigation
  // can see it directly; SnipsController.ino restores it from
  // DroidPersistence once at boot and re-persists it whenever
  // consumeDroidStoreChanged() reports a change.
  void setDroidStore(const DroidStore &store) { droidStore_ = store; }
  const DroidStore &droidStore() const { return droidStore_; }
  bool consumeDroidStoreChanged();

  // Switch Droid, edits to the droid in use and Factory Reset go through
  // the radios here — set once at boot. May be left null (switching then
  // always reports kNoTransport).
  void setDroidLinks(DroidLinks *links) { links_ = links; }

  // Find Droid's scan for a link type that has one (ESP-NOW). May be left
  // null: the scan screen then never finds anything.
  void setScanner(DroidLinkType type, DroidScanner *scanner);
  const DroidScanner *scanner() const;
  int selectedScanIndex() const { return scanIndex_; }
  // The link type Find Droid is scanning for.
  DroidLinkType scanLinkType() const { return pendingDroid_.linkType; }

  // The connection choice's highlighted link type.
  DroidLinkType selectedLinkType() const {
    return static_cast<DroidLinkType>(linkChoiceIndex_);
  }
  // Whether that link's radio is fitted (the XBee carrier is optional).
  // True when it isn't known.
  bool linkPresent(DroidLinkType type) const;

  // The ESP32's own WiFi MAC (12 hex digits), for Device Info: what a
  // receiver lists to accept this controller. Plain string storage.
  void setDeviceMac(const char *hex) { deviceMac_ = hex; }
  const char *deviceMac() const { return deviceMac_; }

  // The XBee's own SL (queried once at boot, since it's a fixed hardware
  // address) for the Device Info screen — plain string storage, no
  // hardware access here.
  void setDeviceSerialLow(const char *hex) { deviceSerialLow_ = hex; }
  const char *deviceSerialLow() const { return deviceSerialLow_; }

  int selectedDroidListIndex() const { return droidListIndex_; }
  DroidSwitchResult lastSwitchResult() const { return lastSwitchResult_; }
  const TextEntryWidget &nameEntry() const { return nameEntry_; }
  const TextEntryWidget &panIdEntry() const { return panIdEntry_; }
  const TextEntryWidget &linkKeyEntry() const { return linkKeyEntry_; }

  // Encryption while adding a droid: after the PAN ID, an Off/On choice
  // (Up/Down, Enter); On asks for the link key before saving. Editing a
  // saved droid's encryption is on its options screen (DroidOptionsRow).
  // A change to the droid that's currently in use is applied to the radio
  // right away, showing the Switch Droid result screen.
  bool encryptionChoiceOn() const { return encryptionChoiceOn_; }
  // The highlighted row of the selected droid's options (which rows
  // there are depends on its link type, see droidOptionsRows()).
  DroidOptionsRow selectedDroidOptionsRow() const;
  // True while the name, connection, PAN ID, scan or link key is for a
  // saved droid (its options screen), false while adding a new one.
  bool editingDroid() const { return editingDroid_; }

  // The currently-active droid's name, for the status screen — "(none)"
  // (see hasCurrentDroid()) until either a switch succeeds or
  // setCurrentDroidName() seeds it. SnipsController.ino calls the setter
  // once at boot with the name it saved (DroidPersistence::loadCurrent()),
  // or on a controller that never saved one, the droid matching the
  // XBee's PAN ID.
  const char *currentDroidName() const { return currentDroidName_; }
  void setCurrentDroidName(const char *name);
  bool hasCurrentDroid() const;
  // True once each time the current droid's name changes (a switch, a
  // rename, Factory Reset), so SnipsController.ino can save it.
  bool consumeCurrentDroidChanged();

  // Display Config picks the status screen layout (status_screen.h). It
  // edits an externally-owned StatusLayout rather than duplicating it
  // here — set once at boot. Up/Down move the cursor over the layouts
  // (starting on the current one) and Enter switches to the one under
  // it. May be left null (Enter then does nothing).
  void setStatusLayout(StatusLayout *layout) { statusLayout_ = layout; }
  const StatusLayout *statusLayout() const { return statusLayout_; }
  StatusLayout selectedDisplayLayout() const {
    return static_cast<StatusLayout>(displayLayoutIndex_);
  }
  bool consumeStatusLayoutChanged();

  // The Battery screen shows an externally-owned BatteryStatus that
  // SnipsController.ino refreshes every tick — set once at boot. May be
  // left null (the screen then shows an empty status).
  void setBatteryStatus(const BatteryStatus *status) {
    batteryStatus_ = status;
  }
  const BatteryStatus *batteryStatus() const { return batteryStatus_; }

  // Diagnostics shows an externally-owned DiagnosticsView that
  // SnipsController.ino refreshes — set once at boot. May be left null
  // (the pages then show empty records). Up/Down move between pages; Enter
  // goes back, except on the totals page, where it asks to clear and a
  // second Enter confirms (Up/Down or Back cancel).
  void setDiagnosticsView(const DiagnosticsView *view) {
    diagnosticsView_ = view;
  }
  const DiagnosticsView *diagnosticsView() const { return diagnosticsView_; }
  DiagnosticsPage selectedDiagnosticsPage() const {
    return static_cast<DiagnosticsPage>(diagnosticsPageIndex_);
  }
  bool diagnosticsClearPending() const { return diagnosticsClearPending_; }
  // True once after Clear is confirmed: SnipsController.ino clears its
  // DiagnosticsLog.
  bool consumeDiagnosticsClearConfirmed();

  // Power Config edits an externally-owned PowerConfig rather than
  // duplicating its state here — set once at boot, same pattern as
  // setStatusLayout(). May be left null (the menu screen then just
  // does nothing on Enter).
  void setPowerConfig(PowerConfig *config) { powerConfig_ = config; }
  const PowerConfig *powerConfig() const { return powerConfig_; }
  PowerConfigRow selectedPowerConfigRow() const {
    return static_cast<PowerConfigRow>(powerConfigRowIndex_);
  }
  bool consumePowerConfigChanged();

  // Brightness edits the same PowerConfig (setPowerConfig()) and reports
  // changes through consumePowerConfigChanged().
  BrightnessRow selectedBrightnessRow() const {
    return static_cast<BrightnessRow>(brightnessRowIndex_);
  }

  // Stick deadzone: unlike Display/Power Config, this isn't an
  // externally-owned pointer — it's a plain value MenuController tracks
  // itself (SnipsController.ino seeds it once at boot from the loaded
  // CalibrationData, same pattern as setDeviceSerialLow()), since
  // there's only one value and no natural external owner the way
  // PowerConfig is owned elsewhere. Up/Down apply
  // a change immediately (see onUp()/onDown()) rather than needing a
  // separate Enter-to-confirm step.
  void setStickDeadzonePercent(int percent) {
    stickDeadzonePercent_ = percent;
  }
  int stickDeadzonePercent() const { return stickDeadzonePercent_; }
  bool consumeStickDeadzoneChanged();

 private:
  void open();
  void enterMainMenuItem(MainMenuItem item);
  void enterDisplayMenuItem(DisplayMenuItem item);
  void enterCalibrationMenuItem(CalibrationMenuItem item);
  void enterTestsMenuItem(TestsMenuItem item);
  void enterPowerMenuItem(PowerMenuItem item);
  void confirmFactoryReset();
  void startNameEntry(bool editing);
  void finishNameEntry();
  void startLinkChoice(bool editing);
  void chooseLink();
  void startPanIdEntry(bool editing);
  void finishPanIdEntry();
  void startScan(DroidLinkType type, bool editing);
  int droidOptionsRowCount() const;
  void pickScanResult();
  DroidScanner *activeScanner();
  // The droid being added (name, link and address so far), saved with
  // its encryption settings.
  void addPendingDroid(bool encrypted, const char *linkKey);
  void startLinkKeyEntry(bool editing);
  void finishLinkKeyEntry();
  // Back from a step of adding or editing a droid: editing returns to the
  // droid's options, unchanged; adding drops the whole new droid.
  void cancelDroidStep();
  // The text entry widget behind the screen being shown, or nullptr.
  TextEntryWidget *activeTextEntry();
  void onDroidOptionsEnter();
  void finishDroidEdit();
  void stepSelectedBrightness(int (*step)(int percent));
  static int wrapIndex(int index, int count);

  MenuScreen screen_ = MenuScreen::kInactive;
  int mainMenuIndex_ = 0;
  // Each submenu keeps its selection while one of its screens is open, so
  // Back lands on the item you came from. Entering the submenu from the
  // main menu starts it at the top.
  int displayMenuIndex_ = 0;
  int calibrationMenuIndex_ = 0;
  int testsMenuIndex_ = 0;
  int powerMenuIndex_ = 0;
  int factoryResetChoiceIndex_ = static_cast<int>(FactoryResetChoice::kCancel);
  int forgetCellChoiceIndex_ = static_cast<int>(ForgetCellChoice::kCancel);

  TriggerCalibrationFlow triggerFlow_;
  StickCalibrationFlow stickFlow_;

  bool hasNewTriggerCalibration_ = false;
  int pendingTriggerMin_ = 0;
  int pendingTriggerMax_ = 0;

  bool hasNewStickCalibration_ = false;
  int pendingStickCenterX_ = 0;
  int pendingStickCenterY_ = 0;
  int pendingStickMinX_ = 0;
  int pendingStickMaxX_ = 0;
  int pendingStickMinY_ = 0;
  int pendingStickMaxY_ = 0;

  bool factoryResetConfirmed_ = false;
  bool forgetCellConfirmed_ = false;
  const BatteryStatus *batteryStatus_ = nullptr;

  const DiagnosticsView *diagnosticsView_ = nullptr;
  int diagnosticsPageIndex_ = 0;
  bool diagnosticsClearPending_ = false;
  bool diagnosticsClearConfirmed_ = false;

  int lastTestedButtonIndex_ = -1;

  StickTestReading stickReading_;
  TriggerTestReading triggerReading_;
  MotionTestTracker motionTest_;

  // Re-armed once stickYPercent returns near center — see tick().
  bool stickNavArmed_ = true;

  DroidStore droidStore_;
  int droidListIndex_ = 0;
  bool droidStoreChanged_ = false;
  TextEntryWidget nameEntry_{TextEntryWidget::CharSet::kAlphanumeric};
  TextEntryWidget panIdEntry_{TextEntryWidget::CharSet::kHex};
  // Typed as text, stored as hex (see link_key.h).
  TextEntryWidget linkKeyEntry_{TextEntryWidget::CharSet::kAlphanumeric,
                                LinkKey::kMaxTextLength};
  DroidEntry pendingDroid_;
  int linkChoiceIndex_ = 0;
  int scanIndex_ = 0;
  DroidScanner *scanners_[static_cast<int>(DroidLinkType::kCount)] = {};
  const char *deviceMac_ = "(unknown)";
  bool currentDroidChanged_ = false;
  bool encryptionChoiceOn_ = false;
  int droidOptionsRowIndex_ = 0;
  bool editingDroid_ = false;
  // Where Enter/Back go from the Switch Droid result screen: the main menu
  // after Switch Droid, the droid's options after applying an edit.
  MenuScreen switchResultReturn_ = MenuScreen::kMainMenu;
  DroidSwitchResult lastSwitchResult_ = DroidSwitchResult::kSuccess;
  DroidLinks *links_ = nullptr;
  const char *deviceSerialLow_ = "(unknown)";
  char currentDroidName_[DroidEntry::kMaxNameLength + 1] = "(none)";

  StatusLayout *statusLayout_ = nullptr;
  int displayLayoutIndex_ = 0;
  bool statusLayoutChanged_ = false;

  PowerConfig *powerConfig_ = nullptr;
  int powerConfigRowIndex_ = 0;
  int brightnessRowIndex_ = 0;
  bool powerConfigChanged_ = false;

  int stickDeadzonePercent_ = StickDeadzoneOptions::kPercents[1];
  bool stickDeadzoneChanged_ = false;
};

// Decides what text should be on screen for the menu's current state.
// Pure — takes no display dependency, just fills in a ScreenBuffer.
void renderMenuScreen(const MenuController &menu, ScreenBuffer *screen);
