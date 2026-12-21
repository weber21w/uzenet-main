"""Physical-pad jumping attacks and SPI sprite presentation on the AVR build."""
import hashlib,json,shutil,socket,struct,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'air-normal-test';D.mkdir(exist_ok=True)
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
 for identity in (2,3,12):
  api.combat_boot(sym);write('game_player',[identity]);write('game_opponent',[1 if identity==2 else identity]);write('game_mode',[1])
  run();api.frames(180)
  print('Air normal fighter',identity,flush=True)
  for player in (0,1):
   for button in (2,512,1024,1,256,2048):
    for p in (0,1):api.command(f'SET_INPUT {p} 0 3')
    api.frames(90);run('GameStep')
    # Separate the fighters so attack hitstop cannot obscure input timing.
    for p in (0,1):write('game',list(struct.pack('<h8B',80 if p==0 else 280,0,0,p,144,0,0,0,0)),p*10)
    api.command(f'SET_INPUT {player} 16 3');api.command('STEP_INTO');api.frames(8);run()
    assert api.memory('SRAM',sym['game']+player*10+6,1)[0]>0,(identity,player,button,'no jump')
    api.command(f'SET_INPUT {player} {button} 3');api.command('STEP_INTO');api.frames(3);run()
    air=api.memory('SRAM',sym['game']+player*10+7,1)[0]
    assert 13<=air<255,(identity,player,button,'no attack',air)
    seen=set()
    for _ in range(5):
     run();actor=struct.unpack('<IBBBb',api.memory('SRAM',sym['walk_actors']+player*8,8));seen.add(actor[0]);assert actor[1] and actor[2]
    cases.append(dict(identity=identity,player=player,physical_button=button,air_age=air,poses=len(seen)))
 assert not read('audio_music_underruns') and not read('audio_sfx_underruns',2) and not read('walk_missed')
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),cases=cases,spi_misses=0,audio_underruns=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'air-normal-avr-checks.json').write_text(json.dumps(report,indent=2))
print(report)
