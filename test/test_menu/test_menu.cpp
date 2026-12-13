#include <unity.h>
#include <cstring>
#include <string>

#include "buttons.h"
#include "firmware_version.h"
#include "menu.h"

void setUp(void) {}
void tearDown(void) {}

namespace {

void openMenu(MenuController *menu) { menu->toggle(); }

// Robust to reordering MainMenuItem — scrolls down from the first item
// rather than hardcoding a specific number of onDown() calls.
void selectMainMenuItem(MenuController *menu, MainMenuItem item) {
  openMenu(menu);
  for (int i = 0; i < static_cast<int>(item); ++i) {
    menu->onDown();
  }
}

// Opens a submenu from the main menu and selects (but doesn't enter) the
// item at `index`, scrolling down from the top like the user would.
void selectSubmenuItem(MenuController *menu, MainMenuItem submenu,
                       int index) {
  selectMainMenuItem(menu, submenu);
  menu->onEnter(0, 0, 0);
  for (int i = 0; i < index; ++i) {
    menu->onDown();
  }
}

// Opens Factory Reset, moves from the default Cancel up to Reset, and
// confirms it.
void confirmFactoryResetFromMenu(MenuController *menu) {
  selectMainMenuItem(menu, MainMenuItem::kFactoryReset);
  menu->onEnter(0, 0, 0);  // -> confirm screen, Cancel selected
  menu->onUp();            // -> Reset
  menu->onEnter(0, 0, 0);  // confirms
}

// Navigate through the main menu and a submenu and open one of its
// screens.
void openDisplayMenuItem(MenuController *menu, DisplayMenuItem item) {
  selectSubmenuItem(menu, MainMenuItem::kDisplay, static_cast<int>(item));
  menu->onEnter(0, 0, 0);
}
void openCalibrationMenuItem(MenuController *menu, CalibrationMenuItem item) {
  selectSubmenuItem(menu, MainMenuItem::kCalibration, static_cast<int>(item));
  menu->onEnter(0, 0, 0);
}
void openTestsMenuItem(MenuController *menu, TestsMenuItem item) {
  selectSubmenuItem(menu, MainMenuItem::kTests, static_cast<int>(item));
  menu->onEnter(0, 0, 0);
}
void openPowerMenuItem(MenuController *menu, PowerMenuItem item) {
  selectSubmenuItem(menu, MainMenuItem::kPower, static_cast<int>(item));
  menu->onEnter(0, 0, 0);
}

DroidStore twoDroidStore() {
  DroidStore store;
  store.add("R2-D2", "1111111111111111");
  store.add("BB-8", "2222222222222222");
  return store;
}

class FakeTransport : public XbeeTransport {
 public:
  bool leaveCalled = false;
  bool rejoinCalled = false;
  int switchCount = 0;  // rejoins
  bool lastEncrypted = false;
  std::string lastLinkKey;
  std::string lastPanId;

  bool leaveNetwork() override {
    leaveCalled = true;
    return true;
  }
  bool encryptionResult = true;
  bool encryptionCalled = false;
  bool setEncryption(bool enabled, const char *linkKeyHex) override {
    encryptionCalled = true;
    lastEncrypted = enabled;
    lastLinkKey = enabled ? linkKeyHex : "";
    return encryptionResult;
  }
  bool setPanId(const char *panId) override {
    lastPanId = panId;
    return true;
  }
  bool rejoinNetwork() override {
    rejoinCalled = true;
    ++switchCount;
    return true;
  }
};

// The XBee as a DroidLink over FakeTransport, the way XbeeDroidLink is
// over XbeeControl.
class TransportLink : public DroidLink {
 public:
  explicit TransportLink(XbeeTransport *transport) : transport_(transport) {}
  DroidSwitchResult connect(const DroidEntry &droid) override {
    return DroidSwitcher::switchTo(droid, transport_);
  }
  void setEnabled(bool enabled) override { this->enabled = enabled; }
  void forget() override { DroidSwitcher::forget(transport_); }
  void send(const uint8_t *, uint16_t, bool) override {}
  bool poll(uint8_t *, uint16_t, uint16_t *) override { return false; }
  bool signalDbm(int *) override { return false; }

  bool enabled = true;

 private:
  XbeeTransport *transport_;
};

// A menu's radios with only the XBee registered.
struct XbeeRig {
  explicit XbeeRig(XbeeTransport *transport) : link(transport) {
    links.set(DroidLinkType::kXbee, &link);
  }
  TransportLink link;
  DroidLinks links;
};

}  // namespace

// ---- open combo -----------------------------------------------------------

void test_starts_inactive() {
  MenuController menu;
  TEST_ASSERT_TRUE(MenuScreen::kInactive == menu.currentScreen());
}

void test_toggle_opens_main_menu_from_inactive() {
  MenuController menu;
  menu.toggle();
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
}

void test_toggle_closes_from_main_menu() {
  MenuController menu;
  menu.toggle();
  menu.toggle();
  TEST_ASSERT_TRUE(MenuScreen::kInactive == menu.currentScreen());
}

// Closes from deep in a flow, not just one level back.
void test_toggle_closes_from_a_nested_screen() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  TEST_ASSERT_TRUE(MenuScreen::kCalibrateStick == menu.currentScreen());
  menu.toggle();
  TEST_ASSERT_TRUE(MenuScreen::kInactive == menu.currentScreen());
}

// Closing runs each screen's Back handling: a calibration in progress is
// discarded, not saved, and starts fresh next time.
void test_toggle_mid_calibration_discards_it() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  menu.onEnter(0, 2000, 2100);  // confirm center, now rolling
  menu.toggle();
  int cx, cy, minX, maxX, minY, maxY;
  TEST_ASSERT_FALSE(menu.consumeNewStickCalibration(&cx, &cy, &minX, &maxX,
                                                    &minY, &maxY));
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  TEST_ASSERT_TRUE(StickCalibrationFlow::Step::kAwaitingCenter ==
                    menu.stickCalibrationStep());
}

// After closing, the next toggle opens a fresh main menu at the top.
void test_toggle_reopens_at_top_of_main_menu() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kTests);
  menu.toggle();
  menu.toggle();
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
  TEST_ASSERT_TRUE(MainMenuItem::kSwitchDroid == menu.selectedMainMenuItem());
}

// ---- main menu navigation --------------------------------------------------

void test_up_down_noop_while_inactive() {
  MenuController menu;
  menu.onUp();
  menu.onDown();
  TEST_ASSERT_TRUE(MenuScreen::kInactive == menu.currentScreen());
}

void test_down_cycles_through_every_main_menu_item_in_order() {
  MenuController menu;
  openMenu(&menu);
  const MainMenuItem order[] = {
      MainMenuItem::kSwitchDroid, MainMenuItem::kManageDroids,
      MainMenuItem::kDeviceInfo,  MainMenuItem::kDiagnostics,
      MainMenuItem::kPower,       MainMenuItem::kDisplay,
      MainMenuItem::kCalibration, MainMenuItem::kTests,
      MainMenuItem::kFactoryReset,
  };
  TEST_ASSERT_EQUAL_INT(static_cast<int>(MainMenuItem::kCount),
                        sizeof(order) / sizeof(order[0]));
  for (MainMenuItem expected : order) {
    TEST_ASSERT_TRUE(expected == menu.selectedMainMenuItem());
    menu.onDown();
  }
  // Wrapped back to the first item.
  TEST_ASSERT_TRUE(MainMenuItem::kSwitchDroid == menu.selectedMainMenuItem());
}

void test_up_wraps_around_main_menu() {
  MenuController menu;
  openMenu(&menu);
  menu.onUp();  // wraps to the last item
  TEST_ASSERT_TRUE(MainMenuItem::kFactoryReset ==
                    menu.selectedMainMenuItem());
}

void test_back_from_main_menu_closes() {
  MenuController menu;
  openMenu(&menu);
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kInactive == menu.currentScreen());
}

void test_back_and_enter_are_noop_while_inactive() {
  MenuController menu;
  menu.onBack();
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kInactive == menu.currentScreen());
}

// ---- entering leaf screens --------------------------------------------------

void test_enter_device_info_from_main_menu() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kDeviceInfo);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kDeviceInfo == menu.currentScreen());
}

void test_device_info_enter_or_back_returns_to_main_menu() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kDeviceInfo);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
}

void test_enter_factory_reset_confirm_then_back_cancels() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kFactoryReset);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kFactoryResetConfirm == menu.currentScreen());

  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
  TEST_ASSERT_FALSE(menu.consumeFactoryResetConfirmed());
}

void test_factory_reset_confirmed_via_enter() {
  MenuController menu;  // no transport set — exercises the null guard
  menu.setDroidStore(twoDroidStore());
  // Confirming should not crash without a transport.
  confirmFactoryResetFromMenu(&menu);

  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
  TEST_ASSERT_TRUE(menu.consumeFactoryResetConfirmed());
  // Consuming is edge-triggered — a second call returns false.
  TEST_ASSERT_FALSE(menu.consumeFactoryResetConfirmed());

  // Factory reset also clears the droid list, and reports that change.
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());

  // And resets the current-droid display.
  TEST_ASSERT_EQUAL_STRING("(none)", menu.currentDroidName());
}

void test_factory_reset_disconnects_the_radio() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  confirmFactoryResetFromMenu(&menu);

  TEST_ASSERT_TRUE(transport.leaveCalled);
  TEST_ASSERT_EQUAL_STRING("0000000000000000", transport.lastPanId.c_str());
  // Deliberately does not rejoin — should sit disconnected until the
  // user explicitly picks a new droid via Switch Droid.
  TEST_ASSERT_FALSE(transport.rejoinCalled);
}

void test_factory_reset_confirm_starts_on_cancel() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kFactoryReset);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(FactoryResetChoice::kCancel ==
                   menu.selectedFactoryResetChoice());
}

// A stray Enter on the confirmation screen must not wipe the device.
void test_factory_reset_enter_on_cancel_does_not_reset() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kFactoryReset);
  menu.onEnter(0, 0, 0);  // -> confirm screen, Cancel selected
  menu.onEnter(0, 0, 0);  // Cancel

  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
  TEST_ASSERT_TRUE(MainMenuItem::kFactoryReset == menu.selectedMainMenuItem());
  TEST_ASSERT_FALSE(menu.consumeFactoryResetConfirmed());
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());
  TEST_ASSERT_EQUAL_INT(2, menu.droidStore().count());
  TEST_ASSERT_FALSE(transport.leaveCalled);
}

void test_factory_reset_up_down_toggle_between_reset_and_cancel() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kFactoryReset);
  menu.onEnter(0, 0, 0);
  menu.onDown();  // wraps from Cancel to Reset
  TEST_ASSERT_TRUE(FactoryResetChoice::kReset ==
                   menu.selectedFactoryResetChoice());
  menu.onDown();
  TEST_ASSERT_TRUE(FactoryResetChoice::kCancel ==
                   menu.selectedFactoryResetChoice());
  menu.onUp();
  TEST_ASSERT_TRUE(FactoryResetChoice::kReset ==
                   menu.selectedFactoryResetChoice());
}

// Choosing Reset, backing out, and reopening starts on Cancel again.
void test_factory_reset_reopening_starts_on_cancel_again() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kFactoryReset);
  menu.onEnter(0, 0, 0);
  menu.onUp();  // -> Reset
  menu.onBack();
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(FactoryResetChoice::kCancel ==
                   menu.selectedFactoryResetChoice());
  TEST_ASSERT_FALSE(menu.consumeFactoryResetConfirmed());
}

// ---- submenus ---------------------------------------------------------------

void test_submenus_open_from_the_main_menu() {
  const MainMenuItem items[] = {MainMenuItem::kDisplay,
                                MainMenuItem::kCalibration,
                                MainMenuItem::kTests};
  const MenuScreen screens[] = {MenuScreen::kDisplayMenu,
                                MenuScreen::kCalibrationMenu,
                                MenuScreen::kTestsMenu};
  for (int i = 0; i < 3; ++i) {
    MenuController menu;
    selectMainMenuItem(&menu, items[i]);
    menu.onEnter(0, 0, 0);
    TEST_ASSERT_TRUE(screens[i] == menu.currentScreen());
    // Back returns to the main menu, still on the submenu's item.
    menu.onBack();
    TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
    TEST_ASSERT_TRUE(items[i] == menu.selectedMainMenuItem());
  }
}

void test_display_submenu_items_in_order() {
  MenuController menu;
  selectSubmenuItem(&menu, MainMenuItem::kDisplay, 0);
  TEST_ASSERT_TRUE(DisplayMenuItem::kBrightness ==
                   menu.selectedDisplayMenuItem());
  menu.onDown();
  TEST_ASSERT_TRUE(DisplayMenuItem::kConfiguration ==
                   menu.selectedDisplayMenuItem());
  menu.onDown();  // wraps
  TEST_ASSERT_TRUE(DisplayMenuItem::kBrightness ==
                   menu.selectedDisplayMenuItem());
  menu.onUp();  // wraps the other way
  TEST_ASSERT_TRUE(DisplayMenuItem::kConfiguration ==
                   menu.selectedDisplayMenuItem());
}

void test_calibration_submenu_items_in_order() {
  MenuController menu;
  selectSubmenuItem(&menu, MainMenuItem::kCalibration, 0);
  const CalibrationMenuItem order[] = {
      CalibrationMenuItem::kStickCalibration,
      CalibrationMenuItem::kStickDeadzone,
      CalibrationMenuItem::kTriggerCalibration,
  };
  for (CalibrationMenuItem expected : order) {
    TEST_ASSERT_TRUE(expected == menu.selectedCalibrationMenuItem());
    menu.onDown();
  }
  TEST_ASSERT_TRUE(CalibrationMenuItem::kStickCalibration ==
                   menu.selectedCalibrationMenuItem());
  menu.onUp();
  TEST_ASSERT_TRUE(CalibrationMenuItem::kTriggerCalibration ==
                   menu.selectedCalibrationMenuItem());
}

void test_tests_submenu_items_in_order() {
  MenuController menu;
  selectSubmenuItem(&menu, MainMenuItem::kTests, 0);
  const TestsMenuItem order[] = {
      TestsMenuItem::kButtonTest, TestsMenuItem::kStickTest,
      TestsMenuItem::kTriggerTest, TestsMenuItem::kMotionTest,
  };
  for (TestsMenuItem expected : order) {
    TEST_ASSERT_TRUE(expected == menu.selectedTestsMenuItem());
    menu.onDown();
  }
  TEST_ASSERT_TRUE(TestsMenuItem::kButtonTest == menu.selectedTestsMenuItem());
  menu.onUp();
  TEST_ASSERT_TRUE(TestsMenuItem::kMotionTest == menu.selectedTestsMenuItem());
}

void test_each_submenu_item_opens_its_screen() {
  struct Case {
    MainMenuItem submenu;
    int index;
    MenuScreen screen;
  };
  const Case cases[] = {
      {MainMenuItem::kDisplay, 0, MenuScreen::kBrightness},
      {MainMenuItem::kDisplay, 1, MenuScreen::kDisplayConfig},
      {MainMenuItem::kCalibration, 0, MenuScreen::kCalibrateStick},
      {MainMenuItem::kCalibration, 1, MenuScreen::kStickDeadzone},
      {MainMenuItem::kCalibration, 2, MenuScreen::kCalibrateTrigger},
      {MainMenuItem::kTests, 0, MenuScreen::kButtonTest},
      {MainMenuItem::kTests, 1, MenuScreen::kStickTest},
      {MainMenuItem::kTests, 2, MenuScreen::kTriggerTest},
      {MainMenuItem::kTests, 3, MenuScreen::kMotionTest},
      {MainMenuItem::kPower, 0, MenuScreen::kBatteryStatus},
      {MainMenuItem::kPower, 1, MenuScreen::kPowerConfig},
      {MainMenuItem::kPower, 2, MenuScreen::kForgetCellConfirm},
  };
  for (const Case &c : cases) {
    MenuController menu;
    selectSubmenuItem(&menu, c.submenu, c.index);
    menu.onEnter(0, 0, 0);
    TEST_ASSERT_TRUE(c.screen == menu.currentScreen());
    // Back lands on the submenu, on the item it was opened from.
    menu.onBack();
    TEST_ASSERT_TRUE(parentMenuScreen(c.screen) == menu.currentScreen());
  }
}

void test_back_from_a_screen_keeps_the_submenu_selection() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kTriggerCalibration);
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kCalibrationMenu == menu.currentScreen());
  TEST_ASSERT_TRUE(CalibrationMenuItem::kTriggerCalibration ==
                   menu.selectedCalibrationMenuItem());
}

void test_reentering_a_submenu_starts_at_the_top() {
  MenuController menu;
  selectSubmenuItem(&menu, MainMenuItem::kTests, 2);
  menu.onBack();          // -> main menu, on Tests
  menu.onEnter(0, 0, 0);  // -> Tests submenu again
  TEST_ASSERT_TRUE(TestsMenuItem::kButtonTest == menu.selectedTestsMenuItem());
}

void test_stick_navigates_submenus() {
  MenuController menu;
  selectSubmenuItem(&menu, MainMenuItem::kTests, 0);
  TEST_ASSERT_TRUE(menu.tick(0, 0, 0, -75));  // Down
  TEST_ASSERT_TRUE(TestsMenuItem::kStickTest == menu.selectedTestsMenuItem());
}

void test_parent_menu_screen() {
  TEST_ASSERT_TRUE(MenuScreen::kInactive ==
                   parentMenuScreen(MenuScreen::kMainMenu));
  TEST_ASSERT_TRUE(MenuScreen::kInactive ==
                   parentMenuScreen(MenuScreen::kInactive));
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu ==
                   parentMenuScreen(MenuScreen::kDisplayMenu));
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu ==
                   parentMenuScreen(MenuScreen::kDeviceInfo));
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu ==
                   parentMenuScreen(MenuScreen::kPowerMenu));
  TEST_ASSERT_TRUE(MenuScreen::kPowerMenu ==
                   parentMenuScreen(MenuScreen::kPowerConfig));
  TEST_ASSERT_TRUE(MenuScreen::kPowerMenu ==
                   parentMenuScreen(MenuScreen::kBatteryStatus));
  TEST_ASSERT_TRUE(MenuScreen::kPowerMenu ==
                   parentMenuScreen(MenuScreen::kForgetCellConfirm));
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu ==
                   parentMenuScreen(MenuScreen::kFactoryResetConfirm));
  TEST_ASSERT_TRUE(MenuScreen::kDisplayMenu ==
                   parentMenuScreen(MenuScreen::kBrightness));
  TEST_ASSERT_TRUE(MenuScreen::kCalibrationMenu ==
                   parentMenuScreen(MenuScreen::kStickDeadzone));
  TEST_ASSERT_TRUE(MenuScreen::kTestsMenu ==
                   parentMenuScreen(MenuScreen::kMotionTest));
}

// ---- button test ------------------------------------------------------------

void test_enter_button_test_from_main_menu() {
  MenuController menu;
  openTestsMenuItem(&menu, TestsMenuItem::kButtonTest);
  TEST_ASSERT_TRUE(MenuScreen::kButtonTest == menu.currentScreen());
  // Nothing pressed yet since the screen was opened.
  TEST_ASSERT_EQUAL_INT(-1, menu.lastTestedButtonIndex());
}

