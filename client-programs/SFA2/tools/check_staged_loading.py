"""Measure each loading phase and verify browsing/next-opponent bank reuse."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'staged-loading-test';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False)
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,data):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,data)))
 def ready():
  run()
  while not read('walk_ready'):run()
  run();run()
 def button(key):
  api.command(f'SET_INPUT 0 {key} 3');api.command('STEP_INTO');api.frames(8)
  api.command('SET_INPUT 0 0 3');api.frames(8);ready()
 def stamp(name,start):
  cases.append(dict(phase=name,bytes=read('walk_load_bytes',4),seconds=round((api.command('READ_REGS')['cycle']-start)/28636360,3)))
 m=json.loads((O/'assets.json').read_text());cases=[];pack=(O/'WALK.DAT').read_bytes()
 import re
 def define(name):
  for p in O.glob('*.h'):
   match=re.search(r'^#define '+name+r' (\d+)',p.read_text(),re.M)
   if match:return int(match[1])
  raise AssertionError(name)
 shared=m['sprite_offset']+2*524288
 permanent=[(shared,shared,define('SUPER_BG_OFFSET')-shared),
            (m['announcer_disk_offset'],m['announcer_slot'],m['announcer_bytes']),
            (define('ARCHIVE_MENU_IDLE'),define('MENU_IDLE_SLOT'),define('MENU_IDLE_BYTES')),
            (m['archive_music'][18][0],0x340000,sum(p[1] for p in m['archive_music'][18:20]))]
 def resident():
  for disk,ram,size in permanent:assert api.memory('SPIRAM',ram,size)==pack[disk:disk+size],('resident bank',ram)
 api.command('LOAD_ROM WAIT '+(D/'SFA2.uze').as_posix())
 api.command(f'RUN_TO {sym["main"]//2}');api.wait();start=api.command('READ_REGS')['cycle'];ready();stamp('title',start)
 assert read('loaded_menu')==2 and read('game_menu')==2
 resident()
 # Natural playback has already populated every resident bank.
 boot_expected=0
 assert read('walk_load_bytes',4)==boot_expected,(read('walk_load_bytes',4),boot_expected)
 from scene_test_helpers import skip_intro
 skip_intro(api,sym);ready()
 start=api.command('READ_REGS')['cycle'];button(8);stamp('selection',start)
 assert read('loaded_menu')==1 and read('walk_load_bytes',4)==len(m['fighter_registry'])*25600
 resident()
 count=read('walk_load_count',2)
 full=json.loads((O/'build-profile.json').read_text())['full_roster']
 for _ in range(len(m['fighter_registry'])-(0 if full else 3)):button(128)
 assert read('game_player')==0 and read('walk_load_count',2)==count
 start=api.command('READ_REGS')['cycle'];button(8);stamp('first_fight',start)
 assert read('game_menu')==3
 expected=m['fighter_bank_sizes'][0]+m['fighter_bank_sizes'][1]+51200+m['audio_music_sizes'][1]+25600
 assert read('walk_load_bytes',4)==expected,(read('walk_load_bytes',4),expected)
 resident()
 slot0=m['sprite_offset'];size=m['fighter_bank_sizes'][0];before=api.memory('SPIRAM',slot0,size)
 # Transition as the campaign does: enter VS before the foreground bank check.
 run('GameTickPair');write('game_opponent',[1]);write('game_menu',[3]);write('game_prefight',[167,1])
 start=api.command('READ_REGS')['cycle'];ready();stamp('next_opponent',start)
 assert api.memory('SPIRAM',slot0,size)==before,'Player bank changed'
 expected=m['fighter_bank_sizes'][2]+51200+m['audio_music_sizes'][2]+25600
 assert read('walk_load_bytes',4)==expected,(read('walk_load_bytes',4),expected)
 assert read('loaded_fighters',2)==512 and read('loaded_stage')==2
 resident()
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n)==0,(n,read(n))
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),phases=cases,browsing_loads=0,player_bank_preserved=True,permanent_banks_verified=[dict(disk=d,ram=r,bytes=n) for d,r,n in permanent],first_fight_bytes_removed=permanent[0][2]+m['archive_music'][19][1])
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'staged-loading-checks.json').write_text(json.dumps(report,indent=2))
print(report)
