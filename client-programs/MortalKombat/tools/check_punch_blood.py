"""Compare AVR simulation steps to camera-independent source-ROM traces."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'punch-blood-test';D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
reference=json.loads((O/'physics-reference.json').read_text());assets=json.loads((O/'assets.json').read_text())
for src,name in [(R/'default/cuzebox-sfa2.exe','cuzebox.exe'),(O/'MORTALK1.UZE','MORTALK1.UZE')]:copy_fixture(src,D/name)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\nAudioMasterVolume=100\n')
startup=startup_info()
report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest());api=proc=None
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 cache=None;command=api.command
 def cmd(c):
  global cache
  if not c.startswith(('READ_','GET_')):cache=None
  return command(c)
 api.command=cmd
 def read(n,size=1):
  global cache
  if cache is None:cache=api.memory('SRAM',0,4096)
  a=sym[n]&4095;return (cache+cache)[a:a+size]
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def step():
  run('mk_simulated');assert num('walk_error')==num('walk_missed')==num('mk_audio_underflows')==0
 def clear():
  for i in range(2):api.command(f'CLEAR_INPUT {i}')
 run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fight_ready(sym);api.fixture_roster();step()
 def reset(f=0,x=16):
  clear();api.frames(6);step()
  for n in ['mk_action','mk_action_tick','mk_stance','mk_jump_height','mk_launch_height','mk_guard_stun','mk_projectile','mk_movement_step','mk_movement_tick','mk_movement_done','position_fraction','sample','subframe','mk_skill_step','mk_skill_tick','mk_hit_latched']:write(n,[0,0])
  for n in ['mk_damage','mk_hits','previous','motion_history']:write(n,[0]*4)
  write('damage_fraction',[60,60]);write('oldmotion',[255,255]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_morph',[0,0]);write('mk_round_state',[0]);write('mk_timer',[99]);write('mk_x',[x,112]);write('mk_camera',[48]);step()
 def world_q4():return (num('mk_x')+num('mk_camera'))*16+num('position_fraction')
 cases=[]
 native=json.loads((O/'punch-chain-art.json').read_text())
 for f in range(7):
  for kind,key in enumerate((2,1)):
   reset(f);write('punch_queue_age',[0,0]);api.command(f'SET_INPUT 0 {key} 200')
   for _ in range(10):
    step()
    if num('mk_action'):break
   clear();assert num('mk_action')==1
   for phase in (128,129,128):
    while num('mk_action_tick')<5:step()
    api.command(f'SET_INPUT 0 {key} 200')
    for _ in range(6):
     step()
     if num('punch_queue_age'):break
    clear()
    for _ in range(18):
     step()
     if num('mk_skill_step')==phase and num('mk_action_tick')==1:break
    assert num('mk_action')==1 and num('mk_skill_step')==phase and num('mk_action_tick')==1,('alternating punch branch',f,key,phase,num('mk_action'),num('mk_skill_step'),num('mk_action_tick'))
    offset=0 if phase==128 else native['sequences'][f][kind]['lengths'][0]
    expected=assets['punch_chain_sequences'][f][kind][offset][0]
    assert num('pose',2)==expected,('alternate arm artwork',f,key,phase,num('pose',2),expected)
   for _ in range(40):step()
   assert num('mk_action')==0,'buffer must only fire once'
   # Holding a button must not generate additional edges or infinite punches.
   api.command(f'SET_INPUT 0 {key} 200')
   for _ in range(60):step()
   assert num('mk_action')==0,'held punch autofired'
   clear();cases.append([f,key])
 blood=[]
 for key,expected in [(2,True),(1,False),(256,False),(64|256,False),(32|256,False),(32|512,False),(32|2,True)]:
  reset(2);write('punch_queue_age',[0,0]);write('mk_blood_age',[0,0]);write('mk_x',[40,68])
  api.command(f'SET_INPUT 0 {key} 200')
  for _ in range(80):
   step()
   if int.from_bytes(read('mk_hits',2),'little'):break
  clear();assert num('mk_hits',2)>0,('no contact',key)
  assert bool(read('mk_blood_age',2)[1])==expected,('blood',key,read('mk_blood_age',2))
  blood.append([key,expected])
 report.update(passed=True,punch_buffers=cases,blood_cases=blood)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'punch-blood-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
