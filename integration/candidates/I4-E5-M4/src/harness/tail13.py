"""I4-E5 · 13-core fixed tail in the unchanged M4 case (FreeCAD Python; run from the candidate root):
    freecadcmd -c "exec(open('src/harness/tail13.py').read())"
Why: the only tail CAD so far was the E3 14-core superset (fit/tails in I4-E3-M4-HOLD, cavity 4 wired). E5 r18/r19 builds
13 cores (HARNESS.md §1: H4, H9, H15 empty). This regenerates the tail from the same route generator with the E5 cavity
list and checks it against the REAL E5 r19 populated board (fit/E5-r19-populated.step, generic + own models) instead of the
E3 PCBA, plus the M4 supplier parts (private .refs/i4-e3/M4_supplier.FCStd).
Inputs (hashes recorded in the JSON): E3 src/tails.py (route generator, frozen), DFM/harness/loom-e5.csv (tail_e5 column),
logs/parts-e5.json (pad positions), fit/E5-r19-populated.step. DY = 4.0 (M4 plug shift, E3 fit/FIT-M4.json).
Outputs (own geometry, public): fit/harness/TAIL13-*.step|stl, fit/harness/FIT-TAIL13.json. CAD only, not a harness test.
"""
import sys, json, math, itertools, hashlib, csv
from pathlib import Path
import numpy as np
E3 = Path('../I4-E3-M4-HOLD/src').resolve()
sys.path.insert(0, str(E3)); import tails as T
import FreeCAD as A, Part as P, MeshPart, Import
V = A.Vector
root = Path('../../..').resolve()
sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()
DY = 4.0
loom = list(csv.DictReader(open('DFM/harness/loom-e5.csv')))
WIRED = [int(r['host']) for r in loom if r['tail_e5'] == 'YES']
NET = {int(r['host']): r['net'] for r in loom}
assert WIRED == [1, 2, 3, 5, 6, 7, 8, 10, 11, 12, 13, 14, 16], WIRED
T.WIRED = WIRED                                   # route_B / bare_vs_wire read the module global
pos = json.loads(Path('logs/parts-e5.json').read_text())
for k in range(1, 17):                            # the generator's pad table must equal the E5 board
    p = pos[f'J1{k:02d}']; assert abs(p['x'] - T.PAD[k][0]) < 1e-6 and abs(p['y'] - T.PAD[k][1]) < 1e-6, (k, p, T.PAD[k])

sup = A.openDocument(str(root / '.refs/i4-e3/M4_supplier.FCStd'))
S = {o.Name: o.Shape for o in sup.Objects}
back, deck, plug, boot, stop, fast, seat = (S[k] for k in ('Back', 'Deck', 'Insert', 'Overmould', 'Stop', 'Fastener', 'Seat'))
m4board = max(S['PCBA'].Solids, key=lambda s: s.Volume)

# E5 r19 populated board, aligned board-to-board onto the M4 PCBA slab (product frame)
e5 = P.read('fit/E5-r19-populated.step')
sol = e5.Solids
board = max(sol, key=lambda s: s.Volume)
d = m4board.BoundBox; b = board.BoundBox
assert abs(b.XLength - 60) < .2 and abs(b.YLength - 72.2) < .2, (b.XLength, b.YLength)
shift = V(d.XMin - b.XMin, d.YMin - b.YMin, d.ZMin - b.ZMin)
for s in sol: s.translate(shift)
board = max(sol, key=lambda s: s.Volume)
parts = [s for s in sol if s is not board and s.BoundBox.YMin < -6 and s.Volume > 1e-3]

def spline(pts):
    c = P.BSplineCurve(); c.approximate(Points=[V(*p) for p in pts], DegMin=3, DegMax=5, Tolerance=0.003); return c.toShape()
def tube(edges, dia):
    w = P.Wire(edges); e0 = w.OrderedEdges[0]
    s = w.makePipeShell([P.Wire(P.makeCircle(dia / 2, e0.valueAt(e0.FirstParameter), e0.tangentAt(e0.FirstParameter)))], True, True)
    assert s.isValid() and len(s.Solids) == 1, 'tube'; return s
