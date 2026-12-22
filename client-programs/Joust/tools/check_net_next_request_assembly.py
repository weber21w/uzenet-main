"""Input/chat scheduling state and callback parity against C notes."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'docs/reference/network_next_request.c.txt').read_text().replace('JoustNet_NextRequest','RefNext')
header='''#include <stdbool.h>
#include <stdint.h>
#include "joust_net.h"
#include "joust_prediction.h"
#include "joust_uzebox_input.h"
#include "un_minimal.h"
extern struct {struct {u8 prefix[30];u16 started;u8 gap[7],pending,length,pad;} serial;u8 request[8];u16 cursor;u8 tail[3];u16 preview;} net;
extern u8 joust_network_phase;
extern u8 JoustChat_Op(void);
extern bool JoustNet_Request(u8,u8,u8);
static __attribute__((noinline)) bool idle(void){return !(net.serial.pending|net.serial.length);}
'''
ref=b/'next_reference.c';ref.write_text(header+s)
elf=b/'next_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'firmware-client/client'),'-I'+str(ROOT/'firmware-client/include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_net_next_request_avr.c'),str(ref),str(ROOT/'tools/native_net_next_request_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hx),str(sym['next_result']),'critical',str(dump),str(sym['next_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,int.from_bytes(dump.read_bytes()[sym['next_case']&4095:(sym['next_case']&4095)+2],'little') if dump.exists() else None)
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==81920 and timing['asm_max']<=timing['c_max']
report=dict(cases=81920,queue_words=65536,complete_network_state=True,guarded_state=True,callback_order_and_arguments=True,chat_early_return=True,accepted_preview_only=True,fresh_preview_and_saved_raw=True,caller_clobbers=True,zero_register=True,timing=timing)
(b/'next115-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)

