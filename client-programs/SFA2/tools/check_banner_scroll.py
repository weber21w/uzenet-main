"""Check the whole world-space announcement band after scrolling and removal."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
import numpy as np
from emulator_api import Api
from walk_reference import unpack
from walk_config import row_camera
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'banner-scroll-test';D.mkdir(exist_ok=True)
shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes()
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=proc=None;report=dict(passed=False);checks=0
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 run();api.frames(300);run()
 stage=unpack(api.memory('SPIRAM',16,25600),400)
 # Pose selection is real; hide fighters after selection to compare every
 # stage pixel, including offscreen pixels that a later scroll can reveal.
 scenes=[(120,0,0)]*2
 for cue in (1,4,5):
  scenes += [(cam,cue,slide) for cam,slide in ((0,128),(0,64),(40,32),(40,0),(100,0),(100,0),(200,64),(240,128),(240,128))]
  scenes += [(cam,0,0) for cam in (160,160,40,40,0,0,240,240)]
 for n,(cam,cue,slide) in enumerate(scenes):
  run('Poses');write('camera',[cam]);write('banner',[cue]);write('banner_slide',[slide]);write('banner_y',[52]);write('super_bg',[0])
  if n<2:write('history_bg',[255,255])
  run('Rows');write('current',[0]*10);write('actors',[0]*16);write('effects',[0]*12)
  write('dirty_actor',[0,0]);write('dirty_effect',[0,0])
  run()
  actual=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)[52:76]
  expected=stage[52:76].copy()
  if cue:
   src=unpack(pack[m['ui_disk_offset']+(cue-1)*1152:m['ui_disk_offset']+cue*1152],96)
   for y in range(24):
    view=row_camera(cam,y+52);x=view+32+(slide if y&1 else -slide)
    lo=max(view,x);hi=min(view+160,x+96)
    if hi>lo:
     pixels=src[y,lo-x:hi-x];mask=pixels!=0;expected[y,lo:hi][mask]=pixels[mask]
  assert np.array_equal(actual,expected),(n,cam,cue,slide,np.argwhere(actual!=expected)[:8].tolist())
  checks+=1
 assert not read('walk_missed') and not read('audio_music_underruns') and not read('audio_sfx_underruns',2)
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),world_band_checks=checks,both_buffers=True,camera_extremes=[0,240],cues=['READY','FIGHT','KO'],spi_misses=0,audio_underruns=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'banner-scroll-checks.json').write_text(json.dumps(report,indent=2))
print(report)
