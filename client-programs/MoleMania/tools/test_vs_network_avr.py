#!/usr/bin/env python3
"""Two actual AVR ROMs + real UzeNet v4 ESP endpoints on a private UART link.
Run under Linux/WSL. No live service, credentials, or hardware are contacted.
Requires the existing Amoebax UART/stack/PWM-trace CUzeBox test build, AVR tools,
and UzeNet custom-firmware source (override both paths on the command line).
"""
import argparse,ctypes as C,hashlib,json,os,re,shutil,socket,struct,subprocess,time
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator',type=Path,default=R.parent/'Amoebax/default/network-test/emulator/cuzebox')
p.add_argument('--firmware',type=Path,default=Path('/mnt/c/uzenet-master/custom-firmware'))
p.add_argument('--out',type=Path,help='scratch directory, optionally on a RAM-backed filesystem')
a=p.parse_args();F=a.firmware;D=(a.out or R/'build/vs-network').resolve();D.mkdir(parents=True,exist_ok=True)
from spi_emulator_api import Api as BaseApi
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
symbols={re.sub(r'\.lto_priv\.\d+$','',v[2]):int(v[0],16)&65535 for line in (R/'default/spi/MoleMania.sym').read_text().splitlines() if len(v:=line.split())==3}
netfields=['phase','serial.phase','have_pad','seat','serial.pending','serial.length']
vsfields=['phase','frame','round','seconds','subsecond','muddy.x','muddy.y','score','confirmed']
expr=['offsetof(__typeof__(net),'+n+')' for n in netfields]+['offsetof(MoleVs,'+n+')' for n in vsfields]+['offsetof(MoleVs,maggie_tick)+sizeof(((MoleVs*)0)->maggie_tick)']
(D/'layout.c').write_text('#include <stddef.h>\n#include "net/mole_network.c"\n#include "vs_game.h"\nconst unsigned short probe_layout[]={'+','.join(expr)+'};\n')
run('avr-gcc','-mmcu=atmega644','-Os','-DVIDEO_MODE=0','-DRAM_TILES_COUNT=1','-DMAX_SPRITES=0','-DVIDEO_MODE_PATH='+str(R/'spi_video/mode'),'-DF_CPU=28636360UL','-fdata-sections','-I'+str(R),'-I'+str(R.parents[1]/'kernel'),'-c',D/'layout.c','-o',D/'layout.o')
run('avr-objcopy','-O','binary','-j','.rodata.probe_layout',D/'layout.o',D/'layout.bin')
layout=dict(zip(['net.'+n for n in netfields]+['vs.'+n for n in vsfields]+['vs.size'],struct.unpack('<'+'H'*len(expr),(D/'layout.bin').read_bytes())))
run('cc','-std=c99','-O2','-fPIC','-shared','-I'+str(F/'include'),*[F/'src'/('un_'+n+'.c') for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],F/'tests/relay_crypto.c',R/'tools/vs_peer_fixture.c','-lcrypto','-o',D/'peer.so')
lib=C.CDLL(str(D/'peer.so'));lib.fixture_reset()
def record(kind,payload):
 data=bytes([kind])+bytes(payload);crc=0
 for b in data:
  crc^=b
  for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
 return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([crc]))+bytes([126])
apis=[];procs=[];logs=[];entered=[False,False];ack=[0,0];now=0
at_step=[0,0];at_buf=[bytearray(),bytearray()];at_replies=[[],[]]
at_commands=[b'+++',b'AT\r\n',b'AT+UART_CUR=57600,8,1,0,0\r\n',b'AT\r\n',b'AT+CIPSEND\r\n']
def mem(i,name,n=1):
 base,key=name.split('.',1);return apis[i].memory('SRAM',symbols[base]+layout[name],n)
def val(i,name,n=1):return int.from_bytes(mem(i,name,n),'little')
def write(i,name,value,n=1):
 base,key=name.split('.',1);addr=(symbols[base]+layout[name])&4095
 apis[i].command(f'WRITE_MEM SRAM {addr} '+' '.join(map(str,int(value).to_bytes(n,'little'))))
