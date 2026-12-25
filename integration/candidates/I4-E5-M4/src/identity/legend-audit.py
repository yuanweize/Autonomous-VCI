"""Legend truth and occlusion audit of the frozen fab board (KiCad python, candidate root):
    $KP -B src/identity/legend-audit.py [board]   -> evidence/legend-audit-r19.txt
Read-only. Checks what a person reading the assembled board would see:
  1. occlusion: every visible legend object (front and back, footprint refdes and board-level text/graphics) against the
     courtyards of populated parts on the same side (polygon intersection, > 0.01 mm2 = covered by a body after assembly).
     Harness lands J101-J116, test pads, mounting holes are not bodies.
  2. truth: refdes text = its footprint reference; LED/test-point labels against the nets of the pads they name; the bottom
     DLC map and the 16 land numbers against the J101-J116 nets (loom-e5.csv names). A wrong label is a FAIL.
Does not modify anything. Visual legibility is reviewed separately on the renders (docs/MEDIA.md)."""
import sys, re, csv, pcbnew
from pathlib import Path
brd = sys.argv[1] if len(sys.argv) > 1 else 'integration/board/i4.kicad_pcb'
b = pcbnew.LoadBoard(brd)
MM = pcbnew.ToMM; out = []; fails = []
def log(*a): out.append(' '.join(str(x) for x in a))
def fail(*a): fails.append(' '.join(str(x) for x in a)); log('FAIL', *a)
NOBODY = re.compile(r'^(J1\d\d|TP\d+|H\d+)$')
def body_polys(side):
    polys = []
    for fp in b.GetFootprints():
        ref = fp.GetReference()
        if NOBODY.match(ref) or fp.IsDNP() or (fp.GetLayer() == pcbnew.F_Cu) != (side == 'F'): continue
        cy = fp.GetCourtyard(pcbnew.F_CrtYd if side == 'F' else pcbnew.B_CrtYd)
        if cy.OutlineCount(): polys.append((ref, cy))
    return polys
def item_poly(it):
    ps = pcbnew.SHAPE_POLY_SET()
    it.TransformShapeToPolygon(ps, it.GetLayer(), 0, pcbnew.FromMM(0.005), pcbnew.ERROR_INSIDE)
    return ps
def area(ps): return sum(ps.Outline(i).Area() for i in range(ps.OutlineCount())) / 1e12
items = []
for d in b.GetDrawings():
    if d.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS): items.append(('board', d.GetClass(), getattr(d, 'GetText', lambda: '')(), d))
for fp in b.GetFootprints():
    r = fp.Reference()
    if r.IsVisible() and r.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS):
        items.append((fp.GetReference(), 'refdes', r.GetText(), r))
        if r.GetText() != fp.GetReference(): fail('refdes text', r.GetText(), '!= reference', fp.GetReference())
BODIES = {'F': body_polys('F'), 'B': body_polys('B')}
cov = 0
for owner, kind, text, it in items:
    side = 'F' if it.GetLayer() == pcbnew.F_SilkS else 'B'
    ip = item_poly(it)
    for ref, cy in BODIES[side]:
        x = pcbnew.SHAPE_POLY_SET(ip); x.BooleanIntersection(cy)
        a = area(x)
        if a > 0.01:
            cov += 1; fail(f'legend under a body: {kind} "{text}" ({owner}) overlaps {ref} courtyard by {a:.3f} mm2')
log(f'occlusion: {len(items)} legend objects checked against {len(BODIES["F"])} front / {len(BODIES["B"])} back bodies; covered {cov}')
# ---- truth: nets behind labels
def pnet(ref, pad=None):
    fp = b.FindFootprintByReference(ref)
    return sorted({p.GetNetname() for p in fp.Pads() if pad is None or p.GetNumber() == pad})
