#!/usr/bin/env python3
"""
Generate UTI-86 (Multi-Model TI Z80 Graphing Calculator) assets:
  1. ti86_io_vm_gen.h       (compiles ti86_io_vm.c via vmcc.py --stack 512)
  2. ti86_os_gen.h          (4 KiB Clean-Room Multi-TI Open OS + compact TI-86/TI-83
                             ROM jump table metadata: supports TI-86, TI-85, TI-83+,
                             TI-84+, TI-83, TI-82; Interactive Calculator + Grapher!)
  3. default/SNAKE86.86P    (Real **TI86** 128x64 wide-screen Snake / 2P Tron Duel!)
  4. default/BLOCKDUD.8XP   (Real **TI83F* 96x64 Block Dude puzzle platformer, 3 levels)
  5. default/PHOENIX8.8XP   (Real **TI83F* 96x64 Phoenix 60 FPS vertical space shooter)
  6. default/FALLDOWN.8XP   (Real **TI83F* 96x64 1P/2P [NET2P] Falldown)
"""
import math
import pathlib
import struct
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
VMCC = REPO / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"

# =============================================================================
# 1. Crisp 5x7 TI Calculator Font (ASCII 0x20..0x5F -> 64 chars x 8 bytes)
# =============================================================================
FONT_5X7 = {
    ' ': [0x00,0x00,0x00,0x00,0x00,0x00,0x00],
    '!': [0x20,0x20,0x20,0x20,0x20,0x00,0x20],
    '"': [0x50,0x50,0x00,0x00,0x00,0x00,0x00],
    '#': [0x50,0xF8,0x50,0x50,0xF8,0x50,0x00],
    '$': [0x20,0x78,0xA0,0x70,0x28,0xF0,0x20],
    '%': [0xC8,0xC8,0x10,0x20,0x40,0x98,0x98],
    '&': [0x40,0xA0,0x40,0xA8,0x90,0x68,0x00],
    "'": [0x20,0x20,0x00,0x00,0x00,0x00,0x00],
    '(': [0x10,0x20,0x40,0x40,0x40,0x20,0x10],
    ')': [0x40,0x20,0x10,0x10,0x10,0x20,0x40],
    '*': [0x00,0xA8,0x70,0xF8,0x70,0xA8,0x00],
    '+': [0x00,0x20,0x20,0xF8,0x20,0x20,0x00],
    ',': [0x00,0x00,0x00,0x00,0x20,0x20,0x40],
    '-': [0x00,0x00,0x00,0xF8,0x00,0x00,0x00],
    '.': [0x00,0x00,0x00,0x00,0x00,0x60,0x60],
    '/': [0x08,0x10,0x10,0x20,0x40,0x40,0x80],
    '0': [0x70,0x88,0x98,0xA8,0xC8,0x88,0x70],
    '1': [0x20,0x60,0x20,0x20,0x20,0x20,0x70],
    '2': [0x70,0x88,0x08,0x30,0x40,0x80,0xF8],
    '3': [0x70,0x88,0x08,0x30,0x08,0x88,0x70],
    '4': [0x10,0x30,0x50,0x90,0xF8,0x10,0x10],
    '5': [0xF8,0x80,0xF0,0x08,0x08,0x88,0x70],
    '6': [0x70,0x80,0xF0,0x88,0x88,0x88,0x70],
    '7': [0xF8,0x08,0x10,0x20,0x20,0x20,0x20],
    '8': [0x70,0x88,0x88,0x70,0x88,0x88,0x70],
    '9': [0x70,0x88,0x88,0x78,0x08,0x10,0x60],
    ':': [0x00,0x60,0x60,0x00,0x60,0x60,0x00],
    ';': [0x00,0x60,0x60,0x00,0x60,0x20,0x40],
    '<': [0x10,0x20,0x40,0x80,0x40,0x20,0x10],
    '=': [0x00,0x00,0xF8,0x00,0xF8,0x00,0x00],
    '>': [0x40,0x20,0x10,0x08,0x10,0x20,0x40],
    '?': [0x70,0x88,0x08,0x30,0x20,0x00,0x20],
    '@': [0x70,0x88,0xA8,0xB8,0xA0,0x80,0x78],
    'A': [0x70,0x88,0x88,0xF8,0x88,0x88,0x88],
    'B': [0xF0,0x88,0x88,0xF0,0x88,0x88,0xF0],
    'C': [0x70,0x88,0x80,0x80,0x80,0x88,0x70],
    'D': [0xE0,0x90,0x88,0x88,0x88,0x90,0xE0],
    'E': [0xF8,0x80,0x80,0xF0,0x80,0x80,0xF8],
    'F': [0xF8,0x80,0x80,0xF0,0x80,0x80,0x80],
    'G': [0x70,0x88,0x80,0xB8,0x88,0x88,0x78],
    'H': [0x88,0x88,0x88,0xF8,0x88,0x88,0x88],
    'I': [0x70,0x20,0x20,0x20,0x20,0x20,0x70],
    'J': [0x38,0x10,0x10,0x10,0x90,0x90,0x60],
    'K': [0x88,0x90,0xA0,0xC0,0xA0,0x90,0x88],
    'L': [0x80,0x80,0x80,0x80,0x80,0x80,0xF8],
    'M': [0x88,0xD8,0xA8,0xA8,0x88,0x88,0x88],
    'N': [0x88,0xC8,0xA8,0x98,0x88,0x88,0x88],
    'O': [0x70,0x88,0x88,0x88,0x88,0x88,0x70],
    'P': [0xF0,0x88,0x88,0xF0,0x80,0x80,0x80],
    'Q': [0x70,0x88,0x88,0x88,0xA8,0x90,0x68],
    'R': [0xF0,0x88,0x88,0xF0,0xA0,0x90,0x88],
    'S': [0x78,0x80,0x80,0x70,0x08,0x08,0xF0],
    'T': [0xF8,0x20,0x20,0x20,0x20,0x20,0x20],
    'U': [0x88,0x88,0x88,0x88,0x88,0x88,0x70],
    'V': [0x88,0x88,0x88,0x88,0x88,0x50,0x20],
    'W': [0x88,0x88,0x88,0xA8,0xA8,0xD8,0x88],
    'X': [0x88,0x88,0x50,0x20,0x50,0x88,0x88],
    'Y': [0x88,0x88,0x50,0x20,0x20,0x20,0x20],
    'Z': [0xF8,0x08,0x10,0x20,0x40,0x80,0xF8],
    '[': [0x70,0x40,0x40,0x40,0x40,0x40,0x70],
    '\\':[0x80,0x40,0x40,0x20,0x10,0x10,0x08],
    ']': [0x70,0x10,0x10,0x10,0x10,0x10,0x70],
    '^': [0x20,0x50,0x88,0x00,0x00,0x00,0x00],
    '_': [0x00,0x00,0x00,0x00,0x00,0x00,0xF8],
}

def make_font_table():
    out = bytearray()
    for code in range(0x20, 0x60):
        rows = FONT_5X7.get(chr(code), FONT_5X7[' '])
        out.extend(rows)
        out.append(0x00)
    return bytes(out)

# =============================================================================
# 2. Clean Two-Pass Z80 Assembler
# =============================================================================
class Z80Asm:
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        self.labels[name] = self.pc

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            elif isinstance(v, str):
                self.buf.extend(v.encode('ascii'))
            else:
                self.buf.append(v & 0xFF)

    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((len(self.buf), 'u16', v))
                self.buf.extend((0, 0))
            else:
                self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))

    def pad_to(self, addr, fill=0x00):
        n = addr - self.pc
        if n < 0:
            raise ValueError(f"pad_to({addr:#x}) overflow at PC={self.pc:#x}")
        self.buf.extend([fill] * n)

    def _u16(self, v):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), 'u16', v))
            self.buf.extend((0, 0))
        else:
            self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))

    def _rel(self, target):
        self.fixups.append((len(self.buf), 'rel', target))
        self.buf.append(0)

    def emit(self, *bs):
        self.buf.extend(b & 0xFF for b in bs)

    def nop(self):   self.emit(0x00)
    def di(self):    self.emit(0xF3)
    def ei(self):    self.emit(0xFB)
    def im1(self):   self.emit(0xED, 0x56)
    def halt(self):  self.emit(0x76)
    def ret(self):   self.emit(0xC9)
    def reti(self):  self.emit(0xED, 0x4D)
    def ret_z(self): self.emit(0xC8)
    def ret_nz(self):self.emit(0xC0)
    def ret_c(self): self.emit(0xD8)
    def ret_nc(self):self.emit(0xD0)
    def ldir(self):  self.emit(0xED, 0xB0)
    def ex_de_hl(self): self.emit(0xEB)
    def cpl(self):   self.emit(0x2F)
    def neg(self):   self.emit(0xED, 0x44)
    def rlca(self):  self.emit(0x07)
    def rrca(self):  self.emit(0x0F)
    def rla(self):   self.emit(0x17)
    def rra(self):   self.emit(0x1F)
    def srl_a(self): self.emit(0xCB, 0x3F)
    def sla_a(self): self.emit(0xCB, 0x27)
    def rr_a(self):  self.emit(0xCB, 0x1F)

    def push_af(self): self.emit(0xF5)
    def push_bc(self): self.emit(0xC5)
    def push_de(self): self.emit(0xD5)
    def push_hl(self): self.emit(0xE5)
    def pop_af(self):  self.emit(0xF1)
    def pop_bc(self):  self.emit(0xC1)
    def pop_de(self):  self.emit(0xD1)
    def pop_hl(self):  self.emit(0xE1)

    def ld_a_n(self, n):  self.emit(0x3E, n)
    def ld_b_n(self, n):  self.emit(0x06, n)
    def ld_c_n(self, n):  self.emit(0x0E, n)
    def ld_d_n(self, n):  self.emit(0x16, n)
    def ld_e_n(self, n):  self.emit(0x1E, n)
    def ld_h_n(self, n):  self.emit(0x26, n)
    def ld_l_n(self, n):  self.emit(0x2E, n)
    def ld_hl_ind_n(self, n): self.emit(0x36, n)

    def ld_bc_nn(self, nn): self.emit(0x01); self._u16(nn)
    def ld_de_nn(self, nn): self.emit(0x11); self._u16(nn)
    def ld_hl_nn(self, nn): self.emit(0x21); self._u16(nn)
    def ld_sp_nn(self, nn): self.emit(0x31); self._u16(nn)

    def ld_a_mem(self, nn): self.emit(0x3A); self._u16(nn)
    def ld_mem_a(self, nn): self.emit(0x32); self._u16(nn)
    def ld_hl_mem(self, nn): self.emit(0x2A); self._u16(nn)
    def ld_mem_hl(self, nn): self.emit(0x22); self._u16(nn)
    def ld_de_mem(self, nn): self.emit(0xED, 0x5B); self._u16(nn)
    def ld_mem_de(self, nn): self.emit(0xED, 0x53); self._u16(nn)

    def ld_a_hl(self): self.emit(0x7E)
    def ld_hl_a(self): self.emit(0x77)
    def ld_a_de(self): self.emit(0x1A)
    def ld_de_a(self): self.emit(0x12)
    def ld_a_bc(self): self.emit(0x0A)
    def ld_bc_a(self): self.emit(0x02)
    def ld_b_a(self):  self.emit(0x47)
    def ld_c_a(self):  self.emit(0x4F)
    def ld_d_a(self):  self.emit(0x57)
    def ld_e_a(self):  self.emit(0x5F)
    def ld_h_a(self):  self.emit(0x67)
    def ld_l_a(self):  self.emit(0x6F)
    def ld_a_b(self):  self.emit(0x78)
    def ld_a_c(self):  self.emit(0x79)
    def ld_a_d(self):  self.emit(0x7A)
    def ld_a_e(self):  self.emit(0x7B)
    def ld_a_h(self):  self.emit(0x7C)
    def ld_a_l(self):  self.emit(0x7D)
    def ld_b_hl(self): self.emit(0x46)
    def ld_c_hl(self): self.emit(0x4E)
    def ld_d_hl(self): self.emit(0x56)
    def ld_e_hl(self): self.emit(0x5E)
    def ld_hl_b(self): self.emit(0x70)
    def ld_hl_c(self): self.emit(0x71)
    def ld_hl_d(self): self.emit(0x72)
    def ld_hl_e(self): self.emit(0x73)

    def inc_a(self):  self.emit(0x3C)
    def dec_a(self):  self.emit(0x3D)
    def inc_b(self):  self.emit(0x04)
    def dec_b(self):  self.emit(0x05)
    def inc_c(self):  self.emit(0x0C)
    def dec_c(self):  self.emit(0x0D)
    def inc_d(self):  self.emit(0x14)
    def dec_d(self):  self.emit(0x15)
    def inc_e(self):  self.emit(0x1C)
    def dec_e(self):  self.emit(0x1D)
    def inc_h(self):  self.emit(0x24)
    def dec_h(self):  self.emit(0x25)
    def inc_l(self):  self.emit(0x2C)
    def dec_l(self):  self.emit(0x2D)
    def inc_hl_ind(self): self.emit(0x34)
    def dec_hl_ind(self): self.emit(0x35)
    def inc_bc(self): self.emit(0x03)
    def dec_bc(self): self.emit(0x0B)
    def inc_de(self): self.emit(0x13)
    def dec_de(self): self.emit(0x1B)
    def inc_hl(self): self.emit(0x23)
    def dec_hl(self): self.emit(0x2B)

    def add_a_n(self, n): self.emit(0xC6, n)
    def add_a_a(self):    self.emit(0x87)
    def add_a_b(self):    self.emit(0x80)
    def add_a_c(self):    self.emit(0x81)
    def add_a_d(self):    self.emit(0x82)
    def add_a_e(self):    self.emit(0x83)
    def add_a_hl(self):   self.emit(0x86)
    def add_hl_bc(self):  self.emit(0x09)
    def add_hl_de(self):  self.emit(0x19)
    def add_hl_hl(self):  self.emit(0x29)
    def sbc_hl_de(self):  self.emit(0xED, 0x52)
    def sbc_hl_bc(self):  self.emit(0xED, 0x42)
    def sub_n(self, n):   self.emit(0xD6, n)
    def sub_b(self):      self.emit(0x90)
    def sub_c(self):      self.emit(0x91)
    def sub_d(self):      self.emit(0x92)
    def sub_e(self):      self.emit(0x93)
    def sub_hl(self):     self.emit(0x96)
    def and_n(self, n):   self.emit(0xE6, n)
    def and_b(self):      self.emit(0xA0)
    def and_c(self):      self.emit(0xA1)
    def and_hl(self):     self.emit(0xA6)
    def or_a(self):       self.emit(0xB7)
    def or_b(self):       self.emit(0xB0)
    def or_c(self):       self.emit(0xB1)
    def or_d(self):       self.emit(0xB2)
    def or_e(self):       self.emit(0xB3)
    def or_h(self):       self.emit(0xB4)
    def or_l(self):       self.emit(0xB5)
    def or_hl(self):      self.emit(0xB6)
    def or_n(self, n):    self.emit(0xF6, n)
    def xor_a(self):      self.emit(0xAF)
    def xor_b(self):      self.emit(0xA8)
    def xor_hl(self):     self.emit(0xAE)
    def xor_n(self, n):   self.emit(0xEE, n)
    def cp_n(self, n):    self.emit(0xFE, n)
    def cp_b(self):       self.emit(0xB8)
    def cp_c(self):       self.emit(0xB9)
    def cp_d(self):       self.emit(0xBA)
    def cp_e(self):       self.emit(0xBB)
    def cp_h(self):       self.emit(0xBC)
    def cp_hl(self):      self.emit(0xBE)
    def bit_a(self, b):   self.emit(0xCB, 0x47 | ((b & 7) << 3))
    def bit_b(self, b):   self.emit(0xCB, 0x40 | ((b & 7) << 3))
    def bit_c(self, b):   self.emit(0xCB, 0x41 | ((b & 7) << 3))
    def bit_d(self, b):   self.emit(0xCB, 0x42 | ((b & 7) << 3))
    def bit_e(self, b):   self.emit(0xCB, 0x43 | ((b & 7) << 3))
    def bit_hl(self, b):  self.emit(0xCB, 0x46 | ((b & 7) << 3))

    def out_n_a(self, p): self.emit(0xD3, p)
    def in_a_n(self, p):  self.emit(0xDB, p)
    def out_c_a(self):    self.emit(0xED, 0x79)

    def jp(self, t):      self.emit(0xC3); self._u16(t)
    def jp_z(self, t):    self.emit(0xCA); self._u16(t)
    def jp_nz(self, t):   self.emit(0xC2); self._u16(t)
    def jp_c(self, t):    self.emit(0xDA); self._u16(t)
    def jp_nc(self, t):   self.emit(0xD2); self._u16(t)
    def jp_hl(self):      self.emit(0xE9)
    def call(self, t):    self.emit(0xCD); self._u16(t)
    def call_z(self, t):  self.emit(0xCC); self._u16(t)
    def call_nz(self, t): self.emit(0xC4); self._u16(t)
    def call_c(self, t):  self.emit(0xDC); self._u16(t)
    def call_nc(self, t): self.emit(0xD4); self._u16(t)
    def jr(self, t):      self.emit(0x18); self._rel(t)
    def jr_z(self, t):    self.emit(0x28); self._rel(t)
    def jr_nz(self, t):   self.emit(0x20); self._rel(t)
    def jr_c(self, t):    self.emit(0x38); self._rel(t)
    def jr_nc(self, t):   self.emit(0x30); self._rel(t)
    def djnz(self, t):    self.emit(0x10); self._rel(t)
    def rst(self, vec):   self.emit(0xC7 | (vec & 0x38))

    def bcall(self, cid):
        self.rst(0x28)
        self.dw(cid)

    def build(self, size=None, fill=0x00):
        out = bytearray(self.buf)
        for off, kind, expr in self.fixups:
            if expr not in self.labels:
                raise KeyError(f"Undefined label: {expr}")
            val = self.labels[expr]
            if kind == 'u16':
                out[off]     = val & 0xFF
                out[off + 1] = (val >> 8) & 0xFF
            elif kind == 'rel':
                delta = val - (self.org + off + 1)
                if delta < -128 or delta > 127:
                    raise ValueError(f"JR out of range to {expr}: {delta}")
                out[off] = delta & 0xFF
        if size is not None:
            if len(out) > size:
                raise ValueError(f"Binary {len(out)} B exceeds {size} B")
            out.extend([fill] * (size - len(out)))
        return bytes(out)

