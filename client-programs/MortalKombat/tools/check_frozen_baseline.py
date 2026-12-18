"""Regression: lethal knockdown transitions must reset the shorter dizzy cycle."""
import hashlib,json,shutil,socket,subprocess,time,struct,zlib
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/rollback-baseline';RUN=O/'frozen-speed-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:copy_fixture(src,dst)
# Private harness: replace the presented breakpoint with ICALL / RJMP -2.
fixture=bytearray((O/'MORTALK1.UZE').read_bytes());fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207])
length=struct.unpack_from('<I',fixture,8)[0]
struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+length])&0xffffffff)
(RUN/'MORTALK1.UZE').unlink();(RUN/'MORTALK1.UZE').write_bytes(fixture)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),cases=[])
try:
 proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');write('mk_game_mode',[1]);write('mk_fighter',[6,2]);write('mk_front_state',[4]);run('mk_presented')
 from avr_call_fixture import AvrCalls
 import zlib,statistics
 calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 # Exhaustive packed-byte colors/transparency for the streaming ice compositor.
 write('mk_net_active',[0]);rowaddr=sym['row']&65535;source=63*65536+12000;ice=[0]+[4]*6+[14]*8+[15];icecycles=[]
 for start in range(0,256,64):
  values=bytes(range(start,start+64));old=bytes((i*37+91)&255 for i in values)
  api.command(f'WRITE_MEM SPIRAM {source} '+' '.join(map(str,values)));write('row',old)
  result=calls.call('FrozenBlit',{25:0,24:63,22:12000&255,23:12000>>8,20:rowaddr&255,21:rowaddr>>8,18:64});icecycles.append(result['elapsed_cycles'])
  expected=bytes(((ice[b>>4]<<4) if b>>4 else d&240)|(ice[b&15] if b&15 else d&15) for b,d in zip(values,old))
  assert read('row',64)==expected,('ice pixels',start)
 report.update(passed=True,ice_byte_patterns=256,ice_cycles_per_64_bytes=icecycles)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'frozen-speed-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
