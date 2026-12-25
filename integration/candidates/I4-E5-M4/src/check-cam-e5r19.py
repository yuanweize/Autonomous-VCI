# E5 r19 copy of check-cam-e5.py: frozen board logs/e5-r19 (identity layer on r18 copper). Derived by explicit substitution (2026-12-24).
# E5 copy of src/check.py (E4): DFM/ instead of DFM-HOLD/, frozen board logs/e5-r18, 0402 allowed. Derived by explicit substitution.
import hashlib,sys,csv,math,collections,json,re,xml.etree.ElementTree as ET
from pathlib import Path as P
import pcbnew as k
assert __debug__
d=P('DFM');a=d/'assembly';bdir=P('integration/board')
def rows(p):
 with open(p) as f:return list(csv.DictReader(f))
def write(p,rs):
 with open(p,'w') as f:
  w=csv.DictWriter(f,fieldnames=list(rs[0]));w.writeheader();w.writerows(rs)
byref={i['ref']:i for i in rows(bdir/'bom.csv')};pos={i['Ref']:i for i in rows(a/'all.csv')}
nets={j.get('ref')+'.'+j.get('pin'):n.get('name').strip('/') for n in ET.parse(d/'nets.xml').findall('.//nets/net') for j in n.findall('node')}
pcb=bdir/'i4.kicad_pcb'
assert pcb.read_bytes()==P('logs/e5-r19/i4.kicad_pcb').read_bytes()  # frozen E5 r19
b=k.LoadBoard(str(pcb));fs={f.GetReference():f for f in b.GetFootprints()}
print('BOM/POS/BOARD',len(byref),len(pos),len(fs),'omitted',set(fs)-set(pos))
assert set(fs)==set(byref)
mount=[];bom=[];fail=[];matched=0;counts=collections.Counter();holes=collections.Counter()
for r,i in byref.items():
 f=fs[r];val=i['value'];state='FIT'
 if r.startswith(('H','TP')):state='FEATURE'
 if r.startswith('J') and r!='J1':state='LOOM'
 if i['status']=='DNP' or f.IsDNP():state='DNP'
 if f.GetValue()!=val:fail.append([r,'value',val,f.GetValue()])
 if state=='FIT':
  p=pos[r]
  if max(abs(float(p['PosX'])-100-float(i['x'])),abs(float(p['PosY'])+100-float(i['y'])),abs(math.remainder(float(p['Rot'])-float(i['angle']),360)))>.001 or p['Val']!=val:fail.append([r,'placement',p,i])
  mount.append(p)
 for pad in f.Pads():
  if pad.GetDrillSize().x:holes[round(min(pad.GetDrillSize().x,pad.GetDrillSize().y)/1e6,3)]+=1
  if not pad.GetNetname():continue
  name=pad.GetNetname().strip('/')
  if nets.get(r+'.'+pad.GetNumber())!=name:fail.append([r,pad.GetNumber(),name,nets.get(r+'.'+pad.GetNumber())])
  else:matched+=1
 spec=val
 if r.startswith('R') and state=='FIT':
  size=i['footprint'].split('_')[-2]
  assert size in ('0805','0603','0402') and size in str(f.GetFPID().GetLibItemName())
  spec=val.split()[0]+' '+size+(' 1% >=0.1W' if val!='0R' else ' jumper, check current')
 if r.startswith('C'):
  spec+=(' C0G' if r in ['C30','C31','C38','C67'] else ' X7R')+(' 100V' if r in ['C68'] else '' if r=='C70' else ' 50V' if r in ['C65','C67','C30','C31','C38'] else ' 10V minimum')
 bom.append(dict(ref=r,quantity=int(state=='FIT'),state=state,candidate=spec,footprint=i['footprint'],review='HOLD'))
 counts[state]+=1
print(counts,'matches',matched,'errors',len(fail),fail[:3])
write(a/'fit.csv',mount)  # procurement BOM: src/bom-e5.py
lengths=collections.defaultdict(float);vias=collections.Counter()
for t in b.GetTracks():
 n=t.GetNetname().strip('/')
 if t.GetClass()=='PCB_VIA':
  vias[n]+=1;holes[round(t.GetDrillValue()/1e6,3)]+=1
 else:lengths[n]+=t.GetLength()/1e6
write(d/'copper.csv',[dict(net=n,mm=round(lengths[n],4),via=vias[n]) for n in sorted(lengths)])
for x,y in [('USB_DP','USB_DM'),('TP','TN'),('RP','RN'),('PP','PN'),('MP','MN'),('D3','D11'),('D12','D13'),('AH','AL'),('BH','BL')]:
 print(x,y,*[(round(lengths[n],2),vias[n]) for n in (x,y)])
cam=d/'CAM';counts=collections.Counter();tools={}
for line in (cam/'i4.drl').read_text().splitlines():
 if line.startswith('T') and 'C' in line:
  t,sz=line.split('C');tools[t]=float(sz)
 elif line.startswith('T'):current=tools[line]
 elif line.startswith('X'):counts[current]+=1
print('drills CAD',holes,'CAM',counts)
assert counts==holes
ger=[p for p in cam.iterdir() if p.suffix not in ['.drl','.gbrjob']]
assert len(ger)==13 and all('M02*' in p.read_text()[-50:] for p in ger)
assert not fail
print('PASS exported artwork EOF, drill sizes/counts, named nets, BOM, placements. No SI or fab signoff.')
