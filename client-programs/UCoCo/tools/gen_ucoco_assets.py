#!/usr/bin/env python3
"""
Clean-room Motorola 6809 macro assembler & asset generator for UCoCo (TRS-80 Color Computer 1/2):
  1. coco_bios_gen.h  - MC6847 5x12 64-glyph font (768 B) + 4 KiB Clean-Room Open CoCo Mini-BASIC
                        ($A000-$AFFF, mirrored $B000-$BFFF, vectors $BFF0-$BFFF -> $FFF0-$FFFF).
                        Auto-launches cartridge at $C000 if present, or boots iconic green-screen
                        COLOR BASIC prompt with keyboard input, HELP, CLS, PRINT, SOUND, DEMO!
  2. COCODASH.CCC     - 4 KiB 1P CoCo PMODE 4 NTSC Artifact 4-Color Space Shooter (128x192)
                        with real PIA0/PIA1 joystick comparator + keyboard + 6-bit DAC SFX!
  3. COCOPONG.CCC     - 4 KiB 2P CoCo PMODE 3 4-Color Arena Pong / Breakout Duel (128x192)
                        with P1 Right + P2 Left Joysticks (auto-AI until P2 moves) + 6-bit DAC SFX!
"""
import pathlib

# =========================================================================
# Motorola 6809 Macro Assembler (reused from UVEC, proven on COPROC_CPU_6809)
# =========================================================================
class Asm6809:
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self):
        return self.org + len(self.buf)

    def pad_to(self, addr, fill=0xFF):
        assert addr >= self.pc, f"pad_to 0x{addr:04X} < current PC 0x{self.pc:04X}"
        self.buf.extend(bytes([fill]) * (addr - self.pc))

    def label(self, name):
        assert name not in self.labels, f"Duplicate label {name}"
        self.labels[name] = self.pc

    def db(self, *vals):
        for v in vals:
            self.buf.append(v & 0xFF)

    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((len(self.buf), "abs16", v, 0))
                self.buf.extend(b"\x00\x00")
            else:
                self.buf.append((v >> 8) & 0xFF)
                self.buf.append(v & 0xFF)

    def ascii(self, s):
        self.buf.extend(s.encode("ascii"))

    def _emit_rel8(self, op, target):
        self.db(op)
        self.fixups.append((len(self.buf), "rel8", target, self.pc + 1))
        self.db(0)

    def _emit_rel16(self, ops, target):
        for o in ops:
            self.db(o)
        self.fixups.append((len(self.buf), "rel16", target, self.pc + 2))
        self.dw(0)

    def _emit_abs(self, ops, addr):
        for o in ops:
            self.db(o)
        self.dw(addr)

    # Inherent
    def nop(self): self.db(0x12)
    def sex(self): self.db(0x1D)
    def abx(self): self.db(0x3A)
    def mul(self): self.db(0x3D)
    def rts(self): self.db(0x39)
    def rti(self): self.db(0x3B)
    def clra(self): self.db(0x4F)
    def clrb(self): self.db(0x5F)
    def inca(self): self.db(0x4C)
    def incb(self): self.db(0x5C)
    def deca(self): self.db(0x4A)
    def decb(self): self.db(0x5A)
    def nega(self): self.db(0x40)
    def negb(self): self.db(0x50)
    def coma(self): self.db(0x43)
    def comb(self): self.db(0x53)
    def tsta(self): self.db(0x4D)
    def tstb(self): self.db(0x5D)
    def asla(self): self.db(0x48)
    def aslb(self): self.db(0x58)
    def asra(self): self.db(0x47)
    def asrb(self): self.db(0x57)
    def lsra(self): self.db(0x44)
    def lsrb(self): self.db(0x54)
    def rola(self): self.db(0x49)
    def rolb(self): self.db(0x59)
    def rora(self): self.db(0x46)
    def rorb(self): self.db(0x56)
    def orcc(self, v): self.db(0x1A, v)
    def andcc(self, v): self.db(0x1C, v)
    def tfr(self, pb): self.db(0x1F, pb)
    def pshs(self, m): self.db(0x34, m)
    def puls(self, m): self.db(0x35, m)

    # Immediate
    def lda_i(self, v): self.db(0x86, v)
    def ldb_i(self, v): self.db(0xC6, v)
    def ldd_i(self, v): self._emit_abs([0xCC], v)
    def ldx_i(self, v): self._emit_abs([0x8E], v)
    def ldy_i(self, v): self._emit_abs([0x10, 0x8E], v)
    def ldu_i(self, v): self._emit_abs([0xCE], v)
    def lds_i(self, v): self._emit_abs([0x10, 0xCE], v)
    def adda_i(self, v): self.db(0x8B, v)
    def addb_i(self, v): self.db(0xCB, v)
    def addd_i(self, v): self._emit_abs([0xC3], v)
    def suba_i(self, v): self.db(0x80, v)
    def subb_i(self, v): self.db(0xC0, v)
    def subd_i(self, v): self._emit_abs([0x83], v)
    def cmpa_i(self, v): self.db(0x81, v)
    def cmpb_i(self, v): self.db(0xC1, v)
    def cmpx_i(self, v): self._emit_abs([0x8C], v)
    def anda_i(self, v): self.db(0x84, v)
    def andb_i(self, v): self.db(0xC4, v)
    def ora_i(self, v): self.db(0x8A, v)
    def orb_i(self, v): self.db(0xCA, v)
    def eora_i(self, v): self.db(0x88, v)
    def eorb_i(self, v): self.db(0xC8, v)
    def bita_i(self, v): self.db(0x85, v)
    def bitb_i(self, v): self.db(0xC5, v)

    # Direct page
    def lda_d(self, a): self.db(0x96, a & 0xFF)
    def ldb_d(self, a): self.db(0xD6, a & 0xFF)
    def ldd_d(self, a): self.db(0xDC, a & 0xFF)
    def ldx_d(self, a): self.db(0x9E, a & 0xFF)
    def sta_d(self, a): self.db(0x97, a & 0xFF)
    def stb_d(self, a): self.db(0xD7, a & 0xFF)
    def std_d(self, a): self.db(0xDD, a & 0xFF)
    def stx_d(self, a): self.db(0x9F, a & 0xFF)
    def adda_d(self, a): self.db(0x9B, a & 0xFF)
    def addb_d(self, a): self.db(0xDB, a & 0xFF)
    def suba_d(self, a): self.db(0x90, a & 0xFF)
    def subb_d(self, a): self.db(0xD0, a & 0xFF)
    def cmpa_d(self, a): self.db(0x91, a & 0xFF)
    def cmpb_d(self, a): self.db(0xD1, a & 0xFF)
    def anda_d(self, a): self.db(0x94, a & 0xFF)
    def ora_d(self, a): self.db(0x9A, a & 0xFF)
    def eora_d(self, a): self.db(0x98, a & 0xFF)
    def clr_d(self, a): self.db(0x0F, a & 0xFF)
    def inc_d(self, a): self.db(0x0C, a & 0xFF)
    def dec_d(self, a): self.db(0x0A, a & 0xFF)
    def tst_d(self, a): self.db(0x0D, a & 0xFF)
    def asl_d(self, a): self.db(0x08, a & 0xFF)
    def lsr_d(self, a): self.db(0x04, a & 0xFF)

    # Extended
    def lda_e(self, a): self._emit_abs([0xB6], a)
    def ldb_e(self, a): self._emit_abs([0xF6], a)
    def ldd_e(self, a): self._emit_abs([0xFC], a)
    def ldx_e(self, a): self._emit_abs([0xBE], a)
    def ldy_e(self, a): self._emit_abs([0x10, 0xBE], a)
    def sta_e(self, a): self._emit_abs([0xB7], a)
    def stb_e(self, a): self._emit_abs([0xF7], a)
    def std_e(self, a): self._emit_abs([0xFD], a)
    def stx_e(self, a): self._emit_abs([0xBF], a)
    def sty_e(self, a): self._emit_abs([0x10, 0xBF], a)
    def adda_e(self, a): self._emit_abs([0xBB], a)
    def addb_e(self, a): self._emit_abs([0xFB], a)
    def suba_e(self, a): self._emit_abs([0xB0], a)
    def subb_e(self, a): self._emit_abs([0xF0], a)
    def cmpa_e(self, a): self._emit_abs([0xB1], a)
    def cmpb_e(self, a): self._emit_abs([0xF1], a)
    def bita_e(self, a): self._emit_abs([0xB5], a)
    def bitb_e(self, a): self._emit_abs([0xF5], a)
    def clr_e(self, a): self._emit_abs([0x7F], a)
    def inc_e(self, a): self._emit_abs([0x7C], a)
    def dec_e(self, a): self._emit_abs([0x7A], a)
    def tst_e(self, a): self._emit_abs([0x7D], a)
    def jmp_e(self, a): self._emit_abs([0x7E], a)
    def jsr_e(self, a): self._emit_abs([0xBD], a)

    # Indexed
    def lda_x(self, pb, *extra): self.db(0xA6, pb, *extra)
    def ldb_x(self, pb, *extra): self.db(0xE6, pb, *extra)
    def ldd_x(self, pb, *extra): self.db(0xEC, pb, *extra)
    def sta_x(self, pb, *extra): self.db(0xA7, pb, *extra)
    def stb_x(self, pb, *extra): self.db(0xE7, pb, *extra)
    def std_x(self, pb, *extra): self.db(0xED, pb, *extra)
    def adda_x(self, pb, *extra): self.db(0xAB, pb, *extra)
    def addb_x(self, pb, *extra): self.db(0xEB, pb, *extra)
    def suba_x(self, pb, *extra): self.db(0xA0, pb, *extra)
    def subb_x(self, pb, *extra): self.db(0xE0, pb, *extra)
    def cmpa_x(self, pb, *extra): self.db(0xA1, pb, *extra)
    def cmpb_x(self, pb, *extra): self.db(0xE1, pb, *extra)
    def anda_x(self, pb, *extra): self.db(0xA4, pb, *extra)
    def ora_x(self, pb, *extra): self.db(0xAA, pb, *extra)
    def inc_x(self, pb, *extra): self.db(0x6C, pb, *extra)
    def dec_x(self, pb, *extra): self.db(0x6A, pb, *extra)
    def clr_x(self, pb, *extra): self.db(0x6F, pb, *extra)
    def tst_x(self, pb, *extra): self.db(0x6D, pb, *extra)
    def leax(self, pb, *extra): self.db(0x30, pb, *extra)
    def leay(self, pb, *extra): self.db(0x31, pb, *extra)
    def leau(self, pb, *extra): self.db(0x33, pb, *extra)

    # Short branches
    def bra(self, t): self._emit_rel8(0x20, t)
    def bsr(self, t): self._emit_rel8(0x8D, t)
    def bhi(self, t): self._emit_rel8(0x22, t)
    def bls(self, t): self._emit_rel8(0x23, t)
    def bcc(self, t): self._emit_rel8(0x24, t)
    def bcs(self, t): self._emit_rel8(0x25, t)
    def bne(self, t): self._emit_rel8(0x26, t)
    def beq(self, t): self._emit_rel8(0x27, t)
    def bpl(self, t): self._emit_rel8(0x2A, t)
    def bmi(self, t): self._emit_rel8(0x2B, t)
    def bge(self, t): self._emit_rel8(0x2C, t)
    def blt(self, t): self._emit_rel8(0x2D, t)
    def bgt(self, t): self._emit_rel8(0x2E, t)
    def ble(self, t): self._emit_rel8(0x2F, t)

    # Long branches
    def lbra(self, t): self._emit_rel16([0x16], t)
    def lbsr(self, t): self._emit_rel16([0x17], t)
    def lbne(self, t): self._emit_rel16([0x10, 0x26], t)
    def lbeq(self, t): self._emit_rel16([0x10, 0x27], t)
    def lbcc(self, t): self._emit_rel16([0x10, 0x24], t)
    def lbcs(self, t): self._emit_rel16([0x10, 0x25], t)
    def lbge(self, t): self._emit_rel16([0x10, 0x2C], t)
    def lblt(self, t): self._emit_rel16([0x10, 0x2D], t)
    def lbhi(self, t): self._emit_rel16([0x10, 0x22], t)
    def lbls(self, t): self._emit_rel16([0x10, 0x23], t)

    def link(self, size=None):
        for off, kind, tgt, pc_after in self.fixups:
            assert tgt in self.labels, f"Undefined label: {tgt}"
            addr = self.labels[tgt]
            if kind == "abs16":
                self.buf[off] = (addr >> 8) & 0xFF
                self.buf[off + 1] = addr & 0xFF
            elif kind == "rel8":
                rel = addr - pc_after
                assert -128 <= rel <= 127, f"rel8 out of range to {tgt}: {rel}"
                self.buf[off] = rel & 0xFF
            elif kind == "rel16":
                rel = (addr - pc_after) & 0xFFFF
                self.buf[off] = (rel >> 8) & 0xFF
                self.buf[off + 1] = rel & 0xFF
        if size is not None:
            assert len(self.buf) <= size, f"ROM overflow: {len(self.buf)} > {size}"
            self.buf.extend(b"\xFF" * (size - len(self.buf)))
        return bytes(self.buf)


