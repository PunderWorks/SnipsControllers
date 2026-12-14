<p align="center">
  <img src="graphics/snips-logo.png" alt="Snips Controllers logo" width="200">
</p>

<h1 align="center">The Snips Controllers</h1>

<p align="center">
  Wireless handheld controllers for droid operation — designed to work natively with
  <a href="https://github.com/PunderWorks/Amidala">Amidala</a>, and usable with any custom control system via an open wireless protocol.
</p>

<p align="center">
  <a href="https://github.com/PunderWorks/SnipsControllers/actions/workflows/ci.yml">
    <img src="https://github.com/PunderWorks/SnipsControllers/actions/workflows/ci.yml/badge.svg" alt="CI status">
  </a>
</p>

<div align="center">
  <table>
    <tr>
      <td align="center">
        <a href="https://www.pcbway.com/project/shareproject/Snips_Controllers_Tiny_controllers_for_your_controlling_a_droid_80f3f5b7.html">
          <img src="https://www.pcbway.com/project/img/images/frompcbway-1220.png" alt="Snips V2 board from PCBWay">
        </a>
        <br>
        <strong>Snips V2 board</strong>
      </td>
      <td align="center">
        <a href="https://www.pcbway.com/project/shareproject/XBee_Carrier_Board_for_Snips_Controllers_4acf3fac.html">
          <img src="https://www.pcbway.com/project/img/images/frompcbway-1220.png" alt="XBee carrier board from PCBWay">
        </a>
        <br>
        <strong>XBee carrier board</strong>
      </td>
    </tr>
  </table>
  <p>Each controller needs one of each.</p>
</div>

<p align="center">
  <strong><a href="https://punderworks.github.io/SnipsControllers/">Install or update the firmware</a></strong>
  from your browser: no tools needed (see <a href="#updating-the-firmware">Updating the firmware</a>).
  &middot;
  <a href="https://punderworks.com/boards/snips/">Product &amp; interactive screen preview on PunderWorks</a>
</p>

<p align="center">
  <img src="assets/snips-assembled.jpg" alt="A pair of assembled Snips controllers in grey printed shells, each with a thumbstick, six numbered buttons, an OLED screen and a wrist strap" width="600">
</p>

## Status

**V2 prototypes are built and working.** The V2 board has passed bring-up, and two controllers are assembled in the
[v2.x shell](shell). See [PCB/v2.x/snips/README.md](PCB/v2.x/snips/README.md) for the hardware writeup and
[case/](case) for the carrying case. To build a pair, see the
[parts list and assembly guide](shell/v2.x/ASSEMBLY.md). Once the controllers have been validated, we'll start ordering larger runs and make
them available for people to buy.

## What they are

The Snips controllers are dual small handheld controllers for driving your droid
builds. These controllers are intended to be small, but powerful controllers that
can be configured via Amidala to do whatever you prefer to do.

## What they offer

- **13 inputs per controller:** 6 face buttons, 4 side buttons, 1 bumper, thumbstick click, a Hall-effect analog trigger, and a GuliKit Hall-effect or TMR thumbstick (zero stick drift). With Amidala's single, double, long, and alt-button gestures, that's up to **52 programmable options per hand**.
- **6-axis IMU:** Reports pitch, roll, and angular rates for motion-driven triggers or gestures.
- **0.96" OLED & RGB Status LED:** Choose from four status layouts (*Status bars*, *Throttle first*, *Side gauges*, *Snips logo*), adjust screen and LED brightness, check live battery telemetry, and configure everything directly on the controller.
- **Safety built in:** Entering the on-device menu neutralizes all controls (and keeps them locked until every button, stick, and trigger returns to rest after closing), low-battery protection triggers a 30-second safe shutdown at ≤5%, clean shutdown packets notify your droid immediately, and a hardware watchdog recovers from hangs.
- **Cable-free diagnostics:** Read session uptime, link drops, longest outage, XBee `AI` association status, reset causes, and cumulative totals right on the screen at an event.

## Documentation

