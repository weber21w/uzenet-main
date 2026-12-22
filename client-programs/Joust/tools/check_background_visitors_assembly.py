"""Actual AVR background callbacks against the former C implementation."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
# Deliberately cross a flash page with the remap; the production table need
# not be aligned. Every possible mapped value occurs once in this permutation.
data='const uint8_t JoustUzeboxTileBankBgRemap[256] __attribute__((section(".bgvis_test_table"),used))={'+','.join(str((i*73+19)&255) for i in range(256))+'};\n'
data+='const uint8_t JoustNativeBgPatches[128][4] PROGMEM={'+','.join('{'+','.join(str((i*17+j*37)&255) for j in range(4))+'}' for i in range(128))+'};\n'
(b/'background_visitors_data.inc').write_text(data)
old=(ROOT/'joust_native.c').read_text();start=old.index('static u8 map_background(');end=old.index('\n#endif',start)
ref=old[start:end]
for oldname,newname in [('map_background','RefMapBackground'),('put_tile','RefTile'),('put_span','RefSpan'),('mark_background','RefMark')]:
 ref=re.sub(r'\b'+oldname+r'\b',newname,ref)
ref=ref.replace('static u8','u8 __attribute__((noinline))').replace('static void','void __attribute__((noinline))')
prefix='''#include <stdint.h>
#include <avr/pgmspace.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
struct Arena {u8 before[8],v[460],middle[8],bits[58],after[8];};
extern struct Arena arena[];
#define vram arena[1].v
#define tile_map arena[1].bits
#define SCREEN_TILES_V 23
#define JOUST_VIEW_TILE_GLYPH_BASE 160
#define JOUST_UZEBOX_TILE_GLYPH_BASE 32
#define JOUST_VIEW_TILE_ROM_BASE 23
#define JOUST_UZEBOX_TILE_ROM_BASE 96
#define JOUST_NATIVE_BG_REMAP_GAP 9
extern const u8 JoustUzeboxTileBankBgRemap[] PROGMEM,JoustNativeBgPatches[][4] PROGMEM;
extern u8 free_tile_index;
extern void JoustLavaEdge(u8,u8,u8);
'''
reference=b/'background_visitors_reference.c';reference.write_text(prefix+ref)
elf=b/'background_visitors_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fno-ipa-sra','-ffunction-sections','-fdata-sections','-DVRAM_TILES_H=20','-DSCREEN_TILES_V=23','-I'+str(b),str(ROOT/'tests/native_background_visitors_avr.c'),str(reference),str(ROOT/'tools/native_background_visitors_avr.S'),'-Wl,--gc-sections,--section-start=.bgvis_test_table=0x40d3','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
assert sym['JoustUzeboxTileBankBgRemap']==0x40d3
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['visitors_result']),'critical',str(dump),str(sym['visitors_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
 assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
 mem=dump.read_bytes();raise AssertionError(dict(kind=mem[sym['visitors_kind']&4095],error=mem[sym['visitors_error']&4095],case=int.from_bytes(mem[sym['visitors_case']&4095:(sym['visitors_case']&4095)+4],'little'),stderr=run.stderr))
report=dict(cases=143950,map_cases=256,tile_cases=65536,mark_cases=65536,span_cases=12622,remap_crosses_flash_page=True,all_tile_bytes=True,all_row_bytes=True,all_in_row_spans=True,empty_spans=True,callback_arguments_clobbers_and_publication_order_checked=True,free_index_wrap_checked=True,whole_vram_bitmap_and_guards_match=True,zero_register_preserved=True,cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1]))
(b/'background-visitors76-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
