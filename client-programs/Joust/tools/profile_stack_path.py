"""Stop a ROM at a chosen stack depth; archive the watch event and raw stack.

Callstack decoding is heuristic. The watch event identifies the exact instruction;
use linked disassembly and stack bytes to establish actual callers.
"""
import argparse,hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from stack_probe import StackProbe
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--rom',type=Path,required=True);p.add_argument('--elf',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--depth',type=int,required=True);p.add_argument('--stack-guard',type=int,required=True);a=p.parse_args()
out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
cart=out/'JOUST78.UZE';cart.write_bytes(a.rom.read_bytes());rom_sha256=hashlib.sha256(cart.read_bytes()).hexdigest()
symbols={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(a.elf)],text=True).splitlines() if len(v:=l.split())==3}
config=out/'config.cfg';config.write_text('ResidentBootloader=1\nSpiRamPagesMode=3\nSdTimingPreset=3\nRenderPath=3\nAudioMasterVolume=0\n')
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
log=(out/'emulator.log').open('w');process=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(port),str(cart)],cwd=out,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
api=None
try:
 for _ in range(150):
  try:api=Api(port,False);break
  except OSError:time.sleep(.1)
 assert api
 probe=StackProbe(api,symbols,a.stack_guard);address=0x1100-a.depth
 assert probe.end+a.stack_guard<=address<probe.sp
 api.command(f'WATCH SET 2 SRAM W {address&4095} {address&4095}')
 for _ in range(100):
  api.frames(60);hit=api.command('WATCH HIT')
  if hit.get('hit'):
   assert hit['slot']==2,hit
   result=dict(rom_sha256=rom_sha256,depth=a.depth,hit=hit,registers=api.command('READ_REGS'),stack_base=address,stack=list(api.memory('SRAM',address,a.depth)),callstack=api.command('CALLSTACK 24'))
   (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result));break
 else:raise AssertionError('Chosen stack depth was not reached in 6000 fields')
finally:
 if api:
  try:api.command('QUIT')
  except (OSError,RuntimeError):pass
  api.close()
 process.terminate();process.wait();log.close()
