#!/usr/bin/env python3
"""Cycle-level linked-instruction checks for experimental loading/UART service.

Models CPU instructions, sync/DAC edges, UART FIFO and SPI byte completion.
This is not a claim of physical UART, SD or ESP throughput.
"""
import argparse
import hashlib
import json
import re
import subprocess
from pathlib import Path
from uart_model import uart_registers


def load(path):
    symbols = {f[2]: int(f[0], 16) for line in subprocess.check_output(
        ['avr-nm', '-n', str(path)], text=True).splitlines() if len(f := line.split()) == 3}
    ops = {}
    for line in subprocess.check_output(['avr-objdump', '-d', '-z', str(path)], text=True).splitlines():
        m = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
        if m:
            arg = m[4].split(';')[0].strip().split(', ')
            target = re.search(r'; 0x([0-9a-f]+)', m[4])
            ops[int(m[1], 16)] = len(m[2].split()), m[3], arg, int(target[1], 16) if target else None
    return symbols, ops


class CPU:
    def __init__(self, program):
        self.symbols, self.ops = program
        self.uart = uart_registers(self.symbols)
        self.r = [0] * 32
        self.mem = {}
        self.stack = []
        self.cycles = 0
        self.carry = self.zero = self.tflag = self.irq = False
        self.edges, self.dac, self.rx_polls, self.spi = [], [], [], []
        self.rx_reads = 0
        self.spi_last = -10000
        self.spi_complete = -10000
        self.spi_byte_cycles = 16
        self.spi_pending = False
        self.spi_flags = 0
        self.spi_status_read = 0
        self.rx_stream = None
        self.rx_next = 0
        self.rx_period = 640
        self.rx_fifo = []
        self.rx_dor = False
        self.rx_sent = 0
        self.pc = 0
        self.hook = None
        self.timer_running = False
        self.timer_high = 0
        self.timer_flag_writes = []

    def address(self, name):
        return self.symbols[name] & 65535

    def put(self, name, value):
        self.mem[self.address(name)] = value

    def advance_uart(self):
        if self.rx_stream is not None:
            while self.rx_next <= self.cycles and self.rx_sent < len(self.rx_stream):
                if len(self.rx_fifo) == 2:
                    self.rx_dor = True
                else:
                    self.rx_fifo.append(self.rx_stream[self.rx_sent])
                self.rx_sent += 1
                self.rx_next += self.rx_period

    def advance_spi(self):
        if self.spi_pending and self.cycles >= self.spi_complete:
            self.spi_pending = False
            self.spi_flags |= 0x80

    def access_spi_data(self):
        self.advance_spi()
        self.spi_flags &= ~self.spi_status_read
        self.spi_status_read = 0

    def read(self, addr):
        if self.timer_running and addr == 0x84:
            tick = self.cycles % 1820
            self.timer_high = tick >> 8
            return tick & 255
        if self.timer_running and addr == 0x85:
            return self.timer_high
        if addr == self.uart.status:
            self.rx_polls.append(self.cycles)
            if self.rx_stream is not None:
                self.advance_uart()
                return (0x80 if self.rx_fifo else 0) | (8 if self.rx_dor else 0)
        if addr == self.uart.data:
            self.rx_reads += 1
            if self.rx_stream is not None:
                # Arrival between the status sample and UDR read can overrun
                # an already full FIFO; popping first would hide that loss.
                self.advance_uart()
                assert self.rx_fifo
                return self.rx_fifo.pop(0)
        if addr == 0x5f:
            return int(self.carry) | (int(self.zero) << 1) | (int(self.tflag) << 6) | (int(self.irq) << 7)
        if addr == 0x4d:
            # SPIF is sticky across a new transfer. Only SPSR read with
            # the flag set, followed by SPDR access, clears it (644 DS 16.5.2).
            self.advance_spi()
            self.spi_status_read |= self.spi_flags
            return self.spi_flags | 1
        if addr == 0x4e:
            self.access_spi_data()
        return self.r[addr] if addr < 32 else self.mem.get(addr, 0)

    def write(self, addr, value):
        value &= 255
        if addr < 32:
            self.r[addr] = value
        elif addr == 0x36:
            # Timer1 flags are write-one-to-clear, not ordinary SRAM.
            self.mem[addr] = self.mem.get(addr, 0) & ~value
            self.timer_flag_writes.append((self.cycles, value))
        else:
            self.mem[addr] = value
        if addr == 0x5f:
            self.carry, self.zero, self.tflag, self.irq = (bool(value & b) for b in (1, 2, 64, 128))
        if addr == 0x28:
            self.dac.append((self.cycles, value))
        if addr == 0x4e:
            self.access_spi_data()
            assert self.cycles >= self.spi_complete, 'SPI write collision'
            self.spi.append((self.cycles, value))
            self.spi_last = self.cycles
            self.spi_complete = self.cycles + self.spi_byte_cycles
            self.spi_pending = True
        if addr == 0x4c:
            # A later clock change must not lengthen an already completed byte.
            assert self.cycles >= self.spi_complete, 'SPI clock changed during a byte'
            self.spi_byte_cycles = 64 if value & 1 else 16

    def run(self, name=None, limit=2000000, stop=None):
        if name:
            self.pc = self.symbols[name]
        for _ in range(limit):
            if stop and self.pc == self.symbols[stop]:
                return
            if self.hook and self.hook(self):
                continue
            pc = self.pc
            size, op, a, target = self.ops[pc]
            n, cost = pc + size, 1
            reg = lambda x: int(x[1:])
            num = lambda x: int(x, 0)
            if op == 'ldi': self.r[reg(a[0])] = num(a[1])
            elif op in ('mov', 'movw'):
                width = 2 if op == 'movw' else 1
                d, s = reg(a[0]), reg(a[1]); self.r[d:d+width] = self.r[s:s+width]
            elif op == 'lds': self.r[reg(a[0])] = self.read(num(a[1])); cost = 2
            elif op == 'sts': self.write(num(a[0]), self.r[reg(a[1])]); cost = 2
            elif op == 'in': self.r[reg(a[0])] = self.read(num(a[1])+32)
            elif op == 'out': self.write(num(a[0])+32, self.r[reg(a[1])])
            elif op in ('ld', 'st'):
                p = a[1] if op == 'ld' else a[0]
                r = {'X':26,'Y':28,'Z':30}[p[0]]
                addr = self.r[r] | self.r[r+1] << 8
                if op == 'ld': self.r[reg(a[0])] = self.read(addr)
                else: self.write(addr, self.r[reg(a[1])])
                if p.endswith('+'):
                    addr = (addr+1)&65535; self.r[r:r+2] = [addr&255, addr>>8]
                cost = 2
            elif op == 'lpm': self.r[reg(a[0])] = 0; cost = 3
            elif op in ('push', 'pop'):
                if op == 'push': self.stack.append(self.r[reg(a[0])])
                else: self.r[reg(a[0])] = self.stack.pop()
                cost = 2
            elif op in ('andi','ori','or','and','eor'):
                r = reg(a[0]); v = num(a[1]) if op.endswith('i') else self.r[reg(a[1])]
                self.r[r] = self.r[r] & v if op in ('andi','and') else (self.r[r] ^ v if op == 'eor' else self.r[r] | v)
                self.zero = self.r[r] == 0
            elif op == 'swap':
                r = reg(a[0]); self.r[r] = ((self.r[r]<<4) | (self.r[r]>>4)) & 255
            elif op in ('inc','dec','com'):
                r = reg(a[0]); self.r[r] = (self.r[r] ^ 255) if op == 'com' else (self.r[r] + (1 if op=='inc' else -1)) & 255
                self.zero = self.r[r] == 0
                if op == 'com': self.carry = True
            elif op in ('add','adc','sub','subi','sbci','sbc','cp','cpc','cpi'):
                r = reg(a[0]); v = num(a[1]) if op.endswith('i') else self.r[reg(a[1])]
                v += int(self.carry) if op in ('adc','sbci','sbc','cpc') else 0
                v = self.r[r] + v if op in ('add','adc') else self.r[r] - v
                z = self.zero; self.carry = not 0<=v<=255; self.zero = (v&255)==0
                if op in ('sbci','sbc','cpc'): self.zero &= z
                if op not in ('cp','cpc','cpi'): self.r[r] = v&255
            elif op in ('sbiw','adiw'):
                r = reg(a[0]); v = (self.r[r] | self.r[r+1]<<8) + num(a[1]) * (-1 if op=='sbiw' else 1)
                self.r[r:r+2] = [v&255,(v>>8)&255]; self.zero = (v&65535)==0; self.carry = not 0<=v<=65535; cost = 2
            elif op in ('lsr','ror'):
                r = reg(a[0]); old = self.r[r]; self.r[r] = (old>>1) | (128 if op=='ror' and self.carry else 0)
                self.carry = bool(old&1); self.zero = self.r[r]==0
            elif op == 'mul':
                v = self.r[reg(a[0])]*self.r[reg(a[1])]; self.r[:2] = [v&255,v>>8]; self.zero = v==0; self.carry=bool(v&32768); cost=2
            elif op in ('sbi','cbi'):
                addr, bit = num(a[0])+32, 1<<num(a[1]); v = self.read(addr)
                # The 644P's bit instructions write only the selected bit.
                # Other pending W1C flags must not be written back as ones.
                value = (bit if op=='sbi' else 0) if addr==0x36 else (v|bit if op=='sbi' else v&~bit)
                self.write(addr, value); cost = 2
                if addr==0x25: self.edges.append((self.cycles+2,bool(self.read(addr)&1)))
            elif op in ('sbic','sbis','sbrc','sbrs','cpse'):
                if op == 'cpse': skip = self.r[reg(a[0])]==self.r[reg(a[1])]
                else:
                    v = self.read(num(a[0])+32) if op.startswith('sbi') else self.r[reg(a[0])]
                    skip = bool(v & (1<<num(a[1]))) == (op in ('sbis','sbrs'))
                if skip: cost = 1+self.ops[n][0]//2; n += self.ops[n][0]
            elif op in ('breq','brne','brcs','brcc','brts','brtc'):
                v = self.zero if op in ('breq','brne') else self.tflag if op in ('brts','brtc') else self.carry
                if v == (op in ('breq','brcs','brts')): n = target; cost = 2
            elif op == 'rjmp': n = target; cost = 2
            elif op == 'rcall': self.stack.extend([n>>8,n&255]); n = target; cost = 3
            elif op in ('ret','reti'):
                cost = 4
                if not self.stack:
                    self.cycles += cost; return
                low, high = self.stack.pop(), self.stack.pop(); n = high<<8 | low
                if op=='reti': self.irq=True
            elif op in ('sec','clc'): self.carry=op=='sec'
            elif op in ('sei','cli'): self.irq=op=='sei'
            elif op in ('set','clt'): self.tflag=op=='set'
            elif op!='nop': raise AssertionError((hex(pc),op,a))
            self.cycles += cost; self.pc = n
        raise AssertionError('instruction limit')


