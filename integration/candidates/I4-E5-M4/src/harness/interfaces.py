"""I4-E5 · mating-interface envelopes for the M4 nose and the USB-C port (FreeCAD Python; run from the candidate root):
    freecadcmd -c "exec(open('src/harness/interfaces.py').read())"
Builds OWN envelope geometry (no vendor model is copied) and checks it against the unchanged M4 parts:
  R  J1962-type receptacle (vehicle DLC and the adapter's host-side end): a housing whose cavity is the M4 plug insert
     grown by CLR, so the mated pose is interference-free by construction; 16 contact cavities at the E3 cavity grid
     (13532294 rear view, E3 A1/A2). Contacts and latch are NOT modelled.
  A  adapter "BMW F/G" (HARNESS.md §4, loom-e5.csv column F11): host-side receptacle R + 91 kOhm 1 % axial ID resistor between
     cavities 1 and 16 (0.25 W metal-film body d2.5 x 6.5, leads d0.6 - generic size, not a selected part) + the cores the
     F11 column wires, gathered into a jacket of assumed OD 6.5 mm (cable not selected).
  U  USB Type-C plug: USB-IF nominal plug 8.25 x 2.40 mm, recommended max overmould 12.35 x 6.50 mm (own boxes), on the
     J1 axis (y 24.0, z 3.25 as the M3/M4 acceptance gauges in E3 pair-case.py).
Checks (fit/harness/FIT-INTERFACES.json): mated overlap of R with the plug insert, boot, stop, back, deck; withdrawal sweep
of R along -Y; U overlap with back/deck at nominal and +-0.25 mm; U insertion depth into J1. CAD only - no physical mating.
Outputs: fit/harness/USBC-PLUG-envelope.step + FIT-INTERFACES.json (public, own geometry); the receptacle and adapter STEPs are cut from the
private Delphi plug model, so they are vendor-derived and go to .refs/i4-e5-r19/harness-private (never packaged);
render meshes and endpoints in .refs/i4-e5-r19/harness-mesh (private, reproducible).
"""
import json, csv, hashlib, math
from pathlib import Path
import numpy as np
import FreeCAD as A, Part as P, MeshPart
V = A.Vector
root = Path('../../..').resolve(); M = root / '.refs/i4-e5-r19/harness-mesh'; M.mkdir(parents=True, exist_ok=True)
o = Path('fit/harness'); o.mkdir(parents=True, exist_ok=True)
sup = A.openDocument(str(root / '.refs/i4-e3/M4_supplier.FCStd'))
S = {x.Name: x.Shape for x in sup.Objects}
plug, boot, stop, back, deck = (S[k] for k in ('Insert', 'Overmould', 'Stop', 'Back', 'Deck'))
CLR = 0.25; Y_FACE = -47.0; Y_REAR = -82.0; WALL = 2.5
pb = plug.BoundBox; assert abs(pb.YMin + 66) < .05, pb
def vol(a, b): return round(sum(c.Volume for c in a.common(b).Solids), 4) if a.BoundBox.intersect(b.BoundBox) else 0.0
def gap(a, b): return round(a.distToShape(b)[0], 4)

# outer hull of the shroud at y = -60 (measured section; points kept in the JSON)
sec = max(plug.slice(V(0, 1, 0), -60.0), key=lambda w: w.BoundBox.DiagonalLength)
pts = np.array([(v.X, v.Z) for v in sec.Vertexes])
def hull(p):
    p = sorted(map(tuple, p)); cross = lambda o_, a, b: (a[0] - o_[0]) * (b[1] - o_[1]) - (a[1] - o_[1]) * (b[0] - o_[0])
    lo, up = [], []
    for q in p:
        while len(lo) > 1 and cross(lo[-2], lo[-1], q) <= 0: lo.pop()
        lo.append(q)
    for q in reversed(p):
        while len(up) > 1 and cross(up[-2], up[-1], q) <= 0: up.pop()
        up.append(q)
    return lo[:-1] + up[:-1]
H = hull(pts)
def prism(poly, off, y0, y1):
    w = P.makePolygon([V(x, y0, z) for x, z in poly] + [V(poly[0][0], y0, poly[0][1])])
    f = P.Face(w)
    if off: f = P.Face(w.makeOffset2D(off, join=0))
    return f.extrude(V(0, y1 - y0, 0))
housing = prism(H, WALL + CLR, Y_FACE, Y_REAR)
try:
    grown = plug.makeOffsetShape(CLR, 0.01, join=2); assert grown.isValid(); method = f'plug.makeOffsetShape({CLR})'
