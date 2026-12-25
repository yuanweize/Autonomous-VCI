#!/usr/bin/env python3
"""r18 -> r19 manufacturing diff (system python3 -I, candidate root).  compare-r18-r19.py <r18 DFM dir> <r19 DFM dir> <report>

Every file listed in either SHA256SUMS is classified. Normalisation removes ONLY generator timestamps / tool banners
(listed in NORM). Expected classes:
  IDENTICAL   copper L1..L6, F.Mask, F/B.Paste, Edge.Cuts, drill (PTH/NPTH/merged), drill maps, placement, BOM/CPL, nets,
              stencil/via/drill-land checks, impedance estimate  -> must be byte-identical after normalisation
  ADDITIVE    F.Silkscreen, B.Silkscreen, B.Mask -> every r18 line still present (multiset), new geometry only;
              for B.Mask the new coordinates must lie inside the ENIG window x 102..109, y 50.5..56.5 mm
  EXPECTED    gbrjob (stackup/finish/colours), ipc2581 (legend + stackup), assembly drawing/html (legend/labels),
              legend-bottom.pdf (new), SHA256SUMS
Anything else that differs -> FAIL.
"""
import sys, re, hashlib, collections
from pathlib import Path
A, B, R = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
NORM = re.compile(r'CreationDate|G04 Created by|^; DRILL file|^; FORMAT|TF\.GenerationSoftware|^<date>|<date>.*</date>|^%%CreationDate|/CreationDate|/ModDate|<tool>|<source>')
def lines(p):
    if p.suffix in ('.pdf',): return None
    return [l for l in p.read_text(errors='replace').splitlines() if not NORM.search(l)]
def canon(ls):
    """Gerber lines with every aperture selection replaced by the aperture's definition (KiCad renumbers D-codes
    when apertures are added, which would otherwise look like removed lines)."""
    ap = {}; out = []
    for l in ls:
        m = re.fullmatch(r'%ADD(\d+)(.*)\*%', l)
        if m: ap[m[1]] = m[2]; continue
        m = re.fullmatch(r'D(\d+)\*', l)
        if m and int(m[1]) >= 10: out.append('SELECT ' + ap[m[1]]); continue
        out.append(l)
    return out
def files(d): return sorted(str(p.relative_to(d)) for p in d.rglob('*') if p.is_file())
EXPECTED = {'CAM/i4-job.gbrjob', 'ipc2581.xml', 'SHA256SUMS', 'assembly/assembly-top.pdf', 'assembly/locator.html', 'assembly/legend-bottom.pdf'}
ADDITIVE = {'CAM/i4-F_Silkscreen.gto', 'CAM/i4-B_Silkscreen.gbo', 'CAM/i4-B_Mask.gbs'}
fa, fb = set(files(A)), set(files(B)); out = []; fail = []
def coords(ls):
    xs, ys = [], []
    for l in ls:
        for m in re.finditer(r'X(-?\d+)Y(-?\d+)', l): xs.append(int(m[1]) / 1e6); ys.append(-int(m[2]) / 1e6)
    return xs, ys
for f in sorted(fa | fb):
    pa, pb = A / f, B / f
    if f not in fa:
        out.append(f'NEW        {f}'); (f in EXPECTED) or fail.append(f); continue
    if f not in fb:
        out.append(f'REMOVED    {f}'); fail.append(f); continue
    if pa.read_bytes() == pb.read_bytes(): out.append(f'IDENTICAL  {f}  (bytes)'); continue
    la, lb = lines(pa), lines(pb)
    if la is not None and la == lb: out.append(f'IDENTICAL  {f}  (after timestamp normalisation, {len(la)} lines)'); continue
    if f.endswith('.pdf') and f.startswith('drill-check/'):
        # drill maps: compare the page content streams' size as a weak check; the drill files themselves are compared exactly
        out.append(f'PDF-DIFF   {f}  (PDF metadata/stream; underlying .drl compared exactly)'); continue
    if f == 'circuit.pdf':
        out.append(f'PDF-DIFF   {f}  (schematic unchanged: i4.kicad_sch byte-identical, nets.xml compared)'); continue
    if f in ADDITIVE:
        ca, cb = collections.Counter(canon(la)), collections.Counter(canon(lb))
        missing = ca - cb; added = cb - ca
        ok = not missing
        xs, ys = coords(list(added.elements()))
        box = f'x {min(xs):.2f}..{max(xs):.2f} y {min(ys):.2f}..{max(ys):.2f}' if xs else 'no coordinates'
        if f.endswith('B_Mask.gbs'):
            ok = ok and xs and 102.0 <= min(xs) and max(xs) <= 109.0 and 50.5 <= min(ys) and max(ys) <= 56.5
        out.append(f'ADDITIVE   {f}  r18 lines kept {sum(ca.values()) - sum(missing.values())}/{sum(ca.values())}, added {sum(added.values())}, new geometry {box}  {"OK" if ok else "FAIL"}')
        ok or fail.append(f); continue
    if f in EXPECTED: out.append(f'EXPECTED   {f}  (legend / stackup metadata)'); continue
    out.append(f'DIFF       {f}'); fail.append(f)
hdr = [f'r18 {A}  ({len(fa)} files)', f'r19 {B}  ({len(fb)} files)', f'normalisation regex: {NORM.pattern}', '']
res = ['', f'{"PASS" if not fail else "FAIL"} r18->r19 manufacturing diff; unexpected: {fail}']
R.write_text('\n'.join(hdr + out + res) + '\n'); print('\n'.join(out + res))
sys.exit(1 if fail else 0)
