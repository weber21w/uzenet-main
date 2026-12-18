from emulator_fixture import startup_info
"""Native playback clock, exact movie pixels, preload bytes, skip and low-water recovery."""
import hashlib,json,shutil,socket,struct,subprocess,sys,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
mode='skip' if '--skip' in sys.argv else 'pressure' if '--pressure' in sys.argv else 'full'
RUN=O/('commercial-'+mode);RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
m=json.loads((O/'commercial.json').read_text());audio=json.loads((O/'audio.json').read_text());pack=(O/'MK.ALL').read_bytes()
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:shutil.copy2(src,dst)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=proc=None;report=dict(passed=False,mode=mode,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest())
try:
 proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def read(n,k=1):return api.memory('SRAM',sym[n],k)
 def num(n,k=1):return int.from_bytes(read(n,k),'little')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def state():return dict(zip(('loaded','shown','start','dropped','resident','part','skipped'),struct.unpack('<4HIBB',api.memory('SRAM',sym['bounds']+512,14))))
 run('commercial_started');start=api.command('READ_REGS')['cycle'];report['startup_seconds']=start/28636360
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*32))
 if mode=='pressure':
  tick=(state()['start']-20)&65535;api.command(f'WRITE_MEM SRAM {(sym["bounds"]+516)&4095} {tick&255} {tick>>8}')
 api.command('AUDIO_DEBUG ENABLE');api.command('AUDIO_DEBUG CLEAR')
 samples=0;shown=[];max_sync_error=0;audible=False
 while state()['shown']<m['frames']-1:
  run('commercial_presented');st=state();frame=st['shown'];shown.append(frame)
  assert num('walk_missed')==0 and num('walk_error')==0,(st,num('walk_missed'),num('walk_error'))
  assert num('audio_music_underruns')==0,('commercial audio underrun',st)
  assert num('audio_commercial')==1
  if frame%15==0 or frame==m['frames']-1:
   base=m['queue_base']+(frame%m['queue_frames'])*m['frame_bytes'];expected=pack[m['disk']+frame*m['packet_bytes']:][:m['frame_bytes']]
   assert api.memory('SPIRAM',base,m['frame_bytes'])==expected,('movie packet',frame)
   assert read('walk_palette',16)==expected[:16]
   rows=read('walk_scanrows',387)
   assert [int.from_bytes(rows[y*3:y*3+3],'big') for y in range(128)]==[base+(10112 if y<4 or y>=124 else 512+(y-4)*80) for y in range(128)]
   sound=(O/'COMMERCIAL.AD4').read_bytes()[frame*506:(frame+1)*506]
   assert api.memory('SPIRAM',m['audio_slot']+frame*506,506)==sound
   consumed=num('music_pos',4)-m['audio_slot']-(num('audio_music_head')-num('audio_music_tail'))%192
   ticks=(num('vsync_counter',2)-st['start'])&65535
   if mode!='pressure':
    error=abs(consumed-ticks*253/2);max_sync_error=max(max_sync_error,error);assert error<254,('A/V clock',error,frame)
   samples+=1
  if frame==30:
   values=[e['value'] for e in api.command('AUDIO_DEBUG READ')['events']];audible=bool(values) and max(values)-min(values)>16;assert audible,'commercial PWM is silent'
  if frame%75==0:print(mode,st,flush=True)
  if mode=='skip' and frame>=30:
   api.command('SET_INPUT 1 8 3600');break
 run('commercial_finished');end=api.command('READ_REGS')['cycle'];st=state();elapsed=((end-start)&0xffffffff)/28636360
 assert num('audio_music_underruns')==0 and num('spiram_adpcm_music_active')==0
 assert num('walk_missed')==0 and api.memory('SRAM',guard,32)==bytes([165])*32,'raster or stack guard'
 assert st['resident']<=m['resident_bytes'] and num('boot_loaded',4)==st['resident']
 if mode=='full':assert abs(elapsed-m['playback_seconds'])<.15 and st['dropped']==0,(elapsed,st)
 if mode=='pressure':assert st['skipped']&2 and st['resident']<m['resident_bytes'] and st['dropped']==4,st
 if mode=='skip':assert st['skipped']&1 and elapsed<5,st
 front=(O/'FRONT.DAT').read_bytes();sound=(O/'AUDIO.DAT').read_bytes()[:audio['resident_bytes']]
 n=min(len(front),st['resident']);assert api.memory('SPIRAM',0,n)==front[:n]
 if st['resident']>len(front):
  n=st['resident']-len(front);assert api.memory('SPIRAM',audio['base'],n)==sound[:n]
 run('mk_front_ready');assert num('mk_front_state')==1 and num('mk_audio_loaded')==1
 assert api.memory('SPIRAM',0,len(front))==front,'frontend preload/fallback'
 assert api.memory('SPIRAM',audio['base'],len(sound))==sound,'audio preload/fallback'
 api.frames(12);assert num('mk_front_state')==1,'held skip must not confirm title'
 assert num('walk_missed')==0 and num('mk_audio_underflows')==0
 report.update(passed=True,elapsed_seconds=elapsed,frames_presented=len(shown)+1,packet_samples=samples,preloaded_bytes=st['resident'],deferred_bytes=m['resident_bytes']-st['resident'],dropped_frames=st['dropped'],skipped_flags=st['skipped'],title_handoff=True,exact_preload_bytes=True,missed_video_deadlines=0,stack_guard=True,audio_underflows=0,audible_pwm=audible,max_audio_sync_error_ms=max_sync_error/7590*1000)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/f'commercial-{mode}-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
