---
title: User Guide
order: 20
description: Complete operation manual for Snips Controllers — physical controls, menu navigation, safety lockouts, OLED screen layouts, Status LED meanings, power management, and custom receiver integration.
---

# User Guide

## Physical Controls

Each Snips controller provides 12 digital inputs, a Hall-effect analog trigger, a Hall/TMR thumbstick, and a dedicated power button:

| Input | Type | Notes |
|---|---|---|
| **Face buttons (`Macro1`–`Macro6`)** | 6 digital buttons | Numbered 1–6 on the top face; `Macro1` also confirms calibration and finishes text entry |
| **Left side pair (`LeftUp`, `LeftDown`)** | 2 digital buttons | Thumb/index side pair; also scrolls menus up/down |
| **Right side pair (`RightUp`, `RightDown`)** | 2 digital buttons | Opposite side pair |
| **Bumper (`Bumper`)** | 1 digital button | Top front index button; acts as **Back** inside menus |
| **Thumbstick (`X`, `Y`, `StickClick`)** | 2-axis analog + click | Square-mapped `-100..100` axes; click selects items in menus |
| **Analog Trigger** | Linear Hall-effect (`0..100`) | Proportional pull sensor |
| **Power button** | Soft-latch button | Short press: power on · Double-press: menu · 3 s hold: power off |

When paired with **Amidala**, every digital button (including `StickClick` and `Bumper`) supports single-press, double-press, long-press, and alt-button combinations — giving up to **52 programmable actions per controller**.

---

## Menu Navigation

Double-press the **power button** at any time while powered on to open or close the menu.

![Snips Main Menu](images/oled-menu-main.png)

| Action | Control |
|---|---|
| **Open / close menu** | Double-press the **Power** button |
| **Move cursor / scroll list** | `LeftUp` / `LeftDown`, or push thumbstick Up / Down |
| **Select / toggle / cycle** | `StickClick` (`Macro1` on Calibration screens) |
| **Go back one screen** | `Bumper` |
| **Brightness step** | Thumbstick Left / Right (or `StickClick` to cycle) |
| **Text entry** | Up/Down: pick character · `StickClick`: append · Stick Left: backspace · `Macro1`: done |

---

## Safety Features

Snips is designed for crowded convention floors where unintended droid movement cannot happen.

### Menu Control Lockout

Whenever the on-device menu is open — whether you are switching droids, calibrating the stick/trigger, or waving the controller in Motion Test — **all droid control inputs are held at neutral**:

- All 12 digital button bits are cleared (`0`).
- Trigger reads `0`.
- Stick `X` and `Y` read `0` (centered).
- IMU pitch, roll, and gyro rates are marked invalid (`0`).
- Uplinks continue sending on the normal 50 ms schedule (with battery, charge state, and flags intact) so your droid does not drop the link or lose status-screen downlinks.

**Post-menu rest check:** After you close the menu, controls remain locked until **every button is released** and both the calibrated **stick and trigger return to rest (≤5%)**. That guarantees the `Bumper` press that closed the menu, or a thumbstick held from scrolling, can never surge the droid the moment the menu shuts. *(Uncalibrated inputs are excluded from the rest check so an uncalibrated trigger cannot permanently lock out the controller.)*

### Clean Shutdown Signaling

Holding the power button for 3 seconds (or triggering an idle auto power-off) sets the **shutting-down flag** on the final uplinks and plays the goodbye animation before releasing the power latch, so your droid marks the controller offline immediately instead of waiting for a connection timeout.

![Snips Shutdown Screen](images/oled-shutdown.png)

### Low-Battery Protection

Because Snips uses a single Li-ion cell without a dedicated fuel-gauge cutoff IC, the firmware enforces two protective thresholds:

