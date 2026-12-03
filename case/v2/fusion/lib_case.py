"""Helpers for building the Snips carrying case v2 in Fusion (units: cm in the API, mm in expressions).
Run inside Fusion's script engine; import with sys.path.insert(0, <this folder>).

Two variants, one Fusion document each, built by this one library:
  'std'   for standard (14500) shells: strap slot at each end and four spare 14500 cells across the front.
  'pouch' for pouch-cell shells: strap slots only (no cells), so it stays as deep as v1.
The variant is chosen with set_variant() / build_step(des, step, variant) and stored in the document as the
user parameter cell_rows (1 = std, 0 = pouch). Variant-dependent parameters are {'std': .., 'pouch': ..} dicts.

Case axes: Z up (case standing on the table), X along the long side (the two controllers sit at -X and +X,
sticks facing each other across X = 0), Y across the short side (the hinge is on the +Y side).
Controller axes (shell model): x across, y along (nose/trigger end +y, USB/power end -y), z up (top shell +z).
Controller A sits at -X with its top facing +X; controller B is A turned 180 deg about Z.
"""
import adsk.core, adsk.fusion, math, os

P3 = adsk.core.Point3D.create
V3 = adsk.core.Vector3D.create
VI = adsk.core.ValueInput.createByString
FE = adsk.fusion.FeatureOperations

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
SHELL_STEP = os.path.join(REPO, 'shell', 'v2.x', 'export', 'step')
SHELL_REF_STEP = os.path.join(REPO, 'shell', 'v2.x', 'export', 'reference', 'step')


def app_design():
    app = adsk.core.Application.get()
    return app, adsk.fusion.Design.cast(app.activeProduct)


def ev_cm(des, expr):
    p = des.userParameters.itemByName(expr.strip())
    if p is not None:
        return p.value
    return des.unitsManager.evaluateExpression(expr, 'cm')


def ev_mm(des, expr):
    return ev_cm(des, expr) * 10.0


VARIANT = 'std'


def set_variant(v):
    global VARIANT
    if v not in ('std', 'pouch'):
        raise ValueError('variant must be std or pouch')
    VARIANT = v


def variant_of(des):
    """Variant stored in the document (cell_rows), or None in an empty document."""
    p = des.userParameters.itemByName('cell_rows')
    return None if p is None else ('std' if p.value > 0.5 else 'pouch')


# ---------------------------------------------------------------- parameters
# (name, expression, comment). Controller facts come from the v2.x shell exports (shell coordinates, mm).
PARAMS = [
    # controller (v2.x shell) envelope, measured from the exported STLs
    ('ctrl_w', '35 mm', 'Controller shell width (shell x)'),
    ('ctrl_top', '16.2 mm', 'Controller top-shell flat surface (shell z)'),
    ('ctrl_bot', '-17.5 mm', 'Standard (14500) bottom-shell flat surface (shell z)'),
    ('ctrl_bot_pouch', '-14.12 mm', 'Pouch bottom-shell flat surface (shell z)'),
    ('ctrl_r', '4 mm', 'Shell long-edge corner radius, as seen end-on (belly and top)'),
    ('ctrl_nose_y', '32.4 mm', 'Shell nose (trigger end) face (shell y)'),
    ('ctrl_rear_y', '-50.25 mm', 'Shell rear (USB end) face (shell y)'),
    ('ctrl_pwr_y', '-51.25 mm', 'Power button tip, rear end (shell y)'),
    ('knob_top', '31.11 mm', 'Thumbstick knob top (shell z)'),
    ('knob_hw', '8.45 mm', 'Thumbstick knob cap half-width'),
    ('cap_top', '21.5 mm', 'Stick ring (StickCap) top (shell z)'),
    ('cap_hw', '16 mm', 'Stick ring half-width at its base'),
    ('cap_top_hw', '12.7 mm', 'Stick ring half-width at its top'),
    ('sb_out', '18.5 mm', 'Side buttons, outer face (shell |x|)'),
    ('sb_z0', '2.65 mm', 'Side buttons, lower edge (shell z)'),
    ('sb_z1', '8.45 mm', 'Side buttons, upper edge (shell z)'),
    ('bump_tip_y', '34.4 mm', 'Nose bumper button tip (shell y), 2 mm proud of the nose'),
    ('bump_hw', '10 mm', 'Nose bumper half-width (shell x)'),
    ('bump_z0', '-1.6 mm', 'Nose bumper lower edge (shell z)'),
    ('bump_z1', '4.8 mm', 'Nose bumper upper edge (shell z)'),
    # fit
    ('fit_clr', '0.6 mm', 'Pocket clearance per side around the controller (room for 0.5 mm adhesive felt)'),
    ('knob_gap', '2 mm', 'Gap from the thumbstick knob top to the centre divider (generous: never click the stick)'),
    ('div_t', '4 mm', 'Centre divider thickness between the two knobs'),
    ('sb_clr', '1.5 mm', 'Side-button groove clearance (depth past the button face and along it), generous so nothing presses them'),
    ('trig_hw', '10 mm', 'Trigger half-width (shell x: -9.45..10 standard, -8.25..10 pouch)'),
    ('trig_clr', '1.5 mm', 'Trigger relief clearance each side'),
    ('trig_rel_d', '1.5 mm', 'Trigger relief depth into the belly wall (the trigger sits 0.3 mm inside the belly plane)'),
    ('grab_len', '20 mm', 'Length of shell left standing above the body rim to grab'),
    # variant
    ('cell_rows', {'std': '1', 'pouch': '0'}, 'Variant switch: 1 = standard (14500) case with a row of spare cells, 0 = pouch case (no cells)', ''),
    # insert
    ('ins_clr', '0.2 mm', 'Insert-to-body slip clearance per side'),
    ('strap_rib', '3.5 mm', 'Insert rib between the pocket belly face and the strap slot (2 mm behind the trigger relief)'),
    ('strap_slot_w', '11 mm', 'Strap slot width (X). Holds the 9.35 mm thick strap connector on edge, the 8 mm slider and the folded 3.35 mm cord'),
    ('strap_slot_len', '32 mm', 'Strap slot length (Y). Connector 14 mm, slider 17 mm wide'),
    ('ins_wall_side', '3.2 mm', 'Insert wall along the long sides (Y), outside the side-button grooves'),
    ('cell_d', '14.5 mm', 'Spare 14500 cell diameter'),
    ('cell_len', '51 mm', 'Spare cell length, button included (Keeppower 1300 mAh 14500s measured 50-51 mm, 12/2; sets the bore depth)'),
    ('cell_clr', '0.35 mm', 'Cell bore clearance (radial)'),
    ('cell_bore_d', 'cell_d + 2 * cell_clr', 'Cell bore diameter'),
    ('cell_proud', '10 mm', 'Cells stand this far above the insert top, to pinch them out'),
    ('cell_web', '2.4 mm', 'Insert wall between the cell bores and the side-button grooves'),
    ('cell_front_wall', '2 mm', 'Insert wall in front of the cell bores'),
    ('ins_floor', '4.5 mm', 'Insert floor thickness under the shell nose'),
    ('bump_rec_d', '3.5 mm', 'Bumper recess depth in the insert floor (bumper is 2 mm proud, so 1.5 mm under its tip)'),
    ('bump_rec_clr', '1.5 mm', 'Bumper recess clearance per side'),
    # body
    ('body_wall', '4 mm', 'Body wall thickness'),
    ('body_floor', '3 mm', 'Body floor thickness'),
    ('body_r', '10 mm', 'Body plan corner radius (outside)'),
    ('lip_h', '3 mm', 'Lid-locating lip height above the body rim'),
    ('lip_t', '1.6 mm', 'Lip thickness (inner part of the body wall)'),
    ('lip_clr', '0.2 mm', 'Lid skirt to lip clearance per side'),
    # lid
    ('lid_ceil', '3 mm', 'Lid top thickness'),
    ('pwr_clr', '1.5 mm', 'Clearance from the power button tip to the lid ceiling'),
    ('lid_strap_room', '8 mm', 'Extra lid headroom for the coiled wrist straps'),
    # derived positions (case coordinates)
    ('ctrl_off', 'knob_top + knob_gap + div_t / 2', 'Case X of each controller''s shell z = 0 plane (A at -X, B at +X)'),
    ('floor_z', 'ins_floor', 'Case Z the shell nose rests at (insert bottom is Z = 0)'),
    ('ctrl_z0', 'floor_z + ctrl_nose_y', 'Case Z of the shell y = 0 plane'),
    ('rim_z', 'ctrl_z0 - (ctrl_rear_y + grab_len)', 'Body rim height (outer wall top)'),
    ('ins_top_z', 'rim_z + lip_h', 'Insert top (flush with the lip top)'),
    ('pocket_hx', 'ctrl_off - ctrl_bot + fit_clr', 'Pocket belly face, |X| (standard shell)'),
    ('pocket_hx_pouch', 'ctrl_off - ctrl_bot_pouch + fit_clr', 'Pocket belly face, |X| (pouch shell)'),
    ('pocket_belly', {'std': 'pocket_hx', 'pouch': 'pocket_hx_pouch'}, 'Pocket belly face, |X|, for this variant'),
    ('ins_hx', 'pocket_belly + strap_rib + strap_slot_w', 'Insert outer half-length (X); the strap slot is open to the body end wall'),
    ('ins_back', 'ctrl_w / 2 + fit_clr + ins_wall_side', 'Insert back face, from the controllers\' centreline (Y)'),
    ('ins_front', 'ins_back + cell_rows * (sb_out + sb_clr + cell_web + cell_bore_d + cell_front_wall - ins_back)', 'Insert front face, from the controllers\' centreline (Y): the cell row in the std variant'),
    ('ins_hy', '(ins_back + ins_front) / 2', 'Insert outer half-width (Y)'),
    ('ctrl_dy', '(ins_front - ins_back) / 2', 'Case Y of the controllers\' centreline (moved back so the case stays symmetric about Y = 0)'),
    ('cell_y', 'ctrl_dy - (sb_out + sb_clr + cell_web + cell_bore_d / 2)', 'Case Y of the cell row (std)'),
    ('cell_pitch', 'ins_hx / 2', 'Cell spacing (X): four cells evenly spaced across the insert, at +/- pitch / 2 and +/- 1.5 pitch'),
    ('strap_y0', 'cell_rows * (cell_y + cell_bore_d / 2 + cell_web) + (1 - cell_rows) * (-strap_slot_len / 2)', 'Strap slot front end (Y): behind the cell row in the std variant, centred in the pouch variant'),
    ('in_hx', 'ins_hx + ins_clr', 'Body inner half-length (X)'),
    ('in_hy', 'ins_hy + ins_clr', 'Body inner half-width (Y)'),
    ('out_hx', 'in_hx + body_wall', 'Body outer half-length (X)'),
    ('out_hy', 'in_hy + body_wall', 'Body outer half-width (Y)'),
    ('lid_in_z', 'ctrl_z0 - ctrl_pwr_y + pwr_clr + lid_strap_room', 'Lid ceiling (inside) height'),
    ('lid_top_z', 'lid_in_z + lid_ceil', 'Lid top (outside) height before the dome rounding'),
]


def ensure_params(des, params=PARAMS):
    up = des.userParameters
    for item in params:
        name, expr, comment = item[:3]
        if isinstance(expr, dict):
            expr = expr[VARIANT]
        unit = item[3] if len(item) > 3 else 'mm'
        p = up.itemByName(name)
        if p is None:
            up.add(name, VI(expr), unit, comment)
        else:
            p.expression = expr
            p.comment = comment


# ---------------------------------------------------------------- reference controllers
REF_PARTS = ['TopShell', 'BottomShell', 'BottomShell_Pouch', 'StickCap', 'Bumper', 'PowerButton',
             'SideButtonL1', 'SideButtonL2', 'SideButtonR1', 'SideButtonR2', 'Trigger', 'TriggerPost',
             'FaceButton1', 'FaceButton2', 'FaceButton3', 'FaceButton4', 'FaceButton5', 'FaceButton6']
