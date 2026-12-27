#!/usr/bin/env python3
"""
Clean-Room 6502 Assembler & HuC6270/VCE/PSG Asset Generator for UPCE (NEC PC Engine / TurboGrafx-16, 1987):
  1. Authentic HuC6270 4-bitplane 8x8 BG Tile & 16x16 Sprite encoders
  2. Four playable 8 KiB HuCard ROMs ($E000-$FFFF) with live HuC6280 PSG music & SFX:
       - default/BONK.PCE    : Bonk's Adventure  (smooth BXR scrolling jungle, Bonk headbutt, dinos, meat)
       - default/LAZERS.PCE  : Blazing Lazers    (smooth BYR vertical space trench, Gunhed, twin lasers, boss)
       - default/BOMBER.PCE  : Bomberman '93     (classic grass/steel/brick arena, ticking bombs, blasts, foes)
       - default/SYSTEM.PCE  : Turbo System 1987 (interactive 16-color showcase, mascot sprites, PSG test)
  3. Packs trimmed ROM images into pce_os_gen.h (zero SD card required!)
"""
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "default"
OUT_DIR.mkdir(parents=True, exist_ok=True)

# Hardware I/O addresses (matching pce_io_vm.c!)
VDC_AR   = 0x2000
VDC_STAT = 0x2000
VDC_LO   = 0x2002
VDC_HI   = 0x2003
VCE_CTAL = 0x2402
VCE_CTAH = 0x2403
VCE_DL   = 0x2404
VCE_DH   = 0x2405
PSG_SEL  = 0x2800
PSG_GBAL = 0x2801
PSG_FL   = 0x2802
PSG_FH   = 0x2803
PSG_CTRL = 0x2804
PSG_BAL  = 0x2805
PSG_WAVE = 0x2806
PSG_NOIS = 0x2807
JOY_PORT = 0x3000
IRQ_MASK = 0x3402


# =========================================================================
# Clean Two-Pass NMOS 6502 Assembler
# =========================================================================
class Asm6502:
    def __init__(self, org=0xE000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (off, kind, target)

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        assert name not in self.labels, f"Duplicate label {name}"
        self.labels[name] = self.pc

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            else:
                self.buf.append(v & 0xFF)

    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((len(self.buf), "abs16", v))
                self.buf.extend((0, 0))
            else:
                self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))

    def _a16(self, op, t):
        self.buf.append(op)
        if isinstance(t, str):
            self.fixups.append((len(self.buf), "abs16", t))
            self.buf.extend((0, 0))
        else:
            self.buf.extend((t & 0xFF, (t >> 8) & 0xFF))

    def _rel(self, op, t):
        self.buf.append(op)
        self.fixups.append((len(self.buf), "rel8", t))
        self.buf.append(0)

    def _lo(self, op, lbl):
        self.buf.append(op)
        self.fixups.append((len(self.buf), "lo8", lbl))
        self.buf.append(0)

    def _hi(self, op, lbl):
        self.buf.append(op)
        self.fixups.append((len(self.buf), "hi8", lbl))
        self.buf.append(0)

    # Core 6502 opcodes
    def nop(self): self.db(0xEA)
    def sei(self): self.db(0x78)
    def cli(self): self.db(0x58)
    def cld(self): self.db(0xD8)
    def clc(self): self.db(0x18)
    def sec(self): self.db(0x38)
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

    def lda_i(self, v): self.db(0xA9, v)
    def lda_lo(self, l): self._lo(0xA9, l)
    def lda_hi(self, l): self._hi(0xA9, l)
    def lda_z(self, z): self.db(0xA5, z)
    def lda_zx(self, z): self.db(0xB5, z)
    def lda_a(self, t): self._a16(0xAD, t)
    def lda_ax(self, t): self._a16(0xBD, t)
    def lda_ay(self, t): self._a16(0xB9, t)
    def lda_iy(self, z): self.db(0xB1, z)

    def ldx_i(self, v): self.db(0xA2, v)
    def ldx_z(self, z): self.db(0xA6, z)
    def ldx_a(self, t): self._a16(0xAE, t)
    def ldy_i(self, v): self.db(0xA0, v)
    def ldy_z(self, z): self.db(0xA4, z)
    def ldy_a(self, t): self._a16(0xAC, t)

    def sta_z(self, z): self.db(0x85, z)
    def sta_zx(self, z): self.db(0x95, z)
    def sta_a(self, t): self._a16(0x8D, t)
    def sta_ax(self, t): self._a16(0x9D, t)
    def sta_ay(self, t): self._a16(0x99, t)
    def sta_iy(self, z): self.db(0x91, z)
    def stx_z(self, z): self.db(0x86, z)
    def stx_a(self, t): self._a16(0x8E, t)
    def sty_z(self, z): self.db(0x84, z)
    def sty_a(self, t): self._a16(0x8C, t)

    def adc_i(self, v): self.db(0x69, v)
    def adc_z(self, z): self.db(0x65, z)
    def adc_a(self, t): self._a16(0x6D, t)
    def sbc_i(self, v): self.db(0xE9, v)
    def sbc_z(self, z): self.db(0xE5, z)
    def and_i(self, v): self.db(0x29, v)
    def and_z(self, z): self.db(0x25, z)
    def ora_i(self, v): self.db(0x09, v)
    def ora_z(self, z): self.db(0x05, z)
    def eor_i(self, v): self.db(0x49, v)
    def eor_z(self, z): self.db(0x45, z)
    def cmp_i(self, v): self.db(0xC9, v)
    def cmp_z(self, z): self.db(0xC5, z)
    def cmp_a(self, t): self._a16(0xCD, t)
    def cpx_i(self, v): self.db(0xE0, v)
    def cpy_i(self, v): self.db(0xC0, v)
    def bit_a(self, t): self._a16(0x2C, t)

    def inc_z(self, z): self.db(0xE6, z)
    def inc_zx(self, z): self.db(0xF6, z)
    def inc_a(self, t): self._a16(0xEE, t)
    def dec_z(self, z): self.db(0xC6, z)
    def dec_zx(self, z): self.db(0xD6, z)
    def dec_a(self, t): self._a16(0xCE, t)
    def asl_z(self, z): self.db(0x06, z)
    def lsr_z(self, z): self.db(0x46, z)

    def jmp(self, t): self._a16(0x4C, t)
    def jsr(self, t): self._a16(0x20, t)
    def beq(self, t): self._rel(0xF0, t)
    def bne(self, t): self._rel(0xD0, t)
    def bcc(self, t): self._rel(0x90, t)
    def bcs(self, t): self._rel(0xB0, t)
    def bmi(self, t): self._rel(0x30, t)
    def bpl(self, t): self._rel(0x10, t)

    def link(self, size=8192, reset_lbl="start", irq_lbl="irq", nmi_lbl="irq"):
        out = bytearray(self.buf)
        for off, kind, tgt in self.fixups:
            assert tgt in self.labels, f"Undefined label {tgt}"
            t = self.labels[tgt]
            if kind == "abs16":
                out[off] = t & 0xFF
                out[off + 1] = (t >> 8) & 0xFF
            elif kind == "lo8":
                out[off] = t & 0xFF
            elif kind == "hi8":
                out[off] = (t >> 8) & 0xFF
            elif kind == "rel8":
                d = t - (self.org + off + 1)
                assert -128 <= d <= 127, f"Branch out of range to {tgt}: {d}"
                out[off] = d & 0xFF
        assert len(out) <= size - 6, f"ROM overflow: {len(out)} > {size - 6}"
        out.extend([0x00] * (size - len(out)))
        for vo, lbl in [(size - 6, nmi_lbl), (size - 4, reset_lbl), (size - 2, irq_lbl)]:
            v = self.labels[lbl]
            out[vo] = v & 0xFF
            out[vo + 1] = (v >> 8) & 0xFF
        return bytes(out)


# =========================================================================
# Authentic HuC6270 4-Bitplane Encoders (8x8 BG Tile & 16x16 Sprite!)
# Palette characters:
#   '.'=0(Trans/BG) '1'=1(Navy) '2'=2(Sky) '3'=3(Cyan) '4'=4(DGrn) '5'=5(Emrld)
#   '6'=6(Lime) '7'=7(Brick) '8'=8(Orange) '9'=9(Peach) 'A'=10(Yellow) 'B'=11(Red)
#   'C'=12(Pink) 'D'=13(Purple) 'E'=14(Steel) 'F'=15(White)
# =========================================================================
PAL_CH = {
    '.': 0, '0': 0, '1': 1, '2': 2, '3': 3, '4': 4, '5': 5, '6': 6, '7': 7,
    '8': 8, '9': 9, 'A': 10, 'B': 11, 'C': 12, 'D': 13, 'E': 14, 'F': 15,
}


def enc_pce_tile(rows8):
    """Encode 8x8 ASCII art -> 32-byte HuC6270 interleaved 4-bitplane tile."""
    assert len(rows8) == 8
    out = bytearray(32)
    for y, row in enumerate(rows8):
        assert len(row) == 8
        p0 = p1 = p2 = p3 = 0
        for x, ch in enumerate(row):
            c = PAL_CH[ch]
            m = 0x80 >> x
            if c & 1: p0 |= m
            if c & 2: p1 |= m
            if c & 4: p2 |= m
            if c & 8: p3 |= m
        out[y * 2 + 0] = p0
        out[y * 2 + 1] = p1
        out[16 + y * 2 + 0] = p2
        out[16 + y * 2 + 1] = p3
    return bytes(out)


def enc_pce_sprite(rows16):
    """Encode 16x16 ASCII art -> 128-byte HuC6270 4-bitplane sprite (4 planes x 16 words)."""
    assert len(rows16) == 16
    out = bytearray(128)
    for y, row in enumerate(rows16):
        assert len(row) == 16
        pl = [0, 0, 0, 0]
        for x, ch in enumerate(row):
            c = PAL_CH[ch]
            m = 0x8000 >> x
            for p in range(4):
                if c & (1 << p):
                    pl[p] |= m
        for p in range(4):
            w = pl[p]
            off = p * 32 + y * 2
            out[off] = w & 0xFF
            out[off + 1] = (w >> 8) & 0xFF
    return bytes(out)


