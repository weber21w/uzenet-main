#!/usr/bin/env python3
"""
Fairchild F8 (3850) Assembler & Asset Generator for UChannelF:
  - Generates cf_bios_gen.h (clean-room 2 KiB native F8 Channel F BIOS @ $0000-$07FF)
  - Generates 3 authentic 4 KiB Fairchild F8 .CHF cartridges (@ $0800-$17FF):
      * default/CFHOCKY.CHF : "Channel F Hockey" (1976 Light-Green ice rink + 2P/AI)
      * default/CFDODGE.CHF : "Dodge It CF"      (Light-Blue 8-way JetStik arena)
      * default/CFDUEL.CHF  : "Tank Duel 2P"     (2P simultaneous JetStik tank battle)

All code is 100% genuine Fairchild F8 machine code driving real Channel F Ports 0, 1, 4, 5
and columns 125/126 per-row palette switching!
"""
import os
import struct

ROOT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT_DIR = os.path.join(ROOT_DIR, "default")

# Channel F Port 1 pixel color encodings (inverted in bits 7..6):
#   0xC0 -> vram 0 (Row background: LtGray / LtGrn / LtBlu / Black)
#   0x80 -> vram 1 (Green / White)
#   0x40 -> vram 2 (Red   / White)
#   0x00 -> vram 3 (Blue  / White)
COL_BG  = 0xC0
COL_GRN = 0x80
COL_RED = 0x40
COL_BLU = 0x00


class AsmF8:
    """Clean self-contained Fairchild F8 (3850) assembler."""
    def __init__(self, org=0x0800):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (offset, kind, label)

    def pc(self):
        return self.org + len(self.buf)

    def pad_to(self, addr, fill=0x2B):
        assert addr >= self.pc(), f"pad_to {addr:#x} < pc {self.pc():#x}"
        self.buf.extend(bytes([fill]) * (addr - self.pc()))

    def label(self, name):
        assert name not in self.labels, f"Duplicate label {name}"
        self.labels[name] = self.pc()

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            else:
                self.buf.append(v & 0xFF)

    def _u16(self, v):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), "abs16", v))
            self.buf.extend(b"\x00\x00")
        else:
            self.buf.extend(struct.pack(">H", v & 0xFFFF))

    def _rel(self, lbl):
        self.fixups.append((len(self.buf), "rel8", lbl))
        self.buf.append(0)

    # F8 Opcodes
    def lr_a_ku(self): self.db(0x00)
    def lr_a_kl(self): self.db(0x01)
    def lr_a_qu(self): self.db(0x02)
    def lr_a_ql(self): self.db(0x03)
    def lr_ku_a(self): self.db(0x04)
    def lr_kl_a(self): self.db(0x05)
    def lr_qu_a(self): self.db(0x06)
    def lr_ql_a(self): self.db(0x07)
    def lr_k_p(self):  self.db(0x08)
    def lr_p_k(self):  self.db(0x09)
    def lr_a_is(self): self.db(0x0A)
    def lr_is_a(self): self.db(0x0B)
    def pk(self):      self.db(0x0C)
    def lr_p0_q(self): self.db(0x0D)
    def lr_q_dc(self): self.db(0x0E)
    def lr_dc_q(self): self.db(0x0F)
    def lr_dc_h(self): self.db(0x10)
    def lr_h_dc(self): self.db(0x11)
    def sr1(self):     self.db(0x12)
    def sl1(self):     self.db(0x13)
    def sr4(self):     self.db(0x14)
    def sl4(self):     self.db(0x15)
    def lm(self):      self.db(0x16)
    def st(self):      self.db(0x17)
    def com(self):     self.db(0x18)
    def lnk(self):     self.db(0x19)
    def di(self):      self.db(0x1A)
    def ei(self):      self.db(0x1B)
    def pop(self):     self.db(0x1C)
    def lr_w_j(self):  self.db(0x1D)
    def lr_j_w(self):  self.db(0x1E)
    def inc(self):     self.db(0x1F)

    def li(self, v):   self.db(0x20, v & 0xFF)
    def ni(self, v):   self.db(0x21, v & 0xFF)
    def oi(self, v):   self.db(0x22, v & 0xFF)
    def xi(self, v):   self.db(0x23, v & 0xFF)
    def ai(self, v):   self.db(0x24, v & 0xFF)
    def ci(self, v):   self.db(0x25, v & 0xFF) # flags = imm - A (C=1 if imm >= A, Z=1 if imm == A)
    def in_p(self, p): self.db(0x26, p & 0xFF)
    def out_p(self, p): self.db(0x27, p & 0xFF)
    def pi(self, addr): self.db(0x28); self._u16(addr)
    def jmp(self, addr): self.db(0x29); self._u16(addr)
    def dci(self, addr): self.db(0x2A); self._u16(addr)
    def nop(self):     self.db(0x2B)
    def xdc(self):     self.db(0x2C)

    def ds(self, r):   self.db(0x30 | (r & 0x0F))
    def lr_a_r(self, r): self.db(0x40 | (r & 0x0F))
    def lr_r_a(self, r): self.db(0x50 | (r & 0x0F))
    def lisu(self, u): self.db(0x60 | (u & 0x07))
    def lisl(self, l): self.db(0x68 | (l & 0x07))
    def lis(self, n):  self.db(0x70 | (n & 0x0F))

    # Branches: F8 W flags: b0=S(1=pos), b1=C, b2=Z, b3=O
    def bt(self, mask, lbl): self.db(0x80 | (mask & 7)); self._rel(lbl)
    def bf(self, mask, lbl): self.db(0x90 | (mask & 0x0F)); self._rel(lbl)
    def br(self, lbl):  self.bf(0, lbl)
    def bz(self, lbl):  self.bt(4, lbl)   # Z==1
    def bnz(self, lbl): self.bf(4, lbl)   # Z==0
    def bc(self, lbl):  self.bt(2, lbl)   # C==1 (after CI imm: imm >= A)
    def bnc(self, lbl): self.bf(2, lbl)   # C==0 (after CI imm: imm < A, i.e., A > imm)
    def bp(self, lbl):  self.bt(1, lbl)   # S==1 (positive, bit7==0)
    def bm(self, lbl):  self.bf(1, lbl)   # S==0 (negative, bit7==1)
    def br7(self, lbl): self.db(0x8F); self._rel(lbl)

    def am(self):  self.db(0x88)
    def nm(self):  self.db(0x8A)
    def om(self):  self.db(0x8B)
    def xm(self):  self.db(0x8C)
    def cm(self):  self.db(0x8D)
    def adc(self): self.db(0x8E)

    def ins(self, p):  self.db(0xA0 | (p & 0x0F))
    def outs(self, p): self.db(0xB0 | (p & 0x0F))
    def as_r(self, r): self.db(0xC0 | (r & 0x0F))
    def xs_r(self, r): self.db(0xE0 | (r & 0x0F))
    def ns_r(self, r): self.db(0xF0 | (r & 0x0F))

    # Indirect scratchpad convenience: r12=S, r13=I, r14=D
    def set_isar(self, idx):
        self.lisu((idx >> 3) & 7)
        self.lisl(idx & 7)

    def ld_s(self, idx):
        self.set_isar(idx)
        self.lr_a_r(12)

    def st_s(self, idx):
        self.set_isar(idx)
        self.lr_r_a(12)

    def build(self, size):
        out = bytearray(self.buf)
        for off, kind, lbl in self.fixups:
            assert lbl in self.labels, f"Missing label {lbl}"
            tgt = self.labels[lbl]
            if kind == "abs16":
                struct.pack_into(">H", out, off, tgt)
            elif kind == "rel8":
                # F8 relative displacement is relative to address of displacement byte!
                disp = tgt - (self.org + off)
                assert -128 <= disp <= 127, f"Branch out of range to {lbl}: {disp}"
                out[off] = disp & 0xFF
        assert len(out) <= size, f"Image overflow: {len(out)} > {size}"
        out.extend(b"\x2B" * (size - len(out)))
        return bytes(out)


