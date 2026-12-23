#!/usr/bin/env python3
"""
Clean-room 6502 macro assembler & asset generator for UApple2 (Apple II / II+):
  1. apple2_os_gen.h  - 4x8 Apple II 64-glyph font (512 B, indexed by Apple II 6-bit screen code)
                      + 4 KiB Clean-Room Open Apple II Monitor & Mini-Applesoft ROM ($F000-$FFFF):
                        * Real Apple II Monitor entry points:
                          PLOT $F800, CLRSC $F832, SETCOL $F864, PREAD $FB1E, BELL $FBDD,
                          HOME $FC58, WAIT $FCA8, RDKEY $FD0C, KEYIN $FD1B, CROUT $FD8E,
                          PRBYTE $FDDA, COUT $FDED, MONZ $FF69
                        * Interactive `]` Mini-Applesoft prompt: HELP, HOME, PRINT, GR, HGR,
                          TEXT, BEEP, DEMO (Lo-Res 16-color + Hi-Res 6-color + speaker demo!)
  2. default/A2BREAK.A2 - 1P Apple II Lo-Res 16-Color Brick Breaker (Woz Breakout homage,
                          Mixed Mode 40x40 + 4-line score HUD + $C030 speaker SFX + Paddle/D-Pad)
  3. default/A2STAR.A2  - 1P/2P Apple II Hi-Res 6-Color NTSC Space Duel ($2000 Hi-Res Mixed Mode
                          + $C030 laser/hit SFX + auto-AI or 2P UzeNet lockstep netplay!)

.A2 binary container format (simple 4-byte header, compatible with UApple2 loader):
  [load_addr:u16le][exec_addr:u16le][raw 6502 bytes...]
"""
import pathlib
import struct


# =========================================================================
# Clean Two-Pass 6502 Assembler
# =========================================================================
class Asm6502:
    def __init__(self, org=0x0800):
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

    def pad_to(self, addr, fill=0xEA):
        assert addr >= self.pc, f"pad_to 0x{addr:04X} < PC 0x{self.pc:04X}"
        self.buf.extend(bytes([fill]) * (addr - self.pc))

    def db(self, *vals):
        for v in vals:
            self.buf.append(v & 0xFF)

    def a2str(self, s, high_bit=True, term=0):
        for ch in s:
            v = ord(ch) & 0x7F
            if high_bit:
                v |= 0x80
            self.buf.append(v)
        if term is not None:
            self.buf.append(term & 0xFF)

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

    # ALU
    def adc_i(self, v): self._op(0x69, v, "imm")
    def adc_z(self, a): self._op(0x65, a, "zp")
    def adc_a(self, a): self._op(0x6D, a, "abs")
    def adc_ax(self, a): self._op(0x7D, a, "abs")
    def sbc_i(self, v): self._op(0xE9, v, "imm")
    def sbc_z(self, a): self._op(0xE5, a, "zp")
    def sbc_a(self, a): self._op(0xED, a, "abs")
    def and_i(self, v): self._op(0x29, v, "imm")
    def and_z(self, a): self._op(0x25, a, "zp")
    def ora_i(self, v): self._op(0x09, v, "imm")
    def ora_z(self, a): self._op(0x05, a, "zp")
    def ora_iy(self, a): self._op(0x11, a, "zp")
    def eor_i(self, v): self._op(0x49, v, "imm")
    def eor_z(self, a): self._op(0x45, a, "zp")
    def cmp_i(self, v): self._op(0xC9, v, "imm")
    def cmp_z(self, a): self._op(0xC5, a, "zp")
    def cmp_a(self, a): self._op(0xCD, a, "abs")
    def cpx_i(self, v): self._op(0xE0, v, "imm")
    def cpx_z(self, a): self._op(0xE4, a, "zp")
    def cpy_i(self, v): self._op(0xC0, v, "imm")
    def cpy_z(self, a): self._op(0xC4, a, "zp")
    def bit_a(self, a): self._op(0x2C, a, "abs")
    def inc_z(self, a): self._op(0xE6, a, "zp")
    def inc_a(self, a): self._op(0xEE, a, "abs")
    def dec_z(self, a): self._op(0xC6, a, "zp")
    def dec_a(self, a): self._op(0xCE, a, "abs")
    def asl_z(self, a): self._op(0x06, a, "zp")
    def lsr_z(self, a): self._op(0x46, a, "zp")
    def rol_z(self, a): self._op(0x26, a, "zp")
    def ror_z(self, a): self._op(0x66, a, "zp")

    # Control
    def jmp(self, a): self._op(0x4C, a, "abs")
    def jsr(self, a): self._op(0x20, a, "abs")
    def bpl(self, l): self._op(0x10, l, "rel")
    def bmi(self, l): self._op(0x30, l, "rel")
    def bvc(self, l): self._op(0x50, l, "rel")
    def bvs(self, l): self._op(0x70, l, "rel")
    def bcc(self, l): self._op(0x90, l, "rel")
    def bcs(self, l): self._op(0xB0, l, "rel")
    def bne(self, l): self._op(0xD0, l, "rel")
    def beq(self, l): self._op(0xF0, l, "rel")

    def link(self):
        out = bytearray(self.buf)
        for off, kind, target in self.fixups:
            assert target in self.labels, f"Undefined label {target}"
            addr = self.labels[target]
            if kind == "abs":
                out[off] = addr & 0xFF
                out[off + 1] = (addr >> 8) & 0xFF
            elif kind == "lo":
                out[off] = addr & 0xFF
            elif kind == "hi":
                out[off] = (addr >> 8) & 0xFF
            elif kind == "rel":
                pc_next = self.org + off + 1
                diff = addr - pc_next
                assert -128 <= diff <= 127, f"Branch out of range to {target}: {diff}"
                out[off] = diff & 0xFF
        return bytes(out)


