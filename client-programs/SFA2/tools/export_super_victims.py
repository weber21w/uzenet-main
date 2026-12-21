"""Executed super victim recoil/physics evidence; excludes damage/RNG equivalence."""
import csv,hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
rompath=ROOT/'assets/Street Fighter Alpha 2 (USA).sfc';rom=rompath.read_bytes()
def w(b,p):return int.from_bytes(b[p:p+2],'little')
def h(b):return w(b,76)*256-int.from_bytes(b[11:14],'little')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
proof={str(rompath.relative_to(ROOT)):sha(rompath)};vectors=[];starts=[];counts={};directions=0;rolls=[]
for name in ('ryu','ken'):
 folder=ROOT/f'build/reference-timing/super-victims-{name}'
 initial=(folder/'initial.wram').read_bytes();assert initial[0x7a2]==(name=='ken') and initial[0xa22]==(name=='ryu')
 pending={}
 for t,pc,raw in csv.reader((folder/'reaction-physics.csv').open()):
  b=bytes.fromhex(raw)
  if pc in ('c1fb54','c1fbd6','c1ef44'):pending[pc]=b;continue
  before=pending.pop({'c1fb98':'c1fb54','c1fc0c':'c1fbd6','c1f293':'c1ef44'}[pc])
  vx,vy,ax,ay=struct.unpack_from('<hhhh',before,50)
  if pc!='c1f293':
   index=before[69]&63;table=0x1fa8bc if pc=='c1fb98' else 0x1fab5c
   xx,aa,yy,gg=struct.unpack_from('<hhhh',rom,table+index*8)
   if not before[37]:xx=-xx;aa=-aa
   assert struct.unpack_from('<hhhh',b,50)==(xx,yy,aa,gg)
   if pc=='c1fb98':starts.append([index,b[67],int(not b[37]),xx,yy,gg])
  elif before[5]==2:
   assert not ax
   assert int.from_bytes(b[8:11],'little')==(int.from_bytes(before[8:11],'little')+vx)&0xffffff
   assert int.from_bytes(b[11:14],'little')==(int.from_bytes(before[11:14],'little')-vy)&0xffffff
   assert struct.unpack_from('<hhhh',b,50)==(vx,vy+ay,ax,ay)
   phase=6 if before[66]==4 and before[7]==14 else 1 if before[7]==6 else 0
   vectors.append([before[69]&63,before[67],phase,h(before),vx,vy,max(0,h(b)),vy+ay])
 rows=[(int(r[0]),bytes.fromhex(r[1]),bytes.fromhex(r[2])) for r in csv.reader((folder/'impact-steps.csv').open())]
 hits=[0]*6;old={};roll=[]
 for t,a,b in rows:
  phase=(t-2400)//360;hp=w(b,62)
  if hp<old.get(phase,hp):hits[phase]+=1
  old[phase]=hp
  if name=='ryu' and phase==3 and b[66]==4 and b[7]==14:roll.append(b)
 if roll:
  assert len(roll)==22 and [b[33] for b in roll]==[42]*3+[41]*3+[40]*3+[39]*3+[42]*3+[41]*3+[40]*3+[39]
  assert all(struct.unpack_from('<h',b,50)[0]==875 for b in roll)
  rolls.append(dict(victim='ken',updates=22,velocity=875,selector=31))
 counts[name]=hits
 # These snapshots occur after C0:A3E0-A409 installed the victim direction.
 for p in folder.glob('*-c0a646.wram'):
  ram=p.read_bytes();a=w(ram,40);b=w(ram,20)
  if a!=0x700:continue
  ptr=w(ram,28);bank=ram[30]
  raw=ram[(bank-126)*65536+ptr:][:28]
  expect=(64 if w(ram,a+9)<w(ram,b+9) else 0) if raw[7]&128 else ram[a+19]^raw[7]
  assert ram[b+37]==expect;directions+=1
  proof[str(p.relative_to(ROOT))]=sha(p)
 for file in ('initial.wram','reaction-physics.csv','impact-steps.csv'):
  p=folder/file;proof[str(p.relative_to(ROOT))]=sha(p)
assert counts['ryu'][3:]==[4,8,12] and counts['ken']==[4,6,7,6,7,8]
(OUT/'super-victim-vectors.txt').write_text(''.join(' '.join(map(str,v))+'\n' for v in vectors))
(OUT/'super-launch-vectors.txt').write_text(''.join(' '.join(map(str,v))+'\n' for v in starts))
proof['tools/capture_super_reactions.cpp']=sha(ROOT/'tools/capture_super_reactions.cpp')
report=dict(passed=True,physics_steps=len(vectors),launches=len(starts),recoil_directions=directions,contact_counts=counts,rolls=rolls,source_sha256=proof,limitations=['Contact counts depend on captured spacing and defender; no universal combo-count claim.','Port global hitstop and screen separation remain approximations; projectile impact sequencing remains separate.'])
(OUT/'super-victim-recovery.json').write_text(json.dumps(report,indent=2)+'\n')
print({k:v for k,v in report.items() if k!='source_sha256'})