- **≤10% (Warning):** The top-bar battery icon and the RGB Status LED blink together every 2 seconds as an early heads-up. Driving continues normally.
- **≤5% for 3 seconds (Safe-Shutdown Countdown):** The controller forces the OLED on, puts the XBee to sleep to preserve margin, and displays a **30-second countdown** before powering itself off cleanly. Plugging in a USB-C charger cancels the countdown immediately.
- **Boot-time empty check:** If a cell is already ≤5% at power-on, Snips displays **Battery Empty / Please charge** and shuts back down at once.

![Low Battery Countdown](images/oled-low-battery.png)

### Charger Fault Detection & Watchdog

- **Latched Charger Fault:** If the `bq25185` charger reports a latched fault (over-current, safety timer expired, or resistor pin fault), Snips displays **Charging Fault! / Unplug & replug charger** and turns the Status LED steady red. Unplugging and replugging USB-C clears the hardware latch.
- **Hardware Loop Watchdog:** An ESP32 task watchdog guards the main loop. Because USB `RXD0` can hold the power latch high if firmware ever hangs, the watchdog automatically reboots the controller to recover.

---

## Status Screen & Display Options

While running normally, the OLED shows a shared top bar, a middle status area, and a bottom readout bar.

### Top Bar & Overlays

- **Left:** Active radio icon (**Z** = XBee, Wi-Fi = ESP-NOW, Bluetooth icon = BLE), **0–4 signal bars**, and an inverted **`L` / `R` / `?`** handedness badge reported by the receiver.
- **Center:** Mode icons when active on the droid — **MUSE** (musical note) and **Auto-Dome** (dome icon).
- **Right:** Controller battery percentage (or `USB` when a USB host is connected and not charging), charging lightning bolt when charging, and 4-segment battery icon.

Special states override the middle area automatically across all layouts:

| Searching (no downlink for 5 s) | E-Stop Active (flashing banner) | Sequence Playing |
|---|---|---|
| ![Searching](images/oled-status-searching.png) | ![E-Stop](images/oled-status-estop.png) | ![Sequence](images/oled-status-sequence.png) |

### Screen Layouts (`Display > Configuration`)

Pick your preferred layout under **Display > Configuration** (`*` marks the active layout):

| Layout | Description | Preview |
|---|---|---|
| **Status bars** *(default)* | Large centered droid name, droid battery below, speaker icon + volume on bottom left, gauge icon + throttle (or lock + `OFF` when motors disabled) on bottom right | ![Status Bars](images/oled-status-bars.png) |
| **Throttle first** | Large numeric throttle percentage with a full-width bar (or `LOCKED`), droid name above, 10-bar volume meter bottom left, droid battery bottom right | ![Throttle First](images/oled-status-throttle.png) |
| **Side gauges** | Vertical volume bar on the left edge, vertical throttle bar on the right edge, droid name & battery centered, numeric readouts at bottom | ![Side Gauges](images/oled-status-side-gauges.png) |
| **Snips logo** | Status bars layout with the Snips scissors logo displayed beside the droid name | ![Snips Logo](images/oled-status-logo.png) |

### Brightness (`Display > Brightness`)

Adjust **Screen** (default `80%`) and **LED** (default `10%`) independently from `10%` to `100%` in `10%` steps using Left/Right on the stick (or `StickClick` to cycle).

