#!/usr/bin/env python3
"""
Clean-room 6502C macro assembler & asset generator for U800XL (Atari 800XL):
  1. a800_os_gen.h  - 4x8 Atari 128-glyph font (1024 B) + 8x8 Atari 128-glyph font (1024 B)
                      + 4 KiB Clean-Room Open Atari 800XL OS & Mini-BASIC ($F000-$FFFF):
                        * Real Atari XL OS shadow registers (RTCLOK $14, SDMCTL $22F, SDLSTL $230,
                          COLOR0..4 $2C4..$2C8, PCOLR0..3 $2C0..$2C3, STICK0/1, STRIG0/1, CH $2FC)
                        * Auto-boots Atari cartridges via standard $BFFA-$BFFF header (or $02E0 RUNAD
                          for .XEX executables!)
                        * Iconic Blue-Screen ATARI READY prompt with HELP, CLS, PRINT, SOUND, DEMO!
  2. STARRAID.A8    - 4 KiB 1P Atari 800XL Space Action (Split-screen ANTIC Mode 6 HUD +
                      ANTIC Mode E 160x160 4-Color playfield + GTIA PMG Sprites + 4-ch POKEY!)
  3. TANKXL.A8      - 4 KiB 2P Simultaneous Atari 800XL Tank Arena Duel (Split-screen ANTIC
                      Mode 6 scoreboard + Mode E brick maze + GTIA PMG tanks/shells + 4-ch POKEY,
                      auto-AI until P2 moves or in 2P UzeNet lockstep netplay!)
"""
import pathlib
import struct

