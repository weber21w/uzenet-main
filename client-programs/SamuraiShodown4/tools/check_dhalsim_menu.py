"""Validate frontend music, real VS pixels and original announcement/input phases on AVR."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import unpack
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'dhalsim-menu-test';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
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
 def button(value):
  api.command(f'SET_INPUT 0 {value} 3');api.command('STEP_INTO');api.frames(8)
  api.command('SET_INPUT 0 0 3');api.frames(8)
  while not read('walk_ready'):run()
  run();run()
 from video_layout import SOURCE_ROWS,VISIBLE_HEIGHT
 from walk_reference import resident_pack
 api.command(f'RUN_TO {sym["walk_loading_ready"]//2}');api.wait()
 progress=[]
 for _ in range(800):
  if read('walk_ready'):break
  if read('walk_error')==255:
   assert read('render_lines_count')==1
   pixels=read('load_pixel');bits=api.memory('SRAM',sym['bounds'],20)
   count=sum(v.bit_count() for v in bits)
   assert pixels<=count<=pixels+1,(pixels,count)
   assert not progress or pixels>=progress[-1],progress
   progress.append(pixels)
  api.frames(2)
 else:raise AssertionError('Title load never finished')
 assert read('load_pixel')==160 and any(0<p<160 for p in progress),progress
 run();button(8)
 assert read('game_menu')==1 and read('loaded_menu')==1
 loads=read('walk_load_count',2);archive=pack;cache=resident_pack(pack,m,(0,1));colors=set();scenes=0
 for selected in range(13):
  if selected:button(128)
  assert read('game_player')==selected and read('walk_load_count',2)==loads
  if selected not in (2,11,12):continue
  for scene in range(40):
   run();actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
   offset=m['selection_offset']+selected*25600
   expected=unpack(archive[offset:offset+25600],400)[:,120:280].copy()
   for address,width,height,x,y in actors:
    sprite=unpack(cache[address:address+width*height//2],width)
    for dy in range(height):
     if 16<=y+dy<128:
      for dx in range(width):
       if 0<=x+dx<160 and sprite[dy,dx]:expected[y+dy,x+dx]=sprite[dy,dx]
   actual=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)[:,120:280].copy()
   actual[:16]=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160)
   assert np.array_equal(actual[SOURCE_ROWS],expected[SOURCE_ROWS]),('menu pixels',selected,scene)
   assert np.all(actual[:6]==m['hud_colors']['DARK'])
   colors.add(int(actual[88+(selected//6)*13,4+(selected%6)*14]));scenes+=1
   if scene==20:
    c=np.asarray(m['palettes'])[actual[SOURCE_ROWS]].astype(np.uint16)
    rgb=np.stack(((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85),axis=-1).astype(np.uint8)
    Image.fromarray(rgb).resize((640,VISIBLE_HEIGHT*4),Image.Resampling.NEAREST).save(O/f'select-current-{selected}.png')
 assert colors=={m['hud_colors']['LIFE'],m['hud_colors']['LIGHT']},colors
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n)==0,n
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),scenes=scenes,selection_count=13,cursor_colors=sorted(colors),progress_samples=progress,loading_lines=1)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'dhalsim-menu-checks.json').write_text(json.dumps(report,indent=2))
print(report)
