#!/usr/bin/env python3
"""UNOS Multi-Stream UMX1 Hub Server (UDP + WebSocket, pure Python stdlib).

Supports TWO simultaneous transports:
  1. UMX1 HMAC-SHA256 UDP (default 127.0.0.1:19991) for native CUzeBoxEX & ESP8266
  2. Browser WebSocket bridge (--ws-host/--ws-port, e.g. 127.0.0.1:8446 behind
     /unos-radio/ws) for https://uzenet.us/try/ web emulator

Multiplexed UMX1 Streams (all packets <= 34 B for native UDP compatibility):
  Stream 1 (UMX_SVC_AUDIO=5): 7 Radio Stations (3 built-in synth + 4 live SomaFM
                               internet radio streams via ffmpeg w/ instant fallback)
  Stream 2 (UMX_SVC_CHAT =6): Live multi-user Lobby Chat + Real-Time NTP Clock sync
  Stream 3 (UMX_SVC_WEB  =7): Retro Web / Gopher Browser, Floyd-Steinberg 2bpp Image
                               Streamer, Package Repository (`pkg list`/`pkg install`),
                               and Real Tiny-C -> Coprocessor 16-bit VM Compiler (`vcc`)!
"""
import argparse
import base64
import collections
import datetime
import hashlib
import hmac
import html
import json
import math
import os
import pathlib
import re
import select
import shlex
import shutil
import socket
import sqlite3
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request
try:
    import fcntl
    import pty
    import resource
    import termios
except ImportError:
    fcntl = pty = resource = termios = None

HDR_FMT = "<4sIIIBBBBH"
HDR_SIZE = 22
TAG_SIZE = 16
MAX_PAYLOAD = 256
INIT_CREDITS = 4

UMX_HELLO = 0x01
UMX_OPEN = 0x02
UMX_DATA = 0x03
UMX_ACK = 0x04
UMX_CLOSE = 0x05
UMX_RST = 0x06
UMX_PING = 0x07
UMX_HELLO_OK = 0x81
UMX_OPEN_OK = 0x82
UMX_PONG = 0x87

UMX_FLAG_UNRELIABLE = 1 << 0
UMX_FLAG_ACK_REQ = 1 << 1

UMX_SVC_AUDIO = 0x05
UMX_SVC_CHAT = 0x06
UMX_SVC_WEB = 0x07
UMX_SVC_TELNET = 0x08

FS_TYPE_TXT = 2
FS_TYPE_UAPP = 4
UAPP_KIND_VM = 1
UAPP_KIND_Z80 = 2
UAPP_KIND_VM_GUI = 3

SCRIPT_DIR = pathlib.Path(__file__).resolve().parent
APPS_DIR = SCRIPT_DIR.parent / "apps"
PACK_UAPP_PY = SCRIPT_DIR / "pack_uapp.py"

DEFAULT_SID = 0x00000001
DEFAULT_KEY = bytes(range(32))

# 7 Radio Presets: 3 instant built-in 3-voice synth stations + 4 live SomaFM streams
STATIONS = [
    (
        "1:UzeNet Synthwave", None,
        [440.0, 0, 523.25, 587.33, 659.25, 0, 587.33, 523.25,
         392.0, 0, 440.0, 523.25, 493.88, 0, 440.0, 392.0],
        [110.0, 110.0, 220.0, 110.0, 87.31, 87.31, 174.61, 87.31,
         98.0, 98.0, 196.0, 98.0, 82.41, 82.41, 164.81, 98.0],
        [220.0, 261.63, 329.63, 261.63, 174.61, 220.0, 261.63, 220.0,
         196.0, 246.94, 293.66, 246.94, 164.81, 207.65, 246.94, 207.65],
    ),
    (
        "2:ChipRadio Retro80s", None,
        [523.25, 659.25, 783.99, 0, 698.46, 659.25, 587.33, 523.25,
         587.33, 0, 440.0, 523.25, 587.33, 659.25, 523.25, 0],
        [130.81, 130.81, 261.63, 130.81, 146.83, 146.83, 293.66, 146.83,
         110.0, 110.0, 220.0, 110.0, 98.0, 98.0, 196.0, 130.81],
        [261.63, 329.63, 392.0, 329.63, 293.66, 349.23, 440.0, 349.23,
         220.0, 261.63, 329.63, 261.63, 196.0, 246.94, 329.63, 246.94],
    ),
    (
        "3:Ambient LateNight", None,
        [293.66, 349.23, 440.0, 523.25, 440.0, 392.0, 349.23, 329.63,
         261.63, 329.63, 392.0, 493.88, 440.0, 392.0, 329.63, 293.66],
        [73.42, 73.42, 146.83, 73.42, 65.41, 65.41, 130.81, 65.41,
         82.41, 82.41, 164.81, 82.41, 73.42, 73.42, 146.83, 82.41],
        [146.83, 220.0, 293.66, 220.0, 130.81, 196.0, 261.63, 196.0,
         164.81, 246.94, 329.63, 246.94, 146.83, 220.0, 293.66, 220.0],
    ),
    ("4:SomaFM GrooveSalad", "https://ice1.somafm.com/groovesalad-64-aac", None, None, None),
    ("5:SomaFM DEF CON",     "https://ice1.somafm.com/defcon-64-aac",      None, None, None),
    ("6:SomaFM Vaporwaves",  "https://ice1.somafm.com/vaporwaves-64-aac",  None, None, None),
    ("7:SomaFM DroneZone",   "https://ice1.somafm.com/dronezone-64-aac",   None, None, None),
]


# =========================================================================
# Genuine Tiny-C -> ESP8266 Coprocessor 16-bit VM Compiler (`vcc`)
# =========================================================================
VM_SYS, VM_LDI8, VM_LDI16 = 0x0, 0x1, 0x2
VM_ADD, VM_SUB, VM_MULQ, VM_DIVQ = 0x3, 0x4, 0x5, 0x6
VM_BIT = 0x7
VM_LD8, VM_LD16, VM_LD32 = 0x8, 0x9, 0xA
VM_ST8, VM_ST16, VM_ST32 = 0xB, 0xC, 0xD
VM_BR, VM_CALL = 0xE, 0xF
BIT_AND, BIT_OR, BIT_XOR, BIT_NOT, BIT_SHL, BIT_SHR, BIT_ASR, BIT_MOV, BIT_CMP = range(9)
BR_EQ, BR_NE, BR_LT, BR_GE, BR_GT, BR_LE, BR_ALWAYS = range(7)


def vm_ins(op, rd, ra, rb):
    return ((op & 0xF) << 12) | ((rd & 0xF) << 8) | ((ra & 0xF) << 4) | (rb & 0xF)


def vm_imm(op, rd, imm8):
    return ((op & 0xF) << 12) | ((rd & 0xF) << 8) | (imm8 & 0xFF)


def make_uapp(kind: int, title: str, code_bytes: bytes, entry_pc: int = 0) -> bytes:
    hdr = bytearray(22)
    hdr[0:4] = b"UAPP"
    hdr[4] = kind
    struct.pack_into("<HH", hdr, 6, entry_pc, len(code_bytes))
    t = title.encode("ascii", "ignore")[:11]
    hdr[10:10 + len(t)] = t
    return bytes(hdr) + code_bytes


class TinyCCompiler:
    """Compiles a real C subset (int vars, + - * / % & | ^ << >>, if/else, while, for, return)
    directly into genuine ESP8266 Coprocessor 16-bit VM bytecode (COPROC_VM_OP_*)."""

    TOK_RE = re.compile(
        r"\s*(?://[^\n]*|/\*.*?\*/|(==|!=|<=|>=|<<|>>|[0-9]+|[A-Za-z_][A-Za-z0-9_]*|[+\-*/%&|^=<>!();{},]))",
        re.S,
    )

    def __init__(self, src: str):
        self.toks = [m.group(1) for m in self.TOK_RE.finditer(src) if m.group(1)]
        self.pos = 0
        self.code: list[int] = []
        self.vars: dict[str, int] = {}  # var -> register 1..9
        self.next_reg = 1

    def peek(self, off=0):
        return self.toks[self.pos + off] if self.pos + off < len(self.toks) else None

    def eat(self, expect=None):
        t = self.peek()
        if expect is not None and t != expect:
            raise ValueError(f"Expected '{expect}', got '{t}'")
        self.pos += 1
        return t

    def emit(self, word: int):
        self.code.append(word & 0xFFFF)

    def emit_load_imm(self, rd: int, val: int):
        if -128 <= val <= 127:
            self.emit(vm_imm(VM_LDI8, rd, val))
        else:
            self.emit(vm_imm(VM_LDI16, rd, 0))
            self.emit(val & 0xFFFF)

    def get_var(self, name: str) -> int:
        if name not in self.vars:
            if self.next_reg > 9:
                raise ValueError("Max 9 local int vars")
            self.vars[name] = self.next_reg
            self.next_reg += 1
        return self.vars[name]

    def compile_program(self) -> bytes:
        # Optional `int main() { ... }` wrapper
        if self.peek() == "int" and self.peek(1) == "main":
            self.eat("int")
            self.eat("main")
            self.eat("(")
            if self.peek() == "void":
                self.eat("void")
            self.eat(")")
            self.parse_block()
        else:
            while self.peek() is not None:
                self.parse_stmt()
        # Default HALT if user didn't return
        self.emit(vm_imm(VM_SYS, 0, 0))
        return struct.pack(f"<{len(self.code)}H", *self.code)

    def parse_block(self):
        self.eat("{")
        while self.peek() is not None and self.peek() != "}":
            self.parse_stmt()
        self.eat("}")

    def parse_stmt(self):
        t = self.peek()
        if t == "{":
            self.parse_block()
        elif t == "int":
            self.eat("int")
            name = self.eat()
            r = self.get_var(name)
            if self.peek() == "=":
                self.eat("=")
                self.parse_expr(r)
            else:
                self.emit_load_imm(r, 0)
            self.eat(";")
        elif t == "return":
            self.eat("return")
            self.parse_expr(10)
            self.emit(vm_ins(VM_ST32, 10, 0, 0))  # store result at data[0..3]
            self.emit(vm_imm(VM_SYS, 0, 0))       # HALT
            self.eat(";")
        elif t == "if":
            self.eat("if")
            self.eat("(")
            inv_cc = self.parse_cond()
            self.eat(")")
            j_false = len(self.code)
            self.emit(vm_imm(VM_BR, inv_cc, 0))
            self.parse_stmt()
            if self.peek() == "else":
                self.eat("else")
                j_end = len(self.code)
                self.emit(vm_imm(VM_BR, BR_ALWAYS, 0))
                self.patch_br(j_false, len(self.code))
                self.parse_stmt()
                self.patch_br(j_end, len(self.code))
            else:
                self.patch_br(j_false, len(self.code))
        elif t == "while":
            self.eat("while")
            loop_top = len(self.code)
            self.eat("(")
            inv_cc = self.parse_cond()
            self.eat(")")
            j_exit = len(self.code)
            self.emit(vm_imm(VM_BR, inv_cc, 0))
            self.parse_stmt()
            self.emit(vm_imm(VM_BR, BR_ALWAYS, (loop_top - (len(self.code) + 1)) & 0xFF))
            self.patch_br(j_exit, len(self.code))
        elif t == "for":
            self.eat("for")
            self.eat("(")
            if self.peek() != ";":
                self.parse_stmt()
            else:
                self.eat(";")
            loop_top = len(self.code)
            j_exit = None
            if self.peek() != ";":
                inv_cc = self.parse_cond()
                j_exit = len(self.code)
                self.emit(vm_imm(VM_BR, inv_cc, 0))
            self.eat(";")
            # Capture step tokens until ')'
            step_toks = []
            depth = 0
            while self.peek() is not None and not (self.peek() == ")" and depth == 0):
                st = self.eat()
                if st == "(":
                    depth += 1
                elif st == ")":
                    depth -= 1
                step_toks.append(st)
            self.eat(")")
            self.parse_stmt()
            if step_toks:
                saved_toks, saved_pos = self.toks, self.pos
                self.toks, self.pos = step_toks + [";"], 0
                self.parse_stmt()
                self.toks, self.pos = saved_toks, saved_pos
            self.emit(vm_imm(VM_BR, BR_ALWAYS, (loop_top - (len(self.code) + 1)) & 0xFF))
            if j_exit is not None:
                self.patch_br(j_exit, len(self.code))
        elif t == ";":
            self.eat(";")
        else:
            name = self.eat()
            r = self.get_var(name)
            self.eat("=")
            self.parse_expr(r)
            self.eat(";")

    def patch_br(self, idx: int, target: int):
        rel = target - (idx + 1)
        if not (-128 <= rel <= 127):
            raise ValueError("Branch out of range")
        self.code[idx] = (self.code[idx] & 0xFF00) | (rel & 0xFF)

    def parse_cond(self) -> int:
        # Evaluates lhs OP rhs and returns the INVERTED branch condition (branch when false)
        self.parse_expr(10)
        op = self.peek()
        if op in ("==", "!=", "<", "<=", ">", ">="):
            self.eat()
            self.parse_expr(11)
            self.emit(vm_ins(VM_BIT, 10, 11, BIT_CMP))
            inv = {"==": BR_NE, "!=": BR_EQ, "<": BR_GE, "<=": BR_GT, ">": BR_LE, ">=": BR_LT}
            return inv[op]
        self.emit(vm_ins(VM_BIT, 10, 0, BIT_CMP))
        return BR_EQ

    def parse_expr(self, dst: int):
        self.parse_bit(dst)

    def parse_bit(self, dst: int):
        self.parse_add(dst)
        while self.peek() in ("&", "|", "^", "<<", ">>"):
            op = self.eat()
            tmp = 12 if dst != 12 else 11
            self.parse_add(tmp)
            sub = {"&": BIT_AND, "|": BIT_OR, "^": BIT_XOR, "<<": BIT_SHL, ">>": BIT_SHR}[op]
            self.emit(vm_ins(VM_BIT, dst, tmp, sub))

    def parse_add(self, dst: int):
        self.parse_mul(dst)
        while self.peek() in ("+", "-"):
            op = self.eat()
            tmp = 12 if dst != 12 else 11
            self.parse_mul(tmp)
            self.emit(vm_ins(VM_ADD if op == "+" else VM_SUB, dst, dst, tmp))

    def parse_mul(self, dst: int):
        self.parse_unary(dst)
        while self.peek() in ("*", "/", "%"):
            op = self.eat()
            tmp = 12 if dst != 12 else 11
            self.parse_unary(tmp)
            if op == "*":
                # Integer mul via Q16.16: (a << 16) * b >> 16 = a * b!
                self.emit_load_imm(14, 16)
                self.emit(vm_ins(VM_BIT, dst, 14, BIT_SHL))
                self.emit(vm_ins(VM_MULQ, dst, dst, tmp))
            elif op == "/":
                # Integer div via Q16.16: ((a << 16) / b) >> 16 = a / b!
                self.emit_load_imm(14, 16)
                self.emit(vm_ins(VM_DIVQ, dst, dst, tmp))
                self.emit(vm_ins(VM_BIT, dst, 14, BIT_ASR))
            else:
                # Modulo: a - (a / b) * b
                self.emit(vm_ins(VM_BIT, 13, dst, BIT_MOV))
                self.emit_load_imm(14, 16)
                self.emit(vm_ins(VM_DIVQ, 13, 13, tmp))
                self.emit(vm_ins(VM_BIT, 13, 14, BIT_ASR))
                self.emit(vm_ins(VM_BIT, 13, 14, BIT_SHL))
                self.emit(vm_ins(VM_MULQ, 13, 13, tmp))
                self.emit(vm_ins(VM_SUB, dst, dst, 13))

    def parse_unary(self, dst: int):
        if self.peek() == "-":
            self.eat("-")
            self.parse_primary(dst)
            self.emit(vm_ins(VM_SUB, dst, 0, dst))
        else:
            self.parse_primary(dst)

    def parse_primary(self, dst: int):
        t = self.peek()
        if t == "(":
            self.eat("(")
            self.parse_expr(dst)
            self.eat(")")
        elif t is not None and t.isdigit():
            self.eat()
            self.emit_load_imm(dst, int(t))
        elif t is not None and (t[0].isalpha() or t[0] == "_"):
            name = self.eat()
            r = self.get_var(name)
            if r != dst:
                self.emit(vm_ins(VM_BIT, dst, r, BIT_MOV))
        else:
            raise ValueError(f"Unexpected token '{t}'")


def compile_vmcc_to_uapp(src: str, out_name: str) -> bytes:
    """Compile full C source via vmcc + pack_uapp.py into a UNOS .UAP binary."""
    if not PACK_UAPP_PY.is_file():
        raise RuntimeError("pack_uapp.py not found")
    title = pathlib.Path(out_name).stem.upper()[:10]
    with tempfile.TemporaryDirectory(prefix="unos-vcc-") as td:
        src_p = pathlib.Path(td) / "prog.c"
        out_p = pathlib.Path(td) / "prog.uap"
        src_p.write_text(src, encoding="utf-8")
        res = subprocess.run(
            [sys.executable, str(PACK_UAPP_PY), str(src_p), "-o", str(out_p), "--title", title],
            capture_output=True, text=True, timeout=15,
        )
        if res.returncode != 0:
            err = (res.stderr or res.stdout or "vmcc failed").strip().splitlines()[-1]
            raise ValueError(err[:48])
        return out_p.read_bytes()


def compile_tiny_c_to_uapp(src: str, out_name: str) -> bytes:
    """Compile C source to UNOS .UAP: uses full vmcc when C features/headers are used,
    falling back to TinyCCompiler for compact return-value scripts."""
    needs_vmcc = any(tok in src for tok in (
        "#include", "__fb_draw", "__yield", "struct ", "char ", "short ", "unsigned ", "void ", "[", "*"
    ))
    if needs_vmcc and PACK_UAPP_PY.is_file():
        return compile_vmcc_to_uapp(src, out_name)
    try:
        cc = TinyCCompiler(src)
        bytecode = cc.compile_program()
        return make_uapp(UAPP_KIND_VM, out_name, bytecode, entry_pc=0)
    except Exception:
        if PACK_UAPP_PY.is_file():
            return compile_vmcc_to_uapp(src, out_name)
        raise


def _load_sokoban_assets() -> tuple[bytes, bytes]:
    c_path = APPS_DIR / "sokoban.c"
    uap_path = APPS_DIR / "SOKOBAN.UAP"
    src_bytes = c_path.read_bytes() if c_path.is_file() else b"// sokoban.c missing\n"
    if uap_path.is_file():
        uap_bytes = uap_path.read_bytes()
    elif c_path.is_file() and PACK_UAPP_PY.is_file():
        uap_bytes = compile_vmcc_to_uapp(src_bytes.decode("utf-8", "ignore"), "SOKOBAN.UAP")
    else:
        uap_bytes = b""
    return src_bytes, uap_bytes


