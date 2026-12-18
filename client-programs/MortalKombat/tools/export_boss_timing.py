"""Extract boss travel and controlled cast timing from native process/VDP captures."""
import json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/actors';cases=[]
for name,fighter,expected in [('goro',7,72),('shang',8,63)]:
 samples=[]
 for p in sorted((R/f'build/{name}-native').glob('*.wram')):
  w=struct.unpack('<32768H',p.read_bytes())
  if w[0xcc80//2]!=fighter:continue # Shang's morphed Goro is a separate move.
  v=(w[0xce40//2]<<16)|w[0xce42//2]
  if v&0x80000000:v-=1<<32
  if v:samples.append(dict(frame=int(p.stem),velocity_q16=v))
 velocities={abs(s['velocity_q16'])*8//65536 for s in samples}
 assert velocities=={expected},(name,velocities)
 cases.append(dict(boss=name,velocity_q4=expected,samples=samples))
casts=[]
for name in ('goro','shang'):
 trace=[struct.unpack('<32768H',(R/f'build/{name}-cast-timing/{t:03}.wram').read_bytes()) for t in range(180)]
 def pc(w):
  sp=w[0xcb94//2]//2
  return w[sp+30]*65536+w[sp+31]
 start=next(t for t,w in enumerate(trace) if w[0xcbf6//2]==0x22d8) if name=='goro' else 0
 end=next(t for t in range(start+1,len(trace)) if (pc(trace[t])==0xe534 if name=='goro' else trace[t][0xcbfc//2]!=0x108))
 releases=[t-start for t in range(start,end) if trace[t][0xcd9a//2]==3 and (t==start or trace[t-1][0xcd9a//2]!=3)]
 moving=next(t for t in range(start,end) if trace[t][0xce40//2])
 charge=moving-start-releases[0]
 casts.append(dict(boss=name,start=start,end=end,fields=end-start,releases=releases,charge_fields=charge,source=f'build/{name}-cast-timing',method='Process return PC, object lifecycle and actual VDP fields; stale velocity is not an active shot'))
assert [(c['fields'],c['releases'],c['charge_fields']) for c in casts]==[(60,[13],0),(108,[26,67],21)]
(O/'boss-timing-reference.json').write_text(json.dumps(dict(projectiles=cases,casts=casts,remaining='Two-to-four skull counts are measured in boss-bursts-reference.json. Cast interruption, other boss attacks, collision-dependent scheduler stalls and morph timing still need matching.'),indent=2))
h='static const u8 mk_boss_shot_speed[2] PROGMEM={'+','.join(str(c['velocity_q4']) for c in cases)+'};\n'
h+='static const u8 mk_boss_cast_fields[2] PROGMEM={60,108};\nstatic const u8 mk_boss_cast_release[2] PROGMEM={13,26};\n#define MK_SHANG_SECOND_SHOT 67\n#define MK_SHANG_SHOT_CHARGE 21\n'
(O/'boss_timing.h').write_text(h)
print(casts)
