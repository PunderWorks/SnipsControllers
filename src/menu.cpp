#include "menu.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "brightness_level.h"
#include "buttons.h"
#include "firmware_version.h"
#include "link_key.h"

namespace {
// currentDroidName() before any droid is chosen, and after Factory Reset.
constexpr const char *kNoDroidName = "(none)";

// Stick-as-nav thresholds (see MenuController::tick()) — percentages of
// calibrated travel, not raw ADC. Sign convention (positive = up,
// negative = down) confirmed against real hardware. The fire threshold
// was originally 60 but real bring-up testing found that too demanding
// — even a full physical push doesn't reliably reach that percentage in
// every direction on real hardware (calibration accuracy varies by
// direction), so it effectively made "up" not work at all. Lowered to
// 25, with the rearm threshold dropped to match and keep a similar
// proportional hysteresis gap (prevents rapid double-firing right at
// the boundary).
constexpr int kStickNavFireThreshold = 25;
constexpr int kStickNavRearmThreshold = 10;
}  // namespace

const char *mainMenuItemLabel(MainMenuItem item) {
  switch (item) {
    case MainMenuItem::kSwitchDroid: return "Switch Droid";
    case MainMenuItem::kManageDroids: return "Manage Droids";
    case MainMenuItem::kDeviceInfo: return "Device Info";
    case MainMenuItem::kDiagnostics: return "Diagnostics";
    case MainMenuItem::kPower: return "Power";
    case MainMenuItem::kDisplay: return "Display";
    case MainMenuItem::kCalibration: return "Calibration";
    case MainMenuItem::kTests: return "Tests";
    case MainMenuItem::kFactoryReset: return "Factory Reset";
    case MainMenuItem::kCount: break;
  }
  return "Unknown";
}

const char *displayMenuItemLabel(DisplayMenuItem item) {
  switch (item) {
    case DisplayMenuItem::kBrightness: return "Brightness";
    case DisplayMenuItem::kConfiguration: return "Configuration";
    case DisplayMenuItem::kCount: break;
  }
  return "Unknown";
}

const char *calibrationMenuItemLabel(CalibrationMenuItem item) {
  switch (item) {
    case CalibrationMenuItem::kStickCalibration: return "Stick Calibration";
    case CalibrationMenuItem::kStickDeadzone: return "Stick Deadzone";
    case CalibrationMenuItem::kTriggerCalibration:
      return "Trigger Calibration";
    case CalibrationMenuItem::kCount: break;
  }
  return "Unknown";
}

const char *testsMenuItemLabel(TestsMenuItem item) {
  switch (item) {
    case TestsMenuItem::kButtonTest: return "Button Test";
    case TestsMenuItem::kStickTest: return "Stick Test";
    case TestsMenuItem::kTriggerTest: return "Trigger Test";
    case TestsMenuItem::kMotionTest: return "Motion Test";
    case TestsMenuItem::kCount: break;
  }
  return "Unknown";
}

const char *powerMenuItemLabel(PowerMenuItem item) {
  switch (item) {
    case PowerMenuItem::kBattery: return "Battery";
    case PowerMenuItem::kPowerManagement: return "Power Management";
    case PowerMenuItem::kForgetCell: return "Forget Learned Cell";
    case PowerMenuItem::kCount: break;
  }
  return "Unknown";
}

MenuScreen parentMenuScreen(MenuScreen screen) {
  switch (screen) {
    case MenuScreen::kInactive:
    case MenuScreen::kMainMenu:
      return MenuScreen::kInactive;
    case MenuScreen::kBrightness:
    case MenuScreen::kDisplayConfig:
      return MenuScreen::kDisplayMenu;
    case MenuScreen::kCalibrateStick:
    case MenuScreen::kStickDeadzone:
    case MenuScreen::kCalibrateTrigger:
      return MenuScreen::kCalibrationMenu;
    case MenuScreen::kButtonTest:
    case MenuScreen::kStickTest:
    case MenuScreen::kTriggerTest:
    case MenuScreen::kMotionTest:
      return MenuScreen::kTestsMenu;
    case MenuScreen::kBatteryStatus:
    case MenuScreen::kPowerConfig:
    case MenuScreen::kForgetCellConfirm:
      return MenuScreen::kPowerMenu;
    default:
      return MenuScreen::kMainMenu;
  }
}

bool isLiveMenuScreen(MenuScreen screen) {
  return screen == MenuScreen::kStickTest ||
         screen == MenuScreen::kTriggerTest ||
         screen == MenuScreen::kMotionTest ||
         screen == MenuScreen::kManageDroidsScan ||
         screen == MenuScreen::kBatteryStatus ||
         screen == MenuScreen::kDiagnostics;
}

MainMenuItem MenuController::selectedMainMenuItem() const {
  return static_cast<MainMenuItem>(mainMenuIndex_);
}

void MenuController::setCurrentDroidName(const char *name) {
  std::strncpy(currentDroidName_, name, sizeof(currentDroidName_) - 1);
  currentDroidName_[sizeof(currentDroidName_) - 1] = '\0';
  currentDroidChanged_ = true;
}

bool MenuController::consumeCurrentDroidChanged() {
  if (!currentDroidChanged_) return false;
  currentDroidChanged_ = false;
  return true;
}

void MenuController::setScanner(DroidLinkType type, DroidScanner *scanner) {
  const int index = static_cast<int>(type);
  if (index >= 0 && index < static_cast<int>(DroidLinkType::kCount)) {
    scanners_[index] = scanner;
  }
}

const DroidScanner *MenuController::scanner() const {
  return scanners_[static_cast<int>(pendingDroid_.linkType)];
}

DroidScanner *MenuController::activeScanner() {
  return scanners_[static_cast<int>(pendingDroid_.linkType)];
}

int droidOptionsRows(const DroidEntry &droid, DroidOptionsRow *rows) {
  int count = 0;
  for (int i = 0; i < static_cast<int>(DroidOptionsRow::kCount); ++i) {
    const auto row = static_cast<DroidOptionsRow>(i);
    const bool encryptionRow = row == DroidOptionsRow::kEncryption ||
                               row == DroidOptionsRow::kLinkKey;
    if (encryptionRow && droid.linkType == DroidLinkType::kBluetooth) continue;
    rows[count++] = row;
  }
  return count;
}

// Only used on the options screen, which always has a droid selected.
int MenuController::droidOptionsRowCount() const {
  DroidOptionsRow rows[static_cast<int>(DroidOptionsRow::kCount)];
  return droidOptionsRows(droidStore_.at(droidListIndex_), rows);
}

// Clamped, so a droid whose link changed to one with fewer rows still
// shows a real one.
DroidOptionsRow MenuController::selectedDroidOptionsRow() const {
  if (droidListIndex_ >= static_cast<int>(droidStore_.count())) {
    return DroidOptionsRow::kRename;
  }
  DroidOptionsRow rows[static_cast<int>(DroidOptionsRow::kCount)];
  const int count = droidOptionsRows(droidStore_.at(droidListIndex_), rows);
  const int index =
      droidOptionsRowIndex_ < count ? droidOptionsRowIndex_ : count - 1;
  return rows[index];
}

bool MenuController::linkPresent(DroidLinkType type) const {
  if (links_ == nullptr) return true;
  const DroidLink *link = links_->get(type);
  return link == nullptr || link->present();
}

bool MenuController::hasCurrentDroid() const {
  return std::strcmp(currentDroidName_, kNoDroidName) != 0;
}

int MenuController::wrapIndex(int index, int count) {
  if (count <= 0) return 0;
  return (index % count + count) % count;
}

void MenuController::open() {
  if (screen_ != MenuScreen::kInactive) return;
  screen_ = MenuScreen::kMainMenu;
  mainMenuIndex_ = 0;
}

void MenuController::toggle() {
  if (screen_ == MenuScreen::kInactive) {
    open();
    return;
  }
  // Every screen backs out toward kInactive; the bound only guards against
  // a future screen whose Back doesn't.
  for (int i = 0; i < 16 && screen_ != MenuScreen::kInactive; ++i) {
    onBack();
  }
  screen_ = MenuScreen::kInactive;
}

