#!/usr/bin/env python3
"""Experimental grant transport: run linked AVR instructions with timed peers.

Use ONLY with the isolated boot-grant-probe ELF. The default transport still
uses the existing pacing model. This does not model ESP-AT or UART sampling.
"""
import argparse
import binascii
import hashlib
import json
from pathlib import Path
from check_fast_frames import CPU as BaseCPU, frame
from check_fast_rx import load


class CPU(BaseCPU):
    def __init__(self, program, data, period, line, width, latency):
        super().__init__(program, period, line, width)
        self.parts = [data[:3]]
        if len(data) > 5:
            self.parts.append(data[3:-2])
        self.parts.append(data[-2:])
        self.grants = []
        self.latency = latency

    def write(self, addr, value):
        super().write(addr, value)
        if addr == self.uart.data and value == 0x11:
            i = len(self.grants)
            assert i < len(self.parts), 'extra grant'
            assert self.rx_sent == len(self.events), 'grant before previous portion completed'
            if i == 1 and len(self.parts) == 3:
                assert self.mem[0x3e] & 32 and self.selected, 'payload grant before direct SPI armed'
            if i == len(self.parts) - 1:
                assert not self.mem[0x3e] & 32 and not self.selected, 'CRC grant before readback finished'
            self.grants.append(self.cycles)
            # Peer starts only after receiving the grant's final stop bit.
            # No artificial 80 us control spacing or 1 ms header guard.
            start = self.tx[-1][1] + self.latency + self.tx_period
            self.events += [(start + j*self.tx_period, b) for j,b in enumerate(self.parts[i])]


def run_case(program, size, period, phase, line, width=64, latency=0):
    payload = bytes((i*37 + (i>>8)*17)&255 for i in range(size))
    opcode = 20 if not size else ord('R') if size == 4 else ord('W') if size%519 == 0 else ord('F')
    data = frame(opcode, payload)
    c = CPU(program, data, period, line, width, latency)
    c.cycles = phase
    stop = {20:'upload_progress',ord('R'):'upload_argument',ord('W'):'upload_write',ord('F'):'upload_flash'}[opcode]
    c.run('upload_command', limit=30000000, stop=stop)
    assert bytes(c.payload_writes) == payload
    assert c.ram_reads == (size + 1 if size else 0), 'CRC pipeline read count differs'
    assert c.r[2] | c.r[3]<<8 == binascii.crc_hqx(data[:-2], 0)
    assert c.r[14] | c.r[15]<<8 == size
    assert c.rx_sent == len(data) and c.max_ring <= 3
    assert not c.read(0x3e) & 32 and len(c.grants) == (3 if size else 2)
    assert c.selected == (opcode == ord('R'))
    return dict(bytes=size, cycles_per_byte=period, phase=phase, line=line,
                width=width, peer_latency_cycles=latency, cycles=c.cycles,
                max_ring=c.max_ring, grants=len(c.grants),
                max_irq_delay=max(c.irq_delays,default=0))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('elf')
    p.add_argument('--report')
    p.add_argument('--stress', action='store_true')
    a = p.parse_args()
    program = load(a.elf)
    results = []
    for period in (80,78):
        for phase,line,width in ((0,252,0),(1800,1,64),(1819,25,128)):
            for latency in (0,18200):
                result = run_case(program,519,period,phase,line,width,latency)
                results.append(result)
                print(json.dumps(result),flush=True)
    for phase in range(0,1820,29):
        for size,line in ((0,1),(4,25)):
            run_case(program,size,78,phase,line,phase%129)
    print('Grant parser: 126 empty/four-byte command phases pass',flush=True)
    for size in (1, 2, 3, 255, 256, 257):
        result = run_case(program, size, 78, 1819, 25, 128)
        results.append(result)
    print('CRC pipeline: short/byte-boundary payloads, exactly one unused read, SPI completion pass', flush=True)
    if a.stress:
        for period,size,phase,line,width in (
                (80,61440,0,252,64),(78,61440,1800,1,127),(78,65394,1819,25,128),
                (78,65535,1819,25,128)):
            result = run_case(program,size,period,phase,line,width)
            results.append(result)
            print(json.dumps(result),flush=True)
    if a.report:
        Path(a.report).write_text(json.dumps(dict(
            elf_sha256=hashlib.sha256(Path(a.elf).read_bytes()).hexdigest(),
            scope='isolated grant prototype, linked AVR instruction model; no ESP-AT/hardware qualification',
            frames=results, parser_phase_cases=126),indent=2)+'\n')


if __name__ == '__main__':
    main()
