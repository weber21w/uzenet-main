"""Exercise physical pads, resident menu pixels, pause/quit and KO on the AVR."""
import hashlib,json,shutil,socket,struct,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from walk_reference import unpack
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'frontend-test'
shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes()
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=proc=None;report=dict(passed=False)
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,data):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,data)))
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def settle():
  while not read('walk_ready'):run()
  for _ in range(3):run()
 def button(p,value):
  api.command(f'SET_INPUT {p} {value} 3');api.command('STEP_INTO');api.frames(8)
  api.command(f'SET_INPUT {p} 0 3');api.frames(8);settle()
 def pixels():
  full=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)
  pointers=api.memory('SRAM',sym['walk_scanrows'],384);a=np.zeros((128,160),np.uint8)
  a[:16]=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160)
  for y in range(16,128):
   p=(y-10)*3;x=(int.from_bytes(pointers[p+1:p+3],'big')-y*200)*2;a[y]=full[y,x:x+160]
  return a
 def preview(name):
  p=np.array(list(api.memory('SRAM',sym['walk_palette'],16)),np.int32)
  rgb=np.stack(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85),axis=-1).astype(np.uint8)
  a=pixels();Image.fromarray(rgb[a[list(range(6))+list(range(16,128))]]).resize((480,354),Image.Resampling.NEAREST).save(O/name)
 checks=0
 def panel(expected,y):
  global checks
  slot=read('walk_front',2)-61;active=api.memory('SRAM',sym['history_banner'],2)[slot]
  assert active==expected,(active,expected)
  slide=api.memory('SRAM',sym['history_slide'],2)[slot]
  src=unpack(pack[m['ui_disk_offset']+(expected-1)*1152:m['ui_disk_offset']+expected*1152],96)
  a=pixels()[y:y+24];wanted=np.zeros_like(a)
  for row in range(24):
   x=32+(slide if (row+y)&1 else -slide);lo=max(0,x);hi=min(160,x+96)
   if hi>lo:wanted[row,lo:hi]=src[row,lo-x:hi-x]
  assert np.any(wanted) and np.array_equal(a[wanted!=0],wanted[wanted!=0]),('UI pixels',expected,y,slide)
  checks+=1
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait();settle()
 from scene_test_helpers import skip_intro
 skip_intro(api,sym);settle()
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*112))
 loads=read('walk_load_count',2);panel(9,96);preview('menu-title.png')
 for difficulty in (2,0,1):button(0,128);panel(8+difficulty,96)
 button(0,32);panel(12,96);button(0,32);panel(15,96)
 button(0,8);assert read('game_menu')==2 and read('walk_load_count',2)==loads
 button(0,16);button(0,8);assert read('game_menu')==1 and read('game_mode')==1
 panel(17,18);loads=read('walk_load_count',2)
 # All enabled identities occupy consecutive cells, including Sakura (ID 15).
 for cell,identity in enumerate([*range(14),15]):
  assert read('game_player')==identity
  actor=api.memory('SRAM',sym['walk_actors']+8,8)
  assert actor[6]==4+cell%5*14 and actor[7]==88+cell//5*13,(identity,list(actor))
  if cell in (0,12,14):preview(f'menu-grid-{identity}.png')
  button(0,128)
 assert read('game_player')==0 and read('walk_load_count',2)==loads
 for key,expected in ((32,5),(32,10),(32,0),(16,10),(16,5),(16,0)):
  button(0,key);assert read('game_player')==expected,('vertical grid',key,expected,read('game_player'))
 button(1,128);assert read('game_player')==0
 button(0,128);button(0,8);assert read('game_select_slot')==1
 for key,expected in ((32,6),(16,1)):
  button(1,key);assert read('game_player')==expected,('P2 vertical grid',key,expected,read('game_player'))
 panel(18,18);preview('menu-player-two.png')
 button(0,128);assert read('game_player')==1
 button(1,128);assert read('game_player')==2 and read('walk_load_count',2)==loads
 button(1,8);assert read('game_menu')==3 and read('game_player')==1 and read('game_opponent')==1
 # Speed through only the already separately verified VS/announcement clocks.
 api.command(f'WRITE_MEM SRAM {(sym["game"]+20)&4095} 48 0')
 write('game_prefight',[1,0]);settle();assert read('game_menu')==0
 for _ in range(8):api.frames(60);settle()
 assert not read('game_prefight',2)
 random=api.memory('SRAM',sym['game']+28,1)
 before=struct.unpack('<h8Bh8B',api.memory('SRAM',sym['game'],20))
 api.command('SET_INPUT 0 128 3');api.command('SET_INPUT 1 64 3');api.frames(5);settle()
 after=struct.unpack('<h8Bh8B',api.memory('SRAM',sym['game'],20))
 assert after[0]>before[0] and after[9]<before[9]
 api.command('SET_INPUT 0 0 3');api.command('SET_INPUT 1 0 3');api.frames(3)
 button(1,2);assert api.memory('SRAM',sym['game']+12,1)[0] not in (0,1),'P2 light punch ignored'
 button(1,8);assert read('game_pause')==1;panel(6,52);preview('menu-pause.png')
 frozen=api.memory('SRAM',sym['game'],145);timer=read('game_seconds');api.frames(90);settle()
 assert api.memory('SRAM',sym['game'],145)==frozen and read('game_seconds')==timer
 button(0,32);assert read('game_pause')==1
 api.command('SET_INPUT 1 8 3');api.frames(25);settle();assert not read('game_pause')
 api.command('SET_INPUT 1 0 3');api.frames(3)
 button(0,8);button(0,32);panel(7,52);button(0,8)
 assert read('game_menu')==2 and read('loaded_menu')==2;panel(12,96);preview('menu-return-title.png')
 button(0,16);assert read('game_title_choice')==0,('title up',read('game_title_choice'),read('game_menu'))
 button(0,8);assert read('game_mode')==0 and read('game_menu')==1,('single select',read('game_mode'),read('game_menu'))
 button(0,8);assert read('game_menu')==3,('single VS',read('game_menu'),read('game_select_slot'))
 write('game_prefight',[1,0]);settle()
 for _ in range(8):api.frames(60);settle()
 run('GameSnapshot');api.command(f'WRITE_MEM SRAM {(sym["game"]+15)&4095} 0')
 api.command('STEP_INTO');api.frames(30);settle();panel(5,52);preview('menu-ko.png')
 calls=read('audio_effects',2);api.frames(20);settle();assert read('audio_effects',2)==calls
 for n in ('audio_music_underruns','audio_sfx_underruns'):assert not read(n),(n,read(n))
 assert api.memory('SRAM',sym['input_queue'],20)[18]==0
 safe=next((i for i,v in enumerate(api.memory('SRAM',guard,112)) if v!=165),112);assert safe>=32,safe
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),pixel_panels=checks,physical_controllers=2,pause_frozen_fields=90,held_start=True,quit_reload=True,ko_banner=True,title_resident=True,stack_guard_bytes=safe,audio_underruns=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'menus-checks.json').write_text(json.dumps(report,indent=2))
print(report)
