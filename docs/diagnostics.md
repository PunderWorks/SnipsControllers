---
title: Diagnostics & Troubleshooting
order: 30
description: How to read Snips's cable-free on-device diagnostics, XBee association status codes, USB serial bench commands, and solutions to common issues.
---

# Diagnostics & Troubleshooting

Snips logs link health, XBee resets, lowest battery voltage, and unexpected shutdown reasons persistently so you can diagnose convention-floor issues right from the controller — no laptop or USB cable needed.

## On-Device Diagnostics (`Diagnostics` Menu)

Open **Diagnostics** from the main menu and scroll through the four pages with `LeftUp`/`LeftDown` (or the stick):

![Diagnostics Session Page](images/oled-diagnostics-session.png)

### Page 1 — `This session` (1/4)

Live counters since the controller was switched on:
- **Uptime:** Elapsed time (`45s`, `2m05s`, `1h23m`).
- **Link:** Active transport (`XBee`, `ESP-NOW`, or `Bluetooth`).
- **Drops:** Number of times a connected droid went quiet for >5 seconds while the radio was awake.
- **Longest gap:** Longest single downlink outage after a drop.
- **XBee hung:** Count of XBee watchdog hardware resets caused by the module failing to answer UART commands.
- **Low battery:** Lowest cell voltage recorded during this session.

### Page 2 — `XBee` (2/4)

Live XBee module status (shows `Not fitted` if no carrier is detected, or `AI: no answer` while the XBee is sleeping):
- **AI (Association Indication):** Live Zigbee join status code queried from the module:

| `AI` Code | Meaning |
|---|---|
| `00` | Joined to PAN successfully |
| `21` | Scan found no PANs |
| `22` | No valid PAN matching scan channels (`SC`) and PAN ID (`ID`) |
| `23` | Valid PAN found, but joining is currently disabled on the coordinator |
| `24` | No joinable beacons found |
| `27` | Join attempt failed |
| `2A` / `2B` | Coordinator start failed / checking for existing coordinator |
| `40` / `41` | Secure join in progress (waiting for / received new link key) |
| `44` | Secure join failed to receive link key |
| `AB` | Joined device did not respond |
| `AD` / `AF` | Preconfigured link key missing or rejected by trust center |
| `FF` | Initializing, no status yet |

- **Resets this session:** Split into **Hung** (module stopped responding) and **Quiet** (module responded on UART, but no droid downlinks arrived within the watchdog window).

### Page 3 — `Last session` (3/4)

Summarizes the previous power-on session and how it ended (`Ended: ...`):

| End Cause | Meaning |
|---|---|
| `Powered off` | Normal shutdown (3 s power-button hold, idle auto-off, or low-battery shutdown) |
| `Power lost` | Supply dropped unexpectedly without a clean shutdown (cell popped loose, brownout outside detector, or latch drop) |
| `Brownout` | ESP32 brownout detector tripped from low/sagging supply voltage |
| `Watchdog` | Hardware or task watchdog triggered a reboot |
| `Crash` | Firmware panic / exception |
| `Restarted` | Software-initiated restart |
| `Reset` | External / USB upload reset |

### Page 4 — `Since clear` (4/4)

Cumulative totals across sessions (including the current session): total sessions, drops, longest gap, XBee hung/quiet resets, power-lost count, brownout/crash count, and all-time lowest battery voltage.
- Press **`StickClick`** once to arm clearing (`Enter again: clear`), then press **`StickClick`** a second time to zero all stored counters. Pressing Up, Down, or `Bumper` cancels.

---

## USB Serial Bench Commands

Connect over USB-C at **115200 baud** (`ARDUINO_USB_CDC_ON_BOOT=1` uses the native USB port) and send a newline-terminated command:

| Command | Action |
|---|---|
| `debug` | Toggles verbose bring-up telemetry (once-per-second battery/stick/trigger/IMU/power state, button edges, power-state transitions, and incoming downlinks). Resets to off at reboot. |
| `battery` | Prints raw ADC count, calibrated sense pin millivolts, computed `VSYS` voltage, and reported battery percentage (useful for checking against a multimeter). |
| `xbee` | Queries and prints the XBee's `AI` join code & description, operating/configured PAN IDs, channel, 16-bit network address, and encryption setting. |
| `hang` | Intentionally stops feeding the loop watchdog so you can verify the watchdog reboots the board cleanly. |

---

## Troubleshooting

### Stuck on `Searching...` (Status LED blinking)
1. Confirm the correct droid is selected under **Switch Droid**.
2. Open **Diagnostics > XBee** (if using XBee):
   - `AI 21` / `22` / `24`: Verify the droid's receiver is powered on, in range, and configured with the matching PAN ID.
   - `AI 44` / `AD` / `AF`: Check that **Encryption** and the **Link key** match the coordinator/receiver.
3. For **ESP-NOW**: Confirm your receiver accepts this controller's Wi-Fi MAC shown in **Device Info**, and check that both devices share the same Wi-Fi channel shown in **Manage Droids**.
4. Remember: the controller requires at least one **Downlink** packet every 5 seconds to show **Connected** (even if Uplinks are being received).

### Trigger reads stuck at 100%, inverted, or jittery
- Re-run **Calibration > Trigger Calibration**. Pulling vs. releasing can invert depending on magnet orientation, and Trigger Calibration learns whichever polarity your magnet has.
- Make sure the trigger springs cleanly back to its mechanical stop without rubbing the shell.

### Controls stop responding right after closing the menu
- This is the **Menu Control Lockout** safety feature working as intended. Release every button, let the thumbstick center, and let the trigger return fully to rest (`≤5%`). If a stick or trigger wasn't calibrated yet or has physical friction keeping it >5% off rest, re-run **Calibration**.

### Screen shows `Charging Fault! / Unplug & replug charger`
- The `bq25185` charger latched a hardware fault (for example, safety timer expiration or over-current). Unplug the USB-C cable completely and plug it back in to reset the charger.

### Board won't flash or enter USB download mode
- Hold **`SW_BOOT1`** on the PCB while pressing the **Power** button, then click **Install** in the [Firmware Installer](https://punderworks.github.io/SnipsControllers/) or run `pio run -t upload`.
- Note that while a USB host is connected, the controller intentionally suppresses ESP32 light sleep so the USB serial link stays alive.
