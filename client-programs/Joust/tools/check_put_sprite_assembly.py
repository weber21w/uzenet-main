"""AVR semantic sprite visitor against retained C, with clobbering callbacks."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
s=(ROOT/'joust_native.c').read_text();start=s.index('static void put_sprite(');end=s.index('\n#endif',start)
ref=s[start:end].replace('static void put_sprite','void __attribute__((noinline)) RefPutSprite')
prefix='''#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust7800_consts.h"
#include "joust_prediction.h"
extern u8 joust_frontend_mode,joust_native_cell_count,joust_native_rejected[3];
extern u16 planned_work;
#define JPAUSE 3
#define sprite_count joust_native_cell_count
extern u8 JoustAppendCells(const JoustViewSprite *,u8,const JoustPreviewPose *);
#define append_cells JoustAppendCells
extern void JoustAdmitSprite(u8,u8,u8,u16);
#define admit_sprite JoustAdmitSprite
'''
reference=b/'put_sprite_reference.c';reference.write_text(prefix+ref)
elf=b/'put_sprite_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-fno-ipa-sra','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_USE_7800_HSC=0']
flags+=['-I'+str(p) for p in (ROOT,ROOT/'include',ROOT/'tools',b/'kernel')]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_put_sprite_avr.c'),str(reference),str(ROOT/'src/ram.c'),str(b/'kernel/joust_ram_translate.S'),str(ROOT/'tools/native_put_sprite_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['put_result']),'critical',str(dump),str(sym['put_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
 assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['put_error']&4095],case=int.from_bytes(mem[sym['put_case']&4095:(sym['put_case']&4095)+4],'little'),stderr=run.stderr))
cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1])
report=dict(cases=cycles['cases'],all_11_types=True,bird_slots_0_through_9=True,other_slots_0_through_24=True,pause_filtering=True,matching_and_mismatched_preview=True,canonical_and_preview_direction=True,live_dead_invincible_and_feet=True,rider_palette_tint_rules=True,clamped_y_and_wrapped_x=True,each_append_failure_and_empty_candidates=True,exact_semantic_sprite_and_pose_callbacks=True,admission_arguments_and_final_state_match=True,all_game_ram_unchanged=True,caller_clobbers=True,zero_register_preserved=True,cycles=cycles)
(b/'put-sprite79-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
