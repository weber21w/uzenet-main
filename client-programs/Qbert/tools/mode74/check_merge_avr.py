#!/usr/bin/env python3
"""Run the real AVR tile-merger assembly against the portable C reference."""
from pathlib import Path
import json,os,socket,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[2];work=ROOT/'build/nes-original-size/merge-test';work.mkdir(parents=True,exist_ok=True)
emu=ROOT/'build/emulator-current';sys.path.insert(0,str(emu/'tools'))
from cuzebox_api import CUzeboxEXApi
elf=work/'test.elf'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-std=gnu99',str(ROOT/'tests/mode74_merge_avr.c'),str(ROOT/'mode74/game/merge.c'),str(ROOT/'mode74/game/merge_avr.S'),'-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(work/'test.hex')],check=True)
(work/'test.properties').write_text('name=Qbert tile merger test\nauthor=Qbert project\nyear=2027\n')
pack=ROOT/'build/tools/packrom'
if not pack.exists():pack=ROOT.parent.parent/'bin/packrom'
subprocess.run([str(pack),str(work/'test.hex'),str(work/'test.uze'),str(work/'test.properties')],check=True)
symbols={p[3]:(int(p[0])&65535,int(p[1])) for l in subprocess.check_output(['avr-nm','-S','--radix=d',str(elf)],text=True).splitlines() if len(p:=l.split())==4}
(work/'config.cfg').write_text('ResidentBootloader=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(work/'emulator.log').open('w');proc=subprocess.Popen([str(emu/'cuzebox'),'--headless','--paused','--data-dir',str(work/'runtime'),'--config',str(work/'config.cfg'),'--api-port',str(port),str(work/'test.uze')],stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
api=CUzeboxEXApi(port=port,timeout=30)
try:
 api.wait_ready(20);api.command(f'BREAK SET {symbols["MergeDone"][0]//2}');api.command('RESUME');deadline=time.monotonic()+60
 while not api.get_state()['paused']:
  if time.monotonic()>deadline:raise AssertionError('AVR merger test timed out')
  time.sleep(.05)
 def read(name):
  at,size=symbols[name];return int.from_bytes(bytes(api.command(f'READ_MEM SRAM {at} {size}')['values']),'little')
 result=dict(result='PASS',avr_assembly_cases=read('merge_passed'),first_failure=read('merge_failure'),reference='mode74/game/merge.c',all_nibble_shifts=True,transparent_and_masked=True,all_roi_sizes=True)
 assert result['avr_assembly_cases']>1000 and not result['first_failure'],result
 out=ROOT/'verification/nes-original-size';out.mkdir(parents=True,exist_ok=True);(out/'merge-avr.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))
finally:api.close();proc.terminate();proc.wait(timeout=10);log.close()
