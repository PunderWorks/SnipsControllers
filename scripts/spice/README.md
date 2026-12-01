# SPICE checks for the V2 power circuits

`latch_v2_sim.py` simulates the V2 button, inverter, diode-OR, latch FET and power PMOS from
`PCB/v2.x/snips/stackup/board.kdl` and asserts the behavior we need. DRC and the netlist only prove
the wiring; they cannot show that a gate is driven high enough or that a power-up transient stays
quiet. The original latch sim was written after exactly that kind of bug got through (see PRs #58-#60).

```sh
python3 scripts/spice/latch_v2_sim.py           # all checks; exit 1 on any failure
python3 scripts/spice/reverse_battery_sim.py    # battery reverse-polarity FET
```

It drives `libngspice`, which KiCad bundles at
`/Applications/KiCad/KiCad.app/Contents/PlugIns/sim/libngspice.dylib` (there is no ngspice CLI).
Set `NGSPICE_LIB` to use a different copy. No Python packages are needed.

## Checks

The V2 latch has C_LATCH_FB1 (1 uF, PWR_EN to gate) for hysteresis, R_PWR_EN_PD1 22k, C_LATCH_G1 1 uF, and
R_INV_BASE1 and R_INV_PU1 220k; PWR_HOLD is on RXD0. The sim asserts insertion, contact bounce, USB hot-plug,
insertion with the pad ESD diodes into the dead rail, the off drain from the resistors, a button knock, press
time, a 1 s press holding from the pull-up alone, the hold through an upload, USB pulled while on, power-off with
the pull-up returning at 2.0-2.8 V (30k and 100k, 5 and 20 mA), power-off with the button held, and both extremes
of the capacitor ratio. It uses a behavioural buck, and the datasheet gives only a typical pull-up, so 30k-100k is
a deliberately wide spread. It re-latches the circuit without C_LATCH_FB1 at every load, so read it as
pessimistic.

## Battery reverse-polarity FET

`reverse_battery_sim.py` checks Q_REV1, the AO3401A between BT1 and the bq25185's BAT pin, over cell voltage
(2.8-4.2 V) and the FET's threshold range:

- a 0.6 A load: the FET is fully on, and the drop from cell to BAT stays under 60 mV;
- charging at 500 mA: the current reaches the cell backwards through the channel;
- a reversed cell with no USB: no current, and BAT stays above GND;
- a reversed cell with USB in: the current is held to the charger's 7 mA trickle (`IBATSC`), BAT stays near the
  FET's threshold, below the 1.8 V `VBATSC`, so the charger never leaves trickle mode.

The charger is a current source clamped at 4.2 V, the cell is an ideal source with 50 mOhm, and the FET is a Level-1
model fitted to the AO3401A's 85 mOhm at -2.5 V. It shares `ngspice_harness.py` and `spice_lib.py` with the
pcb-design skill's template.

## Keeping it in sync

The netlist is written by hand to mirror the Stackup power-control circuit. When it changes
(values, a new part on the latch/sense/EN nodes, a different FET), update the constants and topology
at the top of `latch_v2_sim.py` and rerun. Treat a red run as a design problem first and a model problem
second, but do sanity-check the model too: an arbitrary 1uF on the EN pin once produced a fake
100ms glitch.

## What it does not model

- Generic SPICE models, not vendor ones: a 2N3904-family model for the MMBT3904, a fitted BAT54,
  1N4148, and Level-1 MOSFETs at typical and worst-case gate thresholds.
- VSYS is an ideal source with a clean ramp (no battery impedance, hot-plug bounce, or bulk caps).
- The buck's EN pin is just its pin capacitance; the buck, 3V3 loads and ESP32 boot are not simulated,
  so a short `PWR_EN` pulse is judged against the EN threshold only, not against what the MCU would do.
- Temperature, component tolerance and leakage beyond the diode/FET models.

Bench-confirm on the first real board: scope `PWR_EN` on battery insertion, and confirm a held press
latches at low battery.