- **[Overview](docs/index.md)** — Full documentation map and feature summary
- **[Getting Started](docs/getting-started.md)** — Flashing firmware, power gestures, calibration, self-tests, and pairing your first droid
- **[User Guide](docs/user-guide.md)** — Controls, menu navigation, safety lockouts, screen layouts, LED codes, and battery/power management
- **[Diagnostics & Troubleshooting](docs/diagnostics.md)** — On-device diagnostics pages, XBee `AI` codes, USB serial commands, and common fixes
- **[Wireless Protocol](docs/wireless-protocol.md)** — The 17-byte uplink / 23-byte downlink format and transport specs for custom control systems
- **[Assembly Guide](shell/v2.x/ASSEMBLY.md)** — Parts list and step-by-step hardware assembly

## Communication

These controllers are designed to work with Xbee3 modules for long distance secure
communication, but also, since they are powered by ESP32-S3-MINI-1U modules, they also
support ESP-NOW and Bluetooth LE, with no XBee needed. The XBee goes on a small
[carrier board](PCB/v2.x/xbee-carrier) that solders to the back of the controller, and you can
[order it from PCBWay](https://www.pcbway.com/project/shareproject/XBee_Carrier_Board_for_Snips_Controllers_4acf3fac.html). Each saved droid has its own
connection type, and the controller can swap between droids.

What goes over the air is documented in [`docs/wireless-protocol.md`](docs/wireless-protocol.md),
for anyone writing a receiver.

## Batteries

Each controller runs on a single swappable 14500 lithium ion cell (3.7V Li-ion, not 3.2V LiFePO4). We're using 1300 mAh Keeppower cells. The controllers have a built in charging circuit. So you can charge them via USB-C, or just plain swap mid-event if they run out.

Based on datasheet figures (not yet measured on real hardware), a controller with an XBee3 Pro draws about 100 mA, so a 1300 mAh cell should last roughly 11–12 hours of use, or about 8 hours in the worst case.

<p align="center">
  <img src="assets/snips-battery.jpg" alt="The underside of a Snips controller with the battery cover off, showing a 14500 cell in its bay" width="500">
</p>

## Shell and carrying case

The controller shell, aka how it looks and feels in the hand, is 3D printed and open source, so you can make it as
unique to your build as you'd like. The models and print files are in [`shell/`](shell).

There is also an R2-D2-themed carrying case that holds both controllers and four spare cells. See [`case/`](case).

<p align="center">
  <img src="assets/snips-case.jpg" alt="The R2-D2-themed carrying case open, with four spare 14500 cells across the front, and a pair of Snips controllers in front of it" width="450">
</p>

<p align="center">
  <a href="assets/videos/snips-case.mp4">
    <img src="assets/videos/snips-case-poster.jpg" alt="Video: the carrying case with both controllers and four spare cells inside. Click to play" width="600">
  </a>
  <br>
  <em>Video: the case with both controllers packed (click to play)</em>
</p>

## Updating the firmware

Open the [Snips Firmware Installer](https://punderworks.github.io/SnipsControllers/) in Chrome or Edge on a
computer, switch the controller on, plug it in over USB-C and click **Install**. It installs the latest
release and keeps the controller's droids, calibration and settings. Releases also carry the firmware
images for flashing with `esptool` by hand.

## Estimated price

This is yet to be determined since we're so early in the prototype stage, but the pricing will be fully transparent. We will likely try to bundle two controllers with an Amidala board, and hopefully close to at cost with a small donation to charity included.

## Repository layout

| Path | Contents |
|---|---|
| [`src/`](src) | ESP32-S3 firmware (PlatformIO) |
| [`test/`](test) | Native unit tests (no hardware required) |
| [`docs/`](docs) | User guides, OLED screenshots, diagnostics reference, and wireless protocol |
| [`PCB/`](PCB) | Stackup circuit design, KiCad layout, GPIO reference, and design notes |
| [`shell/`](shell) | The 3D-printed controller shell (Fusion models, print files, assembly guide) |
| [`case/`](case) | The carrying case |
| [`assets/`](assets) | Photos and video of the built controllers |
| [`installer/`](installer) | The web firmware installer, published to GitHub Pages with each release |
| [`scripts/`](scripts) | BOM/part-matching tooling, firmware packaging for the installer |

## Development

Requires [PlatformIO](https://platformio.org/) (CLI or IDE extension).

```bash
# Build the firmware
pio run

# Run unit tests (no hardware required)
pio test -e native
```

See [CONTRIBUTING.md](CONTRIBUTING.md) for the full contribution workflow.
