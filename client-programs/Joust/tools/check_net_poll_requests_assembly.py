"""Retry scheduler state, callback and deadline parity against C notes."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'docs/reference/network_poll_requests.c.txt').read_text().replace('JoustNet_PollRequests','RefPoll')
header='''#include <stdbool.h>
#include <stdint.h>
#include "joust_net.h"
#include "un_minimal.h"
extern struct {struct {u8 prefix[30];u16 started;u8 gap[7],pending,length,pad;} serial;u8 request[8];u16 cursor;u8 tail[5];} net;
extern u8 joust_network_phase;
extern bool JoustNet_Request(u8,u8,u8);
static __attribute__((noinline)) bool idle(void){return !(net.serial.pending|net.serial.length);}
'''
ref=b/'poll_reference.c';ref.write_text(header+s)
elf=b/'poll_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'firmware-client/client'),'-I'+str(ROOT/'firmware-client/include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_net_poll_requests_avr.c'),str(ref),str(ROOT/'tools/native_net_poll_requests_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hx),str(sym['poll_result']),'critical',str(dump),str(sym['poll_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,int.from_bytes(dump.read_bytes()[sym['poll_case']&4095:(sym['poll_case']&4095)+2],'little') if dump.exists() else None)
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==16384 and timing['asm_max']<=timing['c_max']
report=dict(cases=16384,complete_network_state=True,guarded_state=True,callback_order_and_arguments=True,sequential_phase_changes=True,max_request_chain=5,accepted_and_rejected_chains=True,timeout_preserved=True,caller_clobbers=True,zero_register=True,timing=timing)
(b/'poll114-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)