# =========================================================================
# Clean Two-Pass 6502 Assembler (extended from U2600)
# =========================================================================
class Asm6502:
    def __init__(self, org=0xA000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (offset, kind, target)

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
            if isinstance(arg, tuple):  # ('lo', lbl) or ('hi', lbl)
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

    # Implied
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

    # Loads / Stores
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

    # ALU / Shifts / Inc / Dec
    def adc_i(self, v): self._op(0x69, v, "imm")
    def adc_z(self, a): self._op(0x65, a, "zp")
    def adc_zx(self, a): self._op(0x75, a, "zp")
    def adc_a(self, a): self._op(0x6D, a, "abs")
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

    # Branches / Jumps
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
# 1. Crisp 4x8 & 8x8 Atari Internal Screen-Code Fonts (128 glyphs = 1024 B each)
#    Atari Internal Screen Codes: 0x00..0x3F = ASCII 0x20..0x5F (' '..'_'),
#    0x40..0x5F = graphics/ctrl, 0x60..0x7F = lowercase 'a'..'z' (mapped to upper)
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

def ascii_to_sc(s):
    out = []
    for ch in s:
        c = ord(ch)
        if 32 <= c <= 95:
            out.append(c - 32)
        else:
            out.append(0)
    return out


# =========================================================================
# 2. Clean-Room Open Atari 800XL OS + Blue-Screen Mini-BASIC (4 KiB @ $F000)
# =========================================================================
def build_a800_os():
    a = Asm6502(0xF000)

    # Standard Atari OS RAM addresses
    RTCLOK  = 0x14  # 60 Hz frame counter
    CUR_LO  = 0x58
    CUR_HI  = 0x59
    LINE_LN = 0x5A
    BLINK   = 0x5B
    TMP0    = 0x5C
    TMP1    = 0x5D
    DEMO_T  = 0x5E
    DEMO_X  = 0x5F
    DEMO_DX = 0x60
    SDMCTL  = 0x022F
    SDLSTL  = 0x0230
    SDLSTH  = 0x0231
    PCOLR0  = 0x02C0
    COLOR0  = 0x02C4
    COLOR1  = 0x02C5
    COLOR2  = 0x02C6
    COLOR3  = 0x02C7
    COLOR4  = 0x02C8
    STICK0  = 0x0278
    STICK1  = 0x0279
    STRIG0  = 0x0284
    STRIG1  = 0x0285
    RUNAD   = 0x02E0
    CH      = 0x02FC
    LINEBUF = 0x0380
    DLIST_T = 0x0400  # Text Display List
    SCR_T   = 0x0500  # 40x24 = 960 B text screen ($0500..$08BF)
    DLIST_D = 0x0440  # Demo Mode E Display List
    SCR_D   = 0x1000  # Demo Mode E 160x192 screen (7680 B -> $1000..$2DFF)
    PMG_D   = 0x3800  # Demo PMG base (double-line -> P0 @ $3A00)

    # $F000: RESET
    a.label("reset")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()

    # Clear zero page + page 2..3 (preserve $02E0..$02E1 RUNAD if .XEX preloaded!)
    a.lda_a(RUNAD); a.pha()
    a.lda_a(RUNAD + 1); a.pha()
    a.lda_i(0); a.tax()
    a.label("clr_zp")
    a.sta_zx(0x00)
    a.sta_ax(0x0200)
    a.sta_ax(0x0300)
    a.inx(); a.bne("clr_zp")
    a.pla(); a.sta_a(RUNAD + 1)
    a.pla(); a.sta_a(RUNAD)

    # Default shadow colors (Iconic Atari 800XL Blue!)
    a.lda_i(0x94); a.sta_a(COLOR2); a.sta_a(0xD018) # Atari Deep Blue background
    a.lda_i(0x9C); a.sta_a(COLOR1); a.sta_a(0xD017) # Bright Sky Blue text
    a.lda_i(0x94); a.sta_a(COLOR4); a.sta_a(0xD01A) # Blue border
    a.lda_i(0xFF); a.sta_a(CH)

    # 1. If .XEX RUNAD ($02E0) is non-zero -> boot .XEX executable directly!
    a.lda_a(RUNAD + 1)
    a.beq("chk_cart")
    a.cli()
    a.jmp_ind(RUNAD)

    # 2. If Cartridge inserted (TRIG3 $D013 bit 0 == 1) and $BFFE != $FFFF -> boot Cart!
    a.label("chk_cart")
    a.lda_a(0xD013)
    a.and_i(1)
    a.beq("boot_basic")
    a.lda_a(0xBFFF)
    a.cmp_i(0xFF)
    a.beq("boot_basic")
    a.cli()
    a.jmp_ind(0xBFFE)

    # 3. Boot Clean-Room Blue-Screen ATARI READY Prompt!
    a.label("boot_basic")
    a.jsr("setup_text_dl")
    a.jsr("cls_text")

    # Enable VBI NMI ($40) and IRQ ($40 keyboard)
    a.lda_i(0x40); a.sta_a(0xD40E); a.sta_a(0xD20E)
    a.cli()

    # Print Atari 800XL banner
    a.lda_i(("lo", "str_banner")); a.sta_z(TMP0)
    a.lda_i(("hi", "str_banner")); a.sta_z(TMP1)
    a.jsr("print_str")

    # Friendly Atari POKEY 2-tone startup chime
    a.lda_i(56); a.ldx_i(14); a.jsr("pokey_beep")
    a.lda_i(42); a.ldx_i(18); a.jsr("pokey_beep")

    a.label("prompt_ready")
    a.lda_i(("lo", "str_ready")); a.sta_z(TMP0)
    a.lda_i(("hi", "str_ready")); a.sta_z(TMP1)
    a.jsr("print_str")
    a.lda_i(0); a.sta_z(LINE_LN)

    a.label("in_loop")
    a.jsr("wait_vbi")
    a.inc_z(BLINK)
    a.ldy_i(0)
    a.lda_z(BLINK); a.and_i(0x10); a.beq("cur_off")
    a.lda_i(0x80)           # Inverted white/sky block cursor!
    a.jmp("cur_st")
    a.label("cur_off")
    a.lda_i(0x00)           # Space
    a.label("cur_st")
    a.sta_iy(CUR_LO)

    a.lda_a(CH)
    a.cmp_i(0xFF)
    a.beq("in_loop")
    a.pha()
    a.lda_i(0xFF); a.sta_a(CH)
    a.lda_i(0x00); a.ldy_i(0); a.sta_iy(CUR_LO) # Erase cursor
    a.pla()

    a.cmp_i(0x0D); a.beq("exec_cmd")
    a.cmp_i(0x08); a.beq("do_bs")
    a.ldx_z(LINE_LN); a.cpx_i(34); a.bcs("in_loop")
    a.sta_ax(LINEBUF)
    a.inc_z(LINE_LN)
    a.jsr("put_ascii")
    a.jmp("in_loop")

    a.label("do_bs")
    a.lda_z(LINE_LN); a.beq("in_loop")
    a.dec_z(LINE_LN)
    a.lda_z(CUR_LO); a.bne("bs_nc"); a.dec_z(CUR_HI)
    a.label("bs_nc"); a.dec_z(CUR_LO)
    a.lda_i(0x00); a.ldy_i(0); a.sta_iy(CUR_LO)
    a.jmp("in_loop")

    a.label("exec_cmd")
    a.ldx_z(LINE_LN); a.lda_i(0); a.sta_ax(LINEBUF)
    a.jsr("newline")
    a.lda_z(LINE_LN); a.beq("prompt_ready")

    a.lda_a(LINEBUF)
    a.cmp_i(ord('H')); a.beq("cmd_help")
    a.cmp_i(ord('C')); a.beq("cmd_cls")
    a.cmp_i(ord('P')); a.beq("cmd_print")
    a.cmp_i(ord('S')); a.bne("ck_dm"); a.jmp("cmd_sound")
    a.label("ck_dm")
    a.cmp_i(ord('D')); a.bne("ck_er"); a.jmp("cmd_demo")
    a.label("ck_er")

    a.lda_i(("lo", "str_err")); a.sta_z(TMP0)
    a.lda_i(("hi", "str_err")); a.sta_z(TMP1)
    a.jsr("print_str")
    a.jmp("prompt_ready")

    a.label("cmd_help")
    a.lda_i(("lo", "str_help")); a.sta_z(TMP0)
    a.lda_i(("hi", "str_help")); a.sta_z(TMP1)
    a.jsr("print_str")
    a.jmp("prompt_ready")

    a.label("cmd_cls")
    a.jsr("cls_text")
    a.jmp("prompt_ready")

    a.label("cmd_print")
    a.ldx_i(0)
    a.label("pr_sk")
    a.lda_ax(LINEBUF); a.beq("pr_dn")
    a.inx()
    a.cmp_i(ord(' ')); a.bne("pr_sk")
    a.label("pr_lp")
    a.lda_ax(LINEBUF); a.beq("pr_dn")
    a.cmp_i(ord('"')); a.beq("pr_nx")
    a.pha(); a.txa(); a.pha()
    a.lda_ax(LINEBUF); a.jsr("put_ascii")
    a.pla(); a.tax(); a.pla()
    a.label("pr_nx"); a.inx(); a.jmp("pr_lp")
    a.label("pr_dn")
    a.jsr("newline")
    a.jmp("prompt_ready")

    a.label("cmd_sound")
    # Play 4-channel POKEY chord!
    a.lda_i(60); a.sta_a(0xD200); a.lda_i(0xAA); a.sta_a(0xD201)
    a.lda_i(48); a.sta_a(0xD202); a.lda_i(0xAA); a.sta_a(0xD203)
    a.lda_i(40); a.sta_a(0xD204); a.lda_i(0xAA); a.sta_a(0xD205)
    a.lda_i(30); a.sta_a(0xD206); a.lda_i(0xAA); a.sta_a(0xD207)
    a.ldx_i(40)
    a.label("cs_w"); a.jsr("wait_vbi"); a.dex(); a.bne("cs_w")
    a.lda_i(0)
    a.sta_a(0xD201); a.sta_a(0xD203); a.sta_a(0xD205); a.sta_a(0xD207)
    a.jmp("prompt_ready")

    # DEMO: Live ANTIC Mode D (160x96 4-color) + GTIA Hardware PMG Sprite + POKEY!
    a.label("cmd_demo")
    # Build Mode D Display List at DLIST_D ($0440): 3 blank + LMS $1000 + 95 x $0D + JVB
    a.ldx_i(0)
    a.lda_i(0x70); a.sta_ax(DLIST_D); a.inx()
    a.sta_ax(DLIST_D); a.inx(); a.sta_ax(DLIST_D); a.inx()
    a.lda_i(0x4D); a.sta_ax(DLIST_D); a.inx()
    a.lda_i(0x00); a.sta_ax(DLIST_D); a.inx()
    a.lda_i(0x10); a.sta_ax(DLIST_D); a.inx()
    a.lda_i(0x0D)
    a.label("dl_d")
    a.sta_ax(DLIST_D); a.inx(); a.cpx_i(101); a.bne("dl_d")
    a.lda_i(0x41); a.sta_ax(DLIST_D); a.inx()
    a.lda_i(DLIST_D & 0xFF); a.sta_ax(DLIST_D); a.inx()
    a.lda_i(DLIST_D >> 8); a.sta_ax(DLIST_D)

    # Fill 96x40 = 3840 B ($1000..$1EFF) with 4 vibrant color bands
    a.lda_i(0x00); a.sta_z(TMP0); a.lda_i(0x10); a.sta_z(TMP1)
    a.ldx_i(0)
    a.label("dm_f1")
    a.txa(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.and_i(3)
    a.tay(); a.lda_ay("tab_c4")
    a.ldy_i(0)
    a.label("dm_f2"); a.sta_iy(TMP0); a.iny(); a.cpy_i(40); a.bne("dm_f2")
    a.clc(); a.lda_z(TMP0); a.adc_i(40); a.sta_z(TMP0)
    a.bcc("dm_nc"); a.inc_z(TMP1)
    a.label("dm_nc")
    a.inx(); a.cpx_i(96); a.bne("dm_f1")

    # Setup PMG Player 0 sprite at $3A00 (double-line PMBASE=$38)
    a.lda_i(0); a.tax()
    a.label("dm_cp"); a.sta_ax(PMG_D + 0x200); a.inx(); a.cpx_i(128); a.bne("dm_cp")
    a.ldx_i(0)
    a.label("dm_sp"); a.lda_ax("spr_demo"); a.sta_ax(PMG_D + 0x200 + 50); a.inx(); a.cpx_i(8); a.bne("dm_sp")

    a.lda_i(0x38); a.sta_a(0xD407) # PMBASE = $3800
    a.lda_i(0x03); a.sta_a(0xD01D) # GRACTL = players + missiles
    a.lda_i(0x01); a.sta_a(0xD008) # SIZEP0 = 2x wide!
    a.lda_i(0x0E); a.sta_a(PCOLR0) # Bright White P0
    a.lda_i(0x28); a.sta_a(COLOR0) # Gold
    a.lda_i(0x84); a.sta_a(COLOR1) # Blue
    a.lda_i(0xC8); a.sta_a(COLOR2) # Green
    a.lda_i(0x00); a.sta_a(COLOR4) # Black
    a.lda_i(DLIST_D & 0xFF); a.sta_a(SDLSTL)
    a.lda_i(DLIST_D >> 8); a.sta_a(SDLSTH)
    a.lda_i(0x2E); a.sta_a(SDMCTL) # DL + PMG DMA!
    a.lda_i(80); a.sta_z(DEMO_X); a.lda_i(2); a.sta_z(DEMO_DX)

    a.label("dm_lp")
    a.jsr("wait_vbi")
    a.clc(); a.lda_z(DEMO_X); a.adc_z(DEMO_DX); a.sta_z(DEMO_X)
    a.sta_a(0xD000) # HPOSP0
    a.cmp_i(56); a.bcs("dm_xh")
    a.lda_i(2); a.sta_z(DEMO_DX); a.jmp("dm_ck")
    a.label("dm_xh")
    a.cmp_i(184); a.bcc("dm_ck")
    a.lda_i(0xFE); a.sta_z(DEMO_DX)
    a.label("dm_ck")
    a.lda_a(CH); a.cmp_i(0xFF); a.bne("dm_ex")
    a.lda_a(STRIG0); a.beq("dm_ex")
    a.jmp("dm_lp")

    a.label("dm_ex")
    a.lda_i(0xFF); a.sta_a(CH)
    a.lda_i(0); a.sta_a(0xD000); a.sta_a(0xD01D)
    a.jsr("setup_text_dl")
    a.jsr("cls_text")
    a.jmp("prompt_ready")

    # ---- Helpers ----
    a.label("setup_text_dl")
    a.lda_i(0x70); a.sta_a(DLIST_T); a.sta_a(DLIST_T + 1); a.sta_a(DLIST_T + 2)
    a.lda_i(0x42); a.sta_a(DLIST_T + 3) # Mode 2 + LMS
    a.lda_i(SCR_T & 0xFF); a.sta_a(DLIST_T + 4)
    a.lda_i(SCR_T >> 8); a.sta_a(DLIST_T + 5)
    a.ldx_i(0); a.lda_i(0x02)
    a.label("st_dl"); a.sta_ax(DLIST_T + 6); a.inx(); a.cpx_i(23); a.bne("st_dl")
    a.lda_i(0x41); a.sta_a(DLIST_T + 29)
    a.lda_i(DLIST_T & 0xFF); a.sta_a(DLIST_T + 30)
    a.lda_i(DLIST_T >> 8); a.sta_a(DLIST_T + 31)
    a.lda_i(DLIST_T & 0xFF); a.sta_a(SDLSTL); a.sta_a(0xD402)
    a.lda_i(DLIST_T >> 8); a.sta_a(SDLSTH); a.sta_a(0xD403)
    a.lda_i(0x22); a.sta_a(SDMCTL); a.sta_a(0xD400)
    a.lda_i(0x94); a.sta_a(COLOR2); a.sta_a(COLOR4)
    a.lda_i(0x9C); a.sta_a(COLOR1)
    a.rts()

    a.label("cls_text")
    a.lda_i(0); a.tax()
    a.label("cl_lp")
    a.sta_ax(SCR_T); a.sta_ax(SCR_T + 0x100); a.sta_ax(SCR_T + 0x200); a.sta_ax(SCR_T + 0x2C0)
    a.inx(); a.bne("cl_lp")
    a.lda_i(SCR_T & 0xFF); a.sta_z(CUR_LO)
    a.lda_i(SCR_T >> 8); a.sta_z(CUR_HI)
    a.rts()

    a.label("print_str")
    a.ldy_i(0)
    a.label("ps_lp")
    a.lda_iy(TMP0); a.beq("ps_dn")
    a.cmp_i(0x0D); a.bne("ps_ch")
    a.tya(); a.pha(); a.jsr("newline"); a.pla(); a.tay(); a.iny(); a.jmp("ps_lp")
    a.label("ps_ch")
    a.tya(); a.pha(); a.lda_iy(TMP0); a.jsr("put_ascii"); a.pla(); a.tay(); a.iny(); a.jmp("ps_lp")
    a.label("ps_dn")
    a.rts()

    a.label("put_ascii")
    a.sec(); a.sbc_i(32)
    a.ldy_i(0); a.sta_iy(CUR_LO)
    a.inc_z(CUR_LO); a.bne("pa_ok"); a.inc_z(CUR_HI)
    a.label("pa_ok")
    a.lda_z(CUR_HI); a.cmp_i(0x08); a.bcc("pa_rt")
    a.lda_z(CUR_LO); a.cmp_i(0xC0); a.bcc("pa_rt")
    a.jsr("cls_text")
    a.label("pa_rt")
    a.rts()

    a.label("newline")
    # Advance CUR to start of next 40-byte row
    a.sec(); a.lda_z(CUR_LO); a.sbc_i(SCR_T & 0xFF); a.sta_z(0x61)
    a.lda_z(CUR_HI); a.sbc_i(SCR_T >> 8); a.sta_z(0x62)
    # Find next multiple of 40 by repeated subtraction from 0..960
    a.lda_i(SCR_T & 0xFF); a.sta_z(CUR_LO)
    a.lda_i(SCR_T >> 8); a.sta_z(CUR_HI)
    a.label("nl_add")
    a.clc(); a.lda_z(CUR_LO); a.adc_i(40); a.sta_z(CUR_LO)
    a.bcc("nl_nc"); a.inc_z(CUR_HI)
    a.label("nl_nc")
    a.sec(); a.lda_z(0x61); a.sbc_i(40); a.sta_z(0x61)
    a.lda_z(0x62); a.sbc_i(0); a.sta_z(0x62)
    a.bpl("nl_add")
    a.lda_z(CUR_HI); a.cmp_i(0x08); a.bcc("nl_rt")
    a.lda_z(CUR_LO); a.cmp_i(0xC0); a.bcc("nl_rt")
    a.jsr("cls_text")
    a.label("nl_rt")
    a.rts()

    a.label("wait_vbi")
    a.lda_z(RTCLOK)
    a.label("wv_lp"); a.cmp_z(RTCLOK); a.beq("wv_lp")
    a.rts()

    a.label("pokey_beep")
    a.sta_a(0xD200); a.lda_i(0xA8); a.sta_a(0xD201)
    a.label("pb_w"); a.jsr("wait_vbi"); a.dex(); a.bne("pb_w")
    a.lda_i(0); a.sta_a(0xD201)
    a.rts()

    # ---- Hardware NMI Handler (60 Hz Atari VBI: copies shadows to ANTIC/GTIA!) ----
    a.label("nmi_handler")
    a.pha(); a.txa(); a.pha()
    a.lda_a(0xD40F)
    a.sta_a(0xD40F)         # NMIRES
    a.inc_z(RTCLOK)
    # Copy Atari OS shadow registers -> ANTIC & GTIA!
    a.lda_a(SDMCTL); a.sta_a(0xD400)
    a.lda_a(SDLSTL); a.sta_a(0xD402)
    a.lda_a(SDLSTH); a.sta_a(0xD403)
    a.ldx_i(0)
    a.label("sh_cp")
    a.lda_ax(PCOLR0); a.sta_ax(0xD012)
    a.inx(); a.cpx_i(9); a.bne("sh_cp")
    # Update STICK0/1 & STRIG0/1 shadows
    a.lda_a(0xD300); a.tax(); a.and_i(0x0F); a.sta_a(STICK0)
    a.txa(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.sta_a(STICK1)
    a.lda_a(0xD010); a.sta_a(STRIG0)
    a.lda_a(0xD011); a.sta_a(STRIG1)
    a.pla(); a.tax(); a.pla()
    a.rti()

    # ---- Hardware IRQ Handler (POKEY Keyboard -> CH $02FC) ----
    a.label("irq_handler")
    a.pha()
    a.lda_a(0xD20E); a.and_i(0x40); a.bne("irq_dn")
    a.lda_a(0xD209); a.sta_a(CH)
    a.lda_i(0x00); a.sta_a(0xD20E)
    a.lda_i(0x40); a.sta_a(0xD20E)
    a.label("irq_dn")
    a.pla()
    a.rti()

    # Tables & strings
    a.label("tab_c4"); a.db(0x00, 0x55, 0xAA, 0xFF)
    a.label("spr_demo"); a.db(0x18, 0x3C, 0x7E, 0xFF, 0xFF, 0x7E, 0x3C, 0x18)

    a.label("str_banner")
    for ch in "ATARI 800XL (U800XL) - 6502C 1.79MHZ\r": a.db(ord(ch))
    for ch in "ANTIC + GTIA + 4-CH POKEY + 16K RAM\r\r": a.db(ord(ch))
    for ch in "CMDS: HELP CLS PRINT SOUND DEMO\r": a.db(ord(ch))
    for ch in "SEL/F12: CARTS, PUBLIC & NET2P\r\r": a.db(ord(ch))
    a.db(0)

    a.label("str_ready")
    for ch in "READY\r": a.db(ord(ch))
    a.db(0)

    a.label("str_err")
    for ch in "ERROR- 1\r": a.db(ord(ch))
    a.db(0)

    a.label("str_help")
    for ch in "HELP  - COMMAND LIST\rCLS   - CLEAR SCREEN\rPRINT - PRINT TEXT\rSOUND - 4-CH POKEY CHORD\rDEMO  - ANTIC MODE D + PMG\r":
        a.db(ord(ch))
    a.db(0)

    # 6502 Vectors at $FFFA-$FFFF
    a.pad_to(0xFFFA, 0xFF)
    a.dw("nmi_handler")
    a.dw("reset")
    a.dw("irq_handler")
    return a.link(4096)


# =========================================================================
# 3. STARRAID.A8 (8 KiB @ $A000-$BFFF — 1P Atari 800XL Space Action!)
#    Split-screen ANTIC Mode 6 HUD + Mode D 160x96 4-Color Canyon + GTIA PMG + POKEY!
# =========================================================================
def build_starraid():
    a = Asm6502(0xA000)

    RTCLOK  = 0x14
    PX      = 0x20  # P0 ship HPOS (56..196)
    PY      = 0x21  # P0 ship PMG y (12..108, double-line)
    FIRE_CD = 0x22
    MX      = 0x23  # M0 laser HPOS
    MY      = 0x24  # M0 laser PMG y
    M_ACT   = 0x25
    # 3 enemy cruisers using GTIA P1, P2, P3!
    EX      = 0x26  # 3 bytes
    EY      = 0x29  # 3 bytes
    EDX     = 0x2C  # 3 bytes
    SCORE_L = 0x30  # BCD
    SCORE_H = 0x31  # BCD
    SHIELD  = 0x32
    INVULN  = 0x33
    SFX1_T  = 0x34  # laser timer
    SFX1_F  = 0x35
    SFX2_T  = 0x36  # explosion timer
    BASS_T  = 0x37
    TMP0    = 0x38
    TMP1    = 0x39

    DLIST   = 0x0400
    HUD_RAM = 0x0500  # 2 rows x 20 chars = 40 B (ANTIC Mode 6!)
    PF_RAM  = 0x1000  # 88 rows x 40 bytes = 3520 B (ANTIC Mode D!)
    PMG     = 0x3800  # Double-line PMG ($3980=Missiles, $3A00=P0, $3A80=P1, $3B00=P2, $3B80=P3)

    a.label("cart_start")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()

    # Build Split-Screen ANTIC Display List at $0400:
    #   3x blank ($70 = 24 top overscan lines)
    #   2x Mode 6 (16 lines big colorful HUD @ $0500)
    #   88x Mode D (176 lines 160x88 4-color canyon/starfield @ $1000) -> 16+176 = 192 lines exact!
    #   JVB ($41)
    a.ldx_i(0)
    a.lda_i(0x70); a.sta_ax(DLIST); a.inx(); a.sta_ax(DLIST); a.inx(); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x46); a.sta_ax(DLIST); a.inx() # Mode 6 + LMS
    a.lda_i(HUD_RAM & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(HUD_RAM >> 8); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x06); a.sta_ax(DLIST); a.inx() # 2nd Mode 6 HUD row
    a.lda_i(0x4D); a.sta_ax(DLIST); a.inx() # Mode D + LMS
    a.lda_i(PF_RAM & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(PF_RAM >> 8); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x0D)
    a.label("dl_lp"); a.sta_ax(DLIST); a.inx(); a.cpx_i(97); a.bne("dl_lp")
    a.lda_i(0x41); a.sta_ax(DLIST); a.inx()
    a.lda_i(DLIST & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(DLIST >> 8); a.sta_ax(DLIST)

    # Clear PMG RAM ($3980..$3BFF)
    a.lda_i(0); a.tax()
    a.label("cp_lp")
    a.sta_ax(PMG + 0x180); a.sta_ax(PMG + 0x280); a.sta_ax(PMG + 0x300)
    a.inx(); a.bne("cp_lp")

    # Draw scenic Atari canyon walls & starry space background in PF_RAM (88 rows x 40 B)
    a.lda_i(PF_RAM & 0xFF); a.sta_z(TMP0)
    a.lda_i(PF_RAM >> 8); a.sta_z(TMP1)
    a.ldx_i(0)
    a.label("pf_r")
    a.ldy_i(0)
    a.label("pf_c")
    a.lda_i(0x00)
    a.cpy_i(2); a.bcs("pf_r2")
    a.lda_i(0xAA)           # Left canyon wall (COLPF1 Blue/Purple!)
    a.jmp("pf_st")
    a.label("pf_r2")
    a.cpy_i(38); a.bcc("pf_st")
    a.lda_i(0xAA)           # Right canyon wall
    a.label("pf_st")
    a.sta_iy(TMP0)
    a.iny(); a.cpy_i(40); a.bne("pf_c")
    # Sprinkle a deterministic star every 4th row
    a.txa(); a.and_i(3); a.bne("pf_nx")
    a.lda_a(0xD20A); a.and_i(31); a.clc(); a.adc_i(4); a.tay()
    a.lda_i(0x04); a.sta_iy(TMP0) # Gold/Cyan star dot (COLPF0)
    a.label("pf_nx")
    a.clc(); a.lda_z(TMP0); a.adc_i(40); a.sta_z(TMP0)
    a.bcc("pf_nc"); a.inc_z(TMP1)
    a.label("pf_nc")
    a.inx(); a.cpx_i(88); a.bne("pf_r")

    # Init HUD text ("STAR RAID   SC:0000" + "SHIELD: 3   ATARI XL")
    a.ldx_i(0)
    a.label("hu_lp")
    a.lda_ax("hud_init"); a.sta_ax(HUD_RAM)
    a.inx(); a.cpx_i(40); a.bne("hu_lp")

    # Configure Atari OS shadows & hardware registers!
    a.lda_i(0x38); a.sta_a(0xD407) # PMBASE = $3800
    a.lda_i(0x03); a.sta_a(0xD01D) # GRACTL = players + missiles
    a.lda_i(0x01); a.sta_a(0xD008); a.sta_a(0xD009); a.sta_a(0xD00A); a.sta_a(0xD00B) # 2x wide ships!
    a.lda_i(0x05); a.sta_a(0xD00C) # 2x wide missile M0
    a.lda_i(0x0E); a.sta_a(0x02C0) # P0 = Bright White Starfighter
    a.lda_i(0x46); a.sta_a(0x02C1) # P1 = Red Alien Cruiser
    a.lda_i(0x2A); a.sta_a(0x02C2) # P2 = Orange/Gold Raider
    a.lda_i(0xA8); a.sta_a(0x02C3) # P3 = Cyan Interceptor
    a.lda_i(0x2C); a.sta_a(0x02C4) # COLPF0 = Gold HUD / Stars
    a.lda_i(0x84); a.sta_a(0x02C5) # COLPF1 = Atari Blue Canyon
    a.lda_i(0xC8); a.sta_a(0x02C6) # COLPF2 = Green HUD
    a.lda_i(0x48); a.sta_a(0x02C7) # COLPF3 = Red HUD
    a.lda_i(0x00); a.sta_a(0x02C8) # COLBK  = Space Black
    a.lda_i(DLIST & 0xFF); a.sta_a(0x0230)
    a.lda_i(DLIST >> 8); a.sta_a(0x0231)
    a.lda_i(0x2E); a.sta_a(0x022F) # DL + PMG DMA!
    a.lda_i(0x40); a.sta_a(0xD40E) # VBI NMI enable!
    a.cli()

    a.jsr("new_game")

    # ---- Main 60 Hz Game Loop ----
    a.label("main_loop")
    a.lda_z(RTCLOK)
    a.label("w_vbi"); a.cmp_z(RTCLOK); a.beq("w_vbi")

    # Update POKEY 4-ch music & SFX!
    a.jsr("update_pokey")

    # Read P1 Joystick ($0278: bit0=U, bit1=D, bit2=L, bit3=R active-low) + Fire ($0284)
    a.lda_a(0x0278); a.sta_z(TMP0)
    a.and_i(0x04); a.bne("ck_r")
    a.lda_z(PX); a.cmp_i(60); a.bcc("ck_u"); a.dec_z(PX); a.dec_z(PX)
    a.label("ck_r")
    a.lda_z(TMP0); a.and_i(0x08); a.bne("ck_u")
    a.lda_z(PX); a.cmp_i(184); a.bcs("ck_u"); a.inc_z(PX); a.inc_z(PX)
    a.label("ck_u")
    a.lda_z(TMP0); a.and_i(0x01); a.bne("ck_d")
    a.lda_z(PY); a.cmp_i(56); a.bcc("ck_f"); a.dec_z(PY)
    a.label("ck_d")
    a.lda_z(TMP0); a.and_i(0x02); a.bne("ck_f")
    a.lda_z(PY); a.cmp_i(98); a.bcs("ck_f"); a.inc_z(PY)

    a.label("ck_f")
    a.lda_z(FIRE_CD); a.beq("can_f"); a.dec_z(FIRE_CD); a.jmp("upd_m")
    a.label("can_f")
    a.lda_a(0x0284); a.bne("upd_m")
    # Fire Missile M0!
    a.lda_z(PX); a.clc(); a.adc_i(6); a.sta_z(MX)
    a.lda_z(PY); a.sec(); a.sbc_i(4); a.sta_z(MY)
    a.lda_i(1); a.sta_z(M_ACT)
    a.lda_i(10); a.sta_z(FIRE_CD)
    a.lda_i(9); a.sta_z(SFX1_T); a.lda_i(18); a.sta_z(SFX1_F)

    # Update Missile M0
    a.label("upd_m")
    a.lda_z(M_ACT); a.beq("upd_en")
    a.lda_z(MY); a.sec(); a.sbc_i(3); a.sta_z(MY)
    a.cmp_i(24); a.bcs("upd_en")
    a.lda_i(0); a.sta_z(M_ACT); a.sta_a(0xD004)

    # Update 3 Enemy Cruisers (P1..P3)
    a.label("upd_en")
    a.ldx_i(0)
    a.label("ue_lp")
    a.lda_z(RTCLOK); a.and_i(1); a.bne("ue_x")
    a.inc_zx(EY)
    a.lda_zx(EY); a.cmp_i(102); a.bcc("ue_x")
    a.lda_i(26); a.sta_zx(EY)
    a.lda_a(0xD20A); a.and_i(127); a.clc(); a.adc_i(60); a.sta_zx(EX)
    a.label("ue_x")
    a.clc(); a.lda_zx(EX); a.adc_zx(EDX); a.sta_zx(EX)
    a.cmp_i(60); a.bcs("ue_xh")
    a.lda_i(1); a.sta_zx(EDX); a.jmp("ue_nx")
    a.label("ue_xh")
    a.cmp_i(182); a.bcc("ue_nx")
    a.lda_i(0xFF); a.sta_zx(EDX)
    a.label("ue_nx")
    a.inx(); a.cpx_i(3); a.bne("ue_lp")

    # Check GTIA Hardware Collisions ($D008 = M0PL, $D00C = P0PL)!
    a.lda_z(M_ACT); a.beq("chk_p0hit")
    a.lda_a(0xD008)         # M0PL: bit1=P1, bit2=P2, bit3=P3!
    a.and_i(0x0E); a.beq("chk_p0hit")
    # Enemy hit! Determine which one (0..2)
    a.lsr_a()
    a.ldx_i(0)
    a.label("fh_lp")
    a.lsr_a(); a.bcs("fh_got")
    a.inx(); a.cpx_i(2); a.bne("fh_lp")
    a.label("fh_got")
    a.lda_i(26); a.sta_zx(EY)
    a.lda_a(0xD20A); a.and_i(127); a.clc(); a.adc_i(60); a.sta_zx(EX)
    a.lda_i(0); a.sta_z(M_ACT); a.sta_a(0xD004)
    a.lda_i(14); a.sta_z(SFX2_T)
    # Add 10 pts
    a.clc(); a.lda_z(SCORE_L); a.adc_i(0x10); a.sta_z(SCORE_L)
    a.cmp_i(0xA0); a.bcc("chk_p0hit")
    a.sec(); a.sbc_i(0xA0); a.sta_z(SCORE_L); a.inc_z(SCORE_H)

    a.label("chk_p0hit")
    a.lda_z(INVULN); a.beq("ck_p0"); a.dec_z(INVULN); a.jmp("clr_col")
    a.label("ck_p0")
    a.lda_a(0xD00C)         # P0PL: P0 hit P1/P2/P3?
    a.and_i(0x0E); a.beq("clr_col")
    a.lda_i(18); a.sta_z(SFX2_T)
    a.lda_i(45); a.sta_z(INVULN)
    a.dec_z(SHIELD); a.bne("clr_col")
    a.jsr("new_game")

    a.label("clr_col")
    a.sta_a(0xD01E)         # HITCLR!

    # Write GTIA PMG positions & sprite bitmaps
    a.jsr("draw_pmg")
    a.jsr("draw_hud")
    a.jmp("main_loop")

    # ---- Subroutines ----
    a.label("new_game")
    a.lda_i(120); a.sta_z(PX); a.lda_i(92); a.sta_z(PY)
    a.lda_i(0); a.sta_z(M_ACT); a.sta_z(SCORE_L); a.sta_z(SCORE_H); a.sta_z(FIRE_CD)
    a.lda_i(3); a.sta_z(SHIELD); a.lda_i(30); a.sta_z(INVULN)
    a.lda_i(75); a.sta_z(EX); a.lda_i(125); a.sta_z(EX + 1); a.lda_i(165); a.sta_z(EX + 2)
    a.lda_i(28); a.sta_z(EY); a.lda_i(44); a.sta_z(EY + 1); a.lda_i(60); a.sta_z(EY + 2)
    a.lda_i(1); a.sta_z(EDX); a.lda_i(0xFF); a.sta_z(EDX + 1); a.lda_i(1); a.sta_z(EDX + 2)
    a.lda_i(10); a.sta_z(SFX1_T); a.lda_i(28); a.sta_z(SFX1_F)
    a.rts()

    a.label("draw_pmg")
    # Clear active band 20..112 of P0..P3 & Missiles
    a.lda_i(0); a.ldx_i(20)
    a.label("dp_cl")
    a.sta_ax(PMG + 0x180); a.sta_ax(PMG + 0x200); a.sta_ax(PMG + 0x280)
    a.sta_ax(PMG + 0x300); a.sta_ax(PMG + 0x380)
    a.inx(); a.cpx_i(112); a.bne("dp_cl")

    # Draw P0 ship
    a.lda_z(PX); a.sta_a(0xD000)
    a.ldx_z(PY); a.ldy_i(0)
    a.label("dp_p0"); a.lda_ay("spr_ship"); a.sta_ax(PMG + 0x200); a.inx(); a.iny(); a.cpy_i(7); a.bne("dp_p0")

    # Draw M0 laser
    a.lda_z(M_ACT); a.beq("dp_e1")
    a.lda_z(MX); a.sta_a(0xD004)
    a.ldx_z(MY); a.lda_i(0x03)
    a.sta_ax(PMG + 0x180); a.sta_ax(PMG + 0x181); a.sta_ax(PMG + 0x182)

    # Draw P1, P2, P3 enemies
    a.label("dp_e1")
    a.lda_z(EX); a.sta_a(0xD001)
    a.ldx_z(EY); a.ldy_i(0)
    a.label("dp_1"); a.lda_ay("spr_alien"); a.sta_ax(PMG + 0x280); a.inx(); a.iny(); a.cpy_i(6); a.bne("dp_1")

    a.lda_z(EX + 1); a.sta_a(0xD002)
    a.ldx_z(EY + 1); a.ldy_i(0)
    a.label("dp_2"); a.lda_ay("spr_alien"); a.sta_ax(PMG + 0x300); a.inx(); a.iny(); a.cpy_i(6); a.bne("dp_2")

    a.lda_z(EX + 2); a.sta_a(0xD003)
    a.ldx_z(EY + 2); a.ldy_i(0)
    a.label("dp_3"); a.lda_ay("spr_alien"); a.sta_ax(PMG + 0x380); a.inx(); a.iny(); a.cpy_i(6); a.bne("dp_3")
    a.rts()

    a.label("draw_hud")
    # Update 4 score digits at HUD_RAM+15..18 (Mode 6 color 0 = Gold, sc '0'=16)
    a.lda_z(SCORE_H); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 15)
    a.lda_z(SCORE_H); a.and_i(15); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 16)
    a.lda_z(SCORE_L); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 17)
    a.lda_z(SCORE_L); a.and_i(15); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 18)
    a.lda_z(SHIELD); a.clc(); a.adc_i(16 + 0xC0); a.sta_a(HUD_RAM + 28) # Red shield count
    a.rts()

    a.label("update_pokey")
    # Ch 0: subtle bass arpeggio
    a.inc_z(BASS_T)
    a.lda_z(BASS_T); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.and_i(3); a.tax()
    a.lda_ax("tab_bass"); a.sta_a(0xD200)
    a.lda_i(0xA4); a.sta_a(0xD201)
    # Ch 1: laser sweep
    a.lda_z(SFX1_T); a.beq("up_m1")
    a.dec_z(SFX1_T)
    a.lda_z(SFX1_F); a.sta_a(0xD202); a.clc(); a.adc_i(5); a.sta_z(SFX1_F)
    a.lda_i(0xAA); a.sta_a(0xD203); a.jmp("up_c2")
    a.label("up_m1"); a.lda_i(0); a.sta_a(0xD203)
    # Ch 2: crunchy POKEY LFSR explosion!
    a.label("up_c2")
    a.lda_z(SFX2_T); a.beq("up_m2")
    a.dec_z(SFX2_T)
    a.lda_i(90); a.sta_a(0xD204)
    a.lda_z(SFX2_T); a.lsr_a(); a.ora_i(0x84); a.sta_a(0xD205); a.rts()
    a.label("up_m2"); a.lda_i(0); a.sta_a(0xD205)
    a.rts()

    a.label("tab_bass"); a.db(180, 160, 142, 160)
    a.label("spr_ship"); a.db(0x18, 0x18, 0x3C, 0x7E, 0xFF, 0xDB, 0x81)
    a.label("spr_alien"); a.db(0x3C, 0x7E, 0xDB, 0xFF, 0x66, 0x42)

    a.label("hud_init")
    # Row 0 (20 chars, Gold): "STAR RAID   SC:0000 "
    for b in ascii_to_sc("STAR RAID   SC:0000 "): a.db(b)
    # Row 1 (20 chars, Green): "SHIELD: 3   ATARI XL"
    for b in ascii_to_sc("SHIELD: 3   ATARI XL"): a.db(b | 0x80)

    # Standard Atari 8 KiB Cartridge Header at $BFFA-$BFFF
    a.pad_to(0xBFFA, 0xFF)
    a.dw("cart_start")  # $BFFA CARTCS (Start address)
    a.db(0x00)          # $BFFC Cart present flag (0 = present)
    a.db(0x04)          # $BFFD Option byte (run cart)
    a.dw("cart_start")  # $BFFE CARTINIT
    return a.link(8192)


