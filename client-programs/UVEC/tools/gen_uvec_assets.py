#!/usr/bin/env python3
"""
Clean-room Motorola 6809 macro assembler & asset generator for UVEC (GCE Vectrex):
  1. vec_bios_gen.h  - 4 KiB Clean-Room Open Vectrex Mini-BIOS ($F000-$FFFF)
                       implementing standard Vectrex Exec entry points so carts run
                       out-of-the-box without requiring the copyrighted GCE Exec ROM.
  2. ASTEROID.VEC    - 4 KiB 1P Vector Asteroids / Mine Storm homebrew (standard Exec calls!)
  3. VECDUEL.VEC     - 4 KiB 2P Vector Space Duel homebrew (standard Exec calls, 2P netplay!)
"""
import math, pathlib

class Asm6809:
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (offset, kind, label, pc_after)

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
        for o in ops: self.db(o)
        self.fixups.append((len(self.buf), "rel16", target, self.pc + 2))
        self.dw(0)

    def _emit_abs(self, ops, addr):
        for o in ops: self.db(o)
        self.dw(addr)

    # Inherent
    def nop(self): self.db(0x12)
    def sex(self): self.db(0x1D)
    def abx(self): self.db(0x3A)
    def mul(self): self.db(0x3D)
    def rts(self): self.db(0x39)
    def rti(self): self.db(0x3B)
    def swi(self): self.db(0x3F)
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
    def exg(self, pb): self.db(0x1E, pb)
    def pshs(self, m): self.db(0x34, m)
    def puls(self, m): self.db(0x35, m)
    def pshu(self, m): self.db(0x36, m)
    def pulu(self, m): self.db(0x37, m)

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

    # Direct page (dp)
    def lda_d(self, a): self.db(0x96, a & 0xFF)
    def ldb_d(self, a): self.db(0xD6, a & 0xFF)
    def ldd_d(self, a): self.db(0xDC, a & 0xFF)
    def sta_d(self, a): self.db(0x97, a & 0xFF)
    def stb_d(self, a): self.db(0xD7, a & 0xFF)
    def std_d(self, a): self.db(0xDD, a & 0xFF)
    def clr_d(self, a): self.db(0x0F, a & 0xFF)
    def inc_d(self, a): self.db(0x0C, a & 0xFF)
    def dec_d(self, a): self.db(0x0A, a & 0xFF)
    def tst_d(self, a): self.db(0x0D, a & 0xFF)
    def bitb_d(self, a): self.db(0xD5, a & 0xFF)
    def bita_d(self, a): self.db(0x95, a & 0xFF)

    # Extended (16-bit absolute)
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

    # Indexed (postbyte + optional offset)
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
    def andb_x(self, pb, *extra): self.db(0xE4, pb, *extra)
    def inc_x(self, pb, *extra): self.db(0x6C, pb, *extra)
    def dec_x(self, pb, *extra): self.db(0x6A, pb, *extra)
    def clr_x(self, pb, *extra): self.db(0x6F, pb, *extra)
    def tst_x(self, pb, *extra): self.db(0x6D, pb, *extra)
    def leax(self, pb, *extra): self.db(0x30, pb, *extra)
    def leay(self, pb, *extra): self.db(0x31, pb, *extra)
    def leau(self, pb, *extra): self.db(0x33, pb, *extra)
    def jmp_x(self, pb, *extra): self.db(0x6E, pb, *extra)

    # Branches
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
    def lbra(self, t): self._emit_rel16([0x16], t)
    def lbsr(self, t): self._emit_rel16([0x17], t)
    def lbne(self, t): self._emit_rel16([0x10, 0x26], t)
    def lbeq(self, t): self._emit_rel16([0x10, 0x27], t)
    def lbge(self, t): self._emit_rel16([0x10, 0x2C], t)
    def lblt(self, t): self._emit_rel16([0x10, 0x2D], t)
    def lbmi(self, t): self._emit_rel16([0x10, 0x2B], t)
    def lbpl(self, t): self._emit_rel16([0x10, 0x2A], t)

    def build(self):
        out = bytearray(self.buf)
        for off, kind, target, pc_after in self.fixups:
            assert target in self.labels, f"Undefined label: {target}"
            addr = self.labels[target]
            if kind == "abs16":
                out[off] = (addr >> 8) & 0xFF
                out[off + 1] = addr & 0xFF
            elif kind == "rel8":
                d = addr - pc_after
                assert -128 <= d <= 127, f"Branch {target} out of range ({d}) at 0x{self.org+off:04X}"
                out[off] = d & 0xFF
            elif kind == "rel16":
                d = addr - pc_after
                assert -32768 <= d <= 32767
                out[off] = (d >> 8) & 0xFF
                out[off + 1] = d & 0xFF
        return bytes(out)

# Standard Vectrex Exec BIOS canonical addresses
EXEC_INIT_VIA   = 0xF14C
EXEC_WAIT_RECAL = 0xF192
EXEC_READ_BTNS  = 0xF1BA
EXEC_JOY_DIG    = 0xF1F8
EXEC_SOUND_BYTE = 0xF256
EXEC_CLR_SOUND  = 0xF272
EXEC_INTENS_5F  = 0xF2A5
EXEC_INTENS_7F  = 0xF2A9
EXEC_INTENS_A   = 0xF2AB
EXEC_MOVETO_D   = 0xF312
EXEC_RESET0REF  = 0xF354
EXEC_DRAW_VLC   = 0xF3CE
EXEC_DRAW_LINE  = 0xF3DF
EXEC_DRAW_VLP   = 0xF410
EXEC_RANDOM     = 0xF517

# Standard Vectrex RAM addresses ($C800-$CBFF)
RAM_AY_SHADOW   = 0xC800  # 14 bytes
RAM_BTNS_CUR    = 0xC80F  # current active-high buttons (P1=0..3, P2=4..7)
RAM_BTNS_PREV   = 0xC810
RAM_BTNS_TRIG   = 0xC811  # newly pressed edges
RAM_JOY_1X      = 0xC81B  # signed (-64, 0, +64)
RAM_JOY_1Y      = 0xC81C
RAM_JOY_2X      = 0xC81D
RAM_JOY_2Y      = 0xC81E
RAM_JOY_ENA     = 0xC81F  # enable flags (1,3,5,7 for P1X,P1Y,P2X,P2Y)
RAM_T2_LO       = 0xC83D  # refresh period lo (default $30)
RAM_T2_HI       = 0xC83E  # refresh period hi (default $75 -> 30000 cyc = 50 Hz)
RAM_RNG_LO      = 0xC87B
RAM_RNG_HI      = 0xC87C

