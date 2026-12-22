"""Compare native input policy against the retained portable C implementation."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
flags=['-DJOUST_TEST_RAW_STUB=1','-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include')]
ref=b/'input_reference.o'
subprocess.run(['avr-gcc',*flags,'-DJOUST_NATIVE_VIDEO=0','-DUzeboxInput_MapRawTo7800=InputReference','-DUzeboxInput_ReadRaw=UnusedReadRaw','-DUzeboxInput_ReadAndApply=UnusedReadApply','-c',str(ROOT/'joust_uzebox_input.c'),'-o',str(ref)],check=True)
elf=b/'uzebox_input_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_uzebox_input_avr.c'),str(ROOT/'tools/native_uzebox_input_avr.S'),str(ref),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['input_result']),'critical',str(dump),str(sym['input_marker']&4095)],capture_output=True,text=True)
print(run.stdout,end='');mem=dump.read_bytes()
assert run.returncode==0,dict(error=mem[sym['input_error']&4095],case=int.from_bytes(mem[sym['input_case']&4095:(sym['input_case']&4095)+4],'little'),stderr=run.stderr)
report=dict(mapper_cases=196609,read_apply_cases=196608,mismatches=0,null_neutral=True,reset_upper_bit=True,zero_register_preserved=True,press_edge_accumulation=True)
report['mapper_cycles']=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1])
(b/'uzebox-input65-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
