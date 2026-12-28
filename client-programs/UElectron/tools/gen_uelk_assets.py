#!/usr/bin/env python3
"""
UElectron Asset Generator:
  1. Clean-Room Open Acorn Electron MOS 1.00 + Interactive Mode-2 BASIC ROM ($F000-$FFFF, 4 KiB)
  2. Three authentic Acorn Electron (1983) 6502 MODE-2 (160x192, 8-color) games:
       - default/CHUCKIE.ELK : Chuckie Elk (girders, ladders, golden eggs & patrolling hens)
       - default/HOPPER.ELK  : Elk Hopper  (Acornsoft-style Frogger: traffic lanes + river logs)
       - default/ZALAGA.ELK  : Zalaga Elk  (Galaga-style multi-color alien fleet + 2P co-op/netplay)
  3. Embeds Open MOS + all 3 compact games into elk_os_gen.h so UElectron plays immediately
     with zero SD card required!
"""
import os
import struct

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT_DIR, "default")
os.makedirs(OUT_DIR, exist_ok=True)


# =============================================================================
# Compact MOS 6502 Two-Pass Assembler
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
        assert name not in self.labels, f"Duplicate label {name}"
        self.labels[name] = self.pc

    def org_pad(self, target_pc, fill=0x00):
        assert target_pc >= self.pc, f"org_pad backwards: {hex(target_pc)} < {hex(self.pc)}"
        self.buf.extend([fill] * (target_pc - self.pc))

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

    # Implied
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

    # Branches
    def bpl(self, t): self._rel(0x10, t)
    def bmi(self, t): self._rel(0x30, t)
    def bcc(self, t): self._rel(0x90, t)
    def bcs(self, t): self._rel(0xB0, t)
    def bne(self, t): self._rel(0xD0, t)
    def beq(self, t): self._rel(0xF0, t)

    # Jumps / Calls
    def jmp(self, t, off=0): self._abs(0x4C, t, off)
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
    def ldy_imm(self, v): self._imm(0xA0, v)
    def ldy_zp(self, a): self._zp(0xA4, a)
    def ldy_abs(self, a, off=0): self._abs(0xAC, a, off)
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
    def eor_imm(self, v): self._imm(0x49, v)
    def eor_zp(self, a): self._zp(0x45, a)
    def cmp_imm(self, v): self._imm(0xC9, v)
    def cmp_zp(self, a): self._zp(0xC5, a)
    def cmp_abs(self, a, off=0): self._abs(0xCD, a, off)
    def cmp_abx(self, a, off=0): self._abs(0xDD, a, off)
    def cpx_imm(self, v): self._imm(0xE0, v)
    def cpx_zp(self, a): self._zp(0xE4, a)
    def cpy_imm(self, v): self._imm(0xC0, v)
    def inc_zp(self, a): self._zp(0xE6, a)
    def inc_abs(self, a, off=0): self._abs(0xEE, a, off)
    def inc_abx(self, a, off=0): self._abs(0xFE, a, off)
    def dec_zp(self, a): self._zp(0xC6, a)
    def dec_abs(self, a, off=0): self._abs(0xCE, a, off)
    def dec_abx(self, a, off=0): self._abs(0xDE, a, off)
    def asl_zp(self, a): self._zp(0x06, a)
    def lsr_zp(self, a): self._zp(0x46, a)
    def rol_zp(self, a): self._zp(0x26, a)
    def bit_abs(self, a): self._abs(0x2C, a)

    def link(self, size=None, fill=0x00):
        out = bytearray(self.buf)
        for off, kind, lbl, add in self.fixups:
            assert lbl in self.labels, f"Unresolved label: {lbl}"
            t = (self.labels[lbl] + add) & 0xFFFF
            if kind == "abs16":
                out[off] = t & 0xFF
                out[off + 1] = (t >> 8) & 0xFF
            elif kind == "lo":
                out[off] = t & 0xFF
            elif kind == "hi":
                out[off] = (t >> 8) & 0xFF
            elif kind == "rel8":
                cur_next = self.org + off + 1
                d = t - cur_next
                assert -128 <= d <= 127, f"Branch out of range for {lbl}: {d}"
                out[off] = d & 0xFF
        if size is not None:
            assert len(out) <= size, f"Image {len(out)} exceeds size {size}"
            out.extend([fill] * (size - len(out)))
        return bytes(out)


# =============================================================================
# Mode 2 (160x192, 8-color) 8x8 Multi-Color Tile Compiler (32 bytes / tile!)
# Acorn Mode 2 byte encoding:
#   left pixel  p0 (0..7): bit7=p0.3, bit5=p0.2, bit3=p0.1, bit1=p0.0
#   right pixel p1 (0..7): bit6=p1.3, bit4=p1.2, bit2=p1.1, bit0=p1.0
# Tile layout in VRAM: 4 columns (2 px wide) x 8 consecutive scanlines = 32 bytes!
# =============================================================================
COL_MAP = {".": 0, "R": 1, "G": 2, "Y": 3, "B": 4, "M": 5, "C": 6, "W": 7}


def m2_byte(p0, p1):
    b = 0
    if p0 & 8: b |= 0x80
    if p0 & 4: b |= 0x20
    if p0 & 2: b |= 0x08
    if p0 & 1: b |= 0x02
    if p1 & 8: b |= 0x40
    if p1 & 4: b |= 0x10
    if p1 & 2: b |= 0x04
    if p1 & 1: b |= 0x01
    return b


def compile_m2_tile(rows8):
    assert len(rows8) == 8
    out = bytearray(32)
    for col in range(4):
        for y in range(8):
            r = rows8[y]
            p0 = COL_MAP[r[col * 2]]
            p1 = COL_MAP[r[col * 2 + 1]]
            out[col * 8 + y] = m2_byte(p0, p1)
    return bytes(out)


# Crisp 4x6 Font (38 glyphs: space, 0-9, A-Z, ':') — renders 2 cells (4 px) wide in Mode 2!
FONT4X6 = {
    " ": (0x0, 0x0, 0x0, 0x0, 0x0, 0x0),
    "0": (0x6, 0x9, 0x9, 0x9, 0x9, 0x6),
    "1": (0x2, 0x6, 0x2, 0x2, 0x2, 0x7),
    "2": (0x6, 0x9, 0x2, 0x4, 0x8, 0xF),
    "3": (0xE, 0x1, 0x6, 0x1, 0x1, 0xE),
    "4": (0x9, 0x9, 0xF, 0x1, 0x1, 0x1),
    "5": (0xF, 0x8, 0xE, 0x1, 0x1, 0xE),
    "6": (0x6, 0x8, 0xE, 0x9, 0x9, 0x6),
    "7": (0xF, 0x1, 0x2, 0x4, 0x4, 0x4),
    "8": (0x6, 0x9, 0x6, 0x9, 0x9, 0x6),
    "9": (0x6, 0x9, 0x7, 0x1, 0x1, 0x6),
    "A": (0x6, 0x9, 0x9, 0xF, 0x9, 0x9),
    "B": (0xE, 0x9, 0xE, 0x9, 0x9, 0xE),
    "C": (0x7, 0x8, 0x8, 0x8, 0x8, 0x7),
    "D": (0xE, 0x9, 0x9, 0x9, 0x9, 0xE),
    "E": (0xF, 0x8, 0xE, 0x8, 0x8, 0xF),
    "F": (0xF, 0x8, 0xE, 0x8, 0x8, 0x8),
    "G": (0x7, 0x8, 0xB, 0x9, 0x9, 0x7),
    "H": (0x9, 0x9, 0xF, 0x9, 0x9, 0x9),
    "I": (0x7, 0x2, 0x2, 0x2, 0x2, 0x7),
    "J": (0x3, 0x1, 0x1, 0x9, 0x9, 0x6),
    "K": (0x9, 0xA, 0xC, 0xA, 0x9, 0x9),
    "L": (0x8, 0x8, 0x8, 0x8, 0x8, 0xF),
    "M": (0x9, 0xF, 0xF, 0x9, 0x9, 0x9),
    "N": (0x9, 0xD, 0xF, 0xB, 0x9, 0x9),
    "O": (0x6, 0x9, 0x9, 0x9, 0x9, 0x6),
    "P": (0xE, 0x9, 0xE, 0x8, 0x8, 0x8),
    "Q": (0x6, 0x9, 0x9, 0xB, 0xA, 0x5),
    "R": (0xE, 0x9, 0xE, 0xA, 0x9, 0x9),
    "S": (0x7, 0x8, 0x6, 0x1, 0x1, 0xE),
    "T": (0xE, 0x4, 0x4, 0x4, 0x4, 0x4),
    "U": (0x9, 0x9, 0x9, 0x9, 0x9, 0x6),
    "V": (0x9, 0x9, 0x9, 0x9, 0x6, 0x6),
    "W": (0x9, 0x9, 0x9, 0xF, 0xF, 0x9),
    "X": (0x9, 0x9, 0x6, 0x6, 0x9, 0x9),
    "Y": (0x9, 0x9, 0x6, 0x2, 0x2, 0x2),
    "Z": (0xF, 0x1, 0x2, 0x4, 0x8, 0xF),
    ":": (0x0, 0x4, 0x0, 0x0, 0x4, 0x0),
    ">": (0x8, 0x4, 0x2, 0x4, 0x8, 0x0),
    "-": (0x0, 0x0, 0xE, 0x0, 0x0, 0x0),
    ".": (0x0, 0x0, 0x0, 0x0, 0x4, 0x0),
    ",": (0x0, 0x0, 0x0, 0x0, 0x4, 0x8),
}
FONT_KEYS = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:>-.,"


def enc_str(s):
    return [FONT_KEYS.index(c) for c in s] + [0xFF]


