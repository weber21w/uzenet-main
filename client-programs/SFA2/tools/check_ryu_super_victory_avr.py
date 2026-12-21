"""Controller-driven Super Hadouken KO; no attack call may leak into victory."""
import argparse,hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve()
D=O/'ryu-super-victory';D.mkdir(exist_ok=True)
rom=D/'SFA2.uze';rom.unlink(missing_ok=True);os.link(O/'SFA2.uze',rom)
sym={v[-1]:int(v[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(v:=l.split())in(3,4)}
with socket.socket()as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
api=proc=None;report=dict(passed=False,hardware_tested=False)
try:
 proc=subprocess.Popen([str(O/'cuzebox-net'),str(rom)],cwd=D,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
 for _ in range(150):
  try:api=Api(port,False);break
  except OSError:time.sleep(.1)
 assert api
 def read(n,k=1,offset=0):return int.from_bytes(api.memory('SRAM',sym[n]+offset,k),'little')
 def write(n,data,offset=0):api.command(f'WRITE_MEM SRAM {(sym[n]+offset)&4095} '+' '.join(map(str,data)))
 def goto(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait(180)
 api.combat_boot(sym);goto('walk_presented')
 for _ in range(300):
  if not read('game_menu')and read('walk_ready'):break
  if read('game_menu')in(1,2):api.command('SET_INPUT 0 8 8');api.frames(8);api.command('SET_INPUT 0 0 5000')
  api.frames(8)
 assert not read('game_menu')and read('game_player')==0
 api.frames(200);goto('GameTickPair')
 write('game_mode',[1]);write('game_prefight',[0,0]);write('game_seconds',[99])
 write('game',[100,0,0,0,0,144,0,0,0,0,14,1,0,0,1,1,0,0,0,0])
 write('game',[0,0,0,0],22);write('game',[0,0],26);write('game',[144,0],135)
 write('game',[0],31);write('game',[0],36)
 write('presentation_mode',[0]);write('presentation_mask',[0])
 # Physical SNES pad bits, through GameController and the real command parser.
 for button in (32,160,128,0,32,160,130):
  api.command(f'SET_INPUT 0 {button} 2');api.frames(2)
 api.command('SET_INPUT 0 0 5000')
 accepted=read('game',1,2)==19
 assert accepted,('super not accepted',api.memory('SRAM',sym['game'],20).hex())
 seen=[];victory=False;injected=False;victory_calls=[]
 for field in range(650):
  goto('AudioGameEvents')
  if read('game',1,15)==0 and not injected:
   # Deterministic reproduction of the pending request that the old
   # announcer hold retained. The actual projectile has already caused KO.
   write('voice_request',[0],0);write('voice_priority',[1]);write('voice_ttl',[180]);injected=True
  goto('walk_presented')
  current=read('audio_sfx_current');active=read('spiram_adpcm_sfx_active')
  if active and (not seen or seen[-1]!=current):seen.append(current)
  if read('game_display_wins'):
   victory=True
   if active:victory_calls.append(current)
   assert not(active and current==0),('Hadouken leaked into silent victory',field,seen)
   assert read('voice_request')!=0
  if victory and read('game_seconds') and read('game',1,15)>0:break
 assert injected and victory,(injected,victory,seen)
 assert 120 in seen,('Super KO effect never played',seen)
 assert read('game',1,135)<144, 'Super meter was not spent'
 for n,k in [('audio_music_underruns',1),('audio_sfx_underruns',2),('walk_missed',1)]:assert read(n,k)==0,(n,read(n,k))
 report.update(passed=True,controller_super_accepted=accepted,projectile_KO=True,pending_hadouken_injected_at_KO=True,
     silent_victory_kept=True,fields=field+1,heard_ids=seen,victory_ids=sorted(set(victory_calls)),
     code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest(),rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest())
 print(json.dumps(report))
finally:
 (O/'ryu-super-victory-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
 if api:api.close()
 if proc and proc.poll()is None:proc.terminate();proc.wait(timeout=10)
