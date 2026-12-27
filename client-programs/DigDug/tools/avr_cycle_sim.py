#!/usr/bin/env python3
"""Small source-level AVR interpreter used for deterministic blitter timing.

It executes the actual lower-case AVR assembly source, not a separate timing
model. The supported instruction subset is intentionally limited to the two
Popeye Mode 13 blitters. Cycle counts follow the classic AVR core used by the
ATmega644.
"""
from __future__ import annotations

import re
from dataclasses import dataclass
from pathlib import Path
from typing import Mapping

BASE_CYCLES = {
    "push": 2, "pop": 2, "mov": 1, "movw": 1, "ldi": 1,
    "mul": 2, "clr": 1, "subi": 1, "sbci": 1,
    "adiw": 2, "sbiw": 2, "ld": 2, "ldd": 2, "lds": 2, "sts": 2, "st": 2, "std": 2, "lpm": 3,
    "rjmp": 2, "jmp": 3, "rcall": 3, "call": 4, "ret": 4, "lsr": 1, "lsl": 1, "rol": 1,
    "add": 1, "adc": 1, "sub": 1, "sbc": 1, "andi": 1, "ori": 1,
    "and": 1, "or": 1, "eor": 1, "cpi": 1, "cp": 1, "tst": 1,
    "inc": 1, "dec": 1, "swap": 1, "com": 1, "neg": 1,
    "nop": 1,
}


@dataclass(frozen=True)
class Instruction:
    op: str
    args: tuple[str, ...]
    text: str
    line: int


class Program:
    def __init__(self, path: Path, symbols: Mapping[str, int]):
        self.path = Path(path)
        self.symbols = dict(symbols)
        self.instructions: list[Instruction] = []
        self.labels: dict[str, int] = {}

        for line_number, source_line in enumerate(self.path.read_text().splitlines(), 1):
            line = source_line.split("/*", 1)[0].split("//", 1)[0]
            line = line.split(";", 1)[0].strip()
            if not line or line.startswith("#") or line.startswith("*") or line.startswith("*/"):
                continue
            if line.endswith(":"):
                self.labels[line[:-1]] = len(self.instructions)
                continue
            if line.startswith("."):
                continue
            parts = line.split(None, 1)
            op = parts[0].lower()
            args: tuple[str, ...] = ()
            if len(parts) == 2:
                args = tuple(arg.strip() for arg in parts[1].split(","))
            self.instructions.append(Instruction(op, args, line, line_number))


