"""Integrated frontend, seven scrolling arenas, launch reactions and CPU smoke tests."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
from hud_reference import overlay_health
from sequence_reference import overlay_banner
from blood_reference import overlay_blood
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'challenger-test';RUN.mkdir(exist_ok=True)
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
 if '--pause' in sys.argv:
  saved=json.loads((O/'challenger-checks.json').read_text());assert saved['rom_sha256']==report['rom_sha256'];report.update(saved)
 for scenario in (['pause'] if '--pause' in sys.argv else ['selection','battle','versus','pause']):
  if scenario!='selection':api.command('LOAD_ROM WAIT '+(RUN/'MORTALK1.UZE').as_posix())
  run('mk_front_ready');press(0,8);api.frames(8);assert num('mk_front_state')==2
  run('mk_front_presented') # Wait for the select-screen shutters to finish.
  if scenario!='selection':
   press(0,256);run('mk_battle_presented' if scenario=='battle' else 'mk_versus_ready')
   if scenario=='pause':
    run('mk_presented');api.fight_ready(sym);clear();press(0,8,30);run('mk_pause_ready');assert num('mk_paused')==1
  p1=read('mk_fighter',2)[0];press(1,8,180);run('mk_challenger_ready')
  assert num('mk_game_mode')==1 and num('mk_front_state')==(2 if scenario=='selection' else 3)
  api.frames(66);assert num('mk_front_state')==(2 if scenario=='selection' else 3)
  clear();api.frames(4)
  if scenario=='selection':press(0,256);api.frames(8);assert num('mk_front_state')==3
  assert read('mk_fighter',2)[0]==p1
  run('mk_front_presented');rows=read('walk_scanrows',387);a=int.from_bytes(rows[264:267],'big')
  packed=api.memory('SPIRAM',a,3200);b=np.frombuffer(packed,np.uint8).reshape(40,80)
  changed=False
  for _ in range(8):
   api.frames(8);run('mk_front_presented');rows=read('walk_scanrows',387);a=int.from_bytes(rows[264:267],'big')
   b2=np.frombuffer(api.memory('SPIRAM',a,3200),np.uint8).reshape(40,80)
   changed|=not np.array_equal(b[:,66:],b2[:,66:])
  assert changed,'joined P2 must animate over its full idle cycle'
  press(1,256);run('mk_versus_ready');assert num('mk_game_mode')==1
  assert num('mk_audio_underflows')==0 and num('walk_missed')==0
  report[scenario]=True;print(scenario+' join passed',flush=True)
 report['passed']=True
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'challenger-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
