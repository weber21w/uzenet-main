"""Capture the combined menu and controlled ending portrait in the real AVR."""
from pathlib import Path
import hashlib,json,re,shutil,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1];out=R/'build/pause-menu-redraw';out.mkdir(exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
for name in ('BARBARIN.UZE','Barbarian.sym'):shutil.copyfile(R/'default'/name,out/name)
sym={p[-1]:int(p[0],16)&65535 for line in (out/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(out/'config.cfg').write_text('SpiRamPagesMode=8\nResidentBootloader=0\nFrameRateLimiter=0\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(R.parent/'SFA2/default/cuzebox.exe'),'--headless','--paused','--config',str(out/'config.cfg'),
 '--api-port',str(port),str(out/'BARBARIN.UZE')],cwd=out,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 def value(n):return api.memory('SRAM',sym[n],1)[0]
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def tap(button):api.command(f'SET_INPUT 0 {button} 3');api.frames(20);api.command('SET_INPUT 0 0 1');api.frames(3)
 api.frames(600)
 assert value('barbFrontend')==2
 api.screenshot(out/'title-modes.png')
 tap(32);assert value('menuChoice')==1;api.screenshot(out/'title-versus.png')
 tap(16);tap(1);api.frames(90);assert value('barbFrontend')==0
 tap(8);assert value('barbFrontend')==7
 before=api.memory('SRAM',sym['barb']&4095,133)
 api.screenshot(out/'pause-back.png')
 tap(32);assert value('menuChoice')==1
 api.screenshot(out/'pause-quit.png')
 tap(16);assert value('menuChoice')==0
 assert api.memory('SRAM',sym['barb']&4095,133)==before
 api.screenshot(out/'pause-back-again.png')
 tap(1);assert value('barbFrontend')==0
 api.screenshot(out/'resumed.png')
 report=dict(passed=True,rom_sha256=hashlib.sha256((out/'BARBARIN.UZE').read_bytes()).hexdigest(),
  real_controller_choices=True,gameplay_frozen_while_paused=True,resume=True)
 (out/'capture.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
finally:
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
