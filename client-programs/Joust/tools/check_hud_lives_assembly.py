"""Compare life-icon assembly with retained C, full RAM, callbacks and raw bytes."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
ref=b/'lives_reference.c';body=(ROOT/'docs/reference/hud_lives.c.txt').read_text().split('*/\n',1)[1].replace('UpdatePlayerLivesDisplayed','ReferenceLives')
ref.write_text('''#include <stdint.h>
#include <avr/pgmspace.h>
#include "joust_asm_offsets.h"
typedef uint8_t u8;typedef int8_t s8;
extern u8 ram[JO_RAM_BYTES];extern void JoustHudChar(u8);
#define P0Lives JO_P0Lives
#define DemoMode JO_DemoMode
#define Temp5E JO_Temp5E
#define R8(a) ram[a]
#define W8(a,v) (ram[a]=(v))
#define JOUST_READ_BYTE(t,i) pgm_read_byte(&(t)[i])
#define AddCharToScoreHudString JoustHudChar
static const u8 HudPlayerLifeIconCharLUT[2] PROGMEM={11,22};
static const u8 HudPlayerLivesStartXOffsetLUT[2] PROGMEM={7,20};
static void AddSpaceToScoreHudString(void){JoustHudChar(0);}
'''+body)
rows=[]
for mode,part in [(0,0),*((m,j) for m in (1,2) for j in range(8))]:
 count=8192;first=part*8192;elf=b/f'lives{mode}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_PACKED_BIRD_FLAGS=1','-fno-inline-small-functions','-ffunction-sections','-fdata-sections',f'-DLIVES_BATCH={mode}',f'-DLIVES_FIRST={first}UL',f'-DLIVES_COUNT={count}UL','-I'+str(ROOT/'default/native/kernel'),str(ROOT/'tests/native_hud_lives_avr.c'),str(ref),str(ROOT/'tools/native_hud_lives_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
 r=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['lives_result']),'critical',str(dump),str(sym['lives_marker'])],capture_output=True,text=True);print(r.stdout,end='',flush=True)
 assert r.returncode==0,(mode,part,r.stderr,dump.read_bytes()[sym['lives_error']&4095] if dump.exists() else None,int.from_bytes(dump.read_bytes()[sym['lives_case']&4095:(sym['lives_case']&4095)+4],'little') if dump.exists() else None)
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',r.stdout)[1]);assert t['cases']==count;rows.append(dict(batch=mode,part=part,**t))
assert all(t['asm_max']<=t['c_max'] for t in rows)
report=dict(game_ram_bytes=1037,native_packed_profile=True,cases=sum(t['cases'] for t in rows),all_life_byte_pairs=True,all_demo_bytes=True,callback_mutation=True,fresh_life_reads=True,signed_wrap_preserved=True,callback_trace=True,caller_clobbers=True,full_ram=True,guards=True,zero_register=True,batches=rows)
(b/'hud-lives134-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
