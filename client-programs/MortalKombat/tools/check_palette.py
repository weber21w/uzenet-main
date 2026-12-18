from emulator_fixture import startup_info
"""Integrated frontend, seven scrolling arenas, launch reactions and CPU smoke tests."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from hud_reference import overlay_health
from sequence_reference import overlay_banner
from blood_reference import overlay_blood
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'palette-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
g=json.loads((O/'assets.json').read_text());w=json.loads((O/'world.json').read_text());front=json.loads((O/'frontend.json').read_text());pack=(O/'MK.DAT').read_bytes();world=(O/'WORLD.DAT').read_bytes()
pal=np.frombuffer(pack[:16],np.uint8).astype(int);colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:shutil.copy2(src,dst)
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
 base=json.loads((O/'palette-base.json').read_text())
 for name,sha in base['components'].items():assert hashlib.sha256((O/name).read_bytes()).hexdigest()==sha,('changed gameplay component',name)
 old=(O/'before-palette-fix.UZE').read_bytes();new=(O/'MORTALK1.UZE').read_bytes();assert len(old)==len(new)
 changed=np.flatnonzero(np.frombuffer(old,np.uint8)!=np.frombuffer(new,np.uint8));assert len(changed)>0
 a=61952+(O/'MK.DAT').stat().st_size;b=61952+json.loads((O/'commercial.json').read_text())['disk']+20*512+6
 assert np.all(((changed>=a)&(changed<a+512))|((changed>=b)&(changed<b+506))),('unexpected ROM changes',changed[:20].tolist())
 run('mk_front_ready');assert num('mk_front_state')==1
 rows=read('walk_scanrows',387);address=int.from_bytes(rows[:3],'big');data=api.memory('SPIRAM',address,10240);palette=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
 packed=np.frombuffer(data,np.uint8).reshape(128,80);ix=np.stack((packed>>4,packed&15),axis=-1).reshape(128,160);pixels=palette[ix]
 assert all(pixels[y,x]==0 for y,x in [(0,0),(0,159),(127,0),(127,159),(40,0),(80,159)]),'title background must be black'
 rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
 Image.fromarray(rgb[ix]).resize((640,512),Image.Resampling.NEAREST).save(O/'title-black-emulator.png')
 press(0,8,8);api.frames(12);run('mk_front_presented');assert num('mk_front_state')==2
 frontdata=(O/'FRONT.DAT').read_bytes();assert read('walk_palette',16)==frontdata[32:48],'select palette alignment'
 assert num('mk_audio_underflows')==0 and num('walk_missed')==0
 report.update(passed=True,base_rom_sha256=base['rom_sha256'],base_rom_mtime=base['rom_mtime'],unchanged_components=base['components'],changed_bytes=len(changed),changes_only_in_frontend_palette_and_preload=True,black_title_verified=True,selection_palette_verified=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'palette-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
