"""Export only verified special outcomes from the original native sessions.
Unconfirmed commands and contact-dependent recoveries remain explicitly excluded.
"""
import json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/actors';fighters=json.loads((O/'assets.json').read_text())['fighters'];records=[];recovery=[];shot=[];rush=[]
for f,name in enumerate(fighters):
 values=[]
 for n in (6,7):
  rows=[];start=2120+n*160
  for t in range(start,start+140,2):
   b=(R/f'build/mechanics-{name}/{t:06}.wram').read_bytes();rows.append((t-start,struct.unpack_from('<H',b,0xcab4)[0],struct.unpack_from('<H',b,0xcbb6)[0]))
  # Kano holds block before the final direction; B770 also labels block.
  command_end=12 if f==1 and n==6 else 0
  active=next(t for t,a,h in rows if t>=command_end and a==0xb770);ready=next(t for t,a,h in rows if t>active and a==0xb7ac)
  values.append(dict(start=active,recovery=ready-active,damage=120-min(h for t,a,h in rows)))
 # Sonya's old ring command did not produce a ring. Scorpion recovers after pull.
 recovery.append(values[0]['recovery'] if f in (0,1,2,4,5) else 0)
 shot.append(values[0]['damage'] if f in (0,1,2,4,5,6) else 0)
 rush.append(values[1]['damage'] if f in (0,1,4,6) else 0)
 records.append(dict(fighter=name,projectile=values[0],rush=values[1]))
assert recovery==[56,64,60,0,62,58,0],recovery
assert shot==[19,19,0,0,19,19,6] and rush==[23,23,0,0,23,0,19],(shot,rush)
(O/'special_reference.h').write_text('\n'.join('static const u8 mk_native_'+name+'[7] PROGMEM={'+','.join(map(str,v))+'};' for name,v in [('cast_recovery',recovery),('shot_damage',shot),('rush_damage',rush)])+'\n')
(O/'special-reference.json').write_text(json.dumps(dict(method='Unpatched action-state and health observations in native ROM captures; sampled every two video fields',records=records,cast_recovery=recovery,shot_damage=shot,rush_damage=rush,remaining=['Projectile release and travel','Rush travel and contact windows','Sonya ring command/capture','Scorpion pull-dependent recovery','Freeze and spear stun']),indent=2));print(recovery,shot,rush)
