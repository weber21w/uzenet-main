#!/usr/bin/env python3
"""
Clean-room Z80 macro assembler & asset generator for USPEC (Sinclair ZX Spectrum 16K/48K):
  1. spec_os_gen.h  - Authentic 8x8 ZX Spectrum ROM font (768 B @ $3D00-$3FFF)
                      + 4 KiB Clean-Room Open Spectrum OS & Mini-BASIC ($0000-$0FFF)
                        with real IM 1 ($0038) 8x5 keyboard scanner, BEEPER ($03B5),
                        rainbow stripes, flashing K cursor, HELP/CLS/BORDER/BEEP/DEMO!
  2. JETMAN.SPX     - 16 KiB Interface 2 Cart (1P Jetpac-style Space Arcade with BRIGHT
                      8-color platforms, rocket, falling fuel pods, swooping aliens,
                      laser, Kempston + Sinclair + QAOP controls, Beeper + AY-3-8912!)
  3. SPEC2P.SPX     - 16 KiB Interface 2 Cart (2P Simultaneous Neon Light-Cycles Arena
                      with vibrant BRIGHT trails, border-flash explosions, auto-AI until
                      P2 moves, built for 2P UzeNet lockstep netplay, Beeper + AY-3-8912!)
"""
import pathlib


# =========================================================================
# Clean Two-Pass Z80 Assembler
# =========================================================================
class AsmZ80:
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (off, kind, tgt)

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        assert name not in self.labels, f"Duplicate label {name}"
        self.labels[name] = self.pc

    def org_pad(self, addr, fill=0x00):
        assert addr >= self.pc, f"org_pad 0x{addr:04X} < PC 0x{self.pc:04X}"
        self.buf.extend(bytes([fill]) * (addr - self.pc))

    def db(self, *vals):
        for v in vals:
            self.buf.append(v & 0xFF)

    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((len(self.buf), "abs", v))
                self.buf.extend((0, 0))
            else:
                self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))

    def ds(self, s):
        self.buf.extend(s.encode("ascii"))

    def _imm16(self, v):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), "abs", v))
            self.buf.extend((0, 0))
        else:
            self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))

    def _rel(self, tgt):
        self.fixups.append((len(self.buf), "rel", tgt))
        self.buf.append(0)

    # Control / Misc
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
    def exx(self): self.db(0xD9)
    def ldir(self): self.db(0xED, 0xB0)
    def cpl(self): self.db(0x2F)
    def scf(self): self.db(0x37)
    def ccf(self): self.db(0x3F)
    def rrca(self): self.db(0x0F)
    def rlca(self): self.db(0x07)
    def rra(self): self.db(0x1F)
    def rla(self): self.db(0x17)

    # Stack
    def push_bc(self): self.db(0xC5)
    def push_de(self): self.db(0xD5)
    def push_hl(self): self.db(0xE5)
    def push_af(self): self.db(0xF5)
    def pop_bc(self): self.db(0xC1)
    def pop_de(self): self.db(0xD1)
    def pop_hl(self): self.db(0xE1)
    def pop_af(self): self.db(0xF1)

    # 8-bit loads
    def ld_a_n(self, n): self.db(0x3E, n)
    def ld_b_n(self, n): self.db(0x06, n)
    def ld_c_n(self, n): self.db(0x0E, n)
    def ld_d_n(self, n): self.db(0x16, n)
    def ld_e_n(self, n): self.db(0x1E, n)
    def ld_h_n(self, n): self.db(0x26, n)
    def ld_l_n(self, n): self.db(0x2E, n)
    def ld_ihl_n(self, n): self.db(0x36, n)

    def ld_a_b(self): self.db(0x78)
    def ld_a_c(self): self.db(0x79)
    def ld_a_d(self): self.db(0x7A)
    def ld_a_e(self): self.db(0x7B)
    def ld_a_h(self): self.db(0x7C)
    def ld_a_l(self): self.db(0x7D)
    def ld_a_ihl(self): self.db(0x7E)
    def ld_b_a(self): self.db(0x47)
    def ld_b_c(self): self.db(0x41)
    def ld_b_ihl(self): self.db(0x46)
    def ld_c_a(self): self.db(0x4F)
    def ld_c_b(self): self.db(0x48)
    def ld_d_a(self): self.db(0x57)
    def ld_d_ihl(self): self.db(0x56)
    def ld_e_a(self): self.db(0x5F)
    def ld_e_ihl(self): self.db(0x5E)
    def ld_h_a(self): self.db(0x67)
    def ld_l_a(self): self.db(0x6F)
    def ld_ihl_a(self): self.db(0x77)
    def ld_ihl_b(self): self.db(0x70)
    def ld_ihl_c(self): self.db(0x71)
    def ld_ihl_d(self): self.db(0x72)
    def ld_ihl_e(self): self.db(0x73)
    def ld_ide_a(self): self.db(0x12)
    def ld_a_ide(self): self.db(0x1A)
    def ld_ibc_a(self): self.db(0x02)
    def ld_a_ibc(self): self.db(0x0A)
    def ld_a_mem(self, a): self.db(0x3A); self._imm16(a)
    def ld_mem_a(self, a): self.db(0x32); self._imm16(a)

    # 16-bit loads
    def ld_bc_nn(self, nn): self.db(0x01); self._imm16(nn)
    def ld_de_nn(self, nn): self.db(0x11); self._imm16(nn)
    def ld_hl_nn(self, nn): self.db(0x21); self._imm16(nn)
    def ld_sp_nn(self, nn): self.db(0x31); self._imm16(nn)
    def ld_hl_mem(self, a): self.db(0x2A); self._imm16(a)
    def ld_mem_hl(self, a): self.db(0x22); self._imm16(a)

    # Inc / Dec / Add16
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
    def inc_ihl(self): self.db(0x34)
    def dec_ihl(self): self.db(0x35)
    def inc_bc(self): self.db(0x03)
    def dec_bc(self): self.db(0x0B)
    def inc_de(self): self.db(0x13)
    def dec_de(self): self.db(0x1B)
    def inc_hl(self): self.db(0x23)
    def dec_hl(self): self.db(0x2B)
    def add_hl_bc(self): self.db(0x09)
    def add_hl_de(self): self.db(0x19)
    def add_hl_hl(self): self.db(0x29)

    # ALU 8-bit
    def add_a_n(self, n): self.db(0xC6, n)
    def add_a_b(self): self.db(0x80)
    def add_a_c(self): self.db(0x81)
    def add_a_d(self): self.db(0x82)
    def add_a_e(self): self.db(0x83)
    def add_a_l(self): self.db(0x85)
    def add_a_a(self): self.db(0x87)
    def sub_n(self, n): self.db(0xD6, n)
    def sub_b(self): self.db(0x90)
    def sub_c(self): self.db(0x91)
    def and_n(self, n): self.db(0xE6, n)
    def and_b(self): self.db(0xA0)
    def and_ihl(self): self.db(0xA6)
    def xor_a(self): self.db(0xAF)
    def xor_n(self, n): self.db(0xEE, n)
    def or_a(self): self.db(0xB7)
    def or_b(self): self.db(0xB0)
    def or_c(self): self.db(0xB1)
    def or_d(self): self.db(0xB2)
    def or_e(self): self.db(0xB3)
    def or_l(self): self.db(0xB5)
    def or_ihl(self): self.db(0xB6)
    def or_n(self, n): self.db(0xF6, n)
    def cp_n(self, n): self.db(0xFE, n)
    def cp_b(self): self.db(0xB8)
    def cp_c(self): self.db(0xB9)
    def cp_d(self): self.db(0xBA)
    def cp_e(self): self.db(0xBB)
    def cp_ihl(self): self.db(0xBE)

    # CB shifts/bits
    def srl_a(self): self.db(0xCB, 0x3F)
    def sla_a(self): self.db(0xCB, 0x27)
    def rlc_b(self): self.db(0xCB, 0x00)
    def bit_a(self, b): self.db(0xCB, 0x47 | ((b & 7) << 3))
    def bit_ihl(self, b): self.db(0xCB, 0x46 | ((b & 7) << 3))
    def set_ihl(self, b): self.db(0xCB, 0xC6 | ((b & 7) << 3))

    # Port I/O
    def out_n_a(self, p): self.db(0xD3, p)
    def in_a_n(self, p): self.db(0xDB, p)
    def out_c_a(self): self.db(0xED, 0x79)
    def out_c_b(self): self.db(0xED, 0x41)
    def in_a_c(self): self.db(0xED, 0x78)

    # Jumps / Calls / Branches
    def jp(self, t): self.db(0xC3); self._imm16(t)
    def jp_z(self, t): self.db(0xCA); self._imm16(t)
    def jp_nz(self, t): self.db(0xC2); self._imm16(t)
    def jp_c(self, t): self.db(0xDA); self._imm16(t)
    def jp_nc(self, t): self.db(0xD2); self._imm16(t)
    def jr(self, t): self.db(0x18); self._rel(t)
    def jr_z(self, t): self.db(0x28); self._rel(t)
    def jr_nz(self, t): self.db(0x20); self._rel(t)
    def jr_c(self, t): self.db(0x38); self._rel(t)
    def jr_nc(self, t): self.db(0x30); self._rel(t)
    def djnz(self, t): self.db(0x10); self._rel(t)
    def call(self, t): self.db(0xCD); self._imm16(t)
    def call_z(self, t): self.db(0xCC); self._imm16(t)
    def call_nz(self, t): self.db(0xC4); self._imm16(t)

    def link(self, size=None, fill=0x00):
        for off, kind, tgt in self.fixups:
            assert tgt in self.labels, f"Undefined label {tgt}"
            addr = self.labels[tgt]
            if kind == "abs":
                self.buf[off] = addr & 0xFF
                self.buf[off + 1] = (addr >> 8) & 0xFF
            elif kind == "rel":
                rel = addr - (self.org + off + 1)
                assert -128 <= rel <= 127, f"JR out of range to {tgt}: {rel}"
                self.buf[off] = rel & 0xFF
        if size is not None:
            assert len(self.buf) <= size, f"ROM overflow: {len(self.buf)} > {size}"
            self.buf.extend(bytes([fill]) * (size - len(self.buf)))
        return bytes(self.buf)