# =========================================================================
# 4. TANKXL.A8 (8 KiB @ $A000-$BFFF — 2P Simultaneous Atari 800XL Tank Arena!)
#    Split-screen Mode 6 Scoreboard + Mode D Arena + GTIA PMG Tanks/Shells + POKEY!
# =========================================================================
def build_tankxl():
    a = Asm6502(0xA000)

    RTCLOK = 0x14
    P1X    = 0x20; P1Y = 0x21; P1D = 0x22 # dir: 0=R, 1=L, 2=U, 3=D
    P2X    = 0x23; P2Y = 0x24; P2D = 0x25; P2_HUM = 0x26
    M0X    = 0x27; M0Y = 0x28; M0D = 0x29; M0A = 0x2A
    M1X    = 0x2B; M1Y = 0x2C; M1D = 0x2D; M1A = 0x2E
    S1     = 0x2F; S2  = 0x30
    CD1    = 0x31; CD2 = 0x32
    SFX_T  = 0x33; SFX_P = 0x34; BOOM_T = 0x35
    TMP0   = 0x36; TMP1 = 0x37

    DLIST   = 0x0400
    HUD_RAM = 0x0500
    PF_RAM  = 0x1000
    PMG     = 0x3800

    a.label("cart_start")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()

    # Build Display List: 3x $70 + 2x Mode 6 HUD + 88x Mode D Arena + JVB
    a.ldx_i(0)
    a.lda_i(0x70); a.sta_ax(DLIST); a.inx(); a.sta_ax(DLIST); a.inx(); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x46); a.sta_ax(DLIST); a.inx()
    a.lda_i(HUD_RAM & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(HUD_RAM >> 8); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x06); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x4D); a.sta_ax(DLIST); a.inx()
    a.lda_i(PF_RAM & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(PF_RAM >> 8); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x0D)
    a.label("dl_lp"); a.sta_ax(DLIST); a.inx(); a.cpx_i(97); a.bne("dl_lp")
    a.lda_i(0x41); a.sta_ax(DLIST); a.inx()
    a.lda_i(DLIST & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(DLIST >> 8); a.sta_ax(DLIST)

    # Clear PMG RAM
    a.lda_i(0); a.tax()
    a.label("cp_lp")
    a.sta_ax(PMG + 0x180); a.sta_ax(PMG + 0x200); a.sta_ax(PMG + 0x280)
    a.inx(); a.bne("cp_lp")

    # Draw Atari Tank Arena playfield (88 rows x 40 B): border + symmetrical center barriers
    a.lda_i(PF_RAM & 0xFF); a.sta_z(TMP0); a.lda_i(PF_RAM >> 8); a.sta_z(TMP1)
    a.ldx_i(0)
    a.label("pf_r")
    a.ldy_i(0)
    a.label("pf_c")
    a.lda_i(0x00)
    # Top/bottom border (rows 0..1, 86..87)
    a.cpx_i(2); a.bcc("pf_w")
    a.cpx_i(86); a.bcs("pf_w")
    # Left/right border (cols 0, 39)
    a.cpy_i(1); a.bcc("pf_w")
    a.cpy_i(39); a.bcs("pf_w")
    # Center barrier blocks (cols 19..20, rows 24..36 and 52..64)
    a.cpy_i(19); a.bcc("pf_st")
    a.cpy_i(21); a.bcs("pf_st")
    a.cpx_i(24); a.bcc("pf_st")
    a.cpx_i(36); a.bcc("pf_b")
    a.cpx_i(52); a.bcc("pf_st")
    a.cpx_i(64); a.bcs("pf_st")
    a.label("pf_b"); a.lda_i(0x55); a.jmp("pf_st") # Gold barrier
    a.label("pf_w"); a.lda_i(0xAA)                 # Blue outer wall
    a.label("pf_st")
    a.sta_iy(TMP0)
    a.iny(); a.cpy_i(40); a.bne("pf_c")
    a.clc(); a.lda_z(TMP0); a.adc_i(40); a.sta_z(TMP0)
    a.bcc("pf_nc"); a.inc_z(TMP1)
    a.label("pf_nc")
    a.inx(); a.cpx_i(88); a.bne("pf_r")

    a.ldx_i(0)
    a.label("hu_lp"); a.lda_ax("hud_init"); a.sta_ax(HUD_RAM); a.inx(); a.cpx_i(40); a.bne("hu_lp")

    # Configure GTIA / ANTIC colors
    a.lda_i(0x38); a.sta_a(0xD407)
    a.lda_i(0x03); a.sta_a(0xD01D)
    a.lda_i(0x01); a.sta_a(0xD008); a.sta_a(0xD009) # 2x wide P0 & P1 tanks!
    a.lda_i(0x05); a.sta_a(0xD00C)                  # 2x wide shells M0 & M1
    a.lda_i(0x2E); a.sta_a(0x02C0) # P0 = Gold Tank (P1)
    a.lda_i(0x46); a.sta_a(0x02C1) # P1 = Red Tank (P2)
    a.lda_i(0x2C); a.sta_a(0x02C4) # COLPF0 = Gold walls/HUD
    a.lda_i(0x84); a.sta_a(0x02C5) # COLPF1 = Blue border
    a.lda_i(0xC8); a.sta_a(0x02C6) # COLPF2 = Green HUD
    a.lda_i(0x48); a.sta_a(0x02C7) # COLPF3 = Red HUD
    a.lda_i(0xC2); a.sta_a(0x02C8) # COLBK  = Dark Green battlefield!
    a.lda_i(DLIST & 0xFF); a.sta_a(0x0230)
    a.lda_i(DLIST >> 8); a.sta_a(0x0231)
    a.lda_i(0x2E); a.sta_a(0x022F)
    a.lda_i(0x40); a.sta_a(0xD40E)
    a.cli()

    a.lda_i(0); a.sta_z(S1); a.sta_z(S2); a.sta_z(P2_HUM)
    a.jsr("reset_round")

    # ---- Main 60 Hz Loop ----
    a.label("main_loop")
    a.lda_z(RTCLOK)
    a.label("w_vbi"); a.cmp_z(RTCLOK); a.beq("w_vbi")

    a.jsr("upd_pokey")

    # P1 Movement & Fire
    a.lda_a(0x0278); a.sta_z(TMP0)
    a.and_i(0x01); a.bne("p1_d"); a.lda_z(P1Y); a.cmp_i(30); a.bcc("p1_d"); a.dec_z(P1Y); a.lda_i(2); a.sta_z(P1D)
    a.label("p1_d")
    a.lda_z(TMP0); a.and_i(0x02); a.bne("p1_l"); a.lda_z(P1Y); a.cmp_i(96); a.bcs("p1_l"); a.inc_z(P1Y); a.lda_i(3); a.sta_z(P1D)
    a.label("p1_l")
    a.lda_z(TMP0); a.and_i(0x04); a.bne("p1_r"); a.lda_z(P1X); a.cmp_i(56); a.bcc("p1_r"); a.dec_z(P1X); a.lda_i(1); a.sta_z(P1D)
    a.label("p1_r")
    a.lda_z(TMP0); a.and_i(0x08); a.bne("p1_f"); a.lda_z(P1X); a.cmp_i(184); a.bcs("p1_f"); a.inc_z(P1X); a.lda_i(0); a.sta_z(P1D)
    a.label("p1_f")
    a.lda_z(CD1); a.beq("p1_cf"); a.dec_z(CD1); a.jmp("p2_in")
    a.label("p1_cf")
    a.lda_a(0x0284); a.bne("p2_in")
    a.lda_z(P1X); a.clc(); a.adc_i(6); a.sta_z(M0X)
    a.lda_z(P1Y); a.clc(); a.adc_i(2); a.sta_z(M0Y)
    a.lda_z(P1D); a.sta_z(M0D); a.lda_i(1); a.sta_z(M0A); a.lda_i(16); a.sta_z(CD1)
    a.lda_i(8); a.sta_z(SFX_T); a.lda_i(24); a.sta_z(SFX_P)

    # P2 Movement & Fire (Auto-AI until P2 touches stick/fire!)
    a.label("p2_in")
    a.lda_a(0x0279); a.cmp_i(0x0F); a.bne("p2_h")
    a.lda_a(0x0285); a.beq("p2_h")
    a.lda_z(P2_HUM); a.bne("p2_hum")
    # Smart AI tracks P1 Y and fires!
    a.lda_z(RTCLOK); a.and_i(1); a.bne("p2_aif")
    a.lda_z(P2Y); a.cmp_z(P1Y); a.bcc("ai_dn")
    a.cmp_i(30); a.bcc("p2_aif"); a.dec_z(P2Y); a.jmp("p2_aif")
    a.label("ai_dn"); a.cmp_i(96); a.bcs("p2_aif"); a.inc_z(P2Y)
    a.label("p2_aif")
    a.lda_i(1); a.sta_z(P2D) # face left
    a.lda_z(CD2); a.beq("ai_sh"); a.dec_z(CD2); a.jmp("upd_ms")
    a.label("ai_sh")
    a.lda_z(P2X); a.sta_z(M1X); a.lda_z(P2Y); a.clc(); a.adc_i(2); a.sta_z(M1Y)
    a.lda_i(1); a.sta_z(M1D); a.sta_z(M1A); a.lda_i(45); a.sta_z(CD2)
    a.jmp("upd_ms")

    a.label("p2_h"); a.lda_i(1); a.sta_z(P2_HUM)
    a.label("p2_hum")
    a.lda_a(0x0279); a.sta_z(TMP0)
    a.and_i(0x01); a.bne("p2_d"); a.lda_z(P2Y); a.cmp_i(30); a.bcc("p2_d"); a.dec_z(P2Y); a.lda_i(2); a.sta_z(P2D)
    a.label("p2_d")
    a.lda_z(TMP0); a.and_i(0x02); a.bne("p2_l"); a.lda_z(P2Y); a.cmp_i(96); a.bcs("p2_l"); a.inc_z(P2Y); a.lda_i(3); a.sta_z(P2D)
    a.label("p2_l")
    a.lda_z(TMP0); a.and_i(0x04); a.bne("p2_r"); a.lda_z(P2X); a.cmp_i(56); a.bcc("p2_r"); a.dec_z(P2X); a.lda_i(1); a.sta_z(P2D)
    a.label("p2_r")
    a.lda_z(TMP0); a.and_i(0x08); a.bne("p2_f"); a.lda_z(P2X); a.cmp_i(184); a.bcs("p2_f"); a.inc_z(P2X); a.lda_i(0); a.sta_z(P2D)
    a.label("p2_f")
    a.lda_z(CD2); a.beq("p2_cf"); a.dec_z(CD2); a.jmp("upd_ms")
    a.label("p2_cf")
    a.lda_a(0x0285); a.bne("upd_ms")
    a.lda_z(P2X); a.clc(); a.adc_i(6); a.sta_z(M1X)
    a.lda_z(P2Y); a.clc(); a.adc_i(2); a.sta_z(M1Y)
    a.lda_z(P2D); a.sta_z(M1D); a.lda_i(1); a.sta_z(M1A); a.lda_i(16); a.sta_z(CD2)
    a.lda_i(8); a.sta_z(SFX_T); a.lda_i(32); a.sta_z(SFX_P)

    # Move Missiles M0 & M1
    a.label("upd_ms")
    a.lda_z(M0A); a.beq("um1")
    a.lda_z(M0D); a.beq("m0_r"); a.cmp_i(1); a.beq("m0_l"); a.cmp_i(2); a.beq("m0_u")
    a.inc_z(M0Y); a.inc_z(M0Y); a.jmp("m0_b")
    a.label("m0_u"); a.dec_z(M0Y); a.dec_z(M0Y); a.jmp("m0_b")
    a.label("m0_l"); a.dec_z(M0X); a.dec_z(M0X); a.dec_z(M0X); a.jmp("m0_b")
    a.label("m0_r"); a.inc_z(M0X); a.inc_z(M0X); a.inc_z(M0X)
    a.label("m0_b")
    a.lda_z(M0X); a.cmp_i(54); a.bcc("m0_k"); a.cmp_i(196); a.bcs("m0_k")
    a.lda_z(M0Y); a.cmp_i(26); a.bcc("m0_k"); a.cmp_i(102); a.bcc("um1")
    a.label("m0_k"); a.lda_i(0); a.sta_z(M0A); a.sta_a(0xD004)

    a.label("um1")
    a.lda_z(M1A); a.beq("chk_hit")
    a.lda_z(M1D); a.beq("m1_r"); a.cmp_i(1); a.beq("m1_l"); a.cmp_i(2); a.beq("m1_u")
    a.inc_z(M1Y); a.inc_z(M1Y); a.jmp("m1_b")
    a.label("m1_u"); a.dec_z(M1Y); a.dec_z(M1Y); a.jmp("m1_b")
    a.label("m1_l"); a.dec_z(M1X); a.dec_z(M1X); a.dec_z(M1X); a.jmp("m1_b")
    a.label("m1_r"); a.inc_z(M1X); a.inc_z(M1X); a.inc_z(M1X)
    a.label("m1_b")
    a.lda_z(M1X); a.cmp_i(54); a.bcc("m1_k"); a.cmp_i(196); a.bcs("m1_k")
    a.lda_z(M1Y); a.cmp_i(26); a.bcc("m1_k"); a.cmp_i(102); a.bcc("chk_hit")
    a.label("m1_k"); a.lda_i(0); a.sta_z(M1A); a.sta_a(0xD005)

    # Hardware GTIA Collision Check: M0PL ($D008 bit 1 = hit P1!), M1PL ($D009 bit 0 = hit P0!)
    a.label("chk_hit")
    a.lda_z(M0A); a.beq("ch_m1")
    a.lda_a(0xD008); a.and_i(0x02); a.beq("ch_m1")
    a.inc_z(S1); a.lda_z(S1); a.cmp_i(10); a.bcc("ch_s1"); a.lda_i(0); a.sta_z(S1); a.sta_z(S2)
    a.label("ch_s1"); a.lda_i(18); a.sta_z(BOOM_T); a.jsr("reset_round"); a.jmp("do_drw")
    a.label("ch_m1")
    a.lda_z(M1A); a.beq("do_drw")
    a.lda_a(0xD009); a.and_i(0x01); a.beq("do_drw")
    a.inc_z(S2); a.lda_z(S2); a.cmp_i(10); a.bcc("ch_s2"); a.lda_i(0); a.sta_z(S1); a.sta_z(S2)
    a.label("ch_s2"); a.lda_i(18); a.sta_z(BOOM_T); a.jsr("reset_round")

    a.label("do_drw")
    a.sta_a(0xD01E) # HITCLR
    a.jsr("draw_pmg")
    a.lda_z(S1); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 3)
    a.lda_z(S2); a.clc(); a.adc_i(16 + 0xC0); a.sta_a(HUD_RAM + 18)
    a.jmp("main_loop")

    a.label("reset_round")
    a.lda_i(70); a.sta_z(P1X); a.lda_i(64); a.sta_z(P1Y); a.lda_i(0); a.sta_z(P1D)
    a.lda_i(172); a.sta_z(P2X); a.lda_i(64); a.sta_z(P2Y); a.lda_i(1); a.sta_z(P2D)
    a.lda_i(0); a.sta_z(M0A); a.sta_z(M1A); a.sta_a(0xD004); a.sta_a(0xD005)
    a.lda_i(15); a.sta_z(CD1); a.sta_z(CD2)
    a.rts()

    a.label("draw_pmg")
    a.lda_i(0); a.ldx_i(24)
    a.label("dp_cl")
    a.sta_ax(PMG + 0x180); a.sta_ax(PMG + 0x200); a.sta_ax(PMG + 0x280)
    a.inx(); a.cpx_i(108); a.bne("dp_cl")
    a.lda_z(P1X); a.sta_a(0xD000)
    a.ldx_z(P1Y); a.ldy_i(0)
    a.label("dp_1"); a.lda_ay("spr_tank"); a.sta_ax(PMG + 0x200); a.inx(); a.iny(); a.cpy_i(7); a.bne("dp_1")
    a.lda_z(P2X); a.sta_a(0xD001)
    a.ldx_z(P2Y); a.ldy_i(0)
    a.label("dp_2"); a.lda_ay("spr_tank"); a.sta_ax(PMG + 0x280); a.inx(); a.iny(); a.cpy_i(7); a.bne("dp_2")
    a.lda_z(M0A); a.beq("dp_m1")
    a.lda_z(M0X); a.sta_a(0xD004); a.ldx_z(M0Y); a.lda_i(0x03); a.sta_ax(PMG + 0x180); a.sta_ax(PMG + 0x181)
    a.label("dp_m1")
    a.lda_z(M1A); a.beq("dp_dn")
    a.lda_z(M1X); a.sta_a(0xD005); a.ldx_z(M1Y); a.lda_i(0x0C); a.ora_z(0) if False else None
    a.lda_ax(PMG + 0x180); a.ora_i(0x0C); a.sta_ax(PMG + 0x180)
    a.lda_ax(PMG + 0x181); a.ora_i(0x0C); a.sta_ax(PMG + 0x181)
    a.label("dp_dn"); a.rts()

    a.label("upd_pokey")
    a.lda_z(SFX_T); a.beq("up_m0")
    a.dec_z(SFX_T); a.lda_z(SFX_P); a.sta_a(0xD200); a.clc(); a.adc_i(4); a.sta_z(SFX_P)
    a.lda_i(0xA9); a.sta_a(0xD201); a.jmp("up_b")
    a.label("up_m0"); a.lda_i(0); a.sta_a(0xD201)
    a.label("up_b")
    a.lda_z(BOOM_T); a.beq("up_m1")
    a.dec_z(BOOM_T); a.lda_i(100); a.sta_a(0xD202); a.lda_i(0x8C); a.sta_a(0xD203); a.rts()
    a.label("up_m1"); a.lda_i(0); a.sta_a(0xD203)
    a.rts()

    a.label("spr_tank"); a.db(0x3C, 0x7E, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C)
    a.label("hud_init")
    for b in ascii_to_sc("P1:0  TANK XL  P2:0 "): a.db(b)
    for b in ascii_to_sc(" ATARI 800XL  2PNET "): a.db(b | 0x80)

    a.pad_to(0xBFFA, 0xFF)
    a.dw("cart_start"); a.db(0x00); a.db(0x04); a.dw("cart_start")
    return a.link(8192)