void test_button_test_press_is_recorded() {
  MenuController menu;
  openTestsMenuItem(&menu, TestsMenuItem::kButtonTest);

  menu.onButtonTestPress(Buttons::kMacro3);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Buttons::kMacro3),
                        menu.lastTestedButtonIndex());

  // A later press overwrites the previous one rather than accumulating.
  menu.onButtonTestPress(Buttons::kRightUp);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Buttons::kRightUp),
                        menu.lastTestedButtonIndex());
}

void test_button_test_press_is_noop_outside_the_screen() {
  MenuController menu;  // still kInactive
  menu.onButtonTestPress(Buttons::kMacro1);
  TEST_ASSERT_EQUAL_INT(-1, menu.lastTestedButtonIndex());
}

void test_button_test_press_ignores_out_of_range_index() {
  MenuController menu;
  openTestsMenuItem(&menu, TestsMenuItem::kButtonTest);
  menu.onButtonTestPress(Buttons::kCount + 5);
  TEST_ASSERT_EQUAL_INT(-1, menu.lastTestedButtonIndex());
}

void test_button_test_back_returns_to_tests_menu() {
  MenuController menu;
  openTestsMenuItem(&menu, TestsMenuItem::kButtonTest);
  menu.onButtonTestPress(Buttons::kMacro1);

  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kTestsMenu == menu.currentScreen());
}

void test_reentering_button_test_clears_previous_press() {
  MenuController menu;
  openTestsMenuItem(&menu, TestsMenuItem::kButtonTest);
  menu.onButtonTestPress(Buttons::kMacro1);
  menu.onBack();  // -> kTestsMenu
  menu.onBack();  // -> kMainMenu
  menu.onBack();  // -> kInactive, so the helper below can reopen

  openTestsMenuItem(&menu, TestsMenuItem::kButtonTest);
  TEST_ASSERT_EQUAL_INT(-1, menu.lastTestedButtonIndex());
}

void test_render_button_test_before_any_press() {
  MenuController menu;
  ScreenBuffer screen;
  openTestsMenuItem(&menu, TestsMenuItem::kButtonTest);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Button Test", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("Press any button", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("Bumper = exit", screen.line(3));
}

void test_render_button_test_shows_pressed_button_name() {
  MenuController menu;
  ScreenBuffer screen;
  openTestsMenuItem(&menu, TestsMenuItem::kButtonTest);
  menu.onButtonTestPress(Buttons::kRightDown);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Pressed: RightDown", screen.line(1));
  // The exit instruction stays visible regardless of what was pressed.
  TEST_ASSERT_EQUAL_STRING("Bumper = exit", screen.line(3));
}

// ---- trigger calibration ---------------------------------------------------

void test_trigger_calibration_full_flow() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kTriggerCalibration);
  TEST_ASSERT_TRUE(MenuScreen::kCalibrateTrigger == menu.currentScreen());
  TEST_ASSERT_TRUE(TriggerCalibrationFlow::Step::kAwaitingRelease ==
                    menu.triggerCalibrationStep());

  menu.onEnter(50, 0, 0);  // capture release
  TEST_ASSERT_TRUE(TriggerCalibrationFlow::Step::kAwaitingFullPull ==
                    menu.triggerCalibrationStep());

  menu.onEnter(4000, 0, 0);  // capture full pull -> done
  TEST_ASSERT_TRUE(MenuScreen::kCalibrationMenu == menu.currentScreen());

  int min = -1, max = -1;
  TEST_ASSERT_TRUE(menu.consumeNewTriggerCalibration(&min, &max));
  TEST_ASSERT_EQUAL_INT(50, min);
  TEST_ASSERT_EQUAL_INT(4000, max);
  TEST_ASSERT_FALSE(menu.consumeNewTriggerCalibration(&min, &max));
}

void test_back_during_trigger_calibration_cancels_and_resets() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kTriggerCalibration);
  menu.onEnter(50, 0, 0);  // partway through
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kCalibrationMenu == menu.currentScreen());

  // Re-entering starts a fresh flow, not resuming the cancelled one.
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kTriggerCalibration);
  TEST_ASSERT_TRUE(TriggerCalibrationFlow::Step::kAwaitingRelease ==
                    menu.triggerCalibrationStep());
}

// ---- stick calibration ------------------------------------------------------

void test_stick_calibration_full_flow() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  TEST_ASSERT_TRUE(MenuScreen::kCalibrateStick == menu.currentScreen());

  menu.onEnter(0, 2000, 2100);  // confirm center
  TEST_ASSERT_TRUE(StickCalibrationFlow::Step::kRolling ==
                    menu.stickCalibrationStep());

  menu.tick(1500, 2600, 0, 0);
  menu.tick(2500, 1800, 0, 0);
  menu.onEnter(0, 9999, 9999);  // confirm done (values here are ignored)

  TEST_ASSERT_TRUE(MenuScreen::kCalibrationMenu == menu.currentScreen());

  int centerX, centerY, minX, maxX, minY, maxY;
  TEST_ASSERT_TRUE(menu.consumeNewStickCalibration(&centerX, &centerY, &minX,
                                                   &maxX, &minY, &maxY));
  TEST_ASSERT_EQUAL_INT(2000, centerX);
  TEST_ASSERT_EQUAL_INT(2100, centerY);
  TEST_ASSERT_EQUAL_INT(1500, minX);
  TEST_ASSERT_EQUAL_INT(2500, maxX);
  TEST_ASSERT_EQUAL_INT(1800, minY);
  TEST_ASSERT_EQUAL_INT(2600, maxY);
  TEST_ASSERT_FALSE(
      menu.consumeNewStickCalibration(&centerX, &centerY, &minX, &maxX,
                                      &minY, &maxY));
}

void test_tick_is_noop_outside_rolling_stick_calibration() {
  MenuController menu;
  selectSubmenuItem(&menu, MainMenuItem::kCalibration,
                    static_cast<int>(CalibrationMenuItem::kStickCalibration));
  // Menu is open but not even in the stick screen yet -- must not crash
  // or affect anything.
  menu.tick(1234, 5678, 0, 0);
  menu.onEnter(0, 0, 0);  // -> kCalibrateStick, awaiting center
  // Still awaiting center, not rolling yet -- an extreme value here
  // must not get sampled; if it wrongly did, it would show up in
  // min/max below instead of the real rolling samples that follow.
  menu.tick(9999, 9999, 0, 0);
  menu.onEnter(0, 2000, 2100);  // confirm center -> rolling

  // Roll for real, enough to clear the minimum-range gate.
  menu.tick(1500, 2600, 0, 0);
  menu.tick(2500, 1700, 0, 0);

  int centerX, centerY, minX, maxX, minY, maxY;
  menu.onEnter(0, 0, 0);  // confirm done
  TEST_ASSERT_TRUE(menu.consumeNewStickCalibration(&centerX, &centerY, &minX,
                                                   &maxX, &minY, &maxY));
  TEST_ASSERT_EQUAL_INT(1500, minX);
  TEST_ASSERT_EQUAL_INT(2500, maxX);
  TEST_ASSERT_EQUAL_INT(1700, minY);
  TEST_ASSERT_EQUAL_INT(2600, maxY);
}

// ---- stick-as-nav -----------------------------------------------------------

void test_stick_push_up_navigates_like_left_up_button() {
  MenuController menu;
  openMenu(&menu);
  TEST_ASSERT_TRUE(MainMenuItem::kSwitchDroid == menu.selectedMainMenuItem());
  menu.tick(0, 0, 0, 75);  // past the fire threshold
  TEST_ASSERT_TRUE(MainMenuItem::kFactoryReset ==
                    menu.selectedMainMenuItem());  // onUp() wraps to the last item
}

void test_stick_push_down_navigates_like_left_down_button() {
  MenuController menu;
  openMenu(&menu);
  menu.tick(0, 0, 0, -75);  // past the fire threshold, opposite direction
  TEST_ASSERT_TRUE(MainMenuItem::kManageDroids == menu.selectedMainMenuItem());
}

void test_tick_returns_true_only_when_it_fires_a_nav_event() {
  // SnipsController.ino relies on this return value to know when to
  // redraw the active screen -- see its menuInputHandled comment.
  MenuController menu;
  openMenu(&menu);
  TEST_ASSERT_FALSE(menu.tick(0, 0, 0, 15));  // short of threshold
  TEST_ASSERT_TRUE(menu.tick(0, 0, 0, 75));   // fires
  TEST_ASSERT_FALSE(menu.tick(0, 0, 0, 75));  // still held, already fired
  TEST_ASSERT_FALSE(menu.tick(0, 0, 0, 0));   // returning to center, no fire
  TEST_ASSERT_TRUE(menu.tick(0, 0, 0, -75));  // rearmed, fires again
}

void test_stick_below_threshold_does_not_navigate() {
  MenuController menu;
  openMenu(&menu);
  menu.tick(0, 0, 0, 15);  // short of the fire threshold (25)
  TEST_ASSERT_TRUE(MainMenuItem::kSwitchDroid == menu.selectedMainMenuItem());
}

void test_diagonal_stick_push_fires_only_the_stronger_axis() {
  MenuController menu;
  openMenu(&menu);
  // Mostly sideways: Left on the main menu, which does nothing — and no
  // Up either.
  TEST_ASSERT_TRUE(menu.tick(0, 0, 75, 40));
  TEST_ASSERT_TRUE(MainMenuItem::kSwitchDroid == menu.selectedMainMenuItem());
  menu.tick(0, 0, 0, 0);
  // Mostly down: Down, even with some sideways push.
  TEST_ASSERT_TRUE(menu.tick(0, 0, 40, -75));
  TEST_ASSERT_TRUE(MainMenuItem::kManageDroids == menu.selectedMainMenuItem());
}

void test_stick_rearms_only_when_both_axes_return_to_center() {
  MenuController menu;
  openMenu(&menu);
  menu.tick(0, 0, 0, -75);  // Down -> kManageDroids
  menu.tick(0, 0, 40, 0);   // Y centered but X still off center: not rearmed
  menu.tick(0, 0, 0, -75);
  TEST_ASSERT_TRUE(MainMenuItem::kManageDroids == menu.selectedMainMenuItem());
  menu.tick(0, 0, 0, 0);  // both centered: rearms
  menu.tick(0, 0, 0, -75);
  TEST_ASSERT_TRUE(MainMenuItem::kDeviceInfo == menu.selectedMainMenuItem());
}

void test_stick_must_return_to_center_before_firing_again() {
  MenuController menu;
  openMenu(&menu);
  menu.tick(0, 0, 0, 75);   // fires once -> kManageDroids... (wraps via onUp -> last)
  menu.tick(0, 0, 0, 75);   // still held past threshold -- must not fire again
  TEST_ASSERT_TRUE(MainMenuItem::kFactoryReset == menu.selectedMainMenuItem());

  menu.tick(0, 0, 0, 0);    // back near center -- rearms
  menu.tick(0, 0, 0, 75);   // fires once more, one step further up from last
  TEST_ASSERT_TRUE(MainMenuItem::kTests == menu.selectedMainMenuItem());
}

// Regression: the rolling step's progress only appears if the screen is
// redrawn, and tick() was the only signal that could ask for that while
// the stick is being rolled -- it always returned false here, so on real
// hardware the screen sat on its entry text even after enough range.
void test_tick_reports_change_when_stick_calibration_progress_changes() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  menu.onEnter(0, 2000, 2100);  // confirm center -> rolling

  TEST_ASSERT_FALSE(menu.tick(2100, 2150, 0, 0));  // within range of center
  TEST_ASSERT_TRUE(menu.tick(1500, 2100, 0, 0));   // X-min reached
  TEST_ASSERT_FALSE(menu.tick(1400, 2100, 0, 0));  // further, same side
  TEST_ASSERT_TRUE(menu.tick(2500, 2600, 0, 0));   // X-max and Y-max
  TEST_ASSERT_TRUE(menu.tick(2000, 1700, 0, 0));   // Y-min: all four
  TEST_ASSERT_TRUE(menu.stickCalibrationHasEnoughRange());
  TEST_ASSERT_FALSE(menu.tick(2000, 2100, 0, 0));
}

void test_stick_nav_is_disabled_during_stick_calibration() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);  // -> kCalibrateStick
  menu.tick(0, 0, 0, 75);    // would fire onUp() anywhere else
  TEST_ASSERT_TRUE(MenuScreen::kCalibrateStick == menu.currentScreen());
  TEST_ASSERT_TRUE(StickCalibrationFlow::Step::kAwaitingCenter ==
                    menu.stickCalibrationStep());
}

void test_back_during_stick_calibration_cancels_and_resets() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  menu.onEnter(0, 2000, 2100);  // confirm center, now rolling
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kCalibrationMenu == menu.currentScreen());

  // Re-entering starts a fresh flow, not resuming the cancelled one.
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  TEST_ASSERT_TRUE(StickCalibrationFlow::Step::kAwaitingCenter ==
                    menu.stickCalibrationStep());
}

// ---- switch droid ------------------------------------------------------------

void test_switch_droid_list_empty_stays_put_on_enter() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  menu.onEnter(0, 0, 0);  // list is empty — should stay put, not crash
  TEST_ASSERT_TRUE(MenuScreen::kSwitchDroidList == menu.currentScreen());
}

void test_switch_droid_navigates_and_reports_no_transport_by_default() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  TEST_ASSERT_EQUAL_INT(0, menu.selectedDroidListIndex());
  menu.onDown();
  TEST_ASSERT_EQUAL_INT(1, menu.selectedDroidListIndex());

  menu.onEnter(0, 0, 0);  // select BB-8, attempt switch
  TEST_ASSERT_TRUE(MenuScreen::kSwitchDroidResult == menu.currentScreen());
  TEST_ASSERT_TRUE(DroidSwitchResult::kNoTransport ==
                    menu.lastSwitchResult());

  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
}

void test_switch_droid_list_up_wraps_and_back_returns_to_main_menu() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  menu.onUp();            // wraps to the last entry
  TEST_ASSERT_EQUAL_INT(1, menu.selectedDroidListIndex());

  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
}

void test_switch_droid_succeeds_with_transport_set() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  menu.onEnter(0, 0, 0);  // select R2-D2, switch
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess == menu.lastSwitchResult());
}

// ---- manage droids: add -------------------------------------------------------

void test_manage_droids_add_flow_creates_entry() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());

  menu.onEnter(0, 0, 0);  // only "+ Add New" exists when empty
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterName ==
                    menu.currentScreen());

  menu.onDown();          // space -> 'A'
  menu.onEnter(0, 0, 0);  // commit 'A'
  menu.onDone();  // finish name -> connection
  menu.onEnter(0, 0, 0);  // XBee -> PAN ID entry

  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterPanId ==
                    menu.currentScreen());

  menu.onDown();          // '0' -> '1'
  menu.onEnter(0, 0, 0);  // commit '1'
  menu.onDone();  // finish PAN ID -> encryption choice
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterEncryption ==
                   menu.currentScreen());
  TEST_ASSERT_FALSE(menu.encryptionChoiceOn());  // defaults to Off
  menu.onEnter(0, 0, 0);  // Off -> saved

  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(1, menu.droidStore().count());
  TEST_ASSERT_EQUAL_STRING("A", menu.droidStore().at(0).name);
  TEST_ASSERT_EQUAL_STRING("1", menu.droidStore().at(0).panId);
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());
}

void test_manage_droids_back_with_empty_name_cancels_add() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  menu.onEnter(0, 0, 0);  // -> enter name, empty buffer
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
}

void test_manage_droids_back_cancels_even_with_text_entered() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  menu.onEnter(0, 0, 0);  // -> enter name
  menu.onDown();          // space -> 'A'
  menu.onEnter(0, 0, 0);  // commit 'A'
  menu.onBack();  // Bumper always means "go back," regardless of what's
                  // been typed — no separate backspace step required.
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
}

void test_manage_droids_list_navigation_wraps_over_entries_and_add_new() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  TEST_ASSERT_EQUAL_INT(0, menu.selectedDroidListIndex());

  menu.onUp();  // wraps to "+ Add New" (index == count)
  TEST_ASSERT_EQUAL_INT(2, menu.selectedDroidListIndex());

  menu.onDown();  // wraps back to the first entry
  TEST_ASSERT_EQUAL_INT(0, menu.selectedDroidListIndex());
}

void test_manage_droids_pan_id_back_cancels_even_with_text_entered() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  menu.onEnter(0, 0, 0);  // -> enter name
  menu.onDone();  // finish name -> connection
  menu.onEnter(0, 0, 0);  // XBee -> enter PAN ID

  menu.onDown();          // '0' -> '1'
  menu.onEnter(0, 0, 0);  // commit '1'
  menu.onBack();  // Bumper always means "go back," regardless of what's
                  // been typed — cancels the whole add flow immediately.
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
}

void test_manage_droids_empty_pan_id_is_not_saved() {
  // An empty PAN ID would pad to all zeros (Factory Reset's "unconfigured"
  // value), so finishing entry with nothing typed restarts the entry.
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  menu.onEnter(0, 0, 0);  // -> enter name
  menu.onDown();  // space -> 'A' (an empty name is refused)
  menu.onEnter(0, 0, 0);
  menu.onDone();  // finish name -> connection
  menu.onEnter(0, 0, 0);  // XBee -> enter PAN ID

  menu.onDone();  // finish with nothing typed

  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterPanId ==
                    menu.currentScreen());
  TEST_ASSERT_FALSE(menu.panIdEntry().done());
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());

  // Entry is usable again afterwards.
  menu.onDown();          // '0' -> '1'
  menu.onEnter(0, 0, 0);  // commit '1'
  menu.onDone();  // -> encryption choice
  menu.onEnter(0, 0, 0);  // Off -> saved
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("1", menu.droidStore().at(0).panId);
}

void test_switch_droid_pads_short_saved_pan_id() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  DroidStore store;
  store.add("R2-D2", "4133");
  menu.setDroidStore(store);
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  menu.onEnter(0, 0, 0);  // select R2-D2, switch
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess == menu.lastSwitchResult());
  TEST_ASSERT_EQUAL_STRING("0000000000004133", transport.lastPanId.c_str());
}

void test_switch_droid_with_invalid_saved_pan_id_shows_invalid_pan_id() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  DroidStore store;
  store.add("Bad", "ZZ");
  menu.setDroidStore(store);
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  menu.onEnter(0, 0, 0);  // select Bad, attempt switch

  TEST_ASSERT_TRUE(DroidSwitchResult::kInvalidPanId == menu.lastSwitchResult());
  TEST_ASSERT_FALSE(transport.leaveCalled);
  ScreenBuffer screen;
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Invalid PAN ID", screen.line(1));
}

// ---- manage droids: delete -----------------------------------------------------

void test_manage_droids_delete_flow_removes_entry() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  menu.onEnter(0, 0, 0);  // select the first existing entry (R2-D2)
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  menu.onUp();            // wraps to Delete
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsDeleteConfirm ==
                    menu.currentScreen());

  menu.onEnter(0, 0, 0);  // confirm delete
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(1, menu.droidStore().count());
  TEST_ASSERT_EQUAL_STRING("BB-8", menu.droidStore().at(0).name);
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());
}

void test_manage_droids_delete_confirm_back_cancels() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  menu.onEnter(0, 0, 0);  // -> kManageDroidsOptions
  menu.onUp();            // -> Delete
  menu.onEnter(0, 0, 0);  // -> kManageDroidsDeleteConfirm
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(2, menu.droidStore().count());
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());
}

// ---- display config -----------------------------------------------------------

