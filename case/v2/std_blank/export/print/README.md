# Snips case v2 std (standard 14500 shells), blank: print-ready files

The same case as [`std`](../../../std/export/print/README.md) with no R2-D2 panels and no colour inlays: Body and Lid
are plain, single-colour (white) shells. Use it as is, or as the starting point for your own design: open
`../../fusion/SnipsCase_v2_Std_Blank.f3d` and add your own panels, embossing or inlays to `Body` and `Lid`. `Insert`
and `LidInsert` are identical to the decorated `std` case.

Every file is already in its print orientation (lowest point on Z = 0, centred on XY). Don't rotate anything.
Designed for a **0.4 mm nozzle**, about 0.2 mm layers. Source of truth: `../../fusion/SnipsCase_v2_Std_Blank.f3d` (build library
`../../../fusion/lib_case.py`). Design notes: [case/v2/README.md](../../../README.md). None of these parts has been
test-printed yet.

## Which files

- `3mf/`: one file per printable part, tagged with a display colour.
- `stl/`: the same geometry, one STL per part.
- `step/`: one STEP per part, in print orientation. Use these, or the `.f3d`, as the base for your own design.

Every part is one colour, so any printer will do.

## Parts

| Part | Colours | Orientation | Supports |
|---|---|---|---|
| Body | white | floor on the bed, open top up | none. Hinge knuckles have a 45 deg underside into the back wall |
| Lid | white | **dome top on the bed**, rim up | none. Same top-down dome as the decorated lid; only the 2.3 mm pin holes bridge |
| Insert | one colour | floor on the bed, pockets up | none. The strap slots and cell bores are vertical |
| LidInsert | one colour | ceiling side on the bed, pads up | none. The plate edge is a 45 deg chamfer; the cell pads are plain blocks |

## Hardware

- 4 x 6 x 3 mm N52 disc magnets (two pairs).
- Hinge pin: an M2 x 60 mm stainless steel round rod (smooth, not threaded). A 2 mm stainless servo pushrod, a
  14-gauge bicycle spoke or 5/64" music wire cut to 60 mm also works. Chamfer the ends if they're sharp.
- Up to 4 spare 14500 cells, up to 51 mm long with the button (Keeppower 1300 mAh measured 50-51 mm). Longer cells need
  `cell_len` raised: it sets the bore depth so every cell stands 10 mm proud.
- Optional 0.5 mm adhesive felt for the pocket walls and the hold-down pads.
- CA glue or epoxy for the magnets; glue dots or double-sided tape for `LidInsert`.

## Assembly

1. **Magnets.** Stack each lid magnet on its body magnet first so every pair attracts, and mark the faces. Glue them into
   the pockets (body pockets open upward, lid pockets open downward), pressed fully home: the pockets are 0.2 mm deeper
   than the magnet, and a magnet glued in low loses pull fast (about 15% per extra 0.2 mm).
2. **Hinge.** Line up the five knuckles and press the rod through until it is flush at both ends. The body knuckles
   (2.0 mm) grip it, and the lid knuckles (2.3 mm) turn freely. If it won't go, run a 2 mm drill through the body
   knuckles by hand; if it's loose, put a drop of CA in one outer body knuckle. Keep glue out of the lid knuckles.
3. **Insert.** Drop it into the body (0.2 mm per side slip fit, `ins_clr`), strap slots at the ends, open side against the
   end walls.
4. **LidInsert.** Press it up into the lid ceiling (its chamfered edge nests in the lid's chamfered top corners, and
   notches clear the magnet bosses) and fix it with a few glue dots or tape. The notched edge goes to the front (the magnet side).
5. **Cells.** Drop the spares into the four front bores, either way up. The lid-insert pads hold them in when the lid is closed.
6. **Straps.** With a controller in its pocket, drop its strap connector into the slot at that end and fold the cord in
   after it.

## Fits to tune after a test print

`fit_clr` (pocket, 0.6 mm), `ins_clr` (insert in body, 0.2 mm), `lip_clr` (lid over lip, 0.2 mm), `hold_gap` (pads,
0.6 mm), `mag_clr` (magnet pockets, 0.15 mm radial), `hinge_press_d` (body knuckles, 2.0 mm), `hinge_hole_d` (lid
knuckles, 2.3 mm), `strap_slot_w` (strap slots, 11 mm), `cell_clr` (cell bores, 0.35 mm radial), `cell_gap` (cell pads, 1.1 mm: 0.6 mm left with
0.5 mm felt on the pad). For a first print, a short test strip of a pocket
and the hinge is cheaper than the whole case.

## Adding your own design

- Keep panels and embossing on the flat parts of the outside faces. For depth, the decorated case cuts its
  single-colour panels 0.8 mm into the 4 mm body walls (`panel_d`) and its colour inlay pockets 1 mm (`inlay_d`).
- Keep anything raised off the back faces near the hinge: the lid swings over the back wall and lands on the body
  knuckles at 105 deg, and raised detail there can stop it early or clash.
- Engrave or inlay rather than emboss on the lid's dome top: it prints face down on the bed, so a raised design there
  would need supports.
- The decorated case's panels are drawn by `r2_layout` in `case/v2/fusion/lib_case.py`, a table of face-local
  rectangles, circles and polygons. It's a worked example of a layout: copy it and draw your own.
