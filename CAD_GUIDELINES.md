# CAD modeling guidelines

How we design every CAD model in this repo: the shell, and any other printed parts, fixtures or enclosures. Each model
lives in its own top-level folder (e.g. `shell/`) with a README for its own layout, export commands and part notes.
This file covers how to design.

The target printer is FDM with a **0.4 mm nozzle** at about **0.2 mm layers** unless a model's print README says otherwise.
Examples below come from the shell, the first model, but the rules apply to all of them.

## Printability

1. **Every part must print cleanly and easily.** Decide on a part's print orientation while you design it, not
   after. A part that only works in CAD is not done.
2. **Prefer no supports.** Design so the part prints support-free in its print orientation. Some parts genuinely
   need supports (e.g. the v2 shell's trigger scoop). When that happens, say where in the model's print README.
3. **Keep overhangs to a minimum.** Use a 45° chamfer or slope instead of a flat overhang that needs support,
   unless the geometry really requires the overhang. Bridges are fine over short spans. Long bridges and shallow
   domes need checking in the slicer preview.
4. **Design for the nozzle.** Geometry that looks fine in CAD can come out tiny, fragile or not print at all. Keep
   walls, ribs, lips, pegs and text a sensible multiple of the 0.4 mm line width.
   - Example: the 0.6 mm square-underside lips on the v2 trigger post lock did not print, and the post fell out.
     They were replaced with 1.2 mm wedges that have a 45° underside.
   - Example: small engraved text on a downward-facing, supported surface did not print cleanly. It was moved to
     a face-up surface.
5. **Avoid weak features.** Thin walls, thin extrusions and narrow gaps between features are where parts crack
   and break. Thicken them, fillet the root, or rethink the feature.
6. **Allow for material tolerances.** Printed parts are not CAD-exact. Give every fit (slide, press, snap, peg,
   pocket) an explicit clearance as a named parameter so it can be tuned after a test print. Values that have worked
   so far: about 0.2 mm per side for slip fits such as pegs in pockets and walls around a PCB, and 0.25 mm radial
   around the cell. For a new or tight fit, print a small test coupon before printing the whole part.

## Assembly

7. **Every part must work in the full assembly.** Check it against everything around it in the full model:
   - no interference in the assembled position, and
   - no interference along the way in. Sliding, dropping or rotating the part into place must be possible
     (e.g. the 14500 cell in the shell was checked for 0–14 mm of drop travel).
   Include the reference parts (the PCB and anything else the model has to fit around, such as the cell, XBee or
   OLED) in the check, and check moving parts (triggers, buttons, hinges) across their full travel.

## Modeling practice

8. **Use the CAD tools, not repeated geometry.** Use fillets, chamfers, hole features, mirror, pattern, copy,
   loft and similar features so a change is made in one place.
9. **Don't overuse sketches.** If a feature can come from mirroring, patterning, cloning or lofting existing
   geometry, use that instead of drawing a new sketch.
10. **Keep the timeline clean.** History should be in a sensible order, easy to follow, and easy to edit without
    breaking later features. Delete dead or suppressed features you don't need. Avoid features that only work
    because of the order they happen to be in.
11. **Parameterize.** Dimensions that matter for fit or function are named user parameters (e.g. `trig_rest_deg`,
    `strap_bar_w`, `bay_ret_rib_int`), not typed-in numbers. Name new ones with the same prefix as their feature.
    Mention them in the README section for that feature.
12. **Organize and label.** Every component, body and sketch gets a name that says what it is or does. Reference
    (non-printing) parts end in `_Ref`. Variants use a suffix (`_Pouch`).

## Files in the repo

13. **The `.f3d` is the source of truth and must be current.** Whenever a model changes, export its Fusion archive
    into the repo and commit it with the exports made from it.
14. **Export every non-reference part as STL and STEP in its print orientation.** Keep reference (non-printing)
    parts separate from printable ones, and keep a log of what was exported and when. Use the same layout as the shell
    (`<model>/<version>/fusion/`, `export/stl|step`, `export/print/`, `export/reference/`, `export/_export_log.txt`;
    see `shell/README.md`) for new models unless there's a reason not to.
15. **Document print notes.** Each part's orientation and support needs go in a table in the model's print README.
    Write "not yet test-printed" until it has been printed.
