"""Ordinary room reply control flow and state parity with retained build-120 C."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve()
header='''#include "joust7800_game.h"
#include "joust_net.h"
#define UM_OK 128
#define UM_ERROR 16
#define UM_STATUS_RUNNING 6
extern struct {u8 prefix[50];u16 seed;u8 status,reason,score_flags;u16 preview;} net;
extern u8 joust_network_phase;
extern void JoustNet_Fail(void);
'''
ref=b/'room_reply_reference.c';ref.write_text(header+(ROOT/'docs/reference/network_room_reply.c.txt').read_text().replace('JoustNet_RoomReply','RefRoomReply'))
timings=[]
for batch in range(4):
 elf=b/f'room_reply_check{batch}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1',f'-DROOM_REPLY_BATCH={batch}','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_net_room_reply_avr.c'),str(ref),str(ROOT/'tools/native_net_room_reply_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['room_reply_result']),'critical',str(dump),str(sym['room_reply_marker'])],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 assert run.returncode==0,(run.stderr,int.from_bytes(dump.read_bytes()[sym['room_reply_case']&4095:(sym['room_reply_case']&4095)+4],'little') if dump.exists() else None)
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==(8192 if batch==0 else 65792 if batch==3 else 65536);timings.append(timing)
timing=dict(cases=sum(t['cases'] for t in timings),asm=sum(t['asm'] for t in timings),c=sum(t['c'] for t in timings),asm_max=max(t['asm_max'] for t in timings),c_max=max(t['c_max'] for t in timings))
assert timing['asm_max']<=timing['c_max']
report=dict(cases=timing['cases'],all_phase_status_bytes=True,all_phase_length_bytes=True,all_seat_player_byte_pairs=True,all_version_bytes=True,complete_network_state=True,full_game_ram_primary=True,sweep_game_canary=True,guarded_state=True,alias_and_separate_reply_storage=True,callback_order_and_arguments=True,callback_mutations=True,caller_clobbers=True,null_reply_short_circuit=True,three_dispatch_results=True,zero_register=True,timing=timing,batches=timings)
(b/'room_reply121-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