# =============================================================================
# 3. Official TI File Packers (.8XP for TI-83+/84+, .86P for TI-86!)
# =============================================================================
def pack_8xp(prog_name, z80_code, comment="UTI-86 Open TI-83+ Game"):
    """Wrap raw Z80 code (origin $9D95) in an authentic TI-83 Plus .8XP file."""
    body = bytes([0xBB, 0x6D]) + z80_code
    var_data = struct.pack("<H", len(body)) + body
    name8 = prog_name.upper()[:8].encode("ascii").ljust(8, b"\x00")
    entry = (struct.pack("<HHB", 0x000D, len(var_data), 0x06) + name8
             + bytes([0, 0]) + struct.pack("<H", len(var_data)) + var_data)
    cmt42 = comment[:42].encode("ascii").ljust(42, b"\x00")
    hdr = b"**TI83F*" + bytes([0x1A, 0x0A, 0x00]) + cmt42 + struct.pack("<H", len(entry))
    chk = sum(entry) & 0xFFFF
    return hdr + entry + struct.pack("<H", chk)

def pack_86p(prog_name, z80_code, comment="UTI-86 Open TI-86 Game"):
    """Wrap raw Z80 code (origin $D748) in an authentic TI-86 .86P file."""
    # TI-86 ASM program body: [u16 body_len] + 0x8E 0x28 (AsmComp token) + z80_code
    body = bytes([0x8E, 0x28]) + z80_code
    var_data = struct.pack("<H", len(body)) + body
    name_b = prog_name.upper()[:8].encode("ascii")
    name8 = name_b.ljust(8, b" ")
    # TI-86 variable entry header (16 bytes):
    #   [u16 0x000C][u16 var_data_len][u8 type=0x12 Program][u8 name_len][8B name][u16 var_data_len]
    entry = (struct.pack("<HHBB", 0x000C, len(var_data), 0x12, len(name_b))
             + name8 + struct.pack("<H", len(var_data)) + var_data)
    cmt42 = comment[:42].encode("ascii").ljust(42, b"\x00")
    hdr = b"**TI86**" + bytes([0x1A, 0x0A, 0x00]) + cmt42 + struct.pack("<H", len(entry))
    chk = sum(entry) & 0xFFFF
    return hdr + entry + struct.pack("<H", chk)

# =============================================================================
# Standard Multi-TI RAM, BCALL, TI-86 ROM Call & Ion Addresses
# =============================================================================
PLOT_SSCREEN = 0x9340  # TI-83+ 96x64 buffer (768 B, 12 B/row)
TI86_VRAM    = 0xFC00  # TI-85/86 128x64 live memory-mapped LCD (1024 B, 16 B/row)
ION_VECTORS  = 0x966E  # Standard Ion library jump table!
ION_VERSION  = 0x966E
ION_RANDOM   = 0x9671
ION_PUTSPR   = 0x9674
ION_LARGESPR = 0x9677
ION_GETPIXEL = 0x967A
ION_FASTCOPY = 0x967D

USER_MEM_83P = 0x9D95  # TI-83+/84+ .8XP AsmPrgm entry (magic 0xBB 0x6D @ $9D93)
USER_MEM_83  = 0x9327  # TI-83 .83P entry (magic 0xBB 0x6D @ $9325)
USER_MEM_86  = 0xD748  # TI-86 .86P _asm_exec_ram entry (magic 0x8E 0x28 @ $D746)
PROG_MAG_83P = 0x9D93
PROG_MAG_83  = 0x9325
PROG_MAG_86  = 0xD746

# OS scratch variables in $C000-$C0FF (valid in ALL 6 models!)
# Note: On TI-83+/84+/83/82 $C000-$EFFF mirrors $8000-$AFFF (SLOT_RAM 0..12287),
# and on TI-85/86 $C000-$EFFF IS SLOT_RAM 0..12287! Using $C44B/$C500 works uniformly on ALL 6!
CUR_ROW      = 0xC44B  # 0..7 (also alias $844B on TI-83+!)
CUR_COL      = 0xC44C  # 0..20 (16 on 83+, 21 on 86)
TICK_CNT     = 0xC500
RNG_LO       = 0xC502
RNG_HI       = 0xC503
OS_MODEL     = 0xC504  # 0=TI-86, 1=TI-85, 2=TI-83+, 3=TI-84+, 4=TI-83, 5=TI-82
OS_WIDE      = 0xC505  # 1 if 128x64 (TI-85/86), 0 if 96x64 (TI-82/83/83+/84+)
OS_SPK_PORT  = 0xC506  # 0x07 on TI-85/86, 0x00 on TI-82/83/83+/84+
CALC_MODE    = 0xC510  # 0=CALC, 1=GRAPH
CALC_ACC_LO  = 0xC512
CALC_ACC_HI  = 0xC513
CALC_OP1_LO  = 0xC514
CALC_OP1_HI  = 0xC515
CALC_OP      = 0xC516  # 0=none, 1='+', 2='-', 3='*', 4='/'
CALC_ANS_LO  = 0xC518
CALC_ANS_HI  = 0xC519
CALC_HAS_IN  = 0xC51A
CALC_GRAPH_F = 0xC51B  # 0..3 function index
CALC_TRACE_X = 0xC51C  # 0..95 or 0..127
CALC_PREV_K  = 0xC51D

# Standard TI-83+ BCALL IDs (RST 28h)
BC_CLRLCD    = 0x4540
BC_GRBUFCLR  = 0x4BD0
BC_GRBUFCPY  = 0x486A
BC_PUTS      = 0x450A
BC_PUTC      = 0x4504
BC_VPUTS     = 0x4561  # Draw string into buffer without extra LCD copy!
BC_VPUTC     = 0x455E  # Draw char into buffer without extra LCD copy!
BC_NEWLINE   = 0x452E
BC_HOMEUP    = 0x4558
BC_DISPHL    = 0x4507
BC_GETKEY    = 0x4972
BC_GETCSC    = 0x4018
BC_RUNINDOFF = 0x4570
BC_BEEP      = 0x4F01  # A=delay, B=half-cycles -> model-appropriate link audio!
BC_DISPHL_B  = 0x4F02  # Draw unsigned HL into buffer without extra LCD copy!

# Authentic TI-86 ROM call addresses (installed into Flash page 4/5 jump table!)
TI86_CLRLCD   = 0x4A7E
TI86_CLRSCRN  = 0x4A82
TI86_HOMEUP   = 0x4A95
TI86_PUTS     = 0x4A37
TI86_PUTC     = 0x4A2B
TI86_NEWLINE  = 0x4A5F
TI86_DISPHL   = 0x4A33
TI86_GETKEY   = 0x55AA
TI86_GETKY    = 0x5371
TI86_RUNINDOF = 0x4AB1
TI86_BEEP     = 0x4F01
TI86_RANDOM   = 0x4F04
TI86_PUTSPR   = 0x4F07
TI86_SETPX    = 0x4F0A
TI86_CLRPX    = 0x4F0D
TI86_GETPX    = 0x4F10