REF_EXTRA = [os.path.join(SHELL_REF_STEP, 'ThumbstickKnob_Ref.step')]


def import_controller_ref(root, des):
    """Import the v2.x shell parts into a hidden ShellImport_Ref component (one sub-component per STEP file),
    then copy every body into Controller_Ref as plain bodies named after their part. The import stays in the
    design so the copies keep valid references; placement is done with Move features (place_controller_refs)."""
    imp = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
    imp.component.name = 'ShellImport_Ref'
    im = adsk.core.Application.get().importManager
    paths = [os.path.join(SHELL_STEP, p + '.step') for p in REF_PARTS] + REF_EXTRA
    for p in paths:
        im.importToTarget(im.createSTEPImportOptions(p), imp.component)
    occ = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
    comp = occ.component
    comp.name = 'Controller_Ref'
    occ.activate()
    for child in list(imp.childOccurrences):   # proxies in the root context
        name = child.component.name
        bodies = []
        for o in [child] + list(child.childOccurrences):
            bodies += list(o.bRepBodies)
        for k, b in enumerate(bodies):
            f = comp.features.copyPasteBodies.add(b)
            f.bodies.item(0).name = name if len(bodies) == 1 else '%s_%d' % (name, k + 1)
    imp.isLightBulbOn = False
    des.activateRootComponent()
    return occ


def _move_rotate(comp, bodies, axis, deg, name):
    col = adsk.core.ObjectCollection.create()
    for b in bodies: col.add(b)
    mi = comp.features.moveFeatures.createInput2(col)
    m = adsk.core.Matrix3D.create()
    m.setToRotation(math.radians(deg), axis, P3(0, 0, 0))
    mi.defineAsFreeMove(m)   # fixed 90/180 deg turn about a world axis through the origin
    f = comp.features.moveFeatures.add(mi); f.name = name
    return f


def _move_xyz(comp, bodies, x, y, z, name):
    col = adsk.core.ObjectCollection.create()
    for b in bodies: col.add(b)
    mi = comp.features.moveFeatures.createInput2(col)
    mi.defineAsTranslateXYZ(VI(x), VI(y), VI(z), True)
    f = comp.features.moveFeatures.add(mi); f.name = name
    return f


def place_controller_refs(root, des):
    """Place controller A (at -X, top facing +X) with parametric Move features, then make
    ControllerB_Ref as a copy of A turned 180 deg about Z. Occurrences stay at identity:
    rotated occurrence positions do not survive a snapshot in this Fusion build."""
    occ = [o for o in root.occurrences if o.component.name == 'Controller_Ref'][0]
    comp = occ.component
    comp.name = 'ControllerA_Ref'
    occ.activate()
    bodies = list(comp.bRepBodies)
    _move_rotate(comp, bodies, V3(1, 0, 0), -90, 'Ctrl A lay nose down')
    _move_rotate(comp, list(comp.bRepBodies), V3(0, 0, 1), -90, 'Ctrl A top to +X')
    _move_xyz(comp, list(comp.bRepBodies), '-ctrl_off', 'ctrl_dy', 'ctrl_z0', 'Ctrl A position')
    occ_b = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
    cb = occ_b.component
    cb.name = 'ControllerB_Ref'
    occ_b.activate()
    for b in list(occ.bRepBodies):
        f = cb.features.copyPasteBodies.add(b)
        f.bodies.item(0).name = b.name
    _move_rotate(cb, list(cb.bRepBodies), V3(0, 0, 1), 180, 'Ctrl B face A')
    _move_xyz(cb, list(cb.bRepBodies), '0 mm', '2 * ctrl_dy', '0 mm', 'Ctrl B position')   # the turn put it at -ctrl_dy
    keep = set(b.name for b in ref_bodies(root, VARIANT))
    for c in (comp, cb):
        for b in c.bRepBodies:
            b.isLightBulbOn = b.name in keep
    des.activateRootComponent()
    return occ, occ_b


# ---------------------------------------------------------------- sketch / feature helpers
def new_component(root, name):
    for o in list(root.occurrences):
        if o.component.name == name:
            o.deleteMe()
    occ = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
    occ.component.name = name
    occ.activate()   # build inside the component so cuts resolve their targets
    return occ


def rrect(sk, des, left, right, bottom, top, r=None):
    """Axis-aligned rectangle from four signed edge-position expressions (no edge on an axis), each edge
    dimensioned to the sketch origin by its expression; optional corner radius expression r."""
    Ls = sk.sketchCurves.sketchLines
    dm = sk.sketchDimensions
    o = sk.originPoint
    xl, xr, yb, yt = [ev_cm(des, e) for e in (left, right, bottom, top)]
    rect = Ls.addTwoPointRectangle(P3(xl, yb, 0), P3(xr, yt, 0))
    lines = [rect.item(i) for i in range(4)]
    def horiz(l): return abs(l.startSketchPoint.geometry.y - l.endSketchPoint.geometry.y) < 1e-9
    hs = [l for l in lines if horiz(l)]; vs = [l for l in lines if not horiz(l)]
    bot_l = min(hs, key=lambda l: l.startSketchPoint.geometry.y); top_l = max(hs, key=lambda l: l.startSketchPoint.geometry.y)
    lft_l = min(vs, key=lambda l: l.startSketchPoint.geometry.x); rgt_l = max(vs, key=lambda l: l.startSketchPoint.geometry.x)
    gc = sk.geometricConstraints
    for l in (top_l, bot_l): gc.addHorizontal(l)
    for l in (lft_l, rgt_l): gc.addVertical(l)
    def pos(expr, val): return '(%s)' % expr if val > 0 else '-(%s)' % expr
    _try_dim(lambda: dm.addOffsetDimension(lft_l, o, P3((xl + xr) / 2, yb - 1, 0)), pos(left, xl))
    _try_dim(lambda: dm.addOffsetDimension(bot_l, o, P3(xr + 1, (yt + yb) / 2, 0)), pos(bottom, yb))
    _try_dim(lambda: dm.addOffsetDimension(lft_l, rgt_l.startSketchPoint, P3((xl + xr) / 2, yt + 1, 0)), '(%s) - (%s)' % (right, left))
    _try_dim(lambda: dm.addOffsetDimension(bot_l, top_l.startSketchPoint, P3(xl - 1, (yt + yb) / 2, 0)), '(%s) - (%s)' % (top, bottom))
    if r:
        rv = ev_cm(des, r)
        A = sk.sketchCurves.sketchArcs
        e = min(0.05, rv / 4)
        corners = [(top_l, P3(xr - e, yt, 0), rgt_l, P3(xr, yt - e, 0)), (top_l, P3(xl + e, yt, 0), lft_l, P3(xl, yt - e, 0)),
                   (bot_l, P3(xr - e, yb, 0), rgt_l, P3(xr, yb + e, 0)), (bot_l, P3(xl + e, yb, 0), lft_l, P3(xl, yb + e, 0))]
        first = None
        for l1, p1, l2, p2 in corners:
            arc = A.addFillet(l1, p1, l2, p2, rv)
            if first is None:
                c = arc.centerSketchPoint.geometry
                dd = dm.addRadialDimension(arc, P3(c.x + 0.3, c.y + 0.3, 0)); dd.parameter.expression = r
                first = arc
            else:
                gc.addEqual(first, arc)
    return rect


def all_profiles(sk):
    col = adsk.core.ObjectCollection.create()
    for p in sk.profiles: col.add(p)
    return col


def outer_profile(sk):
    return max(sk.profiles, key=lambda p: p.areaProperties().area)


def ext(comp, prof, start, dist, op, name, target=None):
    """Extrude prof (profile or collection) from Z = start (expression, from the sketch plane) by dist (expression, signed)."""
    inp = comp.features.extrudeFeatures.createInput(prof, op)
    inp.setDistanceExtent(False, VI(dist))
    inp.startExtent = adsk.fusion.OffsetStartDefinition.create(VI(start))
    if target is not None:
        inp.participantBodies = list(target) if isinstance(target, (list, tuple)) else [target]
    f = comp.features.extrudeFeatures.add(inp)
    f.name = name
    return f


def xy_sketch(comp, name):
    sk = comp.sketches.add(comp.xYConstructionPlane)
    sk.name = name
    return sk


def edges_where(body, pred):
    col = adsk.core.ObjectCollection.create()
    for e in body.edges:
        if pred(e): col.add(e)
    return col


def _ez(e):
    """(zmin, zmax) of an edge in mm."""
    bb = e.boundingBox
    return bb.minPoint.z * 10, bb.maxPoint.z * 10


def fillet(comp, edges, r, name):
    fi = comp.features.filletFeatures.createInput()
    fi.addConstantRadiusEdgeSet(edges, VI(r), True)
    f = comp.features.filletFeatures.add(fi); f.name = name
    return f


def chamfer(comp, edges, d, name):
    ci = comp.features.chamferFeatures.createInput2()
    ci.chamferEdgeSets.addEqualDistanceChamferEdgeSet(edges, VI(d), True)
    f = comp.features.chamferFeatures.add(ci); f.name = name
    return f


def horizontal_edges_at(body, z_mm, tol=0.01):
    return edges_where(body, lambda e: abs(_ez(e)[0] - z_mm) < tol and abs(_ez(e)[1] - z_mm) < tol)


# ---------------------------------------------------------------- more parameters
PARAMS_2 = [
    ('ins_r', 'body_r - body_wall - ins_clr', 'Insert plan corner radius'),
    ('in_r', 'body_r - body_wall', 'Body inner plan corner radius'),
    ('lip_hx', 'out_hx - (body_wall - lip_t)', 'Lip outer half-length (X)'),
    ('lip_hy', 'out_hy - (body_wall - lip_t)', 'Lip outer half-width (Y)'),
    ('lip_r', 'body_r - (body_wall - lip_t)', 'Lip outer plan corner radius'),
    ('lid_wall', 'body_wall - lip_t - lip_clr', 'Lid skirt wall thickness'),
    ('lid_r_in', 'lip_r + lip_clr', 'Lid cavity plan corner radius'),
    ('dome_ch', '8 mm', 'Lid top-edge 45 deg chamfer (the dome; prints top-down with no overhang past 45 deg)'),
    ('dome_r', '6 mm', 'Rounding where the dome chamfer meets the side walls (stays within 45 deg of vertical)'),
    ('dome_in_ch', 'dome_ch + lid_wall * sqrt(2) - lid_wall - lid_ceil', 'Chamfer on the lid cavity top edges, parallel to the dome chamfer so the wall stays lid_wall thick'),
    ('pocket_mouth_ch', '1 mm', 'Lead-in chamfer on the pocket mouths'),
    ('body_base_ch', '0.8 mm', 'Chamfer on the body bottom edge (also stops elephant foot)'),
    ('rim_round', '0.8 mm', 'Small rounding on the body rim and lid skirt outer edges'),
    ('knob_ch_r', '3 mm', 'Corner radius at the divider end of the knob channel'),
]


