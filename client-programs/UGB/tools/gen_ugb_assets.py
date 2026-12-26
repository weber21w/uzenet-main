#!/usr/bin/env python3
"""
Generate authentic 32 KiB Game Boy (.GB) cartridges for UGB:
  - default/GBQUEST.GB : 1P Action-Adventure Dungeon Crawler (4-ch DMG music, OAM DMA, sprites)
  - default/GBLINK.GB  : 2P Game Boy Link Cable ($FF01/$FF02 + $0058) & Solo AI Star Arena
                         with LYC=16 STAT ($0048) raster-split scrolling starfield!
Both ROMs carry the valid Nintendo boot logo ($0104-$0133), valid header checksum ($014D),
and valid 16-bit global checksum ($014E-$014F).
"""
import pathlib
import struct

NINTENDO_LOGO = bytes([
    0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B,
    0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D,
    0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E,
    0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99,
    0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E, 0xEC, 0xCC,
    0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E,
])


class SM83Asm:
    """Minimal, exact Sharp SM83 (Game Boy) assembler."""

    def __init__(self, size=32768):
        self.buf = bytearray([0x00] * size)
        self.pc = 0
        self.labels = {}
        self.fixups = []  # (addr, kind, label)

    def org(self, addr):
        self.pc = addr

    def label(self, name):
        self.labels[name] = self.pc

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                for b in v:
                    self.buf[self.pc] = b & 0xFF
                    self.pc += 1
            else:
                self.buf[self.pc] = v & 0xFF
                self.pc += 1

    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((self.pc, "abs16", v))
                self.db(0, 0)
            else:
                self.db(v & 0xFF, (v >> 8) & 0xFF)

    def _imm16(self, v):
        if isinstance(v, str):
            self.fixups.append((self.pc, "abs16", v))
            self.db(0, 0)
        else:
            self.db(v & 0xFF, (v >> 8) & 0xFF)

    def _rel8(self, target):
        self.fixups.append((self.pc, "rel8", target))
        self.db(0)

    def finish(self):
        for addr, kind, name in self.fixups:
            if name not in self.labels:
                raise KeyError(f"Undefined label: {name}")
            tgt = self.labels[name]
            if kind == "abs16":
                self.buf[addr] = tgt & 0xFF
                self.buf[addr + 1] = (tgt >> 8) & 0xFF
            elif kind == "rel8":
                diff = tgt - (addr + 1)
                if diff < -128 or diff > 127:
                    raise ValueError(f"rel8 out of range to {name}: {diff} at 0x{addr:04X}")
                self.buf[addr] = diff & 0xFF
        return bytes(self.buf)

    # Core SM83 instructions
    def nop(self): self.db(0x00)
    def halt(self): self.db(0x76)
    def di(self): self.db(0xF3)
    def ei(self): self.db(0xFB)
    def ret(self): self.db(0xC9)
    def reti(self): self.db(0xD9)
    def ret_nz(self): self.db(0xC0)
    def ret_z(self): self.db(0xC8)
    def ret_nc(self): self.db(0xD0)
    def ret_c(self): self.db(0xD8)

    def jp(self, t): self.db(0xC3); self._imm16(t)
    def jp_nz(self, t): self.db(0xC2); self._imm16(t)
    def jp_z(self, t): self.db(0xCA); self._imm16(t)
    def jp_nc(self, t): self.db(0xD2); self._imm16(t)
    def jp_c(self, t): self.db(0xDA); self._imm16(t)
    def jr(self, t): self.db(0x18); self._rel8(t)
    def jr_nz(self, t): self.db(0x20); self._rel8(t)
    def jr_z(self, t): self.db(0x28); self._rel8(t)
    def jr_nc(self, t): self.db(0x30); self._rel8(t)
    def jr_c(self, t): self.db(0x38); self._rel8(t)
    def call(self, t): self.db(0xCD); self._imm16(t)
    def call_nz(self, t): self.db(0xC4); self._imm16(t)
    def call_z(self, t): self.db(0xCC); self._imm16(t)

    def push_bc(self): self.db(0xC5)
    def push_de(self): self.db(0xD5)
    def push_hl(self): self.db(0xE5)
    def push_af(self): self.db(0xF5)
    def pop_bc(self): self.db(0xC1)
    def pop_de(self): self.db(0xD1)
    def pop_hl(self): self.db(0xE1)
    def pop_af(self): self.db(0xF1)

    def ld_bc(self, v): self.db(0x01); self._imm16(v)
    def ld_de(self, v): self.db(0x11); self._imm16(v)
    def ld_hl(self, v): self.db(0x21); self._imm16(v)
    def ld_sp(self, v): self.db(0x31); self._imm16(v)

    def ld_b(self, v): self.db(0x06, v)
    def ld_c(self, v): self.db(0x0E, v)
    def ld_d(self, v): self.db(0x16, v)
    def ld_e(self, v): self.db(0x1E, v)
    def ld_h(self, v): self.db(0x26, v)
    def ld_l(self, v): self.db(0x2E, v)
    def ld_hl_ind_n(self, v): self.db(0x36, v)
    def ld_a(self, v): self.db(0x3E, v)

    def ld_r_r(self, dst, src):
        regs = {"b": 0, "c": 1, "d": 2, "e": 3, "h": 4, "l": 5, "(hl)": 6, "a": 7}
        self.db(0x40 | (regs[dst] << 3) | regs[src])

    def ld_hli_a(self): self.db(0x22)
    def ld_a_hli(self): self.db(0x2A)
    def ld_hld_a(self): self.db(0x32)
    def ld_a_hld(self): self.db(0x3A)
    def ld_de_a(self): self.db(0x12)
    def ld_a_de(self): self.db(0x1A)
    def ld_bc_a(self): self.db(0x02)
    def ld_a_bc(self): self.db(0x0A)
    def ld_a16_a(self, a): self.db(0xEA); self._imm16(a)
    def ld_a_a16(self, a): self.db(0xFA); self._imm16(a)
    def ldh_n_a(self, n): self.db(0xE0, n & 0xFF)
    def ldh_a_n(self, n): self.db(0xF0, n & 0xFF)
    def ldh_c_a(self): self.db(0xE2)
    def ldh_a_c(self): self.db(0xF2)

    def inc_bc(self): self.db(0x03)
    def inc_de(self): self.db(0x13)
    def inc_hl(self): self.db(0x23)
    def dec_bc(self): self.db(0x0B)
    def dec_de(self): self.db(0x1B)
    def dec_hl(self): self.db(0x2B)

    def inc_b(self): self.db(0x04)
    def dec_b(self): self.db(0x05)
    def inc_c(self): self.db(0x0C)
    def dec_c(self): self.db(0x0D)
    def inc_d(self): self.db(0x14)
    def dec_d(self): self.db(0x15)
    def inc_e(self): self.db(0x1C)
    def dec_e(self): self.db(0x1D)
    def inc_h(self): self.db(0x24)
    def inc_l(self): self.db(0x2C)
    def inc_hl_ind(self): self.db(0x34)
    def dec_hl_ind(self): self.db(0x35)
    def inc_a(self): self.db(0x3C)
    def dec_a(self): self.db(0x3D)

    def add_hl_bc(self): self.db(0x09)
    def add_hl_de(self): self.db(0x19)
    def add_hl_hl(self): self.db(0x29)

    def add_a(self, n): self.db(0xC6, n)
    def add_a_b(self): self.db(0x80)
    def add_a_c(self): self.db(0x81)
    def add_a_d(self): self.db(0x82)
    def add_a_e(self): self.db(0x83)
    def add_a_a(self): self.db(0x87)
    def sub_n(self, n): self.db(0xD6, n)
    def sub_b(self): self.db(0x90)
    def sub_c(self): self.db(0x91)
    def sub_d(self): self.db(0x92)
    def sub_e(self): self.db(0x93)
    def and_n(self, n): self.db(0xE6, n)
    def and_a(self): self.db(0xA7)
    def and_b(self): self.db(0xA0)
    def xor_a(self): self.db(0xAF)
    def xor_n(self, n): self.db(0xEE, n)
    def or_a(self): self.db(0xB7)
    def or_b(self): self.db(0xB0)
    def or_c(self): self.db(0xB1)
    def or_n(self, n): self.db(0xF6, n)
    def cp_n(self, n): self.db(0xFE, n)
    def cp_b(self): self.db(0xB8)
    def cp_c(self): self.db(0xB9)
    def cp_d(self): self.db(0xBA)
    def cp_e(self): self.db(0xBB)
    def cpl(self): self.db(0x2F)
    def rlca(self): self.db(0x07)
    def rrca(self): self.db(0x0F)
    def swap_a(self): self.db(0xCB, 0x37)
    def srl_a(self): self.db(0xCB, 0x3F)
    def sla_a(self): self.db(0xCB, 0x27)
    def bit_a(self, b): self.db(0xCB, 0x47 | (b << 3))
    def bit_b(self, b): self.db(0xCB, 0x40 | (b << 3))
    def bit_c(self, b): self.db(0xCB, 0x41 | (b << 3))
    def bit_d(self, b): self.db(0xCB, 0x42 | (b << 3))
    def bit_e(self, b): self.db(0xCB, 0x43 | (b << 3))


def tile_from_art(rows):
    """Convert 8 strings of 8 chars ('.'=0, '-'=1, '+'=2, '#'=3) into 16B Game Boy 2bpp planar tile."""
    cmap = {'.': 0, ' ': 0, '-': 1, '1': 1, '+': 2, '2': 2, '#': 3, '3': 3}
    out = bytearray()
    assert len(rows) == 8
    for r in rows:
        assert len(r) == 8, f"bad row len: {r!r}"
        lo = 0
        hi = 0
        for i, ch in enumerate(r):
            v = cmap[ch]
            bit = 7 - i
            if v & 1:
                lo |= (1 << bit)
            if v & 2:
                hi |= (1 << bit)
        out.append(lo)
        out.append(hi)
    return bytes(out)


def finalize_gb_rom(rom_bytes, title):
    """Install Nintendo logo, header fields, header checksum ($014D), and global checksum ($014E-$014F)."""
    b = bytearray(rom_bytes)
    assert len(b) == 32768
    b[0x0104:0x0134] = NINTENDO_LOGO
    t = title.upper().encode("ascii")[:15].ljust(16, b"\x00")
    b[0x0134:0x0144] = t
    b[0x0144:0x0146] = b"00"
    b[0x0146] = 0x00  # SGB flag
    b[0x0147] = 0x00  # ROM ONLY (32 KiB)
    b[0x0148] = 0x00  # 32 KiB (2 banks)
    b[0x0149] = 0x00  # No external RAM
    b[0x014A] = 0x01  # Non-Japanese
    b[0x014B] = 0x33  # New licensee
    b[0x014C] = 0x00  # Mask ROM version
    x = 0
    for i in range(0x0134, 0x014D):
        x = (x - b[i] - 1) & 0xFF
    b[0x014D] = x
    b[0x014E] = 0
    b[0x014F] = 0
    gsum = sum(b) & 0xFFFF
    b[0x014E] = (gsum >> 8) & 0xFF
    b[0x014F] = gsum & 0xFF
    return bytes(b)


