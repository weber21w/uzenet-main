"""Linked idle producer versus preceding C, with ABI-clobbering helper stubs.

Exhaust queue indices independently of the real generator. Full native/music
tests cover actual generation; here each helper asserts room, busy ownership,
scratch, SPI address and publication order, including recursive producer calls.
"""
from pathlib import Path
import argparse
import collections
import hashlib
import json
import random
import sfa_avr_model as avr

R = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--baseline-dir', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()


class Prepare(avr.AVR):
    def io_read(self, port):
        raise AssertionError(('Unexpected IO read', port))

    def io_write(self, port, value):
        raise AssertionError(('Unexpected IO write', port))

    def push_byte(self, value):
        self.mem[self.sp] = value
        self.sp -= 1
        self.low_sp = min(self.low_sp, self.sp)

    def pop_byte(self):
        self.sp += 1
        return self.mem[self.sp]

    def before_step(self):
        assert self.code[self.pc][1] not in ('cli', 'sei')
        kind = self.helpers.get(self.pc)
        if kind is None:
            return False
        s = self.sym
        assert self.mem[s['barbSidBusy']] == 1
        assert self.mem[s['sidAheadHead']] == self.head, 'Head published early'
        if kind == 'generate':
            assert self.word(24) == s['barbAsmLineBuf']
            assert self.r[22] == self.room
            assert not self.mem[s['walk_busy']]
            self.mem[s['barbAsmLineBuf']:s['barbAsmLineBuf'] + self.produced] = self.data
        elif kind == 'wait':
            assert self.word(24) == self.produced > 0
            assert not self.mem[s['walk_busy']]
        else:
            assert self.mem[s['walk_busy']] == 1
            assert self.r[24] == 0
            assert self.word(22) == 65408 + self.head
            assert self.word(20) == s['barbAsmLineBuf']
            assert self.word(18) == self.produced > 0
            assert self.mem[s['barbAsmLineBuf']:s['barbAsmLineBuf'] + self.produced] == self.data
            self.mem[s['walk_busy']] = 0
        self.trace.append(kind)
        # Reenter at all helper boundaries: busy must stop generation and must
        # preserve the suspended caller, including its current r1 and SREG/T.
        if self.reenter:
            saved_r, saved_calls, saved_pc = self.r[:], self.calls[:], self.pc
            saved_flags = self.c, self.z, self.s, self.n, self.t
            saved_cycles = self.cycles
            self.calls = []
            self.run(s['SidPrepare'], -1)
            self.r[:], self.calls, self.pc = saved_r, saved_calls, saved_pc
            self.c, self.z, self.s, self.n, self.t = saved_flags
            self.cycles = saved_cycles
        for reg in [0] + list(range(18, 28)) + [30, 31]:
            self.r[reg] = (reg * 29 + len(self.trace) * 13) & 255
        self.r[1] = 0
        if kind == 'generate':
            self.r[24] = self.produced
        self.c, self.z, self.s, self.n, self.t = 1, 0, 1, 1, 1
        self.pc = self.calls.pop()
        self.cycles += 4
        return False


def load(folder):
    avr.artifact = lambda profile, suffix: folder / ('Barbarian' + suffix)
    cpu = Prepare('three')
    cpu.sym = avr.symbols('three')
    cpu.helpers = {cpu.sym[n]: k for n, k in (
        ('SidGenerate', 'generate'), ('AudioBusWait', 'wait'), ('SpiRamWriteFrom', 'write'))}
    return cpu


new = load(R / 'default')
old = load(a.baseline_dir.resolve())
rng = random.Random(0x127192)
groups = collections.defaultdict(lambda: dict(cases=0, before_cycles=0, after_cycles=0))
saved_cycles = collections.Counter()
cases = reentries = 0


def check(head, tail, enabled=1, busy=0, fault=0, produced=None, reenter=False):
    global cases, reentries
    room = min((tail - head - 1) & 127, 128 - head)
    work = bool(enabled and not busy and not fault and room)
    produced = min(room, 16) if produced is None else produced
    assert not work or 0 <= produced <= min(room, 16)
    group = 'work' if work else 'full' if enabled and not busy and not fault else 'gate'
    trace = ['generate'] + (['wait', 'write'] if produced else []) if work else []
    data = bytes((i * 31 + head + tail) & 255 for i in range(produced))
    registers = [rng.randrange(256) for _ in range(32)]
    registers[1] = 0
    for cpu in (old, new):
        cpu.r[:] = registers
        cpu.mem[:] = bytes([165]) * 65536
        cpu.sp = cpu.low_sp = 0x10ff
        cpu.stack, cpu.calls, cpu.trace = [], [], []
        cpu.cycles = 0
        cpu.head, cpu.room, cpu.produced, cpu.data = head, room, produced, data
        cpu.reenter = reenter
        s = cpu.sym
        for name, value in [('barbSidEnabled', enabled), ('barbSidBusy', busy),
                            ('barbSidFault', fault), ('sidAheadHead', head),
                            ('sidAheadTail', tail), ('walk_busy', 0)]:
            cpu.mem[s[name]] = value
        expected = bytearray(cpu.mem)
        if work:
            expected[s['barbSidBusy']] = 0
            expected[s['sidAheadHead']] = (head + produced) & 127
            expected[s['barbAsmLineBuf']:s['barbAsmLineBuf'] + produced] = data
        cpu.run(s['SidPrepare'], -1)
        assert cpu.mem[256:s['__bss_end']] == expected[256:s['__bss_end']], ('Memory', cases, cpu is new)
        assert cpu.trace == trace, (cases, cpu.trace, trace)
        assert cpu.sp == 0x10ff and not cpu.calls and not cpu.stack
        assert cpu.r[2:18] == registers[2:18] and cpu.r[28:30] == registers[28:30] and cpu.r[1] == 0
        if not work and cpu is new:
            assert cpu.low_sp == 0x10ff, 'Idle path touched stack'
    assert new.cycles <= old.cycles, ('Slowdown', cases, group, old.cycles, new.cycles)
    saved_cycles[old.cycles - new.cycles] += 1
    g = groups[group]
    g['cases'] += 1
    g['before_cycles'] += old.cycles
    g['after_cycles'] += new.cycles
    cases += 1
    reentries += len(trace) if reenter else 0


for head in range(128):
    for tail in range(128):
        check(head, tail, reenter=(head * 128 + tail) % 127 == 0)
for enabled in (0, 1, 255):
    for busy in (0, 1, 255):
        for fault in (0, 1, 255):
            for head, tail in ((0, 0), (0, 1), (127, 0), (127, 127)):
                check(head, tail, enabled, busy, fault, reenter=True)
for room in range(1, 128):
    for produced in range(min(room, 16) + 1):
        check(0, (room + 1) & 127, produced=produced, reenter=True)

report = dict(passed=True, cases=cases, all_head_tail_pairs=16384, reentries=reentries,
              exact_memory=True, exact_helper_arguments=True, head_published_last=True,
              abi_preserved=True, per_case_no_slowdown=True, idle_without_stack=True,
              groups=dict(groups), cycle_savings=dict(sorted(saved_cycles.items())),
              timing_note='Linked CPU cycles exclude helper bodies and real IRQ/SPI time; top RET excluded.',
              sha256=hashlib.sha256(avr.rom_path(R / 'default').read_bytes()).hexdigest(),
              baseline_sha256=hashlib.sha256(avr.rom_path(a.baseline_dir).read_bytes()).hexdigest())
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
