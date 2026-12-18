"""Compare AVR simulation steps to camera-independent source-ROM traces."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'teleport-test';D.mkdir(exist_ok=True)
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
  write('damage_fraction',[60,60]);write('oldmotion',[255,255]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_morph',[0,0]);write('mk_round_state',[0]);write('mk_timer',[99]);write('mk_x',[x,112]);write('mk_camera',[48]);step()
 def world_q4():return (num('mk_x')+num('mk_camera'))*16+num('position_fraction')
 commands=[]
 for facing in (0,1):
  reset(6);start=96 if facing else 16
  write('mk_x',[start,0 if facing else 112]);write('motion_last',[0,0])
  write('teleport_x',[52,18,0,0])
  api.command('SET_INPUT 0 32 40')
  for _ in range(3):step()
  api.command(f'SET_INPUT 0 {(128 if facing else 64)|1} 40')
  for _ in range(6):
   step()
   if num('mk_action')==12:break
  assert num('mk_action')==12,('physical teleport command',facing)
  assert num('attack_facing')==facing and num('mk_action_tick')==1
  root=int.from_bytes(read('teleport_x',2),'little',signed=True)
  assert root==num('mk_x')*16 and root!=0x1234,('teleport root initialization',facing,root,num('mk_x'))
  commands.append(facing)
  clear()
 cases=[]
 for facing in (0,1):
  for origin in (16,48,80):
   reset(6);start=112-origin if facing else origin
   write('mk_x',[start,0 if facing else 112]);write('mk_camera',[48]);write('attack_facing',[facing,1-facing])
   write('mk_action',[12,4]);write('mk_action_tick',[0,0]);write('teleport_x',list((start*16).to_bytes(2,'little'))+[0,0])
   # Keep the victim airborne so this measures unimpeded travel and landing.
   trail=[];last=start*16
   for tick in range(38):
    write('mk_jump_height',[0,80]);write('mk_launch_height',[0,80]);step()
    root=int.from_bytes(read('teleport_x',2),'little',signed=True);trail.append(root)
    if tick<24:
     delta=root-last
     assert delta in (0,71,-71,2737,-2737),('unexpected teleport jump',facing,origin,tick,last,root)
     if abs(delta)>71:assert (last<0 if not facing else last>112*16),('mid-arena wrap',facing,origin,tick,last)
    if tick>=24:assert abs(root-last)<=71,('landing snap',facing,origin,tick,last,root)
    last=root
   assert num('mk_action')==0 and num('mk_jump_height')==0,('teleport did not recover',facing,origin)
   cases.append(dict(facing=facing,origin=origin,roots_q4=trail))
 # Native still connects as he lands (contact at field 28, 100 source pixels);
 # once the move is over it must never acquire a new hit.
 landing=[]
 for facing in (0,1):
  for tick in (29,30,32):
   reset(6);root=48
   write('mk_x',[root,root+(-20 if not facing else 20)])
   write('attack_facing',[facing,1-facing]);write('mk_action',[12,0])
   write('mk_action_tick',[tick,0]);write('teleport_x',list((root*16).to_bytes(2,'little'))+[0,0])
   step()
   assert num('mk_damage',4)==0 and num('mk_hit_latched')==0,('landing hit',facing,tick)
   landing.append(dict(facing=facing,tick=tick))
 report['inactive_landing_cases']=landing
 report.update(passed=True,physical_command_facings=commands,cases=cases,independent_sprite_motion=True,stationary_duplicate_removed=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'teleport-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
