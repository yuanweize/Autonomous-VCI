"""Generate p7 tables from the frozen harness drawing and check profile constants."""
from pathlib import Path
import json,csv,re
m=Path(__file__).resolve().parents[1]; c=m.parent
rows=list(csv.DictReader((c/'DFM/harness/loom-e5.csv').open()))
t=json.loads((c/'fit/harness/FIT-TAIL13.json').read_text())
fw=(c/'hostlink/core/vl_profile.c').read_text()
assert len(rows)==16 and all(int(row['host'])==i for i,row in enumerate(rows,1))
assert [int(r['host']) for r in rows if r['tail_e5']=='YES']==t['cavities_wired']==[1,2,3,5,6,7,8,10,11,12,13,14,16]
pairs={2:'B+',10:'B-',6:'A+',14:'A-',3:'RX+',11:'RX-',12:'TX+',13:'TX-'}
colors='VT OG WH - BK YE PK LTBU - BN BU GY LTVT GN - RD'.split()
for key,pf,ohm,n in [('F11','bmw_f',91000,9),('BENCH','bench',39000,12)]:
 line=next(l for l in fw.splitlines() if '{"'+pf+'",' in l)
 assert str(ohm)+',' in line and '500000' in line and rows[0][key]==str(ohm)+'R to H16'
 assert sum(r[key]!='OPEN' for r in rows)==n+1
 with (m/'review'/(key+'.csv')).open('w') as f:
  w=csv.writer(f,lineterminator='\n')
  w.writerow(['H','fixed_pad','net','tail_color','exit_row','enter_PCB','route_mm_not_cut','x_exit','x_pad','adapter_destination','adapter_pair_only','service'])
  for i,r in enumerate(rows,1):
   active=r['tail_e5']=='YES'; dest=r[key]
   assert r['pcb']=='J'+str(100+i)
   if not active: assert dest=='OPEN'
   if key=='F11' and i!=1: assert dest==('D4+D5' if i==5 else 'D'+str(i) if i in (3,6,8,11,12,13,14,16) else 'OPEN')
   if key=='BENCH' and active and i!=1: assert dest=='F'+str(i)
   x=(i-1)%8-3.5
   w.writerow(['H'+str(i),r['pcb'],r['net'],colors[i-1],'low' if i<9 else 'high',('bottom' if i<9 else 'top') if active else '-',t['wire_length_plug_to_pad_mm'].get(str(i),'-'),x*4,x*5,dest,pairs.get(i,'-') if dest!='OPEN' else '-','EMPTY' if dest=='OPEN' else 'local ID' if i==1 else '0.50 mm2'])
 print(key,ohm,n,'PASS')
