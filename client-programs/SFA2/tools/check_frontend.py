"""Validate frontend music, real VS pixels and original announcement/input phases on AVR."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import unpack
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'frontend-test';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes();sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False)
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 palettes=json.loads((O/'frontend-palettes.json').read_text())
 def palette(name):
  expected=m['palettes'] if name=='combat' else palettes[name]
  assert list(api.memory('SRAM',sym['walk_palette'],15))==expected[:15],('palette',name,list(api.memory('SRAM',sym['walk_palette'],16)),expected,read('super_bg'),list(api.memory('SRAM',sym['history_bg'],2)))
 def button(value):
  api.command(f'SET_INPUT 0 {value} 3');api.command('STEP_INTO');api.frames(8)
  api.command('SET_INPUT 0 0 3');api.frames(8)
  while not read('walk_ready'):run()
  run();run()
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait();run()
 from scene_test_helpers import skip_intro
 skip_intro(api,sym);run();run()
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*128))
 assert read('game_menu')==2 and read('loaded_music')==255
 palette('title')
 assert read('render_lines_count')==118 and read('first_render_line')==73
 address=0x340000
 for i in (len(m['fighter_registry']),):
  offset,size=m['archive_music'][i];assert api.memory('SPIRAM',address,size)==pack[offset:offset+size];address+=size
 button(8);assert read('game_menu')==1
 palette('select')
 assert read('render_lines_count')==110 and read('first_render_line')==80
 assert read('walk_scanstart',2)==(sym['walk_scanrows']+21)&65535
 boundary=read('audio_boundaries',2);api.frames(900)
 assert read('audio_boundaries',2)>boundary and read('spiram_adpcm_music_active')
 # Browsing uses resident idle/portrait data, with uninterrupted select music.
 loads=read('walk_load_count',2)
 full=json.loads((O/'build-profile.json').read_text())['full_roster']
 enabled=[i for i in range(len(m['fighter_registry'])) if full or i not in json.loads((O/'roster-assets.json').read_text())['excluded']]
 for player in enabled:
  assert read('game_player')==player
  assert read('render_lines_count')==110 and read('first_render_line')==80
  assert read('walk_scanstart',2)==(sym['walk_scanrows']+21)&65535
  button(128)
 assert read('game_player')==0
 selected=int(os.environ.get('SFA2_FRONTEND_PLAYER','6'))
 assert selected in enabled
 for _ in range(enabled.index(selected)):button(128)
 assert read('game_player')==selected and read('walk_load_count',2)==loads
 assert read('spiram_adpcm_music_volume')
 # Confirming the fight enters the one-line loader; both outputs must be silent.
 base=int((O/'audio_assets.h').read_text().split('#define AUDIO_ANNOUNCER_BASE ')[1].split()[0])
 api.command('SET_INPUT 0 8 3');run('CopyDiskBank')
 while read('walk_error')==254:run('CopyDiskBank')
 assert read('render_lines_count')==1 and not read('walk_ready')
 for _ in range(4):
  assert read('spiram_adpcm_music_volume')==read('spiram_adpcm_sfx_volume',2)==0
  assert api.memory('IO',0xb3,1)[0]==128,'Loading PWM is not silent'
  api.command('STEP_INTO');api.frames(1)
 api.command('SET_INPUT 0 0 3');run()
 while not read('walk_ready'):run()
 run();run();assert read('game_menu')==3
 z_seen=set();z_source=json.loads((O/'z-transition-source.json').read_text())
 for _ in range(65):
  active=api.memory('SRAM',sym['history_bg'],2)[read('walk_front',2)-61]
  if active==254:break
  assert 248<=active<=250,active
  z_seen.add(active)
  assert list(api.memory('SRAM',sym['walk_palette'],15))==z_source['palette'][:15]
  frame=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)
  expected_z=unpack(pack[m['z_offset']+(active-248)*25600:m['z_offset']+(active-247)*25600],400)
  assert np.array_equal(frame[16:,120:280],expected_z[16:,120:280]),('Z pixels',active)
  hud=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160)
  assert np.array_equal(hud[:6],expected_z[:6,120:280]),('Z HUD',active)
  assert all(a[1:3]==(0,0) for a in struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
  run()
 assert z_seen=={248,249,250},z_seen
 report['z_keyframes']=sorted(z_seen);report['z_ticks']=48
 assert read('loaded_music')==len(m['fighter_registry'])+1
 assert read('render_lines_count')==118 and read('first_render_line')==73
 assert read('walk_scanstart',2)==sym['walk_scanrows']&65535
 offset,size=m['archive_music'][len(m['fighter_registry'])+1]
 assert api.memory('SPIRAM',0x340000+m['archive_music'][len(m['fighter_registry'])][1],size)==pack[offset:offset+size]
 assert not read('spiram_adpcm_music_loop')
 palette('versus')
 offset=m['archive_versus'][selected*len(m['fighter_registry'])+1];expected=unpack(pack[offset:offset+25600],400)[:,120:280].copy()
 def displayed():
  full=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)
  rows=api.memory('SRAM',sym['walk_scanrows'],384)
  a=full[:,120:280].copy()
  for y in range(16,128):
   x=(int.from_bytes(rows[(y-10)*3+1:(y-10)*3+3],'big')-y*200)*2;a[y]=full[y,x:x+160]
  a[:16]=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160);return a
 for _ in range(5):run()
 assert np.array_equal(displayed()[list(range(6))+list(range(16,128))],expected[list(range(6))+list(range(16,128))]),'VS framebuffer'
 assert all(a[1:3]==(0,0) for a in struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
 # Force only the display countdown to stay on VS, allowing the one-shot to finish naturally.
 api.command(f'WRITE_MEM SRAM {sym["game_prefight"]&4095} 255 255')
 api.frames(450)
 assert read('game_menu')==3 and not read('spiram_adpcm_music_active'),'Versus must stop, never loop'
 api.command(f'WRITE_MEM SRAM {sym["game_prefight"]&4095} 1 0')
 run();run();assert not read('game_menu') and read('loaded_music')==1
 palette('combat')
 assert read('render_lines_count')==118 and read('first_render_line')==73
 banner_offset=m['ui_disk_offset'];seen=set();calls=set()
 stage=unpack(api.memory('SPIRAM',16,25600),400)
 for _ in range(650):
  run();calls.add(read('audio_sfx_last'));b=read('history_banner',2);active=(b>>8) if read('walk_front',2)==62 else (b&255)
  if active:
   seen.add(active);src=unpack(pack[banner_offset+(active-1)*1152:banner_offset+active*1152],96)
   assert set(np.unique(src))=={0,m['hud_colors']['LIFE']},'Lettering must be solid red'
   slide=api.memory('SRAM',sym['history_slide'],2)[read('walk_front',2)-61]
   wanted=np.zeros((24,160),dtype=np.uint8)
   for y in range(24):
    x=32+(slide if y&1 else -slide);lo=max(0,x);hi=min(160,x+96)
    if hi>lo:wanted[y,lo:hi]=src[y,lo-x:hi-x]
   a=displayed()[52:76];assert np.array_equal(a[wanted!=0],wanted[wanted!=0]),('banner pixels',active,slide)
   # Verify old stripes are erased too, outside the fighters' bounding boxes.
   pointers=api.memory('SRAM',sym['walk_scanrows'],384);expected_band=np.zeros_like(wanted)
   for y in range(24):
    source_y=y+52;p=(source_y-10)*3
    world_x=(int.from_bytes(pointers[p+1:p+3],'big')-source_y*200)*2
    expected_band[y]=stage[source_y,world_x:world_x+160]
   expected_band[wanted!=0]=wanted[wanted!=0];check=np.ones_like(wanted,dtype=bool)
   for _,w,h,x,y in struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)):
    check[max(0,y-52):max(0,min(24,y+h-52)),x:min(160,x+w)]=False
   assert np.array_equal(a[check],expected_band[check]),('stripe restoration',active,slide)
  if read('game_fight_voice'):assert read('game_prefight',2)>0,'Fight unlocked during voice'
  if not read('game_prefight',2):break
 assert seen=={1,4},seen
 assert not read('game_prefight',2)
 assert {base,base+1,base+4}<=calls,('round one/fight announcer',calls)
 # Later round calls use distinct original numeral clips.
 for round_index in (1,2):
  run('GameSnapshot')
  api.command(f'WRITE_MEM SRAM {(sym["game"]+9)&4095} 1')
  api.command(f'WRITE_MEM SRAM {(sym["game"]+19)&4095} {round_index-1}')
  api.command(f'WRITE_MEM SRAM {sym["game_prefight"]&4095} 174 0')
  api.command('STEP_INTO');api.frames(8);run()
  # An injected round can interrupt an existing fighter voice. Announcements
  # deliberately wait for that shared channel instead of truncating the clip.
  for _ in range(120):
   if read('audio_sfx_last')==base+round_index+1:break
   api.command('STEP_INTO');api.frames(2);run()
  assert read('audio_sfx_last')==base+round_index+1,('round call',round_index,read('audio_sfx_last'))
  api.frames(240);run();assert not read('game_prefight',2)
 # A lethal state emits KO once after its short delay, including existing voices.
 api.command(f'WRITE_MEM SRAM {(sym["game"]+15)&4095} 0')
 api.command('STEP_INTO');api.frames(38);run()
 assert read('audio_sfx_last')==base+5,'KO announcer missing'
 ko_count=read('audio_effects',2);api.frames(20);run();assert read('audio_effects',2)==ko_count,'KO retriggered'
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n,2 if n=='audio_sfx_underruns' else 1)==0,(n,read(n,2))
 q=api.memory('SRAM',sym['input_queue'],20);assert q[18]==0
 untouched=api.memory('SRAM',guard,128);safe=next((i for i,v in enumerate(untouched) if v!=165),128);assert safe>=32,safe
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),select_loop=True,versus_one_shot=True,versus_pixels=True,banners=sorted(seen),stage_music_restored=True,announcer_clips=['round','1','2','3','fight','ko'],loading_silent=True,loading_scanlines=1,stack_guard_bytes=safe,audio_underruns=0,missed_spi_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'frontend-checks.json').write_text(json.dumps(report,indent=2))
print(report)

