# Changelog

What's changed in each Snips firmware release, newest first. Each entry is also
that release's notes: the GitHub release page shows it, with a line about
installing it from the [Snips Firmware Installer](https://punderworks.github.io/SnipsControllers/).

A version bump has to bring its entry: CI fails a PR when `FIRMWARE_SEMVER` in
`include/firmware_version.h` names a version with no dated entry here. Every
entry is a release: there's no "Unreleased" section, and the PR that bumps the
version writes its entry. See "Releases" in `CONTRIBUTING.md`.

## [1.2.1](https://github.com/PunderWorks/SnipsControllers/releases/tag/v1.2.1) - 2026-12-13

### Fixed
- **Full power in the stick's corners.** A full push into a corner of the stick used to read about 71% on each axis, so the droid lost throttle and much of its turn when you drove diagonally. A full corner now reads 100% on both axes, the same as the XBee pocket remotes. Straight up, down, left and right are unchanged. Stick Test shows the new values. (#185)

## [1.2.0](https://github.com/PunderWorks/SnipsControllers/releases/tag/v1.2.0) - 2026-12-13

The first release available from the [Snips Firmware Installer](https://punderworks.github.io/SnipsControllers/). Switch the controller on, plug it in, and click Install in Chrome or Edge. Your droids, calibration and settings are kept.

### Added
- **The XBee recovers on its own.** If the XBee stops answering, or no droid is heard for 30 seconds, the controller resets it. You no longer need to switch the controller off and on. (#180)
- **New Diagnostics screen** in the main menu. It shows this session, the XBee's join status and resets, how the last session ended (powered off, power lost, brownout, watchdog or crash), and totals since you last cleared it. The record survives restarts, so you can read it after an event. (#181)
