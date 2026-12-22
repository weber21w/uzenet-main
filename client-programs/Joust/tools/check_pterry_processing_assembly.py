"""Compare standalone AVR pterry collision, defeat and processing with retained independent C."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--modes',nargs='+',choices=['collision','defeated','processing'],default=['collision','defeated','processing'])
p.add_argument('--build-dir',type=Path,default=ROOT/'default/native')
a=p.parse_args();b=a.build_dir.resolve();reports=[]
for mode,start,count in [(mode,start,4096) for mode in a.modes for start in [0,4096]]:
 elf=b/f'pterry_process_{mode}_{start}_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 flags=['-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),'-I'+str(b/'kernel')]
 flags+=[f'-DENEMY_{mode.upper()}_TEST=1',f'-DENEMY_CASE_START={start}',f'-DENEMY_CASE_COUNT={count}']
 subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_pterry_process_avr.c'),str(ROOT/'src/tables.c'),str(ROOT/'tools/native_pterry_process_avr.S'),str(ROOT/'tools/native_pterry_ai_avr.S'),str(ROOT/'tools/native_enemy_helpers_avr.S'),str(ROOT/'tools/native_target_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 result=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['enemy_result']),'critical',str(dump)])
 if result.returncode and dump.exists():
  mem=dump.read_bytes()
  def read16(name):
   pos=sym[name]&4095;return int.from_bytes(mem[pos:pos+2],'little')
  actual=mem[sym['ram']&4095:(sym['ram']&4095)+1213]
  expected=mem[sym['expected']&4095:(sym['expected']&4095)+1213]
  print(dict(mode=mode,case=start+read16('enemy_case'),difference=read16('enemy_difference'),c_vs_asm=[(n,actual[n],expected[n]) for n in range(1213) if actual[n]!=expected[n]][:32]),flush=True)
 result.check_returncode();mem=dump.read_bytes()
 totals={kind:int.from_bytes(mem[sym['enemy_'+kind+'_cycles']&4095:(sym['enemy_'+kind+'_cycles']&4095)+4],'little') for kind in ('asm','c')}
 reports.append(dict(mode=mode,start=start,cases=count,mismatches=0,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1)))
suites=[]
for mode in a.modes:
 entries=[r for r in reports if r['mode']==mode]
 totals={kind:sum(r['cycles'][kind] for r in entries) for kind in ('asm','c')}
 suites.append(dict(mode=mode,cases=sum(r['cases'] for r in entries),mismatches=0,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1)))
report=dict(cases=sum(r['cases'] for r in reports),ram_bytes_per_case=1213,mismatches=0,independent_c_pterry_processing_and_ai_oracle=True,collision_probe_and_airborne_recording_stubs=True,sound_popup_video_order_state_mutation_and_register_clobber_compared=True,return_value_and_carry_compared=True,suites=suites,batches=reports)
(b/'pterry-processing-assembly-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
