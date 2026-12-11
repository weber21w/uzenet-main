#!/usr/bin/env python3
"""Exercise the real missing-SPI-RAM screen, four-second delay and watchdog.

Usage: test_ram_recovery_emulator.py EMULATOR EMULATOR_SOURCE
No network identity or hardware instruments are used. Two retries exercise the
8-bit video-frame counter wrapping while the error screen remains responsive.
"""
from pathlib import Path
import hashlib,json,os,socket,subprocess,sys,time
root=Path(__file__).resolve().parents[1]
exe,emusrc=[Path(p).resolve() for p in sys.argv[1:3]]
sys.path.insert(0,str(emusrc/'tools'));from cuzebox_api import CUzeBoxApi
out=root/'build/ram-recovery'/time.strftime('%Y%m%d-%H%M%S');out.mkdir(parents=True)
symbols={}
for line in subprocess.check_output(['avr-nm',os.getenv('RADIO_TEST_ELF',str(root/'default/UzenetRadio.elf'))],text=True).splitlines():
 f=line.split()
 if len(f)==3:symbols[f[2]]=int(f[0],16)&65535
rom=Path(os.getenv('RADIO_TEST_ROM',str(root/'default/UN_RADIO.UZE')));print('Evidence:',out,flush=True)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=out/'config.cfg';config.write_text('ResidentBootloader=0\nSpiRamPagesMode=1\nBaud=9600\nRenderPath=3\n')
log=(out/'emulator.log').open('w');proc=subprocess.Popen([str(exe),'--headless','--paused','--config',str(config),'--api-port',str(port),str(rom)],stdout=log,stderr=subprocess.STDOUT,cwd=out)
api=CUzeBoxApi(port=port);observations=[]
def wait(check,seconds,label):
 deadline=time.monotonic()+seconds
 while time.monotonic()<deadline:
  if check():print(label,'PASS',flush=True);return
  time.sleep(.01)
 raise AssertionError(label)
def value(name):return api.command(f'READ_MEM SRAM {symbols[name]} 1')['values'][0]
try:
 api.wait_ready(20)
 api.command(f'BREAK SET {symbols["main"]//2}');api.command('RESUME');wait(lambda:api.command('GET_STATE')['paused'],15,'Main entry')
 for attempt in range(2):
  api.command('BREAK CLEAR ALL');api.command(f'BREAK SET {symbols["draw_ui"]//2}');api.command('RESUME')
  wait(lambda:api.command('GET_STATE')['paused'],10,'Missing RAM reaches ROM-only error screen');assert value('network_ui')==4
  start=api.command('GET_STATE')['frame'];api.command('BREAK CLEAR ALL');api.command(f'BREAK SET {symbols["SoftReset"]//2}')
  api.command('RUN_FRAMES 230');api.wait_run_complete(20)
  assert api.command('READ_REGS')['pc']!=symbols['SoftReset']//2,'Reset happened too early'
  assert value('network_ui')==4
  api.command('RESUME');wait(lambda:api.command('GET_STATE')['paused'],3,'Four-second reset deadline')
  state=api.command('GET_STATE');elapsed=state['frame']-start;assert 240<=elapsed<=250,elapsed
  regs=api.command('READ_REGS');(out/f'registers-before-reset-{attempt}.json').write_text(json.dumps(regs,indent=2)+'\n')
  assert api.command('READ_MEM IO 95 1')['values'][0]&128,'Interrupts disabled during error wait'
  api.command('BREAK CLEAR ALL');api.command(f'BREAK SET {symbols["main"]//2}');api.command('RESUME')
  wait(lambda:api.command('GET_STATE')['paused'],3,'Watchdog reruns startup and reaches main')
  assert value('network_ui')==0,'Startup did not reinitialize RAM-failure state'
  observations.append(dict(attempt=attempt+1,frames_to_reset=elapsed,reached_main_after_watchdog=True,interrupts_enabled_before_reset=True))
 report=dict(passed=True,rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),spi_ram_disabled=True,observations=observations,hardware_tested=False)
 (out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2),flush=True)
finally:
 api.close();proc.terminate()
 try:proc.wait(5)
 except subprocess.TimeoutExpired:proc.kill();proc.wait()
 log.close()
