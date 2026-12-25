# E5 r19 copy of assembly-e5.py (2026-12-24): labels only.
# E5 copy of src/assembly.py (E4): DFM/, E5 r18 labels. Derived by explicit substitution.
"""Generate keyed XY/first-pad references from E2, a grouped buying list and assembly locator."""
from pathlib import Path as P
import csv,html,collections
a=P('DFM/assembly')
def data(p):
 with open(p) as f:return list(csv.DictReader(f))
bom=data(a/'bom-review.csv')
pads=data('integration/board/pads.csv')
pos={r['ref']:r for r in data('integration/board/bom.csv')}
groups=collections.defaultdict(list)
page=['''<!doctype html><meta charset="utf-8"><title>E5 r19 M4 · HOLD</title>
<style>body{font:15px system-ui;margin:2em;color:#173040}svg{width:48vw;max-height:85vh;position:sticky;top:10px;background:#102634;float:left;margin-right:2em}table{font:13px monospace;border-collapse:collapse}td,th{padding:6px;border-bottom:1px solid #ddd}tr:hover,tr:target{background:#ffde9a}g:hover text,g:target text{fill:#fff}g:target circle,g:hover circle{stroke:#fff;stroke-width:.4}text{font:0.91px monospace;fill:#d3e6ee;text-anchor:middle}a{color:#154969}small{color:#b34326}</style>
<h2>I4 E5 r19 / M4　<small>HOLD · 仅供位置核对</small></h2>
<p>元件面俯视，右侧 USB。坐标为板心基准系毫米值，沿用 E1 原点，E5 r19（铜层同 r18 5871a0f9，仅丝印/ENIG 标识/叠层元数据不同）。点表显示封装原点，橙点为 1 或 A1。点击右表位号定位。矩形仅为范围，轮廓、极性和旋转按原图与器件图纸复核。</p>
<svg viewBox="-35 -56 70 80" xmlns="http://www.w3.org/2000/svg"><rect x="-30" y="-52.2" width="60" height="72.2" fill="none" stroke="#68828f" stroke-width=".08"/>''']
rows=[]
with open(a/'inspection.csv','w') as f:
 w=csv.writer(f);w.writerow(['ref','state','x_mm','y_mm','deg','mark','mark_x','mark_y','mark_net'])
 for b in bom:
  ref=b['ref'];r=pos[ref];x,y=float(r['x']),float(r['y'])
  marker=next((p for p in pads if p['ref']==ref and p['number'] in ('1','A1')),None)
  fields=[marker[t] for t in ('number','x','y','net')] if marker else ['']*4
  w.writerow([ref,b['state'],x,y,r['angle'],*fields])
  if b['state']=='FIT':groups[(b['candidate'],b['footprint'])].append(ref)
  col={'FIT':'#45c7bc','DNP':'#f45652','LOOM':'#becca8','FEATURE':'#8faad6'}[b['state']]
  page.append(f'<g id="{ref}"><title>{ref} {html.escape(b["candidate"])}</title><circle cx="{x}" cy="{-y}" r=".39" fill="{col}"/>')
  if marker and b['state']=='FIT':page.append(f'<circle cx="{fields[1]}" cy="{-float(fields[2])}" r=".17" fill="#ffb053"/>')
  page.append(f'<text x="{x}" y="{-y-.54}">{ref}</text></g>')
  rows.append(f'<tr><td><a href="#{ref}">{ref}</a><td>{b["state"]}<td>{html.escape(r["value"])}<td>{x:g}<td>{y:g}<td>{r["angle"]}</tr>')
page.append('</svg><table><tr><th>REF<th>装配<th>器件<th>X<th>Y<th>°</tr>'+''.join(rows)+'</table>')
(a/'locator.html').write_text(''.join(page))
with open(a/'grouped.csv','w') as f:
 w=csv.writer(f);w.writerow(['per_board','refs','requirement_or_candidate','footprint','release'])
 for (v,fp),refs in sorted(groups.items()):w.writerow([len(refs),' '.join(refs),v,fp,'HOLD'])
print('FIT placements',sum(map(len,groups.values())))
print(len(pos),'locations',len(groups),'FIT groups')
