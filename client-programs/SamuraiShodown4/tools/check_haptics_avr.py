"""Verify AVR haptic duration and controller sampling after UzeBus output."""
import sys,socket,subprocess,time,json,hashlib,shutil
from pathlib import Path
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools'))
from emulator_api import Api
sym={v[-1]:int(v[0],16) for line in (root/'build/audio-fifo/SFA2-walk.sym').read_text().splitlines() if len(v:=line.split()) in (3,4)}
with socket.socket() as sock:
 sock.bind(('127.0.0.1',0)); port=sock.getsockname()[1]
work=root/'build/haptic-avr-test';work.mkdir(exist_ok=True)
shutil.copy2(root/'build/audio-fifo/SFA2.uze',work/'SFA2.uze')
config=work/'config.cfg'
config.write_text('SpiRamPagesMode=8\nResidentBootloader=1\nFrameRateLimiter=1\n')
proc=subprocess.Popen([str(root/'default/cuzebox.exe'),'--headless','--paused','--config',str(config),'--api-port',str(port),str(work/'SFA2.uze')],cwd=work,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None
try:
 for _ in range(100):
  try: api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 api.frames(120);api.command('SET_INPUT 0 8 120')
 api.command(f'RUN_TO {sym["intro_started"]//2}');api.wait()
 assert api.memory('SRAM',sym['walk_error'],1)[0]==0
 api.command('SET_INPUT 0 8 120')
 api.command('STEP_INTO');api.command(f'RUN_TO {sym["intro_finished"]//2}');api.wait()
 api.command('SET_INPUT 0 0 3')
 api.command('STEP_INTO');api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 assert api.memory('SRAM',sym['game_menu'],1)[0]==2
 assert api.memory('SRAM',sym['walk_error'],1)[0]==0
 api.command('STEP_INTO');api.frames(8)
 def read(name):return api.memory('SRAM',sym[name],1)[0]
 def tap(mask):
  api.command(f'SET_INPUT 0 {mask} 3');api.frames(3)
  api.command('SET_INPUT 0 0 3');api.frames(90)
 def write(name,values):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,values)))
 def run(name):
  api.command('STEP_INTO');api.command(f'RUN_TO {sym[name]//2}');api.wait()
 run('AudioGameEvents');write('game_sfx',[3,0]);write('game_mode',[0]);write('game_pause',[0])
 for _ in range(6):
  run('HapticTick')
  if read('request')==0xca:break
 else:raise AssertionError('heavy hit did not reach the video callback')
 run('HapticTick');assert read('request')==0 and read('remaining')==10
 api.command('SET_INPUT 0 2048 240')
 for expected in range(9,-1,-1):
  run('HapticTick');assert read('remaining')==expected,(expected,read('remaining'))
  assert int.from_bytes(api.memory('SRAM',sym['joypad1_status_lo'],2),'little')==2048,'haptic output shifted the controller sample'
 assert read('walk_error')==0
 print('PASS: AVR haptic expires after ten video frames and preserves held controller buttons')
finally:
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
