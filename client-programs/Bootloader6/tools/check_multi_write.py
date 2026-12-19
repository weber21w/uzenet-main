#!/usr/bin/env python3
"""Run linked W receiver and CMD25 writer, including timed SPI/UART/HSYNC.

The card is a protocol model. NAND performance and physical bus integrity are
not measured. Optional baseline executes the preceding CMD24 image identically.
"""
import argparse
import hashlib
import json
from pathlib import Path
from check_grant_rx import CPU as GrantCPU
from check_fast_rx import CPU as InstructionCPU, load
from check_fast_frames import F_CPU
from sd_multi_model import MultiCard
from unfs_protocol import frame, write_request
from unfs_fat import SectorWrite


class CPU(GrantCPU):
    def __init__(self, program, request, card, flags=3):
        super().__init__(program, request, 80, 252, 64, 0)
        self.card = card
        self.writing = self.baseline = False
        self.mem[0x2b] = 64
        self.r[17] = flags

    def write(self, addr, value):
        if addr == 0x4e and self.writing:
            if self.selected and not self.baseline:
                assert self.spi_byte_cycles == 16, 'sector RAM fetch is not at fCPU/2'
            if self.card.selected:
                assert self.spi_byte_cycles == 64, 'SD transfer is not at fCPU/8'
        if addr == 0x2b:
            selected = not bool(value & 64)
            assert not (selected and self.selected), 'SD and RAM selected together'
            self.card.select(selected)
        if addr == 0x22 and not value & 16:
            assert not self.card.selected, 'RAM selected while SD owns SPI'
        if addr == 0x4e and not self.selected:
            self.card.transfer(value)
            self.spi_result = self.card.result
            InstructionCPU.write(self, addr, value)
        else:
            super().write(addr, value)

    def interrupt(self, cpu):
        if (self.pc == self.symbols['sdwrite_busy'] and self.card.remaining is None
                and self.r[23:26] == [0, 0, 16]):
            # Preserve the real initialization; shorten only permanent-fault
            # countdowns, exercising byte borrows without millions of polls.
            self.r[23:26] = [1, 1, 0]
        return super().interrupt(cpu)


def exercise(program, addresses, flags=3, card_options=None, damage=None, baseline=False):
    writes = [SectorWrite('data', lba, bytes((i * 19 + j * 37) & 255 for j in range(512)))
              for i, lba in enumerate(addresses)]
    step = 1 if flags & 2 else 512
    request = write_request(writes, bool(flags & 2))
    if baseline:
        request = frame(b'W', b''.join((w.lba * step).to_bytes(4, 'little') + w.packet() for w in writes))
    if damage == 'crc':
        request = request[:-1] + bytes([request[-1] ^ 1])
    elif damage == 'length':
        request = frame(b'W', bytes(518))
    card_options = card_options or {}
    card = MultiCard(address_step=step, **card_options)
    c = CPU(program, request, card, flags)
    expected_failure = damage or card_options.get('r1') or card_options.get('response', 5) != 5 or card_options.get('reject_block') or card_options.get('busy', 0) is None or card_options.get('stop_busy', 0) is None or card_options.get('command_delay', 0) >= 16
    if damage:
        c.run('upload_command', limit=30000000, stop='upload_failed')
        assert not card.commands and not card.packets
        return dict(damage=damage, sd_writes=0)
    c.run('upload_command', limit=30000000, stop='upload_write')
    received = c.cycles
    assert bytes(c.payload_writes) == request[3:-2]
    assert c.spi_byte_cycles == 64
    c.writing, c.baseline = True, baseline
    c.run('upload_write', limit=30000000, stop='upload_failed' if expected_failure else 'upload_write_complete')
    assert len(c.grants) == 3 and c.rx_sent == len(c.events)
    assert not c.selected and not card.selected
    if not expected_failure:
        assert card.written == [(w.lba * step, w.packet()) for w in writes]
        runs = sum(i == 0 or addresses[i-1] + 1 != lba for i, lba in enumerate(addresses))
        if baseline:
            assert [p[0] for p in card.commands] == [0x58] * len(writes)
        else:
            assert [p[0] for p in card.commands] == [0x59] * runs
            assert card.stops == runs and not card.active
    elif card_options.get('reject_block') or card_options.get('response', 5) != 5:
        assert card.aborts == 1 and not card.active
        assert len(card.written) == (card_options.get('reject_block', 1) - 1)
    return dict(sectors=len(writes), flags=flags, card_options=card_options, failure=bool(expected_failure),
                receive_crc_seconds=received/F_CPU,
                sd_copy_write_seconds=(c.cycles-received)/F_CPU,
                total_seconds=c.cycles/F_CPU, file_bytes_per_second=len(writes)*512*F_CPU/c.cycles,
                commands=len(card.commands), stops=card.stops, aborts=card.aborts,
                grants=len(c.grants), max_irq_delay=max(c.irq_delays, default=0))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('elf');p.add_argument('--baseline');p.add_argument('--report')
    a = p.parse_args()
    digest = hashlib.sha256(Path(a.elf).read_bytes()).hexdigest()
    program = load(a.elf)
    results = []
    for flags in (1, 3):
        for addresses in ([0], [100, 101], [3, 4, 9, 10, 11, 5]):
            result = exercise(program, addresses, flags, dict(busy=3, stop_busy=7))
            results.append(result);print(json.dumps(result), flush=True)
    for options in (dict(r1=4), dict(command_delay=15), dict(command_delay=16),
                    dict(response=0x0B), dict(reject_block=2, stuff=0),
                    dict(reject_block=2, stuff=0x80), dict(busy=None), dict(stop_busy=None)):
        result = exercise(program, [100, 101], card_options=options)
        results.append(result);print(json.dumps(result), flush=True)
    for damage in ('crc', 'length'):
        results.append(exercise(program, [100, 101], damage=damage))
    print('CRC/length gating, SD errors/timeout/abort, mixed runs, SDSC/SDHC and grant pauses pass', flush=True)
    for count in (121, 126):
        result = exercise(program, list(range(100, 100+count)))
        results.append(result);print(json.dumps(result), flush=True)
    baseline = None
    if a.baseline:
        baseline = exercise(load(a.baseline), list(range(100, 221)), baseline=True)
        print('CMD24 baseline:', json.dumps(baseline), flush=True)
    if a.report:
        assert hashlib.sha256(Path(a.elf).read_bytes()).hexdigest() == digest, 'ELF changed during measurement'
        Path(a.report).write_text(json.dumps(dict(scope=__doc__, elf_sha256=digest,
            cases=results, baseline=baseline, hardware_tested=False), indent=2)+'\n')


if __name__ == '__main__':
    main()