# BIOS Entry Points (Fixed addresses in $0000-$07FF)
BIOS_DELAY     = 0x008F # r5 = outer count (wait)
BIOS_CLRSCRN   = 0x00D0 # r3 = color_p1 (COL_BG/GRN/RED/BLU), r4 = pal_sel (0=BW,1=LtGrn,2=LtBlu,3=LtGray)
BIOS_PLOT      = 0x0120 # r1 = x(0..127), r2 = y(0..63), r3 = color_p1 (preserves r1,r2,r3,r4,r5!)
BIOS_FILL_RECT = 0x0150 # r1 = x, r2 = y, r3 = color_p1, r4 = w, r5 = h (preserves r1,r2,r3)
BIOS_ROW_PAL   = 0x01A0 # r2 = y0, r5 = h, r4 = pal_sel (0=BW,1=LtGrn,2=LtBlu,3=LtGray)
BIOS_DIGIT     = 0x01F0 # r0 = digit(0..9), r1 = x, r2 = y, r3 = fg_p1, r4 = bg_p1


def build_bios():
    """Build clean-room 2 KiB native Fairchild F8 BIOS ROM ($0000-$07FF)."""
    a = AsmF8(0x0000)

    # $0000: Cold Boot -> check cartridge magic $0800 == 0x55 -> jump $0802
    a.di()
    a.lis(0); a.outs(0); a.outs(5) # silence audio & clear port 0
    a.dci(0x0800)
    a.lm()
    a.ci(0x55)
    a.bnz("no_cart")
    a.jmp(0x0802)

    a.label("no_cart")
    # Simple clean idle checkerboard if no cart
    a.li(COL_BG); a.lr_r_a(3); a.lis(3); a.lr_r_a(4); a.pi(BIOS_CLRSCRN)
    a.label("halt_lp"); a.br("halt_lp")

    # $008F: BIOS_DELAY (r5 = outer count; burns ~r5 * 1400 F8 cycles)
    a.pad_to(BIOS_DELAY)
    a.label("delay_o")
    a.li(60); a.lr_r_a(6)
    a.label("delay_i")
    a.ds(6); a.bnz("delay_i")
    a.ds(5); a.bnz("delay_o")
    a.pop()

    # $00D0: BIOS_CLRSCRN (r3=color_p1, r4=pal_sel 0..3) -> fills 128x64 & sets cols 125/126!
    a.pad_to(BIOS_CLRSCRN)
    a.lr_k_p()
    a.lr_a_r(3); a.outs(1)
    a.li(0x20); a.lr_r_a(0)
    a.lis(0);   a.lr_r_a(1)
    a.li(64);   a.lr_r_a(7)
    a.label("cls_y")
    a.lr_a_r(7); a.outs(5)
    a.li(128); a.lr_r_a(6)
    a.label("cls_x")
    a.lr_a_r(6); a.outs(4)
    a.lr_a_r(0); a.outs(0)
    a.lr_a_r(1); a.outs(0)
    a.ds(6); a.bnz("cls_x")
    a.ds(7); a.bnz("cls_y")
    # Set palette columns 125 & 126 on all 64 rows
    a.lis(0); a.lr_r_a(2)
    a.li(64); a.lr_r_a(5)
    a.pi(BIOS_ROW_PAL)
    a.lr_p_k()
    a.pop()

    # $0120: BIOS_PLOT (r1=x, r2=y, r3=color_p1)
    a.pad_to(BIOS_PLOT)
    a.lr_a_r(3); a.outs(1)
    a.lr_a_r(1); a.com(); a.ni(0x7F); a.outs(4)
    a.lr_a_r(2); a.com(); a.ni(0x3F)
    # Preserve audio bits 7..6 in r8! (Games store current tone_bits in r8)
    a.as_r(8); a.outs(5)
    a.li(0x20); a.outs(0); a.lis(0); a.outs(0)
    a.pop()

    # $0150: BIOS_FILL_RECT (r1=x, r2=y, r3=color_p1, r4=w, r5=h)
    # Uses r6 (cur_x), r7 (cur_y), r0 (cnt_x)
    a.pad_to(BIOS_FILL_RECT)
    a.lr_a_r(3); a.outs(1)
    a.lr_a_r(2); a.lr_r_a(7) # cur_y = y
    a.label("fr_y")
    a.lr_a_r(7); a.com(); a.ni(0x3F); a.as_r(8); a.outs(5)
    a.lr_a_r(1); a.lr_r_a(6) # cur_x = x
    a.lr_a_r(4); a.lr_r_a(0) # cnt_x = w
    a.label("fr_x")
    a.lr_a_r(6); a.com(); a.ni(0x7F); a.outs(4)
    a.li(0x20); a.outs(0); a.lis(0); a.outs(0)
    a.lr_a_r(6); a.inc(); a.lr_r_a(6)
    a.ds(0); a.bnz("fr_x")
    a.lr_a_r(7); a.inc(); a.lr_r_a(7)
    a.ds(5); a.bnz("fr_y")
    a.pop()

    # $01A0: BIOS_ROW_PAL (r2=y0, r5=h, r4=pal_sel: 0=BW,1=LtGrn,2=LtBlu,3=LtGray)
    # col 125 bit1 = (pal_sel & 1), col 126 bit1 = (pal_sel & 2)
    a.pad_to(BIOS_ROW_PAL)
    a.lr_a_r(2); a.lr_r_a(7)
    a.label("rp_y")
    a.lr_a_r(7); a.com(); a.ni(0x3F); a.as_r(8); a.outs(5)
    # Col 125: vram value 2 (COL_RED=0x40) if pal_sel & 1 else 0 (COL_BG=0xC0)
    a.lr_a_r(4); a.ni(1); a.bz("rp125_0")
    a.li(COL_RED); a.br("rp125_w")
    a.label("rp125_0"); a.li(COL_BG)
    a.label("rp125_w"); a.outs(1)
    a.li(125 ^ 0x7F); a.outs(4)
    a.li(0x20); a.outs(0); a.lis(0); a.outs(0)
    # Col 126: vram value 2 (COL_RED=0x40) if pal_sel & 2 else 0 (COL_BG=0xC0)
    a.lr_a_r(4); a.ni(2); a.bz("rp126_0")
    a.li(COL_RED); a.br("rp126_w")
    a.label("rp126_0"); a.li(COL_BG)
    a.label("rp126_w"); a.outs(1)
    a.li(126 ^ 0x7F); a.outs(4)
    a.li(0x20); a.outs(0); a.lis(0); a.outs(0)
    a.lr_a_r(7); a.inc(); a.lr_r_a(7)
    a.ds(5); a.bnz("rp_y")
    a.pop()

    # $01F0: BIOS_DIGIT (r0=digit 0..9, r1=x, r2=y, r3=fg_p1, r4=bg_p1)
    # Draws crisp 3x5 digit using table at digit_tbl (5 bytes/digit, bits 2..0)
    a.pad_to(BIOS_DIGIT)
    a.dci("digit_tbl")
    # dc0 += r0 * 5
    a.lr_a_r(0); a.lr_r_a(6)
    a.lr_a_r(0); a.sl1(); a.sl1(); a.as_r(6); a.adc()
    a.lr_a_r(2); a.lr_r_a(7) # cur_y = y
    a.lis(5); a.lr_r_a(5)    # 5 rows
    a.label("dg_y")
    a.lr_a_r(7); a.com(); a.ni(0x3F); a.as_r(8); a.outs(5)
    a.lm(); a.lr_r_a(0)      # row pattern in r0 (bits 2,1,0)
    a.lr_a_r(1); a.lr_r_a(6) # cur_x = x
    # 3 pixels: bit 2, bit 1, bit 0
    for mask in (4, 2, 1):
        a.lr_a_r(0); a.ni(mask); a.bz(f"dg_bg_{mask}")
        a.lr_a_r(3); a.br(f"dg_wr_{mask}")
        a.label(f"dg_bg_{mask}"); a.lr_a_r(4)
        a.label(f"dg_wr_{mask}"); a.outs(1)
        a.lr_a_r(6); a.com(); a.ni(0x7F); a.outs(4)
        a.li(0x20); a.outs(0); a.lis(0); a.outs(0)
        a.lr_a_r(6); a.inc(); a.lr_r_a(6)
    a.lr_a_r(7); a.inc(); a.lr_r_a(7)
    a.ds(5); a.bnz("dg_y")
    a.pop()

    a.label("digit_tbl")
    # 3x5 crisp digits 0..9 (bits 2..0 = left..right)
    a.db(
        7,5,5,5,7, # 0
        2,6,2,2,7, # 1
        7,1,7,4,7, # 2
        7,1,7,1,7, # 3
        5,5,7,1,1, # 4
        7,4,7,1,7, # 5
        7,4,7,5,7, # 6
        7,1,1,2,2, # 7
        7,5,7,5,7, # 8
        7,5,7,1,7, # 9
    )

    return a.build(2048)