def emit_m2_runtime(a, zp_base=0x00):
    """Emit reusable 6502 Acorn Electron MODE 2 tile/text/VSync/RNG helpers."""
    ZP_DST_L = zp_base + 0
    ZP_DST_H = zp_base + 1
    ZP_SRC_L = zp_base + 2
    ZP_SRC_H = zp_base + 3
    ZP_TMP0  = zp_base + 4
    ZP_TMP1  = zp_base + 5
    ZP_COL   = zp_base + 6
    ZP_RNG   = zp_base + 7

    # ---- wait_vsync: wait for Acorn Electron ULA $FE00 bit 2 (50 Hz Display End) & clear via $FE05 ----
    a.label("wait_vsync")
    a.lda_abs(0xFE00)
    a.and_imm(0x04)
    a.beq("wait_vsync")
    a.lda_imm(0x1A)  # bit 4 = clear Display End IRQ, low nibble = ROM bank 10
    a.sta_abs(0xFE05)
    a.rts()

    # ---- clear_m2: clear 160x192 MODE 2 ($3000..$6BFF = 15,360 B = 60 pages) to A ----
    a.label("clear_m2")
    a.sta_zp(ZP_TMP0)
    a.lda_imm(0x00); a.sta_zp(ZP_DST_L)
    a.lda_imm(0x30); a.sta_zp(ZP_DST_H)
    a.ldx_imm(60)
    a.label("cm2_pg")
    a.ldy_imm(0)
    a.lda_zp(ZP_TMP0)
    a.label("cm2_b")
    a.sta_indy(ZP_DST_L)
    a.iny()
    a.bne("cm2_b")
    a.inc_zp(ZP_DST_H)
    a.dex()
    a.bne("cm2_pg")
    a.rts()

    # ---- rand8: 8-bit Galois LFSR -> A ----
    a.label("rand8")
    a.lda_zp(ZP_RNG)
    a.bne("r8_ok")
    a.lda_imm(0xA5)
    a.label("r8_ok")
    a.asl_a()
    a.bcc("r8_nx")
    a.eor_imm(0x1D)
    a.label("r8_nx")
    a.sta_zp(ZP_RNG)
    a.rts()

    # ---- draw_tile: X = tx (0..19), Y = ty (0..23), A = tile_idx -> blits 32-byte 8x8 Mode 2 tile! ----
    a.label("draw_tile")
    # Compute tile source address: tile_tbl + A * 32
    a.sta_zp(ZP_SRC_L)
    a.lda_imm(0); a.sta_zp(ZP_SRC_H)
    for _ in range(5):
        a.asl_zp(ZP_SRC_L); a.rol_zp(ZP_SRC_H)
    a.clc()
    a.lda_zp(ZP_SRC_L); a.adc_imm(("lo", "tile_tbl")); a.sta_zp(ZP_SRC_L)
    a.lda_zp(ZP_SRC_H); a.adc_imm(("hi", "tile_tbl")); a.sta_zp(ZP_SRC_H)
    # Compute VRAM destination: row_lo[Y], row_hi[Y] + tx * 32
    a.lda_aby("row_lo"); a.sta_zp(ZP_DST_L)
    a.lda_aby("row_hi"); a.sta_zp(ZP_DST_H)
    a.txa()
    a.sta_zp(ZP_TMP0)
    a.lda_imm(0); a.sta_zp(ZP_TMP1)
    for _ in range(5):
        a.asl_zp(ZP_TMP0); a.rol_zp(ZP_TMP1)
    a.clc()
    a.lda_zp(ZP_DST_L); a.adc_zp(ZP_TMP0); a.sta_zp(ZP_DST_L)
    a.lda_zp(ZP_DST_H); a.adc_zp(ZP_TMP1); a.sta_zp(ZP_DST_H)
    # Fast 32-byte copy
    a.ldy_imm(31)
    a.label("dt_lp")
    a.lda_indy(ZP_SRC_L)
    a.sta_indy(ZP_DST_L)
    a.dey()
    a.bpl("dt_lp")
    a.rts()

    # ---- draw_char4: A = glyph idx, X = half-col (0..39, each 4 px wide = 16 B!), Y = row (0..23), ZP_COL = fg (1..7) ----
    a.label("draw_char4")
    a.sta_zp(ZP_TMP0)
    # Compute VRAM dst = row[Y] + X * 16
    a.lda_aby("row_lo"); a.sta_zp(ZP_DST_L)
    a.lda_aby("row_hi"); a.sta_zp(ZP_DST_H)
    a.txa()
    a.sta_zp(ZP_TMP1)
    a.lda_imm(0); a.sta_zp(ZP_SRC_H)
    for _ in range(4):
        a.asl_zp(ZP_TMP1); a.rol_zp(ZP_SRC_H)
    a.clc()
    a.lda_zp(ZP_DST_L); a.adc_zp(ZP_TMP1); a.sta_zp(ZP_DST_L)
    a.lda_zp(ZP_DST_H); a.adc_zp(ZP_SRC_H); a.sta_zp(ZP_DST_H)
    # Font source = font4x6_tbl + glyph * 6
    a.lda_zp(ZP_TMP0)
    a.asl_a(); a.sta_zp(ZP_TMP1)       # 2g
    a.asl_a()                          # 4g
    a.clc(); a.adc_zp(ZP_TMP1)         # 6g (fits <256 for 42 glyphs -> 252!)
    a.clc(); a.adc_imm(("lo", "font4x6_tbl")); a.sta_zp(ZP_SRC_L)
    a.lda_imm(0); a.adc_imm(("hi", "font4x6_tbl")); a.sta_zp(ZP_SRC_H)
    # Render 6 rows into 2 Mode-2 columns (col0 @ offset 0..5, col1 @ offset 8..13)
    a.ldy_imm(0)
    a.label("dc4_lp")
    a.lda_indy(ZP_SRC_L)
    a.sta_zp(ZP_TMP0)
    # Left 2 pixels (bits 3,2)
    a.ldx_imm(0)
    a.lda_zp(ZP_TMP0); a.and_imm(0x08); a.beq("dc4_p0z")
    a.ldx_zp(ZP_COL); a.lda_abx("m2_left_lut"); a.tax()
    a.label("dc4_p0z")
    a.lda_zp(ZP_TMP0); a.and_imm(0x04); a.beq("dc4_p1z")
    a.txa(); a.ldx_zp(ZP_COL); a.ora_abs("m2_right_lut"); a.tax() # wait: use zp/abx!
    a.label("dc4_p1z")
    a.txa(); a.sta_indy(ZP_DST_L)
    # Right 2 pixels (bits 1,0) -> offset +8
    a.ldx_imm(0)
    a.lda_zp(ZP_TMP0); a.and_imm(0x02); a.beq("dc4_p2z")
    a.ldx_zp(ZP_COL); a.lda_abx("m2_left_lut"); a.tax()
    a.label("dc4_p2z")
    a.lda_zp(ZP_TMP0); a.and_imm(0x01); a.beq("dc4_p3z")
    a.txa(); a.sta_zp(ZP_TMP1); a.ldx_zp(ZP_COL); a.lda_abx("m2_right_lut"); a.ora_zp(ZP_TMP1); a.tax()
    a.label("dc4_p3z")
    a.tya(); a.clc(); a.adc_imm(8); a.tay()
    a.txa(); a.sta_indy(ZP_DST_L)
    a.tya(); a.sec(); a.sbc_imm(8); a.tay()
    a.iny()
    a.cpy_imm(6)
    a.bne("dc4_lp")
    a.rts()

    # ---- draw_str4: ZP_SRC = encoded string ($FF term), X = half-col, Y = row, ZP_COL = fg ----
    # Uses $00FE/$00FF as string ptr so draw_char4 can freely use ZP_SRC!
    STR_L = 0xFC
    STR_H = 0xFD
    STR_X = 0xFE
    STR_Y = 0xFF
    a.label("draw_str4")
    a.stx_zp(STR_X); a.sty_zp(STR_Y)
    a.label("ds4_lp")
    a.ldy_imm(0)
    a.lda_indy(STR_L)
    a.cmp_imm(0xFF)
    a.beq("ds4_done")
    a.ldx_zp(STR_X); a.ldy_zp(STR_Y)
    a.jsr("draw_char4")
    a.inc_zp(STR_X)
    a.inc_zp(STR_L); a.bne("ds4_lp")
    a.inc_zp(STR_H); a.jmp("ds4_lp")
    a.label("ds4_done")
    a.rts()

    # ---- draw_num2: A = 0..99, X = half-col, Y = row, ZP_COL = fg ----
    a.label("draw_num2")
    a.stx_zp(STR_X); a.sty_zp(STR_Y)
    a.ldx_imm(0)
    a.label("dn2_div")
    a.cmp_imm(10)
    a.bcc("dn2_out")
    a.sec(); a.sbc_imm(10)
    a.inx()
    a.jmp("dn2_div")
    a.label("dn2_out")
    a.pha()
    a.txa(); a.clc(); a.adc_imm(1)  # '0' is glyph 1
    a.ldx_zp(STR_X); a.ldy_zp(STR_Y)
    a.jsr("draw_char4")
    a.pla(); a.clc(); a.adc_imm(1)
    a.inc_zp(STR_X)
    a.ldx_zp(STR_X); a.ldy_zp(STR_Y)
    a.jsr("draw_char4")
    a.rts()

    # Lookup tables
    a.label("row_lo")
    for r in range(24):
        a.db((0x3000 + r * 640) & 0xFF)
    a.label("row_hi")
    for r in range(24):
        a.db(((0x3000 + r * 640) >> 8) & 0xFF)

    a.label("m2_left_lut")
    for c in range(8):
        a.db(m2_byte(c, 0))
    a.label("m2_right_lut")
    for c in range(8):
        a.db(m2_byte(0, c))

    a.label("font4x6_tbl")
    for ch in FONT_KEYS:
        a.db(*FONT4X6[ch])


def fix_draw_char4_bug(a):
    """Helper note: we'll emit clean draw_char4 directly without the m2_right_lut abs mistake."""
    pass