# =========================================================================
# 5. Clean-Room 2 KiB Atari 5200 BIOS ($F800-$FFFF)
#    $F800-$FBFF: Authentic 128-glyph Atari 8x8 charset (CHBASE=$F8)
#    $FC00-$FFFF: 5200 RESET / NMI (DLI+VBI) / IRQ (Keypad) -> JMP ($BFFE)
# =========================================================================
def build_a5200_bios(f8):
    a = Asm6502(0xFC00)

    # 5200 OS zero-page shadow registers
    RTCLOK_H = 0x01
    RTCLOK_L = 0x02
    SDLSTL   = 0x05
    SDLSTH   = 0x06
    SDMCTL   = 0x07
    PCOLR0   = 0x08  # ..$0B
    COLOR0   = 0x0C  # ..$10
    PADDL0   = 0x11  # ..$14
    KBC_SH   = 0x24

    # 5200 RAM interrupt vectors ($0200-$020B)
    VDSLST   = 0x0200
    VVBLKI   = 0x0202
    VVBLKD   = 0x0204
    VKEYBD   = 0x0208

    a.label("bios_reset")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()

    # Silence POKEY ($E800-$E808) & disable ANTIC DMA ($D400)
    a.lda_i(0x00)
    a.sta_a(0xD400); a.sta_a(0xD40E)
    a.sta_a(0xC01D)
    a.ldx_i(0x08)
    a.label("clr_pk"); a.sta_ax(0xE800); a.dex(); a.bpl("clr_pk")

    # Clear 5200 16 KiB RAM ($0000-$3FFF)
    a.lda_i(0x00); a.sta_z(0x00); a.sta_z(0x01)
    a.ldx_i(0x40)
    a.label("clr_pg")
    a.ldy_i(0x00)
    a.label("clr_bt"); a.sta_iy(0x00); a.iny(); a.bne("clr_bt")
    a.inc_z(0x01); a.dex(); a.bne("clr_pg")
    a.lda_i(0x00); a.sta_z(0x01)

    # Install default 5200 OS vectors in $0200-$0209 from table
    a.ldx_i(0)
    a.label("cp_vec")
    a.lda_ax("vec_init"); a.sta_ax(VDSLST)
    a.inx(); a.cpx_i(10); a.bne("cp_vec")

    a.lda_i(0xFF); a.sta_z(KBC_SH)
    a.lda_i(0xF8); a.sta_a(0xD409) # CHBASE = $F800 (5200 BIOS font)
    a.lda_i(0x03); a.sta_a(0xE80F) # SKCTL enable keyboard scan
    a.lda_i(0x40); a.sta_a(0xE80E) # POKEY IRQEN = keyboard
    a.lda_i(0x04); a.sta_a(0xC01F) # GTIA CONSOL = enable pot mux
    a.sta_a(0xE80B)                # POTGO
    a.cli()

    # Boot Atari 5200 cartridge via standard $BFFE/$BFFF vector!
    a.db(0x6C, 0xFE, 0xBF)       # JMP ($BFFE)

    # NMI Dispatcher (DLI vs VBI)
    a.label("bios_nmi")
    a.pha(); a.txa(); a.pha(); a.tya(); a.pha()
    a.lda_a(0xD40F)                # NMIST
    a.and_i(0x80); a.beq("nmi_vbi")
    a.sta_a(0xD40F)
    a.jsr("call_dli")
    a.jmp("nmi_out")
    a.label("nmi_vbi")
    a.sta_a(0xD40F)
    a.jsr("call_vbi")
    a.label("nmi_out")
    a.pla(); a.tay(); a.pla(); a.tax(); a.pla()
    a.rti()

    a.label("call_dli"); a.db(0x6C, 0x00, 0x02) # JMP ($0200)
    a.label("call_vbi"); a.db(0x6C, 0x02, 0x02) # JMP ($0202)
    a.label("call_vbd"); a.db(0x6C, 0x04, 0x02) # JMP ($0204)
    a.label("call_kbd"); a.db(0x6C, 0x08, 0x02) # JMP ($0208)

    # Default Immediate VBI Handler (updates 5200 shadows + POT0..3!)
    a.label("def_vbi")
    a.inc_z(RTCLOK_L); a.bne("dv_sh"); a.inc_z(RTCLOK_H)
    a.label("dv_sh")
    a.lda_z(SDMCTL); a.sta_a(0xD400)
    a.lda_z(SDLSTL); a.sta_a(0xD402)
    a.lda_z(SDLSTH); a.sta_a(0xD403)
    a.ldx_i(0)
    a.label("dv_c")
    a.lda_zx(PCOLR0); a.sta_ax(0xC012)
    a.inx(); a.cpx_i(9); a.bne("dv_c")
    a.ldx_i(0)
    a.label("dv_p")
    a.lda_ax(0xE800); a.sta_zx(PADDL0)
    a.inx(); a.cpx_i(4); a.bne("dv_p")
    a.sta_a(0xE80B)                # POTGO
    a.jmp("call_vbd")

    a.label("def_kbd")
    a.lda_a(0xE809); a.sta_z(KBC_SH)
    a.rts()

    a.label("def_rti")
    a.rts()

    # IRQ Dispatcher (POKEY Keypad IRQ)
    a.label("bios_irq")
    a.pha(); a.txa(); a.pha(); a.tya(); a.pha()
    a.lda_a(0xE80E)
    a.and_i(0x40); a.bne("irq_dn")
    a.lda_i(0x00); a.sta_a(0xE80E)
    a.lda_i(0x40); a.sta_a(0xE80E)
    a.jsr("call_kbd")
    a.label("irq_dn")
    a.pla(); a.tay(); a.pla(); a.tax(); a.pla()
    a.rti()

    a.label("vec_init")
    a.dw("def_rti") # $0200 VDSLST
    a.dw("def_vbi") # $0202 VVBLKI
    a.dw("def_rti") # $0204 VVBLKD
    a.dw("def_rti") # $0206 reserved
    a.dw("def_kbd") # $0208 VKEYBD

    a.pad_to(0xFFFA, 0xFF)
    a.dw("bios_nmi")
    a.dw("bios_reset")
    a.dw("bios_irq")

    code1k = a.link(1024)
    assert len(f8) == 1024 and len(code1k) == 1024
    return bytes(f8) + code1k


