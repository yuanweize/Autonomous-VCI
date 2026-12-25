"""I4-E5 r19 identity layer: legend, ENIG mark, refdes, 3D bindings and stackup on the frozen r18 copper.
KiCad python, run from the candidate root:  KP src/identity/identity-e5.py <out dir>

Input  logs/e5-r18/i4.kicad_pcb (SHA-256 5871a0f9..., asserted). Output integration/board/i4.kicad_pcb.
Changes ONLY: F/B.Silkscreen items, one B.Mask aperture group over solid GND pour (ENIG mark), footprint
Reference visibility/position/size, 3D model bindings, and the (stackup) block (FAB-NOTES section 2 values,
black mask, white legend, ENIG). Everything that reaches copper, drill, paste, F.Mask, placement or nets is
fingerprinted before and after; any difference aborts without writing the board.
Every new legend item is checked against: mask openings + 0.15 mm (JLC legend-to-pad), courtyards and the U1
body, existing legend + 0.15 mm, board edge - 0.40 mm, mounting-hole bosses, and each other. Items that do not
fit are skipped and listed, never forced. Typography: identity tier = Source Sans 3 Semibold polygons from
glyphs-ss3.json; functional tier = KiCad stroke font 1.0 mm high x 0.8 mm wide, 0.17 mm stroke (JLC >= 1.0 / 0.153).
"""
import hashlib, json, math, re, sys
from pathlib import Path
import pcbnew as k

SRC = 'logs/e5-r18/i4.kicad_pcb'; SRC_SHA = '5871a0f9b78a256f4f65ef38fb7e49382c4a61bfd7fc2958dbde2ad20ca8f488'
DST = 'integration/board/i4.kicad_pcb'; OUT = Path(sys.argv[1]); OUT.mkdir(parents=True, exist_ok=True)
REV = 'r19'
NM = lambda v: int(round(v * 1e6)); MM = lambda v: v / 1e6
G = json.loads(Path('src/identity/glyphs-ss3.json').read_text())
LOG = []
def log(*a): s = ' '.join(str(x) for x in a); LOG.append(s); print(s)

assert hashlib.sha256(Path(SRC).read_bytes()).hexdigest() == SRC_SHA, 'r18 source board changed'
b = k.LoadBoard(SRC)

# ---------------------------------------------------------------- fingerprint of everything that is not legend
def fingerprint(bd):
    L = []
    for t in sorted(bd.GetTracks(), key=lambda t: (t.GetClass(), t.GetStart().x, t.GetStart().y, t.GetEnd().x, t.GetEnd().y, t.GetLayer())):
        if t.GetClass() == 'PCB_VIA':
            L.append(('via', t.GetPosition().x, t.GetPosition().y, t.GetDrillValue(), t.GetWidth(k.F_Cu), t.TopLayer(), t.BottomLayer(), t.GetNetname(),
                      t.GetViaType(), bool(t.IsTented(k.F_Mask)), bool(t.IsTented(k.B_Mask))))
        else:
            L.append(('trk', t.GetClass(), t.GetLayer(), t.GetStart().x, t.GetStart().y, t.GetEnd().x, t.GetEnd().y, t.GetWidth(), t.GetNetname()))
    for f in sorted(bd.GetFootprints(), key=lambda f: f.GetReference()):
        L.append(('fp', f.GetReference(), f.GetValue(), f.GetFPIDAsString(), f.GetPosition().x, f.GetPosition().y, f.GetOrientationDegrees(),
                  f.GetLayer(), f.GetAttributes(), f.IsDNP() if hasattr(f, 'IsDNP') else None))
        for p in sorted(f.Pads(), key=lambda p: (p.GetNumber(), p.GetPosition().x, p.GetPosition().y)):
            L.append(('pad', f.GetReference(), p.GetNumber(), p.GetPosition().x, p.GetPosition().y, p.GetSize().x, p.GetSize().y, p.GetShape(),
                      p.GetOrientationDegrees(), p.GetDrillSize().x, p.GetDrillSize().y, p.GetAttribute(), p.GetLayerSet().FmtHex(), p.GetNetname(),
                      p.GetLocalSolderMaskMargin(), p.GetLocalSolderPasteMargin(), p.GetRoundRectRadiusRatio()))
        for g in f.GraphicalItems():  # footprint copper/mask/paste/edge graphics (not legend/fab)
            if g.GetLayer() in (k.F_Cu, k.B_Cu, k.F_Mask, k.B_Mask, k.F_Paste, k.B_Paste, k.Edge_Cuts):
                L.append(('fpg', f.GetReference(), g.GetLayer(), g.GetClass(), str(g.GetBoundingBox().GetOrigin()), str(g.GetBoundingBox().GetSize())))
    for z in sorted(bd.Zones(), key=lambda z: (z.GetZoneName(), z.GetNetname(), z.GetBoundingBox().GetX(), z.GetBoundingBox().GetY())):
        pts = [(z.Outline().CVertex(i).x, z.Outline().CVertex(i).y) for i in range(z.Outline().TotalVertices())]
        fills = []
        for l in z.GetLayerSet().Seq():
            if z.HasFilledPolysForLayer(l):
                fp = z.GetFilledPolysList(l); fills.append((l, fp.TotalVertices(), round(fp.Area())))
        L.append(('zone', z.GetZoneName(), z.GetNetname(), z.GetIsRuleArea(), z.GetLayerSet().FmtHex(), z.GetLocalClearance(), z.GetMinThickness(),
                  z.GetPadConnection(), tuple(pts), tuple(fills)))
    for d in bd.GetDrawings():
        if d.GetLayer() in (k.F_Cu, k.B_Cu, k.In1_Cu, k.In2_Cu, k.In3_Cu, k.In4_Cu, k.F_Mask, k.F_Paste, k.B_Paste, k.Edge_Cuts):
            L.append(('drw', d.GetLayer(), d.GetClass(), str(d.GetBoundingBox().GetOrigin()), str(d.GetBoundingBox().GetSize())))
    for n in sorted(str(x) for x in bd.GetNetsByName().keys()): L.append(('net', n))
    txt = '\n'.join(repr(x) for x in L)
    return hashlib.sha256(txt.encode()).hexdigest(), txt

