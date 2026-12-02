# Snips carrying case v1

> Superseded by [v2](../v2/README.md) (strap slots, spare cells, stronger magnets, one case per shell variant).
> v1 is kept as printed: it works, but the wrist straps have nowhere to go.

A protective, R2-D2-themed carry case for two v2.x controllers: they slide in nose first, standing upright with the
thumbsticks facing each other, and about 20 mm of the rear (USB) end stands above the body to grab. A flip-top dome lid
closes with magnets and hinges on a printed knuckle hinge with a 2 mm steel pin.

| Closed | Open |
|---|---|
| ![](photos/snips_case_01_closed.png) | ![](photos/snips_case_02_open.png) |

Layout (one folder per version, like `shell/`):

```
case/v1/
  fusion/SnipsCase_v1.f3d    the Fusion master (Fusion cloud document "Snips Case")
  fusion/lib_case.py         the build library: every feature, parameter, check and export
  export/step, export/stl    raw exports, as modelled (STEP: part + its colour inlays; STL: one file per part and colour)
  export/print/              print-ready files (3mf/, stl/, step/), README.md, tools/
  export/_export_log.txt
  photos/
```

Reference controllers come from `shell/v2.x/export/step` (imported into the hidden `ShellImport_Ref` component and
placed as `ControllerA_Ref` / `ControllerB_Ref`); they are not re-exported here.

## Parts

| Part | What it is |
|---|---|
| `Body` | Outer case (white), floor, 4 mm walls, lid-locating lip on the front and ends, magnet boss inside the front wall, three hinge knuckles on the back. Blue inlays: Large Data Port, utility arms, coin slots, centre vent frame; every other panel is a 0.8 mm white inset |
| `Lid` | Grey dome lid: skirt, dome top (45 deg chamfer rounding into the walls, so it prints top-down without supports), magnet boss, two hinge knuckles. Blue base band, panel row and pie panels; red PSI |
| `Insert_Std` / `Insert_Pouch` | Drop-in insert with the two controller pockets; print the one that matches your shells (they differ only in the belly-side wall) |
| `LidInsert` | Plate that seats in the lid ceiling with one hold-down pad per controller |

Overall: 120.8 x 51 mm footprint (57.4 mm over the hinge), 103.7 mm tall closed.

## Design notes

- **Layout.** The thumbstick knob stands 14.9 mm above the shell, so the sticks can't nest: they face each other across a
  4 mm divider (`div_t`) with 2 mm to spare each (`knob_gap`), so a controller pushed toward the divider never clicks its stick.
- **Pockets.** Each pocket is the controller's end-on silhouette swept the full depth (it is the insertion path) plus
  `fit_clr` (0.6 mm per side, room for 0.5 mm adhesive felt). Nothing that carries the controller's weight touches a button:
  side-button grooves 1.5 mm (`sb_clr`), a recess 1.5 mm clear of the nose bumper (`bump_rec_*`), and a full-height trigger
  relief in the belly wall (`trig_*`, 2.4 mm clear of either trigger). The noses rest on the pocket floor around the bumper.
- **Hold-down.** `LidInsert` pads stop `hold_gap` (0.6 mm) above each shell's rear face, so the controllers can't lift; a
  0.5 mm felt pad makes it 0.1 mm. The pads sit on the half of the rear face away from the power button (6 mm clear) and the
  wrist-strap slots, inside the region that is flat on both shell variants. The lid keeps about 7 mm of room above the power
  buttons for the coiled straps (`lid_strap_room`).
- **Magnets.** Two pairs of 5 x 2 mm N52 discs (`mag_d`, `mag_t`) meet at the rim plane, about 0.6 mm apart face to face
  when closed. Estimated pull (surface-charge model): about 9 N for both pairs, about 7.4 N at the lid's front edge.
  For reference, the earlier 6 x 3 mm N52 pockets came out at about 14 N at the edge, which was too stiff.
- **Hinge.** Five knuckles (body 1, 3, 5; lid 2, 4), 6 mm OD, on a 2 mm steel pin (`hinge_pin_d`). The body knuckles are
  snug on the pin (`hinge_press_d`, 2.0 mm), so they hold it without glue; the lid knuckles run free (`hinge_hole_d`, 2.3 mm).
  The lid stops at 105 deg (`lid_open_deg`): the squared outer corner of each body knuckle meets the lid's back wall, so the lid
  stays open just past vertical. The swing was checked in 0.5 deg steps: the lid, its inlays and `LidInsert` clear the body,
  both inserts and both controllers from 0 deg to the stop (first contact at 105.25-105.5 deg).
- **Dome.** The lid prints top-down. Its top edge is a 45 deg chamfer (`dome_ch`, 8 mm) rounded into the side walls
  (`dome_r`, 6 mm), so no surface overhangs past 45 deg; the cavity chamfer (`dome_in_ch`) runs parallel to it so the
  wall stays `lid_wall` thick. The lid knuckles carry 45 deg gussets and the magnet boss rises into the ceiling, for the
  same reason. `overhangs()` in `lib_case.py` lists any face past 45 deg in print orientation.
- **Colours.** Inlays are 1 mm deep (`inlay_d`) separate bodies in flush pockets, so each colour is its own part in the
  print files. Panel layouts are the `R2_LAYOUT` table in `lib_case.py` (face-local mm), matched to a reference photo.

The design has a revolute joint `Lid hinge` (0 to -105 deg, rest 0): drag the lid or use Drive Joints in Fusion. Put it back
to 0 (closed) before running checks or exports.

## Rebuilding and exporting

`lib_case.py` builds the whole design from an empty hybrid Fusion document. Run each step of `STEPS` as its own script call
(`build_step(des, step)`): a single call for everything times out. Then `build_hinge_joint(root, des)`.

Exports: `export_all(des, <case/v1/export>, <scratch dir>, label)` writes the raw and print STEP/STL files; end that script with an
exception so Fusion rolls back the scratch components it adds for the print STEPs (the files stay). Then
`export_f3d(des, <case/v1/fusion/SnipsCase_v1.f3d>)`, and `python3 export/print/tools/make_3mf.py` builds the 3MFs from the
print STLs. Log what was exported in `export/_export_log.txt`.

Fusion API notes from building it: rotated occurrence transforms are scrambled by a position snapshot in this Fusion build
(the controllers are placed with Move features instead); a failed script rolls back its whole run; a Join of a disjoint
profile makes a new body; inferred sketch constraints make some dimensions redundant (`_try_dim` skips them). After many
script runs in one session, `print()` inside scripts started failing with a RecursionError; write output to a file instead.
