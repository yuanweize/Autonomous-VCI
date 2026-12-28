"""Geometry audit only. No machine-ready G-code supplied. Pass model folder, scratch folder."""
import trimesh as tm,sys,json,subprocess,os,re
from pathlib import Path
src,tmp=map(Path,sys.argv[1:]); tmp.mkdir(exist_ok=True)
ini=Path(__file__).with_name('print.ini')
rows={}
for p in sorted((src/'PRINT').glob('*.stl')):
 a=tm.load_mesh(p)
 assert a.is_volume and len(a.split(only_watertight=False))==1 and abs(a.bounds[0,2])<1e-4,p
 target=p.with_suffix('.3mf')
 a.metadata.clear()
 a.export(target)
 b=tm.load_scene(target).to_geometry()
 assert b.is_volume and abs(b.volume-a.volume)<.01
 g=tmp/(p.stem+'.gcode')
 with (tmp/(p.stem+'.log')).open('w') as f:
  subprocess.run([os.environ.get('SLICER','prusa-slicer'),'--export-gcode','--load',str(ini),'--center','100,100','--brim-width','3' if p.stem in ('Seat','Stop') else '0','--output',str(g),str(target)],stdout=f,stderr=subprocess.STDOUT,check=True)
 data=g.read_text()
 assert data.count(';LAYER_CHANGE')>0 and abs(float(re.findall(r'^;Z:(.*)',data,re.M)[-1])-a.extents[2])<.055
 rows[p.stem]={'support_paths':data.count(';TYPE:Support material'),'bounds':a.extents.round(3).tolist(),'volume':round(a.volume,3),'triangles':len(a.faces),'layers':data.count(';LAYER_CHANGE'),'bridge_regions':data.count(';TYPE:Bridge infill'),'filament_mm':re.findall(r'filament used \[mm\] = (.*)',data),'height':re.findall(r'^;Z:(.*)',data,re.M)[-1]}
 print(p.stem,rows[p.stem],flush=True)
(src/'slice.json').write_text(json.dumps(rows,indent=2))
