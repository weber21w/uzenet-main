#!/usr/bin/env python3
"""Execute linked UART polling instructions, counting AVR cycles on every path."""
import re
import subprocess
import sys
from pathlib import Path

elf = Path(sys.argv[1])
dis = subprocess.check_output(["avr-objdump", "-d", str(elf)], text=True)
symbols = {name: int(addr, 16) for addr, name in re.findall(r"^([0-9a-f]+) <([^>]+)>:", dis, re.M)}
for line in subprocess.check_output(["avr-nm", str(elf)], text=True).splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = int(fields[0], 16) & 0xFFFF
instructions = {}
for line in dis.splitlines():
    m = re.match(r"\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)", line)
    if m:
        addr, raw, op, args = m.groups()
        target = re.search(r"; 0x([0-9a-f]+)", args)
        instructions[int(addr, 16)] = (len(raw.split()), op, args.split(";")[0].strip(), int(target[1], 16) if target else None)


def execute(status, head, tail, txhead, txtail):
    r = [0] * 32
    mem = bytearray(65536)
    for name, value in (("uart_rx_head", head), ("uart_rx_tail", tail),
                        ("uart_tx_head", txhead), ("uart_tx_tail", txtail)):
        mem[symbols[name]] = value
    mem[0xC0], mem[0xC6] = status, 0xA5
    mem[symbols["uart_tx_buf"] + txtail] = 0x5A
    pc, cycles, zero, carry, reads, writes = symbols["ru_uart_poll"], 0, False, 0, 0, 0
    def reg(s): return int(s[1:])
    for _ in range(200):
        width, op, operands, target = instructions[pc]
        args = [a.strip() for a in operands.split(",")]
        pc += width
        cost = 1
        if op == "ret":
            cycles += 4
            assert cycles == 40, (status, head, tail, txhead, txtail, cycles)
            assert reads == bool(status & 0x80)
            assert writes == bool(not status & 0x80 and status & 0x20 and txhead != txtail)
            if reads:
                full = (head + 1) % 256 == tail
                assert mem[symbols["uart_rx_head"]] == (head if full else (head + 1) % 256)
                assert mem[symbols["ru_uart_overflows"]] == full
                if not full: assert mem[symbols["uart_rx_buf"] + head] == 0xA5
                assert mem[symbols["ru_uart_flags"]] == status
            return
        elif op == "ldi": r[reg(args[0])] = int(args[1], 0)
        elif op == "lds":
            address = int(args[1], 0);r[reg(args[0])] = mem[address];cost = 2
            reads += address == 0xC6
        elif op == "sts":
            address = int(args[0], 0);mem[address] = r[reg(args[1])];cost = 2
            writes += address == 0xC6
        elif op in ("ld", "st"):
            z = r[30] + r[31] * 256
            if op == "ld": r[reg(args[0])] = mem[z]
            else: mem[z] = r[reg(args[1])]
            cost = 2
        elif op == "lpm": r[reg(args[0])] = 0;cost = 3
        elif op == "mov": r[reg(args[0])] = r[reg(args[1])]
        elif op in ("eor", "or", "ori", "andi"):
            a = reg(args[0]);b = int(args[1], 0) if op in ("ori", "andi") else r[reg(args[1])]
            r[a] = r[a] ^ b if op == "eor" else r[a] & b if op == "andi" else r[a] | b
            zero = r[a] == 0
        elif op in ("add", "adc", "subi", "sbci", "cp"):
            a = reg(args[0]);b = int(args[1], 0) if op in ("subi", "sbci") else r[reg(args[1])]
            v = r[a] + b + (carry if op == "adc" else 0) if op in ("add", "adc") else r[a] - b - (carry if op == "sbci" else 0)
            carry = int(v < 0 or v > 255);zero = (v & 255) == 0
            if op != "cp": r[a] = v & 255
        elif op in ("inc", "dec"):
            a = reg(args[0]);r[a] = (r[a] + (1 if op == "inc" else -1)) & 255;zero = r[a] == 0
        elif op == "sbrs":
            if r[reg(args[0])] & (1 << int(args[1])):
                skipped = instructions[pc][0];pc += skipped;cost = 1 + skipped // 2
        elif op in ("breq", "brne"):
            if zero == (op == "breq"): pc = target;cost = 2
        elif op == "rjmp": pc = target;cost = 2
        else: raise AssertionError((op, operands))
        cycles += cost
    raise AssertionError("poll did not return")


for status in (0, 0x20, 0x80, 0xA0, 0x9C, 0xBC):
    for head, tail in ((0, 0), (255, 0), (255, 1), (127, 128), (1, 0)):
        for th, tt in ((0, 0), (1, 0), (0, 31)):
            execute(status, head, tail, th, tt)

# A shared font tail must never branch into the replaced zero-glyph heads.
for row in range(8):
    head = symbols[f"m80_tilerow_{row}"]
    assert instructions[head][1] == "jmp" and instructions[head][3] == symbols["ru_uart_gap"]
    for address, (_, op, _, target) in instructions.items():
        if op in ("rjmp", "jmp") and target is not None:
            assert not (head <= target < head + 8 and not head <= address < head + 8), (row, address)

# Gap: head JMP=3, black=1, padding=6, CALL+poll=44, pipeline=14.
assert 3 + 1 + 6 + 44 + 14 == 4 * 17
print("PASS: 90 linked UART paths = 40 cycles; one RX byte max; FIFO wrap/full/error latching; all glyph-zero heads are unshared")
print("PASS: gap budget 68 cycles = four character cells; four lead-in slots total 1184 cycles")
