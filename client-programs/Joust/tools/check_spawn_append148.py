"""Actual AVR command generation against the retained C implementation."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
s=(ROOT/'joust_native.c').read_text();start=s.index('static u8 append_cells(');end=s.index('\n#endif',start)
ref=s[start:end].replace('static u8 append_cells','u8 __attribute__((noinline)) RefAppendCells')
prefix='''#include <avr/pgmspace.h>
#include "joust7800_view.h"
#include "joust_uzebox_assets.h"
#include "joust_prediction.h"
#include "joust7800_consts.h"
struct SpriteStruct {u8 x,y,tileIndex,flags;};
struct Arena {u8 before[8];struct SpriteStruct commands[38];u8 after[8];};
extern struct Arena arena[];
#define sprites arena[1].commands
#define SPRITE_FLIP_X 1
extern u16 planned_work;
extern u8 joust_frontend_mode;
extern const u8 *const JoustNativeSpriteRemaps[] PROGMEM,*const JoustNativeWork[] PROGMEM;
extern u8 JoustSpriteCoverage(u8,u8,u8,u8,u8);
static u8 command_limit(void){return joust_frontend_mode==3?34:38;}
'''
reference=b/'append_cells_reference.c';reference.write_text(prefix+ref)
# Test every declared animation frame with the production descriptor, bank,
# remap, work and coverage data rather than duplicating them by hand.
assets=(ROOT/'uzebox/joust_uzebox_assets.c').read_text();entries=[]
for m in re.finditer(r'SPRITE_ASSET\((JoustViewSpriteId_\w+),\s*([^,]+),\s*([^,]+),[^,]+,[^,]+,[^,]+,\s*([^,]+),\s*([^,]+),',assets):
 name,first,count,cols,rows=m.groups()
 def value(v):return {'JOUST_VIEW_SCORE_POPUP_VARIANT_COUNT':6,'JOUST_VIEW_SPRITE_FLAME_BASE':176}.get(v.strip(),None) if not v.strip().rstrip('u').isdigit() and not v.strip().startswith('0x') else int(v.strip().rstrip('u'),0)
 entries.append('{'+','.join(map(str,[name,value(first),value(count),value(cols)*8,value(rows)*8]))+'}')
assert len(entries)==20,len(entries)
(b/'append_cells_cases.inc').write_text('static const struct Asset {u8 id,first,count,w,h;} assets[] PROGMEM={'+','.join(entries)+'};\n')
# The production linker places title-tail pointer tables in flash. Use
# PROGMEM in the standalone fixture, whose default linker otherwise puts
# these custom sections in the data-address space.
header=(b/'kernel/joust_native_asset_banks.h').read_text()
header=re.sub(r'__attribute__\(\(section\(".joust_title_tail"\)[^\n]*?\)\)', 'PROGMEM',header)
(b/'append_cells_assets.inc').write_text(header)
real=b/'append_cells_coverage.S';real.write_text((ROOT/'tools/native_sprite_coverage_avr.S').read_text().replace('JoustSpriteCoverage','RealSpriteCoverage'))
elf=b/'append_cells_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-fno-ipa-sra','-fshort-enums','-ffunction-sections','-fdata-sections','-DRAM_TILES_COUNT=50','-DVIDEO_MODE=13','-DJOUST_NATIVE_VIDEO=1','-DFRAME_LINES=184','-DMAX_SPRITES=38','-DWITH_UZENET=1']
flags+=['-I'+str(p) for p in (ROOT,ROOT/'include',ROOT/'uzebox',b,b/'kernel',ROOT/'kernel')]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_spawn_append148_avr.c'),str(reference),str(ROOT/'uzebox/joust_uzebox_assets.c'),str(ROOT/'tools/native_append_cells_avr.S'),str(real),str(ROOT/'tools/native_partition_coverage_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
for name in ('JoustNativeSpriteRemaps','JoustNativeWork','JoustNativePartitions'):
 assert 0<sym[name]<65536,(name,hex(sym[name]))
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['append_result']),'critical',str(dump),str(sym['append_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
 assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['append_error']&4095],case=int.from_bytes(mem[sym['append_case']&4095:(sym['append_case']&4095)+4],'little'),stderr=run.stderr))
mem=dump.read_bytes();cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1])
report=dict(cases=cycles['cases'],coordinate_pairs=65536,all_declared_sprite_frames=True,production_remaps_work_descriptors_and_coverage=True,flips_tints_flames=True,preview_clamps_direction_and_frame=True,pause_and_command_exhaustion=True,partial_tail_and_cost_preserved_on_rejection=True,work_wrap=True,whole_command_tail_and_guards_match=True,exact_coverage_arguments_order_and_work_match=True,callback_clobbers=True,zero_register_preserved=True,cycles=cycles)
(b/'spawn-append148-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