# =============================================================================
# GAME 1: CFHOCKY.CHF ("CHANNEL F HOCKEY" — 1976 Light-Green Rink + 2P/Solo AI)
# =============================================================================
def build_cfhocky():
    a = AsmF8(0x0800)
    a.db(0x55, 0x00) # Standard Channel F cartridge header -> entry @ $0802!

    # Scratchpad variables (r16..r31 via ISAR):
    S_P1Y  = 16 # P1 paddle top Y (12..49)
    S_P2Y  = 17 # P2 paddle top Y (12..49)
    S_BX   = 18 # Puck X (8..112)
    S_BY   = 19 # Puck Y (12..57)
    S_BDX  = 20 # Puck DX (+1 or -1 / 0xFF)
    S_BDY  = 21 # Puck DY (+1 or -1 / 0xFF)
    S_SC1  = 22 # P1 score (0..9)
    S_SC2  = 23 # P2 score (0..9)
    S_P2H  = 24 # 1 once Left JetStik (Port 4) moves
    S_SFX  = 25 # Tone timer
    S_FR   = 26 # Frame tick counter
    S_TMP  = 27

    a.di()
    a.lis(0); a.lr_r_a(8) # r8 = audio bits 7..6 (0=silent)

    # Clear entire screen to Light-Green rink (pal_sel=1)
    a.li(COL_BG); a.lr_r_a(3); a.lis(1); a.lr_r_a(4); a.pi(BIOS_CLRSCRN)
    # Top HUD strip (rows 0..9) -> Light-Gray palette (pal_sel=3)
    a.lis(0); a.lr_r_a(2); a.li(10); a.lr_r_a(5); a.lis(3); a.lr_r_a(4); a.pi(BIOS_ROW_PAL)

    # Top & Bottom Blue rink walls (rows 10..11 and 60..61, x=4..119)
    a.li(4); a.lr_r_a(1); a.li(10); a.lr_r_a(2); a.li(COL_BLU); a.lr_r_a(3)
    a.li(116); a.lr_r_a(4); a.lis(2); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.li(4); a.lr_r_a(1); a.li(60); a.lr_r_a(2); a.li(COL_BLU); a.lr_r_a(3)
    a.li(116); a.lr_r_a(4); a.lis(2); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)

    # Goal posts (left x=4..5, right x=118..119, top 12..25 & bot 46..59)
    for gx, gcol in ((4, COL_BLU), (118, COL_RED)):
        a.li(gx); a.lr_r_a(1); a.li(12); a.lr_r_a(2); a.li(gcol); a.lr_r_a(3)
        a.lis(2); a.lr_r_a(4); a.li(14); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
        a.li(gx); a.lr_r_a(1); a.li(46); a.lr_r_a(2); a.li(gcol); a.lr_r_a(3)
        a.lis(2); a.lr_r_a(4); a.li(14); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)

    # Center green ice stripe (x=61, dashed)
    for cy in range(13, 59, 4):
        a.li(61); a.lr_r_a(1); a.li(cy); a.lr_r_a(2); a.li(COL_GRN); a.lr_r_a(3)
        a.lis(2); a.lr_r_a(4); a.lis(2); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)

    # Init state
    a.li(30); a.st_s(S_P1Y); a.st_s(S_P2Y)
    a.li(60); a.st_s(S_BX); a.li(34); a.st_s(S_BY)
    a.lis(1); a.st_s(S_BDX); a.st_s(S_BDY)
    a.lis(0); a.st_s(S_SC1); a.st_s(S_SC2); a.st_s(S_P2H); a.st_s(S_SFX); a.st_s(S_FR)

    a.pi("draw_scores")
    a.pi("draw_p1")
    a.pi("draw_p2")

    # ---- Main Loop ----
    a.label("loop")
    a.lis(1); a.lr_r_a(5); a.pi(BIOS_DELAY)
    a.ld_s(S_FR); a.inc(); a.st_s(S_FR)

    # Audio decay
    a.ld_s(S_SFX); a.ci(0); a.bz("sfx_ok")
    a.ai(0xFF); a.st_s(S_SFX)
    a.bnz("sfx_ok")
    a.lis(0); a.lr_r_a(8); a.outs(5)
    a.label("sfx_ok")

    # Erase old puck
    a.ld_s(S_BX); a.lr_r_a(1); a.ld_s(S_BY); a.lr_r_a(2)
    a.li(COL_BG); a.lr_r_a(3); a.lis(3); a.lr_r_a(4); a.lis(3); a.lr_r_a(5)
    a.pi(BIOS_FILL_RECT)

    # Read P1 Right JetStik (Port 1: b2=D, b3=U)
    a.ins(1); a.st_s(S_TMP)
    a.ni(0x08); a.bz("p1_nu") # Up
    a.ld_s(S_P1Y); a.ci(13); a.bnc("p1_nu") # if 13 >= y -> skip? No: CI imm -> C=1 if imm>=A!
    a.br("p1_up_go")
    a.label("p1_up_go")
    # Check cleanly: if P1Y > 13 -> P1Y - 1
    a.ld_s(S_P1Y); a.ci(14); a.bc("p1_chk_d") # if 14 >= P1Y (i.e. P1Y <= 14) skip
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p1_col")
    a.ld_s(S_P1Y); a.ai(0xFE); a.st_s(S_P1Y)
    a.pi("draw_p1")
    a.br("p1_dn")
    a.label("p1_nu")
    a.label("p1_chk_d")
    a.ld_s(S_TMP); a.ni(0x04); a.bz("p1_dn") # Down
    a.ld_s(S_P1Y); a.ci(47); a.bnc("p1_dn") # if 47 < P1Y (i.e. P1Y >= 48) skip
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p1_col")
    a.ld_s(S_P1Y); a.ai(2); a.st_s(S_P1Y)
    a.pi("draw_p1")
    a.label("p1_dn")

    # Read P2 Left JetStik (Port 4: b2=D, b3=U) or Solo AI
    a.ins(4); a.st_s(S_TMP)
    a.ci(0); a.bz("p2_chk_ai")
    a.lis(1); a.st_s(S_P2H)
    a.label("p2_chk_ai")
    a.ld_s(S_P2H); a.ci(0); a.bz("p2_ai")
    # Human P2
    a.ld_s(S_TMP); a.ni(0x08); a.bz("p2_chk_d")
    a.ld_s(S_P2Y); a.ci(14); a.bc("p2_chk_d")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p2_col")
    a.ld_s(S_P2Y); a.ai(0xFE); a.st_s(S_P2Y)
    a.pi("draw_p2"); a.br("p2_dn")
    a.label("p2_chk_d")
    a.ld_s(S_TMP); a.ni(0x04); a.bz("p2_dn")
    a.ld_s(S_P2Y); a.ci(47); a.bnc("p2_dn")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p2_col")
    a.ld_s(S_P2Y); a.ai(2); a.st_s(S_P2Y)
    a.pi("draw_p2"); a.br("p2_dn")

    # Solo AI tracks puck Y smoothly
    a.label("p2_ai")
    a.ld_s(S_P2Y); a.ai(5); a.lr_r_a(0) # paddle center
    a.ld_s(S_BY); a.lr_r_a(1)
    # Compare r0 vs r1: compute r1 - r0 via ~r0 + 1 + r1
    a.lr_a_r(0); a.com(); a.inc(); a.as_r(1)
    a.bz("p2_dn")
    a.bm("p2_ai_u")
    # Move down
    a.ld_s(S_P2Y); a.ci(47); a.bnc("p2_dn")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p2_col")
    a.ld_s(S_P2Y); a.inc(); a.st_s(S_P2Y); a.pi("draw_p2"); a.br("p2_dn")
    a.label("p2_ai_u")
    a.ld_s(S_P2Y); a.ci(14); a.bc("p2_dn")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p2_col")
    a.ld_s(S_P2Y); a.ai(0xFF); a.st_s(S_P2Y); a.pi("draw_p2")
    a.label("p2_dn")

    # Move Puck X & Y
    a.ld_s(S_BDX); a.lr_r_a(0); a.ld_s(S_BX); a.as_r(0); a.st_s(S_BX)
    a.ld_s(S_BDY); a.lr_r_a(0); a.ld_s(S_BY); a.as_r(0); a.st_s(S_BY)

    # Top/Bottom wall bounce (Y <= 12 or Y >= 56)
    a.ld_s(S_BY); a.ci(13); a.bnc("chk_by_bot") # if 13 < BY -> check bot
    a.lis(1); a.st_s(S_BDY)
    a.li(0x80); a.lr_r_a(8); a.lis(3); a.st_s(S_SFX) # 500 Hz bounce beep
    a.br("chk_paddles")
    a.label("chk_by_bot")
    a.ld_s(S_BY); a.ci(56); a.bc("chk_paddles") # if 56 >= BY -> ok
    a.li(0xFF); a.st_s(S_BDY)
    a.li(0x80); a.lr_r_a(8); a.lis(3); a.st_s(S_SFX)

    # Paddle & Goal collisions (P1 at X=14..16, P2 at X=106..108)
    a.label("chk_paddles")
    a.ld_s(S_BX); a.ci(16); a.bnc("chk_p2_hit") # if BX > 16 check P2
    a.ld_s(S_BX); a.ci(13); a.bc("chk_goal_l")  # if BX <= 13 check left goal
    # Check Y overlap with P1 paddle (P1Y .. P1Y+11)
    a.ld_s(S_P1Y); a.com(); a.inc(); a.lr_r_a(0)
    a.ld_s(S_BY); a.as_r(0); a.ci(12); a.bnc("chk_goal_l")
    a.lis(1); a.st_s(S_BDX)
    a.li(0x40); a.lr_r_a(8); a.lis(4); a.st_s(S_SFX) # 1000 Hz stick hit!
    a.jmp("draw_puck")

    a.label("chk_goal_l")
    a.ld_s(S_BX); a.ci(7); a.bc("gl_go"); a.jmp("draw_puck")
    a.label("gl_go")
    # Goal or wall bounce on left
    a.ld_s(S_BY); a.ci(25); a.bc("wall_l")
    a.ld_s(S_BY); a.ci(44); a.bnc("wall_l")
    # P2 SCORES!!
    a.ld_s(S_SC2); a.inc(); a.ci(10); a.bc("s2_ok"); a.lis(0)
    a.label("s2_ok"); a.st_s(S_SC2)
    a.pi("draw_scores")
    a.li(60); a.st_s(S_BX); a.li(34); a.st_s(S_BY); a.lis(1); a.st_s(S_BDX)
    a.li(0xC0); a.lr_r_a(8); a.li(10); a.st_s(S_SFX) # 120 Hz goal horn!
    a.jmp("draw_puck")
    a.label("wall_l")
    a.lis(1); a.st_s(S_BDX); a.jmp("draw_puck")

    a.label("chk_p2_hit")
    a.ld_s(S_BX); a.ci(104); a.bnc("p2h_go"); a.jmp("draw_puck")
    a.label("p2h_go")
    a.ld_s(S_BX); a.ci(108); a.bnc("chk_goal_r")
    a.ld_s(S_P2Y); a.com(); a.inc(); a.lr_r_a(0)
    a.ld_s(S_BY); a.as_r(0); a.ci(12); a.bnc("chk_goal_r")
    a.li(0xFF); a.st_s(S_BDX)
    a.li(0x40); a.lr_r_a(8); a.lis(4); a.st_s(S_SFX)
    a.jmp("draw_puck")

    a.label("chk_goal_r")
    a.ld_s(S_BX); a.ci(114); a.bnc("gr_go"); a.jmp("draw_puck")
    a.label("gr_go")
    a.ld_s(S_BY); a.ci(25); a.bc("wall_r")
    a.ld_s(S_BY); a.ci(44); a.bnc("wall_r")
    # P1 SCORES!!
    a.ld_s(S_SC1); a.inc(); a.ci(10); a.bc("s1_ok"); a.lis(0)
    a.label("s1_ok"); a.st_s(S_SC1)
    a.pi("draw_scores")
    a.li(60); a.st_s(S_BX); a.li(34); a.st_s(S_BY); a.li(0xFF); a.st_s(S_BDX)
    a.li(0xC0); a.lr_r_a(8); a.li(10); a.st_s(S_SFX)
    a.br("draw_puck")
    a.label("wall_r")
    a.li(0xFF); a.st_s(S_BDX)

    a.label("draw_puck")
    a.ld_s(S_BX); a.lr_r_a(1); a.ld_s(S_BY); a.lr_r_a(2)
    a.li(COL_GRN); a.lr_r_a(3); a.lis(3); a.lr_r_a(4); a.lis(3); a.lr_r_a(5)
    a.pi(BIOS_FILL_RECT)
    a.jmp("loop")

    # Helpers
    a.label("draw_p1")
    a.li(COL_BLU); a.lr_r_a(3)
    a.label("draw_p1_col")
    a.lr_k_p()
    a.li(14); a.lr_r_a(1); a.ld_s(S_P1Y); a.lr_r_a(2)
    a.lis(3); a.lr_r_a(4); a.li(10); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.lr_p_k(); a.pop()

    a.label("draw_p2")
    a.li(COL_RED); a.lr_r_a(3)
    a.label("draw_p2_col")
    a.lr_k_p()
    a.li(106); a.lr_r_a(1); a.ld_s(S_P2Y); a.lr_r_a(2)
    a.lis(3); a.lr_r_a(4); a.li(10); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.lr_p_k(); a.pop()

    a.label("draw_scores")
    a.lr_k_p()
    a.ld_s(S_SC1); a.lr_r_a(0); a.li(36); a.lr_r_a(1); a.lis(2); a.lr_r_a(2)
    a.li(COL_BLU); a.lr_r_a(3); a.li(COL_BG); a.lr_r_a(4); a.pi(BIOS_DIGIT)
    a.ld_s(S_SC2); a.lr_r_a(0); a.li(84); a.lr_r_a(1); a.lis(2); a.lr_r_a(2)
    a.li(COL_RED); a.lr_r_a(3); a.li(COL_BG); a.lr_r_a(4); a.pi(BIOS_DIGIT)
    a.lr_p_k(); a.pop()

    return a.build(4096)


