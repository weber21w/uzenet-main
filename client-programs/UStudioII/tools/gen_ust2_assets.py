#!/usr/bin/env python3
"""
Generate clean-room RCA Studio II (1977) COSMAC CDP1802 BIOS + 3 authentic .ST2 games:
  - st2_bios_gen.h  ($0000-$03FF, 100% native COSMAC 1802 machine code)
  - default/ST2FREEW.ST2 ("Freeway 1977" — multi-lane highway traffic dodger)
  - default/ST2SPACE.ST2 ("Space War 77" — starship laser shooter vs alien wave)
  - default/ST2TENNS.ST2 ("Tennis 2P"    — 2-Player simultaneous Studio II tennis + Solo AI)

All cartridges use the standard community "RCA2" .ST2 256-byte header format,
direct 64x32 CDP1861 Pixie VRAM ($0900-$09FF), real OUT 2 + B3/B4 keypad scanning,
and real SEQ/REQ Q-pin 600 Hz piezo buzzer audio!
"""
import os
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_BIOS = os.path.join(ROOT, "st2_bios_gen.h")
OUT_DIR = os.path.join(ROOT, "default")


class Asm1802:
    """Clean two-pass RCA COSMAC CDP1802 assembler."""
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (off, kind, lbl) kind in ('lo8', 'abs16')

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        assert name not in self.labels, f"Duplicate label {name}"
        self.labels[name] = self.pc

    def pad_to(self, addr, fill=0xC4):
        assert addr >= self.pc, f"pad_to 0x{addr:04X} < pc 0x{self.pc:04X}"
        self.buf.extend([fill] * (addr - self.pc))

    def db(self, *vals):
        for v in vals:
            self.buf.append(v & 0xFF)

    def _lo8(self, lbl):
        self.fixups.append((len(self.buf), "lo8", lbl))
        self.buf.append(0)

    def _abs16(self, lbl):
        self.fixups.append((len(self.buf), "abs16", lbl))
        self.buf.extend([0, 0])

    # Core COSMAC CDP1802 instructions
    def idl(self):         self.db(0x00)
    def ldn(self, n):      self.db(0x00 | (n & 0xF))
    def inc(self, n):      self.db(0x10 | (n & 0xF))
    def dec(self, n):      self.db(0x20 | (n & 0xF))
    def lda(self, n):      self.db(0x40 | (n & 0xF))
    def str_(self, n):     self.db(0x50 | (n & 0xF))
    def irx(self):         self.db(0x60)
    def out(self, p):      self.db(0x60 | (p & 7))
    def inp(self, p):      self.db(0x68 | (p & 7))
    def ret(self):         self.db(0x70)
    def dis(self):         self.db(0x71)
    def ldxa(self):        self.db(0x72)
    def stxd(self):        self.db(0x73)
    def adc(self):         self.db(0x74)
    def sdb(self):         self.db(0x75)
    def shrc(self):        self.db(0x76)
    def smb(self):         self.db(0x77)
    def sav(self):         self.db(0x78)
    def mark(self):        self.db(0x79)
    def req(self):         self.db(0x7A)
    def seq(self):         self.db(0x7B)
    def adci(self, v):     self.db(0x7C, v)
    def sdbi(self, v):     self.db(0x7D, v)
    def shlc(self):        self.db(0x7E)
    def smbi(self, v):     self.db(0x7F, v)
    def glo(self, n):      self.db(0x80 | (n & 0xF))
    def ghi(self, n):      self.db(0x90 | (n & 0xF))
    def plo(self, n):      self.db(0xA0 | (n & 0xF))
    def phi(self, n):      self.db(0xB0 | (n & 0xF))
    def sep(self, n):      self.db(0xD0 | (n & 0xF))
    def sex(self, n):      self.db(0xE0 | (n & 0xF))
    def ldx(self):         self.db(0xF0)
    def or_(self):         self.db(0xF1)
    def and_(self):        self.db(0xF2)
    def xor(self):         self.db(0xF3)
    def add(self):         self.db(0xF4)
    def sd(self):          self.db(0xF5)
    def shr(self):         self.db(0xF6)
    def sm(self):          self.db(0xF7)
    def ldi(self, v):      self.db(0xF8, v)
    def ori(self, v):      self.db(0xF9, v)
    def ani(self, v):      self.db(0xFA, v)
    def xri(self, v):      self.db(0xFB, v)
    def adi(self, v):      self.db(0xFC, v)
    def sdi(self, v):      self.db(0xFD, v)
    def shl(self):         self.db(0xFE)
    def smi(self, v):      self.db(0xFF, v)
    def nop(self):         self.db(0xC4)

    # Short branches (same 256-byte page!)
    def br(self, lbl):     self.db(0x30); self._lo8(lbl)
    def bq(self, lbl):     self.db(0x31); self._lo8(lbl)
    def bz(self, lbl):     self.db(0x32); self._lo8(lbl)
    def bdf(self, lbl):    self.db(0x33); self._lo8(lbl)
    def b1(self, lbl):     self.db(0x34); self._lo8(lbl)
    def b3(self, lbl):     self.db(0x36); self._lo8(lbl)
    def b4(self, lbl):     self.db(0x37); self._lo8(lbl)
    def bnq(self, lbl):    self.db(0x39); self._lo8(lbl)
    def bnz(self, lbl):    self.db(0x3A); self._lo8(lbl)
    def bnf(self, lbl):    self.db(0x3B); self._lo8(lbl)
    def bn1(self, lbl):    self.db(0x3C); self._lo8(lbl)
    def bn3(self, lbl):    self.db(0x3E); self._lo8(lbl)
    def bn4(self, lbl):    self.db(0x3F); self._lo8(lbl)

    # Long branches (anywhere in 64K!)
    def lbr(self, lbl):    self.db(0xC0); self._abs16(lbl)
    def lbq(self, lbl):    self.db(0xC1); self._abs16(lbl)
    def lbz(self, lbl):    self.db(0xC2); self._abs16(lbl)
    def lbdf(self, lbl):   self.db(0xC3); self._abs16(lbl)
    def lbnq(self, lbl):   self.db(0xC9); self._abs16(lbl)
    def lbnz(self, lbl):   self.db(0xCA); self._abs16(lbl)
    def lbnf(self, lbl):   self.db(0xCB); self._abs16(lbl)

    # Macro helpers
    def load_r(self, reg, val):
        if isinstance(val, str):
            # Resolve label into reg via hi/lo fixups
            self.ldi(0)
            self.fixups.append((len(self.buf) - 1, "hi8", val))
            self.phi(reg)
            self.ldi(0)
            self.fixups.append((len(self.buf) - 1, "lo8_any", val))
            self.plo(reg)
        else:
            self.ldi((val >> 8) & 0xFF); self.phi(reg)
            self.ldi(val & 0xFF);        self.plo(reg)

    def call_sub(self, addr):
        """Fast 1802 SEP 6 subroutine call (BIOS routines return via SEP 3)."""
        self.load_r(6, addr)
        self.sep(6)

    def ld_var(self, addr):
        """Load RAM byte [$08xx] into D using R[15]."""
        self.ldi(addr & 0xFF); self.plo(15)
        self.ldn(15)

    def st_var(self, addr):
        """Store D into RAM byte [$08xx] using R[15]."""
        self.plo(14)  # preserve D in R14.lo? No, STR preserves D!
        # Wait: changing R15.lo clobbers D! So use R15 pointing to addr directly:
        raise RuntimeError("Use st_v helper with preserved value")

    def build(self, size):
        out = bytearray(self.buf)
        for off, kind, lbl in self.fixups:
            if isinstance(lbl, int):
                tgt = lbl
            else:
                assert lbl in self.labels, f"Missing label {lbl}"
                tgt = self.labels[lbl]
            if kind == "abs16":
                struct.pack_into(">H", out, off, tgt)
            elif kind == "hi8":
                out[off] = (tgt >> 8) & 0xFF
            elif kind == "lo8_any":
                out[off] = tgt & 0xFF
            elif kind == "lo8":
                # CDP1802 short branch must target same 256-byte page as the imm byte!
                src_page = (self.org + off) & 0xFF00
                tgt_page = tgt & 0xFF00
                assert src_page == tgt_page, (
                    f"Short branch page mismatch for {lbl}: src=0x{self.org+off:04X} tgt=0x{tgt:04X}"
                )
                out[off] = tgt & 0xFF
        assert len(out) <= size, f"Image overflow: {len(out)} > {size}"
        out.extend([0xC4] * (size - len(out)))
        return bytes(out)


