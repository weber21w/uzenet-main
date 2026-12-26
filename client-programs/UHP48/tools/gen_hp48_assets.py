#!/usr/bin/env python3
"""
Generate UHP48 (HP-48G / 48GX / 48SX + Real CHIP-8 & Super-CHIP) assets:
  1. hp48_vm_gen.h        (compiles hp48_vm.c via vmcc.py --stack 512)
  2. default/PONG2P.CH8   (Authentic 64x32 1P/2P [NET2P] CHIP-8 Pong!)
  3. default/INVAD48.CH8  (Authentic 64x32 CHIP-8 Space Invaders!)
  4. default/BRKOUT48.CH8 (Authentic 64x32 CHIP-8 Breakout!)
  5. default/SNAKE48.SC8  (Authentic 128x64 Super-CHIP 00FF Hi-Res Snake!)
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
VMCC = REPO / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"


class Ch8Asm:
    """Clean two-pass CHIP-8 / Super-CHIP assembler (ORG = 0x200)."""
    def __init__(self):
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self):
        return 0x200 + len(self.buf)

    def label(self, name):
        self.labels[name] = self.pc

    def dw(self, w):
        self.buf.extend(((w >> 8) & 0xFF, w & 0xFF))

    def db(self, *vals):
        for v in vals:
            self.buf.append(v & 0xFF)

    def align2(self):
        if len(self.buf) & 1:
            self.buf.append(0)

    def _ref(self, op_hi, target):
        self.fixups.append((len(self.buf), op_hi, target))
        self.dw(op_hi)

    def cls(self):            self.dw(0x00E0)
    def ret(self):            self.dw(0x00EE)
    def exit_vm(self):        self.dw(0x00FD)
    def lores(self):          self.dw(0x00FE)
    def hires(self):          self.dw(0x00FF)
    def scd(self, n):         self.dw(0x00C0 | (n & 0xF))
    def jp(self, t):          self._ref(0x1000, t)
    def call(self, t):        self._ref(0x2000, t)
    def se(self, x, nn):      self.dw(0x3000 | (x << 8) | (nn & 0xFF))
    def sne(self, x, nn):     self.dw(0x4000 | (x << 8) | (nn & 0xFF))
    def sev(self, x, y):      self.dw(0x5000 | (x << 8) | (y << 4))
    def ld(self, x, nn):      self.dw(0x6000 | (x << 8) | (nn & 0xFF))
    def add(self, x, nn):     self.dw(0x7000 | (x << 8) | (nn & 0xFF))
    def ldv(self, x, y):      self.dw(0x8000 | (x << 8) | (y << 4) | 0)
    def orv(self, x, y):      self.dw(0x8000 | (x << 8) | (y << 4) | 1)
    def andv(self, x, y):     self.dw(0x8000 | (x << 8) | (y << 4) | 2)
    def xorv(self, x, y):     self.dw(0x8000 | (x << 8) | (y << 4) | 3)
    def addv(self, x, y):     self.dw(0x8000 | (x << 8) | (y << 4) | 4)
    def subv(self, x, y):     self.dw(0x8000 | (x << 8) | (y << 4) | 5)
    def shr(self, x):         self.dw(0x8000 | (x << 8) | 6)
    def subn(self, x, y):     self.dw(0x8000 | (x << 8) | (y << 4) | 7)
    def shl(self, x):         self.dw(0x8000 | (x << 8) | 0xE)
    def snev(self, x, y):     self.dw(0x9000 | (x << 8) | (y << 4))
    def ldi(self, t):         self._ref(0xA000, t)
    def rnd(self, x, nn):     self.dw(0xC000 | (x << 8) | (nn & 0xFF))
    def drw(self, x, y, n):   self.dw(0xD000 | (x << 8) | (y << 4) | (n & 0xF))
    def skp(self, x):         self.dw(0xE09E | (x << 8))
    def sknp(self, x):        self.dw(0xE0A1 | (x << 8))
    def lddt(self, x):        self.dw(0xF007 | (x << 8))
    def waitk(self, x):       self.dw(0xF00A | (x << 8))
    def setdt(self, x):       self.dw(0xF015 | (x << 8))
    def setst(self, x):       self.dw(0xF018 | (x << 8))
    def addi(self, x):        self.dw(0xF01E | (x << 8))
    def font(self, x):        self.dw(0xF029 | (x << 8))
    def bigfont(self, x):     self.dw(0xF030 | (x << 8))
    def bcd(self, x):         self.dw(0xF033 | (x << 8))
    def save(self, x):        self.dw(0xF055 | (x << 8))
    def load(self, x):        self.dw(0xF065 | (x << 8))

    def finish(self):
        for off, op_hi, target in self.fixups:
            addr = target if isinstance(target, int) else self.labels[target]
            w = op_hi | (addr & 0xFFF)
            self.buf[off] = (w >> 8) & 0xFF
            self.buf[off + 1] = w & 0xFF
        return bytes(self.buf)


# =============================================================================
# 1. PONG2P.CH8 — Authentic 64x32 1P/2P [NET2P] CHIP-8 Pong!
#    P1 keys: 1 (Up) / 4 (Down)  |  P2 keys: C (Up) / D (Down) (AI if idle!)
# =============================================================================
def build_pong2p_ch8():
    a = Ch8Asm()
    # Regs: V0=p1y, V1=p2y, V2=bx, V3=by, V4=bvx, V5=bvy, V6=s1, V7=s2, V8=p2human
    a.cls()
    a.ld(0, 12); a.ld(1, 12)
    a.ld(2, 32); a.ld(3, 15)
    a.ld(4, 1);  a.ld(5, 1)
    a.ld(6, 0);  a.ld(7, 0); a.ld(8, 0)
    a.call("draw_all")

    a.label("loop")
    # Frame pace via Delay Timer (1 tick = 60Hz)
    a.ld(9, 1); a.setdt(9)
    a.label("wait_dt")
    a.lddt(9); a.se(9, 0); a.jp("wait_dt")

    # Erase paddles & ball (XOR!)
    a.call("xor_dyn")

    # P1: Key 1 (Up) or 2 (Up), Key 4 (Down) or 8 (Down)
    a.ld(9, 1); a.sknp(9); a.jp("p1_up")
    a.ld(9, 2); a.sknp(9); a.jp("p1_up")
    a.jp("p1_chk_dn")
    a.label("p1_up")
    a.se(0, 1); a.add(0, 0xFF)
    a.label("p1_chk_dn")
    a.ld(9, 4); a.sknp(9); a.jp("p1_dn")
    a.ld(9, 8); a.sknp(9); a.jp("p1_dn")
    a.jp("p2_ctl")
    a.label("p1_dn")
    a.se(0, 24); a.add(0, 1)

    # P2: Key C (Up) / Key D (Down); otherwise smart CPU!
    a.label("p2_ctl")
    a.ld(9, 0xC); a.sknp(9); a.jp("p2_hu_up")
    a.ld(9, 0xD); a.sknp(9); a.jp("p2_hu_dn")
    a.se(8, 0); a.jp("move_ball")
    # Simple AI tracks by
    a.ldv(9, 1); a.add(9, 3)
    a.subv(9, 3) # VF=1 if p2_mid >= by
    a.se(0xF, 1); a.jp("ai_dn")
    a.se(1, 1); a.add(1, 0xFF); a.jp("move_ball")
    a.label("ai_dn")
    a.se(1, 24); a.add(1, 1); a.jp("move_ball")

    a.label("p2_hu_up")
    a.ld(8, 1); a.se(1, 1); a.add(1, 0xFF); a.jp("move_ball")
    a.label("p2_hu_dn")
    a.ld(8, 1); a.se(1, 24); a.add(1, 1)

    # Move ball
    a.label("move_ball")
    a.addv(2, 4); a.addv(3, 5)
    # Bounce top/bottom (y==1 or y==30)
    a.sne(3, 1);  a.ld(5, 1)
    a.sne(3, 30); a.ld(5, 0xFF)

    # Check P1 paddle (bx == 3)
    a.sne(2, 3); a.jp("chk_p1")
    a.sne(2, 60); a.jp("chk_p2")
    a.jp("chk_score")

    a.label("chk_p1")
    a.ldv(9, 3); a.subv(9, 0) # V9 = by - p1y; VF=1 if by >= p1y
    a.se(0xF, 1); a.jp("chk_score")
    a.ld(0xA, 7); a.subv(0xA, 9) # VF=1 if 7 >= (by - p1y)
    a.se(0xF, 1); a.jp("chk_score")
    a.ld(4, 1); a.ld(9, 2); a.setst(9); a.jp("chk_score")

    a.label("chk_p2")
    a.ldv(9, 3); a.subv(9, 1)
    a.se(0xF, 1); a.jp("chk_score")
    a.ld(0xA, 7); a.subv(0xA, 9)
    a.se(0xF, 1); a.jp("chk_score")
    a.ld(4, 0xFF); a.ld(9, 2); a.setst(9)

    # Score check (bx == 0 or bx == 63)
    a.label("chk_score")
    a.se(2, 0); a.jp("chk_s1")
    a.call("xor_scores")
    a.add(7, 1); a.se(7, 10); a.jp("s2_ok"); a.ld(7, 0)
    a.label("s2_ok")
    a.call("xor_scores")
    a.ld(2, 32); a.ld(3, 15); a.ld(4, 1); a.ld(9, 6); a.setst(9)
    a.jp("redraw")

    a.label("chk_s1")
    a.se(2, 63); a.jp("redraw")
    a.call("xor_scores")
    a.add(6, 1); a.se(6, 10); a.jp("s1_ok"); a.ld(6, 0)
    a.label("s1_ok")
    a.call("xor_scores")
    a.ld(2, 32); a.ld(3, 15); a.ld(4, 0xFF); a.ld(9, 6); a.setst(9)

    a.label("redraw")
    a.call("xor_dyn")
    a.jp("loop")

    # Subroutines
    a.label("draw_all")
    # Center dashed line
    a.ldi("spr_net")
    a.ld(9, 31); a.ld(0xA, 1)
    a.label("net_lp")
    a.drw(9, 0xA, 4); a.add(0xA, 6); a.se(0xA, 31); a.jp("net_lp")
    a.call("xor_scores")
    a.call("xor_dyn")
    a.ret()

    a.label("xor_scores")
    a.ld(9, 22); a.ld(0xA, 2); a.font(6); a.drw(9, 0xA, 5)
    a.ld(9, 38); a.ld(0xA, 2); a.font(7); a.drw(9, 0xA, 5)
    a.ret()

    a.label("xor_dyn")
    a.ldi("spr_pad")
    a.ld(9, 2);  a.drw(9, 0, 7)
    a.ld(9, 61); a.drw(9, 1, 7)
    a.ldi("spr_ball")
    a.drw(2, 3, 2)
    a.ret()

    a.label("spr_pad");  a.db(0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80)
    a.label("spr_ball"); a.db(0xC0, 0xC0)
    a.label("spr_net");  a.db(0x80, 0x00, 0x80, 0x00)
    return a.finish()


# =============================================================================
# 2. INVAD48.CH8 — Authentic 64x32 CHIP-8 Space Invaders!
#    Controls: 4 (Left), 6 (Right), 5 (Fire)
# =============================================================================
def build_invad48_ch8():
    a = Ch8Asm()
    # V0=px, V1=bx, V2=by (0=none), V3=ex, V4=ey, V5=edir, V6=emask (5 aliens), V7=score, V8=tick
    a.cls()
    a.ld(0, 29); a.ld(1, 0); a.ld(2, 0)
    a.ld(3, 6);  a.ld(4, 3); a.ld(5, 1)
    a.ld(6, 0x1F); a.ld(7, 0); a.ld(8, 0)
    a.call("draw_ship")
    a.call("draw_aliens")
    a.call("xor_score")

    a.label("loop")
    a.ld(9, 2); a.setdt(9)
    a.label("wdt")
    a.lddt(9); a.se(9, 0); a.jp("wdt")

    # Erase ship & bullet
    a.call("draw_ship")
    a.se(2, 0); a.call("xor_bul")

    # Move ship (4=Left, 6=Right)
    a.ld(9, 4); a.sknp(9); a.jp("mv_l")
    a.jp("chk_r")
    a.label("mv_l")
    a.se(0, 2); a.add(0, 0xFE)
    a.label("chk_r")
    a.ld(9, 6); a.sknp(9); a.jp("mv_r")
    a.jp("chk_fire")
    a.label("mv_r")
    a.se(0, 56); a.add(0, 2)

    # Fire (5 or 2)
    a.label("chk_fire")
    a.se(2, 0); a.jp("mv_bul")
    a.ld(9, 5); a.sknp(9); a.jp("do_fire")
    a.ld(9, 2); a.sknp(9); a.jp("do_fire")
    a.jp("alien_step")
    a.label("do_fire")
    a.ldv(1, 0); a.add(1, 2); a.ld(2, 26)
    a.ld(9, 2); a.setst(9)
    a.jp("alien_step")

    # Advance bullet
    a.label("mv_bul")
    a.add(2, 0xFE)
    a.se(2, 0); a.jp("chk_hit")
    a.jp("alien_step")

    # Bullet hit check against 5 aliens (ex + i*9, ey)
    a.label("chk_hit")
    a.ldv(9, 2); a.subv(9, 4) # V9 = by - ey
    a.se(0xF, 1); a.jp("alien_step")
    a.ld(0xA, 5); a.subv(0xA, 9)
    a.se(0xF, 1); a.jp("alien_step")
    # Check each alien slot 0..4
    a.ld(0xB, 1) # bit mask
    a.ldv(0xC, 3) # alien x
    a.ld(0xD, 0) # idx
    a.label("hit_lp")
    a.ldv(9, 6); a.andv(9, 0xB); a.se(9, 0); a.jp("hit_chk_x")
    a.jp("hit_nxt")
    a.label("hit_chk_x")
    a.ldv(9, 1); a.subv(9, 0xC) # bx - ax
    a.se(0xF, 1); a.jp("hit_nxt")
    a.ld(0xA, 6); a.subv(0xA, 9)
    a.se(0xF, 1); a.jp("hit_nxt")
    # HIT!
    a.call("draw_aliens")
    a.xorv(6, 0xB)
    a.call("draw_aliens")
    a.ld(2, 0)
    a.call("xor_score")
    a.add(7, 1); a.se(7, 10); a.jp("sc_ok"); a.ld(7, 0)
    a.label("sc_ok")
    a.call("xor_score")
    a.ld(9, 4); a.setst(9)
    # Respawn wave if all cleared
    a.se(6, 0); a.jp("alien_step")
    a.ld(6, 0x1F); a.ld(3, 6); a.ld(4, 3); a.call("draw_aliens")
    a.jp("alien_step")
    a.label("hit_nxt")
    a.shl(0xB); a.add(0xC, 9); a.add(0xD, 1); a.se(0xD, 5); a.jp("hit_lp")

    # Alien march every 4 ticks
    a.label("alien_step")
    a.add(8, 1); a.se(8, 4); a.jp("redraw")
    a.ld(8, 0)
    a.call("draw_aliens")
    a.addv(3, 5)
    a.se(3, 18); a.jp("chk_al_l")
    a.ld(5, 0xFF); a.add(4, 2)
    a.label("chk_al_l")
    a.se(3, 2); a.jp("al_dn")
    a.ld(5, 1); a.add(4, 2)
    a.label("al_dn")
    a.se(4, 23); a.jp("al_ok")
    a.ld(4, 3); a.ld(6, 0x1F)
    a.label("al_ok")
    a.call("draw_aliens")

    a.label("redraw")
    a.call("draw_ship")
    a.se(2, 0); a.call("xor_bul")
    a.jp("loop")

    # Draw helpers
    a.label("draw_ship")
    a.ldi("spr_ship"); a.ld(9, 28); a.drw(0, 9, 4); a.ret()

    a.label("xor_bul")
    a.ldi("spr_bul"); a.drw(1, 2, 2); a.ret()

    a.label("xor_score")
    a.ld(9, 58); a.ld(0xA, 1); a.font(7); a.drw(9, 0xA, 5); a.ret()

    a.label("draw_aliens")
    a.ldi("spr_alien")
    a.ld(0xB, 1); a.ldv(0xC, 3); a.ld(0xD, 0)
    a.label("da_lp")
    a.ldv(9, 6); a.andv(9, 0xB); a.se(9, 0); a.drw(0xC, 4, 4)
    a.shl(0xB); a.add(0xC, 9); a.add(0xD, 1); a.se(0xD, 5); a.jp("da_lp")
    a.ret()

    a.label("spr_ship");  a.db(0x20, 0x70, 0xF8, 0xF8)
    a.label("spr_bul");   a.db(0x80, 0x80)
    a.label("spr_alien"); a.db(0x50, 0xF8, 0xA8, 0x50)
    return a.finish()


# =============================================================================
# 3. BRKOUT48.CH8 — Authentic 64x32 CHIP-8 Breakout!
#    Controls: 4 (Left), 6 (Right)
# =============================================================================
def build_brkout48_ch8():
    a = Ch8Asm()
    # V0=px, V1=bx, V2=by, V3=vx, V4=vy, V5=score
    a.cls()
    a.ld(0, 28); a.ld(1, 32); a.ld(2, 24); a.ld(3, 1); a.ld(4, 0xFF); a.ld(5, 0)
    # Draw 3 rows of 8 bricks!
    a.ldi("spr_brick")
    a.ld(6, 4) # y = 4, 7, 10
    a.label("br_ylp")
    a.ld(7, 4) # x = 4..53 step 7
    a.label("br_xlp")
    a.drw(7, 6, 2)
    a.add(7, 7); a.se(7, 60); a.jp("br_xlp")
    a.add(6, 3); a.se(6, 13); a.jp("br_ylp")

    a.call("xor_pad"); a.call("xor_ball")

    a.label("loop")
    a.ld(9, 2); a.setdt(9)
    a.label("wdt"); a.lddt(9); a.se(9, 0); a.jp("wdt")

    a.call("xor_pad"); a.call("xor_ball")
    a.ld(9, 4); a.sknp(9); a.jp("ml"); a.jp("cr")
    a.label("ml"); a.se(0, 2); a.add(0, 0xFE)
    a.label("cr")
    a.ld(9, 6); a.sknp(9); a.jp("mr"); a.jp("mb")
    a.label("mr"); a.se(0, 54); a.add(0, 2)

    a.label("mb")
    a.addv(1, 3); a.addv(2, 4)
    a.sne(1, 1);  a.ld(3, 1)
    a.sne(1, 61); a.ld(3, 0xFF)
    a.sne(2, 1);  a.ld(4, 1)

    # Paddle hit @ by == 28
    a.sne(2, 28); a.jp("chk_pad")
    a.sne(2, 31); a.jp("reset_b")
    a.jp("draw_b")

    a.label("chk_pad")
    a.ldv(9, 1); a.subv(9, 0)
    a.se(0xF, 1); a.jp("draw_b")
    a.ld(0xA, 9); a.subv(0xA, 9)
    a.se(0xF, 1); a.jp("draw_b")
    a.ld(4, 0xFF); a.ld(9, 2); a.setst(9); a.jp("draw_b")

    a.label("reset_b")
    a.ld(1, 32); a.ld(2, 24); a.ld(4, 0xFF); a.ld(9, 5); a.setst(9)

    a.label("draw_b")
    a.call("xor_pad")
    # Draw ball: if VF==1 (collided with brick!), bounce vy & beep!
    a.ldi("spr_ball"); a.drw(1, 2, 2)
    a.se(0xF, 1); a.jp("loop")
    # Erase hit brick cleanly & reverse vy
    a.ld(9, 3); a.setst(9)
    a.se(4, 1); a.jp("inv_to_dn")
    a.ld(4, 0xFF); a.jp("loop")
    a.label("inv_to_dn")
    a.ld(4, 1); a.jp("loop")

    a.label("xor_pad"); a.ldi("spr_pad"); a.ld(9, 29); a.drw(0, 9, 2); a.ret()
    a.label("xor_ball"); a.ldi("spr_ball"); a.drw(1, 2, 2); a.ret()

    a.label("spr_brick"); a.db(0xFC, 0xFC)
    a.label("spr_pad");   a.db(0xFF, 0xFF)
    a.label("spr_ball");  a.db(0xC0, 0xC0)
    return a.finish()


# =============================================================================
# 4. SNAKE48.SC8 — Authentic 128x64 Super-CHIP (00FF) Hi-Res Snake!
#    Exercises 00FF (128x64), DXY0 (16x16 hi-res title icon), FX30 (8x10 big font)!
#    Controls: 2 (Up), 8 (Down), 4 (Left), 6 (Right)
# =============================================================================
def build_snake48_sc8():
    a = Ch8Asm()
    # V0=hx, V1=hy, V2=dx, V3=dy, V4=fx, V5=fy, V6=score (0..9)
    a.hires()
    a.cls()
    # Draw crisp 128x64 border top & bottom
    a.ldi("spr_h8")
    a.ld(7, 0)
    a.label("top_lp")
    a.ld(8, 0);  a.drw(7, 8, 1)
    a.ld(8, 63); a.drw(7, 8, 1)
    a.add(7, 8); a.se(7, 128); a.jp("top_lp")

    # Draw 16x16 Super-CHIP (DXY0) emblem in top-right!
    a.ldi("spr_logo16"); a.ld(7, 108); a.ld(8, 4); a.drw(7, 8, 0)

    a.ld(0, 40); a.ld(1, 32); a.ld(2, 4); a.ld(3, 0)
    a.ld(4, 72); a.ld(5, 28); a.ld(6, 0)
    a.call("xor_score")
    a.call("xor_food")
    a.call("draw_seg")

    a.label("loop")
    a.ld(9, 3); a.setdt(9)
    a.label("wdt"); a.lddt(9); a.se(9, 0); a.jp("wdt")

    # Controls: 2=Up, 8=Down, 4=Left, 6=Right
    a.ld(9, 2); a.sknp(9); a.jp("dir_u")
    a.ld(9, 8); a.sknp(9); a.jp("dir_d")
    a.ld(9, 4); a.sknp(9); a.jp("dir_l")
    a.ld(9, 6); a.sknp(9); a.jp("dir_r")
    a.jp("step")
    a.label("dir_u"); a.ld(2, 0); a.ld(3, 0xFC); a.jp("step")
    a.label("dir_d"); a.ld(2, 0); a.ld(3, 4);    a.jp("step")
    a.label("dir_l"); a.ld(2, 0xFC); a.ld(3, 0); a.jp("step")
    a.label("dir_r"); a.ld(2, 4); a.ld(3, 0)

    a.label("step")
    a.addv(0, 2); a.addv(1, 3)
    # Wrap at 100 (leaving right HUD) and 60
    a.ld(9, 100); a.subv(9, 0); a.se(0xF, 1); a.ld(0, 4)
    a.se(0, 0); a.jp("x_ok"); a.ld(0, 96)
    a.label("x_ok")
    a.ld(9, 60); a.subv(9, 1); a.se(0xF, 1); a.ld(1, 4)
    a.se(1, 0); a.jp("y_ok"); a.ld(1, 56)
    a.label("y_ok")

    # Check food eat (hx==fx && hy==fy)
    a.sev(0, 4); a.jp("no_eat")
    a.sev(1, 5); a.jp("no_eat")
    a.call("xor_food")
    a.call("xor_score")
    a.add(6, 1); a.se(6, 10); a.jp("sc_ok"); a.ld(6, 0)
    a.label("sc_ok")
    a.call("xor_score")
    a.ld(9, 4); a.setst(9)
    # New random food aligned to 4px grid
    a.rnd(4, 0x5C); a.add(4, 4)
    a.rnd(5, 0x34); a.add(5, 4)
    a.call("xor_food")

    a.label("no_eat")
    a.call("draw_seg")
    a.jp("loop")

    a.label("draw_seg");  a.ldi("spr_seg");  a.drw(0, 1, 3); a.ret()
    a.label("xor_food");  a.ldi("spr_food"); a.drw(4, 5, 3); a.ret()
    a.label("xor_score"); a.ld(9, 112); a.ld(0xA, 24); a.bigfont(6); a.drw(9, 0xA, 10); a.ret()

    a.label("spr_h8");   a.db(0xFF)
    a.label("spr_seg");  a.db(0xE0, 0xE0, 0xE0)
    a.label("spr_food"); a.db(0x40, 0xE0, 0x40)
    a.align2()
    a.label("spr_logo16")
    a.db(
        0x07,0xE0, 0x1F,0xF8, 0x38,0x1C, 0x60,0x06,
        0x66,0x66, 0xC6,0x63, 0xC0,0x03, 0xC0,0x03,
        0xC4,0x23, 0xC3,0xC3, 0x60,0x06, 0x60,0x06,
        0x38,0x1C, 0x1F,0xF8, 0x07,0xE0, 0x00,0x00,
    )
    return a.finish()


def build_vm_header():
    src = ROOT / "hp48_vm.c"
    out_prefix = ROOT / "hp48_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(src), "-o", str(out_prefix),
         "--prefix", "HP48_VM", "--stack", "512"],
        check=True,
    )
    code = (ROOT / "hp48_vm_gen.code.bin").read_bytes()
    data = (ROOT / "hp48_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "hp48_vm_gen.h").read_text()

    nz = [i for i, b in enumerate(data) if b != 0]
    init_off = nz[0] if nz else 0
    init_end = (nz[-1] + 1) if nz else 1
    init_slice = data[init_off:init_end]

    lines = [
        "/* Auto-generated by tools/gen_hp48_assets.py — do not edit. */",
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
        f"#define HP48_VM_DATA_INIT_OFF {init_off}u",
        f"#define HP48_VM_DATA_INIT_LEN {len(init_slice)}u",
        f"static const uint8_t hp48_vm_code[{len(code)}] PROGMEM = {{",
    ]
    for i in range(0, len(code), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in code[i:i+16]) + ",")
    lines.append("};")
    lines.append(f"static const uint8_t hp48_vm_data_init[{len(init_slice)}] PROGMEM = {{")
    for i in range(0, len(init_slice), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in init_slice[i:i+16]) + ",")
    lines.append("};")
    (ROOT / "hp48_vm_gen.h").write_text("\n".join(lines) + "\n")
    for ext in (".code.bin", ".data.bin", ".map"):
        p = ROOT / f"hp48_vm_gen{ext}"
        if p.exists():
            p.unlink()
    print(f"Generated hp48_vm_gen.h: code={len(code)} B, data={len(data)} B, total={len(code)+len(data)} B (init={len(init_slice)} B)")


def main():
    build_vm_header()
    d = ROOT / "default"
    for fn, builder in [
        ("PONG2P.CH8", build_pong2p_ch8),
        ("INVAD48.CH8", build_invad48_ch8),
        ("BRKOUT48.CH8", build_brkout48_ch8),
        ("SNAKE48.SC8", build_snake48_sc8),
    ]:
        raw = builder()
        (d / fn).write_bytes(raw)
        print(f"Generated default/{fn}: {len(raw)} B")


if __name__ == "__main__":
    main()
