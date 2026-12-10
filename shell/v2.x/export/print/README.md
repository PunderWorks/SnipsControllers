# Snips shell v2: print-ready files

Every file is already in its print orientation (lowest point on Z=0, centred on XY). Don't rotate anything.
Designed for a **0.4 mm nozzle**, ~0.2 mm layers. No breakaway supports or support bucks are generated for v2:
use slicer supports where noted. Source of truth: `../../fusion/SnipsShell_v2.f3d` (rebuild library `lib_v2.py`).

| Part | Orientation | Supports |
|---|---|---|
| TopShell | **top side down**: the flat roof / cap cut face on the bed, seam rim up | only along the trigger cut-out (and small internal ceilings); no supports needed for the roof, face button tubes or edge arcs. The thumbstick cap is a separate part (StickCap), so the face the cap glues to is perfectly flat |
| StickCap | dome down (flat rim ring on the bed), cut face and the two 1.6 mm pegs up | light slicer supports under the dome flank (the S-curve is steeper than 45 deg); brim recommended (the bed contact is only the 0.8 mm rim ring). The bore is one straight wall up to the knob opening (feature "Cap underside gap fill"); it used to have a 0.57 mm groove whose edge printed as a flat overhang. Not yet test-printed with the fill. Glue to the TopShell seat ring; the pegs only fit one way (120 deg apart). Pegs 1.6 mm into 2.0 mm pockets (0.2 mm per side) with 0.3 mm lead-ins: tune `peg_clr` after a test fit |
| BottomShell | belly down, open side up (as modelled) | **yes, under the trigger scoop** (the outer edge arcs are limited to 45 deg overhang, so no brim is needed for them): the scoop slopes 33/35/21 deg above horizontal (57/55/69 deg overhang), so supports are needed there. A brim is still good for adhesion. Everything else (rib pillar, spring groove, post sockets) prints without supports |
| BottomShell_Pouch | belly down, open side up (as modelled) | same as BottomShell: slicer supports under the trigger scoop (expected, not yet test-printed). 30.3 mm tall instead of 33.7 mm. Uses `TriggerPost`; no BatteryPanel |
| BatteryPanel | outer face on the bed | none (short hook tabs; add a little support if your slicer complains) |
| Bumper | front face on the bed | **yes**, slicer supports (needed on test prints) |
| PowerButton | pusher end on the bed, stem up (flange overhangs 0.6 mm per side) | **yes**, slicer supports (needed on test prints) |
| FaceButton1-6 | flange on the bed, stem and cap up | none |
| SideButtonL1/L2, R1/R2 | flat base on the bed, D stem up | none |
| Trigger | big flat blade face on the bed, spring ear up | none expected |
| Trigger_Pouch | big flat blade face on the bed, spring ear up | none expected. Pouch variant only (use `Trigger` with `BottomShell`) |
| TriggerPost | lying along X on its single rear flat (`trig_post_flat` 0.55 mm, the D flat: the post has no other flat) | none |

## Variants
Standard build: `BottomShell` + `Trigger` + `BatteryPanel` (14500 cell). Pouch build: `BottomShell_Pouch` + `Trigger_Pouch` (YDL103035
pouch cell, no BatteryPanel). TopShell, buttons, Bumper and TriggerPost are shared. Overall size: 35.0 x 80.65 mm,
33.70 mm tall (standard) vs 30.32 mm (pouch), measured flat top surface to flat bottom.

## OLED walls (TopShell)
Three walls (left, right, rear; front open) hang from the roof around the seated OLED PCB, 1.2 mm thick with 0.2 mm clearance (`oled_wall_t`, `oled_wall_clr`), from the PCB underside up into the roof. The module slides in from the front below the walls, then lifts into them; the tape pads hold it up.

## Wrist strap anchor
`BottomShell` and `BottomShell_Pouch` each have two vertical 1.5 x 3.4 mm slots through the rear-left corner (2.2 mm bar between
them) for a 3 x 1 mm strap loop. Slots are narrow and tall with rounded ends, so they print without supports. Parameters:
`strap_loop_w`, `strap_loop_t`, `strap_clr`, `strap_bar_w`, `strap_x`, `strap_z`, `strap_cut_y`.

## 14500 bay ceiling and markings (BottomShell only)
- 0.7 mm printed ceiling over the cell at the rear (positive) end and the front (negative) end of the bay, open under the XBee module,
  radial clearance to the cell unchanged (`bay_ceil_*` parameters). Printed belly down the new part is a domed roof over the cell trench: the surface is steeper than 45 deg up to the arc tips, then the last ~10.6 mm (between the arc tips) curves over to horizontal and has to bridge. Expect it to print with bridge settings; check the preview and add slicer supports only if the dome sags (not yet test-printed).
