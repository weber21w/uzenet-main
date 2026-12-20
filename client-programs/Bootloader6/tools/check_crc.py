#!/usr/bin/env python3
"""Execute linked public CRC7/CRC16 helpers against independent references.

Checks every incoming CRC with a fixed byte, every byte at representative
CRCs, preserved registers, balanced stack and the call-tree stack bound.
An optional prior ELF checks identical CRC16 timing and the
fourteen-cycle CRC7 increase.
"""
import binascii
import re
import subprocess
import sys


def load(path, entry='SD_CRC16_Byte'):
    symbols = {}
    for line in subprocess.check_output(['avr-nm', '-n', path], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            symbols[fields[2]] = int(fields[0], 16)
    ops = {}
    for line in subprocess.check_output(['avr-objdump', '-d', '-z', path], text=True).splitlines():
        match = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
        if not match:
            continue
        pc, encoded, op, operands = match.groups()
        if op not in ('eor', 'ldi', 'mov', 'movw', 'add', 'adc', 'brcc', 'rcall', 'rjmp', 'sbrc', 'lsr', 'ret'):
            continue
        address = int(pc, 16)
        if op in ('rcall', 'rjmp', 'brcc'):
            args = (int(re.search(r'; 0x([0-9a-f]+)', operands)[1], 16),)
        elif op == 'ret':
            args = ()
        else:
            args = tuple(int(value[1:]) if value.startswith('r') else int(value, 0)
                         for value in operands.split(';')[0].strip().split(', '))
        ops[address] = (address + len(encoded.split()), op, args)
    return symbols[entry], ops


def execute(program, crc, byte, width=16, upload=False):
    pc, ops = program
    regs = [(index * 37 + 11) & 255 for index in range(32)]
    regs[22], regs[24], regs[25] = byte, crc & 255, crc >> 8
    if upload:
        regs[2], regs[3], regs[24] = crc & 255, crc >> 8, byte
    original = regs[:]
    stack = []
    carry = False
    cycles = depth = 0
    for _ in range(200):
        next_pc, op, args = ops[pc]
        cycles += 1
        if op == 'ldi':
            regs[args[0]] = args[1]
        elif op == 'mov':
            regs[args[0]] = regs[args[1]]
        elif op == 'movw':
            regs[args[0]:args[0]+2] = regs[args[1]:args[1]+2]
        elif op == 'eor':
            regs[args[0]] ^= regs[args[1]]
        elif op in ('add', 'adc'):
            value = regs[args[0]] + regs[args[1]] + (carry if op == 'adc' else 0)
            regs[args[0]], carry = value & 255, value > 255
        elif op == 'lsr':
            carry = bool(regs[args[0]] & 1)
            regs[args[0]] >>= 1
        elif op == 'brcc':
            if not carry:
                next_pc = args[0]
                cycles += 1
        elif op == 'sbrc':
            if not regs[args[0]] & (1 << args[1]):
                skipped = ops[next_pc][0] - next_pc
                next_pc += skipped
                cycles += skipped // 2
        elif op == 'rjmp':
            next_pc = args[0]
            cycles += 1
        elif op == 'rcall':
            stack.append(next_pc)
            depth = max(depth, len(stack))
            next_pc = args[0]
            cycles += 2
        elif op == 'ret':
            cycles += 3
            if not stack:
                clobbers = (22, 23, 24, 25) if width == 16 else (22, 24)
                if upload:
                    clobbers = (2, 3, 18, 22, 23, 25)
                assert all(regs[index] == original[index] for index in range(32)
                           if index not in clobbers), 'public CRC clobber'
                if width == 16:
                    assert regs[22:24] == [0x21, 0x10]
                else:
                    assert regs[22] == 0x89
                value = regs[2] | regs[3] << 8 if upload else regs[24] | (regs[25] << 8 if width == 16 else 0)
                return value, cycles, depth * 2
            next_pc = stack.pop()
        pc = next_pc
    raise AssertionError('CRC helper did not return')


program = load(sys.argv[1])
cases = [(crc, 0xA5) for crc in range(65536)]
cases += [(crc, byte) for crc in (0, 0xFFFF, 0x1021, 0x8001) for byte in range(256)]
for crc, byte in cases:
    actual, cycles, stack = execute(program, crc, byte)
    assert actual == binascii.crc_hqx(bytes([byte]), crc), (crc, byte, actual)
    assert stack == 6, stack  # Excludes the caller's own return address.
if len(sys.argv) > 2:
    previous = load(sys.argv[2])
    for crc in (0, 1, 0x1021, 0x8000, 0xFFFF):
        for byte in range(256):
            actual, cycles, stack = execute(program, crc, byte)
            old, old_cycles, old_stack = execute(previous, crc, byte)
            assert (actual, cycles) == (old, old_cycles)
            assert stack <= 6
print(f'Public CRC16 OK: {len(cases)} cases, all incoming CRC states, all byte values, '
      'register preservation, balanced stack (6 internal bytes)'
      + ('; baseline results/cycles identical' if len(sys.argv) > 2 else ''))

upload = load(sys.argv[1], 'upload_crc')
for crc, byte in cases:
    actual, cycles, stack = execute(upload, crc, byte, upload=True)
    assert actual == binascii.crc_hqx(bytes([byte]), crc), (crc, byte, actual)
    assert stack == 8, stack  # Wrapper's call plus the public helper's stack.
print(f'Upload CRC16 OK: {len(cases)} cases, byte/persistent-register preservation, '
      'balanced stack (8 internal bytes), independent CRC16 reference')


def crc7(crc, byte):
    for bit in range(7, -1, -1):
        feedback = ((crc >> 6) ^ (byte >> bit)) & 1
        crc = ((crc << 1) & 127) ^ (9 if feedback else 0)
    return crc


program = load(sys.argv[1], 'SD_CRC7_Byte')
previous = load(sys.argv[2], 'SD_CRC7_Byte') if len(sys.argv) > 2 else None
for crc in range(256):
    for byte in range(256):
        actual, cycles, stack = execute(program, crc, byte, width=7)
        assert actual == crc7(crc, byte), (crc, byte, actual)
        assert stack == 6, stack
        if previous:
            old, old_cycles, _ = execute(previous, crc, byte, width=7)
            assert actual == old and cycles == old_cycles + 14
print('Public CRC7 OK: 65536 cases, every input CRC/byte, register preservation, '
      'balanced stack (6 internal bytes)'
      + ('; baseline result identical, fourteen extra cycles per byte' if previous else ''))