# =========================================================================
# 6. XEGSWARS.CAR (32 KiB XEGS Bank-Switched .CAR Type 13 — 4 x 8 KiB Banks!)
#    Banks 0..2 switchable at $8000-$9FFF via writes to $D500!
#    Bank 3 fixed at $A000-$BFFF with Mode 6 HUD + Mode E 4-color sectors + PMG + POKEY!
# =========================================================================
def build_xegswars():
    def build_sector_bank(bank_id, col_pf0, col_pf1, col_pf2, col_bk, bass_notes, tag_str, pat_a, pat_b):
        b = Asm6502(0x8000)
        # Fixed entry table at $8000..$801F so fixed Bank 3 calls into ANY switched bank!
        b.label("bank_meta")
        b.db(bank_id, col_pf0, col_pf1, col_pf2, col_bk, pat_a, pat_b, 0x00)
        for n in bass_notes: b.db(n)
        for ch in ascii_to_sc(tag_str.ljust(8)[:8]): b.db(ch | 0x80)
        # Entry at $8014: draw_sector_pf(PF_RAM=$1000, 160 rows x 40 B)
        b.pad_to(0x8014, 0xEA)
        b.label("draw_sector")
        TMP0, TMP1, ROW = 0x50, 0x51, 0x52
        b.lda_i(0x00); b.sta_z(TMP0); b.lda_i(0x10); b.sta_z(TMP1)
        b.lda_i(0); b.sta_z(ROW)
        b.label("ds_r")
        b.ldy_i(0)
        b.label("ds_c")
        b.lda_i(0x00)
        # Left/right glowing trench walls (cols 0..2 and 37..39)
        b.cpy_i(3); b.bcc("ds_w")
        b.cpy_i(37); b.bcs("ds_w")
        # Bank-specific scenic bands & star clusters!
        b.lda_z(ROW); b.and_i(15); b.bne("ds_st")
        b.tya(); b.eor_z(ROW); b.and_i(7); b.bne("ds_st")
        b.lda_i(pat_a); b.jmp("ds_wr")
        b.label("ds_st")
        b.lda_z(ROW); b.and_i(31); b.cmp_i(20); b.bne("ds_z")
        b.cpy_i(12); b.bcc("ds_z"); b.cpy_i(28); b.bcs("ds_z")
        b.lda_i(pat_b); b.jmp("ds_wr")
        b.label("ds_w")
        b.lda_i(pat_a); b.jmp("ds_wr")
        b.label("ds_z")
        b.lda_i(0x00)
        b.label("ds_wr")
        b.sta_iy(TMP0)
        b.iny(); b.cpy_i(40); b.bne("ds_c")
        b.clc(); b.lda_z(TMP0); b.adc_i(40); b.sta_z(TMP0)
        b.bcc("ds_nc"); b.inc_z(TMP1)
        b.label("ds_nc")
        b.inc_z(ROW); b.lda_z(ROW); b.cmp_i(160); b.bne("ds_r")
        b.rts()
        return b.link(8192)

    bank0 = build_sector_bank(0, 0x2C, 0x86, 0xC8, 0x00, [180, 160, 142, 160], "NEBULA  ", 0xAA, 0x55)
    bank1 = build_sector_bank(1, 0x38, 0x28, 0xA8, 0x10, [140, 125, 112, 125], "ASTEROID", 0x55, 0xFF)
    bank2 = build_sector_bank(2, 0x48, 0x66, 0xEC, 0x40, [110, 98,  88,  104], "CITADEL ", 0xFF, 0xAA)

    # Fixed Bank 3 ($A000-$BFFF)
    a = Asm6502(0xA000)
    RTCLOK  = 0x14
    PX      = 0x20; PY = 0x21; MX = 0x22; MY = 0x23; M_ACT = 0x24
    EX      = 0x25; EY = 0x28; EDX = 0x2B # 3 enemies
    SCORE_L = 0x2E; SCORE_H = 0x2F
    CUR_BNK = 0x30; BNK_TMR = 0x31; KILLS = 0x32
    FIRE_CD = 0x33; SFX1_T = 0x34; SFX1_F = 0x35; SFX2_T = 0x36; BASS_T = 0x37
    TMP0    = 0x38

    DLIST   = 0x0400
    HUD_RAM = 0x0500
    PF_RAM  = 0x1000
    PMG     = 0x3800

    a.label("cart_start")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()

    # Build Display List: 3x $70 + 2x Mode 6 HUD + 160x Mode E playfield + JVB
    a.ldx_i(0)
    a.lda_i(0x70); a.sta_ax(DLIST); a.inx(); a.sta_ax(DLIST); a.inx(); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x46); a.sta_ax(DLIST); a.inx()
    a.lda_i(HUD_RAM & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(HUD_RAM >> 8); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x06); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x4E); a.sta_ax(DLIST); a.inx()
    a.lda_i(PF_RAM & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(PF_RAM >> 8); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x0E)
    a.label("dl_lp"); a.sta_ax(DLIST); a.inx(); a.cpx_i(169); a.bne("dl_lp")
    a.lda_i(0x41); a.sta_ax(DLIST); a.inx()
    a.lda_i(DLIST & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(DLIST >> 8); a.sta_ax(DLIST)

    # Init HUD text
    a.ldx_i(0)
    a.label("hu_lp"); a.lda_ax("hud_init"); a.sta_ax(HUD_RAM); a.inx(); a.cpx_i(40); a.bne("hu_lp")

    # Configure PMG & ANTIC
    a.lda_i(0x38); a.sta_a(0xD407)
    a.lda_i(0x03); a.sta_a(0xD01D)
    a.lda_i(0x01); a.sta_a(0xD008); a.sta_a(0xD009); a.sta_a(0xD00A); a.sta_a(0xD00B)
    a.lda_i(0x05); a.sta_a(0xD00C)
    a.lda_i(0x0E); a.sta_a(0x02C0)
    a.lda_i(0x46); a.sta_a(0x02C1)
    a.lda_i(0x2A); a.sta_a(0x02C2)
    a.lda_i(0xA8); a.sta_a(0x02C3)
    a.lda_i(0x48); a.sta_a(0x02C7)
    a.lda_i(DLIST & 0xFF); a.sta_a(0x0230)
    a.lda_i(DLIST >> 8); a.sta_a(0x0231)
    a.lda_i(0x2E); a.sta_a(0x022F)
    a.lda_i(0x40); a.sta_a(0xD40E)
    a.cli()

    # Start in XEGS Bank 0!
    a.lda_i(0); a.sta_z(CUR_BNK); a.sta_z(SCORE_L); a.sta_z(SCORE_H); a.sta_z(KILLS)
    a.sta_z(M_ACT); a.sta_z(FIRE_CD); a.sta_z(BNK_TMR)
    a.lda_i(120); a.sta_z(PX); a.lda_i(94); a.sta_z(PY)
    a.lda_i(75); a.sta_z(EX); a.lda_i(120); a.sta_z(EX + 1); a.lda_i(165); a.sta_z(EX + 2)
    a.lda_i(28); a.sta_z(EY); a.lda_i(42); a.sta_z(EY + 1); a.lda_i(58); a.sta_z(EY + 2)
    a.lda_i(1); a.sta_z(EDX); a.lda_i(0xFF); a.sta_z(EDX + 1); a.lda_i(1); a.sta_z(EDX + 2)
    a.jsr("load_sector_bank")

    a.label("main_loop")
    a.lda_z(RTCLOK)
    a.label("w_vbi"); a.cmp_z(RTCLOK); a.beq("w_vbi")

    # Auto-cycle XEGS banks every 180 frames (3 sec) OR every 3 kills to showcase live $D500 banking!
    a.inc_z(BNK_TMR)
    a.lda_z(BNK_TMR); a.cmp_i(180); a.bcc("ck_joy")
    a.lda_i(0); a.sta_z(BNK_TMR)
    a.inc_z(CUR_BNK); a.lda_z(CUR_BNK); a.cmp_i(3); a.bcc("do_sw"); a.lda_i(0); a.sta_z(CUR_BNK)
    a.label("do_sw"); a.jsr("load_sector_bank")

    a.label("ck_joy")
    a.lda_a(0x0278); a.sta_z(TMP0)
    a.and_i(0x04); a.bne("ck_r"); a.lda_z(PX); a.cmp_i(62); a.bcc("ck_f"); a.dec_z(PX); a.dec_z(PX)
    a.label("ck_r")
    a.lda_z(TMP0); a.and_i(0x08); a.bne("ck_f"); a.lda_z(PX); a.cmp_i(182); a.bcs("ck_f"); a.inc_z(PX); a.inc_z(PX)
    a.label("ck_f")
    a.lda_z(FIRE_CD); a.beq("can_f"); a.dec_z(FIRE_CD); a.jmp("upd_m")
    a.label("can_f")
    a.lda_a(0x0284); a.bne("upd_m")
    a.lda_z(PX); a.clc(); a.adc_i(6); a.sta_z(MX)
    a.lda_z(PY); a.sec(); a.sbc_i(4); a.sta_z(MY)
    a.lda_i(1); a.sta_z(M_ACT); a.lda_i(10); a.sta_z(FIRE_CD)
    a.lda_i(8); a.sta_z(SFX1_T); a.lda_i(20); a.sta_z(SFX1_F)

    a.label("upd_m")
    a.lda_z(M_ACT); a.beq("upd_en")
    a.lda_z(MY); a.sec(); a.sbc_i(3); a.sta_z(MY)
    a.cmp_i(24); a.bcs("upd_en")
    a.lda_i(0); a.sta_z(M_ACT); a.sta_a(0xD004)

    a.label("upd_en")
    a.ldx_i(0)
    a.label("ue_lp")
    a.clc(); a.lda_zx(EX); a.adc_zx(EDX); a.sta_zx(EX)
    a.cmp_i(62); a.bcs("ue_hi"); a.lda_i(1); a.sta_zx(EDX); a.jmp("ue_nx")
    a.label("ue_hi"); a.cmp_i(180); a.bcc("ue_nx"); a.lda_i(0xFF); a.sta_zx(EDX)
    a.label("ue_nx"); a.inx(); a.cpx_i(3); a.bne("ue_lp")

    # Hardware M0PL collision
    a.lda_z(M_ACT); a.beq("no_hit")
    a.lda_a(0xD008); a.and_i(0x0E); a.beq("no_hit")
    a.lda_i(0); a.sta_z(M_ACT); a.sta_a(0xD004)
    a.lda_i(14); a.sta_z(SFX2_T)
    a.clc(); a.lda_z(SCORE_L); a.adc_i(0x10); a.sta_z(SCORE_L)
    a.cmp_i(0xA0); a.bcc("ck_k"); a.sec(); a.sbc_i(0xA0); a.sta_z(SCORE_L); a.inc_z(SCORE_H)
    a.label("ck_k")
    a.inc_z(KILLS); a.lda_z(KILLS); a.cmp_i(3); a.bcc("no_hit")
    a.lda_i(0); a.sta_z(KILLS); a.sta_z(BNK_TMR)
    a.inc_z(CUR_BNK); a.lda_z(CUR_BNK); a.cmp_i(3); a.bcc("sw_k"); a.lda_i(0); a.sta_z(CUR_BNK)
    a.label("sw_k"); a.jsr("load_sector_bank")

    a.label("no_hit")
    a.sta_a(0xD01E) # HITCLR
    a.jsr("draw_pmg")
    a.jsr("upd_pokey")
    a.jmp("main_loop")

    # ---- Switch XEGS Bank via real $D500 write & call $8014 in switched bank! ----
    a.label("load_sector_bank")
    a.lda_z(CUR_BNK)
    a.sta_a(0xD500)                 # REAL XEGS BANK SWITCH!
    a.lda_a(0x8001); a.sta_a(0x02C4) # COLPF0 from bank
    a.lda_a(0x8002); a.sta_a(0x02C5) # COLPF1 from bank
    a.lda_a(0x8003); a.sta_a(0x02C6) # COLPF2 from bank
    a.lda_a(0x8004); a.sta_a(0x02C8) # COLBK from bank
    # Copy bank tag (8 chars at $800C..$8013) into HUD row 1!
    a.ldx_i(0)
    a.label("cp_tg")
    a.lda_ax(0x800C); a.sta_ax(HUD_RAM + 28)
    a.inx(); a.cpx_i(8); a.bne("cp_tg")
    # Update bank number digit from $8000 (verifies switched bank read!)
    a.lda_a(0x8000); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 9)
    # Call switched bank playfield renderer at $8014!
    a.db(0x20, 0x14, 0x80)        # JSR $8014
    a.rts()

    a.label("draw_pmg")
    a.lda_i(0); a.ldx_i(20)
    a.label("dp_cl")
    a.sta_ax(PMG + 0x180); a.sta_ax(PMG + 0x200); a.sta_ax(PMG + 0x280)
    a.sta_ax(PMG + 0x300); a.sta_ax(PMG + 0x380)
    a.inx(); a.cpx_i(110); a.bne("dp_cl")
    a.lda_z(PX); a.sta_a(0xD000)
    a.ldx_z(PY); a.ldy_i(0)
    a.label("dp_0"); a.lda_ay("spr_ship"); a.sta_ax(PMG + 0x200); a.inx(); a.iny(); a.cpy_i(7); a.bne("dp_0")
    a.lda_z(M_ACT); a.beq("dp_e")
    a.lda_z(MX); a.sta_a(0xD004); a.ldx_z(MY); a.lda_i(0x03); a.sta_ax(PMG + 0x180); a.sta_ax(PMG + 0x181)
    a.label("dp_e")
    a.lda_z(EX); a.sta_a(0xD001); a.ldx_z(EY); a.ldy_i(0)
    a.label("dp_1"); a.lda_ay("spr_en"); a.sta_ax(PMG + 0x280); a.inx(); a.iny(); a.cpy_i(6); a.bne("dp_1")
    a.lda_z(EX + 1); a.sta_a(0xD002); a.ldx_z(EY + 1); a.ldy_i(0)
    a.label("dp_2"); a.lda_ay("spr_en"); a.sta_ax(PMG + 0x300); a.inx(); a.iny(); a.cpy_i(6); a.bne("dp_2")
    a.lda_z(EX + 2); a.sta_a(0xD003); a.ldx_z(EY + 2); a.ldy_i(0)
    a.label("dp_3"); a.lda_ay("spr_en"); a.sta_ax(PMG + 0x380); a.inx(); a.iny(); a.cpy_i(6); a.bne("dp_3")
    # Update 4 score digits
    a.lda_z(SCORE_H); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 15)
    a.lda_z(SCORE_H); a.and_i(15); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 16)
    a.lda_z(SCORE_L); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 17)
    a.lda_z(SCORE_L); a.and_i(15); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 18)
    a.rts()

    a.label("upd_pokey")
    a.inc_z(BASS_T)
    a.lda_z(BASS_T); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.and_i(3); a.tax()
    a.lda_ax(0x8008); a.sta_a(0xD200) # Bank-specific bassline note!
    a.lda_i(0xA4); a.sta_a(0xD201)
    a.lda_z(SFX1_T); a.beq("up_m1")
    a.dec_z(SFX1_T); a.lda_z(SFX1_F); a.sta_a(0xD202); a.clc(); a.adc_i(5); a.sta_z(SFX1_F)
    a.lda_i(0xAA); a.sta_a(0xD203); a.jmp("up_c2")
    a.label("up_m1"); a.lda_i(0); a.sta_a(0xD203)
    a.label("up_c2")
    a.lda_z(SFX2_T); a.beq("up_m2")
    a.dec_z(SFX2_T); a.lda_i(85); a.sta_a(0xD204); a.lda_i(0x8A); a.sta_a(0xD205); a.rts()
    a.label("up_m2"); a.lda_i(0); a.sta_a(0xD205)
    a.rts()

    a.label("spr_ship"); a.db(0x18, 0x3C, 0x3C, 0x7E, 0xFF, 0xDB, 0x81)
    a.label("spr_en");   a.db(0x7E, 0xFF, 0xDB, 0xFF, 0x66, 0xC3)
    a.label("hud_init")
    for b in ascii_to_sc("XEGS BNK:0  SC:0000 "): a.db(b)
    for b in ascii_to_sc("SECTOR: NEBULA  32K "): a.db(b | 0x80)

    a.pad_to(0xBFFA, 0xFF)
    a.dw("cart_start"); a.db(0x00); a.db(0x04); a.dw("cart_start")
    bank3 = a.link(8192)

    rom32k = bank0 + bank1 + bank2 + bank3
    assert len(rom32k) == 32768
    csum = sum(rom32k) & 0xFFFFFFFF
    hdr = b"CART" + struct.pack(">III", 13, csum, 0) # Type 13 = XEGS 32K
    return hdr + rom32k