# =========================================================================
# 1. Crisp 4x8 Apple II 64-Glyph Font (indexed by Apple II 6-bit screen code)
#    0x00..0x1F = '@', 'A'..'Z', '[', '\\', ']', '^', '_'
#    0x20..0x3F = ' ', '!', '"', '#', ..., '0'..'9', ':', ';', '<', '=', '>', '?'
# =========================================================================
FONT4X8_ASCII = {
    ' ': [0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00],
    '!': [0x40, 0x40, 0x40, 0x40, 0x40, 0x00, 0x40, 0x00],
    '"': [0xA0, 0xA0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00],
    '#': [0xA0, 0xE0, 0xA0, 0xE0, 0xA0, 0x00, 0x00, 0x00],
    '$': [0x40, 0xE0, 0x80, 0xE0, 0x20, 0xE0, 0x40, 0x00],
    '%': [0xA0, 0x20, 0x40, 0x40, 0x80, 0xA0, 0x00, 0x00],
    '&': [0x40, 0xA0, 0x40, 0xA0, 0xA0, 0x60, 0x00, 0x00],
    "'": [0x40, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00],
    '(': [0x20, 0x40, 0x40, 0x40, 0x40, 0x20, 0x00, 0x00],
    ')': [0x80, 0x40, 0x40, 0x40, 0x40, 0x80, 0x00, 0x00],
    '*': [0x00, 0xA0, 0x40, 0xE0, 0x40, 0xA0, 0x00, 0x00],
    '+': [0x00, 0x40, 0x40, 0xE0, 0x40, 0x40, 0x00, 0x00],
    ',': [0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x80, 0x00],
    '-': [0x00, 0x00, 0x00, 0xE0, 0x00, 0x00, 0x00, 0x00],
    '.': [0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00],
    '/': [0x20, 0x20, 0x40, 0x40, 0x80, 0x80, 0x00, 0x00],
    '0': [0xE0, 0xA0, 0xA0, 0xA0, 0xA0, 0xE0, 0x00, 0x00],
    '1': [0x40, 0xC0, 0x40, 0x40, 0x40, 0xE0, 0x00, 0x00],
    '2': [0xE0, 0x20, 0xE0, 0x80, 0x80, 0xE0, 0x00, 0x00],
    '3': [0xE0, 0x20, 0x60, 0x20, 0x20, 0xE0, 0x00, 0x00],
    '4': [0xA0, 0xA0, 0xE0, 0x20, 0x20, 0x20, 0x00, 0x00],
    '5': [0xE0, 0x80, 0xE0, 0x20, 0x20, 0xE0, 0x00, 0x00],
    '6': [0xE0, 0x80, 0xE0, 0xA0, 0xA0, 0xE0, 0x00, 0x00],
    '7': [0xE0, 0x20, 0x20, 0x40, 0x40, 0x40, 0x00, 0x00],
    '8': [0xE0, 0xA0, 0xE0, 0xA0, 0xA0, 0xE0, 0x00, 0x00],
    '9': [0xE0, 0xA0, 0xE0, 0x20, 0x20, 0xE0, 0x00, 0x00],
    ':': [0x00, 0x40, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00],
    ';': [0x00, 0x40, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00],
    '<': [0x20, 0x40, 0x80, 0x40, 0x20, 0x00, 0x00, 0x00],
    '=': [0x00, 0x00, 0xE0, 0x00, 0xE0, 0x00, 0x00, 0x00],
    '>': [0x80, 0x40, 0x20, 0x40, 0x80, 0x00, 0x00, 0x00],
    '?': [0xE0, 0x20, 0x60, 0x40, 0x00, 0x40, 0x00, 0x00],
    '@': [0xE0, 0xA0, 0xE0, 0x80, 0x80, 0xE0, 0x00, 0x00],
    'A': [0x40, 0xA0, 0xA0, 0xE0, 0xA0, 0xA0, 0x00, 0x00],
    'B': [0xC0, 0xA0, 0xC0, 0xA0, 0xA0, 0xC0, 0x00, 0x00],
    'C': [0x60, 0x80, 0x80, 0x80, 0x80, 0x60, 0x00, 0x00],
    'D': [0xC0, 0xA0, 0xA0, 0xA0, 0xA0, 0xC0, 0x00, 0x00],
    'E': [0xE0, 0x80, 0xC0, 0x80, 0x80, 0xE0, 0x00, 0x00],
    'F': [0xE0, 0x80, 0xC0, 0x80, 0x80, 0x80, 0x00, 0x00],
    'G': [0x60, 0x80, 0xA0, 0xA0, 0xA0, 0x60, 0x00, 0x00],
    'H': [0xA0, 0xA0, 0xE0, 0xA0, 0xA0, 0xA0, 0x00, 0x00],
    'I': [0xE0, 0x40, 0x40, 0x40, 0x40, 0xE0, 0x00, 0x00],
    'J': [0x20, 0x20, 0x20, 0x20, 0xA0, 0x40, 0x00, 0x00],
    'K': [0xA0, 0xA0, 0xC0, 0xA0, 0xA0, 0xA0, 0x00, 0x00],
    'L': [0x80, 0x80, 0x80, 0x80, 0x80, 0xE0, 0x00, 0x00],
    'M': [0xA0, 0xE0, 0xE0, 0xA0, 0xA0, 0xA0, 0x00, 0x00],
    'N': [0xA0, 0xE0, 0xE0, 0xE0, 0xA0, 0xA0, 0x00, 0x00],
    'O': [0x40, 0xA0, 0xA0, 0xA0, 0xA0, 0x40, 0x00, 0x00],
    'P': [0xC0, 0xA0, 0xC0, 0x80, 0x80, 0x80, 0x00, 0x00],
    'Q': [0x40, 0xA0, 0xA0, 0xA0, 0xE0, 0x60, 0x00, 0x00],
    'R': [0xC0, 0xA0, 0xC0, 0xA0, 0xA0, 0xA0, 0x00, 0x00],
    'S': [0x60, 0x80, 0x40, 0x20, 0x20, 0xC0, 0x00, 0x00],
    'T': [0xE0, 0x40, 0x40, 0x40, 0x40, 0x40, 0x00, 0x00],
    'U': [0xA0, 0xA0, 0xA0, 0xA0, 0xA0, 0xE0, 0x00, 0x00],
    'V': [0xA0, 0xA0, 0xA0, 0xA0, 0x40, 0x40, 0x00, 0x00],
    'W': [0xA0, 0xA0, 0xA0, 0xE0, 0xE0, 0xA0, 0x00, 0x00],
    'X': [0xA0, 0xA0, 0x40, 0xA0, 0xA0, 0xA0, 0x00, 0x00],
    'Y': [0xA0, 0xA0, 0x40, 0x40, 0x40, 0x40, 0x00, 0x00],
    'Z': [0xE0, 0x20, 0x40, 0x80, 0x80, 0xE0, 0x00, 0x00],
    '[': [0xC0, 0x80, 0x80, 0x80, 0x80, 0xC0, 0x00, 0x00],
    '\\': [0x80, 0x80, 0x40, 0x40, 0x20, 0x20, 0x00, 0x00],
    ']': [0x60, 0x20, 0x20, 0x20, 0x20, 0x60, 0x00, 0x00],
    '^': [0x40, 0xA0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00],
    '_': [0x00, 0x00, 0x00, 0x00, 0x00, 0xE0, 0x00, 0x00],
}


def build_apple2_font():
    out = bytearray()
    for code in range(64):
        ch = chr(0x40 + code) if code < 32 else chr(code)
        out.extend(FONT4X8_ASCII.get(ch, [0] * 8))
    assert len(out) == 512
    return bytes(out)


def text_row_addr(r):
    return 0x0400 + ((r & 7) << 7) + ((r >> 3) * 40)


