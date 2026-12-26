#!/usr/bin/env python3
"""
Generate UVMU (Sega Dreamcast VMU Sanyo LC8670) assets:
  1. vmu_vm_gen.h         (compiles vmu_vm.c via vmcc.py --stack 512)
  2. default/CHAOADV.VMS  (Real Sanyo LC8670 Chao Runner Adventure!)
  3. default/VMUBRK.VMS   (Real Sanyo LC8670 48x32 Brick Breaker!)
  4. default/VMUPONG.VMS  (Real Sanyo LC8670 1P/2P [NET2P] VMU Link Pong!)
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
VMCC = REPO / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"


class LC8670Asm:
    """Exact Sanyo LC8670 (Dreamcast VMU) Assembler."""
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self): return self.org + len(self.buf)
    def label(self, name): self.labels[name] = self.pc
    def emit(self, *bs): self.buf.extend(b & 0xFF for b in bs)
    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)): self.buf.extend(v)
            else: self.buf.append(v & 0xFF)
    def _r8(self, t): self.fixups.append((len(self.buf), 'r8', t)); self.buf.append(0)
    def _a16be(self, t): self.fixups.append((len(self.buf), 'a16be', t)); self.buf.extend((0, 0))
    def _d9(self, base_op, d9): self.emit(base_op | ((d9 >> 8) & 1), d9 & 0xFF)

    def nop(self): self.emit(0x00)
    def br(self, t): self.emit(0x01); self._r8(t)
    def callf(self, t): self.emit(0x20); self._a16be(t)
    def jmpf(self, t): self.emit(0x21); self._a16be(t)
    def ret(self): self.emit(0xA0)
    def bz(self, t): self.emit(0x80); self._r8(t)
    def bnz(self, t): self.emit(0x90); self._r8(t)
    def be_imm(self, imm, t): self.emit(0x31, imm); self._r8(t)
    def bne_imm(self, imm, t): self.emit(0x41, imm); self._r8(t)
    def ld(self, d9): self._d9(0x02, d9)
    def ld_ind(self, ri): self.emit(0x04 | (ri & 3))
    def st(self, d9): self._d9(0x12, d9)
    def st_ind(self, ri): self.emit(0x14 | (ri & 3))
    def mov(self, imm, d9): self._d9(0x22, d9); self.emit(imm)
    def mov_ind(self, imm, ri): self.emit(0x24 | (ri & 3), imm)
    def inc(self, d9): self._d9(0x62, d9)
    def dec(self, d9): self._d9(0x72, d9)
    def dbnz(self, d9, t): self._d9(0x52, d9); self._r8(t)
    def add_imm(self, imm): self.emit(0x81, imm)
    def add(self, d9): self._d9(0x82, d9)
    def sub_imm(self, imm): self.emit(0xA1, imm)
    def sub(self, d9): self._d9(0xA2, d9)
    def or_imm(self, imm): self.emit(0xD1, imm)
    def or_d(self, d9): self._d9(0xD2, d9)
    def and_imm(self, imm): self.emit(0xE1, imm)
    def and_d(self, d9): self._d9(0xE2, d9)
    def xor_imm(self, imm): self.emit(0xF1, imm)
    def push(self, d9): self._d9(0x60, d9)
    def pop(self, d9): self._d9(0x70, d9)
    def ror(self): self.emit(0xC0)
    def rol(self): self.emit(0xE0)
    def ldc(self): self.emit(0xC1)
    def bp(self, d8, bit, t): self.emit(0x68 | (bit & 7), d8 & 0xFF); self._r8(t)
    def bn(self, d8, bit, t): self.emit(0x58 | (bit & 7), d8 & 0xFF); self._r8(t)
    def set1(self, d8, bit): self.emit(0xE8 | (bit & 7), d8 & 0xFF)
    def clr1(self, d8, bit): self.emit(0xC8 | (bit & 7), d8 & 0xFF)
    def ld_tr_label(self, lbl):
        # Emit mov #lo, TRL; mov #hi, TRH using fixups
        self.emit(0x23, 0x04); self.fixups.append((len(self.buf), 'lo8', lbl)); self.buf.append(0)
        self.emit(0x23, 0x05); self.fixups.append((len(self.buf), 'hi8', lbl)); self.buf.append(0)

    def finish(self):
        for off, kind, t in self.fixups:
            addr = t if isinstance(t, int) else self.labels[t]
            if kind == 'a16be':
                self.buf[off] = (addr >> 8) & 0xFF
                self.buf[off + 1] = addr & 0xFF
            elif kind == 'lo8':
                self.buf[off] = addr & 0xFF
            elif kind == 'hi8':
                self.buf[off] = (addr >> 8) & 0xFF
            elif kind == 'r8':
                d = addr - (self.org + off + 1)
                if d < -128 or d > 127:
                    raise ValueError(f"r8 out of range ({d}) to {t} at 0x{self.org+off:04X}")
                self.buf[off] = d & 0xFF
        return bytes(self.buf)


# LC8670 Hardware SFR addresses ($100..$17F)
ACC   = 0x100
PSW   = 0x101
B_REG = 0x102
C_REG = 0x103
TRL   = 0x104
TRH   = 0x105
SP    = 0x106
PCON  = 0x107
T1CNT = 0x118
T1LC  = 0x11A
T1LR  = 0x11B
XBNK  = 0x125
P3    = 0x14C
P3_P2 = 0x14F

# RAM Indirect Pointers (Bank 0: $00=R0, $01=R1, $02=R2, $03=R3 -> @R2/@R3 hit $100+$ptr!)
R0, R1, R2, R3 = 0x00, 0x01, 0x02, 0x03

# Common RAM variables ($10..$3F)
V_PX   = 0x10
V_PY   = 0x11
V_TMP  = 0x12
V_TMP2 = 0x13
V_TICK = 0x14
V_BTMR = 0x15
V_P1   = 0x16
V_P2   = 0x17
V_RNG  = 0x18
V_USER = 0x20


def emit_vmu_lib(a):
    """Emit standard LC8670 XRAM 48x32 LCD pixel/rect/cls + piezo buzzer library."""
    a.jmpf("game_start")

    # --- cls: fast clear of all 16 rows in XBNK 0 and XBNK 1 (skip unused gap bytes!) ---
    a.label("cls")
    a.mov(0, XBNK); a.callf("cls_bk")
    a.mov(1, XBNK); a.callf("cls_bk")
    a.ret()
    a.label("cls_bk")
    a.mov(0x80, R2); a.mov(8, C_REG)
    a.label("cls_lp")
    for _ in range(12):
        a.mov_ind(0x00, 2); a.inc(R2)
    a.ld(R2); a.add_imm(4); a.st(R2)
    a.dec(C_REG); a.ld(C_REG); a.bnz("cls_lp")
    a.ret()

    # --- pset: plot pixel at (V_PX: 0..47, V_PY: 0..31) into real VMU XRAM! ---
    # XBNK = (y >= 16) ? 1 : 0; y' = y & 15
    # addr = 0x80 + (y' >> 1) * 16 + (y' & 1) * 6 + (x >> 3)
    # bit  = 0x80 >> (x & 7)
    a.label("pset")
    a.ld(V_PX); a.sub_imm(48); a.ld(PSW); a.and_imm(0x80); a.bnz("ps_xok"); a.ret()
    a.label("ps_xok")
    a.ld(V_PY); a.sub_imm(32); a.ld(PSW); a.and_imm(0x80); a.bnz("ps_yok"); a.ret()
    a.label("ps_yok")
    # Select XBNK = (V_PY >> 4) & 1
    a.ld(V_PY); a.and_imm(0x10); a.bz("ps_b0")
    a.mov(1, XBNK); a.br("ps_bk")
    a.label("ps_b0")
    a.mov(0, XBNK)
    a.label("ps_bk")
    # Compute byte offset in R2: 0x80 + ((y&14)<<3) + ((y&1)?6:0) + (x>>3)
    a.ld(V_PY); a.and_imm(0x0E)
    a.rol(); a.rol(); a.rol()  # (y&14) * 8 = (y>>1)*16!
    a.or_imm(0x80)
    a.st(V_TMP)
    a.ld(V_PY); a.and_imm(0x01); a.bz("ps_ev")
    a.ld(V_TMP); a.add_imm(6); a.st(V_TMP)
    a.label("ps_ev")
    a.ld(V_PX); a.and_imm(0xF8); a.ror(); a.ror(); a.ror()
    a.add(V_TMP); a.st(R2)
    # Lookup bitmask table via LDC!
    a.ld_tr_label("bit_tbl")
    a.ld(V_PX); a.and_imm(0x07); a.ldc()
    a.st(V_TMP)
    a.ld_ind(2); a.or_d(V_TMP); a.st_ind(2)
    a.ret()

    # --- rect: draw solid rectangle at (V_PX, V_PY) of width B_REG, height C_REG ---
    a.label("rect")
    a.push(V_PX); a.push(V_PY); a.push(B_REG); a.push(C_REG)
    a.label("rc_y")
    a.ld(C_REG); a.bz("rc_dn")
    a.push(V_PX); a.push(B_REG)
    a.label("rc_x")
    a.ld(B_REG); a.bz("rc_nx")
    a.callf("pset")
    a.inc(V_PX); a.dec(B_REG); a.br("rc_x")
    a.label("rc_nx")
    a.pop(B_REG); a.pop(V_PX)
    a.inc(V_PY); a.dec(C_REG); a.br("rc_y")
    a.label("rc_dn")
    a.pop(C_REG); a.pop(B_REG); a.pop(V_PY); a.pop(V_PX)
    a.ret()

    # --- beep: ACC = T1LR period (e.g. 0xA0..0xE8), B_REG = duration frames ---
    a.label("beep")
    a.st(T1LR)
    a.add_imm(4); a.st(T1LC)
    a.mov(0xD0, T1CNT)
    a.ld(B_REG); a.st(V_BTMR)
    a.ret()

    # --- wait_frame: halt CPU until next 60 Hz frame, tick buzzer & read P1/P2 ---
    a.label("wait_frame")
    a.mov(0x01, PCON)  # sleep until next 60 Hz VM step!
    a.inc(V_TICK)
    a.ld(P3); a.st(V_P1)
    a.ld(P3_P2); a.st(V_P2)
    a.ld(V_BTMR); a.bz("wf_dn")
    a.dec(V_BTMR); a.ld(V_BTMR); a.bnz("wf_dn")
    a.mov(0x00, T1CNT)  # mute buzzer
    a.label("wf_dn")
    a.ret()

    # --- draw_digit: ACC = 0..9 at (V_PX, V_PY) 3x5 font ---
    a.label("draw_digit")
    a.push(V_PX); a.push(V_PY); a.push(B_REG); a.push(C_REG)
    # digit * 5
    a.st(V_TMP2); a.rol(); a.rol(); a.add(V_TMP2); a.st(V_TMP2)
    a.mov(5, C_REG)
    a.label("dd_r")
    a.ld_tr_label("dig_tbl")
    a.ld(V_TMP2); a.ldc(); a.st(B_REG)
    a.inc(V_TMP2)
    # 3 pixels wide (bits 2, 1, 0)
    a.ld(B_REG); a.and_imm(4); a.bz("dd_p1"); a.callf("pset")
    a.label("dd_p1")
    a.inc(V_PX); a.ld(B_REG); a.and_imm(2); a.bz("dd_p2"); a.callf("pset")
    a.label("dd_p2")
    a.inc(V_PX); a.ld(B_REG); a.and_imm(1); a.bz("dd_nx"); a.callf("pset")
    a.label("dd_nx")
    a.dec(V_PX); a.dec(V_PX); a.inc(V_PY)
    a.dec(C_REG); a.ld(C_REG); a.bnz("dd_r")
    a.pop(C_REG); a.pop(B_REG); a.pop(V_PY); a.pop(V_PX)
    a.ret()

    a.label("bit_tbl")
    a.db(0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01)
    a.label("dig_tbl")
    a.db(
        7,5,5,5,7,  2,6,2,2,7,  7,1,7,4,7,  7,1,7,1,7,  5,5,7,1,1,
        7,4,7,1,7,  7,4,7,5,7,  7,1,1,2,2,  7,5,7,5,7,  7,5,7,1,7,
    )


# =============================================================================
# GAME 1: CHAOADV.VMS — Dreamcast VMU Chao Runner Adventure (Real LC8670!)
# =============================================================================
def build_chaoadv():
    a = LC8670Asm(0x0000)
    emit_vmu_lib(a)

    CY    = V_USER + 0  # Chao Y (ground = 22)
    CVY   = V_USER + 1  # signed jump velocity
    OX    = V_USER + 2  # obstacle X
    FX    = V_USER + 3  # fruit X
    SCORE = V_USER + 4

    a.label("game_start")
    a.mov(22, CY); a.mov(0, CVY)
    a.mov(44, OX); a.mov(30, FX); a.mov(0, SCORE)
    a.mov(0xB8, ACC); a.mov(6, B_REG); a.callf("beep")

    a.label("loop")
    a.callf("wait_frame")
    # Jump if A (bit4) or Up (bit0) pressed (active-low!) and on ground
    a.ld(CY); a.bne_imm(22, "in_air")
    a.ld(V_P1); a.and_imm(0x11); a.be_imm(0x11, "phys_dn")
    a.mov(0xFD, CVY)  # -3 upward jump!
    a.mov(0xD0, ACC); a.mov(4, B_REG); a.callf("beep")
    a.label("in_air")
    a.ld(CY); a.add(CVY); a.st(CY)
    a.sub_imm(22); a.ld(PSW); a.and_imm(0x80); a.bnz("air_g")
    a.mov(22, CY); a.mov(0, CVY); a.br("phys_dn")
    a.label("air_g")
    a.ld(V_TICK); a.and_imm(3); a.bnz("phys_dn")
    a.inc(CVY)
    a.label("phys_dn")

    # Scroll obstacle & fruit left every 2 frames
    a.ld(V_TICK); a.and_imm(1); a.bnz("no_sc")
    a.dec(OX); a.ld(OX); a.bnz("ox_ok"); a.mov(46, OX)
    a.inc(SCORE); a.ld(SCORE); a.bne_imm(10, "ox_ok"); a.mov(0, SCORE)
    a.label("ox_ok")
    a.dec(FX); a.ld(FX); a.bnz("no_sc"); a.mov(45, FX)
    a.label("no_sc")

    # Fruit collect check (Chao X=8..13, Fruit X=FX, Y=12)
    a.ld(FX); a.sub_imm(7); a.sub_imm(7); a.ld(PSW); a.and_imm(0x80); a.bz("no_fr")
    a.ld(CY); a.sub_imm(17); a.ld(PSW); a.and_imm(0x80); a.bz("no_fr")
    a.mov(46, FX)
    a.inc(SCORE); a.ld(SCORE); a.bne_imm(10, "fr_ok"); a.mov(0, SCORE)
    a.label("fr_ok")
    a.mov(0xE2, ACC); a.mov(5, B_REG); a.callf("beep")
    a.label("no_fr")

    # Obstacle hit check (OX in 7..13 and CY >= 20)
    a.ld(OX); a.sub_imm(7); a.sub_imm(6); a.ld(PSW); a.and_imm(0x80); a.bz("render")
    a.ld(CY); a.sub_imm(20); a.ld(PSW); a.and_imm(0x80); a.bnz("render")
    a.mov(0x88, ACC); a.mov(10, B_REG); a.callf("beep")
    a.mov(46, OX); a.mov(0, SCORE)

    # Render 48x32 VMU scene!
    a.label("render")
    a.callf("cls")
    # Ground line y=28..29 (fast byte fill in XBNK=1 at $1E0..$1EB!)
    a.mov(1, XBNK); a.mov(0xE0, R2); a.mov(12, C_REG)
    a.label("gr_lp"); a.mov_ind(0xFF, 2); a.inc(R2); a.dec(C_REG); a.ld(C_REG); a.bnz("gr_lp")
    # Score digit top-right (42, 1)
    a.mov(42, V_PX); a.mov(1, V_PY); a.ld(SCORE); a.callf("draw_digit")
    # Chao sprite: head + body (4x5) + floating halo!
    a.mov(8, V_PX); a.ld(CY); a.st(V_PY); a.mov(4, B_REG); a.mov(5, C_REG); a.callf("rect")
    a.mov(9, V_PX); a.ld(CY); a.sub_imm(2); a.st(V_PY); a.mov(2, B_REG); a.mov(1, C_REG); a.callf("rect")
    # Obstacle spire (OX, 24, 2x4)
    a.ld(OX); a.st(V_PX); a.mov(24, V_PY); a.mov(2, B_REG); a.mov(4, C_REG); a.callf("rect")
    # Floating Chao fruit (FX, 12, 2x2)
    a.ld(FX); a.st(V_PX); a.mov(12, V_PY); a.mov(2, B_REG); a.mov(2, C_REG); a.callf("rect")
    a.jmpf("loop")
    return a.finish()


# =============================================================================
# GAME 2: VMUBRK.VMS — Dreamcast VMU 48x32 Brick Breaker (Real LC8670!)
# =============================================================================
def build_vmubrk():
    a = LC8670Asm(0x0000)
    emit_vmu_lib(a)

    PADX  = V_USER + 0
    BX    = V_USER + 1
    BY    = V_USER + 2
    BDX   = V_USER + 3
    BDY   = V_USER + 4
    SCORE = V_USER + 5
    BRK   = V_USER + 6  # 8 bricks (1=alive)

    a.label("game_start")
    a.mov(18, PADX); a.mov(24, BX); a.mov(20, BY)
    a.mov(1, BDX); a.mov(0xFF, BDY); a.mov(0, SCORE)
    a.mov(BRK, R0); a.mov(8, C_REG)
    a.label("bi"); a.mov_ind(1, 0); a.inc(R0); a.dec(C_REG); a.ld(C_REG); a.bnz("bi")
    a.mov(0xC8, ACC); a.mov(6, B_REG); a.callf("beep")

    a.label("loop")
    a.callf("wait_frame")
    # Move paddle Left (bit2) / Right (bit3)
    a.ld(V_P1); a.and_imm(0x04); a.bnz("chk_r")
    a.ld(PADX); a.be_imm(1, "chk_r"); a.dec(PADX)
    a.label("chk_r")
    a.ld(V_P1); a.and_imm(0x08); a.bnz("mv_ball")
    a.ld(PADX); a.be_imm(35, "mv_ball"); a.inc(PADX)

    a.label("mv_ball")
    a.ld(V_TICK); a.and_imm(1); a.bz("mv_go"); a.jmpf("draw")
    a.label("mv_go")
    a.ld(BX); a.add(BDX); a.st(BX)
    a.bne_imm(1, "bx_hi"); a.mov(1, BDX); a.mov(0xB0, ACC); a.mov(2, B_REG); a.callf("beep")
    a.label("bx_hi")
    a.ld(BX); a.bne_imm(45, "by_mv"); a.mov(0xFF, BDX); a.mov(0xB0, ACC); a.mov(2, B_REG); a.callf("beep")
    a.label("by_mv")
    a.ld(BY); a.add(BDY); a.st(BY)
    a.bne_imm(1, "by_pad"); a.mov(1, BDY); a.mov(0xC0, ACC); a.mov(2, B_REG); a.callf("beep")
    a.label("by_pad")
    # Brick hit (y <= 10)
    a.ld(BY); a.sub_imm(11); a.ld(PSW); a.and_imm(0x80); a.bz("chk_bot")
    # idx = (BX - 2) / 6 (approx BX >> 3 -> 0..5, clamp < 8)
    a.ld(BX); a.and_imm(0xF8); a.ror(); a.ror(); a.ror()
    a.add_imm(BRK); a.st(R0)
    a.ld_ind(0); a.bz("chk_bot")
    a.mov_ind(0, 0); a.mov(1, BDY)
    a.inc(SCORE); a.ld(SCORE); a.bne_imm(10, "bs_ok"); a.mov(0, SCORE)
    a.label("bs_ok")
    a.mov(0xE0, ACC); a.mov(4, B_REG); a.callf("beep")
    a.label("chk_bot")
    a.ld(BY); a.bne_imm(27, "chk_miss")
    a.ld(BX); a.sub(PADX); a.sub_imm(12); a.ld(PSW); a.and_imm(0x80); a.bz("chk_miss")
    a.mov(0xFF, BDY); a.mov(0xCC, ACC); a.mov(3, B_REG); a.callf("beep")
    a.label("chk_miss")
    a.ld(BY); a.bne_imm(31, "draw")
    a.mov(24, BX); a.mov(20, BY); a.mov(0xFF, BDY)
    a.mov(0x80, ACC); a.mov(8, B_REG); a.callf("beep")

    a.label("draw")
    a.callf("cls")
    # Draw 6 bricks across top
    a.mov(0, C_REG)
    a.label("db_lp")
    a.ld(C_REG); a.add_imm(BRK); a.st(R0); a.ld_ind(0); a.bz("db_nx")
    a.ld(C_REG); a.rol(); a.rol(); a.rol(); a.add_imm(1); a.st(V_PX)
    a.mov(7, V_PY); a.mov(6, B_REG); a.push(C_REG); a.mov(3, C_REG); a.callf("rect"); a.pop(C_REG)
    a.label("db_nx")
    a.inc(C_REG); a.ld(C_REG); a.bne_imm(6, "db_lp")
    # Score top-left
    a.mov(1, V_PX); a.mov(1, V_PY); a.ld(SCORE); a.callf("draw_digit")
    # Paddle (PADX, 29, 12x2) & Ball (BX, BY, 2x2)
    a.ld(PADX); a.st(V_PX); a.mov(29, V_PY); a.mov(12, B_REG); a.mov(2, C_REG); a.callf("rect")
    a.ld(BX); a.st(V_PX); a.ld(BY); a.st(V_PY); a.mov(2, B_REG); a.mov(2, C_REG); a.callf("rect")
    a.jmpf("loop")
    return a.finish()


# =============================================================================
# GAME 3: VMUPONG.VMS — 1P/2P [NET2P] Dreamcast VMU Link Pong (Real LC8670!)
# =============================================================================
def build_vmupong():
    a = LC8670Asm(0x0000)
    emit_vmu_lib(a)

    P1Y  = V_USER + 0
    P2Y  = V_USER + 1
    BX   = V_USER + 2
    BY   = V_USER + 3
    BDX  = V_USER + 4
    BDY  = V_USER + 5
    P1S  = V_USER + 6
    P2S  = V_USER + 7
    H2P  = V_USER + 8

    a.label("game_start")
    a.mov(12, P1Y); a.mov(12, P2Y)
    a.mov(24, BX); a.mov(15, BY)
    a.mov(1, BDX); a.mov(1, BDY)
    a.mov(0, P1S); a.mov(0, P2S); a.mov(0, H2P)
    a.mov(0xC4, ACC); a.mov(6, B_REG); a.callf("beep")

    a.label("loop")
    a.callf("wait_frame")
    # Auto-detect P2 human!
    a.ld(V_P2); a.be_imm(0xFF, "no_h2"); a.mov(1, H2P)
    a.label("no_h2")
    # P1 Up/Down (bits 0/1 active-low)
    a.ld(V_P1); a.and_imm(1); a.bnz("p1_dn")
    a.ld(P1Y); a.be_imm(2, "p1_dn"); a.dec(P1Y)
    a.label("p1_dn")
    a.ld(V_P1); a.and_imm(2); a.bnz("do_p2")
    a.ld(P1Y); a.be_imm(22, "do_p2"); a.inc(P1Y)

    a.label("do_p2")
    a.ld(H2P); a.bnz("p2_hum")
    # Smooth AI tracks BY
    a.ld(V_TICK); a.and_imm(1); a.bnz("mv_b")
    a.ld(BY); a.sub(P2Y); a.sub_imm(4); a.ld(PSW); a.and_imm(0x80); a.bnz("ai_u")
    a.ld(P2Y); a.be_imm(22, "mv_b"); a.inc(P2Y); a.br("mv_b")
    a.label("ai_u")
    a.ld(P2Y); a.be_imm(2, "mv_b"); a.dec(P2Y); a.br("mv_b")
    a.label("p2_hum")
    a.ld(V_P2); a.and_imm(1); a.bnz("p2_dn")
    a.ld(P2Y); a.be_imm(2, "p2_dn"); a.dec(P2Y)
    a.label("p2_dn")
    a.ld(V_P2); a.and_imm(2); a.bnz("mv_b")
    a.ld(P2Y); a.be_imm(22, "mv_b"); a.inc(P2Y)

    a.label("mv_b")
    a.ld(V_TICK); a.and_imm(1); a.bz("mv_bgo"); a.jmpf("draw")
    a.label("mv_bgo")
    a.ld(BX); a.add(BDX); a.st(BX)
    a.ld(BY); a.add(BDY); a.st(BY)
    a.bne_imm(1, "by_hi"); a.mov(1, BDY); a.mov(0xB8, ACC); a.mov(2, B_REG); a.callf("beep")
    a.label("by_hi")
    a.ld(BY); a.bne_imm(29, "chk_p1"); a.mov(0xFF, BDY); a.mov(0xB8, ACC); a.mov(2, B_REG); a.callf("beep")
    a.label("chk_p1")
    a.ld(BX); a.bne_imm(4, "chk_p2")
    a.ld(BY); a.sub(P1Y); a.sub_imm(9); a.ld(PSW); a.and_imm(0x80); a.bz("chk_p2")
    a.mov(1, BDX); a.mov(0xD4, ACC); a.mov(3, B_REG); a.callf("beep")
    a.label("chk_p2")
    a.ld(BX); a.bne_imm(42, "chk_sc")
    a.ld(BY); a.sub(P2Y); a.sub_imm(9); a.ld(PSW); a.and_imm(0x80); a.bz("chk_sc")
    a.mov(0xFF, BDX); a.mov(0xCC, ACC); a.mov(3, B_REG); a.callf("beep")
    a.label("chk_sc")
    a.ld(BX); a.bne_imm(0, "chk_r"); a.inc(P2S); a.ld(P2S); a.bne_imm(10, "rs"); a.mov(0, P2S); a.br("rs")
    a.label("chk_r")
    a.ld(BX); a.bne_imm(46, "draw"); a.inc(P1S); a.ld(P1S); a.bne_imm(10, "rs"); a.mov(0, P1S)
    a.label("rs")
    a.mov(24, BX); a.mov(15, BY); a.mov(0x90, ACC); a.mov(8, B_REG); a.callf("beep")

    a.label("draw")
    a.callf("cls")
    # Center dashed net
    a.mov(24, V_PX); a.mov(2, V_PY); a.mov(1, B_REG); a.mov(2, C_REG)
    a.label("net"); a.callf("rect"); a.ld(V_PY); a.add_imm(4); a.st(V_PY); a.sub_imm(30); a.ld(PSW); a.and_imm(0x80); a.bnz("net")
    # Scores
    a.mov(14, V_PX); a.mov(2, V_PY); a.ld(P1S); a.callf("draw_digit")
    a.mov(31, V_PX); a.mov(2, V_PY); a.ld(P2S); a.callf("draw_digit")
    # Paddles & Ball
    a.mov(2, V_PX); a.ld(P1Y); a.st(V_PY); a.mov(2, B_REG); a.mov(8, C_REG); a.callf("rect")
    a.mov(44, V_PX); a.ld(P2Y); a.st(V_PY); a.mov(2, B_REG); a.mov(8, C_REG); a.callf("rect")
    a.ld(BX); a.st(V_PX); a.ld(BY); a.st(V_PY); a.mov(2, B_REG); a.mov(2, C_REG); a.callf("rect")
    a.jmpf("loop")
    return a.finish()


def compile_vm():
    out_prefix = ROOT / "vmu_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(ROOT / "vmu_vm.c"), "-o", str(out_prefix),
         "--prefix", "VMU_VM", "--stack", "512"],
        check=True,
    )
    code = (ROOT / "vmu_vm_gen.code.bin").read_bytes()
    data = (ROOT / "vmu_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "vmu_vm_gen.h").read_text()

    total = len(code) + len(data) + 475
    if total > 30720:
        raise RuntimeError(f"Arena overflow: {total} B > 30720 B!")

    nz = [i for i, b in enumerate(data) if b != 0]
    init_off = nz[0] if nz else 0
    init_end = (nz[-1] + 1) if nz else 1
    init_slice = data[init_off:init_end]

    lines = [
        "/* Auto-generated by tools/gen_vmu_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        hdr_in.rstrip(),
        "",
        f"#define VMU_VM_DATA_INIT_OFF {init_off}u",
        f"#define VMU_VM_DATA_INIT_LEN {len(init_slice)}u",
        f"static const uint8_t vmu_vm_code[{len(code)}] PROGMEM = {{",
    ]
    for i in range(0, len(code), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in code[i:i+16]) + ",")
    lines.append("};")
    lines.append(f"static const uint8_t vmu_vm_data_init[{len(init_slice)}] PROGMEM = {{")
    for i in range(0, len(init_slice), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in init_slice[i:i+16]) + ",")
    lines.append("};")
    (ROOT / "vmu_vm_gen.h").write_text("\n".join(lines) + "\n")
    for ext in (".code.bin", ".data.bin", ".map"):
        (ROOT / f"vmu_vm_gen{ext}").unlink(missing_ok=True)
    print(f"Generated vmu_vm_gen.h: code={len(code)} B, data={len(data)} B, init={len(init_slice)} B, total+font={total} B / 30720 B")


def main():
    compile_vm()
    for fn, builder in [
        ("CHAOADV.VMS", build_chaoadv),
        ("VMUBRK.VMS",  build_vmubrk),
        ("VMUPONG.VMS", build_vmupong),
    ]:
        rom = builder()
        (ROOT / "default" / fn).write_bytes(rom)
        print(f"Generated default/{fn}: {len(rom)} B")


if __name__ == "__main__":
    main()