# =============================================================================
# 4. Clean-Room 4 KiB Multi-TI Open OS (TI-86/85 128x64 + TI-82/83/83+/84+ 96x64!)
# =============================================================================
def build_open_ti_os():
    a = Z80Asm(0x0000)

    # $0000: Reset
    a.di()
    a.jp("boot")

    # $0008: RST 08h -> Fast LCD copy (no-op on TI-85/86 since $FC00 is live!)
    a.pad_to(0x0008)
    a.jp("os_grbufcpy")

    # $0028: RST 28h -> Authentic TI-83 Plus BCALL dispatcher!
    a.pad_to(0x0028)
    a.jp("bcall_dispatch")

    # $0038: IM 1 Timer IRQ Handler (~120 Hz)
    a.pad_to(0x0038)
    a.push_af()
    a.ld_a_mem(TICK_CNT)
    a.inc_a()
    a.ld_mem_a(TICK_CNT)
    # Acknowledge Timer IRQ via Port $03 toggle (keep LCD ON bit 3 = 1 on TI-85/86!)
    a.ld_a_n(0x08)
    a.out_n_a(0x03)
    a.ld_a_n(0x0B)
    a.out_n_a(0x03)
    a.pop_af()
    a.ei()
    a.reti()

    # $0060: Main Boot
    a.pad_to(0x0060)
    a.label("boot")
    a.in_a_n(0x17)          # Read active calc_model (0..5) from VM
    a.ld_mem_a(OS_MODEL)
    a.cp_n(2)               # 0=TI-86, 1=TI-85 -> wide 128x64!
    a.jr_nc("boot_narrow")
    # TI-86 / TI-85 init:
    a.ld_sp_nn(0xFBFE)      # Stack right below $FC00 LCD!
    a.ld_a_n(1); a.ld_mem_a(OS_WIDE)
    a.ld_a_n(0x07); a.ld_mem_a(OS_SPK_PORT)
    a.ld_a_n(0x3C); a.out_n_a(0x00)  # LCD base = $FC00
    a.ld_a_n(0x0B); a.out_n_a(0x03)  # LCD ON + Timer IRQ enable
    a.jr("boot_common")

    a.label("boot_narrow")
    # TI-83+ / TI-84+ / TI-83 / TI-82 init:
    a.ld_sp_nn(0xBFE0)
    a.xor_a(); a.ld_mem_a(OS_WIDE)
    a.ld_mem_a(OS_SPK_PORT)          # Port $00 link speaker
    # T6A04 LCD init: 8-bit, Display ON, Y-inc, contrast 32
    a.ld_a_n(0x01); a.out_n_a(0x10)
    a.ld_a_n(0x03); a.out_n_a(0x10)
    a.ld_a_n(0x05); a.out_n_a(0x10)
    a.ld_a_n(0xE0); a.out_n_a(0x10)
    a.ld_a_n(0x0B); a.out_n_a(0x03)  # Timer 1 IRQ enable
    # Install Ion Vector Jump Table at $966E
    a.ld_hl_nn("ion_table_rom")
    a.ld_de_nn(ION_VECTORS)
    a.ld_bc_nn(24)
    a.ldir()

    a.label("boot_common")
    a.im1()
    a.ld_hl_nn(0xACE1); a.ld_mem_hl(RNG_LO)
    a.call("os_clrlcd")
    a.ei()

    # Auto-launch loaded program based on model & magic header!
    a.ld_a_mem(OS_WIDE)
    a.or_a()
    a.jr_z("chk_83_prog")
    # TI-86/85: check 0x8E, 0x28 at $D746 -> call $D748!
    a.ld_a_mem(PROG_MAG_86)
    a.cp_n(0x8E); a.jr_nz("calc_boot")
    a.ld_a_mem(PROG_MAG_86 + 1)
    a.cp_n(0x28); a.jr_nz("calc_boot")
    a.call(USER_MEM_86)
    a.jp("calc_boot")

    a.label("chk_83_prog")
    # TI-83+/84+: check 0xBB, 0x6D at $9D93 -> call $9D95!
    a.ld_a_mem(PROG_MAG_83P)
    a.cp_n(0xBB); a.jr_nz("chk_83_old")
    a.ld_a_mem(PROG_MAG_83P + 1)
    a.cp_n(0x6D); a.jr_nz("chk_83_old")
    a.call(USER_MEM_83P)
    a.jp("calc_boot")

    a.label("chk_83_old")
    # TI-83: check 0xBB, 0x6D at $9325 -> call $9327!
    a.ld_a_mem(PROG_MAG_83)
    a.cp_n(0xBB); a.jr_nz("calc_boot")
    a.ld_a_mem(PROG_MAG_83 + 1)
    a.cp_n(0x6D); a.jr_nz("calc_boot")
    a.call(USER_MEM_83)

    # -------------------------------------------------------------------------
    # Interactive Multi-Model Scientific & Graphing Calculator
    # -------------------------------------------------------------------------
    a.label("calc_boot")
    a.xor_a()
    a.ld_mem_a(CALC_MODE)
    a.ld_mem_a(CALC_OP)
    a.ld_mem_a(CALC_HAS_IN)
    a.ld_mem_a(CALC_GRAPH_F)
    a.ld_mem_a(CALC_PREV_K)
    a.ld_a_mem(OS_WIDE); a.or_a()
    a.ld_a_n(48); a.jr_z("tr_set")
    a.ld_a_n(64)
    a.label("tr_set")
    a.ld_mem_a(CALC_TRACE_X)
    a.ld_hl_nn(0)
    a.ld_mem_hl(CALC_ACC_LO)
    a.ld_mem_hl(CALC_OP1_LO)
    a.ld_mem_hl(CALC_ANS_LO)
    a.call("calc_redraw")

    a.label("calc_loop")
    a.halt()
    a.call("os_getcsc")
    a.ld_b_a()
    a.ld_a_mem(CALC_PREV_K)
    a.cp_b()
    a.jr_z("calc_loop")
    a.ld_a_b()
    a.ld_mem_a(CALC_PREV_K)
    a.or_a()
    a.jr_z("calc_loop")

    # Key beep!
    a.push_af()
    a.ld_a_n(32); a.ld_b_n(12); a.call("os_beep")
    a.pop_af()

    # GRAPH (0x31) or Y= (0x35) -> toggle Grapher!
    a.cp_n(0x31); a.jp_z("toggle_graph")
    a.cp_n(0x35); a.jp_z("toggle_graph")

    a.ld_b_a()
    a.ld_a_mem(CALC_MODE)
    a.or_a()
    a.jp_nz("graph_key")
    a.ld_a_b()

    a.cp_n(0x0F); a.jp_z("calc_clear")  # CLEAR
    a.cp_n(0x38); a.jp_z("calc_del")    # DEL
    a.cp_n(0x09); a.jp_z("calc_enter")  # ENTER
    a.cp_n(0x0A); a.jp_z("op_add")      # +
    a.cp_n(0x0B); a.jp_z("op_sub")      # -
    a.cp_n(0x0C); a.jp_z("op_mul")      # *
    a.cp_n(0x0D); a.jp_z("op_div")      # /
    a.cp_n(0x2D); a.jp_z("op_sq")       # x^2

    # Digits 0..9
    a.ld_hl_nn("digit_csc_tbl")
    a.ld_c_n(0)
    a.label("dig_find")
    a.cp_hl(); a.jr_z("dig_hit")
    a.inc_hl(); a.inc_c()
    a.ld_b_a(); a.ld_a_c(); a.cp_n(10); a.ld_a_b()
    a.jr_nz("dig_find")
    a.jp("calc_loop")

    a.label("dig_hit")
    a.ld_hl_mem(CALC_ACC_LO)
    a.ld_de_nn(6500)
    a.or_a(); a.sbc_hl_de()
    a.jp_nc("calc_loop")
    a.ld_hl_mem(CALC_ACC_LO)
    a.push_bc()
    a.add_hl_hl()
    a.ld_a_h(); a.ld_d_a(); a.ld_a_l(); a.ld_e_a()
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_de()
    a.pop_bc()
    a.ld_b_n(0); a.add_hl_bc()
    a.ld_mem_hl(CALC_ACC_LO)
    a.ld_a_n(1); a.ld_mem_a(CALC_HAS_IN)
    a.call("calc_redraw")
    a.jp("calc_loop")

    a.label("calc_clear")
    a.ld_hl_nn(0); a.ld_mem_hl(CALC_ACC_LO); a.ld_mem_hl(CALC_OP1_LO)
    a.xor_a(); a.ld_mem_a(CALC_OP); a.ld_mem_a(CALC_HAS_IN)
    a.call("calc_redraw")
    a.jp("calc_loop")

    a.label("calc_del")
    a.ld_hl_mem(CALC_ACC_LO); a.ld_de_nn(10); a.call("div_hl_de")
    a.ld_mem_hl(CALC_ACC_LO)
    a.call("calc_redraw")
    a.jp("calc_loop")

    for lbl, code in [("op_add", 1), ("op_sub", 2), ("op_mul", 3), ("op_div", 4)]:
        a.label(lbl); a.ld_a_n(code); a.jp("set_op")

    a.label("set_op")
    a.ld_mem_a(CALC_OP)
    a.ld_a_mem(CALC_HAS_IN); a.or_a(); a.jr_nz("use_acc_as_op1")
    a.ld_hl_mem(CALC_ANS_LO); a.jr("store_op1")
    a.label("use_acc_as_op1")
    a.ld_hl_mem(CALC_ACC_LO)
    a.label("store_op1")
    a.ld_mem_hl(CALC_OP1_LO)
    a.ld_hl_nn(0); a.ld_mem_hl(CALC_ACC_LO)
    a.xor_a(); a.ld_mem_a(CALC_HAS_IN)
    a.call("calc_redraw")
    a.jp("calc_loop")

    a.label("op_sq")
    a.ld_hl_mem(CALC_ACC_LO)
    a.ld_a_mem(CALC_HAS_IN); a.or_a(); a.jr_nz("sq_go")
    a.ld_hl_mem(CALC_ANS_LO)
    a.label("sq_go")
    a.ld_a_h(); a.ld_d_a(); a.ld_a_l(); a.ld_e_a()
    a.call("mul_hl_de")
    a.ld_mem_hl(CALC_ANS_LO)
    a.ld_hl_nn(0); a.ld_mem_hl(CALC_ACC_LO)
    a.xor_a(); a.ld_mem_a(CALC_OP); a.ld_mem_a(CALC_HAS_IN)
    a.call("calc_redraw")
    a.jp("calc_loop")

    a.label("calc_enter")
    a.ld_a_mem(CALC_OP); a.or_a(); a.jr_nz("eval_op")
    a.ld_hl_mem(CALC_ACC_LO); a.jr("eval_done")
    a.label("eval_op")
    a.ld_hl_mem(CALC_OP1_LO); a.ld_de_mem(CALC_ACC_LO)
    a.cp_n(1); a.jr_nz("not_add"); a.add_hl_de(); a.jr("eval_done")
    a.label("not_add")
    a.cp_n(2); a.jr_nz("not_sub"); a.or_a(); a.sbc_hl_de(); a.jr("eval_done")
    a.label("not_sub")
    a.cp_n(3); a.jr_nz("not_mul"); a.call("mul_hl_de"); a.jr("eval_done")
    a.label("not_mul")
    a.call("div_hl_de")
    a.label("eval_done")
    a.ld_mem_hl(CALC_ANS_LO)
    a.ld_hl_nn(0); a.ld_mem_hl(CALC_ACC_LO)
    a.xor_a(); a.ld_mem_a(CALC_OP); a.ld_mem_a(CALC_HAS_IN)
    a.call("calc_redraw")
    a.jp("calc_loop")

    a.label("toggle_graph")
    a.ld_a_mem(CALC_MODE); a.xor_n(1); a.ld_mem_a(CALC_MODE)
    a.call("calc_redraw")
    a.jp("calc_loop")

    a.label("graph_key")
    a.ld_a_b()
    a.cp_n(0x0F); a.jr_nz("gk_not_clr")
    a.xor_a(); a.ld_mem_a(CALC_MODE); a.call("calc_redraw"); a.jp("calc_loop")
    a.label("gk_not_clr")
    a.cp_n(0x04); a.jr_nz("gk_not_up")
    a.ld_a_mem(CALC_GRAPH_F); a.inc_a(); a.and_n(3); a.ld_mem_a(CALC_GRAPH_F)
    a.call("calc_redraw"); a.jp("calc_loop")
    a.label("gk_not_up")
    a.cp_n(0x01); a.jr_nz("gk_not_dn")
    a.ld_a_mem(CALC_GRAPH_F); a.dec_a(); a.and_n(3); a.ld_mem_a(CALC_GRAPH_F)
    a.call("calc_redraw"); a.jp("calc_loop")
    a.label("gk_not_dn")
    a.cp_n(0x02); a.jr_nz("gk_not_lt")
    a.ld_a_mem(CALC_TRACE_X); a.cp_n(4); a.jp_c("calc_loop")
    a.sub_n(4); a.ld_mem_a(CALC_TRACE_X); a.call("calc_redraw"); a.jp("calc_loop")
    a.label("gk_not_lt")
    a.cp_n(0x03); a.jp_nz("calc_loop")
    a.ld_a_mem(OS_WIDE); a.or_a(); a.ld_b_n(92); a.jr_z("gk_lim"); a.ld_b_n(124)
    a.label("gk_lim")
    a.ld_a_mem(CALC_TRACE_X); a.cp_b(); a.jp_nc("calc_loop")
    a.add_a_n(4); a.ld_mem_a(CALC_TRACE_X); a.call("calc_redraw"); a.jp("calc_loop")

    # -------------------------------------------------------------------------
    # Calculator / Grapher Screen Renderer (adapts to 128x64 vs 96x64!)
    # -------------------------------------------------------------------------
    a.label("calc_redraw")
    a.call("os_grbufclr")
    a.ld_a_mem(CALC_MODE); a.or_a(); a.jp_nz("draw_graph")

    # Row 0: Model-specific header banner (16 bytes each in model_hdrs!)
    a.xor_a(); a.ld_mem_a(CUR_ROW); a.ld_mem_a(CUR_COL)
    a.ld_a_mem(OS_MODEL)
    a.ld_hl_nn("model_hdrs")
    a.or_a(); a.jr_z("mh_ok")
    a.ld_b_a(); a.ld_de_nn(16)
    a.label("mh_l"); a.add_hl_de(); a.djnz("mh_l")
    a.label("mh_ok")
    a.call("os_puts_buf")

    # Divider line at y=9 across full width (16 bytes on 128x64, 12 bytes on 96x64)
    a.ld_a_mem(OS_WIDE); a.or_a(); a.jr_nz("div_wide")
    a.ld_hl_nn(PLOT_SSCREEN + 9 * 12); a.ld_b_n(12); a.jr("div_l")
    a.label("div_wide")
    a.ld_hl_nn(TI86_VRAM + 9 * 16); a.ld_b_n(16)
    a.label("div_l")
    a.ld_hl_ind_n(0xFF); a.inc_hl(); a.djnz("div_l")

    # Row 2: Expression line (OP1 op ACC_)
    a.ld_a_n(2); a.ld_mem_a(CUR_ROW); a.xor_a(); a.ld_mem_a(CUR_COL)
    a.ld_a_mem(CALC_OP); a.or_a(); a.jr_z("no_op1_disp")
    a.ld_hl_mem(CALC_OP1_LO); a.call("os_disphl_buf")
    a.ld_a_mem(CALC_OP)
    a.ld_hl_nn("op_chars"); a.ld_d_n(0); a.ld_e_a(); a.add_hl_de()
    a.ld_a_hl(); a.call("os_putc_buf")
    a.label("no_op1_disp")
    a.ld_hl_mem(CALC_ACC_LO); a.call("os_disphl_buf")
    a.ld_a_n(ord('_')); a.call("os_putc_buf")

    # Row 4: "ANS=" + CALC_ANS
    a.ld_a_n(4); a.ld_mem_a(CUR_ROW); a.ld_a_n(2); a.ld_mem_a(CUR_COL)
    a.ld_hl_nn("str_ans"); a.call("os_puts_buf")
    a.ld_hl_mem(CALC_ANS_LO); a.call("os_disphl_buf")

    # Rows 6 & 7: Help hints
    a.ld_a_n(6); a.ld_mem_a(CUR_ROW); a.xor_a(); a.ld_mem_a(CUR_COL)
    a.ld_hl_nn("str_hint1"); a.call("os_puts_buf")
    a.ld_a_n(7); a.ld_mem_a(CUR_ROW); a.xor_a(); a.ld_mem_a(CUR_COL)
    a.ld_hl_nn("str_hint2"); a.call("os_puts_buf")
    a.jp("os_grbufcpy")

    # GRAPH Screen: Axes + 4 curves (full 128px on TI-86/85, 96px on TI-83+!) + trace crosshair
    a.label("draw_graph")
    a.ld_a_mem(OS_WIDE); a.or_a(); a.jr_nz("gr_ax_wide")
    a.ld_hl_nn(PLOT_SSCREEN + 36 * 12); a.ld_b_n(12); a.jr("xaxis_l")
    a.label("gr_ax_wide")
    a.ld_hl_nn(TI86_VRAM + 36 * 16); a.ld_b_n(16)
    a.label("xaxis_l")
    a.ld_hl_ind_n(0xAA); a.inc_hl(); a.djnz("xaxis_l")

    # Y-axis at x=64 (wide) or x=48 (narrow)
    a.ld_a_mem(OS_WIDE); a.or_a(); a.ld_d_n(48); a.jr_z("yax_x"); a.ld_d_n(64)
    a.label("yax_x")
    a.ld_b_n(54); a.ld_c_n(10)
    a.label("yaxis_l")
    a.push_bc(); a.push_de()
    a.ld_a_d(); a.ld_e_a(); a.ld_a_c(); a.call("os_setpx")
    a.pop_de(); a.pop_bc()
    a.inc_c(); a.djnz("yaxis_l")

    # Plot curve y = curve_tbl[func * 128 + x] (center 96 samples if narrow, all 128 if wide!)
    a.ld_a_mem(CALC_GRAPH_F)
    a.ld_hl_nn("curve_tbl")
    a.or_a(); a.jr_z("c_addr_ok")
    a.ld_b_a(); a.ld_de_nn(128)
    a.label("c_add_l"); a.add_hl_de(); a.djnz("c_add_l")
    a.label("c_addr_ok")
    a.ld_a_mem(OS_WIDE); a.or_a(); a.jr_nz("c_wide_go")
    a.ld_de_nn(16); a.add_hl_de()  # Center 96px window inside 128-sample curve!
    a.ld_b_n(96); a.jr("c_plot_go")
    a.label("c_wide_go")
    a.ld_b_n(128)
    a.label("c_plot_go")
    a.push_hl()  # save base curve pointer for crosshair!
    a.ld_c_n(0)
    a.label("plot_l")
    a.push_hl(); a.push_bc()
    a.ld_a_c(); a.ld_e_a()  # E = X
    a.ld_a_hl()             # A = Y
    a.call("os_setpx")
    a.pop_bc(); a.pop_hl()
    a.inc_hl(); a.inc_c(); a.djnz("plot_l")

    # Trace crosshair at (CALC_TRACE_X, curve[CALC_TRACE_X])
    a.pop_hl()
    a.ld_a_mem(CALC_TRACE_X)
    a.ld_d_n(0); a.ld_e_a(); a.add_hl_de()
    a.ld_b_a()        # B = trace X
    a.ld_c_hl()       # C = trace Y
    for dx, dy in [(-2,0),(-1,0),(1,0),(2,0),(0,-2),(0,-1),(0,1),(0,2)]:
        a.push_bc()
        a.ld_a_b()
        if dx < 0: a.sub_n(-dx)
        elif dx > 0: a.add_a_n(dx)
        a.ld_e_a()
        a.ld_a_c()
        if dy < 0: a.sub_n(-dy)
        elif dy > 0: a.add_a_n(dy)
        a.call("os_setpx")
        a.pop_bc()

    # Row 0 label for active curve
    a.xor_a(); a.ld_mem_a(CUR_ROW); a.ld_mem_a(CUR_COL)
    a.ld_a_mem(CALC_GRAPH_F)
    a.ld_hl_nn("curve_names")
    a.or_a(); a.jr_z("cn_ok")
    a.ld_b_a(); a.ld_de_nn(16)
    a.label("cn_l"); a.add_hl_de(); a.djnz("cn_l")
    a.label("cn_ok")
    a.call("os_puts_buf")
    a.jp("os_grbufcpy")

    # -------------------------------------------------------------------------
    # Authentic TI-83 Plus BCALL Dispatcher (RST 28h)
    # -------------------------------------------------------------------------
    a.label("bcall_dispatch")
    a.ex_de_hl()
    a.pop_hl()
    a.ld_c_hl(); a.inc_hl()
    a.ld_b_hl(); a.inc_hl()
    a.push_hl()
    a.ex_de_hl()
    for cid, target in [
        (BC_CLRLCD,    "os_clrlcd"),
        (BC_GRBUFCLR,  "os_grbufclr"),
        (BC_GRBUFCPY,  "os_grbufcpy"),
        (BC_PUTS,      "os_puts_lcd"),
        (BC_PUTC,      "os_putc_lcd"),
        (BC_VPUTS,     "os_puts_buf"),
        (BC_VPUTC,     "os_putc_buf"),
        (BC_NEWLINE,   "os_newline"),
        (BC_HOMEUP,    "os_homeup"),
        (BC_DISPHL,    "os_disphl_lcd"),
        (BC_DISPHL_B,  "os_disphl_buf"),
        (BC_GETKEY,    "os_getkey"),
        (BC_GETCSC,    "os_getcsc"),
        (BC_BEEP,      "os_beep"),
    ]:
        a.push_af()
        a.ld_a_b(); a.cp_n((cid >> 8) & 0xFF); a.jr_nz(f"bc_n_{cid:04x}")
        a.ld_a_c(); a.cp_n(cid & 0xFF); a.jr_nz(f"bc_n_{cid:04x}")
        a.pop_af()
        a.jp(target)
        a.label(f"bc_n_{cid:04x}")
        a.pop_af()
    a.ret()

    # -------------------------------------------------------------------------
    # OS & Ion Library Routines (model-aware 128x64 $FC00 + 96x64 $9340!)
    # -------------------------------------------------------------------------
    a.label("os_clrlcd")
    a.call("os_grbufclr")
    a.call("os_homeup")
    a.jp("os_grbufcpy")

    a.label("os_homeup")
    a.xor_a(); a.ld_mem_a(CUR_ROW); a.ld_mem_a(CUR_COL); a.ret()

    a.label("os_newline")
    a.xor_a(); a.ld_mem_a(CUR_COL)
    a.ld_a_mem(CUR_ROW); a.inc_a(); a.and_n(7); a.ld_mem_a(CUR_ROW); a.ret()

    a.label("os_grbufclr")
    a.push_af(); a.push_hl(); a.push_de(); a.push_bc()
    a.ld_a_mem(OS_WIDE); a.or_a(); a.jr_nz("clr_wide")
    a.ld_hl_nn(PLOT_SSCREEN)
    a.ld_de_nn(PLOT_SSCREEN + 1)
    a.ld_bc_nn(767)
    a.jr("clr_go")
    a.label("clr_wide")
    a.ld_hl_nn(TI86_VRAM)
    a.ld_de_nn(TI86_VRAM + 1)
    a.ld_bc_nn(1023)
    a.label("clr_go")
    a.ld_hl_ind_n(0)
    a.ldir()
    a.pop_bc(); a.pop_de(); a.pop_hl(); a.pop_af()
    a.ret()

    # Copy plotSScreen ($9340) -> T6A04 LCD on 96x64 models; instant no-op on TI-85/86!
    a.label("os_grbufcpy")
    a.push_af()
    a.ld_a_mem(OS_WIDE); a.or_a(); a.jr_z("gcpy_t6a04")
    a.pop_af(); a.ret()
    a.label("gcpy_t6a04")
    a.push_bc(); a.push_de(); a.push_hl()
    a.ld_a_n(0x01); a.out_n_a(0x10)
    a.ld_a_n(0x07); a.out_n_a(0x10)
    a.ld_hl_nn(PLOT_SSCREEN)
    a.ld_d_n(0x80)
    a.ld_b_n(64)
    a.label("gcpy_row")
    a.ld_a_d(); a.out_n_a(0x10)
    a.ld_a_n(0x20); a.out_n_a(0x10)
    a.ld_c_n(12)
    a.label("gcpy_col")
    a.ld_a_hl(); a.out_n_a(0x11)
    a.inc_hl()
    a.dec_c(); a.jr_nz("gcpy_col")
    a.inc_d()
    a.djnz("gcpy_row")
    a.pop_hl(); a.pop_de(); a.pop_bc(); a.pop_af()
    a.ret()

    # Set pixel: E = X, A = Y
    a.label("os_setpx")
    a.cp_n(64); a.ret_nc()
    a.push_bc()
    a.ld_c_a()  # C = Y
    a.ld_a_mem(OS_WIDE); a.or_a(); a.ld_b_n(96); a.jr_z("spx_w"); a.ld_b_n(128)
    a.label("spx_w")
    a.ld_a_e(); a.cp_b(); a.jr_nc("spx_out")
    a.ld_a_c()
    a.call("os_getpixel")
    a.or_hl(); a.ld_hl_a()
    a.label("spx_out")
    a.pop_bc()
    a.ret()

    # Clear pixel: E = X, A = Y
    a.label("os_clrpx")
    a.cp_n(64); a.ret_nc()
    a.push_bc()
    a.ld_c_a()
    a.ld_a_mem(OS_WIDE); a.or_a(); a.ld_b_n(96); a.jr_z("cpx_w"); a.ld_b_n(128)
    a.label("cpx_w")
    a.ld_a_e(); a.cp_b(); a.jr_nc("cpx_out")
    a.ld_a_c()
    a.call("os_getpixel")
    a.cpl(); a.and_hl(); a.ld_hl_a()
    a.label("cpx_out")
    a.pop_bc()
    a.ret()

    # ionGetPixel / FindPixel: E = X, A = Y -> HL = byte addr, A = bitmask
    a.label("os_getpixel")
    a.push_bc(); a.push_de()
    a.ld_l_a(); a.ld_h_n(0)
    a.ld_a_mem(OS_WIDE); a.or_a(); a.jr_nz("gpx_wide")
    # Narrow 96x64: HL = PLOT_SSCREEN + Y*12 + (X>>3)
    a.add_hl_hl(); a.add_hl_hl()
    a.ld_a_h(); a.ld_b_a(); a.ld_a_l(); a.ld_c_a()
    a.add_hl_hl(); a.add_hl_bc()
    a.ld_bc_nn(PLOT_SSCREEN)
    a.jr("gpx_addx")
    a.label("gpx_wide")
    # Wide 128x64: HL = TI86_VRAM + Y*16 + (X>>3)
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl()
    a.ld_bc_nn(TI86_VRAM)
    a.label("gpx_addx")
    a.add_hl_bc()
    a.ld_a_e(); a.srl_a(); a.srl_a(); a.srl_a()
    a.ld_c_a(); a.ld_b_n(0); a.add_hl_bc()
    a.ld_a_e(); a.and_n(7)
    a.ld_b_a(); a.ld_a_n(0x80)
    a.jr_z("gpx_done")
    a.label("gpx_sh"); a.rrca(); a.djnz("gpx_sh")
    a.label("gpx_done")
    a.pop_de(); a.pop_bc()
    a.ret()

    # Fast 25x shifted-byte XOR Sprite blit: A=X, L=Y, B=height, DE=sprite ptr
    # Computes row pointer ONCE, shifts each sprite row by (X & 7) into 2 bytes -> ~240 T-states!
    a.label("os_putspr")
    a.push_af(); a.push_bc(); a.push_de(); a.push_hl()
    # Validate Y < 64 and X < width
    a.ld_c_a()                    # C = X
    a.ld_a_l(); a.cp_n(64); a.jp_nc("ps_exit")
    a.ld_a_mem(OS_WIDE); a.or_a(); a.ld_h_n(96); a.jr_z("ps_cw"); a.ld_h_n(128)
    a.label("ps_cw")
    a.ld_a_c(); a.cp_h(); a.jp_nc("ps_exit")
    # Compute start byte ptr HL = base + Y*stride + (X>>3)
    a.push_bc()                   # save B=height, C=X
    a.push_de()                   # save DE=sprite ptr
    a.ld_a_l(); a.ld_e_c() if False else None
    a.ld_a_c(); a.ld_e_a()        # E = X
    a.ld_a_l()                    # A = Y
    a.call("os_getpixel")         # HL = start byte ptr!
    a.pop_de()                    # DE = sprite ptr
    a.pop_bc()                    # B = height, C = X
    a.ld_a_c(); a.and_n(7); a.ld_c_a()  # C = shift (0..7)

    a.label("ps_row_lp")
    a.push_bc()                   # save B=rows_left, C=shift
    a.ld_a_de()                   # A = sprite row byte
    a.inc_de()
    a.ld_b_n(0)                   # B = lo overflow byte
    a.inc_c(); a.dec_c(); a.jr_z("ps_nosh")
    a.label("ps_sh_lp")
    a.srl_a()
    a.push_af()
    a.ld_a_b(); a.rra(); a.ld_b_a()
    a.pop_af()
    a.dec_c(); a.jr_nz("ps_sh_lp")
    a.label("ps_nosh")
    # XOR hi byte into (HL), and lo byte into (HL+1) if nonzero
    a.xor_hl(); a.ld_hl_a()
    a.ld_a_b(); a.or_a(); a.jr_z("ps_nolo")
    a.inc_hl(); a.xor_hl(); a.ld_hl_a(); a.dec_hl()
    a.label("ps_nolo")
    # Advance HL by stride (16 if wide, 12 if narrow)
    a.ld_a_mem(OS_WIDE); a.or_a(); a.ld_bc_nn(12); a.jr_z("ps_st"); a.ld_bc_nn(16)
    a.label("ps_st")
    a.add_hl_bc()
    a.pop_bc()
    a.djnz("ps_row_lp")

    a.label("ps_exit")
    a.pop_hl(); a.pop_de(); a.pop_bc(); a.pop_af()
    a.ret()

    # ionRandom: B = max -> returns A in [0..B-1]
    a.label("os_random")
    a.push_hl(); a.push_bc()
    a.ld_hl_mem(RNG_LO)
    a.ld_a_h(); a.or_l(); a.jr_nz("rng_nz")
    a.ld_hl_nn(0xACE1)
    a.label("rng_nz")
    a.add_hl_hl()
    a.jr_nc("rng_nx")
    a.ld_a_l(); a.xor_n(0x2D); a.ld_l_a()
    a.label("rng_nx")
    a.ld_mem_hl(RNG_LO)
    a.ld_a_l()
    a.pop_bc()
    a.ld_c_a()
    a.ld_a_b(); a.or_a(); a.jr_z("rng_ret_raw")
    a.ld_a_c()
    a.label("rng_mod")
    a.cp_b(); a.jr_c("rng_done")
    a.sub_b(); a.jr("rng_mod")
    a.label("rng_ret_raw")
    a.ld_a_c()
    a.label("rng_done")
    a.pop_hl()
    a.ret()

    # Draw char A into buffer (6px wide x 8px tall -> 16 cols on 83+, 21 cols on 86!)
    a.label("os_putc_lcd")
    a.call("os_putc_buf")
    a.jp("os_grbufcpy")

    a.label("os_putc_buf")
    a.push_af(); a.push_bc(); a.push_de(); a.push_hl()
    a.sub_n(0x20)
    a.cp_n(0x40); a.jr_c("pc_ok")
    a.xor_a()
    a.label("pc_ok")
    a.ld_l_a(); a.ld_h_n(0)
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl()
    a.ld_de_nn("font_tbl"); a.add_hl_de()
    a.ex_de_hl()  # DE = glyph ptr
    a.ld_a_mem(CUR_COL)
    a.add_a_a(); a.ld_c_a(); a.add_a_a(); a.add_a_c()  # *6
    a.ld_c_a()
    a.ld_a_mem(CUR_ROW)
    a.add_a_a(); a.add_a_a(); a.add_a_a()
    a.ld_l_a()
    a.ld_a_c()
    a.ld_b_n(7)
    a.call("os_putspr")
    a.ld_a_mem(OS_WIDE); a.or_a(); a.ld_b_n(16); a.jr_z("pc_mc"); a.ld_b_n(21)
    a.label("pc_mc")
    a.ld_a_mem(CUR_COL); a.inc_a()
    a.cp_b(); a.jr_c("pc_col_ok")
    a.xor_a(); a.ld_mem_a(CUR_COL)
    a.ld_a_mem(CUR_ROW); a.inc_a(); a.and_n(7); a.ld_mem_a(CUR_ROW)
    a.jr("pc_end")
    a.label("pc_col_ok")
    a.ld_mem_a(CUR_COL)
    a.label("pc_end")
    a.pop_hl(); a.pop_de(); a.pop_bc(); a.pop_af()
    a.ret()

    a.label("os_puts_lcd")
    a.call("os_puts_buf")
    a.jp("os_grbufcpy")

    a.label("os_puts_buf")
    a.push_af(); a.push_hl()
    a.label("ps_lp")
    a.ld_a_hl(); a.or_a(); a.jr_z("ps_dn")
    a.call("os_putc_buf")
    a.inc_hl(); a.jr("ps_lp")
    a.label("ps_dn")
    a.pop_hl(); a.pop_af()
    a.ret()

    a.label("os_disphl_lcd")
    a.call("os_disphl_buf")
    a.jp("os_grbufcpy")

    a.label("os_disphl_buf")
    a.push_af(); a.push_bc(); a.push_de(); a.push_hl()
    a.ld_c_n(0)
    for div_val, lbl in [(10000,"d10k"),(1000,"d1k"),(100,"d100"),(10,"d10")]:
        a.ld_de_nn(div_val); a.ld_b_n(0)
        a.label(lbl)
        a.or_a(); a.sbc_hl_de(); a.jr_c(f"{lbl}_d")
        a.inc_b(); a.jr(lbl)
        a.label(f"{lbl}_d")
        a.add_hl_de()
        a.ld_a_b(); a.or_c(); a.jr_z(f"{lbl}_s")
        a.ld_c_n(1)
        a.ld_a_b(); a.add_a_n(ord('0')); a.call("os_putc_buf")
        a.label(f"{lbl}_s")
    a.ld_a_l(); a.add_a_n(ord('0')); a.call("os_putc_buf")
    a.pop_hl(); a.pop_de(); a.pop_bc(); a.pop_af()
    a.ret()

    a.label("mul_hl_de")
    a.push_bc(); a.push_de()
    a.ld_a_h(); a.ld_b_a(); a.ld_a_l(); a.ld_c_a()
    a.ld_hl_nn(0); a.ld_a_n(16)
    a.label("mul_lp")
    a.add_hl_hl()
    a.push_af()
    a.ld_a_c(); a.sla_a(); a.ld_c_a()
    a.ld_a_b(); a.rla(); a.ld_b_a()
    a.jr_nc("mul_nc")
    a.add_hl_de()
    a.label("mul_nc")
    a.pop_af(); a.dec_a(); a.jr_nz("mul_lp")
    a.pop_de(); a.pop_bc()
    a.ret()

    a.label("div_hl_de")
    a.push_bc()
    a.ld_a_d(); a.or_e(); a.jr_nz("div_nz")
    a.ld_hl_nn(0); a.pop_bc(); a.ret()
    a.label("div_nz")
    a.ld_bc_nn(0)
    a.label("div_lp")
    a.or_a(); a.sbc_hl_de(); a.jr_c("div_dn")
    a.inc_bc(); a.jr("div_lp")
    a.label("div_dn")
    a.ld_a_b(); a.ld_h_a(); a.ld_a_c(); a.ld_l_a()
    a.pop_bc()
    a.ret()

    # Non-blocking _GetCSC / _getky (Port $01 7x8 matrix, identical across all 6 TI models!)
    a.label("os_getcsc")
    a.push_bc(); a.push_de()
    a.ld_d_n(0xFE); a.ld_e_n(1); a.ld_c_n(7)
    a.label("csc_grp")
    a.ld_a_n(0xFF); a.out_n_a(0x01)
    a.ld_a_d(); a.out_n_a(0x01)
    a.in_a_n(0x01)
    a.cpl(); a.or_a(); a.jr_z("csc_next")
    a.ld_b_n(8)
    a.label("csc_bit")
    a.rra(); a.jr_c("csc_hit")
    a.inc_e(); a.djnz("csc_bit")
    a.label("csc_next")
    a.ld_a_e(); a.add_a_n(8); a.ld_e_a()
    a.ld_a_d(); a.rlca(); a.ld_d_a()
    a.dec_c(); a.jr_nz("csc_grp")
    a.xor_a()
    a.pop_de(); a.pop_bc()
    a.ret()
    a.label("csc_hit")
    a.ld_a_e()
    a.pop_de(); a.pop_bc()
    a.ret()

    a.label("os_getkey")
    a.halt()
    a.call("os_getcsc")
    a.or_a(); a.jr_z("os_getkey")
    a.ret()

    # Model-aware Link-Port 1-bit speaker beep (Port $07 on TI-85/86, Port $00 on TI-82/83/83+/84+)
    # A = half-period delay loops, B = half-cycles
    a.label("os_beep")
    a.push_af(); a.push_bc(); a.push_de()
    a.ld_d_a()
    a.ld_e_n(0)
    a.label("bp_lp")
    a.ld_a_mem(OS_SPK_PORT); a.ld_c_a()
    a.ld_a_e(); a.xor_n(1); a.ld_e_a()
    a.out_c_a()
    a.ld_a_d(); a.ld_c_a()
    a.label("bp_dly")
    a.nop(); a.nop(); a.nop(); a.nop()
    a.dec_c(); a.jr_nz("bp_dly")
    a.djnz("bp_lp")
    a.ld_a_mem(OS_SPK_PORT); a.ld_c_a()
    a.xor_a(); a.out_c_a()
    a.pop_de(); a.pop_bc(); a.pop_af()
    a.ret()

    a.label("os_noop")
    a.ret()

    # Ion vector jump table (copied to $966E on TI-82/83/83+/84+)
    a.label("ion_table_rom")
    a.jp("ion_ver_fn")
    a.jp("os_random")
    a.jp("os_putspr")
    a.jp("os_putspr")
    a.jp("os_getpixel")
    a.jp("os_grbufcpy")
    a.ret(); a.nop(); a.nop()
    a.ret(); a.nop(); a.nop()

    a.label("ion_ver_fn")
    a.ld_a_n(1); a.ld_hl_nn(0x0106); a.ret()

    # Tables & Strings
    a.label("digit_csc_tbl")
    a.db(0x21, 0x22, 0x1A, 0x12, 0x23, 0x1B, 0x13, 0x24, 0x1C, 0x14)
    a.label("op_chars")
    a.db(" +-*/")
    a.label("model_hdrs")
    a.db("TI-86 OPEN OS  \x00")
    a.db("TI-85 OPEN OS  \x00")
    a.db("TI-83+ OPEN OS \x00")
    a.db("TI-84+ OPEN OS \x00")
    a.db("TI-83 OPEN OS  \x00")
    a.db("TI-82 OPEN OS  \x00")
    a.db("TI-73 OPEN OS  \x00")
    a.db("TI-81 OPEN OS  \x00")
    a.label("str_ans");   a.db("ANS=\x00")
    a.label("str_hint1"); a.db("GRAPH:PLOT ^:X2\x00")
    a.label("str_hint2"); a.db("SEL:LOAD/MODEL\x00")
    a.label("curve_names")
    a.db("Y1=SIN(X)      \x00")
    a.db("Y2=X^2/28 - 20 \x00")
    a.db("Y3=COS+SIN(2X) \x00")
    a.db("Y4=|X| - 20    \x00")

    # Precomputed 4x128 curve Y tables (range 12..60; center 96 used on 96x64 models!)
    a.label("curve_tbl")
    for x in range(128):
        rad = (x - 64) * (2.0 * math.pi / 48.0)
        y = int(round(36 - 20 * math.sin(rad)))
        a.db(max(12, min(60, y)))
    for x in range(128):
        dx = (x - 64) / 2.2
        y = int(round(56 - (dx * dx) / 15.0))
        a.db(max(12, min(60, y)))
    for x in range(128):
        rad = (x - 64) * (2.0 * math.pi / 48.0)
        y = int(round(36 - 11 * math.cos(rad) - 10 * math.sin(2.0 * rad)))
        a.db(max(12, min(60, y)))
    for x in range(128):
        y = int(round(56 - abs(x - 64) * 0.72))
        a.db(max(12, min(60, y)))

    a.label("font_tbl")
    a.db(make_font_table())

    rom = a.build(size=4096, fill=0x00)

    # Compact ROM call stub map for Flash Page 4 & 5 ($4000-$5FFF):
    # Installed dynamically by host so real TI-86 & TI-83 ROM calls work with ZERO extra AVR Flash!
    rom_stubs = [
        # TI-86 ROM calls ($4Axx..$55xx)
        (TI86_CLRLCD,   a.labels["os_clrlcd"]),
        (TI86_CLRSCRN,  a.labels["os_clrlcd"]),
        (TI86_HOMEUP,   a.labels["os_homeup"]),
        (TI86_PUTS,     a.labels["os_puts_buf"]),
        (TI86_PUTC,     a.labels["os_putc_buf"]),
        (TI86_NEWLINE,  a.labels["os_newline"]),
        (TI86_DISPHL,   a.labels["os_disphl_buf"]),
        (TI86_GETKEY,   a.labels["os_getkey"]),
        (TI86_GETKY,    a.labels["os_getcsc"]),
        (TI86_RUNINDOF, a.labels["os_noop"]),
        (TI86_BEEP,     a.labels["os_beep"]),
        (TI86_RANDOM,   a.labels["os_random"]),
        (TI86_PUTSPR,   a.labels["os_putspr"]),
        (TI86_SETPX,    a.labels["os_setpx"]),
        (TI86_CLRPX,    a.labels["os_clrpx"]),
        (TI86_GETPX,    a.labels["os_getpixel"]),
        # TI-83 (non-Plus) ROM calls ($40xx..$51xx)
        (0x4014,        a.labels["os_getcsc"]),
        (0x4705,        a.labels["os_putc_lcd"]),
        (0x4709,        a.labels["os_disphl_lcd"]),
        (0x470D,        a.labels["os_puts_lcd"]),
        (0x473D,        a.labels["os_newline"]),
        (0x4755,        a.labels["os_clrlcd"]),
        (0x4775,        a.labels["os_homeup"]),
        (0x4CFE,        a.labels["os_getkey"]),
        (0x515B,        a.labels["os_grbufcpy"]),
    ]
    return rom, rom_stubs