# =========================================================================
# 1. Crisp 5x12 MC6847 64-Character Font (screen codes 0x00..0x3F = 768 B)
#    Each glyph is 12 rows of 1 byte; bits 7..3 = 5 pixels (4px glyph + 1px gap).
#    Mapping: 0x00='@', 0x01..0x1A='A'..'Z', 0x1B..0x1F='[\]^_', 0x20..0x3F=' '..'?'
# =========================================================================
FONT_4X7 = {
    '@': ["0110","1001","1011","1011","1000","0111","0000"],
    'A': ["0110","1001","1001","1111","1001","1001","1001"],
    'B': ["1110","1001","1001","1110","1001","1001","1110"],
    'C': ["0111","1000","1000","1000","1000","1000","0111"],
    'D': ["1110","1001","1001","1001","1001","1001","1110"],
    'E': ["1111","1000","1000","1110","1000","1000","1111"],
    'F': ["1111","1000","1000","1110","1000","1000","1000"],
    'G': ["0111","1000","1000","1011","1001","1001","0111"],
    'H': ["1001","1001","1001","1111","1001","1001","1001"],
    'I': ["1110","0100","0100","0100","0100","0100","1110"],
    'J': ["0011","0001","0001","0001","1001","1001","0110"],
    'K': ["1001","1010","1100","1100","1010","1001","1001"],
    'L': ["1000","1000","1000","1000","1000","1000","1111"],
    'M': ["1001","1111","1111","1001","1001","1001","1001"],
    'N': ["1001","1101","1111","1011","1001","1001","1001"],
    'O': ["0110","1001","1001","1001","1001","1001","0110"],
    'P': ["1110","1001","1001","1110","1000","1000","1000"],
    'Q': ["0110","1001","1001","1001","1011","0110","0001"],
    'R': ["1110","1001","1001","1110","1010","1001","1001"],
    'S': ["0111","1000","1000","0110","0001","0001","1110"],
    'T': ["1111","0100","0100","0100","0100","0100","0100"],
    'U': ["1001","1001","1001","1001","1001","1001","0110"],
    'V': ["1001","1001","1001","1001","1001","0110","0110"],
    'W': ["1001","1001","1001","1001","1111","1111","1001"],
    'X': ["1001","1001","0110","0110","1001","1001","1001"],
    'Y': ["1001","1001","0110","0100","0100","0100","0100"],
    'Z': ["1111","0001","0010","0100","1000","1000","1111"],
    '[': ["0111","0100","0100","0100","0100","0100","0111"],
    '\\':["1000","1000","0100","0100","0010","0010","0001"],
    ']': ["1110","0010","0010","0010","0010","0010","1110"],
    '^': ["0100","1010","0000","0000","0000","0000","0000"],
    '_': ["0000","0000","0000","0000","0000","0000","1111"],
    ' ': ["0000","0000","0000","0000","0000","0000","0000"],
    '!': ["0100","0100","0100","0100","0100","0000","0100"],
    '"': ["1010","1010","0000","0000","0000","0000","0000"],
    '#': ["1010","1111","1010","1010","1111","1010","0000"],
    '$': ["0100","0111","1100","0110","0011","1110","0100"],
    '%': ["1001","0001","0010","0100","1000","1001","0000"],
    '&': ["0110","1001","0110","1010","1001","0111","0000"],
    "'": ["0100","0100","0000","0000","0000","0000","0000"],
    '(': ["0010","0100","1000","1000","1000","0100","0010"],
    ')': ["1000","0100","0010","0010","0010","0100","1000"],
    '*': ["0000","1001","0110","1111","0110","1001","0000"],
    '+': ["0000","0100","0100","1110","0100","0100","0000"],
    ',': ["0000","0000","0000","0000","0100","0100","1000"],
    '-': ["0000","0000","0000","1111","0000","0000","0000"],
    '.': ["0000","0000","0000","0000","0000","0110","0110"],
    '/': ["0001","0001","0010","0100","1000","1000","0000"],
    '0': ["0110","1001","1011","1101","1001","1001","0110"],
    '1': ["0100","1100","0100","0100","0100","0100","1110"],
    '2': ["0110","1001","0001","0010","0100","1000","1111"],
    '3': ["1110","0001","0001","0110","0001","0001","1110"],
    '4': ["1001","1001","1001","1111","0001","0001","0001"],
    '5': ["1111","1000","1110","0001","0001","1001","0110"],
    '6': ["0111","1000","1110","1001","1001","1001","0110"],
    '7': ["1111","0001","0010","0100","0100","0100","0100"],
    '8': ["0110","1001","1001","0110","1001","1001","0110"],
    '9': ["0110","1001","1001","0111","0001","0001","1110"],
    ':': ["0000","0110","0110","0000","0110","0110","0000"],
    ';': ["0000","0100","0100","0000","0100","0100","1000"],
    '<': ["0001","0010","0100","1000","0100","0010","0001"],
    '=': ["0000","0000","1111","0000","1111","0000","0000"],
    '>': ["1000","0100","0010","0001","0010","0100","1000"],
    '?': ["0110","1001","0001","0010","0100","0000","0100"],
}

def build_mc6847_font():
    order = "@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_ !\"#$%&'()*+,-./0123456789:;<=>?"
    assert len(order) == 64
    out = bytearray()
    for ch in order:
        rows = FONT_4X7[ch]
        out.extend([0, 0])  # 2 top margin rows
        for r in rows:
            val = 0
            for i, bit in enumerate(r):
                if bit == '1':
                    val |= (1 << (7 - i))
            out.append(val)
        out.extend([0, 0, 0])  # 3 bottom margin rows (total 12 rows)
    assert len(out) == 768
    return bytes(out)

def ascii_to_coco_sc(ch):
    c = ord(ch)
    if 0x40 <= c <= 0x5F:
        return (c - 0x40) | 0x40  # Normal dark-on-green '@'..'_'
    if 0x20 <= c <= 0x3F:
        return c | 0x40           # Normal dark-on-green ' '..'?'
    return 0x60                   # Space

