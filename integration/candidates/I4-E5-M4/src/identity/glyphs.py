#!/usr/bin/env python3
"""Glyph atlas for the Autonomous-VCI identity layer (r19). System python3 + fontTools (not KiCad python).

Reads the vendored OFL font src/identity/font/SourceSans3-wght.ttf, instantiates the requested weights and writes
src/identity/glyphs-ss3.json: per weight, per character, the advance and a list of filled polygons
{outer: [[x, y], ...], holes: [[[x, y], ...], ...]} in em units (1.0 = 1 em, y up, baseline 0).
Quadratic segments are flattened to <= 0.4 % em chord error (0.006 mm at the largest 1.5 mm em used on the board).
The KiCad step (identity-e5.py) only reads this JSON, so the board does not depend on installed fonts.
Usage: PYTHONPATH=<fonttools + skia-pathops> python3 -I src/identity/glyphs.py   (from the candidate root)
"""
import json, math, hashlib
from pathlib import Path
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from fontTools.pens.basePen import BasePen
from fontTools.ttLib.removeOverlaps import removeOverlaps  # needs skia-pathops

HERE = Path(__file__).resolve().parent
FONT = HERE / 'font/SourceSans3-wght.ttf'
CHARS = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./+:()×·,'
WEIGHTS = (600, 700)
TOL = 0.004  # em


class Flat(BasePen):
    def __init__(self, gs, upm):
        super().__init__(gs); self.c = []; self.cur = None; self.u = upm
    def _moveTo(self, p): self.cur = [self._n(p)]
    def _lineTo(self, p): self.cur.append(self._n(p))
    def _qCurveToOne(self, p1, p2):
        p0 = self.cur[-1]; a = self._n(p1); b = self._n(p2)
        L = math.dist(p0, a) + math.dist(a, b); n = max(2, int(math.ceil(math.sqrt(L / TOL) / 2)))
        for i in range(1, n + 1):
            t = i / n; mt = 1 - t
            self.cur.append((mt * mt * p0[0] + 2 * mt * t * a[0] + t * t * b[0], mt * mt * p0[1] + 2 * mt * t * a[1] + t * t * b[1]))
    def _curveToOne(self, p1, p2, p3):  # not used by TrueType, kept for completeness
        p0 = self.cur[-1]; a, b, c = self._n(p1), self._n(p2), self._n(p3)
        for i in range(1, 17):
            t = i / 16; mt = 1 - t
            self.cur.append(tuple(mt**3 * p0[k] + 3 * mt * mt * t * a[k] + 3 * mt * t * t * b[k] + t**3 * c[k] for k in (0, 1)))
    def _closePath(self):
        if self.cur and len(self.cur) > 2:
            if math.dist(self.cur[0], self.cur[-1]) < 1e-9: self.cur.pop()
            self.c.append(self.cur)
        self.cur = None
    _endPath = _closePath
    def _n(self, p): return (p[0] / self.u, p[1] / self.u)


def area(c): return sum(c[i][0] * c[i - 1][1] - c[i - 1][0] * c[i][1] for i in range(len(c))) / 2
def inside(p, c):
    x, y = p; r = False
    for i in range(len(c)):
        x1, y1 = c[i - 1]; x2, y2 = c[i]
        if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * (x2 - x1) / (y2 - y1): r = not r
    return r


out = dict(font=FONT.name, font_sha256=hashlib.sha256(FONT.read_bytes()).hexdigest(), tol_em=TOL, weights={})
for w in WEIGHTS:
    f = instantiateVariableFont(TTFont(FONT), {'wght': w}, inplace=False)
    removeOverlaps(f)  # variable instances keep overlapping contours (e.g. Q, cedilla); merge before classifying
    upm = f['head'].unitsPerEm; cmap = f.getBestCmap(); gs = f.getGlyphSet(); hm = f['hmtx']
    W = dict(cap=f['OS/2'].sCapHeight / upm, glyphs={})
    for ch in CHARS + ' ':
        g = cmap[ord(ch)]; pen = Flat(gs, upm); gs[g].draw(pen)
        # classify by containment depth (orientation-independent): even depth = filled outline, odd = hole
        depth = [sum(inside(c[0], o) for o in pen.c if o is not c) for c in pen.c]
        outers = [c for c, d in zip(pen.c, depth) if d % 2 == 0]; holes = [c for c, d in zip(pen.c, depth) if d % 2]
        polys = [dict(outer=[[round(x, 5), round(y, 5)] for x, y in o], holes=[]) for o in outers]
        for h in holes:
            host = [p for p, o in zip(polys, outers) if inside(h[0], o)]
            assert host, (w, ch)
            min(host, key=lambda p: abs(area(p['outer'])))['holes'].append([[round(x, 5), round(y, 5)] for x, y in h])
        W['glyphs'][ch] = dict(adv=hm[g][0] / upm, polys=polys)
    out['weights'][str(w)] = W
dst = HERE / 'glyphs-ss3.json'
dst.write_text(json.dumps(out, separators=(',', ':')))
print(dst, dst.stat().st_size, 'bytes', {w: len(v['glyphs']) for w, v in out['weights'].items()}, 'cap', out['weights']['600']['cap'])
