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
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/('retained-scroll-test' if '--retained-effects' in sys.argv else 'throw-art-test' if '--throws' in sys.argv else 'world-test');RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
g=json.loads((O/'assets.json').read_text());w=json.loads((O/'world.json').read_text());front=json.loads((O/'frontend.json').read_text());pack=(O/'MK.DAT').read_bytes();world=(O/'WORLD.DAT').read_bytes()
if json.loads((O/'build.json').read_text()).get('background_mode')=='sfa-single-plane':
 w=json.loads((O/'world-fast.json').read_text());world=(O/'WORLD_FAST.DAT').read_bytes()
resident=bytearray(pack);front_data=(O/'FRONT.DAT').read_bytes()
for region in g.get('directional_jump_extra',[]):
 resident.extend(bytes(max(0,region['slot']+region['bytes']-len(resident))))
 resident[region['slot']:region['slot']+region['bytes']]=front_data[region['disk']:region['disk']+region['bytes']]
pack=bytes(resident)
victims=json.loads((O/'throw-victims.json').read_text());victim_art=(O/'THROW_VICTIMS.DAT').read_bytes()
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
 def unpack(b,width,height):
  a=np.frombuffer(b,np.uint8).reshape(height,width//2);return np.stack((a>>4,a&15),axis=-1).reshape(height,width)
 def frame(check=True):
  run('mk_presented')
  assert num('walk_error')==0,('load',num('walk_error'))
  assert num('walk_missed')==0 and num('mk_audio_underflows')==0,('deadlines',num('walk_missed'),num('mk_audio_underflows'),num('mk_deadline_work'),list(read('audio_sfx_underruns',2)),num('audio_music_underruns'),num('audio_music_head'),num('audio_music_tail'))
  if not check:return
  state=read('mk_shown',9);stage=state[0];camera=num('mk_camera');phase=num('mk_stage_shown',2);presentation=(num('mk_presentations',2)-1)&65535
  assert phase==(num('mk_game_ticks',2)//8)&31 and num('world_cloud')==(num('mk_game_ticks',2)//6)&255,'animation follows simulation time'
  data=w['stages'][stage];out=np.zeros((128,160),np.uint8)
  for layer,desc in enumerate(data['layers']):
   width=w['width'];stride=width//2
   raw=unpack(world[data['disk']+desc['base']:data['disk']+desc['base']+128*stride],width,128).copy()
   if desc['frame_bytes']:
    a=data['disk']+desc['animation']+desc['sequence'][phase]*desc['frame_bytes'];raw[desc['top']:desc['bottom']]=unpack(world[a:a+desc['frame_bytes']],width,desc['bottom']-desc['top'])
   for y in range(128):
    shift=48+int((camera-48)*w['scroll_rates_q4'][stage][layer][y]/16)
    if stage==2 and layer==0 and 18<=y<78:shift+=num('world_cloud')*(4 if y<41 else 3 if y<64 else 2)
    shift&=254;src=raw[y,(np.arange(160)+shift)%256]
    if layer:out[y][src!=0]=src[src!=0]
    else:out[y]=src
  ids=np.frombuffer(read('mk_pose_shown',4),'<u2');air=read('mk_draw_air',2)
  for i,pid in enumerate(ids):
   x=state[1+i];flip=state[5+i];top=38-int(air[i])
   pixels_pack=pack
   owner=num('mk_throw_owner')
   if owner and i!=owner-1 and num('victim_art_loaded')!=255 and num('victim_art_loaded')==read('mk_fighter',2)[0]*7+read('mk_fighter',2)[1]:
    attacker=owner-1;fs=read('mk_fighter',2);t=max(0,num('mk_throw_tick')-1)
    p=victims['poses'][victims['pairs'][fs[attacker]][fs[i]][t]]
    width=p['width'];height=p['height'];top+=p['y_offset'];x+=48-width-p['x_offset'] if flip else p['x_offset'];a=p['offset']+flip*width*height//2;pixels_pack=victim_art
   elif pid<len(g['poses']) and g.get('sprite_storage')!='unified-packed':width=48;height=80;a=g['pose_offset']+(int(pid)*2+flip)*1920
   else:
    assert pid<len(g['poses'])+len(g['combat_poses']),('invalid pose',int(pid),list(read('mk_fighter',2)),list(read('mk_action',2)),list(read('mk_action_tick',2)),list(read('mk_skill_step',2)),list(read('mk_skill_tick',2)));p=(g['poses']+g['combat_poses'])[pid];width=p['width'];height=p.get('height',84);top+=p.get('y_offset',0);x+=48-width-p['x_offset'] if flip else p['x_offset'];a=p['offset']+flip*width*height//2
   pixels=unpack(pixels_pack[a:a+width*height//2],width,height)
   if read('mk_action',2)[i]==14:pixels=np.array([0,4,4,4,4,4,4,14,14,14,14,14,14,14,14,15],np.uint8)[pixels]
   l=max(0,x);r=min(160,x+width);t=max(10,top);b=min(128,top+height)
   if r>l and b>t:
    src=pixels[t-top:b-top,l-x:r-x];out[t:b,l:r][src!=0]=src[src!=0]
  # Projectile overlay remains independent of the background layers.
  for i,kind in enumerate(read('mk_projectile',2)):
   if not kind:continue
   xx=int.from_bytes(read('mk_projectile_x',4)[i*2:i*2+2],'little',signed=True)&~1
   if kind==7:
    facing=read('mk_projectile_flip',2)[i];hand=state[1+i]+(8 if facing else 40);tail=xx+(32 if facing else 0);l=max(0,tail if facing else hand);r=min(160,hand if facing else tail);out[69,l:r]=8
   flip=read('mk_projectile_flip',2)[i];phase0=read('mk_projectile_age',2)[i]//4&1;a=g['shot_offsets'][kind-1]+flip*512+phase0*256;src=unpack(pack[a:a+256],32,16);l=max(0,xx);r=min(160,xx+32)
   top={3:65,4:70,6:58}.get(kind,62)
   if r>l:out[top:top+16,l:r][src[:,l-xx:r-xx]!=0]=src[:,l-xx:r-xx][src[:,l-xx:r-xx]!=0]
  overlay_blood(out,pack,g,read);overlay_banner(out,pack,g,num('mk_banner_shown'),num('mk_slide_shown'));overlay_health(out,np.frombuffer(read('mk_damage',4),'<u2'),num('mk_timer'),read('mk_round_wins',2))
  actual=unpack(api.combat_framebuffer(sym,verify_scanout=True),160,128)
  if not np.array_equal(actual,out):
   Image.fromarray(colors[actual]).save(O/'world-actual.png');Image.fromarray(colors[out]).save(O/'world-expected.png');np.savez(O/'world-mismatch.npz',actual=actual,expected=out,sram=np.frombuffer(cache,np.uint8))
  assert np.array_equal(actual,out),('world pixels',stage,camera,presentation,ids.tolist(),np.count_nonzero(actual!=out))
  return actual
 def reset(fighter=1):
  clear();write('mk_game_mode',[1]);write('mk_timer',[99]);write('mk_round_state',[0]);write('mk_round_wins',[0,0]);write('mk_fighter',[fighter,fighter]);write('mk_x',[44,68]);write('mk_camera',[48])
  for name in ['mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_jump_height','mk_guard_stun','mk_skill_step','mk_skill_tick','mk_stun','mk_projectile','mk_blood_age','mk_launch_height','launch_velocity','mk_ending_step','mk_ending_tick','mk_ending_done','mk_movement_step','mk_movement_tick','mk_movement_done']:write(name,[0,0])
  for name in ['mk_damage','mk_hits','mk_blocks','motion_history']:write(name,[0]*4)
  for _ in range(3):frame()
 run('mk_front_ready');assert num('mk_front_state')==1
 press(0,128);api.frames(6);assert num('mk_difficulty')==2
 press(0,32);api.frames(6);press(0,32);api.frames(6);assert num('mk_title_choice')==2
 press(0,8);api.frames(40);assert num('mk_front_state')==1 and num('mk_net_requested')==1,'UZENET waiting room'
 press(0,1);api.frames(8);assert num('mk_front_state')==1,'cancel online selection'
 press(0,16);api.frames(6);press(0,8);api.frames(8);assert num('mk_front_state')==2 and num('mk_game_mode')==1
 for _ in range(2):run('mk_front_presented')
 # Verify mixed scanout references the selected mini-animation strip.
 rows=read('walk_scanrows',387);a=int.from_bytes(rows[48*3:48*3+3],'big')
 assert a in (61*65536,62*65536),('corner buffer',a)
 assert all(int.from_bytes(rows[y*3:y*3+3],'big')==a+(y-48)*80 for y in range(48,128))
 # Miniatures are now composed from separate player halves into a framebuffer.
 # Compare the actual pixels, not the obsolete precomposed-asset address.
 phase=(num('mk_front_tick',2)//12)%4
 base=int(next(l.split()[2].rstrip('UL') for l in (O/'front_assets.h').read_text().splitlines() if l.startswith('#define MK_CORNER_BASE ')))
 frontpack=(O/'FRONT.DAT').read_bytes()
 expected=np.empty((80,80),np.uint8)
 for i,f in enumerate(read('mk_fighter',2)):
  offset=base+(f*8+phase*2+i)*3200
  expected[:,i*40:(i+1)*40]=np.frombuffer(frontpack[offset:offset+3200],np.uint8).reshape(80,40)
 assert api.memory('SPIRAM',a,6400)==expected.tobytes(),'corner pixels'
 press(0,256);api.frames(8);assert num('mk_front_state')==3
 press(1,256);run('mk_presented');print('first presentation audio',num('audio_music_underruns'),flush=True);api.fight_ready(sym);api.fixture_roster()
 report['title_and_selection']=True
 # The old persistent-stain slot must no longer affect the rendered floor.
 api.command('WRITE_MEM SPIRAM '+str(63*65536+12000)+' '+' '.join(['255']*128))
 for _ in range(3):frame()
 if '--retained-effects' in sys.argv:
  cases=[]
  for arena in range(7):
   reset(1);write('mk_stage',[arena]);write('mk_x',[16,96]);frame()
   for camera in (0,2,48,96,94,32,0):
    write('mk_camera',[camera]);write('mk_damage',[0]*4);write('mk_round_state',[0])
    write('mk_projectile',[2,4]);write('mk_projectile_age',[0,0]);write('mk_projectile_flip',[1,0]);write('mk_projectile_x',[50,0,70,0])
    write('mk_blood_age',[1,1]);write('mk_blood_heavy',[0,1]);write('mk_blood_flip',[0,1]);write('mk_blood_x',[48,0,80,0]);write('mk_blood_y',[30,36])
    write('mk_banner',[1]);write('mk_banner_slide',[0]);frame()
    write('mk_projectile',[0,0]);write('mk_blood_age',[0,0]);write('mk_banner',[0]);write('mk_banner_slide',[0]);write('mk_camera',[96-camera])
    # Both backing buffers must erase the old effects after a camera reversal.
    frame();frame();cases.append([arena,camera])
   print('retained effects',arena,'PASS',flush=True)
  report.update(passed=True,retained_effect_cases=cases,framebuffer_comparisons=147,both_buffer_histories=True,missed_video_deadlines=0,audio_underflows=0)
  sys.exit(0)
 if '--throws' not in sys.argv:
  # Check both buffer histories, including overlap with a clean actor.
  reset(1);write('mk_hold',[1,1])
  for _ in range(4):frame()
  assert read('dirty_actor',2)==bytes([0,0]),'unchanged actors still redraw'
  write('mk_x',[46,68]);frame()
  assert read('dirty_actor',2)==bytes([1,0]),'movement damage must be actor-specific'
  for _ in range(3):frame()
  write('mk_action',[0,14]);write('mk_stun',[0,100]);frame()
  assert read('dirty_actor',2)[1]==1,'ice palette change must invalidate pixels'
  for _ in range(3):frame()
  write('mk_hold',[0,0]);reset(1)
  report['actor_dirty_history_and_overlap']=True
 if '--throws' not in sys.argv and '--scroll-only' not in sys.argv:
  kick_checks=[]
  for f in range(7):
   for facing in (0,1):
    for direction in (-1,1):
     reset(f);write('mk_roster',[f,f]);write('mk_x',[64,112] if not facing else [64,0]);write('mk_stage',[0]);frame()
     press(0,16|(64 if direction<0 else 128),8)
     for _ in range(3):frame()
     clear();press(0,256,6);seen=[]
     for _ in range(24):
      pic=frame()
      if num('mk_action')==9:
       pid=num('mk_pose_shown',2);age=(num('mk_action_tick')-1)&255
       wanted=g['directional_kick_startup_sequences'][f][min(age,15)]
       if not wanted:wanted=int.from_bytes(read('movement_current',2),'little')
       assert pid==wanted,('diagonal kick pose',f,facing,direction,age,pid,wanted)
       seen.append(pid)
      if num('mk_stance')==0:break
     assert len(seen)>=2,('missing directional kick',f,facing,direction,seen)
     kick_checks.append([f,facing,direction,len(seen)])
  report['directional_kick_framebuffers']=kick_checks
  if '--kicks-only' in sys.argv:
   report.update(passed=True,missed_video_deadlines=0,audio_underflows=0);sys.exit(0)
  casts=[]
  for facing in (0,1):
   reset(4);write('mk_roster',[4,4]);write('mk_x',[16,112] if not facing else [112,16]);frame()
   for key in (32,64 if facing else 128,2):
    press(0,key,6);api.frames(6)
   clear();seen=False
   for _ in range(16):
    pic=frame()
    if num('mk_pose_shown',2)==944:
     seen=True
     Image.fromarray(colors[pic]).resize((640,512),Image.Resampling.NEAREST).save(O/f'raiden-cast-{facing}.png')
   assert seen,('Raiden cast not shown',facing)
   casts.append(facing)
  p=g['combat_poses'][944-len(g['poses'])]
  assert p['height']>=50 and p['y_offset']<=26,('Raiden must retain head and torso',p)
  report['raiden_full_body_casts']=casts
 if '--throws' in sys.argv:
  import re
  base=int(re.search(r'MK_BOSS_BASE (\d+)UL',(O/'boss_assets.h').read_text())[1])
  packing=json.loads((O/'throw-victim-pack.json').read_text());stride=packing['record_stride']
  archive=(O/'FATAL.DAT').read_bytes()[packing['fatality_base_bytes']:]
  fs=read('mk_fighter',2)
  assert num('victim_art_loaded')==fs[0]*7+fs[1]
  for i in range(2):
   pair=fs[1-i]*7+fs[i]
   assert api.memory('SPIRAM',base+i*stride,stride)==archive[pair*stride:(pair+1)*stride],'match load cache'
  cases=[]
  for a in range(7):
   for v in range(7):
    write('mk_throw_owner',[0]);reset(a);write('mk_fighter',[a,v]);write('mk_roster',[a,v])
    for i,pair in enumerate((v*7+a,a*7+v)):
     record=archive[pair*stride:pair*stride+packing['record_bytes'][pair]]
     commands=[f'WRITE_MEM SPIRAM {base+i*stride+j} '+' '.join(map(str,record[j:j+128])) for j in range(0,len(record),128)]
     for j in range(0,len(commands),8):api.commands(commands[j:j+8])
    write('victim_art_loaded',[a*7+v])
    for owner in (0,1):
     for tick in (0,12,24,48,72):
      write('mk_x',[40,64]);write('mk_camera',[48]);write('mk_throw_owner',[owner+1]);write('mk_throw_tick',[tick])
      write('throw_fighter',[[a,v][owner]]);write('throw_flip',[owner]);write('throw_damage',[0]);write('throw_origin',[(40 if owner==0 else 64)+48,0])
      write('mk_action',[10,17] if owner==0 else [17,10]);write('mk_action_tick',[0,0]);write('attack_facing',[0,1])
      write('mk_launch_height',[0,0]);write('launch_velocity',[0,0]);write('mk_damage',[0]*4);write('damage_fraction',[60,60]);write('mk_blood_age',[0,0]);write('mk_round_state',[0]);write('mk_timer',[99])
      pic=frame()
      if (a,v,owner,tick)==(0,2,0,24):Image.fromarray(colors[pic]).resize((640,512),Image.Resampling.NEAREST).save(O/'native-throw-preview.png')
     cases.append([a,v,owner])
    write('mk_throw_owner',[0])
   print('throw artwork attacker',a,'PASS',flush=True)
  # Verify the two repurposed slide descriptors through the same pixel oracle.
  slide_frames=0
  for facing in (0,1):
   write('mk_throw_owner',[0]);reset(2);write('mk_roster',[2,2])
   for tick in (0,6,55):
    write('mk_x',[30,100] if not facing else [100,30]);write('mk_camera',[48]);write('mk_action',[12,0]);write('mk_action_tick',[tick,0]);write('attack_facing',[facing,1-facing]);write('mk_hit_latched',[0,0])
    pic=frame();slide_frames+=1
    if facing==0 and tick==6:Image.fromarray(colors[pic]).resize((640,512),Image.Resampling.NEAREST).save(O/'native-slide-preview.png')
  ring_frames=0
  for facing in (0,1):
   reset(3);write('mk_roster',[3,3])
   for phase in (2,4,6):
    write('mk_x',[20,112] if not facing else [112,20]);write('mk_camera',[48]);write('mk_action',[11,0]);write('mk_action_tick',[10,0]);write('attack_facing',[facing,1-facing]);write('mk_skill_step',[phase,0]);write('mk_skill_tick',[0,0]);write('mk_projectile',[4,0]);write('mk_projectile_age',[0,0]);write('mk_projectile_flip',[facing,0]);write('mk_projectile_x',[65,0,0,0])
    pic=frame();ring_frames+=1
    if facing==0 and phase==6:Image.fromarray(colors[pic]).resize((640,512),Image.Resampling.NEAREST).save(O/'native-ring-preview.png')
  report.update(passed=True,cases=cases,framebuffer_comparisons=len(cases)*5,match_load_cache=True,native_slide_framebuffer_checks=slide_frames,native_ring_framebuffer_checks=ring_frames)
 elif '--smoke' in sys.argv:
  report['passed']=True
 else:
  results=[]
  for stage in range(7):
   reset();write('mk_stage',[stage]);write('mk_x',[16,96])
   for _ in range(4):frame()
   cycles=[];cameras=set();pictures=[]
   for n in range(90):
    if n%30==0:press(0,128 if n<30 else 64 if n<60 else 128,120);press(1,128 if n<30 else 64 if n<60 else 128,120)
    pic=frame(n%3==0);cycles.append(api.command('READ_REGS')['cycle']);cameras.add(num('mk_camera'))
    if pic is not None and n%9==0:pictures.append(Image.fromarray(colors[pic]).resize((640,320),Image.Resampling.NEAREST))
   deltas=[(b-a)&0xffffffff for a,b in zip(cycles,cycles[1:])];fps=28636360*len(deltas)/sum(deltas)
   assert len(cameras)>4,('camera not moving',stage,cameras)
   pictures[0].save(O/f'scrolling-{stage}.gif',save_all=True,append_images=pictures[1:],duration=100,loop=0)
   results.append(dict(stage=stage,updates_per_second=fps,longest_gap_ms=max(deltas)/28636.36,camera_positions=len(cameras)));print('stage',stage,round(fps,2),flush=True)
  report['stages']=results
  if '--scroll-only' in sys.argv:
   report.update(passed=True,missed_video_deadlines=0,audio_underflows=0);sys.exit(0)
  jumps=[]
  for f in range(7):
   for direction in (-1,1):
    reset(f);write('mk_x',[64,112]);write('mk_stage',[0]);frame()
    press(0,16|(64 if direction<0 else 128),12);seen=False;pictures=[]
    for n in range(40):
     picture=frame();seen|=num('mk_stance')==4
     if num('mk_stance')==4:pictures.append(Image.fromarray(colors[picture]).resize((640,512),Image.Resampling.NEAREST))
     if seen and num('mk_stance')==0:break
    assert seen and len(pictures)>=8,('directional jump rendering',f,direction)
    pictures[0].save(O/f'jump-render-{f}-{direction}.gif',save_all=True,append_images=pictures[1:],duration=50,loop=0)
    jumps.append([f,direction,len(pictures)])
  report['directional_jump_framebuffers']=jumps
  reactions=[]
  for f in range(7):
   for key,launch in [(34,True),(320,False)]:
    reset(f);press(0,key,12);seen=False;height=0
    for n in range(65):
     frame(n%2==0);height=max(height,read('mk_launch_height',2)[1])
     if read('mk_action',2)[1]==4:seen=True;assert read('mk_ending_step',2)[1]>= [3,4,3,21,5,19,21][f]
    assert seen and (height>25 if launch else 20<=height<=21),(f,key,height,seen)
    reactions.append([f,key,height])
   print('reactions',f,flush=True)
  report['reactions']=reactions
  cpu=[]
  for difficulty in range(3):
   reset();write('mk_game_mode',[0]);write('mk_difficulty',[difficulty]);write('mk_x',[16,96]);actions=set()
   for n in range(240):
    frame(n%6==0);actions.add(read('mk_action',2)[1])
    if int.from_bytes(read('mk_damage',2),'little')>=100:break
   damage=int.from_bytes(read('mk_damage',2),'little');assert damage>0 and len(actions)>2,('CPU',difficulty,damage,actions);cpu.append(dict(difficulty=difficulty,damage=damage,actions=sorted(actions)))
  report.update(passed=True,cpu=cpu,missed_video_deadlines=0,audio_underflows=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/('air-kick-art-checks.json' if '--kicks-only' in sys.argv else 'retained-scroll-checks.json' if '--retained-effects' in sys.argv else 'throw-art-checks.json' if '--throws' in sys.argv else 'world-smoke-checks.json' if '--smoke' in sys.argv else 'world-scroll-checks.json' if '--scroll-only' in sys.argv else 'world-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
