"""Compare every valid/empty 20-column shake span against the original C."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native';elf=b/'shake_span_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fno-ipa-sra','-ffunction-sections','-fdata-sections',str(ROOT/'tests/native_shake_span_avr.c'),str(ROOT/'tools/native_background_count_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['shake_result']),'critical',str(dump),str(sym['shake_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='')
if run.returncode:
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['shake_error']&4095],case=int.from_bytes(mem[sym['shake_case']&4095:(sym['shake_case']&4095)+2],'little'),stderr=run.stderr))
report=dict(cases=38400,mismatches=0,rows=24,columns=20,all_valid_and_empty_spans=True,bitmap_patterns=4,ignored_shift_and_context_varied=True,memory_guards_intact=True,zero_register_preserved=True,cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1]))
(b/'shake-span70-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