# =========================================================================
# 1. Crisp 8x8 ZX Spectrum Font (96 glyphs: ASCII 0x20..0x7F = 768 B @ $3D00)
#    Designed for crystal readability both at 8px and 5px (5:8 LUT) width!
# =========================================================================
FONT5X7 = {
    ' ': [0x00,0x00,0x00,0x00,0x00,0x00,0x00],
    '!': [0x20,0x20,0x20,0x20,0x20,0x00,0x20],
    '"': [0x50,0x50,0x50,0x00,0x00,0x00,0x00],
    '#': [0x50,0xF8,0x50,0x50,0xF8,0x50,0x00],
    '$': [0x20,0x78,0xA0,0x70,0x28,0xF0,0x20],
    '%': [0xC8,0xD0,0x20,0x40,0x98,0x18,0x00],
    '&': [0x60,0x90,0x60,0xA8,0x90,0x68,0x00],
    "'": [0x20,0x20,0x40,0x00,0x00,0x00,0x00],
    '(': [0x10,0x20,0x40,0x40,0x40,0x20,0x10],
    ')': [0x40,0x20,0x10,0x10,0x10,0x20,0x40],
    '*': [0x00,0x50,0x20,0xF8,0x20,0x50,0x00],
    '+': [0x00,0x20,0x20,0xF8,0x20,0x20,0x00],
    ',': [0x00,0x00,0x00,0x00,0x20,0x20,0x40],
    '-': [0x00,0x00,0x00,0xF8,0x00,0x00,0x00],
    '.': [0x00,0x00,0x00,0x00,0x00,0x60,0x60],
    '/': [0x08,0x10,0x20,0x40,0x80,0x00,0x00],
    '0': [0x70,0x88,0x98,0xA8,0xC8,0x88,0x70],
    '1': [0x20,0x60,0x20,0x20,0x20,0x20,0x70],
    '2': [0x70,0x88,0x08,0x30,0x40,0x80,0xF8],
    '3': [0x70,0x88,0x08,0x30,0x08,0x88,0x70],
    '4': [0x10,0x30,0x50,0x90,0xF8,0x10,0x10],
    '5': [0xF8,0x80,0xF0,0x08,0x08,0x88,0x70],
    '6': [0x70,0x80,0xF0,0x88,0x88,0x88,0x70],
    '7': [0xF8,0x08,0x10,0x20,0x40,0x40,0x40],
    '8': [0x70,0x88,0x88,0x70,0x88,0x88,0x70],
    '9': [0x70,0x88,0x88,0x78,0x08,0x10,0x60],
    ':': [0x00,0x20,0x20,0x00,0x20,0x20,0x00],
    ';': [0x00,0x20,0x20,0x00,0x20,0x20,0x40],
    '<': [0x10,0x20,0x40,0x80,0x40,0x20,0x10],
    '=': [0x00,0x00,0xF8,0x00,0xF8,0x00,0x00],
    '>': [0x40,0x20,0x10,0x08,0x10,0x20,0x40],
    '?': [0x70,0x88,0x08,0x30,0x20,0x00,0x20],
    '@': [0x70,0x88,0xB8,0xA8,0xB8,0x80,0x70],
    'A': [0x70,0x88,0x88,0xF8,0x88,0x88,0x88],
    'B': [0xF0,0x88,0x88,0xF0,0x88,0x88,0xF0],
    'C': [0x70,0x88,0x80,0x80,0x80,0x88,0x70],
    'D': [0xE0,0x90,0x88,0x88,0x88,0x90,0xE0],
    'E': [0xF8,0x80,0x80,0xF0,0x80,0x80,0xF8],
    'F': [0xF8,0x80,0x80,0xF0,0x80,0x80,0x80],
    'G': [0x70,0x88,0x80,0xB8,0x88,0x88,0x78],
    'H': [0x88,0x88,0x88,0xF8,0x88,0x88,0x88],
    'I': [0x70,0x20,0x20,0x20,0x20,0x20,0x70],
    'J': [0x38,0x08,0x08,0x08,0x88,0x88,0x70],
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
    'V': [0x88,0x88,0x88,0x88,0x50,0x50,0x20],
    'W': [0x88,0x88,0x88,0xA8,0xA8,0xD8,0x88],
    'X': [0x88,0x88,0x50,0x20,0x50,0x88,0x88],
    'Y': [0x88,0x88,0x50,0x20,0x20,0x20,0x20],
    'Z': [0xF8,0x08,0x10,0x20,0x40,0x80,0xF8],
    '[': [0x70,0x40,0x40,0x40,0x40,0x40,0x70],
    '\\': [0x80,0x40,0x20,0x10,0x08,0x00,0x00],
    ']': [0x70,0x10,0x10,0x10,0x10,0x10,0x70],
    '^': [0x20,0x50,0x88,0x00,0x00,0x00,0x00],
    '_': [0x00,0x00,0x00,0x00,0x00,0x00,0xF8],
    '`': [0x70,0x88,0xA8,0xB0,0xA8,0x88,0x70], # Copyright (C) symbol at 0x7F/0x60!
}

def expand_5_to_8(b5):
    """Expand 5-bit glyph row (bits 7..3) into crisp 8-bit Spectrum byte (bits 7..1, 1px gap)."""
    b0 = (b5 >> 7) & 1
    b1 = (b5 >> 6) & 1
    b2 = (b5 >> 5) & 1
    b3 = (b5 >> 4) & 1
    b4 = (b5 >> 3) & 1
    # Map 5 pixels cleanly across bits 7..1: [b0, b1, b2, b2, b3, b4, 0, 0] or direct 5->8
    # Wait: our 5px LUT samples bits (7, 6, 4, 3, 1)! So place (b0,b1,b2,b3,b4) at (7,6,4,3,1) + fill!
    return (b0 << 7) | (b1 << 6) | (b1 << 5) | (b2 << 4) | (b3 << 3) | (b3 << 2) | (b4 << 1)

def build_spec_font():
    out = bytearray()
    for code in range(0x20, 0x80):
        ch = chr(code)
        if 'a' <= ch <= 'z':
            ch = ch.upper()
        if code == 0x7F:
            rows = FONT5X7['`'] # Authentic Sinclair (C) copyright glyph at 0x7F!
        else:
            rows = FONT5X7.get(ch, FONT5X7[' '])
        out.append(0x00) # top 1px pad
        for r in rows:
            out.append(expand_5_to_8(r))
    assert len(out) == 768
    return bytes(out)


# Helper: emit Spectrum screen bitmap address calculator in Z80:
# Input: B = row (0..23), C = col (0..31) -> Output: HL = $4000 + row/col top scanline
def emit_scr_addr(a, name="scr_addr"):
    a.label(name)
    # H = 0x40 | (B & 0x18), L = ((B & 7) << 5) | C
    a.ld_a_b(); a.and_n(0x18); a.or_n(0x40); a.ld_h_a()
    a.ld_a_b(); a.and_n(0x07); a.rrca(); a.rrca(); a.rrca(); a.or_c(); a.ld_l_a()
    a.ret()

def emit_attr_addr(a, name="attr_addr"):
    a.label(name)
    # HL = 0x5800 + B*32 + C
    a.ld_a_b(); a.and_n(0x18); a.srl_a(); a.srl_a(); a.srl_a(); a.or_n(0x58); a.ld_h_a()
    a.ld_a_b(); a.and_n(0x07); a.rrca(); a.rrca(); a.rrca(); a.or_c(); a.ld_l_a()
    a.ret()

def emit_draw_char(a, font_addr=0x3D00, name="draw_char"):
    """Input: A = ASCII (32..127), B = row (0..23), C = col (0..31), E = attr. Preserves B,C,E."""
    a.label(name)
    a.push_bc(); a.push_de()
    a.sub_n(32)
    a.ld_l_a(); a.ld_h_n(0)
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl() # *8
    a.ld_de_nn(font_addr); a.add_hl_de()
    a.ex_de_hl() # DE = glyph ptr
    a.call("scr_addr") # HL = screen bitmap ptr
    a.ld_b_n(8)
    a.label(name + "_lp")
    a.ld_a_ide(); a.ld_ihl_a()
    a.inc_de(); a.inc_h()
    a.djnz(name + "_lp")
    a.pop_de(); a.pop_bc()
    a.push_bc()
    a.call("attr_addr")
    a.ld_ihl_e()
    a.pop_bc()
    a.ret()

def emit_print_str(a, name="print_str"):
    """Input: HL = NUL-terminated string, B = row, C = col, E = attr."""
    a.label(name)
    a.ld_a_ihl(); a.or_a(); a.ret_z()
    a.push_hl()
    a.call("draw_char")
    a.pop_hl()
    a.inc_hl(); a.inc_c()
    a.jr(name)

def emit_ay_wr(a, name="ay_wr"):
    """Input: D = reg (0..15), E = val."""
    a.label(name)
    a.push_bc()
    a.ld_bc_nn(0xFFFD); a.ld_a_d(); a.out_c_a()
    a.ld_bc_nn(0xBFFD); a.ld_a_e(); a.out_c_a()
    a.pop_bc()
    a.ret()