def emit_m2_runtime_clean(a, zp_base=0x00):
    """Clean, bug-free 6502 Acorn Electron MODE 2 tile/text/VSync/RNG runtime."""
    ZP_DST_L = zp_base + 0
    ZP_DST_H = zp_base + 1
    ZP_SRC_L = zp_base + 2
    ZP_SRC_H = zp_base + 3
    ZP_TMP0  = zp_base + 4
    ZP_TMP1  = zp_base + 5
    ZP_COL   = zp_base + 6
    ZP_RNG   = zp_base + 7
    STR_L = 0xFC
    STR_H = 0xFD
    STR_X = 0xFE
    STR_Y = 0xFF

    # wait_vsync
    a.label("wait_vsync")
    a.lda_abs(0xFE00)
    a.and_imm(0x04)
    a.beq("wait_vsync")
    a.lda_imm(0x1A)
    a.sta_abs(0xFE05)
    a.rts()

    # clear_m2 (A = fill byte)
    a.label("clear_m2")
    a.sta_zp(ZP_TMP0)
    a.lda_imm(0x00); a.sta_zp(ZP_DST_L)
    a.lda_imm(0x30); a.sta_zp(ZP_DST_H)
    a.ldx_imm(60)
    a.label("cm2_pg")
    a.ldy_imm(0)
    a.lda_zp(ZP_TMP0)
    a.label("cm2_b")
    a.sta_indy(ZP_DST_L)
    a.iny()
    a.bne("cm2_b")
    a.inc_zp(ZP_DST_H)
    a.dex()
    a.bne("cm2_pg")
    a.rts()

    # rand8 -> A
    a.label("rand8")
    a.lda_zp(ZP_RNG)
    a.bne("r8_ok")
    a.lda_imm(0xA5)
    a.label("r8_ok")
    a.asl_a()
    a.bcc("r8_nx")
    a.eor_imm(0x1D)
    a.label("r8_nx")
    a.sta_zp(ZP_RNG)
    a.rts()

    # draw_tile: A = tile_idx, X = tx (0..19), Y = ty (0..23)
    a.label("draw_tile")
    a.sta_zp(ZP_SRC_L)
    a.lda_imm(0); a.sta_zp(ZP_SRC_H)
    for _ in range(5):
        a.asl_zp(ZP_SRC_L); a.rol_zp(ZP_SRC_H)
    a.clc()
    a.lda_zp(ZP_SRC_L); a.adc_imm(("lo", "tile_tbl")); a.sta_zp(ZP_SRC_L)
    a.lda_zp(ZP_SRC_H); a.adc_imm(("hi", "tile_tbl")); a.sta_zp(ZP_SRC_H)
    a.lda_aby("row_lo"); a.sta_zp(ZP_DST_L)
    a.lda_aby("row_hi"); a.sta_zp(ZP_DST_H)
    a.txa(); a.sta_zp(ZP_TMP0)
    a.lda_imm(0); a.sta_zp(ZP_TMP1)
    for _ in range(5):
        a.asl_zp(ZP_TMP0); a.rol_zp(ZP_TMP1)
    a.clc()
    a.lda_zp(ZP_DST_L); a.adc_zp(ZP_TMP0); a.sta_zp(ZP_DST_L)
    a.lda_zp(ZP_DST_H); a.adc_zp(ZP_TMP1); a.sta_zp(ZP_DST_H)
    a.ldy_imm(31)
    a.label("dt_lp")
    a.lda_indy(ZP_SRC_L)
    a.sta_indy(ZP_DST_L)
    a.dey()
    a.bpl("dt_lp")
    a.rts()

    # draw_char4: A = glyph idx, X = half-col (0..39), Y = row (0..23), ZP_COL = fg (1..7)
    a.label("draw_char4")
    a.sta_zp(ZP_TMP0)
    a.lda_aby("row_lo"); a.sta_zp(ZP_DST_L)
    a.lda_aby("row_hi"); a.sta_zp(ZP_DST_H)
    a.txa(); a.sta_zp(ZP_TMP1)
    a.lda_imm(0); a.sta_zp(ZP_SRC_H)
    for _ in range(4):
        a.asl_zp(ZP_TMP1); a.rol_zp(ZP_SRC_H)
    a.clc()
    a.lda_zp(ZP_DST_L); a.adc_zp(ZP_TMP1); a.sta_zp(ZP_DST_L)
    a.lda_zp(ZP_DST_H); a.adc_zp(ZP_SRC_H); a.sta_zp(ZP_DST_H)
    a.lda_zp(ZP_TMP0)
    a.asl_a(); a.sta_zp(ZP_TMP1)
    a.asl_a()
    a.clc(); a.adc_zp(ZP_TMP1)
    a.clc(); a.adc_imm(("lo", "font4x6_tbl")); a.sta_zp(ZP_SRC_L)
    a.lda_imm(0); a.adc_imm(("hi", "font4x6_tbl")); a.sta_zp(ZP_SRC_H)
    a.ldy_imm(0)
    a.label("dc4_lp")
    a.lda_indy(ZP_SRC_L)
    a.sta_zp(ZP_TMP0)
    # Left 2 pixels (bits 3,2)
    a.lda_imm(0); a.sta_zp(ZP_TMP1)
    a.lda_zp(ZP_TMP0); a.and_imm(0x08); a.beq("dc4_p0z")
    a.ldx_zp(ZP_COL); a.lda_abx("m2_left_lut"); a.sta_zp(ZP_TMP1)
    a.label("dc4_p0z")
    a.lda_zp(ZP_TMP0); a.and_imm(0x04); a.beq("dc4_p1z")
    a.ldx_zp(ZP_COL); a.lda_abx("m2_right_lut"); a.ora_zp(ZP_TMP1); a.sta_zp(ZP_TMP1)
    a.label("dc4_p1z")
    a.lda_zp(ZP_TMP1); a.sta_indy(ZP_DST_L)
    # Right 2 pixels (bits 1,0) -> offset +8
    a.lda_imm(0); a.sta_zp(ZP_TMP1)
    a.lda_zp(ZP_TMP0); a.and_imm(0x02); a.beq("dc4_p2z")
    a.ldx_zp(ZP_COL); a.lda_abx("m2_left_lut"); a.sta_zp(ZP_TMP1)
    a.label("dc4_p2z")
    a.lda_zp(ZP_TMP0); a.and_imm(0x01); a.beq("dc4_p3z")
    a.ldx_zp(ZP_COL); a.lda_abx("m2_right_lut"); a.ora_zp(ZP_TMP1); a.sta_zp(ZP_TMP1)
    a.label("dc4_p3z")
    a.tya(); a.clc(); a.adc_imm(8); a.tay()
    a.lda_zp(ZP_TMP1); a.sta_indy(ZP_DST_L)
    a.tya(); a.sec(); a.sbc_imm(8); a.tay()
    a.iny()
    a.cpy_imm(6)
    a.bne("dc4_lp")
    a.rts()

    # draw_str4: STR_L/H = str ptr, X = half-col, Y = row, ZP_COL = fg
    a.label("draw_str4")
    a.stx_zp(STR_X); a.sty_zp(STR_Y)
    a.label("ds4_lp")
    a.ldy_imm(0)
    a.lda_indy(STR_L)
    a.cmp_imm(0xFF)
    a.beq("ds4_done")
    a.ldx_zp(STR_X); a.ldy_zp(STR_Y)
    a.jsr("draw_char4")
    a.inc_zp(STR_X)
    a.inc_zp(STR_L); a.bne("ds4_lp")
    a.inc_zp(STR_H); a.jmp("ds4_lp")
    a.label("ds4_done")
    a.rts()

    # draw_num2: A = 0..99, X = half-col, Y = row, ZP_COL = fg
    a.label("draw_num2")
    a.stx_zp(STR_X); a.sty_zp(STR_Y)
    a.ldx_imm(0)
    a.label("dn2_div")
    a.cmp_imm(10)
    a.bcc("dn2_out")
    a.sec(); a.sbc_imm(10)
    a.inx()
    a.jmp("dn2_div")
    a.label("dn2_out")
    a.pha()
    a.txa(); a.clc(); a.adc_imm(1)
    a.ldx_zp(STR_X); a.ldy_zp(STR_Y)
    a.jsr("draw_char4")
    a.pla(); a.clc(); a.adc_imm(1)
    a.inc_zp(STR_X)
    a.ldx_zp(STR_X); a.ldy_zp(STR_Y)
    a.jsr("draw_char4")
    a.rts()

    a.label("row_lo")
    for r in range(24):
        a.db((0x3000 + r * 640) & 0xFF)
    a.label("row_hi")
    for r in range(24):
        a.db(((0x3000 + r * 640) >> 8) & 0xFF)
    a.label("m2_left_lut")
    for c in range(8):
        a.db(m2_byte(c, 0))
    a.label("m2_right_lut")
    for c in range(8):
        a.db(m2_byte(0, c))
    a.label("font4x6_tbl")
    for ch in FONT_KEYS:
        a.db(*FONT4X6[ch])


# =============================================================================
# 1. Clean-Room Open Acorn Electron MOS 1.00 + Interactive BASIC ($F000-$FFFF)
# =============================================================================
def build_open_elk_mos():
    a = Asm6502(org=0xF000)
    ZP_COL = 0x06
    STR_L, STR_H = 0xFC, 0xFD
    V_CX, V_CY, V_SFX = 0x20, 0x21, 0x22
    V_CUR_COL = 0x23

    a.label("mos_reset")
    a.sei(); a.cld()
    a.ldx_imm(0xFF); a.txs()
    # Set Acorn Electron MODE 2 (bits 5..3 = 2 -> $10), Screen Start $3000
    a.lda_imm(0x10); a.sta_abs(0xFE07)
    a.lda_imm(0x00); a.sta_abs(0xFE02)
    a.lda_imm(0x18); a.sta_abs(0xFE03)
    a.lda_imm(0x04); a.sta_abs(0xFE00)  # Enable 50 Hz Display End IRQ
    # Clear screen to deep black
    a.lda_imm(0x00); a.jsr("clear_m2")

    # Iconic Acorn Electron 1983 Power-On Banner + Rainbow Bar!
    a.lda_imm(7); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_hdr1")); a.sta_zp(STR_L)
    a.lda_imm(("hi", "s_hdr1")); a.sta_zp(STR_H)
    a.ldx_imm(1); a.ldy_imm(1); a.jsr("draw_str4")

    a.lda_imm(6); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_hdr2")); a.sta_zp(STR_L)
    a.lda_imm(("hi", "s_hdr2")); a.sta_zp(STR_H)
    a.ldx_imm(1); a.ldy_imm(3); a.jsr("draw_str4")

    # Draw 8-color Acorn MODE 2 showcase bar on row 5
    a.ldx_imm(0)
    a.label("mos_bar")
    a.txa(); a.and_imm(7)
    a.ldy_imm(5)
    a.pha(); a.txa(); a.pha()
    a.pla(); a.tax(); a.pla()
    a.jsr("draw_tile")
    a.inx()
    a.cpx_imm(20)
    a.bne("mos_bar")

    # Classic Electron BASIC listing + prompt
    a.lda_imm(3); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_bas1")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_bas1")); a.sta_zp(STR_H)
    a.ldx_imm(1); a.ldy_imm(7); a.jsr("draw_str4")
    a.lda_imm(2); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_bas2")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_bas2")); a.sta_zp(STR_H)
    a.ldx_imm(1); a.ldy_imm(9); a.jsr("draw_str4")
    a.lda_imm(7); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_bas3")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_bas3")); a.sta_zp(STR_H)
    a.ldx_imm(1); a.ldy_imm(11); a.jsr("draw_str4")
    a.lda_imm(6); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_hlp")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_hlp")); a.sta_zp(STR_H)
    a.ldx_imm(1); a.ldy_imm(21); a.jsr("draw_str4")

    # Authentic Acorn Electron ULA Power-On "BEEP!" (CTRL-G: ~992 Hz on $FE06=62, $FE07=$12)
    a.lda_imm(62); a.sta_abs(0xFE06)
    a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(14); a.sta_zp(V_SFX)
    a.lda_imm(3); a.sta_zp(V_CX)
    a.lda_imm(13); a.sta_zp(V_CY)
    a.lda_imm(7); a.sta_zp(V_CUR_COL)

    a.label("mos_loop")
    a.jsr("wait_vsync")
    # Sound decay
    a.lda_zp(V_SFX); a.beq("ml_nosfx")
    a.dec_zp(V_SFX); a.bne("ml_nosfx")
    a.lda_imm(0x10); a.sta_abs(0xFE07)
    a.label("ml_nosfx")

    # Check P1 gamepad ($FE2E) for quick sound demo / color bar test
    a.lda_abs(0xFE2E)
    a.and_imm(0x10)
    a.beq("ml_kbd")
    # Play musical ULA tone & cycle showcase bar!
    a.lda_zp(V_CUR_COL); a.asl_a(); a.asl_a(); a.asl_a(); a.clc(); a.adc_imm(50)
    a.sta_abs(0xFE06)
    a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(6); a.sta_zp(V_SFX)
    a.inc_zp(V_CUR_COL)
    a.lda_zp(V_CUR_COL); a.and_imm(7); a.ora_imm(1); a.sta_zp(V_CUR_COL)

    # Check PS/2 fast ASCII key queue ($FEFC / $FEFD)
    a.label("ml_kbd")
    a.lda_abs(0xFEFC)
    a.beq("mos_loop")
    a.lda_abs(0xFEFD)
    a.cmp_imm(13)
    a.bne("ml_ch")
    a.lda_imm(3); a.sta_zp(V_CX)
    a.inc_zp(V_CY); a.lda_zp(V_CY); a.cmp_imm(20); a.bcc("ml_pr")
    a.lda_imm(13); a.sta_zp(V_CY)
    a.label("ml_pr")
    a.lda_imm(7); a.sta_zp(ZP_COL)
    a.lda_imm(FONT_KEYS.index(">"))
    a.ldx_imm(1); a.ldy_zp(V_CY); a.jsr("draw_char4")
    a.jmp("mos_loop")

    a.label("ml_ch")
    # Map ASCII 'A'-'Z'/'a'-'z'/'0'-'9'/' ' to font index
    a.cmp_imm(0x61); a.bcc("ml_up")
    a.cmp_imm(0x7B); a.bcs("ml_up")
    a.sec(); a.sbc_imm(0x20)
    a.label("ml_up")
    a.cmp_imm(0x30); a.bcc("ml_sp")
    a.cmp_imm(0x3A); a.bcs("ml_al")
    a.sec(); a.sbc_imm(0x2F); a.jmp("ml_dr")
    a.label("ml_al")
    a.cmp_imm(0x41); a.bcc("ml_sp")
    a.cmp_imm(0x5B); a.bcs("ml_sp")
    a.sec(); a.sbc_imm(0x36); a.jmp("ml_dr")
    a.label("ml_sp")
    a.lda_imm(0)
    a.label("ml_dr")
    a.ldx_zp(V_CUR_COL); a.stx_zp(ZP_COL)
    a.ldx_zp(V_CX); a.ldy_zp(V_CY)
    a.jsr("draw_char4")
    a.inc_zp(V_CX); a.lda_zp(V_CX); a.cmp_imm(38); a.bcc("ml_kbeep")
    a.lda_imm(3); a.sta_zp(V_CX)
    a.label("ml_kbeep")
    a.lda_imm(45); a.sta_abs(0xFE06)
    a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(3); a.sta_zp(V_SFX)
    a.jmp("mos_loop")

    # 8 Solid color block tiles for rainbow bar
    a.label("tile_tbl")
    for ch in ".RGYBMCW":
        a.db(compile_m2_tile([ch * 8] * 8))

    a.label("s_hdr1"); a.db(*enc_str("ACORN ELECTRON 32K"))
    a.label("s_hdr2"); a.db(*enc_str("OPEN MOS 1.00 - MODE 2"))
    a.label("s_bas1"); a.db(*enc_str("10 MODE 2:PRINT ELK"))
    a.label("s_bas2"); a.db(*enc_str("20 SOUND 1,-15,100,10"))
    a.label("s_bas3"); a.db(*enc_str(">RUN"))
    a.label("s_hlp");  a.db(*enc_str("A:BEEP  SEL:GAME MENU"))

    emit_m2_runtime_clean(a, zp_base=0x00)

    # Standard Acorn MOS entry points ($FFE0..$FFF7) + 6502 hardware vectors ($FFFA..$FFFF)
    a.label("mos_irq")
    a.pha()
    a.lda_imm(0x3A); a.sta_abs(0xFE05)
    a.pla()
    a.rti()

    a.label("osbyte_impl")
    a.cmp_imm(0x13); a.bne("osb_ret")
    a.jsr("wait_vsync")
    a.label("osb_ret"); a.rts()

    a.org_pad(0xFFE0, 0xEA)
    a.label("OSRDCH"); a.lda_abs(0xFEFD); a.rts()
    a.org_pad(0xFFF4, 0xEA)
    a.label("OSBYTE"); a.jmp("osbyte_impl")

    a.org_pad(0xFFFA, 0x00)
    a.dw("mos_irq")    # NMI
    a.dw("mos_reset")  # RESET
    a.dw("mos_irq")    # IRQ
    return a.link(size=4096, fill=0x00)


