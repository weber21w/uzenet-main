from health_queue_reference import effective_damage
"""Compare AVR simulation steps to camera-independent source-ROM traces."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'close-special-test';D.mkdir(exist_ok=True)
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
  for n in ['mk_action','mk_action_tick','mk_stance','mk_jump_height','mk_launch_height','launch_velocity','launch_dx','mk_guard_stun','mk_contact_hold','mk_stun','mk_ending_done','mk_ending_tick','mk_projectile','mk_movement_step','mk_movement_tick','mk_movement_done','position_fraction','sample','subframe','mk_skill_step','mk_skill_tick','mk_hit_latched']:write(n,[0,0])
  for n in ['mk_damage','mk_pending_damage','previous','motion_history']:write(n,[0]*4)
  write('damage_fraction',[60,60]);write('oldmotion',[255,255]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_morph',[0,0]);write('mk_round_state',[0]);write('mk_timer',[99]);write('mk_x',[x,112]);write('mk_camera',[48]);step()
 def world_q4():return (num('mk_x')+num('mk_camera'))*16+num('position_fraction')
 cases=[];entry_cases=[];reach_cases=[]
 for f in range(7):
  for facing in (0,1):
   for key,kind in [(2,0),(1,0),(256,1)]:
    for distance in (24,25):
     reset(f);write('mk_x',[40+distance if facing else 40,40 if facing else 40+distance])
     api.command(f'SET_INPUT 0 {key} 200')
     for _ in range(10):
      step()
      if num('mk_action'):break
     api.command('CLEAR_INPUT 0')
     assert num('mk_strike_kind')==(kind+8 if distance==24 else (0 if key==2 else 1 if key==1 else 3)),('proximity',f,facing,key,distance,num('mk_strike_kind'))
     if distance==25:continue
     expected=[p for p,t in assets['close_sequences'][f][kind] for _ in range(t)]
     first=None
     for tick,p in enumerate(expected):
      if tick:step()
      assert num('pose',2)==p,('close pose',f,facing,key,tick,num('pose',2),p)
      if int.from_bytes(read('mk_damage',4)[2:],'little') and first is None:
       first=tick
       assert read('mk_action',2)[1]==(4 if kind else 3),('close hit reaction',f,facing,key,list(read('mk_action',2)))
     assert num('mk_action')==0,('close recovery',f,key)
     contact,damage,duration=assets['close_rules'][f][kind]
     assert first==contact,('close contact',f,facing,key,first,contact)
     assert effective_damage(read,1)==(damage*100+60)//120
     cases.append([f,facing,key,contact,duration,damage])
  native=json.loads((O/f'close-window-{assets["fighters"][f]}.json').read_text())
  for kind,record in enumerate(native['records']):
   contact,damage,duration=assets['close_rules'][f][kind]
   assert record['first_contact']==record['last_entry']==contact
   for facing in (0,1):
    for entry in (contact,contact+1):
     reset(f)
     write('mk_x',[64 if facing else 40,40 if facing else 64])
     write('mk_action',[kind+1,0]);write('mk_strike_kind',[kind+8,0]);write('attack_facing',[facing,1-facing])
     write('mk_action_tick',[contact,0])
     if entry>contact:
      write('mk_x',[100 if facing else 0,0 if facing else 100]);step()
      write('mk_x',[64 if facing else 40,40 if facing else 64])
     step()
     actual=effective_damage(read,1)
     assert actual==((damage*100+60)//120 if entry==contact else 0),('close late entry',f,kind,facing,entry,actual)
     entry_cases.append([f,kind,facing,entry,actual])
    reach=record['reach_source_pixels']//2
    for distance in (reach,reach+1):
     reset(f)
     write('mk_x',[40+distance if facing else 40,40 if facing else 40+distance])
     write('mk_action',[kind+1,0]);write('mk_strike_kind',[kind+8,0]);write('attack_facing',[facing,1-facing])
     write('mk_action_tick',[contact,0]);step()
     actual=effective_damage(read,1)
     assert actual==((damage*100+60)//120 if distance==reach else 0),('close reach',f,kind,facing,distance,actual)
     reach_cases.append([f,kind,facing,distance,actual])
  print('close attacks passed',f,flush=True)
 # A connected jump kick knocks down a grounded victim, including low guard;
 # standing guard blocks it and must not start a knockdown.
 def airborne(action):
  offset=int.from_bytes(api.memory('FLASH',sym['mk_movement_offsets']+(2*6+action)*2,2),'little');pack=(O/'MK.DAT').read_bytes();base=assets['movement_table']+offset*4
  cursor=next(i for i in range(1,20) if 0<(pack[base+i*4+3]&127)<30)
  write('mk_stance',[4,0]);write('jump_action',[action,0]);write('mk_movement_step',[cursor,0]);write('mk_movement_tick',[0,0])
 first=api.memory('FLASH',sym['mk_air_kick_windows']+4,1)[0]
 for facing in (0,1):
  for guard in (0,1024,1056):
   reset(2);api.command(f'SET_INPUT 1 {guard} 200');api.frames(4)
   airborne(4);write('mk_x',[64,40] if facing else [40,64]);write('jump_dx',[232 if facing else 24,0]);write('mk_action',[9,0]);write('mk_action_tick',[first,0]);write('attack_facing',[facing,1-facing]);step()
   assert read('mk_action',2)[1]==(0 if guard==1024 else 4),('jump kick knockdown/block',facing,guard,list(read('mk_action',2)))
   if guard!=1024:
    assert read('mk_skill_step',2)[1]==3,'diagonal kick must select measured recovery'
    assert effective_damage(read,1)==19,'native diagonal kick damage'
   api.command('CLEAR_INPUT 1')
  reset(2);airborne(3);write('mk_x',[64,40] if facing else [40,64]);write('jump_dx',[0,0]);write('mk_action',[9,0]);write('mk_action_tick',[7,0]);write('attack_facing',[facing,1-facing]);step()
  assert read('mk_action',2)[1]==3,'vertical kick has a standing hit reaction'
  assert effective_damage(read,1)==7,'native vertical kick damage'
 special=json.loads((O/'special-reference.json').read_text());casts=[];shots=[];rushes=[]
 for f,duration in enumerate(special['cast_recovery']):
  if not duration:continue
  reset(f,0);write('mk_action',[11,0]);write('mk_action_tick',[0,0]);write('attack_facing',[0,1])
  for t in range(duration):
   step();assert num('mk_action')==(0 if t==duration-1 else 11),('cast recovery',f,t,duration,num('mk_action'))
  casts.append([f,duration])
 for f,damage in enumerate(special['shot_damage']):
  if not damage:continue
  reset(f);write('mk_x',[20,80]);write('mk_projectile',[f+1,0]);write('mk_projectile_age',[0,0]);write('mk_projectile_x',list((95).to_bytes(2,'little'))+[0,0]);write('mk_projectile_flip',[0,0])
  step();assert effective_damage(read,1)==(damage*100+60)//120,('shot damage',f,read('mk_damage',4),damage)
  shots.append([f,damage])
 for f,damage in enumerate(special['rush_damage']):
  if not damage:continue
  reset(f);write('mk_x',[20,44]);write('mk_action',[12,0]);write('mk_action_tick',[11,0]);write('attack_facing',[0,1])
  if f==5:write('mk_x',[20,50]);write('jump_dx',[1,0]) # Launched closer, the kick passes over.
  if f==6:
   # Scorpion strikes backward from a signed, independently moving root.
   write('mk_x',[80,56]);write('teleport_x',list((80*16).to_bytes(2,'little'))+[0,0])
  if f==3:
   # The native wave passes over a grounded fighter and reaches an airborne one.
   for _ in range(12):step()
   assert read('mk_damage',4)==bytes(4) and read('mk_action',2)[1]==0,'Wave hit a grounded fighter'
   reset(f);write('mk_x',[20,48]);write('mk_action',[12,0]);write('mk_action_tick',[11,0]);write('attack_facing',[0,1])
   offset=int.from_bytes(api.memory('FLASH',sym['mk_movement_offsets']+(2*6+4)*2,2),'little');pack=(O/'MK.DAT').read_bytes();base=assets['movement_table']+offset*4
   cursor=next(i for i in range(1,20) if 10<(pack[base+i*4+3]&127)<30)
   write('mk_stance',[0,4]);write('jump_action',[4,4]);write('mk_movement_step',[0,cursor]);write('mk_movement_tick',[0,0])
  for _ in range(12):
   step()
   if int.from_bytes(read('mk_damage',4)[2:],'little'):break
  if f==4:
   from torpedo_health_reference import meter
   assert int.from_bytes(read('mk_damage',4)[2:],'little')==meter(4,False,0),'Torpedo applied its total at contact'
   for field in range(1,27):
    step();assert int.from_bytes(read('mk_damage',4)[2:],'little')==meter(4,False,field),('Torpedo health calendar',field)
  assert effective_damage(read,1)==(damage*100+60)//120,('rush damage',f,read('mk_damage',4),damage)
  rushes.append([f,damage])
 report.update(passed=True,close_cases=cases,late_entry_cases=entry_cases,reach_cases=reach_cases,proximity_boundaries=84,cast_recoveries=casts,projectile_damage=shots,rush_damage=rushes,audio_underflows=0,missed_video_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'close-special-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