# =========================================================================
# UzeNet Package Repository (`pkg list` / `pkg install <name>`)
# =========================================================================
def build_package_repo() -> dict[str, tuple[str, list[tuple[str, int, bytes]]]]:
    fib_c = (
        "// Fibonacci in Tiny-C\n"
        "int main() {\n"
        "  int a = 0; int b = 1;\n"
        "  int i = 0;\n"
        "  while (i < 12) {\n"
        "    int t = a + b;\n"
        "    a = b; b = t;\n"
        "    i = i + 1;\n"
        "  }\n"
        "  return a;\n"
        "}\n"
    )
    prime_c = (
        "// Count primes <= 50\n"
        "int main() {\n"
        "  int cnt = 0; int n = 2;\n"
        "  while (n <= 50) {\n"
        "    int d = 2; int ok = 1;\n"
        "    while (d * d <= n) {\n"
        "      if (n % d == 0) { ok = 0; }\n"
        "      d = d + 1;\n"
        "    }\n"
        "    if (ok == 1) { cnt = cnt + 1; }\n"
        "    n = n + 1;\n"
        "  }\n"
        "  return cnt;\n"
        "}\n"
    )
    fact_asm = (
        "; 7! = 5040 in VM ASM\n"
        "LDI r1, 1\n"
        "LDI r2, 7\n"
        "LDI r5, 1\n"
        "LDI r6, 16\n"
        "loop:\n"
        "SHL r1, r6\n"
        "MULQ r1, r1, r2\n"
        "SUB r2, r2, r5\n"
        "BNE loop\n"
        "ST32 r1, r0, 0\n"
        "HALT\n"
    )
    # Genuine Z80 machine code: sum 1..100 = 5050 stored LE16 at 0x0100, HALT
    z80_sum = bytes([
        0x21, 0x00, 0x00,  # LD HL, 0
        0x01, 0x64, 0x00,  # LD BC, 100
        0x09,              # loop: ADD HL, BC
        0x0B,              # DEC BC
        0x78,              # LD A, B
        0xB1,              # OR C
        0x20, 0xFA,        # JR NZ, loop (-6)
        0x22, 0x00, 0x01,  # LD (0100h), HL
        0x76,              # HALT
    ])
    vm_isa_txt = (
        "UNOS Coprocessor VM & Z80\n"
        "=========================\n"
        "CLI Tools:\n"
        "  sokoban | run S:/SOKOBAN.UAP\n"
        "  s: / h: (Shared / User FS)\n"
        "  login <user> <pass>\n"
        "  put <file> | get <file>\n"
        "  vmasm DEMO.ASM DEMO.UAP\n"
        "  vcc HELLO.C HELLO.UAP\n"
        "  fs resize 512\n"
        "VM Ops: LDI ADD SUB MULQ\n"
        "  DIVQ AND OR XOR SHL SHR\n"
        "  CMP LD8/16/32 ST8/16/32\n"
        "  BEQ BNE BLT BGE JMP HALT\n"
        "  SYS 0x02 (__fb_draw GUI!)\n"
    )
    sok_c, sok_uap = _load_sokoban_assets()
    t80_c = (APPS_DIR / "term80_demo.c").read_bytes() if (APPS_DIR / "term80_demo.c").is_file() else b""
    t80_uap = (APPS_DIR / "TERM80.UAP").read_bytes() if (APPS_DIR / "TERM80.UAP").is_file() else b""
    repo = {
        "sokoban": (
            "C Sokoban VM GUI (vmcc)",
            ([("SOKOBAN.UAP", FS_TYPE_UAPP, sok_uap)] if sok_uap else [])
            + [("SOKOBAN.C", FS_TYPE_TXT, sok_c)],
        ),
        "term80": (
            "C 80-Col Split-Screen App",
            ([("TERM80.UAP", FS_TYPE_UAPP, t80_uap)] if t80_uap else [])
            + ([("TERM80.C", FS_TYPE_TXT, t80_c)] if t80_c else []),
        ),
        "vcc": (
            "C->VM compiler + FIB.C",
            [
                ("FIB.C", FS_TYPE_TXT, fib_c.encode("ascii")),
                ("PRIME.C", FS_TYPE_TXT, prime_c.encode("ascii")),
                ("FIB.UAP", FS_TYPE_UAPP, compile_tiny_c_to_uapp(fib_c, "FIB.UAP")),
            ],
        ),
        "vmasm": (
            "VM ASM examples + FACT.ASM",
            [
                ("FACT.ASM", FS_TYPE_TXT, fact_asm.encode("ascii")),
            ],
        ),
        "sieve": (
            "Prime count VM binary",
            [
                ("SIEVE.UAP", FS_TYPE_UAPP, compile_tiny_c_to_uapp(prime_c, "SIEVE.UAP")),
            ],
        ),
        "z80sum": (
            "Z80 sum(1..100)=5050 .UAP",
            [
                ("Z80SUM.UAP", FS_TYPE_UAPP, make_uapp(UAPP_KIND_Z80, "Z80SUM.UAP", z80_sum)),
            ],
        ),
        "docs": (
            "VM/Z80 ISA Reference TXT",
            [
                ("VM_ISA.TXT", FS_TYPE_TXT, vm_isa_txt.encode("ascii")),
            ],
        ),
    }
    return repo


PKG_REPO = build_package_repo()


# =========================================================================
# Registered-User Auth + Per-User Server FS (H:/) & Guest Shared Drive (S:/)
# =========================================================================
def _verify_scrypt_password(password: str, stored: str) -> bool:
    """Compatible with uzenet-api/account_store.py verify_password()."""
    if len(password) > 128:
        return False
    try:
        alg, n_s, r_s, p_s, salt_b64, exp_b64 = stored.split("$", 5)
        if alg != "scrypt":
            return False
        def _unb64(t: str) -> bytes:
            return base64.urlsafe_b64decode(t + "=" * (-len(t) % 4))
        expected = _unb64(exp_b64)
        actual = hashlib.scrypt(
            password.encode("utf-8"),
            salt=_unb64(salt_b64),
            n=int(n_s), r=int(r_s), p=int(p_s),
            maxmem=256 * 1024 * 1024,
            dklen=len(expected),
        )
        return hmac.compare_digest(actual, expected)
    except Exception:
        return False


class AuthBackend:
    """Authenticates registered UzeNet users against uzenet-api accounts.db
    and/or optional JSON / CLI dev user tables."""

    USER_RE = re.compile(r"^[A-Za-z0-9_-]{3,16}$")

    def __init__(self, accounts_db: str | None = None, users_json: str | None = None,
                 dev_users: list[str] | None = None):
        env_db = os.environ.get("UZENET_ACCOUNTS_DB")
        default_db = "/var/lib/uzenet/accounts.db"
        self.accounts_db = accounts_db or env_db or (default_db if os.path.isfile(default_db) else None)
        self.local_users: dict[str, str] = {}
        if users_json and os.path.isfile(users_json):
            try:
                data = json.loads(pathlib.Path(users_json).read_text(encoding="utf-8"))
                if isinstance(data, dict):
                    for k, v in data.items():
                        self.local_users[k.strip().lower()] = str(v)
            except Exception:
                pass
        for item in (dev_users or []):
            if ":" in item:
                u, p = item.split(":", 1)
                self.local_users[u.strip().lower()] = p

    def authenticate(self, username: str, password: str) -> str | None:
        uname = username.strip()
        if not self.USER_RE.match(uname) or not password:
            return None
        # 1. Check uzenet-api SQLite accounts DB (real registered UzeNet accounts)
        if self.accounts_db and os.path.isfile(self.accounts_db):
            try:
                con = sqlite3.connect(self.accounts_db, timeout=2.0)
                try:
                    row = con.execute(
                        "SELECT display_name, password_hash FROM users "
                        "WHERE lower(display_name)=lower(?) AND status='active'",
                        (uname,),
                    ).fetchone()
                    if row and _verify_scrypt_password(password, row[1]):
                        return str(row[0])
                finally:
                    con.close()
            except Exception:
                pass
        # 2. Check optional JSON / dev users
        stored = self.local_users.get(uname.lower())
        if stored is not None:
            if stored.startswith("scrypt$"):
                if _verify_scrypt_password(password, stored):
                    return uname.lower()
            elif hmac.compare_digest(stored, password):
                return uname.lower()
        return None


class NetFsManager:
    """Manages persistent Server-Side Filesystems:
      - S:/  Shared Drive (read-only for Guests & Registered Users)
      - H:/  Per-User Home Drive (read/write for Registered Users only, 512 KiB quota)
    """

    USER_QUOTA_BYTES = 512 * 1024
    MAX_FILE_BYTES = 4096

    def __init__(self, root_dir: pathlib.Path, auth: AuthBackend):
        self.root = root_dir.resolve()
        self.shared_dir = self.root / "shared"
        self.users_dir = self.root / "users"
        self.auth = auth
        self.lock = threading.RLock()
        self.shared_dir.mkdir(parents=True, exist_ok=True)
        self.users_dir.mkdir(parents=True, exist_ok=True)
        self._seed_shared()

    def _seed_shared(self):
        readme = (
            "== UzeNet Shared Drive (S:/) ==\n"
            "Read-only for Guests & Users.\n"
            "\n"
            "Try:\n"
            "  sokoban        Play C Sokoban\n"
            "  s: / ls        Browse S:/\n"
            "  cat README.TXT View docs\n"
            "  get SOKOBAN.UAP Copy to U:/\n"
            "\n"
            "Registered UzeNet Users:\n"
            "  login <user> <pass>\n"
            "  h:             Personal R/W\n"
            "  write NOTE.TXT Hello!\n"
            "  put FILE.C     Upload U->H\n"
        ).encode("ascii")
        (self.shared_dir / "README.TXT").write_bytes(readme)
        for _pkg, (_desc, files) in PKG_REPO.items():
            for fname, _ftype, data in files:
                if data:
                    (self.shared_dir / fname).write_bytes(data)

    def user_root(self, username: str) -> pathlib.Path:
        safe = re.sub(r"[^A-Za-z0-9_-]", "_", username.lower())
        p = (self.users_dir / safe).resolve()
        if self.users_dir.resolve() not in p.parents:
            raise ValueError("Invalid user dir")
        if not p.exists():
            p.mkdir(parents=True, exist_ok=True)
            welcome = (
                f"Welcome {username}!\n"
                "This is your personal H:/ drive.\n"
                "512 KB persistent server storage.\n"
                "Commands: ls cat write append\n"
                "mkdir rm cp mv put get quota\n"
            ).encode("ascii")
            (p / "WELCOME.TXT").write_bytes(welcome)
        return p

    def dir_usage(self, root: pathlib.Path) -> tuple[int, int]:
        total = 0
        count = 0
        for p in root.rglob("*"):
            if p.is_file():
                count += 1
                try:
                    total += p.stat().st_size
                except OSError:
                    pass
        return total, count

    def resolve_path(self, user: str | None, cur_drive: str, cur_subdir: str,
                     raw_path: str | None) -> tuple[str, pathlib.Path, pathlib.Path, str]:
        """Returns (drive 'S'|'H', drive_root, resolved_path, display_rel)."""
        p = (raw_path or "").strip().replace("\\", "/")
        drive = cur_drive
        sub = cur_subdir
        if len(p) >= 2 and p[1] == ":" and p[0].upper() in ("S", "H"):
            drive = p[0].upper()
            p = p[2:]
            sub = ""
        if p.startswith("/"):
            sub = ""
            p = p.lstrip("/")

        if drive == "H":
            if not user:
                raise PermissionError("403 Guest: S:/ RO (login user pass)")
            base = self.user_root(user)
        else:
            drive = "S"
            base = self.shared_dir

        # Normalize relative segments safely inside base
        parts: list[str] = [x for x in sub.split("/") if x and x != "."]
        for seg in p.split("/"):
            if not seg or seg == ".":
                continue
            if seg == "..":
                if parts:
                    parts.pop()
                continue
            if not re.match(r"^[A-Za-z0-9_.\-]{1,32}$", seg):
                raise ValueError(f"Bad name: {seg[:14]}")
            parts.append(seg)

        target = (base.joinpath(*parts)).resolve()
        if target != base and base not in target.parents:
            raise PermissionError("Path escape denied")
        # Case-insensitive lookup fallback if exact file doesn't exist
        if not target.exists() and parts:
            cur = base
            matched = []
            for seg in parts:
                cand = cur / seg
                if cand.exists():
                    cur = cand
                    matched.append(seg)
                elif cur.is_dir():
                    hits = [c for c in cur.iterdir() if c.name.lower() == seg.lower()]
                    if hits:
                        cur = hits[0]
                        matched.append(cur.name)
                    else:
                        cur = cand
                        matched.append(seg)
                else:
                    cur = cand
                    matched.append(seg)
            target = cur.resolve()
            if target != base and base not in target.parents:
                raise PermissionError("Path escape denied")
            parts = matched

        rel = "/".join(parts)
        return drive, base, target, rel

    def check_write_allowed(self, user: str | None, drive: str):
        if not user:
            raise PermissionError("403 Guest: read-only S:/")
        if drive != "H":
            raise PermissionError("403 S:/ Shared Drive is RO")

    def write_bytes(self, user: str | None, drive: str, target: pathlib.Path,
                    data: bytes, append: bool = False):
        with self.lock:
            self.check_write_allowed(user, drive)
            base = self.user_root(user)
            if target != base and base not in target.parents:
                raise PermissionError("Path escape denied")
            if target.is_dir():
                raise ValueError("Target is a directory")
            existing = target.read_bytes() if (append and target.is_file()) else b""
            new_data = existing + data
            if len(new_data) > self.MAX_FILE_BYTES:
                raise ValueError(f"File > {self.MAX_FILE_BYTES}B limit")
            used, _ = self.dir_usage(base)
            old_sz = target.stat().st_size if target.is_file() else 0
            if (used - old_sz + len(new_data)) > self.USER_QUOTA_BYTES:
                raise ValueError("Quota exceeded (512KB)")
            target.parent.mkdir(parents=True, exist_ok=True)
            tmp = target.with_suffix(target.suffix + ".tmp")
            tmp.write_bytes(new_data)
            tmp.replace(target)


NETFS: NetFsManager | None = None


# =========================================================================
# Retro Web / Gopher Fetcher & Floyd-Steinberg 2bpp Image Generator
# =========================================================================
_WEB_CACHE: dict[str, tuple[float, str, list[str]]] = {}


def _wrap_lines(text: str, width: int = 28, max_lines: int = 48) -> list[str]:
    out = []
    for raw in text.splitlines():
        raw = raw.strip()
        if not raw:
            if out and out[-1] != "":
                out.append("")
            continue
        while len(raw) > width and len(out) < max_lines:
            cut = raw.rfind(" ", 0, width + 1)
            if cut < 8:
                cut = width
            out.append(raw[:cut].rstrip())
            raw = raw[cut:].lstrip()
        if raw and len(out) < max_lines:
            out.append(raw[:width])
        if len(out) >= max_lines:
            break
    return out


def fetch_retro_page(url_in: str, online_users: int) -> tuple[str, list[str]]:
    key = url_in.strip().lower() or "home"
    if key == "home":
        lines = [
            "== UzeNet Workstation 2 ==",
            f"Online Users: {online_users}",
            f"Server UTC: {datetime.datetime.utcnow().strftime('%H:%M')}",
            "",
            "[Radio 1-7] Synth + SomaFM",
            "[Chat] Live UMX1 Lobby",
            "[Pkg] vcc vmasm sieve docs",
            "[Web] Try News / Wx / Goph",
            "or type example.com!",
            "",
            "CLI: pkg list | fs resize",
            "CLI: vmasm / vcc / run",
        ]
        return "UzeNet Portal", lines

    now = time.monotonic()
    cached = _WEB_CACHE.get(key)
    if cached and now - cached[0] < 300.0:
        return cached[1], cached[2]

    title = key[:20]
    lines: list[str] = []
    try:
        if key == "news":
            title = "Hacker News Top"
            req = urllib.request.Request(
                "https://news.ycombinator.com/rss",
                headers={"User-Agent": "UNOS-Workstation/2.0"},
            )
            with urllib.request.urlopen(req, timeout=4.0) as r:
                xml = r.read(32768).decode("utf-8", "ignore")
            items = re.findall(r"<item>.*?<title>(.*?)</title>", xml, re.S)[:10]
            lines = ["== Hacker News Live =="]
            for i, it in enumerate(items, 1):
                clean = html.unescape(re.sub(r"<[^>]+>", "", it)).strip()
                lines.extend(_wrap_lines(f"{i}. {clean}", 28, 3))
        elif key in ("wx", "weather"):
            title = "Live Weather"
            req = urllib.request.Request(
                "https://wttr.in/?format=%l:+%C+%t+Wind:%w+Hum:%h",
                headers={"User-Agent": "curl/8.0"},
            )
            with urllib.request.urlopen(req, timeout=4.0) as r:
                txt = r.read(512).decode("utf-8", "ignore").strip()
            lines = ["== UzeNet Weather =="] + _wrap_lines(txt, 28, 12)
        elif key in ("goph", "gopher"):
            title = "Floodgap Gopher"
            s = socket.create_connection(("gopher.floodgap.com", 70), timeout=4.0)
            s.sendall(b"\r\n")
            raw = b""
            while len(raw) < 4096:
                ch = s.recv(1024)
                if not ch:
                    break
                raw += ch
            s.close()
            lines = ["== gopher.floodgap.com =="]
            for gl in raw.decode("ascii", "ignore").splitlines()[:24]:
                if not gl or gl == ".":
                    continue
                t = gl[0]
                disp = gl[1:].split("\t")[0].strip()
                if disp:
                    pfx = "[+] " if t in ("0", "1") else ""
                    lines.append((pfx + disp)[:28])
        else:
            target = url_in.strip()
            if not target.startswith(("http://", "https://")):
                target = "https://" + target
            req = urllib.request.Request(target, headers={"User-Agent": "UNOS-Workstation/2.0"})
            with urllib.request.urlopen(req, timeout=4.0) as r:
                body = r.read(32768).decode("utf-8", "ignore")
            m = re.search(r"<title[^>]*>(.*?)</title>", body, re.I | re.S)
            if m:
                title = html.unescape(m.group(1)).strip()[:20]
            body = re.sub(r"<(script|style)[^>]*>.*?</\1>", " ", body, flags=re.I | re.S)
            body = re.sub(r"<(br|p|div|li|h[1-6]|tr)[^>]*>", "\n", body, flags=re.I)
            body = html.unescape(re.sub(r"<[^>]+>", " ", body))
            lines = _wrap_lines(body, 28, 42) or ["(Empty page)"]
    except Exception as exc:
        lines = [f"== {title} ==", "Offline / fetch error:", str(exc)[:28]]
    _WEB_CACHE[key] = (now, title, lines)
    return title, lines


_BAYER4 = (
    (0, 8, 2, 10),
    (12, 4, 14, 6),
    (3, 11, 1, 9),
    (15, 7, 13, 5),
)


_PAL_LUMA = (0, 3, 2, 1)  # UNOS 4-color workspace luminance order: 0=Black < 3=Blue < 2=Tan < 1=White


def _pack_bayer_2bpp(grid: list[list[float]]) -> list[bytes]:
    """Pack a 96x56 [0.0..3.0] luminance grid into 56 x 24B 2bpp rows using 4x4 Bayer dithering."""
    H = len(grid)
    W = len(grid[0]) if H else 0
    rows = []
    for y in range(H):
        packed = bytearray(24)
        brow = _BAYER4[y & 3]
        for x in range(W):
            v = max(0.0, min(3.0, grid[y][x]))
            base = int(v)
            frac = v - base
            q = (base + 1) if (base < 3 and frac > (brow[x & 3] + 0.5) / 16.0) else base
            q = _PAL_LUMA[0 if q < 0 else (3 if q > 3 else q)]
            packed[x >> 2] |= (q << (6 - ((x & 3) << 1)))
        rows.append(bytes(packed))
    return rows