# =========================================================================
# Clean-Room RCA Studio II COSMAC 1802 BIOS Vectors ($0000-$03FF)
# Convention:
#   Main game runs with P = 3, X = 2 (stack at $08FF down), R[15].hi = 0x08 (var page!)
#   Subroutines called via `load_r(6, BIOS_xxx); sep(6)` and return via `sep(3)`!
# =========================================================================
BIOS_CLRSCRN = 0x0040  # Clears $0900-$09FF (64x32 Pixie VRAM)
BIOS_PLOT    = 0x0070  # R[8].lo=x(0..63), R[8].hi=y(0..31), R[9].lo=1(set)/0(clr)
BIOS_RECT    = 0x0100  # R[8].lo=x, R[8].hi=y, R[9].lo=col(1/0), R[10].lo=w, R[10].hi=h
BIOS_DIGIT   = 0x0160  # R[8].lo=x, R[8].hi=y, R[9].lo=digit(0..9) (draws 4x5 digit, clearing bg!)
BIOS_KEY_P1  = 0x0260  # R[9].lo=key(0..9) -> D=1 if P1 pressed else 0
BIOS_KEY_P2  = 0x0280  # R[9].lo=key(0..9) -> D=1 if P2 pressed else 0
BIOS_BITMASK = 0x0200  # 8 bytes: 80 40 20 10 08 04 02 01
BIOS_FONT    = 0x0210  # 10 x 5 bytes: crisp 4x5 numerals 0..9 (in top 4 bits of each byte)


