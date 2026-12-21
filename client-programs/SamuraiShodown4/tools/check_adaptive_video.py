"""Check full-height raster entries and sound-start IRQ latency."""
import hashlib,json,os,re,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'adaptive-test';D.mkdir(exist_ok=True)
shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
sym={p[-1]:int(p[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
# AVR-GCC's stack-pointer updates briefly mask IRQs; sample setup must not.
disassembly=re.sub(r'\.lto_priv\.\d+','',(O/'SFA2-walk.lss').read_text())
listing='\n'.join(disassembly.split('<'+name+'>:')[1].split('\n\n')[0]
                 for name in ('AudioEffectOn','AudioStart','AudioRefill','__prologue_saves__','__epilogue_restores__'))
masked=None;spans=[]
for line in listing.splitlines():
 m=re.match(r'\s*[0-9a-f]+:\s+(?:[0-9a-f]{2}\s+)+\s*([a-z]+)\s*(.*)',line)
 if not m:continue
 op,args=m.groups()
 if op=='cli':assert masked is None;masked=1
 elif masked is not None:
  assert op=='out',(op,args)
  masked+=1
  if args.startswith('0x3f'):spans.append(masked);masked=None
assert masked is None and max(spans,default=0)<=3,spans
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
 run('walk_presented');api.command('STEP_INTO');api.frames(200)
 heights={};cycles=[];calls=set()
 for i in range(240):
  if i%60==0:api.command(f'SET_INPUT 0 {128 if i%120==0 else 4} 60')
  run('walk_video');height=read('render_lines_count')
  assert height==118,height
  # A second entry within the previous field would have a lower sync counter.
  assert read('sync_pulse')==179,('late/repeated raster',read('sync_pulse'))
  assert not read('walk_busy'),'SPI overlaps raster'
  heights[height]=heights.get(height,0)+1;cycles.append(api.command('READ_REGS')['cycle'])
  calls.add(read('audio_sfx_last'))
 assert set(heights)=={118},heights
 periods=[(b-a)&0xffffffff for a,b in zip(cycles,cycles[1:])]
 assert max(periods)-min(periods)<=10,('field timing',min(periods),max(periods))
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n,2 if n=='audio_sfx_underruns' else 1)==0,(n,read(n,2))
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),fields=len(cycles),heights=heights,field_cycles=[min(periods),max(periods)],audio_start_masked_cycles=spans,missed_spi_deadlines=0,audio_underruns=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'adaptive-video-checks.json').write_text(json.dumps(report,indent=2))
print(report)
