#!/usr/bin/env python3
"""Execute linked selector input code through row/page moves and flash dispatch."""
import re
import subprocess
import sys

elf = sys.argv[1]
symbols = {p[2]: int(p[0], 16) for line in subprocess.check_output(['avr-nm', '-n', elf], text=True).splitlines() if len(p := line.split()) == 3}
ops = {}
for line in subprocess.check_output(['avr-objdump', '-d', '-z', elf], text=True).splitlines():
    match = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
    if match:
        ops[int(match[1], 16)] = (len(match[2].split()), match[3], match[4])


def run(count, selected, buttons, previous=0, preference=0, stored_preference=None):
    regs = [0] * 32
    regs[9], regs[10], regs[11] = preference, previous, 1
    regs[12], regs[13] = count & 255, count >> 8
    regs[16], regs[17] = selected & 255, selected >> 8
    pc, stack = symbols['game_input'], []
    zero = carry = False
    writes, enables = [], []
    reg = lambda text: int(text[1:])
    for _ in range(100):
        if pc in (symbols['Game_Selector_loop'], symbols['game_program'], symbols.get('game_update', -1), symbols.get('game_draw_boot', -1)):
            assert regs[1] == 0 and regs[12] + (regs[13] << 8) == count
            assert regs[10] == buttons
            action = 'update' if pc == symbols.get('game_update') else pc == symbols['game_program']
            expected = [preference] if action and stored_preference is not None and stored_preference != preference else []
            assert writes == expected and enables == ([(0x1f, 2), (0x1f, 1)] if expected else []), 'boot preference save'
            return regs[16] + (regs[17] << 8), action, regs[9]
        if pc == symbols['ReadEeprom_Head']:
            regs[24] = regs[9] if stored_preference is None else stored_preference
            pc = stack.pop()
            continue
        if pc == symbols['ReadJoypad']:
            regs[24], regs[25] = buttons, 0
            pc = stack.pop()
            continue
        size, op, argument = ops[pc]
        args = argument.split(';')[0].strip().split(', ')
        target = re.search(r'; 0x([0-9a-f]+)', argument)
        next_pc = pc + size
        if op == 'ldi':
            regs[reg(args[0])] = int(args[1], 0)
        elif op == 'out':
            assert int(args[0], 0) == 0x20
            writes.append(regs[reg(args[1])])
        elif op == 'sbi':
            enables.append(tuple(int(arg, 0) for arg in args))
        elif op in ('cli', 'sei'):
            pass
        elif op in ('mov', 'movw'):
            dest, source = reg(args[0]), reg(args[1])
            width = 2 if op == 'movw' else 1
            regs[dest:dest+width] = regs[source:source+width]
        elif op in ('eor', 'and', 'or', 'andi'):
            dest = reg(args[0])
            value = int(args[1], 0) if op == 'andi' else regs[reg(args[1])]
            regs[dest] = (regs[dest] ^ value) if op == 'eor' else ((regs[dest] | value) if op == 'or' else (regs[dest] & value))
            zero = regs[dest] == 0
        elif op == 'lsr':
            dest = reg(args[0])
            carry = bool(regs[dest] & 1)
            regs[dest] >>= 1
            zero = regs[dest] == 0
        elif op in ('add', 'adc', 'sub', 'sbc', 'subi', 'sbci', 'cp', 'cpc'):
            dest = reg(args[0])
            value = int(args[1], 0) if op in ('subi', 'sbci') else regs[reg(args[1])]
            if op in ('adc', 'sbc', 'sbci', 'cpc'):
                value += int(carry)
            result = regs[dest] + value if op in ('add', 'adc') else regs[dest] - value
            carry = not 0 <= result <= 255
            zero = (result & 255) == 0 and (zero if op in ('sbc', 'sbci', 'cpc') else True)
            if op not in ('cp', 'cpc'):
                regs[dest] = result & 255
        elif op in ('inc', 'neg'):
            dest = reg(args[0])
            regs[dest] = (regs[dest] + 1 if op == 'inc' else -regs[dest]) & 255
            zero = regs[dest] == 0
            if op == 'neg':
                carry = not zero
        elif op in ('breq', 'brne', 'brcs', 'brcc'):
            condition = zero if op in ('breq', 'brne') else carry
            if condition == (op in ('breq', 'brcs')):
                next_pc = int(target[1], 16)
        elif op in ('sbrc', 'sbrs'):
            if bool(regs[reg(args[0])] & (1 << int(args[1], 0))) == (op == 'sbrs'):
                next_pc += ops[next_pc][0]
        elif op in ('rjmp', 'rcall'):
            if op == 'rcall':
                stack.append(next_pc)
            next_pc = int(target[1], 16)
        else:
            raise AssertionError((hex(pc), op, argument))
        pc = next_pc
    raise AssertionError('navigation did not finish')

cases = 0
for count in (1, 2, 15, 16, 17, 20, 31, 32, 33, 255, 256, 257, 300, 511, 512, 513,
              65519, 65520, 65521, 65534, 65535):
    selections = range(count) if count <= 513 else sorted(set(range(17)) | set(range(count-33, count)) | {254, 255, 256, 257, 32767, 32768})
    for selected in selections:
        page = selected // 16
        pages = (count + 15) // 16
        for buttons, expected in ((16, (selected-1) % count), (32, (selected+1) % count),
                                  (64, ((page-1) % pages)*16), (128, ((page+1) % pages)*16)):
            assert run(count, selected, buttons) == (expected, False, 0), (count, selected, buttons)
            assert run(count, selected, buttons, previous=buttons) == (selected, False, 0), ('held',count,selected,buttons)
            for start in (4, 8, 12):
                action = 'update' if start == 4 and 'game_update' in symbols else True
                assert run(count, selected, buttons | start) == (selected, action, 0), ('action precedence',count,selected,buttons)
            cases += 4
for preference in (0, 1, 255):
    assert run(300, 257, 1, preference=preference) == (257, False, int(not preference) if 'game_draw_boot' in symbols else preference)
    assert run(300, 257, 1, previous=1, preference=preference) == (257, False, preference)
    for stored in (0, 1, 255):
        for button in (4, 8, 12):
            action = 'update' if button == 4 and 'game_update' in symbols else True
            assert run(300, 257, button, preference=preference, stored_preference=stored) == (257, action, preference)
            assert run(300, 257, button, previous=button, preference=preference, stored_preference=stored) == (257, False, preference)
print(f'Navigation OK: {cases} linked cases; Up/Down rows, Left/Right pages, short-page/65535 wrap, held keys, Start/Select precedence and profile-specific B behavior')
