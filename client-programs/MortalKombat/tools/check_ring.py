from health_queue_reference import effective_damage
"""Compare AVR simulation steps to camera-independent source-ROM traces."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'ring-test';D.mkdir(exist_ok=True)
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
  write('mk_throw_owner',[0]);write('mk_throw_tick',[0]);write('shot_fraction',[0,0])
  clear();api.frames(6);step()
  for n in ['mk_action','mk_action_tick','mk_stance','mk_jump_height','mk_launch_height','mk_guard_stun','mk_projectile','mk_movement_step','mk_movement_tick','mk_movement_done','position_fraction','sample','subframe','mk_skill_step','mk_skill_tick','mk_hit_latched']:write(n,[0,0])
  for n in ['mk_damage','mk_pending_damage','previous','motion_history']:write(n,[0]*4)
  write('mk_hits',[0]*4);write('damage_fraction',[60,60]);write('oldmotion',[255,255]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_morph',[0,0]);write('mk_round_state',[0]);write('mk_timer',[99]);write('mk_x',[x,112]);write('mk_camera',[48]);step()
 def world_q4():return (num('mk_x')+num('mk_camera'))*16+num('position_fraction')
 cases=[]
 for facing in (0,1):
  back=128 if facing else 64
  def ring_reset():
   reset(3);write('mk_x',[112,0] if facing else [0,112]);write('ring_punch_age',[0,0]);write('ring_back',[0,0])
  ring_reset()
  # Back + punch alone is an ordinary punch, not a ring.
  api.command(f'SET_INPUT 0 {back|1} 8');api.frames(4);step();assert num('mk_action')!=11
  ring_reset();api.command('SET_INPUT 0 2 3');api.frames(4);step()
  assert num('ring_punch_age')>0
  api.command(f'SET_INPUT 0 {back} 3');api.frames(3);step()
  api.command(f'SET_INPUT 0 {back|1} 3');api.frames(3);step();assert num('mk_action')==11,('physical ring command',facing,num('mk_action'))
  for interrupt in (1,512,1024):
   ring_reset();api.command('SET_INPUT 0 2 3');api.frames(4);step()
   api.command(f'SET_INPUT 0 {interrupt} 3');api.frames(3);step()
   assert num('ring_punch_age')==0,('intervening button must clear punch history',facing,interrupt)
  ring_reset();api.command('SET_INPUT 0 2 3');api.frames(30);step();assert num('ring_punch_age')==0
  # Miss: measured cast poses, release field and fractional projectile velocity.
  ring_reset();write('mk_action',[11,0]);write('attack_facing',[facing,1-facing]);sequence=assets['mechanics_sequences'][3][6]
  poses=[p for p,t in sequence for _ in range(t)]
  api.command(f'SET_INPUT 1 {64 if facing else 128} 200')
  for tick in range(58):
   step();assert num('pose',2)==poses[tick],('cast artwork',facing,tick)
   assert num('mk_action')==(11 if tick<57 else 0),('cast recovery',facing,tick)
   if tick<18:assert num('mk_projectile')==0
   if tick==18:assert num('mk_projectile')==4 and num('mk_projectile_age')==1
  ring_reset();write('mk_x',[20,80] if not facing else [80,20]);write('mk_projectile',[4,0]);write('mk_projectile_age',[0,0]);write('mk_projectile_flip',[facing,0]);write('mk_projectile_x',list((30 if facing else 88).to_bytes(2,'little'))+[0,0]);step()
  assert effective_damage(read,1)==16,'native 19/120 ring hit'
  ring_reset();write('mk_x',[20,80] if not facing else [80,20]);api.command('SET_INPUT 1 1024 200');api.frames(4);step()
  write('mk_projectile',[4,0]);write('mk_projectile_age',[0,0]);write('mk_projectile_flip',[facing,0]);write('mk_projectile_x',list((30 if facing else 88).to_bytes(2,'little'))+[0,0]);step()
  assert effective_damage(read,1)==4,'native 5/120 ring block'
  write('mk_damage',[0,0,99,0]);write('mk_projectile',[4,0]);write('mk_projectile_age',[0,0]);write('mk_projectile_x',list((30 if facing else 88).to_bytes(2,'little'))+[0,0]);step()
  assert int.from_bytes(read('mk_damage',4)[2:],'little')>=100 and num('mk_round_state')!=0,'native ring chip KO'
  cases.append(facing)
 report.update(passed=True,facings=cases,physical_command=True,plain_back_punch_rejected=True,intervening_buttons_rejected=True,expired_history_rejected=True,cast_fields=58,release_field=18,native_cast_art=True,damage_native=19,block_damage_native=5,chip_ko=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'ring-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
