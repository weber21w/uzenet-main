#!/usr/bin/env python3
"""Two actual AVR ROMs + real UzeNet v4 ESP endpoints on a private UART link.
Run under Linux/WSL. No live service, credentials, or hardware are contacted.
The login pulse on PA7, the greeting and the change from 9600 to 57600 baud come
from the firmware's own session code. Requires AVR tools, a C compiler, OpenSSL,
and SDL2 for the emulator, which has UART, stack and PWM tracing. Its source is
in Amoebax/default/network-test/emulator and is built on first use.
"""
import argparse,ctypes as C,hashlib,json,os,random,re,shutil,socket,struct,subprocess,time
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator',type=Path,help='ready-made emulator, instead of building it')
p.add_argument('--firmware',type=Path,default=R.parents[1]/'custom-firmware')
p.add_argument('--out',type=Path,help='scratch directory, optionally on a RAM-backed filesystem')
p.add_argument('--seed',type=int,help='random play with much more digging and throwing, on arena SEED mod 16')
p.add_argument('--ticks',type=int,default=260,help='game frames before the first round is cut short, and with --seed the second')
a=p.parse_args();F=a.firmware;D=(a.out or R/'build/vs-network').resolve();D.mkdir(parents=True,exist_ok=True)
from spi_emulator_api import Api as BaseApi
from build_spi import KERNEL
class Api(BaseApi):
 def __init__(self,port):
  super().__init__(port);self.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
 def wait(self,timeout=60):
  end=time.monotonic()+timeout
  while time.monotonic()<end:
   if self.command('GET_STATE')['paused']:return
   time.sleep(.005)
  raise TimeoutError('emulator did not pause')
 def frames(self,n):self.command(f'RUN_FRAMES {n}');self.wait()
 def memory(self,region,address,n):
  if region=='SRAM':address&=4095
  return super().memory(region,address,n)
def run(*args):return subprocess.check_output(list(map(str,args)),cwd=R,text=True)
if not a.emulator:
 E=D/'emulator';shutil.copytree(R.parent/'Amoebax/default/network-test/emulator',E,dirs_exist_ok=True)
 shutil.copy2(R.parents[1]/'uzenet-relay/uzenet_relay_protocol.h',E)
 run('make','-C',E,'TSYS=linux','FLAG_AUDIO_TRACE=1','-j4');a.emulator=E/'cuzebox'
a.emulator=a.emulator.resolve()
symbols={re.sub(r'\.lto_priv\.\d+$','',v[2]):int(v[0],16)&65535 for line in (R/'default/spi/MoleMania.sym').read_text().splitlines() if len(v:=line.split())==3}
netfields=['phase','serial.phase','error','seat','serial.pending','serial.length']
vsfields=['phase','stage','frame','round','seconds','subsecond','muddy.x','muddy.y','score','confirmed']
expr=['offsetof(__typeof__(net),'+n+')' for n in netfields]+['offsetof(MoleVs,'+n+')' for n in vsfields]+['offsetof(MoleVs,maggie_tick)+sizeof(((MoleVs*)0)->maggie_tick)']
(D/'layout.c').write_text('#include <stddef.h>\n#include "net/mole_network.c"\n#include "vs_game.h"\nconst unsigned short probe_layout[]={'+','.join(expr)+'};\n')
run('avr-gcc','-mmcu=atmega644','-Os','-DVIDEO_MODE=0','-DRAM_TILES_COUNT=1','-DMAX_SPRITES=0','-DVIDEO_MODE_PATH='+str(R/'spi_video/mode'),'-DF_CPU=28636360UL','-DMOLE_UZENET=1','-DMOLE_SPI_VIDEO=1','-DUART=2','-DUART_RX_BUFFER_SIZE=64','-DUART_TX_BUFFER_SIZE=8','-DUN_MINIMAL_STREAM_EXTENSIONS=1','-fdata-sections','-I'+str(R),'-I'+str(R/'net'),'-I'+str(KERNEL),'-c',D/'layout.c','-o',D/'layout.o')
run('avr-objcopy','-O','binary','-j','.rodata.probe_layout',D/'layout.o',D/'layout.bin')
layout=dict(zip(['net.'+n for n in netfields]+['vs.'+n for n in vsfields]+['vs.size'],struct.unpack('<'+'H'*len(expr),(D/'layout.bin').read_bytes())))
run('cc','-std=c99','-O2','-fPIC','-shared','-I'+str(F/'include'),*[F/'src'/('un_'+n+'.c') for n in ('wire','session','endpoint','services','game','client','direct','relay','pace','oob')],F/'tests/relay_crypto.c',R/'tools/vs_module_fixture.c','-lcrypto','-o',D/'peer.so')
lib=C.CDLL(str(D/'peer.so'));lib.module_reset()
apis=[];procs=[];logs=[];acks=[0,0];now=0;missed=[0,0];blanks=[]
def mem(i,name,n=1):
 base,key=name.split('.',1);return apis[i].memory('SRAM',symbols[base]+layout[name],n)