# =========================================================================
# SHARED 8x8 2BPP FONT TILES (Tiles 0..47: space, 0-9, A-Z, :, -, !, heart, ...)
# =========================================================================
FONT_1BPP = {
    ' ': [0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00],
    '0': [0x3C, 0x66, 0x6E, 0x76, 0x66, 0x66, 0x3C, 0x00],
    '1': [0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00],
    '2': [0x3C, 0x66, 0x06, 0x1C, 0x30, 0x60, 0x7E, 0x00],
    '3': [0x3C, 0x66, 0x06, 0x1C, 0x06, 0x66, 0x3C, 0x00],
    '4': [0x0C, 0x1C, 0x3C, 0x6C, 0x7E, 0x0C, 0x0C, 0x00],
    '5': [0x7E, 0x60, 0x7C, 0x06, 0x06, 0x66, 0x3C, 0x00],
    '6': [0x3C, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x3C, 0x00],
    '7': [0x7E, 0x66, 0x0C, 0x18, 0x18, 0x18, 0x18, 0x00],
    '8': [0x3C, 0x66, 0x66, 0x3C, 0x66, 0x66, 0x3C, 0x00],
    '9': [0x3C, 0x66, 0x66, 0x3E, 0x06, 0x0C, 0x38, 0x00],
    'A': [0x18, 0x3C, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x00],
    'B': [0x7C, 0x66, 0x66, 0x7C, 0x66, 0x66, 0x7C, 0x00],
    'C': [0x3C, 0x66, 0x60, 0x60, 0x60, 0x66, 0x3C, 0x00],
    'D': [0x78, 0x6C, 0x66, 0x66, 0x66, 0x6C, 0x78, 0x00],
    'E': [0x7E, 0x60, 0x60, 0x78, 0x60, 0x60, 0x7E, 0x00],
    'F': [0x7E, 0x60, 0x60, 0x78, 0x60, 0x60, 0x60, 0x00],
    'G': [0x3C, 0x66, 0x60, 0x6E, 0x66, 0x66, 0x3E, 0x00],
    'H': [0x66, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x66, 0x00],
    'I': [0x3C, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00],
    'J': [0x1E, 0x0C, 0x0C, 0x0C, 0x6C, 0x6C, 0x38, 0x00],
    'K': [0x66, 0x6C, 0x78, 0x70, 0x78, 0x6C, 0x66, 0x00],
    'L': [0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x7E, 0x00],
    'M': [0x63, 0x77, 0x7F, 0x6B, 0x63, 0x63, 0x63, 0x00],
    'N': [0x66, 0x76, 0x7E, 0x7E, 0x6E, 0x66, 0x66, 0x00],
    'O': [0x3C, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00],
    'P': [0x7C, 0x66, 0x66, 0x7C, 0x60, 0x60, 0x60, 0x00],
    'Q': [0x3C, 0x66, 0x66, 0x66, 0x6A, 0x6C, 0x36, 0x00],
    'R': [0x7C, 0x66, 0x66, 0x7C, 0x6C, 0x66, 0x66, 0x00],
    'S': [0x3C, 0x66, 0x60, 0x3C, 0x06, 0x66, 0x3C, 0x00],
    'T': [0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00],
    'U': [0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00],
    'V': [0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x00],
    'W': [0x63, 0x63, 0x63, 0x6B, 0x7F, 0x77, 0x63, 0x00],
    'X': [0x66, 0x66, 0x3C, 0x18, 0x3C, 0x66, 0x66, 0x00],
    'Y': [0x66, 0x66, 0x66, 0x3C, 0x18, 0x18, 0x18, 0x00],
    'Z': [0x7E, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x7E, 0x00],
    ':': [0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x00, 0x00],
    '-': [0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00],
    '!': [0x18, 0x3C, 0x3C, 0x18, 0x18, 0x00, 0x18, 0x00],
    '*': [0x00, 0x66, 0x3C, 0xFF, 0x3C, 0x66, 0x00, 0x00],
}

CHAR_ORDER = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:-!*"
CHAR_TO_TILE = {ch: i for i, ch in enumerate(CHAR_ORDER)}


def make_font_tiles(fg_col=0, bg_col=3):
    """Build 2bpp font tiles (default: light text on dark HUD bar!)."""
    out = bytearray()
    for ch in CHAR_ORDER:
        rows = FONT_1BPP[ch]
        for r in rows:
            lo = 0
            hi = 0
            for bit in range(8):
                c = fg_col if (r & (1 << bit)) else bg_col
                if c & 1:
                    lo |= (1 << bit)
                if c & 2:
                    hi |= (1 << bit)
            out.append(lo)
            out.append(hi)
    return bytes(out)


def encode_text_row(s, width=20):
    s = s.upper()[:width].ljust(width)
    return bytes(CHAR_TO_TILE.get(ch, 0) for ch in s)


