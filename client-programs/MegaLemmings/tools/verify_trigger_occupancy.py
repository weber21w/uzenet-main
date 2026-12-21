#!/usr/bin/env python3
"""Linked AVR occupancy builder: scalar oracle, exact SPI requests and ABI.

SPI test doubles clobber every caller-saved register. They do not model the
kernel transfer body or interrupts; the separate cadence/native checks do.
"""
import copy
import hashlib
import json
import random
import re
from pathlib import Path
from avr_model import AVR

root = Path(__file__).resolve().parents[1]
out = root / 'default/assembly-occupancy-validation'
out.mkdir(parents=True, exist_ok=True)
sym = {v[-1]: int(v[0], 16) & 65535
       for line in (root/'default/network-validation/MEGALEMM.sym').read_text().splitlines()
       if len(v := line.split()) == 3}
template = AVR(None)
memory_pattern = bytes((i*13+31) & 255 for i in range(65536))
rng = random.Random(104)
saved = [1, *range(2, 18), 28, 29]
chunk = sym['loadChunk']
scan_cases = full_cases = peak = 0
scan_cycles, full_cycles = [], []

# The saved baseline used the compiler's shared prologue: 16 register saves
# and one local byte. Check the production worker's explicit frame too.
baseline = (out/'before.lss').read_text()
old = baseline.split('<buildTriggerOccupancy>:', 1)[1].split('\n\n', 1)[0]
assert '__prologue_saves__+0x4' in old
assert re.search(r'ldi\s+r26, 0x01', old) and re.search(r'ldi\s+r27, 0x00', old)
start = sym['World_BuildTriggerOccupancy']
end = next(pc+size for pc, (size, op, _, _) in sorted(template.code.items())
           if pc >= start and op == 'ret')
ops = [(op, arg) for pc, (_, op, arg, _) in template.code.items() if start <= pc < end]
assert [arg for op, arg in ops if op == 'push'] == [f'r{r}' for r in (12,13,14,15,16,17,28,29)]
assert not any(op in ('in', 'out') for op, _ in ops), 'Unexpected SP/local-frame manipulation'


def fixture():
    cpu = copy.copy(template)
    cpu.r = [(i*17+11) & 255 for i in range(32)]
    cpu.r[1] = 0
    cpu.mem = bytearray(memory_pattern)
    cpu.stack, cpu.calls = [], [0]
    cpu.cycles = cpu.c = cpu.z = cpu.t = cpu.s = 0
    return cpu


def scalar(values):
    return any(v != 0 for v in values), any(
        ((v >> bit) & 3) in (1, 2) for v in values for bit in (0, 2, 4, 6))


def check_scan(values, occupied, hazards):
    global scan_cases
    cpu = fixture()
    cpu.mem[chunk:chunk+8] = bytes(values)
    before_mem = cpu.mem[:]
    before_regs = cpu.r[:]
    cpu.r[29], cpu.r[28], cpu.r[18] = occupied, hazards, 8
    cpu.setword(30, chunk)
    cpu.run(sym['World_OccupancyScanBegin'], sym['World_OccupancyScanEnd'])
    # Retain the raw accumulated bit masks, rather than only their truth value.
    expected_occupied, expected_hazards = occupied, hazards
    for v in values:
        expected_occupied |= v
        for bit in (0, 2, 4, 6):
            if ((v >> bit) & 3) in (1, 2):
                expected_hazards |= 1 << bit
    assert (cpu.r[29], cpu.r[28]) == (expected_occupied, expected_hazards)
    assert cpu.word(30) == chunk+8 and cpu.r[18] == 0
    assert cpu.mem == before_mem and not cpu.stack and cpu.calls == [0]
    assert all(cpu.r[r] == before_regs[r] for r in range(32)
               if r not in (18, 24, 25, 28, 29, 30, 31))
    scan_cases += 1
    scan_cycles.append(cpu.cycles)


for background in (0, 255):
    for position in range(8):
        for value in range(256):
            values = [background]*8
            values[position] = value
            check_scan(values, 0, 0)
for _ in range(4096):
    check_scan([rng.randrange(256) for _ in range(8)], rng.randrange(256), rng.randrange(256))