void MenuController::onUp() {
  switch (screen_) {
    case MenuScreen::kDiagnostics:
      diagnosticsClearPending_ = false;
      diagnosticsPageIndex_ =
          wrapIndex(diagnosticsPageIndex_ - 1,
                    static_cast<int>(DiagnosticsPage::kCount));
      break;
    case MenuScreen::kMainMenu:
      mainMenuIndex_ = wrapIndex(mainMenuIndex_ - 1,
                                static_cast<int>(MainMenuItem::kCount));
      break;
    case MenuScreen::kDisplayMenu:
      displayMenuIndex_ = wrapIndex(displayMenuIndex_ - 1,
                                    static_cast<int>(DisplayMenuItem::kCount));
      break;
    case MenuScreen::kCalibrationMenu:
      calibrationMenuIndex_ =
          wrapIndex(calibrationMenuIndex_ - 1,
                    static_cast<int>(CalibrationMenuItem::kCount));
      break;
    case MenuScreen::kTestsMenu:
      testsMenuIndex_ = wrapIndex(testsMenuIndex_ - 1,
                                  static_cast<int>(TestsMenuItem::kCount));
      break;
    case MenuScreen::kPowerMenu:
      powerMenuIndex_ = wrapIndex(powerMenuIndex_ - 1,
                                  static_cast<int>(PowerMenuItem::kCount));
      break;
    case MenuScreen::kFactoryResetConfirm:
      factoryResetChoiceIndex_ =
          wrapIndex(factoryResetChoiceIndex_ - 1,
                    static_cast<int>(FactoryResetChoice::kCount));
      break;
    case MenuScreen::kForgetCellConfirm:
      forgetCellChoiceIndex_ =
          wrapIndex(forgetCellChoiceIndex_ - 1,
                    static_cast<int>(ForgetCellChoice::kCount));
      break;
    case MenuScreen::kSwitchDroidList:
      if (droidStore_.count() > 0) {
        droidListIndex_ = wrapIndex(droidListIndex_ - 1,
                                    static_cast<int>(droidStore_.count()));
      }
      break;
    case MenuScreen::kManageDroidsList:
      droidListIndex_ = wrapIndex(
          droidListIndex_ - 1, static_cast<int>(droidStore_.count()) + 1);
      break;
    case MenuScreen::kManageDroidsEnterName:
      nameEntry_.scrollPrev();
      break;
    case MenuScreen::kManageDroidsEnterPanId:
      panIdEntry_.scrollPrev();
      break;
    case MenuScreen::kManageDroidsEnterLinkKey:
      linkKeyEntry_.scrollPrev();
      break;
    case MenuScreen::kManageDroidsEnterEncryption:
      encryptionChoiceOn_ = !encryptionChoiceOn_;
      break;
    case MenuScreen::kManageDroidsChooseLink:
      linkChoiceIndex_ = wrapIndex(linkChoiceIndex_ - 1,
                                   static_cast<int>(DroidLinkType::kCount));
      break;
    case MenuScreen::kManageDroidsScan:
      if (scanner() != nullptr && scanner()->results().count() > 0) {
        scanIndex_ = wrapIndex(
            scanIndex_ - 1, static_cast<int>(scanner()->results().count()));
      }
      break;
    case MenuScreen::kManageDroidsOptions:
      droidOptionsRowIndex_ =
          wrapIndex(droidOptionsRowIndex_ - 1, droidOptionsRowCount());
      break;
    case MenuScreen::kDisplayConfig:
      displayLayoutIndex_ = wrapIndex(displayLayoutIndex_ - 1,
                                      static_cast<int>(StatusLayout::kCount));
      break;
    case MenuScreen::kPowerConfig:
      powerConfigRowIndex_ = wrapIndex(
          powerConfigRowIndex_ - 1, static_cast<int>(PowerConfigRow::kCount));
      break;
    case MenuScreen::kBrightness:
      brightnessRowIndex_ = wrapIndex(
          brightnessRowIndex_ - 1, static_cast<int>(BrightnessRow::kCount));
      break;
    case MenuScreen::kStickDeadzone:
      stickDeadzonePercent_ = nextDeadzonePercent(stickDeadzonePercent_);
      stickDeadzoneChanged_ = true;
      break;
    default:
      break;
  }
}

void MenuController::onDown() {
  switch (screen_) {
    case MenuScreen::kDiagnostics:
      diagnosticsClearPending_ = false;
      diagnosticsPageIndex_ =
          wrapIndex(diagnosticsPageIndex_ + 1,
                    static_cast<int>(DiagnosticsPage::kCount));
      break;
    case MenuScreen::kMainMenu:
      mainMenuIndex_ = wrapIndex(mainMenuIndex_ + 1,
                                static_cast<int>(MainMenuItem::kCount));
      break;
    case MenuScreen::kDisplayMenu:
      displayMenuIndex_ = wrapIndex(displayMenuIndex_ + 1,
                                    static_cast<int>(DisplayMenuItem::kCount));
      break;
    case MenuScreen::kCalibrationMenu:
      calibrationMenuIndex_ =
          wrapIndex(calibrationMenuIndex_ + 1,
                    static_cast<int>(CalibrationMenuItem::kCount));
      break;
    case MenuScreen::kTestsMenu:
      testsMenuIndex_ = wrapIndex(testsMenuIndex_ + 1,
                                  static_cast<int>(TestsMenuItem::kCount));
      break;
    case MenuScreen::kPowerMenu:
      powerMenuIndex_ = wrapIndex(powerMenuIndex_ + 1,
                                  static_cast<int>(PowerMenuItem::kCount));
      break;
    case MenuScreen::kFactoryResetConfirm:
      factoryResetChoiceIndex_ =
          wrapIndex(factoryResetChoiceIndex_ + 1,
                    static_cast<int>(FactoryResetChoice::kCount));
      break;
    case MenuScreen::kForgetCellConfirm:
      forgetCellChoiceIndex_ =
          wrapIndex(forgetCellChoiceIndex_ + 1,
                    static_cast<int>(ForgetCellChoice::kCount));
      break;
    case MenuScreen::kSwitchDroidList:
      if (droidStore_.count() > 0) {
        droidListIndex_ = wrapIndex(droidListIndex_ + 1,
                                    static_cast<int>(droidStore_.count()));
      }
      break;
    case MenuScreen::kManageDroidsList:
      droidListIndex_ = wrapIndex(
          droidListIndex_ + 1, static_cast<int>(droidStore_.count()) + 1);
      break;
    case MenuScreen::kManageDroidsEnterName:
      nameEntry_.scrollNext();
      break;
    case MenuScreen::kManageDroidsEnterPanId:
      panIdEntry_.scrollNext();
      break;
    case MenuScreen::kManageDroidsEnterLinkKey:
      linkKeyEntry_.scrollNext();
      break;
    case MenuScreen::kManageDroidsEnterEncryption:
      encryptionChoiceOn_ = !encryptionChoiceOn_;
      break;
    case MenuScreen::kManageDroidsChooseLink:
      linkChoiceIndex_ = wrapIndex(linkChoiceIndex_ + 1,
                                   static_cast<int>(DroidLinkType::kCount));
      break;
    case MenuScreen::kManageDroidsScan:
      if (scanner() != nullptr && scanner()->results().count() > 0) {
        scanIndex_ = wrapIndex(
            scanIndex_ + 1, static_cast<int>(scanner()->results().count()));
      }
      break;
    case MenuScreen::kManageDroidsOptions:
      droidOptionsRowIndex_ =
          wrapIndex(droidOptionsRowIndex_ + 1, droidOptionsRowCount());
      break;
    case MenuScreen::kDisplayConfig:
      displayLayoutIndex_ = wrapIndex(displayLayoutIndex_ + 1,
                                      static_cast<int>(StatusLayout::kCount));
      break;
    case MenuScreen::kPowerConfig:
      powerConfigRowIndex_ = wrapIndex(
          powerConfigRowIndex_ + 1, static_cast<int>(PowerConfigRow::kCount));
      break;
    case MenuScreen::kBrightness:
      brightnessRowIndex_ = wrapIndex(
          brightnessRowIndex_ + 1, static_cast<int>(BrightnessRow::kCount));
      break;
    case MenuScreen::kStickDeadzone:
      stickDeadzonePercent_ = prevDeadzonePercent(stickDeadzonePercent_);
      stickDeadzoneChanged_ = true;
      break;
    default:
      break;
  }
}

void MenuController::onLeft() {
  if (screen_ == MenuScreen::kBrightness) {
    stepSelectedBrightness(BrightnessLevel::decrease);
  } else if (TextEntryWidget *entry = activeTextEntry()) {
    entry->backspace();
  }
}

void MenuController::onRight() {
  if (screen_ == MenuScreen::kBrightness) {
    stepSelectedBrightness(BrightnessLevel::increase);
  }
}

void MenuController::onDone() {
  switch (screen_) {
    case MenuScreen::kManageDroidsEnterName:
      finishNameEntry();
      break;

    case MenuScreen::kManageDroidsEnterPanId:
      finishPanIdEntry();
      break;

    case MenuScreen::kManageDroidsEnterLinkKey:
      finishLinkKeyEntry();
      break;

    default:
      break;
  }
}

TextEntryWidget *MenuController::activeTextEntry() {
  switch (screen_) {
    case MenuScreen::kManageDroidsEnterName: return &nameEntry_;
    case MenuScreen::kManageDroidsEnterPanId: return &panIdEntry_;
    case MenuScreen::kManageDroidsEnterLinkKey: return &linkKeyEntry_;
    default: return nullptr;
  }
}

// Applies one BrightnessLevel step to the selected Brightness row's value.
// Hitting either end of the range isn't a change, so it doesn't trigger a
// save.
void MenuController::stepSelectedBrightness(int (*step)(int percent)) {
  if (powerConfig_ == nullptr) return;
  int *percent = nullptr;
  switch (selectedBrightnessRow()) {
    case BrightnessRow::kScreen:
      percent = &powerConfig_->screenBrightnessPercent;
      break;
    case BrightnessRow::kLed:
      percent = &powerConfig_->ledBrightnessPercent;
      break;
    case BrightnessRow::kCount:
      return;
  }
  const int next = step(*percent);
  if (next != *percent) {
    *percent = next;
    powerConfigChanged_ = true;
  }
}

