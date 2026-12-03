"""Print STLs -> one multi-colour 3MF per printable part, for each case v2 variant (pure Python, no dependencies).

Each 3MF holds one object whose parts are the part body and its colour inlays (same coordinates, already in
print orientation), each tagged with a display colour. Bambu Studio / Orca / PrusaSlicer load it as one object
with several parts: assign a filament to each part.
Run from anywhere: python3 make_3mf.py [std] [pouch] [std_blank] [pouch_blank]   (no argument: all four)
Reads <variant>/export/print/stl, writes <variant>/export/print/3mf. The blank variants have no colour inlays,
so their Body and Lid are single-part objects."""
import os, struct, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
V2 = os.path.normpath(os.path.join(HERE, '..'))
SRC = OUT = None   # set per variant in main

COLOURS = {'Case White': '#EBEBE8', 'Dome Grey': '#96989E', 'R2 Blue': '#1E46A0', 'PSI Red': '#C81E1E',
           'Insert Dark': '#3C3C42'}
# part file -> [(stl name, colour)], the first entry is the part itself
GROUPS = {
    'Body': [('Body', 'Case White'), ('Body_Blue', 'R2 Blue'), ('Body_Grey', 'Dome Grey')],
    'Lid': [('Lid', 'Dome Grey'), ('Lid_Blue', 'R2 Blue'), ('Lid_Red', 'PSI Red')],
    'Insert': [('Insert', 'Insert Dark')],
    'LidInsert': [('LidInsert', 'Insert Dark')],
}
VARIANTS = ['std', 'pouch', 'std_blank', 'pouch_blank']


def groups_for(variant):
    """The blank variants keep only each part's own body, and the lid is white like the body."""
    if variant.endswith('_blank'):
        g = {name: members[:1] for name, members in GROUPS.items()}
        g['Lid'] = [('Lid', 'Case White')]
        return g
    return GROUPS


def read_stl(path):
    d = open(path, 'rb').read()
    n = struct.unpack('<I', d[80:84])[0]
    return [struct.unpack('<9f', d[84 + 50 * i + 12: 84 + 50 * i + 48]) for i in range(n)]


def mesh_xml(tris):
    idx, verts, faces = {}, [], []
    for t in tris:
        f = []
        for k in range(3):
            key = tuple(round(c, 5) for c in t[3 * k: 3 * k + 3])
            if key not in idx:
                idx[key] = len(verts); verts.append(key)
            f.append(idx[key])
        if len(set(f)) == 3:
            faces.append(f)
    v = ''.join('<vertex x="%g" y="%g" z="%g"/>' % p for p in verts)
    tr = ''.join('<triangle v1="%d" v2="%d" v3="%d"/>' % tuple(f) for f in faces)
    return '<mesh><vertices>%s</vertices><triangles>%s</triangles></mesh>' % (v, tr), len(verts), len(faces)


def build(name, members):
    cols = []
    for _, c in members:
        if c not in cols: cols.append(c)
    mats = ''.join('<base name="%s" displaycolor="%sFF"/>' % (c, COLOURS[c]) for c in cols)
    objs, comps, stats = [], [], []
    for k, (stl, colour) in enumerate(members):
        xml, nv, nf = mesh_xml(read_stl(os.path.join(SRC, stl + '.stl')))
        oid = k + 2
        objs.append('<object id="%d" name="%s" type="model" pid="1" pindex="%d">%s</object>' % (oid, stl, cols.index(colour), xml))
        comps.append('<component objectid="%d"/>' % oid)
        stats.append('%s (%s, %d triangles)' % (stl, colour, nf))
    gid = len(members) + 2
    model = ('<?xml version="1.0" encoding="UTF-8"?>'
             '<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">'
             '<metadata name="Title">Snips case v2 %s</metadata>'
             '<resources><basematerials id="1">%s</basematerials>%s'
             '<object id="%d" name="%s" type="model"><components>%s</components></object></resources>'
             '<build><item objectid="%d"/></build></model>') % (name, mats, ''.join(objs), gid, name, ''.join(comps), gid)
    types = ('<?xml version="1.0" encoding="UTF-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
             '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
             '<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>')
    rels = ('<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
    path = os.path.join(OUT, name + '.3mf')
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('[Content_Types].xml', types)
        z.writestr('_rels/.rels', rels)
        z.writestr('3D/3dmodel.model', model)
    print('%-13s %s' % (name, '; '.join(stats)))


if __name__ == '__main__':
    for variant in (sys.argv[1:] or VARIANTS):
        SRC = os.path.join(V2, variant, 'export', 'print', 'stl')
        OUT = os.path.join(V2, variant, 'export', 'print', '3mf')
        os.makedirs(OUT, exist_ok=True)
        print('--', variant)
        for name, members in groups_for(variant).items():
            build(name, members)
