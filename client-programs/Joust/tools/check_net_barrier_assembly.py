"""Begin/End gate parity with retained build-127 C and adversarial callbacks."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve()
header='''#include "joust_net.h"
#include "un_minimal.h"
extern struct {UnMinimal serial;u8 request[8];u16 seed;u8 status,reason,score_flags;u16 preview;} net;
extern u8 joust_network_phase,joust_buttons[2];
extern bool JoustNet_Request(u8,u8,u8);
extern void JoustNet_Fail(void);
static __attribute__((noinline)) bool idle(void){return !(net.serial.pending|net.serial.length);}
'''
source=(ROOT/'docs/reference/network_barrier_gates.c.txt').read_text().replace('JoustNet_Begin','RefBegin').replace('JoustNet_End','RefEnd')
ref=b/'barrier_reference.c';ref.write_text(header+source)
timings=[]
for batch,part in [(0,0),*((k,j) for k in range(1,5) for j in (0,1))]:
 elf=b/f'barrier_check{batch}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DWITH_UZENET=1',f'-DBARRIER_BATCH={batch}',f'-DBARRIER_PART={part}','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),'-I'+str(ROOT/'firmware-client/client'),'-I'+str(ROOT/'firmware-client/include'),str(ROOT/'tests/native_net_barrier_avr.c'),str(ref),str(ROOT/'tools/native_net_barrier_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['barrier_result']),'critical',str(dump),str(sym['barrier_marker'])],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 assert run.returncode==0,(batch,part,run.stderr,int.from_bytes(dump.read_bytes()[sym['barrier_case']&4095:(sym['barrier_case']&4095)+4],'little') if dump.exists() else None)
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert t['cases']==(32768 if batch else 8192);assert t['asm_max']<=t['c_max'];timings.append(t)
timing=dict(cases=sum(t['cases'] for t in timings),asm=sum(t['asm'] for t in timings),c=sum(t['c'] for t in timings),asm_max=max(t['asm_max'] for t in timings),c_max=max(t['c_max'] for t in timings))
report=dict(cases=timing['cases'],all_pending_length_pairs_both_gates=True,all_phase_button_byte_pairs_both_gates=True,callback_arguments_and_snapshots=True,callback_mutations=True,caller_clobbers=True,request_result_ignored=True,exactly_one_tail_callback=True,complete_guarded_network_and_buttons=True,full_game_ram_primary=True,sweep_game_canary=True,zero_register=True,timing=timing,batches=timings)
(b/'barrier128-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
