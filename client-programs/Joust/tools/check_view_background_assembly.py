"""Compare complete native background patches against retained C on AVR."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/view_tilesprites.c').read_text()
prefix=s[:s.index('static void put_tile(')].replace('#include "../generated/joust_rom_platforms.h"','#include "joust_rom_platforms.h"')
start=s.index('static void JoustView_BridgePatches(')
bridge=s[start:s.index('\n#endif',start)]
start=s.index('void JoustView_VisitBackgroundPatches(',s.index('#else',s.index('extern void JoustView_BackgroundPatches')))
body=s[start:s.index('\nstatic void patch_tile',start)].rsplit('\n#endif',1)[0].replace('void JoustView_VisitBackgroundPatches','void __attribute__((noinline)) RefBackground')
ref=b/'view_background_reference.c';ref.write_text(prefix+bridge+'\n'+body)
elf=b/'view_background_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_USE_7800_HSC=0']
flags+=['-I'+str(p) for p in (ROOT/'include',ROOT/'tools',ROOT/'generated',ROOT/'default/native/kernel')]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_view_background_avr.c'),str(ref),str(ROOT/'src/ram.c'),str(ROOT/'src/tables.c'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),str(ROOT/'tools/native_view_background_avr.S'),str(ROOT/'tools/native_view_bridge_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hexfile),str(sym['background_result']),'critical',str(dump),str(sym['background_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,dump.read_bytes()[sym['background_error']&4095])
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==67584,timing
report=dict(cases=67584,all_spawn_width_and_low_byte_pairs=True,all_present_mask_bytes=True,all_lava_high_and_x_byte_pairs=True,all_pad_colors=True,callback_mutation=True,bridge_then_pads_then_lava=True,caller_clobbers=True,null_context=True,zero_register=True,sampled_full_ram_parity=True,exact_order_and_tiles=True,timing=timing)
(b/'view-background89-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
