#!/usr/bin/env python3
"""
Generate UMSX (MSX1) Clean-Room Open BIOS + MSX-BASIC 1.0 + 2 Bundled 16K SCREEN 2 Games:
  1) msx_bios_gen.h     : 8 KiB Clean-Room Open MSX1 BIOS ($0000-$1FFF) with authentic
                          MSX1 jump vectors ($0041-$0156), 8x8 MSX font at $1BBF,
                          "AB" cartridge auto-boot ($4000/$8000), and interactive
                          SCREEN 0 MSX-BASIC 1.0 shell.
  2) default/KNIGHT.ROM : 16 KiB MSX1 "AB" cartridge ($4000-$7FFF) — MSX Castle Knight
                          (SCREEN 2 per-scanline shaded masonry, 16x16 hardware sprites,
                          3-ch AY-3-8910 baroque chiptune & SFX).
  3) default/MSX2P.ROM  : 16 KiB MSX1 "AB" cartridge ($4000-$7FFF) — MSX Star Arena 2P
                          (SCREEN 2 space station arena, 16x16 P1/P2 starfighter sprites,
                          dual MSX joysticks via AY-3-8910 Port A/B, 2P lockstep netplay).
"""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent.parent

# Crisp 8x8 MSX1-style bitmap font (5-6 px wide in bits 7..2 so SCREEN 0 6:4 & SCREEN 2 8:5 look super sharp!)
FONT_GLYPHS = {
    ' ': [0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00],
    '!': [0x30,0x30,0x30,0x30,0x30,0x00,0x30,0x00],
    '"': [0x6C,0x6C,0x24,0x00,0x00,0x00,0x00,0x00],
    '#': [0x6C,0xFE,0x6C,0x6C,0xFE,0x6C,0x00,0x00],
    '$': [0x30,0x7C,0xC0,0x78,0x0C,0xF8,0x30,0x00],
    '%': [0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00,0x00],
    '&': [0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00],
    "'": [0x30,0x30,0x60,0x00,0x00,0x00,0x00,0x00],
    '(': [0x18,0x30,0x60,0x60,0x60,0x30,0x18,0x00],
    ')': [0x60,0x30,0x18,0x18,0x18,0x30,0x60,0x00],
    '*': [0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00],
    '+': [0x00,0x30,0x30,0xFC,0x30,0x30,0x00,0x00],
    ',': [0x00,0x00,0x00,0x00,0x00,0x30,0x30,0x60],
    '-': [0x00,0x00,0x00,0xFC,0x00,0x00,0x00,0x00],
    '.': [0x00,0x00,0x00,0x00,0x00,0x30,0x30,0x00],
    '/': [0x06,0x0C,0x18,0x30,0x60,0xC0,0x00,0x00],
    '0': [0x7C,0xC6,0xCE,0xD6,0xE6,0xC6,0x7C,0x00],
    '1': [0x30,0x70,0x30,0x30,0x30,0x30,0xFC,0x00],
    '2': [0x78,0xCC,0x0C,0x38,0x60,0xCC,0xFC,0x00],
    '3': [0x78,0xCC,0x0C,0x38,0x0C,0xCC,0x78,0x00],
    '4': [0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x0C,0x00],
    '5': [0xFC,0xC0,0xF8,0x0C,0x0C,0xCC,0x78,0x00],
    '6': [0x38,0x60,0xC0,0xF8,0xCC,0xCC,0x78,0x00],
    '7': [0xFC,0xCC,0x0C,0x18,0x30,0x30,0x30,0x00],
    '8': [0x78,0xCC,0xCC,0x78,0xCC,0xCC,0x78,0x00],
    '9': [0x78,0xCC,0xCC,0x7C,0x0C,0x18,0x70,0x00],
    ':': [0x00,0x30,0x30,0x00,0x30,0x30,0x00,0x00],
    ';': [0x00,0x30,0x30,0x00,0x30,0x30,0x60,0x00],
    '<': [0x18,0x30,0x60,0xC0,0x60,0x30,0x18,0x00],
    '=': [0x00,0x00,0xFC,0x00,0xFC,0x00,0x00,0x00],
    '>': [0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00],
    '?': [0x78,0xCC,0x0C,0x18,0x30,0x00,0x30,0x00],
    '@': [0x7C,0xC6,0xDE,0xDE,0xDC,0xC0,0x7C,0x00],
    'A': [0x30,0x78,0xCC,0xCC,0xFC,0xCC,0xCC,0x00],
    'B': [0xF8,0xCC,0xCC,0xF8,0xCC,0xCC,0xF8,0x00],
    'C': [0x7C,0xC6,0xC0,0xC0,0xC0,0xC6,0x7C,0x00],
    'D': [0xF0,0xD8,0xCC,0xCC,0xCC,0xD8,0xF0,0x00],
    'E': [0xFC,0xC0,0xC0,0xF0,0xC0,0xC0,0xFC,0x00],
    'F': [0xFC,0xC0,0xC0,0xF0,0xC0,0xC0,0xC0,0x00],
    'G': [0x7C,0xC6,0xC0,0xCE,0xC6,0xC6,0x7E,0x00],
    'H': [0xCC,0xCC,0xCC,0xFC,0xCC,0xCC,0xCC,0x00],
    'I': [0x78,0x30,0x30,0x30,0x30,0x30,0x78,0x00],
    'J': [0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00],
    'K': [0xCC,0xD8,0xF0,0xE0,0xF0,0xD8,0xCC,0x00],
    'L': [0xC0,0xC0,0xC0,0xC0,0xC0,0xC0,0xFC,0x00],
    'M': [0xC6,0xEE,0xFE,0xD6,0xC6,0xC6,0xC6,0x00],
    'N': [0xCC,0xEC,0xFC,0xDC,0xCC,0xCC,0xCC,0x00],
    'O': [0x78,0xCC,0xCC,0xCC,0xCC,0xCC,0x78,0x00],
    'P': [0xF8,0xCC,0xCC,0xF8,0xC0,0xC0,0xC0,0x00],
    'Q': [0x78,0xCC,0xCC,0xCC,0xDC,0xD8,0x6C,0x00],
    'R': [0xF8,0xCC,0xCC,0xF8,0xD8,0xCC,0xCC,0x00],
    'S': [0x78,0xCC,0xC0,0x78,0x0C,0xCC,0x78,0x00],
    'T': [0xFC,0x30,0x30,0x30,0x30,0x30,0x30,0x00],
    'U': [0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0x78,0x00],
    'V': [0xCC,0xCC,0xCC,0xCC,0xCC,0x78,0x30,0x00],
    'W': [0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00],
    'X': [0xCC,0xCC,0x78,0x30,0x78,0xCC,0xCC,0x00],
    'Y': [0xCC,0xCC,0xCC,0x78,0x30,0x30,0x30,0x00],
    'Z': [0xFC,0x0C,0x18,0x30,0x60,0xC0,0xFC,0x00],
    '[': [0x78,0x60,0x60,0x60,0x60,0x60,0x78,0x00],
    '\\': [0xC0,0x60,0x30,0x18,0x0C,0x06,0x00,0x00],
    ']': [0x78,0x18,0x18,0x18,0x18,0x18,0x78,0x00],
    '^': [0x30,0x78,0xCC,0x00,0x00,0x00,0x00,0x00],
    '_': [0x00,0x00,0x00,0x00,0x00,0x00,0xFC,0x00],
    '`': [0x60,0x30,0x18,0x00,0x00,0x00,0x00,0x00],
    'a': [0x00,0x00,0x78,0x0C,0x7C,0xCC,0x7C,0x00],
    'b': [0xC0,0xC0,0xF8,0xCC,0xCC,0xCC,0xF8,0x00],
    'c': [0x00,0x00,0x78,0xCC,0xC0,0xCC,0x78,0x00],
    'd': [0x0C,0x0C,0x7C,0xCC,0xCC,0xCC,0x7C,0x00],
    'e': [0x00,0x00,0x78,0xCC,0xFC,0xC0,0x78,0x00],
    'f': [0x38,0x60,0xF8,0x60,0x60,0x60,0x60,0x00],
    'g': [0x00,0x00,0x7C,0xCC,0xCC,0x7C,0x0C,0x78],
    'h': [0xC0,0xC0,0xF8,0xCC,0xCC,0xCC,0xCC,0x00],
    'i': [0x30,0x00,0x70,0x30,0x30,0x30,0x78,0x00],
    'j': [0x18,0x00,0x38,0x18,0x18,0x18,0x98,0x70],
    'k': [0xC0,0xC0,0xCC,0xD8,0xF0,0xD8,0xCC,0x00],
    'l': [0x70,0x30,0x30,0x30,0x30,0x30,0x78,0x00],
    'm': [0x00,0x00,0xEC,0xFE,0xD6,0xC6,0xC6,0x00],
    'n': [0x00,0x00,0xF8,0xCC,0xCC,0xCC,0xCC,0x00],
    'o': [0x00,0x00,0x78,0xCC,0xCC,0xCC,0x78,0x00],
    'p': [0x00,0x00,0xF8,0xCC,0xCC,0xF8,0xC0,0xC0],
    'q': [0x00,0x00,0x7C,0xCC,0xCC,0x7C,0x0C,0x0C],
    'r': [0x00,0x00,0xD8,0xEC,0xC0,0xC0,0xC0,0x00],
    's': [0x00,0x00,0x7C,0xC0,0x78,0x0C,0xF8,0x00],
    't': [0x60,0x60,0xF8,0x60,0x60,0x60,0x38,0x00],
    'u': [0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x7C,0x00],
    'v': [0x00,0x00,0xCC,0xCC,0xCC,0x78,0x30,0x00],
    'w': [0x00,0x00,0xC6,0xC6,0xD6,0xFE,0x6C,0x00],
    'x': [0x00,0x00,0xCC,0x78,0x30,0x78,0xCC,0x00],
    'y': [0x00,0x00,0xCC,0xCC,0xCC,0x7C,0x0C,0x78],
    'z': [0x00,0x00,0xFC,0x18,0x30,0x60,0xFC,0x00],
    '{': [0x1C,0x30,0x30,0xE0,0x30,0x30,0x1C,0x00],
    '|': [0x30,0x30,0x30,0x30,0x30,0x30,0x30,0x00],
    '}': [0xE0,0x30,0x30,0x1C,0x30,0x30,0xE0,0x00],
    '~': [0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00],
    '\x7f': [0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF],
}


def build_font_bytes():
    out = bytearray()
    for c in range(32, 128):
        ch = chr(c)
        out.extend(FONT_GLYPHS.get(ch, [0] * 8))
    assert len(out) == 96 * 8
    return bytes(out)


