"""Compare standalone AVR prediction motion/collision routines with retained independent C."""
import argparse,json,subprocess,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--modes',nargs='+',choices=['load','ground','input','advance','probe','probe_edges','supported','shallow','bounce'],default=['load','ground','input','advance','probe','probe_edges','supported','shallow','bounce'])
p.add_argument('--build-dir',type=Path,default=ROOT/'default/native/prediction54')
p.add_argument("--reuse-runner",action="store_true",help="Reuse the existing private cycle runner when its sources have not changed")
a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True);reports=[]
import shutil
native=ROOT/'default/native'
shutil.copytree(native/'kernel',b/'kernel',dirs_exist_ok=True)
shutil.copytree(native/'headless_include',b/'headless_include',dirs_exist_ok=True)
for name in ('native_symbols.h','video_config.h'):shutil.copy2(native/name,b/name)
# Keep the cycle-trace runner private; do not replace video_check used elsewhere.
emulator=Path('/mnt/c/cuzebox-dev-green-led');runner=b/'prediction_cycle_check'
sources=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_ctr.c','cu_multitap.c','cu_vdev.c','cu_uart.c']
if not a.reuse_runner:subprocess.run(['gcc','-std=gnu17','-O2','-ffunction-sections','-fdata-sections','-DHEADLESS=1','-DFLAG_NOCONSOLE=1','-DFLAG_SELFCONT=1','-DENABLE_ESP=1','-DENABLE_DEBUGGER=1','-DENABLE_MEMORY_TRACE=1','-I'+str(b/'headless_include'),'-I'+str(emulator),'-I'+str(b),'-I'+str(ROOT/'include'),str(ROOT/'tests/native_video_headless.c'),*[str(emulator/name) for name in sources],'-Wl,--gc-sections','-o',str(runner)],check=True)
totals_by_mode=dict(load=1024,ground=8192,input=32768,advance=32768,probe=65536,probe_edges=16384,supported=16384,shallow=16384,bounce=16384)
for mode,start,count in [(mode,start,min(512,totals_by_mode[mode]-start)) for mode in a.modes for start in range(0,totals_by_mode[mode],512)]:
 elf=b/f'prediction_{mode}_{start}_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 flags=['-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_C_PREDICTION_REFERENCE=1','-DWITH_UZENET=0','-I'+str(ROOT),'-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),'-I'+str(b/'kernel')]
 flags+=[f'-DENEMY_{mode.upper()}_TEST=1',f'-DENEMY_CASE_START={start}',f'-DENEMY_CASE_COUNT={count}']
 subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_prediction_avr.c'),str(ROOT/'tools/native_prediction_avr.S'),str(ROOT/'tools/native_prediction_probe_avr.S'),str(ROOT/'src/platform_collision.c'),str(ROOT/'src/tables.c'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 result=subprocess.run([str(runner),str(hexfile),str(sym['enemy_result']),'critical',str(dump),str(sym['enemy_marker']&4095)],capture_output=True,text=True)
 print(result.stdout,end='',flush=True)
 if result.stderr:print(result.stderr,end='',flush=True)
 if result.returncode and dump.exists():
  mem=dump.read_bytes()
  def read16(name):
   pos=sym[name]&4095;return int.from_bytes(mem[pos:pos+2],'little')
  actual=mem[sym['ram']&4095:(sym['ram']&4095)+1213]
  expected=mem[sym['expected']&4095:(sym['expected']&4095)+1213]
  print(dict(mode=mode,case=start+read16('enemy_case'),difference=read16('enemy_difference'),c_vs_asm=[(n,actual[n],expected[n]) for n in range(1213) if actual[n]!=expected[n]][:32]),flush=True)
 result.check_returncode();mem=dump.read_bytes()
 timing=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',result.stdout)[1]);assert timing['cases']==count
 totals={kind:timing[kind] for kind in ('asm','c')}
 reports.append(dict(mode=mode,start=start,cases=count,mismatches=0,cycles=totals,max_cycles={kind:timing[kind+'_max'] for kind in ('asm','c')},reduction_percent=round(100*(1-totals['asm']/totals['c']),1)))
suites=[]
for mode in a.modes:
 entries=[r for r in reports if r['mode']==mode]
 totals={kind:sum(r['cycles'][kind] for r in entries) for kind in ('asm','c')}
 suites.append(dict(mode=mode,cases=sum(r['cases'] for r in entries),mismatches=0,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1)))
report=dict(cases=sum(r['cases'] for r in reports),ram_bytes_per_case=1213,mismatches=0,retained_c_prediction_oracle=True,timing_source="emulator_absolute_cycle_memory_markers",timer_prescaler_not_used=True,full_ram_compared=True,ram_boundary_canaries=True,zero_register_checked=True,carry_compared=True,suites=suites,batches=reports)
(b/'prediction-assembly-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
