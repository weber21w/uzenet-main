"""Validate real controller GPIO clocks, both serial bytes and ignored upper bits."""
import argparse,hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('--out',type=Path,required=True);p.add_argument('--build-dir',type=Path,default=ROOT/'default');p.add_argument('--baseline',action='store_true');args=p.parse_args()
b=args.build_dir.resolve();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(b/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
cart=out/'JOUST78.UZE';cart.write_bytes((b/'JOUST78.UZE').read_bytes())
config=out/'config.cfg';config.write_text('ResidentBootloader=0\nSpiRamPagesMode=1\nRenderPath=3\nAudioMasterVolume=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(out/'emulator.log').open('w');proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(port),str(cart)],cwd=out,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
a=None
try:
 for _ in range(150):
  try:a=Api(port,False);break
  except OSError:time.sleep(.1)
 assert a
 start=sym['ReadControllers']//2
 pairs=[(0,0)]+[(v,v^15) for v in range(256) if v not in (0,15) and v&0x30!=0x30 and v&0xc0!=0xc0]
 pairs += [(1<<bit,1<<(bit+1)) for bit in range(8,15)]
 if args.baseline:pairs=pairs[:8]+[(0,0),(0x55,0xAA),(0x100,0x200)]
 results=[]
 for i,(p0,p1) in enumerate(pairs):
  a.command(f'RUN_TO {start}');a.wait()
  a.command(f'SET_INPUT 0 {p0} 8');a.command(f'SET_INPUT 1 {p1} 8')
  a.command('LOGIC_TRACE MASK ALL');a.command('LOGIC_TRACE ENABLE');a.command('LOGIC_TRACE CLEAR')
  before=a.command('READ_REGS')['cycle']
  a.command('STEP_OUT');a.wait()
  cycles=(a.command('READ_REGS')['cycle']-before)&0xffffffff
  status=a.command('LOGIC_TRACE STATUS');events=a.command(f'LOGIC_TRACE READ {status["first_seq"]} 384')['events'];a.command('LOGIC_TRACE DISABLE')
  values=[a.memory('SRAM',sym[n],1)[0] for n in ('joypad1_status_lo','joypad2_status_lo')]
  assert values==[p0&255,p1&255],dict(case=i,inputs=[p0,p1],values=values)
  clocks=[e for e in events if e['type']=='CTR_CLOCK']
  latch=[e for e in events if e['type']=='CTR_LATCH']
  assert len(clocks)==(32 if args.baseline else 16),dict(case=i,clocks=clocks,events=events)
  assert len(latch)==2,dict(case=i,latch=latch)
  results.append(dict(input=[p0,p1],output=values,cycles=cycles,clock_edges=len(clocks)))
  if i==0:(out/'first-trace.json').write_text(json.dumps(events,indent=2)+'\n')
 a.command('SET_INPUT 0 15 8');a.command('SET_INPUT 1 0 8')
 a.command(f'RUN_TO {sym["SoftReset"]//2}');a.wait()
 assert a.command('READ_REGS')['pc']&0x7fff==sym['SoftReset']//2
 report=dict(soft_reset_chord=True,cases=len(results),serial_bits=16 if args.baseline else 8,both_ports=True,upper_bits_ignored=not args.baseline,cycles_min=min(r['cycles'] for r in results),cycles_max=max(r['cycles'] for r in results),results=results,rom_sha256=hashlib.sha256(cart.read_bytes()).hexdigest())
 (out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='results'}),flush=True)
except Exception:
 if a:
  (out/'failure.json').write_text(json.dumps(dict(regs=a.command('READ_REGS'),trace=a.command('LOGIC_TRACE READ')),indent=2)+'\n')
 raise
finally:
 if a:a.close()
 if proc.poll() is None:
  proc.terminate()
  try:proc.wait(timeout=3)
  except subprocess.TimeoutExpired:proc.kill()
 log.close()