def val(i,name,n=1):return int.from_bytes(mem(i,name,n),'little')
def write(i,name,value,n=1):
 base,key=name.split('.',1);addr=(symbols[base]+layout[name])&4095
 apis[i].command(f'WRITE_MEM SRAM {addr} '+' '.join(map(str,int(value).to_bytes(n,'little'))))
dice=[random.Random(f'{a.seed}/{i}') for i in range(2)];way=[0,0];hold=[0,0]
def buttons(i,field,phase):
 """What one player presses. A pulses pass stage, skill, ready and the handover."""
 if phase==0 and a.seed is not None and val(i,'vs.stage')!=a.seed%16:
  return 0 if field%40>7 else 128 if (val(i,'vs.stage')^a.seed)&3 else 32
 if phase!=3:return 256 if field%30<8 else 0
 if a.seed is None: # move, and dig, grab and attack independently
  return (64 if (field//48+i)%2 else 128)|(256 if field%47==0 else 0)|(1 if field%61==0 else 0)
 if not hold[i]:way[i]=dice[i].choice((16,32,64,128));hold[i]=dice[i].randint(4,28)
 hold[i]-=1
 return way[i]|(256 if dice[i].random()<.25 else 0)|(1 if dice[i].random()<.15 else 0)
def speed(i):return {372:9600,61:57600}.get(int.from_bytes(apis[i].memory('IO',0xc4,2),'little'))
def probe(i,extra='',garble=False):
 q=apis[i].command('NET_PROBE '+extra);assert not q['overrun'],(i,q)
 if q['tx']:assert lib.module_active(i) and speed(i)==lib.module_baud(i),(i,'console sends at',speed(i),'module listens at',lib.module_baud(i),q)
 if garble and q['tx']:q['tx'][len(q['tx'])//2]^=1
 for b in q['tx']:lib.module_byte(i,b,now)
 if not q['pending']:lib.module_drained(i)
 return q
def field_end(i,garble=False):
 ack=lib.module_pin(i,not probe(i,garble=garble)['ready'],now)
 if ack!=acks[i]:acks[i]=ack;probe(i,f'ACK {ack}')
def deliver(i,drop=False):
 data=[]
 while (b:=lib.fixture_take(i))>=0:data.append(b)
 if data and not drop:
  assert speed(i)==lib.module_baud(i),(i,speed(i),data)
  probe(i,'RX '+' '.join(map(str,data)))
 return bool(data)
try:
 for i in range(2):
  directory=D/str(i);directory.mkdir(exist_ok=True);rom=directory/'MOLEMANI.UZE';shutil.copy2(R/'default/spi/MOLEMANI.UZE',rom)
  with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
  (directory/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
  log=(directory/'emulator.log').open('w');logs.append(log)
  proc=subprocess.Popen([str(a.emulator),str(rom)],cwd=directory,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'},stdout=log,stderr=log);procs.append(proc)
  for _ in range(150):
   try:api=Api(port);break
   except OSError:assert proc.poll() is None;time.sleep(.1)
  else:raise RuntimeError('emulator startup')
  apis.append(api);api.command('LOAD_ROM WAIT '+str(rom));api.command(f'RUN_TO {symbols["mole_prepare_begin"]//2}');api.wait()
  assert api.command('AUDIO_DEBUG ENABLE')['built'], 'emulator needs AVR audio tracing'
  api.command('SET_INPUT 0 32 1000000');api.frames(12);api.command('CLEAR_INPUT 0');api.frames(4)
  assert int.from_bytes(api.memory('SRAM',symbols['mode_select_choice'],1),'little')==1,'VS menu selection was not read'
  probe(i,'ON');api.command('STACK_PROBE CLEAR');api.command('SET_INPUT 0 256 1000000')
  # The module watches PA7 from the start: it wants 100 ms of idle before a pulse.
  for _ in range(8):now+=17;api.frames(1);field_end(i)
  api.command('CLEAR_INPUT 0')
  assert val(i,'net.phase')==1,'VS did not enter the network lobby'
  print('boot',i,'error',int.from_bytes(api.memory('SRAM',symbols['live_error'],1),'little'),flush=True)
 dropped=False;noisy=20;moved=(0,0);seeded=[False,False];results=False;check_frames={};equal=0;audio_checked=set();audio_peaks=[];second=0;arena=None
 for field in range(2600+4*a.ticks):
  now+=17
  for i,api in enumerate(apis):
   phase=val(i,'vs.phase');frame=val(i,'vs.frame',4)
   api.command(f'SET_INPUT 0 {buttons(i,field,phase)} 1000000');api.frames(1)
   # Twenty fields of damaged uploads stall the match until inputs are resent.
   garble=i==1 and frame>150 and noisy>0;noisy-=garble;field_end(i,garble)
   assert val(i,'net.phase')!=5,(i,field,'network error',val(i,'net.serial.phase'))
   assert not int.from_bytes(api.memory('SRAM',symbols['live_error'],1),'little'),(i,field,'video error')
   if val(i,'vs.phase')==3:
    arena=val(i,'vs.stage')
    count=int.from_bytes(api.memory('SRAM',symbols['live_missed'],1),'little')
    if count!=missed[i]:missed[i]=count;blanks.append((i,field,val(i,'vs.frame',4)))
    # Inspect AVR PWM writes, not SDL's playback queue: the emulator pumps
    # silence into that queue while debugger-paused between API requests.
    if val(i,'vs.frame',4)>120 and i not in audio_checked:
     assert api.memory('SRAM',symbols['playSong'],1)==b'\x01'
     assert api.memory('SRAM',symbols['current_music'],1)==b'\x04'
     status=api.command('AUDIO_DEBUG STATUS');end=status['first_seq']+status['count']
     seq=end-min(1024,status['count']);samples=[]
     while seq<end:
      events=api.command(f'AUDIO_DEBUG READ {seq} {min(256,end-seq)}')['events']
      assert events, status
      samples.extend(e['value'] for e in events);seq=events[-1]['seq']+1
     assert len(samples)>500,status
     if max(samples)-min(samples)>8:
      run=peak=0
      for sample in samples:
       run=run+1 if sample in (0,255) else 0;peak=max(peak,run)
      assert peak<32,('AVR PWM clipped',peak)
      audio_peaks.append([min(samples),max(samples)]);audio_checked.add(i)
     else:
      # Music can rest. Require actual sound within the next 120 model ticks.
      assert val(i,'vs.frame',4)<240,('silent AVR PWM',status)
   f=val(i,'vs.frame',4)
   if val(i,'net.phase')==4:
    state=api.memory('SRAM',symbols['vs'],layout['vs.size'])
    if f in check_frames and i!=check_frames[f][0]:assert state==check_frames[f][1],(field,f,'state divergence');equal+=1
    else:check_frames[f]=(i,state)
  lib.fixture_poll(now)
  for i in range(2):
   lose=i==0 and val(0,'vs.frame',4)>80 and not dropped
   if deliver(i,lose) and lose:dropped=True
  frames=[val(i,'vs.frame',4) for i in range(2)]
  if min(frames)>moved[0]:moved=(min(frames),field)
  assert not frames[0] or field-moved[1]<300,(field,frames,'match stalled')
  # Force only timer expiration, on both copies, after enough real ticks. Host
  # tests independently run full 60-second rounds on all sixteen arenas.
  if min(frames)>a.ticks and not seeded[0] and all(val(i,'vs.phase')==3 for i in range(2)):
   expiry=max(frames)+8
   for i in range(2):write(i,'vs.seconds',1,2);write(i,'vs.subsecond',60-(expiry-frames[i]))
   check_frames.clear();seeded[0]=True
  if seeded[0] and not second and all(val(i,'vs.round')==1 and val(i,'vs.phase')==3 for i in range(2)):
   second=min(frames)+(0 if a.seed is None else a.ticks)
  if second and min(frames)>=second and not seeded[1]:
   expiry=max(frames)+8
   for i in range(2):write(i,'vs.seconds',1,2);write(i,'vs.subsecond',60-(expiry-frames[i]))
   check_frames.clear();seeded[1]=True
  if all(val(i,'vs.phase')==5 for i in range(2)):results=True;break
  if field%100==0:print('fields',field,'ticks',frames,'net',[val(i,'net.phase') for i in range(2)],'vs',[val(i,'vs.phase') for i in range(2)],flush=True)
 assert results and all(seeded) and dropped and not noisy and equal>100 and audio_checked=={0,1}
 assert all(lib.fixture_checks(i)>=2 and not lib.fixture_desync(i) for i in range(2))
 # Exit through synchronized Start+Select, complete the actual UART CANCEL,
 # then re-enter VS without repeating the PA7 login pulse or the baud change.
 for field in range(120):
  now+=17
  for i,api in enumerate(apis):
   api.command('SET_INPUT 0 12 1000000');api.frames(1);field_end(i)
  lib.fixture_poll(now)
  for i in range(2):deliver(i)
  if all(val(i,'net.phase')==0 for i in range(2)):break
 assert all(val(i,'net.phase')==0 and lib.fixture_cancels(i)==1 for i in range(2)),[(val(i,'net.phase'),val(i,'net.serial.phase'),val(i,'vs.phase'),lib.fixture_cancels(i),lib.fixture_opcode(i)) for i in range(2)]
 for api in apis:api.command('CLEAR_INPUT 0');api.frames(8)
 for api in apis:api.command('SET_INPUT 0 256 1000000')
 rejoined=False
 for field in range(120):
  now+=17
  for i,api in enumerate(apis):api.frames(1);field_end(i)
  lib.fixture_poll(now)
  for i in range(2):deliver(i)
  if all(val(i,'net.phase')==4 for i in range(2)):rejoined=True;break
 assert rejoined and all(lib.module_logins(i)==1 and lib.module_baud(i)==57600 for i in range(2))
 # A module that falls silent ends the match after five seconds, not before.
 for api in apis:api.command('CLEAR_INPUT 0')
 for field in range(340):
  now+=17
  for i,api in enumerate(apis):
   api.frames(1);api.command('NET_PROBE') # nobody is listening
   if field<280:assert val(i,'net.phase')==4,(i,field,'gave up early')
 assert all(val(i,'net.phase')==5 and val(i,'net.error')==3 for i in range(2)),[(val(i,'net.phase'),val(i,'net.error')) for i in range(2)]
 stacks=[api.command('STACK_PROBE') for api in apis];gaps=[q['minimum_sp']+1-symbols['__bss_end'] for q in stacks];assert min(gaps)>0,gaps
 assert len(audio_checked)==2, 'both AVR mixers must produce audio'
 report=dict(passed=not blanks,seed=a.seed,arena=arena,ticks=frames,paired_states=equal,rounds=2,lost_event_recovered=dropped,damaged_uploads_recovered=not noisy,logins=[lib.module_logins(i) for i in range(2)],baud=[lib.module_baud(i) for i in range(2)],checks=[lib.fixture_checks(i) for i in range(2)],uart_overruns=0,missed_play_frames=blanks,cancel_rejoin=rejoined,silent_module_ends_match=True,stack_gap=gaps,vs_audio_peaks=audio_peaks,audio_method='AVR PWM writes; independent of paused SDL playback queue',hardware_tested=False)
 report['rom_sha256']=hashlib.sha256((D/'0/MOLEMANI.UZE').read_bytes()).hexdigest()
 (D/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
 # Checked last, so that one blank field cannot hide the results above.
 assert not blanks,('missed video deadlines: console, field, game frame',blanks)
finally:
 for api in apis:api.close()
 for proc in procs:
  proc.terminate()
  try:proc.wait(timeout=5)
  except subprocess.TimeoutExpired:proc.kill();proc.wait()
 for log in logs:log.close()
