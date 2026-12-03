# Snips carrying case v2

v2 fixes what printing v1 showed: the wrist straps had nowhere to go, and the 5 x 2 mm magnets let the lid open too
easily. Each end of the case now has a slot for the strap, and the magnets are bigger. Because the standard
shells need more room than the pouch shells, v2 is two cases built from one library: **std** for standard (14500)
shells, with four spare 14500 cells stored across the front, and **pouch** for pouch-cell shells, without the cells.

| | std (14500 shells) | pouch |
|---|---|---|
| Closed | ![](photos/snips_case_v2_std_01_closed.png) | ![](photos/snips_case_v2_pouch_01_closed.png) |
| Open (lid hidden) | ![](photos/snips_case_v2_std_02_open.png) | ![](photos/snips_case_v2_pouch_02_open.png) |
| Footprint | 143.8 x 69.3 mm (75.7 mm deep over the hinge) | 137.1 x 51 mm (57.4 mm over the hinge) |
| Height closed | 103.7 mm | 103.7 mm |
| Spare cells | 4 x 14500, upright across the front | none |
| Magnets | 4 x 6 x 3 mm N52 | 4 x 6 x 2 mm N52 |
| Fusion master | `std/fusion/SnipsCase_v2_Std.f3d` (cloud "Snips Case standard") | `pouch/fusion/SnipsCase_v2_Pouch.f3d` (cloud "Snips Case Pouch") |
| Print files | [std/export/print](std/export/print/README.md) | [pouch/export/print](pouch/export/print/README.md) |

## Blank variants

Both variants also come **blank**: the same case with no R2-D2 panels or colour inlays, Body and Lid both plain white.
They are for printing in one colour, or as a base for your own design (a Chopper case, say). Insert and LidInsert
are identical to the decorated ones.

| | std_blank | pouch_blank |
|---|---|---|
| Closed | ![](photos/snips_case_v2_std_blank_01_closed.png) | ![](photos/snips_case_v2_pouch_blank_01_closed.png) |
| Fusion file | `std_blank/fusion/SnipsCase_v2_Std_Blank.f3d` | `pouch_blank/fusion/SnipsCase_v2_Pouch_Blank.f3d` |
| Print files | [std_blank/export/print](std_blank/export/print/README.md) | [pouch_blank/export/print](pouch_blank/export/print/README.md) |

The blank `.f3d` files are made from the masters, not kept as cloud documents: open a master, run
`strip_panels(des)` (it deletes the timeline from the first panel plane, `Face Body front blue`, on), then
`build_hinge_joint(root, des)` and `apply_colours(des, blank=True)`. Export with `export_f3d` and `export_all` into
`<variant>_blank/` as below, then close the master **without saving**. `BLANK_STEPS` is the build without the panel
steps, for building a blank case from scratch.

```
case/v2/
  fusion/lib_case.py          the build library for both variants: every feature, parameter, check and export
  tools/make_3mf.py           print STLs -> one multi-colour 3MF per part, for each variant
  std/fusion, pouch/fusion    the Fusion masters
  std/export, pouch/export    raw exports (step/, stl/), print-ready files (print/), _export_log.txt
  std_blank/, pouch_blank/    the blank variants, laid out the same way (fusion/, export/)
  photos/
```

## Parts (each variant)

| Part | What it is |
|---|---|
| `Body` | Outer case (white), floor, 4 mm walls, lid-locating lip, magnet boss(es), three hinge knuckles. Blue and grey colour inlays on the front; every other panel is a 0.8 mm white inset |
| `Lid` | Grey dome lid with the blue panel row, red PSI and blue pie panels; prints top-down without supports, as in v1 |
| `Insert` | Drop-in insert: two controller pockets, a strap slot at each end and, in std, the four cell bores |
| `LidInsert` | Plate in the lid ceiling with a hold-down pad over each controller and, in std, over each spare cell |

## What changed from v1

- **Strap slots.** Each strap anchors on the belly side of its controller's rear. Hanging from its thin loop, the strap
  connector drops just inside an 11 x 32 mm slot (`strap_slot_w`, `strap_slot_len`) at that end of the insert, and the
  cord loop folds down beside it. The slot runs down to the pocket floor and is open to the body's end wall, which is
  its outer face. Sized for the Surphy braided cord straps: 3.35 mm cord, 17 x 8 mm slider, 14 x 9.35 x 30 mm
  connector. A 3.5 mm rib (`strap_rib`) separates it from the pocket, 2 mm behind the trigger relief.
