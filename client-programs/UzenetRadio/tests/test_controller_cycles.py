"""Execute linked controller assembly with PWM wraps, ISR stalls and ABI checks."""
import re
import subprocess
import sys

elf = sys.argv[1]
symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(
    ['avr-nm', elf], text=True).splitlines() if len(p := line.split()) == 3}
code = {}
for line in subprocess.check_output(['avr-objdump', '-dz', elf], text=True).splitlines():
    m = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)', line)
    if m:
        address, raw, op, operands = m.groups()
        target = re.search(r';\s*0x([0-9a-f]+)', operands)
        dest = int(operands.split()[0], 16) if op == 'call' else int(target[1], 16) if target else None
        code[int(address, 16)] = (len(raw.split()), op, operands.split(';')[0].replace(' ', '').split(','), dest)

def execute(name, requested=0, phase=0, work=0, irq=0, pins=0, stopped=False):
    r = [(i * 7 + 3) & 255 for i in range(32)]
    r[1] = 0; r[24:26] = [requested & 255, requested >> 8]
    original = r.copy()
    stack, edges = [], []
    cycles = carry = reads = tasks = 0
    port = 0xfb
    pc = symbols[name]
    for _ in range(10000):
        size, op, a, target = code[pc]
        nextpc, cost = pc + size, 1
        reg = lambda value: int(value[1:])
        if op == 'push': stack.append(r[reg(a[0])]); cost = 2
        elif op == 'pop': r[reg(a[0])] = stack.pop(); cost = 2
        elif op == 'movw':
            dst, src = map(reg, a); r[dst:dst+2] = r[src:src+2]
        elif op == 'mov': r[reg(a[0])] = r[reg(a[1])]
        elif op == 'lds':
            assert int(a[1], 0) == 0xb2, 'Only TCNT2 may be read'
            reads += 1
            if reads % 7 == 0: cycles += irq
            r[reg(a[0])] = phase if stopped else (phase + cycles) & 255; cost = 2
        elif op == 'call':
            assert target == symbols['radio_controller_idle']
            tasks += 1; cycles += work
            for i in [0, *range(18, 28), 30, 31]: r[i] ^= 0xa5
            cost = 8  # CALL plus task RET, excluding supplied body cost.
        elif op == 'eor': r[reg(a[0])] ^= r[reg(a[1])]
        elif op == 'ldi': r[reg(a[0])] = int(a[1], 0)
        elif op == 'cpi': carry = int(r[reg(a[0])] < int(a[1], 0))
        elif op in ('cp', 'cpc', 'sub', 'sbc'):
            dst, src = map(reg, a)
            result = r[dst] - r[src] - (carry if op in ('cpc', 'sbc') else 0)
            carry = int(result < 0)
            if op in ('sub', 'sbc'): r[dst] = result & 255
        elif op == 'brcc':
            if not carry: nextpc, cost = target, 2
        elif op == 'rjmp': nextpc, cost = target, 2
        elif op in ('cbi', 'sbi'):
            assert int(a[0], 0) == 2 and int(a[1]) == 3
            if op == 'cbi': port &= ~8
            else: port |= 8
            cost = 2; edges.append((op, cycles + cost))
        elif op == 'in':
            assert int(a[1], 0) == 0
            r[reg(a[0])] = pins; edges.append(('sample', cycles))
        elif op == 'nop': pass
        elif op == 'ret':
            cycles += 4
            assert not stack
            for i in [1, *range(2, 18), 28, 29]: assert r[i] == original[i], (name, i)
            return cycles, tasks, edges, r, port
        else: raise AssertionError((name, hex(pc), op))
        cycles += cost; pc = nextpc
    raise AssertionError('Wait failed to terminate')

for requested in (172, 344, 459):
    for phase in range(256):
        for work, irq in ((0, 0), (73, 0), (255, 0), (256, 0), (4097, 0), (65536, 0), (1027, 3000)):
            cycles, tasks, edges, _, _ = execute('radio_controller_wait', requested, phase, work, irq)
            assert cycles >= requested and tasks == 1 and not edges
            if not irq: assert cycles - work < requested + 100, (requested, work, cycles)
for pins in range(256):
    _, tasks, edges, registers, port = execute('radio_controller_sample', pins=pins)
    assert [e[0] for e in edges] == ['cbi', 'sample', 'sbi']
    assert edges[1][1] - edges[0][1] == 29
    assert registers[24] == pins and port == 0xfb and not tasks
for requested in (172, 344, 459):
    for phase in (0, 127, 255):
        cycles, tasks, _, _, _ = execute('radio_controller_wait', requested, phase, stopped=True)
        assert cycles >= requested and tasks == 1
print('PASS: linked controller assembly, every PWM phase, timing minima, wrap/ISR stalls, ABI and 29-cycle sample setup')
