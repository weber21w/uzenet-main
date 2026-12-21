"""Validate live movie packets, resident preload and the title handoff."""
import json,hashlib,socket,subprocess,time,shutil,struct,os
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'stream-test';D.mkdir(exist_ok=True)
shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes()
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=proc=None;report=dict(passed=False);samples=[]
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def state():return dict(zip(('loaded','shown','start','dropped','resident','part','skipped'),struct.unpack('<4HIBB',api.memory('SRAM',sym['bounds']+512,14))))
 api.command('LOAD_ROM WAIT '+(D/'SFA2.uze').as_posix())
 api.command(f'RUN_TO {sym["intro_started"]//2}');api.wait()
 report['startup_seconds']=api.command('READ_REGS')['cycle']/28636360
 print('started',report['startup_seconds'],state(),flush=True)
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*32))
 skip=int(os.environ.get('INTRO_SKIP_AFTER','0'))
 pressure=bool(int(os.environ.get('INTRO_BUFFER_PRESSURE','0')))
 expected_drops=0
 if pressure:
  # Simulate five movie frames consumed while SD made no progress.
  # This intentionally skips frames 1..4, then verifies no further drops.
  original_start=state()['start'];start=(original_start-20)&65535
  api.command(f'WRITE_MEM SRAM {(sym["bounds"]+516)&4095} {start&255} {start>>8}')
  api.command('STEP_INTO');api.command(f'RUN_TO {sym["intro_presented"]//2}');api.wait()
  expected_drops=4;assert state()['dropped']==expected_drops
  api.command('STEP_INTO');api.command(f'RUN_TO {sym["pf_lseek"]//2}');api.wait()
  assert state()['skipped']==2,'low-water trigger did not defer assets'
  # Restore the real audio clock after exercising the queue-depletion branch.
  api.command(f'WRITE_MEM SRAM {(sym["bounds"]+516)&4095} {original_start&255} {original_start>>8}')
 for second in range(60):
  skipping=skip and second==max(0,skip)
  if skipping:api.command('SET_INPUT 0 8 3600')
  # Stop exactly at the handoff, before the compositor reuses the scratch.
  if not skipping:api.command('STEP_INTO');api.frames(60)
  # Sample the published boundary, not a partial address-table update during
  # blanking. Scanout is excluded while that table is being rewritten.
  api.command('STEP_INTO');api.command(f'RUN_TO {sym["intro_presented"]//2}');api.wait()
  st=state();samples.append(st)
  print(second,st,'errors',read('walk_error'),read('walk_missed'),read('audio_music_underruns'),flush=True)
  if not read('walk_ready') or read('game_menu')==2:break
  frame=st['shown'];base=0x10000+(frame%32)*10240
  expected=pack[m['archive_fmv']+frame*12800:m['archive_fmv']+frame*12800+10240]
  assert api.memory('SPIRAM',base,10240)==expected,('packet',frame)
  pointers=api.memory('SRAM',read('walk_scanstart',2),354)
  assert [int.from_bytes(pointers[y*3:y*3+3],'big') for y in range(118)]==[base+544+y*80 for y in range(118)]
  assert read('walk_error')==read('walk_missed')==read('audio_music_underruns')==0
  if st['shown']>=m.get('fmv_frames',825)-15:break
 api.command('STEP_INTO');api.command(f'RUN_TO {sym["intro_finished"]//2}');api.wait()
 st=state();report.update(final=st,startup_seconds=report['startup_seconds'],samples=samples)
 assert read('audio_music_eof')==1,'title handoff before the soundtrack producer reached EOF'
 report['soundtrack_eof_before_handoff']=True
 assert read('audio_music_underruns')==read('walk_missed')==0
 assert st['shown']==m.get('fmv_frames',825)-1 and st['dropped']==expected_drops,st
 if pressure:assert st['skipped']==2 and st['resident']<sum(p[2] for p in m['boot_plan'][4:])
 assert api.memory('SRAM',guard,32)==bytes([165])*32,'intro stack'
 api.command('STEP_INTO');api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 for source,dest,n in m['boot_plan'][:4] if skip or pressure else m['boot_plan']:assert api.memory('SPIRAM',dest,n)==pack[source:source+n],('resident',dest,n)
 assert read('walk_load_bytes',4)==0,'loading after the movie'
 assert read('boot_loaded',4)==st['resident']
 assert read('game_menu')==2
 # Title graphics must continue at identical scale, placement and palette.
 last=pack[m['archive_fmv']+(m['fmv_frames']-1)*12800:][:10240]
 assert api.memory('SRAM',sym['walk_palette'],16)==last[:16]
 hud=api.memory('SPIRAM',m['hud_offset'],6*80)
 bg=api.memory('SPIRAM',read('walk_front',2)*65536,25600)
 visible=hud+b''.join(bg[y*200+60:y*200+140] for y in range(16,128))
 assert visible==last[544:9984], 'title handoff changed the logo or baked menu'
 api.command('STEP_INTO');api.frames(60)
 assert read('game_menu')==2 and not read('spiram_adpcm_music_active')
 if skip or pressure:
  api.command('SET_INPUT 0 0 3');api.frames(8)
  api.command('SET_INPUT 0 8 3');api.frames(8)
  api.command('SET_INPUT 0 0 3');api.frames(8)
  for _ in range(4):
   api.command('STEP_INTO');api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
  assert read('game_menu')==1 and read('walk_ready')==1
  # Character select resumes only the menu portion; a longer movie prefix
  # remains installed until the existing pre-VS load completes the tail.
  left=read('boot_loaded',4)
  assert left>=m.get('menu_preload',{}).get('resident_bytes',sum(p[2]for p in m['boot_plan'][4:]))
  for source,dest,n in m['boot_plan'][4:]:
   count=min(left,n)
   if count:assert api.memory('SPIRAM',dest,count)==pack[source:source+count],('deferred resident',dest,count)
   left-=count
  assert not left
  report['deferred_resident_verified']=True
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),skip_after_seconds=skip,simulated_buffer_pressure=pressure)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'config.cfg').unlink(missing_ok=True)
 (O/('stream-skip-checks.json' if os.environ.get('INTRO_SKIP_AFTER') else 'stream-checks.json')).write_text(json.dumps(report,indent=2))
print(report['passed'])
