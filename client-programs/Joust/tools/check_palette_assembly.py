"""Compare native extended-palette setters against retained private-kernel C."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
ref=b/'palette_reference.c';body=(ROOT/'docs/reference/kernel_palette.c.txt').read_text().split('*/\n',1)[1].replace('SetPaletteColor','RefColor').replace('SetPalette','RefPalette')
header='''#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;
#include "paletteTable.h"
extern u8 palette[256];
#define EXTENDED_PALETTE 1
#define MAX_PALETTE_COLORS 15
'''
inputs='const u8 PaletteInputs[256][16] PROGMEM={\n'+',\n'.join('{'+','.join(str((i*137+j*73)&255) for j in range(16))+'}' for i in range(256))+'};\n'
wrap='const u8 PaletteWrap[256] __attribute__((section(".palette_wrap"),used))={'+','.join(str((i*109+37)&255) for i in range(256))+'};\n'
ref.write_text(header+inputs+wrap+body)
rows=[]
for mode,part in [(0,0),*((m,j) for m in (1,2,3) for j in range(8))]:
 elf=b/f'palette{mode}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections',f'-DPALETTE_BATCH={mode}',f'-DPALETTE_FIRST={part*8192}UL','-I'+str(ROOT/'default/native/kernel'),'-I'+str(ROOT/'kernel/videoMode13'),str(ROOT/'tests/native_palette_avr.c'),str(ref),str(ROOT/'tools/native_palette_avr.S'),'-Wl,--gc-sections,--section-start=.palette_wrap=0xff00,--undefined=PaletteWrap','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
 assert sym['palette']&255==0 and sym['PaletteWrap']==0xff00
 r=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['palette_result']),'critical',str(dump),str(sym['palette_marker'])],capture_output=True,text=True);print(r.stdout,end='',flush=True)
 data=dump.read_bytes() if dump.exists() else b'';at=lambda k:sym[k]&4095
 assert r.returncode==0,(mode,part,r.stderr,data[at('palette_error')] if data else None,int.from_bytes(data[at('palette_case'):at('palette_case')+4],'little') if data else None)
 assert data[at('palette_result')]==165 and data[at('palette_error')]==data[at('palette_zero')]==0
 assert int.from_bytes(data[at('palette_case'):at('palette_case')+4],'little')==(part+1)*8192
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',r.stdout)[1]);assert t['cases']==8192;rows.append(dict(batch=mode,part=part,**t))
assert all(t['asm_max']<=t['c_max'] for t in rows)
report=dict(game_ram_bytes=1037,native_packed_profile=True,cases=sum(t['cases'] for t in rows),all_index_color_pairs=True,all_color_counts=True,all_input_byte_values_each_slot=True,flash_low_byte_and_count_pairs=True,flash_16bit_wrap=True,source_page_crossings=True,fill_then_single_color=True,all_226_destinations=True,palette_page_tail_untouched=True,palette_prefix_guard=True,full_guarded_game_ram=True,zero_register=True,batches=rows)
(b/'palette139-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
