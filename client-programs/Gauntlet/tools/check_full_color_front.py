"""Check the linked compact menu raster against existing frontend pixels.

Instruction/SPI model only; no complete kernel/game integration is claimed.
"""
import json
import random
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/full-color-256k/front-probe'


def main():
    OUT.mkdir(parents=True, exist_ok=True)

    def avr(*args):
        return subprocess.check_output(['wsl', '--exec', *args], cwd=ROOT, text=True)

    elf = 'build/full-color-256k/front-probe/pixels.elf'
    avr('avr-gcc', '-mmcu=atmega644', '-nostdlib', '-nostartfiles', '-Wl,-Ttext=0x1000',
        '-Wl,-e,FullColorFrontPixels', 'experiments/full-color/front-pixels.S', '-o', elf)
    listing = avr('avr-objdump', '-d', '-z', elf)
    (OUT / 'pixels.lst').write_text(listing)
    code = {}
    for line in listing.splitlines():
        m = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s+(\w+)\s*(.*)', line)
        if m:
            at, raw, op, args = m.groups()
            target = re.search(r'; 0x([0-9a-f]+)', args)
            code[int(at, 16)] = (op, args.split(';')[0].strip().replace(' ', '').split(','),
                                  int(target[1], 16) if target else None)
    rng = random.Random(224)
    lines = 0
    min_spi_gap = 999

    def run(ram, descriptors, panorama, row, expected):
        nonlocal lines, min_spi_gap
        r = [0] * 32
        ram[0xde1:0xe00] = descriptors
        r[26], r[27] = panorama[0], 5
        r[28], r[29] = 0xe2, 0x0d
        r[30], r[31] = descriptors[0], 6 + row
        r[19] = 6 + row
        carry, bit, zero = descriptors[0] < 64, False, False
        pc, cycle = 0x1000, 0
        outputs, clocks = [], [-18]
        pending, at, ready = panorama[1], 2, 0

        def reg(text):
            return int(text[1:])

        while True:
            assert cycle < 1600
            op, args, target = code[pc]
            pc += 2
            cost = 1
            if op == 'out':
                port, value = int(args[0], 0), r[reg(args[1])]
                if port == 8:
                    outputs.append((cycle, value))
                else:
                    assert port == 0x2e
                    assert cycle >= ready, (cycle, ready)
                    clocks.append(cycle)
                    assert at < len(panorama), at
                    pending, at, ready = panorama[at], at + 1, cycle + 18
            elif op == 'in':
                assert int(args[1], 0) == 0x2e and cycle >= ready, (cycle, ready)
                r[reg(args[0])] = pending
            elif op == 'ld':
                lo = {'X': 26, 'Y': 28, 'Z': 30}[args[1][0]]
                address = r[lo] + r[lo + 1] * 256
                value = ram[address]
                if args[1].endswith('+'):
                    address += 1
                    r[lo], r[lo + 1] = address & 255, address >> 8
                r[reg(args[0])] = value
                cost = 2
            elif op == 'ldi':
                r[reg(args[0])] = int(args[1], 0)
            elif op == 'mov':
                r[reg(args[0])] = r[reg(args[1])]
            elif op == 'movw':
                d, s = map(reg, args)
                r[d:d + 2] = r[s:s + 2]
            elif op == 'inc':
                d = reg(args[0]); r[d] = (r[d] + 1) & 255
                zero = r[d] == 0
            elif op == 'dec':
                d = reg(args[0]); r[d] = (r[d] - 1) & 255
                zero = r[d] == 0
            elif op == 'cpi':
                carry = r[reg(args[0])] < int(args[1], 0)
            elif op == 'bst':
                bit = bool(r[reg(args[0])] & (1 << int(args[1])))
            elif op in ('brne', 'brcs', 'brts', 'brtc'):
                take = {'brne': not zero, 'brcs': carry, 'brts': bit, 'brtc': not bit}[op]
                if take:
                    pc, cost = target, 2
            elif op == 'rjmp':
                pc, cost = target, 2
            elif op == 'ret':
                cycle += 4
                break
            else:
                assert op == 'nop', op
            cycle += cost
        assert [v for _, v in outputs] == [0] + list(expected) + [0], lines
        assert outputs[1][0] == 48 and outputs[-1][0] == 1488
        assert all(b[0] - a[0] == 6 for a, b in zip(outputs[1:], outputs[2:]))
        assert cycle == 1493 and r[28] + 256 * r[29] == 0xe00
        assert min(b - a for a, b in zip(clocks, clocks[1:])) >= 18
        min_spi_gap = min(min_spi_gap, min(b - a for a, b in zip(clocks, clocks[1:])))
        lines += 1

    screens = (0, 1, 2, 5, 6, 22)
    for screen in screens:
        data = (ROOT / f'default/FRNT{screen:03}.DAT').read_bytes()
        expected = (ROOT / f'build/frontend/inks-{screen}.dac').read_bytes()
        ram = bytearray(4096)
        ram[0x100:0x601] = data[16:1297]
        for row in range(8):
            for slot in range(32):
                at=2165+slot*32+row*4
                ram[0x660+row*256+slot*4:0x664+row*256+slot*4]=data[at:at+4]
        for y in range(224):
            descriptors = data[1297 + y // 8 * 31:1328 + y // 8 * 31]
            panorama = data[3189 + y * 62:3251 + y * 62]
            run(ram, descriptors, panorama, y % 8, expected[y * 240:(y + 1) * 240])

    for _ in range(256):
        ram = bytearray(rng.randrange(256) for _ in range(4096))
        descriptors = bytes(rng.choice([1, 2, 3, 4] + list(range(96, 224, 4))) for _ in range(31))
        panorama = bytes(rng.randrange(256) for _ in range(62))
        row = rng.randrange(8)
        expected = []
        for tile, descriptor in enumerate(descriptors[:30]):
            if descriptor < 64:
                for value in panorama[tile * 2:tile * 2 + 2]:
                    expected += [ram[descriptor * 256 + ((value + x) & 255)] for x in range(4)]
            else:
                for value in ram[(6 + row) * 256 + descriptor:(6 + row) * 256 + descriptor + 4]:
                    expected += [ram[0x500 + value], ram[0x501 + value]]
        run(ram, descriptors, panorama, row, expected)
    sizes = avr('avr-size', elf).splitlines()[1].split()
    result = dict(passed=True, scope='Linked AVR instruction/SPI model; not kernel/frame integration',
                  code_bytes=int(sizes[0]), static_sram_added=int(sizes[1]) + int(sizes[2]),
                  captured_screens=list(screens), cases=lines, pixels=lines * 240,
                  pixel_period_cycles=6, line_cycles=1493, first_pixel=48, trailing_black=1488,
                  minimum_spi_clock_gap=min_spi_gap, descriptor_scratch='0x0de1..0x0dff')
    (OUT / 'pixels-result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