# =============================================================================
# 5. Game 1: SNAKE86.86P — TI-86 Wide-Screen 128x64 Snake / 2P Tron Duel!
#    Origin $D748 (_asm_exec_ram), live $FC00-$FFFF 128x64 LCD, Port $07 audio!
# =============================================================================
def build_snake86_86p():
    a = Z80Asm(USER_MEM_86)
    # 32x14 grid of 4x4 pixel cells (x=0..31 -> px 0..127, y=0..13 -> px 8..63)
    # Circular ring buffer for snake body: 128 cells x 2 bytes = 256 B @ $C800
    RING     = 0xC800
    HEAD     = 0xC600  # 0..127
    TAIL     = 0xC601  # 0..127
    SX       = 0xC602
    SY       = 0xC603
    SDIR     = 0xC604  # 0=R, 1=D, 2=L, 3=U
    FX       = 0xC605  # Food X (0..31)
    FY       = 0xC606  # Food Y (0..13)
    GROW     = 0xC607
    SCORE    = 0xC608  # u16
    FRAME    = 0xC60A
    # Player 2 [NET2P] Tron Rival Snake!
    P2_ON    = 0xC60C
    P2X      = 0xC60D
    P2Y      = 0xC60E
    P2DIR    = 0xC60F
    GRID     = 0xC900  # 32*14 = 448 B occupancy map (0=empty, 1=P1, 2=P2)

    a.label("sn_restart")
    a.call(TI86_CLRLCD)
    # Zero occupancy grid (448 B)
    a.ld_hl_nn(GRID); a.ld_de_nn(GRID + 1); a.ld_bc_nn(447)
    a.ld_hl_ind_n(0); a.ldir()
    # Init P1 snake of length 4 at (8, 7) moving right
    a.ld_a_n(3); a.ld_mem_a(HEAD)
    a.xor_a(); a.ld_mem_a(TAIL); a.ld_mem_a(SDIR); a.ld_mem_a(GROW)
    a.ld_mem_a(FRAME); a.ld_mem_a(P2_ON)
    a.ld_hl_nn(0); a.ld_mem_hl(SCORE)
    for idx, x0 in enumerate([5, 6, 7, 8]):
        a.ld_a_n(x0); a.ld_mem_a(RING + idx * 2)
        a.ld_a_n(7);  a.ld_mem_a(RING + idx * 2 + 1)
        a.ld_d_n(x0); a.ld_e_n(7); a.ld_a_n(1); a.call("g_set")
    a.ld_a_n(8); a.ld_mem_a(SX); a.ld_a_n(7); a.ld_mem_a(SY)
    # Init P2 position at (23, 7) moving left
    a.ld_a_n(23); a.ld_mem_a(P2X); a.ld_a_n(7); a.ld_mem_a(P2Y)
    a.ld_a_n(2); a.ld_mem_a(P2DIR)
    a.call("spawn_food")
    a.call("sn_draw_all")

    a.label("sn_loop")
    a.halt()
    a.ld_a_mem(FRAME); a.inc_a(); a.ld_mem_a(FRAME)

    # Read P1 arrows from Port $01 Group 0 (bit0=D, bit1=L, bit2=R, bit3=U)
    a.ld_a_n(0xFF); a.out_n_a(0x01)
    a.ld_a_n(0xFE); a.out_n_a(0x01)
    a.in_a_n(0x01); a.ld_b_a()
    a.ld_a_mem(SDIR); a.ld_c_a()
    a.bit_b(2); a.jr_nz("k_nr"); a.ld_a_c(); a.cp_n(2); a.jr_z("k_nr"); a.xor_a(); a.ld_mem_a(SDIR); a.label("k_nr")
    a.bit_b(0); a.jr_nz("k_nd"); a.ld_a_c(); a.cp_n(3); a.jr_z("k_nd"); a.ld_a_n(1); a.ld_mem_a(SDIR); a.label("k_nd")
    a.bit_b(1); a.jr_nz("k_nl"); a.ld_a_c(); a.cp_n(0); a.jr_z("k_nl"); a.ld_a_n(2); a.ld_mem_a(SDIR); a.label("k_nl")
    a.bit_b(3); a.jr_nz("k_nu"); a.ld_a_c(); a.cp_n(1); a.jr_z("k_nu"); a.ld_a_n(3); a.ld_mem_a(SDIR); a.label("k_nu")

    # Read [NET2P] P2 pad on Port $15 (bit7=0 means 2P active!)
    a.in_a_n(0x15); a.ld_b_a()
    a.bit_b(7); a.jr_nz("p2_done")
    a.ld_a_n(1); a.ld_mem_a(P2_ON)
    a.ld_a_mem(P2DIR); a.ld_c_a()
    a.bit_b(2); a.jr_nz("p2_nr"); a.ld_a_c(); a.cp_n(2); a.jr_z("p2_nr"); a.xor_a(); a.ld_mem_a(P2DIR); a.label("p2_nr")
    a.bit_b(0); a.jr_nz("p2_nd"); a.ld_a_c(); a.cp_n(3); a.jr_z("p2_nd"); a.ld_a_n(1); a.ld_mem_a(P2DIR); a.label("p2_nd")
    a.bit_b(1); a.jr_nz("p2_nl"); a.ld_a_c(); a.cp_n(0); a.jr_z("p2_nl"); a.ld_a_n(2); a.ld_mem_a(P2DIR); a.label("p2_nl")
    a.bit_b(3); a.jr_nz("p2_done"); a.ld_a_c(); a.cp_n(1); a.jr_z("p2_done"); a.ld_a_n(3); a.ld_mem_a(P2DIR)
    a.label("p2_done")

    # Step game every 5 frames (~12 cells/sec -> super responsive 128x64 Snake!)
    a.ld_a_mem(FRAME); a.cp_n(5); a.jp_c("sn_loop")
    a.xor_a(); a.ld_mem_a(FRAME)

    # Advance P1 head
    a.ld_a_mem(SX); a.ld_d_a()
    a.ld_a_mem(SY); a.ld_e_a()
    a.ld_a_mem(SDIR)
    a.or_a(); a.jr_nz("m_n0"); a.inc_d(); a.jr("m_chk")
    a.label("m_n0"); a.cp_n(1); a.jr_nz("m_n1"); a.inc_e(); a.jr("m_chk")
    a.label("m_n1"); a.cp_n(2); a.jr_nz("m_n2"); a.dec_d(); a.jr("m_chk")
    a.label("m_n2"); a.dec_e()
    a.label("m_chk")
    # Bounds check: D in [0..31], E in [0..13]
    a.ld_a_d(); a.cp_n(32); a.jp_nc("sn_crash")
    a.ld_a_e(); a.cp_n(14); a.jp_nc("sn_crash")
    # Self / P2 collision check
    a.call("g_get"); a.or_a(); a.jp_nz("sn_crash")

    # Commit new head
    a.ld_a_d(); a.ld_mem_a(SX)
    a.ld_a_e(); a.ld_mem_a(SY)
    a.ld_a_n(1); a.call("g_set")
    a.ld_a_mem(HEAD); a.inc_a(); a.and_n(127); a.ld_mem_a(HEAD)
    a.ld_l_a(); a.ld_h_n(0); a.add_hl_hl()
    a.ld_bc_nn(RING); a.add_hl_bc()
    a.ld_hl_d(); a.inc_hl(); a.ld_hl_e()

    # Check if ate food!
    a.ld_a_mem(FX); a.cp_d(); a.jr_nz("no_eat")
    a.ld_a_mem(FY); a.cp_e(); a.jr_nz("no_eat")
    # Yum! Grow + Score +10 + high beep!
    a.ld_a_mem(GROW); a.add_a_n(2); a.ld_mem_a(GROW)
    a.ld_hl_mem(SCORE); a.ld_bc_nn(10); a.add_hl_bc(); a.ld_mem_hl(SCORE)
    a.ld_a_n(18); a.ld_b_n(18); a.call(TI86_BEEP)
    a.call("spawn_food")
    a.jr("tail_done")

    a.label("no_eat")
    a.ld_a_mem(GROW); a.or_a(); a.jr_z("pop_tail")
    a.dec_a(); a.ld_mem_a(GROW)
    a.jr("tail_done")

    a.label("pop_tail")
    a.ld_a_mem(TAIL)
    a.ld_l_a(); a.ld_h_n(0); a.add_hl_hl()
    a.ld_bc_nn(RING); a.add_hl_bc()
    a.ld_d_hl(); a.inc_hl(); a.ld_e_hl()
    a.xor_a(); a.call("g_set")
    a.ld_a_mem(TAIL); a.inc_a(); a.and_n(127); a.ld_mem_a(TAIL)

    a.label("tail_done")
    # If P2 [NET2P] active, advance P2 Tron cycle!
    a.ld_a_mem(P2_ON); a.or_a(); a.jr_z("after_p2")
    a.ld_a_mem(P2X); a.ld_d_a()
    a.ld_a_mem(P2Y); a.ld_e_a()
    a.ld_a_mem(P2DIR)
    a.or_a(); a.jr_nz("p2m0"); a.inc_d(); a.jr("p2mc")
    a.label("p2m0"); a.cp_n(1); a.jr_nz("p2m1"); a.inc_e(); a.jr("p2mc")
    a.label("p2m1"); a.cp_n(2); a.jr_nz("p2m2"); a.dec_d(); a.jr("p2mc")
    a.label("p2m2"); a.dec_e()
    a.label("p2mc")
    a.ld_a_d(); a.cp_n(32); a.jr_nc("p2_crash")
    a.ld_a_e(); a.cp_n(14); a.jr_nc("p2_crash")
    a.call("g_get"); a.or_a(); a.jr_nz("p2_crash")
    a.ld_a_d(); a.ld_mem_a(P2X); a.ld_a_e(); a.ld_mem_a(P2Y)
    a.ld_a_n(2); a.call("g_set")
    a.jr("after_p2")
    a.label("p2_crash")
    a.ld_a_n(16); a.ld_b_n(24); a.call(TI86_BEEP)
    a.jp("sn_restart")

    a.label("after_p2")
    a.call("sn_draw_all")
    a.jp("sn_loop")

    a.label("sn_crash")
    a.ld_a_n(65); a.ld_b_n(32); a.call(TI86_BEEP)
    a.jp("sn_restart")

    # Spawn food at random free cell
    a.label("spawn_food")
    a.ld_b_n(32); a.call(TI86_RANDOM); a.ld_mem_a(FX)
    a.ld_b_n(14); a.call(TI86_RANDOM); a.ld_mem_a(FY)
    a.ret()

    # Grid index: D=x(0..31), E=y(0..13) -> HL = GRID + E*32 + D
    a.label("g_addr")
    a.push_bc()
    a.ld_a_e(); a.ld_l_a(); a.ld_h_n(0)
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl()
    a.ld_b_n(0); a.ld_a_d(); a.ld_c_a(); a.add_hl_bc()
    a.ld_bc_nn(GRID); a.add_hl_bc()
    a.pop_bc()
    a.ret()

    a.label("g_get")
    a.push_hl(); a.call("g_addr"); a.ld_a_hl(); a.pop_hl(); a.ret()

    a.label("g_set")
    a.push_hl(); a.call("g_addr"); a.ld_hl_a(); a.pop_hl(); a.ret()

    # Render full 128x64 live TI-86 screen at $FC00-$FFFF!
    a.label("sn_draw_all")
    a.call(TI86_CLRLCD)
    a.xor_a(); a.ld_mem_a(CUR_ROW); a.ld_mem_a(CUR_COL)
    a.ld_hl_nn("sn_hdr"); a.call(TI86_PUTS)
    a.ld_hl_mem(SCORE); a.call(TI86_DISPHL)
    # Horizontal border at y=7
    a.ld_hl_nn(TI86_VRAM + 7 * 16); a.ld_b_n(16)
    a.label("sn_bdr"); a.ld_hl_ind_n(0xFF); a.inc_hl(); a.djnz("sn_bdr")

    # Draw occupancy grid (32x14 -> 4x4 blocks directly into $FC00, super fast nibble blit!)
    a.ld_hl_nn(GRID)
    a.ld_e_n(0)  # gy = 0..13
    a.label("sg_row")
    a.ld_d_n(0)  # gx = 0..31
    a.label("sg_col")
    a.ld_a_hl(); a.or_a(); a.jr_z("sg_sk")
    a.push_hl(); a.push_de()
    a.cp_n(2); a.ld_c_n(0x0F); a.jr_nz("sg_p1"); a.ld_c_n(0x09) # P1 solid, P2 striped!
    a.label("sg_p1")
    a.call("draw_cell4")
    a.pop_de(); a.pop_hl()
    a.label("sg_sk")
    a.inc_hl(); a.inc_d()
    a.ld_a_d(); a.cp_n(32); a.jr_nz("sg_col")
    a.inc_e(); a.ld_a_e(); a.cp_n(14); a.jr_nz("sg_row")

    # Draw food diamond (0x06 / 0x0F / 0x06) at (FX, FY)
    a.ld_a_mem(FX); a.ld_d_a()
    a.ld_a_mem(FY); a.ld_e_a()
    a.ld_c_n(0x06)
    a.call("draw_cell4")
    a.ret()

    # Fast 4x4 cell writer into $FC00: D=gx(0..31), E=gy(0..13), C=nibble pattern (0..15)
    a.label("draw_cell4")
    # Byte offset = (gy*4 + 8)*16 + (gx>>1) = TI86_VRAM + 128 + gy*64 + (gx>>1)
    a.ld_a_e(); a.ld_l_a(); a.ld_h_n(0)
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl() # *64
    a.ld_a_d(); a.srl_a(); a.ld_e_a(); a.ld_a_d(); a.and_n(1)
    a.ld_a_c()
    a.jr_nz("dc_lo")
    a.add_a_a(); a.add_a_a(); a.add_a_a(); a.add_a_a()  # shift to high nibble
    a.label("dc_lo")
    a.ld_c_a()  # C = masked nibble
    a.ld_d_n(0); a.add_hl_de()
    a.ld_de_nn(TI86_VRAM + 128); a.add_hl_de()
    a.ld_de_nn(16)
    # Write 3 rows (leaves 1px grid gap for crisp retro LCD look!)
    for _ in range(3):
        a.ld_a_hl(); a.or_c(); a.ld_hl_a(); a.add_hl_de()
    a.ret()

    a.label("sn_hdr"); a.db("TI-86 SNAKE  SC:\x00")
    return pack_86p("SNAKE86", a.build(), "TI-86 128x64 Snake & 2P Tron")

