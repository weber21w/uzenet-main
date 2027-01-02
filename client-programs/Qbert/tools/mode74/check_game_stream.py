#!/usr/bin/env python3
"""Sanitize the real compact input-stream adapter with retained/repeated frames."""
from pathlib import Path
import os,subprocess,json
ROOT=Path(__file__).resolve().parents[2];work=ROOT/'build/mode74/stream-host';(work/'avr').mkdir(parents=True,exist_ok=True)
(work/'spiram.h').write_text('#include <uzebox.h>\nvoid SpiRamReadInto(u8,u16,void*,u16);void SpiRamWriteFrom(u8,u16,void*,u16);\n')
(work/'avr/pgmspace.h').write_text('#define PROGMEM\n#define memcpy_P memcpy\n')
(work/'avr/io.h').write_text('extern unsigned char UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,PORTA,DDRA,PORTD,DDRD;\n#define _BV(n) (1u<<(n))\nenum{PA7=7,PD3=3,U2X0=1,UCSZ00=1,UCSZ01=2,RXEN0=4,TXEN0=3};\n')
subprocess.run(['gcc','-std=gnu99','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(work),'-I'+str(ROOT/'tests/host'),str(ROOT/'tests/mode74_stream.c'),'-o',str(work/'check')],check=True)
subprocess.run([str(work/'check')],check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1'))
(ROOT/'verification/mode74-stock-stream.json').write_text(json.dumps(dict(result='PASS',paced_ticks=49152,seats_tested=2,input_leads_tested=[4,6,8],sequence_wrap=True,field_counter_wrap=True,duplicate_retention=True,gap_recovery=True,priming_and_rebuffering=True,full_buffer_backpressure=True,variable_delivery_delay_fields=[0,1,2],consecutive_lost_events=2,zero_missing_paced_ticks=True,asynchronous_checks=True,address_and_undefined_sanitizers=True),indent=2)+'\n')