except Exception as ex:   # fallback: union of the plug shifted +-CLR on X and Z (conservative box growth)
    grown = plug
    for dv in (V(CLR, 0, 0), V(-CLR, 0, 0), V(0, 0, CLR), V(0, 0, -CLR), V(0, -CLR, 0)):
        c = plug.copy(); c.translate(dv); grown = grown.fuse(c)
    method = f'union of plug shifted +-{CLR} (offset failed: {ex})'
REC = housing.cut(grown).removeSplitter()   # the plug runs past the face (to y -33.5), so the mouth is open by construction
# contact cavities (16, d1.6) from the insulator face to the rear, at the E3 cavity grid
def cav(k): return ((k - 1) % 8 - 3.5) * 4.0, 3.0 + (6.7 / 2 if k > 8 else -6.7 / 2)
holes = [P.makeCylinder(0.8, 30, V(cav(k)[0], -66.0 - CLR - 0.01, cav(k)[1]), V(0, -1, 0)) for k in range(1, 17)]
REC = REC.cut(P.makeCompound(holes)).removeSplitter()
YR = -66.0 - CLR - 8.0            # rear of the insulator (8 mm deep); behind it an open wire chamber, wall 1.75 mm
REC = REC.cut(prism(H, CLR + 1.0, YR, Y_REAR - 0.01)).removeSplitter()
assert REC.isValid(), 'receptacle'
res = dict(method=method, clearance_mm=CLR, face_y=Y_FACE, rear_y=Y_REAR, wall_mm=WALL, shroud_hull_xz=[[round(a, 2), round(b, 2)] for a, b in H])
res['mated_overlap_mm3'] = {n: vol(REC, s) for n, s in (('Insert', plug), ('Overmould', boot), ('Stop', stop), ('Back', back), ('Deck', deck))}
res['mated_min_gap_mm'] = {n: gap(REC, s) for n, s in (('Insert', plug), ('Overmould', boot), ('Back', back), ('Deck', deck))}
sweep = {}
for d in (0.5, 2, 5, 10, 15, 20, 25):
    c = REC.copy(); c.translate(V(0, -d, 0)); sweep[str(d)] = vol(c, plug)
res['withdrawal_sweep_overlap_mm3'] = sweep
res['engagement_mm'] = round(Y_FACE - pb.YMin, 2)

# --- adapter F11: ID resistor + cores in the host-side receptacle
loom = list(csv.DictReader(open('DFM/harness/loom-e5.csv')))
f11 = {int(r['host']): r['F11'] for r in loom}
cores = [k for k, v in f11.items() if v not in ('OPEN',) and not v.endswith('R to H16')]
assert f11[1] == '91000R to H16' and cores == [3, 5, 6, 8, 11, 12, 13, 14, 16], (f11[1], cores)
body = P.makeCylinder(1.25, 6.5, V(-3.25, YR - 4.0, 3.0), V(1, 0, 0))
def lead(k, x_end):
    x, z = cav(k); a = V(x, YR, z); b = V(x, YR - 4.0, z); c = V(x_end, YR - 4.0, 3.0)
    return [P.makeCylinder(0.3, 4.0, a, V(0, -1, 0)), P.makeCylinder(0.3, (c - b).Length, b, c - b)]
res_parts = [body] + lead(1, -3.25) + lead(16, 3.25)
JACKET = 7.6; Y_CAB = Y_REAR - 10.0   # 1 + 8 lay of d1.78 cores: ring radius 2.45 -> core envelope d6.68, jacket wall ~0.45 (assumed)
cen = min(cores, key=lambda k: math.hypot(cav(k)[0], cav(k)[1] - 3.0))
ring = sorted([k for k in cores if k != cen], key=lambda k: math.atan2(cav(k)[1] - 3.0, cav(k)[0]))
SLOT = {cen: (0.0, 0.0)} | {k: (2.45 * math.cos(2 * math.pi * i / 8 - math.pi), 2.45 * math.sin(2 * math.pi * i / 8 - math.pi)) for i, k in enumerate(ring)}
def core(k, i, n):
    x, z = cav(k); a = np.array([x, YR, z]); e = np.array([SLOT[k][0], Y_CAB, 3.0 + SLOT[k][1]])
    c1 = a + [0, -4, 0]; c2 = e + [0, 7, 0]
    t = np.linspace(0, 1, 40)[:, None]; pts_ = (1 - t) ** 3 * a + 3 * (1 - t) ** 2 * t * c1 + 3 * (1 - t) * t ** 2 * c2 + t ** 3 * e
    sp = P.BSplineCurve(); sp.interpolate([V(*p) for p in pts_]); w = P.Wire([sp.toShape()])
    return w.makePipeShell([P.Wire(P.makeCircle(0.89, V(*a), V(0, -1, 0)))], True, True)
