#!/usr/bin/env python3
"""Version-binding check for the one current I4-E5 candidate (python3 -I src/check-binding.py [--board-only|--package]).
Works from the candidate root or the repository root. Source of truth: release/BINDING.json (docs/VERSIONS.md explains it).
--board-only  fab board = frozen r19 copy, r18 baseline file hash, r18/r19 non-legend fingerprints identical (used by
              hostlink/firmware/build.sh before it embeds the baseline hash).
default       + schematic, firmware app and probe image (hash and embedded baseline), loom, 13-core tail and interface CAD
              results, media manifests, rollback packages, and current-document pointer hygiene (see STALE below).
--package     + the current package exists, its .sha256 matches and its own BINDING.json equals this one.
Prints PASS/FAIL lines; exit 1 on any failure. CAD/CAM/firmware consistency only - says nothing about hardware."""
import hashlib, json, os, re, sys, zipfile
from pathlib import Path
here = Path(__file__).resolve().parents[1]; os.chdir(here)
B = json.loads(Path('release/BINDING.json').read_text())
sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()
bad = []
def ok(cond, msg):
    print(('PASS ' if cond else 'FAIL ') + msg)
    if not cond: bad.append(msg)
fab, eb = B['fab_revision'], B['electrical_baseline']
ok(sha(fab['file']) == fab['pcb_sha256'] == sha(fab['frozen_copy']), f"fab board {fab['id']} = {fab['pcb_sha256'][:12]} (live = frozen)")
ok(sha(eb['file']) == eb['pcb_sha256'], f"electrical baseline {eb['id']} = {eb['pcb_sha256'][:12]}")
fp = eb['non_legend_fingerprint']
ok(Path(fp['r18']).read_bytes() == Path(fp['r19']).read_bytes() and sha(fp['r18']) == fp['sha256']
   and len(Path(fp['r18']).read_text().splitlines()) == fp['items'], f"non-legend fingerprint r18 == r19 ({fp['items']} items)")
if '--board-only' in sys.argv:
    sys.exit(1 if bad else 0)
ok(sha('integration/board/i4.kicad_sch') == B['schematic_sha256'], 'schematic unchanged')
fw = B['firmware']; app = Path(fw['app']).read_bytes()
ok(hashlib.sha256(app).hexdigest() == fw['app_sha256'], f"{fw['version']} app {fw['app_sha256'][:12]}")
ok(fw['embedded_pcb_sha256'].encode() in app and fab['pcb_sha256'].encode() not in app and fw['embedded_pcb_sha256'] == eb['pcb_sha256'],
   'firmware embeds the electrical baseline hash, not the fab file hash')
pr = B['probe_image']; pb = Path(pr['file']).read_bytes()
ok(hashlib.sha256(pb).hexdigest() == pr['sha256'] and pr['embedded_pcb_sha256'].encode() in pb, 'probe image hash and embedded baseline')
bs = Path('hostlink/firmware/build.sh').read_text()
ok(f"PCB_SHA={eb['pcb_sha256']}" in bs and 'integration/board/i4.kicad_pcb | cut' not in bs, 'build.sh embeds the fixed baseline (F-FWBIND closed)')
h = B['harness']
ok(sha(h['loom']) == h['loom_sha256'], 'loom-e5.csv unchanged')
t = json.loads(Path(h['tail_cad']).read_text())
ok(t['result'] == 'PASS' and t['cores'] == h['fixed_tail_cores'] and t['cavities_empty'] == h['cavities_empty']
   and t['inputs']['loom-e5.csv'] == h['loom_sha256'] and t['inputs']['E5-r19-populated.step'] == sha('fit/E5-r19-populated.step'),
   f"tail CAD: {t['cores']} cores, empty {t['cavities_empty']}, inputs current, {t['result']}")
ok(json.loads(Path(h['interfaces_cad']).read_text())['result'] == 'PASS', 'interface envelopes PASS')
for d in ('fit/r19', B['media']['dir']):
    m = Path(d) / 'MANIFEST.sha256'
    rows = m.read_text().splitlines() if m.exists() else []
    good = bool(rows) and all(sha(Path(d) / r.split('  ', 1)[1]) == r.split('  ', 1)[0] for r in rows)
    ok(good, f'media manifest {m} ({len(rows)} images)')
for n, hv in B['rollback_packages'].items():
    ok(Path(n).is_file() and sha(n) == hv, f'rollback package {n} {hv[:12]}')
# --- current-document pointer hygiene
CURRENT = ['README.md', 'BLOCKERS.md', 'docs/VERSIONS.md', 'docs/MEDIA.md', 'DFM/00-READ-FIRST.md', 'DFM/SUBMISSION.md',
           'DFM/HARNESS.md', 'DFM/PURCHASE.md', '../../../HANDOFF.md']
known = {v for v in re.findall(r'[0-9a-f]{64}', json.dumps(B))}
for f in list(Path('.').glob('*.sha256')) + [Path('DFM/SHA256SUMS'), Path('hostlink/evidence/fw-build.txt')]:
    known |= set(re.findall(r'[0-9a-f]{64}', f.read_text()))
STALE = [(r'harness not shown', 'M1 caption text in a current document'),
         (r'(?<![\w-])14 ?芯(?!超集)', '14-core claim (only "14 芯超集" history is allowed)'),
         (r'I4-E5r19-M4-FW040-ID-CANDIDATE-HOLD\.zip(?!\.sha256)', 'p1 package named as if current (use -p4 / .superseded-p1)'),
         (r'I4-E5r19-M4-FW040-ID-CANDIDATE-HOLD-p2\.zip(?!\.sha256)', 'p2 package named as if current (use -p4 / .superseded-p2)'),
         (r'I4-E5r19-M4-FW040-ID-CANDIDATE-HOLD-p3\.zip(?!\.sha256)', 'p3 package named as if current (use -p4 / .superseded-p3)')]
for f in CURRENT:
    p = Path(f)
    if not p.exists(): ok(False, f'current document missing: {f}'); continue
    s = p.read_text()
    unknown = sorted(set(re.findall(r'(?<![0-9a-f])[0-9a-f]{64}(?![0-9a-f])', s)) - known)
    ok(not unknown, f'{f}: every full hash is a bound or packaged hash' + (f' (unknown: {[u[:12] for u in unknown]})' if unknown else ''))
    for rx, why in STALE:
        hits = [ln.strip()[:90] for ln in s.splitlines() if re.search(rx, ln) and 'superseded' not in ln and '历史' not in ln and 'history' not in ln]
        ok(not hits, f'{f}: no {why}' + (f' -> {hits[:2]}' if hits else ''))
if '--package' in sys.argv:
    n = B['current_package']
    ok(Path(n).is_file() and Path(n + '.sha256').read_text().split()[0] == sha(n), f'current package {n} sidecar matches')
    with zipfile.ZipFile(n) as z:
        ok(json.loads(z.read('release/BINDING.json')) == B, 'package carries this BINDING.json')
print('RESULT', 'FAIL' if bad else 'PASS', f'({len(bad)} failures)')
sys.exit(1 if bad else 0)
