"""Compare translated routines against the byte-identical 6502 ROM via py65.

Requires DASM and py65; neither is part of the AVR game. The assembled reference
must match the supplied ROM before any comparison is accepted.
"""
import argparse,ctypes as C,hashlib,json,random,re,subprocess
from pathlib import Path
from py65.devices.mpu6502 import MPU
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--dasm',required=True);p.add_argument('--out',type=Path,default=ROOT/'generated/rom-gameplay');p.add_argument('--cases',type=int,default=5000);p.add_argument('--frames',type=int,default=600);p.add_argument('--reuse-library',action='store_true');args=p.parse_args()
out=args.out;out.mkdir(parents=True,exist_ok=True)
asm=(ROOT/'assets/disassembly.txt').read_text();asm=asm[asm.index(' processor 6502'):asm.index('\nNavigation menu')]
(out/'reference.asm').write_text(asm)
subprocess.run([args.dasm,str(out/'reference.asm'),'-f3','-o'+str(out/'reference.bin'),'-s'+str(out/'reference.sym')],check=True,capture_output=True)
rom=(ROOT/'assets/Joust (USA).bin').read_bytes();assert (out/'reference.bin').read_bytes()==rom,'Disassembly does not reproduce ROM'
symbols={m[1]:int(m[2],16) for line in (out/'reference.sym').read_text().splitlines() if (m:=re.match(r'^(\S+)\s+([0-9a-fA-F]{4})\s',line))}
sources=[str(x) for x in sorted((ROOT/'src').glob('*.c')) if x.name!='main.c']
if not args.reuse_library:subprocess.run(['gcc','-shared','-fPIC','-O2','-std=c99','-I'+str(ROOT/'include'),*sources,'-o',str(out/'gameplay.so')],check=True)
lib=C.CDLL(str((out/'gameplay.so').resolve()));ram=(C.c_uint8*0x2800).in_dll(lib,'ram')
cpu=MPU();cpu.memory[0x8000:]=rom;rand=random.Random(7800);counts={};failures=[]
def put(mem,name,value,index=0):mem[symbols[name]+index]=value
def run(name,x=0,a=0,y=0,c=0):
 cpu.pc=symbols[name];cpu.x=x;cpu.a=a;cpu.y=y;cpu.p=0x30|c;cpu.sp=0xfd;cpu.memory[0x1fe]=0xff;cpu.memory[0x1ff]=0x6f
 for tick in range(100000):
  cpu.step()
  if cpu.pc==0x7000:return
 raise RuntimeError(('ROM routine stalled',name,hex(cpu.pc)))
# Audit both incoming carries and every seed directly against ROM execution.
for seed in range(256):
 for incoming in (0,1):
  put(cpu.memory,'IncrementingRandSeed',seed);run('ReturnRandInA',c=incoming)
  put(ram,'IncrementingRandSeed',seed);lib.ReturnRandInAWithCarry.restype=C.c_uint8
  assert lib.ReturnRandInAWithCarry(incoming)==cpu.a,(seed,incoming,'random value')
  assert lib.Cpu_GetCarry()==(cpu.p&1),(seed,incoming,'random carry')
counts['ReturnRandInA']=512
def check(name,cname,x,initial,addresses,point=None):
 cpu.memory[:0x2800]=initial;ram[:]=initial
 if point is not None:put(cpu.memory,'Temp69',point)
 run(name,x=x)
 fn=getattr(lib,cname);fn.restype=C.c_uint8
 actual=fn(x,point) if point is not None else fn(x)
 differences=[(hex(a),cpu.memory[a],ram[a]) for a in addresses if cpu.memory[a]!=ram[a]]
 if point is not None:
  if actual!=cpu.a:differences.insert(0,('return',cpu.a,actual))
  if not actual:differences=[d for d in differences if d[0]=='return']
 if differences:
  failures.append(dict(routine=name,index=x,differences=differences,inputs={k:initial[symbols[k]+x] for k in ('GameObjectXCoordHi','GameObjectYCoordHi','GameObjectXVelocity','GameObjectYVelocityHi','GameObjectYVelocityLo','ObjectBirdLevelAndType')},point=point,mask=initial[symbols['PlatformPresentBitmask']],burn=initial[symbols['BridgeBurningWidth']]))
 counts[name]=counts.get(name,0)+1
# This path has a different ROM negation sequence from the damped physics
# bounce: high byte is complemented, and low byte alone gets ADC #1.
for lo in (0,1,128,255):
 initial=bytearray(0x2800)
 put(initial,'PlatformPresentBitmask',0x7f)
 for name,value in [('GameObjectState',4),('GameObjectYCoordHi',0),('GameObjectYVelocityHi',254),('GameObjectYVelocityLo',lo),('GameObjectInAir',1)]:put(initial,name,value)
 check('ProcessBirdPlatformInteraction','ProcessBirdPlatformInteraction',0,initial,[symbols['GameObjectYVelocityHi'],symbols['GameObjectYVelocityLo']])
