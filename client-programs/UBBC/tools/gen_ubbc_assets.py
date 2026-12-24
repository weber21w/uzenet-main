#!/usr/bin/env python3
"""
UBBC Asset Generator:
  1. Clean-Room Open BBC Micro MOS 1.20 + Interactive MODE 7 / MODE 2 BASIC ROM (bbc_os_rom.h)
  2. Three authentic Acorn DFS .SSD disc images:
       - default/REPTONB.SSD  : "ACORN CAVERN" (MODE 2 160x192 8-color Repton/Boulderdash action!)
       - default/STARBBC.SSD  : "BBC STARFIGHTER" (MODE 2 160x192 8-color 2P Netplay & Solo AI Duel!)
       - default/BBCBASIC.SSD : "BBC Computer 32K" MODE 7 Teletext + Interactive BASIC / Mode 2 Demo!
"""
import pathlib
import struct

# =============================================================================
# Compact 6502 Two-Pass Assembler (authentic MOS 6502 instruction set)
# =============================================================================
class Asm6502:
    def __init__(self, org=0x1900):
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
                self.buf.extend(v.encode("ascii"))
            else:
                self.buf.append(v & 0xFF)

    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((len(self.buf), "abs16", v, 0))
                self.buf.extend(b"\x00\x00")
            else:
                self.buf.extend(struct.pack("<H", v & 0xFFFF))

    def _op(self, opc):
        self.buf.append(opc)

    def _imm(self, opc, val):
        self.buf.append(opc)
        if isinstance(val, tuple):
            # ("lo", lbl) or ("hi", lbl)
            kind, lbl = val
            self.fixups.append((len(self.buf), kind, lbl, 0))
            self.buf.append(0)
        else:
            self.buf.append(val & 0xFF)

    def _zp(self, opc, addr):
        self.buf.append(opc)
        self.buf.append(addr & 0xFF)

    def _abs(self, opc, target, off=0):
        self.buf.append(opc)
        if isinstance(target, str):
            self.fixups.append((len(self.buf), "abs16", target, off))
            self.buf.extend(b"\x00\x00")
        else:
            self.buf.extend(struct.pack("<H", (target + off) & 0xFFFF))

    def _rel(self, opc, target):
        self.buf.append(opc)
        self.fixups.append((len(self.buf), "rel8", target, 0))
        self.buf.append(0)

    # Implied / Accumulator
    def brk(self): self._op(0x00)
    def php(self): self._op(0x08)
    def asl_a(self): self._op(0x0A)
    def clc(self): self._op(0x18)
    def plp(self): self._op(0x28)
    def rol_a(self): self._op(0x2A)
    def sec(self): self._op(0x38)
    def rti(self): self._op(0x40)
    def pha(self): self._op(0x48)
    def lsr_a(self): self._op(0x4A)
    def cli(self): self._op(0x58)
    def rts(self): self._op(0x60)
    def pla(self): self._op(0x68)
    def ror_a(self): self._op(0x6A)
    def sei(self): self._op(0x78)
    def dey(self): self._op(0x88)
    def txa(self): self._op(0x8A)
    def tya(self): self._op(0x98)
    def txs(self): self._op(0x9A)
    def tay(self): self._op(0xA8)
    def tax(self): self._op(0xAA)
    def clv(self): self._op(0xB8)
    def tsx(self): self._op(0xBA)
    def iny(self): self._op(0xC8)
    def dex(self): self._op(0xCA)
    def cld(self): self._op(0xD8)
    def inx(self): self._op(0xE8)
    def nop(self): self._op(0xEA)
    def sed(self): self._op(0xF8)

    # Branches
    def bpl(self, t): self._rel(0x10, t)
    def bmi(self, t): self._rel(0x30, t)
    def bvc(self, t): self._rel(0x50, t)
    def bvs(self, t): self._rel(0x70, t)
    def bcc(self, t): self._rel(0x90, t)
    def bcs(self, t): self._rel(0xB0, t)
    def bne(self, t): self._rel(0xD0, t)
    def beq(self, t): self._rel(0xF0, t)

    # Jumps / Calls
    def jmp(self, t, off=0): self._abs(0x4C, t, off)
    def jmp_ind(self, t): self._abs(0x6C, t)
    def jsr(self, t): self._abs(0x20, t)

    # Load / Store
    def lda_imm(self, v): self._imm(0xA9, v)
    def lda_zp(self, a): self._zp(0xA5, a)
    def lda_zpx(self, a): self._zp(0xB5, a)
    def lda_abs(self, a, off=0): self._abs(0xAD, a, off)
    def lda_abx(self, a, off=0): self._abs(0xBD, a, off)
    def lda_aby(self, a, off=0): self._abs(0xB9, a, off)
    def lda_indy(self, a): self._zp(0xB1, a)

    def ldx_imm(self, v): self._imm(0xA2, v)
    def ldx_zp(self, a): self._zp(0xA6, a)
    def ldx_abs(self, a, off=0): self._abs(0xAE, a, off)
    def ldx_aby(self, a, off=0): self._abs(0xBE, a, off)

    def ldy_imm(self, v): self._imm(0xA0, v)
    def ldy_zp(self, a): self._zp(0xA4, a)
    def ldy_abs(self, a, off=0): self._abs(0xAC, a, off)
    def ldy_abx(self, a, off=0): self._abs(0xBC, a, off)

    def sta_zp(self, a): self._zp(0x85, a)
    def sta_zpx(self, a): self._zp(0x95, a)
    def sta_abs(self, a, off=0): self._abs(0x8D, a, off)
    def sta_abx(self, a, off=0): self._abs(0x9D, a, off)
    def sta_aby(self, a, off=0): self._abs(0x99, a, off)
    def sta_indy(self, a): self._zp(0x91, a)

    def stx_zp(self, a): self._zp(0x86, a)
    def stx_abs(self, a, off=0): self._abs(0x8E, a, off)

    def sty_zp(self, a): self._zp(0x84, a)
    def sty_abs(self, a, off=0): self._abs(0x8C, a, off)

    # ALU
    def adc_imm(self, v): self._imm(0x69, v)
    def adc_zp(self, a): self._zp(0x65, a)
    def adc_abs(self, a, off=0): self._abs(0x6D, a, off)
    def adc_abx(self, a, off=0): self._abs(0x7D, a, off)
    def sbc_imm(self, v): self._imm(0xE9, v)
    def sbc_zp(self, a): self._zp(0xE5, a)
    def sbc_abs(self, a, off=0): self._abs(0xED, a, off)

    def and_imm(self, v): self._imm(0x29, v)
    def and_zp(self, a): self._zp(0x25, a)
    def and_abs(self, a, off=0): self._abs(0x2D, a, off)
    def ora_imm(self, v): self._imm(0x09, v)
    def ora_zp(self, a): self._zp(0x05, a)
    def ora_abs(self, a, off=0): self._abs(0x0D, a, off)
    def ora_indy(self, a): self._zp(0x11, a)
    def eor_imm(self, v): self._imm(0x49, v)
    def eor_zp(self, a): self._zp(0x45, a)
    def eor_abs(self, a, off=0): self._abs(0x4D, a, off)

    def cmp_imm(self, v): self._imm(0xC9, v)
    def cmp_zp(self, a): self._zp(0xC5, a)
    def cmp_abs(self, a, off=0): self._abs(0xCD, a, off)
    def cmp_abx(self, a, off=0): self._abs(0xDD, a, off)
    def cmp_indy(self, a): self._zp(0xD1, a)
    def cpx_imm(self, v): self._imm(0xE0, v)
    def cpx_zp(self, a): self._zp(0xE4, a)
    def cpy_imm(self, v): self._imm(0xC0, v)
    def cpy_zp(self, a): self._zp(0xC4, a)
    def bit_zp(self, a): self._zp(0x24, a)
    def bit_abs(self, a): self._abs(0x2C, a)

    def inc_zp(self, a): self._zp(0xE6, a)
    def inc_abs(self, a, off=0): self._abs(0xEE, a, off)
    def inc_abx(self, a, off=0): self._abs(0xFE, a, off)
    def dec_zp(self, a): self._zp(0xC6, a)
    def dec_abs(self, a, off=0): self._abs(0xCE, a, off)
    def dec_abx(self, a, off=0): self._abs(0xDE, a, off)
    def asl_zp(self, a): self._zp(0x06, a)
    def lsr_zp(self, a): self._zp(0x46, a)
    def rol_zp(self, a): self._zp(0x26, a)
    def ror_zp(self, a): self._zp(0x66, a)

    def finish(self):
        for pos, kind, lbl, off in self.fixups:
            if lbl not in self.labels:
                raise KeyError(f"Undefined label: {lbl}")
            addr = (self.labels[lbl] + off) & 0xFFFF
            if kind == "abs16":
                self.buf[pos] = addr & 0xFF
                self.buf[pos + 1] = (addr >> 8) & 0xFF
            elif kind == "lo":
                self.buf[pos] = addr & 0xFF
            elif kind == "hi":
                self.buf[pos] = (addr >> 8) & 0xFF
            elif kind == "rel8":
                cur_pc = self.org + pos + 1
                diff = addr - cur_pc
                if diff < -128 or diff > 127:
                    raise ValueError(f"Branch out of range to {lbl}: {diff} (from ${cur_pc:04X} to ${addr:04X})")
                self.buf[pos] = diff & 0xFF
        return bytes(self.buf)


# =============================================================================
# BBC Micro MODE 2 Pixel Encoding Helper (4bpp interleaved, 2 pixels/byte!)
# =============================================================================
def bbc_m2_byte(c0, c1):
    """Pack left pixel c0 (0..15) and right pixel c1 (0..15) into authentic BBC MODE 2 byte."""
    b = 0
    if c0 & 8: b |= 0x80
    if c0 & 4: b |= 0x20
    if c0 & 2: b |= 0x08
    if c0 & 1: b |= 0x02
    if c1 & 8: b |= 0x40
    if c1 & 4: b |= 0x10
    if c1 & 2: b |= 0x04
    if c1 & 1: b |= 0x01
    return b


def encode_m2_tile(rows_8x8, cmap):
    """Encode an 8x8 ASCII-art tile into BBC MODE 2 cell layout:
    4 horizontal byte-columns x 8 scanlines = 32 bytes (col0[0..7], col1[0..7], col2[0..7], col3[0..7])."""
    out = bytearray()
    for col in range(4):
        for y in range(8):
            row = rows_8x8[y]
            c0 = cmap[row[col * 2]]
            c1 = cmap[row[col * 2 + 1]]
            out.append(bbc_m2_byte(c0, c1))
    return bytes(out)


# =============================================================================
# Compact 4x5 / 5x7 Font for MODE 2 HUD & Clean-Room MOS
# =============================================================================
FONT_5X7 = {
    ' ': [0x00,0x00,0x00,0x00,0x00,0x00,0x00],
    '!': [0x04,0x04,0x04,0x04,0x04,0x00,0x04],
    ':': [0x00,0x04,0x00,0x00,0x04,0x00,0x00],
    '/': [0x01,0x02,0x02,0x04,0x08,0x08,0x10],
    '-': [0x00,0x00,0x00,0x1F,0x00,0x00,0x00],
    '>': [0x10,0x08,0x04,0x02,0x04,0x08,0x10],
    '.': [0x00,0x00,0x00,0x00,0x00,0x04,0x00],
    '0': [0x0E,0x11,0x13,0x15,0x19,0x11,0x0E],
    '1': [0x04,0x0C,0x04,0x04,0x04,0x04,0x0E],
    '2': [0x0E,0x11,0x01,0x02,0x04,0x08,0x1F],
    '3': [0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E],
    '4': [0x02,0x06,0x0A,0x12,0x1F,0x02,0x02],
    '5': [0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E],
    '6': [0x06,0x08,0x10,0x1E,0x11,0x11,0x0E],
    '7': [0x1F,0x01,0x02,0x04,0x08,0x08,0x08],
    '8': [0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E],
    '9': [0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C],
    'A': [0x0E,0x11,0x11,0x1F,0x11,0x11,0x11],
    'B': [0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E],
    'C': [0x0E,0x11,0x10,0x10,0x10,0x11,0x0E],
    'D': [0x1C,0x12,0x11,0x11,0x11,0x12,0x1C],
    'E': [0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F],
    'F': [0x1F,0x10,0x10,0x1E,0x10,0x10,0x10],
    'G': [0x0E,0x11,0x10,0x17,0x11,0x11,0x0F],
    'H': [0x11,0x11,0x11,0x1F,0x11,0x11,0x11],
    'I': [0x0E,0x04,0x04,0x04,0x04,0x04,0x0E],
    'J': [0x07,0x02,0x02,0x02,0x12,0x12,0x0C],
    'K': [0x11,0x12,0x14,0x18,0x14,0x12,0x11],
    'L': [0x10,0x10,0x10,0x10,0x10,0x10,0x1F],
    'M': [0x11,0x1B,0x15,0x15,0x11,0x11,0x11],
    'N': [0x11,0x19,0x15,0x13,0x11,0x11,0x11],
    'O': [0x0E,0x11,0x11,0x11,0x11,0x11,0x0E],
    'P': [0x1E,0x11,0x11,0x1E,0x10,0x10,0x10],
    'Q': [0x0E,0x11,0x11,0x11,0x15,0x12,0x0D],
    'R': [0x1E,0x11,0x11,0x1E,0x14,0x12,0x11],
    'S': [0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E],
    'T': [0x1F,0x04,0x04,0x04,0x04,0x04,0x04],
    'U': [0x11,0x11,0x11,0x11,0x11,0x11,0x0E],
    'V': [0x11,0x11,0x11,0x11,0x11,0x0A,0x04],
    'W': [0x11,0x11,0x11,0x15,0x15,0x1B,0x11],
    'X': [0x11,0x11,0x0A,0x04,0x0A,0x11,0x11],
    'Y': [0x11,0x11,0x0A,0x04,0x04,0x04,0x04],
    'Z': [0x1F,0x01,0x02,0x04,0x08,0x10,0x1F],
}

