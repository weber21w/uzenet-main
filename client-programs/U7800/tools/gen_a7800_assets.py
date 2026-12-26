#!/usr/bin/env python3
"""
Generate U7800 assets:
  1. a7800_io_vm_gen.h     (compiles a7800_io_vm.c with vmcc.py + embeds PROGMEM code & NTSC LUT)
  2. a7800_os_gen.h        (built-in 4 KiB Open 7800 Boot Splash with MARIA Indirect text, 160B, DLI)
  3. default/A78SPACE.A78  (16,512 B .A78 1P 1:1 160x192 160A+160B shooter: Star ProSystem)
  4. default/A78DUEL.A78   (16,512 B .A78 2P 1:1 160x192 MARIA arena: ProSystem Duel for [NET2P])
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
VMCC = REPO / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"

# =============================================================================
# 1. Authentic Atari 7800 MARIA 4x8 Indirect Font (160A 1-byte/char, 4 px wide!)
#    4 pixels/byte (2bpp) -> fits 40 crisp characters across 160px 1:1!
# =============================================================================
FONT_4X7 = {
    ' ': [0,0,0,0,0,0,0],
    '-': [0,0,0,0xE,0,0,0],
    ':': [0,4,0,0,0,4,0],
    '!': [4,4,4,4,4,0,4],
    '/': [1,2,2,4,4,8,8],
    '0': [0x6,0x9,0xB,0xD,0x9,0x9,0x6],
    '1': [0x4,0xC,0x4,0x4,0x4,0x4,0xE],
    '2': [0x6,0x9,0x1,0x2,0x4,0x8,0xF],
    '3': [0xE,0x1,0x1,0x6,0x1,0x1,0xE],
    '4': [0x2,0x6,0xA,0xF,0x2,0x2,0x2],
    '5': [0xF,0x8,0xE,0x1,0x1,0x9,0x6],
    '6': [0x6,0x8,0xE,0x9,0x9,0x9,0x6],
    '7': [0xF,0x1,0x2,0x4,0x4,0x4,0x4],
    '8': [0x6,0x9,0x9,0x6,0x9,0x9,0x6],
    '9': [0x6,0x9,0x9,0x7,0x1,0x2,0xC],
    'A': [0x6,0x9,0x9,0xF,0x9,0x9,0x9],
    'B': [0xE,0x9,0x9,0xE,0x9,0x9,0xE],
    'C': [0x7,0x8,0x8,0x8,0x8,0x8,0x7],
    'D': [0xE,0x9,0x9,0x9,0x9,0x9,0xE],
    'E': [0xF,0x8,0x8,0xE,0x8,0x8,0xF],
    'F': [0xF,0x8,0x8,0xE,0x8,0x8,0x8],
    'G': [0x7,0x8,0x8,0xB,0x9,0x9,0x7],
    'H': [0x9,0x9,0x9,0xF,0x9,0x9,0x9],
    'I': [0xE,0x4,0x4,0x4,0x4,0x4,0xE],
    'J': [0x3,0x1,0x1,0x1,0x9,0x9,0x6],
    'K': [0x9,0xA,0xC,0xC,0xA,0x9,0x9],
    'L': [0x8,0x8,0x8,0x8,0x8,0x8,0xF],
    'M': [0x9,0xF,0xF,0x9,0x9,0x9,0x9],
    'N': [0x9,0xD,0xF,0xB,0x9,0x9,0x9],
    'O': [0x6,0x9,0x9,0x9,0x9,0x9,0x6],
    'P': [0xE,0x9,0x9,0xE,0x8,0x8,0x8],
    'Q': [0x6,0x9,0x9,0x9,0xB,0xA,0x7],
    'R': [0xE,0x9,0x9,0xE,0xA,0x9,0x9],
    'S': [0x7,0x8,0x8,0x6,0x1,0x1,0xE],
    'T': [0xE,0x4,0x4,0x4,0x4,0x4,0x4],
    'U': [0x9,0x9,0x9,0x9,0x9,0x9,0x6],
    'V': [0x9,0x9,0x9,0x9,0x9,0x6,0x6],
    'W': [0x9,0x9,0x9,0x9,0xF,0xF,0x9],
    'X': [0x9,0x9,0x6,0x6,0x6,0x9,0x9],
    'Y': [0x9,0x9,0x9,0x6,0x4,0x4,0x4],
    'Z': [0xF,0x1,0x2,0x4,0x8,0x8,0xF],
}
FONT_ORDER = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-:!/"

def pack_160a_row(s):
    """Pack 4*N chars ('0'..'3') into N MARIA 160A bytes (4 pixels/byte)."""
    assert len(s) % 4 == 0
    out = bytearray()
    for i in range(0, len(s), 4):
        b = 0
        for k in range(4):
            ch = s[i + k]
            v = 0 if ch in '. ' else (int(ch) & 3)
            b = (b << 2) | v
        out.append(b)
    return bytes(out)

def pack_160b_row(pairs):
    """Pack 2*N (subpal 0..3, col 0..3) tuples into N authentic MARIA 160B 12-color bytes."""
    assert len(pairs) % 2 == 0
    out = bytearray()
    for i in range(0, len(pairs), 2):
        p0, c0 = pairs[i]
        p1, c1 = pairs[i + 1]
        b = ((c0 & 3) << 6) | ((c1 & 3) << 4) | ((p0 & 3) << 2) | (p1 & 3)
        out.append(b)
    return bytes(out)

def encode_7800_text(s, width=None):
    out = bytearray()
    for ch in s.upper():
        idx = FONT_ORDER.find(ch)
        if idx < 0: idx = 0
        out.append(idx)
    if width is not None:
        if len(out) < width: out.extend(b'\x00' * (width - len(out)))
        out = out[:width]
    return bytes(out)

def build_maria_gfx_pages():
    """
    Build 8 contiguous 256-byte MARIA graphics pages (2048 B total, upside-down row 7..0!):
      - Chars 0..40: 4x8 160A font (color 3 bright white) -> CHBASE points here!
      - Offset 0x40..0x43 (4 B wide = 8 px): 160B 12-color Hero Starfighter (rows 7..0)
      - Offset 0x48..0x49 (2 B wide = 8 px): 160A Alien Invader A (rows 7..0)
      - Offset 0x4C..0x4D (2 B wide = 8 px): 160A Alien Invader B (rows 7..0)
      - Offset 0x50       (1 B wide = 4 px): 160A Twin Plasma Bolt
      - Offset 0x54..0x57 (4 B wide = 8 px): 160B 12-color Atari Rainbow Star
      - Offset 0x58..0x59 (2 B wide = 8 px): 160A P1 Ship (right)
      - Offset 0x5C..0x5D (2 B wide = 8 px): 160A P2 Ship (left)
      - Offset 0x60       (1 B wide = 4 px): 160A Arena Wall / Star tile
    """
    pages = [bytearray(256) for _ in range(8)] # page[row] = MARIA row (7=top, 0=bottom!)

    # 1. Indirect 4x8 font at char codes 0..len(FONT_ORDER)-1 (color 3 = 11b)
    for idx, ch in enumerate(FONT_ORDER):
        glyph = FONT_4X7[ch]
        for y in range(7):
            m = glyph[y]
            b = 0
            for x in range(4):
                c = 3 if (m & (8 >> x)) else 0
                b = (b << 2) | c
            pages[7 - y][idx] = b
        pages[0][idx] = 0x00

    # 2. 160B 12-color Hero Starfighter (8 px wide = 4 bytes/row) at offset 0x40
    # subpal 0 = white/silver/blue, subpal 1 = red/orange/yellow, subpal 2 = cyan/green
    C = {
        '.': (0,0), 'W': (0,3), 'S': (0,2), 'B': (0,1),
        'R': (1,1), 'O': (1,2), 'Y': (1,3), 'C': (2,3),
    }
    hero_art = [
        "...WW...",
        "...CC...",
        "..SWWS..",
        ".RSWWSR.",
        "RRSWWSRR",
        "R.BBBB.R",
        "..OYYO..",
        "...OO...",
    ]
    for y in range(8):
        row_b = pack_160b_row([C[ch] for ch in hero_art[y]])
        pages[7 - y][0x40:0x44] = row_b

    # 3. 160A Alien Invader A (8 px = 2 bytes) at 0x48
    al_a = [
        "..1111..",
        ".122221.",
        "12322321",
        "12222221",
        ".112211.",
        "..1..1..",
        ".1....1.",
        "........",
    ]
    for y in range(8):
        pages[7 - y][0x48:0x4A] = pack_160a_row(al_a[y])

    # 4. 160A Alien Invader B (8 px = 2 bytes) at 0x4C
    al_b = [
        ".2....2.",
        "..2222..",
        ".213312.",
        "22111122",
        "2.2222.2",
        "..2..2..",
        ".2....2.",
        "........",
    ]
    for y in range(8):
        pages[7 - y][0x4C:0x4E] = pack_160a_row(al_b[y])

    # 5. 160A Plasma Bolt (4 px = 1 byte) at 0x50
    bolt = ["..3.", ".23.", ".23.", ".12.", ".12.", "..1.", "....", "...."]
    for y in range(8):
        pages[7 - y][0x50:0x51] = pack_160a_row(bolt[y])

    # 6. 160B 12-color Atari Rainbow Star (8 px = 4 bytes) at 0x54
    star_art = [
        "...YY...",
        "..YWWY..",
        "CCWWWWCC",
        ".CWWWWC.",
        "..OYYO..",
        ".RO..OR.",
        "RR....RR",
        "........",
    ]
    for y in range(8):
        pages[7 - y][0x54:0x58] = pack_160b_row([C[ch] for ch in star_art[y]])

    # 7. 160A P1 Ship (right) at 0x58 & P2 Ship (left) at 0x5C
    p1_art = [
        "11......", "122.....", "12332...", "1233332.",
        "1233332.", "12332...", "122.....", "11......",
    ]
    p2_art = [s[::-1] for s in p1_art]
    for y in range(8):
        pages[7 - y][0x58:0x5A] = pack_160a_row(p1_art[y])
        pages[7 - y][0x5C:0x5E] = pack_160a_row(p2_art[y])

    # 8. Solid wall/star tile at 0x60..0x61
    for y in range(8):
        pages[7 - y][0x60] = 0xFF if y in (0, 7) else 0xC3
        pages[7 - y][0x61] = 0x0C if y == 3 else 0x00

    return b"".join(pages) # 2048 bytes

# =============================================================================
# 2. Compact 6502 Assembler + .A78 Header Builder
# =============================================================================
class Asm6502:
    def __init__(self, org):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self): return self.org + len(self.buf)
    def label(self, n): self.labels[n] = self.pc
    def emit(self, *bs): self.buf.extend(b & 0xFF for b in bs)
    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)): self.buf.extend(v)
            else: self.buf.append(v & 0xFF)
    def dw(self, *vals):
        for v in vals: self._u16(v)
    def _u16(self, v):
        if isinstance(v, str): self.fixups.append((len(self.buf), 'u16', v)); self.buf.extend((0,0))
        else: self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))
    def _rel(self, t): self.fixups.append((len(self.buf), 'rel', t)); self.buf.append(0)
    def pad_to(self, addr, fill=0xEA):
        n = addr - self.pc
        if n < 0: raise ValueError(f"pad_to({addr:#x}) overflow at {self.pc:#x}")
        self.buf.extend([fill] * n)

    def sei(self): self.emit(0x78)
    def cld(self): self.emit(0xD8)
    def clc(self): self.emit(0x18)
    def sec(self): self.emit(0x38)
    def pha(self): self.emit(0x48)
    def pla(self): self.emit(0x68)
    def txa(self): self.emit(0x8A)
    def tya(self): self.emit(0x98)
    def tax(self): self.emit(0xAA)
    def tay(self): self.emit(0xA8)
    def txs(self): self.emit(0x9A)
    def inx(self): self.emit(0xE8)
    def dex(self): self.emit(0xCA)
    def iny(self): self.emit(0xC8)
    def dey(self): self.emit(0x88)
    def asl_a(self): self.emit(0x0A)
    def lsr_a(self): self.emit(0x4A)
    def rts(self): self.emit(0x60)
    def rti(self): self.emit(0x40)

    def lda_imm(self, n): self.emit(0xA9, n)
    def ldx_imm(self, n): self.emit(0xA2, n)
    def ldy_imm(self, n): self.emit(0xA0, n)
    def lda_zp(self, a):  self.emit(0xA5, a)
    def ldx_zp(self, a):  self.emit(0xA6, a)
    def sta_zp(self, a):  self.emit(0x85, a)
    def stx_zp(self, a):  self.emit(0x86, a)
    def sty_zp(self, a):  self.emit(0x84, a)
    def inc_zp(self, a):  self.emit(0xE6, a)
    def dec_zp(self, a):  self.emit(0xC6, a)

    def lda_abs(self, a):  self.emit(0xAD); self._u16(a)
    def sta_abs(self, a):  self.emit(0x8D); self._u16(a)
    def stx_abs(self, a):  self.emit(0x8E); self._u16(a)
    def lda_absx(self, a): self.emit(0xBD); self._u16(a)
    def sta_absx(self, a): self.emit(0x9D); self._u16(a)
    def lda_absy(self, a): self.emit(0xB9); self._u16(a)
    def sta_absy(self, a): self.emit(0x99); self._u16(a)
    def bit_abs(self, a):  self.emit(0x2C); self._u16(a)

    def adc_imm(self, n): self.emit(0x69, n)
    def adc_zp(self, a):  self.emit(0x65, a)
    def sbc_imm(self, n): self.emit(0xE9, n)
    def sbc_zp(self, a):  self.emit(0xE5, a)
    def and_imm(self, n): self.emit(0x29, n)
    def ora_imm(self, n): self.emit(0x09, n)
    def eor_imm(self, n): self.emit(0x49, n)
    def cmp_imm(self, n): self.emit(0xC9, n)
    def cmp_zp(self, a):  self.emit(0xC5, a)
    def cpx_imm(self, n): self.emit(0xE0, n)

    def beq(self, t): self.emit(0xF0); self._rel(t)
    def bne(self, t): self.emit(0xD0); self._rel(t)
    def bcc(self, t): self.emit(0x90); self._rel(t)
    def bcs(self, t): self.emit(0xB0); self._rel(t)
    def bmi(self, t): self.emit(0x30); self._rel(t)
    def bpl(self, t): self.emit(0x10); self._rel(t)
    def jmp(self, t): self.emit(0x4C); self._u16(t)
    def jsr(self, t): self.emit(0x20); self._u16(t)

    def link(self):
        for off, kind, target in self.fixups:
            addr = self.labels[target]
            if kind == 'u16':
                self.buf[off] = addr & 0xFF; self.buf[off + 1] = (addr >> 8) & 0xFF
            else:
                d = addr - (self.org + off + 1)
                if d < -128 or d > 127: raise ValueError(f"Branch out of range ({d}) to {target}")
                self.buf[off] = d & 0xFF
        return bytes(self.buf)

def make_a78(title, rom_bytes, cart_type=0):
    hdr = bytearray(128)
    hdr[0] = 3 # A78 v3
    hdr[1:10] = b"ATARI7800"
    t = title.encode("ascii")[:32]
    hdr[17:17 + len(t)] = t
    sz = len(rom_bytes)
    hdr[49] = (sz >> 24) & 0xFF
    hdr[50] = (sz >> 16) & 0xFF
    hdr[51] = (sz >> 8) & 0xFF
    hdr[52] = sz & 0xFF
    hdr[53] = (cart_type >> 8) & 0xFF
    hdr[54] = cart_type & 0xFF
    hdr[55] = 1; hdr[56] = 1 # 2x 7800 joysticks
    hdr[100:128] = b"ACTUAL CART DATA STARTS HERE"
    return bytes(hdr) + rom_bytes

# =============================================================================
# Common MARIA 7800 Helpers (24 zones x 8 lines = 192 lines; DLL @ $1800, DLs @ $1900+)
#   Each zone z (0..23) gets a 32-byte DL slot at $1900 + z*32!
# =============================================================================
def emit_maria_common(a, chbase_hi):
    # wait_vblank: wait for MSTAT ($28) bit 7 to transition 0->1
    a.label("wait_vb")
    a.label("wvb0"); a.bit_abs(0x0028); a.bmi("wvb0")
    a.label("wvb1"); a.bit_abs(0x0028); a.bpl("wvb1")
    a.rts()

    # init_maria: builds 24-zone DLL at $1800 (each 8 lines, zone 1 has DLI bit 7!)
    a.label("init_maria")
    a.lda_imm(0x07); a.sta_abs(0x0001) # Lock 7800 mode (INPTCTRL)
    a.lda_imm(chbase_hi); a.sta_abs(0x0034) # CHBASE
    a.lda_imm(0x18); a.sta_abs(0x002C) # DPPH = $18
    a.lda_imm(0x00); a.sta_abs(0x0030) # DPPL = $00
    a.lda_imm(0x00); a.sta_abs(0x0038) # OFFSET = 0

    # Write 24 x 3-byte DLL entries at $1800..$1847 -> DL[z] = $1900 + z*32
    a.ldx_imm(0)
    a.lda_imm(0x00); a.sta_zp(0x40) # dl_lo
    a.lda_imm(0x19); a.sta_zp(0x41) # dl_hi
    a.lda_imm(0);    a.sta_zp(0x42) # zone idx
    a.label("dll_lp")
    a.lda_zp(0x42); a.cmp_imm(1); a.bne("dll_nodli")
    a.lda_imm(0x87); a.jmp("dll_hdr") # DLI + 8 lines!
    a.label("dll_nodli")
    a.lda_imm(0x07) # 8 lines
    a.label("dll_hdr")
    a.sta_absx(0x1800); a.inx()
    a.lda_zp(0x41); a.sta_absx(0x1800); a.inx()
    a.lda_zp(0x40); a.sta_absx(0x1800); a.inx()
    # Advance DL ptr by 32
    a.lda_zp(0x40); a.clc(); a.adc_imm(32); a.sta_zp(0x40)
    a.bcc("dll_nh"); a.inc_zp(0x41)
    a.label("dll_nh")
    a.inc_zp(0x42); a.lda_zp(0x42); a.cmp_imm(24); a.bne("dll_lp")

    # Clear all 24 DLs ($1900..$1BFF) to 0
    a.ldx_imm(0); a.lda_imm(0)
    a.label("cdl_lp")
    a.sta_absx(0x1900); a.sta_absx(0x1A00); a.sta_absx(0x1B00)
    a.inx(); a.bne("cdl_lp")

    # Load 32-byte MARIA palette from pal_tbl into $0020..$003F (skipping non-pal regs!)
    for idx in (0, 1,2,3, 5,6,7, 9,10,11, 13,14,15, 17,18,19, 21,22,23, 25,26,27, 29,30,31):
        a.lda_abs(f"pal_{idx}"); a.sta_abs(0x0020 + idx)
    a.rts()

    # add_text_dl: puts 5-byte Indirect Character DL header at DL[zone]
    # Uses direct static setup per text row in callers!

def emit_pal_labels(a, pal_dict):
    for idx in (0, 1,2,3, 5,6,7, 9,10,11, 13,14,15, 17,18,19, 21,22,23, 25,26,27, 29,30,31):
        a.label(f"pal_{idx}"); a.db(pal_dict.get(idx, 0x00))

def emit_indirect_dl(a, zone, txt_label, length, pal, xpos):
    """Write a 5-byte MARIA Indirect Character Mode DL entry into zone's DL ($1900 + zone*32)."""
    dl = 0x1900 + zone * 32
    wcode = (32 - length) & 0x1F
    # byte0=lo, byte1=0x60 (Indirect=1, WM=0 -> 160A 4px/char), byte2=hi, byte3=(pal<<5)|wcode, byte4=xpos, byte5..6=0
    a.lda_imm(0) # placeholder? Use label bytes via lda_imm? Better: put 6-byte template in ROM and copy!
    pass