# ---------------------------------------------------------------- body
def build_body(root, des):
    occ = new_component(root, 'Body')
    c = occ.component
    sk = xy_sketch(c, 'Body plan')
    rrect(sk, des, '-out_hx', 'out_hx', '-out_hy', 'out_hy', 'body_r')
    body = ext(c, outer_profile(sk), '-body_floor', 'rim_z + body_floor', FE.NewBodyFeatureOperation, 'Body block').bodies.item(0)
    body.name = 'Body'
    sk2 = xy_sketch(c, 'Body cavity')
    rrect(sk2, des, '-in_hx', 'in_hx', '-in_hy', 'in_hy', 'in_r')
    ext(c, outer_profile(sk2), '0 mm', 'ins_top_z', FE.CutFeatureOperation, 'Body cavity', body)
    sk3 = xy_sketch(c, 'Lip')
    rrect(sk3, des, '-lip_hx', 'lip_hx', '-lip_hy', 'lip_hy', 'lip_r')
    rrect(sk3, des, '-in_hx', 'in_hx', '-in_hy', 'in_hy', 'in_r')
    ring = [p for p in sk3.profiles if p.profileLoops.count == 2][0]
    ext(c, ring, 'rim_z', 'lip_h', FE.JoinFeatureOperation, 'Lip', body)
    zb = -ev_mm(des, 'body_floor')
    chamfer(c, _outer_loop_edges(body, zb, des), 'body_base_ch', 'Base chamfer')
    rim_out = _outer_loop_edges(body, ev_mm(des, 'rim_z'), des)
    fillet(c, rim_out, 'rim_round', 'Rim rounding')
    return occ


# ---------------------------------------------------------------- inserts
def Y(expr):
    """Case Y expression of a controller-relative (shell x) Y expression: the controllers sit at Y = ctrl_dy."""
    return 'ctrl_dy + (%s)' % expr


def _pocket_sketch(c, des, side, belly):
    """Pocket outline for one controller. side -1 = A (at -X), +1 = B. belly is the pocket belly face |X| expression.
    The pocket is the controller's end-on silhouette plus fit_clr, swept the full depth (it is the insertion path)."""
    sk = xy_sketch(c, 'Pocket %s' % ('A' if side < 0 else 'B'))
    def X(shell_z):   # case X expression of a shell-z expression
        return '(%s) - ctrl_off' % shell_z if side < 0 else 'ctrl_off - (%s)' % shell_z
    def span(a, b):   # left/right in X from two shell-z expressions
        xa, xb = X(a), X(b)
        return (xa, xb) if side < 0 else (xb, xa)
    # main shell
    l, r = ('-(%s)' % belly, X('ctrl_top + fit_clr')) if side < 0 else (X('ctrl_top + fit_clr'), belly)
    rrect(sk, des, l, r, Y('-(ctrl_w / 2 + fit_clr)'), Y('ctrl_w / 2 + fit_clr'), 'ctrl_r + fit_clr')
    # side-button grooves
    l, r = span('sb_z0 - sb_clr', 'sb_z1 + sb_clr')
    rrect(sk, des, l, r, Y('-(sb_out + sb_clr)'), Y('-(ctrl_w / 2)'))
    rrect(sk, des, l, r, Y('ctrl_w / 2'), Y('sb_out + sb_clr'))
    # trigger relief in the belly wall, full height (the trigger slides down it)
    if side < 0:
        l, r = '-((%s) + trig_rel_d)' % belly, '-((%s) - 1 mm)' % belly
    else:
        l, r = '(%s) - 1 mm' % belly, '(%s) + trig_rel_d' % belly
    rrect(sk, des, l, r, Y('-(trig_hw + trig_clr)'), Y('trig_hw + trig_clr'))
    # stick ring
    l, r = span('ctrl_top - 1 mm', 'cap_top + fit_clr')
    rrect(sk, des, l, r, Y('-(cap_hw + fit_clr)'), Y('cap_hw + fit_clr'))
    # knob channel, up to the divider
    l, r = (X('cap_top'), '-(div_t / 2)') if side < 0 else ('div_t / 2', X('cap_top'))
    rrect(sk, des, l, r, Y('-(knob_hw + fit_clr)'), Y('knob_hw + fit_clr'), 'knob_ch_r')
    return sk


def _bump_sketch(c, des, side):
    sk = xy_sketch(c, 'Bumper recess %s' % ('A' if side < 0 else 'B'))
    if side < 0:
        l, r = '(bump_z0 - bump_rec_clr) - ctrl_off', '(bump_z1 + bump_rec_clr) - ctrl_off'
    else:
        l, r = 'ctrl_off - (bump_z1 + bump_rec_clr)', 'ctrl_off - (bump_z0 - bump_rec_clr)'
    rrect(sk, des, l, r, Y('-(bump_hw + bump_rec_clr)'), Y('bump_hw + bump_rec_clr'), '1 mm')
    return sk


CELL_XS = ('-1.5 * cell_pitch', '-0.5 * cell_pitch', '0.5 * cell_pitch', '1.5 * cell_pitch')


def _cell_circles(sk, des, dia):
    for cx in CELL_XS:
        _circle(sk, des, cx, 'cell_y', dia)


def build_insert(root, des, name='Insert', belly='pocket_belly'):
    occ = new_component(root, name)
    c = occ.component
    sk = xy_sketch(c, 'Insert plan')
    rrect(sk, des, '-ins_hx', 'ins_hx', '-ins_hy', 'ins_hy', 'ins_r')
    body = ext(c, outer_profile(sk), '0 mm', 'ins_top_z', FE.NewBodyFeatureOperation, 'Insert block').bodies.item(0)
    body.name = name
    for side in (-1, 1):
        ps = _pocket_sketch(c, des, side, belly)
        ext(c, all_profiles(ps), 'floor_z', 'ins_top_z', FE.CutFeatureOperation, 'Pocket %s' % ('A' if side < 0 else 'B'), body)
        bs = _bump_sketch(c, des, side)
        ext(c, all_profiles(bs), 'floor_z', '-(bump_rec_d)', FE.CutFeatureOperation, 'Bumper recess %s' % ('A' if side < 0 else 'B'), body)
    # wrist-strap slots: one per end, outside each pocket's belly, open to the body end wall, down to the pocket floor
    ss = xy_sketch(c, 'Strap slots')
    rrect(ss, des, '-(ins_hx + 1 mm)', '-(%s + strap_rib)' % belly, 'strap_y0', 'strap_y0 + strap_slot_len')
    rrect(ss, des, '%s + strap_rib' % belly, 'ins_hx + 1 mm', 'strap_y0', 'strap_y0 + strap_slot_len')
    ext(c, all_profiles(ss), 'floor_z', 'ins_top_z', FE.CutFeatureOperation, 'Strap slots', body)
    if VARIANT == 'std':   # four spare 14500 cells, upright, across the front
        cs = xy_sketch(c, 'Cell bores')
        _cell_circles(cs, des, 'cell_bore_d')
        ext(c, all_profiles(cs), 'ins_top_z', '-(cell_len - cell_proud)', FE.CutFeatureOperation, 'Cell bores', body)
    zt = ev_mm(des, 'ins_top_z')
    io_x, io_y = ev_mm(des, 'ins_hx'), ev_mm(des, 'ins_hy')
    mouth = edges_where(body, lambda e: abs(_ez(e)[0] - zt) < 0.01 and abs(_ez(e)[1] - zt) < 0.01 and
                        e.boundingBox.maxPoint.x * 10 < io_x - 0.1 and e.boundingBox.minPoint.x * 10 > -io_x + 0.1 and
                        e.boundingBox.maxPoint.y * 10 < io_y - 0.1 and e.boundingBox.minPoint.y * 10 > -io_y + 0.1)
    chamfer(c, mouth, 'pocket_mouth_ch', 'Pocket mouth chamfer')
    return occ


def build_cell_refs(root, des):
    """Cells_Ref: the four spare cells in their bores (reference, for checks and pictures)."""
    occ = new_component(root, 'Cells_Ref')
    c = occ.component
    sk = xy_sketch(c, 'Cells')
    _cell_circles(sk, des, 'cell_d')
    f = ext(c, all_profiles(sk), 'ins_top_z + cell_proud - cell_len', 'cell_len', FE.NewBodyFeatureOperation, 'Cells')
    for i in range(f.bodies.count):
        f.bodies.item(i).name = 'Cell%d' % (i + 1)
    des.activateRootComponent()
    return occ


# ---------------------------------------------------------------- lid
def build_lid(root, des):
    occ = new_component(root, 'Lid')
    c = occ.component
    sk = xy_sketch(c, 'Lid plan')
    rrect(sk, des, '-out_hx', 'out_hx', '-out_hy', 'out_hy', 'body_r')
    body = ext(c, outer_profile(sk), 'rim_z', 'lid_top_z - rim_z', FE.NewBodyFeatureOperation, 'Lid block').bodies.item(0)
    body.name = 'Lid'
    chamfer(c, horizontal_edges_at(body, ev_mm(des, 'lid_top_z')), 'dome_ch', 'Dome chamfer')
    fillet(c, horizontal_edges_at(body, ev_mm(des, 'lid_top_z - dome_ch')), 'dome_r', 'Dome rounding')
    # cavity as a tool body with chamfered top edges, cut from the lid
    sk2 = xy_sketch(c, 'Lid cavity')
    rrect(sk2, des, '-(lip_hx + lip_clr)', 'lip_hx + lip_clr', '-(lip_hy + lip_clr)', 'lip_hy + lip_clr', 'lid_r_in')
    tool = ext(c, outer_profile(sk2), 'rim_z', 'lid_in_z - rim_z', FE.NewBodyFeatureOperation, 'Lid cavity tool').bodies.item(0)
    chamfer(c, horizontal_edges_at(tool, ev_mm(des, 'lid_in_z')), 'dome_in_ch', 'Lid cavity chamfer')
    col = adsk.core.ObjectCollection.create(); col.add(tool)
    ci = c.features.combineFeatures.createInput(body, col)
    ci.operation = FE.CutFeatureOperation
    f = c.features.combineFeatures.add(ci); f.name = 'Lid cavity'
    chamfer(c, _outer_loop_edges(body, ev_mm(des, 'rim_z'), des), 'body_base_ch', 'Lid skirt chamfer')
    return occ


def _outer_loop_edges(body, z_mm, des):
    """Edges of the outer plan loop at height z_mm (the loop farthest from the centre)."""
    best = None
    for f in body.faces:
        if not f.geometry.objectType.endswith('Plane') or abs(f.pointOnFace.z * 10 - z_mm) > 0.01:
            continue
        for lp in f.loops:
            if lp.isOuter:
                bb = lp.boundingBox
                size = bb.maxPoint.x - bb.minPoint.x
                if best is None or size > best[0]:
                    best = (size, lp)
    col = adsk.core.ObjectCollection.create()
    for e in best[1].edges: col.add(e)
    return col


# ---------------------------------------------------------------- checks
def occ_named(root, name):
    for o in root.occurrences:
        if o.component.name == name:
            return o
    raise RuntimeError('no occurrence ' + name)


def ref_bodies(root, variant='std'):
    out = []
    for n in ('ControllerA_Ref', 'ControllerB_Ref'):
        for b in occ_named(root, n).bRepBodies:
            if variant == 'std' and 'Pouch' in b.name: continue
            if variant == 'pouch' and b.name in ('BottomShell', 'Trigger', 'TriggerPost'): continue
            out.append(b)
    return out


def interference(des, bodies_a, bodies_b):
    """Pairs (a, b, volume mm^3) whose solids overlap."""
    hits = []
    for a in bodies_a:
        for b in bodies_b:
            col = adsk.core.ObjectCollection.create(); col.add(a); col.add(b)
            ii = des.createInterferenceInput(col)
            res = des.analyzeInterference(ii)
            for r in res:
                hits.append((a.name, b.name, round(r.interferenceBody.volume * 1000, 3)))
    return hits


