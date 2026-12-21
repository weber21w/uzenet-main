"""Measure displayed frame rate and capture actual new-fighter framebuffers."""
import json,os,shutil,socket,struct,subprocess,time,hashlib
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
capture=os.environ.get('SFA2_PERF_CAPTURE','1')!='0'
if capture:
 from walk_reference import unpack
 from walk_config import row_camera
 from PIL import Image
 import numpy as np
R=Path(__file__).resolve().parents[1];O=Path(os.environ.get('SFA2_PERF_OUT',R/'build/audio-fifo'))
D=O/('expanded-performance'+os.environ.get('SFA2_PERF_SUFFIX',''));D.mkdir(exist_ok=True)
# ROMs are read-only during this test. Reuse the immutable packed file rather
# than allocating another 43 MiB, just as the pixel/title fixtures do.
rom_source=Path(os.environ.get('SFA2_PERF_ROM',O/'SFA2.uze'));rom_target=D/'SFA2.uze'
rom_target.unlink(missing_ok=True)
try:os.link(rom_source,rom_target)
except OSError:shutil.copy2(rom_source,rom_target)
m=json.loads((O/'assets.json').read_text());sym={a[-1]:int(a[0],16) for l in Path(os.environ.get('SFA2_PERF_SYMBOLS',O/'SFA2-walk.sym')).read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=None
if os.name=='nt':
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
emulator=Path(os.environ.get('SFA2_PERF_EMULATOR',O/'cuzebox.exe' if os.name=='nt' else R/'build/network-stack/emulator/cuzebox'))
proc=None;api=None;report=dict(passed=False);cases=[]
try:
 proc=subprocess.Popen([str(emulator),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,
                       env={**os.environ,**({'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'} if os.name!='nt' else {})})
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,values):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,values)))
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait(180)
 guard=sym['__bss_end'];write('__bss_end',[165]*32)
 for identity in map(int,os.environ.get('SFA2_PERF_IDS',','.join(map(str,range(5,len(m['fighter_registry']))))).split(',')):
  api.command('SET_INPUT 0 0 3');api.command('STEP_INTO');api.frames(2)
  api.command('SET_INPUT 0 8 3');run('GameReset')
  write('game_player',[identity]);write('game_opponent',[identity])
  api.command('SET_INPUT 0 0 3');api.command('STEP_INTO');api.frames(10);run()
  while not read('walk_ready'):run()
  api.command('SET_INPUT 0 8 3');api.command('STEP_INTO');api.frames(10);api.command('SET_INPUT 0 0 3');api.frames(150);run()
  if os.environ.get('SFA2_PERF_DUAL'):write('effect_request',[8,8])
  start=api.command('READ_REGS')['cycle'];before=read('walk_presentations',2);waits=read('audio_bus_waits',2)
  if os.environ.get('SFA2_PROFILE'):api.command('PROFILE CLEAR');api.command('PROFILE ON')
  if os.environ.get('SFA2_BUDGET_PROBE'):
   from frame_budget_probe import probe
   probe(api,sym,O)
   continue # Injected backlogs are functional fixtures, not FPS measurements.
  elif os.environ.get('SFA2_REPLAY'):
   from replay_scenes import replay
   replay(api,sym,O,identity,os.environ['SFA2_REPLAY'])
  elif os.environ.get('SFA2_TRACE'):
   from scene_deadlines import trace
   trace(api,sym,O,str(identity)+'-'+os.environ['SFA2_TRACE']);run()
  else:
   api.command('SET_INPUT 0 128 120');api.command('STEP_INTO');api.frames(120)
   if os.environ.get('SFA2_PERF_DUAL'):write('effect_request',[8,8])
   api.command('SET_INPUT 0 4 120');api.frames(120);run()
  elapsed=(api.command('READ_REGS')['cycle']-start)&0xffffffff;count=(read('walk_presentations',2)-before)&65535
  assert elapsed>0 and count>0,(identity,elapsed,count)
  if os.environ.get('SFA2_PROFILE'):
   from combat_profile import collect
   profile=collect(api,O,elapsed,count,str(identity)+'-'+os.environ['SFA2_PROFILE'])
  cases.append(dict(identity=identity,seconds=elapsed/28636360,displayed_frames=count,render_fps=round(count*28636360/elapsed,2),bus_waits=(read('audio_bus_waits',2)-waits)&65535,render_lines=read('render_lines_count')))
  if capture:
   state=api.memory('SRAM',sym['walk_shown'],6);a=unpack(api.memory('SPIRAM',read('walk_front',2)*65536,25600),400)
   pixels=np.stack([a[y,(state[5] if os.environ.get('SFA2_FLAT_SCROLL') else row_camera(state[5],y)):(state[5] if os.environ.get('SFA2_FLAT_SCROLL') else row_camera(state[5],y))+160] for y in range(128)])
   pixels[:16]=unpack(api.memory('SPIRAM',m['hud_offset'],1280),160)
   pal=np.frombuffer(api.memory('SRAM',sym['walk_palette'],16),np.uint8).astype(np.uint16);c=pal[pixels]
   rgb=np.stack(((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85),axis=-1).astype(np.uint8)
   Image.fromarray(np.concatenate((rgb[:6],rgb[16:]))).resize((640,472),Image.Resampling.NEAREST).save(O/f'expanded-match-{identity}.png')
  print(cases[-1],flush=True)
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n,2 if n=='audio_sfx_underruns' else 1)==0,(n,read(n,2))
 safe=next((i for i,v in enumerate(api.memory('SRAM',guard,32)) if v!=165),32)
 assert safe>=32,('stack guard',safe)
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),cases=cases,forced_dual_sfx=bool(os.environ.get('SFA2_PERF_DUAL')),stack_guard_bytes=safe,audio_underruns=0,missed_spi_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/os.environ.get('SFA2_PERF_REPORT','expanded-performance-checks.json')).write_text(json.dumps(report,indent=2))