# =============================================================================
# GAME 2: CFDODGE.CHF ("DODGE IT CF" — Light-Blue 8-Way JetStik Arena)
# =============================================================================
def build_cfdodge():
    a = AsmF8(0x0800)
    a.db(0x55, 0x00)

    S_PX  = 16
    S_PY  = 17
    S_SC  = 18
    S_SFX = 19
    S_GX  = 20 # Target gem X
    S_GY  = 21 # Target gem Y
    S_TMP = 22
    # 3 Ricocheting Dodgeballs: (x, y, dx, dy) at r24..r35
    S_B0  = 24

    a.di()
    a.lis(0); a.lr_r_a(8)

    # Clear to Light-Blue arena (pal_sel=2), top HUD Light-Gray (pal_sel=3)
    a.li(COL_BG); a.lr_r_a(3); a.lis(2); a.lr_r_a(4); a.pi(BIOS_CLRSCRN)
    a.lis(0); a.lr_r_a(2); a.li(9); a.lr_r_a(5); a.lis(3); a.lr_r_a(4); a.pi(BIOS_ROW_PAL)

    # Red arena frame (top y=9..10, bot y=60..61, left x=4..5, right x=118..119)
    a.li(4); a.lr_r_a(1); a.li(9); a.lr_r_a(2); a.li(COL_RED); a.lr_r_a(3)
    a.li(116); a.lr_r_a(4); a.lis(2); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.li(4); a.lr_r_a(1); a.li(60); a.lr_r_a(2); a.li(COL_RED); a.lr_r_a(3)
    a.li(116); a.lr_r_a(4); a.lis(2); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.li(4); a.lr_r_a(1); a.li(11); a.lr_r_a(2); a.li(COL_RED); a.lr_r_a(3)
    a.lis(2); a.lr_r_a(4); a.li(49); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.li(118); a.lr_r_a(1); a.li(11); a.lr_r_a(2); a.li(COL_RED); a.lr_r_a(3)
    a.lis(2); a.lr_r_a(4); a.li(49); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)

    # Init runner, gem, 3 dodgeballs
    a.li(60); a.st_s(S_PX); a.li(34); a.st_s(S_PY)
    a.li(30); a.st_s(S_GX); a.li(22); a.st_s(S_GY)
    a.lis(0); a.st_s(S_SC); a.st_s(S_SFX)
    for i, (bx, by, dx, dy) in enumerate(((16, 16, 2, 1), (96, 20, 0xFE, 1), (24, 50, 1, 0xFF))):
        a.li(bx); a.st_s(S_B0 + i*4 + 0)
        a.li(by); a.st_s(S_B0 + i*4 + 1)
        a.li(dx); a.st_s(S_B0 + i*4 + 2)
        a.li(dy); a.st_s(S_B0 + i*4 + 3)

    a.pi("draw_sc")
    a.pi("draw_gem")
    a.pi("draw_player")

    a.label("loop")
    a.lis(1); a.lr_r_a(5); a.pi(BIOS_DELAY)

    # Audio decay
    a.ld_s(S_SFX); a.ci(0); a.bz("sfx_ok")
    a.ai(0xFF); a.st_s(S_SFX); a.bnz("sfx_ok")
    a.lis(0); a.lr_r_a(8); a.outs(5)
    a.label("sfx_ok")

    # Move Green Runner 8-way with Right JetStik (Port 1: b0=R,b1=L,b2=D,b3=U)
    a.ins(1); a.st_s(S_TMP)
    a.ci(0); a.bnz("mv_p_go"); a.jmp("mv_balls")
    a.label("mv_p_go")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p_col")
    a.ld_s(S_TMP); a.ni(0x01); a.bz("no_r")
    a.ld_s(S_PX); a.ci(111); a.bnc("no_r"); a.ai(2); a.st_s(S_PX)
    a.label("no_r")
    a.ld_s(S_TMP); a.ni(0x02); a.bz("no_l")
    a.ld_s(S_PX); a.ci(9); a.bc("no_l"); a.ai(0xFE); a.st_s(S_PX)
    a.label("no_l")
    a.ld_s(S_TMP); a.ni(0x04); a.bz("no_d")
    a.ld_s(S_PY); a.ci(53); a.bnc("no_d"); a.ai(2); a.st_s(S_PY)
    a.label("no_d")
    a.ld_s(S_TMP); a.ni(0x08); a.bz("no_u")
    a.ld_s(S_PY); a.ci(13); a.bc("no_u"); a.ai(0xFE); a.st_s(S_PY)
    a.label("no_u")
    a.pi("draw_player")

    # Check gem pickup (|PX - GX| < 6 and |PY - GY| < 6)
    a.ld_s(S_GX); a.com(); a.inc(); a.lr_r_a(0); a.ld_s(S_PX); a.as_r(0); a.ai(5); a.ci(10); a.bnc("mv_balls")
    a.ld_s(S_GY); a.com(); a.inc(); a.lr_r_a(0); a.ld_s(S_PY); a.as_r(0); a.ai(5); a.ci(10); a.bnc("mv_balls")
    a.ld_s(S_SC); a.inc(); a.ci(10); a.bc("sc_ok"); a.lis(0)
    a.label("sc_ok"); a.st_s(S_SC)
    a.pi("draw_sc")
    # Relocate gem
    a.ld_s(S_GX); a.ai(37); a.ni(0x3F); a.ai(20); a.st_s(S_GX)
    a.ld_s(S_GY); a.ai(19); a.ni(0x1F); a.ai(16); a.st_s(S_GY)
    a.pi("draw_gem")
    a.li(0x40); a.lr_r_a(8); a.lis(4); a.st_s(S_SFX) # 1000 Hz pickup chime!

    # Update 3 ricocheting dodgeballs (unrolled for blazing F8 speed!)
    a.label("mv_balls")
    for i, bcol in enumerate((COL_RED, COL_BLU, COL_RED)):
        bx, by, dx, dy = S_B0 + i*4, S_B0 + i*4 + 1, S_B0 + i*4 + 2, S_B0 + i*4 + 3
        a.ld_s(bx); a.lr_r_a(1); a.ld_s(by); a.lr_r_a(2)
        a.li(COL_BG); a.lr_r_a(3); a.lis(4); a.lr_r_a(4); a.lis(4); a.lr_r_a(5)
        a.pi(BIOS_FILL_RECT)

        a.ld_s(dx); a.lr_r_a(0); a.ld_s(bx); a.as_r(0); a.st_s(bx)
        a.ci(8); a.bnc(f"b{i}_xr")
        a.ld_s(dx); a.com(); a.inc(); a.st_s(dx); a.br(f"b{i}_y")
        a.label(f"b{i}_xr")
        a.ld_s(bx); a.ci(112); a.bc(f"b{i}_y")
        a.ld_s(dx); a.com(); a.inc(); a.st_s(dx)

        a.label(f"b{i}_y")
        a.ld_s(dy); a.lr_r_a(0); a.ld_s(by); a.as_r(0); a.st_s(by)
        a.ci(12); a.bnc(f"b{i}_yb")
        a.ld_s(dy); a.com(); a.inc(); a.st_s(dy); a.br(f"b{i}_dr")
        a.label(f"b{i}_yb")
        a.ld_s(by); a.ci(54); a.bc(f"b{i}_dr")
        a.ld_s(dy); a.com(); a.inc(); a.st_s(dy)

        a.label(f"b{i}_dr")
        a.ld_s(bx); a.lr_r_a(1); a.ld_s(by); a.lr_r_a(2)
        a.li(bcol); a.lr_r_a(3); a.lis(4); a.lr_r_a(4); a.lis(4); a.lr_r_a(5)
        a.pi(BIOS_FILL_RECT)

    a.pi("draw_gem")
    a.pi("draw_player")
    a.jmp("loop")

    a.label("draw_player")
    a.li(COL_GRN); a.lr_r_a(3)
    a.label("draw_p_col")
    a.lr_k_p()
    a.ld_s(S_PX); a.lr_r_a(1); a.ld_s(S_PY); a.lr_r_a(2)
    a.lis(5); a.lr_r_a(4); a.lis(5); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.lr_p_k(); a.pop()

    a.label("draw_gem")
    a.lr_k_p()
    a.ld_s(S_GX); a.lr_r_a(1); a.ld_s(S_GY); a.lr_r_a(2)
    a.li(COL_BLU); a.lr_r_a(3); a.lis(4); a.lr_r_a(4); a.lis(4); a.lr_r_a(5)
    a.pi(BIOS_FILL_RECT)
    a.lr_p_k(); a.pop()

    a.label("draw_sc")
    a.lr_k_p()
    a.ld_s(S_SC); a.lr_r_a(0); a.li(60); a.lr_r_a(1); a.lis(2); a.lr_r_a(2)
    a.li(COL_RED); a.lr_r_a(3); a.li(COL_BG); a.lr_r_a(4); a.pi(BIOS_DIGIT)
    a.lr_p_k(); a.pop()

    return a.build(4096)


