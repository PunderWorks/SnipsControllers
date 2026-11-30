#pragma once

// Raw GPIO pin assignments for the Snips Controller. Values here are
// Arduino GPIO numbers (e.g. 16 means GPIO16), not the module's physical
// pin numbers used in the PCB docs.
//
// A 1:1 mirror of PCB/v2.x/snips/GPIO_table.md (ESP32-S3-MINI-1U); the
// XBee is on an optional carrier board, over UART. Cross-reference the GPIO
// table for the physical-pin-to-GPIO mapping, reserved pins, and the
// rationale behind each assignment.

namespace PinAssignment {

// Printed at boot, so the serial log shows which pin map was flashed.
constexpr const char *kBoardName = "V2";

// ---- UART (XBee carrier, pads 1-6)----------------------------------------
// The ESP32 transmits on the XBee's DIN and receives on its DOUT. CTS is
// the XBee's output (low = ready); RTS is its input. With no carrier fitted
// these float, so the transport pulls CTS, DOUT and ON/SLEEP up and treats
// CTS high as "no XBee" (see xbee_uart.h).
constexpr int kXbeeUartTx = 35;   // carrier pad 2, XBee DIN
constexpr int kXbeeUartRx = 36;   // carrier pad 3, XBee DOUT
constexpr int kXbeeCts = 34;      // carrier pad 1
constexpr int kXbeeRts = 39;      // carrier pad 4
constexpr int kXbeeOnSleep = 41;  // carrier pad 5
// Carrier pad 6. Drive open drain only: low, or released (input). The
// pull-up is on the carrier.
constexpr int kXbeeReset = 42;
// Carrier pad 7, XBee DTR/SLEEP_RQ. Low = stay awake; set it as one of the
// first instructions in setup().
constexpr int kXbeeSleepRq = 1;

// ---- I2C (OLED, ICM-42670-P IMU) ------------------------------------------
constexpr int kI2cSda = 12;
constexpr int kI2cScl = 13;

// ---- IMU interrupt (ICM-42670-P INT1) --------------------------------------
constexpr int kAccelInterrupt = 37;

// ---- ADC1 (analog trigger, thumbstick, battery sense) -----------------------
constexpr int kAnalogTrigger = 9;
constexpr int kThumbstickX = 7;
constexpr int kThumbstickY = 6;
constexpr int kVsysSense = 10;  // divide-by-3

// ---- Digital buttons -------------------------------------------------------
// "Vol" and "Trigger" up/down are two generic, symmetric button pairs; what
// each pair does is assigned by Amidala. One bumper.
constexpr int kVolUp = 38;
constexpr int kVolDown = 40;
constexpr int kTriggerUp = 33;
constexpr int kTriggerDown = 18;
constexpr int kDigitalTrigger = 47;  // bumper
constexpr int kThumbstickClick = 17;
constexpr int kMacro1 = 16;
constexpr int kMacro2 = 5;
constexpr int kMacro3 = 4;
constexpr int kMacro4 = 11;
constexpr int kMacro5 = 8;
constexpr int kMacro6 = 2;

// ---- Power -------------------------------------------------------------------
// RTC-domain pin (see PCB/v2.x/snips/GPIO_table.md's module rules).
constexpr int kPowerButtonSense = 21;
// RXD0. Its pull-up holds the latch through any reset or USB upload.
// Firmware drives it high early in boot and low to power off, and must
// never start UART0 receive on it (Serial is native USB, so it doesn't).
constexpr int kPowerLatchHold = 44;

// ---- Charging (bq25185) ----------------------------------------------------
constexpr int kChargeStat1 = 15;
constexpr int kChargeStat2 = 14;

// ---- RGB status LED (SK6812, RMT-driven) -------------------------------------
// Moved off TXD0, which prints the boot log.
constexpr int kRgbLedData = 48;

}  // namespace PinAssignment