# =============================================================================
# 2. CHUCKIE.ELK — Chuckie Elk (1983 Acorn Electron MODE-2 Platformer Classic!)
#    - Yellow steel girders, cyan ladders, golden eggs, patrolling magenta/green hens!
#    - 20x24 Mode 2 multi-color tile grid (8 true RGB colors!)
#    - Authentic Acorn Electron ULA tones + Plus-Sound bass/percussion!
# =============================================================================
def build_chuckie():
    a = Asm6502(org=0x1900)
    ZP_COL = 0x06
    STR_L, STR_H = 0xFC, 0xFD

    # Game ZP state ($20..$3F)
    V_PX     = 0x20  # player tile X (1..18)
    V_PY     = 0x21  # player tile Y (2..21)
    V_JUMP   = 0x22  # jump frames remaining
    V_SCORE  = 0x23
    V_LIVES  = 0x24
    V_EGGS   = 0x25  # eggs remaining
    V_LVL    = 0x26
    V_H1X    = 0x27  # Hen 1 (row 15)
    V_H1D    = 0x28  # +1 / -1
    V_H2X    = 0x29  # Hen 2 (row 9)
    V_H2D    = 0x2A
    V_FRAME  = 0x2B
    V_SFX_T  = 0x2C
    V_PREV   = 0x2D
    V_MOVE_C = 0x2E
    V_MUS_I  = 0x2F

    # Level map copy in RAM ($0800..$09DF = 20x24 = 480 bytes!)
    MAP_RAM = 0x0800

    # Tile IDs
    T_EMPTY  = 0
    T_GIRDER = 1
    T_LADDER = 2
    T_EGG    = 3
    T_GRAIN  = 4
    T_HERO   = 5
    T_HEN    = 6
    T_WALL   = 7

    a.label("ck_start")
    a.sei(); a.cld()
    a.ldx_imm(0xFF); a.txs()
    a.lda_imm(0x10); a.sta_abs(0xFE07)
    a.lda_imm(0x00); a.sta_abs(0xFE02)
    a.lda_imm(0x18); a.sta_abs(0xFE03)
    a.lda_imm(0x04); a.sta_abs(0xFE00)
    a.lda_imm(0); a.sta_abs(0xFE11); a.sta_abs(0xFE13); a.sta_abs(0xFE15)

    a.lda_imm(0); a.sta_zp(V_SCORE); a.sta_zp(V_FRAME); a.sta_zp(V_SFX_T); a.sta_zp(V_MUS_I)
    a.lda_imm(3); a.sta_zp(V_LIVES)
    a.lda_imm(1); a.sta_zp(V_LVL)

    a.label("ck_lvl_init")
    # Copy 20x24 level map from ROM to MAP_RAM ($0800)
    a.ldx_imm(0)
    a.label("ck_cp1")
    a.lda_abx("ck_map_rom", 0);   a.sta_abx(MAP_RAM, 0)
    a.lda_abx("ck_map_rom", 240); a.sta_abx(MAP_RAM, 240)
    a.inx(); a.cpx_imm(240); a.bne("ck_cp1")

    a.lda_imm(2);  a.sta_zp(V_PX)
    a.lda_imm(21); a.sta_zp(V_PY)
    a.lda_imm(0);  a.sta_zp(V_JUMP); a.sta_zp(V_PREV); a.sta_zp(V_MOVE_C)
    a.lda_imm(8);  a.sta_zp(V_EGGS)
    a.lda_imm(15); a.sta_zp(V_H1X); a.lda_imm(0xFF); a.sta_zp(V_H1D)
    a.lda_imm(6);  a.sta_zp(V_H2X); a.lda_imm(1);    a.sta_zp(V_H2D)

    # Clear & render full level map
    a.lda_imm(0); a.jsr("clear_m2")
    a.jsr("ck_draw_map")
    a.jsr("ck_draw_hud")

    # ---- Main 50 Hz Loop ----
    a.label("ck_loop")
    a.jsr("wait_vsync")
    a.inc_zp(V_FRAME)
    a.jsr("ck_audio_tick")

    # Throttle movement to every 5th frame (10 tiles/sec — crisp Chuckie Egg feel!)
    a.inc_zp(V_MOVE_C)
    a.lda_zp(V_MOVE_C); a.cmp_imm(5); a.bcc("ck_loop")
    a.lda_imm(0); a.sta_zp(V_MOVE_C)

    # Restore tiles under Hero & Hens before moving
    a.ldx_zp(V_PX);  a.ldy_zp(V_PY);  a.jsr("ck_redraw_cell")
    a.ldx_zp(V_H1X); a.ldy_imm(15);   a.jsr("ck_redraw_cell")
    a.ldx_zp(V_H2X); a.ldy_imm(9);    a.jsr("ck_redraw_cell")

    # ---- Read P1 Gamepad ($FE2E: b0=R, b1=L, b2=U, b3=D, b4=Fire/Jump) ----
    a.lda_abs(0xFE2E)
    a.sta_zp(0x30)

    # Left / Right
    a.and_imm(0x02); a.beq("ck_nr")
    a.lda_zp(V_PX); a.cmp_imm(2); a.bcc("ck_nr")
    a.dec_zp(V_PX)
    a.label("ck_nr")
    a.lda_zp(0x30); a.and_imm(0x01); a.beq("ck_ud")
    a.lda_zp(V_PX); a.cmp_imm(18); a.bcs("ck_ud")
    a.inc_zp(V_PX)

    # Up / Down on ladders!
    a.label("ck_ud")
    a.lda_zp(0x30); a.and_imm(0x04); a.beq("ck_dn")
    # Climb UP if current cell or cell above is T_LADDER
    a.ldx_zp(V_PX); a.ldy_zp(V_PY); a.jsr("ck_get_cell")
    a.cmp_imm(T_LADDER); a.beq("ck_up_go")
    a.ldx_zp(V_PX); a.ldy_zp(V_PY); a.dey(); a.jsr("ck_get_cell")
    a.cmp_imm(T_LADDER); a.bne("ck_dn")
    a.label("ck_up_go")
    a.lda_zp(V_PY); a.cmp_imm(3); a.bcc("ck_dn")
    a.dec_zp(V_PY); a.lda_imm(0); a.sta_zp(V_JUMP)
    a.jmp("ck_collect")

    a.label("ck_dn")
    a.lda_zp(0x30); a.and_imm(0x08); a.beq("ck_jmp_chk")
    a.ldx_zp(V_PX); a.ldy_zp(V_PY); a.iny(); a.jsr("ck_get_cell")
    a.cmp_imm(T_LADDER); a.beq("ck_dn_go")
    a.cmp_imm(T_EMPTY);  a.bne("ck_jmp_chk")
    a.label("ck_dn_go")
    a.lda_zp(V_PY); a.cmp_imm(21); a.bcs("ck_jmp_chk")
    a.inc_zp(V_PY); a.jmp("ck_collect")

    # Jump (A/B button rising edge when standing on girder/ladder)
    a.label("ck_jmp_chk")
    a.lda_zp(V_JUMP); a.beq("ck_try_jmp")
    a.dec_zp(V_JUMP)
    a.lda_zp(V_PY); a.cmp_imm(3); a.bcc("ck_collect")
    a.dec_zp(V_PY); a.jmp("ck_collect")

    a.label("ck_try_jmp")
    # Gravity check: is cell below solid (T_GIRDER or T_LADDER)?
    a.ldx_zp(V_PX); a.ldy_zp(V_PY); a.iny(); a.jsr("ck_get_cell")
    a.cmp_imm(T_GIRDER); a.beq("ck_on_gnd")
    a.cmp_imm(T_LADDER); a.beq("ck_on_gnd")
    # Also check if ON a ladder right now
    a.ldx_zp(V_PX); a.ldy_zp(V_PY); a.jsr("ck_get_cell")
    a.cmp_imm(T_LADDER); a.beq("ck_on_gnd")
    # Fall!
    a.lda_zp(V_PY); a.cmp_imm(21); a.bcs("ck_on_gnd")
    a.inc_zp(V_PY); a.jmp("ck_collect")

    a.label("ck_on_gnd")
    a.lda_zp(0x30); a.and_imm(0x10); a.beq("ck_collect")
    a.lda_imm(2); a.sta_zp(V_JUMP)
    # Jump boop on ULA ($FE06/$FE07)
    a.lda_imm(85); a.sta_abs(0xFE06)
    a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(5); a.sta_zp(V_SFX_T)

    # ---- Collect Egg / Grain! ----
    a.label("ck_collect")
    a.ldx_zp(V_PX); a.ldy_zp(V_PY); a.jsr("ck_get_cell")
    a.cmp_imm(T_EGG); a.bne("ck_cgrain")
    a.lda_imm(T_EMPTY); a.ldx_zp(V_PX); a.ldy_zp(V_PY); a.jsr("ck_set_cell")
    a.inc_zp(V_SCORE); a.inc_zp(V_SCORE)
    a.dec_zp(V_EGGS)
    a.lda_imm(48); a.sta_abs(0xFE06); a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(10); a.sta_zp(V_SFX_T)
    a.jsr("ck_draw_hud")
    a.lda_zp(V_EGGS); a.bne("ck_hens")
    # LEVEL CLEAR!
    a.inc_zp(V_LVL)
    a.jmp("ck_lvl_init")

    a.label("ck_cgrain")
    a.cmp_imm(T_GRAIN); a.bne("ck_hens")
    a.lda_imm(T_EMPTY); a.ldx_zp(V_PX); a.ldy_zp(V_PY); a.jsr("ck_set_cell")
    a.inc_zp(V_SCORE)
    a.lda_imm(66); a.sta_abs(0xFE06); a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(6); a.sta_zp(V_SFX_T)
    a.jsr("ck_draw_hud")

    # ---- Move Patrolling Hens every other move tick ----
    a.label("ck_hens")
    a.lda_zp(V_FRAME); a.and_imm(0x08); a.beq("ck_hit")
    # Hen 1 patrols x=3..17 on row 15
    a.clc(); a.lda_zp(V_H1X); a.adc_zp(V_H1D); a.sta_zp(V_H1X)
    a.cmp_imm(3); a.bne("h1_r")
    a.lda_imm(1); a.sta_zp(V_H1D); a.jmp("h2_mv")
    a.label("h1_r")
    a.cmp_imm(17); a.bne("h2_mv")
    a.lda_imm(0xFF); a.sta_zp(V_H1D)
    # Hen 2 patrols x=2..17 on row 9
    a.label("h2_mv")
    a.clc(); a.lda_zp(V_H2X); a.adc_zp(V_H2D); a.sta_zp(V_H2X)
    a.cmp_imm(2); a.bne("h2_r")
    a.lda_imm(1); a.sta_zp(V_H2D); a.jmp("ck_hit")
    a.label("h2_r")
    a.cmp_imm(17); a.bne("ck_hit")
    a.lda_imm(0xFF); a.sta_zp(V_H2D)

    # ---- Check Hen Collision ----
    a.label("ck_hit")
    a.lda_zp(V_PY); a.cmp_imm(15); a.bne("ck_h2")
    a.lda_zp(V_PX); a.cmp_zp(V_H1X); a.beq("ck_died")
    a.label("ck_h2")
    a.lda_zp(V_PY); a.cmp_imm(9); a.bne("ck_draw")
    a.lda_zp(V_PX); a.cmp_zp(V_H2X); a.bne("ck_draw")
    a.label("ck_died")
    a.lda_imm(180); a.sta_abs(0xFE06); a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(90); a.sta_abs(0xFE14); a.lda_imm(12); a.sta_abs(0xFE15)
    a.lda_imm(18); a.sta_zp(V_SFX_T)
    a.lda_imm(2); a.sta_zp(V_PX); a.lda_imm(21); a.sta_zp(V_PY)
    a.dec_zp(V_LIVES); a.bne("ck_dlv")
    a.lda_imm(3); a.sta_zp(V_LIVES); a.lda_imm(0); a.sta_zp(V_SCORE)
    a.label("ck_dlv")
    a.jsr("ck_draw_hud")

    # ---- Draw Hero & Hens ----
    a.label("ck_draw")
    a.lda_imm(T_HEN);  a.ldx_zp(V_H1X); a.ldy_imm(15);  a.jsr("draw_tile")
    a.lda_imm(T_HEN);  a.ldx_zp(V_H2X); a.ldy_imm(9);   a.jsr("draw_tile")
    a.lda_imm(T_HERO); a.ldx_zp(V_PX);  a.ldy_zp(V_PY); a.jsr("draw_tile")
    a.jmp("ck_loop")

    # ---- Map Helpers (MAP_RAM + Y*20 + X) ----
    a.label("ck_cell_ptr")
    # Input X, Y -> $00/$01 = MAP_RAM + Y*20 + X (preserves X, Y)
    a.lda_aby("map_lo"); a.clc(); a.adc_imm(0) # add X below
    a.sta_zp(0x00)
    a.lda_aby("map_hi"); a.sta_zp(0x01)
    a.txa(); a.clc(); a.adc_zp(0x00); a.sta_zp(0x00)
    a.bcc("ccp_ok"); a.inc_zp(0x01)
    a.label("ccp_ok"); a.rts()

    a.label("ck_get_cell")
    a.jsr("ck_cell_ptr")
    a.ldy_imm(0); a.lda_indy(0x00); a.rts()

    a.label("ck_set_cell")
    a.pha(); a.jsr("ck_cell_ptr"); a.pla()
    a.ldy_imm(0); a.sta_indy(0x00); a.rts()

    a.label("ck_redraw_cell")
    a.stx_zp(0x32); a.sty_zp(0x33)
    a.jsr("ck_get_cell")
    a.ldx_zp(0x32); a.ldy_zp(0x33)
    a.jsr("draw_tile")
    a.rts()

    a.label("ck_draw_map")
    a.lda_imm(2); a.sta_zp(0x34)  # row 2..23
    a.label("cdm_r")
    a.lda_imm(0); a.sta_zp(0x35)  # col 0..19
    a.label("cdm_c")
    a.ldx_zp(0x35); a.ldy_zp(0x34); a.jsr("ck_redraw_cell")
    a.inc_zp(0x35); a.lda_zp(0x35); a.cmp_imm(20); a.bne("cdm_c")
    a.inc_zp(0x34); a.lda_zp(0x34); a.cmp_imm(24); a.bne("cdm_r")
    a.rts()

    a.label("ck_draw_hud")
    a.lda_imm(3); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_sc")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_sc")); a.sta_zp(STR_H)
    a.ldx_imm(1); a.ldy_imm(0); a.jsr("draw_str4")
    a.lda_zp(V_SCORE); a.ldx_imm(5); a.ldy_imm(0); a.jsr("draw_num2")
    a.lda_imm(6); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_ttl")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_ttl")); a.sta_zp(STR_H)
    a.ldx_imm(12); a.ldy_imm(0); a.jsr("draw_str4")
    a.lda_imm(2); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_lv")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_lv")); a.sta_zp(STR_H)
    a.ldx_imm(31); a.ldy_imm(0); a.jsr("draw_str4")
    a.lda_zp(V_LIVES); a.ldx_imm(35); a.ldy_imm(0); a.jsr("draw_num2")
    a.rts()

    a.label("ck_audio_tick")
    a.lda_zp(V_SFX_T); a.beq("cka_mus")
    a.dec_zp(V_SFX_T); a.bne("cka_mus")
    a.lda_imm(0x10); a.sta_abs(0xFE07)
    a.lda_imm(0); a.sta_abs(0xFE15)
    a.label("cka_mus")
    a.lda_zp(V_FRAME); a.and_imm(0x0F); a.bne("cka_ret")
    a.inc_zp(V_MUS_I); a.lda_zp(V_MUS_I); a.and_imm(7); a.tax()
    a.lda_abx("ck_bass"); a.sta_abs(0xFE10)
    a.lda_imm(6); a.sta_abs(0xFE11)
    a.label("cka_ret"); a.rts()

    # Data
    a.label("map_lo")
    for r in range(24): a.db((MAP_RAM + r * 20) & 0xFF)
    a.label("map_hi")
    for r in range(24): a.db(((MAP_RAM + r * 20) >> 8) & 0xFF)
    a.label("ck_bass")
    a.db(180, 150, 134, 150, 180, 120, 134, 160)
    a.label("s_sc");  a.db(*enc_str("SC:"))
    a.label("s_ttl"); a.db(*enc_str("CHUCKIE ELK"))
    a.label("s_lv");  a.db(*enc_str("LV:"))

    # 8 Gorgeous 8x8 MODE-2 Multi-Color Tiles!
    a.label("tile_tbl")
    a.db(compile_m2_tile(["........"] * 8))                               # 0 EMPTY
    a.db(compile_m2_tile([                                                # 1 GIRDER (Yellow/Red)
        "YYYYYYYY", "YRYRYRYR", "YYYYYYYY", "........",
        "........", "........", "........", "........",
    ]))
    a.db(compile_m2_tile([                                                # 2 LADDER (Cyan/White)
        ".C....C.", ".CWWWWC.", ".C....C.", ".C....C.",
        ".CWWWWC.", ".C....C.", ".C....C.", ".CWWWWC.",
    ]))
    a.db(compile_m2_tile([                                                # 3 EGG (White/Yellow)
        "........", "...WW...", "..WYYW..", "..WYYW..",
        "..YYYY..", "...YY...", "........", "........",
    ]))
    a.db(compile_m2_tile([                                                # 4 GRAIN (Green/Yellow)
        "........", "........", "....Y...", "..Y.G.Y.",
        "..GYGYG.", ".GGGGGG.", "........", "........",
    ]))
    a.db(compile_m2_tile([                                                # 5 HERO HEN-HOUSE HARRY (Red/Cyan/Yellow)
        "..RRRR..", "..YYYY..", "..YWWY..", "..CCCC..",
        ".CCCCCC.", "..BBBB..", "..B..B..", ".RR..RR.",
    ]))
    a.db(compile_m2_tile([                                                # 6 PATROLLING HEN (Magenta/Green/Red)
        "...RR...", "..MMMM..", ".YMMMM..", "..MMMMM.",
        "..GGGG..", "..GGGG..", "...Y.Y..", "..YY.YY.",
    ]))
    a.db(compile_m2_tile([                                                # 7 BRICK WALL (Blue/Cyan)
        "BBBBBBBB", "BCCCCCCB", "BCCCCCCB", "BBBBBBBB",
        "BBBBBBBB", "BCCCCCCB", "BCCCCCCB", "BBBBBBBB",
    ]))

    # 20x24 Chuckie Elk Level Layout
    # Legend: .=0, #=1(girder), H=2(ladder), E=3(egg), G=4(grain), W=7(wall)
    LEVEL = [
        "....................",  # 0 HUD
        "....................",  # 1 HUD
        "W..................W",  # 2
        "W..E....H..E....G..W",  # 3
        "W#######H##########W",  # 4
        "W.......H..........W",  # 5
        "W...G...H......E...W",  # 6
        "W..#####H#####H....W",  # 7
        "W.......H.....H....W",  # 8
        "W..E....H.....H.E..W",  # 9  (Hen 2 patrols here!)
        "W#######H#####H####W",  # 10
        "W...H.........H....W",  # 11
        "W...H...E..G..H....W",  # 12
        "W...H#########H....W",  # 13
        "W...H.........H....W",  # 14
        "W...H..G...E..H....W",  # 15 (Hen 1 patrols here!)
        "W###H#########H####W",  # 16
        "W...H.........H....W",  # 17
        "W...H.........H....W",  # 18
        "W...H...E.....H....W",  # 19
        "W...H.........H....W",  # 20
        "W...H.....G...H.E..W",  # 21 (Hero starts at x=2,y=21)
        "W##################W",  # 22
        "WWWWWWWWWWWWWWWWWWWW",  # 23
    ]
    ch_id = {".": 0, "#": 1, "H": 2, "E": 3, "G": 4, "W": 7}
    a.label("ck_map_rom")
    for row in LEVEL:
        assert len(row) == 20
        a.db(*[ch_id[c] for c in row])

    emit_m2_runtime_clean(a, zp_base=0x00)
    return a.link()


