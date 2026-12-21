"""Read the TCNT1 samples used by each linked interrupt jitter compensator."""
from pathlib import Path
import json,re,shutil,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1];O=R/'build/irq-jitter';O.mkdir(exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
sym={s[-1]:int(s[0],16)&65535 for line in (R/'default/Barbarian.sym').read_text().splitlines() if len(s:=line.split())==3}
targets={}
code=(R/'default/Barbarian.lss').read_text().splitlines()
for name in ('__vector_13','__vector_14'):
 start=sym[name]
 for line in code:
  m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*lds\s+r30,\s*0x0084',line)
  if m and start<=int(m[1],16)<start+40:targets[name]=int(m[1],16)+len(m[2].split());break
 assert name in targets
shutil.copy2(R/'default/BARBARIN.UZE',O/'BARBARIN.UZE')
(O/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(R.parent/'SFA2/default/cuzebox.exe'),'--headless','--paused','--config',str(O/'config.cfg'),
 '--api-port',str(port),str(O/'BARBARIN.UZE')],cwd=O,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None;report={}
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 api.frames(600)
 for name,target in targets.items():
  values=[]
  for _ in range(24):
   api.command('STEP_INTO');api.command(f'RUN_TO {target//2}');api.wait()
   values.append(api.command('READ_REGS')['regs'][30])
  report[name]=values;print(name,[hex(v) for v in values],flush=True)
finally:
 (O/'results.json').write_text(json.dumps(report,indent=2)+'\n')
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
