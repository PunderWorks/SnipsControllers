#pragma once

#include <cstdint>

// TI INA226 current and power monitor (U_ISENSE1 on the V2 board, added
// in PCB #175; the first V2 boards don't have it). Values from the TI
// datasheet SBOS547C, in PCB/v2.x/snips/datasheets/. It reads the
// cell's current through R_SHUNT1 (20 mOhm, between Q_REV1 and the
// charger's BAT pin) and the cell voltage (VBUS is wired to VBAT, the
// battery side of the shunt). IN+ is on the cell side, so a positive
// shunt voltage is current leaving the cell: discharge.
namespace Ina226 {

// A0 and A1 on GND (Table 7-1: 1000000).
constexpr uint8_t kI2cAddress = 0x40;

// Register pointers (Table 7-1, register set).
constexpr uint8_t kRegConfig = 0x00;
constexpr uint8_t kRegShuntVoltage = 0x01;
constexpr uint8_t kRegBusVoltage = 0x02;
constexpr uint8_t kRegManufacturerId = 0xFE;
constexpr uint8_t kRegDieId = 0xFF;

// Identification (7.1.9, 7.1.10): "TI" in ASCII, and the die ID, 2260 or
// 2261 depending on where the die was made, so only its top 12 bits are
// checked.
constexpr uint16_t kManufacturerId = 0x5449;
constexpr uint16_t kDieIdMask = 0xFFF0;
constexpr uint16_t kDieId = 0x2260;

// Configuration register fields (Table 7-2 to 7-6). D14 is reserved and
// reads 1, so it's written as 1.
constexpr uint16_t kConfigReserved = 0x4000;
constexpr uint16_t kConfigAvg16 = 0x2 << 9;
constexpr uint16_t kConfigAvg128 = 0x4 << 9;
constexpr uint16_t kConfigBusConv1100us = 0x4 << 6;
constexpr uint16_t kConfigShuntConv1100us = 0x4 << 3;
constexpr uint16_t kConfigShuntAndBusContinuous = 0x7;

// At power-on: 16 averages, so one reading (16 x 2.2 ms = 35 ms) settles
// quickly enough for the boot reading that anchors the battery level.
constexpr uint16_t kBootConfig = kConfigReserved | kConfigAvg16 |
                                 kConfigBusConv1100us |
                                 kConfigShuntConv1100us |
                                 kConfigShuntAndBusContinuous;
// How long to wait after writing kBootConfig before the first reading.
constexpr unsigned long kBootSettleMs = 40;

// While running: 128 averages, a new reading every 282 ms
// (128 x 2.2 ms), which averages over the radios' transmit bursts.
constexpr uint16_t kRunConfig = kConfigReserved | kConfigAvg128 |
                                kConfigBusConv1100us |
                                kConfigShuntConv1100us |
                                kConfigShuntAndBusContinuous;

// Register LSBs (7.1.2, 7.1.3).
constexpr float kShuntLsbMicrovolts = 2.5f;
constexpr float kBusLsbMillivolts = 1.25f;

// R_SHUNT1 (PCB/v2.x/snips/stackup/board.kdl).
constexpr float kShuntMilliohms = 20.0f;

}  // namespace Ina226
