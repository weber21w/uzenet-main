"""Exercise the real selection screen, idle previews and playable character starts."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import unpack,rgb_frame,resident_pack
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/('selection'+os.environ.get('SFA2_TEST_SUFFIX',''));D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes();sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False);scenes=0;counts=[]
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def button(value):
  api.command(f'SET_INPUT 0 {value} 3');api.command('STEP_INTO');api.frames(8)
  api.command('SET_INPUT 0 0 3');api.frames(8)
  while not read('walk_ready'):run()
  run();run()
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 assert read('game_menu')==2 and read('game_player')==0 and not read('walk_error')
 assert read('walk_load_count',2)==1 and read('walk_load_bytes',4)==16+25600+m['audio_music_sizes'][len(m['fighter_registry'])]
 title_bytes=read('walk_load_bytes',4)
 for _ in range(3):run()
 expected=unpack(pack[m['title_offset']:m['title_offset']+25600],400)[:,120:280].copy()
 actual=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)[:,120:280].copy()
 actual[:16]=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160)
 assert np.array_equal(actual,expected),'Title framebuffer'
 assert all(a[1:3]==(0,0) for a in struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
 c=np.asarray(m['palettes'])[actual].astype(np.uint16)
 rgb=np.stack(((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85),axis=-1).astype(np.uint8)
 Image.fromarray(rgb).resize((640,512),Image.Resampling.NEAREST).save(O/'title.png')
 button(1);assert read('game_menu')==2
 api.command('SET_INPUT 0 8 30');api.command('STEP_INTO');api.frames(24)
 assert read('game_menu')==1,'Holding Start skipped character select'
 api.command('SET_INPUT 0 0 3');api.frames(16)
 while not read('walk_ready'):run()
 selection_bytes=read('walk_load_bytes',4)
 assert selection_bytes==len(m['fighter_registry'])*25600+m['menu_idle_bytes']
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*128))
 for player in range(len(m['fighter_registry'])):
  pack=resident_pack((O/'WALK.DAT').read_bytes(),m,(player,1))
  loads=read('walk_load_count',2)
  if player:button(128)
  assert read('walk_load_count',2)==loads,'Browsing must not reload fighter banks'
  assert read('game_menu') and read('game_player')==player,(player,read('game_menu'),read('game_player'))
  poses=set()
  for scene in range(180):
   run();actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
   address,width,height,x,y=actors[0];poses.add(address);assert actors[1][1:3]==(0,0)
   a=m['selection_offset']+player*25600
   expected=unpack((O/'WALK.DAT').read_bytes()[a:a+25600],400)[:,120:280].copy()
   sprite=unpack(pack[address:address+width*height//2],width)
   for dy in range(height):
    if 16<=y+dy<128:
     for dx in range(width):
      if 0<=x+dx<160 and sprite[dy,dx]:expected[y+dy,x+dx]=sprite[dy,dx]
   actual=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)[:,120:280].copy()
   actual[:16]=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160)
   assert np.array_equal(actual,expected),(player,scene)
   if scene==20:
    palette=np.asarray(m['palettes']);c=palette[actual].astype(np.uint16)
    rgb=np.stack(((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85),axis=-1).astype(np.uint8)
    Image.fromarray(rgb).resize((640,512),Image.Resampling.NEAREST).save(O/f'select-{player}.png')
   scenes+=1
  fighter=json.loads((R/'assets/fighters.json').read_text())[player]
  expected_poses=3
  if fighter.get('sequence'):
   sequence=json.loads((R/f"build/recovered-combat/{fighter['sequence']}.json").read_text())
   first,count=sequence['profiles'][0];expected_poses=min(3,len({r[0] for r in sequence['frames'][first:first+count]}))
  assert len(poses)>=expected_poses,(player,poses,expected_poses);counts.append(len(poses))
  button(8);assert read('game_menu')==3 and read('game_player')==player and read('game_opponent')==0
  api.frames(450)
  # User can return to selection without resetting the selected identity.
  button(8);assert read('game_menu') and read('game_player')==player,(player,read('game_menu'),read('game_player'))
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n)==0,(n,read(n))
 q=api.memory('SRAM',sym['input_queue'],20);assert q[18]==0
 untouched=api.memory('SRAM',guard,128);safe=next((i for i,v in enumerate(untouched) if v!=165),128);assert safe>=32,safe
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),title_load_bytes=title_bytes,selection_load_bytes=selection_bytes,browsing_loads=0,title_screen=True,held_start_stops_at_selection=True,menu_scenes=scenes,idle_poses=counts,playable_starts=len(counts),stack_guard_bytes=safe,input_queue_peak=q[19],audio_underruns=0,missed_spi_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'selection-checks.json').write_text(json.dumps(report,indent=2))
print(report)
