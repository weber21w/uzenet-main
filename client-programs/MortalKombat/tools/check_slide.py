from health_queue_reference import effective_damage
"""Compare AVR simulation steps to camera-independent source-ROM traces."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'slide-test';D.mkdir(exist_ok=True)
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
 def contact():
  for tick in range(40):
   step()
   damage=int.from_bytes(read('mk_damage',4)[2:],'little')
   if tick<11:assert damage==0,('slide startup hit early',tick,damage)
   if damage:return tick
  raise AssertionError('slide never contacted')
 ids=assets['slide_pose_ids'];cases=[]
 for facing in (0,1):
  reset(2);write('mk_x',[0,112] if not facing else [112,0]);write('mk_camera',[48])
  api.command(f'SET_INPUT 1 {128 if not facing else 64} 200')
  write('mk_action',[12,0]);write('attack_facing',[facing,1-facing]);expected=0;origin=world_q4();idle=num('pose',2)
  for tick in range(59):
   step()
   if 1<=tick<37 and tick!=3 and tick%11!=7:expected+=48
   assert world_q4()-origin==(-1 if facing else 1)*expected,('slide travel',facing,tick,world_q4()-origin,expected)
   assert num('pose',2)==(idle if tick==0 else ids[0 if tick<6 or tick>=55 else 1]),('slide artwork',facing,tick,num('pose',2))
   assert num('mk_action')==(12 if tick<58 else 0),('miss recovery',facing,tick)
  assert num('mk_hits',2)==0,('miss fixture connected',facing)
  reset(2);write('mk_hits',[0]*4);write('mk_x',[20,44] if not facing else [44,20]);write('mk_action',[12,0]);write('attack_facing',[facing,1-facing]);contact()
  assert effective_damage(read,1)==8,'native slide damage 10/120'
  for tick in range(1,40):
   step();assert num('mk_action')==(12 if tick<39 else 0),('hit recovery',facing,tick,num('mk_action'))
  reset(2);write('mk_x',[0,112] if not facing else [112,0])
  # Inject physical input after preparation/catch-up, not inside a stale batch.
  for _ in range(2):run('mk_presented')
  api.command(f'SET_INPUT 0 {(128 if facing else 64)|768} 8')
  # Let the controller latch run normally: debugger stops consume the API's
  # frame-counted override even when no complete video field elapsed.
  api.frames(4)
  command_trace=[]
  for _ in range(12):
   step();command_trace.append([num('mk_action'),num('previous',2),num('mk_stance'),num('mk_guard_stun'),num('mk_round_state'),num('vsync_counter',2)])
   if num('mk_action')==12:break
  assert num('mk_action')==12,('Back plus both kick buttons must start slide',facing,command_trace)
  reset(2);write('mk_x',[20,44] if not facing else [44,20]);api.command('SET_INPUT 1 1056 200');api.frames(4);step()
  write('mk_action',[12,0]);write('mk_action_tick',[0,0]);write('attack_facing',[facing,1-facing]);contact()
  assert read('mk_stance',2)[1]==3,'crouch-block fixture'
  assert effective_damage(read,1)==3,'native blocked slide damage 3/120'
  for tick in range(1,19):
   step();assert num('mk_action')==(12 if tick<18 else 0),('blocked recovery',facing,tick,num('mk_action'))
  reset(2);write('mk_x',[20,44] if not facing else [44,20]);api.command('SET_INPUT 1 1056 200');api.frames(4);step()
  write('mk_damage',[0,0,99,0]);write('mk_action',[12,0]);write('mk_action_tick',[0,0]);write('attack_facing',[facing,1-facing]);
  for _ in range(40):
   step()
   if int.from_bytes(read('mk_damage',4)[2:],'little')>=100:break
  assert int.from_bytes(read('mk_damage',4)[2:],'little')>=100 and num('mk_round_state')!=0,'native slide chip KO'
  cases.append(facing)
 report.update(passed=True,facings=cases,miss_recovery=59,hit_recovery_after_contact=39,damage_native=10,miss_velocity_q4=48,miss_travel_q4=1536,startup_fields=11,native_artwork=True,native_command=True,blocked_recovery_after_contact=18,block_damage_native=3,chip_ko=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'slide-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
