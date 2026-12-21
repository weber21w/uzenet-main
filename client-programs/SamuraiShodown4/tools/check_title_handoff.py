"""Exercise natural/skipped intro -> live title while its call is playing."""
import json, os, socket, struct, subprocess, time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1]; O=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/audio-fifo')); D=O/'title-test'
D.mkdir(exist_ok=True)
rom=D/'SFA2.uze';rom.unlink(missing_ok=True);os.link(O/'SFA2.uze',rom)
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
meta=json.loads((O/'assets.json').read_text()); pack=(O/'WALK.DAT').read_bytes()
results=[]
(O/'title-handoff-checks.json').write_text('{"passed":false}\n')
for skip in ((True,) if os.environ.get('INTRO_SKIP_ONLY') else (False,True)):
 with socket.socket() as sock: sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
 api=None
 with (D/'emulator.log').open('w') as log:
  proc=subprocess.Popen([os.environ.get('CUZEBOX','/mnt/c/cuzebox-ex-main/cuzebox'),str(rom)],cwd=D,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
  try:
   for _ in range(150):
    try:api=Api(port,False);break
    except OSError:time.sleep(.1)
   assert api
   def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
   def goto(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
   api.command('LOAD_ROM WAIT '+rom.as_posix());goto('intro_started')
   start_cycles=api.command('READ_REGS')['cycle']
   if skip:api.command('SET_INPUT 0 8 3600')
   # Wait in bounded chunks; natural playback takes roughly 51 seconds.
   api.command('STEP_INTO');api.command(f'RUN_TO {sym["intro_finished"]//2}')
   deadline=time.monotonic()+120
   while not api.command('GET_STATE')['paused']:
    assert time.monotonic()<deadline
    time.sleep(.1)
   state=dict(zip(('loaded','shown','start','dropped','resident','part','skipped'),struct.unpack('<4HIBB',api.memory('SRAM',sym['bounds']+512,14))))
   elapsed=(api.command('READ_REGS')['cycle']-start_cycles)/28636360
   if skip:
    assert elapsed<1,('Start did not skip',elapsed)
    api.command('SET_INPUT 0 0 3600')
   assert read('walk_ready') and read('render_lines_count')==118
   assert read('spiram_adpcm_music_active') and read('loaded_music')==21
   assert read('audio_music_underruns')==0
   pointers=api.memory('SRAM',read('walk_scanstart',2),354)
   goto('walk_presented')
   assert read('walk_ready') and read('render_lines_count')==118
   assert read('game_menu')==2 and read('spiram_adpcm_music_active')
   assert read('audio_music_underruns')==0
   last=pack[meta['archive_fmv']+854*12800:][:10240]
   hud=api.memory('SPIRAM',meta['hud_offset'],480)
   bg=api.memory('SPIRAM',read('walk_front',2)*65536,25600)
   assert hud+b''.join(bg[y*200+60:y*200+140] for y in range(16,128))==last[544:9984]
   api.command('STEP_INTO');api.frames(3)
   api.command('SET_INPUT 0 32 3600');api.frames(6)
   assert read('game_title_choice')==1 and read('spiram_adpcm_music_active'),'menu unavailable during title call'
   errors={n:read(n) for n in ('walk_error','walk_missed','audio_music_underruns')}
   assert not any(errors.values()),errors
   api.command('SET_INPUT 0 0 2');api.frames(370)
   assert not read('spiram_adpcm_music_active'),'title call looped'
   assert read('game_menu')==2 and read('render_lines_count')==118
   results.append(dict(skip=skip,elapsed_seconds=elapsed,preloaded=state['resident'],dropped=state['dropped'],menu_during_call=True))
   print(results[-1],flush=True)
  finally:
   if api:api.close()
   proc.terminate();proc.wait(timeout=10)
(O/'title-handoff-checks.json').write_text(json.dumps(dict(passed=True,runs=results),indent=2)+'\n')
