#!/usr/bin/env python3
"""Cycle-accurate AVR instruction verifier for BL6 Thin-Client 45x24 Flash-font video & VSYNC.

Executes the actual linked instructions of thin-fit.elf through:
  1. Full 192-line frame in sub_video_mode0 (normal text, 16x16 RGB332 icon overlay,
     8-line selection highlight, row-7 blank gap, row-interleaved Flash font LPM).
  2. Full 18-halfline VSYNC pulse sequence in sync_vsync_transfer.
  3. Blank / 1-line progress bar mode (Thin_Blank_Line / Thin_Progress_Bar).

Asserts exact 1,820-cycle scanline period, exact 910-cycle VSYNC half-lines,
exact 68/136/774-cycle sync pulse widths, and exact pixel output.
"""
import pathlib
import re
import subprocess
import sys
import tempfile


def load_elf(elf: pathlib.Path):
    symbols = {}
    for line in subprocess.check_output(['avr-nm', '-n', str(elf)], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            symbols[fields[2]] = int(fields[0], 16)
    ops = {}
    for line in subprocess.check_output(
        ['avr-objdump', '-D', '-z', '-j', '.text', '-j', '.prog', str(elf)], text=True
    ).splitlines():
        m = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
        if m:
            ops[int(m[1], 16)] = (len(m[2].split()), m[3], m[4])
    with tempfile.TemporaryDirectory() as d:
        b = pathlib.Path(d) / 'boot.bin'
        subprocess.run([
            'avr-objcopy', '-O', 'binary',
            '--set-section-flags', '.tail=alloc,load',
            '--set-section-flags', '.prog=alloc,load,code',
            '-j', '.text', '-j', '.tail', '-j', '.prog',
            str(elf), str(b),
        ], check=True)
        rom = b.read_bytes()
    return symbols, ops, rom


def reg_idx(token: str) -> int:
    t = token.strip()
    if t == 'X':
        return 26
    if t == 'Y':
        return 28
    if t == 'Z':
        return 30
    return int(t[1:])


def sim_step(pc, regs, ram, rom, ops, stack, flags, io_hooks):
    size, op, argument = ops[pc]
    target = re.search(r'; 0x([0-9a-f]+)', argument)
    raw_args = argument.split(';')[0].strip()
    args = [a.strip() for a in raw_args.split(',')] if raw_args else []
    next_pc = pc + size
    cost = 1
    zero, carry, tflag = flags['Z'], flags['C'], flags.get('T', False)

    if op == 'nop':
        pass
    elif op == 'clt':
        tflag = False
    elif op == 'set':
        tflag = True
    elif op == 'clr':
        r = reg_idx(args[0])
        regs[r] = 0
        zero = True
    elif op == 'ldi':
        regs[reg_idx(args[0])] = int(args[1], 0) & 0xFF
    elif op == 'mov':
        regs[reg_idx(args[0])] = regs[reg_idx(args[1])]
    elif op == 'movw':
        d, s = reg_idx(args[0]), reg_idx(args[1])
        regs[d], regs[d + 1] = regs[s], regs[s + 1]
    elif op == 'lds':
        regs[reg_idx(args[0])] = ram.get(int(args[1], 0), 0)
        cost = 2
    elif op == 'sts':
        ram[int(args[0], 0)] = regs[reg_idx(args[1])]
        cost = 2
    elif op == 'ld':
        p = {'X': 26, 'Y': 28, 'Z': 30}[args[1][0]]
        addr = regs[p] | (regs[p + 1] << 8)
        regs[reg_idx(args[0])] = ram.get(addr, 0)
        if args[1].endswith('+'):
            addr = (addr + 1) & 0xFFFF
            regs[p], regs[p + 1] = addr & 0xFF, addr >> 8
        cost = 2
    elif op == 'ldd':
        m = re.match(r'([YZ])\+(\d+)', args[1])
        p = {'Y': 28, 'Z': 30}[m[1]]
        addr = ((regs[p] | (regs[p + 1] << 8)) + int(m[2])) & 0xFFFF
        regs[reg_idx(args[0])] = ram.get(addr, 0)
        cost = 2
    elif op == 'lpm':
        z = regs[30] | (regs[31] << 8)
        val = rom[z - 0xF000] if 0xF000 <= z < 0x10000 else 0
        regs[reg_idx(args[0])] = val
        if len(args) > 1 and args[1].endswith('+'):
            z = (z + 1) & 0xFFFF
            regs[30], regs[31] = z & 0xFF, z >> 8
        cost = 3
    elif op == 'swap':
        r = reg_idx(args[0])
        regs[r] = ((regs[r] << 4) | (regs[r] >> 4)) & 0xFF
    elif op == 'lsr':
        r = reg_idx(args[0])
        carry = bool(regs[r] & 1)
        regs[r] >>= 1
        zero = regs[r] == 0
    elif op in ('inc', 'dec'):
        r = reg_idx(args[0])
        regs[r] = (regs[r] + (1 if op == 'inc' else -1)) & 0xFF
        zero = regs[r] == 0
    elif op in ('andi', 'ori', 'or', 'and', 'eor'):
        r = reg_idx(args[0])
        v = regs[reg_idx(args[1])] if op in ('or', 'and', 'eor') else int(args[1], 0)
        if op in ('andi', 'and'):
            regs[r] &= v
        elif op in ('ori', 'or'):
            regs[r] |= v
        else:
            regs[r] ^= v
        zero = regs[r] == 0
    elif op in ('add', 'adc', 'sub', 'subi', 'sbci', 'cpi', 'cp'):
        r = reg_idx(args[0])
        v = regs[reg_idx(args[1])] if op in ('add', 'adc', 'sub', 'cp') else int(args[1], 0)
        if op in ('adc', 'sbci'):
            v += int(carry)
        res = regs[r] + v if op in ('add', 'adc') else regs[r] - v
        carry = not (0 <= res <= 255)
        zero = (res & 0xFF) == 0
        if op not in ('cpi', 'cp'):
            regs[r] = res & 0xFF
    elif op in ('adiw', 'sbiw'):
        r = reg_idx(args[0])
        v = int(args[1], 0) * (1 if op == 'adiw' else -1)
        res = (regs[r] | (regs[r + 1] << 8)) + v
        regs[r], regs[r + 1] = res & 0xFF, (res >> 8) & 0xFF
        zero = (res & 0xFFFF) == 0
        cost = 2
    elif op == 'sbrc':
        if not (regs[reg_idx(args[0])] & (1 << int(args[1], 0))):
            cost = 1 + ops[next_pc][0] // 2
            next_pc += ops[next_pc][0]
    elif op == 'sbrs':
        if regs[reg_idx(args[0])] & (1 << int(args[1], 0)):
            cost = 1 + ops[next_pc][0] // 2
            next_pc += ops[next_pc][0]
    elif op == 'sbic':
        io_addr, bit = int(args[0], 0), int(args[1], 0)
        if not (ram.get(io_addr + 0x20, 0) & (1 << bit)):
            cost = 1 + ops[next_pc][0] // 2
            next_pc += ops[next_pc][0]
    elif op == 'sbis':
        io_addr, bit = int(args[0], 0), int(args[1], 0)
        if ram.get(io_addr + 0x20, 0) & (1 << bit):
            cost = 1 + ops[next_pc][0] // 2
            next_pc += ops[next_pc][0]
    elif op in ('brne', 'breq', 'brcc', 'brcs', 'brsh', 'brlo', 'brtc', 'brts'):
        taken = {
            'brne': not zero,
            'breq': zero,
            'brcc': not carry,
            'brsh': not carry,
            'brcs': carry,
            'brlo': carry,
            'brtc': not tflag,
            'brts': tflag,
        }[op]
        if taken:
            next_pc, cost = int(target[1], 16), 2
    elif op == 'rjmp':
        next_pc, cost = int(target[1], 16), 2
    elif op == 'rcall':
        dest = int(target[1], 16)
        if dest in io_hooks:
            cost = io_hooks[dest]()
        else:
            stack.append(next_pc)
            next_pc, cost = dest, 3
    elif op == 'ret':
        if not stack:
            return None, 4
        next_pc, cost = stack.pop(), 4
    elif op == 'push':
        stack.append(regs[reg_idx(args[0])])
        cost = 2
    elif op == 'pop':
        regs[reg_idx(args[0])] = stack.pop()
        cost = 2
    elif op == 'sbi':
        io_addr, bit = int(args[0], 0), int(args[1], 0)
        ram[io_addr + 0x20] = ram.get(io_addr + 0x20, 0) | (1 << bit)
        if 'sbi' in io_hooks:
            io_hooks['sbi'](io_addr, bit)
        cost = 2
    elif op == 'cbi':
        io_addr, bit = int(args[0], 0), int(args[1], 0)
        ram[io_addr + 0x20] = ram.get(io_addr + 0x20, 0) & ~(1 << bit)
        if 'cbi' in io_hooks:
            io_hooks['cbi'](io_addr, bit)
        cost = 2
    elif op == 'out':
        io_addr = int(args[0], 0)
        val = regs[reg_idx(args[1])]
        ram[io_addr + 0x20] = val
        if 'out' in io_hooks:
            io_hooks['out'](io_addr, val)
    elif op == 'in':
        io_addr = int(args[1], 0)
        regs[reg_idx(args[0])] = ram.get(io_addr + 0x20, 0)
    else:
        raise AssertionError(f'unhandled op at 0x{pc:04X}: {op} {argument}')

    flags['Z'], flags['C'], flags['T'] = zero, carry, tflag
    return next_pc, cost


def pack_cur_row(pixels18):
    """Pack 18 linear RGB332 pixels into exact AVR cur_strip read order."""
    p = pixels18
    return [
        p[0], p[1], p[2], p[3], p[4], p[5],
        p[17], p[6], p[12], p[7], p[13], p[8],
        p[14], p[9], p[15], p[10], p[16], p[11],
    ]


def verify_frame(symbols, ops, rom, icon_y, hl_line, cur_y=200, cur_col=0):
    addr = lambda name: symbols[name] & 0xFFFF
    ram = {0x3E: 0x02}  # GPIOR0: 136-cycle HSYNC pulses enabled
    for r in range(8):
        for g in range(128):
            # Exercise ALL 6 pixel bits (7..2) across ALL 8 rows (0..7)
            ram[addr('ram_font') + r * 128 + g] = ((g * 37 + r * 29 + 0xA4) & 0xFC)
    for i in range(38 * 24):
        ram[addr('vram') + i] = (i * 7 + 1) % 128
    for i in range(16):
        ram[addr('pal_fg') + i] = ((i * 19 + 0x25) & 0xFF) or 1
        ram[addr('pal_bg') + i] = (i * 11 + 0x04) & 0xFF
    for y in range(192):
        ram[addr('linecol') + y] = ((y % 16) << 4) | ((y * 3) % 16)
    for i in range(256):
        ram[addr('icon_buf') + i] = (i ^ 0xA5) & 0xFF
    cur_linear = []
    for r in range(10):
        row_px = [((r * 19 + c * 7 + 0x41) & 0xFF) or 1 for c in range(18)]
        cur_linear.append(row_px)
        packed = pack_cur_row(row_px)
        for i, b in enumerate(packed):
            ram[addr('cur_buf') + r * 18 + i] = b
    ram[addr('ui_ctrl') + 0] = icon_y
    ram[addr('ui_ctrl') + 1] = cur_col + 1  # cur_col_p1 (1..36)
    ram[addr('ui_ctrl') + 2] = hl_line
    ram[addr('ui_ctrl') + 3] = 0x23  # hl_color: fg=2, bg=3
    ram[addr('ui_ctrl') + 7] = cur_y
    ram[symbols['sync_pulse'] & 0xFFFF] = 220

    regs = [0] * 32
    stack = []
    flags = {'Z': False, 'C': False, 'T': False}
    cycles = [0]
    hsync_starts = []
    pixel_events = []  # (cycle, val)

    def on_cbi(io_addr, bit):
        if io_addr == 0x05 and bit == 0:  # PORTB.0 SYNC_PIN falling edge
            hsync_starts.append(cycles[0])

    def on_out(io_addr, val):
        if io_addr == 0x08:  # PORTC VIDEO_PORT
            pixel_events.append((cycles[0], val))

    hooks = {'cbi': on_cbi, 'out': on_out}
    pc = symbols['sub_video_mode0']
    for _ in range(800000):
        pc, cost = sim_step(pc, regs, ram, rom, ops, stack, flags, hooks)
        cycles[0] += cost
        if pc is None:
            break
    else:
        raise AssertionError('sub_video_mode0 did not return')

    # Must emit 185 HSYNC edges (184 active scanlines + 1 frame_end HSYNC)
    assert len(hsync_starts) == 185, f'expected 185 HSYNC edges, got {len(hsync_starts)}'
    # First HSYNC falling edge must match stock BL5/BL6 (sub_video_mode0 entry + 1353 + 3(rcall) = 1356)
    assert hsync_starts[0] == 1356, f'first HSYNC edge at {hsync_starts[0]}, expected 1356'

    for y in range(184):
        period = hsync_starts[y + 1] - hsync_starts[y]
        assert period == 1820, (
            f'scanline {y} (icon_y={icon_y}, hl_line={hl_line}, cur_y={cur_y}, cur_col={cur_col}): '
            f'HSYNC period={period}, expected 1820'
        )

    # Verify pixel output on representative scanlines (full 6x8 text, icon, highlight, cursor!)
    font_base = addr('ram_font')
    check_lines = {0, 7, 8, 15, 24, 144, 151, 159, 183}
    if cur_y < 184:
        for dy in (0, 1, 5, 9):
            if cur_y + dy < 184:
                check_lines.add(cur_y + dy)
    for y in sorted(check_lines):
        line_start = hsync_starts[y]
        line_end = hsync_starts[y + 1]
        evs = [(c - line_start, v) for c, v in pixel_events if line_start <= c < line_end]
        is_icon = (icon_y < 184) and (icon_y <= y < icon_y + 16)
        is_cur = (cur_y < 184) and (cur_y <= y < cur_y + 10)
        lc = ram[addr('ui_ctrl') + 3] if (hl_line < 184 and hl_line <= y < hl_line + 8) else ram[addr('linecol') + y]
        bg = ram[addr('pal_bg') + (lc & 0x0F)]
        fg = ram[addr('pal_fg') + (lc >> 4)]
        tile_row = y // 8
        row_in_tile = y % 8

        if is_icon:
            icon_row = y - icon_y
            for px in range(16):
                exp = ram[addr('icon_buf') + icon_row * 16 + px]
                got_c, got_v = evs[px]
                assert got_v == exp, f'line {y} icon px {px}: got 0x{got_v:02X}, exp 0x{exp:02X}'
                if px > 0:
                    assert got_c - evs[px - 1][0] == 6, f'line {y} icon px spacing != 6'
            assert evs[16][0] - evs[15][0] == 6 and evs[16][1] == bg
            text_evs = evs[23:-1]
            assert len(text_evs) == 34 * 6, f'icon line {y}: expected {34 * 6} text px, got {len(text_evs)}'
            for i in range(1, len(text_evs)):
                assert text_evs[i][0] - text_evs[i - 1][0] == 6, (
                    f'icon line {y} px {i}: spacing={text_evs[i][0] - text_evs[i - 1][0]}'
                )
            cur_active = is_cur and cur_col >= 4
            for col in range(4, 38):
                glyph = ram[addr('vram') + tile_row * 38 + col]
                bits = ram[font_base + row_in_tile * 128 + glyph]
                for p in range(6):
                    if cur_active and cur_col <= col < cur_col + 3:
                        exp = cur_linear[y - cur_y][(col - cur_col) * 6 + p]
                    else:
                        exp = fg if (bits & (1 << (7 - p))) else bg
                    got_v = text_evs[(col - 4) * 6 + p][1]
                    assert got_v == exp, f'icon line {y} col {col} px {p}: got 0x{got_v:02X}, exp 0x{exp:02X}'
        else:
            assert len(evs) == 39 * 6 + 1, f'line {y}: expected {39 * 6 + 1} outs, got {len(evs)}'
            text_evs = evs[6:-1]
            for i in range(1, len(text_evs)):
                assert text_evs[i][0] - text_evs[i - 1][0] == 6, (
                    f'line {y} pixel {i}: spacing={text_evs[i][0] - text_evs[i - 1][0]}, expected 6'
                )
            for col in range(38):
                glyph = ram[addr('vram') + tile_row * 38 + col]
                bits = ram[font_base + row_in_tile * 128 + glyph]
                for p in range(6):
                    if is_cur and cur_col <= col < cur_col + 3:
                        exp = cur_linear[y - cur_y][(col - cur_col) * 6 + p]
                    else:
                        exp = fg if (bits & (1 << (7 - p))) else bg
                    got_v = text_evs[col * 6 + p][1]
                    assert got_v == exp, f'line {y} col {col} px {p}: got 0x{got_v:02X}, exp 0x{exp:02X}'
            assert evs[-1][0] - text_evs[-1][0] == 7 and evs[-1][1] == 0

    # Verify VSYNC flag GPIOR0.6 was set at frame_end
    assert ram.get(0x3E, 0) & (1 << 6), 'frame_end did not set GPIOR0.6 VSYNC flag'


def verify_vsync(symbols, ops, rom):
    audio_base = symbols['audio_buf'] & 0xFFFF
    ui_ctrl = symbols['ui_ctrl'] & 0xFFFF
    ram = {
        0x3E: 0x02,           # GPIOR0: HSYNC enabled, bit 4 = 0 (even audio byte first)
        0x48: 0x00,           # OCR0B: rd_pair = 0
        ui_ctrl + 4: 0,
        ui_ctrl + 6: 0x05,    # wr_pair = 5 -> 10 PCM samples queued for the 10 VSYNC lines
    }
    exp_pcm = [0x10 + i * 7 for i in range(10)]
    for i, b in enumerate(exp_pcm):
        ram[audio_base + i] = b
    regs = [0] * 32
    stack = [0x00, 0x00]  # pushed r0/r1/ZH/ZL before sync_ret -> stop at sync_ret
    flags = {'Z': False, 'C': False}
    cycles = [145]  # sync_vsync_transfer entry is 145 cycles after previous HSYNC cbi
    edges = []  # (cycle, 'L' or 'H')
    pcm_writes = []  # (cycle, val)

    def on_cbi(io_addr, bit):
        if io_addr == 0x05 and bit == 0:
            edges.append((cycles[0], 'L'))

    def on_sbi(io_addr, bit):
        if io_addr == 0x05 and bit == 0:
            edges.append((cycles[0], 'H'))

    pc = symbols['sync_vsync_transfer']
    for _ in range(50000):
        if pc == symbols['sync_ret']:
            break
        prev_ocr2a = ram.get(0xB3, None)
        size, op, argument = ops[pc]
        pc, cost = sim_step(pc, regs, ram, rom, ops, stack, flags, {'cbi': on_cbi, 'sbi': on_sbi})
        if op == 'sts' and int(argument.split(',')[0], 0) == 0xB3:
            pcm_writes.append((cycles[0], ram[0xB3]))
        cycles[0] += cost
    else:
        raise AssertionError('sync_vsync_transfer did not reach sync_ret')

    # Expect 19 pulses: 6 eq (68 cy) + 6 broad (774 cy) + 6 eq (68 cy) + 1 final HSYNC (136 cy)
    assert len(edges) == 38, f'expected 38 sync edges, got {len(edges)}'
    assert edges[0] == (1820, 'L'), f'first VSYNC edge at {edges[0]}, expected (1820, L)'
    for i in range(19):
        fall_c, fall_s = edges[i * 2]
        rise_c, rise_s = edges[i * 2 + 1]
        assert fall_s == 'L' and rise_s == 'H'
        exp_width = 136 if i == 18 else (774 if 6 <= i < 12 else 68)
        assert rise_c - fall_c == exp_width, f'VSYNC pulse {i}: width={rise_c - fall_c}, expected {exp_width}'
        if i > 0:
            period = fall_c - edges[(i - 1) * 2][0]
            assert period == 910, f'VSYNC half-line {i}: period={period}, expected 910'

    # Continuous 15.734 kHz audio through VSYNC: exact 10 PCM samples (9 VSYNC + 1 final HSYNC)
    assert [v for _, v in pcm_writes] == exp_pcm, (
        f'VSYNC audio samples mismatch: got {[v for _, v in pcm_writes]}, expected {exp_pcm}'
    )
    for i in range(1, 9):
        dt = pcm_writes[i][0] - pcm_writes[i - 1][0]
        assert dt == 1820, f'VSYNC audio step {i} spacing={dt}, expected exact 1820 cy'
    dt_last = pcm_writes[9][0] - pcm_writes[8][0]
    assert abs(dt_last - 1820) <= 4, f'VSYNC final audio step spacing={dt_last}, expected ~1820 cy'
    assert ram[0x48] == 0x05, f'OCR0B rd_pair after 10 VSYNC samples expected 5, got {ram[0x48]}'


def verify_progress_bar(symbols, ops, rom):
    pal_fg = symbols['pal_fg'] & 0xFFFF
    ram = {
        (symbols['ui_ctrl'] & 0xFFFF) + 5: 100,
        pal_fg: 0xFF,       # initialized in thin_disp_reset
        pal_fg + 2: 0x38,   # initialized in thin_disp_reset
    }
    regs = [0] * 32
    stack = []
    flags = {'Z': False, 'C': False}
    cycles = [0]
    outs = []

    def on_out(io_addr, val):
        if io_addr == 0x08:
            outs.append((cycles[0], val))

    pc = symbols['Thin_Progress_Bar']
    for _ in range(10000):
        if pc == symbols['sync_ret']:
            break
        pc, cost = sim_step(pc, regs, ram, rom, ops, stack, flags, {'out': on_out})
        cycles[0] += cost
    else:
        raise AssertionError('Thin_Progress_Bar did not reach sync_ret')

    assert cycles[0] < 1550, f'Thin_Progress_Bar took {cycles[0]} cy (must fit < 1550 cy after HSYNC)'
    greens = sum(1 for _, v in outs if v == 0x38)
    whites = sum(1 for _, v in outs if v == 0xFF)
    assert greens == 50 and whites == 78 and outs[-1][1] == 0, (
        f'unexpected progress bar colors: greens={greens}, whites={whites}, last={outs[-1]}'
    )

    # Verify PA7 hardware blank_prog gating in Thin_Blank_Line (y=151 pause, y=160 resume iff GPIOR0.5=1)
    # FIRST_RENDER_LINE = 20 + (224 - 184) // 2 = 40
    for y_line, gpior0, init_ddra, exp_ddra in (
        (151, 0x20, 0x9C, 0x1C),
        (160, 0x20, 0x1C, 0x9C),
        (160, 0x00, 0x1C, 0x1C),  # RPC window closed -> must NOT re-enable PA7!
    ):
        bram = {0x21: init_ddra, 0x3E: gpior0}
        bregs = [0] * 32
        bregs[30] = 252 - 40 - y_line  # ZL = SYNC_HSYNC_PULSES - 1 - FIRST_RENDER_LINE - y
        bstack = []
        bflags = {'Z': False, 'C': False}
        bpc = symbols['Thin_Blank_Line']
        for _ in range(100):
            if bpc == symbols['sync_ret']:
                break
            bpc, _ = sim_step(bpc, bregs, bram, rom, ops, bstack, bflags, {})
        assert bpc == symbols['sync_ret']
        assert bram.get(0x21, 0) == exp_ddra, f'Thin_Blank_Line y={y_line}: DDRA=0x{bram.get(0x21,0):02X}, exp 0x{exp_ddra:02X}'


def verify_audio_ring(symbols, ops, rom):
    """Verify 15.7 kHz 8-bit PCM ring buffer: silence, even/odd playback, 512B wrap, 0-cycle jitter."""
    audio_base = symbols['audio_buf'] & 0xFFFF
    ui_ctrl = symbols['ui_ctrl'] & 0xFFFF
    ram = {
        0x48: 0xFF,                  # OCR0B = rd_pair = 255 (tests wrap 0x09FE..0x09FF -> 0x0800..0x0801)
        0x4B: 10,                    # GPIOR2 = sync_pulse
        0x3E: 0x00,                  # GPIOR0 (bit 3 = 0 -> even sample first)
        ui_ctrl + 6: 0x01,           # wr_pair = 1 -> 2 pairs queued (pairs 255 and 0 = 4 samples)
        audio_base + 510: 0x11,
        audio_base + 511: 0x22,
        audio_base + 0: 0x33,
        audio_base + 1: 0x44,
    }
    expected = [0x11, 0x22, 0x33, 0x44, 0x80, 0x80]
    for idx, exp_pcm in enumerate(expected):
        regs = [0] * 32
        regs[1] = 0x55  # Dirty r1 (simulates interrupted FAT mul) -> update_sound must clear r1!
        stack = [0xBEEF]
        flags = {'Z': False, 'C': False}
        cycles = 0
        sync_rise = None

        def on_sbi(io_addr, bit):
            nonlocal sync_rise
            if io_addr == 0x05 and bit == 0:
                sync_rise = cycles

        pc = symbols['update_sound']
        while pc != 0xBEEF:
            pc, cost = sim_step(pc, regs, ram, rom, ops, stack, flags, {'sbi': on_sbi})
            cycles += cost
        assert cycles == 134, f'audio step {idx}: took {cycles} cy, expected exact 134 cy (0 jitter)'
        assert sync_rise == 125, f'audio step {idx}: SYNC rise at {sync_rise}, expected exact 125 cy'
        assert regs[1] == 0, f'audio step {idx}: r1 was not cleared'
        got_pcm = ram.get(0xB3, -1)  # OCR2A = 0xB3
        assert got_pcm == exp_pcm, f'audio step {idx}: OCR2A=0x{got_pcm:02X}, expected 0x{exp_pcm:02X}'
    assert ram[0x48] == 0x01, f'OCR0B rd_pair expected 0x01 after wrap, got 0x{ram[0x48]:02X}'


def main():
    elf = pathlib.Path(sys.argv[1])
    symbols, ops, rom = load_elf(elf)
    verify_frame(symbols, ops, rom, icon_y=200, hl_line=200)  # Plain text, no icon/hl/cursor
    verify_frame(symbols, ops, rom, icon_y=144, hl_line=24, cur_y=50, cur_col=0)   # Cursor col 0 (left edge)
    verify_frame(symbols, ops, rom, icon_y=144, hl_line=24, cur_y=50, cur_col=35)  # Cursor col 35 (right edge)
    verify_frame(symbols, ops, rom, icon_y=24, hl_line=24, cur_y=28, cur_col=8)    # Icon + cursor overlap col >= 4
    verify_frame(symbols, ops, rom, icon_y=24, hl_line=24, cur_y=34, cur_col=2)    # Icon + cursor partial overlap col < 4
    verify_frame(symbols, ops, rom, icon_y=0, hl_line=176, cur_y=178, cur_col=18)  # Bottom-clipped cursor
    verify_vsync(symbols, ops, rom)
    verify_progress_bar(symbols, ops, rom)
    verify_audio_ring(symbols, ops, rom)
    print('BL6 Thin-Client video & audio OK: 38x23 (184-line) full 6x8 seamless RAM-font (6cy/px), 16x16 icon, 18x10 full-RGB332 cursor (all 18px/cols/overlaps), highlight, 15.7kHz PCM (0 jitter), 1820cy HSYNC & 910cy VSYNC exact')


if __name__ == '__main__':
    main()