> **Why LED defaults to 10%:** Driving the onboard `SK6812` RGB LED at full brightness draws ~12–24 mA (a significant share of the controller's ~100 mA budget) and is very bright through the rear light pipe at night. `100%` is already capped at roughly 30% hardware duty for comfort and battery life.

---

## Status LED Reference

The RGB Status LED shines out of the rear light pipe beside the USB-C port:

| Color | Pattern | Meaning |
|---|---|---|
| **Green** | Steady | Battery ≥50%, droid connected |
| **Green** | Blinking | Battery ≥50%, searching for droid |
| **Yellow** | Steady | Battery 26–49%, droid connected |
| **Yellow** | Blinking | Battery 26–49%, searching for droid |
| **Red** | Steady | Battery ≤25% (connected) **or** latched charger fault |
| **Red** | Blinking | Battery ≤25% (searching) **or** ≤10% low-battery warning / countdown |
| **Orange** | Steady | Charging over USB-C |

---

## Managing & Switching Droids

- **Switch Droid:** Lists up to 8 saved droids. Select one to switch radios (only one wireless radio is active at a time), apply its PAN ID / address / link key, and reconnect.
- **Manage Droids:** Select any saved droid to **Rename**, change **Connect** (`XBee`, `ESP-NOW`, `Bluetooth`), update **PAN ID / Find droid**, toggle **Encryption** (`XBee` / `ESP-NOW`), view or **Set link key** (shows both text and XCTU-compatible hex), or **Delete** the droid.

---

## Power, Battery & Cell Learning

### Live Battery Telemetry (`Power > Battery`)

On boards fitted with the `INA226` current sensor, **Power > Battery** shows live state-of-charge percentage, cell voltage, instantaneous and average charge/discharge current (`mA`), estimated runtime or time to full, and the learned cell capacity (`mAh`) plus sample count.

![Battery Status](images/oled-battery-status.png)

### Automatic Cell Learning (`Power > Forget Learned Cell`)

Snips continuously learns your cells' real **capacity (mAh)** and **internal resistance (Ω)** across power cycles and cell swaps (assuming you reuse similar cells, such as 1300 mAh Keeppower 14500s). Until enough full-to-partial discharge cycles are observed, it starts from a 1300 mAh / 0.20 Ω baseline.

If you permanently switch to a different cell chemistry or capacity (for example, moving from a 14500 cell to a smaller pouch cell), run **Power > Forget Learned Cell** so the gauge learns the new cell type immediately.

### Idle Sleep & Auto Power-Off (`Power > Power Management`)

Configure three independent timeouts (each cycles through `5s`, `10s`, `15s`, `30s`, `60s`, `Never`; **Auto off** cycles `1m`, `5m`, `10m`, `15m`, `Never`, defaulting to `5m`):

1. **OLED Off:** Turns off the display after inactivity while keeping the radio active.
2. **XBee sleep:** Puts the active radio to sleep after the OLED-off stage. When both the OLED is off and the XBee is asleep (and not on USB host/charging), the ESP32 enters **light sleep** between 100 ms polling ticks — waking instantly on any button press, power button press, or accelerometer motion, and sampling stick/trigger every 100 ms.
3. **Auto off:** Fully powers down the controller after total inactivity (even if OLED Off / XBee sleep are set to `Never`).

---

## Device Info & Factory Reset

- **Device Info:** Shows the XBee serial low (`SL`, 8 hex digits), the ESP32-S3 Wi-Fi MAC (`12` hex digits — useful for ESP-NOW receiver allowlists), and the firmware version.
- **Factory Reset:** Asks for explicit confirmation (`Cancel` is selected by default) before clearing saved droids, stick/trigger calibration, deadzone, learned cell profile, and diagnostics history.

---

## Using Snips with Your Own Control System

While Snips is **designed to work seamlessly with Amidala**, nothing in the over-the-air protocol requires Amidala. Any microcontroller, bridge board, or computer with an XBee 3 (Zigbee API mode), ESP32 (ESP-NOW), or Bluetooth LE adapter can receive Snips input directly:

- Snips sends a compact **17-byte Uplink** every 50 ms (and immediately on input changes, throttled to ≥25 ms) carrying the 12-button bitmask, analog trigger (`0–100`), squared stick `X`/`Y` (`-100..100`), controller battery & charge state, shutdown flag, and 6-axis IMU pitch/roll/gyro rates.
- Your receiver can optionally send back a **23-byte Downlink** (at least once every 5 seconds to keep the "connected" state alive) to populate handedness, volume, throttle cap, droid battery, E-stop/MUSE/Auto-Dome/Motors-Disabled indicators, and active sequence name + progress bar on the controller's OLED.

See the full byte-level specification in **[Wireless Protocol](wireless-protocol.md)**.
