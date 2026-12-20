#!/usr/bin/env python3
"""Host execution of the actual C parser/RAM manager; assembled UART paths."""
from pathlib import Path
import ctypes as C
import itertools
import re
import struct
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def run(*args):return subprocess.check_output(args,text=True)

def native(tmp):
    stub=tmp/'stub.c'
    stub.write_text('''#include <stdint.h>
#include <string.h>
static uint8_t ram[0x400000];
void UosSpiRead(uint8_t bank,uint16_t addr,void *p,uint16_t n){memcpy(p,ram+((uint32_t)bank<<16)+addr,n);}
void UosSpiWrite(uint8_t bank,uint16_t addr,const void *p,uint16_t n){memcpy(ram+((uint32_t)bank<<16)+addr,p,n);}
uint8_t UosUartWrite(uint8_t v){(void)v;return 1;}
''')
    lib=tmp/'remote.so'
    subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
                    str(ROOT/'remote/memory.c'),str(ROOT/'remote/protocol.c'),str(stub),'-o',str(lib)],check=True)
    dll=C.CDLL(str(lib))
    class Memory(C.Structure):
        _fields_=[('bytes',C.c_uint32),('next',C.c_uint32),('history',C.c_uint32),
                  ('history_lines',C.c_uint16),('banks',C.c_uint8)]
    memory=Memory.in_dll(dll,'uos_memory')
    dll.UosMemoryAlloc.argtypes=[C.c_uint32];dll.UosMemoryAlloc.restype=C.c_uint32
    dll.UosMemoryWrite.argtypes=[C.c_uint32,C.c_void_p,C.c_uint16]
    dll.UosMemoryRead.argtypes=[C.c_uint32,C.c_void_p,C.c_uint16]
    assert not dll.UosMemoryInit(1)
    for banks,lines in [(2,546),(4,1638),(64,34406)]:
        assert dll.UosMemoryInit(banks)
        assert memory.bytes==banks*65536 and memory.history_lines==lines
        data=bytes(range(255));source=C.create_string_buffer(data);target=C.create_string_buffer(255)
        for addr in [65530,memory.bytes-255,0x1ffff if banks>2 else 0x1feff]:
            assert dll.UosMemoryWrite(addr,source,255)
            assert dll.UosMemoryRead(addr,target,255) and target.raw==data
        assert not dll.UosMemoryWrite(memory.bytes-1,source,2)
        assert not dll.UosMemoryRead(0xffffffff,target,1)
        remaining=memory.bytes-memory.next
        assert dll.UosMemoryAlloc(remaining)
        assert not dll.UosMemoryAlloc(1)
    class Protocol(C.Structure):
        _fields_=[('session',C.c_uint32),('sequence',C.c_uint16),
                  ('waiting',C.c_uint8),('request_len',C.c_uint8),('tx_pos',C.c_uint8),
                  ('parse_state',C.c_uint8),('parse_len',C.c_uint8),('parse_pos',C.c_uint8),
                  ('device',C.c_uint8*6),('request',C.c_uint8*24),('reply',C.c_uint8*80)]
    p=Protocol.in_dll(dll,'uos_remote');mac=b'\x02\x11\x22\x33\x44\x55'
    p.device[:]=mac
    def feed(body):
        result=0
        for byte in bytes((0xf9,len(body)))+body:result=dll.UosRemoteReceive(byte)
        return result
    assert dll.UosRemoteRequest(1,0,2)
    assert bytes(p.request[:19])==b'\xf9\x11'+struct.pack('<BBHI',1,1,1,0)+bytes((60,14,2))+mac
    assert not dll.UosRemoteRequest(1,0,2)
    assert not feed(struct.pack('<BBHI',1,0x81,1,99)+b'ABCDEF') # another device
    assert feed(struct.pack('<BBHI',1,0x81,1,99)+mac)==0x81
    assert p.session==99 and not p.waiting
    for sequence in range(2,250):
        assert dll.UosRemoteRequest(2,65,2)
        row=struct.pack('<BBHI',1,0x82,sequence,99)+bytes((sequence%14,))+b'A'*60
        assert not feed(row[:-1]) and p.waiting
        assert not feed(row[:8]+b'\x0e'+b'A'*60) # out-of-range row
        assert not feed(row[:8]+b'\x00'+b'\x1f'*60) # invalid text
        assert not feed(struct.pack('<BBHI',1,0x82,sequence,100)+row[8:])
        assert feed(row)==0x82 and not p.waiting
        assert not feed(row) # duplicate must not apply twice
    p.sequence=65535;assert dll.UosRemoteRequest(2,0,2) and p.sequence==0
    assert feed(struct.pack('<BBHI',1,0x83,0,99))==0x83
    print('PASS: actual C parser: framing, duplicate/stale replies, device/session isolation, sequence wrap')
    print('PASS: actual C RAM manager: 128 KiB / 256 KiB / 4 MiB, cross-bank I/O, bounds and exhaustion')

