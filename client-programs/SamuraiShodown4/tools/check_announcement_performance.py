"""Measure fully idle fighters through READY/FIGHT, including banner removal."""
import hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'announcement-performance';D.mkdir(exist_ok=True)
shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
sym={p[-1]:int(p[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=proc=None;report=dict(passed=False)
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,data):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,data)))
 run('GameSnapshot')
 # Keep initialized fighters idle, skipping intros only in this isolated fixture.
 write('presentation_mode',[0]);write('game_prefight',[174,0])
 run('walk_presented');last=api.command('READ_REGS')['cycle'];samples=[]
 for i in range(300):
  before=read('game_prefight',2);run('walk_presented');now=api.command('READ_REGS')['cycle']
  samples.append(dict(prefight=before,cycles=(now-last)&0xffffffff,banner=read('banner')));last=now
  assert read('render_lines_count')==118
  if not read('game_prefight',2) and i>10:break
 assert not read('game_prefight',2),'FIGHT never finished'
 # First presentation initializes the second buffer; measure thereafter.
 steady=samples[2:];total=sum(x['cycles'] for x in steady)
 assert {1,4} <= {x['banner'] for x in samples}
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n)==0,(n,read(n))
 exit_slides=[]
 for _ in range(20):
  run('walk_presented');slot=read('walk_front',2)-61
  b=api.memory('SRAM',sym['history_banner'],2)[slot]
  slide=api.memory('SRAM',sym['history_slide'],2)[slot]
  if b==4:exit_slides.append(slide)
  elif not b:break
 assert exit_slides and exit_slides==sorted(exit_slides) and exit_slides[-1]==128,exit_slides
 assert not b,'FIGHT did not clear'
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),presentations=len(steady),seconds=total/28636360,fps=len(steady)*28636360/total,max_presentation_ms=max(x['cycles'] for x in steady)*1000/28636360,full_height=118,samples=samples,exit_slides=exit_slides)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'announcement-performance-checks.json').write_text(json.dumps(report,indent=2))
print({k:v for k,v in report.items() if k!='samples'})
