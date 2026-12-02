# Snips Controllers — Claude Notes

## Design principles

**Test coverage**
- All new logic should have unit tests in `test/` to prevent regressions.
- Tests run on the native PlatformIO environment (no hardware required) — keep them that way. Do not introduce test dependencies that require Arduino or physical hardware.
- When fixing a bug, add a test that would have caught it.
- Tests run under AddressSanitizer and UndefinedBehaviorSanitizer (`scripts/native_sanitizers.py`), so an out-of-bounds write, use-after-free, signed overflow or negative left shift fails the suite instead of passing by luck. A suite that dies with `ERRORED` (`SIGABRT` on macOS, `signal SIGHUP` on Linux, the sanitizer's exit status 1) is usually a sanitizer finding: run its binary (`.pio/build/native/program`) to see the report; in CI the "Print sanitizer reports" step shows it. GCC's UBSan (CI, Linux) checks a few things macOS clang's doesn't, e.g. `memcpy` from a null pointer even for 0 bytes. Set `NO_SANITIZERS=1` to build without them.
- CI enforces a minimum line-coverage threshold (via `gcovr`, currently 90%) on `src/`, excluding `SnipsController.ino` (Arduino-only, can't run on native) and a small, explicitly-named list of genuinely hardware-touching adapter files (thin wrappers over I2C/SPI/ADC/RMT/NVS — see the exclusion list in `platformio.ini`'s `[env:native]` and `.github/workflows/ci.yml`'s gcovr `--exclude`). Keep those adapters intentionally thin — no branching logic worth testing — and put all real logic in plain, hardware-agnostic C++ that gets compiled and covered natively for real. Keep new logic covered well enough to not drop below that bar — don't lower the threshold just to unblock a PR, and don't grow the exclusion list to dodge coverage on code that actually has logic in it; both are a deliberate call for a human to make.

**Bug fixes and regression test**
- Any time you fix a bug, that bugfix should be covered by a new regression test.

## CAD modeling

Any CAD work (the shell or any other printed or modelled part: Fusion models, STL/STEP exports, print files) follows
the CAD modeling guidelines:

@CAD_GUIDELINES.md

## Git workflow

**All changes must go through pull requests — never push directly to `main`.**

1. Create a feature branch, make your changes, then open a PR.
2. Push branches and create PRs with:
   ```
   git push thePunderWoman <branch>
   gh pr create ...
   ```
3. Once a PR lands, delete the local feature branch. This repo always squash or rebase merges — `main` never gets a merge commit for the PR, so `git branch -d` (and `--merged` checks) won't recognize the branch as merged even though its content has landed. Confirm via `git log --oneline` (look for the PR's commit/title on `main`) or `gh pr view <branch> --json state`, then use `git branch -D <branch>` to remove it.

## Purchasing BOM

The electrical design is the source for purchasing. Export its BOM with
`stackup bom PCB/v2.x/snips/stackup/board.kdl --locked -o snips-bom.csv`. The CSV has separate
references, quantity, value, footprint, manufacturer, MPN and distributor columns.
Keep `value=` human-readable; specify exact purchasing choices with `manufacturer=`,
`mpn=` and distributor fields on each placement. A `hand=#true` placement remains
in the purchasing BOM and is marked `DNP` for outsourced assembly.

- The board is V2, in `PCB/v2.x/snips`, with its optional XBee carrier in `PCB/v2.x/xbee-carrier`. Both have the same layout of files and the same commands; CI checks both.
- Parts come from the Stackup library pinned in `manifest.kdl` (`stackup-eda/library`). A part
  that isn't specific to Snips belongs there, not in a board's `parts.kdl`; only Snips-specific
  parts (the V2 XBee carrier pads and its mating edge) stay local.
- The circuit source is `PCB/v2.x/snips/stackup/board.kdl`. Run
  `stackup check PCB/v2.x/snips/stackup/board.kdl`, then sync the PCB with the Stackup KiCad plugin.
- The BOM scripts read Stackup's CSV through the Cargo-locked CLI, including
  defaults from library parts. CI checks the export and PCB sync.
- Prefer common parts (several makers, broadly stocked, one package per name). The retired JLCPCB
  Basic-library preference no longer applies.
