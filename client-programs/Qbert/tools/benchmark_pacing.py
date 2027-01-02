#!/usr/bin/env python3
"""Measure actual AVR simulation/display timing in emulated CPU cycles."""
import argparse,hashlib,json,os,socket,struct,subprocess,sys,tempfile,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output',type=Path,default=ROOT/'verification/pacing.json')
parser.add_argument('--rom',type=Path,default=ROOT/'default/Qbert.uze')
parser.add_argument('--elf',type=Path,default=ROOT/'default/Qbert.elf')
parser.add_argument('--moving',action='store_true',help='Drive both pads during the measured window')
parser.add_argument('--samples',type=int,default=24)
parser.add_argument('--stages',action='store_true',help='Also break at simulation/drawing stages for detailed profiling')
parser.add_argument('--render-stages',action='store_true',help='Profile drawing/readback without per-tick breakpoints')
parser.add_argument('--transfer-stages',action='store_true',help='Separate readback, bank repair and final swap waits')
parser.add_argument('--profile',action='store_true',help='Collect exclusive AVR cycles by function')
args=parser.parse_args()
EMU=Path(os.environ.get('CUZEBOX_ROOT',str(ROOT/'build/emulator-current')))
sys.path.insert(0,str(EMU/'tools'))
from cuzebox_api import CUzeboxEXApi
out=ROOT/'build/pacing-runtime'/args.output.stem;out.mkdir(parents=True,exist_ok=True)
config=out/'config.cfg';config.write_text('ResidentBootloader=0\nEspAtFirmwareProfile="2"\nSpiRamPagesMode=3\nSerialRoute="1"\nEspEmulationModel="1"\nBaud="9600"\nUartProfile="1"\n')
symbols={p[3]:(int(p[0])&65535,int(p[1])) for l in subprocess.check_output(['avr-nm','-S','--radix=d',str(args.elf.resolve())],text=True).splitlines() if len(p:=l.split())==4}
with tempfile.TemporaryDirectory() as folder:
 binary=Path(folder)/'rom.bin'
 subprocess.check_call(['avr-objcopy','-O','binary','-R','.eeprom',str(args.elf.resolve()),str(binary)])
 probe=struct.unpack_from('<10H',binary.read_bytes(),symbols['qbert_hash_layout'][0])
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(out/'emulator.log').open('w')
proc=subprocess.Popen([str(EMU/'cuzebox'),'--headless','--paused','--data-dir',str(out/'runtime'),'--config',str(config),'--api-port',str(port),str(args.rom.resolve())],cwd=out,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
api=CUzeboxEXApi(port=port,timeout=30)
try:
 api.wait_ready(20);api.command('DIAGNOSTICS ENABLE');api.command('DIAGNOSTICS MASK 5')
 if os.environ.get('QBERT_DIAG_ARM'):
  api.command('DIAGNOSTICS TRIGGERS 5');api.command('DIAGNOSTICS ARM '+str(out/'fault'))
 def read(name,n):return api.command(f'READ_MEM SRAM {symbols[name][0]} {n}')['values']
 def frames(n):
  api.command(f'RUN_FRAMES {n}');api.wait_run_complete(60)
  if os.environ.get('QBERT_DIAG_ARM'):
   d=api.command('DIAGNOSTICS STATUS')
   assert not d['events'],('Timing event',d,api.command(f'DIAGNOSTICS READ {d["first_event"]}'))
  assert read('qbert_cp_error',1)==[0],('Coprocessor fault',read('qbert_cp_error',1),
   read('qbert_cp_decode_debug',6) if 'qbert_cp_decode_debug' in symbols else [],api.command('DIAGNOSTICS STATUS'),api.command('ESP_STATUS'))
 frames(200);api.command('SET_INPUT 0 8 30');frames(40);api.command('CLEAR_INPUT 0')
 for _ in range(80):
  frames(120);v=read('qbert',4)
  if v[:2]==[3,0] and int.from_bytes(bytes(v[2:4]),'little')>=40:break
 else:raise AssertionError('Game did not start')
 if os.environ.get('QBERT_STRICT_SYNC'):
  api.command('DIAGNOSTICS DISARM');api.command('DIAGNOSTICS TRIGGERS 21')
  api.command('DIAGNOSTICS ARM '+str(out/'fault'))
 if 'qbert_scanout_late' in symbols:api.command(f'WRITE_MEM SRAM {symbols["qbert_scanout_late"][0]} 0');api.command(f'WRITE_MEM SRAM {symbols["qbert_spi_window_overrun"][0]} 0')
 names=(['QbertDraw','QbertCoprocPresent','QbertReadbackFinished','QbertRepairsFinished'] if args.transfer_stages else ['QbertTick','QbertDraw','QbertCoprocPresent'] if args.stages else ['QbertDraw','QbertCoprocPresent'] if args.render_stages else [])+['QbertFramePresented']
 points={symbols[n][0]//2:n for n in names};events=[];shown=0
 def arm():
  for p in points:api.command(f'BREAK SET {p}')
 arm()
 if args.moving:
  for player,path in enumerate(((128,32,64,16),(32,128,16,64))):
   script=' '.join(f'{mask} 16' for _ in range(8) for mask in path)
   api.command(f'QUEUE_INPUT {player} {script}')
 if args.profile:api.command('PROFILE CLEAR');api.command('PROFILE ON')
 while shown<args.samples+1:
  api.command('RESUME');deadline=time.monotonic()+20
  while not api.get_state()['paused']:
   if time.monotonic()>deadline:raise AssertionError('Timing marker timeout')
   time.sleep(.005)
  reg=api.command('READ_REGS');name=points.get(reg['pc'])
  if name is None:
   diag=api.command('DIAGNOSTICS STATUS')
   raise AssertionError(('Unexpected benchmark stop',reg,diag,
    api.command(f'DIAGNOSTICS READ {diag["first_event"]}') if diag['events'] else None))
  if name:
   entry=dict(name=name,cycle=reg['cycle'],game=read('qbert',4))
   if name=='QbertFramePresented':
    address=symbols['qbert'][0]+probe[9]
    frame=api.command(f'READ_MEM SRAM {address} 4')['values']
    assert len(frame)==4
    entry['simulation_frame']=int.from_bytes(bytes(frame),'little')
    entry['known_black_rows']=0 if 'NativeRasterCommand' in symbols else sum(bool(v&8) for v in read('g_row_status',128))
    if 'qbert_cp_transfer' in symbols:
     stats=struct.unpack('<4H',bytes(read('qbert_cp_transfer',8)))
     entry['transfer_bytes']=dict(zip(('decoded','repair_written','overwritten_repairs_skipped','emptiness_read'),stats))
   events.append(entry)
   if name=='QbertFramePresented':shown+=1
  api.command('BREAK CLEAR ALL');api.command('STEP_INTO');arm()
 def elapsed(a,b):return ((b-a)&0xffffffff)/28636360
 presented=[e['cycle'] for e in events if e['name']=='QbertFramePresented']
 frames=[e['simulation_frame'] for e in events if e['name']=='QbertFramePresented']
 window_ticks=(frames[-1]-frames[0])&0xffffffff
 spans={n:[] for n in names[:-1]}
 for a,b in zip(events,events[1:]):
  if a['name'] in spans:spans[a['name']].append(elapsed(a['cycle'],b['cycle'])*1000)
 result=dict(result='PASS',scenario='independent moving controllers' if args.moving else 'idle controllers',rom_sha256=hashlib.sha256(args.rom.read_bytes()).hexdigest(),display_frames=len(presented)-1,
  emulated_seconds=elapsed(presented[0],presented[-1]),display_fps=(len(presented)-1)/elapsed(presented[0],presented[-1]),
  simulation_ticks=window_ticks,simulation_hz=window_ticks/elapsed(presented[0],presented[-1]),
  mean_stage_ms={k:sum(v)/len(v) for k,v in spans.items() if v},diagnostics=api.command('DIAGNOSTICS STATUS'),events=events)
 result['renderer']='AVR tile/sprite band compositor with SPI scanout' if 'NativeRasterCommand' in symbols else 'ESP graphics coprocessor with SPI scanout'
 result['graphics_uart_bytes_per_frame']=0 if 'NativeRasterCommand' in symbols else None
 result['spi_window_overrun']=read('qbert_spi_window_overrun',1)[0]
 assert not result['spi_window_overrun'],result['spi_window_overrun']
 result['scanout_deadline_missed']=read('qbert_scanout_late',1)[0] if 'qbert_scanout_late' in symbols else None
 assert not result['scanout_deadline_missed'],result['scanout_deadline_missed']
 result['mean_known_black_rows']=sum(e['known_black_rows'] for e in events if e['name']=='QbertFramePresented')/(args.samples+1)
 measured=[e['transfer_bytes'] for e in events if e['name']=='QbertFramePresented' and 'transfer_bytes' in e][1:]
 if measured:result['mean_transfer_bytes_per_frame']={key:sum(e[key] for e in measured)/len(measured) for key in measured[0]}
 assert result['diagnostics']['events']==0,result['diagnostics']
 assert read('qbert_cp_error',1)==[0],('Coprocessor fault after sample',read('qbert_cp_error',1))
 if args.profile:
  api.command('PROFILE OFF')
  functions=[]
  for line in subprocess.check_output(['avr-nm','-S','--radix=d',str(args.elf.resolve())],text=True).splitlines():
   p=line.split()
   if len(p)!=4 or p[2] not in ('t','T'):continue
   start,size=int(p[0])//2,(int(p[1])+1)//2
   cycles=0;off=0
   while off<size:
    samples=api.command(f'READ_PROFILE {start+off} {min(64,size-off)}')['samples']
    assert samples
    cycles+=sum(s['cycles'] for s in samples);off+=len(samples)
   if cycles:functions.append(dict(name=p[3],cycles=cycles,cpu_ms=cycles/28636.36))
  result['cpu_functions']=sorted(functions,key=lambda v:v['cycles'],reverse=True)
  result['cpu_hot_instructions']=api.command('PROFILE_TOP 40 CYCLES')
 args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(result,indent=2)+'\n')
 print(json.dumps({k:v for k,v in result.items() if k!='events'},indent=2))
finally:
 api.close();proc.terminate();proc.wait(timeout=10);log.close()