def build_bios():
    a = Asm1802(0x0000)

    # $0000: Cold Boot (starts with P=0, R[0]=$0000)
    a.req()
    a.load_r(2, 0x08FF)
    a.sex(2)
    a.load_r(15, 0x0800)  # R[15].hi = $08 for fast variable access
    a.load_r(3, 0x0400)   # Cartridge entry at $0400
    a.sep(3)              # Switch P=3 -> start cartridge!

    # $0040: BIOS_CLRSCRN — zeroes $0900-$09FF (4x unrolled -> 64 iterations!)
    a.pad_to(BIOS_CLRSCRN)
    a.load_r(7, 0x0900)
    a.ldi(64); a.plo(11)
    a.label("cls_lp")
    a.ldi(0)
    a.str_(7); a.inc(7)
    a.str_(7); a.inc(7)
    a.str_(7); a.inc(7)
    a.str_(7); a.inc(7)
    a.dec(11); a.glo(11); a.bnz("cls_lp")
    a.sep(3)

    # $0070: BIOS_PLOT — R8.lo=x(0..63), R8.hi=y(0..31), R9.lo=col(1=set,0=clr)
    # Preserves R8, R9, R10! Uses R7 (vram ptr), R11 (mask ptr/tmp), R12.lo (mask)
    a.pad_to(BIOS_PLOT)
    # vram_lo = (y << 3) | (x >> 3)
    a.ghi(8); a.ani(0x1F); a.shl(); a.shl(); a.shl(); a.plo(7)
    a.glo(8); a.ani(0x3F); a.shr(); a.shr(); a.shr()
    a.str_(2); a.glo(7); a.or_(); a.plo(7)
    a.ldi(0x09); a.phi(7)
    # mask = BIOS_BITMASK[x & 7]
    a.ldi(BIOS_BITMASK >> 8); a.phi(11)
    a.glo(8); a.ani(0x07); a.plo(11)
    a.ldn(11); a.plo(12)  # R12.lo = bit mask
    a.glo(9); a.bz("plot_clr")
    # Set bit: mem[R7] |= mask
    a.glo(12); a.str_(2); a.ldn(7); a.or_(); a.str_(7)
    a.sep(3)
    a.label("plot_clr")
    # Clear bit: mem[R7] &= ~mask
    a.glo(12); a.xri(0xFF); a.str_(2); a.ldn(7); a.and_(); a.str_(7)
    a.sep(3)

    # $00D0: BIOS_RECT — R8.lo=x, R8.hi=y, R9.lo=col(1/0), R10.lo=w, R10.hi=h
    # Preserves R8, R9, R10! Uses R7, R11, R12, R13 (cur_x/cur_y), R14 (cnt_x/cnt_y)
    a.pad_to(BIOS_RECT)
    a.ghi(8); a.phi(13)   # R13.hi = cur_y
    a.ghi(10); a.phi(14)  # R14.hi = cnt_y
    a.label("rect_y")
    a.glo(8); a.plo(13)   # R13.lo = cur_x
    a.glo(10); a.plo(14)  # R14.lo = cnt_x
    a.label("rect_x")
    # Inline plot at (R13.lo, R13.hi)
    a.ghi(13); a.ani(0x1F); a.shl(); a.shl(); a.shl(); a.plo(7)
    a.glo(13); a.ani(0x3F); a.shr(); a.shr(); a.shr()
    a.str_(2); a.glo(7); a.or_(); a.plo(7)
    a.ldi(0x09); a.phi(7)
    a.ldi(BIOS_BITMASK >> 8); a.phi(11)
    a.glo(13); a.ani(0x07); a.plo(11)
    a.ldn(11); a.plo(12)
    a.glo(9); a.bz("rx_clr")
    a.glo(12); a.str_(2); a.ldn(7); a.or_(); a.str_(7)
    a.br("rx_next")
    a.label("rx_clr")
    a.glo(12); a.xri(0xFF); a.str_(2); a.ldn(7); a.and_(); a.str_(7)
    a.label("rx_next")
    a.glo(13); a.adi(1); a.plo(13)
    a.glo(14); a.smi(1); a.plo(14); a.bnz("rect_x")
    a.ghi(13); a.adi(1); a.phi(13)
    a.ghi(14); a.smi(1); a.phi(14); a.bnz("rect_y")
    a.sep(3)

    # $0140: BIOS_DIGIT — R8.lo=x, R8.hi=y, R9.lo=digit(0..9)
    # Draws 4x5 digit (overwriting both set & clear pixels!)
    a.pad_to(BIOS_DIGIT)
    # font_ptr (R14) = BIOS_FONT + digit * 5
    a.glo(9); a.ani(0x0F)
    a.str_(2)
    a.shl(); a.shl(); a.add()  # D = digit*4 + digit = digit*5
    a.adi(BIOS_FONT & 0xFF); a.plo(14)
    a.ldi(BIOS_FONT >> 8);   a.phi(14)
    a.ghi(8); a.phi(13)  # cur_y = y
    a.ldi(5); a.phi(12)  # row_cnt = 5
    a.label("dig_row")
    a.lda(14); a.plo(10)  # R10.lo = row bits (b7..b4)
    a.glo(8);  a.plo(13)  # cur_x = x
    a.ldi(4);  a.phi(10)  # col_cnt = 4
    a.label("dig_col")
    # Compute VRAM addr for (R13.lo, R13.hi)
    a.ghi(13); a.ani(0x1F); a.shl(); a.shl(); a.shl(); a.plo(7)
    a.glo(13); a.ani(0x3F); a.shr(); a.shr(); a.shr()
    a.str_(2); a.glo(7); a.or_(); a.plo(7)
    a.ldi(0x09); a.phi(7)
    a.ldi(BIOS_BITMASK >> 8); a.phi(11)
    a.glo(13); a.ani(0x07); a.plo(11)
    a.ldn(11); a.plo(12)  # mask
    a.glo(10); a.shl(); a.plo(10)  # shift MSB into DF!
    a.bnf("dig_clr")
    a.glo(12); a.str_(2); a.ldn(7); a.or_(); a.str_(7)
    a.br("dig_nxt")
    a.label("dig_clr")
    a.glo(12); a.xri(0xFF); a.str_(2); a.ldn(7); a.and_(); a.str_(7)
    a.label("dig_nxt")
    a.glo(13); a.adi(1); a.plo(13)
    a.ghi(10); a.smi(1); a.phi(10); a.bnz("dig_col")
    a.ghi(13); a.adi(1); a.phi(13)
    a.ghi(12); a.smi(1); a.phi(12); a.bnz("dig_row")
    a.sep(3)

    # $0200: Bitmask lookup table
    a.pad_to(BIOS_BITMASK)
    a.db(0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01)

    # $0210: Crisp 4x5 RCA Studio II score digits 0..9 (in bits 7..4)
    a.pad_to(BIOS_FONT)
    font = [
        (0xF0, 0x90, 0x90, 0x90, 0xF0),  # 0
        (0x20, 0x60, 0x20, 0x20, 0x70),  # 1
        (0xF0, 0x10, 0xF0, 0x80, 0xF0),  # 2
        (0xF0, 0x10, 0xF0, 0x10, 0xF0),  # 3
        (0x90, 0x90, 0xF0, 0x10, 0x10),  # 4
        (0xF0, 0x80, 0xF0, 0x10, 0xF0),  # 5
        (0xF0, 0x80, 0xF0, 0x90, 0xF0),  # 6
        (0xF0, 0x10, 0x20, 0x20, 0x20),  # 7
        (0xF0, 0x90, 0xF0, 0x90, 0xF0),  # 8
        (0xF0, 0x90, 0xF0, 0x10, 0xF0),  # 9
    ]
    for g in font:
        a.db(*g)

    # $0260: BIOS_KEY_P1 — R9.lo = key(0..9) -> D = 1 if pressed else 0
    a.pad_to(BIOS_KEY_P1)
    a.glo(9); a.str_(2)
    a.out(2); a.dec(2)  # OUT 2 increments R[2], so DEC 2 restores R[2]!
    a.b3("kp1_yes")
    a.ldi(0); a.sep(3)
    a.label("kp1_yes")
    a.ldi(1); a.sep(3)

    # $0280: BIOS_KEY_P2 — R9.lo = key(0..9) -> D = 1 if pressed else 0
    a.pad_to(BIOS_KEY_P2)
    a.glo(9); a.str_(2)
    a.out(2); a.dec(2)
    a.b4("kp2_yes")
    a.ldi(0); a.sep(3)
    a.label("kp2_yes")
    a.ldi(1); a.sep(3)

    raw = a.build(0x02B0)
    print(f"[BIOS] Built st2_bios_rom: {len(raw)} bytes")
    return raw