# ---------------------------------------------------------------- magnets
PARAMS_3 = [
    ('mag_d', '6 mm', 'Closure magnet diameter (N52 discs, two pairs: 6 x 3 std, about 16.6 N at 0.6 mm; 6 x 2 pouch, about 11.8 N)'),
    ('mag_t', {'std': '3 mm', 'pouch': '2 mm'}, 'Closure magnet thickness'),
    ('mag_clr', '0.15 mm', 'Magnet pocket clearance per side (glue the magnets in)'),
    ('mag_depth_extra', '0.2 mm', 'Magnet pocket extra depth beyond the magnet thickness'),
    ('mag_dx', {'std': 'cell_pitch', 'pouch': '4.5 mm'}, 'Magnet centres at X = +/- mag_dx (std: in the gaps between cells 1-2 and 3-4; pouch: both in the centre boss)'),
    ('mag_boss_hx', {'std': 'mag_d / 2 + mag_clr + 2.35 mm', 'pouch': '9 mm'}, 'Magnet boss half-length (X): std, one boss per magnet between the cells; pouch, one centre boss that stays 1.8 mm clear of the stick-ring channel'),
    ('mag_boss_y1', {'std': 'in_hy - mag_d - 2 * mag_clr - 2.6 mm', 'pouch': 'knob_hw + fit_clr + 1 mm + ins_clr'}, 'Magnet boss inner face |Y| (std: 1.3 mm of boss round the magnet; pouch: a 1 mm insert web beside the knob channel)'),
    ('mag_y', '-(in_hy + mag_boss_y1) / 2', 'Magnet centre Y (front side)'),
    ('mag_gap', '0.2 mm', 'Gap between the lid boss and the body boss when closed (the skirt seats on the rim)'),
    # hinge
    ('hinge_od', '6 mm', 'Hinge knuckle outer diameter'),
    ('hinge_pin_d', '2 mm', 'Hinge pin: 2 mm steel rod (stainless or piano wire), cut to hinge_len'),
    ('hinge_press_d', 'hinge_pin_d', 'Pin hole in the body knuckles: snug on the rod (FDM holes print slightly undersize; ream with a hinge_pin_d drill if too tight)'),
    ('hinge_hole_d', 'hinge_pin_d + 0.3 mm', 'Pin hole in the lid knuckles: free running on the rod'),
    ('hinge_len', '60 mm', 'Hinge overall length (X), centred'),
    ('hinge_gap', '0.4 mm', 'Gap between knuckles (X)'),
    ('hinge_wall_clr', '0.4 mm', 'Knuckle clearance from the back wall faces'),
    ('hinge_ay', 'out_hy + hinge_od / 2 + hinge_wall_clr', 'Hinge axis Y'),
    ('hinge_az', 'rim_z + hinge_od / 2', 'Hinge axis Z (lid knuckles sit on the lid print bed)'),
    ('lip_back_cut', '6 mm', 'The end-wall lips stop this far short of the back inner wall (the opening lid skirt sweeps there)'),
    ('lid_open_deg', '105 deg', 'Lid opening angle where it lands on the body knuckles (lid stop)', 'deg'),
    ('stop_h', '(hinge_od / 2 + hinge_wall_clr + hinge_od / 2 * cos(lid_open_deg)) / sin(lid_open_deg)', 'Height above the hinge axis of the body knuckles\' squared outer-top corner, where the open lid lands'),
    ('hinge_seg', '(hinge_len - 4 * hinge_gap) / 5', 'Knuckle length (5 knuckles: body 1, 3, 5; lid 2, 4)'),
]


def boss_spans(clr=None):
    """(left, right) X expressions of each magnet boss, grown by clr: std has one boss per magnet (between the
    cells), pouch one centre boss holding both magnets."""
    hx = 'mag_boss_hx' if clr is None else '(mag_boss_hx + %s)' % clr
    if VARIANT == 'std':
        return [('-(mag_dx + %s)' % hx, '-(mag_dx - %s)' % hx), ('mag_dx - %s' % hx, 'mag_dx + %s' % hx)]
    return [('-%s' % hx, hx)]


def build_magnets(root, des):
    """Two disc magnets each side, meeting at the rim plane. The body boss (inside the front wall) stops mag_gap
    below the rim; the lid boss reaches down into the insert notch above it, so its magnet face is the lid's
    print-bed plane and the lid skirt still seats on the rim."""
    body_occ = occ_named(root, 'Body'); body_occ.activate()
    c = body_occ.component; body = c.bRepBodies.item(0)
    sk = xy_sketch(c, 'Magnet boss')
    for l, r in boss_spans():
        rrect(sk, des, l, r, '-(in_hy + 0.5 mm)', '-mag_boss_y1')
    ext(c, all_profiles(sk), '0 mm', 'rim_z - mag_gap', FE.JoinFeatureOperation, 'Magnet boss', body)
    skm = xy_sketch(c, 'Magnet pockets body')
    _mag_circles(skm, des)
    ext(c, all_profiles(skm), 'rim_z - mag_gap', '-(mag_t + mag_depth_extra)', FE.CutFeatureOperation, 'Magnet pockets', body)
    o = occ_named(root, 'Insert'); o.activate(); ci = o.component; ib = ci.bRepBodies.item(0)
    skn = xy_sketch(ci, 'Magnet boss notch')
    for l, r in boss_spans('ins_clr'):
        rrect(skn, des, l, r, '-(ins_hy + 1 mm)', '-(mag_boss_y1 - ins_clr)')
    ext(ci, all_profiles(skn), '0 mm', 'ins_top_z', FE.CutFeatureOperation, 'Magnet boss notch', ib)
    lo = occ_named(root, 'Lid'); lo.activate(); cl = lo.component; lb = cl.bRepBodies.item(0)
    # upper part (first, so the lower part joins onto it): from just above the lip up into the ceiling, tied into the
    # skirt wall and following the cavity chamfer at 45 deg, so nothing overhangs whichever way up the lid prints
    yw = YZ(cl, des, 'Magnet boss lid web')
    yw.poly([('-mag_boss_y1', 'ins_top_z'),
             ('-(lip_hy + lip_clr + 0.5 mm)', 'ins_top_z'),
             ('-(lip_hy + lip_clr + 0.5 mm)', 'lid_in_z - dome_in_ch - 0.5 mm'),
             ('-(lip_hy + lip_clr) + dome_in_ch', 'lid_in_z + 0.5 mm'),
             ('-mag_boss_y1', 'lid_in_z + 0.5 mm')])
    for k, (l, r) in enumerate(boss_spans()):
        yw.extrude_x(outer_profile(yw.sk), l, '2 * mag_boss_hx', FE.JoinFeatureOperation, 'Magnet boss lid web %d' % (k + 1), lb)
    # lower part (overlaps the web by 0.4 mm): inside the notch, clear of the front lip
    skl = xy_sketch(cl, 'Magnet boss lid')
    for l, r in boss_spans():
        rrect(skl, des, l, r, '-(in_hy - ins_clr)', '-mag_boss_y1')
    lower = ext(cl, all_profiles(skl), 'rim_z', 'ins_top_z + 0.4 mm - rim_z', FE.JoinFeatureOperation, 'Magnet boss lid', lb)
    skl2 = xy_sketch(cl, 'Magnet pockets lid')
    _mag_circles(skl2, des)
    ext(cl, all_profiles(skl2), 'rim_z', 'mag_t + mag_depth_extra', FE.CutFeatureOperation, 'Magnet pockets lid', lb)
    # lead-in on the boss's front bottom edge (it swings in on an arc)
    zr = ev_mm(des, 'rim_z'); yf = -ev_mm(des, 'in_hy - ins_clr')
    e = edges_where(lb, lambda e: abs(_ez(e)[0] - zr) < 0.01 and abs(_ez(e)[1] - zr) < 0.01 and
                    abs(e.boundingBox.minPoint.y * 10 - yf) < 0.01 and abs(e.boundingBox.maxPoint.y * 10 - yf) < 0.01)
    chamfer(cl, e, '1 mm', 'Magnet boss lid lead-in')
    des.activateRootComponent()


def _try_dim(make, expr):
    """Add a driving dimension; skip it when an inferred constraint already fixes that coordinate."""
    try:
        d = make()
    except RuntimeError as e:
        if 'OVER_CONSTRAINTS' in str(e):
            return None
        raise
    d.parameter.expression = expr
    return d


def _mag_circles(sk, des):
    for sx in ('-mag_dx', 'mag_dx'):
        _circle(sk, des, sx, 'mag_y', 'mag_d + 2 * mag_clr')


def _circle(sk, des, cx, cy, dia):
    vx, vy = ev_cm(des, cx), ev_cm(des, cy)
    c = sk.sketchCurves.sketchCircles.addByCenterRadius(P3(vx, vy, 0), ev_cm(des, dia) / 2)
    dm = sk.sketchDimensions; o = sk.originPoint
    H = adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation
    V = adsk.fusion.DimensionOrientations.VerticalDimensionOrientation
    _try_dim(lambda: dm.addDistanceDimension(o, c.centerSketchPoint, H, P3(vx / 2, vy - 0.5, 0)), '(%s)' % cx if vx > 0 else '-(%s)' % cx)
    _try_dim(lambda: dm.addDistanceDimension(o, c.centerSketchPoint, V, P3(vx + 0.5, vy / 2, 0)), '(%s)' % cy if vy > 0 else '-(%s)' % cy)
    d = dm.addDiameterDimension(c, P3(vx + 0.4, vy + 0.4, 0)); d.parameter.expression = dia
    return c


# ---------------------------------------------------------------- hinge
class YZ:
    """Draw on a YZ sketch in model (Y, Z) coordinates with expression-driven dimensions."""
    def __init__(self, comp, des, name):
        self.c, self.des = comp, des
        self.sk = comp.sketches.add(comp.yZConstructionPlane); self.sk.name = name
        n = self.sk.xDirection.crossProduct(self.sk.yDirection)
        self.nx = 1 if n.x > 0 else -1   # sketch normal along +X or -X

    def pt(self, Y, Z):
        p = self.sk.modelToSketchSpace(P3(0, ev_cm(self.des, Y), ev_cm(self.des, Z)))
        return P3(p.x, p.y, 0)

    def dim(self, sp, Y, Z):
        """Fix sketch point sp at model (Y, Z) expressions (absolute-value dims with signed expressions)."""
        sk = self.sk; dm = sk.sketchDimensions; o = sk.originPoint
        g = sp.geometry
        H = adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation
        V = adsk.fusion.DimensionOrientations.VerticalDimensionOrientation
        # which model coordinate is sketch x?
        mx = self.sk.xDirection
        ex_x, ex_y = (Y, Z) if abs(mx.y) > 0.5 else (Z, Y)
        vx, vy = ev_cm(self.des, ex_x), ev_cm(self.des, ex_y)
        if abs(g.x) > 1e-6:
            _try_dim(lambda: dm.addDistanceDimension(o, sp, H, P3(g.x / 2, g.y + 0.3, 0)), '(%s)' % ex_x if vx > 0 else '-(%s)' % ex_x)
        if abs(g.y) > 1e-6:
            _try_dim(lambda: dm.addDistanceDimension(o, sp, V, P3(g.x + 0.3, g.y / 2, 0)), '(%s)' % ex_y if vy > 0 else '-(%s)' % ex_y)

    def poly(self, pts):
        """Closed polyline through model (Y, Z) expression points, every vertex dimensioned."""
        L = self.sk.sketchCurves.sketchLines
        P = [self.pt(Y, Z) for (Y, Z) in pts]
        lines = [L.addByTwoPoints(P[0], P[1])]
        for k in range(2, len(P)):
            lines.append(L.addByTwoPoints(lines[-1].endSketchPoint, P[k]))
        lines.append(L.addByTwoPoints(lines[-1].endSketchPoint, lines[0].startSketchPoint))
        for k, (Y, Z) in enumerate(pts):
            self.dim(lines[k].startSketchPoint, Y, Z)
        return lines

    def circle(self, Y, Z, dia):
        c = self.sk.sketchCurves.sketchCircles.addByCenterRadius(self.pt(Y, Z), ev_cm(self.des, dia) / 2)
        self.dim(c.centerSketchPoint, Y, Z)
        g = c.centerSketchPoint.geometry
        d = self.sk.sketchDimensions.addDiameterDimension(c, P3(g.x + 0.4, g.y + 0.4, 0)); d.parameter.expression = dia
        return c

    def extrude_x(self, profs, x0, length, op, name, target=None):
        """Extrude from model X = x0 by length (+X)."""
        s = '' if self.nx > 0 else '-'
        return ext(self.c, profs, '%s(%s)' % (s, x0), '%s(%s)' % (s, length), op, name, target)


