#!/usr/bin/env python3
"""Run linked BL5 request/startup instructions with modeled EEPROM and FAT init.

Exercises the real fixed entry, overlapping parameter copy, RAM/font clearing,
EEPROM read, and request dispatch. Hardware interrupt timing is tested elsewhere.
"""
import pathlib
import re
import subprocess
import sys
import tempfile
from uart_model import uart_registers

elf = sys.argv[1]
symbols = {f[2]: int(f[0], 16) for line in subprocess.check_output(
    ['avr-nm', '-n', elf], text=True).splitlines() if len(f := line.split()) == 3}
ops = {}
uart = uart_registers(symbols)
for line in subprocess.check_output(['avr-objdump', '-d', '-z', elf], text=True).splitlines():
    if m := re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line):
        ops[int(m[1], 16)] = len(m[2].split()), m[3], m[4]
with tempfile.TemporaryDirectory() as directory:
    path = pathlib.Path(directory) / 'flash.bin'
    subprocess.run(['avr-objcopy', '-O', 'binary', '-j', '.text', '-j', '.tile',
                    '--set-section-flags', '.tile=alloc,load', elf, str(path)], check=True)
    flash = path.read_bytes()
origin=min(ops)
assert origin==0xf000 or ('bar_pending' in symbols and origin==0xef00) or ('Uart_Service' in symbols and origin==0xed00)
io_sequences = []


