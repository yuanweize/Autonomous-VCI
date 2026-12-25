#!/usr/bin/env python3
"""plot-e5.py <dump.json> <out.svg> x0 x1 y0 y1 [layers F,B,I1..I4]
Labelled CAD view in plain SVG (no third-party packages). CAD VIEW, not a render, not test evidence."""
import json, sys
d = json.load(open(sys.argv[1])); x0, x1, y0, y1 = map(float, sys.argv[3:7])
lay = set((sys.argv[7] if len(sys.argv) > 7 else 'F,B,I1,I2,I3,I4').split(','))
col = dict(F='#d03030', B='#3060d0', I1='#30a030', I2='#d0a000', I3='#a030a0', I4='#30a0a0')
S = 60  # px per mm
X = lambda x: (x - x0) * S; Y = lambda y: (y1 - y) * S
inside = lambda p: x0 - 2 <= p[0] <= x1 + 2 and y0 - 2 <= p[1] <= y1 + 2
o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{(x1-x0)*S:.0f}" height="{(y1-y0)*S+40:.0f}">',
     '<rect width="100%" height="100%" fill="white"/>']
for gx in range(int(x0), int(x1) + 1):
    o.append(f'<line x1="{X(gx)}" y1="0" x2="{X(gx)}" y2="{(y1-y0)*S}" stroke="#eee" stroke-width="1"/>'
             f'<text x="{X(gx)+2}" y="{(y1-y0)*S+12}" font-size="10">{gx}</text>')
for gy in range(int(y0), int(y1) + 1):
    o.append(f'<line x1="0" y1="{Y(gy)}" x2="{(x1-x0)*S}" y2="{Y(gy)}" stroke="#eee" stroke-width="1"/>'
             f'<text x="2" y="{Y(gy)-2}" font-size="10">{gy}</text>')
for e in d:
    if e['t'] == 'rule':
        pts = ' '.join(f'{X(x):.1f},{Y(y):.1f}' for x, y in e['pts'])
        o.append(f'<polygon points="{pts}" fill="#ffe080" fill-opacity=".6" stroke="#c08000"/>')
for e in d:
    if e['t'] == 'trk' and e['l'] in lay and (inside(e['a']) or inside(e['b'])):
        o.append(f'<line x1="{X(e["a"][0]):.1f}" y1="{Y(e["a"][1]):.1f}" x2="{X(e["b"][0]):.1f}" y2="{Y(e["b"][1]):.1f}" '
                 f'stroke="{col[e["l"]]}" stroke-opacity=".7" stroke-width="{e["w"]*S:.1f}" stroke-linecap="round"/>')
for e in d:
    if e['t'] == 'pad':
        bx = e['box']; xs, ys = sorted([bx[0], bx[2]]), sorted([bx[1], bx[3]])
        if not inside((xs[0], ys[0])): continue
        o.append(f'<rect x="{X(xs[0]):.1f}" y="{Y(ys[1]):.1f}" width="{(xs[1]-xs[0])*S:.1f}" height="{(ys[1]-ys[0])*S:.1f}" '
                 f'fill="{"#888" if e["th"] else "#e0b860"}" stroke="black" stroke-width=".5"/>')
        if e['net']:
            o.append(f'<text x="{X((xs[0]+xs[1])/2):.1f}" y="{Y((ys[0]+ys[1])/2)+3:.1f}" font-size="7" text-anchor="middle" fill="#002080">{e["net"].lstrip("/")[:8]}</text>')
    elif e['t'] == 'via' and inside(e['pos']):
        o.append(f'<circle cx="{X(e["pos"][0]):.1f}" cy="{Y(e["pos"][1]):.1f}" r="{e["d"]/2*S:.1f}" fill="white" stroke="black"/>')
for e in d:
    if e['t'] == 'fp' and inside(e['pos']):
        c = e['crt']; xs, ys = sorted([c[0], c[2]]), sorted([c[1], c[3]])
        o.append(f'<rect x="{X(xs[0]):.1f}" y="{Y(ys[1]):.1f}" width="{(xs[1]-xs[0])*S:.1f}" height="{(ys[1]-ys[0])*S:.1f}" fill="none" stroke="magenta" stroke-width="1"/>'
                 f'<text x="{X(e["pos"][0]):.1f}" y="{Y(ys[1])-2:.1f}" font-size="11" text-anchor="middle" fill="magenta">{e["ref"]}</text>')
o.append(f'<text x="10" y="{(y1-y0)*S+32}" font-size="14">CAD VIEW - not a render, not test evidence. layers {",".join(sorted(lay))} window {x0},{x1},{y0},{y1}</text></svg>')
open(sys.argv[2], 'w').write('\n'.join(o)); print(sys.argv[2])
