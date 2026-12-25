# E5 copy of src/drill.py (E4): DFM/ instead of DFM-HOLD/. Derived by explicit substitution.
"""Drill to paste land check with conservative local rectangles. Verify coordinate registration for the picked component 1st pads."""
import pcbnew as k,math,csv
from pathlib import Path as P
assert __debug__
b=k.LoadBoard('integration/board/i4.kicad_pcb')
vis=[v for v in b.GetTracks() if v.GetClass()=='PCB_VIA']
holes=[];hits=[];cnt=0
for row in csv.DictReader(open('DFM/assembly/inspection.csv')):
 ref=row['ref'];fp=b.FindFootprintByReference(ref)
 if row['mark']:
  p=fp.FindPadByNumber(row['mark']).GetPosition()
  assert math.hypot(p.x/1e6-100-float(row['mark_x']),100-p.y/1e6-float(row['mark_y']))<.0005,ref
  cnt+=1
 if row['state']!='FIT':continue
 for pad in fp.Pads():
  if pad.GetDrillSize().x or not pad.IsOnLayer(k.F_Cu):continue
  p=pad.GetPosition();a=pad.GetOrientation().AsRadians()
  for v in vis:
   u=v.GetPosition();x=u.x-p.x;y=u.y-p.y
   dx=max(0,abs(x*math.cos(a)-y*math.sin(a))-pad.GetSize().x/2)
   dy=max(0,abs(x*math.sin(a)+y*math.cos(a))-pad.GetSize().y/2)
   margin=(math.hypot(dx,dy)-v.GetDrillValue()/2)/1e6
   if margin<.125:
    item=[ref,pad.GetNumber(),round(u.x/1e6,5),round(u.y/1e6,5),round(margin,5)]
    holes.append(item)
    if margin<=0:hits.append(item)
with open('DFM/assembly/drill-land.csv','w') as f:
 w=csv.writer(f);w.writerow(['ref','pad','via_x_kicad','via_y_kicad','rectangle_to_drill_mm']);w.writerows(sorted(holes,key=lambda r:r[-1]))
print('checked first pad coordinates',cnt,'vias',len(vis),'within 125um of land rectangle',len(holes),'touching or intersecting',len(hits),hits[:4])
from collections import Counter
import re
def parse(p):
 tools={};hits=[]
 for l in p.read_text().splitlines():
  if l.startswith('T') and 'C' in l:
   k,v=l.split('C');tools[k]=float(v)
  elif l.startswith('T'):size=tools[l]
  elif l.startswith('X'):
   vals=tuple(float(v) for v in re.findall(r'[XY](-?[.0-9]+)',l))
   assert len(vals) in (2,4)
   hits.append((size,*vals))
 return hits
d=P('DFM')
merged=parse(d/'CAM/i4.drl')
pth=parse(d/'drill-check/i4-PTH.drl');npth=parse(d/'drill-check/i4-NPTH.drl')
print('PTH',len(pth),'NPTH',len(npth)); assert len(npth)==6 and Counter(merged)==Counter(pth+npth)
assert sum(len(row)==5 for row in pth)==4 and all(t[0] in (.65,2.2) for t in npth)
vals=sorted((round(v.GetDrillValue()/1e6,3),round(v.GetPosition().x/1e6,3),-round(v.GetPosition().y/1e6,3)) for v in vis)
assert Counter(vals)==Counter(t for t in pth if t[0] in (.3,.34))
with (d/'assembly/via-fill.csv').open('w') as f:
 w=csv.writer(f);w.writerow(['drill_mm','excellon_X','excellon_Y','required_process'])
 for row in vals:w.writerow([*row,'IPC-4761 VII'])
print('mixed/split match',len(merged),'PTH incl slots',len(pth),'NPTH',len(npth),'fill',len(vals))