void test_display_config_cursor_starts_on_current_layout() {
  MenuController menu;
  StatusLayout layout = StatusLayout::kSideGauges;
  menu.setStatusLayout(&layout);
  openDisplayMenuItem(&menu, DisplayMenuItem::kConfiguration);  // -> kDisplayConfig
  TEST_ASSERT_TRUE(MenuScreen::kDisplayConfig == menu.currentScreen());
  TEST_ASSERT_TRUE(StatusLayout::kSideGauges == menu.selectedDisplayLayout());
}

void test_display_config_enter_applies_selected_layout() {
  MenuController menu;
  StatusLayout layout = StatusLayout::kStatusBars;
  menu.setStatusLayout(&layout);
  openDisplayMenuItem(&menu, DisplayMenuItem::kConfiguration);  // -> kDisplayConfig

  menu.onDown();
  TEST_ASSERT_TRUE(StatusLayout::kStatusBars == layout);  // not until Enter
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(StatusLayout::kThrottleFirst == layout);
  TEST_ASSERT_TRUE(menu.consumeStatusLayoutChanged());
  TEST_ASSERT_FALSE(menu.consumeStatusLayoutChanged());
  TEST_ASSERT_TRUE(MenuScreen::kDisplayConfig == menu.currentScreen());
}

void test_display_config_enter_on_current_layout_is_not_a_change() {
  MenuController menu;
  StatusLayout layout = StatusLayout::kLogo;
  menu.setStatusLayout(&layout);
  openDisplayMenuItem(&menu, DisplayMenuItem::kConfiguration);  // -> kDisplayConfig
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_FALSE(menu.consumeStatusLayoutChanged());
}

void test_display_config_up_down_wraps_over_layouts() {
  MenuController menu;
  StatusLayout layout = StatusLayout::kStatusBars;
  menu.setStatusLayout(&layout);
  openDisplayMenuItem(&menu, DisplayMenuItem::kConfiguration);  // -> kDisplayConfig

  menu.onUp();  // wraps to the last layout
  TEST_ASSERT_TRUE(StatusLayout::kLogo == menu.selectedDisplayLayout());
  menu.onDown();
  TEST_ASSERT_TRUE(StatusLayout::kStatusBars == menu.selectedDisplayLayout());
}

void test_display_config_enter_without_layout_is_noop() {
  MenuController menu;  // no setStatusLayout() call
  openDisplayMenuItem(&menu, DisplayMenuItem::kConfiguration);  // -> kDisplayConfig
  TEST_ASSERT_TRUE(StatusLayout::kStatusBars == menu.selectedDisplayLayout());
  menu.onDown();
  menu.onEnter(0, 0, 0);  // should not crash
  TEST_ASSERT_FALSE(menu.consumeStatusLayoutChanged());
}

void test_display_config_back_returns_to_display_menu() {
  MenuController menu;
  openDisplayMenuItem(&menu, DisplayMenuItem::kConfiguration);  // -> kDisplayConfig
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kDisplayMenu == menu.currentScreen());
}

// ---- power config ----------------------------------------------------------

void test_power_config_up_down_wraps_over_rows() {
  MenuController menu;
  PowerConfig config;
  menu.setPowerConfig(&config);
  openPowerMenuItem(&menu, PowerMenuItem::kPowerManagement);
  TEST_ASSERT_TRUE(PowerConfigRow::kOffTimeout ==
                   menu.selectedPowerConfigRow());

  menu.onUp();  // wraps to the last row
  TEST_ASSERT_TRUE(PowerConfigRow::kAutoPoweroffTimeout ==
                   menu.selectedPowerConfigRow());
  menu.onDown();
  TEST_ASSERT_TRUE(PowerConfigRow::kOffTimeout ==
                   menu.selectedPowerConfigRow());
}

void test_power_config_enter_cycles_off_timeout_row() {
  MenuController menu;
  PowerConfig config;
  config.offTimeoutSec = 5;
  menu.setPowerConfig(&config);
  openPowerMenuItem(&menu, PowerMenuItem::kPowerManagement);

  menu.onEnter(0, 0, 0);
  TEST_ASSERT_EQUAL_INT(10, config.offTimeoutSec);
  TEST_ASSERT_TRUE(menu.consumePowerConfigChanged());
  TEST_ASSERT_FALSE(menu.consumePowerConfigChanged());
}

void test_power_config_cascade_rows_cycle_through_never() {
  MenuController menu;
  PowerConfig config;
  config.offTimeoutSec = 60;
  config.xbeeSleepTimeoutSec = 60;
  menu.setPowerConfig(&config);
  openPowerMenuItem(&menu, PowerMenuItem::kPowerManagement);

  menu.onEnter(0, 0, 0);
  TEST_ASSERT_EQUAL_INT(PowerConfigOptions::kNever, config.offTimeoutSec);
  menu.onEnter(0, 0, 0);  // wraps back to the shortest
  TEST_ASSERT_EQUAL_INT(5, config.offTimeoutSec);
  menu.onDown();  // XBee sleep
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_EQUAL_INT(PowerConfigOptions::kNever,
                        config.xbeeSleepTimeoutSec);
}

void test_power_config_enter_cycles_auto_poweroff_row_through_minute_options() {
  MenuController menu;
  PowerConfig config;
  config.autoPoweroffTimeoutSec = 60;
  menu.setPowerConfig(&config);
  openPowerMenuItem(&menu, PowerMenuItem::kPowerManagement);
  for (int i = 0; i < static_cast<int>(PowerConfigRow::kAutoPoweroffTimeout);
      ++i) {
    menu.onDown();
  }

  menu.onEnter(0, 0, 0);
  TEST_ASSERT_EQUAL_INT(300, config.autoPoweroffTimeoutSec);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_EQUAL_INT(900, config.autoPoweroffTimeoutSec);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_EQUAL_INT(PowerConfigOptions::kNever,
                        config.autoPoweroffTimeoutSec);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_EQUAL_INT(60, config.autoPoweroffTimeoutSec);
}

void test_power_config_enter_without_config_is_noop() {
  MenuController menu;  // no setPowerConfig() call
  openPowerMenuItem(&menu, PowerMenuItem::kPowerManagement);
  menu.onEnter(0, 0, 0);  // should not crash
  TEST_ASSERT_FALSE(menu.consumePowerConfigChanged());
}

void test_power_config_back_returns_to_power_menu() {
  MenuController menu;
  openPowerMenuItem(&menu, PowerMenuItem::kPowerManagement);
  TEST_ASSERT_TRUE(MenuScreen::kPowerConfig == menu.currentScreen());
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kPowerMenu == menu.currentScreen());
  TEST_ASSERT_TRUE(PowerMenuItem::kPowerManagement ==
                   menu.selectedPowerMenuItem());
}

// ---- power submenu, battery, forget learned cell ----------------------------

void test_power_menu_up_down_wraps() {
  MenuController menu;
  selectSubmenuItem(&menu, MainMenuItem::kPower, 0);
  TEST_ASSERT_TRUE(MenuScreen::kPowerMenu == menu.currentScreen());
  TEST_ASSERT_TRUE(PowerMenuItem::kBattery == menu.selectedPowerMenuItem());
  menu.onUp();  // wraps to the last item
  TEST_ASSERT_TRUE(PowerMenuItem::kForgetCell == menu.selectedPowerMenuItem());
  menu.onDown();
  TEST_ASSERT_TRUE(PowerMenuItem::kBattery == menu.selectedPowerMenuItem());
}

void test_power_menu_back_returns_to_main_menu_on_power() {
  MenuController menu;
  selectSubmenuItem(&menu, MainMenuItem::kPower, 0);
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
  TEST_ASSERT_TRUE(MainMenuItem::kPower == menu.selectedMainMenuItem());
}

void test_render_power_menu_lists_its_items() {
  MenuController menu;
  selectSubmenuItem(&menu, MainMenuItem::kPower, 1);
  ScreenBuffer screen;
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("== Power ==", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("  Battery", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> Power Management", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("  Forget Learned Cell", screen.line(3));
}

void test_battery_screen_enter_and_back_return_to_power_menu() {
  MenuController menu;
  openPowerMenuItem(&menu, PowerMenuItem::kBattery);
  TEST_ASSERT_TRUE(MenuScreen::kBatteryStatus == menu.currentScreen());
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kPowerMenu == menu.currentScreen());
  menu.onEnter(0, 0, 0);  // back in
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kPowerMenu == menu.currentScreen());
  TEST_ASSERT_TRUE(PowerMenuItem::kBattery == menu.selectedPowerMenuItem());
}

void test_render_battery_screen_shows_the_status_it_was_given() {
  MenuController menu;
  BatteryStatus status;
  status.currentSensePresent = true;
  status.percent = 64;
  status.volts = 3.871f;
  status.milliamps = 112.0f;
  status.averageMilliamps = 104.0f;
  status.minutesLeft = 425;
  status.capacityMah = 1287;
  status.capacityLearned = true;
  status.capacitySamples = 3;
  menu.setBatteryStatus(&status);
  openPowerMenuItem(&menu, PowerMenuItem::kBattery);
  ScreenBuffer screen;
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Battery", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("64%  3.871V", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("Left 7h05m", screen.line(3));

  // The menu shows the status as it is now, not a copy.
  status.percent = 63;
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("63%  3.871V", screen.line(1));
}

void test_render_battery_screen_without_status_shows_an_empty_one() {
  MenuController menu;  // no setBatteryStatus() call
  openPowerMenuItem(&menu, PowerMenuItem::kBattery);
  ScreenBuffer screen;
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Battery", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("No current sensor", screen.line(4));
}

void test_forget_cell_opens_on_cancel() {
  MenuController menu;
  openPowerMenuItem(&menu, PowerMenuItem::kForgetCell);
  TEST_ASSERT_TRUE(MenuScreen::kForgetCellConfirm == menu.currentScreen());
  TEST_ASSERT_TRUE(ForgetCellChoice::kCancel ==
                   menu.selectedForgetCellChoice());
  menu.onEnter(0, 0, 0);  // Cancel
  TEST_ASSERT_TRUE(MenuScreen::kPowerMenu == menu.currentScreen());
  TEST_ASSERT_FALSE(menu.consumeForgetCellConfirmed());
}

void test_forget_cell_confirmed_reports_once() {
  MenuController menu;
  openPowerMenuItem(&menu, PowerMenuItem::kForgetCell);
  menu.onUp();  // -> Forget
  TEST_ASSERT_TRUE(ForgetCellChoice::kForget ==
                   menu.selectedForgetCellChoice());
  menu.onDown();  // wraps back to Cancel
  TEST_ASSERT_TRUE(ForgetCellChoice::kCancel ==
                   menu.selectedForgetCellChoice());
  menu.onDown();  // -> Forget
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kPowerMenu == menu.currentScreen());
  TEST_ASSERT_TRUE(menu.consumeForgetCellConfirmed());
  TEST_ASSERT_FALSE(menu.consumeForgetCellConfirmed());
}

void test_forget_cell_back_cancels() {
  MenuController menu;
  openPowerMenuItem(&menu, PowerMenuItem::kForgetCell);
  menu.onUp();  // -> Forget
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kPowerMenu == menu.currentScreen());
  TEST_ASSERT_FALSE(menu.consumeForgetCellConfirmed());
}

void test_forget_cell_reopens_on_cancel() {
  MenuController menu;
  openPowerMenuItem(&menu, PowerMenuItem::kForgetCell);
  menu.onUp();  // -> Forget
  menu.onBack();
  menu.onEnter(0, 0, 0);  // opens it again
  TEST_ASSERT_TRUE(ForgetCellChoice::kCancel ==
                   menu.selectedForgetCellChoice());
}

void test_render_forget_cell_confirm() {
  MenuController menu;
  openPowerMenuItem(&menu, PowerMenuItem::kForgetCell);
  ScreenBuffer screen;
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Forget Learned Cell", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("  Forget", screen.line(6));
  TEST_ASSERT_EQUAL_STRING("> Cancel", screen.line(7));
  menu.onUp();
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Forget", screen.line(6));
  TEST_ASSERT_EQUAL_STRING("  Cancel", screen.line(7));
}

void test_power_menu_item_labels() {
  TEST_ASSERT_EQUAL_STRING("Battery",
                           powerMenuItemLabel(PowerMenuItem::kBattery));
  TEST_ASSERT_EQUAL_STRING(
      "Power Management", powerMenuItemLabel(PowerMenuItem::kPowerManagement));
  TEST_ASSERT_EQUAL_STRING("Forget Learned Cell",
                           powerMenuItemLabel(PowerMenuItem::kForgetCell));
  TEST_ASSERT_EQUAL_STRING("Unknown",
                           powerMenuItemLabel(PowerMenuItem::kCount));
}

// ---- brightness -------------------------------------------------------------

void test_brightness_up_down_wraps_over_rows() {
  MenuController menu;
  PowerConfig config;
  menu.setPowerConfig(&config);
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness
  TEST_ASSERT_TRUE(MenuScreen::kBrightness == menu.currentScreen());
  TEST_ASSERT_TRUE(BrightnessRow::kScreen == menu.selectedBrightnessRow());

  menu.onDown();
  TEST_ASSERT_TRUE(BrightnessRow::kLed == menu.selectedBrightnessRow());
  menu.onDown();  // wraps
  TEST_ASSERT_TRUE(BrightnessRow::kScreen == menu.selectedBrightnessRow());
  menu.onUp();    // wraps back
  TEST_ASSERT_TRUE(BrightnessRow::kLed == menu.selectedBrightnessRow());
}

void test_brightness_enter_cycles_screen_row() {
  MenuController menu;
  PowerConfig config;
  menu.setPowerConfig(&config);
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness, row 0 (screen)

  TEST_ASSERT_EQUAL(80, config.screenBrightnessPercent);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_EQUAL(90, config.screenBrightnessPercent);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_EQUAL(100, config.screenBrightnessPercent);
  menu.onEnter(0, 0, 0);  // wraps
  TEST_ASSERT_EQUAL(10, config.screenBrightnessPercent);
  TEST_ASSERT_TRUE(menu.consumePowerConfigChanged());
  TEST_ASSERT_FALSE(menu.consumePowerConfigChanged());
  TEST_ASSERT_EQUAL(10, config.ledBrightnessPercent);
}

void test_brightness_enter_cycles_led_row() {
  MenuController menu;
  PowerConfig config;
  menu.setPowerConfig(&config);
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness
  menu.onDown();          // row 1: LED

  TEST_ASSERT_EQUAL(10, config.ledBrightnessPercent);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_EQUAL(20, config.ledBrightnessPercent);
  TEST_ASSERT_TRUE(menu.consumePowerConfigChanged());
  TEST_ASSERT_EQUAL(80, config.screenBrightnessPercent);
}

void test_brightness_right_and_left_step_screen_row_by_ten() {
  MenuController menu;
  PowerConfig config;
  menu.setPowerConfig(&config);
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness, row 0 (screen)

  menu.onRight();
  TEST_ASSERT_EQUAL(90, config.screenBrightnessPercent);
  TEST_ASSERT_TRUE(menu.consumePowerConfigChanged());
  menu.onLeft();
  menu.onLeft();
  TEST_ASSERT_EQUAL(70, config.screenBrightnessPercent);
  TEST_ASSERT_TRUE(menu.consumePowerConfigChanged());
  TEST_ASSERT_EQUAL(10, config.ledBrightnessPercent);
}

void test_brightness_right_and_left_step_led_row_by_ten() {
  MenuController menu;
  PowerConfig config;
  menu.setPowerConfig(&config);
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness
  menu.onDown();          // row 1: LED

  menu.onRight();
  menu.onRight();
  TEST_ASSERT_EQUAL(30, config.ledBrightnessPercent);
  menu.onLeft();
  TEST_ASSERT_EQUAL(20, config.ledBrightnessPercent);
  TEST_ASSERT_TRUE(menu.consumePowerConfigChanged());
  TEST_ASSERT_EQUAL(80, config.screenBrightnessPercent);
}

void test_brightness_left_right_stop_at_ends_without_a_change() {
  MenuController menu;
  PowerConfig config;
  config.screenBrightnessPercent = 100;
  config.ledBrightnessPercent = 10;
  menu.setPowerConfig(&config);
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness, row 0 (screen)

  menu.onRight();  // already at 100%: no wrap, no save
  TEST_ASSERT_EQUAL(100, config.screenBrightnessPercent);
  TEST_ASSERT_FALSE(menu.consumePowerConfigChanged());

  menu.onDown();  // row 1: LED
  menu.onLeft();  // already at 10%: no wrap, no save
  TEST_ASSERT_EQUAL(10, config.ledBrightnessPercent);
  TEST_ASSERT_FALSE(menu.consumePowerConfigChanged());
}

void test_left_right_do_nothing_outside_brightness() {
  MenuController menu;
  PowerConfig config;
  menu.setPowerConfig(&config);
  openMenu(&menu);
  menu.onRight();
  menu.onLeft();
  TEST_ASSERT_TRUE(MainMenuItem::kSwitchDroid == menu.selectedMainMenuItem());

  openPowerMenuItem(&menu, PowerMenuItem::kPowerManagement);
  menu.onRight();
  TEST_ASSERT_TRUE(PowerConfigRow::kOffTimeout ==
                   menu.selectedPowerConfigRow());
  TEST_ASSERT_EQUAL(80, config.screenBrightnessPercent);
  TEST_ASSERT_EQUAL(10, config.ledBrightnessPercent);
  TEST_ASSERT_FALSE(menu.consumePowerConfigChanged());
}

void test_brightness_left_right_without_config_is_noop() {
  MenuController menu;  // no setPowerConfig() call
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness
  menu.onRight();         // should not crash
  menu.onLeft();
  TEST_ASSERT_FALSE(menu.consumePowerConfigChanged());
}

void test_stick_push_right_and_left_step_brightness() {
  MenuController menu;
  PowerConfig config;
  menu.setPowerConfig(&config);
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness, row 0 (screen)

  // Negative X is physically right.
  TEST_ASSERT_TRUE(menu.tick(0, 0, -75, 0));
  TEST_ASSERT_EQUAL(90, config.screenBrightnessPercent);
  TEST_ASSERT_FALSE(menu.tick(0, 0, -75, 0));  // still held: one step only
  TEST_ASSERT_EQUAL(90, config.screenBrightnessPercent);
  menu.tick(0, 0, 0, 0);  // back to center: rearms
  TEST_ASSERT_TRUE(menu.tick(0, 0, 75, 0));  // physically left
  TEST_ASSERT_EQUAL(80, config.screenBrightnessPercent);
  TEST_ASSERT_TRUE(BrightnessRow::kScreen == menu.selectedBrightnessRow());
}

void test_brightness_reentering_starts_at_first_row() {
  MenuController menu;
  PowerConfig config;
  menu.setPowerConfig(&config);
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness
  menu.onDown();          // row 1: LED
  menu.onBack();
  menu.onEnter(0, 0, 0);  // back into kBrightness
  TEST_ASSERT_TRUE(BrightnessRow::kScreen == menu.selectedBrightnessRow());
}

void test_brightness_enter_without_config_is_noop() {
  MenuController menu;  // no setPowerConfig() call
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness
  menu.onEnter(0, 0, 0);  // should not crash
  TEST_ASSERT_FALSE(menu.consumePowerConfigChanged());
}

void test_brightness_back_returns_to_display_menu() {
  MenuController menu;
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kDisplayMenu == menu.currentScreen());
}

// ---- stick deadzone ---------------------------------------------------------

void test_enter_stick_deadzone_from_main_menu() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickDeadzone);
  TEST_ASSERT_TRUE(MenuScreen::kStickDeadzone == menu.currentScreen());
}