# Crisp 8x8 HUD/Logo Font glyphs (rendered into 4bpp tiles with any fg color!)
FONT_5X7 = {
    '0': ["01110","10001","10011","10101","11001","10001","01110"],
    '1': ["00100","01100","00100","00100","00100","00100","01110"],
    '2': ["01110","10001","00001","00110","01000","10000","11111"],
    '3': ["11110","00001","00001","01110","00001","00001","11110"],
    '4': ["10001","10001","10001","11111","00001","00001","00001"],
    '5': ["11111","10000","11110","00001","00001","10001","01110"],
    '6': ["01110","10000","11110","10001","10001","10001","01110"],
    '7': ["11111","00001","00010","00100","01000","01000","01000"],
    '8': ["01110","10001","10001","01110","10001","10001","01110"],
    '9': ["01110","10001","10001","01111","00001","00010","01100"],
    'A': ["01110","10001","10001","11111","10001","10001","10001"],
    'B': ["11110","10001","10001","11110","10001","10001","11110"],
    'C': ["01111","10000","10000","10000","10000","10000","01111"],
    'D': ["11110","10001","10001","10001","10001","10001","11110"],
    'E': ["11111","10000","10000","11110","10000","10000","11111"],
    'F': ["11111","10000","10000","11110","10000","10000","10000"],
    'G': ["01111","10000","10000","10111","10001","10001","01110"],
    'H': ["10001","10001","10001","11111","10001","10001","10001"],
    'I': ["01110","00100","00100","00100","00100","00100","01110"],
    'K': ["10001","10010","10100","11000","10100","10010","10001"],
    'L': ["10000","10000","10000","10000","10000","10000","11111"],
    'M': ["10001","11011","10101","10101","10001","10001","10001"],
    'N': ["10001","11001","10101","10011","10001","10001","10001"],
    'O': ["01110","10001","10001","10001","10001","10001","01110"],
    'P': ["11110","10001","10001","11110","10000","10000","10000"],
    'R': ["11110","10001","10001","11110","10100","10010","10001"],
    'S': ["01111","10000","10000","01110","00001","00001","11110"],
    'T': ["11111","00100","00100","00100","00100","00100","00100"],
    'U': ["10001","10001","10001","10001","10001","10001","01110"],
    'V': ["10001","10001","10001","10001","10001","01010","00100"],
    'W': ["10001","10001","10001","10101","10101","11011","10001"],
    'X': ["10001","10001","01010","00100","01010","10001","10001"],
    'Y': ["10001","10001","01010","00100","00100","00100","00100"],
    'Z': ["11111","00001","00010","00100","01000","10000","11111"],
    '-': ["00000","00000","00000","11111","00000","00000","00000"],
    '!': ["00100","00100","00100","00100","00100","00000","00100"],
    '+': ["00000","00100","00100","11111","00100","00100","00000"],
    ' ': ["00000","00000","00000","00000","00000","00000","00000"],
}


def make_glyph_tile(ch, fg_ch='F', bg_ch='.'):
    g = FONT_5X7[ch]
    rows = [bg_ch * 8]
    for r in g:
        rows.append(bg_ch + "".join(fg_ch if c == '1' else bg_ch for c in r) + bg_ch + bg_ch)
    return enc_pce_tile(rows)


# =========================================================================
# Shared 6502 Helper Subroutines for HuC6270 VDC, VCE, PSG & TurboPad
# =========================================================================
def emit_vdc_reg(a, reg, val16):
    a.lda_i(reg); a.sta_a(VDC_AR)
    a.lda_i(val16 & 0xFF); a.sta_a(VDC_LO)
    a.lda_i((val16 >> 8) & 0xFF); a.sta_a(VDC_HI)


def emit_vce_bg(a, grb9):
    a.lda_i(0); a.sta_a(VCE_CTAL); a.sta_a(VCE_CTAH)
    a.lda_i(grb9 & 0xFF); a.sta_a(VCE_DL)
    a.lda_i((grb9 >> 8) & 1); a.sta_a(VCE_DH)


def emit_common_subs(a, z_ptr=0x00, z_cnt=0x02, z_dir=0x04, z_btn=0x05, z_vbl=0x06):
    """Emit reusable 6502 subroutines:
      - upload_vram: copies (z_cnt)*256 bytes from (z_ptr) to VDC VWR ($02)
      - read_pad:    reads authentic 4-bit muxed TurboPad -> z_dir (0..3 active-HIGH), z_btn (0..3 active-HIGH)
      - psg_init:    loads 32-byte 5-bit square/pulse wavetables into HuC6280 PSG ch 0, 1, 2
      - satb_set:    writes sprite X (0..15) from WRAM shadow $0200..$02FF to VDC SATB ($3E00)
    """
    # upload_vram: A = page count (256 B chunks), z_ptr = source address, MAWR already set!
    a.label("upload_vram")
    a.sta_z(z_cnt)
    a.lda_i(0x02); a.sta_a(VDC_AR)
    a.ldy_i(0)
    a.label("uv_lp")
    a.lda_iy(z_ptr); a.sta_a(VDC_LO); a.iny()
    a.lda_iy(z_ptr); a.sta_a(VDC_HI); a.iny()
    a.bne("uv_lp")
    a.inc_z(z_ptr + 1)
    a.dec_z(z_cnt)
    a.bne("uv_lp")
    a.rts()

    # read_pad: active-HIGH z_dir (b0=U, b1=R, b2=D, b3=L) & z_btn (b0=I, b1=II, b2=SEL, b3=RUN)
    a.label("read_pad")
    a.lda_i(0x01); a.sta_a(JOY_PORT)  # SEL=1 -> D-Pad
    a.lda_a(JOY_PORT); a.eor_i(0xFF); a.and_i(0x0F); a.sta_z(z_dir)
    a.lda_i(0x00); a.sta_a(JOY_PORT)  # SEL=0 -> Buttons I/II/SEL/RUN
    a.lda_a(JOY_PORT); a.eor_i(0xFF); a.and_i(0x0F); a.sta_z(z_btn)
    a.rts()

    # psg_init: upload 50% square wave to ch0, 25% pulse to ch1, 37% lead to ch2, max global bal
    a.label("psg_init")
    a.lda_i(0xFF); a.sta_a(PSG_GBAL)
    a.ldx_i(0)
    a.label("pi_ch")
    a.stx_a(PSG_SEL)
    a.lda_i(0xFF); a.sta_a(PSG_BAL)
    a.lda_i(0x40); a.sta_a(PSG_CTRL)  # Reset wavetable index
    a.ldy_i(0)
    a.label("pi_w")
    a.lda_i(28)
    a.cpy_i(16); a.bcc("pi_hi")
    a.lda_i(4)
    a.label("pi_hi")
    a.cpx_i(1); a.bne("pi_st")
    a.cpy_i(8); a.bcc("pi_st")
    a.lda_i(4)
    a.label("pi_st")
    a.sta_a(PSG_WAVE)
    a.iny(); a.cpy_i(32); a.bne("pi_w")
    a.inx(); a.cpx_i(3); a.bne("pi_ch")
    # Also enable ch4 balance for noise percussion/SFX!
    a.lda_i(4); a.sta_a(PSG_SEL)
    a.lda_i(0xFF); a.sta_a(PSG_BAL)
    a.rts()

    # flush_satb: upload 16 sprites (128 B = 64 words) from WRAM $0200..$027F to VDC $3E00
    a.label("flush_satb")
    emit_vdc_reg(a, 0x00, 0x3E00)
    a.lda_i(0x02); a.sta_a(VDC_AR)
    a.ldx_i(0)
    a.label("fs_lp")
    a.lda_ax(0x0200); a.sta_a(VDC_LO); a.inx()
    a.lda_ax(0x0200); a.sta_a(VDC_HI); a.inx()
    a.cpx_i(128); a.bne("fs_lp")
    emit_vdc_reg(a, 0x13, 0x3E00)
    a.rts()

    # VBlank IRQ1 handler
    a.label("irq")
    a.pha()
    a.lda_a(VDC_STAT)  # Ack HuC6270 VBlank IRQ
    a.inc_z(z_vbl)
    a.pla()
    a.rti()


# =========================================================================
# Shared Iconic 16x16 PC Engine Mascot Sprites!
# =========================================================================
SPR_BONK_0 = enc_pce_sprite([
    "....88888.......",
    "...8899999......",
    "..8999FF999.....",
    "..9999FF9999....",
    "..9999999999....",
    "..9999199199....",
    "..9999999999....",
    "...99999999.....",
    "....999999......",
    "...99999999.....",
    "...99BBBB99.....",
    "....BBBBBB......",
    "....BB..BB......",
    "...99....99.....",
    "...77....77.....",
    "................",
])

SPR_BONK_1 = enc_pce_sprite([
    "....88888.......",
    "...8899999......",
    "..8999FF999.....",
    "..9999FF9999....",
    "..9999999999....",
    "..9999199199....",
    "..9999999999....",
    "...99999999.....",
    "....999999......",
    "...99999999.....",
    "....9BBBB9......",
    "....BBBBBB......",
    ".....BBBB.......",
    "....99..99......",
    "....77..77......",
    "................",
])

SPR_BONK_SPIN = enc_pce_sprite([
    "................",
    ".....999999.....",
    "...9999FF9999...",
    "..99999FF99999..",
    "..999999999999..",
    "..991999999199..",
    "..999999999999..",
    "...99BBBBBB99...",
    "....BBBBBBBB....",
    "....88BBBB88....",
    ".....888888.....",
    "......7777......",
    "................",
    "................",
    "................",
    "................",
])

SPR_DINO_G = enc_pce_sprite([
    ".........AA.....",
    ".......55555....",
    "......55F1555...",
    ".....55555555...",
    "....A5555555....",
    "...A555555......",
    "..55555FF55.....",
    ".55555FFFF55....",
    "555555FFFF55....",
    "445555FFFF5.....",
    "...55555555.....",
    "...555..555.....",
    "...44....44.....",
    "..444....444....",
    "................",
    "................",
])