# =========================================================================
# 1. Clean-Room Open Vectrex Mini-BIOS ($F000-$FFFF, 4096 bytes)
# =========================================================================
def build_mini_bios():
    a = Asm6809(0xF000)

    # $F000: Reset Entry
    a.label("Reset")
    a.orcc(0x50)            # mask IRQ & FIRQ
    a.lds_i(0xCBEA)
    # Clear Vectrex RAM $C800..$CBFF
    a.ldx_i(0xC800)
    a.label("clr_ram")
    a.clr_x(0x80)           # CLR ,X+
    a.cmpx_i(0xCC00)
    a.bne("clr_ram")
    # Default refresh T2 = 30000 ($7530) & RNG seed
    a.ldd_i(0x3075)         # lo=$30 at $C83D, hi=$75 at $C83E
    a.std_e(RAM_T2_LO)
    a.ldd_i(0xACE1)
    a.std_e(RAM_RNG_LO)
    # Enable all 4 joystick axes by default
    a.lda_i(0x01); a.sta_e(0xC81F)
    a.lda_i(0x03); a.sta_e(0xC820)
    a.lda_i(0x05); a.sta_e(0xC821)
    a.lda_i(0x07); a.sta_e(0xC822)
    a.jsr_e(EXEC_INIT_VIA)
    a.jsr_e(EXEC_CLR_SOUND)

    # Parse standard Vectrex cartridge header at $0000:
    #   $0000: "g GCE xxxx\x80" (skip until $80)
    #   +2: music pointer (skip 2 bytes)
    #   title blocks: [h, w, y, x, ascii..., $80]* terminated by $00
    #   immediately followed by cart code entry point!
    a.ldx_i(0x0000)
    a.lda_x(0x84)           # LDA ,X
    a.cmpa_i(ord('g'))
    a.bne("no_cart")
    a.label("skip_hdr")
    a.lda_x(0x80)           # LDA ,X+
    a.cmpa_i(0x80)
    a.bne("skip_hdr")
    a.leax(0x02)            # skip 2-byte music ptr
    a.label("skip_blk")
    a.lda_x(0x84)           # peek height byte (0 = end of title blocks)
    a.beq("run_cart")
    a.leax(0x04)            # skip h, w, y, x
    a.label("skip_str")
    a.lda_x(0x80)           # LDA ,X+
    a.cmpa_i(0x80)
    a.bne("skip_str")
    a.bra("skip_blk")
    a.label("run_cart")
    a.leax(0x01)            # skip terminating $00 byte -> X = cart entry!
    a.jmp_x(0x84)           # JMP ,X

    a.label("no_cart")
    a.jsr_e(EXEC_WAIT_RECAL)
    a.jsr_e(EXEC_INTENS_7F)
    a.bra("no_cart")

    # $F14C: Init_VIA
    a.pad_to(EXEC_INIT_VIA)
    a.label("Init_VIA")
    a.lda_i(0xD0)
    a.tfr(0x8B)             # TFR A,DP ($D0)
    a.lda_i(0xFF)
    a.sta_d(0x03)           # DDRA = $FF (output to DAC)
    a.lda_i(0xDF)
    a.sta_d(0x02)           # DDRB = $DF (PB5=COMPARE input)
    a.lda_i(0x98)
    a.sta_d(0x0B)           # ACR = $98 (T1 PB7 one-shot + SR shift out PHI2/2)
    a.lda_i(0xCE)
    a.sta_d(0x0C)           # PCR = $CE (CA2=HIGH unzeroed, CB2=LOW)
    a.lda_i(0x7F)
    a.sta_d(0x04)           # T1L-L = default scale $7F
    a.lda_e(RAM_T2_LO)
    a.sta_d(0x08)           # T2L-L
    a.lda_e(RAM_T2_HI)
    a.sta_d(0x09)           # T2C-H (start 50 Hz timer)
    a.rts()

    # $F192: Wait_Recal
    a.pad_to(EXEC_WAIT_RECAL)
    a.label("Wait_Recal")
    a.lda_i(0xD0)
    a.tfr(0x8B)             # DP = $D0
    a.lda_i(0x20)
    a.label("wr_loop")
    a.bita_d(0x0D)          # BIT <$0D (IFR.T2)
    a.beq("wr_loop")
    a.lda_e(RAM_T2_LO)
    a.sta_d(0x08)           # T2L-L
    a.lda_e(RAM_T2_HI)
    a.sta_d(0x09)           # T2C-H (reloads 50 Hz timer & triggers VM frame flush!)
    a.jsr_e(EXEC_RESET0REF)
    a.rts()

    # $F1BA: Read_Btns (reads AY-3-8912 Reg 14 -> active-high in $C80F, edges in $C811)
    a.pad_to(EXEC_READ_BTNS)
    a.label("Read_Btns")
    a.lda_i(0xD0)
    a.tfr(0x8B)
    a.lda_i(0x0E)           # AY reg 14 (Port A buttons)
    a.sta_d(0x01)           # ORA = 14
    a.lda_i(0x19)           # BDIR=1, BC1=1, MUX_EN=1 (latch reg)
    a.sta_d(0x00)
    a.lda_i(0x01)           # idle
    a.sta_d(0x00)
    a.clr_d(0x03)           # DDRA = input
    a.lda_i(0x09)           # BDIR=0, BC1=1 (read AY)
    a.sta_d(0x00)
    a.lda_d(0x01)           # A = active-low buttons
    a.coma()                # active-high!
    a.ldb_i(0x01)
    a.stb_d(0x00)           # idle
    a.ldb_i(0xFF)
    a.stb_d(0x03)           # DDRA = output
    a.ldb_e(RAM_BTNS_CUR)
    a.stb_e(RAM_BTNS_PREV)
    a.sta_e(RAM_BTNS_CUR)
    a.comb()
    a.pshs(0x02)            # push A
    a.andb_x(0xE4)          # B = (~prev) & cur  (E4 = ,S)
    a.stb_e(RAM_BTNS_TRIG)
    a.puls(0x02)            # pull A
    a.rts()

    # $F1F8: Joy_Digital (samples P1X, P1Y, P2X, P2Y via VIA comparator -> $C81B..$C81E)
    a.pad_to(EXEC_JOY_DIG)
    a.label("Joy_Digital")
    a.pshs(0x16)            # push X, B, A
    a.lda_i(0xD0)
    a.tfr(0x8B)
    a.ldx_i(RAM_JOY_1X)
    a.clrb()                # B = axis 0..3
    a.label("jd_loop")
    a.tfr(0x98)             # A = B (axis 0..3)
    a.asla()                # A = axis << 1 (MUX_SEL bits 1..2, MUX_EN=0)
    a.ora_i(0x81)           # MUX_EN=1, RAMP=1
    a.sta_d(0x00)           # select comparator channel!
    # Test > +$30
    a.lda_i(0x30)
    a.sta_d(0x01)           # DAC = +48
    a.lda_d(0x00)           # read COMPARE (bit 5)
    a.bita_i(0x20)
    a.bne("jd_pos")
    # Test < -$30 (i.e. NOT > -$30)
    a.lda_i(0xD0)           # DAC = -48
    a.sta_d(0x01)
    a.lda_d(0x00)
    a.bita_i(0x20)
    a.beq("jd_neg")
    a.clra()
    a.bra("jd_store")
    a.label("jd_pos")
    a.lda_i(0x40)           # +64
    a.bra("jd_store")
    a.label("jd_neg")
    a.lda_i(0xC0)           # -64
    a.label("jd_store")
    a.sta_x(0x80)           # STA ,X+
    a.incb()
    a.cmpb_i(0x04)
    a.bne("jd_loop")
    a.clr_d(0x01)           # DAC = 0
    a.puls(0x16)            # pull A, B, X
    a.rts()

    # $F256: Sound_Byte (trampoline to $F600 so Clear_Sound fits at $F272!)
    a.pad_to(EXEC_SOUND_BYTE)
    a.label("Sound_Byte")
    a.jmp_e("Sound_Byte_Impl")

    # $F272: Clear_Sound
    a.pad_to(EXEC_CLR_SOUND)
    a.label("Clear_Sound")
    a.pshs(0x06)
    a.lda_i(0x0D)
    a.clrb()
    a.label("cs_loop")
    a.jsr_e(EXEC_SOUND_BYTE)
    a.deca()
    a.bpl("cs_loop")
    a.lda_i(0x07)
    a.ldb_i(0x3F)           # mute all tone/noise
    a.jsr_e(EXEC_SOUND_BYTE)
    a.puls(0x06)
    a.rts()

    # $F2A5 / $F2A9 / $F2AB: Intensity_5F / Intensity_7F / Intensity_a
    a.pad_to(EXEC_INTENS_5F)
    a.lda_i(0x5F)
    a.bra("Intensity_a")
    a.pad_to(EXEC_INTENS_7F)
    a.lda_i(0x7F)
    a.pad_to(EXEC_INTENS_A)
    a.label("Intensity_a")
    a.pshs(0x06)
    a.sta_d(0x01)           # ORA = intensity
    a.lda_i(0x04)           # MUX_EN=0, MUX_SEL=2 (Z intensity S&H)
    a.sta_d(0x00)
    a.lda_i(0x05)           # MUX_EN=1 (hold Z)
    a.sta_d(0x00)
    a.puls(0x06)
    a.rts()

    # $F312: Moveto_d (A = dy, B = dx; beam blanked, scale in T1L-L)
    a.pad_to(EXEC_MOVETO_D)
    a.label("Moveto_d")
    a.sta_d(0x01)           # ORA = dy
    a.clr_d(0x00)           # ORB = 0 (MUX_EN=0, SEL=0 -> latch Y)
    a.lda_i(0x01)
    a.sta_d(0x00)           # MUX_EN=1 (hold Y)
    a.stb_d(0x01)           # ORA = dx
    a.clr_d(0x0A)           # SR = 0 (beam OFF)
    a.clr_d(0x05)           # T1C-H = 0 (start T1!)
    a.lda_i(0x40)
    a.label("mt_wait")
    a.bita_d(0x0D)          # wait IFR.T1
    a.beq("mt_wait")
    a.rts()

    # $F354: Reset0Ref (zero beam to center (0,0))
    a.pad_to(EXEC_RESET0REF)
    a.label("Reset0Ref")
    a.lda_i(0xCC)           # CA2 = LOW (ZERO active!)
    a.sta_d(0x0C)           # PCR
    a.clr_d(0x01)           # DAC = 0
    a.clr_d(0x00)           # latch Y = 0
    a.lda_i(0x01)
    a.sta_d(0x00)
    a.lda_i(0xCE)           # CA2 = HIGH (release ZERO)
    a.sta_d(0x0C)
    a.rts()

    # $F3CE: Draw_VLc (X -> [count, dy0, dx0, ...], draws count+1 lit vectors)
    a.pad_to(EXEC_DRAW_VLC)
    a.label("Draw_VLc")
    a.ldb_x(0x80)           # B = count (,X+)
    a.label("vlc_loop")
    a.pshs(0x04)            # push B
    a.ldd_x(0x81)           # D = (dy, dx) from ,X++
    a.jsr_e(EXEC_DRAW_LINE)
    a.puls(0x04)
    a.decb()
    a.bpl("vlc_loop")
    a.rts()

    # $F3DF: Draw_Line_d (A = dy, B = dx; draws 1 lit vector!)
    a.pad_to(EXEC_DRAW_LINE)
    a.label("Draw_Line_d")
    a.sta_d(0x01)           # ORA = dy
    a.clr_d(0x00)           # latch Y
    a.lda_i(0x01)
    a.sta_d(0x00)           # hold Y
    a.stb_d(0x01)           # ORA = dx
    a.lda_i(0xFF)
    a.sta_d(0x0A)           # SR = $FF (beam ON!)
    a.clr_d(0x05)           # T1C-H = 0 (start T1!)
    a.lda_i(0x40)
    a.label("dl_wait")
    a.bita_d(0x0D)          # wait IFR.T1
    a.beq("dl_wait")
    a.clr_d(0x0A)           # SR = 0 (beam OFF)
    a.rts()

    # $F410: Draw_VLp (X -> [mode, dy, dx]*; mode=0 move, $FF draw, 1 end)
    a.pad_to(EXEC_DRAW_VLP)
    a.label("Draw_VLp")
    a.label("vlp_loop")
    a.lda_x(0x80)           # mode = ,X+
    a.bgt("vlp_done")       # mode > 0 (e.g. 1) => done!
    a.tsta()
    a.bmi("vlp_draw")       # $FF => draw
    a.ldd_x(0x81)           # D = (dy, dx) ,X++
    a.jsr_e(EXEC_MOVETO_D)
    a.bra("vlp_loop")
    a.label("vlp_draw")
    a.ldd_x(0x81)
    a.jsr_e(EXEC_DRAW_LINE)
    a.bra("vlp_loop")
    a.label("vlp_done")
    a.rts()

    # $F517: Random (16-bit Galois LFSR in $C87B/$C87C, returns A)
    a.pad_to(EXEC_RANDOM)
    a.label("Random")
    a.ldd_e(RAM_RNG_LO)
    a.lsra()
    a.rorb()
    a.bcc("rng_no_xor")
    a.eora_i(0xB4)
    a.label("rng_no_xor")
    a.std_e(RAM_RNG_LO)
    a.eora_i(0x5A)
    a.rts()

    # $F600: Out-of-line implementations
    a.pad_to(0xF600)
    a.label("Sound_Byte_Impl")
    a.pshs(0x16)            # push X, B, A
    a.lda_i(0xD0)
    a.tfr(0x8B)
    a.lda_x(0xE4)           # A = saved reg (,S)
    a.sta_d(0x01)           # ORA = reg
    a.lda_i(0x19)           # latch addr
    a.sta_d(0x00)
    a.lda_i(0x01)           # idle
    a.sta_d(0x00)
    a.stb_d(0x01)           # ORA = val
    a.lda_i(0x11)           # BDIR=1, BC1=0 (write reg)
    a.sta_d(0x00)
    a.lda_i(0x01)           # idle
    a.sta_d(0x00)
    a.ldx_i(RAM_AY_SHADOW)
    a.lda_x(0xE4)
    a.anda_i(0x0F)
    a.stb_x(0x86)           # STB A,X
    a.puls(0x16)
    a.rts()

    # Vectors at $FFF0-$FFFF
    a.pad_to(0xFFF0)
    a.dw(0xF000, 0xF000, 0xF000, 0xF000, 0xF000, 0xF000, 0xF000, "Reset")
    rom = a.build()
    assert len(rom) == 4096
    return rom


