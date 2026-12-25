#!/usr/bin/env python3
"""Export the r19 reference indexes from the frozen PCB and schematic, without saving either.

Requires KiCad 10 (tested 10.0.8), kicad-cli and its Python pcbnew module.
Run from repository root with /usr/bin/python3 tools/export_reference_pinmap.py [--check].
"""
import argparse
import collections
import csv
import hashlib
import html
import io
import json
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

import pcbnew as k

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / 'integration/candidates/I4-E5-M4'
PCB = BASE / 'integration/board/i4.kicad_pcb'
SCH = PCB.with_suffix('.kicad_sch')
PIN_HINTS = PCB.parent / 'pads.csv'
OUT = ROOT / 'docs/reference'
BOARD_HASH = 'bfe6cb254f51b77f799079a970da4653c1c5bde7725cd220cd322ca711eafb30'
SCH_HASH = '0e03d7aadbacbc8c8a547843b9c94f9e2d25737e936d8f4db50bd684f787d439'


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def nat(s):
    return tuple(int(t) if t.isdigit() else t.casefold() for t in re.split(r'(\d+)', s))


def num(x):
    return f'{x / 1e6:.6f}'.rstrip('0').rstrip('.') or '0'


def xy(obj):
    p = obj.GetPosition()
    return (p.x / 1e6, p.y / 1e6)


def fmt(p):
    return f'{p:.6f}'.rstrip('0').rstrip('.') or '0'


