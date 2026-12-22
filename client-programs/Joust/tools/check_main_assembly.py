"""Compare one complete production render iteration with the retained C loop."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'joust_native.c').read_text();start=s.index('\tfor(;;){\n\t\tJoustAudio_Service();');start=s.index('{',start)+1;end=start;depth=1
while depth:depth+=(s[end]=='{')-(s[end]=='}');end+=1
# Prototypes only, with global storage supplied by the harness.
decl='\n'.join(signature+';' for signature in re.findall(r'^(?:void|u8|bool) [A-Za-z_]+\([^\n]*?\)(?=\{)',(ROOT/'tests/native_main_avr.c').read_text(),re.M))
ref=b/'main_reference.c';ref.write_text('''#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "joust_asm_offsets.h"
typedef uint8_t u8;
enum {JTITLE=0,JGAME=2,JPAUSE=3};
extern u8 ram[],vram[],free_tile_index,joust_frontend_mode;
extern volatile u8 joust_native_prepare_stage,joust_native_stream_phase,joust_native_compositor_busy;
extern const u8 TitlePalette[],JoustUzeboxMode13Palette[];
#define VRAM_SIZE 460
#define JOUST_DIRECT_OBJECTS 1
#define BlankLinesRemaining JoustBlankLinesRemaining
#define WaitFreshVsync JoustWaitFreshVsync
#define WaitForCompositorWindow JoustWaitCompositorWindow
#define put_tile JoustPutBackgroundTile
#define shift_background JoustShiftBackground
#define DrawTitleArt JoustDrawTitleArt
#define RP(x) (ram+JO_##x)
#define R8(x) ram[JO_##x]
'''+decl+'\nu8 RefMain(u8 title_palette_active){'+s[start:end-1]+'return title_palette_active;}\n')
elf=b/'main_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_MAIN_TEST=1','-DJOUST_SAMPLE_AUDIO=1','-DWITH_UZENET=1','-DRAM_TILES_COUNT=54','-DVRAM_TILES_H=20','-DSCREEN_TILES_V=23','-ffunction-sections','-fdata-sections','-I'+str(b/'kernel'),str(ROOT/'tests/native_main_avr.c'),str(ref),str(ROOT/'tools/native_main_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hx),str(sym['main_result']),'critical',str(dump),str(sym['main_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,int.from_bytes(dump.read_bytes()[sym['main_case']&4095:(sym['main_case']&4095)+2],'little') if dump.exists() else None)
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==1024
report=dict(cases=1024,callback_order=True,callback_arguments=True,clobbered_callers=True,zero_register=True,palette_ownership=True,vram_clear=True,timing=timing)
(b/'main105-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
