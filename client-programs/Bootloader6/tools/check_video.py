#!/usr/bin/env python3
"""Instruction model for the active text rasterizer, with HSYNC abstracted.

Checks pixels and cycle placement. An optional second ELF compares against
an older renderer configured for white text on black. Not a hardware test.
"""
import re
import subprocess
import sys


def load(elf):
    symbols = {}
    for line in subprocess.check_output(['avr-nm', '-n', elf], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            symbols[fields[2]] = int(fields[0], 16)
    ops = {}
    for line in subprocess.check_output(['avr-objdump', '-d', '-z', elf], text=True).splitlines():
        match = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
        if match:
            ops[int(match[1], 16)] = (len(match[2].split()), match[3], match[4])
    return symbols, ops


def render(program, height, icon=False, theme=False, progress=None, selected=None):
    symbols, ops = program
    ram = {}
    ram[0x36] = 0x27  # All Timer1 flags pending; only OCF1A should clear.
    flag_writes = []
    address = lambda name: symbols[name] & 65535
    for offset in range(38 * 24 + 1):
        ram[address('vram') + offset] = offset % 95
    for glyph in range(95):
        for row in range(8):
            ram[address('tileset') + glyph * 8 + row] = ((glyph * 13 + row * 17) & 252) if glyph else 0
    if 'linecol' in symbols:
        for offset in range(192):
            ram[address('linecol') + offset] = (offset * 37 + 19) & 255 if theme else 0
        for offset in range(16):
            ram[address('pal_fg') + offset] = (offset * 13 + 23) & 255 if theme else 255
            ram[address('pal_bg') + offset] = (offset * 11 + 7) & 255 if theme else 0
    ram[address('render_lines_count')] = height
    if 'icon_valid' in symbols:
        # 255 enables only the icon for isolated rasterizer checks. Production
        # uses zero or 184 - 8 * the selected row within the sixteen-entry page.
        ram[address('icon_valid')] = (255 if selected is None else 184 - 8 * selected) if icon else 0
    for index in range(256):
        ram[address('res_sd_sector') + 0x4e + index] = index
    if progress is not None:
        for row in range(8):
            ram[address('progress_tile') + row] = 255 if row == 7 else 0
        ram[address('pal_fg') + 15] = 7
        ram[address('pal_bg') + 15] = 255
        ram[address('linecol') + symbols.get('progress_line',159)] = 255
        for column in range(38):
            first = symbols.get('progress_column',4)
            ram[address('vram') + symbols.get('progress_row',19) * 38 + column] = 123 if first <= column < first + progress else 0
    regs = [0] * 32
    pc = symbols['sub_video_mode0']
    cycles = 0
    zero = carry = False
    pixels = []
    stack = []
    sync = []
    reg = lambda name: int(name[1:])
    number = lambda text: int(text, 0)
    for _ in range(1000000):
        size, op, argument = ops[pc]
        target = re.search(r'; 0x([0-9a-f]+)', argument)
        args = argument.split(';')[0].strip().split(', ')
        next_pc = pc + size
        cost = 1
        if op == 'ldi':
            regs[reg(args[0])] = number(args[1])
        elif op == 'lds':
            regs[reg(args[0])] = ram.get(number(args[1]), 0)
            cost = 2
        elif op == 'sts':
            addr, value = number(args[0]), regs[reg(args[1])]
            if addr == 0x36:
                ram[addr] &= ~value
                flag_writes.append((cycles, value))
            else:
                ram[addr] = value
            cost = 2
        elif op in ('mov', 'movw'):
            dest, source = reg(args[0]), reg(args[1])
            width = 2 if op == 'movw' else 1
            regs[dest:dest + width] = regs[source:source + width]
        elif op == 'ld':
            pointer = {'X': 26, 'Y': 28, 'Z': 30}[args[1][0]]
            location = regs[pointer] | (regs[pointer + 1] << 8)
            regs[reg(args[0])] = ram.get(location, 0)
            if args[1].endswith('+'):
                location = (location + 1) & 65535
                regs[pointer], regs[pointer + 1] = location & 255, location >> 8
            cost = 2
        elif op == 'lpm':
            regs[reg(args[0])] = 0
            cost = 3
        elif op == 'swap':
            index = reg(args[0])
            regs[index] = ((regs[index] << 4) | (regs[index] >> 4)) & 255
        elif op == 'mul':
            product = regs[reg(args[0])] * regs[reg(args[1])]
            regs[0], regs[1] = product & 255, product >> 8
            zero, carry = product == 0, bool(product & 32768)
            cost = 2
        elif op in ('inc', 'dec'):
            index = reg(args[0])
            regs[index] = (regs[index] + (1 if op == 'inc' else -1)) & 255
            zero = regs[index] == 0
        elif op in ('andi', 'ori', 'eor', 'and'):
            index = reg(args[0])
            value = regs[reg(args[1])] if op in ('eor', 'and') else number(args[1])
            regs[index] = (regs[index] ^ value) if op == 'eor' else ((regs[index] & value) if op in ('andi', 'and') else (regs[index] | value))
            zero = regs[index] == 0
        elif op in ('add', 'adc', 'sub', 'subi', 'sbci', 'cpi', 'cp'):
            index = reg(args[0])
            value = regs[reg(args[1])] if op in ('add', 'adc', 'sub', 'cp') else number(args[1])
            value += int(carry) if op in ('adc', 'sbci') else 0
            result = regs[index] + value if op in ('add', 'adc') else regs[index] - value
            carry, zero = not 0 <= result <= 255, (result & 255) == 0
            if op not in ('cpi', 'cp'):
                regs[index] = result & 255
        elif op in ('adiw', 'sbiw'):
            index = reg(args[0])
            value = number(args[1]) * (1 if op == 'adiw' else -1)
            result = (regs[index] | (regs[index + 1] << 8)) + value
            regs[index], regs[index + 1] = result & 255, (result >> 8) & 255
            zero = (result & 65535) == 0
            cost = 2
        elif op == 'sbrc':
            if not regs[reg(args[0])] & (1 << number(args[1])):
                cost = 1 + ops[next_pc][0] // 2
                next_pc += ops[next_pc][0]
        elif op in ('brne', 'breq', 'brcc'):
            if (carry if op == 'brcc' else zero) == (op == 'breq'):
                next_pc, cost = int(target[1], 16), 2
        elif op == 'rjmp':
            next_pc, cost = int(target[1], 16), 2
        elif op == 'rcall':
            if int(target[1], 16) == symbols['hsync_pulse']:
                sync.append(cycles)
                # Fixed common helper, including RCALL and RET. Its UART slot
                # is independently checked by check_uart.py/check_fast_rx.py.
                cost = 154
                regs[30] = 1
            else:
                stack.append(next_pc)
                next_pc, cost = int(target[1], 16), 3
        elif op == 'sbi':
            if args == ['0x16', '1']:
                ram[0x36] &= ~2
                flag_writes.append((cycles, 2))
            else:
                assert args == ['0x1e', '6']
            cost = 2
        elif op == 'out':
            assert number(args[0]) == 8, 'rasterizer must only write video DAC'
            pixels.append((cycles, regs[reg(args[1])]))
        elif op == 'ret':
            if not stack:
                assert ram[0x36] == 0x25 and len(flag_writes) == 1
                assert flag_writes[0][1] == 2 and flag_writes[0][0] > sync[-1]
                return pixels, sync, cycles + 4
            next_pc, cost = stack.pop(), 4
        elif op != 'nop':
            raise AssertionError((hex(pc), op, argument))
        cycles += cost
        pc = next_pc
    raise AssertionError('rasterizer did not return')


current = load(sys.argv[1])
previous = load(sys.argv[2]) if len(sys.argv) > 2 else None
for height in (192,):
    result = render(current, height)
    pixels, sync, _ = result
    assert len(sync) == height + 1
    assert len(pixels) == height * (39 * 6 + 1)
    assert {value for _, value in pixels} == {0, 255}
    expected = []
    for line in range(height):
        expected.extend([0] * 6)  # Pipeline's leading dummy tile.
        for column in range(38):
            glyph = ((line // 8) * 38 + column) % 95
            bits = ((glyph * 13 + (line % 8) * 17) & 252) if glyph else 0
            expected.extend(255 if bits & (1 << bit) else 0 for bit in range(7, 1, -1))
        expected.append(0)  # End of scanline restores the DAC to black.
    assert [value for _, value in pixels] == expected
    if previous:
        assert result[:2] == render(previous, height)[:2], f'pixel/timing regression at height {height}'
print('Video model OK: mono pixels, row transitions, fixed 192-line frames' + ('; baseline traces identical' if previous else ''))

# Sample DAC values on the original six-cycle pixel grid. Icon rows use
# sparse writes followed by black rather than running the text pipeline.
mono, mono_sync, mono_cycles = render(current, 192)
color, color_sync, color_cycles = render(current, 192, icon=True)
assert color_sync == mono_sync and color_cycles == mono_cycles, 'icon changed scanline/frame timing'
cursor = 0
value = 0
for line in range(192):
    for pixel in range(228):
        timestamp = mono[line * 235 + 6 + pixel][0]
        while cursor < len(color) and color[cursor][0] <= timestamp:
            value = color[cursor][1]
            cursor += 1
        expected = mono[line * 235 + 6 + pixel][1]
        if 144 <= line < 160:
            expected = (line - 144) * 16 + pixel if pixel < 16 else (0 if pixel < 24 else expected)
        assert value == expected, (line, pixel, value, expected)
print('Icon model OK: all 256 RGB332 values, rows 18/19 with adjacent text, 6-cycle pixels, identical HSYNC/frame timing')

# Every active line selects independent foreground/background entries.
# Check the DAC on the same pixel grid, including unmodified RGB332 icons.
for icon in (False, True):
    themed, themed_sync, themed_cycles = render(current, 192, icon=icon, theme=True)
    assert themed_sync == mono_sync and themed_cycles == mono_cycles
    baseline = color if icon else mono
    assert [t for t, _ in themed] == [t for t, _ in baseline]
    cursor, value = 0, 0
    for line in range(192):
        packed = (line * 37 + 19) & 255
        foreground = ((packed >> 4) * 13 + 23) & 255
        background = ((packed & 15) * 11 + 7) & 255
        for pixel in range(228):
            timestamp, bit = mono[line * 235 + 6 + pixel]
            while cursor < len(themed) and themed[cursor][0] <= timestamp:
                value = themed[cursor][1]
                cursor += 1
            expected = foreground if bit else background
            if icon and 144 <= line < 160 and pixel < 24:
                expected = (line - 144) * 16 + pixel if pixel < 16 else background
            assert value == expected, (icon, line, pixel, value, expected)
print('Theme model OK: all 192 scanlines, all 16 foreground/background entries, icon gap, unchanged DAC/HSYNC/frame timing')

# The highlight replaces only the selected row's colors; the SD scanline map
# remains the source everywhere else. Check every row and both branch paths,
# alongside an active icon and a partly filled progress bar.
for theme in (False, True):
    baseline, baseline_sync, baseline_cycles = render(current, 192, icon=True, theme=theme, progress=17)
    for selected in range(16):
        highlighted, highlighted_sync, highlighted_cycles = render(
            current, 192, icon=True, theme=theme, progress=17, selected=selected)
        assert highlighted_sync == baseline_sync and highlighted_cycles == baseline_cycles
        assert [t for t, _ in highlighted] == [t for t, _ in baseline]
        first, end = (selected + 1) * 8, (selected + 2) * 8
        start_time, end_time = mono[first * 235][0], mono[end * 235][0]
        assert [(t, v) for t, v in highlighted if not start_time <= t < end_time] == [
            (t, v) for t, v in baseline if not start_time <= t < end_time]
        foreground, background = (36, 18) if theme else (255, 0)
        for line in range(first, end):
            for pixel in range(228):
                index = line * 235 + 6 + pixel
                assert highlighted[index][1] == (foreground if mono[index][1] else background), (theme, selected, line, pixel)
print('Highlight raster OK: all sixteen eight-scanline rows, SD palette pair 1, unchanged other rows/icon/progress and pixel/HSYNC/frame timing')


# Include the interrupt's porch and register-save loop before the rasterizer.
# Original CALL path is 110 porch + 2 setup + 195 save + 4 CALL = 311 cycles.
def entry_cycles(program):
    symbols, ops = program
    regs = [0] * 32
    pc, cycles, zero = symbols['sync_vmode'], 0, False
    stack = []
    for _ in range(1000):
        size, op, argument = ops[pc]
        args = argument.split(';')[0].strip().split(', ')
        target = re.search(r'; 0x([0-9a-f]+)', argument)
        next_pc, cost = pc + size, 1
        reg = lambda value: int(value[1:])
        if op == 'ldi':
            regs[reg(args[0])] = int(args[1], 0)
        elif op == 'eor':
            regs[reg(args[0])] ^= regs[reg(args[1])]
            zero = regs[reg(args[0])] == 0
        elif op == 'dec':
            index = reg(args[0])
            regs[index] = (regs[index] - 1) & 255
            zero = regs[index] == 0
        elif op == 'cpi':
            zero = regs[reg(args[0])] == int(args[1], 0)
        elif op == 'brne':
            if not zero:
                next_pc, cost = int(target[1], 16), 2
        elif op == 'rjmp':
            next_pc, cost = int(target[1], 16), 2
        elif op == 'ld':
            assert args == ['r0', 'Z+']
            regs[30] += 1
            cost = 2
        elif op == 'push':
            cost = 2
        elif op in ('call', 'rcall'):
            if int(target[1], 16) == symbols['sub_video_mode0']:
                assert not stack
                return cycles + (4 if op == 'call' else 3)
            stack.append(next_pc)
            next_pc, cost = int(target[1], 16), 3
        elif op == 'ret':
            next_pc, cost = stack.pop(), 4
        else:
            assert op == 'nop', (op, argument)
        pc, cycles = next_pc, cycles + cost
    raise AssertionError('rasterizer entry was not reached')

assert entry_cycles(current) + (2 if 'Uart_Service' in current[0] else 0) == 311
if previous:
    assert entry_cycles(previous) == 311
print('Video entry OK: original 311-cycle porch/save/call timing preserved')

row, first, cells = (current[0][name] for name in ('progress_row','progress_column','progress_cells'))
for icon in (False,True):
    baseline = color if icon else mono
    for width in range(cells+1):
        track, track_sync, track_cycles = render(current,192,progress=width,icon=icon)
        assert track_sync == mono_sync and track_cycles == mono_cycles
        start=mono[row*8*235][0]
        next_row=(row+1)*8*235
        end=mono[next_row][0] if next_row<len(mono) else mono_cycles
        assert [(t,v) for t,v in track if not start<=t<end]==[(t,v) for t,v in baseline if not start<=t<end]
        cursor,value=0,0
        for line in range(row*8,(row+1)*8):
            for pixel in range(228):
                timestamp=mono[line*235+6+pixel][0]
                while cursor<len(track) and track[cursor][0]<=timestamp:
                    value=track[cursor][1];cursor+=1
                expected=0
                if line==row*8+7:
                    expected=7 if first*6<=pixel<(first+width)*6 else 255
                if icon and 144<=line<160 and pixel<16:
                    expected=(line-144)*16+pixel
                assert value==expected,(icon,width,line,pixel,value,expected)
print(f'Progress raster OK: {cells} cells, all widths, six-pixel steps, unchanged browser icon and HSYNC/frame timing')