def make_st2_rom(code_bytes, tag8, desc32):
    """Wrap up to 1024 B ($0400-$07FF) or 2560 B ($0400-$07FF + $0A00-$0FFF) into valid 'RCA2' .ST2."""
    n_pages = (len(code_bytes) + 255) // 256
    padded = code_bytes + bytes([0xC4] * (n_pages * 256 - len(code_bytes)))
    hdr = bytearray(256)
    hdr[0:4] = b"RCA2"
    hdr[4] = n_pages + 1
    hdr[5] = 1
    hdr[6] = 0
    hdr[7] = 0
    t = tag8.encode("ascii")[:8]
    hdr[8:8 + len(t)] = t
    d = desc32.encode("ascii")[:32]
    hdr[16:16 + len(d)] = d
    # Map first 4 pages -> $0400-$07FF (pages 4..7), extra pages -> $0A00-$0FFF (pages 10..15)
    for idx in range(n_pages):
        pg = (4 + idx) if idx < 4 else (10 + (idx - 4))
        assert pg < 16
        hdr[48 + pg] = idx + 1
    return bytes(hdr) + padded


def emit_ram_ld(a, var_lo):
    a.ldi(var_lo); a.plo(15); a.ldn(15)


def emit_ram_st(a, var_lo):
    # Save D on stack (R[2]), set R[15].lo = var_lo, reload D, store to R[15]
    a.str_(2); a.ldi(var_lo); a.plo(15); a.ldn(2); a.str_(15)


def emit_ram_set(a, var_lo, imm):
    a.ldi(var_lo); a.plo(15); a.ldi(imm); a.str_(15)


def emit_ram_inc(a, var_lo):
    a.ldi(var_lo); a.plo(15); a.ldn(15); a.adi(1); a.str_(15)


def emit_ram_dec(a, var_lo):
    a.ldi(var_lo); a.plo(15); a.ldn(15); a.smi(1); a.str_(15)


def emit_rect(a, x_var_or_imm, y_var_or_imm, w, h, col):
    if isinstance(x_var_or_imm, str):
        emit_ram_ld(a, int(x_var_or_imm[1:], 16))
    else:
        a.ldi(x_var_or_imm)
    a.plo(8)
    if isinstance(y_var_or_imm, str):
        emit_ram_ld(a, int(y_var_or_imm[1:], 16))
    else:
        a.ldi(y_var_or_imm)
    a.phi(8)
    a.ldi(col); a.plo(9)
    a.ldi(w); a.plo(10)
    a.ldi(h); a.phi(10)
    a.call_sub(BIOS_RECT)


def emit_key(a, p_num, key_num):
    a.ldi(key_num); a.plo(9)
    a.call_sub(BIOS_KEY_P1 if p_num == 1 else BIOS_KEY_P2)


