"""Request/failure state, callback, register and guard parity against C notes."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'docs/reference/network_transport.c.txt').read_text()
s=s.replace('JoustNet_SendRequest','RefSend').replace('JoustNet_Request','RefRequest').replace('JoustNet_Fail','RefFail')
header=r'''#include <avr/io.h>
#include <stdbool.h>
#include <stdint.h>
typedef uint8_t u8;typedef uint16_t u16;
extern struct {struct {u8 prefix[30];u16 started;u8 rest[10];} serial;u8 request[8],cursor[2],status,reason,score_flags,pad[2];} net;
extern u8 joust_network_phase,joust_frontend_mode;
extern uint16_t GetVsyncCounter(void);
extern u8 um_request(void*,u8*,u8);
extern void um_flow(void*,u8);
extern u8 *JoustNet_Workspace(void);
#define SC_ONLY 8
#define SC_UNAVAILABLE 16
#define JNET_OFF 0
#define JNET_ERROR 11
#define JONLINE 8
#define USCORE_ERROR 4
#define SC_META (JoustNet_Workspace()+104)
static u16 now(void){return GetVsyncCounter()*17u;}
static void release(void){__asm__ volatile("cbi %0,7\n\tcbi %1,7"::"I"(_SFR_IO_ADDR(DDRA)),"I"(_SFR_IO_ADDR(PORTA)):"memory");}
'''
ref=b/'transport_reference.c';ref.write_text(header+s.replace('static __attribute__((noinline)) bool RefSend','__attribute__((noinline)) bool RefSend'))
elf=b/'transport_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_net_transport_avr.c'),str(ref),str(ROOT/'tools/native_net_transport_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hx),str(sym['transport_result']),'critical',str(dump),str(sym['transport_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,int.from_bytes(dump.read_bytes()[sym['transport_case']&4095:(sym['transport_case']&4095)+2],'little') if dump.exists() else None)
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==8192 and timing['asm_max']<=timing['c_max']
report=dict(cases=8192,complete_network_state=True,guarded_packet_and_workspace=True,callback_order_and_arguments=True,hardware_registers=True,caller_clobbers=True,zero_register=True,timing=timing)
(b/'transport113-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)

