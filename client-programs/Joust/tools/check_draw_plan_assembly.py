"""All byte-valued type/slot keys and zero-stack replay gating on AVR."""
from pathlib import Path
import argparse,json,subprocess
ROOT=Path(__file__).resolve().parents[1];native=ROOT/'default/native'
p=argparse.ArgumentParser()
p.add_argument('--out',type=Path,default=native)
p.add_argument('--source',type=Path,default=ROOT/'tools/native_draw_plan_avr.S')
a=p.parse_args();b=a.out.resolve();b.mkdir(parents=True,exist_ok=True)
elf=b/'draw_plan_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections',str(ROOT/'tests/native_draw_plan_avr.c'),str(a.source.resolve()),str(ROOT/'tools/native_mark_cells_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
run=subprocess.run([str(native/'video_check'),str(hexfile),str(sym['gate_result']),'critical',str(dump)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
 assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['gate_error']&4095],case=int.from_bytes(mem[sym['gate_case']&4095:(sym['gate_case']&4095)+4],'little'),stderr=run.stderr))
mem=dump.read_bytes()
def read(name,size):
 start=sym[name]&4095
 return int.from_bytes(mem[start:start+size],'little')
assert read('gate_result',1)==0xa5 and read('gate_error',1)==0 and read('gate_case',4)==131072
report=dict(total_cycles=read('gate_cycles',4),maximum_cycles=read('gate_max',2),key_pairs=65536,gate_cases=131072,only_selected_bit_controls_replay=True,ignored_types_and_low_riders=True,byte_wrap=True,original_context_and_sprite_pointer_preserved=True,caller_clobbers=True,zero_register_preserved=True)
(b/'draw-plan80-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