SPR_DINO_P = enc_pce_sprite([
    ".........CC.....",
    ".......DDDDD....",
    "......DDF1DDD...",
    ".....DDDDDDDD...",
    "....CDDDDDDD....",
    "...CDDDDDD......",
    "..DDDDDFFDD.....",
    ".DDDDDFFFFDD....",
    "DDDDDDFFFFDD....",
    "11DDDDFFFFD.....",
    "...DDDDDDDD.....",
    "...DDD..DDD.....",
    "...11....11.....",
    "..111....111....",
    "................",
    "................",
])

SPR_MEAT = enc_pce_sprite([
    "................",
    ".....777777.....",
    "...7788888877...",
    "..78888FF88887..",
    "..788888888887..",
    ".FF7888888887FF.",
    "FFF7788888877FFF",
    ".FF..777777..FF.",
    "................",
    "................",
    "................",
    "................",
    "................",
    "................",
    "................",
    "................",
])

SPR_FLOWER = enc_pce_sprite([
    ".....AAAAAA.....",
    "...AA888888AA...",
    "..AA8AA11AA8AA..",
    "..A8AAAAAAAA8A..",
    "..A8AA1AA1AA8A..",
    "..AA8AAAAAA8AA..",
    "...AA888888AA...",
    ".....AAAAAA.....",
    ".......55.......",
    ".....665566.....",
    "....66655666....",
    ".......55.......",
    "......4554......",
    ".....444444.....",
    "................",
    "................",
])

SPR_GUNHED = enc_pce_sprite([
    ".......FF.......",
    "......FFFF......",
    "......F33F......",
    ".....FF33FF.....",
    ".....FFFFFF.....",
    "....EFF33FFE....",
    "...EEFFFFFFEE...",
    "..BBFFFFFFFFBB..",
    ".BBBFFEEEEFFBBB.",
    "BBBBFFEEEEEFFBBB",
    "BB..FFEEEEFF..BB",
    "....EE....EE....",
    "....AA....AA....",
    "....88....88....",
    "....B......B....",
    "................",
])

SPR_LASER = enc_pce_sprite([
    "....3......3....",
    "....3......3....",
    "...3A......A3...",
    "...3A......A3...",
    "...3F......F3...",
    "...3F......F3...",
    "...3A......A3...",
    "...3A......A3...",
    "....3......3....",
    "....3......3....",
    "................",
    "................",
    "................",
    "................",
    "................",
    "................",
])

SPR_UFO_EN = enc_pce_sprite([
    "................",
    ".....BBBBBB.....",
    "...BB888888BB...",
    "..BB88AAAA88BB..",
    ".BB88AAFFAA88BB.",
    "BBB8888888888BBB",
    "B..BBBBBBBBBB..B",
    "....BB....BB....",
    "...88......88...",
    "..AA........AA..",
    "................",
    "................",
    "................",
    "................",
    "................",
    "................",
])

SPR_BOSS = enc_pce_sprite([
    "..EE..DDDD..EE..",
    ".EEEDDDDDDDDEEE.",
    "EEEDDCCDDCCDDDEE",
    "EEDDDCCFFCCDDDEE",
    "EDDDDDFFFFDDDDDE",
    "EDDDCCAAAAccDDDE".replace('c', 'C'),
    "EDDDDDAAAAADDDDE",
    "EEEDDDDDDDDDDEEE",
    ".EEEDDBBBBDDDEE.",
    "..EEDDB88BDDEE..",
    "...EE.B88B.EE...",
    "......B..B......",
    ".....A....A.....",
    "................",
    "................",
    "................",
])

SPR_BOOM = enc_pce_sprite([
    "......B..B......",
    "..B...8..8...B..",
    "...8..A88A..8...",
    "....8AAFFAA8....",
    "..B8AAFFFFAA8B..",
    "...8AFFFFFFA8...",
    ".B8AFFFFFFFFA8B.",
    "...8AFFFFFFA8...",
    "..B8AAFFFFAA8B..",
    "....8AAFFAA8....",
    "...8..A88A..8...",
    "..B...8..8...B..",
    "......B..B......",
    "................",
    "................",
    "................",
])

SPR_BOMBER = enc_pce_sprite([
    ".......CC.......",
    ".......CC.......",
    ".....FFFFFF.....",
    "....FFFFFFFF....",
    "...FFF9999FFF...",
    "...FF919919FF...",
    "...FF999999FF...",
    "....FFFFFFFF....",
    "....22222222....",
    "...CC22AA22CC...",
    "...CC222222CC...",
    "....22222222....",
    ".....22..22.....",
    "....CC....CC....",
    "....CC....CC....",
    "................",
])

SPR_BOMB = enc_pce_sprite([
    "........AA......",
    ".......88A......",
    "......EE........",
    ".....111111.....",
    "....11EE1111....",
    "...11EF111111...",
    "...11E1111111...",
    "...1111111111...",
    "...1111111111...",
    "....11111111....",
    ".....111111.....",
    "................",
    "................",
    "................",
    "................",
    "................",
])

SPR_BALLOM = enc_pce_sprite([
    "................",
    ".....888888.....",
    "...8888888888...",
    "..888888888888..",
    "..888F188F1888..",
    "..888FF88FF888..",
    "..888888888888..",
    "..888111111888..",
    "...8888888888...",
    "....88888888....",
    ".....88..88.....",
    "....77....77....",
    "................",
    "................",
    "................",
    "................",
])


