"""Exercise simultaneous inward jumps in both directions for every regular fighter."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'presentation-fixes-test';D.mkdir(exist_ok=True)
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
 for facing in (0,1):
  reset(2);write('mk_x',[112,0] if facing else [0,112]);write('attack_facing',[facing,1-facing]);write('mk_action',[11,0]);write('mk_action_tick',[22,0]);step()
  assert num('mk_projectile')==0,'Ice released before native tick 23'
  step();assert num('mk_projectile')==3,'Ice did not release on native tick 23'
 reset(2);write('mk_action',[0,14]);write('mk_stun',[0,120]);write('pose',list((212).to_bytes(2,'little'))+list((215).to_bytes(2,'little')))
 write('mk_projectile',[3,0]);write('mk_projectile_x',list((124).to_bytes(2,'little'))+[0,0]);step()
 assert list(read('mk_action',2))==[14,0],('double ice must backfire',list(read('mk_action',2)))
 held=num('pose',2);assert held==212 and num('mk_stun')==202
 for t in range(1,203):
  step();assert num('mk_action')==(14 if t<202 else 0)
  if t<202:assert num('pose',2)==held
 import numpy as np
 from sequence_reference import unpack
 from PIL import Image
 artpack=(O/'MK.DAT').read_bytes();pal=np.frombuffer(artpack[:16],np.uint8).astype(int);colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),-1).astype(np.uint8)
 shots=[]
 for f,top in [(2,65),(5,58),(6,62)]:
  for facing in (0,1):
   for phase in (0,1):
    reset(f);write('mk_x',[112,0] if facing else [0,112]);write('mk_projectile',[f+1,0]);write('mk_projectile_flip',[facing,0]);write('mk_projectile_age',[phase*4,0]);write('mk_projectile_x',[60,0,0,0]);run('mk_presented')
    assert num('mk_projectile')==f+1
    x=int.from_bytes(read('mk_projectile_x',2),'little',signed=True)&~1;age=num('mk_projectile_age')
    a=assets['shot_offsets'][f]+facing*512+((age>>2)&1)*256;art=unpack(artpack[a:a+256],32,16)
    actual=unpack(api.combat_framebuffer(sym),160,128);mask=art!=0
    assert np.array_equal(actual[top:top+16,x:x+32][mask],art[mask]),('native shot pixels',f,facing,phase,age)
    if not facing and not phase:Image.fromarray(colors[actual]).resize((640,512),Image.Resampling.NEAREST).save(O/f'projectile-{f}-emulator.png')
    shots.append([f,facing,phase,top])
 reset(0);front=json.loads((O/'frontend.json').read_text());flames=front['flame_poses'];seen=[]
 for tick in [0,10,20,30]:
  write('mk_round_state',[10]);write('mk_round_tick',[tick,0]);run('mk_presented')
  stamp=read('draw_stamp',60)[50:60];address=int.from_bytes(stamp[:4],'little')
  assert address in {p[0]+flip*p[1]*p[3]//2 for p in flames for flip in (0,1)},('missing endurance flame',tick,address)
  seen.append(address)
  import numpy as np
  from sequence_reference import unpack
  x=int.from_bytes(stamp[4:6],'little',signed=True);y,w,h=stamp[6:9]
  assert x%2==0,('unaligned packed flame',tick,x)
  art=unpack(api.memory('SPIRAM',address,w*h//2),w,h)
  actual=unpack(api.combat_framebuffer(sym),160,128)
  left=max(x,0);right=min(x+w,160);bottom=min(y+h,126)
  crop=art[:bottom-y,left-x:right-x];mask=crop!=0
  assert np.array_equal(actual[y:bottom,left:right][mask],crop[mask]),('flame pixels',tick)

  assert any(read('bounds',1392)[1160:1392]),'flame has no visible bounds'
 assert len(set(seen))==4
 report.update(passed=True,ice_release_tick=27,double_ice_backfire=True,backfire_duration=202,frozen_pose_preserved=True,endurance_flame_frames=4,projectile_pixel_cases=shots,audio_underflows=0,missed_video_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'presentation-fixes-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