# =========================================================================
# ROM 1: GBQUEST.GB — 1P Dungeon Action-Adventure (32 KiB)
# =========================================================================
def build_gbquest():
    a = SM83Asm(32768)

    # Tile indices:
    # 0..40   : HUD font (light shade 0 on dark shade 3)
    # 41      : HUD bottom border bar
    # 42      : HUD Heart full
    # 43      : HUD Heart empty
    # 44      : Stone floor (light shade 0 with subtle shade 1 pebbles)
    # 45      : Mossy floor tile
    # 46      : Brick dungeon wall (3D shaded mortar!)
    # 47      : Carved stone pillar
    # 48      : Flickering torch frame A
    # 49      : Flickering torch frame B
    # 50      : Treasure chest (closed)
    # 51      : Spikes / floor grate
    # 52..55  : Hero Knight 16x16 (TL, TR, BL, BR)
    # 56..59  : Hero Knight walk frame 2 (TL, TR, BL, BR)
    # 60      : Sword slash arc (8x8)
    # 61..62  : Dungeon Slime 8x8 frames 0/1
    # 63..64  : Dungeon Bat 8x8 frames 0/1
    # 65      : Sparkling Gem pickup (8x8)
    # 66      : Hero Shield/Sparkle (8x8)
    # 67      : Dungeon archway top

    tiles = bytearray(make_font_tiles(fg_col=0, bg_col=3))
    extra_art = [
        # 41: HUD bottom border
        ["########", "++++++++", "--------", "........", "........", "........", "........", "........"],
        # 42: Heart full (on dark HUD)
        ["########", "#..##..#", "#.-..-.#", "#.----.#", "##.--.##", "###..###", "########", "########"],
        # 43: Heart empty
        ["########", "#++##++#", "#+#++#+#", "#+####+#", "##+##+##", "###++###", "########", "########"],
        # 44: Stone dungeon floor
        ["........", ".-......", "........", "......-.", "........", "........", "..-.....", "........"],
        # 45: Mossy stone floor
        ["........", "..--....", ".-+-....", "..-.....", ".....-..", "....--..", "........", "........"],
        # 46: 3D shaded dungeon brick wall
        ["########", "#---+#+#", "#---+#+#", "########", "##+#+#--", "##+#+#--", "##+#+#--", "########"],
        # 47: Carved stone pillar
        ["########", "#------#", "#-++++-#", "#-+##+-#", "#-+##+-#", "#-++++-#", "#------#", "########"],
        # 48: Wall torch A
        ["###..###", "##.--.##", "##-++-##", "###++###", "###++###", "###++###", "##++++##", "########"],
        # 49: Wall torch B
        ["##..####", "##.--###", "#.-++.##", "###++###", "###++###", "###++###", "##++++##", "########"],
        # 50: Treasure chest
        ["########", "#------#", "#-+##+-#", "#-++++-#", "###..###", "#++++++#", "#+####+#", "########"],
        # 51: Floor grate / rune
        ["..####..", ".#----#.", "#-+..+-#", "#-.++.-#", "#-.++.-#", "#-+..+-#", ".#----#.", "..####.."],
        # 52: Hero Knight TL (unified helmet/plume/shield)
        [".....###", "...##--+", "..#---++", "..#-####", "..#-##--", ".##+++++", "#--#++++", "#--#++++"],
        # 53: Hero Knight TR
        ["###.....", "+--##...", "++---#..", "####-#..", "-#-#-#..", "+++++##.", "+++++--#", "+++++##."],
        # 54: Hero Knight BL
        ["#--#++++", ".##+++++", "..#####+", "..#++##.", "..#++#..", "..###...", ".####...", "........"],
        # 55: Hero Knight BR
        ["++++--#.", "+++++##.", "+#####..", ".##++#..", "..#++#..", "...###..", "...####.", "........"],
        # 56: Hero Knight walk2 TL
        [".....###", "...##--+", "..#---++", "..#-####", "..#-##--", ".##+++++", "#--#++++", "#--#++++"],
        # 57: Hero Knight walk2 TR
        ["###.....", "+--##...", "++---#..", "####-#..", "-#-#-#..", "+++++##.", "+++++--#", "+++++##."],
        # 58: Hero Knight walk2 BL
        ["#--#++++", ".##+++++", "..#####+", ".#++###.", ".#++#...", "####....", "........", "........"],
        # 59: Hero Knight walk2 BR
        ["++++--#.", "+++++##.", "+#####..", ".###++#.", "...#++#.", "....####", "........", "........"],
        # 60: Sword slash arc
        ["....###.", "...#--#.", "..#--#..", ".#--#...", ".#-#....", "##+#....", "#++#....", "###....."],
        # 61: Slime frame 0
        ["..####..", ".#----#.", "#-#--#-#", "#------#", "#-++++-#", "#++++++#", ".######.", "........"],
        # 62: Slime frame 1
        ["........", "..####..", ".#----#.", "#-#--#-#", "#-++++-#", "#++++++#", "########", "........"],
        # 63: Bat frame 0
        ["#......#", "##.##.##", "########", ".#-##-#.", "..####..", "...##...", "........", "........"],
        # 64: Bat frame 1
        ["........", "...##...", "..####..", ".#-##-#.", "########", "##.##.##", "#......#", "........"],
        # 65: Sparkling Gem
        ["...##...", "..#--#..", ".#-++-#.", "#--++--#", "#-++++-#", ".#++++#.", "..####..", "...##..."],
        # 66: Sparkle star
        ["...#....", "...-....", "..-+-...", "#-+++-#.", "..-+-...", "...-....", "...#....", "........"],
        # 67: Dungeon door
        ["########", "#++++++#", "#+####+#", "#+#..#+#", "#+#..#+#", "#+#++#+#", "#+####+#", "########"],
    ]
    for art in extra_art:
        tiles.extend(tile_from_art(art))
    assert len(tiles) == (len(CHAR_ORDER) + len(extra_art)) * 16

    # Build 20x18 tilemap (160x144 exact!)
    # Rows 0..1: HUD bar
    # Row 2: Top dungeon wall with torches & center door
    # Rows 3..16: Playable dungeon arena with pillars, runes, chest
    # Row 17: Bottom dungeon wall with torches
    T_FLR, T_MOS, T_WAL, T_PIL, T_TRC, T_CHS, T_RUN, T_DOR = 44, 45, 46, 47, 48, 50, 51, 67
    dungeon = bytearray()
    # Row 0: HUD text
    dungeon.extend(encode_text_row("HP:   KEY:1 SC:0000 ", 20))
    # Put 3 hearts at cols 3,4,5
    dungeon[3] = 42; dungeon[4] = 42; dungeon[5] = 42
    # Row 1: HUD banner / border
    dungeon.extend(encode_text_row("  GB DUNGEON QUEST  ", 20))
    # Row 2: top wall
    row2 = [T_WAL] * 20
    row2[3] = T_TRC; row2[16] = T_TRC; row2[9] = T_DOR; row2[10] = T_DOR
    dungeon.extend(row2)
    # Rows 3..16
    for r in range(3, 17):
        row = [T_FLR] * 20
        row[0] = T_WAL; row[19] = T_WAL
        if r in (5, 13):
            row[4] = T_PIL; row[15] = T_PIL
        if r == 9:
            row[9] = T_RUN; row[10] = T_RUN
        if r == 4:
            row[17] = T_CHS
        if (r * 7) % 3 == 0:
            row[2] = T_MOS; row[17] = T_MOS if r != 4 else T_CHS
        if (r * 5) % 4 == 1:
            row[7] = T_MOS; row[12] = T_MOS
        dungeon.extend(row)
    # Row 17: bottom wall
    row17 = [T_WAL] * 20
    row17[4] = T_TRC; row17[15] = T_TRC
    dungeon.extend(row17)
    assert len(dungeon) == 20 * 18

    # WRAM variables ($C000-$C09F = Shadow OAM, $C100+ = game state)
    OAM_BUF   = 0xC000
    VBL_FLAG  = 0xC100
    FRAME_LO  = 0xC101
    JOY_CUR   = 0xC102
    JOY_PREV  = 0xC103
    HERO_X    = 0xC104
    HERO_Y    = 0xC105
    HERO_DIR  = 0xC106  # 0=right, 1=left
    SLASH_TMR = 0xC107
    SCORE_LO  = 0xC108
    SCORE_HI  = 0xC109
    HP_VAL    = 0xC10A
    INVULN    = 0xC10B
    MUS_STEP  = 0xC10C
    MUS_TMR   = 0xC10D
    GEM_X     = 0xC10E
    GEM_Y     = 0xC10F
    # 3 Enemies: [x, y, dx, dy, alive] x 3 at $C110..$C11E
    EN0       = 0xC110
    EN1       = 0xC115
    EN2       = 0xC11A
    CHEST_OP  = 0xC11F

    # Interrupt vectors
    a.org(0x0040)  # VBlank ISR
    a.jp("vblank_isr")
    a.org(0x0048)
    a.reti()
    a.org(0x0050)
    a.reti()
    a.org(0x0058)
    a.reti()
    a.org(0x0060)
    a.reti()

    # Cart Entry Point ($0100)
    a.org(0x0100)
    a.nop()
    a.jp("start")

    a.org(0x0150)
    a.label("start")
    a.di()
    a.ld_sp(0xFFFE)

    # Turn LCD off while loading VRAM
    a.xor_a()
    a.ldh_n_a(0x40)  # LCDC = 0

    # Copy tiles to $8000
    a.ld_hl("tile_data")
    a.ld_de(0x8000)
    a.ld_bc(len(tiles))
    a.label("cp_tiles")
    a.ld_a_hli()
    a.ld_de_a()
    a.inc_de()
    a.dec_bc()
    a.ld_r_r("a", "b")
    a.or_c()
    a.jr_nz("cp_tiles")

    # Copy 20x18 tilemap to $9800 (stride 32)
    a.ld_hl("map_data")
    a.ld_de(0x9800)
    a.ld_b(18)
    a.label("cp_row")
    a.ld_c(20)
    a.label("cp_col")
    a.ld_a_hli()
    a.ld_de_a()
    a.inc_de()
    a.dec_c()
    a.jr_nz("cp_col")
    # Advance DE by 12 (32 - 20)
    a.push_hl()
    a.ld_hl(12)
    a.add_hl_de()
    a.ld_r_r("d", "h")
    a.ld_r_r("e", "l")
    a.pop_hl()
    a.dec_b()
    a.jr_nz("cp_row")

    # Clear Shadow OAM ($C000..$C09F)
    a.ld_hl(OAM_BUF)
    a.ld_b(160)
    a.xor_a()
    a.label("clr_oam")
    a.ld_hli_a()
    a.dec_b()
    a.jr_nz("clr_oam")

    # Init game state
    a.xor_a()
    a.ld_a16_a(VBL_FLAG)
    a.ld_a16_a(FRAME_LO)
    a.ld_a16_a(HERO_DIR)
    a.ld_a16_a(SLASH_TMR)
    a.ld_a16_a(SCORE_LO)
    a.ld_a16_a(SCORE_HI)
    a.ld_a16_a(INVULN)
    a.ld_a16_a(MUS_STEP)
    a.ld_a16_a(CHEST_OP)
    a.ld_a(1); a.ld_a16_a(MUS_TMR)
    a.ld_a(3); a.ld_a16_a(HP_VAL)
    a.ld_a(76); a.ld_a16_a(HERO_X)
    a.ld_a(96); a.ld_a16_a(HERO_Y)
    a.ld_a(116); a.ld_a16_a(GEM_X)
    a.ld_a(64); a.ld_a16_a(GEM_Y)
    # Enemy 0: Slime top-left
    a.ld_a(28); a.ld_a16_a(EN0); a.ld_a(56); a.ld_a16_a(EN0 + 1)
    a.ld_a(1);  a.ld_a16_a(EN0 + 2); a.ld_a(0); a.ld_a16_a(EN0 + 3); a.ld_a(1); a.ld_a16_a(EN0 + 4)
    # Enemy 1: Slime bottom-right
    a.ld_a(120); a.ld_a16_a(EN1); a.ld_a(116); a.ld_a16_a(EN1 + 1)
    a.ld_a(0xFF); a.ld_a16_a(EN1 + 2); a.ld_a(0); a.ld_a16_a(EN1 + 3); a.ld_a(1); a.ld_a16_a(EN1 + 4)
    # Enemy 2: Bat patrolling middle
    a.ld_a(92); a.ld_a16_a(EN2); a.ld_a(44); a.ld_a16_a(EN2 + 1)
    a.ld_a(1);  a.ld_a16_a(EN2 + 2); a.ld_a(1); a.ld_a16_a(EN2 + 3); a.ld_a(1); a.ld_a16_a(EN2 + 4)

    # Init DMG palettes & scroll
    a.ld_a(0xE4); a.ldh_n_a(0x47)  # BGP  = 3,2,1,0
    a.ld_a(0xE4); a.ldh_n_a(0x48)  # OBP0 = 3,2,1,0
    a.ld_a(0xD0); a.ldh_n_a(0x49)  # OBP1 = 3,1,0,0 (alt flash/gem)
    a.xor_a()
    a.ldh_n_a(0x42)  # SCY = 0
    a.ldh_n_a(0x43)  # SCX = 0

    # Init DMG 4-channel APU
    a.ld_a(0x80); a.ldh_n_a(0x26)  # NR52 master on
    a.ld_a(0x77); a.ldh_n_a(0x24)  # NR50 max vol
    a.ld_a(0xFF); a.ldh_n_a(0x25)  # NR51 all channels L+R
    a.ld_a(0x80); a.ldh_n_a(0x1A)  # NR30 CH3 DAC on
    a.ld_a(0x20); a.ldh_n_a(0x1C)  # NR32 CH3 100%

    # Turn LCD ON: BG + Sprites + $8000 unsigned tiles + $9800 BG map = 0x93
    a.ld_a(0x93); a.ldh_n_a(0x40)
    a.ld_a(0x01); a.ldh_n_a(0xFF)  # IE = VBlank only
    a.xor_a();    a.ldh_n_a(0x0F)  # clear IF
    a.ei()

    # =====================================================================
    # MAIN GAME LOOP (60 Hz via EI + HALT!)
    # =====================================================================
    a.label("main_loop")
    a.halt()
    a.ld_a_a16(VBL_FLAG)
    a.and_a()
    a.jr_z("main_loop")
    a.xor_a()
    a.ld_a16_a(VBL_FLAG)

    # Frame counter
    a.ld_a_a16(FRAME_LO)
    a.inc_a()
    a.ld_a16_a(FRAME_LO)

    # Read Joypad ($FF00): active-high result in JOY_CUR (b0=Rt b1=Lt b2=Up b3=Dn b4=A b5=B b6=Sel b7=Start)
    a.ld_a_a16(JOY_CUR)
    a.ld_a16_a(JOY_PREV)
    a.ld_a(0x20); a.ldh_n_a(0x00)  # select D-pad (bit4=0)
    a.ldh_a_n(0x00); a.ldh_a_n(0x00)
    a.cpl(); a.and_n(0x0F); a.ld_r_r("b", "a")
    a.ld_a(0x10); a.ldh_n_a(0x00)  # select Buttons (bit5=0)
    a.ldh_a_n(0x00); a.ldh_a_n(0x00)
    a.cpl(); a.and_n(0x0F); a.swap_a(); a.or_b()
    a.ld_a16_a(JOY_CUR)
    a.ld_a(0x30); a.ldh_n_a(0x00)

    # Move Hero (D-pad) with arena bounds X: 10..136, Y: 26..120
    a.ld_a_a16(JOY_CUR); a.ld_r_r("b", "a")
    # Right (bit 0)
    a.bit_b(0); a.jr_z("chk_left")
    a.xor_a(); a.ld_a16_a(HERO_DIR)
    a.ld_a_a16(HERO_X); a.cp_n(136); a.jr_nc("chk_left")
    a.inc_a(); a.ld_a16_a(HERO_X)
    a.label("chk_left")
    a.bit_b(1); a.jr_z("chk_up")
    a.ld_a(1); a.ld_a16_a(HERO_DIR)
    a.ld_a_a16(HERO_X); a.cp_n(10); a.jr_c("chk_up")
    a.dec_a(); a.ld_a16_a(HERO_X)
    a.label("chk_up")
    a.bit_b(2); a.jr_z("chk_down")
    a.ld_a_a16(HERO_Y); a.cp_n(26); a.jr_c("chk_down")
    a.dec_a(); a.ld_a16_a(HERO_Y)
    a.label("chk_down")
    a.bit_b(3); a.jr_z("chk_slash")
    a.ld_a_a16(HERO_Y); a.cp_n(120); a.jr_nc("chk_slash")
    a.inc_a(); a.ld_a16_a(HERO_Y)

    # Sword slash on A (bit 4) or B (bit 5)
    a.label("chk_slash")
    a.ld_a_a16(SLASH_TMR)
    a.and_a()
    a.jr_z("can_slash")
    a.dec_a(); a.ld_a16_a(SLASH_TMR)
    a.jr("after_slash")
    a.label("can_slash")
    a.ld_a_a16(JOY_CUR)
    a.and_n(0x30)
    a.jr_z("after_slash")
    a.ld_a(12); a.ld_a16_a(SLASH_TMR)
    # Sword slash sweep SFX on CH4 noise
    a.ld_a(0x20); a.ldh_n_a(0x20)
    a.ld_a(0xB2); a.ldh_n_a(0x21)
    a.ld_a(0x35); a.ldh_n_a(0x22)
    a.ld_a(0xC0); a.ldh_n_a(0x23)
    a.label("after_slash")

    # Update 3 enemies (every 2 frames so pace is crisp)
    a.ld_a_a16(FRAME_LO)
    a.and_n(0x01)
    a.jr_nz("skip_en_move")
    a.ld_hl(EN0); a.call("step_enemy")
    a.ld_hl(EN1); a.call("step_enemy")
    a.ld_hl(EN2); a.call("step_enemy")
    a.label("skip_en_move")

    # Check gem pickup (|hero_x - gem_x| < 12 && |hero_y - gem_y| < 12)
    a.ld_a_a16(HERO_X); a.ld_r_r("b", "a")
    a.ld_a_a16(GEM_X); a.sub_b()
    a.add_a(12); a.cp_n(24); a.jr_nc("no_gem")
    a.ld_a_a16(HERO_Y); a.ld_r_r("b", "a")
    a.ld_a_a16(GEM_Y); a.sub_b()
    a.add_a(12); a.cp_n(24); a.jr_nc("no_gem")
    # Collected gem! Score += 10, respawn gem at new pseudo-random spot
    a.ld_a_a16(SCORE_LO); a.add_a(10); a.ld_a16_a(SCORE_LO)
    a.ld_a_a16(FRAME_LO); a.and_n(0x3F); a.add_a(28); a.ld_a16_a(GEM_X)
    a.ld_a_a16(FRAME_LO); a.swap_a(); a.and_n(0x3F); a.add_a(36); a.ld_a16_a(GEM_Y)
    # Gem chime SFX on CH1
    a.ld_a(0x16); a.ldh_n_a(0x10)
    a.ld_a(0x80); a.ldh_n_a(0x11)
    a.ld_a(0xF2); a.ldh_n_a(0x12)
    a.ld_a(0x90); a.ldh_n_a(0x13)
    a.ld_a(0x86); a.ldh_n_a(0x14)
    a.label("no_gem")

    # Step 4-channel DMG dungeon chiptune
    a.call("step_music")

    # Rebuild Shadow OAM ($C000) for Hero (4 sprites), Slash (1), Gem (1), 3 Enemies (3)
    a.call("build_oam")

    a.jp("main_loop")

    # ---- step_enemy(HL = enemy struct [x, y, dx, dy, alive]) ----
    a.label("step_enemy")
    a.push_hl()
    # x += dx, bounce 14..140
    a.ld_r_r("a", "(hl)")  # x
    a.inc_hl(); a.ld_r_r("d", "(hl)")  # y
    a.inc_hl(); a.ld_r_r("b", "(hl)")  # dx
    a.inc_hl(); a.ld_r_r("c", "(hl)")  # dy
    a.add_a_b()
    a.cp_n(14); a.jr_c("en_flip_x")
    a.cp_n(140); a.jr_c("en_ok_x")
    a.label("en_flip_x")
    a.ld_r_r("a", "b"); a.cpl(); a.inc_a(); a.ld_r_r("b", "a")
    a.pop_hl(); a.push_hl()
    a.ld_r_r("a", "(hl)"); a.add_a_b()
    a.label("en_ok_x")
    a.ld_r_r("e", "a")  # new x
    # y += dy, bounce 30..124
    a.ld_r_r("a", "d"); a.add_a_c()
    a.cp_n(30); a.jr_c("en_flip_y")
    a.cp_n(124); a.jr_c("en_ok_y")
    a.label("en_flip_y")
    a.ld_r_r("a", "c"); a.cpl(); a.inc_a(); a.ld_r_r("c", "a")
    a.ld_r_r("a", "d"); a.add_a_c()
    a.label("en_ok_y")
    a.ld_r_r("d", "a")
    # store back x, y, dx, dy
    a.pop_hl()
    a.ld_r_r("a", "e"); a.ld_hli_a()
    a.ld_r_r("a", "d"); a.ld_hli_a()
    a.ld_r_r("a", "b"); a.ld_hli_a()
    a.ld_r_r("a", "c"); a.ld_hli_a()
    a.ret()

    # ---- build_oam() ----
    a.label("build_oam")
    a.ld_hl(OAM_BUF)
    # Hero walk frame: base tile 52 or 56
    a.ld_a_a16(FRAME_LO); a.and_n(0x10)
    a.ld_c(52); a.jr_z("hero_f0"); a.ld_c(56)
    a.label("hero_f0")
    a.ld_a_a16(HERO_Y); a.add_a(16); a.ld_r_r("d", "a")  # OAM Y
    a.ld_a_a16(HERO_X); a.add_a(8);  a.ld_r_r("e", "a")  # OAM X
    a.ld_a_a16(HERO_DIR); a.and_a(); a.jr_nz("hero_left")
    # Facing right (4 sprites: TL, TR, BL, BR)
    # TL
    a.ld_r_r("a", "d"); a.ld_hli_a(); a.ld_r_r("a", "e"); a.ld_hli_a()
    a.ld_r_r("a", "c"); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    # TR
    a.ld_r_r("a", "d"); a.ld_hli_a(); a.ld_r_r("a", "e"); a.add_a(8); a.ld_hli_a()
    a.ld_r_r("a", "c"); a.inc_a(); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    # BL
    a.ld_r_r("a", "d"); a.add_a(8); a.ld_hli_a(); a.ld_r_r("a", "e"); a.ld_hli_a()
    a.ld_r_r("a", "c"); a.add_a(2); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    # BR
    a.ld_r_r("a", "d"); a.add_a(8); a.ld_hli_a(); a.ld_r_r("a", "e"); a.add_a(8); a.ld_hli_a()
    a.ld_r_r("a", "c"); a.add_a(3); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    a.jr("oam_slash")

    a.label("hero_left")
    # Facing left (XFLIP = 0x20, swap L/R tiles)
    a.ld_r_r("a", "d"); a.ld_hli_a(); a.ld_r_r("a", "e"); a.ld_hli_a()
    a.ld_r_r("a", "c"); a.inc_a(); a.ld_hli_a(); a.ld_a(0x20); a.ld_hli_a()
    a.ld_r_r("a", "d"); a.ld_hli_a(); a.ld_r_r("a", "e"); a.add_a(8); a.ld_hli_a()
    a.ld_r_r("a", "c"); a.ld_hli_a(); a.ld_a(0x20); a.ld_hli_a()
    a.ld_r_r("a", "d"); a.add_a(8); a.ld_hli_a(); a.ld_r_r("a", "e"); a.ld_hli_a()
    a.ld_r_r("a", "c"); a.add_a(3); a.ld_hli_a(); a.ld_a(0x20); a.ld_hli_a()
    a.ld_r_r("a", "d"); a.add_a(8); a.ld_hli_a(); a.ld_r_r("a", "e"); a.add_a(8); a.ld_hli_a()
    a.ld_r_r("a", "c"); a.add_a(2); a.ld_hli_a(); a.ld_a(0x20); a.ld_hli_a()

    # Sprite 4: Sword slash
    a.label("oam_slash")
    a.ld_a_a16(SLASH_TMR); a.and_a(); a.jr_nz("draw_slash")
    a.xor_a(); a.ld_hli_a(); a.ld_hli_a(); a.ld_hli_a(); a.ld_hli_a()
    a.jr("oam_gem")
    a.label("draw_slash")
    a.ld_r_r("a", "d"); a.add_a(4); a.ld_hli_a()
    a.ld_a_a16(HERO_DIR); a.and_a(); a.jr_nz("slash_l")
    a.ld_r_r("a", "e"); a.add_a(16); a.ld_hli_a()
    a.ld_a(60); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    a.jr("oam_gem")
    a.label("slash_l")
    a.ld_r_r("a", "e"); a.sub_n(8); a.ld_hli_a()
    a.ld_a(60); a.ld_hli_a(); a.ld_a(0x20); a.ld_hli_a()

    # Sprite 5: Sparkling Gem
    a.label("oam_gem")
    a.ld_a_a16(GEM_Y); a.add_a(16); a.ld_hli_a()
    a.ld_a_a16(GEM_X); a.add_a(8);  a.ld_hli_a()
    a.ld_a(65); a.ld_hli_a()
    a.ld_a_a16(FRAME_LO); a.and_n(0x10); a.ld_hli_a()  # blinks OBP0/OBP1

    # Sprites 6..8: Slime 0, Slime 1, Bat
    a.ld_a_a16(FRAME_LO); a.and_n(0x08); a.ld_c(0); a.jr_z("en_f0"); a.ld_c(1)
    a.label("en_f0")
    # Slime 0
    a.ld_a_a16(EN0 + 1); a.add_a(16); a.ld_hli_a()
    a.ld_a_a16(EN0);     a.add_a(8);  a.ld_hli_a()
    a.ld_a(61); a.add_a_c(); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    # Slime 1
    a.ld_a_a16(EN1 + 1); a.add_a(16); a.ld_hli_a()
    a.ld_a_a16(EN1);     a.add_a(8);  a.ld_hli_a()
    a.ld_a(61); a.add_a_c(); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    # Bat
    a.ld_a_a16(EN2 + 1); a.add_a(16); a.ld_hli_a()
    a.ld_a_a16(EN2);     a.add_a(8);  a.ld_hli_a()
    a.ld_a(63); a.add_a_c(); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    a.ret()

    # ---- step_music(): 4-channel DMG Adventure Theme ----
    a.label("step_music")
    a.ld_a_a16(MUS_TMR); a.dec_a(); a.ld_a16_a(MUS_TMR)
    a.ret_nz()
    a.ld_a(10); a.ld_a16_a(MUS_TMR)  # 6 notes/sec
    a.ld_a_a16(MUS_STEP); a.ld_r_r("e", "a")
    a.inc_a(); a.and_n(0x0F); a.ld_a16_a(MUS_STEP)
    # CH1 Lead (25% duty)
    a.ld_hl("mel_tbl"); a.ld_d(0); a.add_hl_de(); a.add_hl_de()
    a.ld_a_hli(); a.ld_r_r("b", "a")  # lo
    a.ld_a_hli(); a.ld_r_r("c", "a")  # hi
    a.xor_a(); a.ldh_n_a(0x10)
    a.ld_a(0x40); a.ldh_n_a(0x11)
    a.ld_a(0xC2); a.ldh_n_a(0x12)
    a.ld_r_r("a", "b"); a.ldh_n_a(0x13)
    a.ld_r_r("a", "c"); a.or_n(0x80); a.ldh_n_a(0x14)
    # CH2 Arpeggio (50% duty)
    a.ld_hl("arp_tbl"); a.ld_d(0); a.add_hl_de(); a.add_hl_de()
    a.ld_a_hli(); a.ld_r_r("b", "a")
    a.ld_a_hli(); a.ld_r_r("c", "a")
    a.ld_a(0x80); a.ldh_n_a(0x16)
    a.ld_a(0x82); a.ldh_n_a(0x17)
    a.ld_r_r("a", "b"); a.ldh_n_a(0x18)
    a.ld_r_r("a", "c"); a.or_n(0x80); a.ldh_n_a(0x19)
    # CH3 Bass (Triangle)
    a.ld_hl("bas_tbl"); a.ld_d(0); a.add_hl_de(); a.add_hl_de()
    a.ld_a_hli(); a.ldh_n_a(0x1D)
    a.ld_a_hli(); a.or_n(0x80); a.ldh_n_a(0x1E)
    # CH4 Percussion on even beats
    a.ld_r_r("a", "e"); a.and_n(0x03); a.ret_nz()
    a.ld_a(0x38); a.ldh_n_a(0x20)
    a.ld_a(0x81); a.ldh_n_a(0x21)
    a.ld_a(0x22); a.ldh_n_a(0x22)
    a.ld_a(0xC0); a.ldh_n_a(0x23)
    a.ret()

    # ---- VBlank ISR ($0040): OAM DMA + Torch flicker + Score HUD ----
    a.label("vblank_isr")
    a.push_af(); a.push_bc(); a.push_de(); a.push_hl()
    # OAM DMA from $C000
    a.ld_a(0xC0); a.ldh_n_a(0x46)
    # Animate wall torches every 16 frames
    a.ld_a_a16(FRAME_LO); a.and_n(0x10)
    a.ld_b(48); a.jr_z("trc0"); a.ld_b(49)
    a.label("trc0")
    a.ld_r_r("a", "b")
    a.ld_a16_a(0x9800 + 2 * 32 + 3)
    a.ld_a16_a(0x9800 + 2 * 32 + 16)
    a.ld_a16_a(0x9800 + 17 * 32 + 4)
    a.ld_a16_a(0x9800 + 17 * 32 + 15)
    # Update 2-digit score in HUD row 0 cols 17..18
    a.ld_a_a16(SCORE_LO); a.ld_r_r("b", "a")
    a.swap_a(); a.and_n(0x0F); a.add_a(1); a.ld_a16_a(0x9800 + 17)
    a.ld_r_r("a", "b"); a.and_n(0x0F); a.add_a(1); a.ld_a16_a(0x9800 + 18)
    a.ld_a(1); a.ld_a16_a(VBL_FLAG)
    a.pop_hl(); a.pop_de(); a.pop_bc(); a.pop_af()
    a.reti()

    # Music note tables (Game Boy 11-bit raw frequency = 2048 - 131072/Hz)
    def gb_f(hz):
        return max(0, min(2047, int(round(2048 - 131072.0 / hz))))
    def gb_w(hz):
        return max(0, min(2047, int(round(2048 - 65536.0 / hz))))

    # Heroic D-minor / F-major dungeon motif (16 steps)
    mel_hz = [587, 698, 880, 784, 698, 659, 587, 523, 587, 698, 880, 1046, 988, 880, 784, 659]
    arp_hz = [294, 349, 440, 349, 262, 330, 392, 330, 294, 349, 440, 523, 392, 440, 349, 330]
    bas_hz = [147, 147, 175, 175, 131, 131, 165, 165, 147, 147, 196, 196, 175, 165, 147, 110]

    a.label("mel_tbl")
    for hz in mel_hz: a.dw(gb_f(hz))
    a.label("arp_tbl")
    for hz in arp_hz: a.dw(gb_f(hz))
    a.label("bas_tbl")
    for hz in bas_hz: a.dw(gb_w(hz))

    a.label("tile_data")
    a.db(tiles)
    a.label("map_data")
    a.db(dungeon)

    return finalize_gb_rom(a.finish(), "GB DUNGEON")


