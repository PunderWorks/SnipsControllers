---
title: Getting Started
order: 10
description: Initial setup, firmware flashing, power gestures, mandatory stick and trigger calibration, hardware tests, and pairing your first droid.
---

# Getting Started

Follow this guide when bringing up a newly assembled Snips controller or updating an existing one.

## 1. Install or Update Firmware

1. Open the **[Snips Firmware Installer](https://punderworks.github.io/SnipsControllers/)** in Chrome or Edge.
2. Turn the controller on (short-press the power button) and plug it into your computer with a USB-C data cable.
3. Click **Install** and select the ESP32-S3 serial port when prompted. Updating over USB preserves your saved droids, calibration, display layout, and power settings.

> **Blank board or unresponsive USB port?** Hold `SW_BOOT1` while pressing the power button to force USB download mode, then flash from the web installer or run `pio run -t upload` from a PlatformIO checkout.

## 2. Power On, Menu & Power Off

Snips uses a soft power latch controlled by the rear power button:

| Gesture | Action |
|---|---|
| **Short press** (while off) | Powers the controller on and plays the CRT + scissor-snip boot animation |
| **Double-press** (while on) | Opens or closes the on-device menu (two short presses, each ≤500 ms, within 400 ms) |
| **Hold for 3 seconds** (while on) | Sends a clean shutdown flag to the droid, plays the "Bye!" CRT collapse animation, and powers off |

![Snips boot screen](images/oled-boot.png)

## 3. First-Time Calibration (Required)

Before driving a droid, calibrate both the thumbstick and the Hall-effect trigger. While inside any menu screen, **all droid control outputs are safely locked out** (see [Safety Features](user-guide.md#safety-features)).

Open the menu by **double-pressing the power button**, scroll down to **Calibration** (using `LeftUp`/`LeftDown` or the thumbstick), and click the thumbstick (`StickClick`) to enter.

### Stick Calibration

1. Select **Stick Calibration**.
2. Leave the thumbstick centered at rest and press **`Macro1`**.
3. Rotate the thumbstick all the way around its outer rim 3 full times so it reaches all four extremes (`4 of 4 sides done`), then return it to center and press **`Macro1`** to save.
   - Calibration requires at least 300 raw ADC counts of travel from center on all four sides before `Macro1` will complete, preventing an accidental tap from saving a tiny range.
4. Optionally adjust **Calibration > Stick Deadzone** (`0%`, `3%`, `5%`, `8%`, `12%`, `15%`, `20%`; defaults to `3%`) using `LeftUp`/`LeftDown` or the stick.

### Trigger Calibration

> **Required after assembly or magnet changes:** The Hall sensor can read either rising or falling voltage depending on which pole of the 2×2 mm magnet faces the board. Trigger calibration learns both the resting reading and polarity automatically.

1. Select **Calibration > Trigger Calibration**.
2. With the trigger completely released, press **`Macro1`**.
3. Pull the trigger all the way down to its stop, hold it there, and press **`Macro1`** to save.

## 4. Verify Hardware (`Tests` Menu)

Open **Tests** from the main menu to check every input before closing the shell or driving a droid:

- **Button Test:** Press each face button (`Macro1`–`Macro6`), `LeftUp`/`LeftDown`, `RightUp`/`RightDown`, and `StickClick`. The screen displays the name of the last pressed button. Press **`Bumper`** to exit (which tests `Bumper` itself).
- **Stick Test:** Shows calibrated `X`/`Y` percentages (`-100%`..`+100%`), raw ADC values, and a live 2D dot grid. Confirm all four corners reach `±100%` cleanly and return to `0%` at rest.
- **Trigger Test:** Shows pull `0%`..`100%`, raw ADC count, and a live bar graph. Confirm `0%` at rest and `100%` at full pull.
- **Motion Test:** Displays live X/Y/Z acceleration in `g`, total & peak `g`, pitch/roll degrees, relative yaw, and gyro `dps`. Press `StickClick` to reset yaw/peak `g`, or `Bumper` to exit.

## 5. Pair Your First Droid

Snips supports up to 8 saved droids, each configured with its own link type.

1. Open **Manage Droids > + Add New**.
2. **Name:** Enter a droid name (up to 16 characters):
   - `LeftUp`/`LeftDown` (or stick Up/Down): scroll characters
   - `StickClick`: append the highlighted character
   - Stick Left: delete the last character
   - `Macro1`: finish and advance
3. **Connection:** Choose **XBee**, **ESP-NOW**, or **Bluetooth**:
   - **XBee:** Enter the 16-hex-digit (or short) **PAN ID** matching your droid (e.g., `4133` matches `0000000000004133`), then choose whether **Encryption** is Off or On. If On, enter the shared Link Key (up to 32 text characters, converted to hex for XBee `KY`).
   - **ESP-NOW:** Snips scans for nearby receivers advertising the Snips probe protocol. Pick your droid from the list (shown with its Wi-Fi channel), then choose Off or On for **Encryption** (LMK link key). If your receiver uses an allowlist, read your controller's Wi-Fi MAC under **Device Info**.
   - **Bluetooth:** Snips scans for BLE peripherals advertising the Snips GATT service. Pick your droid from the list.
4. Once saved, open **Switch Droid** from the main menu and select your droid to connect.

When the droid replies with downlinks, the status screen transitions from **Searching...** to your live droid telemetry and the Status LED stops blinking and turns steady.

## 6. Next Steps

- Read the [User Guide](user-guide.md) for safety behavior, screen layouts, battery/cell learning, and power settings.
- If you are building your own receiver instead of using Amidala, see [Wireless Protocol](wireless-protocol.md).
