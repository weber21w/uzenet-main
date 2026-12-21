"""Capture real linked SYNC/Timer1 edges, including raster entry and exit."""
from pathlib import Path
import argparse,collections,hashlib,json,shutil,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--frames',type=int,default=4)
p.add_argument('--require-clean',action='store_true');p.add_argument('--emulator',type=Path,default=(R.parent/'SFA2/default/cuzebox.exe' if sys.platform=='win32' else R/'build/network-emulator/cuzebox'))
a=p.parse_args()
O=a.output.resolve();O.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
for name in ('BARBARIN.UZE','Barbarian.sym'):shutil.copy2(R/'default'/name,O/name)
sym={s[-1]:int(s[0],16)&65535 for line in (O/'Barbarian.sym').read_text().splitlines() if len(s:=line.split())==3}
(O/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
startup=None
if sys.platform=='win32':
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(O/'config.cfg'),
 '--api-port',str(port),str(O/'BARBARIN.UZE')],cwd=O,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None;reports=[]
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 api.command('SET_INPUT 1 16 2000');api.frames(600)
 def capture(name,ready):
  api.command(f'WRITE_MEM SRAM {sym["walk_ready"]} {ready}')
  api.command('AUDIO_DEBUG CLEAR');api.command('AUDIO_DEBUG ENABLE');api.command('LOGIC_TRACE MASK 1924');api.command('LOGIC_TRACE CLEAR');api.command('LOGIC_TRACE ENABLE')
  api.frames(a.frames);api.command('LOGIC_TRACE DISABLE')
  api.command('AUDIO_DEBUG DISABLE');audio_status=api.command('AUDIO_DEBUG STATUS');audio=[];seq=audio_status['first_seq'];end=seq+audio_status['count']
  while seq<end:
   packet=api.command(f'AUDIO_DEBUG READ {seq} 256');audio+=packet['events'];seq=packet['next_seq']
  intervals=collections.Counter((b['cycle']-a['cycle'])&0xffffffff for a,b in zip(audio,audio[1:]));assert intervals=={1820:len(audio)-1},intervals
  assert len(audio)==a.frames*262,(len(audio),a.frames)
  status=api.command('LOGIC_TRACE STATUS');events=[];seq=status['first_seq'];end=seq+status['count']
  while seq<end:
   result=api.command(f'LOGIC_TRACE READ {seq} {min(128,end-seq)}');events+=result['events'];seq=result['next_seq']
  (O/(name+'.json')).write_text(json.dumps(dict(status=status,events=events),indent=2)+'\n')
  falls=[e for e in events if e['type']=='SYNC' and e['value']==0]
  periods=[(b['abs_cycle']-c['abs_cycle'],b['row']) for c,b in zip(falls,falls[1:])]
  low=None;widths=[]
  for event in events:
   if event['type']=='SYNC':
    if not event['value']:low=event['abs_cycle']
    elif low is not None:widths.append(event['abs_cycle']-low);low=None
  report=dict(mode=name,audio_samples=len(audio),audio_intervals=dict(intervals),periods=dict(collections.Counter(d for d,row in periods)),
              unusual=[dict(clocks=d,row=row) for d,row in periods if d>=1500 and d!=1820],
              low_widths=dict(collections.Counter(widths)),
              rising_values=sorted({e['value'] for e in events if e['type']=='SYNC'}))
  reports.append(report);print(json.dumps(report),flush=True)
  if a.require_clean:
   assert not report['unusual'],report
   assert set(d for d,row in periods)<={910,1820},report
   assert set(widths)<={68,136,774},report
 capture('title',1)
 api.command('SET_INPUT 1 0 1')
 api.command('SET_INPUT 0 1 3');api.frames(100);api.command('SET_INPUT 0 0 1');api.frames(30)
 capture('fight',1)
 capture('foreground',0)
finally:
 (O/'results.json').write_text(json.dumps(dict(rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest(),captures=reports),indent=2)+'\n')
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