# =========================================================================
# 7. A5200INV.A52 (16 KiB Atari 5200 Cartridge @ $8000-$BFFF)
#    Authentic 5200 hardware map ($C000 GTIA, $D400 ANTIC, $E800 POKEY + POT0!)
#    Boots via $BFFE/$BFFF vector through 5200 BIOS!
# =========================================================================
def build_a5200inv():
    a = Asm6502(0x8000)

    RTCLOK  = 0x02  # 5200 OS RTCLOK_L
    SDLSTL  = 0x05; SDLSTH = 0x06; SDMCTL = 0x07
    PCOLR0  = 0x08; COLOR0 = 0x0C; PADDL0 = 0x11

    PX      = 0x30; MX = 0x31; MY = 0x32; M_ACT = 0x33
    EX      = 0x34; EY = 0x37; EDX = 0x3A # 3 diving invaders
    SCORE_L = 0x3D; SCORE_H = 0x3E
    FIRE_CD = 0x3F; SFX1_T = 0x40; SFX1_F = 0x41; SFX2_T = 0x42; MARCH_T = 0x43
    TMP0    = 0x44; TMP1 = 0x45

    DLIST   = 0x0400
    HUD_RAM = 0x0500
    PF_RAM  = 0x1000
    PMG     = 0x3800

    a.label("cart_start")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()

    # Build Display List: 3x $70 + 2x Mode 6 HUD + 160x Mode E starfield/bunkers + JVB
    a.ldx_i(0)
    a.lda_i(0x70); a.sta_ax(DLIST); a.inx(); a.sta_ax(DLIST); a.inx(); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x46); a.sta_ax(DLIST); a.inx()
    a.lda_i(HUD_RAM & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(HUD_RAM >> 8); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x06); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x4E); a.sta_ax(DLIST); a.inx()
    a.lda_i(PF_RAM & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(PF_RAM >> 8); a.sta_ax(DLIST); a.inx()
    a.lda_i(0x0E)
    a.label("dl_lp"); a.sta_ax(DLIST); a.inx(); a.cpx_i(169); a.bne("dl_lp")
    a.lda_i(0x41); a.sta_ax(DLIST); a.inx()
    a.lda_i(DLIST & 0xFF); a.sta_ax(DLIST); a.inx()
    a.lda_i(DLIST >> 8); a.sta_ax(DLIST)

    # Draw 5200 Galactic Playfield: 4 green defense bunkers + glowing horizon + starfield!
    a.lda_i(PF_RAM & 0xFF); a.sta_z(TMP0); a.lda_i(PF_RAM >> 8); a.sta_z(TMP1)
    a.ldx_i(0)
    a.label("pf_r")
    a.ldy_i(0)
    a.label("pf_c")
    a.lda_i(0x00)
    # Bottom glowing cyan ground line (rows 154..157)
    a.cpx_i(154); a.bcc("pf_bk"); a.cpx_i(158); a.bcs("pf_st")
    a.lda_i(0xAA); a.jmp("pf_st")
    # 4 Green Bunkers at rows 126..136, cols 5..8, 14..17, 23..26, 32..35
    a.label("pf_bk")
    a.cpx_i(126); a.bcc("pf_star"); a.cpx_i(137); a.bcs("pf_st")
    a.tya(); a.and_i(7); a.cmp_i(4); a.bcc("pf_st")
    a.cpy_i(36); a.bcs("pf_st")
    a.lda_i(0xFF); a.jmp("pf_st")
    a.label("pf_star")
    a.txa(); a.and_i(15); a.bne("pf_st")
    a.tya(); a.eor_z(TMP1); a.and_i(7); a.bne("pf_st")
    a.lda_i(0x55)
    a.label("pf_st")
    a.sta_iy(TMP0)
    a.iny(); a.cpy_i(40); a.bne("pf_c")
    a.clc(); a.lda_z(TMP0); a.adc_i(40); a.sta_z(TMP0)
    a.bcc("pf_nc"); a.inc_z(TMP1)
    a.label("pf_nc")
    a.inx(); a.cpx_i(160); a.bne("pf_r")

    a.ldx_i(0)
    a.label("hu_lp"); a.lda_ax("hud_init"); a.sta_ax(HUD_RAM); a.inx(); a.cpx_i(40); a.bne("hu_lp")

    # Configure Atari 5200 GTIA ($C000) & ANTIC ($D400) via 5200 OS shadows!
    a.lda_i(0x38); a.sta_a(0xD407)   # PMBASE = $3800
    a.lda_i(0x03); a.sta_a(0xC01D)   # GRACTL ($C01D on 5200!)
    a.lda_i(0x01); a.sta_a(0xC008); a.sta_a(0xC009); a.sta_a(0xC00A); a.sta_a(0xC00B)
    a.lda_i(0x05); a.sta_a(0xC00C)
    a.lda_i(0x0E); a.sta_z(PCOLR0)     # White 5200 Laser Cannon
    a.lda_i(0x46); a.sta_z(PCOLR0 + 1) # Red Invader
    a.lda_i(0x2E); a.sta_z(PCOLR0 + 2) # Gold Invader
    a.lda_i(0x98); a.sta_z(PCOLR0 + 3) # Magenta Invader
    a.lda_i(0x2C); a.sta_z(COLOR0)     # Gold HUD/Stars
    a.lda_i(0xA8); a.sta_z(COLOR0 + 1) # Cyan Horizon
    a.lda_i(0xC8); a.sta_z(COLOR0 + 2) # Green Bunkers/HUD
    a.lda_i(0x48); a.sta_z(COLOR0 + 3) # Red HUD
    a.lda_i(0x00); a.sta_z(COLOR0 + 4) # Black Space
    a.lda_i(DLIST & 0xFF); a.sta_z(SDLSTL)
    a.lda_i(DLIST >> 8); a.sta_z(SDLSTH)
    a.lda_i(0x2E); a.sta_z(SDMCTL)
    a.lda_i(0x40); a.sta_a(0xD40E)   # VBI NMI enable!
    a.cli()

    a.lda_i(120); a.sta_z(PX)
    a.lda_i(0); a.sta_z(M_ACT); a.sta_z(SCORE_L); a.sta_z(SCORE_H); a.sta_z(FIRE_CD)
    a.lda_i(70); a.sta_z(EX); a.lda_i(120); a.sta_z(EX + 1); a.lda_i(168); a.sta_z(EX + 2)
    a.lda_i(28); a.sta_z(EY); a.lda_i(42); a.sta_z(EY + 1); a.lda_i(56); a.sta_z(EY + 2)
    a.lda_i(1); a.sta_z(EDX); a.lda_i(0xFF); a.sta_z(EDX + 1); a.lda_i(1); a.sta_z(EDX + 2)

    a.label("main_loop")
    a.lda_z(RTCLOK)
    a.label("w_vbi"); a.cmp_z(RTCLOK); a.beq("w_vbi")

    # Read authentic Atari 5200 Analog Potentiometer PADDL0 ($11 from $E800 POT0: <80 Left, >148 Right)!
    a.lda_z(PADDL0)
    a.cmp_i(80); a.bcs("ck_r")
    a.lda_z(PX); a.cmp_i(58); a.bcc("ck_f"); a.dec_z(PX); a.dec_z(PX); a.jmp("ck_f")
    a.label("ck_r")
    a.cmp_i(148); a.bcc("ck_f")
    a.lda_z(PX); a.cmp_i(184); a.bcs("ck_f"); a.inc_z(PX); a.inc_z(PX)

    # Read 5200 Bottom Fire ($C010 TRIG0) OR Top Fire ($E80F SKSTAT bit 3)!
    a.label("ck_f")
    a.lda_z(FIRE_CD); a.beq("can_f"); a.dec_z(FIRE_CD); a.jmp("upd_m")
    a.label("can_f")
    a.lda_a(0xC010); a.beq("do_fire")
    a.lda_a(0xE80F); a.and_i(0x08); a.bne("upd_m")
    a.label("do_fire")
    a.lda_z(PX); a.clc(); a.adc_i(6); a.sta_z(MX)
    a.lda_i(94); a.sta_z(MY)
    a.lda_i(1); a.sta_z(M_ACT); a.lda_i(10); a.sta_z(FIRE_CD)
    a.lda_i(9); a.sta_z(SFX1_T); a.lda_i(16); a.sta_z(SFX1_F)

    a.label("upd_m")
    a.lda_z(M_ACT); a.beq("upd_en")
    a.lda_z(MY); a.sec(); a.sbc_i(3); a.sta_z(MY)
    a.cmp_i(24); a.bcs("upd_en")
    a.lda_i(0); a.sta_z(M_ACT); a.sta_a(0xC004)

    a.label("upd_en")
    a.ldx_i(0)
    a.label("ue_lp")
    a.lda_z(RTCLOK); a.and_i(3); a.bne("ue_x")
    a.inc_zx(EY); a.lda_zx(EY); a.cmp_i(86); a.bcc("ue_x"); a.lda_i(26); a.sta_zx(EY)
    a.label("ue_x")
    a.clc(); a.lda_zx(EX); a.adc_zx(EDX); a.sta_zx(EX)
    a.cmp_i(58); a.bcs("ue_hi"); a.lda_i(1); a.sta_zx(EDX); a.jmp("ue_nx")
    a.label("ue_hi"); a.cmp_i(182); a.bcc("ue_nx"); a.lda_i(0xFF); a.sta_zx(EDX)
    a.label("ue_nx"); a.inx(); a.cpx_i(3); a.bne("ue_lp")

    # 5200 GTIA Hardware Collision ($C008 M0PL!)
    a.lda_z(M_ACT); a.beq("no_hit")
    a.lda_a(0xC008); a.and_i(0x0E); a.beq("no_hit")
    a.lsr_a(); a.ldx_i(0)
    a.label("fh"); a.lsr_a(); a.bcs("fh_g"); a.inx(); a.cpx_i(2); a.bne("fh")
    a.label("fh_g")
    a.lda_i(26); a.sta_zx(EY)
    a.lda_a(0xE80A); a.and_i(127); a.clc(); a.adc_i(58); a.sta_zx(EX)
    a.lda_i(0); a.sta_z(M_ACT); a.sta_a(0xC004)
    a.lda_i(14); a.sta_z(SFX2_T)
    a.clc(); a.lda_z(SCORE_L); a.adc_i(0x10); a.sta_z(SCORE_L)
    a.cmp_i(0xA0); a.bcc("no_hit"); a.sec(); a.sbc_i(0xA0); a.sta_z(SCORE_L); a.inc_z(SCORE_H)

    a.label("no_hit")
    a.sta_a(0xC01E) # 5200 HITCLR!
    a.jsr("draw_pmg")
    a.jsr("upd_pokey")
    a.jmp("main_loop")

    a.label("draw_pmg")
    a.lda_i(0); a.ldx_i(20)
    a.label("dp_cl")
    a.sta_ax(PMG + 0x180); a.sta_ax(PMG + 0x200); a.sta_ax(PMG + 0x280)
    a.sta_ax(PMG + 0x300); a.sta_ax(PMG + 0x380)
    a.inx(); a.cpx_i(110); a.bne("dp_cl")
    a.lda_z(PX); a.sta_a(0xC000)
    a.ldx_i(96); a.ldy_i(0)
    a.label("dp_0"); a.lda_ay("spr_can"); a.sta_ax(PMG + 0x200); a.inx(); a.iny(); a.cpy_i(6); a.bne("dp_0")
    a.lda_z(M_ACT); a.beq("dp_e")
    a.lda_z(MX); a.sta_a(0xC004); a.ldx_z(MY); a.lda_i(0x03); a.sta_ax(PMG + 0x180); a.sta_ax(PMG + 0x181)
    a.label("dp_e")
    a.lda_z(EX); a.sta_a(0xC001); a.ldx_z(EY); a.ldy_i(0)
    a.label("dp_1"); a.lda_ay("spr_inv"); a.sta_ax(PMG + 0x280); a.inx(); a.iny(); a.cpy_i(6); a.bne("dp_1")
    a.lda_z(EX + 1); a.sta_a(0xC002); a.ldx_z(EY + 1); a.ldy_i(0)
    a.label("dp_2"); a.lda_ay("spr_inv"); a.sta_ax(PMG + 0x300); a.inx(); a.iny(); a.cpy_i(6); a.bne("dp_2")
    a.lda_z(EX + 2); a.sta_a(0xC003); a.ldx_z(EY + 2); a.ldy_i(0)
    a.label("dp_3"); a.lda_ay("spr_inv"); a.sta_ax(PMG + 0x380); a.inx(); a.iny(); a.cpy_i(6); a.bne("dp_3")
    a.lda_z(SCORE_H); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 15)
    a.lda_z(SCORE_H); a.and_i(15); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 16)
    a.lda_z(SCORE_L); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 17)
    a.lda_z(SCORE_L); a.and_i(15); a.clc(); a.adc_i(16); a.sta_a(HUD_RAM + 18)
    a.rts()

    a.label("upd_pokey")
    # Classic 4-note Space Invaders march on 5200 POKEY ($E800)!
    a.inc_z(MARCH_T)
    a.lda_z(MARCH_T); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.and_i(3); a.tax()
    a.lda_ax("tab_march"); a.sta_a(0xE800)
    a.lda_z(MARCH_T); a.and_i(15); a.cmp_i(8); a.bcs("up_m0")
    a.lda_i(0xA6); a.sta_a(0xE801); a.jmp("up_c1")
    a.label("up_m0"); a.lda_i(0); a.sta_a(0xE801)
    a.label("up_c1")
    a.lda_z(SFX1_T); a.beq("up_m1")
    a.dec_z(SFX1_T); a.lda_z(SFX1_F); a.sta_a(0xE802); a.clc(); a.adc_i(5); a.sta_z(SFX1_F)
    a.lda_i(0xAA); a.sta_a(0xE803); a.jmp("up_c2")
    a.label("up_m1"); a.lda_i(0); a.sta_a(0xE803)
    a.label("up_c2")
    a.lda_z(SFX2_T); a.beq("up_m2")
    a.dec_z(SFX2_T); a.lda_i(90); a.sta_a(0xE804); a.lda_i(0x8B); a.sta_a(0xE805); a.rts()
    a.label("up_m2"); a.lda_i(0); a.sta_a(0xE805)
    a.rts()

    a.label("tab_march"); a.db(210, 195, 180, 165)
    a.label("spr_can");   a.db(0x18, 0x18, 0x3C, 0x7E, 0xFF, 0xFF)
    a.label("spr_inv");   a.db(0x24, 0x7E, 0xDB, 0xFF, 0x66, 0xA5)
    a.label("hud_init")
    for b in ascii_to_sc("ATARI 5200  SC:0000 "): a.db(b)
    for b in ascii_to_sc("GALACTIC INVADERS   "): a.db(b | 0x80)

    # Authentic Atari 5200 Cartridge Header at $BFE8-$BFFF
    a.pad_to(0xBFE8, 0xFF)
    for b in ascii_to_sc("GALACTIC INVADERS   "): a.db(b)
    a.db(0x38, 0x33)  # Year '83'
    a.dw("cart_start") # $BFFE-$BFFF: Atari 5200 Boot Vector!
    return a.link(16384)


