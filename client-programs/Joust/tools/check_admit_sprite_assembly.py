"""AVR admission/rollback against the retained C helper and real occupancy."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
s=(ROOT/'joust_native.c').read_text();start=s.index('static void admit_sprite(');end=s.index('\n#endif',start)
ref=s[start:end].replace('static void admit_sprite','void __attribute__((noinline)) RefAdmitSprite')
prefix='''#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
struct Command {u8 x,y,tile,flags;};
struct Arena {u8 before[8];struct Command commands[38];u8 bits[58],after[8];};
extern struct Arena arena[];
#define sprites arena[1].commands
#define tile_map arena[1].bits
extern u8 joust_native_cell_count,joust_native_sprite_overflow,planned_blits,joust_native_rejected[3];
extern u16 planned_work,joust_native_admitted_birds;
#define sprite_count joust_native_cell_count
#define tile_count (joust_native_sprite_overflow&127u)
#define admitted_birds joust_native_admitted_birds
#define JoustViewSprite_Bird 0
extern u16 JoustMarkCellsAndBlits(const void *,u8,u8 *);
static u16 mark_cells(u8 first,u8 end){return JoustMarkCellsAndBlits(sprites+first,end-first,tile_map);}
extern void JoustSeedBackground(void);
#define seed_background JoustSeedBackground
extern u8 JoustCompositorLines(u16,u8,u8);
#define CompositorLines JoustCompositorLines
'''
reference=b/'admit_sprite_reference.c';reference.write_text(prefix+ref)
for src,name in [('native_mark_cells_avr.S','JoustMarkCellsAndBlits'),('native_compositor_budget_avr.S','JoustCompositorLines')]:
 (b/('admit_'+src)).write_text((ROOT/'tools'/src).read_text().replace(name,'Real'+name))
reports=[]
for chunk in range(4):
 elf=b/f'admit_sprite{chunk}_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fno-ipa-sra','-ffunction-sections','-fdata-sections','-DRAM_TILES_COUNT=50','-DSCREEN_TILES_V=23','-DFRAME_LINES=184','-DJOUST_SAMPLE_AUDIO=1',f'-DTEST_TILE_FIRST={chunk*32}',f'-DTEST_TILE_LAST={(chunk+1)*32}',str(ROOT/'tests/native_admit_sprite_avr.c'),str(reference),str(ROOT/'tools/native_admit_sprite_avr.S'),str(b/'admit_native_mark_cells_avr.S'),str(b/'admit_native_compositor_budget_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
 run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['admit_result']),'critical',str(dump),str(sym['admit_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 if run.returncode:
  assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
  mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['admit_error']&4095],case=int.from_bytes(mem[sym['admit_case']&4095:(sym['admit_case']&4095)+4],'little'),stderr=run.stderr))
 cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1])
 reports.append(cycles)
cycles=dict(cases=sum(r['cases'] for r in reports),asm=sum(r['asm'] for r in reports),c=sum(r['c'] for r in reports),asm_max=max(r['asm_max'] for r in reports),c_max=max(r['c_max'] for r in reports))
report=dict(cases=cycles['cases'],real_occupancy_and_budget_helpers=True,all_128_tile_counts=True,all_256_budget_results=True,all_valid_command_ranges=True,integer_tile_sum_above_255=True,capacity_failure_255_and_empty_tail=True,both_overflow_bit_states=True,rejection_counter_and_work_wrap=True,accepted_bitmap_reconstruction=True,guarded_commands_bitmap_counters_and_bird_mask_match=True,callback_arguments_order_and_visible_state_match=True,caller_clobbers=True,zero_register_preserved=True,cycles=cycles)
(b/'admit-sprite79-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