# =============================================================================
# 6. Game 2: BLOCKDUD.8XP — TI-83+ Block Dude Puzzle Platformer (3 Levels!)
# =============================================================================
def build_blockdude_8xp():
    a = Z80Asm(USER_MEM_83P)
    MAP_BUF  = 0x8600
    PX       = 0x8660
    PY       = 0x8661
    FACING   = 0x8662
    CARRY    = 0x8663
    LEVEL    = 0x8664
    PREV_K   = 0x8665

    a.xor_a(); a.ld_mem_a(LEVEL); a.ld_mem_a(PREV_K)

    a.label("load_lvl")
    a.ld_a_mem(LEVEL)
    a.ld_hl_nn("lvl_data")
    a.or_a(); a.jr_z("lvl_ptr_ok")
    a.ld_b_a(); a.ld_de_nn(86)
    a.label("lvl_add"); a.add_hl_de(); a.djnz("lvl_add")
    a.label("lvl_ptr_ok")
    a.ld_a_hl(); a.ld_mem_a(PX); a.inc_hl()
    a.ld_a_hl(); a.ld_mem_a(PY); a.inc_hl()
    a.ld_de_nn(MAP_BUF); a.ld_bc_nn(84); a.ldir()
    a.ld_a_n(1); a.ld_mem_a(FACING)
    a.xor_a(); a.ld_mem_a(CARRY)
    a.call("bd_draw")

    a.label("bd_loop")
    a.halt()
    a.bcall(BC_GETCSC)
    a.ld_b_a(); a.ld_a_mem(PREV_K); a.cp_b(); a.jr_z("bd_loop")
    a.ld_a_b(); a.ld_mem_a(PREV_K); a.or_a(); a.jr_z("bd_loop")

    a.cp_n(0x0F); a.jp_z("load_lvl")
    a.cp_n(0x02); a.jp_z("bd_left")
    a.cp_n(0x03); a.jp_z("bd_right")
    a.cp_n(0x04); a.jp_z("bd_climb")
    a.cp_n(0x01); a.jp_z("bd_crate")
    a.cp_n(0x36); a.jp_z("bd_crate")
    a.jp("bd_loop")

    a.label("bd_left")
    a.xor_a(); a.ld_mem_a(FACING)
    a.ld_a_mem(PX); a.or_a(); a.jp_z("bd_redraw")
    a.dec_a(); a.ld_d_a(); a.ld_a_mem(PY); a.ld_e_a()
    a.call("bd_try_step"); a.jp("bd_redraw")

    a.label("bd_right")
    a.ld_a_n(1); a.ld_mem_a(FACING)
    a.ld_a_mem(PX); a.cp_n(11); a.jp_nc("bd_redraw")
    a.inc_a(); a.ld_d_a(); a.ld_a_mem(PY); a.ld_e_a()
    a.call("bd_try_step"); a.jp("bd_redraw")

    a.label("bd_climb")
    a.ld_a_mem(PY); a.or_a(); a.jp_z("bd_redraw")
    a.ld_a_mem(PX); a.ld_d_a()
    a.ld_a_mem(FACING); a.or_a(); a.jr_nz("cl_r")
    a.ld_a_d(); a.or_a(); a.jp_z("bd_redraw"); a.dec_a(); a.ld_d_a(); a.jr("cl_chk")
    a.label("cl_r")
    a.ld_a_d(); a.cp_n(11); a.jp_nc("bd_redraw"); a.inc_a(); a.ld_d_a()
    a.label("cl_chk")
    a.ld_a_mem(PY); a.ld_e_a(); a.call("map_get")
    a.cp_n(1); a.jr_z("cl_has_blk")
    a.cp_n(2); a.jp_nz("bd_redraw")
    a.label("cl_has_blk")
    a.dec_e(); a.call("map_get")
    a.cp_n(1); a.jp_z("bd_redraw"); a.cp_n(2); a.jp_z("bd_redraw")
    a.ld_a_mem(CARRY); a.or_a(); a.jr_z("cl_do")
    a.ld_a_e(); a.or_a(); a.jp_z("bd_redraw")
    a.push_de(); a.dec_e(); a.call("map_get"); a.pop_de()
    a.cp_n(1); a.jp_z("bd_redraw"); a.cp_n(2); a.jp_z("bd_redraw")
    a.label("cl_do")
    a.ld_a_d(); a.ld_mem_a(PX); a.ld_a_e(); a.ld_mem_a(PY)
    a.ld_a_n(28); a.ld_b_n(14); a.bcall(BC_BEEP)
    a.jp("bd_after_move")

    a.label("bd_crate")
    a.ld_a_mem(PX); a.ld_d_a()
    a.ld_a_mem(FACING); a.or_a(); a.jr_nz("cr_r")
    a.ld_a_d(); a.or_a(); a.jp_z("bd_redraw"); a.dec_a(); a.ld_d_a(); a.jr("cr_go")
    a.label("cr_r")
    a.ld_a_d(); a.cp_n(11); a.jp_nc("bd_redraw"); a.inc_a(); a.ld_d_a()
    a.label("cr_go")
    a.ld_a_mem(PY); a.ld_e_a()
    a.ld_a_mem(CARRY); a.or_a(); a.jr_nz("cr_drop")
    a.call("map_get"); a.cp_n(2); a.jp_nz("bd_redraw")
    a.ld_a_e(); a.or_a(); a.jr_z("cr_take")
    a.push_de(); a.dec_e(); a.call("map_get"); a.pop_de()
    a.or_a(); a.jp_nz("bd_redraw")
    a.label("cr_take")
    a.xor_a(); a.call("map_set")
    a.ld_a_n(1); a.ld_mem_a(CARRY)
    a.ld_a_n(22); a.ld_b_n(18); a.bcall(BC_BEEP)
    a.jp("bd_redraw")

    a.label("cr_drop")
    a.call("map_get"); a.or_a(); a.jr_z("cr_fall")
    a.ld_a_e(); a.or_a(); a.jp_z("bd_redraw")
    a.dec_e(); a.call("map_get"); a.or_a(); a.jp_nz("bd_redraw")
    a.label("cr_fall")
    a.ld_a_e(); a.cp_n(6); a.jr_nc("cr_place")
    a.push_de(); a.inc_e(); a.call("map_get"); a.pop_de()
    a.or_a(); a.jr_nz("cr_place")
    a.inc_e(); a.jr("cr_fall")
    a.label("cr_place")
    a.ld_a_n(2); a.call("map_set")
    a.xor_a(); a.ld_mem_a(CARRY)
    a.ld_a_n(45); a.ld_b_n(18); a.bcall(BC_BEEP)
    a.jp("bd_redraw")

    a.label("bd_try_step")
    a.call("map_get"); a.cp_n(1); a.ret_z(); a.cp_n(2); a.ret_z()
    a.ld_a_mem(CARRY); a.or_a(); a.jr_z("ts_ok")
    a.ld_a_e(); a.or_a(); a.jr_z("ts_ok")
    a.push_de(); a.dec_e(); a.call("map_get"); a.pop_de()
    a.cp_n(1); a.ret_z(); a.cp_n(2); a.ret_z()
    a.label("ts_ok")
    a.ld_a_d(); a.ld_mem_a(PX); a.ld_a_e(); a.ld_mem_a(PY)
    a.label("grav_lp")
    a.ld_a_mem(PY); a.cp_n(6); a.jr_nc("grav_dn")
    a.inc_a(); a.ld_e_a(); a.ld_a_mem(PX); a.ld_d_a()
    a.call("map_get"); a.cp_n(1); a.jr_z("grav_dn"); a.cp_n(2); a.jr_z("grav_dn")
    a.ld_a_e(); a.ld_mem_a(PY); a.jr("grav_lp")
    a.label("grav_dn")
    a.ld_a_n(55); a.ld_b_n(8); a.bcall(BC_BEEP)
    a.ret()

    a.label("bd_redraw")
    a.label("bd_after_move")
    a.ld_a_mem(PX); a.ld_d_a(); a.ld_a_mem(PY); a.ld_e_a()
    a.call("map_get"); a.cp_n(3); a.jr_nz("bd_no_win")
    a.ld_a_n(20); a.ld_b_n(25); a.bcall(BC_BEEP)
    a.ld_a_n(15); a.ld_b_n(35); a.bcall(BC_BEEP)
    a.ld_a_mem(LEVEL); a.inc_a(); a.cp_n(3); a.jr_c("lvl_nxt"); a.xor_a()
    a.label("lvl_nxt")
    a.ld_mem_a(LEVEL); a.jp("load_lvl")

    a.label("bd_no_win")
    a.call("bd_draw"); a.jp("bd_loop")

    a.label("map_addr")
    a.push_bc()
    a.ld_a_e(); a.ld_l_a(); a.ld_h_n(0)
    a.add_hl_hl(); a.add_hl_hl()
    a.ld_a_h(); a.ld_b_a(); a.ld_a_l(); a.ld_c_a()
    a.add_hl_hl(); a.add_hl_bc()
    a.ld_a_d(); a.ld_c_a(); a.ld_b_n(0); a.add_hl_bc()
    a.ld_bc_nn(MAP_BUF); a.add_hl_bc()
    a.pop_bc(); a.ret()

    a.label("map_get")
    a.push_hl(); a.call("map_addr"); a.ld_a_hl(); a.pop_hl(); a.ret()
    a.label("map_set")
    a.push_hl(); a.call("map_addr"); a.ld_hl_a(); a.pop_hl(); a.ret()

    a.label("bd_draw")
    a.bcall(BC_GRBUFCLR)
    a.xor_a(); a.ld_mem_a(CUR_ROW); a.ld_mem_a(CUR_COL)
    a.ld_hl_nn("bd_hdr"); a.bcall(BC_VPUTS)
    a.ld_a_mem(LEVEL); a.add_a_n(ord('1')); a.bcall(BC_VPUTC)
    a.ld_hl_nn(MAP_BUF); a.ld_e_n(0)
    a.label("dr_row")
    a.ld_d_n(0)
    a.label("dr_col")
    a.ld_a_hl(); a.or_a(); a.jr_z("dr_skip")
    a.push_hl(); a.push_de()
    a.dec_a(); a.add_a_a(); a.add_a_a(); a.add_a_a()
    a.ld_hl_nn("bd_tiles"); a.ld_b_n(0); a.ld_c_a(); a.add_hl_bc()
    a.ex_de_hl()
    a.pop_bc(); a.push_bc()  # B=col, C=row
    a.call("blit_tile8")
    a.pop_de(); a.pop_hl()
    a.label("dr_skip")
    a.inc_hl(); a.inc_d(); a.ld_a_d(); a.cp_n(12); a.jr_nz("dr_col")
    a.inc_e(); a.ld_a_e(); a.cp_n(7); a.jr_nz("dr_row")

    a.ld_a_mem(PX); a.ld_b_a(); a.ld_a_mem(PY); a.ld_c_a()
    a.ld_de_nn("spr_pl"); a.call("blit_tile8")

    a.ld_a_mem(CARRY); a.or_a(); a.jr_z("dr_done")
    a.ld_a_mem(PY); a.or_a(); a.jr_z("dr_done")
    a.dec_a(); a.ld_c_a(); a.ld_a_mem(PX); a.ld_b_a()
    a.ld_de_nn("spr_crate"); a.call("blit_tile8")

    a.label("dr_done")
    a.call(ION_FASTCOPY)
    a.ret()

    # Clean byte-aligned 8x8 tile blit: B=col(0..11), C=row(0..6), DE=8B sprite
    a.label("blit_tile8")
    a.push_bc(); a.push_de(); a.push_hl()
    a.ld_a_c(); a.inc_a()
    a.ld_l_a(); a.ld_h_n(0)
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl() # *32
    a.push_de()
    a.ld_a_h(); a.ld_d_a(); a.ld_a_l(); a.ld_e_a()
    a.add_hl_hl(); a.add_hl_de()  # *96
    a.ld_d_n(0); a.ld_a_b(); a.ld_e_a(); a.add_hl_de()
    a.ld_de_nn(PLOT_SSCREEN); a.add_hl_de()
    a.pop_de()
    a.ld_b_n(8)
    a.label("bt8_lp")
    a.ld_a_de(); a.or_hl(); a.ld_hl_a()
    a.inc_de()
    a.push_bc(); a.ld_bc_nn(12); a.add_hl_bc(); a.pop_bc()
    a.djnz("bt8_lp")
    a.pop_hl(); a.pop_de(); a.pop_bc()
    a.ret()

    a.label("bd_hdr"); a.db("BLOCK DUDE LV\x00")
    a.label("bd_tiles")
    a.db(0xFF,0x89,0x89,0xFF,0xFF,0x98,0x98,0xFF) # 1: Brick
    a.label("spr_crate")
    a.db(0xFF,0xC3,0xA5,0x99,0x99,0xA5,0xC3,0xFF) # 2: Crate
    a.db(0x7E,0xFF,0xC3,0xCB,0xCB,0xC3,0xC3,0xFF) # 3: Exit Door
    a.label("spr_pl")
    a.db(0x3C,0x24,0x3C,0x18,0x7E,0x18,0x24,0x66)

    def encode_lvl(sx, sy, rows):
        mp = {'.':0, '#':1, 'B':2, 'E':3}
        out = bytearray([sx, sy])
        assert len(rows) == 7
        for r in rows:
            assert len(r) == 12
            out.extend(mp[ch] for ch in r)
        return bytes(out)

    a.label("lvl_data")
    # Level 1: 3-high wall with 2 crates on ground -> build 2-step stairs!
    a.db(encode_lvl(10, 5, [
        "............",
        "............",
        ".E..........",
        "###.........",
        "###.........",
        "###..B..B...",
        "############",
    ]))
    # Level 2: Pillar obstacle + 3 crates to bridge & climb!
    a.db(encode_lvl(10, 5, [
        "............",
        ".E..........",
        "##..........",
        "##..........",
        "##...#..B...",
        "##...#.BB...",
        "############",
    ]))
    # Level 3: Reverse climb right!
    a.db(encode_lvl(1, 5, [
        "............",
        "..........E.",
        ".........###",
        ".........###",
        "...B..#..###",
        "..BBB.#..###",
        "############",
    ]))

    return pack_8xp("BLOCKDUD", a.build(), "Block Dude TI-83+ Puzzle")

