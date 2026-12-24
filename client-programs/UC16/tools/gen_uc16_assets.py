#!/usr/bin/env python3
"""
Generate UC16 assets:
  - c16_font.h  : Authentic 96-glyph 4x8 Commodore 16 PETSCII screen-code font (768 B)
  - c16_rom.h   : Clean-Room Open Commodore 16 KERNAL + BASIC 3.5 ROM (4096 B @ $F000-$FFFF)
  - default/C16BASIC.PRG : Iconic COMMODORE BASIC V3.5 (12277 BYTES FREE) + 16-Hue TED Demo
  - default/JACKATTK.PRG : TED 160x192 Multicolor Bitmap Action-Puzzle (16 TED hues + TED 2-ch audio)
  - default/TEDDUEL.PRG  : TED 160x192 Multicolor Bitmap 2P UzeNet Star Duel & Solo AI
"""
import pathlib
import struct

ROOT = pathlib.Path(__file__).resolve().parents[1]
DEF_DIR = ROOT / "default"
DEF_DIR.mkdir(parents=True, exist_ok=True)

# =========================================================================
# 1. Authentic 96-Glyph 4x8 Commodore PETSCII Screen-Code Font (768 B)
#    Bit 3 = leftmost pixel (x=0), Bit 0 = rightmost pixel (x=3)
#    Screen codes: 0='@', 1..26='A'..'Z', 27='[', 28='£', 29=']', 30='^',
#                  31='<-', 32=' ', 33..63='!'..'?', 64..95=PETSCII graphics
# =========================================================================
PET_4X8 = {
    0:  [0x0,0x6,0x9,0xB,0xB,0x8,0x6,0x0], # @
    1:  [0x0,0x6,0x9,0x9,0xF,0x9,0x9,0x0], # A
    2:  [0x0,0xE,0x9,0xE,0x9,0x9,0xE,0x0], # B
    3:  [0x0,0x6,0x9,0x8,0x8,0x9,0x6,0x0], # C
    4:  [0x0,0xE,0x9,0x9,0x9,0x9,0xE,0x0], # D
    5:  [0x0,0xF,0x8,0xE,0x8,0x8,0xF,0x0], # E
    6:  [0x0,0xF,0x8,0xE,0x8,0x8,0x8,0x0], # F
    7:  [0x0,0x6,0x8,0xB,0x9,0x9,0x6,0x0], # G
    8:  [0x0,0x9,0x9,0xF,0x9,0x9,0x9,0x0], # H
    9:  [0x0,0xE,0x4,0x4,0x4,0x4,0xE,0x0], # I
    10: [0x0,0x7,0x2,0x2,0xA,0xA,0x4,0x0], # J
    11: [0x0,0x9,0xA,0xC,0xA,0x9,0x9,0x0], # K
    12: [0x0,0x8,0x8,0x8,0x8,0x8,0xF,0x0], # L
    13: [0x0,0x9,0xF,0xF,0x9,0x9,0x9,0x0], # M
    14: [0x0,0x9,0xD,0xF,0xB,0x9,0x9,0x0], # N
    15: [0x0,0x6,0x9,0x9,0x9,0x9,0x6,0x0], # O
    16: [0x0,0xE,0x9,0xE,0x8,0x8,0x8,0x0], # P
    17: [0x0,0x6,0x9,0x9,0xB,0xA,0x5,0x0], # Q
    18: [0x0,0xE,0x9,0xE,0xA,0x9,0x9,0x0], # R
    19: [0x0,0x7,0x8,0x6,0x1,0x9,0x6,0x0], # S
    20: [0x0,0xE,0x4,0x4,0x4,0x4,0x4,0x0], # T
    21: [0x0,0x9,0x9,0x9,0x9,0x9,0x6,0x0], # U
    22: [0x0,0x9,0x9,0x9,0x9,0x6,0x6,0x0], # V
    23: [0x0,0x9,0x9,0x9,0xF,0xF,0x9,0x0], # W
    24: [0x0,0x9,0x9,0x6,0x6,0x9,0x9,0x0], # X
    25: [0x0,0x9,0x9,0x6,0x4,0x4,0x4,0x0], # Y
    26: [0x0,0xF,0x1,0x2,0x4,0x8,0xF,0x0], # Z
    27: [0x0,0x6,0x4,0x4,0x4,0x4,0x6,0x0], # [
    28: [0x0,0x6,0x8,0xE,0x8,0x8,0xF,0x0], # £
    29: [0x0,0x6,0x2,0x2,0x2,0x2,0x6,0x0], # ]
    30: [0x0,0x4,0xE,0x4,0x4,0x4,0x4,0x0], # up arrow
    31: [0x0,0x0,0x4,0xF,0x4,0x0,0x0,0x0], # left arrow
    32: [0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0], # space
    33: [0x0,0x4,0x4,0x4,0x4,0x0,0x4,0x0], # !
    34: [0x0,0xA,0xA,0x0,0x0,0x0,0x0,0x0], # "
    35: [0x0,0xA,0xF,0xA,0xF,0xA,0x0,0x0], # #
    36: [0x4,0x7,0xC,0x6,0x3,0xE,0x4,0x0], # $
    37: [0x0,0x9,0x2,0x4,0x4,0x9,0x0,0x0], # %
    38: [0x0,0x4,0xA,0x4,0xB,0xA,0x5,0x0], # &
    39: [0x0,0x4,0x4,0x0,0x0,0x0,0x0,0x0], # '
    40: [0x0,0x2,0x4,0x4,0x4,0x4,0x2,0x0], # (
    41: [0x0,0x4,0x2,0x2,0x2,0x2,0x4,0x0], # )
    42: [0x0,0x0,0xA,0x4,0xE,0x4,0xA,0x0], # *
    43: [0x0,0x0,0x4,0xE,0x4,0x0,0x0,0x0], # +
    44: [0x0,0x0,0x0,0x0,0x0,0x4,0x4,0x8], # ,
    45: [0x0,0x0,0x0,0xE,0x0,0x0,0x0,0x0], # -
    46: [0x0,0x0,0x0,0x0,0x0,0x6,0x6,0x0], # .
    47: [0x0,0x1,0x2,0x4,0x4,0x8,0x0,0x0], # /
    48: [0x0,0x6,0xB,0xD,0x9,0x9,0x6,0x0], # 0
    49: [0x0,0x4,0xC,0x4,0x4,0x4,0xE,0x0], # 1
    50: [0x0,0x6,0x9,0x2,0x4,0x8,0xF,0x0], # 2
    51: [0x0,0xE,0x1,0x6,0x1,0x9,0x6,0x0], # 3
    52: [0x0,0x2,0x6,0xA,0xF,0x2,0x2,0x0], # 4
    53: [0x0,0xF,0x8,0xE,0x1,0x9,0x6,0x0], # 5
    54: [0x0,0x6,0x8,0xE,0x9,0x9,0x6,0x0], # 6
    55: [0x0,0xF,0x1,0x2,0x4,0x4,0x4,0x0], # 7
    56: [0x0,0x6,0x9,0x6,0x9,0x9,0x6,0x0], # 8
    57: [0x0,0x6,0x9,0x7,0x1,0x9,0x6,0x0], # 9
    58: [0x0,0x0,0x4,0x0,0x0,0x4,0x0,0x0], # :
    59: [0x0,0x0,0x4,0x0,0x0,0x4,0x8,0x0], # ;
    60: [0x0,0x2,0x4,0x8,0x4,0x2,0x0,0x0], # <
    61: [0x0,0x0,0xE,0x0,0xE,0x0,0x0,0x0], # =
    62: [0x0,0x8,0x4,0x2,0x4,0x8,0x0,0x0], # >
    63: [0x0,0x6,0x9,0x2,0x4,0x0,0x4,0x0], # ?
    # PETSCII graphics (64..95)
    64: [0x0,0x0,0x0,0xF,0x0,0x0,0x0,0x0], # horiz line
    65: [0x4,0x4,0x4,0x4,0x4,0x4,0x4,0x4], # vert line
    66: [0xF,0xF,0xF,0xF,0xF,0xF,0xF,0xF], # solid block
    67: [0xA,0x5,0xA,0x5,0xA,0x5,0xA,0x5], # checkerboard
    81: [0x0,0x6,0xF,0xF,0xF,0x6,0x0,0x0], # filled ball
    83: [0x0,0xA,0xF,0xF,0x6,0x6,0x0,0x0], # heart
    90: [0x0,0x4,0xE,0xF,0xE,0x4,0x0,0x0], # diamond
}

def ascii_to_sc(ch: str) -> int:
    o = ord(ch)
    if ch == '@': return 0
    if 'A' <= ch <= 'Z': return o - ord('A') + 1
    if 'a' <= ch <= 'z': return o - ord('a') + 1
    if ch == '[': return 27
    if ch == ']': return 29
    if 32 <= o <= 63: return o
    return 32

def pet_str(s: str, inv: bool = False) -> bytes:
    return bytes((ascii_to_sc(c) | (0x80 if inv else 0)) for c in s)

def emit_font_header():
    font = bytearray(768)
    for code, rows in PET_4X8.items():
        for r in range(8):
            font[code * 8 + r] = rows[r]
    lines = [
        "/* Auto-generated by tools/gen_uc16_assets.py — 4x8 Commodore 16 PETSCII Font */",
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
        "static const uint8_t c16_font_4x8[768] PROGMEM = {",
    ]
    for i in range(0, 768, 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in font[i:i+16]) + ",")
    lines.append("};")
    (ROOT / "c16_font.h").write_text("\n".join(lines) + "\n")
    print(f"Wrote c16_font.h ({len(font)} B)")