# =========================================================================
# 2. Clean-Room Open ZX Spectrum 48K OS & Mini-BASIC (4 KiB @ $0000-$0FFF)
# =========================================================================
def build_spec_os():
    a = AsmZ80(0x0000)

    FRAMES   = 0x5C78  # Real Spectrum FRAMES system variable!
    LAST_K   = 0x5C08  # Real Spectrum LAST_K variable!
    BORDCR   = 0x5C48
    CUR_R    = 0x5D00
    CUR_C    = 0x5D01
    LINELEN  = 0x5D02
    PREV_KEY = 0x5D03
    LINEBUF  = 0x5D10

    # $0000: RESET
    a.di()
    a.jp("boot_start")

    # $0038: IM 1 50 Hz VBlank ISR (exact real Spectrum interrupt vector!)
    a.org_pad(0x0038)
    a.label("isr_0038")
    a.push_af(); a.push_bc(); a.push_de(); a.push_hl()
    a.ld_hl_mem(FRAMES); a.inc_hl(); a.ld_mem_hl(FRAMES)
    a.call("scan_kbd")
    a.pop_hl(); a.pop_de(); a.pop_bc(); a.pop_af()
    a.ei()
    a.reti()

    # $03B5: Real Sinclair ROM BEEPER entry point! (HL = pitch loop, DE = half-cycles)
    a.org_pad(0x03B5)
    a.label("rom_beeper")
    a.push_af(); a.push_bc(); a.push_de(); a.push_hl()
    a.ld_a_mem(BORDCR); a.and_n(7); a.ld_c_a()
    a.label("bp_lp")
    a.ld_a_c(); a.xor_n(0x10); a.ld_c_a(); a.out_n_a(0xFE)
    a.push_hl()
    a.label("bp_dly")
    a.dec_hl(); a.ld_a_h(); a.or_l(); a.jr_nz("bp_dly")
    a.pop_hl()
    a.dec_de(); a.ld_a_d(); a.or_e(); a.jr_nz("bp_lp")
    a.ld_a_c(); a.and_n(7); a.out_n_a(0xFE)
    a.pop_hl(); a.pop_de(); a.pop_bc(); a.pop_af()
    a.ret()

    # Main Boot
    a.label("boot_start")
    a.ld_sp_nn(0x7FFE)
    a.im1()
    a.ld_a_n(7); a.ld_mem_a(BORDCR); a.out_n_a(0xFE) # White border
    a.xor_a(); a.ld_mem_a(LAST_K); a.ld_mem_a(PREV_KEY); a.ld_mem_a(LINELEN)
    a.ld_hl_nn(0); a.ld_mem_hl(FRAMES)

    a.call("cls_white")
    a.call("draw_rainbow_banner")

    a.ei()

    # Friendly 2-tone ULA Beeper chime
    a.ld_hl_nn(90); a.ld_de_nn(70); a.call("rom_beeper")
    a.ld_hl_nn(65); a.ld_de_nn(90); a.call("rom_beeper")

    a.ld_a_n(6); a.ld_mem_a(CUR_R)
    a.ld_a_n(0); a.ld_mem_a(CUR_C)
    a.call("draw_prompt")

    # Main BASIC interactive loop
    a.label("main_lp")
    a.halt()
    # Check LAST_K
    a.ld_a_mem(LAST_K)
    a.or_a(); a.jr_z("main_lp")
    a.ld_b_a()
    a.xor_a(); a.ld_mem_a(LAST_K)
    a.ld_a_b()

    # Key click beep!
    a.push_af()
    a.ld_hl_nn(45); a.ld_de_nn(12); a.call("rom_beeper")
    a.pop_af()

    a.cp_n(0x0D); a.jp_z("exec_line")
    a.cp_n(0x08); a.jp_z("do_bs")

    # Append char if < 28 chars
    a.ld_b_a()
    a.ld_a_mem(LINELEN); a.cp_n(28); a.jr_nc("main_lp")
    a.ld_e_a(); a.ld_d_n(0); a.ld_hl_nn(LINEBUF); a.add_hl_de()
    a.ld_ihl_b()
    a.inc_a(); a.ld_mem_a(LINELEN)

    # Erase K cursor, print char, advance cursor
    a.ld_a_b(); a.push_af()
    a.ld_a_mem(CUR_R); a.ld_b_a()
    a.ld_a_mem(CUR_C); a.ld_c_a()
    a.ld_e_n(0x38) # Black ink on white paper
    a.pop_af()
    a.call("draw_char")
    a.ld_a_mem(CUR_C); a.inc_a(); a.ld_mem_a(CUR_C)
    a.call("draw_k_cursor")
    a.jp("main_lp")

    a.label("do_bs")
    a.ld_a_mem(LINELEN); a.or_a(); a.jp_z("main_lp")
    a.dec_a(); a.ld_mem_a(LINELEN)
    # Erase current K cursor
    a.ld_a_mem(CUR_R); a.ld_b_a(); a.ld_a_mem(CUR_C); a.ld_c_a()
    a.ld_e_n(0x38); a.ld_a_n(ord(' ')); a.call("draw_char")
    a.ld_a_mem(CUR_C); a.dec_a(); a.ld_mem_a(CUR_C)
    a.call("draw_k_cursor")
    a.jp("main_lp")

    a.label("exec_line")
    # Erase K cursor
    a.ld_a_mem(CUR_R); a.ld_b_a(); a.ld_a_mem(CUR_C); a.ld_c_a()
    a.ld_e_n(0x38); a.ld_a_n(ord(' ')); a.call("draw_char")
    a.call("newline")

    a.ld_a_mem(LINELEN); a.or_a(); a.jp_z("next_prompt")
    a.ld_a_mem(LINEBUF)
    a.cp_n(ord('H')); a.jp_z("cmd_help")
    a.cp_n(ord('C')); a.jp_z("cmd_cls")
    a.cp_n(ord('B')); a.jp_z("cmd_beep")
    a.cp_n(ord('D')); a.jp_z("cmd_demo")

    a.ld_hl_nn("str_ok"); a.call("print_line")
    a.jp("next_prompt")

    a.label("cmd_help")
    a.ld_hl_nn("str_h1"); a.call("print_line")
    a.ld_hl_nn("str_h2"); a.call("print_line")
    a.jp("next_prompt")

    a.label("cmd_cls")
    a.call("cls_white")
    a.call("draw_rainbow_banner")
    a.ld_a_n(6); a.ld_mem_a(CUR_R)
    a.jp("next_prompt")

    a.label("cmd_beep")
    a.ld_hl_nn(120); a.ld_de_nn(120); a.call("rom_beeper")
    a.ld_hl_nn(90);  a.ld_de_nn(120); a.call("rom_beeper")
    a.ld_hl_nn(70);  a.ld_de_nn(160); a.call("rom_beeper")
    a.ld_hl_nn("str_ok"); a.call("print_line")
    a.jp("next_prompt")

    a.label("cmd_demo")
    # Paint colorful ZX Spectrum rainbow attribute demo + AY-3-8912 arpeggio!
    a.ld_hl_nn(0x5800 + 12 * 32)
    a.ld_b_n(8)
    a.label("dm_r")
    a.push_bc()
    a.ld_a_n(8); a.sub_b(); a.and_n(7); a.add_a_a(); a.add_a_a(); a.add_a_a(); a.or_n(0x47)
    a.ld_c_a(); a.ld_b_n(32)
    a.label("dm_c"); a.ld_ihl_c(); a.inc_hl(); a.djnz("dm_c")
    a.pop_bc(); a.djnz("dm_r")
    # Play AY-3-8912 chord
    a.ld_d_n(7); a.ld_e_n(0x38); a.call("ay_wr")
    a.ld_d_n(0); a.ld_e_n(0xA0); a.call("ay_wr"); a.ld_d_n(1); a.ld_e_n(0x01); a.call("ay_wr")
    a.ld_d_n(8); a.ld_e_n(12);   a.call("ay_wr")
    a.ld_b_n(18)
    a.label("dm_w"); a.halt(); a.djnz("dm_w")
    a.ld_d_n(8); a.ld_e_n(0); a.call("ay_wr")
    a.jp("next_prompt")

    a.label("next_prompt")
    a.xor_a(); a.ld_mem_a(LINELEN); a.ld_mem_a(CUR_C)
    a.call("draw_prompt")
    a.jp("main_lp")

    # ---- Subroutines ----
    a.label("cls_white")
    a.ld_hl_nn(0x4000); a.ld_de_nn(0x4001); a.ld_bc_nn(6143)
    a.ld_ihl_n(0x00); a.ldir()
    a.ld_hl_nn(0x5800); a.ld_de_nn(0x5801); a.ld_bc_nn(767)
    a.ld_ihl_n(0x38); a.ldir() # White paper (7<<3), black ink (0)
    a.ret()

    a.label("draw_rainbow_banner")
    # Iconic ZX Spectrum Red / Yellow / Green / Cyan diagonal stripe header in rows 0..1!
    a.ld_b_n(0); a.ld_c_n(0); a.ld_e_n(0x47); a.ld_hl_nn("str_hdr"); a.call("print_str")
    # Color the right side of row 0 with Spectrum rainbow bars (Red, Yellow, Green, Cyan!)
    a.ld_hl_nn(0x5800 + 24); a.ld_ihl_n(0x52); a.inc_hl(); a.ld_ihl_n(0x52); a.inc_hl()
    a.ld_ihl_n(0x76); a.inc_hl(); a.ld_ihl_n(0x76); a.inc_hl()
    a.ld_ihl_n(0x64); a.inc_hl(); a.ld_ihl_n(0x64); a.inc_hl()
    a.ld_ihl_n(0x6D); a.inc_hl(); a.ld_ihl_n(0x6D)
    a.ld_b_n(2); a.ld_c_n(1); a.ld_e_n(0x38); a.ld_hl_nn("str_sub1"); a.call("print_str")
    a.ld_b_n(3); a.ld_c_n(1); a.ld_e_n(0x39); a.ld_hl_nn("str_sub2"); a.call("print_str")
    a.ld_b_n(4); a.ld_c_n(1); a.ld_e_n(0x38); a.ld_hl_nn("str_sub3"); a.call("print_str")
    # Classic bottom copyright line (row 22)
    a.ld_b_n(22); a.ld_c_n(1); a.ld_e_n(0x38); a.ld_hl_nn("str_copy"); a.call("print_str")
    a.ret()

    a.label("draw_prompt")
    a.ld_a_mem(CUR_R); a.ld_b_a(); a.ld_c_n(0); a.ld_e_n(0x38)
    a.ld_a_n(ord('>')); a.call("draw_char")
    a.ld_a_n(2); a.ld_mem_a(CUR_C)
    a.call("draw_k_cursor")
    a.ret()

    a.label("draw_k_cursor")
    # Flashing K cursor! (attr 0xB8 = FLASH + white paper + black ink)
    a.ld_a_mem(CUR_R); a.ld_b_a(); a.ld_a_mem(CUR_C); a.ld_c_a()
    a.ld_e_n(0xB8); a.ld_a_n(ord('K')); a.call("draw_char")
    a.ret()

    a.label("print_line")
    a.ld_a_mem(CUR_R); a.ld_b_a(); a.ld_c_n(1); a.ld_e_n(0x39)
    a.call("print_str")
    a.call("newline")
    a.ret()

    a.label("newline")
    a.ld_a_mem(CUR_R); a.inc_a(); a.cp_n(21); a.jr_c("nl_ok")
    a.ld_a_n(6)
    a.label("nl_ok"); a.ld_mem_a(CUR_R)
    a.ret()

    # Scan all 8 ZX Spectrum keyboard half-rows via IN A, (C) with 16-bit BC!
    a.label("scan_kbd")
    a.ld_hl_nn("kbd_map")
    a.ld_bc_nn(0xFEFE) # B = row mask (bit 0 low -> row 0), C = $FE
    a.ld_d_n(8)
    a.label("sk_row")
    a.in_a_c()
    a.cpl(); a.and_n(0x1F)
    a.jr_nz("sk_hit")
    a.ld_a_l(); a.add_a_n(5); a.ld_l_a(); a.jr_nc("sk_nc"); a.inc_h()
    a.label("sk_nc")
    a.rlc_b()
    a.dec_d(); a.jr_nz("sk_row")
    a.xor_a(); a.ld_mem_a(PREV_KEY)
    a.ret()

    a.label("sk_hit")
    a.ld_e_n(0)
    a.label("sk_bit")
    a.rrca(); a.jr_c("sk_found")
    a.inc_hl(); a.jr("sk_bit")
    a.label("sk_found")
    a.ld_a_ihl()
    a.or_a(); a.ret_z() # ignore pure Shift/Sym
    a.ld_b_a()
    a.ld_a_mem(PREV_KEY); a.cp_b(); a.ret_z() # debounce held key
    a.ld_a_b(); a.ld_mem_a(PREV_KEY); a.ld_mem_a(LAST_K)
    a.ret()

    emit_scr_addr(a)
    emit_attr_addr(a)
    emit_draw_char(a, 0x3D00)
    emit_print_str(a)
    emit_ay_wr(a)

    # Strings & Keymap
    a.label("str_hdr");  a.ds(" ZX SPECTRUM 48K        \x00")
    a.label("str_sub1"); a.ds("Z80A 3.5MHZ  ULA + BEEPER + AY\x00")
    a.label("str_sub2"); a.ds("CMDS: HELP CLS BEEP DEMO\x00")
    a.label("str_sub3"); a.ds("SEL/F12: SD, PUBLIC & NET2P\x00")
    a.label("str_copy"); a.db(0x7F); a.ds(" 1982 OPEN SPECTRUM (USPEC)\x00")
    a.label("str_ok");   a.ds("0 OK, 0:1\x00")
    a.label("str_h1");   a.ds("HELP CLS BEEP DEMO\x00")
    a.label("str_h2");   a.ds("DROP 48.ROM OR .SNA/.TAP/.SPX\x00")

    a.label("kbd_map")
    # 8 rows x 5 keys (bits 0..4 of IN A, (C))
    a.db(0x00, ord('Z'), ord('X'), ord('C'), ord('V')) # $FEFE
    a.db(ord('A'), ord('S'), ord('D'), ord('F'), ord('G')) # $FDFE
    a.db(ord('Q'), ord('W'), ord('E'), ord('R'), ord('T')) # $FBFE
    a.db(ord('1'), ord('2'), ord('3'), ord('4'), ord('5')) # $F7FE
    a.db(ord('0'), ord('9'), ord('8'), ord('7'), ord('6')) # $EFFE
    a.db(ord('P'), ord('O'), ord('I'), ord('U'), ord('Y')) # $DFFE
    a.db(0x0D, ord('L'), ord('K'), ord('J'), ord('H')) # $BFFE
    a.db(ord(' '), 0x00, ord('M'), ord('N'), ord('B')) # $7FFE

    return a.link(4096)


