"""Sequential score scheduling parity, callback state and wrapping deadlines."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve()
header='''#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#include "joust_net.h"
#include "un_minimal.h"
#include "firmware-client/include/un_scores.h"
extern struct {UnMinimal serial;u8 request[8];u16 seed;u8 status,reason,score_flags;u16 preview;} net;
extern u8 joust_network_phase;
extern bool JoustNet_Request(u8,u8,u8),JoustNet_SendRequest(u8,u8,u8,u8*);
extern u32 JoustNet_ScoreValue(u8) __attribute__((pure));
#define score_value JoustNet_ScoreValue
#define send_request JoustNet_SendRequest
#define SC_PENDING 32u
#define SC_QUERY 64u
#define SC_REQ (JoustNet_Workspace()+112)
#define SC_META (JoustNet_Workspace()+104)
static u8 *score_pending(void){return (u8 *)&net.seed;}
static __attribute__((noinline)) bool idle(void){return !(net.serial.pending|net.serial.length);}
'''
source=(ROOT/'docs/reference/network_score_requests.c.txt').read_text().replace('JoustNet_ScoreRequests','RefScoreRequests')
ref=b/'score_requests_reference.c';ref.write_text(header+source)
timings=[]
for batch,part in [(0,0),*((k,j) for k in range(1,8) for j in (0,1))]:
 elf=b/f'score_requests_check{batch}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DWITH_UZENET=1',f'-DSCORE_REQ_BATCH={batch}',f'-DSCORE_REQ_PART={part}','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),'-I'+str(ROOT/'firmware-client/client'),'-I'+str(ROOT/'firmware-client/include'),str(ROOT/'tests/native_net_score_requests_avr.c'),str(ref),str(ROOT/'tools/native_net_score_requests_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['score_req_result']),'critical',str(dump),str(sym['score_req_marker'])],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 assert run.returncode==0,(batch,part,run.stderr,int.from_bytes(dump.read_bytes()[sym['score_req_case']&4095:(sym['score_req_case']&4095)+4],'little') if dump.exists() else None,dump.read_bytes()[sym['score_req_error']&4095] if dump.exists() else None)
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert t['cases']==(32768 if batch else 8192);timings.append(t)
timing=dict(cases=sum(t['cases'] for t in timings),asm=sum(t['asm'] for t in timings),c=sum(t['c'] for t in timings),asm_max=max(t['asm_max'] for t in timings),c_max=max(t['c_max'] for t in timings))
assert timing['asm_max']<=timing['c_max']
assert all(t['asm_max']<=t['c_max'] for t in timings)
report=dict(cases=timing['cases'],all_phase_flag_pairs=True,all_pending_length_pairs_three_gates=True,all_modular_ages=True,score_low_words_and_both_seats=True,all_frontend_flag_pairs=True,sequential_callback_chains=True,fresh_phase_busy_flags_and_started=True,workspace_pointer_changes=True,callback_snapshots_and_mutations=True,caller_clobbers=True,sample_preserved_across_callbacks=True,pending_clear_only_on_acceptance=True,guarded_network_and_workspaces=True,full_game_ram_primary=True,sweep_game_canary=True,zero_register=True,timing=timing,batches=timings)
(b/'score-requests131-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