def grid(x, y):
    """Columns A-F: x=70..130; rows 1-8: y=47.8..120.0, top-view coordinates."""
    return chr(65 + min(5, max(0, int((x - 70) // 10)))) + str(1 + min(7, max(0, int((y - 47.8) // 10))))


def csv_text(fields, rows):
    f = io.StringIO(newline='')
    w = csv.DictWriter(f, fieldnames=fields, lineterminator='\n')
    w.writeheader(); w.writerows(rows)
    return f.getvalue()


def scope(ref, pad):
    if pad.GetAttribute() == k.PAD_ATTRIB_NPTH:
        return 'mechanical_non_plated_hole'
    if not pad.GetNumber():
        return 'paste_only_graphic'
    if ref.startswith('TP'):
        return 'designated_internal_testpoint'
    if re.fullmatch(r'J1\d\d', ref):
        return 'fixed_tail_land'
    if ref == 'J1':
        return 'usb_connector_contact_or_shield'
    return 'component_pad_not_testpoint'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='check files instead of writing')
    args = parser.parse_args()
    assert digest(PCB) == BOARD_HASH and digest(SCH) == SCH_HASH, 'frozen design source changed'
    # CLI reads the embedded schematic symbols; export to temporary directory only.
    with tempfile.TemporaryDirectory(prefix='vci-pinmap-') as td:
        netlist = Path(td) / 'netlist.xml'
        subprocess.run(['kicad-cli', 'sch', 'export', 'netlist', '--format', 'kicadxml', '--output', str(netlist), str(SCH)], check=True)
        xml = ET.parse(netlist)
    sch = {}
    for net in xml.findall('.//nets/net'):
        for node in net.findall('node'):
            key = node.get('ref'), node.get('pin')
            value = (net.get('name'), node.get('pinfunction', ''), node.get('pintype', ''))
            assert key not in sch or sch[key] == value, key
            sch[key] = value
    board = k.LoadBoard(str(PCB))
    assert board.GetCopperLayerCount() == 6
    fps = sorted(board.GetFootprints(), key=lambda f: nat(f.GetReference()))
    copper = [k.F_Cu, k.In1_Cu, k.In2_Cu, k.In3_Cu, k.In4_Cu, k.B_Cu]
    pad_rows, fp_rows, silk_rows = [], [], []
    actual = collections.Counter()
    pcb_unique = {}
    attrs = {k.PAD_ATTRIB_PTH:'PTH', k.PAD_ATTRIB_SMD:'SMD', k.PAD_ATTRIB_CONN:'CONN', k.PAD_ATTRIB_NPTH:'NPTH'}
    for fp in fps:
        ref = fp.GetReference(); p0 = fp.GetPosition(); pads = sorted(fp.Pads(), key=lambda p:(nat(p.GetNumber()),p.GetPosition().x,p.GetPosition().y))
        printed = fp.Reference().IsVisible() and fp.Reference().GetLayer() in (k.F_SilkS,k.B_SilkS)
        fp_rows.append(dict(ref=ref, value=fp.GetValue(), footprint=fp.GetFPIDAsString(), side='B' if fp.IsFlipped() else 'F', origin_x_mm=num(p0.x),origin_y_mm=num(p0.y), kicad_rotation_deg=fmt(fp.GetOrientationDegrees()), grid=grid(*xy(fp)), pad_objects=len(pads), dnp='yes' if fp.IsDNP() else 'no', reference_printed='yes' if printed else 'no'))
        if printed:
            r=fp.Reference(); pp=r.GetPosition(); silk_rows.append(dict(layer=board.GetLayerName(r.GetLayer()),kind='reference',text=r.GetText(),ref=ref,x_mm=num(pp.x),y_mm=num(pp.y)))
        duplicate = collections.Counter()
        for pad in pads:
            n=pad.GetNumber(); name=pad.GetNetname(); p=pad.GetPosition(); key=(ref,n); duplicate[n]+=1
            found=sch.get(key, ('','',''))
            if n:
                assert key in sch and found[0]==name, (key,found,name)
                assert key not in pcb_unique or pcb_unique[key]==name
                pcb_unique[key]=name
                actual[(ref,n,'NC' if name.startswith('unconnected-') else name.lstrip('/'),round(p.x/1e6-100,5),round(100-p.y/1e6,5))]+=1
            else:
                assert not name and (pad.GetAttribute()==k.PAD_ATTRIB_NPTH or (pad.IsOnLayer(k.F_Paste) and not any(pad.IsOnLayer(layer) for layer in copper))), (ref,pad.GetAttribute())
            status='explicit_nc' if name.startswith('unconnected-') else 'named_net' if name else 'no_electrical_net'
            pad_rows.append(dict(ref=ref,pad_number=n,pad_instance=duplicate[n],value=fp.GetValue(),net=name,connection=status, symbol_pin_name=found[1],symbol_pin_type=found[2],pad_attribute=attrs[pad.GetAttribute()],locator_kind=scope(ref,pad),side='B' if fp.IsFlipped() else 'F',x_mm=num(p.x),y_mm=num(p.y),grid=grid(*xy(pad)),design_x_mm=fmt(p.x/1e6-100),design_y_mm=fmt(100-p.y/1e6),size_x_mm=num(pad.GetSize().x),size_y_mm=num(pad.GetSize().y),rotation_deg=fmt(pad.GetOrientationDegrees()),drill_x_mm=num(pad.GetDrillSize().x),drill_y_mm=num(pad.GetDrillSize().y),copper_layer_set=';' .join(board.GetLayerName(l) for l in copper if pad.IsOnLayer(l)) if pad.GetAttribute()!=k.PAD_ATTRIB_NPTH else '',mask_layers=';'.join(board.GetLayerName(l) for l in (k.F_Mask,k.B_Mask) if pad.IsOnLayer(l)),paste_layers=';'.join(board.GetLayerName(l) for l in (k.F_Paste,k.B_Paste) if pad.IsOnLayer(l))))
    assert set(pcb_unique)==set(sch), 'schematic/PCB numbered keys differ'
    with PIN_HINTS.open(newline='') as f:
        hints=collections.Counter((r['ref'],r['number'],r['net'],float(r['x']),float(r['y'])) for r in csv.DictReader(f))
    assert hints==actual,'pads.csv differs in physical pad/net/coordinate multiset'
    for d in board.GetDrawings():
        if d.GetClass()=='PCB_TEXT' and d.GetLayer() in (k.F_SilkS,k.B_SilkS):
            p=d.GetPosition(); silk_rows.append(dict(layer=board.GetLayerName(d.GetLayer()),kind='board_text',text=d.GetText(),ref='',x_mm=num(p.x),y_mm=num(p.y)))
    silk_rows.sort(key=lambda r:(r['layer'],float(r['y_mm']),float(r['x_mm']),r['text']))
    nets=collections.defaultdict(list)
    for r in pad_rows:
        if r['net']: nets[r['net']].append(r)
    net_rows=[]
    for net, rows in sorted(nets.items()):
        unique=sorted(set((r['ref'],r['pad_number']) for r in rows),key=lambda p:(nat(p[0]),nat(p[1])))
        net_rows.append(dict(net=net,connection=rows[0]['connection'],unique_pin_count=len(unique),physical_pad_count=len(rows),endpoints=';'.join(f'{r}.{p}' for r,p in unique)))
    output = {
        'data/pad-map.csv': csv_text(list(pad_rows[0]),pad_rows),
        'data/net-index.csv': csv_text(list(net_rows[0]),net_rows),
        'data/footprint-locations.csv': csv_text(list(fp_rows[0]),fp_rows),
        'data/silkscreen-text.csv': csv_text(list(silk_rows[0]),silk_rows),
    }
    count=collections.Counter(r['connection'] for r in pad_rows)
    attrs_count=collections.Counter(r['locator_kind'] for r in pad_rows)
    stats={'revision':'I4-E5 r19','pcb_sha256':digest(PCB),'schematic_sha256':digest(SCH),'source_pads_csv_sha256':digest(PIN_HINTS),'kicad_python_version':k.Version(),'footprints':len(fps),'physical_pad_objects':len(pad_rows),'numbered_pad_objects':sum(bool(r['pad_number']) for r in pad_rows),'unnumbered_paste_only':attrs_count['paste_only_graphic'],'mechanical_npth':attrs_count['mechanical_non_plated_hole'],'schematic_unique_numbered_pin_keys':len(sch),'pcb_unique_numbered_pin_keys':len(pcb_unique),'repeated_named_pad_instances':sum(bool(r['pad_number']) for r in pad_rows)-len(pcb_unique),'schematic_to_pcb_missing':0,'schematic_to_pcb_extra':0,'schematic_to_pcb_net_mismatches':0,'pads_csv_multiset_mismatches':0,'distinct_nonempty_net_names_including_nc':len(net_rows),'explicit_nc_net_names':sum(n['connection']=='explicit_nc' for n in net_rows),'physical_pad_connection_counts':dict(sorted(count.items())),'locator_kind_counts':dict(sorted(attrs_count.items())),'printed_footprint_reference_texts':sum(r['kind']=='reference' for r in silk_rows),'board_level_stroke_texts':sum(r['kind']=='board_text' for r in silk_rows),'board_level_silk_shapes':sum(d.GetClass()=='PCB_SHAPE' and d.GetLayer() in (k.F_SilkS,k.B_SilkS) for d in board.GetDrawings()),'board_side_counts':dict(sorted(collections.Counter(r['side'] for r in fp_rows).items()))}
    assert (len(fps),len(pad_rows),len(sch),len(net_rows))==(184,638,595,163)
    assert stats['numbered_pad_objects']==612 and stats['mechanical_npth']==6 and stats['unnumbered_paste_only']==20
    assert stats['explicit_nc_net_names']==47
    output['images/board-location-map.svg']=board_svg(board, fps, pad_rows)
    stats['generated_sha256']={name:hashlib.sha256(buf.encode()).hexdigest() for name,buf in sorted(output.items())}
    output['data/pinmap-audit.json']=json.dumps(stats,ensure_ascii=False,indent=2,sort_keys=True)+'\n'
    for name,value in output.items():
        f=OUT/name
        if args.check:
            assert f.read_bytes()==value.encode(), f'generated reference differs: {name}'
        else:
            f.parent.mkdir(parents=True,exist_ok=True); f.write_bytes(value.encode())
    print(json.dumps({k:v for k,v in stats.items() if k!='generated_sha256'},ensure_ascii=False,indent=2))
    print('PASS: frozen sources unchanged; all 595 schematic pins and 612 numbered physical pad coordinates/net assignments agree')


def board_svg(board, fps, pad_rows):
    # Fixed top-view axes, bottom view flips X. Exact 14 Edge.Cuts segments and pad centres;
    # circles and text are locator annotations, NOT manufacturing artwork.
    x0,y0=70,47.8
    unit=8.2
    width,height=1280,790
    front,back=(70,112),(705,112)
    outline=[d for d in board.GetDrawings() if d.GetLayer()==k.Edge_Cuts]
    assert len(outline)==14 and all(d.GetShapeStr()=='Line' for d in outline)
    segments=[((d.GetStart().x/1e6,d.GetStart().y/1e6),(d.GetEnd().x/1e6,d.GetEnd().y/1e6)) for d in outline]
    def chain():
        # endpoints are exact integer nanometres converted to mm, find closed chain
        edges=list(segments); a,b=edges.pop(0); path=[a,b]
        while edges:
            for i,(l,r) in enumerate(edges):
                if l==path[-1]: path.append(r); edges.pop(i); break
                if r==path[-1]: path.append(l); edges.pop(i); break
            else: raise AssertionError('open edge geometry')
        assert path[-1]==path[0]; return path
    polygon=chain()
    esc=html.escape
    a=['<svg xmlns="http://www.w3.org/2000/svg" width="1280" height="790" viewBox="0 0 1280 790" role="img" aria-labelledby="title desc">','<title id="title">I4-E5 r19 board location map</title>','<desc id="desc">Top view and physically flipped back view with true CAD reference positions, labelled testpoints and fixed-tail rows.</desc>','<style>text{font-family:system-ui,sans-serif}.label{paint-order:stroke;stroke:#0d1926;stroke-width:2.4px;stroke-linejoin:round}.sub{fill:#a6bccf}.small{font-size:11px}</style>','<rect width="1280" height="790" rx="12" fill="#0d1926"/>','<text x="44" y="42" fill="#f2f6ff" font-weight="700" font-size="25">I4-E5 R19  /  REFERENCE LOCATION MAP</text>','<text x="44" y="68" fill="#a6bccf" font-size="14">Native KiCad positions · millimetres · antenna edge up · labels are documentation overlays</text>']
    def mp(x,y,side):
        ox,oy=front if side=='F' else back
        return ox+(x-x0 if side=='F' else 130-x)*unit, oy+(y-y0)*unit
    def line(x1,y1,x2,y2,stroke,w=1,dash=''):
        a.append(f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="{stroke}" stroke-width="{w}"'+(f' stroke-dasharray="{dash}"' if dash else '')+'/>')
    def txt(x,y,text,colour='#e9f4ff',size=10,anchor='middle',bold=False):
        a.append(f'<text x="{x:.2f}" y="{y:.2f}" fill="{colour}" font-size="{size}" text-anchor="{anchor}" {"font-weight=\"700\"" if bold else ""} class="label">{esc(text)}</text>')
    for side,(ox,oy) in [('F',front),('B',back)]:
        title='FRONT · component / USB-C side' if side=='F' else 'BACK · physically flipped view'
        txt(ox+246,96,title,'#8de6da',17,bold=True)
        pts=' '.join(f'{x:.2f},{y:.2f}' for x,y in (mp(*p,side) for p in polygon))
        a.append(f'<polygon points="{pts}" fill="#182a38" stroke="#80a6b8" stroke-width="2"/>')
        # Axis labels follow native front-view coordinates even on flipped view.
        for i in range(7):
            x=x0+i*10; xx, yy=mp(x,y0,side); line(xx,oy,xx,oy+72.2*unit,'#315066',0.8,'3 4')
            if i<6:
                gx,gy=mp(x+5,y0,side); txt(gx,oy+14,chr(65+i),'#a6bccf',10)
        for i in range(8):
            y=y0+i*10; xx,yy=mp(x0,y,side); line(ox,yy,ox+60*unit,yy,'#315066',0.8,'3 4'); txt(ox-14,yy+12,str(i+1),'#a6bccf',10)
        for r in pad_rows:
            kind=r['locator_kind']; x,y=mp(float(r['x_mm']),float(r['y_mm']),side)
            if side=='B' and kind not in ('fixed_tail_land','mechanical_non_plated_hole'): continue
            if kind=='paste_only_graphic': continue
            col='#7fadb7'; rad=1.1
            if kind=='mechanical_non_plated_hole': col='#536981'; rad=float(r['drill_x_mm'])*unit/2
            elif kind=='fixed_tail_land': col='#f5cb6b' if r['connection']!='explicit_nc' else '#7893a8'; rad=5.5
            elif kind=='designated_internal_testpoint': col='#fa9eb1';rad=4
            elif kind=='usb_connector_contact_or_shield': col='#a8a6ff';rad=2
            elif r['connection']=='explicit_nc': col='#506d82'
            a.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{rad:.2f}" fill="{col}" opacity="0.92"><title>{esc(r["ref"]+"."+r["pad_number"]+" / "+r["net"])}</title></circle>')
            if kind=='fixed_tail_land': txt(x,y-8,r['ref'][2:],'#f5cb6b',10,bold=True)
        if side=='F':
            placed=[]
            # Crowded components use small anchor markers with non-overlapping approximate labels.
            priority=lambda f: (0 if f.GetReference().startswith(('U','J','TP','H','T','K','F','L','Q')) else 1,nat(f.GetReference()))
            for fp in sorted(fps,key=priority):
                ref=fp.GetReference(); x,y=mp(*xy(fp),side)
                if re.fullmatch(r'J1\d\d', ref):continue
                if ref.startswith('TP'):
                    off=22 if ref in ('TP1','TP2','TP3','TP4','TP5','TP9') else -20
                    lx=x+off;ly=y+3
                    line(x,y,lx-(7 if off>0 else -7),ly-3,'#da7794',0.6);txt(lx,ly,ref,'#fa9eb1',8,bold=True);continue
                colour='#b4dae5' if priority(fp)[0] else '#afc1cb'; size=8 if priority(fp)[0] else 7
                tw=len(ref)*size*.62+2; th=size+2
                a.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="1.7" fill="{colour}"><title>{esc(ref+" "+fp.GetValue())}</title></circle>')
                # Anchor labels, try cardinal/directed offsets, avoid existing annotation bounds.
                choices=[(0,-6),(0,10),(10,2),(-10,2),(14,-7),(-14,-7),(14,12),(-14,12),(0,-16),(0,20),(22,0),(-22,0),(20,18),(-20,18)]
                for dx,dy in choices:
                    lx,ly=x+dx,y+dy; box=(lx-tw/2,ly-th,lx+tw/2,ly+2)
                    if box[0]<ox or box[2]>ox+492 or box[1]<oy or box[3]>oy+592:continue
                    if any(box[0]<q[2] and box[2]>q[0] and box[1]<q[3] and box[3]>q[1] for q in placed):continue
                    placed.append(box); line(x,y,lx,ly-3,'#567282',.5);txt(lx,ly,ref,colour,size,bold=priority(fp)[0]==0);break
            txt(ox+246,oy+72.2*unit+22,'J101–J116 fixed-tail lands · bottom edge','#a6bccf',11)
        else:
            xx, yy=mp(105.5,53.5,side); a.append(f'<rect x="{xx-16:.2f}" y="{yy-17:.2f}" width="32" height="34" fill="none" stroke="#f5cb6b" stroke-dasharray="2 3"/>'); txt(xx,yy+35,'ENIG mark (not TP)','#f5cb6b',10)
            txt(ox+246,oy+72.2*unit+22,'Physical backside: land order reads right-to-left','#a6bccf',11)
            txt(ox+246,oy+230,'No back-side populated bodies','#a6bccf',13)
            txt(ox+246,oy+249,'See actual PCB renders for the production legend','#a6bccf',11)
    a.append('<text x="44" y="758" fill="#a6bccf" font-size="12">Legend:</text>')
    for x,col,lab in [(110,'#fa9eb1','Internal test pad'),(290,'#f5cb6b','Tail land'),(450,'#a8a6ff','USB contact'),(620,'#7fadb7','Component pad'),(835,'#536981','NPTH'),(970,'#506d82','NC / isolated label')]:
        a.append(f'<circle cx="{x}" cy="754" r="4" fill="{col}"/><text x="{x+10}" y="758" fill="#a6bccf" font-size="12">{lab}</text>')
    a.append('<text x="44" y="778" fill="#a6bccf" font-size="10">Reference locator only: pad-map.csv and footprint-locations.csv are exhaustive; overlay symbols are not pad copper extents or manufacturing dimensions. No live-vehicle use.</text></svg>\n')
    return '\n'.join(a)

if __name__=='__main__':
    main()