void MenuController::onBack() {
  switch (screen_) {
    case MenuScreen::kMainMenu:
      screen_ = MenuScreen::kInactive;
      break;
    case MenuScreen::kDisplayMenu:
    case MenuScreen::kCalibrationMenu:
    case MenuScreen::kTestsMenu:
    case MenuScreen::kPowerMenu:
    case MenuScreen::kSwitchDroidList:
    case MenuScreen::kManageDroidsList:
      screen_ = MenuScreen::kMainMenu;
      break;
    case MenuScreen::kSwitchDroidResult:
      screen_ = switchResultReturn_;
      break;
    case MenuScreen::kManageDroidsOptions:
    case MenuScreen::kManageDroidsEnterEncryption:
      screen_ = MenuScreen::kManageDroidsList;
      break;
    case MenuScreen::kManageDroidsDeleteConfirm:
      screen_ = MenuScreen::kManageDroidsOptions;
      break;
    // Bumper always means "go back," same as every other screen — it
    // used to backspace one character at a time first and only actually
    // leave once the field was empty, which looked like it "didn't work"
    // to anyone who hadn't already cleared what they'd typed. Stick left
    // deletes a character instead.
    case MenuScreen::kManageDroidsEnterName:
    case MenuScreen::kManageDroidsChooseLink:
    case MenuScreen::kManageDroidsEnterPanId:
    case MenuScreen::kManageDroidsScan:
    case MenuScreen::kManageDroidsEnterLinkKey:
      cancelDroidStep();
      break;
    case MenuScreen::kCalibrateStick:
      stickFlow_ = StickCalibrationFlow();
      screen_ = parentMenuScreen(screen_);
      break;
    case MenuScreen::kCalibrateTrigger:
      triggerFlow_ = TriggerCalibrationFlow();
      screen_ = parentMenuScreen(screen_);
      break;
    // Back to the list each was opened from (see parentMenuScreen()).
    case MenuScreen::kStickDeadzone:
    case MenuScreen::kDisplayConfig:
    case MenuScreen::kBrightness:
    case MenuScreen::kPowerConfig:
    case MenuScreen::kBatteryStatus:
    case MenuScreen::kForgetCellConfirm:
    case MenuScreen::kDeviceInfo:
    case MenuScreen::kDiagnostics:
    case MenuScreen::kButtonTest:
    case MenuScreen::kStickTest:
    case MenuScreen::kTriggerTest:
    case MenuScreen::kMotionTest:
    case MenuScreen::kFactoryResetConfirm:
      screen_ = parentMenuScreen(screen_);
      break;
    case MenuScreen::kInactive:
      break;
  }
}

void MenuController::enterMainMenuItem(MainMenuItem item) {
  switch (item) {
    case MainMenuItem::kSwitchDroid:
      droidListIndex_ = 0;
      screen_ = MenuScreen::kSwitchDroidList;
      break;
    case MainMenuItem::kManageDroids:
      droidListIndex_ = 0;
      screen_ = MenuScreen::kManageDroidsList;
      break;
    case MainMenuItem::kDeviceInfo:
      screen_ = MenuScreen::kDeviceInfo;
      break;
    case MainMenuItem::kDiagnostics:
      diagnosticsPageIndex_ = 0;
      diagnosticsClearPending_ = false;
      screen_ = MenuScreen::kDiagnostics;
      break;
    case MainMenuItem::kPower:
      powerMenuIndex_ = 0;
      screen_ = MenuScreen::kPowerMenu;
      break;
    case MainMenuItem::kDisplay:
      displayMenuIndex_ = 0;
      screen_ = MenuScreen::kDisplayMenu;
      break;
    case MainMenuItem::kCalibration:
      calibrationMenuIndex_ = 0;
      screen_ = MenuScreen::kCalibrationMenu;
      break;
    case MainMenuItem::kTests:
      testsMenuIndex_ = 0;
      screen_ = MenuScreen::kTestsMenu;
      break;
    case MainMenuItem::kFactoryReset:
      factoryResetChoiceIndex_ = static_cast<int>(FactoryResetChoice::kCancel);
      screen_ = MenuScreen::kFactoryResetConfirm;
      break;
    case MainMenuItem::kCount:
      break;
  }
}

void MenuController::enterDisplayMenuItem(DisplayMenuItem item) {
  switch (item) {
    case DisplayMenuItem::kBrightness:
      brightnessRowIndex_ = 0;
      screen_ = MenuScreen::kBrightness;
      break;
    case DisplayMenuItem::kConfiguration:
      displayLayoutIndex_ =
          statusLayout_ != nullptr ? static_cast<int>(*statusLayout_) : 0;
      screen_ = MenuScreen::kDisplayConfig;
      break;
    case DisplayMenuItem::kCount:
      break;
  }
}

void MenuController::enterCalibrationMenuItem(CalibrationMenuItem item) {
  switch (item) {
    case CalibrationMenuItem::kStickCalibration:
      stickFlow_ = StickCalibrationFlow();
      screen_ = MenuScreen::kCalibrateStick;
      break;
    case CalibrationMenuItem::kStickDeadzone:
      screen_ = MenuScreen::kStickDeadzone;
      break;
    case CalibrationMenuItem::kTriggerCalibration:
      triggerFlow_ = TriggerCalibrationFlow();
      screen_ = MenuScreen::kCalibrateTrigger;
      break;
    case CalibrationMenuItem::kCount:
      break;
  }
}

void MenuController::enterTestsMenuItem(TestsMenuItem item) {
  switch (item) {
    case TestsMenuItem::kButtonTest:
      lastTestedButtonIndex_ = -1;
      screen_ = MenuScreen::kButtonTest;
      break;
    case TestsMenuItem::kStickTest:
      screen_ = MenuScreen::kStickTest;
      break;
    case TestsMenuItem::kTriggerTest:
      screen_ = MenuScreen::kTriggerTest;
      break;
    case TestsMenuItem::kMotionTest:
      motionTest_.reset();
      screen_ = MenuScreen::kMotionTest;
      break;
    case TestsMenuItem::kCount:
      break;
  }
}

void MenuController::enterPowerMenuItem(PowerMenuItem item) {
  switch (item) {
    case PowerMenuItem::kBattery:
      screen_ = MenuScreen::kBatteryStatus;
      break;
    case PowerMenuItem::kPowerManagement:
      powerConfigRowIndex_ = 0;
      screen_ = MenuScreen::kPowerConfig;
      break;
    case PowerMenuItem::kForgetCell:
      forgetCellChoiceIndex_ = static_cast<int>(ForgetCellChoice::kCancel);
      screen_ = MenuScreen::kForgetCellConfirm;
      break;
    case PowerMenuItem::kCount:
      break;
  }
}

void MenuController::confirmFactoryReset() {
  factoryResetConfirmed_ = true;
  droidStore_ = DroidStore();
  droidStoreChanged_ = true;
  // A factory reset should genuinely disconnect from whatever droid
  // this controller was last on: every radio forgets its droid (the XBee
  // leaves and clears its PAN ID and encryption, see
  // DroidSwitcher::forget()) and sits disconnected until a droid is
  // picked, rather than joining whatever it can find.
  if (links_ != nullptr) links_->forgetAll();
  setCurrentDroidName(kNoDroidName);
}

