#!/usr/bin/env python3
"""Timed BL6 command boundary probe; physical UART sampling is not modeled."""
import argparse
import binascii
import hashlib
import json
from pathlib import Path
from check_fast_rx import CPU as BaseCPU, load

F_CPU = 28636360
CONTROL = (F_CPU * 80 + 999999) // 1000000
GUARD = (F_CPU + 999) // 1000


def frame(opcode, payload=b''):
    data = len(payload).to_bytes(2, 'little') + bytes((opcode,)) + payload
    return data + binascii.crc_hqx(data, 0).to_bytes(2, 'little')


def paced(data, period, start=0):
    """Local UART scheduling: 80 us controls, 1 ms after the opcode."""
    events = []
    offset = 0
    when = start
    while offset < len(data):
        size = int.from_bytes(data[offset:offset+2], 'little')
        assert offset + size + 5 <= len(data)
        for value in data[offset:offset+3]:
            events.append((when, value))
            when += CONTROL
        when = events[-1][0] + GUARD + period
        for value in data[offset+3:offset+3+size]:
            events.append((when, value))
            when += period
        for value in data[offset+3+size:offset+5+size]:
            events.append((when, value))
            when += CONTROL
        offset += size + 5
    return events


class CPU(BaseCPU):
    def __init__(self, program, period=80, line=252, width=64):
        super().__init__(program)
        self.rx_stream = b''
        self.events = []
        self.tx = []
        self.tx_pending = []
        self.tx_complete = True  # Explicitly exercise a stale TXC flag.
        self.tx_period = period
        self.udr_trace = []
        self.selected = False
        self.spi_header = []
        self.spi_result = 255
        self.ram = bytearray(131072)
        self.ram_address = 0
        self.payload_writes = []
        self.ram_reads = 0
        self.max_ring = 0
        self.timer_running = self.irq = True
        self.mem.update({0x3e: 0x82, 0x22: 16, self.uart.status: 2})
        self.put('sync_pulse', line)
        self.put('loading_progress', width)
        self.r[17] = 3
        self.next_irq = 1820
        self.irq_delays = []
        self.hook = self.interrupt

    def advance_uart(self):
        while self.rx_sent < len(self.events) and self.events[self.rx_sent][0] <= self.cycles:
            if len(self.rx_fifo) == 2:
                self.rx_dor = True
            else:
                self.rx_fifo.append(self.events[self.rx_sent][1])
            self.rx_sent += 1
        assert not self.rx_dor, ('UART overrun', self.cycles, hex(self.pc), self.rx_sent)

    def advance_tx(self):
        while self.tx_pending and self.tx_pending[0] <= self.cycles:
            self.tx_pending.pop(0)
            if not self.tx_pending:
                self.tx_complete = True

    def read(self, addr):
        if addr == 0x4e:
            assert self.cycles >= self.spi_complete, 'SPI result read before completion'
            self.access_spi_data()
            return self.spi_result
        value = super().read(addr)
        if addr == self.uart.status:
            self.advance_tx()
            value |= (0x20 if len(self.tx_pending) < 2 else 0)
            value |= (0x40 if self.tx_complete else 0) | (self.mem.get(addr, 0) & 3)
        if addr == self.uart.data:
            self.udr_trace.append(self.cycles)
        return value

    def write(self, addr, value):
        if addr == self.uart.status:
            self.advance_tx()
            if value & 0x40:
                self.tx_complete = False
            value &= 3
        if addr == self.uart.data:
            self.advance_tx()
            assert len(self.tx_pending) < 2, 'TX register overwrite'
            end = max(self.cycles, self.tx_pending[-1] if self.tx_pending else 0) + self.tx_period
            self.tx_pending.append(end)
            self.tx.append((self.cycles, end, value))
        if addr == 0x22:
            selected = not bool(value & 16)
            if selected and not self.selected:
                self.spi_header = []
            if not selected and self.selected:
                assert self.cycles >= self.spi_complete, 'CS raised before SPI byte completed'
            self.selected = selected
        if addr == 0x4e:
            assert self.selected, 'SPI RAM transfer with CS high'
            self.spi_result = 255
            if len(self.spi_header) < 4:
                self.spi_header.append(value)
                if len(self.spi_header) == 4:
                    assert self.spi_header[0] in (2, 3)
                    self.ram_address = int.from_bytes(bytes(self.spi_header[1:]), 'big')
            else:
                assert self.ram_address < len(self.ram)
                if self.spi_header[0] == 2:
                    self.ram[self.ram_address] = value
                    self.payload_writes.append(value)
                else:
                    self.spi_result = self.ram[self.ram_address]
                    self.ram_reads += 1
                self.ram_address += 1
        super().write(addr, value)
        if addr in (self.address('uart_rx_head'), 0x4a):
            queued = (self.mem.get(self.address('uart_rx_head'), 0) - self.mem.get(0x4a, 0)) & 63
            self.max_ring = max(self.max_ring, queued)
        assert not self.mem.get(0x48, 0), ('UART/ring error', self.cycles, hex(self.pc))

    def interrupt(self, cpu):
        assert cpu is self
        if self.pc == self.symbols['upload_failed']:
            raise AssertionError(('frame rejected', self.cycles, self.r[2:4], self.rx_sent))
        if not self.irq or self.cycles < self.next_irq:
            return False
        self.irq_delays.append(self.cycles - self.next_irq)
        assert self.irq_delays[-1] <= 4, ('IRQ delayed', self.irq_delays[-1], hex(self.pc))
        saved_pc, saved_stack = self.pc, self.stack
        self.stack, self.hook, self.irq = [], None, False
        self.cycles += 6
        self.run('__vector_13')
        self.irq, self.pc, self.stack, self.hook = True, saved_pc, saved_stack, self.interrupt
        self.next_irq = (self.cycles // 1820 + 1) * 1820
        return True


def run_case(program, size, period, phase, line, width, progress=False):
    c = CPU(program, period, line, width)
    payload = bytes((i * 37 + (i >> 8) * 17) & 255 for i in range(size))
    opcode = ord('W') if progress else 20 if not size else ord('R') if size == 4 else ord('F')
    data = frame(opcode, payload)
    tail = frame(20) if progress else b''
    c.events = paced(data + tail, period, phase)
    stop = {ord('W'):'upload_write',ord('F'):'upload_flash',ord('R'):'upload_argument',20:'upload_progress'}[opcode]
    c.run('upload_command', limit=30000000, stop=stop)
    assert bytes(c.payload_writes) == payload, 'SPI payload differs'
    assert c.ram_reads == (size + 1 if size else 0), 'CRC pipeline read count differs'
    assert c.r[2] | c.r[3] << 8 == binascii.crc_hqx(data[:-2], 0), 'CRC differs'
    assert c.r[14] | c.r[15] << 8 == size
    assert c.rx_sent >= len(data) and c.selected == (opcode == ord('R')) and not c.read(0x3e) & 32
    head, pos = c.read(c.address('uart_rx_head')), c.read(0x4a)
    queued = []
    while pos != head:
        queued.append(c.read(c.address('uart_rx_buf') + pos))
        pos = (pos + 1) & 63
    assert bytes(queued) == tail[:len(queued)], 'queued progress differs'
    return dict(bytes=size, cycles_per_byte=period, phase=phase, line=line, width=width,
                progress=progress, cycles=c.cycles, max_ring=c.max_ring,
                max_irq_delay=max(c.irq_delays, default=0))


def reply_handoff(program, period, phase, line):
    c = CPU(program,period,line)
    c.cycles = phase
    c.r[2:4] = [0x2b,0x2b]
    data = frame(ord('F'),bytes(range(256))*2)
    interrupt = c.interrupt
    def schedule(cpu):
        if len(c.tx) == 5 and not c.events:
            c.events = paced(data,period,c.tx[-1][1]+period)
        return interrupt(cpu)
    # interrupt() restores the normal hook on return, so install the scheduler
    # again for each foreground instruction until the response starts.
    def hook(cpu):
        result = schedule(cpu)
        c.hook = hook
        return result
    c.hook = hook
    c.run('upload_write_complete',limit=3000000,stop='upload_flash')
    assert bytes(v for _,_,v in c.tx) == b'\6+\0+\0'
    assert bytes(c.payload_writes) == data[3:-2]
    assert c.rx_sent == len(data) and not c.read(0x48)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('elf')
    p.add_argument('--report')
    p.add_argument('--stress', action='store_true')
    a = p.parse_args()
    program = load(a.elf)
    results = []
    # The ISR reads TCNT1L and replaces Timer1's shared high-byte latch.
    # Standalone guard sweeps cannot expose a foreground sample interrupted
    # between its low/high reads; run the actual ISR in these sweeps too.
    for line in (252, 1, 25):
        for phase in range(1820):
            c = CPU(program, 78, line, 128)
            c.cycles = phase
            c.run('Uart_Lock')
            assert not c.irq and c.cycles % 1820 < 1772, ('interrupted timer sample',line,phase,c.cycles)
    print('Timer latch: all 5460 foreground phases with normal/VSYNC/bar interrupts pass',flush=True)
    for period in (80, 78):
        for phase, line, width in ((0,252,0), (1800,1,64), (1819,25,128)):
            result = run_case(program, 519, period, phase, line, width, True)
            results.append(result)
            print(json.dumps(result), flush=True)
    for phase in range(0,1820,29):
        for size,line in ((0,1),(4,25)):
            run_case(program,size,78,phase,line,phase%129)
    print('Parser phase sweep: 126 zero-payload progress/four-byte read commands pass')
    for period in (80,78):
        c=CPU(program,period)
        c.events=list(enumerate(frame(ord('F'),bytes(512))))
        c.events=[(i*period,b) for i,b in c.events]
        try:
            c.run('upload_command',limit=1000000,stop='upload_flash')
        except AssertionError as error:
            assert error.args[0][0] == 'UART overrun', error
        else:
            raise AssertionError('unpaced negative control unexpectedly passed')
    print('Negative controls: continuous unpaced command headers overrun at both rates')
    for period in (80,78):
        for phase,line in ((0,252),(1800,1),(1819,25)):
            reply_handoff(program,period,phase,line)
    print('Reply handoff: six immediate server responses, quoted CRC and VSYNC/bar boundaries pass')
    if a.stress:
        for period, size, phase, line, width, progress in (
                (80,61440,0,252,64,False), (78,61440,1800,1,127,False),
                (78,65394,1819,25,128,True)):
            result = run_case(program,size,period,phase,line,width,progress)
            results.append(result)
            print(json.dumps(result), flush=True)
    for period in (80, 78, 29840):
        for phase in (0, 1720, 1819):
            for crc in (0x2b00, 0x0055, 0x152b):
                c = CPU(program, period)
                c.cycles = phase
                c.r[2:4] = [crc & 255, crc >> 8]
                c.run('upload_complete')
                expected = bytes((6, crc & 255, crc >> 8)).replace(b'+', b'+\0')
                assert bytes(v for _,_,v in c.tx) == expected
                assert c.cycles >= c.tx[-1][1], 'reply returned before last stop bit'
                assert c.tx_complete and c.irq and c.mem[c.uart.status] == 2
    print('TX drain: 27 cases, stale TXC, quoted CRC, 9600/high baud and timer boundaries pass')
    for remaining in range(1,81):
        c=CPU(program)
        c.tx_pending=[remaining]
        c.tx_complete=False
        c.r[24]=0x55
        c.run('upload_send_nowait')
        c.run('upload_tx_complete')
        assert c.cycles >= c.tx[-1][1], ('previous byte raced TXC clear',remaining)
    print('TX race: all 80 remaining-cycle phases of an already-shifting byte pass')
    if a.report:
        Path(a.report).write_text(json.dumps(dict(elf_sha256=hashlib.sha256(Path(a.elf).read_bytes()).hexdigest(),
            control_cycles=CONTROL, header_guard_cycles=GUARD, frames=results,
            parser_phase_cases=126, unpaced_negative_cases=2, reply_handoff_cases=6,
            tx_cases=27, tx_race_cases=80, interrupted_timer_cases=5460),indent=2)+'\n')


if __name__ == '__main__':
    main()