- **Spare cells (std).** Four 14500 cells stand in 15.2 mm bores (`cell_bore_d`, 0.35 mm radial clearance) spaced evenly
  across the front (`cell_pitch`). The bores are 41 mm deep, set from the cell length (`cell_len`, 51 mm: the
  Keeppower 1300 mAh cells measured 50-51 mm), so each cell stands 10 mm proud (`cell_proud`) to pinch it out. To keep the case symmetric about the hinge, the
  controllers sit 9.15 mm behind the case centreline (`ctrl_dy`), and everything that follows them uses it.
- **Cell hold-down (std).** `LidInsert` has a 12 mm pad over each cell, `cell_gap` (1.1 mm) above its top, so the cells
  can't fall out of their bores when the case is upside down.
- **Magnets.** Two pairs, 6 mm discs, N52: 6 x 3 mm in std and 6 x 2 mm in pouch (`mag_d`, `mag_t`). Estimated pull at a
  0.6 mm face gap, using the same surface-charge model as v1: std about 16.6 N for both pairs (about 14.6 N at the lid's
  front edge); pouch about 11.8 N (about 9.7 N at the edge). For comparison, v1 was 8.8 N (7.4 N at the edge). With the
  contents weighed (87.5 g per controller with its cell, 20 g per spare cell), holding a full case upside down takes
  only about 2 N at the magnets. That gives about 9x margin for std and about 8x for pouch, against about 6x for v1.
  Each extra 0.2 mm of gap (magnets glued in low) costs about 15%. In std the magnets sit in the gaps between cells
  1-2 and 3-4 (X = +/- `cell_pitch`), against the front wall; in pouch they share the centre boss, as in v1.
- **Front panels.** Rearranged from reference photos of R2-D2's front:
  - Left of the centre vents: a tall panel (mirroring the right-hand one), the blue coin slots, a narrow panel, and
    the charge bay door above them.
  - Upper body: the Large Data Port is as wide as the arms. The utility arms are a hand-drawn outline
    (`UTILITY_ARM`); the lower arm is its mirror.
  - Bottom row, left to right: vents (grey frame, blue slats), coin return (grey), power coupling (blue and grey,
    centred under the vents), three white panels, octagon port (blue and grey).
  - The body is now white, blue and grey.
- **One insert per case.** The swappable std/pouch insert of v1 is gone: each variant's body is sized for its shells.
- **Unchanged.** Height, the lid's strap headroom, the 60 mm hinge with 2 mm steel pin, the 105 deg lid stop, the
  top-down dome and every v1 fit clearance.

## Checks (both variants, 12/2)

- No interference between `Body`, `Insert`, `Lid`, `LidInsert`, both controllers and (std) the four cells.
- Lid swing (`swing_check()`, 2.5 deg steps then 0.5 deg from 95 deg): the lid first touches the body at 105.5 deg,
  its own stop on the body knuckles. `LidInsert` and its pads clear everything through 108 deg.
- Overhangs (`overhangs()`) in print orientation: only the pin holes and the 1 mm inlay and panel ledges, as in v1.
- Every print mesh is closed.

## Rebuilding and exporting

`lib_case.py` builds a variant from an empty Fusion document. Run each step in `STEPS` as its own script call; one call
for everything times out. Pass the variant on the first step, `build_step(des, 'import', 'std')` (or `'pouch'`). The
document stores it in the user parameter `cell_rows`, and later steps read it back. Finish with
`build_hinge_joint(root, des)`. The `body_front` step takes several minutes; the MCP call times out, but Fusion
finishes it.

To change the panels, edit `R2_LAYOUT` and the helpers around it. Then roll the timeline back to the construction plane
`Face Body front blue`, delete everything after it, and rerun the panel steps (`body_front` through `lid_pockets`) and
`build_hinge_joint`.

Exports: `export_all(des, <variant>/export, <scratch dir>, label)`, ending that script with an exception so Fusion
rolls back the scratch components it adds for the print STEPs. Check the document afterwards: once, in the pouch
document, the rollback didn't happen, and the scratch components `Body (1)` etc. had to be deleted by hand. Then
`export_f3d(des, <variant>/fusion/SnipsCase_v2_<Variant>.f3d)` and `python3 tools/make_3mf.py` (all four variants; name them to rebuild only some, e.g. `std_blank`). Log each export in
`<variant>/export/_export_log.txt`.