# =========================================================================
# Game 1: ST2FREEW.ST2 — "Freeway 1977" (Multi-Lane Highway Traffic Dodger)
# =========================================================================
def build_st2_freeway():
    # RAM vars ($0800..$081F)
    V_PX    = 0x00  # Player car X (14..46)
    V_PY    = 0x01  # Player car Y (24)
    V_C1X   = 0x02  # Oncoming car 1 X
    V_C1Y   = 0x03  # Oncoming car 1 Y
    V_C2X   = 0x04  # Oncoming car 2 X
    V_C2Y   = 0x05  # Oncoming car 2 Y
    V_C3X   = 0x06  # Oncoming car 3 X
    V_C3Y   = 0x07  # Oncoming car 3 Y
    V_SCORE = 0x08  # Score (0..99)
    V_BEEP  = 0x09  # Q-pin buzzer timer
    V_TICK  = 0x0A  # Frame divider
    V_DASH  = 0x0B  # Center dashed stripe phase (0..3)
    V_RNG   = 0x0C  # LFSR seed

    a = Asm1802(0x0400)
    a.call_sub(BIOS_CLRSCRN)

    # Init state
    emit_ram_set(a, V_PX, 30)
    emit_ram_set(a, V_PY, 25)
    emit_ram_set(a, V_C1X, 16); emit_ram_set(a, V_C1Y, 2)
    emit_ram_set(a, V_C2X, 30); emit_ram_set(a, V_C2Y, 12)
    emit_ram_set(a, V_C3X, 42); emit_ram_set(a, V_C3Y, 20)
    emit_ram_set(a, V_SCORE, 0)
    emit_ram_set(a, V_BEEP, 6)
    emit_ram_set(a, V_TICK, 0)
    emit_ram_set(a, V_DASH, 0)
    emit_ram_set(a, V_RNG, 0x5A)

    # Draw permanent left & right highway guardrails (x=10..11, x=52..53, y=0..31)
    emit_rect(a, 10, 0, 2, 32, 1)
    emit_rect(a, 52, 0, 2, 32, 1)
    # Initial score "0" at top-left (x=2, y=2)
    a.ldi(2); a.plo(8); a.ldi(2); a.phi(8); a.ldi(0); a.plo(9); a.call_sub(BIOS_DIGIT)

    # ---- Main 60 Hz Loop ----
    a.label("fw_loop")
    a.idl()  # 60 Hz sync!

    # Q-pin buzzer timer
    emit_ram_ld(a, V_BEEP); a.lbz("fw_qoff")
    a.smi(1); a.str_(15); a.seq(); a.lbr("fw_qdone")
    a.label("fw_qoff"); a.req()
    a.label("fw_qdone")

    # Erase player car & 3 oncoming cars
    emit_rect(a, "$00", "$01", 4, 5, 0)
    emit_rect(a, "$02", "$03", 4, 4, 0)
    emit_rect(a, "$04", "$05", 4, 4, 0)
    emit_rect(a, "$06", "$07", 4, 4, 0)

    # Read P1 Keypad: 4=Left, 6=Right, 2=Up, 8=Down
    emit_key(a, 1, 4); a.lbz("fw_chk_r")
    emit_ram_ld(a, V_PX); a.smi(15); a.lbnf("fw_chk_r")
    emit_ram_dec(a, V_PX)
    a.label("fw_chk_r")
    emit_key(a, 1, 6); a.lbz("fw_chk_u")
    emit_ram_ld(a, V_PX); a.smi(46); a.lbdf("fw_chk_u")
    emit_ram_inc(a, V_PX)
    a.label("fw_chk_u")
    emit_key(a, 1, 2); a.lbz("fw_chk_d")
    emit_ram_ld(a, V_PY); a.smi(15); a.lbnf("fw_chk_d")
    emit_ram_dec(a, V_PY)
    a.label("fw_chk_d")
    emit_key(a, 1, 8); a.lbz("fw_mv_done")
    emit_ram_ld(a, V_PY); a.smi(26); a.lbdf("fw_mv_done")
    emit_ram_inc(a, V_PY)
    a.label("fw_mv_done")

    # Advance traffic every 2 frames
    emit_ram_inc(a, V_TICK)
    a.ani(1); a.lbnz("fw_draw")

    # Helper to move oncoming car down & wrap with pseudo-random lane
    for idx, (vx, vy, lane_x) in enumerate([(V_C1X, V_C1Y, 16), (V_C2X, V_C2Y, 30), (V_C3X, V_C3Y, 43)]):
        emit_ram_inc(a, vy)
        a.smi(28); a.lbnf(f"fw_c{idx}_ok")
        emit_ram_set(a, vy, 0)
        emit_ram_ld(a, V_RNG); a.adi(13); a.xri(0x37); a.str_(15)
        a.ani(0x18); a.adi(14); emit_ram_st(a, vx)
        emit_ram_inc(a, V_SCORE)
        a.smi(10); a.lbnf(f"fw_s{idx}_ok")
        emit_ram_set(a, V_SCORE, 0)
        a.label(f"fw_s{idx}_ok")
        a.ldi(2); a.plo(8); a.ldi(2); a.phi(8)
        emit_ram_ld(a, V_SCORE); a.plo(9); a.call_sub(BIOS_DIGIT)
        emit_ram_set(a, V_BEEP, 3)
        a.label(f"fw_c{idx}_ok")

    # Collision check with car 1..3: |px - cx| < 4 and |py - cy| < 4
    for idx, (vx, vy) in enumerate([(V_C1X, V_C1Y), (V_C2X, V_C2Y), (V_C3X, V_C3Y)]):
        emit_ram_ld(a, vx); a.str_(2); emit_ram_ld(a, V_PX); a.sm(); a.adi(3)
        a.smi(7); a.lbdf(f"fw_nh{idx}")
        emit_ram_ld(a, vy); a.str_(2); emit_ram_ld(a, V_PY); a.sm(); a.adi(3)
        a.smi(7); a.lbdf(f"fw_nh{idx}")
        emit_ram_set(a, vy, 0)
        emit_ram_set(a, V_SCORE, 0)
        a.ldi(2); a.plo(8); a.ldi(2); a.phi(8); a.ldi(0); a.plo(9); a.call_sub(BIOS_DIGIT)
        emit_ram_set(a, V_BEEP, 14)
        a.label(f"fw_nh{idx}")

    # ---- Draw all cars & center dashed divider ----
    a.label("fw_draw")
    # Center dotted highway line at x=31 (loop y = 2, 8, 14, 20, 26)
    a.ldi(31); a.plo(8); a.ldi(2); a.phi(8); a.ldi(1); a.plo(9)
    a.label("fw_dash_lp")
    a.call_sub(BIOS_PLOT)
    a.ghi(8); a.adi(6); a.phi(8)
    a.smi(30); a.lbnf("fw_dash_lp")
    emit_rect(a, "$00", "$01", 4, 5, 1)
    emit_rect(a, "$02", "$03", 4, 4, 1)
    emit_rect(a, "$04", "$05", 4, 4, 1)
    emit_rect(a, "$06", "$07", 4, 4, 1)
    a.lbr("fw_loop")

    code = a.build(1024)
    st2 = make_st2_rom(code, "ST2FREEW", "Freeway 1977 - RCA Studio II")
    print(f"[ROM] ST2FREEW.ST2: code={len(a.buf)}/1024 B, file={len(st2)} B")
    return st2


