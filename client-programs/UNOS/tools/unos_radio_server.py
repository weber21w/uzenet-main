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
import math
import re
import select
import socket
import struct
import subprocess
import threading
import time
import urllib.request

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

FS_TYPE_TXT = 2
FS_TYPE_UAPP = 4
UAPP_KIND_VM = 1
UAPP_KIND_Z80 = 2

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


def compile_tiny_c_to_uapp(src: str, out_name: str) -> bytes:
    cc = TinyCCompiler(src)
    bytecode = cc.compile_program()
    return make_uapp(UAPP_KIND_VM, out_name, bytecode, entry_pc=0)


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
        "  vmasm DEMO.ASM DEMO.UAP\n"
        "  vcc HELLO.C HELLO.UAP\n"
        "  run HELLO.UAP\n"
        "  fs resize 512\n"
        "VM Ops: LDI ADD SUB MULQ\n"
        "  DIVQ AND OR XOR SHL SHR\n"
        "  CMP LD8/16/32 ST8/16/32\n"
        "  BEQ BNE BLT BGE JMP HALT\n"
    )
    return {
        "vcc": (
            "Tiny-C VM compiler + FIB.C",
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


PKG_REPO = build_package_repo()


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


def generate_dithered_net_image() -> list[bytes]:
    """Generate a crisp 96x56 Floyd-Steinberg 2bpp UzeNet globe artwork (56 x 24B rows)."""
    W, H = 96, 56
    buf = [[0.0] * W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            dx = (x - 48.0) / 22.0
            dy = (y - 28.0) / 22.0
            r2 = dx * dx + dy * dy
            if r2 <= 1.0:
                nz = math.sqrt(max(0.0, 1.0 - r2))
                # Lit globe + lat/lon wireframe + continents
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
                # Subtle radial halo + stars
                star = ((x * 53 + y * 97) & 63) == 11
                buf[y][x] = 2.8 if star else max(0.0, 0.55 - 0.25 * r2)
    rows = []
    for y in range(H):
        packed = bytearray(24)
        for x in range(W):
            old = buf[y][x]
            q = max(0, min(3, int(round(old))))
            err = old - q
            if x + 1 < W:
                buf[y][x + 1] += err * 7.0 / 16.0
            if y + 1 < H:
                if x > 0:
                    buf[y + 1][x - 1] += err * 3.0 / 16.0
                buf[y + 1][x] += err * 5.0 / 16.0
                if x + 1 < W:
                    buf[y + 1][x + 1] += err * 1.0 / 16.0
            sh = 6 - ((x & 3) << 1)
            packed[x >> 2] |= (q & 3) << sh
        rows.append(bytes(packed))
    return rows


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
# Stream 3 Handler (Web/Gopher + Image + pkg Repo + Tiny-C `vcc` Compiler)
# =========================================================================
class Stream3Session:
    def __init__(self, emit_fn):
        self.emit = emit_fn  # emit_fn(payload: bytes) queues onto Stream 3
        self.vcc_out_name = "OUT.UAP"
        self.vcc_buf = bytearray()
        self.file_ack_ev = threading.Event()

    def on_ack(self):
        self.file_ack_ev.set()

    def _send_file(self, fname: str, ftype: int, data: bytes):
        self.file_ack_ev.clear()
        self.emit(bytes([ord("F"), ftype]) + fname.encode("ascii", "ignore")[:12])
        for off in range(0, len(data), 28):
            chunk = data[off:off + 28]
            self.emit(b"B" + struct.pack("<H", off) + chunk)
        self.emit(b"Z" + struct.pack("<H", len(data)))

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
            def _do_img():
                for row_i, row_bytes in enumerate(generate_dithered_net_image()):
                    self.emit(bytes([ord("P"), row_i]) + row_bytes)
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
        elif cmd == ord("V"):
            self.vcc_out_name = (pl[1:].decode("ascii", "ignore").strip() or "OUT.UAP")[:12].upper()
            self.vcc_buf.clear()
        elif cmd == ord("W") and len(pl) >= 3:
            off = pl[1] | (pl[2] << 8)
            chunk = pl[3:]
            if off + len(chunk) > len(self.vcc_buf):
                self.vcc_buf.extend(b"\x00" * (off + len(chunk) - len(self.vcc_buf)))
            self.vcc_buf[off:off + len(chunk)] = chunk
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
        self.stop_ev = threading.Event()
        self.out_q = collections.deque()
        self.out_lock = threading.Lock()
        self.chat_cid = None
        self.s3_inflight = 0
        self.s3_last_tx = 0.0
        self.s3 = Stream3Session(lambda pl: self._enqueue(self.web_stream or 3, pl))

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
            self.audio_stream = self.chat_stream = self.web_stream = None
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
            elif svc == UMX_SVC_WEB:
                self.web_stream = stream_id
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
                if plen >= 1 and payload[0] in (ord("A"), ord("G"), ord("I"), ord("K"), ord("D"), ord("R")):
                    self.s3_inflight = 0
                self.s3.handle(payload)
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
            # Sliding-window flow control on Stream 3 (max 3 in-flight < EVQ_CAP=4)
            if now >= next_q:
                if self.s3_inflight >= 3 and (now - self.s3_last_tx) > 1.5:
                    self.s3_inflight = 0
                item = None
                with self.out_lock:
                    if self.out_q:
                        cand = self.out_q[0]
                        if cand[0] != 3 or self.s3_inflight < 3:
                            item = self.out_q.popleft()
                if item:
                    sid, pl = item[0], item[1]
                    self.send(UMX_DATA, sid, UMX_FLAG_UNRELIABLE, 0, pl)
                    if sid == 3:
                        self.s3_inflight += 1
                        self.s3_last_tx = now
                        if pl and pl[0] == ord("Z"):
                            self.s3_inflight = 3  # Wait for post-flash 'A' ACK
                    next_q = now + (0.015 if sid == 3 else 0.025)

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
        audio_sid = chat_sid = web_sid = None
        chat_cid = None
        out_q = collections.deque()
        out_lock = threading.Lock()
        ws_s3_inflight = 0
        ws_s3_last_tx = 0.0

        def enqueue(sid: int, payload: bytes):
            with out_lock:
                out_q.append((sid, payload))

        s3 = Stream3Session(lambda pl: enqueue(web_sid or 3, pl))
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
                            elif svc == UMX_SVC_WEB or sid == 3:
                                web_sid = sid
                        elif sub in (2, 3):  # CLOSE / RESET
                            if sid == audio_sid:
                                audio_sid = None
                            elif sid == chat_sid:
                                chat_sid = None
                            elif sid == web_sid:
                                web_sid = None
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
                                if len(pl) >= 1 and pl[0] in (ord("A"), ord("G"), ord("I"), ord("K"), ord("D"), ord("R")):
                                    ws_s3_inflight = 0
                                s3.handle(pl)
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
                    item = None
                    with out_lock:
                        if out_q:
                            cand = out_q[0]
                            if cand[0] != 3 or ws_s3_inflight < 3:
                                item = out_q.popleft()
                    if item:
                        sid, pl = item[0], item[1]
                        send_ev(sid, UMX_DATA, 0, pl)
                        if sid == 3:
                            ws_s3_inflight += 1
                            ws_s3_last_tx = now
                            if pl and pl[0] == ord("Z"):
                                ws_s3_inflight = 3
                        next_q = now + 0.010
        except Exception:
            pass
        finally:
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
    ap = argparse.ArgumentParser(description="UNOS Multi-Stream UMX1 Hub (Radio, Chat, NTP, Web, Pkg, Tiny-C VCC)")
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=19991, help="UMX1 UDP port (0 to disable)")
    ap.add_argument("--ws-host", default="127.0.0.1")
    ap.add_argument("--ws-port", type=int, default=0, help="WebSocket bridge port (0 to disable)")
    ap.add_argument("--input", default=None, help="Optional override audio file/URL (via ffmpeg)")
    ap.add_argument("--bits", type=int, default=2, choices=[1, 2, 3, 4], help="ADPCM bits/sample (default 2)")
    args = ap.parse_args()

    udp_srv = UmxRadioServer(host=args.host, port=args.port, input_src=args.input, bits=args.bits) if args.port > 0 else None
    ws_srv = WsRadioServer(host=args.ws_host, port=args.ws_port, input_src=args.input, bits=args.bits) if args.ws_port > 0 else None
    if udp_srv:
        print(f"UNOS UMX1 Hub UDP listening on {args.host}:{args.port} (Radio+Chat+NTP+Web+Pkg+VCC)", flush=True)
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