# =========================================================================
# ROM 2: GBLINK.GB — 2P Game Boy Link Cable ($FF01/$FF02) Star Arena (32 KiB)
# =========================================================================
def build_gblink():
    a = SM83Asm(32768)

    # Tile indices:
    # 0..40   : HUD font (light 0 on dark 3)
    # 41      : Deep space blank (shade 3)
    # 42      : Star dim (shade 2 on 3)
    # 43      : Star bright (shade 0 on 3)
    # 44      : Nebula speck (shade 1 on 3)
    # 45      : Asteroid / bunker tile
    # 46..49  : Starfighter 16x16 (TL, TR, BL, BR)
    # 50      : Twin plasma laser bolt (8x8)
    # 51      : Explosion burst (8x8)
    # 52      : Engine flame (8x8)

    tiles = bytearray(make_font_tiles(fg_col=0, bg_col=3))
    extra_art = [
        # 41: Deep space
        ["########", "########", "########", "########", "########", "########", "########", "########"],
        # 42: Dim star
        ["########", "########", "####+###", "########", "########", "########", "########", "########"],
        # 43: Bright star
        ["########", "###-####", "##-.-###", "###-####", "########", "########", "########", "########"],
        # 44: Distant galaxy dot
        ["########", "########", "########", "##++####", "###++###", "########", "########", "########"],
        # 45: Space bunker / asteroid
        ["##++++##", "#+----+#", "+-..---+", "+-....-+", "+-----++", "+---++++", "#++++++#", "########"],
        # 46: Starfighter TL
        ["......#.", ".....#-#", "....#--#", "...#--+#", "..#--++#", ".#--+++#", "#--++++#", "#-++#++#"],
        # 47: Starfighter TR
        [".#......", "#-#.....", "#--#....", "#+--#...", "#++--#..", "#+++--#.", "#++++--#", "#++#++-#"],
        # 48: Starfighter BL
        ["#-++#++#", "#--++++#", "#---+++#", "##--++##", ".##--##.", "..#++#..", "..#--#..", "...##..."],
        # 49: Starfighter BR
        ["#++#++-#", "#++++--#", "#+++---#", "##++--##", ".##--##.", "..#++#..", "..#--#..", "...##..."],
        # 50: Plasma laser bolt
        ["...##...", "..#--#..", "..#..#..", "..#..#..", "..#--#..", "...##...", "........", "........"],
        # 51: Explosion
        ["#..#..#.", ".#-#-#..", "..---...", "#-.-.-#.", "..---...", ".#-#-#..", "#..#..#.", "........"],
        # 52: Engine flame
        ["..####..", "..#--#..", "...--...", "...##...", "........", "........", "........", "........"],
    ]
    for art in extra_art:
        tiles.extend(tile_from_art(art))

    # Build 32x32 starfield background (for smooth SCY scrolling in map $9800)
    # AND 20x2 stationary HUD in Window map ($9C00) — OR top 2 rows in $9C00 + LYC=16 STAT split!
    # Let's use LYC=16 STAT split:
    #   LY=0..15:  LCDC=$9B ($9C00 HUD map, SCY=0, SCX=0)
    #   LY=16..143: LCDC=$93 ($9800 scrolling starfield map, SCY=STAR_Y, SCX=0)
    starfield = bytearray([41] * (32 * 32))
    for r in range(32):
        for c in range(20):
            h = (r * 37 + c * 17 + (r ^ c) * 11) & 31
            if h == 0:
                starfield[r * 32 + c] = 43
            elif h in (5, 13):
                starfield[r * 32 + c] = 42
            elif h == 21:
                starfield[r * 32 + c] = 44

    hud_row0 = encode_text_row("P1:00  SOLO AI P2:00", 20)
    hud_row1 = encode_text_row("  GB LINK ARENA 2P  ", 20)

    # WRAM variables
    OAM_BUF   = 0xC000
    VBL_FLAG  = 0xC100
    FRAME_LO  = 0xC101
    STAR_Y    = 0xC102
    JOY_CUR   = 0xC103
    P1_X      = 0xC104  # Local ship X (12..132)
    P2_X      = 0xC105  # Opponent ship X (12..132)
    P2_AI_DIR = 0xC106
    B1_ACT    = 0xC107  # Local laser active
    B1_X      = 0xC108
    B1_Y      = 0xC109
    B2_ACT    = 0xC10A  # Opponent laser active
    B2_X      = 0xC10B
    B2_Y      = 0xC10C
    SC1       = 0xC10D
    SC2       = 0xC10E
    LINK_ON   = 0xC10F  # 1 if Link Cable peer responded (!= 0xFF)
    LINK_RX   = 0xC110  # Latest received Link byte
    LINK_NEW  = 0xC111  # Set by Serial ISR ($0058)
    FIRE_FLAG = 0xC112  # Local fire pulse to send in Link byte
    HIT_TMR   = 0xC113
    HIT_X     = 0xC114
    HIT_Y     = 0xC115
    MUS_STEP  = 0xC116
    MUS_TMR   = 0xC117

    # Interrupt vectors
    a.org(0x0040); a.jp("vblank_isr")
    a.org(0x0048); a.jp("stat_isr")
    a.org(0x0050); a.reti()
    a.org(0x0058); a.jp("serial_isr")
    a.org(0x0060); a.reti()

    a.org(0x0100)
    a.nop()
    a.jp("start")

    a.org(0x0150)
    a.label("start")
    a.di()
    a.ld_sp(0xFFFE)
    a.xor_a(); a.ldh_n_a(0x40)  # LCD off

    # Copy tiles to $8000
    a.ld_hl("tile_data"); a.ld_de(0x8000); a.ld_bc(len(tiles))
    a.label("l_t")
    a.ld_a_hli(); a.ld_de_a(); a.inc_de(); a.dec_bc()
    a.ld_r_r("a", "b"); a.or_c(); a.jr_nz("l_t")

    # Copy 32x32 starfield to $9800
    a.ld_hl("star_data"); a.ld_de(0x9800); a.ld_bc(1024)
    a.label("l_s")
    a.ld_a_hli(); a.ld_de_a(); a.inc_de(); a.dec_bc()
    a.ld_r_r("a", "b"); a.or_c(); a.jr_nz("l_s")

    # Copy HUD rows 0..1 to $9C00 (map 1)
    a.ld_hl("hud0_data"); a.ld_de(0x9C00); a.ld_b(20)
    a.label("l_h0")
    a.ld_a_hli(); a.ld_de_a(); a.inc_de(); a.dec_b(); a.jr_nz("l_h0")
    a.ld_hl("hud1_data"); a.ld_de(0x9C20); a.ld_b(20)
    a.label("l_h1")
    a.ld_a_hli(); a.ld_de_a(); a.inc_de(); a.dec_b(); a.jr_nz("l_h1")

    # Clear OAM shadow
    a.ld_hl(OAM_BUF); a.ld_b(160); a.xor_a()
    a.label("l_o")
    a.ld_hli_a(); a.dec_b(); a.jr_nz("l_o")

    # Init state
    a.xor_a()
    for addr in (VBL_FLAG, FRAME_LO, STAR_Y, B1_ACT, B2_ACT, SC1, SC2,
                 LINK_ON, LINK_NEW, FIRE_FLAG, HIT_TMR, MUS_STEP):
        a.ld_a16_a(addr)
    a.ld_a(0xFF); a.ld_a16_a(LINK_RX)
    a.ld_a(72);   a.ld_a16_a(P1_X)
    a.ld_a(72);   a.ld_a16_a(P2_X)
    a.ld_a(1);    a.ld_a16_a(P2_AI_DIR); a.ld_a16_a(MUS_TMR)

    # Palettes
    a.ld_a(0xE4); a.ldh_n_a(0x47)  # BGP
    a.ld_a(0x1B); a.ldh_n_a(0x48)  # OBP0 = bright fighter on dark space (0->3,1->2,2->1,3->0)
    a.ld_a(0x27); a.ldh_n_a(0x49)  # OBP1 = alt opponent tint

    # APU init
    a.ld_a(0x80); a.ldh_n_a(0x26)
    a.ld_a(0x77); a.ldh_n_a(0x24)
    a.ld_a(0xFF); a.ldh_n_a(0x25)
    a.ld_a(0x80); a.ldh_n_a(0x1A)
    a.ld_a(0x20); a.ldh_n_a(0x1C)

    # LYC = 16 STAT split (top 16px = stationary HUD $9C00, below = scrolling stars $9800!)
    a.ld_a(16);   a.ldh_n_a(0x45)  # LYC = 16
    a.ld_a(0x40); a.ldh_n_a(0x41)  # STAT LYC=LY IRQ enable
    a.ld_a(0x9B); a.ldh_n_a(0x40)  # LCDC = ON, $9C00 BG, $8000 tiles, sprites ON
    a.ld_a(0x0B); a.ldh_n_a(0xFF)  # IE = VBlank (1) | STAT (2) | Serial (8)
    a.xor_a();    a.ldh_n_a(0x0F)
    a.ei()

    # =====================================================================
    # MAIN 60 Hz LOOP
    # =====================================================================
    a.label("main_loop")
    a.halt()
    a.ld_a_a16(VBL_FLAG); a.and_a(); a.jr_z("main_loop")
    a.xor_a(); a.ld_a16_a(VBL_FLAG)

    a.ld_a_a16(FRAME_LO); a.inc_a(); a.ld_a16_a(FRAME_LO)
    a.ld_a_a16(STAR_Y); a.dec_a(); a.ld_a16_a(STAR_Y)

    # Read Joypad
    a.ld_a(0x20); a.ldh_n_a(0x00); a.ldh_a_n(0x00); a.ldh_a_n(0x00)
    a.cpl(); a.and_n(0x0F); a.ld_r_r("b", "a")
    a.ld_a(0x10); a.ldh_n_a(0x00); a.ldh_a_n(0x00); a.ldh_a_n(0x00)
    a.cpl(); a.and_n(0x0F); a.swap_a(); a.or_b()
    a.ld_a16_a(JOY_CUR)
    a.ld_a(0x30); a.ldh_n_a(0x00)

    # Move Local Starfighter (Left/Right, speed 2 px/fr, bounds 8..136)
    a.ld_a_a16(JOY_CUR); a.ld_r_r("b", "a")
    a.bit_b(0); a.jr_z("p1_no_r")
    a.ld_a_a16(P1_X); a.cp_n(134); a.jr_nc("p1_no_r")
    a.add_a(2); a.ld_a16_a(P1_X)
    a.label("p1_no_r")
    a.bit_b(1); a.jr_z("p1_no_l")
    a.ld_a_a16(P1_X); a.cp_n(10); a.jr_c("p1_no_l")
    a.sub_n(2); a.ld_a16_a(P1_X)
    a.label("p1_no_l")

    # Fire local laser on A/B (bits 4..5)
    a.xor_a(); a.ld_a16_a(FIRE_FLAG)
    a.ld_a_a16(B1_ACT); a.and_a(); a.jr_nz("after_p1_fire")
    a.ld_a_a16(JOY_CUR); a.and_n(0x30); a.jr_z("after_p1_fire")
    a.ld_a(1); a.ld_a16_a(B1_ACT); a.ld_a16_a(FIRE_FLAG)
    a.ld_a_a16(P1_X); a.add_a(4); a.ld_a16_a(B1_X)
    a.ld_a(112); a.ld_a16_a(B1_Y)
    # Laser SFX on CH1 sweep
    a.ld_a(0x1C); a.ldh_n_a(0x10)
    a.ld_a(0x40); a.ldh_n_a(0x11)
    a.ld_a(0xF1); a.ldh_n_a(0x12)
    a.ld_a(0x80); a.ldh_n_a(0x13)
    a.ld_a(0x87); a.ldh_n_a(0x14)
    a.label("after_p1_fire")

    # Process Link Cable byte received via Serial IRQ ($0058)!
    a.ld_a_a16(LINK_NEW); a.and_a(); a.jr_z("check_ai")
    a.xor_a(); a.ld_a16_a(LINK_NEW)
    a.ld_a_a16(LINK_RX)
    a.cp_n(0xFF); a.jr_z("link_solo")
    # Valid Link peer byte! Format: b7=1, b5=fire, b4..0 = x_col (0..19)
    a.ld_r_r("b", "a")
    a.ld_a(1); a.ld_a16_a(LINK_ON)
    a.ld_r_r("a", "b"); a.and_n(0x1F)
    # P2_X = x_col * 8 + 4
    a.sla_a(); a.sla_a(); a.sla_a(); a.add_a(4)
    a.cp_n(136); a.jr_c("p2x_ok"); a.ld_a(136)
    a.label("p2x_ok")
    a.ld_a16_a(P2_X)
    # Did peer fire? (bit 5)
    a.bit_b(5); a.jr_z("after_p2")
    a.ld_a_a16(B2_ACT); a.and_a(); a.jr_nz("after_p2")
    a.ld_a(1); a.ld_a16_a(B2_ACT)
    a.ld_a_a16(P2_X); a.add_a(4); a.ld_a16_a(B2_X)
    a.ld_a(40); a.ld_a16_a(B2_Y)
    a.jr("after_p2")

    a.label("link_solo")
    a.xor_a(); a.ld_a16_a(LINK_ON)
    a.label("check_ai")
    a.ld_a_a16(LINK_ON); a.and_a(); a.jr_nz("after_p2")
    # Smart solo AI opponent
    a.ld_a_a16(P2_X); a.ld_r_r("b", "a")
    a.ld_a_a16(P2_AI_DIR); a.add_a_b()
    a.cp_n(12); a.jr_c("ai_flip")
    a.cp_n(134); a.jr_c("ai_ok")
    a.label("ai_flip")
    a.ld_a_a16(P2_AI_DIR); a.cpl(); a.inc_a(); a.ld_a16_a(P2_AI_DIR)
    a.ld_r_r("a", "b")
    a.label("ai_ok")
    a.ld_a16_a(P2_X)
    # AI shoots every 32 frames
    a.ld_a_a16(B2_ACT); a.and_a(); a.jr_nz("after_p2")
    a.ld_a_a16(FRAME_LO); a.and_n(0x1F); a.jr_nz("after_p2")
    a.ld_a(1); a.ld_a16_a(B2_ACT)
    a.ld_a_a16(P2_X); a.add_a(4); a.ld_a16_a(B2_X)
    a.ld_a(40); a.ld_a16_a(B2_Y)

    a.label("after_p2")
    # Queue next Link Cable packet ($FF01 SB, $FF02 SC = $81) if not already armed
    a.ldh_a_n(0x02); a.bit_a(7); a.jr_nz("skip_tx")
    a.ld_a_a16(P1_X); a.srl_a(); a.srl_a(); a.srl_a(); a.and_n(0x1F)
    a.or_n(0x80)
    a.ld_r_r("b", "a")
    a.ld_a_a16(FIRE_FLAG); a.and_a(); a.jr_z("tx_nof")
    a.ld_r_r("a", "b"); a.or_n(0x20); a.ld_r_r("b", "a")
    a.label("tx_nof")
    a.ld_r_r("a", "b"); a.ldh_n_a(0x01)  # SB
    a.ld_a(0x81); a.ldh_n_a(0x02)        # SC = Start + Internal Clock
    a.label("skip_tx")

    # Move B1 (local laser up) & check hit on P2
    a.ld_a_a16(B1_ACT); a.and_a(); a.jr_z("upd_b2")
    a.ld_a_a16(B1_Y); a.sub_n(3); a.ld_a16_a(B1_Y)
    a.cp_n(22); a.jr_nc("chk_b1_hit")
    a.xor_a(); a.ld_a16_a(B1_ACT); a.jr("upd_b2")
    a.label("chk_b1_hit")
    a.cp_n(40); a.jr_nc("upd_b2")
    a.ld_a_a16(P2_X); a.ld_r_r("b", "a")
    a.ld_a_a16(B1_X); a.sub_b(); a.add_a(4); a.cp_n(20); a.jr_nc("upd_b2")
    # HIT P2!
    a.xor_a(); a.ld_a16_a(B1_ACT)
    a.ld_a_a16(SC1); a.inc_a(); a.ld_a16_a(SC1)
    a.ld_a(12); a.ld_a16_a(HIT_TMR)
    a.ld_a_a16(P2_X); a.add_a(4); a.ld_a16_a(HIT_X)
    a.ld_a(28); a.ld_a16_a(HIT_Y)
    a.ld_a(0x10); a.ldh_n_a(0x20); a.ld_a(0xF3); a.ldh_n_a(0x21)
    a.ld_a(0x55); a.ldh_n_a(0x22); a.ld_a(0xC0); a.ldh_n_a(0x23)

    # Move B2 (opponent laser down) & check hit on P1
    a.label("upd_b2")
    a.ld_a_a16(B2_ACT); a.and_a(); a.jr_z("upd_exp")
    a.ld_a_a16(B2_Y); a.add_a(3); a.ld_a16_a(B2_Y)
    a.cp_n(136); a.jr_c("chk_b2_hit")
    a.xor_a(); a.ld_a16_a(B2_ACT); a.jr("upd_exp")
    a.label("chk_b2_hit")
    a.cp_n(114); a.jr_c("upd_exp")
    a.ld_a_a16(P1_X); a.ld_r_r("b", "a")
    a.ld_a_a16(B2_X); a.sub_b(); a.add_a(4); a.cp_n(20); a.jr_nc("upd_exp")
    # HIT P1!
    a.xor_a(); a.ld_a16_a(B2_ACT)
    a.ld_a_a16(SC2); a.inc_a(); a.ld_a16_a(SC2)
    a.ld_a(12); a.ld_a16_a(HIT_TMR)
    a.ld_a_a16(P1_X); a.add_a(4); a.ld_a16_a(HIT_X)
    a.ld_a(122); a.ld_a16_a(HIT_Y)
    a.ld_a(0x10); a.ldh_n_a(0x20); a.ld_a(0xE2); a.ldh_n_a(0x21)
    a.ld_a(0x63); a.ldh_n_a(0x22); a.ld_a(0xC0); a.ldh_n_a(0x23)

    a.label("upd_exp")
    a.ld_a_a16(HIT_TMR); a.and_a(); a.jr_z("do_mus")
    a.dec_a(); a.ld_a16_a(HIT_TMR)

    a.label("do_mus")
    a.call("step_music")
    a.call("build_oam")
    a.jp("main_loop")

    # ---- build_oam() ----
    a.label("build_oam")
    a.ld_hl(OAM_BUF)
    # P1 Starfighter (4 sprites at Y=118, X=P1_X)
    a.ld_a_a16(P1_X); a.add_a(8); a.ld_r_r("e", "a")
    a.ld_a(118 + 16); a.ld_hli_a(); a.ld_r_r("a", "e"); a.ld_hli_a(); a.ld_a(46); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    a.ld_a(118 + 16); a.ld_hli_a(); a.ld_r_r("a", "e"); a.add_a(8); a.ld_hli_a(); a.ld_a(47); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    a.ld_a(126 + 16); a.ld_hli_a(); a.ld_r_r("a", "e"); a.ld_hli_a(); a.ld_a(48); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    a.ld_a(126 + 16); a.ld_hli_a(); a.ld_r_r("a", "e"); a.add_a(8); a.ld_hli_a(); a.ld_a(49); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()

    # P2 Opponent Starfighter (Y-flipped 0x40 + OBP1 0x10 = 0x50, at Y=24, X=P2_X)
    a.ld_a_a16(P2_X); a.add_a(8); a.ld_r_r("e", "a")
    a.ld_a(24 + 16); a.ld_hli_a(); a.ld_r_r("a", "e"); a.ld_hli_a(); a.ld_a(48); a.ld_hli_a(); a.ld_a(0x50); a.ld_hli_a()
    a.ld_a(24 + 16); a.ld_hli_a(); a.ld_r_r("a", "e"); a.add_a(8); a.ld_hli_a(); a.ld_a(49); a.ld_hli_a(); a.ld_a(0x50); a.ld_hli_a()
    a.ld_a(32 + 16); a.ld_hli_a(); a.ld_r_r("a", "e"); a.ld_hli_a(); a.ld_a(46); a.ld_hli_a(); a.ld_a(0x50); a.ld_hli_a()
    a.ld_a(32 + 16); a.ld_hli_a(); a.ld_r_r("a", "e"); a.add_a(8); a.ld_hli_a(); a.ld_a(47); a.ld_hli_a(); a.ld_a(0x50); a.ld_hli_a()

    # 3 Center asteroid bunkers (Y=74, X=24, 76, 128)
    for bx in (24, 76, 128):
        a.ld_a(74 + 16); a.ld_hli_a(); a.ld_a(bx + 8); a.ld_hli_a()
        a.ld_a(45); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()

    # Laser 1
    a.ld_a_a16(B1_ACT); a.and_a(); a.jr_z("no_b1")
    a.ld_a_a16(B1_Y); a.add_a(16); a.ld_hli_a()
    a.ld_a_a16(B1_X); a.add_a(8);  a.ld_hli_a()
    a.ld_a(50); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    a.jr("do_b2")
    a.label("no_b1")
    a.xor_a(); a.ld_hli_a(); a.ld_hli_a(); a.ld_hli_a(); a.ld_hli_a()

    # Laser 2
    a.label("do_b2")
    a.ld_a_a16(B2_ACT); a.and_a(); a.jr_z("no_b2")
    a.ld_a_a16(B2_Y); a.add_a(16); a.ld_hli_a()
    a.ld_a_a16(B2_X); a.add_a(8);  a.ld_hli_a()
    a.ld_a(50); a.ld_hli_a(); a.ld_a(0x10); a.ld_hli_a()
    a.jr("do_hit")
    a.label("no_b2")
    a.xor_a(); a.ld_hli_a(); a.ld_hli_a(); a.ld_hli_a(); a.ld_hli_a()

    # Explosion burst
    a.label("do_hit")
    a.ld_a_a16(HIT_TMR); a.and_a(); a.jr_z("no_hit")
    a.ld_a_a16(HIT_Y); a.add_a(16); a.ld_hli_a()
    a.ld_a_a16(HIT_X); a.add_a(8);  a.ld_hli_a()
    a.ld_a(51); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    a.ret()
    a.label("no_hit")
    a.xor_a(); a.ld_hli_a(); a.ld_hli_a(); a.ld_hli_a(); a.ld_hli_a()
    a.ret()

    # ---- Energetic Space Synth Music (CH2 + CH3) ----
    a.label("step_music")
    a.ld_a_a16(MUS_TMR); a.dec_a(); a.ld_a16_a(MUS_TMR); a.ret_nz()
    a.ld_a(8); a.ld_a16_a(MUS_TMR)
    a.ld_a_a16(MUS_STEP); a.ld_r_r("e", "a")
    a.inc_a(); a.and_n(0x07); a.ld_a16_a(MUS_STEP)
    a.ld_hl("sp_mel"); a.ld_d(0); a.add_hl_de(); a.add_hl_de()
    a.ld_a_hli(); a.ld_r_r("b", "a"); a.ld_a_hli(); a.ld_r_r("c", "a")
    a.ld_a(0x80); a.ldh_n_a(0x16); a.ld_a(0xA2); a.ldh_n_a(0x17)
    a.ld_r_r("a", "b"); a.ldh_n_a(0x18); a.ld_r_r("a", "c"); a.or_n(0x80); a.ldh_n_a(0x19)
    a.ld_hl("sp_bas"); a.ld_d(0); a.add_hl_de(); a.add_hl_de()
    a.ld_a_hli(); a.ldh_n_a(0x1D); a.ld_a_hli(); a.or_n(0x80); a.ldh_n_a(0x1E)
    a.ret()

    # ---- STAT ISR ($0048) at LY=16: switch from stationary HUD to scrolling Starfield! ----
    a.label("stat_isr")
    a.push_af()
    a.ld_a_a16(STAR_Y); a.ldh_n_a(0x42)  # SCY = STAR_Y
    a.ld_a(0x93); a.ldh_n_a(0x40)        # LCDC = $9800 scrolling starfield map + sprites
    a.pop_af()
    a.reti()

    # ---- Serial ISR ($0058): Game Boy Link Cable byte received! ----
    a.label("serial_isr")
    a.push_af()
    a.ldh_a_n(0x01); a.ld_a16_a(LINK_RX)
    a.ld_a(1); a.ld_a16_a(LINK_NEW)
    a.pop_af()
    a.reti()

    # ---- VBlank ISR ($0040): restore HUD map $9C00 for LY=0..15 + OAM DMA + scores/mode ----
    a.label("vblank_isr")
    a.push_af(); a.push_bc(); a.push_de(); a.push_hl()
    a.xor_a(); a.ldh_n_a(0x42)   # SCY = 0 for top HUD
    a.ld_a(0x9B); a.ldh_n_a(0x40) # LCDC = $9C00 stationary HUD
    a.ld_a(0xC0); a.ldh_n_a(0x46) # OAM DMA

    # Update P1 & P2 score digits on $9C00
    a.ld_a_a16(SC1); a.ld_r_r("b", "a")
    a.swap_a(); a.and_n(0x0F); a.add_a(1); a.ld_a16_a(0x9C03)
    a.ld_r_r("a", "b"); a.and_n(0x0F); a.add_a(1); a.ld_a16_a(0x9C04)
    a.ld_a_a16(SC2); a.ld_r_r("b", "a")
    a.swap_a(); a.and_n(0x0F); a.add_a(1); a.ld_a16_a(0x9C12)
    a.ld_r_r("a", "b"); a.and_n(0x0F); a.add_a(1); a.ld_a16_a(0x9C13)

    # Show "LINK 2P" or "SOLO AI" at $9C07..$9C0D
    a.ld_a_a16(LINK_ON); a.and_a(); a.jr_z("hud_solo")
    a.ld_hl("txt_link"); a.jr("hud_cp")
    a.label("hud_solo")
    a.ld_hl("txt_solo")
    a.label("hud_cp")
    a.ld_de(0x9C07); a.ld_b(7)
    a.label("hud_l")
    a.ld_a_hli(); a.ld_de_a(); a.inc_de(); a.dec_b(); a.jr_nz("hud_l")

    a.ld_a(1); a.ld_a16_a(VBL_FLAG)
    a.pop_hl(); a.pop_de(); a.pop_bc(); a.pop_af()
    a.reti()

    def gb_f(hz): return max(0, min(2047, int(round(2048 - 131072.0 / hz))))
    def gb_w(hz): return max(0, min(2047, int(round(2048 - 65536.0 / hz))))

    a.label("sp_mel")
    for hz in [440, 523, 659, 523, 587, 659, 784, 659]: a.dw(gb_f(hz))
    a.label("sp_bas")
    for hz in [110, 110, 131, 131, 147, 147, 165, 131]: a.dw(gb_w(hz))
    a.label("txt_link"); a.db(encode_text_row("LINK 2P", 7))
    a.label("txt_solo"); a.db(encode_text_row("SOLO AI", 7))
    a.label("hud0_data"); a.db(hud_row0)
    a.label("hud1_data"); a.db(hud_row1)
    a.label("tile_data"); a.db(tiles)
    a.label("star_data"); a.db(starfield)

    return finalize_gb_rom(a.finish(), "GB LINK ARENA")