# =============================================================================
# 3. HOPPER.ELK — Elk Hopper (1983 Acornsoft Frogger Classic in MODE 2!)
#    - 4 Lily-pad Home Bays + River with drifting wooden logs + Median + 5 Traffic Lanes!
# =============================================================================
def build_hopper():
    a = Asm6502(org=0x1900)
    ZP_COL = 0x06
    STR_L, STR_H = 0xFC, 0xFD

    V_FX    = 0x20  # Frog X (0..19)
    V_FY    = 0x21  # Frog Y (2..22)
    V_SCORE = 0x22
    V_LIVES = 0x23
    V_FRAME = 0x24
    V_SFX_T = 0x25
    V_PREV  = 0x26
    V_HOMES = 0x27  # bitmask of 4 home bays filled
    V_L0    = 0x28  # 8 lane scroll offsets ($28..$2F)
    V_MUS_I = 0x30

    T_ROAD   = 0
    T_GRASS  = 1
    T_WATER  = 2
    T_LOG    = 3
    T_CAR_R  = 4
    T_CAR_Y  = 5
    T_FROG   = 6
    T_HOME   = 7

    a.label("hp_start")
    a.sei(); a.cld()
    a.ldx_imm(0xFF); a.txs()
    a.lda_imm(0x10); a.sta_abs(0xFE07)
    a.lda_imm(0x00); a.sta_abs(0xFE02)
    a.lda_imm(0x18); a.sta_abs(0xFE03)
    a.lda_imm(0x04); a.sta_abs(0xFE00)
    a.lda_imm(0); a.sta_abs(0xFE11); a.sta_abs(0xFE13); a.sta_abs(0xFE15)

    a.lda_imm(0); a.sta_zp(V_SCORE); a.sta_zp(V_FRAME); a.sta_zp(V_SFX_T)
    a.sta_zp(V_PREV); a.sta_zp(V_HOMES); a.sta_zp(V_MUS_I)
    a.lda_imm(3); a.sta_zp(V_LIVES)
    for i in range(8):
        a.lda_imm((i * 3) & 15); a.sta_zp(V_L0 + i)

    a.lda_imm(0); a.jsr("clear_m2")
    a.jsr("hp_draw_static")
    a.jsr("hp_draw_hud")

    a.label("hp_reset_frog")
    a.lda_imm(10); a.sta_zp(V_FX)
    a.lda_imm(21); a.sta_zp(V_FY)

    # ---- Main 50 Hz Loop ----
    a.label("hp_loop")
    a.jsr("wait_vsync")
    a.inc_zp(V_FRAME)
    a.jsr("hp_audio_tick")

    # Poll Frog hop (edge-triggered D-pad on $FE2E: b0=R, b1=L, b2=U, b3=D)
    a.lda_abs(0xFE2E)
    a.sta_zp(0x32)
    a.lda_zp(V_PREV); a.eor_imm(0xFF); a.and_zp(0x32)
    a.sta_zp(0x33)   # pressed bits
    a.lda_zp(0x32); a.sta_zp(V_PREV)

    a.lda_zp(0x33); a.beq("hp_scroll")
    # Hop SFX!
    a.lda_imm(70); a.sta_abs(0xFE06); a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(4); a.sta_zp(V_SFX_T)
    # Restore tile under old frog
    a.ldx_zp(V_FX); a.ldy_zp(V_FY); a.jsr("hp_bg_tile"); a.ldx_zp(V_FX); a.ldy_zp(V_FY); a.jsr("draw_tile")

    a.lda_zp(0x33); a.and_imm(0x04); a.beq("hp_nd")
    a.lda_zp(V_FY); a.cmp_imm(3); a.bcc("hp_nd")
    a.dec_zp(V_FY); a.dec_zp(V_FY)
    a.label("hp_nd")
    a.lda_zp(0x33); a.and_imm(0x08); a.beq("hp_nl")
    a.lda_zp(V_FY); a.cmp_imm(21); a.bcs("hp_nl")
    a.inc_zp(V_FY); a.inc_zp(V_FY)
    a.label("hp_nl")
    a.lda_zp(0x33); a.and_imm(0x02); a.beq("hp_nr")
    a.lda_zp(V_FX); a.cmp_imm(1); a.bcc("hp_nr")
    a.dec_zp(V_FX)
    a.label("hp_nr")
    a.lda_zp(0x33); a.and_imm(0x01); a.beq("hp_chk_home")
    a.lda_zp(V_FX); a.cmp_imm(19); a.bcs("hp_chk_home")
    a.inc_zp(V_FX)

    # Check reached top home row (y == 3)!
    a.label("hp_chk_home")
    a.lda_zp(V_FY); a.cmp_imm(3); a.bne("hp_scroll")
    a.lda_zp(V_SCORE); a.clc(); a.adc_imm(5); a.sta_zp(V_SCORE)
    a.lda_imm(42); a.sta_abs(0xFE06); a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(12); a.sta_zp(V_SFX_T)
    a.jsr("hp_draw_hud")
    a.jmp("hp_reset_frog")

    # ---- Scroll 4 Traffic Lanes (rows 13,15,17,19) & 3 River Log Lanes (rows 5,7,9) ----
    a.label("hp_scroll")
    a.lda_zp(V_FRAME); a.and_imm(0x07); a.beq("hp_do_scr")
    a.jmp("hp_draw_frog")
    a.label("hp_do_scr")
    # Advance lane offsets
    a.inc_zp(V_L0 + 0)
    a.dec_zp(V_L0 + 1)
    a.inc_zp(V_L0 + 2)
    a.dec_zp(V_L0 + 3)
    a.inc_zp(V_L0 + 4)
    a.dec_zp(V_L0 + 5)
    a.inc_zp(V_L0 + 6)

    # Render 3 River lanes (rows 5, 7, 9) and 4 Traffic lanes (rows 13, 15, 17, 19)
    for idx, (row, bg_t, obj_t) in enumerate([
        (5, T_WATER, T_LOG),
        (7, T_WATER, T_LOG),
        (9, T_WATER, T_LOG),
        (13, T_ROAD, T_CAR_R),
        (15, T_ROAD, T_CAR_Y),
        (17, T_ROAD, T_CAR_R),
        (19, T_ROAD, T_CAR_Y),
    ]):
        a.lda_imm(row);   a.sta_zp(0x34)
        a.lda_zp(V_L0 + idx); a.sta_zp(0x35)
        a.lda_imm(bg_t);  a.sta_zp(0x36)
        a.lda_imm(obj_t); a.sta_zp(0x37)
        a.jsr("hp_draw_lane")

    # Check collision on Frog's current row!
    a.lda_zp(V_FY)
    a.cmp_imm(13); a.beq("hp_c_car")
    a.cmp_imm(15); a.beq("hp_c_car")
    a.cmp_imm(17); a.beq("hp_c_car")
    a.cmp_imm(19); a.beq("hp_c_car")
    a.jmp("hp_draw_frog")

    a.label("hp_c_car")
    # Lane index = (FY - 13)/2 + 3
    a.sec(); a.sbc_imm(13); a.lsr_a(); a.clc(); a.adc_imm(3); a.tax()
    a.lda_zpx(V_L0); a.clc(); a.adc_zp(V_FX); a.and_imm(7)
    a.cmp_imm(2); a.bcs("hp_draw_frog")
    # HIT BY CAR!
    a.lda_imm(160); a.sta_abs(0xFE06); a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(80); a.sta_abs(0xFE14); a.lda_imm(12); a.sta_abs(0xFE15)
    a.lda_imm(16); a.sta_zp(V_SFX_T)
    a.dec_zp(V_LIVES); a.bne("hp_dl")
    a.lda_imm(3); a.sta_zp(V_LIVES); a.lda_imm(0); a.sta_zp(V_SCORE)
    a.label("hp_dl")
    a.jsr("hp_draw_hud")
    a.jmp("hp_reset_frog")

    a.label("hp_draw_frog")
    a.lda_imm(T_FROG); a.ldx_zp(V_FX); a.ldy_zp(V_FY); a.jsr("draw_tile")
    a.jmp("hp_loop")

    # ---- Lane Drawer: $34=row, $35=phase, $36=bg_tile, $37=obj_tile ----
    a.label("hp_draw_lane")
    a.lda_imm(0); a.sta_zp(0x38)
    a.label("hdl_x")
    a.lda_zp(0x38); a.clc(); a.adc_zp(0x35); a.and_imm(7)
    a.cmp_imm(2); a.bcc("hdl_obj")
    a.lda_zp(0x36); a.jmp("hdl_go")
    a.label("hdl_obj")
    a.lda_zp(0x37)
    a.label("hdl_go")
    a.ldx_zp(0x38); a.ldy_zp(0x34); a.jsr("draw_tile")
    a.inc_zp(0x38); a.lda_zp(0x38); a.cmp_imm(20); a.bne("hdl_x")
    a.rts()

    a.label("hp_bg_tile")
    # Input Y=row -> A=bg tile
    a.tya()
    a.cmp_imm(3); a.beq("hbt_home")
    a.cmp_imm(11); a.beq("hbt_gr")
    a.cmp_imm(21); a.beq("hbt_gr")
    a.cmp_imm(11); a.bcc("hbt_wat")
    a.lda_imm(T_ROAD); a.rts()
    a.label("hbt_wat"); a.lda_imm(T_WATER); a.rts()
    a.label("hbt_gr");  a.lda_imm(T_GRASS); a.rts()
    a.label("hbt_home"); a.lda_imm(T_HOME); a.rts()

    a.label("hp_draw_static")
    for row, tid in [(2, T_GRASS), (3, T_HOME), (4, T_WATER), (6, T_WATER), (8, T_WATER),
                     (10, T_WATER), (11, T_GRASS), (12, T_ROAD), (14, T_ROAD), (16, T_ROAD),
                     (18, T_ROAD), (20, T_ROAD), (21, T_GRASS), (22, T_GRASS), (23, T_GRASS)]:
        a.lda_imm(0); a.sta_zp(0x38)
        a.label(f"hds_r{row}")
        a.lda_imm(tid); a.ldx_zp(0x38); a.ldy_imm(row); a.jsr("draw_tile")
        a.inc_zp(0x38); a.lda_zp(0x38); a.cmp_imm(20); a.bne(f"hds_r{row}")
    a.rts()

    a.label("hp_draw_hud")
    a.lda_imm(3); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_sc")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_sc")); a.sta_zp(STR_H)
    a.ldx_imm(1); a.ldy_imm(0); a.jsr("draw_str4")
    a.lda_zp(V_SCORE); a.ldx_imm(5); a.ldy_imm(0); a.jsr("draw_num2")
    a.lda_imm(2); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_ttl")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_ttl")); a.sta_zp(STR_H)
    a.ldx_imm(13); a.ldy_imm(0); a.jsr("draw_str4")
    a.lda_imm(6); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_lv")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_lv")); a.sta_zp(STR_H)
    a.ldx_imm(31); a.ldy_imm(0); a.jsr("draw_str4")
    a.lda_zp(V_LIVES); a.ldx_imm(35); a.ldy_imm(0); a.jsr("draw_num2")
    a.rts()

    a.label("hp_audio_tick")
    a.lda_zp(V_SFX_T); a.beq("hpa_mus")
    a.dec_zp(V_SFX_T); a.bne("hpa_mus")
    a.lda_imm(0x10); a.sta_abs(0xFE07)
    a.lda_imm(0); a.sta_abs(0xFE15)
    a.label("hpa_mus")
    a.lda_zp(V_FRAME); a.and_imm(0x0F); a.bne("hpa_ret")
    a.inc_zp(V_MUS_I); a.lda_zp(V_MUS_I); a.and_imm(7); a.tax()
    a.lda_abx("hp_bass"); a.sta_abs(0xFE10)
    a.lda_imm(5); a.sta_abs(0xFE11)
    a.label("hpa_ret"); a.rts()

    a.label("hp_bass"); a.db(140, 125, 110, 125, 140, 165, 125, 150)
    a.label("s_sc");  a.db(*enc_str("SC:"))
    a.label("s_ttl"); a.db(*enc_str("ELK HOPPER"))
    a.label("s_lv");  a.db(*enc_str("LV:"))

    a.label("tile_tbl")
    a.db(compile_m2_tile(["........", "........", "........", "..W..W..", "........", "........", "........", "........"]))  # 0 ROAD
    a.db(compile_m2_tile(["GGGGGGGG", "GYGGGGYG", "GGGGGGGG", "GGGGGGGG", "GGYGGGYG", "GGGGGGGG", "GGGGGGGG", "GGGGGGGG"]))  # 1 GRASS
    a.db(compile_m2_tile(["BBBBBBBB", "BBCBBBBB", "BBBBBBBB", "BBBBBCBB", "BBBBBBBB", "BCBBBBBB", "BBBBBBBB", "BBBBBBBB"]))  # 2 WATER
    a.db(compile_m2_tile(["BBBBBBBB", "RRRRRRRR", "RYYRYYRR", "RRRRRRRR", "RYYRYYRR", "RRRRRRRR", "RRRRRRRR", "BBBBBBBB"]))  # 3 LOG
    a.db(compile_m2_tile(["........", "..RRRR..", ".RCCCCR.", "RRRRRRRR", "RRWWWRRR", "RRRRRRRR", ".WW..WW.", "........"]))  # 4 CAR RED
    a.db(compile_m2_tile(["........", ".YYYYYY.", "YCCCCCCY", "YYYYYYYY", "YYYYYYYY", "YYYYYYYY", ".WW..WW.", "........"]))  # 5 CAB YELLOW
    a.db(compile_m2_tile([".G....G.", "GGGGGGGG", ".GWRRWG.", ".GGGGGG.", "GGGGGGGG", "G.GGGG.G", "G..GG..G", "........"]))  # 6 FROG
    a.db(compile_m2_tile(["GGGGGGGG", "GBBBBBBG", "GBCCCCBG", "GBCCCCBG", "GBCCCCBG", "GBBBBBBG", "GGGGGGGG", "GGGGGGGG"]))  # 7 HOME BAY

    emit_m2_runtime_clean(a, zp_base=0x00)
    return a.link()


