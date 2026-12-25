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
import random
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
import urllib.parse
import urllib.request
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import unos_services as _usvc
import unos_services_extra as _usvc2
import unos_services_b8 as _usvc8
import unos_services_b9 as _usvc9
import unos_services_b10 as _usvc10
import unos_services_b11 as _usvc11
import unos_services_b12 as _usvc12
import unos_services_b13 as _usvc13
import unos_services_b14 as _usvc14
import unos_services_b15 as _usvc15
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
APPS_DIR = (SCRIPT_DIR / "apps") if (SCRIPT_DIR / "apps").is_dir() else (SCRIPT_DIR.parent / "apps")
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
        # 0. Zero-registration Guest Pass code (e.g. login GP-XXXX-XXXX)
        if uname.upper().startswith("GP-") or (len(uname) >= 8 and uname.upper().startswith("GP") and not password):
            try:
                gp = _usvc.verify_guest_pass_code(uname)
                if gp:
                    return str(gp["user"])
            except Exception:
                pass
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
        resolved = _usvc.resolve_unos_storage_user(username)
        eff = resolved or username
        safe = re.sub(r"[^A-Za-z0-9_-]", "_", str(eff).lower())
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
            storage_u = _usvc.resolve_unos_storage_user(user)
            if not storage_u:
                raise PermissionError("403 Guest: S:/ RO (login user pass)")
            base = self.user_root(storage_u)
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
        if not _usvc.resolve_unos_storage_user(user):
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
MAIL_STORE: _usvc2.UzeMailStore | None = None