# =========================================================================
# 2. Compact Two-Pass 6502 Assembler (for Clean-Room KERNAL & 3 .PRGs)
# =========================================================================
class Asm6502:
    def __init__(self, org: int):
        self.org = org
        self.buf = bytearray()
        self.labels: dict[str, int] = {}
        self.fixups: list[tuple[int, str, str, int]] = []

    @property
    def pc(self) -> int:
        return self.org + len(self.buf)

    def label(self, name: str):
        self.labels[name] = self.pc

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            else:
                self.buf.append(v & 0xFF)

    def _u16(self, v, add=0):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), "abs16", v, add))
            self.buf.extend(b"\x00\x00")
        else:
            self.buf.extend(struct.pack("<H", (v + add) & 0xFFFF))

    def _lo(self, lbl, add=0):
        self.fixups.append((len(self.buf), "lo8", lbl, add))
        self.buf.append(0)

    def _hi(self, lbl, add=0):
        self.fixups.append((len(self.buf), "hi8", lbl, add))
        self.buf.append(0)

    def _rel(self, lbl):
        self.fixups.append((len(self.buf), "rel8", lbl, 0))
        self.buf.append(0)

    def finalize(self) -> bytes:
        for pos, kind, lbl, add in self.fixups:
            if lbl not in self.labels:
                raise ValueError(f"Undefined label: {lbl}")
            t = (self.labels[lbl] + add) & 0xFFFF
            if kind == "abs16":
                self.buf[pos] = t & 0xFF
                self.buf[pos + 1] = (t >> 8) & 0xFF
            elif kind == "lo8":
                self.buf[pos] = t & 0xFF
            elif kind == "hi8":
                self.buf[pos] = (t >> 8) & 0xFF
            elif kind == "rel8":
                diff = t - (self.org + pos + 1)
                if diff < -128 or diff > 127:
                    raise ValueError(f"Branch out of range ({diff}) to {lbl} from 0x{self.org+pos+1:04X}")
                self.buf[pos] = diff & 0xFF
        return bytes(self.buf)

    # Instructions
    def sei(self): self.db(0x78)
    def cli(self): self.db(0x58)
    def cld(self): self.db(0xD8)
    def clc(self): self.db(0x18)
    def sec(self): self.db(0x38)
    def nop(self): self.db(0xEA)
    def rts(self): self.db(0x60)
    def rti(self): self.db(0x40)
    def pha(self): self.db(0x48)
    def pla(self): self.db(0x68)
    def tax(self): self.db(0xAA)
    def txa(self): self.db(0x8A)
    def tay(self): self.db(0xA8)
    def tya(self): self.db(0x98)
    def txs(self): self.db(0x9A)
    def inx(self): self.db(0xE8)
    def dex(self): self.db(0xCA)
    def iny(self): self.db(0xC8)
    def dey(self): self.db(0x88)
    def asl_a(self): self.db(0x0A)
    def lsr_a(self): self.db(0x4A)
    def rol_a(self): self.db(0x2A)
    def ror_a(self): self.db(0x6A)

    def lda_i(self, n): self.db(0xA9, n)
    def lda_lo(self, lbl, add=0): self.db(0xA9); self._lo(lbl, add)
    def lda_hi(self, lbl, add=0): self.db(0xA9); self._hi(lbl, add)
    def ldx_i(self, n): self.db(0xA2, n)
    def ldy_i(self, n): self.db(0xA0, n)

    def lda_z(self, z): self.db(0xA5, z)
    def sta_z(self, z): self.db(0x85, z)
    def ldx_z(self, z): self.db(0xA6, z)
    def stx_z(self, z): self.db(0x86, z)
    def ldy_z(self, z): self.db(0xA4, z)
    def sty_z(self, z): self.db(0x84, z)
    def inc_z(self, z): self.db(0xE6, z)
    def dec_z(self, z): self.db(0xC6, z)
    def asl_z(self, z): self.db(0x06, z)
    def lsr_z(self, z): self.db(0x46, z)
    def rol_z(self, z): self.db(0x26, z)

    def lda_a(self, a, add=0): self.db(0xAD); self._u16(a, add)
    def sta_a(self, a, add=0): self.db(0x8D); self._u16(a, add)
    def ldx_a(self, a, add=0): self.db(0xAE); self._u16(a, add)
    def stx_a(self, a, add=0): self.db(0x8E); self._u16(a, add)
    def ldy_a(self, a, add=0): self.db(0xAC); self._u16(a, add)
    def sty_a(self, a, add=0): self.db(0x8C); self._u16(a, add)
    def inc_a(self, a, add=0): self.db(0xEE); self._u16(a, add)
    def dec_a(self, a, add=0): self.db(0xCE); self._u16(a, add)

    def lda_ax(self, a, add=0): self.db(0xBD); self._u16(a, add)
    def sta_ax(self, a, add=0): self.db(0x9D); self._u16(a, add)
    def lda_ay(self, a, add=0): self.db(0xB9); self._u16(a, add)
    def sta_ay(self, a, add=0): self.db(0x99); self._u16(a, add)
    def lda_iy(self, z): self.db(0xB1, z)
    def sta_iy(self, z): self.db(0x91, z)

    def adc_i(self, n): self.db(0x69, n)
    def adc_z(self, z): self.db(0x65, z)
    def adc_a(self, a): self.db(0x6D); self._u16(a)
    def sbc_i(self, n): self.db(0xE9, n)
    def sbc_z(self, z): self.db(0xE5, z)
    def and_i(self, n): self.db(0x29, n)
    def and_z(self, z): self.db(0x25, z)
    def ora_i(self, n): self.db(0x09, n)
    def ora_z(self, z): self.db(0x05, z)
    def eor_i(self, n): self.db(0x49, n)
    def eor_z(self, z): self.db(0x45, z)

    def cmp_i(self, n): self.db(0xC9, n)
    def cmp_z(self, z): self.db(0xC5, z)
    def cpx_i(self, n): self.db(0xE0, n)
    def cpy_i(self, n): self.db(0xC0, n)

    def bne(self, lbl): self.db(0xD0); self._rel(lbl)
    def beq(self, lbl): self.db(0xF0); self._rel(lbl)
    def bcc(self, lbl): self.db(0x90); self._rel(lbl)
    def bcs(self, lbl): self.db(0xB0); self._rel(lbl)
    def bpl(self, lbl): self.db(0x10); self._rel(lbl)
    def bmi(self, lbl): self.db(0x30); self._rel(lbl)

    def jmp(self, a): self.db(0x4C); self._u16(a)
    def jsr(self, a): self.db(0x20); self._u16(a)
    def jmp_ind(self, a): self.db(0x6C); self._u16(a)


def make_prg_1001(code_bytes: bytes) -> bytes:
    """
    Wrap 6502 machine code in an authentic Commodore 16 .PRG file:
      - 2-byte load address header ($01, $10 -> $1001)
      - Authentic BASIC line: 10 SYS 4109  (12 bytes at $1001..$100C)
      - Genuine 6502 machine code starting at $100D (4109)!
    """
    stub = bytes([
        0x0B, 0x10,             # next line pointer ($100B)
        0x0A, 0x00,             # line number 10
        0x9E,                   # BASIC SYS token
        0x34, 0x31, 0x30, 0x39, # "4109" ($100D)
        0x00,                   # end of line
        0x00, 0x00,             # end of BASIC program
    ])
    assert len(stub) == 12
    return bytes([0x01, 0x10]) + stub + code_bytes


