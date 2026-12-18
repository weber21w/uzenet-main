"""Extract camera-independent locomotion from native 16.16 actor coordinates.

WRAM snapshots are little-endian words from Genesis Plus GX's serialized state.
Subtract the stationary opponent: the ROM rebases BOTH actors when scrolling.
Sprite bounds are not a reliable measure of either velocity or jump height.
"""
import collections,hashlib,json,struct
from pathlib import Path
from movement_header import header
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
m=json.loads((O/'assets.json').read_text())
def ram(folder,frame):return (R/'build'/folder/f'{frame:06d}.wram').read_bytes()
def word(b,o):return struct.unpack_from('<H',b,o)[0]
def fixed(b,o):return word(b,o)*65536+word(b,o+2)
def gap(b):return fixed(b,0xcb48)-fixed(b,0xcc48)
walk=[];movement=[];records=[]
for f,name in enumerate(m['fighters']):
 dirs=[];walk_records=[]
 for action,start,sign in [('backward',2122,-1),('forward',2202,1)]:
  bs=[ram('walk-'+name,t) for t in range(start-1,start+62)]
  # Horizontal art scale is 1/2. A Q4 destination unit is 1/16 pixel.
  delta=[(gap(b)-gap(a))*sign//8192 for a,b in zip(bs,bs[1:])]
  assert set(delta)<={0,12 if sign<0 else 15},(name,action,collections.Counter(delta))
  dirs.append(delta)
  walk_records.append(dict(action=action,capture='walk-'+name,start=start,end=start+61,q4=delta,mean_pixels_per_field=sum(delta)/16/62,source_hash=hashlib.sha256(b''.join(bs)).hexdigest()))
 walk.append(dirs)
 actions=[[list(s) for s in seq] for seq in m['movement_sequences'][f]]
 source_poses=[pose for pose,ticks,_ in actions[3] for _ in range(ticks)]
 samples=[];previous=ram('movement-'+name,2339);floor=fixed(previous,0xcb4c)
 for i,pose in enumerate(source_poses):
  b=ram('movement-'+name,2340+i);height=max(0,(floor-fixed(b,0xcb4c))*4//(7*65536))
  # An airborne physics update increments the native jump counter. The first
  # takeoff step has no horizontal displacement; the landing step does.
  moved=(word(b,0xcac2)!=word(previous,0xcac2) and (fixed(b,0xcb4c)<floor or fixed(previous,0xcb4c)<floor))
  samples.append([pose,1,height|(128 if moved else 0)]);previous=b
 runs=[]
 for pose,ticks,h in samples:
  if runs and runs[-1][0]==pose and runs[-1][2]==h:runs[-1][1]+=1
  else:runs.append([pose,1,h])
 actions[3]=runs;movement.append(actions)
 steps=sum(bool(s[2]&128) for s in samples)
 assert steps==40,(name,steps)
 # Independent diagonal reference verifies 3 source pixels per physics step.
 folder=f'physics-{name}-forward-clear';bs=[ram(folder,t) for t in range(2340,2410)]
 deltas=[gap(b)-gap(a) for a,b in zip(bs,bs[1:])]
 assert set(deltas)<={0,3*65536} and sum(deltas)==120*65536,(name,set(deltas))
 back=f'physics-{name}-backward-clear';back_bs=[ram(back,t) for t in range(2340,2410)]
 back_deltas=[gap(b)-gap(a) for a,b in zip(back_bs,back_bs[1:])]
 assert set(back_deltas)<={0,-3*65536} and sum(back_deltas)==-120*65536
 records.append(dict(fighter=name,walk=walk_records,jump_source_fields=len(samples),jump_world_pixels=60,jump_physics_steps=steps,jump_peak_pixels=max(s[2]&127 for s in samples),jump_heights=[s[2]&127 for s in samples],jump_moves=[int(bool(s[2]&128)) for s in samples],diagonal_capture=folder))
(O/'movement_assets.h').write_text(header(movement))
# Walking has only one nonzero speed per direction; retain every native hold
# as a bit instead of spending 868 flash bytes on repeated 12/15 values.
walk_masks=[]
for fighter in walk:
 masks=[]
 for direction,steps in enumerate(fighter):
  assert set(steps)<={0,12 if direction==0 else 15}
  masks.append([sum((int(t<len(steps) and bool(steps[t])) << bit) for bit,t in enumerate(range(byte*8,byte*8+8))) for byte in range(8)])
 for direction,steps in enumerate(fighter):
  assert [((masks[direction][t>>3]>>(t&7))&1)*(12 if direction==0 else 15) for t in range(62)]==steps
 walk_masks.append(masks)
(O/'physics_assets.h').write_text('/* Native walk holds, one bit per field; speeds 12/15 Q4. */\nstatic const u8 mk_walk_active[7][2][8] PROGMEM={'+','.join('{'+','.join('{'+','.join(map(str,d))+'}' for d in f)+'}' for f in walk_masks)+'};\n')

report=dict(rom_sha256=json.loads((R/'build/walk-kano/capture.json').read_text())['sha256'],horizontal_scale=[1,2],vertical_scale=[4,7],reference='Supplied enhanced Genesis ROM, not the arcade executable',runtime_clock='One source video field per Uzebox video field; source animation holds remain in the tables',fighters=records,remaining_approximations=['Crouching/airborne hurtboxes and point-blank attack variants','Special-move physics, block stun, chip damage, knockback and AI','Neutral jump artwork is reused for directional jumps','Stage boundaries and body separation'])
held=[word(ram('physics-kano-held-clear',t),0xcb4c) for t in range(2336,2500)]
report['held_up_takeoffs']=[2336+i for i in range(1,len(held)) if held[i]<104 and held[i-1]==104]
assert len(report['held_up_takeoffs'])>=3
(O/'physics-reference.json').write_text(json.dumps(report,indent=2))
print(json.dumps([{k:r[k] for k in ['fighter','jump_source_fields','jump_world_pixels','jump_peak_pixels']} for r in records],indent=2))
