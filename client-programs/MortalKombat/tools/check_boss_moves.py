"""Boss commands, exact casting/projectile timing, morphs and collision checks."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'boss-moves-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:copy_fixture(src,dst)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),cases=[])
try:
 proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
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
 run('mk_front_ready')
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*32))
 def press(key,fields=6):
  api.command(f'SET_INPUT 0 {key} {fields}');api.frames(fields+3);api.command('CLEAR_INPUT 0');api.frames(4)
 write('mk_unlocked',[1]);write('mk_fighter',[7,6]);write('mk_front_state',[4]);write('mk_game_mode',[1])
 run('mk_presented');api.fight_ready(sym);api.fixture_roster()
 def frame():run('mk_presented');assert num('walk_error')==num('walk_missed')==num('mk_audio_underflows')==0
 def reset(f,reverse=False):
  api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1');api.frames(6)
  for n in ['mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_jump_height','mk_launch_height','launch_velocity','mk_stun','mk_projectile','mk_guard_stun']:write(n,[0,0])
  for n in ['mk_damage','mk_hits','previous','motion_history']:write(n,[0,0,0,0])
  write('mk_boss_burst',[2,2]);write('mk_roster',[f,6]);write('mk_fighter',[1 if f==7 else 0,6]);write('mk_morph',[0,0]);write('mk_round_state',[0]);write('mk_round_wins',[0,0]);write('mk_x',[70,48] if reverse else [32,54]);write('mk_timer',[99]);api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1')
  frame()
 results=[]
 for reverse in (False,True):
  forward=64 if reverse else 128
  for name,key,damage in [('punch',2,(30,)),('kick',512,(25,)),('grab',forward|1,(16,17,34,35)),('stomp',16,(30,))]:
   reset(7,reverse)
   # Goro leaps from 77 source pixels; from close range he goes straight up.
   if name=='stomp':write('mk_x',[78,40] if reverse else [40,78])
   api.command(f'SET_INPUT 0 {key} 8');height=0;pinned=False;states=[]
   # Track the actor as well as the victim to diagnose missed commands.
   actor_states=[]
   for _ in range(400):
    frame();height=max(height,num('mk_jump_height'));pinned|=read('mk_hit_latched',2)[0]==2;states.append(read('mk_action',2)[1]);actor_states.append([num('mk_action'),num('mk_action_tick'),list(read('mk_x',2)),num('mk_jump_height'),num('mk_camera')])
    if num('mk_action')==0 and num('mk_damage',4)>0:break
   while num('mk_pending_damage',4)>>16:run('mk_simulated')
   got=int.from_bytes(read('mk_damage',4)[2:],'little')
   assert got in damage,(name,reverse,got,states,actor_states)
   if name=='grab':assert pinned and len({(s[2][0]&254)+(s[4]&254) for s in actor_states if s[0]==10 and 34<=s[1]<120})==1,('Goro drifts while holding',actor_states)
   if name=='stomp':assert height>20
   results.append([name,reverse,got])
 # Interrupting a connected grab must release its victim and stop damage.
 reset(7);api.command('SET_INPUT 0 129 8')
 for _ in range(24):
  frame()
  if num('mk_hit_latched')==2:break
 assert num('mk_hit_latched')==2
 write('mk_action',[3,15]);before=read('mk_damage',4)
 for _ in range(14):frame()
 assert read('mk_action',2)[1]!=15 and read('mk_damage',4)==before
 # Native Goro calendars (native-boss-cpu-goro.json): length, contact field, HP,
 # chip and stance reach, at the 76-source-pixel distance he attacks from.
 native=json.loads((O/'native-boss-cpu-goro.json').read_text());calendar=[]
 from health_queue_reference import effective_damage
 # (action, length, first HP fields, HP, chip, gap): leaps launch fast, slow or straight up.
 for action,length,contact,hp,chip,gap in ((1,38,(16,16),36,12,38),(2,29,(11,11),30,9,38),(13,63,(25,28),36,18,38),(13,63,(29,33),36,18,37),(13,63,None,0,0,22)):
  for stance,expected in ((0,hp),(2,chip),(1,0)):
   for reverse in (False,True):
    place=[40+gap,40] if reverse else [40,40+gap]
    reset(7,reverse);write('mk_x',place);api.command(f'SET_INPUT 1 {({0:0,2:1024,1:32})[stance]} 200')
    for _ in range(4):run('mk_simulated')
    write('mk_x',place);write('mk_damage',[0]*4);write('mk_pending_damage',[0]*4);write('damage_fraction',[60,60]);write('mk_action',[action,0]);write('mk_action_tick',[0,0]);write('mk_skill_step',[0,0]);write('mk_strike_kind',[0,0]);write('attack_facing',[int(reverse),int(not reverse)])
    hit=end=None;top=0
    for t in range(1,90):
     run('mk_simulated');top=max(top,num('mk_jump_height'))
     if hit is None and num('mk_pending_damage',4)>>16:hit=t-1
     if end is None and num('mk_action')==0:end=t;break
    assert end==length,('native length',action,end,length)
    if expected:assert hit is not None and contact[0]<=hit<=contact[1],('native contact',action,stance,reverse,hit)
    else:assert hit is None,('native miss',action,stance,gap)
    if action==13:assert top==49,top
    for _ in range(40):run('mk_simulated')
    got=effective_damage(read,1);assert got==(expected*100+60)//120,('native damage',action,stance,got,expected)
    calendar.append([action,stance,reverse,gap,hit,end,expected])
 # Both bosses cast native shots; Shang cannot jump, duck, block or kick.
 for f in (7,8):
  reset(f);write('mk_x',[0,112])
  if f==7:press(32);press(128)
  api.command('SET_INPUT 0 2 8');seen=False;started=num('mk_game_ticks',2)
  # Draw publications are not simulation ticks. Faster rendering can publish
  # twenty frames before Shang completes his 26-tick startup. The exact
  # release/recovery boundaries are asserted independently below.
  while ((num('mk_game_ticks',2)-started)&65535)<60 and not seen:
   frame();seen=num('mk_projectile')==f+1
  assert seen,('shot',f,(num('mk_game_ticks',2)-started)&65535)

 casts=[]
 for f,duration,releases,charge in ((7,60,[13],0),(8,108,[26,67],21),(8,149,[26,67,108],21),(8,190,[26,67,108,149],21)):
  for reverse in (False,True):
   reset(f,reverse);write('mk_x',[96,112] if reverse else [16,0]);write('mk_camera',[48])
   write('mk_boss_burst',[len(releases),2]);write('mk_action',[11,0]);write('mk_action_tick',[0,0]);write('attack_facing',[int(reverse),int(not reverse)]);write('mk_projectile',[0,0]);write('mk_projectile_age',[0,0])
   seen=[];origin=None
   for tick in range(duration+1):
    run('mk_simulated')
    assert num('mk_action')==(11 if tick<duration else 0),('cast recovery',f,reverse,tick)
    if tick in releases:
     assert num('mk_projectile')==f+1 and num('mk_projectile_age')==1,('cast release',f,reverse,tick)
     seen.append(tick);origin=int.from_bytes(read('mk_projectile_x',2),'little',signed=True)+num('mk_camera')
    elif num('mk_projectile') and num('mk_projectile_age')<=charge:
     assert int.from_bytes(read('mk_projectile_x',2),'little',signed=True)+num('mk_camera')==origin,('skull charge drift',reverse,tick)
   casts.append([f,int(reverse),duration,seen,charge])
 # Check displayed cast selection and save real framebuffer previews.
 import numpy as np
 from PIL import Image
 meta=json.loads((O/'bosses.json').read_text());screens=[]
 pal=np.frombuffer((O/'MK.DAT').read_bytes()[:16],np.uint8).astype(int)
 colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
 for f,release,duration in ((7,13,60),(8,26,108)):
  for tick in (0,release,duration-12):
   reset(f);write('mk_x',[16,112]);write('mk_action',[11,0]);write('mk_action_tick',[tick,0]);write('attack_facing',[0,1]);frame()
   phase=num('mk_action_tick')-1;p=meta['poses'][meta['sequences'][f-7][5][phase]]
   assert int.from_bytes(read('draw_stamp',60)[40:44],'little')==p[0],('displayed cast pose',f,tick,phase)
   raw=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80)
   pic=np.stack((raw>>4,raw&15),axis=-1).reshape(128,160)
   screens.append(Image.fromarray(colors[pic]).resize((320,256),Image.Resampling.NEAREST))
 preview=Image.new('RGB',(960,512))
 for n,pic in enumerate(screens):preview.paste(pic,(n%3*320,n//3*256))
 preview.save(O/'boss-cast-preview.png')
 speeds=[]
 for f,speed in ((7,72),(8,63)):
  for reverse in (False,True):
   reset(f,reverse);write('mk_x',[112,0] if reverse else [0,112]);write('mk_projectile',[f+1,0]);write('mk_projectile_flip',[int(reverse),0]);write('mk_projectile_age',[0,0]);write('shot_fraction',[0,0]);start=155 if reverse else -25;write('mk_projectile_x',list((start&65535).to_bytes(2,'little'))+[0,0]);expected=0
   camera=num('mk_camera')
   for tick in range(30):
    run('mk_simulated')
    if (f!=8 or tick>=21) and tick%11!=3:expected+=speed
    actual=int.from_bytes(read('mk_projectile_x',2),'little',signed=True)+num('mk_camera')-camera
    assert actual==start+(-1 if reverse else 1)*(expected//16),('boss projectile velocity',f,reverse,tick,actual,expected)
   speeds.append([f,int(reverse),speed])
 # Native startup collision and hit launch, including a morphed owner.
 native=json.loads((O/'skull-contact-reference.json').read_text())
 source=next(c for c in native['cases'] if c['gap']==140 and c['mode']=='hit')
 contact=source['health_changes'][0][0]
 heights=[max(0,(104*65536-(v[6]*65536+v[13]))*4//(7*65536)) for v in source['trace'][contact+1:contact+35]]
 skull_cases=[]
 for reverse in (False,True):
  for age in (0,11,12,13,21,22):
   for block in (False,True):
    reset(8,reverse)
    if block:
     api.command('SET_INPUT 1 1024 200');api.frames(4);run('mk_simulated');assert read('mk_stance',2)[1]==2
    write('mk_blocks',[0,0,0,0]);write('mk_x',[80,40] if reverse else [20,65]);write('position_fraction',[0,0]);write('mk_camera',[48])
    write('mk_morph',[1,0]);write('mk_projectile',[9,0]);write('mk_projectile_age',[age,0]);write('shot_fraction',[0,0]);write('mk_projectile_flip',[int(reverse),0]);write('attack_facing',[int(reverse),int(not reverse)])
    target=40 if reverse else 65;write('mk_projectile_x',list((target+12).to_bytes(2,'little'))+[0,0])
    run('mk_simulated');damage=int.from_bytes(read('mk_damage',4)[2:],'little');connected=age in (12,22)
    assert damage==(20 if connected else 0),('skull startup/damage',reverse,age,block,damage)
    assert int.from_bytes(read('mk_blocks',4)[2:],'little')==0,('skull unblockable',reverse,age)
    if connected:
     assert read('mk_action',2)[1]==4 and read('launch_velocity',2)[1]==127
     origin=(read('mk_x',2)[1]+num('mk_camera'))*16+read('position_fraction',2)[1]
     api.command('CLEAR_INPUT 1')
     for tick,height in enumerate(heights):
      run('mk_simulated')
      assert read('mk_launch_height',2)[1]==height,('native skull height',reverse,tick,read('mk_launch_height',2)[1],height)
      position=(read('mk_x',2)[1]+num('mk_camera'))*16+read('position_fraction',2)[1]
      assert position==origin+(-12 if reverse else 12)*tick,('native skull horizontal',reverse,tick,position,origin)
    skull_cases.append([int(reverse),age,int(block),damage])
 # A skull retains its charge/speed even when Shang changes fighter.
 for morph in (0,1,7):
  reset(8);write('mk_x',[0,112]);write('mk_morph',[morph,0]);write('mk_projectile',[9,0]);write('mk_projectile_age',[0,0]);write('shot_fraction',[0,0]);write('mk_projectile_flip',[0,0]);write('mk_projectile_x',[231,255,0,0])
  expected=0;camera=num('mk_camera')
  for tick in range(30):
   run('mk_simulated')
   if tick>=21 and tick%11!=3:expected+=63
   assert num('mk_projectile')==9
   assert int.from_bytes(read('mk_projectile_x',2),'little',signed=True)+num('mk_camera')-camera==-25+expected//16,('morph skull velocity',morph,tick)
 selected=[]
 for seed,count in ((0,4),(1,2),(0x80000000,3)):
  api.command('CLEAR_INPUT 0');api.frames(8);reset(8);assert num('mk_action')==0
  write('boss_random',list(seed.to_bytes(4,'little')));api.command('SET_INPUT 0 2 40')
  for _ in range(8):
   frame()
   if num('mk_action')==11:break
  api.command('CLEAR_INPUT 0')
  assert num('mk_action')==11 and num('mk_boss_burst')==count,('native burst selection',seed,num('mk_action'),num('mk_boss_burst'))
  selected.append([seed,count])
 reset(8)
 for key in (16,32,512,256,1024):
  press(key);frame();assert num('mk_action')==num('mk_stance')==num('mk_jump_height')==0,('Shang invalid normal',key)
 before=num('mk_x')+num('mk_camera');press(64,18);assert num('mk_x')+num('mk_camera')<before,'Shang walk in world coordinates'
 press(3072);assert num('mk_morph')==1
 api.command('SET_INPUT 0 16 8');seen=False
 for _ in range(12):frame();seen|=num('mk_jump_height')>0
 assert seen,'Morphed Shang must regain normal jumps'
 report.update(passed=True,skull_contacts=skull_cases,skull_flight_fields=34,morph_preserves_skull=True,moves=results,boss_projectiles=True,native_casts=casts,selected_bursts=selected,cast_framebuffer_pose_checks=len(screens),native_projectile_speeds=speeds,shang_restrictions=True,morph_restores_jump=True,audio_underflows=0,missed_video_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'boss-moves-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))

