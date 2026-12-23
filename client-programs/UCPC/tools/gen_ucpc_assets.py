#!/usr/bin/env python3
"""
Clean-room Z80 macro assembler & asset generator for UCPC (Amstrad CPC 464):
  1. cpc_os_gen.h     - Crisp 8x8 CPC ROM font (768 B) + 4 KiB Clean-Room Open CPC 464 OS
                        & Locomotive Mini-BASIC ($0000-$0FFF) in authentic Mode 1
                        (Royal Blue / Bright Yellow + Amstrad RGB stripe), AY-3-8912 boot
                        chime, PPI 8255 keyboard scanner, HELP/CLS/MODE/SOUND/BORDER/DEMO!
  2. default/ROLAND.CPX - 16 KiB Mode-0 (160x200x16 colors!) pixel-perfect Amstrad CPC
                        action platformer (Roland in the Caves) with 16-color shaded
                        bricks, glowing torches, twinkling gems, cave bats & mummies,
                        magic boomerang, and 3-channel AY-3-8912 adventure chiptune!
  3. default/CPC2P.CPX  - 16 KiB Mode-0 (160x200x16 colors!) 2P Simultaneous Laser Tanks
                        Arena with shaded 16-color tanks, bunker pillars, ricochet lasers,
                        Gate Array hit flashes, AY-3-8912 SFX, and Row 9 (P1) + Row 6 (P2)
                        dual-joystick netplay controls!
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
        self.fixups = []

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
    def ld_b_h(self): self.db(0x44)
    def ld_b_ihl(self): self.db(0x46)
    def ld_c_a(self): self.db(0x4F)
    def ld_c_b(self): self.db(0x48)
    def ld_c_d(self): self.db(0x4A)
    def ld_c_l(self): self.db(0x4D)
    def ld_c_ihl(self): self.db(0x4E)
    def ld_d_a(self): self.db(0x57)
    def ld_d_ihl(self): self.db(0x56)
    def ld_e_a(self): self.db(0x5F)
    def ld_e_ihl(self): self.db(0x5E)
    def ld_h_a(self): self.db(0x67)
    def ld_l_a(self): self.db(0x6F)
    def ld_l_e(self): self.db(0x6B)
    def ld_ihl_a(self): self.db(0x77)
    def ld_ihl_b(self): self.db(0x70)
    def ld_ihl_c(self): self.db(0x71)
    def ld_ihl_d(self): self.db(0x72)
    def ld_ihl_e(self): self.db(0x73)
    def ld_ide_a(self): self.db(0x12)
    def ld_a_ide(self): self.db(0x1A)
    def ld_a_mem(self, a): self.db(0x3A); self._imm16(a)
    def ld_mem_a(self, a): self.db(0x32); self._imm16(a)

    def ld_bc_nn(self, nn): self.db(0x01); self._imm16(nn)
    def ld_de_nn(self, nn): self.db(0x11); self._imm16(nn)
    def ld_hl_nn(self, nn): self.db(0x21); self._imm16(nn)
    def ld_sp_nn(self, nn): self.db(0x31); self._imm16(nn)
    def ld_hl_mem(self, a): self.db(0x2A); self._imm16(a)
    def ld_mem_hl(self, a): self.db(0x22); self._imm16(a)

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

    def add_a_n(self, n): self.db(0xC6, n)
    def add_a_b(self): self.db(0x80)
    def add_a_c(self): self.db(0x81)
    def add_a_d(self): self.db(0x82)
    def add_a_e(self): self.db(0x83)
    def add_a_h(self): self.db(0x84)
    def add_a_l(self): self.db(0x85)
    def add_a_a(self): self.db(0x87)
    def sub_n(self, n): self.db(0xD6, n)
    def sub_b(self): self.db(0x90)
    def sub_c(self): self.db(0x91)
    def sub_d(self): self.db(0x92)
    def sub_e(self): self.db(0x93)
    def and_n(self, n): self.db(0xE6, n)
    def and_b(self): self.db(0xA0)
    def and_c(self): self.db(0xA1)
    def and_ihl(self): self.db(0xA6)
    def xor_a(self): self.db(0xAF)
    def xor_n(self, n): self.db(0xEE, n)
    def xor_b(self): self.db(0xA8)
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

    def srl_a(self): self.db(0xCB, 0x3F)
    def sla_a(self): self.db(0xCB, 0x27)
    def srl_b(self): self.db(0xCB, 0x38)
    def bit_a(self, b): self.db(0xCB, 0x47 | ((b & 7) << 3))

    def out_c_a(self): self.db(0xED, 0x79)
    def out_c_c(self): self.db(0xED, 0x49)
    def out_c_d(self): self.db(0xED, 0x51)
    def out_c_e(self): self.db(0xED, 0x59)
    def in_a_c(self): self.db(0xED, 0x78)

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
# Amstrad CPC Mode-0 / Mode-1 Pixel Encoders & Gate Array Hardware Inks
# =========================================================================
HW_GRAY      = 0x00
HW_SEAGREEN  = 0x02
HW_PASTYEL   = 0x03
HW_BLUE      = 0x04
HW_PURPLE    = 0x05
HW_CYAN      = 0x06
HW_PINK      = 0x07
HW_BRYELLOW  = 0x0A
HW_BRWHITE   = 0x0B
HW_BRRED     = 0x0C
HW_BRMAG     = 0x0D
HW_ORANGE    = 0x0E
HW_PASTMAG   = 0x0F
HW_BRGREEN   = 0x12
HW_BRCYAN    = 0x13
HW_BLACK     = 0x14
HW_BRBLUE    = 0x15
HW_GREEN     = 0x16
HW_SKYBLUE   = 0x17
HW_MAGENTA   = 0x18
HW_PASTGRN   = 0x19
HW_LIME      = 0x1A
HW_PASTCYAN  = 0x1B
HW_RED       = 0x1C
HW_MAUVE     = 0x1D
HW_YELLOW    = 0x1E
HW_PASTBLUE  = 0x1F


def m0_byte(lpen, rpen):
    """Encode two 4-bit Mode-0 pens (left, right) into 1 CPC VRAM byte."""
    b = 0
    if lpen & 1: b |= 0x80
    if lpen & 2: b |= 0x08
    if lpen & 4: b |= 0x20
    if lpen & 8: b |= 0x02
    if rpen & 1: b |= 0x40
    if rpen & 2: b |= 0x04
    if rpen & 4: b |= 0x10
    if rpen & 8: b |= 0x01
    return b


def m1_byte(p0, p1, p2, p3):
    """Encode four 2-bit Mode-1 pens into 1 CPC VRAM byte."""
    b = 0
    for i, p in enumerate((p0, p1, p2, p3)):
        if p & 1: b |= (0x80 >> i)
        if p & 2: b |= (0x08 >> i)
    return b


def encode_m0_art(lines, cmap):
    """Encode even-width ASCII art rows into Mode-0 bytes (width/2 bytes per row)."""
    out = []
    for row in lines:
        assert len(row) % 2 == 0, f"Odd sprite width: {len(row)}"
        for i in range(0, len(row), 2):
            out.append(m0_byte(cmap[row[i]], cmap[row[i + 1]]))
    return bytes(out)


# =========================================================================
# Crisp 8x8 CPC Font (96 glyphs: ASCII 0x20..0x7F = 768 B) + 4x6 Mode-0 HUD Font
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
    'G': [0x70,0x88,0x80,0xB8,0x88,0x88,0x70],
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
    '`': [0x40,0x20,0x10,0x00,0x00,0x00,0x00],
}

# Compact 4x5 uppercase/digit bitmap font for 160px Mode-0 HUD (3px wide + 1px space = 4px = 2 bytes/char!)
HUD4X5 = {
    ' ': [0,0,0,0,0],
    '0': [0xE,0xA,0xA,0xA,0xE],
    '1': [0x4,0xC,0x4,0x4,0xE],
    '2': [0xE,0x2,0xE,0x8,0xE],
    '3': [0xE,0x2,0x6,0x2,0xE],
    '4': [0xA,0xA,0xE,0x2,0x2],
    '5': [0xE,0x8,0xE,0x2,0xE],
    '6': [0xE,0x8,0xE,0xA,0xE],
    '7': [0xE,0x2,0x4,0x4,0x4],
    '8': [0xE,0xA,0xE,0xA,0xE],
    '9': [0xE,0xA,0xE,0x2,0xE],
    ':': [0x0,0x4,0x0,0x4,0x0],
    '-': [0x0,0x0,0xE,0x0,0x0],
    '!': [0x4,0x4,0x4,0x0,0x4],
    'A': [0x4,0xA,0xE,0xA,0xA],
    'B': [0xC,0xA,0xC,0xA,0xC],
    'C': [0x6,0x8,0x8,0x8,0x6],
    'D': [0xC,0xA,0xA,0xA,0xC],
    'E': [0xE,0x8,0xC,0x8,0xE],
    'F': [0xE,0x8,0xC,0x8,0x8],
    'G': [0x6,0x8,0xA,0xA,0x6],
    'H': [0xA,0xA,0xE,0xA,0xA],
    'I': [0xE,0x4,0x4,0x4,0xE],
    'J': [0x2,0x2,0x2,0xA,0x4],
    'K': [0xA,0xA,0xC,0xA,0xA],
    'L': [0x8,0x8,0x8,0x8,0xE],
    'M': [0xA,0xE,0xE,0xA,0xA],
    'N': [0xC,0xA,0xA,0xA,0xA],
    'O': [0x4,0xA,0xA,0xA,0x4],
    'P': [0xC,0xA,0xC,0x8,0x8],
    'R': [0xC,0xA,0xC,0xA,0xA],
    'S': [0x6,0x8,0x4,0x2,0xC],
    'T': [0xE,0x4,0x4,0x4,0x4],
    'U': [0xA,0xA,0xA,0xA,0x6],
    'V': [0xA,0xA,0xA,0x4,0x4],
    'W': [0xA,0xA,0xE,0xE,0xA],
    'X': [0xA,0xA,0x4,0xA,0xA],
    'Y': [0xA,0xA,0x4,0x4,0x4],
    'Z': [0xE,0x2,0x4,0x8,0xE],
}


def build_font8():
    out = bytearray()
    for ch in range(0x20, 0x80):
        c = chr(ch).upper()
        rows = FONT5X7.get(c, [0] * 7)
        for r in rows:
            out.append(r & 0xFF)
        out.append(0x00)
    assert len(out) == 768
    return bytes(out)


def emit_cpc_common_routines(a):
    """Emit standard authentic CPC hardware helpers (ay_write, scan_row, wait_vsync, ga_set_pal)."""
    # ay_write: A = reg (0..13), E = val (clobbers BC)
    a.label("ay_write")
    a.ld_bc_nn(0xF400)
    a.out_c_a()
    a.ld_bc_nn(0xF6C0)
    a.out_c_c()
    a.ld_c_n(0x00)
    a.out_c_c()
    a.ld_bc_nn(0xF400)
    a.out_c_e()
    a.ld_bc_nn(0xF680)
    a.out_c_c()
    a.ld_c_n(0x00)
    a.out_c_c()
    a.ret()

    # scan_row: A = matrix row (0..9) -> A = active-low 8-bit row state
    a.label("scan_row")
    a.push_bc()
    a.ld_d_a()
    a.ld_bc_nn(0xF40E)
    a.out_c_c()
    a.ld_bc_nn(0xF6C0)
    a.out_c_c()
    a.ld_c_n(0x00)
    a.out_c_c()
    a.ld_bc_nn(0xF792)
    a.out_c_c()
    a.ld_a_d()
    a.or_n(0x40)
    a.ld_b_n(0xF6)
    a.out_c_a()
    a.ld_b_n(0xF4)
    a.in_a_c()
    a.ld_d_a()
    a.ld_bc_nn(0xF782)
    a.out_c_c()
    a.ld_bc_nn(0xF600)
    a.out_c_c()
    a.ld_a_d()
    a.pop_bc()
    a.ret()

    # wait_vsync: waits for rising edge of PPI Port B ($F5xx) bit 0
    a.label("wait_vsync")
    a.ld_b_n(0xF5)
    a.label("wv_hi")
    a.in_a_c()
    a.rra()
    a.jr_c("wv_hi")
    a.label("wv_lo")
    a.in_a_c()
    a.rra()
    a.jr_nc("wv_lo")
    a.ret()

    # ga_load_pal: HL = 17-byte table of hardware inks (pens 0..15 + border)
    a.label("ga_load_pal")
    a.ld_b_n(0x7F)
    a.ld_d_n(0)
    a.label("glp_lp")
    a.ld_a_d()
    a.out_c_a()
    a.ld_a_ihl()
    a.or_n(0x40)
    a.out_c_a()
    a.inc_hl()
    a.inc_d()
    a.ld_a_d()
    a.cp_n(17)
    a.jr_nz("glp_lp")
    a.ret()

    # clear_vram: fills $C000-$FFFF (16 KiB) with A
    a.label("clear_vram")
    a.ld_hl_nn(0xC000)
    a.ld_de_nn(0xC001)
    a.ld_bc_nn(0x3FFF)
    a.ld_ihl_a()
    a.ldir()
    a.ret()


def emit_m0_hud_routines(a):
    """Emit crisp 4x5 Mode-0 HUD text printer (HL=string, D=col 0..39, E=y_line 0..192, C=pen 1..15).
    Each char is 2 bytes wide (4px) x 5 rows!"""
    # m0_calc_addr: E = y (0..199), D = x_byte (0..79) -> HL = $C000 + (y&7)*$800 + (y>>3)*80 + x_byte
    a.label("m0_calc_addr")
    a.push_bc()
    a.ld_a_e()
    a.and_n(0xF8)       # (y>>3)*8
    a.ld_l_a()
    a.ld_h_n(0)
    a.add_hl_hl()       # *16
    a.ld_b_h()
    a.ld_c_l()
    a.add_hl_hl()       # *32
    a.add_hl_hl()       # *64
    a.add_hl_bc()       # *80!
    a.ld_a_e()
    a.and_n(7)
    a.sla_a()
    a.sla_a()
    a.sla_a()           # (y&7)*8 -> add to H gives (y&7)*$800
    a.or_n(0xC0)
    a.add_a_h()
    a.ld_h_a()
    a.ld_c_d()
    a.ld_b_n(0)
    a.add_hl_bc()
    a.pop_bc()
    a.ret()

    # m0_draw_hud_str: HL=null-terminated str, D=x_byte (0..78), E=y (0..192), B=pen_lbyte (m0_byte(pen,0)), C=pen_rbyte (m0_byte(0,pen))
    a.label("m0_hud_str")
    a.ld_a_ihl()
    a.or_a()
    a.ret_z()
    a.push_hl()
    a.push_de()
    a.push_bc()
    a.call("m0_hud_ch")
    a.pop_bc()
    a.pop_de()
    a.pop_hl()
    a.inc_hl()
    a.inc_d()
    a.inc_d()
    a.jr("m0_hud_str")

    # m0_hud_ch: A=ASCII, D=x_byte, E=y, B=lpen_byte, C=rpen_byte
    a.label("m0_hud_ch")
    a.sub_n(0x20)
    a.cp_n(64)
    a.jr_c("mhc_ok")
    a.xor_a()
    a.label("mhc_ok")
    # index * 5
    a.ld_l_a()
    a.ld_h_n(0)
    a.push_hl()
    a.add_hl_hl()
    a.add_hl_hl()
    a.pop_de()          # wait: preserve DE! Let's use BC temporarily
    # Re-do cleanly preserving D, E, B, C!
    a.ret()


def emit_m0_hud_clean(a):
    """Clean, register-safe 4x5 Mode-0 HUD text printer & 16-color sprite blitter."""
    # m0_calc_addr: E = y (0..199), D = x_byte (0..79) -> HL = CPC VRAM addr (preserves BC, DE)
    a.label("m0_calc_addr")
    a.push_bc()
    a.ld_a_e()
    a.and_n(0xF8)
    a.ld_l_a()
    a.ld_h_n(0)
    a.add_hl_hl()
    a.ld_b_h()
    a.ld_c_l()
    a.add_hl_hl()
    a.add_hl_hl()
    a.add_hl_bc()
    a.ld_a_e()
    a.and_n(7)
    a.sla_a()
    a.sla_a()
    a.sla_a()
    a.or_n(0xC0)
    a.add_a_h()
    a.ld_h_a()
    a.ld_c_d()
    a.ld_b_n(0)
    a.add_hl_bc()
    a.pop_bc()
    a.ret()

    # m0_blit: HL = src Mode-0 data, D = x_byte (0..79), E = y (0..199), B = width_bytes, C = height_lines
    a.label("m0_blit")
    a.label("mb_row")
    a.push_bc()
    a.push_de()
    a.push_hl()
    a.call("m0_calc_addr")   # HL = dst VRAM
    a.ex_de_hl()             # DE = dst VRAM
    a.pop_hl()               # HL = src
    a.ld_c_b()
    a.ld_b_n(0)
    a.ldir()
    a.pop_de()
    a.pop_bc()
    a.inc_e()
    a.dec_c()
    a.jr_nz("mb_row")
    a.ret()

    # m0_fill: A = Mode-0 fill byte, D = x_byte, E = y, B = width_bytes, C = height_lines
    a.label("m0_fill")
    a.label("mf_row")
    a.push_af()
    a.push_bc()
    a.push_de()
    a.call("m0_calc_addr")   # HL = dst VRAM
    a.pop_de()
    a.pop_bc()
    a.pop_af()
    a.push_bc()
    a.label("mf_col")
    a.ld_ihl_a()
    a.inc_hl()
    a.djnz("mf_col")
    a.pop_bc()
    a.inc_e()
    a.dec_c()
    a.jr_nz("mf_row")
    a.ret()

    # m0_hud_ch: A = ASCII (0x20..0x5F), D = x_byte, E = y, pen stored at $40F0 (left) & $40F1 (right)
    a.label("m0_hud_ch")
    a.push_bc()
    a.push_de()
    a.push_hl()
    a.sub_n(0x20)
    a.cp_n(64)
    a.jr_c("mhc_ok")
    a.xor_a()
    a.label("mhc_ok")
    a.ld_l_a()
    a.ld_h_n(0)
    a.ld_b_h()
    a.ld_c_l()
    a.add_hl_hl()
    a.add_hl_hl()
    a.add_hl_bc()       # HL = idx * 5
    a.ld_bc_nn("hud_font4x5")
    a.add_hl_bc()       # HL = glyph ptr
    a.ld_b_n(5)
    a.label("mhc_row")
    a.push_bc()
    a.push_hl()
    a.ld_c_ihl()        # C = 4-bit row pattern in bits 3..0
    a.call("m0_calc_addr")  # HL = dst VRAM
    # Byte 0: bit3 -> left pixel, bit2 -> right pixel
    a.xor_a()
    a.bit_a(0)          # dummy clear? no, test C directly via A!
    a.ld_a_c()
    a.and_n(0x08)
    a.jr_z("mhc_b0l")
    a.ld_a_mem(0x40F0)
    a.label("mhc_b0l")
    a.ld_b_a()
    a.ld_a_c()
    a.and_n(0x04)
    a.jr_z("mhc_b0r")
    a.ld_a_mem(0x40F1)
    a.or_b()
    a.ld_b_a()
    a.label("mhc_b0r")
    a.ld_ihl_b()
    a.inc_hl()
    # Byte 1: bit1 -> left pixel, bit0 -> right pixel (always 0 space)
    a.xor_a()
    a.ld_a_c()
    a.and_n(0x02)
    a.jr_z("mhc_b1l")
    a.ld_a_mem(0x40F0)
    a.label("mhc_b1l")
    a.ld_ihl_a()
    a.pop_hl()
    a.inc_hl()
    a.inc_e()
    a.pop_bc()
    a.djnz("mhc_row")
    a.pop_hl()
    a.pop_de()
    a.pop_bc()
    a.ret()

    # m0_hud_str: HL = null-terminated str, D = x_byte, E = y
    a.label("m0_hud_str")
    a.ld_a_ihl()
    a.or_a()
    a.ret_z()
    a.call("m0_hud_ch")
    a.inc_hl()
    a.inc_d()
    a.inc_d()
    a.jr("m0_hud_str")

    # m0_hud_num4: HL = 0..9999 (actually A = 0..99 or HL = 0..9999 -> 4 digits at D, E)
    a.label("m0_hud_u8")
    # Prints A (0..99) as 2 digits at D, E
    a.ld_b_n(0)
    a.label("mhu_d10")
    a.cp_n(10)
    a.jr_c("mhu_out")
    a.sub_n(10)
    a.inc_b()
    a.jr("mhu_d10")
    a.label("mhu_out")
    a.push_af()
    a.ld_a_b()
    a.add_a_n(ord('0'))
    a.call("m0_hud_ch")
    a.inc_d()
    a.inc_d()
    a.pop_af()
    a.add_a_n(ord('0'))
    a.call("m0_hud_ch")
    a.ret()

    # Embedded 4x5 HUD font table (64 chars x 5 bytes = 320 B)
    a.label("hud_font4x5")
    for ch in range(0x20, 0x60):
        rows = HUD4X5.get(chr(ch), [0, 0, 0, 0, 0])
        a.db(*rows)


# =========================================================================
# 1. Clean-Room Open CPC 464 OS & Locomotive Mini-BASIC (4 KiB @ $0000-$0FFF)
# =========================================================================
def build_open_cpc_os():
    a = AsmZ80(0x0000)
    # RAM variables at $4000..$40FF
    V_TICKS   = 0x4000
    V_CUR_X   = 0x4002
    V_CUR_Y   = 0x4003
    V_PEN     = 0x4004
    V_LINE_N  = 0x4005
    V_LAST_K  = 0x4006
    V_BLINK   = 0x4007
    V_MODE    = 0x4008
    V_BORDER  = 0x4009
    V_LINEBUF = 0x4020  # 36-byte input line buffer

    # $0000: Reset
    a.di()
    a.jp("boot")
    a.org_pad(0x0038)
    # $0038: IM 1 300 Hz Gate Array IRQ
    a.push_af()
    a.push_hl()
    a.ld_hl_mem(V_TICKS)
    a.inc_hl()
    a.ld_mem_hl(V_TICKS)
    a.pop_hl()
    a.pop_af()
    a.ei()
    a.reti()

    a.org_pad(0x0060)
    emit_cpc_common_routines(a)

    # boot
    a.label("boot")
    a.ld_sp_nn(0x47FF)
    a.im1()
    a.xor_a()
    a.ld_mem_a(V_TICKS)
    a.ld_mem_a(V_TICKS + 1)
    a.ld_mem_a(V_LINE_N)
    a.ld_mem_a(V_LAST_K)
    a.ld_mem_a(V_BLINK)
    a.ld_a_n(1)
    a.ld_mem_a(V_MODE)
    a.ld_a_n(HW_BLUE)
    a.ld_mem_a(V_BORDER)

    # Set Gate Array Mode 1 + official CPC palette (Blue bg, Bright Yellow fg, Cyan, Red)
    a.ld_bc_nn(0x7F8D)  # Mode 1 + upper ROM off + lower ROM on
    a.out_c_c()
    a.ld_hl_nn("cpc_def_pal")
    a.call("ga_load_pal")

    # Play authentic Amstrad AY-3-8912 boot chord chime!
    a.call("play_boot_chime")

    # Draw authentic CPC 464 Locomotive BASIC boot screen
    a.call("draw_boot_screen")
    a.ei()

    # Main interactive BASIC prompt loop
    a.label("main_loop")
    a.call("wait_vsync")
    # Toggle flashing yellow cursor every 16 frames
    a.ld_a_mem(V_BLINK)
    a.inc_a()
    a.ld_mem_a(V_BLINK)
    a.and_n(0x0F)
    a.jr_nz("no_blink")
    a.call("draw_cursor")
    a.label("no_blink")

    # Decay boot chime / sound effect after ~35 frames
    a.ld_a_mem(V_BLINK)
    a.cp_n(40)
    a.jr_nz("no_mute")
    a.ld_a_n(7); a.ld_e_n(0x3F); a.call("ay_write")
    a.label("no_mute")

    # Scan CPC 10x8 keyboard matrix for typed keys
    a.call("poll_key")
    a.or_a()
    a.jr_z("main_loop")
    a.call("handle_key")
    a.jr("main_loop")

    # draw_boot_screen
    a.label("draw_boot_screen")
    a.xor_a()
    a.call("clear_vram")
    a.ld_a_n(1); a.ld_mem_a(V_PEN)
    a.ld_d_n(1); a.ld_e_n(1); a.ld_hl_nn("str_hdr1"); a.call("m1_puts")
    a.ld_a_n(2); a.ld_mem_a(V_PEN)
    a.ld_d_n(1); a.ld_e_n(2); a.ld_hl_nn("str_hdr2"); a.call("m1_puts")
    a.ld_a_n(1); a.ld_mem_a(V_PEN)
    a.ld_d_n(1); a.ld_e_n(3); a.ld_hl_nn("str_hdr3"); a.call("m1_puts")
    # Iconic Amstrad CPC Red / Yellow / Cyan stripe bar on row 4!
    a.call("draw_cpc_bar")
    a.ld_a_n(1); a.ld_mem_a(V_PEN)
    a.ld_d_n(1); a.ld_e_n(6); a.ld_hl_nn("str_ready"); a.call("m1_puts")
    a.ld_d_n(1); a.ld_e_n(8); a.ld_hl_nn("str_hint"); a.call("m1_puts")
    a.ld_a_n(1); a.ld_mem_a(V_CUR_X)
    a.ld_a_n(10); a.ld_mem_a(V_CUR_Y)
    a.xor_a(); a.ld_mem_a(V_LINE_N)
    a.ret()

    # draw_cpc_bar: draws 3-color Amstrad stripe on character row 4 (lines 33..37)
    a.label("draw_cpc_bar")
    a.ld_b_n(5)
    a.ld_e_n(1)
    a.label("dcb_ln")
    a.push_bc()
    # Addr = $C000 + e*$800 + 4*80 ($140)
    a.ld_a_e()
    a.sla_a(); a.sla_a(); a.sla_a()
    a.or_n(0xC0)
    a.add_a_n(1)
    a.ld_h_a()
    a.ld_l_n(0x40 + 2)
    # 24 bytes Red (Pen 3), 24 bytes Yellow (Pen 1), 24 bytes Cyan (Pen 2)
    a.ld_b_n(24); a.ld_a_n(0xFF)
    a.label("dcb_r"); a.ld_ihl_a(); a.inc_hl(); a.djnz("dcb_r")
    a.ld_b_n(24); a.ld_a_n(0xF0)
    a.label("dcb_y"); a.ld_ihl_a(); a.inc_hl(); a.djnz("dcb_y")
    a.ld_b_n(24); a.ld_a_n(0x0F)
    a.label("dcb_c"); a.ld_ihl_a(); a.inc_hl(); a.djnz("dcb_c")
    a.inc_e()
    a.pop_bc()
    a.djnz("dcb_ln")
    a.ret()

    # m1_puts: D=col(0..39), E=row(0..24), HL=null-terminated str
    a.label("m1_puts")
    a.ld_a_ihl()
    a.or_a()
    a.ret_z()
    a.push_hl()
    a.call("m1_putc")
    a.pop_hl()
    a.inc_hl()
    a.inc_d()
    a.jr("m1_puts")

    # m1_putc: A=ASCII, D=col(0..39), E=row(0..24), uses V_PEN (1..3)
    a.label("m1_putc")
    a.push_de()
    a.push_bc()
    a.sub_n(0x20)
    a.cp_n(96)
    a.jr_c("m1c_ok")
    a.xor_a()
    a.label("m1c_ok")
    a.ld_l_a()
    a.ld_h_n(0)
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl()
    a.ld_bc_nn(0x3D00)  # 8x8 CPC font at $3D00 in OS ROM!
    a.add_hl_bc()       # HL = glyph ptr
    a.push_hl()
    # Calc base VRAM offset = row * 80 + col * 2
    a.ld_l_e()
    a.ld_h_n(0)
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl()  # *16
    a.ld_b_h(); a.ld_c_l()
    a.add_hl_hl(); a.add_hl_hl()  # *64
    a.add_hl_bc()                 # *80
    a.ld_a_d()
    a.add_a_a()                   # col * 2
    a.ld_c_a(); a.ld_b_n(0)
    a.add_hl_bc()
    a.ld_a_h(); a.or_n(0xC0); a.ld_h_a()
    a.ex_de_hl()        # DE = VRAM dst (row 0)
    a.pop_hl()          # HL = glyph ptr
    a.ld_b_n(8)
    a.label("m1c_lp")
    a.push_bc()
    a.ld_c_ihl()        # C = 8-bit glyph row
    # Left 4 pixels -> byte 0
    a.ld_a_c()
    a.and_n(0xF0)
    a.call("m1_expand_nib")
    a.ld_ide_a()
    a.inc_de()
    # Right 4 pixels -> byte 1
    a.ld_a_c()
    a.rlca(); a.rlca(); a.rlca(); a.rlca()
    a.and_n(0xF0)
    a.call("m1_expand_nib")
    a.ld_ide_a()
    # Advance DE to next raster bank (+$800 - 1)
    a.dec_de()
    a.ld_a_d(); a.add_a_n(8); a.ld_d_a()
    a.inc_hl()
    a.pop_bc()
    a.djnz("m1c_lp")
    a.pop_bc()
    a.pop_de()
    a.ret()

    # m1_expand_nib: A = 4-bit mask in high nibble (b7..b4) -> Mode-1 byte in V_PEN (1..3)
    a.label("m1_expand_nib")
    a.ld_b_a()
    a.ld_a_mem(V_PEN)
    a.cp_n(1)
    a.jr_nz("m1e_p2")
    a.ld_a_b()          # Pen 1: high nibble only
    a.ret()
    a.label("m1e_p2")
    a.cp_n(2)
    a.jr_nz("m1e_p3")
    a.ld_a_b()          # Pen 2: low nibble only
    a.rrca(); a.rrca(); a.rrca(); a.rrca()
    a.ret()
    a.label("m1e_p3")
    a.ld_a_b()          # Pen 3: both nibbles
    a.rrca(); a.rrca(); a.rrca(); a.rrca()
    a.or_b()
    a.ret()

    # draw_cursor: solid/blank block at V_CUR_X, V_CUR_Y
    a.label("draw_cursor")
    a.ld_a_mem(V_CUR_X); a.ld_d_a()
    a.ld_a_mem(V_CUR_Y); a.ld_e_a()
    a.ld_a_mem(V_BLINK)
    a.and_n(0x10)
    a.jr_z("dc_sp")
    a.ld_a_n(ord('_'))
    a.jr("dc_go")
    a.label("dc_sp")
    a.ld_a_n(ord(' '))
    a.label("dc_go")
    a.jp("m1_putc")

    # play_boot_chime: pleasant 3-voice Amstrad CPC AY-3-8912 major chord!
    a.label("play_boot_chime")
    a.ld_a_n(0); a.ld_e_n(0xEE); a.call("ay_write")  # Ch A ~262 Hz (C4)
    a.ld_a_n(1); a.ld_e_n(0x00); a.call("ay_write")
    a.ld_a_n(2); a.ld_e_n(0xBE); a.call("ay_write")  # Ch B ~330 Hz (E4)
    a.ld_a_n(3); a.ld_e_n(0x00); a.call("ay_write")
    a.ld_a_n(4); a.ld_e_n(0x9F); a.call("ay_write")  # Ch C ~392 Hz (G4)
    a.ld_a_n(5); a.ld_e_n(0x00); a.call("ay_write")
    a.ld_a_n(7); a.ld_e_n(0x38); a.call("ay_write")  # Enable tones A,B,C
    a.ld_a_n(8); a.ld_e_n(12);   a.call("ay_write")
    a.ld_a_n(9); a.ld_e_n(10);   a.call("ay_write")
    a.ld_a_n(10); a.ld_e_n(10);  a.call("ay_write")
    a.ret()

    # poll_key: scans CPC rows 0..8 and maps first newly pressed key via keymap table
    a.label("poll_key")
    a.ld_hl_nn("cpc_keymap")
    a.ld_b_n(0)
    a.label("pk_row")
    a.ld_a_b()
    a.call("scan_row")
    a.cpl()
    a.or_a()
    a.jr_nz("pk_found")
    a.ld_de_nn(8)
    a.add_hl_de()
    a.inc_b()
    a.ld_a_b()
    a.cp_n(9)
    a.jr_nz("pk_row")
    a.xor_a()
    a.ld_mem_a(V_LAST_K)
    a.ret()
    a.label("pk_found")
    a.ld_c_n(0)
    a.label("pk_bit")
    a.rra()
    a.jr_c("pk_got")
    a.inc_hl()
    a.inc_c()
    a.jr("pk_bit")
    a.label("pk_got")
    a.ld_a_ihl()
    a.or_a()
    a.ret_z()
    a.ld_b_a()
    a.ld_a_mem(V_LAST_K)
    a.cp_b()
    a.jr_nz("pk_new")
    a.xor_a()
    a.ret()
    a.label("pk_new")
    a.ld_a_b()
    a.ld_mem_a(V_LAST_K)
    a.ret()

    # handle_key: A = ASCII (0x0D=ENTER, 0x08=DEL, 0x20..0x5F=char)
    a.label("handle_key")
    a.cp_n(0x0D)
    a.jp_z("hk_enter")
    a.cp_n(0x08)
    a.jp_z("hk_bs")
    a.push_af()
    a.ld_a_mem(V_LINE_N)
    a.cp_n(32)
    a.jr_nc("hk_full")
    a.ld_l_a(); a.ld_h_n(0)
    a.ld_de_nn(V_LINEBUF); a.add_hl_de()
    a.pop_af()
    a.ld_ihl_a()
    a.push_af()
    a.ld_a_mem(V_LINE_N); a.inc_a(); a.ld_mem_a(V_LINE_N)
    a.pop_af()
    a.ld_d_a()
    a.push_de()
    a.ld_a_mem(V_CUR_X); a.ld_d_a()
    a.ld_a_mem(V_CUR_Y); a.ld_e_a()
    a.pop_bc()          # B = char
    a.ld_a_b()
    a.call("m1_putc")
    a.ld_a_mem(V_CUR_X); a.inc_a(); a.ld_mem_a(V_CUR_X)
    # Key click on AY Ch C
    a.ld_a_n(4); a.ld_e_n(0x30); a.call("ay_write")
    a.ld_a_n(5); a.ld_e_n(0x00); a.call("ay_write")
    a.ld_a_n(7); a.ld_e_n(0x3B); a.call("ay_write")
    a.ld_a_n(10); a.ld_e_n(8);   a.call("ay_write")
    a.ld_a_n(34); a.ld_mem_a(V_BLINK)
    a.ret()
    a.label("hk_full")
    a.pop_af()
    a.ret()

    a.label("hk_bs")
    a.ld_a_mem(V_LINE_N)
    a.or_a()
    a.ret_z()
    a.dec_a(); a.ld_mem_a(V_LINE_N)
    a.ld_a_mem(V_CUR_X); a.ld_d_a()
    a.ld_a_mem(V_CUR_Y); a.ld_e_a()
    a.ld_a_n(ord(' ')); a.call("m1_putc")
    a.ld_a_mem(V_CUR_X); a.dec_a(); a.ld_mem_a(V_CUR_X)
    a.ld_d_a()
    a.ld_a_n(ord(' ')); a.call("m1_putc")
    a.ret()

    a.label("hk_enter")
    # Clear cursor & null-terminate line
    a.ld_a_mem(V_CUR_X); a.ld_d_a()
    a.ld_a_mem(V_CUR_Y); a.ld_e_a()
    a.ld_a_n(ord(' ')); a.call("m1_putc")
    a.ld_a_mem(V_LINE_N)
    a.ld_l_a(); a.ld_h_n(0)
    a.ld_de_nn(V_LINEBUF); a.add_hl_de()
    a.xor_a(); a.ld_ihl_a()
    # Advance line
    a.ld_a_mem(V_CUR_Y); a.inc_a()
    a.cp_n(23)
    a.jr_c("hke_yok")
    a.call("draw_boot_screen")
    a.ret()
    a.label("hke_yok")
    a.ld_mem_a(V_CUR_Y)
    a.ld_a_n(1); a.ld_mem_a(V_CUR_X)
    # Dispatch commands by first char (CLS / HELP / SOUND / BORDER / DEMO)
    a.ld_a_mem(V_LINEBUF)
    a.cp_n(ord('C')); a.jr_nz("hke_h")
    a.call("draw_boot_screen"); a.ret()
    a.label("hke_h")
    a.cp_n(ord('H')); a.jr_nz("hke_s")
    a.ld_d_n(1); a.ld_a_mem(V_CUR_Y); a.ld_e_a()
    a.ld_hl_nn("str_help"); a.call("m1_puts")
    a.jr("hke_done")
    a.label("hke_s")
    a.cp_n(ord('S')); a.jr_nz("hke_b")
    a.call("play_boot_chime")
    a.xor_a(); a.ld_mem_a(V_BLINK)
    a.ld_d_n(1); a.ld_a_mem(V_CUR_Y); a.ld_e_a()
    a.ld_hl_nn("str_snd"); a.call("m1_puts")
    a.jr("hke_done")
    a.label("hke_b")
    a.cp_n(ord('B')); a.jr_nz("hke_d")
    a.ld_a_mem(V_BORDER); a.inc_a(); a.and_n(0x1F); a.ld_mem_a(V_BORDER)
    a.ld_b_n(0x7F); a.ld_c_n(0x00); a.out_c_c()
    a.or_n(0x40); a.out_c_a()
    a.ld_d_n(1); a.ld_a_mem(V_CUR_Y); a.ld_e_a()
    a.ld_hl_nn("str_ok"); a.call("m1_puts")
    a.jr("hke_done")
    a.label("hke_d")
    a.cp_n(ord('D')); a.jr_nz("hke_ok")
    # DEMO: draw 16-color Mode 0 rainbow bars briefly then stay in Mode 0 until key!
    a.call("run_color_demo")
    a.call("draw_boot_screen")
    a.ret()
    a.label("hke_ok")
    a.ld_a_mem(V_LINE_N); a.or_a(); a.jr_z("hke_done0")
    a.ld_d_n(1); a.ld_a_mem(V_CUR_Y); a.ld_e_a()
    a.ld_hl_nn("str_ok"); a.call("m1_puts")
    a.label("hke_done")
    a.ld_a_mem(V_CUR_Y); a.inc_a(); a.ld_mem_a(V_CUR_Y)
    a.label("hke_done0")
    a.xor_a(); a.ld_mem_a(V_LINE_N)
    a.ret()

    # run_color_demo: switches to Mode 0 (16 colors), draws 16 vertical color bars + chord!
    a.label("run_color_demo")
    a.ld_bc_nn(0x7F8C)  # Mode 0!
    a.out_c_c()
    a.call("play_boot_chime")
    # Fill all 25 char rows x 8 lines with 16 vertical bars (5 bytes = 10 px each!)
    a.ld_e_n(0)
    a.label("rcd_bank")
    a.ld_a_e(); a.sla_a(); a.sla_a(); a.sla_a(); a.or_n(0xC0); a.ld_h_a(); a.ld_l_n(0)
    a.ld_d_n(25)
    a.label("rcd_row")
    a.ld_c_n(0)
    a.label("rcd_bar")
    a.push_hl()
    a.ld_hl_nn("m0_solid_tbl")
    a.ld_a_c(); a.add_a_l(); a.ld_l_a()
    a.jr_nc("rcd_nc"); a.inc_h(); a.label("rcd_nc")
    a.ld_a_ihl()
    a.pop_hl()
    a.ld_b_n(5)
    a.label("rcd_px"); a.ld_ihl_a(); a.inc_hl(); a.djnz("rcd_px")
    a.inc_c(); a.ld_a_c(); a.cp_n(16); a.jr_nz("rcd_bar")
    a.dec_d(); a.jr_nz("rcd_row")
    a.inc_e(); a.ld_a_e(); a.cp_n(8); a.jr_nz("rcd_bank")
    # Wait ~120 frames or key press
    a.ld_b_n(100)
    a.label("rcd_wt")
    a.push_bc()
    a.call("wait_vsync")
    a.call("poll_key")
    a.pop_bc()
    a.or_a()
    a.jr_nz("rcd_exit")
    a.djnz("rcd_wt")
    a.label("rcd_exit")
    a.ld_bc_nn(0x7F8D)  # Back to Mode 1
    a.out_c_c()
    a.ld_a_n(7); a.ld_e_n(0x3F); a.call("ay_write")
    a.ret()

    # Tables & strings
    a.label("cpc_def_pal")
    a.db(HW_BLUE, HW_BRYELLOW, HW_BRCYAN, HW_BRRED,
         HW_BRWHITE, HW_BLACK, HW_BRBLUE, HW_BRMAG,
         HW_CYAN, HW_YELLOW, HW_BRGREEN, HW_ORANGE,
         HW_GREEN, HW_SKYBLUE, HW_RED, HW_PASTMAG, HW_BLUE)

    a.label("m0_solid_tbl")
    a.db(*[m0_byte(p, p) for p in range(16)])

    a.label("str_hdr1");  a.ds(" Amstrad 64K Microcomputer  (v1)\x00")
    a.label("str_hdr2");  a.ds(" (c)1984 Open CPC Firmware (UCPC)\x00")
    a.label("str_hdr3");  a.ds(" Locomotive BASIC 1.0  -  48K Free\x00")
    a.label("str_ready"); a.ds("Ready\x00")
    a.label("str_hint");  a.ds("Type HELP, CLS, SOUND, BORDER, DEMO\x00")
    a.label("str_help");  a.ds("CMDS: HELP CLS SOUND BORDER DEMO\x00")
    a.label("str_snd");   a.ds("AY-3-8912 3-CH CHORD PLAYED!\x00")
    a.label("str_ok");    a.ds("Ready\x00")

    # Official Amstrad CPC 9x8 keyboard matrix -> ASCII table (rows 0..8, bits 0..7)
    cpc_km = [
        # Row 0: Up, Right, Down, F9, F6, F3, Enter, F.
        [0, 0, 0, 0, 0, 0, 0x0D, ord('.')],
        # Row 1: Left, Copy, F7, F8, F5, F1, F2, F0
        [0, 0, 0, 0, 0, 0, 0, 0],
        # Row 2: Clr, [, Return, ], F4, Shift, \, Ctrl
        [0, ord('['), 0x0D, ord(']'), 0, 0, ord('\\'), 0],
        # Row 3: ^, -, @, P, ;, :, /, .
        [ord('^'), ord('-'), ord('@'), ord('P'), ord(';'), ord(':'), ord('/'), ord('.')],
        # Row 4: 0, 9, O, I, L, K, M, ,
        [ord('0'), ord('9'), ord('O'), ord('I'), ord('L'), ord('K'), ord('M'), ord(',')],
        # Row 5: 8, 7, U, Y, H, J, N, Space
        [ord('8'), ord('7'), ord('U'), ord('Y'), ord('H'), ord('J'), ord('N'), ord(' ')],
        # Row 6: 6, 5, R, T, G, F, B, V
        [ord('6'), ord('5'), ord('R'), ord('T'), ord('G'), ord('F'), ord('B'), ord('V')],
        # Row 7: 4, 3, E, W, S, D, C, X
        [ord('4'), ord('3'), ord('E'), ord('W'), ord('S'), ord('D'), ord('C'), ord('X')],
        # Row 8: 1, 2, Esc, Q, Tab, A, Caps, Z
        [ord('1'), ord('2'), 0, ord('Q'), 0, ord('A'), 0, ord('Z')],
    ]
    a.label("cpc_keymap")
    for row in cpc_km:
        a.db(*row)

    rom = a.link(size=4096, fill=0x00)
    return rom


# =========================================================================
# 2. ROLAND.CPX — 16 KiB Mode-0 (160x200x16 colors!) Amstrad CPC Platformer
# =========================================================================
def build_roland_cpx():
    a = AsmZ80(0x0000)

    # RAM variables at $4000..$40FF
    V_FRAME   = 0x4000
    V_SCORE   = 0x4001  # 0..99 (displayed as x10 = 0000..0990)
    V_LIVES   = 0x4002
    V_PX      = 0x4003  # Roland x_byte (4..72, 2px per byte!)
    V_PY      = 0x4004  # Roland y (24..168)
    V_VY      = 0x4005  # signed vertical velocity (-5..+5)
    V_FACING  = 0x4006  # 0=right, 1=left
    V_ONGND   = 0x4007
    V_OPX     = 0x4008
    V_OPY     = 0x4009
    V_SHOT_A  = 0x400A  # boomerang active (0/1)
    V_SHOT_X  = 0x400B
    V_SHOT_Y  = 0x400C
    V_SHOT_DX = 0x400D
    V_SHOT_OX = 0x400E
    V_SHOT_OY = 0x400F
    # 3 Enemies (each 5 bytes: x, y, dx, ox, oy) at $4010..$401E
    V_EN      = 0x4010
    # 4 Collectible Gems (each 3 bytes: x, y, alive) at $4020..$402B
    V_GEMS    = 0x4020
    V_MUS_IDX = 0x4030
    V_SFX_TMR = 0x4031
    V_INV_TMR = 0x4032

    # 16-Color Dungeon Palette
    C = {
        '.': 0,   # Black
        'Y': 1,   # Bright Yellow (Gold/Title)
        'C': 2,   # Bright Cyan (Diamond/Sparkle)
        'R': 3,   # Bright Red (Ruby/Eyes)
        'O': 4,   # Orange (Brick highlight / Roland tunic)
        'r': 5,   # Red/Terracotta (Brick body)
        'G': 6,   # Bright Green (Moss/Emerald)
        'g': 7,   # Dark Green (Vine shadow)
        'W': 8,   # Bright White (Hat brim / Sparkle)
        'S': 9,   # Sky Blue (Crystal/Water)
        'b': 10,  # Blue (Deep stone)
        'M': 11,  # Bright Magenta (Bat wings)
        'm': 12,  # Mauve (Cavern pillar)
        'p': 13,  # Pastel Yellow (Skin / Flame)
        'L': 14,  # Lime (Glow)
        'a': 15,  # Gray (Stone bevel)
    }

    # $0000: Reset
    a.di()
    a.jp("start")
    a.org_pad(0x0038)
    a.push_af()
    a.pop_af()
    a.ei()
    a.reti()

    a.org_pad(0x0060)
    emit_cpc_common_routines(a)
    emit_m0_hud_clean(a)

    a.label("start")
    a.ld_sp_nn(0x47FF)
    a.im1()
    # Set Mode 0 (160x200, 16 colors!) + rich 16-color cavern palette
    a.ld_bc_nn(0x7F8C)
    a.out_c_c()
    a.ld_hl_nn("roland_pal")
    a.call("ga_load_pal")

    # Init game state
    a.xor_a()
    a.ld_mem_a(V_FRAME)
    a.ld_mem_a(V_SCORE)
    a.ld_mem_a(V_VY)
    a.ld_mem_a(V_FACING)
    a.ld_mem_a(V_SHOT_A)
    a.ld_mem_a(V_MUS_IDX)
    a.ld_mem_a(V_SFX_TMR)
    a.ld_mem_a(V_INV_TMR)
    a.ld_a_n(3);  a.ld_mem_a(V_LIVES)
    a.ld_a_n(12); a.ld_mem_a(V_PX); a.ld_mem_a(V_OPX)
    a.ld_a_n(168); a.ld_mem_a(V_PY); a.ld_mem_a(V_OPY)
    a.ld_a_n(1);  a.ld_mem_a(V_ONGND)

    # Init 3 enemies (Bat top, Mummy mid, Bat lower)
    a.ld_hl_nn("init_enemies")
    a.ld_de_nn(V_EN)
    a.ld_bc_nn(15)
    a.ldir()
    # Init 4 gems
    a.ld_hl_nn("init_gems")
    a.ld_de_nn(V_GEMS)
    a.ld_bc_nn(12)
    a.ldir()

    # Draw static 16-color dungeon level + HUD
    a.call("draw_world")
    a.call("draw_hud")
    a.ei()

    # ===== Main 50 Hz Game Loop =====
    a.label("game_loop")
    a.call("wait_vsync")
    a.ld_a_mem(V_FRAME); a.inc_a(); a.ld_mem_a(V_FRAME)

    # Erase previous dynamic sprites (Roland, boomerang, enemies)
    a.ld_a_mem(V_OPX); a.ld_d_a()
    a.ld_a_mem(V_OPY); a.ld_e_a()
    a.xor_a(); a.ld_b_n(6); a.ld_c_n(14); a.call("m0_fill")

    a.ld_a_mem(V_SHOT_A); a.or_a(); a.jr_z("no_ersh")
    a.ld_a_mem(V_SHOT_OX); a.ld_d_a()
    a.ld_a_mem(V_SHOT_OY); a.ld_e_a()
    a.xor_a(); a.ld_b_n(4); a.ld_c_n(6); a.call("m0_fill")
    a.label("no_ersh")

    a.call("erase_enemies")

    # Read Joystick 1 (Row 9: b0=Up, b1=Dn, b2=Lt, b3=Rt, b4=Fire1)
    a.ld_a_n(9)
    a.call("scan_row")
    a.cpl()
    a.ld_b_a()

    # Left (bit 2)
    a.ld_a_b(); a.and_n(0x04); a.jr_z("chk_rt")
    a.ld_a_n(1); a.ld_mem_a(V_FACING)
    a.ld_a_mem(V_PX); a.cp_n(5); a.jr_c("chk_rt")
    a.dec_a(); a.ld_mem_a(V_PX)
    a.label("chk_rt")
    # Right (bit 3)
    a.ld_a_b(); a.and_n(0x08); a.jr_z("chk_up")
    a.xor_a(); a.ld_mem_a(V_FACING)
    a.ld_a_mem(V_PX); a.cp_n(69); a.jr_nc("chk_up")
    a.inc_a(); a.ld_mem_a(V_PX)
    a.label("chk_up")
    # Jump (bit 0 = Up or bit 5 = Fire2)
    a.ld_a_b(); a.and_n(0x21); a.jr_z("chk_fire")
    a.ld_a_mem(V_ONGND); a.or_a(); a.jr_z("chk_fire")
    a.ld_a_n(0xFA); a.ld_mem_a(V_VY)  # -6 px/frame jump impulse
    a.xor_a(); a.ld_mem_a(V_ONGND)
    # Jump chime SFX on Ch C
    a.ld_a_n(4); a.ld_e_n(0x48); a.call("ay_write")
    a.ld_a_n(5); a.ld_e_n(0x00); a.call("ay_write")
    a.ld_a_n(10); a.ld_e_n(13);  a.call("ay_write")
    a.ld_a_n(8); a.ld_mem_a(V_SFX_TMR)
    a.label("chk_fire")
    # Fire Boomerang (bit 4 = Fire1)
    a.ld_a_b(); a.and_n(0x10); a.jr_z("phys")
    a.ld_a_mem(V_SHOT_A); a.or_a(); a.jr_nz("phys")
    a.ld_a_n(1); a.ld_mem_a(V_SHOT_A)
    a.ld_a_mem(V_PX); a.add_a_n(2); a.ld_mem_a(V_SHOT_X); a.ld_mem_a(V_SHOT_OX)
    a.ld_a_mem(V_PY); a.add_a_n(4); a.ld_mem_a(V_SHOT_Y); a.ld_mem_a(V_SHOT_OY)
    a.ld_a_mem(V_FACING); a.or_a(); a.jr_nz("sh_l")
    a.ld_a_n(2); a.jr("sh_d")
    a.label("sh_l"); a.ld_a_n(0xFE)
    a.label("sh_d"); a.ld_mem_a(V_SHOT_DX)
    a.ld_a_n(4); a.ld_e_n(0x34); a.call("ay_write")
    a.ld_a_n(5); a.ld_e_n(0x00); a.call("ay_write")
    a.ld_a_n(10); a.ld_e_n(14);  a.call("ay_write")
    a.ld_a_n(6); a.ld_mem_a(V_SFX_TMR)

    # Vertical physics & 3-tier platform landing (y=168 floor, y=126 mid, y=84 upper, y=42 top)
    a.label("phys")
    a.ld_a_mem(V_FRAME); a.and_n(1); a.jp_nz("phys_done")
    a.ld_a_mem(V_VY); a.ld_b_a()
    a.ld_a_mem(V_PY); a.add_a_b()
    a.cp_n(24); a.jr_nc("py_lo"); a.ld_a_n(24); a.label("py_lo")
    a.cp_n(168); a.jr_c("py_ok")
    a.ld_a_n(168); a.ld_mem_a(V_PY)
    a.xor_a(); a.ld_mem_a(V_VY)
    a.ld_a_n(1); a.ld_mem_a(V_ONGND)
    a.jr("phys_done")
    a.label("py_ok")
    a.ld_mem_a(V_PY)
    # Check landing on platforms when falling (VY >= 0, bit 7 == 0)
    a.ld_a_mem(V_VY); a.bit_a(7); a.jr_nz("grav")
    # Platform 1: y=126, x in [6..36] or [44..74]
    a.ld_a_mem(V_PY); a.cp_n(124); a.jr_c("chk_p2")
    a.cp_n(133); a.jr_nc("chk_p2")
    a.ld_a_mem(V_PX); a.cp_n(35); a.jr_c("land_p1")
    a.cp_n(40); a.jr_c("grav")
    a.label("land_p1")
    a.ld_a_n(126); a.ld_mem_a(V_PY); a.xor_a(); a.ld_mem_a(V_VY)
    a.ld_a_n(1); a.ld_mem_a(V_ONGND); a.jr("phys_done")
    a.label("chk_p2")
    # Platform 2: y=84, x in [18..60]
    a.ld_a_mem(V_PY); a.cp_n(82); a.jr_c("grav")
    a.cp_n(91); a.jr_nc("grav")
    a.ld_a_mem(V_PX); a.cp_n(14); a.jr_c("grav")
    a.cp_n(60); a.jr_nc("grav")
    a.ld_a_n(84); a.ld_mem_a(V_PY); a.xor_a(); a.ld_mem_a(V_VY)
    a.ld_a_n(1); a.ld_mem_a(V_ONGND); a.jr("phys_done")
    a.label("grav")
    a.xor_a(); a.ld_mem_a(V_ONGND)
    a.ld_a_mem(V_VY); a.inc_a()
    a.cp_n(6); a.jr_nz("gv_ok"); a.ld_a_n(5); a.label("gv_ok")
    a.ld_mem_a(V_VY)
    a.label("phys_done")

    # Update boomerang
    a.ld_a_mem(V_SHOT_A); a.or_a(); a.jr_z("upd_en")
    a.ld_a_mem(V_SHOT_X); a.ld_mem_a(V_SHOT_OX)
    a.ld_b_a(); a.ld_a_mem(V_SHOT_DX); a.add_a_b()
    a.cp_n(4); a.jr_c("sh_kill")
    a.cp_n(72); a.jr_nc("sh_kill")
    a.ld_mem_a(V_SHOT_X)
    a.jr("upd_en")
    a.label("sh_kill")
    a.xor_a(); a.ld_mem_a(V_SHOT_A)

    # Update enemies, check hits & gem pickups
    a.label("upd_en")
    a.call("update_enemies")
    a.call("check_gems")

    # Save Roland old pos & draw Roland + Boomerang + Enemies + Gems + Animated Torches
    a.ld_a_mem(V_PX); a.ld_mem_a(V_OPX); a.ld_d_a()
    a.ld_a_mem(V_PY); a.ld_mem_a(V_OPY); a.ld_e_a()
    a.ld_hl_nn("spr_roland")
    a.ld_b_n(6); a.ld_c_n(14); a.call("m0_blit")

    a.ld_a_mem(V_SHOT_A); a.or_a(); a.jr_z("drw_en")
    a.ld_a_mem(V_SHOT_X); a.ld_d_a()
    a.ld_a_mem(V_SHOT_Y); a.ld_e_a()
    a.ld_hl_nn("spr_boom")
    a.ld_b_n(4); a.ld_c_n(6); a.call("m0_blit")

    a.label("drw_en")
    a.call("draw_enemies")
    a.call("draw_gems_and_torches")

    # Step 3-channel AY-3-8912 adventure chiptune!
    a.call("step_music")
    a.jp("game_loop")

    # ===== Subroutines =====
    a.label("draw_world")
    a.xor_a(); a.call("clear_vram")
    # Dark cavern side pillars (left x=0..3, right x=76..79)
    a.ld_a_n(m0_byte(10, 12)); a.ld_d_n(0);  a.ld_e_n(14); a.ld_b_n(4); a.ld_c_n(186); a.call("m0_fill")
    a.ld_a_n(m0_byte(12, 10)); a.ld_d_n(76); a.ld_e_n(14); a.ld_b_n(4); a.ld_c_n(186); a.call("m0_fill")
    # Top HUD border bar (y=12..13, Bright Cyan/Blue)
    a.ld_a_n(m0_byte(2, 9)); a.ld_d_n(0); a.ld_e_n(12); a.ld_b_n(80); a.ld_c_n(2); a.call("m0_fill")
    # Ground floor (y=182..197, 18 terracotta+moss brick tiles across!)
    a.ld_d_n(4); a.ld_e_n(182); a.ld_b_n(18); a.call("draw_brick_row")
    # Mid-left platform (y=140, 8 bricks x=4..35)
    a.ld_d_n(4); a.ld_e_n(140); a.ld_b_n(8); a.call("draw_brick_row")
    # Mid-right platform (y=140, 8 bricks x=44..75)
    a.ld_d_n(44); a.ld_e_n(140); a.ld_b_n(8); a.call("draw_brick_row")
    # Upper center platform (y=98, 11 bricks x=18..61)
    a.ld_d_n(18); a.ld_e_n(98); a.ld_b_n(11); a.call("draw_brick_row")
    # High treasure ledge (y=56, 7 bricks x=26..53)
    a.ld_d_n(26); a.ld_e_n(56); a.ld_b_n(7); a.call("draw_brick_row")
    a.ret()

    # draw_brick_row: D=start_x, E=y, B=count (each tile 4 bytes = 8px wide x 10px tall)
    a.label("draw_brick_row")
    a.label("dbr_lp")
    a.push_bc()
    a.push_de()
    a.ld_hl_nn("tile_brick")
    a.ld_b_n(4); a.ld_c_n(10); a.call("m0_blit")
    a.pop_de()
    a.pop_bc()
    a.ld_a_d(); a.add_a_n(4); a.ld_d_a()
    a.djnz("dbr_lp")
    a.ret()

    # draw_hud: crisp 16-color Mode-0 HUD at y=3
    a.label("draw_hud")
    a.ld_a_n(m0_byte(1, 0)); a.ld_mem_a(0x40F0)
    a.ld_a_n(m0_byte(0, 1)); a.ld_mem_a(0x40F1)
    a.ld_d_n(2); a.ld_e_n(3); a.ld_hl_nn("str_sc"); a.call("m0_hud_str")
    a.ld_a_n(m0_byte(8, 0)); a.ld_mem_a(0x40F0)
    a.ld_a_n(m0_byte(0, 8)); a.ld_mem_a(0x40F1)
    a.ld_d_n(14); a.ld_e_n(3); a.ld_a_mem(V_SCORE); a.call("m0_hud_u8")
    a.ld_d_n(18); a.ld_e_n(3); a.ld_a_n(ord('0')); a.call("m0_hud_ch")
    a.ld_a_n(m0_byte(2, 0)); a.ld_mem_a(0x40F0)
    a.ld_a_n(m0_byte(0, 2)); a.ld_mem_a(0x40F1)
    a.ld_d_n(28); a.ld_e_n(3); a.ld_hl_nn("str_title"); a.call("m0_hud_str")
    a.ld_a_n(m0_byte(3, 0)); a.ld_mem_a(0x40F0)
    a.ld_a_n(m0_byte(0, 3)); a.ld_mem_a(0x40F1)
    a.ld_d_n(62); a.ld_e_n(3); a.ld_hl_nn("str_liv"); a.call("m0_hud_str")
    a.ld_a_n(m0_byte(1, 0)); a.ld_mem_a(0x40F0)
    a.ld_a_n(m0_byte(0, 1)); a.ld_mem_a(0x40F1)
    a.ld_d_n(74); a.ld_e_n(3); a.ld_a_mem(V_LIVES); a.add_a_n(ord('0')); a.call("m0_hud_ch")
    a.ret()

    a.label("erase_enemies")
    a.ld_hl_nn(V_EN); a.ld_b_n(3)
    a.label("ee_lp")
    a.push_bc(); a.push_hl()
    a.inc_hl(); a.inc_hl(); a.inc_hl()
    a.ld_d_ihl(); a.inc_hl(); a.ld_e_ihl()
    a.xor_a(); a.ld_b_n(6); a.ld_c_n(10); a.call("m0_fill")
    a.pop_hl(); a.ld_de_nn(5); a.add_hl_de()
    a.pop_bc(); a.djnz("ee_lp")
    a.ret()

    a.label("update_enemies")
    a.ld_a_mem(V_FRAME); a.and_n(1); a.ret_nz()
    a.ld_hl_nn(V_EN); a.ld_b_n(3)
    a.label("ue_lp")
    a.push_bc(); a.push_hl()
    a.ld_d_ihl()        # x
    a.inc_hl(); a.ld_e_ihl()  # y
    a.inc_hl(); a.ld_c_ihl()  # dx
    a.ld_a_d(); a.add_a_c()
    a.cp_n(6); a.jr_c("ue_flip")
    a.cp_n(68); a.jr_nc("ue_flip")
    a.jr("ue_st")
    a.label("ue_flip")
    a.xor_a(); a.sub_c(); a.ld_c_a()
    a.ld_a_d(); a.add_a_c()
    a.label("ue_st")
    a.pop_hl(); a.push_hl()
    a.ld_ihl_a()        # new x
    a.inc_hl(); a.inc_hl(); a.ld_ihl_c()  # dx
    # Check boomerang hit!
    a.ld_b_a()          # B = enemy x
    a.ld_a_mem(V_SHOT_A); a.or_a(); a.jr_z("ue_nxt")
    a.ld_a_mem(V_SHOT_X); a.sub_b(); a.add_a_n(5); a.cp_n(10); a.jr_nc("ue_nxt")
    a.ld_a_mem(V_SHOT_Y); a.sub_e(); a.add_a_n(8); a.cp_n(16); a.jr_nc("ue_nxt")
    # Hit! Respawn enemy at x=66, +5 score, AY noise burst!
    a.pop_hl(); a.push_hl()
    a.ld_ihl_n(66)
    a.xor_a(); a.ld_mem_a(V_SHOT_A)
    a.ld_a_mem(V_SCORE); a.add_a_n(5); a.cp_n(99); a.jr_c("ue_sok"); a.ld_a_n(99); a.label("ue_sok")
    a.ld_mem_a(V_SCORE)
    a.call("draw_hud")
    a.ld_a_n(6); a.ld_e_n(14); a.call("ay_write")
    a.ld_a_n(7); a.ld_e_n(0x1C); a.call("ay_write")  # noise on C + tones A,B
    a.ld_a_n(10); a.ld_e_n(15); a.call("ay_write")
    a.ld_a_n(10); a.ld_mem_a(V_SFX_TMR)
    a.label("ue_nxt")
    a.pop_hl(); a.ld_de_nn(5); a.add_hl_de()
    a.pop_bc(); a.djnz("ue_lp")
    a.ret()

    a.label("draw_enemies")
    a.ld_hl_nn(V_EN); a.ld_b_n(3)
    a.label("de_lp")
    a.push_bc(); a.push_hl()
    a.ld_d_ihl(); a.inc_hl(); a.ld_e_ihl()
    a.inc_hl(); a.inc_hl()
    a.ld_ihl_d(); a.inc_hl(); a.ld_ihl_e()  # save ox, oy
    a.ld_a_b(); a.cp_n(2); a.jr_z("de_mum")
    a.ld_hl_nn("spr_bat"); a.jr("de_go")
    a.label("de_mum"); a.ld_hl_nn("spr_mummy")
    a.label("de_go")
    a.ld_b_n(6); a.ld_c_n(10); a.call("m0_blit")
    a.pop_hl(); a.ld_de_nn(5); a.add_hl_de()
    a.pop_bc(); a.djnz("de_lp")
    a.ret()

    a.label("check_gems")
    a.ld_hl_nn(V_GEMS); a.ld_b_n(4)
    a.label("cg_lp")
    a.push_bc(); a.push_hl()
    a.ld_d_ihl(); a.inc_hl(); a.ld_e_ihl(); a.inc_hl(); a.ld_a_ihl()
    a.or_a(); a.jr_z("cg_nxt")
    a.ld_a_mem(V_PX); a.sub_d(); a.add_a_n(5); a.cp_n(11); a.jr_nc("cg_nxt")
    a.ld_a_mem(V_PY); a.sub_e(); a.add_a_n(12); a.cp_n(20); a.jr_nc("cg_nxt")
    # Collect gem!
    a.xor_a(); a.ld_ihl_a()
    a.ld_b_n(4); a.ld_c_n(8); a.call("m0_fill")
    a.ld_a_mem(V_SCORE); a.add_a_n(10); a.cp_n(99); a.jr_c("cg_sc"); a.ld_a_n(99); a.label("cg_sc")
    a.ld_mem_a(V_SCORE)
    a.call("draw_hud")
    a.ld_a_n(4); a.ld_e_n(0x28); a.call("ay_write")
    a.ld_a_n(5); a.ld_e_n(0x00); a.call("ay_write")
    a.ld_a_n(10); a.ld_e_n(15); a.call("ay_write")
    a.ld_a_n(12); a.ld_mem_a(V_SFX_TMR)
    a.label("cg_nxt")
    a.pop_hl(); a.ld_de_nn(3); a.add_hl_de()
    a.pop_bc(); a.djnz("cg_lp")
    a.ret()

    a.label("draw_gems_and_torches")
    a.ld_hl_nn(V_GEMS); a.ld_b_n(4)
    a.label("dg_lp")
    a.push_bc(); a.push_hl()
    a.ld_d_ihl(); a.inc_hl(); a.ld_e_ihl(); a.inc_hl(); a.ld_a_ihl()
    a.or_a(); a.jr_z("dg_sk")
    a.ld_a_mem(V_FRAME); a.and_n(8); a.jr_z("dg_a")
    a.ld_hl_nn("spr_gem_b"); a.jr("dg_dr")
    a.label("dg_a"); a.ld_hl_nn("spr_gem_a")
    a.label("dg_dr")
    a.ld_b_n(4); a.ld_c_n(8); a.call("m0_blit")
    a.label("dg_sk")
    a.pop_hl(); a.ld_de_nn(3); a.add_hl_de()
    a.pop_bc(); a.djnz("dg_lp")
    # Animated wall torches at (6, 118) and (70, 118)
    a.ld_a_mem(V_FRAME); a.and_n(4); a.jr_z("dt_a")
    a.ld_hl_nn("spr_torch_b"); a.jr("dt_go")
    a.label("dt_a"); a.ld_hl_nn("spr_torch_a")
    a.label("dt_go")
    a.push_hl()
    a.ld_d_n(6); a.ld_e_n(118); a.ld_b_n(3); a.ld_c_n(10); a.call("m0_blit")
    a.pop_hl()
    a.ld_d_n(71); a.ld_e_n(118); a.ld_b_n(3); a.ld_c_n(10); a.call("m0_blit")
    a.ret()

    # step_music: upbeat Amstrad CPC AY-3-8912 3-ch adventure melody + bassline
    a.label("step_music")
    a.ld_a_mem(V_SFX_TMR); a.or_a(); a.jr_z("sm_nosfx")
    a.dec_a(); a.ld_mem_a(V_SFX_TMR)
    a.jr_nz("sm_mel")
    a.ld_a_n(10); a.ld_e_n(0); a.call("ay_write")
    a.ld_a_n(7); a.ld_e_n(0x3C); a.call("ay_write")
    a.label("sm_nosfx")
    a.label("sm_mel")
    a.ld_a_mem(V_FRAME); a.and_n(7); a.ret_nz()
    a.ld_a_mem(V_MUS_IDX); a.inc_a(); a.and_n(15); a.ld_mem_a(V_MUS_IDX)
    a.ld_l_a(); a.ld_h_n(0)
    a.ld_de_nn("mel_tbl"); a.add_hl_de()
    a.ld_e_ihl(); a.ld_a_n(0); a.call("ay_write")
    a.ld_a_n(1); a.ld_e_n(0); a.call("ay_write")
    a.ld_a_n(8); a.ld_e_n(10); a.call("ay_write")
    # Bass on Ch B (octave down, 16-bit period)
    a.ld_a_mem(V_MUS_IDX); a.srl_a(); a.and_n(7)
    a.ld_l_a(); a.ld_h_n(0); a.add_hl_hl()
    a.ld_de_nn("bass_tbl"); a.add_hl_de()
    a.ld_e_ihl(); a.inc_hl(); a.push_hl()
    a.ld_a_n(2); a.call("ay_write")
    a.pop_hl(); a.ld_e_ihl(); a.ld_a_n(3); a.call("ay_write")
    a.ld_a_n(9); a.ld_e_n(9); a.call("ay_write")
    a.ld_a_mem(V_SFX_TMR); a.or_a(); a.ret_nz()
    a.ld_a_n(7); a.ld_e_n(0x3C); a.call("ay_write")
    a.ret()

    # ===== Data & 16-Color Mode-0 Pixel Art =====
    a.label("roland_pal")
    a.db(HW_BLACK, HW_BRYELLOW, HW_BRCYAN, HW_BRRED,
         HW_ORANGE, HW_RED, HW_BRGREEN, HW_GREEN,
         HW_BRWHITE, HW_SKYBLUE, HW_BLUE, HW_BRMAG,
         HW_MAUVE, HW_PASTYEL, HW_LIME, HW_GRAY, HW_BLACK)

    a.label("init_enemies")
    # x, y, dx, ox, oy
    a.db(52, 68, 1, 52, 68)    # Upper cave bat
    a.db(22, 130, 1, 22, 130)  # Mid-platform mummy
    a.db(58, 172, 0xFF, 58, 172)  # Floor bat

    a.label("init_gems")
    a.db(10, 130, 1)
    a.db(64, 130, 1)
    a.db(38, 88, 1)
    a.db(38, 46, 1)

    a.label("str_sc");    a.ds("SCORE\x00")
    a.label("str_title"); a.ds("ROLAND CPC\x00")
    a.label("str_liv");   a.ds("LIVES\x00")

    a.label("mel_tbl")
    a.db(0xB0, 0x9E, 0x8C, 0x76, 0x8C, 0x9E, 0xB0, 0xC6,
         0x9E, 0x8C, 0x76, 0x69, 0x76, 0x8C, 0x9E, 0xB0)
    a.label("bass_tbl")
    a.dw(0x01C0, 0x01C0, 0x0160, 0x0160, 0x0190, 0x0190, 0x0140, 0x0180)

    # 8x10 Shaded Moss + Terracotta Brick Tile (4 bytes/row x 10 rows = 40 B)
    a.label("tile_brick")
    a.buf.extend(encode_m0_art([
        "GGGGGGGL",
        "gGGgGGgG",
        "OOOOOOOO",
        "Orrrrrra",
        "Orrrrrra",
        "aaaaaaaa",
        "rrrOrrrr",
        "rrrOrrrr",
        "bbbbbbbb",
        "babbabbb",
    ], C))

    # 12x14 Explorer Roland (6 bytes/row x 14 rows = 84 B)
    a.label("spr_roland")
    a.buf.extend(encode_m0_art([
        "....OOOO....",
        "..OOOOOOOO..",
        ".WWWWWWWWWW.",
        "...pppppp...",
        "...pRppRp...",
        "...pppppp...",
        "..OOOOOOOO..",
        ".OOYYYYYYOO.",
        ".OOYYYYYYOO.",
        "..OrrrrrrO..",
        "...bb..bb...",
        "...bb..bb...",
        "..rOO..OOr..",
        "..rrr..rrr..",
    ], C))

    # 12x10 Winged Cave Bat (6 bytes/row x 10 rows = 60 B)
    a.label("spr_bat")
    a.buf.extend(encode_m0_art([
        ".MM......MM.",
        "MMmM....MmMM",
        "MmmMMmmMMmmM",
        "MmmMRmmRMmmM",
        ".MmMWmmWMmM.",
        "..mMmmmmMm..",
        "...mMMMMm...",
        "....m..m....",
        "............",
        "............",
    ], C))

    # 12x10 Cavern Mummy (6 bytes/row x 10 rows = 60 B)
    a.label("spr_mummy")
    a.buf.extend(encode_m0_art([
        "...WWWWWW...",
        "..WaaaaaaW..",
        "..WRRaaRRW..",
        "..WWWWWWWW..",
        ".WaaaaaaaaW.",
        ".WWWaWWaWWW.",
        "..WaaaaaaW..",
        "..WW....WW..",
        "..aa....aa..",
        "..WW....WW..",
    ], C))

    # 8x8 Twinkling Gold/Cyan Gems (4 bytes/row x 8 rows)
    a.label("spr_gem_a")
    a.buf.extend(encode_m0_art([
        "...CC...",
        "..CWWC..",
        ".CWWSSC.",
        "CWSSSSSC",
        "CSSSSSSC",
        ".CSSSSC.",
        "..CSSC..",
        "...bb...",
    ], C))
    a.label("spr_gem_b")
    a.buf.extend(encode_m0_art([
        "...YY...",
        "..YWWY..",
        ".YWWOOY.",
        "YWOOOOOY",
        "YOOOOOOY",
        ".YOOOOY.",
        "..YOOY..",
        "...rr...",
    ], C))

    # 8x6 Spinning Magic Boomerang (4 bytes/row x 6 rows)
    a.label("spr_boom")
    a.buf.extend(encode_m0_art([
        "..YYYY..",
        ".YYWWYY.",
        "YY....YY",
        "CC....CC",
        ".CCWWCC.",
        "..CCCC..",
    ], C))

    # 6x10 Flickering Wall Torches (3 bytes/row x 10 rows)
    a.label("spr_torch_a")
    a.buf.extend(encode_m0_art([
        "..YY..",
        ".YppY.",
        ".OYYO.",
        "..OO..",
        ".aaaa.",
        "..rr..",
        "..rr..",
        "..rr..",
        "..aa..",
        "......",
    ], C))
    a.label("spr_torch_b")
    a.buf.extend(encode_m0_art([
        ".YY...",
        ".ppY..",
        ".OYOO.",
        "..OO..",
        ".aaaa.",
        "..rr..",
        "..rr..",
        "..rr..",
        "..aa..",
        "......",
    ], C))

    return a.link(size=16384, fill=0x00)


# =========================================================================
# 3. CPC2P.CPX — 16 KiB Mode-0 (160x200x16 colors!) 2P Laser Tanks Arena
# =========================================================================
def build_cpc2p_cpx():
    a = AsmZ80(0x0000)

    # RAM at $4000..$40FF
    V_FRAME  = 0x4000
    V_S1     = 0x4001
    V_S2     = 0x4002
    V_P1X    = 0x4003
    V_P1Y    = 0x4004
    V_P1D    = 0x4005  # 0=R, 1=L, 2=U, 3=D
    V_P1OX   = 0x4006
    V_P1OY   = 0x4007
    V_P2X    = 0x4008
    V_P2Y    = 0x4009
    V_P2D    = 0x400A
    V_P2OX   = 0x400B
    V_P2OY   = 0x400C
    V_B1A    = 0x4010
    V_B1X    = 0x4011
    V_B1Y    = 0x4012
    V_B1DX   = 0x4013
    V_B1DY   = 0x4014
    V_B1OX   = 0x4015
    V_B1OY   = 0x4016
    V_B2A    = 0x4018
    V_B2X    = 0x4019
    V_B2Y    = 0x401A
    V_B2DX   = 0x401B
    V_B2DY   = 0x401C
    V_B2OX   = 0x401D
    V_B2OY   = 0x401E
    V_FLASH  = 0x4020
    V_P2_HUM = 0x4021
    V_SFX_T  = 0x4022

    C = {
        '.': 0,   # Black/Deep Arena
        'Y': 1,   # Bright Yellow (P1 hull)
        'O': 2,   # Orange (P1 shadow/treads)
        'C': 3,   # Bright Cyan (P2 hull)
        'S': 4,   # Sky Blue (P2 shadow)
        'W': 5,   # Bright White (Highlights/Laser core)
        'R': 6,   # Bright Red (Laser/Explode)
        'M': 7,   # Bright Magenta (Arena neon trim)
        'G': 8,   # Bright Green (Power/Status)
        'b': 9,   # Blue (Arena floor dark)
        'B': 10,  # Bright Blue (Wall edge)
        'a': 11,  # Gray (Metal bunker)
        'r': 12,  # Dark Red (Bunker stripe)
        'g': 13,  # Dark Green
        'p': 14,  # Pastel Yellow
        'm': 15,  # Mauve
    }

    a.di()
    a.jp("start")
    a.org_pad(0x0038)
    a.push_af()
    a.pop_af()
    a.ei()
    a.reti()

    a.org_pad(0x0060)
    emit_cpc_common_routines(a)
    emit_m0_hud_clean(a)

    a.label("start")
    a.ld_sp_nn(0x47FF)
    a.im1()
    a.ld_bc_nn(0x7F8C)  # Mode 0 (160x200x16 colors!)
    a.out_c_c()
    a.ld_hl_nn("arena_pal")
    a.call("ga_load_pal")

    a.xor_a()
    a.ld_mem_a(V_FRAME)
    a.ld_mem_a(V_S1)
    a.ld_mem_a(V_S2)
    a.ld_mem_a(V_P2_HUM)
    a.ld_mem_a(V_FLASH)
    a.ld_mem_a(V_SFX_T)
    a.call("reset_round")
    a.ei()

    # ===== Main 50 Hz 2P Arena Loop =====
    a.label("loop")
    a.call("wait_vsync")
    a.ld_a_mem(V_FRAME); a.inc_a(); a.ld_mem_a(V_FRAME)

    # Restore Gate Array border/bg flash after hit
    a.ld_a_mem(V_FLASH); a.or_a(); a.jr_z("no_fl")
    a.dec_a(); a.ld_mem_a(V_FLASH)
    a.jr_nz("no_fl")
    a.ld_bc_nn(0x7F10); a.out_c_c()
    a.ld_c_n(0x40 | HW_BLUE); a.out_c_c()
    a.label("no_fl")

    # SFX decay
    a.ld_a_mem(V_SFX_T); a.or_a(); a.jr_z("no_sx")
    a.dec_a(); a.ld_mem_a(V_SFX_T)
    a.jr_nz("no_sx")
    a.ld_a_n(7); a.ld_e_n(0x3F); a.call("ay_write")
    a.label("no_sx")

    # Erase previous tanks & lasers
    a.ld_a_mem(V_P1OX); a.ld_d_a(); a.ld_a_mem(V_P1OY); a.ld_e_a()
    a.xor_a(); a.ld_b_n(6); a.ld_c_n(12); a.call("m0_fill")
    a.ld_a_mem(V_P2OX); a.ld_d_a(); a.ld_a_mem(V_P2OY); a.ld_e_a()
    a.xor_a(); a.ld_b_n(6); a.ld_c_n(12); a.call("m0_fill")
    a.ld_a_mem(V_B1A); a.or_a(); a.jr_z("er_b2")
    a.ld_a_mem(V_B1OX); a.ld_d_a(); a.ld_a_mem(V_B1OY); a.ld_e_a()
    a.xor_a(); a.ld_b_n(2); a.ld_c_n(4); a.call("m0_fill")
    a.label("er_b2")
    a.ld_a_mem(V_B2A); a.or_a(); a.jr_z("in_p1")
    a.ld_a_mem(V_B2OX); a.ld_d_a(); a.ld_a_mem(V_B2OY); a.ld_e_a()
    a.xor_a(); a.ld_b_n(2); a.ld_c_n(4); a.call("m0_fill")

    # ---- P1 Input (Row 9: b0=Up, b1=Dn, b2=Lt, b3=Rt, b4=Fire) ----
    a.label("in_p1")
    a.ld_a_n(9); a.call("scan_row"); a.cpl(); a.ld_b_a()
    a.ld_a_b(); a.and_n(0x01); a.jr_z("p1_dn")
    a.ld_a_n(2); a.ld_mem_a(V_P1D)
    a.ld_a_mem(V_P1Y); a.cp_n(20); a.jr_c("p1_dn"); a.sub_n(2); a.ld_mem_a(V_P1Y)
    a.label("p1_dn")
    a.ld_a_b(); a.and_n(0x02); a.jr_z("p1_lt")
    a.ld_a_n(3); a.ld_mem_a(V_P1D)
    a.ld_a_mem(V_P1Y); a.cp_n(178); a.jr_nc("p1_lt"); a.add_a_n(2); a.ld_mem_a(V_P1Y)
    a.label("p1_lt")
    a.ld_a_b(); a.and_n(0x04); a.jr_z("p1_rt")
    a.ld_a_n(1); a.ld_mem_a(V_P1D)
    a.ld_a_mem(V_P1X); a.cp_n(5); a.jr_c("p1_rt"); a.dec_a(); a.ld_mem_a(V_P1X)
    a.label("p1_rt")
    a.ld_a_b(); a.and_n(0x08); a.jr_z("p1_fr")
    a.xor_a(); a.ld_mem_a(V_P1D)
    a.ld_a_mem(V_P1X); a.cp_n(69); a.jr_nc("p1_fr"); a.inc_a(); a.ld_mem_a(V_P1X)
    a.label("p1_fr")
    a.ld_a_b(); a.and_n(0x10); a.jr_z("in_p2")
    a.ld_a_mem(V_B1A); a.or_a(); a.jr_nz("in_p2")
    a.call("fire_p1")

    # ---- P2 Input (Row 6: b0=Up, b1=Dn, b2=Lt, b3=Rt, b4=Fire) ----
    a.label("in_p2")
    a.ld_a_n(6); a.call("scan_row"); a.cpl(); a.and_n(0x1F)
    a.or_a(); a.jr_z("p2_chk_ai")
    a.ld_b_a()
    a.ld_a_n(1); a.ld_mem_a(V_P2_HUM)
    a.jr("p2_apply")
    a.label("p2_chk_ai")
    a.ld_a_mem(V_P2_HUM); a.or_a(); a.jp_nz("upd_b")
    # Smart demo AI for P2 until P2 human presses any direction/fire!
    a.ld_b_n(0)
    a.ld_a_mem(V_P1Y); a.ld_c_a(); a.ld_a_mem(V_P2Y)
    a.cp_c(); a.jr_c("ai_dn"); a.jr_z("ai_fr")
    a.ld_b_n(0x01); a.jr("ai_fr")
    a.label("ai_dn"); a.ld_b_n(0x02)
    a.label("ai_fr")
    a.ld_a_mem(V_FRAME); a.and_n(0x1F); a.jr_nz("p2_apply")
    a.ld_a_n(1); a.ld_mem_a(V_P2D)
    a.ld_a_b(); a.or_n(0x10); a.ld_b_a()

    a.label("p2_apply")
    a.ld_a_b(); a.and_n(0x01); a.jr_z("p2_dn")
    a.ld_a_n(2); a.ld_mem_a(V_P2D)
    a.ld_a_mem(V_P2Y); a.cp_n(20); a.jr_c("p2_dn"); a.sub_n(2); a.ld_mem_a(V_P2Y)
    a.label("p2_dn")
    a.ld_a_b(); a.and_n(0x02); a.jr_z("p2_lt")
    a.ld_a_n(3); a.ld_mem_a(V_P2D)
    a.ld_a_mem(V_P2Y); a.cp_n(178); a.jr_nc("p2_lt"); a.add_a_n(2); a.ld_mem_a(V_P2Y)
    a.label("p2_lt")
    a.ld_a_b(); a.and_n(0x04); a.jr_z("p2_rt")
    a.ld_a_n(1); a.ld_mem_a(V_P2D)
    a.ld_a_mem(V_P2X); a.cp_n(5); a.jr_c("p2_rt"); a.dec_a(); a.ld_mem_a(V_P2X)
    a.label("p2_rt")
    a.ld_a_b(); a.and_n(0x08); a.jr_z("p2_fr")
    a.xor_a(); a.ld_mem_a(V_P2D)
    a.ld_a_mem(V_P2X); a.cp_n(69); a.jr_nc("p2_fr"); a.inc_a(); a.ld_mem_a(V_P2X)
    a.label("p2_fr")
    a.ld_a_b(); a.and_n(0x10); a.jr_z("upd_b")
    a.ld_a_mem(V_B2A); a.or_a(); a.jr_nz("upd_b")
    a.call("fire_p2")

    # ---- Update Lasers & Hit Detection ----
    a.label("upd_b")
    a.call("step_b1")
    a.call("step_b2")

    # ---- Draw Bunkers, Tanks & Lasers ----
    a.call("draw_bunkers")
    a.ld_a_mem(V_P1X); a.ld_mem_a(V_P1OX); a.ld_d_a()
    a.ld_a_mem(V_P1Y); a.ld_mem_a(V_P1OY); a.ld_e_a()
    a.ld_hl_nn("spr_tank1"); a.ld_b_n(6); a.ld_c_n(12); a.call("m0_blit")

    a.ld_a_mem(V_P2X); a.ld_mem_a(V_P2OX); a.ld_d_a()
    a.ld_a_mem(V_P2Y); a.ld_mem_a(V_P2OY); a.ld_e_a()
    a.ld_hl_nn("spr_tank2"); a.ld_b_n(6); a.ld_c_n(12); a.call("m0_blit")

    a.ld_a_mem(V_B1A); a.or_a(); a.jr_z("dr_b2")
    a.ld_a_mem(V_B1X); a.ld_mem_a(V_B1OX); a.ld_d_a()
    a.ld_a_mem(V_B1Y); a.ld_mem_a(V_B1OY); a.ld_e_a()
    a.ld_hl_nn("spr_laser1"); a.ld_b_n(2); a.ld_c_n(4); a.call("m0_blit")
    a.label("dr_b2")
    a.ld_a_mem(V_B2A); a.or_a(); a.jr_z("end_fr")
    a.ld_a_mem(V_B2X); a.ld_mem_a(V_B2OX); a.ld_d_a()
    a.ld_a_mem(V_B2Y); a.ld_mem_a(V_B2OY); a.ld_e_a()
    a.ld_hl_nn("spr_laser2"); a.ld_b_n(2); a.ld_c_n(4); a.call("m0_blit")

    a.label("end_fr")
    a.jp("loop")

    # ---- Subroutines ----
    a.label("reset_round")
    a.xor_a()
    a.ld_mem_a(V_B1A); a.ld_mem_a(V_B2A)
    a.ld_a_n(10); a.ld_mem_a(V_P1X); a.ld_mem_a(V_P1OX)
    a.ld_a_n(96); a.ld_mem_a(V_P1Y); a.ld_mem_a(V_P1OY)
    a.xor_a();    a.ld_mem_a(V_P1D)
    a.ld_a_n(64); a.ld_mem_a(V_P2X); a.ld_mem_a(V_P2OX)
    a.ld_a_n(96); a.ld_mem_a(V_P2Y); a.ld_mem_a(V_P2OY)
    a.ld_a_n(1);  a.ld_mem_a(V_P2D)
    a.xor_a(); a.call("clear_vram")
    # Arena neon cyan/magenta walls
    a.ld_a_n(m0_byte(7, 10)); a.ld_d_n(0); a.ld_e_n(14); a.ld_b_n(80); a.ld_c_n(3); a.call("m0_fill")
    a.ld_a_n(m0_byte(7, 10)); a.ld_d_n(0); a.ld_e_n(194); a.ld_b_n(80); a.ld_c_n(6); a.call("m0_fill")
    a.ld_a_n(m0_byte(10, 7)); a.ld_d_n(0); a.ld_e_n(17); a.ld_b_n(3); a.ld_c_n(177); a.call("m0_fill")
    a.ld_a_n(m0_byte(7, 10)); a.ld_d_n(77); a.ld_e_n(17); a.ld_b_n(3); a.ld_c_n(177); a.call("m0_fill")
    a.call("draw_bunkers")
    a.call("draw_hud")
    a.ret()

    a.label("draw_bunkers")
    a.ld_d_n(36); a.ld_e_n(50);  a.ld_hl_nn("spr_bunker"); a.ld_b_n(8); a.ld_c_n(16); a.call("m0_blit")
    a.ld_d_n(36); a.ld_e_n(136); a.ld_hl_nn("spr_bunker"); a.ld_b_n(8); a.ld_c_n(16); a.call("m0_blit")
    a.ret()

    a.label("draw_hud")
    a.ld_a_n(m0_byte(1, 0)); a.ld_mem_a(0x40F0)
    a.ld_a_n(m0_byte(0, 1)); a.ld_mem_a(0x40F1)
    a.ld_d_n(2); a.ld_e_n(4); a.ld_hl_nn("str_p1"); a.call("m0_hud_str")
    a.ld_d_n(8); a.ld_e_n(4); a.ld_a_mem(V_S1); a.call("m0_hud_u8")
    a.ld_a_n(m0_byte(5, 0)); a.ld_mem_a(0x40F0)
    a.ld_a_n(m0_byte(0, 5)); a.ld_mem_a(0x40F1)
    a.ld_d_n(26); a.ld_e_n(4); a.ld_hl_nn("str_mid"); a.call("m0_hud_str")
    a.ld_a_n(m0_byte(3, 0)); a.ld_mem_a(0x40F0)
    a.ld_a_n(m0_byte(0, 3)); a.ld_mem_a(0x40F1)
    a.ld_d_n(64); a.ld_e_n(4); a.ld_hl_nn("str_p2"); a.call("m0_hud_str")
    a.ld_d_n(70); a.ld_e_n(4); a.ld_a_mem(V_S2); a.call("m0_hud_u8")
    a.ret()

    a.label("fire_p1")
    a.ld_a_n(1); a.ld_mem_a(V_B1A)
    a.ld_a_mem(V_P1X); a.add_a_n(2); a.ld_mem_a(V_B1X); a.ld_mem_a(V_B1OX)
    a.ld_a_mem(V_P1Y); a.add_a_n(4); a.ld_mem_a(V_B1Y); a.ld_mem_a(V_B1OY)
    a.ld_a_mem(V_P1D); a.call("dir_to_vel")
    a.ld_a_d(); a.ld_mem_a(V_B1DX)
    a.ld_a_e(); a.ld_mem_a(V_B1DY)
    a.ld_a_n(0); a.ld_e_n(0x40); a.call("ay_write")
    a.ld_a_n(1); a.ld_e_n(0x00); a.call("ay_write")
    a.ld_a_n(7); a.ld_e_n(0x3E); a.call("ay_write")
    a.ld_a_n(8); a.ld_e_n(14);   a.call("ay_write")
    a.ld_a_n(8); a.ld_mem_a(V_SFX_T)
    a.ret()

    a.label("fire_p2")
    a.ld_a_n(1); a.ld_mem_a(V_B2A)
    a.ld_a_mem(V_P2X); a.add_a_n(2); a.ld_mem_a(V_B2X); a.ld_mem_a(V_B2OX)
    a.ld_a_mem(V_P2Y); a.add_a_n(4); a.ld_mem_a(V_B2Y); a.ld_mem_a(V_B2OY)
    a.ld_a_mem(V_P2D); a.call("dir_to_vel")
    a.ld_a_d(); a.ld_mem_a(V_B2DX)
    a.ld_a_e(); a.ld_mem_a(V_B2DY)
    a.ld_a_n(2); a.ld_e_n(0x55); a.call("ay_write")
    a.ld_a_n(3); a.ld_e_n(0x00); a.call("ay_write")
    a.ld_a_n(7); a.ld_e_n(0x3D); a.call("ay_write")
    a.ld_a_n(9); a.ld_e_n(14);   a.call("ay_write")
    a.ld_a_n(8); a.ld_mem_a(V_SFX_T)
    a.ret()

    # dir_to_vel: A=dir(0=R,1=L,2=U,3=D) -> D=dx, E=dy
    a.label("dir_to_vel")
    a.cp_n(0); a.jr_nz("dv1"); a.ld_d_n(2); a.ld_e_n(0); a.ret()
    a.label("dv1")
    a.cp_n(1); a.jr_nz("dv2"); a.ld_d_n(0xFE); a.ld_e_n(0); a.ret()
    a.label("dv2")
    a.cp_n(2); a.jr_nz("dv3"); a.ld_d_n(0); a.ld_e_n(0xFC); a.ret()
    a.label("dv3")
    a.ld_d_n(0); a.ld_e_n(4); a.ret()

    a.label("step_b1")
    a.ld_a_mem(V_B1A); a.or_a(); a.ret_z()
    a.ld_a_mem(V_B1X); a.ld_b_a(); a.ld_a_mem(V_B1DX); a.add_a_b()
    a.cp_n(4); a.jr_c("sb1_off"); a.cp_n(74); a.jr_nc("sb1_off")
    a.ld_mem_a(V_B1X)
    a.ld_a_mem(V_B1Y); a.ld_b_a(); a.ld_a_mem(V_B1DY); a.add_a_b()
    a.cp_n(18); a.jr_c("sb1_off"); a.cp_n(190); a.jr_nc("sb1_off")
    a.ld_mem_a(V_B1Y)
    # Check hit on P2!
    a.ld_a_mem(V_P2X); a.ld_b_a(); a.ld_a_mem(V_B1X); a.sub_b(); a.add_a_n(2); a.cp_n(8); a.ret_nc()
    a.ld_a_mem(V_P2Y); a.ld_b_a(); a.ld_a_mem(V_B1Y); a.sub_b(); a.add_a_n(4); a.cp_n(16); a.ret_nc()
    a.ld_a_mem(V_S1); a.inc_a(); a.cp_n(99); a.jr_c("sb1_s"); a.ld_a_n(99); a.label("sb1_s")
    a.ld_mem_a(V_S1)
    a.call("hit_boom")
    a.jp("reset_round")
    a.label("sb1_off")
    a.xor_a(); a.ld_mem_a(V_B1A)
    a.ret()

    a.label("step_b2")
    a.ld_a_mem(V_B2A); a.or_a(); a.ret_z()
    a.ld_a_mem(V_B2X); a.ld_b_a(); a.ld_a_mem(V_B2DX); a.add_a_b()
    a.cp_n(4); a.jr_c("sb2_off"); a.cp_n(74); a.jr_nc("sb2_off")
    a.ld_mem_a(V_B2X)
    a.ld_a_mem(V_B2Y); a.ld_b_a(); a.ld_a_mem(V_B2DY); a.add_a_b()
    a.cp_n(18); a.jr_c("sb2_off"); a.cp_n(190); a.jr_nc("sb2_off")
    a.ld_mem_a(V_B2Y)
    # Check hit on P1!
    a.ld_a_mem(V_P1X); a.ld_b_a(); a.ld_a_mem(V_B2X); a.sub_b(); a.add_a_n(2); a.cp_n(8); a.ret_nc()
    a.ld_a_mem(V_P1Y); a.ld_b_a(); a.ld_a_mem(V_B2Y); a.sub_b(); a.add_a_n(4); a.cp_n(16); a.ret_nc()
    a.ld_a_mem(V_S2); a.inc_a(); a.cp_n(99); a.jr_c("sb2_s"); a.ld_a_n(99); a.label("sb2_s")
    a.ld_mem_a(V_S2)
    a.call("hit_boom")
    a.jp("reset_round")
    a.label("sb2_off")
    a.xor_a(); a.ld_mem_a(V_B2A)
    a.ret()

    a.label("hit_boom")
    a.ld_bc_nn(0x7F10); a.out_c_c()
    a.ld_c_n(0x40 | HW_BRRED); a.out_c_c()
    a.ld_a_n(10); a.ld_mem_a(V_FLASH)
    a.ld_a_n(6); a.ld_e_n(18); a.call("ay_write")
    a.ld_a_n(7); a.ld_e_n(0x1F); a.call("ay_write")
    a.ld_a_n(10); a.ld_e_n(15); a.call("ay_write")
    a.ld_a_n(14); a.ld_mem_a(V_SFX_T)
    a.ret()

    # ===== Data & 16-Color Mode-0 Pixel Art =====
    a.label("arena_pal")
    a.db(HW_BLACK, HW_BRYELLOW, HW_ORANGE, HW_BRCYAN,
         HW_SKYBLUE, HW_BRWHITE, HW_BRRED, HW_BRMAG,
         HW_BRGREEN, HW_BLUE, HW_BRBLUE, HW_GRAY,
         HW_RED, HW_GREEN, HW_PASTYEL, HW_MAUVE, HW_BLUE)

    a.label("str_p1");  a.ds("P1:\x00")
    a.label("str_mid"); a.ds("CPC ARENA 2P\x00")
    a.label("str_p2");  a.ds("P2:\x00")

    # 12x12 Shaded Yellow/Orange P1 Tank (6 bytes/row x 12 rows)
    a.label("spr_tank1")
    a.buf.extend(encode_m0_art([
        "OOOOOOOOOOOO",
        "OaaOaaOaaOaa",
        ".YYYYYYYYYY.",
        ".YppYYYYYYO.",
        ".YppWWWWWWOO",
        ".YYYYWWWWWW.",
        ".YYYYWWWWWW.",
        ".YppWWWWWWOO",
        ".YYYYYYYYYO.",
        ".OOOOOOOOOO.",
        "OaaOaaOaaOaa",
        "OOOOOOOOOOOO",
    ], C))

    # 12x12 Shaded Cyan/Blue P2 Tank (6 bytes/row x 12 rows)
    a.label("spr_tank2")
    a.buf.extend(encode_m0_art([
        "SSSSSSSSSSSS",
        "SaaSaaSaaSaa",
        ".CCCCCCCCCC.",
        ".SCCCCCCWWC.",
        "SSWWWWWWCCC.",
        ".WWWWWWCCCC.",
        ".WWWWWWCCCC.",
        "SSWWWWWWCCC.",
        ".SCCCCCCCCC.",
        ".SSSSSSSSSS.",
        "SaaSaaSaaSaa",
        "SSSSSSSSSSSS",
    ], C))

    # 16x16 Metallic Bunker Pillar (8 bytes/row x 16 rows)
    a.label("spr_bunker")
    a.buf.extend(encode_m0_art([
        "WWWWWWWWWWWWWWWa",
        "Waaaaaaaaaaaaaab",
        "WaBBBBBBBBBBBBab",
        "WaBaaaaaaaaaaBab",
        "WaBaMMMMMMMMaBab",
        "WaBaMrrrrrrMaBab",
        "WaBaMrWWWWraMBab",
        "WaBaMrWWWWraMBab",
        "WaBaMrWWWWraMBab",
        "WaBaMrrrrrrMaBab",
        "WaBaMMMMMMMMaBab",
        "WaBaaaaaaaaaaBab",
        "WaBBBBBBBBBBBBab",
        "Waaaaaaaaaaaaaab",
        "abbbbbbbbbbbbbbb",
        "bbbbbbbbbbbbbbbb",
    ], C))

    a.label("spr_laser1")
    a.buf.extend(encode_m0_art([
        "RYYR",
        "YWWY",
        "YWWY",
        "RYYR",
    ], C))

    a.label("spr_laser2")
    a.buf.extend(encode_m0_art([
        "MCCS",
        "CWWC",
        "CWWC",
        "MCCS",
    ], C))

    return a.link(size=16384, fill=0x00)


def main():
    root = pathlib.Path(__file__).resolve().parent.parent
    font8 = build_font8()
    os_rom = build_open_cpc_os()
    roland = build_roland_cpx()
    cpc2p = build_cpc2p_cpx()

    # Write cpc_os_gen.h
    lines = [
        "/* Auto-generated by tools/gen_ucpc_assets.py — do not edit. */",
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
        "/* Crisp 8x8 CPC ROM Font (768 B -> uploaded to $3D00 in OS ROM) */",
        "static const uint8_t cpc_font8[768] PROGMEM = {",
    ]
    for i in range(0, len(font8), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in font8[i:i+16]) + ",")
    lines.append("};")
    lines.append("")
    lines.append("/* 4 KiB Clean-Room Open CPC 464 OS & Locomotive Mini-BASIC ($0000-$0FFF) */")
    lines.append("static const uint8_t cpc_os_rom[4096] PROGMEM = {")
    for i in range(0, len(os_rom), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in os_rom[i:i+16]) + ",")
    lines.append("};")
    (root / "cpc_os_gen.h").write_text("\n".join(lines) + "\n")

    (root / "default" / "ROLAND.CPX").write_bytes(roland)
    (root / "default" / "CPC2P.CPX").write_bytes(cpc2p)
    print(f"Generated cpc_os_gen.h ({len(os_rom)}B OS + {len(font8)}B font)")
    print(f"Generated default/ROLAND.CPX ({len(roland)}B)")
    print(f"Generated default/CPC2P.CPX ({len(cpc2p)}B)")


if __name__ == "__main__":
    main()
