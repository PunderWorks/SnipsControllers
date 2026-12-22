# Contributing to Snips Controllers

Thanks for your interest in contributing! Here's how to get started.

## Reporting bugs and requesting features

Please open an issue in the [issue tracker](https://github.com/PunderWorks/SnipsControllers/issues). Include:

- A clear description of the problem or request
- Steps to reproduce for bugs, or the use case for feature requests

## Making changes

1. **Fork** the repo and create a feature branch from `main`.
2. Make your changes. See the guidelines below.
3. **Open a pull request** targeting `main` on `PunderWorks/SnipsControllers`.

All changes go through PRs — direct pushes to `main` are not accepted.

## Development setup

You'll need [PlatformIO](https://platformio.org/) (CLI or IDE extension).

```bash
# Build the firmware
pio run

# Run unit tests (no hardware required)
pio test -e native
```

## Guidelines

**Tests.** All new logic should have unit tests in `test/`. Tests run on the native PlatformIO environment — keep them free of Arduino or hardware dependencies. If you're fixing a bug, add a test that would have caught it.

**Build.** Always verify `pio run` succeeds before opening a PR. CI only runs the native unit tests, so a broken firmware build won't be caught automatically.

**Scope.** Keep changes focused. A bug fix doesn't need surrounding cleanup; a feature doesn't need to redesign adjacent code. If you spot something unrelated worth fixing, open a separate issue or PR.

**Firmware version.** The firmware uses [semver](https://semver.org), set by `FIRMWARE_SEMVER` in `include/firmware_version.h` and shown on the controller's Device Info screen. Bump it in a PR that releases a change: MAJOR when something Amidala or saved settings must match changes (the packet format, a persisted layout), MINOR for a feature, PATCH for a fix. A build with uncommitted changes shows `-dev` after the version, and the boot log also prints the commit.

**Releases.** Every release has an entry in [`CHANGELOG.md`](CHANGELOG.md), and that entry is its release notes. CI's `changelog` job runs on every PR and fails if `FIRMWARE_SEMVER` names a version with no dated entry (`python3 scripts/changelog.py check`), so a version bump brings its entry in the same PR. There's no `## Unreleased` section (the check refuses one): whoever bumps the version writes the entry from the PRs since the last release (`git log --oneline vX.Y.Z..HEAD`). To cut a release:

1. Open a PR that bumps `FIRMWARE_SEMVER` and adds the entry at the top, as `## [X.Y.Z](https://github.com/PunderWorks/SnipsControllers/releases/tag/vX.Y.Z) - YYYY-MM-DD`. Use `###` headings inside it (Before you update, Added, Changed, Fixed, ...), lead with what matters most, and give PR numbers.
2. Once it lands, publish the release from that commit with the notes taken from the changelog:
   ```
   gh release create vX.Y.Z --target main --title "Snips firmware X.Y.Z" --notes-file <(python3 scripts/changelog.py notes X.Y.Z --release)
   ```
   `--release` adds the paragraph about the firmware installer. Publishing starts `installer.yml`, which builds the release, attaches its images and deploys the installer.
3. Fix a typo in a published release's notes in `CHANGELOG.md` too, or the file and the release page disagree.

**Commit style.** Write commit messages that explain *why*, not just what. Keep the subject line under 72 characters; add a body when context helps.

**Thank you!** We appreciate you giving this project your valuable time and effort.