class Z80Asm:
    """Compact two-pass Z80 assembler."""
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        assert name not in self.labels, f"dup label {name}"
        self.labels[name] = self.pc

    def org_pad(self, addr, fill=0x00):
        assert addr >= self.pc, f"org_pad backwards: {hex(addr)} < {hex(self.pc)}"
        self.buf.extend([fill] * (addr - self.pc))

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            elif isinstance(v, str):
                self.buf.extend(v.encode("ascii"))
            else:
                self.buf.append(v & 0xFF)

    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((len(self.buf), "abs16", v))
                self.buf.extend(b"\x00\x00")
            else:
                self.buf.append(v & 0xFF)
                self.buf.append((v >> 8) & 0xFF)

    def _imm16(self, v):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), "abs16", v))
            self.buf.extend(b"\x00\x00")
        else:
            self.buf.append(v & 0xFF)
            self.buf.append((v >> 8) & 0xFF)

    def _rel8(self, target):
        self.fixups.append((len(self.buf), "rel8", target))
        self.buf.append(0)

    def finish(self, pad_to=None, fill=0xFF):
        for pos, kind, name in self.fixups:
            assert name in self.labels, f"undefined label {name}"
            addr = self.labels[name]
            if kind == "abs16":
                self.buf[pos] = addr & 0xFF
                self.buf[pos + 1] = (addr >> 8) & 0xFF
            elif kind == "rel8":
                rel = addr - (self.org + pos + 1)
                assert -128 <= rel <= 127, f"rel8 overflow to {name}: {rel}"
                self.buf[pos] = rel & 0xFF
        if pad_to is not None:
            assert len(self.buf) <= pad_to, f"ROM overflow: {len(self.buf)} > {pad_to}"
            self.buf.extend([fill] * (pad_to - len(self.buf)))
        return bytes(self.buf)

    # Core Z80 instructions
    def nop(self): self.db(0x00)
    def halt(self): self.db(0x76)
    def di(self): self.db(0xF3)
    def ei(self): self.db(0xFB)
    def im1(self): self.db(0xED, 0x56)
    def ret(self): self.db(0xC9)
    def ret_z(self): self.db(0xC8)
    def ret_nz(self): self.db(0xC0)
    def ret_c(self): self.db(0xD8)
    def ret_nc(self): self.db(0xD0)
    def reti(self): self.db(0xED, 0x4D)
    def ex_de_hl(self): self.db(0xEB)
    def ex_af(self): self.db(0x08)
    def ldir(self): self.db(0xED, 0xB0)
    def cpl(self): self.db(0x2F)
    def scf(self): self.db(0x37)
    def rrca(self): self.db(0x0F)
    def rlca(self): self.db(0x07)
    def rra(self): self.db(0x1F)
    def rla(self): self.db(0x17)

    def push_bc(self): self.db(0xC5)
    def push_de(self): self.db(0xD5)
    def push_hl(self): self.db(0xE5)
    def push_af(self): self.db(0xF5)
    def pop_bc(self): self.db(0xC1)
    def pop_de(self): self.db(0xD1)
    def pop_hl(self): self.db(0xE1)
    def pop_af(self): self.db(0xF1)

    def ld_a_n(self, n): self.db(0x3E, n)
    def ld_b_n(self, n): self.db(0x06, n)
    def ld_c_n(self, n): self.db(0x0E, n)
    def ld_d_n(self, n): self.db(0x16, n)
    def ld_e_n(self, n): self.db(0x1E, n)
    def ld_h_n(self, n): self.db(0x26, n)
    def ld_l_n(self, n): self.db(0x2E, n)

    def ld_bc_nn(self, v): self.db(0x01); self._imm16(v)
    def ld_de_nn(self, v): self.db(0x11); self._imm16(v)
    def ld_hl_nn(self, v): self.db(0x21); self._imm16(v)
    def ld_sp_nn(self, v): self.db(0x31); self._imm16(v)

    def ld_a_mem(self, v): self.db(0x3A); self._imm16(v)
    def ld_mem_a(self, v): self.db(0x32); self._imm16(v)
    def ld_hl_mem(self, v): self.db(0x2A); self._imm16(v)
    def ld_mem_hl(self, v): self.db(0x22); self._imm16(v)
    def ld_a_hl(self): self.db(0x7E)
    def ld_hl_a(self): self.db(0x77)
    def ld_hl_n(self, n): self.db(0x36, n)
    def ld_a_de(self): self.db(0x1A)
    def ld_de_a(self): self.db(0x12)
    def ld_a_bc(self): self.db(0x0A)
    def ld_bc_a(self): self.db(0x02)

    def ld_r_r(self, dst, src):
        m = {'B':0,'C':1,'D':2,'E':3,'H':4,'L':5,'(HL)':6,'A':7}
        self.db(0x40 | (m[dst] << 3) | m[src])

    def inc_a(self): self.db(0x3C)
    def dec_a(self): self.db(0x3D)
    def inc_b(self): self.db(0x04)
    def dec_b(self): self.db(0x05)
    def inc_c(self): self.db(0x0C)
    def dec_c(self): self.db(0x0D)
    def inc_d(self): self.db(0x14)
    def dec_d(self): self.db(0x15)
    def inc_e(self): self.db(0x1C)
    def dec_e(self): self.db(0x1D)
    def inc_h(self): self.db(0x24)
    def dec_h(self): self.db(0x25)
    def inc_l(self): self.db(0x2C)
    def dec_l(self): self.db(0x2D)
    def inc_hl_m(self): self.db(0x34)
    def dec_hl_m(self): self.db(0x35)
    def inc_bc(self): self.db(0x03)
    def dec_bc(self): self.db(0x0B)
    def inc_de(self): self.db(0x13)
    def dec_de(self): self.db(0x1B)
    def inc_hl(self): self.db(0x23)
    def dec_hl(self): self.db(0x2B)

    def add_a_n(self, n): self.db(0xC6, n)
    def add_a_b(self): self.db(0x80)
    def add_a_c(self): self.db(0x81)
    def add_a_d(self): self.db(0x82)
    def add_a_e(self): self.db(0x83)
    def add_a_l(self): self.db(0x85)
    def add_a_a(self): self.db(0x87)
    def adc_a_n(self, n): self.db(0xCE, n)
    def sub_n(self, n): self.db(0xD6, n)
    def sub_b(self): self.db(0x90)
    def sub_c(self): self.db(0x91)
    def sub_e(self): self.db(0x93)
    def sub_hl(self): self.db(0x96)
    def and_n(self, n): self.db(0xE6, n)
    def and_a(self): self.db(0xA7)
    def and_b(self): self.db(0xA0)
    def or_n(self, n): self.db(0xF6, n)
    def or_a(self): self.db(0xB7)
    def or_b(self): self.db(0xB0)
    def or_c(self): self.db(0xB1)
    def or_e(self): self.db(0xB3)
    def xor_a(self): self.db(0xAF)
    def xor_n(self, n): self.db(0xEE, n)
    def xor_b(self): self.db(0xA8)
    def cp_n(self, n): self.db(0xFE, n)
    def cp_b(self): self.db(0xB8)
    def cp_c(self): self.db(0xB9)
    def cp_d(self): self.db(0xBA)
    def cp_e(self): self.db(0xBB)
    def cp_hl(self): self.db(0xBE)
    def add_hl_bc(self): self.db(0x09)
    def add_hl_de(self): self.db(0x19)
    def add_hl_hl(self): self.db(0x29)
    def srl_a(self): self.db(0xCB, 0x3F)
    def sla_a(self): self.db(0xCB, 0x27)
    def bit_a(self, b): self.db(0xCB, 0x47 | (b << 3))
    def bit_b(self, b): self.db(0xCB, 0x40 | (b << 3))
    def bit_e(self, b): self.db(0xCB, 0x43 | (b << 3))

    def jp(self, v): self.db(0xC3); self._imm16(v)
    def jp_z(self, v): self.db(0xCA); self._imm16(v)
    def jp_nz(self, v): self.db(0xC2); self._imm16(v)
    def jp_c(self, v): self.db(0xDA); self._imm16(v)
    def jp_nc(self, v): self.db(0xD2); self._imm16(v)
    def jp_hl(self): self.db(0xE9)
    def jr(self, t): self.db(0x18); self._rel8(t)
    def jr_z(self, t): self.db(0x28); self._rel8(t)
    def jr_nz(self, t): self.db(0x20); self._rel8(t)
    def jr_c(self, t): self.db(0x38); self._rel8(t)
    def jr_nc(self, t): self.db(0x30); self._rel8(t)
    def djnz(self, t): self.db(0x10); self._rel8(t)
    def call(self, v): self.db(0xCD); self._imm16(v)
    def call_z(self, v): self.db(0xCC); self._imm16(v)
    def call_nz(self, v): self.db(0xC4); self._imm16(v)
    def call_c(self, v): self.db(0xDC); self._imm16(v)
    def call_nc(self, v): self.db(0xD4); self._imm16(v)

    def out_n_a(self, p): self.db(0xD3, p)
    def in_a_n(self, p): self.db(0xDB, p)
    def out_c_a(self): self.db(0xED, 0x79)
    def in_a_c(self): self.db(0xED, 0x78)