texts = {}
for owner, kind, text, it in items: texts.setdefault(text, []).append(owner)
EXPECT = [('SYS', 'D12', r'IO44|STAT|LED'), ('3V3', 'D11', r'VDD33|3V3'), ('5V', 'D10', r'CAR5'), ('EN', 'TP6', r'EN'),
          ('3V3', 'TP7', r'VDD33'), ('B61', 'TP1', r'61'), ('B60', 'TP2', r'60'), ('RX', 'TP3', r'RX')]
for lab, ref, rx in EXPECT:
    nets = pnet(ref)
    if ref.startswith('D'):   # LEDs sit behind one series resistor: follow exactly one hop to the driving net
        base = set(nets) - {'/GND'}
        for fp in b.GetFootprints():
            ns = {p.GetNetname() for p in fp.Pads()}
            if fp.GetReference().startswith('R') and len(ns) == 2 and ns & base:
                nets = sorted(set(nets) | ns | {f'via {fp.GetReference()}'})
    good = any(re.search(rx, n, re.I) for n in nets)
    (log if good else fail)(f'label "{lab}" -> {ref} nets {nets}', 'OK' if good else 'does not match ' + rx)
    if lab not in texts: fail(f'label "{lab}" not found on the legend')
jt = [pnet('TP8'), pnet('TP9')]
(log if any('D-' in n or 'DN' in n or 'DM' in n for n in jt[0]) and any('D+' in n or 'DP' in n for n in jt[1]) else fail)('JTAG ● ●+ : TP8', jt[0], 'TP9', jt[1])
loom = {int(r['host']): r['net'] for r in csv.DictReader(open('DFM/harness/loom-e5.csv'))}
MAP = {1: 'KEY', 2: 'CAN-B', 10: 'CAN-B', 3: 'ETH RX', 11: 'ETH RX', 4: 'CHASSIS', 5: 'SIG GND', 6: 'CAN-A', 14: 'CAN-A', 7: 'K', 8: 'ACT',
       12: 'ETH TX', 13: 'ETH TX', 16: 'BAT', 9: 'NC', 15: 'NC'}
NETRX = {'KEY': 'KEY', 'CAN-B': r'^/?B(2|10)$', 'ETH RX': r'^/?D(3|11)$', 'CHASSIS': 'CHASSIS', 'SIG GND': 'VGND', 'CAN-A': r'^/?A[HL]$',
         'K': r'K7', 'ACT': 'ACT8', 'ETH TX': r'^/?D1[23]$', 'BAT': 'BAT', 'NC': None}
# the DLC map is Source Sans 3 polygons (no text on the board): read its strings from the generator and parse them
src = Path('src/identity/identity-e5.py').read_text()
dlc = ' · '.join(re.findall(r"wordmark\('((?:DLC|6/14)[^']*)'", src)).replace('DLC', '')
printed = {}
for tok in [t.strip() for t in dlc.split('·') if t.strip()]:
    m = re.match(r'([\d/]+)\s+(.+)', tok); assert m, tok
    for n in m.group(1).split('/'): printed[int(n)] = m.group(2).strip()
for k in range(1, 17):
    (log if printed.get(k) == MAP[k] else fail)(f'DLC map pin {k}: printed "{printed.get(k)}" expected "{MAP[k]}"')
for k in range(1, 17):
    nets = pnet(f'J1{k:02d}'); lab = MAP[k]; rx = NETRX[lab]
    good = (not [n for n in nets if n and not n.startswith('unconnected-')]) if rx is None else any(re.search(rx, n) for n in nets) and re.search(rx, '/' + loom[k])
    (log if good else fail)(f'DLC {k:2d} "{lab}" : J1{k:02d} nets {nets} loom {loom[k]}', 'OK' if good else 'MISMATCH')
    if str(k) not in texts: fail(f'land number {k} not printed')
log('DLC map text on board:', dlc)
log('RESULT', 'FAIL' if fails else 'PASS', f'({len(fails)} failures)')
Path('evidence/legend-audit-r19.txt').write_text(f'# legend audit of {brd}\n' + '\n'.join(out) + '\n')
print('\n'.join(out[-30:]))
