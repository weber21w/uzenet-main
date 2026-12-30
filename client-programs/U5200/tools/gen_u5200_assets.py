#!/usr/bin/env python3
"""
Clean-room 6502C macro assembler & asset generator for U5200 (Atari 5200 SuperSystem 1982):
  1. a5200_os_gen.h  - 4x8 Atari 128-glyph font (1,024 B) + 8x8 Atari 128-glyph font (1,024 B)
                     + 4 KiB Clean-Room Open Atari 5200 BIOS ($F000-$FFFF):
                       * Authentic Atari 5200 hardware map:
                           GTIA  $C000-$C01F, ANTIC $D400-$D40F, POKEY $E800-$E80F
                       * Real 5200 RAM vectors ($0200 VIMIRQ, $0202 VVBLKI, $0204 VVBLKD, $0206 VDSLST,
                         $0208 VKYBDI), zero-page shadows + default shadow-copy VBI, XITVBL at $FCB2,
                         keypad IRQ acknowledge; $F800-$FBFF left for the font (main.c uploads it)
                       * Starts carts through the $BFFE/$BFFF vector (carts that call other real-BIOS
                         routines need the real 5200.ROM)
                       * Iconic 1982 Rainbow Atari 5200 BIOS & Live Analog POT0/POT1 + POKEY Console!
  2. default/SBREAK.A52  - Super Breakout 5200 (1982 pack-in! 6-row DLI rainbow bricks + analog POT0 paddle)
  3. default/MISSILE.A52 - Missile Cmd 5200 (2D analog POT0/POT1 crosshair, 6 cities, ICBMs & chain fireballs)
  4. default/DUNGEON.A52 - Space Dungeon 5200 (Atari 5200 exclusive neon cyber-maze, robots, laser & treasure)
"""
import os
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "default"
OUT_DIR.mkdir(parents=True, exist_ok=True)

# =========================================================================
# Atari 5200 Hardware Register Constants (Relocated from Atari 800!)
# =========================================================================
# GTIA ($C000-$C01F)
HPOSP0 = 0xC000; HPOSP1 = 0xC001; HPOSP2 = 0xC002; HPOSP3 = 0xC003
HPOSM0 = 0xC004; HPOSM1 = 0xC005; HPOSM2 = 0xC006; HPOSM3 = 0xC007
SIZEP0 = 0xC008; SIZEP1 = 0xC009; SIZEP2 = 0xC00A; SIZEP3 = 0xC00B
SIZEM  = 0xC00C
GRAFP0 = 0xC00D; GRAFP1 = 0xC00E; GRAFP2 = 0xC00F; GRAFP3 = 0xC010
GRAFM  = 0xC011
COLPM0 = 0xC012; COLPM1 = 0xC013; COLPM2 = 0xC014; COLPM3 = 0xC015
COLPF0 = 0xC016; COLPF1 = 0xC017; COLPF2 = 0xC018; COLPF3 = 0xC019
COLBK  = 0xC01A; PRIOR  = 0xC01B; VDELAY = 0xC01C; GRACTL = 0xC01D
HITCLR = 0xC01E; CONSOL = 0xC01F
# GTIA Read Registers
M0PF = 0xC000; P0PF = 0xC004; M0PL = 0xC008; P0PL = 0xC00C
TRIG0 = 0xC010; TRIG1 = 0xC011

# ANTIC ($D400-$D40F)
DMACTL = 0xD400; CHACTL = 0xD401; DLISTL = 0xD402; DLISTH = 0xD403
HSCROL = 0xD404; VSCROL = 0xD405; PMBASE = 0xD407; CHBASE = 0xD409
WSYNC  = 0xD40A; VCOUNT = 0xD40B; NMIEN  = 0xD40E; NMIST  = 0xD40F
NMIRES = 0xD40F

# POKEY ($E800-$E80F)
AUDF1 = 0xE800; AUDC1 = 0xE801; AUDF2 = 0xE802; AUDC2 = 0xE803
AUDF3 = 0xE804; AUDC3 = 0xE805; AUDF4 = 0xE806; AUDC4 = 0xE807
AUDCTL = 0xE808; POTGO = 0xE80B; IRQEN = 0xE80E; SKCTL = 0xE80F
# POKEY Read Registers
POT0 = 0xE800; POT1 = 0xE801; POT2 = 0xE802; POT3 = 0xE803
KBCODE = 0xE809; RANDOM = 0xE80A; IRQST = 0xE80E; SKSTAT = 0xE80F

# Atari 5200 BIOS RAM Vectors ($0200-$020B)
VIMIRQ = 0x0200
VVBLKI = 0x0202
VVBLKD = 0x0204
VDSLST = 0x0206
VKYBDI = 0x0208

# Atari 5200 BIOS zero-page shadows (same layout as the real BIOS)
POKMSK = 0x00; RTCLOKH = 0x01; RTCLOKL = 0x02; CRITIC = 0x03; ATRACT = 0x04
SDLSTL = 0x05; SDLSTH = 0x06; SDMCTL = 0x07
PCOLR0 = 0x08; COLOR0 = 0x0C; COLOR4 = 0x10; PADDL0 = 0x11
XITVBL = 0xFCB2  # where the real BIOS has its "restore A/X/Y + RTI" VBI exit


# =========================================================================
# Clean Two-Pass 6502C Assembler
# =========================================================================
class Asm6502:
    def __init__(self, org=0xB000):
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

    def pad_to(self, addr, fill=0xFF):
        assert addr >= self.pc, f"pad_to 0x{addr:04X} < PC 0x{self.pc:04X}"
        self.buf.extend(bytes([fill]) * (addr - self.pc))

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            else:
                self.buf.append(v & 0xFF)

    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((len(self.buf), "abs", v))
                self.buf.extend((0, 0))
            else:
                self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))

    def _op(self, op, arg=None, kind=None):
        self.buf.append(op)
        if kind is None:
            return
        if kind == "imm":
            if isinstance(arg, tuple):
                self.fixups.append((len(self.buf), arg[0], arg[1]))
                self.buf.append(0)
            else:
                self.buf.append(arg & 0xFF)
        elif kind == "zp":
            self.buf.append(arg & 0xFF)
        elif kind == "rel":
            self.fixups.append((len(self.buf), "rel", arg))
            self.buf.append(0)
        elif kind == "abs":
            if isinstance(arg, str):
                self.fixups.append((len(self.buf), "abs", arg))
                self.buf.extend((0, 0))
            else:
                self.buf.extend((arg & 0xFF, (arg >> 8) & 0xFF))

    def nop(self): self._op(0xEA)
    def sei(self): self._op(0x78)
    def cli(self): self._op(0x58)
    def cld(self): self._op(0xD8)
    def clc(self): self._op(0x18)
    def sec(self): self._op(0x38)
    def txs(self): self._op(0x9A)
    def tax(self): self._op(0xAA)
    def tay(self): self._op(0xA8)
    def txa(self): self._op(0x8A)
    def tya(self): self._op(0x98)
    def inx(self): self._op(0xE8)
    def iny(self): self._op(0xC8)
    def dex(self): self._op(0xCA)
    def dey(self): self._op(0x88)
    def pha(self): self._op(0x48)
    def pla(self): self._op(0x68)
    def rts(self): self._op(0x60)
    def rti(self): self._op(0x40)
    def asl_a(self): self._op(0x0A)
    def lsr_a(self): self._op(0x4A)
    def rol_a(self): self._op(0x2A)
    def ror_a(self): self._op(0x6A)

    def lda_i(self, v): self._op(0xA9, v, "imm")
    def lda_z(self, a): self._op(0xA5, a, "zp")
    def lda_zx(self, a): self._op(0xB5, a, "zp")
    def lda_a(self, a): self._op(0xAD, a, "abs")
    def lda_ax(self, a): self._op(0xBD, a, "abs")
    def lda_ay(self, a): self._op(0xB9, a, "abs")
    def lda_iy(self, a): self._op(0xB1, a, "zp")
    def ldx_i(self, v): self._op(0xA2, v, "imm")
    def ldx_z(self, a): self._op(0xA6, a, "zp")
    def ldx_a(self, a): self._op(0xAE, a, "abs")
    def ldy_i(self, v): self._op(0xA0, v, "imm")
    def ldy_z(self, a): self._op(0xA4, a, "zp")
    def ldy_a(self, a): self._op(0xAC, a, "abs")
    def sta_z(self, a): self._op(0x85, a, "zp")
    def sta_zx(self, a): self._op(0x95, a, "zp")
    def sta_a(self, a): self._op(0x8D, a, "abs")
    def sta_ax(self, a): self._op(0x9D, a, "abs")
    def sta_ay(self, a): self._op(0x99, a, "abs")
    def sta_iy(self, a): self._op(0x91, a, "zp")
    def stx_z(self, a): self._op(0x86, a, "zp")
    def stx_a(self, a): self._op(0x8E, a, "abs")
    def sty_z(self, a): self._op(0x84, a, "zp")
    def sty_a(self, a): self._op(0x8C, a, "abs")

    def adc_i(self, v): self._op(0x69, v, "imm")
    def adc_z(self, a): self._op(0x65, a, "zp")
    def adc_zx(self, a): self._op(0x75, a, "zp")
    def adc_a(self, a): self._op(0x6D, a, "abs")
    def adc_ax(self, a): self._op(0x7D, a, "abs")
    def sbc_i(self, v): self._op(0xE9, v, "imm")
    def sbc_z(self, a): self._op(0xE5, a, "zp")
    def sbc_a(self, a): self._op(0xED, a, "abs")
    def and_i(self, v): self._op(0x29, v, "imm")
    def and_z(self, a): self._op(0x25, a, "zp")
    def ora_i(self, v): self._op(0x09, v, "imm")
    def ora_z(self, a): self._op(0x05, a, "zp")
    def eor_i(self, v): self._op(0x49, v, "imm")
    def eor_z(self, a): self._op(0x45, a, "zp")
    def cmp_i(self, v): self._op(0xC9, v, "imm")
    def cmp_z(self, a): self._op(0xC5, a, "zp")
    def cmp_a(self, a): self._op(0xCD, a, "abs")
    def cpx_i(self, v): self._op(0xE0, v, "imm")
    def cpy_i(self, v): self._op(0xC0, v, "imm")
    def bit_a(self, a): self._op(0x2C, a, "abs")
    def inc_z(self, a): self._op(0xE6, a, "zp")
    def inc_zx(self, a): self._op(0xF6, a, "zp")
    def inc_a(self, a): self._op(0xEE, a, "abs")
    def dec_z(self, a): self._op(0xC6, a, "zp")
    def dec_zx(self, a): self._op(0xD6, a, "zp")
    def dec_a(self, a): self._op(0xCE, a, "abs")
    def asl_z(self, a): self._op(0x06, a, "zp")
    def lsr_z(self, a): self._op(0x46, a, "zp")

    def bpl(self, t): self._op(0x10, t, "rel")
    def bmi(self, t): self._op(0x30, t, "rel")
    def bvc(self, t): self._op(0x50, t, "rel")
    def bvs(self, t): self._op(0x70, t, "rel")
    def bcc(self, t): self._op(0x90, t, "rel")
    def bcs(self, t): self._op(0xB0, t, "rel")
    def bne(self, t): self._op(0xD0, t, "rel")
    def beq(self, t): self._op(0xF0, t, "rel")
    def jmp(self, a): self._op(0x4C, a, "abs")
    def jmp_ind(self, a): self._op(0x6C, a, "abs")
    def jsr(self, a): self._op(0x20, a, "abs")

    def link(self, size=None):
        for off, kind, tgt in self.fixups:
            assert tgt in self.labels, f"Undefined label {tgt}"
            addr = self.labels[tgt]
            if kind == "abs":
                self.buf[off] = addr & 0xFF
                self.buf[off + 1] = (addr >> 8) & 0xFF
            elif kind == "lo":
                self.buf[off] = addr & 0xFF
            elif kind == "hi":
                self.buf[off] = (addr >> 8) & 0xFF
            elif kind == "rel":
                rel = addr - (self.org + off + 1)
                assert -128 <= rel <= 127, f"rel branch to {tgt} out of range: {rel}"
                self.buf[off] = rel & 0xFF
        if size is not None:
            assert len(self.buf) <= size, f"ROM overflow {len(self.buf)} > {size}"
            self.buf.extend(b"\xFF" * (size - len(self.buf)))
        return bytes(self.buf)


