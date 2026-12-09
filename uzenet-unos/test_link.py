#!/usr/bin/env python3
"""Execute actual C link/parser against a simulated ESP AT interface and service.
This tests control sequencing and retries, not ESP firmware/electrical timing.
"""
import argparse
import ctypes as C
from pathlib import Path
import subprocess
import tempfile
import server

def main(root):
    with tempfile.TemporaryDirectory(prefix='uos-link-') as d:
        tmp=Path(d);(tmp/'avr').mkdir()
        (tmp/'avr/io.h').write_text('''#include <stdint.h>
extern uint8_t UCSR0B,PORTD,DDRD;
#define PD3 3
#define _BV(x) (1u<<(x))
''')
        (tmp/'stub.c').write_text('''#include <stdint.h>
#include <string.h>
#include "remote/memory.h"
uint8_t UCSR0B,PORTD,DDRD;
volatile uint8_t uos_uart_faults;
uint32_t baud;
UosMemory uos_memory={131072,0,0,546,2};
uint8_t output[1024];uint16_t out_n;
static uint8_t input[1024];static uint16_t in_n,in_p;
void inject(const uint8_t *p,uint16_t n){memcpy(input,p,n);in_n=n;in_p=0;}
void UosUartInit(uint32_t n){baud=n;uos_uart_faults=0;in_n=in_p=0;}
uint8_t UosUartWrite(uint8_t b){if(out_n<1024)output[out_n++]=b;return 1;}
uint8_t UosUartRead(uint8_t *b){if(in_p==in_n)return 0;*b=input[in_p++];return 1;}
void UosTerminalStatus(const char *s){(void)s;}
void UosTerminalRow(uint8_t row,const uint8_t *p){(void)row;(void)p;}
void UosTerminalHistory(const uint8_t *p){(void)p;}
uint8_t UosTerminalBusy(void){return 0;}
''')
        lib=tmp/'link.so'
        subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',
            '-I'+str(tmp),'-I'+str(root),str(root/'remote/link.c'),str(root/'remote/protocol.c'),
            str(tmp/'stub.c'),'-o',str(lib)],check=True)
        dll=C.CDLL(str(lib));out=(C.c_uint8*1024).in_dll(dll,'output');n=C.c_uint16.in_dll(dll,'out_n')
        baud=C.c_uint32.in_dll(dll,'baud');fault=C.c_uint8.in_dll(dll,'uos_uart_faults')
        engine=server.Service();device=bytes.fromhex('021122334455')
        pending=b'';dropped=False;retry_seen=False;last_request=None;hellos=[]
        def inject(data):dll.inject(data,len(data))
        def step(key=0,drop_key=False):
            nonlocal pending,dropped,retry_seen,last_request
            dll.UosLinkService(key)
            sent=bytes(out[:n.value]);n.value=0
            if not sent:return
            if sent==b'\x37':assert baud.value==9600;inject(b'\x38')
            elif sent==b'\x20UNOS0001\x26\x00\x00\x35\x00':inject(b'\x36\x00'+b'\0'*8)
            elif sent==b'+++':inject(b'\r\nOK\r\n')
            elif sent==b'AT+UART_CUR=223722,8,1,0,0\r\n':assert baud.value==9600
            elif sent==b'AT\r\n':assert baud.value==223722;inject(b'\r\nOK\r\n')
            elif sent==b'AT+CIPSTAMAC?\r\n':inject(b'+CIPSTAMAC:"02:11:22:33:44:55"\r\n\r\nOK\r\n')
            elif sent==b'AT+CIPSEND\r\n':inject(b'\r\nOK\r\n>')
            elif sent[0]==0xf9:
                assert sent[1]==len(sent)-2
                body=sent[2:];reply=engine.handle(42,body)
                if body[1]==server.HELLO:
                    assert body[11:17]==device;hellos.append(int.from_bytes(reply[4:8],'little'))
                if drop_key and body[1]==server.POLL and body[8] and not dropped:
                    dropped=True;last_request=sent;return
                if dropped and sent==last_request:retry_seen=True
                inject(bytes((0xf9,len(reply)))+reply)
            else:raise AssertionError(('unexpected ESP command',sent))
        try:
            dll.UosLinkInit()
            for _ in range(500):
                step()
                if dll.UosLinkOnline():break
            else:raise AssertionError('initial connection failed')
            token=hellos[-1]
            # Lose a reply after the server applies a key: an identical retry
            # must recover it without typing the character twice.
            step(ord('A'),True)
            for _ in range(70):step()
            assert dropped and retry_seen and engine.sessions[token].line==b'A'
            step(8)
            for c in b'CALC (12345 * 6789) // 3\r':step(c)
            for _ in range(30):step()
            assert b'27936735' in b'\n'.join(engine.sessions[token].screen.lines)
            fault.value=8
            step()
            for _ in range(900):
                step()
                if len(hellos)>1 and dll.UosLinkOnline():break
            else:raise AssertionError('connection did not recover after UART fault')
            assert hellos[-1]==token
            print('PASS: actual C link/parser + server: saved-link handshake, baud switch, MAC, remote calculation')
            print('PASS: lost key reply retries exactly once; UART fault reconnect resumes the same server session')
        finally:engine.close()
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--uos-root',type=Path,required=True)
    main(p.parse_args().uos_root)