def run(flags, preference, source=None):
    regs, memory, stack = [0xa5] * 32, {}, []
    memory[symbols['uart_rx_tail'] & 65535] = 0xa5
    memory[symbols['uart_rx_errors'] & 65535] = 0xa5
    memory[0xb0] = memory[0xb1] = 0xff  # Previous game's Timer2/PWM state.
    sd = symbols['res_sd_struct'] & 65535
    data = bytes([flags]) + bytes(range(1, 23))
    start = sd if source is None else source
    memory.update({start + i: b for i, b in enumerate(data)})
    regs[24], regs[25] = start & 255, start >> 8
    pc = symbols['Initialize'] if source is None else origin+0x30
    zero = carry = tflag = False
    fat_calls = 0
    io_writes = []
    register = lambda s: int(s[1:])
    for step in range(100000):
        if pc == symbols['Initialize_ioloop_end']:
            # Each timed pair is two adjacent ST instructions (two cycles
            # apiece), with no branch/decode work between the writes.
            assert len(io_writes) == 38, 'startup register write count changed'
            for address, values in ((0x60, [0x18, 0]), (0x61, [0x80, 0]), (0x55, [1, 2])):
                writes = [w for w in io_writes if w[2] == address]
                assert [w[3] for w in writes] == values, (address, writes)
                assert writes[1][0] == writes[0][0] + 1
                assert writes[1][1] == writes[0][1] + 2
            assert next(i for i,w in enumerate(io_writes) if w[2:]==(0x54,0)) < next(i for i,w in enumerate(io_writes) if w[2]==0x60), 'reset flags must clear before disabling watchdog'
            io_sequences.append([(address,value) for _,_,address,value in io_writes])
            registers = dict(io_sequences[-1])
            assert registers[uart.control] == registers[uart.status] == registers[uart.baud+1] == 0
            assert registers[uart.baud] == 185 and registers[uart.status+2] == 6
            other = 0xc8 if uart.port == 0 else 0xc0
            assert not any(other <= addr <= other+6 for addr in registers), 'startup touched the unselected UART'
            if uart.port == 0:
                assert registers[0x2a] == 0xd2 and registers[0x2b] == 0x77
                assert not (registers[0x21] | registers[0x22]) & 0x80, 'ESP GPIO0 must be released without pullup'
                assert not (registers[0x2a] | registers[0x2b]) & 8, 'ESP reset must be released without pullup'
        if pc in (symbols['main_cread_loop'], symbols['Res_Prog_Uze']):
            assert memory[uart.control] == 0x18, 'selected UART RX/TX not enabled'
            if 'Uart_Service' in symbols:
                assert memory[0x3e] == 2, 'FAST_RX startup must enable normal HSYNC before the first interrupt'
            assert memory[symbols['sync_pulse'] & 65535] == 6, 'startup did not initialize the video line counter'
            # OCR0B is UART scratch only while Timer0 uses OCR0A as CTC TOP,
            # compare-B output is disconnected and Timer0 interrupts are off.
            assert memory[0x44] == 0x42 and memory[0x45] == 1
            assert memory[0x47] == 0 and memory[0x6e] == 0
        if 'bar_pending' in symbols and pc in (symbols['main_cread_loop'],symbols['Game_Selector'],symbols['Res_Prog_Uze']):
            assert memory[symbols['bar_pending']&65535]==int(source is not None)
            assert memory[symbols['bar_row']&65535]==23
        if pc == symbols['main_cread_loop']:
            assert memory[symbols['uart_rx_errors'] & 65535] == 0, 'startup did not clear UART errors'
            assert memory[symbols['uart_rx_tail'] & 65535] == 0, 'startup did not clear UART tail'
            assert memory[0xb0] == memory[0xb1] == 0 and not memory[0x2b] & 128, 'audio not quiet'
            assert source is None, 'handoff entered automatic/game-first startup'
            return
        if pc == symbols['Game_Selector']:
            raise AssertionError('SD request unexpectedly entered selector')
            assert memory[sd] == flags
            return
        if pc == symbols['Res_Prog_Uze']:
            assert memory[symbols['uart_rx_errors'] & 65535] == 0, 'request did not clear UART errors'
            assert memory[symbols['uart_rx_tail'] & 65535] == 0, 'request did not clear UART tail'
            assert memory[0xb0] == memory[0xb1] == 0 and not memory[0x2b] & 128, 'audio not quiet'
            assert source is not None and fat_calls == 1
            assert symbols['Res_Prog_Uze_Nw'] == symbols['Res_Prog_Uze'], 'SD requests must share the immediate entry'
            return
        if pc == symbols['FAT_Init']:
            assert bytes(memory[sd+i] for i in range(3, 23)) == data[3:]
            assert memory[sd+1] | memory[sd+2] << 8 == symbols['res_sd_sector'] & 65535
            fat_calls += 1
            regs[24] = 0
            zero = True
            pc = stack.pop()
            continue
        size, op, text = ops[pc]
        args = text.split(';')[0].strip().split(', ')
        target = re.search(r'; 0x([0-9a-f]+)', text)
        next_pc = pc + size
        if op == 'ldi': regs[register(args[0])] = int(args[1], 0)
        elif op == 'mov': regs[register(args[0])] = regs[register(args[1])]
        elif op == 'movw':
            d, s = register(args[0]), register(args[1])
            regs[d:d+2] = regs[s:s+2]
        elif op in ('ld', 'st', 'lpm'):
            pointer = args[0] if op == 'st' else args[1]
            r = {'X': 26, 'Y': 28, 'Z': 30}[pointer.strip('-+')]
            address = regs[r] | regs[r+1] << 8
            if pointer.startswith('-'): address -= 1
            if op == 'st':
                memory[address] = regs[register(args[1])]
                if address < 0x100:
                    io_writes.append((step, pc, address, memory[address]))
            else: regs[register(args[0])] = flash[address-origin] if op == 'lpm' else memory.get(address, 0)
            if pointer.endswith('+'): address += 1
            regs[r], regs[r+1] = address & 255, address >> 8
        elif op == 'sts': memory[int(args[0], 0)] = regs[register(args[1])]
        elif op == 'lds': regs[register(args[0])] = memory.get(int(args[1], 0), 0)
        elif op == 'std':
            address = (regs[30] | regs[31] << 8) + int(args[0].split('+')[1])
            memory[address] = regs[register(args[1])]
        elif op == 'out':
            io, value = int(args[0], 0), regs[register(args[1])]
            memory[io + 32] = value
            if io == 0x3f: zero, carry, tflag = bool(value & 2), bool(value & 1), bool(value & 64)
        elif op == 'in':
            assert int(args[1], 0) == 0x20 and memory[0x41] == 0x16
            regs[register(args[0])] = preference
        elif op == 'sbic':
            if not memory.get(int(args[0], 0) + 32, 0) & (1 << int(args[1], 0)):
                next_pc += ops[next_pc][0]
        elif op in ('sbi', 'sei', 'wdr', 'nop'): pass
        elif op in ('eor', 'and'):
            r = register(args[0]); value = regs[register(args[1])]
            regs[r] = regs[r] ^ value if op == 'eor' else regs[r] & value
            zero = regs[r] == 0
        elif op in ('cpi', 'subi', 'sbci'):
            r = register(args[0]); value = int(args[1], 0) + (carry if op == 'sbci' else 0)
            result = regs[r] - value
            zero, carry = (result & 255) == 0 and (zero if op == 'sbci' else True), result < 0
            if op != 'cpi': regs[r] = result & 255
        elif op in ('adiw', 'sbiw'):
            r = register(args[0]); value = (regs[r] | regs[r+1] << 8) + int(args[1], 0) * (1 if op == 'adiw' else -1)
            zero, carry = value & 65535 == 0, value > 65535 if op == 'adiw' else value < 0
            regs[r], regs[r+1] = value & 255, value >> 8 & 255
        elif op == 'dec':
            r = register(args[0]); regs[r] = (regs[r]-1) & 255; zero = regs[r] == 0
        elif op == 'mul':
            value = regs[register(args[0])] * regs[register(args[1])]
            regs[0], regs[1] = value & 255, value >> 8
            zero, carry = value == 0, bool(value & 32768)
        elif op == 'set': tflag = True
        elif op == 'cpse':
            if regs[register(args[0])] == regs[register(args[1])]: next_pc += ops[next_pc][0]
        elif op == 'sbrc':
            if not regs[register(args[0])] & (1 << int(args[1], 0)): next_pc += ops[next_pc][0]
        elif op in ('breq', 'brne', 'brts'):
            if {'breq': zero, 'brne': not zero, 'brts': tflag}[op]: next_pc = int(target[1], 16)
        elif op in ('rjmp', 'rcall'):
            if op == 'rcall': stack.append(next_pc)
            next_pc = int(target[1], 16)
        elif op == 'ret': next_pc = stack.pop()
        else: raise AssertionError((hex(pc), op, text))
        pc = next_pc
    raise AssertionError('startup did not reach its destination')


for preference in (0, 1, 255):
    for flags in (0, 0x17, 0x80, 0xff): run(flags, preference)
    for flags in (0, 1, 3, 7, 0x17, 0x80, 0x83, 0xff):
        for source in (0x321, 0x10d0, 0x10e9): run(flags, preference, source)
print(('Handoff OK: fixed F030 entry' if origin==0xf000 else 'Candidate handoff OK: relocated request entry')+', parameter copy/overlap, real startup/font/EEPROM; '
      'all requests retain original SD semantics; no game-side network handoff')
print('Startup I/O OK: all 38 writes; watchdog, clock and vector-select pairs remain two cycles apart')