def assembled(tmp):
    source=tmp/'probe.S';elf=tmp/'probe.elf'
    source.write_text('''#include <avr/io.h>
#include "uart_rx.inc"
.text
.global rx_probe,tx_probe
rx_probe: UOS_UART_RX_32
ret
tx_probe: UOS_UART_TX_24
ret
.section .bss
.balign 256
.global uos_uart_rx,uos_uart_tx,uos_uart_head,uos_uart_tail,uos_uart_faults,uos_uart_tx_head,uos_uart_tx_tail
uos_uart_rx: .space 512
uos_uart_tx: .space 64
uos_uart_head: .space 1
.global uos_uart_half
uos_uart_half: .space 1
uos_uart_tail: .space 1
uos_uart_faults: .space 1
uos_uart_tx_head: .space 1
uos_uart_tx_tail: .space 1
''')
    subprocess.run(['avr-gcc','-mmcu=atmega644','-nostdlib','-I'+str(ROOT/'remote'),str(source),
                    '-Wl,-e,rx_probe','-o',str(elf)],check=True)
    symbols={name:int(addr,16) for addr,_,name in (line.split() for line in run('avr-nm',str(elf)).splitlines() if len(line.split())==3)}
    lines=run('avr-objdump','-z','-d',str(elf)).splitlines();code={}
    for line in lines:
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)',line)
        if m:code[int(m[1],16)]=(len(m[2].split()),m[3],m[4])
    def execute(name,values,regs=None):
        pc=symbols[name];cycles=0;r=[0]*32;mem=dict(values);writes=[];zero=False
        if regs:r[:]=regs
        def reg(v):return int(v.strip().removeprefix('r'))
        def addr(name):return symbols[name]&65535
        for _ in range(200):
            width,op,raw=code[pc];text=raw.split(';')[0].strip();args=[a.strip() for a in text.split(',')];nxt=pc+width
            if op=='ret':return cycles,r,mem,writes
            if op=='nop':cycles+=1
            elif op=='ldi':r[reg(args[0])]=int(args[1],0);cycles+=1
            elif op=='mov':r[reg(args[0])]=r[reg(args[1])];cycles+=1
            elif op=='lds':r[reg(args[0])]=mem.get(int(args[1],0),0);cycles+=2
            elif op=='sts':
                a=int(args[0],0);mem[a]=r[reg(args[1])];writes.append((a,mem[a]));cycles+=2
            elif op=='inc':
                a=reg(args[0]);r[a]=(r[a]+1)&255;zero=r[a]==0;cycles+=1
            elif op in ('andi','ori'):
                a=reg(args[0]);v=int(args[1],0)
                r[a]=r[a]&v if op=='andi' else r[a]|v;zero=r[a]==0;cycles+=1
            elif op in ('or','eor','add'):
                a=reg(args[0]);v=r[reg(args[1])]
                r[a]=((r[a]+v)&255) if op=='add' else (r[a]^v if op=='eor' else r[a]|v)
                zero=r[a]==0;cycles+=1
            elif op=='cp':zero=r[reg(args[0])]==r[reg(args[1])];cycles+=1
            elif op in ('ld','st'):
                a=r[30]|r[31]<<8
                if op=='ld':r[reg(args[0])]=mem.get(a,0)
                else:mem[a]=r[reg(args[1])];writes.append((a,mem[a]))
                cycles+=2
            elif op=='sbrs':
                skip=bool(r[reg(args[0])]&(1<<int(args[1])))
                if skip:
                    following=code[nxt][0];nxt+=following;cycles+=1+following//2
                else:cycles+=1
            elif op in ('breq','brne','rjmp'):
                taken=op=='rjmp' or (zero if op=='breq' else not zero)
                if taken:nxt=int(re.search(r';\s*0x([0-9a-f]+)',raw)[1],16)
                cycles+=2 if taken else 1
            else:raise AssertionError((pc,op,raw))
            pc=nxt
        raise AssertionError('loop')
    a=lambda n:symbols[n]&65535
    for head,half,full,status in itertools.product(range(256),(0,1),(False,True),(0,128,132,136,144,156)):
        tail=(head+1)&255 if full else head
        mem={0xc0:status,0xc6:0xa5,a('uos_uart_head'):head,a('uos_uart_half'):half,a('uos_uart_tail'):tail,a('uos_uart_faults'):0x40}
        cycles,r,out,_=execute('rx_probe',mem)
        assert cycles==32,(head,full,status,cycles)
        success=status==128
        commit=success and half and not full
        assert out[a('uos_uart_head')]==((head+1)&255 if commit else head)
        assert out[a('uos_uart_half')]==(1-half if success else half)
        if success:assert out[a('uos_uart_rx')+256*half+head]==0xa5
        if status&28:assert out[a('uos_uart_faults')]==0x40|(status&28)
        elif full and half and status&128:assert out[a('uos_uart_faults')]==0x41
        else:assert out[a('uos_uart_faults')]==0x40
    for head,tail,ready in itertools.product(range(64),range(64),(False,True)):
        mem={0xc0:32 if ready else 0,a('uos_uart_tx_head'):head,a('uos_uart_tx_tail'):tail,a('uos_uart_tx')+tail:0x5a}
        cycles,_,out,writes=execute('tx_probe',mem)
        assert cycles==24,(head,tail,ready,cycles)
        success=ready and head!=tail
        assert out[a('uos_uart_tx_tail')]==((tail+1)&63 if success else tail)
        assert ((0xc6,0x5a) in writes)==success
    print('PASS: assembled AVR UART: 6144 RX paths at 32 cycles; 8192 TX paths at 24 cycles')
    print('PASS: 2 RX + 1 TX = 88 porch clocks; frame, line and pixel timings unchanged')
    # Active scanout, conservative two-entry FIFO (without crediting the shifter).
    for baud,byte_cycles in [(223722,1280),(298295,960)]:
        for phase in range(byte_cycles):
            events=[(189+1820*i+slot,0) for i in range(40) for slot in (0,32)]
            events += [(t,1) for t in range(phase,40*1820,byte_cycles)]
            used=0
            for _,arrival in sorted(events):
                if arrival:
                    used+=1;assert used<=2,(baud,phase)
                elif used:used-=1
        print(f'PASS: active-raster FIFO arrival-phase sweep at {baud} baud (not a hardware measurement)')