void test_stick_deadzone_defaults_to_three_percent() {
  MenuController menu;
  TEST_ASSERT_EQUAL_INT(3, menu.stickDeadzonePercent());
}

void test_stick_deadzone_up_increases_and_wraps() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickDeadzone);
  TEST_ASSERT_EQUAL_INT(3, menu.stickDeadzonePercent());
  menu.onUp();
  TEST_ASSERT_EQUAL_INT(5, menu.stickDeadzonePercent());
  // Presets are {0, 3, 5, 8, 12, 15, 20} -- 5 more ups from 5 reaches 20,
  // the last one, and one more wraps back to 0.
  menu.onUp();
  menu.onUp();
  menu.onUp();
  menu.onUp();
  menu.onUp();
  TEST_ASSERT_EQUAL_INT(0, menu.stickDeadzonePercent());  // wraps
}

void test_stick_deadzone_down_decreases_and_wraps() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickDeadzone);
  menu.onDown();
  TEST_ASSERT_EQUAL_INT(0, menu.stickDeadzonePercent());
  menu.onDown();
  TEST_ASSERT_EQUAL_INT(20, menu.stickDeadzonePercent());  // wraps
}

void test_stick_deadzone_changed_is_edge_triggered() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickDeadzone);
  TEST_ASSERT_FALSE(menu.consumeStickDeadzoneChanged());  // nothing yet

  menu.onUp();
  TEST_ASSERT_TRUE(menu.consumeStickDeadzoneChanged());
  TEST_ASSERT_FALSE(menu.consumeStickDeadzoneChanged());  // consumed once
}

void test_stick_deadzone_back_returns_to_calibration_menu() {
  MenuController menu;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickDeadzone);
  menu.onUp();
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kCalibrationMenu == menu.currentScreen());
}

void test_render_stick_deadzone_shows_current_value() {
  MenuController menu;
  ScreenBuffer screen;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickDeadzone);
  menu.onUp();  // 3 -> 5
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Stick Deadzone", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("5%", screen.line(1));
}

// ---- current droid name --------------------------------------------------------

void test_current_droid_name_defaults_to_none() {
  MenuController menu;
  TEST_ASSERT_EQUAL_STRING("(none)", menu.currentDroidName());
}

void test_current_droid_name_set_on_successful_switch() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  menu.onEnter(0, 0, 0);  // select R2-D2, switch succeeds

  TEST_ASSERT_EQUAL_STRING("R2-D2", menu.currentDroidName());
}

void test_current_droid_name_unchanged_on_failed_switch() {
  MenuController menu;  // no transport set -> switch fails
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);

  TEST_ASSERT_EQUAL_STRING("(none)", menu.currentDroidName());
}

void test_set_current_droid_name_seeds_it_directly() {
  MenuController menu;  // simulates SnipsController.ino restoring a
                        // persisted selection at boot, before any switch
  menu.setCurrentDroidName("BB-8");
  TEST_ASSERT_EQUAL_STRING("BB-8", menu.currentDroidName());
}


// ---- labels ------------------------------------------------------------------

void test_main_menu_item_labels() {
  TEST_ASSERT_EQUAL_STRING("Switch Droid",
                           mainMenuItemLabel(MainMenuItem::kSwitchDroid));
  TEST_ASSERT_EQUAL_STRING("Manage Droids",
                           mainMenuItemLabel(MainMenuItem::kManageDroids));
  TEST_ASSERT_EQUAL_STRING("Device Info",
                           mainMenuItemLabel(MainMenuItem::kDeviceInfo));
  TEST_ASSERT_EQUAL_STRING("Diagnostics",
                           mainMenuItemLabel(MainMenuItem::kDiagnostics));
  TEST_ASSERT_EQUAL_STRING("Power", mainMenuItemLabel(MainMenuItem::kPower));
  TEST_ASSERT_EQUAL_STRING("Display", mainMenuItemLabel(MainMenuItem::kDisplay));
  TEST_ASSERT_EQUAL_STRING("Calibration",
                           mainMenuItemLabel(MainMenuItem::kCalibration));
  TEST_ASSERT_EQUAL_STRING("Tests", mainMenuItemLabel(MainMenuItem::kTests));
  TEST_ASSERT_EQUAL_STRING("Factory Reset",
                           mainMenuItemLabel(MainMenuItem::kFactoryReset));
  TEST_ASSERT_EQUAL_STRING("Unknown",
                           mainMenuItemLabel(MainMenuItem::kCount));
}

void test_submenu_item_labels() {
  TEST_ASSERT_EQUAL_STRING("Brightness",
                           displayMenuItemLabel(DisplayMenuItem::kBrightness));
  TEST_ASSERT_EQUAL_STRING(
      "Configuration", displayMenuItemLabel(DisplayMenuItem::kConfiguration));
  TEST_ASSERT_EQUAL_STRING(
      "Stick Calibration",
      calibrationMenuItemLabel(CalibrationMenuItem::kStickCalibration));
  TEST_ASSERT_EQUAL_STRING(
      "Stick Deadzone",
      calibrationMenuItemLabel(CalibrationMenuItem::kStickDeadzone));
  TEST_ASSERT_EQUAL_STRING(
      "Trigger Calibration",
      calibrationMenuItemLabel(CalibrationMenuItem::kTriggerCalibration));
  TEST_ASSERT_EQUAL_STRING("Button Test",
                           testsMenuItemLabel(TestsMenuItem::kButtonTest));
  TEST_ASSERT_EQUAL_STRING("Unknown",
                           displayMenuItemLabel(DisplayMenuItem::kCount));
  TEST_ASSERT_EQUAL_STRING(
      "Unknown", calibrationMenuItemLabel(CalibrationMenuItem::kCount));
  TEST_ASSERT_EQUAL_STRING("Unknown",
                           testsMenuItemLabel(TestsMenuItem::kCount));
}

// ---- rendering ----------------------------------------------------------------

void test_render_inactive_leaves_screen_blank() {
  MenuController menu;
  ScreenBuffer screen;
  screen.setLine(0, "stale content");
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("", screen.line(0));
}

void test_render_main_menu_marks_selected_item() {
  MenuController menu;
  ScreenBuffer screen;
  openMenu(&menu);
  menu.onDown();  // select Manage Droids
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("  Switch Droid", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> Manage Droids", screen.line(2));
}

void test_render_main_menu_scrolls_so_last_item_is_visible() {
  // Regression test: MainMenuItem::kCount (11) + the title line exceeds
  // ScreenBuffer::kMaxLines (8), so without scrolling the last item
  // (Factory Reset) would silently never be drawn at all (setLine()
  // ignores out-of-range indices rather than failing loudly).
  MenuController menu;
  ScreenBuffer screen;
  selectMainMenuItem(&menu, MainMenuItem::kFactoryReset);
  renderMenuScreen(menu, &screen);

  bool found = false;
  for (size_t i = 0; i < ScreenBuffer::kMaxLines; ++i) {
    if (std::strcmp(screen.line(i), "> Factory Reset") == 0) {
      found = true;
      break;
    }
  }
  TEST_ASSERT_TRUE(found);
}

void test_render_main_menu_still_shows_first_item_when_scrolled_to_top() {
  MenuController menu;
  ScreenBuffer screen;
  openMenu(&menu);  // selection starts at the first item
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Switch Droid", screen.line(1));
}

void test_render_trigger_calibration_step_text() {
  MenuController menu;
  ScreenBuffer screen;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kTriggerCalibration);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Release trigger,", screen.line(1));

  menu.onEnter(50, 0, 0);  // advance to the full-pull step
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Pull fully,", screen.line(1));
}

void test_render_stick_calibration_awaiting_center_step_text() {
  MenuController menu;
  ScreenBuffer screen;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Center stick,", screen.line(1));
}

void test_render_stick_calibration_rolling_step_text() {
  MenuController menu;
  ScreenBuffer screen;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  menu.onEnter(0, 2000, 2100);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Rotate stick all the", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("way around 3 times,", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("return to center,", screen.line(3));
  // Nothing rolled yet -- range requirement not met.
  TEST_ASSERT_EQUAL_STRING("0 of 4 sides done", screen.line(4));
}

void test_render_stick_calibration_rolling_step_shows_partial_progress() {
  MenuController menu;
  ScreenBuffer screen;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  menu.onEnter(0, 2000, 2100);
  menu.tick(1500, 2600, 0, 0);  // X-min and Y-max
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("2 of 4 sides done", screen.line(4));
}

