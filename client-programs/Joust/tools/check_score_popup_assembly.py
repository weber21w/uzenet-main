"""Compare floating score admission/placement with the retained behavioral C."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
ref=b/'popup_reference.c';body=(ROOT/'docs/reference/score_popup.c.txt').read_text().split('*/\n',1)[1].replace('CreateScorePopupAtObjectLocation','ReferencePopup')
ref.write_text('''#include <stdint.h>
#include <avr/pgmspace.h>
#include "joust_asm_offsets.h"
typedef uint8_t u8;
extern u8 ram[JO_RAM_BYTES];
#define Temp5E JO_Temp5E
#define Temp5F JO_Temp5F
#define Temp60ScoreAdd JO_Temp60
#define ScorePopup_ActiveTimerBase JO_ScorePopup_ActiveTimerBase
#define ScorePopup_ZoneIndexBase JO_ScorePopup_ZoneIndexBase
#define ScorePopup_XCoordBase JO_ScorePopup_XCoordBase
#define ScorePopup_CharDataLoBase JO_ScorePopup_CharDataLoBase
#define R8(a) ram[a]
#define W8(a,v) (ram[a]=(v))
#define JOUST_FLASH PROGMEM
#define JOUST_READ_BYTE(t,i) pgm_read_byte(&(t)[i])
'''+body)
rows=[]
for mode,part in [*((m,j) for m in range(2) for j in range(8)),(2,0)]:
 elf=b/f'popup{mode}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections',f'-DPOPUP_BATCH={mode}',f'-DPOPUP_FIRST={part*8192}UL','-I'+str(ROOT/'default/native/kernel'),str(ROOT/'tests/native_score_popup_avr.c'),str(ref),str(ROOT/'tools/native_score_popup_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
 r=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['popup_result']),'critical',str(dump),str(sym['popup_marker'])],capture_output=True,text=True);print(r.stdout,end='',flush=True)
 assert r.returncode==0,(mode,part,r.stderr)
 data=dump.read_bytes();at=lambda name:sym[name]&4095
 assert data[at('popup_result')]==165 and data[at('popup_error')]==data[at('popup_zero')]==0
 assert int.from_bytes(data[at('popup_case'):at('popup_case')+4],'little')==(part+1)*8192
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',r.stdout)[1]);assert t['cases']==8192;rows.append(dict(batch=mode,part=part,**t))
assert all(t['asm_max']<=t['c_max'] for t in rows)
report=dict(game_ram_bytes=1037,native_packed_profile=True,cases=sum(t['cases'] for t in rows),all_coordinate_pairs=True,all_score_and_vertical_pairs=True,all_slot_masks=True,busy_timers_1_and_255=True,full_ram=True,guards=True,zero_register=True,batches=rows)
(b/'score-popup136-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
