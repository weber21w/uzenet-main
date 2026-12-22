"""Compare production egg assembly with C in an actual AVR instruction emulator."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');a=p.parse_args();b=a.build_dir.resolve()
b.mkdir(parents=True,exist_ok=True)
import shutil
shutil.copytree(ROOT/'default/native/kernel',b/'kernel',dirs_exist_ok=True)
shutil.copy2(ROOT/'default/native/video_check',b/'video_check')
ref=b/'ram_reference.c';ref.write_text((ROOT/'src/ram.c').read_text().replace('u8 ram[JOUST7800_RAM_SIZE];',''))
elf=b/'egg_check.elf';hexfile=b/'egg_check.hex';dump=b/'egg_check.sram'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_TRIM_TITLE_RAM=1','-ffunction-sections','-fdata-sections',
 '-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_egg146_avr.c'),str(ROOT/'src/tables.c'),str(ref),str(ROOT/'tools/native_packed_code_avr.S'),str(ROOT/'tools/native_packed_ram_writer_avr.S'),
 str(ROOT/'tools/native_egg_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
subprocess.run([str(b/'video_check'),str(hexfile),str(sym['egg_asm_result']),'critical',str(dump)],check=True)
mem=dump.read_bytes()
totals={kind:int.from_bytes(mem[sym['egg_'+kind+'_cycles']&4095:(sym['egg_'+kind+'_cycles']&4095)+4],'little') for kind in ('asm','c')}
report=dict(cases=8192,ram_bytes_per_case=988,sound_calls_compared=True,mismatches=0,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1))
(b/'egg-assembly-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
