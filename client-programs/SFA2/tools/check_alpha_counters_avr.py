"""Physical-pad counter inputs and SPI sprite presentation on the AVR build."""
import hashlib,json,shutil,socket,struct,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'alpha-test';D.mkdir(exist_ok=True)
shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=proc=None;report=dict(passed=False);cases=[]
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,v,off=0):api.command(f'WRITE_MEM SRAM {(sym[n]+off)&4095} '+' '.join(map(str,v)))
 run();api.frames(300)
 for player in (0,1):
  for face in (0,1):
   for kick in (0,1):
    for p in (0,1):api.command(f'SET_INPUT {p} 0 3')
    api.frames(8);run('GameStep');write('game_mode',[1]);write('game_prefight',[0,0]);write('presentation_mode',[0])
    for p in (0,1):
     x=176 if (p==player)==bool(face) else 64
     write('game',list(struct.pack('<h8B',x,6 if p==player else 0,100 if p==player else 0,face if p==player else 1-face,144,0,0,0,0)),p*10)
    write('game',[144,144],135)
    write('sequence_move',[0,0]);write('roll_motion',[0,0,0,0])
    back=128 if face else 64
    for value in (back,back|32,32|(1 if kick else 2)):
     api.command(f'SET_INPUT {player} {value} 3');api.command('STEP_INTO');api.frames(2);run()
    assert api.memory('SRAM',sym['sequence_move']+player,1)[0]==96+kick,(player,face,kick)
    assert api.memory('SRAM',sym['game']+135+player,1)[0]==96
    api.command(f'SET_INPUT {player} 0 3')
    seen=set();drawn=0
    for _ in range(12):
     run();seen.add(api.memory('SRAM',sym['game']+player*10+3,1)[0])
     address,w,h,x,y=struct.unpack('<IBBBb',api.memory('SRAM',sym['walk_actors']+player*8,8))
     assert w and h,(player,face,kick,'missing counter sprite')
     drawn+=1
    assert len(seen)>1
    cases.append(dict(player=player,face=face,kick=kick,presented_frames=drawn))
 assert not read('audio_music_underruns') and not read('audio_sfx_underruns',2) and not read('walk_missed')
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),cases=cases,spi_misses=0,audio_underruns=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'alpha-counter-avr-checks.json').write_text(json.dumps(report,indent=2))
print(report)
