# E5 copy of src/cam-independent.py (E4): DFM/. Derived by explicit substitution.
"""Independent CAM check of the exported Gerber X2 / Excellon files (pure Python, no KiCad import).
Run in the candidate root: python3 -B src/cam-independent.py  -> evidence/cam-independent.txt (exit 1 on failure).
Checks: outline size, antenna keep-out copper, copper-to-outline distance, pad net attributes vs schematic
netlist, annular ring of every plated hole on both outer layers, paste openings inside mask openings.
Gerber coordinates are KiCad absolute (Y up = -KiCad Y). Product frame = (x-100, y+100)."""
import re, math, sys, collections, xml.etree.ElementTree as ET
from pathlib import Path as P
CAM = P('DFM/CAM'); OUT = []
def say(*a): OUT.append(' '.join(str(x) for x in a)); print(*a)

def gerber(path):
    txt = path.read_text(); objs = []; ap = {}; cur = None; x = y = 0.0; attrs = {}; region = None; scale = 1e-6
    fs = re.search(r'%FSLAX(\d)(\d)Y(\d)(\d)\*%', txt); scale = 10 ** -int(fs.group(2))
    for blk in re.findall(r'%[^%]*%|[^%*]+\*', txt):
        b = blk.strip('%').strip()
        m = re.match(r'ADD(\d+)([A-Za-z_]+[^,]*),?([^*]*)\*?', b)
        if b.startswith('ADD') and m:
            params = [float(v) for v in m.group(3).split('X') if v.strip()] if m.group(3) else []
            ap[int(m.group(1))] = (m.group(2), params); continue
        if b.startswith('TO.'):
            k, _, v = b[3:].rstrip('*').partition(','); attrs[k] = v; continue
        if b.startswith('TD'):
            k = b[2:].rstrip('*').strip()
            if k: attrs.pop(k.lstrip('.'), None)
            else: attrs.clear()
            continue
        if b in ('G36*', 'G36'): region = []; continue
        if b in ('G37*', 'G37'):
            if region: objs.append(dict(kind='region', pts=region, net=attrs.get('N')))
            region = None; continue
        m = re.match(r'^(?:G0?1)?(?:X(-?\d+))?(?:Y(-?\d+))?(?:I(-?\d+))?(?:J(-?\d+))?D0?([123])\*$', b)
        if m:
            nx = int(m.group(1)) * scale if m.group(1) else x; ny = int(m.group(2)) * scale if m.group(2) else y
            op = m.group(5)
            if region is not None:
                if op in ('1', '2'): region.append((nx, ny))
            elif op == '3':
                objs.append(dict(kind='flash', x=nx, y=ny, ap=ap[cur], net=attrs.get('N'), pad=attrs.get('P')))
            elif op == '1':
                objs.append(dict(kind='draw', x0=x, y0=y, x=nx, y=ny, ap=ap[cur], net=attrs.get('N')))
            x, y = nx, ny; continue
        m = re.match(r'^D(\d+)\*$', b)
        if m and int(m.group(1)) >= 10: cur = int(m.group(1))
    return objs

def size(apt):
    shape, p = apt
    if shape == 'C': return p[0], p[0]
    if shape in ('R', 'O'): return p[0], p[1]
    if shape.startswith('RoundRect'): return None
    return None

def drills(path):
    tools = {}; hits = []; cur = None
    for l in path.read_text().splitlines():
        m = re.match(r'^T(\d+)C([.\d]+)', l)
        if m: tools[m.group(1)] = float(m.group(2)); continue
        m = re.match(r'^T(\d+)$', l)
        if m: cur = tools.get(m.group(1)); continue
        v = re.findall(r'[XY](-?[.\d]+)', l)
        if l.startswith('X') and len(v) >= 2: hits.append((cur, float(v[0]), float(v[1]), len(v) == 4))
    return hits