# Helper to emit a 6-byte Indirect DL copy cleanly
def emit_dl_copy(a, dl_addr, tbl_label, count):
    a.ldx_imm(0)
    a.label(f"cp_{tbl_label}")
    a.lda_absx(tbl_label); a.sta_absx(dl_addr)
    a.inx(); a.cpx_imm(count); a.bne(f"cp_{tbl_label}")

def indirect_dl_bytes(txt_label, length, pal, xpos):
    """Return tuple of (lo_label, 0x60, hi_label, (pal<<5)|wcode, xpos, 0, 0) to emit with db/dw."""
    wcode = (32 - length) & 0x1F
    return (txt_label, 0x60, (pal << 5) | wcode, xpos)

def emit_indirect_dl_data(a, label, txt_label, length, pal, xpos):
    wcode = (32 - length) & 0x1F
    a.label(label)
    # 5-byte MARIA indirect header: lo, 0x60, hi, (pal<<5)|wcode, xpos, 0, 0
    # Encode lo/hi via custom fixup? Easier: place text at known fixed ROM/RAM addr!
    pass

# =============================================================================
# 3. Build Built-in Open 7800 Boot Splash (4 KiB @ $F000-$FFFF, GFX @ $F800)
# =============================================================================
def build_open_7800():
    # Layout inside 4 KiB ($F000-$FFFF):
    #   $F000-$F6FF: 6502 code + text strings
    #   $F700-$F7FF: text strings (fixed addresses so MARIA Indirect DLs are exact!)
    #   $F800-$FFFF: 2048 B MARIA GFX pages (CHBASE = $F8) -> vectors at $FFFA-$FFFF live in empty row 0 of char 250..255!
    SX = 0x50; SY = 0x51; CHIME = 0x52; PREV_ZONE = 0x53

    a = Asm6502(0xF000)
    a.label("reset")
    a.sei(); a.cld(); a.ldx_imm(0xFF); a.txs()
    a.jsr("init_maria")

    # Static Indirect Character Mode text rows in zones 4, 6, 10, 12, 16!
    rows = [
        (4,  0xF700, 20, 0, 40), # ATARI 7800 PROSYSTEM
        (6,  0xF720, 20, 2, 40), # U7800 MARIA 160X192
        (10, 0xF740, 22, 1, 36), # PRESS SELECT FOR ROMS
        (12, 0xF760, 22, 0, 36), # D-PAD:MOVE  A/B:CHIME
        (16, 0xF780, 20, 2, 40), # 160A / 160B 12-COLOR
    ]
    for z, taddr, ln, pal, xp in rows:
        dl = 0x1900 + z * 32
        wcode = (32 - ln) & 0x1F
        hdr = [taddr & 0xFF, 0x60, (taddr >> 8) & 0xFF, (pal << 5) | wcode, xp, 0, 0]
        for i, b in enumerate(hdr):
            a.lda_imm(b); a.sta_abs(dl + i)

    a.lda_imm(76); a.sta_zp(SX)
    a.lda_imm(18); a.sta_zp(SY) # zone 18 (Y=144)
    a.lda_imm(18); a.sta_zp(PREV_ZONE)
    a.lda_imm(26); a.sta_zp(CHIME)

    # Boot chime on TIA ch0
    a.lda_imm(4); a.sta_abs(0x0015); a.lda_imm(14); a.sta_abs(0x0017); a.lda_imm(10); a.sta_abs(0x0019)

    # Enable MARIA DMA (CTRL = $40 = 160A/160B DMA ON!)
    a.lda_imm(0x40); a.sta_abs(0x003C)

    a.label("loop")
    a.jsr("wait_vb")
    # Reset BACKGRND to deep Atari navy at top of frame (DLI changes it mid-screen!)
    a.lda_imm(0x80); a.sta_abs(0x0020)

    # Chime timer
    a.lda_zp(CHIME); a.beq("no_ch")
    a.dec_zp(CHIME); a.lda_zp(CHIME); a.cmp_imm(14); a.bne("ch2")
    a.lda_imm(10); a.sta_abs(0x0017); a.jmp("no_ch")
    a.label("ch2"); a.bne("no_ch")
    a.lda_imm(0); a.sta_abs(0x0019); a.sta_abs(0x001A)
    a.label("no_ch")

    # Read P1 joystick ($0280 SWCHA active-low: bit4=U, 5=D, 6=L, 7=R)
    a.lda_abs(0x0280); a.sta_zp(0x55)
    a.and_imm(0x40); a.bne("nl")
    a.lda_zp(SX); a.cmp_imm(8); a.bcc("nl"); a.sec(); a.sbc_imm(2); a.sta_zp(SX)
    a.label("nl")
    a.lda_zp(0x55); a.and_imm(0x80); a.bne("nr")
    a.lda_zp(SX); a.cmp_imm(144); a.bcs("nr"); a.clc(); a.adc_imm(2); a.sta_zp(SX)
    a.label("nr")
    a.lda_abs(0x0008); a.bpl("nb1") # INPT0 Right Fire
    a.lda_imm(4); a.sta_abs(0x0015); a.lda_imm(12); a.sta_abs(0x0017); a.lda_imm(10); a.sta_abs(0x0019)
    a.lda_imm(10); a.sta_zp(CHIME)
    a.label("nb1")
    a.lda_abs(0x0009); a.bpl("nb2") # INPT1 Left Fire
    a.lda_imm(4); a.sta_abs(0x0016); a.lda_imm(8); a.sta_abs(0x0018); a.lda_imm(10); a.sta_abs(0x001A)
    a.lda_imm(10); a.sta_zp(CHIME)
    a.label("nb2")

    # Put 160B 12-color Rainbow Star (4 B wide at $F854) in zone 19 ($1900 + 19*32 = $1B60)
    dl_s = 0x1900 + 19 * 32
    a.lda_imm(0x54); a.sta_abs(dl_s + 0)
    a.lda_imm(0xC0); a.sta_abs(dl_s + 1) # WM=1, bit6=1 (5-byte 160B 12-color!), Indirect=0
    a.lda_imm(0xF8); a.sta_abs(dl_s + 2) # hi = $F8
    a.lda_imm(28);   a.sta_abs(dl_s + 3) # pal=0, w=4 -> 32-4=28
    a.lda_zp(SX);    a.sta_abs(dl_s + 4)
    a.lda_imm(0);    a.sta_abs(dl_s + 5); a.sta_abs(dl_s + 6)
    a.jmp("loop")

    # DLI (NMI) on zone 1 -> switches BACKGRND to sleek midnight black below top banner!
    a.label("nmi")
    a.pha(); a.lda_imm(0x00); a.sta_abs(0x0020); a.pla(); a.rti()
    a.label("irq"); a.rti()

    emit_maria_common(a, 0xF8)
    emit_pal_labels(a, {
        0: 0x80,                 # BACKGRND deep blue
        1: 0x84, 2: 0x0A, 3: 0x0E, # P0: blue, silver, white
        5: 0x44, 6: 0x28, 7: 0x1E, # P1: red, orange, yellow
        9: 0x98, 10: 0xC8, 11: 0xAC, # P2: sky, green, cyan
    })

    # Fixed text strings at $F700
    a.pad_to(0xF700, 0x00)
    a.db(encode_7800_text("ATARI 7800 PROSYSTEM", 32))
    a.db(encode_7800_text("U7800 MARIA 160X192 ", 32))
    a.db(encode_7800_text("PRESS SELECT FOR ROMS ", 32))
    a.db(encode_7800_text("D-PAD:MOVE  A/B:CHIME ", 32))
    a.db(encode_7800_text("160A / 160B 12-COLOR", 32))

    # 2048 B MARIA GFX at $F800-$FFFF (with 6502 vectors at $FFFA-$FFFF)
    a.pad_to(0xF800, 0x00)
    gfx = bytearray(build_maria_gfx_pages())
    a.db(bytes(gfx[:2042]))
    a.dw("nmi", "reset", "irq")
    return a.link()