void MenuController::onEnter(int rawTrigger, int rawStickX, int rawStickY) {
  switch (screen_) {
    case MenuScreen::kMainMenu:
      enterMainMenuItem(selectedMainMenuItem());
      break;
    case MenuScreen::kDisplayMenu:
      enterDisplayMenuItem(selectedDisplayMenuItem());
      break;
    case MenuScreen::kCalibrationMenu:
      enterCalibrationMenuItem(selectedCalibrationMenuItem());
      break;
    case MenuScreen::kTestsMenu:
      enterTestsMenuItem(selectedTestsMenuItem());
      break;
    case MenuScreen::kPowerMenu:
      enterPowerMenuItem(selectedPowerMenuItem());
      break;

    case MenuScreen::kSwitchDroidList:
      if (droidStore_.count() > 0) {
        const DroidEntry &target = droidStore_.at(droidListIndex_);
        lastSwitchResult_ = links_ != nullptr
                                ? links_->switchTo(target)
                                : DroidSwitchResult::kNoTransport;
        if (lastSwitchResult_ == DroidSwitchResult::kSuccess) {
          setCurrentDroidName(target.name);
        }
        switchResultReturn_ = MenuScreen::kMainMenu;
        screen_ = MenuScreen::kSwitchDroidResult;
      }
      break;

    case MenuScreen::kSwitchDroidResult:
      screen_ = switchResultReturn_;
      break;

    case MenuScreen::kManageDroidsList:
      if (droidListIndex_ == static_cast<int>(droidStore_.count())) {
        startNameEntry(/*editing=*/false);
      } else if (droidStore_.count() > 0) {
        droidOptionsRowIndex_ = 0;
        screen_ = MenuScreen::kManageDroidsOptions;
      }
      break;

    // Enter adds the highlighted character; onDone() finishes the field.
    case MenuScreen::kManageDroidsEnterName:
      nameEntry_.commitChar();
      break;

    case MenuScreen::kManageDroidsEnterPanId:
      panIdEntry_.commitChar();
      break;

    case MenuScreen::kManageDroidsEnterEncryption:
      if (encryptionChoiceOn_) {
        startLinkKeyEntry(/*editing=*/false);
      } else {
        addPendingDroid(/*encrypted=*/false, nullptr);
      }
      break;

    case MenuScreen::kManageDroidsChooseLink:
      chooseLink();
      break;

    case MenuScreen::kManageDroidsScan:
      pickScanResult();
      break;

    case MenuScreen::kManageDroidsEnterLinkKey:
      linkKeyEntry_.commitChar();
      break;

    case MenuScreen::kManageDroidsOptions:
      onDroidOptionsEnter();
      break;

    case MenuScreen::kManageDroidsDeleteConfirm:
      droidStore_.remove(droidListIndex_);
      droidStoreChanged_ = true;
      droidListIndex_ = 0;
      screen_ = MenuScreen::kManageDroidsList;
      break;

    case MenuScreen::kCalibrateTrigger:
      triggerFlow_.confirmStep(rawTrigger);
      if (triggerFlow_.currentStep() ==
          TriggerCalibrationFlow::Step::kDone) {
        hasNewTriggerCalibration_ = true;
        pendingTriggerMin_ = triggerFlow_.min();
        pendingTriggerMax_ = triggerFlow_.max();
        screen_ = parentMenuScreen(screen_);
      }
      break;

    case MenuScreen::kCalibrateStick:
      if (stickFlow_.currentStep() ==
          StickCalibrationFlow::Step::kAwaitingCenter) {
        stickFlow_.confirmCenter(rawStickX, rawStickY);
      } else if (stickFlow_.currentStep() ==
                 StickCalibrationFlow::Step::kRolling) {
        stickFlow_.confirmDone();
        if (stickFlow_.currentStep() == StickCalibrationFlow::Step::kDone) {
          hasNewStickCalibration_ = true;
          pendingStickCenterX_ = stickFlow_.centerX();
          pendingStickCenterY_ = stickFlow_.centerY();
          pendingStickMinX_ = stickFlow_.minX();
          pendingStickMaxX_ = stickFlow_.maxX();
          pendingStickMinY_ = stickFlow_.minY();
          pendingStickMaxY_ = stickFlow_.maxY();
          screen_ = parentMenuScreen(screen_);
        }
      }
      break;

    case MenuScreen::kDisplayConfig:
      if (statusLayout_ != nullptr &&
          *statusLayout_ != selectedDisplayLayout()) {
        *statusLayout_ = selectedDisplayLayout();
        statusLayoutChanged_ = true;
      }
      break;

    case MenuScreen::kPowerConfig:
      if (powerConfig_ != nullptr) {
        switch (selectedPowerConfigRow()) {
          case PowerConfigRow::kOffTimeout:
            powerConfig_->offTimeoutSec =
                nextCascadeTimeoutSec(powerConfig_->offTimeoutSec);
            break;
          case PowerConfigRow::kXbeeSleepTimeout:
            powerConfig_->xbeeSleepTimeoutSec =
                nextCascadeTimeoutSec(powerConfig_->xbeeSleepTimeoutSec);
            break;
          case PowerConfigRow::kAutoPoweroffTimeout:
            powerConfig_->autoPoweroffTimeoutSec =
                nextPoweroffTimeoutSec(powerConfig_->autoPoweroffTimeoutSec);
            break;
          case PowerConfigRow::kCount:
            break;
        }
        powerConfigChanged_ = true;
      }
      break;

    case MenuScreen::kBrightness:
      stepSelectedBrightness(BrightnessLevel::cycle);
      break;

    case MenuScreen::kDeviceInfo:
    case MenuScreen::kBatteryStatus:
      screen_ = parentMenuScreen(screen_);
      break;

    // Clear takes two presses, so a stray Enter can't wipe the record.
    case MenuScreen::kDiagnostics:
      if (selectedDiagnosticsPage() != DiagnosticsPage::kTotals) {
        screen_ = parentMenuScreen(screen_);
      } else if (diagnosticsClearPending_) {
        diagnosticsClearPending_ = false;
        diagnosticsClearConfirmed_ = true;
      } else {
        diagnosticsClearPending_ = true;
      }
      break;

    // Like Factory Reset: Enter acts on the selected choice, and Cancel
    // does the same as Back.
    case MenuScreen::kForgetCellConfirm:
      if (selectedForgetCellChoice() == ForgetCellChoice::kForget) {
        forgetCellConfirmed_ = true;
      }
      screen_ = parentMenuScreen(screen_);
      break;

    // Not reached in normal operation — SnipsController.ino routes button
    // presses to onButtonTestPress() instead of onEnter() while this
    // screen is active (see its declaration in menu.h). Kept as an
    // explicit no-op case for switch exhaustiveness.
    case MenuScreen::kButtonTest:
      break;

    case MenuScreen::kStickTest:
    case MenuScreen::kTriggerTest:
      break;

    // Zeroes yaw and the max g, so a fresh turn or shake can be measured.
    case MenuScreen::kMotionTest:
      motionTest_.reset();
      break;

    // No confirm step -- Up/Down apply and save the change immediately
    // (see onUp()/onDown()).
    case MenuScreen::kStickDeadzone:
      break;

    // Enter acts on the selected choice; Cancel does the same as Back.
    case MenuScreen::kFactoryResetConfirm:
      if (selectedFactoryResetChoice() == FactoryResetChoice::kReset) {
        confirmFactoryReset();
      }
      screen_ = parentMenuScreen(screen_);
      break;

    case MenuScreen::kInactive:
      break;
  }
}

// Editing starts from the saved name, so a small fix doesn't mean typing
// it all again.
void MenuController::startNameEntry(bool editing) {
  editingDroid_ = editing;
  nameEntry_.reset(TextEntryWidget::CharSet::kAlphanumeric,
                   DroidEntry::kMaxNameLength);
  if (editing) nameEntry_.setText(droidStore_.at(droidListIndex_).name);
  screen_ = MenuScreen::kManageDroidsEnterName;
}

// An empty name can't be picked out of a list, so entry stays open. A
// rename doesn't touch the radio, but the status screen shows the new
// name at once if it's the droid in use.
void MenuController::finishNameEntry() {
  if (nameEntry_.length() == 0) return;
  nameEntry_.finish();
  if (!editingDroid_) {
    pendingDroid_ = DroidEntry();
    std::strncpy(pendingDroid_.name, nameEntry_.text(),
                 DroidEntry::kMaxNameLength);
    startLinkChoice(/*editing=*/false);
    return;
  }
  const bool renamingCurrent =
      hasCurrentDroid() &&
      std::strcmp(droidStore_.at(droidListIndex_).name, currentDroidName_) ==
          0;
  droidStore_.rename(droidListIndex_, nameEntry_.text());
  if (renamingCurrent) setCurrentDroidName(nameEntry_.text());
  droidStoreChanged_ = true;
  screen_ = MenuScreen::kManageDroidsOptions;
}

// Starts on the droid's current link when editing, on the XBee when
// adding.
void MenuController::startLinkChoice(bool editing) {
  editingDroid_ = editing;
  linkChoiceIndex_ =
      editing ? static_cast<int>(droidStore_.at(droidListIndex_).linkType) : 0;
  screen_ = MenuScreen::kManageDroidsChooseLink;
}

// Each link type asks for its own address next. Nothing is saved until
// that's done, so Back there still leaves the droid as it was.
void MenuController::chooseLink() {
  pendingDroid_.linkType = selectedLinkType();
  switch (pendingDroid_.linkType) {
    case DroidLinkType::kXbee:
      startPanIdEntry(editingDroid_);
      break;
    case DroidLinkType::kEspNow:
    case DroidLinkType::kBluetooth:
      startScan(pendingDroid_.linkType, editingDroid_);
      break;
    case DroidLinkType::kCount:
      break;
  }
}

void MenuController::startPanIdEntry(bool editing) {
  editingDroid_ = editing;
  panIdEntry_.reset(TextEntryWidget::CharSet::kHex,
                    DroidEntry::kMaxPanIdLength);
  if (editing) panIdEntry_.setText(droidStore_.at(droidListIndex_).panId);
  screen_ = MenuScreen::kManageDroidsEnterPanId;
}

void MenuController::startScan(DroidLinkType type, bool editing) {
  editingDroid_ = editing;
  pendingDroid_.linkType = type;
  scanIndex_ = 0;
  if (DroidScanner *scanner = activeScanner()) scanner->startScan();
  screen_ = MenuScreen::kManageDroidsScan;
}

