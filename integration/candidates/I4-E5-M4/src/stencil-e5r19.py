# E5 r19 copy of stencil-e5.py (2026-12-24): probe image checked against the electrical baseline, see below.
# E5 copy of src/stencil.py (E4): DFM/. Checks the probe image in build/probe embeds the r18 PCB SHA.
from pathlib import Path as P
import pcbnew as k, csv, re, collections, hashlib, json
assert __debug__
d=P('DFM'); pcb=P('integration/board/i4.kicad_pcb')
board=k.LoadBoard(str(pcb));fit={r['Ref'] for r in csv.DictReader(open(d/'assembly/fit.csv'))}
def count_flash(path):
 out=collections.defaultdict(list);ref=None
 for l in path.read_text().splitlines():
  if l.startswith('%TO.C,'):ref=l[6:-2]
  if l=='%TD*%':ref=None
  m=re.fullmatch(r'X(-?\d+)Y(-?\d+)D03\*',l)
  if m:out[ref].append((int(m[1]),-int(m[2])))
 return out
cam=count_flash(d/'CAM/i4-F_Paste.gtp')
assert set(cam)==fit and not count_flash(d/'CAM/i4-B_Paste.gbp')
with open(d/'assembly/stencil.csv','w') as stream:
 w=csv.writer(stream); w.writerow(['ref','cad_openings','gerber_flashes','matched_centres'])
 for r in sorted(fit):
  fp=board.FindFootprintByReference(r)
  loc=[(p.GetPosition().x,p.GetPosition().y) for p in fp.Pads() if p.IsOnLayer(k.F_Paste)]
  assert loc and sorted(loc)==sorted(cam[r]),(r,len(loc),len(cam[r]),set(loc)^set(cam[r]))
  w.writerow([r,len(loc),len(cam[r]),'YES'])
assert len(cam['U1'])==98
print('Top exact centre checks',len(cam),sum(map(len,cam.values())),'U1',len(cam['U1']),'DNP omitted, bottom empty')
p=P('build/probe')
# r19 changes legend/ENIG mask/stackup/3D only; the probe image embeds the ELECTRICAL baseline (r18 board file SHA).
# That is valid only because identity-e5.py proved the r18 and r19 non-legend fingerprints identical: re-check here.
sha=hashlib.sha256(P('logs/e5-r18/i4.kicad_pcb').read_bytes()).hexdigest()
assert sha=='5871a0f9b78a256f4f65ef38fb7e49382c4a61bfd7fc2958dbde2ad20ca8f488'
assert P('logs/e5-r19/fingerprint-r18.txt').read_bytes()==P('logs/e5-r19/fingerprint-r19.txt').read_bytes()
assert pcb.read_bytes()==P('logs/e5-r19/i4.kicad_pcb').read_bytes()
assert sha.encode() in (p/'vci_passive.bin').read_bytes()
settings=json.loads((p/'flasher_args.json').read_text())
assert settings['flash_settings']['flash_size']=='16MB'
end=0
for addr,name in sorted(settings['flash_files'].items(),key=lambda x:int(x[0],0)):
 start=int(addr,0);b=(p/name).read_bytes()
 assert start>=end and len(b)>0
 end=start+len(b);assert end<=16*1024**2
 print(addr,name,len(b),hashlib.sha256(b).hexdigest())
print('PCB SHA embedded (electrical baseline r18)',sha,'; fab board r19',hashlib.sha256(pcb.read_bytes()).hexdigest())
