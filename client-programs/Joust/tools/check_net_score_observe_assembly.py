"""Local score observation parity, flag/gate sweeps and pending-score ties."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve()
header='''#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#include "firmware-client/include/un_scores.h"
extern struct {u8 prefix[50];u16 seed;u8 status,reason,score_flags;u16 preview;} net;
extern u8 joust_frontend_mode;
extern u32 JoustNet_ScoreValue(u8) __attribute__((pure));
#define score_value JoustNet_ScoreValue
#define SC_ONLY 8u
#define SC_UNAVAILABLE 16u
#define SC_PENDING 32u
static u8 *score_pending(void){return (u8*)&net.seed;}
'''
ref=b/'score_observe_reference.c';ref.write_text(header+(ROOT/'docs/reference/network_score_observe.c.txt').read_text().replace('JoustScores_Observe','RefObserve'))
wrapper=b/'score_observe_clobber.S';wrapper.write_text('''.section .text.JoustNet_ScoreValue,"ax",@progbits
.global JoustNet_ScoreValue
JoustNet_ScoreValue:
 call ScoreValueActual
 ldi r18,165
 mov r0,r18
 ldi r19,61
 ldi r20,237
 ldi r21,116
 ldi r26,218
 ldi r27,72
 ldi r30,242
 ldi r31,24
 ret
''')
timings=[]
for batch in range(5):
 elf=b/f'score_observe_check{batch}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 common=['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DWITH_UZENET=1',f'-DSCORE_OBSERVE_BATCH={batch}','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel')]
 obj=b/f'score_observe_value{batch}.o'
 subprocess.run(common+(['-DJoustNet_ScoreValue=ScoreValueActual'] if not batch else [])+['-c',str(ROOT/'tools/native_net_score_value_avr.S'),'-o',str(obj)],check=True)
 subprocess.run(common+[str(ROOT/'tests/native_net_score_observe_avr.c'),str(ref),str(ROOT/'tools/native_net_score_observe_avr.S'),str(obj)]+([str(wrapper)] if not batch else [])+['-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['score_observe_result']),'critical',str(dump),str(sym['score_observe_marker'])],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 assert run.returncode==0,(batch,run.stderr,int.from_bytes(dump.read_bytes()[sym['score_observe_case']&4095:(sym['score_observe_case']&4095)+4],'little') if dump.exists() else None)
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert t['cases']==(8192 if not batch else 65536);timings.append(t)
timing=dict(cases=sum(t['cases'] for t in timings),asm=sum(t['asm'] for t in timings),c=sum(t['c'] for t in timings),asm_max=max(t['asm_max'] for t in timings),c_max=max(t['c_max'] for t in timings))
assert timing['asm_max']<=timing['c_max']
report=dict(cases=timing['cases'],real_score_converter=True,zero_and_all_ff_scores=True,score_value_read_only_contract=True,caller_clobbers_primary=True,all_demo_flag_pairs=True,all_frontend_flag_pairs=True,all_player_count_lives_bytes=True,threshold_flag_lives_player_difficulty_matrix=True,strict_greater_tie_preservation=True,raw_count_board_flag_vs_low_bit_iteration=True,full_game_ram_primary=True,sweep_game_canary=True,guarded_network_state=True,complete_network_state=True,zero_register=True,timing=timing,batches=timings)
(b/'score_observe124-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