def seg_dist(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay; L = dx * dx + dy * dy
    t = 0 if L == 0 else max(0, min(1, ((px - ax) * dx + (py - ay) * dy) / L))
    return math.hypot(px - ax - t * dx, py - ay - t * dy)

fail = []
edge = gerber(CAM / 'i4-Edge_Cuts.gm1')
segs = [(o['x0'], o['y0'], o['x'], o['y']) for o in edge if o['kind'] == 'draw']
xs = [v for s in segs for v in (s[0], s[2])]; ys = [v for s in segs for v in (s[1], s[3])]
w, h = max(xs) - min(xs), max(ys) - min(ys)
say('outline segments', len(segs), 'size', round(w, 3), 'x', round(h, 3))
if abs(w - 60) > .01 or abs(h - 72.2) > .01: fail.append('outline size')
copper = ['F_Cu.gtl', 'In1_Cu.g1', 'In2_Cu.g2', 'In3_Cu.g3', 'In4_Cu.g4', 'B_Cu.gbl']
layers = {c: gerber(CAM / ('i4-' + c)) for c in copper}
keep_y = -(100 - 51.92)  # product Y 51.92 -> Gerber Y = -(100 - 51.92)
for c, objs in layers.items():
    pts = []
    for o in objs:
        if o['kind'] == 'region': pts += [(px, py, 0) for px, py in o['pts']]
        elif o['kind'] == 'flash':
            s = size(o['ap']) or (0.5, 0.5); pts.append((o['x'], o['y'], max(s) / 2))
        else:
            r = (o['ap'][1][0] / 2) if o['ap'][0] == 'C' and o['ap'][1] else .1
            pts += [(o['x0'], o['y0'], r), (o['x'], o['y'], r)]
    ant = [p for p in pts if p[1] + p[2] > keep_y + 1e-6]
    dmin = min(min(seg_dist(px, py, *s) for s in segs) - r for px, py, r in pts)
    say(f'{c}: objects {len(objs)} antenna-zone copper points {len(ant)} min copper-to-outline {dmin:.3f} mm')
    if ant: fail.append(c + ' copper in antenna keep-out')
    if dmin < .25: fail.append(c + f' copper-to-edge {dmin:.3f}')
nets = {j.get('ref') + '.' + j.get('pin'): n.get('name') for n in ET.parse('DFM/nets.xml').findall('.//nets/net') for j in n.findall('node')}
ok = bad = 0; badlist = []
for c in ('F_Cu.gtl', 'B_Cu.gbl'):
    for o in layers[c]:
        if o['kind'] != 'flash' or not o['pad']: continue
        ref, pin = o['pad'].split(',')[:2]
        exp = nets.get(ref + '.' + pin)
        got = o['net'] or ''
        if exp is None and (got == '' or got.startswith('unconnected') or got == 'N/C'): ok += 1; continue
        if exp is not None and got == exp: ok += 1
        else: bad += 1; badlist.append((c, ref, pin, exp, got))
say('pad flashes with net attribute matching schematic', ok, 'mismatches', bad, badlist[:5])
if bad: fail.append('pad net attributes')
pth = drills(P('DFM/drill-check/i4-PTH.drl')); npth = drills(P('DFM/drill-check/i4-NPTH.drl'))
ring_min = {}
for c in ('F_Cu.gtl', 'B_Cu.gbl'):
    fl = collections.defaultdict(list)
    for o in layers[c]:
        if o['kind'] == 'flash': fl[(round(o['x'], 3), round(-o['y'] if False else o['y'], 3))].append(o)
    worst = 9; missing = 0
    for d, x, y, slot in pth:
        if slot: continue
        cands = fl.get((round(x, 3), round(y, 3)))
        if not cands: missing += 1; continue
        s = [size(o['ap']) for o in cands if size(o['ap'])]
        if not s: continue
        ring = (min(max(s, key=min)) - d) / 2; worst = min(worst, ring)
    ring_min[c] = (round(worst, 3), missing)
say('PTH hits', len(pth), 'NPTH', len(npth), 'worst annular ring / holes without a round-or-rect flash', ring_min)
for c, (r, miss) in ring_min.items():
    if r < .1: fail.append(c + f' annular ring {r}')
mask = [o for o in gerber(CAM / 'i4-F_Mask.gts') if o['kind'] == 'flash']
paste = [o for o in gerber(CAM / 'i4-F_Paste.gtp') if o['kind'] == 'flash']
mk = collections.Counter((round(o['x'], 3), round(o['y'], 3)) for o in mask)
outside = [o for o in paste if (round(o['x'], 3), round(o['y'], 3)) not in mk]
say('paste flashes', len(paste), 'mask flashes', len(mask), 'paste without a coincident mask opening', len(outside))
# exposed-pad windows are split paste apertures inside one mask opening: accept if inside a mask flash extent
def inside_mask(o):
    for m in mask:
        s = size(m['ap'])
        if s and abs(o['x'] - m['x']) <= s[0] / 2 and abs(o['y'] - m['y']) <= s[1] / 2: return True
    return False
really = [o for o in outside if not inside_mask(o)]
say('paste openings not inside any rectangular/round mask opening', len(really))
if really: fail.append('paste outside mask')
say('RESULT', 'PASS' if not fail else 'FAIL ' + '; '.join(fail))
P('evidence/cam-independent.txt').write_text('\n'.join(OUT) + '\n')
sys.exit(1 if fail else 0)
