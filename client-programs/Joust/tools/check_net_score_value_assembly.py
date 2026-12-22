"""Score conversion parity, exhaustive valid six-digit BCD and byte-pair sweeps."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve()
ref=b/'score_value_reference.c';ref.write_text('#include "joust7800_game.h"\n#include "joust7800_ram.h"\n'+(ROOT/'docs/reference/network_score_value.c.txt').read_text().replace('JoustNet_ScoreValue','RefScoreValue'))
timings=[]
for batch in range(27):
 elf=b/f'score_value_check{batch}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DWITH_UZENET=1',f'-DSCORE_VALUE_BATCH={batch}','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_net_score_value_avr.c'),str(ref),str(ROOT/'tools/native_net_score_value_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['score_value_result']),'critical',str(dump),str(sym['score_value_marker'])],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 assert run.returncode==0,(batch,run.stderr,int.from_bytes(dump.read_bytes()[sym['score_value_case']&4095:(sym['score_value_case']&4095)+4],'little') if dump.exists() else None)
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==(8192 if batch==0 else 65536 if batch<=6 else 100000);assert timing['asm_max']<timing['c_max'];timings.append(timing)
timing=dict(cases=sum(t['cases'] for t in timings),asm=sum(t['asm'] for t in timings),c=sum(t['c'] for t in timings),asm_max=max(t['asm_max'] for t in timings),c_max=max(t['c_max'] for t in timings))
report=dict(cases=timing['cases'],valid_bcd_scores=1000000,both_seats_exhaustive=True,independent_decimal_oracle=True,all_byte_pairs_each_position_with_zero_and_ff=True,unusual_nibbles_preserved=True,zero_and_maximum=True,full_game_ram_primary=True,sweep_game_canary=True,guarded_state=True,read_only=True,zero_register=True,return_u32=True,timing=timing,batches=timings)
(b/'score_value123-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
