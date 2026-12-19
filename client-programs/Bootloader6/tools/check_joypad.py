#!/usr/bin/env python3
"""Linked FAST_RX controller reader: serial bit order, pulse widths and IRQs.

The pad shifts on clock rising edges. Foreground interruptions only stretch
the pins; the FAST_RX ISR no longer changes controller latch/clock outputs.
"""
import sys
from check_fast_rx import CPU, load

program = load(sys.argv[1])
assert 'joypad_delay' in program[0], 'requires FAST_RX firmware'


class Pad(CPU):
    def __init__(self, buttons):
        super().__init__(program)
        self.buttons = buttons
        self.bit = 0
        self.samples = []
        self.pins = []
        self.mem[0x22] = 0xfb  # Latch low, clock high; keep unrelated pins.
        self.r = [(i * 37 + 19) & 255 for i in range(32)]
        self.irq = self.tflag = True
        self.before = self.r[:]

    def read(self, addr):
        if addr == 0x20:
            assert self.irq and not self.read(0x22) & 12
            assert self.bit < 16
            self.samples.append((self.cycles, self.bit))
            return 0xfe | (1 ^ ((self.buttons >> self.bit) & 1))
        return super().read(addr)

    def write(self, addr, value):
        if addr == 0x22:
            old = self.read(addr)
            assert value & ~12 == 0xf3, 'unrelated PORTA bits changed'
            self.pins.append((self.cycles + 2, value))
            if old & 4 and not value & 4:
                self.bit = 0
            if not old & 8 and value & 8 and not value & 4:
                self.bit += 1
        super().write(addr, value)

    def check(self):
        assert self.r[24] | self.r[25] << 8 == self.buttons
        assert self.bit == 16 and len(self.samples) == 16
        assert self.irq and self.tflag and not self.stack
        assert all(self.r[i] == self.before[i] for i in range(32)
                   if i not in (18, 24, 25, 30))
        assert self.read(0x22) == 0xfb
        # Each delayed latch/clock state spans at least 775 CPU cycles.
        assert self.pins[1][0] - self.pins[0][0] >= 775
        for i in range(16):
            low, high = self.pins[2 + i * 2:4 + i * 2]
            assert high[0] - low[0] >= 775
            assert self.samples[i][0] - low[0] >= 775
            if i:
                assert low[0] - self.pins[1 + i * 2][0] >= 775


# First execute the real delay instructions, including all 256 iterations.
delay = CPU(program)
delay.run('joypad_delay')
assert delay.cycles == 772 and delay.r[30] == 0 and delay.zero
for word in (0, 0xffff, 1, 0x8000, 0x55aa, 0xaa55):
    pad = Pad(word)
    pad.run('ReadJoypad')
    pad.check()


def skip_delay(cpu):
    if cpu.pc != cpu.symbols['joypad_delay']:
        return False
    cpu.cycles += 772
    cpu.r[30] = 0
    cpu.zero = True
    low, high = cpu.stack.pop(), cpu.stack.pop()
    cpu.pc = high << 8 | low
    return True


# Every possible 16-bit packet, with unrelated incoming return registers.
for word in range(65536):
    pad = Pad(word)
    pad.hook = skip_delay
    pad.run('ReadJoypad')
    pad.check()

# Inject the real Timer1 ISR at each controller transition and sample. It
# must preserve foreground state and must never touch the controller pins.
class InterruptCPU(CPU):
    def write(self, addr, value):
        assert addr != 0x22, 'interrupt touched controller pins'
        super().write(addr, value)


for loading in (False, True):
    for pulse in (1, 25, 26, 217, 240):
        pad = Pad(0xa55a)

        def interrupt(cpu):
            if skip_delay(cpu):
                return True
            op = cpu.ops[cpu.pc][1]
            if op not in ('sbi', 'cbi', 'sbic'):
                return False
            irq = InterruptCPU(program)
            irq.r = cpu.r[:]
            irq.mem = cpu.mem.copy()
            irq.mem[0x3e] = 2 | (128 if loading else 0)
            irq.put('sync_pulse', pulse)
            irq.put('loading_progress', 64 if loading else 0)
            irq.carry, irq.zero, irq.tflag = cpu.carry, cpu.zero, cpu.tflag
            irq.run('__vector_13')
            assert irq.r == cpu.r and irq.read(0x22) == cpu.read(0x22)
            assert (irq.carry, irq.zero, irq.tflag) == (cpu.carry, cpu.zero, cpu.tflag)
            cpu.cycles += irq.cycles
            return False

        pad.hook = interrupt
        pad.run('ReadJoypad')
        pad.check()
print('Controller OK: all 65536 packets, latch/clock/sample timing, unrelated pins/registers, '
      'and real HSYNC/VSYNC/bar interrupts between pin operations')