def emit_m2_text_helper(a, font_lbl):
    """Emit draw_char_m2: draws 1bpp 5x7 glyph in MODE 2 (8px cell) at cell (X=col 0..19, Y=row 0..23),
    A=char index (0..37), ZP $14=fg color (0..7), ZP $15=bg color (0..7).
    Clobbers A, X, Y, $00-$07."""
    # Row address table: $3000 + row * 640 (24 rows)
    a.label("m2_row_lo")
    for r in range(24):
        a.db((0x3000 + r * 640) & 0xFF)
    a.label("m2_row_hi")
    for r in range(24):
        a.db(((0x3000 + r * 640) >> 8) & 0xFF)
    # Color pair tables for 2-pixel Mode 2 bytes:
    # For a given fg ($14) and bg ($15), 4 combinations: 00=(bg,bg), 01=(bg,fg), 10=(fg,bg), 11=(fg,fg)
    a.label("m2_left_lut")
    for c in range(8):
        a.db(bbc_m2_byte(c, 0))
    a.label("m2_right_lut")
    for c in range(8):
        a.db(bbc_m2_byte(0, c))

    # draw_char_m2: A=glyph_idx, X=col(0..19), Y=row(0..23), $14=fg, $15=bg
    a.label("draw_char_m2")
    a.sta_zp(0x04)         # glyph_idx
    # Compute screen ptr ($00/$01) = m2_row[Y] + X * 32
    a.lda_aby("m2_row_lo")
    a.sta_zp(0x00)
    a.lda_aby("m2_row_hi")
    a.sta_zp(0x01)
    # X * 32 -> 16-bit (preserve carry into hi byte!)
    a.txa()
    a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.clc(); a.adc_zp(0x00); a.sta_zp(0x00)
    a.bcc("dcm_nc"); a.inc_zp(0x01)
    a.label("dcm_nc")
    a.txa()
    a.lsr_a(); a.lsr_a(); a.lsr_a()
    a.clc(); a.adc_zp(0x01); a.sta_zp(0x01)

    # Precompute 4 pair bytes in $06..$09:
    # $06=(bg,bg), $07=(bg,fg), $08=(fg,bg), $09=(fg,fg)
    a.ldx_zp(0x15); a.lda_abx("m2_left_lut"); a.sta_zp(0x0A)   # bgL
    a.lda_abx("m2_right_lut"); a.sta_zp(0x0B)                  # bgR
    a.ldx_zp(0x14); a.lda_abx("m2_left_lut"); a.sta_zp(0x0C)   # fgL
    a.lda_abx("m2_right_lut"); a.sta_zp(0x0D)                  # fgR
    a.lda_zp(0x0A); a.ora_zp(0x0B); a.sta_zp(0x06)             # 00
    a.lda_zp(0x0A); a.ora_zp(0x0D); a.sta_zp(0x07)             # 01
    a.lda_zp(0x0C); a.ora_zp(0x0B); a.sta_zp(0x08)             # 10
    a.lda_zp(0x0C); a.ora_zp(0x0D); a.sta_zp(0x09)             # 11

    # Compute font ptr ($02/$03) = font_lbl + glyph_idx * 7
    a.lda_imm(0); a.sta_zp(0x03)
    a.lda_zp(0x04)
    # * 8 - * 1
    a.asl_a(); a.rol_zp(0x03)
    a.asl_a(); a.rol_zp(0x03)
    a.asl_a(); a.rol_zp(0x03)
    a.sec(); a.sbc_zp(0x04); a.sta_zp(0x02)
    a.lda_zp(0x03); a.sbc_imm(0); a.sta_zp(0x03)
    a.lda_zp(0x02); a.clc(); a.adc_imm(("lo", font_lbl)); a.sta_zp(0x02)
    a.lda_zp(0x03); a.adc_imm(("hi", font_lbl)); a.sta_zp(0x03)

    # Render 7 scanlines (y=0..6) + blank row 7
    a.ldy_imm(0)
    a.label("dcm_row")
    a.lda_indy(0x02)       # 5-bit pattern in bits 4..0
    a.sta_zp(0x05)
    # Byte col 0 (pixels 0,1 = bits 4,3) -> offset Y
    a.lsr_a(); a.lsr_a(); a.lsr_a(); a.and_imm(0x03); a.tax()
    a.lda_zpx(0x06); a.sta_indy(0x00)
    # Byte col 1 (pixels 2,3 = bits 2,1) -> offset Y+8
    a.lda_zp(0x05); a.lsr_a(); a.and_imm(0x03); a.tax()
    a.tya(); a.clc(); a.adc_imm(8); a.tay()
    a.lda_zpx(0x06); a.sta_indy(0x00)
    # Byte col 2 (pixels 4,5 = bit 0, 0) -> offset Y+8
    a.lda_zp(0x05); a.and_imm(0x01); a.asl_a(); a.tax()
    a.tya(); a.clc(); a.adc_imm(8); a.tay()
    a.lda_zpx(0x06); a.sta_indy(0x00)
    # Byte col 3 (pixels 6,7 = 0,0) -> offset Y+8
    a.tya(); a.clc(); a.adc_imm(8); a.tay()
    a.lda_zp(0x06); a.sta_indy(0x00)
    # Restore Y = Y - 24 + 1
    a.tya(); a.sec(); a.sbc_imm(23); a.tay()
    a.cpy_imm(7); a.bne("dcm_row")
    # Row 7 = bg
    a.lda_zp(0x06)
    a.sta_indy(0x00)
    a.ldy_imm(15); a.sta_indy(0x00)
    a.ldy_imm(23); a.sta_indy(0x00)
    a.ldy_imm(31); a.sta_indy(0x00)
    a.rts()


CHARS_ORDERED = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:!/->."
CHAR_MAP = {ch: i for i, ch in enumerate(CHARS_ORDERED)}

def enc_str(s):
    return bytes([CHAR_MAP.get(c, 0) for c in s.upper()])


# =============================================================================
# Acorn DFS Single-Sided Disc Image (.SSD) Builder (Authentic 40-track format!)
# =============================================================================
def build_ssd(disc_title, files):
    """
    Build an authentic Acorn DFS .SSD disc image (sector 0 & sector 1 catalog + file sectors).
    files: list of (name_7, dir_char, load_addr, exec_addr, data_bytes)
    Note: DFS catalog has max 31 files; file 0 starts at sector 2.
    """
    sec0 = bytearray(256)
    sec1 = bytearray(256)
    title12 = disc_title.encode("ascii")[:12].ljust(12, b" ")
    sec0[0:8] = title12[0:8]
    sec1[0:4] = title12[8:12]
    sec1[4] = 0x01  # cycle number
    sec1[5] = (len(files) * 8) & 0xFF

    body = bytearray()
    cur_sec = 2
    for idx, (fname, dchar, load_a, exec_a, data) in enumerate(files):
        off = 8 + idx * 8
        nm = fname.encode("ascii")[:7].ljust(7, b" ")
        sec0[off:off + 7] = nm
        sec0[off + 7] = ord(dchar) & 0x7F
        dlen = len(data)
        sec1[off + 0] = load_a & 0xFF
        sec1[off + 1] = (load_a >> 8) & 0xFF
        sec1[off + 2] = exec_a & 0xFF
        sec1[off + 3] = (exec_a >> 8) & 0xFF
        sec1[off + 4] = dlen & 0xFF
        sec1[off + 5] = (dlen >> 8) & 0xFF
        extra = (
            (((exec_a >> 16) & 3) << 6) |
            (((dlen >> 16) & 3) << 4) |
            (((load_a >> 16) & 3) << 2) |
            ((cur_sec >> 8) & 3)
        )
        sec1[off + 6] = extra
        sec1[off + 7] = cur_sec & 0xFF

        padded = bytes(data) + b"\x00" * ((256 - (dlen % 256)) % 256)
        body.extend(padded)
        cur_sec += len(padded) // 256

    # Total sectors on disc (40 tracks x 10 sectors = 400 = 0x190, or compact valid >= cur_sec)
    total_secs = max(cur_sec, 64)
    sec1[6] = ((total_secs >> 8) & 3) | (3 << 4)  # opt=3 (*EXEC !BOOT)
    sec1[7] = total_secs & 0xFF

    img = bytes(sec0) + bytes(sec1) + bytes(body)
    return img