void test_render_stick_calibration_rolling_step_shows_done_once_enough_range() {
  MenuController menu;
  ScreenBuffer screen;
  openCalibrationMenuItem(&menu, CalibrationMenuItem::kStickCalibration);
  menu.onEnter(0, 2000, 2100);
  menu.tick(1500, 2600, 0, 0);
  menu.tick(2500, 1700, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("then press Macro1", screen.line(4));
}

void test_render_device_info() {
  MenuController menu;
  ScreenBuffer screen;
  selectMainMenuItem(&menu, MainMenuItem::kDeviceInfo);
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Device Info", screen.line(0));
  // Default before SnipsController.ino ever calls setDeviceSerialLow().
  TEST_ASSERT_EQUAL_STRING("XBee SL: (unknown)", screen.line(1));
  // The semver from firmware_version.h. The native build never defines
  // FIRMWARE_DIRTY (scripts/firmware_version.py only runs for esp32s3), so
  // there's no "-dev" suffix here.
  TEST_ASSERT_EQUAL_STRING("MAC: (unknown)", screen.line(2));
  const std::string expected = std::string("FW: ") + FIRMWARE_SEMVER;
  TEST_ASSERT_EQUAL_STRING(expected.c_str(), screen.line(3));
  TEST_ASSERT_EQUAL_STRING("", screen.line(4));
}

void test_device_serial_low_defaults_then_reflects_what_was_set() {
  MenuController menu;
  ScreenBuffer screen;
  TEST_ASSERT_EQUAL_STRING("(unknown)", menu.deviceSerialLow());

  menu.setDeviceSerialLow("41A7B3C2");
  TEST_ASSERT_EQUAL_STRING("41A7B3C2", menu.deviceSerialLow());

  selectMainMenuItem(&menu, MainMenuItem::kDeviceInfo);
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  // Label and value on one line.
  TEST_ASSERT_EQUAL_STRING("XBee SL: 41A7B3C2", screen.line(1));
}

void test_render_factory_reset_confirm() {
  MenuController menu;
  ScreenBuffer screen;
  selectMainMenuItem(&menu, MainMenuItem::kFactoryReset);
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Factory Reset", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("This will factory", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("reset this device.", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("Are you sure you", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("want to do this?", screen.line(4));
  // Opens on Cancel.
  TEST_ASSERT_EQUAL_STRING("  Reset", screen.line(6));
  TEST_ASSERT_EQUAL_STRING("> Cancel", screen.line(7));

  menu.onUp();  // -> Reset
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Reset", screen.line(6));
  TEST_ASSERT_EQUAL_STRING("  Cancel", screen.line(7));
}

void test_render_submenus() {
  MenuController menu;
  ScreenBuffer screen;
  selectSubmenuItem(&menu, MainMenuItem::kDisplay, 1);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("== Display ==", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("  Brightness", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> Configuration", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("", screen.line(3));

  MenuController calibration;
  selectSubmenuItem(&calibration, MainMenuItem::kCalibration, 0);
  renderMenuScreen(calibration, &screen);
  TEST_ASSERT_EQUAL_STRING("== Calibration ==", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("> Stick Calibration", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("  Stick Deadzone", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("  Trigger Calibration", screen.line(3));

  MenuController tests;
  selectSubmenuItem(&tests, MainMenuItem::kTests, 3);
  renderMenuScreen(tests, &screen);
  TEST_ASSERT_EQUAL_STRING("== Tests ==", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("  Button Test", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> Motion Test", screen.line(4));
}

void test_render_display_config_shows_layouts_selection_and_current() {
  MenuController menu;
  StatusLayout layout = StatusLayout::kStatusBars;
  menu.setStatusLayout(&layout);
  ScreenBuffer screen;
  openDisplayMenuItem(&menu, DisplayMenuItem::kConfiguration);  // -> kDisplayConfig
  menu.onDown();
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Display Config", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("  Status bars *", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> Throttle first", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("  Side gauges", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("  Snips logo", screen.line(4));
  TEST_ASSERT_EQUAL_STRING("Enter: use layout", screen.line(6));
}

void test_render_display_config_without_layout_marks_none_current() {
  MenuController menu;  // no setStatusLayout() call
  ScreenBuffer screen;
  openDisplayMenuItem(&menu, DisplayMenuItem::kConfiguration);  // -> kDisplayConfig
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Status bars", screen.line(1));
}

// ---- current droid ----------------------------------------------------------

void test_has_current_droid_false_until_a_name_is_set() {
  MenuController menu;
  TEST_ASSERT_FALSE(menu.hasCurrentDroid());
  menu.setCurrentDroidName("R2-D2");
  TEST_ASSERT_TRUE(menu.hasCurrentDroid());
}

void test_render_power_config_shows_rows_and_selection() {
  MenuController menu;
  PowerConfig config;
  config.offTimeoutSec = PowerConfigOptions::kNever;
  config.xbeeSleepTimeoutSec = 30;
  config.autoPoweroffTimeoutSec = 300;
  menu.setPowerConfig(&config);
  ScreenBuffer screen;
  openPowerMenuItem(&menu, PowerMenuItem::kPowerManagement);
  menu.onDown();          // select row 1 (XBee sleep)
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Power Management", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("  OLED Off: Never", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> XBee sleep: 30s", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("  Auto off: 5m", screen.line(3));
  // No dim row (the dim stage was removed), no Mode row; LED brightness
  // is on the Brightness screen.
  TEST_ASSERT_EQUAL_STRING("", screen.line(4));
}

void test_render_power_config_without_config_shows_defaults() {
  MenuController menu;  // no setPowerConfig() call
  ScreenBuffer screen;
  openPowerMenuItem(&menu, PowerMenuItem::kPowerManagement);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> OLED Off: Never", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("  XBee sleep: Never", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("  Auto off: 5m", screen.line(3));
}

void test_render_brightness_shows_rows_and_selection() {
  MenuController menu;
  PowerConfig config;
  config.screenBrightnessPercent = 50;
  config.ledBrightnessPercent = 100;
  menu.setPowerConfig(&config);
  ScreenBuffer screen;
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness
  menu.onDown();          // select the LED row
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Brightness", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("  Screen: 50%", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> LED: 100%", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("Left/Right: change", screen.line(4));
}

void test_render_brightness_without_config_shows_defaults() {
  MenuController menu;  // no setPowerConfig() call
  ScreenBuffer screen;
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Screen: 80%", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("  LED: 10%", screen.line(2));
}

void test_render_brightness_shows_sanitized_levels() {
  MenuController menu;
  PowerConfig config;
  config.screenBrightnessPercent = 999;
  config.ledBrightnessPercent = 34;
  menu.setPowerConfig(&config);
  ScreenBuffer screen;
  openDisplayMenuItem(&menu, DisplayMenuItem::kBrightness);  // -> kBrightness
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Screen: 100%", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("  LED: 30%", screen.line(2));
}

void test_render_switch_droid_list_empty() {
  MenuController menu;
  ScreenBuffer screen;
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("No droids saved", screen.line(1));
}

void test_render_switch_droid_list_marks_selected() {
  MenuController menu;
  ScreenBuffer screen;
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  menu.onDown();
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("  R2-D2", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> BB-8", screen.line(2));
}

void test_render_switch_droid_result() {
  MenuController menu;
  ScreenBuffer screen;
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  menu.onEnter(0, 0, 0);  // select R2-D2, attempt switch
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Radio not fitted", screen.line(1));
}

void test_render_manage_droids_list_shows_add_new() {
  MenuController menu;
  ScreenBuffer screen;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> + Add New", screen.line(1));
}

void test_render_manage_droids_enter_name_shows_highlight() {
  MenuController menu;
  ScreenBuffer screen;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  menu.onEnter(0, 0, 0);  // -> enter name
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("[ ]", screen.line(1));

  menu.onDown();  // space -> 'A'
  menu.onEnter(0, 0, 0);  // commit 'A', highlight resets to space
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("A[ ]", screen.line(1));
}

// There's no DONE position to scroll to any more: Up from the space wraps
// to the dash, and the screen says which buttons add, delete and finish.
void test_render_manage_droids_enter_name_shows_dash_and_hints() {
  MenuController menu;
  ScreenBuffer screen;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  menu.onEnter(0, 0, 0);  // -> enter name
  menu.onUp();            // space -> wraps to '-'
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Add Droid: Name", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("[-]", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("Up/Down: letter", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("Click: add letter", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("Stick left: delete", screen.line(4));
  TEST_ASSERT_EQUAL_STRING("Macro1: done", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("Back: cancel", screen.line(6));
}

void test_render_manage_droids_enter_pan_id() {
  MenuController menu;
  ScreenBuffer screen;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  menu.onEnter(0, 0, 0);  // -> enter name
  menu.onDown();          // space -> 'A' (an empty name is refused)
  menu.onEnter(0, 0, 0);
  menu.onDone();          // finish name -> connection
  menu.onEnter(0, 0, 0);  // XBee -> enter PAN ID
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Add Droid: PAN ID", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("[0]", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("Macro1: done", screen.line(5));

  menu.onUp();  // '0' -> wraps to 'F' (no dash in the hex set)
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("[F]", screen.line(1));
}

void test_render_switch_droid_result_variants() {
  MenuController menu;
  ScreenBuffer screen;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);  // -> kSwitchDroidList
  menu.onEnter(0, 0, 0);  // succeeds (FakeTransport always succeeds)
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Success!", screen.line(1));
}

void test_render_manage_droids_delete_confirm_shows_name() {
  MenuController menu;
  ScreenBuffer screen;
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> kManageDroidsList
  menu.onEnter(0, 0, 0);  // select R2-D2 -> options
  menu.onUp();            // -> Delete
  menu.onEnter(0, 0, 0);  // -> delete confirm
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Delete Droid?", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("R2-D2", screen.line(1));
}

// ---- Stick / Trigger / Motion Test ---------------------------------------

namespace {
ImuSample sampleWithYawRate(float zDps) {
  ImuSample s;
  s.accelG[2] = 1.0f;
  s.gyroDps[2] = zDps;
  return s;
}
}  // namespace

void test_input_test_labels() {
  TEST_ASSERT_EQUAL_STRING("Stick Test",
                           testsMenuItemLabel(TestsMenuItem::kStickTest));
  TEST_ASSERT_EQUAL_STRING("Trigger Test",
                           testsMenuItemLabel(TestsMenuItem::kTriggerTest));
  TEST_ASSERT_EQUAL_STRING("Motion Test",
                           testsMenuItemLabel(TestsMenuItem::kMotionTest));
}

void test_only_the_input_test_screens_are_live() {
  TEST_ASSERT_TRUE(isLiveMenuScreen(MenuScreen::kStickTest));
  TEST_ASSERT_TRUE(isLiveMenuScreen(MenuScreen::kTriggerTest));
  TEST_ASSERT_TRUE(isLiveMenuScreen(MenuScreen::kMotionTest));
  TEST_ASSERT_TRUE(isLiveMenuScreen(MenuScreen::kBatteryStatus));
  TEST_ASSERT_TRUE(isLiveMenuScreen(MenuScreen::kDiagnostics));
  TEST_ASSERT_FALSE(isLiveMenuScreen(MenuScreen::kButtonTest));
  TEST_ASSERT_FALSE(isLiveMenuScreen(MenuScreen::kPowerConfig));
  TEST_ASSERT_FALSE(isLiveMenuScreen(MenuScreen::kMainMenu));
  TEST_ASSERT_FALSE(isLiveMenuScreen(MenuScreen::kInactive));
}

void test_input_test_screens_open_and_back_out() {
  const TestsMenuItem items[] = {TestsMenuItem::kStickTest,
                                 TestsMenuItem::kTriggerTest,
                                 TestsMenuItem::kMotionTest};
  const MenuScreen screens[] = {MenuScreen::kStickTest,
                                MenuScreen::kTriggerTest,
                                MenuScreen::kMotionTest};
  for (int i = 0; i < 3; ++i) {
    MenuController menu;
    openTestsMenuItem(&menu, items[i]);
    TEST_ASSERT_TRUE(screens[i] == menu.currentScreen());
    menu.onEnter(0, 0, 0);  // Enter doesn't leave
    TEST_ASSERT_TRUE(screens[i] == menu.currentScreen());
    menu.onBack();  // back to the Tests submenu, on the same item
    TEST_ASSERT_TRUE(MenuScreen::kTestsMenu == menu.currentScreen());
    TEST_ASSERT_TRUE(items[i] == menu.selectedTestsMenuItem());
  }
}

void test_tick_records_stick_reading() {
  MenuController menu;
  menu.tick(1000, 3000, 12, -34);
  TEST_ASSERT_EQUAL_INT(1000, menu.stickTestReading().rawX);
  TEST_ASSERT_EQUAL_INT(3000, menu.stickTestReading().rawY);
  TEST_ASSERT_EQUAL_INT(12, menu.stickTestReading().xPercent);
  TEST_ASSERT_EQUAL_INT(-34, menu.stickTestReading().yPercent);
}

void test_stick_does_not_navigate_on_stick_test() {
  MenuController menu;
  openTestsMenuItem(&menu, TestsMenuItem::kStickTest);
  TEST_ASSERT_FALSE(menu.tick(0, 0, 0, 90));
  TEST_ASSERT_FALSE(menu.tick(0, 0, 90, 0));
  TEST_ASSERT_TRUE(MenuScreen::kStickTest == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(90, menu.stickTestReading().xPercent);
}

void test_trigger_reading_is_recorded() {
  MenuController menu;
  menu.updateTriggerReading(2345, 63);
  TEST_ASSERT_EQUAL_INT(2345, menu.triggerTestReading().raw);
  TEST_ASSERT_EQUAL_INT(63, menu.triggerTestReading().percent);
}

void test_imu_samples_tracked_only_on_motion_test() {
  MenuController menu;
  menu.onImuSample(sampleWithYawRate(0.0f), 0);
  TEST_ASSERT_FALSE(menu.motionTest().hasSample());
  openTestsMenuItem(&menu, TestsMenuItem::kMotionTest);
  menu.onImuSample(sampleWithYawRate(90.0f), 1000);
  TEST_ASSERT_TRUE(menu.motionTest().hasSample());
}

void test_entering_and_enter_on_motion_test_reset_it() {
  MenuController menu;
  openTestsMenuItem(&menu, TestsMenuItem::kMotionTest);
  menu.onImuSample(sampleWithYawRate(90.0f), 0);
  menu.onImuSample(sampleWithYawRate(90.0f), 100);
  TEST_ASSERT_TRUE(menu.motionTest().yawDeg() > 8.0f);
  menu.onEnter(0, 0, 0);  // Click = reset
  TEST_ASSERT_FALSE(menu.motionTest().hasSample());
  TEST_ASSERT_EQUAL_FLOAT(0.0f, menu.motionTest().yawDeg());

  menu.onImuSample(sampleWithYawRate(90.0f), 200);
  menu.onImuSample(sampleWithYawRate(90.0f), 300);
  menu.onBack();
  menu.onEnter(0, 0, 0);  // reopen Motion Test
  TEST_ASSERT_TRUE(MenuScreen::kMotionTest == menu.currentScreen());
  TEST_ASSERT_FALSE(menu.motionTest().hasSample());
}

void test_render_input_test_screens_from_menu() {
  MenuController menu;
  ScreenBuffer screen;
  openTestsMenuItem(&menu, TestsMenuItem::kStickTest);
  menu.tick(1234, 2048, -45, 12);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Stick Test", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("X  -45%  raw 1234", screen.line(1));

  menu.onBack();
  menu.onDown();
  menu.onEnter(0, 0, 0);
  menu.updateTriggerReading(2345, 63);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Trigger Test", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("Pull  63%", screen.line(1));

  menu.onBack();
  menu.onDown();
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Motion Test", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("Waiting for data...", screen.line(1));
}

// ---- droid encryption --------------------------------------------------

namespace {

// Opens Manage Droids and walks the add flow to the encryption choice for
// a droid named "A" with PAN ID "1".
void addDroidUpToEncryption(MenuController *menu) {
  selectMainMenuItem(menu, MainMenuItem::kManageDroids);
  menu->onEnter(0, 0, 0);  // -> list
  menu->onEnter(0, 0, 0);  // "+ Add New" -> name
  menu->onDown();          // space -> 'A'
  menu->onEnter(0, 0, 0);
  menu->onDone();          // -> connection
  menu->onEnter(0, 0, 0);  // XBee -> PAN ID
  menu->onDown();          // '0' -> '1'
  menu->onEnter(0, 0, 0);
  menu->onDone();          // -> encryption choice
}

// Types text into the current link key entry (which starts on space after
// each commit, like a droid name), then finishes it.
void typeKey(MenuController *menu, const char *text) {
  const char *charset = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
  for (const char *c = text; *c; ++c) {
    const int steps = static_cast<int>(std::strchr(charset, *c) - charset);
    for (int i = 0; i < steps; ++i) menu->onDown();
    menu->onEnter(0, 0, 0);
  }
  menu->onDone();
}

// Manage Droids -> the first saved droid's options screen.
void openFirstDroidOptions(MenuController *menu) {
  selectMainMenuItem(menu, MainMenuItem::kManageDroids);
  menu->onEnter(0, 0, 0);  // -> list
  menu->onEnter(0, 0, 0);  // -> options
}

// Opens the first droid's options and moves down to `row`.
void openFirstDroidOption(MenuController *menu, DroidOptionsRow row) {
  openFirstDroidOptions(menu);
  for (int i = 0; i < static_cast<int>(row); ++i) menu->onDown();
}

}  // namespace

void test_add_droid_with_encryption_saves_key() {
  MenuController menu;
  addDroidUpToEncryption(&menu);
  menu.onDown();  // Off -> On
  TEST_ASSERT_TRUE(menu.encryptionChoiceOn());
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterLinkKey ==
                   menu.currentScreen());
  TEST_ASSERT_FALSE(menu.editingDroid());
  typeKey(&menu, "R2D2");
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(1, menu.droidStore().count());
  TEST_ASSERT_TRUE(menu.droidStore().at(0).encrypted);
  // Typed as text, stored as one hex byte per character.
  TEST_ASSERT_EQUAL_STRING("52324432", menu.droidStore().at(0).linkKey);
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());
}

void test_encryption_choice_up_toggles_and_back_cancels() {
  MenuController menu;
  addDroidUpToEncryption(&menu);
  menu.onUp();
  TEST_ASSERT_TRUE(menu.encryptionChoiceOn());
  menu.onUp();
  TEST_ASSERT_FALSE(menu.encryptionChoiceOn());
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
}

void test_add_key_entry_back_cancels_the_add() {
  MenuController menu;
  addDroidUpToEncryption(&menu);
  menu.onDown();
  menu.onEnter(0, 0, 0);  // -> key entry
  menu.onDown();          // space -> 'A'
  menu.onEnter(0, 0, 0);
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());
}

void test_empty_or_blank_key_restarts_entry() {
  MenuController menu;
  addDroidUpToEncryption(&menu);
  menu.onDown();
  menu.onEnter(0, 0, 0);  // -> key entry
  typeKey(&menu, "");     // nothing typed
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterLinkKey ==
                   menu.currentScreen());
  TEST_ASSERT_FALSE(menu.linkKeyEntry().done());
  typeKey(&menu, "  ");   // only spaces: empty once trimmed
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterLinkKey ==
                   menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(0, menu.linkKeyEntry().length());
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
}

// Digits are typed as characters, so "00" is a real key (hex 3030), not
// the all-zero public key.
void test_digit_text_key_is_accepted() {
  MenuController menu;
  addDroidUpToEncryption(&menu);
  menu.onDown();
  menu.onEnter(0, 0, 0);
  typeKey(&menu, "00");
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("3030", menu.droidStore().at(0).linkKey);
}

void test_trailing_spaces_are_dropped_from_a_typed_key() {
  MenuController menu;
  addDroidUpToEncryption(&menu);
  menu.onDown();
  menu.onEnter(0, 0, 0);
  typeKey(&menu, "R2 ");
  TEST_ASSERT_EQUAL_STRING("5232", menu.droidStore().at(0).linkKey);
}

// 16 characters fill the 128-bit key; the entry takes no more.
// Droid names like "R2-D2" have a dash in them.
void test_add_droid_name_with_dash() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);    // -> list
  menu.onEnter(0, 0, 0);    // "+ Add New" -> name
  typeKey(&menu, "R2-D2");  // finishes the name -> connection
  menu.onEnter(0, 0, 0);    // XBee -> PAN ID
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterPanId ==
                   menu.currentScreen());
  menu.onDown();            // '0' -> '1'
  menu.onEnter(0, 0, 0);
  menu.onDone();            // -> encryption choice
  menu.onEnter(0, 0, 0);    // Off -> saved
  TEST_ASSERT_EQUAL_STRING("R2-D2", menu.droidStore().at(0).name);
}

void test_link_key_with_dash_is_saved() {
  MenuController menu;
  addDroidUpToEncryption(&menu);
  menu.onDown();
  menu.onEnter(0, 0, 0);  // -> key entry
  typeKey(&menu, "R2-D2");
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("52322D4432", menu.droidStore().at(0).linkKey);
}

// Enter only ever adds the highlighted character; finishing is onDone()
// (Macro1). Up from the space used to land on DONE, so Up + Enter
// finished the field; now it types a dash.
void test_enter_adds_a_character_and_never_finishes() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> list
  menu.onEnter(0, 0, 0);  // -> name
  menu.onUp();            // space -> '-'
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterName ==
                   menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("-", menu.nameEntry().text());
  TEST_ASSERT_FALSE(menu.nameEntry().done());
}

void test_stick_left_deletes_last_character_on_entry_screens() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> list
  menu.onEnter(0, 0, 0);  // -> name
  menu.onDown();          // space -> 'A'
  menu.onEnter(0, 0, 0);
  menu.onDown();          // space -> 'A'
  menu.onEnter(0, 0, 0);
  // Positive X is physically left (see tick()).
  TEST_ASSERT_TRUE(menu.tick(0, 0, 100, 0));
  TEST_ASSERT_EQUAL_STRING("A", menu.nameEntry().text());
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterName ==
                   menu.currentScreen());
  menu.tick(0, 0, 0, 0);  // re-arm
  menu.onRight();         // Right does nothing here
  TEST_ASSERT_EQUAL_STRING("A", menu.nameEntry().text());
  menu.onLeft();
  menu.onLeft();          // nothing left to delete: stays on the screen
  TEST_ASSERT_EQUAL_STRING("", menu.nameEntry().text());
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterName ==
                   menu.currentScreen());

  menu.onEnter(0, 0, 0);  // ' ' (an empty name is refused)
  menu.onDone();          // -> connection
  menu.onEnter(0, 0, 0);  // XBee -> PAN ID
  menu.onEnter(0, 0, 0);  // '0'
  menu.onDown();          // '0' -> '1'
  menu.onEnter(0, 0, 0);
  menu.onLeft();
  TEST_ASSERT_EQUAL_STRING("0", menu.panIdEntry().text());

  menu.onDone();          // -> encryption choice
  menu.onDown();          // Off -> On
  menu.onEnter(0, 0, 0);  // -> key entry
  menu.onDown();          // space -> 'A'
  menu.onEnter(0, 0, 0);
  menu.onLeft();
  TEST_ASSERT_EQUAL_INT(0, menu.linkKeyEntry().length());
}

void test_done_is_ignored_outside_text_entry() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> list
  menu.onDone();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  menu.onLeft();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
}

void test_key_entry_takes_16_characters() {
  MenuController menu;
  addDroidUpToEncryption(&menu);
  menu.onDown();
  menu.onEnter(0, 0, 0);
  for (int i = 0; i < 16; ++i) {
    menu.onDown();  // space -> 'A'
    menu.onEnter(0, 0, 0);
  }
  menu.onDown();          // a 17th 'A'...
  menu.onEnter(0, 0, 0);  // ...is refused: the entry is full
  TEST_ASSERT_EQUAL_INT(16, menu.linkKeyEntry().length());
  menu.onDone();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("41414141414141414141414141414141",
                           menu.droidStore().at(0).linkKey);
}

void test_droid_options_rows_wrap() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  openFirstDroidOptions(&menu);
  TEST_ASSERT_TRUE(DroidOptionsRow::kRename == menu.selectedDroidOptionsRow());
  menu.onDown();
  TEST_ASSERT_TRUE(DroidOptionsRow::kConnection ==
                   menu.selectedDroidOptionsRow());
  menu.onDown();
  TEST_ASSERT_TRUE(DroidOptionsRow::kAddress == menu.selectedDroidOptionsRow());
  menu.onDown();
  TEST_ASSERT_TRUE(DroidOptionsRow::kEncryption ==
                   menu.selectedDroidOptionsRow());
  menu.onDown();
  TEST_ASSERT_TRUE(DroidOptionsRow::kLinkKey == menu.selectedDroidOptionsRow());
  menu.onDown();
  TEST_ASSERT_TRUE(DroidOptionsRow::kDelete == menu.selectedDroidOptionsRow());
  menu.onDown();
  TEST_ASSERT_TRUE(DroidOptionsRow::kRename == menu.selectedDroidOptionsRow());
  menu.onUp();
  TEST_ASSERT_TRUE(DroidOptionsRow::kDelete == menu.selectedDroidOptionsRow());
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
}

void test_turning_encryption_on_without_a_key_asks_for_one() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kEncryption);
  menu.onEnter(0, 0, 0);  // Encryption: Off -> needs a key
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterLinkKey ==
                   menu.currentScreen());
  TEST_ASSERT_TRUE(menu.editingDroid());
  menu.onBack();  // cancel: back to options, still off
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_FALSE(menu.droidStore().at(0).encrypted);
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());

  menu.onEnter(0, 0, 0);
  typeKey(&menu, "AB");
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_TRUE(menu.droidStore().at(0).encrypted);
  TEST_ASSERT_EQUAL_STRING("4142", menu.droidStore().at(0).linkKey);
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());
}

void test_encryption_toggle_keeps_the_key() {
  MenuController menu;
  DroidStore store;
  store.add("R2-D2", "4133", true, "AB");
  menu.setDroidStore(store);
  openFirstDroidOption(&menu, DroidOptionsRow::kEncryption);
  menu.onEnter(0, 0, 0);  // On -> Off
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_FALSE(menu.droidStore().at(0).encrypted);
  TEST_ASSERT_EQUAL_STRING("AB", menu.droidStore().at(0).linkKey);
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());
  menu.onEnter(0, 0, 0);  // Off -> On, no key prompt (key kept)
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_TRUE(menu.droidStore().at(0).encrypted);
}

void test_set_link_key_row_replaces_key_and_enables() {
  MenuController menu;
  DroidStore store;
  store.add("R2-D2", "4133", false, "AB");
  menu.setDroidStore(store);
  openFirstDroidOption(&menu, DroidOptionsRow::kLinkKey);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(menu.editingDroid());
  typeKey(&menu, "12");
  TEST_ASSERT_EQUAL_STRING("3132", menu.droidStore().at(0).linkKey);
  TEST_ASSERT_TRUE(menu.droidStore().at(0).encrypted);
}

void test_editing_the_current_droid_applies_it_now() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  DroidStore store;
  store.add("R2-D2", "4133", false, "C0FFEE");
  menu.setDroidStore(store);
  menu.setCurrentDroidName("R2-D2");
  openFirstDroidOption(&menu, DroidOptionsRow::kEncryption);
  menu.onEnter(0, 0, 0);  // Off -> On
  TEST_ASSERT_TRUE(MenuScreen::kSwitchDroidResult == menu.currentScreen());
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess == menu.lastSwitchResult());
  TEST_ASSERT_EQUAL_INT(1, transport.switchCount);
  TEST_ASSERT_TRUE(transport.lastEncrypted);
  TEST_ASSERT_EQUAL_STRING("00000000000000000000000000C0FFEE",
                           transport.lastLinkKey.c_str());
  menu.onEnter(0, 0, 0);  // result -> back to the droid's options
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());

  menu.onEnter(0, 0, 0);  // On -> Off, applied again
  TEST_ASSERT_EQUAL_INT(2, transport.switchCount);
  TEST_ASSERT_FALSE(transport.lastEncrypted);
  menu.onBack();          // Back from the result also returns to options
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
}

void test_editing_another_droid_does_not_touch_the_radio() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  DroidStore store;
  store.add("R2-D2", "4133", false, "AB");
  store.add("BB-8", "2222", false, nullptr);
  menu.setDroidStore(store);
  menu.setCurrentDroidName("BB-8");
  openFirstDroidOption(&menu, DroidOptionsRow::kEncryption);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(0, transport.switchCount);
}

void test_switch_droid_result_still_returns_to_main_menu() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  menu.setDroidStore(twoDroidStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
}

void test_switch_to_encrypted_droid_sends_key() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  DroidStore store;
  store.add("R2-D2", "4133", true, "AB");
  menu.setDroidStore(store);
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(transport.lastEncrypted);
  TEST_ASSERT_EQUAL_STRING("000000000000000000000000000000AB",
                           transport.lastLinkKey.c_str());
}

void test_switch_result_texts_for_encryption_failures() {
  MenuController menu;
  ScreenBuffer screen;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  DroidStore store;
  store.add("NoKey", "4133", true, "");
  store.add("R2-D2", "4133", true, "AB");
  menu.setDroidStore(store);
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);  // NoKey
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Invalid link key", screen.line(1));

  menu.onEnter(0, 0, 0);  // -> main menu
  transport.encryptionResult = false;
  menu.onEnter(0, 0, 0);  // -> Switch Droid list
  menu.onDown();          // R2-D2
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Set key failed", screen.line(1));
}

void test_factory_reset_turns_encryption_off() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  transport.lastEncrypted = true;
  confirmFactoryResetFromMenu(&menu);
  TEST_ASSERT_TRUE(transport.encryptionCalled);
  TEST_ASSERT_FALSE(transport.lastEncrypted);
}