def check_full(data):
    global full_cases, peak
    assert len(data) == 1900*16
    cpu = fixture()
    before = cpu.mem[:]
    before_regs = cpu.r[:]
    writes, traffic = {}, []

    def hook():
        global peak
        peak = max(peak, len(cpu.stack)+2*(len(cpu.calls)-1))
        if cpu.pc not in (sym['SpiRamReadInto'], sym['SpiRamWriteFrom']):
            return False
        assert cpu.r[1] == 0
        bank, addr, ptr, count = cpu.r[24], cpu.word(22), cpu.word(20), cpu.word(18)
        assert ptr == chunk
        if cpu.pc == sym['SpiRamReadInto']:
            assert bank == 0 and count == 8 and 0x82c0 <= addr <= 0xf978
            cpu.mem[ptr:ptr+count] = data[addr-0x82c0:addr-0x82c0+count]
            traffic.append(('read', bank, addr, count))
        else:
            assert bank == 1 and count == 1 and addr not in writes
            writes[addr] = cpu.mem[ptr]
            traffic.append(('write', bank, addr, count))
        for r in (0, *range(18, 28), 30, 31):
            cpu.r[r] = (r*29+83) & 255
        cpu.pc = cpu.calls.pop()
        cpu.cycles += 4
        return False

    cpu.before_step = hook
    cpu.run(sym['World_BuildTriggerOccupancy'], 0)
    expected, expected_traffic = {}, []
    hazards = False
    for tile in range(1900):
        values = data[tile*16:tile*16+16]
        occupied, hazard = scalar(values)
        hazards |= hazard
        addr = 0xf7e8 + tile//8
        expected[addr] = expected.get(addr, 0) | (int(occupied) << (tile % 8))
        expected_traffic.extend([('read', 0, 0x82c0+tile*16, 8),
                                 ('read', 0, 0x82c8+tile*16, 8)])
        if tile % 8 == 7 or tile == 1899:
            expected_traffic.append(('write', 1, addr, 1))
    before[chunk:chunk+8] = data[-8:]
    assert writes == expected and traffic == expected_traffic
    assert len(writes) == 238 and writes[0xf8d5] < 16
    assert cpu.mem == before, 'Only the final read may change loadChunk'
    assert cpu.r[24] == int(hazards)
    assert all(cpu.r[r] == before_regs[r] for r in saved)
    assert not cpu.stack and not cpu.calls
    full_cases += 1
    full_cycles.append(cpu.cycles)
    print(f'PASS complete occupancy build {full_cases}', flush=True)


for value in (0, 255, 0x55, 0xaa, 0xcc, 0x33):
    check_full(bytes([value])*(1900*16))
check_full(bytes(sum(rng.choice((0, 3)) << bit for bit in (0, 2, 4, 6))
                 for _ in range(1900*16)))
check_full(bytes(rng.randrange(256) for _ in range(1900*16)))
for tile in (0, 7, 8, 15, 16, 255, 256, 1895, 1896, 1899):
    for value in (0x03, 0x40, 0x80):
        data = bytearray(1900*16)
        # Exercise both read halves, source-address carries and the final
        # four-tile occupancy byte. Adjacent empty tiles must stay clear.
        offset = (tile % 2)*8 + (tile % 8)
        data[tile*16+offset] = value
        check_full(data)

report = dict(passed=True, scan_cases=scan_cases, complete_builds=full_cases,
              scan_cycles=[min(scan_cycles), max(scan_cycles)],
              builder_cycles_excluding_spi_bodies=[min(full_cycles), max(full_cycles)],
              own_stack_peak_including_nested_return=peak,
              saved_register_bytes=8, local_frame_bytes=0,
              baseline_saved_register_bytes=16, baseline_local_frame_bytes=1,
              read_requests_per_build=3800, write_requests_per_build=238,
              exact_traffic=True, abi_preserved=True, scratch_restored=True,
              rom_sha256=hashlib.sha256((root/'default/MEGALEMM.uze').read_bytes()).hexdigest())
(out/'occupancy.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report, indent=2))
