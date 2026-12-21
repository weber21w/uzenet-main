#!/usr/bin/env python3
"""Run exact AVR multiplication and dynamic-coefficient wrapper oracles."""
import argparse,hashlib,json,os,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--work-dir',type=Path,required=True);a=p.parse_args();w=a.work_dir.resolve();w.mkdir(parents=True,exist_ok=False)
 elf=w/'fixture.elf';uze=w/'fixture.uze';hexfile=w/'fixture.hex'
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'tools/host_stub'),'-I'+str(ROOT),str(ROOT/'tools/test_avr_fixed_mul.c'),str(ROOT/'fixed_mul.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex','-R','.eeprom',str(elf),str(hexfile)],check=True)
 payload=w/'fixture-data.bin';payload.write_bytes(b'AVR-MATH-TEST');props=w/'fixture.properties';props.write_text('name=Fixed math oracle\nauthor=Tests\nyear=2026\ndependency='+str(payload)+'\n')
 subprocess.run([str(ROOT/'build/bin/packrom'),str(hexfile),str(uze),str(props)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 syms={}
 for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines():
  f=l.split()
  if len(f)==3:syms[f[2]]=int(f[0],16)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 cfg=w/'config.cfg';cfg.write_text('ResidentBootloader="0"\nSerialEnabled="0"\nFrameRateLimiter="0"\n')
 log=(w/'emulator.log').open('w');proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--unthrottled','--config',str(cfg),'--api-port',str(port),str(uze)],cwd=w,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log);api=None
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api;api.command(f'RUN_TO {syms["fixture_stop"]//2}');api.wait(45)
  def val(n,size=1,signed=False):return int.from_bytes(api.memory('SRAM',syms[n]-0x800000,size),'little',signed=signed)
  result={n:val(n,4 if n in ('fixture_tests','fixture_value','fixture_actual','fixture_expected') else 2 if n=='fixture_coefficient' else 1,n in ('fixture_value','fixture_actual','fixture_expected')) for n in ('fixture_done','fixture_error','fixture_tests','fixture_value','fixture_coefficient','fixture_negate','fixture_actual','fixture_expected','fixture_zero')}
  result.update(passed=result['fixture_done']==1 and result['fixture_error']==0 and result['fixture_tests']==33537,assembler_sha256=hashlib.sha256((ROOT/'fixed_mul.S').read_bytes()).hexdigest(),header_sha256=hashlib.sha256((ROOT/'uze_billiards.h').read_bytes()).hexdigest(),state_writes=0,hardware_tested=False)
  (w/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result));assert result['passed'],result
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait(timeout=10);log.close()
if __name__=='__main__':main()
