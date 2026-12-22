"""Read-only network accessors, borrowing lookup and modular stall deadline parity."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve()
header='''#include "joust_net.h"
#include "un_minimal.h"
extern struct {UnMinimal serial;u8 request[8];u16 seed;u8 status,reason,score_flags;u16 preview;} net;
extern u16 GetVsyncCounter(void);
static u16 now(void){return GetVsyncCounter()*17u;}
'''
source=(ROOT/'docs/reference/network_accessors.c.txt').read_text()
for name in ('Status','Seat','Reason','Players','Seed','Stalled','Name'):
 source=source.replace('JoustNet_'+name,'Ref'+name)
ref=b/'accessors_reference.c';ref.write_text(header+source)
timings=[]
for batch,part in [(0,0),(1,0),*((k,j) for k in (2,3,4) for j in (0,1)),(5,0)]:
 elf=b/f'accessors_check{batch}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DMAX_SPRITES=38','-DWITH_UZENET=1',f'-DACCESSOR_BATCH={batch}',f'-DACCESSOR_PART={part}','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'firmware-client/client'),'-I'+str(ROOT/'firmware-client/include'),str(ROOT/'tests/native_net_accessors_avr.c'),str(ref),str(ROOT/'tools/native_net_accessors_avr.S'),str(ROOT/'tools/native_net_queries_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['accessor_result']),'critical',str(dump),str(sym['accessor_marker'])],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 assert run.returncode==0,(batch,part,run.stderr,int.from_bytes(dump.read_bytes()[sym['accessor_case']&4095:(sym['accessor_case']&4095)+4],'little') if dump.exists() else None,dump.read_bytes()[sym['accessor_error']&4095] if dump.exists() else None)
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert t['cases']==(66560 if batch==0 else 2048 if batch==1 else 8192 if batch==5 else 32768);assert t['asm_max']<=t['c_max'];timings.append(t)
timing=dict(cases=sum(t['cases'] for t in timings),asm=sum(t['asm'] for t in timings),c=sum(t['c'] for t in timings),asm_max=max(t['asm_max'] for t in timings),c_max=max(t['c_max'] for t in timings))
report=dict(cases=timing['cases'],all_raw_scalar_bytes=True,all_seed_words=True,all_seat_bytes=True,all_phase_status_pairs=True,all_vsync_words=True,all_modular_ages=True,deadline_boundary_cases=True,counter_callback_started_reload=True,workspace_borrow_once=True,workspace_pointer_changes=True,callback_mutations=True,caller_clobbers=True,canonical_bool=True,zero_register=True,complete_network_state=True,workspace_unchanged=True,timing=timing,batches=timings)
(b/'accessors127-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