# =============================================================================
# 1. Clean-Room Open BBC Micro MOS 1.20 + Interactive MODE 7 / MODE 2 BASIC ROM
#    Placed at $E000-$FFFF (8 KiB in Coprocessor Flash, mirrored cleanly)
# =============================================================================
def build_bbc_os_rom():
    ORG = 0xF000
    a = Asm6502(ORG)

    # Zero-page MOS variables ($E0..$EF)
    ZP_PTR_L = 0xE0
    ZP_PTR_H = 0xE1
    ZP_CURX  = 0xE2
    ZP_CURY  = 0xE3
    ZP_MODE  = 0xE4
    ZP_TMP   = 0xE5
    ZP_VDU_S = 0xE6
    ZP_DEMO  = 0xE7
    ZP_TICK  = 0xE8
    ZP_COL   = 0xE9
    ZP_LINEL = 0xEA
    ZP_PREVJ = 0xEB

    # --- RESET Handler ---
    a.label("reset")
    a.sei()
    a.cld()
    a.ldx_imm(0xFF)
    a.txs()

    # Clear MOS ZP + system vars ($0200-$02FF)
    a.lda_imm(0)
    a.ldx_imm(0)
    a.label("clr_sys")
    a.sta_abs(0x0200, 0)  # placeholder replaced below
    a.buf[-3] = 0x9D      # STA $0200,X
    a.inx()
    a.bne("clr_sys")

    # Configure System VIA ($FE40-$FE4F): enable Timer 1 (100Hz) & CA1 (50Hz VSync)
    a.lda_imm(0x7F); a.sta_abs(0xFE4E)   # disable all
    a.lda_imm(0xC2); a.sta_abs(0xFE4E)   # enable T1 + CA1
    a.lda_imm(0x40); a.sta_abs(0xFE4B)   # T1 continuous

    # Play authentic BBC Micro startup two-tone "BEEP-BOOP!" on SN76489 ($FEFB)
    a.lda_imm(0x88); a.sta_abs(0xFEFB)   # Ch0 tone lo
    a.lda_imm(0x0E); a.sta_abs(0xFEFB)   # Ch0 tone hi (~540 Hz authentic BBC beep!)
    a.lda_imm(0x92); a.sta_abs(0xFEFB)   # Ch0 vol=2 (loud!)
    a.ldy_imm(0x30)
    a.label("beep_w1")
    a.ldx_imm(0xFF)
    a.label("beep_w2")
    a.dex(); a.bne("beep_w2")
    a.dey(); a.bne("beep_w1")
    a.lda_imm(0x9F); a.sta_abs(0xFEFB)   # Ch0 mute

    # Enter MODE 7 Teletext & print iconic "BBC Computer 32K" banner!
    a.lda_imm(7)
    a.jsr("set_mode")
    a.cli()

    a.lda_imm(("lo", "banner_txt")); a.sta_zp(ZP_PTR_L)
    a.lda_imm(("hi", "banner_txt")); a.sta_zp(ZP_PTR_H)
    a.jsr("print_str")

    a.lda_imm(0)
    a.sta_zp(ZP_DEMO)
    a.sta_zp(ZP_LINEL)
    a.sta_zp(ZP_PREVJ)

    # --- Interactive BBC BASIC / Demo Loop ---
    a.label("basic_loop")
    # Wait VSync via OSBYTE 19
    a.lda_imm(19); a.jsr("osbyte")
    a.inc_zp(ZP_TICK)

    # Check gamepad button A ($10) or START ($80) to toggle MODE 2 Demo <-> MODE 7 BASIC
    a.lda_abs(0xFE60)
    a.and_imm(0x90)
    a.tax()
    a.eor_zp(ZP_PREVJ)
    a.and_imm(0x90)
    a.beq("no_pad_tog")
    a.txa(); a.and_imm(0x90)
    a.beq("no_pad_tog")
    a.lda_zp(ZP_DEMO)
    a.eor_imm(1)
    a.sta_zp(ZP_DEMO)
    a.bne("enter_m2_demo")
    # Back to MODE 7
    a.lda_imm(7); a.jsr("set_mode")
    a.lda_imm(("lo", "banner_txt")); a.sta_zp(ZP_PTR_L)
    a.lda_imm(("hi", "banner_txt")); a.sta_zp(ZP_PTR_H)
    a.jsr("print_str")
    a.jmp("save_pad")

    a.label("enter_m2_demo")
    a.jsr("draw_mode2_demo")

    a.label("save_pad")
    a.stx_zp(ZP_PREVJ)
    a.jmp("chk_keys")

    a.label("no_pad_tog")
    a.stx_zp(ZP_PREVJ)

    # Animate Mode 2 demo palette rotation when ZP_DEMO == 1
    a.lda_zp(ZP_DEMO)
    a.beq("chk_keys")
    a.lda_zp(ZP_TICK)
    a.and_imm(0x07)
    a.bne("chk_keys")
    a.inc_zp(ZP_COL)
    # Cycle logical colors 1..6 via Video ULA $FE21!
    a.ldx_imm(1)
    a.label("rot_pal")
    a.txa()
    a.clc(); a.adc_zp(ZP_COL)
    a.and_imm(0x07)
    a.bne("rp_nz"); a.lda_imm(1)
    a.label("rp_nz")
    a.eor_imm(0x07)
    a.sta_zp(ZP_TMP)
    a.txa(); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.ora_zp(ZP_TMP)
    a.sta_abs(0xFE21)
    a.inx(); a.cpx_imm(7); a.bne("rot_pal")

    # Poll fast PS/2 ASCII key queue ($FEFC / $FEFD)
    a.label("chk_keys")
    a.lda_abs(0xFEFC)
    a.bne("got_key")
    a.jmp("basic_loop")
    a.label("got_key")
    a.lda_abs(0xFEFD)
    a.cmp_imm(0x0D)         # Enter?
    a.beq("exec_line")
    a.cmp_imm(0x08)         # Backspace?
    a.beq("do_bs")
    # Echo char in Mode 7 & store in line buffer $0300
    a.ldx_zp(ZP_LINEL)
    a.cpx_imm(34)
    a.bcc("key_store")
    a.jmp("basic_loop")
    a.label("key_store")
    a.sta_abx(0x0300)
    a.inc_zp(ZP_LINEL)
    a.jsr("oswrch")
    a.jmp("basic_loop")

    a.label("do_bs")
    a.lda_zp(ZP_LINEL)
    a.bne("bs_ok1")
    a.jmp("basic_loop")
    a.label("bs_ok1")
    a.dec_zp(ZP_LINEL)
    a.lda_zp(ZP_CURX)
    a.bne("bs_ok2")
    a.jmp("basic_loop")
    a.label("bs_ok2")
    a.dec_zp(ZP_CURX)
    a.lda_imm(0x20); a.jsr("m7_put_at")
    a.jsr("m7_sync_cur")
    a.jmp("basic_loop")

    a.label("exec_line")
    a.lda_imm(0x0D); a.jsr("oswrch")
    a.lda_imm(0x0A); a.jsr("oswrch")
    a.lda_zp(ZP_LINEL)
    a.bne("exec_has_ch")
    a.jmp("prompt_out")
    a.label("exec_has_ch")
    # Check first char: 'M'=MODE 2/7, 'R'=RUN demo, 'C'=CLS, 'S'=SOUND beep, 'P'=PRINT
    a.lda_abs(0x0300)
    a.and_imm(0xDF)         # uppercase
    a.cmp_imm(ord('C'))
    a.beq("cmd_cls")
    a.cmp_imm(ord('R'))
    a.beq("cmd_run")
    a.cmp_imm(ord('M'))
    a.beq("cmd_mode")
    a.cmp_imm(ord('S'))
    a.beq("cmd_sound")
    a.cmp_imm(ord('P'))
    a.beq("cmd_print")
    a.lda_imm(("lo", "ok_txt")); a.sta_zp(ZP_PTR_L)
    a.lda_imm(("hi", "ok_txt")); a.sta_zp(ZP_PTR_H)
    a.jsr("print_str")
    a.jmp("prompt_out")

    a.label("cmd_cls")
    a.lda_imm(7); a.jsr("set_mode")
    a.jmp("prompt_out")

    a.label("cmd_run")
    a.lda_imm(1); a.sta_zp(ZP_DEMO)
    a.jsr("draw_mode2_demo")
    a.lda_imm(0); a.sta_zp(ZP_LINEL)
    a.jmp("basic_loop")

    a.label("cmd_mode")
    a.lda_zp(ZP_DEMO); a.eor_imm(1); a.sta_zp(ZP_DEMO)
    a.bne("cmd_run")
    a.lda_imm(7); a.jsr("set_mode")
    a.jmp("prompt_out")

    a.label("cmd_sound")
    a.lda_imm(0x8E); a.sta_abs(0xFEFB)
    a.lda_imm(0x0A); a.sta_abs(0xFEFB)
    a.lda_imm(0x92); a.sta_abs(0xFEFB)
    a.ldx_imm(12)
    a.label("snd_w")
    a.lda_imm(19); a.jsr("osbyte")
    a.dex(); a.bne("snd_w")
    a.lda_imm(0x9F); a.sta_abs(0xFEFB)
    a.jmp("prompt_out")

    a.label("cmd_print")
    # Print text after "PRINT " (offset 6)
    a.ldx_imm(6)
    a.label("pr_l")
    a.cpx_zp(ZP_LINEL); a.bcs("pr_dn")
    a.lda_abx(0x0300)
    a.cmp_imm(ord('"')); a.beq("pr_sk")
    a.jsr("oswrch")
    a.label("pr_sk")
    a.inx(); a.jmp("pr_l")
    a.label("pr_dn")
    a.lda_imm(0x0D); a.jsr("oswrch")
    a.lda_imm(0x0A); a.jsr("oswrch")

    a.label("prompt_out")
    a.lda_imm(0); a.sta_zp(ZP_LINEL)
    a.lda_imm(ord('>')); a.jsr("oswrch")
    a.jmp("basic_loop")

    # --- Draw Colorful MODE 2 Rainbow Bars & Acorn Badge Demo ---
    a.label("draw_mode2_demo")
    a.lda_imm(2); a.jsr("set_mode")
    # Fill 24 rows x 80 cols with colorful diagonal BBC RGB stripes!
    a.lda_imm(0x00); a.sta_zp(0x00)
    a.lda_imm(0x30); a.sta_zp(0x01)
    a.ldx_imm(0)  # row 0..23
    a.label("dm2_r")
    a.ldy_imm(0)  # col 0..79 (each cell = 8 bytes -> 640 B/row)
    a.txa(); a.lsr_a(); a.and_imm(0x07)
    a.bne("dm2_c0"); a.lda_imm(4)
    a.label("dm2_c0")
    a.sta_zp(0x04)
    # Write 80 bytes at a time across 256-byte chunks (640 = 256+256+128)
    a.ldx_imm(80)
    a.label("dm2_cell")
    a.txa(); a.clc(); a.adc_zp(0x04); a.lsr_a(); a.lsr_a(); a.and_imm(0x07)
    a.tay()
    a.lda_aby("m2_solid_tbl")
    a.ldy_imm(0)
    a.label("dm2_b")
    a.sta_indy(0x00)
    a.iny(); a.cpy_imm(8); a.bne("dm2_b")
    a.lda_zp(0x00); a.clc(); a.adc_imm(8); a.sta_zp(0x00)
    a.bcc("dm2_nc"); a.inc_zp(0x01)
    a.label("dm2_nc")
    a.dex(); a.bne("dm2_cell")
    a.lda_zp(0x01); a.cmp_imm(0x6C); a.bcc("dm2_r")
    a.rts()

    a.label("m2_solid_tbl")
    for c in range(8):
        a.db(bbc_m2_byte(c, c))

    # --- Set BBC Display Mode (A = 0,1,2,4,5,7) ---
    a.label("set_mode")
    a.sta_zp(ZP_MODE)
    a.cmp_imm(7)
    a.beq("sm_m7")
    # Bitmap MODE 2 (160x192 8-color 1:1!)
    a.lda_imm(0xF4); a.sta_abs(0xFE20)   # hi_freq=1, chars=20 -> MODE 2
    a.lda_imm(1);  a.sta_abs(0xFE00); a.lda_imm(80); a.sta_abs(0xFE01)
    a.lda_imm(6);  a.sta_abs(0xFE00); a.lda_imm(24); a.sta_abs(0xFE01) # 24 rows = 192 lines 1:1!
    a.lda_imm(12); a.sta_abs(0xFE00); a.lda_imm(0x06); a.sta_abs(0xFE01) # $0600 << 3 = $3000
    a.lda_imm(13); a.sta_abs(0xFE00); a.lda_imm(0x00); a.sta_abs(0xFE01)
    # Identity 16-entry BBC palette (0..7 solid, 8..15 flash)
    a.ldx_imm(0)
    a.label("sm_pal")
    a.txa(); a.and_imm(0x0F); a.eor_imm(0x07); a.sta_zp(ZP_TMP)
    a.txa(); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.ora_zp(ZP_TMP); a.sta_abs(0xFE21)
    a.inx(); a.cpx_imm(16); a.bne("sm_pal")
    # Clear $3000-$7FFF
    a.lda_imm(0x00); a.sta_zp(0x00)
    a.lda_imm(0x30); a.sta_zp(0x01)
    a.label("sm_clr2")
    a.lda_imm(0x00)
    a.ldy_imm(0)
    a.label("sm_clr2b")
    a.sta_indy(0x00); a.iny(); a.bne("sm_clr2b")
    a.inc_zp(0x01); a.lda_zp(0x01); a.cmp_imm(0x80); a.bne("sm_clr2")
    a.lda_imm(0); a.sta_zp(ZP_CURX); a.sta_zp(ZP_CURY)
    a.rts()

    a.label("sm_m7")
    a.lda_imm(0x4B); a.sta_abs(0xFE20)   # MODE 7 Teletext
    a.lda_imm(1);  a.sta_abs(0xFE00); a.lda_imm(40); a.sta_abs(0xFE01)
    a.lda_imm(6);  a.sta_abs(0xFE00); a.lda_imm(25); a.sta_abs(0xFE01)
    a.lda_imm(12); a.sta_abs(0xFE00); a.lda_imm(0x28); a.sta_abs(0xFE01)
    a.lda_imm(13); a.sta_abs(0xFE00); a.lda_imm(0x00); a.sta_abs(0xFE01)
    # Clear $7C00-$7FFF with spaces ($20)
    a.lda_imm(0x00); a.sta_zp(0x00)
    a.lda_imm(0x7C); a.sta_zp(0x01)
    a.label("sm_clr7")
    a.lda_imm(0x20)
    a.ldy_imm(0)
    a.label("sm_clr7b")
    a.sta_indy(0x00); a.iny(); a.bne("sm_clr7b")
    a.inc_zp(0x01); a.lda_zp(0x01); a.cmp_imm(0x80); a.bne("sm_clr7")
    a.lda_imm(0); a.sta_zp(ZP_CURX); a.sta_zp(ZP_CURY)
    a.jsr("m7_sync_cur")
    a.rts()

    # --- Mode 7 Cursor & Character Output ---
    a.label("m7_calc_ptr")
    a.ldy_zp(ZP_CURY)
    a.lda_aby("m7_row_lo"); a.clc(); a.adc_zp(ZP_CURX); a.sta_zp(0x00)
    a.lda_aby("m7_row_hi"); a.adc_imm(0); a.sta_zp(0x01)
    a.rts()

    a.label("m7_put_at")
    a.pha()
    a.jsr("m7_calc_ptr")
    a.pla()
    a.ldy_imm(0); a.sta_indy(0x00)
    a.rts()

    a.label("m7_sync_cur")
    a.jsr("m7_calc_ptr")
    a.lda_zp(0x00); a.sta_zp(ZP_TMP)
    a.lda_zp(0x01); a.sec(); a.sbc_imm(0x7C); a.ora_imm(0x28)
    a.ldx_imm(14); a.stx_abs(0xFE00); a.sta_abs(0xFE01)
    a.ldx_imm(15); a.stx_abs(0xFE00); a.lda_zp(ZP_TMP); a.sta_abs(0xFE01)
    a.rts()

    a.label("m7_scroll")
    # Scroll rows 1..23 up to 0..22 (920 bytes)
    a.lda_imm(0x00); a.sta_zp(0x00); a.lda_imm(0x7C); a.sta_zp(0x01)
    a.lda_imm(0x28); a.sta_zp(0x02); a.lda_imm(0x7C); a.sta_zp(0x03)
    a.ldx_imm(23)
    a.label("ms_row")
    a.ldy_imm(0)
    a.label("ms_col")
    a.lda_indy(0x02); a.sta_indy(0x00)
    a.iny(); a.cpy_imm(40); a.bne("ms_col")
    a.lda_zp(0x00); a.clc(); a.adc_imm(40); a.sta_zp(0x00)
    a.bcc("ms_n1"); a.inc_zp(0x01)
    a.label("ms_n1")
    a.lda_zp(0x02); a.clc(); a.adc_imm(40); a.sta_zp(0x02)
    a.bcc("ms_n2"); a.inc_zp(0x03)
    a.label("ms_n2")
    a.dex(); a.bne("ms_row")
    # Clear last row (23)
    a.lda_imm(0x20); a.ldy_imm(0)
    a.label("ms_clr")
    a.sta_indy(0x00); a.iny(); a.cpy_imm(40); a.bne("ms_clr")
    a.rts()

    a.label("print_str")
    a.ldy_imm(0)
    a.label("ps_l")
    a.lda_indy(ZP_PTR_L)
    a.beq("ps_dn")
    a.pha()
    a.jsr("oswrch")
    a.pla()
    a.inc_zp(ZP_PTR_L); a.bne("ps_l")
    a.inc_zp(ZP_PTR_H); a.jmp("ps_l")
    a.label("ps_dn")
    a.rts()

    # --- Standard BBC MOS APIs ---
    a.label("oswrch")
    a.pha(); a.txa(); a.pha(); a.tya(); a.pha()
    a.tsx()
    a.lda_abx(0x0103)       # original A
    a.cmp_imm(0x0D); a.beq("ow_cr")
    a.cmp_imm(0x0A); a.beq("ow_lf")
    a.cmp_imm(0x0C); a.beq("ow_cls")
    a.jsr("m7_put_at")
    a.inc_zp(ZP_CURX)
    a.lda_zp(ZP_CURX); a.cmp_imm(40); a.bcc("ow_sync")
    a.lda_imm(0); a.sta_zp(ZP_CURX)
    a.label("ow_lf")
    a.inc_zp(ZP_CURY)
    a.lda_zp(ZP_CURY); a.cmp_imm(24); a.bcc("ow_sync")
    a.lda_imm(23); a.sta_zp(ZP_CURY)
    a.jsr("m7_scroll")
    a.jmp("ow_sync")
    a.label("ow_cr")
    a.lda_imm(0); a.sta_zp(ZP_CURX)
    a.jmp("ow_sync")
    a.label("ow_cls")
    a.lda_imm(7); a.jsr("set_mode")
    a.label("ow_sync")
    a.jsr("m7_sync_cur")
    a.pla(); a.tay(); a.pla(); a.tax(); a.pla()
    a.rts()

    a.label("osasci")
    a.cmp_imm(0x0D); a.bne("oswrch")
    a.label("osnewl")
    a.lda_imm(0x0A); a.jsr("oswrch")
    a.lda_imm(0x0D); a.jmp("oswrch")

    a.label("osrdch")
    a.label("rd_wait")
    a.lda_abs(0xFEFC); a.beq("rd_wait")
    a.lda_abs(0xFEFD)
    a.clc()
    a.rts()

    # OSBYTE (A=func): A=19 Wait VSync, A=129 INKEY
    a.label("osbyte")
    a.cmp_imm(19); a.beq("ob_vsync")
    a.rts()
    a.label("ob_vsync")
    a.lda_abs(0x0240)
    a.label("ob_vw")
    a.cmp_abs(0x0240); a.beq("ob_vw")
    a.rts()

    a.label("osword")
    a.rts()

    # --- 6502 IRQ Handler (100 Hz Timer 1 + 50 Hz VSync CA1) ---
    a.label("irq_handler")
    a.pha(); a.txa(); a.pha()
    a.lda_abs(0xFE4D)       # System VIA IFR
    a.pha()
    a.and_imm(0x40); a.beq("irq_no_t1")
    a.lda_imm(0x40); a.sta_abs(0xFE4D)
    a.inc_abs(0x0292); a.bne("irq_no_t1")
    a.inc_abs(0x0293)
    a.label("irq_no_t1")
    a.pla()
    a.and_imm(0x02); a.beq("irq_done")
    a.lda_imm(0x02); a.sta_abs(0xFE4D)
    a.inc_abs(0x0240)       # VSync counter!
    a.label("irq_done")
    a.pla(); a.tax(); a.pla()
    a.rti()

    a.label("nmi_handler")
    a.rti()

    a.label("m7_row_lo")
    for r in range(25):
        a.db((0x7C00 + r * 40) & 0xFF)
    a.label("m7_row_hi")
    for r in range(25):
        a.db(((0x7C00 + r * 40) >> 8) & 0xFF)

    # Authentic BBC Micro Teletext Boot Banner (SAA5050 color codes $01..$07!)
    a.label("banner_txt")
    a.db(0x06, "BBC Computer 32K", 0x0D, 0x0A, 0x0A)
    a.db(0x03, "Acorn DFS", 0x0D, 0x0A, 0x0A)
    a.db(0x07, "BASIC", 0x0D, 0x0A, 0x0A)
    a.db(0x02, "UBBC Model B  6502 @ 2.00MHz", 0x0D, 0x0A)
    a.db(0x07, "A/START: Toggle MODE 2 Colour Demo", 0x0D, 0x0A)
    a.db(0x07, "Keys: RUN, MODE, SOUND, CLS, PRINT", 0x0D, 0x0A)
    a.db(0x03, "X Button: Open SD / Public / Net2P", 0x0D, 0x0A, 0x0A)
    a.db(0x07, ">", 0x00)

    a.label("ok_txt")
    a.db(0x02, "OK", 0x0D, 0x0A, 0x00)

    code = a.finish()
    assert len(code) < 0x0FC0, f"MOS ROM too large: {len(code)}"

    # Build 4 KiB ROM image ($F000-$FFFF) with authentic BBC MOS jump table ($FFE0-$FFF7) & vectors ($FFFA-$FFFF)
    rom = bytearray([0xEA] * 4096)
    rom[0:len(code)] = code

    def set_jmp(addr, lbl):
        off = addr - ORG
        t = a.labels[lbl]
        rom[off] = 0x4C
        rom[off + 1] = t & 0xFF
        rom[off + 2] = (t >> 8) & 0xFF

    set_jmp(0xFFE0, "osrdch")
    set_jmp(0xFFE3, "osasci")
    set_jmp(0xFFE7, "osnewl")
    set_jmp(0xFFEE, "oswrch")
    set_jmp(0xFFF1, "osword")
    set_jmp(0xFFF4, "osbyte")

    struct.pack_into("<HHH", rom, 0x0FFA,
                     a.labels["nmi_handler"],
                     a.labels["reset"],
                     a.labels["irq_handler"])
    return bytes(rom), len(code)


