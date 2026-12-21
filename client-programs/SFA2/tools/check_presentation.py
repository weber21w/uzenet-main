"""Validate intro/victory pixels and field-paced palette cycling on the AVR."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import compose_stage,compose_actions,rgb_frame
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'presentation';D.mkdir(exist_ok=True)
shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
sym={p[-1]:int(p[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
meta=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes();source=json.loads((R/'build/recovered-combat/presentation.json').read_text());anchors=json.loads((R/'build/recovered-combat/presentation-anchors.json').read_text())
for name in ('charlie','chun-li'):anchors.update(json.loads((R/f'build/recovered-combat/{name}-anchors.json').read_text()))
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False);count=0;pictures=[]
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
 def write(name,data):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,data)))
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 assert read('presentation_mode')==1
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*128))
 boot=0
 while read('presentation_mode')==1:
  assert read('game',2)==64 and read('game',22)>>160==0
  boot+=1;assert boot<100
  run('walk_presented')
 assert boot>20
 # Every presentation pose, both directions, using independently recovered origins.
 for char,name in enumerate(('ryu','ken','sagat','charlie','chun-li')):
  for kind in ('intro','victory'):
   for duration,pose in source[name][kind]['frames']:
    for face in (0,1):
     run('GameSnapshot')
     slot=int(char!=0);ids=[64+source['ryu']['intro']['frames'][0][1],meta['fighter_registry'][1][0]+source['ken']['intro']['frames'][0][1]]
     ids[slot]=meta['fighter_registry'][char][0]+pose
     write('presentation_mode',[1]);write('presentation_mask',[3]);write('presentation_wait',[255,255]);write('presentation_pose',struct.pack('<HH',*ids))
     raw=bytearray(137)
     for i in (0,1):struct.pack_into('<h8B',raw,i*10,64 if i==0 else 160,0,0,face if i==slot else 1-face,144,0,0,0,0)
     write('game',raw);run('walk_presented')
     state=list(api.memory('SRAM',sym['walk_shown'],6));actors=[]
     for i in (0,1):
      actor=char if i==slot else i;local=ids[i]-meta['fighter_registry'][actor][0];f=face if i==slot else 1-face
      r=next(r for r in meta['pose_library'] if r['fighter']==actor and r['pose']==local and r['flipped']==bool(f))
      a=anchors[f'{("ryu","ken","sagat","charlie","chun-li")[actor]}/{local}'];dx=r['width']//2+round(a['dx']*25/32);dy=r['height']-4+round(a['dy']*5/7)
      px=max(0,min(160-r['width'],(64 if i==0 else 160)-state[5]+16-r['width']//2+(-dx if f else dx)))&~1
      actors.append((r['offset'],r['width'],r['height'],px,113-r['height']+dy))
     assert list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))==actors,(name,kind,pose,face)
     assert api.memory('SPIRAM',read('walk_front',2)*65536,25600)==compose_stage(pack,state,actors),(name,kind,pose,face)
     if not face:pictures.append(rgb_frame(pack,compose_actions(pack,state,actors)).resize((640,512)))
     count+=1
 # Measure the actual complete-background transition, including scanout time.
 run('GameSnapshot');write('presentation_mode',[0]);raw=bytearray(137)
 for i in (0,1):struct.pack_into('<h8B',raw,i*10,64 if not i else 160,19 if not i else 0,2 if not i else 0,i,144,0,0,0,0)
 write('game',raw);write('super_frame',[0,0,0,1,255,255,0,0,0,255])
 before=read('vsync_counter',2);run('walk_presented');enter_fields=(read('vsync_counter',2)-before)&65535;assert read('super_bg')
 # Capture the committed framebuffer, with the palette for its next scanout.
 from walk_reference import unpack
 from walk_config import row_camera
 import numpy as np
 from PIL import Image
 stage=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)
 camera=api.memory('SRAM',sym['walk_shown'],6)[5]
 visible=np.stack([stage[y,row_camera(camera,y):row_camera(camera,y)+160] for y in range(128)])
 visible[:16]=unpack(api.memory('SPIRAM',meta['hud_offset'],1280),160)
 dark_palette=bytearray(pack[:16]);dark_palette[15]=int(next(l.split()[2] for l in (O/'assets.h').read_text().splitlines() if l.startswith('#define SUPER_BG_COLOR ')))
 rgb=rgb_frame(dark_palette,bytes(((visible[:,::2]<<4)|visible[:,1::2]).ravel())).resize((640,320),Image.Resampling.NEAREST)
 preview=Image.new('RGB',(640,480));preview.paste(rgb,(0,80));preview.save(O/'super-dark-emulator.png')
 run('walk_presented') # Populate both buffer histories before timing restoration.
 run('GameSnapshot');write('presentation_mode',[1]);write('presentation_wait',[255,255]);write('game',bytes(137));write('super_frame',[255,0,0,0,255,255,0,0,0,255])
 before=read('vsync_counter',2);run('walk_presented');exit_fields=(read('vsync_counter',2)-before)&65535;assert not read('super_bg')
 # Exercise the real post-vsync callback, with a displayed super background.
 colors=[]
 for n in range(8):
  run('CaptureInput');write('history_bg',[1,1]);run('walk_video')
  palette=api.memory('SRAM',sym['walk_palette'],16);assert palette[1:15]==pack[1:15]
  colors.append((palette[0],palette[15]))
 expected_color=int(next(l.split()[2] for l in (O/'assets.h').read_text().splitlines() if l.startswith('#define SUPER_BG_COLOR ')))
 assert set(colors)=={(0,expected_color)},colors
 run('CaptureInput');write('history_bg',[0,0]);run('walk_video');palette=api.memory('SRAM',sym['walk_palette'],16);assert palette[0]==palette[15]==0
 assert not read('walk_missed') and not read('audio_music_underruns') and not read('audio_sfx_underruns')
 free=next((i for i,b in enumerate(api.memory('SRAM',guard,128)) if b!=165),128);assert free>=32
 pictures[0].save(O/'presentation.gif',save_all=True,append_images=pictures[1:],duration=100,loop=0)
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),boot_intro_scenes=boot,pose_facing_cases=count,palette_fields=colors,backdrop_enter_fields=enter_fields,backdrop_exit_fields=exit_fields,stack_guard_bytes=free,missed_spi_deadlines=read('walk_missed'))
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'presentation-checks.json').write_text(json.dumps(report,indent=2))
print(report)
