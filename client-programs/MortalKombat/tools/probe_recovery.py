"""Capture nonlethal native knockdown and recovery using real P2 inputs."""
import json,struct
from pathlib import Path
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
records=[]
for fighter in json.loads((O/'assets.json').read_text())['fighters']:
 for move in ('uppercut','sweep'):
  events=[e for e in json.loads((R/f'build/combat-{fighter}-inputs.json').read_text()) if e['start']<2050]
  if move=='uppercut':events.append(dict(start=2110,end=2140,buttons=[5],port=1))
  events.append(dict(start=2120,end=2124,buttons=[5,1] if move=='uppercut' else [7,8],port=1))
  patches=[dict(frame=2100,wram_offset=a,value=v) for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,482),(0xcc4a,0))]
  name=f'recovery-native-{fighter}-{move}'
  capture(end=2280,start=2100,every=1,output=name,inputs=events,patches=patches,vdp=True)
  trace=[]
  for t in range(2100,2280):
   b=(R/f'build/{name}/{t:06}.wram').read_bytes()
   trace.append([struct.unpack_from('<H',b,a)[0] for a in (0xcab6,0xcab4,0xcaf6,0xcb48,0xcb4a,0xcb4c,0xcb4e)])
  contact=next(t for t,row in enumerate(trace) if row[0]<120)
  ready=next(t for t in range(contact+1,len(trace)) if trace[t][1]==trace[0][1])
  records.append(dict(fighter=fighter,move=move,contact=contact,ready=ready,trace=trace,folder=name))
  print(fighter,move,contact,ready,flush=True)
(O/'recovery-reference.json').write_text(json.dumps(dict(rom_sha256=EXPECTED,columns=['health','dispatch','pose','x','xf','y','yf'],cases=records),indent=2))
