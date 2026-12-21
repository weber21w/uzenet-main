"""Independent checks against executed original targeting and projectile records."""
import csv,hashlib,json,struct
from next_special_data import R,load,special_rows,word
from export_special_impacts import impact
O=R/'build/recovered-combat';data=json.loads((O/'dhalsim.json').read_text());blob=(O/'dhalsim.bin').read_bytes()
target_cases=[]
for label in ('near','far'):
 for c,offset in zip(load(R/f'build/reference-timing/dhalsim-behavior-{label}')[-4:],(74,-74,160,-149)):
  seq=special_rows(c);first=seq[0]['a'];moving=next(r['a'] for r in seq if r['a'][7]==4)
  target=word(seq[0]['b'],9)+offset
  expected=((target-word(moving,9))*16)&65535
  assert word(moving,50)==expected,(label,c['profile'],word(moving,50),expected)
  target_cases.append(dict(fixture=label,profile=c['profile'],opponent_x=word(seq[0]['b'],9),target_x=target,velocity_8_8=struct.unpack_from('<h',moving,50)[0]))
rows=list(csv.reader((R/'build/reference-timing/dhalsim-specials-whiff/projectiles.csv').open()));count=0
for case in range(9):
 shot=[r for r in rows if (int(r[0])-2400)//720==case]
 for age,r in enumerate(shot):
  pointer=struct.unpack_from('<H',blob,data['shot_offset']+case*512+age*2)[0];record=blob[pointer:pointer+23]
  raw=bytes.fromhex(r[4]);v=impact(raw);obj=bytes.fromhex(r[3])
  assert record[:13]==bytes(v[:8]+[v[12]]+v[8:12])
  assert record[13:17]==raw[:4] and struct.unpack_from('<H',record,17)[0]==word(obj,50)
  assert record[20]==len(shot);count+=1
contacts=[]
for c in load(R/'build/reference-timing/dhalsim-behavior-near')[9:12]:
 seq=special_rows(c);hp=144;hits=0
 for r in seq:
  new=word(r['b'],62)
  if new<hp:hits+=1
  hp=new
 assert hits==3+5*(c['profile']-42)
 contacts.append(dict(profile=c['profile'],captured_hits=hits,fixture='near; counts depend on spacing'))
for path,sha in data['source_sha256'].items():assert hashlib.sha256((R/path).read_bytes()).hexdigest()==sha,path
report=dict(passed=True,target_cases=target_cases,projectile_update_records=count,inferno_contacts=contacts,source_sha256=data['source_sha256'],export_sha256=hashlib.sha256(blob).hexdigest(),limitations=['Target offsets and motion are scaled to the narrower port arena; its wall clamp still applies.','Yoga Fire/Flame/Blast artwork remains the compact placeholder effect.','Yoga Strike anti-air grab and exact projectile-clash priorities remain separate recovery work.'])
(R/'build/audio-fifo/dhalsim-source-checks.json').write_text(json.dumps(report,indent=2));print('PASS:',len(target_cases),'original target velocities;',count,'projectile records; Inferno 3/8/13 hits')