// Enter on Find Droid: the highlighted droid, or with nothing found once
// the scan is over, a fresh scan. Picking stops the scan; adding moves on
// to encryption (ESP-NOW) or saves (Bluetooth), editing saves the new
// address (and link type) at once.
void MenuController::pickScanResult() {
  DroidScanner *scanner = activeScanner();
  if (scanner == nullptr) return;
  const ScanResults &results = scanner->results();
  if (results.count() == 0) {
    if (!scanner->scanning()) startScan(pendingDroid_.linkType, editingDroid_);
    return;
  }
  const ScanResult &picked = results.at(static_cast<size_t>(scanIndex_));
  scanner->stopScan();
  const bool bluetooth = pendingDroid_.linkType == DroidLinkType::kBluetooth;
  if (editingDroid_) {
    if (bluetooth) {
      droidStore_.setBluetooth(droidListIndex_, picked.address,
                               picked.addressType);
    } else {
      droidStore_.setEspNow(droidListIndex_, picked.address, picked.channel);
    }
    finishDroidEdit();
    return;
  }
  if (bluetooth) {
    // No encryption step: Bluetooth droids don't have it yet.
    std::strncpy(pendingDroid_.bleAddress, picked.address,
                 DroidEntry::kMaxAddressLength);
    pendingDroid_.bleAddressType = picked.addressType;
    addPendingDroid(/*encrypted=*/false, nullptr);
    return;
  }
  std::strncpy(pendingDroid_.address, picked.address,
               DroidEntry::kMaxAddressLength);
  pendingDroid_.channel = picked.channel;
  encryptionChoiceOn_ = false;
  screen_ = MenuScreen::kManageDroidsEnterEncryption;
}

void MenuController::addPendingDroid(bool encrypted, const char *linkKey) {
  pendingDroid_.encrypted = encrypted;
  std::strncpy(pendingDroid_.linkKey, linkKey != nullptr ? linkKey : "",
               DroidEntry::kMaxLinkKeyLength);
  droidStore_.add(pendingDroid_);
  droidStoreChanged_ = true;
  droidListIndex_ = 0;
  screen_ = MenuScreen::kManageDroidsList;
}

// An empty PAN ID would pad out to all zeros — the "unconfigured" value
// Factory Reset uses — so entry stays open instead.
void MenuController::finishPanIdEntry() {
  if (panIdEntry_.length() == 0) return;
  panIdEntry_.finish();
  if (editingDroid_) {
    droidStore_.setXbee(droidListIndex_, panIdEntry_.text());
    finishDroidEdit();
    return;
  }
  std::strncpy(pendingDroid_.panId, panIdEntry_.text(),
               DroidEntry::kMaxPanIdLength);
  encryptionChoiceOn_ = false;
  screen_ = MenuScreen::kManageDroidsEnterEncryption;
}

void MenuController::cancelDroidStep() {
  if (screen_ == MenuScreen::kManageDroidsScan) {
    if (DroidScanner *scanner = activeScanner()) scanner->stopScan();
  }
  screen_ = editingDroid_ ? MenuScreen::kManageDroidsOptions
                          : MenuScreen::kManageDroidsList;
}

// The key is typed as text, the same characters as a droid name, and
// stored as hex (see link_key.h).
void MenuController::startLinkKeyEntry(bool editing) {
  editingDroid_ = editing;
  linkKeyEntry_.reset(TextEntryWidget::CharSet::kAlphanumeric,
                      LinkKey::kMaxTextLength);
  screen_ = MenuScreen::kManageDroidsEnterLinkKey;
}

// A key that's empty (or only spaces) isn't usable (see link_key.h), so
// entry starts over.
void MenuController::finishLinkKeyEntry() {
  char hex[LinkKey::kHexLength + 1];
  char normalized[LinkKey::kHexLength + 1];
  if (!LinkKey::hexFromText(linkKeyEntry_.text(), hex) ||
      !LinkKey::normalize(hex, normalized)) {
    linkKeyEntry_.reset(TextEntryWidget::CharSet::kAlphanumeric,
                        LinkKey::kMaxTextLength);
    return;
  }
  linkKeyEntry_.finish();
  if (editingDroid_) {
    droidStore_.setLinkKey(droidListIndex_, hex);
    droidStore_.setEncrypted(droidListIndex_, true);
    finishDroidEdit();
  } else {
    addPendingDroid(/*encrypted=*/true, hex);
  }
}

void MenuController::onDroidOptionsEnter() {
  const DroidEntry &droid = droidStore_.at(droidListIndex_);
  switch (selectedDroidOptionsRow()) {
    case DroidOptionsRow::kRename:
      startNameEntry(/*editing=*/true);
      break;
    case DroidOptionsRow::kConnection:
      startLinkChoice(/*editing=*/true);
      break;
    case DroidOptionsRow::kAddress:
      if (droid.linkType == DroidLinkType::kXbee) {
        startPanIdEntry(/*editing=*/true);
      } else {
        startScan(droid.linkType, /*editing=*/true);
      }
      break;
    case DroidOptionsRow::kEncryption:
      if (droid.encrypted) {
        droidStore_.setEncrypted(droidListIndex_, false);
        finishDroidEdit();
      } else if (droid.linkKey[0] != '\0') {
        droidStore_.setEncrypted(droidListIndex_, true);
        finishDroidEdit();
      } else {
        startLinkKeyEntry(/*editing=*/true);
      }
      break;
    case DroidOptionsRow::kLinkKey:
      startLinkKeyEntry(/*editing=*/true);
      break;
    case DroidOptionsRow::kDelete:
      screen_ = MenuScreen::kManageDroidsDeleteConfirm;
      break;
    case DroidOptionsRow::kCount:
      break;
  }
}

// Saves an edited droid. If it's the droid currently in use, the radio
// gets the new settings now (the result shows on the Switch Droid result
// screen, which returns here); any other droid picks them up the next
// time it's switched to.
void MenuController::finishDroidEdit() {
  droidStoreChanged_ = true;
  const DroidEntry &droid = droidStore_.at(droidListIndex_);
  if (hasCurrentDroid() && std::strcmp(droid.name, currentDroidName_) == 0) {
    lastSwitchResult_ = links_ != nullptr ? links_->switchTo(droid)
                                          : DroidSwitchResult::kNoTransport;
    switchResultReturn_ = MenuScreen::kManageDroidsOptions;
    screen_ = MenuScreen::kSwitchDroidResult;
  } else {
    screen_ = MenuScreen::kManageDroidsOptions;
  }
}

void MenuController::onButtonTestPress(size_t buttonIndex) {
  if (screen_ != MenuScreen::kButtonTest) return;
  if (buttonIndex >= Buttons::kCount) return;
  lastTestedButtonIndex_ = static_cast<int>(buttonIndex);
}

void MenuController::updateTriggerReading(int raw, int percent) {
  triggerReading_.raw = raw;
  triggerReading_.percent = percent;
}

void MenuController::onImuSample(const ImuSample &sample,
                                 unsigned long nowMs) {
  if (screen_ != MenuScreen::kMotionTest) return;
  motionTest_.update(sample, nowMs);
}

bool MenuController::tick(int rawStickX, int rawStickY, int stickXPercent,
                          int stickYPercent) {
  stickReading_.rawX = rawStickX;
  stickReading_.rawY = rawStickY;
  stickReading_.xPercent = stickXPercent;
  stickReading_.yPercent = stickYPercent;
  // The stick is what's being tested here, so it doesn't navigate.
  if (screen_ == MenuScreen::kStickTest) return false;

  if (screen_ == MenuScreen::kCalibrateStick) {
    if (stickFlow_.currentStep() != StickCalibrationFlow::Step::kRolling) {
      return false;
    }
    // Rolling progress is on screen, so a newly-reached side needs a
    // redraw — without this the screen stayed on its entry text forever.
    const int sidesBefore = stickFlow_.sidesWithEnoughRange();
    stickFlow_.sample(rawStickX, rawStickY);
    return stickFlow_.sidesWithEnoughRange() != sidesBefore;
  }

  if (stickNavArmed_) {
    // Only the axis pushed further counts, so a diagonal push fires one
    // event, not both.
    const bool horizontal =
        std::abs(stickXPercent) > std::abs(stickYPercent);
    const int push = horizontal ? stickXPercent : stickYPercent;
    if (push >= kStickNavFireThreshold) {
      // Positive X is physically left (see SnipsController.ino's uplink).
      if (horizontal) {
        onLeft();
      } else {
        onUp();
      }
      stickNavArmed_ = false;
      return true;
    } else if (push <= -kStickNavFireThreshold) {
      if (horizontal) {
        onRight();
      } else {
        onDown();
      }
      stickNavArmed_ = false;
      return true;
    }
  } else if (std::abs(stickXPercent) < kStickNavRearmThreshold &&
             std::abs(stickYPercent) < kStickNavRearmThreshold) {
    stickNavArmed_ = true;
  }
  return false;
}

bool MenuController::consumeNewTriggerCalibration(int *outMin, int *outMax) {
  if (!hasNewTriggerCalibration_) return false;
  *outMin = pendingTriggerMin_;
  *outMax = pendingTriggerMax_;
  hasNewTriggerCalibration_ = false;
  return true;
}

bool MenuController::consumeNewStickCalibration(int *outCenterX,
                                                 int *outCenterY,
                                                 int *outMinX, int *outMaxX,
                                                 int *outMinY, int *outMaxY) {
  if (!hasNewStickCalibration_) return false;
  *outCenterX = pendingStickCenterX_;
  *outCenterY = pendingStickCenterY_;
  *outMinX = pendingStickMinX_;
  *outMaxX = pendingStickMaxX_;
  *outMinY = pendingStickMinY_;
  *outMaxY = pendingStickMaxY_;
  hasNewStickCalibration_ = false;
  return true;
}

bool MenuController::consumeFactoryResetConfirmed() {
  if (!factoryResetConfirmed_) return false;
  factoryResetConfirmed_ = false;
  return true;
}

