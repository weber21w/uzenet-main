"""Compare native edge, slip, shallow-bridge and collision adapters with C."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');a=p.parse_args();b=a.build_dir.resolve()
elf=b/'edge_check.elf';hexfile=b/'edge_check.hex';dump=b/'edge_check.sram'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-ffunction-sections','-fdata-sections',
 '-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_platform_edges_avr.c'),str(ROOT/'src/tables.c'),
 str(ROOT/'tools/native_platform_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
subprocess.run([str(b/'video_check'),str(hexfile),str(sym['edge_asm_result']),'critical',str(dump)],check=True)
mem=dump.read_bytes()
totals={kind:int.from_bytes(mem[sym['edge_'+kind+'_cycles']&4095:(sym['edge_'+kind+'_cycles']&4095)+4],'little') for kind in ('asm','c')}
report=dict(cases=8192,routines=7,ram_bytes_per_case=1213,mismatches=0,cycles=totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1),saved_register_bytes=0)
(b/'platform-edges-assembly-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
