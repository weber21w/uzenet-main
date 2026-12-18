"""Exercise Goro CPU combat and jumping into stomp with an SRAM guard."""
import hashlib,json,random,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'goro-soak';D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for src,dst in [(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe'),(O/'MORTALK1.UZE',D/'MORTALK1.UZE')]:copy_fixture(src,dst)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
startup=startup_info()
proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);api=None
report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),samples=[])
try:
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def put(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def get(n,k=1):return api.memory('SRAM',sym[n]&4095,k)
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');put('mk_fighter',[2,7]);put('mk_game_mode',[1]);put('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym)
 put('mk_game_mode',[0]);put('mk_ladder_match',[10])
 guard=sym['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*32))
 # Start real jump input against every part of the boss leap, on both sides.
 # The fixture seeds only the boss action; movement/contact/rendering run normally.
 put('mk_game_mode',[1]);report['jump_stomp_cases']=[]
 for reverse in (False,True):
  for delay in (0,8,16,24,32,38):
   for key in (16,16|256,16|512):
    api.command('CLEAR_INPUT 0');api.frames(100)
    for n in ('mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_jump_height','mk_launch_height','launch_velocity','mk_stun','mk_projectile','mk_guard_stun','mk_skill_step','mk_skill_tick','mk_movement_step','mk_movement_tick','mk_movement_done','position_fraction'):
     put(n,[0,0])
    for n in ('mk_damage','mk_hits','previous','motion_history'):put(n,[0]*4)
    put('mk_round_state',[0]);put('mk_round_wins',[0,0]);put('mk_timer',[99]);put('mk_camera',[48])
    put('mk_x',[80,40] if reverse else [32,72]);put('attack_facing',[int(reverse),int(not reverse)])
    put('mk_action',[0,13]);put('oldmotion',[255,255]);api.frames(delay+1)
    api.command(f'SET_INPUT 0 {key|(64 if reverse else 128)} 12');api.frames(12);api.command('CLEAR_INPUT 0');api.frames(80)
    assert get('walk_error')==get('walk_missed')==b'\0',('jump/stomp video',reverse,delay,key,get('walk_error').hex(),get('walk_missed').hex(),get('mk_deadline_work').hex())
    assert api.memory('SRAM',guard,32)==bytes([165])*32,('jump/stomp stack guard',reverse,delay,key)
    assert get('mk_roster',2)==bytes([2,7]),('jump/stomp left battle',reverse,delay,key)
    report['jump_stomp_cases'].append([reverse,delay,key])
  print('jump/stomp side passed',reverse,flush=True)
 put('mk_game_mode',[0])
 rng=random.Random(7402);actions=[0,2,1,512,256,32|2,16|128|512,16|64|512,128,64,1024,32|1024,32,16,64|256,64|512]
 for t in range(160):
  put('mk_damage',[0,0,0,0]);put('mk_timer',[99])
  api.command(f'SET_INPUT 0 {rng.choice(actions)} 18');api.frames(18);api.command('CLEAR_INPUT 0');api.frames(6)
  assert get('walk_error')==get('walk_missed')==b'\0',(t,get('walk_error').hex(),get('walk_missed').hex())
  assert get('mk_roster',2)==bytes([2,7]),('left battle',t,get('mk_roster',2).hex())
  if t%20==0:
   assert api.memory('SRAM',guard,32)==bytes([165])*32,('stack guard',t)
   report['samples'].append(dict(field=t*24,stack_guard=True,actions=list(get('mk_action',2))));print(report['samples'][-1],flush=True)
 report['passed']=True;report['fields']=160*24
finally:
 if api:api.close()
 if proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'goro-soak-checks.json').write_text(json.dumps(report,indent=2))
