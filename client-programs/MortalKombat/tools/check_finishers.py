"""Integrated frontend, seven scrolling arenas, launch reactions and CPU smoke tests."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from hud_reference import overlay_health
from sequence_reference import overlay_banner
from blood_reference import overlay_blood
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/('liu-test' if '--liu-only' in sys.argv else 'pit-test' if '--pit-only' in sys.argv else 'finishers-test');RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
g=json.loads((O/'assets.json').read_text());w=json.loads((O/'world.json').read_text());front=json.loads((O/'frontend.json').read_text());pack=(O/'MK.DAT').read_bytes();world=(O/'WORLD.DAT').read_bytes()
pal=np.frombuffer(pack[:16],np.uint8).astype(int);colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:copy_fixture(src,dst)
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nAudioMasterVolume=100\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest());cache=None
try:
 proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 command=api.command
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
 def write(n,values):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,values)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def press(player,key,fields=4):api.command(f'SET_INPUT {player} {key} {fields}')
 def clear():
  for i in range(2):api.command(f'CLEAR_INPUT {i}')
 run('mk_front_ready');write('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym);api.fixture_roster()
 def reset(f=1):
  api.fixture_roster()
  write('valid',[0,0]) # Synthetic aborts must discard the Pit decoder's borrowed bounds.
  clear();write('mk_game_mode',[1]);write('mk_fatality',[0]);write('mk_round_state',[0]);write('mk_match_done',[0]);write('mk_round_wins',[0,0]);write('mk_fighter',[f,(f+1)%7]);write('mk_x',[16,96]);write('mk_timer',[99]);write('mk_damage',[0,0,0,0]);write('mk_camera',[48])
  for name in ['mk_action','mk_action_tick','mk_stance','mk_movement_step','mk_movement_tick','mk_movement_done','mk_jump_height','mk_launch_height','launch_velocity','mk_guard_stun','mk_projectile','mk_blood_age','mk_ending_step','mk_ending_tick','mk_ending_done','mk_skill_step','mk_skill_tick','motion_last','motion_age']:
   write(name,[0,0])
  write('motion_history',[0]*4)
  for _ in range(3):run('mk_presented')
 if '--fatal-only' not in sys.argv and '--pit-only' not in sys.argv:
  jumps=[]
  for f in range(7):
   for player in range(2):
    reset(f);write('mk_fighter',[f,f]);start=num('vsync_counter',2);press(player,16,12);heights=[];air=False
    # Drawing may now publish every field; bound the wait by game time.
    while ((num('vsync_counter',2)-start)&65535)<80:
     run('mk_presented');heights.append(read('mk_jump_height',2)[player]);air|=read('mk_stance',2)[player]==4
     if air and read('mk_stance',2)[player]==0:break
    elapsed=(num('vsync_counter',2)-start)&65535
    assert air and max(heights)>30 and read('mk_stance',2)[player]==0,('jump',f,player,heights)
    assert 45<=elapsed<=80,('jump clock',f,player,elapsed)
    jumps.append([f,player,elapsed,max(heights)])
   print('jump',g['fighters'][f],flush=True)
  report['jumps']=jumps
  reset();write('mk_round_state',[5]);write('mk_round_winner',[0]);write('mk_round_tick',[0,0]);write('mk_damage',[0,0,100,0]);start=num('vsync_counter',2)
  while num('mk_round_state')==5:run('mk_presented')
  elapsed=(num('vsync_counter',2)-start)&65535;assert 238<=elapsed<=250,('finish time',elapsed);report['finish_fields']=elapsed
  reset();unused=api.memory('SPIRAM',63*65536+12000,128)
  write('mk_blood_age',[1,0]);write('mk_blood_x',[40,0,0,0]);api.frames(65);run('mk_presented')
  assert read('mk_blood_age',2)==bytes(2)
  assert api.memory('SPIRAM',63*65536+12000,128)==unused
  report['transient_blood_only']=True
 reset();file_state=read('walk_cache',42);write('mk_action',[0,14]);write('mk_stun',[0,60])
 for _ in range(5):run('mk_presented')
 assert read('walk_cache',42)==file_state,'Frozen drawing corrupted the open FAT handle'
 report['freeze_preserves_fatality_file']=True
 patterns=[[128,0,128,0,128,2],[64,0,64,0,64,1],[128,32,128,2],[128,0,128,64,0,64,1024],[128,64,0,64,0,64,2],[32,64,16,128,32],[16,0,16]]
 fat=json.loads((O/'fatalities.json').read_text());fatdata=(O/'FATAL.DAT').read_bytes();cases=[];playback_gaps=[]
 # Independently reject a timeout/victory capture masquerading as a fatality.
 import struct
 for victim in range(7):
  folder=R/f'build/fatal-sprites-5-{victim}'
  meta=json.loads((folder/'sprites.json').read_text());assert meta['command_version']==2
  heights=[struct.unpack_from('<h',p.read_bytes(),0xcc4c)[0] for p in folder.glob('*.wram')]
  assert min(heights)<0,('Liu native uppercut must launch the victim',victim)
 report['liu_native_uppercut_victims']=7
 for cpu in (() if '--pit-only' in sys.argv else (False,True)):
  for f in ([5] if '--liu-only' in sys.argv else range(7)):
   reset(f);winner=int(cpu);victim=1-winner;write('mk_fighter',[((f+1)%7 if cpu else f),(f if cpu else (f+1)%7)])
   api.fixture_fatalities((f+1)%7 if cpu else f,f if cpu else (f+1)%7)
   resident_file_state=read('walk_cache',42)
   gap=44 if f==6 else 60 if f in (3,5) else 22;write('mk_x',[32,32+gap]);write('mk_round_state',[5]);write('mk_round_tick',[0,0]);write('mk_round_winner',[winner]);write('mk_round_wins',[0,1] if cpu else [1,0]);write('mk_damage',[100,0,0,0] if cpu else [0,0,100,0]);write('mk_game_mode',[0 if cpu else 1])
   if not cpu:
    for k,key in enumerate(patterns[f]):
     if k<len(patterns[f])-1 or f in (5,6):key|=1024
     press(0,key,8);api.frames(12)
   for _ in range(100):
    run('mk_presented')
    if num('mk_fatality')>=2:break
   assert num('mk_fatality')==2,('fatality command',cpu,f,num('mk_round_state'),read('motion_history',4))
   assert read('walk_cache',42)==resident_file_state,('fatality start performed file IO',cpu,f)
   assert num('mk_audio_underflows')==0,('fatality start audio',cpu,f,num('audio_music_underruns'),list(read('audio_sfx_underruns',2)))
   if f==5 and not cpu:
    while num('mk_fatal_tick',2)<44:run('mk_presented')
    frame=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80)
    pixels=np.stack((frame>>4,frame&15),axis=-1).reshape(128,160)
    Image.fromarray(colors[pixels]).resize((640,512),Image.Resampling.NEAREST).save(O/'liu-fatality-emulator.png')
   while num('mk_fatal_tick',2)<90:run('mk_presented')
   tick=num('mk_fatal_tick',2);clock_start=num('vsync_counter',2);simulation_start=num('simulation_field',2)
   start_lag=(clock_start-simulation_start)&65535
   assert start_lag<=30,('initial fatality drawing lag',cpu,f,start_lag)
   record=json.loads((O/'fatal-sprites.json').read_text())['clips'][f*7+(f+1)%7]
   clip=fatdata[record['offset']:record['offset']+record['bytes']]
   resident=api.memory('SPIRAM',63*65536+32768,1800)
   assert all(resident[a+4:a+9]==clip[a+4:a+9] for a in range(0,1800,9)),('loaded actor scripts',cpu,f)
   import struct
   p=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80)
   actual=np.stack((p>>4,p&15),axis=-1).reshape(128,160)
   expected=np.zeros((128,160),np.uint8)
   origins=read('fatal_origin',2)
   for actor in (0,1):
    offset,dx,y,width,height=struct.unpack_from('<IhBBB',clip,(min(tick//4,99)*2+actor)*9)
    x=(origins[actor]+(48-dx-width if cpu else dx))&~1
    if cpu:offset+=width//2*height
    p=np.frombuffer(clip[offset:offset+width//2*height],np.uint8).reshape(height,width//2)
    pixels=np.stack((p>>4,p&15),axis=-1).reshape(height,width)
    lo=max(x,0);hi=min(x+width,160)
    if hi>lo:
     image=pixels[:,lo-x:hi-x];dst=expected[y:y+height,lo:hi];dst[image!=0]=image[image!=0]
   assert np.array_equal(actual[expected!=0],expected[expected!=0]),('anchored fatality pixels',cpu,f,tick,list(origins))
   # Scenery above the fighters stays in the resident world; only its colors change.
   fw=json.loads((O/'world-fast.json').read_text());desc=fw['stages'][num('mk_stage')];raw=(O/'WORLD_FAST.DAT').read_bytes()
   rgb=np.stack((pal%8,(pal//8)%8,(pal//64)*7/3),-1);remap=((rgb[:,None]*.4-rgb[None,:])**2).sum(-1).argmin(-1)
   for y in range(10,18):
    rate=fw['scroll_rates_q4'][num('mk_stage')][0][y];shift=(48+int((num('mk_camera')-48)*rate/16))&254
    address=desc['disk']+desc['layers'][0]['base']+y*208+shift//2
    rawrow=np.frombuffer(raw[address:address+80],np.uint8);source=np.stack((rawrow>>4,rawrow&15),-1).reshape(160)
    assert np.array_equal(actual[y],remap[source]),('fatality background remap',cpu,f,y)

   if f==6 and not cpu:Image.fromarray(colors[actual]).resize((640,512),Image.Resampling.NEAREST).save(O/'fatality-emulator.png')
   # Run through the announcer and completed kill without skipping animation.
   last_cycle=api.command('READ_REGS')['cycle'];gaps=[]
   while num('mk_fatality')==2:
    run('mk_presented')
    simulation_elapsed=(num('simulation_field',2)-simulation_start)&65535
    assert num('mk_fatal_tick',2)==min(400,tick+simulation_elapsed),('fatality field clock',cpu,f,tick,simulation_elapsed,num('mk_fatal_tick',2))
    cycle=api.command('READ_REGS')['cycle'];gaps.append((cycle-last_cycle)&0xffffffff);last_cycle=cycle
    assert num('mk_audio_underflows')==0,('fatality playback audio',cpu,f,num('mk_fatal_tick',2),num('audio_music_underruns'),list(read('audio_sfx_underruns',2)))
   assert read('mk_round_wins',2)[winner]==2 and num('mk_round_state')==2
   assert read('walk_cache',42)==resident_file_state,('fatality playback performed file IO',cpu,f)
   assert num('mk_audio_underflows')==0 and num('walk_missed')==0, ('stream timing',num('mk_audio_underflows'),num('walk_missed'),num('walk_error'))
   wall_fields=(num('vsync_counter',2)-clock_start)&65535
   # The starting image can be published after its simulation field. Account
   # for that measured lag; every subsequent sampled tick is checked above.
   assert num('mk_fatal_tick',2)==400
   assert 400-tick<=simulation_elapsed<=430-tick
   assert 400-tick<=wall_fields+start_lag and wall_fields<=430-tick,('fatality field duration',cpu,f,tick,wall_fields,start_lag)
   cases.append([cpu,f]);print('fatality',cpu,f,flush=True)
   playback_gaps.append(dict(cpu=cpu,fighter=f,elapsed_fields=wall_fields,starting_tick=tick,start_render_lag_fields=start_lag,simulation_elapsed_fields=simulation_elapsed,ending_tick=400,longest_gap_ms=max(gaps)/28636.36))
   playback_gaps[-1]['drawing_updates_per_second']=28636360*len(gaps)/sum(gaps)
   # Once the final scene is committed, only the result overlay should move.
   for _ in range(3):run('mk_presented')
   final_image=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80).copy()
   times=[]
   for _ in range(45):
    write('mk_round_tick',[0,0]);run('mk_presented');times.append(api.command('READ_REGS')['cycle'])
    assert num('walk_missed')==0 and num('mk_audio_underflows')==0
   final_after=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80)
   assert np.array_equal(final_image[10:52],final_after[10:52]) and np.array_equal(final_image[76:],final_after[76:]),('retained final actors',cpu,f)
   result_gaps=[(b-a)&0xffffffff for a,b in zip(times,times[1:])]
   result_rate=28636360*len(result_gaps)/sum(result_gaps)
   assert result_rate>=30,('post-fatality banner drawing rate',cpu,f,result_rate)
   playback_gaps[-1]['winner_banner_updates_per_second']=result_rate
 report['fatalities']=cases
 report['playback_gaps']=playback_gaps
 report['independent_actor_anchors']=True
 for victim in range(7):
  native=fat['clips'][49+victim]
  assert native['source_capture_version']==2 and min(y[1] for y in native['native_y_trace'])<0 and native['native_y_trace'][-1][1]>=600,('Pit must reach spikes',victim)
 report['pit_native_spike_landings']=7
 # Real player uppercuts must retain the selected winner while the victim launches.
 from pit_reference import frame as pit_frame
 bundles=json.loads((O/'fatal-cache.json').read_text())['bundles']
 pit_openings=[]
 for victim in range(7):
  for facing in (0,1):
   f=(victim+1)%7;reset(f);write('mk_fighter',[f,victim]);write('mk_roster',[f,victim]);api.fixture_fatalities(f,victim)
   write('mk_stage',[2]);write('mk_x',[44,66] if not facing else [66,44]);run('mk_presented')
   write('mk_round_state',[5]);write('mk_round_tick',[0,0]);write('mk_round_winner',[0]);write('mk_round_wins',[1,0]);write('mk_damage',[0,0,100,0]);press(0,34,8)
   for _ in range(30):
    run('mk_presented')
    if num('mk_fatality')==2:break
   assert num('mk_fatality')==2 and num('fatal_pit')==1,('player Pit command',f,victim,facing)
   for cutoff in (12,64,88):
    while num('mk_fatal_tick',2)<cutoff:run('mk_presented')
    tick=num('mk_fatal_tick',2);pid=num('mk_pose_shown',2);p=g['poses'][pid] if pid<len(g['poses']) else (g['poses']+g['combat_poses'])[pid]
    assert p['fighter']==g['fighters'][f],('Pit changed winner',f,p)
    background=pit_frame(fatdata,bundles[f*7+victim],victim,tick,facing,44 if facing else 66,darken=True)
    expected=background.copy()
    if pid<len(g['poses']) and g.get('sprite_storage')!='unified-packed':width=48;height=80;a=g['pose_offset']+pid*3840+facing*1920;x=read('mk_shown',9)[1];y=38
    else:
     width=p['width'];height=p['height'];a=p['offset']+facing*width*height//2
     x=read('mk_shown',9)[1]+(48-width-p['x_offset'] if facing else p['x_offset']);y=38+p['y_offset']
    raw=np.frombuffer(pack[a:a+width*height//2],np.uint8).reshape(height,width//2);pixels=np.stack((raw>>4,raw&15),axis=-1).reshape(height,width)
    left=max(0,x);right=min(160,x+width);top=max(10,y);bottom=min(126,y+height)
    if tick<80:
     art=pixels[top-y:bottom-y,left-x:right-x];dest=expected[top:bottom,left:right];dest[art!=0]=art[art!=0]
    raw=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80);actual=np.stack((raw>>4,raw&15),axis=-1).reshape(128,160)
    if tick<80:assert np.count_nonzero(expected!=background)>100,('winner invisible',f,facing)
    if not np.array_equal(actual,expected):
     Image.fromarray(colors[actual]).resize((640,512),Image.Resampling.NEAREST).save(O/'pit-opening-actual.png')
     Image.fromarray(colors[expected]).resize((640,512),Image.Resampling.NEAREST).save(O/'pit-opening-expected.png')
    assert np.array_equal(actual,expected),('Pit live uppercut pixels',f,victim,facing,tick,int((actual!=expected).sum()))
    if victim==0 and not facing and cutoff==12:Image.fromarray(colors[actual]).resize((640,512),Image.Resampling.NEAREST).save(O/'pit-uppercut-emulator.png')
   pit_openings.append([f,victim,facing,tick]);print('Pit uppercut',f,victim,facing,flush=True)
 report['player_pit_openings']=pit_openings
 # CPU uppercut on the Pit selects the stage finisher.
 reset();api.fixture_fatalities(1,2);write('mk_stage',[2]);run('mk_presented');write('mk_round_state',[5]);write('mk_round_tick',[0,0]);write('mk_round_winner',[1]);write('mk_round_wins',[0,1]);write('mk_damage',[100,0,0,0]);write('mk_game_mode',[0]);write('mk_x',[44,66])
 pit_file_state=read('walk_cache',42)
 for _ in range(100):
  run('mk_presented')
  if num('mk_fatality')==2:break
 assert num('mk_fatality')==2 and num('fatal_pit')==1,'CPU Pit fatality'
 while num('mk_fatal_tick',2)<120:run('mk_presented')
 import struct
 expected=pit_frame(fatdata,bundles[1*7+2],1,num('mk_fatal_tick',2),1,44,darken=True)
 p=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80);actual=np.stack((p>>4,p&15),axis=-1).reshape(128,160)
 if not np.array_equal(actual,expected):
  Image.fromarray(colors[actual]).resize((640,512),Image.Resampling.NEAREST).save(O/'pit-actual-debug.png')
  Image.fromarray(colors[expected]).resize((640,512),Image.Resampling.NEAREST).save(O/'pit-expected-debug.png')
  raise AssertionError(('Pit framebuffer differs from mirrored native capture',num('mk_fatal_tick',2),int((actual!=expected).sum())))
 Image.fromarray(colors[actual]).resize((640,512),Image.Resampling.NEAREST).save(O/'pit-fatality-emulator.png')
 while num('mk_fatality')==2:run('mk_presented')
 assert read('walk_cache',42)==pit_file_state,'Pit playback performed file IO'
 assert read('mk_round_wins',2)[1]==2 and num('mk_round_state')==2
 assert num('mk_audio_underflows')==0 and num('walk_missed')==0, ('stream timing',num('mk_audio_underflows'),num('walk_missed'),num('walk_error'))
 report.update(passed=True,cpu_pit_fatality=True,resident_fatality_playback=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/('liu-checks.json' if '--liu-only' in sys.argv else 'pit-checks.json' if '--pit-only' in sys.argv else 'finishers-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))


