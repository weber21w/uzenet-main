"""Verify versus portrait composition in the current selective-loading build."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from hud_reference import overlay_health
from sequence_reference import overlay_banner
from blood_reference import overlay_blood
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'versus-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
g=json.loads((O/'assets.json').read_text());w=json.loads((O/'world.json').read_text());front=json.loads((O/'frontend.json').read_text());pack=(O/'MK.DAT').read_bytes();world=(O/'WORLD.DAT').read_bytes()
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
 from sequence_reference import versus
 run('mk_front_ready');write('mk_game_mode',[1]);write('mk_fighter',[2,5]);write('mk_front_state',[4]);run('mk_versus_ready')
 frontpack=(O/'FRONT.DAT').read_bytes();raw=np.frombuffer(api.memory('SPIRAM',63*65536,10240),np.uint8).reshape(128,80)
 pixels=np.stack((raw>>4,raw&15),axis=-1).reshape(128,160)
 assert np.array_equal(pixels,versus(frontpack,front,[2,5]))
 pal=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
 colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
 Image.fromarray(colors[pixels]).resize((640,512),Image.Resampling.NEAREST).save(O/'versus-emulator.png')
 assert num('walk_missed')==num('mk_audio_underflows')==0
 report.update(passed=True,versus_pixels=20480,portrait_source_boxes=front['portrait_source_boxes'],audio_underflows=0,missed_video_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'versus-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