# =============================================================================
# 1. Clean-Room Open MSX1 BIOS ($0000-$1FFF, 8 KiB) + MSX-BASIC 1.0 Shell
# =============================================================================
def build_open_msx_bios(font_bytes):
    a = Z80Asm(0x0000)

    # Standard MSX1 System RAM variables
    LINLEN = 0xF3AF
    TXTNAM = 0xF3B3
    T32NAM = 0xF3B7
    RG0SAV = 0xF3DF
    STATFL = 0xF3E7
    FORCLR = 0xF3E9
    BAKCLR = 0xF3EA
    BDRCLR = 0xF3EB
    CSRY   = 0xF3DC
    CSRX   = 0xF3DD
    SCRMOD = 0xFCAF
    JIFFY  = 0xFC9E
    H_TIMI = 0xFD9F
    # Open MSX-BASIC shell scratch in $F800-$F8FF
    SH_PREV_KEY = 0xF800
    SH_CUR_LEN  = 0xF801
    SH_ROW      = 0xF802
    SH_COL      = 0xF803
    SH_LINE     = 0xF810

    # $0000: CHKRAM (Cold Boot)
    a.di()
    a.jp("cold_boot")
    a.org_pad(0x0004)
    a.dw(0x1BBF)  # CGTABL -> MSX1 8x8 font at $1BBF
    a.db(0x98, 0x98)  # $0006 VDP.DR, $0007 VDP.DW
    a.org_pad(0x002B)
    a.db(0x00, 0x00, 0x00)  # $002D MSXVER = 0 (MSX1 NTSC)

    # $0038: KEYINT (IM 1 60 Hz TMS9918A VBlank ISR)
    a.org_pad(0x0038)
    a.jp("isr_vblank")

    # Authentic MSX1 BIOS Jump Table ($0041 .. $0158)
    vectors = [
        (0x0041, "b_disscr"),
        (0x0044, "b_enascr"),
        (0x0047, "b_wrtvdp"),
        (0x004A, "b_rdvrm"),
        (0x004D, "b_wrtvrm"),
        (0x0050, "b_setrd"),
        (0x0053, "b_setwrt"),
        (0x0056, "b_filvrm"),
        (0x0059, "b_ldirmv"),
        (0x005C, "b_ldirvm"),
        (0x005F, "b_chgmod"),
        (0x0062, "b_chgclr"),
        (0x0069, "b_clrspr"),
        (0x006C, "b_initxt"),
        (0x006F, "b_init32"),
        (0x0072, "b_inigrp"),
        (0x0075, "b_inimlt"),
        (0x0078, "b_settxt"),
        (0x007B, "b_sett32"),
        (0x007E, "b_setgrp"),
        (0x0081, "b_setmlt"),
        (0x0084, "b_calpat"),
        (0x0087, "b_calatr"),
        (0x008A, "b_gspsiz"),
        (0x0090, "b_gicini"),
        (0x0093, "b_wrtpsg"),
        (0x0096, "b_rdpsg"),
        (0x009C, "b_chsns"),
        (0x009F, "b_chget"),
        (0x00A2, "b_chput"),
        (0x00C0, "b_beep"),
        (0x00C3, "b_cls"),
        (0x00C6, "b_posit"),
        (0x00CC, "b_erafnk"),
        (0x00D5, "b_gtstck"),
        (0x00D8, "b_gttrig"),
        (0x0138, "b_rslreg"),
        (0x013B, "b_wslreg"),
        (0x0141, "b_snsmat"),
        (0x0156, "b_kilbuf"),
    ]
    for addr, target in vectors:
        a.org_pad(addr)
        a.jp(target)

    a.org_pad(0x0180)

    # --- VBlank ISR ---
    a.label("isr_vblank")
    a.push_af(); a.push_bc(); a.push_de(); a.push_hl()
    a.in_a_n(0x99)
    a.ld_mem_a(STATFL)
    a.ld_hl_mem(JIFFY)
    a.inc_hl()
    a.ld_mem_hl(JIFFY)
    a.call(H_TIMI)
    a.pop_hl(); a.pop_de(); a.pop_bc(); a.pop_af()
    a.ei()
    a.reti()

    # --- Cold Boot ---
    a.label("cold_boot")
    a.di()
    a.im1()
    a.ld_sp_nn(0xF380)
    # Clear $F380..$FFFF
    a.ld_hl_nn(0xF380)
    a.ld_de_nn(0xF381)
    a.ld_bc_nn(0x0C7F)
    a.ld_hl_n(0x00)
    a.ldir()
    # Set H.TIMI ($FD9F) = RET
    a.ld_a_n(0xC9)
    a.ld_mem_a(H_TIMI)
    # Default MSX1 colors: White (15) on Dark Blue (4), Border Light Blue (7)
    a.ld_a_n(15); a.ld_mem_a(FORCLR)
    a.ld_a_n(4);  a.ld_mem_a(BAKCLR)
    a.ld_a_n(7);  a.ld_mem_a(BDRCLR)
    # Reset AY-3-8910 PSG
    a.call("b_gicini")
    # Default SCREEN 0 setup
    a.call("b_initxt")

    # Auto-detect MSX1 "AB" cartridge at $4000
    a.ld_a_mem(0x4000); a.cp_n(0x41); a.jr_nz("chk_8000")
    a.ld_a_mem(0x4001); a.cp_n(0x42); a.jr_nz("chk_8000")
    a.ld_hl_mem(0x4002)
    a.ld_r_r('A', 'H'); a.or_n(0); a.jr_z("chk_8000")
    a.ei()
    a.jp_hl()

    a.label("chk_8000")
    a.ld_a_mem(0x8000); a.cp_n(0x41); a.jp_nz("boot_basic")
    a.ld_a_mem(0x8001); a.cp_n(0x42); a.jp_nz("boot_basic")
    a.ld_hl_mem(0x8002)
    a.ld_r_r('A', 'H'); a.or_n(0); a.jp_z("boot_basic")
    a.ei()
    a.jp_hl()

    # --- BIOS Primitives ---
    a.label("b_wrtvdp")  # B = value, C = reg
    a.di()
    a.ld_r_r('A', 'B'); a.out_n_a(0x99)
    a.ld_r_r('A', 'C'); a.or_n(0x80); a.out_n_a(0x99)
    a.push_hl(); a.ld_hl_nn(RG0SAV); a.ld_r_r('A', 'C'); a.and_n(7); a.add_a_l(); a.ld_r_r('L', 'A')
    a.ld_r_r('(HL)', 'B')
    a.pop_hl()
    a.ei()
    a.ret()

    a.label("b_disscr")
    a.ld_a_mem(RG0SAV + 1); a.and_n(0xBF); a.ld_r_r('B', 'A'); a.ld_c_n(1); a.jp("b_wrtvdp")

    a.label("b_enascr")
    a.ld_a_mem(RG0SAV + 1); a.or_n(0x40); a.ld_r_r('B', 'A'); a.ld_c_n(1); a.jp("b_wrtvdp")

    a.label("b_setrd")  # HL = VRAM addr
    a.di()
    a.ld_r_r('A', 'L'); a.out_n_a(0x99)
    a.ld_r_r('A', 'H'); a.and_n(0x3F); a.out_n_a(0x99)
    a.ei()
    a.ret()

    a.label("b_setwrt")  # HL = VRAM addr
    a.di()
    a.ld_r_r('A', 'L'); a.out_n_a(0x99)
    a.ld_r_r('A', 'H'); a.and_n(0x3F); a.or_n(0x40); a.out_n_a(0x99)
    a.ei()
    a.ret()

    a.label("b_rdvrm")
    a.call("b_setrd")
    a.in_a_n(0x98)
    a.ret()

    a.label("b_wrtvrm")
    a.push_af()
    a.call("b_setwrt")
    a.pop_af()
    a.out_n_a(0x98)
    a.ret()

    a.label("b_filvrm")  # HL = VRAM addr, BC = count, A = value
    a.push_af()
    a.call("b_setwrt")
    a.pop_af()
    a.label("fil_lp")
    a.out_n_a(0x98)
    a.dec_bc()
    a.push_af()
    a.ld_r_r('A', 'B'); a.or_c()
    a.jr_z("fil_dn")
    a.pop_af()
    a.jr("fil_lp")
    a.label("fil_dn")
    a.pop_af()
    a.ret()

    a.label("b_ldirvm")  # HL = RAM src, DE = VRAM dst, BC = count
    a.push_hl(); a.ex_de_hl(); a.call("b_setwrt"); a.pop_hl()
    a.label("lvm_lp")
    a.ld_a_hl(); a.out_n_a(0x98); a.inc_hl(); a.dec_bc()
    a.ld_r_r('A', 'B'); a.or_c(); a.jr_nz("lvm_lp")
    a.ret()

    a.label("b_ldirmv")  # HL = VRAM src, DE = RAM dst, BC = count
    a.call("b_setrd")
    a.label("lmv_lp")
    a.in_a_n(0x98); a.ld_de_a(); a.inc_de(); a.dec_bc()
    a.ld_r_r('A', 'B'); a.or_c(); a.jr_nz("lmv_lp")
    a.ret()

    a.label("b_clrspr")
    a.ld_hl_nn(0x1B00); a.ld_bc_nn(128); a.ld_a_n(0xD0); a.jp("b_filvrm")

    a.label("b_chgclr")
    a.ld_a_mem(FORCLR); a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a()
    a.ld_r_r('B', 'A'); a.ld_a_mem(BAKCLR); a.and_n(0x0F); a.or_b()
    a.ld_r_r('B', 'A'); a.ld_c_n(7); a.jp("b_wrtvdp")

    a.label("load_font_to_vram")  # DE = VRAM dst base (e.g., $0800 or $0000) -> loads ASCII 32..127 at DE+256
    a.push_de()
    a.ld_hl_nn(0x0100); a.add_hl_de(); a.ex_de_hl()
    a.ld_hl_nn(0x1BBF)
    a.ld_bc_nn(96 * 8)
    a.call("b_ldirvm")
    a.pop_de()
    a.ret()

    a.label("b_settxt")
    a.label("b_initxt")
    a.xor_a(); a.ld_mem_a(SCRMOD)
    a.ld_a_n(40); a.ld_mem_a(LINLEN)
    a.ld_b_n(0x00); a.ld_c_n(0); a.call("b_wrtvdp")
    a.ld_b_n(0xF0); a.ld_c_n(1); a.call("b_wrtvdp")
    a.ld_b_n(0x00); a.ld_c_n(2); a.call("b_wrtvdp")  # Name $0000
    a.ld_b_n(0x01); a.ld_c_n(4); a.call("b_wrtvdp")  # Pattern $0800
    a.call("b_chgclr")
    a.ld_hl_nn(0x0000); a.ld_bc_nn(960); a.ld_a_n(0x20); a.call("b_filvrm")
    a.ld_de_nn(0x0800); a.call("load_font_to_vram")
    a.ret()

    a.label("b_sett32")
    a.label("b_init32")
    a.ld_a_n(1); a.ld_mem_a(SCRMOD)
    a.ld_a_n(32); a.ld_mem_a(LINLEN)
    a.ld_b_n(0x00); a.ld_c_n(0); a.call("b_wrtvdp")
    a.ld_b_n(0xE0); a.ld_c_n(1); a.call("b_wrtvdp")
    a.ld_b_n(0x06); a.ld_c_n(2); a.call("b_wrtvdp")  # Name $1800
    a.ld_b_n(0x80); a.ld_c_n(3); a.call("b_wrtvdp")  # Color $2000
    a.ld_b_n(0x00); a.ld_c_n(4); a.call("b_wrtvdp")  # Pattern $0000
    a.ld_b_n(0x36); a.ld_c_n(5); a.call("b_wrtvdp")  # SAT $1B00
    a.ld_b_n(0x07); a.ld_c_n(6); a.call("b_wrtvdp")  # Sprite pat $3800
    a.call("b_chgclr")
    a.ld_hl_nn(0x1800); a.ld_bc_nn(768); a.ld_a_n(0x20); a.call("b_filvrm")
    a.ld_hl_nn(0x2000); a.ld_bc_nn(32);  a.ld_a_n(0xF4); a.call("b_filvrm")
    a.ld_de_nn(0x0000); a.call("load_font_to_vram")
    a.jp("b_clrspr")

    a.label("b_setgrp")
    a.label("b_inigrp")
    a.ld_a_n(2); a.ld_mem_a(SCRMOD)
    a.ld_a_n(32); a.ld_mem_a(LINLEN)
    a.ld_b_n(0x02); a.ld_c_n(0); a.call("b_wrtvdp")  # M3=1 (SCREEN 2)
    a.ld_b_n(0xE2); a.ld_c_n(1); a.call("b_wrtvdp")  # 16K, Disp ON, IRQ ON, 16x16 sprites
    a.ld_b_n(0x06); a.ld_c_n(2); a.call("b_wrtvdp")  # Name $1800
    a.ld_b_n(0xFF); a.ld_c_n(3); a.call("b_wrtvdp")  # Color $2000..$37FF (3 banks)
    a.ld_b_n(0x03); a.ld_c_n(4); a.call("b_wrtvdp")  # Pattern $0000..$17FF (3 banks)
    a.ld_b_n(0x36); a.ld_c_n(5); a.call("b_wrtvdp")  # SAT $1B00
    a.ld_b_n(0x07); a.ld_c_n(6); a.call("b_wrtvdp")  # Sprite pat $3800
    a.call("b_chgclr")
    a.ld_hl_nn(0x0000); a.ld_bc_nn(0x1800); a.xor_a(); a.call("b_filvrm")
    a.ld_hl_nn(0x2000); a.ld_bc_nn(0x1800); a.ld_a_n(0xF1); a.call("b_filvrm")
    # Fill Name table $1800..$1AFF with 0..255 x 3
    a.ld_hl_nn(0x1800); a.call("b_setwrt")
    a.ld_b_n(3)
    a.label("igr_b")
    a.xor_a()
    a.label("igr_i")
    a.out_n_a(0x98); a.inc_a(); a.jr_nz("igr_i")
    a.djnz("igr_b")
    a.jp("b_clrspr")

    a.label("b_setmlt")
    a.label("b_inimlt")
    a.ld_a_n(3); a.ld_mem_a(SCRMOD)
    a.ld_b_n(0x00); a.ld_c_n(0); a.call("b_wrtvdp")
    a.ld_b_n(0xE8); a.ld_c_n(1); a.call("b_wrtvdp")
    a.jp("b_clrspr")

    a.label("b_chgmod")
    a.or_a(); a.jp_z("b_initxt")
    a.cp_n(1); a.jp_z("b_init32")
    a.cp_n(2); a.jp_z("b_inigrp")
    a.jp("b_inimlt")

    a.label("b_calpat")
    a.ld_r_r('L', 'A'); a.ld_h_n(0); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl()
    a.ld_de_nn(0x3800); a.add_hl_de(); a.ret()

    a.label("b_calatr")
    a.ld_r_r('L', 'A'); a.ld_h_n(0); a.add_hl_hl(); a.add_hl_hl()
    a.ld_de_nn(0x1B00); a.add_hl_de(); a.ret()

    a.label("b_gspsiz")
    a.ld_a_mem(RG0SAV + 1); a.and_n(2); a.ld_a_n(8); a.ret_z(); a.ld_a_n(32); a.scf(); a.ret()

    # --- AY-3-8910 PSG BIOS ---
    a.label("b_gicini")
    a.xor_a()
    a.label("gi_lp")
    a.out_n_a(0xA0)
    a.push_af()
    a.cp_n(7); a.jr_nz("gi_z")
    a.ld_a_n(0xB8); a.jr("gi_w")
    a.label("gi_z")
    a.xor_a()
    a.label("gi_w")
    a.out_n_a(0xA1)
    a.pop_af()
    a.inc_a(); a.cp_n(14); a.jr_nz("gi_lp")
    a.ret()

    a.label("b_wrtpsg")  # A = reg, E = val
    a.out_n_a(0xA0)
    a.push_af()
    a.ld_r_r('A', 'E'); a.out_n_a(0xA1)
    a.pop_af()
    a.ret()

    a.label("b_rdpsg")  # A = reg -> A
    a.out_n_a(0xA0)
    a.in_a_n(0xA2)
    a.ret()

    a.label("b_beep")
    a.ld_a_n(0); a.ld_e_n(0x55); a.call("b_wrtpsg")
    a.ld_a_n(1); a.ld_e_n(0x00); a.call("b_wrtpsg")
    a.ld_a_n(7); a.ld_e_n(0xB6); a.call("b_wrtpsg")
    a.ld_a_n(8); a.ld_e_n(0x0D); a.call("b_wrtpsg")
    a.ld_b_n(5)
    a.label("bp_w")
    a.halt(); a.djnz("bp_w")
    a.ld_a_n(8); a.ld_e_n(0x00); a.call("b_wrtpsg")
    a.ret()

    # --- PPI Slot & Keyboard BIOS ---
    a.label("b_rslreg")
    a.in_a_n(0xA8); a.ret()

    a.label("b_wslreg")
    a.out_n_a(0xA8); a.ret()

    a.label("b_snsmat")  # A = row (0..10) -> A = active-low bits
    a.ld_r_r('B', 'A')
    a.in_a_n(0xAA); a.and_n(0xF0); a.or_b(); a.out_n_a(0xAA)
    a.in_a_n(0xA9)
    a.ret()

    a.label("b_gtstck")  # A: 0=cursor keys (row 8), 1=JoyA (PSG R15=0x8F), 2=JoyB (PSG R15=0xCF)
    a.or_a(); a.jr_nz("gts_joy")
    a.ld_a_n(8); a.call("b_snsmat")
    # Row 8: b4=Left, b5=Up, b6=Down, b7=Right -> convert to MSX stick code (1=U,2=UR,3=R,4=DR,5=D,6=DL,7=L,8=UL)
    a.cpl(); a.srl_a(); a.srl_a(); a.srl_a(); a.srl_a()
    # Now b0=L, b1=U, b2=D, b3=R -> map via tiny table
    a.ld_hl_nn("kbd_dir_tab"); a.add_a_l(); a.ld_r_r('L', 'A'); a.jr_nc("gts_k1"); a.inc_h()
    a.label("gts_k1"); a.ld_a_hl(); a.ret()

    a.label("gts_joy")
    a.cp_n(2); a.jr_z("gts_j2")
    a.ld_e_n(0x8F); a.jr("gts_jrd")
    a.label("gts_j2")
    a.ld_e_n(0xCF)
    a.label("gts_jrd")
    a.ld_a_n(15); a.call("b_wrtpsg")
    a.ld_a_n(14); a.call("b_rdpsg")
    a.cpl(); a.and_n(0x0F)
    # b0=U, b1=D, b2=L, b3=R -> lookup table
    a.ld_hl_nn("joy_dir_tab"); a.add_a_l(); a.ld_r_r('L', 'A'); a.jr_nc("gts_j1"); a.inc_h()
    a.label("gts_j1"); a.ld_a_hl(); a.ret()

    a.label("b_gttrig")  # A: 0=Space, 1=JoyA-A, 2=JoyB-A, 3=JoyA-B, 4=JoyB-B -> 0x00 or 0xFF
    a.or_a(); a.jr_nz("gtt_joy")
    a.ld_a_n(8); a.call("b_snsmat"); a.and_n(0x01); a.ld_a_n(0xFF); a.ret_z(); a.xor_a(); a.ret()
    a.label("gtt_joy")
    a.cp_n(1); a.jr_z("gtt_1a")
    a.cp_n(2); a.jr_z("gtt_2a")
    a.cp_n(3); a.jr_z("gtt_1b")
    a.ld_e_n(0xCF); a.ld_b_n(0x20); a.jr("gtt_rd")
    a.label("gtt_1a"); a.ld_e_n(0x8F); a.ld_b_n(0x10); a.jr("gtt_rd")
    a.label("gtt_2a"); a.ld_e_n(0xCF); a.ld_b_n(0x10); a.jr("gtt_rd")
    a.label("gtt_1b"); a.ld_e_n(0x8F); a.ld_b_n(0x20)
    a.label("gtt_rd")
    a.ld_a_n(15); a.call("b_wrtpsg")
    a.ld_a_n(14); a.call("b_rdpsg")
    a.and_b(); a.ld_a_n(0xFF); a.ret_z(); a.xor_a(); a.ret()

    # Stubs for text console vectors
    a.label("b_cls")
    a.ld_hl_nn(0x0000); a.ld_bc_nn(960); a.ld_a_n(0x20); a.call("b_filvrm")
    a.xor_a(); a.ld_mem_a(SH_ROW); a.ld_mem_a(SH_COL); a.ret()

    a.label("b_posit")
    a.ld_r_r('A', 'H'); a.dec_a(); a.ld_mem_a(SH_COL)
    a.ld_r_r('A', 'L'); a.dec_a(); a.ld_mem_a(SH_ROW); a.ret()

    a.label("b_erafnk")
    a.label("b_kilbuf")
    a.ret()

    a.label("b_chsns")
    a.xor_a(); a.ret()

    a.label("b_chget")
    a.halt(); a.xor_a(); a.ret()

    a.label("b_chput")
    a.push_bc(); a.push_de(); a.push_hl(); a.push_af()
    a.cp_n(13); a.jr_z("cp_cr")
    a.cp_n(10); a.jr_z("cp_lf")
    # Calc VRAM addr = SH_ROW * 40 + SH_COL
    a.ld_a_mem(SH_ROW); a.call("mul40")
    a.ld_a_mem(SH_COL); a.ld_e_n(0); a.ld_r_r('E', 'A'); a.ld_d_n(0); a.add_hl_de()
    a.pop_af(); a.push_af()
    a.call("b_wrtvrm")
    a.ld_a_mem(SH_COL); a.inc_a(); a.cp_n(40); a.jr_c("cp_sc")
    a.xor_a(); a.ld_mem_a(SH_COL)
    a.ld_a_mem(SH_ROW); a.inc_a(); a.cp_n(23); a.jr_c("cp_sr"); a.ld_a_n(22)
    a.label("cp_sr"); a.ld_mem_a(SH_ROW); a.jr("cp_dn")
    a.label("cp_sc"); a.ld_mem_a(SH_COL); a.jr("cp_dn")
    a.label("cp_cr"); a.xor_a(); a.ld_mem_a(SH_COL); a.jr("cp_dn")
    a.label("cp_lf"); a.ld_a_mem(SH_ROW); a.inc_a(); a.cp_n(23); a.jr_c("cp_lf2"); a.ld_a_n(22)
    a.label("cp_lf2"); a.ld_mem_a(SH_ROW)
    a.label("cp_dn")
    a.pop_af(); a.pop_hl(); a.pop_de(); a.pop_bc(); a.ret()

    a.label("mul40")  # A -> HL = A * 40
    a.ld_r_r('L', 'A'); a.ld_h_n(0)
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl()  # *8
    a.push_hl()
    a.add_hl_hl(); a.add_hl_hl()  # *32
    a.pop_de(); a.add_hl_de()     # *40
    a.ret()

    # Lookup tables
    a.label("joy_dir_tab")
    # index = (R<<3)|(L<<2)|(D<<1)|U -> MSX 0..8
    a.db(0, 1, 5, 0,  7, 8, 6, 0,  3, 2, 4, 0,  0, 0, 0, 0)
    a.label("kbd_dir_tab")
    # index = (R<<3)|(D<<2)|(U<<1)|L -> MSX 0..8
    a.db(0, 7, 1, 8,  5, 6, 0, 0,  3, 0, 2, 0,  4, 0, 0, 0)

    # =========================================================================
    # Open MSX-BASIC 1.0 Interactive Shell (SCREEN 0, 40x24 White on Dark Blue)
    # =========================================================================
    a.label("boot_basic")
    a.ei()
    a.call("b_cls")
    # Print authentic MSX1 boot banner!
    a.ld_hl_nn("str_banner")
    a.call("sh_print_z")
    # Draw bottom function-key bar at row 23 (like real MSX-BASIC!)
    a.ld_hl_nn(23 * 40)
    a.ld_de_nn("str_fnkeys")
    a.ex_de_hl()
    a.ld_bc_nn(40)
    a.call("b_ldirvm")

    # Play friendly 2-note MSX startup chime (C5 -> G5)
    a.ld_a_n(0); a.ld_e_n(0xD5); a.call("b_wrtpsg")
    a.ld_a_n(1); a.ld_e_n(0x00); a.call("b_wrtpsg")
    a.ld_a_n(7); a.ld_e_n(0xB6); a.call("b_wrtpsg")
    a.ld_a_n(8); a.ld_e_n(0x0C); a.call("b_wrtpsg")
    a.ld_b_n(6)
    a.label("ch1"); a.halt(); a.djnz("ch1")
    a.ld_a_n(0); a.ld_e_n(0x8E); a.call("b_wrtpsg")
    a.ld_b_n(8)
    a.label("ch2"); a.halt(); a.djnz("ch2")
    a.ld_a_n(8); a.ld_e_n(0x00); a.call("b_wrtpsg")

    a.xor_a(); a.ld_mem_a(SH_PREV_KEY); a.ld_mem_a(SH_CUR_LEN)

    # Main MSX-BASIC shell loop: blink block cursor & read MSX keyboard matrix
    a.label("sh_loop")
    a.halt()
    # Blink cursor at (SH_ROW, SH_COL)
    a.ld_a_mem(SH_ROW); a.call("mul40")
    a.ld_a_mem(SH_COL); a.ld_r_r('E', 'A'); a.ld_d_n(0); a.add_hl_de()
    a.ld_a_mem(JIFFY); a.and_n(0x10)
    a.ld_a_n(0x7F); a.jr_nz("sh_cur_on"); a.ld_a_n(0x20)
    a.label("sh_cur_on")
    a.call("b_wrtvrm")

    # Scan keyboard rows 0..8 for any pressed key
    a.call("sh_scan_ascii")
    a.ld_r_r('B', 'A')
    a.ld_a_mem(SH_PREV_KEY)
    a.cp_b()
    a.jr_z("sh_loop")
    a.ld_r_r('A', 'B')
    a.ld_mem_a(SH_PREV_KEY)
    a.or_a()
    a.jr_z("sh_loop")

    # Erase cursor before handling key
    a.push_af()
    a.ld_a_mem(SH_ROW); a.call("mul40")
    a.ld_a_mem(SH_COL); a.ld_r_r('E', 'A'); a.ld_d_n(0); a.add_hl_de()
    a.ld_a_n(0x20); a.call("b_wrtvrm")
    a.pop_af()

    a.cp_n(13); a.jr_z("sh_enter")
    a.cp_n(8);  a.jr_z("sh_bs")
    # Printable character
    a.ld_r_r('B', 'A')
    a.ld_a_mem(SH_CUR_LEN); a.cp_n(36); a.jr_nc("sh_loop")
    a.ld_hl_nn(SH_LINE); a.add_a_l(); a.ld_r_r('L', 'A')
    a.ld_r_r('(HL)', 'B')
    a.ld_a_mem(SH_CUR_LEN); a.inc_a(); a.ld_mem_a(SH_CUR_LEN)
    a.ld_r_r('A', 'B'); a.call("b_chput")
    a.jp("sh_loop")

    a.label("sh_bs")
    a.ld_a_mem(SH_CUR_LEN); a.or_a(); a.jp_z("sh_loop")
    a.dec_a(); a.ld_mem_a(SH_CUR_LEN)
    a.ld_a_mem(SH_COL); a.or_a(); a.jp_z("sh_loop")
    a.dec_a(); a.ld_mem_a(SH_COL)
    a.ld_a_mem(SH_ROW); a.call("mul40")
    a.ld_a_mem(SH_COL); a.ld_r_r('E', 'A'); a.ld_d_n(0); a.add_hl_de()
    a.ld_a_n(0x20); a.call("b_wrtvrm")
    a.jp("sh_loop")

    a.label("sh_enter")
    a.ld_a_n(13); a.call("b_chput")
    a.ld_a_n(10); a.call("b_chput")
    a.ld_a_mem(SH_CUR_LEN); a.or_a(); a.jp_z("sh_ok")
    # Dispatch first letter: H=HELP, C=CLS, B=BEEP, D=DEMO
    a.ld_a_mem(SH_LINE)
    a.cp_n(ord('C')); a.jr_z("cmd_cls")
    a.cp_n(ord('B')); a.jr_z("cmd_beep")
    a.cp_n(ord('H')); a.jr_z("cmd_help")
    a.cp_n(ord('D')); a.jr_z("cmd_demo")
    a.ld_hl_nn("str_syn"); a.call("sh_print_z"); a.jr("sh_ok")

    a.label("cmd_cls")
    a.call("b_cls"); a.jr("sh_ok")

    a.label("cmd_beep")
    a.call("b_beep"); a.jr("sh_ok")

    a.label("cmd_help")
    a.ld_hl_nn("str_help"); a.call("sh_print_z"); a.jr("sh_ok")

    a.label("cmd_demo")
    a.ld_hl_nn("str_demo"); a.call("sh_print_z")
    a.call("b_beep")

    a.label("sh_ok")
    a.xor_a(); a.ld_mem_a(SH_CUR_LEN)
    a.ld_hl_nn("str_ok"); a.call("sh_print_z")
    a.jp("sh_loop")

    a.label("sh_print_z")
    a.ld_a_hl(); a.or_a(); a.ret_z()
    a.inc_hl(); a.call("b_chput"); a.jr("sh_print_z")

    # Scan MSX1 keyboard matrix rows 0..8 -> ASCII in A (or 0)
    a.label("sh_scan_ascii")
    a.ld_c_n(0)
    a.ld_hl_nn("msx_kbd_map")
    a.label("ska_r")
    a.ld_r_r('A', 'C'); a.call("b_snsmat")
    a.cpl(); a.or_a(); a.jr_nz("ska_hit")
    a.ld_de_nn(8); a.add_hl_de()
    a.inc_c(); a.ld_r_r('A', 'C'); a.cp_n(9); a.jr_nz("ska_r")
    a.xor_a(); a.ret()
    a.label("ska_hit")
    a.ld_b_n(8)
    a.label("ska_b")
    a.rrca(); a.jr_c("ska_fnd")
    a.inc_hl(); a.djnz("ska_b")
    a.xor_a(); a.ret()
    a.label("ska_fnd")
    a.ld_a_hl(); a.ret()

    # Authentic MSX1 International Keyboard Matrix rows 0..8 (8 bits each)
    a.label("msx_kbd_map")
    a.db(ord('0'),ord('1'),ord('2'),ord('3'),ord('4'),ord('5'),ord('6'),ord('7'))  # row 0
    a.db(ord('8'),ord('9'),ord('-'),ord('='),ord('\\'),ord('['),ord(']'),ord(';')) # row 1
    a.db(ord("'"),ord('`'),ord(','),ord('.'),ord('/'),0,ord('A'),ord('B'))         # row 2
    a.db(ord('C'),ord('D'),ord('E'),ord('F'),ord('G'),ord('H'),ord('I'),ord('J'))  # row 3
    a.db(ord('K'),ord('L'),ord('M'),ord('N'),ord('O'),ord('P'),ord('Q'),ord('R'))  # row 4
    a.db(ord('S'),ord('T'),ord('U'),ord('V'),ord('W'),ord('X'),ord('Y'),ord('Z'))  # row 5
    a.db(0,0,0,0,0,0,0,0)                                                          # row 6 (mods)
    a.db(0,0,0,0,0,8,0,13)                                                         # row 7 (b5=BS, b7=RET)
    a.db(ord(' '),0,0,0,0,0,0,0)                                                   # row 8 (b0=SPC)

    a.label("str_banner")
    a.db("MSX1 64K MICROCOMPUTER (UMSX)\r\n")
    a.db("MSX-BASIC version 1.0\r\n")
    a.db("Copyright 1983 Open MSX BIOS\r\n")
    a.db("28815 Bytes free\r\n\r\n")
    a.db("Type HELP, CLS, BEEP, DEMO\r\n")
    a.db("Ok\r\n", 0)
    a.label("str_ok")
    a.db("Ok\r\n", 0)
    a.label("str_syn")
    a.db("Syntax error\r\n", 0)
    a.label("str_help")
    a.db("TMS9918A VDP + AY-3-8910 PSG\r\n", 0)
    a.label("str_demo")
    a.db("HELLO FROM Z80A @ 3.58MHZ!\r\n", 0)
    a.label("str_fnkeys")
    a.db("color   auto    goto    list    run     ")

    # Place 8x8 MSX1 font at authentic MSX1 CGTABL address $1BBF!
    a.org_pad(0x1BBF, 0xFF)
    a.db(font_bytes)
    return a.finish(pad_to=8192, fill=0xFF)


