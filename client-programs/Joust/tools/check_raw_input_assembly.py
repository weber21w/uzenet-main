"""Verify both complete eight-bit pad domains and their four-byte struct ABI."""
from pathlib import Path
import json,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native';elf=b/'raw_input_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-DVIDEO_MODE=13','-DRAM_TILES_COUNT=49','-DMAX_SPRITES=38','-DEXTENDED_PALETTE=1',*['-I'+str(p) for p in (ROOT,ROOT/'include',ROOT/'kernel')]]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_raw_input_avr.c'),str(ROOT/'tools/native_uzebox_input_avr.S'),'-x','assembler-with-cpp',str(ROOT/'kernel/joustControllers8.s'),'-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['raw_result']),'critical',str(dump)],capture_output=True,text=True);print(run.stdout,end='')
if run.returncode:
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['raw_error']&4095],case=int.from_bytes(mem[sym['raw_case']&4095:(sym['raw_case']&4095)+4],'little'),stderr=run.stderr))
report=dict(pad_pairs=65536,mismatches=0,both_high_bytes_zero=True,zero_register_preserved=True)
(b/'raw-input67-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