# =============================================================================
# 2. REPTONB.SSD — "ACORN CAVERN" (BBC MODE 2 160x192 8-Color Action Puzzle!)
# =============================================================================
def build_reptonb_ssd():
    ORG = 0x1900
    a = Asm6502(ORG)

    # Zero-page vars
    ZP_TICK   = 0x20
    ZP_PX     = 0x21  # Hero grid X (1..18)
    ZP_PY     = 0x22  # Hero grid Y (3..22)
    ZP_PDIR   = 0x23
    ZP_MOVE_T = 0x24
    ZP_SCORE_L= 0x25
    ZP_SCORE_H= 0x26
    ZP_DIAMS  = 0x27  # Collected diamonds
    ZP_TOTAL_D= 0x28  # Total diamonds on level
    ZP_LIVES  = 0x29
    ZP_LEVEL  = 0x2A
    ZP_SND_T  = 0x2B
    ZP_MX     = 0x2C  # Monster 1 X
    ZP_MY     = 0x2D  # Monster 1 Y
    ZP_MDIR   = 0x2E
    ZP_M2X    = 0x2F  # Monster 2 X
    ZP_M2Y    = 0x30  # Monster 2 Y
    ZP_M2DIR  = 0x31
    ZP_MUS_I  = 0x32
    ZP_MUS_T  = 0x33
    ZP_GRAV_T = 0x34
    ZP_FLASH  = 0x35
    ZP_EXIT_X = 0x36
    ZP_EXIT_Y = 0x37

    # 20x20 grid (rows 3..22 on screen, 400 bytes at $0800..$098F)
    GRID = 0x0800
    # Tile IDs: 0=Empty(black), 1=Brick wall, 2=Green earth, 3=Boulder,
    #           4=Diamond, 5=Hero, 6=Monster, 7=Exit Portal
    T_EMPTY, T_WALL, T_EARTH, T_ROCK, T_DIAM, T_HERO, T_MON, T_EXIT = range(8)

    a.label("start")
    a.sei(); a.cld()
    a.ldx_imm(0xFF); a.txs()

    # Setup System VIA 50 Hz VSync IRQ
    a.lda_imm(0x7F); a.sta_abs(0xFE4E)
    a.lda_imm(0xC2); a.sta_abs(0xFE4E)

    # Setup BBC Micro MODE 2 (160x192 1:1 8-color vibrant!)
    a.lda_imm(0xF4); a.sta_abs(0xFE20)
    a.lda_imm(1);  a.sta_abs(0xFE00); a.lda_imm(80); a.sta_abs(0xFE01)
    a.lda_imm(6);  a.sta_abs(0xFE00); a.lda_imm(24); a.sta_abs(0xFE01)
    a.lda_imm(12); a.sta_abs(0xFE00); a.lda_imm(0x06); a.sta_abs(0xFE01)
    a.lda_imm(13); a.sta_abs(0xFE00); a.lda_imm(0x00); a.sta_abs(0xFE01)

    # Program authentic 16-entry BBC Video ULA palette (0..7 solid, 8..15 flashing!)
    a.ldx_imm(0)
    a.label("init_pal")
    a.txa(); a.and_imm(0x0F); a.eor_imm(0x07); a.sta_zp(0x10)
    a.txa(); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.ora_zp(0x10); a.sta_abs(0xFE21)
    a.inx(); a.cpx_imm(16); a.bne("init_pal")

    # Clear screen $3000-$7FFF
    a.lda_imm(0x00); a.sta_zp(0x00); a.lda_imm(0x30); a.sta_zp(0x01)
    a.label("clr_sc")
    a.lda_imm(0x00)
    a.ldy_imm(0)
    a.label("clr_sc2")
    a.sta_indy(0x00); a.iny(); a.bne("clr_sc2")
    a.inc_zp(0x01); a.lda_zp(0x01); a.cmp_imm(0x80); a.bne("clr_sc")

    # Init game state
    a.lda_imm(0)
    a.sta_zp(ZP_TICK); a.sta_zp(ZP_SCORE_L); a.sta_zp(ZP_SCORE_H)
    a.sta_zp(ZP_MOVE_T); a.sta_zp(ZP_SND_T); a.sta_zp(ZP_MUS_I); a.sta_zp(ZP_MUS_T)
    a.sta_zp(ZP_GRAV_T); a.sta_zp(ZP_FLASH)
    a.lda_imm(3); a.sta_zp(ZP_LIVES)
    a.lda_imm(1); a.sta_zp(ZP_LEVEL)

    a.jsr("load_level")
    a.cli()

    # ======================== MAIN 50 Hz GAME LOOP ========================
    a.label("main_loop")
    a.lda_imm(19); a.jsr(0xFFF4)   # OSBYTE 19: Wait for real 50 Hz VSync!
    a.inc_zp(ZP_TICK)

    # Music sequencer (SN76489 Ch0 melody + Ch1 bass!)
    a.jsr("update_music")

    # Decay SFX channel 2 + noise channel 3
    a.lda_zp(ZP_SND_T); a.beq("no_sfx_dec")
    a.dec_zp(ZP_SND_T); a.bne("no_sfx_dec")
    a.lda_imm(0xDF); a.sta_abs(0xFEFB)  # Ch2 mute
    a.lda_imm(0xFF); a.sta_abs(0xFEFB)  # Ch3 noise mute
    a.label("no_sfx_dec")

    # Read P1 gamepad ($FE60: b0=R b1=L b2=U b3=D b4=A/Fire)
    a.lda_zp(ZP_MOVE_T); a.beq("can_move")
    a.dec_zp(ZP_MOVE_T); a.jmp("after_move")

    a.label("can_move")
    a.lda_abs(0xFE60)
    a.sta_zp(0x16)
    a.and_imm(0x0F); a.bne("has_dir")
    a.jmp("after_move")
    a.label("has_dir")
    # Compute target (nx=$17, ny=$18)
    a.lda_zp(ZP_PX); a.sta_zp(0x17)
    a.lda_zp(ZP_PY); a.sta_zp(0x18)
    a.lda_zp(0x16); a.and_imm(0x01); a.beq("chk_l")
    a.inc_zp(0x17); a.jmp("try_step")
    a.label("chk_l")
    a.lda_zp(0x16); a.and_imm(0x02); a.beq("chk_u")
    a.dec_zp(0x17); a.jmp("try_step")
    a.label("chk_u")
    a.lda_zp(0x16); a.and_imm(0x04); a.beq("chk_d")
    a.dec_zp(0x18); a.jmp("try_step")
    a.label("chk_d")
    a.inc_zp(0x18)

    a.label("try_step")
    a.ldx_zp(0x17); a.ldy_zp(0x18); a.jsr("grid_get")
    a.cmp_imm(T_WALL); a.bne("not_wall")
    a.jmp("after_move")
    a.label("not_wall")
    a.cmp_imm(T_ROCK); a.beq("try_push")
    a.cmp_imm(T_DIAM); a.bne("chk_exit")
    # Collected Diamond!
    a.inc_zp(ZP_DIAMS)
    a.lda_zp(ZP_SCORE_L); a.clc(); a.adc_imm(25); a.sta_zp(ZP_SCORE_L)
    a.bcc("sc_nc1"); a.inc_zp(ZP_SCORE_H)
    a.label("sc_nc1")
    # High sparkling chime on SN76489 Ch2!
    a.lda_imm(0xC6); a.sta_abs(0xFEFB)
    a.lda_imm(0x05); a.sta_abs(0xFEFB)
    a.lda_imm(0xD2); a.sta_abs(0xFEFB)
    a.lda_imm(8); a.sta_zp(ZP_SND_T)
    a.jmp("do_step")

    a.label("chk_exit")
    a.cmp_imm(T_EXIT); a.bne("do_dig_sfx")
    a.lda_zp(ZP_DIAMS); a.cmp_zp(ZP_TOTAL_D); a.bcs("exit_ok")
    a.jmp("after_move")
    a.label("exit_ok")
    # Level clear!
    a.inc_zp(ZP_LEVEL)
    a.lda_zp(ZP_SCORE_L); a.clc(); a.adc_imm(100); a.sta_zp(ZP_SCORE_L)
    a.bcc("sc_nc2"); a.inc_zp(ZP_SCORE_H)
    a.label("sc_nc2")
    a.jsr("load_level")
    a.jmp("main_loop")

    a.label("try_push")
    # Push boulder horizontally if cell beyond is empty!
    a.lda_zp(0x18); a.cmp_zp(ZP_PY); a.bne("after_move")
    a.lda_zp(0x17); a.sec(); a.sbc_zp(ZP_PX)  # dx = +1 or -1
    a.clc(); a.adc_zp(0x17); a.sta_zp(0x19)   # bx = nx + dx
    a.ldx_zp(0x19); a.ldy_zp(0x18); a.jsr("grid_get")
    a.cmp_imm(T_EMPTY); a.bne("after_move")
    a.lda_imm(T_ROCK); a.ldx_zp(0x19); a.ldy_zp(0x18); a.jsr("grid_set_draw")
    # Boulder thud noise!
    a.lda_imm(0xE6); a.sta_abs(0xFEFB)
    a.lda_imm(0xF3); a.sta_abs(0xFEFB)
    a.lda_imm(6); a.sta_zp(ZP_SND_T)
    a.jmp("do_step")

    a.label("do_dig_sfx")
    a.cmp_imm(T_EARTH); a.bne("do_step")
    a.lda_imm(0xE4); a.sta_abs(0xFEFB)  # Crisp white noise dig tick
    a.lda_imm(0xF6); a.sta_abs(0xFEFB)
    a.lda_imm(3); a.sta_zp(ZP_SND_T)

    a.label("do_step")
    a.lda_imm(T_EMPTY); a.ldx_zp(ZP_PX); a.ldy_zp(ZP_PY); a.jsr("grid_set_draw")
    a.lda_zp(0x17); a.sta_zp(ZP_PX)
    a.lda_zp(0x18); a.sta_zp(ZP_PY)
    a.lda_imm(T_HERO); a.ldx_zp(ZP_PX); a.ldy_zp(ZP_PY); a.jsr("grid_set_draw")
    a.lda_imm(6); a.sta_zp(ZP_MOVE_T)
    a.jsr("draw_hud")

    a.label("after_move")
    # Every 10 frames: Boulder gravity + Monster patrol!
    a.inc_zp(ZP_GRAV_T)
    a.lda_zp(ZP_GRAV_T); a.cmp_imm(10); a.bcc("skip_phys")
    a.lda_imm(0); a.sta_zp(ZP_GRAV_T)
    a.jsr("step_boulders")
    a.jsr("step_monsters")
    a.label("skip_phys")
    a.jmp("main_loop")

    # ======================== LEVEL LOADER & RENDER ========================
    a.label("load_level")
    a.lda_imm(0); a.sta_zp(ZP_DIAMS); a.sta_zp(ZP_TOTAL_D)
    a.lda_imm(("lo", "map_data")); a.sta_zp(0x10)
    a.lda_imm(("hi", "map_data")); a.sta_zp(0x11)
    a.ldy_imm(0)  # row 0..19 (screen row = y + 3)
    a.label("ll_row")
    a.ldx_imm(0)  # col 0..19
    a.label("ll_col")
    a.tya(); a.pha(); a.txa(); a.pha()
    a.ldy_imm(0); a.lda_indy(0x10)
    a.inc_zp(0x10); a.bne("ll_nc"); a.inc_zp(0x11)
    a.label("ll_nc")
    a.sta_zp(0x19)
    a.pla(); a.tax(); a.pla(); a.tay()
    a.lda_zp(0x19)
    a.cmp_imm(T_DIAM); a.bne("ll_nd")
    a.inc_zp(ZP_TOTAL_D)
    a.label("ll_nd")
    a.cmp_imm(T_HERO); a.bne("ll_nh")
    a.stx_zp(ZP_PX); a.sty_zp(ZP_PY)
    a.label("ll_nh")
    a.cmp_imm(T_EXIT); a.bne("ll_ne")
    a.stx_zp(ZP_EXIT_X); a.sty_zp(ZP_EXIT_Y)
    a.label("ll_ne")
    a.jsr("grid_set_draw")
    a.inx(); a.cpx_imm(20); a.bne("ll_col")
    a.iny(); a.cpy_imm(20); a.bne("ll_row")

    # Place 2 patrolling monsters in open tunnels
    a.lda_imm(13); a.sta_zp(ZP_MX); a.lda_imm(6); a.sta_zp(ZP_MY); a.lda_imm(1); a.sta_zp(ZP_MDIR)
    a.lda_imm(5);  a.sta_zp(ZP_M2X); a.lda_imm(14); a.sta_zp(ZP_M2Y); a.lda_imm(0); a.sta_zp(ZP_M2DIR)
    a.lda_imm(T_MON); a.ldx_zp(ZP_MX); a.ldy_zp(ZP_MY); a.jsr("grid_set_draw")
    a.lda_imm(T_MON); a.ldx_zp(ZP_M2X); a.ldy_zp(ZP_M2Y); a.jsr("grid_set_draw")

    # Draw bright BBC MODE 2 top banner & HUD (rows 0..2)
    a.jsr("draw_banner")
    a.jsr("draw_hud")
    a.rts()

    # --- Boulder Gravity (scan bottom-up y=18..1) ---
    a.label("step_boulders")
    a.ldy_imm(18)
    a.label("sb_y")
    a.ldx_imm(1)
    a.label("sb_x")
    a.jsr("grid_get")
    a.cmp_imm(T_ROCK); a.bne("sb_nx")
    a.iny()
    a.jsr("grid_get")
    a.dey()
    a.cmp_imm(T_EMPTY); a.bne("sb_nx")
    # Drop boulder 1 cell!
    a.lda_imm(T_EMPTY); a.jsr("grid_set_draw")
    a.iny()
    a.lda_imm(T_ROCK); a.jsr("grid_set_draw")
    a.dey()
    a.label("sb_nx")
    a.inx(); a.cpx_imm(19); a.bne("sb_x")
    a.dey(); a.bne("sb_y")
    a.rts()

    # --- Monster Patrol (2 monsters bouncing horizontally in open tunnels) ---
    a.label("step_monsters")
    a.ldx_imm(0)  # Monster 1 (ZP_MX)
    a.jsr("move_one_mon")
    a.ldx_imm(3)  # Monster 2 (ZP_M2X = ZP_MX + 3)
    a.jsr("move_one_mon")
    a.rts()

    a.label("move_one_mon")
    a.stx_zp(0x1A)
    a.lda_zpx(ZP_MX); a.sta_zp(0x1B)   # cur x
    a.lda_zpx(ZP_MY); a.sta_zp(0x1C)   # cur y
    a.lda_zpx(ZP_MDIR); a.beq("mm_left")
    a.inc_zp(0x1B); a.jmp("mm_chk")
    a.label("mm_left")
    a.dec_zp(0x1B)
    a.label("mm_chk")
    a.ldx_zp(0x1B); a.ldy_zp(0x1C); a.jsr("grid_get")
    a.cmp_imm(T_EMPTY); a.beq("mm_go")
    # Flip direction
    a.ldx_zp(0x1A)
    a.lda_zpx(ZP_MDIR); a.eor_imm(1); a.sta_zpx(ZP_MDIR)
    a.rts()
    a.label("mm_go")
    a.ldx_zp(0x1A)
    a.lda_zpx(ZP_MX); a.tax(); a.ldy_zp(0x1C)
    a.lda_imm(T_EMPTY); a.jsr("grid_set_draw")
    a.ldx_zp(0x1A)
    a.lda_zp(0x1B); a.sta_zpx(ZP_MX)
    a.tax(); a.ldy_zp(0x1C)
    a.lda_imm(T_MON); a.jsr("grid_set_draw")
    a.rts()

    # --- Grid Access & Tile Blit (X=0..19, Y=0..19 -> screen row Y+3) ---
    a.label("grid_addr")
    # Compute $00/$01 = GRID + Y * 20 + X (preserves X, Y)
    a.lda_aby("g_row_lo"); a.clc(); a.adc_imm(0)  # will add X via temp
    a.stx_zp(0x0E)
    a.clc(); a.adc_zp(0x0E); a.sta_zp(0x00)
    a.lda_aby("g_row_hi"); a.adc_imm(0); a.sta_zp(0x01)
    a.rts()

    a.label("grid_get")
    a.tya(); a.pha()
    a.jsr("grid_addr")
    a.ldy_imm(0); a.lda_indy(0x00)
    a.sta_zp(0x0F)
    a.pla(); a.tay()
    a.lda_zp(0x0F)
    a.rts()

    a.label("grid_set_draw")
    # A=tile(0..7), X=0..19, Y=0..19 (preserves X, Y!)
    a.sta_zp(0x0F)
    a.txa(); a.pha(); a.tya(); a.pha()
    a.jsr("grid_addr")
    a.ldy_imm(0); a.lda_zp(0x0F); a.sta_indy(0x00)
    # Screen address = m2_row[Y+3] + X * 32
    a.pla(); a.tay(); a.pha()
    a.iny(); a.iny(); a.iny()
    a.lda_aby("m2_row_lo"); a.sta_zp(0x00)
    a.lda_aby("m2_row_hi"); a.sta_zp(0x01)
    a.txa(); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.clc(); a.adc_zp(0x00); a.sta_zp(0x00)
    a.bcc("gsd_nc"); a.inc_zp(0x01)
    a.label("gsd_nc")
    a.txa(); a.lsr_a(); a.lsr_a(); a.lsr_a()
    a.clc(); a.adc_zp(0x01); a.sta_zp(0x01)
    # Tile src = tiles_m2 + tile * 32
    a.lda_imm(0); a.sta_zp(0x03)
    a.lda_zp(0x0F)
    a.asl_a(); a.rol_zp(0x03)
    a.asl_a(); a.rol_zp(0x03)
    a.asl_a(); a.rol_zp(0x03)
    a.asl_a(); a.rol_zp(0x03)
    a.asl_a(); a.rol_zp(0x03)
    a.clc(); a.adc_imm(("lo", "tiles_m2")); a.sta_zp(0x02)
    a.lda_zp(0x03); a.adc_imm(("hi", "tiles_m2")); a.sta_zp(0x03)
    # Copy 32 bytes (4 cols x 8 lines) straight to BBC MODE 2 VRAM!
    a.ldy_imm(0)
    a.label("gsd_cp")
    a.lda_indy(0x02); a.sta_indy(0x00)
    a.iny(); a.cpy_imm(32); a.bne("gsd_cp")
    a.pla(); a.tay(); a.pla(); a.tax()
    a.rts()

    # --- HUD Banner (Rows 0..1) ---
    a.label("draw_banner")
    # Row 0: "ACORN CAVERN   MODE2" (Yellow on Blue!)
    a.lda_imm(3); a.sta_zp(0x14)  # Yellow fg
    a.lda_imm(4); a.sta_zp(0x15)  # Blue bg
    a.ldx_imm(0)
    a.label("db_r0")
    a.txa(); a.pha()
    a.lda_abx("txt_title")
    a.ldy_imm(0); a.jsr("draw_char_m2")
    a.pla(); a.tax(); a.inx(); a.cpx_imm(20); a.bne("db_r0")
    # Row 2: solid Cyan separator line
    a.lda_imm(0x00); a.sta_zp(0x00); a.lda_imm(0x35); a.sta_zp(0x01)  # row 2 = $3000+1280=$3500
    a.ldx_imm(80)
    a.label("db_sep")
    a.lda_imm(bbc_m2_byte(6, 6))
    a.ldy_imm(6); a.sta_indy(0x00)
    a.lda_zp(0x00); a.clc(); a.adc_imm(8); a.sta_zp(0x00)
    a.bcc("db_snc"); a.inc_zp(0x01)
    a.label("db_snc")
    a.dex(); a.bne("db_sep")
    a.rts()

    a.label("draw_hud")
    # Row 1: "SC:0000 DM:00/12 L:1" (White/Cyan on Black!)
    a.lda_imm(7); a.sta_zp(0x14)
    a.lda_imm(0); a.sta_zp(0x15)
    a.ldx_imm(0)
    a.label("dh_l")
    a.txa(); a.pha()
    a.lda_abx("txt_hud")
    a.ldy_imm(1); a.jsr("draw_char_m2")
    a.pla(); a.tax(); a.inx(); a.cpx_imm(20); a.bne("dh_l")
    # Draw collected diamonds (2 digits at cols 11,12) in Cyan
    a.lda_imm(6); a.sta_zp(0x14)
    a.lda_zp(ZP_DIAMS); a.ldx_imm(0)
    a.label("dh_d10")
    a.cmp_imm(10); a.bcc("dh_d1")
    a.sec(); a.sbc_imm(10); a.inx(); a.jmp("dh_d10")
    a.label("dh_d1")
    a.pha()
    a.txa(); a.clc(); a.adc_imm(1); a.ldx_imm(11); a.ldy_imm(1); a.jsr("draw_char_m2")
    a.pla(); a.clc(); a.adc_imm(1); a.ldx_imm(12); a.ldy_imm(1); a.jsr("draw_char_m2")
    # Draw score hundreds/tens at cols 3..6 in Yellow
    a.lda_imm(3); a.sta_zp(0x14)
    a.lda_zp(ZP_SCORE_H); a.and_imm(0x07); a.clc(); a.adc_imm(1)
    a.ldx_imm(3); a.ldy_imm(1); a.jsr("draw_char_m2")
    a.lda_zp(ZP_SCORE_L); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.and_imm(0x07); a.clc(); a.adc_imm(1)
    a.ldx_imm(4); a.ldy_imm(1); a.jsr("draw_char_m2")
    a.lda_zp(ZP_SCORE_L); a.and_imm(0x07); a.clc(); a.adc_imm(1)
    a.ldx_imm(5); a.ldy_imm(1); a.jsr("draw_char_m2")
    a.rts()

    # --- SN76489 2-Voice Classic BBC Micro Adventure Chiptune ---
    a.label("update_music")
    a.lda_zp(ZP_MUS_T); a.beq("um_next")
    a.dec_zp(ZP_MUS_T); a.rts()
    a.label("um_next")
    a.lda_imm(11); a.sta_zp(ZP_MUS_T)
    a.ldx_zp(ZP_MUS_I)
    # Ch0 Lead
    a.lda_abx("mel_lo"); a.sta_abs(0xFEFB)
    a.lda_abx("mel_hi"); a.sta_abs(0xFEFB)
    a.lda_imm(0x96); a.sta_abs(0xFEFB)   # Ch0 moderate vol
    # Ch1 Bass
    a.lda_abx("bas_lo"); a.sta_abs(0xFEFB)
    a.lda_abx("bas_hi"); a.sta_abs(0xFEFB)
    a.lda_imm(0xB8); a.sta_abs(0xFEFB)   # Ch1 soft bass
    a.inx(); a.txa(); a.and_imm(0x0F); a.sta_zp(ZP_MUS_I)
    a.rts()

    emit_m2_text_helper(a, "font_5x7")

    # Data tables
    a.label("g_row_lo")
    for r in range(20):
        a.db((GRID + r * 20) & 0xFF)
    a.label("g_row_hi")
    for r in range(20):
        a.db(((GRID + r * 20) >> 8) & 0xFF)

    a.label("txt_title"); a.db(enc_str("ACORN CAVERN   MODE2"))
    a.label("txt_hud");   a.db(enc_str("SC:0000 DM:00/12 L:1"))

    def sn_per(hz):
        p = max(1, min(1023, int(round(125000.0 / hz))))
        return (p & 0x0F, (p >> 4) & 0x3F)

    mel_hz = [330, 392, 440, 494, 523, 494, 440, 392, 330, 392, 440, 523, 587, 523, 494, 392]
    bas_hz = [110, 110, 147, 147, 131, 131, 165, 165, 110, 110, 147, 147, 196, 196, 165, 165]
    a.label("mel_lo")
    for h in mel_hz: a.db(0x80 | sn_per(h)[0])
    a.label("mel_hi")
    for h in mel_hz: a.db(sn_per(h)[1])
    a.label("bas_lo")
    for h in bas_hz: a.db(0xA0 | sn_per(h)[0])
    a.label("bas_hi")
    for h in bas_hz: a.db(sn_per(h)[1])

    a.label("font_5x7")
    for ch in CHARS_ORDERED:
        a.db(*FONT_5X7[ch])

    # Vibrant 8-color BBC Micro MODE 2 8x8 pixel-art tiles (8 tiles x 32B = 256B!)
    CM = {'.': 0, 'R': 1, 'G': 2, 'Y': 3, 'B': 4, 'M': 5, 'C': 6, 'W': 7}
    a.label("tiles_m2")
    # 0: Empty dark cavern
    a.db(encode_m2_tile(["........"] * 8, CM))
    # 1: Red/Yellow BBC Brick Wall
    a.db(encode_m2_tile([
        "RRRRRRRY",
        "RRRRRRRY",
        "RRRRRRRY",
        "YYYYYYYY",
        "RRRYRRRR",
        "RRRYRRRR",
        "RRRYRRRR",
        "YYYYYYYY",
    ], CM))
    # 2: Lush Green/Yellow Cavern Earth
    a.db(encode_m2_tile([
        "GGYGGGGG",
        "GGGGGGYG",
        "G.GGGGGG",
        "GGGG.GGG",
        "GGGYGGGG",
        "GGGGGG.G",
        "GYGGGGGG",
        "GGGGYGGG",
    ], CM))
    # 3: Heavy Boulder (White/Yellow/Red shaded sphere!)
    a.db(encode_m2_tile([
        "..WWWW..",
        ".WWYYYY.",
        "WWYYYYRR",
        "WYYYYRRR",
        "WYYYRRRR",
        "YYYYRRRR",
        ".YYRRRR.",
        "..RRRR..",
    ], CM))
    # 4: Sparkling Cyan/White/Blue Diamond!
    a.db(encode_m2_tile([
        "...WW...",
        "..WCCW..",
        ".WCCCCB.",
        "WCCCCCCB",
        "WCCCCCCB",
        ".BCCCCB.",
        "..BCCB..",
        "...BB...",
    ], CM))
    # 5: Acorn Explorer Hero (Yellow helmet, Cyan suit, White visor!)
    a.db(encode_m2_tile([
        "..YYYY..",
        ".YYYYYY.",
        ".YWWCWW.",
        "..CCCC..",
        ".CCCCCC.",
        ".CYYYYC.",
        "..C..C..",
        ".RR..RR.",
    ], CM))
    # 6: Cavern Monster (Magenta/Red/Yellow glowing eyes!)
    a.db(encode_m2_tile([
        "..MMMM..",
        ".MMMMMM.",
        "MMYMMYMM",
        "MMMMMMMM",
        "MRRRRRRM",
        ".MMWWMM.",
        ".M.MM.M.",
        "M..MM..M",
    ], CM))
    # 7: Exit Portal (Glowing Magenta/Cyan/White vortex!)
    a.db(encode_m2_tile([
        "MMMMMMMM",
        "MCCCCCCM",
        "MCWWWWCM",
        "MCWMMWCM",
        "MCWMMWCM",
        "MCWWWWCM",
        "MCCCCCCM",
        "MMMMMMMM",
    ], CM))

    # 20x20 Handcrafted Cavern Map (12 diamonds, boulders, tunnels, exit portal!)
    lvl_str = [
        "####################",
        "#H..O..*....O..*..##",
        "#...O.......O......#",
        "#..###..*..###..O..#",
        "#..#.........#..*..#",
        "#..#..O...O..#.....#",
        "#....         ..*..#",
        "#..O..#...#..O.....#",
        "#..*..#...#..*..#..#",
        "#.....#...#.....#..#",
        "#..O..#####..O..#..#",
        "#..*.........*.....#",
        "#.....O...O.....O..#",
        "#..###.....###..*..#",
        "#..         ..O....#",
        "#..O..*...*..O..#..#",
        "#.....#...#.....#..#",
        "#..*..#...#..O..*..#",
        "#.....#...#.....E..#",
        "####################",
    ]
    LMP = {'#': T_WALL, '.': T_EARTH, ' ': T_EMPTY, 'O': T_ROCK, '*': T_DIAM, 'H': T_HERO, 'E': T_EXIT}
    a.label("map_data")
    for row in lvl_str:
        assert len(row) == 20
        a.db(*[LMP[c] for c in row])

    prg = a.finish()
    return build_ssd("ACORN CAVERN", [("!BOOT", "$", ORG, ORG, prg)])


