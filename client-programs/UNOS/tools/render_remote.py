#!/usr/bin/env python3
"""Render the actual C terminal/compositor with host SPI RAM and cursor stubs.
This verifies framebuffer writes/layout, not the AVR video interrupt or ESP.
"""
from pathlib import Path
import ctypes as C
import struct
import subprocess
import tempfile
import zlib
ROOT=Path(__file__).resolve().parents[1]
def main():
    with tempfile.TemporaryDirectory(prefix='uos-render-') as d:
        tmp=Path(d);(tmp/'avr').mkdir()
        (tmp/'avr/pgmspace.h').write_text('#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char *)(p))\n')
        (tmp/'defines.h').write_text('#define MIX_BANK_SIZE 262\n#define MIX_BUF_SIZE 524\n')
        (tmp/'uzebox.h').write_text('''#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_SL 1024
#define BTN_SR 2048
#define BTN_X 512
#define BTN_Y 2
#define BTN_B 1
#define BTN_SELECT 4
''')
        (tmp/'stub.c').write_text('''#include <stdint.h>
#include <string.h>
#include "uos_spi.h"
uint8_t ram[0x400000];
volatile uint8_t uos_spi_video_request,uos_spi_video_active,uos_spi_busy,uos_audio_bank_ready=1;
uint8_t UosAudioIsEnabled(void){return 0;}
void UosSpiRead(uint8_t b,uint16_t a,void *p,uint16_t n){memcpy(p,ram+((uint32_t)b<<16)+a,n);}
void UosSpiWrite(uint8_t b,uint16_t a,const void *p,uint16_t n){memcpy(ram+((uint32_t)b<<16)+a,p,n);}
void UosSpiSeqWriterInit(UosSpiSeqWriter *w,uint8_t b,uint16_t a){w->bank=b;w->addr=a;}
void UosSpiSeqWriterBytes(UosSpiSeqWriter *w,const uint8_t *p,uint16_t n){UosSpiWrite(w->bank,w->addr,p,n);w->addr+=n;}
void UosSpiSeqWriterEnd(UosSpiSeqWriter *w){(void)w;}
''')
        lib=tmp/'terminal.so'
        subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
            '-I'+str(tmp),'-I'+str(ROOT),str(ROOT/'gfx/uos_gfx.c'),str(ROOT/'cursor.c'),
            str(ROOT/'remote/terminal.c'),str(ROOT/'remote/memory.c'),str(tmp/'stub.c'),'-o',str(lib)],check=True)
        dll=C.CDLL(str(lib));ram=(C.c_uint8*0x400000).in_dll(dll,'ram')
        dll.UosMemoryInit(2);dll.UosCursorInit(184,80);dll.UosTerminalInit()
        text=[b'UNOS REMOTE TERMINAL - SERVER SESSION ACTIVE',b'',b'> CALC (12345 * 6789) // 3',b'27936735',
              b'> INFO',b'SERVER LINUX',b'CLIENT SPI RAM 128 KIB',b'',b'> ECHO HELLO FROM UZENET',b'HELLO FROM UZENET',b'> ']
        for y,line in enumerate(text):dll.UosTerminalRow(y,line.ljust(60,b' '))
        for _ in range(30):dll.UosTerminalService(None)
        assert not dll.UosTerminalBusy()
        before=bytes(ram[:7520])
        # Actual cursor/drag path and desktop restoration, including rightmost
        # legal byte at x=8 on a 376-pixel surface.
        class Input(C.Structure):
            _fields_=[('dx',C.c_int16),('dy',C.c_int16),('buttons',C.c_uint8),('pressed',C.c_uint8),
                      ('key',C.c_uint8),('source',C.c_uint8),('raw',C.c_uint16),('raw_pressed',C.c_uint16)]
        dll.UosCursorHide();dll.UosCursorInit(10,18)
        v=Input(0,0,1,1,0,1,0,0);dll.UosCursorService(C.byref(v));dll.UosTerminalService(C.byref(v))
        v=Input(8,4,1,0,0,1,0,0);dll.UosCursorService(C.byref(v));dll.UosTerminalService(C.byref(v))
        for _ in range(30):dll.UosTerminalService(None)
        assert not dll.UosTerminalBusy() and bytes(ram[:7520])!=before
        # Rendering and repeated history writes must never touch unallocated RAM.
        assert not any(ram[0x20000:])
        assert bytes(ram[0x2000:0x203c])==text[0].ljust(60,b' ')
        bits=bytes(ram[:7520]);scale=3;width,height=376*scale,160*scale
        rows=[]
        for y in range(160):
            row=bytes(v for x in range(376) for v in [0 if bits[y*47+x//8]&(0x80>>(x%8)) else 255]*scale)
            rows.extend([b'\0'+row]*scale)
        def chunk(kind,data):return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
        png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,height,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(b''.join(rows)))+chunk(b'IEND',b'')
        out=ROOT/'default/remote-terminal-preview.png';out.write_bytes(png)
        print('PASS: actual C compositor/font/cursor, initial repaint, local drag and framebuffer bounds')
        print(out)
if __name__=='__main__':main()