def _seg_x0(k):
    return '-hinge_len / 2 + %d * (hinge_seg + hinge_gap)' % k


def build_hinge(root, des):
    # body knuckles 0, 2, 4: round inner top, squared outer-top corner (the open lid's back wall lands on it at
    # lid_open_deg), square block below the axis with a 45 deg underside into the back wall
    bo = occ_named(root, 'Body'); bo.activate(); c = bo.component; body = c.bRepBodies.item(0)
    yz = YZ(c, des, 'Hinge body knuckle')
    yz.circle('hinge_ay', 'hinge_az', 'hinge_od')
    yz.poly([('out_hy - 0.5 mm', 'rim_z - (hinge_ay + hinge_od / 2 - out_hy + 0.5 mm)'),
             ('out_hy - 0.5 mm', 'rim_z'),
             ('out_hy + hinge_wall_clr', 'rim_z'),
             ('out_hy + hinge_wall_clr', 'hinge_az'),
             ('hinge_ay', 'hinge_az'),
             ('hinge_ay', 'hinge_az + stop_h'),            # squared outer-top corner: the lid stop
             ('hinge_ay + hinge_od / 2', 'hinge_az + stop_h'),
             ('hinge_ay + hinge_od / 2', 'rim_z')])
    for k in (0, 2, 4):
        yz.extrude_x(all_profiles(yz.sk), _seg_x0(k), 'hinge_seg', FE.JoinFeatureOperation, 'Body knuckle %d' % (k + 1), body)
    # lid knuckles 1, 3: round, tangent to the rim plane
    lo = occ_named(root, 'Lid'); lo.activate(); cl = lo.component; lid = cl.bRepBodies.item(0)
    yl = YZ(cl, des, 'Hinge lid knuckle')
    yl.circle('hinge_ay', 'hinge_az', 'hinge_od')
    # web back to the wall, plus a 45 deg gusset over the outer top quarter of the knuckle: that quarter is the
    # underside when the lid prints top-down
    # (the gusset runs on at 45 deg until it meets the back wall, so it has no flat ledge either)
    yl.poly([('out_hy - 0.5 mm', 'rim_z'), ('hinge_ay', 'rim_z'),
             ('hinge_ay + hinge_od / 2 * sqrt(0.5)', 'hinge_az + hinge_od / 2 * sqrt(0.5)'),
             ('out_hy', 'hinge_az + hinge_od * sqrt(0.5) + hinge_ay - out_hy'),
             ('out_hy - 0.5 mm', 'hinge_az + hinge_od * sqrt(0.5) + hinge_ay - out_hy')])
    for k in (1, 3):
        yl.extrude_x(all_profiles(yl.sk), _seg_x0(k), 'hinge_seg', FE.JoinFeatureOperation, 'Lid knuckle %d' % (k + 1), lid)
    # pin hole through all knuckles
    # pin: snug in the body knuckles (holds the rod), free in the lid knuckles (the lid turns on it)
    for comp_, b_, nm, d in ((c, body, 'Body', 'hinge_press_d'), (cl, lid, 'Lid', 'hinge_hole_d')):
        h = YZ(comp_, des, 'Hinge pin hole %s' % nm.lower())
        h.circle('hinge_ay', 'hinge_az', d)
        prof = min(h.sk.profiles, key=lambda p: p.areaProperties().area)
        h.extrude_x(prof, '-hinge_len / 2 - 1 mm', 'hinge_len + 2 mm', FE.CutFeatureOperation, 'Hinge pin hole', b_)
    # no lip along the back: the lid skirt's inner edge would sweep through it while opening
    bo.activate()
    sk = xy_sketch(c, 'Back lip removal')
    rrect(sk, des, '-(out_hx + 1 mm)', 'out_hx + 1 mm', 'in_hy - lip_back_cut', 'out_hy - 0.3 mm')
    ext(c, outer_profile(sk), 'rim_z', 'lip_h + 1 mm', FE.CutFeatureOperation, 'Back lip removal', body)
    des.activateRootComponent()


# ---------------------------------------------------------------- full rebuild (run each step as its own script call)
STEPS = ['import', 'place', 'body_insert', 'lid', 'magnets', 'hinge',
         'body_front', 'body_sides', 'body_pockets', 'lid_front', 'lid_sides', 'lid_pockets', 'lid_insert']
# The R2-D2 panels and colour inlays. Leaving them out gives the blank case: plain single-colour Body and Lid
# for people who want to add their own design. Insert and LidInsert are the same in both.
PANEL_STEPS = ['body_front', 'body_sides', 'body_pockets', 'lid_front', 'lid_sides', 'lid_pockets']
BLANK_STEPS = [s for s in STEPS if s not in PANEL_STEPS]


def strip_panels(des):
    """Turn a decorated master into the blank case: delete every timeline item from the first panel plane
    ('Face Body front ...') on, and rebuild LidInsert if it came after the panels (in the masters it comes before).
    Finish with build_hinge_joint and apply_colours(des, blank=True) in their own call: the hinge joint and rigid group follow the panels, so they go too.
    Don't save the master afterwards: export the blank with export_f3d, or save it as a new document."""
    tl = des.timeline
    first = None
    for i in range(tl.count):
        it = tl.item(i)
        if not it.isGroup and it.name.startswith('Face Body front'):
            first = i
            break
    if first is None:
        raise RuntimeError('no panel features found: already blank?')
    tl.item(first).rollTo(True)
    tl.deleteAllAfterMarker()
    tl.moveToEnd()
    if not any(o.component.name == 'LidInsert' for o in des.rootComponent.occurrences):
        build_step(des, 'lid_insert')


def build_step(des, step, variant=None):
    """Run one build step. Give the variant on 'import' (it is stored in the document); later steps read it back."""
    root = des.rootComponent
    v = variant or variant_of(des)
    if v is None:
        raise RuntimeError('no variant: pass variant=std or pouch to the import step')
    if variant and variant_of(des) not in (None, variant) and step != 'import':
        raise RuntimeError('this document is the %s variant' % variant_of(des))
    set_variant(v)
    if step == 'import':
        des.designIntent = adsk.fusion.DesignIntentTypes.HybridDesignIntentType
        ensure_params(des); ensure_params(des, PARAMS_2); ensure_params(des, PARAMS_3); ensure_params(des, PARAMS_4)
        ensure_params(des, PARAMS_5)
        tl = des.timeline; tl.moveToBeginning(); tl.deleteAllAfterMarker()
        import_controller_ref(root, des)
    elif step == 'place':
        place_controller_refs(root, des)
    elif step == 'body_insert':
        build_body(root, des); build_insert(root, des)
        if VARIANT == 'std':
            build_cell_refs(root, des)
    elif step == 'lid':
        build_lid(root, des)
    elif step == 'magnets':
        build_magnets(root, des)
    elif step == 'hinge':
        build_hinge(root, des)
    elif step in ('body_front', 'lid_front'):
        ensure_params(des, PARAMS_4)
        build_panels(root, des, 'Body' if step.startswith('body') else 'Lid', ['front'])
    elif step in ('body_sides', 'lid_sides'):
        build_panels(root, des, 'Body' if step.startswith('body') else 'Lid', ['back', 'right', 'left', 'top'])
    elif step == 'lid_insert':
        ensure_params(des, PARAMS_5); build_lid_insert(root, des)
    elif step in ('body_pockets', 'lid_pockets'):
        cut_inlay_pockets(root, des, 'Body' if step.startswith('body') else 'Lid')
    des.activateRootComponent()
    tl = des.timeline
    return [tl.item(i).name for i in range(tl.count)
            if not tl.item(i).isGroup and tl.item(i).healthState != adsk.fusion.FeatureHealthStates.HealthyFeatureHealthState]


# ---------------------------------------------------------------- preview colours (filament stand-ins)
COLOURS = {'Case White': (235, 235, 232), 'Dome Grey': (150, 152, 158), 'R2 Blue': (30, 70, 160),
           'PSI Red': (200, 30, 30), 'Insert Dark': (60, 60, 66)}
PART_COLOUR = {'Body': 'Case White', 'Lid': 'Dome Grey', 'Insert': 'Insert Dark', 'LidInsert': 'Insert Dark'}
BLANK_PART_COLOUR = dict(PART_COLOUR, Lid='Case White')   # the blank case is one white shell, lid and body alike


def appearance(des, name):
    a = des.appearances.itemByName(name)
    if a is None:
        lib = adsk.core.Application.get().materialLibraries.itemByName('Fusion Appearance Library')
        a = des.appearances.addByCopy(lib.appearances.itemByName('Plastic - Glossy (White)'), name)
        for p in a.appearanceProperties:
            if p.objectType == adsk.core.ColorProperty.classType() and p.id == 'opaque_albedo':
                p.value = adsk.core.Color.create(*COLOURS[name], 255)
    return a


def apply_colours(des, blank=False):
    for o in des.rootComponent.occurrences:
        n = (BLANK_PART_COLOUR if blank else PART_COLOUR).get(o.component.name)
        if n:
            o.appearance = appearance(des, n)


# ---------------------------------------------------------------- R2-D2 colour inlays
# Colour panels become separate inlay bodies, one per filament colour, sitting flush in pockets inlay_d deep;
# 'Recess' panels are single-colour insets panel_d deep. Export the part and its inlay bodies together (same coordinates) for multi-material printing.
# Panel layouts are decorative, so they are tables of face-local mm values here rather than user parameters.
# Face-local coordinates: u runs left to right as seen from outside the face, v is up (Z), except the lid top,
# where u = X and v = Y (looking down, front at the bottom). Every panel stays inside the face's flat zone.
PARAMS_4 = [
    ('inlay_d', '1 mm', 'Colour inlay depth (pocket and inlay body); at least 2 lines / 4 layers so the colour covers'),
    ('panel_d', '0.8 mm', 'Depth of the single-colour recessed panels (every panel that is not a colour inlay)'),
]

FACES = {
    # name: (base plane, offset expression, axis index of the offset, outward normal, u/v -> model)
    'front': ('xz', '-out_hy', 1, (0, -1, 0), lambda u, v, d: (u, -d['out_hy'], v)),
    'back': ('xz', 'out_hy', 1, (0, 1, 0), lambda u, v, d: (-u, d['out_hy'], v)),
    'right': ('yz', 'out_hx', 0, (1, 0, 0), lambda u, v, d: (d['out_hx'], u, v)),
    'left': ('yz', '-out_hx', 0, (-1, 0, 0), lambda u, v, d: (-d['out_hx'], -u, v)),
    'top': ('xy', 'lid_top_z', 2, (0, 0, 1), lambda u, v, d: (u, v, d['lid_top_z'])),
}


def _rect(u0, u1, v0, v1, r=None):
    return ('rect', u0, u1, v0, v1, r)


def _circ(u, v, d):
    return ('circle', u, v, d)


def _ring(u, v, od, idia):
    return ('ring', u, v, od, idia)


def _holed_rect(u0, u1, v0, v1, r, holes):
    return ('holed', u0, u1, v0, v1, r, holes)


def _bars(u0, v0, h, n, w, pitch, r=0.4):
    """n vertical bars w wide and h tall, starting at u0 (vent slats)."""
    return [_rect(u0 + k * pitch, u0 + k * pitch + w, v0, v0 + h, r) for k in range(n)]