# =========================================================================
# 3. JETMAN.SPX (16 KiB Interface 2 Cart @ $0000-$3FFF — 1P Jetpac Arcade!)
# =========================================================================
def build_jetman(font_bytes):
    a = AsmZ80(0x0000)

    FRAMES = 0x5C00
    PX     = 0x5C02  # Player X (1..30)
    PY     = 0x5C03  # Player Y (3..20)
    PDIR   = 0x5C04  # 0=right, 1=left
    CARRY  = 0x5C05  # 1 if carrying fuel pod
    LX     = 0x5C06  # Laser X
    LY     = 0x5C07  # Laser Y
    LDIR   = 0x5C08
    LACT   = 0x5C09
    FX     = 0x5C0A  # Fuel pod X
    FY     = 0x5C0B  # Fuel pod Y
    FSTAGE = 0x5C0C  # Rocket fuel count (0..4)
    SCORE  = 0x5C0D  # 16-bit score
    LIVES  = 0x5C0F
    INVULN = 0x5C10
    RNG    = 0x5C11
    EX     = 0x5C14  # 3 aliens X (3 B)
    EY     = 0x5C17  # 3 aliens Y (3 B)
    EDX    = 0x5C1A  # 3 aliens DX (3 B)
    SFX_T  = 0x5C1E

    a.di()
    a.jp("start")

    a.org_pad(0x0038)
    a.push_af(); a.push_hl()
    a.ld_hl_mem(FRAMES); a.inc_hl(); a.ld_mem_hl(FRAMES)
    a.pop_hl(); a.pop_af()
    a.ei(); a.reti()

    a.label("start")
    a.ld_sp_nn(0x7FFE)
    a.im1()
    a.xor_a(); a.out_n_a(0xFE) # Black space border!
    a.ld_a_n(0x5D); a.ld_mem_a(RNG)
    a.call("new_game")
    a.ei()

    # Main 50 Hz loop
    a.label("main_lp")
    a.halt()
    a.call("update_ay")

    # Erase dynamic sprites (Player, Laser, Fuel, 3 Aliens)
    a.call("erase_objs")

    # Read Input: Kempston ($1F) OR Sinclair 1 ($EFFE) OR QAOP+Space!
    a.call("read_p1") # returns E: bit0=R, bit1=L, bit2=D, bit3=U, bit4=Fire
    a.ld_a_mem(FRAMES); a.and_n(1); a.jp_nz("skip_pmove")

    # Horizontal
    a.ld_a_e(); a.bit_a(0); a.jr_z("ck_l")
    a.xor_a(); a.ld_mem_a(PDIR)
    a.ld_a_mem(PX); a.cp_n(30); a.jr_nc("ck_u"); a.inc_a(); a.ld_mem_a(PX); a.jr("ck_u")
    a.label("ck_l")
    a.ld_a_e(); a.bit_a(1); a.jr_z("ck_u")
    a.ld_a_n(1); a.ld_mem_a(PDIR)
    a.ld_a_mem(PX); a.cp_n(2); a.jr_c("ck_u"); a.dec_a(); a.ld_mem_a(PX)

    # Vertical (Jetpack thrust up vs gravity down!)
    a.label("ck_u")
    a.ld_a_e(); a.bit_a(3); a.jr_z("do_grav")
    a.ld_a_mem(PY); a.cp_n(4); a.jr_c("ck_fire"); a.dec_a(); a.ld_mem_a(PY)
    # Soft thruster click
    a.ld_a_n(0x10); a.out_n_a(0xFE); a.xor_a(); a.out_n_a(0xFE)
    a.jr("ck_fire")

    a.label("do_grav")
    a.ld_a_mem(FRAMES); a.and_n(3); a.jr_nz("ck_fire")
    a.ld_a_mem(PY); a.cp_n(20); a.jr_nc("ck_fire")
    # Stand on platforms: row 8 (x 4..11), row 10 (x 20..27), row 14 (x 11..18)
    a.ld_b_a(); a.ld_a_mem(PX); a.ld_c_a()
    a.ld_a_b(); a.cp_n(7); a.jr_nz("g2")
    a.ld_a_c(); a.cp_n(4); a.jr_c("g_fall"); a.cp_n(12); a.jr_c("ck_fire")
    a.label("g2")
    a.ld_a_b(); a.cp_n(9); a.jr_nz("g3")
    a.ld_a_c(); a.cp_n(20); a.jr_c("g_fall"); a.cp_n(28); a.jr_c("ck_fire")
    a.label("g3")
    a.ld_a_b(); a.cp_n(13); a.jr_nz("g_fall")
    a.ld_a_c(); a.cp_n(11); a.jr_c("g_fall"); a.cp_n(19); a.jr_c("ck_fire")
    a.label("g_fall")
    a.ld_a_mem(PY); a.inc_a(); a.ld_mem_a(PY)

    # Fire Laser!
    a.label("ck_fire")
    a.ld_a_e(); a.bit_a(4); a.jr_z("skip_pmove")
    a.ld_a_mem(LACT); a.or_a(); a.jr_nz("skip_pmove")
    a.ld_a_n(1); a.ld_mem_a(LACT)
    a.ld_a_mem(PX); a.ld_mem_a(LX)
    a.ld_a_mem(PY); a.ld_mem_a(LY)
    a.ld_a_mem(PDIR); a.ld_mem_a(LDIR)
    a.ld_a_n(8); a.ld_mem_a(SFX_T)
    a.call("beep_laser")

    a.label("skip_pmove")

    # Update Laser
    a.ld_a_mem(LACT); a.or_a(); a.jr_z("upd_fuel")
    a.ld_a_mem(LDIR); a.or_a(); a.jr_nz("l_left")
    a.ld_a_mem(LX); a.inc_a(); a.inc_a(); a.ld_mem_a(LX); a.cp_n(30); a.jr_c("upd_fuel")
    a.xor_a(); a.ld_mem_a(LACT); a.jr("upd_fuel")
    a.label("l_left")
    a.ld_a_mem(LX); a.cp_n(3); a.jr_nc("l_lok")
    a.xor_a(); a.ld_mem_a(LACT); a.jr("upd_fuel")
    a.label("l_lok")
    a.dec_a(); a.dec_a(); a.ld_mem_a(LX)

    # Update Fuel Pod (falls slowly, pick up on touch, drop over Rocket X=15..16!)
    a.label("upd_fuel")
    a.ld_a_mem(CARRY); a.or_a(); a.jr_nz("f_carried")
    a.ld_a_mem(FRAMES); a.and_n(7); a.jr_nz("f_chk_pick")
    a.ld_a_mem(FY); a.cp_n(20); a.jr_nc("f_chk_pick"); a.inc_a(); a.ld_mem_a(FY)
    a.label("f_chk_pick")
    a.ld_a_mem(PX); a.ld_b_a(); a.ld_a_mem(FX); a.sub_b(); a.add_a_n(1); a.cp_n(3); a.jr_nc("upd_aliens")
    a.ld_a_mem(PY); a.ld_b_a(); a.ld_a_mem(FY); a.sub_b(); a.add_a_n(1); a.cp_n(3); a.jr_nc("upd_aliens")
    a.ld_a_n(1); a.ld_mem_a(CARRY)
    a.call("beep_pick")
    a.jr("upd_aliens")

    a.label("f_carried")
    a.ld_a_mem(PX); a.ld_mem_a(FX)
    a.ld_a_mem(PY); a.inc_a(); a.ld_mem_a(FY)
    # Over rocket X=14..17?
    a.ld_a_mem(PX); a.cp_n(14); a.jr_c("upd_aliens"); a.cp_n(18); a.jr_nc("upd_aliens")
    # Delivered fuel pod!
    a.xor_a(); a.ld_mem_a(CARRY)
    a.ld_a_mem(FSTAGE); a.inc_a(); a.and_n(3); a.ld_mem_a(FSTAGE)
    a.ld_hl_mem(SCORE); a.ld_de_nn(50); a.add_hl_de(); a.ld_mem_hl(SCORE)
    a.call("next_rng"); a.and_n(15); a.add_a_n(4); a.ld_mem_a(FX)
    a.ld_a_n(3); a.ld_mem_a(FY)
    a.call("beep_pick")

    # Update 3 Swooping Aliens
    a.label("upd_aliens")
    a.ld_a_mem(FRAMES); a.and_n(3); a.jp_nz("chk_hits")
    a.ld_b_n(3); a.ld_hl_nn(EX); a.ld_de_nn(EDX)
    a.label("ua_lp")
    a.ld_a_ide(); a.add_a_n(0); a.ld_c_a() # C = dx
    a.ld_a_ihl(); a.add_a_c()
    a.cp_n(2); a.jr_nc("ua_r")
    a.ld_a_n(1); a.ld_ide_a(); a.ld_a_n(2); a.jr("ua_st")
    a.label("ua_r")
    a.cp_n(30); a.jr_c("ua_st")
    a.ld_a_n(0xFF); a.ld_ide_a(); a.ld_a_n(29)
    a.label("ua_st")
    a.ld_ihl_a()
    a.inc_hl(); a.inc_de()
    a.djnz("ua_lp")

    # Check Laser vs Aliens & Player vs Aliens
    a.label("chk_hits")
    a.ld_a_mem(INVULN); a.or_a(); a.jr_z("ch_go"); a.dec_a(); a.ld_mem_a(INVULN)
    a.label("ch_go")
    a.ld_b_n(3); a.ld_hl_nn(EX); a.ld_de_nn(EY)
    a.label("ch_lp")
    a.push_bc(); a.push_hl(); a.push_de()
    # Laser hit?
    a.ld_a_mem(LACT); a.or_a(); a.jr_z("ch_pl")
    a.ld_a_mem(LY); a.ld_c_a(); a.ld_a_ide(); a.sub_c(); a.add_a_n(1); a.cp_n(3); a.jr_nc("ch_pl")
    a.ld_a_mem(LX); a.ld_c_a(); a.ld_a_ihl(); a.sub_c(); a.add_a_n(2); a.cp_n(5); a.jr_nc("ch_pl")
    # Destroy alien!
    a.xor_a(); a.ld_mem_a(LACT)
    a.call("next_rng"); a.and_n(15); a.add_a_n(4); a.ld_ide_a()
    a.ld_a_n(2); a.ld_ihl_a()
    a.ld_hl_mem(SCORE); a.ld_de_nn(25); a.add_hl_de(); a.ld_mem_hl(SCORE)
    a.call("beep_boom")
    a.jr("ch_nx")

    a.label("ch_pl")
    a.ld_a_mem(INVULN); a.or_a(); a.jr_nz("ch_nx")
    a.ld_a_mem(PY); a.ld_c_a(); a.ld_a_ide(); a.cp_c(); a.jr_nz("ch_nx")
    a.ld_a_mem(PX); a.ld_c_a(); a.ld_a_ihl(); a.sub_c(); a.add_a_n(1); a.cp_n(3); a.jr_nc("ch_nx")
    # Player hit!
    a.ld_a_n(40); a.ld_mem_a(INVULN)
    a.call("beep_boom")
    a.ld_a_mem(LIVES); a.dec_a(); a.ld_mem_a(LIVES); a.jr_nz("ch_nx")
    a.pop_de(); a.pop_hl(); a.pop_bc()
    a.call("new_game")
    a.jp("draw_all")

    a.label("ch_nx")
    a.pop_de(); a.pop_hl(); a.pop_bc()
    a.inc_hl(); a.inc_de()
    a.djnz("ch_lp")

    a.label("draw_all")
    a.call("draw_platforms")
    a.call("draw_rocket")
    a.call("draw_objs")
    a.call("draw_hud")
    a.jp("main_lp")

    # ---- Subroutines ----
    a.label("new_game")
    # Clear screen to black paper, bright white ink
    a.ld_hl_nn(0x4000); a.ld_de_nn(0x4001); a.ld_bc_nn(6143); a.ld_ihl_n(0); a.ldir()
    a.ld_hl_nn(0x5800); a.ld_de_nn(0x5801); a.ld_bc_nn(767); a.ld_ihl_n(0x47); a.ldir()
    a.ld_a_n(10); a.ld_mem_a(PX); a.ld_a_n(18); a.ld_mem_a(PY)
    a.xor_a(); a.ld_mem_a(PDIR); a.ld_mem_a(CARRY); a.ld_mem_a(LACT); a.ld_mem_a(FSTAGE)
    a.ld_hl_nn(0); a.ld_mem_hl(SCORE)
    a.ld_a_n(3); a.ld_mem_a(LIVES); a.ld_a_n(25); a.ld_mem_a(INVULN)
    a.ld_a_n(6); a.ld_mem_a(FX); a.ld_a_n(4); a.ld_mem_a(FY)
    a.ld_a_n(5); a.ld_mem_a(EX); a.ld_a_n(24); a.ld_mem_a(EX+1); a.ld_a_n(16); a.ld_mem_a(EX+2)
    a.ld_a_n(5); a.ld_mem_a(EY); a.ld_a_n(11); a.ld_mem_a(EY+1); a.ld_a_n(16); a.ld_mem_a(EY+2)
    a.ld_a_n(1); a.ld_mem_a(EDX); a.ld_a_n(0xFF); a.ld_mem_a(EDX+1); a.ld_a_n(1); a.ld_mem_a(EDX+2)
    # Init AY-3-8912 channel A bassline
    a.ld_d_n(7); a.ld_e_n(0x3E); a.call("ay_wr")
    a.ld_d_n(8); a.ld_e_n(7); a.call("ay_wr")
    a.call("draw_static_world")
    a.ret()

    a.label("draw_static_world")
    # Ground floor (row 21: Bright Yellow)
    a.ld_b_n(21); a.ld_c_n(0); a.ld_e_n(0x46); a.ld_d_n(32); a.call("draw_bar")
    a.label("draw_platforms")
    # 3 floating platforms (Bright Green!)
    a.ld_b_n(8);  a.ld_c_n(4);  a.ld_e_n(0x44); a.ld_d_n(8); a.call("draw_bar")
    a.ld_b_n(10); a.ld_c_n(20); a.ld_e_n(0x44); a.ld_d_n(8); a.call("draw_bar")
    a.ld_b_n(14); a.ld_c_n(11); a.ld_e_n(0x44); a.ld_d_n(8); a.call("draw_bar")
    a.ret()
    a.label("draw_rocket")
    # Rocket at col 15..16, rows 17..20 (Bright White + Cyan nose, turns Bright Magenta as fueled!)
    a.ld_a_mem(FSTAGE); a.or_a(); a.ld_e_n(0x47); a.jr_z("rk_c"); a.ld_e_n(0x43)
    a.label("rk_c")
    a.ld_b_n(17); a.ld_c_n(15); a.ld_hl_nn("spr_rtop"); a.call("draw_tile")
    a.ld_b_n(18); a.ld_c_n(15); a.ld_hl_nn("spr_rmid"); a.call("draw_tile")
    a.ld_b_n(19); a.ld_c_n(15); a.ld_hl_nn("spr_rmid"); a.call("draw_tile")
    a.ld_b_n(20); a.ld_c_n(15); a.ld_hl_nn("spr_rbot"); a.call("draw_tile")
    a.ld_b_n(17); a.ld_c_n(16); a.ld_hl_nn("spr_rtop"); a.call("draw_tile")
    a.ld_b_n(18); a.ld_c_n(16); a.ld_hl_nn("spr_rmid"); a.call("draw_tile")
    a.ld_b_n(19); a.ld_c_n(16); a.ld_hl_nn("spr_rmid"); a.call("draw_tile")
    a.ld_b_n(20); a.ld_c_n(16); a.ld_hl_nn("spr_rbot"); a.call("draw_tile")
    a.ret()

    a.label("draw_bar")
    a.push_de(); a.push_bc()
    a.ld_hl_nn("spr_plat"); a.call("draw_tile")
    a.pop_bc(); a.pop_de()
    a.inc_c(); a.dec_d(); a.jr_nz("draw_bar")
    a.ret()

    a.label("erase_objs")
    a.ld_e_n(0x47)
    a.ld_a_mem(PY); a.ld_b_a(); a.ld_a_mem(PX); a.ld_c_a(); a.ld_hl_nn("spr_blank"); a.call("draw_tile")
    a.ld_a_mem(FY); a.ld_b_a(); a.ld_a_mem(FX); a.ld_c_a(); a.ld_hl_nn("spr_blank"); a.call("draw_tile")
    a.ld_a_mem(LACT); a.or_a(); a.jr_z("eo_al")
    a.ld_a_mem(LY); a.ld_b_a(); a.ld_a_mem(LX); a.ld_c_a(); a.ld_hl_nn("spr_blank"); a.call("draw_tile")
    a.label("eo_al")
    a.ld_a_mem(EY);   a.ld_b_a(); a.ld_a_mem(EX);   a.ld_c_a(); a.ld_hl_nn("spr_blank"); a.call("draw_tile")
    a.ld_a_mem(EY+1); a.ld_b_a(); a.ld_a_mem(EX+1); a.ld_c_a(); a.ld_hl_nn("spr_blank"); a.call("draw_tile")
    a.ld_a_mem(EY+2); a.ld_b_a(); a.ld_a_mem(EX+2); a.ld_c_a(); a.ld_hl_nn("spr_blank"); a.call("draw_tile")
    a.ret()

    a.label("draw_objs")
    # Fuel pod (Bright Cyan!)
    a.ld_a_mem(FY); a.ld_b_a(); a.ld_a_mem(FX); a.ld_c_a()
    a.ld_e_n(0x45); a.ld_hl_nn("spr_fuel"); a.call("draw_tile")
    # 3 Aliens (Bright Red, Bright Magenta, Bright Yellow!)
    a.ld_a_mem(EY);   a.ld_b_a(); a.ld_a_mem(EX);   a.ld_c_a(); a.ld_e_n(0x42); a.ld_hl_nn("spr_alien"); a.call("draw_tile")
    a.ld_a_mem(EY+1); a.ld_b_a(); a.ld_a_mem(EX+1); a.ld_c_a(); a.ld_e_n(0x43); a.ld_hl_nn("spr_alien"); a.call("draw_tile")
    a.ld_a_mem(EY+2); a.ld_b_a(); a.ld_a_mem(EX+2); a.ld_c_a(); a.ld_e_n(0x46); a.ld_hl_nn("spr_alien"); a.call("draw_tile")
    # Laser beam (Bright White!)
    a.ld_a_mem(LACT); a.or_a(); a.jr_z("do_pl")
    a.ld_a_mem(LY); a.ld_b_a(); a.ld_a_mem(LX); a.ld_c_a()
    a.ld_e_n(0x47); a.ld_hl_nn("spr_laser"); a.call("draw_tile")
    # Player Jetpack Astronaut (Bright White!)
    a.label("do_pl")
    a.ld_a_mem(PY); a.ld_b_a(); a.ld_a_mem(PX); a.ld_c_a()
    a.ld_e_n(0x47); a.ld_hl_nn("spr_hero"); a.call("draw_tile")
    a.ret()

    a.label("draw_hud")
    a.ld_b_n(0); a.ld_c_n(0); a.ld_e_n(0x46); a.ld_hl_nn("str_hud1"); a.call("print_str")
    # Score 4 digits (decimal-ish hex/BCD) at col 4..7
    a.ld_hl_mem(SCORE)
    a.ld_b_n(0); a.ld_c_n(4); a.ld_e_n(0x47)
    a.ld_a_h(); a.srl_a(); a.srl_a(); a.srl_a(); a.srl_a(); a.call("put_hex")
    a.ld_a_h(); a.and_n(15); a.call("put_hex")
    a.ld_a_l(); a.srl_a(); a.srl_a(); a.srl_a(); a.srl_a(); a.call("put_hex")
    a.ld_a_l(); a.and_n(15); a.call("put_hex")
    # Lives digit at col 28
    a.ld_a_mem(LIVES); a.add_a_n(ord('0'))
    a.ld_b_n(0); a.ld_c_n(28); a.ld_e_n(0x45); a.call("draw_char")
    a.ret()

    a.label("put_hex")
    a.cp_n(10); a.jr_c("ph_d"); a.add_a_n(ord('A') - 10); a.jr("ph_go")
    a.label("ph_d"); a.add_a_n(ord('0'))
    a.label("ph_go")
    a.push_hl(); a.call("draw_char"); a.pop_hl(); a.inc_c(); a.ret()

    a.label("read_p1")
    # Merge Kempston ($1F: R,L,D,U,F) + Sinclair 1 ($EFFE: 0=F, 9=U, 8=D, 7=R, 6=L)
    a.in_a_n(0x1F); a.and_n(0x1F); a.ld_e_a()
    a.ld_bc_nn(0xEFFE); a.in_a_c(); a.cpl(); a.and_n(0x1F)
    a.bit_a(0); a.jr_z("rp1"); a.ld_d_a(); a.ld_a_e(); a.or_n(0x10); a.ld_e_a(); a.ld_a_d()
    a.label("rp1"); a.bit_a(1); a.jr_z("rp2"); a.ld_d_a(); a.ld_a_e(); a.or_n(0x08); a.ld_e_a(); a.ld_a_d()
    a.label("rp2"); a.bit_a(2); a.jr_z("rp3"); a.ld_d_a(); a.ld_a_e(); a.or_n(0x04); a.ld_e_a(); a.ld_a_d()
    a.label("rp3"); a.bit_a(3); a.jr_z("rp4"); a.ld_d_a(); a.ld_a_e(); a.or_n(0x01); a.ld_e_a(); a.ld_a_d()
    a.label("rp4"); a.bit_a(4); a.jr_z("rp5"); a.ld_d_a(); a.ld_a_e(); a.or_n(0x02); a.ld_e_a()
    a.label("rp5"); a.ret()

    a.label("update_ay")
    # Groovy 8-step AY-3-8912 space bassline!
    a.ld_a_mem(FRAMES); a.and_n(0x0F); a.ret_nz()
    a.ld_a_mem(FRAMES); a.srl_a(); a.srl_a(); a.srl_a(); a.srl_a(); a.and_n(7)
    a.ld_e_a(); a.ld_d_n(0); a.ld_hl_nn("bass_tbl"); a.add_hl_de()
    a.ld_e_ihl(); a.ld_d_n(0); a.call("ay_wr")
    a.ld_d_n(1); a.ld_e_n(0x02); a.call("ay_wr")
    a.ret()

    a.label("beep_laser")
    a.ld_b_n(14)
    a.label("bl_lp")
    a.ld_a_n(0x10); a.out_n_a(0xFE)
    a.ld_c_b()
    a.label("bl_w1"); a.dec_c(); a.jr_nz("bl_w1")
    a.xor_a(); a.out_n_a(0xFE)
    a.ld_c_b()
    a.label("bl_w2"); a.dec_c(); a.jr_nz("bl_w2")
    a.djnz("bl_lp"); a.ret()

    a.label("beep_pick")
    a.ld_b_n(20)
    a.label("bp_lp")
    a.ld_a_n(0x15); a.out_n_a(0xFE) # Cyan border flash + EAR!
    a.ld_c_n(35)
    a.label("bp_w1"); a.dec_c(); a.jr_nz("bp_w1")
    a.xor_a(); a.out_n_a(0xFE)
    a.ld_c_n(35)
    a.label("bp_w2"); a.dec_c(); a.jr_nz("bp_w2")
    a.djnz("bp_lp"); a.ret()

    a.label("beep_boom")
    a.ld_b_n(24)
    a.label("bb_lp")
    a.ld_a_n(0x12); a.out_n_a(0xFE) # Red border flash + EAR!
    a.ld_c_n(80)
    a.label("bb_w1"); a.dec_c(); a.jr_nz("bb_w1")
    a.xor_a(); a.out_n_a(0xFE)
    a.ld_c_n(80)
    a.label("bb_w2"); a.dec_c(); a.jr_nz("bb_w2")
    a.djnz("bb_lp"); a.ret()

    a.label("next_rng")
    a.ld_a_mem(RNG); a.ld_b_a(); a.add_a_a(); a.add_a_b(); a.add_a_n(17); a.ld_mem_a(RNG); a.ret()

    a.label("draw_tile")
    # HL = 8B sprite, B = row, C = col, E = attr
    a.push_bc(); a.push_de()
    a.ex_de_hl()
    a.call("scr_addr")
    a.ld_b_n(8)
    a.label("dt_lp")
    a.ld_a_ide(); a.ld_ihl_a(); a.inc_de(); a.inc_h(); a.djnz("dt_lp")
    a.pop_de(); a.pop_bc()
    a.push_bc(); a.call("attr_addr"); a.ld_ihl_e(); a.pop_bc(); a.ret()

    emit_scr_addr(a); emit_attr_addr(a); emit_draw_char(a, 0x3D00); emit_print_str(a); emit_ay_wr(a)

    a.label("str_hud1");  a.ds("1UP 0000  JETMAN ZX   LIVES:  \x00")
    a.label("bass_tbl");  a.db(0xB0, 0xB0, 0x80, 0x60, 0xB0, 0xB0, 0x50, 0x70)
    a.label("spr_blank"); a.db(0,0,0,0,0,0,0,0)
    a.label("spr_plat");  a.db(0xFF,0xFF,0xAA,0x55,0xFF,0x00,0x00,0x00)
    a.label("spr_hero");  a.db(0x3C,0x7E,0x3C,0xFF,0x7E,0x3C,0x66,0x66)
    a.label("spr_alien"); a.db(0x18,0x7E,0xDB,0xFF,0xFF,0x5A,0x81,0x42)
    a.label("spr_fuel");  a.db(0x3C,0x7E,0xFF,0xDB,0xDB,0xFF,0x7E,0x3C)
    a.label("spr_laser"); a.db(0x00,0x00,0x00,0xFF,0xFF,0x00,0x00,0x00)
    a.label("spr_rtop");  a.db(0x18,0x3C,0x7E,0x7E,0xFF,0xDB,0xFF,0xFF)
    a.label("spr_rmid");  a.db(0xFF,0xDB,0xDB,0xFF,0xFF,0xDB,0xDB,0xFF)
    a.label("spr_rbot");  a.db(0xFF,0xFF,0xFF,0xDB,0x99,0xC3,0xE7,0x81)

    a.org_pad(0x3D00)
    a.buf.extend(font_bytes)
    return a.link(16384)