# =========================================================================
# 2. Clean-Room Open CoCo Mini-BASIC ROM (4 KiB @ $A000-$AFFF, mirrored $B000)
# =========================================================================
def build_coco_bios():
    a = Asm6809(0xA000)
    # Direct page / RAM variables ($0080..$00BF)
    CUR_PTR  = 0x0080  # 2B screen cursor ($0400..$05FF)
    LINE_LEN = 0x0082  # 1B current input line length
    LAST_KEY = 0x0083  # 1B debounced last key
    BLINK    = 0x0084  # 1B blink counter
    TMP0     = 0x0085
    TMP1     = 0x0086
    DEMO_T   = 0x0087
    DEMO_X   = 0x0088
    DEMO_Y   = 0x0089
    DEMO_DX  = 0x008A
    DEMO_DY  = 0x008B
    LINE_BUF = 0x0200  # 32B command buffer
    IRQ_JMP  = 0x010C  # Standard CoCo RAM IRQ vector hook
    JIFFY    = 0x0112  # Standard CoCo 16-bit 60 Hz timer

    # $A000: RESET entry
    a.label("reset")
    a.orcc(0x50)            # Disable IRQ/FIRQ
    a.lds_i(0x3FFE)
    a.clra()
    a.tfr(0x8B)             # TFR A,DP (DP = $00)

    # Clear low RAM $0000-$03FF
    a.ldx_i(0x0000)
    a.label("clr_ram")
    a.clr_x(0x80)           # CLR ,X+
    a.cmpx_i(0x0400)
    a.bne("clr_ram")

    # Install default IRQ hook at $010C: JMP irq_default
    a.lda_i(0x7E)
    a.sta_e(IRQ_JMP)
    a.ldx_i("irq_default")
    a.stx_e(IRQ_JMP + 1)

    # Initialize PIA0 ($FF00-$FF03) & PIA1 ($FF20-$FF23)
    a.clr_e(0xFF01); a.clr_e(0xFF03)
    a.clr_e(0xFF00)         # PA = input (kbd rows + joy comp)
    a.lda_i(0xFF); a.sta_e(0xFF02) # PB = output (kbd cols)
    a.lda_i(0x34); a.sta_e(0xFF01)
    a.lda_i(0x35); a.sta_e(0xFF03) # VSync IRQ enabled!
    a.lda_i(0xFF); a.sta_e(0xFF02)

    a.clr_e(0xFF21); a.clr_e(0xFF23)
    a.lda_i(0xFC); a.sta_e(0xFF20) # PA2..7 = output (6-bit DAC)
    a.lda_i(0xFA); a.sta_e(0xFF22) # PB = VDG mode + 1-bit spk
    a.lda_i(0x34); a.sta_e(0xFF21)
    a.lda_i(0x3C); a.sta_e(0xFF23) # CB2=1 (6-bit DAC sound enabled!)
    a.lda_i(0x80); a.sta_e(0xFF20) # DAC midpoint
    a.clr_e(0xFF22)         # Alphanumeric green mode

    # SAM default: V=0, F=2 ($0400)
    a.clr_e(0xFFC0); a.clr_e(0xFFC2); a.clr_e(0xFFC4)
    a.clr_e(0xFFC6); a.clr_e(0xFFC9) # F0=0, F1=1 -> F=2 ($0400)
    a.clr_e(0xFFCA); a.clr_e(0xFFCC); a.clr_e(0xFFCE); a.clr_e(0xFFD0); a.clr_e(0xFFD2)

    # Auto-launch cartridge at $C000 if present (not 0xFF)!
    a.lda_e(0xC000)
    a.cmpa_i(0xFF)
    a.beq("boot_basic")
    a.jmp_e(0xC000)

    # Standard IRQ vector trampoline ($FFF8 -> irq_tramp -> JMP $010C)
    a.label("irq_tramp")
    a.jmp_e(IRQ_JMP)

    a.label("irq_default")
    a.lda_e(0xFF02)         # Acknowledge PIA0 VSync IRQ
    a.ldd_e(JIFFY)
    a.addd_i(1)
    a.std_e(JIFFY)
    a.rti()

    # Boot Clean-Room Color BASIC prompt!
    a.label("boot_basic")
    a.andcc(0xEF)           # Enable IRQ
    a.jsr_e("cls_text")
    a.ldx_i("str_banner")
    a.jsr_e("print_str")

    # Play friendly 2-note startup DAC chime
    a.lda_i(42); a.ldb_i(32); a.jsr_e("dac_tone")
    a.lda_i(31); a.ldb_i(40); a.jsr_e("dac_tone")

    a.label("prompt_ok")
    a.ldx_i("str_ok")
    a.jsr_e("print_str")
    a.clr_d(LINE_LEN)

    # Interactive command input loop
    a.label("input_loop")
    a.jsr_e("wait_vsync")
    a.inc_d(BLINK)
    a.ldx_d(CUR_PTR)
    a.lda_d(BLINK)
    a.bita_i(0x10)
    a.bne("cur_on")
    a.lda_i(0x60)           # Green space
    a.bra("cur_wr")
    a.label("cur_on")
    a.lda_i(0x8F)           # Green/Black block cursor (inv green SG4 or 0x20 inv)
    a.lda_i(0x20)           # Inverted dark-green block on green screen!
    a.label("cur_wr")
    a.sta_x(0x84)           # STA ,X

    a.jsr_e("scan_key")     # Returns ASCII in A (0 if none)
    a.tsta()
    a.beq("input_loop")

    # Erase cursor before handling key
    a.pshs(0x02)            # PSHS A
    a.ldx_d(CUR_PTR)
    a.lda_i(0x60)
    a.sta_x(0x84)
    a.puls(0x02)            # PULS A

    a.cmpa_i(0x0D)          # ENTER?
    a.beq("exec_line")
    a.cmpa_i(0x08)          # BACKSPACE / LEFT?
    a.beq("do_bs")
    a.cmpa_i(0x0C)          # CLEAR?
    a.bne("store_ch")
    a.jsr_e("cls_text")
    a.bra("prompt_ok")

    a.label("do_bs")
    a.tst_d(LINE_LEN)
    a.beq("input_loop")
    a.dec_d(LINE_LEN)
    a.ldx_d(CUR_PTR)
    a.leax(0x1F)            # -1,X
    a.stx_d(CUR_PTR)
    a.lda_i(0x60)
    a.sta_x(0x84)
    a.bra("input_loop")

    a.label("store_ch")
    a.ldb_d(LINE_LEN)
    a.cmpb_i(28)
    a.bcc("input_loop")
    a.ldx_i(LINE_BUF)
    a.abx()
    a.sta_x(0x84)
    a.inc_d(LINE_LEN)
    a.jsr_e("put_char")
    a.lbra("input_loop")

    # Execute typed command line
    a.label("exec_line")
    a.ldb_d(LINE_LEN)
    a.ldx_i(LINE_BUF)
    a.abx()
    a.clr_x(0x84)           # NUL terminate
    a.jsr_e("newline")
    a.tst_d(LINE_LEN)
    a.lbeq("prompt_ok")

    # Match commands by first 2 chars
    a.ldx_i(LINE_BUF)
    a.lda_x(0x84)           # ch0
    a.cmpa_i(ord('H'))      # HELP
    a.beq("cmd_help")
    a.cmpa_i(ord('C'))      # CLS
    a.beq("cmd_cls")
    a.cmpa_i(ord('S'))      # SOUND
    a.beq("cmd_sound")
    a.cmpa_i(ord('D'))      # DEMO
    a.beq("cmd_demo")
    a.cmpa_i(ord('P'))      # PRINT
    a.beq("cmd_print")

    a.ldx_i("str_snerr")
    a.jsr_e("print_str")
    a.lbra("prompt_ok")

    a.label("cmd_help")
    a.ldx_i("str_help")
    a.jsr_e("print_str")
    a.lbra("prompt_ok")

    a.label("cmd_cls")
    a.jsr_e("cls_text")
    a.lbra("prompt_ok")

    a.label("cmd_print")
    # Print everything after first space (or after "PRINT")
    a.ldx_i(LINE_BUF)
    a.label("pr_skip")
    a.lda_x(0x80)           # ,X+
    a.tsta()
    a.beq("pr_done")
    a.cmpa_i(ord(' '))
    a.bne("pr_skip")
    a.label("pr_loop")
    a.lda_x(0x80)
    a.tsta()
    a.beq("pr_done")
    a.cmpa_i(ord('"'))
    a.beq("pr_loop")
    a.jsr_e("put_char")
    a.bra("pr_loop")
    a.label("pr_done")
    a.jsr_e("newline")
    a.lbra("prompt_ok")

    a.label("cmd_sound")
    a.ldy_i("tab_notes")
    a.label("snd_loop")
    a.lda_x(0xA0)           # ,Y+
    a.tsta()
    a.lbeq("prompt_ok")
    a.ldb_i(36)
    a.jsr_e("dac_tone")
    a.bra("snd_loop")

    # DEMO: Animated PMODE 3 4-Color graphics + bouncing box + 6-bit DAC arpeggio!
    a.label("cmd_demo")
    # Switch SAM to V=6 ($0600, F=3) & PIA1 to PMODE 3 (A/G=1, GM=6 -> $E0)
    a.clr_e(0xFFC0); a.clr_e(0xFFC3); a.clr_e(0xFFC5) # V=6
    a.clr_e(0xFFC7); a.clr_e(0xFFC9)                  # F=3 ($0600)
    a.lda_i(0xE0); a.sta_e(0xFF22)

    # Fill 4 colorful horizontal bands across 128x192 (6144 B at $0600-$1DFF)
    a.ldx_i(0x0600)
    a.ldb_i(192)
    a.label("dm_row")
    a.tfr(0x98)             # B -> A
    a.lsra(); a.lsra(); a.lsra(); a.lsra(); a.lsra()
    a.anda_i(3)
    a.ldy_i("tab_fill4")
    a.lda_x(0xA6)           # A,Y
    a.pshs(0x04)            # PSHS B
    a.ldb_i(32)
    a.label("dm_col")
    a.sta_x(0x80)           # ,X+
    a.decb()
    a.bne("dm_col")
    a.puls(0x04)            # PULS B
    a.decb()
    a.bne("dm_row")

    a.lda_i(12); a.sta_d(DEMO_X)
    a.lda_i(40); a.sta_d(DEMO_Y)
    a.lda_i(1);  a.sta_d(DEMO_DX)
    a.lda_i(2);  a.sta_d(DEMO_DY)
    a.clr_d(DEMO_T)

    a.label("dm_loop")
    a.jsr_e("wait_vsync")
    a.inc_d(DEMO_T)
    # Toggle CSS every 64 frames so both authentic MC6847 palettes shine!
    a.lda_d(DEMO_T)
    a.anda_i(0x40)
    a.lsra(); a.lsra(); a.lsra() # bit 3 = CSS
    a.ora_i(0xE0)
    a.sta_e(0xFF22)

    # Erase old 4-byte x 12-line box
    a.lda_i(0x00)
    a.jsr_e("dm_draw_box")

    # Bounce X (2..26 bytes) & Y (8..170)
    a.lda_d(DEMO_X); a.adda_d(DEMO_DX); a.sta_d(DEMO_X)
    a.cmpa_i(2); a.bhi("dm_xhi")
    a.lda_i(1); a.sta_d(DEMO_DX); a.bra("dm_ymv")
    a.label("dm_xhi")
    a.cmpa_i(26); a.bcs("dm_ymv")
    a.lda_i(0xFF); a.sta_d(DEMO_DX)

    a.label("dm_ymv")
    a.lda_d(DEMO_Y); a.adda_d(DEMO_DY); a.sta_d(DEMO_Y)
    a.cmpa_i(8); a.bhi("dm_yhi")
    a.lda_i(2); a.sta_d(DEMO_DY); a.bra("dm_drw")
    a.label("dm_yhi")
    a.cmpa_i(170); a.bcs("dm_drw")
    a.lda_i(0xFE); a.sta_d(DEMO_DY)

    a.label("dm_drw")
    a.lda_i(0xFF)
    a.jsr_e("dm_draw_box")

    # Subtle DAC note every 16 frames
    a.lda_d(DEMO_T)
    a.anda_i(0x0F)
    a.bne("dm_chk")
    a.lda_d(DEMO_T)
    a.lsra(); a.lsra(); a.lsra(); a.lsra()
    a.anda_i(7)
    a.ldy_i("tab_notes")
    a.lda_x(0xA6)           # A,Y
    a.ldb_i(14)
    a.jsr_e("dac_tone")

    a.label("dm_chk")
    # Exit DEMO on any key or joystick fire button
    a.clr_e(0xFF02)
    a.lda_e(0xFF00)
    a.anda_i(0x7F)
    a.cmpa_i(0x7F)
    a.lbeq("dm_loop")

    # Restore Text mode ($0400)
    a.clr_e(0xFFC0); a.clr_e(0xFFC2); a.clr_e(0xFFC4)
    a.clr_e(0xFFC6); a.clr_e(0xFFC9)
    a.clr_e(0xFF22)
    a.jsr_e("cls_text")
    a.lbra("prompt_ok")

    # Helper: fill 4x12 box at (DEMO_X bytes, DEMO_Y) with byte A
    a.label("dm_draw_box")
    a.pshs(0x16)            # A,B,X
    a.sta_d(TMP0)
    a.lda_d(DEMO_Y)
    a.ldb_i(32)
    a.mul()
    a.addd_i(0x0600)
    a.tfr(0x01)             # D -> X
    a.ldb_d(DEMO_X)
    a.abx()
    a.lda_d(TMP0)
    a.ldb_i(12)
    a.label("dmb_r")
    a.sta_x(0x00)
    a.sta_x(0x01)
    a.sta_x(0x02)
    a.sta_x(0x03)
    a.leax(0x88, 32)        # 32,X
    a.decb()
    a.bne("dmb_r")
    a.puls(0x96)            # A,B,X,PC

    # --- Helpers ---
    a.label("wait_vsync")
    a.lda_e(JIFFY + 1)
    a.label("wv_lp")
    a.cmpa_e(JIFFY + 1)
    a.beq("wv_lp")
    a.rts()

    a.label("cls_text")
    a.ldx_i(0x0400)
    a.lda_i(0x60)           # Green space
    a.label("cls_lp")
    a.sta_x(0x80)
    a.cmpx_i(0x0600)
    a.bne("cls_lp")
    a.ldx_i(0x0400)
    a.stx_d(CUR_PTR)
    a.rts()

    a.label("print_str")
    a.lda_x(0x80)
    a.tsta()
    a.beq("ps_done")
    a.cmpa_i(0x0D)
    a.bne("ps_ch")
    a.jsr_e("newline")
    a.bra("print_str")
    a.label("ps_ch")
    a.jsr_e("put_char")
    a.bra("print_str")
    a.label("ps_done")
    a.rts()

    a.label("newline")
    a.pshs(0x16)            # A,B,X
    a.ldd_d(CUR_PTR)
    a.andb_i(0xE0)
    a.addd_i(0x0020)
    a.std_d(CUR_PTR)
    a.cmpa_i(0x06)
    a.bcs("nl_ok")
    a.jsr_e("scroll_up")
    a.label("nl_ok")
    a.puls(0x96)

    a.label("put_char")
    a.pshs(0x16)
    a.ldx_d(CUR_PTR)
    # Convert ASCII A -> CoCo normal dark-on-green screen code
    a.cmpa_i(0x60)
    a.bcs("pc_up")
    a.suba_i(0x20)
    a.label("pc_up")
    a.cmpa_i(0x40)
    a.bcs("pc_lo")
    a.anda_i(0x3F)
    a.ora_i(0x40)
    a.bra("pc_st")
    a.label("pc_lo")
    a.ora_i(0x40)
    a.label("pc_st")
    a.sta_x(0x80)           # ,X+
    a.stx_d(CUR_PTR)
    a.cmpx_i(0x0600)
    a.bcs("pc_done")
    a.jsr_e("scroll_up")
    a.label("pc_done")
    a.puls(0x96)

    a.label("scroll_up")
    a.pshs(0x36)            # A,B,X,Y
    a.ldx_i(0x0400)
    a.ldy_i(0x0420)
    a.label("sc_cp")
    a.lda_x(0xA0)           # ,Y+
    a.sta_x(0x80)           # ,X+
    a.cmpx_i(0x05E0)
    a.bne("sc_cp")
    a.lda_i(0x60)
    a.label("sc_cl")
    a.sta_x(0x80)
    a.cmpx_i(0x0600)
    a.bne("sc_cl")
    a.ldx_i(0x05E0)
    a.stx_d(CUR_PTR)
    a.puls(0xB6)

    # 6-bit DAC square tone: A = half-period delay, B = cycles
    a.label("dac_tone")
    a.pshs(0x16)
    a.sta_d(TMP0)
    a.label("dt_cy")
    a.lda_i(0xD8); a.sta_e(0xFF20)
    a.lda_d(TMP0)
    a.label("dt_w1")
    a.deca(); a.bne("dt_w1")
    a.lda_i(0x28); a.sta_e(0xFF20)
    a.lda_d(TMP0)
    a.label("dt_w2")
    a.deca(); a.bne("dt_w2")
    a.decb()
    a.bne("dt_cy")
    a.lda_i(0x80); a.sta_e(0xFF20)
    a.puls(0x96)

    # Scan CoCo 7x8 keyboard matrix via PIA0 ($FF02 col strobe, $FF00 row read)
    a.label("scan_key")
    a.pshs(0x34)            # B,X,Y
    a.ldb_i(0)              # col = 0..7
    a.lda_i(0xFE)           # col mask
    a.sta_d(TMP0)
    a.label("sk_col")
    a.lda_d(TMP0)
    a.sta_e(0xFF02)
    a.lda_e(0xFF00)
    a.anda_i(0x7F)
    a.cmpa_i(0x7F)
    a.bne("sk_hit")
    a.lda_d(TMP0); a.orcc(0x01); a.rola(); a.sta_d(TMP0)
    a.incb()
    a.cmpb_i(8)
    a.bne("sk_col")
    a.clr_d(LAST_KEY)
    a.clra()
    a.puls(0xB4)            # B,X,Y,PC

    a.label("sk_hit")
    # Find lowest 0 bit in A (row = 0..6)
    a.stb_d(TMP1)           # save col
    a.clrb()                # row = 0
    a.label("sk_bit")
    a.lsra()
    a.bcc("sk_got")
    a.incb()
    a.cmpb_i(7)
    a.bne("sk_bit")
    a.clra()
    a.puls(0xB4)

    a.label("sk_got")
    # idx = row * 8 + col
    a.aslb(); a.aslb(); a.aslb()
    a.addb_d(TMP1)
    a.ldx_i("tab_keys")
    a.abx()
    a.lda_x(0x84)
    a.cmpa_d(LAST_KEY)
    a.bne("sk_new")
    a.clra()
    a.puls(0xB4)
    a.label("sk_new")
    a.sta_d(LAST_KEY)
    a.puls(0xB4)

    # Tables & strings
    a.label("tab_fill4")
    a.db(0x00, 0x55, 0xAA, 0xFF)
    a.label("tab_notes")
    a.db(56, 50, 44, 42, 37, 33, 29, 28, 0)

    # 7x8 CoCo keyboard lookup (row 0..6, col 0..7)
    a.label("tab_keys")
    a.ascii("@ABCDEFG")     # row 0
    a.ascii("HIJKLMNO")     # row 1
    a.ascii("PQRSTUVW")     # row 2
    a.db(ord('X'), ord('Y'), ord('Z'), 0, 0, 0x08, 0, ord(' '))  # row 3
    a.ascii("01234567")     # row 4
    a.ascii("89:;,-./")     # row 5
    a.db(0x0D, 0x0C, 0, 0, 0, 0, 0, 0) # row 6: ENTER, CLEAR, BREAK, ..., SHIFT

    a.label("str_banner")
    a.ascii("TRS-80 COLOR COMPUTER (UCOCO)\r")
    a.ascii("COLOR BASIC 1.0 - 16K RAM\r")
    a.ascii("6809E 0.895MHZ + MC6847 + DAC\r\r")
    a.ascii("CMDS: HELP CLS PRINT SOUND DEMO\r")
    a.ascii("SEL/F12: CARTS, PUBLIC & NET2P\r\r")
    a.db(0)

    a.label("str_ok")
    a.ascii("OK\r")
    a.db(0)

    a.label("str_snerr")
    a.ascii("?SN ERROR\r")
    a.db(0)

    a.label("str_help")
    a.ascii("HELP  - THIS LIST\r")
    a.ascii("CLS   - CLEAR SCREEN\r")
    a.ascii("PRINT - PRINT TEXT\r")
    a.ascii("SOUND - 6-BIT DAC SCALE\r")
    a.ascii("DEMO  - PMODE 3 COLOR DEMO\r")
    a.db(0)

    # Hardware vectors at $AFF0-$AFFF (mirrored to $BFF0-$BFFF -> $FFF0-$FFFF!)
    a.pad_to(0xAFF0, 0xFF)
    a.dw("reset")           # $FFF0 Reserved
    a.dw("reset")           # $FFF2 SWI3
    a.dw("reset")           # $FFF4 SWI2
    a.dw("reset")           # $FFF6 FIRQ
    a.dw("irq_tramp")       # $FFF8 IRQ
    a.dw("reset")           # $FFFA SWI
    a.dw("reset")           # $FFFC NMI
    a.dw("reset")           # $FFFE RESET
    return a.link(4096)


