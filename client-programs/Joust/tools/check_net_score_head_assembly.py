"""Score OPEN and reply-head parity against archived build-124 C behavior."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve()
header='''#include <avr/pgmspace.h>
#include <string.h>
#include "joust7800_game.h"
#include "joust_net.h"
#include "firmware-client/include/un_scores.h"
#define UM_OK 128
#define UM_SCORES 42
#define SC_ONLY 8u
#define SC_UNAVAILABLE 16u
extern struct {u8 prefix[42];u8 request[8];u8 tail[7];} net;
extern const u8 JoustNet_Config[261] PROGMEM;
#define config JoustNet_Config
#define score_open RefOpen
extern u8 joust_network_phase;
extern void JoustNet_Fail(void),JoustNet_CompleteStep(void);
#define complete_step JoustNet_CompleteStep
extern bool JoustNet_Request(u8,u8,u8);
'''
# A named field is needed for the reply-head's score flags at offset 54.
header=header.replace('u8 tail[7];','u8 other[4];u8 score_flags;u8 tail[2];')
ref=b/'score_head_reference.c';body=header+(ROOT/'docs/reference/network_score_head.c.txt').read_text().replace('JoustNet_ScoreOpen','RefOpen').replace('JoustNet_ScoreReplyHead','RefHeadBody')
body+='\nextern bool JoustNet_ScoreFetchReply(u8,u8*);\nbool RefHead(u8 status,u8 n,u8 *v){if(RefHeadBody(status,n,v))return true;if(joust_network_phase==JNET_SCORE_FETCH)return JoustNet_ScoreFetchReply(n,v);return false;}\n'
ref.write_text(body)
timings=[]
for batch in range(6):
 elf=b/f'score_head_check{batch}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DWITH_UZENET=1',f'-DSCORE_HEAD_BATCH={batch}','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_net_score_head_avr.c'),str(ref),str(ROOT/'tools/native_net_score_head_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['score_head_result']),'critical',str(dump),str(sym['score_head_marker'])],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 assert run.returncode==0,(batch,run.stderr,int.from_bytes(dump.read_bytes()[sym['score_head_case']&4095:(sym['score_head_case']&4095)+4],'little') if dump.exists() else None)
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert t['cases']==(9216 if not batch else 65536);timings.append(t)
timing=dict(cases=sum(t['cases'] for t in timings),asm=sum(t['asm'] for t in timings),c=sum(t['c'] for t in timings),asm_max=max(t['asm_max'] for t in timings),c_max=max(t['c_max'] for t in timings))
assert timing['asm_max']<=timing['c_max']
report=dict(cases=timing['cases'],all_phase_status_pairs=True,fetch_tail_dispatch=True,all_length_type_pairs_caps_open_send=True,flag_request_byte_sweep=True,all_open_offsets_padded_flash_fixture=True,production_open_offsets_zero_to_seven=True,full_game_ram_primary=True,sweep_game_canary=True,complete_network_state=True,guarded_storage=True,reply_aliases=True,null_short_circuits=True,callback_snapshots=True,callback_mutations=True,callback_rejection=True,caller_clobbers=True,continue_after_failure=True,zero_register=True,timing=timing,batches=timings)
(b/'score_head125-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