# =========================================================================
# 4. SPEC2P.SPX (16 KiB Interface 2 Cart @ $0000-$3FFF — 2P Neon Light-Cycles!)
# =========================================================================
def build_spec2p(font_bytes):
    a = AsmZ80(0x0000)

    FRAMES = 0x5C00
    P1X    = 0x5C02; P1Y = 0x5C03; P1D = 0x5C04 # dir: 0=R, 1=L, 2=U, 3=D
    P2X    = 0x5C05; P2Y = 0x5C06; P2D = 0x5C07; P2_HUM = 0x5C08
    S1     = 0x5C09; S2  = 0x5C0A
    GRID   = 0x6000  # 32 x 24 occupancy grid (768 B: 0=empty, 1=wall/trail)

    a.di()
    a.jp("start")

    a.org_pad(0x0038)
    a.push_af(); a.push_hl()
    a.ld_hl_mem(FRAMES); a.inc_hl(); a.ld_mem_hl(FRAMES)
    a.pop_hl(); a.pop_af()
    a.ei(); a.reti()

    a.label("start")
    a.ld_sp_nn(0x7FFE)
    a.im1()
    a.ld_a_n(1); a.out_n_a(0xFE) # Blue border!
    a.xor_a(); a.ld_mem_a(S1); a.ld_mem_a(S2); a.ld_mem_a(P2_HUM)
    # Init AY-3-8912 synth
    a.ld_d_n(7); a.ld_e_n(0x3E); a.call("ay_wr")
    a.ld_d_n(8); a.ld_e_n(7); a.call("ay_wr")
    a.call("new_round")
    a.ei()

    # Main 50 Hz loop
    a.label("main_lp")
    a.halt()
    a.call("update_ay")

    # Always sample P1 (Kempston $1F | Sinclair 1 $EFFE) and P2 (Sinclair 2 $F7FE)
    a.call("read_p1") # E: R=1, L=2, D=4, U=8
    a.ld_a_e(); a.bit_a(0); a.jr_z("p1_l"); a.ld_a_mem(P1D); a.cp_n(1); a.jr_z("p1_dn"); a.xor_a(); a.ld_mem_a(P1D); a.jr("p1_dn")
    a.label("p1_l"); a.ld_a_e(); a.bit_a(1); a.jr_z("p1_u"); a.ld_a_mem(P1D); a.or_a(); a.jr_z("p1_dn"); a.ld_a_n(1); a.ld_mem_a(P1D); a.jr("p1_dn")
    a.label("p1_u"); a.ld_a_e(); a.bit_a(3); a.jr_z("p1_d"); a.ld_a_mem(P1D); a.cp_n(3); a.jr_z("p1_dn"); a.ld_a_n(2); a.ld_mem_a(P1D); a.jr("p1_dn")
    a.label("p1_d"); a.ld_a_e(); a.bit_a(2); a.jr_z("p1_dn"); a.ld_a_mem(P1D); a.cp_n(2); a.jr_z("p1_dn"); a.ld_a_n(3); a.ld_mem_a(P1D)
    a.label("p1_dn")

    a.call("read_p2") # E: R=1, L=2, D=4, U=8
    a.ld_a_e(); a.or_a(); a.jr_z("p2_chk_ai")
    a.ld_a_n(1); a.ld_mem_a(P2_HUM)
    a.ld_a_e(); a.bit_a(0); a.jr_z("p2_l"); a.ld_a_mem(P2D); a.cp_n(1); a.jr_z("p2_dn"); a.xor_a(); a.ld_mem_a(P2D); a.jr("p2_dn")
    a.label("p2_l"); a.ld_a_e(); a.bit_a(1); a.jr_z("p2_u"); a.ld_a_mem(P2D); a.or_a(); a.jr_z("p2_dn"); a.ld_a_n(1); a.ld_mem_a(P2D); a.jr("p2_dn")
    a.label("p2_u"); a.ld_a_e(); a.bit_a(3); a.jr_z("p2_d"); a.ld_a_mem(P2D); a.cp_n(3); a.jr_z("p2_dn"); a.ld_a_n(2); a.ld_mem_a(P2D); a.jr("p2_dn")
    a.label("p2_d"); a.ld_a_e(); a.bit_a(2); a.jr_z("p2_dn"); a.ld_a_mem(P2D); a.cp_n(2); a.jr_z("p2_dn"); a.ld_a_n(3); a.ld_mem_a(P2D)
    a.jr("p2_dn")

    a.label("p2_chk_ai")
    a.ld_a_mem(P2_HUM); a.or_a(); a.jr_nz("p2_dn")
    # Smart AI: look ahead 1 cell; if blocked, turn toward open neighbor!
    a.ld_a_mem(P2Y); a.ld_b_a(); a.ld_a_mem(P2X); a.ld_c_a(); a.ld_a_mem(P2D)
    a.call("step_pos"); a.call("grid_get"); a.or_a(); a.jr_z("p2_dn")
    # Try dirs 2(U), 3(D), 1(L), 0(R)
    a.ld_e_n(2); a.call("ai_try"); a.jr_z("p2_dn")
    a.ld_e_n(3); a.call("ai_try"); a.jr_z("p2_dn")
    a.ld_e_n(1); a.call("ai_try"); a.jr_z("p2_dn")
    a.ld_e_n(0); a.call("ai_try")
    a.label("p2_dn")

    # Step cycles every 4 frames (12.5 cells/sec — smooth playable arcade pace!)
    a.ld_a_mem(FRAMES); a.and_n(3); a.jp_nz("main_lp")

    # Advance P1
    a.ld_a_mem(P1Y); a.ld_b_a(); a.ld_a_mem(P1X); a.ld_c_a(); a.ld_a_mem(P1D)
    a.call("step_pos")
    a.ld_a_b(); a.ld_mem_a(P1Y); a.ld_a_c(); a.ld_mem_a(P1X)
    a.call("grid_get"); a.or_a(); a.jr_z("p1_ok")
    # P1 crashed -> P2 scores!
    a.ld_a_mem(S2); a.inc_a(); a.cp_n(10); a.jr_c("s2_ok"); a.xor_a()
    a.label("s2_ok"); a.ld_mem_a(S2)
    a.call("crash_fx")
    a.call("new_round")
    a.jp("main_lp")

    a.label("p1_ok")
    a.call("grid_set")
    a.ld_e_n(0x46); a.ld_hl_nn("spr_p1"); a.call("draw_tile") # Bright Yellow P1 trail!

    # Advance P2
    a.ld_a_mem(P2Y); a.ld_b_a(); a.ld_a_mem(P2X); a.ld_c_a(); a.ld_a_mem(P2D)
    a.call("step_pos")
    a.ld_a_b(); a.ld_mem_a(P2Y); a.ld_a_c(); a.ld_mem_a(P2X)
    a.call("grid_get"); a.or_a(); a.jr_z("p2_ok")
    # P2 crashed -> P1 scores!
    a.ld_a_mem(S1); a.inc_a(); a.cp_n(10); a.jr_c("s1_ok"); a.xor_a()
    a.label("s1_ok"); a.ld_mem_a(S1)
    a.call("crash_fx")
    a.call("new_round")
    a.jp("main_lp")

    a.label("p2_ok")
    a.call("grid_set")
    a.ld_e_n(0x43); a.ld_hl_nn("spr_p2"); a.call("draw_tile") # Bright Magenta P2 trail!

    # Subtle motor tick on Beeper
    a.ld_a_n(0x11); a.out_n_a(0xFE); a.ld_a_n(0x01); a.out_n_a(0xFE)
    a.jp("main_lp")

    # ---- Subroutines ----
    a.label("ai_try")
    # Input E = dir -> if open, sets P2D=E and returns Z=1
    a.ld_a_mem(P2Y); a.ld_b_a(); a.ld_a_mem(P2X); a.ld_c_a(); a.ld_a_e()
    a.call("step_pos"); a.call("grid_get"); a.or_a(); a.ret_nz()
    a.ld_a_e(); a.ld_mem_a(P2D); a.xor_a(); a.ret()

    a.label("step_pos")
    # Input A=dir, B=y, C=x -> Output B,C stepped
    a.or_a(); a.jr_nz("sp1"); a.inc_c(); a.ret()
    a.label("sp1"); a.cp_n(1); a.jr_nz("sp2"); a.dec_c(); a.ret()
    a.label("sp2"); a.cp_n(2); a.jr_nz("sp3"); a.dec_b(); a.ret()
    a.label("sp3"); a.inc_b(); a.ret()

    a.label("grid_addr")
    # HL = GRID + B*32 + C
    a.ld_a_b(); a.and_n(0x18); a.srl_a(); a.srl_a(); a.srl_a(); a.or_n(0x60); a.ld_h_a()
    a.ld_a_b(); a.and_n(0x07); a.rrca(); a.rrca(); a.rrca(); a.or_c(); a.ld_l_a()
    a.ret()

    a.label("grid_get")
    a.call("grid_addr"); a.ld_a_ihl(); a.ret()

    a.label("grid_set")
    a.call("grid_addr"); a.ld_ihl_n(1); a.ret()

    a.label("new_round")
    # Clear screen + grid
    a.ld_hl_nn(0x4000); a.ld_de_nn(0x4001); a.ld_bc_nn(6143); a.ld_ihl_n(0); a.ldir()
    a.ld_hl_nn(0x5800); a.ld_de_nn(0x5801); a.ld_bc_nn(767); a.ld_ihl_n(0x47); a.ldir()
    a.ld_hl_nn(GRID);   a.ld_de_nn(GRID+1); a.ld_bc_nn(767); a.ld_ihl_n(0); a.ldir()

    # Draw HUD rows 0..1
    a.ld_b_n(0); a.ld_c_n(0); a.ld_e_n(0x46); a.ld_hl_nn("str_hud"); a.call("print_str")
    a.ld_a_mem(S1); a.add_a_n(ord('0')); a.ld_b_n(0); a.ld_c_n(3);  a.ld_e_n(0x46); a.call("draw_char")
    a.ld_a_mem(S2); a.add_a_n(ord('0')); a.ld_b_n(0); a.ld_c_n(30); a.ld_e_n(0x43); a.call("draw_char")
    a.ld_b_n(1); a.ld_c_n(4); a.ld_e_n(0x45); a.ld_hl_nn("str_sub"); a.call("print_str")

    # Draw Bright Cyan arena walls (row 2, row 23, col 0, col 31) and mark in GRID
    a.ld_c_n(0)
    a.label("nr_tb")
    a.ld_b_n(2);  a.call("set_wall")
    a.ld_b_n(23); a.call("set_wall")
    a.inc_c(); a.ld_a_c(); a.cp_n(32); a.jr_nz("nr_tb")
    a.ld_b_n(2)
    a.label("nr_lr")
    a.ld_c_n(0);  a.call("set_wall")
    a.ld_c_n(31); a.call("set_wall")
    a.inc_b(); a.ld_a_b(); a.cp_n(24); a.jr_nz("nr_lr")

    # Center neon obstacle cross (rows 11..13, col 15..16)
    a.ld_b_n(11); a.ld_c_n(15); a.call("set_wall"); a.ld_c_n(16); a.call("set_wall")
    a.ld_b_n(12); a.ld_c_n(15); a.call("set_wall"); a.ld_c_n(16); a.call("set_wall")
    a.ld_b_n(13); a.ld_c_n(15); a.call("set_wall"); a.ld_c_n(16); a.call("set_wall")

    # Place P1 (top-left, moving right) & P2 (bottom-right, moving left) on staggered lanes!
    a.ld_a_n(4);  a.ld_mem_a(P1X); a.ld_a_n(8);  a.ld_mem_a(P1Y); a.xor_a(); a.ld_mem_a(P1D)
    a.ld_a_n(27); a.ld_mem_a(P2X); a.ld_a_n(16); a.ld_mem_a(P2Y); a.ld_a_n(1); a.ld_mem_a(P2D)
    a.ld_b_n(8);  a.ld_c_n(4);  a.call("grid_set"); a.ld_e_n(0x46); a.ld_hl_nn("spr_p1"); a.call("draw_tile")
    a.ld_b_n(16); a.ld_c_n(27); a.call("grid_set"); a.ld_e_n(0x43); a.ld_hl_nn("spr_p2"); a.call("draw_tile")
    a.ret()

    a.label("set_wall")
    a.push_bc(); a.call("grid_set"); a.ld_e_n(0x45); a.ld_hl_nn("spr_wall"); a.call("draw_tile"); a.pop_bc(); a.ret()

    a.label("crash_fx")
    # Authentic ZX Spectrum border-flash explosion + Beeper!
    a.ld_b_n(30)
    a.label("cf_lp")
    a.ld_a_b(); a.and_n(7); a.or_n(0x10); a.out_n_a(0xFE)
    a.ld_c_n(90)
    a.label("cf_w1"); a.dec_c(); a.jr_nz("cf_w1")
    a.ld_a_b(); a.and_n(7); a.out_n_a(0xFE)
    a.ld_c_n(90)
    a.label("cf_w2"); a.dec_c(); a.jr_nz("cf_w2")
    a.djnz("cf_lp")
    a.ld_a_n(1); a.out_n_a(0xFE)
    a.ld_b_n(15)
    a.label("cf_p"); a.halt(); a.djnz("cf_p")
    a.ret()

    a.label("read_p1")
    a.in_a_n(0x1F); a.and_n(0x0F); a.ld_e_a()
    a.ld_bc_nn(0xEFFE); a.in_a_c(); a.cpl(); a.and_n(0x1E)
    a.bit_a(1); a.jr_z("t1a"); a.ld_d_a(); a.ld_a_e(); a.or_n(8); a.ld_e_a(); a.ld_a_d()
    a.label("t1a"); a.bit_a(2); a.jr_z("t1b"); a.ld_d_a(); a.ld_a_e(); a.or_n(4); a.ld_e_a(); a.ld_a_d()
    a.label("t1b"); a.bit_a(3); a.jr_z("t1c"); a.ld_d_a(); a.ld_a_e(); a.or_n(1); a.ld_e_a(); a.ld_a_d()
    a.label("t1c"); a.bit_a(4); a.jr_z("t1d"); a.ld_d_a(); a.ld_a_e(); a.or_n(2); a.ld_e_a()
    a.label("t1d"); a.ret()

    a.label("read_p2")
    # Sinclair 2 ($F7FE): bit0=1(L), bit1=2(R), bit2=3(D), bit3=4(U)
    a.ld_bc_nn(0xF7FE); a.in_a_c(); a.cpl(); a.and_n(0x0F)
    a.ld_e_n(0)
    a.bit_a(0); a.jr_z("t2a"); a.ld_d_a(); a.ld_a_e(); a.or_n(2); a.ld_e_a(); a.ld_a_d()
    a.label("t2a"); a.bit_a(1); a.jr_z("t2b"); a.ld_d_a(); a.ld_a_e(); a.or_n(1); a.ld_e_a(); a.ld_a_d()
    a.label("t2b"); a.bit_a(2); a.jr_z("t2c"); a.ld_d_a(); a.ld_a_e(); a.or_n(4); a.ld_e_a(); a.ld_a_d()
    a.label("t2c"); a.bit_a(3); a.jr_z("t2d"); a.ld_d_a(); a.ld_a_e(); a.or_n(8); a.ld_e_a()
    a.label("t2d"); a.ret()

    a.label("update_ay")
    a.ld_a_mem(FRAMES); a.and_n(0x0F); a.ret_nz()
    a.ld_a_mem(FRAMES); a.srl_a(); a.srl_a(); a.srl_a(); a.srl_a(); a.and_n(7)
    a.ld_e_a(); a.ld_d_n(0); a.ld_hl_nn("synth_tbl"); a.add_hl_de()
    a.ld_e_ihl(); a.ld_d_n(0); a.call("ay_wr")
    a.ld_d_n(1); a.ld_e_n(0x01); a.call("ay_wr")
    a.ret()

    a.label("draw_tile")
    a.push_bc(); a.push_de(); a.ex_de_hl(); a.call("scr_addr"); a.ld_b_n(8)
    a.label("dt_lp"); a.ld_a_ide(); a.ld_ihl_a(); a.inc_de(); a.inc_h(); a.djnz("dt_lp")
    a.pop_de(); a.pop_bc(); a.push_bc(); a.call("attr_addr"); a.ld_ihl_e(); a.pop_bc(); a.ret()

    emit_scr_addr(a); emit_attr_addr(a); emit_draw_char(a, 0x3D00); emit_print_str(a); emit_ay_wr(a)

    a.label("str_hud");  a.ds("P1:0   SPECTRUM TRON       P2:0 \x00")
    a.label("str_sub");  a.ds("ZX SPECTRUM 48K  2P NET!\x00")
    a.label("synth_tbl"); a.db(0x90, 0x90, 0x60, 0x50, 0x70, 0x60, 0x80, 0xA0)
    a.label("spr_wall"); a.db(0xFF,0x81,0xBD,0xA5,0xA5,0xBD,0x81,0xFF)
    a.label("spr_p1");   a.db(0x7E,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x7E)
    a.label("spr_p2");   a.db(0x7E,0xFF,0xDB,0xFF,0xFF,0xDB,0xFF,0x7E)

    a.org_pad(0x3D00)
    a.buf.extend(font_bytes)
    return a.link(16384)