FP0, FPT0 = fingerprint(b)
(OUT / 'fingerprint-r18.txt').write_text(FPT0)
log('fingerprint r18', FP0[:16], 'items', FPT0.count('\n') + 1)

# ---------------------------------------------------------------- geometry helpers
def chain(pts):
    c = k.SHAPE_LINE_CHAIN()
    for x, y in pts: c.Append(NM(x), NM(y))
    c.SetClosed(True); return c

def simplify(ps):
    try: ps.Simplify()
    except TypeError: ps.Simplify(k.SHAPE_POLY_SET.PM_FAST)

def union(a, b_):
    r = k.SHAPE_POLY_SET(a); r.BooleanAdd(b_); return r

def inter_area(a, b_):
    r = k.SHAPE_POLY_SET(a); r.BooleanIntersection(b_); return r.Area() / 1e12

def item_poly(it, layer, clr=0.0):
    ps = k.SHAPE_POLY_SET(); it.TransformShapeToPolygon(ps, layer, NM(clr), NM(0.005), k.ERROR_OUTSIDE); return ps

def rect(x0, y0, x1, y1): ps = k.SHAPE_POLY_SET(); ps.AddOutline(chain([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])); return ps

def circle(cx, cy, r, n=48):
    ps = k.SHAPE_POLY_SET(); ps.AddOutline(chain([(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)])); return ps

# ---------------------------------------------------------------- obstacles per side
edge = k.SHAPE_POLY_SET(); b.GetBoardPolygonOutlines(edge, False)
allowed = k.SHAPE_POLY_SET(edge); allowed.Deflate(NM(0.40), k.CORNER_STRATEGY_ROUND_ALL_CORNERS, NM(0.005))
OB = {k.F_SilkS: k.SHAPE_POLY_SET(), k.B_SilkS: k.SHAPE_POLY_SET()}
def add_ob(layer, ps): OB[layer].Append(ps)
for f in b.GetFootprints():
    front = not f.IsFlipped()
    for p in f.Pads():
        for ml, sl in ((k.F_Mask, k.F_SilkS), (k.B_Mask, k.B_SilkS)):
            if p.IsOnLayer(ml): add_ob(sl, item_poly(p, ml, 0.15))
        if p.GetDrillSize().x > 0:  # holes on both sides
            for sl in OB: add_ob(sl, item_poly(p, k.F_Cu if p.IsOnLayer(k.F_Cu) else k.Edge_Cuts, 0.15) if p.IsOnLayer(k.F_Cu) else circle(MM(p.GetPosition().x), MM(p.GetPosition().y), MM(p.GetDrillSize().x) / 2 + 0.3))
    if front and not re.fullmatch(r'J1\d\d', f.GetReference()):  # harness lands: no body, mask + 0.15 governs
        cy = f.GetCourtyard(k.F_CrtYd)
        if cy.OutlineCount(): add_ob(k.F_SilkS, cy)
    for g in f.GraphicalItems():
        if g.GetLayer() in OB and g.GetClass() == 'PCB_SHAPE': add_ob(g.GetLayer(), item_poly(g, g.GetLayer(), 0.15))
    if f.GetReference().startswith('H'):  # M2 screw head / boss keep-out on both faces: 2.6 mm radius
        for sl in OB: add_ob(sl, circle(MM(f.GetPosition().x), MM(f.GetPosition().y), 2.6))
# U1 has no courtyard (study footprint): body 22 x 30 mm with antenna past the top edge; pad ring + 0.15
u1 = b.FindFootprintByReference('U1')
U1X0 = min(MM(p.GetBoundingBox().GetLeft()) for p in u1.Pads()); U1X1 = max(MM(p.GetBoundingBox().GetRight()) for p in u1.Pads())
U1Y1 = max(MM(p.GetBoundingBox().GetBottom()) for p in u1.Pads())
add_ob(k.F_SilkS, rect(U1X0 - .15, 40, U1X1 + .15, U1Y1 + .15)); log('U1 keep-out x', U1X0, U1X1, 'bottom', U1Y1)
BARRIERS = [z for z in b.Zones() if z.GetIsRuleArea() and z.GetZoneName().startswith('BARRIER')]
for l in OB: simplify(OB[l])
OB_DASH = {l: k.SHAPE_POLY_SET(OB[l]) for l in OB}  # everything except the barrier itself: the dashes live in it
for z in BARRIERS:
    if z.IsOnLayer(k.F_Cu): add_ob(k.F_SilkS, z.Outline()); add_ob(k.B_SilkS, z.Outline())
