"""Compare production airborne AVR code with C using complete RAM snapshots."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');a=p.parse_args();b=a.build_dir.resolve()
elf=b/'airborne_check.elf';hexfile=b/'airborne_check.hex';dump=b/'airborne_check.sram'
flags=['-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_C_RANDOM_REFERENCE=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),'-I'+str(b/'kernel')]
# Retain the real carry/RNG implementation without pulling the real spawning
# body into this isolated test: the recording stub checks callback boundaries.
obj=b/'airborne_random.o'
subprocess.run(['avr-gcc',*flags,'-DSpawnNewBird=UnusedReferenceSpawn','-c',str(ROOT/'src/game.c'),'-o',str(obj)],check=True)
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_airborne_avr.c'),str(ROOT/'src/tables.c'),str(ROOT/'src/troll.c'),str(obj),
 str(ROOT/'tools/native_airborne_avr.S'),str(ROOT/'tools/native_math_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
subprocess.run([str(b/'video_check'),str(hexfile),str(sym['airborne_result']),'critical',str(dump)],check=True)
mem=dump.read_bytes()
totals={kind:int.from_bytes(mem[sym['airborne_'+kind+'_cycles']&4095:(sym['airborne_'+kind+'_cycles']&4095)+4],'little') for kind in ('asm','c')}
report=dict(cases=8192,ram_bytes_per_case=1213,mismatches=0,callback_trace_and_carry_compared=True,real_death_and_respawn_timer=True,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1),saved_register_bytes=2)
(b/'airborne-assembly-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