def main():
    root = pathlib.Path(__file__).resolve().parent.parent
    font = build_spec_font()
    os_rom = build_spec_os()
    jetman = build_jetman(font)
    spec2p = build_spec2p(font)

    (root / "default" / "JETMAN.SPX").write_bytes(jetman)
    (root / "default" / "SPEC2P.SPX").write_bytes(spec2p)

    lines = [
        "/* Auto-generated by tools/gen_uspec_assets.py — do not edit. */",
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
        "/* 8x8 Sinclair ZX Spectrum Font (96 glyphs 0x20..0x7F = 768 B @ $3D00-$3FFF) */",
        "static const uint8_t spec_font8[768] PROGMEM = {",
    ]
    for i in range(0, len(font), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in font[i:i+16]) + ",")
    lines.append("};")
    lines.append("")
    lines.append("/* 4 KiB Clean-Room Open ZX Spectrum 48K OS & Mini-BASIC ($0000-$0FFF) */")
    lines.append("static const uint8_t spec_os_rom[4096] PROGMEM = {")
    for i in range(0, len(os_rom), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in os_rom[i:i+16]) + ",")
    lines.append("};")
    (root / "spec_os_gen.h").write_text("\n".join(lines) + "\n")
    print(f"Generated spec_os_gen.h (font={len(font)} B, os={len(os_rom)} B), JETMAN.SPX ({len(jetman)} B), SPEC2P.SPX ({len(spec2p)} B)")


if __name__ == "__main__":
    main()