def build_duckdash():
    """
    Authentic 32 KiB Mega Duck / Cougar Boy (.BIN) Cartridge: DUCK DASH!
      - Boots directly at $0000 (NO Nintendo logo — pure Mega Duck!)
      - Uses 100% real Mega Duck I/O addresses:
          $FF10 LCDC (MD bit layout: b7=LCD, b6=BG, b4=$8000 tiles, b0=OBJ!)
          $FF12/$FF13 SCY/SCX, $FF14 OBP0, $FF18 LY, $FF1A OAM DMA, $FF1B BGP
          $FF20-$FF29 & $FF44-$FF46 Mega Duck shuffled audio (nybble-swapped $FF21/$FF27!)
      - Gameplay: Scroll across the river, jump with A/B/Up over floating rocks,
        grab sparkling coins, upbeat Mega Duck chiptune!
    """
    a = SM83Asm(32768)

    # Tiles 0..37 = shared font + space, 38=cloud, 39=water wave, 40=ground, 41=duck, 42=rock, 43=coin
    tiles = bytearray(make_font_tiles())
    tiles.extend(tile_from_art([
        "........", "..----..", ".------.", "--------",
        ".------.", "........", "........", "........",
    ]))  # 38: cloud
    tiles.extend(tile_from_art([
        "........", "........", "..++..++", ".+++++++",
        "++++++++", "++++++++", "++++++++", "++++++++",
    ]))  # 39: water wave
    tiles.extend(tile_from_art([
        "########", "++++++++", "+#+++#++", "++++++++",
        "+++#+++#", "++++++++", "########", "++++++++",
    ]))  # 40: river bed
    tiles.extend(tile_from_art([
        "..####..", ".#++#+#.", ".######+", "#####...",
        ".######.", ".##++##.", "..####..", "..#..#..",
    ]))  # 41: Mega Duck hero!
    tiles.extend(tile_from_art([
        "..####..", ".#++++#.", "#++##++#", "#+####+#",
        "########", "########", ".######.", "..####..",
    ]))  # 42: boulder
    tiles.extend(tile_from_art([
        "..####..", ".#----#.", "#--##--#", "#--##--#",
        "#--##--#", "#--##--#", ".#----#.", "..####..",
    ]))  # 43: coin

    # $0000: Mega Duck boot entry!
    a.org(0x0000)
    a.di()
    a.jp("start")

    # $0040: VBlank ISR
    a.org(0x0040)
    a.jp("vblank_isr")

    # RAM vars ($C100..)
    VBL_FL   = 0xC100
    SCROLLX  = 0xC101
    DUCK_Y   = 0xC102
    DUCK_VY  = 0xC103  # signed jump vel (0=ground, <0=up, >0=down)
    ROCK_X   = 0xC104
    COIN_X   = 0xC105
    COIN_Y   = 0xC106
    SCORE    = 0xC107
    MUS_TMR  = 0xC108
    MUS_IDX  = 0xC109
    TICK     = 0xC10A

    a.org(0x0150)
    a.label("start")
    a.ld_sp(0xFFFE)
    # Turn off Mega Duck LCD via $FF10 = 0
    a.xor_a(); a.ldh_n_a(0x10)

    # Clear OAM shadow $C000..$C09F
    a.ld_hl(0xC000); a.ld_b(160); a.xor_a()
    a.label("clr_oam"); a.ld_hli_a(); a.dec_b(); a.jr_nz("clr_oam")

    # Copy tiles -> $8000
    a.ld_hl("md_tiles"); a.ld_de(0x8000); a.ld_bc(len(tiles))
    a.label("cp_tl")
    a.ld_a_hli(); a.ld_de_a(); a.inc_de(); a.dec_bc()
    a.ld_r_r("a", "b"); a.or_c(); a.jr_nz("cp_tl")

    # Clear BG map $9800..$9BFF with space (0)
    a.ld_hl(0x9800); a.ld_bc(1024); a.xor_a()
    a.label("clr_bg")
    a.ld_hli_a(); a.dec_bc(); a.ld_r_r("a", "b"); a.or_c(); a.jr_nz("clr_bg")

    # Draw title on Window map $9C00 (row 0: "MEGA DUCK DASH  00")
    a.ld_hl("md_hdr"); a.ld_de(0x9C00); a.ld_b(20)
    a.label("cp_hdr")
    a.ld_a_hli(); a.ld_de_a(); a.inc_de(); a.dec_b(); a.jr_nz("cp_hdr")

    # Draw clouds on BG row 4, water waves on row 15, river bed on rows 16..17
    a.ld_hl(0x9800 + 4 * 32); a.ld_b(32)
    a.label("dr_cld")
    a.ld_r_r("a", "b"); a.and_n(0x07); a.cp_n(2); a.ld_a(0); a.jr_nc("nc_s"); a.ld_a(38)
    a.label("nc_s"); a.ld_hli_a(); a.dec_b(); a.jr_nz("dr_cld")

    a.ld_hl(0x9800 + 15 * 32); a.ld_b(32); a.ld_a(39)
    a.label("dr_w"); a.ld_hli_a(); a.dec_b(); a.jr_nz("dr_w")
    a.ld_hl(0x9800 + 16 * 32); a.ld_b(64); a.ld_a(40)
    a.label("dr_g"); a.ld_hli_a(); a.dec_b(); a.jr_nz("dr_g")

    # Init game state
    a.xor_a()
    a.ld_a16_a(VBL_FL); a.ld_a16_a(SCROLLX); a.ld_a16_a(DUCK_VY)
    a.ld_a16_a(SCORE); a.ld_a16_a(MUS_IDX); a.ld_a16_a(TICK)
    a.ld_a(112); a.ld_a16_a(DUCK_Y)
    a.ld_a(148); a.ld_a16_a(ROCK_X)
    a.ld_a(108); a.ld_a16_a(COIN_X)
    a.ld_a(92);  a.ld_a16_a(COIN_Y)
    a.ld_a(1);   a.ld_a16_a(MUS_TMR)

    # Mega Duck Audio init ($FF45=NR52, $FF44=NR50, $FF46=NR51)
    a.ld_a(0x80); a.ldh_n_a(0x45)
    a.ld_a(0x77); a.ldh_n_a(0x44)
    a.ld_a(0xFF); a.ldh_n_a(0x46)

    # Mega Duck Palettes & Window ($FF1B=BGP, $FF14=OBP0, $FF15=OBP1, $FF16=WY=0, $FF17=WX=7)
    a.ld_a(0xE4); a.ldh_n_a(0x1B); a.ldh_n_a(0x14); a.ldh_n_a(0x15)
    a.xor_a(); a.ldh_n_a(0x12); a.ldh_n_a(0x13)
    # Turn ON Mega Duck LCD via $FF10 = 0xD1 (b7=LCD, b6=BG, b4=$8000 tiles, b0=OBJ!)
    a.ld_a(0xD1); a.ldh_n_a(0x10)

    # Enable VBlank IRQ ($FFFF = 1)
    a.ld_a(0x01); a.ld_a16_a(0xFFFF)
    a.ei()

    # Main 60 Hz Loop
    a.label("md_loop")
    a.halt()
    a.ld_a_a16(VBL_FL); a.and_a(); a.jr_z("md_loop")
    a.xor_a(); a.ld_a16_a(VBL_FL)

    a.ld_a_a16(TICK); a.inc_a(); a.ld_a16_a(TICK)
    # Scroll river background via Mega Duck SCX ($FF13)
    a.ld_a_a16(SCROLLX); a.inc_a(); a.ld_a16_a(SCROLLX)

    # Read joypad ($FF00) for jump (A/B or Up)
    a.ld_a(0x10); a.ldh_n_a(0x00); a.ldh_a_n(0x00); a.ld_r_r("b", "a")  # buttons (low nibble active-low)
    a.ld_a(0x20); a.ldh_n_a(0x00); a.ldh_a_n(0x00); a.ld_r_r("c", "a")  # dpad (b2=Up)
    a.ld_a_a16(DUCK_Y); a.cp_n(112); a.jr_nz("in_air")
    a.ld_r_r("a", "b"); a.and_n(0x03); a.cp_n(0x03); a.jr_nz("do_jump")
    a.ld_r_r("a", "c"); a.bit_a(2); a.jr_nz("done_phys")
    a.label("do_jump")
    a.ld_a(0xFC); a.ld_a16_a(DUCK_VY)  # -4 upward burst!
    # Mega Duck CH1 Jump SFX ($FF20=NR10, $FF22=NR11, $FF21=NR12 nybble-swapped!, $FF23=NR13, $FF24=NR14)
    a.ld_a(0x15); a.ldh_n_a(0x20)
    a.ld_a(0x80); a.ldh_n_a(0x22)
    a.ld_a(0x2F); a.ldh_n_a(0x21)  # swapped 0xF2 -> vol=15, env dec 2!
    a.ld_a(0x40); a.ldh_n_a(0x23)
    a.ld_a(0x86); a.ldh_n_a(0x24)
    a.jr("in_air")

    a.label("in_air")
    a.ld_a_a16(DUCK_Y); a.ld_r_r("b", "a")
    a.ld_a_a16(DUCK_VY); a.add_a_b()
    a.cp_n(112); a.jr_c("y_ok")
    a.ld_a(112); a.ld_a16_a(DUCK_Y); a.xor_a(); a.ld_a16_a(DUCK_VY); a.jr("done_phys")
    a.label("y_ok")
    a.ld_a16_a(DUCK_Y)
    a.ld_a_a16(TICK); a.and_n(0x03); a.jr_nz("done_phys")
    a.ld_a_a16(DUCK_VY); a.inc_a(); a.ld_a16_a(DUCK_VY)
    a.label("done_phys")

    # Move rock & coin left
    a.ld_a_a16(ROCK_X); a.sub_n(2); a.jr_nc("rk_ok"); a.ld_a(168)
    a.label("rk_ok"); a.ld_a16_a(ROCK_X)
    a.ld_a_a16(COIN_X); a.dec_a(); a.jr_nc("cn_ok"); a.ld_a(164)
    a.label("cn_ok"); a.ld_a16_a(COIN_X)

    # Collect coin? (Duck X=32, Y=DUCK_Y)
    a.ld_a_a16(COIN_X); a.sub_n(26); a.cp_n(14); a.jr_nc("no_cn")
    a.ld_a_a16(DUCK_Y); a.ld_r_r("b", "a"); a.ld_a_a16(COIN_Y); a.sub_b(); a.add_a(8); a.cp_n(16); a.jr_nc("no_cn")
    a.ld_a(164); a.ld_a16_a(COIN_X)
    a.ld_a_a16(SCORE); a.inc_a(); a.cp_n(100); a.jr_c("sc_ok"); a.xor_a(); a.label("sc_ok"); a.ld_a16_a(SCORE)
    a.ld_a(0x2F); a.ldh_n_a(0x21); a.ld_a(0xC0); a.ldh_n_a(0x23); a.ld_a(0x87); a.ldh_n_a(0x24)
    a.label("no_cn")

    # Update 3 OAM sprites in $C000 (Duck, Rock, Coin)
    a.ld_hl(0xC000)
    a.ld_a_a16(DUCK_Y); a.add_a(16); a.ld_hli_a(); a.ld_a(40); a.ld_hli_a(); a.ld_a(41); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    a.ld_a(112 + 16); a.ld_hli_a(); a.ld_a_a16(ROCK_X); a.ld_hli_a(); a.ld_a(42); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()
    a.ld_a_a16(COIN_Y); a.add_a(16); a.ld_hli_a(); a.ld_a_a16(COIN_X); a.ld_hli_a(); a.ld_a(43); a.ld_hli_a(); a.xor_a(); a.ld_hli_a()

    # Upbeat Mega Duck CH2 chiptune ($FF25=NR21, $FF27=NR22 nybble-swapped!, $FF28=NR23, $FF29=NR24)
    a.ld_a_a16(MUS_TMR); a.dec_a(); a.ld_a16_a(MUS_TMR); a.jp_nz("md_loop")
    a.ld_a(12); a.ld_a16_a(MUS_TMR)
    a.ld_a_a16(MUS_IDX); a.ld_r_r("e", "a"); a.inc_a(); a.and_n(0x07); a.ld_a16_a(MUS_IDX)
    a.ld_hl("md_mel"); a.ld_d(0); a.add_hl_de(); a.add_hl_de()
    a.ld_a(0x80); a.ldh_n_a(0x25)
    a.ld_a(0x2B); a.ldh_n_a(0x27)  # nybble-swapped 0xB2 -> vol=11, dec=2!
    a.ld_a_hli(); a.ldh_n_a(0x28)
    a.ld_a_hli(); a.or_n(0x80); a.ldh_n_a(0x29)
    a.jp("md_loop")

    # VBlank ISR: update SCX ($FF13), OAM DMA ($FF1A), and top score digits on BG row 1
    a.label("vblank_isr")
    a.push_af(); a.push_bc(); a.push_hl()
    a.ld_a_a16(SCROLLX); a.ldh_n_a(0x13)
    a.ld_a(0xC0); a.ldh_n_a(0x1A)  # Mega Duck OAM DMA!
    a.ld_a(1); a.ld_a16_a(VBL_FL)
    a.pop_hl(); a.pop_bc(); a.pop_af()
    a.reti()

    def gb_f(hz): return max(0, min(2047, int(round(2048 - 131072.0 / hz))))
    a.label("md_mel")
    for hz in [523, 659, 784, 659, 587, 659, 880, 784]: a.dw(gb_f(hz))
    a.label("md_hdr"); a.db(encode_text_row("MEGA DUCK DASH  00  ", 20))
    a.label("md_tiles"); a.db(tiles)

    return a.finish()


def main():
    root = pathlib.Path(__file__).resolve().parent.parent / "default"
    root.mkdir(parents=True, exist_ok=True)
    q = build_gbquest()
    (root / "GBQUEST.GB").write_bytes(q)
    l = build_gblink()
    (root / "GBLINK.GB").write_bytes(l)
    d = build_duckdash()
    (root / "DUCKDASH.BIN").write_bytes(d)
    print(f"Generated GBQUEST.GB ({len(q)} B), GBLINK.GB ({len(l)} B), DUCKDASH.BIN ({len(d)} B, Mega Duck)")


if __name__ == "__main__":
    main()