# =============================================================================
# 7. Game 3: PHOENIX8.8XP — TI-83+ Phoenix 60 FPS Vertical Space Shooter!
# =============================================================================
def build_phoenix_8xp():
    a = Z80Asm(USER_MEM_83P)
    PX      = 0x8600
    BX      = 0x8601
    BY      = 0x8602
    EX      = 0x8604  # 4 enemies: [x, y, dx, alive] * 4
    SCORE   = 0x8620
    FRAME   = 0x8623

    a.label("ph_restart")
    a.ld_a_n(44); a.ld_mem_a(PX)
    a.xor_a(); a.ld_mem_a(BY); a.ld_mem_a(FRAME)
    a.ld_hl_nn(0); a.ld_mem_hl(SCORE)
    a.ld_hl_nn(EX)
    for i in range(4):
        a.ld_hl_ind_n(8 + i * 22); a.inc_hl()
        a.ld_hl_ind_n(10 + (i & 1) * 6); a.inc_hl()
        a.ld_hl_ind_n(1 if (i & 1) == 0 else 0xFF); a.inc_hl()
        a.ld_hl_ind_n(1); a.inc_hl()

    a.label("ph_loop")
    a.halt()
    a.ld_a_mem(FRAME); a.inc_a(); a.ld_mem_a(FRAME)

    a.ld_a_n(0xFF); a.out_n_a(0x01)
    a.ld_a_n(0xFE); a.out_n_a(0x01)
    a.in_a_n(0x01); a.ld_b_a()
    a.bit_b(1); a.jr_nz("no_l")
    a.ld_a_mem(PX); a.cp_n(2); a.jr_c("no_l"); a.sub_n(2); a.ld_mem_a(PX)
    a.label("no_l")
    a.bit_b(2); a.jr_nz("no_r")
    a.ld_a_mem(PX); a.cp_n(86); a.jr_nc("no_r"); a.add_a_n(2); a.ld_mem_a(PX)
    a.label("no_r")

    a.ld_a_n(0xFF); a.out_n_a(0x01)
    a.ld_a_n(0xBF); a.out_n_a(0x01)
    a.in_a_n(0x01); a.bit_a(5); a.jr_nz("no_fire")
    a.ld_a_mem(BY); a.or_a(); a.jr_nz("no_fire")
    a.ld_a_mem(PX); a.add_a_n(3); a.ld_mem_a(BX)
    a.ld_a_n(50); a.ld_mem_a(BY)
    a.ld_a_n(18); a.ld_b_n(12); a.bcall(BC_BEEP)
    a.label("no_fire")

    a.ld_a_mem(BY); a.or_a(); a.jr_z("no_bul")
    a.sub_n(3); a.cp_n(8); a.jr_nc("bul_ok"); a.xor_a()
    a.label("bul_ok"); a.ld_mem_a(BY)
    a.label("no_bul")

    a.ld_hl_nn(EX); a.ld_b_n(4)
    a.label("en_lp")
    a.push_bc(); a.push_hl()
    a.ld_d_hl(); a.inc_hl(); a.ld_e_hl(); a.inc_hl(); a.ld_c_hl(); a.inc_hl(); a.ld_a_hl()
    a.or_a(); a.jr_nz("en_alive")
    a.ld_b_n(80); a.call(ION_RANDOM); a.add_a_n(4); a.ld_d_a()
    a.ld_e_n(9); a.ld_c_n(1)
    a.pop_hl(); a.push_hl()
    a.ld_hl_d(); a.inc_hl(); a.ld_hl_e(); a.inc_hl(); a.ld_hl_c(); a.inc_hl(); a.ld_hl_ind_n(1)
    a.jr("en_next")

    a.label("en_alive")
    a.ld_a_d(); a.add_a_c(); a.ld_d_a()
    a.cp_n(2); a.jr_nc("ex_l_ok"); a.ld_c_n(1); a.label("ex_l_ok")
    a.cp_n(86); a.jr_c("ex_r_ok"); a.ld_c_n(0xFF); a.label("ex_r_ok")
    a.ld_a_mem(FRAME); a.and_n(7); a.jr_nz("ey_ok")
    a.inc_e(); a.ld_a_e(); a.cp_n(54); a.jr_c("ey_ok"); a.ld_e_n(9)
    a.label("ey_ok")
    a.pop_hl(); a.push_hl()
    a.ld_hl_d(); a.inc_hl(); a.ld_hl_e(); a.inc_hl(); a.ld_hl_c()
    a.ld_a_mem(BY); a.or_a(); a.jr_z("en_next")
    a.sub_e(); a.cp_n(8); a.jr_nc("en_next")
    a.ld_a_mem(BX); a.sub_d(); a.cp_n(8); a.jr_nc("en_next")
    a.xor_a(); a.ld_mem_a(BY)
    a.pop_hl(); a.push_hl(); a.inc_hl(); a.inc_hl(); a.inc_hl(); a.ld_hl_ind_n(0)
    a.ld_hl_mem(SCORE); a.ld_de_nn(10); a.add_hl_de(); a.ld_mem_hl(SCORE)
    a.ld_a_n(42); a.ld_b_n(16); a.bcall(BC_BEEP)
    a.label("en_next")
    a.pop_hl(); a.ld_de_nn(4); a.add_hl_de()
    a.pop_bc(); a.djnz("en_lp")

    a.bcall(BC_GRBUFCLR)
    a.xor_a(); a.ld_mem_a(CUR_ROW); a.ld_mem_a(CUR_COL)
    a.ld_hl_nn("ph_hdr"); a.bcall(BC_VPUTS)
    a.ld_hl_mem(SCORE); a.bcall(BC_DISPHL_B)

    a.ld_b_n(6)
    a.label("st_lp")
    a.push_bc()
    a.ld_a_b(); a.add_a_a(); a.add_a_a(); a.add_a_a(); a.add_a_a(); a.sub_n(5); a.ld_e_a()
    a.ld_a_mem(FRAME); a.add_a_b(); a.add_a_b(); a.add_a_b(); a.add_a_b(); a.add_a_b(); a.and_n(0x37); a.add_a_n(9)
    a.call(ION_GETPIXEL); a.or_hl(); a.ld_hl_a()
    a.pop_bc(); a.djnz("st_lp")

    a.ld_hl_nn(EX); a.ld_b_n(4)
    a.label("den_lp")
    a.push_bc(); a.push_hl()
    a.ld_a_hl(); a.inc_hl(); a.ld_c_hl(); a.inc_hl(); a.inc_hl(); a.ld_d_hl()
    a.inc_d(); a.dec_d(); a.jr_z("den_sk")
    a.ld_b_a(); a.ld_a_c(); a.ld_l_a(); a.ld_a_b()
    a.ld_b_n(6); a.ld_de_nn("spr_alien"); a.call(ION_PUTSPR)
    a.label("den_sk")
    a.pop_hl(); a.ld_de_nn(4); a.add_hl_de()
    a.pop_bc(); a.djnz("den_lp")

    a.ld_a_mem(BY); a.or_a(); a.jr_z("db_sk")
    a.ld_l_a(); a.ld_a_mem(BX); a.ld_b_n(4); a.ld_de_nn("spr_bul"); a.call(ION_PUTSPR)
    a.label("db_sk")

    a.ld_a_mem(PX); a.ld_l_n(55); a.ld_b_n(7); a.ld_de_nn("spr_ship"); a.call(ION_PUTSPR)
    a.call(ION_FASTCOPY)
    a.jp("ph_loop")

    a.label("ph_hdr");    a.db("PHOENIX \x00")
    a.label("spr_ship");  a.db(0x18,0x18,0x3C,0x7E,0xFF,0xDB,0x81)
    a.label("spr_alien"); a.db(0x42,0x3C,0x7E,0xDB,0xFF,0x24)
    a.label("spr_bul");   a.db(0x80,0x80,0x80,0x80)
    return pack_8xp("PHOENIX8", a.build(), "Phoenix 83 TI-83+ Shooter")