# =========================================================================
# 1. Crisp 4x8 & 8x8 Atari 5200 Internal Screen-Code Fonts (1,024 B each)
# =========================================================================
GLYPHS_3X6 = {
    ' ': ["000","000","000","000","000","000"],
    '!': ["010","010","010","010","000","010"],
    '"': ["101","101","000","000","000","000"],
    '#': ["101","111","101","111","101","000"],
    '$': ["010","111","110","011","111","010"],
    '%': ["101","001","010","100","101","000"],
    '&': ["010","101","010","101","011","000"],
    "'": ["010","010","000","000","000","000"],
    '(': ["001","010","010","010","010","001"],
    ')': ["100","010","010","010","010","100"],
    '*': ["000","101","010","101","000","000"],
    '+': ["000","010","111","010","000","000"],
    ',': ["000","000","000","000","010","100"],
    '-': ["000","000","111","000","000","000"],
    '.': ["000","000","000","000","000","010"],
    '/': ["001","001","010","100","100","000"],
    '0': ["111","101","101","101","101","111"],
    '1': ["010","110","010","010","010","111"],
    '2': ["111","001","111","100","100","111"],
    '3': ["111","001","111","001","001","111"],
    '4': ["101","101","111","001","001","001"],
    '5': ["111","100","111","001","001","111"],
    '6': ["111","100","111","101","101","111"],
    '7': ["111","001","001","010","010","010"],
    '8': ["111","101","111","101","101","111"],
    '9': ["111","101","111","001","001","111"],
    ':': ["000","010","000","000","010","000"],
    ';': ["000","010","000","000","010","100"],
    '<': ["001","010","100","010","001","000"],
    '=': ["000","111","000","111","000","000"],
    '>': ["100","010","001","010","100","000"],
    '?': ["111","001","011","010","000","010"],
    '@': ["111","101","111","100","100","111"],
    'A': ["010","101","111","101","101","101"],
    'B': ["110","101","110","101","101","110"],
    'C': ["011","100","100","100","100","011"],
    'D': ["110","101","101","101","101","110"],
    'E': ["111","100","110","100","100","111"],
    'F': ["111","100","110","100","100","100"],
    'G': ["111","100","101","101","101","111"],
    'H': ["101","101","111","101","101","101"],
    'I': ["111","010","010","010","010","111"],
    'J': ["001","001","001","101","101","010"],
    'K': ["101","101","110","101","101","101"],
    'L': ["100","100","100","100","100","111"],
    'M': ["101","111","111","101","101","101"],
    'N': ["110","101","101","101","101","101"],
    'O': ["111","101","101","101","101","111"],
    'P': ["111","101","111","100","100","100"],
    'Q': ["111","101","101","101","111","001"],
    'R': ["110","101","110","101","101","101"],
    'S': ["011","100","010","001","001","110"],
    'T': ["111","010","010","010","010","010"],
    'U': ["101","101","101","101","101","111"],
    'V': ["101","101","101","101","010","010"],
    'W': ["101","101","101","111","111","101"],
    'X': ["101","101","010","101","101","101"],
    'Y': ["101","101","010","010","010","010"],
    'Z': ["111","001","010","100","100","111"],
    '[': ["110","100","100","100","100","110"],
    '\\':["100","100","010","001","001","000"],
    ']': ["011","001","001","001","001","011"],
    '^': ["010","101","000","000","000","000"],
    '_': ["000","000","000","000","000","111"],
}


def build_atari_fonts():
    font4 = bytearray(1024)
    font8 = bytearray(1024)
    for sc in range(128):
        if sc == 0x3F:
            # Solid block glyph for rainbow bars in Mode 6/7!
            for r in range(8):
                font4[sc * 8 + r] = 0xF0
                font8[sc * 8 + r] = 0xFF
            continue
        if sc < 64:
            ch = chr(sc + 32)
        elif 97 <= sc <= 122:
            ch = chr(sc - 32)
        else:
            ch = ' '
        rows = GLYPHS_3X6.get(ch, GLYPHS_3X6[' '])
        for r in range(6):
            b4 = 0
            b8 = 0
            for c in range(3):
                if rows[r][c] == '1':
                    b4 |= (1 << (7 - c))
                    b8 |= (3 << (6 - c * 2))
            font4[sc * 8 + r + 1] = b4
            font8[sc * 8 + r + 1] = b8
    return bytes(font4), bytes(font8)


def sc_bytes(s, pal=0):
    """Encode ASCII string into Atari Mode 6/7 internal screen codes with 2-bit palette (0..3)."""
    out = []
    mask = (pal & 3) << 6
    for ch in s:
        if ch == '#':
            out.append(mask | 0x3F)  # Solid block
        else:
            c = ord(ch)
            out.append(mask | ((c - 32) if 32 <= c <= 95 else 0))
    return bytes(out)


def sc2_bytes(s, inv=0):
    """Encode ASCII string into Atari Mode 2 internal screen codes."""
    out = []
    mask = 0x80 if inv else 0x00
    for ch in s:
        c = ord(ch)
        out.append(mask | ((c - 32) if 32 <= c <= 95 else 0))
    return bytes(out)


def emit_5200_header(a, title, year="82", start_lbl="start"):
    """Write authentic Atari 5200 cartridge header ($BFE8-$BFFF)."""
    a.pad_to(0xBFE8, fill=0xFF)
    t = title.upper().center(20)[:20]
    a.db(sc_bytes(t, pal=0))      # $BFE8-$BFFB: 20-byte title
    a.db(ord(year[0]) - 32, ord(year[1]) - 32)  # $BFFC-$BFFD: year
    a.dw(start_lbl)               # $BFFE-$BFFF: Cartridge start vector!


def emit_common_6502_helpers(a, z_vbi=0x02, z_ptr=0x40, z_tmp=0x42):
    """Reusable Atari 5200 6502 helpers: wait_vbi, put_hud2, mode_e_plot."""
    # wait_vbi: wait for RTCLOK ($02) to advance
    a.label("wait_vbi")
    a.lda_z(z_vbi)
    a.label("wv_lp")
    a.cmp_z(z_vbi)
    a.beq("wv_lp")
    a.rts()

    # put_dec2: A = 0..99, X = offset in HUD ($0400+X), Y = palette mask (0x00/0x40/0x80/0xC0)
    a.label("put_dec2")
    a.sty_z(z_tmp)
    a.ldy_i(0)
    a.label("pd2_lp")
    a.cmp_i(10)
    a.bcc("pd2_ok")
    a.sec(); a.sbc_i(10); a.iny(); a.bne("pd2_lp")
    a.label("pd2_ok")
    a.pha()
    a.tya(); a.clc(); a.adc_i(0x10); a.ora_z(z_tmp); a.sta_ax(0x0400)
    a.inx()
    a.pla(); a.clc(); a.adc_i(0x10); a.ora_z(z_tmp); a.sta_ax(0x0400)
    a.rts()

    # clear_pmg: zeroes $1800..$1FFF (single-line PMG buffer @ PMBASE=$18)
    a.label("clear_pmg")
    a.lda_i(0); a.sta_z(z_ptr)
    a.lda_i(0x18); a.sta_z(z_ptr + 1)
    a.ldx_i(8); a.ldy_i(0); a.lda_i(0)
    a.label("cpm_lp")
    a.sta_iy(z_ptr); a.iny(); a.bne("cpm_lp")
    a.inc_z(z_ptr + 1); a.dex(); a.bne("cpm_lp")
    a.rts()


