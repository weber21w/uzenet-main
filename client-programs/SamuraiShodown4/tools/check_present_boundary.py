"""Force a completed scene to reach publication just before active scanout.

This deliberately injected delay exercises the failure path, not its frequency
in ordinary play. Reuse the performance harness's disposable emulator folder.
"""
import hashlib,json,os,shutil,socket,subprocess,sys,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'expanded-performance'
baseline='--baseline' in sys.argv
shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False,injected_delay=True)
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,b):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,b)))
 run('walk_presented');run('Present')
 while not read('walk_ready'):run('Present')
 old=read('walk_front',2);ready=read('back');count=read('walk_presentations',2)
 rows=api.memory('SRAM',sym['walk_scanrows'],354)
 old_pixels=hashlib.sha256(api.memory('SPIRAM',old*65536,25600)).hexdigest()
 next_pixels=hashlib.sha256(api.memory('SPIRAM',ready*65536,25600)).hexdigest()
 # A timer interrupt may arrive immediately after the foreground calls Present.
 write('sync_phase',[1]);write('sync_pulse',[180])
 run('walk_video')
 busy=read('walk_busy');front=read('walk_front',2)
 if baseline:assert busy,'Baseline fixture no longer reaches the busy/black path'
 else:
  assert not busy and front==old and read('walk_presentations',2)==count
  assert api.memory('SRAM',sym['walk_scanrows'],354)==rows,'Partially published descriptors'
  assert hashlib.sha256(api.memory('SPIRAM',old*65536,25600)).hexdigest()==old_pixels
  # Repeated front must execute every raster row, not merely retain its pointer.
  for _ in range(118):run('walk_line')
 run('walk_presented')
 assert read('walk_front',2)==ready and read('walk_presentations',2)==(count+1)&65535
 assert hashlib.sha256(api.memory('SPIRAM',ready*65536,25600)).hexdigest()==next_pixels
 misses=read('walk_missed')
 assert (misses>0 if baseline else misses==0),(busy,misses)
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),busy_at_video=busy,skipped_video_entries=misses,old_front_repeated=not baseline,completed_back_preserved=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True)
 (O/('present-boundary'+('-baseline' if baseline else '')+'-checks.json')).write_text(json.dumps(report,indent=2))
print(report)
