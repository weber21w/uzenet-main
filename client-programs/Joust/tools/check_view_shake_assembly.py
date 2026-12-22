"""Compare platform-shake traversal with retained C on the AVR emulator."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/view_tilesprites.c').read_text();start=s.index('void JoustView_VisitShakeSpans(')
body=s[start:s.index('\n#endif',start)].replace('void JoustView_VisitShakeSpans','void __attribute__((noinline)) RefShake')
prefix=s[:s.index('static void put_tile(')].replace('#include "../generated/joust_rom_platforms.h"','')
ref=b/'view_shake_reference.c';ref.write_text(prefix+body)
elf=b/'view_shake_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_USE_7800_HSC=0']
flags+=['-I'+str(p) for p in (ROOT/'include',ROOT/'tools',ROOT/'default/native/kernel')]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_view_shake_avr.c'),str(ref),str(ROOT/'src/ram.c'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),str(ROOT/'tools/native_view_shake_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hexfile),str(sym['shake_result']),'critical',str(dump),str(sym['shake_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,dump.read_bytes()[sym['shake_error']&4095])
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==66048,timing
report=dict(cases=66048,all_state_and_coordinate_bytes=True,wrapped_shift=True,high_state_bit_masked=True,callback_mutation=True,caller_clobbers=True,null_context=True,zero_register=True,exact_order_and_spans=True,timing=timing)
(b/'view-shake87-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