# =========================================================================
# 2. Clean-Room Open Atari 5200 BIOS ($F000-$FFFF, 4 KiB)
# =========================================================================
def build_a5200_bios():
    a = Asm6502(0xF000)

    Z_RTCLOK = 0x02
    Z_DLI    = 0x03
    Z_SFX    = 0x04
    Z_PREV   = 0x05
    Z_PX     = 0x06
    Z_PY     = 0x07
    Z_PTR    = 0x10

    a.label("reset")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()

    # Clear zero page + RAM $0000-$07FF
    a.lda_i(0); a.tax()
    a.label("rz_lp")
    a.sta_zx(0x00); a.sta_ax(0x0200); a.sta_ax(0x0300)
    a.sta_ax(0x0400); a.sta_ax(0x0500); a.sta_ax(0x0600); a.sta_ax(0x0700)
    a.inx(); a.bne("rz_lp")

    # Initialize default Atari 5200 RAM vectors ($0200-$0209)
    a.lda_i(("lo", "def_irq")); a.sta_a(VIMIRQ)
    a.lda_i(("hi", "def_irq")); a.sta_a(VIMIRQ + 1)
    a.lda_i(("lo", "sys_vbi")); a.sta_a(VVBLKI)
    a.lda_i(("hi", "sys_vbi")); a.sta_a(VVBLKI + 1)
    a.lda_i(("lo", "xitvbl")); a.sta_a(VVBLKD)
    a.lda_i(("hi", "xitvbl")); a.sta_a(VVBLKD + 1)
    a.lda_i(("lo", "def_dli")); a.sta_a(VDSLST)
    a.lda_i(("hi", "def_dli")); a.sta_a(VDSLST + 1)
    a.lda_i(("lo", "xitvbl")); a.sta_a(VKYBDI)   # default keypad handler: just return
    a.lda_i(("hi", "xitvbl")); a.sta_a(VKYBDI + 1)

    # Silence POKEY, keypad IRQ off (POKMSK = 0 from the clear), ANTIC DMA off
    a.lda_i(0); a.sta_a(DMACTL); a.sta_a(NMIEN); a.sta_a(AUDCTL); a.sta_a(IRQEN)
    a.sta_a(AUDC1); a.sta_a(AUDC2); a.sta_a(AUDC3); a.sta_a(AUDC4)
    a.lda_i(0x04); a.sta_a(CONSOL)  # Select controller port 0 + enable mux
    a.lda_i(0x02); a.sta_a(SKCTL); a.sta_a(CHACTL)  # keypad scan on; inverse video for bit-7 chars
    a.lda_i(0xF8); a.sta_a(CHBASE)  # BIOS character set at $F800

    # Atari 5200 Cartridge Autodetect ($BFFE/$BFFF in $4000..$BFFF); VBI on (shadow copy) first
    a.lda_a(0xBFFF)
    a.cmp_i(0x40); a.bcc("bios_screen")
    a.cmp_i(0xC0); a.bcs("bios_screen")
    a.lda_i(0x40); a.sta_a(NMIEN)
    a.jmp_ind(0xBFFE)

    # ---- Iconic 1982 Atari 5200 SuperSystem Rainbow BIOS & Live Analog Console ----
    a.label("bios_screen")
    # Copy Display List to $0300
    a.ldx_i(0)
    a.label("bdl_cp")
    a.lda_ax("bios_dlist"); a.sta_ax(0x0300)
    a.inx(); a.cpx_i(32); a.bcc("bdl_cp")

    # Copy Mode 6/7 rainbow title & status screen to $0400 (20 cols x 14 rows = 280 B)
    a.lda_i(("lo", "bios_scr")); a.sta_z(Z_PTR)
    a.lda_i(("hi", "bios_scr")); a.sta_z(Z_PTR + 1)
    a.lda_i(0x00); a.sta_z(Z_PTR + 2)
    a.lda_i(0x04); a.sta_z(Z_PTR + 3)
    a.ldx_i(2)
    a.label("bscr_p")
    a.ldy_i(0)
    a.label("bscr_b")
    a.lda_iy(Z_PTR); a.sta_iy(Z_PTR + 2)
    a.iny(); a.bne("bscr_b")
    a.inc_z(Z_PTR + 1); a.inc_z(Z_PTR + 3)
    a.dex(); a.bne("bscr_p")

    # Clear PMG at $1800-$1FFF and enable Player 0 analog crosshair!
    a.lda_i(0); a.sta_z(Z_PTR); a.lda_i(0x18); a.sta_z(Z_PTR + 1)
    a.ldx_i(8); a.ldy_i(0); a.lda_i(0)
    a.label("bpm_clr")
    a.sta_iy(Z_PTR); a.iny(); a.bne("bpm_clr")
    a.inc_z(Z_PTR + 1); a.dex(); a.bne("bpm_clr")

    # Install BIOS DLI (rainbow stripes!) & VBI
    a.lda_i(("lo", "bios_dli")); a.sta_a(VDSLST)
    a.lda_i(("hi", "bios_dli")); a.sta_a(VDSLST + 1)
    a.lda_i(("lo", "bios_vbi")); a.sta_a(VVBLKI)
    a.lda_i(("hi", "bios_vbi")); a.sta_a(VVBLKI + 1)

    # Configure GTIA + ANTIC + PMG
    a.lda_i(0x00); a.sta_a(COLBK)
    a.lda_i(0x46); a.sta_a(COLPF0)  # Red
    a.lda_i(0x1E); a.sta_a(COLPF1)  # Gold
    a.lda_i(0x8C); a.sta_a(COLPF2)  # Sky Blue
    a.lda_i(0xC8); a.sta_a(COLPF3)  # Bright Green
    a.lda_i(0x0E); a.sta_a(COLPM0)  # White analog crosshair!
    a.lda_i(0x00); a.sta_a(SIZEP0)
    a.lda_i(0x18); a.sta_a(PMBASE)
    a.lda_i(0x03); a.sta_a(GRACTL)
    a.lda_i(0x00); a.sta_a(DLISTL); a.lda_i(0x03); a.sta_a(DLISTH)
    a.lda_i(0x3E); a.sta_a(DMACTL)  # Playfield + single-line PMG!
    a.lda_i(0xC0); a.sta_a(NMIEN)   # Enable DLI + VBI!

    # Boot 4-channel POKEY SuperSystem Fanfare chord!
    a.lda_i(121); a.sta_a(AUDF1); a.lda_i(0xAA); a.sta_a(AUDC1)
    a.lda_i(96);  a.sta_a(AUDF2); a.lda_i(0xA9); a.sta_a(AUDC2)
    a.lda_i(80);  a.sta_a(AUDF3); a.lda_i(0xA8); a.sta_a(AUDC3)
    a.lda_i(28);  a.sta_z(Z_SFX)
    a.lda_i(132); a.sta_z(Z_PY)

    # ---- Interactive 60 Hz BIOS Loop ----
    a.label("bios_loop")
    a.lda_z(Z_RTCLOK)
    a.label("bl_wait")
    a.cmp_z(Z_RTCLOK); a.beq("bl_wait")

    # Decay fanfare / chime
    a.lda_z(Z_SFX); a.beq("bl_stick")
    a.dec_z(Z_SFX); a.bne("bl_stick")
    a.lda_i(0); a.sta_a(AUDC1); a.sta_a(AUDC2); a.sta_a(AUDC3)

    # Read live POT0 / POT1 analog stick & move GTIA Player 0 crosshair!
    a.label("bl_stick")
    # Erase old crosshair in $1C00 + Z_PY
    a.ldx_z(Z_PY); a.lda_i(0)
    for dy in range(7):
        a.sta_ax(0x1C00 + dy)
    # Map POT0 ($10..$D4) -> HPOSP0 (56..196)
    a.lda_a(POT0); a.lsr_a(); a.clc(); a.adc_i(70); a.sta_a(HPOSP0)
    # Map POT1 ($10..$D4) -> Y inside open target arena rows 12..14 (y=130..146 in PMG $1C00)
    a.lda_a(POT1); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.clc(); a.adc_i(124); a.sta_z(Z_PY)
    a.tax()
    a.lda_i(0x10); a.sta_ax(0x1C00)
    a.lda_i(0x10); a.sta_ax(0x1C01)
    a.lda_i(0x38); a.sta_ax(0x1C02)
    a.lda_i(0xFE); a.sta_ax(0x1C03)
    a.lda_i(0x38); a.sta_ax(0x1C04)
    a.lda_i(0x10); a.sta_ax(0x1C05)
    a.lda_i(0x10); a.sta_ax(0x1C06)

    # Print live POT0 & POT1 hex values on row 9 ($0400 + 180)
    a.lda_a(POT0); a.ldx_i(185); a.jsr("bios_hex")
    a.lda_a(POT1); a.ldx_i(195); a.jsr("bios_hex")

    # Fire button (TRIG0 active-LOW) -> POKEY chord chime!
    a.lda_a(TRIG0); a.and_i(1); a.bne("bl_rel")
    a.lda_z(Z_PREV); a.bne("bl_done")
    a.lda_i(1); a.sta_z(Z_PREV)
    a.lda_i(72); a.sta_a(AUDF1); a.lda_i(0xAC); a.sta_a(AUDC1)
    a.lda_i(54); a.sta_a(AUDF2); a.lda_i(0xAA); a.sta_a(AUDC2)
    a.lda_i(14); a.sta_z(Z_SFX)
    a.jmp("bl_done")
    a.label("bl_rel")
    a.lda_i(0); a.sta_z(Z_PREV)
    a.label("bl_done")
    a.jmp("bios_loop")

    # bios_hex: prints A as 2 hex digits at $0400+X (Gold pal=1)
    a.label("bios_hex")
    a.pha(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a()
    a.jsr("bh_nib"); a.sta_ax(0x0400); a.inx()
    a.pla(); a.and_i(0x0F)
    a.jsr("bh_nib"); a.sta_ax(0x0400); a.rts()
    a.label("bh_nib")
    a.cmp_i(10); a.bcc("bh_d")
    a.clc(); a.adc_i(0x21 - 10); a.ora_i(0x40); a.rts()
    a.label("bh_d")
    a.clc(); a.adc_i(0x10); a.ora_i(0x40); a.rts()

    # ---- BIOS DLI: cycles vibrant Atari 5200 rainbow stripes! ----
    a.label("bios_dli")
    a.pha(); a.txa(); a.pha()
    a.ldx_z(Z_DLI)
    a.lda_ax("bios_rb_col"); a.sta_a(WSYNC); a.sta_a(COLPF0)
    a.inx(); a.stx_z(Z_DLI)
    a.pla(); a.tax(); a.pla(); a.rti()

    # VVBLKI handlers are entered with A/X/Y already pushed and leave through VVBLKD
    a.label("bios_vbi")
    a.inc_z(Z_RTCLOK)
    a.lda_i(0); a.sta_z(Z_DLI)
    a.lda_i(0x46); a.sta_a(COLPF0)
    a.jmp_ind(VVBLKD)

    a.label("bios_rb_col")
    a.db(0x38, 0x1E, 0xC8, 0x8A, 0x6A, 0x88)  # Orange, Gold, Green, Sky, Purple, Blue

    a.label("bios_dlist")
    # 24 blank + Mode 7 title (16) + 5x Mode 6 rainbow stripes w/ DLI (40) + 9x Mode 6 info (72) + blank
    a.db(0x70, 0x70, 0x70)
    a.db(0x47, 0x00, 0x04)  # Row 0: Mode 7 LMS $0400 ("ATARI 5200")
    a.db(0x86)              # Row 1: Mode 6 + DLI #0 -> Orange
    a.db(0x86)              # Row 2: Mode 6 + DLI #1 -> Gold
    a.db(0x86)              # Row 3: Mode 6 + DLI #2 -> Green
    a.db(0x86)              # Row 4: Mode 6 + DLI #3 -> Sky Blue
    a.db(0x86)              # Row 5: Mode 6 + DLI #4 -> Purple
    a.db(0x86)              # Row 6: Mode 6 + DLI #5 -> Blue
    a.db(0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06)  # Rows 7..16
    a.db(0x41, 0x00, 0x03)  # JVB $0300

    a.label("bios_body_end")

    # ---- System part at the real BIOS's addresses: $F800-$FBFF is left for the
    # character set (main.c uploads a5200_font8 there), XITVBL sits at $FCB2. ----
    a.pad_to(XITVBL)
    a.label("xitvbl")
    a.pla(); a.tay(); a.pla(); a.tax(); a.pla(); a.rti()

    # NMI: DLI -> (VDSLST) with nothing saved; VBI -> save A/X/Y, NMIRES, (VVBLKI)
    a.label("nmi_vec")
    a.bit_a(NMIST); a.bpl("nmi_vbi")
    a.jmp_ind(VDSLST)
    a.label("nmi_vbi")
    a.pha(); a.txa(); a.pha(); a.tya(); a.pha()
    a.sta_a(NMIRES)
    a.jmp_ind(VVBLKI)

    # Default immediate VBI: clock, shadow registers -> hardware, pots -> PADDL0-7,
    # then the deferred vector (default XITVBL). CRITIC != 0 skips everything but the clock.
    a.label("sys_vbi")
    a.inc_z(RTCLOKL); a.bne("sv_clk")
    a.inc_z(RTCLOKH)
    a.label("sv_clk")
    a.lda_z(CRITIC); a.bne("xitvbl")
    a.lda_z(SDLSTL); a.sta_a(DLISTL)
    a.lda_z(SDLSTH); a.sta_a(DLISTH)
    a.lda_z(SDMCTL); a.sta_a(DMACTL)
    a.ldx_i(3)
    a.label("sv_pm")
    a.lda_zx(PCOLR0); a.sta_ax(COLPM0); a.dex(); a.bpl("sv_pm")
    a.ldx_i(4)
    a.label("sv_pf")
    a.lda_zx(COLOR0); a.sta_ax(COLPF0); a.dex(); a.bpl("sv_pf")
    a.ldx_i(7)
    a.label("sv_pot")
    a.lda_ax(POT0); a.sta_zx(PADDL0); a.dex(); a.bpl("sv_pot")
    a.sta_a(POTGO)
    a.jmp_ind(VVBLKD)

    # IRQ: (VIMIRQ). Default handler saves A/X/Y, acknowledges the pending POKEY IRQ by
    # clearing its IRQEN bit and restoring POKMSK, and runs (VKYBDI) for the keypad.
    a.label("irq_vec")
    a.jmp_ind(VIMIRQ)
    a.label("def_irq")
    a.pha(); a.txa(); a.pha(); a.tya(); a.pha()
    a.lda_a(IRQST); a.and_i(0x40); a.bne("di_other")
    a.lda_z(POKMSK); a.and_i(0xBF); a.sta_a(IRQEN)
    a.lda_z(POKMSK); a.sta_a(IRQEN)
    a.jmp_ind(VKYBDI)
    a.label("di_other")
    a.lda_i(0); a.sta_a(IRQEN)
    a.lda_z(POKMSK); a.sta_a(IRQEN)
    a.jmp("xitvbl")
    a.label("def_dli")
    a.rti()

    a.label("bios_scr")
    # 20 chars/row (pal 0=COLPF0 DLI rainbow!, pal 1=Gold, pal 2=Sky Blue, pal 3=Green)
    a.db(sc_bytes("  ATARI  5200  82   ", 1))  # Row 0 (Mode 7 big!)
    a.db(sc_bytes("####################", 0))  # Row 1 Red
    a.db(sc_bytes("####################", 0))  # Row 2 Orange
    a.db(sc_bytes("  SUPERSYSTEM 1982  ", 1))  # Row 3
    a.db(sc_bytes("####################", 0))  # Row 4 Green
    a.db(sc_bytes("####################", 0))  # Row 5 Sky Blue
    a.db(sc_bytes(" 6502C 1.79M  16KB  ", 2))  # Row 6
    a.db(sc_bytes(" ANTIC  GTIA  POKEY ", 3))  # Row 7
    a.db(sc_bytes("                    ", 0))  # Row 8
    a.db(sc_bytes("POT0:72   POT1:72   ", 2))  # Row 9 (live hex!)
    a.db(sc_bytes("                    ", 0))  # Row 10
    a.db(sc_bytes("  ANALOG TARGET:    ", 1))  # Row 11
    a.db(sc_bytes("                    ", 0))  # Row 12
    a.db(sc_bytes("                    ", 0))  # Row 13
    a.db(sc_bytes("                    ", 0))  # Row 14
    a.db(sc_bytes("A:POKEY  SEL:GAMES  ", 3))  # Row 15
    a.db(sc_bytes("                    ", 0))  # Row 16
    a.label("bios_sys_end")

    a.pad_to(0xFFFA, fill=0xFF)
    a.dw("nmi_vec", "reset", "irq_vec")
    img = a.link(size=4096)
    # Pieces main.c uploads: body ($F000..), system part (XITVBL..), 6-byte vector tail
    body_end = a.labels["bios_body_end"] - 0xF000
    sys_off = a.labels["xitvbl"] - 0xF000
    sys_end = a.labels["bios_sys_end"] - 0xF000
    assert body_end <= 0x800 and all(b == 0xFF for b in img[body_end:sys_off])
    return img, body_end, sys_off, sys_end


# =========================================================================
# 3. SBREAK.A52 — Super Breakout 5200 (1982 Pack-In Cartridge!)
#    - 6-Row Rainbow Brick Wall powered by REAL ANTIC DLI NMIs!
#    - Smooth Analog POT0 Paddle (GTIA Player 0) + Ball (GTIA Player 1)
#    - Authentic 4-channel POKEY chimes & progressive speed!
# =========================================================================
def build_super_breakout():
    a = Asm6502(0xB000)

    Z_VBI   = 0x02
    Z_DLI   = 0x03
    Z_PX    = 0x10  # Paddle X (12..132)
    Z_BX    = 0x11  # Ball X (4..155)
    Z_BY    = 0x12  # Ball Y (16..186)
    Z_BDX   = 0x13  # Signed dX (-2..+2)
    Z_BDY   = 0x14  # Signed dY (-2..+2)
    Z_SCORE = 0x15
    Z_BALLS = 0x16
    Z_SFX   = 0x17
    Z_LEFT  = 0x18  # Remaining bricks
    Z_OLDY  = 0x19
    Z_PTR   = 0x40
    Z_TMP   = 0x42
    Z_ROW   = 0x44
    Z_COL   = 0x45

    a.label("start")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()
    a.lda_i(0); a.sta_a(DMACTL); a.sta_a(NMIEN); a.sta_a(AUDCTL)
    a.sta_a(AUDC1); a.sta_a(AUDC2); a.sta_a(AUDC3); a.sta_a(AUDC4)

    # Clear HUD ($0400) + Mode E framebuffer ($2000..$3BFF = 7,168 B)
    a.jsr("clear_pmg")
    a.lda_i(0x00); a.sta_z(Z_PTR); a.lda_i(0x20); a.sta_z(Z_PTR + 1)
    a.ldx_i(28); a.ldy_i(0); a.lda_i(0)
    a.label("sb_clfb")
    a.sta_iy(Z_PTR); a.iny(); a.bne("sb_clfb")
    a.inc_z(Z_PTR + 1); a.dex(); a.bne("sb_clfb")

    # Build Display List at $0300:
    #   24 blank + 2x Mode 6 HUD ($0400, 16px) + 176x Mode E ($2000, 176px)
    #   With DLI bit 7 ($80) placed right before each of the 6 brick bands (rows y=16,24,32,40,48,56)!
    a.lda_i(0x00); a.sta_z(Z_PTR); a.lda_i(0x03); a.sta_z(Z_PTR + 1)
    a.ldy_i(0)
    def dl_emit(b):
        a.lda_i(b); a.sta_iy(Z_PTR); a.iny()
    dl_emit(0x70); dl_emit(0x70); dl_emit(0x70)
    dl_emit(0x46); dl_emit(0x00); dl_emit(0x04)  # HUD row 0 (y=0..7)
    dl_emit(0x86)                                # HUD row 1 (y=8..15) + DLI #0 -> Red bricks!
    # Mode E LMS $2000 (176 scanlines: 0..175 -> screen y=16..191)
    dl_emit(0x4E); dl_emit(0x00); dl_emit(0x20)
    a.ldx_i(1)  # line index 1..175
    a.label("sb_dl_lp")
    # Put DLI bit on lines 15, 23, 31, 39, 47, 55 so brick rows 0..5 each get their own rainbow color!
    a.lda_i(0x0E)
    a.cpx_i(15); a.beq("sb_dl_dli")
    a.cpx_i(23); a.beq("sb_dl_dli")
    a.cpx_i(31); a.beq("sb_dl_dli")
    a.cpx_i(39); a.beq("sb_dl_dli")
    a.cpx_i(47); a.beq("sb_dl_dli")
    a.cpx_i(55); a.beq("sb_dl_dli")
    a.bne("sb_dl_st")
    a.label("sb_dl_dli")
    a.lda_i(0x8E)
    a.label("sb_dl_st")
    a.sta_iy(Z_PTR); a.iny()
    a.bne("sb_dl_nh"); a.inc_z(Z_PTR + 1)
    a.label("sb_dl_nh")
    a.inx(); a.cpx_i(176); a.bcc("sb_dl_lp")
    # JVB $0300
    a.lda_i(0x41); a.sta_iy(Z_PTR); a.iny()
    a.bne("sb_dl_nh2"); a.inc_z(Z_PTR + 1)
    a.label("sb_dl_nh2")
    a.lda_i(0x00); a.sta_iy(Z_PTR); a.iny()
    a.bne("sb_dl_nh3"); a.inc_z(Z_PTR + 1)
    a.label("sb_dl_nh3")
    a.lda_i(0x03); a.sta_iy(Z_PTR)

    # Copy HUD text to $0400 (40 bytes = 2 Mode 6 rows)
    a.ldx_i(0)
    a.label("sb_hudcp")
    a.lda_ax("sb_hud_txt"); a.sta_ax(0x0400)
    a.inx(); a.cpx_i(40); a.bcc("sb_hudcp")

    # Draw side borders (col 0 & col 39 = color 2 Sky Blue, top wall lines 0..3 = color 2)
    a.jsr("sb_draw_walls")
    a.jsr("sb_fill_bricks")

    # Draw Player 0 Paddle at Y=174 (y=174..177 in $1C00+32+174 = $1CCE..$1CD1)
    a.lda_i(0xFF)
    a.sta_a(0x1CCE); a.sta_a(0x1CCF); a.sta_a(0x1CD0); a.sta_a(0x1CD1)

    # Init game state
    a.lda_i(72); a.sta_z(Z_PX)
    a.lda_i(80); a.sta_z(Z_BX)
    a.lda_i(110); a.sta_z(Z_BY); a.sta_z(Z_OLDY)
    a.lda_i(1); a.sta_z(Z_BDX)
    a.lda_i(0xFE); a.sta_z(Z_BDY)  # Moving up -2 px/frame!
    a.lda_i(0); a.sta_z(Z_SCORE); a.sta_z(Z_SFX)
    a.lda_i(3); a.sta_z(Z_BALLS)

    # Install DLI + VBI vectors
    a.lda_i(("lo", "sb_dli")); a.sta_a(VDSLST)
    a.lda_i(("hi", "sb_dli")); a.sta_a(VDSLST + 1)
    a.lda_i(("lo", "sb_vbi")); a.sta_a(VVBLKI)
    a.lda_i(("hi", "sb_vbi")); a.sta_a(VVBLKI + 1)

    # GTIA + ANTIC setup
    a.lda_i(0x00); a.sta_a(COLBK)
    a.lda_i(0x1E); a.sta_a(COLPF0)  # HUD Gold
    a.lda_i(0x0E); a.sta_a(COLPF1)  # HUD White / brick highlight
    a.lda_i(0x8C); a.sta_a(COLPF2)  # Walls Sky Blue
    a.lda_i(0xC8); a.sta_a(COLPF3)  # HUD Green
    a.lda_i(0x8E); a.sta_a(COLPM0)  # Player 0 Paddle: Bright Sky Blue
    a.lda_i(0x1E); a.sta_a(COLPM1)  # Player 1 Ball: Bright Gold/White
    a.lda_i(0x01); a.sta_a(SIZEP0)  # Double-width 16px paddle!
    a.lda_i(0x00); a.sta_a(SIZEP1)
    a.lda_i(0x18); a.sta_a(PMBASE)
    a.lda_i(0x03); a.sta_a(GRACTL)
    a.lda_i(0x00); a.sta_a(DLISTL); a.lda_i(0x03); a.sta_a(DLISTH)
    a.lda_i(0x3E); a.sta_a(DMACTL)
    a.lda_i(0xC0); a.sta_a(NMIEN)   # DLI + VBI!

    # Launch chime
    a.lda_i(80); a.sta_a(AUDF1); a.lda_i(0xAA); a.sta_a(AUDC1)
    a.lda_i(10); a.sta_z(Z_SFX)
    a.jsr("sb_upd_hud")

    # ---- Main 60 Hz Loop ----
    a.label("sb_loop")
    a.jsr("wait_vbi")

    # SFX decay + gentle rhythmic POKEY bass pulse
    a.lda_z(Z_SFX); a.beq("sb_mus")
    a.dec_z(Z_SFX); a.bne("sb_mus")
    a.lda_i(0); a.sta_a(AUDC1)
    a.label("sb_mus")
    a.lda_z(Z_VBI); a.and_i(0x1F); a.bne("sb_pad")
    a.lda_z(Z_VBI); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.and_i(3); a.tax()
    a.lda_ax("sb_bass"); a.sta_a(AUDF2); a.lda_i(0xA4); a.sta_a(AUDC2)

    # Read authentic Atari 5200 Analog Paddle POT0 ($E800: $10..$D4, center $72)!
    a.label("sb_pad")
    a.lda_a(POT0)
    a.cmp_i(0x66); a.bcs("sb_pr")
    # Analog Left -> move paddle left smoothly (speed 3!)
    a.lda_z(Z_PX); a.sec(); a.sbc_i(3); a.cmp_i(8); a.bcs("sb_plok"); a.lda_i(8)
    a.label("sb_plok"); a.sta_z(Z_PX); a.jmp("sb_ppos")
    a.label("sb_pr")
    a.cmp_i(0x7E); a.bcc("sb_ppos")
    # Analog Right -> move paddle right
    a.lda_z(Z_PX); a.clc(); a.adc_i(3); a.cmp_i(136); a.bcc("sb_prok"); a.lda_i(136)
    a.label("sb_prok"); a.sta_z(Z_PX)
    a.label("sb_ppos")
    a.lda_z(Z_PX); a.clc(); a.adc_i(48); a.sta_a(HPOSP0)

    # Move Ball X
    a.lda_z(Z_BX); a.clc(); a.adc_z(Z_BDX); a.sta_z(Z_BX)
    a.cmp_i(6); a.bcs("sb_rx")
    a.lda_i(6); a.sta_z(Z_BX)
    a.lda_i(0); a.sec(); a.sbc_z(Z_BDX); a.sta_z(Z_BDX)
    a.jsr("sb_boop")
    a.label("sb_rx")
    a.lda_z(Z_BX); a.cmp_i(150); a.bcc("sb_my")
    a.lda_i(150); a.sta_z(Z_BX)
    a.lda_i(0); a.sec(); a.sbc_z(Z_BDX); a.sta_z(Z_BDX)
    a.jsr("sb_boop")

    # Move Ball Y (screen y: 20..186)
    a.label("sb_my")
    a.lda_z(Z_BY); a.clc(); a.adc_z(Z_BDY); a.sta_z(Z_BY)
    a.cmp_i(22); a.bcs("sb_chk_brk")
    a.lda_i(22); a.sta_z(Z_BY)
    a.lda_i(2); a.sta_z(Z_BDY)
    a.jsr("sb_boop")

    # Check Brick Hit (Mode E brick rows at screen y = 24..71 -> 6 rows x 8 px)
    a.label("sb_chk_brk")
    a.lda_z(Z_BY); a.cmp_i(24); a.bcc("sb_chk_pad")
    a.cmp_i(72); a.bcs("sb_chk_pad")
    a.sec(); a.sbc_i(24); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.sta_z(Z_ROW)  # 0..5
    # Column 0..17 (each brick is 2 bytes = 8px wide, starting at byte 2 = x=8)
    a.lda_z(Z_BX); a.cmp_i(8); a.bcc("sb_chk_pad")
    a.cmp_i(152); a.bcs("sb_chk_pad")
    a.sec(); a.sbc_i(8); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.sta_z(Z_COL)  # 0..17
    # Check brick table at $0500 + row*20 + col
    a.lda_z(Z_ROW); a.asl_a(); a.asl_a(); a.sta_z(Z_TMP)  # 4r
    a.asl_a(); a.asl_a(); a.clc(); a.adc_z(Z_TMP)         # 20r
    a.clc(); a.adc_z(Z_COL); a.tax()
    a.lda_ax(0x0500); a.beq("sb_chk_pad")
    # SMASH BRICK!
    a.lda_i(0); a.sta_ax(0x0500)
    a.jsr("sb_erase_brick")
    a.lda_i(0); a.sec(); a.sbc_z(Z_BDY); a.sta_z(Z_BDY)
    a.inc_z(Z_SCORE)
    a.jsr("sb_upd_hud")
    # Row-pitched POKEY brick shatter chime!
    a.ldx_z(Z_ROW); a.lda_ax("sb_tones"); a.sta_a(AUDF1)
    a.lda_i(0xAC); a.sta_a(AUDC1); a.lda_i(7); a.sta_z(Z_SFX)
    a.dec_z(Z_LEFT); a.bne("sb_chk_pad")
    a.jsr("sb_fill_bricks")

    # Check Paddle Bounce (y = 169..177)
    a.label("sb_chk_pad")
    a.lda_z(Z_BDY); a.bpl("sb_cp_dn"); a.jmp("sb_draw_b")
    a.label("sb_cp_dn")
    a.lda_z(Z_BY); a.cmp_i(169); a.bcs("sb_cp_in"); a.jmp("sb_draw_b")
    a.label("sb_cp_in")
    a.cmp_i(178); a.bcs("sb_miss")
    a.lda_z(Z_BX); a.clc(); a.adc_i(3)
    a.cmp_z(Z_PX); a.bcc("sb_to_db")
    a.lda_z(Z_PX); a.clc(); a.adc_i(17)
    a.cmp_z(Z_BX); a.bcc("sb_to_db")
    # Hit paddle! Angle based on hit offset
    a.lda_i(0xFE); a.sta_z(Z_BDY)
    a.lda_z(Z_BX); a.sec(); a.sbc_z(Z_PX)
    a.cmp_i(6); a.bcs("sb_pa2")
    a.lda_i(0xFE); a.sta_z(Z_BDX); a.jmp("sb_psfx")
    a.label("sb_pa2")
    a.cmp_i(11); a.bcs("sb_pa3")
    a.lda_i(0xFF); a.sta_z(Z_BDX); a.jmp("sb_psfx")
    a.label("sb_pa3")
    a.lda_i(2); a.sta_z(Z_BDX)
    a.label("sb_psfx")
    a.lda_i(110); a.sta_a(AUDF1); a.lda_i(0xAB); a.sta_a(AUDC1)
    a.lda_i(6); a.sta_z(Z_SFX)
    a.label("sb_to_db"); a.jmp("sb_draw_b")

    # Missed ball at bottom
    a.label("sb_miss")
    a.lda_z(Z_BY); a.cmp_i(187); a.bcc("sb_draw_b")
    a.lda_i(80); a.sta_z(Z_BX); a.lda_i(110); a.sta_z(Z_BY)
    a.lda_i(0xFE); a.sta_z(Z_BDY)
    a.dec_z(Z_BALLS); a.bne("sb_mb_ok")
    a.lda_i(3); a.sta_z(Z_BALLS); a.lda_i(0); a.sta_z(Z_SCORE)
    a.jsr("sb_fill_bricks")
    a.label("sb_mb_ok")
    a.jsr("sb_upd_hud")
    a.lda_i(180); a.sta_a(AUDF1); a.lda_i(0x8C); a.sta_a(AUDC1)
    a.lda_i(16); a.sta_z(Z_SFX)

    # Draw Player 1 Ball at (Z_BX, Z_BY) in $1D00 + 32 + y
    a.label("sb_draw_b")
    a.ldx_z(Z_OLDY); a.lda_i(0)
    a.sta_ax(0x1D20); a.sta_ax(0x1D21); a.sta_ax(0x1D22); a.sta_ax(0x1D23)
    a.ldx_z(Z_BY); a.stx_z(Z_OLDY)
    a.lda_i(0x70); a.sta_ax(0x1D20)
    a.lda_i(0xF8); a.sta_ax(0x1D21)
    a.lda_i(0xF8); a.sta_ax(0x1D22)
    a.lda_i(0x70); a.sta_ax(0x1D23)
    a.lda_z(Z_BX); a.clc(); a.adc_i(48); a.sta_a(HPOSP1)
    a.jmp("sb_loop")

    # ---- Subroutines ----
    a.label("sb_boop")
    a.lda_i(140); a.sta_a(AUDF1); a.lda_i(0xAA); a.sta_a(AUDC1)
    a.lda_i(4); a.sta_z(Z_SFX); a.rts()

    a.label("sb_upd_hud")
    a.lda_z(Z_SCORE); a.ldx_i(6); a.ldy_i(0x40); a.jsr("put_dec2")
    a.lda_z(Z_BALLS); a.clc(); a.adc_i(0x10); a.ora_i(0xC0); a.sta_a(0x0400 + 19)
    a.rts()

    # Draw side & top playfield walls in Mode E ($2000, 40 B/row, 176 rows)
    a.label("sb_draw_walls")
    # Top 4 rows (y=0..3) solid Color 3 (0xFF -> COLPF2 Sky Blue)
    a.ldx_i(0); a.lda_i(0xFF)
    a.label("sdw_t")
    a.sta_ax(0x2000); a.sta_ax(0x2028); a.sta_ax(0x2050); a.sta_ax(0x2078)
    a.inx(); a.cpx_i(40); a.bcc("sdw_t")
    # Left & Right walls on all 176 rows
    a.lda_i(0x00); a.sta_z(Z_PTR); a.lda_i(0x20); a.sta_z(Z_PTR + 1)
    a.ldx_i(176)
    a.label("sdw_lr")
    a.ldy_i(0); a.lda_i(0xFF); a.sta_iy(Z_PTR)
    a.ldy_i(39); a.lda_i(0xFF); a.sta_iy(Z_PTR)
    a.lda_z(Z_PTR); a.clc(); a.adc_i(40); a.sta_z(Z_PTR)
    a.bcc("sdw_nc"); a.inc_z(Z_PTR + 1)
    a.label("sdw_nc")
    a.dex(); a.bne("sdw_lr")
    a.rts()

    # Fill 6 rainbow rows x 18 bricks (at Mode E y = 8..55, i.e. screen y = 24..71)
    a.label("sb_fill_bricks")
    a.lda_i(108); a.sta_z(Z_LEFT)
    a.lda_i(0); a.sta_z(Z_ROW)
    a.label("sfb_r")
    a.lda_i(0); a.sta_z(Z_COL)
    a.label("sfb_c")
    # Set brick alive in $0500 + row*20 + col
    a.lda_z(Z_ROW); a.asl_a(); a.asl_a(); a.sta_z(Z_TMP)
    a.asl_a(); a.asl_a(); a.clc(); a.adc_z(Z_TMP)
    a.clc(); a.adc_z(Z_COL); a.tax()
    a.lda_i(1); a.sta_ax(0x0500)
    a.lda_i(0x55); a.jsr("sb_paint_brick")  # 0x55 = Color 1 (COLPF0 = DLI Rainbow!)
    a.inc_z(Z_COL); a.lda_z(Z_COL); a.cmp_i(18); a.bcc("sfb_c")
    a.inc_z(Z_ROW); a.lda_z(Z_ROW); a.cmp_i(6); a.bcc("sfb_r")
    a.rts()

    a.label("sb_erase_brick")
    a.lda_i(0x00)
    # Paint 2-byte x 6-line brick at (Z_ROW 0..5, Z_COL 0..17) with pattern A (gap of 2px between rows & 1px right!)
    a.label("sb_paint_brick")
    a.sta_z(Z_TMP)
    # Base addr = $2000 + (8 + row*8)*40 + 2 + col*2 = $2140 + row*320 + 2 + col*2
    a.ldx_z(Z_ROW)
    a.lda_ax("sb_row_lo"); a.clc(); a.adc_z(Z_COL); a.clc(); a.adc_z(Z_COL); a.sta_z(Z_PTR)
    a.lda_ax("sb_row_hi"); a.adc_i(0); a.sta_z(Z_PTR + 1)
    a.ldx_i(6)  # 6 solid scanlines tall, 2 scanlines black gap
    a.label("spb_lp")
    a.ldy_i(0); a.lda_z(Z_TMP); a.sta_iy(Z_PTR)
    a.iny(); a.lda_z(Z_TMP); a.and_i(0xFC); a.sta_iy(Z_PTR)  # 1px dark brick separator!
    a.lda_z(Z_PTR); a.clc(); a.adc_i(40); a.sta_z(Z_PTR)
    a.bcc("spb_nc"); a.inc_z(Z_PTR + 1)
    a.label("spb_nc")
    a.dex(); a.bne("spb_lp")
    a.rts()

    # ---- REAL ANTIC DLI Handler: swaps COLPF0 across all 6 rainbow brick rows! ----
    a.label("sb_dli")
    a.pha(); a.txa(); a.pha()
    a.ldx_z(Z_DLI)
    a.lda_ax("sb_rb_cols"); a.sta_a(WSYNC); a.sta_a(COLPF0)
    a.inx(); a.stx_z(Z_DLI)
    a.pla(); a.tax(); a.pla(); a.rti()

    # VVBLKI is entered with A/X/Y saved by the BIOS and exits through VVBLKD
    a.label("sb_vbi")
    a.inc_z(Z_VBI)
    a.lda_i(0); a.sta_z(Z_DLI)
    a.lda_i(0x1E); a.sta_a(COLPF0)  # HUD Gold
    a.jmp_ind(VVBLKD)

    # Tables
    a.label("sb_rb_cols")
    # DLI #0..#6: Red, Orange, Gold, Green, Sky Blue, Purple, Gold(lower)
    a.db(0x46, 0x38, 0x1E, 0xC8, 0x8A, 0x6A, 0x1E)
    a.label("sb_tones")
    a.db(42, 50, 60, 72, 85, 100)
    a.label("sb_bass")
    a.db(210, 180, 160, 180)
    # $2000 + (8 + r*8)*40 + 2 for r=0..5 -> 0x2142, 0x2282, 0x23C2, 0x2502, 0x2642, 0x2782
    a.label("sb_row_lo")
    a.db(0x42, 0x82, 0xC2, 0x02, 0x42, 0x82)
    a.label("sb_row_hi")
    a.db(0x21, 0x22, 0x23, 0x25, 0x26, 0x27)
    a.label("sb_hud_txt")
    a.db(sc_bytes("SCORE:00  5200  BL:3", 0))
    a.db(sc_bytes("  SUPER  BREAKOUT   ", 2))

    emit_common_6502_helpers(a, z_vbi=Z_VBI, z_ptr=Z_PTR, z_tmp=Z_TMP)
    emit_5200_header(a, "SUPER BREAKOUT", "82", "start")
    return a.link(size=4096)


# =========================================================================
# 4. MISSILE.A52 — Missile Cmd 5200 (2D Analog POT0/POT1 Flagship!)
#    - Midnight desert skyline with 6 glowing Cyan Cities & Gold Desert Floor
#    - Smooth 2D Analog Crosshair (GTIA Player 0) + Expanding ABM Fireballs (Player 1/2)
#    - 4 Simultaneous Incoming Red ICBMs + Chain-Reaction Intercepts + POKEY Explosions!
# =========================================================================
def build_missile_cmd():
    a = Asm6502(0xB000)

    Z_VBI   = 0x02
    Z_CX    = 0x10  # Crosshair X (12..148)
    Z_CY    = 0x11  # Crosshair Y (24..152)
    Z_OCY   = 0x12
    Z_FX    = 0x13  # Fireball X
    Z_FY    = 0x14  # Fireball Y
    Z_FR    = 0x15  # Fireball radius/timer (0=off, 1..20)
    Z_OFY   = 0x16
    Z_SCORE = 0x17
    Z_CTY   = 0x18
    Z_PREV  = 0x19
    Z_SFX   = 0x1A
    Z_EI    = 0x1B
    Z_PTR   = 0x40
    Z_TMP   = 0x42
    Z_PX    = 0x44
    Z_PY    = 0x45
    Z_PC    = 0x46
    # 4 ICBMs @ $0500: x, y, dx (signed), active (4 bytes each = 16 B)
    M_ICBM  = 0x0500

    a.label("start")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()
    a.lda_i(0); a.sta_a(DMACTL); a.sta_a(NMIEN); a.sta_a(AUDCTL)
    a.sta_a(AUDC1); a.sta_a(AUDC2); a.sta_a(AUDC3); a.sta_a(AUDC4)

    a.jsr("clear_pmg")
    # Clear Mode E framebuffer ($2000..$3BFF)
    a.lda_i(0x00); a.sta_z(Z_PTR); a.lda_i(0x20); a.sta_z(Z_PTR + 1)
    a.ldx_i(28); a.ldy_i(0); a.lda_i(0)
    a.label("mc_clfb")
    a.sta_iy(Z_PTR); a.iny(); a.bne("mc_clfb")
    a.inc_z(Z_PTR + 1); a.dex(); a.bne("mc_clfb")

    # Build Display List at $0300: 24 blank + 2x Mode 6 HUD + 176x Mode E ($2000)
    a.lda_i(0x00); a.sta_z(Z_PTR); a.lda_i(0x03); a.sta_z(Z_PTR + 1)
    a.ldy_i(0)
    for b in (0x70, 0x70, 0x70, 0x46, 0x00, 0x04, 0x06, 0x4E, 0x00, 0x20):
        a.lda_i(b); a.sta_iy(Z_PTR); a.iny()
    a.ldx_i(175)
    a.label("mc_dl")
    a.lda_i(0x0E); a.sta_iy(Z_PTR); a.iny()
    a.bne("mc_dnh"); a.inc_z(Z_PTR + 1)
    a.label("mc_dnh")
    a.dex(); a.bne("mc_dl")
    for b in (0x41, 0x00, 0x03):
        a.lda_i(b); a.sta_iy(Z_PTR); a.iny()
        a.bne(f"mc_jn{b}"); a.inc_z(Z_PTR + 1)
        a.label(f"mc_jn{b}")

    # Copy HUD
    a.ldx_i(0)
    a.label("mc_hcp")
    a.lda_ax("mc_hud_txt"); a.sta_ax(0x0400)
    a.inx(); a.cpx_i(40); a.bcc("mc_hcp")

    # Draw desert floor (y=164..175 in Mode E -> Color 2 Gold!) + 6 Cyan Cities (Color 3!)
    a.jsr("mc_draw_ground")

    # Seed 4 ICBMs
    a.ldx_i(0)
    a.label("mc_icp")
    a.lda_ax("mc_icbm_init"); a.sta_ax(M_ICBM)
    a.inx(); a.cpx_i(16); a.bcc("mc_icp")

    a.lda_i(80); a.sta_z(Z_CX); a.lda_i(90); a.sta_z(Z_CY); a.sta_z(Z_OCY)
    a.lda_i(0); a.sta_z(Z_FR); a.sta_z(Z_SCORE); a.sta_z(Z_PREV); a.sta_z(Z_SFX)
    a.lda_i(90); a.sta_z(Z_OFY)
    a.lda_i(6); a.sta_z(Z_CTY)

    # GTIA + ANTIC setup
    a.lda_i(0x00); a.sta_a(COLBK)   # Midnight sky
    a.lda_i(0x46); a.sta_a(COLPF0)  # Color 1: Red ICBM streaks!
    a.lda_i(0x1C); a.sta_a(COLPF1)  # Color 2: Gold Desert ground / HUD!
    a.lda_i(0xAE); a.sta_a(COLPF2)  # Color 3: Glowing Cyan Cities!
    a.lda_i(0xC8); a.sta_a(COLPF3)  # HUD Green
    a.lda_i(0x0E); a.sta_a(COLPM0)  # Player 0 Crosshair: Bright White
    a.lda_i(0x3A); a.sta_a(COLPM1)  # Player 1 Fireball: Bright Orange/Gold
    a.lda_i(0x00); a.sta_a(SIZEP0)
    a.lda_i(0x03); a.sta_a(SIZEP1)  # Quad-width 32px explosion fireball!
    a.lda_i(0x18); a.sta_a(PMBASE)
    a.lda_i(0x03); a.sta_a(GRACTL)
    a.lda_i(0x00); a.sta_a(DLISTL); a.lda_i(0x03); a.sta_a(DLISTH)
    a.lda_i(0x3E); a.sta_a(DMACTL)
    a.lda_i(("lo", "mc_vbi")); a.sta_a(VVBLKI)  # own VBI: the BIOS one copies shadows
    a.lda_i(("hi", "mc_vbi")); a.sta_a(VVBLKI + 1)
    a.lda_i(0x40); a.sta_a(NMIEN)   # VBI!

    a.jsr("mc_upd_hud")
    # Radar ping on boot
    a.lda_i(65); a.sta_a(AUDF1); a.lda_i(0xAA); a.sta_a(AUDC1)
    a.lda_i(10); a.sta_z(Z_SFX)

    # ---- Main 60 Hz Loop ----
    a.label("mc_loop")
    a.jsr("wait_vbi")

    # SFX decay + tense radar hum
    a.lda_z(Z_SFX); a.beq("mc_hum")
    a.dec_z(Z_SFX); a.bne("mc_hum")
    a.lda_i(0); a.sta_a(AUDC1); a.sta_a(AUDC3)
    a.label("mc_hum")
    a.lda_z(Z_VBI); a.and_i(0x3F); a.bne("mc_aim")
    a.lda_i(220); a.sta_a(AUDF2); a.lda_i(0xA4); a.sta_a(AUDC2)

    # Smooth 2D Analog Crosshair via POT0 ($E800) & POT1 ($E801)!
    a.label("mc_aim")
    a.lda_a(POT0); a.cmp_i(0x66); a.bcs("mc_ar")
    a.lda_z(Z_CX); a.sec(); a.sbc_i(2); a.cmp_i(10); a.bcs("mc_alok"); a.lda_i(10)
    a.label("mc_alok"); a.sta_z(Z_CX); a.jmp("mc_ay")
    a.label("mc_ar")
    a.cmp_i(0x7E); a.bcc("mc_ay")
    a.lda_z(Z_CX); a.clc(); a.adc_i(2); a.cmp_i(146); a.bcc("mc_arok"); a.lda_i(146)
    a.label("mc_arok"); a.sta_z(Z_CX)

    a.label("mc_ay")
    a.lda_a(POT1); a.cmp_i(0x66); a.bcs("mc_ad")
    a.lda_z(Z_CY); a.sec(); a.sbc_i(2); a.cmp_i(24); a.bcs("mc_auok"); a.lda_i(24)
    a.label("mc_auok"); a.sta_z(Z_CY); a.jmp("mc_fire")
    a.label("mc_ad")
    a.cmp_i(0x7E); a.bcc("mc_fire")
    a.lda_z(Z_CY); a.clc(); a.adc_i(2); a.cmp_i(148); a.bcc("mc_adok"); a.lda_i(148)
    a.label("mc_adok"); a.sta_z(Z_CY)

    # Fire ABM Explosion on TRIG0 ($C010 active-LOW)
    a.label("mc_fire")
    a.lda_a(TRIG0); a.and_i(1); a.bne("mc_frel")
    a.lda_z(Z_PREV); a.bne("mc_upd_fb")
    a.lda_i(1); a.sta_z(Z_PREV)
    a.lda_z(Z_FR); a.bne("mc_upd_fb")
    a.lda_z(Z_CX); a.sta_z(Z_FX)
    a.lda_z(Z_CY); a.sta_z(Z_FY)
    a.lda_i(18); a.sta_z(Z_FR)
    # Launch whoosh + explosion rumble on POKEY LFSR!
    a.lda_i(48); a.sta_a(AUDF1); a.lda_i(0xAC); a.sta_a(AUDC1)
    a.lda_i(95); a.sta_a(AUDF3); a.lda_i(0x8D); a.sta_a(AUDC3)
    a.lda_i(16); a.sta_z(Z_SFX)
    a.jmp("mc_upd_fb")
    a.label("mc_frel")
    a.lda_i(0); a.sta_z(Z_PREV)

    # Update & Draw Expanding Fireball (GTIA Player 1!)
    a.label("mc_upd_fb")
    a.ldx_z(Z_OFY); a.lda_i(0)
    for dy in range(12):
        a.sta_ax(0x1D20 + dy)
    a.lda_z(Z_FR); a.beq("mc_icbms")
    a.dec_z(Z_FR); a.beq("mc_icbms")
    # Cycle fireball color Gold -> Orange -> Red -> White!
    a.lda_z(Z_FR); a.asl_a(); a.asl_a(); a.ora_i(0x1A); a.sta_a(COLPM1)
    a.lda_z(Z_FY); a.sec(); a.sbc_i(5); a.sta_z(Z_OFY); a.tax()
    a.lda_i(0x3C); a.sta_ax(0x1D20); a.sta_ax(0x1D2B)
    a.lda_i(0x7E); a.sta_ax(0x1D21); a.sta_ax(0x1D2A)
    a.lda_i(0xFF)
    for dy in range(2, 10):
        a.sta_ax(0x1D20 + dy)
    a.lda_z(Z_FX); a.clc(); a.adc_i(36); a.sta_a(HPOSP1)

    # Step 4 Incoming ICBMs every 4th frame!
    a.label("mc_icbms")
    a.lda_z(Z_VBI); a.and_i(3); a.bne("mc_draw_ch")
    a.lda_i(0); a.sta_z(Z_EI)
    a.label("mc_ilp")
    a.lda_z(Z_EI); a.asl_a(); a.asl_a(); a.tax()  # x = 0,4,8,12
    # Advance ICBM Y +1, X += dx (every 2nd step)
    a.lda_ax(M_ICBM + 1); a.clc(); a.adc_i(1); a.sta_ax(M_ICBM + 1)
    a.sta_z(Z_PY)
    a.lda_z(Z_VBI); a.and_i(4); a.bne("mc_nox")
    a.lda_ax(M_ICBM + 0); a.clc(); a.adc_ax(M_ICBM + 2); a.sta_ax(M_ICBM + 0)
    a.label("mc_nox")
    a.lda_ax(M_ICBM + 0); a.sta_z(Z_PX)

    # Check if intercepted by active fireball!
    a.lda_z(Z_FR); a.beq("mc_chk_gnd")
    a.lda_z(Z_PX); a.sec(); a.sbc_z(Z_FX); a.clc(); a.adc_i(18); a.cmp_i(36); a.bcs("mc_chk_gnd")
    a.lda_z(Z_PY); a.sec(); a.sbc_z(Z_FY); a.clc(); a.adc_i(14); a.cmp_i(28); a.bcs("mc_chk_gnd")
    # INTERCEPTED! Score +5, respawn ICBM at top, explosion!
    a.lda_z(Z_SCORE); a.clc(); a.adc_i(5); a.sta_z(Z_SCORE)
    a.jsr("mc_upd_hud")
    a.jsr("mc_respawn_icbm")
    a.lda_i(55); a.sta_a(AUDF3); a.lda_i(0x8F); a.sta_a(AUDC3)
    a.lda_i(14); a.sta_z(Z_SFX)
    a.jmp("mc_inxt")

    a.label("mc_chk_gnd")
    a.lda_z(Z_PY); a.cmp_i(162); a.bcc("mc_plot")
    # Hit ground -> respawn & clear sky streaks periodically
    a.jsr("mc_respawn_icbm")
    a.jmp("mc_inxt")

    # Plot bright Red ICBM streak pixel in Mode E ($2000 + y*40 + x/4)
    a.label("mc_plot")
    a.lda_i(1); a.sta_z(Z_PC); a.jsr("mc_plot_px")
    a.label("mc_inxt")
    a.inc_z(Z_EI); a.lda_z(Z_EI); a.cmp_i(4); a.bcc("mc_ilp")

    # Draw Player 0 White Crosshair at (Z_CX, Z_CY)
    a.label("mc_draw_ch")
    a.ldx_z(Z_OCY); a.lda_i(0)
    for dy in range(7):
        a.sta_ax(0x1C20 + dy)
    a.lda_z(Z_CY); a.sec(); a.sbc_i(3); a.sta_z(Z_OCY); a.tax()
    a.lda_i(0x10); a.sta_ax(0x1C20); a.sta_ax(0x1C21)
    a.lda_i(0x38); a.sta_ax(0x1C22)
    a.lda_i(0xFE); a.sta_ax(0x1C23)
    a.lda_i(0x38); a.sta_ax(0x1C24)
    a.lda_i(0x10); a.sta_ax(0x1C25); a.sta_ax(0x1C26)
    a.lda_z(Z_CX); a.clc(); a.adc_i(45); a.sta_a(HPOSP0)
    a.jmp("mc_loop")

    # ---- Subroutines ----
    a.label("mc_respawn_icbm")
    a.lda_z(Z_EI); a.asl_a(); a.asl_a(); a.tax()
    a.lda_a(RANDOM); a.and_i(0x7F); a.clc(); a.adc_i(16); a.sta_ax(M_ICBM + 0)
    a.lda_i(4); a.sta_ax(M_ICBM + 1)
    a.lda_a(RANDOM); a.and_i(1); a.bne("mcr_pos")
    a.lda_i(0xFF); a.sta_ax(M_ICBM + 2); a.rts()
    a.label("mcr_pos")
    a.lda_i(1); a.sta_ax(M_ICBM + 2); a.rts()

    a.label("mc_upd_hud")
    a.lda_z(Z_SCORE); a.ldx_i(4); a.ldy_i(0x40); a.jsr("put_dec2")
    a.lda_z(Z_CTY); a.clc(); a.adc_i(0x10); a.ora_i(0x80); a.sta_a(0x0400 + 19)
    a.rts()

    # Plot crisp 1px Red ICBM trail pixel in Mode E at (Z_PX 0..159, Z_PY 0..165)
    a.label("mc_plot_px")
    # Compute $2000 + y*40 = $2000 + y*32 + y*8
    a.lda_z(Z_PY); a.sta_z(Z_PTR); a.lda_i(0); a.sta_z(Z_PTR + 1)
    a.asl_z(Z_PTR); a.rol_a(); a.asl_z(Z_PTR); a.rol_a(); a.asl_z(Z_PTR); a.rol_a()  # 8y
    a.sta_z(Z_TMP + 1); a.lda_z(Z_PTR); a.sta_z(Z_TMP)  # save 8y
    a.lda_z(Z_TMP + 1)
    a.asl_z(Z_PTR); a.rol_a(); a.asl_z(Z_PTR); a.rol_a()  # 32y
    a.sta_z(Z_PTR + 1)
    a.lda_z(Z_PTR); a.clc(); a.adc_z(Z_TMP); a.sta_z(Z_PTR)
    a.lda_z(Z_PTR + 1); a.adc_z(Z_TMP + 1); a.clc(); a.adc_i(0x20); a.sta_z(Z_PTR + 1)
    a.lda_z(Z_PX); a.and_i(3); a.tax()
    a.lda_ax("mc_px_msk"); a.sta_z(Z_PC)
    a.lda_z(Z_PX); a.lsr_a(); a.lsr_a(); a.tay()
    a.lda_iy(Z_PTR); a.ora_z(Z_PC); a.sta_iy(Z_PTR)
    a.rts()
    a.label("mc_px_msk"); a.db(0x40, 0x10, 0x04, 0x01)

    # Draw desert floor (y=164..175 = $39A0..$3B7F) + 6 glowing Cyan Cities (y=154..163)
    a.label("mc_draw_ground")
    a.lda_i(0xA0); a.sta_z(Z_PTR); a.lda_i(0x39); a.sta_z(Z_PTR + 1)
    a.ldx_i(12)
    a.label("mdg_fl")
    a.ldy_i(0); a.lda_i(0xAA)  # Color 2 = Gold desert floor!
    a.label("mdg_b")
    a.sta_iy(Z_PTR); a.iny(); a.cpy_i(40); a.bcc("mdg_b")
    a.lda_z(Z_PTR); a.clc(); a.adc_i(40); a.sta_z(Z_PTR)
    a.bcc("mdg_nc"); a.inc_z(Z_PTR + 1)
    a.label("mdg_nc")
    a.dex(); a.bne("mdg_fl")

    # 6 Cyan Cities along y=156..163 (8 lines at $3860..$399F), byte cols: 4,10,16,22,28,34
    a.lda_i(0x60); a.sta_z(Z_PTR); a.lda_i(0x38); a.sta_z(Z_PTR + 1)
    a.ldx_i(8)
    a.label("mdg_ct")
    for cx in (4, 10, 16, 22, 28, 34):
        a.ldy_i(cx); a.lda_i(0xFF); a.sta_iy(Z_PTR); a.iny(); a.sta_iy(Z_PTR)
    a.lda_z(Z_PTR); a.clc(); a.adc_i(40); a.sta_z(Z_PTR)
    a.bcc("mdg_nc2"); a.inc_z(Z_PTR + 1)
    a.label("mdg_nc2")
    a.dex(); a.bne("mdg_ct")
    a.rts()

    a.label("mc_icbm_init")
    a.db(28, 10, 1, 1,   64, 24, 0xFF, 1,   102, 16, 1, 1,   136, 30, 0xFF, 1)
    a.label("mc_hud_txt")
    a.db(sc_bytes("SCR:00 MISSILE CTY:6", 1))
    a.db(sc_bytes(" ATARI 5200 COMMAND ", 2))

    a.label("mc_vbi")
    a.inc_z(Z_VBI); a.jmp_ind(VVBLKD)

    emit_common_6502_helpers(a, z_vbi=Z_VBI, z_ptr=Z_PTR, z_tmp=Z_TMP)
    emit_5200_header(a, "MISSILE CMD 5200", "82", "start")
    return a.link(size=4096)


# =========================================================================
# 5. DUNGEON.A52 — Space Dungeon 5200 (Atari 5200 Exclusive Cyber-Maze!)
#    - Glowing Purple/Cyan Neon Cyber-Dungeon in Mode E (160x176)
#    - Analog POT0/POT1 Hero Ship (GTIA Player 0) + Directional Laser (Missile 0)
#    - Patrolling Red Robot (Player 1) + Magenta Death Square (Player 2) + Gold Treasure (Player 3)
#    - Hardware GTIA Collisions (M0PL, P0PL) + 4-Channel POKEY Sci-Fi Synth!
# =========================================================================
def build_space_dungeon():
    a = Asm6502(0xB000)

    Z_VBI   = 0x02
    Z_PX    = 0x10; Z_PY  = 0x11; Z_OPY = 0x12; Z_DIR = 0x13
    Z_R1X   = 0x14; Z_R1Y = 0x15; Z_OR1 = 0x16
    Z_R2X   = 0x17; Z_R2Y = 0x18; Z_OR2 = 0x19
    Z_TX    = 0x1A; Z_TY  = 0x1B; Z_OTY = 0x1C
    Z_BX    = 0x1D; Z_BY  = 0x1E; Z_OBY = 0x1F
    Z_BDX   = 0x20; Z_BDY = 0x21; Z_BA  = 0x22
    Z_SCORE = 0x23; Z_LIV = 0x24; Z_SFX = 0x25; Z_PREV = 0x26
    Z_PTR   = 0x40; Z_TMP = 0x42

    a.label("start")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()
    a.lda_i(0); a.sta_a(DMACTL); a.sta_a(NMIEN); a.sta_a(AUDCTL)
    a.sta_a(AUDC1); a.sta_a(AUDC2); a.sta_a(AUDC3); a.sta_a(AUDC4)

    a.jsr("clear_pmg")
    # Clear Mode E framebuffer ($2000..$3BFF)
    a.lda_i(0x00); a.sta_z(Z_PTR); a.lda_i(0x20); a.sta_z(Z_PTR + 1)
    a.ldx_i(28); a.ldy_i(0); a.lda_i(0)
    a.label("sd_clfb")
    a.sta_iy(Z_PTR); a.iny(); a.bne("sd_clfb")
    a.inc_z(Z_PTR + 1); a.dex(); a.bne("sd_clfb")

    # Build Display List at $0300: 24 blank + 2x Mode 6 HUD + 176x Mode E
    a.lda_i(0x00); a.sta_z(Z_PTR); a.lda_i(0x03); a.sta_z(Z_PTR + 1)
    a.ldy_i(0)
    for b in (0x70, 0x70, 0x70, 0x46, 0x00, 0x04, 0x06, 0x4E, 0x00, 0x20):
        a.lda_i(b); a.sta_iy(Z_PTR); a.iny()
    a.ldx_i(175)
    a.label("sd_dl")
    a.lda_i(0x0E); a.sta_iy(Z_PTR); a.iny()
    a.bne("sd_dnh"); a.inc_z(Z_PTR + 1)
    a.label("sd_dnh")
    a.dex(); a.bne("sd_dl")
    for b in (0x41, 0x00, 0x03):
        a.lda_i(b); a.sta_iy(Z_PTR); a.iny()
        a.bne(f"sd_jn{b}"); a.inc_z(Z_PTR + 1)
        a.label(f"sd_jn{b}")

    # Copy HUD
    a.ldx_i(0)
    a.label("sd_hcp")
    a.lda_ax("sd_hud_txt"); a.sta_ax(0x0400)
    a.inx(); a.cpx_i(40); a.bcc("sd_hcp")

    # Draw Neon Cyber-Dungeon Arena Walls + 4 Chamber Dividers!
    a.jsr("sd_draw_maze")

    # Init entities
    a.lda_i(76); a.sta_z(Z_PX); a.lda_i(104); a.sta_z(Z_PY); a.sta_z(Z_OPY)
    a.lda_i(1); a.sta_z(Z_DIR)
    a.lda_i(24); a.sta_z(Z_R1X); a.lda_i(44); a.sta_z(Z_R1Y); a.sta_z(Z_OR1)
    a.lda_i(128); a.sta_z(Z_R2X); a.lda_i(150); a.sta_z(Z_R2Y); a.sta_z(Z_OR2)
    a.lda_i(124); a.sta_z(Z_TX); a.lda_i(52); a.sta_z(Z_TY); a.sta_z(Z_OTY)
    a.lda_i(0); a.sta_z(Z_BA); a.sta_z(Z_SCORE); a.sta_z(Z_SFX); a.sta_z(Z_PREV)
    a.lda_i(60); a.sta_z(Z_OBY)
    a.lda_i(3); a.sta_z(Z_LIV)

    # GTIA + ANTIC setup
    a.lda_i(0x00); a.sta_a(COLBK)   # Void black
    a.lda_i(0x76); a.sta_a(COLPF0)  # Color 1: Glowing Neon Purple dungeon walls!
    a.lda_i(0x8A); a.sta_a(COLPF1)  # Color 2: Sky Blue pillars / HUD!
    a.lda_i(0xC8); a.sta_a(COLPF2)  # Color 3: Neon Green door trims!
    a.lda_i(0x1E); a.sta_a(COLPF3)  # HUD Gold
    a.lda_i(0xAE); a.sta_a(COLPM0)  # Player 0 Hero Ship + Missile 0 Laser: Bright Cyan!
    a.lda_i(0x46); a.sta_a(COLPM1)  # Player 1 Killer Robot: Bright Red!
    a.lda_i(0x6A); a.sta_a(COLPM2)  # Player 2 Death Square: Bright Magenta!
    a.lda_i(0x1E); a.sta_a(COLPM3)  # Player 3 Treasure Chalice: Glowing Gold!
    a.lda_i(0x00); a.sta_a(SIZEP0); a.sta_a(SIZEP1); a.sta_a(SIZEP2); a.sta_a(SIZEP3)
    a.lda_i(0x01); a.sta_a(SIZEM)   # 2x wide laser bolt!
    a.lda_i(0x18); a.sta_a(PMBASE)
    a.lda_i(0x03); a.sta_a(GRACTL)
    a.lda_i(0x00); a.sta_a(DLISTL); a.lda_i(0x03); a.sta_a(DLISTH)
    a.lda_i(0x3E); a.sta_a(DMACTL)
    a.lda_i(("lo", "sd_vbi")); a.sta_a(VVBLKI)  # own VBI: the BIOS one copies shadows
    a.lda_i(("hi", "sd_vbi")); a.sta_a(VVBLKI + 1)
    a.lda_i(0x40); a.sta_a(NMIEN)

    a.jsr("sd_upd_hud")
    a.lda_i(90); a.sta_a(AUDF1); a.lda_i(0xAA); a.sta_a(AUDC1)
    a.lda_i(10); a.sta_z(Z_SFX)

    # ---- Main 60 Hz Loop ----
    a.label("sd_loop")
    a.jsr("wait_vbi")

    # SFX decay + Space Dungeon synth bassline!
    a.lda_z(Z_SFX); a.beq("sd_mus")
    a.dec_z(Z_SFX); a.bne("sd_mus")
    a.lda_i(0); a.sta_a(AUDC1); a.sta_a(AUDC3)
    a.label("sd_mus")
    a.lda_z(Z_VBI); a.and_i(0x0F); a.bne("sd_move")
    a.lda_z(Z_VBI); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.and_i(7); a.tax()
    a.lda_ax("sd_bass"); a.sta_a(AUDF2); a.lda_i(0xA6); a.sta_a(AUDC2)

    # Analog POT0/POT1 Hero movement
    a.label("sd_move")
    a.lda_a(POT0); a.cmp_i(0x66); a.bcs("sd_mr")
    a.lda_i(3); a.sta_z(Z_DIR)
    a.lda_z(Z_PX); a.sec(); a.sbc_i(2); a.cmp_i(10); a.bcs("sd_mlok"); a.lda_i(10)
    a.label("sd_mlok"); a.sta_z(Z_PX); a.jmp("sd_my")
    a.label("sd_mr")
    a.cmp_i(0x7E); a.bcc("sd_my")
    a.lda_i(1); a.sta_z(Z_DIR)
    a.lda_z(Z_PX); a.clc(); a.adc_i(2); a.cmp_i(142); a.bcc("sd_mrok"); a.lda_i(142)
    a.label("sd_mrok"); a.sta_z(Z_PX)

    a.label("sd_my")
    a.lda_a(POT1); a.cmp_i(0x66); a.bcs("sd_md")
    a.lda_i(0); a.sta_z(Z_DIR)
    a.lda_z(Z_PY); a.sec(); a.sbc_i(2); a.cmp_i(26); a.bcs("sd_muok"); a.lda_i(26)
    a.label("sd_muok"); a.sta_z(Z_PY); a.jmp("sd_fire")
    a.label("sd_md")
    a.cmp_i(0x7E); a.bcc("sd_fire")
    a.lda_i(2); a.sta_z(Z_DIR)
    a.lda_z(Z_PY); a.clc(); a.adc_i(2); a.cmp_i(174); a.bcc("sd_mdok"); a.lda_i(174)
    a.label("sd_mdok"); a.sta_z(Z_PY)

    # Fire laser bolt on TRIG0 ($C010 active-LOW)
    a.label("sd_fire")
    a.lda_a(TRIG0); a.and_i(1); a.bne("sd_frel")
    a.lda_z(Z_PREV); a.bne("sd_bul")
    a.lda_i(1); a.sta_z(Z_PREV)
    a.lda_z(Z_BA); a.bne("sd_bul")
    a.lda_i(1); a.sta_z(Z_BA)
    a.lda_z(Z_PX); a.clc(); a.adc_i(3); a.sta_z(Z_BX)
    a.lda_z(Z_PY); a.clc(); a.adc_i(3); a.sta_z(Z_BY)
    a.ldx_z(Z_DIR)
    a.lda_ax("sd_dx"); a.sta_z(Z_BDX)
    a.lda_ax("sd_dy"); a.sta_z(Z_BDY)
    a.lda_i(52); a.sta_a(AUDF1); a.lda_i(0xAC); a.sta_a(AUDC1)
    a.lda_i(6); a.sta_z(Z_SFX); a.jmp("sd_bul")
    a.label("sd_frel")
    a.lda_i(0); a.sta_z(Z_PREV)

    # Update Laser Bolt (GTIA Missile 0 in $1B00+32+y)
    a.label("sd_bul")
    a.ldx_z(Z_OBY); a.lda_i(0); a.sta_ax(0x1B20); a.sta_ax(0x1B21); a.sta_ax(0x1B22)
    a.lda_z(Z_BA); a.beq("sd_bots")
    a.lda_z(Z_BX); a.clc(); a.adc_z(Z_BDX); a.sta_z(Z_BX)
    a.cmp_i(8); a.bcc("sd_boff"); a.cmp_i(150); a.bcs("sd_boff")
    a.lda_z(Z_BY); a.clc(); a.adc_z(Z_BDY); a.sta_z(Z_BY)
    a.cmp_i(24); a.bcc("sd_boff"); a.cmp_i(182); a.bcs("sd_boff")
    a.ldx_z(Z_BY); a.stx_z(Z_OBY)
    a.lda_i(0x03); a.sta_ax(0x1B20); a.sta_ax(0x1B21); a.sta_ax(0x1B22)
    a.lda_z(Z_BX); a.clc(); a.adc_i(48); a.sta_a(HPOSM0)
    a.jmp("sd_bots")
    a.label("sd_boff")
    a.lda_i(0); a.sta_z(Z_BA); a.sta_a(HPOSM0)

    # Chase Robots every 2nd frame
    a.label("sd_bots")
    a.lda_z(Z_VBI); a.and_i(1); a.bne("sd_coll")
    # Robot 1 chases Player
    a.lda_z(Z_R1X); a.cmp_z(Z_PX); a.beq("sr1y"); a.bcc("sr1r")
    a.dec_z(Z_R1X); a.jmp("sr1y")
    a.label("sr1r"); a.inc_z(Z_R1X)
    a.label("sr1y")
    a.lda_z(Z_R1Y); a.cmp_z(Z_PY); a.beq("sr2x"); a.bcc("sr1d")
    a.dec_z(Z_R1Y); a.jmp("sr2x")
    a.label("sr1d"); a.inc_z(Z_R1Y)
    # Robot 2 patrols toward Player every 4th frame
    a.label("sr2x")
    a.lda_z(Z_VBI); a.and_i(2); a.bne("sd_coll")
    a.lda_z(Z_R2X); a.cmp_z(Z_PX); a.beq("sr2y"); a.bcc("sr2r")
    a.dec_z(Z_R2X); a.jmp("sr2y")
    a.label("sr2r"); a.inc_z(Z_R2X)
    a.label("sr2y")
    a.lda_z(Z_R2Y); a.cmp_z(Z_PY); a.beq("sd_coll"); a.bcc("sr2d")
    a.dec_z(Z_R2Y); a.jmp("sd_coll")
    a.label("sr2d"); a.inc_z(Z_R2Y)

    # Check Authentic GTIA Hardware Collisions (M0PL & P0PL)!
    a.label("sd_coll")
    a.lda_a(M0PL); a.and_i(0x02); a.beq("sc_m2")  # Missile 0 hit Robot 1?
    a.lda_i(0); a.sta_z(Z_BA); a.sta_a(HPOSM0)
    a.lda_i(20); a.sta_z(Z_R1X); a.lda_i(36); a.sta_z(Z_R1Y)
    a.jsr("sd_kill_bot")
    a.label("sc_m2")
    a.lda_a(M0PL); a.and_i(0x04); a.beq("sc_tr")  # Missile 0 hit Robot 2?
    a.lda_i(0); a.sta_z(Z_BA); a.sta_a(HPOSM0)
    a.lda_i(132); a.sta_z(Z_R2X); a.lda_i(164); a.sta_z(Z_R2Y)
    a.jsr("sd_kill_bot")
    a.label("sc_tr")
    a.lda_a(P0PL); a.and_i(0x08); a.beq("sc_clr") # Hero collected Gold Treasure (P3)?
    a.lda_z(Z_SCORE); a.clc(); a.adc_i(10); a.sta_z(Z_SCORE)
    a.jsr("sd_upd_hud")
    a.lda_a(RANDOM); a.and_i(0x5F); a.clc(); a.adc_i(24); a.sta_z(Z_TX)
    a.lda_a(RANDOM); a.and_i(0x5F); a.clc(); a.adc_i(36); a.sta_z(Z_TY)
    a.lda_i(38); a.sta_a(AUDF1); a.lda_i(0xAC); a.sta_a(AUDC1)
    a.lda_i(10); a.sta_z(Z_SFX)
    a.label("sc_clr")
    a.sta_a(HITCLR)

    # Draw All 4 GTIA Hardware Players!
    # P0 = Hero Ship ($1C00), P1 = Red Robot ($1D00), P2 = Death Square ($1E00), P3 = Gold Chalice ($1F00)
    a.ldx_z(Z_OPY); a.lda_i(0)
    for dy in range(8): a.sta_ax(0x1C20 + dy)
    a.ldx_z(Z_PY); a.stx_z(Z_OPY)
    for dy, b in enumerate((0x18, 0x3C, 0x7E, 0xDB, 0xFF, 0x7E, 0x24, 0x42)):
        a.lda_i(b); a.sta_ax(0x1C20 + dy)
    a.lda_z(Z_PX); a.clc(); a.adc_i(48); a.sta_a(HPOSP0)

    a.ldx_z(Z_OR1); a.lda_i(0)
    for dy in range(8): a.sta_ax(0x1D20 + dy)
    a.ldx_z(Z_R1Y); a.stx_z(Z_OR1)
    for dy, b in enumerate((0x7E, 0xFF, 0xDB, 0xFF, 0x3C, 0x7E, 0x66, 0xC3)):
        a.lda_i(b); a.sta_ax(0x1D20 + dy)
    a.lda_z(Z_R1X); a.clc(); a.adc_i(48); a.sta_a(HPOSP1)

    a.ldx_z(Z_OR2); a.lda_i(0)
    for dy in range(8): a.sta_ax(0x1E20 + dy)
    a.ldx_z(Z_R2Y); a.stx_z(Z_OR2)
    for dy, b in enumerate((0xFF, 0x81, 0xBD, 0xA5, 0xA5, 0xBD, 0x81, 0xFF)):
        a.lda_i(b); a.sta_ax(0x1E20 + dy)
    a.lda_z(Z_R2X); a.clc(); a.adc_i(48); a.sta_a(HPOSP2)

    a.ldx_z(Z_OTY); a.lda_i(0)
    for dy in range(8): a.sta_ax(0x1F20 + dy)
    a.ldx_z(Z_TY); a.stx_z(Z_OTY)
    for dy, b in enumerate((0x7E, 0xFF, 0x7E, 0x3C, 0x18, 0x18, 0x3C, 0x7E)):
        a.lda_i(b); a.sta_ax(0x1F20 + dy)
    a.lda_z(Z_TX); a.clc(); a.adc_i(48); a.sta_a(HPOSP3)

    a.jmp("sd_loop")

    # ---- Subroutines ----
    a.label("sd_kill_bot")
    a.lda_z(Z_SCORE); a.clc(); a.adc_i(5); a.sta_z(Z_SCORE)
    a.jsr("sd_upd_hud")
    a.lda_i(80); a.sta_a(AUDF3); a.lda_i(0x8E); a.sta_a(AUDC3)
    a.lda_i(12); a.sta_z(Z_SFX); a.rts()

    a.label("sd_upd_hud")
    a.lda_z(Z_SCORE); a.ldx_i(4); a.ldy_i(0xC0); a.jsr("put_dec2")
    a.lda_z(Z_LIV); a.clc(); a.adc_i(0x10); a.ora_i(0x80); a.sta_a(0x0400 + 19)
    a.rts()

    # Draw Neon Purple Outer Border + Glowing Cyan Inner Chamber Pillars!
    a.label("sd_draw_maze")
    # Top 4 rows ($2000..$209F) & Bottom 4 rows ($3AE0..$3B7F) Color 1 Purple (0x55)
    a.ldx_i(0); a.lda_i(0x55)
    a.label("sdm_tb")
    a.sta_ax(0x2000); a.sta_ax(0x2028); a.sta_ax(0x2050); a.sta_ax(0x2078)
    a.sta_ax(0x3AE0); a.sta_ax(0x3B08); a.sta_ax(0x3B30); a.sta_ax(0x3B58)
    a.inx(); a.cpx_i(40); a.bcc("sdm_tb")
    # Left & Right Neon Purple Walls on all 176 rows
    a.lda_i(0x00); a.sta_z(Z_PTR); a.lda_i(0x20); a.sta_z(Z_PTR + 1)
    a.ldx_i(176)
    a.label("sdm_lr")
    a.ldy_i(0); a.lda_i(0x55); a.sta_iy(Z_PTR)
    a.ldy_i(39); a.lda_i(0x55); a.sta_iy(Z_PTR)
    a.lda_z(Z_PTR); a.clc(); a.adc_i(40); a.sta_z(Z_PTR)
    a.bcc("sdm_nc"); a.inc_z(Z_PTR + 1)
    a.label("sdm_nc")
    a.dex(); a.bne("sdm_lr")

    # 4 Symmetric Glowing Sky Blue Chamber Pillars (y=44 -> $26E0, y=116 -> $3220, cols 8 & 28!)
    for row_base in (0x26E8, 0x26FC, 0x3228, 0x323C):
        a.lda_i(row_base & 0xFF); a.sta_z(Z_PTR)
        a.lda_i(row_base >> 8); a.sta_z(Z_PTR + 1)
        a.ldx_i(16)
        a.label(f"sdp_{row_base:04x}")
        a.ldy_i(0); a.lda_i(0xAA)
        a.sta_iy(Z_PTR); a.iny(); a.sta_iy(Z_PTR); a.iny(); a.sta_iy(Z_PTR); a.iny(); a.sta_iy(Z_PTR)
        a.lda_z(Z_PTR); a.clc(); a.adc_i(40); a.sta_z(Z_PTR)
        a.bcc(f"sdn_{row_base:04x}"); a.inc_z(Z_PTR + 1)
        a.label(f"sdn_{row_base:04x}")
        a.dex(); a.bne(f"sdp_{row_base:04x}")
    a.rts()

    a.label("sd_dx"); a.db(0, 4, 0, 0xFC)
    a.label("sd_dy"); a.db(0xFC, 0, 4, 0)
    a.label("sd_bass"); a.db(190, 170, 150, 170, 190, 140, 120, 150)
    a.label("sd_hud_txt")
    a.db(sc_bytes("SCR:00 DUNGEON LIV:3", 2))
    a.db(sc_bytes(" SPACE DUNGEON 5200 ", 0))

    a.label("sd_vbi")
    a.inc_z(Z_VBI); a.jmp_ind(VVBLKD)

    emit_common_6502_helpers(a, z_vbi=Z_VBI, z_ptr=Z_PTR, z_tmp=Z_TMP)
    emit_5200_header(a, "SPACE DUNGEON", "82", "start")
    return a.link(size=4096)


def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    font4, font8 = build_atari_fonts()
    bios, bios_body_end, bios_sys_off, bios_sys_end = build_a5200_bios()
    sbreak = build_super_breakout()
    missile = build_missile_cmd()
    dungeon = build_space_dungeon()

    for fname, rom in [
        ("SBREAK.A52", sbreak),
        ("MISSILE.A52", missile),
        ("DUNGEON.A52", dungeon),
    ]:
        p = OUT_DIR / fname
        p.write_bytes(rom)
        used = sum(1 for b in rom if b != 0xFF)
        print(f"Wrote {p}: {len(rom)} B (active ~{used} B)")

    # Trim interior $FF runs isn't needed because 4 KiB * 4 = 16 KiB PROGMEM fits easily in ATmega644!
    # Wait: let's check AVR Flash budget: 11.3K VM + 2K fonts + 4K BIOS + 3x4K carts + ~18K host = ~47K (< 60K!)
    # Even better: RLE or trimmed prefix + 24-byte tail header for BIOS & carts cuts 16 KiB down to ~5 KiB!!
    def split_rom_tail(rom, tail_len=24):
        body = rom[:-tail_len]
        end = len(body)
        while end > 0 and body[end - 1] == 0xFF:
            end -= 1
        return body[:end], rom[-tail_len:]

    bios_b, bios_t = bios[:bios_body_end], bios[-6:]
    bios_s = bios[bios_sys_off:bios_sys_end]
    sb_b, sb_t = split_rom_tail(sbreak, 24)
    mc_b, mc_t = split_rom_tail(missile, 24)
    sd_b, sd_t = split_rom_tail(dungeon, 24)

    total_pm = len(font4) + len(font8) + len(bios_b) + len(bios_s) + 6 + len(sb_b) + 24 + len(mc_b) + 24 + len(sd_b) + 24
    hdr = [
        "/* Auto-generated by tools/gen_u5200_assets.py -- do not edit. */",
        "#pragma once",
        "#include <avr/pgmspace.h>",
        "#include <stdint.h>",
        "",
        f"#define A5200_BIOS_BODY_LEN    {len(bios_b)}u",
        f"#define A5200_BIOS_SYS_OFF     {bios_sys_off}u  /* $F000 + this = XITVBL */",
        f"#define A5200_BIOS_SYS_LEN     {len(bios_s)}u",
        f"#define A5200_SBREAK_BODY_LEN  {len(sb_b)}u",
        f"#define A5200_MISSILE_BODY_LEN {len(mc_b)}u",
        f"#define A5200_DUNGEON_BODY_LEN {len(sd_b)}u",
        "",
        fmt_c_array("a5200_font4", font4),
        "",
        fmt_c_array("a5200_font8", font8),
        "",
        fmt_c_array("a5200_bios_body", bios_b),
        fmt_c_array("a5200_bios_sys", bios_s),
        fmt_c_array("a5200_bios_tail", bios_t),
        "",
        fmt_c_array("a5200_sbreak_body", sb_b),
        fmt_c_array("a5200_sbreak_tail", sb_t),
        "",
        fmt_c_array("a5200_missile_body", mc_b),
        fmt_c_array("a5200_missile_tail", mc_t),
        "",
        fmt_c_array("a5200_dungeon_body", sd_b),
        fmt_c_array("a5200_dungeon_tail", sd_t),
        "",
    ]
    out_h = ROOT / "a5200_os_gen.h"
    out_h.write_text("\n".join(hdr))
    print(f"Wrote {out_h}: fonts=2048 + BIOS={len(bios_b)+len(bios_s)+6} + 3 carts={len(sb_b)+len(mc_b)+len(sd_b)+72} = {total_pm} B total PROGMEM!")


if __name__ == "__main__":
    main()
