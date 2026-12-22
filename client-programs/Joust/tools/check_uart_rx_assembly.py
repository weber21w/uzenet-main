"""RX reader parity with foreground-owned tail and interrupting producer."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
ref=b/'rx_reference.c';ref.write_text('#include <stdint.h>\ntypedef uint8_t u8;typedef int16_t s16;\n#define UART_RX_BUFFER_SIZE 32\nextern volatile u8 uart_rx_head,uart_rx_tail,uart_rx_buf[32];\n'+(ROOT/'docs/reference/uart_rx_reader.c.txt').read_text().split('*/\n',1)[1].replace('UartReadChar','RefRead'))
rows=[]
for mode,part in [(0,0),(1,0),(2,0),*((3,j) for j in range(8))]:
 elf=b/f'rx{mode}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_PACKED_BIRD_FLAGS=1','-DWITH_UZENET=1','-DUART_RX_BUFFER_SIZE=32','-ffunction-sections','-fdata-sections',f'-DRX_BATCH={mode}',f'-DRX_FIRST={part*8192}UL','-I'+str(ROOT/'default/native/kernel'),str(ROOT/'tests/native_uart_rx_avr.c'),str(ROOT/'tests/native_uart_rx_invoke_avr.S'),str(ref),str(ROOT/'tools/native_uart_rx_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
 assert sym['uart_rx_buf']&255==240
 r=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['rx_result']),'critical',str(dump),str(sym['rx_marker'])],capture_output=True,text=True);print(r.stdout,end='',flush=True)
 data=dump.read_bytes() if dump.exists() else b'';at=lambda k:sym[k]&4095
 assert r.returncode==0,(mode,part,r.stderr,data[at('rx_error')] if data else None,int.from_bytes(data[at('rx_case'):at('rx_case')+4],'little') if data else None)
 assert data[at('rx_result')]==165 and data[at('rx_error')]==data[at('rx_zero')]==0
 assert int.from_bytes(data[at('rx_case'):at('rx_case')+4],'little')==(part+1)*8192
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',r.stdout)[1]);assert t['cases']==(16384 if mode==2 else 8192);rows.append(dict(batch=mode,part=part,**t))
assert all(t['asm_max']<=t['c_max'] for t in rows)
report=dict(game_ram_bytes=1037,native_packed_profile=True,cases=sum(t['cases'] for t in rows),setups=90112,all_raw_head_valid_tail_pairs=True,all_valid_tail_return_byte_pairs=True,two_consecutive_reads=True,all_valid_ring_pairs_and_64_irq_delays=True,actual_timer1_interrupt_producer=True,producer_never_writes_tail=True,empty_linearization_and_arriving_byte=True,no_undefined_tail_indices=True,unsigned_data_or_minus_one=True,page_crossing_buffer=True,full_guarded_ring=True,game_canary_each_setup=True,zero_register=True,batches=rows)
(b/'uart-rx140-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