for l in OB: simplify(OB[l])
PLACED = {k.F_SilkS: k.SHAPE_POLY_SET(), k.B_SilkS: k.SHAPE_POLY_SET()}
SKIP = []

def fits(ps, layer, gap=0.20):
    probe = k.SHAPE_POLY_SET(ps); probe.Inflate(NM(gap / 2), k.CORNER_STRATEGY_ROUND_ALL_CORNERS, NM(0.005))
    out = k.SHAPE_POLY_SET(ps); out.BooleanSubtract(allowed)
    if out.Area() > 1e-6 * 1e12: return 'edge'
    if inter_area(ps, OB[layer]) > 1e-6: return 'obstacle'
    if inter_area(probe, PLACED[layer]) > 1e-6: return 'legend'
    return None

def commit(ps, layer, gap=0.20):
    p = k.SHAPE_POLY_SET(ps); p.Inflate(NM(gap / 2), k.CORNER_STRATEGY_ROUND_ALL_CORNERS, NM(0.005)); PLACED[layer].Append(p); simplify(PLACED[layer])

# ---------------------------------------------------------------- functional tier: stroke text
def stroke_text(s, x, y, layer, h='C', v='C', rot=0, size=(0.8, 1.0), th=0.17):
    t = k.PCB_TEXT(b); t.SetText(s); t.SetLayer(layer); t.SetTextSize(k.VECTOR2I(NM(size[0]), NM(size[1]))); t.SetTextThickness(NM(th))
    t.SetHorizJustify({'L': k.GR_TEXT_H_ALIGN_LEFT, 'C': k.GR_TEXT_H_ALIGN_CENTER, 'R': k.GR_TEXT_H_ALIGN_RIGHT}[h])
    t.SetVertJustify({'T': k.GR_TEXT_V_ALIGN_TOP, 'C': k.GR_TEXT_V_ALIGN_CENTER, 'B': k.GR_TEXT_V_ALIGN_BOTTOM}[v])
    t.SetMirrored(layer == k.B_SilkS); t.SetTextAngleDegrees(rot); t.SetPosition(k.VECTOR2I(NM(x), NM(y)))
    return t

def place_text(s, x, y, layer, why, alts=(), **kw):
    """alts: further (text, x, y, h) candidates tried in order if the first does not fit."""
    r = None
    for s_, x_, y_, h_ in [(s, x, y, kw.pop('h', 'C'))] + list(alts):
        t = stroke_text(s_, x_, y_, layer, h=h_, **kw); ps = item_poly(t, layer); r = fits(ps, layer)
        if r is None:
            b.Add(t); commit(ps, layer); log('text', 'F' if layer == k.F_SilkS else 'B', f'{s_!r}', round(x_, 2), round(y_, 2), h_, why); return True
    bb = ps.BBox(); SKIP.append((why, s, round(x, 2), round(y, 2), r + f' bbox {MM(bb.GetLeft()):.2f},{MM(bb.GetTop()):.2f}..{MM(bb.GetRight()):.2f},{MM(bb.GetBottom()):.2f}')); return False

# ---------------------------------------------------------------- identity tier: glyph polygons
def layout(s, weight=600, cap=1.0, track=0.06):
    W = G['weights'][str(weight)]; em = cap / W['cap']; x = 0.0; polys = []
    for i, ch in enumerate(s):
        g = W['glyphs'][ch]
        for p in g['polys']: polys.append(([(x + px * em, py * em) for px, py in p['outer']], [[(x + px * em, py * em) for px, py in h] for h in p['holes']]))
        x += g['adv'] * em + (track * em if i < len(s) - 1 else 0)
    return polys, x

def to_board(polys, ox, oy, layer, align='L', width=0.0):
    """ox, oy = anchor on the board; text reads left->right as seen from that layer's side (mirrored on B)."""
    dx = {'L': 0, 'C': -width / 2, 'R': -width}[align]; m = -1 if layer in (k.B_SilkS, k.B_Mask) else 1
    out = []
    for o, hs in polys:
        ps = k.SHAPE_POLY_SET(); ps.AddOutline(chain([(ox + m * (x + dx), oy - y) for x, y in o]))
        for h in hs: ps.AddHole(chain([(ox + m * (x + dx), oy - y) for x, y in h]), 0)
        simplify(ps); out.append(ps)
    return out

def add_polys(pss, layer, why, gap=0.20, check=True):
    allp = k.SHAPE_POLY_SET()
    for ps in pss: allp.Append(ps)
    simplify(allp)
    if check:
        r = fits(allp, layer, gap)
        if r: SKIP.append((why, '', 0, 0, r)); log('SKIP', why, r); return False
    for ps in pss:
        f = k.SHAPE_POLY_SET(ps); f.Fracture()
        for i in range(f.OutlineCount()):
            one = k.SHAPE_POLY_SET(); one.AddOutline(f.Outline(i))
            sh = k.PCB_SHAPE(b, k.SHAPE_T_POLY); sh.SetPolyShape(one); sh.SetFilled(True); sh.SetWidth(0); sh.SetLayer(layer); b.Add(sh)
    if layer in PLACED: commit(allp, layer, gap)
    bb = allp.BBox(); log('poly', why, 'bbox', round(MM(bb.GetLeft()), 2), round(MM(bb.GetTop()), 2), round(MM(bb.GetRight()), 2), round(MM(bb.GetBottom()), 2))
    return True