# =========================================================================
# Game 2: ST2SPACE.ST2 — "Space War 77" (Starship Laser vs Alien Wave)
# =========================================================================
def build_st2_space():
    V_PX    = 0x00  # Ship X (6..54)
    V_BX    = 0x01  # Player bolt X
    V_BY    = 0x02  # Player bolt Y (0 = inactive)
    V_A1X   = 0x03  # Alien 1 X
    V_A1Y   = 0x04  # Alien 1 Y
    V_A2X   = 0x05  # Alien 2 X
    V_A2Y   = 0x06  # Alien 2 Y
    V_ADIR  = 0x07  # Alien sweep dir (0=right, 1=left)
    V_SCORE = 0x08  # Score (0..9)
    V_BEEP  = 0x09  # Q-pin buzzer timer
    V_TICK  = 0x0A  # Frame counter
    V_EBX   = 0x0B  # Enemy bomb X
    V_EBY   = 0x0C  # Enemy bomb Y (0 = inactive)

    a = Asm1802(0x0400)
    a.call_sub(BIOS_CLRSCRN)

    emit_ram_set(a, V_PX, 28)
    emit_ram_set(a, V_BX, 30); emit_ram_set(a, V_BY, 0)
    emit_ram_set(a, V_A1X, 12); emit_ram_set(a, V_A1Y, 8)
    emit_ram_set(a, V_A2X, 38); emit_ram_set(a, V_A2Y, 13)
    emit_ram_set(a, V_ADIR, 0)
    emit_ram_set(a, V_SCORE, 0)
    emit_ram_set(a, V_BEEP, 6)
    emit_ram_set(a, V_TICK, 0)
    emit_ram_set(a, V_EBX, 20); emit_ram_set(a, V_EBY, 0)

    # Top starfield bar & score
    emit_rect(a, 0, 6, 64, 1, 1)
    a.ldi(2); a.plo(8); a.ldi(0); a.phi(8); a.ldi(0); a.plo(9); a.call_sub(BIOS_DIGIT)

    a.label("sp_loop")
    a.idl()

    # Buzzer
    emit_ram_ld(a, V_BEEP); a.lbz("sp_qoff")
    a.smi(1); a.str_(15); a.seq(); a.lbr("sp_qdone")
    a.label("sp_qoff"); a.req()
    a.label("sp_qdone")

    # Erase ship (5x2 base + 1x1 turret), aliens (5x2 each), bolts
    emit_rect(a, "$00", 29, 5, 2, 0)
    emit_ram_ld(a, V_PX); a.adi(2); a.plo(8); a.ldi(28); a.phi(8); a.ldi(0); a.plo(9); a.call_sub(BIOS_PLOT)
    emit_rect(a, "$03", "$04", 5, 2, 0)
    emit_rect(a, "$05", "$06", 5, 2, 0)
    emit_ram_ld(a, V_BY); a.lbz("sp_eb0")
    emit_rect(a, "$01", "$02", 1, 2, 0)
    a.label("sp_eb0")
    emit_ram_ld(a, V_EBY); a.lbz("sp_eeb0")
    emit_rect(a, "$0B", "$0C", 1, 2, 0)
    a.label("sp_eeb0")

    # Controls: 4=Left, 6=Right, 0 or 5=Fire
    emit_key(a, 1, 4); a.lbz("sp_cr")
    emit_ram_ld(a, V_PX); a.smi(3); a.lbnf("sp_cr")
    emit_ram_dec(a, V_PX)
    a.label("sp_cr")
    emit_key(a, 1, 6); a.lbz("sp_cf")
    emit_ram_ld(a, V_PX); a.smi(56); a.lbdf("sp_cf")
    emit_ram_inc(a, V_PX)
    a.label("sp_cf")
    emit_ram_ld(a, V_BY); a.lbnz("sp_bolt_mv")
    emit_key(a, 1, 0); a.lbnz("sp_fire")
    emit_key(a, 1, 5); a.lbz("sp_bolt_done")
    a.label("sp_fire")
    emit_ram_ld(a, V_PX); a.adi(2); emit_ram_st(a, V_BX)
    emit_ram_set(a, V_BY, 26)
    emit_ram_set(a, V_BEEP, 3)
    a.lbr("sp_bolt_done")

    a.label("sp_bolt_mv")
    emit_ram_dec(a, V_BY)
    a.smi(8); a.lbdf("sp_bolt_done")
    emit_ram_set(a, V_BY, 0)
    a.label("sp_bolt_done")

    # Move aliens every 2 frames
    emit_ram_inc(a, V_TICK)
    a.ani(1); a.lbnz("sp_hit_chk")

    emit_ram_ld(a, V_ADIR); a.lbnz("sp_al_l")
    emit_ram_inc(a, V_A1X)
    emit_ram_inc(a, V_A2X)
    a.smi(56); a.lbnf("sp_al_done")
    emit_ram_set(a, V_ADIR, 1); a.lbr("sp_al_done")
    a.label("sp_al_l")
    emit_ram_dec(a, V_A1X)
    emit_ram_dec(a, V_A2X)
    emit_ram_ld(a, V_A1X); a.smi(4); a.lbdf("sp_al_done")
    emit_ram_set(a, V_ADIR, 0)
    a.label("sp_al_done")

    # Enemy bomb drop & move
    emit_ram_ld(a, V_EBY); a.lbnz("sp_eb_mv")
    emit_ram_ld(a, V_A1X); a.adi(2); emit_ram_st(a, V_EBX)
    emit_ram_ld(a, V_A1Y); a.adi(2); emit_ram_st(a, V_EBY)
    a.lbr("sp_hit_chk")
    a.label("sp_eb_mv")
    emit_ram_inc(a, V_EBY)
    a.smi(30); a.lbnf("sp_hit_chk")
    emit_ram_set(a, V_EBY, 0)

    # Check player bolt hitting Alien 1 or Alien 2
    a.label("sp_hit_chk")
    emit_ram_ld(a, V_BY); a.lbz("sp_draw")
    for idx, (ax, ay, rx) in enumerate([(V_A1X, V_A1Y, 10), (V_A2X, V_A2Y, 36)]):
        emit_ram_ld(a, ax); a.str_(2); emit_ram_ld(a, V_BX); a.sm()
        a.smi(5); a.lbdf(f"sp_nh{idx}")
        emit_ram_ld(a, ay); a.str_(2); emit_ram_ld(a, V_BY); a.sm(); a.adi(1)
        a.smi(4); a.lbdf(f"sp_nh{idx}")
        emit_ram_set(a, V_BY, 0)
        emit_ram_set(a, ax, rx)
        emit_ram_inc(a, V_SCORE)
        a.smi(10); a.lbnf(f"sp_sc{idx}")
        emit_ram_set(a, V_SCORE, 0)
        a.label(f"sp_sc{idx}")
        a.ldi(2); a.plo(8); a.ldi(0); a.phi(8)
        emit_ram_ld(a, V_SCORE); a.plo(9); a.call_sub(BIOS_DIGIT)
        emit_ram_set(a, V_BEEP, 8)
        a.label(f"sp_nh{idx}")

    # ---- Draw all sprites ----
    a.label("sp_draw")
    emit_rect(a, "$00", 29, 5, 2, 1)
    emit_ram_ld(a, V_PX); a.adi(2); a.plo(8); a.ldi(28); a.phi(8); a.ldi(1); a.plo(9); a.call_sub(BIOS_PLOT)
    emit_rect(a, "$03", "$04", 5, 2, 1)
    emit_rect(a, "$05", "$06", 5, 2, 1)
    emit_ram_ld(a, V_BY); a.lbz("sp_db0")
    emit_rect(a, "$01", "$02", 1, 2, 1)
    a.label("sp_db0")
    emit_ram_ld(a, V_EBY); a.lbz("sp_deb0")
    emit_rect(a, "$0B", "$0C", 1, 2, 1)
    a.label("sp_deb0")
    a.lbr("sp_loop")

    code = a.build(1024)
    st2 = make_st2_rom(code, "ST2SPACE", "Space War 77 - RCA Studio II")
    print(f"[ROM] ST2SPACE.ST2: code={len(a.buf)}/1024 B, file={len(st2)} B")
    return st2


