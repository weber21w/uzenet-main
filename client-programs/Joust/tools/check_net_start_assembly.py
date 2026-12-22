"""Compare network startup with retained C, including borrowed session reuse."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
header='''#include <avr/io.h>
#include <string.h>
#include "joust7800_types.h"
#include "joust_net.h"
#include "joust_chat.h"
#include "joust_prediction.h"
#include "un_minimal.h"
#include "un_cancel.h"
extern u8 JoustNet_SessionReusable __attribute__((alias("um_session_reusable"),used,externally_visible));
extern struct {UnMinimal serial;u8 request[8];u16 seed;u8 status,reason,score_flags;u16 preview;} net;
typedef char state_size[(sizeof(net)==57)?1:-1];
extern u8 joust_network_phase;
extern u16 joust_network_frame,GetVsyncCounter(void);
extern volatile u8 uart_rx_tail,uart_rx_head,uart_tx_tail,uart_tx_head;
#define SC_ONLY 8u
static u16 now(void){return GetVsyncCounter()*17u;}
static void JoustNet_Init(void){UCSR0B=0;__asm__ volatile("cbi %0,7\\ncbi %1,7"::"I"(_SFR_IO_ADDR(DDRA)),"I"(_SFR_IO_ADDR(PORTA)):"memory");}
static void InitUartRxBuffer(void){uart_rx_tail=0;uart_rx_head=0;}
static void InitUartTxBuffer(void){uart_tx_tail=0;uart_tx_head=0;}
'''.replace('static void JoustNet_Init','static void RefInit')
body=(ROOT/'docs/reference/network_start.c.txt').read_text().split('*/\n',1)[1].replace('JoustNet_Start','RefStart').replace('JoustNet_Init','RefInit')
ref=b/'start_reference.c';ref.write_text(header+body)
rows=[]
for mode,part in [(0,0),*((m,j) for m in (1,2) for j in range(8))]:
 elf=b/f'start{mode}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DWITH_UZENET=1','-ffunction-sections','-fdata-sections',f'-DSTART_BATCH={mode}',f'-DSTART_FIRST={part*8192}UL','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'default/native/kernel'),'-I'+str(ROOT/'firmware-client/client'),'-I'+str(ROOT/'firmware-client/include'),str(ROOT/'tests/native_net_start_avr.c'),str(ref),str(ROOT/'tools/native_net_start_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
 r=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['start_result']),'critical',str(dump),str(sym['start_marker'])],capture_output=True,text=True);print(r.stdout,end='',flush=True)
 data=dump.read_bytes() if dump.exists() else b'';at=lambda k:sym[k]&4095
 assert r.returncode==0,(mode,part,r.stderr,data[at('start_error')] if data else None,int.from_bytes(data[at('start_case'):at('start_case')+4],'little') if data else None)
 assert data[at('start_result')]==165 and data[at('start_error')]==data[at('start_zero')]==0
 assert int.from_bytes(data[at('start_case'):at('start_case')+4],'little')==(part+1)*8192
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',r.stdout)[1]);assert t['cases']==8192;rows.append(dict(batch=mode,part=part,**t))
assert all(t['asm_max']<=t['c_max'] for t in rows)
report=dict(game_ram_bytes=1037,native_packed_profile=True,cases=sum(t['cases'] for t in rows),all_phase_flag_pairs=True,all_vsync_words=True,all_session_reuse_bytes=True,uart_and_gpio_state=True,callback_order_and_snapshots=True,callback_mutations=True,caller_clobbers=True,full_game_ram=True,guarded_network_and_chat=True,zero_register=True,batches=rows)
(b/'net-start137-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