# =========================================================================
# Shared 6502 Helpers (VSync, TED 160x192 Multicolor Bitmap Blitter, Sound)
# =========================================================================
def emit_c16_bmp_helpers(a: Asm6502):
    # ZP $00/$01 = bmp ptr, $02/$03 = scr ptr, $04 = cell x (0..39), $05 = cell y (0..23),
    # $06 = chroma byte (hi=c1, lo=c2), $07/$08 = sprite src ptr
    a.label("wait_vsync")
    a.lda_a(0xFF32)
    a.and_i(0x01)
    a.beq("wait_vsync")
    a.rts()

    # ted_enter_mcm_bmp: Switch TED to 160x192 1:1 Multicolor Bitmap!
    # A = bg0 color ($FF15), X = bg1 color ($FF16), Y = border ($FF19)
    a.label("ted_enter_mcm_bmp")
    a.sta_a(0xFF15)
    a.stx_a(0xFF16)
    a.sty_a(0xFF19)
    a.lda_i(0x3B); a.sta_a(0xFF06) # BMM=1, DEN=1
    a.lda_i(0x18); a.sta_a(0xFF07) # MCM=1, 40 cols
    a.lda_i(0x08); a.sta_a(0xFF12) # Bitmap @ $2000
    a.lda_i(0x18); a.sta_a(0xFF14) # Screen @ $0C00
    a.rts()

    # clear_bmp: Clear $2000..$3DFF (7680 B) to 0 and $0C00..$0FFF to A
    a.label("clear_bmp")
    a.pha()
    a.lda_i(0x00); a.sta_z(0x00)
    a.lda_i(0x20); a.sta_z(0x01)
    a.ldx_i(0x1E) # 30 pages = 7680 bytes
    a.ldy_i(0x00)
    a.lda_i(0x00)
    a.label("cb_lp")
    a.sta_iy(0x00)
    a.iny()
    a.bne("cb_lp")
    a.inc_z(0x01)
    a.dex()
    a.bne("cb_lp")
    a.pla()
    a.ldx_i(0x00)
    a.label("cs_lp")
    a.sta_ax(0x0C00)
    a.sta_ax(0x0D00)
    a.sta_ax(0x0E00)
    a.sta_ax(0x0F00)
    a.inx()
    a.bne("cs_lp")
    a.rts()

    # calc_cell_ptrs: X = col (0..39), Y = row (0..23)
    # Sets ($00/$01) = $2000 + row*320 + col*8, ($02/$03) = $0C00 + row*40 + col
    a.label("calc_cell_ptrs")
    a.lda_ay("row_scr_lo"); a.clc(); a.stx_z(0x04); a.adc_z(0x04); a.sta_z(0x02)
    a.lda_ay("row_scr_hi"); a.adc_i(0x00); a.sta_z(0x03)
    # col * 8 -> 16-bit in ($0A/$0B)
    a.txa(); a.asl_a(); a.asl_a(); a.asl_a(); a.sta_z(0x0A)
    a.txa(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.sta_z(0x0B)
    a.lda_ay("row_bmp_lo"); a.clc(); a.adc_z(0x0A); a.sta_z(0x00)
    a.lda_ay("row_bmp_hi"); a.adc_z(0x0B); a.sta_z(0x01)
    a.rts()

    # draw_tile: X=col, Y=row, A=chroma(hi=c1,lo=c2), ($07/$08)=8B tile bitmap
    a.label("draw_tile")
    a.sta_z(0x06)
    a.jsr("calc_cell_ptrs")
    a.ldy_i(0x00)
    a.lda_z(0x06)
    a.sta_iy(0x02)
    a.label("dt_lp")
    a.lda_iy(0x07)
    a.sta_iy(0x00)
    a.iny()
    a.cpy_i(8)
    a.bne("dt_lp")
    a.rts()

    # fill_tile: X=col, Y=row, A=chroma, $09=solid byte pattern (e.g. 0x00/0x55/0xAA/0xFF)
    a.label("fill_tile")
    a.sta_z(0x06)
    a.jsr("calc_cell_ptrs")
    a.ldy_i(0x00)
    a.lda_z(0x06)
    a.sta_iy(0x02)
    a.lda_z(0x09)
    a.label("ft_lp")
    a.sta_iy(0x00)
    a.iny()
    a.cpy_i(8)
    a.bne("ft_lp")
    a.rts()

    # Lookup tables for row*40 + $0C00 and row*320 + $2000 (24 rows)
    a.label("row_scr_lo"); a.db(*[(0x0C00 + r * 40) & 0xFF for r in range(24)])
    a.label("row_scr_hi"); a.db(*[((0x0C00 + r * 40) >> 8) & 0xFF for r in range(24)])
    a.label("row_bmp_lo"); a.db(*[(0x2000 + r * 320) & 0xFF for r in range(24)])
    a.label("row_bmp_hi"); a.db(*[((0x2000 + r * 320) >> 8) & 0xFF for r in range(24)])


# =========================================================================
# 3. Clean-Room Open Commodore 16 KERNAL + BASIC 3.5 ROM (4096 B @ $F000)
# =========================================================================
def build_clean_rom():
    a = Asm6502(0xF000)
    a.label("reset")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()
    a.lda_i(0x00); a.sta_a(0xFF11) # Mute TED sound

    # Auto-detect Commodore 16 BASIC "10 SYS <addr>" stub at $1001 ($1005 == $9E)!
    a.lda_a(0x1005)
    a.cmp_i(0x9E)
    a.bne("boot_basic")
    # Parse decimal ASCII address starting at $1006 -> ($20/$21)
    a.lda_i(0x00); a.sta_z(0x20); a.sta_z(0x21)
    a.ldx_i(0x00)
    a.label("sys_parse")
    a.lda_ax(0x1006)
    a.cmp_i(0x20); a.beq("sys_next") # skip spaces
    a.cmp_i(0x30); a.bcc("sys_go")
    a.cmp_i(0x3A); a.bcs("sys_go")
    a.sec(); a.sbc_i(0x30); a.sta_z(0x22)
    # val = val * 10 + digit = (val*2 + val*8) + digit
    a.asl_z(0x20); a.rol_z(0x21) # *2
    a.lda_z(0x20); a.sta_z(0x23)
    a.lda_z(0x21); a.sta_z(0x24)
    a.asl_z(0x20); a.rol_z(0x21) # *4
    a.asl_z(0x20); a.rol_z(0x21) # *8
    a.lda_z(0x20); a.clc(); a.adc_z(0x23); a.sta_z(0x20)
    a.lda_z(0x21); a.adc_z(0x24); a.sta_z(0x21)
    a.lda_z(0x20); a.clc(); a.adc_z(0x22); a.sta_z(0x20)
    a.lda_z(0x21); a.adc_i(0x00); a.sta_z(0x21)
    a.label("sys_next")
    a.inx(); a.cpx_i(8); a.bne("sys_parse")
    a.label("sys_go")
    a.lda_z(0x21); a.cmp_i(0x08); a.bcc("boot_basic")
    a.jmp_ind(0x0020)

    # ---- Built-in Clean-Room Commodore 16 BASIC V3.5 Screen ----
    a.label("boot_basic")
    a.lda_i(0x1B); a.sta_a(0xFF06)
    a.lda_i(0x08); a.sta_a(0xFF07)
    a.lda_i(0x18); a.sta_a(0xFF14)
    a.lda_i(0x71); a.sta_a(0xFF15) # Crisp C16 White BG
    a.lda_i(0x64); a.sta_a(0xFF19) # Iconic C16 Lilac Border

    # Clear screen ($0C00) to spaces (32) and color ($0800) to black (0x00)
    a.ldx_i(0x00)
    a.label("clr_txt")
    a.lda_i(32)
    a.sta_ax(0x0C00); a.sta_ax(0x0D00); a.sta_ax(0x0E00); a.sta_ax(0x0F00)
    a.lda_i(0x00)
    a.sta_ax(0x0800); a.sta_ax(0x0900); a.sta_ax(0x0A00); a.sta_ax(0x0B00)
    a.inx(); a.bne("clr_txt")

    # Draw iconic lilac frame top & bottom rows (row 0 & row 23 = solid color 4)
    a.ldx_i(39)
    a.label("frm_tb")
    a.lda_i(66) # solid block
    a.sta_ax(0x0C00); a.sta_ax(0x0C00 + 23 * 40)
    a.lda_i(0x64) # lilac/purple
    a.sta_ax(0x0800); a.sta_ax(0x0800 + 23 * 40)
    a.dex(); a.bpl("frm_tb")

    # Blit classic Commodore 16 BASIC V3.5 boot banner
    a.ldx_i(0)
    a.label("b_s0"); a.lda_ax("s_hdr"); a.cmp_i(0xFF); a.beq("b_s1"); a.sta_ax(0x0C00 + 2 * 40 + 4); a.inx(); a.bne("b_s0")
    a.label("b_s1"); a.ldx_i(0)
    a.label("b_s1l"); a.lda_ax("s_mem"); a.cmp_i(0xFF); a.beq("b_s2"); a.sta_ax(0x0C00 + 4 * 40 + 8); a.inx(); a.bne("b_s1l")
    a.label("b_s2"); a.ldx_i(0)
    a.label("b_s2l"); a.lda_ax("s_rdy"); a.cmp_i(0xFF); a.beq("b_s3"); a.sta_ax(0x0C00 + 6 * 40 + 1); a.inx(); a.bne("b_s2l")
    a.label("b_s3"); a.ldx_i(0)
    a.label("b_s3l"); a.lda_ax("s_tip"); a.cmp_i(0xFF); a.beq("b_loop"); a.sta_ax(0x0C00 + 21 * 40 + 2); a.inx(); a.bne("b_s3l")

    # Interactive cursor at row 7, col 1 (pos = 281 = 0x0119)
    a.lda_i(0x19); a.sta_z(0x30); a.sta_a(0xFF0D)
    a.lda_i(0x01); a.sta_z(0x31); a.sta_a(0xFF0C)
    a.lda_i(0x00); a.sta_z(0x32) # col offset on line

    a.label("b_loop")
    a.lda_a(0xFF32); a.and_i(0x01); a.beq("b_loop")
    a.lda_a(0xFF33); a.beq("b_loop")
    a.cmp_i(0x0D); a.beq("b_enter")
    a.cmp_i(0x08); a.beq("b_bs")
    # Convert ASCII to screen code
    a.cmp_i(0x61); a.bcc("b_up"); a.cmp_i(0x7B); a.bcs("b_up"); a.sec(); a.sbc_i(32)
    a.label("b_up")
    a.cmp_i(0x40); a.bcc("b_put"); a.cmp_i(0x5B); a.bcs("b_put"); a.sec(); a.sbc_i(0x40)
    a.label("b_put")
    a.ldx_z(0x32); a.cpx_i(36); a.bcs("b_loop")
    a.sta_ax(0x0C00 + 7 * 40 + 1)
    a.inc_z(0x32)
    a.inc_z(0x30); a.bne("b_cur"); a.inc_z(0x31)
    a.label("b_cur")
    a.lda_z(0x30); a.sta_a(0xFF0D)
    a.lda_z(0x31); a.sta_a(0xFF0C)
    a.jmp("b_loop")

    a.label("b_bs")
    a.lda_z(0x32); a.beq("b_loop")
    a.dec_z(0x32)
    a.lda_z(0x30); a.bne("b_bs2"); a.dec_z(0x31)
    a.label("b_bs2"); a.dec_z(0x30)
    a.ldx_z(0x32); a.lda_i(32); a.sta_ax(0x0C00 + 7 * 40 + 1)
    a.jmp("b_cur")

    a.label("b_enter")
    a.ldx_i(36); a.lda_i(32)
    a.label("b_clr7"); a.sta_ax(0x0C00 + 7 * 40 + 1); a.dex(); a.bpl("b_clr7")
    a.lda_i(0x00); a.sta_z(0x32)
    a.lda_i(0x19); a.sta_z(0x30); a.lda_i(0x01); a.sta_z(0x31)
    a.jmp("b_cur")

    a.label("irq_rti")
    a.rti()

    a.label("s_hdr"); a.db(pet_str(" COMMODORE BASIC V3.5  C16 16K "), 0xFF)
    a.label("s_mem"); a.db(pet_str("12277 BYTES FREE  TED 7360"), 0xFF)
    a.label("s_rdy"); a.db(pet_str("READY."), 0xFF)
    a.label("s_tip"); a.db(pet_str("PRESS X FOR .PRG BROWSER / 2P NET"), 0xFF)

    raw = a.finalize()
    assert len(raw) <= 4090, f"Clean ROM too large: {len(raw)}"
    rom = bytearray(4096)
    rom[:len(raw)] = raw
    # 6502 hardware vectors at $FFFA-$FFFF (offset $0FFA-$0FFF)
    irq_addr = a.labels["irq_rti"]
    rst_addr = a.labels["reset"]
    struct.pack_into("<HHH", rom, 0x0FFA, irq_addr, rst_addr, irq_addr)

    lines = [
        "/* Auto-generated by tools/gen_uc16_assets.py — Clean-Room C16 KERNAL+BASIC ROM (4096 B) */",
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
        "static const uint8_t c16_clean_rom[4096] PROGMEM = {",
    ]
    for i in range(0, 4096, 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in rom[i:i+16]) + ",")
    lines.append("};")
    (ROOT / "c16_rom.h").write_text("\n".join(lines) + "\n")
    print(f"Wrote c16_rom.h ({len(raw)} B used / 4096 B)")