# =============================================================================
# 8. Game 4: FALLDOWN.8XP — TI-83+ 1P/2P [NET2P] Falldown!
# =============================================================================
def build_falldown_8xp():
    a = Z80Asm(USER_MEM_83P)
    P1X     = 0x8600
    P1Y     = 0x8601
    P2X     = 0x8602
    P2Y     = 0x8603
    P2_ON   = 0x8604
    SCORE   = 0x8606
    FRAME   = 0x8608
    FLOORS  = 0x8610

    a.label("fd_start")
    a.ld_a_n(30); a.ld_mem_a(P1X); a.ld_a_n(20); a.ld_mem_a(P1Y)
    a.ld_a_n(60); a.ld_mem_a(P2X); a.ld_a_n(20); a.ld_mem_a(P2Y)
    a.xor_a(); a.ld_mem_a(FRAME); a.ld_mem_a(P2_ON)
    a.ld_hl_nn(0); a.ld_mem_hl(SCORE)
    a.ld_hl_nn(FLOORS)
    for fy, gx in [(26, 40), (40, 14), (54, 64), (12, 28)]:
        a.ld_hl_ind_n(fy); a.inc_hl(); a.ld_hl_ind_n(gx); a.inc_hl()

    a.label("fd_loop")
    a.halt()
    a.ld_a_mem(FRAME); a.inc_a(); a.ld_mem_a(FRAME)

    a.in_a_n(0x15); a.ld_c_a()
    a.bit_c(7); a.jr_nz("no_p2_act")
    a.ld_a_n(1); a.ld_mem_a(P2_ON)
    a.label("no_p2_act")

    a.ld_a_n(0xFF); a.out_n_a(0x01); a.ld_a_n(0xFE); a.out_n_a(0x01)
    a.in_a_n(0x01); a.ld_b_a()
    a.bit_b(1); a.jr_nz("p1_nr")
    a.ld_a_mem(P1X); a.cp_n(2); a.jr_c("p1_nr"); a.sub_n(2); a.ld_mem_a(P1X)
    a.label("p1_nr")
    a.bit_b(2); a.jr_nz("p1_dn")
    a.ld_a_mem(P1X); a.cp_n(88); a.jr_nc("p1_dn"); a.add_a_n(2); a.ld_mem_a(P1X)
    a.label("p1_dn")

    a.ld_a_mem(P2_ON); a.or_a(); a.jr_z("p2_dn")
    a.bit_c(1); a.jr_nz("p2_nr")
    a.ld_a_mem(P2X); a.cp_n(2); a.jr_c("p2_nr"); a.sub_n(2); a.ld_mem_a(P2X)
    a.label("p2_nr")
    a.bit_c(2); a.jr_nz("p2_dn")
    a.ld_a_mem(P2X); a.cp_n(88); a.jr_nc("p2_dn"); a.add_a_n(2); a.ld_mem_a(P2X)
    a.label("p2_dn")

    a.ld_a_mem(FRAME); a.and_n(1); a.jr_nz("fl_skip")
    a.ld_hl_nn(FLOORS); a.ld_b_n(4)
    a.label("fl_lp")
    a.ld_a_hl(); a.dec_a(); a.cp_n(10); a.jr_nc("fl_ok")
    a.ld_a_n(62); a.ld_hl_a(); a.inc_hl()
    a.push_bc(); a.ld_b_n(72); a.call(ION_RANDOM); a.pop_bc()
    a.add_a_n(4); a.ld_hl_a(); a.inc_hl()
    a.push_hl(); a.ld_hl_mem(SCORE); a.inc_hl(); a.ld_mem_hl(SCORE); a.pop_hl()
    a.jr("fl_nxt")
    a.label("fl_ok"); a.ld_hl_a(); a.inc_hl(); a.inc_hl()
    a.label("fl_nxt"); a.djnz("fl_lp")
    a.label("fl_skip")

    a.ld_hl_nn(P1X); a.call("fd_step_ball")
    a.ld_a_mem(P2_ON); a.or_a(); a.jr_z("p2_st_sk")
    a.ld_hl_nn(P2X); a.call("fd_step_ball")
    a.label("p2_st_sk")

    a.ld_a_mem(P1Y); a.cp_n(10); a.jr_nc("p1_ok")
    a.ld_a_n(60); a.ld_b_n(30); a.bcall(BC_BEEP); a.jp("fd_start")
    a.label("p1_ok")
    a.ld_a_mem(P2_ON); a.or_a(); a.jr_z("fd_draw")
    a.ld_a_mem(P2Y); a.cp_n(10); a.jr_nc("fd_draw")
    a.ld_a_n(25); a.ld_b_n(30); a.bcall(BC_BEEP); a.jp("fd_start")

    a.label("fd_draw")
    a.bcall(BC_GRBUFCLR)
    a.xor_a(); a.ld_mem_a(CUR_ROW); a.ld_mem_a(CUR_COL)
    a.ld_hl_nn("fd_hdr"); a.bcall(BC_VPUTS)
    a.ld_hl_mem(SCORE); a.bcall(BC_DISPHL_B)

    a.ld_hl_nn(FLOORS); a.ld_b_n(4)
    a.label("dfl_lp")
    a.push_bc(); a.push_hl()
    a.ld_d_hl(); a.inc_hl(); a.ld_c_hl()
    a.ld_e_n(0)
    a.label("dfl_x")
    a.ld_a_e(); a.sub_c(); a.cp_n(16); a.jr_c("dfl_gap")
    a.ld_a_d(); a.call(ION_GETPIXEL); a.or_hl(); a.ld_hl_a()
    a.ld_a_d(); a.inc_a(); a.call(ION_GETPIXEL); a.or_hl(); a.ld_hl_a()
    a.label("dfl_gap")
    a.inc_e(); a.ld_a_e(); a.cp_n(96); a.jr_nz("dfl_x")
    a.pop_hl(); a.inc_hl(); a.inc_hl()
    a.pop_bc(); a.djnz("dfl_lp")

    a.ld_a_mem(P1Y); a.ld_l_a(); a.ld_a_mem(P1X); a.ld_b_n(5); a.ld_de_nn("spr_p1")
    a.call(ION_PUTSPR)
    a.ld_a_mem(P2_ON); a.or_a(); a.jr_z("dp2_sk")
    a.ld_a_mem(P2Y); a.ld_l_a(); a.ld_a_mem(P2X); a.ld_b_n(5); a.ld_de_nn("spr_p2")
    a.call(ION_PUTSPR)
    a.label("dp2_sk")
    a.call(ION_FASTCOPY)
    a.jp("fd_loop")

    a.label("fd_step_ball")
    a.push_hl()
    a.ld_d_hl(); a.inc_hl(); a.ld_e_hl()
    a.ld_a_e(); a.add_a_n(2); a.ld_e_a()
    a.cp_n(58); a.jr_c("sb_fl"); a.ld_e_n(58)
    a.label("sb_fl")
    a.ld_hl_nn(FLOORS); a.ld_b_n(4)
    a.label("sb_lp")
    a.ld_a_hl(); a.inc_hl(); a.ld_c_hl(); a.inc_hl()
    a.sub_e(); a.cp_n(7); a.jr_nc("sb_nx"); a.cp_n(1); a.jr_c("sb_nx")
    a.ld_a_d(); a.sub_c(); a.cp_n(12); a.jr_c("sb_nx")
    a.dec_hl(); a.dec_hl(); a.ld_a_hl(); a.inc_hl(); a.inc_hl()
    a.sub_n(5); a.ld_e_a()
    a.label("sb_nx")
    a.djnz("sb_lp")
    a.pop_hl(); a.inc_hl(); a.ld_hl_e()
    a.ret()

    a.label("fd_hdr"); a.db("FALLDOWN \x00")
    a.label("spr_p1"); a.db(0x70,0xF8,0xF8,0xF8,0x70)
    a.label("spr_p2"); a.db(0x70,0x88,0xA8,0x88,0x70)
    return pack_8xp("FALLDOWN", a.build(), "Falldown 1P/2P TI-83+ Game")