# =========================================================================
# 3. COCODASH.CCC (4 KiB 1P CoCo PMODE 4 NTSC Artifact 4-Color Space Shooter)
#    $0600-$1DFF = 128x192 2bpp Artifact Color (00=Black,01=Blue,10=Orange,11=White)
# =========================================================================
def build_cocodash():
    a = Asm6809(0xC000)

    # Zero-page game state ($0010..$007F)
    TICK      = 0x0010
    RNG       = 0x0011
    STATE     = 0x0012  # 0=title, 1=play, 2=gameover
    SCORE_LO  = 0x0013  # BCD 00..99
    SCORE_HI  = 0x0014  # BCD 00..99
    LIVES     = 0x0015
    INVULN    = 0x0016
    PX        = 0x0017  # player byte-x (2..27, 1 byte = 4 px)
    PY        = 0x0018  # player y (140..176)
    FIRE_CD   = 0x0019
    SFX_ID    = 0x001A  # 0=none, 1=laser, 2=hit, 3=boom
    SFX_T     = 0x001B
    SFX_P     = 0x001C
    T0        = 0x001D
    T1        = 0x001E
    T2        = 0x001F
    # 3 player bullets: (x, y, active) = 9 bytes @ $0020
    BUL       = 0x0020
    # 6 enemies: (x, y, dx, type, active) = 30 bytes @ $0030
    ENM       = 0x0030
    # 8 background stars: (x, y) = 16 bytes @ $0050
    STARS     = 0x0050
    JOY_X     = 0x0060
    JOY_Y     = 0x0061
    JOY_BTN   = 0x0062

    # Entry at $C000
    a.label("start")
    a.orcc(0x50)
    a.lds_i(0x3FFE)
    a.clra(); a.tfr(0x8B)   # DP = 0

    # Configure PIA0 & PIA1 (no IRQ needed; poll VSync $FF03 bit 7 -> fast-forward friendly!)
    a.clr_e(0xFF01); a.clr_e(0xFF03)
    a.clr_e(0xFF00); a.lda_i(0xFF); a.sta_e(0xFF02)
    a.lda_i(0x34); a.sta_e(0xFF01)
    a.lda_i(0x34); a.sta_e(0xFF03) # VSync flag enabled, IRQ masked
    a.lda_i(0xFF); a.sta_e(0xFF02)

    a.clr_e(0xFF21); a.clr_e(0xFF23)
    a.lda_i(0xFC); a.sta_e(0xFF20)
    a.lda_i(0xFA); a.sta_e(0xFF22)
    a.lda_i(0x34); a.sta_e(0xFF21)
    a.lda_i(0x3C); a.sta_e(0xFF23) # DAC sound on!
    a.lda_i(0x80); a.sta_e(0xFF20)

    # SAM V=6, F=3 ($0600..$1DFF) & PIA1 $F8 = RG6 (PMODE 4 NTSC Artifact 4-Color!)
    a.clr_e(0xFFC0); a.clr_e(0xFFC3); a.clr_e(0xFFC5)
    a.clr_e(0xFFC7); a.clr_e(0xFFC9)
    a.clr_e(0xFFCA); a.clr_e(0xFFCC); a.clr_e(0xFFCE); a.clr_e(0xFFD0); a.clr_e(0xFFD2)
    a.lda_i(0xF8); a.sta_e(0xFF22)

    a.lda_i(0x5D); a.sta_d(RNG)
    a.jsr_e("new_game")

    # ---- Main 60 Hz Loop ----
    a.label("main_loop")
    # Wait for 60 Hz VSync ($FF03 bit 7), triggers O(1) idle fast-forward in VM!
    a.label("wait_fs")
    a.lda_e(0xFF03)
    a.bpl("wait_fs")
    a.lda_e(0xFF02)         # clear VSync flag

    a.inc_d(TICK)
    a.jsr_e("play_sfx_frame")
    a.jsr_e("read_input")

    # Clear dynamic sprites before moving
    a.jsr_e("erase_stars")
    a.jsr_e("erase_bullets")
    a.jsr_e("erase_enemies")
    a.lda_d(PX); a.ldb_d(PY); a.ldy_i("spr_blank8"); a.jsr_e("draw_spr2x8")

    # Update stars
    a.jsr_e("update_stars")

    a.lda_d(STATE)
    a.cmpa_i(1)
    a.beq("st_play")
    # Game Over / Title restart on fire!
    a.tst_d(JOY_BTN)
    a.beq("draw_all")
    a.jsr_e("new_game")
    a.bra("draw_all")

    a.label("st_play")
    # Move player horizontally from joystick X (0..63; <22 left, >42 right)
    a.lda_d(JOY_X)
    a.cmpa_i(22)
    a.bcc("chk_rx")
    a.lda_d(PX)
    a.cmpa_i(2)
    a.bls("chk_uy")
    a.dec_d(PX)
    a.bra("chk_uy")
    a.label("chk_rx")
    a.cmpa_i(42)
    a.bcs("chk_uy")
    a.lda_d(PX)
    a.cmpa_i(28)
    a.bcc("chk_uy")
    a.inc_d(PX)

    a.label("chk_uy")
    a.lda_d(JOY_Y)
    a.cmpa_i(22)
    a.bcc("chk_dy")
    a.lda_d(PY)
    a.cmpa_i(120)
    a.bls("chk_fire")
    a.suba_i(2); a.sta_d(PY)
    a.bra("chk_fire")
    a.label("chk_dy")
    a.cmpa_i(42)
    a.bcs("chk_fire")
    a.lda_d(PY)
    a.cmpa_i(176)
    a.bcc("chk_fire")
    a.adda_i(2); a.sta_d(PY)

    a.label("chk_fire")
    a.tst_d(FIRE_CD)
    a.beq("can_fire")
    a.dec_d(FIRE_CD)
    a.bra("upd_ents")
    a.label("can_fire")
    a.tst_d(JOY_BTN)
    a.beq("upd_ents")
    a.jsr_e("spawn_bullet")

    a.label("upd_ents")
    a.tst_d(INVULN)
    a.beq("no_inv")
    a.dec_d(INVULN)
    a.label("no_inv")
    a.jsr_e("update_bullets")
    a.jsr_e("update_enemies")
    a.jsr_e("check_collisions")

    a.label("draw_all")
    a.jsr_e("draw_stars")
    a.jsr_e("draw_bullets")
    a.jsr_e("draw_enemies")

    # Draw player ship (blink when invulnerable)
    a.lda_d(STATE)
    a.cmpa_i(1)
    a.bne("skip_ship")
    a.lda_d(INVULN)
    a.bita_i(0x04)
    a.bne("skip_ship")
    a.lda_d(PX); a.ldb_d(PY); a.ldy_i("spr_ship"); a.jsr_e("draw_spr2x8")
    a.label("skip_ship")

    a.jsr_e("draw_hud")
    a.lbra("main_loop")

    # ---- New Game ----
    a.label("new_game")
    a.jsr_e("clear_screen")
    a.lda_i(1); a.sta_d(STATE)
    a.clr_d(SCORE_LO); a.clr_d(SCORE_HI)
    a.lda_i(3); a.sta_d(LIVES)
    a.lda_i(30); a.sta_d(INVULN)
    a.lda_i(15); a.sta_d(PX)
    a.lda_i(164); a.sta_d(PY)
    a.clr_d(FIRE_CD)
    a.lda_i(1); a.sta_d(SFX_ID); a.lda_i(10); a.sta_d(SFX_T); a.lda_i(22); a.sta_d(SFX_P)

    # Clear bullets
    a.ldx_i(BUL); a.ldb_i(9)
    a.label("ng_b"); a.clr_x(0x80); a.decb(); a.bne("ng_b")

    # Init 6 enemies staggered across screen
    a.ldx_i(ENM); a.ldb_i(0)
    a.label("ng_e")
    a.pshs(0x04)
    a.tfr(0x98)             # B -> A
    a.asla(); a.asla(); a.adda_i(4)
    a.sta_x(0x00)           # x
    a.tfr(0x98); a.asla(); a.asla(); a.asla(); a.asla(); a.adda_i(22)
    a.sta_x(0x01)           # y
    a.lda_i(1); a.bitb_i(1); a.beq("ng_dx"); a.lda_i(0xFF)
    a.label("ng_dx"); a.sta_x(0x02) # dx
    a.tfr(0x98); a.anda_i(1); a.sta_x(0x03) # type
    a.lda_i(1); a.sta_x(0x04)       # active
    a.leax(0x05)
    a.puls(0x04)
    a.incb(); a.cmpb_i(6); a.bne("ng_e")

    # Init 8 stars
    a.ldx_i(STARS); a.ldb_i(8)
    a.label("ng_s")
    a.jsr_e("next_rng"); a.anda_i(31); a.sta_x(0x80)
    a.jsr_e("next_rng"); a.anda_i(127); a.adda_i(20); a.sta_x(0x80)
    a.decb(); a.bne("ng_s")

    # Draw crisp Blue divider line at y=16
    a.ldx_i(0x0600 + 16 * 32)
    a.lda_i(0x55)           # Artifact Blue solid line!
    a.ldb_i(32)
    a.label("ng_ln"); a.sta_x(0x80); a.decb(); a.bne("ng_ln")
    a.rts()

    # ---- Clear 6 KiB Screen ($0600-$1DFF) ----
    a.label("clear_screen")
    a.ldx_i(0x0600)
    a.clra(); a.clrb()
    a.label("cs_lp")
    a.std_x(0x81)           # ,X++
    a.cmpx_i(0x1E00)
    a.bne("cs_lp")
    a.rts()

    # ---- Read CoCo Right Joystick (P1 X/Y via 6-bit DAC comparator) + Fire + Keys ----
    a.label("read_input")
    # Mute DAC briefly while measuring comparator (clear PIA1 CRB bit 3!)
    a.lda_i(0x34); a.sta_e(0xFF23)
    # Right X: PIA0 CRA bit3=0, CRB bit3=0
    a.lda_i(0x34); a.sta_e(0xFF01); a.sta_e(0xFF03)
    a.jsr_e("adc_axis"); a.sta_d(JOY_X)
    # Right Y: PIA0 CRA bit3=1, CRB bit3=0
    a.lda_i(0x3C); a.sta_e(0xFF01)
    a.lda_i(0x34); a.sta_e(0xFF03)
    a.jsr_e("adc_axis"); a.sta_d(JOY_Y)
    # Re-enable 6-bit DAC audio!
    a.lda_i(0x80); a.sta_e(0xFF20)
    a.lda_i(0x3C); a.sta_e(0xFF23)

    # Fire button: PA0 low (joystick button) OR SPACE key (col 7, row 3)
    a.lda_i(0x7F); a.sta_e(0xFF02)
    a.lda_e(0xFF00)
    a.clr_d(JOY_BTN)
    a.bita_i(0x01); a.beq("ri_fire")
    a.bita_i(0x08); a.bne("ri_keys")
    a.label("ri_fire")
    a.lda_i(1); a.sta_d(JOY_BTN)
    a.label("ri_keys")
    # Also allow Arrow keys (col 5=LEFT row3, col 6=RIGHT row3, col 3=UP, col 4=DOWN)
    a.lda_i(0xDF); a.sta_e(0xFF02)
    a.lda_e(0xFF00); a.bita_i(0x08); a.bne("ri_kr")
    a.lda_i(4); a.sta_d(JOY_X)
    a.label("ri_kr")
    a.lda_i(0xBF); a.sta_e(0xFF02)
    a.lda_e(0xFF00); a.bita_i(0x08); a.bne("ri_done")
    a.lda_i(60); a.sta_d(JOY_X)
    a.label("ri_done")
    a.lda_i(0xFF); a.sta_e(0xFF02)
    a.rts()

    # 3-step binary search ADC (gives 0..63 in 3 reads!)
    a.label("adc_axis")
    a.lda_i(32)             # guess = 32
    a.ldb_i(16)             # step = 16
    a.label("adc_lp")
    a.sta_d(T0)
    a.asla(); a.asla()
    a.sta_e(0xFF20)
    a.lda_e(0xFF00)
    a.bmi("adc_hi")
    a.lda_d(T0); a.suba_d(T1) if False else None
    a.stb_d(T1); a.lda_d(T0); a.suba_d(T1)
    a.bra("adc_nx")
    a.label("adc_hi")
    a.stb_d(T1); a.lda_d(T0); a.adda_d(T1)
    a.label("adc_nx")
    a.lsrb()
    a.cmpb_i(2)
    a.bcc("adc_lp")
    a.rts()

    # ---- 6-bit DAC Per-Frame SFX Synthesizer ----
    a.label("play_sfx_frame")
    a.lda_d(SFX_T)
    a.beq("sfx_done")
    a.dec_d(SFX_T)
    a.lda_d(SFX_ID)
    a.cmpa_i(3)
    a.beq("sfx_boom")
    # Laser / Hit pitch sweep (12 half-cycles of clean 6-bit DAC waveform!)
    a.ldb_i(10)
    a.label("sfx_sw")
    a.lda_i(0xE0); a.sta_e(0xFF20)
    a.lda_d(SFX_P)
    a.label("sfx_w1"); a.deca(); a.bne("sfx_w1")
    a.lda_i(0x20); a.sta_e(0xFF20)
    a.lda_d(SFX_P)
    a.label("sfx_w2"); a.deca(); a.bne("sfx_w2")
    a.decb(); a.bne("sfx_sw")
    a.lda_d(SFX_ID); a.cmpa_i(1); a.bne("sfx_up")
    a.inc_d(SFX_P); a.inc_d(SFX_P); a.inc_d(SFX_P)
    a.bra("sfx_mid")
    a.label("sfx_up")
    a.lda_d(SFX_P); a.suba_i(2); a.cmpa_i(8); a.bcc("sfx_up2"); a.lda_i(8)
    a.label("sfx_up2"); a.sta_d(SFX_P)
    a.bra("sfx_mid")

    a.label("sfx_boom")
    # Crunchy 6-bit DAC LFSR explosion noise!
    a.ldb_i(24)
    a.label("sfx_nl")
    a.jsr_e("next_rng")
    a.anda_i(0xFC)
    a.sta_e(0xFF20)
    a.lda_i(14)
    a.label("sfx_nw"); a.deca(); a.bne("sfx_nw")
    a.decb(); a.bne("sfx_nl")

    a.label("sfx_mid")
    a.lda_i(0x80); a.sta_e(0xFF20)
    a.label("sfx_done")
    a.rts()

    # ---- Stars ----
    a.label("erase_stars")
    a.clra(); a.bra("st_com")
    a.label("draw_stars")
    a.lda_i(0x10)           # Blue dot (01)
    a.label("st_com")
    a.sta_d(T0)
    a.ldx_i(STARS); a.ldb_i(8)
    a.label("st_lp")
    a.pshs(0x14)            # B,X
    a.lda_x(0x01)           # y
    a.ldb_i(32); a.mul(); a.addd_i(0x0600)
    a.tfr(0x02)             # D -> Y
    a.ldb_x(0x00)           # x
    a.leay(0xA5)            # B,Y
    a.lda_d(T0)
    a.sta_x(0xA4)           # STA ,Y
    a.puls(0x14)
    a.leax(0x02)
    a.decb(); a.bne("st_lp")
    a.rts()

    a.label("update_stars")
    a.ldx_i(STARS); a.ldb_i(8)
    a.label("us_lp")
    a.lda_x(0x01); a.adda_i(2)
    a.cmpa_i(188); a.bcs("us_ok")
    a.lda_i(19)
    a.jsr_e("next_rng"); a.anda_i(31); a.sta_x(0x00)
    a.lda_i(19)
    a.label("us_ok")
    a.sta_x(0x01)
    a.leax(0x02)
    a.decb(); a.bne("us_lp")
    a.rts()

    # ---- Bullets ----
    a.label("spawn_bullet")
    a.ldx_i(BUL); a.ldb_i(3)
    a.label("sb_lp")
    a.tst_x(0x02)
    a.beq("sb_go")
    a.leax(0x03)
    a.decb(); a.bne("sb_lp")
    a.rts()
    a.label("sb_go")
    a.lda_d(PX); a.sta_x(0x00)
    a.lda_d(PY); a.suba_i(4); a.sta_x(0x01)
    a.lda_i(1); a.sta_x(0x02)
    a.lda_i(9); a.sta_d(FIRE_CD)
    a.lda_i(1); a.sta_d(SFX_ID); a.lda_i(6); a.sta_d(SFX_T); a.lda_i(12); a.sta_d(SFX_P)
    a.rts()

    a.label("erase_bullets")
    a.clra(); a.bra("bl_com")
    a.label("draw_bullets")
    a.lda_i(0x0F)           # Bright White bolt!
    a.label("bl_com")
    a.sta_d(T0)
    a.ldx_i(BUL); a.ldb_i(3)
    a.label("bl_lp")
    a.tst_x(0x02); a.beq("bl_nx")
    a.pshs(0x14)
    a.lda_x(0x01); a.ldb_i(32); a.mul(); a.addd_i(0x0600)
    a.tfr(0x02)
    a.ldb_x(0x00); a.leay(0xA5)
    a.lda_d(T0)
    a.sta_x(0xA4)           # ,Y
    a.sta_x(0xA8, 32)       # 32,Y
    a.sta_x(0xA8, 64)       # 64,Y
    a.sta_x(0xA8, 96)       # 96,Y
    a.puls(0x14)
    a.label("bl_nx")
    a.leax(0x03)
    a.decb(); a.bne("bl_lp")
    a.rts()

    a.label("update_bullets")
    a.ldx_i(BUL); a.ldb_i(3)
    a.label("ub_lp")
    a.tst_x(0x02); a.beq("ub_nx")
    a.lda_x(0x01); a.suba_i(5)
    a.cmpa_i(19); a.bcc("ub_st")
    a.clr_x(0x02); a.bra("ub_nx")
    a.label("ub_st")
    a.sta_x(0x01)
    a.label("ub_nx")
    a.leax(0x03)
    a.decb(); a.bne("ub_lp")
    a.rts()

    # ---- Enemies ----
    a.label("erase_enemies")
    a.lda_i(1); a.sta_d(T2); a.bra("en_com")
    a.label("draw_enemies")
    a.clr_d(T2)
    a.label("en_com")
    a.ldx_i(ENM); a.ldb_i(6)
    a.label("en_lp")
    a.tst_x(0x04); a.beq("en_nx")
    a.pshs(0x14)
    a.tst_d(T2); a.bne("en_bl")
    a.ldy_i("spr_alien1")
    a.tst_x(0x03); a.beq("en_dr")
    a.ldy_i("spr_alien2"); a.bra("en_dr")
    a.label("en_bl")
    a.ldy_i("spr_blank8")
    a.label("en_dr")
    a.lda_x(0x00); a.ldb_x(0x01)
    a.jsr_e("draw_spr2x8")
    a.puls(0x14)
    a.label("en_nx")
    a.leax(0x05)
    a.decb(); a.bne("en_lp")
    a.rts()

    a.label("update_enemies")
    a.ldx_i(ENM); a.ldb_i(6)
    a.label("ue_lp")
    a.tst_x(0x04); a.beq("ue_nx")
    # Move down every tick (or every 2nd tick for smoother pace)
    a.lda_d(TICK); a.bita_i(1); a.bne("ue_x")
    a.lda_x(0x01); a.adda_i(2)
    a.cmpa_i(180); a.bcs("ue_sy")
    # Respawn at top!
    a.jsr_e("next_rng"); a.anda_i(23); a.adda_i(3); a.sta_x(0x00)
    a.lda_i(20)
    a.label("ue_sy"); a.sta_x(0x01)
    a.label("ue_x")
    a.lda_d(TICK); a.anda_i(7); a.bne("ue_nx")
    a.lda_x(0x00); a.adda_x(0x02)
    a.cmpa_i(2); a.bhi("ue_xh")
    a.lda_i(1); a.sta_x(0x02); a.lda_i(2); a.bra("ue_sx")
    a.label("ue_xh")
    a.cmpa_i(28); a.bcs("ue_sx")
    a.lda_i(0xFF); a.sta_x(0x02); a.lda_i(27)
    a.label("ue_sx"); a.sta_x(0x00)
    a.label("ue_nx")
    a.leax(0x05)
    a.decb(); a.bne("ue_lp")
    a.rts()

    # ---- Collisions (Bullet-Enemy & Enemy-Player) ----
    a.label("check_collisions")
    a.ldx_i(ENM); a.lda_i(6); a.sta_d(T2)
    a.label("cc_el")
    a.tst_x(0x04); a.lbeq("cc_enx")

    # Check 3 bullets against enemy X
    a.ldy_i(BUL); a.ldb_i(3)
    a.label("cc_bl")
    a.tst_x(0xA8, 2); a.beq("cc_bnx") # 2,Y active?
    a.lda_x(0xA4)           # bul.x
    a.suba_x(0x00)          # - enm.x
    a.adda_i(1); a.cmpa_i(3); a.bcc("cc_bnx")
    a.lda_x(0xA8, 1)        # bul.y
    a.suba_x(0x01)          # - enm.y
    a.adda_i(4); a.cmpa_i(12); a.bcc("cc_bnx")
    # HIT!!
    a.clr_x(0xA8, 2)        # deactivate bullet
    # Respawn enemy at top
    a.jsr_e("next_rng"); a.anda_i(23); a.adda_i(3); a.sta_x(0x00)
    a.lda_i(20); a.sta_x(0x01)
    # Add 10 points (BCD)
    a.lda_d(SCORE_LO); a.adda_i(0x10); a.sta_d(SCORE_LO)
    a.cmpa_i(0xA0); a.bcs("cc_sfx")
    a.suba_i(0xA0); a.sta_d(SCORE_LO)
    a.lda_d(SCORE_HI); a.adda_i(1); a.sta_d(SCORE_HI)
    a.label("cc_sfx")
    a.lda_i(2); a.sta_d(SFX_ID); a.lda_i(7); a.sta_d(SFX_T); a.lda_i(28); a.sta_d(SFX_P)
    a.bra("cc_enx")
    a.label("cc_bnx")
    a.leay(0x23)            # 3,Y
    a.decb(); a.bne("cc_bl")

    # Check enemy vs player (if not invulnerable)
    a.tst_d(INVULN); a.bne("cc_enx")
    a.lda_d(PX); a.suba_x(0x00); a.adda_i(1); a.cmpa_i(3); a.bcc("cc_enx")
    a.lda_d(PY); a.suba_x(0x01); a.adda_i(6); a.cmpa_i(13); a.bcc("cc_enx")
    # Player hit!
    a.lda_i(3); a.sta_d(SFX_ID); a.lda_i(14); a.sta_d(SFX_T)
    a.lda_i(60); a.sta_d(INVULN)
    a.jsr_e("next_rng"); a.anda_i(23); a.adda_i(3); a.sta_x(0x00)
    a.lda_i(20); a.sta_x(0x01)
    a.dec_d(LIVES)
    a.bne("cc_enx")
    a.lda_i(2); a.sta_d(STATE) # Game Over!

    a.label("cc_enx")
    a.leax(0x05)
    a.dec_d(T2); a.lbne("cc_el")
    a.rts()

    # ---- Draw 2-byte (8px) x 8-row sprite Y at (A=byte_x, B=y) ----
    a.label("draw_spr2x8")
    a.pshs(0x36)            # A,B,X,Y
    a.sta_d(T0)
    a.lda_i(32); a.mul(); a.addd_i(0x0600)
    a.tfr(0x01)             # D -> X
    a.ldb_d(T0); a.abx()
    a.ldb_i(8)
    a.label("ds_lp")
    a.lda_x(0xA0); a.sta_x(0x00)
    a.lda_x(0xA0); a.sta_x(0x01)
    a.leax(0x88, 32)
    a.decb(); a.bne("ds_lp")
    a.puls(0xB6)

    # ---- Draw 4-digit BCD score + lives HUD at y=4 ----
    a.label("draw_hud")
    # Score 4 digits at x=2,4,6,8 bytes
    a.lda_d(SCORE_HI); a.lsra(); a.lsra(); a.lsra(); a.lsra(); a.ldb_i(2); a.jsr_e("draw_digit")
    a.lda_d(SCORE_HI); a.anda_i(0x0F); a.ldb_i(4); a.jsr_e("draw_digit")
    a.lda_d(SCORE_LO); a.lsra(); a.lsra(); a.lsra(); a.lsra(); a.ldb_i(6); a.jsr_e("draw_digit")
    a.lda_d(SCORE_LO); a.anda_i(0x0F); a.ldb_i(8); a.jsr_e("draw_digit")
    # Lives pips at x=24,26,28
    a.ldb_i(0)
    a.label("dh_lv")
    a.pshs(0x04)
    a.tfr(0x98); a.asla(); a.adda_i(24)
    a.ldy_i("spr_life_off")
    a.cmpb_d(LIVES); a.bcc("dh_dr")
    a.ldy_i("spr_life_on")
    a.label("dh_dr")
    a.ldb_i(4); a.jsr_e("draw_spr2x8")
    a.puls(0x04)
    a.incb(); a.cmpb_i(3); a.bne("dh_lv")
    a.rts()

    # Draw 4x5 digit A (0..9) in White (11) at byte column B, y=5
    a.label("draw_digit")
    a.pshs(0x36)
    a.ldb_i(5); a.mul()     # D = digit * 5
    a.ldy_i("font_digits"); a.leay(0xAB) # D,Y
    a.lda_x(0xE1) if False else None
    # Reload B from stack (S+1) -> simpler: pass byte_x in T0
    a.puls(0x36)
    a.pshs(0x36)
    a.stb_d(T0)
    a.ldb_i(5); a.mul()
    a.ldy_i("font_digits"); a.leay(0xAB)
    a.ldx_i(0x0600 + 5 * 32)
    a.ldb_d(T0); a.abx()
    a.ldb_i(5)
    a.label("dd_lp")
    a.lda_x(0xA0)           # 4-bit row in high nibble (bits 3..0)
    a.pshs(0x04)
    # Expand 4 bits -> 1 byte (each bit -> 2 bits '11' White!) via LUT
    a.anda_i(0x0F)
    a.ldu_i("tab_exp2")
    a.lda_x(0xC6)           # A,U
    a.sta_x(0x00)
    a.sta_x(0x88, 32)       # 2x height (10px tall, crisp!)
    a.leax(0x88, 64)
    a.puls(0x04)
    a.decb(); a.bne("dd_lp")
    a.puls(0xB6)

    # ---- PRNG ----
    a.label("next_rng")
    a.lda_d(RNG)
    a.asla(); a.bcc("rn_ok"); a.eora_i(0x1D)
    a.label("rn_ok")
    a.sta_d(RNG)
    a.rts()

    # ---- Sprites (2 bytes = 8 artifact pixels wide x 8 rows) ----
    # Color bits: 00=Black, 01=Sky Blue, 10=Orange, 11=White
    def pack8(rows):
        m = {'.': 0, 'B': 1, 'O': 2, 'W': 3}
        out = []
        for r in rows:
            assert len(r) == 8
            b0 = (m[r[0]]<<6)|(m[r[1]]<<4)|(m[r[2]]<<2)|m[r[3]]
            b1 = (m[r[4]]<<6)|(m[r[5]]<<4)|(m[r[6]]<<2)|m[r[7]]
            out.extend([b0, b1])
        return out

    a.label("spr_blank8")
    a.db(*([0] * 16))

    a.label("spr_ship")
    a.db(*pack8([
        "...WW...",
        "...WW...",
        "..BWWB..",
        ".BWWWWB.",
        "BWWWWWWB",
        "WWBWWBWW",
        "W..OO..W",
        "...OO...",
    ]))

    a.label("spr_alien1")
    a.db(*pack8([
        "..OOOO..",
        ".OOWWOO.",
        "OOWOOWOO",
        "OOOOOOOO",
        ".OOBBOO.",
        "..O..O..",
        ".O....O.",
        "........",
    ]))

    a.label("spr_alien2")
    a.db(*pack8([
        ".O....O.",
        "..OOOO..",
        ".OWWWWO.",
        "OOWOOWOO",
        "OOOOOOOO",
        ".O.OO.O.",
        "O......O",
        "........",
    ]))

    a.label("spr_life_on")
    a.db(*pack8([
        "...WW...",
        "..BWWB..",
        ".WWWWWW.",
        "W..OO..W",
        "........",
        "........",
        "........",
        "........",
    ]))

    a.label("spr_life_off")
    a.db(*([0] * 16))

    a.label("tab_exp2")
    for n in range(16):
        v = 0
        for bi in range(4):
            if n & (1 << (3 - bi)):
                v |= (3 << (6 - bi * 2))
        a.db(v)

    a.label("font_digits")
    digs = [
        [0b1110,0b1010,0b1010,0b1010,0b1110], # 0
        [0b0100,0b1100,0b0100,0b0100,0b1110], # 1
        [0b1110,0b0010,0b1110,0b1000,0b1110], # 2
        [0b1110,0b0010,0b1110,0b0010,0b1110], # 3
        [0b1010,0b1010,0b1110,0b0010,0b0010], # 4
        [0b1110,0b1000,0b1110,0b0010,0b1110], # 5
        [0b1110,0b1000,0b1110,0b1010,0b1110], # 6
        [0b1110,0b0010,0b0100,0b0100,0b0100], # 7
        [0b1110,0b1010,0b1110,0b1010,0b1110], # 8
        [0b1110,0b1010,0b1110,0b0010,0b1110], # 9
    ]
    for d in digs:
        a.db(*d)

    return a.link(4096)


