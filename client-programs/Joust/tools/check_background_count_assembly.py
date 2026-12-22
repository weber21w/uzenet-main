"""Compare seeded occupancy against the old eight-tests-per-byte operation."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native';elf=b/'background_count_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections',str(ROOT/'tests/native_background_count_avr.c'),str(ROOT/'tools/native_background_count_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['count_result']),'critical',str(dump),str(sym['count_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='')
if run.returncode:
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['count_error']&4095],case=int.from_bytes(mem[sym['count_case']&4095:(sym['count_case']&4095)+2],'little'),stderr=run.stderr))
report=dict(cases=16129,mismatches=0,all_byte_values_at_all_58_positions=True,all_lengths_0_to_255=True,count_wrap_checked=True,null_empty_checked=True,bitmap_and_guards_unchanged=True,zero_register_preserved=True,cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1]))
(b/'background-count69-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
