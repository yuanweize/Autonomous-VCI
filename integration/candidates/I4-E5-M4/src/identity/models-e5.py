"""r19 3D bodies for parts that rendered as bare pads in r18 (KiCad python, candidate root).

Body sizes are data-sheet nominal values; terminal positions come from the board's own pads (footprint-local,
unrotated), so a model can never disagree with the land pattern. Writes, per part, a coloured VRML 2.0 file for
rendering and a box list (JSON) from which models-step.py (FreeCAD) writes the STEP used by KiCad's STEP export.
These are simplified package bodies (body + terminals + pin-1 mark), NOT vendor models; each file names its source.
Vendor CAD (ESP32-S31 module) is never written here: it is bound only on the private render copy (render-r19.py).

Usage: KP src/identity/models-e5.py <board.kicad_pcb>
"""
import json, sys
from pathlib import Path
import pcbnew as k

OUT = Path('integration/board/I4.3dshapes')
EPOXY, TIN, MARK, PTC = (0.06, 0.06, 0.07), (0.78, 0.78, 0.80), (0.30, 0.30, 0.32), (0.16, 0.15, 0.14)
# ref: (file stem, body x, body y, body z0, body z1, kind, source)
SPEC = {
    'U13': ('ISOUSB211_DP28_r19', 7.5, 10.3, 0.10, 2.35, 'gull',
            'TI ISOUSB211 DP0028A-C02 SSOP-28: body 10.30 x 7.50 mm, 2.65 max height (SLLSFC5D p.1, p.40); nominal 2.35'),
    'U14': ('UCC33420_RAQ12_r19', 5.0, 4.0, 0.0, 1.0, 'nolead',
            'TI UCC33420(-Q1) RAQ0012B VSON-FCRLF-12 4.00 x 5.00 mm, 1.00 mm height (SLUSF93E p.1)'),
    'U12': ('TPS2121_RUX12_r19', 2.0, 2.5, 0.0, 0.9, 'nolead',
            'TI TPS2121 RUX0012A VQFN-HR-12 2.0 x 2.5 mm, 1 mm max height (SLVSEA3F p.1, RUX0012A outline); nominal 0.9'),
    'F2': ('MF-MSMF075_1812_r19', 4.6, 3.24, 0.0, 1.2, 'chip',
           'Bourns MF-MSMF075/33X 1812: L 4.37-4.83, W 3.07-3.41 (Bourns table); HEIGHT 1.2 IS REPRESENTATIVE '
           '(table range 0.70-1.60 not labelled) - verify on received part'),
}


def boxes_for(ref, fp):
    stem, bx, by, z0, z1, kind, src = SPEC[ref]
    P = fp.GetPosition(); fp.SetOrientationDegrees(0)
    pads = [(p.GetNumber(), (p.GetPosition().x - P.x) / 1e6, (p.GetPosition().y - P.y) / 1e6, p.GetSize().x / 1e6, p.GetSize().y / 1e6)
            for p in fp.Pads()]
    # KiCad 3D: model +Y = footprint -Y (board y grows downwards)
    B = [('body', EPOXY if kind != 'chip' else PTC, (-bx / 2, -by / 2, z0, bx / 2, by / 2, z1))]
    for n, x, y, w, h in pads:
        if kind == 'gull':  # foot on the pad, shoulder into the body side; narrow axis is y
            side = 1 if x > 0 else -1; edge = side * bx / 2
            tip = side * min(abs(x) + w / 2 - 0.15, 10.3 / 2)  # DP0028A lead span 10.3 nominal (10.63 max); the land is longer
            lw = min(h, 0.30) / 2
            B.append(('lead', TIN, (min(tip, x - side * 0.25), -y - lw, 0.0, max(tip, x - side * 0.25), -y + lw, 0.15)))
            B.append(('lead', TIN, (min(edge, x - side * 0.25), -y - lw, 0.0, max(edge, x - side * 0.25), -y + lw, 0.15)))
            B.append(('lead', TIN, (min(edge, edge + side * 0.35), -y - lw, 0.15, max(edge, edge + side * 0.35), -y + lw, 0.9)))
        elif kind == 'nolead':  # visible terminal face only where the pad meets the body outline
            x0, x1 = max(x - w / 2, -bx / 2), min(x + w / 2, bx / 2); y0, y1 = max(-y - h / 2, -by / 2), min(-y + h / 2, by / 2)
            if x1 > x0 and y1 > y0 and (abs(x) + w / 2 > bx / 2 - 0.05 or abs(y) + h / 2 > by / 2 - 0.05):
                B.append(('term', TIN, (x0 - 0.01, y0 - 0.01, 0.0, x1 + 0.01, y1 + 0.01, 0.2)))
        elif kind == 'chip':  # end caps
            side = 1 if x > 0 else -1
            B.append(('cap', TIN, (side * bx / 2 - (0.5 if side > 0 else -0.5), -by / 2 - 0.01, -0.0, side * bx / 2 + 0.01 * side, by / 2 + 0.01, z1 + 0.01)))
    if kind != 'chip':  # pin-1 mark: shallow dot as a slightly lighter square on top, at pad 1's corner of the body
        n1 = [p for p in pads if p[0] == '1'][0]; sx = -1 if n1[1] < 0 else 1; sy = 1 if n1[2] < 0 else -1
        d = min(bx, by) * 0.12; cx, cy = sx * (bx / 2 - 2.2 * d), sy * (by / 2 - 2.2 * d)
        B.append(('pin1', MARK, (cx - d / 2, cy - d / 2, z1, cx + d / 2, cy + d / 2, z1 + 0.01)))
    return stem, src, [(n, c, [round(v, 4) for v in b]) for n, c, b in B]


def norm(b):
    x0, y0, z0, x1, y1, z1 = b
    return (min(x0, x1), min(y0, y1), min(z0, z1), max(x0, x1), max(y0, y1), max(z0, z1))


def wrl(stem, src, boxes):
    s = 1 / 2.54  # KiCad VRML unit = 0.1 inch
    L = ['#VRML V2.0 utf8', f'# {stem} - simplified package body for Autonomous-VCI I4-E5 r19. {src}', '# Not a vendor model.']
    for name, col, b in boxes:
        x0, y0, z0, x1, y1, z1 = [v * s for v in norm(b)]
        v = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
        f = '0,3,2,1,-1,4,5,6,7,-1,0,1,5,4,-1,1,2,6,5,-1,2,3,7,6,-1,3,0,4,7,-1'
        spec, shin = ((0.9, 0.9, 0.9), 0.6) if col == TIN else ((0.25, 0.25, 0.25), 0.25)
        L.append('Shape { appearance Appearance { material Material { diffuseColor %.3f %.3f %.3f specularColor %.2f %.2f %.2f '
                 'shininess %.2f } } geometry IndexedFaceSet { solid TRUE coord Coordinate { point [ %s ] } coordIndex [ %s ] } }'
                 % (*col, *spec, shin, ', '.join('%.5f %.5f %.5f' % p for p in v), f))
    return '\n'.join(L) + '\n'


if __name__ == '__main__':
    b = k.LoadBoard(sys.argv[1]); man = {}
    for ref in SPEC:
        stem, src, B = boxes_for(ref, b.FindFootprintByReference(ref))
        (OUT / f'{stem}.wrl').write_text(wrl(stem, src, B))
        man[stem] = dict(ref=ref, source=src, boxes=[dict(name=n, box=list(norm(x))) for n, c, x in B])
        print(stem, len(B), 'boxes')
    Path('src/identity/models-r19.json').write_text(json.dumps(man, indent=1))
