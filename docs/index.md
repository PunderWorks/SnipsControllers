---
title: Overview
order: 0
description: Documentation for the Snips Controllers — compact wireless handheld controllers designed for Amidala and usable with any custom droid or robotics control system.
---

# Snips Controllers

Snips are compact, dual handheld wireless controllers built for droid operation at public events and conventions. **Designed to work natively with [Amidala](https://github.com/PunderWorks/Amidala), they use an open wireless protocol so they can also integrate with any custom control system or receiver.**

![A pair of assembled Snips controllers](../assets/snips-assembled.jpg)

## Key Capabilities

- **13 inputs per controller:** 6 face buttons (`Macro1`–`Macro6`), 4 side buttons (`LeftUp`/`LeftDown`, `RightUp`/`RightDown`), 1 digital bumper (`Bumper`), 1 thumbstick click (`StickClick`), a Hall-effect analog trigger, and a GuliKit Hall-effect or TMR thumbstick (zero potentiometer drift).
- **Up to 52 actions per hand with Amidala:** Every button supports single-press, double-press, long-press, and alt-button combinations in Amidala.
- **Onboard 6-axis IMU:** Reports pitch, roll, and 3-axis angular rates for motion-driven features.
- **Three wireless transports:** Long-range Zigbee 3.0 via the optional **XBee Carrier** (with optional link-key encryption), plus built-in **ESP-NOW** and **Bluetooth LE** on the ESP32-S3 with no extra radio hardware required.
- **Multi-droid switching:** Save up to 8 droids, each with its own radio link and address/PAN settings, and switch between them on the controller.
- **0.96" 128×64 OLED & RGB Status LED:** Real-time link bars, handedness, controller & droid battery levels, volume, throttle, E-stop, active sequences, and a full on-device menu system.
- **Safety built in:** Entering the on-device menu automatically locks out all droid control inputs until the menu closes *and* every button, stick axis, and trigger returns to rest. Low-battery protection, clean shutdown signaling, and a hardware loop watchdog protect both the controller and your droid.
- **Swappable 14500 or pouch Li-ion battery:** USB-C charging built in, automatic cell capacity and internal-resistance learning, and an optional R2-D2 carrying case holding both controllers plus four spare 14500 cells.

![Snips boot screen](images/oled-boot.png) ![Snips Status Bars screen](images/oled-status-bars.png)

## Documentation Map

| Guide | What it covers |
|---|---|
| [Getting Started](getting-started.md) | Firmware installation, power gestures, first-time calibration, hardware self-tests, and pairing your first droid |
| [User Guide](user-guide.md) | Physical controls, menu navigation, safety lockouts, OLED layouts, Status LED codes, multi-droid management, battery & power management |
| [Diagnostics & Troubleshooting](diagnostics.md) | Cable-free on-device diagnostics, XBee association (`AI`) codes, USB serial commands, and common fixes |
| [Wireless Protocol](wireless-protocol.md) | The 17-byte uplink, 23-byte downlink, and XBee / ESP-NOW / BLE transport spec for Amidala and custom receivers |

## Hardware & Build Resources

- **Firmware Installer (Chrome / Edge):** [Snips Firmware Installer](https://punderworks.github.io/SnipsControllers/)
- **Shell & Assembly:** [Parts list and V2 assembly guide](../shell/v2.x/ASSEMBLY.md)
- **Carrying Case:** [R2-D2 carrying case V2](../case/v2/README.md)
- **PCB & Pinout:** [V2 PCB design notes](../PCB/v2.x/snips/README.md) and [GPIO table](../PCB/v2.x/snips/GPIO_table.md)