def build(routes, od):
    ins, bare = {}, {}
    for k, r in routes.items():
        assert r['ok'], (k, r.get('why'))
        c, s = r['line'][0], r['s']; cur = r['line'][1:]
        ins[k] = tube([P.makeLine(V(*(c + [0, .02, 0])), V(*s)), spline(cur[::6].tolist() + [cur[-1].tolist()])], od)
        q = r['bare']
        bare[k] = tube([P.makeLine(V(*q[0]), V(*q[1])), P.Arc(V(*q[1]), V(*q[11]), V(*q[-2])).toShape(), P.makeLine(V(*q[-2]), V(*q[-1]))], T.D_CU)
    return ins, bare
def vol(a, c): return round(sum(x.Volume for x in a.common(c).Solids), 4) if a.BoundBox.intersect(c.BoundBox) else 0.0
def gap(a, c): return round(a.distToShape(c)[0], 4)

routes = T.route_B(dy=DY)
ins, bare = build(routes, T.OD_MAX)
ins_nom, _ = build(routes, T.OD_NOM)
out = dict(revision='TAIL13-r1 (2026-12-24)', DY_mm=DY, cores=len(WIRED), cavities_wired=WIRED, cavities_empty=[k for k in range(1, 17) if k not in WIRED],
           construction='M4 construction B: cavities 1-8 run under the board and enter the near holes J101-J108 from the BOTTOM side; '
                        'cavities 9-16 run over the board and enter the far holes J109-J116 from the TOP (component) side',
           inputs={'E3 tails.py': sha(E3 / 'tails.py'), 'loom-e5.csv': sha('DFM/harness/loom-e5.csv'),
                   'parts-e5.json': sha('logs/parts-e5.json'), 'E5-r19-populated.step': sha('fit/E5-r19-populated.step')},
           assumptions='E3 A1-A5 unchanged (cavity numbering mirror, row assignment, crimp seat, row spacing 6.7+-0.4, 3.0 mm boot encapsulation)',
           od_check=T.OD_MAX, r_min_allowed=T.R_MIN, board_parts_checked=len(parts))
out['bend_radius_min_mm'] = {f'{k} {NET[k]}': round(r['rmin'], 3) for k, r in routes.items()}
pairs = {f'{a}-{b}': gap(ins[a], ins[b]) for a, b in itertools.combinations(sorted(ins), 2)}
out['wire_wire_min_gap_mm'] = min(pairs.values()); out['wire_wire_worst_pair'] = min(pairs, key=pairs.get)
rigid = dict(Back=back, Deck=deck, Plug=plug, Stop=stop, Fastener=fast, Seat=seat, E5Board=board)
res = {}
for n, shp in rigid.items():
    res[n] = dict(insulated_overlap_mm3=round(sum(vol(t, shp) for t in ins.values()), 4), insulated_min_gap_mm=min(gap(t, shp) for t in ins.values()))
for n in ('Back', 'Deck'):
    res[n]['bare_overlap_mm3'] = round(sum(vol(t, rigid[n]) for t in bare.values()), 4)
res['Plug']['note'] = 'tubes start 0.02 mm behind the plug rear face (cavity exit)'
comp = P.makeCompound(parts)
cw = {k: gap(t, comp) for k, t in ins.items()}; cb = {k: gap(t, comp) for k, t in bare.items()}
res['E5Components'] = dict(insulated_overlap_mm3=round(sum(vol(t, p) for t in ins.values() for p in parts), 4),
                           insulated_min_gap_mm=min(cw.values()), worst_wire=min(cw, key=cw.get),
                           bare_overlap_mm3=round(sum(vol(t, p) for t in bare.values() for p in parts), 4), bare_min_gap_mm=min(cb.values()))
# bare conductors pass through the drilled holes; the board slab overlap is the through-hole itself (as E3)
res['E5Board']['note'] = 'insulation ends 0.5 mm before the hole; bare d0.95 conductor in the 1.15 mm hole is expected'
yr = plug.BoundBox.YMax
bore = P.makeBox(41.2, T.LS, 20.95, V(-20.6, yr, 3 + 1.45 - 20.95 / 2))
bore = bore.makeFillet(2.4, [e for e in bore.Edges if e.BoundBox.YLength > T.LS - .01])
relief = bore.cut(boot).cut(P.makeCompound(list(ins.values()))).removeSplitter(); assert relief.isValid()
res['StrainRelief'] = dict(embedded_length_mm_per_wire={str(k): round(t.common(bore.cut(boot)).Volume / (math.pi * (T.OD_MAX / 2) ** 2), 3) for k, t in ins.items()},
                           relief_vs_back=vol(relief, back), relief_vs_deck=vol(relief, deck), relief_gap_to_board=gap(relief, board))
