"""AVR parity for strict budget comparison and vsync short circuit."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'joust_native.c').read_text();start=s.index('static void WaitForCompositorWindow(void)')
body=s[start:s.index('\n#endif',start)].replace('static void WaitForCompositorWindow','void __attribute__((noinline)) RefWindow')
prefix='''#include "joust7800_types.h"
extern u16 planned_work;
extern u8 planned_blits,joust_native_sprite_overflow;
extern u8 JoustCompositorLines(u16,u8,u8),GetVsyncFlag(void),JoustBlankLinesRemaining(void);
extern void JoustWaitFreshVsync(void);
#define tile_count (joust_native_sprite_overflow&127u)
#define CompositorLines JoustCompositorLines
#define BlankLinesRemaining JoustBlankLinesRemaining
#define WaitFreshVsync JoustWaitFreshVsync
'''
ref=b/'compositor_window_reference.c';ref.write_text(prefix+body)
elf=b/'compositor_window_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),str(ROOT/'tests/native_compositor_window_avr.c'),str(ref),str(ROOT/'tools/native_compositor_window_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hexfile),str(sym['window_result']),'critical',str(dump),str(sym['window_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.returncode,run.stderr,dump.read_bytes()[sym['window_error']&4095] if dump.exists() else 'no SRAM dump')
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==135168,timing
report=dict(cases=135168,timing=timing,all_need_remaining_pairs=True,all_vsync_flag_bytes=True,exact_fit_does_not_wait=True,zero_and_255_boundaries=True,overflow_bit_masked=True,all_16bit_work_values=True,budget_always_computed_first=True,blank_query_short_circuited=True,callback_mutations=True,caller_clobbers=True,zero_register=True,one_transient_stack_byte=True,no_saved_registers=True,exact_event_order_and_final_state=True)
(b/'compositor-window95-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