def generate_dithered_net_image(spec: str = "", user: str | None = None) -> list[bytes]:
    """Generate a crisp 96x56 2bpp wallpaper or image (56 x 24B rows).
    Supports presets: sunset, retro, city, space, uzenet (default),
    plus optional local H:/ / S:/ or http(s):// image files when Pillow is available."""
    W, H = 96, 56
    key = (spec or "").strip().lower()

    if key.startswith(("http://", "https://", "h:/", "s:/")):
        try:
            from PIL import Image  # type: ignore
            import io
            raw = None
            if key.startswith(("http://", "https://")):
                req = urllib.request.Request(spec.strip(), headers={"User-Agent": "UNOS-Workstation/2.1"})
                with urllib.request.urlopen(req, timeout=4.0) as r:
                    raw = r.read(262144)
            elif NETFS is not None:
                _d, _b, tgt, _r = NETFS.resolve_path(user, key[0].upper(), "", spec.strip()[2:])
                if tgt.is_file():
                    raw = tgt.read_bytes()
            if raw:
                im = Image.open(io.BytesIO(raw)).convert("L").resize((W, H))
                px = im.load()
                grid = [[(px[x, y] / 255.0) * 3.0 for x in range(W)] for y in range(H)]
                return _pack_bayer_2bpp(grid)
        except Exception:
            key = "sunset"

    buf = [[0.0] * W for _ in range(H)]
    if key in ("sunset", "vapor", "synth"):
        hy = 33
        for y in range(H):
            for x in range(W):
                if y < hy:
                    dx = (x - 48.0) / 17.0
                    dy = (y - 25.0) / 17.0
                    if dx * dx + dy * dy <= 1.0:
                        stripe = (y > 19) and ((y % 4) == 0)
                        buf[y][x] = 0.25 if stripe else (2.95 - (y - 8) * 0.04)
                    else:
                        star = (y < 18) and (((x * 37 + y * 73) & 63) == 7)
                        buf[y][x] = 2.9 if star else (0.15 + (y / float(hy)) * 1.45)
                else:
                    z = (y - hy + 2.0) / 24.0
                    gx = abs(((x - 48.0) / (z * 14.0 + 0.35)) % 1.0)
                    gy = abs((1.0 / (z + 0.12)) % 1.0)
                    on_grid = (gx < 0.12 or gx > 0.88) or (gy < 0.14)
                    buf[y][x] = 2.75 if on_grid else (0.25 + 0.35 * z)
        return _pack_bayer_2bpp(buf)

    if key in ("city", "cyber", "night"):
        heights = [18, 28, 22, 36, 30, 16, 40, 26, 34, 20, 32, 24]
        for y in range(H):
            for x in range(W):
                col = min(len(heights) - 1, x // 8)
                top = H - heights[col]
                if y >= top:
                    bx, by = x % 8, y - top
                    lit = (bx in (2, 5)) and (by >= 3) and ((by % 4) == 1) and (((col * 17 + by * 13 + bx) & 3) != 0)
                    buf[y][x] = 2.9 if lit else (0.25 if (col & 1) else 0.55)
                else:
                    mx, my = (x - 74.0) / 7.0, (y - 12.0) / 7.0
                    if mx * mx + my * my <= 1.0:
                        buf[y][x] = 2.95
                    else:
                        star = (((x * 59 + y * 97) & 63) == 9)
                        buf[y][x] = 2.8 if star else (0.15 + (y / float(H)) * 1.1)
        return _pack_bayer_2bpp(buf)

    if key in ("space", "saturn", "cosmos"):
        for y in range(H):
            for x in range(W):
                dx = (x - 48.0) / 14.0
                dy = (y - 28.0) / 14.0
                rx = (x - 48.0) * 0.88 + (y - 28.0) * 0.45
                ry = -(x - 48.0) * 0.45 + (y - 28.0) * 0.88
                ring = (1.15 <= math.hypot(rx / 26.0, ry / 6.5) <= 1.65)
                r2 = dx * dx + dy * dy
                if ring and ry > 0:
                    buf[y][x] = 2.7
                elif r2 <= 1.0:
                    nz = math.sqrt(max(0.0, 1.0 - r2))
                    lit = max(0.0, -0.4 * dx - 0.5 * dy + 0.75 * nz)
                    band = 0.2 * math.sin(dy * 9.0)
                    buf[y][x] = max(0.2, min(3.0, (0.35 + 0.65 * lit + band) * 2.8))
                elif ring:
                    buf[y][x] = 2.1
                else:
                    star = (((x * 43 + y * 89) & 63) == 5)
                    buf[y][x] = 2.95 if star else 0.12
        return _pack_bayer_2bpp(buf)

    if key in ("retro", "mountain", "peaks"):
        hy = 34
        for y in range(H):
            for x in range(W):
                m1 = hy - int(18.0 * max(0.0, 1.0 - abs(x - 28.0) / 24.0))
                m2 = hy - int(23.0 * max(0.0, 1.0 - abs(x - 62.0) / 28.0))
                ridge = min(m1, m2)
                if y < ridge:
                    buf[y][x] = 0.4 + (y / float(hy)) * 2.1
                elif y < hy:
                    snow = (y - ridge) < 5
                    buf[y][x] = 2.85 if snow else (1.55 if x < 62 else 0.75)
                else:
                    rip = 0.35 * math.sin((y - hy) * 1.4 + x * 0.25)
                    buf[y][x] = max(0.15, min(2.8, 1.15 + rip - (y - hy) * 0.03))
        return _pack_bayer_2bpp(buf)

    for y in range(H):
        for x in range(W):
            dx = (x - 48.0) / 22.0
            dy = (y - 28.0) / 22.0
            r2 = dx * dx + dy * dy
            if r2 <= 1.0:
                nz = math.sqrt(max(0.0, 1.0 - r2))
                lit = max(0.0, -0.45 * dx - 0.50 * dy + 0.75 * nz)
                lon = math.atan2(dx, nz)
                lat = math.asin(max(-1.0, min(1.0, dy)))
                grid = (abs(math.sin(lon * 4.0)) < 0.08) or (abs(math.sin(lat * 4.0)) < 0.08)
                land = (math.sin(lon * 3.0 + 0.7) * math.cos(lat * 2.5)) > 0.15
                v = 0.25 + 0.65 * lit + (0.18 if land else -0.10)
                if grid:
                    v = 0.95
                buf[y][x] = max(0.0, min(3.0, v * 3.0))
            else:
                star = ((x * 53 + y * 97) & 63) == 11
                buf[y][x] = 2.8 if star else max(0.0, 0.55 - 0.25 * r2)
    return _pack_bayer_2bpp(buf)


# =========================================================================
# Shared Multi-User Chat & NTP Clock Hub
# =========================================================================
class SharedChatHub:
    def __init__(self):
        self.lock = threading.Lock()
        self.clients: dict[int, tuple[str, callable]] = {}
        self.history: collections.deque[str] = collections.deque(maxlen=12)
        self.next_id = 1
        self.history.append("= UzeNet UNOS 2.0 Lobby =")
        self.history.append("Type a msg + press Enter!")

    def register(self, send_fn) -> tuple[int, str]:
        with self.lock:
            cid = self.next_id
            self.next_id += 1
            nick = f"Uze{cid}"
            self.clients[cid] = (nick, send_fn)
            return cid, nick

    def unregister(self, cid: int):
        with self.lock:
            self.clients.pop(cid, None)

    def online_count(self) -> int:
        with self.lock:
            return max(1, len(self.clients))

    def time_packet(self) -> bytes:
        now = datetime.datetime.now()
        return bytes([ord("T"), now.hour, now.minute, now.second, min(255, self.online_count())])

    def post(self, cid: int, msg: str):
        msg = msg.strip()[:22]
        if not msg:
            return
        with self.lock:
            nick = self.clients.get(cid, ("Uze", None))[0]
            line = f"<{nick}> {msg}"[:30]
            self.history.append(line)
            targets = list(self.clients.values())
        pkt = b"M" + line.encode("ascii", "ignore")
        for _, fn in targets:
            try:
                fn(pkt)
            except Exception:
                pass


CHAT_HUB = SharedChatHub()


# =========================================================================
# ADPCM Encoder & Radio Program Source (Synth + Background FFmpeg SomaFM)
# =========================================================================
def ur_mac(key: bytes, domain: int, body: bytes) -> bytes:
    return hmac.new(key, bytes([domain]) + body, hashlib.sha256).digest()[:16]


def encode_ur_adpcm_packet(samples: list[int], bits: int = 2,
                           init_accum: int = 128, init_slope: int = 12) -> tuple[bytes, int, int]:
    count = len(samples)
    levels = 1 << bits
    half = levels >> 1
    accum = max(0, min(255, init_accum))
    slope = max(2, min(127, init_slope))
    hdr = bytes([ord("A"), count, bits, accum, slope])
    last_sign = sign_run = quiet_count = packed = bit_pos = 0
    out = bytearray(hdr)
    for target in samples:
        best_code, best_acc, best_err = 0, accum, 9999
        for code in range(levels):
            pos = (code & half) != 0
            mag = (2 * code + 1 - levels) if pos else (levels - 1 - 2 * code)
            delta = max(1, (mag * slope + half) >> bits)
            cand = max(0, min(255, accum + delta if pos else accum - delta))
            err = abs(target - cand)
            if err < best_err:
                best_err, best_code, best_acc = err, code, cand
        accum = best_acc
        packed |= (best_code << bit_pos)
        bit_pos += bits
        while bit_pos >= 8:
            out.append(packed & 0xFF)
            packed >>= 8
            bit_pos -= 8
        sign = 1 if (best_code & half) else 0
        if sign_run and sign == last_sign:
            sign_run += 1
        else:
            last_sign, sign_run = sign, 1
        quiet_count += 1
        if quiet_count >= 4:
            quiet_count = sign_run = 0
            if slope > 2:
                slope -= 1
        if sign_run >= 2:
            sign_run = quiet_count = 0
            if slope < 127:
                slope += 1
    if bit_pos > 0:
        out.append(packed & 0xFF)
    return bytes(out), accum, slope


class RadioProgramSource:
    """Per-session PCM synth OR non-blocking ffmpeg internet radio transcoder."""

    def __init__(self, input_src=None, bits=2, pkt_samples=116):
        self.override_input = input_src
        self.bits = bits
        self.pkt_samples = pkt_samples
        self.station_idx = 0
        self.rate_div = 2
        self.sample_idx = 0
        self.ph_lead = self.ph_bass = self.ph_arp = 0.0
        self.accum = 128
        self.slope = 14
        self.pkts_sent = 0
        self.rate_adj = 0.96
        self.ff_proc = None
        self.ff_url = None
        self.ff_rate = None
        self.pcm_q = bytearray()
        self.pcm_lock = threading.Lock()
        self.ff_stop = threading.Event()

    def cur_bits_and_samples(self) -> tuple[int, int]:
        if self.rate_div == 1:
            return 1, 176
        return self.bits, min(self.pkt_samples, (29 * 8) // self.bits)

    def _active_url(self) -> str | None:
        if self.override_input:
            return self.override_input
        return STATIONS[self.station_idx % len(STATIONS)][1]

    def label(self) -> str:
        if self.override_input:
            return f"Stream: {self.override_input[-12:]}"
        return STATIONS[self.station_idx % len(STATIONS)][0]

    def _ff_reader_loop(self, proc, stop_ev: threading.Event):
        try:
            while not stop_ev.is_set() and proc.stdout:
                data = proc.stdout.read(512)
                if not data:
                    break
                with self.pcm_lock:
                    self.pcm_q.extend(data)
                    if len(self.pcm_q) > 24000:
                        del self.pcm_q[:len(self.pcm_q) - 16000]
        except Exception:
            pass

    def _ensure_ffmpeg(self, url: str, rate_hz: int):
        if self.ff_proc is not None and self.ff_url == url and self.ff_rate == rate_hz and self.ff_proc.poll() is None:
            return
        self.close()
        self.ff_stop = threading.Event()
        self.ff_url = url
        self.ff_rate = rate_hz
        with self.pcm_lock:
            self.pcm_q.clear()
        cmd = ["ffmpeg", "-loglevel", "error", "-reconnect", "1", "-reconnect_streamed", "1",
               "-i", url, "-f", "u8", "-ac", "1", "-ar", str(rate_hz), "pipe:1"]
        try:
            self.ff_proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
            threading.Thread(target=self._ff_reader_loop, args=(self.ff_proc, self.ff_stop), daemon=True).start()
        except Exception:
            self.ff_proc = None

    def next_pcm(self, n: int) -> list[int]:
        rate_hz = 7867 if self.rate_div == 2 else 15734
        url = self._active_url()
        if url:
            self._ensure_ffmpeg(url, rate_hz)
            with self.pcm_lock:
                if len(self.pcm_q) >= n:
                    chunk = bytes(self.pcm_q[:n])
                    del self.pcm_q[:n]
                    return list(chunk)
        else:
            if self.ff_proc is not None:
                self.close()

        # Instant built-in 3-voice synth (or seamless fill while SomaFM connects)
        st = STATIONS[self.station_idx % 3]
        _, _, lead_seq, bass_seq, arp_seq = st
        out = []
        two_pi = 2.0 * math.pi
        inv_sr = 1.0 / float(rate_hz)
        for _ in range(n):
            t = self.sample_idx * inv_sr
            self.sample_idx += 1
            step_f = t * 4.0
            step = int(step_f) & 15
            frac = step_f - int(step_f)
            f_lead, f_bass, f_arp = lead_seq[step], bass_seq[step], arp_seq[step]
            env_lead = min(1.0, frac * 14.0) * math.exp(-frac * 3.2) if f_lead > 0 else 0.0
            env_bass = min(1.0, frac * 20.0) * math.exp(-frac * 2.2)
            env_arp = min(1.0, frac * 18.0) * (0.45 + 0.55 * math.exp(-frac * 4.0))
            if f_lead > 0:
                self.ph_lead = (self.ph_lead + two_pi * f_lead * inv_sr) % two_pi
            self.ph_bass = (self.ph_bass + two_pi * f_bass * inv_sr) % two_pi
            self.ph_arp = (self.ph_arp + two_pi * f_arp * inv_sr) % two_pi
            w_lead = (0.75 * math.sin(self.ph_lead) + 0.25 * math.sin(2.0 * self.ph_lead)) * env_lead
            w_bass = (0.80 * math.sin(self.ph_bass) + 0.20 * math.sin(2.0 * self.ph_bass)) * env_bass
            w_arp = math.sin(self.ph_arp) * env_arp
            s = int(round(128.0 + 96.0 * (0.44 * w_lead + 0.34 * w_bass + 0.22 * w_arp)))
            out.append(0 if s < 0 else (255 if s > 255 else s))
        return out

    def next_audio_packet(self) -> bytes:
        bits, n_samp = self.cur_bits_and_samples()
        pcm = self.next_pcm(n_samp)
        pkt, self.accum, self.slope = encode_ur_adpcm_packet(pcm, bits=bits, init_accum=self.accum, init_slope=self.slope)
        self.pkts_sent += 1
        return pkt

    def on_feedback(self, fill: int):
        target = 1800 if self.rate_div == 2 else 2600
        self.rate_adj = 1.0 + max(-0.03, min(0.03, (fill - target) / 20000.0))

    def on_button_play(self, txt: str):
        parts = txt.split()
        if len(parts) >= 2 and parts[1].isdigit():
            self.station_idx = max(0, int(parts[1]) - 1) % len(STATIONS)
        if len(parts) >= 3 and parts[2] in ("1", "2"):
            self.rate_div = int(parts[2])
        self.rate_adj = 0.95

    def close(self):
        self.ff_stop.set()
        if self.ff_proc:
            try:
                self.ff_proc.terminate()
                self.ff_proc.wait(timeout=1.0)
            except Exception:
                pass
            self.ff_proc = None
        self.ff_url = None


# =========================================================================
# Cached UzeNet Live API Bridge (ROM Store, Presence/Rooms, High Scores)
# =========================================================================
_UN_API_BASE = os.environ.get("UZENET_API_BASE", "https://uzenet.us")
_UN_CACHE_LOCK = threading.Lock()
_UN_CACHE: dict[str, tuple[float, object]] = {}


def _un_fetch_bytes(path: str, timeout: float = 3.0) -> bytes:
    req = urllib.request.Request(
        f"{_UN_API_BASE}{path}",
        headers={"User-Agent": "UNOS-Hub/2.1"},
    )
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return resp.read(524288)


def _un_cached(key: str, ttl: float, loader):
    now = time.monotonic()
    with _UN_CACHE_LOCK:
        hit = _UN_CACHE.get(key)
        if hit and (now - hit[0]) < ttl:
            return hit[1]
    try:
        val = loader()
        with _UN_CACHE_LOCK:
            _UN_CACHE[key] = (now, val)
        return val
    except Exception:
        with _UN_CACHE_LOCK:
            hit = _UN_CACHE.get(key)
            if hit:
                return hit[1]
        return None


def _uzenet_api_roms() -> list[dict]:
    def _load():
        raw = json.loads(_un_fetch_bytes("/api/roms", timeout=4.0).decode("utf-8", "replace"))
        roms = [r for r in raw.get("roms", []) if r.get("published", True)]
        roms.sort(key=lambda r: (str(r.get("title") or r.get("file_name") or "").lower()))
        return roms
    return _un_cached("roms", 45.0, _load) or []


def _uzenet_api_live() -> tuple[int, list[tuple[str, str, str]]]:
    """Return (total_online, [(user, rom_id, badge), ...]) from RULIV1 / /api/presence."""
    state_names = ("WEB", "RAD", "PLY", "OPN")

    def _load():
        try:
            blob = _un_fetch_bytes("/api/roms/updater/live.bin", timeout=2.5)
            if len(blob) >= 12 and blob[:6] == b"RULIV1":
                total, count = struct.unpack_from("<HH", blob, 8)
                rows = []
                for i in range(count):
                    off = 12 + i * 28
                    if off + 28 > len(blob):
                        break
                    uname = blob[off:off + 16].split(b"\x00", 1)[0].decode("ascii", "ignore")
                    rid = blob[off + 16:off + 24].split(b"\x00", 1)[0].decode("ascii", "ignore")
                    st = blob[off + 24]
                    badge = state_names[st] if st < len(state_names) else "WEB"
                    rows.append((uname or "Player", rid, badge))
                return int(total), rows
        except Exception:
            pass
        raw = json.loads(_un_fetch_bytes("/api/presence", timeout=2.5).decode("utf-8", "replace"))
        users = raw.get("users") or []
        return int(raw.get("count", len(users))), [(str(u)[:15], "", "WEB") for u in users[:16]]

    res = _un_cached("live", 15.0, _load)
    if not res:
        return CHAT_HUB.online_count(), []
    return res


def _uzenet_api_scores() -> list[str]:
    def _load():
        raw = json.loads(_un_fetch_bytes("/api/scores", timeout=3.0).decode("utf-8", "replace"))
        out: list[str] = []
        for g in (raw.get("elo_games") or [])[:6]:
            rid = str(g.get("room_rom_id") or g.get("title") or "")[:8]
            top = (g.get("leaders") or g.get("top") or [])
            if top:
                u = str(top[0].get("username") or top[0].get("user") or "?")[:10]
                rt = top[0].get("rating") or top[0].get("elo") or 0
                out.append(f"{rid}|{u}|ELO {rt}")
        for b in (raw.get("highscore_boards") or [])[:8]:
            rid = str(b.get("room_rom_id") or b.get("title") or "")[:8]
            top = (b.get("entries") or b.get("top") or [])
            if top:
                u = str(top[0].get("username") or top[0].get("user") or "?")[:10]
                sc = top[0].get("score") or 0
                out.append(f"{rid}|{u}|{sc}")
        return out
    return _un_cached("scores", 30.0, _load) or []


# =========================================================================
# Stream 3 Handler (Web/Gopher + Image + pkg Repo + VCC + NetFS Shell)
# =========================================================================
class Stream3Session:
    def __init__(self, emit_fn):
        self.emit = emit_fn  # emit_fn(payload: bytes) queues onto Stream 3
        self.vcc_out_name = "OUT.UAP"
        self.vcc_buf = bytearray()
        self.upload_name: str | None = None
        self.upload_buf = bytearray()
        self.save_stage: dict[str, bytearray] = {}
        self.file_ack_ev = threading.Event()
        self.user: str | None = None   # None = Guest (read-only S:/ only)
        self.drive: str = "S"          # "S" (Shared RO) or "H" (User RW)
        self.subdir: str = ""

    def on_ack(self):
        self.file_ack_ev.set()

    def _emit_line(self, s: str):
        raw = s[:78].encode("ascii", "replace")
        if not raw:
            self.emit(b"X ")
            return
        for off in range(0, len(raw), 30):
            chunk = raw[off:off + 30]
            tag = b"X" if (off + 30 >= len(raw)) else b"x"
            self.emit(tag + chunk)

    def _send_file(self, fname: str, ftype: int, data: bytes, autorun: bool = False):
        self.file_ack_ev.clear()
        ft_byte = (ftype & 0x7F) | (0x80 if autorun else 0x00)
        self.emit(bytes([ord("F"), ft_byte]) + fname.encode("ascii", "ignore")[:12])
        for off in range(0, len(data), 28):
            chunk = data[off:off + 28]
            self.emit(b"B" + struct.pack("<H", off) + chunk)
        self.emit(b"Z" + struct.pack("<H", len(data)))

    def _handle_shell_cmd(self, cmdline: str):
        global NETFS
        if NETFS is None:
            self._emit_line("NetFS disabled on server")
            self.emit(b"E")
            return
        line = cmdline.strip()
        if not line:
            self.emit(b"E")
            return
        try:
            parts = shlex.split(line)
        except ValueError:
            parts = line.split()
        if not parts:
            self.emit(b"E")
            return
        op = parts[0].lower()
        args = parts[1:]

        try:
            if op == "login":
                if len(args) < 2:
                    self._emit_line("Use: login <user> <pass>")
                else:
                    authed = NETFS.auth.authenticate(args[0], args[1])
                    if authed:
                        self.user = authed
                        self.drive = "H"
                        self.subdir = ""
                        NETFS.user_root(authed)
                        self._emit_line(f"OK {authed}: H:/ RW ready")
                    else:
                        self._emit_line("401 Invalid user/password")
            elif op == "logout":
                self.user = None
                self.drive = "S"
                self.subdir = ""
                self._emit_line("Logged out (Guest S:/ RO)")
            elif op == "whoami":
                if self.user:
                    self._emit_line(f"User: {self.user} (H:/ RW, S:/ RO)")
                else:
                    self._emit_line("Guest (S:/ RO only; login)")
            elif op == "s:":
                self.drive = "S"
                self.subdir = ""
                self._emit_line("Drive S:/ (Shared Read-Only)")
            elif op == "h:":
                if not self.user:
                    self._emit_line("403 Guest: login <user> <pass>")
                else:
                    self.drive = "H"
                    self.subdir = ""
                    self._emit_line(f"Drive H:/ ({self.user} R/W)")
            elif op == "pwd":
                pfx = f"{self.drive}:/{self.subdir}"
                mode = "RW" if (self.drive == "H" and self.user) else "RO"
                self._emit_line(f"{pfx} [{mode}]")
            elif op == "quota":
                if not self.user:
                    self._emit_line("Guest: 0B (S:/ Shared RO)")
                else:
                    used, cnt = NETFS.dir_usage(NETFS.user_root(self.user))
                    self._emit_line(f"H:/ {used // 1024}K/{NETFS.USER_QUOTA_BYTES // 1024}K ({cnt} files)")
            elif op == "cd":
                tgt_arg = args[0] if args else "/"
                drv, _base, tgt, rel = NETFS.resolve_path(self.user, self.drive, self.subdir, tgt_arg)
                if not tgt.is_dir():
                    self._emit_line("Not a directory")
                else:
                    self.drive = drv
                    self.subdir = rel
                    self._emit_line(f"CWD {self.drive}:/{self.subdir}")
            elif op in ("ls", "dir"):
                tgt_arg = args[0] if args else ""
                drv, _base, tgt, rel = NETFS.resolve_path(self.user, self.drive, self.subdir, tgt_arg)
                if tgt.is_file():
                    self._emit_line(f"{tgt.name[:16]:16s} {tgt.stat().st_size}B")
                elif tgt.is_dir():
                    mode = "RW" if drv == "H" else "RO"
                    self._emit_line(f"== {drv}:/{rel} [{mode}] ==")
                    entries = sorted(tgt.iterdir(), key=lambda p: (not p.is_dir(), p.name.upper()))
                    if not entries:
                        self._emit_line("(empty)")
                    for ent in entries[:20]:
                        if ent.is_dir():
                            self._emit_line(f" {ent.name[:15]:15s} <DIR>")
                        else:
                            self._emit_line(f" {ent.name[:15]:15s} {ent.stat().st_size:5d}B")
                else:
                    self._emit_line("Not found")
            elif op in ("cat", "type", "head"):
                if not args:
                    self._emit_line(f"Use: {op} <file>")
                else:
                    _drv, _base, tgt, _rel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[0])
                    if not tgt.is_file():
                        self._emit_line("File not found")
                    else:
                        max_ln = int(args[1]) if (op == "head" and len(args) > 1 and args[1].isdigit()) else (8 if op == "head" else 18)
                        raw = tgt.read_bytes()[:2048].decode("ascii", "replace")
                        for ln in raw.splitlines()[:max_ln]:
                            self._emit_line(ln[:78])
            elif op == "hex":
                if not args:
                    self._emit_line("Use: hex <file>")
                else:
                    _drv, _base, tgt, _rel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[0])
                    if not tgt.is_file():
                        self._emit_line("File not found")
                    else:
                        raw = tgt.read_bytes()[:64]
                        for off in range(0, len(raw), 8):
                            chunk = raw[off:off + 8]
                            hx = " ".join(f"{b:02X}" for b in chunk)
                            self._emit_line(f"{off:02X}: {hx}")
            elif op == "stat":
                if not args:
                    self._emit_line("Use: stat <path>")
                else:
                    drv, _base, tgt, rel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[0])
                    if not tgt.exists():
                        self._emit_line("Not found")
                    else:
                        st = tgt.stat()
                        kind = "DIR" if tgt.is_dir() else "FILE"
                        self._emit_line(f"{drv}:/{rel} {kind} {st.st_size}B")
            elif op == "wc":
                if not args:
                    self._emit_line("Use: wc <file>")
                else:
                    _drv, _base, tgt, _rel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[0])
                    if not tgt.is_file():
                        self._emit_line("File not found")
                    else:
                        raw = tgt.read_bytes()
                        txt = raw.decode("ascii", "replace")
                        self._emit_line(f"{len(txt.splitlines())}L {len(txt.split())}W {len(raw)}B")
            elif op == "grep":
                if len(args) < 2:
                    self._emit_line("Use: grep <pat> <file>")
                else:
                    pat = args[0].lower()
                    _drv, _base, tgt, _rel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[1])
                    if not tgt.is_file():
                        self._emit_line("File not found")
                    else:
                        hits = 0
                        for idx, ln in enumerate(tgt.read_bytes().decode("ascii", "replace").splitlines(), 1):
                            if pat in ln.lower():
                                self._emit_line(f"{idx}:{ln[:72]}")
                                hits += 1
                                if hits >= 12:
                                    break
                        if hits == 0:
                            self._emit_line("(no matches)")
            elif op in ("write", "append", "touch"):
                if not args:
                    self._emit_line(f"Use: {op} <file> [text]")
                else:
                    drv, _base, tgt, rel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[0])
                    text = "" if op == "touch" else (" ".join(args[1:]) + "\n")
                    NETFS.write_bytes(self.user, drv, tgt, text.encode("ascii", "replace"), append=(op == "append"))
                    self._emit_line(f"Wrote {drv}:/{rel} ({tgt.stat().st_size}B)")
            elif op == "mkdir":
                if not args:
                    self._emit_line("Use: mkdir <dir>")
                else:
                    drv, _base, tgt, rel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[0])
                    NETFS.check_write_allowed(self.user, drv)
                    tgt.mkdir(parents=True, exist_ok=True)
                    self._emit_line(f"Created {drv}:/{rel}/")
            elif op in ("rm", "del"):
                if not args:
                    self._emit_line("Use: rm <path>")
                else:
                    drv, base, tgt, rel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[0])
                    NETFS.check_write_allowed(self.user, drv)
                    if tgt == base or not tgt.exists():
                        self._emit_line("Cannot remove")
                    elif tgt.is_dir():
                        shutil.rmtree(tgt)
                        self._emit_line(f"Removed dir {rel}")
                    else:
                        tgt.unlink()
                        self._emit_line(f"Deleted {drv}:/{rel}")
            elif op in ("cp", "mv"):
                if len(args) < 2:
                    self._emit_line(f"Use: {op} <src> <dst>")
                else:
                    sdrv, sbase, stgt, _srel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[0])
                    ddrv, _dbase, dtgt, drel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[1])
                    if not stgt.is_file():
                        self._emit_line("Source not found")
                    else:
                        if op == "mv":
                            NETFS.check_write_allowed(self.user, sdrv)
                        NETFS.write_bytes(self.user, ddrv, dtgt, stgt.read_bytes(), append=False)
                        if op == "mv" and stgt != sbase and stgt != dtgt:
                            stgt.unlink()
                        self._emit_line(f"{op.upper()} -> {ddrv}:/{drel}")
            elif op in ("get", "run", "sokoban"):
                target_arg = "S:/SOKOBAN.UAP" if op == "sokoban" else (args[0] if args else "")
                if not target_arg:
                    self._emit_line(f"Use: {op} <file>")
                else:
                    _drv, _base, tgt, _rel = NETFS.resolve_path(self.user, self.drive, self.subdir, target_arg)
                    if not tgt.is_file():
                        self._emit_line("File not found")
                    else:
                        raw = tgt.read_bytes()
                        if len(raw) > NETFS.MAX_FILE_BYTES:
                            self._emit_line(f"Too big ({len(raw)}B > 4096B)")
                        else:
                            fname = tgt.name.upper()[:12]
                            ftype = FS_TYPE_UAPP if fname.endswith(".UAP") else FS_TYPE_TXT
                            autorun = (op in ("run", "sokoban")) and ftype == FS_TYPE_UAPP
                            self._send_file(fname, ftype, raw, autorun=autorun)
                            self.file_ack_ev.wait(timeout=3.0)
                            if not autorun:
                                self._emit_line(f"Got {fname} ({len(raw)}B)")
            elif op == "vcc":
                if not args:
                    self._emit_line("Use: vcc <src.c> [out.uap]")
                else:
                    _drv, _base, stgt, _srel = NETFS.resolve_path(self.user, self.drive, self.subdir, args[0])
                    if not stgt.is_file():
                        self._emit_line("Source not found")
                    else:
                        out_nm = (args[1] if len(args) > 1 else (stgt.stem + ".UAP")).upper()[:12]
                        uapp = compile_tiny_c_to_uapp(stgt.read_text(encoding="utf-8", errors="ignore"), out_nm)
                        if self.user and self.drive == "H":
                            ddrv, _dbase, dtgt, _drel = NETFS.resolve_path(self.user, "H", self.subdir, out_nm)
                            NETFS.write_bytes(self.user, ddrv, dtgt, uapp, append=False)
                        self._send_file(out_nm, FS_TYPE_UAPP, uapp, autorun=False)
                        self.file_ack_ev.wait(timeout=3.0)
                        self._emit_line(f"VMCC OK {out_nm} ({len(uapp)}B)")
            elif op in ("help", "rhelp"):
                self._emit_line("== Server NetFS (S:/ H:/) ==")
                self._emit_line("s: h: login <u> <p> logout")
                self._emit_line("whoami quota pwd cd ls cat")
                self._emit_line("head hex stat wc grep")
                self._emit_line("write append mkdir rm cp mv")
                self._emit_line("get <f> put <f> sokoban")
            else:
                self._emit_line(f"Unknown net cmd: {op[:12]}")
        except PermissionError as exc:
            self._emit_line(str(exc)[:30])
        except Exception as exc:
            self._emit_line(f"Err: {exc}"[:30])
        self.emit(b"E")

    def handle(self, pl: bytes):
        if not pl:
            return
        cmd = pl[0]
        if cmd == ord("A"):
            self.on_ack()
            return
        if cmd == ord("G"):
            url = pl[1:].decode("ascii", "ignore").strip()
            def _do_web():
                title, lines = fetch_retro_page(url, CHAT_HUB.online_count())
                self.emit(b"S" + title.encode("ascii", "ignore")[:22])
                for ln in lines:
                    self.emit(b"L" + ln.encode("ascii", "ignore")[:29])
                self.emit(b"E")
            threading.Thread(target=_do_web, daemon=True).start()
        elif cmd == ord("I"):
            spec = pl[1:].decode("ascii", "ignore").strip()
            user = self.user
            def _do_img():
                for row_i, row_bytes in enumerate(generate_dithered_net_image(spec, user)):
                    self.emit(bytes([ord("P"), row_i]) + row_bytes)
                self.emit(b"E")
            threading.Thread(target=_do_img, daemon=True).start()
        elif cmd == ord("K"):
            self.emit(b"X== UzeNet Pkg Repo ==")
            for name, (desc, _) in PKG_REPO.items():
                self.emit(b"X" + f"{name:7s} {desc}"[:30].encode("ascii"))
            self.emit(b"XUse: pkg install <name>")
            self.emit(b"E")
        elif cmd == ord("D"):
            pkg = pl[1:].decode("ascii", "ignore").strip().lower()
            entry = PKG_REPO.get(pkg)
            if not entry:
                self.emit(b"XUnknown pkg (try pkg list)")
                self.emit(b"E")
                return
            def _do_pkg():
                for fname, ftype, data in entry[1]:
                    self._send_file(fname, ftype, data)
                    self.file_ack_ev.wait(timeout=2.5)
                self.emit(b"X" + f"Installed pkg '{pkg}'!"[:30].encode("ascii"))
                self.emit(b"E")
            threading.Thread(target=_do_pkg, daemon=True).start()
        elif cmd == ord("Q"):
            cmdline = pl[1:].decode("ascii", "ignore").strip()
            threading.Thread(target=self._handle_shell_cmd, args=(cmdline,), daemon=True).start()
        elif cmd == ord("U"):
            # Begin upload from UNOS U:/ -> user's personal H:/
            rname = pl[1:].decode("ascii", "ignore").strip()
            self.upload_buf.clear()
            if not self.user or NETFS is None:
                self.upload_name = None
                self._emit_line("403 Login required for H:/")
                self.emit(b"E")
            else:
                self.upload_name = rname or "UPLOAD.DAT"
        elif cmd == ord("V"):
            self.upload_name = None
            self.vcc_out_name = (pl[1:].decode("ascii", "ignore").strip() or "OUT.UAP")[:12].upper()
            self.vcc_buf.clear()
        elif cmd == ord("W") and len(pl) >= 3:
            off = pl[1] | (pl[2] << 8)
            chunk = pl[3:]
            dst = self.upload_buf if self.upload_name is not None else self.vcc_buf
            if off + len(chunk) <= 4096:
                if off + len(chunk) > len(dst):
                    dst.extend(b"\x00" * (off + len(chunk) - len(dst)))
                dst[off:off + len(chunk)] = chunk
        elif cmd == ord("T"):
            # Commit upload to personal H:/
            rname = self.upload_name
            data = bytes(self.upload_buf)
            self.upload_name = None
            self.upload_buf.clear()
            def _do_put():
                try:
                    if not rname or not self.user or NETFS is None:
                        raise PermissionError("403 Login required for H:/")
                    drv, _base, tgt, rel = NETFS.resolve_path(self.user, "H", self.subdir, rname)
                    NETFS.write_bytes(self.user, drv, tgt, data, append=False)
                    self._emit_line(f"Put H:/{rel} ({len(data)}B)")
                except Exception as exc:
                    self._emit_line(str(exc)[:30])
                self.emit(b"E")
            threading.Thread(target=_do_put, daemon=True).start()
        elif cmd == ord("R"):
            src = self.vcc_buf.decode("ascii", "ignore")
            out_nm = self.vcc_out_name
            def _do_vcc():
                try:
                    uapp = compile_tiny_c_to_uapp(src, out_nm)
                    self._send_file(out_nm, FS_TYPE_UAPP, uapp)
                    self.file_ack_ev.wait(timeout=2.5)
                    self.emit(b"X" + f"VCC OK: {len(uapp)}B VM code"[:30].encode("ascii"))
                except Exception as exc:
                    self.emit(b"X" + f"VCC err: {exc}"[:30].encode("ascii"))
                self.emit(b"E")
            threading.Thread(target=_do_vcc, daemon=True).start()
        elif cmd == ord("M"):
            # ROM Store Catalog (STORE.UAP): P<page>[:<filter>] or I<rom_id>
            arg = pl[1:].decode("ascii", "ignore").strip()
            def _do_store():
                roms = _uzenet_api_roms()
                if arg.startswith("I"):
                    want = arg[1:].strip().upper()
                    hit = next((r for r in roms if str(r.get("room_rom_id", "")).upper() == want
                                or str(r.get("file_name", "")).upper() == want), None)
                    if not hit:
                        self.emit(b"SNot found")
                        self.emit(b"LNo ROM info available")
                        self.emit(b"E")
                        return
                    title = str(hit.get("title") or hit.get("file_name") or "")[:22]
                    self.emit(b"S" + title.encode("ascii", "ignore"))
                    fn = str(hit.get("file_name") or "")
                    kb = max(1, int(hit.get("file_size") or 0) // 1024)
                    bld = int(hit.get("build") or 0)
                    crc = str(hit.get("rom_crc") or "")[:8]
                    self.emit(b"L" + f"{fn} B{bld} {kb}KB {crc}"[:44].encode("ascii", "ignore"))
                    desc = str(hit.get("description") or "").replace("\n", " ").strip()
                    for off in range(0, min(len(desc), 168), 28):
                        self.emit(b"L" + desc[off:off + 28].encode("ascii", "ignore"))
                    self.emit(b"E")
                    return
                page = 0
                filt = ""
                if arg.startswith("P"):
                    body = arg[1:]
                    if ":" in body:
                        ps, filt = body.split(":", 1)
                        filt = filt.strip().lower()
                    else:
                        ps = body
                    page = int(ps) if ps.isdigit() else 0
                if filt:
                    roms = [r for r in roms if filt in str(r.get("title", "")).lower()
                            or filt in str(r.get("file_name", "")).lower()
                            or filt in str(r.get("room_rom_id", "")).lower()]
                per_pg = 6
                total = len(roms)
                pages = max(1, (total + per_pg - 1) // per_pg)
                if page >= pages:
                    page = pages - 1
                self.emit(b"S" + f"{total} {page} {pages}".encode("ascii"))
                for r in roms[page * per_pg:(page + 1) * per_pg]:
                    fn = str(r.get("file_name") or "")[:12].upper()
                    rid = str(r.get("room_rom_id") or "")[:8].upper()
                    crc = str(r.get("rom_crc") or "")[:8].upper()
                    bld = int(r.get("build") or 0)
                    tit = str(r.get("title") or fn)[:14]
                    ln = f"{fn}|{rid}|{crc}|{bld}|{tit}"[:46]
                    self.emit(b"L" + ln.encode("ascii", "ignore"))
                self.emit(b"E")
            threading.Thread(target=_do_store, daemon=True).start()
        elif cmd == ord("O"):
            # UzeNet Live Players/Rooms & High Scores (LIVE.UAP)
            sub = pl[1:2].decode("ascii", "ignore").upper() if len(pl) > 1 else "L"
            def _do_live():
                if sub == "H":
                    rows = _uzenet_api_scores()
                    self.emit(b"SScores")
                    if not rows:
                        self.emit(b"LNo scores yet!|Play online|")
                    else:
                        for ln in rows[:8]:
                            self.emit(b"L" + ln[:46].encode("ascii", "ignore"))
                    self.emit(b"E")
                    return
                total, rows = _uzenet_api_live()
                self.emit(b"S" + f"{total} online".encode("ascii"))
                if not rows:
                    self.emit(b"LNo players online||WEB")
                else:
                    for u, rid, badge in rows[:8]:
                        ln = f"{u[:12]}|{rid[:8]}|{badge}"[:46]
                        self.emit(b"L" + ln.encode("ascii", "ignore"))
                self.emit(b"E")
            threading.Thread(target=_do_live, daemon=True).start()
        elif cmd == ord("S"):
            # Cloud EEPROM Save Backup/Restore in H:/SAVES/ (SAVES.UAP)
            def _do_save():
                try:
                    if not self.user or NETFS is None:
                        self.emit(b"SLogin req")
                        self.emit(b"LLogin in Cmd: login u p")
                        self.emit(b"E")
                        return
                    sub = pl[1:2]
                    if sub == b"L":
                        self.emit(b"SCloud Saves")
                        drv, _b, tgt, _r = NETFS.resolve_path(self.user, "H", "", "SAVES")
                        if tgt.is_dir():
                            cnt = 0
                            for f in sorted(tgt.iterdir()):
                                if f.is_file() and f.name.upper().endswith(".SAV"):
                                    self.emit(b"L" + f.name.upper()[:16].encode("ascii", "ignore"))
                                    cnt += 1
                                    if cnt >= 8:
                                        break
                            if not cnt:
                                self.emit(b"L(No cloud saves)")
                        else:
                            self.emit(b"L(No cloud saves)")
                    elif sub in (b"0", b"1") and len(pl) >= 22:
                        gid = pl[2:6].decode("ascii", "ignore").upper()
                        chunk = pl[6:22]
                        buf = self.save_stage.setdefault(gid, bytearray(32))
                        if sub == b"0":
                            buf[0:16] = chunk
                        else:
                            buf[16:32] = chunk
                            drv, _b, ddir, _r = NETFS.resolve_path(self.user, "H", "", "SAVES")
                            ddir.mkdir(parents=True, exist_ok=True)
                            drv, _b, tgt, _r = NETFS.resolve_path(self.user, "H", "SAVES", f"S{gid}.SAV")
                            NETFS.write_bytes(self.user, drv, tgt, bytes(buf), append=False)
                            self.emit(b"SCloud OK")
                            self.emit(b"L" + f"Saved H:/SAVES/S{gid}.SAV"[:44].encode("ascii"))
                    elif sub == b"G" and len(pl) >= 6:
                        gid = pl[2:6].decode("ascii", "ignore").upper()
                        drv, _b, tgt, _r = NETFS.resolve_path(self.user, "H", "SAVES", f"S{gid}.SAV")
                        if tgt.is_file():
                            raw = tgt.read_bytes()[:32].ljust(32, b"\x00")
                            self.emit(b"S" + gid.encode("ascii"))
                            self.emit(b"L0" + raw[0:16])
                            self.emit(b"L1" + raw[16:32])
                        else:
                            self.emit(b"SNot found")
                            self.emit(b"LNo cloud backup for " + gid.encode("ascii"))
                except Exception as exc:
                    self.emit(b"SErr")
                    self.emit(b"L" + str(exc)[:30].encode("ascii", "ignore"))
                self.emit(b"E")
            threading.Thread(target=_do_save, daemon=True).start()


# =========================================================================
# Stream 4 Handler (Raw TCP Telnet + Built-in UzeNet BBS + XMODEM / YMODEM)
# =========================================================================
def _crc16_ccitt(data: bytes) -> int:
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if (crc & 0x8000) else (crc << 1) & 0xFFFF
    return crc


ZDLE = 0x18
_ZDLE_ESC = frozenset((0x10, 0x11, 0x13, 0x18, 0x90, 0x91, 0x93))


def _zmodem_hex_hdr(ftype: int, pos: int = 0, p3: int = 0) -> bytes:
    h = bytes([ftype & 0xFF, pos & 0xFF, (pos >> 8) & 0xFF, (pos >> 16) & 0xFF, p3 & 0xFF])
    crc = _crc16_ccitt(h)
    raw = h + struct.pack(">H", crc)
    return b"**\x18B" + raw.hex().encode("ascii") + b"\r\n"


def _zmodem_esc(buf: bytes) -> bytes:
    out = bytearray()
    for b in buf:
        if b in _ZDLE_ESC:
            out.append(ZDLE)
            out.append(b ^ 0x40)
        else:
            out.append(b)
    return bytes(out)


def _zmodem_subpkt(data: bytes, end_ch: int) -> bytes:
    crc = _crc16_ccitt(data + bytes([end_ch]))
    return _zmodem_esc(data) + bytes([ZDLE, end_ch]) + _zmodem_esc(struct.pack(">H", crc))


def _build_bwrap_cmd(user: str, user_home: pathlib.Path, shared_dir: pathlib.Path) -> list[str] | None:
    bwrap = shutil.which("bwrap")
    if not bwrap or pty is None:
        return None
    cmd = [
        bwrap,
        "--unshare-all",
        "--die-with-parent",
        "--ro-bind", "/usr", "/usr",
    ]
    for p in ("/bin", "/sbin", "/lib", "/lib64"):
        if os.path.islink(p):
            cmd += ["--symlink", os.readlink(p), p]
        elif os.path.isdir(p):
            cmd += ["--ro-bind", p, p]
    for etc_f in ("/etc/ld.so.cache", "/etc/terminfo"):
        if os.path.exists(etc_f):
            cmd += ["--ro-bind", etc_f, etc_f]
    home_in = f"/home/{user}"
    cmd += [
        "--ro-bind", str(shared_dir), "/shared",
        "--bind", str(user_home), home_in,
        "--chdir", home_in,
        "--tmpfs", "/tmp",
        "--proc", "/proc",
        "--dev", "/dev",
        "--hostname", "uzenet",
        "--clearenv",
        "--setenv", "PATH", "/usr/bin:/bin",
        "--setenv", "HOME", home_in,
        "--setenv", "USER", user,
        "--setenv", "TERM", "dumb",
        "--setenv", "PS1", f"{user}@uzenet:$ ",
        "--", "/bin/sh", "-i",
    ]
    return cmd


def _shell_preexec():
    if resource is None:
        return
    for lim, vals in (
        (resource.RLIMIT_CPU, (60, 60)),
        (resource.RLIMIT_FSIZE, (512 * 1024, 512 * 1024)),
    ):
        try:
            resource.setrlimit(lim, vals)
        except Exception:
            pass


# =========================================================================
# Server-Side UzeSpy Matchmaking Hub (Drives Dumb 80x23 TUI80.UAP Client)
# =========================================================================
UZESPY_GAMES = [
    ("MEGATRIS.UZE", "Megatris",    "4P Puzzle Battle", 4),
    ("BARBARIA.UZE", "Barbarian",   "2P Sword Duel",    2),
    ("CHESS4UZ.UZE", "Chess4Uze",   "2P Blitz Chess",   2),
    ("SPY_VS_S.UZE", "Spy vs Spy",  "2P Split-Screen",  2),
    ("BOMBER.UZE",   "UzeBomber",   "4P Arena",         4),
    ("TANKS.UZE",    "UzeTanks",    "4P Tank Battle",   4),
]

UZESPY_THEMES = [
    ("Blue",   0x40, 0xFF),
    ("Green",  0x00, 0x38),
    ("Amber",  0x00, 0x7F),
    ("Indigo", 0x80, 0xFE),
]


class UzeSpyHub:
    def __init__(self):
        self.lock = threading.Lock()
        self.next_id = 5
        self.rooms: list[dict] = [
            {"id": 1, "rom": "MEGATRIS.UZE", "title": "Friday Night Stack", "host": "D3thAdd3r", "players": 2, "max": 4, "status": "OPEN"},
            {"id": 2, "rom": "BARBARIA.UZE", "title": "Arena Duel 1v1",     "host": "UzeKnight", "players": 1, "max": 2, "status": "OPEN"},
            {"id": 3, "rom": "CHESS4UZ.UZE", "title": "Blitz 5+0 Lobby",    "host": "RookBot",   "players": 1, "max": 2, "status": "OPEN"},
            {"id": 4, "rom": "SPY_VS_S.UZE", "title": "Embassy Heist",      "host": "BlackSpy",  "players": 1, "max": 2, "status": "OPEN"},
        ]
        self.chat: collections.deque[str] = collections.deque(maxlen=13)
        self.chat.append("[SysOp] Welcome to UzeSpy Matchmaking! (Server 80-Col Dumb TUI)")
        self.chat.append("[D3thAdd3r] Anyone up for Megatris? Room #1 is open!")
        self.chat.append("[UzeKnight] Hosting Barbarian duel in Room #2.")
        self.players: dict[int, str] = {}
        self.next_pid = 1

    def register(self, name: str) -> int:
        with self.lock:
            pid = self.next_pid
            self.next_pid += 1
            self.players[pid] = name
            return pid

    def unregister(self, pid: int | None):
        if pid is None:
            return
        with self.lock:
            self.players.pop(pid, None)

    def create_room(self, rom: str, title: str, host: str, max_p: int) -> dict:
        with self.lock:
            r = {"id": self.next_id, "rom": rom, "title": title[:22], "host": host[:11], "players": 1, "max": max_p, "status": "OPEN"}
            self.next_id += 1
            self.rooms.append(r)
            if len(self.rooms) > 10:
                self.rooms.pop(0)
            self.chat.append(f"[Room #{r['id']}] {host} opened {rom} ({title[:18]})")
            return r

    def join_room(self, idx: int, user: str) -> dict | None:
        with self.lock:
            if 0 <= idx < len(self.rooms):
                r = self.rooms[idx]
                if r["players"] < r["max"]:
                    r["players"] += 1
                    r["status"] = "FULL" if r["players"] >= r["max"] else "OPEN"
                self.chat.append(f"[Room #{r['id']}] {user} joined {r['rom']}")
                return dict(r)
            return None

    def post_chat(self, user: str, text: str):
        msg = text.strip()[:62]
        if not msg:
            return
        with self.lock:
            self.chat.append(f"[{user}] {msg}")


UZESPY_HUB = UzeSpyHub()


class Stream4TelnetSession:
    def __init__(self, emit_fn, s3_ref=None):
        self.emit = emit_fn
        self.s3_ref = s3_ref
        self.mode = None
        self.sock: socket.socket | None = None
        self.sh_proc: subprocess.Popen | None = None
        self.sh_fd: int | None = None
        self.sh_user: str | None = None
        self.login_stage = 0
        self.login_user = ""
        self.stop_ev = threading.Event()
        self.tx_data = b""
        self.tx_fname = "README.TXT"
        self.tx_blk = 1
        self.xm_phase = 0
        self.zm_rx = bytearray()
        self.rx_buf = bytearray()
        self.rx_pkt = bytearray()
        self.bbs_line = bytearray()
        # Server-driven 80x23 TUI (UzeSpy) state
        self.tui_pid: int | None = None
        self.tui_tab = 0        # 0=Rooms, 1=Chat, 2=Players/Games
        self.tui_sel = 0
        self.tui_theme = 0
        self.tui_status = "Select a room & press [L/Enter] or Click to launch .UZE!"
        self.tui_last_rom = ""
        self.tui_chat_in = ""
        self.tui_prev: list[str] = [""] * 23
        self.tui_in_buf = bytearray()
        # FujiNet Barrage persistent TCP state
        self.fn_barrage_sock: socket.socket | None = None
        self.fn_barrage_state = bytearray(378)
        self.fn_barrage_terr = bytearray([54] * 80)
        self.fn_barrage_exp = [0, 0, 0]
        self.fn_barrage_seq = 1
        self.fn_barrage_taken = 0

    def _get_user(self) -> str | None:
        if self.s3_ref is not None and getattr(self.s3_ref, "user", None):
            return self.s3_ref.user
        return self.sh_user

    def _set_user(self, user: str):
        self.sh_user = user
        if self.s3_ref is not None:
            self.s3_ref.user = user

    def close(self):
        self.stop_ev.set()
        if self.sock is not None:
            try:
                self.sock.close()
            except OSError:
                pass
            self.sock = None
        if self.sh_fd is not None:
            try:
                os.close(self.sh_fd)
            except OSError:
                pass
            self.sh_fd = None
        if self.sh_proc is not None:
            try:
                self.sh_proc.terminate()
                self.sh_proc.wait(timeout=1.0)
            except Exception:
                try:
                    self.sh_proc.kill()
                except Exception:
                    pass
            self.sh_proc = None
        if self.tui_pid is not None:
            UZESPY_HUB.unregister(self.tui_pid)
            self.tui_pid = None
        if getattr(self, "fn_barrage_sock", None) is not None:
            try:
                self.fn_barrage_sock.close()
            except OSError:
                pass
            self.fn_barrage_sock = None
        self.mode = None

    def _tui_user(self) -> str:
        return (self._get_user() or "Guest")[:11]

    def _tui_render(self, full: bool = False):
        user = self._tui_user()
        t_name, bg, fg = UZESPY_THEMES[self.tui_theme % len(UZESPY_THEMES)]
        rows = [""] * 23
        rows[0] = "=" * 80
        hdr = f"  UZESPY MATCHMAKING HUB (Server 80-Col TUI)   User: {user:<11s}  [ONLINE]"
        rows[1] = hdr[:80]
        t0 = ">[1] ROOMS<" if self.tui_tab == 0 else " [1] ROOMS "
        t1 = ">[2] CHAT<"  if self.tui_tab == 1 else " [2] CHAT "
        t2 = ">[3] GAMES<" if self.tui_tab == 2 else " [3] GAMES "
        rows[2] = f"  {t0}  {t1}  {t2}          Theme: {t_name:<6s}   [Q]uit"[:80]
        rows[3] = "-" * 80

        cur_r, cur_c = 255, 0
        if self.tui_tab == 0:
            rows[4] = "  #   ROM FILE       ROOM NAME               HOST         PLR  STATUS"
            rows[5] = "  " + "-" * 76
            with UZESPY_HUB.lock:
                rms = list(UZESPY_HUB.rooms)
            if rms:
                self.tui_sel = max(0, min(self.tui_sel, len(rms) - 1))
            for idx, r in enumerate(rms[:10]):
                mk = ">>" if idx == self.tui_sel else "  "
                rows[6 + idx] = (
                    f"{mk}#{r['id']:<2d} {r['rom']:<14s} {r['title']:<23s} {r['host']:<12s} "
                    f"{r['players']}/{r['max']}  {r['status']}"
                )[:80]
            rows[16] = "  " + "-" * 76
            if rms:
                sr = rms[self.tui_sel]
                rows[17] = f"  Selected: #{sr['id']} {sr['rom']} - '{sr['title']}' (BL6 resets back to UNOS)"[:80]
            rows[18] = f"  Status: {self.tui_status}"[:80]
        elif self.tui_tab == 1:
            rows[4] = "  UZESPY LOBBY CHAT (Type message + Enter to send; Tab 1/3 to browse)"
            rows[5] = "  " + "-" * 76
            with UZESPY_HUB.lock:
                lines = list(UZESPY_HUB.chat)
            for idx, ln in enumerate(lines[-10:]):
                rows[6 + idx] = f"  {ln}"[:80]
            rows[16] = "  " + "-" * 76
            prompt = f"  Chat> {self.tui_chat_in}"[:79]
            rows[17] = prompt
            cur_r, cur_c = 17, min(79, len(prompt))
            rows[18] = f"  Status: {self.tui_status}"[:80]
        else:
            rows[4] = "  UZEBOX MULTIPLAYER CATALOG (Select & press [L/Enter] to Launch .UZE)"
            rows[5] = "  " + "-" * 76
            self.tui_sel = max(0, min(self.tui_sel, len(UZESPY_GAMES) - 1))
            for idx, (rom, gname, genre, mp) in enumerate(UZESPY_GAMES):
                mk = ">>" if idx == self.tui_sel else "  "
                rows[6 + idx] = f"{mk}{rom:<15s} {gname:<14s} {genre:<20s} Max {mp}P"[:80]
            with UZESPY_HUB.lock:
                pl = list(UZESPY_HUB.players.values())
            rows[13] = "  " + "-" * 76
            rows[14] = f"  Online Players ({len(pl) + 3}): D3thAdd3r, UzeKnight, RookBot" + (", " + ", ".join(pl) if pl else "")
            rows[14] = rows[14][:80]
            rows[17] = f"  Catalog ROM: {UZESPY_GAMES[self.tui_sel][0]}  ([C] Create Room | [L] Launch)"[:80]
            rows[18] = f"  Status: {self.tui_status}"[:80]

        rows[19] = "-" * 80
        rows[20] = "  [C] Create Room   [J] Join Room   [L/Enter] Launch .UZE   [T] Theme   [Q] Quit"
        rows[21] = "  Nav: Up/Down/Click Row | Left/Right or 1-3 Tabs | Click Bar | ESC=Exit"
        rows[22] = "=" * 80

        out = bytearray()
        if full:
            out.append(0x01)
            out.extend(bytes([0x02, bg, fg]))
            self.tui_prev = [""] * 23
        for i, txt in enumerate(rows):
            if full and not txt:
                continue
            if txt != self.tui_prev[i]:
                b = txt.encode("ascii", "replace")[:80]
                out.extend(bytes([0x03, i, len(b)]))
                out.extend(b)
                self.tui_prev[i] = txt
        out.extend(bytes([0x04, cur_r, cur_c]))
        if out:
            self._send_raw(bytes(out))

    def _tui_launch_selected(self):
        rom = ""
        if self.tui_tab == 0:
            with UZESPY_HUB.lock:
                if UZESPY_HUB.rooms:
                    rom = UZESPY_HUB.rooms[min(self.tui_sel, len(UZESPY_HUB.rooms) - 1)]["rom"]
        elif self.tui_tab == 2:
            rom = UZESPY_GAMES[min(self.tui_sel, len(UZESPY_GAMES) - 1)][0]
        if not rom:
            return
        self.tui_last_rom = rom
        self.tui_status = f"Launching {rom} via UNOS BootLib..."
        self._tui_render(full=False)
        rb = rom.encode("ascii", "ignore")[:28]
        self._send_raw(bytes([0x05, len(rb)]) + rb)

    def _tui_action(self, act: str):
        user = self._tui_user()
        if act == "create":
            g = UZESPY_GAMES[self.tui_sel % len(UZESPY_GAMES)]
            r = UZESPY_HUB.create_room(g[0], f"{user}'s {g[1]}", user, g[3])
            self.tui_tab = 0
            with UZESPY_HUB.lock:
                self.tui_sel = max(0, len(UZESPY_HUB.rooms) - 1)
            self.tui_status = f"Created Room #{r['id']} ({r['rom']})!"
            self._tui_render(full=False)
        elif act == "join":
            r = UZESPY_HUB.join_room(self.tui_sel, user)
            self.tui_status = f"Joined Room #{r['id']} ({r['rom']}) - press [L] to Launch!" if r else "No room to join."
            self._tui_render(full=False)
        elif act == "launch":
            self._tui_launch_selected()
        elif act == "theme":
            self.tui_theme = (self.tui_theme + 1) % len(UZESPY_THEMES)
            t_name, bg, fg = UZESPY_THEMES[self.tui_theme]
            self.tui_status = f"Theme changed to {t_name}."
            self._send_raw(bytes([0x02, bg, fg]))
            self._tui_render(full=False)
        elif act == "quit":
            self._send_raw(b"\x06")
            self.emit(b"X")
            self.close()

    def _tui_handle_input(self, data: bytes):
        self.tui_in_buf.extend(data)
        while self.tui_in_buf:
            tag = self.tui_in_buf[0]
            if tag == ord("E"):
                del self.tui_in_buf[:1]
                self.tui_status = f"{self.tui_last_rom or 'ROM'} not on SD:/ (copy .UZE to SD root)"
                self._tui_render(full=False)
            elif tag == ord("K"):
                if len(self.tui_in_buf) < 2:
                    break
                k = self.tui_in_buf[1]
                del self.tui_in_buf[:2]
                if self.tui_tab == 1:
                    if k in (13, 10):
                        if self.tui_chat_in.strip():
                            UZESPY_HUB.post_chat(self._tui_user(), self.tui_chat_in)
                            self.tui_chat_in = ""
                            self.tui_status = "Message sent to UzeSpy lobby!"
                            self._tui_render(full=False)
                        continue
                    elif k in (8, 127):
                        if self.tui_chat_in:
                            self.tui_chat_in = self.tui_chat_in[:-1]
                            self._tui_render(full=False)
                        continue
                    elif 32 <= k <= 126:
                        if not self.tui_chat_in and chr(k) in ("1", "2", "3"):
                            self.tui_tab = int(chr(k)) - 1
                            self._tui_render(full=False)
                            continue
                        if len(self.tui_chat_in) < 60:
                            self.tui_chat_in += chr(k)
                            self._tui_render(full=False)
                        continue
                ch = chr(k).lower() if 32 <= k <= 126 else ""
                if ch in ("1", "2", "3"):
                    self.tui_tab = int(ch) - 1
                    self._tui_render(full=False)
                elif ch == "c":
                    self._tui_action("create")
                elif ch == "j":
                    self._tui_action("join")
                elif ch == "l" or k in (13, 10):
                    self._tui_action("launch")
                elif ch == "t":
                    self._tui_action("theme")
                elif ch == "q":
                    self._tui_action("quit")
                    return
                elif ch == "w" or k == 0x81:
                    self.tui_sel = max(0, self.tui_sel - 1)
                    self._tui_render(full=False)
                elif ch == "s" or k == 0x82:
                    self.tui_sel += 1
                    self._tui_render(full=False)
            elif tag == ord("P"):
                if len(self.tui_in_buf) < 2:
                    break
                pad = self.tui_in_buf[1]
                del self.tui_in_buf[:2]
                if pad & 1:
                    self.tui_sel = max(0, self.tui_sel - 1)
                    self._tui_render(full=False)
                elif pad & 2:
                    self.tui_sel += 1
                    self._tui_render(full=False)
                elif pad & 4:
                    self.tui_tab = (self.tui_tab + 2) % 3
                    self._tui_render(full=False)
                elif pad & 8:
                    self.tui_tab = (self.tui_tab + 1) % 3
                    self._tui_render(full=False)
                elif pad & 32:
                    self._tui_action("launch")
            elif tag == ord("M"):
                if len(self.tui_in_buf) < 3:
                    break
                row, col = self.tui_in_buf[1], self.tui_in_buf[2]
                del self.tui_in_buf[:3]
                if row == 2:
                    if col < 15:
                        self.tui_tab = 0
                    elif col < 29:
                        self.tui_tab = 1
                    elif col < 44:
                        self.tui_tab = 2
                    elif col >= 68:
                        self._tui_action("quit")
                        return
                    self._tui_render(full=False)
                elif row == 20:
                    if col < 19:
                        self._tui_action("create")
                    elif col < 35:
                        self._tui_action("join")
                    elif col < 58:
                        self._tui_action("launch")
                    elif col < 70:
                        self._tui_action("theme")
                    else:
                        self._tui_action("quit")
                        return
                elif 6 <= row <= 15 and self.tui_tab in (0, 2):
                    idx = row - 6
                    if idx == self.tui_sel:
                        self._tui_action("launch")
                    else:
                        self.tui_sel = idx
                        self._tui_render(full=False)
                else:
                    self._tui_action("launch")
            else:
                del self.tui_in_buf[:1]

    def _send_raw(self, data: bytes):
        for off in range(0, len(data), 28):
            self.emit(b"D" + data[off:off + 28])

    def _make_xblk(self, blk: int, chunk: bytes, pad: int = 0x1A) -> bytes:
        body = chunk[:128].ljust(128, bytes([pad]))
        crc = _crc16_ccitt(body)
        return bytes([0x01, blk & 0xFF, (255 - (blk & 0xFF)) & 0xFF]) + body + struct.pack(">H", crc)

    def _load_shared_bytes(self, fname: str, prefer_latest_home: bool = False) -> tuple[str, bytes]:
        user = self._get_user()
        if NETFS is not None:
            if user:
                uroot = NETFS.user_root(user)
                if fname:
                    _d, _b, tgt, _r = NETFS.resolve_path(user, "H", "", fname)
                    if tgt.is_file():
                        return tgt.name.upper()[:12], tgt.read_bytes()[:3840]
                elif prefer_latest_home:
                    cands = [p for p in uroot.iterdir() if p.is_file() and not p.name.startswith(".")]
                    if cands:
                        newest = max(cands, key=lambda p: p.stat().st_mtime)
                        return newest.name.upper()[:12], newest.read_bytes()[:3840]
            _d, _b, tgt, _r = NETFS.resolve_path(None, "S", "", fname or "README.TXT")
            if tgt.is_file():
                return tgt.name.upper()[:12], tgt.read_bytes()[:3840]
        return "README.TXT", b"Welcome to UzeNet XMODEM/YMODEM/ZMODEM!\r\nSent via Stream 4 CRC-16.\r\n"

    def _start_linux_shell(self, user: str):
        if NETFS is None:
            self._send_raw(b"\r\nNetFS disabled on this server.\r\n")
            self.emit(b"X")
            return
        uhome = NETFS.user_root(user).resolve()
        sdir = NETFS.shared_dir.resolve()
        cmd = _build_bwrap_cmd(user, uhome, sdir)
        if cmd is None:
            self._send_raw(b"\r\nLinux sandbox (bwrap) unavailable on host.\r\n")
            self.emit(b"X")
            return
        try:
            master_fd, slave_fd = pty.openpty()
            if fcntl is not None and termios is not None:
                fcntl.ioctl(slave_fd, termios.TIOCSWINSZ, struct.pack("HHHH", 18, 80, 0, 0))
            def _preexec():
                try:
                    os.setsid()
                    if fcntl is not None and termios is not None:
                        fcntl.ioctl(slave_fd, termios.TIOCSCTTY, 0)
                except Exception:
                    pass
                _shell_preexec()

            proc = subprocess.Popen(
                cmd,
                stdin=slave_fd,
                stdout=slave_fd,
                stderr=slave_fd,
                close_fds=True,
                preexec_fn=_preexec,
            )
            os.close(slave_fd)
        except Exception as exc:
            self._send_raw(f"\r\nShell launch error: {exc}\r\n".encode("ascii", "replace"))
            self.emit(b"X")
            return
        self.sh_fd = master_fd
        self.sh_proc = proc
        self.mode = "shell"
        self._send_raw(
            f"\r\nUzeNet Isolated Linux Shell ({user}) | H:/=/home/{user} (RW), S:/=/shared (RO)\r\n"
            f"Sandbox: bwrap --unshare-all (no host net/fs). Type 'exit' to quit.\r\n".encode("ascii", "replace")
        )

        def _pump_pty():
            try:
                while not self.stop_ev.is_set() and self.sh_fd is not None:
                    rdy, _, _ = select.select([master_fd], [], [], 0.2)
                    if not rdy:
                        if proc.poll() is not None:
                            break
                        continue
                    try:
                        chunk = os.read(master_fd, 256)
                    except OSError:
                        break
                    if not chunk:
                        break
                    self._send_raw(chunk)
            finally:
                self.emit(b"X")
                self.close()

        threading.Thread(target=_pump_pty, daemon=True).start()

    def _parse_zhex_headers(self) -> list[tuple[int, int]]:
        out = []
        while True:
            idx = self.zm_rx.find(b"\x18B")
            if idx < 0:
                if len(self.zm_rx) > 32:
                    del self.zm_rx[:-4]
                break
            if len(self.zm_rx) < idx + 16:
                if idx > 0:
                    del self.zm_rx[:idx]
                break
            hex_b = bytes(self.zm_rx[idx + 2:idx + 16])
            del self.zm_rx[:idx + 16]
            try:
                raw = bytes.fromhex(hex_b.decode("ascii"))
            except ValueError:
                continue
            if len(raw) == 7 and _crc16_ccitt(raw[:5]) == struct.unpack(">H", raw[5:7])[0]:
                pos = raw[1] | (raw[2] << 8) | (raw[3] << 16)
                out.append((raw[0], pos))
        return out

    @staticmethod
    def _fn_pad(s: str, n: int) -> bytes:
        b = (s or "").encode("ascii", "ignore")[: max(0, n - 1)]
        return b + b"\x00" * (n - len(b))

    @staticmethod
    def _fn_cobs_enc(src: bytes) -> bytes:
        out = bytearray([0]); ci = 0; code = 1
        for b in src:
            if b == 0:
                out[ci] = code; ci = len(out); out.append(0); code = 1
            else:
                out.append(b); code += 1
                if code == 255:
                    out[ci] = code; ci = len(out); out.append(0); code = 1
        out[ci] = code; out.append(0)
        return bytes(out)

    @staticmethod
    def _fn_cobs_dec(src: bytes) -> bytes:
        out = bytearray(); i = 0; n = len(src)
        while i < n:
            code = src[i]; i += 1
            if code == 0:
                break
            for _ in range(code - 1):
                if i >= n:
                    break
                out.append(src[i]); i += 1
            if code < 255 and i < n:
                out.append(0)
        return bytes(out)

    @staticmethod
    def _fn_f16(data: bytes) -> bytes:
        s1 = s2 = 0
        for b in data:
            s1 = (s1 + b) % 255
            s2 = (s2 + s1) % 255
        return bytes([s1, s2])

    def _fn_emit_pkt(self, payload: bytes):
        pkt = bytes([0xFE, 0xCA, len(payload) & 0xFF, (len(payload) >> 8) & 0xFF]) + payload
        self._send_raw(pkt)

    def _fn_barrage_send(self, sk, body: bytes):
        sk.sendall(self._fn_cobs_enc(body + self._fn_f16(body)))

    def _fn_barrage_drain(self, sk, wait_s: float = 1.2):
        sk.settimeout(0.12)
        end = time.monotonic() + wait_s
        buf = bytearray()
        rooms = []
        last_credit = self.fn_barrage_taken
        got_commit = False
        while time.monotonic() < end:
            try:
                chunk = sk.recv(512)
                if not chunk:
                    break
                buf.extend(chunk)
                self.fn_barrage_taken = (self.fn_barrage_taken + len(chunk)) & 0xFF
                if ((self.fn_barrage_taken - last_credit) & 0xFF) >= 32:
                    last_credit = self.fn_barrage_taken
                    try:
                        self._fn_barrage_send(sk, bytes([67, self.fn_barrage_taken]))
                    except OSError:
                        break
            except socket.timeout:
                if self.fn_barrage_taken != last_credit:
                    last_credit = self.fn_barrage_taken
                    try:
                        self._fn_barrage_send(sk, bytes([67, self.fn_barrage_taken]))
                    except OSError:
                        break
                    continue
                if buf and buf[-1] == 0 and (got_commit or rooms):
                    break
                continue
            except OSError:
                break
            while b"\x00" in buf:
                pos = buf.index(0)
                raw = bytes(buf[:pos])
                del buf[:pos + 1]
                if not raw:
                    continue
                dec = self._fn_cobs_dec(raw)
                if len(dec) < 3:
                    continue
                typ = dec[0]
                pl = dec[1:-2]
                if typ == 84 and len(pl) >= 26:  # CS_ROOM
                    rec = pl[2:26]
                    rooms.append((
                        rec[0:8].split(b"\x00", 1)[0].decode("ascii", "ignore"),
                        rec[8:20].split(b"\x00", 1)[0].decode("ascii", "ignore"),
                        rec[20], rec[21], rec[22], rec[23],
                    ))
                elif typ == 81:  # CS_PATCH
                    p = 0
                    while p + 3 <= len(pl):
                        off = pl[p] | (pl[p + 1] << 8)
                        ln = pl[p + 2]
                        p += 3
                        if p + ln <= len(pl) and off + ln <= len(self.fn_barrage_state):
                            self.fn_barrage_state[off:off + ln] = pl[p:p + ln]
                        p += ln
                elif typ == 67:  # CS_COMMIT
                    got_commit = True
                elif typ == 71 and len(pl) >= 5:  # CS_TERRAIN
                    x0 = pl[3] | (pl[4] << 8)
                    p = 5
                    x = x0
                    while p < len(pl) and x < 160:
                        v = pl[p]; p += 1
                        if v == 240:  # T_EMPTY
                            if x // 2 < 80:
                                self.fn_barrage_terr[x // 2] = 72
                        elif v > 240:
                            spans = v - 240
                            top = 72
                            for _ in range(spans):
                                if p + 1 < len(pl):
                                    top = min(top, pl[p])
                                p += 2
                            if x // 2 < 80:
                                self.fn_barrage_terr[x // 2] = min(72, top)
                        else:
                            if x // 2 < 80:
                                self.fn_barrage_terr[x // 2] = min(72, v)
                        x += 1
                elif typ == 83 and len(pl) >= 5:  # CS_SCRIPT
                    sid, seg, sflg = pl[0], pl[1], pl[2]
                    for idx in range(5, len(pl) - 3):
                        if pl[idx] == 32:
                            self.fn_barrage_exp = [min(159, pl[idx + 1]), min(71, pl[idx + 2]), min(24, pl[idx + 3] or 8)]
                            break
                    if sflg & 1:
                        try:
                            self._fn_barrage_send(sk, bytes([68, sid, seg, self.fn_barrage_taken]))  # SC_DONE
                        except OSError:
                            pass
        if self.fn_barrage_taken != last_credit:
            try:
                self._fn_barrage_send(sk, bytes([67, self.fn_barrage_taken]))
            except OSError:
                pass
        return rooms

    def _fn_barrage_pack_state(self) -> bytes:
        st = self.fn_barrage_state
        out = bytearray()
        phase = st[0]; rnd = st[1]; turn = st[4]; my_seat = st[18]
        wind = struct.unpack_from("<h", st, 8)[0]
        wind8 = max(-127, min(127, wind // 2)) & 0xFF
        tanks = []
        for s in range(10):
            base = 72 + s * 25
            kind = st[base + 9]
            if kind == 0:
                continue
            nm = st[base:base + 8].split(b"\x00", 1)[0].decode("ascii", "ignore")
            hp = st[base + 11]
            ang = st[base + 14]
            pwr = struct.unpack_from("<H", st, base + 15)[0]
            tx = struct.unpack_from("<H", st, base + 17)[0]
            ty = st[base + 19]
            flg = st[base + 21]
            tanks.append((nm, min(159, tx), min(71, ty), hp, ang, min(255, pwr // 4), flg))
            if len(tanks) >= 6:
                break
        out.extend(bytes([0x02, phase, rnd, turn, my_seat, wind8, len(tanks),
                          self.fn_barrage_exp[0], self.fn_barrage_exp[1], self.fn_barrage_exp[2]]))
        out.extend(self.fn_barrage_terr[:80])
        for nm, tx, ty, hp, ang, pwr, flg in tanks:
            out.extend(self._fn_pad(nm, 8))
            out.extend(bytes([tx, ty, hp, ang, pwr, flg]))
        return bytes(out)

    def _fn_handle_gen(self, svc: str, req_path: str):
        try:
            if svc == "lobby":
                req = urllib.request.Request("https://lobby.fujinet.online/view?platform=atari",
                                             headers={"User-Agent": "UNOS-FujiNet/2"})
                with urllib.request.urlopen(req, timeout=6.0) as resp:
                    items = json.loads(resp.read().decode("utf-8", "ignore"))
                app_map = {"battleship": 1, "fujitzee": 2, "5 card stud": 3, "fujirkle": 4, "fujibarrage": 5}
                # Pick 1 live room per supported UNOS FujiNet game first, plus 1 extra server (<=6 total = 217B < 256B RX ring!)
                items.sort(key=lambda x: (0 if (x.get("g", "").lower() in app_map) else 1, -(x.get("p", 0))))
                picked, seen_g = [], set()
                for x in items:
                    gl = x.get("g", "").lower()
                    if gl in seen_g:
                        continue
                    seen_g.add(gl)
                    picked.append(x)
                    if len(picked) >= 6:
                        break
                out = bytearray([len(picked)])
                for x in picked:
                    g = x.get("g", "")
                    out.extend(self._fn_pad(g, 14))
                    out.extend(self._fn_pad(x.get("s", ""), 14))
                    out.extend(self._fn_pad(f"{x.get('p', 0)}/{x.get('m', 0)}", 6))
                    out.append(app_map.get(g.lower(), 0))
                    out.append(1 if x.get("o", 1) else 0)
                self._fn_emit_pkt(bytes(out))
                return

            if svc == "barrage":
                if req_path == "rooms":
                    sk = socket.create_connection(("fujinet.online", 9913), timeout=5.0)
                    try:
                        self._fn_barrage_send(sk, b"T\x00")
                        rooms = self._fn_barrage_drain(sk, 1.2)
                    finally:
                        sk.close()
                    out = bytearray([0x01, min(6, len(rooms))])
                    for rid, rnm, seated, max_s, ph, rnd in rooms[:6]:
                        out.extend(self._fn_pad(rid, 8))
                        out.extend(self._fn_pad(rnm, 14))
                        out.extend(bytes([seated, max_s, ph, rnd]))
                    self._fn_emit_pkt(bytes(out))
                    return
                if req_path.startswith("join/"):
                    rid = req_path[5:].strip()[:8]
                    if self.fn_barrage_sock:
                        try:
                            self.fn_barrage_sock.close()
                        except OSError:
                            pass
                    sk = socket.create_connection(("fujinet.online", 9913), timeout=5.0)
                    self.fn_barrage_sock = sk
                    self.fn_barrage_state = bytearray(378)
                    self.fn_barrage_terr = bytearray([54] * 80)
                    self.fn_barrage_exp = [0, 0, 0]
                    self.fn_barrage_seq = 1
                    self.fn_barrage_taken = 0
                    hello = bytearray(31)
                    hello[0] = 72  # SC_HELLO
                    hello[1] = 1   # PROTO_VERSION
                    hello[2] = 0   # flags
                    hello[3:11] = self._fn_pad(rid, 8)
                    hello[11:19] = self._fn_pad("uzeos", 8)
                    struct.pack_into("<HBBBBBHB", hello, 19, 160, 72, 64, 60, 7, 5, 1024, 4)
                    hello[29] = 0  # caps
                    hello[30] = 1  # PLAT_ATARI
                    self._fn_barrage_send(sk, bytes(hello))
                    self._fn_barrage_drain(sk, 2.0)
                    self._fn_emit_pkt(self._fn_barrage_pack_state())
                    return
                sk = self.fn_barrage_sock
                if not sk:
                    self._fn_emit_pkt(b"")
                    return
                if req_path == "leave":
                    try:
                        self._fn_barrage_send(sk, bytes([66]))
                        sk.close()
                    except OSError:
                        pass
                    self.fn_barrage_sock = None
                    self._fn_emit_pkt(bytes([0x01, 0]))
                    return
                if req_path == "start":
                    seq = self.fn_barrage_seq; self.fn_barrage_seq = (seq % 250) + 1
                    self._fn_barrage_send(sk, bytes([65, seq, 10]))  # ACT_START
                elif req_path == "done":
                    seq = self.fn_barrage_seq; self.fn_barrage_seq = (seq % 250) + 1
                    self._fn_barrage_send(sk, bytes([65, seq, 8]))   # ACT_DONE
                elif req_path.startswith("fire/"):
                    parts = req_path[5:].split(",")
                    ang = int(parts[0]) & 0xFF
                    pwr = int(parts[1]) * 4
                    seq = self.fn_barrage_seq; self.fn_barrage_seq = (seq % 250) + 1
                    self._fn_barrage_send(sk, struct.pack("<BBBBHBBB", 65, seq, 3, ang, pwr, 0, 255, 255))
                else:
                    self._fn_barrage_send(sk, bytes([80]))  # SC_PING
                self._fn_barrage_drain(sk, 0.7)
                self._fn_emit_pkt(self._fn_barrage_pack_state())
                return

            # HTTPS JSON FujiNet Game System services: fujitzee, 5card, fujirkle
            bases = {
                "fujitzee": "https://fujitzee.carr-designs.com/",
                "5card":    "https://5card.carr-designs.com/",
                "fujirkle": "https://fujirkle.carr-designs.com/",
            }
            url = bases[svc] + req_path.lstrip("/")
            req = urllib.request.Request(url, headers={"User-Agent": "UNOS-FujiNet/2"})
            with urllib.request.urlopen(req, timeout=6.0) as resp:
                obj = json.loads(resp.read().decode("utf-8", "ignore"))

            if isinstance(obj, list):  # /tables
                out = bytearray([0x01, min(6, len(obj))])
                for t in obj[:6]:
                    out.extend(self._fn_pad(str(t.get("t", "")), 8))
                    out.extend(self._fn_pad(str(t.get("n", "")), 18))
                    out.extend(self._fn_pad(f"{t.get('p', 0)}/{t.get('m', 0)}", 6))
                self._fn_emit_pkt(bytes(out))
                return

            if svc == "fujitzee":
                pls = obj.get("pl") or []
                my_i = 0
                for idx, pl in enumerate(pls):
                    if (pl.get("n") or "").lower() == "uzeos":
                        my_i = idx; break
                dice = (obj.get("d") or "00000").ljust(5, "0")[:5]
                keep = (obj.get("k") or "00000").ljust(5, "0")[:5]
                out = bytearray([
                    0x02,
                    int(obj.get("r", 0)) & 0xFF,
                    int(obj.get("l", 0)) & 0xFF,
                    int(obj.get("a", -1)) & 0xFF,
                    my_i & 0xFF,
                    min(4, len(pls)),
                ])
                out.extend(bytes([ord(c) - 48 if "0" <= c <= "6" else 0 for c in dice]))
                out.extend(bytes([1 if c == "1" else 0 for c in keep]))
                out.extend(self._fn_pad(str(obj.get("p", "")), 26))
                ms = (pls[my_i].get("s") or []) if pls else []
                cs = obj.get("c") or []
                for idx in range(16):
                    v = int(ms[idx]) if idx < len(ms) else -1
                    out.append(max(-1, min(120, v)) & 0xFF)
                for idx in range(16):
                    v = int(cs[idx]) if idx < len(cs) else -1
                    out.append(max(-1, min(120, v)) & 0xFF)
                for pl in pls[:4]:
                    out.extend(self._fn_pad(str(pl.get("n", "")), 10))
                    sc = pl.get("s") or []
                    tot = sum(x for x in sc if isinstance(x, int) and x > 0)
                    out.extend(struct.pack("<HB", tot & 0xFFFF, 1 if (len(sc) == 1 and sc[0] == 1) else 0))
                self._fn_emit_pkt(bytes(out))
                return

            if svc == "5card":
                pls = obj.get("pl") or []
                vms = obj.get("vm") or []
                out = bytearray([0x02, int(obj.get("r", 0)) & 0xFF])
                out.extend(struct.pack("<H", int(obj.get("p", 0)) & 0xFFFF))
                out.extend(bytes([int(obj.get("a", -1)) & 0xFF, min(4, len(pls)), min(4, len(vms))]))
                out.extend(self._fn_pad(str(obj.get("l", "")), 26))
                for i in range(4):
                    m = vms[i] if i < len(vms) else {}
                    out.extend(self._fn_pad(str(m.get("m", "")), 4))
                    out.extend(self._fn_pad(str(m.get("n", "")), 10))
                for pl in pls[:4]:
                    out.extend(self._fn_pad(str(pl.get("n", "")), 10))
                    out.extend(struct.pack("<HBB", int(pl.get("p", 0)) & 0xFFFF, int(pl.get("b", 0)) & 0xFF, int(pl.get("s", 0)) & 0xFF))
                    out.extend(self._fn_pad(str(pl.get("h", "")), 11))
                    out.extend(self._fn_pad(str(pl.get("m", "")), 8))
                self._fn_emit_pkt(bytes(out))
                return

            if svc == "fujirkle":
                pls = obj.get("pl") or []
                my_i = 0
                for idx, pl in enumerate(pls):
                    if (pl.get("n") or "").lower() == "uzeos":
                        my_i = idx; break
                dice = (obj.get("d") or "000000").ljust(6, "0")[:6]
                keep = (obj.get("k") or "000000").ljust(6, "0")[:6]
                out = bytearray([
                    0x02,
                    int(obj.get("r", 0)) & 0xFF,
                    int(obj.get("a", -1)) & 0xFF,
                    my_i & 0xFF,
                    min(4, len(pls)),
                    1 if obj.get("c", 0) else 0,
                    1 if obj.get("s", 0) else 0,
                ])
                out.extend(struct.pack("<H", int(obj.get("t", 0)) & 0xFFFF))
                out.extend(bytes([ord(c) - 48 if "0" <= c <= "6" else 0 for c in dice]))
                out.extend(bytes([1 if c == "1" else 0 for c in keep]))
                out.extend(self._fn_pad(str(obj.get("p", "")), 26))
                for pl in pls[:4]:
                    out.extend(self._fn_pad(str(pl.get("n", "")), 10))
                    out.extend(struct.pack("<HB", int(pl.get("s", 0)) & 0xFFFF, 1 if pl.get("y", 0) else 0))
                self._fn_emit_pkt(bytes(out))
                return
        except Exception:
            self._fn_emit_pkt(b"")

    def handle(self, pl: bytes):
        if not pl:
            return
        op = pl[0]
        if op == ord("C"):
            self.close()
            self.emit(b"X")
            return
        if op == ord("O"):
            self.close()
            self.stop_ev.clear()
            target = pl[1:].decode("ascii", "ignore").strip() or "bbs"
            low = target.lower()
            if low.startswith("tui:"):
                self.mode = "tui_uzespy"
                self.tui_tab = 0
                self.tui_sel = 0
                self.tui_theme = 0
                self.tui_chat_in = ""
                self.tui_in_buf.clear()
                self.tui_status = "Select a room & press [L/Enter] or Click to launch .UZE!"
                self.tui_pid = UZESPY_HUB.register(self._tui_user())
                self.emit(b"O")
                self._tui_render(full=True)
            elif low == "bbs":
                self.mode = "bbs"
                self.bbs_line.clear()
                self.emit(b"O")
                self._send_raw(
                    b"\r\n================================================================================\r\n"
                    b"  WELCOME TO UZENET RETRO BBS (80-Column Telnet via Embedded TELNET.UAP!)\r\n"
                    b"================================================================================\r\n"
                    b"  Connected to UzeNet Hub Stream 4 (ATmega644 + ESP8266 Coprocessor VM)\r\n"
                    b"  Commands: [1] System News  [2] Who's Online  [3] Quote  [Q] Disconnect\r\n"
                    b"BBS> "
                )
            elif low in ("shell", "linux", "sh") or low.startswith("shell:"):
                self.emit(b"O")
                parts = target.split(":")
                if len(parts) >= 3 and NETFS is not None:
                    authed = NETFS.auth.authenticate(parts[1], parts[2])
                    if authed:
                        self._set_user(authed)
                        self._start_linux_shell(authed)
                        return
                    self._send_raw(b"\r\nLogin incorrect (registered UzeNet users only).\r\n")
                    self.emit(b"X")
                    return
                cur_u = self._get_user()
                if cur_u:
                    self._start_linux_shell(cur_u)
                else:
                    self.mode = "shell_login"
                    self.login_stage = 0
                    self.login_user = ""
                    self.bbs_line.clear()
                    self._send_raw(b"\r\nUzeNet Isolated Linux Shell (Registered Users Only)\r\nuzenet login: ")
            elif low == "fujinet:battleship" or low.startswith("fujinet:battleship:"):
                base = target[19:].strip() if len(target) > 19 else ""
                if not base:
                    base = "https://battleship.carr-designs.com/"
                if not base.endswith("/"):
                    base += "/"
                self.fn_base = base
                self.bbs_line.clear()
                self.mode = "fujinet_bs"
                self.emit(b"O")
            elif low in ("fujinet:lobby", "fujinet:fujitzee", "fujinet:5card", "fujinet:fujirkle", "fujinet:barrage"):
                self.fn_svc = low.split(":", 1)[1]
                self.bbs_line.clear()
                self.mode = "fujinet_gen"
                self.fn_barrage_sock = None
                self.fn_barrage_state = bytearray(378)
                self.fn_barrage_terr = bytearray([54] * 80)
                self.fn_barrage_exp = [0, 0, 0]
                self.fn_barrage_seq = 1
                self.fn_barrage_taken = 0
                self.emit(b"O")
            elif low.startswith("xmodem:rx:"):
                req_f = target[10:].strip() or "README.TXT"
                self.tx_fname, self.tx_data = self._load_shared_bytes(req_f)
                self.tx_blk = 1
                self.mode = "xm_rx"
                self.emit(b"O")
            elif low.startswith("xmodem:tx:"):
                self.tx_fname = target[10:].strip() or "UPLOAD.TXT"
                self.rx_buf.clear()
                self.rx_pkt.clear()
                self.tx_blk = 1
                self.mode = "xm_tx"
                self.emit(b"O")
                self._send_raw(b"C")
            elif low.startswith("ymodem:rx"):
                req_f = target[10:].strip() if len(target) > 10 else ""
                self.tx_fname, self.tx_data = self._load_shared_bytes(req_f, prefer_latest_home=(not req_f))
                self.tx_blk = 1
                self.xm_phase = 0
                self.mode = "ym_rx"
                self.emit(b"O")
            elif low.startswith("zmodem:rx"):
                req_f = target[10:].strip() if len(target) > 10 else ""
                self.tx_fname, self.tx_data = self._load_shared_bytes(req_f, prefer_latest_home=(not req_f))
                self.xm_phase = 0
                self.zm_rx.clear()
                self.mode = "zm_rx"
                self.emit(b"O")
                self._send_raw(_zmodem_hex_hdr(0, 0))  # ZRQINIT
            else:
                host, port = (target.rsplit(":", 1)[0], int(target.rsplit(":", 1)[1])) if ":" in target and target.rsplit(":", 1)[1].isdigit() else (target, 23)
                def _dial():
                    try:
                        sk = socket.create_connection((host, port), timeout=5.0)
                        sk.settimeout(0.25)
                        self.sock = sk
                        self.mode = "tcp"
                        self.emit(b"O")
                        while not self.stop_ev.is_set():
                            try:
                                chunk = sk.recv(256)
                                if not chunk:
                                    break
                                self._send_raw(chunk)
                            except socket.timeout:
                                continue
                            except OSError:
                                break
                    except Exception as exc:
                        self._send_raw(f"\r\nConnect failed: {exc}\r\n".encode("ascii", "replace"))
                    finally:
                        self.emit(b"X")
                threading.Thread(target=_dial, daemon=True).start()
        elif op == ord("D") and len(pl) > 1:
            data = pl[1:]
            if self.mode == "tui_uzespy":
                self._tui_handle_input(data)
            elif self.mode == "shell" and self.sh_fd is not None:
                try:
                    os.write(self.sh_fd, data)
                except OSError:
                    self.emit(b"X")
                    self.close()
            elif self.mode == "shell_login":
                for b in data:
                    if b in (13, 10):
                        val = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if self.login_stage == 0:
                            self.login_user = val
                            self.login_stage = 1
                            self._send_raw(b"\r\nPassword: ")
                        else:
                            authed = NETFS.auth.authenticate(self.login_user, val) if NETFS is not None else None
                            if authed:
                                self._set_user(authed)
                                self._start_linux_shell(authed)
                                return
                            self._send_raw(b"\r\nLogin incorrect (registered UzeNet users only).\r\n")
                            self.emit(b"X")
                            self.mode = None
                            return
                    elif b in (8, 127):
                        if self.bbs_line:
                            self.bbs_line.pop()
                            self._send_raw(b"\x08 \x08")
                    elif 32 <= b <= 126:
                        self.bbs_line.append(b)
                        self._send_raw(b"*" if self.login_stage == 1 else bytes([b]))
            elif self.mode == "tcp" and self.sock is not None:
                try:
                    self.sock.sendall(data)
                except OSError:
                    self.emit(b"X")
            elif self.mode == "fujinet_bs":
                for b in data:
                    if b in (10, 13):
                        req_path = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if not req_path:
                            continue
                        def _fn_fetch(path_str: str, base_url: str):
                            sep = "&" if "?" in path_str else "?"
                            url = f"{base_url}{path_str.lstrip('/')}{sep}bin=1&v=2"
                            payload = b""
                            try:
                                req = urllib.request.Request(url, headers={"User-Agent": "UNOS-FujiNet-Battleship/2"})
                                with urllib.request.urlopen(req, timeout=6.0) as resp:
                                    payload = resp.read()[:520]
                            except Exception:
                                payload = b""
                            pkt = bytes([0xFE, 0xCA, len(payload) & 0xFF, (len(payload) >> 8) & 0xFF]) + payload
                            self._send_raw(pkt)
                        threading.Thread(target=_fn_fetch, args=(req_path, self.fn_base), daemon=True).start()
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "fujinet_gen":
                for b in data:
                    if b in (10, 13):
                        req_path = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if req_path:
                            threading.Thread(target=self._fn_handle_gen, args=(self.fn_svc, req_path), daemon=True).start()
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "bbs":
                for b in data:
                    if b in (13, 10):
                        cmd = self.bbs_line.decode("ascii", "ignore").strip().lower()
                        self.bbs_line.clear()
                        if cmd == "1":
                            self._send_raw(b"\r\n[NEWS] UNOS now embeds VM apps in UNOS.UZE via UNPK!\r\nBBS> ")
                        elif cmd == "2":
                            self._send_raw(b"\r\n[WHO] Node 1: You (80-Col Telnet VM) | Node 2: SysOp\r\nBBS> ")
                        elif cmd == "3":
                            self._send_raw(b"\r\n[QUOTE] 80 columns on an ATmega644 at 18 clocks/col!\r\nBBS> ")
                        elif cmd == "q":
                            self._send_raw(b"\r\nNO CARRIER\r\n")
                            self.emit(b"X")
                            self.mode = None
                            return
                        elif cmd:
                            self._send_raw(f"\r\nEcho: {cmd}\r\nBBS> ".encode("ascii", "replace"))
                    elif b in (8, 127):
                        if self.bbs_line:
                            self.bbs_line.pop()
                            self._send_raw(b"\x08 \x08")
                    elif 32 <= b <= 126:
                        self.bbs_line.append(b)
                        self._send_raw(bytes([b]))
            elif self.mode == "xm_rx":
                for b in data:
                    if b in (ord("C"), 0x15) and self.tx_blk == 1:
                        self._send_raw(self._make_xblk(1, self.tx_data[0:128]))
                    elif b == 0x06:
                        off = self.tx_blk * 128
                        if off >= len(self.tx_data):
                            self._send_raw(b"\x04")
                            self.mode = None
                            return
                        self.tx_blk += 1
                        self._send_raw(self._make_xblk(self.tx_blk, self.tx_data[off:off + 128]))
                    elif b == 0x15:
                        off = (self.tx_blk - 1) * 128
                        self._send_raw(self._make_xblk(self.tx_blk, self.tx_data[off:off + 128]))
            elif self.mode == "xm_tx":
                for b in data:
                    if not self.rx_pkt and b == 0x04:
                        self._send_raw(b"\x06")
                        user = self._get_user()
                        if user and NETFS is not None and self.rx_buf:
                            try:
                                drv, _b, tgt, _r = NETFS.resolve_path(user, "H", "", self.tx_fname)
                                NETFS.write_bytes(user, drv, tgt, bytes(self.rx_buf).rstrip(b"\x1a"))
                            except Exception:
                                pass
                        self.mode = None
                        return
                    if not self.rx_pkt and b != 0x01:
                        continue
                    self.rx_pkt.append(b)
                    if len(self.rx_pkt) >= 133:
                        body = bytes(self.rx_pkt[3:131])
                        want = struct.unpack(">H", self.rx_pkt[131:133])[0]
                        self.rx_pkt.clear()
                        if _crc16_ccitt(body) == want:
                            self.rx_buf.extend(body)
                            self._send_raw(b"\x06")
                        else:
                            self._send_raw(b"\x15")
            elif self.mode == "ym_rx":
                for b in data:
                    if self.xm_phase == 0 and b == ord("C"):
                        hdr0 = self.tx_fname.encode("ascii", "ignore") + b"\x00" + str(len(self.tx_data)).encode("ascii") + b"\x00"
                        self._send_raw(self._make_xblk(0, hdr0, pad=0x00))
                        self.xm_phase = 1
                    elif self.xm_phase == 1 and b == 0x06:
                        self.xm_phase = 2
                    elif self.xm_phase == 2 and b == ord("C"):
                        self.tx_blk = 1
                        self._send_raw(self._make_xblk(1, self.tx_data[0:128]))
                        self.xm_phase = 3
                    elif self.xm_phase == 3 and b == 0x06:
                        off = self.tx_blk * 128
                        if off >= len(self.tx_data):
                            self._send_raw(b"\x04")
                            self.xm_phase = 4
                        else:
                            self.tx_blk += 1
                            self._send_raw(self._make_xblk(self.tx_blk, self.tx_data[off:off + 128]))
                    elif self.xm_phase == 4 and b == 0x06:
                        self.xm_phase = 5
                    elif self.xm_phase == 5 and b == ord("C"):
                        self._send_raw(self._make_xblk(0, b"", pad=0x00))
                        self.mode = None
                        return
            elif self.mode == "zm_rx":
                self.zm_rx.extend(data)
                for ftype, pos in self._parse_zhex_headers():
                    if self.xm_phase == 0 and ftype == 1:  # ZRINIT -> ZFILE + meta subpkt
                        meta = self.tx_fname.encode("ascii", "ignore") + b"\x00" + str(len(self.tx_data)).encode("ascii") + b"\x00"
                        self._send_raw(_zmodem_hex_hdr(4, 0) + _zmodem_subpkt(meta, ord("k")))
                        self.xm_phase = 1
                    elif self.xm_phase == 1 and ftype == 9:  # ZRPOS -> ZDATA + subpkts + ZEOF
                        out = bytearray(_zmodem_hex_hdr(10, pos))
                        off = pos
                        while off < len(self.tx_data):
                            nxt = min(off + 120, len(self.tx_data))
                            end_ch = ord("h") if nxt >= len(self.tx_data) else ord("i")  # ZCRCE / ZCRCG
                            out.extend(_zmodem_subpkt(self.tx_data[off:nxt], end_ch))
                            off = nxt
                        out.extend(_zmodem_hex_hdr(11, len(self.tx_data)))  # ZEOF
                        self._send_raw(bytes(out))
                        self.xm_phase = 2
                    elif self.xm_phase == 2 and ftype == 1:  # ZRINIT -> ZFIN
                        self._send_raw(_zmodem_hex_hdr(8, 0))
                        self.xm_phase = 3
                    elif self.xm_phase == 3 and ftype == 8:  # ZFIN ack
                        self.mode = None
                        return


# =========================================================================
# UMX1 UDP Hub Server (Native CUzeBoxEX & ESP8266)
# =========================================================================
class UmxRadioServer:
    def __init__(self, host="127.0.0.1", port=19991, sid=DEFAULT_SID, key=DEFAULT_KEY,
                 input_src=None, bits=2, pkt_samples=116):
        self.host, self.port, self.sid, self.key = host, port, sid, key
        self.src = RadioProgramSource(input_src=input_src, bits=bits, pkt_samples=pkt_samples)
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind((host, port))
        self.sock.setblocking(False)
        self.addr = None
        self.tx_seq = 0
        self.rx_contig = 0
        self.audio_stream = None
        self.chat_stream = None
        self.web_stream = None
        self.tnet_stream = None
        self.stop_ev = threading.Event()
        self.out_q = collections.deque()
        self.out_lock = threading.Lock()
        self.chat_cid = None
        self.s3_inflight = 0
        self.s3_last_tx = 0.0
        self.s4_inflight = 0
        self.s4_last_tx = 0.0
        self.s3 = Stream3Session(lambda pl: self._enqueue(self.web_stream or 3, pl))
        self.s4 = Stream4TelnetSession(lambda pl: self._enqueue(self.tnet_stream or 4, pl), s3_ref=self.s3)

    @property
    def pkts_sent(self):
        return self.src.pkts_sent

    @property
    def rate_adj(self):
        return self.src.rate_adj

    def _enqueue(self, sid: int, payload: bytes):
        with self.out_lock:
            self.out_q.append((sid, payload))

    def seal(self, ptype: int, stream_id: int, flags: int, ext: int, payload: bytes = b"") -> bytes:
        self.tx_seq += 1
        hdr = struct.pack(
            HDR_FMT, b"UMX1", self.sid, self.tx_seq, self.rx_contig,
            ptype, stream_id, flags, ext, len(payload),
        )
        body = hdr + payload
        return body + ur_mac(self.key, 1, body)

    def send(self, ptype: int, stream_id: int, flags: int, ext: int, payload: bytes = b""):
        if self.addr is None or self.stop_ev.is_set():
            return
        try:
            self.sock.sendto(self.seal(ptype, stream_id, flags, ext, payload), self.addr)
        except OSError:
            pass

    def _send_metadata(self, sid: int):
        self.send(UMX_DATA, sid, UMX_FLAG_UNRELIABLE, 0, b"M" + self.src.label().encode("ascii", "ignore")[:20])

    def _emit_audio_packet(self):
        if self.audio_stream is None or self.addr is None:
            return
        self.send(UMX_DATA, self.audio_stream, UMX_FLAG_UNRELIABLE, 0, self.src.next_audio_packet())
        if (self.src.pkts_sent % 40) == 0:
            self._send_metadata(self.audio_stream)

    def handle_packet(self, data: bytes, addr):
        if len(data) < HDR_SIZE + TAG_SIZE or data[:4] != b"UMX1":
            return
        _, sid, pkt_seq, _ack_seq, ptype, stream_id, flags, _ext, plen = struct.unpack(HDR_FMT, data[:HDR_SIZE])
        if sid != self.sid or plen > MAX_PAYLOAD or HDR_SIZE + plen + TAG_SIZE != len(data):
            return
        if not hmac.compare_digest(ur_mac(self.key, 0, data[:HDR_SIZE + plen]), data[HDR_SIZE + plen:]):
            return
        if not (flags & UMX_FLAG_UNRELIABLE) and pkt_seq > self.rx_contig:
            self.rx_contig = pkt_seq
        self.addr = addr
        payload = data[HDR_SIZE:HDR_SIZE + plen]

        if ptype == UMX_HELLO:
            self.tx_seq = 0
            self.rx_contig = pkt_seq
            self.audio_stream = self.chat_stream = self.web_stream = self.tnet_stream = None
            self.s4.close()
            with self.out_lock:
                self.out_q.clear()
            self.src.rate_adj = 0.96
            self.src.accum, self.src.slope = 128, 14
            print(f"[UMX1] Client connected from {addr[0]}:{addr[1]}", flush=True)
            self.send(UMX_HELLO_OK, 0, UMX_FLAG_UNRELIABLE, 0)
        elif ptype == UMX_PING:
            self.send(UMX_PONG, 0, UMX_FLAG_UNRELIABLE, 0, payload)
        elif ptype == UMX_OPEN and plen >= 1:
            svc = payload[0]
            self.send(UMX_OPEN_OK, stream_id, UMX_FLAG_UNRELIABLE, INIT_CREDITS)
            if svc == UMX_SVC_AUDIO:
                self.audio_stream = stream_id
                self.src.rate_adj = 0.95
                self._send_metadata(stream_id)
                self._emit_audio_packet()
            elif svc == UMX_SVC_CHAT:
                self.chat_stream = stream_id
                if self.chat_cid is not None:
                    CHAT_HUB.unregister(self.chat_cid)
                self.chat_cid, _ = CHAT_HUB.register(lambda pl: self._enqueue(stream_id, pl))
                self._enqueue(stream_id, CHAT_HUB.time_packet())
                for h in list(CHAT_HUB.history)[-4:]:
                    self._enqueue(stream_id, b"M" + h.encode("ascii", "ignore")[:30])
                cnt_on, _ = _uzenet_api_live()
                self._enqueue(stream_id, bytes([ord("N"), min(255, cnt_on), 0]))
            elif svc == UMX_SVC_WEB:
                self.web_stream = stream_id
            elif svc == UMX_SVC_TELNET:
                self.tnet_stream = stream_id
        elif ptype == UMX_DATA:
            if flags & UMX_FLAG_ACK_REQ:
                self.send(UMX_ACK, stream_id, UMX_FLAG_UNRELIABLE, 1)
            if stream_id == self.audio_stream or stream_id == 1:
                if plen == 3 and payload[0] == ord("B"):
                    self.src.on_feedback(payload[1] | (payload[2] << 8))
                    return
                txt = payload.decode("ascii", "ignore").strip()
                if txt.startswith("ButtonPlay"):
                    self.src.on_button_play(txt)
                    self.audio_stream = stream_id
                    self._send_metadata(stream_id)
                    self._emit_audio_packet()
            elif stream_id == self.chat_stream or stream_id == 2:
                if plen >= 1 and payload[0] == ord("T"):
                    self._enqueue(stream_id, CHAT_HUB.time_packet())
                elif plen >= 2 and payload[0] == ord("C") and self.chat_cid is not None:
                    CHAT_HUB.post(self.chat_cid, payload[1:].decode("ascii", "ignore"))
            elif stream_id == self.web_stream or stream_id == 3:
                self.web_stream = stream_id
                if plen >= 1 and payload[0] in (ord("A"), ord("G"), ord("I"), ord("K"), ord("D"), ord("R"), ord("Q"), ord("U"), ord("T"), ord("M"), ord("O"), ord("S")):
                    self.s3_inflight = 0
                self.s3.handle(payload)
            elif stream_id == self.tnet_stream or stream_id == 4:
                self.tnet_stream = stream_id
                if plen >= 1 and payload[0] == ord("A"):
                    self.s4_inflight = max(0, self.s4_inflight - 1)
                    return
                if plen >= 1 and payload[0] in (ord("O"), ord("C")):
                    self.s4_inflight = 0
                self.s4.handle(payload)
        elif ptype in (UMX_CLOSE, UMX_RST):
            if self.audio_stream == stream_id:
                self.audio_stream = None
            elif self.chat_stream == stream_id:
                self.chat_stream = None
                if self.chat_cid is not None:
                    CHAT_HUB.unregister(self.chat_cid)
                    self.chat_cid = None
            elif self.web_stream == stream_id:
                self.web_stream = None
            elif self.tnet_stream == stream_id:
                self.tnet_stream = None
                self.s4.close()
            if ptype == UMX_CLOSE:
                self.send(UMX_ACK, stream_id, UMX_FLAG_UNRELIABLE, 0)

    def serve_forever(self, pace_scale: float = 1.0):
        next_emit = time.monotonic()
        next_q = time.monotonic()
        while not self.stop_ev.is_set():
            now = time.monotonic()
            rate_hz = 7867.0 if self.src.rate_div == 2 else 15734.0
            _, n_samp = self.src.cur_bits_and_samples()
            interval = (n_samp / rate_hz) * pace_scale * self.src.rate_adj
            has_q = len(self.out_q) > 0
            wait = 0.004 if has_q else (0.02 if self.audio_stream is None else max(0.0, min(0.002, next_emit - now)))
            ready, _, _ = select.select([self.sock], [], [], wait)
            if ready:
                while not self.stop_ev.is_set():
                    try:
                        data, addr = self.sock.recvfrom(2048)
                    except (BlockingIOError, OSError):
                        break
                    self.handle_packet(data, addr)
            now = time.monotonic()
            if self.audio_stream is not None and now >= next_emit:
                self._emit_audio_packet()
                next_emit += interval
                if now - next_emit > 0.12:
                    next_emit = now + interval
            elif self.audio_stream is None:
                next_emit = now
            # Sliding-window flow control on Stream 3 (max 3) & Stream 4 (strict 1-in-flight < EVQ_CAP=4)
            if now >= next_q:
                if self.s3_inflight >= 3 and (now - self.s3_last_tx) > 1.5:
                    self.s3_inflight = 0
                if self.s4_inflight >= 1 and (now - self.s4_last_tx) > 4.0:
                    self.s4_inflight = 0
                item = None
                with self.out_lock:
                    if self.out_q:
                        cand = self.out_q[0]
                        if (cand[0] != 3 or self.s3_inflight < 3) and (cand[0] != 4 or self.s4_inflight < 1):
                            item = self.out_q.popleft()
                if item:
                    sid, pl = item[0], item[1]
                    self.send(UMX_DATA, sid, UMX_FLAG_UNRELIABLE, 0, pl)
                    if sid == 3:
                        self.s3_inflight += 1
                        self.s3_last_tx = now
                        if pl and pl[0] == ord("Z"):
                            self.s3_inflight = 3  # Wait for post-flash 'A' ACK
                    elif sid == 4 and pl and pl[0] == ord("D"):
                        self.s4_inflight += 1
                        self.s4_last_tx = now
                    next_q = now + (0.025 if (sid == 4 and pl and pl[0] == ord("O")) else (0.004 if sid == 4 else (0.015 if sid == 3 else 0.025)))

    def close(self):
        self.stop_ev.set()
        if self.chat_cid is not None:
            CHAT_HUB.unregister(self.chat_cid)
        self.src.close()
        try:
            self.sock.close()
        except Exception:
            pass


# =========================================================================
# Zero-dependency RFC-6455 WebSocket Hub Bridge for https://uzenet.us/try/
# =========================================================================
WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"


def _ws_send_frame(conn: socket.socket, opcode: int, payload: bytes):
    n = len(payload)
    if n < 126:
        hdr = struct.pack("!BB", 0x80 | opcode, n)
    elif n < 65536:
        hdr = struct.pack("!BBH", 0x80 | opcode, 126, n)
    else:
        hdr = struct.pack("!BBQ", 0x80 | opcode, 127, n)
    conn.sendall(hdr + payload)


def _ws_recv_exact(conn: socket.socket, n: int) -> bytes | None:
    buf = bytearray()
    while len(buf) < n:
        chunk = conn.recv(n - len(buf))
        if not chunk:
            return None
        buf.extend(chunk)
    return bytes(buf)


def _ws_recv_frame(conn: socket.socket) -> tuple[int, bytes] | None:
    h = _ws_recv_exact(conn, 2)
    if not h:
        return None
    op = h[0] & 0x0F
    masked = (h[1] & 0x80) != 0
    ln = h[1] & 0x7F
    if ln == 126:
        ext = _ws_recv_exact(conn, 2)
        if not ext:
            return None
        ln = struct.unpack("!H", ext)[0]
    elif ln == 127:
        ext = _ws_recv_exact(conn, 8)
        if not ext:
            return None
        ln = struct.unpack("!Q", ext)[0]
    if ln > 65536:
        return None
    mask = _ws_recv_exact(conn, 4) if masked else b""
    data = _ws_recv_exact(conn, ln) if ln else b""
    if data is None or (masked and mask is None):
        return None
    if masked and data:
        data = bytes(b ^ mask[i & 3] for i, b in enumerate(data))
    return op, data


class WsRadioServer:
    """Browser WebSocket Multi-Stream Hub matching cuzebox browser_uart.inc."""

    def __init__(self, host="127.0.0.1", port=8446, input_src=None, bits=2, pkt_samples=116, max_clients=16):
        self.host, self.port = host, port
        self.input_src, self.bits, self.pkt_samples = input_src, bits, pkt_samples
        self.max_clients = max_clients
        self.stop_ev = threading.Event()
        self.active = 0
        self.lock = threading.Lock()
        self.srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.srv.bind((host, port))
        self.srv.listen(16)
        self.srv.settimeout(0.5)

    def _handle_client(self, conn: socket.socket, addr):
        src = RadioProgramSource(input_src=self.input_src, bits=self.bits, pkt_samples=self.pkt_samples)
        audio_sid = chat_sid = web_sid = tnet_sid = None
        chat_cid = None
        out_q = collections.deque()
        out_lock = threading.Lock()
        ws_s3_inflight = 0
        ws_s3_last_tx = 0.0
        ws_s4_inflight = 0
        ws_s4_last_tx = 0.0

        def enqueue(sid: int, payload: bytes):
            with out_lock:
                out_q.append((sid, payload))

        s3 = Stream3Session(lambda pl: enqueue(web_sid or 3, pl))
        s4 = Stream4TelnetSession(lambda pl: enqueue(tnet_sid or 4, pl), s3_ref=s3)
        try:
            conn.settimeout(5.0)
            req = b""
            while b"\r\n\r\n" not in req and len(req) < 8192:
                chunk = conn.recv(4096)
                if not chunk:
                    return
                req += chunk
            key = None
            for line in req.decode("latin1", "ignore").split("\r\n"):
                if line.lower().startswith("sec-websocket-key:"):
                    key = line.split(":", 1)[1].strip()
                    break
            if not key:
                conn.sendall(b"HTTP/1.1 400 Bad Request\r\n\r\n")
                return
            accept = base64.b64encode(hashlib.sha1((key + WS_GUID).encode("ascii")).digest()).decode("ascii")
            conn.sendall(
                f"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                f"Sec-WebSocket-Accept: {accept}\r\n\r\n".encode("ascii")
            )
            print(f"[WS] UNOS Hub client connected {addr}", flush=True)
            next_emit = next_q = time.monotonic()

            def send_ev(sid: int, ev_type: int, flags: int, payload: bytes = b""):
                _ws_send_frame(conn, 0x02, bytes([sid, ev_type, flags]) + payload)

            def send_meta(sid: int):
                send_ev(sid, UMX_DATA, 0, b"M" + src.label().encode("ascii", "ignore")[:20])

            while not self.stop_ev.is_set():
                now = time.monotonic()
                rate_hz = 7867.0 if src.rate_div == 2 else 15734.0
                _, n_samp = src.cur_bits_and_samples()
                interval = (n_samp / rate_hz) * src.rate_adj
                has_q = len(out_q) > 0
                wait = 0.004 if has_q else (0.04 if audio_sid is None else max(0.0, min(0.004, next_emit - now)))
                rdy, _, _ = select.select([conn], [], [], wait)
                if rdy:
                    conn.settimeout(2.0)
                    fr = _ws_recv_frame(conn)
                    if fr is None:
                        break
                    op, msg = fr
                    if op == 0x08:
                        break
                    elif op == 0x09:
                        _ws_send_frame(conn, 0x0A, msg)
                    elif op == 0x02 and len(msg) >= 2:
                        sub, sid = msg[0], msg[1]
                        if sub == 1:  # OPEN
                            svc = msg[2] if len(msg) >= 3 else UMX_SVC_AUDIO
                            send_ev(sid, UMX_OPEN_OK, INIT_CREDITS)
                            if svc == UMX_SVC_AUDIO or sid == 1:
                                audio_sid = sid
                                src.rate_adj = 0.95
                                send_meta(sid)
                                send_ev(sid, UMX_DATA, 0, src.next_audio_packet())
                                next_emit = time.monotonic() + interval
                            elif svc == UMX_SVC_CHAT or sid == 2:
                                chat_sid = sid
                                if chat_cid is not None:
                                    CHAT_HUB.unregister(chat_cid)
                                chat_cid, _ = CHAT_HUB.register(lambda pl: enqueue(sid, pl))
                                enqueue(sid, CHAT_HUB.time_packet())
                                for h in list(CHAT_HUB.history)[-4:]:
                                    enqueue(sid, b"M" + h.encode("ascii", "ignore")[:30])
                                cnt_on, _ = _uzenet_api_live()
                                enqueue(sid, bytes([ord("N"), min(255, cnt_on), 0]))
                            elif svc == UMX_SVC_WEB or sid == 3:
                                web_sid = sid
                            elif svc == UMX_SVC_TELNET or sid == 4:
                                tnet_sid = sid
                        elif sub in (2, 3):  # CLOSE / RESET
                            if sid == audio_sid:
                                audio_sid = None
                            elif sid == chat_sid:
                                chat_sid = None
                            elif sid == web_sid:
                                web_sid = None
                            elif sid == tnet_sid:
                                tnet_sid = None
                                s4.close()
                        elif sub == 4 and len(msg) >= 3:  # SEND
                            pl = msg[3:]
                            if sid == audio_sid or sid == 1:
                                if len(pl) == 3 and pl[0] == ord("B"):
                                    src.on_feedback(pl[1] | (pl[2] << 8))
                                else:
                                    txt = pl.decode("ascii", "ignore").strip()
                                    if txt.startswith("ButtonPlay"):
                                        src.on_button_play(txt)
                                        audio_sid = sid
                                        send_meta(sid)
                                        send_ev(sid, UMX_DATA, 0, src.next_audio_packet())
                                        next_emit = time.monotonic() + interval
                            elif sid == chat_sid or sid == 2:
                                if len(pl) >= 1 and pl[0] == ord("T"):
                                    enqueue(sid, CHAT_HUB.time_packet())
                                elif len(pl) >= 2 and pl[0] == ord("C") and chat_cid is not None:
                                    CHAT_HUB.post(chat_cid, pl[1:].decode("ascii", "ignore"))
                            elif sid == web_sid or sid == 3:
                                web_sid = sid
                                if len(pl) >= 1 and pl[0] in (ord("A"), ord("G"), ord("I"), ord("K"), ord("D"), ord("R"), ord("Q"), ord("U"), ord("T"), ord("M"), ord("O"), ord("S")):
                                    ws_s3_inflight = 0
                                s3.handle(pl)
                            elif sid == tnet_sid or sid == 4:
                                tnet_sid = sid
                                if len(pl) >= 1 and pl[0] == ord("A"):
                                    ws_s4_inflight = max(0, ws_s4_inflight - 1)
                                else:
                                    if len(pl) >= 1 and pl[0] in (ord("O"), ord("C")):
                                        ws_s4_inflight = 0
                                    s4.handle(pl)
                now = time.monotonic()
                if audio_sid is not None and now >= next_emit:
                    send_ev(audio_sid, UMX_DATA, 0, src.next_audio_packet())
                    if (src.pkts_sent % 40) == 0:
                        send_meta(audio_sid)
                    next_emit += interval
                    if now - next_emit > 0.12:
                        next_emit = now + interval
                elif audio_sid is None:
                    next_emit = now
                if now >= next_q:
                    if ws_s3_inflight >= 3 and (now - ws_s3_last_tx) > 1.5:
                        ws_s3_inflight = 0
                    if ws_s4_inflight >= 1 and (now - ws_s4_last_tx) > 4.0:
                        ws_s4_inflight = 0
                    item = None
                    with out_lock:
                        for idx in range(len(out_q)):
                            cand = out_q[idx]
                            if (cand[0] != 3 or ws_s3_inflight < 3) and (cand[0] != 4 or ws_s4_inflight < 1):
                                item = cand
                                del out_q[idx]
                                break
                    if item:
                        sid, pl = item[0], item[1]
                        send_ev(sid, UMX_DATA, 0, pl)
                        if sid == 3:
                            ws_s3_inflight += 1
                            ws_s3_last_tx = now
                            if pl and pl[0] == ord("Z"):
                                ws_s3_inflight = 3
                        elif sid == 4 and pl and pl[0] == ord("D"):
                            ws_s4_inflight += 1
                            ws_s4_last_tx = now
                        next_q = now + (0.025 if (sid == 4 and pl and pl[0] == ord("O")) else (0.004 if sid == 4 else 0.010))
        except Exception:
            pass
        finally:
            s4.close()
            if chat_cid is not None:
                CHAT_HUB.unregister(chat_cid)
            src.close()
            try:
                conn.close()
            except Exception:
                pass
            with self.lock:
                self.active -= 1
            print(f"[WS] UNOS Hub client disconnected {addr}", flush=True)

    def serve_forever(self):
        while not self.stop_ev.is_set():
            try:
                conn, addr = self.srv.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            with self.lock:
                if self.active >= self.max_clients:
                    conn.close()
                    continue
                self.active += 1
            threading.Thread(target=self._handle_client, args=(conn, addr), daemon=True).start()

    def close(self):
        self.stop_ev.set()
        try:
            self.srv.close()
        except Exception:
            pass


def main():
    global NETFS
    ap = argparse.ArgumentParser(description="UNOS Multi-Stream UMX1 Hub (Radio, Chat, NTP, Web, Pkg, VMCC, NetFS)")
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=19991, help="UMX1 UDP port (0 to disable)")
    ap.add_argument("--ws-host", default="127.0.0.1")
    ap.add_argument("--ws-port", type=int, default=0, help="WebSocket bridge port (0 to disable)")
    ap.add_argument("--input", default=None, help="Optional override audio file/URL (via ffmpeg)")
    ap.add_argument("--bits", type=int, default=2, choices=[1, 2, 3, 4], help="ADPCM bits/sample (default 2)")
    ap.add_argument("--fs-root", default=str(SCRIPT_DIR / "unos_fs_data"),
                    help="Persistent server NetFS root (shared/ for S:/, users/<u/> for H:/)")
    ap.add_argument("--accounts-db", default=None, help="Path to uzenet-api accounts.db (SQLite)")
    ap.add_argument("--users-json", default=None, help="Optional JSON file mapping username->password/scrypt")
    ap.add_argument("--dev-user", action="append", default=[], help="Optional dev account user:pass (repeatable)")
    args = ap.parse_args()

    auth = AuthBackend(accounts_db=args.accounts_db, users_json=args.users_json, dev_users=args.dev_user)
    NETFS = NetFsManager(pathlib.Path(args.fs_root), auth)
    print(f"UNOS NetFS mounted: S:/={NETFS.shared_dir} (RO), H:/={NETFS.users_dir}/<user> (RW)", flush=True)

    udp_srv = UmxRadioServer(host=args.host, port=args.port, input_src=args.input, bits=args.bits) if args.port > 0 else None
    ws_srv = WsRadioServer(host=args.ws_host, port=args.ws_port, input_src=args.input, bits=args.bits) if args.ws_port > 0 else None
    if udp_srv:
        print(f"UNOS UMX1 Hub UDP listening on {args.host}:{args.port} (Radio+Chat+NTP+Web+Pkg+VMCC+NetFS)", flush=True)
    if ws_srv:
        print(f"UNOS UMX1 Hub WebSocket listening on {args.ws_host}:{args.ws_port}", flush=True)

    try:
        if udp_srv and ws_srv:
            threading.Thread(target=ws_srv.serve_forever, daemon=True).start()
            udp_srv.serve_forever()
        elif udp_srv:
            udp_srv.serve_forever()
        elif ws_srv:
            ws_srv.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        if udp_srv:
            udp_srv.close()
        if ws_srv:
            ws_srv.close()


if __name__ == "__main__":
    main()