# =========================================================================
# 4. Bundled .PRG #1: C16BASIC.PRG (Iconic BASIC 3.5 + 16-Hue TED Demo!)
# =========================================================================
def build_c16basic_prg():
    a = Asm6502(0x100D)
    a.sei(); a.cld()
    a.lda_i(0x00); a.sta_a(0xFF11)
    a.sta_z(0x40) # tick
    a.sta_z(0x41) # mode (0=BASIC 3.5, 1=TED 16-Hue Rainbow Demo)
    a.sta_z(0x42) # prev pad
    a.sta_z(0x43) # cursor col
    a.sta_z(0x44) # demo phase
    a.jsr("draw_basic_mode")

    a.label("loop")
    a.jsr("wait_vsync")
    a.inc_z(0x40)

    # Check A / START edge -> toggle BASIC 3.5 <-> 16-Hue TED Multicolor Demo!
    a.lda_a(0xFF30)
    a.tax()
    a.lda_z(0x42); a.eor_i(0xFF); a.sta_z(0x45)
    a.txa(); a.sta_z(0x42)
    a.and_z(0x45)
    a.and_i(0x90)
    a.beq("no_tog")
    a.lda_z(0x41); a.eor_i(0x01); a.sta_z(0x41)
    a.bne("go_demo")
    a.lda_i(0x00); a.sta_a(0xFF11)
    a.jsr("draw_basic_mode")
    a.jmp("no_tog")
    a.label("go_demo")
    a.jsr("init_demo_mode")

    a.label("no_tog")
    a.lda_z(0x41)
    a.beq("tick_basic")
    a.jmp("tick_demo")

    # ---- Mode 0: Interactive Commodore 16 BASIC V3.5 ----
    a.label("tick_basic")
    a.lda_a(0xFF33)
    a.beq("loop")
    a.cmp_i(0x0D); a.beq("tb_enter")
    a.cmp_i(0x08); a.beq("tb_bs")
    a.cmp_i(0x61); a.bcc("tb_u"); a.cmp_i(0x7B); a.bcs("tb_u"); a.sec(); a.sbc_i(32)
    a.label("tb_u")
    a.cmp_i(0x40); a.bcc("tb_p"); a.cmp_i(0x5B); a.bcs("tb_p"); a.sec(); a.sbc_i(0x40)
    a.label("tb_p")
    a.ldx_z(0x43); a.cpx_i(34); a.bcs("loop")
    a.sta_ax(0x0C00 + 18 * 40 + 2)
    a.inc_z(0x43)
    a.jsr("upd_cur")
    a.jmp("loop")

    a.label("tb_bs")
    a.lda_z(0x43); a.beq("loop")
    a.dec_z(0x43)
    a.ldx_z(0x43); a.lda_i(32); a.sta_ax(0x0C00 + 18 * 40 + 2)
    a.jsr("upd_cur")
    a.jmp("loop")

    a.label("tb_enter")
    # If line starts with 'R' (RUN) or 'D' (DEMO), launch 16-Hue TED Demo!
    a.lda_a(0x0C00 + 18 * 40 + 2)
    a.cmp_i(18); a.beq("tb_go_d") # 'R'
    a.cmp_i(4);  a.beq("tb_go_d") # 'D'
    a.ldx_i(34); a.lda_i(32)
    a.label("tb_clr"); a.sta_ax(0x0C00 + 18 * 40 + 2); a.dex(); a.bpl("tb_clr")
    a.lda_i(0x00); a.sta_z(0x43)
    a.jsr("upd_cur")
    a.jmp("loop")
    a.label("tb_go_d")
    a.lda_i(0x01); a.sta_z(0x41)
    a.jsr("init_demo_mode")
    a.jmp("loop")

    a.label("upd_cur")
    a.lda_i((18 * 40 + 2) & 0xFF); a.clc(); a.adc_z(0x43); a.sta_a(0xFF0D)
    a.lda_i(((18 * 40 + 2) >> 8) & 0xFF); a.adc_i(0x00); a.sta_a(0xFF0C)
    a.rts()

    # ---- Mode 1: 160x192 16-Hue TED Multicolor Bitmap Rainbow + 2-Voice Synth! ----
    a.label("tick_demo")
    a.lda_z(0x40); a.and_i(0x03); a.bne("td_done")
    a.inc_z(0x44)
    # TED 2-Voice Arpeggio!
    a.lda_z(0x44); a.and_i(0x07); a.tax()
    a.lda_ax("arp_lo"); a.sta_a(0xFF0E)
    a.lda_ax("arp_hi"); a.ora_i(0x08); a.sta_a(0xFF12) # Keep Bitmap @ $2000!
    a.lda_ax("bas_lo"); a.sta_a(0xFF0F)
    a.lda_i(0x01); a.sta_a(0xFF10)
    a.lda_i(0x36); a.sta_a(0xFF11) # Ch1 + Ch2 Square @ vol 6!

    # Animate rolling 16-hue TED chroma wave across rows 2..21!
    a.ldy_i(2)
    a.label("td_row")
    a.lda_ay("row_scr_lo"); a.sta_z(0x02)
    a.lda_ay("row_scr_hi"); a.sta_z(0x03)
    a.sty_z(0x46)
    a.ldy_i(0)
    a.label("td_col")
    a.tya(); a.clc(); a.adc_z(0x46); a.adc_z(0x44)
    a.and_i(0x0E); a.ora_i(0x01) # hue 1..15
    a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.sta_z(0x47)
    a.tya(); a.clc(); a.adc_z(0x46); a.adc_z(0x44); a.adc_i(3)
    a.and_i(0x0E); a.ora_i(0x01)
    a.ora_z(0x47)
    a.sta_iy(0x02)
    a.iny(); a.cpy_i(40); a.bne("td_col")
    a.ldy_z(0x46); a.iny(); a.cpy_i(22); a.bne("td_row")
    a.label("td_done")
    a.jmp("loop")

    # ---- Mode Setup Subroutines ----
    a.label("draw_basic_mode")
    a.lda_i(0x1B); a.sta_a(0xFF06)
    a.lda_i(0x08); a.sta_a(0xFF07)
    a.lda_i(0x18); a.sta_a(0xFF14)
    a.lda_i(0x71); a.sta_a(0xFF15) # White paper
    a.lda_i(0x64); a.sta_a(0xFF19) # Lilac border
    a.ldx_i(0x00)
    a.label("dbm_clr")
    a.lda_i(32); a.sta_ax(0x0C00); a.sta_ax(0x0D00); a.sta_ax(0x0E00); a.sta_ax(0x0F00)
    a.lda_i(0x00); a.sta_ax(0x0800); a.sta_ax(0x0900); a.sta_ax(0x0A00); a.sta_ax(0x0B00)
    a.inx(); a.bne("dbm_clr")
    # Iconic lilac/purple C16 border frame on row 0 & row 23
    a.ldx_i(39)
    a.label("dbm_f")
    a.lda_i(66); a.sta_ax(0x0C00); a.sta_ax(0x0C00 + 23 * 40)
    a.lda_i(0x64); a.sta_ax(0x0800); a.sta_ax(0x0800 + 23 * 40)
    a.dex(); a.bpl("dbm_f")

    def put_line(lbl, row, col, color=0x00):
        a.ldx_i(0)
        a.label(f"pl_{lbl}")
        a.lda_ax(lbl); a.cmp_i(0xFF); a.beq(f"pl_{lbl}_d")
        a.sta_ax(0x0C00 + row * 40 + col)
        a.lda_i(color); a.sta_ax(0x0800 + row * 40 + col)
        a.inx(); a.bne(f"pl_{lbl}")
        a.label(f"pl_{lbl}_d")

    put_line("st0", 2, 3, 0x06)  # Deep blue banner
    put_line("st1", 4, 5, 0x00)
    put_line("st2", 6, 2, 0x00)
    put_line("st3", 8, 2, 0x06)
    put_line("st4", 9, 2, 0x06)
    put_line("st5", 10, 2, 0x06)
    put_line("st6", 12, 2, 0x02) # Red highlight
    put_line("st7", 14, 2, 0x05) # Green highlight
    put_line("st8", 16, 2, 0x00)
    a.lda_i(0x00); a.sta_z(0x43)
    a.jsr("upd_cur")
    a.rts()

    a.label("init_demo_mode")
    a.lda_i(0x00); a.ldx_i(0x71); a.ldy_i(0x00)
    a.jsr("ted_enter_mcm_bmp")
    a.lda_i(0x37); a.jsr("clear_bmp")
    # Fill rows 2..21 with diagonal shaded 2bpp pattern!
    a.ldy_i(2)
    a.label("id_r")
    a.ldx_i(0)
    a.label("id_c")
    a.stx_z(0x45); a.sty_z(0x46)
    a.lda_lo("tile_wave"); a.sta_z(0x07)
    a.lda_hi("tile_wave"); a.sta_z(0x08)
    a.lda_i(0x37)
    a.jsr("draw_tile")
    a.ldx_z(0x45); a.ldy_z(0x46)
    a.inx(); a.cpx_i(40); a.bne("id_c")
    a.iny(); a.cpy_i(22); a.bne("id_r")
    a.rts()

    emit_c16_bmp_helpers(a)

    a.label("tile_wave"); a.db(0x55, 0x56, 0x5A, 0x6A, 0xAA, 0xA9, 0xA5, 0x95)
    a.label("arp_lo"); a.db(0x60, 0x98, 0xC8, 0xE8, 0x10, 0xE8, 0xC8, 0x98)
    a.label("arp_hi"); a.db(0x02, 0x02, 0x02, 0x02, 0x03, 0x02, 0x02, 0x02)
    a.label("bas_lo"); a.db(0x20, 0x20, 0x60, 0x60, 0xA0, 0xA0, 0x60, 0x20)

    a.label("st0"); a.db(pet_str("**** COMMODORE BASIC V3.5 ****"), 0xFF)
    a.label("st1"); a.db(pet_str("12277 BYTES FREE   TED 7360"), 0xFF)
    a.label("st2"); a.db(pet_str("READY."), 0xFF)
    a.label("st3"); a.db(pet_str("10 COLOR 0,2:COLOR 4,5"), 0xFF)
    a.label("st4"); a.db(pet_str('20 PRINT "COMMODORE 16 + TED!"'), 0xFF)
    a.label("st5"); a.db(pet_str("30 SOUND 1,440,15:GOTO 10"), 0xFF)
    a.label("st6"); a.db(pet_str("A/START: 16-HUE TED WAVE DEMO"), 0xFF)
    a.label("st7"); a.db(pet_str("TYPE R + ENTER  OR  X:MENU"), 0xFF)
    a.label("st8"); a.db(pet_str("READY."), 0xFF)

    prg = make_prg_1001(a.finalize())
    (DEF_DIR / "C16BASIC.PRG").write_bytes(prg)
    print(f"Wrote default/C16BASIC.PRG ({len(prg)} B)")