for case in range(args.cases):
 initial=bytearray(0x2800);x=rand.randrange(25)
 for name in ('GameObjectXCoordHi','GameObjectYCoordHi','GameObjectXCoordLo','GameObjectYCoordLo','GameObjectXVelocity','GameObjectYVelocityLo','GameObjectYVelocityHi'):
  put(initial,name,rand.randrange(256),x)
 put(initial,'PlatformPresentBitmask',rand.choice((0x7f,0x3f,0x07,0)));put(initial,'BridgeBurningWidth',rand.randrange(16,97))
 check('CheckPlatformCollision','CheckPlatformCollisionWithPoint',x,initial,[symbols['Temp65'],symbols['Temp66']],rand.choice((0,2,4,6,8,10)))
 # Valid live-object physics, including wrap and top-boundary bounces. Keep
 # ordinary states to isolate movement from death/wave scheduler side effects.
 put(initial,'GameObjectState',4,x);put(initial,'ObjectBirdLevelAndType',rand.randrange(5),x);put(initial,'GameObjectInAir',rand.randrange(2),x)
 for k in range(5):
  put(initial,'BirdPhysicsIndexMinByType',10,k);put(initial,'BirdPhysicsIndexMaxByType',0,k)
 check('UpdateAirborneObjectPhysics','UpdateAirborneObjectPhysics',x,initial,[symbols[n]+x for n in ('GameObjectState','GameObjectXCoordHi','GameObjectXCoordLo','GameObjectYCoordHi','GameObjectYCoordLo','GameObjectXVelocity','GameObjectYVelocityHi','GameObjectYVelocityLo')])
 if x<10:
  check('ProcessBirdPlatformInteraction','ProcessBirdPlatformInteraction',x,initial,[symbols[n]+x for n in ('GameObjectXCoordHi','GameObjectYCoordHi','GameObjectXVelocity','GameObjectYVelocityHi','GameObjectYVelocityLo','GameObjectInAir','GameObjectPlatformSkipState')])
print('Random geometry/physics:',counts,'failures',len(failures),flush=True)
# Independently execute object state machines on valid snapshots reached through
# real play, rather than requiring random RAM to represent a meaningful game.
live=list(range(0x6a,0x96))+list(range(0x98,0xfe))+list(range(0x14a,0x1a5))+list(range(0x1ff2,0x2006))+list(range(0x2100,0x2118))+list(range(0x2200,0x242b))+list(range(0x2659,0x26f4))
class Input(C.Structure):_fields_=[('swcha',C.c_uint8),('p0_fire',C.c_uint8),('p1_fire',C.c_uint8),('console_switches',C.c_uint8)]
for scenario in range(8):
 lib.ColdInit();put(ram,'Difficulty',scenario&3);put(ram,'PlayerCount',scenario>>2);lib.StartNewGameFromMenu()
 if scenario>=4:put(ram,'Level',(scenario-3)*7);lib.SetupNextLevel()
 for frame in range(args.frames):
  controls=Input(0x7b if (frame//90)&1 else 0xb7,0 if frame%7<3 else 128,0 if frame%11<4 else 128,255);lib.Platform_SetInput(C.byref(controls))
  lib.Frame();initial=bytes(ram);c=lib.Cpu_GetCarry()
  for name,x in [('RunAllBirdsProcessing',frame%10),('RunEggObjectProcessing',13+frame%12),('RunPterryProcessing',10+frame%3),('TrollAiLogic',0),('ESRoutineScheduler',0)]:
   cpu.memory[:0x2800]=initial;ram[:]=initial;lib.Cpu_SetCarry(c);run(name,x=x,c=c);getattr(lib,name)(x)
   diff=[(hex(a),cpu.memory[a],ram[a]) for a in live if cpu.memory[a]!=ram[a]]
   if diff:
    if not any(f['routine']==name for f in failures):
     (out/(name+'-failure.ram')).write_bytes(initial)
     (out/(name+'-failure.json')).write_text(json.dumps(dict(index=x,carry=c,scenario=scenario,frame=frame)))
     print('First state mismatch:',name,scenario,frame,diff[:8],flush=True)
    failures.append(dict(routine=name,scenario=scenario,frame=frame,index=x,differences=diff[:20]))
   counts[name]=counts.get(name,0)+1
  ram[:]=initial;lib.Cpu_SetCarry(c)
report=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),cases=counts,failures=failures,failure_count=len(failures))
(out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));raise SystemExit(bool(failures))
