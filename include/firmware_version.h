#pragma once

// The firmware version, in semver (https://semver.org): MAJOR.MINOR.PATCH.
// Bump it in the PR that releases a change, with its CHANGELOG.md entry (CI
// checks; see "Releases" in CONTRIBUTING.md):
//   MAJOR: something Amidala or saved settings must match changes (the
//          uplink/downlink packet format, a persisted layout).
//   MINOR: a new feature.
//   PATCH: a fix.
#define FIRMWARE_SEMVER "1.2.1"

// scripts/firmware_version.py defines these for the esp32s3 build:
// FIRMWARE_COMMIT is the short commit hash, and FIRMWARE_DIRTY is set when
// the build had uncommitted changes (or git couldn't tell). The native test
// build defines neither.
#ifndef FIRMWARE_COMMIT
#define FIRMWARE_COMMIT "unknown"
#endif

namespace Firmware {

// Shown on Device Info and in the boot log. A build with uncommitted
// changes gets a "-dev" pre-release suffix, so a hand-flashed test build
// can't be mistaken for the release it's based on.
#ifdef FIRMWARE_DIRTY
constexpr const char *kVersion = FIRMWARE_SEMVER "-dev";
#else
constexpr const char *kVersion = FIRMWARE_SEMVER;
#endif

// The commit the build came from, for the boot log.
constexpr const char *kCommit = FIRMWARE_COMMIT;

}  // namespace Firmware
