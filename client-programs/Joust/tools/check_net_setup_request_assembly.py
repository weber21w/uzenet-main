"""Setup request/config parity against independent C notes."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
fixture=b/'setup_request_fixture';fixture.mkdir(exist_ok=True)
(fixture/'joust_network_compat.h').write_text('#define JOUST_NET_COMPAT_BYTES 116,0,0,0\n')
s=(ROOT/'docs/reference/network_setup_request.c.txt').read_text().replace('JoustNet_SetupRequest','RefSetupRequest')
s=re.sub(r'\bconfig\b','RefConfig',s).replace('static const u8 RefConfig','const u8 RefConfig')
header='''#include <avr/pgmspace.h>
#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_net.h"
#include "un_minimal.h"
#include "joust_network_compat.h"
#define JOUST_PREVIEW_DELAY 2
#define SC_ONLY 8
#define send_request JoustNet_SendRequest
extern struct {struct {u8 prefix[39],pending,length,pad;} serial;u8 request[8],gap[4],score_flags,pad[2];} net;
extern u8 joust_network_phase;
extern u8 *JoustNet_Workspace(void);
extern bool JoustNet_Request(u8,u8,u8),JoustNet_SendRequest(u8,u8,u8,u8*);
static __attribute__((noinline)) bool idle(void){return !(net.serial.pending|net.serial.length);}
'''
ref=b/'setup_request_reference.c';ref.write_text(header+s)
elf=b/'setup_request_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'firmware-client/client'),'-I'+str(ROOT/'firmware-client/include'),'-I'+str(fixture),'-I'+str(b/'kernel'),str(ROOT/'tests/native_net_setup_request_avr.c'),str(ref),str(ROOT/'tools/native_net_setup_request_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hx),str(sym['setup_request_result']),'critical',str(dump),str(sym['setup_request_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,int.from_bytes(dump.read_bytes()[sym['setup_request_case']&4095:(sym['setup_request_case']&4095)+2],'little') if dump.exists() else None)
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==16384 and timing['asm_max']<=timing['c_max']
report=dict(cases=16384,config_bytes=25,complete_network_state=True,full_game_ram=True,guarded_state=True,callback_order_and_arguments=True,captured_opcode=True,fresh_flags_and_difficulty=True,config_matches_c=True,all_setup_branches=True,caller_clobbers=True,zero_register=True,timing=timing)
(b/'setup_request116-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)

