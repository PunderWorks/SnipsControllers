#!/usr/bin/env python3
"""SPICE checks for the V2 battery path: Q_REV1, the reverse-polarity P-FET (gate on GND) between
BT1 and the bq25185's BAT pin, and R_SHUNT1, the INA226's 20 mOhm current-sense shunt after it.

    python3 scripts/spice/reverse_battery_sim.py      # every scenario; exit 1 on any failure

Mirrors PCB/v2.x/snips/stackup/board.kdl. Q_REV1 is a Level-1 P-FET fitted to the AO3401A's
85 mOhm max at Vgs = -2.5 V (datasheet rev 3.1) at both ends of its Vgs(th) range, with a 1N4148
model standing in for its body diode. The bq25185 is a current source clamped at VBATREG: 500 mA
for fast charge (KISET/RISET = 300/604) and 7 mA for trickle (IBATSC, VBAT < VBATSC).
"""
import sys

from ngspice_harness import NgSpice, report
from spice_lib import corners, diode, pmos, run_matrix

R_CELL = 0.05         # cell internal resistance (assumed, pouch 1S)
C_BAT = "10u"         # C_BAT1
R_SHUNT = 0.02        # R_SHUNT1, between Q_REV1 source (VBAT_PROT, INA226 IN+) and BAT (IN-)
VTH = (0.5, 1.3)      # AO3401A |Vgs(th)| min, max
KP = {0.5: 5.9, 1.3: 9.8}  # gives 85 mOhm at Vgs = -2.5 V for each threshold
VBATREG = 4.2
BAT_MIN = -0.3        # BAT and VBAT_PROT (INA226 IN+/IN-, -0.3 V abs max) must not go further below GND
MAX_DROP = 0.06       # cell to BAT at 0.6 A: keep BUVLO (3.0 V at BAT) close to the cell's own


def netlist(vcell, vth, load_a=0.0, charger_a=0.0, tstop="5m"):
    load = f"Iload bat 0 {load_a}" if load_a else "* no load"
    chg = (f"Ichg 0 bat {charger_a}\nDclamp bat vreg DCLAMP\nVreg vreg 0 {VBATREG}"
           if charger_a else "* no charger")
    return f"""* battery path
{pmos('PREV', vth, kp=KP[vth])}
{diode('DBODY', '1N4148')}
.model DCLAMP D(IS=1e-14 N=0.05)
Vcell cellsrc 0 PWL(0 0 100u {vcell} 10 {vcell})
Rcell cellsrc cell {R_CELL}
Mrev cell 0 prot prot PREV W=1 L=1
Dbody cell prot DBODY
Cgs prot 0 650p
Rshunt prot bat {R_SHUNT}
Cbat bat 0 {C_BAT}
{load}
{chg}
.tran 2u {tstop} uic
.end
"""
# As on the board: the cell side is the AO3401A's drain, the shunt side (VBAT_PROT) its source, with the body tied to
# the source. The body diode (and the model's own drain-bulk junction) point cell -> BAT.

NODES = ["cellsrc", "cell", "prot", "bat"]


def cell_current(tr):
    """Current out of the cell's + terminal at the end of the run (A); negative = charging."""
    return (tr["cellsrc"][-1] - tr["cell"][-1]) / R_CELL


def discharge(sim):
    """A 0.6 A load (Wi-Fi + XBee peaks) at every cell voltage: the FET must be fully on."""
    def build(vcell, vth):
        return netlist(vcell, vth, load_a=0.6)

    def check(tr, c):
        drop = tr["cell"][-1] - tr["bat"][-1]
        return drop < MAX_DROP, f"cell to BAT {drop * 1e3:.0f} mV at 0.6 A"
    return run_matrix(sim, "discharge", build, corners(vcell=(2.8, 3.0, 3.7, 4.2), vth=VTH),
                      NODES, check)


def charge(sim):
    """USB charging at 0.5 A: the channel conducts backwards, so the cell takes the charge."""
    def build(vcell, vth):
        return netlist(vcell, vth, charger_a=0.5)

    def check(tr, c):
        i = cell_current(tr)
        drop = tr["bat"][-1] - tr["cell"][-1]
        ok = i < -0.45 and drop < MAX_DROP
        return ok, f"cell takes {-i * 1e3:.0f} mA, BAT to cell {drop * 1e3:.0f} mV"
    return run_matrix(sim, "charge", build, corners(vcell=(3.0, 3.7, 4.1), vth=VTH), NODES, check)


def reversed_cell(sim):
    """Cell plugged in backwards, no USB: no current, and BAT stays above -0.3 V."""
    def build(vcell, vth):
        return netlist(-vcell, vth, load_a=0.0)

    def check(tr, c):
        i, vb = abs(cell_current(tr)), min(min(tr["bat"]), min(tr["prot"]))
        ok = i < 1e-6 and vb > BAT_MIN
        return ok, f"cell current {i * 1e9:.1f} nA, BAT min {vb:.3f} V"
    return run_matrix(sim, "reversed", build, corners(vcell=(3.0, 4.2), vth=VTH), NODES, check)


def reversed_with_usb(sim):
    """Known limit: reversed cell with USB in. The charger trickles (7 mA) and BAT is held low,
    so the reverse current is bounded by the trickle, and BAT stays above -0.3 V."""
    def build(vcell, vth):
        return netlist(-vcell, vth, charger_a=0.007, tstop="20m")

    def check(tr, c):
        i = -cell_current(tr)  # current pushed into the cell's - terminal
        vb = min(min(tr["bat"]), min(tr["prot"]))
        ok = i <= 0.0075 and vb > BAT_MIN
        return ok, f"reverse current {i * 1e3:.1f} mA, BAT {tr['bat'][-1]:.2f} V, min {vb:.2f} V"
    return run_matrix(sim, "reversed+usb", build, corners(vcell=(3.0, 4.2), vth=VTH), NODES, check)


def main():
    sim = NgSpice()
    rows = [r for f in (discharge, charge, reversed_cell, reversed_with_usb) for r in f(sim)]
    return report(rows)


if __name__ == "__main__":
    sys.exit(main())