core_sh = {k: core(k, i, len(cores)) for i, k in enumerate(cores)}
bootA = P.makeCone(JACKET / 2 + 4.5, JACKET / 2 + 0.6, 12.0, V(0, Y_REAR, 3.0), V(0, -1, 0))
res['adapter'] = dict(variant='BMW F/G (F11 column)', id_resistor='91 kOhm 1 % between cavities 1 and 16 (generic axial body)',
                      cores=cores, jacket_od_mm_assumed=JACKET, cable_start_y=Y_CAB,
                      resistor_vs_receptacle_mm3=vol(P.makeCompound(res_parts), REC),
                      core_min_gap_to_each_other_mm=min(gap(core_sh[a], core_sh[b]) for a in cores for b in cores if a < b))

# --- USB-C plug envelope on the J1 axis
def rbox(x0, x1, y, z, w, h, r):
    b = P.makeBox(x1 - x0, w, h, V(x0, y - w / 2, z - h / 2)); return b.makeFillet(r, [e for e in b.Edges if e.BoundBox.XLength >= x1 - x0 - .001])
X_TIP0, X_OM0, X_OM1 = 24.25, 31.0, 52.0
tip = rbox(X_TIP0, X_OM0 + 0.5, 24.0, 3.25, 8.25, 2.40, 1.15)
om = rbox(X_OM0, X_OM1, 24.0, 3.25, 12.35, 6.50, 2.40)
strain = P.makeCone(2.9, 2.1, 7.0, V(X_OM1, 24.0, 3.25), V(1, 0, 0))
U = tip.fuse(om).fuse(strain).removeSplitter()
usb = {}
for dy in (-.25, 0, .25):
    for dz in (-.25, 0, .25):
        c = U.copy(); c.translate(V(0, dy, dz)); usb[f'{dy:+.2f},{dz:+.2f}'] = round(vol(c, back) + vol(c, deck), 4)
res['usb_plug'] = dict(envelope='USB-IF nominal plug 8.25 x 2.40, recommended max overmould 12.35 x 6.50 (own geometry, not a product)',
                       axis_y=24.0, axis_z=3.25, tip_start_x=X_TIP0, overmould_start_x=X_OM0, overlap_case_mm3_by_offset=usb,
                       overmould_gap_to_case_mm=min(gap(om, back), gap(om, deck)), case_outer_x=round(max(back.BoundBox.XMax, deck.BoundBox.XMax), 2))
ok = (res['adapter']['core_min_gap_to_each_other_mm'] > 0 and all(v == 0 for v in res['mated_overlap_mm3'].values()) and all(v == 0 for v in sweep.values())
      and all(v == 0 for v in usb.values()) and res['adapter']['resistor_vs_receptacle_mm3'] == 0)
res['result'] = 'PASS' if ok else 'FAIL'
PV = root / '.refs/i4-e5-r19/harness-private'; PV.mkdir(parents=True, exist_ok=True)   # cavity = vendor plug grown: vendor-derived, private (SOP 6)
REC.exportStep(str(PV / 'DLC-RECEPTACLE-envelope.step'))
P.makeCompound([REC] + res_parts + list(core_sh.values()) + [bootA]).exportStep(str(PV / 'ADAPTER-F11-host.step'))
U.exportStep(str(o / 'USBC-PLUG-envelope.step'))
mesh = lambda s, n, d=.03: MeshPart.meshFromShape(Shape=s, LinearDeflection=d, AngularDeflection=.25, Relative=False).write(str(M / n))
mesh(REC, 'receptacle.stl'); mesh(P.makeCompound(res_parts), 'id-resistor-body.stl', .01); mesh(bootA, 'adapter-boot.stl')
mesh(tip, 'usb-tip.stl', .01); mesh(om.fuse(strain), 'usb-overmould.stl')
for k, s in core_sh.items(): mesh(s, f'adapter-core-H{k:02d}.stl', .02)
(M / 'endpoints.json').write_text(json.dumps(dict(adapter_cable_start=[0, Y_CAB, 3.0], jacket_od=JACKET, usb_cable_start=[X_OM1 + 7.0, 24.0, 3.25],
                                                    usb_cable_od=4.0, receptacle_face_y=Y_FACE, receptacle_rear_y=Y_REAR, plug_face_y=-66.0)))
(o / 'FIT-INTERFACES.json').write_text(json.dumps(res, indent=1))
print(json.dumps(res, indent=1)); print('INTERFACES', res['result'])
