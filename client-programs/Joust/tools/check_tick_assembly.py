"""AVR tick-order parity with independent portable input mapping."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'joust_native.c').read_text();start=s.index('__attribute__((noinline, used, externally_visible)) void joust_native_tick(')
body=s[start:s.index('\n#endif\n\n#if defined(JOUST_C_OBJECT_CONTROL_REFERENCE)',start)].replace('joust_native_tick','RefTick').replace('UzeboxInput_MapRawTo7800','InputReference')
prefix='''#include "joust_uzebox_input.h"
#include "joust_net.h"
extern u8 joust_buttons[2],joust_pressed[2];
extern InputState InputReference(const UzeboxRawInput *);
extern void Frame(void),NmiProcessNormalGame(void);
'''
ref=b/'tick_reference.c';ref.write_text(prefix+body)
common=['-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include')]
mapper=b/'portable_input.o'
subprocess.run(['avr-gcc',*common,'-DJOUST_NATIVE_VIDEO=0','-DUzeboxInput_MapRawTo7800=InputReference','-DUzeboxInput_ReadRaw=UnusedReadRaw','-DUzeboxInput_ReadAndApply=UnusedReadApply','-c',str(ROOT/'joust_uzebox_input.c'),'-o',str(mapper)],check=True)
native=b/'native_input.o'
subprocess.run(['avr-gcc',*common,'-DJOUST_TEST_RAW_STUB=1','-DUzeboxInput_ReadAndApply=ActualReadApply','-c',str(ROOT/'tools/native_uzebox_input_avr.S'),'-o',str(native)],check=True)
profiles=[]
for online in (0,1):
 elf=b/f'tick_check{online}.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc',*common,f'-DWITH_UZENET={online}',str(ROOT/'tests/native_tick_avr.c'),str(ref),str(mapper),str(native),str(ROOT/'tools/native_tick_avr.S'),str(ROOT/'tools/native_net_inputs_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner),str(hexfile),str(sym['tick_result']),'critical',str(dump),str(sym['tick_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 assert run.returncode==0,(online,run.returncode,run.stderr,dump.read_bytes()[sym['tick_error']&4095] if dump.exists() else 'no SRAM dump')
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==(69632 if online else 1024),timing;profiles.append(dict(online=online,timing=timing))
report=dict(cases=70656,profiles=profiles,all_online_input_byte_pairs=True,offline_profile=True,playing_stalled_and_ready_paths=True,portable_mapper_reference=True,real_native_local_input=True,local_press_accumulation=True,online_press_replacement=True,no_local_scores_online=True,local_scores_before_and_after_frame=True,online_frame_nmi_complete_order=True,callback_mutations=True,caller_clobbers=True,zero_register=True,exact_event_order_and_final_state=True,online_struct_temporaries_removed=True,locals_released_before_game_frame=True)
report.update(register_input_entry=True,real_native_network_admission=True,network_state_compared=True,no_online_input_stack_frame=True)
(b/'tick99-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
