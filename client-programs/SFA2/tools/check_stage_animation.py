"""Two-frame Ken stage experiment on the real AVR compositor, via debugger.

No framebuffer pixels are patched: only source pointers and existing damage
flags are set at scene boundaries. Debugger round trips do not consume AVR
cycles. Controller overhead and SD loading of the extra frame are excluded.
"""
import os,json,hashlib,shutil,socket,subprocess,time,struct
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_FIFO='1',SFA2_AUDIO='1')
import numpy as np
from PIL import Image
from export_stages import source_stage
from emulator_api import Api
from scene_deadlines import trace
from walk_reference import unpack
from walk_config import row_camera
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=R/'build/stage-animation';D.mkdir(exist_ok=True)
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes()
sym={p[-1]:int(p[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
palette=np.array(m['palettes'],np.uint16)
rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.int32)
extra=int((O/'assets.h').read_text().split('#define SUPER_BG_COLOR ')[1].split()[0]);rgb[15]=[(extra&7)*255//7,((extra>>3)&7)*255//7,(extra>>6)*85]
def encode(im,dark=False):
 a=np.asarray(im).astype(np.int32)
 if dark:a=np.maximum(0,(a*31+127)//255-12)*255//31
 colors=rgb if dark else rgb[1:15]
 p=np.argmin(((a[:,:,:,None]-colors.T[None,None,:,:])**2).sum(axis=2),axis=2).astype(np.uint8)+(0 if dark else 1)
 return ((p[:,::2]<<4)|p[:,1::2]).tobytes(),Image.fromarray(rgb[p].astype(np.uint8))
first=source_stage(R/'build/reference-timing/stage-ken/002400')
second=source_stage(R/'build/reference-timing/stage-ken/002403')
a,preview0=encode(first);b,preview1=encode(second);dark,_=encode(second,True)
assert a==pack[m['archive_stages'][1]:m['archive_stages'][1]+25600]
assert a!=b
slot=0x3f0000;end=slot+len(b)+len(dark)
assert 0x3e0000+25600<=slot and end<=4194304
(D/'ken-frame1.bin').write_bytes(b+dark)
preview0.save(D/'ken-two-frames.gif',save_all=True,append_images=[preview1],duration=133,loop=0)
shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
results=[]
for interval in (0,8,16):
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 api=proc=None
 try:
  proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
  for _ in range(125):
   try:api=Api(port,False);break
   except OSError:time.sleep(.2)
  assert api;api.combat_boot(sym)
  def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
  def write(n,value,k=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,value.to_bytes(k,'little'))))
  def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
  run('GameSnapshot');write('presentation_mode',0);write('game_prefight',0,2)
  run('walk_presented');api.command('STEP_INTO');api.frames(30);run('walk_presented')
  assert read('loaded_stage')==1 and read('game_menu')==0
  data=b+dark
  cmds=[f'WRITE_MEM SPIRAM {slot+p} '+' '.join(map(str,data[p:p+128])) for p in range(0,len(data),128)]
  for p in range(0,len(cmds),8):api.commands(cmds[p:p+8])
  assert api.memory('SPIRAM',slot,len(data))==data
  write('effect_request',8);api.command(f'WRITE_MEM SRAM {(sym["effect_request"]+1)&4095} 8')
  versions=[(0,0),(0,0)];pending=None;seen=set();swaps=0;captures={};pixel_checks=[]
  start=api.command('READ_REGS')['cycle'];before=read('walk_presentations',2)
  def hook(event):
   global pending,swaps
   if event=='scene_poses_done':
    mode=read('super_bg');bank=read('back')-61
    tick=((api.command('READ_REGS')['cycle']-start)&0xffffffff)//476840
    frame=(tick//interval)&1 if interval and mode<2 else 0
    version=(frame,mode);changed=versions[bank]!=version
    if mode<2:
     address=slot+mode*25600 if frame else (m['super_background_offset'] if mode else m['bg_offset'])
     write('scene_background',address,4)
    if changed:
     api.command(f'WRITE_MEM SRAM {(sym["history_bg"]+bank)&4095} 255')
     write('dirty_top',16);write('dirty_bottom',128);swaps+=1
    pending=(bank,version,changed);seen.add(frame)
    return dict(background_frame=frame,background_repaint=changed)
   if pending:
    bank,version,changed=pending;assert read('walk_front',2)==bank+61;versions[bank]=version
    if changed and version[1]==0 and version[0] not in captures:
     world=unpack(api.memory('SPIRAM',(bank+61)*65536,25600),400)
     wanted=unpack(b if version[0] else a,400);mask=np.ones((128,400),bool);mask[:16]=False
     cam=read('camera')
     rectangles=list(struct.iter_unpack('<HbBB',api.memory('SRAM',sym['current'],10)))
     for ex,ew,es,ef,ey in struct.iter_unpack('<hBBBb',api.memory('SRAM',sym['effects'],12)):
      rectangles.append((ex,ey,ew,16))
     for x,y,w,h in rectangles:
      for yy in range(max(16,y),min(128,y+h)):
       xx=x+row_camera(cam,yy)-cam;mask[yy,max(0,xx):min(400,xx+w)]=False
     if read('banner'):mask[read('banner_y'):read('banner_y')+24]=False
     assert np.array_equal(world[mask],wanted[mask]),('background pixels',version)
     pixel_checks.append(int(mask.sum()))
     pixels=np.stack([world[y,row_camera(cam,y):row_camera(cam,y)+160] for y in range(128)])
     pixels[:6]=unpack(api.memory('SPIRAM',m['hud_offset'],480),160)
     pal=np.frombuffer(api.memory('SRAM',sym['walk_palette'],16),np.uint8).astype(np.uint16);c=pal[pixels]
     colors=np.stack(((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85),axis=-1).astype(np.uint8)
     im=Image.fromarray(np.concatenate((colors[:6],colors[16:]))).resize((640,472),Image.Resampling.NEAREST)
     im.save(D/f'game-{interval}-frame-{version[0]}.png');captures[version[0]]=im
  report=trace(api,sym,D,f'ken-{interval}',fields=240,hook=hook)
  elapsed=(api.command('READ_REGS')['cycle']-start)&0xffffffff
  report.update(interval_fields=interval,render_fps=round(((read('walk_presentations',2)-before)&65535)*28636360/elapsed,2),repaint_scenes=swaps,seen_frames=sorted(seen))
  for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n,2 if n=='audio_sfx_underruns' else 1)==0,(n,read(n))
  assert read('render_lines_count')==118
  if interval:
   assert seen=={0,1} and len(captures)==2
   captures[0].save(D/f'game-{interval}-preview.gif',save_all=True,append_images=[captures[1]],duration=interval*1000//60,loop=0)
  report['verified_background_pixels']=pixel_checks
  # Extra source pages survive drawing; no SD or background-pixel updates occur.
  assert api.memory('SPIRAM',slot,len(data))==data
  results.append({k:v for k,v in report.items() if k not in ('scenes','misses')})
  print(results[-1],flush=True)
 finally:
  if api:api.close()
  if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
  config.unlink(missing_ok=True)
(D/'report.json').write_text(json.dumps(dict(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),extra_spi_bytes=len(data),slot=slot,end=end,remaining_after_slot=4194304-end,render_lines=118,cases=results,scope='Debugger-driven source swaps; real AVR drawing cycles, excluding controller and extra-frame SD load'),indent=2))
