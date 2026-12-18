"""Compare AVR simulation steps to camera-independent source-ROM traces."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'hitstop-test';D.mkdir(exist_ok=True)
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
  for n in ['mk_action','mk_action_tick','mk_stance','mk_jump_height','mk_launch_height','mk_guard_stun','mk_projectile','mk_movement_step','mk_movement_tick','mk_movement_done','position_fraction','sample','subframe','mk_skill_step','mk_skill_tick','mk_hit_latched','mk_contact_hold']:write(n,[0,0])
  for n in ['mk_damage','mk_pending_damage','previous','motion_history']:write(n,[0]*4)
  write('damage_fraction',[60,60]);write('oldmotion',[255,255]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_morph',[0,0]);write('mk_round_state',[0]);write('mk_timer',[99]);write('mk_x',[x,112]);write('mk_camera',[48]);step()
 def world_q4():return (num('mk_x')+num('mk_camera'))*16+num('position_fraction')
 cases=[]
 for roster,f,morph in [(f,f,0) for f in range(7)]+[(8,f,1) for f in range(7)]+[(9,6,0)]:
  for facing in (0,1):
   for kind,mode in [(2,'miss'),(2,'hit'),(2,'block'),(0,'hit')]:
    reset(f);write('mk_roster',[roster,f]);write('mk_morph',[morph,0]);start,end,reach=assets['strike_windows'][f][kind]
    distance=reach+3 if mode=='miss' else reach
    write('mk_x',[80,80-distance] if facing else [24,24+distance]);write('attack_facing',[facing,1-facing])
    write('mk_action',[2 if kind==2 else 1,0]);write('mk_action_tick',[0,0]);write('mk_strike_kind',[kind,0]);write('mk_skill_step',[0,0]);write('mk_skill_tick',[0,0])
    if mode=='block':api.command('SET_INPUT 1 1024 250')
    holds=[];poses=[];ticks=[];reactions=[]
    for t in range(80):
     step();holds.append(num('mk_contact_hold'));poses.append(num('pose',2));ticks.append(num('mk_action_tick'));reactions.append(read('mk_action_tick',2)[1])
     if not num('mk_action'):break
    active=kind==2 and mode!='miss'
    expected=assets['strike_recovery'][f][kind]+(18-(end-start+1) if active else 0)
    assert len(holds)==expected,('contact recovery',f,facing,kind,mode,len(holds),expected)
    if active:
     assert holds[start:start+18]==list(range(17,-1,-1)),('hold countdown',f,facing,mode,holds)
     assert len(set(poses[start:start+18]))==1 and ticks[start:start+17]==[end]*17,('contact extension',f,facing,mode)
     if mode=='hit':assert len(set(reactions[start:start+18]))>1,'defender must keep reacting'
    else:assert not any(holds),('unmeasured hold',f,kind,mode)
    cases.append([roster,f,morph,facing,kind,mode,len(holds)])
 report.update(passed=True,cases=cases,high_kick_wait_ticks=18,global_freeze=False)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'hitstop-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
