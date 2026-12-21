"""Native DAC cadence, all resampled effects and two-lane gameplay stress.

Debugger fixtures exercise real AudioPlay calls; no FIFO or SPI media injected.
"""
from pathlib import Path
import collections,hashlib,json,math,os,re,socket,subprocess,sys,time
R=Path(__file__).resolve().parents[1];O=R/'build/vsync-audio/native-effects';O.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(R.parent/'SFA2/tools'));from emulator_api import Api
sys.path.insert(0,str(R/'tools'));from build_sfx_vsync import assets
from adpcm_codec import decode_precedent
_,rows,raws=assets();sym={v[-1]:int(v[0],16)&65535 for l in (R/'default/Barbarian.sym').read_text().splitlines() if len(v:=l.split())==3}
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',(R/'Barbarian.h').read_text(),re.S)[0];fields={};size=0
for kind,name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;',state):n={'s8':1,'s16':2,'u16':2,'s32':4}[kind];fields[name]=(size,n);size+=n
rom=(R/'default/BARBARIN.UZE').read_bytes();(O/'BARBARIN.UZE').write_bytes(rom);(O/'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
proc=subprocess.Popen(['/home/datastream/dev/cuzebox-ex/cuzebox','--headless','--paused','--config',str(O/'config.cfg'),'--api-port',str(port),str(O/'BARBARIN.UZE')],cwd=O,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
saved=json.loads((O/'results.json').read_text()) if '--stress-only' in sys.argv else None
api=None;report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest(),effects=[],cadence=[])
if saved:
 assert saved['rom_sha256']==report['rom_sha256'] and len(saved['effects'])==24 and all(e['dac_exact'] for e in saved['effects'])
 report['effects']=saved['effects']
try:
 for _ in range(100):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 def read(n,count=1,i=0):return api.memory('SRAM',sym[n]+i,count)
 def put(n,v,i=0):api.command(f'WRITE_MEM SRAM {(sym[n]+i)&4095} {v}')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def fixture(reset=False,**values):
  data=bytearray(size) if reset else bytearray(read('barb',size))
  for n,v in values.items():at,count=fields[n];data[at:at+count]=v.to_bytes(count,'little',signed=v<0)
  api.command(f'WRITE_MEM SRAM {sym["barb"]&4095} '+' '.join(map(str,data)))
 capturing=False;events=[];seq=0
 def drain():
  global seq
  status=api.command('AUDIO_DEBUG STATUS');end=status['first_seq']+status['count']
  assert seq>=status['first_seq'],status
  while seq<end:
   packet=api.command(f'AUDIO_DEBUG READ {seq} 256');events.extend(packet['events']);seq=packet['next_seq']
 def frames(n):
  while n:
   take=min(n,8);api.frames(take);n-=take
   if capturing:drain()
 def trace_start():
  global capturing,events,seq
  events=[];seq=0;capturing=True;api.command('AUDIO_DEBUG CLEAR');api.command('AUDIO_DEBUG ENABLE')
 def trace_end(name,frames=None):
  global capturing
  api.command('AUDIO_DEBUG DISABLE');drain();capturing=False
  intervals=collections.Counter((b['cycle']-a['cycle'])&0xffffffff for a,b in zip(events,events[1:]));assert set(intervals)=={1820},(name,intervals)
  if frames is not None:assert len(events)==frames*262,(name,len(events))
  report['cadence'].append(dict(name=name,samples=len(events),intervals=dict(intervals)))
  return bytes(e['value'] for e in events)
 trace_start();frames(8);trace_end('startup')
 # Load score/effects via real SD boot, then title/menu and actual scene load.
 api.command('SET_INPUT 1 16 2000');trace_start();frames(188);trace_end('asset-loading',188)
 frames(412);trace_start();frames(4);trace_end('title',4)
 api.command('SET_INPUT 1 0 1');api.command('SET_INPUT 0 1 3');trace_start();frames(16);trace_end('scene-loading',16)
 api.command('SET_INPUT 0 0 1');frames(90)
 gain=int(re.search(r'#define BARB_AUDIO_SFX_GAIN\s+(\d+)',(R/'platform/audio.h').read_text())[1])
 for sample,row in ([] if saved else enumerate(rows)):
  slot=sample&1;put('barbFrontend',0);put('menuDirty',0);run('BarbarianTick');fixture(GOTOU=16,partie=2,demo=0,IA=0,randSeed=1234)
  run('AudioPlay');assert api.command('READ_REGS')['regs'][22]==21
  for i in (0,1):
   put('spiram_adpcm_sfx_active',2 if i!=slot else 0,i);put('spiram_adpcm_sfx_volume',0,i)
   put('channels',1 if i==slot else 2,i);put('audio_sfx_head',read('audio_sfx_tail',i=i)[0],i);put('audio_sfx_underruns',0,i)
  put('barbSidEnabled',0);put('spiram_adpcm_music_volume',0)
  api.command('WRITE_REG R24 1');api.command(f'WRITE_REG R22 {sample}');api.command('WRITE_REG R20 0')
  trace_start();api.command('STEP_OUT');api.wait()
  assert int.from_bytes(read('barbAudioStarts',2,slot*2),'little')==row['start']
  assert int.from_bytes(read('barbAudioLengths',2,slot*2),'little')==row['decoded']
  put('barbFrontend',2);put('menuDirty',0);put('spiram_adpcm_sfx_active',0,1-slot);put('spiram_adpcm_sfx_volume',0,1-slot)
  frames(math.ceil(row['samples']/262)+5);samples=trace_end(row['name'])
  expected=bytes(128+v*gain//256-gain//2 for v in decode_precedent(raws[sample],2,row['samples']))
  at=samples.find(expected);assert at>=0,(row['name'],'DAC mismatch',len(samples),len(expected))
  assert all(v==128 for v in samples[at+len(expected):]),(row['name'],'nonneutral tail')
  assert read('audio_sfx_underruns',i=slot)==b'\0',(row['name'],'underrun')
  report['effects'].append(dict(name=row['name'],lane=slot,samples=len(expected),dac_exact=True,neutral_tail=True,underruns=0))
  print(row['name'],'PASS',flush=True)
 # Seed valid producer controls for a persistent two-lane stress fixture.
 # All AudioPlay IDs are checked above; FIFO bytes and SPI media are untouched.
 # Existing rollback sound suppression prevents game events replacing the loops.
 put('barbFrontend',0);put('barbSidEnabled',1);put('spiram_adpcm_music_volume',32);run('BarbarianTick')
 fixture(reset=True,frame=1000,temps=1000,chrono=1000,partie=2,jeu=1,GOTOU=0,xA=12,xB=25,yFA=15,yFB=15,sens=6,vieA=12,vieB=12,lancerfin=1,chronometre=45,reftemps=1000,reftempsB=1000,xSPRt=400)
 frames(30)
 put('barbNetReplaying',1)
 for slot,sample in enumerate((16,21)):
  row=rows[sample]
  put('spiram_adpcm_sfx_active',0,slot);put('spiram_adpcm_sfx_volume',0,slot)
  put('audio_sfx_head',read('audio_sfx_tail',i=slot)[0],slot)
  for n,v in [('barbAudioStarts',row['start']),('barbAudioPositions',row['start']),('barbAudioLengths',row['decoded']),('barbAudioRemaining',row['decoded'])]:
   for byte in (0,1):put(n,(v>>(byte*8))&255,slot*2+byte)
  put('audioHuffLeft',0,slot);put('barbAudioRepeats',1,slot);put('audio_sfx_eof',0,slot)
  put('spiram_adpcm_sfx_pending_volume',gain,slot);put('spiram_adpcm_sfx_active',2,slot)
 frames(8)
 assert read('barbAudioRepeats',2)==b'\1\1'

 for n,count in [('audio_music_underruns',1),('audio_sfx_underruns',2)]:
  for i in range(count):put(n,0,i)
 bottom=sym['__bss_end'];top=api.command('READ_REGS')['sp']-16
 for at in range(bottom,top,128):api.command(f'WRITE_MEM SRAM {at&4095} '+' '.join(['165']*min(128,top-at)))
 api.command('PROFILE CLEAR');api.command('PROFILE ON');frames(1200);api.command('PROFILE OFF')
 flags=read('audio_music_underruns')+read('audio_sfx_underruns',2);assert flags==bytes(3),flags
 report['stress_flags']=dict(active=list(read('spiram_adpcm_sfx_active',2)),repeat=list(read('barbAudioRepeats',2)),replaying=list(read('barbNetReplaying')))
 assert read('spiram_adpcm_sfx_active',2)==b'\1\1',report['stress_flags']
 assert read('barbAudioRepeats',2)==b'\1\1',list(read('barbAudioRepeats',2))
 changed=[i for i,v in enumerate(api.memory('SRAM',bottom,top-bottom)) if v!=165];margin=min(changed) if changed else top-bottom;assert margin>=64,margin
 hits={n:api.command(f'READ_PROFILE {sym[n]//2} 1')['samples'][0]['hits'] for n in ('pf_read','pf_lseek','BarbarianRenderFrame','AudioReadSfx','AudioPlay')}
 report['stress_diagnostics']=dict(hits=hits,active=list(read('spiram_adpcm_sfx_active',2)),repeat=list(read('barbAudioRepeats',2)))
 assert hits['AudioPlay']==0,hits
 assert hits['pf_read']==hits['pf_lseek']==0 and hits['BarbarianRenderFrame']>900 and hits['AudioReadSfx']>9000,hits
 trace_start();frames(8);trace_end('two-effects-gameplay',8)
 report['stress']=dict(fields=1200,underruns=list(flags),stack_clearance=margin,hits=hits);report['passed']=True
 print(report['stress'],flush=True)
finally:
 (O/'results.json').write_text(json.dumps(report,indent=2)+'\n')
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
