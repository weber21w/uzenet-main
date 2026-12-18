"""Exercise the real title-to-waiting-screen cancel path without an opponent."""
import hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture
from project_paths import EMULATOR
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'network-cancel-test';D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
rom=D/'MORTALK1.UZE';copy_fixture(O/'MORTALK1.UZE',rom)
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
p=None;a=None
try:
 p=subprocess.Popen([os.environ.get('MK_NET_EMULATOR',str(EMULATOR)),str(rom)],cwd=D,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_RENDER_DRIVER':'software','SDL_AUDIODRIVER':'dummy'},stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(150):
  try:a=Api(port,False);break
  except OSError:assert p.poll() is None;time.sleep(.1)
 assert a,'emulator startup'
 a.command(f'RUN_TO {sym["mk_front_ready"]//2}');a.wait()
 for buttons in (32,0,32,0):a.command(f'SET_INPUT 0 {buttons} 4');a.frames(4)
 a.command('SET_INPUT 0 8 4');a.command(f'RUN_TO {sym["mk_network_begin"]//2}');a.wait()
 a.command('NET_PROBE ON');a.command('SET_INPUT 0 1 60');a.command('STEP_INTO');a.command(f'RUN_TO {sym["mk_front_presented"]//2}');a.wait()
 def read(n):return a.memory('SRAM',sym[n],1)[0]
 assert read('mk_front_state')==1
 for n in ('mk_net_requested','mk_net_active','mk_net_failed','walk_error','walk_missed'):assert read(n)==0,(n,read(n))
 report=dict(passed=True,waiting_cancel_returns_title=True,zero_scanout_misses=True,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest())
 (O/'network-cancel-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
finally:
 if a:
  try:a.command('QUIT');a.close()
  except Exception:pass
 if p:
  try:p.wait(timeout=3)
  except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=3)
 rom.unlink(missing_ok=True)
