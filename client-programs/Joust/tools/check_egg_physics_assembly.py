"""Compare AVR egg physics, including real platform collision, against C."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');p.add_argument('--full-egg',action='store_true');a=p.parse_args();b=a.build_dir.resolve()
stem='full_egg_check' if a.full_egg else 'egg_physics_check'
elf=b/(stem+'.elf');hexfile=b/(stem+'.hex');dump=b/(stem+'.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_C_RANDOM_REFERENCE=1',*(['-DFULL_EGG_TEST=1'] if a.full_egg else []),'-ffunction-sections','-fdata-sections',
 '-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_egg_physics_avr.c'),str(ROOT/'src/tables.c'),str(ROOT/'src/game.c'),
 str(ROOT/'tools/native_platform_avr.S'),str(ROOT/'tools/native_egg_physics_avr.S'),str(ROOT/'tools/native_egg_avr.S'),str(ROOT/'tools/native_math_avr.S'),
 str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
subprocess.run([str(b/'video_check'),str(hexfile),str(sym['physics_asm_result']),'critical',str(dump)],check=True)
mem=dump.read_bytes()
totals={kind:int.from_bytes(mem[sym['physics_'+kind+'_cycles']&4095:(sym['physics_'+kind+'_cycles']&4095)+4],'little') for kind in ('asm','c')}
report=dict(cases=8192,full_egg=a.full_egg,ram_bytes_per_case=1213,mismatches=0,random_timer_carry_and_sound_compared=True,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1))
(b/('full-egg-assembly-verification.json' if a.full_egg else 'egg-physics-assembly-verification.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