# =========================================================================
# 1. BONK.PCE — Bonk's Adventure (1989 Hudson Soft Flagship Platformer!)
# =========================================================================
def build_bonk():
    a = Asm6502(org=0xE000)
    # ZP variables
    Z_PTR = 0x00; Z_CNT = 0x02; Z_DIR = 0x04; Z_BTN = 0x05; Z_VBL = 0x06
    Z_PX = 0x10; Z_PY = 0x11; Z_VY = 0x12; Z_SPIN = 0x13; Z_FACE = 0x14
    Z_BXR = 0x15; Z_D1X = 0x16; Z_D2X = 0x17; Z_MX = 0x18; Z_FX = 0x19
    Z_SCORE = 0x1A; Z_MSTEP = 0x1B; Z_MTMR = 0x1C; Z_SFX = 0x1D; Z_LVBL = 0x1E

    # Tile indices (0=empty sky, 1..10='0'..'9', 11..18='B','O','N','K','S','C','R','E',
    #               20=grass_top, 21=dirt, 22=cloud_l, 23=cloud_r, 24=trunk, 25=leaf, 26=plat)
    HUD_CHARS = "0123456789BONKSCRE"
    T_GRASS = 20; T_DIRT = 21; T_CL = 22; T_CR = 23; T_TRUNK = 24; T_LEAF = 25; T_PLAT = 26

    a.label("start")
    a.sei(); a.cld(); a.ldx_i(0xFF); a.txs()
    a.lda_i(0x00); a.sta_a(IRQ_MASK)  # Enable IRQ1 (VDC VBlank)
    emit_vce_bg(a, (3 << 6) | (1 << 3) | 7)  # Vibrant Sky Blue backdrop!

    # Upload 27 8x8 BG tiles (27*32 = 864 B -> 4 pages = 1024 B) to VRAM $1000
    emit_vdc_reg(a, 0x00, 0x1000)
    a.lda_lo("bonk_tiles"); a.sta_z(Z_PTR)
    a.lda_hi("bonk_tiles"); a.sta_z(Z_PTR + 1)
    a.lda_i(4); a.jsr("upload_vram")

    # Upload 7 16x16 Sprites (7*128 = 896 B -> 4 pages = 1024 B) to VRAM $2000
    emit_vdc_reg(a, 0x00, 0x2000)
    a.lda_lo("bonk_sprites"); a.sta_z(Z_PTR)
    a.lda_hi("bonk_sprites"); a.sta_z(Z_PTR + 1)
    a.lda_i(4); a.jsr("upload_vram")

    # Upload 32x24 BAT Tilemap (32*24*2 = 1536 B -> 6 pages) to VRAM $0000
    emit_vdc_reg(a, 0x00, 0x0000)
    a.lda_lo("bonk_bat"); a.sta_z(Z_PTR)
    a.lda_hi("bonk_bat"); a.sta_z(Z_PTR + 1)
    a.lda_i(6); a.jsr("upload_vram")

    # Zero SATB WRAM shadow ($0200..$027F)
    a.lda_i(0); a.ldx_i(0)
    a.label("b_zsat")
    a.sta_ax(0x0200); a.inx(); a.cpx_i(128); a.bne("b_zsat")

    a.jsr("psg_init")
    # Init state
    a.lda_i(48); a.sta_z(Z_PX)
    a.lda_i(144); a.sta_z(Z_PY)
    a.lda_i(0); a.sta_z(Z_VY); a.sta_z(Z_SPIN); a.sta_z(Z_FACE); a.sta_z(Z_BXR)
    a.sta_z(Z_SCORE); a.sta_z(Z_MSTEP); a.sta_z(Z_MTMR); a.sta_z(Z_SFX)
    a.lda_i(116); a.sta_z(Z_D1X)
    a.lda_i(78); a.sta_z(Z_D2X)
    a.lda_i(132); a.sta_z(Z_MX)
    a.lda_i(22); a.sta_z(Z_FX)

    # Enable BG + Sprites + VBlank IRQ1, RCR = 64 + 16 (fixed 2-row HUD!)
    emit_vdc_reg(a, 0x06, 64 + 16)
    emit_vdc_reg(a, 0x05, 0x00C8)
    a.cli()

    # ---- Main 60 Hz Loop ----
    a.label("b_loop")
    a.lda_z(Z_VBL); a.sta_z(Z_LVBL)
    a.label("b_wv")
    a.lda_z(Z_VBL); a.cmp_z(Z_LVBL); a.beq("b_wv")

    # Music tick every 10 frames (cheerful tropical HuC6280 2-ch melody + drum!)
    a.dec_z(Z_MTMR); a.bpl("b_pad")
    a.lda_i(9); a.sta_z(Z_MTMR)
    a.ldx_z(Z_MSTEP)
    # Ch0 lead melody
    a.lda_i(0); a.sta_a(PSG_SEL)
    a.lda_ax("bonk_m0_lo"); a.sta_a(PSG_FL)
    a.lda_ax("bonk_m0_hi"); a.sta_a(PSG_FH)
    a.lda_i(0x98); a.sta_a(PSG_CTRL)
    # Ch1 bouncy bass
    a.lda_i(1); a.sta_a(PSG_SEL)
    a.lda_ax("bonk_m1_lo"); a.sta_a(PSG_FL)
    a.lda_ax("bonk_m1_hi"); a.sta_a(PSG_FH)
    a.lda_i(0x94); a.sta_a(PSG_CTRL)
    # Ch4 tropical shaker beat on odd steps
    a.lda_i(4); a.sta_a(PSG_SEL)
    a.txa(); a.and_i(1); a.beq("b_nodrum")
    a.lda_i(0x96); a.sta_a(PSG_NOIS); a.lda_i(0x8D); a.sta_a(PSG_CTRL); a.jmp("b_madv")
    a.label("b_nodrum")
    a.lda_i(0x00); a.sta_a(PSG_CTRL)
    a.label("b_madv")
    a.inx(); a.txa(); a.and_i(15); a.sta_z(Z_MSTEP)

    # Read TurboPad
    a.label("b_pad")
    a.jsr("read_pad")
    # Right (b1) -> walk right + scroll BXR!
    a.lda_z(Z_DIR); a.and_i(0x02); a.beq("b_nright")
    a.lda_i(0); a.sta_z(Z_FACE)
    a.inc_z(Z_BXR); a.inc_z(Z_BXR)
    a.lda_z(Z_PX); a.cmp_i(110); a.bcs("b_nright"); a.inc_z(Z_PX)
    a.label("b_nright")
    # Left (b3)
    a.lda_z(Z_DIR); a.and_i(0x08); a.beq("b_nleft")
    a.lda_i(1); a.sta_z(Z_FACE)
    a.dec_z(Z_BXR); a.dec_z(Z_BXR)
    a.lda_z(Z_PX); a.cmp_i(18); a.bcc("b_nleft"); a.dec_z(Z_PX)
    a.label("b_nleft")
    # Button I (b0) = Jump, Button II (b1) = Spin-Bonk!
    a.lda_z(Z_BTN); a.and_i(0x03); a.beq("b_phys")
    a.lda_z(Z_PY); a.cmp_i(144); a.bcc("b_chkspin")
    a.lda_i(0xF9); a.sta_z(Z_VY)  # Jump velocity -7
    a.lda_i(2); a.sta_a(PSG_SEL); a.lda_i(180); a.sta_a(PSG_FL); a.lda_i(0); a.sta_a(PSG_FH)
    a.lda_i(0x9C); a.sta_a(PSG_CTRL); a.lda_i(8); a.sta_z(Z_SFX)
    a.label("b_chkspin")
    a.lda_z(Z_BTN); a.and_i(0x02); a.beq("b_phys")
    a.lda_i(16); a.sta_z(Z_SPIN)

    # Gravity & Spin decay
    a.label("b_phys")
    a.lda_z(Z_SFX); a.beq("b_nosfx")
    a.dec_z(Z_SFX); a.bne("b_nosfx")
    a.lda_i(2); a.sta_a(PSG_SEL); a.lda_i(0); a.sta_a(PSG_CTRL)
    a.label("b_nosfx")
    a.lda_z(Z_SPIN); a.beq("b_grav"); a.dec_z(Z_SPIN)
    a.label("b_grav")
    a.clc(); a.lda_z(Z_PY); a.adc_z(Z_VY); a.sta_z(Z_PY)
    a.cmp_i(144); a.bcc("b_air")
    a.lda_i(144); a.sta_z(Z_PY); a.lda_i(0); a.sta_z(Z_VY); a.jmp("b_mv")
    a.label("b_air")
    a.lda_z(Z_VBL); a.and_i(1); a.bne("b_mv")
    a.inc_z(Z_VY)

    # Gentle world parallax & dino patrol!
    a.label("b_mv")
    a.lda_z(Z_VBL); a.and_i(3); a.bne("b_draw")
    a.inc_z(Z_BXR)  # Gentle automatic scenic scroll when idle!
    a.dec_z(Z_D1X); a.lda_z(Z_D1X); a.cmp_i(8); a.bcs("b_d2"); a.lda_i(148); a.sta_z(Z_D1X)
    a.label("b_d2")
    a.inc_z(Z_D2X); a.lda_z(Z_D2X); a.cmp_i(140); a.bcc("b_draw"); a.lda_i(16); a.sta_z(Z_D2X)

    # Write BXR + 5 Sprites into SATB WRAM shadow ($0200..$0227) & flush!
    a.label("b_draw")
    a.lda_i(0x07); a.sta_a(VDC_AR); a.lda_z(Z_BXR); a.sta_a(VDC_LO); a.lda_i(0); a.sta_a(VDC_HI)

    # Helper macro to pack sprite `idx` (0..4) into $0200 + idx*8
    def put_spr(idx, x_zp, y_const_or_zp, pat_const, hflip_zp=None):
        b = 0x0200 + idx * 8
        if isinstance(y_const_or_zp, int):
            y16 = y_const_or_zp + 64
            a.lda_i(y16 & 0xFF); a.sta_a(b + 0)
            a.lda_i(y16 >> 8); a.sta_a(b + 1)
        else:
            a.clc(); a.lda_z(y_const_or_zp[0]); a.adc_i(64); a.sta_a(b + 0)
            a.lda_i(0); a.adc_i(0); a.sta_a(b + 1)
        a.clc(); a.lda_z(x_zp); a.adc_i(32); a.sta_a(b + 2)
        a.lda_i(0); a.adc_i(0); a.sta_a(b + 3)
        if pat_const is not None:
            a.lda_i((pat_const << 1) & 0xFF); a.sta_a(b + 4)
            a.lda_i(0); a.sta_a(b + 5)
        a.lda_i(0x80); a.sta_a(b + 6)
        if hflip_zp is not None:
            a.lda_z(hflip_zp); a.beq(f"nf_{idx}")
            a.lda_i(0x08); a.jmp(f"sf_{idx}")
            a.label(f"nf_{idx}"); a.lda_i(0x00)
            a.label(f"sf_{idx}"); a.sta_a(b + 7)
        else:
            a.lda_i(0x00); a.sta_a(b + 7)

    # SP0: Bonk (animated walk / spin-bonk!)
    put_spr(0, Z_PX, (Z_PY,), None, Z_FACE)
    a.lda_z(Z_SPIN); a.beq("b_walk")
    a.lda_i(2 << 1); a.jmp("b_bpat")
    a.label("b_walk")
    a.lda_z(Z_VBL); a.and_i(8); a.beq("b_w0")
    a.lda_i(1 << 1); a.jmp("b_bpat")
    a.label("b_w0"); a.lda_i(0)
    a.label("b_bpat"); a.sta_a(0x0204); a.lda_i(0); a.sta_a(0x0205)

    # SP1: Green Dino on ground (y=144), SP2: Purple Dino on upper platform (y=88),
    # SP3: Giant Meat (y=72), SP4: Smiley Flower (y=144)
    put_spr(1, Z_D1X, 144, 3)
    put_spr(2, Z_D2X, 88, 4)
    put_spr(3, Z_MX, 72, 5)
    put_spr(4, Z_FX, 144, 6)

    a.jsr("flush_satb")
    a.jmp("b_loop")

    emit_common_subs(a, Z_PTR, Z_CNT, Z_DIR, Z_BTN, Z_VBL)

    # Music tables (16-step cheerful prehistoric melody & bass, HuC6280 12-bit periods!)
    # Notes: C5=214, D5=190, E5=170, F5=160, G5=143, A5=127, C6=107
    m0 = [214, 170, 143, 170, 127, 143, 170, 190, 214, 170, 143, 107, 127, 143, 170, 214]
    m1 = [427, 427, 320, 320, 381, 381, 285, 285, 427, 427, 320, 320, 285, 320, 381, 427]
    a.label("bonk_m0_lo"); a.db(*[v & 0xFF for v in m0])
    a.label("bonk_m0_hi"); a.db(*[v >> 8 for v in m0])
    a.label("bonk_m1_lo"); a.db(*[v & 0xFF for v in m1])
    a.label("bonk_m1_hi"); a.db(*[v >> 8 for v in m1])

    # Build 27 4bpp BG tiles
    tiles = [bytes(32)]  # Tile 0: empty sky
    for i, ch in enumerate(HUD_CHARS):
        fg = 'A' if i < 10 else 'F'
        tiles.append(make_glyph_tile(ch, fg_ch=fg, bg_ch='.'))
    while len(tiles) < 20:
        tiles.append(bytes(32))
    # 20: Lush Emerald Grass + Lime highlight + Terracotta soil
    tiles.append(enc_pce_tile([
        "66566656", "55655655", "55555555", "45455454",
        "74774774", "77877787", "77777777", "78777877",
    ]))
    # 21: Prehistoric Terracotta Dirt Brick
    tiles.append(enc_pce_tile([
        "78887788", "87778877", "77777777", "77747777",
        "77887888", "88778777", "77777777", "74777774",
    ]))
    # 22 & 23: Fluffy White/Cyan Cloud
    tiles.append(enc_pce_tile([
        "....FFFF", "..FFFFFF", ".FFFFFFF", "FFFFFFFF",
        "FFFFFFF3", ".3333333", "........", "........",
    ]))
    tiles.append(enc_pce_tile([
        "FFFF....", "FFFFFF..", "FFFFFFF.", "FFFFFFFF",
        "3FFFFFFF", "3333333.", "........", "........",
    ]))
    # 24: Palm Tree Trunk
    tiles.append(enc_pce_tile([
        "..7887..", "..7787..", "..7887..", "..7777..",
        "..7887..", "..7787..", "..7887..", "..7777..",
    ]))
    # 25: Lush Palm Frond Canopy
    tiles.append(enc_pce_tile([
        "..6666..", ".665566.", "65544556", "55455455",
        "45566554", ".445544.", "..4444..", "........",
    ]))
    # 26: Floating Stone Ruins Platform
    tiles.append(enc_pce_tile([
        "FFFFFFFF", "EEEEEEEE", "E99EE99E", "EE7EE7EE",
        "E777777E", "11111111", "........", "........",
    ]))
    while len(tiles) < 32:
        tiles.append(bytes(32))
    a.label("bonk_tiles")
    for t in tiles:
        a.db(t)

    # 7 Sprites (padded to 8 = 1024 B)
    a.label("bonk_sprites")
    for s in [SPR_BONK_0, SPR_BONK_1, SPR_BONK_SPIN, SPR_DINO_G, SPR_DINO_P, SPR_MEAT, SPR_FLOWER, bytes(128)]:
        a.db(s)

    # Build 32x24 BAT Tilemap!
    bat = [[0] * 32 for _ in range(24)]
    # Row 0: HUD "BONK  SCORE 000"
    hud_str = "BONK   SCORE 000"
    for x, ch in enumerate(hud_str):
        if ch in HUD_CHARS:
            bat[0][2 + x] = 1 + HUD_CHARS.index(ch)
    # Fluffy clouds (rows 3..5)
    for cx in [2, 10, 18, 26]:
        bat[3][cx] = T_CL; bat[3][cx + 1] = T_CR
    for cx in [6, 15, 23]:
        bat[5][cx] = T_CL; bat[5][cx + 1] = T_CR
    # Palm trees (cols 4, 16, 28)
    for px in [4, 16, 28]:
        for py in range(14, 20):
            bat[py][px] = T_TRUNK
        bat[13][px] = T_LEAF; bat[13][px - 1] = T_LEAF; bat[13][px + 1] = T_LEAF
        bat[12][px] = T_LEAF
    # Floating prehistoric stone platforms (row 13)
    for x in range(8, 13): bat[13][x] = T_PLAT
    for x in range(20, 25): bat[13][x] = T_PLAT
    # Lush Grass & Terracotta ground (rows 20..23)
    for x in range(32):
        bat[20][x] = T_GRASS
        for y in range(21, 24):
            bat[y][x] = T_DIRT

    a.label("bonk_bat")
    for row in bat:
        for w in row:
            a.dw(w)

    return a.link(size=8192)