bool MenuController::consumeForgetCellConfirmed() {
  if (!forgetCellConfirmed_) return false;
  forgetCellConfirmed_ = false;
  return true;
}

bool MenuController::consumeDiagnosticsClearConfirmed() {
  if (!diagnosticsClearConfirmed_) return false;
  diagnosticsClearConfirmed_ = false;
  return true;
}

bool MenuController::consumeDroidStoreChanged() {
  if (!droidStoreChanged_) return false;
  droidStoreChanged_ = false;
  return true;
}

bool MenuController::consumeStatusLayoutChanged() {
  if (!statusLayoutChanged_) return false;
  statusLayoutChanged_ = false;
  return true;
}

bool MenuController::consumePowerConfigChanged() {
  if (!powerConfigChanged_) return false;
  powerConfigChanged_ = false;
  return true;
}

bool MenuController::consumeStickDeadzoneChanged() {
  if (!stickDeadzoneChanged_) return false;
  stickDeadzoneChanged_ = false;
  return true;
}

namespace {

void renderTextEntryLine(const TextEntryWidget &widget, ScreenBuffer *screen,
                         int lineIndex) {
  char line[ScreenBuffer::kMaxLineLength + 1];
  std::snprintf(line, sizeof(line), "%s[%c]", widget.text(),
                widget.currentChar());
  screen->setLine(lineIndex, line);
}

// The button hints every text entry screen shows, on four lines from
// firstLine.
void renderTextEntryHints(ScreenBuffer *screen, int firstLine) {
  screen->setLine(firstLine, "Up/Down: letter");
  screen->setLine(firstLine + 1, "Click: add letter");
  screen->setLine(firstLine + 2, "Stick left: delete");
  screen->setLine(firstLine + 3, "Macro1: done");
}

// Formats a power timeout as "Never" for PowerConfigOptions::kNever,
// "Ns" below one minute, "Nm" at exact minutes (the only case that
// matters for the auto-poweroff row, whose options are all whole
// minutes).
void formatTimeout(int totalSeconds, char *out, size_t outCapacity) {
  if (totalSeconds <= PowerConfigOptions::kNever) {
    std::snprintf(out, outCapacity, "Never");
  } else if (totalSeconds % 60 == 0) {
    std::snprintf(out, outCapacity, "%dm", totalSeconds / 60);
  } else {
    std::snprintf(out, outCapacity, "%ds", totalSeconds);
  }
}

// Up to 32 hex digits don't fit on one line, so the key is shown in two
// halves with the character being picked on its own line.
void renderLinkKeyEntry(const MenuController &menu, ScreenBuffer *screen) {
  const TextEntryWidget &entry = menu.linkKeyEntry();
  screen->setLine(0, menu.editingDroid() ? "Set Link Key"
                                         : "Add Droid: Link Key");
  screen->setLine(1, entry.text());
  char line[ScreenBuffer::kMaxLineLength + 1];
  std::snprintf(line, sizeof(line), "Next: [%c]", entry.currentChar());
  screen->setLine(2, line);
  std::snprintf(line, sizeof(line), "%u/%u (longer=safer)",
                static_cast<unsigned>(entry.length()),
                static_cast<unsigned>(LinkKey::kMaxTextLength));
  screen->setLine(3, line);
  // No room for "Back: cancel" here; Bumper is Back on every screen.
  renderTextEntryHints(screen, 4);
}

const char *switchResultText(DroidSwitchResult result) {
  switch (result) {
    case DroidSwitchResult::kSuccess: return "Success!";
    case DroidSwitchResult::kInvalidPanId: return "Invalid PAN ID";
    case DroidSwitchResult::kInvalidLinkKey: return "Invalid link key";
    case DroidSwitchResult::kSetEncryptionFailed: return "Set key failed";
    case DroidSwitchResult::kSetPanFailed: return "Set PAN failed";
    case DroidSwitchResult::kRejoinFailed: return "Rejoin failed";
    case DroidSwitchResult::kNoTransport: return "Radio not fitted";
    case DroidSwitchResult::kInvalidAddress: return "Invalid address";
    case DroidSwitchResult::kRadioFailed: return "Radio failed";
    default: return "Unknown";
  }
}

const char *droidOptionsRowLabel(const DroidEntry &droid, DroidOptionsRow row,
                                 char *buf, size_t capacity) {
  switch (row) {
    case DroidOptionsRow::kRename: return "Rename";
    case DroidOptionsRow::kConnection:
      std::snprintf(buf, capacity, "Connect: %s",
                    droidLinkTypeName(droid.linkType));
      return buf;
    case DroidOptionsRow::kAddress:
      return droid.linkType == DroidLinkType::kXbee ? "PAN ID" : "Find droid";
    case DroidOptionsRow::kEncryption:
      std::snprintf(buf, capacity, "Encryption: %s",
                    droid.encrypted ? "On" : "Off");
      return buf;
    case DroidOptionsRow::kLinkKey: return "Set link key";
    case DroidOptionsRow::kDelete: return "Delete";
    case DroidOptionsRow::kCount: break;
  }
  return "";
}

// The selected row's detail, on lines 5-7 of the options screen.
void renderDroidOptionDetail(const DroidEntry &droid, DroidOptionsRow row,
                             ScreenBuffer *screen) {
  char line[ScreenBuffer::kMaxLineLength + 1];
  switch (row) {
    case DroidOptionsRow::kConnection:
    case DroidOptionsRow::kAddress:
      if (droid.linkType == DroidLinkType::kBluetooth) {
        std::snprintf(line, sizeof(line), "Addr: %s", droid.bleAddress);
        screen->setLine(5, line);
        screen->setLine(6, droid.bleAddressType == 0 ? "Type: public"
                                                     : "Type: random");
      } else if (droid.linkType == DroidLinkType::kEspNow) {
        std::snprintf(line, sizeof(line), "MAC: %s", droid.address);
        screen->setLine(5, line);
        std::snprintf(line, sizeof(line), "Channel: %u",
                      static_cast<unsigned>(droid.channel));
        screen->setLine(6, line);
      } else {
        // Up to 16 digits: "PAN: " plus 16 fills a line.
        std::snprintf(line, sizeof(line), "PAN: %s", droid.panId);
        screen->setLine(5, line);
      }
      break;
    case DroidOptionsRow::kEncryption:
      screen->setLine(5, "Needs the same link");
      screen->setLine(6, "key on the droid");
      break;
    case DroidOptionsRow::kLinkKey: {
      // The key as it was typed, and its hex for setting the same key on
      // the droid's radio in XCTU: "Hex: " plus 16 digits fills a line, so
      // a full 32-digit key takes two. A key saved as raw hex before text
      // entry, which doesn't read as text, shows as hex only.
      if (droid.linkKey[0] == '\0') {
        screen->setLine(5, "Key: not set");
        break;
      }
      char text[LinkKey::kMaxTextLength + 1];
      if (LinkKey::textFromHex(droid.linkKey, text)) {
        std::snprintf(line, sizeof(line), "Key: %s", text);
      } else {
        std::snprintf(line, sizeof(line), "Key: (hex only)");
      }
      screen->setLine(5, line);
      std::snprintf(line, sizeof(line), "Hex: %.16s", droid.linkKey);
      screen->setLine(6, line);
      if (std::strlen(droid.linkKey) > 16) {
        std::snprintf(line, sizeof(line), "     %s", droid.linkKey + 16);
        screen->setLine(7, line);
      }
      break;
    }
    case DroidOptionsRow::kRename:
    case DroidOptionsRow::kDelete:
    case DroidOptionsRow::kCount:
      break;
  }
}

// One line per link type, the highlighted one marked, and a note when its
// radio isn't fitted (it can still be saved, for a carrier fitted later).
void renderLinkChoice(const MenuController &menu, ScreenBuffer *screen) {
  screen->setLine(0, menu.editingDroid() ? "Connection"
                                         : "Add Droid: Connect");
  char line[ScreenBuffer::kMaxLineLength + 1];
  for (int i = 0; i < static_cast<int>(DroidLinkType::kCount); ++i) {
    const auto type = static_cast<DroidLinkType>(i);
    std::snprintf(line, sizeof(line), "%s%s",
                  type == menu.selectedLinkType() ? "> " : "  ",
                  droidLinkTypeName(type));
    screen->setLine(1 + i, line);
  }
  if (!menu.linkPresent(menu.selectedLinkType())) {
    screen->setLine(5, "Not fitted on this");
    screen->setLine(6, "controller");
  }
  screen->setLine(7, "Click: choose");
}

// Find Droid: what the scan has found so far, five at a time, ESP-NOW
// ones with their WiFi channel. A droid that answered without a name
// shows its address.
void renderScan(const MenuController &menu, ScreenBuffer *screen) {
  screen->setLine(0, "Find Droid");
  const DroidScanner *scanner = menu.scanner();
  const size_t count = scanner != nullptr ? scanner->results().count() : 0;
  const bool scanning = scanner != nullptr && scanner->scanning();
  char line[ScreenBuffer::kMaxLineLength + 1];
  if (scanning) {
    screen->setLine(1, "Scanning...");
  } else if (count == 0) {
    screen->setLine(1, "No droids found");
    screen->setLine(3, "Droid on and in");
    screen->setLine(4, "range?");
    screen->setLine(7, "Click: scan again");
    return;
  } else {
    std::snprintf(line, sizeof(line), "Found %u", static_cast<unsigned>(count));
    screen->setLine(1, line);
  }
  constexpr int kVisibleRows = 5;
  const int selected = menu.selectedScanIndex();
  int windowStart = selected - (kVisibleRows - 1);
  if (windowStart < 0) windowStart = 0;
  for (int row = 0; row < kVisibleRows; ++row) {
    const size_t i = static_cast<size_t>(windowStart + row);
    if (i >= count) break;
    const ScanResult &result = scanner->results().at(i);
    const char *marker = static_cast<int>(i) == selected ? "> " : "  ";
    const char *label = result.name[0] != '\0' ? result.name : result.address;
    if (menu.scanLinkType() == DroidLinkType::kEspNow) {
      // "> " + 13 + " ch" + 2 digits fits a line.
      std::snprintf(line, sizeof(line), "%s%.13s ch%u", marker, label,
                    static_cast<unsigned>(result.channel));
    } else {
      std::snprintf(line, sizeof(line), "%s%s", marker, label);
    }
    screen->setLine(2 + row, line);
  }
  if (count > 0) screen->setLine(7, "Click: pick");
}

// The droid's name, then its rows in a window of four (lines 1-4) that
// scrolls with the selection, then the selected row's detail.
void renderDroidOptions(const MenuController &menu, ScreenBuffer *screen) {
  const DroidEntry &droid = menu.droidStore().at(menu.selectedDroidListIndex());
  screen->setLine(0, droid.name);
  constexpr int kVisibleRows = 4;
  DroidOptionsRow rows[static_cast<int>(DroidOptionsRow::kCount)];
  const int rowCount = droidOptionsRows(droid, rows);
  const DroidOptionsRow selectedRow = menu.selectedDroidOptionsRow();
  int selected = 0;
  while (rows[selected] != selectedRow) ++selected;
  int windowStart = selected - (kVisibleRows - 1);
  if (windowStart < 0) windowStart = 0;
  if (windowStart > rowCount - kVisibleRows) {
    windowStart = rowCount - kVisibleRows;
  }
  char label[ScreenBuffer::kMaxLineLength + 1];
  char line[ScreenBuffer::kMaxLineLength + 1];
  for (int row = 0; row < kVisibleRows; ++row) {
    const int i = windowStart + row;
    std::snprintf(line, sizeof(line), "%s%s", i == selected ? "> " : "  ",
                  droidOptionsRowLabel(droid, rows[i], label, sizeof(label)));
    screen->setLine(1 + row, line);
  }
  renderDroidOptionDetail(droid, selectedRow, screen);
}

// A titled list with a "> " cursor, for the main menu and its submenus.
// Scrolls to keep the selection visible once there are more items than fit
// below the title line.
void renderMenuList(ScreenBuffer *screen, const char *title, int totalItems,
                    int selected, const char *(*label)(int index)) {
  screen->setLine(0, title);
  char line[ScreenBuffer::kMaxLineLength + 1];
  constexpr int kVisibleRows = static_cast<int>(ScreenBuffer::kMaxLines) - 1;
  int windowStart = 0;
  if (totalItems > kVisibleRows) {
    windowStart = selected - (kVisibleRows - 1);
    if (windowStart < 0) windowStart = 0;
    const int maxStart = totalItems - kVisibleRows;
    if (windowStart > maxStart) windowStart = maxStart;
  }
  for (int row = 0; row < kVisibleRows && windowStart + row < totalItems;
       ++row) {
    const int i = windowStart + row;
    std::snprintf(line, sizeof(line), "%s%s", i == selected ? "> " : "  ",
                  label(i));
    screen->setLine(1 + row, line);
  }
}

}  // namespace