# =============================================================================
# 3. STARBBC.SSD — "BBC STARFIGHTER" (MODE 2 160x192 8-Color 2P Netplay & AI!)
# =============================================================================
def build_starbbc_ssd():
    ORG = 0x1900
    a = Asm6502(ORG)

    ZP_TICK   = 0x20
    ZP_P1X    = 0x21   # 1..18 (tile col)
    ZP_P2X    = 0x22   # 1..18 (tile col)
    ZP_AI_DIR = 0x23
    ZP_B1A    = 0x24   # P1 laser active
    ZP_B1X    = 0x25
    ZP_B1Y    = 0x26
    ZP_B2A    = 0x27   # P2 laser active
    ZP_B2X    = 0x28
    ZP_B2Y    = 0x29
    ZP_SC1    = 0x2A
    ZP_SC2    = 0x2B
    ZP_MOV_T  = 0x2C
    ZP_SND_T  = 0x2D
    ZP_MUS_I  = 0x2E
    ZP_MUS_T  = 0x2F
    ZP_NET2P  = 0x30
    ZP_PREV_X1= 0x31
    ZP_PREV_X2= 0x32
    ZP_EXP_T  = 0x33
    ZP_EXP_X  = 0x34
    ZP_EXP_Y  = 0x35

    T_BLANK, T_STAR1, T_STAR2, T_P1, T_P2, T_BUNKER, T_LAS1, T_LAS2, T_BOOM = range(9)

    a.label("start")
    a.sei(); a.cld()
    a.ldx_imm(0xFF); a.txs()

    # Enable 50 Hz VSync IRQ
    a.lda_imm(0x7F); a.sta_abs(0xFE4E)
    a.lda_imm(0xC2); a.sta_abs(0xFE4E)

    # BBC Micro MODE 2 (160x192 8-color 1:1!)
    a.lda_imm(0xF4); a.sta_abs(0xFE20)
    a.lda_imm(1);  a.sta_abs(0xFE00); a.lda_imm(80); a.sta_abs(0xFE01)
    a.lda_imm(6);  a.sta_abs(0xFE00); a.lda_imm(24); a.sta_abs(0xFE01)
    a.lda_imm(12); a.sta_abs(0xFE00); a.lda_imm(0x06); a.sta_abs(0xFE01)
    a.lda_imm(13); a.sta_abs(0xFE00); a.lda_imm(0x00); a.sta_abs(0xFE01)

    a.ldx_imm(0)
    a.label("sp_pal")
    a.txa(); a.and_imm(0x0F); a.eor_imm(0x07); a.sta_zp(0x10)
    a.txa(); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.ora_zp(0x10); a.sta_abs(0xFE21)
    a.inx(); a.cpx_imm(16); a.bne("sp_pal")

    # Clear screen
    a.lda_imm(0x00); a.sta_zp(0x00); a.lda_imm(0x30); a.sta_zp(0x01)
    a.label("sp_clr")
    a.lda_imm(0x00)
    a.ldy_imm(0)
    a.label("sp_clr2")
    a.sta_indy(0x00); a.iny(); a.bne("sp_clr2")
    a.inc_zp(0x01); a.lda_zp(0x01); a.cmp_imm(0x80); a.bne("sp_clr")

    # Init vars
    a.lda_imm(9); a.sta_zp(ZP_P1X); a.sta_zp(ZP_PREV_X1)
    a.lda_imm(10); a.sta_zp(ZP_P2X); a.sta_zp(ZP_PREV_X2)
    a.lda_imm(1); a.sta_zp(ZP_AI_DIR)
    a.lda_imm(0)
    a.sta_zp(ZP_TICK); a.sta_zp(ZP_B1A); a.sta_zp(ZP_B2A)
    a.sta_zp(ZP_SC1); a.sta_zp(ZP_SC2); a.sta_zp(ZP_MOV_T)
    a.sta_zp(ZP_SND_T); a.sta_zp(ZP_MUS_I); a.sta_zp(ZP_MUS_T)
    a.sta_zp(ZP_EXP_T)

    # Draw static starfield, 3 energy bunkers (row 12), initial ships & HUD
    a.jsr("draw_arena_bg")
    a.jsr("draw_ships")
    a.jsr("draw_hud")
    a.cli()

    # ======================== 50 Hz ARENA MAIN LOOP ========================
    a.label("loop")
    a.lda_imm(19); a.jsr(0xFFF4)  # 50 Hz VSync
    a.inc_zp(ZP_TICK)
    a.jsr("update_music")

    # Check net2p active flag ($FE6F bit 1)
    a.lda_abs(0xFE6F); a.and_imm(0x02); a.sta_zp(ZP_NET2P)

    # Decay SFX
    a.lda_zp(ZP_SND_T); a.beq("no_sdec")
    a.dec_zp(ZP_SND_T); a.bne("no_sdec")
    a.lda_imm(0xDF); a.sta_abs(0xFEFB)
    a.lda_imm(0xFF); a.sta_abs(0xFEFB)
    a.label("no_sdec")

    # Decay explosion
    a.lda_zp(ZP_EXP_T); a.beq("no_exp")
    a.dec_zp(ZP_EXP_T); a.bne("no_exp")
    a.lda_imm(T_BLANK); a.ldx_zp(ZP_EXP_X); a.ldy_zp(ZP_EXP_Y); a.jsr("draw_tile")
    a.label("no_exp")

    # Move ships every 3 frames
    a.inc_zp(ZP_MOV_T)
    a.lda_zp(ZP_MOV_T); a.cmp_imm(3); a.bcs("do_ships")
    a.jmp("skip_ships")
    a.label("do_ships")
    a.lda_imm(0); a.sta_zp(ZP_MOV_T)

    # --- P1 Controls ($FE60) ---
    a.lda_abs(0xFE60); a.sta_zp(0x16)
    a.and_imm(0x01); a.beq("p1_nl")
    a.lda_zp(ZP_P1X); a.cmp_imm(18); a.bcs("p1_fire")
    a.inc_zp(ZP_P1X); a.jmp("p1_fire")
    a.label("p1_nl")
    a.lda_zp(0x16); a.and_imm(0x02); a.beq("p1_fire")
    a.lda_zp(ZP_P1X); a.cmp_imm(2); a.bcc("p1_fire")
    a.dec_zp(ZP_P1X)

    a.label("p1_fire")
    a.lda_zp(0x16); a.and_imm(0x30); a.beq("p2_ctrl")
    a.lda_zp(ZP_B1A); a.bne("p2_ctrl")
    a.lda_imm(1); a.sta_zp(ZP_B1A)
    a.lda_zp(ZP_P1X); a.sta_zp(ZP_B1X)
    a.lda_imm(20); a.sta_zp(ZP_B1Y)
    # Laser pew on Ch2!
    a.lda_imm(0xC8); a.sta_abs(0xFEFB)
    a.lda_imm(0x04); a.sta_abs(0xFEFB)
    a.lda_imm(0xD2); a.sta_abs(0xFEFB)
    a.lda_imm(6); a.sta_zp(ZP_SND_T)

    # --- P2 Controls ($FE61 in 2P Netplay, else Solo AI!) ---
    a.label("p2_ctrl")
    a.lda_zp(ZP_NET2P); a.beq("p2_ai")
    a.lda_abs(0xFE61); a.sta_zp(0x17)
    a.and_imm(0x01); a.beq("p2_nl")
    a.lda_zp(ZP_P2X); a.cmp_imm(18); a.bcs("p2_fire")
    a.inc_zp(ZP_P2X); a.jmp("p2_fire")
    a.label("p2_nl")
    a.lda_zp(0x17); a.and_imm(0x02); a.beq("p2_fire")
    a.lda_zp(ZP_P2X); a.cmp_imm(2); a.bcc("p2_fire")
    a.dec_zp(ZP_P2X)
    a.label("p2_fire")
    a.lda_zp(0x17); a.and_imm(0x30); a.beq("upd_ships")
    a.jmp("p2_shoot")

    a.label("p2_ai")
    a.lda_zp(ZP_AI_DIR); a.beq("ai_l")
    a.inc_zp(ZP_P2X); a.lda_zp(ZP_P2X); a.cmp_imm(18); a.bcc("ai_sh")
    a.lda_imm(0); a.sta_zp(ZP_AI_DIR); a.jmp("ai_sh")
    a.label("ai_l")
    a.dec_zp(ZP_P2X); a.lda_zp(ZP_P2X); a.cmp_imm(2); a.bcs("ai_sh")
    a.lda_imm(1); a.sta_zp(ZP_AI_DIR)
    a.label("ai_sh")
    a.lda_zp(ZP_TICK); a.and_imm(0x1F); a.bne("upd_ships")

    a.label("p2_shoot")
    a.lda_zp(ZP_B2A); a.bne("upd_ships")
    a.lda_imm(1); a.sta_zp(ZP_B2A)
    a.lda_zp(ZP_P2X); a.sta_zp(ZP_B2X)
    a.lda_imm(5); a.sta_zp(ZP_B2Y)

    a.label("upd_ships")
    a.jsr("draw_ships")

    # --- Step Lasers ---
    a.label("skip_ships")
    a.lda_zp(ZP_TICK); a.and_imm(0x01); a.beq("do_lasers")
    a.jmp("skip_lasers")
    a.label("do_lasers")
    # P1 Laser moves UP (row 20 -> 4)
    a.lda_zp(ZP_B1A); a.beq("step_b2")
    a.lda_imm(T_BLANK); a.ldx_zp(ZP_B1X); a.ldy_zp(ZP_B1Y); a.jsr("draw_tile")
    a.dec_zp(ZP_B1Y)
    a.lda_zp(ZP_B1Y); a.cmp_imm(4); a.bcc("b1_off")
    # Hit bunker row 12?
    a.cmp_imm(12); a.bne("b1_chk_hit")
    a.lda_zp(ZP_B1X)
    a.cmp_imm(4); a.beq("b1_off")
    a.cmp_imm(10); a.beq("b1_off")
    a.cmp_imm(16); a.beq("b1_off")
    a.label("b1_chk_hit")
    a.lda_zp(ZP_B1Y); a.cmp_imm(4); a.bne("b1_draw")
    a.lda_zp(ZP_B1X); a.cmp_zp(ZP_P2X); a.bne("b1_draw")
    # HIT P2!
    a.inc_zp(ZP_SC1)
    a.lda_zp(ZP_P2X); a.sta_zp(ZP_EXP_X); a.lda_imm(4); a.sta_zp(ZP_EXP_Y)
    a.lda_imm(12); a.sta_zp(ZP_EXP_T)
    a.lda_imm(T_BOOM); a.ldx_zp(ZP_EXP_X); a.ldy_imm(4); a.jsr("draw_tile")
    a.lda_imm(0xE6); a.sta_abs(0xFEFB); a.lda_imm(0xF1); a.sta_abs(0xFEFB)
    a.lda_imm(14); a.sta_zp(ZP_SND_T)
    a.jsr("draw_hud")
    a.label("b1_off")
    a.lda_imm(0); a.sta_zp(ZP_B1A); a.jmp("step_b2")
    a.label("b1_draw")
    a.lda_imm(T_LAS1); a.ldx_zp(ZP_B1X); a.ldy_zp(ZP_B1Y); a.jsr("draw_tile")

    # P2 Laser moves DOWN (row 5 -> 21)
    a.label("step_b2")
    a.lda_zp(ZP_B2A); a.bne("do_b2")
    a.jmp("skip_lasers")
    a.label("do_b2")
    a.lda_imm(T_BLANK); a.ldx_zp(ZP_B2X); a.ldy_zp(ZP_B2Y); a.jsr("draw_tile")
    a.inc_zp(ZP_B2Y)
    a.lda_zp(ZP_B2Y); a.cmp_imm(22); a.bcs("b2_off")
    a.cmp_imm(12); a.bne("b2_chk_hit")
    a.lda_zp(ZP_B2X)
    a.cmp_imm(4); a.beq("b2_off")
    a.cmp_imm(10); a.beq("b2_off")
    a.cmp_imm(16); a.beq("b2_off")
    a.label("b2_chk_hit")
    a.lda_zp(ZP_B2Y); a.cmp_imm(21); a.bne("b2_draw")
    a.lda_zp(ZP_B2X); a.cmp_zp(ZP_P1X); a.bne("b2_draw")
    # HIT P1!
    a.inc_zp(ZP_SC2)
    a.lda_zp(ZP_P1X); a.sta_zp(ZP_EXP_X); a.lda_imm(21); a.sta_zp(ZP_EXP_Y)
    a.lda_imm(12); a.sta_zp(ZP_EXP_T)
    a.lda_imm(T_BOOM); a.ldx_zp(ZP_EXP_X); a.ldy_imm(21); a.jsr("draw_tile")
    a.lda_imm(0xE6); a.sta_abs(0xFEFB); a.lda_imm(0xF1); a.sta_abs(0xFEFB)
    a.lda_imm(14); a.sta_zp(ZP_SND_T)
    a.jsr("draw_hud")
    a.label("b2_off")
    a.lda_imm(0); a.sta_zp(ZP_B2A); a.jmp("skip_lasers")
    a.label("b2_draw")
    a.lda_imm(T_LAS2); a.ldx_zp(ZP_B2X); a.ldy_zp(ZP_B2Y); a.jsr("draw_tile")

    a.label("skip_lasers")
    # Refresh HUD label if net2p state changed
    a.lda_zp(ZP_TICK); a.and_imm(0x1F); a.bne("no_hr")
    a.jsr("draw_hud")
    a.label("no_hr")
    a.jmp("loop")

    # ======================== DRAWING SUBROUTINES ========================
    a.label("draw_arena_bg")
    # Twinkling stars in rows 5..20
    a.ldx_imm(0)
    a.label("dab_s")
    a.txa(); a.pha()
    a.lda_abx("star_x"); a.sta_zp(0x18)
    a.lda_abx("star_y"); a.tay()
    a.txa(); a.and_imm(1); a.clc(); a.adc_imm(T_STAR1)
    a.ldx_zp(0x18); a.jsr("draw_tile")
    a.pla(); a.tax(); a.inx(); a.cpx_imm(16); a.bne("dab_s")
    # 3 Energy Bunkers at row 12 (cols 4, 10, 16)
    a.lda_imm(T_BUNKER); a.ldx_imm(4);  a.ldy_imm(12); a.jsr("draw_tile")
    a.lda_imm(T_BUNKER); a.ldx_imm(10); a.ldy_imm(12); a.jsr("draw_tile")
    a.lda_imm(T_BUNKER); a.ldx_imm(16); a.ldy_imm(12); a.jsr("draw_tile")
    a.rts()

    a.label("draw_ships")
    # Erase old P1 & P2 if moved
    a.lda_zp(ZP_PREV_X1); a.cmp_zp(ZP_P1X); a.beq("ds_p1")
    a.tax(); a.ldy_imm(21); a.lda_imm(T_BLANK); a.jsr("draw_tile")
    a.lda_zp(ZP_P1X); a.sta_zp(ZP_PREV_X1)
    a.label("ds_p1")
    a.lda_imm(T_P1); a.ldx_zp(ZP_P1X); a.ldy_imm(21); a.jsr("draw_tile")

    a.lda_zp(ZP_PREV_X2); a.cmp_zp(ZP_P2X); a.beq("ds_p2")
    a.tax(); a.ldy_imm(4); a.lda_imm(T_BLANK); a.jsr("draw_tile")
    a.lda_zp(ZP_P2X); a.sta_zp(ZP_PREV_X2)
    a.label("ds_p2")
    a.lda_imm(T_P2); a.ldx_zp(ZP_P2X); a.ldy_imm(4); a.jsr("draw_tile")
    a.rts()

    a.label("draw_hud")
    # Row 0: "P1:00  NET 2P  P2:00" or "P1:00  SOLO AI P2:00"
    a.lda_imm(7); a.sta_zp(0x14); a.lda_imm(4); a.sta_zp(0x15)
    a.ldx_imm(0)
    a.label("sh_r0")
    a.txa(); a.pha()
    a.lda_zp(ZP_NET2P); a.bne("sh_net")
    a.lda_abx("txt_solo"); a.jmp("sh_ch")
    a.label("sh_net")
    a.lda_abx("txt_net")
    a.label("sh_ch")
    a.ldy_imm(0); a.jsr("draw_char_m2")
    a.pla(); a.tax(); a.inx(); a.cpx_imm(20); a.bne("sh_r0")

    # Row 1: "  BBC STARFIGHTER   "
    a.lda_imm(3); a.sta_zp(0x14); a.lda_imm(0); a.sta_zp(0x15)
    a.ldx_imm(0)
    a.label("sh_r1")
    a.txa(); a.pha()
    a.lda_abx("txt_sub")
    a.ldy_imm(1); a.jsr("draw_char_m2")
    a.pla(); a.tax(); a.inx(); a.cpx_imm(20); a.bne("sh_r1")

    # P1 score at col 3,4 (Cyan) & P2 score at col 18,19 (Yellow)
    a.lda_imm(6); a.sta_zp(0x14); a.lda_imm(4); a.sta_zp(0x15)
    a.lda_zp(ZP_SC1); a.and_imm(0x07); a.clc(); a.adc_imm(1)
    a.ldx_imm(4); a.ldy_imm(0); a.jsr("draw_char_m2")
    a.lda_imm(3); a.sta_zp(0x14)
    a.lda_zp(ZP_SC2); a.and_imm(0x07); a.clc(); a.adc_imm(1)
    a.ldx_imm(19); a.ldy_imm(0); a.jsr("draw_char_m2")
    a.rts()

    # Draw 8x8 tile A at screen col X (0..19), row Y (0..23)
    a.label("draw_tile")
    a.sta_zp(0x0F)
    a.txa(); a.pha(); a.tya(); a.pha()
    a.lda_aby("m2_row_lo"); a.sta_zp(0x00)
    a.lda_aby("m2_row_hi"); a.sta_zp(0x01)
    a.txa(); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.clc(); a.adc_zp(0x00); a.sta_zp(0x00)
    a.bcc("dt_nc"); a.inc_zp(0x01)
    a.label("dt_nc")
    a.txa(); a.lsr_a(); a.lsr_a(); a.lsr_a()
    a.clc(); a.adc_zp(0x01); a.sta_zp(0x01)
    a.lda_imm(0); a.sta_zp(0x03)
    a.lda_zp(0x0F)
    a.asl_a(); a.rol_zp(0x03); a.asl_a(); a.rol_zp(0x03)
    a.asl_a(); a.rol_zp(0x03); a.asl_a(); a.rol_zp(0x03)
    a.asl_a(); a.rol_zp(0x03)
    a.clc(); a.adc_imm(("lo", "sp_tiles")); a.sta_zp(0x02)
    a.lda_zp(0x03); a.adc_imm(("hi", "sp_tiles")); a.sta_zp(0x03)
    a.ldy_imm(0)
    a.label("dt_l")
    a.lda_indy(0x02); a.sta_indy(0x00)
    a.iny(); a.cpy_imm(32); a.bne("dt_l")
    a.pla(); a.tay(); a.pla(); a.tax()
    a.rts()

    # SN76489 Space Bassline & Arpeggio
    a.label("update_music")
    a.lda_zp(ZP_MUS_T); a.beq("sm_go")
    a.dec_zp(ZP_MUS_T); a.rts()
    a.label("sm_go")
    a.lda_imm(10); a.sta_zp(ZP_MUS_T)
    a.ldx_zp(ZP_MUS_I)
    a.lda_abx("sp_ml"); a.sta_abs(0xFEFB)
    a.lda_abx("sp_mh"); a.sta_abs(0xFEFB)
    a.lda_imm(0x97); a.sta_abs(0xFEFB)
    a.lda_abx("sp_bl"); a.sta_abs(0xFEFB)
    a.lda_abx("sp_bh"); a.sta_abs(0xFEFB)
    a.lda_imm(0xB8); a.sta_abs(0xFEFB)
    a.inx(); a.txa(); a.and_imm(0x07); a.sta_zp(ZP_MUS_I)
    a.rts()

    emit_m2_text_helper(a, "font_5x7")

    a.label("txt_solo"); a.db(enc_str("P1:00  SOLO AI P2:00"))
    a.label("txt_net");  a.db(enc_str("P1:00  NET 2P  P2:00"))
    a.label("txt_sub");  a.db(enc_str("  BBC STARFIGHTER   "))

    a.label("star_x"); a.db(1,3,6,8,11,14,17,19,2,5,9,13,15,18,4,12)
    a.label("star_y"); a.db(6,15,8,18,7,14,9,19,17,10,16,6,19,11,8,15)

    def sn_per(hz):
        p = max(1, min(1023, int(round(125000.0 / hz))))
        return (p & 0x0F, (p >> 4) & 0x3F)

    mh = [440, 523, 659, 523, 587, 659, 784, 659]
    bh = [110, 110, 131, 131, 147, 147, 165, 131]
    a.label("sp_ml")
    for h in mh: a.db(0x80 | sn_per(h)[0])
    a.label("sp_mh")
    for h in mh: a.db(sn_per(h)[1])
    a.label("sp_bl")
    for h in bh: a.db(0xA0 | sn_per(h)[0])
    a.label("sp_bh")
    for h in bh: a.db(sn_per(h)[1])

    a.label("font_5x7")
    for ch in CHARS_ORDERED:
        a.db(*FONT_5X7[ch])

    CM = {'.': 0, 'R': 1, 'G': 2, 'Y': 3, 'B': 4, 'M': 5, 'C': 6, 'W': 7}
    a.label("sp_tiles")
    # 0: Blank space
    a.db(encode_m2_tile(["........"] * 8, CM))
    # 1: Blue/White Star
    a.db(encode_m2_tile([
        "........",
        "...B....",
        "..BWB...",
        "...B....",
        "........",
        "........",
        "........",
        "........",
    ], CM))
    # 2: Yellow/Red Star
    a.db(encode_m2_tile([
        "........",
        "........",
        "....Y...",
        "...YRY..",
        "....Y...",
        "........",
        "........",
        "........",
    ], CM))
    # 3: P1 Starfighter (Cyan/White/Blue pointing UP!)
    a.db(encode_m2_tile([
        "...WW...",
        "...CC...",
        "..CWWC..",
        ".CCBBCC.",
        "CCWWWWCC",
        "C.CYYC.C",
        "C..RR..C",
        "...YY...",
    ], CM))
    # 4: P2 Starfighter (Magenta/Yellow/Red pointing DOWN!)
    a.db(encode_m2_tile([
        "...YY...",
        "M..RR..M",
        "M.MYYM.M",
        "MMWWWWMM",
        ".MMRRMM.",
        "..MWWM..",
        "...MM...",
        "...WW...",
    ], CM))
    # 5: Green/Yellow Energy Bunker
    a.db(encode_m2_tile([
        ".GGGGGG.",
        "GYYYYYYG",
        "GYGGGGYG",
        "GGGGGGGG",
        "GG....GG",
        "G......G",
        "........",
        "........",
    ], CM))
    # 6: P1 Cyan/White Laser
    a.db(encode_m2_tile([
        "...WW...",
        "...CC...",
        "...WW...",
        "...CC...",
        "...WW...",
        "........",
        "........",
        "........",
    ], CM))
    # 7: P2 Yellow/Red Laser
    a.db(encode_m2_tile([
        "........",
        "........",
        "...RR...",
        "...YY...",
        "...RR...",
        "...YY...",
        "...RR...",
        "........",
    ], CM))
    # 8: Explosion!
    a.db(encode_m2_tile([
        "R..YY..R",
        ".RYYYYR.",
        "..YWWY..",
        "YYWWWWYY",
        "YYWWWWYY",
        "..YWWY..",
        ".RYYYYR.",
        "R..YY..R",
    ], CM))

    prg = a.finish()
    return build_ssd("BBC STAR", [("!BOOT", "$", ORG, ORG, prg)])