# =========================================================================
# 2. LAZERS.PCE — Blazing Lazers / Gunhed (1989 Compile Vertical Shmup!)
# =========================================================================
def build_lazers():
    a = Asm6502(org=0xE000)
    Z_PTR = 0x00; Z_CNT = 0x02; Z_DIR = 0x04; Z_BTN = 0x05; Z_VBL = 0x06
    Z_PX = 0x10; Z_PY = 0x11; Z_LX = 0x12; Z_LY = 0x13; Z_LA = 0x14
    Z_E1X = 0x15; Z_E1Y = 0x16; Z_E2X = 0x17; Z_E2Y = 0x18
    Z_BX = 0x19; Z_BD = 0x1A; Z_BYR = 0x1B; Z_EXP = 0x1C
    Z_MSTEP = 0x1D; Z_MTMR = 0x1E; Z_LVBL = 0x1F; Z_SFX = 0x20

    HUD_CHARS = "0123456789LAZERSCO"
    T_STAR1 = 20; T_STAR2 = 21; T_WALL_L = 22; T_WALL_R = 23; T_VENT = 24

    a.label("start")
    a.sei(); a.cld(); a.ldx_i(0xFF); a.txs()
    a.lda_i(0x00); a.sta_a(IRQ_MASK)
    emit_vce_bg(a, 0x000)  # Deep Space Black!

    emit_vdc_reg(a, 0x00, 0x1000)
    a.lda_lo("lz_tiles"); a.sta_z(Z_PTR)
    a.lda_hi("lz_tiles"); a.sta_z(Z_PTR + 1)
    a.lda_i(4); a.jsr("upload_vram")

    emit_vdc_reg(a, 0x00, 0x2000)
    a.lda_lo("lz_sprites"); a.sta_z(Z_PTR)
    a.lda_hi("lz_sprites"); a.sta_z(Z_PTR + 1)
    a.lda_i(3); a.jsr("upload_vram")

    emit_vdc_reg(a, 0x00, 0x0000)
    a.lda_lo("lz_bat"); a.sta_z(Z_PTR)
    a.lda_hi("lz_bat"); a.sta_z(Z_PTR + 1)
    a.lda_i(8); a.jsr("upload_vram")  # Full 32x32 vertical-scroll map!

    a.lda_i(0); a.ldx_i(0)
    a.label("l_zsat")
    a.sta_ax(0x0200); a.inx(); a.cpx_i(128); a.bne("l_zsat")

    a.jsr("psg_init")
    a.lda_i(72); a.sta_z(Z_PX); a.lda_i(154); a.sta_z(Z_PY)
    a.lda_i(72); a.sta_z(Z_LX); a.lda_i(110); a.sta_z(Z_LY); a.lda_i(1); a.sta_z(Z_LA)
    a.lda_i(34); a.sta_z(Z_E1X); a.lda_i(68); a.sta_z(Z_E1Y)
    a.lda_i(110); a.sta_z(Z_E2X); a.lda_i(94); a.sta_z(Z_E2Y)
    a.lda_i(72); a.sta_z(Z_BX); a.lda_i(1); a.sta_z(Z_BD)
    a.lda_i(0); a.sta_z(Z_BYR); a.sta_z(Z_EXP); a.sta_z(Z_MSTEP); a.sta_z(Z_MTMR); a.sta_z(Z_SFX)

    emit_vdc_reg(a, 0x06, 64 + 16)  # Fixed 2-row space HUD!
    emit_vdc_reg(a, 0x05, 0x00C8)
    a.cli()

    # ---- Main 60 Hz Loop ----
    a.label("l_loop")
    a.lda_z(Z_VBL); a.sta_z(Z_LVBL)
    a.label("l_wv")
    a.lda_z(Z_VBL); a.cmp_z(Z_LVBL); a.beq("l_wv")

    # Fast vertical scroll downward (BYR -= 2 every frame!)
    a.dec_z(Z_BYR); a.dec_z(Z_BYR)

    # Energetic Compile-style 16-bit synth arpeggio every 6 frames!
    a.dec_z(Z_MTMR); a.bpl("l_pad")
    a.lda_i(5); a.sta_z(Z_MTMR)
    a.ldx_z(Z_MSTEP)
    a.lda_i(0); a.sta_a(PSG_SEL)
    a.lda_ax("lz_m0_lo"); a.sta_a(PSG_FL); a.lda_ax("lz_m0_hi"); a.sta_a(PSG_FH)
    a.lda_i(0x98); a.sta_a(PSG_CTRL)
    a.lda_i(1); a.sta_a(PSG_SEL)
    a.lda_ax("lz_m1_lo"); a.sta_a(PSG_FL); a.lda_ax("lz_m1_hi"); a.sta_a(PSG_FH)
    a.lda_i(0x94); a.sta_a(PSG_CTRL)
    a.inx(); a.txa(); a.and_i(15); a.sta_z(Z_MSTEP)

    a.label("l_pad")
    a.jsr("read_pad")
    # 8-way Gunhed fighter movement
    a.lda_z(Z_DIR); a.and_i(0x02); a.beq("l_nl")
    a.lda_z(Z_PX); a.cmp_i(124); a.bcs("l_nl"); a.inc_z(Z_PX); a.inc_z(Z_PX)
    a.label("l_nl")
    a.lda_z(Z_DIR); a.and_i(0x08); a.beq("l_nu")
    a.lda_z(Z_PX); a.cmp_i(20); a.bcc("l_nu"); a.dec_z(Z_PX); a.dec_z(Z_PX)
    a.label("l_nu")
    a.lda_z(Z_DIR); a.and_i(0x01); a.beq("l_nd")
    a.lda_z(Z_PY); a.cmp_i(60); a.bcc("l_nd"); a.dec_z(Z_PY); a.dec_z(Z_PY)
    a.label("l_nd")
    a.lda_z(Z_DIR); a.and_i(0x04); a.beq("l_nf")
    a.lda_z(Z_PY); a.cmp_i(168); a.bcs("l_nf"); a.inc_z(Z_PY); a.inc_z(Z_PY)
    a.label("l_nf")
    # Fire Twin Ion Lasers (Button I/II)
    a.lda_z(Z_BTN); a.and_i(0x03); a.beq("l_bul")
    a.lda_z(Z_LA); a.bne("l_bul")
    a.lda_i(1); a.sta_z(Z_LA)
    a.lda_z(Z_PX); a.sta_z(Z_LX)
    a.sec(); a.lda_z(Z_PY); a.sbc_i(12); a.sta_z(Z_LY)
    a.lda_i(2); a.sta_a(PSG_SEL); a.lda_i(95); a.sta_a(PSG_FL); a.lda_i(0); a.sta_a(PSG_FH)
    a.lda_i(0x9C); a.sta_a(PSG_CTRL); a.lda_i(6); a.sta_z(Z_SFX)

    # Step Laser & SFX
    a.label("l_bul")
    a.lda_z(Z_SFX); a.beq("l_nsfx")
    a.dec_z(Z_SFX); a.bne("l_nsfx")
    a.lda_i(2); a.sta_a(PSG_SEL); a.lda_i(0); a.sta_a(PSG_CTRL)
    a.lda_i(4); a.sta_a(PSG_SEL); a.lda_i(0); a.sta_a(PSG_CTRL)
    a.label("l_nsfx")
    a.lda_z(Z_LA); a.beq("l_en")
    a.sec(); a.lda_z(Z_LY); a.sbc_i(5); a.sta_z(Z_LY)
    a.cmp_i(24); a.bcs("l_en")
    # Re-fire demo laser automatically when reaching boss/top!
    a.lda_z(Z_PX); a.sta_z(Z_LX); a.sec(); a.lda_z(Z_PY); a.sbc_i(12); a.sta_z(Z_LY)
    # Trigger brief boss explosion flash & LFSR crunch!
    a.lda_i(10); a.sta_z(Z_EXP)
    a.lda_i(4); a.sta_a(PSG_SEL); a.lda_i(0x88); a.sta_a(PSG_NOIS); a.lda_i(0x96); a.sta_a(PSG_CTRL)
    a.lda_i(8); a.sta_z(Z_SFX)

    # Swoop Boss & Red Interceptors
    a.label("l_en")
    a.lda_z(Z_EXP); a.beq("l_noex"); a.dec_z(Z_EXP)
    a.label("l_noex")
    a.lda_z(Z_VBL); a.and_i(1); a.bne("l_draw")
    a.clc(); a.lda_z(Z_BX); a.adc_z(Z_BD); a.sta_z(Z_BX)
    a.cmp_i(118); a.bcc("l_bl")
    a.lda_i(0xFF); a.sta_z(Z_BD)
    a.label("l_bl")
    a.cmp_i(24); a.bcs("l_e1")
    a.lda_i(1); a.sta_z(Z_BD)
    a.label("l_e1")
    a.inc_z(Z_E1Y); a.lda_z(Z_E1Y); a.cmp_i(172); a.bcc("l_e2"); a.lda_i(40); a.sta_z(Z_E1Y)
    a.label("l_e2")
    a.inc_z(Z_E2Y); a.lda_z(Z_E2Y); a.cmp_i(172); a.bcc("l_draw"); a.lda_i(44); a.sta_z(Z_E2Y)

    # Update BYR + 5 Sprites!
    a.label("l_draw")
    a.lda_i(0x08); a.sta_a(VDC_AR); a.lda_z(Z_BYR); a.sta_a(VDC_LO); a.lda_i(0); a.sta_a(VDC_HI)

    def put_spr(idx, x_zp, y_const_or_zp, pat_const):
        b = 0x0200 + idx * 8
        if isinstance(y_const_or_zp, int):
            y16 = y_const_or_zp + 64
            a.lda_i(y16 & 0xFF); a.sta_a(b + 0); a.lda_i(y16 >> 8); a.sta_a(b + 1)
        else:
            a.clc(); a.lda_z(y_const_or_zp[0]); a.adc_i(64); a.sta_a(b + 0)
            a.lda_i(0); a.adc_i(0); a.sta_a(b + 1)
        a.clc(); a.lda_z(x_zp); a.adc_i(32); a.sta_a(b + 2)
        a.lda_i(0); a.adc_i(0); a.sta_a(b + 3)
        a.lda_i((pat_const << 1) & 0xFF); a.sta_a(b + 4); a.lda_i(0); a.sta_a(b + 5)
        a.lda_i(0x80); a.sta_a(b + 6); a.lda_i(0x00); a.sta_a(b + 7)

    put_spr(0, Z_PX, (Z_PY,), 0)     # Gunhed Starfighter
    put_spr(1, Z_LX, (Z_LY,), 1)     # Twin Ion Laser
    put_spr(2, Z_E1X, (Z_E1Y,), 2)   # Red Interceptor 1
    put_spr(3, Z_E2X, (Z_E2Y,), 2)   # Red Interceptor 2
    put_spr(4, Z_BX, 30, 3)          # Purple Cruiser Boss
    # Flash boom sprite over Boss when laser hits!
    a.lda_z(Z_EXP); a.beq("l_nofl")
    a.lda_i(4 << 1); a.sta_a(0x0200 + 4 * 8 + 4)
    a.label("l_nofl")

    a.jsr("flush_satb")
    a.jmp("l_loop")

    emit_common_subs(a, Z_PTR, Z_CNT, Z_DIR, Z_BTN, Z_VBL)

    # Driving 16-bit Shmup Synth Arpeggio (A minor -> F -> G -> E!)
    m0 = [254, 214, 170, 127, 254, 214, 170, 127, 320, 254, 214, 160, 285, 227, 190, 143]
    m1 = [508, 508, 254, 508, 508, 508, 254, 508, 640, 640, 320, 640, 570, 570, 285, 570]
    a.label("lz_m0_lo"); a.db(*[v & 0xFF for v in m0])
    a.label("lz_m0_hi"); a.db(*[v >> 8 for v in m0])
    a.label("lz_m1_lo"); a.db(*[v & 0xFF for v in m1])
    a.label("lz_m1_hi"); a.db(*[v >> 8 for v in m1])

    tiles = [bytes(32)]
    for i, ch in enumerate(HUD_CHARS):
        fg = '3' if i >= 10 else 'A'
        tiles.append(make_glyph_tile(ch, fg_ch=fg, bg_ch='.'))
    while len(tiles) < 20:
        tiles.append(bytes(32))
    # 20: Cyan/White starfield tile
    tiles.append(enc_pce_tile([
        "........", "..F.....", "........", "........",
        "......3.", "........", "........", "........",
    ]))
    # 21: Purple/Yellow deep space nebula star
    tiles.append(enc_pce_tile([
        "........", "........", ".....A..", "........",
        "........", ".D......", "........", "........",
    ]))
    # 22: Left Alien Fortress Wall (Steel + Royal Purple + Cyan conduit)
    tiles.append(enc_pce_tile([
        "DDDDDDE3", "DD11DDE3", "DDDDDDE3", "EEEEEEE3",
        "DD11DDE3", "DDDDDDE3", "DD11DDE3", "EEEEEEE3",
    ]))
    # 23: Right Alien Fortress Wall
    tiles.append(enc_pce_tile([
        "3EDDDDDD", "3EDD11DD", "3EDDDDDD", "3EEEEEEE",
        "3EDD11DD", "3EDDDDDD", "3EDD11DD", "3EEEEEEE",
    ]))
    # 24: Glowing Orange/Yellow Reactor Vent
    tiles.append(enc_pce_tile([
        "EEEEEEEE", "E88AA88E", "E8AFFA8E", "E88AA88E",
        "EEEEEEEE", "E11DD11E", "E11DD11E", "EEEEEEEE",
    ]))
    while len(tiles) < 32:
        tiles.append(bytes(32))
    a.label("lz_tiles")
    for t in tiles: a.db(t)

    a.label("lz_sprites")
    for s in [SPR_GUNHED, SPR_LASER, SPR_UFO_EN, SPR_BOSS, SPR_BOOM, bytes(128)]:
        a.db(s)

    # Full 32x32 vertical-scroll space trench BAT!
    bat = [[0] * 32 for _ in range(32)]
    hud_str = "LAZERS SCORE 000"
    for x, ch in enumerate(hud_str):
        if ch in HUD_CHARS:
            bat[0][2 + x] = 1 + HUD_CHARS.index(ch)
    for y in range(2, 32):
        bat[y][0] = T_WALL_L; bat[y][1] = T_VENT if (y % 4 == 0) else T_WALL_L
        bat[y][18] = T_VENT if (y % 4 == 2) else T_WALL_R; bat[y][19] = T_WALL_R
        for x in range(2, 18):
            h = (x * 7 + y * 13) & 15
            if h == 0: bat[y][x] = T_STAR1
            elif h == 5: bat[y][x] = T_STAR2
    a.label("lz_bat")
    for row in bat:
        for w in row: a.dw(w)

    return a.link(size=8192)