out['clearance'] = res
corners = []
for zoff, row, Pp in itertools.product([-0.5, 0., 0.5], [6.3, 6.7, 7.1], [0., 1.5]):
    r = T.route_B(dy=DY, zoff=zoff, row=row, P=Pp)
    corners.append(dict(zoff=zoff, row=row, P=Pp, rmin=round(min(v['rmin'] for v in r.values()), 3), pair=round(T.pair_gap(r)[0], 3),
                        board=round(T.board_edge(r)[0], 3), protrusion=round(T.bare_vs_wire(r)[0], 3)))
out['tolerance_corners'] = dict(n=len(corners), worst={k: min(c[k] for c in corners) for k in ('rmin', 'pair', 'board', 'protrusion')})
# twisted pairs: both members of every pair are split across the board (one under, one over) inside the case
def L(k): l = routes[k]['line']; return float(np.sum(np.linalg.norm(np.diff(l, axis=0), axis=1)))
out['untwisted_in_case_mm'] = {f'{a}/{b} {NET[a]}/{NET[b]}': [round(L(a), 1), round(L(b), 1)] for a, b in ((6, 14), (2, 10), (3, 11), (12, 13))}
out['wire_length_plug_to_pad_mm'] = {str(k): round(L(k), 1) for k in WIRED}
loomc = P.makeCompound([plug, boot, stop, relief, board] + parts + list(ins.values()) + list(bare.values()))
lift = {}
for z in (1, 4, 12, 30):
    c = loomc.copy(); c.translate(V(0, 0, z)); lift[str(z)] = vol(c, back)
out['service_lift_vs_back_mm3'] = lift
ok = (all(v['insulated_overlap_mm3'] == 0 for k, v in res.items() if k in ('Back', 'Deck', 'Stop', 'Fastener', 'Seat', 'E5Components'))
      and res['E5Components']['bare_overlap_mm3'] == 0 and min(r['rmin'] for r in routes.values()) >= T.R_MIN
      and out['wire_wire_min_gap_mm'] >= 0 and out['tolerance_corners']['worst']['rmin'] >= T.R_MIN
      and min(out['tolerance_corners']['worst'][k] for k in ('pair', 'board', 'protrusion')) >= 0 and lift['30'] == 0)
out['result'] = 'PASS' if ok else 'FAIL'
o = Path('fit/harness'); o.mkdir(parents=True, exist_ok=True)
M = root / '.refs/i4-e5-r19/harness-mesh'; M.mkdir(parents=True, exist_ok=True)  # render meshes: large, reproducible, private, not packaged
P.makeCompound(list(ins_nom.values())).exportStep(str(o / 'TAIL13-OD1.78.step'))
P.makeCompound(list(ins.values())).exportStep(str(o / 'TAIL13-OD1.95.step'))
P.makeCompound(list(bare.values())).exportStep(str(o / 'TAIL13-conductors.step'))
relief.exportStep(str(o / 'TAIL13-strain-relief.step'))
for k in WIRED:   # one mesh per core, for colour-coded renders
    MeshPart.meshFromShape(Shape=ins_nom[k], LinearDeflection=.03, AngularDeflection=.25, Relative=False).write(str(M / f'tail-H{k:02d}.stl'))
    MeshPart.meshFromShape(Shape=bare[k], LinearDeflection=.02, AngularDeflection=.25, Relative=False).write(str(M / f'cond-H{k:02d}.stl'))
MeshPart.meshFromShape(Shape=relief, LinearDeflection=.03, AngularDeflection=.2, Relative=False).write(str(M / 'strain-relief.stl'))
for n in ('TAIL13-OD1.78', 'TAIL13-conductors'):
    assert len(P.read(str(o / f'{n}.step')).Solids) == 13, n
(o / 'FIT-TAIL13.json').write_text(json.dumps(out, indent=1))
print(json.dumps({k: v for k, v in out.items() if k != 'inputs'}, indent=1))
print('TAIL13', out['result'])