# =============================================================================
# GAME 3: CFDUEL.CHF ("TANK DUEL 2P" — 2P Simultaneous JetStik Battle + AI)
# =============================================================================
def build_cfduel():
    a = AsmF8(0x0800)
    a.db(0x55, 0x00)

    S_P1X = 16 # P1 Tank X (8..108)
    S_P2X = 17 # P2 Tank X (8..108)
    S_B1X = 18
    S_B1Y = 19 # 0 = inactive
    S_B2X = 20
    S_B2Y = 21 # 0 = inactive
    S_SC1 = 22
    S_SC2 = 23
    S_P2H = 24 # 1 once P2 Left JetStik moves
    S_SFX = 25
    S_FR  = 26
    S_TMP = 27

    a.di()
    a.lis(0); a.lr_r_a(8)

    # Clear to Light-Gray desert battlefield (pal_sel=3), top HUD Light-Blue (pal_sel=2)
    a.li(COL_BG); a.lr_r_a(3); a.lis(3); a.lr_r_a(4); a.pi(BIOS_CLRSCRN)
    a.lis(0); a.lr_r_a(2); a.li(9); a.lr_r_a(5); a.lis(2); a.lr_r_a(4); a.pi(BIOS_ROW_PAL)

    # Green top/bottom arena rails (y=9..10 and y=60..61)
    a.li(4); a.lr_r_a(1); a.li(9); a.lr_r_a(2); a.li(COL_GRN); a.lr_r_a(3)
    a.li(116); a.lr_r_a(4); a.lis(2); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.li(4); a.lr_r_a(1); a.li(60); a.lr_r_a(2); a.li(COL_GRN); a.lr_r_a(3)
    a.li(116); a.lr_r_a(4); a.lis(2); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)

    # 3 Midline Green cover bunkers (y=34..37)
    for bx in (20, 54, 88):
        a.li(bx); a.lr_r_a(1); a.li(34); a.lr_r_a(2); a.li(COL_GRN); a.lr_r_a(3)
        a.li(16); a.lr_r_a(4); a.lis(4); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)

    # Init Tanks & state
    a.li(58); a.st_s(S_P1X); a.st_s(S_P2X)
    a.lis(0); a.st_s(S_B1Y); a.st_s(S_B2Y); a.st_s(S_SC1); a.st_s(S_SC2)
    a.st_s(S_P2H); a.st_s(S_SFX); a.st_s(S_FR)

    a.pi("draw_scores")
    a.pi("draw_p1")
    a.pi("draw_p2")

    # ---- Main Loop ----
    a.label("loop")
    a.lis(1); a.lr_r_a(5); a.pi(BIOS_DELAY)
    a.ld_s(S_FR); a.inc(); a.st_s(S_FR)

    a.ld_s(S_SFX); a.ci(0); a.bz("sfx_ok")
    a.ai(0xFF); a.st_s(S_SFX); a.bnz("sfx_ok")
    a.lis(0); a.lr_r_a(8); a.outs(5)
    a.label("sfx_ok")

    # P1 Right JetStik (Port 1: b0=R, b1=L, b6/b7=Fire)
    a.ins(1); a.st_s(S_TMP)
    a.ni(0x01); a.bz("p1_nl")
    a.ld_s(S_P1X); a.ci(106); a.bnc("p1_nl")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p1_c")
    a.ld_s(S_P1X); a.ai(2); a.st_s(S_P1X); a.pi("draw_p1")
    a.label("p1_nl")
    a.ld_s(S_TMP); a.ni(0x02); a.bz("p1_nf")
    a.ld_s(S_P1X); a.ci(10); a.bc("p1_nf")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p1_c")
    a.ld_s(S_P1X); a.ai(0xFE); a.st_s(S_P1X); a.pi("draw_p1")
    a.label("p1_nf")
    a.ld_s(S_TMP); a.ni(0xC0); a.bz("do_p2")
    a.ld_s(S_B1Y); a.ci(0); a.bnz("do_p2")
    a.ld_s(S_P1X); a.ai(3); a.st_s(S_B1X)
    a.li(49); a.st_s(S_B1Y)
    a.li(0x40); a.lr_r_a(8); a.lis(3); a.st_s(S_SFX) # 1000 Hz cannon!

    # P2 Left JetStik (Port 4: b0=R, b1=L, b6/b7=Fire) or Solo AI
    a.label("do_p2")
    a.ins(4); a.st_s(S_TMP)
    a.ci(0); a.bz("p2_chk_h")
    a.lis(1); a.st_s(S_P2H)
    a.label("p2_chk_h")
    a.ld_s(S_P2H); a.ci(0); a.bz("p2_ai")
    # Human P2
    a.ld_s(S_TMP); a.ni(0x01); a.bz("p2_nl")
    a.ld_s(S_P2X); a.ci(106); a.bnc("p2_nl")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p2_c")
    a.ld_s(S_P2X); a.ai(2); a.st_s(S_P2X); a.pi("draw_p2")
    a.label("p2_nl")
    a.ld_s(S_TMP); a.ni(0x02); a.bz("p2_nf")
    a.ld_s(S_P2X); a.ci(10); a.bc("p2_nf")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p2_c")
    a.ld_s(S_P2X); a.ai(0xFE); a.st_s(S_P2X); a.pi("draw_p2")
    a.label("p2_nf")
    a.ld_s(S_TMP); a.ni(0xC0); a.bnz("p2_fgo"); a.jmp("mv_bolts")
    a.label("p2_fgo")
    a.ld_s(S_B2Y); a.ci(0); a.bz("p2_fgo2"); a.jmp("mv_bolts")
    a.label("p2_fgo2")
    a.ld_s(S_P2X); a.ai(3); a.st_s(S_B2X)
    a.li(19); a.st_s(S_B2Y)
    a.li(0x80); a.lr_r_a(8); a.lis(3); a.st_s(S_SFX) # 500 Hz cannon!
    a.jmp("mv_bolts")

    a.label("p2_ai")
    a.ld_s(S_P2X); a.com(); a.inc(); a.lr_r_a(0); a.ld_s(S_P1X); a.as_r(0)
    a.bz("p2_aif"); a.bm("p2_ail")
    a.ld_s(S_P2X); a.ci(106); a.bnc("p2_aif")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p2_c")
    a.ld_s(S_P2X); a.inc(); a.st_s(S_P2X); a.pi("draw_p2"); a.br("p2_aif")
    a.label("p2_ail")
    a.ld_s(S_P2X); a.ci(10); a.bc("p2_aif")
    a.li(COL_BG); a.lr_r_a(3); a.pi("draw_p2_c")
    a.ld_s(S_P2X); a.ai(0xFF); a.st_s(S_P2X); a.pi("draw_p2")
    a.label("p2_aif")
    a.ld_s(S_FR); a.ni(0x1F); a.bnz("mv_bolts")
    a.ld_s(S_B2Y); a.ci(0); a.bnz("mv_bolts")
    a.ld_s(S_P2X); a.ai(3); a.st_s(S_B2X); a.li(19); a.st_s(S_B2Y)
    a.li(0x80); a.lr_r_a(8); a.lis(3); a.st_s(S_SFX)

    # Move Shells
    a.label("mv_bolts")
    # Shell 1 (upward)
    a.ld_s(S_B1Y); a.ci(0); a.bz("mv_b2")
    a.ld_s(S_B1X); a.lr_r_a(1); a.ld_s(S_B1Y); a.lr_r_a(2)
    a.li(COL_BG); a.lr_r_a(3); a.lis(2); a.lr_r_a(4); a.lis(3); a.lr_r_a(5)
    a.pi(BIOS_FILL_RECT)
    a.ld_s(S_B1Y); a.ai(0xFE); a.st_s(S_B1Y)
    a.ci(13); a.bnc("b1_hit")
    a.lis(0); a.st_s(S_B1Y); a.br("mv_b2")
    a.label("b1_hit")
    a.ld_s(S_B1Y); a.ci(19); a.bnc("b1_dr")
    a.ld_s(S_P2X); a.com(); a.inc(); a.lr_r_a(0); a.ld_s(S_B1X); a.as_r(0); a.ci(9); a.bnc("b1_dr")
    # HIT P2!
    a.lis(0); a.st_s(S_B1Y)
    a.ld_s(S_SC1); a.inc(); a.ci(10); a.bc("s1k"); a.lis(0)
    a.label("s1k"); a.st_s(S_SC1); a.pi("draw_scores")
    a.li(0xC0); a.lr_r_a(8); a.li(8); a.st_s(S_SFX); a.br("mv_b2")
    a.label("b1_dr")
    a.ld_s(S_B1X); a.lr_r_a(1); a.ld_s(S_B1Y); a.lr_r_a(2)
    a.li(COL_BLU); a.lr_r_a(3); a.lis(2); a.lr_r_a(4); a.lis(3); a.lr_r_a(5)
    a.pi(BIOS_FILL_RECT)

    # Shell 2 (downward)
    a.label("mv_b2")
    a.ld_s(S_B2Y); a.ci(0); a.bz("lp_end")
    a.ld_s(S_B2X); a.lr_r_a(1); a.ld_s(S_B2Y); a.lr_r_a(2)
    a.li(COL_BG); a.lr_r_a(3); a.lis(2); a.lr_r_a(4); a.lis(3); a.lr_r_a(5)
    a.pi(BIOS_FILL_RECT)
    a.ld_s(S_B2Y); a.ai(2); a.st_s(S_B2Y)
    a.ci(56); a.bc("b2_hit")
    a.lis(0); a.st_s(S_B2Y); a.br("lp_end")
    a.label("b2_hit")
    a.ld_s(S_B2Y); a.ci(50); a.bc("b2_dr")
    a.ld_s(S_P1X); a.com(); a.inc(); a.lr_r_a(0); a.ld_s(S_B2X); a.as_r(0); a.ci(9); a.bnc("b2_dr")
    # HIT P1!
    a.lis(0); a.st_s(S_B2Y)
    a.ld_s(S_SC2); a.inc(); a.ci(10); a.bc("s2k"); a.lis(0)
    a.label("s2k"); a.st_s(S_SC2); a.pi("draw_scores")
    a.li(0xC0); a.lr_r_a(8); a.li(8); a.st_s(S_SFX); a.br("lp_end")
    a.label("b2_dr")
    a.ld_s(S_B2X); a.lr_r_a(1); a.ld_s(S_B2Y); a.lr_r_a(2)
    a.li(COL_RED); a.lr_r_a(3); a.lis(2); a.lr_r_a(4); a.lis(3); a.lr_r_a(5)
    a.pi(BIOS_FILL_RECT)

    a.label("lp_end")
    a.jmp("loop")

    # Tank Sprites (8x5 body + 2x2 barrel)
    a.label("draw_p1")
    a.li(COL_BLU); a.lr_r_a(3)
    a.label("draw_p1_c")
    a.lr_k_p()
    a.ld_s(S_P1X); a.lr_r_a(1); a.li(54); a.lr_r_a(2)
    a.lis(8); a.lr_r_a(4); a.lis(4); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.ld_s(S_P1X); a.ai(3); a.lr_r_a(1); a.li(52); a.lr_r_a(2)
    a.lis(2); a.lr_r_a(4); a.lis(2); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.lr_p_k(); a.pop()

    a.label("draw_p2")
    a.li(COL_RED); a.lr_r_a(3)
    a.label("draw_p2_c")
    a.lr_k_p()
    a.ld_s(S_P2X); a.lr_r_a(1); a.li(13); a.lr_r_a(2)
    a.lis(8); a.lr_r_a(4); a.lis(4); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.ld_s(S_P2X); a.ai(3); a.lr_r_a(1); a.li(17); a.lr_r_a(2)
    a.lis(2); a.lr_r_a(4); a.lis(2); a.lr_r_a(5); a.pi(BIOS_FILL_RECT)
    a.lr_p_k(); a.pop()

    a.label("draw_scores")
    a.lr_k_p()
    a.ld_s(S_SC1); a.lr_r_a(0); a.li(36); a.lr_r_a(1); a.lis(2); a.lr_r_a(2)
    a.li(COL_BLU); a.lr_r_a(3); a.li(COL_BG); a.lr_r_a(4); a.pi(BIOS_DIGIT)
    a.ld_s(S_SC2); a.lr_r_a(0); a.li(84); a.lr_r_a(1); a.lis(2); a.lr_r_a(2)
    a.li(COL_RED); a.lr_r_a(3); a.li(COL_BG); a.lr_r_a(4); a.pi(BIOS_DIGIT)
    a.lr_p_k(); a.pop()

    return a.build(4096)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    bios = build_bios()
    assert len(bios) == 2048
    # Trim trailing NOPs to save AVR Flash (bios_len)
    used = 2048
    while used > 512 and bios[used - 1] == 0x2B:
        used -= 1
    used = (used + 15) & ~15
    lines = [
        "/* Auto-generated clean-room Fairchild F8 Channel F BIOS — DO NOT EDIT */",
        "#ifndef CF_BIOS_GEN_H",
        "#define CF_BIOS_GEN_H",
        "#include <stdint.h>",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#endif",
        f"#define CF_BIOS_BYTES {used}u",
        f"static const uint8_t cf_bios_rom[{used}] PROGMEM = {{",
    ]
    for i in range(0, used, 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in bios[i:i+16]) + ",")
    lines.extend(["};", "#endif /* CF_BIOS_GEN_H */"])
    bp = os.path.join(ROOT_DIR, "cf_bios_gen.h")
    with open(bp, "w") as f:
        f.write("\n".join(lines) + "\n")
    print(f"[UCF] Generated {bp} ({used} bytes used of 2048)")

    for name, fn in (
        ("CFHOCKY.CHF", build_cfhocky),
        ("CFDODGE.CHF", build_cfdodge),
        ("CFDUEL.CHF",  build_cfduel),
    ):
        data = fn()
        assert len(data) == 4096 and data[0] == 0x55
        p = os.path.join(OUT_DIR, name)
        with open(p, "wb") as f:
            f.write(data)
        print(f"[UCF] Generated {p} ({len(data)} bytes)")


if __name__ == "__main__":
    main()