# =========================================================================
# 3. BOMBER.PCE — Bomberman '93 (1992 Hudson Soft Flagship Arena Action!)
# =========================================================================
def build_bomber():
    a = Asm6502(org=0xE000)
    Z_PTR = 0x00; Z_CNT = 0x02; Z_DIR = 0x04; Z_BTN = 0x05; Z_VBL = 0x06
    Z_PX = 0x10; Z_PY = 0x11
    Z_BX = 0x12; Z_BY = 0x13; Z_BTMR = 0x14; Z_FLM = 0x15
    Z_E1X = 0x16; Z_E1Y = 0x17; Z_E1D = 0x18
    Z_E2X = 0x19; Z_E2Y = 0x1A; Z_E2D = 0x1B
    Z_MSTEP = 0x1C; Z_MTMR = 0x1D; Z_LVBL = 0x1E

    HUD_CHARS = "0123456789BOMERSC"
    T_HUD_BG = 20; T_STEEL = 21; T_BRICK = 22; T_SHADOW = 23

    a.label("start")
    a.sei(); a.cld(); a.ldx_i(0xFF); a.txs()
    a.lda_i(0x00); a.sta_a(IRQ_MASK)
    emit_vce_bg(a, (6 << 6) | (1 << 3) | 1)  # Bright Emerald Grass Arena!

    emit_vdc_reg(a, 0x00, 0x1000)
    a.lda_lo("bm_tiles"); a.sta_z(Z_PTR)
    a.lda_hi("bm_tiles"); a.sta_z(Z_PTR + 1)
    a.lda_i(4); a.jsr("upload_vram")

    emit_vdc_reg(a, 0x00, 0x2000)
    a.lda_lo("bm_sprites"); a.sta_z(Z_PTR)
    a.lda_hi("bm_sprites"); a.sta_z(Z_PTR + 1)
    a.lda_i(3); a.jsr("upload_vram")

    emit_vdc_reg(a, 0x00, 0x0000)
    a.lda_lo("bm_bat"); a.sta_z(Z_PTR)
    a.lda_hi("bm_bat"); a.sta_z(Z_PTR + 1)
    a.lda_i(6); a.jsr("upload_vram")

    a.lda_i(0); a.ldx_i(0)
    a.label("m_zsat")
    a.sta_ax(0x0200); a.inx(); a.cpx_i(128); a.bne("m_zsat")

    a.jsr("psg_init")
    a.lda_i(16); a.sta_z(Z_PX); a.lda_i(32); a.sta_z(Z_PY)
    a.lda_i(48); a.sta_z(Z_BX); a.lda_i(32); a.sta_z(Z_BY); a.lda_i(45); a.sta_z(Z_BTMR)
    a.lda_i(0); a.sta_z(Z_FLM)
    a.lda_i(112); a.sta_z(Z_E1X); a.lda_i(64); a.sta_z(Z_E1Y); a.lda_i(1); a.sta_z(Z_E1D)
    a.lda_i(48); a.sta_z(Z_E2X); a.lda_i(144); a.sta_z(Z_E2Y); a.lda_i(1); a.sta_z(Z_E2D)
    a.lda_i(0); a.sta_z(Z_MSTEP); a.sta_z(Z_MTMR)

    emit_vdc_reg(a, 0x06, 0)
    emit_vdc_reg(a, 0x05, 0x00C8)
    a.cli()

    # ---- Main 60 Hz Loop ----
    a.label("m_loop")
    a.lda_z(Z_VBL); a.sta_z(Z_LVBL)
    a.label("m_wv")
    a.lda_z(Z_VBL); a.cmp_z(Z_LVBL); a.beq("m_wv")

    # Classic bouncy Bomberman HuC6280 melody every 8 frames!
    a.dec_z(Z_MTMR); a.bpl("m_pad")
    a.lda_i(7); a.sta_z(Z_MTMR)
    a.ldx_z(Z_MSTEP)
    a.lda_i(0); a.sta_a(PSG_SEL)
    a.lda_ax("bm_m0_lo"); a.sta_a(PSG_FL); a.lda_ax("bm_m0_hi"); a.sta_a(PSG_FH)
    a.lda_i(0x97); a.sta_a(PSG_CTRL)
    a.lda_i(1); a.sta_a(PSG_SEL)
    a.lda_ax("bm_m1_lo"); a.sta_a(PSG_FL); a.lda_ax("bm_m1_hi"); a.sta_a(PSG_FH)
    a.lda_i(0x94); a.sta_a(PSG_CTRL)
    a.inx(); a.txa(); a.and_i(15); a.sta_z(Z_MSTEP)

    a.label("m_pad")
    a.jsr("read_pad")
    a.lda_z(Z_DIR); a.and_i(0x02); a.beq("m_nl")
    a.lda_z(Z_PX); a.cmp_i(128); a.bcs("m_nl"); a.inc_z(Z_PX)
    a.label("m_nl")
    a.lda_z(Z_DIR); a.and_i(0x08); a.beq("m_nu")
    a.lda_z(Z_PX); a.cmp_i(16); a.bcc("m_nu"); a.dec_z(Z_PX)
    a.label("m_nu")
    a.lda_z(Z_DIR); a.and_i(0x01); a.beq("m_nd")
    a.lda_z(Z_PY); a.cmp_i(32); a.bcc("m_nd"); a.dec_z(Z_PY)
    a.label("m_nd")
    a.lda_z(Z_DIR); a.and_i(0x04); a.beq("m_nb")
    a.lda_z(Z_PY); a.cmp_i(160); a.bcs("m_nb"); a.inc_z(Z_PY)
    a.label("m_nb")
    # Button I drops bomb at Bomberman's position!
    a.lda_z(Z_BTN); a.and_i(0x03); a.beq("m_btick")
    a.lda_z(Z_BTMR); a.bne("m_btick")
    a.lda_z(Z_PX); a.sta_z(Z_BX); a.lda_z(Z_PY); a.sta_z(Z_BY)
    a.lda_i(50); a.sta_z(Z_BTMR)

    # Bomb fuse & explosion flames!
    a.label("m_btick")
    a.lda_z(Z_FLM); a.beq("m_bchk")
    a.dec_z(Z_FLM); a.bne("m_en")
    a.lda_i(4); a.sta_a(PSG_SEL); a.lda_i(0); a.sta_a(PSG_CTRL)
    a.jmp("m_en")
    a.label("m_bchk")
    a.lda_z(Z_BTMR); a.beq("m_en")
    a.dec_z(Z_BTMR); a.bne("m_en")
    a.lda_i(18); a.sta_z(Z_FLM)
    a.lda_i(4); a.sta_a(PSG_SEL); a.lda_i(0x84); a.sta_a(PSG_NOIS); a.lda_i(0x9A); a.sta_a(PSG_CTRL)

    # Patrol Ballom & Purple Dino enemies
    a.label("m_en")
    a.lda_z(Z_VBL); a.and_i(1); a.bne("m_draw")
    a.clc(); a.lda_z(Z_E1Y); a.adc_z(Z_E1D); a.sta_z(Z_E1Y)
    a.cmp_i(152); a.bcc("m_e1u"); a.lda_i(0xFF); a.sta_z(Z_E1D)
    a.label("m_e1u")
    a.cmp_i(32); a.bcs("m_e2"); a.lda_i(1); a.sta_z(Z_E1D)
    a.label("m_e2")
    a.clc(); a.lda_z(Z_E2X); a.adc_z(Z_E2D); a.sta_z(Z_E2X)
    a.cmp_i(124); a.bcc("m_e2l"); a.lda_i(0xFF); a.sta_z(Z_E2D)
    a.label("m_e2l")
    a.cmp_i(20); a.bcs("m_draw"); a.lda_i(1); a.sta_z(Z_E2D)

    a.label("m_draw")
    def put_spr(idx, x_zp, y_zp, pat_const):
        b = 0x0200 + idx * 8
        a.clc(); a.lda_z(y_zp); a.adc_i(64); a.sta_a(b + 0); a.lda_i(0); a.adc_i(0); a.sta_a(b + 1)
        a.clc(); a.lda_z(x_zp); a.adc_i(32); a.sta_a(b + 2); a.lda_i(0); a.adc_i(0); a.sta_a(b + 3)
        a.lda_i((pat_const << 1) & 0xFF); a.sta_a(b + 4); a.lda_i(0); a.sta_a(b + 5)
        a.lda_i(0x80); a.sta_a(b + 6); a.lda_i(0x00); a.sta_a(b + 7)

    put_spr(0, Z_PX, Z_PY, 0)     # White Bomberman
    put_spr(1, Z_E1X, Z_E1Y, 3)   # Orange Ballom
    put_spr(2, Z_E2X, Z_E2Y, 4)   # Purple Enemy
    # SP3: Bomb or Fiery Explosion!
    a.lda_z(Z_FLM); a.bne("m_flm")
    a.lda_z(Z_BTMR); a.beq("m_hideb")
    put_spr(3, Z_BX, Z_BY, 1)
    a.jmp("m_fl")
    a.label("m_flm")
    put_spr(3, Z_BX, Z_BY, 2)
    a.jmp("m_fl")
    a.label("m_hideb")
    a.lda_i(0); a.sta_a(0x0200 + 3 * 8); a.sta_a(0x0200 + 3 * 8 + 1)
    a.label("m_fl")
    a.jsr("flush_satb")
    a.jmp("m_loop")

    emit_common_subs(a, Z_PTR, Z_CNT, Z_DIR, Z_BTN, Z_VBL)

    # Upbeat Bomberman melody & walking bass
    m0 = [190, 170, 143, 190, 143, 127, 143, 170, 190, 170, 143, 107, 127, 143, 170, 190]
    m1 = [381, 285, 381, 285, 320, 254, 320, 254, 381, 285, 381, 285, 254, 285, 320, 381]
    a.label("bm_m0_lo"); a.db(*[v & 0xFF for v in m0])
    a.label("bm_m0_hi"); a.db(*[v >> 8 for v in m0])
    a.label("bm_m1_lo"); a.db(*[v & 0xFF for v in m1])
    a.label("bm_m1_hi"); a.db(*[v >> 8 for v in m1])

    tiles = [bytes(32)]
    for i, ch in enumerate(HUD_CHARS):
        fg = 'A' if i < 10 else 'F'
        tiles.append(make_glyph_tile(ch, fg_ch=fg, bg_ch='1'))
    while len(tiles) < 20: tiles.append(bytes(32))
    # 20: Deep Midnight HUD bar tile
    tiles.append(enc_pce_tile(["11111111"] * 8))
    # 21: 3D Beveled Cool Steel Indestructible Block
    tiles.append(enc_pce_tile([
        "FFFFFFFE", "FEEEEEE1", "FEEFFFE1", "FEFEEEE1",
        "FEFEEEE1", "FEEEEEE1", "FEEEEEE1", "11111111",
    ]))
    # 22: Terracotta/Orange Destructible Soft Brick Wall
    tiles.append(enc_pce_tile([
        "88887888", "77771777", "77771777", "11111111",
        "88788887", "77177771", "77177771", "11111111",
    ]))
    # 23: Grass shadow trim
    tiles.append(enc_pce_tile([
        "44444444", "44444444", "........", "........",
        "........", "........", "........", "........",
    ]))
    while len(tiles) < 32: tiles.append(bytes(32))
    a.label("bm_tiles")
    for t in tiles: a.db(t)

    a.label("bm_sprites")
    for s in [SPR_BOMBER, SPR_BOMB, SPR_BOOM, SPR_BALLOM, SPR_DINO_P, bytes(128)]:
        a.db(s)

    bat = [[0] * 32 for _ in range(24)]
    for x in range(20):
        bat[0][x] = T_HUD_BG; bat[1][x] = T_HUD_BG
    hud_str = "BOMBER SCORE 000"
    for x, ch in enumerate(hud_str):
        if ch in HUD_CHARS:
            bat[0][2 + x] = 1 + HUD_CHARS.index(ch)
    # Outer steel arena walls (rows 2..23, cols 0..19)
    for x in range(20):
        bat[2][x] = T_STEEL; bat[23][x] = T_STEEL
    for y in range(2, 24):
        bat[y][0] = T_STEEL; bat[y][19] = T_STEEL
    # Classic inner checkerboard steel pillars (even x, even y) + destructible soft bricks!
    for y in range(4, 22):
        for x in range(2, 18):
            if (x & 1) == 0 and (y & 1) == 0:
                bat[y][x] = T_STEEL
            elif y >= 6 and ((x * 5 + y * 3) & 3) == 0 and not (x in (14, 15) or y in (18, 19)):
                bat[y][x] = T_BRICK
    # Keep starting corner around Bomberman open
    for y in range(3, 6):
        for x in range(1, 5):
            bat[y][x] = 0

    a.label("bm_bat")
    for row in bat:
        for w in row: a.dw(w)

    return a.link(size=8192)


