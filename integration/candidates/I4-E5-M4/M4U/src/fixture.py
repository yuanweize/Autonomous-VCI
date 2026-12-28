"""Generate a removable, unpowered wire-routing fixture from the existing M4 boot and stop."""
from pathlib import Path
import FreeCAD as A, Part as P, MeshPart,json
v=A.Vector
u=Path('integration/candidates/I4-E5-M4/M4U')
def part(n):return P.read(str(u/'CAD'/(n+'.step')))
boot=part('Overmould').fuse(part('Stop')).removeSplitter()
# Reset only the last 2.8 mm of the existing bore. Leave 0.20 axial relief at the wire exit.
# Close the rounded sleeve at its inner end without changing its outside.
edges=[e for e in boot.Edges if abs(e.BoundBox.YMin+30.5)<.001 and abs(e.BoundBox.YMax+30.5)<.001]
face=max((P.Face(P.Wire(es)) for es in P.sortEdges(edges)),key=lambda f:f.Area)
plug=face.extrude(v(0,-2.8,0))
fixture=boot.fuse(plug).removeSplitter()
for i in range(16):
 if i+1 not in (4,9,15):
  fixture=fixture.cut(P.makeCylinder(1.48,4,v((i%8-3.5)*4,-34,6.35 if i>=8 else -.35),v(0,1,0)))
fixture=fixture.removeSplitter()
assert fixture.isValid() and len(fixture.Solids)==1
p=u/'CAD/TrialBoot.step';fixture.exportStep(str(p));f=P.read(str(p))
assert f.isValid() and len(f.Solids)==1
t=f.copy();t.rotate(v(),v(1,0,0),-90);t.translate(v(0,0,-t.optimalBoundingBox().ZMin))
MeshPart.meshFromShape(Shape=t,LinearDeflection=.012,AngularDeflection=.1,Relative=False).write(str(u/'PRINT/TrialBoot.stl'))
def check(a):
 return [round(sum(b.Volume for b in a.common(f).Solids),6),round(a.distToShape(f)[0],4)]
res={n:check(part(n)) for n in ('Back','Deck')}
for od in ('1.78','1.95'):
 res[od]=check(P.read(str(u.parent/'fit/harness'/('TAIL13-OD'+od+'.step'))))
print('FIXTURE',res,flush=True)
(u/'review/fixture.json').write_text(json.dumps(res,indent=2))