# =========================================================================
# 8. XE130DEM.XEX (Atari 130XE / 64K .XEX Executable!)
#    Probes $6000 High RAM + PORTB ($D301); renders Mode 6 + Mode D 4-color
#    wave directly from High RAM ($6000-$7FFF) on 64K hosts, or $1000 on 16K!
# =========================================================================
def build_xe130dem():
    a = Asm6502(0x2000)

    RTCLOK  = 0x14
    HAS_64K = 0x20
    DL_LO   = 0x21; DL_HI = 0x22
    HUD_LO  = 0x23; HUD_HI = 0x24
    PF_LO   = 0x25; PF_HI = 0x26
    TMP0    = 0x27; TMP1 = 0x28
    SHIP_X  = 0x29; SHIP_DX = 0x2A; PHASE = 0x2B

    PMG     = 0x3800

    a.label("start")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()

    # Probe 64K High RAM at $6000!
    a.lda_i(0x5A); a.sta_a(0x6000)
    a.lda_a(0x6000); a.cmp_i(0x5A); a.bne("mode_16k")
    a.lda_i(0xA5); a.sta_a(0x6000)
    a.lda_a(0x6000); a.cmp_i(0xA5); a.bne("mode_16k")
    # 64K RAM verified! Place Display List ($6400), HUD ($6500), Playfield ($6800) in High RAM!
    a.lda_i(1); a.sta_z(HAS_64K)
    a.lda_i(0x00); a.sta_z(DL_LO);  a.lda_i(0x64); a.sta_z(DL_HI)
    a.lda_i(0x00); a.sta_z(HUD_LO); a.lda_i(0x65); a.sta_z(HUD_HI)
    a.lda_i(0x00); a.sta_z(PF_LO);  a.lda_i(0x68); a.sta_z(PF_HI)
    a.jmp("build_dl")

    a.label("mode_16k")
    a.lda_i(0); a.sta_z(HAS_64K)
    a.lda_i(0x00); a.sta_z(DL_LO);  a.lda_i(0x04); a.sta_z(DL_HI)
    a.lda_i(0x00); a.sta_z(HUD_LO); a.lda_i(0x05); a.sta_z(HUD_HI)
    a.lda_i(0x00); a.sta_z(PF_LO);  a.lda_i(0x10); a.sta_z(PF_HI)

    # Build Display List at (DL_LO/DL_HI): 3x $70 + 2x Mode 6 + 88x Mode D + JVB
    a.label("build_dl")
    a.ldy_i(0)
    a.lda_i(0x70); a.sta_iy(DL_LO); a.iny(); a.sta_iy(DL_LO); a.iny(); a.sta_iy(DL_LO); a.iny()
    a.lda_i(0x46); a.sta_iy(DL_LO); a.iny()
    a.lda_z(HUD_LO); a.sta_iy(DL_LO); a.iny()
    a.lda_z(HUD_HI); a.sta_iy(DL_LO); a.iny()
    a.lda_i(0x06); a.sta_iy(DL_LO); a.iny()
    a.lda_i(0x4D); a.sta_iy(DL_LO); a.iny()
    a.lda_z(PF_LO); a.sta_iy(DL_LO); a.iny()
    a.lda_z(PF_HI); a.sta_iy(DL_LO); a.iny()
    a.lda_i(0x0D)
    a.label("dl_lp"); a.sta_iy(DL_LO); a.iny(); a.cpy_i(97); a.bne("dl_lp")
    a.lda_i(0x41); a.sta_iy(DL_LO); a.iny()
    a.lda_z(DL_LO); a.sta_iy(DL_LO); a.iny()
    a.lda_z(DL_HI); a.sta_iy(DL_LO)

    # Copy appropriate HUD banner (64K 130XE vs 16K 800XL)
    a.ldy_i(0)
    a.lda_z(HAS_64K); a.beq("hu_16")
    a.label("hu_64"); a.lda_ay("hud_64k"); a.sta_iy(HUD_LO); a.iny(); a.cpy_i(40); a.bne("hu_64"); a.jmp("fill_pf")
    a.label("hu_16"); a.lda_ay("hud_16k"); a.sta_iy(HUD_LO); a.iny(); a.cpy_i(40); a.bne("hu_16")

    # Fill 88x40 Mode D 4-color diagonal raster waves at (PF_LO/PF_HI)!
    a.label("fill_pf")
    a.lda_z(PF_LO); a.sta_z(TMP0); a.lda_z(PF_HI); a.sta_z(TMP1)
    a.lda_i(0); a.sta_z(PHASE)
    a.label("fp_r")
    a.ldy_i(0)
    a.label("fp_c")
    a.tya(); a.clc(); a.adc_z(PHASE); a.lsr_a(); a.lsr_a(); a.and_i(3)
    a.tax(); a.lda_ax("tab_pat"); a.sta_iy(TMP0)
    a.iny(); a.cpy_i(40); a.bne("fp_c")
    a.clc(); a.lda_z(TMP0); a.adc_i(40); a.sta_z(TMP0)
    a.bcc("fp_nc"); a.inc_z(TMP1)
    a.label("fp_nc")
    a.inc_z(PHASE); a.lda_z(PHASE); a.cmp_i(88); a.bne("fp_r")

    # Setup PMG sprite
    a.lda_i(0); a.tax()
    a.label("cp_p"); a.sta_ax(PMG + 0x200); a.inx(); a.cpx_i(128); a.bne("cp_p")
    a.ldx_i(0)
    a.label("sp_p"); a.lda_ax("spr_xe"); a.sta_ax(PMG + 0x200 + 54); a.inx(); a.cpx_i(8); a.bne("sp_p")

    a.lda_i(0x38); a.sta_a(0xD407)
    a.lda_i(0x03); a.sta_a(0xD01D)
    a.lda_i(0x03); a.sta_a(0xD008) # 4x wide XE Fuji/Ship!
    a.lda_i(0x0E); a.sta_a(0x02C0)
    a.lda_i(0x2C); a.sta_a(0x02C4)
    a.lda_i(0x86); a.sta_a(0x02C5)
    a.lda_i(0xC8); a.sta_a(0x02C6)
    a.lda_i(0x48); a.sta_a(0x02C7)
    a.lda_i(0x90); a.sta_a(0x02C8)
    a.lda_z(DL_LO); a.sta_a(0x0230)
    a.lda_z(DL_HI); a.sta_a(0x0231)
    a.lda_i(0x2E); a.sta_a(0x022F)
    a.lda_i(0x40); a.sta_a(0xD40E)
    a.cli()

    a.lda_i(80); a.sta_z(SHIP_X); a.lda_i(2); a.sta_z(SHIP_DX); a.lda_i(0); a.sta_z(PHASE)

    a.label("main_loop")
    a.lda_z(RTCLOK)
    a.label("w_vbi"); a.cmp_z(RTCLOK); a.beq("w_vbi")

    # Cycle GTIA playfield colors smoothly + bounce PMG emblem + POKEY synth chord!
    a.inc_z(PHASE)
    a.lda_z(PHASE); a.lsr_a(); a.lsr_a(); a.and_i(0xF0); a.ora_i(0x06); a.sta_a(0x02C5)
    a.clc(); a.adc_i(0x40); a.sta_a(0x02C6)
    a.clc(); a.lda_z(SHIP_X); a.adc_z(SHIP_DX); a.sta_z(SHIP_X); a.sta_a(0xD000)
    a.cmp_i(56); a.bcs("ck_hi"); a.lda_i(2); a.sta_z(SHIP_DX); a.jmp("do_snd")
    a.label("ck_hi"); a.cmp_i(172); a.bcc("do_snd"); a.lda_i(0xFE); a.sta_z(SHIP_DX)

    a.label("do_snd")
    a.lda_z(PHASE); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.and_i(3); a.tax()
    a.lda_ax("tab_arp"); a.sta_a(0xD200); a.lda_i(0xA5); a.sta_a(0xD201)
    a.jmp("main_loop")

    a.label("tab_pat"); a.db(0x00, 0x55, 0xAA, 0xFF)
    a.label("tab_arp"); a.db(121, 96, 81, 60)
    a.label("spr_xe");  a.db(0x18, 0x3C, 0x5A, 0xDB, 0xFF, 0xDB, 0x5A, 0x18)
    a.label("hud_64k")
    for b in ascii_to_sc("ATARI 130XE  64K OK "): a.db(b)
    for b in ascii_to_sc("HIGH RAM DMA $6800! "): a.db(b | 0x80)
    a.label("hud_16k")
    for b in ascii_to_sc("ATARI 800XL  16K OK "): a.db(b)
    for b in ascii_to_sc("BASE RAM DMA $1000! "): a.db(b | 0x80)

    code = a.link()
    # Build standard Atari .XEX ($FFFF header + segment + RUNAD $02E0)
    end_addr = 0x2000 + len(code) - 1
    xex = bytearray()
    xex += struct.pack("<HHH", 0xFFFF, 0x2000, end_addr) + code
    xex += struct.pack("<HHH", 0x02E0, 0x02E1, 0x2000) # RUNAD = $2000
    return bytes(xex)