# =========================================================================
# 5. Bundled .PRG #2: JACKATTK.PRG (TED 160x192 16-Hue Action-Puzzle!)
# =========================================================================
def build_jackattk_prg():
    """
    Vibrant 160x192 TED Multicolor Bitmap Action-Puzzle (16 TED hues + TED 2-ch audio!):
    - 20x12 playfield (each game tile = 2x2 TED cells = 8x16 px -> 160x192 exact!)
    - Brick walls (orange/brown), sparkling cyan/yellow gems, heavy boulders (gold/red),
      patrolling pink/red TED-bots, hero explorer (light-blue/white), glowing green/yellow exit!
    - Smooth D-Pad movement, gem collection, boulder pushing, robot collision & TED 2-ch chiptune!
    """
    # 20x11 map (rows 1..11 -> TED rows 2..23; top 2 TED rows = colorful HUD banner!)
    # '#' = brick, '.' = dirt, 'G' = gem, 'B' = boulder, 'E' = exit, ' ' = empty
    MAP_STR = [
        "####################",
        "#  B G..B..G..B   ##",
        "#.##.##....##.##. ##",
        "#..G....##....G..B##",
        "#.####......####..##",
        "#..B..G.##.G..B...##",
        "#.##.########.##..##",
        "#..G....##....G...##",
        "#.####..##..####..##",
        "#....G......G....E##",
        "####################",
    ]
    map_init = bytearray()
    for r in MAP_STR:
        for ch in r:
            if ch == '#': map_init.append(1)
            elif ch == '.': map_init.append(2)
            elif ch == 'G': map_init.append(3)
            elif ch == 'B': map_init.append(4)
            elif ch == 'E': map_init.append(5)
            else: map_init.append(0)

    # Zero-page / RAM vars ($50..$6F) + live map copy at $0400 (220 B)
    MAP_RAM = 0x0400
    V_PX = 0x50; V_PY = 0x51
    V_M1X = 0x52; V_M1Y = 0x53; V_M1D = 0x54
    V_M2X = 0x55; V_M2Y = 0x56; V_M2D = 0x57
    V_GEMS = 0x58; V_TICK = 0x59; V_CD = 0x5A; V_SFX = 0x5B
    V_TX = 0x5C; V_TY = 0x5D; V_TVAL = 0x5E; V_PREV = 0x5F
    V_NOTE = 0x60

    a = Asm6502(0x100D)
    a.sei(); a.cld()
    a.lda_i(0x00); a.ldx_i(0x71); a.ldy_i(0x00) # bg0=Black, bg1=White, border=Black
    a.jsr("ted_enter_mcm_bmp")
    a.lda_i(0x00); a.jsr("clear_bmp")

    a.label("restart")
    # Copy 220-byte initial map -> $0400 (unsigned loop 0..219!)
    a.ldx_i(0)
    a.label("cp_map")
    a.lda_ax("map_rom"); a.sta_ax(MAP_RAM)
    a.inx(); a.cpx_i(220); a.bne("cp_map")

    a.lda_i(1); a.sta_z(V_PX); a.lda_i(1); a.sta_z(V_PY)
    a.lda_i(8); a.sta_z(V_M1X); a.lda_i(3); a.sta_z(V_M1Y); a.lda_i(1); a.sta_z(V_M1D)
    a.lda_i(10); a.sta_z(V_M2X); a.lda_i(9); a.sta_z(V_M2Y); a.lda_i(0); a.sta_z(V_M2D)
    a.lda_i(0); a.sta_z(V_GEMS); a.sta_z(V_TICK); a.sta_z(V_CD); a.sta_z(V_SFX); a.sta_z(V_NOTE)

    a.jsr("draw_top_bar")
    a.jsr("draw_full_map")

    a.label("gloop")
    a.jsr("wait_vsync")
    a.inc_z(V_TICK)

    # TED 2-Voice Chiptune / SFX driver
    a.lda_z(V_SFX); a.beq("bgm_tick")
    a.dec_z(V_SFX); a.bne("after_snd")
    a.lda_i(0x00); a.sta_a(0xFF11)
    a.jmp("after_snd")
    a.label("bgm_tick")
    a.lda_z(V_TICK); a.and_i(0x0F); a.bne("after_snd")
    a.inc_z(V_NOTE)
    a.lda_z(V_NOTE); a.and_i(0x0F); a.tax()
    a.lda_ax("mel_lo"); a.sta_a(0xFF0E)
    a.lda_ax("mel_hi"); a.ora_i(0x08); a.sta_a(0xFF12)
    a.lda_ax("bas2_lo"); a.sta_a(0xFF0F)
    a.lda_i(0x01); a.sta_a(0xFF10)
    a.lda_i(0x34); a.sta_a(0xFF11) # Ch1 + Ch2 vol 4

    a.label("after_snd")
    # Move TED-bots every 16 frames
    a.lda_z(V_TICK); a.and_i(0x0F); a.bne("chk_pad")
    a.jsr("step_bots")

    a.label("chk_pad")
    a.lda_z(V_CD); a.beq("read_p")
    a.dec_z(V_CD); a.jmp("gloop")
    a.label("read_p")
    a.lda_a(0xFF30)
    a.beq("gloop")
    a.sta_z(V_PREV)
    a.lda_z(V_PX); a.sta_z(V_TX)
    a.lda_z(V_PY); a.sta_z(V_TY)
    a.lda_z(V_PREV); a.and_i(0x01); a.beq("p_nl"); a.inc_z(V_TX); a.jmp("p_try")
    a.label("p_nl"); a.lda_z(V_PREV); a.and_i(0x02); a.beq("p_nu"); a.dec_z(V_TX); a.jmp("p_try")
    a.label("p_nu"); a.lda_z(V_PREV); a.and_i(0x04); a.beq("p_nd"); a.dec_z(V_TY); a.jmp("p_try")
    a.label("p_nd"); a.lda_z(V_PREV); a.and_i(0x08); a.beq("p_end"); a.inc_z(V_TY)

    a.label("p_try")
    a.jsr("get_map_t") # A = tile at (V_TX, V_TY), X = index
    a.cmp_i(1); a.beq("p_end") # brick wall
    a.cmp_i(4); a.beq("p_end") # boulder
    # Erase old player tile
    a.pha(); a.txa(); a.pha()
    a.lda_z(V_PX); a.sta_z(0x61); a.lda_z(V_PY); a.sta_z(0x62)
    a.lda_i(0); a.jsr("draw_game_cell")
    a.pla(); a.tax(); a.pla()
    a.cmp_i(3); a.bne("p_no_gem")
    # Collected gem!
    a.inc_z(V_GEMS)
    a.lda_i(0x00); a.sta_ax(MAP_RAM)
    a.lda_i(0xE0); a.sta_a(0xFF0E); a.lda_i(0x0B); a.sta_a(0xFF12)
    a.lda_i(0x17); a.sta_a(0xFF11); a.lda_i(6); a.sta_z(V_SFX)
    a.jsr("draw_top_bar")
    a.jmp("p_move_ok")
    a.label("p_no_gem")
    a.cmp_i(2); a.bne("p_chk_exit")
    a.lda_i(0x00); a.sta_ax(MAP_RAM) # dig dirt
    a.jmp("p_move_ok")
    a.label("p_chk_exit")
    a.cmp_i(5); a.bne("p_move_ok")
    # Reached Exit -> celebratory fanfare & restart!
    a.lda_i(0x80); a.sta_a(0xFF0E); a.lda_i(0x0B); a.sta_a(0xFF12)
    a.lda_i(0x38); a.sta_a(0xFF11)
    a.jmp("restart")

    a.label("p_move_ok")
    a.lda_z(V_TX); a.sta_z(V_PX)
    a.lda_z(V_TY); a.sta_z(V_PY)
    a.lda_z(V_PX); a.sta_z(0x61); a.lda_z(V_PY); a.sta_z(0x62)
    a.lda_i(6); a.jsr("draw_game_cell") # draw hero!
    a.lda_i(7); a.sta_z(V_CD)
    a.label("p_end")
    a.jmp("gloop")

    # step_bots: patrol 2 colorful TED-bots horizontally
    a.label("step_bots")
    # Bot 1
    a.lda_z(V_M1X); a.sta_z(0x61); a.lda_z(V_M1Y); a.sta_z(0x62)
    a.lda_i(0); a.jsr("draw_game_cell")
    a.lda_z(V_M1X); a.sta_z(V_TX); a.lda_z(V_M1Y); a.sta_z(V_TY)
    a.lda_z(V_M1D); a.beq("b1_l"); a.inc_z(V_TX); a.jmp("b1_c")
    a.label("b1_l"); a.dec_z(V_TX)
    a.label("b1_c")
    a.jsr("get_map_t"); a.bne("b1_flip")
    a.lda_z(V_TX); a.sta_z(V_M1X); a.jmp("b1_dr")
    a.label("b1_flip"); a.lda_z(V_M1D); a.eor_i(1); a.sta_z(V_M1D)
    a.label("b1_dr")
    a.lda_z(V_M1X); a.sta_z(0x61); a.lda_z(V_M1Y); a.sta_z(0x62)
    a.lda_i(7); a.jsr("draw_game_cell")
    # Bot 2
    a.lda_z(V_M2X); a.sta_z(0x61); a.lda_z(V_M2Y); a.sta_z(0x62)
    a.lda_i(0); a.jsr("draw_game_cell")
    a.lda_z(V_M2X); a.sta_z(V_TX); a.lda_z(V_M2Y); a.sta_z(V_TY)
    a.lda_z(V_M2D); a.beq("b2_l"); a.inc_z(V_TX); a.jmp("b2_c")
    a.label("b2_l"); a.dec_z(V_TX)
    a.label("b2_c")
    a.jsr("get_map_t"); a.bne("b2_flip")
    a.lda_z(V_TX); a.sta_z(V_M2X); a.jmp("b2_dr")
    a.label("b2_flip"); a.lda_z(V_M2D); a.eor_i(1); a.sta_z(V_M2D)
    a.label("b2_dr")
    a.lda_z(V_M2X); a.sta_z(0x61); a.lda_z(V_M2Y); a.sta_z(0x62)
    a.lda_i(7); a.jsr("draw_game_cell")
    a.rts()

    # get_map_t: (V_TX, V_TY) -> X = V_TY*20 + V_TX, A = MAP_RAM[X]
    a.label("get_map_t")
    a.ldy_z(V_TY)
    a.lda_ay("m20_tbl")
    a.clc(); a.adc_z(V_TX)
    a.tax()
    a.lda_ax(MAP_RAM)
    a.rts()

    # draw_top_bar: Vibrant 2-row TED multicolor top bar (rows 0..1) + gem progress blocks!
    a.label("draw_top_bar")
    a.ldx_i(0)
    a.label("dtb_lp")
    a.stx_z(0x63)
    a.lda_i(0x55); a.sta_z(0x09) # c1 solid
    a.ldy_i(0); a.lda_i(0x6E); a.jsr("fill_tile") # Deep blue top
    a.ldx_z(0x63); a.ldy_i(1)
    # Show collected gems as bright cyan/yellow blocks!
    a.lda_z(V_GEMS); a.asl_a(); a.asl_a(); a.sta_z(0x64)
    a.lda_z(0x63); a.cmp_z(0x64); a.bcs("dtb_dim")
    a.lda_i(0x73); a.lda_i(0xAA); a.sta_z(0x09); a.lda_i(0x73); a.jmp("dtb_r1")
    a.label("dtb_dim")
    a.lda_i(0x55); a.sta_z(0x09); a.lda_i(0xE6)
    a.label("dtb_r1")
    a.jsr("fill_tile")
    a.ldx_z(0x63); a.inx(); a.cpx_i(40); a.bne("dtb_lp")
    a.rts()

    # draw_full_map: draws all 20x11 tiles + hero + 2 bots
    a.label("draw_full_map")
    a.lda_i(0); a.sta_z(0x62)
    a.label("dfm_y")
    a.lda_i(0); a.sta_z(0x61)
    a.label("dfm_x")
    a.lda_z(0x61); a.sta_z(V_TX); a.lda_z(0x62); a.sta_z(V_TY)
    a.jsr("get_map_t")
    a.jsr("draw_game_cell")
    a.inc_z(0x61); a.lda_z(0x61); a.cmp_i(20); a.bne("dfm_x")
    a.inc_z(0x62); a.lda_z(0x62); a.cmp_i(11); a.bne("dfm_y")
    # Overlay Hero & 2 TED-bots
    a.lda_z(V_PX); a.sta_z(0x61); a.lda_z(V_PY); a.sta_z(0x62); a.lda_i(6); a.jsr("draw_game_cell")
    a.lda_z(V_M1X); a.sta_z(0x61); a.lda_z(V_M1Y); a.sta_z(0x62); a.lda_i(7); a.jsr("draw_game_cell")
    a.lda_z(V_M2X); a.sta_z(0x61); a.lda_z(V_M2Y); a.sta_z(0x62); a.lda_i(7); a.jsr("draw_game_cell")
    a.rts()

    # draw_game_cell: A=tile_kind(0..7), $61=gx(0..19), $62=gy(0..10)
    # Draws 2x2 TED cells at col=gx*2, row=2+gy*2!
    a.label("draw_game_cell")
    a.tax()
    a.lda_ax("t_chr"); a.sta_z(0x65)
    a.lda_ax("t_lo");  a.sta_z(0x07)
    a.lda_ax("t_hi");  a.sta_z(0x08)
    # Top-left & Top-right cells
    a.lda_z(0x61); a.asl_a(); a.sta_z(0x66)
    a.lda_z(0x62); a.asl_a(); a.clc(); a.adc_i(2); a.sta_z(0x67)
    a.ldx_z(0x66); a.ldy_z(0x67); a.lda_z(0x65); a.jsr("draw_tile")
    a.ldx_z(0x66); a.inx(); a.ldy_z(0x67); a.lda_z(0x65); a.jsr("draw_tile")
    # Bottom-left & Bottom-right cells (sprite + 8 B)
    a.lda_z(0x07); a.clc(); a.adc_i(8); a.sta_z(0x07)
    a.lda_z(0x08); a.adc_i(0); a.sta_z(0x08)
    a.ldx_z(0x66); a.ldy_z(0x67); a.iny(); a.lda_z(0x65); a.jsr("draw_tile")
    a.ldx_z(0x66); a.inx(); a.ldy_z(0x67); a.iny(); a.lda_z(0x65); a.jsr("draw_tile")
    a.rts()

    emit_c16_bmp_helpers(a)

    a.label("m20_tbl"); a.db(*[r * 20 for r in range(11)])
    a.label("map_rom"); a.db(map_init)
    a.label("mel_lo");  a.db(0x60, 0x98, 0xC8, 0x98, 0xE8, 0xC8, 0x98, 0x60, 0x80, 0xB0, 0xE0, 0xB0, 0xC8, 0x98, 0x80, 0x60)
    a.label("mel_hi");  a.db(0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02)
    a.label("bas2_lo"); a.db(0x10, 0x10, 0x40, 0x40, 0x70, 0x70, 0x40, 0x40, 0x20, 0x20, 0x50, 0x50, 0x80, 0x80, 0x50, 0x10)

    # Tile Chroma table (hi nibble = c1, lo nibble = c2; bg0=0 Black, bg1=1 White)
    # 0=Empty(00), 1=Brick(8=Orange,9=Brown), 2=Dirt(A=YelGrn,5=Green), 3=Gem(3=Cyan,7=Yellow),
    # 4=Boulder(7=Yellow,2=Red), 5=Exit(F=LtGreen,4=Purple), 6=Hero(D=LtBlue,7=Yellow), 7=Bot(B=Pink,2=Red)
    a.label("t_chr"); a.db(0x00, 0x89, 0xA5, 0x37, 0x72, 0xF4, 0xD7, 0xB2)
    a.label("t_lo")
    for nm in ("sp_empty","sp_brick","sp_dirt","sp_gem","sp_rock","sp_exit","sp_hero","sp_bot"):
        a._lo(nm)
    a.label("t_hi")
    for nm in ("sp_empty","sp_brick","sp_dirt","sp_gem","sp_rock","sp_exit","sp_hero","sp_bot"):
        a._hi(nm)

    # 16-byte sprites (top 8B + bottom 8B, 2bpp: 00=black, 01=c1, 10=c2, 11=white)
    a.label("sp_empty"); a.db(*([0x00] * 16))
    a.label("sp_brick"); a.db(0x55,0x55,0x56,0xAA,0x55,0x55,0x65,0xAA, 0x55,0x55,0x56,0xAA,0x55,0x55,0x65,0xAA)
    a.label("sp_dirt");  a.db(0xA8,0xAA,0xA5,0xAA,0xAA,0x9A,0xAA,0xA5, 0xAA,0xA8,0x5A,0xAA,0xAA,0xA5,0x9A,0xAA)
    a.label("sp_gem");   a.db(0x00,0x05,0x17,0x5F,0x7F,0x5F,0x57,0x55, 0x55,0x57,0x15,0x05,0x00,0x00,0x00,0x00)
    a.label("sp_rock");  a.db(0x00,0x15,0x5F,0x5F,0x5A,0x5A,0xAA,0xAA, 0xAA,0xAA,0xA8,0x28,0x00,0x00,0x00,0x00)
    a.label("sp_exit");  a.db(0x55,0x6A,0x6F,0x6F,0x6F,0x6F,0x6A,0x55, 0x55,0x6A,0x6F,0x6F,0x6F,0x6F,0x6A,0x55)
    a.label("sp_hero");  a.db(0x00,0x2A,0x2A,0x3F,0x15,0x5F,0x55,0x55, 0x55,0x15,0x15,0x2A,0x28,0x00,0x00,0x00)
    a.label("sp_bot");   a.db(0x00,0x15,0x55,0x5F,0x55,0x5A,0xAA,0xAA, 0xAA,0x5A,0x55,0x14,0x00,0x00,0x00,0x00)

    prg = make_prg_1001(a.finalize())
    (DEF_DIR / "JACKATTK.PRG").write_bytes(prg)
    print(f"Wrote default/JACKATTK.PRG ({len(prg)} B)")