def probe(i,extra=''):
 q=apis[i].command('NET_PROBE '+extra);assert not q['overrun'],(i,q)
 for b in q['tx']:
  if at_step[i]<5:
   divider=int.from_bytes(apis[i].memory('IO',0xc4,2),'little');assert divider==(372 if at_step[i]<3 else 61)
   at_buf[i].append(b);expected=at_commands[at_step[i]];assert expected.startswith(at_buf[i]),(i,at_step[i],bytes(at_buf[i]))
   if bytes(at_buf[i])==expected:
    if at_step[i] in (1,3):at_replies[i].extend(b'\r\nOK\r\n')
    elif at_step[i]==4:at_replies[i].extend(b'\r\nOK\r\n>')
    at_step[i]+=1;at_buf[i].clear()
  else:lib.fixture_byte(i,b,now)
 return q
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
  probe(i,'ON');api.command('STACK_PROBE CLEAR');api.command('SET_INPUT 0 256 1000000');api.frames(8);api.command('CLEAR_INPUT 0')
  assert val(i,'net.phase')==1,'VS did not enter the network lobby'
  print('boot',i,'error',int.from_bytes(api.memory('SRAM',symbols['live_error'],1),'little'),flush=True)
 dropped=False;matched=0;seeded=[False,False];results=False;check_frames={};equal=0;audio_checked=set();audio_peaks=[]
 for field in range(2600):
  now+=17
  for i,api in enumerate(apis):
   phase=val(i,'vs.phase');frame=val(i,'vs.frame',4)
   # A pulses pass stage/skill/ready and the round handover. In combat the
   # players move and exercise digging/grabbing/hoe attacks independently.
   keys=(256 if field%30<8 else 0)
   if phase==3:
    keys=(64 if (field//48+i)%2 else 128)|(256 if field%47==0 else 0)|(1 if field%61==0 else 0)
   api.command(f'SET_INPUT 0 {keys} 1000000');api.frames(1);probe(i)
   if at_replies[i]:reply=at_replies[i];at_replies[i]=[];probe(i,'RX '+' '.join(map(str,reply)))
   if val(i,'net.serial.phase')==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
   if ack[i] and field>=ack[i] and not entered[i]:
    probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,7,6,40]))));entered[i]=True
   assert val(i,'net.phase')!=5,(i,field,'network error',val(i,'net.serial.phase'))
   assert not int.from_bytes(api.memory('SRAM',symbols['live_error'],1),'little'),(i,field,'video error')
   if val(i,'vs.phase')==3:
    assert not int.from_bytes(api.memory('SRAM',symbols['live_missed'],1),'little'),(i,field,'missed video deadline')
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
   data=[]
   while (b:=lib.fixture_take(i))>=0:data.append(b)
   if data:
    if i==0 and val(0,'vs.frame',4)>80 and not dropped:dropped=True
    else:probe(i,'RX '+' '.join(map(str,data)))
  frames=[val(i,'vs.frame',4) for i in range(2)]
  # Force only timer expiration on both copies after >300 real ticks. Host
  # tests independently run full 60-second rounds on all sixteen arenas.
  if min(frames)>260 and not seeded[0] and all(val(i,'vs.phase')==3 for i in range(2)):
   expiry=max(frames)+8
   for i in range(2):write(i,'vs.seconds',1,2);write(i,'vs.subsecond',60-(expiry-frames[i]))
   check_frames.clear();seeded[0]=True
  if seeded[0] and not seeded[1] and all(val(i,'vs.round')==1 and val(i,'vs.phase')==3 for i in range(2)):
   expiry=max(frames)+8
   for i in range(2):write(i,'vs.seconds',1,2);write(i,'vs.subsecond',60-(expiry-frames[i]))
   check_frames.clear();seeded[1]=True
  if all(val(i,'vs.phase')==5 for i in range(2)):results=True;break
  if field%100==0:print('fields',field,'ticks',frames,'net',[val(i,'net.phase') for i in range(2)],'vs',[val(i,'vs.phase') for i in range(2)],flush=True)
 assert results and all(seeded) and dropped and equal>100 and at_step==[5,5] and audio_checked=={0,1}
 assert all(lib.fixture_checks(i)>=2 and not lib.fixture_desync(i) for i in range(2))
 # Exit through synchronized Start+Select, complete the actual UART CANCEL,
 # then re-enter VS without repeating the AT bootstrap or PA7 entry pulse.
 for field in range(120):
  now+=17
  for i,api in enumerate(apis):
   api.command('SET_INPUT 0 12 1000000');api.frames(1);probe(i)
  lib.fixture_poll(now)
  for i in range(2):
   data=[]
   while (b:=lib.fixture_take(i))>=0:data.append(b)
   if data:probe(i,'RX '+' '.join(map(str,data)))
  if all(val(i,'net.phase')==0 for i in range(2)):break
 assert all(val(i,'net.phase')==0 and lib.fixture_cancels(i)==1 for i in range(2)),[(val(i,'net.phase'),val(i,'net.serial.phase'),val(i,'vs.phase'),lib.fixture_cancels(i),lib.fixture_opcode(i)) for i in range(2)]
 for api in apis:api.command('CLEAR_INPUT 0');api.frames(8)
 for api in apis:api.command('SET_INPUT 0 256 1000000')
 rejoined=False
 for field in range(120):
  now+=17
  for i,api in enumerate(apis):api.frames(1);probe(i)
  lib.fixture_poll(now)
  for i in range(2):
   data=[]
   while (b:=lib.fixture_take(i))>=0:data.append(b)
   if data:probe(i,'RX '+' '.join(map(str,data)))
  if all(val(i,'net.phase')==4 for i in range(2)):rejoined=True;break
 assert rejoined and at_step==[5,5]
 assert lib.fixture_forced_wait()
 stacks=[api.command('STACK_PROBE') for api in apis];gaps=[q['minimum_sp']+1-symbols['__bss_end'] for q in stacks];assert min(gaps)>0,gaps
 assert len(audio_checked)==2, 'both AVR mixers must produce audio'
 report=dict(passed=True,ticks=frames,paired_states=equal,rounds=2,lost_reply_recovered=dropped,at_bootstrap=True,baud=57600,checks=[lib.fixture_checks(i) for i in range(2)],uart_overruns=0,missed_play_frames=0,check_wait=True,cancel_rejoin=rejoined,stack_gap=gaps,vs_audio_peaks=audio_peaks,audio_method='AVR PWM writes; independent of paused SDL playback queue',hardware_tested=False)
 report['rom_sha256']=hashlib.sha256((D/'0/MOLEMANI.UZE').read_bytes()).hexdigest()
 (D/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
finally:
 for api in apis:api.close()
 for proc in procs:
  proc.terminate()
  try:proc.wait(timeout=5)
  except subprocess.TimeoutExpired:proc.kill();proc.wait()
 for log in logs:log.close()
