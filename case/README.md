# Snips carrying case

A protective, R2-D2-themed carry case for two v2.x controllers. They slide in nose first, standing upright with the
thumbsticks facing each other, with about 20 mm of the rear (USB) end standing above the body to grab. A flip-top dome
lid closes with magnets and turns on a knuckle hinge with a 2 mm steel pin.

| Version | What it is |
|---|---|
| [v2](v2/README.md) (current) | Wrist-strap slot at each end, stronger magnets, one case per shell variant: **std** (14500 shells, with four spare 14500 cells across the front) and **pouch** (pouch-cell shells) |
| [v1](v1/README.md) | The first printed case: one body with swappable std/pouch inserts, no strap storage |

| v2 std | v2 pouch |
|---|---|
| ![](v2/photos/snips_case_v2_std_01_closed.png) | ![](v2/photos/snips_case_v2_pouch_01_closed.png) |

Both v2 variants also come [blank](v2/README.md#blank-variants): plain white, with no panels or colour inlays, to
print in one colour or to decorate your own way.

Each version folder is laid out like `shell/`: `fusion/` (the `.f3d` master and the build library), `export/` (raw and
print-ready STL/STEP, multi-colour 3MF, export log) and `photos/`. In v2 each variant has its own `fusion/` and
`export/` under `v2/std/` and `v2/pouch/` (and `v2/std_blank/`, `v2/pouch_blank/`), built by the shared `v2/fusion/lib_case.py`.