def wordmark(s, ox, oy, layer, why, align='L', weight=600, cap=1.0, track=0.06):
    polys, w = layout(s, weight, cap, track)
    return add_polys(to_board(polys, ox, oy, layer, align, w), layer, why), w

# ---------------------------------------------------------------- the mark: board silhouette + differential pair + via
SIL = [(10, 0), (50, 0), (55, 5.2), (60, 18.2), (60, 68.2), (56, 72.2), (4, 72.2), (0, 68.2), (0, 18.2), (5, 5.2)]  # Edge.Cuts, USB notch omitted

def _off(path, d):
    """Offset a 3-point polyline (left foot, apex, right foot) by d towards its inside (miter at the apex)."""
    (ax, ay), (px, py), (bx, by) = path
    def shift(p0, p1, sgn):
        dx, dy = p1[0] - p0[0], p1[1] - p0[1]; L = math.hypot(dx, dy); nx, ny = -dy / L * sgn, dx / L * sgn
        return (p0[0] + nx * d, p0[1] + ny * d), (p1[0] + nx * d, p1[1] + ny * d)
    l0, l1 = shift((ax, ay), (px, py), 1); r0, r1 = shift((px, py), (bx, by), 1)
    def isect(p1, p2, p3, p4):
        x1, y1 = p1; x2, y2 = p2; x3, y3 = p3; x4, y4 = p4; den = (x1 - x2) * (y3 - y4) - (y1 - y2) * (x3 - x4)
        t = ((x1 - x3) * (y3 - y4) - (y1 - y3) * (x3 - x4)) / den; return (x1 + t * (x2 - x1), y1 + t * (y2 - y1))
    apex = isect(l0, l1, r0, r1)
    # feet stay on the bottom line y = ay
    foot = lambda q0, q1: (q0[0] + (ay - q0[1]) * (q1[0] - q0[0]) / (q1[1] - q0[1]), ay)
    return [foot(l0, l1), apex, foot(r1, r0)]

def _pseg(p, a, c):
    vx, vy = c[0] - a[0], c[1] - a[1]; t = max(0, min(1, ((p[0] - a[0]) * vx + (p[1] - a[1]) * vy) / (vx * vx + vy * vy)))
    return math.hypot(p[0] - a[0] - t * vx, p[1] - a[1] - t * vy)

def mark_shapes(H, w, gap, ring, dot):
    """The mark, local mm (x right, y down), height H: the board's own silhouette as a ring; inside it a
    differential pair rising from the bottom edge (where the DLC lands are) to a common apex - an 'A' -
    with one via as its crossbar. Returns (polygons, width, height, minimum dam)."""
    s = H / 72.2; P = lambda x, y: (x * s, y * s)
    out = k.SHAPE_POLY_SET(); out.AddOutline(chain([P(*q) for q in SIL]))
    inner = k.SHAPE_POLY_SET(out); inner.Deflate(NM(ring), k.CORNER_STRATEGY_ROUND_ALL_CORNERS, NM(0.002))
    ring_ps = k.SHAPE_POLY_SET(out); ring_ps.BooleanSubtract(inner)
    d = (w + gap) / s
    outer = [(6.0, 72.2), (30.0, 14.0), (54.0, 72.2)]
    innerp = _off(outer, d)
    legs = k.SHAPE_POLY_SET()
    for path in (outer, innerp):
        for (x0, y0), (x1, y1) in zip(path, path[1:]):
            seg = k.PCB_SHAPE(b, k.SHAPE_T_SEGMENT); seg.SetStart(k.VECTOR2I(*[NM(v) for v in P(x0, y0)])); seg.SetEnd(k.VECTOR2I(*[NM(v) for v in P(x1, y1)]))
            seg.SetWidth(NM(w)); legs.Append(item_poly(seg, k.F_SilkS))
    simplify(legs); legs.BooleanIntersection(k.SHAPE_POLY_SET(out))
    cy_ = 56.0  # crossbar height of the A (silhouette units)
    dot_c = (30 * s, cy_ * s); dot_ps = circle(dot_c[0], dot_c[1], dot)
    allm = union(union(ring_ps, legs), dot_ps); simplify(allm)
    ip = [P(*q) for q in innerp]
    dam = min(_pseg(dot_c, ip[0], ip[1]), _pseg(dot_c, ip[1], ip[2])) - w / 2 - dot
    return allm, 60 * s, H, dam