# =============================================================================
# 4. Build A78SPACE.A78 (16 KiB 1P 1:1 160x192 160A+160B Arcade Shooter)
# =============================================================================
def build_a78space():
    # Layout in 16 KiB ($C000-$FFFF):
    #   $C000-$CFFF: 6502 code + tables
    #   $D000-$D7FF: 2048 B MARIA GFX (CHBASE = $D0)
    #   RAM $2200: 26-byte dynamic HUD text string ("SCORE:000   LIVES:3  7800 ")
    PX = 0x50; BX = 0x51; BY = 0x52; BA = 0x53
    EX = 0x54; EY = 0x55; EDIR = 0x56
    E2X = 0x57; E2Y = 0x58
    SC0 = 0x59; SC1 = 0x5A; SC2 = 0x5B; LIVES = 0x5C
    SFX_T = 0x5D; FRAME = 0x5E; RNG = 0x5F; FLASH = 0x60

    a = Asm6502(0xC000)
    a.label("reset")
    a.sei(); a.cld(); a.ldx_imm(0xFF); a.txs()
    a.jsr("init_maria")

    # Copy initial HUD string to RAM $2200 (26 chars)
    a.ldx_imm(0)
    a.label("hcp")
    a.lda_absx("hud_init"); a.sta_absx(0x2200)
    a.inx(); a.cpx_imm(26); a.bne("hcp")

    # Put Indirect Character HUD in zone 1 ($1920): $2200, len=26, pal=0, x=28
    dl1 = 0x1900 + 1 * 32
    for i, b in enumerate([0x00, 0x60, 0x22, (0 << 5) | ((32 - 26) & 0x1F), 28, 0, 0]):
        a.lda_imm(b); a.sta_abs(dl1 + i)

    # Init gameplay state
    a.lda_imm(76); a.sta_zp(PX)
    a.lda_imm(0);  a.sta_zp(BA); a.sta_zp(SC0); a.sta_zp(SC1); a.sta_zp(SC2)
    a.sta_zp(SFX_T); a.sta_zp(FRAME); a.sta_zp(FLASH)
    a.lda_imm(3);  a.sta_zp(LIVES)
    a.lda_imm(24); a.sta_zp(EX); a.lda_imm(4); a.sta_zp(EY); a.lda_imm(1); a.sta_zp(EDIR)
    a.lda_imm(110); a.sta_zp(E2X); a.lda_imm(7); a.sta_zp(E2Y)
    a.lda_imm(0x5B); a.sta_zp(RNG)

    # Enable MARIA DMA (CTRL = $40)
    a.lda_imm(0x40); a.sta_abs(0x003C)

    a.label("loop")
    a.jsr("wait_vb")
    # Top HUD zone backdrop = deep Atari blue ($82)
    a.lda_imm(0x82); a.sta_abs(0x0020)

    a.inc_zp(FRAME)
    a.lda_zp(RNG); a.asl_a(); a.adc_imm(37); a.sta_zp(RNG)
    a.lda_zp(FLASH); a.beq("nfl"); a.dec_zp(FLASH)
    a.label("nfl")

    # Read P1 joystick ($0280) + 2-button fire ($0008 Right, $0009 Left, $000C 1-btn)
    a.lda_abs(0x0280); a.sta_zp(0x62)
    a.and_imm(0x40); a.bne("p_nl")
    a.lda_zp(PX); a.cmp_imm(6); a.bcc("p_nl"); a.sec(); a.sbc_imm(2); a.sta_zp(PX)
    a.label("p_nl")
    a.lda_zp(0x62); a.and_imm(0x80); a.bne("p_nr")
    a.lda_zp(PX); a.cmp_imm(146); a.bcs("p_nr"); a.clc(); a.adc_imm(2); a.sta_zp(PX)
    a.label("p_nr")

    # Right Fire (INPT0 bit 7 = 1 OR INPT4 bit 7 = 0)
    a.lda_abs(0x0008); a.bmi("do_fire")
    a.lda_abs(0x000C); a.bpl("do_fire")
    a.jmp("no_fire")
    a.label("do_fire")
    a.lda_zp(BA); a.bne("no_fire")
    a.lda_imm(1); a.sta_zp(BA)
    a.lda_zp(PX); a.clc(); a.adc_imm(2); a.sta_zp(BX)
    a.lda_imm(19); a.sta_zp(BY)
    a.lda_imm(4); a.sta_abs(0x0015); a.lda_imm(6); a.sta_abs(0x0017); a.lda_imm(10); a.sta_abs(0x0019)
    a.lda_imm(6); a.sta_zp(SFX_T)
    a.label("no_fire")

    # Left Fire (INPT1 bit 7 = 1) -> Smart bomb flash + TIA rumble!
    a.lda_abs(0x0009); a.bpl("no_bomb")
    a.lda_zp(FLASH); a.bne("no_bomb")
    a.lda_imm(10); a.sta_zp(FLASH)
    a.lda_imm(8); a.sta_abs(0x0016); a.lda_imm(22); a.sta_abs(0x0018); a.lda_imm(12); a.sta_abs(0x001A)
    a.lda_imm(10); a.sta_zp(SFX_T)
    a.label("no_bomb")

    # Move Enemy 1 horizontally & descend every wrap
    a.lda_zp(EDIR); a.beq("e1_l")
    a.lda_zp(EX); a.clc(); a.adc_imm(2); a.sta_zp(EX)
    a.cmp_imm(144); a.bcc("e1_dn")
    a.lda_imm(0); a.sta_zp(EDIR); a.inc_zp(EY); a.jmp("e1_wrap")
    a.label("e1_l")
    a.lda_zp(EX); a.sec(); a.sbc_imm(2); a.sta_zp(EX)
    a.cmp_imm(8); a.bcs("e1_dn")
    a.lda_imm(1); a.sta_zp(EDIR); a.inc_zp(EY)
    a.label("e1_wrap")
    a.lda_zp(EY); a.cmp_imm(18); a.bcc("e1_dn"); a.lda_imm(4); a.sta_zp(EY)
    a.label("e1_dn")

    # Move Enemy 2
    a.lda_zp(FRAME); a.and_imm(1); a.bne("e2_dn")
    a.lda_zp(E2X); a.sec(); a.sbc_imm(2); a.sta_zp(E2X)
    a.cmp_imm(6); a.bcs("e2_dn")
    a.lda_imm(146); a.sta_zp(E2X)
    a.lda_zp(RNG); a.and_imm(7); a.clc(); a.adc_imm(5); a.sta_zp(E2Y)
    a.label("e2_dn")

    # Move Bolt up (zone BY -= 1 every 2 frames) & hit check
    a.lda_zp(BA); a.beq("b_dn")
    a.dec_zp(BY); a.lda_zp(BY); a.cmp_imm(3); a.bcs("b_hit")
    a.lda_imm(0); a.sta_zp(BA); a.jmp("b_dn")
    a.label("b_hit")
    # Check Enemy 1
    a.lda_zp(BY); a.cmp_zp(EY); a.bne("b_chk2")
    a.lda_zp(BX); a.sec(); a.sbc_zp(EX); a.clc(); a.adc_imm(4); a.cmp_imm(12); a.bcs("b_chk2")
    a.lda_imm(0); a.sta_zp(BA)
    a.lda_imm(4); a.sta_zp(EY); a.lda_zp(RNG); a.and_imm(0x7F); a.clc(); a.adc_imm(12); a.sta_zp(EX)
    a.jsr("add_score")
    a.jmp("b_dn")
    a.label("b_chk2")
    a.lda_zp(BY); a.cmp_zp(E2Y); a.bne("b_dn")
    a.lda_zp(BX); a.sec(); a.sbc_zp(E2X); a.clc(); a.adc_imm(4); a.cmp_imm(12); a.bcs("b_dn")
    a.lda_imm(0); a.sta_zp(BA)
    a.lda_imm(6); a.sta_zp(E2Y); a.lda_imm(144); a.sta_zp(E2X)
    a.jsr("add_score")
    a.label("b_dn")

    # SFX decay
    a.lda_zp(SFX_T); a.beq("nsfx")
    a.dec_zp(SFX_T); a.bne("nsfx")
    a.lda_imm(0); a.sta_abs(0x0019); a.sta_abs(0x001A)
    a.label("nsfx")

    # Update HUD score digits in RAM $2200 ("SCORE:000")
    a.lda_zp(SC2); a.clc(); a.adc_imm(1); a.sta_abs(0x2206)
    a.lda_zp(SC1); a.clc(); a.adc_imm(1); a.sta_abs(0x2207)
    a.lda_zp(SC0); a.clc(); a.adc_imm(1); a.sta_abs(0x2208)

    # Clear active gameplay zones 3..21 DLs ($1960..$1BBF)
    a.ldx_imm(0); a.lda_imm(0)
    a.label("clz")
    a.sta_absx(0x1960); a.sta_absx(0x1A60); a.sta_absx(0x1B00)
    a.inx(); a.bne("clz")

    # Populate Enemy 1 (160A pal 1, 2B @ $D048) into DL[EY]
    a.lda_zp(EY); a.jsr("zone_to_dl") # returns DL ptr in $40/$41 -> use fixed helper!
    a.lda_zp(EY); a.ldx_imm(0x48); a.ldy_imm((1 << 5) | 30); a.jsr("put_spr_160a_e1")
    a.lda_zp(E2Y); a.ldx_imm(0x4C); a.ldy_imm((2 << 5) | 30); a.jsr("put_spr_160a_e2")
    a.lda_zp(BA); a.beq("no_bdl")
    a.lda_zp(BY); a.ldx_imm(0x50); a.ldy_imm((1 << 5) | 31); a.jsr("put_spr_160a_b")
    a.label("no_bdl")

    # Put 160B 12-color Hero Starfighter (4B @ $D040) in zone 20 ($1900 + 20*32 = $1B80)
    dl_p = 0x1900 + 20 * 32
    a.lda_imm(0x40); a.sta_abs(dl_p + 0)
    a.lda_imm(0xC0); a.sta_abs(dl_p + 1) # WM=1, bit6=1 (5-byte 160B 12-color!)
    a.lda_imm(0xD0); a.sta_abs(dl_p + 2)
    a.lda_imm(28);   a.sta_abs(dl_p + 3) # pal=0, w=4 (32-4=28)
    a.lda_zp(PX);    a.sta_abs(dl_p + 4)
    a.lda_imm(0);    a.sta_abs(dl_p + 5); a.sta_abs(dl_p + 6)

    a.jmp("loop")

    # add_score + explosion SFX
    a.label("add_score")
    a.lda_imm(8); a.sta_abs(0x0016); a.lda_imm(18); a.sta_abs(0x0018); a.lda_imm(12); a.sta_abs(0x001A)
    a.lda_imm(10); a.sta_zp(SFX_T)
    a.inc_zp(SC0); a.lda_zp(SC0); a.cmp_imm(10); a.bcc("as_r"); a.lda_imm(0); a.sta_zp(SC0)
    a.inc_zp(SC1); a.lda_zp(SC1); a.cmp_imm(10); a.bcc("as_r"); a.lda_imm(0); a.sta_zp(SC1)
    a.inc_zp(SC2); a.lda_zp(SC2); a.cmp_imm(10); a.bcc("as_r"); a.lda_imm(0); a.sta_zp(SC2)
    a.label("as_r"); a.rts()

    # Helper to append a 4-byte 160A sprite into zone A's DL (using self-contained zp indirect? Use simple table!)
    # Write directly into zone z's DL at offset 0 (E1), 4 (E2), 8 (Bolt) — never collides!
    a.label("zone_to_dl"); a.rts()

    for tag, off_in_dl, x_zp in (("e1", 0, EX), ("e2", 4, E2X), ("b", 8, BX)):
        a.label(f"put_spr_160a_{tag}")
        # A = zone (3..21), X = gfx_lo, Y = pal|wcode
        a.stx_zp(0x70); a.sty_zp(0x71)
        a.tax()
        a.lda_absx("zdl_lo"); a.clc(); a.adc_imm(off_in_dl); a.sta_zp(0x72)
        a.lda_absx("zdl_hi"); a.sta_zp(0x73)
        # Store via STA ($72),Y (opcode 0x91!)
        a.ldy_imm(0); a.lda_zp(0x70); a.emit(0x91, 0x72)
        a.ldy_imm(1); a.lda_zp(0x71); a.emit(0x91, 0x72)
        a.ldy_imm(2); a.lda_imm(0xD0); a.emit(0x91, 0x72)
        a.ldy_imm(3); a.lda_zp(x_zp); a.emit(0x91, 0x72)
        a.rts()

    # DLI (NMI) on zone 1 -> switches space backdrop to black (or bomb flash!)
    a.label("nmi")
    a.pha()
    a.lda_zp(FLASH); a.beq("nmi_blk")
    a.lda_imm(0x46); a.jmp("nmi_bg")
    a.label("nmi_blk"); a.lda_imm(0x00)
    a.label("nmi_bg"); a.sta_abs(0x0020)
    a.pla(); a.rti()
    a.label("irq"); a.rti()

    emit_maria_common(a, 0xD0)
    emit_pal_labels(a, {
        0: 0x82,                   # BACKGRND HUD navy
        1: 0x86, 2: 0x0A, 3: 0x0E, # P0: blue, silver, white
        5: 0x44, 6: 0x28, 7: 0x1E, # P1: red, orange, yellow
        9: 0xC6, 10: 0xCA, 11: 0xAC, # P2: green, lime, cyan
        13: 0x64, 14: 0x6A, 15: 0x0E, # P3: purple, lavender, white
    })

    a.label("zdl_lo"); a.db(*((0x1900 + z * 32) & 0xFF for z in range(24)))
    a.label("zdl_hi"); a.db(*(((0x1900 + z * 32) >> 8) & 0xFF for z in range(24)))
    a.label("hud_init"); a.db(encode_7800_text("SCORE:000   LIVES:3  7800 ", 26))

    a.pad_to(0xD000, 0x00)
    a.db(build_maria_gfx_pages())
    a.pad_to(0xFFFA, 0xEA)
    a.dw("nmi", "reset", "irq")
    return make_a78("STAR PROSYSTEM", a.link(), cart_type=0)

