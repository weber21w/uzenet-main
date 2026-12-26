#!/usr/bin/env python3
"""
Generate UPV1000 (Casio PV-1000 Native 3.58 MHz Z80 + NEC D65010G031) assets:
  1. pv1000_io_vm_gen.h     (compiles pv1000_io_vm.c via vmcc.py --stack 512)
  2. default/PVSTAR.BIN     (8 KiB Real Casio PV-1000 Z80 Space Shooter!)
  3. default/PVDIG.BIN      (8 KiB Real Casio PV-1000 Z80 Emerald Digger!)
  4. default/PVDUEL.BIN     (8 KiB Real Casio PV-1000 Z80 1P/2P [NET2P] Tank Duel!)
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
VMCC = REPO / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"

# 5x7 column-major font -> rotated into 8x8 PV-1000 RGB111 tiles (indices 0x80..0xBF)
FONT_COL5X7 = {
    ' ': [0x00,0x00,0x00,0x00,0x00], '!': [0x00,0x00,0x5F,0x00,0x00],
    '"': [0x00,0x07,0x00,0x07,0x00], '#': [0x14,0x7F,0x14,0x7F,0x14],
    '$': [0x24,0x2A,0x7F,0x2A,0x12], '%': [0x23,0x13,0x08,0x64,0x62],
    '&': [0x36,0x49,0x55,0x22,0x50], "'": [0x00,0x05,0x03,0x00,0x00],
    '(': [0x00,0x1C,0x22,0x41,0x00], ')': [0x00,0x41,0x22,0x1C,0x00],
    '*': [0x14,0x08,0x3E,0x08,0x14], '+': [0x08,0x08,0x3E,0x08,0x08],
    ',': [0x00,0x50,0x30,0x00,0x00], '-': [0x08,0x08,0x08,0x08,0x08],
    '.': [0x00,0x60,0x60,0x00,0x00], '/': [0x20,0x10,0x08,0x04,0x02],
    '0': [0x3E,0x51,0x49,0x45,0x3E], '1': [0x00,0x42,0x7F,0x40,0x00],
    '2': [0x42,0x61,0x51,0x49,0x46], '3': [0x21,0x41,0x45,0x4B,0x31],
    '4': [0x18,0x14,0x12,0x7F,0x10], '5': [0x27,0x45,0x45,0x45,0x39],
    '6': [0x3C,0x4A,0x49,0x49,0x30], '7': [0x01,0x71,0x09,0x05,0x03],
    '8': [0x36,0x49,0x49,0x49,0x36], '9': [0x06,0x49,0x49,0x29,0x1E],
    ':': [0x00,0x36,0x36,0x00,0x00], ';': [0x00,0x56,0x36,0x00,0x00],
    '<': [0x08,0x14,0x22,0x41,0x00], '=': [0x14,0x14,0x14,0x14,0x14],
    '>': [0x00,0x41,0x22,0x14,0x08], '?': [0x02,0x01,0x51,0x09,0x06],
    '@': [0x32,0x49,0x79,0x41,0x3E], 'A': [0x7E,0x11,0x11,0x11,0x7E],
    'B': [0x7F,0x49,0x49,0x49,0x36], 'C': [0x3E,0x41,0x41,0x41,0x22],
    'D': [0x7F,0x41,0x41,0x22,0x1C], 'E': [0x7F,0x49,0x49,0x49,0x41],
    'F': [0x7F,0x09,0x09,0x09,0x01], 'G': [0x3E,0x41,0x49,0x49,0x7A],
    'H': [0x7F,0x08,0x08,0x08,0x7F], 'I': [0x00,0x41,0x7F,0x41,0x00],
    'J': [0x20,0x40,0x41,0x3F,0x01], 'K': [0x7F,0x08,0x14,0x22,0x41],
    'L': [0x7F,0x40,0x40,0x40,0x40], 'M': [0x7F,0x02,0x0C,0x02,0x7F],
    'N': [0x7F,0x04,0x08,0x10,0x7F], 'O': [0x3E,0x41,0x41,0x41,0x3E],
    'P': [0x7F,0x09,0x09,0x09,0x06], 'Q': [0x3E,0x41,0x51,0x21,0x5E],
    'R': [0x7F,0x09,0x19,0x29,0x46], 'S': [0x46,0x49,0x49,0x49,0x31],
    'T': [0x01,0x01,0x7F,0x01,0x01], 'U': [0x3F,0x40,0x40,0x40,0x3F],
    'V': [0x1F,0x20,0x40,0x20,0x1F], 'W': [0x3F,0x40,0x38,0x40,0x3F],
    'X': [0x63,0x14,0x08,0x14,0x63], 'Y': [0x07,0x08,0x70,0x08,0x07],
    'Z': [0x61,0x51,0x49,0x45,0x43], '[': [0x00,0x7F,0x41,0x41,0x00],
    '\\':[0x02,0x04,0x08,0x10,0x20], ']': [0x00,0x41,0x41,0x7F,0x00],
    '^': [0x04,0x02,0x01,0x02,0x04], '_': [0x40,0x40,0x40,0x40,0x40],
}

# Color indices (RGB111: bit0=R, bit1=G, bit2=B)
CMAP = {'.': 0, 'R': 1, 'G': 2, 'Y': 3, 'B': 4, 'M': 5, 'C': 6, 'W': 7}


def make_pv_tile(rows8):
    """Encode 8x8 ASCII art into 32-byte NEC D65010G031 planar RGB111 tile."""
    out = bytearray(32)
    for y in range(8):
        row = rows8[y]
        rb = gb = bb = 0
        for x in range(8):
            c = CMAP[row[x]]
            bit = 1 << (7 - x)
            if c & 1: rb |= bit
            if c & 2: gb |= bit
            if c & 4: bb |= bit
        out[8 + y] = rb
        out[16 + y] = gb
        out[24 + y] = bb
    return bytes(out)


def make_font_tile(ch):
    cols = FONT_COL5X7.get(ch, FONT_COL5X7[' '])
    col_c = 'Y' if ('0' <= ch <= '9') else ('W' if ('A' <= ch <= 'Z') else 'C')
    rows = []
    for y in range(8):
        s = ['.'] * 8
        if y < 7:
            for x in range(5):
                if cols[x] & (1 << y):
                    s[1 + x] = col_c
        rows.append(''.join(s))
    return make_pv_tile(rows)


def build_shared_tileset():
    """Build 96 tiles at $1000..$1BFF (tile indices 0x80..0xDF)."""
    out = bytearray()
    # 0x80..0xBF: ASCII 0x20..0x5F
    for c in range(0x20, 0x60):
        out.extend(make_font_tile(chr(c)))

    # 0xC0..0xDF: 32 multi-color 8x8 arcade sprite tiles!
    sprites = [
        # 0xC0: Player Starship
        ["...WW...", "...WW...", "..CWWC..", ".CCWWCC.", "CCCWWCCC", "CC.RR.CC", "C..RR..C", "...YY..."],
        # 0xC1: Alien Fighter A (Magenta/Yellow)
        ["..M..M..", ".MMMMMM.", "MMYMMYMM", "MMMMMMMM", ".M.MM.M.", "M..MM..M", ".M....M.", "........"],
        # 0xC2: Alien Saucer B (Green/Red)
        ["..GGGG..", ".GGGGGG.", "GGRGGRGG", "GGGGGGGG", ".GG..GG.", "G..YY..G", "........", "........"],
        # 0xC3: Player Laser
        ["...YY...", "...YW...", "...YY...", "...YW...", "...YY...", "...YY...", "........", "........"],
        # 0xC4: Enemy Plasma
        ["........", "...RR...", "..RYYR..", "..RYYR..", "...RR...", "........", "........", "........"],
        # 0xC5: Explosion
        ["R..Y..R.", ".Y.W.Y..", "..WWW...", "RWWWWW.R", "..WWW...", ".Y.W.Y..", "R..Y..R.", "........"],
        # 0xC6: Starfield dot
        ["........", "........", "....B...", "...BCB..", "....B...", "........", "........", "........"],
        # 0xC7: HUD divider
        ["........", "........", "CCCCCCCC", "BBBBBBBB", "........", "........", "........", "........"],
        # 0xC8: Dirt Block (warm patterned soil)
        ["RRYRRRYR", "RRRRRRRR", "RRRYRRRR", "R.RRRRRR", "RRRRRYRR", "RRRRRRRR", "RYRRRR.R", "RRRRRRRR"],
        # 0xC9: Digger Hero
        ["..WWWW..", ".WCCCCW.", ".CWWWWC.", "..CCCC..", ".YCCCCY.", "..CCCC..", "..C..C..", ".YY..YY."],
        # 0xCA: Sparkling Emerald Gem
        ["...GG...", "..GWWG..", ".GWGWGG.", "GGGGGGGG", ".GGGGGG.", "..GGGG..", "...GG...", "........"],
        # 0xCB: Heavy Boulder
        ["..BBBB..", ".BWWWWB.", "BWWBBBBB", "BWBBBBBB", "BBBBBBBB", "BBBBBBBB", ".BBBBBB.", "..BBBB.."],
        # 0xCC: Red Tunnel Monster
        ["..RRRR..", ".RRRRRR.", "RRYRRYRR", "RRRRRRRR", "RRWWWWWR", "RRRRRRRR", ".R.RR.R.", "R......R"],
        # 0xCD: Dig Pump Beam
        ["........", "........", "....CC..", "WWWWWWCW", "....CC..", "........", "........", "........"],
        # 0xCE: Destructible Brick Wall
        ["YYYYYYYY", "RRRRYRRR", "RRRRYRRR", "YYYYYYYY", "RYRRRRRR", "RYRRRRRR", "YYYYYYYY", "RRRRYRRR"],
        # 0xCF: Steel Indestructible Pillar
        ["CCCCCCCC", "CWWWWWWB", "CWBBBBBB", "CWBBBBBB", "CWBBBBBB", "CWBBBBBB", "CBBBBBBB", "BBBBBBBB"],
        # 0xD0: P1 Tank Up (Cyan)
        ["...WW...", ".C.WW.C.", ".CCCCCC.", ".CCWWCC.", ".CCWWCC.", ".CCCCCC.", ".C....C.", "........"],
        # 0xD1: P1 Tank Right
        ["........", ".CCCCC..", ".CCCCC..", ".CCWWWWW", ".CCWWWWW", ".CCCCC..", ".CCCCC..", "........"],
        # 0xD2: P1 Tank Down
        ["........", ".C....C.", ".CCCCCC.", ".CCWWCC.", ".CCWWCC.", ".CCCCCC.", ".C.WW.C.", "...WW..."],
        # 0xD3: P1 Tank Left
        ["........", "..CCCCC.", "..CCCCC.", "WWWWWCC.", "WWWWWCC.", "..CCCCC.", "..CCCCC.", "........"],
        # 0xD4: P2 Tank Up (Red)
        ["...YY...", ".R.YY.R.", ".RRRRRR.", ".RRYYRR.", ".RRYYRR.", ".RRRRRR.", ".R....R.", "........"],
        # 0xD5: P2 Tank Right
        ["........", ".RRRRR..", ".RRRRR..", ".RRYYYYY", ".RRYYYYY", ".RRRRR..", ".RRRRR..", "........"],
        # 0xD6: P2 Tank Down
        ["........", ".R....R.", ".RRRRRR.", ".RRYYRR.", ".RRYYRR.", ".RRRRRR.", ".R.YY.R.", "...YY..."],
        # 0xD7: P2 Tank Left
        ["........", "..RRRRR.", "..RRRRR.", "YYYYYRR.", "YYYYYRR.", "..RRRRR.", "..RRRRR.", "........"],
        # 0xD8: Tank Shell
        ["........", "........", "...MM...", "..MWWM..", "..MWWM..", "...MM...", "........", "........"],
        # 0xD9: Heart / Life
        ["........", ".RR..RR.", "RWRRRWRR", "RRRRRRRR", ".RRRRRR.", "..RRRR..", "...RR...", "........"],
    ]
    for sp in sprites:
        out.extend(make_pv_tile(sp))
    while len(out) < 96 * 32:
        out.extend(b'\x00' * 32)
    return bytes(out)


class Z80Asm:
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self): return self.org + len(self.buf)
    def label(self, name): self.labels[name] = self.pc
    def emit(self, *bs): self.buf.extend(b & 0xFF for b in bs)
    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)): self.buf.extend(v)
            elif isinstance(v, str): self.buf.extend(v.encode('ascii'))
            else: self.buf.append(v & 0xFF)
    def pv_str(self, s):
        """Encode ASCII string as PV-1000 tile indices (0x80 + ch - 0x20) + 0 terminator."""
        for ch in s:
            self.buf.append(0x80 + (ord(ch) - 0x20))
        self.buf.append(0x00)
    def pad_to(self, addr, fill=0x00):
        n = addr - self.pc
        if n < 0: raise ValueError(f"pad_to({addr:#x}) overflow at {self.pc:#x}")
        self.buf.extend([fill] * n)
    def _u16(self, v):
        if isinstance(v, str): self.fixups.append((len(self.buf), 'u16', v)); self.buf.extend((0, 0))
        else: self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))
    def _rel(self, t): self.fixups.append((len(self.buf), 'rel', t)); self.buf.append(0)

    def nop(self): self.emit(0x00)
    def di(self):  self.emit(0xF3)
    def ei(self):  self.emit(0xFB)
    def im1(self): self.emit(0xED, 0x56)
    def halt(self): self.emit(0x76)
    def ret(self): self.emit(0xC9)
    def reti(self): self.emit(0xED, 0x4D)
    def ret_z(self): self.emit(0xC8)
    def ret_nz(self): self.emit(0xC0)
    def ret_c(self): self.emit(0xD8)
    def ret_nc(self): self.emit(0xD0)
    def ldir(self): self.emit(0xED, 0xB0)
    def ex_de_hl(self): self.emit(0xEB)
    def cpl(self): self.emit(0x2F)
    def srl_a(self): self.emit(0xCB, 0x3F)
    def sla_a(self): self.emit(0xCB, 0x27)
    def push_af(self): self.emit(0xF5)
    def push_bc(self): self.emit(0xC5)
    def push_de(self): self.emit(0xD5)
    def push_hl(self): self.emit(0xE5)
    def pop_af(self): self.emit(0xF1)
    def pop_bc(self): self.emit(0xC1)
    def pop_de(self): self.emit(0xD1)
    def pop_hl(self): self.emit(0xE1)

    def ld_a_n(self, n): self.emit(0x3E, n)
    def ld_b_n(self, n): self.emit(0x06, n)
    def ld_c_n(self, n): self.emit(0x0E, n)
    def ld_d_n(self, n): self.emit(0x16, n)
    def ld_e_n(self, n): self.emit(0x1E, n)
    def ld_h_n(self, n): self.emit(0x26, n)
    def ld_l_n(self, n): self.emit(0x2E, n)
    def ld_hl_ind_n(self, n): self.emit(0x36, n)
    def ld_bc_nn(self, nn): self.emit(0x01); self._u16(nn)
    def ld_de_nn(self, nn): self.emit(0x11); self._u16(nn)
    def ld_hl_nn(self, nn): self.emit(0x21); self._u16(nn)
    def ld_sp_nn(self, nn): self.emit(0x31); self._u16(nn)
    def ld_a_mem(self, nn): self.emit(0x3A); self._u16(nn)
    def ld_mem_a(self, nn): self.emit(0x32); self._u16(nn)
    def ld_a_hl(self): self.emit(0x7E)
    def ld_hl_a(self): self.emit(0x77)
    def ld_b_a(self): self.emit(0x47)
    def ld_c_a(self): self.emit(0x4F)
    def ld_d_a(self): self.emit(0x57)
    def ld_e_a(self): self.emit(0x5F)
    def ld_h_a(self): self.emit(0x67)
    def ld_l_a(self): self.emit(0x6F)
    def ld_a_b(self): self.emit(0x78)
    def ld_a_c(self): self.emit(0x79)
    def ld_a_d(self): self.emit(0x7A)
    def ld_a_e(self): self.emit(0x7B)
    def ld_a_h(self): self.emit(0x7C)
    def ld_a_l(self): self.emit(0x7D)
    def ld_b_hl(self): self.emit(0x46)
    def ld_c_hl(self): self.emit(0x4E)
    def ld_hl_b(self): self.emit(0x70)
    def ld_hl_c(self): self.emit(0x71)
    def inc_a(self): self.emit(0x3C)
    def dec_a(self): self.emit(0x3D)
    def inc_b(self): self.emit(0x04)
    def dec_b(self): self.emit(0x05)
    def inc_c(self): self.emit(0x0C)
    def dec_c(self): self.emit(0x0D)
    def inc_d(self): self.emit(0x14)
    def dec_d(self): self.emit(0x15)
    def inc_e(self): self.emit(0x1C)
    def dec_e(self): self.emit(0x1D)
    def inc_hl_ind(self): self.emit(0x34)
    def dec_hl_ind(self): self.emit(0x35)
    def inc_bc(self): self.emit(0x03)
    def inc_de(self): self.emit(0x13)
    def inc_hl(self): self.emit(0x23)
    def dec_hl(self): self.emit(0x2B)
    def add_a_n(self, n): self.emit(0xC6, n)
    def add_a_a(self): self.emit(0x87)
    def add_a_b(self): self.emit(0x80)
    def add_a_c(self): self.emit(0x81)
    def add_a_d(self): self.emit(0x82)
    def add_a_e(self): self.emit(0x83)
    def add_hl_bc(self): self.emit(0x09)
    def add_hl_de(self): self.emit(0x19)
    def add_hl_hl(self): self.emit(0x29)
    def sub_n(self, n): self.emit(0xD6, n)
    def sub_b(self): self.emit(0x90)
    def sub_c(self): self.emit(0x91)
    def sub_d(self): self.emit(0x92)
    def sub_e(self): self.emit(0x93)
    def and_n(self, n): self.emit(0xE6, n)
    def or_a(self): self.emit(0xB7)
    def or_b(self): self.emit(0xB0)
    def or_c(self): self.emit(0xB1)
    def or_n(self, n): self.emit(0xF6, n)
    def xor_a(self): self.emit(0xAF)
    def xor_n(self, n): self.emit(0xEE, n)
    def cp_n(self, n): self.emit(0xFE, n)
    def cp_b(self): self.emit(0xB8)
    def cp_c(self): self.emit(0xB9)
    def cp_d(self): self.emit(0xBA)
    def cp_e(self): self.emit(0xBB)
    def cp_hl(self): self.emit(0xBE)
    def bit_a(self, b): self.emit(0xCB, 0x47 | ((b & 7) << 3))
    def jp(self, t): self.emit(0xC3); self._u16(t)
    def jp_z(self, t): self.emit(0xCA); self._u16(t)
    def jp_nz(self, t): self.emit(0xC2); self._u16(t)
    def jp_c(self, t): self.emit(0xDA); self._u16(t)
    def jp_nc(self, t): self.emit(0xD2); self._u16(t)
    def jr(self, t): self.emit(0x18); self._rel(t)
    def jr_z(self, t): self.emit(0x28); self._rel(t)
    def jr_nz(self, t): self.emit(0x20); self._rel(t)
    def jr_c(self, t): self.emit(0x38); self._rel(t)
    def jr_nc(self, t): self.emit(0x30); self._rel(t)
    def djnz(self, t): self.emit(0x10); self._rel(t)
    def call(self, t): self.emit(0xCD); self._u16(t)
    def call_z(self, t): self.emit(0xCC); self._u16(t)
    def call_nz(self, t): self.emit(0xC4); self._u16(t)
    def in_a_n(self, p): self.emit(0xDB, p)
    def out_n_a(self, p): self.emit(0xD3, p)

    def finish(self):
        for off, kind, t in self.fixups:
            addr = t if isinstance(t, int) else self.labels[t]
            if kind == 'u16':
                self.buf[off] = addr & 0xFF
                self.buf[off + 1] = (addr >> 8) & 0xFF
            elif kind == 'rel':
                d = addr - (self.org + off + 1)
                if d < -128 or d > 127:
                    raise ValueError(f"jr out of range ({d}) to {t}")
                self.buf[off] = d & 0xFF
        return bytes(self.buf)


# Shared PV-1000 Hardware Constants
VRAM_BASE  = 0xB800  # 32x24 tilemap (visible cols 2..31!)
WRAM_BASE  = 0xBB00  # 256 B work RAM ($BB00-$BBFF; stack grows down from $BC00)
PCG_BASE   = 0xBC00  # 1 KiB PCG RAM (tiles $E0..$FF)

V_TICK     = 0xBB00  # incremented on VBlank ($FC bit 1)
V_RNG      = 0xBB01
V_P1       = 0xBB02  # bit0=D, 1=R, 2=L, 3=U, 4=F1, 5=F2, 6=SEL, 7=STA
V_P2       = 0xBB03  # bit0=D, 1=R, 2=L, 3=U, 4=F1, 5=F2, 6=SEL, 7=STA
V_SFX0_T   = 0xBB04
V_SFX1_T   = 0xBB05
V_MUS_T    = 0xBB06
V_MUS_I    = 0xBB07
V_USER     = 0xBB10  # game variables start here!

T_SPACE    = 0x80
T_SHIP     = 0xC0
T_ALIEN1   = 0xC1
T_ALIEN2   = 0xC2
T_LASER    = 0xC3
T_EPLASMA  = 0xC4
T_EXPLODE  = 0xC5
T_STAR     = 0xC6
T_BAR      = 0xC7
T_DIRT     = 0xC8
T_DIGGER   = 0xC9
T_GEM      = 0xCA
T_ROCK     = 0xCB
T_MONSTER  = 0xCC
T_PUMP     = 0xCD
T_BRICK    = 0xCE
T_STEEL    = 0xCF
T_TANK1    = 0xD0  # +dir (0=U,1=R,2=D,3=L)
T_TANK2    = 0xD4  # +dir
T_SHELL    = 0xD8
T_HEART    = 0xD9
T_PCG0     = 0xE0  # animated custom PCG RAM tile!


def emit_pv_prologue(a):
    """Real Casio PV-1000 startup + IM1 VBlank ISR + common VDP/PSG/Joy helpers."""
    a.di()
    a.ld_sp_nn(0xBC00)
    a.im1()
    a.jp("boot")

    # $0038: Authentic PV-1000 IM1 handler — reads Port $FC bit 1 for VBlank!
    a.pad_to(0x0038)
    a.push_af()
    a.in_a_n(0xFC)
    a.bit_a(1)
    a.jr_z("isr_done")
    a.ld_a_mem(V_TICK); a.inc_a(); a.ld_mem_a(V_TICK)
    a.label("isr_done")
    a.pop_af()
    a.ei()
    a.reti()

    a.pad_to(0x0060)
    a.label("boot")
    # Init NEC D65010G031: $FE = $B8, $FF = $00 (ROM tile bank 0 + PCG RAM enabled!), mute PSG
    a.ld_a_n(0xB8); a.out_n_a(0xFE)
    a.ld_a_n(0x00); a.out_n_a(0xFF)
    a.ld_a_n(0x00); a.out_n_a(0xFB)
    a.ld_a_n(0x3F); a.out_n_a(0xF8); a.out_n_a(0xF9); a.out_n_a(0xFA)
    # Clear Work RAM $BB00..$BBD0
    a.ld_hl_nn(WRAM_BASE); a.ld_de_nn(WRAM_BASE + 1); a.ld_bc_nn(0x00D0)
    a.ld_hl_ind_n(0x00); a.ldir()
    a.ld_a_n(0x5A); a.ld_mem_a(V_RNG)
    # Copy tile $CA (gem) into PCG RAM tile $E0 ($BC00) to prove live PCG RAM!
    a.ld_hl_nn(0x1000 + (T_GEM - 0x80) * 32)
    a.ld_de_nn(PCG_BASE); a.ld_bc_nn(32); a.ldir()
    a.call("pv_cls")
    a.ei()
    a.jp("game_init")

    # --- pv_cls: fill 32x24 tilemap with T_SPACE (0x80) ---
    a.label("pv_cls")
    a.ld_hl_nn(VRAM_BASE); a.ld_de_nn(VRAM_BASE + 1); a.ld_bc_nn(767)
    a.ld_hl_ind_n(T_SPACE); a.ldir()
    a.ret()

    # --- pv_waitvb: wait for next VBlank tick, update SFX timers & poll P1/P2! ---
    a.label("pv_waitvb")
    a.ld_a_mem(V_TICK); a.ld_b_a()
    a.label("wvb_lp")
    a.halt()
    a.ld_a_mem(V_TICK); a.cp_b(); a.jr_z("wvb_lp")
    # Update SFX0/SFX1 auto-mute timers
    a.ld_a_mem(V_SFX0_T); a.or_a(); a.jr_z("wvb_s1")
    a.dec_a(); a.ld_mem_a(V_SFX0_T); a.jr_nz("wvb_s1")
    a.ld_a_n(0x3F); a.out_n_a(0xF8)
    a.label("wvb_s1")
    a.ld_a_mem(V_SFX1_T); a.or_a(); a.jr_z("wvb_joy")
    a.dec_a(); a.ld_mem_a(V_SFX1_T); a.jr_nz("wvb_joy")
    a.ld_a_n(0x3F); a.out_n_a(0xF9)
    # Poll authentic Casio PV-1000 4x4 controller matrix on Port $FD!
    a.label("wvb_joy")
    a.ld_d_n(0); a.ld_e_n(0)  # D = P1, E = P2
    # Row 1 (0x02): b0=P1_D, b1=P1_R, b2=P2_D, b3=P2_R
    a.ld_a_n(0x02); a.out_n_a(0xFD); a.in_a_n(0xFD); a.ld_c_a()
    a.and_n(0x03); a.ld_d_a()
    a.ld_a_c(); a.srl_a(); a.srl_a(); a.and_n(0x03); a.ld_e_a()
    # Row 2 (0x04): b0=P1_L, b1=P1_U, b2=P2_L, b3=P2_U
    a.ld_a_n(0x04); a.out_n_a(0xFD); a.in_a_n(0xFD); a.ld_c_a()
    a.and_n(0x03); a.sla_a(); a.sla_a(); a.or_a(); a.add_a_d(); a.ld_d_a()
    a.ld_a_c(); a.and_n(0x0C); a.add_a_e(); a.ld_e_a()
    # Row 3 (0x08): b0=P1_F1, b1=P1_F2, b2=P2_F1, b3=P2_F2
    a.ld_a_n(0x08); a.out_n_a(0xFD); a.in_a_n(0xFD); a.ld_c_a()
    a.and_n(0x03); a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a(); a.add_a_d(); a.ld_d_a()
    a.ld_a_c(); a.and_n(0x0C); a.sla_a(); a.sla_a(); a.add_a_e(); a.ld_e_a()
    # Row 0 (0x01): b0=P1_SEL, b1=P1_STA, b2=P2_SEL, b3=P2_STA
    a.ld_a_n(0x01); a.out_n_a(0xFD); a.in_a_n(0xFD); a.ld_c_a()
    a.and_n(0x03); a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a(); a.add_a_d(); a.ld_d_a()
    a.ld_a_c(); a.and_n(0x0C); a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a(); a.add_a_e(); a.ld_e_a()
    a.ld_a_d(); a.ld_mem_a(V_P1)
    a.ld_a_e(); a.ld_mem_a(V_P2)
    a.ret()

    # --- pv_tile_addr: B=col(2..31), C=row(0..23) -> HL = $B800 + row*32 + col ---
    a.label("pv_tile_addr")
    a.ld_l_a(); a.push_af()  # preserve A
    a.ld_a_c(); a.ld_h_n(0); a.ld_l_a()
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl() # *32
    a.ld_a_h(); a.add_a_n(0xB8); a.ld_h_a()
    a.ld_a_l(); a.add_a_b(); a.ld_l_a()
    a.pop_af()
    a.ret()

    # --- pv_put: A=tile, B=col(2..31), C=row(0..23) ---
    a.label("pv_put")
    a.call("pv_tile_addr")
    a.ld_hl_a()
    a.ret()

    # --- pv_get: B=col(2..31), C=row(0..23) -> A=tile ---
    a.label("pv_get")
    a.call("pv_tile_addr")
    a.ld_a_hl()
    a.ret()

    # --- pv_puts: HL=pv_str, B=col, C=row ---
    a.label("pv_puts")
    a.push_de(); a.ex_de_hl()  # DE = str
    a.call("pv_tile_addr")     # HL = vram
    a.label("puts_lp")
    a.ex_de_hl(); a.ld_a_hl(); a.inc_hl(); a.ex_de_hl()
    a.or_a(); a.jr_z("puts_dn")
    a.ld_hl_a(); a.inc_hl(); a.jr("puts_lp")
    a.label("puts_dn")
    a.pop_de(); a.ret()

    # --- pv_putdec2: A=0..99, B=col, C=row ---
    a.label("pv_putdec2")
    a.push_de()
    a.ld_d_n(0)
    a.label("pd2_lp")
    a.cp_n(10); a.jr_c("pd2_ok")
    a.sub_n(10); a.inc_d(); a.jr("pd2_lp")
    a.label("pd2_ok")
    a.ld_e_a()
    a.call("pv_tile_addr")
    a.ld_a_d(); a.add_a_n(0x90); a.ld_hl_a(); a.inc_hl()
    a.ld_a_e(); a.add_a_n(0x90); a.ld_hl_a()
    a.pop_de(); a.ret()

    # --- pv_rng -> A ---
    a.label("pv_rng")
    a.ld_a_mem(V_RNG)
    a.ld_b_a(); a.add_a_a(); a.add_a_a(); a.add_a_b(); a.add_a_n(17)
    a.ld_mem_a(V_RNG)
    a.ret()

    # --- pv_sfx0: A=pv_period (0..62), B=frames ---
    a.label("pv_sfx0")
    a.out_n_a(0xF8)
    a.ld_a_b(); a.ld_mem_a(V_SFX0_T)
    a.ret()

    # --- pv_sfx1: A=pv_period (0..62), B=frames ---
    a.label("pv_sfx1")
    a.out_n_a(0xF9)
    a.ld_a_b(); a.ld_mem_a(V_SFX1_T)
    a.ret()


def finalize_rom8k(a, tiles):
    a.pad_to(0x1000)
    a.db(tiles)
    a.pad_to(0x2000)
    return a.finish()


# =============================================================================
# GAME 1: PVSTAR.BIN — Casio PV-1000 Vertical Space Shooter (8 KiB Real ROM!)
# =============================================================================
def build_pvstar(tiles):
    a = Z80Asm(0x0000)
    emit_pv_prologue(a)

    SX     = V_USER + 0   # ship col (3..30)
    BX     = V_USER + 1   # laser col (0 = inactive)
    BY     = V_USER + 2   # laser row
    SCORE  = V_USER + 3
    LIVES  = V_USER + 4
    WAVE   = V_USER + 5
    ADIR   = V_USER + 6   # 0=right, 1=left
    AX0    = V_USER + 7   # formation left col
    AY0    = V_USER + 8   # formation top row
    EBX    = V_USER + 9   # enemy shot col (0 = inactive)
    EBY    = V_USER + 10  # enemy shot row
    ALIVE  = V_USER + 11  # 16 bytes: 2 rows x 8 aliens (1=alive, 0=dead)
    NLEFT  = V_USER + 27

    a.label("game_init")
    a.ld_a_n(16); a.ld_mem_a(SX)
    a.xor_a(); a.ld_mem_a(BX); a.ld_mem_a(EBX); a.ld_mem_a(SCORE)
    a.ld_a_n(3); a.ld_mem_a(LIVES)
    a.ld_a_n(1); a.ld_mem_a(WAVE)

    a.label("wave_init")
    a.call("pv_cls")
    # Draw HUD row 0 and divider row 1
    a.ld_hl_nn("str_hdr"); a.ld_b_n(2); a.ld_c_n(0); a.call("pv_puts")
    a.ld_b_n(2)
    a.label("bar_lp")
    a.ld_a_n(T_BAR); a.ld_c_n(1); a.call("pv_put")
    a.inc_b(); a.ld_a_b(); a.cp_n(32); a.jr_nz("bar_lp")
    # Sprinkle colorful starfield
    a.ld_d_n(18)
    a.label("star_lp")
    a.push_de()
    a.call("pv_rng"); a.and_n(0x1B); a.add_a_n(3); a.ld_b_a()
    a.call("pv_rng"); a.and_n(0x0F); a.add_a_n(4); a.ld_c_a()
    a.ld_a_n(T_STAR); a.call("pv_put")
    a.pop_de(); a.dec_d(); a.jr_nz("star_lp")
    # Reset 16 aliens
    a.ld_a_n(6); a.ld_mem_a(AX0)
    a.ld_a_n(4); a.ld_mem_a(AY0)
    a.xor_a(); a.ld_mem_a(ADIR); a.ld_mem_a(BX); a.ld_mem_a(EBX)
    a.ld_hl_nn(ALIVE); a.ld_b_n(16); a.ld_a_n(1)
    a.label("al_init")
    a.ld_hl_a(); a.inc_hl(); a.djnz("al_init")
    a.ld_a_n(16); a.ld_mem_a(NLEFT)
    # Wave start chime
    a.ld_a_n(36); a.ld_b_n(10); a.call("pv_sfx0")

    # Main 60 Hz Loop
    a.label("loop")
    a.call("pv_waitvb")

    # Background bass arpeggio on ch2 ($FA) every 12 frames!
    a.ld_a_mem(V_TICK); a.and_n(0x0F); a.jr_nz("no_mus")
    a.ld_a_mem(V_MUS_I); a.inc_a(); a.and_n(0x07); a.ld_mem_a(V_MUS_I)
    a.ld_hl_nn("bass_tbl"); a.ld_d_n(0); a.ld_e_a(); a.add_hl_de()
    a.ld_a_hl(); a.out_n_a(0xFA)
    a.label("no_mus")

    # Update HUD (score, wave, hearts)
    a.ld_a_mem(SCORE); a.ld_b_n(9); a.ld_c_n(0); a.call("pv_putdec2")
    a.ld_a_mem(WAVE);  a.ld_b_n(18); a.ld_c_n(0); a.call("pv_putdec2")
    a.ld_a_mem(LIVES); a.ld_d_a(); a.ld_b_n(26)
    a.label("hrt_lp")
    a.ld_a_n(T_SPACE); a.ld_e_a()
    a.ld_a_d(); a.or_a(); a.jr_z("hrt_wr")
    a.dec_d(); a.ld_a_n(T_HEART); a.ld_e_a()
    a.label("hrt_wr")
    a.ld_a_e(); a.ld_c_n(0); a.call("pv_put")
    a.inc_b(); a.ld_a_b(); a.cp_n(29); a.jr_nz("hrt_lp")

    # Erase old ship
    a.ld_a_mem(SX); a.ld_b_a(); a.ld_c_n(22); a.ld_a_n(T_SPACE); a.call("pv_put")

    # Move ship every 2 frames
    a.ld_a_mem(V_TICK); a.and_n(1); a.jr_nz("no_mv")
    a.ld_a_mem(V_P1); a.ld_e_a()
    a.bit_a(2); a.jr_z("chk_r")  # Left
    a.ld_a_mem(SX); a.cp_n(3); a.jr_z("chk_r")
    a.dec_a(); a.ld_mem_a(SX)
    a.label("chk_r")
    a.ld_a_e(); a.bit_a(1); a.jr_z("no_mv")  # Right
    a.ld_a_mem(SX); a.cp_n(30); a.jr_z("no_mv")
    a.inc_a(); a.ld_mem_a(SX)
    a.label("no_mv")

    # Fire player laser (F1 or F2)
    a.ld_a_mem(V_P1); a.and_n(0x30); a.jr_z("no_fire")
    a.ld_a_mem(BX); a.or_a(); a.jr_nz("no_fire")
    a.ld_a_mem(SX); a.ld_mem_a(BX)
    a.ld_a_n(21); a.ld_mem_a(BY)
    a.ld_a_n(50); a.ld_b_n(5); a.call("pv_sfx0")
    a.label("no_fire")

    # Draw ship
    a.ld_a_mem(SX); a.ld_b_a(); a.ld_c_n(22); a.ld_a_n(T_SHIP); a.call("pv_put")

    # Update player laser
    a.ld_a_mem(BX); a.or_a(); a.jp_z("upd_eb")
    a.ld_b_a(); a.ld_a_mem(BY); a.ld_c_a(); a.ld_a_n(T_SPACE); a.call("pv_put")
    a.ld_a_mem(BY); a.dec_a(); a.ld_mem_a(BY)
    a.cp_n(2); a.jr_nc("las_chk")
    a.xor_a(); a.ld_mem_a(BX); a.jp("upd_eb")
    a.label("las_chk")
    # Check hit against 16 aliens
    a.ld_hl_nn(ALIVE); a.ld_d_n(0)  # D = index 0..15
    a.label("hit_lp")
    a.ld_a_hl(); a.or_a(); a.jr_z("hit_nx")
    # Alien col = AX0 + (D&7)*2, row = AY0 + (D>=8 ? 2 : 0)
    a.ld_a_d(); a.and_n(7); a.add_a_a(); a.ld_c_a()
    a.ld_a_mem(AX0); a.add_a_c(); a.ld_b_a()
    a.ld_a_mem(BX); a.cp_b(); a.jr_nz("hit_nx")
    a.ld_a_mem(AY0); a.ld_c_a()
    a.ld_a_d(); a.cp_n(8); a.jr_c("hit_r0")
    a.ld_a_c(); a.add_a_n(2); a.ld_c_a()
    a.label("hit_r0")
    a.ld_a_mem(BY); a.cp_c(); a.jr_nz("hit_nx")
    # HIT!
    a.ld_hl_ind_n(0)
    a.ld_a_n(T_EXPLODE); a.call("pv_put")
    a.xor_a(); a.ld_mem_a(BX)
    a.ld_a_mem(SCORE); a.inc_a(); a.cp_n(100); a.jr_c("sc_ok"); a.ld_a_n(99); a.label("sc_ok")
    a.ld_mem_a(SCORE)
    a.ld_a_n(20); a.ld_b_n(8); a.call("pv_sfx1")
    a.ld_a_mem(NLEFT); a.dec_a(); a.ld_mem_a(NLEFT)
    a.jr_nz("upd_eb")
    a.ld_a_mem(WAVE); a.inc_a(); a.ld_mem_a(WAVE)
    a.jp("wave_init")
    a.label("hit_nx")
    a.inc_hl(); a.inc_d(); a.ld_a_d(); a.cp_n(16); a.jr_nz("hit_lp")
    # Draw laser
    a.ld_a_mem(BX); a.ld_b_a(); a.ld_a_mem(BY); a.ld_c_a(); a.ld_a_n(T_LASER); a.call("pv_put")

    # Update enemy shot every 3 frames
    a.label("upd_eb")
    a.ld_a_mem(V_TICK); a.and_n(3); a.jr_nz("upd_al")
    a.ld_a_mem(EBX); a.or_a(); a.jr_nz("eb_mv")
    # Spawn new enemy shot from a random alive alien
    a.call("pv_rng"); a.and_n(15); a.ld_d_a()
    a.ld_hl_nn(ALIVE); a.ld_b_n(0); a.ld_c_a(); a.add_hl_bc()
    a.ld_a_hl(); a.or_a(); a.jr_z("upd_al")
    a.ld_a_d(); a.and_n(7); a.add_a_a(); a.ld_c_a()
    a.ld_a_mem(AX0); a.add_a_c(); a.ld_mem_a(EBX)
    a.ld_a_mem(AY0); a.add_a_n(3); a.ld_mem_a(EBY)
    a.jr("upd_al")
    a.label("eb_mv")
    a.ld_b_a(); a.ld_a_mem(EBY); a.ld_c_a(); a.ld_a_n(T_SPACE); a.call("pv_put")
    a.ld_a_mem(EBY); a.inc_a(); a.ld_mem_a(EBY)
    a.cp_n(23); a.jr_c("eb_hit")
    a.xor_a(); a.ld_mem_a(EBX); a.jr("upd_al")
    a.label("eb_hit")
    a.cp_n(22); a.jr_nz("eb_drw")
    a.ld_a_mem(EBX); a.ld_b_a(); a.ld_a_mem(SX); a.cp_b(); a.jr_nz("eb_drw")
    # Player hit!
    a.xor_a(); a.ld_mem_a(EBX)
    a.ld_a_n(10); a.ld_b_n(14); a.call("pv_sfx1")
    a.ld_a_mem(LIVES); a.dec_a(); a.ld_mem_a(LIVES)
    a.jr_nz("upd_al")
    a.jp("game_init")
    a.label("eb_drw")
    a.ld_a_mem(EBX); a.ld_b_a(); a.ld_a_mem(EBY); a.ld_c_a(); a.ld_a_n(T_EPLASMA); a.call("pv_put")

    # March alien formation every 16 frames
    a.label("upd_al")
    a.ld_a_mem(V_TICK); a.and_n(15); a.jp_nz("loop")
    # Erase old formation
    a.call("erase_aliens")
    a.ld_a_mem(ADIR); a.or_a(); a.jr_nz("al_left")
    a.ld_a_mem(AX0); a.inc_a(); a.ld_mem_a(AX0)
    a.cp_n(15); a.jr_c("al_draw")
    a.ld_a_n(1); a.ld_mem_a(ADIR)
    a.ld_a_mem(AY0); a.inc_a(); a.cp_n(18); a.jr_c("ay_ok1"); a.ld_a_n(4); a.label("ay_ok1"); a.ld_mem_a(AY0)
    a.jr("al_draw")
    a.label("al_left")
    a.ld_a_mem(AX0); a.dec_a(); a.ld_mem_a(AX0)
    a.cp_n(3); a.jr_nc("al_draw")
    a.xor_a(); a.ld_mem_a(ADIR)
    a.ld_a_mem(AY0); a.inc_a(); a.cp_n(18); a.jr_c("ay_ok2"); a.ld_a_n(4); a.label("ay_ok2"); a.ld_mem_a(AY0)
    a.label("al_draw")
    a.call("draw_aliens")
    a.jp("loop")

    a.label("erase_aliens")
    a.ld_d_n(0)
    a.label("ea_lp")
    a.ld_a_d(); a.and_n(7); a.add_a_a(); a.ld_c_a()
    a.ld_a_mem(AX0); a.add_a_c(); a.ld_b_a()
    a.ld_a_mem(AY0); a.ld_c_a()
    a.ld_a_d(); a.cp_n(8); a.jr_c("ea_r0"); a.inc_c(); a.inc_c(); a.label("ea_r0")
    a.ld_a_n(T_SPACE); a.call("pv_put")
    a.inc_d(); a.ld_a_d(); a.cp_n(16); a.jr_nz("ea_lp")
    a.ret()

    a.label("draw_aliens")
    a.ld_hl_nn(ALIVE); a.ld_d_n(0)
    a.label("da_lp")
    a.ld_a_hl(); a.or_a(); a.jr_z("da_nx")
    a.ld_a_d(); a.and_n(7); a.add_a_a(); a.ld_c_a()
    a.ld_a_mem(AX0); a.add_a_c(); a.ld_b_a()
    a.ld_a_mem(AY0); a.ld_c_a()
    a.ld_a_n(T_ALIEN1); a.ld_e_a()
    a.ld_a_d(); a.cp_n(8); a.jr_c("da_r0")
    a.inc_c(); a.inc_c(); a.ld_a_n(T_ALIEN2); a.ld_e_a()
    a.label("da_r0")
    a.ld_a_e(); a.call("pv_put")
    a.label("da_nx")
    a.inc_hl(); a.inc_d(); a.ld_a_d(); a.cp_n(16); a.jr_nz("da_lp")
    a.ret()

    a.label("str_hdr"); a.pv_str("PVSTAR 00  WV 01  HP")
    a.label("bass_tbl"); a.db(12, 16, 20, 16, 14, 18, 22, 18)
    return finalize_rom8k(a, tiles)


# =============================================================================
# GAME 2: PVDIG.BIN — Casio PV-1000 Emerald Digger (Dig Dug-style, 8 KiB ROM!)
# =============================================================================
def build_pvdig(tiles):
    a = Z80Asm(0x0000)
    emit_pv_prologue(a)

    PX     = V_USER + 0
    PY     = V_USER + 1
    PDIR   = V_USER + 2   # 0=R, 1=L, 2=U, 3=D
    SCORE  = V_USER + 3
    LIVES  = V_USER + 4
    GEMS   = V_USER + 5
    MX1    = V_USER + 6
    MY1    = V_USER + 7
    MA1    = V_USER + 8   # alive flag
    MX2    = V_USER + 9
    MY2    = V_USER + 10
    MA2    = V_USER + 11
    PUMPX  = V_USER + 12
    PUMPY  = V_USER + 13
    PUMPT  = V_USER + 14

    a.label("game_init")
    a.xor_a(); a.ld_mem_a(SCORE)
    a.ld_a_n(3); a.ld_mem_a(LIVES)

    a.label("lvl_init")
    a.call("pv_cls")
    a.ld_hl_nn("str_dig"); a.ld_b_n(2); a.ld_c_n(0); a.call("pv_puts")
    # Fill cavern rows 2..23 cols 2..31 with dirt!
    a.ld_c_n(2)
    a.label("df_r")
    a.ld_b_n(2)
    a.label("df_c")
    a.ld_a_n(T_DIRT); a.call("pv_put")
    a.inc_b(); a.ld_a_b(); a.cp_n(32); a.jr_nz("df_c")
    a.inc_c(); a.ld_a_c(); a.cp_n(24); a.jr_nz("df_r")

    # Carve central spawn tunnel (row 12, cols 13..20)
    a.ld_b_n(13); a.ld_c_n(12)
    a.label("tun1")
    a.ld_a_n(T_SPACE); a.call("pv_put")
    a.inc_b(); a.ld_a_b(); a.cp_n(21); a.jr_nz("tun1")
    # Carve monster tunnels (row 5 cols 5..12, row 18 cols 21..28)
    a.ld_b_n(5); a.ld_c_n(5)
    a.label("tun2")
    a.ld_a_n(T_SPACE); a.call("pv_put")
    a.inc_b(); a.ld_a_b(); a.cp_n(13); a.jr_nz("tun2")
    a.ld_b_n(21); a.ld_c_n(18)
    a.label("tun3")
    a.ld_a_n(T_SPACE); a.call("pv_put")
    a.inc_b(); a.ld_a_b(); a.cp_n(29); a.jr_nz("tun3")

    # Place 10 sparkling gems (using PCG RAM tile $E0!) & 4 rocks
    a.ld_d_n(10); a.ld_a_n(10); a.ld_mem_a(GEMS)
    a.label("gem_lp")
    a.push_de()
    a.call("pv_rng"); a.and_n(0x1B); a.add_a_n(3); a.ld_b_a()
    a.call("pv_rng"); a.and_n(0x0F); a.add_a_n(4); a.ld_c_a()
    a.ld_a_n(T_PCG0); a.call("pv_put")
    a.pop_de(); a.dec_d(); a.jr_nz("gem_lp")

    a.ld_b_n(9);  a.ld_c_n(3);  a.ld_a_n(T_ROCK); a.call("pv_put")
    a.ld_b_n(24); a.ld_c_n(4);  a.ld_a_n(T_ROCK); a.call("pv_put")
    a.ld_b_n(15); a.ld_c_n(8);  a.ld_a_n(T_ROCK); a.call("pv_put")
    a.ld_b_n(27); a.ld_c_n(12); a.ld_a_n(T_ROCK); a.call("pv_put")

    a.ld_a_n(16); a.ld_mem_a(PX); a.ld_a_n(12); a.ld_mem_a(PY)
    a.xor_a(); a.ld_mem_a(PDIR); a.ld_mem_a(PUMPT)
    a.ld_a_n(7);  a.ld_mem_a(MX1); a.ld_a_n(5);  a.ld_mem_a(MY1); a.ld_a_n(1); a.ld_mem_a(MA1)
    a.ld_a_n(25); a.ld_mem_a(MX2); a.ld_a_n(18); a.ld_mem_a(MY2); a.ld_a_n(1); a.ld_mem_a(MA2)
    a.ld_a_n(40); a.ld_b_n(10); a.call("pv_sfx0")

    a.label("dig_lp")
    a.call("pv_waitvb")

    # Shimmer PCG RAM tile $E0 ($BC00) blue plane every 16 frames!
    a.ld_a_mem(V_TICK); a.and_n(15); a.jr_nz("no_sh")
    a.ld_a_mem(PCG_BASE + 25); a.xor_n(0x3C); a.ld_mem_a(PCG_BASE + 25)
    a.ld_a_mem(PCG_BASE + 26); a.xor_n(0x18); a.ld_mem_a(PCG_BASE + 26)
    a.label("no_sh")

    # Adventure bassline on ch2 ($FA)
    a.ld_a_mem(V_TICK); a.and_n(0x0F); a.jr_nz("no_dm")
    a.ld_a_mem(V_MUS_I); a.inc_a(); a.and_n(7); a.ld_mem_a(V_MUS_I)
    a.ld_hl_nn("dig_mus"); a.ld_d_n(0); a.ld_e_a(); a.add_hl_de()
    a.ld_a_hl(); a.out_n_a(0xFA)
    a.label("no_dm")

    # HUD
    a.ld_a_mem(SCORE); a.ld_b_n(8);  a.ld_c_n(0); a.call("pv_putdec2")
    a.ld_a_mem(GEMS);  a.ld_b_n(17); a.ld_c_n(0); a.call("pv_putdec2")
    a.ld_a_mem(LIVES); a.ld_b_n(26); a.ld_c_n(0); a.call("pv_putdec2")

    # Clear active pump beam
    a.ld_a_mem(PUMPT); a.or_a(); a.jr_z("no_pmp")
    a.dec_a(); a.ld_mem_a(PUMPT); a.jr_nz("no_pmp")
    a.ld_a_mem(PUMPX); a.ld_b_a(); a.ld_a_mem(PUMPY); a.ld_c_a()
    a.ld_a_n(T_SPACE); a.call("pv_put")
    a.label("no_pmp")

    # Player move every 5 frames
    a.ld_a_mem(V_TICK); a.and_n(3); a.jp_nz("mv_mon")
    a.ld_a_mem(PX); a.ld_b_a(); a.ld_a_mem(PY); a.ld_c_a()
    a.ld_d_a()  # D=oldY
    a.ld_a_mem(V_P1); a.ld_e_a()
    a.bit_a(4); a.jp_nz("do_pump")
    a.bit_a(5); a.jp_nz("do_pump")
    # Directions: b0=D, b1=R, b2=L, b3=U
    a.ld_a_e(); a.bit_a(1); a.jr_z("dg_l")
    a.ld_a_b(); a.cp_n(31); a.jr_z("dg_l"); a.inc_b(); a.xor_a(); a.ld_mem_a(PDIR); a.jr("dg_try")
    a.label("dg_l")
    a.ld_a_e(); a.bit_a(2); a.jr_z("dg_u")
    a.ld_a_b(); a.cp_n(2); a.jr_z("dg_u"); a.dec_b(); a.ld_a_n(1); a.ld_mem_a(PDIR); a.jr("dg_try")
    a.label("dg_u")
    a.ld_a_e(); a.bit_a(3); a.jr_z("dg_d")
    a.ld_a_c(); a.cp_n(2); a.jr_z("dg_d"); a.dec_c(); a.ld_a_n(2); a.ld_mem_a(PDIR); a.jr("dg_try")
    a.label("dg_d")
    a.ld_a_e(); a.bit_a(0); a.jp_z("dg_drw")
    a.ld_a_c(); a.cp_n(23); a.jp_z("dg_drw"); a.inc_c(); a.ld_a_n(3); a.ld_mem_a(PDIR)

    a.label("dg_try")
    a.call("pv_get"); a.cp_n(T_ROCK); a.jp_z("dg_drw")
    a.push_af()
    # Erase old player pos
    a.push_bc()
    a.ld_a_mem(PX); a.ld_b_a(); a.ld_a_mem(PY); a.ld_c_a()
    a.ld_a_n(T_SPACE); a.call("pv_put")
    a.pop_bc()
    a.ld_a_b(); a.ld_mem_a(PX); a.ld_a_c(); a.ld_mem_a(PY)
    a.pop_af()
    a.cp_n(T_PCG0); a.jr_nz("chk_dirt")
    # Collected Gem!
    a.ld_a_mem(SCORE); a.add_a_n(5); a.cp_n(100); a.jr_c("ds_ok"); a.ld_a_n(99); a.label("ds_ok"); a.ld_mem_a(SCORE)
    a.ld_a_n(52); a.ld_b_n(7); a.call("pv_sfx0")
    a.ld_a_mem(GEMS); a.dec_a(); a.ld_mem_a(GEMS)
    a.jp_nz("dg_drw")
    a.jp("lvl_init")
    a.label("chk_dirt")
    a.cp_n(T_DIRT); a.jp_nz("dg_drw")
    a.ld_a_n(28); a.ld_b_n(2); a.call("pv_sfx0")
    a.jp("dg_drw")

    # Pump attack in facing direction
    a.label("do_pump")
    a.ld_a_mem(PDIR)
    a.cp_n(0); a.jr_nz("pm_l"); a.ld_a_b(); a.cp_n(31); a.jp_z("dg_drw"); a.inc_b(); a.jr("pm_go")
    a.label("pm_l")
    a.cp_n(1); a.jr_nz("pm_u"); a.ld_a_b(); a.cp_n(2);  a.jp_z("dg_drw"); a.dec_b(); a.jr("pm_go")
    a.label("pm_u")
    a.cp_n(2); a.jr_nz("pm_d"); a.ld_a_c(); a.cp_n(2);  a.jp_z("dg_drw"); a.dec_c(); a.jr("pm_go")
    a.label("pm_d")
    a.ld_a_c(); a.cp_n(23); a.jp_z("dg_drw"); a.inc_c()
    a.label("pm_go")
    a.ld_a_b(); a.ld_mem_a(PUMPX); a.ld_a_c(); a.ld_mem_a(PUMPY)
    a.ld_a_n(6); a.ld_mem_a(PUMPT)
    a.ld_a_n(T_PUMP); a.call("pv_put")
    a.ld_a_n(44); a.ld_b_n(4); a.call("pv_sfx1")
    # Check monster 1 & 2 hit
    a.ld_a_mem(MA1); a.or_a(); a.jr_z("pm_m2")
    a.ld_a_mem(MX1); a.cp_b(); a.jr_nz("pm_m2")
    a.ld_a_mem(MY1); a.cp_c(); a.jr_nz("pm_m2")
    a.xor_a(); a.ld_mem_a(MA1)
    a.ld_a_mem(SCORE); a.add_a_n(10); a.cp_n(100); a.jr_c("m1s"); a.ld_a_n(99); a.label("m1s"); a.ld_mem_a(SCORE)
    a.ld_a_n(18); a.ld_b_n(10); a.call("pv_sfx1")
    a.label("pm_m2")
    a.ld_a_mem(MA2); a.or_a(); a.jr_z("dg_drw")
    a.ld_a_mem(MX2); a.cp_b(); a.jr_nz("dg_drw")
    a.ld_a_mem(MY2); a.cp_c(); a.jr_nz("dg_drw")
    a.xor_a(); a.ld_mem_a(MA2)
    a.ld_a_mem(SCORE); a.add_a_n(10); a.cp_n(100); a.jr_c("m2s"); a.ld_a_n(99); a.label("m2s"); a.ld_mem_a(SCORE)
    a.ld_a_n(18); a.ld_b_n(10); a.call("pv_sfx1")

    a.label("dg_drw")
    a.ld_a_mem(PX); a.ld_b_a(); a.ld_a_mem(PY); a.ld_c_a(); a.ld_a_n(T_DIGGER); a.call("pv_put")

    # Chase monsters every 16 frames
    a.label("mv_mon")
    a.ld_a_mem(V_TICK); a.and_n(15); a.jp_nz("dig_lp")
    a.ld_hl_nn(MX1); a.call("step_mon")
    a.ld_hl_nn(MX2); a.call("step_mon")
    a.jp("dig_lp")

    # step_mon: HL -> [mx, my, alive]
    a.label("step_mon")
    a.push_hl(); a.inc_hl(); a.inc_hl(); a.ld_a_hl(); a.pop_hl()
    a.or_a(); a.ret_z()
    a.ld_b_hl(); a.inc_hl(); a.ld_c_hl(); a.dec_hl()
    a.push_hl()
    a.ld_a_n(T_SPACE); a.call("pv_put")
    a.ld_a_mem(PX); a.cp_b(); a.jr_z("sm_y")
    a.jr_c("sm_l"); a.inc_b(); a.jr("sm_chk")
    a.label("sm_l"); a.dec_b(); a.jr("sm_chk")
    a.label("sm_y")
    a.ld_a_mem(PY); a.cp_c(); a.jr_z("sm_chk")
    a.jr_c("sm_u"); a.inc_c(); a.jr("sm_chk")
    a.label("sm_u"); a.dec_c()
    a.label("sm_chk")
    a.pop_hl(); a.ld_hl_b(); a.inc_hl(); a.ld_hl_c()
    a.ld_a_n(T_MONSTER); a.call("pv_put")
    # Hit player?
    a.ld_a_mem(PX); a.cp_b(); a.ret_nz()
    a.ld_a_mem(PY); a.cp_c(); a.ret_nz()
    a.ld_a_n(8); a.ld_b_n(15); a.call("pv_sfx1")
    a.ld_a_mem(LIVES); a.dec_a(); a.ld_mem_a(LIVES)
    a.jp_z("game_init")
    a.ld_a_n(16); a.ld_mem_a(PX); a.ld_a_n(12); a.ld_mem_a(PY)
    a.ret()

    a.label("str_dig"); a.pv_str("PVDIG 00  GEM 10  HP 03")
    a.label("dig_mus"); a.db(20, 24, 27, 24, 22, 25, 29, 25)
    return finalize_rom8k(a, tiles)


# =============================================================================
# GAME 3: PVDUEL.BIN — Casio PV-1000 1P/2P [NET2P] Cyber Tank Arena (8 KiB!)
# =============================================================================
def build_pvduel(tiles):
    a = Z80Asm(0x0000)
    emit_pv_prologue(a)

    P1X  = V_USER + 0;  P1Y  = V_USER + 1;  P1D  = V_USER + 2;  P1S  = V_USER + 3
    P2X  = V_USER + 4;  P2Y  = V_USER + 5;  P2D  = V_USER + 6;  P2S  = V_USER + 7
    B1X  = V_USER + 8;  B1Y  = V_USER + 9;  B1D  = V_USER + 10
    B2X  = V_USER + 11; B2Y  = V_USER + 12; B2D  = V_USER + 13
    H2P  = V_USER + 14  # becomes 1 as soon as P2 presses any button!

    a.label("game_init")
    a.xor_a(); a.ld_mem_a(P1S); a.ld_mem_a(P2S); a.ld_mem_a(H2P)

    a.label("rnd_init")
    a.call("pv_cls")
    a.ld_hl_nn("str_duel"); a.ld_b_n(2); a.ld_c_n(0); a.call("pv_puts")
    # Draw Steel outer border (rows 1..23, cols 2..31)
    a.ld_b_n(2)
    a.label("b_tb")
    a.ld_a_n(T_STEEL); a.ld_c_n(1); a.call("pv_put")
    a.ld_a_n(T_STEEL); a.ld_c_n(23); a.call("pv_put")
    a.inc_b(); a.ld_a_b(); a.cp_n(32); a.jr_nz("b_tb")
    a.ld_c_n(2)
    a.label("b_lr")
    a.ld_a_n(T_STEEL); a.ld_b_n(2); a.call("pv_put")
    a.ld_a_n(T_STEEL); a.ld_b_n(31); a.call("pv_put")
    a.inc_c(); a.ld_a_c(); a.cp_n(23); a.jr_nz("b_lr")

    # Destructible brick arena cover blocks!
    a.ld_c_n(6)
    a.label("brk1")
    a.ld_a_n(T_BRICK); a.ld_b_n(11); a.call("pv_put")
    a.ld_a_n(T_BRICK); a.ld_b_n(22); a.call("pv_put")
    a.inc_c(); a.ld_a_c(); a.cp_n(11); a.jr_nz("brk1")
    a.ld_c_n(14)
    a.label("brk2")
    a.ld_a_n(T_BRICK); a.ld_b_n(11); a.call("pv_put")
    a.ld_a_n(T_BRICK); a.ld_b_n(22); a.call("pv_put")
    a.inc_c(); a.ld_a_c(); a.cp_n(19); a.jr_nz("brk2")
    a.ld_b_n(15)
    a.label("brk3")
    a.ld_a_n(T_STEEL); a.ld_c_n(12); a.call("pv_put")
    a.inc_b(); a.ld_a_b(); a.cp_n(19); a.jr_nz("brk3")

    a.ld_a_n(5);  a.ld_mem_a(P1X); a.ld_a_n(12); a.ld_mem_a(P1Y); a.ld_a_n(1); a.ld_mem_a(P1D)
    a.ld_a_n(28); a.ld_mem_a(P2X); a.ld_a_n(12); a.ld_mem_a(P2Y); a.ld_a_n(3); a.ld_mem_a(P2D)
    a.xor_a(); a.ld_mem_a(B1X); a.ld_mem_a(B2X)
    a.ld_a_n(42); a.ld_b_n(8); a.call("pv_sfx0")

    a.label("duel_lp")
    a.call("pv_waitvb")
    # Update HUD scores
    a.ld_a_mem(P1S); a.ld_b_n(10); a.ld_c_n(0); a.call("pv_putdec2")
    a.ld_a_mem(P2S); a.ld_b_n(24); a.ld_c_n(0); a.call("pv_putdec2")

    # Detect human P2 automatically!
    a.ld_a_mem(V_P2); a.or_a(); a.jr_z("no_h2p")
    a.ld_a_n(1); a.ld_mem_a(H2P)
    a.label("no_h2p")

    # Battle bass pulse on ch2
    a.ld_a_mem(V_TICK); a.and_n(0x0F); a.jr_nz("no_dmus")
    a.ld_a_mem(V_MUS_I); a.inc_a(); a.and_n(3); a.ld_mem_a(V_MUS_I)
    a.ld_hl_nn("duel_mus"); a.ld_d_n(0); a.ld_e_a(); a.add_hl_de()
    a.ld_a_hl(); a.out_n_a(0xFA)
    a.label("no_dmus")

    # Move tanks every 4 frames
    a.ld_a_mem(V_TICK); a.and_n(3); a.jp_nz("upd_b")

    # --- P1 Tank ---
    a.ld_a_mem(V_P1); a.ld_e_a()
    a.ld_hl_nn(P1X); a.ld_d_n(T_TANK1); a.call("move_tank")
    a.ld_a_mem(V_P1); a.and_n(0x30); a.jr_z("do_p2")
    a.ld_a_mem(B1X); a.or_a(); a.jr_nz("do_p2")
    a.ld_a_mem(P1X); a.ld_mem_a(B1X)
    a.ld_a_mem(P1Y); a.ld_mem_a(B1Y)
    a.ld_a_mem(P1D); a.ld_mem_a(B1D)
    a.ld_a_n(50); a.ld_b_n(5); a.call("pv_sfx0")

    # --- P2 Tank (Human if H2P==1, else smart AI!) ---
    a.label("do_p2")
    a.ld_a_mem(H2P); a.or_a(); a.jr_nz("p2_hum")
    # Smart AI: align Y with P1, face P1, shoot!
    a.ld_e_n(0)
    a.ld_a_mem(P1Y); a.ld_b_a(); a.ld_a_mem(P2Y); a.cp_b(); a.jr_z("ai_f")
    a.jr_c("ai_d"); a.ld_e_n(0x08); a.jr("p2_mv")  # Up
    a.label("ai_d"); a.ld_e_n(0x01); a.jr("p2_mv") # Down
    a.label("ai_f")
    a.ld_e_n(0x14)  # Left + Fire!
    a.jr("p2_mv")
    a.label("p2_hum")
    a.ld_a_mem(V_P2); a.ld_e_a()
    a.label("p2_mv")
    a.push_de()
    a.ld_hl_nn(P2X); a.ld_d_n(T_TANK2); a.call("move_tank")
    a.pop_de()
    a.ld_a_e(); a.and_n(0x30); a.jr_z("upd_b")
    a.ld_a_mem(B2X); a.or_a(); a.jr_nz("upd_b")
    a.ld_a_mem(P2X); a.ld_mem_a(B2X)
    a.ld_a_mem(P2Y); a.ld_mem_a(B2Y)
    a.ld_a_mem(P2D); a.ld_mem_a(B2D)
    a.ld_a_n(44); a.ld_b_n(5); a.call("pv_sfx1")

    # --- Bullets every 2 frames ---
    a.label("upd_b")
    a.ld_a_mem(V_TICK); a.and_n(1); a.jp_nz("duel_lp")
    a.ld_hl_nn(B1X); a.ld_d_n(1); a.call("step_bullet")
    a.ld_hl_nn(B2X); a.ld_d_n(2); a.call("step_bullet")
    a.jp("duel_lp")

    # move_tank: HL=[x,y,dir], E=pad(b0=D,b1=R,b2=L,b3=U), D=base_tile
    a.label("move_tank")
    a.push_hl(); a.push_de()
    a.ld_b_hl(); a.inc_hl(); a.ld_c_hl(); a.inc_hl(); a.ld_a_hl()
    a.push_af()  # old dir
    # Erase old tank
    a.ld_a_n(T_SPACE); a.call("pv_put")
    a.pop_af(); a.ld_h_a()  # H = dir
    a.ld_a_e(); a.bit_a(3); a.jr_z("mt_r"); a.ld_h_n(0); a.dec_c(); a.jr("mt_chk")
    a.label("mt_r")
    a.ld_a_e(); a.bit_a(1); a.jr_z("mt_d"); a.ld_h_n(1); a.inc_b(); a.jr("mt_chk")
    a.label("mt_d")
    a.ld_a_e(); a.bit_a(0); a.jr_z("mt_l"); a.ld_h_n(2); a.inc_c(); a.jr("mt_chk")
    a.label("mt_l")
    a.ld_a_e(); a.bit_a(2); a.jr_z("mt_stay"); a.ld_h_n(3); a.dec_b()
    a.label("mt_chk")
    a.push_hl()
    a.call("pv_get")
    a.pop_hl()
    a.cp_n(T_SPACE); a.jr_z("mt_ok")
    # Blocked -> revert B,C from saved HL
    a.pop_de(); a.pop_hl(); a.push_hl(); a.push_de()
    a.ld_b_hl(); a.inc_hl(); a.ld_c_hl()
    a.label("mt_ok")
    a.ld_a_h()  # dir
    a.pop_de(); a.pop_hl()
    a.ld_hl_b(); a.inc_hl(); a.ld_hl_c(); a.inc_hl(); a.ld_hl_a()
    a.add_a_d(); a.call("pv_put")
    a.ret()
    a.label("mt_stay")
    a.ld_a_h(); a.pop_de(); a.pop_hl()
    a.add_a_d(); a.call("pv_put")
    a.ret()

    # step_bullet: HL=[bx,by,bd], D=owner(1 or 2)
    a.label("step_bullet")
    a.ld_a_hl(); a.or_a(); a.ret_z()
    a.push_hl(); a.push_de()
    a.ld_b_hl(); a.inc_hl(); a.ld_c_hl(); a.inc_hl(); a.ld_a_hl(); a.ld_e_a()
    # Erase old bullet if it's currently T_SHELL
    a.call("pv_get"); a.cp_n(T_SHELL); a.jr_nz("sb_mv")
    a.ld_a_n(T_SPACE); a.call("pv_put")
    a.label("sb_mv")
    a.ld_a_e()
    a.cp_n(0); a.jr_nz("sb_r"); a.dec_c(); a.jr("sb_hit")
    a.label("sb_r"); a.cp_n(1); a.jr_nz("sb_d"); a.inc_b(); a.jr("sb_hit")
    a.label("sb_d"); a.cp_n(2); a.jr_nz("sb_l"); a.inc_c(); a.jr("sb_hit")
    a.label("sb_l"); a.dec_b()
    a.label("sb_hit")
    a.call("pv_get")
    a.cp_n(T_SPACE); a.jr_z("sb_drw")
    a.cp_n(T_BRICK); a.jr_nz("sb_tk")
    # Destroy brick!
    a.ld_a_n(T_SPACE); a.call("pv_put")
    a.ld_a_n(22); a.ld_b_n(5); a.call("pv_sfx1")
    a.jr("sb_kill")
    a.label("sb_tk")
    a.cp_n(T_TANK1); a.jr_c("sb_kill")
    a.cp_n(T_TANK2 + 4); a.jr_nc("sb_kill")
    # Tank hit!
    a.ld_a_n(T_EXPLODE); a.call("pv_put")
    a.ld_a_n(12); a.ld_b_n(14); a.call("pv_sfx1")
    a.pop_de(); a.pop_hl(); a.ld_hl_ind_n(0)
    a.ld_a_d(); a.cp_n(1); a.jr_nz("p2_sc")
    a.ld_a_mem(P1S); a.inc_a(); a.ld_mem_a(P1S); a.jp("rnd_init")
    a.label("p2_sc")
    a.ld_a_mem(P2S); a.inc_a(); a.ld_mem_a(P2S); a.jp("rnd_init")
    a.label("sb_kill")
    a.pop_de(); a.pop_hl(); a.ld_hl_ind_n(0); a.ret()
    a.label("sb_drw")
    a.ld_a_n(T_SHELL); a.call("pv_put")
    a.pop_de(); a.pop_hl(); a.ld_hl_b(); a.inc_hl(); a.ld_hl_c(); a.ret()

    a.label("str_duel"); a.pv_str("PVDUEL P1:00  VS  P2:00")
    a.label("duel_mus"); a.db(14, 18, 16, 20)
    return finalize_rom8k(a, tiles)


def compile_io_vm():
    out_prefix = ROOT / "pv1000_io_vm_gen"
    cmd = [
        sys.executable, str(VMCC),
        str(ROOT / "pv1000_io_vm.c"),
        "-o", str(out_prefix),
        "--prefix", "PV_IO_VM",
        "--stack", "512",
    ]
    subprocess.run(cmd, check=True)
    code = (ROOT / "pv1000_io_vm_gen.code.bin").read_bytes()
    data = (ROOT / "pv1000_io_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "pv1000_io_vm_gen.h").read_text()

    total = len(code) + len(data)
    if total > 30720:
        raise RuntimeError(f"Arena overflow: {total} B > 30720 B!")

    nz = [i for i, b in enumerate(data) if b != 0]
    init_off = nz[0] if nz else 0
    init_end = (nz[-1] + 1) if nz else 1
    init_slice = data[init_off:init_end]

    lines = [
        "/* Auto-generated by tools/gen_pv1000_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        hdr_in.rstrip(),
        "",
        f"#define PV_IO_VM_DATA_INIT_OFF {init_off}u",
        f"#define PV_IO_VM_DATA_INIT_LEN {len(init_slice)}u",
        f"static const uint8_t pv_io_vm_code[{len(code)}] PROGMEM = {{",
    ]
    for i in range(0, len(code), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in code[i:i+16]) + ",")
    lines.append("};")
    lines.append(f"static const uint8_t pv_io_vm_data_init[{len(init_slice)}] PROGMEM = {{")
    for i in range(0, len(init_slice), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in init_slice[i:i+16]) + ",")
    lines.append("};")
    (ROOT / "pv1000_io_vm_gen.h").write_text("\n".join(lines) + "\n")
    for ext in (".code.bin", ".data.bin", ".map"):
        (ROOT / f"pv1000_io_vm_gen{ext}").unlink(missing_ok=True)
    print(f"Generated pv1000_io_vm_gen.h: code={len(code)} B, data={len(data)} B, init={len(init_slice)} B, total_arena={total} B / 30720 B")


def main():
    compile_io_vm()
    tiles = build_shared_tileset()
    for name, fn in [
        ("PVSTAR.BIN", build_pvstar),
        ("PVDIG.BIN",  build_pvdig),
        ("PVDUEL.BIN", build_pvduel),
    ]:
        rom = fn(tiles)
        out = ROOT / "default" / name
        out.write_bytes(rom)
        print(f"Generated default/{name}: {len(rom)} B")


if __name__ == "__main__":
    main()