# =============================================================================
# 9. Emit VM Header, Open OS Header + ROM Stubs, and 4 Bundled Games!
# =============================================================================
def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i:i+16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)

def build_vm_header():
    prefix = ROOT / "ti86_io_vm_gen"
    subprocess.run([
        sys.executable, str(VMCC),
        str(ROOT / "ti86_io_vm.c"),
        "-o", str(prefix),
        "--stack", "512",
        "--prefix", "TI86_IO_VM",
    ], check=True)
    hdr_txt = (ROOT / "ti86_io_vm_gen.h").read_text()
    code_bin = (ROOT / "ti86_io_vm_gen.code.bin").read_bytes()
    data_bin = (ROOT / "ti86_io_vm_gen.data.bin").read_bytes()
    nz = [i for i, b in enumerate(data_bin) if b != 0]
    d_off = nz[0] if nz else 0
    d_slice = data_bin[d_off:nz[-1] + 1] if nz else b"\x00"

    out = [
        "/* Auto-generated by tools/gen_ti86_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        hdr_txt,
        f"#define TI86_IO_VM_DATA_INIT_OFF {d_off}u",
        f"#define TI86_IO_VM_DATA_INIT_LEN {len(d_slice)}u",
        fmt_c_array("ti86_io_vm_code", code_bin),
        fmt_c_array("ti86_io_vm_data_init", d_slice),
    ]
    (ROOT / "ti86_io_vm_gen.h").write_text("\n".join(out) + "\n")
    for ext in (".code.bin", ".data.bin"):
        p = ROOT / f"ti86_io_vm_gen{ext}"
        if p.exists():
            p.unlink()
    print(f"Generated ti86_io_vm_gen.h: code={len(code_bin)} B, data={len(data_bin)} B")

def main():
    build_vm_header()
    os_rom, rom_stubs = build_open_ti_os()
    stub_lines = [
        f"#define TI86_ROM_STUB_COUNT {len(rom_stubs)}u",
        "typedef struct { uint16_t rom_addr; uint16_t os_target; } ti86_rom_stub_t;",
        f"static const ti86_rom_stub_t ti86_rom_stubs[{len(rom_stubs)}] PROGMEM = {{",
    ]
    for ra, tgt in rom_stubs:
        stub_lines.append(f"    {{ 0x{ra:04X}u, 0x{tgt:04X}u }},")
    stub_lines.append("};")

    os_hdr = "\n".join([
        "/* Auto-generated by tools/gen_ti86_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        f"#define TI86_OPEN_OS_SIZE {len(os_rom)}u",
        fmt_c_array("ti86_open_os", os_rom),
        *stub_lines,
    ]) + "\n"
    (ROOT / "ti86_os_gen.h").write_text(os_hdr)
    print(f"Generated ti86_os_gen.h: {len(os_rom)} B, {len(rom_stubs)} ROM call stubs")

    def_dir = ROOT / "default"
    for fname, blob in [
        ("SNAKE86.86P",  build_snake86_86p()),
        ("BLOCKDUD.8XP", build_blockdude_8xp()),
        ("PHOENIX8.8XP", build_phoenix_8xp()),
        ("FALLDOWN.8XP", build_falldown_8xp()),
    ]:
        (def_dir / fname).write_bytes(blob)
        print(f"Generated default/{fname}: {len(blob)} B")

if __name__ == "__main__":
    main()
