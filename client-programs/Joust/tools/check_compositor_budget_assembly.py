"""AVR compositor budget equivalence, including overflow and both audio margins."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
s=(ROOT/'joust_native.c').read_text();start=s.index('static u8 CompositorLines(');end=s.index('\n}',start)+2
ref=b/'budget_reference.c';ref.write_text('#include "joust7800_types.h"\n'+s[start:end].replace('static u8 CompositorLines','__attribute__((noinline)) u8 BudgetReference')+'\n')
reports=[]
for audio in (0,1):
 elf=b/f'budget{audio}_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections',f'-DJOUST_SAMPLE_AUDIO={audio}','-I'+str(ROOT/'include'),str(ROOT/'tests/native_compositor_budget_avr.c'),str(ref),str(ROOT/'tools/native_compositor_budget_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['budget_result']),'critical',str(dump),str(sym['budget_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 if run.returncode:
  mem=dump.read_bytes();raise AssertionError(dict(audio=audio,error=mem[sym['budget_error']&4095],case=int.from_bytes(mem[sym['budget_case']&4095:(sym['budget_case']&4095)+4],'little'),stderr=run.stderr))
 reports.append(dict(audio=audio,cases=655360,mismatches=0,cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1])))
report=dict(cases=1310720,suites=reports,zero_register_preserved=True,wrap_semantics_preserved=True)
(b/'compositor-budget68-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