void test_render_encryption_choice() {
  MenuController menu;
  ScreenBuffer screen;
  addDroidUpToEncryption(&menu);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Add Droid: Encrypt", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("> Off", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("  On", screen.line(2));
  menu.onDown();
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("  Off", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> On", screen.line(2));
}

void test_render_link_key_entry() {
  MenuController menu;
  ScreenBuffer screen;
  addDroidUpToEncryption(&menu);
  menu.onDown();
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Add Droid: Link Key", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("Next: [ ]", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("0/16 (longer=safer)", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("Up/Down: letter", screen.line(4));
  TEST_ASSERT_EQUAL_STRING("Click: add letter", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("Stick left: delete", screen.line(6));
  TEST_ASSERT_EQUAL_STRING("Macro1: done", screen.line(7));

  // Type "R2", then highlight the dash.
  for (int i = 0; i < 18; ++i) menu.onDown();  // space -> 'R'
  menu.onEnter(0, 0, 0);
  for (int i = 0; i < 29; ++i) menu.onDown();  // space -> '2'
  menu.onEnter(0, 0, 0);
  menu.onUp();  // space -> wraps to '-'
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("R2", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("Next: [-]", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("2/16 (longer=safer)", screen.line(3));
}

void test_render_droid_options() {
  MenuController menu;
  ScreenBuffer screen;
  DroidStore store;
  store.add("R2-D2", "4133", true, "52324432");  // typed as "R2D2"
  store.add("BB-8", "2222");
  menu.setDroidStore(store);
  openFirstDroidOptions(&menu);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("R2-D2", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("> Rename", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("  Connect: XBee", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("  PAN ID", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("  Encryption: On", screen.line(4));
  TEST_ASSERT_EQUAL_STRING("", screen.line(5));  // Rename has no detail

  menu.onDown();  // Connection: the XBee's address below
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Connect: XBee", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("PAN: 4133", screen.line(5));

  menu.onDown();  // PAN ID: the saved value below
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> PAN ID", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("PAN: 4133", screen.line(5));

  menu.onDown();
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Encryption: On", screen.line(4));
  TEST_ASSERT_EQUAL_STRING("Needs the same link", screen.line(5));

  menu.onDown();  // the window scrolls with the selection
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("  Connect: XBee", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> Set link key", screen.line(4));
  // Readable, plus the hex to set the same key on the droid in XCTU.
  TEST_ASSERT_EQUAL_STRING("Key: R2D2", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("Hex: 52324432", screen.line(6));
  TEST_ASSERT_EQUAL_STRING("", screen.line(7));

  menu.onDown();
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("  PAN ID", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> Delete", screen.line(4));
  TEST_ASSERT_EQUAL_STRING("", screen.line(5));

  menu.onBack();
  menu.onDown();          // BB-8
  menu.onEnter(0, 0, 0);
  for (int i = 0; i < static_cast<int>(DroidOptionsRow::kLinkKey); ++i) {
    menu.onDown();
  }
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("  Encryption: Off", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("> Set link key", screen.line(4));
  TEST_ASSERT_EQUAL_STRING("Key: not set", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("", screen.line(6));

  menu.onEnter(0, 0, 0);  // editing title
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Set Link Key", screen.line(0));
}

// A 16-character key's 32 hex digits take two lines.
void test_render_droid_options_full_length_key() {
  MenuController menu;
  ScreenBuffer screen;
  DroidStore store;
  store.add("R2-D2", "4133", true, "4142434445464748494A4B4C4D4E4F50");
  menu.setDroidStore(store);
  openFirstDroidOption(&menu, DroidOptionsRow::kLinkKey);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Key: ABCDEFGHIJKLMNOP", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("Hex: 4142434445464748", screen.line(6));
  TEST_ASSERT_EQUAL_STRING("     494A4B4C4D4E4F50", screen.line(7));
}

// A key saved as raw hex before text entry, which doesn't read as text,
// still shows (as hex) and keeps working.
void test_render_droid_options_legacy_hex_key() {
  MenuController menu;
  ScreenBuffer screen;
  DroidStore store;
  store.add("R2-D2", "4133", true, "C0FFEE");
  menu.setDroidStore(store);
  openFirstDroidOption(&menu, DroidOptionsRow::kLinkKey);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Key: (hex only)", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("Hex: C0FFEE", screen.line(6));
}


// ---- editing a saved droid (#170) -------------------------------------------

namespace {
// Types hex digits into the current PAN ID entry (which starts on '0' after
// each commit), then finishes it.
void typeHex(MenuController *menu, const char *text) {
  const char *charset = "0123456789ABCDEF";
  for (const char *c = text; *c; ++c) {
    const int steps = static_cast<int>(std::strchr(charset, *c) - charset);
    for (int i = 0; i < steps; ++i) menu->onDown();
    menu->onEnter(0, 0, 0);
  }
  menu->onDone();
}
}  // namespace

void test_rename_starts_from_the_saved_name() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kRename);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterName == menu.currentScreen());
  TEST_ASSERT_TRUE(menu.editingDroid());
  TEST_ASSERT_EQUAL_STRING("R2-D2", menu.nameEntry().text());
}

void test_rename_saves_and_returns_to_options() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  menu.setDroidStore(twoDroidStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kRename);
  menu.onEnter(0, 0, 0);
  menu.onLeft();  // "R2-D2" -> "R2-D"
  typeKey(&menu, "X");
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("R2-DX", menu.droidStore().at(0).name);
  TEST_ASSERT_EQUAL_STRING("1111111111111111", menu.droidStore().at(0).panId);
  TEST_ASSERT_EQUAL_INT(2, menu.droidStore().count());
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());
  // A name isn't a radio setting.
  TEST_ASSERT_EQUAL_INT(0, transport.switchCount);
}

void test_renaming_the_current_droid_keeps_it_current() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  menu.setDroidStore(twoDroidStore());
  menu.setCurrentDroidName("R2-D2");
  openFirstDroidOption(&menu, DroidOptionsRow::kRename);
  menu.onEnter(0, 0, 0);
  for (int i = 0; i < 5; ++i) menu.onLeft();
  typeKey(&menu, "ARTOO");
  TEST_ASSERT_EQUAL_STRING("ARTOO", menu.currentDroidName());
  TEST_ASSERT_TRUE(menu.hasCurrentDroid());
  TEST_ASSERT_EQUAL_INT(0, transport.switchCount);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
}

void test_renaming_another_droid_leaves_the_current_name() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  menu.setCurrentDroidName("BB-8");
  openFirstDroidOption(&menu, DroidOptionsRow::kRename);
  menu.onEnter(0, 0, 0);
  typeKey(&menu, "X");
  TEST_ASSERT_EQUAL_STRING("BB-8", menu.currentDroidName());
}

void test_rename_back_cancels_unchanged() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kRename);
  menu.onEnter(0, 0, 0);
  menu.onLeft();
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("R2-D2", menu.droidStore().at(0).name);
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());
}

void test_rename_to_empty_is_refused() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kRename);
  menu.onEnter(0, 0, 0);
  for (int i = 0; i < 5; ++i) menu.onLeft();
  menu.onDone();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterName == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("R2-D2", menu.droidStore().at(0).name);
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());
}

void test_add_droid_with_empty_name_is_refused() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);  // -> list
  menu.onEnter(0, 0, 0);  // "+ Add New" -> name
  menu.onDone();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterName == menu.currentScreen());
  TEST_ASSERT_FALSE(menu.editingDroid());
}

void test_adding_after_an_edit_is_not_an_edit() {
  MenuController menu;
  menu.setDroidStore(twoDroidStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kRename);
  menu.onEnter(0, 0, 0);
  menu.onBack();  // options
  menu.onBack();  // list
  menu.onDown();
  menu.onDown();  // "+ Add New"
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_FALSE(menu.editingDroid());
  TEST_ASSERT_EQUAL_STRING("", menu.nameEntry().text());
  menu.onBack();  // cancelling an add goes back to the list
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
}

void test_edit_pan_id_starts_from_the_saved_value() {
  MenuController menu;
  DroidStore store;
  store.add("R2-D2", "4133");
  menu.setDroidStore(store);
  openFirstDroidOption(&menu, DroidOptionsRow::kAddress);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterPanId ==
                   menu.currentScreen());
  TEST_ASSERT_TRUE(menu.editingDroid());
  TEST_ASSERT_EQUAL_STRING("4133", menu.panIdEntry().text());
}

void test_edit_pan_id_of_another_droid_saves_without_the_radio() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  DroidStore store;
  store.add("R2-D2", "4133", true, "AB");
  menu.setDroidStore(store);
  openFirstDroidOption(&menu, DroidOptionsRow::kAddress);
  menu.onEnter(0, 0, 0);
  menu.onLeft();
  typeHex(&menu, "4");
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("4134", menu.droidStore().at(0).panId);
  // Everything else about the droid stays.
  TEST_ASSERT_EQUAL_STRING("R2-D2", menu.droidStore().at(0).name);
  TEST_ASSERT_TRUE(menu.droidStore().at(0).encrypted);
  TEST_ASSERT_EQUAL_STRING("AB", menu.droidStore().at(0).linkKey);
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());
  TEST_ASSERT_EQUAL_INT(0, transport.switchCount);
}

void test_edit_pan_id_of_the_current_droid_applies_it_now() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  DroidStore store;
  store.add("R2-D2", "4133");
  menu.setDroidStore(store);
  menu.setCurrentDroidName("R2-D2");
  openFirstDroidOption(&menu, DroidOptionsRow::kAddress);
  menu.onEnter(0, 0, 0);
  menu.onLeft();
  typeHex(&menu, "4");
  TEST_ASSERT_TRUE(MenuScreen::kSwitchDroidResult == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(1, transport.switchCount);
  TEST_ASSERT_EQUAL_STRING("0000000000004134", transport.lastPanId.c_str());
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
}

void test_edit_pan_id_to_empty_is_refused_and_back_cancels() {
  MenuController menu;
  DroidStore store;
  store.add("R2-D2", "4133");
  menu.setDroidStore(store);
  openFirstDroidOption(&menu, DroidOptionsRow::kAddress);
  menu.onEnter(0, 0, 0);
  for (int i = 0; i < 4; ++i) menu.onLeft();
  menu.onDone();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterPanId ==
                   menu.currentScreen());
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("4133", menu.droidStore().at(0).panId);
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());
}

void test_render_edit_titles() {
  MenuController menu;
  ScreenBuffer screen;
  menu.setDroidStore(twoDroidStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kRename);
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Rename Droid", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("R2-D2[ ]", screen.line(1));
  menu.onBack();
  menu.onDown();  // Connection
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Connection", screen.line(0));
  menu.onBack();
  menu.onDown();  // PAN ID
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Edit PAN ID", screen.line(0));
}


// ---- ESP-NOW droids (#164) and changing a droid's connection (#170) --------

namespace {

class FakeScanner : public DroidScanner {
 public:
  void startScan() override {
    ++startCount;
    found.clear();
    isScanning = true;
  }
  void stopScan() override {
    ++stopCount;
    isScanning = false;
  }
  bool scanning() const override { return isScanning; }
  const ScanResults &results() const override { return found; }

  int startCount = 0;
  int stopCount = 0;
  bool isScanning = false;
  ScanResults found;
};

class FakeEspNowLink : public DroidLink {
 public:
  DroidSwitchResult connect(const DroidEntry &droid) override {
    ++connectCount;
    lastDroid = droid;
    return DroidSwitchResult::kSuccess;
  }
  void setEnabled(bool enabled) override { this->enabled = enabled; }
  void forget() override { forgotten = true; }
  void send(const uint8_t *, uint16_t, bool) override {}
  bool poll(uint8_t *, uint16_t, uint16_t *) override { return false; }
  bool signalDbm(int *) override { return false; }

  int connectCount = 0;
  bool enabled = false;
  bool forgotten = false;
  DroidEntry lastDroid;
};

// The XBee and ESP-NOW links, and ESP-NOW's scanner, wired into a menu.
struct TwoLinkRig {
  explicit TwoLinkRig(MenuController *menu) : xbee(&transport) {
    links.set(DroidLinkType::kXbee, &xbee);
    links.set(DroidLinkType::kEspNow, &espNow);
    menu->setDroidLinks(&links);
    menu->setScanner(DroidLinkType::kEspNow, &scanner);
  }
  FakeTransport transport;
  TransportLink xbee;
  FakeEspNowLink espNow;
  FakeScanner scanner;
  DroidLinks links;
};

// Manage Droids -> + Add New, name "B", then ESP-NOW on the connection
// choice, which starts the scan.
void addEspNowDroidUpToScan(MenuController *menu) {
  selectMainMenuItem(menu, MainMenuItem::kManageDroids);
  menu->onEnter(0, 0, 0);  // -> list
  menu->onEnter(0, 0, 0);  // "+ Add New" -> name
  menu->onDown();          // space -> 'A'
  menu->onDown();          // 'A' -> 'B'
  menu->onEnter(0, 0, 0);
  menu->onDone();          // -> connection
  menu->onDown();          // XBee -> ESP-NOW
  menu->onEnter(0, 0, 0);  // -> Find Droid
}

DroidStore espNowStore() {
  DroidStore store;
  DroidEntry entry;
  std::strcpy(entry.name, "BB-8");
  entry.linkType = DroidLinkType::kEspNow;
  std::strcpy(entry.address, "AABBCCDDEEFF");
  entry.channel = 6;
  std::strcpy(entry.panId, "4133");
  store.add(entry);
  return store;
}

}  // namespace

void test_add_espnow_droid_through_a_scan() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  addEspNowDroidUpToScan(&menu);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsScan == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(1, rig.scanner.startCount);
  rig.scanner.found.add("R2-D2", "111111111111", 1);
  rig.scanner.found.add("BB-8", "AABBCCDDEEFF", 6);
  menu.onDown();          // -> BB-8
  menu.onEnter(0, 0, 0);  // pick -> encryption
  TEST_ASSERT_EQUAL_INT(1, rig.scanner.stopCount);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterEncryption ==
                   menu.currentScreen());
  menu.onEnter(0, 0, 0);  // Off -> saved
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());
  const DroidEntry &droid = menu.droidStore().at(0);
  TEST_ASSERT_EQUAL_STRING("B", droid.name);  // typed, not the scan's name
  TEST_ASSERT_TRUE(DroidLinkType::kEspNow == droid.linkType);
  TEST_ASSERT_EQUAL_STRING("AABBCCDDEEFF", droid.address);
  TEST_ASSERT_EQUAL_UINT8(6, droid.channel);
  TEST_ASSERT_FALSE(droid.encrypted);
  // Adding doesn't switch to it.
  TEST_ASSERT_EQUAL_INT(0, rig.espNow.connectCount);
}

void test_add_espnow_droid_with_encryption() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  addEspNowDroidUpToScan(&menu);
  rig.scanner.found.add("BB-8", "AABBCCDDEEFF", 6);
  menu.onEnter(0, 0, 0);  // pick
  menu.onDown();          // Off -> On
  menu.onEnter(0, 0, 0);  // -> key
  typeKey(&menu, "AB");
  const DroidEntry &droid = menu.droidStore().at(0);
  TEST_ASSERT_TRUE(DroidLinkType::kEspNow == droid.linkType);
  TEST_ASSERT_TRUE(droid.encrypted);
  TEST_ASSERT_EQUAL_STRING("4142", droid.linkKey);
}

void test_back_from_scan_cancels_the_add_and_stops_it() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  addEspNowDroidUpToScan(&menu);
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(1, rig.scanner.stopCount);
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());
}

void test_back_from_connection_choice_cancels_the_add() {
  MenuController menu;
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);
  menu.onDown();
  menu.onEnter(0, 0, 0);
  menu.onDone();  // -> connection
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsChooseLink ==
                   menu.currentScreen());
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
}

void test_connection_choice_wraps() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  addEspNowDroidUpToScan(&menu);
  menu.onBack();
  menu.onEnter(0, 0, 0);  // "+ Add New" again (list index stayed on it)
  menu.onDown();
  menu.onEnter(0, 0, 0);
  menu.onDone();
  TEST_ASSERT_TRUE(DroidLinkType::kXbee == menu.selectedLinkType());
  menu.onUp();
  TEST_ASSERT_TRUE(DroidLinkType::kBluetooth == menu.selectedLinkType());
  menu.onDown();
  TEST_ASSERT_TRUE(DroidLinkType::kXbee == menu.selectedLinkType());
}

void test_enter_while_scanning_with_nothing_found_waits() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  addEspNowDroidUpToScan(&menu);
  menu.onEnter(0, 0, 0);  // still scanning, nothing to pick
  TEST_ASSERT_EQUAL_INT(1, rig.scanner.startCount);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsScan == menu.currentScreen());
  menu.onUp();  // nothing to move over
  menu.onDown();
  TEST_ASSERT_EQUAL_INT(0, menu.selectedScanIndex());
  rig.scanner.isScanning = false;  // done, still nothing
  menu.onEnter(0, 0, 0);           // scan again
  TEST_ASSERT_EQUAL_INT(2, rig.scanner.startCount);
}

void test_scan_selection_wraps_over_results() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  addEspNowDroidUpToScan(&menu);
  rig.scanner.found.add("A", "111111111111", 1);
  rig.scanner.found.add("B", "222222222222", 2);
  menu.onUp();
  TEST_ASSERT_EQUAL_INT(1, menu.selectedScanIndex());
  menu.onDown();
  TEST_ASSERT_EQUAL_INT(0, menu.selectedScanIndex());
}

void test_scan_without_a_scanner_finds_nothing() {
  MenuController menu;
  ScreenBuffer screen;
  addEspNowDroidUpToScan(&menu);
  TEST_ASSERT_NULL(menu.scanner());
  menu.onEnter(0, 0, 0);
  menu.onUp();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsScan == menu.currentScreen());
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("No droids found", screen.line(1));
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
}

void test_scan_screen_is_live() {
  TEST_ASSERT_TRUE(isLiveMenuScreen(MenuScreen::kManageDroidsScan));
  TEST_ASSERT_FALSE(isLiveMenuScreen(MenuScreen::kManageDroidsChooseLink));
}

void test_connection_choice_starts_on_the_droids_link() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  menu.setDroidStore(espNowStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kConnection);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsChooseLink ==
                   menu.currentScreen());
  TEST_ASSERT_TRUE(menu.editingDroid());
  TEST_ASSERT_TRUE(DroidLinkType::kEspNow == menu.selectedLinkType());
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
}

// The droid in use moving from the XBee to ESP-NOW switches radios at once.
void test_changing_the_current_droid_to_espnow_switches_radios() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  DroidStore store;
  store.add("R2-D2", "4133");
  menu.setDroidStore(store);
  menu.setCurrentDroidName("R2-D2");
  openFirstDroidOption(&menu, DroidOptionsRow::kConnection);
  menu.onEnter(0, 0, 0);  // -> connection choice, on XBee
  menu.onDown();          // -> ESP-NOW
  menu.onEnter(0, 0, 0);  // -> Find Droid
  rig.scanner.found.add("R2", "AABBCCDDEEFF", 11);
  menu.onEnter(0, 0, 0);  // pick: saved and applied
  TEST_ASSERT_TRUE(MenuScreen::kSwitchDroidResult == menu.currentScreen());
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess == menu.lastSwitchResult());
  TEST_ASSERT_TRUE(DroidLinkType::kEspNow == rig.links.activeType());
  TEST_ASSERT_EQUAL_INT(1, rig.espNow.connectCount);
  TEST_ASSERT_TRUE(rig.espNow.enabled);
  TEST_ASSERT_FALSE(rig.xbee.enabled);
  const DroidEntry &droid = menu.droidStore().at(0);
  TEST_ASSERT_TRUE(DroidLinkType::kEspNow == droid.linkType);
  TEST_ASSERT_EQUAL_STRING("AABBCCDDEEFF", droid.address);
  TEST_ASSERT_EQUAL_UINT8(11, droid.channel);
  TEST_ASSERT_EQUAL_STRING("4133", droid.panId);  // kept for switching back
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
}