# Helper: emit shared vector digit drawer (0..9) + 32-angle sin/cos tables inside cart ROM!
# 7-segment vector stroke digit list using Draw_VLp format: (mode, dy, dx), terminated by 1
# Each digit fits in a 24x36 box (at scale $18 -> crisp HUD digits!)
DIGIT_VLPS = [
    # 0: rectangle
    [(0xFF, 32, 0), (0xFF, 0, 20), (0xFF, -32, 0), (0xFF, 0, -20), (1,)],
    # 1: vertical line at right
    [(0x00, 0, 14), (0xFF, 32, 0), (1,)],
    # 2
    [(0x00, 32, 0), (0xFF, 0, 20), (0xFF, -16, 0), (0xFF, 0, -20), (0xFF, -16, 0), (0xFF, 0, 20), (1,)],
    # 3
    [(0x00, 32, 0), (0xFF, 0, 20), (0xFF, -16, 0), (0xFF, 0, -16), (0x00, 0, 16), (0xFF, -16, 0), (0xFF, 0, -20), (1,)],
    # 4
    [(0x00, 32, 0), (0xFF, -16, 0), (0xFF, 0, 20), (0x00, 16, 0), (0xFF, -32, 0), (1,)],
    # 5
    [(0x00, 32, 20), (0xFF, 0, -20), (0xFF, -16, 0), (0xFF, 0, 20), (0xFF, -16, 0), (0xFF, 0, -20), (1,)],
    # 6
    [(0x00, 32, 20), (0xFF, 0, -20), (0xFF, -32, 0), (0xFF, 0, 20), (0xFF, 16, 0), (0xFF, 0, -20), (1,)],
    # 7
    [(0x00, 32, 0), (0xFF, 0, 20), (0xFF, -32, -8), (1,)],
    # 8
    [(0xFF, 32, 0), (0xFF, 0, 20), (0xFF, -32, 0), (0xFF, 0, -20), (0x00, 16, 0), (0xFF, 0, 20), (1,)],
    # 9
    [(0x00, 0, 20), (0xFF, 32, 0), (0xFF, 0, -20), (0xFF, -16, 0), (0xFF, 0, 20), (1,)],
]

