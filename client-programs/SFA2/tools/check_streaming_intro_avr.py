"""Actual AVR streaming intro: packets, resident assets, audio and sync edges."""
import argparse,collections,hashlib,json,os,socket,struct,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);p.add_argument('--skip-after',type=int);a0=p.parse_args();O=a0.build.resolve();name='intro-natural'if a0.skip_after is None else'intro-skip-immediate'if a0.skip_after==0 else'intro-skip';D=O/name;D.mkdir(exist_ok=True)
rom=D/'SFA2.uze';rom.unlink(missing_ok=True);os.link(O/'SFA2.uze',rom)
sym={v[-1]:int(v[0],16)&65535 for l in(O/'SFA2-walk.sym').read_text().splitlines()if len(v:=l.split())in(3,4)};m=json.loads((O/'assets.json').read_text());pack=(O/'SFA2.DAT').read_bytes();samples=[];widths=collections.Counter();intervals=collections.Counter();report={'passed':False}
with socket.socket()as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ResidentBootloader=0\nApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
log=(D/'emulator.log').open('w');proc=subprocess.Popen([str(O/'cuzebox-net'),str(rom)],cwd=D,env=dict(os.environ,SDL_VIDEODRIVER='offscreen',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log);api=None
try:
 for _ in range(150):
  try:api=Api(port,False);break
  except OSError:assert proc.poll()is None;time.sleep(.05)
 assert api
 def get(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def pc():return api.command('READ_REGS')['pc']&0x7fff
 def state():return dict(zip(('loaded','shown','start','dropped','resident','part','skipped'),struct.unpack('<4HIBB',api.memory('SRAM',sym['bounds']+512,14))))
 def run(label):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait(180)
 def trace():
  st=api.command('LOGIC_TRACE STATUS');seq=st['first_seq'];end=seq+st['count'];events=[]
  while seq<end:
   v=api.command(f'LOGIC_TRACE READ {seq} 300');seq=v['next_seq'];events+=v['events']
  falls=[e['abs_cycle']for e in events if e['value']==0];intervals.update((b-a)&0xffffffff for a,b in zip(falls,falls[1:]));widths.update((b['abs_cycle']-a['abs_cycle'])&0xffffffff for a,b in zip(events,events[1:])if a['value']==0 and b['value']==1)
  assert set(intervals)<={910,1820}and set(widths)<={68,136,774},(intervals,widths)
 def packet(st):
  frame=st['shown'];base=0x10000+frame%32*10240;expected=pack[m['archive_fmv']+frame*12800:m['archive_fmv']+frame*12800+10240]
  assert api.memory('SPIRAM',base,10240)==expected,('packet',frame)
  rows=api.memory('SRAM',get('walk_scanstart',2),118*3)
  assert [int.from_bytes(rows[y*3:y*3+3],'big')for y in range(118)]==[base+544+y*80 for y in range(118)],('pointers',frame)
 api.command('LOAD_ROM WAIT '+str(rom));run('intro_started')
 if 'sd_cache_state'in sym:assert get('sd_cache_state')==0,'cache still owns intro state'
 api.command('SET_INPUT 0 0 6000');api.command('BREAK SET '+str(sym['intro_finished']//2));api.command('STACK_PROBE CLEAR');packet(state());api.command('LOGIC_TRACE MASK 4')
 for second in range(60):
  if a0.skip_after is not None and second>=a0.skip_after:api.command('SET_INPUT 0 8 120')
  api.command('LOGIC_TRACE CLEAR');api.command('LOGIC_TRACE ENABLE');api.frames(2);trace();api.command('LOGIC_TRACE DISABLE')
  if pc()!=sym['intro_finished']//2:api.frames(58)
  if pc()!=sym['intro_finished']//2:run('intro_presented')
  st=state();samples.append(st);packet(st)
  assert get('walk_error')==get('walk_missed')==get('audio_music_underruns')==0
  if 'sd_cache_state'in sym:assert get('sd_cache_state')==0,'cache enabled during intro playback'
  print(second,st,flush=True)
  if pc()==sym['intro_finished']//2:break
 else:raise AssertionError('intro did not hand off')
 assert st['shown']==m['fmv_frames']-1 and st['dropped']==0,st
 assert get('loaded_music')==21 and get('spiram_adpcm_music_active'),('live title call',get('loaded_music'))
 stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-sym['__bss_end'];assert stack['gap_bytes']>=32,stack
 # The startup path preloads the first four ranges, then movie packets fill
 # one contiguous resident prefix. Skips deliberately defer the remaining tail.
 for source,dest,n in m['boot_plan'][:4]:assert api.memory('SPIRAM',dest,n)==pack[source:source+n],('startup resident',dest)
 left=st['resident']
 for source,dest,n in m['boot_plan'][4:]:
  count=min(n,left)
  if count:assert api.memory('SPIRAM',dest,count)==pack[source:source+count],('movie resident prefix',dest,count)
  left-=count
 assert not left
 api.command('BREAK CLEAR ALL');run('walk_presented');assert get('game_menu')==2 and get('walk_load_bytes',4)==0 and get('boot_loaded',4)==st['resident']
 report.update(passed=True,skip_after_seconds=a0.skip_after,samples=samples,packet_bytes_exact=True,scanout_pointers_exact=True,resident_prefix_exact=True,live_title_call=True,audio_underruns=0,sync_intervals=dict(intervals),sync_widths=dict(widths),stack=stack,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),hardware_tested=False)
finally:
 if api:api.close()
 proc.terminate();proc.wait();log.close();(O/(name+'-checks.json')).write_text(json.dumps(report,indent=2)+'\n')