# =========================================================================
# 2. 4 KiB Clean-Room Open Apple II Monitor + Mini-Applesoft ROM ($F000-$FFFF)
# =========================================================================
def build_apple2_os_rom():
    a = Asm6502(0xF000)

    # Zero-page Apple II Monitor standard locations
    CH = 0x24     # Cursor column 0..39
    CV = 0x25     # Cursor row 0..23
    BASL = 0x28   # Text row pointer low
    BASH = 0x29   # Text row pointer high
    COLOR = 0x30  # Lo-Res color (nibble duplicated: lo|(lo<<4))
    INVFLG = 0x32 # 0xFF=normal, 0x3F=inverse
    PTRL = 0x3C
    PTRH = 0x3D
    TMP0 = 0x3E
    TMP1 = 0x3F
    INBUF = 0x0200

    # ---- $F000: Entry / Mini-Applesoft Interpreter ----
    a.label("RESET")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()
    a.lda_a(0xC051)  # TEXT mode
    a.lda_a(0xC052)  # FULL screen
    a.lda_a(0xC054)  # PAGE 1
    a.lda_a(0xC056)  # LORES default
    a.lda_i(0xFF); a.sta_z(INVFLG)
    a.lda_i(0x00); a.sta_z(COLOR)
    a.jsr("HOME")
    a.jsr("BELL")

    # Print Apple II banner
    a.lda_i(('lo', 'STR_BANNER')); a.sta_z(PTRL)
    a.lda_i(('hi', 'STR_BANNER')); a.sta_z(PTRH)
    a.jsr("PRSTR")

    # Main `]` Mini-Applesoft REPL
    a.label("REPL")
    a.lda_i(0xDD); a.jsr("COUT")  # ']'
    a.jsr("GETLN")
    a.cpx_i(0)
    a.beq("REPL")

    # Skip leading spaces
    a.ldy_i(0)
    a.label("SKIP_SP")
    a.lda_ay(INBUF)
    a.cmp_i(0xA0)
    a.bne("CHK_CMD")
    a.iny()
    a.cpy_z(TMP0)
    a.bcc("SKIP_SP")
    a.jmp("REPL")

    a.label("CHK_CMD")
    # Dispatch commands by first 2 chars
    a.lda_ay(INBUF)
    a.cmp_i(0xC8)  # 'H' -> HOME / HELP / HGR
    a.bne("NOT_H")
    a.lda_ay(INBUF + 1)
    a.cmp_i(0xCF)  # 'O' -> HOME
    a.bne("CHK_HE")
    a.jsr("HOME")
    a.jmp("REPL")
    a.label("CHK_HE")
    a.cmp_i(0xC5)  # 'E' -> HELP
    a.bne("CHK_HG")
    a.lda_i(('lo', 'STR_HELP')); a.sta_z(PTRL)
    a.lda_i(('hi', 'STR_HELP')); a.sta_z(PTRH)
    a.jsr("PRSTR")
    a.jmp("REPL")
    a.label("CHK_HG")
    a.cmp_i(0xC7)  # 'G' -> HGR
    a.bne("CMD_ERR")
    a.jsr("DO_HGR")
    a.jmp("REPL")

    a.label("NOT_H")
    a.cmp_i(0xC7)  # 'G' -> GR
    a.bne("NOT_G")
    a.lda_a(0xC050); a.lda_a(0xC053); a.lda_a(0xC056)
    a.jsr("CLRSC")
    a.lda_i(20); a.sta_z(CV); a.lda_i(0); a.sta_z(CH); a.jsr("VTAB")
    a.jmp("REPL")

    a.label("NOT_G")
    a.cmp_i(0xD4)  # 'T' -> TEXT
    a.bne("NOT_T")
    a.lda_a(0xC051); a.lda_a(0xC052)
    a.jsr("HOME")
    a.jmp("REPL")

    a.label("NOT_T")
    a.cmp_i(0xC2)  # 'B' -> BEEP
    a.bne("NOT_B")
    a.jsr("BELL")
    a.jmp("REPL")

    a.label("NOT_B")
    a.cmp_i(0xC4)  # 'D' -> DEMO
    a.bne("NOT_D")
    a.jsr("DO_DEMO")
    a.jmp("REPL")

    a.label("NOT_D")
    a.cmp_i(0xD0)  # 'P' -> PRINT <text>
    a.bne("CMD_ERR")
    # Advance past "PRINT" and optional space/quote
    a.label("PR_SKIP")
    a.lda_ay(INBUF)
    a.cmp_i(0x8D); a.beq("PR_END")
    a.cmp_i(0xA0); a.beq("PR_SP")
    a.cmp_i(0xA2); a.beq("PR_Q")
    a.iny(); a.bne("PR_SKIP")
    a.label("PR_SP")
    a.iny()
    a.lda_ay(INBUF)
    a.cmp_i(0xA2); a.bne("PR_LOOP")
    a.label("PR_Q")
    a.iny()
    a.label("PR_LOOP")
    a.lda_ay(INBUF)
    a.cmp_i(0x8D); a.beq("PR_END")
    a.cmp_i(0xA2); a.beq("PR_END")
    a.jsr("COUT")
    a.iny()
    a.bne("PR_LOOP")
    a.label("PR_END")
    a.jsr("CROUT")
    a.jmp("REPL")

    a.label("CMD_ERR")
    a.lda_i(('lo', 'STR_ERR')); a.sta_z(PTRL)
    a.lda_i(('hi', 'STR_ERR')); a.sta_z(PTRH)
    a.jsr("PRSTR")
    a.jmp("REPL")

    # ---- DO_HGR: Clear $2000-$3FFF & enable Hi-Res Mixed Mode ----
    a.label("DO_HGR")
    a.lda_i(0x00); a.sta_z(PTRL)
    a.lda_i(0x20); a.sta_z(PTRH)
    a.ldx_i(0x20)
    a.label("HGR_P")
    a.ldy_i(0)
    a.lda_i(0)
    a.label("HGR_B")
    a.sta_iy(PTRL); a.iny(); a.bne("HGR_B")
    a.inc_z(PTRH); a.dex(); a.bne("HGR_P")
    a.lda_a(0xC050); a.lda_a(0xC053); a.lda_a(0xC054); a.lda_a(0xC057)
    a.lda_i(20); a.sta_z(CV); a.lda_i(0); a.sta_z(CH); a.jsr("VTAB")
    a.rts()

    # ---- DO_DEMO: Show 16-Color Lo-Res Rainbow + 6-Color Hi-Res Bars + Apple II Fanfare ----
    a.label("DO_DEMO")
    a.lda_a(0xC050); a.lda_a(0xC053); a.lda_a(0xC056)
    a.jsr("CLRSC")
    # Draw all 16 authentic Apple II Lo-Res colors as vertical bars (x=0..31, y=0..39)
    a.lda_i(0); a.sta_z(TMP0)
    a.label("DM_COL")
    a.lda_z(TMP0); a.lsr_a(); a.and_i(0x0F)
    a.jsr("SETCOL")
    a.lda_i(0); a.sta_z(TMP1)
    a.label("DM_ROW")
    a.ldy_z(TMP0)
    a.lda_z(TMP1)
    a.jsr("PLOT")
    a.inc_z(TMP1); a.lda_z(TMP1); a.cmp_i(40); a.bne("DM_ROW")
    a.inc_z(TMP0); a.lda_z(TMP0); a.cmp_i(32); a.bne("DM_COL")
    # Play 3-note Apple II speaker arpeggio
    a.ldx_i(60); a.jsr("TONE")
    a.ldx_i(48); a.jsr("TONE")
    a.ldx_i(36); a.jsr("TONE")
    a.lda_i(20); a.sta_z(CV); a.lda_i(0); a.sta_z(CH); a.jsr("VTAB")
    a.lda_i(('lo', 'STR_DEMO')); a.sta_z(PTRL)
    a.lda_i(('hi', 'STR_DEMO')); a.sta_z(PTRH)
    a.jsr("PRSTR")
    a.jsr("RDKEY")
    # Now show Hi-Res 6-color NTSC bands!
    a.jsr("DO_HGR")
    # Fill Hi-Res bands with Green($2A/$55), Violet($55/$2A), Orange($AA/$D5), Blue($D5/$AA), White($7F)
    a.lda_i(0x20); a.sta_z(PTRH); a.lda_i(0x00); a.sta_z(PTRL)
    a.ldx_i(0)
    a.label("HR_BAND")
    a.lda_ax("HR_PAT_E"); a.sta_z(TMP0)
    a.lda_ax("HR_PAT_O"); a.sta_z(TMP1)
    a.ldy_i(0)
    a.label("HR_FILL")
    a.lda_z(TMP0); a.sta_iy(PTRL); a.iny()
    a.lda_z(TMP1); a.sta_iy(PTRL); a.iny()
    a.cpy_i(40); a.bne("HR_FILL")
    a.clc(); a.lda_z(PTRL); a.adc_i(0x80); a.sta_z(PTRL)
    a.bcc("HR_NC"); a.inc_z(PTRH)
    a.label("HR_NC")
    a.inx(); a.cpx_i(32); a.bne("HR_BAND")
    a.ldx_i(40); a.jsr("TONE")
    a.jsr("RDKEY")
    a.lda_a(0xC051); a.lda_a(0xC052)
    a.jsr("HOME")
    a.rts()

    a.label("HR_PAT_E")
    for p in ([0x2A]*6 + [0x55]*6 + [0xAA]*6 + [0xD5]*6 + [0x7F]*8):
        a.db(p)
    a.label("HR_PAT_O")
    for p in ([0x55]*6 + [0x2A]*6 + [0xD5]*6 + [0xAA]*6 + [0x7F]*8):
        a.db(p)

    # Simple speaker tone: X = pitch period
    a.label("TONE")
    a.ldy_i(70)
    a.label("TN_OUT")
    a.lda_a(0xC030)
    a.txa(); a.pha()
    a.label("TN_IN")
    a.dex(); a.bne("TN_IN")
    a.pla(); a.tax()
    a.dey(); a.bne("TN_OUT")
    a.rts()

    # Print null-terminated high-bit string at (PTRL,PTRH)
    a.label("PRSTR")
    a.ldy_i(0)
    a.label("PS_LP")
    a.lda_iy(PTRL)
    a.beq("PS_DN")
    a.jsr("COUT")
    a.inc_z(PTRL); a.bne("PS_LP"); a.inc_z(PTRH); a.jmp("PS_LP")
    a.label("PS_DN")
    a.rts()

    # Read line into INBUF ($0200), returns X = length, TMP0 = length
    a.label("GETLN")
    a.ldx_i(0)
    a.label("GL_LP")
    a.jsr("RDKEY")
    a.cmp_i(0x8D)  # CR
    a.beq("GL_CR")
    a.cmp_i(0x88)  # Backspace
    a.beq("GL_BS")
    a.cmp_i(0xFF)  # Del
    a.beq("GL_BS")
    a.cpx_i(38)
    a.bcs("GL_LP")
    # Convert lowercase to uppercase
    a.cmp_i(0xE1); a.bcc("GL_ST")
    a.cmp_i(0xFB); a.bcs("GL_ST")
    a.and_i(0xDF)
    a.label("GL_ST")
    a.sta_ax(INBUF)
    a.jsr("COUT")
    a.inx()
    a.jmp("GL_LP")
    a.label("GL_BS")
    a.cpx_i(0); a.beq("GL_LP")
    a.dex()
    a.lda_z(CH); a.beq("GL_LP")
    a.dec_z(CH)
    a.ldy_z(CH); a.lda_i(0xA0); a.sta_iy(BASL)
    a.jmp("GL_LP")
    a.label("GL_CR")
    a.sta_ax(INBUF)
    a.stx_z(TMP0)
    a.jsr("CROUT")
    a.rts()

    # Strings
    a.label("STR_BANNER")
    a.a2str("           APPLE ][+ (OPEN ROM)\x0D")
    a.a2str("  6502 1.023MHZ  TEXT / LO-RES / HI-RES\x0D")
    a.a2str("  TYPE HELP OR DEMO, SELECT FOR MENU\x0D\x0D")
    a.label("STR_HELP")
    a.a2str("COMMANDS: HOME  PRINT <TXT>  GR  HGR\x0D")
    a.a2str("          TEXT  BEEP  DEMO   HELP\x0D")
    a.a2str("DROP APPLE2.ROM ON SD OR EMUNET FOR\x0D")
    a.a2str("FULL APPLESOFT BASIC + MONITOR ROM!\x0D")
    a.label("STR_ERR")
    a.a2str("?SYNTAX ERROR\x0D")
    a.label("STR_DEMO")
    a.a2str("16-COLOR LO-RES! PRESS ANY KEY FOR HGR")

    # Text row address tables
    a.label("ROW_LO")
    for r in range(24):
        a.db(text_row_addr(r) & 0xFF)
    a.label("ROW_HI")
    for r in range(24):
        a.db((text_row_addr(r) >> 8) & 0xFF)

    # Helper: VTAB sets (BASL,BASH) from CV
    a.label("VTAB")
    a.pha(); a.txa(); a.pha()
    a.ldx_z(CV)
    a.lda_ax("ROW_LO"); a.sta_z(BASL)
    a.lda_ax("ROW_HI"); a.sta_z(BASH)
    a.pla(); a.tax(); a.pla()
    a.rts()

    a.label("RDKEY_BODY")
    a.ldy_z(CH)
    a.lda_i(0x60)  # flashing space cursor
    a.sta_iy(BASL)
    a.jsr("KEYIN")
    a.pha()
    a.ldy_z(CH); a.lda_i(0xA0); a.sta_iy(BASL)
    a.pla()
    a.rts()

    a.label("PRBYTE_BODY")
    a.pha(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.jsr("PRHEX")
    a.pla(); a.and_i(0x0F)
    a.label("PRHEX")
    a.ora_i(0xB0); a.cmp_i(0xBA); a.bcc("PH_OUT"); a.adc_i(6)
    a.label("PH_OUT")
    a.jmp("COUT")

    # ---- Authentic Apple II Monitor Entry Points ----
    # $F800: PLOT (A=Y 0..47, Y=X 0..39, COLOR=$30; preserves TMP0/TMP1)
    a.pad_to(0xF800)
    a.label("PLOT")
    a.pha()
    a.lsr_a()
    a.tax()
    a.lda_ax("ROW_LO"); a.sta_z(BASL)
    a.lda_ax("ROW_HI"); a.sta_z(BASH)
    a.pla()
    a.and_i(1)
    a.bne("PLOT_HI")
    a.lda_iy(BASL); a.and_i(0xF0); a.sta_z(0x31)
    a.lda_z(COLOR); a.and_i(0x0F); a.ora_z(0x31); a.sta_iy(BASL)
    a.rts()
    a.label("PLOT_HI")
    a.lda_iy(BASL); a.and_i(0x0F); a.sta_z(0x31)
    a.lda_z(COLOR); a.and_i(0xF0); a.ora_z(0x31); a.sta_iy(BASL)
    a.rts()

    # $F832: CLRSC (clear 40x40 Lo-Res screen rows 0..19)
    a.pad_to(0xF832)
    a.label("CLRSC")
    a.ldx_i(0)
    a.label("CL_R")
    a.lda_ax("ROW_LO"); a.sta_z(BASL)
    a.lda_ax("ROW_HI"); a.sta_z(BASH)
    a.ldy_i(39); a.lda_i(0)
    a.label("CL_C")
    a.sta_iy(BASL); a.dey(); a.bpl("CL_C")
    a.inx(); a.cpx_i(20); a.bne("CL_R")
    a.rts()

    # $F864: SETCOL (A & 0x0F -> duplicated nibbles in $30)
    a.pad_to(0xF864)
    a.label("SETCOL")
    a.and_i(0x0F); a.sta_z(COLOR)
    a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.ora_z(COLOR); a.sta_z(COLOR)
    a.rts()

    # $FB1E: PREAD (read analog paddle X=0..3 -> Y=0..255)
    a.pad_to(0xFB1E)
    a.label("PREAD")
    a.lda_a(0xC070)
    a.ldy_i(0)
    a.label("PR_LP2")
    a.lda_ax(0xC064)
    a.bpl("PR_DONE")
    a.iny()
    a.bne("PR_LP2")
    a.dey()
    a.label("PR_DONE")
    a.rts()

    # $FBDD: BELL (authentic 1 kHz Apple II beep)
    a.pad_to(0xFBDD)
    a.label("BELL")
    a.pha(); a.txa(); a.pha(); a.tya(); a.pha()
    a.ldy_i(0x90)
    a.label("BL_LP")
    a.lda_a(0xC030)
    a.ldx_i(0x58)
    a.label("BL_DL")
    a.dex(); a.bne("BL_DL")
    a.dey(); a.bne("BL_LP")
    a.pla(); a.tay(); a.pla(); a.tax(); a.pla()
    a.rts()

    # $FC58: HOME (clear 40x24 text screen + cursor home)
    a.pad_to(0xFC58)
    a.label("HOME")
    a.ldx_i(0)
    a.label("HM_R")
    a.lda_ax("ROW_LO"); a.sta_z(BASL)
    a.lda_ax("ROW_HI"); a.sta_z(BASH)
    a.ldy_i(39); a.lda_i(0xA0)
    a.label("HM_C")
    a.sta_iy(BASL); a.dey(); a.bpl("HM_C")
    a.inx(); a.cpx_i(24); a.bne("HM_R")
    a.lda_i(0); a.sta_z(CH); a.sta_z(CV)
    a.jmp("VTAB")

    # $FCA8: WAIT (classic Apple II quadratic delay)
    a.pad_to(0xFCA8)
    a.label("WAIT")
    a.sec()
    a.label("WT1")
    a.pha()
    a.label("WT2")
    a.sbc_i(1); a.bne("WT2")
    a.pla(); a.sbc_i(1); a.bne("WT1")
    a.rts()

    # $FD0C: RDKEY (flash cursor at (CH,CV) and wait for key)
    a.pad_to(0xFD0C)
    a.label("RDKEY")
    a.jmp("RDKEY_BODY")

    # $FD1B: KEYIN (wait for $C000 strobe & clear $C010)
    a.pad_to(0xFD1B)
    a.label("KEYIN")
    a.lda_a(0xC000)
    a.bpl("KEYIN")
    a.sta_a(0xC010)
    a.rts()

    # $FD8E: CROUT
    a.pad_to(0xFD8E)
    a.label("CROUT")
    a.lda_i(0x8D)
    a.jmp("COUT")

    # $FDDA: PRBYTE (print A as 2 hex digits)
    a.pad_to(0xFDDA)
    a.label("PRBYTE")
    a.jmp("PRBYTE_BODY")

    # $FDED: COUT (character output with wrap + scroll)
    a.pad_to(0xFDED)
    a.label("COUT")
    a.pha(); a.txa(); a.pha(); a.tya(); a.pha()
    a.ora_i(0x80)
    a.cmp_i(0x8D)
    a.beq("CO_CR")
    a.ldy_z(CH)
    a.sta_iy(BASL)
    a.inc_z(CH)
    a.lda_z(CH); a.cmp_i(40); a.bcc("CO_DONE")
    a.label("CO_CR")
    a.lda_i(0); a.sta_z(CH)
    a.inc_z(CV)
    a.lda_z(CV); a.cmp_i(24); a.bcc("CO_VT")
    # Scroll rows 1..23 -> 0..22, clear row 23
    a.lda_i(23); a.sta_z(CV)
    a.ldx_i(0)
    a.label("SC_R")
    a.lda_ax("ROW_LO"); a.sta_z(BASL)
    a.lda_ax("ROW_HI"); a.sta_z(BASH)
    a.inx()
    a.lda_ax("ROW_LO"); a.sta_z(TMP0)
    a.lda_ax("ROW_HI"); a.sta_z(TMP1)
    a.ldy_i(39)
    a.label("SC_C")
    a.lda_iy(TMP0); a.sta_iy(BASL); a.dey(); a.bpl("SC_C")
    a.cpx_i(23); a.bne("SC_R")
    a.lda_ax("ROW_LO"); a.sta_z(BASL)
    a.lda_ax("ROW_HI"); a.sta_z(BASH)
    a.ldy_i(39); a.lda_i(0xA0)
    a.label("SC_CL")
    a.sta_iy(BASL); a.dey(); a.bpl("SC_CL")
    a.label("CO_VT")
    a.jsr("VTAB")
    a.label("CO_DONE")
    a.pla(); a.tay(); a.pla(); a.tax(); a.pla()
    a.rts()

    # $FF69: MONZ (return to REPL)
    a.pad_to(0xFF69)
    a.label("MONZ")
    a.jmp("RESET")

    a.label("IRQ_NMI")
    a.rti()

    # 6502 Vectors ($FFFA-$FFFF)
    a.pad_to(0xFFFA)
    a.dw("IRQ_NMI", "RESET", "IRQ_NMI")

    rom = a.link()
    assert len(rom) == 4096, f"Expected 4096 B ROM, got {len(rom)}"
    return rom


# =========================================================================
# 3. A2BREAK.A2 — Apple II Lo-Res 16-Color Brick Breaker (Mixed Mode!)
# =========================================================================
def build_a2break():
    a = Asm6502(0x0800)

    # Zero-page game variables (avoid Monitor $20-$3F)
    BASL = 0x40; BASH = 0x41
    PADX = 0x42     # Paddle left X (0..32)
    BALLX = 0x43    # Ball X (0..39)
    BALLY = 0x44    # Ball Y (0..39)
    BALLDX = 0x45   # +1 or -1 (0xFF)
    BALLDY = 0x46   # +1 or -1 (0xFF)
    SERVING = 0x47  # 1=ball glued to paddle
    LIVES = 0x48
    SCORE_LO = 0x49
    SCORE_HI = 0x4A
    BRICKS_LEFT = 0x4B
    TICK = 0x4C
    COL_TMP = 0x4D
    TMP_X = 0x4E
    TMP_Y = 0x4F
    BRICKS = 0x0900  # 6 rows x 10 bricks = 60 bytes (placed cleanly after code? Use $1000!)
    BRICKS = 0x1000

    a.label("START")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()
    # Enable Lo-Res Mixed Mode (40x40 Lo-Res + 4 bottom text rows)
    a.lda_a(0xC050); a.lda_a(0xC053); a.lda_a(0xC054); a.lda_a(0xC056)
    a.jsr("CLEAR_ALL")

    a.lda_i(3); a.sta_z(LIVES)
    a.lda_i(0); a.sta_z(SCORE_LO); a.sta_z(SCORE_HI); a.sta_z(TICK)
    a.lda_i(16); a.sta_z(PADX)
    a.jsr("INIT_LEVEL")
    a.jsr("DRAW_HUD")

    # ---- Main 60 Hz Game Loop ----
    a.label("MAIN_LOOP")
    # Wait for end of current VBL then start of next 60 Hz VBL (fast-forward friendly!)
    a.label("VBL_W0")
    a.lda_a(0xC019); a.bmi("VBL_W0")
    a.label("VBL_W1")
    a.lda_a(0xC019); a.bpl("VBL_W1")

    a.inc_z(TICK)
    # Erase old paddle & ball
    a.lda_i(0); a.jsr("DRAW_PADDLE")
    a.lda_i(0); a.jsr("DRAW_BALL")

    # Read Paddle 0 ($C070 / $C064) -> 0..32 (step by 1)
    a.lda_a(0xC070)
    a.ldy_i(0)
    a.label("PDL_LP")
    a.lda_a(0xC064); a.bpl("PDL_DN")
    a.iny(); a.cpy_i(255); a.bne("PDL_LP")
    a.label("PDL_DN")
    # Map Y (0..255) -> X (0..32): Y >> 3 (0..31)
    a.tya(); a.lsr_a(); a.lsr_a(); a.lsr_a()
    a.sta_z(PADX)

    # Check keyboard override (Left=0x88/'A', Right=0x95/'D', Space=0xA0)
    a.lda_a(0xC000)
    a.bpl("NO_KEY")
    a.sta_a(0xC010)
    a.cmp_i(0xA0); a.beq("LAUNCH_NOW")
    a.cmp_i(0x8D); a.beq("LAUNCH_NOW")
    a.label("NO_KEY")

    # Check PB0 button ($C061) to serve
    a.lda_z(SERVING)
    a.beq("MOVE_BALL")
    a.lda_z(PADX); a.clc(); a.adc_i(3); a.sta_z(BALLX)
    a.lda_i(36); a.sta_z(BALLY)
    a.lda_a(0xC061); a.bmi("LAUNCH_NOW")
    a.jmp("DRAW_FRAME")
    a.label("LAUNCH_NOW")
    a.lda_i(0); a.sta_z(SERVING)
    a.lda_i(1); a.sta_z(BALLDX)
    a.lda_i(0xFF); a.sta_z(BALLDY)
    a.ldx_i(30); a.jsr("BEEP")
    a.jmp("DRAW_FRAME")

    a.label("MOVE_BALL")
    # Move ball every 2nd frame for smooth, playable Apple II speed
    a.lda_z(TICK); a.and_i(1); a.beq("MB_GO")
    a.jmp("DRAW_FRAME")
    a.label("MB_GO")

    # Step X
    a.lda_z(BALLX); a.clc(); a.adc_z(BALLDX); a.sta_z(BALLX)
    a.cmp_i(40); a.bcc("X_OK")
    # Bounce left/right wall
    a.lda_z(BALLDX); a.eor_i(0xFF); a.clc(); a.adc_i(1); a.sta_z(BALLDX)
    a.lda_z(BALLX); a.clc(); a.adc_z(BALLDX); a.sta_z(BALLX)
    a.ldx_i(50); a.jsr("BEEP")
    a.label("X_OK")

    # Step Y
    a.lda_z(BALLY); a.clc(); a.adc_z(BALLDY); a.sta_z(BALLY)
    a.cmp_i(2); a.bcs("Y_TOP_OK")
    a.lda_i(2); a.sta_z(BALLY)
    a.lda_i(1); a.sta_z(BALLDY)
    a.ldx_i(50); a.jsr("BEEP")
    a.label("Y_TOP_OK")

    # Check brick collision (rows y=4..15 -> brick_row = (y-4)>>1 in 0..5, brick_col = x/4 in 0..9)
    a.lda_z(BALLY)
    a.cmp_i(4); a.bcc("CHK_PAD")
    a.cmp_i(16); a.bcs("CHK_PAD")
    a.sec(); a.sbc_i(4); a.lsr_a()  # brick row 0..5
    # idx = row*10 + (BALLX >> 2)
    a.sta_z(TMP_Y)
    a.asl_a(); a.sta_z(TMP_X)        # row*2
    a.asl_a(); a.asl_a()             # row*8
    a.clc(); a.adc_z(TMP_X)          # row*10
    a.sta_z(TMP_X)
    a.lda_z(BALLX); a.lsr_a(); a.lsr_a()  # col 0..9
    a.clc(); a.adc_z(TMP_X)
    a.tax()
    a.lda_ax(BRICKS)
    a.beq("CHK_PAD")
    # Hit brick!
    a.lda_i(0); a.sta_ax(BRICKS)
    a.dec_z(BRICKS_LEFT)
    # Erase 4x2 brick in Lo-Res
    a.lda_z(BALLX); a.and_i(0xFC); a.sta_z(TMP_X)
    a.lda_z(BALLY); a.and_i(0xFE); a.sta_z(TMP_Y)
    a.lda_i(0); a.jsr("DRAW_BRICK_AT")
    # Flip DY
    a.lda_z(BALLDY); a.eor_i(0xFF); a.clc(); a.adc_i(1); a.sta_z(BALLDY)
    # Add 10 to score
    a.clc(); a.lda_z(SCORE_LO); a.adc_i(10); a.sta_z(SCORE_LO)
    a.bcc("SC_NC"); a.inc_z(SCORE_HI)
    a.label("SC_NC")
    a.ldx_i(22); a.jsr("BEEP")
    a.jsr("DRAW_HUD")
    a.lda_z(BRICKS_LEFT); a.bne("CHK_PAD")
    a.jsr("INIT_LEVEL")

    a.label("CHK_PAD")
    a.lda_z(BALLY)
    a.cmp_i(37); a.bne("CHK_MISS")
    a.lda_z(BALLX)
    a.cmp_z(PADX); a.bcc("CHK_MISS")
    a.sec(); a.sbc_z(PADX)
    a.cmp_i(8); a.bcs("CHK_MISS")
    # Bounce off paddle! Left half -> DX=-1, Right half -> DX=+1
    a.cmp_i(4); a.bcc("PAD_L")
    a.lda_i(1); a.sta_z(BALLDX); a.jmp("PAD_B")
    a.label("PAD_L")
    a.lda_i(0xFF); a.sta_z(BALLDX)
    a.label("PAD_B")
    a.lda_i(0xFF); a.sta_z(BALLDY)
    a.lda_i(36); a.sta_z(BALLY)
    a.ldx_i(36); a.jsr("BEEP")
    a.jmp("DRAW_FRAME")

    a.label("CHK_MISS")
    a.lda_z(BALLY); a.cmp_i(39); a.bcc("DRAW_FRAME")
    # Missed ball!
    a.ldx_i(95); a.jsr("BEEP")
    a.lda_i(1); a.sta_z(SERVING)
    a.dec_z(LIVES)
    a.bne("MISS_HUD")
    # Game over -> reset lives/score/level
    a.lda_i(3); a.sta_z(LIVES)
    a.lda_i(0); a.sta_z(SCORE_LO); a.sta_z(SCORE_HI)
    a.jsr("INIT_LEVEL")
    a.label("MISS_HUD")
    a.jsr("DRAW_HUD")

    a.label("DRAW_FRAME")
    a.lda_i(7); a.jsr("DRAW_PADDLE")   # Light Blue paddle
    a.lda_i(15); a.jsr("DRAW_BALL")    # Bright White ball
    a.jmp("MAIN_LOOP")

    # ---- Subroutines ----
    a.label("INIT_LEVEL")
    a.lda_i(60); a.sta_z(BRICKS_LEFT)
    a.lda_i(1); a.sta_z(SERVING)
    a.ldx_i(0)
    a.label("IL_LP")
    a.lda_i(1); a.sta_ax(BRICKS)
    a.inx(); a.cpx_i(60); a.bne("IL_LP")
    # Draw all 6 rows of 10 colorful Apple II bricks (y = 4,6,8,10,12,14)
    a.ldx_i(0)
    a.label("IL_R")
    a.lda_ax("BRICK_COLS"); a.sta_z(COL_TMP)
    a.txa(); a.asl_a(); a.clc(); a.adc_i(4); a.sta_z(TMP_Y)
    a.lda_i(0); a.sta_z(TMP_X)
    a.label("IL_C")
    a.lda_z(COL_TMP); a.jsr("DRAW_BRICK_AT")
    a.lda_z(TMP_X); a.clc(); a.adc_i(4); a.sta_z(TMP_X)
    a.cmp_i(40); a.bne("IL_C")
    a.inx(); a.cpx_i(6); a.bne("IL_R")
    a.rts()

    # Draw 4x2 Lo-Res brick at (TMP_X, TMP_Y) with color in A (3px wide + 1px black gap!)
    a.label("DRAW_BRICK_AT")
    a.pha(); a.txa(); a.pha()
    a.lda_z(TMP_Y); a.lsr_a(); a.tax()
    a.lda_ax("ROW_LO"); a.sta_z(BASL)
    a.lda_ax("ROW_HI"); a.sta_z(BASH)
    a.pla(); a.tax(); a.pla()
    a.and_i(0x0F); a.sta_z(COL_TMP)
    a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.ora_z(COL_TMP)  # full 4x8 block (2 Lo-Res rows high)
    a.ldy_z(TMP_X)
    a.sta_iy(BASL); a.iny()
    a.sta_iy(BASL); a.iny()
    a.sta_iy(BASL); a.iny()
    a.lda_i(0); a.sta_iy(BASL)
    a.rts()

    # Draw 8-wide paddle at y=37 (odd row -> high nibble of text row 18!)
    a.label("DRAW_PADDLE")
    a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a(); a.sta_z(COL_TMP)
    a.lda_a(text_row_addr(18)); # dummy? use direct address!
    a.lda_i(text_row_addr(18) & 0xFF); a.sta_z(BASL)
    a.lda_i(text_row_addr(18) >> 8); a.sta_z(BASH)
    a.ldy_z(PADX)
    a.ldx_i(8)
    a.label("DP_LP")
    a.lda_iy(BASL); a.and_i(0x0F); a.ora_z(COL_TMP); a.sta_iy(BASL)
    a.iny(); a.dex(); a.bne("DP_LP")
    a.rts()

    # Plot single Lo-Res pixel at (BALLX, BALLY) with color A
    a.label("DRAW_BALL")
    a.and_i(0x0F); a.sta_z(COL_TMP)
    a.lda_z(BALLY); a.lsr_a(); a.tax()
    a.lda_ax("ROW_LO"); a.sta_z(BASL)
    a.lda_ax("ROW_HI"); a.sta_z(BASH)
    a.ldy_z(BALLX)
    a.lda_z(BALLY); a.and_i(1); a.bne("DB_HI")
    a.lda_iy(BASL); a.and_i(0xF0); a.ora_z(COL_TMP); a.sta_iy(BASL)
    a.rts()
    a.label("DB_HI")
    a.lda_z(COL_TMP); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a(); a.sta_z(COL_TMP)
    a.lda_iy(BASL); a.and_i(0x0F); a.ora_z(COL_TMP); a.sta_iy(BASL)
    a.rts()

    a.label("CLEAR_ALL")
    a.ldx_i(0)
    a.label("CA_R")
    a.lda_ax("ROW_LO"); a.sta_z(BASL)
    a.lda_ax("ROW_HI"); a.sta_z(BASH)
    a.ldy_i(39)
    a.lda_i(0x00)
    a.cpx_i(20); a.bcc("CA_C")
    a.lda_i(0xA0)
    a.label("CA_C")
    a.sta_iy(BASL); a.dey(); a.bpl("CA_C")
    a.inx(); a.cpx_i(24); a.bne("CA_R")
    # Draw top ceiling border at y=0..1 (gray)
    a.lda_i(text_row_addr(0) & 0xFF); a.sta_z(BASL)
    a.lda_i(text_row_addr(0) >> 8); a.sta_z(BASH)
    a.ldy_i(39); a.lda_i(0xAA)
    a.label("CA_TOP")
    a.sta_iy(BASL); a.dey(); a.bpl("CA_TOP")
    a.rts()

    a.label("DRAW_HUD")
    a.ldx_i(0)
    a.label("DH_1")
    a.lda_ax("HUD_L1"); a.beq("DH_2")
    a.sta_ax(text_row_addr(21)); a.inx(); a.bne("DH_1")
    a.label("DH_2")
    a.ldx_i(0)
    a.label("DH_2L")
    a.lda_ax("HUD_L2"); a.beq("DH_SC")
    a.sta_ax(text_row_addr(22)); a.inx(); a.bne("DH_2L")
    a.label("DH_SC")
    # Print hex score (4 digits) at col 16 of row 21, lives at col 34
    a.lda_z(SCORE_HI); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.jsr("TO_HEX")
    a.sta_a(text_row_addr(21) + 16)
    a.lda_z(SCORE_HI); a.and_i(0x0F); a.jsr("TO_HEX")
    a.sta_a(text_row_addr(21) + 17)
    a.lda_z(SCORE_LO); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.jsr("TO_HEX")
    a.sta_a(text_row_addr(21) + 18)
    a.lda_z(SCORE_LO); a.and_i(0x0F); a.jsr("TO_HEX")
    a.sta_a(text_row_addr(21) + 19)
    a.lda_z(LIVES); a.ora_i(0xB0)
    a.sta_a(text_row_addr(21) + 34)
    a.rts()

    a.label("TO_HEX")
    a.ora_i(0xB0); a.cmp_i(0xBA); a.bcc("TH_OK"); a.adc_i(6)
    a.label("TH_OK"); a.rts()

    a.label("BEEP")
    a.ldy_i(32)
    a.label("BP_O")
    a.lda_a(0xC030)
    a.txa(); a.pha()
    a.label("BP_I"); a.dex(); a.bne("BP_I")
    a.pla(); a.tax()
    a.dey(); a.bne("BP_O")
    a.rts()

    a.label("BRICK_COLS")
    a.db(1, 9, 13, 12, 6, 3)  # Magenta, Orange, Yellow, Green, Med Blue, Violet
    a.label("HUD_L1")
    a.a2str(" A2BREAK  SCORE:0000        LIVES:3     ")
    a.label("HUD_L2")
    a.a2str(" D-PAD/PADDLE:MOVE  A/SPACE:SERVE       ")
    a.label("ROW_LO")
    for r in range(24):
        a.db(text_row_addr(r) & 0xFF)
    a.label("ROW_HI")
    for r in range(24):
        a.db((text_row_addr(r) >> 8) & 0xFF)

    code = a.link()
    return struct.pack("<HH", 0x0800, 0x0800) + code


# =========================================================================
# 4. A2STAR.A2 — Apple II Hi-Res 6-Color NTSC 1P/2P Space Duel (Mixed Mode!)
# =========================================================================
def build_a2star():
    a = Asm6502(0x0800)

    PTRL = 0x40; PTRH = 0x41
    P1Y = 0x42; P2Y = 0x43
    B1X = 0x44; B1Y = 0x45; B1ON = 0x46
    B2X = 0x47; B2Y = 0x48; B2ON = 0x49
    SC1 = 0x4A; SC2 = 0x4B
    P2HUMAN = 0x4C; AI_DIR = 0x4D
    TICK = 0x4E
    DRAW_X = 0x50; DRAW_Y = 0x51; DRAW_B = 0x52; DRAW_H = 0x53

    a.label("START")
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()
    # Enable Hi-Res Mixed Mode ($2000-$3FFF top 160 lines + bottom 4 text rows)
    a.lda_a(0xC050); a.lda_a(0xC053); a.lda_a(0xC054); a.lda_a(0xC057)

    # Clear Hi-Res Page 1 ($2000-$3FFF)
    a.lda_i(0x00); a.sta_z(PTRL); a.lda_i(0x20); a.sta_z(PTRH)
    a.ldx_i(0x20)
    a.label("CLR_HR_P")
    a.ldy_i(0); a.lda_i(0)
    a.label("CLR_HR_B")
    a.sta_iy(PTRL); a.iny(); a.bne("CLR_HR_B")
    a.inc_z(PTRH); a.dex(); a.bne("CLR_HR_P")

    # Draw crisp white top/bottom Hi-Res border lines at y=2 and y=157
    a.lda_i(2); a.jsr("SET_HROW")
    a.ldy_i(39); a.lda_i(0x7F)
    a.label("BDR_T"); a.sta_iy(PTRL); a.dey(); a.bpl("BDR_T")
    a.lda_i(157); a.jsr("SET_HROW")
    a.ldy_i(39); a.lda_i(0xD5)  # Blue border at bottom!
    a.label("BDR_B"); a.sta_iy(PTRL); a.dey(); a.bpl("BDR_B")

    # Draw decorative NTSC starfield dots
    a.ldx_i(0)
    a.label("STAR_LP")
    a.lda_ax("STAR_Y"); a.jsr("SET_HROW")
    a.lda_ax("STAR_X"); a.tay()
    a.lda_i(0x0C); a.sta_iy(PTRL)
    a.inx(); a.cpx_i(12); a.bne("STAR_LP")

    # Clear bottom 4 text rows
    for r in range(20, 24):
        a.ldy_i(39); a.lda_i(0xA0)
        a.label(f"CT_{r}")
        a.sta_ay(text_row_addr(r)); a.dey(); a.bpl(f"CT_{r}")

    a.lda_i(72); a.sta_z(P1Y); a.sta_z(P2Y)
    a.lda_i(0); a.sta_z(B1ON); a.sta_z(B2ON); a.sta_z(SC1); a.sta_z(SC2)
    a.sta_z(P2HUMAN); a.sta_z(TICK)
    a.lda_i(2); a.sta_z(AI_DIR)
    a.jsr("DRAW_HUD")

    # ---- Main 60 Hz Loop ----
    a.label("MAIN")
    a.label("VW0")
    a.lda_a(0xC019); a.bmi("VW0")
    a.label("VW")
    a.lda_a(0xC019); a.bpl("VW")
    a.inc_z(TICK)

    # Erase ships & bolts
    a.lda_i(2); a.sta_z(DRAW_X); a.lda_z(P1Y); a.sta_z(DRAW_Y); a.lda_i(0); a.jsr("DRAW_SHIP")
    a.lda_i(36); a.sta_z(DRAW_X); a.lda_z(P2Y); a.sta_z(DRAW_Y); a.lda_i(0); a.jsr("DRAW_SHIP")
    a.lda_z(B1ON); a.beq("NO_EB1")
    a.lda_z(B1X); a.sta_z(DRAW_X); a.lda_z(B1Y); a.sta_z(DRAW_Y); a.lda_i(0); a.jsr("DRAW_BOLT")
    a.label("NO_EB1")
    a.lda_z(B2ON); a.beq("NO_EB2")
    a.lda_z(B2X); a.sta_z(DRAW_X); a.lda_z(B2Y); a.sta_z(DRAW_Y); a.lda_i(0); a.jsr("DRAW_BOLT")
    a.label("NO_EB2")

    # Read P1 Y from Paddle 1 ($C065) -> map 0..255 to y=8..136
    a.ldx_i(1); a.jsr("READ_PDL")
    a.tya(); a.lsr_a(); a.clc(); a.adc_i(8)
    a.cmp_i(136); a.bcc("P1_OK"); a.lda_i(136)
    a.label("P1_OK"); a.sta_z(P1Y)

    # P1 Fire ($C061)
    a.lda_z(B1ON); a.bne("CHK_P2")
    a.lda_a(0xC061); a.bpl("CHK_P2")
    a.lda_i(1); a.sta_z(B1ON)
    a.lda_i(5); a.sta_z(B1X)
    a.lda_z(P1Y); a.clc(); a.adc_i(6); a.sta_z(B1Y)
    a.ldx_i(18); a.jsr("BEEP")

    # P2 Control: detect human P2 via Paddle 3 ($C067 != ~128) or PB2 ($C063)
    a.label("CHK_P2")
    a.ldx_i(3); a.jsr("READ_PDL")
    a.lda_a(0xC063); a.bmi("P2_IS_HUM")
    a.tya(); a.cmp_i(110); a.bcc("P2_IS_HUM")
    a.cmp_i(146); a.bcs("P2_IS_HUM")
    a.lda_z(P2HUMAN); a.bne("P2_HUM_MV")
    # AI movement
    a.lda_z(P2Y); a.clc(); a.adc_z(AI_DIR); a.sta_z(P2Y)
    a.cmp_i(12); a.bcs("AI_LO_OK"); a.lda_i(2); a.sta_z(AI_DIR)
    a.label("AI_LO_OK")
    a.cmp_i(132); a.bcc("AI_FIRE"); a.lda_i(0xFE); a.sta_z(AI_DIR)
    a.label("AI_FIRE")
    a.lda_z(B2ON); a.bne("STEP_BOLTS")
    a.lda_z(TICK); a.and_i(0x1F); a.bne("STEP_BOLTS")
    a.jmp("P2_DO_FIRE")

    a.label("P2_IS_HUM")
    a.lda_i(1); a.sta_z(P2HUMAN)
    a.label("P2_HUM_MV")
    a.tya(); a.lsr_a(); a.clc(); a.adc_i(8)
    a.cmp_i(136); a.bcc("P2_OK"); a.lda_i(136)
    a.label("P2_OK"); a.sta_z(P2Y)
    a.lda_z(B2ON); a.bne("STEP_BOLTS")
    a.lda_a(0xC063); a.bpl("STEP_BOLTS")
    a.label("P2_DO_FIRE")
    a.lda_i(1); a.sta_z(B2ON)
    a.lda_i(34); a.sta_z(B2X)
    a.lda_z(P2Y); a.clc(); a.adc_i(6); a.sta_z(B2Y)
    a.ldx_i(28); a.jsr("BEEP")

    # Step bolts & check hits
    a.label("STEP_BOLTS")
    a.lda_z(B1ON); a.beq("STEP_B2")
    a.inc_z(B1X)
    a.lda_z(B1X); a.cmp_i(36); a.bcc("STEP_B2")
    # Check hit on P2
    a.lda_z(B1Y); a.sec(); a.sbc_z(P2Y)
    a.cmp_i(14); a.bcs("B1_OFF")
    a.inc_z(SC1)
    a.ldx_i(70); a.jsr("BEEP")
    a.jsr("DRAW_HUD")
    a.label("B1_OFF")
    a.lda_i(0); a.sta_z(B1ON)

    a.label("STEP_B2")
    a.lda_z(B2ON); a.beq("RENDER")
    a.dec_z(B2X)
    a.lda_z(B2X); a.cmp_i(4); a.bcs("RENDER")
    a.lda_z(B2Y); a.sec(); a.sbc_z(P1Y)
    a.cmp_i(14); a.bcs("B2_OFF")
    a.inc_z(SC2)
    a.ldx_i(85); a.jsr("BEEP")
    a.jsr("DRAW_HUD")
    a.label("B2_OFF")
    a.lda_i(0); a.sta_z(B2ON)

    # Render ships & bolts in vivid Apple II Hi-Res NTSC colors!
    a.label("RENDER")
    # P1 ship: Green ($2A/$55) + White nose
    a.lda_i(2); a.sta_z(DRAW_X); a.lda_z(P1Y); a.sta_z(DRAW_Y); a.lda_i(0x2A); a.jsr("DRAW_SHIP")
    # P2 ship: Orange ($AA/$D5)
    a.lda_i(36); a.sta_z(DRAW_X); a.lda_z(P2Y); a.sta_z(DRAW_Y); a.lda_i(0xAA); a.jsr("DRAW_SHIP")
    a.lda_z(B1ON); a.beq("NO_DB1")
    a.lda_z(B1X); a.sta_z(DRAW_X); a.lda_z(B1Y); a.sta_z(DRAW_Y); a.lda_i(0x55); a.jsr("DRAW_BOLT") # Violet
    a.label("NO_DB1")
    a.lda_z(B2ON); a.beq("NO_DB2")
    a.lda_z(B2X); a.sta_z(DRAW_X); a.lda_z(B2Y); a.sta_z(DRAW_Y); a.lda_i(0xD5); a.jsr("DRAW_BOLT") # Blue
    a.label("NO_DB2")
    a.jmp("MAIN")

    # ---- Subroutines ----
    # SET_HROW: A = y (0..191) -> PTRL/PTRH = Hi-Res scanline address
    a.label("SET_HROW")
    a.pha()
    # Low byte = ((y & 0x38) << 4) + ((y >> 6) * 40)
    a.and_i(0x38); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a(); a.sta_z(PTRL)
    a.pla(); a.pha()
    a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a()  # y >> 6 (0..2)
    a.tax()
    a.lda_z(PTRL); a.clc(); a.adc_ax("H_THIRD"); a.sta_z(PTRL)
    # High byte = 0x20 + ((y & 7) << 2) + ((y >> 5) & 1? No: (y >> 3) & 7 -> bits 2..1 of hi!)
    # Exact: ((y & 7) << 2) | ((y & 0x38) >> 4) + 0x20!
    a.pla(); a.pha()
    a.and_i(0x07); a.asl_a(); a.asl_a(); a.sta_z(PTRH)
    a.pla()
    a.and_i(0x38); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a()
    a.ora_z(PTRH); a.clc(); a.adc_i(0x20); a.sta_z(PTRH)
    a.rts()

    # Draw 2-byte-wide x 12-tall ship at (DRAW_X, DRAW_Y) with pattern A
    a.label("DRAW_SHIP")
    a.sta_z(DRAW_B)
    a.lda_i(12); a.sta_z(DRAW_H)
    a.label("DS_LP")
    a.lda_z(DRAW_Y); a.jsr("SET_HROW")
    a.ldy_z(DRAW_X)
    a.lda_z(DRAW_B); a.sta_iy(PTRL); a.iny()
    a.lda_z(DRAW_B); a.beq("DS_Z"); a.lda_i(0x7F)
    a.label("DS_Z")
    a.sta_iy(PTRL)
    a.inc_z(DRAW_Y); a.dec_z(DRAW_H); a.bne("DS_LP")
    a.rts()

    # Draw 2-byte-wide x 3-tall laser bolt at (DRAW_X, DRAW_Y) with pattern A
    a.label("DRAW_BOLT")
    a.sta_z(DRAW_B)
    a.lda_i(3); a.sta_z(DRAW_H)
    a.label("DB_LP")
    a.lda_z(DRAW_Y); a.jsr("SET_HROW")
    a.ldy_z(DRAW_X)
    a.lda_z(DRAW_B); a.sta_iy(PTRL); a.iny(); a.sta_iy(PTRL)
    a.inc_z(DRAW_Y); a.dec_z(DRAW_H); a.bne("DB_LP")
    a.rts()

    a.label("READ_PDL")
    a.lda_a(0xC070)
    a.ldy_i(0)
    a.label("RP_L")
    a.lda_ax(0xC064); a.bpl("RP_D")
    a.iny(); a.cpy_i(255); a.bne("RP_L")
    a.label("RP_D"); a.rts()

    a.label("DRAW_HUD")
    a.ldx_i(0)
    a.label("SH1")
    a.lda_ax("HUD_S1"); a.beq("SH2")
    a.sta_ax(text_row_addr(21)); a.inx(); a.bne("SH1")
    a.label("SH2")
    a.ldx_i(0)
    a.label("SH2L")
    a.lda_ax("HUD_S2"); a.beq("SH3")
    a.sta_ax(text_row_addr(22)); a.inx(); a.bne("SH2L")
    a.label("SH3")
    a.lda_z(SC1); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.jsr("HX")
    a.sta_a(text_row_addr(21) + 12)
    a.lda_z(SC1); a.and_i(0x0F); a.jsr("HX")
    a.sta_a(text_row_addr(21) + 13)
    a.lda_z(SC2); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.jsr("HX")
    a.sta_a(text_row_addr(21) + 27)
    a.lda_z(SC2); a.and_i(0x0F); a.jsr("HX")
    a.sta_a(text_row_addr(21) + 28)
    a.rts()

    a.label("HX")
    a.ora_i(0xB0); a.cmp_i(0xBA); a.bcc("HX_O"); a.adc_i(6)
    a.label("HX_O"); a.rts()

    a.label("BEEP")
    a.ldy_i(28)
    a.label("SB_O")
    a.lda_a(0xC030)
    a.txa(); a.pha()
    a.label("SB_I"); a.dex(); a.bne("SB_I")
    a.pla(); a.tax()
    a.dey(); a.bne("SB_O")
    a.rts()

    a.label("H_THIRD"); a.db(0, 40, 80)
    a.label("STAR_X"); a.db(8, 14, 21, 29, 11, 25, 32, 17, 7, 23, 30, 19)
    a.label("STAR_Y"); a.db(18, 34, 22, 48, 66, 79, 92, 108, 124, 136, 146, 54)
    a.label("HUD_S1"); a.a2str(" A2STAR  P1:00          P2:00           ")
    a.label("HUD_S2"); a.a2str(" UP/DN:MOVE   A:FIRE   2P NETPLAY READY ")

    code = a.link()
    return struct.pack("<HH", 0x0800, 0x0800) + code


def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    root = pathlib.Path(__file__).resolve().parent.parent
    font = build_apple2_font()
    rom = build_apple2_os_rom()
    a2break = build_a2break()
    a2star = build_a2star()

    hdr = (
        "/* Auto-generated by tools/gen_apple2_assets.py — do not edit. */\n"
        "#pragma once\n"
        "#ifdef __AVR__\n"
        "#include <avr/pgmspace.h>\n"
        "#else\n"
        "#ifndef PROGMEM\n"
        "#define PROGMEM\n"
        "#endif\n"
        "#endif\n"
        "#include <stdint.h>\n\n"
        + fmt_c_array("apple2_font4x8", font) + "\n\n"
        + fmt_c_array("apple2_os_rom", rom) + "\n"
    )
    (root / "apple2_os_gen.h").write_text(hdr)
    (root / "default" / "A2BREAK.A2").write_bytes(a2break)
    (root / "default" / "A2STAR.A2").write_bytes(a2star)
    print(f"Generated apple2_os_gen.h (font={len(font)} B, rom={len(rom)} B)")
    print(f"Generated default/A2BREAK.A2 ({len(a2break)} B)")
    print(f"Generated default/A2STAR.A2 ({len(a2star)} B)")


if __name__ == "__main__":
    main()