def emit_trig_and_digits(a):
    # 32-entry sin/cos tables (signed -32..+32 for crisp ship/bullet math!)
    a.label("SIN32")
    for i in range(32):
        ang = i * 2.0 * math.pi / 32.0
        a.db(int(round(math.sin(ang) * 32.0)) & 0xFF)
    a.label("COS32")
    for i in range(32):
        ang = i * 2.0 * math.pi / 32.0
        a.db(int(round(math.cos(ang) * 32.0)) & 0xFF)
    # 32-entry small step table (-3..+3) for bullet / thrust velocities!
    a.label("VELX32")
    for i in range(32):
        ang = i * 2.0 * math.pi / 32.0
        a.db(int(round(math.cos(ang) * 3.0)) & 0xFF)
    a.label("VELY32")
    for i in range(32):
        ang = i * 2.0 * math.pi / 32.0
        a.db(int(round(math.sin(ang) * 3.0)) & 0xFF)

    # Digit pointer table & VLp lists
    a.label("DIGIT_TAB")
    for d in range(10):
        a.dw(f"DIG_{d}")
    for d, segs in enumerate(DIGIT_VLPS):
        a.label(f"DIG_{d}")
        for s in segs:
            if len(s) == 1:
                a.db(1)
            else:
                a.db(s[0] & 0xFF, s[1] & 0xFF, s[2] & 0xFF)

def emit_draw_digit_clean(a):
    # Clean routine: draw_digit(A=y, B=x, $C8F0=digit 0..9)
    a.label("draw_digit_clean")
    a.pshs(0x16)            # push X, B, A
    a.jsr_e(EXEC_RESET0REF)
    a.lda_i(0x7F)
    a.sta_d(0x04)
    a.ldd_x(0xE4)           # D = (y, x) from ,S
    a.jsr_e(EXEC_MOVETO_D)
    a.lda_i(0x1C)
    a.sta_d(0x04)
    a.ldb_e(0xC8F0)
    a.aslb()
    a.ldx_i("DIGIT_TAB")
    a.abx()
    a.ldd_x(0x84)           # D = ,X (ptr to DIG_n)
    a.tfr(0x01)             # TFR D,X
    a.jsr_e(EXEC_DRAW_VLP)
    a.puls(0x16)
    a.rts()

    # draw_score2(A=y, B=x, $C8F1=value 0..99)
    a.label("draw_score2")
    a.pshs(0x06)            # push B, A
    a.lda_e(0xC8F1)
    a.clrb()
    a.label("ds2_div")
    a.cmpa_i(10)
    a.bcs("ds2_done_div")
    a.suba_i(10)
    a.incb()
    a.bra("ds2_div")
    a.label("ds2_done_div")
    a.stb_e(0xC8F0)         # tens digit
    a.sta_e(0xC8F2)         # ones digit
    a.ldd_x(0xE4)           # (y, x)
    a.jsr_e("draw_digit_clean")
    a.lda_e(0xC8F2)
    a.sta_e(0xC8F0)
    a.ldd_x(0xE4)
    a.addb_i(14)            # x + 14
    a.jsr_e("draw_digit_clean")
    a.puls(0x06)
    a.rts()