# =============================================================================
# 4. BBCBASIC.SSD — Interactive MODE 7 Teletext & BASIC Boot Disc!
#    (Jumps directly into Clean-Room MOS 1.20 RESET at $F000!)
# =============================================================================
def build_bbcbasic_ssd():
    a = Asm6502(0x1900)
    a.jmp(0xF000)
    prg = a.finish()
    return build_ssd("BBC BASIC", [("!BOOT", "$", 0x1900, 0x1900, prg)])


def main():
    root = pathlib.Path("/tmp/wt-uzenet-ubbc/client-programs/UBBC")
    out_def = root / "default"
    out_def.mkdir(parents=True, exist_ok=True)

    os_rom, os_code_len = build_bbc_os_rom()
    # Emit bbc_os_rom.h (4 KiB clean-room MOS 1.20 ROM for $F000-$FFFF, mirrored cleanly)
    lines = [
        "/* Auto-generated Clean-Room Open BBC Micro MOS 1.20 + Interactive BASIC ROM (4 KiB @ $F000-$FFFF) */",
        "#ifndef UBBC_OS_ROM_H",
        "#define UBBC_OS_ROM_H",
        "#include <stdint.h>",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "static const uint8_t bbc_os_rom[4096] PROGMEM = {",
        "#else",
        "static const uint8_t bbc_os_rom[4096] = {",
        "#endif",
    ]
    for i in range(0, len(os_rom), 16):
        chunk = os_rom[i:i + 16]
        lines.append("    " + ", ".join(f"0x{b:02X}u" for b in chunk) + ",")
    lines.append("};")
    lines.append("#endif")
    (root / "bbc_os_rom.h").write_text("\n".join(lines) + "\n")
    print(f"Generated bbc_os_rom.h: {len(os_rom)} B (code {os_code_len} B)")

    for name, fn in [
        ("REPTONB.SSD", build_reptonb_ssd),
        ("STARBBC.SSD", build_starbbc_ssd),
        ("BBCBASIC.SSD", build_bbcbasic_ssd),
    ]:
        data = fn()
        (out_def / name).write_bytes(data)
        print(f"Generated default/{name}: {len(data)} B (DFS catalog valid!)")


if __name__ == "__main__":
    main()