void renderMenuScreen(const MenuController &menu, ScreenBuffer *screen) {
  screen->clear();

  switch (menu.currentScreen()) {
    case MenuScreen::kInactive:
      break;  // caller decides what else to show when the menu is closed

    case MenuScreen::kMainMenu:
      renderMenuList(screen, "== Menu ==",
                     static_cast<int>(MainMenuItem::kCount),
                     static_cast<int>(menu.selectedMainMenuItem()),
                     [](int i) {
                       return mainMenuItemLabel(static_cast<MainMenuItem>(i));
                     });
      break;

    case MenuScreen::kDisplayMenu:
      renderMenuList(screen, "== Display ==",
                     static_cast<int>(DisplayMenuItem::kCount),
                     static_cast<int>(menu.selectedDisplayMenuItem()),
                     [](int i) {
                       return displayMenuItemLabel(
                           static_cast<DisplayMenuItem>(i));
                     });
      break;

    case MenuScreen::kCalibrationMenu:
      renderMenuList(screen, "== Calibration ==",
                     static_cast<int>(CalibrationMenuItem::kCount),
                     static_cast<int>(menu.selectedCalibrationMenuItem()),
                     [](int i) {
                       return calibrationMenuItemLabel(
                           static_cast<CalibrationMenuItem>(i));
                     });
      break;

    case MenuScreen::kTestsMenu:
      renderMenuList(screen, "== Tests ==",
                     static_cast<int>(TestsMenuItem::kCount),
                     static_cast<int>(menu.selectedTestsMenuItem()),
                     [](int i) {
                       return testsMenuItemLabel(static_cast<TestsMenuItem>(i));
                     });
      break;

    case MenuScreen::kPowerMenu:
      renderMenuList(screen, "== Power ==",
                     static_cast<int>(PowerMenuItem::kCount),
                     static_cast<int>(menu.selectedPowerMenuItem()),
                     [](int i) {
                       return powerMenuItemLabel(static_cast<PowerMenuItem>(i));
                     });
      break;

    case MenuScreen::kBatteryStatus: {
      const BatteryStatus fallback;
      BatteryStatusScreen::render(
          menu.batteryStatus() != nullptr ? *menu.batteryStatus() : fallback,
          screen);
      break;
    }

    case MenuScreen::kForgetCellConfirm: {
      screen->setLine(0, "Forget Learned Cell");
      screen->setLine(1, "Clears what this");
      screen->setLine(2, "controller learned");
      screen->setLine(3, "about its cells. It");
      screen->setLine(4, "learns again as used.");
      const bool forget =
          menu.selectedForgetCellChoice() == ForgetCellChoice::kForget;
      screen->setLine(6, forget ? "> Forget" : "  Forget");
      screen->setLine(7, forget ? "  Cancel" : "> Cancel");
      break;
    }

    case MenuScreen::kSwitchDroidList: {
      screen->setLine(0, "Switch Droid");
      if (menu.droidStore().count() == 0) {
        screen->setLine(1, "No droids saved");
        break;
      }
      char line[ScreenBuffer::kMaxLineLength + 1];
      // Only as many entries as fit fit on screen below the header — see
      // DroidStore::kMaxDroids vs. ScreenBuffer::kMaxLines.
      const size_t visible =
          menu.droidStore().count() < ScreenBuffer::kMaxLines - 1
              ? menu.droidStore().count()
              : ScreenBuffer::kMaxLines - 1;
      for (size_t i = 0; i < visible; ++i) {
        std::snprintf(line, sizeof(line), "%s%s",
                      static_cast<int>(i) == menu.selectedDroidListIndex()
                          ? "> "
                          : "  ",
                      menu.droidStore().at(i).name);
        screen->setLine(1 + i, line);
      }
      break;
    }

    case MenuScreen::kSwitchDroidResult:
      screen->setLine(0, "Switch Droid");
      screen->setLine(1, switchResultText(menu.lastSwitchResult()));
      screen->setLine(2, "Press Enter");
      break;

    case MenuScreen::kManageDroidsList: {
      screen->setLine(0, "Manage Droids");
      char line[ScreenBuffer::kMaxLineLength + 1];
      const size_t count = menu.droidStore().count();
      const size_t visible =
          count + 1 < ScreenBuffer::kMaxLines - 1
              ? count + 1
              : ScreenBuffer::kMaxLines - 1;
      for (size_t i = 0; i < visible; ++i) {
        const char *label =
            i < count ? menu.droidStore().at(i).name : "+ Add New";
        std::snprintf(line, sizeof(line), "%s%s",
                      static_cast<int>(i) == menu.selectedDroidListIndex()
                          ? "> "
                          : "  ",
                      label);
        screen->setLine(1 + i, line);
      }
      break;
    }

    case MenuScreen::kManageDroidsEnterName:
      screen->setLine(0, menu.editingDroid() ? "Rename Droid"
                                             : "Add Droid: Name");
      renderTextEntryLine(menu.nameEntry(), screen, 1);
      renderTextEntryHints(screen, 2);
      screen->setLine(6, "Back: cancel");
      break;

    case MenuScreen::kManageDroidsChooseLink:
      renderLinkChoice(menu, screen);
      break;

    case MenuScreen::kManageDroidsScan:
      renderScan(menu, screen);
      break;

    case MenuScreen::kManageDroidsEnterPanId:
      screen->setLine(0, menu.editingDroid() ? "Edit PAN ID"
                                             : "Add Droid: PAN ID");
      renderTextEntryLine(menu.panIdEntry(), screen, 1);
      renderTextEntryHints(screen, 2);
      screen->setLine(6, "Back: cancel");
      break;

    case MenuScreen::kManageDroidsEnterEncryption:
      screen->setLine(0, "Add Droid: Encrypt");
      screen->setLine(1, menu.encryptionChoiceOn() ? "  Off" : "> Off");
      screen->setLine(2, menu.encryptionChoiceOn() ? "> On" : "  On");
      screen->setLine(4, "Needs the same link");
      screen->setLine(5, "key on the droid");
      screen->setLine(7, "Click: choose");
      break;

    case MenuScreen::kManageDroidsEnterLinkKey:
      renderLinkKeyEntry(menu, screen);
      break;

    case MenuScreen::kManageDroidsOptions:
      renderDroidOptions(menu, screen);
      break;

    case MenuScreen::kManageDroidsDeleteConfirm:
      screen->setLine(0, "Delete Droid?");
      screen->setLine(1, menu.droidStore().at(menu.selectedDroidListIndex()).name);
      screen->setLine(2, "Enter = confirm");
      screen->setLine(3, "Back = cancel");
      break;

    case MenuScreen::kCalibrateTrigger:
      screen->setLine(0, "Calibrate Trigger");
      switch (menu.triggerCalibrationStep()) {
        case TriggerCalibrationFlow::Step::kAwaitingRelease:
          screen->setLine(1, "Release trigger,");
          screen->setLine(2, "press Macro1");
          break;
        case TriggerCalibrationFlow::Step::kAwaitingFullPull:
          screen->setLine(1, "Pull fully,");
          screen->setLine(2, "press Macro1");
          break;
        case TriggerCalibrationFlow::Step::kDone:
          screen->setLine(1, "Done!");
          break;
      }
      break;

    case MenuScreen::kCalibrateStick:
      screen->setLine(0, "Calibrate Stick");
      switch (menu.stickCalibrationStep()) {
        case StickCalibrationFlow::Step::kAwaitingCenter:
          screen->setLine(1, "Center stick,");
          screen->setLine(2, "press Macro1");
          break;
        case StickCalibrationFlow::Step::kRolling: {
          screen->setLine(1, "Rotate stick all the");
          screen->setLine(2, "way around 3 times,");
          screen->setLine(3, "return to center,");
          if (menu.stickCalibrationHasEnoughRange()) {
            screen->setLine(4, "then press Macro1");
          } else {
            char line[ScreenBuffer::kMaxLineLength + 1];
            std::snprintf(line, sizeof(line), "%d of 4 sides done",
                          menu.stickCalibrationSidesDone());
            screen->setLine(4, line);
          }
          break;
        }
        case StickCalibrationFlow::Step::kDone:
          screen->setLine(1, "Done!");
          break;
      }
      break;

    case MenuScreen::kStickDeadzone: {
      screen->setLine(0, "Stick Deadzone");
      char line[ScreenBuffer::kMaxLineLength + 1];
      std::snprintf(line, sizeof(line), "%d%%", menu.stickDeadzonePercent());
      screen->setLine(1, line);
      screen->setLine(2, "Up/Down: change");
      break;
    }

    case MenuScreen::kDisplayConfig: {
      screen->setLine(0, "Display Config");
      char line[ScreenBuffer::kMaxLineLength + 1];
      const int count = static_cast<int>(StatusLayout::kCount);
      for (int i = 0; i < count; ++i) {
        const auto layout = static_cast<StatusLayout>(i);
        const bool inUse =
            menu.statusLayout() != nullptr && *menu.statusLayout() == layout;
        std::snprintf(line, sizeof(line), "%s%s%s",
                      layout == menu.selectedDisplayLayout() ? "> " : "  ",
                      statusLayoutLabel(layout), inUse ? " *" : "");
        screen->setLine(1 + i, line);
      }
      screen->setLine(1 + count + 1, "Enter: use layout");
      break;
    }

    case MenuScreen::kPowerConfig: {
      screen->setLine(0, "Power Management");
      const PowerConfig fallback;
      const PowerConfig &config =
          menu.powerConfig() != nullptr ? *menu.powerConfig() : fallback;
      char line[ScreenBuffer::kMaxLineLength + 1];
      char valueBuf[8];
      for (int i = 0; i < static_cast<int>(PowerConfigRow::kCount); ++i) {
        const char *rowPrefix = "";
        const char *rowValue = "";
        switch (static_cast<PowerConfigRow>(i)) {
          case PowerConfigRow::kOffTimeout:
            rowPrefix = "OLED Off: ";
            formatTimeout(config.offTimeoutSec, valueBuf, sizeof(valueBuf));
            rowValue = valueBuf;
            break;
          case PowerConfigRow::kXbeeSleepTimeout:
            rowPrefix = "XBee sleep: ";
            formatTimeout(config.xbeeSleepTimeoutSec, valueBuf,
                          sizeof(valueBuf));
            rowValue = valueBuf;
            break;
          case PowerConfigRow::kAutoPoweroffTimeout:
            rowPrefix = "Auto off: ";
            formatTimeout(config.autoPoweroffTimeoutSec, valueBuf,
                          sizeof(valueBuf));
            rowValue = valueBuf;
            break;
          case PowerConfigRow::kCount:
            break;
        }
        std::snprintf(line, sizeof(line), "%s%s%s",
                      i == static_cast<int>(menu.selectedPowerConfigRow())
                          ? "> "
                          : "  ",
                      rowPrefix, rowValue);
        screen->setLine(1 + i, line);
      }
      break;
    }

    case MenuScreen::kBrightness: {
      screen->setLine(0, "Brightness");
      const PowerConfig fallback;
      const PowerConfig &config =
          menu.powerConfig() != nullptr ? *menu.powerConfig() : fallback;
      char line[ScreenBuffer::kMaxLineLength + 1];
      for (int i = 0; i < static_cast<int>(BrightnessRow::kCount); ++i) {
        const char *rowPrefix = "";
        int rowPercent = 0;
        switch (static_cast<BrightnessRow>(i)) {
          case BrightnessRow::kScreen:
            rowPrefix = "Screen: ";
            rowPercent = config.screenBrightnessPercent;
            break;
          case BrightnessRow::kLed:
            rowPrefix = "LED: ";
            rowPercent = config.ledBrightnessPercent;
            break;
          case BrightnessRow::kCount:
            break;
        }
        // Sanitized so the screen shows the level that's actually in
        // effect, even for a value that never went through the menu.
        std::snprintf(line, sizeof(line), "%s%s%d%%",
                      i == static_cast<int>(menu.selectedBrightnessRow())
                          ? "> "
                          : "  ",
                      rowPrefix, BrightnessLevel::sanitize(rowPercent));
        screen->setLine(1 + i, line);
      }
      screen->setLine(4, "Left/Right: change");
      break;
    }

    case MenuScreen::kDeviceInfo: {
      // One "Label: value" per line. The SL is 8 hex digits, so its line
      // is 17 characters; the firmware version is semver, with "-dev" on a
      // build with uncommitted changes (see firmware_version.h).
      screen->setLine(0, "Device Info");
      char line[ScreenBuffer::kMaxLineLength + 1];
      std::snprintf(line, sizeof(line), "XBee SL: %s", menu.deviceSerialLow());
      screen->setLine(1, line);
      // What an ESP-NOW receiver lists to accept this controller.
      std::snprintf(line, sizeof(line), "MAC: %s", menu.deviceMac());
      screen->setLine(2, line);
      std::snprintf(line, sizeof(line), "FW: %s", Firmware::kVersion);
      screen->setLine(3, line);
      break;
    }

    case MenuScreen::kDiagnostics: {
      const DiagnosticsView fallback;
      DiagnosticsScreen::render(
          menu.selectedDiagnosticsPage(),
          menu.diagnosticsView() != nullptr ? *menu.diagnosticsView()
                                            : fallback,
          menu.diagnosticsClearPending(), screen);
      break;
    }

    case MenuScreen::kButtonTest:
      screen->setLine(0, "Button Test");
      if (menu.lastTestedButtonIndex() < 0) {
        screen->setLine(1, "Press any button");
      } else {
        char line[ScreenBuffer::kMaxLineLength + 1];
        std::snprintf(
            line, sizeof(line), "Pressed: %s",
            Buttons::name(static_cast<size_t>(menu.lastTestedButtonIndex())));
        screen->setLine(1, line);
      }
      screen->setLine(3, "Bumper = exit");
      break;

    case MenuScreen::kStickTest:
      InputTestScreens::renderStickTest(menu.stickTestReading(), screen);
      break;

    case MenuScreen::kTriggerTest:
      InputTestScreens::renderTriggerTest(menu.triggerTestReading(), screen);
      break;

    case MenuScreen::kMotionTest:
      InputTestScreens::renderMotionTest(menu.motionTest(), screen);
      break;

    case MenuScreen::kFactoryResetConfirm: {
      screen->setLine(0, "Factory Reset");
      screen->setLine(1, "This will factory");
      screen->setLine(2, "reset this device.");
      screen->setLine(3, "Are you sure you");
      screen->setLine(4, "want to do this?");
      const bool reset =
          menu.selectedFactoryResetChoice() == FactoryResetChoice::kReset;
      screen->setLine(6, reset ? "> Reset" : "  Reset");
      screen->setLine(7, reset ? "  Cancel" : "> Cancel");
      break;
    }
  }
}