- Engraved + / - at the two ends of both ledges (`pol_*` parameters, 0.6 mm deep). The ledge faces down onto supports when printed belly down, so
  only the simple + and - marks go there; the text did not print cleanly. The cell note ("LI-ION" right, "14500" left) and a second set of + / - are
  engraved in the inner (cell side) face of `BatteryPanel`, which prints face up (`pp_*` parameters, 0.5 mm deep, reading rear to front).
- The negative end continues the same round ceiling to the front contact holder (no flat roof; the bore bridges the same ~10.6 mm as the rest of the ceiling). The battery opening and `BatteryPanel` are ~6.5 mm longer than before so the cell drops straight out; the panel's hook tabs go under two pads beside the contact holder. The front contact holder sits 2.5 mm further forward than the first prints (`bay_front_y`), so the cell has room and the rear contact spring is not over-compressed.

- Contact pockets have crush ribs (0.05 mm interference per side, `bay_ret_*`), a lead-in chamfer and wire relief steps in the cheek tops. Test-print the pocket first; if a contact is too tight or loose change `bay_ret_rib_int` rather than the clearance.

## Trigger notes
- Both triggers are filleted where a finger touches them: the long edges across the blade (nose, bottom-flat corners, rear corner) at 1.2 mm (`trig_edge_r`, only below `trig_edge_zmax`) and the outline of both side faces along the finger blade, from the rear face near the hub round the bottom and along the nose diagonal, at 1.0 mm (`trig_side_r`). 1.2 mm does not compute on the side outline, because of sliver edges at the ramp teeth and hub; the rest of the outline (ledge, ramp, hub pockets) stays sharp.
- `Trigger` has a stop lug on the right side of its rear face (`trig_stop_*`, 1.5 mm proud) that meets the BottomShell wall so the trigger cannot swing forward past rest (first contact 1-2 deg forward of rest). Trigger_Pouch has the same stop lug (it rests against the pouch shell wall at the rest pose).
- Both triggers rest 8 deg forward of vertical (`trig_rest_deg`, `pt_rest_deg`); the pull is 28 deg beyond that.
  `Trigger` was regenerated for this, so reprint it if you printed an earlier one.
- The trigger spring slots (ear slot and fixed-leg groove) are 0.8 mm wide, parametric (`trig_leg_slot`, `trig_groove_w`). Print a short test coupon first if the 0.35 mm wire does not slide in, and ream rather than change the model.
- The rib pillar (`trig_pil_*`) supports the rib so the BottomShell needs no support there.
- Trigger return spring (not printed): a steel torsion spring of 0.35 mm wire, coil ID 3.65 mm / OD 4.35 mm, 2 turns,
  legs 6.5 mm straight plus a 1.5 mm 90 degree hook on each end, about 180 degrees between the legs at rest, on the
  printed D-post. The pull winds the coil tighter; expect roughly 0.5 N at a 30 mm lever at rest (an estimate; tune on
  the bench). More detail: `claude/trigger-torsion-spring.md` in the Snips project.
- PCB / shell screws: four **M2 x 10 mm** coarse-thread self-tapping screws for plastic (Torx button head, 4 mm head;
  any head under 4.4 mm fits), up from the belly through the PCB holes into the top-shell posts, 4 mm of thread in each
  post (`screw_len`, `post_engage`). Fine-pitch M2 self-tappers held poorly. The head wells are 15.2 mm deep on
  BottomShell and 11.8 mm on BottomShell_Pouch, so use a driver with that much reach. Slice the TopShell with 4-5
  perimeters so the threads cut solid plastic, not infill. For a different screw length change `screw_len`: the head
  seat follows it. An 8 mm screw does not fit this way: its seat would break into the XBee carrier relief.
- `../reference/` holds non-printing parts (XBee carrier, thumbstick knob, spring, OLED, 14500 cell, contact clip, contacts block) in the same coordinates for checking fit.

## Regenerating
Run from `tools/` (they find `export/stl|step` and `print/` from their own location; override with `SNIPS_EXPORT_DIR` / `SNIPS_PRINT_DIR`):
`python export_print.py` (STL) and `python step_orient.py` (STEP). Orientations live in `export_print_cfg.py`.
Needs numpy, scipy, trimesh, rtree and build123d. (`build_sup.py`, `gen_buck.py`, `gen_supports.py` generate breakaway supports and support bucks, which v2 doesn't use.)

## Trigger post lock (BottomShell and BottomShell_Pouch)
The post is dropped into the U-slots with its neck lined up with the two lips, then pushed 1 mm toward -x (`lk_slide`): the left end goes into a
closed pocket and the end piece goes under the lips. Each lip is a wedge 1.2 mm wide (`lk_lip_w`) with a vertical tip face and a 45 deg underside
sloping into the wall, so it prints without supports. The earlier 0.6 mm square-underside lips did not print on a 0.4 mm nozzle and the post fell out.
