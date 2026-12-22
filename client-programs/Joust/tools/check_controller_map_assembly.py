"""Exhaust the 16-bit caller domain of the eight-bit controller mapper."""
from pathlib import Path
import json,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native';elf=b/'controller_map_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-DVIDEO_MODE=13','-DRAM_TILES_COUNT=49','-DMAX_SPRITES=38','-DEXTENDED_PALETTE=1','-I'+str(ROOT/'kernel'),str(ROOT/'tests/native_controller_map_avr.c'),'-x','assembler-with-cpp',str(ROOT/'kernel/joustControllers8.s'),'-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['controller_result']),'critical',str(dump)],capture_output=True,text=True)
print(run.stdout,end='');mem=dump.read_bytes()
assert run.returncode==0,dict(error=mem[sym['controller_error']&4095],case=int.from_bytes(mem[sym['controller_case']&4095:(sym['controller_case']&4095)+4],'little'),stderr=run.stderr)
report=dict(cases=65536,upper_byte_ignored=True,zero_register_preserved=True,mismatches=0)
(b/'controller-map64-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