def place_mark(x0, y0, H, layer, why, w, gap, ring, dot, check=True):
    m, W, Hh, dam = mark_shapes(H, w, gap, ring, dot)
    mir = layer in (k.B_SilkS, k.B_Mask)
    f = k.SHAPE_POLY_SET(m); f.Fracture(); pss = []
    for i in range(f.OutlineCount()):
        o = f.Outline(i); pts = [(MM(o.CPoint(j).x), MM(o.CPoint(j).y)) for j in range(o.PointCount())]
        pss.append(k.SHAPE_POLY_SET()); pss[-1].AddOutline(chain([((x0 + W - x) if mir else (x0 + x), y0 + y) for x, y in pts]))
    log('mark', why, f'H {H} W {W:.2f} track {w} gap {gap} ring {ring} dot r {dot} dam {dam:.3f}')
    assert dam >= 0.15 and gap >= 0.15 and w >= 0.153 and ring >= 0.153, 'mark below process minimum'
    return add_polys(pss, layer, why, check=check), W

# ================================================================= 1. 3D bindings (no fab effect)
def model(path, show=True, off=(0, 0, 0)):
    m = k.FP_3DMODEL(); m.m_Filename = path; m.m_Offset = k.VECTOR3D(*off); m.m_Scale = k.VECTOR3D(1, 1, 1); m.m_Rotation = k.VECTOR3D(0, 0, 0); m.m_Show = show; return m
BIND = {'U13': 'ISOUSB211_DP28_r19.wrl', 'U14': 'UCC33420_RAQ12_r19.wrl', 'U12': 'TPS2121_RUX12_r19.wrl', 'F2': 'MF-MSMF075_1812_r19.wrl', 'T1': 'PT61017PEL_E3.step'}
for ref, fn in BIND.items():
    f = b.FindFootprintByReference(ref); f.Models().clear(); f.Models().push_back(model('${KIPRJMOD}/I4.3dshapes/' + fn)); log('model', ref, fn)
u1.Models().clear(); u1.Models().push_back(model('${KIPRJMOD}/I4.3dshapes/S31_WROOM3_envelope_E3.step', True, (-11, -12, 0)))
log('model U1 S31_WROOM3_envelope_E3.step shown (own envelope; vendor model only on the private render copy)')
for f in b.GetFootprints():
    if f.GetReference().startswith('J1') and f.GetReference() != 'J1':
        f.Models().clear()  # harness solder lands: bare pads until the 13-core tail is soldered (stock model path does not exist)
log('model J101..J116 cleared (bare harness lands)')

# ================================================================= 2. front: functional tier
F, B = k.F_SilkS, k.B_SilkS
REFS = ['U1', 'U2', 'U3', 'U4', 'U5', 'U6', 'U7', 'U8', 'U9', 'U10', 'U11', 'U12', 'U13', 'U14', 'J1', 'T1', 'Y1', 'L1', 'L2',
        'F1', 'F2', 'D1', 'D2', 'D5', 'D6', 'D7', 'D8', 'D30', 'D31', 'Q30', 'Q31']
def place_ref(ref):
    f = b.FindFootprintByReference(ref)
    if f is None: return
    cy = f.GetCourtyard(k.F_CrtYd); bb = cy.BBox() if cy.OutlineCount() else f.GetBoundingBox(False)
    x0, y0, x1, y1 = MM(bb.GetLeft()), MM(bb.GetTop()), MM(bb.GetRight()), MM(bb.GetBottom()); cx, cyy = (x0 + x1) / 2, (y0 + y1) / 2
    if ref == 'U1':  # module: bottom-left, just under the castellation row
        cands = [(U1X0, U1Y1 + 0.35 + 0.5, 'L', 0)]
    else:  # rings around the courtyard, nearest first; horizontal before vertical
        cands = []
        for dist in (0.12, 0.35, 0.6, 0.9, 1.3, 1.8):
            for t in [i / 8 for i in range(9)]:
                xx = x0 + (x1 - x0) * t
                cands += [(xx, y0 - dist - 0.5, 'C', 0), (xx, y1 + dist + 0.5, 'C', 0)]
                yy = y0 + (y1 - y0) * t
                cands += [(x0 - dist, yy, 'R', 0), (x1 + dist, yy, 'L', 0)]
            for t in [i / 4 for i in range(5)]:
                yy = y0 + (y1 - y0) * t
                cands += [(x0 - dist - 0.5, yy, 'C', 90), (x1 + dist + 0.5, yy, 'C', 90)]
        cands.sort(key=lambda c: (abs(c[3]) > 0, 0))  # stable: keeps distance order, horizontal first per ring
        cands = sorted(cands, key=lambda c: (round(max(x0 - c[0], c[0] - x1, y0 - c[1], c[1] - y1, 0), 1), c[3] != 0))
    def dbox(px, py, bx):  # distance from a point to a box
        return math.hypot(max(bx[0] - px, 0, px - bx[2]), max(bx[1] - py, 0, py - bx[3]))
    fr = f.Reference()
    for x, y, h, rot in cands:
        t = stroke_text(ref, x, y, F, h=h, rot=rot); ps = item_poly(t, F)
        tb = ps.BBox(); c = (MM(tb.GetCenter().x), MM(tb.GetCenter().y))
        own = dbox(*c, (x0, y0, x1, y1)); other = min([dbox(*c, o) for r_, o in BOXES.items() if r_ != ref] or [99])
        if ref != 'U1' and own >= other: continue  # label must read as belonging to its own part
        if fits(ps, F) is None:
            fr.SetLayer(F); fr.SetVisible(True); fr.SetTextSize(k.VECTOR2I(NM(0.8), NM(1.0))); fr.SetTextThickness(NM(0.17))
            fr.SetKeepUpright(False); fr.SetHorizJustify(t.GetHorizJustify()); fr.SetVertJustify(k.GR_TEXT_V_ALIGN_CENTER)
            fr.SetTextAngleDegrees(rot); fr.SetPosition(k.VECTOR2I(NM(x), NM(y)))
            commit(item_poly(fr, F), F); log('ref', ref, round(x, 2), round(y, 2), h, rot); return
    SKIP.append(('refdes', ref, 0, 0, 'no candidate fits'))
