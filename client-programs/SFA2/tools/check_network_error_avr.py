"""Verify candidate GUI clips and events in the native emulator after intro skip."""
import sys,socket,subprocess,time,json,hashlib,shutil
from pathlib import Path
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools'))
from emulator_api import Api
sym={v[-1]:int(v[0],16) for line in (root/'build/audio-fifo/SFA2-walk.sym').read_text().splitlines() if len(v:=line.split()) in (3,4)}
with socket.socket() as sock:
 sock.bind(('127.0.0.1',0)); port=sock.getsockname()[1]
work=root/'build/network-error-avr-test';work.mkdir(exist_ok=True)
shutil.copy2(root/'build/audio-fifo/SFA2.uze',work/'SFA2.uze')
config=work/'config.cfg'
config.write_text('SpiRamPagesMode=8\nResidentBootloader=1\nFrameRateLimiter=1\n')
proc=subprocess.Popen([str(root/'default/cuzebox.exe'),'--headless','--paused','--config',str(config),'--api-port',str(port),str(work/'SFA2.uze')],cwd=root/'build/gui-sound-test',stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None
try:
 for _ in range(100):
  try: api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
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
 for code in (0,6,9):
  run('walk_presented');write('network',[6,0,code,0])
  run('NetworkError')
  # The old zero/ended-code path returned without drawing anything.
  run('ErrorText')
  assert read('walk_error')==1
  run('NetworkClose')
  run('walk_presented')
  assert read('game_menu')==2 and read('walk_error')==0
 print('PASS: AVR no-reply, desync and session-ended paths draw an error and recover to title')

finally:
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
