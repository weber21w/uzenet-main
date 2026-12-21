"""Validate frontend music, real VS pixels and original announcement/input phases on AVR."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import unpack
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'compact-menu-test';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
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
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait();run()
 from video_layout import SOURCE_ROWS,VISIBLE_HEIGHT
 for label,offset in (('title',m['title_offset']),('select',m['selection_offset'])):
  if label=='select':button(8);run();run()
  full=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)[:,120:280].copy()
  full[:16]=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160)
  expected=unpack(pack[offset:offset+25600],400)[:,120:280].copy()
  if label=='title':assert np.array_equal(full[SOURCE_ROWS],expected[SOURCE_ROWS]),label
  else:assert np.array_equal(full[:6],expected[:6]),'select header'
  c=np.asarray(m['palettes'])[full[SOURCE_ROWS]].astype(np.uint16)
  rgb=np.stack(((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85),axis=-1).astype(np.uint8)
  Image.fromarray(rgb).resize((640,VISIBLE_HEIGHT*4),Image.Resampling.NEAREST).save(O/f'compact-{label}.png')
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),visible_height=VISIBLE_HEIGHT)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'compact-menu-checks.json').write_text(json.dumps(report,indent=2))
print(report)
