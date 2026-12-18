"""Compare AVR simulation steps to camera-independent source-ROM traces."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'native-physics-test';D.mkdir(exist_ok=True)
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
  for n in ['mk_action','mk_action_tick','mk_stance','mk_jump_height','mk_launch_height','mk_guard_stun','mk_projectile','mk_movement_step','mk_movement_tick','mk_movement_done','position_fraction','sample','subframe','mk_skill_step','mk_skill_tick','mk_hit_latched','mk_contact_hold']:write(n,[0,0])
  for n in ['mk_damage','mk_pending_damage','previous','motion_history']:write(n,[0]*4)
  write('damage_fraction',[60,60]);write('oldmotion',[255,255]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_morph',[0,0]);write('mk_round_state',[0]);write('mk_timer',[99]);write('mk_x',[x,112]);write('mk_camera',[48]);step()
 def world_q4():return (num('mk_x')+num('mk_camera'))*16+num('position_fraction')
 walks=[];jumps=[];strikes=[]
 for f,ref in enumerate(reference['fighters']):
  for direction,action in [(-1,1),(1,2)]:
   reset(f,80 if direction<0 else 16);origin=world_q4();expected=0
   api.command(f'SET_INPUT 0 {64 if direction<0 else 128} 200')
   for _ in range(10):
    step()
    if num('mk_motion')==action:break
   else:raise AssertionError('walk did not start')
   for t,delta in enumerate(ref['walk'][action-1]['q4']):
    if t:step()
    expected+=direction*delta
    assert world_q4()-origin==expected,('native walk',f,direction,t,world_q4()-origin,expected)
   walks.append([f,direction,expected/16])
  for direction in [-1,0,1]:
   reset(f,80 if direction<0 else 32);origin=world_q4();expected=0
   api.command(f'SET_INPUT 0 {16|(64 if direction<0 else 128 if direction>0 else 0)} 200')
   for _ in range(10):
    step()
    if num('mk_stance')==4:break
   else:raise AssertionError(('jump did not start',f,direction,list(read('mk_stance',2)),list(read('mk_action',2)),list(read('previous',4)),num('mk_round_state'),list(read('mk_roster',2))))
   api.command('CLEAR_INPUT 0')
   jump=assets['directional_jump_reference'][f][int(direction<0)] if direction else dict(heights=ref['jump_heights'],moves=ref['jump_moves'],fields=ref['jump_source_fields'])
   for t,(height,move) in enumerate(zip(jump['heights'],jump['moves'])):
    if t:step()
    expected+=direction*24*move
    assert num('mk_jump_height')==height,('native jump height',f,direction,t,num('mk_jump_height'),height)
    assert world_q4()-origin==expected,('native jump travel',f,direction,t,world_q4()-origin,expected)
    if direction:assert num('pose',2)==jump['poses'][t],('native somersault pose',f,direction,t,num('pose',2),jump['poses'][t])
   step();assert num('mk_stance')==0
   jumps.append([f,direction,expected/16,jump['fields']])
  for kind,key in enumerate([2,1,512,256,34,576,544,288]):
   reset(f,0);api.command(f'SET_INPUT 0 {key} 200')
   for _ in range(10):
    step()
    if num('mk_action'):break
   api.command('CLEAR_INPUT 0')
   expected=[p for p,t in assets['strike_sequences'][f][kind] for _ in range(t)]
   duration=assets['strike_recovery'][f][kind]
   expected=(expected+[expected[-1]]*duration)[:duration]
   for t,p in enumerate(expected):
    if t:step()
    assert num('pose',2)==p,('source strike pose/timing',f,kind,t,num('pose',2),p)
   assert num('mk_action')==0,('source recovery',f,kind)
   strikes.append([f,kind,len(expected)])
  for kind,key in enumerate([2,1,512,256,34,576,544,288]):
   start,end,reach=assets['strike_windows'][f][kind]
   for distance in [reach,reach+1]:
    reset(f,20);write('mk_x',[20,20+distance]);write('mk_fighter',[f,0]);write('mk_roster',[f,0])
    api.command(f'SET_INPUT 0 {key} 200')
    for _ in range(10):
     step()
     if num('mk_action'):break
    api.command('CLEAR_INPUT 0');first=None
    for t in range(assets['strike_recovery'][f][kind]):
     if t:step()
     if int.from_bytes(read('mk_damage',4)[2:],'little') and first is None:first=t
    assert first==(start if distance==reach else None),('native contact boundary',f,kind,distance,first,start)
  print(f'{ref["fighter"]}: exact walk fractions, jump trace and normal timing passed',flush=True)
 crossovers=[]
 for direction in (-1,1):
  reset(1,80 if direction<0 else 32)
  api.command(f'SET_INPUT 0 {16|(64 if direction<0 else 128)} 200')
  for _ in range(10):
   step()
   if num('mk_stance')==4:break
  else:raise AssertionError('crossover jump did not start')
  api.command('CLEAR_INPUT 0');jump=assets['directional_jump_reference'][1][int(direction<0)]
  attacked=False
  for t,height in enumerate(jump['heights']):
   if t==12:
    write('mk_x',[num('mk_x'),0])
    # This checks free-flight facing/trajectory through a crossover. Keep the
    # target in captured knockdown recovery so a legitimate late kick contact
    # cannot introduce the independently tested impact pause and fall reset.
    write('mk_action',[num('mk_action'),4]);write('mk_skill_step',[num('mk_skill_step'),1]);write('mk_skill_tick',[num('mk_skill_tick'),0])
    api.command('SET_INPUT 0 256 12')
   if t:step()
   attacked|=num('mk_action') in (8,9)
   assert not num('mk_hit_latched'),'free-flight crossover fixture allowed a contact'
   assert num('mk_jump_height')==height,('crossover changed jump timing',direction,t,num('mk_jump_height'),height)
  assert attacked and num('attack_facing')==1
  crossovers.append(direction)
 report['air_attack_crossover_traces']=crossovers;report['crossover_unhittable_target']=True
 reset(1);api.command('SET_INPUT 0 16 180');landings=0;last=0
 for tick in range(160):
  if tick%30==0:api.command('SET_INPUT 0 16 180')
  step();current=num('mk_movement_step');landings+=int(last>0 and current==0 and num('mk_stance')==4);last=current
 assert landings>=2
 # Preserve native 120-point health totals when displaying a 100-point bar.
 reset(1)
 for hit in range(3):
  clear();api.frames(6);step();write('mk_x',[40,72]);write('mk_action',[0,0]);write('mk_action_tick',[0,0]);write('previous',[0]*4)
  api.command('SET_INPUT 0 2 200')
  for _ in range(10):
   step()
   if num('mk_action'):break
  api.command('CLEAR_INPUT 0')
  for _ in range(65):step()
  expected=(assets['strike_damage'][1][0]*(hit+1)*100+60)//120
  assert int.from_bytes(read('mk_damage',4)[2:],'little')==expected,('cumulative native damage',hit,read('mk_damage',4),expected)
 report.update(passed=True,walks=walks,jumps=jumps,strike_timing=strikes,contact_boundary_cases=112,held_up_repeats=True,native_damage_accumulation=True,audio_underflows=0,missed_video_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'native-physics-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