# =============================================================================
# Helper: Pack 8x8 SCREEN 2 Tile (Pattern 8B + Color 8B, up to 2 colors/row!)
# =============================================================================
def pack_s2_tile(rows_str, default_bg=1):
    """rows_str: 8 strings of 8 chars from '0'..'9','A'..'F' (TMS9918A color 1..15, '.'=bg)."""
    cmap = {'.': default_bg}
    for i in range(16):
        cmap[f"{i:X}"] = i
    pat = bytearray(8)
    col = bytearray(8)
    for y in range(8):
        row = rows_str[y]
        cols = [cmap[c] for c in row]
        # Pick 2 most common / fg & bg colors for this scanline
        uniq = []
        for c in cols:
            if c not in uniq:
                uniq.append(c)
        if len(uniq) == 1:
            bg = uniq[0]
            fg = uniq[0]
        else:
            bg = uniq[0] if default_bg not in uniq else default_bg
            fg = next(c for c in uniq if c != bg)
        b = 0
        for x in range(8):
            if cols[x] == fg:
                b |= (0x80 >> x)
        pat[y] = b
        col[y] = ((fg & 0x0F) << 4) | (bg & 0x0F)
    return bytes(pat), bytes(col)


def pack_spr16(rows16):
    """Pack 16x16 1-bit sprite (16 strings of 16 chars, '#' = on) into 32-byte TMS9918A format (TL,BL,TR,BR)."""
    tl = bytearray(8); bl = bytearray(8); tr = bytearray(8); br = bytearray(8)
    for y in range(16):
        s = rows16[y]
        hi = 0; lo = 0
        for x in range(8):
            if s[x] != '.': hi |= (0x80 >> x)
            if s[8 + x] != '.': lo |= (0x80 >> x)
        if y < 8:
            tl[y] = hi; tr[y] = lo
        else:
            bl[y - 8] = hi; br[y - 8] = lo
    return bytes(tl + bl + tr + br)


