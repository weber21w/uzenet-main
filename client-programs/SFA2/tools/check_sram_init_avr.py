"""Poison actual emulator SRAM before the explicit assembly startup fragment.

Neither zero-filled power-on RAM nor the instruction model's .data setup can
satisfy this test. Timer1 is still stopped at both breakpoints; reset timing is
verified separately through fully running startup/gameplay/watchdog paths.
"""
import argparse,hashlib,json,os,re,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve();rom=O/'SFA2.uze'
sym={v[-1]:int(v[0],16)&65535 for l in(O/'SFA2-walk.sym').read_text().splitlines()if len(v:=l.split())in(3,4)}
for n in('SfaDataInit','__do_copy_data','__do_clear_bss','sfa_memory_initialized','__data_start','__data_end','__data_load_start','__bss_start','__bss_end'):assert n in sym,n
assert sym['SfaDataInit']==sym['__do_copy_data']<sym['__do_clear_bss']<sym['sfa_memory_initialized']
raw=(O/'SFA2-walk.bin').read_bytes();start,end=sym['__data_start'],sym['__data_end'];bss,limit=sym['__bss_start'],sym['__bss_end'];expect=raw[sym['__data_load_start']:sym['__data_load_start']+end-start]
assert 256<=start<=end<=bss<limit<=0x1100 and len(expect)==end-start
with socket.socket()as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
D=O/'sram-init';D.mkdir(exist_ok=True);config=D/'config.cfg';config.write_text(f'ResidentBootloader=0\nApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
log=(O/'sram-init-emulator.log').open('w');proc=subprocess.Popen([str(O/'cuzebox-net'),str(rom)],cwd=D,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log);a=None
try:
 for _ in range(150):
  try:a=Api(port,False);break
  except OSError:assert proc.poll()is None;time.sleep(.05)
 assert a
 for poison in(0xa5,0x5a,0xff,0x00):
  a.command('LOAD_ROM WAIT '+str(rom));a.command(f'RUN_TO {sym["SfaDataInit"]//2}');a.wait()
  for at in range(start,limit,128):a.command(f'WRITE_MEM SRAM {at} '+' '.join([str(poison)]*min(128,limit-at)))
  assert a.memory('SRAM',start,limit-start)==bytes([poison])*(limit-start)
  a.command(f'RUN_TO {sym["sfa_memory_initialized"]//2}');a.wait()
  assert a.memory('SRAM',start,end-start)==expect,('data',poison)
  assert a.memory('SRAM',bss,limit-bss)==bytes(limit-bss),('bss',poison)
  print('Initialized poisoned SRAM',hex(poison),'data',end-start,'bss',limit-bss,flush=True)
 report=dict(passed=True,poison_patterns=[165,90,255,0],all_data_bytes_exact=True,all_bss_bytes_zero=True,data_bytes=end-start,bss_bytes=limit-bss,initialization_independent_of_C_definitions=True,single_copy_and_clear_fragment=True,rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),hardware_tested=False)
 (O/'sram-init-checks.json').write_text(json.dumps(report,indent=2)+'\n')
finally:
 if a:a.close()
 proc.terminate();proc.wait();log.close()