def _even_bars(u0, u1, v0, h, n, w):
    """n vertical bars w wide spread evenly across u0..u1 (equal gaps between them and at both ends)."""
    gap = (u1 - u0 - n * w) / (n + 1)
    return _bars(u0 + gap, v0, h, n, w, w + gap)


def _octagon(u, v, af):
    """Regular octagon, af across the flats, flats horizontal and vertical."""
    R = af / 2 / math.cos(math.pi / 8)
    return [(u + R * math.cos(math.radians(22.5 + 45 * k)), v + R * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]


def _polyring(outer, inner):
    """Outline outer with the outline inner left out (a frame)."""
    return ('polyring', outer, inner)


def _poly(pts):
    """Closed outline through face-local (u, v) points (decorative, undimensioned like the wedges)."""
    return ('poly', pts)


def _wedges(u, v, r_in, r_out, n, gap, start_deg=90):
    return ('wedges', u, v, r_in, r_out, n, gap, start_deg)


# Utility arm outline, centred on u = 0 and its centreline v = 0 (drawn by hand in Fusion 12/2 to match the real
# arms): a tapered shoulder, a thin neck, a long block that tapers back down, and a thin tip. Both arms use it;
# the lower one is mirrored left to right.
UTILITY_ARM = [(-21, -0.95), (-11.53, -1.95), (-7, -0.95), (-2.62, -0.95), (-2.62, -1.95), (13.38, -1.95),
               (17.5, -0.95), (21, -0.95), (21, 0.95), (17.5, 0.95), (13.38, 1.95), (-2.62, 1.95), (-2.62, 0.95),
               (-7, 0.95), (-11.53, 1.95), (-21, 0.95)]


def _utility_arm(v, mirror):
    """The utility arm at centreline height v; mirror = -1 flips it left to right."""
    return _poly([(mirror * u, v + dv) for (u, dv) in UTILITY_ARM])


# (part, face, colour) -> shapes
def _slats(u0, u1, v0, n, h, pitch, r=0.4):
    """n horizontal recessed bars (vent slats / slots)."""
    return [_rect(u0, u1, v0 + k * pitch, v0 + k * pitch + h, r) for k in range(n)]


def _frame(u0, u1, v0, v1, w, r):
    """Panel line: a rectangular outline w wide."""
    return _holed_rect(u0, u1, v0, v1, r, [('rect', u0 + w, u1 - w, v0 + w, v1 - w, max(0.3, r - w))])


# (part, face, colour) -> shapes. Colour 'Recess' = single-colour inset panel. Matched to the R2-D2 front
# (reference photos, 11/29; left half and bottom row rearranged 12/2 from more photos): body panels are white
# insets except the blue Large Data Port, utility arms, coin slots and centre vent frame, and the bottom row
# (left to right: vents, coin returns, power coupling, three white panels, octagon port) in grey and blue;
# the dome is grey with a blue base band and blue panel row.
R2_LAYOUT = {
    ('Body', 'front', 'R2 Blue'): [
        _rect(-21, 21, 60, 64.5, 1.5),                                     # large data port, as wide as the arms
        _utility_arm(53.75, 1),                                            # upper utility arm
        _utility_arm(46.75, -1),                                           # lower utility arm: the same arm, mirrored
    ] + _slats(-30, -23, 18, 6, 1.4, 2.6, 0.6) + [                         # coin slots, beside the big left panel
        _holed_rect(-8, 8, 17, 42, 2, [('rect', -5.5, 5.5, 31, 39.5, 1.5), ('rect', -5.5, 5.5, 19.5, 28, 1.5)]),  # centre vent frame
    ] + _even_bars(-45.5, -34.5, 5, 8, 5, 1.2) + [                         # bottom row: vent slats, evenly spaced in the grey vent frame's window
        _holed_rect(-8, 8, 3, 15, 1.5, [(0, 9, 10)]), _circ(0, 9, 3.5),    # power coupling frame (centred under the vents, same width) and hub
        _polyring(_octagon(41, 9, 12), _octagon(41, 9, 8.4)),              # octagon port frame
    ],
    ('Body', 'front', 'Dome Grey'): [                                      # bottom row, grey parts
        _frame(-47, -33, 3, 15, 1.5, 1),                                   # vent frame
        _holed_rect(-28, -12, 3, 15, 1.5, [('rect', -25.5, -21, 5.5, 12.5, 0.8)]),   # coin returns: one door, at the left
        _ring(0, 9, 10, 3.5),                                              # power coupling dial
        _poly(_octagon(41, 9, 8.4)),                                       # octagon port centre
    ],
    ('Body', 'front', 'Recess'): _slats(-4.5, 4.5, 32, 3, 1.2, 2.2) + _slats(-4.5, 4.5, 20.5, 3, 1.2, 2.2) + [  # vent slats
        _frame(-47, -33, 17, 60, 1, 1.5),                                  # big left panel (mirrors the far right one)
        _frame(-19.5, -11.5, 17, 33, 1, 1),                                # narrow panel between the coin slots and the vents
        _frame(-29.5, -11.5, 34.5, 43.5, 1, 1.5),                          # charge bay door, above the coin slots and narrow panel
        _frame(11, 30, 17, 43, 1, 1.5),                                    # right panel
        _frame(33, 47, 17, 60, 1, 1.5),                                    # far right panel
    ] + [_frame(u, u + 6, 3, 15, 1, 1) for u in (11, 18.5, 26)],          # bottom row: three white panels
    ('Body', 'back', 'Recess'): [
        _holed_rect(-44, -4, 8, 54, 4, [('rect', -41, -7, 11, 51, 2)]),    # rear door frames
        _holed_rect(4, 44, 8, 54, 4, [('rect', 7, 41, 11, 51, 2)]),
    ] + [_rect(a, b, v, v + 3, 1) for (a, b) in ((-36, -12), (12, 36)) for v in (20, 28, 36)],   # rear vents
    ('Body', 'right', 'Recess'): [_ring(0.01, 38, 27, 20), _circ(0.01, 38, 9), _rect(-6, 6, 6, 18, 1.5)],   # shoulder hub
    ('Body', 'left', 'Recess'): [_ring(0.01, 38, 27, 20), _circ(0.01, 38, 9), _rect(-6, 6, 6, 18, 1.5)],
    ('Lid', 'front', 'R2 Blue'): [
        _rect(-46, -39, 73.5, 88, 1), _rect(-36, -29, 73.5, 88, 1),        # dome panels
        _holed_rect(-26, -15, 73.5, 88, 1, [('rect', -24, -17, 81.5, 86.5, 0.8), ('rect', -24, -17, 75, 80, 0.8)]),  # logic frame
        _rect(-12, -5, 73.5, 88, 1),
        _holed_rect(-2, 12, 75, 87, 1.5, [(5, 81, 7)]),                    # PSI panel
        _rect(26, 33, 73.5, 88, 1), _rect(36, 46, 73.5, 88, 1),
    ],
    ('Lid', 'front', 'PSI Red'): [_circ(5, 81, 7)],                        # front PSI
    ('Lid', 'front', 'Recess'): [_ring(19, 81, 8, 5)],                     # holoprojector
    ('Lid', 'back', 'R2 Blue'): [_rect(c - 4.5, c + 4.5, 79, 89, 1) for c in (-40, -24, -8, 8, 24, 40)],   # above the knuckle gussets
    ('Lid', 'right', 'R2 Blue'): [_rect(-12, -3, 73.5, 88, 1), _rect(3, 12, 73.5, 88, 1)],
    ('Lid', 'left', 'R2 Blue'): [_rect(-12, -3, 73.5, 88, 1), _rect(3, 12, 73.5, 88, 1)],
    ('Lid', 'top', 'R2 Blue'): [_wedges(0.01, 0.01, 5, 12, 6, 1.5)],       # pie panels, centred on the dome top
}


def r2_layout(des):
    """R2_LAYOUT sized to this variant: the dome base bands run to 11.4 mm (front) / 11 mm (ends) short of the
    corners, the wider v2 dome gets one more panel at each end, and the deeper std ends get two more
    dome panels."""
    hx, hy = ev_mm(des, 'out_hx'), ev_mm(des, 'out_hy')
    lay = {k: list(v) for k, v in R2_LAYOUT.items()}
    lay[('Lid', 'front', 'R2 Blue')].append(_rect(-(hx - 11.4), hx - 11.4, 69.2, 71.2, 0.5))
    for side in ('right', 'left'):
        lay[('Lid', side, 'R2 Blue')].append(_rect(-(hy - 11), hy - 11, 69.2, 71.2, 0.5))
        if hy > 30:
            lay[('Lid', side, 'R2 Blue')] += [_rect(-21, -15, 73.5, 88, 1), _rect(15, 21, 73.5, 88, 1)]
    if hx > 66:
        lay[('Lid', 'front', 'R2 Blue')] += [_rect(-56, -49, 73.5, 88, 1), _rect(49, 56, 73.5, 88, 1)]
    return lay


class Face:
    """A sketch on one outside face of a part, drawn in face-local (u, v) mm."""
    def __init__(self, comp, des, face, name):
        base, off, axis, outward, to_model = FACES[face]
        self.c, self.des, self.outward = comp, des, outward
        self.d = {k: ev_mm(des, k) for k in ('out_hx', 'out_hy', 'lid_top_z')}
        self.to_model = to_model
        bp = {'xz': comp.xZConstructionPlane, 'yz': comp.yZConstructionPlane, 'xy': comp.xYConstructionPlane}[base]
        want = ev_cm(des, off)
        plane = None
        for expr in (off, '-(%s)' % off):
            pi = comp.constructionPlanes.createInput()
            pi.setByOffset(bp, VI(expr))
            plane = comp.constructionPlanes.add(pi)
            o = plane.geometry.origin
            if abs([o.x, o.y, o.z][axis] - want) < 1e-6:
                break
            plane.deleteMe(); plane = None
        plane.name = 'Face %s' % name
        self.plane = plane
        self.sk = comp.sketches.add(plane); self.sk.name = 'Panels %s' % name
        n = self.sk.xDirection.crossProduct(self.sk.yDirection)
        self.n_out = 1 if (n.x * outward[0] + n.y * outward[1] + n.z * outward[2]) > 0 else -1
        self.holes = []

    def sp(self, u, v):
        x, y, z = self.to_model(u, v, self.d)
        p = self.sk.modelToSketchSpace(P3(x / 10, y / 10, z / 10))
        return p.x, p.y

    def _mm(self, cm):
        return '%.4f mm' % (cm * 10)

    def rect(self, u0, u1, v0, v1, r=None, hole=False):
        (xa, ya), (xb, yb) = self.sp(u0, v0), self.sp(u1, v1)
        xl, xr, yb_, yt = min(xa, xb), max(xa, xb), min(ya, yb), max(ya, yb)
        rect = rrect(self.sk, self.des, self._mm(xl), self._mm(xr), self._mm(yb_), self._mm(yt), ('%.4f mm' % r) if r else None)
        if hole:
            self.holes.append((xl, xr, yb_, yt))
        return rect

    def circle(self, u, v, dia, hole=False):
        x, y = self.sp(u, v)
        c = _circle(self.sk, self.des, self._mm(x), self._mm(y), '%.4f mm' % dia)
        if hole:
            r = dia / 20.0
            self.holes.append((x - r, x + r, y - r, y + r))
        return c

    def wedges(self, u, v, r_in, r_out, n, gap, start_deg):
        """n annular sectors separated by straight gaps of width gap (drawn from points; decorative)."""
        L = self.sk.sketchCurves.sketchLines; A = self.sk.sketchCurves.sketchArcs
        cx, cy = self.sp(u, v)
        C = P3(cx, cy, 0)
        for k in range(n):
            a_mid = math.radians(start_deg + (k + 0.5) * 360.0 / n)
            half = math.pi / n
            # angular trim so the straight gap edges are parallel, gap/2 off each spoke
            def pt(r, side):
                spoke = a_mid + side * half
                da = math.asin(min(0.99, (gap / 2) / r))
                a = spoke - side * da
                return P3(cx + r * math.cos(a) / 10, cy + r * math.sin(a) / 10, 0)
            pi0, po0, pi1, po1 = pt(r_in, -1), pt(r_out, -1), pt(r_in, 1), pt(r_out, 1)
            ao = A.addByCenterStartEnd(C, po0, po1)
            ai = A.addByCenterStartEnd(C, pi0, pi1)
            L.addByTwoPoints(ai.startSketchPoint, ao.startSketchPoint)
            L.addByTwoPoints(ai.endSketchPoint, ao.endSketchPoint)

    def poly(self, pts, hole=False):
        L = self.sk.sketchCurves.sketchLines
        P = [P3(*self.sp(u, v), 0) for (u, v) in pts]
        if hole:
            self.holes.append((min(p.x for p in P), max(p.x for p in P), min(p.y for p in P), max(p.y for p in P)))
        first = prev = L.addByTwoPoints(P[0], P[1])
        for p in P[2:]:
            prev = L.addByTwoPoints(prev.endSketchPoint, p)
        L.addByTwoPoints(prev.endSketchPoint, first.startSketchPoint)

    def draw(self, shapes):
        for s in shapes:
            k = s[0]
            if k == 'rect':
                self.rect(*s[1:])
            elif k == 'circle':
                self.circle(*s[1:])
            elif k == 'ring':
                _, u, v, od, idia = s
                self.circle(u, v, od); self.circle(u, v, idia, hole=True)
            elif k == 'holed':
                _, u0, u1, v0, v1, r, holes = s
                self.rect(u0, u1, v0, v1, r)
                for h in holes:
                    if h[0] == 'rect':
                        self.rect(*h[1:], hole=True)
                    else:
                        self.circle(*h, hole=True)
            elif k == 'wedges':
                self.wedges(*s[1:])
            elif k == 'poly':
                self.poly(s[1])
            elif k == 'polyring':
                self.poly(s[1]); self.poly(s[2], hole=True)

    def profiles(self):
        """Every closed region except hole regions (a region whose extent is exactly a hole's extent)."""
        col = adsk.core.ObjectCollection.create()
        for p in self.sk.profiles:
            bb = p.boundingBox
            ext_ = (bb.minPoint.x, bb.maxPoint.x, bb.minPoint.y, bb.maxPoint.y)
            if any(all(abs(a - b) < 1e-3 for a, b in zip(ext_, h)) for h in self.holes):
                continue
            col.add(p)
        return col

    def recess(self, body, name):
        """Cut the panels panel_d into body (single-colour inset panels)."""
        dist = '-panel_d' if self.n_out > 0 else 'panel_d'
        return ext(self.c, self.profiles(), '0 mm', dist, FE.CutFeatureOperation, 'Panels %s' % name, body)

    def inlay(self, name):
        """Extrude the panels inward by inlay_d as new bodies."""
        dist = '-inlay_d' if self.n_out > 0 else 'inlay_d'
        f = ext(self.c, self.profiles(), '0 mm', dist, FE.NewBodyFeatureOperation, 'Inlay %s' % name)
        return [f.bodies.item(i) for i in range(f.bodies.count)]


def build_panels(root, des, part, faces):
    """Sketch the given faces' panels for one part. 'Recess' panels are cut panel_d into the part; colour panels
    become inlay bodies named <Part>_<Colour>_<face>_<n> (their pockets are cut by cut_inlay_pockets)."""
    o = occ_named(root, part); o.activate(); c = o.component
    main = [b for b in c.bRepBodies if b.name == part][0]
    for (p, face, colour), shapes in r2_layout(des).items():
        if p != part or face not in faces:
            continue
        fc = Face(c, des, face, '%s %s %s' % (part, face, colour.split()[-1].lower()))
        fc.draw(shapes)
        if colour == 'Recess':
            fc.recess(main, '%s %s' % (part, face))
        else:
            for k, b in enumerate(fc.inlay('%s %s %s' % (part, face, colour))):
                b.name = '%s_%s_%s_%d' % (part, colour.split()[-1], face, k + 1)
                b.appearance = appearance(des, colour)
    des.activateRootComponent()


def cut_inlay_pockets(root, des, part):
    """Cut every inlay body's pocket into the part (inlays kept). The exporter writes one STL per part and colour."""
    o = occ_named(root, part); o.activate(); c = o.component
    main = [b for b in c.bRepBodies if b.name == part][0]
    tools = adsk.core.ObjectCollection.create()
    for b in c.bRepBodies:
        if b.name != part:
            tools.add(b)
    ci = c.features.combineFeatures.createInput(main, tools)
    ci.operation = FE.CutFeatureOperation; ci.isKeepToolBodies = True
    f = c.features.combineFeatures.add(ci); f.name = 'Inlay pockets'
    des.activateRootComponent()


def tidy_view(des):
    """Hide sketches, construction planes and the origin in every component (for screenshots)."""
    for c in des.allComponents:
        for sk in c.sketches:
            sk.isVisible = False
        for p in c.constructionPlanes:
            p.isLightBulbOn = False
        c.isOriginFolderLightBulbOn = False


# ---------------------------------------------------------------- lid insert (hold-down pads)
# A separate plate that seats in the lid's chamfered ceiling corners, with one rigid pad per controller that stops
# hold_gap above the shell's rear face, so the controllers cannot lift. The pads sit on the half of the rear face
# away from the power button (the only part that protrudes, 1 mm) and the wrist-strap slots, and inside the part of
# the rear face that is flat on both shell variants. Prints ceiling side down: pads face up, no supports.
PARAMS_5 = [
    ('rear_z', 'ctrl_z0 - ctrl_rear_y', 'Shell rear (USB end) face height'),
    ('hold_gap', '0.6 mm', 'Gap from the hold-down pads to the shell rear face (0.5 mm felt optional)'),
    ('lid_ins_t', '2.4 mm', 'Lid insert plate thickness (less than dome_in_ch; the plate sits in the ceiling chamfer)'),
    ('lid_ins_clr', '0.2 mm', 'Lid insert clearance to the lid cavity'),
    ('lid_ins_e', 'dome_in_ch - lid_ins_t + 0.4 mm + lid_ins_clr', 'Lid insert plate bottom inset from the lid cavity walls'),
    ('pad_x0', '24 mm', 'Hold-down pad inner end, |X| (rear face flat from about 22.9)'),
    ('pad_x1', '44 mm', 'Hold-down pad outer end, |X| (pouch rear face flat to about 45.2)'),
    ('pad_y0', '15 mm', 'Hold-down pad reaches this far across the rear face, away from the power button'),
    ('pad_y1', '4 mm', 'Hold-down pad stops this far past the shell centreline toward the power button (button at 9.2..14.4, strap slots at about 12.4)'),
    ('pad_ch', '0.6 mm', 'Chamfer on the pad contact edges'),
    ('cell_pad', '12 mm', 'Square hold-down pad over each spare cell (std)'),
    ('cell_top_z', 'ins_top_z + cell_proud', 'Spare cell top height (std)'),
    ('cell_gap', '1.1 mm', 'Gap from each cell pad to the cell top (std): 0.6 mm left with 0.5 mm felt on the pad, more for cells under 51 mm'),
]


def build_lid_insert(root, des):
    occ = new_component(root, 'LidInsert')
    c = occ.component
    sk = xy_sketch(c, 'Lid insert plan')
    rrect(sk, des, '-(lip_hx + lip_clr - lid_ins_e)', 'lip_hx + lip_clr - lid_ins_e',
          '-(lip_hy + lip_clr - lid_ins_e)', 'lip_hy + lip_clr - lid_ins_e', 'lid_r_in - lid_ins_e')
    plate = ext(c, outer_profile(sk), 'lid_in_z - lid_ins_t', 'lid_ins_t', FE.NewBodyFeatureOperation, 'Lid insert plate').bodies.item(0)
    plate.name = 'LidInsert'
    zt = ev_mm(des, 'lid_in_z')
    chamfer(c, _outer_loop_edges(plate, zt, des), 'lid_ins_t - 0.4 mm', 'Plate ceiling chamfer')
    # notch around the lid's magnet boss web, which runs up into the ceiling
    skn = xy_sketch(c, 'Magnet boss notch')
    for l, r in boss_spans('lid_ins_clr'):
        rrect(skn, des, l, r, '-(lip_hy + lip_clr + 1 mm)', '-(mag_boss_y1 - lid_ins_clr)')
    ext(c, all_profiles(skn), 'lid_in_z - lid_ins_t - 1 mm', 'lid_ins_t + 2 mm', FE.CutFeatureOperation, 'Magnet boss notch', plate)
    # pads: A at -X (power button at +Y), B at +X (power button at -Y)
    skp = xy_sketch(c, 'Hold-down pads')
    rrect(skp, des, '-pad_x1', '-pad_x0', Y('-pad_y0'), Y('pad_y1'), '1 mm')
    rrect(skp, des, 'pad_x0', 'pad_x1', Y('-pad_y1'), Y('pad_y0'), '1 mm')
    ext(c, all_profiles(skp), 'rear_z + hold_gap', 'lid_in_z - lid_ins_t - rear_z - hold_gap + 0.5 mm', FE.JoinFeatureOperation, 'Hold-down pads', plate)
    zp = ev_mm(des, 'rear_z + hold_gap')
    chamfer(c, horizontal_edges_at(plate, zp), 'pad_ch', 'Pad edge chamfer')
    if VARIANT == 'std':   # one pad over each spare cell, so the cells can't shake out with the case upside down
        skc = xy_sketch(c, 'Cell pads')
        for cx in CELL_XS:
            rrect(skc, des, '%s - cell_pad / 2' % cx, '%s + cell_pad / 2' % cx, 'cell_y - cell_pad / 2', 'cell_y + cell_pad / 2', '1.5 mm')
        ext(c, all_profiles(skc), 'cell_top_z + cell_gap', 'lid_in_z - lid_ins_t - cell_top_z - cell_gap + 0.5 mm', FE.JoinFeatureOperation, 'Cell pads', plate)
        chamfer(c, horizontal_edges_at(plate, ev_mm(des, 'cell_top_z + cell_gap')), 'pad_ch', 'Cell pad edge chamfer')
    des.activateRootComponent()
    return occ


# ---------------------------------------------------------------- hinge joint (drag the lid open in Fusion)
def build_hinge_joint(root, des):
    """Revolute as-built joint Lid -> Body on the hinge pin axis, limited 0..lid_open_deg; LidInsert rides with
    the lid in a rigid group; Body is grounded. Uses a pin-hole edge, so it follows the hinge parameters."""
    body_o, lid_o, ins_o = occ_named(root, 'Body'), occ_named(root, 'Lid'), occ_named(root, 'LidInsert')
    for j in list(root.asBuiltJoints):
        if j.name == 'Lid hinge':
            j.deleteMe()
    for g in list(root.rigidGroups):
        if g.name == 'Lid + insert':
            g.deleteMe()
    body_o.isGrounded = True
    r = ev_cm(des, 'hinge_press_d') / 2
    x_end = -ev_cm(des, 'hinge_len') / 2
    body = [b for b in body_o.bRepBodies if b.name == 'Body'][0]
    edge = None
    for e in body.edges:
        g = e.geometry
        if g.objectType == adsk.core.Circle3D.classType() and abs(g.radius - r) < 1e-5 and abs(g.center.x - x_end) < 1e-5:
            edge = e
            break
    if edge is None:
        raise RuntimeError('hinge pin-hole edge not found')
    geo = adsk.fusion.JointGeometry.createByCurve(edge, adsk.fusion.JointKeyPointTypes.CenterKeyPoint)
    ji = root.asBuiltJoints.createInput(lid_o, body_o, geo)
    ji.setAsRevoluteJointMotion(adsk.fusion.JointDirections.ZAxisJointDirection)
    j = root.asBuiltJoints.add(ji)
    j.name = 'Lid hinge'
    # opening swings the lid top toward +Y; the circle's axis may point either way along X
    sign = -1 if g.normal.x > 0 else 1
    lim = j.jointMotion.rotationLimits
    lo, hi = sorted((0.0, sign * des.userParameters.itemByName('lid_open_deg').value))   # radians
    lim.isMinimumValueEnabled = True; lim.minimumValue = lo
    lim.isMaximumValueEnabled = True; lim.maximumValue = hi
    lim.isRestValueEnabled = True; lim.restValue = 0.0
    col = adsk.core.ObjectCollection.create(); col.add(lid_o); col.add(ins_o)
    rg = root.rigidGroups.add(col, False)
    rg.name = 'Lid + insert'
    return j, sign


# ---------------------------------------------------------------- export (raw + print-oriented), all inside Fusion
# Raw:   export/step/<Part>.step (the part plus its inlay bodies), export/stl/<Part>.stl and <Part>_<Colour>.stl
#        (every inlay body of that colour merged into one STL).
# Print: export/print/stl|step, the same files in print orientation. A part and its inlays get the identical
#        transform (from the part's own bounding box), so they stay registered for multi-material printing.
import struct, datetime

PARTS = ['Body', 'Lid', 'Insert', 'LidInsert']
# part -> (rotations [(axis, deg)], note). The rest of the placement is: centred on XY, lowest point on Z = 0.
PRINT_ORI = {
    'Body': ([], 'floor on the bed, open top up (as modelled)'),
    'Lid': ([('x', 180)], 'dome top on the bed (pie panels on the first layers), rim up'),
    'Insert': ([], 'floor on the bed, pockets up (as modelled)'),
    'LidInsert': ([('x', 180)], 'ceiling side on the bed, pads up'),
}


def _stl_read(path):
    d = open(path, 'rb').read()
    n = struct.unpack('<I', d[80:84])[0]
    return [struct.unpack('<12f', d[84 + 50 * i: 84 + 50 * i + 48]) for i in range(n)]


def _stl_write(path, tris, name):
    with open(path, 'wb') as f:
        f.write(name.encode()[:80].ljust(80, b'\0'))
        f.write(struct.pack('<I', len(tris)))
        for t in tris:
            f.write(struct.pack('<12f', *t)); f.write(b'\0\0')


def _matrix(rots, des_bb_body):
    """Rotation(s) then translation so that des_bb_body (a BRepBody) ends centred on XY with min Z = 0. cm."""
    tb = adsk.fusion.TemporaryBRepManager.get()
    m = adsk.core.Matrix3D.create()
    for ax, deg in rots:
        r = adsk.core.Matrix3D.create()
        r.setToRotation(math.radians(deg), V3(*{'x': (1, 0, 0), 'y': (0, 1, 0), 'z': (0, 0, 1)}[ax]), P3(0, 0, 0))
        m.transformBy(r)
    t = tb.copy(des_bb_body); tb.transform(t, m)
    bb = t.boundingBox
    tr = adsk.core.Matrix3D.create()
    tr.translation = V3(-(bb.minPoint.x + bb.maxPoint.x) / 2, -(bb.minPoint.y + bb.maxPoint.y) / 2, -bb.minPoint.z)
    m.transformBy(tr)
    return m


def _xf(m, p, w=1.0):
    a = m.asArray()
    return [a[0] * p[0] + a[1] * p[1] + a[2] * p[2] + a[3] * w * 10,
            a[4] * p[0] + a[5] * p[1] + a[6] * p[2] + a[7] * w * 10,
            a[8] * p[0] + a[9] * p[1] + a[10] * p[2] + a[11] * w * 10]   # STL is in mm, matrix translation in cm


def export_all(des, out_dir, tmp_dir, label):
    """Export raw + print files for every part; returns log lines. It adds scratch components for the print STEPs:
    end the calling script with an exception so Fusion rolls the design back (the files on disk stay)."""
    root = des.rootComponent
    em = des.exportManager
    tb = adsk.fusion.TemporaryBRepManager.get()
    for d in ('stl', 'step', os.path.join('print', 'stl'), os.path.join('print', 'step')):
        os.makedirs(os.path.join(out_dir, d), exist_ok=True)
    os.makedirs(tmp_dir, exist_ok=True)
    log = ['%s: exported from %s' % (datetime.date.today().isoformat(), label)]
    for part in PARTS:   # hidden bodies are left out of STEP exports
        occ_named(root, part).isLightBulbOn = True
        for b in occ_named(root, part).bRepBodies:
            b.isLightBulbOn = True
    for part in PARTS:
        occ = occ_named(root, part)
        comp = occ.component
        # raw STEP: the whole component (part + inlay bodies)
        em.execute(em.createSTEPExportOptions(os.path.join(out_dir, 'step', part + '.step'), comp))
        groups = {}
        for b in occ.bRepBodies:
            key = part if b.name == part else '%s_%s' % (part, b.name[len(part) + 1:].split('_')[0])
            groups.setdefault(key, []).append(b)
        main = groups[part][0]
        rots, note = PRINT_ORI[part]
        m = _matrix(rots, main)
        for key, bodies in sorted(groups.items()):
            tris = []
            for k, b in enumerate(bodies):
                tp = os.path.join(tmp_dir, '%s_%d.stl' % (key, k))
                o = em.createSTLExportOptions(b, tp)
                o.isBinaryFormat = True
                o.meshRefinement = adsk.fusion.MeshRefinementSettings.MeshRefinementHigh
                em.execute(o)
                tris += _stl_read(tp)
            _stl_write(os.path.join(out_dir, 'stl', key + '.stl'), tris, key)
            ptris = []
            for t in tris:
                n = _xf(m, t[0:3], 0.0)
                vs = [_xf(m, t[3 + 3 * i: 6 + 3 * i]) for i in range(3)]
                ptris.append(tuple(n + vs[0] + vs[1] + vs[2]))
            _stl_write(os.path.join(out_dir, 'print', 'stl', key + '.stl'), ptris, key)
            log.append('%-14s raw + print STL, %d bodies, %d triangles' % (key, len(bodies), len(tris)))
        # print STEP: transformed copies of the part and its inlays, one file per part
        copies = []
        for key, bodies in sorted(groups.items()):
            for b in bodies:
                t = tb.copy(b); tb.transform(t, m); copies.append(t)
        # STEP needs real bodies: put the copies in a scratch component (the caller rolls the run back afterwards)
        tmp = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
        tmp.component.name = part
        bf = tmp.component.features.baseFeatures.add()
        bf.startEdit()
        for t in copies:
            tmp.component.bRepBodies.add(t, bf)
        bf.finishEdit()
        em.execute(em.createSTEPExportOptions(os.path.join(out_dir, 'print', 'step', part + '.step'), tmp.component))
        bb = tb.copy(main); tb.transform(bb, m); bx = bb.boundingBox
        log.append('%-14s STEP raw + print; print size %.1f x %.1f x %.1f mm; %s' % (
            part, (bx.maxPoint.x - bx.minPoint.x) * 10, (bx.maxPoint.y - bx.minPoint.y) * 10, (bx.maxPoint.z - bx.minPoint.z) * 10, note))
    return log


def export_f3d(des, path):
    em = des.exportManager
    em.execute(em.createFusionArchiveExportOptions(path))


def overhangs(body, rots, max_deg=45.0, bed_tol_mm=0.05, samples=5):
    """Faces of `body` that overhang more than max_deg from vertical in print orientation (rotations as in
    PRINT_ORI, lowest point on the bed). Returns [(area mm^2, centre (x, y, z) model mm, worst angle deg)]."""
    m = adsk.core.Matrix3D.create()
    for ax, deg in rots:
        r = adsk.core.Matrix3D.create()
        r.setToRotation(math.radians(deg), V3(*{'x': (1, 0, 0), 'y': (0, 1, 0), 'z': (0, 0, 1)}[ax]), P3(0, 0, 0))
        m.transformBy(r)
    def zp(p):
        q = p.copy(); q.transformBy(m); return q.z
    zmin = min(zp(v.geometry) for v in body.vertices) if body.vertices.count else 0
    lim = -math.cos(math.radians(max_deg)) - 1e-3
    out = []
    for f in body.faces:
        ev = f.evaluator
        rng = ev.parametricRange(); pmin, pmax = rng.minPoint, rng.maxPoint
        worst = 0.0; bad = False
        for i in range(samples):
            for j in range(samples):
                uv = adsk.core.Point2D.create(pmin.x + (pmax.x - pmin.x) * (i + 0.5) / samples,
                                              pmin.y + (pmax.y - pmin.y) * (j + 0.5) / samples)
                ok1, p = ev.getPointAtParameter(uv)
                ok2, n = ev.getNormalAtParameter(uv)
                if not (ok1 and ok2) or f.isPointOnFace(p) is False:
                    continue
                n2 = n.copy(); n2.transformBy(m)
                if n2.z < lim and (zp(p) - zmin) * 10 > bed_tol_mm:
                    bad = True
                    ov = 90.0 - math.degrees(math.acos(max(-1.0, min(1.0, -n2.z))))   # 90 = flat ceiling
                    worst = max(worst, ov)
        if bad:
            c = f.pointOnFace
            out.append((round(f.area * 100, 2), (round(c.x * 10, 1), round(c.y * 10, 1), round(c.z * 10, 1)), round(worst, 1)))
    return out


# ---------------------------------------------------------------- lid swing check
def swing_check(des, step_deg=2.5, fine_from=95.0, fine_step=0.5, stop_at=None):
    """Turn copies of Lid and LidInsert about the hinge axis from closed to past the lid stop and report the first
    angle at which each collides with the body, insert, spare cells or controllers. Returns
    {mover: (first contact deg or None, what it hit)}. Opening swings the lid top toward +Y (the hinge side)."""
    root = des.rootComponent
    tb = adsk.fusion.TemporaryBRepManager.get()
    stop = stop_at if stop_at is not None else math.degrees(des.userParameters.itemByName('lid_open_deg').value) + 3
    ay, az = ev_cm(des, 'hinge_ay'), ev_cm(des, 'hinge_az')
    fixed = [b for n in ('Body', 'Insert') for b in occ_named(root, n).bRepBodies if b.name == n]
    if VARIANT == 'std':
        fixed += list(occ_named(root, 'Cells_Ref').bRepBodies)
    fixed += ref_bodies(root, VARIANT)
    movers = {n: [b for b in occ_named(root, n).bRepBodies if b.name == n][0] for n in ('Lid', 'LidInsert')}
    angles, a = [], 0.0
    while a <= stop + 1e-9:
        angles.append(round(a, 3))
        a += fine_step if a >= fine_from else step_deg
    def boxes_overlap(b1, b2):
        return all(getattr(b1.minPoint, k) <= getattr(b2.maxPoint, k) and getattr(b2.minPoint, k) <= getattr(b1.maxPoint, k) for k in 'xyz')
    out = {}
    for name, body in movers.items():
        hit = (None, None)
        for ang in angles[1:]:
            m = adsk.core.Matrix3D.create()
            m.setToRotation(math.radians(-ang), V3(1, 0, 0), P3(0, ay, az))
            t = tb.copy(body); tb.transform(t, m)
            for f in fixed:
                if not boxes_overlap(t.boundingBox, f.boundingBox):
                    continue
                a_ = tb.copy(t); b_ = tb.copy(f)
                tb.booleanOperation(a_, b_, adsk.fusion.BooleanTypes.IntersectionBooleanType)
                if a_.volume * 1000 > 0.01:
                    hit = (ang, '%s (%.2f mm^3)' % (f.name, a_.volume * 1000))
                    break
            if hit[0] is not None:
                break
        out[name] = hit
    return out
