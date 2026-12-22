"""Compare actual AVR command iteration with the former C dispatcher."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
ref=ROOT/'tests/native_spawn_dispatch148_reference.c'
elf=b/'dispatch_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fno-ipa-sra','-ffunction-sections','-fdata-sections','-DVRAM_TILES_H=20','-DJOUST_SPAWN_FEET_FIRST=11',str(ROOT/'tests/native_spawn_dispatch148_avr.c'),str(ref),'-x','assembler-with-cpp',str(ROOT/'kernel/videoMode13/joustProcessSprites.s'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['dispatch_result']),'critical',str(dump),str(sym['dispatch_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
 assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['dispatch_error']&4095],case=int.from_bytes(mem[sym['dispatch_case']&4095:(sym['dispatch_case']&4095)+4],'little'),stderr=run.stderr))
report=dict(cases=65575,coordinate_pairs=65536,all_byte_coordinates=True,command_counts=list(range(39)),dynamic_count_boundaries=True,acquire_draw_commit_order=True,helper_arguments_checked=True,all_banks_and_tints=True,slot_scratch_guards_intact=True,zero_register_preserved=True,cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1]))
(b/'spawn-dispatch148-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