# =============================================================================
# 5. Build A78DUEL.A78 (16 KiB 2P 1:1 160x192 MARIA Arena for [NET2P])
# =============================================================================
def build_a78duel():
    P1X = 0x50; P1Z = 0x51; P1S = 0x52
    P2X = 0x53; P2Z = 0x54; P2S = 0x55
    B1X = 0x56; B1Z = 0x57; B1A = 0x58
    B2X = 0x59; B2Z = 0x5A; B2A = 0x5B
    SFX = 0x5C; FRM = 0x5D

    a = Asm6502(0xC000)
    a.label("reset")
    a.sei(); a.cld(); a.ldx_imm(0xFF); a.txs()
    a.jsr("init_maria")

    a.ldx_imm(0)
    a.label("dcp")
    a.lda_absx("dhud_init"); a.sta_absx(0x2200)
    a.inx(); a.cpx_imm(26); a.bne("dcp")

    dl1 = 0x1900 + 1 * 32
    for i, b in enumerate([0x00, 0x60, 0x22, (0 << 5) | ((32 - 26) & 0x1F), 28, 0, 0]):
        a.lda_imm(b); a.sta_abs(dl1 + i)

    a.lda_imm(16);  a.sta_zp(P1X); a.lda_imm(12); a.sta_zp(P1Z)
    a.lda_imm(136); a.sta_zp(P2X); a.lda_imm(12); a.sta_zp(P2Z)
    a.lda_imm(0)
    for z in (P1S, P2S, B1A, B2A, SFX, FRM): a.sta_zp(z)

    a.lda_imm(0x40); a.sta_abs(0x003C)

    a.label("loop")
    a.jsr("wait_vb")
    a.lda_imm(0x80); a.sta_abs(0x0020)
    a.inc_zp(FRM)

    # Read SWCHA ($0280: P1 bits 4..7, P2 bits 0..3, active-low)
    a.lda_abs(0x0280); a.sta_zp(0x60)

    # P1 movement (Y zones 4..21 every 2 frames; X 8..70)
    a.lda_zp(FRM); a.and_imm(1); a.bne("p1_x")
    a.lda_zp(0x60); a.and_imm(0x10); a.bne("p1_nd")
    a.lda_zp(P1Z); a.cmp_imm(4); a.bcc("p1_nd"); a.dec_zp(P1Z)
    a.label("p1_nd")
    a.lda_zp(0x60); a.and_imm(0x20); a.bne("p1_x")
    a.lda_zp(P1Z); a.cmp_imm(21); a.bcs("p1_x"); a.inc_zp(P1Z)
    a.label("p1_x")
    a.lda_zp(0x60); a.and_imm(0x40); a.bne("p1_nr")
    a.lda_zp(P1X); a.cmp_imm(8); a.bcc("p1_nr"); a.sec(); a.sbc_imm(2); a.sta_zp(P1X)
    a.label("p1_nr")
    a.lda_zp(0x60); a.and_imm(0x80); a.bne("p1_f")
    a.lda_zp(P1X); a.cmp_imm(68); a.bcs("p1_f"); a.clc(); a.adc_imm(2); a.sta_zp(P1X)
    a.label("p1_f")
    a.lda_abs(0x000C); a.bmi("p2_mv") # INPT4 active-low
    a.lda_zp(B1A); a.bne("p2_mv")
    a.lda_imm(1); a.sta_zp(B1A)
    a.lda_zp(P1X); a.clc(); a.adc_imm(8); a.sta_zp(B1X)
    a.lda_zp(P1Z); a.sta_zp(B1Z)
    a.lda_imm(4); a.sta_abs(0x0015); a.lda_imm(8); a.sta_abs(0x0017); a.lda_imm(10); a.sta_abs(0x0019)
    a.lda_imm(6); a.sta_zp(SFX)

    # P2 movement (bits 0..3: U=1, D=2, L=4, R=8; X 84..144)
    a.label("p2_mv")
    a.lda_zp(FRM); a.and_imm(1); a.bne("p2_x")
    a.lda_zp(0x60); a.and_imm(0x01); a.bne("p2_nd")
    a.lda_zp(P2Z); a.cmp_imm(4); a.bcc("p2_nd"); a.dec_zp(P2Z)
    a.label("p2_nd")
    a.lda_zp(0x60); a.and_imm(0x02); a.bne("p2_x")
    a.lda_zp(P2Z); a.cmp_imm(21); a.bcs("p2_x"); a.inc_zp(P2Z)
    a.label("p2_x")
    a.lda_zp(0x60); a.and_imm(0x04); a.bne("p2_nr")
    a.lda_zp(P2X); a.cmp_imm(84); a.bcc("p2_nr"); a.sec(); a.sbc_imm(2); a.sta_zp(P2X)
    a.label("p2_nr")
    a.lda_zp(0x60); a.and_imm(0x08); a.bne("p2_f")
    a.lda_zp(P2X); a.cmp_imm(144); a.bcs("p2_f"); a.clc(); a.adc_imm(2); a.sta_zp(P2X)
    a.label("p2_f")
    a.lda_abs(0x000D); a.bmi("upd_b") # INPT5 active-low
    a.lda_zp(B2A); a.bne("upd_b")
    a.lda_imm(1); a.sta_zp(B2A)
    a.lda_zp(P2X); a.sec(); a.sbc_imm(6); a.sta_zp(B2X)
    a.lda_zp(P2Z); a.sta_zp(B2Z)
    a.lda_imm(4); a.sta_abs(0x0016); a.lda_imm(11); a.sta_abs(0x0018); a.lda_imm(10); a.sta_abs(0x001A)
    a.lda_imm(6); a.sta_zp(SFX)

    # Update B1 (+4) & B2 (-4)
    a.label("upd_b")
    a.lda_zp(B1A); a.beq("b2_u")
    a.lda_zp(B1X); a.clc(); a.adc_imm(4); a.sta_zp(B1X)
    a.cmp_imm(154); a.bcc("b1_h"); a.lda_imm(0); a.sta_zp(B1A); a.jmp("b2_u")
    a.label("b1_h")
    a.lda_zp(B1Z); a.cmp_zp(P2Z); a.bne("b2_u")
    a.lda_zp(P2X); a.sec(); a.sbc_zp(B1X); a.clc(); a.adc_imm(4); a.cmp_imm(12); a.bcs("b2_u")
    a.lda_imm(0); a.sta_zp(B1A)
    a.inc_zp(P1S); a.lda_zp(P1S); a.cmp_imm(10); a.bcc("p1o"); a.lda_imm(0); a.sta_zp(P1S)
    a.label("p1o")
    a.lda_imm(8); a.sta_abs(0x0015); a.lda_imm(20); a.sta_abs(0x0017); a.lda_imm(12); a.sta_abs(0x0019)
    a.lda_imm(10); a.sta_zp(SFX)

    a.label("b2_u")
    a.lda_zp(B2A); a.beq("sfx_u")
    a.lda_zp(B2X); a.sec(); a.sbc_imm(4); a.sta_zp(B2X)
    a.cmp_imm(6); a.bcs("b2_h"); a.lda_imm(0); a.sta_zp(B2A); a.jmp("sfx_u")
    a.label("b2_h")
    a.lda_zp(B2Z); a.cmp_zp(P1Z); a.bne("sfx_u")
    a.lda_zp(P1X); a.sec(); a.sbc_zp(B2X); a.clc(); a.adc_imm(4); a.cmp_imm(12); a.bcs("sfx_u")
    a.lda_imm(0); a.sta_zp(B2A)
    a.inc_zp(P2S); a.lda_zp(P2S); a.cmp_imm(10); a.bcc("p2o"); a.lda_imm(0); a.sta_zp(P2S)
    a.label("p2o")
    a.lda_imm(8); a.sta_abs(0x0016); a.lda_imm(20); a.sta_abs(0x0018); a.lda_imm(12); a.sta_abs(0x001A)
    a.lda_imm(10); a.sta_zp(SFX)

    a.label("sfx_u")
    a.lda_zp(SFX); a.beq("hud_u")
    a.dec_zp(SFX); a.bne("hud_u")
    a.lda_imm(0); a.sta_abs(0x0019); a.sta_abs(0x001A)

    a.label("hud_u")
    a.lda_zp(P1S); a.clc(); a.adc_imm(1); a.sta_abs(0x2203)
    a.lda_zp(P2S); a.clc(); a.adc_imm(1); a.sta_abs(0x2218)

    # Clear zones 3..22 DLs & draw P1, P2, B1, B2
    a.ldx_imm(0); a.lda_imm(0)
    a.label("dclz")
    a.sta_absx(0x1960); a.sta_absx(0x1A60); a.sta_absx(0x1B00)
    a.inx(); a.bne("dclz")

    a.lda_zp(P1Z); a.ldx_imm(0x58); a.ldy_imm((2 << 5) | 30); a.jsr("dp_p1")
    a.lda_zp(P2Z); a.ldx_imm(0x5C); a.ldy_imm((1 << 5) | 30); a.jsr("dp_p2")
    a.lda_zp(B1A); a.beq("dnb1")
    a.lda_zp(B1Z); a.ldx_imm(0x50); a.ldy_imm((1 << 5) | 31); a.jsr("dp_b1")
    a.label("dnb1")
    a.lda_zp(B2A); a.beq("dnb2")
    a.lda_zp(B2Z); a.ldx_imm(0x50); a.ldy_imm((2 << 5) | 31); a.jsr("dp_b2")
    a.label("dnb2")
    a.jmp("loop")

    for tag, off_in_dl, x_zp in (("p1", 0, P1X), ("p2", 4, P2X), ("b1", 8, B1X), ("b2", 12, B2X)):
        a.label(f"dp_{tag}")
        a.stx_zp(0x70); a.sty_zp(0x71); a.tax()
        a.lda_absx("zdl_lo"); a.clc(); a.adc_imm(off_in_dl); a.sta_zp(0x72)
        a.lda_absx("zdl_hi"); a.sta_zp(0x73)
        a.ldy_imm(0); a.lda_zp(0x70); a.emit(0x91, 0x72)
        a.ldy_imm(1); a.lda_zp(0x71); a.emit(0x91, 0x72)
        a.ldy_imm(2); a.lda_imm(0xD0); a.emit(0x91, 0x72)
        a.ldy_imm(3); a.lda_zp(x_zp); a.emit(0x91, 0x72)
        a.rts()

    a.label("nmi")
    a.pha(); a.lda_imm(0x00); a.sta_abs(0x0020); a.pla(); a.rti()
    a.label("irq"); a.rti()

    emit_maria_common(a, 0xD0)
    emit_pal_labels(a, {
        0: 0x80,
        1: 0x86, 2: 0x0A, 3: 0x0E,
        5: 0x44, 6: 0x28, 7: 0x1E,
        9: 0x98, 10: 0xAC, 11: 0x0E,
    })

    a.label("zdl_lo"); a.db(*((0x1900 + z * 32) & 0xFF for z in range(24)))
    a.label("zdl_hi"); a.db(*(((0x1900 + z * 32) >> 8) & 0xFF for z in range(24)))
    a.label("dhud_init"); a.db(encode_7800_text("P1:0   7800 DUEL 2P  P2:0 ", 26))

    a.pad_to(0xD000, 0x00)
    a.db(build_maria_gfx_pages())
    a.pad_to(0xFFFA, 0xEA)
    a.dw("nmi", "reset", "irq")
    return make_a78("PROSYSTEM DUEL 2P", a.link(), cart_type=0)