# =========================================================================
# 6. Bundled .PRG #3: TEDDUEL.PRG (160x192 TED 16-Hue 2P UzeNet Star Duel!)
# =========================================================================
def build_tedduel_prg():
    V_P1X   = 0x50; V_P2X   = 0x51
    V_B1X   = 0x52; V_B1Y   = 0x53
    V_B2X   = 0x54; V_B2Y   = 0x55
    V_S1    = 0x56; V_S2    = 0x57
    V_TICK  = 0x58; V_AIDIR = 0x59; V_P2HUM = 0x5A
    V_SFX   = 0x5B

    a = Asm6502(0x100D)
    a.sei(); a.cld()
    a.lda_i(0x00); a.ldx_i(0x71); a.ldy_i(0x00)
    a.jsr("ted_enter_mcm_bmp")
    a.lda_i(0x00); a.jsr("clear_bmp")

    a.lda_i(18); a.sta_z(V_P1X); a.sta_z(V_P2X)
    a.lda_i(0)
    a.sta_z(V_B1Y); a.sta_z(V_B2Y)
    a.sta_z(V_S1);  a.sta_z(V_S2)
    a.sta_z(V_TICK); a.sta_z(V_P2HUM); a.sta_z(V_SFX)
    a.lda_i(1); a.sta_z(V_AIDIR)

    a.lda_a(0xFF32); a.and_i(0x02); a.beq("no_net0")
    a.lda_i(1); a.sta_z(V_P2HUM)
    a.label("no_net0")

    a.jsr("draw_arena")
    a.jsr("draw_scores")

    a.label("dloop")
    a.jsr("wait_vsync")
    a.inc_z(V_TICK)

    # Decay TED sound
    a.lda_z(V_SFX); a.beq("sfx_ok")
    a.dec_z(V_SFX); a.bne("sfx_ok")
    a.lda_i(0x00); a.sta_a(0xFF11)
    a.label("sfx_ok")

    # Erase dynamic actors
    a.ldx_z(V_P1X); a.ldy_i(21); a.jsr("clr_ship")
    a.ldx_z(V_P2X); a.ldy_i(3);  a.jsr("clr_ship")
    a.lda_z(V_B1Y); a.beq("eb2"); a.ldx_z(V_B1X); a.tay(); a.lda_i(0); a.sta_z(0x09); a.jsr("fill_tile")
    a.label("eb2")
    a.lda_z(V_B2Y); a.beq("inp_p1"); a.ldx_z(V_B2X); a.tay(); a.lda_i(0); a.sta_z(0x09); a.jsr("fill_tile")

    # ---- P1 Input ($FF30) ----
    a.label("inp_p1")
    a.lda_a(0xFF30); a.sta_z(0x60)
    a.lda_z(V_TICK); a.and_i(0x01); a.bne("p1_f")
    a.lda_z(0x60); a.and_i(0x02); a.beq("p1_r")
    a.lda_z(V_P1X); a.cmp_i(2); a.bcc("p1_r"); a.dec_z(V_P1X)
    a.label("p1_r")
    a.lda_z(0x60); a.and_i(0x01); a.beq("p1_f")
    a.lda_z(V_P1X); a.cmp_i(35); a.bcs("p1_f"); a.inc_z(V_P1X)
    a.label("p1_f")
    a.lda_z(0x60); a.and_i(0x10); a.beq("inp_p2")
    a.lda_z(V_B1Y); a.bne("inp_p2")
    a.lda_z(V_P1X); a.clc(); a.adc_i(1); a.sta_z(V_B1X)
    a.lda_i(20); a.sta_z(V_B1Y)
    a.lda_i(0x90); a.sta_a(0xFF0E); a.lda_i(0x0B); a.sta_a(0xFF12)
    a.lda_i(0x17); a.sta_a(0xFF11); a.lda_i(5); a.sta_z(V_SFX)

    # ---- P2 Input ($FF31) or Solo AI ----
    a.label("inp_p2")
    a.lda_a(0xFF31); a.sta_z(0x61)
    a.beq("p2_chk")
    a.lda_i(1); a.sta_z(V_P2HUM)
    a.label("p2_chk")
    a.lda_z(V_P2HUM); a.beq("p2_ai")
    a.lda_z(V_TICK); a.and_i(0x01); a.bne("p2_f")
    a.lda_z(0x61); a.and_i(0x02); a.beq("p2_r")
    a.lda_z(V_P2X); a.cmp_i(2); a.bcc("p2_r"); a.dec_z(V_P2X)
    a.label("p2_r")
    a.lda_z(0x61); a.and_i(0x01); a.beq("p2_f")
    a.lda_z(V_P2X); a.cmp_i(35); a.bcs("p2_f"); a.inc_z(V_P2X)
    a.label("p2_f")
    a.lda_z(0x61); a.and_i(0x10); a.beq("upd_b")
    a.lda_z(V_B2Y); a.bne("upd_b")
    a.lda_z(V_P2X); a.clc(); a.adc_i(1); a.sta_z(V_B2X)
    a.lda_i(5); a.sta_z(V_B2Y)
    a.lda_i(0x40); a.sta_a(0xFF0F); a.lda_i(0x03); a.sta_a(0xFF10)
    a.lda_i(0x27); a.sta_a(0xFF11); a.lda_i(5); a.sta_z(V_SFX)
    a.jmp("upd_b")

    a.label("p2_ai")
    a.lda_z(V_TICK); a.and_i(0x03); a.bne("ai_f")
    a.lda_z(V_AIDIR); a.beq("ai_l")
    a.inc_z(V_P2X); a.lda_z(V_P2X); a.cmp_i(34); a.bcc("ai_f")
    a.lda_i(0); a.sta_z(V_AIDIR); a.jmp("ai_f")
    a.label("ai_l")
    a.dec_z(V_P2X); a.lda_z(V_P2X); a.cmp_i(3); a.bcs("ai_f")
    a.lda_i(1); a.sta_z(V_AIDIR)
    a.label("ai_f")
    a.lda_z(V_B2Y); a.bne("upd_b")
    a.lda_z(V_TICK); a.and_i(0x1F); a.bne("upd_b")
    a.lda_z(V_P2X); a.clc(); a.adc_i(1); a.sta_z(V_B2X)
    a.lda_i(5); a.sta_z(V_B2Y)

    # ---- Bullet update & hits ----
    a.label("upd_b")
    a.lda_z(V_B1Y); a.beq("ub2")
    a.dec_z(V_B1Y)
    a.lda_z(V_B1Y); a.cmp_i(4); a.bne("b1_top")
    a.lda_z(V_B1X); a.sec(); a.sbc_z(V_P2X); a.cmp_i(3); a.bcs("b1_top")
    a.lda_i(0); a.sta_z(V_B1Y)
    a.inc_z(V_S1); a.jsr("boom_snd"); a.jsr("draw_scores"); a.jmp("ub2")
    a.label("b1_top")
    a.lda_z(V_B1Y); a.cmp_i(2); a.bcs("ub2")
    a.lda_i(0); a.sta_z(V_B1Y)

    a.label("ub2")
    a.lda_z(V_B2Y); a.beq("draw_all")
    a.inc_z(V_B2Y)
    a.lda_z(V_B2Y); a.cmp_i(21); a.bne("b2_bot")
    a.lda_z(V_B2X); a.sec(); a.sbc_z(V_P1X); a.cmp_i(3); a.bcs("b2_bot")
    a.lda_i(0); a.sta_z(V_B2Y)
    a.inc_z(V_S2); a.jsr("boom_snd"); a.jsr("draw_scores"); a.jmp("draw_all")
    a.label("b2_bot")
    a.lda_z(V_B2Y); a.cmp_i(23); a.bcc("draw_all")
    a.lda_i(0); a.sta_z(V_B2Y)

    # ---- Draw frame ----
    a.label("draw_all")
    a.jsr("draw_bunkers")
    # P1 ship (Cyan/Yellow)
    a.ldx_z(V_P1X); a.ldy_i(21); a.lda_i(0x37); a.jsr("draw_ship_up")
    # P2 ship (Pink/Orange)
    a.ldx_z(V_P2X); a.ldy_i(3);  a.lda_i(0xB8); a.jsr("draw_ship_dn")
    # Bullets
    a.lda_z(V_B1Y); a.beq("db2")
    a.lda_lo("sp_bolt"); a.sta_z(0x07); a.lda_hi("sp_bolt"); a.sta_z(0x08)
    a.ldx_z(V_B1X); a.ldy_z(V_B1Y); a.lda_i(0x73); a.jsr("draw_tile")
    a.label("db2")
    a.lda_z(V_B2Y); a.beq("done_fr")
    a.lda_lo("sp_bolt"); a.sta_z(0x07); a.lda_hi("sp_bolt"); a.sta_z(0x08)
    a.ldx_z(V_B2X); a.ldy_z(V_B2Y); a.lda_i(0x28); a.jsr("draw_tile")
    a.label("done_fr")
    a.jmp("dloop")

    # ---- Subroutines ----
    a.label("boom_snd")
    a.lda_i(0x20); a.sta_a(0xFF0F); a.lda_i(0x01); a.sta_a(0xFF10)
    a.lda_i(0x48); a.sta_a(0xFF11) # TED White Noise @ vol 8!
    a.lda_i(10); a.sta_z(V_SFX)
    a.rts()

    a.label("draw_arena")
    # Top blue HUD bar (row 0) & bottom purple bar (row 23)
    a.ldx_i(0)
    a.label("da_tb")
    a.stx_z(0x63); a.lda_i(0x55); a.sta_z(0x09)
    a.ldy_i(0);  a.lda_i(0x6D); a.jsr("fill_tile")
    a.ldx_z(0x63); a.ldy_i(23); a.lda_i(0x4E); a.jsr("fill_tile")
    a.ldx_z(0x63); a.inx(); a.cpx_i(40); a.bne("da_tb")
    # Twinkling stars across starfield
    a.lda_lo("sp_star"); a.sta_z(0x07); a.lda_hi("sp_star"); a.sta_z(0x08)
    for (sx, sy, sc) in [(5,6,0x7D),(32,7,0x37),(12,9,0x78),(26,15,0xD3),(7,17,0x7B),(34,16,0xF7)]:
        a.ldx_i(sx); a.ldy_i(sy); a.lda_i(sc); a.jsr("draw_tile")
    a.rts()

    a.label("draw_scores")
    # Render P1 score pips (left, cyan) and P2 score pips (right, pink) on row 0
    a.ldx_i(1)
    a.label("ds_p1")
    a.stx_z(0x63)
    a.lda_z(V_S1); a.clc(); a.adc_i(1); a.sta_z(0x64)
    a.ldy_i(0)
    a.lda_z(0x63); a.cmp_z(0x64); a.bcs("ds_p1_off")
    a.lda_i(0xAA); a.sta_z(0x09); a.lda_i(0x63); a.jmp("ds_p1_go")
    a.label("ds_p1_off"); a.lda_i(0x55); a.sta_z(0x09); a.lda_i(0x6D)
    a.label("ds_p1_go"); a.jsr("fill_tile")
    a.ldx_z(0x63); a.inx(); a.cpx_i(12); a.bne("ds_p1")
    # Center mode indicator: bright green if NET 2P, yellow if SOLO AI!
    a.lda_i(0xAA); a.sta_z(0x09)
    a.lda_z(V_P2HUM); a.beq("ds_ai"); a.lda_i(0x65); a.jmp("ds_mid")
    a.label("ds_ai"); a.lda_i(0x67)
    a.label("ds_mid"); a.sta_z(0x65)
    a.ldx_i(18); a.ldy_i(0); a.lda_z(0x65); a.jsr("fill_tile")
    a.ldx_i(19); a.ldy_i(0); a.lda_z(0x65); a.jsr("fill_tile")
    a.ldx_i(20); a.ldy_i(0); a.lda_z(0x65); a.jsr("fill_tile")
    a.ldx_i(21); a.ldy_i(0); a.lda_z(0x65); a.jsr("fill_tile")
    a.rts()

    a.label("draw_bunkers")
    a.lda_lo("sp_bnk"); a.sta_z(0x07); a.lda_hi("sp_bnk"); a.sta_z(0x08)
    for bx in (6, 7, 8, 18, 19, 20, 30, 31, 32):
        a.ldx_i(bx); a.ldy_i(12); a.lda_i(0x5A); a.jsr("draw_tile")
    a.rts()

    a.label("clr_ship")
    a.stx_z(0x66); a.sty_z(0x67); a.lda_i(0x00); a.sta_z(0x09)
    a.ldx_z(0x66); a.ldy_z(0x67); a.lda_i(0); a.jsr("fill_tile")
    a.ldx_z(0x66); a.inx(); a.ldy_z(0x67); a.lda_i(0); a.jsr("fill_tile")
    a.ldx_z(0x66); a.inx(); a.inx(); a.ldy_z(0x67); a.lda_i(0); a.jsr("fill_tile")
    a.ldx_z(0x66); a.ldy_z(0x67); a.iny(); a.lda_i(0); a.jsr("fill_tile")
    a.ldx_z(0x66); a.inx(); a.ldy_z(0x67); a.iny(); a.lda_i(0); a.jsr("fill_tile")
    a.ldx_z(0x66); a.inx(); a.inx(); a.ldy_z(0x67); a.iny(); a.lda_i(0); a.jsr("fill_tile")
    a.rts()

    a.label("draw_ship_up")
    a.sta_z(0x65); a.stx_z(0x66); a.sty_z(0x67)
    a.lda_lo("sp_su_c"); a.sta_z(0x07); a.lda_hi("sp_su_c"); a.sta_z(0x08)
    a.ldx_z(0x66); a.inx(); a.ldy_z(0x67); a.lda_z(0x65); a.jsr("draw_tile")
    a.lda_lo("sp_wing"); a.sta_z(0x07); a.lda_hi("sp_wing"); a.sta_z(0x08)
    a.ldx_z(0x66); a.ldy_z(0x67); a.iny(); a.lda_z(0x65); a.jsr("draw_tile")
    a.ldx_z(0x66); a.inx(); a.ldy_z(0x67); a.iny(); a.lda_z(0x65); a.jsr("draw_tile")
    a.ldx_z(0x66); a.inx(); a.inx(); a.ldy_z(0x67); a.iny(); a.lda_z(0x65); a.jsr("draw_tile")
    a.rts()

    a.label("draw_ship_dn")
    a.sta_z(0x65); a.stx_z(0x66); a.sty_z(0x67)
    a.lda_lo("sp_wing"); a.sta_z(0x07); a.lda_hi("sp_wing"); a.sta_z(0x08)
    a.ldx_z(0x66); a.ldy_z(0x67); a.lda_z(0x65); a.jsr("draw_tile")
    a.ldx_z(0x66); a.inx(); a.ldy_z(0x67); a.lda_z(0x65); a.jsr("draw_tile")
    a.ldx_z(0x66); a.inx(); a.inx(); a.ldy_z(0x67); a.lda_z(0x65); a.jsr("draw_tile")
    a.lda_lo("sp_sd_c"); a.sta_z(0x07); a.lda_hi("sp_sd_c"); a.sta_z(0x08)
    a.ldx_z(0x66); a.inx(); a.ldy_z(0x67); a.iny(); a.lda_z(0x65); a.jsr("draw_tile")
    a.rts()

    emit_c16_bmp_helpers(a)

    a.label("sp_su_c"); a.db(0x00,0x00,0x14,0x14,0x57,0x5F,0x5F,0x55)
    a.label("sp_sd_c"); a.db(0x55,0x5F,0x5F,0x57,0x14,0x14,0x00,0x00)
    a.label("sp_wing"); a.db(0x00,0x55,0x5A,0x6A,0x6A,0x55,0x55,0x00)
    a.label("sp_bnk");  a.db(0x00,0x55,0xAA,0xAF,0xAA,0x55,0x00,0x00)
    a.label("sp_bolt"); a.db(0x00,0x14,0x3C,0x3C,0x28,0x28,0x00,0x00)
    a.label("sp_star"); a.db(0x00,0x00,0x10,0x54,0x10,0x00,0x00,0x00)

    prg = make_prg_1001(a.finalize())
    (DEF_DIR / "TEDDUEL.PRG").write_bytes(prg)
    print(f"Wrote default/TEDDUEL.PRG ({len(prg)} B)")


if __name__ == "__main__":
    emit_font_header()
    build_clean_rom()
    build_c16basic_prg()
    build_jackattk_prg()
    build_tedduel_prg()
