"""Capture selected victims of true P2 sweeps outside the knee threshold."""
import json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
for fighter in json.loads((O/'assets.json').read_text())['fighters']:
 events=[e for e in json.loads((R/f'build/combat-{fighter}-inputs.json').read_text()) if e['start']<2050]
 events.append(dict(start=2120,end=2124,buttons=[7,8],port=1))
 patches=[dict(frame=2100,wram_offset=a,value=v) for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,498),(0xcc4a,0))]
 folder='true-sweep-recovery-'+fighter
 complete=R/'build'/folder/'capture.json'
 if not complete.exists() or len(json.loads(complete.read_text())['frames'])!=180:
  capture(end=2280,start=2100,every=1,output=folder,inputs=events,patches=patches,vdp=True)
 trace=[]
 for t in range(2100,2280):
  b=(R/f'build/{folder}/{t:06}.wram').read_bytes()
  row={n:struct.unpack_from('<H',b,a)[0] for n,a in [('health',0xcab6),('dispatch',0xcab4),('pose',0xcaf6),('x',0xcb48),('xf',0xcb4a),('y',0xcb4c),('yf',0xcb4e),('opponent_x',0xcc48),('opponent_xf',0xcc4a),('attacker_action',0xcbfc),('sound',0xfa32),('bank',0xfa58)]};row['field']=t-2100;trace.append(row)
 assert any(r['attacker_action']==0x106 for r in trace[20:25]) and not any(r['attacker_action']==0x10f for r in trace[20:30]),fighter
 contact=next(i for i,r in enumerate(trace) if r['health']<120);idle=trace[0]['dispatch'];ready=next(t for t in range(contact+12,len(trace)-8) if all(r['dispatch']==idle for r in trace[t:t+8]))
 assert 120-min(r['health'] for r in trace)==15,(fighter,'damage')
 events=[r for i,r in enumerate(trace) if i and (r['sound'],r['bank'])!=(trace[i-1]['sound'],trace[i-1]['bank'])]
 c=dict(fighter=fighter,folder=folder,contact=contact,ready=ready,fields=ready-contact,trace=trace,events=events);cases.append(c)
 (O/'sweep-recovery-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,method='Selected P1 victims, real three-button P2 Back+Kick at gap 56 source pixels; native action $106 verified',cases=cases),indent=2))
 print(fighter,contact,ready,'sounds',[(r['field']-contact,r['sound']) for r in events],flush=True)
(O/'sweep-recovery-reference.json').write_text(json.dumps(dict(source_sha256=EXPECTED,method='Selected P1 victims, real three-button P2 Back+Kick at gap 56 source pixels; native action $106 verified',cases=cases),indent=2))
