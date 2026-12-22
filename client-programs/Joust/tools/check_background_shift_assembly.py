"""Compare native shake visitor with its retained C implementation on AVR."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
old=(ROOT/'joust_native.c').read_text();start=old.index('static void shift_background(');end=old.index('\n#endif',start)
ref=old[start:end].replace('static void shift_background','void __attribute__((noinline)) RefShiftBackground')
prefix='''#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
struct Arena {u8 before[8],v[460],middle[8],tiles[1024],after[8];};
extern struct Arena arena[];
#define vram arena[1].v
#define ram_tiles arena[1].tiles
extern const u8 JoustUzeboxTileBankBg[] PROGMEM;
extern u8 free_tile_index;
extern void CopyTileToRam(u8,u8),JoustShiftTile(u8 *,const u8 *,u8);
'''
reference=b/'background_shift_reference.c';reference.write_text(prefix+ref)
data='const uint8_t JoustUzeboxTileBankBg[4096] PROGMEM={'+','.join(str((i*29+(i//32)*11+(i//4)*7)&255) for i in range(4096))+'};\n'
for name in ('PaletteExtendedToStandardTable','PaletteStandardToExtendedTable'):
 data+='const uint8_t '+name+'[256] PROGMEM __attribute__((aligned(256)))={'+','.join(str(i) for i in range(256))+'};\n'
(b/'background_shift_data.inc').write_text(data)
real=b/'background_shift_pixel.S';real.write_text((ROOT/'tools/native_shift_tile_avr.S').read_text().replace('JoustShiftTile','RealShiftTile'))
elf=b/'background_shift_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fno-ipa-sra','-ffunction-sections','-fdata-sections','-DVRAM_TILES_H=20','-I'+str(b),str(ROOT/'tests/native_background_shift_avr.c'),str(reference),str(ROOT/'tools/native_background_shift_avr.S'),str(real),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['shake_result']),'critical',str(dump),str(sym['shake_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
 assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['shake_error']&4095],case=int.from_bytes(mem[sym['shake_case']&4095:(sym['shake_case']&4095)+2],'little'),stderr=run.stderr))
report=dict(cases=int.from_bytes(dump.read_bytes()[sym['shake_case']&4095:(sym['shake_case']&4095)+2],'little'),all_in_row_spans=True,rows=[0,1,11,22],directions=[-1,1],all_signed_shift_bytes_at_edges_and_center=True,empty_spans=True,mixed_rom_ram_neighbors=True,real_pixel_shift=True,copy_publication_order_and_callback_clobbers_checked=True,whole_vram_ram_tiles_guards_and_call_sequence_match=True,zero_register_preserved=True,cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1]))
(b/'background-shift77-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