# =============================================================================
# 4. ZALAGA.ELK — Zalaga Elk (1983 Acorn Electron Galaga-Style Arcade Shooter!)
#    - Multi-color alien formation (Red Commanders, Yellow Wasps, Cyan Drones)
#    - Rapid player laser cannon + P2 Co-op / UzeNet Lockstep wingman!
# =============================================================================
def build_zalaga():
    a = Asm6502(org=0x1900)
    ZP_COL = 0x06
    STR_L, STR_H = 0xFC, 0xFD

    V_PX    = 0x20  # P1 X (1..18)
    V_P2X   = 0x21  # P2 X
    V_P2ON  = 0x22  # 1 if P2 joined
    V_BX    = 0x23  # Bullet X
    V_BY    = 0x24  # Bullet Y (0 = inactive)
    V_EBX   = 0x25  # Enemy bomb X
    V_EBY   = 0x26  # Enemy bomb Y (0 = inactive)
    V_SCORE = 0x27
    V_LIVES = 0x28
    V_WAVE  = 0x29
    V_FX    = 0x2A  # Fleet X offset (1..9)
    V_FD    = 0x2B  # Fleet dir (+1 / -1)
    V_FRAME = 0x2C
    V_SFX_T = 0x2D
    V_PREV  = 0x2E
    V_MUS_I = 0x2F
    V_ALIVE = 0x30  # 3 rows x 8 bits ($30, $31, $32) = 24 aliens!

    T_SPACE = 0
    T_SHIP1 = 1
    T_SHIP2 = 2
    T_BOLT  = 3
    T_BOMB  = 4
    T_ALN_R = 5
    T_ALN_Y = 6
    T_ALN_C = 7

    a.label("zl_start")
    a.sei(); a.cld()
    a.ldx_imm(0xFF); a.txs()
    a.lda_imm(0x10); a.sta_abs(0xFE07)
    a.lda_imm(0x00); a.sta_abs(0xFE02)
    a.lda_imm(0x18); a.sta_abs(0xFE03)
    a.lda_imm(0x04); a.sta_abs(0xFE00)
    a.lda_imm(0); a.sta_abs(0xFE11); a.sta_abs(0xFE13); a.sta_abs(0xFE15)

    a.lda_imm(0); a.sta_zp(V_SCORE); a.sta_zp(V_FRAME); a.sta_zp(V_SFX_T)
    a.sta_zp(V_PREV); a.sta_zp(V_P2ON); a.sta_zp(V_MUS_I)
    a.lda_imm(3); a.sta_zp(V_LIVES)
    a.lda_imm(1); a.sta_zp(V_WAVE)

    a.label("zl_wave")
    a.lda_imm(9);  a.sta_zp(V_PX)
    a.lda_imm(12); a.sta_zp(V_P2X)
    a.lda_imm(0);  a.sta_zp(V_BY); a.sta_zp(V_EBY)
    a.lda_imm(2);  a.sta_zp(V_FX)
    a.lda_imm(1);  a.sta_zp(V_FD)
    a.lda_imm(0xFF); a.sta_zp(V_ALIVE); a.sta_zp(V_ALIVE + 1); a.sta_zp(V_ALIVE + 2)

    a.lda_imm(0); a.jsr("clear_m2")
    a.jsr("zl_draw_hud")
    a.jsr("zl_draw_fleet")

    # ---- Main 50 Hz Loop ----
    a.label("zl_loop")
    a.jsr("wait_vsync")
    a.inc_zp(V_FRAME)
    a.jsr("zl_audio_tick")

    # Erase ships
    a.lda_imm(T_SPACE); a.ldx_zp(V_PX); a.ldy_imm(21); a.jsr("draw_tile")
    a.lda_zp(V_P2ON); a.beq("zl_p1")
    a.lda_imm(T_SPACE); a.ldx_zp(V_P2X); a.ldy_imm(21); a.jsr("draw_tile")

    # P1 Move & Fire ($FE2E)
    a.label("zl_p1")
    a.lda_abs(0xFE2E); a.sta_zp(0x36)
    a.lda_zp(V_FRAME); a.and_imm(0x03); a.bne("zl_p1f")
    a.lda_zp(0x36); a.and_imm(0x02); a.beq("zl_p1r")
    a.lda_zp(V_PX); a.cmp_imm(1); a.bcc("zl_p1r"); a.dec_zp(V_PX)
    a.label("zl_p1r")
    a.lda_zp(0x36); a.and_imm(0x01); a.beq("zl_p1f")
    a.lda_zp(V_PX); a.cmp_imm(18); a.bcs("zl_p1f"); a.inc_zp(V_PX)

    a.label("zl_p1f")
    a.lda_zp(0x36); a.and_imm(0x10); a.beq("zl_p2")
    a.lda_zp(V_BY); a.bne("zl_p2")
    a.lda_zp(V_PX); a.sta_zp(V_BX)
    a.lda_imm(20);  a.sta_zp(V_BY)
    a.lda_imm(40); a.sta_abs(0xFE06); a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(5); a.sta_zp(V_SFX_T)

    # P2 Co-op Wingman ($FE2F)
    a.label("zl_p2")
    a.lda_abs(0xFE2F); a.beq("zl_bul")
    a.sta_zp(0x37); a.lda_imm(1); a.sta_zp(V_P2ON)
    a.lda_zp(V_FRAME); a.and_imm(0x03); a.bne("zl_bul")
    a.lda_zp(0x37); a.and_imm(0x02); a.beq("zl_p2r")
    a.lda_zp(V_P2X); a.cmp_imm(1); a.bcc("zl_p2r"); a.dec_zp(V_P2X)
    a.label("zl_p2r")
    a.lda_zp(0x37); a.and_imm(0x01); a.beq("zl_bul")
    a.lda_zp(V_P2X); a.cmp_imm(18); a.bcs("zl_bul"); a.inc_zp(V_P2X)

    # ---- Update Player Laser Bolt ----
    a.label("zl_bul")
    a.lda_zp(V_BY); a.bne("zl_bul_go")
    a.jmp("zl_bomb")
    a.label("zl_bul_go")
    a.lda_imm(T_SPACE); a.ldx_zp(V_BX); a.ldy_zp(V_BY); a.jsr("draw_tile")
    a.dec_zp(V_BY)
    a.lda_zp(V_BY); a.cmp_imm(2); a.bcs("zl_bchk")
    a.lda_imm(0); a.sta_zp(V_BY); a.jmp("zl_bomb")

    # Check bolt hit on alien rows (y = 4, 6, 8)
    a.label("zl_bchk")
    a.lda_zp(V_BY)
    a.cmp_imm(4); a.beq("zl_h0")
    a.cmp_imm(6); a.beq("zl_h1")
    a.cmp_imm(8); a.beq("zl_h2")
    a.jmp("zl_bdraw")

    a.label("zl_h0"); a.ldx_imm(0); a.jmp("zl_hchk")
    a.label("zl_h1"); a.ldx_imm(1); a.jmp("zl_hchk")
    a.label("zl_h2"); a.ldx_imm(2)
    a.label("zl_hchk")
    a.stx_zp(0x38)
    a.lda_zp(V_BX); a.sec(); a.sbc_zp(V_FX)
    a.cmp_imm(8); a.bcs("zl_bdraw")
    a.tay()
    a.lda_aby("bit_tbl"); a.sta_zp(0x39)
    a.ldx_zp(0x38); a.lda_zpx(V_ALIVE); a.and_zp(0x39); a.beq("zl_bdraw")
    # ALIEN DESTROYED!
    a.lda_zp(0x39); a.eor_imm(0xFF); a.and_zpx if False else None
    a.lda_zpx(V_ALIVE); a.eor_zp(0x39); a.sta_zpx(V_ALIVE)
    a.lda_imm(0); a.sta_zp(V_BY)
    a.inc_zp(V_SCORE); a.inc_zp(V_SCORE)
    a.lda_imm(60); a.sta_abs(0xFE14); a.lda_imm(12); a.sta_abs(0xFE15)
    a.lda_imm(9); a.sta_zp(V_SFX_T)
    a.jsr("zl_draw_hud")
    a.jsr("zl_draw_fleet")
    # Wave clear check
    a.lda_zp(V_ALIVE); a.ora_zp(V_ALIVE + 1); a.ora_zp(V_ALIVE + 2)
    a.bne("zl_bomb")
    a.inc_zp(V_WAVE)
    a.jmp("zl_wave")

    a.label("zl_bdraw")
    a.lda_imm(T_BOLT); a.ldx_zp(V_BX); a.ldy_zp(V_BY); a.jsr("draw_tile")

    # ---- Update Enemy Bomb ----
    a.label("zl_bomb")
    a.lda_zp(V_FRAME); a.and_imm(0x03); a.bne("zl_fleet_mv")
    a.lda_zp(V_EBY); a.bne("zl_bmv")
    # Spawn new bomb from fleet
    a.jsr("rand8"); a.and_imm(7); a.clc(); a.adc_zp(V_FX); a.sta_zp(V_EBX)
    a.lda_imm(9); a.sta_zp(V_EBY); a.jmp("zl_fleet_mv")
    a.label("zl_bmv")
    a.lda_imm(T_SPACE); a.ldx_zp(V_EBX); a.ldy_zp(V_EBY); a.jsr("draw_tile")
    a.inc_zp(V_EBY)
    a.lda_zp(V_EBY); a.cmp_imm(22); a.bcc("zl_bhit")
    a.lda_imm(0); a.sta_zp(V_EBY); a.jmp("zl_fleet_mv")
    a.label("zl_bhit")
    a.cmp_imm(21); a.bne("zl_ebdr")
    a.lda_zp(V_EBX); a.cmp_zp(V_PX); a.bne("zl_ebdr")
    # Player hit!
    a.lda_imm(0); a.sta_zp(V_EBY)
    a.lda_imm(170); a.sta_abs(0xFE06); a.lda_imm(0x12); a.sta_abs(0xFE07)
    a.lda_imm(80); a.sta_abs(0xFE14); a.lda_imm(13); a.sta_abs(0xFE15)
    a.lda_imm(16); a.sta_zp(V_SFX_T)
    a.dec_zp(V_LIVES); a.bne("zl_hlv")
    a.lda_imm(3); a.sta_zp(V_LIVES); a.lda_imm(0); a.sta_zp(V_SCORE)
    a.label("zl_hlv"); a.jsr("zl_draw_hud"); a.jmp("zl_fleet_mv")
    a.label("zl_ebdr")
    a.lda_imm(T_BOMB); a.ldx_zp(V_EBX); a.ldy_zp(V_EBY); a.jsr("draw_tile")

    # ---- Sweep Alien Fleet every 16 frames ----
    a.label("zl_fleet_mv")
    a.lda_zp(V_FRAME); a.and_imm(0x0F); a.bne("zl_dships")
    a.clc(); a.lda_zp(V_FX); a.adc_zp(V_FD); a.sta_zp(V_FX)
    a.cmp_imm(1); a.bne("zfm_r")
    a.lda_imm(1); a.sta_zp(V_FD); a.jmp("zfm_dr")
    a.label("zfm_r")
    a.cmp_imm(10); a.bne("zfm_dr")
    a.lda_imm(0xFF); a.sta_zp(V_FD)
    a.label("zfm_dr")
    a.jsr("zl_draw_fleet")

    # ---- Draw Ships ----
    a.label("zl_dships")
    a.lda_imm(T_SHIP1); a.ldx_zp(V_PX); a.ldy_imm(21); a.jsr("draw_tile")
    a.lda_zp(V_P2ON); a.beq("zl_end")
    a.lda_imm(T_SHIP2); a.ldx_zp(V_P2X); a.ldy_imm(21); a.jsr("draw_tile")
    a.label("zl_end")
    a.jmp("zl_loop")

    # ---- Draw All 3 Alien Rows ----
    a.label("zl_draw_fleet")
    for idx, (row, tid) in enumerate([(4, T_ALN_R), (6, T_ALN_Y), (8, T_ALN_C)]):
        a.lda_imm(0); a.sta_zp(0x3A)
        a.label(f"zdf_r{idx}")
        # Clear col 0..19 on row, drawing alien if x in [V_FX..V_FX+7] and bit set
        a.lda_zp(0x3A); a.sec(); a.sbc_zp(V_FX)
        a.cmp_imm(8); a.bcs(f"zdf_sp{idx}")
        a.tay(); a.lda_aby("bit_tbl"); a.and_zp(V_ALIVE + idx); a.beq(f"zdf_sp{idx}")
        a.lda_imm(tid); a.jmp(f"zdf_go{idx}")
        a.label(f"zdf_sp{idx}"); a.lda_imm(T_SPACE)
        a.label(f"zdf_go{idx}")
        a.ldx_zp(0x3A); a.ldy_imm(row); a.jsr("draw_tile")
        a.inc_zp(0x3A); a.lda_zp(0x3A); a.cmp_imm(20); a.bne(f"zdf_r{idx}")
    a.rts()

    a.label("zl_draw_hud")
    a.lda_imm(3); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_sc")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_sc")); a.sta_zp(STR_H)
    a.ldx_imm(1); a.ldy_imm(0); a.jsr("draw_str4")
    a.lda_zp(V_SCORE); a.ldx_imm(5); a.ldy_imm(0); a.jsr("draw_num2")
    a.lda_imm(5); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_ttl")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_ttl")); a.sta_zp(STR_H)
    a.ldx_imm(13); a.ldy_imm(0); a.jsr("draw_str4")
    a.lda_imm(6); a.sta_zp(ZP_COL)
    a.lda_imm(("lo", "s_wv")); a.sta_zp(STR_L); a.lda_imm(("hi", "s_wv")); a.sta_zp(STR_H)
    a.ldx_imm(28); a.ldy_imm(0); a.jsr("draw_str4")
    a.lda_zp(V_WAVE); a.ldx_imm(31); a.ldy_imm(0); a.jsr("draw_num2")
    a.lda_imm(2); a.sta_zp(ZP_COL)
    a.lda_zp(V_LIVES); a.ldx_imm(36); a.ldy_imm(0); a.jsr("draw_num2")
    a.rts()

    a.label("zl_audio_tick")
    a.lda_zp(V_SFX_T); a.beq("zla_mus")
    a.dec_zp(V_SFX_T); a.bne("zla_mus")
    a.lda_imm(0x10); a.sta_abs(0xFE07)
    a.lda_imm(0); a.sta_abs(0xFE15)
    a.label("zla_mus")
    a.lda_zp(V_FRAME); a.and_imm(0x0F); a.bne("zla_ret")
    a.inc_zp(V_MUS_I); a.lda_zp(V_MUS_I); a.and_imm(7); a.tax()
    a.lda_abx("zl_bass"); a.sta_abs(0xFE10)
    a.lda_imm(6); a.sta_abs(0xFE11)
    a.label("zla_ret"); a.rts()

    a.label("bit_tbl"); a.db(1, 2, 4, 8, 16, 32, 64, 128)
    a.label("zl_bass"); a.db(190, 170, 150, 140, 190, 150, 170, 130)
    a.label("s_sc");  a.db(*enc_str("SC:"))
    a.label("s_ttl"); a.db(*enc_str("ZALAGA ELK"))
    a.label("s_wv");  a.db(*enc_str("W:"))

    a.label("tile_tbl")
    a.db(compile_m2_tile(["........"] * 8))                               # 0 SPACE
    a.db(compile_m2_tile(["...WW...", "...WW...", "..WCCW..", ".WCCCCW.", "WRCCCCRW", "W.WWWW.W", "R..YY..R", "........"]))  # 1 SHIP1
    a.db(compile_m2_tile(["...WW...", "...WW...", "..WGGW..", ".WGGGGW.", "WYGGGGYW", "W.WWWW.W", "Y..CC..Y", "........"]))  # 2 SHIP2
    a.db(compile_m2_tile(["...YY...", "...WW...", "...YY...", "...WW...", "........", "........", "........", "........"]))  # 3 BOLT
    a.db(compile_m2_tile(["........", "...RR...", "..RMM...", "...RR...", "..MMR...", "...RR...", "........", "........"]))  # 4 BOMB
    a.db(compile_m2_tile(["..R..R..", ".RRRRRR.", "RRWWRRWR", "RRRRRRRR", ".RYYYYR.", "..R..R..", ".R....R.", "........"]))  # 5 ALIEN RED
    a.db(compile_m2_tile(["..Y..Y..", ".YYYYYY.", "YYRYYRYY", "YYYYYYYY", "..YYYY..", ".Y.YY.Y.", "Y......Y", "........"]))  # 6 ALIEN YELLOW
    a.db(compile_m2_tile(["...CC...", "..CCCC..", ".CCWWCC.", "CCCCCCCC", ".C.CC.C.", "C..CC..C", ".C....C.", "........"]))  # 7 ALIEN CYAN

    emit_m2_runtime_clean(a, zp_base=0x00)
    return a.link()


