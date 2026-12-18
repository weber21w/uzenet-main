"""Measure idle and forced-camera rendering in AVR cycles, with hot functions."""
import argparse,hashlib,json,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--draws',type=int,default=16,choices=range(1,257))
parser.add_argument('--build-dir',type=Path,default=R/'build/actors')
options=parser.parse_args()
O=options.build_dir.resolve();D=O/'profile-test';D.mkdir(exist_ok=True)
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
 for label in ('combat','scrolling'):
  for _ in range(4):run('mk_presented')
  cycles=api.command('READ_REGS')['cycle']
  api.command('PROFILE CLEAR');api.command('PROFILE ON')
  for _ in range(options.draws):
   if label=='scrolling':write('mk_camera',[(num('mk_camera')+2)%96])
   run('mk_presented')
   assert num('walk_error')==num('walk_missed')==num('mk_audio_underflows')==0
  elapsed=(api.command('READ_REGS')['cycle']-cycles)&0xffffffff
  api.command('PROFILE OFF');samples=[]
  for address in range(0,32768,48):samples += [v for v in api.command(f'READ_PROFILE {address} {min(48,32768-address)}')['samples'] if v['hits']]
  import collections
  executable='C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-addr2line.exe'
  decoded=subprocess.run([executable,'-f','-e',str(O/'MK.elf')],input=''.join(f"{v['pc']*2:x}\n" for v in samples),text=True,capture_output=True,check=True).stdout.splitlines()
  costs=collections.Counter()
  for i,v in enumerate(samples):costs[decoded[2*i]]+=v['cycles']
  profiles.append(dict(mode=label,draws=options.draws,cycles=elapsed,updates_per_second=options.draws*28636360/elapsed,functions=costs.most_common(24)))
  print(profiles[-1],flush=True)
 (O/'render-profile.json').write_text(json.dumps(dict(rom_sha256=report['rom_sha256'],profiles=profiles),indent=2))
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
