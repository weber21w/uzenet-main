"""Full setup-reply state/name/guard parity against the retained C handler."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'joust_net.c').read_text();start=s.index('bool JoustNet_SetupReply(u8 status,u8 n,u8 *v){');end=s.index('{',start)+1;depth=1
while depth:depth+=(s[end]=='{')-(s[end]=='}');end+=1
header='''#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_net.h"
#define UM_OK 128
#define UM_ERROR 16
#define UM_STATUS_FAILED 10
extern struct ReplyNet {u8 prefix[52],status,reason,score_flags,pad[2];} net;
extern void JoustNet_Fail(void);
extern u8 joust_network_phase;
'''
ref=b/'setup_reply_reference.c';ref.write_text(header+s[start:end].replace('JoustNet_SetupReply','RefSetup')+'\n')
elf=b/'setup_reply_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_net_setup_reply_avr.c'),str(ref),str(ROOT/'tools/native_net_setup_reply_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hx),str(sym['setup_result']),'critical',str(dump),str(sym['setup_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,int.from_bytes(dump.read_bytes()[sym['setup_case']&4095:(sym['setup_case']&4095)+2],'little') if dump.exists() else None)
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==16384
report=dict(cases=16384,complete_network_state=True,full_game_ram=True,guarded_packet_and_names=True,callback_order_and_arguments=True,caller_clobbers=True,zero_register=True,timing=timing)
(b/'setup_reply112-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)