# =============================================================================
# 6. Compile a7800_io_vm.c -> a7800_io_vm_gen.h & Emit a7800_os_gen.h + .A78
# =============================================================================
def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i:i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)

def build_vm_header():
    prefix = ROOT / "a7800_io_vm_gen"
    subprocess.run([
        sys.executable, str(VMCC),
        str(ROOT / "a7800_io_vm.c"),
        "-o", str(prefix),
        "--stack", "512",
        "--prefix", "A7800_IO_VM",
    ], check=True)
    hdr_txt = (ROOT / "a7800_io_vm_gen.h").read_text()
    code_bin = (ROOT / "a7800_io_vm_gen.code.bin").read_bytes()
    data_bin = (ROOT / "a7800_io_vm_gen.data.bin").read_bytes()

    nz = [i for i, b in enumerate(data_bin) if b != 0]
    d_off = nz[0] if nz else 0
    d_slice = data_bin[d_off : nz[-1] + 1] if nz else b"\x00"

    out = [
        "/* Auto-generated by tools/gen_a7800_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        hdr_txt.replace("#endif", "").rstrip(),
        "",
        f"#define A7800_IO_VM_DATA_INIT_OFF {d_off}u",
        f"#define A7800_IO_VM_DATA_INIT_LEN {len(d_slice)}u",
        "",
        fmt_c_array("a7800_io_vm_code", code_bin),
        "",
        fmt_c_array("a7800_io_vm_data_init", d_slice),
        "",
        "#endif",
        "",
    ]
    (ROOT / "a7800_io_vm_gen.h").write_text("\n".join(out))
    for ext in (".code.bin", ".data.bin", ".map"):
        p = ROOT / f"a7800_io_vm_gen{ext}"
        if p.exists(): p.unlink()
    print(f"Generated a7800_io_vm_gen.h: code={len(code_bin)} B, data={len(data_bin)} B, data_init={len(d_slice)} B @ {d_off}")

def main():
    build_vm_header()

    open_rom = build_open_7800()
    os_hdr = "\n".join([
        "/* Auto-generated by tools/gen_a7800_assets.py — do not edit. */",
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
        f"#define A7800_OPEN_ROM_SIZE {len(open_rom)}u",
        fmt_c_array("a7800_open_rom", open_rom),
        "",
    ])
    (ROOT / "a7800_os_gen.h").write_text(os_hdr)
    print(f"Generated a7800_os_gen.h: open_rom={len(open_rom)} B")

    space = build_a78space()
    duel  = build_a78duel()
    (ROOT / "default" / "A78SPACE.A78").write_bytes(space)
    (ROOT / "default" / "A78DUEL.A78").write_bytes(duel)
    print(f"Generated default/A78SPACE.A78 ({len(space)} B) and default/A78DUEL.A78 ({len(duel)} B)")

if __name__ == "__main__":
    main()
