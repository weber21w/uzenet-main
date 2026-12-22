"""Score FETCH reply parity, workspace borrowing order and callback effects."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve()
header='''#include <string.h>
#include "joust7800_game.h"
#include "joust_net.h"
#include "firmware-client/include/un_scores.h"
extern struct {u8 prefix[54];u8 score_flags;u8 tail[2];} net;
extern u8 joust_network_phase;
extern u8 *JoustNet_Workspace(void);
#define SC_REQ (JoustNet_Workspace()+112)
#define SC_META (JoustNet_Workspace()+104)
#define SC_QUERY 64u
'''
ref=b/'score_fetch_reference.c';ref.write_text(header+(ROOT/'docs/reference/network_score_fetch.c.txt').read_text().replace('JoustNet_ScoreFetchReply','RefFetch'))
timings=[]
baseline=b/'score_fetch_baseline_head.o'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-DJoustNet_ScoreReplyHead=BaselineHead','-DJoustNet_ScoreOpen=BaselineOpen','-c',str(ROOT/'default/native/iteration255-build125/source/tools/native_net_score_head_avr.S'),'-o',str(baseline)],check=True)
for batch,part in [(0,0),*( (batch,part) for batch in range(1,4) for part in range(2) )]:
 elf=b/f'score_fetch_check{batch}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DWITH_UZENET=1',f'-DSCORE_FETCH_BATCH={batch}',f'-DSCORE_FETCH_PART={part}','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_net_score_fetch_avr.c'),str(ref),str(ROOT/'tools/native_net_score_fetch_avr.S'),str(ROOT/'tools/native_net_score_head_avr.S'),str(baseline),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['score_fetch_result']),'critical',str(dump),str(sym['score_fetch_marker'])],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 assert run.returncode==0,(batch,run.stderr,int.from_bytes(dump.read_bytes()[sym['score_fetch_case']&4095:(sym['score_fetch_case']&4095)+4],'little') if dump.exists() else None)
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert t['cases']==(8192 if not batch else 32768);timings.append(t)
timing=dict(cases=sum(t['cases'] for t in timings),asm=sum(t['asm'] for t in timings),c=sum(t['c'] for t in timings),asm_max=max(t['asm_max'] for t in timings),c_max=max(t['c_max'] for t in timings))
assert timing['asm_max']<=timing['c_max']
report=dict(cases=timing['cases'],all_length_type_pairs=True,all_metadata_word_values=True,all_board_byte_pairs=True,workspace_call_order=True,direct_and_tail_dispatch=True,baseline125_dispatch_for_routed_reference=True,workspace_pointer_changes=True,callback_snapshots=True,callback_mutations=True,caller_clobbers=True,reply_aliases_without_memcpy_overlap=True,null_short_circuits=True,query_clear_only_on_malformed=True,metadata_zero_order=True,assignment_value_reload_after_borrow=True,complete_network_and_workspace_state=True,guarded_storage=True,full_game_ram_primary=True,sweep_game_canary=True,zero_register=True,timing=timing,batches=timings)
(b/'score_fetch126-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