# =============================================================================
# 2. Bundled MSX1 Game #1: KNIGHT.ROM (16 KiB "AB" Cartridge @ $4000)
#    MSX Castle Knight — SCREEN 2 + 16x16 Hardware Sprites + AY-3-8910 Chiptune!
# =============================================================================
def build_knight_rom(font_bytes):
    a = Z80Asm(0x4000)

    # MSX1 BIOS Calls
    WRTVDP = 0x0047
    SETWRT = 0x0053
    FILVRM = 0x0056
    LDIRVM = 0x005C
    INIGRP = 0x0072
    GICINI = 0x0090
    WRTPSG = 0x0093
    GTSTCK = 0x00D5
    GTTRIG = 0x00D8
    JIFFY  = 0xFC9E

    # Game RAM variables ($C200..)
    G_PX      = 0xC200
    G_PY      = 0xC201
    G_PVY     = 0xC202  # signed int8
    G_DIR     = 0xC203  # 0=right, 1=left
    G_ONGND   = 0xC204
    G_SW_ACT  = 0xC205
    G_SW_X    = 0xC206
    G_SW_Y    = 0xC207
    G_SW_DX   = 0xC208
    G_SCORE_L = 0xC209
    G_SCORE_H = 0xC20A
    G_LIVES   = 0xC20B
    G_INV     = 0xC20C
    G_GEMS    = 0xC20D  # 5-bit mask of active gems
    G_FRAME   = 0xC20E
    G_MUS_I   = 0xC20F
    G_SFX_T   = 0xC210
    G_E0_X    = 0xC212  # Bat 1 (upper)
    G_E0_DX   = 0xC213
    G_E1_X    = 0xC214  # Skeleton (mid)
    G_E1_DX   = 0xC215
    G_E2_X    = 0xC216  # Bat 2 (lower)
    G_E2_DX   = 0xC217
    G_SAT     = 0xC240  # 32-byte shadow SAT (8 sprites)

    # MSX1 Cartridge "AB" Header @ $4000
    a.db(b"AB")
    a.dw("start")
    a.dw(0, 0, 0, 0, 0, 0)

    a.label("start")
    a.di()
    a.ld_sp_nn(0xF380)
    a.call(GICINI)
    a.call(INIGRP)
    # Dark blue border / black backdrop (R7 = 0xF1)
    a.ld_b_n(0xF1); a.ld_c_n(7); a.call(WRTVDP)
    # Disable display while uploading rich SCREEN 2 tiles + sprites
    a.ld_b_n(0xA2); a.ld_c_n(1); a.call(WRTVDP)

    # Upload 8x8 font into ALL 3 SCREEN 2 pattern banks ($0000, $0800, $1000) at ASCII $20..$7F
    for base in (0x0100, 0x0900, 0x1100):
        a.ld_hl_nn("font_data")
        a.ld_de_nn(base)
        a.ld_bc_nn(96 * 8)
        a.call(LDIRVM)
    # Color table for ASCII text: top third bright gold/white gradient!
    a.ld_hl_nn(0x2100); a.ld_bc_nn(96 * 8); a.ld_a_n(0xF4); a.call(FILVRM)
    # Make digits & letters in bank 0 shaded yellow->white on deep blue HUD
    a.ld_hl_nn("hud_col_grad")
    a.ld_de_nn(0x2100)
    a.ld_bc_nn(96 * 8)
    a.call(LDIRVM)

    # Upload 8 custom shaded SCREEN 2 tiles (tile IDs 1..8) into ALL 3 banks!
    # 1=Castle wall, 2=Moss brick floor, 3=Brick mid, 4=Gothic window, 5=Torch flame,
    # 6=Gemstone, 7=HUD divider, 8=Night sky star
    for bank in range(3):
        p_off = bank * 0x0800 + 8
        c_off = 0x2000 + bank * 0x0800 + 8
        a.ld_hl_nn("s2_pats"); a.ld_de_nn(p_off); a.ld_bc_nn(8 * 8); a.call(LDIRVM)
        a.ld_hl_nn("s2_cols"); a.ld_de_nn(c_off); a.ld_bc_nn(8 * 8); a.call(LDIRVM)

    # Upload 16x16 hardware sprite patterns to $3800 (8 patterns = 256 bytes)
    # 0=Knight body R, 4=Knight armor/cape R, 8=Knight body L, 12=Knight cape L,
    # 16=Bat wing up, 20=Bat wing dn, 24=Skeleton guard, 28=Golden arrow/fireball
    a.ld_hl_nn("spr_pats"); a.ld_de_nn(0x3800); a.ld_bc_nn(8 * 32); a.call(LDIRVM)

    # Upload static 32x24 Castle Level Name Table to $1800 (768 bytes)
    a.ld_hl_nn("castle_map"); a.ld_de_nn(0x1800); a.ld_bc_nn(768); a.call(LDIRVM)

    # Enable SCREEN 2 + 16x16 sprites + VBlank IRQ!
    a.ld_b_n(0xE2); a.ld_c_n(1); a.call(WRTVDP)

    # Init game state
    a.ld_a_n(36);  a.ld_mem_a(G_PX)
    a.ld_a_n(160); a.ld_mem_a(G_PY)
    a.xor_a()
    a.ld_mem_a(G_PVY); a.ld_mem_a(G_DIR); a.ld_mem_a(G_SW_ACT)
    a.ld_mem_a(G_SCORE_L); a.ld_mem_a(G_SCORE_H); a.ld_mem_a(G_INV)
    a.ld_mem_a(G_FRAME); a.ld_mem_a(G_MUS_I); a.ld_mem_a(G_SFX_T)
    a.ld_a_n(1);    a.ld_mem_a(G_ONGND)
    a.ld_a_n(3);    a.ld_mem_a(G_LIVES)
    a.ld_a_n(0x1F); a.ld_mem_a(G_GEMS)
    a.ld_a_n(172);  a.ld_mem_a(G_E0_X); a.ld_a_n(0xFF); a.ld_mem_a(G_E0_DX)
    a.ld_a_n(92);   a.ld_mem_a(G_E1_X); a.ld_a_n(1);    a.ld_mem_a(G_E1_DX)
    a.ld_a_n(180);  a.ld_mem_a(G_E2_X); a.ld_a_n(0xFF); a.ld_mem_a(G_E2_DX)

    # Unmute AY-3-8910 channels A, B, C
    a.ld_a_n(7); a.ld_e_n(0xB8 & 0xF8); a.call(WRTPSG)
    a.ei()

    # =========================================================================
    # Main 60 Hz Game Loop
    # =========================================================================
    a.label("loop")
    a.halt()
    a.ld_a_mem(G_FRAME); a.inc_a(); a.ld_mem_a(G_FRAME)
    a.ld_a_mem(G_INV); a.or_a(); a.jr_z("no_inv"); a.dec_a(); a.ld_mem_a(G_INV)
    a.label("no_inv")

    # Read MSX Joystick 1 (or Cursor keys fallback)
    a.ld_a_n(1); a.call(GTSTCK)
    a.or_a(); a.jr_nz("got_stk")
    a.xor_a(); a.call(GTSTCK)
    a.label("got_stk")
    a.ld_r_r('B', 'A')  # B = direction 0..8

    # Horizontal movement (Left: 6,7,8; Right: 2,3,4)
    a.ld_r_r('A', 'B')
    a.cp_n(2); a.jr_z("mv_r"); a.cp_n(3); a.jr_z("mv_r"); a.cp_n(4); a.jr_z("mv_r")
    a.cp_n(6); a.jr_z("mv_l"); a.cp_n(7); a.jr_z("mv_l"); a.cp_n(8); a.jr_z("mv_l")
    a.jr("chk_jmp")

    a.label("mv_r")
    a.xor_a(); a.ld_mem_a(G_DIR)
    a.ld_a_mem(G_PX); a.cp_n(220); a.jr_nc("chk_jmp")
    a.add_a_n(2); a.ld_mem_a(G_PX); a.jr("chk_jmp")

    a.label("mv_l")
    a.ld_a_n(1); a.ld_mem_a(G_DIR)
    a.ld_a_mem(G_PX); a.cp_n(20); a.jr_c("chk_jmp")
    a.sub_n(2); a.ld_mem_a(G_PX)

    # Jump on Up (1,2,8) or Fire2
    a.label("chk_jmp")
    a.ld_a_mem(G_ONGND); a.or_a(); a.jr_z("do_grav")
    a.ld_r_r('A', 'B')
    a.cp_n(1); a.jr_z("do_jmp"); a.cp_n(2); a.jr_z("do_jmp"); a.cp_n(8); a.jr_z("do_jmp")
    a.jr("do_grav")
    a.label("do_jmp")
    a.ld_a_n(0xFA); a.ld_mem_a(G_PVY)  # vy = -6
    a.xor_a(); a.ld_mem_a(G_ONGND)
    # Jump SFX on ch C
    a.ld_a_n(4); a.ld_e_n(0x90); a.call(WRTPSG)
    a.ld_a_n(5); a.ld_e_n(0x00); a.call(WRTPSG)
    a.ld_a_n(10); a.ld_e_n(13); a.call(WRTPSG)
    a.ld_a_n(8); a.ld_mem_a(G_SFX_T)

    # Gravity & 4-tier platform landing (y = 160, 120, 80, 48)
    a.label("do_grav")
    a.ld_a_mem(G_PY); a.ld_r_r('C', 'A')  # old Y
    a.ld_a_mem(G_PVY); a.ld_r_r('D', 'A')
    a.add_a_c()
    a.cp_n(24); a.jr_nc("py_ok"); a.ld_a_n(24)
    a.label("py_ok")
    a.cp_n(160); a.jr_c("not_flr")
    a.ld_a_n(160); a.ld_mem_a(G_PY)
    a.xor_a(); a.ld_mem_a(G_PVY); a.ld_a_n(1); a.ld_mem_a(G_ONGND)
    a.jr("chk_fire")

    a.label("not_flr")
    a.ld_mem_a(G_PY)
    a.xor_a(); a.ld_mem_a(G_ONGND)
    # Check landing on mid platform y=120 when falling (D < 128)
    a.ld_r_r('A', 'D'); a.bit_a(7); a.jr_nz("inc_vy")
    a.ld_a_mem(G_PY)
    a.cp_n(118); a.jr_c("chk_p2"); a.cp_n(126); a.jr_nc("chk_p2")
    a.ld_a_mem(G_PX); a.cp_n(112); a.jr_c("land_120"); a.cp_n(136); a.jr_nc("land_120"); a.jr("inc_vy")
    a.label("land_120")
    a.ld_a_n(120); a.ld_mem_a(G_PY); a.xor_a(); a.ld_mem_a(G_PVY); a.ld_a_n(1); a.ld_mem_a(G_ONGND); a.jr("chk_fire")
    a.label("chk_p2")
    a.cp_n(78); a.jr_c("inc_vy"); a.cp_n(86); a.jr_nc("inc_vy")
    a.ld_a_mem(G_PX); a.cp_n(52); a.jr_c("inc_vy"); a.cp_n(196); a.jr_nc("inc_vy")
    a.ld_a_n(80); a.ld_mem_a(G_PY); a.xor_a(); a.ld_mem_a(G_PVY); a.ld_a_n(1); a.ld_mem_a(G_ONGND); a.jr("chk_fire")
    a.label("inc_vy")
    a.ld_a_mem(G_FRAME); a.and_n(1); a.jr_nz("chk_fire")
    a.ld_a_mem(G_PVY); a.inc_a(); a.cp_n(6); a.jr_z("chk_fire"); a.ld_mem_a(G_PVY)

    # Fire golden arrow on Joy1 Trig A or Space
    a.label("chk_fire")
    a.ld_a_mem(G_SW_ACT); a.or_a(); a.jr_nz("upd_sw")
    a.ld_a_n(1); a.call(GTTRIG); a.or_a(); a.jr_nz("spawn_sw")
    a.xor_a(); a.call(GTTRIG); a.or_a(); a.jr_z("upd_enemies")
    a.label("spawn_sw")
    a.ld_a_n(1); a.ld_mem_a(G_SW_ACT)
    a.ld_a_mem(G_PX); a.ld_mem_a(G_SW_X)
    a.ld_a_mem(G_PY); a.ld_mem_a(G_SW_Y)
    a.ld_a_mem(G_DIR); a.or_a(); a.ld_a_n(5); a.jr_z("sw_d"); a.ld_a_n(0xFB)
    a.label("sw_d"); a.ld_mem_a(G_SW_DX)
    # Shoot SFX
    a.ld_a_n(4); a.ld_e_n(0x50); a.call(WRTPSG)
    a.ld_a_n(5); a.ld_e_n(0x00); a.call(WRTPSG)
    a.ld_a_n(10); a.ld_e_n(14); a.call(WRTPSG)
    a.ld_a_n(6); a.ld_mem_a(G_SFX_T)
    a.jr("upd_enemies")

    a.label("upd_sw")
    a.ld_a_mem(G_SW_DX); a.ld_r_r('B', 'A')
    a.ld_a_mem(G_SW_X); a.add_a_b()
    a.cp_n(16); a.jr_c("kill_sw"); a.cp_n(232); a.jr_nc("kill_sw")
    a.ld_mem_a(G_SW_X); a.jr("upd_enemies")
    a.label("kill_sw")
    a.xor_a(); a.ld_mem_a(G_SW_ACT)

    # Patrol 3 enemies (Bat0 @ y=56, Skeleton @ y=120, Bat2 @ y=156)
    a.label("upd_enemies")
    for ex, edx, lo, hi, lbl in [
        (G_E0_X, G_E0_DX, 28, 212, "e0"),
        (G_E1_X, G_E1_DX, 24, 100, "e1"),
        (G_E2_X, G_E2_DX, 144, 216, "e2"),
    ]:
        a.ld_a_mem(edx); a.ld_r_r('B', 'A')
        a.ld_a_mem(ex); a.add_a_b()
        a.cp_n(lo); a.jr_c(f"{lbl}_flip")
        a.cp_n(hi); a.jr_nc(f"{lbl}_flip")
        a.ld_mem_a(ex); a.jr(f"{lbl}_dn")
        a.label(f"{lbl}_flip")
        a.ld_a_mem(edx); a.cpl(); a.inc_a(); a.ld_mem_a(edx)
        a.label(f"{lbl}_dn")

    # Build shadow SAT (6 hardware sprites: 2-layer Knight + 3 enemies + Arrow)
    a.ld_hl_nn(G_SAT)
    # Sprite 0: Knight Armor/White (pat 0 R / 8 L, col 15 White)
    a.ld_a_mem(G_PY); a.dec_a(); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(G_PX); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(G_DIR); a.or_a(); a.ld_a_n(0); a.jr_z("sp0p"); a.ld_a_n(8)
    a.label("sp0p"); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(15); a.ld_hl_a(); a.inc_hl()
    # Sprite 1: Knight Cape/Crest Red (pat 4 R / 12 L, col 8 Medium Red)
    a.ld_a_mem(G_PY); a.dec_a(); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(G_PX); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(G_DIR); a.or_a(); a.ld_a_n(4); a.jr_z("sp1p"); a.ld_a_n(12)
    a.label("sp1p"); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(8); a.ld_hl_a(); a.inc_hl()
    # Sprite 2: Bat 0 (animated wings pat 16/20, col 13 Magenta)
    a.ld_a_n(55); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(G_E0_X); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(G_FRAME); a.and_n(8); a.ld_a_n(16); a.jr_z("sp2p"); a.ld_a_n(20)
    a.label("sp2p"); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(13); a.ld_hl_a(); a.inc_hl()
    # Sprite 3: Skeleton Guard (pat 24, col 11 Light Yellow)
    a.ld_a_n(119); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(G_E1_X); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(24); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(11); a.ld_hl_a(); a.inc_hl()
    # Sprite 4: Bat 2 (animated wings pat 20/16, col 9 Light Red)
    a.ld_a_n(155); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(G_E2_X); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(G_FRAME); a.and_n(8); a.ld_a_n(20); a.jr_z("sp4p"); a.ld_a_n(16)
    a.label("sp4p"); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(9); a.ld_hl_a(); a.inc_hl()
    # Sprite 5: Golden Arrow (pat 28, col 10 Dark Yellow; y=0xD1 if inactive)
    a.ld_a_mem(G_SW_ACT); a.or_a(); a.jr_z("sp5_off")
    a.ld_a_mem(G_SW_Y); a.dec_a(); a.jr("sp5_y")
    a.label("sp5_off"); a.ld_a_n(0xE0)
    a.label("sp5_y"); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(G_SW_X); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(28); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(10); a.ld_hl_a(); a.inc_hl()
    # End marker 0xD0
    a.ld_a_n(0xD0); a.ld_hl_a()

    # Upload 25 bytes of SAT to VRAM $1B00
    a.ld_hl_nn(G_SAT); a.ld_de_nn(0x1B00); a.ld_bc_nn(25); a.call(LDIRVM)

    # Step heroic MSX1 AY-3-8910 chiptune (every 10 frames) + SFX decay
    a.ld_a_mem(G_SFX_T); a.or_a(); a.jr_z("chk_mus")
    a.dec_a(); a.ld_mem_a(G_SFX_T); a.jr_nz("chk_mus")
    a.ld_a_n(10); a.ld_e_n(0); a.call(WRTPSG)
    a.label("chk_mus")
    a.ld_a_mem(G_FRAME); a.and_n(0x0F); a.jr_nz("mus_dn")
    a.ld_a_mem(G_MUS_I); a.inc_a(); a.and_n(0x0F); a.ld_mem_a(G_MUS_I)
    a.ld_r_r('E', 'A'); a.ld_d_n(0)
    a.ld_hl_nn("melody_lo"); a.add_hl_de(); a.ld_r_r('E', '(HL)'); a.ld_a_n(0); a.call(WRTPSG)
    a.ld_a_mem(G_MUS_I); a.ld_r_r('E', 'A'); a.ld_d_n(0)
    a.ld_hl_nn("melody_hi"); a.add_hl_de(); a.ld_r_r('E', '(HL)'); a.ld_a_n(1); a.call(WRTPSG)
    a.ld_a_n(8); a.ld_e_n(11); a.call(WRTPSG)
    a.ld_a_mem(G_MUS_I); a.srl_a(); a.ld_r_r('E', 'A'); a.ld_d_n(0)
    a.ld_hl_nn("bass_lo"); a.add_hl_de(); a.ld_r_r('E', '(HL)'); a.ld_a_n(2); a.call(WRTPSG)
    a.ld_a_n(3); a.ld_e_n(0x02); a.call(WRTPSG)
    a.ld_a_n(9); a.ld_e_n(9); a.call(WRTPSG)
    a.label("mus_dn")
    a.jp("loop")

    # =========================================================================
    # Assets: Baroque MSX Melody, SCREEN 2 Shaded Tiles, 16x16 Sprites, Level Map
    # =========================================================================
    # AY-3-8910 @ 1.7897725 MHz (period = 111861 / Hz): D minor heroic motif!
    notes = [587, 659, 698, 880, 784, 698, 659, 587, 523, 587, 659, 784, 698, 659, 523, 440]
    pers = [int(round(111861 / f)) for f in notes]
    a.label("melody_lo"); a.db(*[p & 0xFF for p in pers])
    a.label("melody_hi"); a.db(*[(p >> 8) & 0x0F for p in pers])
    bass = [147, 147, 175, 175, 196, 196, 165, 147]
    bpers = [int(round(111861 / f)) for f in bass]
    a.label("bass_lo"); a.db(*[p & 0xFF for p in bpers])

    # HUD font gradient (96 x 8 bytes: bright white/yellow/cyan on deep blue 4!)
    a.label("hud_col_grad")
    for ch in range(32, 128):
        if ord('0') <= ch <= ord('9'):
            a.db(0xF4, 0xF4, 0xB4, 0xB4, 0xA4, 0xA4, 0xA4, 0xF4)  # Gold/white digits
        else:
            a.db(0xF4, 0xF4, 0x74, 0x74, 0x74, 0x54, 0x54, 0xF4)  # Ice-cyan/white letters

    a.label("font_data"); a.db(font_bytes)

    # 8 Rich SCREEN 2 Shaded Tiles (each 8x8 with per-scanline 2-color shading!)
    tiles_def = [
        # 1: Castle stone wall (shaded white/gray/blue masonry)
        ["EEEEEEEE", "E444E444", "E555E555", "E444E444", "EEEEEEEE", "44E444E4", "55E555E5", "44E444E4"],
        # 2: Moss-topped castle floor (bright green grass -> dark green -> terracotta brick -> dark red)
        ["33233323", "22322232", "AAA6AAA6", "66696669", "99969996", "66616661", "96999699", "44444444"],
        # 3: Inner shaded stone brick
        ["E444444E", "E555555E", "E555555E", "E444444E", "444EE444", "555EE555", "555EE555", "444EE444"],
        # 4: Gothic stained-glass castle window
        ["..4444..", ".477774.", "477FF774", "47744774", "45544554", "45544554", "44444444", "EEEEEEEE"],
        # 5: Flickering wall torch
        ["...BB...", "..B99B..", "..9889..", "...66...", "..EEEE..", "...66...", "...66...", "...66..."],
        # 6: Sparkling Cyan/White Gem
        ["...FF...", "..F77F..", ".77FF77.", "75577557", ".557755.", "..4554..", "...44...", "........"],
        # 7: Cyan/Blue HUD divider bar
        ["77777777", "55555555", "44444444", "11111111", "11111111", "11111111", "11111111", "11111111"],
        # 8: Night sky castle banner/star
        ["........", "...7....", "..7F7...", "...7....", "........", "........", "........", "........"],
    ]
    pats_all = bytearray(); cols_all = bytearray()
    for t in tiles_def:
        p, c = pack_s2_tile(t, default_bg=1)
        pats_all.extend(p); cols_all.extend(c)
    a.label("s2_pats"); a.db(pats_all)
    a.label("s2_cols"); a.db(cols_all)

    # 8 16x16 Hardware Sprite Patterns
    spr_knight_r_white = pack_spr16([
        "......####......",
        ".....######.....",
        ".....##..##.....",
        ".....######.....",
        "......####......",
        "....########....",
        "....##.##.##....",
        "....########....",
        ".....######.....",
        ".....######.....",
        ".....##..##.....",
        ".....##..##.....",
        ".....##..##.....",
        "....###..###....",
        "....###..###....",
        "................",
    ])
    spr_knight_r_red = pack_spr16([
        "....##..........",
        "...###..........",
        "........##......",
        "................",
        "..###...........",
        ".###.......###..",
        ".##........###..",
        ".##.......####..",
        ".###......###...",
        "..##............",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
    ])
    spr_knight_l_white = pack_spr16([r[::-1] for r in [
        "......####......",
        ".....######.....",
        ".....##..##.....",
        ".....######.....",
        "......####......",
        "....########....",
        "....##.##.##....",
        "....########....",
        ".....######.....",
        ".....######.....",
        ".....##..##.....",
        ".....##..##.....",
        ".....##..##.....",
        "....###..###....",
        "....###..###....",
        "................",
    ]])
    spr_knight_l_red = pack_spr16([r[::-1] for r in [
        "....##..........",
        "...###..........",
        "........##......",
        "................",
        "..###...........",
        ".###.......###..",
        ".##........###..",
        ".##.......####..",
        ".###......###...",
        "..##............",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
    ]])
    spr_bat_up = pack_spr16([
        "................",
        ".###........###.",
        "#####......#####",
        "######.##.######",
        ".##############.",
        "..####.##.####..",
        "...##########...",
        "....########....",
        ".....######.....",
        "......####......",
        ".....##..##.....",
        "................",
        "................",
        "................",
        "................",
        "................",
    ])
    spr_bat_dn = pack_spr16([
        "................",
        "................",
        "................",
        "......####......",
        ".....######.....",
        "...###.##.###...",
        "..############..",
        ".##############.",
        "######.##.######",
        "#####......#####",
        ".###........###.",
        "..#..........#..",
        "................",
        "................",
        "................",
        "................",
    ])
    spr_skel = pack_spr16([
        ".....######.....",
        "....########....",
        "....##.##.##....",
        "....########....",
        ".....######.....",
        "......####......",
        "...##########...",
        "..##.######.##..",
        "..##..####..##..",
        ".....######.....",
        ".....##..##.....",
        ".....##..##.....",
        ".....##..##.....",
        "....###..###....",
        "....###..###....",
        "................",
    ])
    spr_arrow = pack_spr16([
        "................",
        "................",
        "................",
        "................",
        "..........##....",
        "...........##...",
        "..############..",
        "..#############.",
        "..############..",
        "...........##...",
        "..........##....",
        "................",
        "................",
        "................",
        "................",
        "................",
    ])
    a.label("spr_pats")
    for sp in (spr_knight_r_white, spr_knight_r_red, spr_knight_l_white, spr_knight_l_red,
               spr_bat_up, spr_bat_dn, spr_skel, spr_arrow):
        a.db(sp)

    # 32x24 Castle Map (tile 0=black, 1=wall, 2=moss floor, 3=brick, 4=window, 5=torch, 6=gem, 7=divider, 8=star)
    grid = [[0] * 32 for _ in range(24)]
    # Row 0: HUD text (" 1UP 000000 MSX KNIGHT LIVES 3  ")
    hud = " 1UP 000000 MSX KNIGHT  LIVES 3 "
    for x, ch in enumerate(hud[:32]):
        grid[0][x] = ord(ch)
    # Row 1: HUD cyan/blue divider
    for x in range(32): grid[1][x] = 7
    # Left & Right Castle Stone Walls (cols 0, 1 and 30, 31)
    for y in range(2, 24):
        grid[y][0] = 1; grid[y][1] = 1
        grid[y][30] = 1; grid[y][31] = 1
    # Background Gothic windows & torches & stars
    for wx in (6, 15, 24):
        grid[4][wx] = 4; grid[13][wx] = 4
    grid[15][3] = 5; grid[15][28] = 5
    grid[8][3] = 5;  grid[8][28] = 5
    for sx, sy in ((10, 3), (20, 3), (12, 9), (22, 9)):
        grid[sy][sx] = 8
    # Top Platform (row 7, cols 10..21) + Gem
    for x in range(10, 22): grid[7][x] = 2
    grid[6][15] = 6
    # Upper-Mid Platform (row 12, cols 6..25) + Gem
    for x in range(6, 26): grid[12][x] = 2
    grid[11][15] = 6
    # Lower-Mid Split Platforms (row 17, cols 2..13 and 18..29) + Gems
    for x in range(2, 14): grid[17][x] = 2
    for x in range(18, 30): grid[17][x] = 2
    grid[16][5] = 6; grid[16][25] = 6
    # Main Castle Floor (row 22 moss brick, row 23 solid stone)
    for x in range(2, 30):
        grid[22][x] = 2
        grid[23][x] = 3
    grid[21][12] = 6

    a.label("castle_map")
    for y in range(24):
        a.db(*grid[y])

    return a.finish(pad_to=16384, fill=0xFF)


