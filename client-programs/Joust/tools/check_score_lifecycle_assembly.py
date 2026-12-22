"""Score UI lifecycle parity with retained build-128 C and stateful borrows."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve()
header='''#include <string.h>
#include "joust_net.h"
#include "firmware-client/include/un_scores.h"
extern struct {u8 prefix[54];u8 score_flags;u8 tail[2];} net;
extern u8 joust_network_phase;
#define SC_ONLY 8u
#define SC_QUERY 64u
#define SC_META (JoustNet_Workspace()+104)
'''
source=(ROOT/'docs/reference/network_score_lifecycle.c.txt').read_text().replace('JoustScores_LocalBegin','RefLocalBegin').replace('JoustScores_Close','RefClose').replace('JoustScores_Board','RefBoard')
ref=b/'score_life_reference.c';ref.write_text(header+source)
timings=[]
for batch,part in [(0,0),*((k,j) for k in range(1,5) for j in (0,1))]:
 elf=b/f'score_life_check{batch}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DWITH_UZENET=1',f'-DSCORE_LIFE_BATCH={batch}',f'-DSCORE_LIFE_PART={part}','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_score_lifecycle_avr.c'),str(ref),str(ROOT/'tools/native_score_lifecycle_avr.S'),str(ROOT/'tools/native_net_queries_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['score_life_result']),'critical',str(dump),str(sym['score_life_marker'])],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 assert run.returncode==0,(batch,part,run.stderr,int.from_bytes(dump.read_bytes()[sym['score_life_case']&4095:(sym['score_life_case']&4095)+4],'little') if dump.exists() else None)
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert t['cases']==(32768 if batch else 8192);assert t['asm_max']<=t['c_max'];timings.append(t)
timing=dict(cases=sum(t['cases'] for t in timings),asm=sum(t['asm'] for t in timings),c=sum(t['c'] for t in timings),asm_max=max(t['asm_max'] for t in timings),c_max=max(t['c_max'] for t in timings))
report=dict(cases=timing['cases'],all_phase_flag_pairs_three_functions=True,all_board_flag_pairs=True,actual_playing_query=True,three_workspace_borrows=True,workspace_pointer_changes=True,callback_snapshots_and_mutations=True,caller_clobbers=True,all_board_bits_preserved=True,clear_exactly_112_bytes=True,fresh_flags_after_last_borrow=True,guarded_network_and_workspaces=True,full_game_ram_primary=True,sweep_game_canary=True,zero_register=True,timing=timing,batches=timings)
(b/'score-lifecycle129-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