void test_backing_out_of_a_connection_change_keeps_the_droid() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  DroidStore store;
  store.add("R2-D2", "4133");
  menu.setDroidStore(store);
  openFirstDroidOption(&menu, DroidOptionsRow::kConnection);
  menu.onEnter(0, 0, 0);
  menu.onDown();
  menu.onEnter(0, 0, 0);  // scanning
  rig.scanner.found.add("R2", "AABBCCDDEEFF", 11);
  menu.onBack();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_TRUE(DroidLinkType::kXbee == menu.droidStore().at(0).linkType);
  TEST_ASSERT_FALSE(menu.consumeDroidStoreChanged());
  TEST_ASSERT_EQUAL_INT(1, rig.scanner.stopCount);
}

void test_changing_an_espnow_droid_to_xbee_asks_for_the_pan_id() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  menu.setDroidStore(espNowStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kConnection);
  menu.onEnter(0, 0, 0);  // on ESP-NOW
  menu.onUp();            // -> XBee
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsEnterPanId ==
                   menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("4133", menu.panIdEntry().text());  // kept
  menu.onDone();
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_TRUE(DroidLinkType::kXbee == menu.droidStore().at(0).linkType);
  TEST_ASSERT_EQUAL_STRING("AABBCCDDEEFF", menu.droidStore().at(0).address);
}

void test_find_droid_row_scans_again_for_an_espnow_droid() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  menu.setDroidStore(espNowStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kAddress);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsScan == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(1, rig.scanner.startCount);
  rig.scanner.found.add("BB-8", "AABBCCDDEE00", 3);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("AABBCCDDEE00", menu.droidStore().at(0).address);
  TEST_ASSERT_EQUAL_UINT8(3, menu.droidStore().at(0).channel);
  TEST_ASSERT_EQUAL_INT(0, rig.espNow.connectCount);  // not in use
}

void test_switch_to_an_espnow_droid() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  menu.setDroidStore(espNowStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess == menu.lastSwitchResult());
  TEST_ASSERT_EQUAL_STRING("BB-8", menu.currentDroidName());
  TEST_ASSERT_TRUE(DroidLinkType::kEspNow == rig.links.activeType());
  TEST_ASSERT_EQUAL_STRING("AABBCCDDEEFF", rig.espNow.lastDroid.address);
}

void test_switch_to_an_espnow_droid_without_that_link() {
  MenuController menu;
  FakeTransport transport;
  XbeeRig rig(&transport);
  menu.setDroidLinks(&rig.links);
  menu.setDroidStore(espNowStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(DroidSwitchResult::kNoTransport ==
                   menu.lastSwitchResult());
  TEST_ASSERT_TRUE(menu.linkPresent(DroidLinkType::kEspNow));  // unknown
}

void test_current_droid_changes_are_reported_once() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  TEST_ASSERT_FALSE(menu.consumeCurrentDroidChanged());
  menu.setDroidStore(espNowStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(menu.consumeCurrentDroidChanged());
  TEST_ASSERT_FALSE(menu.consumeCurrentDroidChanged());
  menu.toggle();
  confirmFactoryResetFromMenu(&menu);
  TEST_ASSERT_TRUE(menu.consumeCurrentDroidChanged());
  TEST_ASSERT_FALSE(menu.hasCurrentDroid());
}

void test_factory_reset_forgets_every_link() {
  MenuController menu;
  TwoLinkRig rig(&menu);
  menu.setDroidStore(espNowStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);  // on ESP-NOW
  menu.toggle();
  confirmFactoryResetFromMenu(&menu);
  TEST_ASSERT_TRUE(rig.espNow.forgotten);
  TEST_ASSERT_TRUE(rig.transport.leaveCalled);
  TEST_ASSERT_TRUE(DroidLinkType::kXbee == rig.links.activeType());
  TEST_ASSERT_FALSE(rig.espNow.enabled);
}

void test_render_connection_choice() {
  MenuController menu;
  ScreenBuffer screen;
  TwoLinkRig rig(&menu);
  addEspNowDroidUpToScan(&menu);
  menu.onBack();  // list, on "+ Add New"
  menu.onEnter(0, 0, 0);
  menu.onDown();
  menu.onEnter(0, 0, 0);
  menu.onDone();
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Add Droid: Connect", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("> XBee", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("  ESP-NOW", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("Click: choose", screen.line(7));
}

namespace {
class AbsentLink : public FakeEspNowLink {
 public:
  bool present() const override { return false; }
};
}  // namespace

// No XBee carrier: still choosable (for one fitted later), with a note.
void test_render_connection_choice_without_an_xbee() {
  MenuController menu;
  ScreenBuffer screen;
  AbsentLink xbee;
  DroidLinks links;
  links.set(DroidLinkType::kXbee, &xbee);
  menu.setDroidLinks(&links);
  TEST_ASSERT_FALSE(menu.linkPresent(DroidLinkType::kXbee));
  selectMainMenuItem(&menu, MainMenuItem::kManageDroids);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);
  menu.onDown();
  menu.onEnter(0, 0, 0);
  menu.onDone();
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Not fitted on this", screen.line(5));
  menu.onDown();  // ESP-NOW is there
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("", screen.line(5));
}

void test_render_scan_screen() {
  MenuController menu;
  ScreenBuffer screen;
  TwoLinkRig rig(&menu);
  addEspNowDroidUpToScan(&menu);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Find Droid", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("Scanning...", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("", screen.line(7));

  rig.scanner.found.add("R2-D2", "111111111111", 6);
  rig.scanner.found.add("", "AABBCCDDEEFF", 13);  // answered without a name
  rig.scanner.found.add("ABCDEFGHIJKLMNOP", "222222222222", 1);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> R2-D2 ch6", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("  AABBCCDDEEFF ch13", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("  ABCDEFGHIJKLM ch1", screen.line(4));
  TEST_ASSERT_EQUAL_STRING("Click: pick", screen.line(7));

  rig.scanner.isScanning = false;
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Found 3", screen.line(1));

  rig.scanner.found.clear();
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("No droids found", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("Click: scan again", screen.line(7));
}

// Five results show at a time; the list scrolls with the selection.
void test_render_scan_screen_scrolls() {
  MenuController menu;
  ScreenBuffer screen;
  TwoLinkRig rig(&menu);
  addEspNowDroidUpToScan(&menu);
  const char *addresses[] = {"000000000001", "000000000002", "000000000003",
                             "000000000004", "000000000005", "000000000006"};
  const char *names[] = {"A", "B", "C", "D", "E", "F"};
  for (int i = 0; i < 6; ++i) rig.scanner.found.add(names[i], addresses[i], 1);
  menu.onUp();  // wraps to F
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("  B ch1", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("> F ch1", screen.line(6));
}

void test_render_espnow_droid_options() {
  MenuController menu;
  ScreenBuffer screen;
  menu.setDroidStore(espNowStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kConnection);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Connect: ESP-NOW", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("  Find droid", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("MAC: AABBCCDDEEFF", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("Channel: 6", screen.line(6));
  menu.onDown();
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Find droid", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("MAC: AABBCCDDEEFF", screen.line(5));
}

void test_switch_result_texts_for_espnow() {
  MenuController menu;
  ScreenBuffer screen;
  TwoLinkRig rig(&menu);
  DroidStore store = espNowStore();
  DroidEntry bad;
  std::strcpy(bad.name, "BAD");
  bad.linkType = DroidLinkType::kEspNow;
  store.add(bad);
  menu.setDroidStore(store);
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);
  menu.onDown();
  // The real link checks the address; the fake accepts anything, so check
  // the text through a link that refuses.
  class Refusing : public FakeEspNowLink {
   public:
    DroidSwitchResult result = DroidSwitchResult::kInvalidAddress;
    DroidSwitchResult connect(const DroidEntry &) override { return result; }
  } refusing;
  rig.links.set(DroidLinkType::kEspNow, &refusing);
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Invalid address", screen.line(1));
  menu.onEnter(0, 0, 0);  // back to the main menu
  menu.onEnter(0, 0, 0);  // Switch Droid again
  refusing.result = DroidSwitchResult::kRadioFailed;
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Radio failed", screen.line(1));
}

void test_render_device_info_mac() {
  MenuController menu;
  ScreenBuffer screen;
  menu.setDeviceMac("240AC4000001");
  selectMainMenuItem(&menu, MainMenuItem::kDeviceInfo);
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("MAC: 240AC4000001", screen.line(2));
}


// ---- Diagnostics ------------------------------------------------------------

namespace {

void openDiagnostics(MenuController *menu) {
  selectMainMenuItem(menu, MainMenuItem::kDiagnostics);
  menu->onEnter(0, 0, 0);
}

}  // namespace

void test_diagnostics_opens_on_the_first_page() {
  MenuController menu;
  openDiagnostics(&menu);
  TEST_ASSERT_TRUE(MenuScreen::kDiagnostics == menu.currentScreen());
  TEST_ASSERT_TRUE(DiagnosticsPage::kSession == menu.selectedDiagnosticsPage());
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu ==
                   parentMenuScreen(MenuScreen::kDiagnostics));
}

void test_diagnostics_up_down_page_and_wrap() {
  MenuController menu;
  openDiagnostics(&menu);
  menu.onDown();
  TEST_ASSERT_TRUE(DiagnosticsPage::kXbee == menu.selectedDiagnosticsPage());
  menu.onUp();
  menu.onUp();
  TEST_ASSERT_TRUE(DiagnosticsPage::kTotals == menu.selectedDiagnosticsPage());
  menu.onDown();
  TEST_ASSERT_TRUE(DiagnosticsPage::kSession == menu.selectedDiagnosticsPage());
}

void test_diagnostics_enter_goes_back_except_on_totals() {
  MenuController menu;
  openDiagnostics(&menu);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kMainMenu == menu.currentScreen());
  TEST_ASSERT_FALSE(menu.consumeDiagnosticsClearConfirmed());
}

void test_diagnostics_clear_takes_two_presses() {
  MenuController menu;
  openDiagnostics(&menu);
  menu.onUp();  // totals
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kDiagnostics == menu.currentScreen());
  TEST_ASSERT_TRUE(menu.diagnosticsClearPending());
  TEST_ASSERT_FALSE(menu.consumeDiagnosticsClearConfirmed());
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_FALSE(menu.diagnosticsClearPending());
  TEST_ASSERT_TRUE(menu.consumeDiagnosticsClearConfirmed());
  TEST_ASSERT_FALSE(menu.consumeDiagnosticsClearConfirmed());
  TEST_ASSERT_TRUE(MenuScreen::kDiagnostics == menu.currentScreen());
}

void test_diagnostics_paging_or_leaving_cancels_clear() {
  MenuController menu;
  openDiagnostics(&menu);
  menu.onUp();
  menu.onEnter(0, 0, 0);
  menu.onDown();
  menu.onUp();
  TEST_ASSERT_FALSE(menu.diagnosticsClearPending());
  menu.onEnter(0, 0, 0);
  menu.onBack();
  // Back on the main menu, still on Diagnostics: open it again.
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kDiagnostics == menu.currentScreen());
  TEST_ASSERT_FALSE(menu.diagnosticsClearPending());
  TEST_ASSERT_TRUE(DiagnosticsPage::kSession == menu.selectedDiagnosticsPage());
}

void test_render_diagnostics_from_the_view() {
  MenuController menu;
  ScreenBuffer screen;
  openDiagnostics(&menu);
  // No view set yet: empty records.
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("This session     1/4", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("Drops: 0", screen.line(3));

  DiagnosticsView view;
  view.session.drops = 4;
  menu.setDiagnosticsView(&view);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Drops: 4", screen.line(3));

  menu.onUp();
  menu.onEnter(0, 0, 0);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("Enter again: clear", screen.line(7));
}

// ---- Bluetooth droids (#165) ----------------------------------------------

namespace {

// All three links, each scanning link with its own scanner.
struct ThreeLinkRig : TwoLinkRig {
  explicit ThreeLinkRig(MenuController *menu) : TwoLinkRig(menu) {
    links.set(DroidLinkType::kBluetooth, &ble);
    menu->setScanner(DroidLinkType::kBluetooth, &bleScanner);
  }
  FakeEspNowLink ble;
  FakeScanner bleScanner;
};

// Like addEspNowDroidUpToScan, picking Bluetooth instead.
void addBluetoothDroidUpToScan(MenuController *menu) {
  selectMainMenuItem(menu, MainMenuItem::kManageDroids);
  menu->onEnter(0, 0, 0);
  menu->onEnter(0, 0, 0);
  menu->onDown();
  menu->onDown();
  menu->onEnter(0, 0, 0);
  menu->onDone();          // -> connection
  menu->onUp();            // XBee -> Bluetooth (wraps)
  menu->onEnter(0, 0, 0);  // -> Find Droid
}

DroidStore bluetoothStore() {
  DroidStore store;
  DroidEntry entry;
  std::strcpy(entry.name, "D-O");
  entry.linkType = DroidLinkType::kBluetooth;
  std::strcpy(entry.bleAddress, "C0FFEE000001");
  entry.bleAddressType = 1;
  std::strcpy(entry.address, "AABBCCDDEEFF");
  entry.channel = 6;
  store.add(entry);
  return store;
}

}  // namespace

void test_add_bluetooth_droid_through_its_own_scanner() {
  MenuController menu;
  ThreeLinkRig rig(&menu);
  addBluetoothDroidUpToScan(&menu);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsScan == menu.currentScreen());
  TEST_ASSERT_TRUE(DroidLinkType::kBluetooth == menu.scanLinkType());
  TEST_ASSERT_EQUAL_INT(1, rig.bleScanner.startCount);
  TEST_ASSERT_EQUAL_INT(0, rig.scanner.startCount);  // not ESP-NOW's
  rig.bleScanner.found.add("D-O", "C0FFEE000001", 0, 1);
  menu.onEnter(0, 0, 0);  // pick: saved at once, no encryption step
  TEST_ASSERT_EQUAL_INT(1, rig.bleScanner.stopCount);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsList == menu.currentScreen());
  TEST_ASSERT_TRUE(menu.consumeDroidStoreChanged());
  const DroidEntry &droid = menu.droidStore().at(0);
  TEST_ASSERT_EQUAL_STRING("B", droid.name);
  TEST_ASSERT_TRUE(DroidLinkType::kBluetooth == droid.linkType);
  TEST_ASSERT_EQUAL_STRING("C0FFEE000001", droid.bleAddress);
  TEST_ASSERT_EQUAL_UINT8(1, droid.bleAddressType);
  TEST_ASSERT_EQUAL_STRING("", droid.address);
  TEST_ASSERT_FALSE(droid.encrypted);
}

void test_back_from_bluetooth_scan_stops_its_scanner() {
  MenuController menu;
  ThreeLinkRig rig(&menu);
  addBluetoothDroidUpToScan(&menu);
  menu.onBack();
  TEST_ASSERT_EQUAL_INT(1, rig.bleScanner.stopCount);
  TEST_ASSERT_EQUAL_INT(0, rig.scanner.stopCount);
  TEST_ASSERT_EQUAL_INT(0, menu.droidStore().count());
}

// Bluetooth droids have no encryption yet: four rows, Delete last.
void test_bluetooth_droid_options_skip_encryption() {
  MenuController menu;
  ScreenBuffer screen;
  menu.setDroidStore(bluetoothStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kConnection);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("D-O", screen.line(0));
  TEST_ASSERT_EQUAL_STRING("  Rename", screen.line(1));
  TEST_ASSERT_EQUAL_STRING("> Connect: Bluetooth", screen.line(2));
  TEST_ASSERT_EQUAL_STRING("  Find droid", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("  Delete", screen.line(4));
  TEST_ASSERT_EQUAL_STRING("Addr: C0FFEE000001", screen.line(5));
  TEST_ASSERT_EQUAL_STRING("Type: random", screen.line(6));
  menu.onDown();
  menu.onDown();
  TEST_ASSERT_TRUE(DroidOptionsRow::kDelete == menu.selectedDroidOptionsRow());
  menu.onDown();  // wraps over four rows
  TEST_ASSERT_TRUE(DroidOptionsRow::kRename == menu.selectedDroidOptionsRow());
  menu.onUp();
  TEST_ASSERT_TRUE(DroidOptionsRow::kDelete == menu.selectedDroidOptionsRow());
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsDeleteConfirm ==
                   menu.currentScreen());
}

void test_render_public_bluetooth_address_type() {
  MenuController menu;
  ScreenBuffer screen;
  DroidStore store = bluetoothStore();
  DroidEntry entry = store.at(0);
  entry.bleAddressType = 0;
  store.remove(0);
  store.add(entry);
  menu.setDroidStore(store);
  openFirstDroidOption(&menu, DroidOptionsRow::kAddress);
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Find droid", screen.line(3));
  TEST_ASSERT_EQUAL_STRING("Type: public", screen.line(6));
}

// The row index is clamped when the droid's link leaves fewer rows, e.g.
// Delete (row 6 of an XBee droid) on a droid that's now Bluetooth.
void test_selected_option_is_clamped_to_the_droids_rows() {
  MenuController menu;
  ThreeLinkRig rig(&menu);
  DroidStore store;
  store.add("R2-D2", "4133");
  menu.setDroidStore(store);
  openFirstDroidOption(&menu, DroidOptionsRow::kDelete);
  TEST_ASSERT_TRUE(DroidOptionsRow::kDelete == menu.selectedDroidOptionsRow());
  DroidStore changed = menu.droidStore();
  changed.setBluetooth(0, "C0FFEE000001", 0);
  menu.setDroidStore(changed);
  TEST_ASSERT_TRUE(DroidOptionsRow::kDelete == menu.selectedDroidOptionsRow());
  ScreenBuffer screen;
  renderMenuScreen(menu, &screen);
  TEST_ASSERT_EQUAL_STRING("> Delete", screen.line(4));
}

void test_selected_option_without_droids_is_rename() {
  MenuController menu;
  TEST_ASSERT_TRUE(DroidOptionsRow::kRename == menu.selectedDroidOptionsRow());
}

void test_changing_the_current_droid_to_bluetooth_switches_radios() {
  MenuController menu;
  ThreeLinkRig rig(&menu);
  DroidStore store;
  store.add("R2-D2", "4133");
  menu.setDroidStore(store);
  menu.setCurrentDroidName("R2-D2");
  openFirstDroidOption(&menu, DroidOptionsRow::kConnection);
  menu.onEnter(0, 0, 0);  // -> connection choice, on XBee
  menu.onUp();            // -> Bluetooth
  menu.onEnter(0, 0, 0);  // -> Find Droid
  rig.bleScanner.found.add("R2", "C0FFEE000002", 0, 0);
  menu.onEnter(0, 0, 0);  // pick: saved and applied
  TEST_ASSERT_TRUE(MenuScreen::kSwitchDroidResult == menu.currentScreen());
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess == menu.lastSwitchResult());
  TEST_ASSERT_TRUE(DroidLinkType::kBluetooth == rig.links.activeType());
  TEST_ASSERT_TRUE(rig.ble.enabled);
  TEST_ASSERT_FALSE(rig.xbee.enabled);
  TEST_ASSERT_FALSE(rig.espNow.enabled);
  TEST_ASSERT_EQUAL_STRING("C0FFEE000002", rig.ble.lastDroid.bleAddress);
  TEST_ASSERT_EQUAL_STRING("4133", menu.droidStore().at(0).panId);
}