# =============================================================================
# 3. Bundled MSX1 Game #2: MSX2P.ROM (16 KiB "AB" Cartridge @ $4000)
#    MSX Star Arena 2P — SCREEN 2 Space Station + 16x16 Hardware Sprites + Dual Joysticks!
# =============================================================================
def build_msx2p_rom(font_bytes):
    a = Z80Asm(0x4000)

    WRTVDP = 0x0047
    FILVRM = 0x0056
    LDIRVM = 0x005C
    INIGRP = 0x0072
    GICINI = 0x0090
    WRTPSG = 0x0093
    GTSTCK = 0x00D5
    GTTRIG = 0x00D8

    # Game State RAM ($C300..)
    P1_X   = 0xC300; P1_Y   = 0xC301; P1_DIR = 0xC302; P1_SC  = 0xC303
    P2_X   = 0xC304; P2_Y   = 0xC305; P2_DIR = 0xC306; P2_SC  = 0xC307
    B1_ACT = 0xC308; B1_X   = 0xC309; B1_Y   = 0xC30A; B1_DX  = 0xC30B; B1_DY = 0xC30C
    B2_ACT = 0xC30D; B2_X   = 0xC30E; B2_Y   = 0xC30F; B2_DX  = 0xC310; B2_DY = 0xC311
    SFX_T  = 0xC312; FLASH  = 0xC313; FRM    = 0xC314
    SAT    = 0xC340

    # MSX1 Cartridge "AB" Header @ $4000
    a.db(b"AB")
    a.dw("start")
    a.dw(0, 0, 0, 0, 0, 0)

    a.label("start")
    a.di()
    a.ld_sp_nn(0xF380)
    a.call(GICINI)
    a.call(INIGRP)
    a.ld_b_n(0xF1); a.ld_c_n(7); a.call(WRTVDP)
    a.ld_b_n(0xA2); a.ld_c_n(1); a.call(WRTVDP)

    # Load font + bright neon HUD colors in bank 0
    for base in (0x0100, 0x0900, 0x1100):
        a.ld_hl_nn("font_data"); a.ld_de_nn(base); a.ld_bc_nn(96 * 8); a.call(LDIRVM)
    a.ld_hl_nn("hud_cols"); a.ld_de_nn(0x2100); a.ld_bc_nn(96 * 8); a.call(LDIRVM)

    # Upload 6 shaded SCREEN 2 sci-fi tiles (1..6) to all 3 banks
    for bank in range(3):
        a.ld_hl_nn("s2_pats"); a.ld_de_nn(bank * 0x0800 + 8); a.ld_bc_nn(6 * 8); a.call(LDIRVM)
        a.ld_hl_nn("s2_cols"); a.ld_de_nn(0x2000 + bank * 0x0800 + 8); a.ld_bc_nn(6 * 8); a.call(LDIRVM)

    # Upload 6 16x16 hardware sprites (P1 R/L, P2 L/R, Laser H/V)
    a.ld_hl_nn("spr_pats"); a.ld_de_nn(0x3800); a.ld_bc_nn(6 * 32); a.call(LDIRVM)

    # Upload 32x24 Arena Name Table
    a.ld_hl_nn("arena_map"); a.ld_de_nn(0x1800); a.ld_bc_nn(768); a.call(LDIRVM)

    # Enable SCREEN 2 + 16x16 sprites + VBlank IRQ
    a.ld_b_n(0xE2); a.ld_c_n(1); a.call(WRTVDP)

    # Init state
    a.ld_a_n(36);  a.ld_mem_a(P1_X); a.ld_a_n(92);  a.ld_mem_a(P1_Y); a.ld_a_n(3); a.ld_mem_a(P1_DIR)
    a.ld_a_n(204); a.ld_mem_a(P2_X); a.ld_a_n(92);  a.ld_mem_a(P2_Y); a.ld_a_n(7); a.ld_mem_a(P2_DIR)
    a.xor_a()
    a.ld_mem_a(P1_SC); a.ld_mem_a(P2_SC); a.ld_mem_a(B1_ACT); a.ld_mem_a(B2_ACT)
    a.ld_mem_a(SFX_T); a.ld_mem_a(FLASH); a.ld_mem_a(FRM)
    a.ld_a_n(7); a.ld_e_n(0xB8 & 0xF8); a.call(WRTPSG)
    a.ei()

    # Main 60 Hz 2P Loop
    a.label("loop")
    a.halt()
    a.ld_a_mem(FRM); a.inc_a(); a.ld_mem_a(FRM)
    a.ld_a_mem(FLASH); a.or_a(); a.jr_z("no_fl")
    a.dec_a(); a.ld_mem_a(FLASH)
    a.jr_nz("no_fl")
    a.ld_b_n(0xF1); a.ld_c_n(7); a.call(WRTVDP)
    a.label("no_fl")

    a.ld_a_mem(SFX_T); a.or_a(); a.jr_z("no_sfx")
    a.dec_a(); a.ld_mem_a(SFX_T); a.jr_nz("no_sfx")
    a.ld_a_n(8); a.ld_e_n(0); a.call(WRTPSG)
    a.ld_a_n(9); a.ld_e_n(0); a.call(WRTPSG)
    a.label("no_sfx")

    # --- Update P1 (Joy Port A = GTSTCK(1) / GTTRIG(1)) ---
    a.ld_a_n(1); a.call(GTSTCK)
    a.call("move_p1")
    a.ld_a_mem(B1_ACT); a.or_a(); a.jr_nz("upd_b1")
    a.ld_a_n(1); a.call(GTTRIG); a.or_a(); a.jp_z("do_p2")
    a.ld_a_n(1); a.ld_mem_a(B1_ACT)
    a.ld_a_mem(P1_X); a.ld_mem_a(B1_X)
    a.ld_a_mem(P1_Y); a.ld_mem_a(B1_Y)
    a.ld_a_mem(P1_DIR); a.call("dir_to_vel")
    a.ld_r_r('A', 'B'); a.ld_mem_a(B1_DX)
    a.ld_r_r('A', 'C'); a.ld_mem_a(B1_DY)
    a.ld_a_n(0); a.ld_e_n(0x48); a.call(WRTPSG)
    a.ld_a_n(1); a.ld_e_n(0x00); a.call(WRTPSG)
    a.ld_a_n(8); a.ld_e_n(13); a.call(WRTPSG)
    a.ld_a_n(7); a.ld_mem_a(SFX_T)
    a.jp("do_p2")

    a.label("upd_b1")
    a.ld_a_mem(B1_DX); a.ld_r_r('B', 'A'); a.ld_a_mem(B1_X); a.add_a_b()
    a.cp_n(14); a.jr_c("k_b1"); a.cp_n(230); a.jr_nc("k_b1"); a.ld_mem_a(B1_X)
    a.ld_a_mem(B1_DY); a.ld_r_r('B', 'A'); a.ld_a_mem(B1_Y); a.add_a_b()
    a.cp_n(22); a.jr_c("k_b1"); a.cp_n(172); a.jr_nc("k_b1"); a.ld_mem_a(B1_Y)
    # Hit test vs P2
    a.ld_a_mem(P2_X); a.ld_r_r('B', 'A'); a.ld_a_mem(B1_X); a.sub_b(); a.add_a_n(12); a.cp_n(24); a.jr_nc("do_p2")
    a.ld_a_mem(P2_Y); a.ld_r_r('B', 'A'); a.ld_a_mem(B1_Y); a.sub_b(); a.add_a_n(12); a.cp_n(24); a.jr_nc("do_p2")
    a.ld_a_mem(P1_SC); a.inc_a(); a.cp_n(99); a.jr_c("p1s"); a.xor_a()
    a.label("p1s"); a.ld_mem_a(P1_SC); a.call("draw_scores"); a.call("hit_fx")
    a.label("k_b1"); a.xor_a(); a.ld_mem_a(B1_ACT)

    # --- Update P2 (Joy Port B = GTSTCK(2) / GTTRIG(2)) ---
    a.label("do_p2")
    a.ld_a_n(2); a.call(GTSTCK)
    a.call("move_p2")
    a.ld_a_mem(B2_ACT); a.or_a(); a.jr_nz("upd_b2")
    a.ld_a_n(2); a.call(GTTRIG); a.or_a(); a.jp_z("draw_sat")
    a.ld_a_n(1); a.ld_mem_a(B2_ACT)
    a.ld_a_mem(P2_X); a.ld_mem_a(B2_X)
    a.ld_a_mem(P2_Y); a.ld_mem_a(B2_Y)
    a.ld_a_mem(P2_DIR); a.call("dir_to_vel")
    a.ld_r_r('A', 'B'); a.ld_mem_a(B2_DX)
    a.ld_r_r('A', 'C'); a.ld_mem_a(B2_DY)
    a.ld_a_n(2); a.ld_e_n(0x68); a.call(WRTPSG)
    a.ld_a_n(3); a.ld_e_n(0x00); a.call(WRTPSG)
    a.ld_a_n(9); a.ld_e_n(13); a.call(WRTPSG)
    a.ld_a_n(7); a.ld_mem_a(SFX_T)
    a.jp("draw_sat")

    a.label("upd_b2")
    a.ld_a_mem(B2_DX); a.ld_r_r('B', 'A'); a.ld_a_mem(B2_X); a.add_a_b()
    a.cp_n(14); a.jr_c("k_b2"); a.cp_n(230); a.jr_nc("k_b2"); a.ld_mem_a(B2_X)
    a.ld_a_mem(B2_DY); a.ld_r_r('B', 'A'); a.ld_a_mem(B2_Y); a.add_a_b()
    a.cp_n(22); a.jr_c("k_b2"); a.cp_n(172); a.jr_nc("k_b2"); a.ld_mem_a(B2_Y)
    # Hit test vs P1
    a.ld_a_mem(P1_X); a.ld_r_r('B', 'A'); a.ld_a_mem(B2_X); a.sub_b(); a.add_a_n(12); a.cp_n(24); a.jr_nc("draw_sat")
    a.ld_a_mem(P1_Y); a.ld_r_r('B', 'A'); a.ld_a_mem(B2_Y); a.sub_b(); a.add_a_n(12); a.cp_n(24); a.jr_nc("draw_sat")
    a.ld_a_mem(P2_SC); a.inc_a(); a.cp_n(99); a.jr_c("p2s"); a.xor_a()
    a.label("p2s"); a.ld_mem_a(P2_SC); a.call("draw_scores"); a.call("hit_fx")
    a.label("k_b2"); a.xor_a(); a.ld_mem_a(B2_ACT)

    # --- Build & Upload 4 Hardware Sprites (P1, P2, B1, B2) ---
    a.label("draw_sat")
    a.ld_hl_nn(SAT)
    # Sprite 0: P1 Yellow Starfighter (col 11 Light Yellow)
    a.ld_a_mem(P1_Y); a.dec_a(); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(P1_X); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(P1_DIR); a.cp_n(7); a.ld_a_n(0); a.jr_nz("s0p"); a.ld_a_n(4)
    a.label("s0p"); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(11); a.ld_hl_a(); a.inc_hl()
    # Sprite 1: P2 Cyan Starfighter (col 7 Cyan)
    a.ld_a_mem(P2_Y); a.dec_a(); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(P2_X); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(P2_DIR); a.cp_n(3); a.ld_a_n(12); a.jr_nz("s1p"); a.ld_a_n(8)
    a.label("s1p"); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(7); a.ld_hl_a(); a.inc_hl()
    # Sprite 2: P1 Laser (col 10 Dark Yellow / White)
    a.ld_a_mem(B1_ACT); a.or_a(); a.jr_z("s2o")
    a.ld_a_mem(B1_Y); a.dec_a(); a.jr("s2y")
    a.label("s2o"); a.ld_a_n(0xE0)
    a.label("s2y"); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(B1_X); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(16); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(15); a.ld_hl_a(); a.inc_hl()
    # Sprite 3: P2 Laser (col 9 Light Red)
    a.ld_a_mem(B2_ACT); a.or_a(); a.jr_z("s3o")
    a.ld_a_mem(B2_Y); a.dec_a(); a.jr("s3y")
    a.label("s3o"); a.ld_a_n(0xE0)
    a.label("s3y"); a.ld_hl_a(); a.inc_hl()
    a.ld_a_mem(B2_X); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(16); a.ld_hl_a(); a.inc_hl()
    a.ld_a_n(9); a.ld_hl_a(); a.inc_hl()
    # Terminator
    a.ld_a_n(0xD0); a.ld_hl_a()
    a.ld_hl_nn(SAT); a.ld_de_nn(0x1B00); a.ld_bc_nn(17); a.call(LDIRVM)
    a.jp("loop")

    # Helper: move P1 / P2 from MSX stick code A (1..8)
    for nm, px, py, pd in (("move_p1", P1_X, P1_Y, P1_DIR), ("move_p2", P2_X, P2_Y, P2_DIR)):
        a.label(nm)
        a.or_a(); a.ret_z()
        a.ld_mem_a(pd)
        a.ld_r_r('B', 'A')
        # Up: 1,2,8
        a.cp_n(1); a.jr_z(f"{nm}_u"); a.cp_n(2); a.jr_z(f"{nm}_u"); a.cp_n(8); a.jr_z(f"{nm}_u"); a.jr(f"{nm}_cd")
        a.label(f"{nm}_u"); a.ld_a_mem(py); a.cp_n(24); a.jr_c(f"{nm}_cd"); a.sub_n(2); a.ld_mem_a(py)
        # Down: 4,5,6
        a.label(f"{nm}_cd"); a.ld_r_r('A', 'B')
        a.cp_n(4); a.jr_z(f"{nm}_d"); a.cp_n(5); a.jr_z(f"{nm}_d"); a.cp_n(6); a.jr_z(f"{nm}_d"); a.jr(f"{nm}_cl")
        a.label(f"{nm}_d"); a.ld_a_mem(py); a.cp_n(160); a.jr_nc(f"{nm}_cl"); a.add_a_n(2); a.ld_mem_a(py)
        # Left: 6,7,8
        a.label(f"{nm}_cl"); a.ld_r_r('A', 'B')
        a.cp_n(6); a.jr_z(f"{nm}_l"); a.cp_n(7); a.jr_z(f"{nm}_l"); a.cp_n(8); a.jr_z(f"{nm}_l"); a.jr(f"{nm}_cr")
        a.label(f"{nm}_l"); a.ld_a_mem(px); a.cp_n(16); a.jr_c(f"{nm}_cr"); a.sub_n(2); a.ld_mem_a(px)
        # Right: 2,3,4
        a.label(f"{nm}_cr"); a.ld_r_r('A', 'B')
        a.cp_n(2); a.jr_z(f"{nm}_r"); a.cp_n(3); a.jr_z(f"{nm}_r"); a.cp_n(4); a.jr_z(f"{nm}_r"); a.ret()
        a.label(f"{nm}_r"); a.ld_a_mem(px); a.cp_n(224); a.ret_nc(); a.add_a_n(2); a.ld_mem_a(px); a.ret()

    a.label("dir_to_vel")  # A=1..8 -> B=dx, C=dy
    a.ld_b_n(0); a.ld_c_n(0)
    a.cp_n(1); a.jr_z("dv_u"); a.cp_n(5); a.jr_z("dv_d")
    a.cp_n(7); a.jr_z("dv_l"); a.cp_n(3); a.jr_z("dv_r")
    a.cp_n(2); a.jr_z("dv_ur"); a.cp_n(4); a.jr_z("dv_dr")
    a.cp_n(6); a.jr_z("dv_dl")
    a.ld_b_n(0xFC); a.ld_c_n(0xFC); a.ret()
    a.label("dv_u");  a.ld_c_n(0xFB); a.ret()
    a.label("dv_d");  a.ld_c_n(5); a.ret()
    a.label("dv_l");  a.ld_b_n(0xFB); a.ret()
    a.label("dv_r");  a.ld_b_n(5); a.ret()
    a.label("dv_ur"); a.ld_b_n(4); a.ld_c_n(0xFC); a.ret()
    a.label("dv_dr"); a.ld_b_n(4); a.ld_c_n(4); a.ret()
    a.label("dv_dl"); a.ld_b_n(0xFC); a.ld_c_n(4); a.ret()

    a.label("hit_fx")
    a.ld_b_n(0xF6); a.ld_c_n(7); a.call(WRTVDP)  # Dark Red border flash!
    a.ld_a_n(6); a.ld_mem_a(FLASH)
    a.ld_a_n(0); a.ld_e_n(0xF0); a.call(WRTPSG)
    a.ld_a_n(1); a.ld_e_n(0x01); a.call(WRTPSG)
    a.ld_a_n(8); a.ld_e_n(15); a.call(WRTPSG)
    a.ld_a_n(12); a.ld_mem_a(SFX_T)
    a.ret()

    a.label("draw_scores")
    # Update P1 score at $1804..$1805 and P2 score at $181D..$181E
    a.ld_a_mem(P1_SC); a.ld_hl_nn(0x1804); a.call("wr_2d")
    a.ld_a_mem(P2_SC); a.ld_hl_nn(0x181D); a.jp("wr_2d")
    a.label("wr_2d")
    a.ld_b_n(0)
    a.label("w2_lp")
    a.cp_n(10); a.jr_c("w2_dn"); a.sub_n(10); a.inc_b(); a.jr("w2_lp")
    a.label("w2_dn")
    a.push_af()
    a.ld_r_r('A', 'B'); a.add_a_n(ord('0')); a.call(0x004D)
    a.inc_hl()
    a.pop_af(); a.add_a_n(ord('0')); a.jp(0x004D)

    # --- Assets ---
    a.label("hud_cols")
    for ch in range(32, 128):
        a.db(0xF4, 0xF4, 0xB4, 0xB4, 0x74, 0x74, 0x74, 0xF4)
    a.label("font_data"); a.db(font_bytes)

    tiles2 = [
        # 1: Neon Magenta/Blue Space Hull Border
        ["DD44DD44", "D554D554", "DD44DD44", "44DD44DD", "455D455D", "44DD44DD", "DD44DD44", "D554D554"],
        # 2: Metallic Beveled Bunker TL
        ["FFFFFFFF", "FEEEEEEE", "FE555555", "FE5DD555", "FE5D9555", "FE5DF555", "FE5D9555", "FE5DD555"],
        # 3: Metallic Beveled Bunker BR
        ["555DD5E4", "5559D5E4", "555FD5E4", "5559D5E4", "555DD5E4", "555555E4", "EEEEEEE4", "44444444"],
        # 4: Glowing Energy Core
        ["..7777..", ".7FFFF7.", "7F7777F7", "7F7FF7F7", "7F7FF7F7", "7F7777F7", ".7FFFF7.", "..7777.."],
        # 5: Starfield dot A
        ["........", "........", "...E....", "........", "........", "........", "......5.", "........"],
        # 6: Cyan/Blue HUD Bar
        ["77777777", "55555555", "44444444", "11111111", "11111111", "11111111", "11111111", "11111111"],
    ]
    p2 = bytearray(); c2 = bytearray()
    for t in tiles2:
        p, c = pack_s2_tile(t, default_bg=1)
        p2.extend(p); c2.extend(c)
    a.label("s2_pats"); a.db(p2)
    a.label("s2_cols"); a.db(c2)

    ship_r = [
        "................",
        "..####..........",
        "..######........",
        "....######......",
        ".....#######....",
        "..############..",
        "..##############",
        "..##############",
        "..##############",
        "..############..",
        ".....#######....",
        "....######......",
        "..######........",
        "..####..........",
        "................",
        "................",
    ]
    ship_l = [r[::-1] for r in ship_r]
    laser = [
        "................",
        "................",
        "................",
        "................",
        "................",
        ".....######.....",
        "....########....",
        "...##########...",
        "....########....",
        ".....######.....",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
    ]
    a.label("spr_pats")
    for s in (ship_r, ship_l, ship_r, ship_l, laser, laser):
        a.db(pack_spr16(s))

    grid = [[0] * 32 for _ in range(24)]
    hud = " P1:00    MSX ARENA 2P    P2:00 "
    for x, ch in enumerate(hud[:32]):
        grid[0][x] = ord(ch)
    for x in range(32): grid[1][x] = 6
    # Arena border (rows 2 & 23, cols 0 & 31)
    for x in range(32):
        grid[2][x] = 1; grid[23][x] = 1
    for y in range(2, 24):
        grid[y][0] = 1; grid[y][31] = 1
    # Starfield accents
    for sx, sy in ((4,5),(9,7),(22,6),(27,5),(7,18),(12,20),(25,19),(20,17),(6,12),(25,12)):
        grid[sy][sx] = 5
    # Two symmetric metallic beveled bunkers with glowing energy cores
    for by in (7, 16):
        grid[by][14] = 2; grid[by][15] = 4; grid[by][16] = 4; grid[by][17] = 3
        grid[by+1][14] = 2; grid[by+1][15] = 3; grid[by+1][16] = 2; grid[by+1][17] = 3

    a.label("arena_map")
    for y in range(24):
        a.db(*grid[y])

    return a.finish(pad_to=16384, fill=0xFF)


def main():
    font = build_font_bytes()
    bios = build_open_msx_bios(font)
    knight = build_knight_rom(font)
    msx2p = build_msx2p_rom(font)

    out = [
        "/* Auto-generated by tools/gen_umsx_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        "",
        f"#define MSX_BIOS_ROM_LEN {len(bios)}u",
        "static const uint8_t msx_bios_rom[] PROGMEM = {",
    ]
    for i in range(0, len(bios), 16):
        out.append("    " + ", ".join(f"0x{b:02X}" for b in bios[i:i+16]) + ",")
    out.append("};")
    (ROOT / "msx_bios_gen.h").write_text("\n".join(out) + "\n")
    (ROOT / "default" / "KNIGHT.ROM").write_bytes(knight)
    (ROOT / "default" / "MSX2P.ROM").write_bytes(msx2p)
    print(f"Generated msx_bios_gen.h ({len(bios)}B), default/KNIGHT.ROM ({len(knight)}B), default/MSX2P.ROM ({len(msx2p)}B)")


if __name__ == "__main__":
    main()