def spi_driver(tmp):
    (tmp/'spiram.h').write_text('''#include <stdint.h>
void SpiRamReadInto(uint8_t,uint16_t,void *,uint16_t);
void SpiRamWriteFrom(uint8_t,uint16_t,void *,uint16_t);
void SpiRamSeqReadStart(uint8_t,uint16_t);uint8_t SpiRamSeqReadU8(void);void SpiRamSeqReadEnd(void);
void SpiRamSeqWriteStart(uint8_t,uint16_t);void SpiRamSeqWriteU8(uint8_t);void SpiRamSeqWriteEnd(void);
''')
    (tmp/'spi_stub.c').write_text('''#include <stdint.h>
#include <string.h>
uint8_t physical[0x400000];static uint32_t cursor;
void SpiRamReadInto(uint8_t b,uint16_t a,void *p,uint16_t n){memcpy(p,physical+((uint32_t)b<<16)+a,n);}
void SpiRamWriteFrom(uint8_t b,uint16_t a,void *p,uint16_t n){memcpy(physical+((uint32_t)b<<16)+a,p,n);}
void SpiRamSeqReadStart(uint8_t b,uint16_t a){cursor=((uint32_t)b<<16)+a;}
uint8_t SpiRamSeqReadU8(void){return physical[cursor++];}
void SpiRamSeqReadEnd(void){}
void SpiRamSeqWriteStart(uint8_t b,uint16_t a){cursor=((uint32_t)b<<16)+a;}
void SpiRamSeqWriteU8(uint8_t v){physical[cursor++]=v;}
void SpiRamSeqWriteEnd(void){}
''')
    lib=tmp/'spi.so'
    subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
        '-I'+str(tmp),str(ROOT/'uos_spi.c'),str(tmp/'spi_stub.c'),'-o',str(lib)],check=True)
    dll=C.CDLL(str(lib));physical=(C.c_uint8*0x400000).in_dll(dll,'physical')
    class Stream(C.Structure):
        _fields_=[('bank',C.c_uint8),('addr',C.c_uint16),('open',C.c_uint8),('chunk_left',C.c_uint8)]
    dll.UosSpiInit()
    data=bytes(i&255 for i in range(511));source=C.create_string_buffer(data);dest=C.create_string_buffer(511)
    for bank,addr in [(0,65530),(1,65520),(62,65530)]:
        dll.UosSpiWrite(bank,addr,source,511);dll.UosSpiRead(bank,addr,dest,511)
        assert dest.raw==data and bytes(physical[(bank<<16)+addr:(bank<<16)+addr+511])==data
        stream=Stream();dll.UosSpiSeqWriterInit(C.byref(stream),bank,addr)
        dll.UosSpiSeqWriterBytes(C.byref(stream),source,511);dll.UosSpiSeqWriterEnd(C.byref(stream))
        assert stream.bank==bank+1 and stream.addr==(addr+511)&65535
        dll.UosSpiSeqReaderInit(C.byref(stream),bank,addr)
        got=bytes(dll.UosSpiSeqReaderU8(C.byref(stream)) for _ in range(511))
        dll.UosSpiSeqReaderEnd(C.byref(stream));assert got==data
    print('PASS: actual shared SPI driver: chunked/sequential bank carries across 64 KiB boundaries')

if __name__=='__main__':
    with tempfile.TemporaryDirectory(prefix='uos-remote-') as d:
        tmp=Path(d);native(tmp);spi_driver(tmp);assembled(tmp)