void test_find_droid_row_rescans_a_bluetooth_droid() {
  MenuController menu;
  ThreeLinkRig rig(&menu);
  menu.setDroidStore(bluetoothStore());
  openFirstDroidOption(&menu, DroidOptionsRow::kAddress);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsScan == menu.currentScreen());
  TEST_ASSERT_EQUAL_INT(1, rig.bleScanner.startCount);
  rig.bleScanner.found.add("", "C0FFEE000009", 0, 0);
  ScreenBuffer screen;
  renderMenuScreen(menu, &screen);
  // No channel for Bluetooth; an unnamed droid shows its address.
  TEST_ASSERT_EQUAL_STRING("> C0FFEE000009", screen.line(2));
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(MenuScreen::kManageDroidsOptions == menu.currentScreen());
  TEST_ASSERT_EQUAL_STRING("C0FFEE000009", menu.droidStore().at(0).bleAddress);
  TEST_ASSERT_EQUAL_UINT8(0, menu.droidStore().at(0).bleAddressType);
  TEST_ASSERT_EQUAL_STRING("AABBCCDDEEFF", menu.droidStore().at(0).address);
}

void test_switch_to_a_bluetooth_droid() {
  MenuController menu;
  ThreeLinkRig rig(&menu);
  menu.setDroidStore(bluetoothStore());
  selectMainMenuItem(&menu, MainMenuItem::kSwitchDroid);
  menu.onEnter(0, 0, 0);
  menu.onEnter(0, 0, 0);
  TEST_ASSERT_TRUE(DroidSwitchResult::kSuccess == menu.lastSwitchResult());
  TEST_ASSERT_EQUAL_STRING("D-O", menu.currentDroidName());
  TEST_ASSERT_TRUE(DroidLinkType::kBluetooth == rig.links.activeType());
}

void test_droid_options_rows_by_link() {
  DroidOptionsRow rows[static_cast<int>(DroidOptionsRow::kCount)];
  DroidEntry droid;
  TEST_ASSERT_EQUAL_INT(6, droidOptionsRows(droid, rows));
  droid.linkType = DroidLinkType::kEspNow;
  TEST_ASSERT_EQUAL_INT(6, droidOptionsRows(droid, rows));
  droid.linkType = DroidLinkType::kBluetooth;
  TEST_ASSERT_EQUAL_INT(4, droidOptionsRows(droid, rows));
  TEST_ASSERT_TRUE(DroidOptionsRow::kRename == rows[0]);
  TEST_ASSERT_TRUE(DroidOptionsRow::kConnection == rows[1]);
  TEST_ASSERT_TRUE(DroidOptionsRow::kAddress == rows[2]);
  TEST_ASSERT_TRUE(DroidOptionsRow::kDelete == rows[3]);
}

int main(int argc, char **argv) {
  UNITY_BEGIN();
  RUN_TEST(test_starts_inactive);
  RUN_TEST(test_toggle_opens_main_menu_from_inactive);
  RUN_TEST(test_toggle_closes_from_main_menu);
  RUN_TEST(test_toggle_closes_from_a_nested_screen);
  RUN_TEST(test_toggle_mid_calibration_discards_it);
  RUN_TEST(test_toggle_reopens_at_top_of_main_menu);
  RUN_TEST(test_up_down_noop_while_inactive);
  RUN_TEST(test_down_cycles_through_every_main_menu_item_in_order);
  RUN_TEST(test_up_wraps_around_main_menu);
  RUN_TEST(test_back_from_main_menu_closes);
  RUN_TEST(test_back_and_enter_are_noop_while_inactive);
  RUN_TEST(test_enter_device_info_from_main_menu);
  RUN_TEST(test_device_info_enter_or_back_returns_to_main_menu);
  RUN_TEST(test_enter_factory_reset_confirm_then_back_cancels);
  RUN_TEST(test_factory_reset_confirmed_via_enter);
  RUN_TEST(test_factory_reset_disconnects_the_radio);
  RUN_TEST(test_factory_reset_confirm_starts_on_cancel);
  RUN_TEST(test_factory_reset_enter_on_cancel_does_not_reset);
  RUN_TEST(test_factory_reset_up_down_toggle_between_reset_and_cancel);
  RUN_TEST(test_factory_reset_reopening_starts_on_cancel_again);
  RUN_TEST(test_submenus_open_from_the_main_menu);
  RUN_TEST(test_display_submenu_items_in_order);
  RUN_TEST(test_calibration_submenu_items_in_order);
  RUN_TEST(test_tests_submenu_items_in_order);
  RUN_TEST(test_each_submenu_item_opens_its_screen);
  RUN_TEST(test_back_from_a_screen_keeps_the_submenu_selection);
  RUN_TEST(test_reentering_a_submenu_starts_at_the_top);
  RUN_TEST(test_stick_navigates_submenus);
  RUN_TEST(test_parent_menu_screen);
  RUN_TEST(test_enter_button_test_from_main_menu);
  RUN_TEST(test_button_test_press_is_recorded);
  RUN_TEST(test_button_test_press_is_noop_outside_the_screen);
  RUN_TEST(test_button_test_press_ignores_out_of_range_index);
  RUN_TEST(test_button_test_back_returns_to_tests_menu);
  RUN_TEST(test_reentering_button_test_clears_previous_press);
  RUN_TEST(test_render_button_test_before_any_press);
  RUN_TEST(test_render_button_test_shows_pressed_button_name);
  RUN_TEST(test_trigger_calibration_full_flow);
  RUN_TEST(test_back_during_trigger_calibration_cancels_and_resets);
  RUN_TEST(test_stick_calibration_full_flow);
  RUN_TEST(test_tick_is_noop_outside_rolling_stick_calibration);
  RUN_TEST(test_stick_push_up_navigates_like_left_up_button);
  RUN_TEST(test_stick_push_down_navigates_like_left_down_button);
  RUN_TEST(test_tick_returns_true_only_when_it_fires_a_nav_event);
  RUN_TEST(test_stick_below_threshold_does_not_navigate);
  RUN_TEST(test_diagonal_stick_push_fires_only_the_stronger_axis);
  RUN_TEST(test_stick_rearms_only_when_both_axes_return_to_center);
  RUN_TEST(test_stick_must_return_to_center_before_firing_again);
  RUN_TEST(test_stick_nav_is_disabled_during_stick_calibration);
  RUN_TEST(test_tick_reports_change_when_stick_calibration_progress_changes);
  RUN_TEST(test_back_during_stick_calibration_cancels_and_resets);
  RUN_TEST(test_switch_droid_list_empty_stays_put_on_enter);
  RUN_TEST(test_switch_droid_navigates_and_reports_no_transport_by_default);
  RUN_TEST(test_switch_droid_list_up_wraps_and_back_returns_to_main_menu);
  RUN_TEST(test_switch_droid_succeeds_with_transport_set);
  RUN_TEST(test_manage_droids_add_flow_creates_entry);
  RUN_TEST(test_manage_droids_back_with_empty_name_cancels_add);
  RUN_TEST(test_manage_droids_back_cancels_even_with_text_entered);
  RUN_TEST(test_manage_droids_list_navigation_wraps_over_entries_and_add_new);
  RUN_TEST(test_manage_droids_pan_id_back_cancels_even_with_text_entered);
  RUN_TEST(test_manage_droids_empty_pan_id_is_not_saved);
  RUN_TEST(test_switch_droid_pads_short_saved_pan_id);
  RUN_TEST(test_switch_droid_with_invalid_saved_pan_id_shows_invalid_pan_id);
  RUN_TEST(test_manage_droids_delete_flow_removes_entry);
  RUN_TEST(test_manage_droids_delete_confirm_back_cancels);
  RUN_TEST(test_display_config_cursor_starts_on_current_layout);
  RUN_TEST(test_display_config_enter_applies_selected_layout);
  RUN_TEST(test_display_config_enter_on_current_layout_is_not_a_change);
  RUN_TEST(test_display_config_up_down_wraps_over_layouts);
  RUN_TEST(test_display_config_enter_without_layout_is_noop);
  RUN_TEST(test_display_config_back_returns_to_display_menu);
  RUN_TEST(test_power_config_up_down_wraps_over_rows);
  RUN_TEST(test_power_config_enter_cycles_off_timeout_row);
  RUN_TEST(test_power_config_cascade_rows_cycle_through_never);
  RUN_TEST(test_power_config_enter_cycles_auto_poweroff_row_through_minute_options);
  RUN_TEST(test_power_config_enter_without_config_is_noop);
  RUN_TEST(test_power_config_back_returns_to_power_menu);
  RUN_TEST(test_power_menu_up_down_wraps);
  RUN_TEST(test_power_menu_back_returns_to_main_menu_on_power);
  RUN_TEST(test_render_power_menu_lists_its_items);
  RUN_TEST(test_battery_screen_enter_and_back_return_to_power_menu);
  RUN_TEST(test_render_battery_screen_shows_the_status_it_was_given);
  RUN_TEST(test_render_battery_screen_without_status_shows_an_empty_one);
  RUN_TEST(test_forget_cell_opens_on_cancel);
  RUN_TEST(test_forget_cell_confirmed_reports_once);
  RUN_TEST(test_forget_cell_back_cancels);
  RUN_TEST(test_forget_cell_reopens_on_cancel);
  RUN_TEST(test_render_forget_cell_confirm);
  RUN_TEST(test_power_menu_item_labels);
  RUN_TEST(test_brightness_up_down_wraps_over_rows);
  RUN_TEST(test_brightness_enter_cycles_screen_row);
  RUN_TEST(test_brightness_enter_cycles_led_row);
  RUN_TEST(test_brightness_right_and_left_step_screen_row_by_ten);
  RUN_TEST(test_brightness_right_and_left_step_led_row_by_ten);
  RUN_TEST(test_brightness_left_right_stop_at_ends_without_a_change);
  RUN_TEST(test_left_right_do_nothing_outside_brightness);
  RUN_TEST(test_brightness_left_right_without_config_is_noop);
  RUN_TEST(test_stick_push_right_and_left_step_brightness);
  RUN_TEST(test_brightness_reentering_starts_at_first_row);
  RUN_TEST(test_brightness_enter_without_config_is_noop);
  RUN_TEST(test_brightness_back_returns_to_display_menu);
  RUN_TEST(test_enter_stick_deadzone_from_main_menu);
  RUN_TEST(test_stick_deadzone_defaults_to_three_percent);
  RUN_TEST(test_stick_deadzone_up_increases_and_wraps);
  RUN_TEST(test_stick_deadzone_down_decreases_and_wraps);
  RUN_TEST(test_stick_deadzone_changed_is_edge_triggered);
  RUN_TEST(test_stick_deadzone_back_returns_to_calibration_menu);
  RUN_TEST(test_render_stick_deadzone_shows_current_value);
  RUN_TEST(test_current_droid_name_defaults_to_none);
  RUN_TEST(test_current_droid_name_set_on_successful_switch);
  RUN_TEST(test_current_droid_name_unchanged_on_failed_switch);
  RUN_TEST(test_set_current_droid_name_seeds_it_directly);
  RUN_TEST(test_main_menu_item_labels);
  RUN_TEST(test_submenu_item_labels);
  RUN_TEST(test_render_inactive_leaves_screen_blank);
  RUN_TEST(test_render_main_menu_marks_selected_item);
  RUN_TEST(test_render_main_menu_scrolls_so_last_item_is_visible);
  RUN_TEST(test_render_main_menu_still_shows_first_item_when_scrolled_to_top);
  RUN_TEST(test_render_trigger_calibration_step_text);
  RUN_TEST(test_render_stick_calibration_awaiting_center_step_text);
  RUN_TEST(test_render_stick_calibration_rolling_step_text);
  RUN_TEST(test_render_stick_calibration_rolling_step_shows_partial_progress);
  RUN_TEST(test_render_stick_calibration_rolling_step_shows_done_once_enough_range);
  RUN_TEST(test_render_device_info);
  RUN_TEST(test_device_serial_low_defaults_then_reflects_what_was_set);
  RUN_TEST(test_render_factory_reset_confirm);
  RUN_TEST(test_render_submenus);
  RUN_TEST(test_render_display_config_shows_layouts_selection_and_current);
  RUN_TEST(test_render_display_config_without_layout_marks_none_current);
  RUN_TEST(test_has_current_droid_false_until_a_name_is_set);
  RUN_TEST(test_render_power_config_shows_rows_and_selection);
  RUN_TEST(test_render_power_config_without_config_shows_defaults);
  RUN_TEST(test_render_brightness_shows_rows_and_selection);
  RUN_TEST(test_render_brightness_without_config_shows_defaults);
  RUN_TEST(test_render_brightness_shows_sanitized_levels);
  RUN_TEST(test_render_switch_droid_list_empty);
  RUN_TEST(test_render_switch_droid_list_marks_selected);
  RUN_TEST(test_render_switch_droid_result);
  RUN_TEST(test_render_manage_droids_list_shows_add_new);
  RUN_TEST(test_render_manage_droids_enter_name_shows_highlight);
  RUN_TEST(test_render_manage_droids_enter_name_shows_dash_and_hints);
  RUN_TEST(test_render_manage_droids_enter_pan_id);
  RUN_TEST(test_render_switch_droid_result_variants);
  RUN_TEST(test_render_manage_droids_delete_confirm_shows_name);
  RUN_TEST(test_input_test_labels);
  RUN_TEST(test_only_the_input_test_screens_are_live);
  RUN_TEST(test_input_test_screens_open_and_back_out);
  RUN_TEST(test_tick_records_stick_reading);
  RUN_TEST(test_stick_does_not_navigate_on_stick_test);
  RUN_TEST(test_trigger_reading_is_recorded);
  RUN_TEST(test_imu_samples_tracked_only_on_motion_test);
  RUN_TEST(test_entering_and_enter_on_motion_test_reset_it);
  RUN_TEST(test_render_input_test_screens_from_menu);
  RUN_TEST(test_add_droid_with_encryption_saves_key);
  RUN_TEST(test_encryption_choice_up_toggles_and_back_cancels);
  RUN_TEST(test_add_key_entry_back_cancels_the_add);
  RUN_TEST(test_empty_or_blank_key_restarts_entry);
  RUN_TEST(test_digit_text_key_is_accepted);
  RUN_TEST(test_trailing_spaces_are_dropped_from_a_typed_key);
  RUN_TEST(test_add_droid_name_with_dash);
  RUN_TEST(test_link_key_with_dash_is_saved);
  RUN_TEST(test_enter_adds_a_character_and_never_finishes);
  RUN_TEST(test_stick_left_deletes_last_character_on_entry_screens);
  RUN_TEST(test_done_is_ignored_outside_text_entry);
  RUN_TEST(test_key_entry_takes_16_characters);
  RUN_TEST(test_droid_options_rows_wrap);
  RUN_TEST(test_turning_encryption_on_without_a_key_asks_for_one);
  RUN_TEST(test_encryption_toggle_keeps_the_key);
  RUN_TEST(test_set_link_key_row_replaces_key_and_enables);
  RUN_TEST(test_editing_the_current_droid_applies_it_now);
  RUN_TEST(test_editing_another_droid_does_not_touch_the_radio);
  RUN_TEST(test_switch_droid_result_still_returns_to_main_menu);
  RUN_TEST(test_switch_to_encrypted_droid_sends_key);
  RUN_TEST(test_switch_result_texts_for_encryption_failures);
  RUN_TEST(test_factory_reset_turns_encryption_off);
  RUN_TEST(test_render_encryption_choice);
  RUN_TEST(test_render_link_key_entry);
  RUN_TEST(test_render_droid_options);
  RUN_TEST(test_render_droid_options_full_length_key);
  RUN_TEST(test_render_droid_options_legacy_hex_key);
  RUN_TEST(test_rename_starts_from_the_saved_name);
  RUN_TEST(test_rename_saves_and_returns_to_options);
  RUN_TEST(test_renaming_the_current_droid_keeps_it_current);
  RUN_TEST(test_renaming_another_droid_leaves_the_current_name);
  RUN_TEST(test_rename_back_cancels_unchanged);
  RUN_TEST(test_rename_to_empty_is_refused);
  RUN_TEST(test_add_droid_with_empty_name_is_refused);
  RUN_TEST(test_adding_after_an_edit_is_not_an_edit);
  RUN_TEST(test_edit_pan_id_starts_from_the_saved_value);
  RUN_TEST(test_edit_pan_id_of_another_droid_saves_without_the_radio);
  RUN_TEST(test_edit_pan_id_of_the_current_droid_applies_it_now);
  RUN_TEST(test_edit_pan_id_to_empty_is_refused_and_back_cancels);
  RUN_TEST(test_render_edit_titles);
  RUN_TEST(test_add_espnow_droid_through_a_scan);
  RUN_TEST(test_add_espnow_droid_with_encryption);
  RUN_TEST(test_back_from_scan_cancels_the_add_and_stops_it);
  RUN_TEST(test_back_from_connection_choice_cancels_the_add);
  RUN_TEST(test_connection_choice_wraps);
  RUN_TEST(test_enter_while_scanning_with_nothing_found_waits);
  RUN_TEST(test_scan_selection_wraps_over_results);
  RUN_TEST(test_scan_without_a_scanner_finds_nothing);
  RUN_TEST(test_scan_screen_is_live);
  RUN_TEST(test_connection_choice_starts_on_the_droids_link);
  RUN_TEST(test_changing_the_current_droid_to_espnow_switches_radios);
  RUN_TEST(test_backing_out_of_a_connection_change_keeps_the_droid);
  RUN_TEST(test_changing_an_espnow_droid_to_xbee_asks_for_the_pan_id);
  RUN_TEST(test_find_droid_row_scans_again_for_an_espnow_droid);
  RUN_TEST(test_switch_to_an_espnow_droid);
  RUN_TEST(test_switch_to_an_espnow_droid_without_that_link);
  RUN_TEST(test_current_droid_changes_are_reported_once);
  RUN_TEST(test_factory_reset_forgets_every_link);
  RUN_TEST(test_render_connection_choice);
  RUN_TEST(test_render_connection_choice_without_an_xbee);
  RUN_TEST(test_render_scan_screen);
  RUN_TEST(test_render_scan_screen_scrolls);
  RUN_TEST(test_render_espnow_droid_options);
  RUN_TEST(test_switch_result_texts_for_espnow);
  RUN_TEST(test_add_bluetooth_droid_through_its_own_scanner);
  RUN_TEST(test_back_from_bluetooth_scan_stops_its_scanner);
  RUN_TEST(test_bluetooth_droid_options_skip_encryption);
  RUN_TEST(test_render_public_bluetooth_address_type);
  RUN_TEST(test_selected_option_is_clamped_to_the_droids_rows);
  RUN_TEST(test_selected_option_without_droids_is_rename);
  RUN_TEST(test_changing_the_current_droid_to_bluetooth_switches_radios);
  RUN_TEST(test_find_droid_row_rescans_a_bluetooth_droid);
  RUN_TEST(test_switch_to_a_bluetooth_droid);
  RUN_TEST(test_droid_options_rows_by_link);
  RUN_TEST(test_render_device_info_mac);
  RUN_TEST(test_diagnostics_opens_on_the_first_page);
  RUN_TEST(test_diagnostics_up_down_page_and_wrap);
  RUN_TEST(test_diagnostics_enter_goes_back_except_on_totals);
  RUN_TEST(test_diagnostics_clear_takes_two_presses);
  RUN_TEST(test_diagnostics_paging_or_leaving_cancels_clear);
  RUN_TEST(test_render_diagnostics_from_the_view);
  return UNITY_END();
}
