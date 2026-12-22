"""Compare bridge patches with retained C, including callback mutation."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/view_tilesprites.c').read_text();start=s.index('static void JoustView_BridgePatches(')
body=s[start:s.index('\n#endif',start)].replace('static void JoustView_BridgePatches','void __attribute__((noinline)) RefBridge')
ref=b/'view_bridge_reference.c';ref.write_text('#define JOUST_RAM_FAST_ACCESS 1\n#include "joust7800_view.h"\n#include "joust7800_ram.h"\n#include "joust7800_flash.h"\n'+body)
elf=b/'view_bridge_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_USE_7800_HSC=0']
flags+=['-I'+str(p) for p in (ROOT/'include',ROOT/'tools',ROOT/'default/native/kernel')]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_view_bridge_avr.c'),str(ref),str(ROOT/'src/ram.c'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),str(ROOT/'tools/native_view_bridge_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hexfile),str(sym['bridge_result']),'critical',str(dump),str(sym['bridge_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,dump.read_bytes()[sym['bridge_error']&4095])
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==131072,timing
report=dict(cases=131072,all_left_right_byte_pairs=True,wrapped_step_and_clamp=True,unique_pattern_indices=True,callback_mutation=True,step_sampled_once_per_side=True,caller_clobbers=True,null_context=True,zero_register=True,exact_order_and_tiles=True,timing=timing)
(b/'view-bridge88-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