class Cpu:
    def __init__(self, program: Program):
        self.program = program
        self.r = [0] * 32
        self.flash = bytearray(65536)
        self.sram = bytearray(65536)
        self.sp = 0xEFFF
        self.pc = 0
        self.cycles = 0
        self.zero = False
        self.carry = False
        self.negative = False
        self.call_stack: list[int] = []

    @staticmethod
    def register(name: str) -> int:
        if not re.fullmatch(r"r(?:[0-9]|[12][0-9]|3[01])", name):
            raise ValueError(f"invalid register {name}")
        return int(name[1:])

    @staticmethod
    def pointer_low(name: str) -> int:
        return {"X": 26, "Y": 28, "Z": 30}[name]

    def get_word(self, low: int) -> int:
        return self.r[low] | (self.r[low + 1] << 8)

    def set_word(self, low: int, value: int) -> None:
        self.r[low] = value & 0xFF
        self.r[low + 1] = (value >> 8) & 0xFF

    def _symbol_value(self, expression: str) -> int:
        expression = expression.strip()
        if expression in self.program.symbols:
            return self.program.symbols[expression]
        match = re.fullmatch(r"([A-Za-z_.$][A-Za-z0-9_.$]*)([+-](?:0x[0-9A-Fa-f]+|[0-9]+))?", expression)
        if match and match.group(1) in self.program.symbols:
            value = self.program.symbols[match.group(1)]
            if match.group(2):
                value += int(match.group(2), 0)
            return value
        return int(expression, 0)

    def evaluate(self, expression: str) -> int:
        expression = expression.strip()
        patterns = (
            (r"lo8\(\-\(([^)]+)\)\)", lambda value: (-value) & 0xFF),
            (r"hi8\(\-\(([^)]+)\)\)", lambda value: ((-value) >> 8) & 0xFF),
            (r"lo8\(([^)]+)\)", lambda value: value & 0xFF),
            (r"hi8\(([^)]+)\)", lambda value: (value >> 8) & 0xFF),
        )
        for pattern, transform in patterns:
            match = re.fullmatch(pattern, expression)
            if match:
                return transform(self._symbol_value(match.group(1)))
        return self._symbol_value(expression)

    def _branch(self, condition: bool, target: str) -> None:
        self.cycles += 2 if condition else 1
        self.pc = self.program.labels[target] if condition else self.pc + 1

    def step(self) -> bool:
        instruction = self.program.instructions[self.pc]
        op, args = instruction.op, instruction.args
        next_pc = self.pc + 1
        try:
            if op == "push":
                self.sram[self.sp] = self.r[self.register(args[0])]
                self.sp -= 1
            elif op == "pop":
                self.sp += 1
                self.r[self.register(args[0])] = self.sram[self.sp]
            elif op == "mov":
                self.r[self.register(args[0])] = self.r[self.register(args[1])]
            elif op == "movw":
                self.set_word(self.register(args[0]), self.get_word(self.register(args[1])))
            elif op == "ldi":
                self.r[self.register(args[0])] = self.evaluate(args[1]) & 0xFF
            elif op == "mul":
                value = self.r[self.register(args[0])] * self.r[self.register(args[1])]
                self.r[0], self.r[1] = value & 0xFF, (value >> 8) & 0xFF
                self.zero, self.carry = value == 0, bool(value & 0x8000)
            elif op == "clr":
                self.r[self.register(args[0])] = 0
                self.zero = True
            elif op in ("subi", "sbci"):
                destination = self.register(args[0])
                left = self.r[destination]
                right = (self.evaluate(args[1]) & 0xFF) + (1 if op == "sbci" and self.carry else 0)
                value = (left - right) & 0xFF
                self.carry = left < right
                self.r[destination] = value
                self.zero = value == 0 if op == "subi" else self.zero and value == 0
            elif op in ("adiw", "sbiw"):
                destination = self.register(args[0])
                left, right = self.get_word(destination), self.evaluate(args[1])
                if op == "adiw":
                    value = (left + right) & 0xFFFF
                    self.carry = left + right > 0xFFFF
                else:
                    value = (left - right) & 0xFFFF
                    self.carry = left < right
                self.set_word(destination, value)
                self.zero = value == 0
            elif op == "ld":
                destination = self.register(args[0])
                spec = args[1]
                low = self.pointer_low(spec[0])
                address = self.get_word(low)
                self.r[destination] = self.sram[address]
                if spec.endswith("+"):
                    self.set_word(low, address + 1)
            elif op == "ldd":
                destination = self.register(args[0])
                match = re.fullmatch(r"([XYZ])\+([0-9]+)", args[1])
                if match is None:
                    raise ValueError(f"invalid displacement {args[1]}")
                address = self.get_word(self.pointer_low(match.group(1))) + int(match.group(2))
                self.r[destination] = self.sram[address & 0xFFFF]
            elif op == "lds":
                destination = self.register(args[0])
                self.r[destination] = self.sram[self.evaluate(args[1])]
            elif op == "sts":
                self.sram[self.evaluate(args[0])] = self.r[self.register(args[1])]
            elif op == "st":
                spec = args[0]
                low = self.pointer_low(spec[0])
                address = self.get_word(low)
                self.sram[address] = self.r[self.register(args[1])]
                if spec.endswith("+"):
                    self.set_word(low, address + 1)
            elif op == "std":
                match = re.fullmatch(r"([XYZ])\+([0-9]+)", args[0])
                if match is None:
                    raise ValueError(f"invalid displacement {args[0]}")
                address = self.get_word(self.pointer_low(match.group(1))) + int(match.group(2))
                self.sram[address & 0xFFFF] = self.r[self.register(args[1])]
            elif op == "lpm":
                destination = self.register(args[0])
                address = self.get_word(30)
                self.r[destination] = self.flash[address]
                if args[1].endswith("+"):
                    self.set_word(30, address + 1)
            elif op in ("rjmp", "jmp"):
                next_pc = self.program.labels[args[0]]
            elif op in ("rcall", "call"):
                self.call_stack.append(self.pc + 1)
                next_pc = self.program.labels[args[0]]
            elif op == "ret":
                if not self.call_stack:
                    self.cycles += BASE_CYCLES[op]
                    return False
                next_pc = self.call_stack.pop()
            elif op in ("lsr", "lsl", "rol"):
                destination = self.register(args[0])
                value = self.r[destination]
                if op == "lsr":
                    self.carry, result = bool(value & 1), value >> 1
                elif op == "lsl":
                    self.carry, result = bool(value & 0x80), (value << 1) & 0xFF
                else:
                    old_carry = 1 if self.carry else 0
                    self.carry, result = bool(value & 0x80), ((value << 1) | old_carry) & 0xFF
                self.r[destination] = result
                self.zero = result == 0
            elif op in ("add", "adc", "sub", "sbc"):
                destination = self.register(args[0])
                left = self.r[destination]
                right = self.r[self.register(args[1])]
                if op in ("adc", "sbc") and self.carry:
                    right += 1
                if op in ("add", "adc"):
                    value, carry = (left + right) & 0xFF, left + right > 0xFF
                else:
                    value, carry = (left - right) & 0xFF, left < right
                self.r[destination], self.carry = value, carry
                self.zero = value == 0 if op in ("add", "sub") else self.zero and value == 0
            elif op == "andi":
                destination = self.register(args[0])
                self.r[destination] &= self.evaluate(args[1])
                self.zero = self.r[destination] == 0
            elif op == "ori":
                destination = self.register(args[0])
                self.r[destination] |= self.evaluate(args[1])
                self.zero = self.r[destination] == 0
            elif op == "and":
                destination = self.register(args[0])
                self.r[destination] &= self.r[self.register(args[1])]
                self.zero = self.r[destination] == 0
            elif op == "or":
                destination = self.register(args[0])
                self.r[destination] |= self.r[self.register(args[1])]
                self.zero = self.r[destination] == 0
            elif op == "eor":
                destination = self.register(args[0])
                self.r[destination] ^= self.r[self.register(args[1])]
                self.zero = self.r[destination] == 0
            elif op in ("cpi", "cp"):
                left = self.r[self.register(args[0])]
                right = (self.evaluate(args[1]) & 0xFF) if op == "cpi" else self.r[self.register(args[1])]
                self.zero, self.carry = left == right, left < right
            elif op == "tst":
                value = self.r[self.register(args[0])]
                self.zero = value == 0
                self.negative = bool(value & 0x80)
            elif op == "inc":
                destination = self.register(args[0])
                self.r[destination] = (self.r[destination] + 1) & 0xFF
                self.zero = self.r[destination] == 0
            elif op == "dec":
                destination = self.register(args[0])
                self.r[destination] = (self.r[destination] - 1) & 0xFF
                self.zero = self.r[destination] == 0
            elif op == "swap":
                destination = self.register(args[0])
                value = self.r[destination]
                self.r[destination] = ((value & 0x0F) << 4) | (value >> 4)
            elif op == "com":
                destination = self.register(args[0])
                self.r[destination] = (~self.r[destination]) & 0xFF
                self.zero, self.carry = self.r[destination] == 0, True
            elif op == "neg":
                destination = self.register(args[0])
                original = self.r[destination]
                self.r[destination] = (-original) & 0xFF
                self.zero, self.carry = self.r[destination] == 0, original != 0
            elif op in ("brne", "breq", "brlo", "brsh", "brcc", "brcs", "brmi"):
                condition = {
                    "brne": not self.zero, "breq": self.zero,
                    "brlo": self.carry, "brsh": not self.carry,
                    "brcc": not self.carry, "brcs": self.carry,
                    "brmi": self.negative,
                }[op]
                self._branch(condition, args[0])
                return True
            elif op == "cpse":
                skip = self.r[self.register(args[0])] == self.r[self.register(args[1])]
                words = 2 if skip and self.program.instructions[self.pc + 1].op in ("call", "jmp", "lds", "sts") else 1
                self.cycles += 1 + words if skip else 1
                self.pc += 2 if skip else 1
                return True
            elif op in ("sbrc", "sbrs"):
                bit_set = bool(self.r[self.register(args[0])] & (1 << self.evaluate(args[1])))
                skip = not bit_set if op == "sbrc" else bit_set
                self.cycles += 2 if skip else 1
                self.pc = self.pc + (2 if skip else 1)
                return True
            elif op == "nop":
                pass
            else:
                raise NotImplementedError(op)
        except Exception as error:
            raise RuntimeError(f"{self.program.path}:{instruction.line}: {instruction.text}: {error}") from error

        self.cycles += BASE_CYCLES[op]
        self.pc = next_pc
        return True

    def run(self, label: str, max_steps: int = 1_000_000) -> int:
        self.pc = self.program.labels[label]
        steps = 0
        while self.step():
            steps += 1
            if steps > max_steps:
                raise RuntimeError("AVR simulation step limit exceeded")
        return self.cycles