# =========================================================================
# 2. ASTEROID.VEC - 1P Vector Asteroids / Mine Storm Homebrew (4096 bytes)
# =========================================================================
def build_asteroid_vec():
    a = Asm6809(0x0000)
    # Standard Vectrex Cartridge Header
    a.ascii("g GCE 2026")
    a.db(0x80)
    a.dw(0xFD0D)            # standard music pointer (ignored by our mini-BIOS, valid on Exec)
    a.db(0xF8, 0x50, 0x20, 0xC0)
    a.ascii("ASTEROIDS 26")
    a.db(0x80, 0x00)        # end of title blocks -> code starts immediately!

    # RAM vars ($C880..$C8EF):
    V_SX    = 0xC880        # ship X (-96..96)
    V_SY    = 0xC881        # ship Y (-96..96)
    V_SVX   = 0xC882        # ship VX (signed)
    V_SVY   = 0xC883        # ship VY (signed)
    V_SANG  = 0xC884        # ship angle 0..31
    V_THR   = 0xC885        # thrusting flag (for exhaust flame)
    V_SCORE = 0xC886        # score 0..99
    V_TICK  = 0xC887        # frame counter
    V_SFX_L = 0xC888        # laser SFX timer
    V_SFX_E = 0xC889        # explosion SFX timer
    V_EXP_X = 0xC88A        # explosion center X
    V_EXP_Y = 0xC88B        # explosion center Y
    V_EXP_R = 0xC88C        # explosion radius timer (0=off)
    V_BX    = 0xC890        # 3 bullets x 4 bytes (active, x, y, vx, vy -> 5 bytes each!)
    # Bullet struct (5 bytes x 3 = 15 bytes at $C890..$C89E): [ttl, x, y, vx, vy]
    # Asteroid struct (6 bytes x 5 = 30 bytes at $C8A0..$C8BD): [alive, x, y, vx, vy, ang]
    V_AST   = 0xC8A0

    a.label("ast_init")
    a.clr_e(V_SX); a.clr_e(V_SY)
    a.clr_e(V_SVX); a.clr_e(V_SVY)
    a.lda_i(8); a.sta_e(V_SANG)   # pointing UP (90 deg)
    a.clr_e(V_SCORE); a.clr_e(V_TICK)
    a.clr_e(V_SFX_L); a.clr_e(V_SFX_E); a.clr_e(V_EXP_R)
    # Clear bullets
    a.clr_e(V_BX); a.clr_e(V_BX + 5); a.clr_e(V_BX + 10)
    # Spawn 5 asteroids around perimeter
    a.ldx_i(V_AST)
    a.ldu_i("AST_INIT_TAB")
    a.ldb_i(30)
    a.label("ast_cp")
    a.lda_x(0xC0)           # LDA ,U+
    a.sta_x(0x80)           # STA ,X+
    a.decb()
    a.bne("ast_cp")

    # ---- Main 50 Hz Game Loop ----
    a.label("ast_loop")
    a.jsr_e(EXEC_WAIT_RECAL)
    a.jsr_e(EXEC_READ_BTNS)
    a.jsr_e(EXEC_JOY_DIG)
    a.inc_e(V_TICK)

    # Rotate ship with P1 Joy X (Left -> CCW +, Right -> CW -)
    a.lda_e(RAM_JOY_1X)
    a.tsta()
    a.beq("rot_done")
    a.bmi("rot_left")
    a.lda_e(V_SANG); a.deca(); a.anda_i(0x1F); a.sta_e(V_SANG)
    a.bra("rot_done")
    a.label("rot_left")
    a.lda_e(V_SANG); a.inca(); a.anda_i(0x1F); a.sta_e(V_SANG)
    a.label("rot_done")

    # Thrust with Joy Y > 0 or Button 3 (bit 2)
    a.clr_e(V_THR)
    a.lda_e(RAM_JOY_1Y)
    a.bgt("do_thrust")
    a.lda_e(RAM_BTNS_CUR)
    a.bita_i(0x04)
    a.beq("no_thrust")
    a.label("do_thrust")
    a.lda_i(1); a.sta_e(V_THR)
    a.lda_e(V_TICK); a.bita_i(0x03); a.bne("no_thrust") # gentle accel every 4 frames
    a.ldb_e(V_SANG)
    a.ldx_i("VELX32"); a.lda_x(0x85) # LDA B,X
    a.adda_e(V_SVX)
    a.cmpa_i(4); a.ble("vx_ok1"); a.lda_i(4)
    a.label("vx_ok1")
    a.cmpa_i(0xFC); a.bge("vx_ok2"); a.lda_i(0xFC)
    a.label("vx_ok2")
    a.sta_e(V_SVX)
    a.ldx_i("VELY32"); a.lda_x(0x85)
    a.adda_e(V_SVY)
    a.cmpa_i(4); a.ble("vy_ok1"); a.lda_i(4)
    a.label("vy_ok1")
    a.cmpa_i(0xFC); a.bge("vy_ok2"); a.lda_i(0xFC)
    a.label("vy_ok2")
    a.sta_e(V_SVY)
    a.label("no_thrust")

    # Move ship (every 2 frames so velocity feels smooth & controllable)
    a.lda_e(V_TICK); a.bita_i(0x01); a.bne("skip_ship_mv")
    a.lda_e(V_SX); a.adda_e(V_SVX); a.sta_e(V_SX)
    a.lda_e(V_SY); a.adda_e(V_SVY); a.sta_e(V_SY)
    a.label("skip_ship_mv")

    # Fire laser on Button 1/2/4 press (bits 0, 1, 3) or auto-demo repeat if held
    a.lda_e(RAM_BTNS_TRIG)
    a.bita_i(0x0B)
    a.beq("no_fire")
    # Find free bullet slot
    a.ldx_i(V_BX)
    a.ldb_i(3)
    a.label("bfind")
    a.tst_x(0x84)           # TST ,X (ttl == 0?)
    a.beq("bspawn")
    a.leax(0x05)
    a.decb()
    a.bne("bfind")
    a.bra("no_fire")
    a.label("bspawn")
    a.lda_i(36); a.sta_x(0x84)      # ttl = 36 frames
    a.lda_e(V_SX); a.sta_x(0x01)    # x
    a.lda_e(V_SY); a.sta_x(0x02)    # y
    a.ldb_e(V_SANG)
    a.ldu_i("VELX32"); a.lda_x(0xC5) # LDA B,U
    a.asla(); a.sta_x(0x03)         # vx = velx * 2
    a.ldu_i("VELY32"); a.lda_x(0xC5)
    a.asla(); a.sta_x(0x04)         # vy = vely * 2
    a.lda_i(14); a.sta_e(V_SFX_L)   # trigger laser chirp!
    a.label("no_fire")

    # Update & draw 3 bullets + check asteroid collision
    a.ldx_i(V_BX)
    a.ldb_i(3)
    a.label("bloop")
    a.pshs(0x04)            # push B
    a.tst_x(0x84)
    a.lbeq("bnext")
    a.dec_x(0x84)           # ttl--
    a.lda_x(0x01); a.adda_x(0x03); a.sta_x(0x01) # x += vx
    a.lda_x(0x02); a.adda_x(0x04); a.sta_x(0x02) # y += vy
    # Draw glowing laser bolt!
    a.jsr_e(EXEC_RESET0REF)
    a.lda_i(0x7F); a.jsr_e(EXEC_INTENS_A)
    a.lda_i(0x7F); a.sta_d(0x04)
    a.lda_x(0x02); a.ldb_x(0x01)    # (y, x)
    a.jsr_e(EXEC_MOVETO_D)
    a.lda_i(0x28); a.sta_d(0x04)
    a.lda_x(0x04); a.ldb_x(0x03)    # draw short streak along velocity!
    a.jsr_e(EXEC_DRAW_LINE)
    # Check collision against 5 asteroids
    a.ldu_i(V_AST)
    a.ldb_i(5)
    a.label("bcol")
    a.tst_x(0xC4)           # TST ,U (alive?)
    a.beq("bcol_n")
    a.lda_x(0x01); a.suba_x(0x41)   # bx - ax (0x41 = 1,U)
    a.bpl("dx_p"); a.nega()
    a.label("dx_p")
    a.cmpa_i(16); a.bcc("bcol_n")
    a.lda_x(0x02); a.suba_x(0x42)   # by - ay (0x42 = 2,U)
    a.bpl("dy_p"); a.nega()
    a.label("dy_p")
    a.cmpa_i(16); a.bcc("bcol_n")
    # HIT! Destroy bullet, trigger explosion, respawn asteroid at edge, score++!
    a.clr_x(0x84)           # bullet ttl = 0
    a.lda_x(0x41); a.sta_e(V_EXP_X)
    a.lda_x(0x42); a.sta_e(V_EXP_Y)
    a.lda_i(18); a.sta_e(V_EXP_R)
    a.lda_i(22); a.sta_e(V_SFX_E)
    a.inc_e(V_SCORE)
    a.lda_e(V_SCORE); a.cmpa_i(99); a.bls("sc_ok"); a.clr_e(V_SCORE)
    a.label("sc_ok")
    a.jsr_e(EXEC_RANDOM); a.ora_i(0x40); a.sta_x(0x41) # respawn at edge
    a.jsr_e(EXEC_RANDOM); a.sta_x(0x42)
    a.bra("bnext")
    a.label("bcol_n")
    a.leau(0x06)
    a.decb()
    a.bne("bcol")
    a.label("bnext")
    a.leax(0x05)
    a.puls(0x04)
    a.decb()
    a.lbne("bloop")

    # Update & draw 5 spinning polygon asteroids!
    a.ldx_i(V_AST)
    a.ldb_i(5)
    a.label("aloop")
    a.pshs(0x04)
    # Move every 2 frames
    a.lda_e(V_TICK); a.bita_i(0x01); a.bne("askip_mv")
    a.lda_x(0x01); a.adda_x(0x03); a.sta_x(0x01)
    a.lda_x(0x02); a.adda_x(0x04); a.sta_x(0x02)
    a.label("askip_mv")
    a.jsr_e(EXEC_RESET0REF)
    a.lda_i(0x64); a.jsr_e(EXEC_INTENS_A)
    a.lda_i(0x7F); a.sta_d(0x04)
    a.lda_x(0x02); a.ldb_x(0x01)
    a.jsr_e(EXEC_MOVETO_D)
    a.lda_i(0x2A); a.sta_d(0x04)
    a.pshs(0x10)            # save X
    a.ldx_i("AST_SHAPE")
    a.jsr_e(EXEC_DRAW_VLP)
    a.puls(0x10)
    a.leax(0x06)
    a.puls(0x04)
    a.decb()
    a.lbne("aloop")

    # Draw explosion burst if active!
    a.lda_e(V_EXP_R)
    a.lbeq("no_exp")
    a.deca(); a.sta_e(V_EXP_R)
    a.jsr_e(EXEC_RESET0REF)
    a.lda_i(0x7F); a.jsr_e(EXEC_INTENS_A)
    a.lda_i(0x7F); a.sta_d(0x04)
    a.lda_e(V_EXP_Y); a.ldb_e(V_EXP_X)
    a.jsr_e(EXEC_MOVETO_D)
    a.lda_i(20); a.suba_e(V_EXP_R); a.asla(); a.asla(); a.sta_d(0x04) # expanding scale!
    a.ldx_i("EXP_SHAPE")
    a.jsr_e(EXEC_DRAW_VLP)
    a.label("no_exp")

    # Draw Player Rotating Vector Ship (3 vertices computed from SIN32/COS32!)
    a.jsr_e(EXEC_RESET0REF)
    a.lda_i(0x7F); a.jsr_e(EXEC_INTENS_A)
    a.lda_i(0x7F); a.sta_d(0x04)
    a.lda_e(V_SY); a.ldb_e(V_SX)
    a.jsr_e(EXEC_MOVETO_D)
    a.lda_i(0x28); a.sta_d(0x04)
    # Nose = (sin(a), cos(a)), Left wing = (sin(a+12), cos(a+12)), Right wing = (sin(a+20), cos(a+20))
    a.ldb_e(V_SANG)
    a.ldx_i("SIN32"); a.lda_x(0x85); a.sta_e(0xC8E0) # nose_y
    a.ldx_i("COS32"); a.lda_x(0x85); a.sta_e(0xC8E1) # nose_x
    a.ldb_e(V_SANG); a.addb_i(12); a.andb_i(0x1F)
    a.ldx_i("SIN32"); a.lda_x(0x85); a.sta_e(0xC8E2) # lw_y
    a.ldx_i("COS32"); a.lda_x(0x85); a.sta_e(0xC8E3) # lw_x
    a.ldb_e(V_SANG); a.addb_i(20); a.andb_i(0x1F)
    a.ldx_i("SIN32"); a.lda_x(0x85); a.sta_e(0xC8E4) # rw_y
    a.ldx_i("COS32"); a.lda_x(0x85); a.sta_e(0xC8E5) # rw_x
    # Move center -> nose
    a.lda_e(0xC8E0); a.ldb_e(0xC8E1); a.jsr_e(EXEC_MOVETO_D)
    # Draw nose -> left wing
    a.lda_e(0xC8E2); a.suba_e(0xC8E0)
    a.ldb_e(0xC8E3); a.subb_e(0xC8E1); a.jsr_e(EXEC_DRAW_LINE)
    # Draw left wing -> right wing
    a.lda_e(0xC8E4); a.suba_e(0xC8E2)
    a.ldb_e(0xC8E5); a.subb_e(0xC8E3); a.jsr_e(EXEC_DRAW_LINE)
    # Draw right wing -> nose
    a.lda_e(0xC8E0); a.suba_e(0xC8E4)
    a.ldb_e(0xC8E1); a.subb_e(0xC8E5); a.jsr_e(EXEC_DRAW_LINE)

    # Draw bright score digits at top!
    a.lda_i(0x7F); a.jsr_e(EXEC_INTENS_A)
    a.lda_e(V_SCORE); a.sta_e(0xC8F1)
    a.lda_i(0x64); a.ldb_i(0xE8)    # y=+100 (top HUD band!), x=-24
    a.jsr_e("draw_score2")

    # Update AY-3-8912 SFX (Ch0 laser chirp, Ch1/Noise explosion + thrust rumble)
    a.lda_i(0x07); a.ldb_i(0x3E)    # default: tone0 on, rest off
    a.tst_e(V_SFX_E); a.bne("sfx_noise_on")
    a.tst_e(V_THR); a.beq("sfx_mix_w")
    a.label("sfx_noise_on")
    a.ldb_i(0x2E)                   # tone0 + noise1 on!
    a.label("sfx_mix_w")
    a.jsr_e(EXEC_SOUND_BYTE)
    # Laser chirp on ch0
    a.lda_e(V_SFX_L)
    a.beq("sfx_l_off")
    a.deca(); a.sta_e(V_SFX_L)
    a.ldb_i(16); a.subb_e(V_SFX_L); a.aslb(); a.aslb(); a.aslb() # rising period = descending chirp!
    a.lda_i(0x00); a.jsr_e(EXEC_SOUND_BYTE)
    a.lda_i(0x01); a.clrb(); a.jsr_e(EXEC_SOUND_BYTE)
    a.lda_i(0x08); a.ldb_i(13); a.jsr_e(EXEC_SOUND_BYTE)
    a.bra("sfx_e_chk")
    a.label("sfx_l_off")
    a.lda_i(0x08); a.clrb(); a.jsr_e(EXEC_SOUND_BYTE)
    # Explosion / thrust noise on ch1
    a.label("sfx_e_chk")
    a.lda_e(V_SFX_E)
    a.beq("sfx_thr_chk")
    a.deca(); a.sta_e(V_SFX_E)
    a.lda_i(0x06); a.ldb_i(22); a.jsr_e(EXEC_SOUND_BYTE) # low explosion rumble
    a.lda_i(0x09); a.ldb_i(14); a.jsr_e(EXEC_SOUND_BYTE)
    a.lbra("ast_loop")
    a.label("sfx_thr_chk")
    a.tst_e(V_THR)
    a.beq("sfx_n_off")
    a.lda_i(0x06); a.ldb_i(28); a.jsr_e(EXEC_SOUND_BYTE) # thruster noise
    a.lda_i(0x09); a.ldb_i(8); a.jsr_e(EXEC_SOUND_BYTE)
    a.lbra("ast_loop")
    a.label("sfx_n_off")
    a.lda_i(0x09); a.clrb(); a.jsr_e(EXEC_SOUND_BYTE)
    a.lbra("ast_loop")

    # Static vector shapes & tables
    a.label("AST_INIT_TAB")
    # [alive, x, y, vx, vy, ang] x 5
    for row in [
        (1, -60,  48,  1, -1, 0),
        (1,  64,  36, -1, -1, 0),
        (1, -52, -56,  1,  1, 0),
        (1,  56, -48, -1,  1, 0),
        (1,   0,  64,  1,  0, 0),
    ]:
        a.db(*[v & 0xFF for v in row])

    a.label("AST_SHAPE")
    for s in [
        (0x00, 24, -12),
        (0xFF, 8, 24), (0xFF, -16, 20), (0xFF, -24, -4),
        (0xFF, -12, -24), (0xFF, 12, -20), (0xFF, 32, 4), (1,)
    ]:
        a.db(*[v & 0xFF for v in s])

    a.label("EXP_SHAPE")
    for s in [
        (0x00,  20,   0), (0xFF,  14,   0), (0x00, -34,   0),
        (0x00, -20,   0), (0xFF, -14,   0), (0x00,  34,   0),
        (0x00,   0,  20), (0xFF,   0,  14), (0x00,   0, -34),
        (0x00,   0, -20), (0xFF,   0, -14), (0x00,   0,  34),
        (0x00,  14,  14), (0xFF,  10,  10), (0x00, -24, -24),
        (0x00, -14,  14), (0xFF, -10,  10), (0x00,  24, -24),
        (0x00,  14, -14), (0xFF,  10, -10), (0x00, -24,  24),
        (0x00, -14, -14), (0xFF, -10, -10), (1,)
    ]:
        a.db(*[v & 0xFF for v in s])

    emit_trig_and_digits(a)
    emit_draw_digit_clean(a)
    a.pad_to(4096)
    rom = a.build()
    assert len(rom) == 4096
    return rom


