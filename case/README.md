# Snips carrying case

A protective, R2-D2-themed carry case for two v2.x controllers. They slide in nose first, standing upright with the
thumbsticks facing each other, with about 20 mm of the rear (USB) end standing above the body to grab. A flip-top dome
lid closes with magnets and turns on a knuckle hinge with a 2 mm steel pin. Each end has a slot for the controller's
wrist strap.

There is one case for each shell variant, because the standard shells need more room than the pouch shells. Design
notes, sizes and rebuild steps are in [v2/README.md](v2/README.md).

| Variant | For | Print files |
|---|---|---|
| **std** | Standard (14500) shells. Holds four spare 14500 cells across the front | [v2/std/export/print](v2/std/export/print/README.md) |
| **pouch** | Pouch-cell shells. No spare cells | [v2/pouch/export/print](v2/pouch/export/print/README.md) |
| **std_blank** | Same as std, plain white with no panels or colour inlays | [v2/std_blank/export/print](v2/std_blank/export/print/README.md) |
| **pouch_blank** | Same as pouch, plain white with no panels or colour inlays | [v2/pouch_blank/export/print](v2/pouch_blank/export/print/README.md) |

The blank variants are for printing in one colour, or as a base to decorate your own way.

| std | pouch |
|---|---|
| ![](v2/photos/snips_case_v2_std_01_closed.png) | ![](v2/photos/snips_case_v2_pouch_01_closed.png) |

A printed std case, with a pair of controllers and four spare cells:

<p align="center">
  <img src="../assets/snips-case.jpg" alt="The printed std case open, with four spare 14500 cells across the front, and a pair of Snips controllers in front of it" width="400">
</p>

<p align="center">
  <a href="../assets/videos/snips-case.mp4">
    <img src="../assets/videos/snips-case-poster.jpg" alt="Video: the std case with both controllers and four spare cells inside. Click to play" width="560">
  </a>
  <br>
  <em>Video: the case with both controllers packed (click to play)</em>
</p>

## Parts to buy

Quantities are for one case. A blank variant takes the same parts as its decorated one.

| Item | Part | std, std_blank | pouch, pouch_blank | Notes |
|---|---|---|---|---|
| Lid magnets | 6 mm dia. x 3 mm N52 disc magnet | 4 | — | Two pairs |
| Lid magnets | 6 mm dia. x 2 mm N52 disc magnet | — | 4 | Two pairs. The pouch case's pockets are sized for 2 mm magnets |
| Hinge pin | M2 x 60 mm stainless steel round rod | 1 | 1 | Smooth 2 mm rod, not threaded rod. Chamfer the ends if they're sharp |
| Felt (optional) | 0.5 mm adhesive felt | some | some | For the pocket walls and the hold-down pads |

You will also need CA glue or epoxy for the magnets, and glue dots or double-sided tape for the `LidInsert`. Assembly
steps are in each variant's print README.

## Layout

The case is laid out like `shell/`. Each variant has its own `fusion/` (the `.f3d` master) and `export/` (raw and
print-ready STL/STEP, multi-colour 3MF, export log) under `v2/<variant>/`. All four are built by the shared
`v2/fusion/lib_case.py`, and `v2/photos/` has renders of each.
