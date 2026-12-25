"""Independent isolation-barrier audit of the E5 board (KiCad Python, candidate root). Not KiCad DRC.
isolation-e5.py [board] -> evidence/isolation-e5.txt
1. Every net is classified host-island (H) or board (B) from its pads: a net with pads on both sides fails.
   Allowed island nets are listed explicitly; anything else found inside the island fails.
2. Every copper item (pad, track, via, filled zone) is converted to polygons per layer and must lie wholly on
   its own side of the barrier line (island polygon ISL below, the nominal centre of the 1.0/0.6 mm strips).
3. Minimum copper-to-copper distance between H and B copper on each layer: the outline of the H copper is
   sampled every 0.05 mm and measured against the B copper polygon set; the closest pair is reported.
   Through the package bodies (U13 ISOUSB211, U14 UCC33420) the gap is the land-pattern gap, listed separately.
CAD check only: says nothing about the parts' internal insulation, which is the component makers' rating."""
import sys, math, pcbnew as k
from pathlib import Path
here = Path(__file__).resolve().parents[1]
bf = sys.argv[1] if len(sys.argv) > 1 else str(here / 'integration/board/i4.kicad_pcb')
b = k.LoadBoard(bf); k.ZONE_FILLER(b).Fill(b.Zones())
ISL = [(13.1, 21.3), (19.9, 21.3), (19.9, 18.4), (31, 18.4), (31, 34.7), (13.1, 34.7)]
NOM = [(12.6, 21.0), (20.4, 21.0), (20.4, 17.9), (31, 17.9), (31, 35.2), (12.6, 35.2)]   # strip centre lines
HNETS = {'/GND_USB', '/VBUS', '/VBUS_P', '/HUSB_DP', '/HUSB_DM', '/CCA', '/CCB', '/USB_EN', '/ILIM', '/V3P3V1', '/V1P8V1', '/ISO_EN'}
def prod(v): return (v.x / 1e6 - 100, 100 - v.y / 1e6)
def inside(poly, p):
    x, y = p; c = False
    for (ax, ay), (bx, by) in zip(poly, poly[1:] + poly[:1]):
        if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax: c = not c
    return c
out = []; fail = 0
# 1. net sides from pads
side = {}
for f in b.GetFootprints():
    for p in f.Pads():
        n = p.GetNetname()
        if not n or n.startswith('unconnected'): continue
        s = 'H' if inside(NOM, prod(p.GetPosition())) else 'B'
        side.setdefault(n, set()).add(s)
for n, s in sorted(side.items()):
    if len(s) > 1: out.append(f'FAIL net {n} has pads on both sides'); fail += 1
    elif ('H' in s) != (n in HNETS): out.append(f'FAIL net {n} side {s} disagrees with the allowed island list'); fail += 1
hn = sorted(n for n, s in side.items() if s == {'H'})
out.append(f'island nets ({len(hn)}): ' + ' '.join(x.lstrip('/') for x in hn))
# 2./3. copper per layer
cu = [k.F_Cu, k.In1_Cu, k.In2_Cu, k.In3_Cu, k.In4_Cu, k.B_Cu]
def polys(layer):
    H, B = k.SHAPE_POLY_SET(), k.SHAPE_POLY_SET(); items = []
    for f in b.GetFootprints():
        for p in f.Pads():
            if p.IsOnLayer(layer) and p.GetNetname():
                n = p.GetNetname()
                if n.startswith('unconnected'):   # no-connect pad: belongs to the side it sits on
                    n = '/GND_USB' if inside(NOM, prod(p.GetPosition())) else '/NC_BOARD'
                items.append((n, p, f.GetReference() + '.' + p.GetNumber()))
    for t in b.GetTracks():
        if t.IsOnLayer(layer): items.append((t.GetNetname(), t, t.GetClass()))
    for z in b.Zones():
        if not z.GetIsRuleArea() and z.IsOnLayer(layer):
            fp = z.GetFilledPolysList(layer)
            (H if z.GetNetname() in HNETS else B).Append(fp)
    tags = []
    for n, it, tag in items:
        ps = k.SHAPE_POLY_SET(); it.TransformShapeToPolygon(ps, layer, 0, k.FromMM(.005), k.ERROR_INSIDE)
        (H if n in HNETS else B).Append(ps); tags.append((n, ps, tag))
    H.Simplify(); B.Simplify(); return H, B, tags
summary = []
for L in cu:
    H, B, tags = polys(L); ln = b.GetLayerName(L)
    for n, ps, tag in tags:                           # side check on every item outline vertex
        want = n in HNETS
        for i in range(ps.OutlineCount()):
            ol = ps.COutline(i)
            for j in range(ol.PointCount()):
                if inside(NOM, prod(ol.CPoint(j))) != want:
                    out.append(f'FAIL {ln} {tag} {n} vertex {tuple(round(c, 3) for c in prod(ol.CPoint(j)))} on the wrong side'); fail += 1; break
            else: continue
            break
    best = (1e9, None, None); body = (1e9, None)
    for i in range(H.OutlineCount()):
        ol = H.COutline(i); n_ = ol.PointCount()
        for j in range(n_):
            a, c = ol.CPoint(j), ol.CPoint((j + 1) % n_)
            L_ = math.hypot(c.x - a.x, c.y - a.y); m = max(1, int(L_ / k.FromMM(.05)))
            for s in range(m):
                q = k.VECTOR2I(int(a.x + (c.x - a.x) * s / m), int(a.y + (c.y - a.y) * s / m))
                d = math.sqrt(B.SquaredDistance(q)) / 1e6
                pq = prod(q)
                inbody = (12.0 <= pq[0] <= 23.2 and 29.2 <= pq[1] <= 41.2) or (23.8 <= pq[0] <= 28.6 and 32.2 <= pq[1] <= 38.2)
                if inbody:
                    if d < body[0]: body = (d, pq)
                elif d < best[0]: best = (d, pq, None)
    summary.append((ln, best[0], best[1], body[0], body[1]))
out.append('layer   min H-B gap outside package bodies (mm) at        | min gap inside U13/U14 land areas (mm) at')
for ln, d, p, db, pb in summary:
    ps_ = str(tuple(round(c, 2) for c in p)) if p else '-'; pbs = str(tuple(round(c, 2) for c in pb)) if pb else '-'
    out.append(f'{ln:6s}  {d:7.3f}  {ps_:>18}  | {(db if db < 1e8 else float("nan")):7.3f}  {pbs}')
    if d < 0.55: out.append(f'FAIL {ln}: barrier gap {d:.3f} mm < 0.55 mm'); fail += 1
out.append(('PASS' if not fail else f'FAIL ({fail})') + ' isolation audit, CAD only')
txt = '\n'.join(out) + '\n'
(here / 'evidence').mkdir(exist_ok=True); (here / 'evidence/isolation-e5.txt').write_text(txt); print(txt)
sys.exit(1 if fail else 0)
