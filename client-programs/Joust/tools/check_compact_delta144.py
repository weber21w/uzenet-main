"""Run the AVR compact rollback recorder over all cells and record slots."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
elf=out/'delta_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_DIRECT_OBJECTS=1','-DFRAME_LINES=184',str(ROOT/'tests/native_compact_delta_avr.c'),str(ROOT/'tools/native_mark_cells_avr.S'),'-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['delta_result']),'critical',str(dump)],capture_output=True,text=True);run.check_returncode()
data=dump.read_bytes();at=lambda name:sym[name]&4095
assert data[at('delta_result')]==165 and data[at('delta_error')]==0
assert int.from_bytes(data[at('delta_cases'):at('delta_cases')+2],'little')==5520
report=dict(cases=5520,cells=460,slots=12,fresh_and_duplicate_and_overflow=True,full_bitmap_and_delta_guards=True,zero_register_preserved=True)
(out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