BOXES = {}
for f_ in b.GetFootprints():
    cy_ = f_.GetCourtyard(k.F_CrtYd)
    if cy_.OutlineCount() and not re.fullmatch(r'J1\d\d', f_.GetReference()):
        bb_ = cy_.BBox(); BOXES[f_.GetReference()] = (MM(bb_.GetLeft()), MM(bb_.GetTop()), MM(bb_.GetRight()), MM(bb_.GetBottom()))
REF_PASS = REFS

# LEDs D12 (y 82.5, MCU status IO44), D11 (85.5, VDD33), D10 (88.5, CAR5)
for ref, lab in (('D12', 'SYS'), ('D11', '3V3'), ('D10', '5V')):  # STAT is 0.2 mm too long (R40 courtyard)
    p = b.FindFootprintByReference(ref).GetPosition(); place_text(lab, 84.95, MM(p.y), F, 'LED ' + ref, h='L', size=(0.75, 1.0))
# test points
for ref, lab in (('TP1', 'B61'), ('TP2', 'B60'), ('TP3', 'RX'), ('TP4', 'TX'), ('TP5', 'GND')):
    p = b.FindFootprintByReference(ref).GetPosition()
    place_text(lab, MM(p.x) + 0.62, MM(p.y), F, ref, h='L', alts=[(lab, MM(p.x) - 0.62, MM(p.y), 'R'), (lab, MM(p.x) - 0.62, MM(p.y) - 0.15, 'R')], size=(0.7, 1.0))
place_text('EN', 83.0, 52.55, F, 'TP6'); place_text('3V3', 83.4, 57.05, F, 'TP7')
place_text('JTAG', 108.25, 73.65, F, 'TP8/TP9 USB Serial/JTAG', h='R')
place_text('+', 111.55, 73.65, F, 'TP9 is D+ (TP8 D-)', size=(0.7, 1.0))
# DLC lands (front): row ends only
for ref, lab, dx in (('J101', '1', -1.75), ('J109', '9', -1.75)):  # row starts only; full numbering on the bottom
    p = b.FindFootprintByReference(ref).GetPosition(); place_text(lab, MM(p.x) + dx, MM(p.y), F, 'DLC ' + ref)
for r in REF_PASS: place_ref(r)

# ================================================================= 3. isolation barrier (both faces): dashed centre line
def barrier_dashes(layer):
    n = 0
    for z in BARRIERS:
        if not z.IsOnLayer(k.F_Cu): continue
        bb = z.Outline().BBox(); x0, y0, x1, y1 = MM(bb.GetLeft()), MM(bb.GetTop()), MM(bb.GetRight()), MM(bb.GetBottom())
        horiz = (x1 - x0) > (y1 - y0); L = (x1 - x0) if horiz else (y1 - y0); c = (y0 + y1) / 2 if horiz else (x0 + x1) / 2
        t = 0.0
        while t + 0.6 <= L + 1e-6:
            a, e = t, t + 0.6
            p0 = (x0 + a, c) if horiz else (c, y0 + a); p1 = (x0 + e, c) if horiz else (c, y0 + e)
            seg = k.PCB_SHAPE(b, k.SHAPE_T_SEGMENT); seg.SetStart(k.VECTOR2I(NM(p0[0]), NM(p0[1]))); seg.SetEnd(k.VECTOR2I(NM(p1[0]), NM(p1[1])))
            seg.SetWidth(NM(0.16)); seg.SetLayer(layer); ps = item_poly(seg, layer)
            ob = OB_DASH[layer]
            out = k.SHAPE_POLY_SET(ps); out.BooleanSubtract(allowed)
            if inter_area(ps, ob) < 1e-6 and out.Area() < 1 and inter_area(ps, PLACED[layer]) < 1e-6:
                b.Add(seg); n += 1
            t += 1.0
    log('barrier dashes', 'F' if layer == F else 'B', n)
barrier_dashes(F); barrier_dashes(B)

# ================================================================= 4. front identity strip under the module (x 86..108, y 74.3..79)
mk_ok, mw = place_mark(87.3, 75.15, 3.4, F, 'front mark (legend)', w=0.16, gap=0.20, ring=0.16, dot=0.16)
polys, ww = layout('AUTONOMOUS-VCI', 600, 1.20, 0.07)
x_wm = 87.3 + mw + 0.9
add_polys(to_board(polys, x_wm, 76.75, F, 'L', ww), F, 'front wordmark')
log('front wordmark width', round(ww, 2), 'ends at x', round(x_wm + ww, 2))
place_text(f'I4-E5 {REV.upper()}', x_wm, 78.05, F, 'front revision', h='L', v='C')