def _push_user_badges(user: str | None, push_chat_fn):
    """Push unread UzeMail badge ('U') and saved Weather badge ('W') over Stream 2."""
    if not user or push_chat_fn is None:
        return
    if MAIL_STORE is not None:
        try:
            u_cnt = MAIL_STORE.unread_count(user)
            push_chat_fn(bytes([ord("U"), max(0, min(255, u_cnt))]))
        except Exception:
            pass
    def _bg_wx():
        t = _usvc2.get_user_saved_wx_temp(user, NETFS)
        if t is not None:
            try:
                push_chat_fn(bytes([ord("W"), t & 0xFF]))
            except Exception:
                pass
    threading.Thread(target=_bg_wx, daemon=True).start()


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
        self.jukebox_track: int | None = None
        self.jukebox_synth = _usvc2.JukeboxSynth()
        self.sdr_url: str | None = None
        self.sdr_label: str = ""
        self.live_pcm_mode = False
        self.live_pcm_label = ""
        self.live_pcm_q = bytearray()
        self.last_pcm: bytes = b""

    def set_jukebox_track(self, idx: int):
        self.sdr_url = None
        self.live_pcm_mode = False
        self.jukebox_track = idx
        self.jukebox_synth.set_track(idx)

    def set_sdr_stream(self, url: str, label: str):
        self.jukebox_track = None
        self.live_pcm_mode = False
        self.sdr_url = url
        self.sdr_label = label

    def start_live_pcm_mode(self, label: str):
        self.jukebox_track = None
        self.sdr_url = None
        self.live_pcm_mode = True
        self.live_pcm_label = label
        with self.pcm_lock:
            self.live_pcm_q.clear()

    def push_live_pcm(self, pcm: bytes):
        with self.pcm_lock:
            self.live_pcm_q.extend(pcm)
            if len(self.live_pcm_q) > 8000:
                del self.live_pcm_q[:len(self.live_pcm_q) - 4000]

    def stop_live_pcm_mode(self):
        self.live_pcm_mode = False
        with self.pcm_lock:
            self.live_pcm_q.clear()

    def cur_bits_and_samples(self) -> tuple[int, int]:
        if self.rate_div == 1:
            return 1, 176
        return self.bits, min(self.pkt_samples, (29 * 8) // self.bits)

    def _active_url(self) -> str | None:
        if self.sdr_url:
            return self.sdr_url
        if self.override_input:
            return self.override_input
        return STATIONS[self.station_idx % len(STATIONS)][1]

    def label(self) -> str:
        if self.live_pcm_mode:
            return self.live_pcm_label or "UzeNet Phone"
        if self.sdr_url:
            return self.sdr_label or "WebSDR"
        if self.jukebox_track is not None:
            return self.jukebox_synth.label()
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
        if self.live_pcm_mode:
            if self.ff_proc is not None:
                self.close()
            with self.pcm_lock:
                if len(self.live_pcm_q) >= n:
                    chunk = bytes(self.live_pcm_q[:n])
                    del self.live_pcm_q[:n]
                elif self.live_pcm_q:
                    chunk = bytes(self.live_pcm_q) + bytes([128] * (n - len(self.live_pcm_q)))
                    self.live_pcm_q.clear()
                else:
                    chunk = bytes([128] * n)
            self.last_pcm = chunk
            return list(chunk)
        if self.jukebox_track is not None:
            if self.ff_proc is not None:
                self.close()
            out_jb = self.jukebox_synth.next_pcm(n, rate_hz)
            self.last_pcm = bytes(out_jb)
            return out_jb
        url = self._active_url()
        if url:
            self._ensure_ffmpeg(url, rate_hz)
            with self.pcm_lock:
                if len(self.pcm_q) >= n:
                    chunk = bytes(self.pcm_q[:n])
                    del self.pcm_q[:n]
                    self.last_pcm = chunk
                    return list(chunk)
            if self.sdr_url:
                # Quiet static floor while live SDR stream locks (don't play synth music on NOAA/ATC!)
                noise = bytes(max(0, min(255, 128 + random.randint(-5, 5))) for _ in range(n))
                self.last_pcm = noise
                return list(noise)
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
        self.jukebox_track = None
        self.sdr_url = None
        self.live_pcm_mode = False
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
        self.shot_pal: bytes = b""
        self.shot_fb = bytearray(216 * 72)
        self.shot_active = False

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
                if len(args) == 1 and args[0].upper().startswith("GP"):
                    authed = NETFS.auth.authenticate(args[0], "")
                    if authed:
                        self.user = authed
                        lbl = _usvc.display_user_label(authed)
                        if _usvc.resolve_unos_storage_user(authed):
                            self.drive = "H"
                            self.subdir = ""
                            NETFS.user_root(authed)
                            self._emit_line(f"OK Pass {lbl}: H:/ RW ready")
                        else:
                            self._emit_line(f"OK Pass {lbl}: active")
                    else:
                        self._emit_line("401 Invalid/expired Guest Pass")
                elif len(args) < 2:
                    self._emit_line("Use: login <user> <pass> or login GP-XXXX-XXXX")
                else:
                    authed = NETFS.auth.authenticate(args[0], args[1])
                    if authed:
                        self.user = authed
                        self.drive = "H"
                        self.subdir = ""
                        NETFS.user_root(authed)
                        self._emit_line(f"OK {_usvc.display_user_label(authed)}: H:/ RW ready")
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

    def _quit_tui(self):
        self._send_raw(b"\x06")
        self.emit(b"X")
        self.close()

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
            self.emit(b"X== UzeNet Pkg & UAP Repo ==")
            for name, (desc, _) in PKG_REPO.items():
                self.emit(b"X" + f"{name:7s} {desc}"[:30].encode("ascii"))
            if APPS_DIR.is_dir():
                uaps = sorted(p.stem.lower() for p in APPS_DIR.glob("*.UAP") if p.stat().st_size <= 4096)
                if uaps:
                    self.emit(b"XApps: " + " ".join(uaps[:6])[:23].encode("ascii"))
            self.emit(b"XUse: pkg install <name>")
            self.emit(b"E")
        elif cmd == ord("D"):
            pkg = pl[1:].decode("ascii", "ignore").strip().lower()
            entry = PKG_REPO.get(pkg)
            uap_path = None
            if not entry and APPS_DIR.is_dir():
                cand = APPS_DIR / f"{pkg.upper()}.UAP"
                if cand.is_file() and cand.stat().st_size <= 4096:
                    uap_path = cand
            if not entry and uap_path is None:
                self.emit(b"XUnknown pkg (try pkg list)")
                self.emit(b"E")
                return
            def _do_pkg():
                if entry:
                    for fname, ftype, data in entry[1]:
                        self._send_file(fname, ftype, data)
                        self.file_ack_ev.wait(timeout=2.5)
                elif uap_path is not None:
                    self._send_file(uap_path.name.upper(), FS_TYPE_UAPP, uap_path.read_bytes())
                    self.file_ack_ev.wait(timeout=2.5)
                self.emit(b"X" + f"Installed '{pkg}' to U:/!"[:30].encode("ascii"))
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
                if arg.startswith("A") or arg.startswith("G"):
                    # Over-the-Air UNOS .UAP App Store (STORE.UAP [Apps] tab)
                    uap_list = []
                    if APPS_DIR.is_dir():
                        for fp in sorted(APPS_DIR.glob("*.UAP")):
                            sz = fp.stat().st_size
                            if sz <= 4096:
                                uap_list.append((fp.name.upper(), fp.stem.upper(), sz, fp))
                    if arg.startswith("G"):
                        want = arg[1:].strip().upper()
                        hit = next((u for u in uap_list if u[0] == want or u[1] == want), None)
                        if hit:
                            self._send_file(hit[0], FS_TYPE_UAPP, hit[3].read_bytes(), autorun=True)
                        self.emit(b"E")
                        return
                    body = arg[1:]
                    filt = ""
                    if ":" in body:
                        ps, filt = body.split(":", 1)
                        filt = filt.strip().lower()
                    else:
                        ps = body
                    page = int(ps) if ps.isdigit() else 0
                    if filt:
                        uap_list = [u for u in uap_list if filt in u[0].lower()]
                    per_pg = 6
                    total = len(uap_list)
                    pages = max(1, (total + per_pg - 1) // per_pg)
                    if page >= pages:
                        page = pages - 1
                    self.emit(b"S" + f"{total} {page} {pages}".encode("ascii"))
                    for fn, stem, sz, _fp in uap_list[page * per_pg:(page + 1) * per_pg]:
                        ln = f"{fn}|UAP|{sz}B|0|{stem} ({sz}B)"[:46]
                        self.emit(b"L" + ln.encode("ascii", "ignore"))
                    self.emit(b"E")
                    return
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
        elif cmd == ord("C") and len(pl) >= 9:
            # Start 288x216 2bpp screenshot upload (4B ws palette + 4B tb palette)
            self.shot_pal = bytes(pl[1:9])
            self.shot_fb = bytearray(216 * 72)
            self.shot_active = True
        elif cmd == ord("c") and self.shot_active:
            if len(pl) >= 74:
                y = pl[1]
                if y < 216:
                    self.shot_fb[y * 72:y * 72 + 72] = pl[2:74]
            elif len(pl) == 1:
                self.shot_active = False
                pal_snap = self.shot_pal
                fb_snap = bytes(self.shot_fb)
                usr = self.user
                def _do_shot():
                    _ok, msg = _usvc2.save_unos_screenshot(usr, NETFS, pal_snap[:4], pal_snap[4:8], fb_snap)
                    self._emit_line(msg)
                    self.emit(b"E")
                threading.Thread(target=_do_shot, daemon=True).start()
        elif cmd in (ord("a"), ord("b")) and len(pl) >= 9:
            _usvc13.ASSIST_HUB.on_host_hdr(self, 2 if cmd == ord("b") else 1, pl[1:5], pl[5:9])
        elif cmd == ord("r") and len(pl) >= 74:
            _usvc13.ASSIST_HUB.on_host_row(self, pl[1], pl[2:74])
        elif cmd == ord("q"):
            _usvc13.ASSIST_HUB.close_for_s3(self, "Host stopped sharing")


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
        self.next_id = 1
        self.rooms: list[dict] = []
        self.chat: collections.deque[str] = collections.deque(maxlen=13)
        self.chat.append("[SysOp] Welcome to UzeSpy Matchmaking! (Server 80-Col Dumb TUI)")
        self.chat.append("[SysOp] Press [C] to create a real room or [2] to chat.")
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


# =========================================================================
# Lichess.org Board API + Live TV + Daily Puzzle + Local Chess Engine
# (Drives UNOS Embedded LICHESS.UAP over Stream 4 target "lichess")
# =========================================================================
_CHESS_START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
_CHESS_CHAR_TO_PC = {
    "P": 1, "N": 2, "B": 3, "R": 4, "Q": 5, "K": 6,
    "p": 9, "n": 10, "b": 11, "r": 12, "q": 13, "k": 14,
}
_CHESS_PC_VAL = {0: 0, 1: 100, 2: 320, 3: 330, 4: 500, 5: 900, 6: 20000}
_CHESS_KNIGHT_D = ((-2, -1), (-2, 1), (-1, -2), (-1, 2), (1, -2), (1, 2), (2, -1), (2, 1))
_CHESS_KING_D = ((-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1))
_CHESS_ROOK_D = ((-1, 0), (1, 0), (0, -1), (0, 1))
_CHESS_BISH_D = ((-1, -1), (-1, 1), (1, -1), (1, 1))
_CHESS_PST_CENTER = (
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 5, 8, 10, 10, 8, 5, 0,
    0, 8, 16, 20, 20, 16, 8, 0,
    0, 10, 20, 28, 28, 20, 10, 0,
    0, 10, 20, 28, 28, 20, 10, 0,
    0, 8, 16, 20, 20, 16, 8, 0,
    0, 5, 8, 10, 10, 8, 5, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
)


def _sq_to_uci(sq: int) -> str:
    return chr(ord("a") + (sq & 7)) + str(8 - (sq >> 3))


def _uci_to_sq(s: str) -> int:
    if len(s) < 2:
        return -1
    f = ord(s[0].lower()) - ord("a")
    r = 8 - (ord(s[1]) - ord("0"))
    if 0 <= f < 8 and 0 <= r < 8:
        return r * 8 + f
    return -1


class _ChessBoard:
    """Compact FIDE-accurate chess state & legal move generator (0=a8..63=h1)."""

    def __init__(self, fen: str = _CHESS_START_FEN):
        self.b = [0] * 64
        self.turn = 0       # 0=White, 1=Black
        self.castle = 0x0F  # 1=K, 2=Q, 4=k, 8=q
        self.ep = -1
        self.move_num = 1
        self.last_from = 255
        self.last_to = 255
        self.last_uci = ""
        self.parse_fen(fen)

    def copy(self) -> "_ChessBoard":
        c = _ChessBoard.__new__(_ChessBoard)
        c.b = list(self.b)
        c.turn = self.turn
        c.castle = self.castle
        c.ep = self.ep
        c.move_num = self.move_num
        c.last_from = self.last_from
        c.last_to = self.last_to
        c.last_uci = self.last_uci
        return c

    def parse_fen(self, fen: str):
        parts = fen.strip().split()
        if not parts:
            parts = _CHESS_START_FEN.split()
        self.b = [0] * 64
        sq = 0
        for ch in parts[0]:
            if ch == "/":
                continue
            if "1" <= ch <= "8":
                sq += ord(ch) - ord("0")
            elif ch in _CHESS_CHAR_TO_PC and sq < 64:
                self.b[sq] = _CHESS_CHAR_TO_PC[ch]
                sq += 1
        self.turn = 1 if (len(parts) > 1 and parts[1] == "b") else 0
        cstr = parts[2] if len(parts) > 2 else "-"
        self.castle = (
            (1 if "K" in cstr else 0) | (2 if "Q" in cstr else 0) |
            (4 if "k" in cstr else 0) | (8 if "q" in cstr else 0)
        )
        ep_s = parts[3] if len(parts) > 3 else "-"
        self.ep = _uci_to_sq(ep_s) if ep_s != "-" else -1
        try:
            self.move_num = int(parts[5]) if len(parts) > 5 else 1
        except ValueError:
            self.move_num = 1

    def is_attacked(self, sq: int, by_side: int) -> bool:
        r, c = sq >> 3, sq & 7
        base = 8 if by_side else 0
        # Pawns
        pr = r + (1 if by_side == 0 else -1)
        if 0 <= pr < 8:
            for dc in (-1, 1):
                pc = c + dc
                if 0 <= pc < 8 and self.b[pr * 8 + pc] == (base | 1):
                    return True
        # Knights
        kn = base | 2
        for dr, dc in _CHESS_KNIGHT_D:
            nr, nc = r + dr, c + dc
            if 0 <= nr < 8 and 0 <= nc < 8 and self.b[nr * 8 + nc] == kn:
                return True
        # King
        kg = base | 6
        for dr, dc in _CHESS_KING_D:
            nr, nc = r + dr, c + dc
            if 0 <= nr < 8 and 0 <= nc < 8 and self.b[nr * 8 + nc] == kg:
                return True
        # Rooks / Queens
        rk, qn = base | 4, base | 5
        for dr, dc in _CHESS_ROOK_D:
            nr, nc = r + dr, c + dc
            while 0 <= nr < 8 and 0 <= nc < 8:
                p = self.b[nr * 8 + nc]
                if p:
                    if p == rk or p == qn:
                        return True
                    break
                nr += dr
                nc += dc
        # Bishops / Queens
        bs = base | 3
        for dr, dc in _CHESS_BISH_D:
            nr, nc = r + dr, c + dc
            while 0 <= nr < 8 and 0 <= nc < 8:
                p = self.b[nr * 8 + nc]
                if p:
                    if p == bs or p == qn:
                        return True
                    break
                nr += dr
                nc += dc
        return False

    def in_check(self, side: int) -> bool:
        kg = (8 if side else 0) | 6
        try:
            ksq = self.b.index(kg)
        except ValueError:
            return False
        return self.is_attacked(ksq, side ^ 1)

    def _apply_raw(self, fr: int, to: int, promo: int = 0):
        p = self.b[fr]
        pt = p & 7
        side = 1 if (p & 8) else 0
        self.b[fr] = 0
        # En passant capture
        if pt == 1 and to == self.ep:
            cap_sq = to + (8 if side == 0 else -8)
            if 0 <= cap_sq < 64:
                self.b[cap_sq] = 0
        # Castling rook move
        if pt == 6 and abs((to & 7) - (fr & 7)) == 2:
            if to == 62:
                self.b[63], self.b[61] = 0, 4
            elif to == 58:
                self.b[56], self.b[59] = 0, 4
            elif to == 6:
                self.b[7], self.b[5] = 0, 12
            elif to == 2:
                self.b[0], self.b[3] = 0, 12
        # Promotion
        if pt == 1 and ((side == 0 and (to >> 3) == 0) or (side == 1 and (to >> 3) == 7)):
            pr = promo if 2 <= promo <= 5 else 5
            self.b[to] = (8 if side else 0) | pr
        else:
            self.b[to] = p
        # Update en passant square
        if pt == 1 and abs((to >> 3) - (fr >> 3)) == 2:
            self.ep = (fr + to) >> 1
        else:
            self.ep = -1
        # Update castling rights
        if fr == 60 or to == 60:
            self.castle &= ~3
        if fr == 63 or to == 63:
            self.castle &= ~1
        if fr == 56 or to == 56:
            self.castle &= ~2
        if fr == 4 or to == 4:
            self.castle &= ~12
        if fr == 7 or to == 7:
            self.castle &= ~4
        if fr == 0 or to == 0:
            self.castle &= ~8
        self.last_from = fr
        self.last_to = to
        pr_ch = {2: "n", 3: "b", 4: "r", 5: "q"}.get(promo, "") if (pt == 1 and ((to >> 3) in (0, 7))) else ""
        self.last_uci = _sq_to_uci(fr) + _sq_to_uci(to) + pr_ch
        if self.turn == 1:
            self.move_num = min(255, self.move_num + 1)
        self.turn ^= 1

    def legal_moves(self, only_from: int | None = None) -> list[tuple[int, int, int]]:
        side = self.turn
        moves: list[tuple[int, int, int]] = []
        sq_iter = [only_from] if only_from is not None else range(64)
        for sq in sq_iter:
            if sq < 0 or sq >= 64:
                continue
            p = self.b[sq]
            if not p or ((1 if (p & 8) else 0) != side):
                continue
            pt = p & 7
            r, c = sq >> 3, sq & 7
            cand: list[tuple[int, int]] = []
            if pt == 1:
                dr = -1 if side == 0 else 1
                nr = r + dr
                if 0 <= nr < 8:
                    fwd = nr * 8 + c
                    if self.b[fwd] == 0:
                        if nr in (0, 7):
                            for pr in (5, 4, 3, 2):
                                cand.append((fwd, pr))
                        else:
                            cand.append((fwd, 0))
                            start_r = 6 if side == 0 else 1
                            if r == start_r:
                                fwd2 = (r + 2 * dr) * 8 + c
                                if self.b[fwd2] == 0:
                                    cand.append((fwd2, 0))
                    for dc in (-1, 1):
                        nc = c + dc
                        if 0 <= nc < 8:
                            tsq = nr * 8 + nc
                            tp = self.b[tsq]
                            if (tp and ((1 if (tp & 8) else 0) != side)) or tsq == self.ep:
                                if nr in (0, 7):
                                    for pr in (5, 4, 3, 2):
                                        cand.append((tsq, pr))
                                else:
                                    cand.append((tsq, 0))
            elif pt == 2:
                for dr, dc in _CHESS_KNIGHT_D:
                    nr, nc = r + dr, c + dc
                    if 0 <= nr < 8 and 0 <= nc < 8:
                        tsq = nr * 8 + nc
                        tp = self.b[tsq]
                        if not tp or ((1 if (tp & 8) else 0) != side):
                            cand.append((tsq, 0))
            elif pt in (3, 4, 5):
                dirs = _CHESS_BISH_D if pt == 3 else (_CHESS_ROOK_D if pt == 4 else _CHESS_BISH_D + _CHESS_ROOK_D)
                for dr, dc in dirs:
                    nr, nc = r + dr, c + dc
                    while 0 <= nr < 8 and 0 <= nc < 8:
                        tsq = nr * 8 + nc
                        tp = self.b[tsq]
                        if not tp:
                            cand.append((tsq, 0))
                        else:
                            if (1 if (tp & 8) else 0) != side:
                                cand.append((tsq, 0))
                            break
                        nr += dr
                        nc += dc
            elif pt == 6:
                for dr, dc in _CHESS_KING_D:
                    nr, nc = r + dr, c + dc
                    if 0 <= nr < 8 and 0 <= nc < 8:
                        tsq = nr * 8 + nc
                        tp = self.b[tsq]
                        if not tp or ((1 if (tp & 8) else 0) != side):
                            cand.append((tsq, 0))
                # Castling
                if not self.is_attacked(sq, side ^ 1):
                    if side == 0 and sq == 60:
                        if (self.castle & 1) and self.b[61] == 0 and self.b[62] == 0 and self.b[63] == 4:
                            if not self.is_attacked(61, 1) and not self.is_attacked(62, 1):
                                cand.append((62, 0))
                        if (self.castle & 2) and self.b[59] == 0 and self.b[58] == 0 and self.b[57] == 0 and self.b[56] == 4:
                            if not self.is_attacked(59, 1) and not self.is_attacked(58, 1):
                                cand.append((58, 0))
                    elif side == 1 and sq == 4:
                        if (self.castle & 4) and self.b[5] == 0 and self.b[6] == 0 and self.b[7] == 12:
                            if not self.is_attacked(5, 0) and not self.is_attacked(6, 0):
                                cand.append((6, 0))
                        if (self.castle & 8) and self.b[3] == 0 and self.b[2] == 0 and self.b[1] == 0 and self.b[0] == 12:
                            if not self.is_attacked(3, 0) and not self.is_attacked(2, 0):
                                cand.append((2, 0))
            for tsq, pr in cand:
                nb = self.copy()
                nb._apply_raw(sq, tsq, pr)
                if not nb.in_check(side):
                    moves.append((sq, tsq, pr))
        return moves

    def apply_uci(self, uci: str) -> bool:
        u = uci.strip().lower()
        if len(u) < 4:
            return False
        fr, to = _uci_to_sq(u[0:2]), _uci_to_sq(u[2:4])
        if fr < 0 or to < 0:
            return False
        pr = {"n": 2, "b": 3, "r": 4, "q": 5}.get(u[4], 0) if len(u) >= 5 else 0
        self._apply_raw(fr, to, pr)
        return True

    def apply_san(self, san: str) -> bool:
        s = san.strip().rstrip("+#!?")
        if not s:
            return False
        if s in ("O-O", "0-0"):
            return self.apply_uci("e1g1" if self.turn == 0 else "e8g8")
        if s in ("O-O-O", "0-0-0"):
            return self.apply_uci("e1c1" if self.turn == 0 else "e8c8")
        promo = 0
        if "=" in s:
            s, ps = s.split("=", 1)
            promo = {"N": 2, "B": 3, "R": 4, "Q": 5}.get(ps[:1].upper(), 5)
        pt = 1
        if s and s[0] in "NBRQK":
            pt = {"N": 2, "B": 3, "R": 4, "Q": 5, "K": 6}[s[0]]
            s = s[1:]
        s = s.replace("x", "")
        if len(s) < 2:
            return False
        to_sq = _uci_to_sq(s[-2:])
        if to_sq < 0:
            return False
        dis = s[:-2]
        for fr, to, pr in self.legal_moves():
            if to != to_sq or (self.b[fr] & 7) != pt:
                continue
            if promo and pr != promo:
                continue
            if dis:
                u_fr = _sq_to_uci(fr)
                if not all(ch in u_fr for ch in dis.lower()):
                    continue
            self._apply_raw(fr, to, pr)
            return True
        return False

    def evaluate(self) -> int:
        score = 0
        for sq, p in enumerate(self.b):
            if not p:
                continue
            pt = p & 7
            v = _CHESS_PC_VAL[pt]
            if pt in (1, 2, 3):
                v += _CHESS_PST_CENTER[sq]
                if pt == 1:
                    adv = (6 - (sq >> 3)) if not (p & 8) else ((sq >> 3) - 1)
                    v += adv * 8
            if p & 8:
                score -= v
            else:
                score += v
        return score if self.turn == 0 else -score

    def ai_best_move(self, level: int = 2) -> tuple[int, int, int] | None:
        moves = self.legal_moves()
        if not moves:
            return None
        if level <= 1 and len(moves) > 1:
            random.shuffle(moves)
        depth = 2 if level <= 4 else 2

        def negamax(board: "_ChessBoard", d: int, alpha: int, beta: int) -> int:
            ms = board.legal_moves()
            if not ms:
                return (-15000 - d) if board.in_check(board.turn) else 0
            if d == 0:
                return board.evaluate()
            # Order captures first
            ms.sort(key=lambda m: 1 if board.b[m[1]] else 0, reverse=True)
            best = -30000
            for fr, to, pr in ms:
                nb = board.copy()
                nb._apply_raw(fr, to, pr)
                val = -negamax(nb, d - 1, -beta, -alpha)
                if val > best:
                    best = val
                if val > alpha:
                    alpha = val
                if alpha >= beta:
                    break
            return best

        scored: list[tuple[int, tuple[int, int, int]]] = []
        alpha, beta = -30000, 30000
        moves.sort(key=lambda m: 1 if self.b[m[1]] else 0, reverse=True)
        for m in moves:
            nb = self.copy()
            nb._apply_raw(m[0], m[1], m[2])
            val = -negamax(nb, depth - 1, -beta, -alpha)
            if level <= 2:
                val += random.randint(-40, 40)
            scored.append((val, m))
            if val > alpha:
                alpha = val
        scored.sort(key=lambda x: x[0], reverse=True)
        return scored[0][1]


def _decrypt_lichess_token(value: str, secret: str) -> str | None:
    try:
        ver, nh, ch, th = value.split(":", 3)
        if ver != "v1":
            return None
        nonce, ct, tag = bytes.fromhex(nh), bytes.fromhex(ch), bytes.fromhex(th)
        if len(nonce) != 16:
            return None
        root = secret.encode("utf-8")
        ek = hmac.new(root, b"uzenet-lichess-enc-v1", hashlib.sha256).digest()
        mk = hmac.new(root, b"uzenet-lichess-mac-v1", hashlib.sha256).digest()
        exp = hmac.new(mk, b"tag" + nonce + ct, hashlib.sha256).digest()
        if not hmac.compare_digest(tag, exp):
            return None
        st = bytearray()
        c = 0
        while len(st) < len(ct):
            st.extend(hmac.new(ek, nonce + c.to_bytes(4, "big"), hashlib.sha256).digest())
            c += 1
        return bytes(a ^ b for a, b in zip(ct, st)).decode("utf-8")
    except Exception:
        return None


def _resolve_lichess_token(unos_user: str | None) -> tuple[str | None, str]:
    """Return (bearer_token, lichess_username) for logged-in user or guest account."""
    secret = os.environ.get("UZENET_SESSION_SECRET", "").strip()
    if not secret and os.path.isfile("/etc/uzenet/api.env"):
        try:
            for line in open("/etc/uzenet/api.env", encoding="utf-8", errors="ignore"):
                line = line.strip()
                if line.startswith("UZENET_SESSION_SECRET="):
                    secret = line.split("=", 1)[1].strip().strip("'\"")
                    break
        except Exception:
            pass
    db_path = os.environ.get("UZENET_ACCOUNTS_DB") or "/var/lib/uzenet/accounts.db"
    if not secret or not os.path.isfile(db_path):
        return None, (unos_user or "Guest")[:11]
    try:
        con = sqlite3.connect(db_path, timeout=2.0)
        try:
            row = None
            if unos_user:
                row = con.execute(
                    "SELECT l.lichess_username, l.token_ciphertext "
                    "FROM lichess_accounts l JOIN users u ON u.id = l.user_id "
                    "WHERE lower(u.display_name)=lower(?) AND u.status='active'",
                    (unos_user,),
                ).fetchone()
            if not row:
                row = con.execute(
                    "SELECT lichess_username, token_ciphertext FROM lichess_default_account WHERE id=1"
                ).fetchone()
            if not row:
                gid = int(os.environ.get("LICHESS_GUEST_AI_USER_ID", "3"))
                row = con.execute(
                    "SELECT lichess_username, token_ciphertext FROM lichess_accounts WHERE user_id=?",
                    (gid,),
                ).fetchone()
            if row:
                tok = _decrypt_lichess_token(row[1], secret)
                if tok:
                    return tok, str(row[0] or "uzenet")[:11]
        finally:
            con.close()
    except Exception:
        pass
    return None, (unos_user or "Guest")[:11]


class _LichessSession:
    """Manages one UNOS client's Lichess.org Board API, TV, Daily Puzzle, or Local AI session."""

    def __init__(self, get_user_fn):
        self._get_user = get_user_fn
        self.lock = threading.Lock()
        self.stop_ev = threading.Event()
        self.http_conns: list = []
        self.board = _ChessBoard()
        self.mode = 0        # 0=Menu, 1=Lichess AI, 2=Lichess Human, 3=TV, 4=Puzzle, 5=Local AI
        self.status = 0      # 0=Idle, 1=Seeking/Conn, 2=Play, 3=Check, 4=Win, 5=Loss, 6=Draw, 7=Abort, 8=Solved
        self.my_side = 0     # 0=White, 1=Black
        self.flipped = 0
        self.ai_level = 1
        self.sel_sq = 255
        self.legal_mask = bytearray(8)
        self.wtime = 600
        self.btime = 600
        self.clock_ref = time.monotonic()
        self.game_id = ""
        self.top_name = "Stockfish"
        self.bot_name = "Guest"
        self.msg = "Pick mode on right ->"
        self.puz_sol: list[str] = []
        self.puz_idx = 0
        self.token, self.li_user = _resolve_lichess_token(self._get_user())
        self.bot_name = self.li_user
        self.msg = f"Lichess @{self.li_user}" if self.token else "Offline/TV/Puzzle"

    def _cancel_streams(self):
        self.stop_ev.set()
        for c in list(self.http_conns):
            try:
                c.close()
            except Exception:
                pass
        self.http_conns.clear()

    def close(self):
        self._cancel_streams()

    def _set_sel(self, sq: int):
        self.sel_sq = sq
        self.legal_mask = bytearray(8)
        if 0 <= sq < 64:
            for _fr, to, _pr in self.board.legal_moves(only_from=sq):
                self.legal_mask[to >> 3] |= (1 << (to & 7))

    def _clear_sel(self):
        self.sel_sq = 255
        self.legal_mask = bytearray(8)

    def _live_clocks(self) -> tuple[int, int]:
        wt, bt = self.wtime, self.btime
        if self.status in (2, 3) and self.mode in (1, 2, 3):
            dt = max(0, int(time.monotonic() - self.clock_ref))
            if self.board.turn == 0:
                wt = max(0, wt - dt)
            else:
                bt = max(0, bt - dt)
        return min(65535, max(0, wt)), min(65535, max(0, bt))

    def pack_state(self) -> bytes:
        with self.lock:
            wt, bt = self._live_clocks()
            in_chk = 1 if self.board.in_check(self.board.turn) else 0
            waiting = 1 if (self.status in (2, 3) and self.mode in (1, 2, 5) and self.board.turn != self.my_side) else 0
            flags = (
                (self.my_side & 1) |
                ((self.board.turn & 1) << 1) |
                ((self.flipped & 1) << 2) |
                ((1 if self.token else 0) << 3) |
                (in_chk << 4) |
                (waiting << 5)
            )
            out = bytearray()
            out.extend(struct.pack(
                "<BBBBBBHHBB",
                self.mode & 0xFF,
                self.status & 0xFF,
                flags & 0xFF,
                self.board.last_from & 0xFF,
                self.board.last_to & 0xFF,
                self.sel_sq & 0xFF,
                wt,
                bt,
                self.board.move_num & 0xFF,
                self.ai_level & 0xFF,
            ))
            out.extend(self.legal_mask)
            out.extend(bytes(self.board.b))
            out.extend(self.top_name.encode("ascii", "ignore")[:12].ljust(12, b"\x00"))
            out.extend(self.bot_name.encode("ascii", "ignore")[:12].ljust(12, b"\x00"))
            out.extend(self.msg.encode("ascii", "ignore")[:24].ljust(24, b"\x00"))
            return bytes(out)  # Exact 132 bytes

    def _li_req(self, path: str, method: str = "GET", form: dict | None = None,
                auth: bool = True, timeout: float = 12.0):
        url = f"https://lichess.org{path}"
        hdrs = {"User-Agent": "UNOS-Lichess/1.0"}
        data = None
        if auth and self.token:
            hdrs["Authorization"] = f"Bearer {self.token}"
        if form is not None:
            data = urllib.parse.urlencode(form).encode("ascii")
            hdrs["Content-Type"] = "application/x-www-form-urlencoded"
        return urllib.request.Request(url, data=data, headers=hdrs, method=method)

    def _apply_game_state(self, initial_fen: str, moves_str: str, wtime_ms: int, btime_ms: int, st: str, winner: str = ""):
        nb = _ChessBoard(_CHESS_START_FEN if (not initial_fen or initial_fen == "startpos") else initial_fen)
        for mv in moves_str.split():
            if mv:
                nb.apply_uci(mv)
        self.board = nb
        self.wtime = max(0, int(wtime_ms) // 1000)
        self.btime = max(0, int(btime_ms) // 1000)
        self.clock_ref = time.monotonic()
        self._clear_sel()
        if st in ("started", "created"):
            chk = nb.in_check(nb.turn)
            self.status = 3 if chk else 2
            last = (nb.last_uci + " ") if nb.last_uci else ""
            if nb.turn == self.my_side:
                self.msg = f"{last}CHECK! Move" if chk else f"{last}Your turn"
            else:
                self.msg = f"{last}Opp thinking.."
        elif st in ("mate", "resign", "outoftime"):
            my_col = "white" if self.my_side == 0 else "black"
            won = (winner == my_col) if winner else (nb.turn != self.my_side)
            self.status = 4 if won else 5
            lbl = "Checkmate!" if st == "mate" else ("Timeout!" if st == "outoftime" else "Resigned!")
            self.msg = f"{lbl} {'You win' if won else 'You lose'}"
        elif st in ("draw", "stalemate"):
            self.status = 6
            self.msg = "Draw / Stalemate"
        elif st == "aborted":
            self.status = 7
            self.msg = "Game aborted"

    def _stream_game_loop(self, gid: str, stop_ev: threading.Event):
        init_fen = "startpos"
        try:
            req = self._li_req(f"/api/board/game/stream/{gid}", timeout=90.0)
            resp = urllib.request.urlopen(req, timeout=90.0)
            self.http_conns.append(resp)
            try:
                for raw in resp:
                    if stop_ev.is_set():
                        break
                    line = raw.decode("utf-8", "ignore").strip()
                    if not line:
                        continue
                    try:
                        obj = json.loads(line)
                    except Exception:
                        continue
                    t = obj.get("type", "")
                    with self.lock:
                        if stop_ev.is_set():
                            break
                        if t == "gameFull":
                            init_fen = obj.get("initialFen") or "startpos"
                            w_info = obj.get("white") or {}
                            b_info = obj.get("black") or {}
                            w_nm = w_info.get("name") or (f"Stockfish {w_info.get('aiLevel','')}" if w_info.get("aiLevel") else "White")
                            b_nm = b_info.get("name") or (f"Stockfish {b_info.get('aiLevel','')}" if b_info.get("aiLevel") else "Black")
                            if w_info.get("id", "").lower() == self.li_user.lower() and not b_info.get("id", "").lower() == self.li_user.lower():
                                self.my_side = 0
                            elif b_info.get("id", "").lower() == self.li_user.lower():
                                self.my_side = 1
                            self.flipped = self.my_side
                            self.top_name = (b_nm if self.flipped == 0 else w_nm)[:12]
                            self.bot_name = (w_nm if self.flipped == 0 else b_nm)[:12]
                            st = obj.get("state") or {}
                            self._apply_game_state(
                                init_fen,
                                st.get("moves", ""),
                                st.get("wtime", 600000),
                                st.get("btime", 600000),
                                st.get("status", "started"),
                                st.get("winner", ""),
                            )
                        elif t == "gameState":
                            self._apply_game_state(
                                init_fen,
                                obj.get("moves", ""),
                                obj.get("wtime", self.wtime * 1000),
                                obj.get("btime", self.btime * 1000),
                                obj.get("status", "started"),
                                obj.get("winner", ""),
                            )
                        if self.status in (4, 5, 6, 7):
                            break
            finally:
                try:
                    resp.close()
                except Exception:
                    pass
        except Exception as exc:
            with self.lock:
                if not stop_ev.is_set() and self.status in (1, 2, 3):
                    self.msg = f"Stream err: {str(exc)[:11]}"

    def _start_lichess_ai(self, level: int, col_ch: str):
        self._cancel_streams()
        stop_ev = threading.Event()
        self.stop_ev = stop_ev
        self.token, self.li_user = _resolve_lichess_token(self._get_user())
        with self.lock:
            self.ai_level = max(1, min(8, level))
            self.mode = 1
            self.status = 1
            self.game_id = ""
            self.board = _ChessBoard()
            self._clear_sel()
            self.top_name = f"Stockfish {self.ai_level}"
            self.bot_name = self.li_user
            self.msg = "Starting Lichess AI.."
        if not self.token:
            self._start_local_ai(level, col_ch)
            return

        def _worker():
            col_map = {"W": "white", "B": "black", "R": "random"}
            col = col_map.get(col_ch.upper(), "random")
            try:
                req = self._li_req(
                    "/api/challenge/ai",
                    method="POST",
                    form={"level": str(self.ai_level), "clock.limit": "600", "clock.increment": "5", "color": col},
                    timeout=12.0,
                )
                with urllib.request.urlopen(req, timeout=12.0) as resp:
                    d = json.loads(resp.read().decode("utf-8", "ignore"))
                gid = d.get("id") or ""
                if not gid:
                    raise RuntimeError("No game id")
                with self.lock:
                    if stop_ev.is_set():
                        return
                    self.game_id = gid
                    self.my_side = 1 if d.get("player") == "black" else 0
                    self.flipped = self.my_side
                self._stream_game_loop(gid, stop_ev)
            except Exception as exc:
                with self.lock:
                    if not stop_ev.is_set():
                        self.status = 0
                        self.mode = 0
                        self.msg = f"AI err: {str(exc)[:15]}"

        threading.Thread(target=_worker, daemon=True).start()

    def _start_lichess_human(self, col_ch: str):
        self._cancel_streams()
        stop_ev = threading.Event()
        self.stop_ev = stop_ev
        self.token, self.li_user = _resolve_lichess_token(self._get_user())
        with self.lock:
            self.mode = 2
            self.status = 1
            self.game_id = ""
            self.board = _ChessBoard()
            self._clear_sel()
            self.top_name = "Seeking..."
            self.bot_name = self.li_user
            self.msg = "Seeking 10+5 Rapid..."
        if not self.token:
            with self.lock:
                self.mode = 0
                self.status = 0
                self.msg = "No Lichess token"
            return

        def _worker():
            found_gid = [""]
            existing_ids: set[str] = set()
            ev_ready = threading.Event()

            def _ev_loop():
                try:
                    req = self._li_req("/api/stream/event", timeout=120.0)
                    resp = urllib.request.urlopen(req, timeout=120.0)
                    self.http_conns.append(resp)
                    ev_ready.set()
                    t0 = time.monotonic()
                    try:
                        for raw in resp:
                            if stop_ev.is_set():
                                break
                            line = raw.decode("utf-8", "ignore").strip()
                            if not line:
                                continue
                            obj = json.loads(line)
                            if obj.get("type") == "gameStart":
                                g = obj.get("game") or {}
                                gid = g.get("gameId") or g.get("id") or ""
                                if (time.monotonic() - t0) < 0.8 and not g.get("isMyTurn", False) and gid in existing_ids:
                                    continue
                                if gid:
                                    found_gid[0] = gid
                                    break
                    finally:
                        resp.close()
                except Exception:
                    ev_ready.set()

            t_ev = threading.Thread(target=_ev_loop, daemon=True)
            t_ev.start()
            ev_ready.wait(timeout=3.0)
            if stop_ev.is_set():
                return
            col_map = {"W": "white", "B": "black", "R": "random"}
            form = {"rated": "false", "time": "10", "increment": "5", "variant": "standard", "color": col_map.get(col_ch.upper(), "random")}
            try:
                req = self._li_req("/api/board/seek", method="POST", form=form, timeout=90.0)
                resp = urllib.request.urlopen(req, timeout=90.0)
                self.http_conns.append(resp)
                try:
                    while not stop_ev.is_set() and not found_gid[0]:
                        chunk = resp.read(64)
                        if not chunk:
                            break
                finally:
                    resp.close()
            except Exception as exc:
                if not found_gid[0] and not stop_ev.is_set():
                    with self.lock:
                        self.mode = 0
                        self.status = 0
                        self.msg = f"Seek err: {str(exc)[:13]}"
                    return
            t_ev.join(timeout=2.0)
            if found_gid[0] and not stop_ev.is_set():
                with self.lock:
                    self.game_id = found_gid[0]
                    self.msg = "Matched! Loading..."
                self._stream_game_loop(found_gid[0], stop_ev)

        threading.Thread(target=_worker, daemon=True).start()

    def _start_tv(self):
        self._cancel_streams()
        stop_ev = threading.Event()
        self.stop_ev = stop_ev
        with self.lock:
            self.mode = 3
            self.status = 1
            self.game_id = ""
            self.board = _ChessBoard()
            self._clear_sel()
            self.top_name = "Lichess TV"
            self.bot_name = "Connecting.."
            self.msg = "Tuning Lichess TV..."

        def _worker():
            try:
                req = self._li_req("/api/tv/feed", auth=False, timeout=90.0)
                resp = urllib.request.urlopen(req, timeout=90.0)
                self.http_conns.append(resp)
                try:
                    for raw in resp:
                        if stop_ev.is_set():
                            break
                        line = raw.decode("utf-8", "ignore").strip()
                        if not line:
                            continue
                        try:
                            obj = json.loads(line)
                        except Exception:
                            continue
                        t = obj.get("t", "")
                        d = obj.get("d") or {}
                        with self.lock:
                            if stop_ev.is_set():
                                break
                            if t == "featured":
                                pls = d.get("players") or []
                                w_nm, b_nm = "White", "Black"
                                for pl in pls:
                                    u = pl.get("user") or {}
                                    nm = u.get("name") or "?"
                                    rt = pl.get("rating")
                                    lbl = f"{nm[:8]}" + (f" {rt}" if rt and len(nm) <= 7 else "")
                                    if pl.get("color") == "white":
                                        w_nm = lbl[:12]
                                    else:
                                        b_nm = lbl[:12]
                                self.flipped = 1 if d.get("orientation") == "black" else 0
                                self.top_name = (b_nm if self.flipped == 0 else w_nm)[:12]
                                self.bot_name = (w_nm if self.flipped == 0 else b_nm)[:12]
                                if d.get("fen"):
                                    self.board.parse_fen(d["fen"])
                                    self.board.last_from = 255
                                    self.board.last_to = 255
                                self.status = 2
                                self.clock_ref = time.monotonic()
                                self.msg = "Lichess TV Live!"
                            elif t == "fen":
                                if d.get("fen"):
                                    self.board.parse_fen(d["fen"])
                                lm = d.get("lm") or ""
                                if len(lm) >= 4:
                                    self.board.last_from = _uci_to_sq(lm[0:2])
                                    self.board.last_to = _uci_to_sq(lm[2:4])
                                    self.board.last_uci = lm[:5]
                                if "wc" in d:
                                    self.wtime = int(d["wc"])
                                if "bc" in d:
                                    self.btime = int(d["bc"])
                                self.clock_ref = time.monotonic()
                                self.status = 3 if self.board.in_check(self.board.turn) else 2
                                self.msg = f"TV: {lm} Live" if lm else "Lichess TV Live!"
                finally:
                    resp.close()
            except Exception as exc:
                with self.lock:
                    if not stop_ev.is_set():
                        self.msg = f"TV err: {str(exc)[:15]}"

        threading.Thread(target=_worker, daemon=True).start()

    def _start_puzzle(self):
        self._cancel_streams()
        stop_ev = threading.Event()
        self.stop_ev = stop_ev
        with self.lock:
            self.mode = 4
            self.status = 1
            self.puz_sol = []
            self.puz_idx = 0
            self._clear_sel()
            self.top_name = "Daily Puzzle"
            self.bot_name = self.li_user
            self.msg = "Loading puzzle..."

        def _worker():
            try:
                req = self._li_req("/api/puzzle/daily", auth=False, timeout=10.0)
                with urllib.request.urlopen(req, timeout=10.0) as resp:
                    d = json.loads(resp.read().decode("utf-8", "ignore"))
                puz = d.get("puzzle") or {}
                game = d.get("game") or {}
                pgn = (game.get("pgn") or "").split()
                init_ply = int(puz.get("initialPly", len(pgn) - 1))
                sol = list(puz.get("solution") or [])
                rating = puz.get("rating", 1500)
                nb = _ChessBoard()
                for tok in pgn[:init_ply + 1]:
                    nb.apply_san(tok)
                with self.lock:
                    if stop_ev.is_set():
                        return
                    self.board = nb
                    self.my_side = nb.turn
                    self.flipped = self.my_side
                    self.puz_sol = sol
                    self.puz_idx = 0
                    self.wtime = 0
                    self.btime = 0
                    self.status = 3 if nb.in_check(nb.turn) else 2
                    self.top_name = f"Puz ELO {rating}"
                    self.bot_name = "White" if self.my_side == 0 else "Black"
                    self.msg = f"{'White' if self.my_side == 0 else 'Black'} to win!"
            except Exception as exc:
                with self.lock:
                    if not stop_ev.is_set():
                        self.mode = 0
                        self.status = 0
                        self.msg = f"Puz err: {str(exc)[:14]}"

        threading.Thread(target=_worker, daemon=True).start()

    def _start_local_ai(self, level: int, col_ch: str):
        self._cancel_streams()
        stop_ev = threading.Event()
        self.stop_ev = stop_ev
        side = 0 if col_ch.upper() == "W" else (1 if col_ch.upper() == "B" else random.randint(0, 1))
        with self.lock:
            self.ai_level = max(1, min(8, level))
            self.mode = 5
            self.status = 2
            self.my_side = side
            self.flipped = side
            self.board = _ChessBoard()
            self._clear_sel()
            self.wtime = 600
            self.btime = 600
            self.clock_ref = time.monotonic()
            self.top_name = f"Local AI {self.ai_level}"
            self.bot_name = self.li_user
            self.msg = "Your turn" if side == 0 else "AI thinking..."
        if side == 1:
            self._local_ai_reply(stop_ev)

    def _local_ai_reply(self, stop_ev: threading.Event):
        def _think():
            with self.lock:
                if stop_ev.is_set() or self.mode != 5 or self.status not in (2, 3):
                    return
                bcopy = self.board.copy()
                lv = self.ai_level
            mv = bcopy.ai_best_move(lv)
            with self.lock:
                if stop_ev.is_set() or self.mode != 5:
                    return
                if mv is None:
                    self.status = 4 if self.board.in_check(self.board.turn) else 6
                    self.msg = "Checkmate! You win!" if self.status == 4 else "Stalemate!"
                    return
                self.board._apply_raw(mv[0], mv[1], mv[2])
                self._clear_sel()
                ms = self.board.legal_moves()
                chk = self.board.in_check(self.board.turn)
                if not ms:
                    self.status = 5 if chk else 6
                    self.msg = "Checkmate! AI wins" if chk else "Stalemate!"
                else:
                    self.status = 3 if chk else 2
                    self.msg = f"{self.board.last_uci} {'CHECK!' if chk else 'Your turn'}"

        threading.Thread(target=_think, daemon=True).start()

    def _do_move(self, fr: int, to: int):
        with self.lock:
            if self.status not in (2, 3) or self.mode not in (1, 2, 4, 5):
                return
            if self.board.turn != self.my_side:
                return
            leg = [m for m in self.board.legal_moves(only_from=fr) if m[1] == to]
            if not leg:
                self._clear_sel()
                self.msg = "Illegal move"
                return
            # Auto-queen promotion when pawn reaches last rank
            chosen = next((m for m in leg if m[2] == 5), leg[0])
            uci = _sq_to_uci(chosen[0]) + _sq_to_uci(chosen[1]) + ({2: "n", 3: "b", 4: "r", 5: "q"}.get(chosen[2], ""))
            if self.mode == 4:
                # Daily Puzzle check
                want = self.puz_sol[self.puz_idx] if self.puz_idx < len(self.puz_sol) else ""
                nb = self.board.copy()
                nb._apply_raw(chosen[0], chosen[1], chosen[2])
                is_mate = (not nb.legal_moves()) and nb.in_check(nb.turn)
                if uci == want or is_mate:
                    self.board = nb
                    self._clear_sel()
                    self.puz_idx += 1
                    if self.puz_idx >= len(self.puz_sol) or is_mate:
                        self.status = 8
                        self.msg = "Puzzle Solved! Nice!"
                    else:
                        opp = self.puz_sol[self.puz_idx]
                        self.board.apply_uci(opp)
                        self.puz_idx += 1
                        self.status = 3 if self.board.in_check(self.board.turn) else 2
                        self.msg = f"Good! Opp: {opp}"
                else:
                    self._clear_sel()
                    self.msg = f"Not {uci}! Try again"
                return
            if self.mode == 5:
                self.board._apply_raw(chosen[0], chosen[1], chosen[2])
                self._clear_sel()
                ms = self.board.legal_moves()
                chk = self.board.in_check(self.board.turn)
                if not ms:
                    self.status = 4 if chk else 6
                    self.msg = "Checkmate! You win!" if chk else "Stalemate!"
                else:
                    self.status = 3 if chk else 2
                    self.msg = f"{uci} AI thinking.."
                    self._local_ai_reply(self.stop_ev)
                return
            # Online Lichess game (AI or Human): apply optimistically & POST to Lichess
            gid = self.game_id
            self.board._apply_raw(chosen[0], chosen[1], chosen[2])
            self._clear_sel()
            self.msg = f"Sent {uci}..."

        def _post():
            try:
                req = self._li_req(f"/api/board/game/{gid}/move/{uci}", method="POST", form={}, timeout=8.0)
                with urllib.request.urlopen(req, timeout=8.0) as r:
                    r.read()
            except Exception as exc:
                with self.lock:
                    self.msg = f"Move err: {str(exc)[:12]}"

        threading.Thread(target=_post, daemon=True).start()

    def _do_resign(self):
        with self.lock:
            m, gid = self.mode, self.game_id
            if m in (1, 2) and gid and self.status in (2, 3):
                act = "abort" if self.board.move_num <= 1 else "resign"
                self.msg = f"Sending {act}..."
                def _post():
                    try:
                        req = self._li_req(f"/api/board/game/{gid}/{act}", method="POST", form={}, timeout=6.0)
                        with urllib.request.urlopen(req, timeout=6.0) as r:
                            r.read()
                    except Exception:
                        pass
                threading.Thread(target=_post, daemon=True).start()
            elif m == 5 and self.status in (2, 3):
                self.status = 5
                self.msg = "Resigned"

    def handle_cmd(self, line: str) -> bytes:
        parts = line.strip().split()
        if not parts:
            return self.pack_state()
        op = parts[0].upper()
        if op == "POLL":
            return self.pack_state()
        elif op == "AI":
            lv = int(parts[1]) if len(parts) > 1 and parts[1].isdigit() else 1
            col = parts[2] if len(parts) > 2 else "W"
            self._start_lichess_ai(lv, col)
        elif op == "HUMAN":
            col = parts[1] if len(parts) > 1 else "R"
            self._start_lichess_human(col)
        elif op == "TV":
            self._start_tv()
        elif op == "PUZZLE":
            self._start_puzzle()
        elif op == "LOCAL":
            lv = int(parts[1]) if len(parts) > 1 and parts[1].isdigit() else 2
            col = parts[2] if len(parts) > 2 else "W"
            self._start_local_ai(lv, col)
        elif op == "SEL" and len(parts) > 1 and parts[1].isdigit():
            sq = int(parts[1])
            with self.lock:
                if self.status in (2, 3) and self.mode in (1, 2, 4, 5) and self.board.turn == self.my_side:
                    p = self.board.b[sq] if 0 <= sq < 64 else 0
                    if p and ((1 if (p & 8) else 0) == self.my_side):
                        self._set_sel(sq)
                    else:
                        self._clear_sel()
        elif op == "MOVE" and len(parts) > 2 and parts[1].isdigit() and parts[2].isdigit():
            self._do_move(int(parts[1]), int(parts[2]))
        elif op == "FLIP":
            with self.lock:
                self.flipped ^= 1
                self.top_name, self.bot_name = self.bot_name, self.top_name
        elif op == "RESIGN":
            self._do_resign()
        elif op == "MENU":
            self._cancel_streams()
            with self.lock:
                self.mode = 0
                self.status = 0
                self._clear_sel()
                self.board = _ChessBoard()
                self.flipped = 0
                self.top_name = "Stockfish"
                self.bot_name = self.li_user
                self.msg = f"Lichess @{self.li_user}" if self.token else "Offline/TV/Puzzle"
        return self.pack_state()


class Stream4TelnetSession:
    def __init__(self, emit_fn, s3_ref=None, radio_src=None, push_chat_fn=None):
        self.emit = emit_fn
        self.s3_ref = s3_ref
        self.radio_src = radio_src
        self.push_chat_fn = push_chat_fn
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
        self.lichess: _LichessSession | None = None
        self.portal: _usvc.Portal80Session | None = None
        self.ide80: _usvc.Ide80Session | None = None
        self.bgammon: _usvc.BackgammonSession | None = None
        self.ccheck: _usvc.ChineseCheckersSession | None = None
        self.mac128: _usvc.Mac128Session | None = None
        self.retrovm: _usvc15.RetroVmSession | None = None
        self.youtube: _usvc15.YouTubeSession | None = None
        self.homeassist: _usvc15.HomeAssistSession | None = None
        self.filemgr: _usvc15.FileMgrSession | None = None
        self.netmenu: _usvc15.NetMenuSession | None = None
        self.docs: _usvc15.DocsSession | None = None
        self.notes: _usvc15.NotesSession | None = None
        self.find_svc: _usvc15.FindSession | None = None
        self.print_svc: _usvc15.PrintSession | None = None
        self.profile_svc: _usvc15.ProfileSession | None = None
        self.pkgstore: _usvc15.PkgStoreSession | None = None
        self.weather: _usvc2.WeatherSession | None = None
        self.jukebox: _usvc2.JukeboxSession | None = None
        self.teletext: _usvc2.Teletext80Session | None = None
        self.uzemail: _usvc2.UzeMail80Session | None = None
        self.zfiction: _usvc2.ZFiction80Session | None = None
        self.bbs_dialer: _usvc2.BbsDialer80Session | None = None
        self.netdiag: _usvc8.NetDiagSession | None = None
        self.phone: _usvc8.PhoneSession | None = None
        self.websdr: _usvc8.WebSdrSession | None = None
        self.freedos: _usvc8.FreeDos80Session | None = None
        self.ticker: _usvc9.TickerSession | None = None
        self.uzeide: _usvc9.UzeIde80Session | None = None
        self.books: _usvc10.Books80Session | None = None
        self.podcast: _usvc10.PodcastSession | None = None
        self.pyrepl: _usvc10.PythonRepl80Session | None = None
        self.agent: _usvc11.Agent80Session | None = None
        self.web2: _usvc12.Web2BridgeSession | None = None
        self.calendar: _usvc12.CalendarSession | None = None
        self.vnc: _usvc13.VncAssistSession | None = None
        self.sound: _usvc14.SoundStudioSession | None = None
        self.wb_joined = False

    def _push_mail_unread(self, cnt: int):
        if self.push_chat_fn is not None:
            try:
                self.push_chat_fn(bytes([ord("U"), max(0, min(255, cnt))]))
            except Exception:
                pass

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
        if getattr(self, "lichess", None) is not None:
            self.lichess.close()
            self.lichess = None
        if getattr(self, "wb_joined", False):
            with _usvc.WB_HUB.lock:
                _usvc.WB_HUB.users = max(0, _usvc.WB_HUB.users - 1)
            self.wb_joined = False
        if getattr(self, "mac128", None) is not None:
            self.mac128.close()
            self.mac128 = None
        if getattr(self, "retrovm", None) is not None:
            self.retrovm.close()
            self.retrovm = None
        if getattr(self, "youtube", None) is not None:
            self.youtube.close()
            self.youtube = None
        self.homeassist = None
        self.filemgr = None
        self.netmenu = None
        self.docs = None
        self.notes = None
        self.find_svc = None
        self.print_svc = None
        self.profile_svc = None
        self.pkgstore = None
        if getattr(self, "zfiction", None) is not None:
            self.zfiction.close()
            self.zfiction = None
        if getattr(self, "bbs_dialer", None) is not None:
            self.bbs_dialer.close()
            self.bbs_dialer = None
        if getattr(self, "phone", None) is not None:
            self.phone.close()
            self.phone = None
        if getattr(self, "freedos", None) is not None:
            self.freedos.close()
            self.freedos = None
        if getattr(self, "web2", None) is not None:
            self.web2.close()
            self.web2 = None
        if getattr(self, "vnc", None) is not None:
            self.vnc.close()
            self.vnc = None
        if getattr(self, "sound", None) is not None:
            self.sound.close()
            self.sound = None
        self.calendar = None
        self.netdiag = None
        self.websdr = None
        self.ticker = None
        self.uzeide = None
        self.books = None
        self.podcast = None
        self.pyrepl = None
        self.agent = None
        self.weather = None
        self.jukebox = None
        self.teletext = None
        self.uzemail = None
        self.portal = None
        self.ide80 = None
        self.bgammon = None
        self.ccheck = None
        self.mode = None

    def _tui_user(self) -> str:
        return (self._get_user() or "Guest")[:11]

    def _tui_render(self, full: bool = False):
        user = self._tui_user()
        t_name, bg, fg = UZESPY_THEMES[self.tui_theme % len(UZESPY_THEMES)]
        rows = [""] * 23
        rows[0] = "=" * 80
        rm_live = _usvc.read_live_room_summary()
        rm_tag = f"Room:{rm_live['clients']}on/{rm_live['running_matches']}g" if rm_live["ok"] else "ONLINE"
        hdr = f"  UZESPY HUB (80-Col TUI)  User:{user:<11s}  [{rm_tag}]  [P]ortal"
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
                elif ch == "p":
                    self.mode = "tui_portal"
                    self.portal = _usvc.Portal80Session(self._send_raw, self._get_user, self._quit_tui)
                    self.portal.start()
                    return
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
                "holdem":   "http://127.0.0.1:8092/",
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

            if svc == "holdem":
                pls = obj.get("pl") or []
                vms = obj.get("vm") or []
                comm = str(obj.get("c") or "")[:10]
                out = bytearray([0x02, int(obj.get("r", 0)) & 0xFF])
                out.extend(struct.pack("<H", int(obj.get("p", 0)) & 0xFFFF))
                out.extend(bytes([int(obj.get("a", -1)) & 0xFF, min(4, len(pls)), min(4, len(vms))]))
                out.extend(self._fn_pad(comm, 11))
                out.extend(self._fn_pad(str(obj.get("l", "")), 20))
                for i in range(4):
                    m = vms[i] if i < len(vms) else {}
                    out.extend(self._fn_pad(str(m.get("m", "")), 4))
                    out.extend(self._fn_pad(str(m.get("n", "")), 10))
                for pl in pls[:4]:
                    out.extend(self._fn_pad(str(pl.get("n", "")), 10))
                    out.extend(struct.pack("<HBB", int(pl.get("p", 0)) & 0xFFFF, int(pl.get("b", 0)) & 0xFF, int(pl.get("s", 0)) & 0xFF))
                    out.extend(self._fn_pad(str(pl.get("h", "")), 6))
                    out.extend(self._fn_pad(str(pl.get("m", "")), 8))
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

    def _quit_tui(self):
        self._send_raw(b"\x06")
        self.emit(b"X")
        self.close()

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
            if low == "tui:portal":
                self.mode = "tui_portal"
                self.portal = _usvc.Portal80Session(self._send_raw, self._get_user, self._quit_tui)
                self.emit(b"O")
                self.portal.start()
            elif low == "tui:ide80":
                self.mode = "tui_ide80"
                self.ide80 = _usvc.Ide80Session(self._send_raw, self._get_user, self.s3_ref, PACK_UAPP_PY, APPS_DIR, self._quit_tui)
                self.emit(b"O")
                self.ide80.start()
            elif low == "tui:teletext":
                self.mode = "tui_teletext"
                self.teletext = _usvc2.Teletext80Session(self._send_raw, self._get_user, self._quit_tui, netfs=NETFS, live_fn=_uzenet_api_live, scores_fn=_uzenet_api_scores)
                self.emit(b"O")
                self.teletext.start()
            elif low == "tui:mail":
                self.mode = "tui_mail"
                store = MAIL_STORE or _usvc2.UzeMailStore(SCRIPT_DIR / "unos_fs_data" / "uzemail.db")
                self.uzemail = _usvc2.UzeMail80Session(self._send_raw, self._get_user, self._quit_tui, store, push_unread_fn=self._push_mail_unread)
                self.emit(b"O")
                self.uzemail.start()
            elif low == "tui:zmachine":
                self.mode = "tui_zmachine"
                self.zfiction = _usvc2.ZFiction80Session(self._send_raw, self._get_user, self._quit_tui, netfs=NETFS)
                self.emit(b"O")
                self.zfiction.start()
            elif low == "tui:bbs":
                self.mode = "tui_bbs"
                self.bbs_dialer = _usvc2.BbsDialer80Session(self._send_raw, self._get_user, self._quit_tui)
                self.emit(b"O")
                self.bbs_dialer.start()
            elif low == "weather":
                self.mode = "weather"
                self.weather = _usvc2.WeatherSession(self._send_raw, self._get_user, NETFS)
                self.bbs_line.clear()
                self.emit(b"O")
            elif low == "jukebox":
                self.mode = "jukebox"
                self.jukebox = _usvc2.JukeboxSession(self._send_raw, self.radio_src)
                self.bbs_line.clear()
                self.emit(b"O")
            elif low == "netdiag":
                self.mode = "netdiag"
                self.netdiag = _usvc8.NetDiagSession(self._send_raw, live_fn=_uzenet_api_live, script_dir=SCRIPT_DIR)
                self.bbs_line.clear()
                self.emit(b"O")
            elif low == "phone":
                self.mode = "phone"
                self.phone = _usvc8.PhoneSession(self._send_raw, self._get_user, self.radio_src)
                self.bbs_line.clear()
                self.emit(b"O")
            elif low == "websdr":
                self.mode = "websdr"
                self.websdr = _usvc8.WebSdrSession(self._send_raw, self.radio_src)
                self.bbs_line.clear()
                self.emit(b"O")
            elif low == "tui:freedos":
                self.mode = "tui_freedos"
                self.freedos = _usvc8.FreeDos80Session(self._send_raw, self._get_user, self._quit_tui, netfs=NETFS, script_dir=SCRIPT_DIR)
                self.emit(b"O")
                self.freedos.start()
            elif low == "tui:uzeide":
                self.mode = "tui_uzeide"
                self.uzeide = _usvc9.UzeIde80Session(self._send_raw, self._get_user, self._quit_tui, netfs=NETFS, script_dir=SCRIPT_DIR)
                self.emit(b"O")
                self.uzeide.start()
            elif low == "ticker":
                self.mode = "ticker"
                self.ticker = _usvc9.TickerSession(self._send_raw, self._get_user, NETFS)
                self.bbs_line.clear()
                self.emit(b"O")
            elif low == "tui:books":
                self.mode = "tui_books"
                self.books = _usvc10.Books80Session(self._send_raw, self._get_user, self._quit_tui, netfs=NETFS)
                self.emit(b"O")
                self.books.start()
            elif low == "tui:python":
                self.mode = "tui_python"
                self.pyrepl = _usvc10.PythonRepl80Session(self._send_raw, self._get_user, self._quit_tui, netfs=NETFS)
                self.emit(b"O")
                self.pyrepl.start()
            elif low == "tui:agent":
                self.mode = "tui_agent"
                self.agent = _usvc11.Agent80Session(self._send_raw, self._get_user, self._quit_tui, netfs=NETFS, script_dir=SCRIPT_DIR, mail_store=MAIL_STORE)
                self.emit(b"O")
                self.agent.start()
            elif low == "podcast":
                self.mode = "podcast"
                self.podcast = _usvc10.PodcastSession(self._send_raw, self._get_user, NETFS, self.radio_src)
                self.bbs_line.clear()
                self.emit(b"O")
            elif low == "web2":
                self.mode = "web2"
                self.web2 = _usvc12.Web2BridgeSession(self._send_raw)
                self.bbs_line.clear()
                self.emit(b"O")
            elif low == "calendar":
                self.mode = "calendar"
                self.calendar = _usvc12.CalendarSession(self._send_raw, self._get_user, NETFS)
                self.bbs_line.clear()
                self.emit(b"O")
            elif low == "vnc":
                self.mode = "vnc"
                self.vnc = _usvc13.VncAssistSession(self._send_raw, self._get_user, netfs=NETFS, s3_ref=self.s3_ref)
                self.bbs_line.clear()
                self.emit(b"O")
                self.vnc.on_open()
            elif low == "sound":
                self.mode = "sound"
                self.sound = _usvc14.SoundStudioSession(self._send_raw, self._get_user, netfs=NETFS, radio_src=self.radio_src)
                self.bbs_line.clear()
                self.emit(b"O")
                self.sound.on_open()
            elif low.startswith("tui:"):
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
            elif low == "lichess":
                self.lichess = _LichessSession(self._get_user)
                self.bbs_line.clear()
                self.mode = "lichess"
                self.emit(b"O")
            elif low == "wboard":
                with _usvc.WB_HUB.lock:
                    _usvc.WB_HUB.users += 1
                self.wb_joined = True
                self.bbs_line.clear()
                self.mode = "wboard"
                self.emit(b"O")
            elif low == "bgammon":
                self.bgammon = _usvc.BackgammonSession(self._get_user)
                self.bbs_line.clear()
                self.mode = "bgammon"
                self.emit(b"O")
            elif low == "ccheck":
                self.ccheck = _usvc.ChineseCheckersSession(self._get_user)
                self.bbs_line.clear()
                self.mode = "ccheck"
                self.emit(b"O")
            elif low == "mac128":
                self.mac128 = _usvc.Mac128Session(self._get_user, SCRIPT_DIR, NETFS)
                self.bbs_line.clear()
                self.mode = "mac128"
                self.emit(b"O")
            elif low == "retrovm":
                self.retrovm = _usvc15.RetroVmSession(self._get_user, SCRIPT_DIR, NETFS)
                self.bbs_line.clear()
                self.mode = "retrovm"
                self.emit(b"O")
            elif low == "youtube":
                self.youtube = _usvc15.YouTubeSession(self._get_user, SCRIPT_DIR, NETFS)
                self.bbs_line.clear()
                self.mode = "youtube"
                self.emit(b"O")
            elif low == "homeassist":
                self.homeassist = _usvc15.HomeAssistSession(self._get_user, NETFS)
                self.bbs_line.clear()
                self.mode = "homeassist"
                self.emit(b"O")
            elif low == "filemgr":
                self.filemgr = _usvc15.FileMgrSession(self._get_user, NETFS)
                self.bbs_line.clear()
                self.mode = "filemgr"
                self.emit(b"O")
            elif low == "netmenu":
                self.netmenu = _usvc15.NetMenuSession(self._get_user, self._set_user, NETFS, CHAT_HUB.online_count)
                self.bbs_line.clear()
                self.mode = "netmenu"
                self.emit(b"O")
            elif low == "docs":
                self.docs = _usvc15.DocsSession(self._get_user, NETFS)
                self.bbs_line.clear()
                self.mode = "docs"
                self.emit(b"O")
            elif low == "notes":
                self.notes = _usvc15.NotesSession(self._get_user, NETFS)
                self.bbs_line.clear()
                self.mode = "notes"
                self.emit(b"O")
            elif low == "find":
                self.find_svc = _usvc15.FindSession(self._get_user, NETFS)
                self.bbs_line.clear()
                self.mode = "find"
                self.emit(b"O")
            elif low == "print":
                self.print_svc = _usvc15.PrintSession(self._get_user, NETFS)
                self.bbs_line.clear()
                self.mode = "print"
                self.emit(b"O")
            elif low == "profile":
                self.profile_svc = _usvc15.ProfileSession(self._get_user, NETFS)
                self.bbs_line.clear()
                self.mode = "profile"
                self.emit(b"O")
            elif low == "pkgstore":
                self.pkgstore = _usvc15.PkgStoreSession(pathlib.Path(__file__).resolve().parent, NETFS)
                self.bbs_line.clear()
                self.mode = "pkgstore"
                self.emit(b"O")
            elif low in ("fujinet:lobby", "fujinet:fujitzee", "fujinet:5card", "fujinet:holdem", "fujinet:fujirkle", "fujinet:barrage"):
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
            elif self.mode == "tui_portal" and self.portal is not None:
                self.portal.handle_input(data)
            elif self.mode == "tui_ide80" and self.ide80 is not None:
                self.ide80.handle_input(data)
            elif self.mode == "tui_teletext" and self.teletext is not None:
                self.teletext.handle_input(data)
            elif self.mode == "tui_mail" and self.uzemail is not None:
                self.uzemail.handle_input(data)
            elif self.mode == "tui_zmachine" and self.zfiction is not None:
                self.zfiction.handle_input(data)
            elif self.mode == "tui_bbs" and self.bbs_dialer is not None:
                self.bbs_dialer.handle_input(data)
            elif self.mode == "weather" and self.weather is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self.weather.handle_cmd(ln)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "jukebox" and self.jukebox is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self.jukebox.handle_cmd(ln)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "netdiag" and self.netdiag is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self.netdiag.handle_cmd(ln)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "phone" and self.phone is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self.phone.handle_cmd(ln)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "websdr" and self.websdr is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self.websdr.handle_cmd(ln)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "tui_freedos" and self.freedos is not None:
                self.freedos.handle_input(data)
            elif self.mode == "tui_uzeide" and self.uzeide is not None:
                self.uzeide.handle_input(data)
            elif self.mode == "ticker" and self.ticker is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self.ticker.handle_cmd(ln)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "tui_books" and self.books is not None:
                self.books.handle_input(data)
            elif self.mode == "tui_python" and self.pyrepl is not None:
                self.pyrepl.handle_input(data)
            elif self.mode == "tui_agent" and self.agent is not None:
                self.agent.handle_input(data)
            elif self.mode == "podcast" and self.podcast is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self.podcast.handle_cmd(ln)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "web2" and self.web2 is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self.web2.handle_cmd(ln)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "calendar" and self.calendar is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self.calendar.handle_cmd(ln)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "vnc" and self.vnc is not None:
                self.vnc.on_data(data)
            elif self.mode == "sound" and self.sound is not None:
                self.sound.on_data(data)
            elif self.mode == "wboard":
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(_usvc.WB_HUB.handle_cmd(self._tui_user(), ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "bgammon" and self.bgammon is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.bgammon.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "ccheck" and self.ccheck is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.ccheck.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "mac128" and self.mac128 is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.mac128.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "retrovm" and self.retrovm is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.retrovm.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "youtube" and self.youtube is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.youtube.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "homeassist" and self.homeassist is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.homeassist.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 240:
                        self.bbs_line.append(b)
            elif self.mode == "filemgr" and self.filemgr is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.filemgr.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 240:
                        self.bbs_line.append(b)
            elif self.mode == "netmenu" and self.netmenu is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.netmenu.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "docs" and self.docs is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.docs.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "notes" and self.notes is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.notes.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "find" and self.find_svc is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.find_svc.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "print" and self.print_svc is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            res = self.print_svc.handle_cmd(ln)
                            if res is not None:
                                self._fn_emit_pkt(res)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "profile" and self.profile_svc is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            res = self.profile_svc.handle_cmd(ln)
                            if res is not None:
                                self._fn_emit_pkt(res)
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
            elif self.mode == "pkgstore" and self.pkgstore is not None:
                for b in data:
                    if b in (10, 13):
                        ln = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if ln:
                            self._fn_emit_pkt(self.pkgstore.handle_cmd(ln))
                    elif 32 <= b <= 126 and len(self.bbs_line) < 96:
                        self.bbs_line.append(b)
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
            elif self.mode == "lichess" and self.lichess is not None:
                for b in data:
                    if b in (10, 13):
                        cmd_line = self.bbs_line.decode("ascii", "ignore").strip()
                        self.bbs_line.clear()
                        if cmd_line:
                            sess = self.lichess
                            def _run_li(s: _LichessSession, ln: str):
                                try:
                                    self._fn_emit_pkt(s.handle_cmd(ln))
                                except Exception:
                                    self._fn_emit_pkt(b"")
                            threading.Thread(target=_run_li, args=(sess, cmd_line), daemon=True).start()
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
        self.s4 = Stream4TelnetSession(
            lambda pl: self._enqueue(self.tnet_stream or 4, pl),
            s3_ref=self.s3,
            radio_src=self.src,
            push_chat_fn=lambda pl: self._enqueue(self.chat_stream or 2, pl),
        )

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
            _usvc13.ASSIST_HUB.close_for_s3(self.s3, "Host reconnected")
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
                _push_user_badges(self.s3.user, lambda pl, sid=stream_id: self._enqueue(sid, pl))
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
                if plen >= 1 and payload[0] in (ord("A"), ord("G"), ord("I"), ord("K"), ord("D"), ord("R"), ord("Q"), ord("U"), ord("T"), ord("M"), ord("O"), ord("S"), ord("C")):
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
        s4 = Stream4TelnetSession(
            lambda pl: enqueue(tnet_sid or 4, pl),
            s3_ref=s3,
            radio_src=src,
            push_chat_fn=lambda pl: enqueue(chat_sid or 2, pl),
        )
        try:
            conn.settimeout(5.0)
            req = b""
            while b"\r\n\r\n" not in req and len(req) < 8192:
                chunk = conn.recv(4096)
                if not chunk:
                    return
                req += chunk
            key = None
            cookie_hdr = ""
            req_lines = req.decode("latin1", "ignore").split("\r\n")
            req_path = req_lines[0].split(" ")[1] if (req_lines and len(req_lines[0].split(" ")) >= 2) else "/"
            for line in req_lines:
                low_l = line.lower()
                if low_l.startswith("sec-websocket-key:"):
                    key = line.split(":", 1)[1].strip()
                elif low_l.startswith("cookie:"):
                    cookie_hdr = line.split(":", 1)[1].strip()
            if not key:
                _usvc.handle_files_http(conn, req, NETFS, SCRIPT_DIR)
                return
            accept = base64.b64encode(hashlib.sha1((key + WS_GUID).encode("ascii")).digest()).decode("ascii")
            conn.sendall(
                f"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                f"Sec-WebSocket-Accept: {accept}\r\n\r\n".encode("ascii")
            )
            if req_path.startswith("/assist/ws"):
                print(f"[WS] Remote Assist Web Helper connected {addr}", flush=True)
                _usvc13.handle_assist_ws_client(conn, _ws_recv_frame, _ws_send_frame, self.stop_ev)
                return
            if req_path.startswith("/mic/ws"):
                print(f"[WS] UzeWave Web Mic connected {addr}", flush=True)
                _usvc14.handle_mic_ws_client(conn, _ws_recv_frame, _ws_send_frame, self.stop_ev)
                return
            if req_path.startswith("/print/ws"):
                print(f"[WS] UNOS Print Bridge connected {addr}", flush=True)
                _usvc15.handle_print_ws_client(conn, _ws_recv_frame, _ws_send_frame, self.stop_ev, cookie_hdr, _usvc.verify_uzenet_session_cookie)
                return
            auto_user = _usvc.verify_uzenet_session_cookie(cookie_hdr)
            if auto_user:
                s3.user = auto_user
                s4.sh_user = auto_user
            print(f"[WS] UNOS Hub client connected {addr}" + (f" user={auto_user}" if auto_user else ""), flush=True)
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
                                _push_user_badges(s3.user, lambda pl, s=sid: enqueue(s, pl))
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
                                if len(pl) >= 1 and pl[0] in (ord("A"), ord("G"), ord("I"), ord("K"), ord("D"), ord("R"), ord("Q"), ord("U"), ord("T"), ord("M"), ord("O"), ord("S"), ord("C")):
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
                            is_ra_inj = (cand[0] == 3 and cand[1] and cand[1][0] == ord("I"))
                            if (cand[0] != 3 or is_ra_inj or ws_s3_inflight < 3) and (cand[0] != 4 or ws_s4_inflight < 1):
                                item = cand
                                del out_q[idx]
                                break
                    if item:
                        sid, pl = item[0], item[1]
                        send_ev(sid, UMX_DATA, 0, pl)
                        if sid == 3 and not (pl and pl[0] == ord("I")):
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
            _usvc13.ASSIST_HUB.close_for_s3(s3, "Host disconnected")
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
    global NETFS, MAIL_STORE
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
    MAIL_STORE = _usvc2.UzeMailStore(pathlib.Path(args.fs_root) / "uzemail.db")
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
