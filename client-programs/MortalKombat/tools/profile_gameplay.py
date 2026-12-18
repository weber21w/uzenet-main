"""Measure walk/idle and attack input sequences in AVR cycles."""
import hashlib,json,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'gameplay-profile-test';D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for src,name in [(R/'default/cuzebox-sfa2.exe','cuzebox.exe'),(O/'MORTALK1.UZE','MORTALK1.UZE')]:copy_fixture(src,D/name)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\nAudioMasterVolume=100\n')
startup=startup_info()
report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest());api=proc=None
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 cache=None;command=api.command
 def cmd(c):
  global cache
  if not c.startswith(('READ_','GET_')):cache=None
  return command(c)
 api.command=cmd
 def read(n,size=1):
  global cache
  if cache is None:cache=api.memory('SRAM',0,4096)
  a=sym[n]&4095;return (cache+cache)[a:a+size]
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 def step():
  run('mk_simulated');assert num('walk_error')==num('walk_missed')==num('mk_audio_underflows')==0
 def clear():
  for i in range(2):api.command(f'CLEAR_INPUT {i}')
 run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fight_ready(sym);step()
 profiles=[]
 for label,segments in [('walk_then_idle',[(128,120),(0,120)]),('walk_and_attacks',[(128,30),(256,8),(0,8),(512|16|64,30),(0,30),(2,8),(0,8),(128,30),(32|256,8),(0,30)])]:
  clear();run('mk_presented');before=num('mk_presentations',2);start=api.command('READ_REGS')['cycle']
  for keys,fields in segments:
   api.command(f'SET_INPUT 0 {keys} {fields}');api.command('STEP_INTO');api.frames(fields)
  run('mk_presented');elapsed=(api.command('READ_REGS')['cycle']-start)&0xffffffff;count=(num('mk_presentations',2)-before)&65535
  result=dict(mode=label,draws=count,cycles=elapsed,draws_per_second=count*28636360/elapsed,missed=num('walk_missed'),underflows=num('mk_audio_underflows'))
  assert result["missed"]==result["underflows"]==0,result
  print(result,flush=True);profiles.append(result)
 (O/'render-gameplay-profile.json').write_text(json.dumps(dict(rom_sha256=report['rom_sha256'],profiles=profiles),indent=2))

finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
