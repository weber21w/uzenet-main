"""Verify candidate GUI clips and events in the native emulator after intro skip."""
import sys,socket,subprocess,time,json,hashlib,shutil
from pathlib import Path
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools'))
from emulator_api import Api
sym={v[-1]:int(v[0],16) for line in (root/'build/audio-fifo/SFA2-walk.sym').read_text().splitlines() if len(v:=line.split()) in (3,4)}
with socket.socket() as sock:
 sock.bind(('127.0.0.1',0)); port=sock.getsockname()[1]
work=root/'build/gui-sound-test';work.mkdir(exist_ok=True)
shutil.copy2(root/'build/audio-fifo/SFA2.uze',work/'SFA2.uze')
config=work/'config.cfg'
config.write_text('SpiRamPagesMode=8\nResidentBootloader=1\nFrameRateLimiter=1\n')
proc=subprocess.Popen([str(root/'default/cuzebox.exe'),'--headless','--paused','--config',str(config),'--api-port',str(port),str(root/'build/gui-sound-test/SFA2.uze')],cwd=root/'build/gui-sound-test',stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
api=None
try:
 for _ in range(100):
  try: api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 api.command(f'RUN_TO {sym["intro_started"]//2}');api.wait()
 assert api.memory('SRAM',sym['walk_error'],1)[0]==0
 api.command('SET_INPUT 0 8 120')
 api.command('STEP_INTO');api.command(f'RUN_TO {sym["intro_finished"]//2}');api.wait()
 api.command('SET_INPUT 0 0 3')
 api.command('STEP_INTO');api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 assert api.memory('SRAM',sym['game_menu'],1)[0]==2
 assert api.memory('SRAM',sym['walk_error'],1)[0]==0
 api.command('STEP_INTO');api.frames(8)
 def read(name):return api.memory('SRAM',sym[name],1)[0]
 def tap(mask):
  api.command(f'SET_INPUT 0 {mask} 3');api.frames(3)
  api.command('SET_INPUT 0 0 3');api.frames(90)
 ids={line.split()[1]:int(line.split()[2]) for line in (root/'build/audio-fifo/audio_assets.h').read_text().splitlines() if line.startswith('#define MISC_GUI_')}
 meta=json.loads((root/'build/audio-fifo/assets.json').read_text())
 archive=(root/'build/audio-fifo/WALK.DAT').read_bytes()
 for clip in meta['audio_sfx_clips']:
  if clip['name'] not in ('misc-gui_move','misc-gui_select'):continue
  disk=meta['announcer_disk_offset']+clip['offset']-meta['announcer_slot']
  assert api.memory('SPIRAM',clip['offset'],clip['bytes'])==archive[disk:disk+clip['bytes']],clip['name']
 tap(128)
 assert read('audio_sfx_last')==ids['MISC_GUI_MOVE'],('move',read('audio_sfx_last'))
 tap(8)
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 api.command('STEP_INTO');api.frames(90)
 print({n:read(n) for n in ['game_menu','walk_ready','walk_error','loaded_menu','game_title_choice','game_difficulty','audio_sfx_last']},flush=True)
 api.screenshot(root/'build/gui-sound-test/screen.png')
 assert read('game_menu')==1 and read('walk_ready')
 api.frames(90)
 assert read('audio_sfx_last')==ids['MISC_GUI_SELECT'],('select',read('audio_sfx_last'))
 assert read('audio_sfx_underruns')==0
 result={'passed':True,'rom_sha256':hashlib.sha256((root/'build/gui-sound-test/SFA2.uze').read_bytes()).hexdigest(),'checks':['Windows native startup preload','intro playback/skip','title handoff without load error','both supplied GUI clips resident after skipped intro','title movement plays gui_move','confirmation survives selection load and plays gui_select','zero SFX underruns']}
 (root/'build/gui-sound-smoke.json').write_text(json.dumps(result,indent=2))
 print(result)
finally:
 if api:api.close()
 proc.terminate();proc.wait(timeout=10)