# =========================================================================
# 3. VECDUEL.VEC - 2P Vector Space Duel Homebrew (4096 bytes, 2P Netplay!)
# =========================================================================
def build_vecduel_vec():
    a = Asm6809(0x0000)
    a.ascii("g GCE 2026")
    a.db(0x80)
    a.dw(0xFD0D)
    a.db(0xF8, 0x50, 0x20, 0xC0)
    a.ascii("VECTOR DUEL")
    a.db(0x80, 0x00)

    # 2 players x 8 bytes at $C880 (P1) and $C888 (P2):
    #   +0: x, +1: y, +2: ang(0..31), +3: score(0..99), +4: b_ttl, +5: bx, +6: by, +7: b_ang
    P1 = 0xC880
    P2 = 0xC888
    D_TICK  = 0xC890
    D_SFX1  = 0xC891
    D_SFX2  = 0xC892
    D_SFXE  = 0xC893
    D_EXPX  = 0xC894
    D_EXPY  = 0xC895
    D_EXPR  = 0xC896

    a.label("vd_init")
    # P1 left (-56, 0, facing right=0), P2 right (+56, 0, facing left=16)
    a.lda_i(0xC8); a.sta_e(P1+0); a.clr_e(P1+1); a.clr_e(P1+2); a.clr_e(P1+3); a.clr_e(P1+4)
    a.lda_i(0x38); a.sta_e(P2+0); a.clr_e(P2+1); a.lda_i(16); a.sta_e(P2+2); a.clr_e(P2+3); a.clr_e(P2+4)
    a.clr_e(D_TICK); a.clr_e(D_SFX1); a.clr_e(D_SFX2); a.clr_e(D_SFXE); a.clr_e(D_EXPR)

    a.label("vd_loop")
    a.jsr_e(EXEC_WAIT_RECAL)
    a.jsr_e(EXEC_READ_BTNS)
    a.jsr_e(EXEC_JOY_DIG)
    a.inc_e(D_TICK)

    # ---- Update Player 1 (Joy1X/Y + Btns bits 0..3) ----
    a.lda_e(RAM_JOY_1X)
    a.tsta(); a.beq("p1_rot_d"); a.bmi("p1_rl")
    a.lda_e(P1+2); a.deca(); a.anda_i(0x1F); a.sta_e(P1+2); a.bra("p1_rot_d")
    a.label("p1_rl")
    a.lda_e(P1+2); a.inca(); a.anda_i(0x1F); a.sta_e(P1+2)
    a.label("p1_rot_d")
    # Move P1 forward if Joy1Y > 0 or Btn3 (bit 2)
    a.lda_e(RAM_JOY_1Y); a.bgt("p1_mv")
    a.lda_e(RAM_BTNS_CUR); a.bita_i(0x04); a.beq("p1_mv_d")
    a.label("p1_mv")
    a.ldb_e(P1+2)
    a.ldx_i("VELX32"); a.lda_x(0x85); a.adda_e(P1+0); a.sta_e(P1+0)
    a.ldx_i("VELY32"); a.lda_x(0x85); a.adda_e(P1+1); a.sta_e(P1+1)
    a.label("p1_mv_d")
    # Fire P1 on Btn1/2/4 (bits 0,1,3)
    a.lda_e(RAM_BTNS_CUR); a.bita_i(0x0B); a.beq("p1_f_d")
    a.tst_e(P1+4); a.bne("p1_f_d")
    a.lda_i(32); a.sta_e(P1+4)
    a.lda_e(P1+0); a.sta_e(P1+5)
    a.lda_e(P1+1); a.sta_e(P1+6)
    a.lda_e(P1+2); a.sta_e(P1+7)
    a.lda_i(12); a.sta_e(D_SFX1)
    a.label("p1_f_d")

    # ---- Update Player 2 (Joy2X/Y + Btns bits 4..7) ----
    a.lda_e(RAM_JOY_2X)
    a.tsta(); a.beq("p2_rot_d"); a.bmi("p2_rl")
    a.lda_e(P2+2); a.deca(); a.anda_i(0x1F); a.sta_e(P2+2); a.bra("p2_rot_d")
    a.label("p2_rl")
    a.lda_e(P2+2); a.inca(); a.anda_i(0x1F); a.sta_e(P2+2)
    a.label("p2_rot_d")
    a.lda_e(RAM_JOY_2Y); a.bgt("p2_mv")
    a.lda_e(RAM_BTNS_CUR); a.bita_i(0x40); a.beq("p2_mv_d")
    a.label("p2_mv")
    a.ldb_e(P2+2)
    a.ldx_i("VELX32"); a.lda_x(0x85); a.adda_e(P2+0); a.sta_e(P2+0)
    a.ldx_i("VELY32"); a.lda_x(0x85); a.adda_e(P2+1); a.sta_e(P2+1)
    a.label("p2_mv_d")
    a.lda_e(RAM_BTNS_CUR); a.bita_i(0xB0); a.beq("p2_f_d")
    a.tst_e(P2+4); a.bne("p2_f_d")
    a.lda_i(32); a.sta_e(P2+4)
    a.lda_e(P2+0); a.sta_e(P2+5)
    a.lda_e(P2+1); a.sta_e(P2+6)
    a.lda_e(P2+2); a.sta_e(P2+7)
    a.lda_i(12); a.sta_e(D_SFX2)
    a.label("p2_f_d")

    # ---- Update Bullets & Hit Checks ----
    # P1 bullet vs P2
    a.tst_e(P1+4); a.lbeq("b1_skip")
    a.dec_e(P1+4)
    a.ldb_e(P1+7)
    a.ldx_i("VELX32"); a.lda_x(0x85); a.asla(); a.adda_e(P1+5); a.sta_e(P1+5)
    a.ldx_i("VELY32"); a.lda_x(0x85); a.asla(); a.adda_e(P1+6); a.sta_e(P1+6)
    a.lda_e(P1+5); a.suba_e(P2+0); a.bpl("h1x"); a.nega()
    a.label("h1x"); a.cmpa_i(14); a.bcc("b1_draw")
    a.lda_e(P1+6); a.suba_e(P2+1); a.bpl("h1y"); a.nega()
    a.label("h1y"); a.cmpa_i(14); a.bcc("b1_draw")
    # P1 hit P2!
    a.clr_e(P1+4); a.inc_e(P1+3)
    a.lda_e(P2+0); a.sta_e(D_EXPX); a.lda_e(P2+1); a.sta_e(D_EXPY)
    a.lda_i(18); a.sta_e(D_EXPR); a.lda_i(20); a.sta_e(D_SFXE)
    a.lda_i(0x38); a.sta_e(P2+0); a.clr_e(P2+1); a.bra("b1_skip")
    a.label("b1_draw")
    a.jsr_e(EXEC_RESET0REF); a.lda_i(0x7F); a.jsr_e(EXEC_INTENS_A)
    a.lda_i(0x7F); a.sta_d(0x04); a.lda_e(P1+6); a.ldb_e(P1+5); a.jsr_e(EXEC_MOVETO_D)
    a.lda_i(0x2A); a.sta_d(0x04); a.ldb_e(P1+7)
    a.ldx_i("VELY32"); a.lda_x(0x85); a.pshs(0x02)
    a.ldx_i("VELX32"); a.ldb_x(0x85); a.puls(0x02); a.jsr_e(EXEC_DRAW_LINE)
    a.label("b1_skip")

    # P2 bullet vs P1
    a.tst_e(P2+4); a.lbeq("b2_skip")
    a.dec_e(P2+4)
    a.ldb_e(P2+7)
    a.ldx_i("VELX32"); a.lda_x(0x85); a.asla(); a.adda_e(P2+5); a.sta_e(P2+5)
    a.ldx_i("VELY32"); a.lda_x(0x85); a.asla(); a.adda_e(P2+6); a.sta_e(P2+6)
    a.lda_e(P2+5); a.suba_e(P1+0); a.bpl("h2x"); a.nega()
    a.label("h2x"); a.cmpa_i(14); a.bcc("b2_draw")
    a.lda_e(P2+6); a.suba_e(P1+1); a.bpl("h2y"); a.nega()
    a.label("h2y"); a.cmpa_i(14); a.bcc("b2_draw")
    a.clr_e(P2+4); a.inc_e(P2+3)
    a.lda_e(P1+0); a.sta_e(D_EXPX); a.lda_e(P1+1); a.sta_e(D_EXPY)
    a.lda_i(18); a.sta_e(D_EXPR); a.lda_i(20); a.sta_e(D_SFXE)
    a.lda_i(0xC8); a.sta_e(P1+0); a.clr_e(P1+1); a.bra("b2_skip")
    a.label("b2_draw")
    a.jsr_e(EXEC_RESET0REF); a.lda_i(0x7F); a.jsr_e(EXEC_INTENS_A)
    a.lda_i(0x7F); a.sta_d(0x04); a.lda_e(P2+6); a.ldb_e(P2+5); a.jsr_e(EXEC_MOVETO_D)
    a.lda_i(0x2A); a.sta_d(0x04); a.ldb_e(P2+7)
    a.ldx_i("VELY32"); a.lda_x(0x85); a.pshs(0x02)
    a.ldx_i("VELX32"); a.ldb_x(0x85); a.puls(0x02); a.jsr_e(EXEC_DRAW_LINE)
    a.label("b2_skip")

    # ---- Draw Arena Border + Central Rotating Star/Diamond ----
    a.jsr_e(EXEC_RESET0REF)
    a.lda_i(0x48); a.jsr_e(EXEC_INTENS_A)
    a.lda_i(0x7F); a.sta_d(0x04)
    a.ldx_i("ARENA_BOX")
    a.jsr_e(EXEC_DRAW_VLP)
    a.jsr_e(EXEC_RESET0REF)
    a.lda_i(0x60); a.jsr_e(EXEC_INTENS_A)
    a.lda_i(0x34); a.sta_d(0x04)
    a.ldx_i("CENTER_STAR")
    a.jsr_e(EXEC_DRAW_VLP)

    # ---- Draw P1 Fighter & P2 Fighter ----
    a.ldx_i(P1); a.jsr_e("draw_ship")
    a.ldx_i(P2); a.jsr_e("draw_ship")

    # ---- Draw Explosion if active ----
    a.lda_e(D_EXPR); a.beq("vd_no_exp")
    a.deca(); a.sta_e(D_EXPR)
    a.jsr_e(EXEC_RESET0REF); a.lda_i(0x7F); a.jsr_e(EXEC_INTENS_A)
    a.lda_i(0x7F); a.sta_d(0x04); a.lda_e(D_EXPY); a.ldb_e(D_EXPX); a.jsr_e(EXEC_MOVETO_D)
    a.lda_i(20); a.suba_e(D_EXPR); a.asla(); a.asla(); a.sta_d(0x04)
    a.ldx_i("DUEL_EXP"); a.jsr_e(EXEC_DRAW_VLP)
    a.label("vd_no_exp")

    # ---- Draw P1 & P2 Vector Scores at Top ----
    a.lda_i(0x7F); a.jsr_e(EXEC_INTENS_A)
    a.lda_e(P1+3); a.sta_e(0xC8F1); a.lda_i(0x64); a.ldb_i(0xC0); a.jsr_e("draw_score2")
    a.lda_e(P2+3); a.sta_e(0xC8F1); a.lda_i(0x64); a.ldb_i(0x24); a.jsr_e("draw_score2")

    # ---- AY-3-8912 SFX ----
    a.lda_i(0x07); a.ldb_i(0x3C)    # tone0 + tone1 on
    a.tst_e(D_SFXE); a.beq("dmix")
    a.ldb_i(0x1C)                   # + noise on ch2
    a.label("dmix"); a.jsr_e(EXEC_SOUND_BYTE)
    # Ch0 P1 fire
    a.lda_e(D_SFX1); a.beq("ds1_o")
    a.deca(); a.sta_e(D_SFX1)
    a.ldb_i(16); a.subb_e(D_SFX1); a.aslb(); a.aslb(); a.aslb()
    a.lda_i(0x00); a.jsr_e(EXEC_SOUND_BYTE)
    a.lda_i(0x01); a.clrb(); a.jsr_e(EXEC_SOUND_BYTE)
    a.lda_i(0x08); a.ldb_i(13); a.jsr_e(EXEC_SOUND_BYTE); a.bra("ds2_c")
    a.label("ds1_o"); a.lda_i(0x08); a.clrb(); a.jsr_e(EXEC_SOUND_BYTE)
    # Ch1 P2 fire
    a.label("ds2_c")
    a.lda_e(D_SFX2); a.beq("ds2_o")
    a.deca(); a.sta_e(D_SFX2)
    a.ldb_i(20); a.subb_e(D_SFX2); a.aslb(); a.aslb(); a.aslb()
    a.lda_i(0x02); a.jsr_e(EXEC_SOUND_BYTE)
    a.lda_i(0x03); a.clrb(); a.jsr_e(EXEC_SOUND_BYTE)
    a.lda_i(0x09); a.ldb_i(13); a.jsr_e(EXEC_SOUND_BYTE); a.bra("dse_c")
    a.label("ds2_o"); a.lda_i(0x09); a.clrb(); a.jsr_e(EXEC_SOUND_BYTE)
    # Ch2 explosion noise
    a.label("dse_c")
    a.lda_e(D_SFXE); a.beq("dse_o")
    a.deca(); a.sta_e(D_SFXE)
    a.lda_i(0x06); a.ldb_i(20); a.jsr_e(EXEC_SOUND_BYTE)
    a.lda_i(0x0A); a.ldb_i(14); a.jsr_e(EXEC_SOUND_BYTE); a.lbra("vd_loop")
    a.label("dse_o"); a.lda_i(0x0A); a.clrb(); a.jsr_e(EXEC_SOUND_BYTE)
    a.lbra("vd_loop")

    # Subroutine: draw_ship(X = player struct)
    a.label("draw_ship")
    a.pshs(0x10)
    a.jsr_e(EXEC_RESET0REF)
    a.lda_i(0x7F); a.jsr_e(EXEC_INTENS_A)
    a.lda_i(0x7F); a.sta_d(0x04)
    a.lda_x(0x01); a.ldb_x(0x84)    # A = y (1,X), B = x (0,X)
    a.jsr_e(EXEC_MOVETO_D)
    a.lda_i(0x28); a.sta_d(0x04)
    a.ldb_x(0x02)                   # ang
    a.pshs(0x04)                    # save ang
    a.ldx_i("SIN32"); a.lda_x(0x85); a.sta_e(0xC8E0)
    a.ldx_i("COS32"); a.lda_x(0x85); a.sta_e(0xC8E1)
    a.ldb_x(0xE4); a.addb_i(11); a.andb_i(0x1F)
    a.ldx_i("SIN32"); a.lda_x(0x85); a.sta_e(0xC8E2)
    a.ldx_i("COS32"); a.lda_x(0x85); a.sta_e(0xC8E3)
    a.ldb_x(0xE4); a.addb_i(21); a.andb_i(0x1F)
    a.ldx_i("SIN32"); a.lda_x(0x85); a.sta_e(0xC8E4)
    a.ldx_i("COS32"); a.lda_x(0x85); a.sta_e(0xC8E5)
    a.puls(0x04)
    a.lda_e(0xC8E0); a.ldb_e(0xC8E1); a.jsr_e(EXEC_MOVETO_D)
    a.lda_e(0xC8E2); a.suba_e(0xC8E0); a.ldb_e(0xC8E3); a.subb_e(0xC8E1); a.jsr_e(EXEC_DRAW_LINE)
    a.lda_e(0xC8E4); a.suba_e(0xC8E2); a.ldb_e(0xC8E5); a.subb_e(0xC8E3); a.jsr_e(EXEC_DRAW_LINE)
    a.lda_e(0xC8E0); a.suba_e(0xC8E4); a.ldb_e(0xC8E1); a.subb_e(0xC8E5); a.jsr_e(EXEC_DRAW_LINE)
    a.puls(0x10)
    a.rts()

    a.label("ARENA_BOX")
    for s in [
        (0x00, 84, -96),
        (0xFF, 0, 96), (0xFF, 0, 96),
        (0xFF, -96, 0), (0xFF, -96, 0),
        (0xFF, 0, -96), (0xFF, 0, -96),
        (0xFF, 96, 0), (0xFF, 96, 0), (1,)
    ]:
        a.db(*[v & 0xFF for v in s])

    a.label("CENTER_STAR")
    for s in [
        (0x00, 44, 0), (0xFF, -44, 44), (0xFF, -44, -44),
        (0xFF, 44, -44), (0xFF, 44, 44),
        (0x00, -44, 0), (0xFF, 0, 0), (1,)
    ]:
        a.db(*[v & 0xFF for v in s])

    a.label("DUEL_EXP")
    for s in [
        (0x00,  22,   0), (0xFF,  14,   0), (0x00, -36,   0),
        (0x00, -22,   0), (0xFF, -14,   0), (0x00,  36,   0),
        (0x00,   0,  22), (0xFF,   0,  14), (0x00,   0, -36),
        (0x00,   0, -22), (0xFF,   0, -14), (0x00,   0,  36),
        (0x00,  16,  16), (0xFF,  10,  10), (0x00, -26, -26),
        (0x00, -16, -16), (0xFF, -10, -10), (1,)
    ]:
        a.db(*[v & 0xFF for v in s])

    emit_trig_and_digits(a)
    emit_draw_digit_clean(a)
    a.pad_to(4096)
    rom = a.build()
    assert len(rom) == 4096
    return rom


def main():
    base = pathlib.Path(__file__).resolve().parent.parent
    bios = build_mini_bios()
    ast  = build_asteroid_vec()
    duel = build_vecduel_vec()

    # Emit vec_bios_gen.h (4 KiB PROGMEM)
    lines = [
        "/* Auto-generated clean-room Open Vectrex Mini-BIOS ($F000-$FFFF) — do not edit. */\n",
        "#pragma once\n#include <avr/pgmspace.h>\n#include <stdint.h>\n\n",
        "#define VEC_MINI_BIOS_SIZE 4096u\n\n",
        "static const uint8_t vec_mini_bios_rom[4096] PROGMEM = {\n",
    ]
    for i in range(0, len(bios), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in bios[i:i+16]) + ",\n")
    lines.append("};\n")
    (base / "vec_bios_gen.h").write_text("".join(lines))
    (base / "default" / "ASTEROID.VEC").write_bytes(ast)
    (base / "default" / "VECDUEL.VEC").write_bytes(duel)
    print(f"Generated vec_bios_gen.h ({len(bios)} B), ASTEROID.VEC ({len(ast)} B), VECDUEL.VEC ({len(duel)} B)")

if __name__ == "__main__":
    main()
