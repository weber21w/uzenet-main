"""Exercise complete SPI HUD rows at meter/health boundaries for both rivals."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import unpack
from hud_assets import fill
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'hud-cost';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());p=(O/'WALK.DAT').read_bytes();sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False);count=0
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def write(name,data):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,data)))
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 costs={};samples={}
 for name,mask in (('life_rows',0x7),('super_rows',0x30)):
  timings=[]
  for trial in range(8):
   run('GameSnapshot');write('presentation_mode',[1]);write('presentation_wait',[255,255])
   run('Poses');write('hud_pending',list(mask.to_bytes(2,'little')));write('hud_sides',[1])
   run('HudRow');start=api.command('READ_REGS')['cycle'];run('Row')
   timings.append(round(((api.command('READ_REGS')['cycle']-start)&0xffffffff)/28636.36,3))
   run('walk_presented')
  costs[name]=min(timings);samples[name]=timings
 api.command('SET_INPUT 0 8 3');run('GameReset');write('game_player',[2]);write('game_opponent',[0]);api.command('SET_INPUT 0 0 3');run('walk_presented')
 while api.memory('SRAM',sym['walk_ready'],1)!=b'\x01':run('walk_presented')
 run('GameSnapshot');write('presentation_mode',[0]);write('game_prefight',[0,0])
 raw=bytearray(145);raw[28]=raw[58]=37;raw[51]=200;raw[141:143]=bytes([40,40])
 struct.pack_into('<h8B',raw,0,100,7,4,0,0,0,0,0,0)
 struct.pack_into('<h8B',raw,10,160,0,0,1,144,0,0,0,0)
 raw[114:117]=bytes([5,1,5]);raw[135:137]=bytes([72,96])
 write('game',raw);write('hud_opponent',[255]);run('walk_presented');run('walk_presented')
 from PIL import Image
 import numpy as np
 from walk_config import row_camera
 state=api.memory('SRAM',sym['walk_shown'],6);front=int.from_bytes(api.memory('SRAM',sym['walk_front'],2),'little')
 a=unpack(api.memory('SPIRAM',front*65536,25600),400)
 pixels=np.stack([a[y,row_camera(state[5],y):row_camera(state[5],y)+160] for y in range(128)])
 pixels[:16]=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160)
 pal=np.frombuffer(api.memory('SRAM',sym['walk_palette'],16),np.uint8).astype(np.uint16);c=pal[pixels]
 rgb=np.stack(((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85),axis=-1).astype(np.uint8)
 Image.fromarray(np.concatenate((rgb[:6],rgb[16:]))).resize((640,472),Image.Resampling.NEAREST).save(O/'hud-sagat-rest.png')
 for name in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert api.memory('SRAM',sym[name],1)==b'\0',name
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),minimum_elapsed_ms=costs,elapsed_ms_samples=samples,timing_note='Elapsed cycles include interrupts and any scanout wait; minimum samples avoid interpreting video waits as compositor work.',screenshot='hud-sagat-rest.png')
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'hud-cost-checks.json').write_text(json.dumps(report,indent=2))
print(report)
