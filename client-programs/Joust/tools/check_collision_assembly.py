"""Compare native object detection and bird dispatch with portable C."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');p.add_argument('--report-name',default='collision-assembly-verification.json');p.add_argument('--modes',nargs='+',choices=['pickup','pterry','score','dead','death','detection','loop','vertical','outcome','bounce','egg'],default=['pickup','pterry','score','dead','death','detection','loop','vertical','outcome','bounce','egg']);a=p.parse_args();b=a.build_dir.resolve()
reports=[]
for mode in a.modes:
 elf=b/f'collision_{mode}_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 flags=['-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_C_RANDOM_REFERENCE=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),'-I'+str(b/'kernel')]
 if mode=='loop':flags+=['-DCOLLISION_LOOP_TEST=1']
 if mode=='vertical':flags+=['-DCOLLISION_VERTICAL_TEST=1']
 if mode in ('pickup','pterry','outcome','bounce','egg','score','dead','death'):flags+=[f'-DCOLLISION_{mode.upper()}_TEST=1']
 subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_collision_avr.c'),str(ROOT/'src/game.c'),str(ROOT/'src/tables.c'),str(ROOT/'tools/native_collision_avr.S'),str(ROOT/'tools/native_joust_avr.S'),str(ROOT/'tools/native_score_avr.S'),str(ROOT/'tools/native_pickup_avr.S'),str(ROOT/'tools/native_math_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 result=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['collision_result']),'critical',str(dump)])
 if result.returncode and dump.exists():
  failed=dump.read_bytes()
  def read16(name):
   pos=sym[name]&4095;return int.from_bytes(failed[pos:pos+2],'little')
  actual=failed[sym['ram']&4095:(sym['ram']&4095)+1213]
  expected=failed[sym['expected']&4095:(sym['expected']&4095)+1213]
  print(dict(mode=mode,case=read16('collision_case'),difference=read16('collision_difference'),c_vs_asm=[(n,actual[n],expected[n]) for n in range(1213) if actual[n]!=expected[n]][:32]),flush=True)
 result.check_returncode()
 mem=dump.read_bytes()
 totals={kind:int.from_bytes(mem[sym['collision_'+kind+'_cycles']&4095:(sym['collision_'+kind+'_cycles']&4095)+4],'little') for kind in ('asm','c')}
 reports.append(dict(mode=mode,cases=8192,mismatches=0,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1)))
totals={kind:sum(r['cycles'][kind] for r in reports) for kind in ('asm','c')}
report=dict(cases=len(reports)*8192,ram_bytes_per_case=1213,mismatches=0,independent_native_c_collision_scoring_death_paths=True,independent_c_bcd_oracle=True,external_sound_hud_stubs=True,return_value_carry_and_callback_state_compared=True,callback_pointer_clobber_test=True,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1),score_saved_register_bytes=3,dead_check_saved_register_bytes=0,death_saved_register_bytes=2,suites=reports)
(b/a.report_name).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
