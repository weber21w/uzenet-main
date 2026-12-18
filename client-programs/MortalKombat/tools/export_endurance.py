"""Export only opponent identities established by native initialization and KOs."""
import json
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
native=[0,1,5,6,2,3,4];rows=[];records=[]
boss=json.loads((O/'bosses.json').read_text());packing=json.loads((O/'throw-victim-pack.json').read_text())
assert boss['base']+4*packing['record_stride']<=boss['limit'],'Endurance caches overlap resident announcer audio'
for player in range(7):
 row=[]
 for match in (7,8,9):
  r=json.loads((R/f'build/endurance-detail-{player}-{match}/trace.json').read_text())
  assert r['ko'] is not None and r['second'] is not None
  second=r['trace'][r['second']]
  assert second[0]==native[player] and second[2:4]==[73,120]
  pair=[native.index(r['first']),native.index(second[1])]
  assert player not in pair
  hidden=next(t for t in range(r['ko'],r['second']) if r['trace'][t][1]==9)
  row.extend(pair);records.append(dict(player=player,match=match,pair=pair,health_carried=True,entrance_fields=r['second']-r['ko'],body_disappears=hidden-r['ko'],hidden_fields=r['second']-hidden))
 rows.append(row)
(O/'endurance_assets.h').write_text('static const u8 mk_endurance_opponents[7][6] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in rows)+'};\n')
(O/'endurance-reference.json').write_text(json.dumps(dict(cases=records,opponents=rows,native_wait_ticks=40,native_wait_routine='0x637a',entrance_horizontal_q4=18,remaining='Runtime now hides the corpse and waits before a 2.25 source-pixel inward jump. Signed offscreen roots now match viewport -30/+350. Directional artwork, vertical timing and global scheduler stalls still differ.'),indent=2))
print(rows)