# =========================================================================
# 4. SYSTEM.PCE — Clean-Room 1987 PC Engine / TurboGrafx-16 System Demo
# =========================================================================
def build_system():
    a = Asm6502(org=0xE000)
    Z_PTR = 0x00; Z_CNT = 0x02; Z_DIR = 0x04; Z_BTN = 0x05; Z_VBL = 0x06
    Z_PX = 0x10; Z_PY = 0x11; Z_LVBL = 0x12; Z_SFX = 0x13

    CHARS = "0123456789PCENGITURBOAFX-H+"
    # Solid 16-color swatch tiles at indices 32..47!

    a.label("start")
    a.sei(); a.cld(); a.ldx_i(0xFF); a.txs()
    a.lda_i(0x00); a.sta_a(IRQ_MASK)
    emit_vce_bg(a, (1 << 6) | (0 << 3) | 5)  # Deep Midnight Blue!

    emit_vdc_reg(a, 0x00, 0x1000)
    a.lda_lo("sys_tiles"); a.sta_z(Z_PTR)
    a.lda_hi("sys_tiles"); a.sta_z(Z_PTR + 1)
    a.lda_i(6); a.jsr("upload_vram")

    emit_vdc_reg(a, 0x00, 0x2000)
    a.lda_lo("sys_sprites"); a.sta_z(Z_PTR)
    a.lda_hi("sys_sprites"); a.sta_z(Z_PTR + 1)
    a.lda_i(2); a.jsr("upload_vram")

    emit_vdc_reg(a, 0x00, 0x0000)
    a.lda_lo("sys_bat"); a.sta_z(Z_PTR)
    a.lda_hi("sys_bat"); a.sta_z(Z_PTR + 1)
    a.lda_i(6); a.jsr("upload_vram")

    a.lda_i(0); a.ldx_i(0)
    a.label("s_zsat")
    a.sta_ax(0x0200); a.inx(); a.cpx_i(128); a.bne("s_zsat")

    a.jsr("psg_init")
    # Play crisp 3-note TurboGrafx-16 power-on chord!
    a.lda_i(0); a.sta_a(PSG_SEL); a.lda_i(214); a.sta_a(PSG_FL); a.lda_i(0); a.sta_a(PSG_FH); a.lda_i(0x98); a.sta_a(PSG_CTRL)
    a.lda_i(1); a.sta_a(PSG_SEL); a.lda_i(170); a.sta_a(PSG_FL); a.lda_i(0); a.sta_a(PSG_FH); a.lda_i(0x96); a.sta_a(PSG_CTRL)
    a.lda_i(2); a.sta_a(PSG_SEL); a.lda_i(143); a.sta_a(PSG_FL); a.lda_i(0); a.sta_a(PSG_FH); a.lda_i(0x96); a.sta_a(PSG_CTRL)
    a.lda_i(32); a.sta_z(Z_SFX)
    a.lda_i(28); a.sta_z(Z_PX); a.lda_i(124); a.sta_z(Z_PY)

    emit_vdc_reg(a, 0x06, 0)
    emit_vdc_reg(a, 0x05, 0x00C8)
    a.cli()

    a.label("s_loop")
    a.lda_z(Z_VBL); a.sta_z(Z_LVBL)
    a.label("s_wv")
    a.lda_z(Z_VBL); a.cmp_z(Z_LVBL); a.beq("s_wv")

    a.lda_z(Z_SFX); a.beq("s_pad")
    a.dec_z(Z_SFX); a.bne("s_pad")
    a.lda_i(0); a.sta_a(PSG_SEL); a.lda_i(0); a.sta_a(PSG_CTRL)
    a.lda_i(1); a.sta_a(PSG_SEL); a.lda_i(0); a.sta_a(PSG_CTRL)
    a.lda_i(2); a.sta_a(PSG_SEL); a.lda_i(0); a.sta_a(PSG_CTRL)

    a.label("s_pad")
    a.jsr("read_pad")
    a.lda_z(Z_DIR); a.and_i(0x02); a.beq("s_nl"); a.inc_z(Z_PX)
    a.label("s_nl")
    a.lda_z(Z_DIR); a.and_i(0x08); a.beq("s_nu"); a.dec_z(Z_PX)
    a.label("s_nu")
    a.lda_z(Z_DIR); a.and_i(0x01); a.beq("s_nd"); a.dec_z(Z_PY)
    a.label("s_nd")
    a.lda_z(Z_DIR); a.and_i(0x04); a.beq("s_nb"); a.inc_z(Z_PY)
    a.label("s_nb")
    a.lda_z(Z_BTN); a.and_i(0x03); a.beq("s_dr")
    a.lda_i(0); a.sta_a(PSG_SEL); a.lda_i(127); a.sta_a(PSG_FL); a.lda_i(0); a.sta_a(PSG_FH); a.lda_i(0x9A); a.sta_a(PSG_CTRL)
    a.lda_i(16); a.sta_z(Z_SFX)

    a.label("s_dr")
    def put_spr(idx, x_val, y_val, pat):
        b = 0x0200 + idx * 8
        if isinstance(y_val, int):
            a.lda_i((y_val + 64) & 0xFF); a.sta_a(b + 0); a.lda_i((y_val + 64) >> 8); a.sta_a(b + 1)
        else:
            a.clc(); a.lda_z(y_val[0]); a.adc_i(64); a.sta_a(b + 0); a.lda_i(0); a.adc_i(0); a.sta_a(b + 1)
        if isinstance(x_val, int):
            a.lda_i((x_val + 32) & 0xFF); a.sta_a(b + 2); a.lda_i((x_val + 32) >> 8); a.sta_a(b + 3)
        else:
            a.clc(); a.lda_z(x_val[0]); a.adc_i(32); a.sta_a(b + 2); a.lda_i(0); a.adc_i(0); a.sta_a(b + 3)
        a.lda_i(pat << 1); a.sta_a(b + 4); a.lda_i(0); a.sta_a(b + 5)
        a.lda_i(0x80); a.sta_a(b + 6); a.lda_i(0); a.sta_a(b + 7)

    put_spr(0, (Z_PX,), (Z_PY,), 0)  # Bonk
    put_spr(1, 72, 124, 1)           # Gunhed
    put_spr(2, 116, 124, 2)          # Bomberman
    put_spr(3, 72, 152, 3)           # Green Dino

    a.jsr("flush_satb")
    a.jmp("s_loop")

    emit_common_subs(a, Z_PTR, Z_CNT, Z_DIR, Z_BTN, Z_VBL)

    tiles = [bytes(32)]
    for i, ch in enumerate(CHARS):
        fg = 'A' if i < 10 else ('3' if ch in "PCENGI" else 'F')
        tiles.append(make_glyph_tile(ch, fg_ch=fg, bg_ch='.'))
    while len(tiles) < 32: tiles.append(bytes(32))
    # 32..47: 16 solid TG-16 color swatch tiles (with subtle top highlight!)
    hex_chars = "0123456789ABCDEF"
    for ci in range(16):
        c = hex_chars[ci]
        tiles.append(enc_pce_tile([c * 8] * 8))
    a.label("sys_tiles")
    for t in tiles: a.db(t)

    a.label("sys_sprites")
    for s in [SPR_BONK_0, SPR_GUNHED, SPR_BOMBER, SPR_DINO_G]:
        a.db(s)

    bat = [[0] * 32 for _ in range(24)]
    # Rainbow accent bars at rows 1 & 22!
    for x in range(20):
        bat[1][x] = 32 + ((x % 14) + 2)
        bat[22][x] = 32 + ((x % 14) + 2)
    def put_str(y, x0, s):
        for i, ch in enumerate(s):
            if ch in CHARS:
                bat[y][x0 + i] = 1 + CHARS.index(ch)
    put_str(4, 3, "PC ENGINE 1987")
    put_str(7, 3, "TURBOGRAFX-16")
    put_str(10, 3, "HUC6280 + 6270")
    # 16-color palette showcase strip at row 13!
    for ci in range(16):
        bat[13][2 + ci] = 32 + ci

    a.label("sys_bat")
    for row in bat:
        for w in row: a.dw(w)

    return a.link(size=8192)