# ================================================================= 5. bottom = identity face (viewer frame: u = 130 - x, v = y - 47.8)
U = lambda u: 130.0 - u; V = lambda v: 47.8 + v
# 5a ENIG mark: B.Mask aperture over solid GND pour (window from src/identity clean-window search, x 102..109, y 50.5..56.5)
GND_WIN = (102.0, 50.5, 109.0, 56.5)
gm, gW = place_mark(GND_WIN[0] + (7 - 5.4 * 60 / 72.2) / 2, 50.8, 5.4, k.B_Mask, 'ENIG mark (B.Mask aperture)', w=0.30, gap=0.30, ring=0.32, dot=0.25, check=False)
# keep legend off the gold, and prove the aperture only exposes GND pour
gmask = k.SHAPE_POLY_SET()
for d in b.GetDrawings():
    if d.GetLayer() == k.B_Mask: gmask.Append(item_poly(d, k.B_Mask))
simplify(gmask); add_ob(B, (lambda p: (p.Inflate(NM(0.25), k.CORNER_STRATEGY_ROUND_ALL_CORNERS, NM(0.005)), p)[1])(k.SHAPE_POLY_SET(gmask))); simplify(OB[B])
gnd = k.SHAPE_POLY_SET()
for z in b.Zones():
    if z.IsOnLayer(k.B_Cu) and not z.GetIsRuleArea() and z.GetNetname() == '/GND': gnd.Append(z.GetFilledPolysList(k.B_Cu))
simplify(gnd)
outside = k.SHAPE_POLY_SET(gmask); outside.BooleanSubtract(gnd)
foreign = k.SHAPE_POLY_SET()
for t in b.GetTracks():
    if t.IsOnLayer(k.B_Cu): foreign.Append(item_poly(t, k.B_Cu, 0.20))
for f in b.GetFootprints():
    for p in f.Pads():
        if p.IsOnLayer(k.B_Cu) or p.GetDrillSize().x > 0: foreign.Append(item_poly(p, k.B_Cu, 0.20))
simplify(foreign)
gold_area = gmask.Area() / 1e12; off_gnd = outside.Area() / 1e12; hit = inter_area(gmask, foreign)
log(f'ENIG mark area {gold_area:.3f} mm2; outside GND fill {off_gnd:.6f} mm2; within 0.20 mm of a track/via/pad {hit:.6f} mm2')
assert off_gnd < 1e-4 and hit < 1e-6, 'ENIG mark is not fully on clean GND pour'

# 5b wordmark + descriptor, centred on the board
CX = 100.0
wordmark('AUTONOMOUS-VCI', CX, V(13.3), B, 'bottom wordmark', align='C', weight=600, cap=1.9, track=0.08)
wordmark('VEHICLE COMMUNICATION INTERFACE', CX, V(16.2), B, 'bottom descriptor', align='C', weight=600, cap=1.0, track=0.16)
# 5c engineering block (viewer left), left-aligned at u 7
ux = U(7.5)
wordmark(f'I4-E5 {REV.upper()}', ux, V(44.0), B, 'bottom revision', weight=700, cap=1.5, track=0.06)
wordmark('2 × CAN FD · K-LINE · 100BASE-TX', ux, V(46.6), B, 'bottom spec 1', weight=600, cap=1.0, track=0.08)
wordmark('ISOLATED USB-C · ESP32-S31', ux, V(48.6), B, 'bottom spec 2', weight=600, cap=1.0, track=0.08)
wordmark('ENGINEERING SAMPLE', ux, V(51.2), B, 'bottom status', weight=600, cap=1.0, track=0.16)
# 5d serial / QC fields (viewer right), outlined boxes for hand marking
def box(x0, y0, x1, y1, layer, why):
    pts = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]; segs = []
    allp = k.SHAPE_POLY_SET()
    for p0, p1 in zip(pts, pts[1:] + pts[:1]):
        s_ = k.PCB_SHAPE(b, k.SHAPE_T_SEGMENT); s_.SetStart(k.VECTOR2I(NM(p0[0]), NM(p0[1]))); s_.SetEnd(k.VECTOR2I(NM(p1[0]), NM(p1[1])))
        s_.SetWidth(NM(0.16)); s_.SetLayer(layer); segs.append(s_); allp.Append(item_poly(s_, layer))
    simplify(allp); r = fits(allp, layer)
    if r: SKIP.append((why, '', x0, y0, r)); log('SKIP', why, r); return False
    for s_ in segs: b.Add(s_)
    commit(allp, layer); log('box', why, x0, y0, x1, y1); return True
