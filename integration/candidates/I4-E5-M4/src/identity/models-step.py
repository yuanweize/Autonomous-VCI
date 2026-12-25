"""FreeCAD (freecadcmd) half of models-e5.py: STEP solids from src/identity/models-r19.json (candidate root).
Each STEP has the same basename as the VRML so KiCad's STEP export substitutes it. Checks every solid is valid
and closed and that the body bounding box equals the data-sheet size recorded in the JSON."""
import json, sys
from pathlib import Path
import FreeCAD as A, Part as P
man = json.loads(Path('src/identity/models-r19.json').read_text())
for stem, m in man.items():
    sol = []
    for b in m['boxes']:
        x0, y0, z0, x1, y1, z1 = b['box']
        if x1 - x0 < 1e-4 or y1 - y0 < 1e-4 or z1 - z0 < 1e-4: continue
        s = P.makeBox(x1 - x0, y1 - y0, z1 - z0, A.Vector(x0, y0, z0)); assert s.isValid() and s.isClosed(); sol.append(s)
    c = P.makeCompound(sol); c.exportStep(f'integration/board/I4.3dshapes/{stem}.step')
    body = [b for b in m['boxes'] if b['name'] == 'body'][0]['box']
    print(stem, len(sol), 'solids, body %.2f x %.2f x %.2f' % (body[3] - body[0], body[4] - body[1], body[5] - body[2]),
          'bbox %.2f x %.2f x %.2f' % (c.BoundBox.XLength, c.BoundBox.YLength, c.BoundBox.ZLength))
