"""Nonblocking four-byte UART TX parity for every byte, tail and valid head."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve()
header='''#include "joust7800_types.h"
#define UART_TX_BUFFER_SIZE 4
extern volatile u8 uart_tx_head,uart_tx_tail,uart_tx_buf[4];
static inline s8 RefSend(u8);
'''
source=(ROOT/'docs/reference/uart_tx_adapter.c.txt').read_text().replace('um_write','RefWrite').replace('s8 UartSendChar(', 'static inline s8 UartSendChar(').replace('UartSendChar','RefSend')
ref=b/'uart_tx_reference.c';ref.write_text(header+source)
timings=[]
for batch,part in [(0,0),*((k,j) for k in range(1,5) for j in (0,1))]:
 elf=b/f'uart_tx_check{batch}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DWITH_UZENET=1','-DUART_TX_BUFFER_SIZE=4',f'-DUART_TX_BATCH={batch}',f'-DUART_TX_PART={part}','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_uart_tx_avr.c'),str(ref),str(ROOT/'tools/native_uart_tx_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['uart_tx_result']),'critical',str(dump),str(sym['uart_tx_marker'])],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 assert run.returncode==0,(batch,part,run.stderr,int.from_bytes(dump.read_bytes()[sym['uart_tx_case']&4095:(sym['uart_tx_case']&4095)+4],'little') if dump.exists() else None)
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert t['cases']==(32768 if batch else 8192);assert t['asm_max']<=t['c_max'];timings.append(t)
timing=dict(cases=sum(t['cases'] for t in timings),asm=sum(t['asm'] for t in timings),c=sum(t['c'] for t in timings),asm_max=max(t['asm_max'] for t in timings),c_max=max(t['c_max'] for t in timings))
report=dict(cases=timing['cases'],all_input_bytes=True,all_raw_tail_bytes=True,all_valid_head_indices=True,no_undefined_out_of_bounds_head_cases=True,full_and_available_rings=True,exact_buffer_contents=True,head_publication=True,tail_unchanged=True,canonical_byte_result=True,zero_register=True,guarded_queue=True,game_ram_canary=True,same_timing_wrapper=True,timing=timing,batches=timings)
(b/'uart-tx130-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
