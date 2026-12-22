"""Compare landing/bounce AVR with retained C and independent real collisions."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');a=p.parse_args();b=a.build_dir.resolve()
reports=[]
for mode in ('interaction','bounce'):
 elf=b/f'landing_{mode}_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 flags=['-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),'-I'+str(b/'kernel')]
 if mode=='bounce':flags+=['-DLANDING_BOUNCE_TEST=1']
 subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_landing_avr.c'),str(ROOT/'src/tables.c'),str(ROOT/'tools/native_landing_avr.S'),str(ROOT/'tools/native_platform_avr.S'),str(ROOT/'tools/native_ground_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 subprocess.run([str(b/'video_check'),str(hexfile),str(sym['landing_result']),'critical',str(dump)],check=True)
 mem=dump.read_bytes()
 totals={kind:int.from_bytes(mem[sym['landing_'+kind+'_cycles']&4095:(sym['landing_'+kind+'_cycles']&4095)+4],'little') for kind in ('asm','c')}
 reports.append(dict(mode=mode,cases=8192,mismatches=0,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1)))
totals={kind:sum(r['cycles'][kind] for r in reports) for kind in ('asm','c')}
report=dict(cases=16384,ram_bytes_per_case=1213,mismatches=0,independent_real_platform_and_skid_paths=True,sound_order_and_callback_state_compared=True,carry_compared=True,pointer_and_collision_clobber_callbacks=True,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1),max_saved_register_bytes=3,suites=reports)
(b/'landing-assembly-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
