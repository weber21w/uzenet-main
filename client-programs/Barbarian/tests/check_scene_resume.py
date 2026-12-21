"""Check actual background reloads resume at the first visible scanline.

Drive the real main-loop LoadBG call with the emulator debugger, varying stage
and starting phase. Record physical SYNC edges throughout each load; no ROM
instrumentation. The kernel invokes the renderer on each visible line while
blanked, so resuming in the middle of that interval must be avoided.
"""
from pathlib import Path
import argparse,collections,hashlib,json,re,shutil,socket,subprocess,sys,time

R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--rom-dir',type=Path,default=R/'default')
p.add_argument('--output',type=Path,required=True);p.add_argument('--require-clean',action='store_true')
p.add_argument('--emulator',type=Path,default=(R/'build/network-emulator/cuzebox' if sys.platform!='win32' else R.parent/'SFA2/default/cuzebox.exe'))
a=p.parse_args();out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
for n in ('BARBARIN.UZE','Barbarian.sym'):shutil.copy2(a.rom_dir/n,out/n)
symbols={v[-1]:int(v[0],16)&65535 for line in (out/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
first=int(re.search(r'#define FIRST_RENDER_LINE (\d+)',(R/'platform/sfa2/videoMode.def.h').read_text())[1])
hsync_pulses=int(re.search(r'#define SYNC_HSYNC_PULSES (\d+)',(R/'platform/kernel/defines.h').read_text())[1])
expected_pulse=hsync_pulses-first-1
(out/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
startup=None
if sys.platform=='win32':
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(out/'config.cfg'),
 '--api-port',str(port),str(out/'BARBARIN.UZE')],cwd=out,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None;cases=[];report={'passed':False,'rom_sha256':hashlib.sha256((out/'BARBARIN.UZE').read_bytes()).hexdigest()}
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 def read(n):return api.memory('SRAM',symbols[n],1)[0]
 def write(n,v):api.command(f'WRITE_MEM SRAM {symbols[n]} {v}')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def trace_start():
  api.command('LOGIC_TRACE MASK 4');api.command('LOGIC_TRACE CLEAR');api.command('LOGIC_TRACE ENABLE')
 def trace_finish():
  api.command('LOGIC_TRACE DISABLE')
  status=api.command('LOGIC_TRACE STATUS');seq=status['first_seq'];end=seq+status['count'];events=[]
  assert not status.get('dropped',0),status
  while seq<end:
   packet=api.command(f'LOGIC_TRACE READ {seq} {min(128,end-seq)}');events+=packet['events'];seq=packet['next_seq']
  falls=[];widths=collections.Counter();low=None
  for event in events:
   if event['type']!='SYNC':continue
   cycle=event['abs_cycle']
   if event['value']==0:falls.append(cycle);low=cycle
   elif low is not None:widths[cycle-low]+=1;low=None
  periods=collections.Counter(b-c for c,b in zip(falls,falls[1:]))
  assert periods and set(periods)<={910,1820},periods
  assert widths and set(widths)<={68,136,774},widths
  return dict(periods=dict(periods),low_widths=dict(widths))
 trace_start();api.frames(4);report['startup_sync']=trace_finish()
 api.command('SET_INPUT 1 16 2000');api.frames(600);api.command('SET_INPUT 1 0 1')
 trace_start();api.frames(4);report['menu_sync']=trace_finish()
 for index in range(8):
  # Request a menu reload through the same shallow main-loop branch used by
  # Quit, ending acknowledgement, controls Back and UzeNet cancellation.
  run('BarbarianReadInput');write('barbFrontend',2);write('menuDirty',2)
  run('LoadBG');assert api.command('READ_REGS')['regs'][24]==255
  if index&1:api.command('WRITE_REG R24 0') # Also vary the title artwork source.
  trace_start()
  api.command('STEP_OUT');api.wait()
  phase=read('sync_phase');pulse=read('sync_pulse')
  assert read('walk_ready')==1
  run('walk_line');entry=read('sync_pulse')
  api.frames(3);trace=trace_finish()
  bad={}
  row=dict(index=index,return_phase=phase,return_pulse=pulse,first_render_pulse=entry,
           expected_first_render_pulse=expected_pulse,unexpected_periods=bad,**trace)
  cases.append(row);print(json.dumps(row),flush=True)
  if a.require_clean:assert phase==0 and entry==expected_pulse and not bad,row
  assert not read('audio_music_underruns')
  assert api.memory('SRAM',symbols['audio_sfx_underruns'],2)==b'\0\0'
 report.update(passed=True,cases=cases,all_resumes_in_vsync=all(c['return_phase']==0 for c in cases),
               all_first_lines_correct=all(c['first_render_pulse']==expected_pulse for c in cases),
               all_periods_clean=all(not c['unexpected_periods'] for c in cases),
               music_underruns=0,effects_underruns=[0,0])
finally:
 report['cases']=cases;(out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