def make_elk_file(load_addr, exec_addr, payload):
    """Standard 16-byte .ELK file header: 'ELK1' + load_le16 + exec_le16 + size_le16 + reserved[6]."""
    hdr = struct.pack("<4sHHH6s", b"ELK1", load_addr, exec_addr, len(payload), b"\x00" * 6)
    return hdr + payload


def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    mos = build_open_elk_mos()
    chuckie = build_chuckie()
    hopper = build_hopper()
    zalaga = build_zalaga()

    for fname, raw in [
        ("CHUCKIE.ELK", chuckie),
        ("HOPPER.ELK", hopper),
        ("ZALAGA.ELK", zalaga),
    ]:
        p = os.path.join(OUT_DIR, fname)
        blob = make_elk_file(0x1900, 0x1900, raw)
        with open(p, "wb") as f:
            f.write(blob)
        print(f"Wrote {p}: {len(blob)} B (code+tiles {len(raw)} B)")

    total_pm = len(mos) + len(chuckie) + len(hopper) + len(zalaga)
    hdr = [
        "/* Auto-generated by tools/gen_uelk_assets.py -- do not edit. */",
        "#pragma once",
        "#include <avr/pgmspace.h>",
        "#include <stdint.h>",
        "",
        f"#define ELK_OS_LEN       {len(mos)}u",
        f"#define ELK_CHUCKIE_LEN  {len(chuckie)}u",
        f"#define ELK_HOPPER_LEN   {len(hopper)}u",
        f"#define ELK_ZALAGA_LEN   {len(zalaga)}u",
        "",
        fmt_c_array("elk_os_rom", mos),
        "",
        fmt_c_array("elk_rom_chuckie", chuckie),
        "",
        fmt_c_array("elk_rom_hopper", hopper),
        "",
        fmt_c_array("elk_rom_zalaga", zalaga),
        "",
    ]
    hdr_path = os.path.join(ROOT_DIR, "elk_os_gen.h")
    with open(hdr_path, "w") as f:
        f.write("\n".join(hdr))
    print(f"Wrote {hdr_path}: MOS={len(mos)} B + 3 built-in games = {total_pm} B total PROGMEM!")


if __name__ == "__main__":
    main()