def fmt_c(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in data[i:i+16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    root = pathlib.Path(__file__).resolve().parent.parent
    f4, f8 = build_atari_fonts()
    os_rom = build_a800_os()
    bios5200 = build_a5200_bios(f8)
    star = build_starraid()
    tank = build_tankxl()
    xegs = build_xegswars()
    inv52 = build_a5200inv()
    xe130 = build_xe130dem()

    hdr = (
        "/* Auto-generated by tools/gen_u800xl_assets.py — do not edit. */\n"
        "#pragma once\n"
        "#ifdef __AVR__\n"
        "#include <avr/pgmspace.h>\n"
        "#else\n"
        "#ifndef PROGMEM\n"
        "#define PROGMEM\n"
        "#endif\n"
        "#endif\n"
        "#include <stdint.h>\n\n"
        + fmt_c("a800_font4", f4) + "\n\n"
        + fmt_c("a800_font8", f8[:512]) + "\n\n"
        + fmt_c("a800_os_rom", os_rom) + "\n\n"
        + fmt_c("a5200_bios_rom", bios5200) + "\n"
    )
    (root / "a800_os_gen.h").write_text(hdr)
    (root / "default" / "STARRAID.A8").write_bytes(star)
    (root / "default" / "TANKXL.A8").write_bytes(tank)
    (root / "default" / "XEGSWARS.CAR").write_bytes(xegs)
    (root / "default" / "A5200INV.A52").write_bytes(inv52)
    (root / "default" / "XE130DEM.XEX").write_bytes(xe130)
    print(f"Generated a800_os_gen.h (f4={len(f4)}B, f8=512B, os={len(os_rom)}B, 5200={len(bios5200)}B), "
          f"STARRAID.A8 ({len(star)}B), TANKXL.A8 ({len(tank)}B), "
          f"XEGSWARS.CAR ({len(xegs)}B), A5200INV.A52 ({len(inv52)}B), XE130DEM.XEX ({len(xe130)}B)")


if __name__ == "__main__":
    main()
