# Snips case v1: print-ready files

Every file is already in its print orientation (lowest point on Z = 0, centred on XY). Don't rotate anything.
Designed for a **0.4 mm nozzle**, about 0.2 mm layers. Source of truth: `../../fusion/SnipsCase_v1.f3d` (build library
`lib_case.py`). None of the parts has been test-printed yet.

## Which files

- **`3mf/` (use these):** one file per printable part. The part and its colour inlays are separate *parts of one object*,
  tagged with display colours, so a multi-colour printer (Bambu Studio, Orca, PrusaSlicer) loads each as a single object.
  Assign a filament to each part.
- `stl/`: the same geometry, one STL per part and colour (`Body` + `Body_Blue`, `Lid` + `Lid_Blue` + `Lid_Red`). They share
  coordinates: load them together and choose "load as a single object" when the slicer asks.
- `step/`: one STEP per part, the part plus its inlay bodies, in print orientation.

Single-colour printer: print only `Body`, `Lid` and so on; the inlay pockets are then shallow 1 mm recesses.

## Parts

| Part | Colours | Orientation | Supports |
|---|---|---|---|
| Body | white + blue | floor on the bed, open top up (as modelled) | none. Hinge knuckles have a 45 deg underside into the back wall; panel insets and inlay pockets are on vertical walls |
| Lid | grey + blue + red | **dome top on the bed** (the pie panels print as the first layers), rim up | none. The dome is a 45 deg chamfer that rounds into the side walls, so nothing overhangs past 45 deg; the hinge knuckles have 45 deg gussets underneath in this orientation, and the magnet boss runs up into the ceiling along the 45 deg cavity chamfer. Only the 2.3 mm pin holes bridge. Sliced top-down, the slicer adds no supports (12/1); not yet printed in this shape. (Earlier versions had a dome rounding that needed supports this way up.) |
| Insert_Std | one colour | floor on the bed, pockets up | none. Print this one for standard (14500) shells |
| Insert_Pouch | one colour | floor on the bed, pockets up | none. Print this one for pouch-cell shells |
| LidInsert | one colour | ceiling side on the bed, pads up | none. The plate edge is a 45 deg chamfer |

## Hardware

- 4 x 5 x 2 mm N52 disc magnets (two pairs).
- Hinge pin: 60 mm of 2 mm steel rod. A straight section of a 2 mm stainless RC servo pushrod (clear of its threaded end or
  Z-bend) works, as do a 14-gauge bicycle spoke (2.0 mm, stainless), 2 mm stainless rod, or 5/64" (1.98 mm) music wire.
  Cut it with a cutoff wheel or bolt cutters and chamfer both ends.
- Optional 0.5 mm adhesive felt for the pocket walls and the hold-down pads.
- CA glue or epoxy for the magnets; glue dots or double-sided tape for `LidInsert`.

## Assembly

1. **Magnets.** Stack each lid magnet on its body magnet first so every pair attracts, mark the faces, then glue them into the
   pockets (body pockets open upward in the magnet boss, lid pockets open downward in the lid boss). Seat them fully; the
   pockets are 0.2 mm deeper than the magnet.
2. **Hinge.** Line up the five knuckles and press the rod through from one end until it is flush at both ends. The body
   knuckles (2.0 mm) grip the rod; the lid knuckles (2.3 mm) turn freely on it. If the rod won't go through, run a 2 mm drill
   through the body knuckles by hand; if it ends up loose, a drop of CA in one outer body knuckle holds it. Keep glue out of
   the lid knuckles.
3. **Inserts.** Drop the matching insert into the body (0.2 mm per side slip fit, `ins_clr`). Press `LidInsert` up into the
   lid ceiling (its chamfered edge nests in the lid's chamfered top corners, and a notch clears the magnet boss) and fix it with a few glue dots or tape. It fits
   either way round: the two pads are 180 deg symmetric.
4. **Felt (optional).** Line the pocket walls and the pad faces with 0.5 mm felt.

## Fits to tune after a test print

`fit_clr` (pocket, 0.6 mm), `ins_clr` (insert in body, 0.2 mm), `lip_clr` (lid over lip, 0.2 mm), `hold_gap` (pads, 0.6 mm),
`mag_clr` (magnet pockets, 0.15 mm radial), `hinge_press_d` (body knuckles, 2.0 mm), `hinge_hole_d` (lid knuckles, 2.3 mm), `hinge_gap` (knuckle gaps, 0.4 mm). For a first print,
a short test strip of a pocket and the hinge is cheaper than the whole case.