# =========================================================================
# Game 3: ST2TENNS.ST2 — "Tennis 2P" (2-Player Simultaneous Studio II Tennis + AI)
# =========================================================================
def build_st2_tennis():
    V_P1Y   = 0x00  # Left paddle Y (7..24)
    V_P2Y   = 0x01  # Right paddle Y (7..24)
    V_BX    = 0x02  # Ball X (2..60)
    V_BY    = 0x03  # Ball Y (7..29)
    V_BDX   = 0x04  # Ball DX (1 or 0xFF)
    V_BDY   = 0x05  # Ball DY (1 or 0xFF)
    V_S1    = 0x06  # P1 score (0..9)
    V_S2    = 0x07  # P2 score (0..9)
    V_BEEP  = 0x08  # Q-pin buzzer timer
    V_TICK  = 0x09  # Frame divider
    V_P2MAN = 0x0A  # 1 once P2 presses a key (enables 2P human control!)

    a = Asm1802(0x0400)
    a.call_sub(BIOS_CLRSCRN)

    a.ldi(15); emit_ram_st(a, V_P1Y)
    a.ldi(15); emit_ram_st(a, V_P2Y)
    a.ldi(31); emit_ram_st(a, V_BX)
    a.ldi(17); emit_ram_st(a, V_BY)
    a.ldi(1);  emit_ram_st(a, V_BDX)
    a.ldi(1);  emit_ram_st(a, V_BDY)
    a.ldi(0);  emit_ram_st(a, V_S1)
    a.ldi(0);  emit_ram_st(a, V_S2)
    a.ldi(6);  emit_ram_st(a, V_BEEP)
    a.ldi(0);  emit_ram_st(a, V_TICK)
    a.ldi(0);  emit_ram_st(a, V_P2MAN)

    # Top & bottom court walls (y=6, y=31)
    emit_rect(a, 0, 6,  64, 1, 1)
    emit_rect(a, 0, 31, 64, 1, 1)
    # Initial 0 - 0 score digits at top (x=20, x=40, y=0)
    a.ldi(20); a.plo(8); a.ldi(0); a.phi(8); a.ldi(0); a.plo(9); a.call_sub(BIOS_DIGIT)
    a.ldi(40); a.plo(8); a.ldi(0); a.phi(8); a.ldi(0); a.plo(9); a.call_sub(BIOS_DIGIT)

    a.label("tn_loop")
    a.idl()

    # Buzzer
    emit_ram_ld(a, V_BEEP); a.lbz("tn_qoff")
    a.smi(1); emit_ram_st(a, V_BEEP); a.seq(); a.lbr("tn_qdone")
    a.label("tn_qoff"); a.req()
    a.label("tn_qdone")

    # Erase paddles (2x6) & ball (2x2)
    emit_rect(a, 3,  "$00", 2, 6, 0)
    emit_rect(a, 59, "$01", 2, 6, 0)
    emit_rect(a, "$02", "$03", 2, 2, 0)

    # P1 Left Keypad: 2=Up, 8=Down
    emit_key(a, 1, 2); a.lbz("tn_p1d")
    emit_ram_ld(a, V_P1Y); a.smi(8); a.lbnf("tn_p1d")
    emit_ram_ld(a, V_P1Y); a.smi(1); emit_ram_st(a, V_P1Y)
    a.label("tn_p1d")
    emit_key(a, 1, 8); a.lbz("tn_p2")
    emit_ram_ld(a, V_P1Y); a.smi(25); a.lbdf("tn_p2")
    emit_ram_ld(a, V_P1Y); a.adi(1); emit_ram_st(a, V_P1Y)

    # P2 Right Keypad: 2=Up, 8=Down (switches from AI to 2P human as soon as P2 touches a key!)
    a.label("tn_p2")
    emit_key(a, 2, 2); a.lbz("tn_p2d")
    a.ldi(1); emit_ram_st(a, V_P2MAN)
    emit_ram_ld(a, V_P2Y); a.smi(8); a.lbnf("tn_p2d")
    emit_ram_ld(a, V_P2Y); a.smi(1); emit_ram_st(a, V_P2Y)
    a.label("tn_p2d")
    emit_key(a, 2, 8); a.lbz("tn_p2ai")
    a.ldi(1); emit_ram_st(a, V_P2MAN)
    emit_ram_ld(a, V_P2Y); a.smi(25); a.lbdf("tn_p2ai")
    emit_ram_ld(a, V_P2Y); a.adi(1); emit_ram_st(a, V_P2Y)

    a.label("tn_p2ai")
    emit_ram_ld(a, V_P2MAN); a.lbnz("tn_ball")
    # Simple solo AI tracks ball Y every other frame
    emit_ram_ld(a, V_TICK); a.ani(1); a.lbnz("tn_ball")
    emit_ram_ld(a, V_P2Y); a.adi(2); a.str_(2); emit_ram_ld(a, V_BY); a.sm()
    a.lbz("tn_ball"); a.lbnf("tn_ai_u")
    emit_ram_ld(a, V_P2Y); a.smi(25); a.lbdf("tn_ball")
    emit_ram_ld(a, V_P2Y); a.adi(1); emit_ram_st(a, V_P2Y); a.lbr("tn_ball")
    a.label("tn_ai_u")
    emit_ram_ld(a, V_P2Y); a.smi(8); a.lbnf("tn_ball")
    emit_ram_ld(a, V_P2Y); a.smi(1); emit_ram_st(a, V_P2Y)

    # Ball movement every frame
    a.label("tn_ball")
    emit_ram_ld(a, V_TICK); a.adi(1); emit_ram_st(a, V_TICK)
    emit_ram_ld(a, V_BDX); a.str_(2); emit_ram_ld(a, V_BX); a.add(); emit_ram_st(a, V_BX)
    emit_ram_ld(a, V_BDY); a.str_(2); emit_ram_ld(a, V_BY); a.add(); emit_ram_st(a, V_BY)

    # Top/bottom wall bounce (y <= 7 or y >= 29)
    emit_ram_ld(a, V_BY); a.smi(8); a.lbdf("tn_wb")
    a.ldi(1); emit_ram_st(a, V_BDY); a.ldi(2); emit_ram_st(a, V_BEEP)
    a.label("tn_wb")
    emit_ram_ld(a, V_BY); a.smi(29); a.lbnf("tn_pl")
    a.ldi(0xFF); emit_ram_st(a, V_BDY); a.ldi(2); emit_ram_st(a, V_BEEP)

    # Left paddle collision (bx == 5)
    a.label("tn_pl")
    emit_ram_ld(a, V_BX); a.xri(5); a.lbnz("tn_pr")
    emit_ram_ld(a, V_P1Y); a.str_(2); emit_ram_ld(a, V_BY); a.sm(); a.adi(1)
    a.smi(8); a.lbdf("tn_pr")
    a.ldi(1); emit_ram_st(a, V_BDX); a.ldi(4); emit_ram_st(a, V_BEEP)

    # Right paddle collision (bx == 57)
    a.label("tn_pr")
    emit_ram_ld(a, V_BX); a.xri(57); a.lbnz("tn_gl")
    emit_ram_ld(a, V_P2Y); a.str_(2); emit_ram_ld(a, V_BY); a.sm(); a.adi(1)
    a.smi(8); a.lbdf("tn_gl")
    a.ldi(0xFF); emit_ram_st(a, V_BDX); a.ldi(4); emit_ram_st(a, V_BEEP)

    # Goal check: bx <= 1 -> P2 scores; bx >= 61 -> P1 scores
    a.label("tn_gl")
    emit_ram_ld(a, V_BX); a.smi(2); a.lbdf("tn_gr")
    emit_ram_ld(a, V_S2); a.adi(1); emit_ram_st(a, V_S2)
    a.smi(10); a.lbnf("tn_s2ok"); a.ldi(0); emit_ram_st(a, V_S2)
    a.label("tn_s2ok")
    a.ldi(40); a.plo(8); a.ldi(0); a.phi(8); emit_ram_ld(a, V_S2); a.plo(9); a.call_sub(BIOS_DIGIT)
    a.ldi(31); emit_ram_st(a, V_BX); a.ldi(17); emit_ram_st(a, V_BY)
    a.ldi(1);  emit_ram_st(a, V_BDX); a.ldi(10); emit_ram_st(a, V_BEEP)
    a.lbr("tn_draw")

    a.label("tn_gr")
    emit_ram_ld(a, V_BX); a.smi(61); a.lbnf("tn_draw")
    emit_ram_ld(a, V_S1); a.adi(1); emit_ram_st(a, V_S1)
    a.smi(10); a.lbnf("tn_s1ok"); a.ldi(0); emit_ram_st(a, V_S1)
    a.label("tn_s1ok")
    a.ldi(20); a.plo(8); a.ldi(0); a.phi(8); emit_ram_ld(a, V_S1); a.plo(9); a.call_sub(BIOS_DIGIT)
    a.ldi(31); emit_ram_st(a, V_BX); a.ldi(17); emit_ram_st(a, V_BY)
    a.ldi(0xFF); emit_ram_st(a, V_BDX); a.ldi(10); emit_ram_st(a, V_BEEP)

    # ---- Draw center net, paddles & ball ----
    a.label("tn_draw")
    for yy in (8, 12, 16, 20, 24, 28):
        a.ldi(32); a.plo(8); a.ldi(yy); a.phi(8); a.ldi(1); a.plo(9); a.call_sub(BIOS_PLOT)
    emit_rect(a, 3,  "$00", 2, 6, 1)
    emit_rect(a, 59, "$01", 2, 6, 1)
    emit_rect(a, "$02", "$03", 2, 2, 1)
    a.lbr("tn_loop")

    code = a.build(1024)
    st2 = make_st2_rom(code, "ST2TENNS", "Tennis 2P - RCA Studio II")
    print(f"[ROM] ST2TENNS.ST2: code={len(a.buf)}/1024 B, file={len(st2)} B")
    return st2


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    bios = build_bios()
    lines = [
        "/* Auto-generated clean-room RCA Studio II COSMAC 1802 BIOS — DO NOT EDIT */",
        "#ifndef ST2_BIOS_GEN_H",
        "#define ST2_BIOS_GEN_H",
        "#include <stdint.h>",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#endif",
        f"#define ST2_BIOS_BYTES {len(bios)}u",
        f"static const uint8_t st2_bios_rom[{len(bios)}] PROGMEM = {{",
    ]
    for i in range(0, len(bios), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in bios[i:i + 16]) + ",")
    lines.append("};")
    lines.append("#endif")
    with open(OUT_BIOS, "w") as f:
        f.write("\n".join(lines) + "\n")

    for name, data in [
        ("ST2FREEW.ST2", build_st2_freeway()),
        ("ST2SPACE.ST2", build_st2_space()),
        ("ST2TENNS.ST2", build_st2_tennis()),
    ]:
        with open(os.path.join(OUT_DIR, name), "wb") as f:
            f.write(data)


if __name__ == "__main__":
    main()