def trim_rom(data):
    """Split 8 KiB ROM into compact code+data prefix + 6-byte vector trailer (saves PROGMEM!)."""
    body = data[:-6]
    end = len(body)
    while end > 0 and body[end - 1] == 0x00:
        end -= 1
    return body[:end], data[-6:]


def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    roms = [
        ("BONK.PCE",   "pce_rom_bonk",   build_bonk()),
        ("LAZERS.PCE", "pce_rom_lazers", build_lazers()),
        ("BOMBER.PCE", "pce_rom_bomber", build_bomber()),
        ("SYSTEM.PCE", "pce_rom_system", build_system()),
    ]
    hdr = [
        "/* Auto-generated by tools/gen_pce_assets.py -- do not edit. */",
        "#pragma once",
        "#include <avr/pgmspace.h>",
        "#include <stdint.h>",
        "",
    ]
    total = 0
    for fname, cname, rom in roms:
        p = OUT_DIR / fname
        p.write_bytes(rom)
        body, vecs = trim_rom(rom)
        total += len(body) + 6
        print(f"Wrote {p}: {len(rom)} B (packed {len(body)} + 6 vecs = {len(body)+6} B)")
        up = cname.upper()
        hdr.append(f"#define {up}_LEN {len(body)}u")
        hdr.append(fmt_c_array(cname, body))
        hdr.append(fmt_c_array(cname + "_vecs", vecs))
        hdr.append("")

    out_h = ROOT / "pce_os_gen.h"
    out_h.write_text("\n".join(hdr))
    print(f"Wrote {out_h}: total={total} B PROGMEM across all 4 HuCards!")


if __name__ == "__main__":
    main()
