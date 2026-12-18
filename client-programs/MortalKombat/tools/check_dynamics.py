"""Compare AVR simulation steps to camera-independent source-ROM traces."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'dynamics-test';D.mkdir(exist_ok=True)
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
 throws=[];shots=[];rushes=[];freezes=[];spears=[]
 for f in range(7):
  for facing in (0,1):
   reset(f);write('mk_x',[70 if facing else 40,46 if facing else 64]);write('mk_camera',[48]);api.command('SET_INPUT 0 512 200')
   for _ in range(10):
    step()
    if num('mk_throw_owner'):break
   else:raise AssertionError(('throw did not start',f,facing,list(read('mk_action',2))))
   api.command('CLEAR_INPUT 0');duration=assets['throw_recovery'][f][1];recovery=assets['throw_recovery'][f][0]
   for t in range(duration):
    if t:step()
    assert num('mk_throw_tick')==t+1,('throw clock',f,facing,t,num('mk_throw_tick'))
    row=assets['throw_rows'][f][t]
    if t<recovery:assert num('pose',2)==row[0],('throw pose',f,facing,t,num('pose',2),row[0])
    assert read('mk_launch_height',2)[1]==row[2],('throw height',f,facing,t,list(read('mk_launch_height',2)),row)
    assert int.from_bytes(read('mk_damage',4)[2:],'little')==(row[3]*100+60)//120,('throw damage',f,facing,t,read('mk_damage',4),row)
    assert num('mk_action')==(10 if t+1<recovery else 0),('throw attacker release',f,facing,t,num('mk_action'),recovery)
    assert read('mk_action',2)[1]==17
   step();assert num('mk_throw_owner')==0 and read('mk_action',2)[1]==0
   throws.append([f,facing,recovery,duration])
  print('paired throws passed',f,flush=True)
 finish_throws=[]
 for f in range(7):
  reset(f);write('mk_x',[40,64]);write('mk_damage',[0,0,90,0]);write('mk_round_wins',[1,0]);api.command('SET_INPUT 0 512 200')
  for _ in range(120):
   step()
   if num('mk_round_state')==5:break
  else:raise AssertionError(('throw finish transition',f))
  clear()
  for _ in range(12):step()
  assert num('mk_throw_owner')==0 and 17 not in read('mk_action',2)
  finish_throws.append(f)
 reset(0);write('mk_x',[40,64]);api.command('SET_INPUT 0 512 200')
 for _ in range(10):
  step()
  if num('mk_throw_owner'):break
 clear();write('mk_action',[3,17]);step();assert num('mk_throw_owner')==0 and read('mk_action',2)[1]==0
 dynamics=json.loads((O/'dynamics-reference.json').read_text());rules=dynamics['rows']
 miss_motion=None
 if assets.get('native_torpedo_miss'):
  native=json.loads((O/'native-torpedo-miss-reference.json').read_text());case=next(c for c in native['cases'] if c['folder']=='native-torpedo-miss-80')
  def native_world(row):return (row['x']+(row['camera']-65536 if row['camera']>=32768 else row['camera']))*65536+row['xf']
  start=case['active'];origin=native_world(case['trace'][start]);miss_motion=[(native_world(row)-origin)//8192 for row in case['trace'][start:case['ready']]]
 # Sonya's missed wave uses its own root traces (every native phase of one direction).
 wave_motion=None
 if assets.get('native_sonya_moves'):
  signed=lambda v:v-65536 if v>=32768 else v
  wave=json.loads((O/'native-sonya-wave-reference.json').read_text())['cases'];root=lambda q:(q['x']+signed(q['camera']))*65536+q['xf']
  wave_motion={tuple((root(c['trace'][c['active']+t])-root(c['trace'][c['active']]))//8192 for t in range(18)) for c in wave if c['contact'] is None and c['facing']==0}
 HOLD=(6,0,4,0,6,4,0) # Native shots wait in the hand for these fields before flying.
 for f,r in enumerate(rules):
  for facing in (0,1):
   reset(f);write('mk_x',[0,112] if not facing else [112,0]);write('mk_camera',[48]);write('mk_projectile',[f+1,0]);write('mk_projectile_flip',[facing,0]);write('shot_fraction',[0,0]);write('mk_projectile_age',[HOLD[f],0]);start=155 if facing else -25;write('mk_projectile_x',list((start&65535).to_bytes(2,'little'))+[0,0]);expected=0
   for t in range(20):
    step()
    if t%11!=r[2]:expected+=r[0]
    x=int.from_bytes(read('mk_projectile_x',2),'little',signed=True)
    assert x==start+(-1 if facing else 1)*(expected//16),('shot travel',f,facing,t,x,expected)
   shots.append([f,facing,expected/16])
 for f in [0,1,2,3,4,5]:
  r=rules[f]
  for facing in (0,1):
   reset(f);write('mk_x',[0,112] if not facing else [112,0]);write('mk_camera',[48]);write('mk_action',[12,0]);write('mk_action_tick',[0,0]);write('attack_facing',[facing,1-facing]);origin=world_q4();expected=0
   if f==3 and wave_motion is not None:
    path=[]
    for t in range(18):step();path.append(abs(world_q4()-origin))
    assert tuple(path) in wave_motion,('wave travel',facing,path)
    rushes.append([f,facing,path[-1]/16]);continue
   for t in range(18):
    step()
    if f==4 and miss_motion is not None:expected=miss_motion[t]
    elif f==5:expected+=r[3] # The kick's flight has no pause fields.
    elif r[4]<=t<r[5] and t%11!=7 and (f!=2 or t not in dynamics['slide_motion']['extra_skips']):expected+=r[3]
    assert world_q4()-origin==(-1 if facing else 1)*expected,('rush travel',f,facing,t,world_q4()-origin,expected)
   rushes.append([f,facing,expected/16])
 for facing in (0,1):
  reset(2);write('mk_x',[20,97] if not facing else [97,20]);target=20 if facing else 97;write('mk_projectile',[3,0]);write('mk_projectile_age',[0,0]);write('mk_projectile_flip',[facing,0]);write('mk_projectile_x',list((target+12).to_bytes(2,'little'))+[0,0]);step();assert read('mk_action',2)[1]==14
  for t in range(1,203):
   step();assert read('mk_action',2)[1]==(14 if t<202 else 0),('freeze duration',facing,t,list(read('mk_action',2)))
  freezes.append([facing,202])
  reset(6);write('mk_x',[20,97] if not facing else [97,20]);target=20 if facing else 97;write('mk_projectile',[7,0]);write('mk_projectile_flip',[facing,0]);write('mk_projectile_x',list((target+12).to_bytes(2,'little'))+[0,0]);step();assert read('mk_action',2)==bytes([18,15]);first=None;arrival=None;release=None;ready=None;last=77
  for t in range(1,170):
   step();xx=read('mk_x',2);gap=abs(xx[1]-xx[0])
   if gap!=last and first is None:first=t
   if read('mk_skill_step',2)[1]==2 and arrival is None:arrival=t
   if read('mk_action',2)[1]==15:
    victim_pose=int.from_bytes(read('pose',4)[2:],'little')
    if read('mk_skill_step',2)[1]==1:assert victim_pose==376,('spear pull artwork',facing,t,victim_pose)
    if read('mk_skill_step',2)[1]==2:
     assert victim_pose in {r[0] for r in assets['dizzy_sequences'][6][0]},('spear dizzy artwork',facing,t,victim_pose)
   if num('mk_action')==0 and release is None:release=t
   if read('mk_action',2)[1]==0:ready=t;break
   last=gap
  assert (first,arrival,release,ready)==(39,58,81,136),('spear phases',facing,first,arrival,release,ready)
  spears.append([facing,first,arrival,release,ready])
 jump_clearance=[]
 for f in (2,6):
  for facing in (0,1):
   reset(f);write('mk_x',[20,97] if not facing else [97,20])
   api.command('SET_INPUT 1 16 200')
   for _ in range(25):
    step()
    if read('mk_jump_height',2)[1]>=20:break
   height=read('mk_jump_height',2)[1];assert 20<=height<28,(f,facing,height,list(read('mk_stance',2)),list(read('mk_action',2)),num('mk_round_state'))
   clear()
   target=read('mk_x',2)[1]
   write('mk_projectile_age',[0,0]);write('mk_projectile',[f+1,0]);write('mk_projectile_flip',[facing,0]);write('mk_projectile_x',list((target+12).to_bytes(2,'little'))+[0,0])
   step()
   assert read('mk_stance',2)[1]==4 and read('mk_action',2)[1]==0,('jump clearance',f,facing,height)
   assert num('mk_projectile')==f+1,(f,facing,height,num('mk_projectile_age'),list(read('mk_action',2)))
   jump_clearance.append([f,facing,height])
 report.update(passed=True,paired_throws=throws,throw_finish_transitions=finish_throws,throw_interrupt=True,projectile_travel=shots,rush_travel=rushes,freeze=freezes,spear=spears,jump_clearance=jump_clearance,audio_underflows=0,missed_video_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'dynamics-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))