def main():
    parser=argparse.ArgumentParser(); parser.add_argument('elf'); parser.add_argument('--report'); parser.add_argument('--baseline'); parser.add_argument('--stress',action='store_true'); args=parser.parse_args()
    program=load(args.elf)
    c=CPU(program); c.rx_stream=bytes((1,2,3)); c.rx_period=80
    c.cycles=159
    assert c.read(c.uart.status)==0x80 and c.rx_fifo==[1,2]
    c.cycles=161
    assert c.read(c.uart.data)==1 and c.rx_dor and c.rx_sent==3
    print('UART model: overrun between status and data reads is detected')
    paths={}
    for mode, count in ((0,0),(32,1),(32,2),(32,256),(32,65535)):
        for status in (0,0x80,0x9c):
            for head,tail in ((0,0),(63,3),(0,1)):
                c=CPU(program); c.r[18]=0xa5; c.mem.update({c.uart.status:status,c.uart.data:0x59,0x3e:mode,0x48:1,0x4a:tail})
                c.put('uart_rx_head',head); c.r[28:30]=[count&255,count>>8]
                c.run('Uart_Service')
                paths[(mode,count,status,head,tail)]=c.cycles
                assert c.r[18]==0xa5 and not c.stack
                assert c.rx_reads==bool(status&128)
                assert c.mem[0x48]==(1|(status&28 if status&128 else 0))
                if mode and status&128:
                    assert c.spi==[(c.spi[0][0],0x59)]
                    assert c.r[28] | c.r[29]<<8 == count-1
                    assert bool(c.mem[0x3e]&32)==(count>1)
                    assert c.read(c.address('uart_rx_head'))==head
                else: assert not c.spi
    cycle_values=sorted(set(paths.values()))
    print('Receive helper path cycles:',cycle_values)
    assert cycle_values==[34], [(k,v) for k,v in paths.items() if v!=34][:12]
    print('Receive helper: empty/ring/full/SPI/last-byte/error paths all 34 cycles')
    for head in range(64):
        for tail in range(64):
            for errors in (0,0x1c):
                c=CPU(program); c.mem.update({c.uart.status:0x80,c.uart.data:0x59,0x48:errors,0x4a:tail})
                c.put('uart_rx_head',head); c.run('Uart_Service')
                full=(head+1)&63==tail
                assert c.cycles==34 and c.read(c.address('uart_rx_head'))==(head if full else (head+1)&63)
                assert c.read(0x4a)==tail and c.read(0x48)==(errors|int(full))
                assert ((c.address('uart_rx_buf')+head) in c.mem)==(not full)
                assert full or c.read(c.address('uart_rx_buf')+head)==0x59
    print('Control ring: all head/tail positions, wrap, overflow and sticky errors')
    for head in range(64):
        for tail in range(64):
            c=CPU(program); c.mem[0x4a]=tail; c.put('uart_rx_head',head)
            c.mem[c.address('uart_rx_buf')+tail]=0x59
            c.tflag=c.irq=True
            c.run('Uart_Read_Buffered')
            assert c.carry==(head!=tail)
            assert c.read(0x4a)==((tail+1)&63 if head!=tail else tail)
            assert c.read(c.address('uart_rx_head'))==head
            assert head==tail or c.r[24]==0x59
            assert c.tflag and c.irq
    print('Ring consumer: all 4096 head/tail positions, byte order, masked pointer wrap and preserved T/IRQ')
    for phase in range(1820):
        c=CPU(program); c.cycles=phase; c.timer_running=True; c.irq=True
        c.run('Uart_Lock')
        assert not c.irq and c.cycles%1820 < 1772
    print('Foreground lock: all 1820 timer phases leave at least 49 cycles before next HSYNC')

    for count in range(129):
        c=CPU(program); c.r[18]=count; c.run('Loading_Delay')
        assert c.cycles==10*count+10,(count,c.cycles)
    print('Loading delay: all 129 widths have exact cycle counts')

    base=min(program[1])
    for offset,name in ((0,'Initialize'),(8,'SD_CRC7_Byte'),(10,'SD_CRC16_Byte'),
                        (12,'SD_Wait_FF'),(14,'SD_Command'),(16,'SD_Release'),
                        (18,'SD_Init'),(20,'SD_Read_Sector'),(22,'SD_Read_Sector_Rt'),
                        (28,'FAT_Init'),(30,'FAT_Get_Sector'),(32,'FAT_Read_Sector'),
                        (36,'FAT_Next_Sector'),(38,'FAT_Reset_Sector'),(40,'FAT_Select_Root'),
                        (42,'FAT_Select_Cluster'),(44,'FAT_Get_File_Cluster'),(48,'Bootld_Request'),(52,'__vector_13')):
        assert program[1][base+offset][1]=='rjmp' and program[1][base+offset][3]==program[0][name]
    assert program[0]['Prog_Sector']==0xff90 and program[0]['Prog_Page']==0xffaa
    print('ABI: original vector-table offsets and fixed SPM addresses retained in linked ELF')
    baseline=load(args.baseline) if args.baseline else None
    stacked_sreg=program[0]['sync_pulse']==0x4b
    for flags in range(4):
        for status in (0,0x80,0x9c):
            c=CPU(program); c.mem[0x3e]=flags; c.mem[c.uart.status]=status
            c.put('sync_pulse',25); c.run('update_sound')
            # With stacked SREG both callers spend two more cycles before
            # this helper. Its shared counter step adds three after the edge.
            # Check the full rasterizer call as well as the helper itself.
            lead=2 if stacked_sreg else 0
            assert c.cycles==136-lead and c.edges==[(129-lead,True)]
            assert c.read(c.address('sync_pulse'))==24 and not c.zero
            c=CPU(program); c.mem[0x3e]=flags; c.mem[c.uart.status]=status
            c.put('sync_pulse',25); c.run('hsync_pulse')
            assert c.cycles==151 and c.edges==[(2,False),(138,True)]
            assert c.read(c.address('sync_pulse'))==24 and not c.stack
    for count in range(256):
        c=CPU(program); c.put('sync_pulse',count); c.run('update_sound')
        assert c.r[30]==(count-1)&255
        assert c.read(c.address('sync_pulse'))==c.r[30]
        assert c.zero==(count==1) and not c.stack
    print('Rasterizer HSYNC: unchanged edges and 154-cycle call including RCALL')
    max_gap=0
    for width in range(129):
        c=CPU(program); c.mem.update({0x3e:0xa2,0x84:8}); c.r[28:30]=[255,255]
        c.put('loading_progress',width); c.put('sync_pulse',25)
        c.run('__vector_13')
        # POP restores SREG one cycle later than IN, after the last DAC edge.
        assert c.cycles==1794+int(stacked_sreg) and c.edges==[(20,False),(156,True)]
        assert c.dac==[(383,7 if width else 255),(402+10*width,7 if width==128 else 255),(1699,0)]
        assert c.r[1]==0 and not c.stack
        max_gap=max(max_gap,max(y-x for x,y in zip(c.rx_polls,c.rx_polls[1:])))
    print('Bar: all 129 positions; fixed line timing, black borders, white track/red progress')
    for flags in (2,0x82,0xa2):
        c=CPU(program); c.mem.update({0x3e:flags,0x84:8,0x36:0x27}); c.put('sync_pulse',1); c.run('__vector_13')
        # One fewer epilogue cycle, after every sync edge and UART poll.
        assert c.cycles==18381
        assert c.read(0x36)==0x25 and len(c.timer_flag_writes)==1
        assert c.timer_flag_writes[0][1]==2 and c.timer_flag_writes[0][0]>c.edges[-1][0]
        if baseline:
            b=CPU(baseline); b.mem.update({0x3e:2,0x84:8}); b.put('sync_pulse',1); b.run('__vector_13')
            assert c.edges==b.edges and c.cycles==b.cycles
        max_gap=max(max_gap,max(y-x for x,y in zip(c.rx_polls,c.rx_polls[1:])))
    print('HSYNC/VSYNC: original edges preserved, VSYNC returns one cycle earlier and clears only OCF1A; worst in-ISR polling gap',max_gap,'cycles')

    def stream_case(size,period,phase,width=64):
        c=CPU(program); c.timer_running=True; c.irq=True
        c.mem[0x3e]=0xa2; c.put('sync_pulse',252); c.put('loading_progress',width)
        c.r[14:16]=[size&255,size>>8]; c.r[28:30]=c.r[14:16]
        payload=bytes((i*37+(i>>8)*17)&255 for i in range(size))
        c.rx_stream=payload; c.rx_period=period; c.rx_next=phase
        next_irq=1820; latencies=[]
        def interrupt(cpu):
            nonlocal next_irq
            if not cpu.irq or cpu.cycles<next_irq: return False
            latencies.append(cpu.cycles-next_irq)
            assert latencies[-1]<=4, ('IRQ delayed by receiver',latencies[-1],hex(cpu.pc))
            saved_pc,saved_stack=cpu.pc,cpu.stack
            cpu.stack=[]; cpu.hook=None; cpu.irq=False; cpu.cycles+=6
            cpu.run('__vector_13')
            cpu.irq=True; cpu.pc=saved_pc; cpu.stack=saved_stack; cpu.hook=interrupt
            next_irq=(cpu.cycles//1820+1)*1820
            return True
        c.hook=interrupt
        c.run('upload_fast_active',limit=100000000,stop='upload_fast_crc')
        assert c.cycles>=c.spi_complete, 'payload returned before SPI completed'
        assert not c.rx_dor and not c.read(0x48)
        assert bytes(v for _,v in c.spi)==payload, 'staged payload differs'
        assert c.r[28:30]==[0,0] and not c.read(0x3e)&32
        assert c.r[14:16]==[size&255,size>>8], 'original length was overwritten'
        assert not c.read(c.address('uart_rx_head')), 'payload entered SRAM ring'
        return {'bytes':size,'cycles_per_byte':period,'phase':phase,'bar':width,
                'max_irq_delay':max(latencies,default=0),'cycles':c.cycles,
                'max_poll_gap':max(y-x for x,y in zip(c.rx_polls,c.rx_polls[1:]))}
    cases=[]
    for period in (2480,640,320,160,80,78):
        for phase in (0,1800,1819):
            cases.append(stream_case(1024,period,phase,(phase%129)))
    if args.stress:
        for period in (640,320,80,78):
            cases.append(stream_case(61440,period,127))
        cases.append(stream_case(512,29760,1819))
    print('Continuous UART model:',len(cases),'streams; exact staged bytes, no ring use/overrun/SPI collision, timer interrupt delay <=4 cycles')
    report={'elf':str(Path(args.elf).resolve()),'elf_sha256':hashlib.sha256(Path(args.elf).read_bytes()).hexdigest(),
            'helper_cycles':34,'widths_checked':129,'max_in_irq_poll_gap':max_gap,'streams':cases}

    if args.report: Path(args.report).write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__': main()