# =========================================================================
# 4. COCOPONG.CCC (4 KiB 2P CoCo PMODE 3 4-Color Arena Pong / Netplay Duel)
#    $0600-$1DFF = 128x192 4-Color (00=Green, 01=Yellow, 10=Blue, 11=Red)
#    P1 = Right Joystick (Yellow left paddle), P2 = Left Joystick (Red right paddle,
#    auto-AI until P2 moves stick or presses fire!)
# =========================================================================
def build_cocopong():
    a = Asm6809(0xC000)

    TICK    = 0x0010
    P1_Y    = 0x0011  # 26..154
    P2_Y    = 0x0012  # 26..154
    P2_HUM  = 0x0013  # 0=AI, 1=Human 2P!
    BX      = 0x0014  # ball byte-x (2..29) -> subpixel BX_SUB
    BY      = 0x0015  # ball y (24..180)
    BDX     = 0x0016  # signed (-1 or +1 byte per 2 frames)
    BDY     = 0x0017  # signed (-2..+2)
    S1      = 0x0018  # 0..9
    S2      = 0x0019  # 0..9
    SERVE   = 0x001A  # countdown frames before serve
    SFX_T   = 0x001B
    SFX_P   = 0x001C
    T0      = 0x001D
    T1      = 0x001E
    J1_Y    = 0x0020
    J2_Y    = 0x0021
    BTN1    = 0x0022
    BTN2    = 0x0023
    OLD_P1  = 0x0024
    OLD_P2  = 0x0025
    OLD_BX  = 0x0026
    OLD_BY  = 0x0027

    a.label("start")
    a.orcc(0x50)
    a.lds_i(0x3FFE)
    a.clra(); a.tfr(0x8B)

    # Setup PIA0 & PIA1
    a.clr_e(0xFF01); a.clr_e(0xFF03)
    a.clr_e(0xFF00); a.lda_i(0xFF); a.sta_e(0xFF02)
    a.lda_i(0x34); a.sta_e(0xFF01); a.sta_e(0xFF03)
    a.lda_i(0xFF); a.sta_e(0xFF02)

    a.clr_e(0xFF21); a.clr_e(0xFF23)
    a.lda_i(0xFC); a.sta_e(0xFF20)
    a.lda_i(0xFA); a.sta_e(0xFF22)
    a.lda_i(0x34); a.sta_e(0xFF21)
    a.lda_i(0x3C); a.sta_e(0xFF23)
    a.lda_i(0x80); a.sta_e(0xFF20)

    # SAM V=6, F=3 ($0600..$1DFF) & PIA1 $E0 = CG6 (PMODE 3: Green/Yellow/Blue/Red!)
    a.clr_e(0xFFC0); a.clr_e(0xFFC3); a.clr_e(0xFFC5)
    a.clr_e(0xFFC7); a.clr_e(0xFFC9)
    a.clr_e(0xFFCA); a.clr_e(0xFFCC); a.clr_e(0xFFCE); a.clr_e(0xFFD0); a.clr_e(0xFFD2)
    a.lda_i(0xE0); a.sta_e(0xFF22)

    a.jsr_e("reset_match")

    # ---- Main 60 Hz Loop ----
    a.label("main_loop")
    a.label("wait_fs")
    a.lda_e(0xFF03)
    a.bpl("wait_fs")
    a.lda_e(0xFF02)

    a.inc_d(TICK)
    a.jsr_e("play_sfx")
    a.jsr_e("read_joys")

    # Save old positions & erase ball/paddles
    a.lda_d(P1_Y); a.sta_d(OLD_P1)
    a.lda_d(P2_Y); a.sta_d(OLD_P2)
    a.lda_d(BX);   a.sta_d(OLD_BX)
    a.lda_d(BY);   a.sta_d(OLD_BY)

    # Move P1 paddle (J1_Y: <22 up, >42 down)
    a.lda_d(J1_Y)
    a.cmpa_i(22); a.bcc("p1_dn")
    a.lda_d(P1_Y); a.suba_i(3); a.cmpa_i(24); a.bcc("p1_sv"); a.lda_i(24); a.bra("p1_sv")
    a.label("p1_dn")
    a.cmpa_i(42); a.bcs("p2_mv")
    a.lda_d(P1_Y); a.adda_i(3); a.cmpa_i(156); a.bls("p1_sv"); a.lda_i(156)
    a.label("p1_sv"); a.sta_d(P1_Y)

    # Move P2 paddle: auto-switch to human if P2 moves off-center or presses fire!
    a.label("p2_mv")
    a.lda_d(J2_Y)
    a.cmpa_i(20); a.bcs("p2_is_h")
    a.cmpa_i(44); a.bcc("p2_is_h")
    a.tst_d(BTN2); a.beq("p2_chk_h")
    a.label("p2_is_h")
    a.lda_i(1); a.sta_d(P2_HUM)
    a.label("p2_chk_h")
    a.tst_d(P2_HUM); a.beq("p2_ai")
    # Human P2
    a.lda_d(J2_Y)
    a.cmpa_i(22); a.bcc("p2_dn")
    a.lda_d(P2_Y); a.suba_i(3); a.cmpa_i(24); a.bcc("p2_sv"); a.lda_i(24); a.bra("p2_sv")
    a.label("p2_dn")
    a.cmpa_i(42); a.bcs("upd_ball")
    a.lda_d(P2_Y); a.adda_i(3); a.cmpa_i(156); a.bls("p2_sv"); a.lda_i(156)
    a.bra("p2_sv")

    a.label("p2_ai")
    # Smart AI tracks ball Y with a slight delay so human can beat it!
    a.lda_d(P2_Y); a.adda_i(12)
    a.cmpa_d(BY); a.bcs("ai_dn")
    a.lda_d(P2_Y); a.suba_i(2); a.cmpa_i(24); a.bcc("p2_sv"); a.lda_i(24); a.bra("p2_sv")
    a.label("ai_dn")
    a.lda_d(P2_Y); a.adda_i(2); a.cmpa_i(156); a.bls("p2_sv"); a.lda_i(156)
    a.label("p2_sv"); a.sta_d(P2_Y)

    # ---- Ball Physics ----
    a.label("upd_ball")
    a.tst_d(SERVE); a.beq("ub_go")
    a.dec_d(SERVE)
    a.lbra("render_frame")
    a.label("ub_go")

    # Move ball X every 2nd tick (or every tick if either fire button boosted!)
    a.lda_d(TICK); a.bita_i(1); a.bne("ub_y")
    a.lda_d(BX); a.adda_d(BDX); a.sta_d(BX)

    # Check Left Paddle (x == 3)
    a.cmpa_i(3); a.bne("chk_rp")
    a.lda_d(BY); a.suba_d(P1_Y)
    a.adda_i(4); a.cmpa_i(32); a.bcc("chk_rp")
    a.lda_i(1); a.sta_d(BDX)
    a.lda_i(4); a.sta_d(BX)
    a.lda_i(6); a.sta_d(SFX_T); a.lda_i(22); a.sta_d(SFX_P)
    a.bra("ub_y")

    # Check Right Paddle (x == 28)
    a.label("chk_rp")
    a.lda_d(BX); a.cmpa_i(28); a.bne("chk_goal")
    a.lda_d(BY); a.suba_d(P2_Y)
    a.adda_i(4); a.cmpa_i(32); a.bcc("chk_goal")
    a.lda_i(0xFF); a.sta_d(BDX)
    a.lda_i(27); a.sta_d(BX)
    a.lda_i(6); a.sta_d(SFX_T); a.lda_i(30); a.sta_d(SFX_P)
    a.bra("ub_y")

    # Goals!
    a.label("chk_goal")
    a.lda_d(BX)
    a.cmpa_i(1); a.bhi("chk_g2")
    # P2 scores!
    a.inc_d(S2)
    a.lda_i(1); a.sta_d(BDX)
    a.jsr_e("on_goal"); a.lbra("render_frame")
    a.label("chk_g2")
    a.cmpa_i(30); a.bcs("ub_y")
    # P1 scores!
    a.inc_d(S1)
    a.lda_i(0xFF); a.sta_d(BDX)
    a.jsr_e("on_goal"); a.lbra("render_frame")

    a.label("ub_y")
    a.lda_d(BY); a.adda_d(BDY); a.sta_d(BY)
    a.cmpa_i(24); a.bcc("ub_ybot")
    a.lda_i(24); a.sta_d(BY)
    a.lda_d(BDY); a.nega(); a.sta_d(BDY)
    a.lda_i(4); a.sta_d(SFX_T); a.lda_i(44); a.sta_d(SFX_P)
    a.bra("render_frame")
    a.label("ub_ybot")
    a.cmpa_i(180); a.bcs("render_frame")
    a.lda_i(179); a.sta_d(BY)
    a.lda_d(BDY); a.nega(); a.sta_d(BDY)
    a.lda_i(4); a.sta_d(SFX_T); a.lda_i(44); a.sta_d(SFX_P)

    # ---- Render Changed Objects ----
    a.label("render_frame")
    # Erase old ball & redraw center net if needed
    a.lda_d(OLD_BX); a.ldb_d(OLD_BY); a.ldu_i(0x0000); a.jsr_e("draw_ball")
    a.jsr_e("draw_net")
    # Erase & draw P1 paddle (col 2, Yellow = 0x55)
    a.lda_d(OLD_P1); a.cmpa_d(P1_Y); a.beq("rf_p2")
    a.ldb_i(2); a.ldu_i(0x0000); a.jsr_e("draw_paddle")
    a.lda_d(P1_Y); a.ldb_i(2); a.ldu_i(0x5555); a.jsr_e("draw_paddle")
    a.label("rf_p2")
    # Erase & draw P2 paddle (col 29, Red = 0xFF)
    a.lda_d(OLD_P2); a.cmpa_d(P2_Y); a.beq("rf_bl")
    a.ldb_i(29); a.ldu_i(0x0000); a.jsr_e("draw_paddle")
    a.lda_d(P2_Y); a.ldb_i(29); a.ldu_i(0xFFFF); a.jsr_e("draw_paddle")
    a.label("rf_bl")
    # Draw ball (Yellow = 0x55)
    a.lda_d(BX); a.ldb_d(BY); a.ldu_i(0x5555); a.jsr_e("draw_ball")
    a.lbra("main_loop")

    # ---- Goal & Match Reset ----
    a.label("on_goal")
    a.lda_i(14); a.sta_d(SFX_T); a.lda_i(18); a.sta_d(SFX_P)
    a.lda_d(S1); a.cmpa_i(10); a.bcs("og_c2"); a.clr_d(S1); a.clr_d(S2)
    a.label("og_c2")
    a.lda_d(S2); a.cmpa_i(10); a.bcs("og_ok"); a.clr_d(S1); a.clr_d(S2)
    a.label("og_ok")
    a.lda_i(15); a.sta_d(BX)
    a.lda_i(100); a.sta_d(BY)
    a.lda_i(24); a.sta_d(SERVE)
    a.jsr_e("draw_scores")
    a.rts()

    a.label("reset_match")
    # Clear 6 KiB PMODE 3 screen to Green (0x00)
    a.ldx_i(0x0600); a.clra(); a.clrb()
    a.label("rm_cl"); a.std_x(0x81); a.cmpx_i(0x1E00); a.bne("rm_cl")
    # Draw top (y=20..21) & bottom (y=186..187) Blue (0xAA) court borders
    a.ldx_i(0x0600 + 20 * 32); a.lda_i(0xAA); a.ldb_i(64)
    a.label("rm_tb"); a.sta_x(0x80); a.decb(); a.bne("rm_tb")
    a.ldx_i(0x0600 + 186 * 32); a.lda_i(0xAA); a.ldb_i(64)
    a.label("rm_bb"); a.sta_x(0x80); a.decb(); a.bne("rm_bb")

    a.lda_i(90); a.sta_d(P1_Y); a.sta_d(P2_Y)
    a.clr_d(P2_HUM)
    a.lda_i(15); a.sta_d(BX); a.lda_i(100); a.sta_d(BY)
    a.lda_i(1); a.sta_d(BDX); a.lda_i(2); a.sta_d(BDY)
    a.clr_d(S1); a.clr_d(S2)
    a.lda_i(15); a.sta_d(SERVE)
    a.lda_i(10); a.sta_d(SFX_T); a.lda_i(26); a.sta_d(SFX_P)

    # Initial draw of paddles, net & scores
    a.lda_d(P1_Y); a.ldb_i(2); a.ldu_i(0x5555); a.jsr_e("draw_paddle")
    a.lda_d(P2_Y); a.ldb_i(29); a.ldu_i(0xFFFF); a.jsr_e("draw_paddle")
    a.jsr_e("draw_net")
    a.jsr_e("draw_scores")
    a.rts()

    # Draw dashed Blue center net at byte x=16
    a.label("draw_net")
    a.ldx_i(0x0600 + 24 * 32 + 16)
    a.ldb_i(20)
    a.label("dn_lp")
    a.lda_i(0x28)           # Blue center stripe (00 10 10 00)
    a.sta_x(0x00); a.sta_x(0x88, 32); a.sta_x(0x88, 64); a.sta_x(0x88, 96)
    a.leax(0x89, 0x01, 0x00) # +256 (8 rows)
    a.decb(); a.bne("dn_lp")
    a.rts()

    # Draw 1-byte x 26-row paddle at y=A, col=B, color=U_hi
    a.label("draw_paddle")
    a.pshs(0x36)
    a.stb_d(T0)
    a.ldb_i(32); a.mul(); a.addd_i(0x0600)
    a.tfr(0x01); a.ldb_d(T0); a.abx()
    a.tfr(0x30)             # U -> D (color byte in A)
    a.ldb_i(26)
    a.label("dp_lp")
    a.sta_x(0x00)
    a.leax(0x88, 32)
    a.decb(); a.bne("dp_lp")
    a.puls(0xB6)

    # Draw 1-byte (4px) x 5-row ball at x=A, y=B, color=U_hi
    a.label("draw_ball")
    a.pshs(0x36)
    a.sta_d(T0)
    a.lda_i(32); a.mul(); a.addd_i(0x0600)
    a.tfr(0x01); a.ldb_d(T0); a.abx()
    a.tfr(0x30)
    a.ldb_i(5)
    a.label("db_lp")
    a.sta_x(0x00)
    a.leax(0x88, 32)
    a.decb(); a.bne("db_lp")
    a.puls(0xB6)

    # Draw P1 (Yellow, col 10) & P2 (Red, col 20) scores at y=5
    a.label("draw_scores")
    a.lda_d(S1); a.ldb_i(10); a.ldu_i(0x5555); a.jsr_e("draw_big_dig")
    a.lda_d(S2); a.ldb_i(20); a.ldu_i(0xFFFF); a.jsr_e("draw_big_dig")
    a.rts()

    a.label("draw_big_dig")
    a.pshs(0x36)
    a.stb_d(T0)
    a.tfr(0x30); a.sta_d(T1) # color mask (0x55 Yellow or 0xFF Red)
    # Reload digit A from stack (S+0)
    a.lda_x(0xE4)            # ,S
    a.ldb_i(5); a.mul()
    a.ldy_i("font_digits"); a.leay(0xAB)
    a.ldx_i(0x0600 + 5 * 32)
    a.ldb_d(T0); a.abx()
    a.ldb_i(5)
    a.label("dbd_lp")
    a.lda_x(0xA0); a.anda_i(0x0F)
    a.pshs(0x04)
    a.ldu_i("tab_exp2"); a.lda_x(0xC6)
    a.anda_d(T1)
    a.sta_x(0x00); a.sta_x(0x88, 32)
    a.leax(0x88, 64)
    a.puls(0x04)
    a.decb(); a.bne("dbd_lp")
    a.puls(0xB6)

    # Read Right Y (P1) & Left Y (P2) via PIA0/PIA1 comparator + fire buttons
    a.label("read_joys")
    a.lda_i(0x34); a.sta_e(0xFF23) # mute DAC during comparator read
    # P1 Right Y: sel=1 (CRA bit3=1, CRB bit3=0)
    a.lda_i(0x3C); a.sta_e(0xFF01)
    a.lda_i(0x34); a.sta_e(0xFF03)
    a.jsr_e("adc_axis"); a.sta_d(J1_Y)
    # P2 Left Y: sel=3 (CRA bit3=1, CRB bit3=1)
    a.lda_i(0x3C); a.sta_e(0xFF01); a.sta_e(0xFF03)
    a.jsr_e("adc_axis"); a.sta_d(J2_Y)
    # Restore audio & normal PIA0
    a.lda_i(0x34); a.sta_e(0xFF01); a.sta_e(0xFF03)
    a.lda_i(0x80); a.sta_e(0xFF20)
    a.lda_i(0x3C); a.sta_e(0xFF23)

    a.lda_i(0xFF); a.sta_e(0xFF02)
    a.lda_e(0xFF00)
    a.clr_d(BTN1); a.clr_d(BTN2)
    a.bita_i(0x01); a.bne("rj_b2"); a.inc_d(BTN1)
    a.label("rj_b2")
    a.bita_i(0x02); a.bne("rj_dn"); a.inc_d(BTN2)
    a.label("rj_dn")
    a.rts()

    a.label("adc_axis")
    a.lda_i(32); a.ldb_i(16)
    a.label("ad_lp")
    a.sta_d(T0); a.asla(); a.asla(); a.sta_e(0xFF20)
    a.lda_e(0xFF00); a.bmi("ad_hi")
    a.stb_d(T1); a.lda_d(T0); a.suba_d(T1); a.bra("ad_nx")
    a.label("ad_hi")
    a.stb_d(T1); a.lda_d(T0); a.adda_d(T1)
    a.label("ad_nx")
    a.lsrb(); a.cmpb_i(2); a.bcc("ad_lp")
    a.rts()

    a.label("play_sfx")
    a.lda_d(SFX_T); a.beq("psx_dn")
    a.dec_d(SFX_T)
    a.ldb_i(10)
    a.label("psx_lp")
    a.lda_i(0xDC); a.sta_e(0xFF20)
    a.lda_d(SFX_P)
    a.label("psx_w1"); a.deca(); a.bne("psx_w1")
    a.lda_i(0x24); a.sta_e(0xFF20)
    a.lda_d(SFX_P)
    a.label("psx_w2"); a.deca(); a.bne("psx_w2")
    a.decb(); a.bne("psx_lp")
    a.lda_i(0x80); a.sta_e(0xFF20)
    a.label("psx_dn")
    a.rts()

    a.label("tab_exp2")
    for n in range(16):
        v = 0
        for bi in range(4):
            if n & (1 << (3 - bi)):
                v |= (3 << (6 - bi * 2))
        a.db(v)

    a.label("font_digits")
    digs = [
        [0b1110,0b1010,0b1010,0b1010,0b1110],
        [0b0100,0b1100,0b0100,0b0100,0b1110],
        [0b1110,0b0010,0b1110,0b1000,0b1110],
        [0b1110,0b0010,0b1110,0b0010,0b1110],
        [0b1010,0b1010,0b1110,0b0010,0b0010],
        [0b1110,0b1000,0b1110,0b0010,0b1110],
        [0b1110,0b1000,0b1110,0b1010,0b1110],
        [0b1110,0b0010,0b0100,0b0100,0b0100],
        [0b1110,0b1010,0b1110,0b1010,0b1110],
        [0b1110,0b1010,0b1110,0b0010,0b1110],
    ]
    for d in digs:
        a.db(*d)

    return a.link(4096)


def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i:i+16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def main():
    root = pathlib.Path(__file__).resolve().parent.parent
    font = build_mc6847_font()
    bios = build_coco_bios()
    dash = build_cocodash()
    pong = build_cocopong()

    hdr = (
        "/* Auto-generated by tools/gen_ucoco_assets.py — do not edit. */\n"
        "#pragma once\n"
        "#ifdef __AVR__\n"
        "#include <avr/pgmspace.h>\n"
        "#else\n"
        "#ifndef PROGMEM\n"
        "#define PROGMEM\n"
        "#endif\n"
        "#endif\n"
        "#include <stdint.h>\n\n"
        + fmt_c_array("coco_mc6847_font", font) + "\n\n"
        + fmt_c_array("coco_bios_rom", bios) + "\n"
    )
    (root / "coco_bios_gen.h").write_text(hdr)
    (root / "default" / "COCODASH.CCC").write_bytes(dash)
    (root / "default" / "COCOPONG.CCC").write_bytes(pong)
    print(f"Generated coco_bios_gen.h (font={len(font)}B, bios={len(bios)}B), "
          f"COCODASH.CCC ({len(dash)}B), COCOPONG.CCC ({len(pong)}B)")


if __name__ == "__main__":
    main()