# viewer u 36..52 -> board x 94..78
wordmark('S/N', U(36.0), V(42.6), B, 'S/N label', weight=600, cap=1.0, track=0.08)
box(U(52.0), V(43.4), U(36.0), V(47.6), B, 'S/N field')
wordmark('QC', U(36.0), V(49.4), B, 'QC label', weight=600, cap=1.0, track=0.08)
box(U(44.0), V(50.2), U(36.0), V(53.6), B, 'QC field')
wordmark('DESIGNED BY WEIZE YUAN · 2026', CX, V(57.4), B, 'engineer mark', align='C', weight=600, cap=1.0, track=0.10)
# 5e DLC map and land numbers (bottom shows every land)
wordmark('DLC  1 KEY · 2/10 CAN-B · 3/11 ETH RX · 4 CHASSIS · 5 SIG GND', CX, V(61.5), B, 'DLC map 1', align='C', weight=600, cap=1.0, track=0.05)
wordmark('6/14 CAN-A · 7 K · 8 ACT · 12/13 ETH TX · 16 BAT · 9/15 NC', CX, V(63.5), B, 'DLC map 2', align='C', weight=600, cap=1.0, track=0.05)
for i in range(1, 17):
    f = b.FindFootprintByReference(f'J{100 + i}'); p = f.GetPosition(); x, y = MM(p.x), MM(p.y)
    if i <= 8:  # lower row: beside the land on the viewer's left (board +x), 0.2 mm to its own mask, 1.4 mm to the next
        place_text(str(i), x + 1.75, y, B, f'DLC land {i} (bottom)')
    else:       # upper row: above the land (rows are 1.3 mm apart, too close for 1.0 mm text between them)
        place_text(str(i), x, y - 1.08 - 0.15 - 0.2 - 0.5, B, f'DLC land {i} (bottom)')
# 5f USB island
wordmark('USB-C', U(9.2), V(19.6), B, 'USB label', weight=600, cap=1.0, track=0.08)
wordmark('ISOLATED', U(9.2), V(21.6), B, 'ISO label', weight=600, cap=1.0, track=0.08)

# ================================================================= report + write
log('SKIPPED', len(SKIP)); [log('  skip', *s) for s in SKIP]
FP1, FPT1 = fingerprint(b)
(OUT / 'fingerprint-r19.txt').write_text(FPT1)
assert FP1 == FP0, 'non-legend data changed: see fingerprint-r18.txt / fingerprint-r19.txt'
b.Save(DST)
# stackup (FAB-NOTES section 2): KiCad python cannot build one reliably, so the block is inserted into the saved file
STACK = '''	(stackup
		(layer "F.SilkS" (type "Top Silk Screen") (color "White"))
		(layer "F.Paste" (type "Top Solder Paste"))
		(layer "F.Mask" (type "Top Solder Mask") (color "Black") (thickness 0.01))
		(layer "F.Cu" (type "copper") (thickness 0.035))
		(layer "dielectric 1" (type "prepreg") (thickness 0.11) (material "FR4") (epsilon_r 4.2) (loss_tangent 0.02))
		(layer "In1.Cu" (type "copper") (thickness 0.0175))
		(layer "dielectric 2" (type "core") (thickness 0.25) (material "FR4") (epsilon_r 4.2) (loss_tangent 0.02))
		(layer "In2.Cu" (type "copper") (thickness 0.0175))
		(layer "dielectric 3" (type "prepreg") (thickness 0.71) (material "FR4") (epsilon_r 4.2) (loss_tangent 0.02))
		(layer "In3.Cu" (type "copper") (thickness 0.0175))
		(layer "dielectric 4" (type "core") (thickness 0.25) (material "FR4") (epsilon_r 4.2) (loss_tangent 0.02))
		(layer "In4.Cu" (type "copper") (thickness 0.0175))
		(layer "dielectric 5" (type "prepreg") (thickness 0.11) (material "FR4") (epsilon_r 4.2) (loss_tangent 0.02))
		(layer "B.Cu" (type "copper") (thickness 0.035))
		(layer "B.Mask" (type "Bottom Solder Mask") (color "Black") (thickness 0.01))
		(layer "B.Paste" (type "Bottom Solder Paste"))
		(layer "B.SilkS" (type "Bottom Silk Screen") (color "White"))
		(copper_finish "ENIG")
		(dielectric_constraints no)
	)
'''
txt = Path(DST).read_text()
assert '(stackup' not in txt
txt = txt.replace('\t(setup\n', '\t(setup\n' + STACK.replace('\n\t', '\n\t\t').replace('\t(stackup', '\t\t(stackup', 1), 1)
Path(DST).write_text(txt)
b2 = k.LoadBoard(DST)
FP2, _ = fingerprint(b2)
assert FP2 == FP0, 'fingerprint changed after stackup insertion'
log('stackup block present', '(copper_finish "ENIG")' in Path(DST).read_text(), 'board thickness', MM(b2.GetDesignSettings().GetBoardThickness()))
k.SaveBoard(DST, b2)  # normalise formatting through KiCad once
b3 = k.LoadBoard(DST); assert fingerprint(b3)[0] == FP0
# project rules: legend minimums enforced by DRC (were 0.8 mm / 0.08 mm)
pro = Path('integration/board/i4.kicad_pro'); pj = json.loads(pro.read_text())
pj['board']['design_settings']['rules']['min_text_height'] = 1.0; pj['board']['design_settings']['rules']['min_text_thickness'] = 0.15
pro.write_text(json.dumps(pj, indent=2) + '\n')
(OUT / 'identity.log').write_text('\n'.join(LOG) + '\n')
log('wrote', DST, hashlib.sha256(Path(DST).read_bytes()).hexdigest(), 'fingerprint', FP0[:16], 'unchanged')
