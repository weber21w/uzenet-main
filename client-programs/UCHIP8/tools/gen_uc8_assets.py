#!/usr/bin/env python3
"""
Generate built-in CHIP-8 / SCHIP 1.1 font header (c8_font_gen.h) + 3 native .CH8 games:
  - c8_font_gen.h       (80 B 4x5 hex font at $0050 + 100 B 8x10 SCHIP digits at $00A0)
  - default/C8BRIX.CH8  ("Brix 8"     — classic CHIP-8 3-row brick breaker)
  - default/C8INVAD.CH8 ("Invaders 8" — classic CHIP-8 space invaders vs alien squad)
  - default/C8PONG2P.CH8("Pong 2P"    — 2-Player simultaneous CHIP-8 Pong + Solo AI)

All 3 cartridges are 100% authentic CHIP-8 bytecode loaded at $0200, compatible with
UCHIP8 and any standard CHIP-8 / Octo emulator!
"""
import os
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_FONT = os.path.join(ROOT, "c8_font_gen.h")
OUT_DIR = os.path.join(ROOT, "default")

# Standard 4x5 CHIP-8 Hex Font (0..F, 80 bytes at $0050-$009F)
FONT_4X5 = [
    0xF0, 0x90, 0x90, 0x90, 0xF0,  # 0
    0x20, 0x60, 0x20, 0x20, 0x70,  # 1
    0xF0, 0x10, 0xF0, 0x80, 0xF0,  # 2
    0xF0, 0x10, 0xF0, 0x10, 0xF0,  # 3
    0x90, 0x90, 0xF0, 0x10, 0x10,  # 4
    0xF0, 0x80, 0xF0, 0x10, 0xF0,  # 5
    0xF0, 0x80, 0xF0, 0x90, 0xF0,  # 6
    0xF0, 0x10, 0x20, 0x40, 0x40,  # 7
    0xF0, 0x90, 0xF0, 0x90, 0xF0,  # 8
    0xF0, 0x90, 0xF0, 0x10, 0xF0,  # 9
    0xF0, 0x90, 0xF0, 0x90, 0x90,  # A
    0xE0, 0x90, 0xE0, 0x90, 0xE0,  # B
    0xF0, 0x80, 0x80, 0x80, 0xF0,  # C
    0xE0, 0x90, 0x90, 0x90, 0xE0,  # D
    0xF0, 0x80, 0xF0, 0x80, 0xF0,  # E
    0xF0, 0x80, 0xF0, 0x80, 0x80,  # F
]

# Standard 8x10 SCHIP High-Res Digits (0..9, 100 bytes at $00A0-$0103)
FONT_8X10 = [
    0x3C, 0x7E, 0xE7, 0xC3, 0xC3, 0xC3, 0xC3, 0xE7, 0x7E, 0x3C,  # 0
    0x18, 0x38, 0x58, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C,  # 1
    0x3E, 0x7F, 0xC3, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xFF, 0xFF,  # 2
    0x3C, 0x7E, 0xC3, 0x03, 0x0E, 0x0E, 0x03, 0xC3, 0x7E, 0x3C,  # 3
    0x06, 0x0E, 0x1E, 0x36, 0x66, 0xC6, 0xFF, 0xFF, 0x06, 0x06,  # 4
    0xFF, 0xFF, 0xC0, 0xC0, 0xFC, 0xFE, 0x03, 0xC3, 0x7E, 0x3C,  # 5
    0x3E, 0x7C, 0xC0, 0xC0, 0xFC, 0xFE, 0xC3, 0xC3, 0x7E, 0x3C,  # 6
    0xFF, 0xFF, 0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x60, 0x60,  # 7
    0x3C, 0x7E, 0xC3, 0xC3, 0x7E, 0x7E, 0xC3, 0xC3, 0x7E, 0x3C,  # 8
    0x3C, 0x7E, 0xC3, 0xC3, 0x7F, 0x3F, 0x03, 0x03, 0x3E, 0x7C,  # 9
]


class AsmChip8:
    """Clean two-pass CHIP-8 / SCHIP 1.1 assembler."""
    def __init__(self, org=0x0200):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (off, mask_hi, lbl)

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        assert name not in self.labels, f"Duplicate label {name}"
        self.labels[name] = self.pc

    def op(self, word):
        self.buf.append((word >> 8) & 0xFF)
        self.buf.append(word & 0xFF)

    def db(self, *vals):
        for v in vals:
            self.buf.append(v & 0xFF)

    def align2(self):
        if len(self.buf) & 1:
            self.buf.append(0)

    def _op_addr(self, hi4, lbl):
        self.fixups.append((len(self.buf), hi4, lbl))
        self.buf.extend([0, 0])

    # CHIP-8 opcodes
    def cls(self):           self.op(0x00E0)
    def ret(self):           self.op(0x00EE)
    def jp(self, lbl):       self._op_addr(0x1, lbl)
    def call(self, lbl):     self._op_addr(0x2, lbl)
    def se_i(self, x, nn):   self.op(0x3000 | (x << 8) | (nn & 0xFF))
    def sne_i(self, x, nn):  self.op(0x4000 | (x << 8) | (nn & 0xFF))
    def se_r(self, x, y):    self.op(0x5000 | (x << 8) | (y << 4))
    def ld_i(self, x, nn):   self.op(0x6000 | (x << 8) | (nn & 0xFF))
    def add_i(self, x, nn):  self.op(0x7000 | (x << 8) | (nn & 0xFF))
    def ld_r(self, x, y):    self.op(0x8000 | (x << 8) | (y << 4))
    def or_r(self, x, y):    self.op(0x8001 | (x << 8) | (y << 4))
    def and_r(self, x, y):   self.op(0x8002 | (x << 8) | (y << 4))
    def xor_r(self, x, y):   self.op(0x8003 | (x << 8) | (y << 4))
    def add_r(self, x, y):   self.op(0x8004 | (x << 8) | (y << 4))
    def sub_r(self, x, y):   self.op(0x8005 | (x << 8) | (y << 4))
    def shr(self, x):        self.op(0x8006 | (x << 8))
    def subn_r(self, x, y):  self.op(0x8007 | (x << 8) | (y << 4))
    def shl(self, x):        self.op(0x800E | (x << 8))
    def sne_r(self, x, y):   self.op(0x9000 | (x << 8) | (y << 4))
    def ld_I(self, lbl):     self._op_addr(0xA, lbl)
    def rnd(self, x, nn):    self.op(0xC000 | (x << 8) | (nn & 0xFF))
    def drw(self, x, y, n):  self.op(0xD000 | (x << 8) | (y << 4) | (n & 0xF))
    def skp(self, x):        self.op(0xE09E | (x << 8))
    def sknp(self, x):       self.op(0xE0A1 | (x << 8))
    def ld_dt(self, x):      self.op(0xF007 | (x << 8))
    def ld_k(self, x):       self.op(0xF00A | (x << 8))
    def set_dt(self, x):     self.op(0xF015 | (x << 8))
    def set_st(self, x):     self.op(0xF018 | (x << 8))
    def add_I(self, x):      self.op(0xF01E | (x << 8))
    def ld_f(self, x):       self.op(0xF029 | (x << 8))
    def bcd(self, x):        self.op(0xF033 | (x << 8))
    def save_v(self, x):     self.op(0xF055 | (x << 8))
    def load_v(self, x):     self.op(0xF065 | (x << 8))

    def build(self):
        out = bytearray(self.buf)
        for off, hi4, lbl in self.fixups:
            tgt = lbl if isinstance(lbl, int) else self.labels[lbl]
            word = ((hi4 & 0xF) << 12) | (tgt & 0x0FFF)
            out[off] = (word >> 8) & 0xFF
            out[off + 1] = word & 0xFF
        return bytes(out)


# =========================================================================
# Game 1: C8BRIX.CH8 — Classic CHIP-8 Brix (Brick Breaker)
# =========================================================================
def build_c8_brix():
    # Regs: V0=paddleX, V1=paddleY(30), V2=ballX, V3=ballY, V4=dx, V5=dy, V6=score
    a = AsmChip8(0x0200)
    a.cls()

    # Draw 3 rows of 12 bricks (each 4x2 at x=2,7,12,...,57; y=7,10,13)
    a.ld_I("spr_brick")
    a.ld_i(8, 7)       # y = 7
    a.label("br_row")
    a.ld_i(7, 2)       # x = 2
    a.label("br_col")
    a.drw(7, 8, 2)
    a.add_i(7, 5)
    a.se_i(7, 62)
    a.jp("br_col")
    a.add_i(8, 3)
    a.se_i(8, 16)
    a.jp("br_row")

    # Init paddle, ball, score
    a.ld_i(0, 28)  # paddle X
    a.ld_i(1, 30)  # paddle Y
    a.ld_i(2, 31)  # ball X
    a.ld_i(3, 22)  # ball Y
    a.ld_i(4, 1)   # dx = +1
    a.ld_i(5, 1)   # dy = +1
    a.ld_i(6, 0)   # score = 0

    # Draw initial paddle, ball, and 2-digit score at top-left
    a.ld_I("spr_pad");  a.drw(0, 1, 1)
    a.ld_I("spr_ball"); a.drw(2, 3, 2)
    a.call("draw_score")
    a.ld_i(9, 4); a.set_st(9)

    # ---- Main 60 Hz Loop ----
    a.label("bx_loop")
    a.ld_i(9, 1); a.set_dt(9)
    a.label("bx_wait")
    a.ld_dt(9); a.se_i(9, 0); a.jp("bx_wait")

    # Erase paddle & move on Key 4 (Left) / Key 6 (Right)
    a.ld_I("spr_pad"); a.drw(0, 1, 1)
    a.ld_i(9, 4); a.sknp(9); a.jp("bx_left")
    a.jp("bx_chk_r")
    a.label("bx_left")
    a.se_i(0, 2); a.add_i(0, 0xFE)
    a.label("bx_chk_r")
    a.ld_i(9, 6); a.sknp(9); a.jp("bx_right")
    a.jp("bx_pdraw")
    a.label("bx_right")
    a.se_i(0, 54); a.add_i(0, 2)
    a.label("bx_pdraw")
    a.drw(0, 1, 1)

    # Erase ball & advance
    a.ld_I("spr_ball"); a.drw(2, 3, 2)
    a.add_r(2, 4)
    a.add_r(3, 5)

    # Left/right screen wall bounce (x <= 1 or x >= 61)
    a.sne_i(2, 1);  a.ld_i(4, 1)
    a.sne_i(2, 61); a.ld_i(4, 0xFF)
    # Top wall bounce (y <= 6)
    a.sne_i(3, 6);  a.ld_i(5, 1)

    # Bottom miss check (y == 31 -> reset ball above paddle)
    a.sne_i(3, 31); a.jp("bx_miss")

    # Draw ball at new pos — check VF collision (paddle OR brick!)
    a.ld_I("spr_ball"); a.drw(2, 3, 2)
    a.se_i(15, 1); a.jp("bx_loop")

    # Collision! If ball Y >= 28 it hit paddle -> bounce up!
    a.ld_i(9, 27); a.ld_r(10, 3); a.sub_r(10, 9)  # VF=1 if y >= 27
    a.se_i(15, 1); a.jp("bx_hit_brick")
    a.ld_i(5, 0xFF)
    a.ld_i(9, 2); a.set_st(9)
    a.jp("bx_loop")

    # Hit a brick! Erase brick cell cleanly (snap to brick grid), bounce Y, +1 score!
    a.label("bx_hit_brick")
    a.ld_I("spr_ball"); a.drw(2, 3, 2)  # restore collided pixel
    # Bounce dy
    a.ld_i(9, 0); a.sub_r(9, 5); a.ld_r(5, 9)
    # Erase score, inc score, redraw score
    a.call("draw_score")
    a.add_i(6, 1)
    a.se_i(6, 99); a.jp("bx_sc_ok")
    a.ld_i(6, 0)
    a.label("bx_sc_ok")
    a.call("draw_score")
    a.ld_i(9, 4); a.set_st(9)
    # Re-draw ball after stepping out of brick
    a.add_r(3, 5)
    a.ld_I("spr_ball"); a.drw(2, 3, 2)
    a.jp("bx_loop")

    a.label("bx_miss")
    a.ld_i(2, 31); a.ld_i(3, 20); a.ld_i(5, 1)
    a.ld_i(9, 10); a.set_st(9)
    a.ld_I("spr_ball"); a.drw(2, 3, 2)
    a.jp("bx_loop")

    # Subroutine: XOR-draw 2-digit BCD score (V6) at (2,0) & (7,0)
    a.label("draw_score")
    a.ld_I("bcd_buf"); a.bcd(6)
    a.ld_r(13, 0); a.ld_r(14, 1); a.ld_r(12, 2)  # save V0,V1,V2
    a.load_v(2)  # V0=hundreds, V1=tens, V2=ones
    a.ld_i(10, 2); a.ld_i(11, 0)
    a.ld_f(1); a.drw(10, 11, 5)
    a.ld_i(10, 7)
    a.ld_f(2); a.drw(10, 11, 5)
    a.ld_r(0, 13); a.ld_r(1, 14); a.ld_r(2, 12)
    a.ret()

    a.align2()
    a.label("spr_brick"); a.db(0xF0, 0xF0)
    a.label("spr_pad");   a.db(0xFF)
    a.label("spr_ball");  a.db(0xC0, 0xC0)
    a.label("bcd_buf");   a.db(0, 0, 0, 0)

    rom = a.build()
    print(f"[ROM] C8BRIX.CH8: {len(rom)} bytes")
    return rom


# =========================================================================
# Game 2: C8INVAD.CH8 — Classic CHIP-8 Space Invaders
# =========================================================================
def build_c8_invaders():
    # Regs: V0=shipX, V1=shipY(28), V2=shotX, V3=shotY(0=off),
    #       V4=a1X, V5=a1Y, V6=a2X, V7=a2Y, V8=dir(1 or FF), V9=score, VA=tick
    a = AsmChip8(0x0200)
    a.cls()

    a.ld_i(0, 29); a.ld_i(1, 28)
    a.ld_i(2, 31); a.ld_i(3, 0)
    a.ld_i(4, 10); a.ld_i(5, 7)
    a.ld_i(6, 34); a.ld_i(7, 13)
    a.ld_i(8, 1)
    a.ld_i(9, 0)
    a.ld_i(10, 0)

    a.ld_I("spr_ship");  a.drw(0, 1, 3)
    a.ld_I("spr_alien"); a.drw(4, 5, 4)
    a.ld_I("spr_alien"); a.drw(6, 7, 4)
    a.call("iv_score")
    a.ld_i(11, 4); a.set_st(11)

    a.label("iv_loop")
    a.ld_i(11, 1); a.set_dt(11)
    a.label("iv_wait")
    a.ld_dt(11); a.se_i(11, 0); a.jp("iv_wait")

    # Move ship: Key 4 (Left) / Key 6 (Right)
    a.ld_I("spr_ship"); a.drw(0, 1, 3)
    a.ld_i(11, 4); a.sknp(11); a.jp("iv_left")
    a.jp("iv_rchk")
    a.label("iv_left")
    a.se_i(0, 2); a.add_i(0, 0xFF)
    a.label("iv_rchk")
    a.ld_i(11, 6); a.sknp(11); a.jp("iv_right")
    a.jp("iv_sdraw")
    a.label("iv_right")
    a.se_i(0, 56); a.add_i(0, 1)
    a.label("iv_sdraw")
    a.drw(0, 1, 3)

    # Fire shot on Key 5 (A) or Key 0 (B)
    a.se_i(3, 0); a.jp("iv_shot_mv")
    a.ld_i(11, 5); a.sknp(11); a.jp("iv_fire")
    a.ld_i(11, 0); a.sknp(11); a.jp("iv_fire")
    a.jp("iv_aliens")

    a.label("iv_fire")
    a.ld_r(2, 0); a.add_i(2, 2); a.ld_i(3, 25)
    a.ld_I("spr_shot"); a.drw(2, 3, 2)
    a.ld_i(11, 2); a.set_st(11)
    a.jp("iv_aliens")

    a.label("iv_shot_mv")
    a.ld_I("spr_shot"); a.drw(2, 3, 2)  # erase old shot
    a.add_i(3, 0xFE)                    # move up 2px
    a.ld_i(11, 6); a.ld_r(12, 3); a.sub_r(12, 11)  # VF=1 if y >= 6
    a.se_i(15, 1); a.jp("iv_shot_off")
    a.drw(2, 3, 2)
    a.se_i(15, 1); a.jp("iv_aliens")
    # Hit an alien!! Erase shot, score++, respawn aliens, beep!
    a.drw(2, 3, 2)
    a.ld_i(3, 0)
    a.call("iv_score")
    a.add_i(9, 1)
    a.se_i(9, 99); a.jp("iv_sc_ok")
    a.ld_i(9, 0)
    a.label("iv_sc_ok")
    a.call("iv_score")
    a.ld_i(11, 6); a.set_st(11)
    a.jp("iv_aliens")

    a.label("iv_shot_off")
    a.ld_i(3, 0)

    # Move both aliens every 2 frames
    a.label("iv_aliens")
    a.add_i(10, 1)
    a.ld_r(11, 10); a.ld_i(12, 1); a.and_r(11, 12)
    a.se_i(11, 0); a.jp("iv_loop")

    a.ld_I("spr_alien"); a.drw(4, 5, 4); a.drw(6, 7, 4)
    a.add_r(4, 8); a.add_r(6, 8)
    a.sne_i(6, 55); a.ld_i(8, 0xFF)
    a.sne_i(4, 3);  a.ld_i(8, 1)
    a.drw(4, 5, 4); a.drw(6, 7, 4)
    a.jp("iv_loop")

    # Score subroutine (V9 at top-left)
    a.label("iv_score")
    a.ld_I("iv_bcd"); a.bcd(9)
    a.ld_r(13, 0); a.ld_r(14, 1); a.ld_r(12, 2)
    a.load_v(2)
    a.ld_i(11, 2); a.ld_i(15, 0)
    a.ld_f(1); a.drw(11, 15, 5)
    a.ld_i(11, 7)
    a.ld_f(2); a.drw(11, 15, 5)
    a.ld_r(0, 13); a.ld_r(1, 14); a.ld_r(2, 12)
    a.ret()

    a.align2()
    a.label("spr_ship");  a.db(0x20, 0x70, 0xF8)
    a.label("spr_alien"); a.db(0x50, 0xF8, 0xA8, 0x50)
    a.label("spr_shot");  a.db(0x80, 0x80)
    a.label("iv_bcd");    a.db(0, 0, 0, 0)

    rom = a.build()
    print(f"[ROM] C8INVAD.CH8: {len(rom)} bytes")
    return rom


# =========================================================================
# Game 3: C8PONG2P.CH8 — Iconic 1978 CHIP-8 2-Player Pong (+ Solo AI Fallback)
#   P1: Key 2 (Up) / Key 8 (Down)
#   P2: Key C (Up) / Key D (Down) — switches from AI to 2P human on first press!
# =========================================================================
def build_c8_pong2p():
    # Regs: V0=p1Y, V1=p2Y, V2=ballX, V3=ballY, V4=dx(1/FF), V5=dy(1/FF),
    #       V6=s1, V7=s2, V8=p2_human(0/1), V9=tick
    a = AsmChip8(0x0200)
    a.cls()

    # Draw dotted center net (x=31, y=1,5,9,13,17,21,25,29)
    a.ld_I("spr_dot")
    a.ld_i(10, 31); a.ld_i(11, 1)
    a.label("pg_net")
    a.drw(10, 11, 2)
    a.add_i(11, 4)
    a.se_i(11, 33)
    a.jp("pg_net")

    # Init state
    a.ld_i(0, 13); a.ld_i(1, 13)
    a.ld_i(2, 31); a.ld_i(3, 15)
    a.ld_i(4, 1);  a.ld_i(5, 1)
    a.ld_i(6, 0);  a.ld_i(7, 0)
    a.ld_i(8, 0);  a.ld_i(9, 0)

    # Draw paddles, ball, scores
    a.ld_i(10, 2);  a.ld_I("spr_pad"); a.drw(10, 0, 6)
    a.ld_i(10, 60); a.drw(10, 1, 6)
    a.ld_I("spr_ball"); a.drw(2, 3, 2)
    a.call("pg_draw_s1"); a.call("pg_draw_s2")
    a.ld_i(10, 4); a.set_st(10)

    # ---- Main 60 Hz Loop ----
    a.label("pg_loop")
    a.ld_i(10, 1); a.set_dt(10)
    a.label("pg_wait")
    a.ld_dt(10); a.se_i(10, 0); a.jp("pg_wait")

    # P1 paddle: Key 2 (Up) / Key 8 (Down)
    a.ld_i(10, 2); a.ld_I("spr_pad"); a.drw(10, 0, 6)
    a.ld_i(11, 2); a.sknp(11); a.jp("pg_p1u")
    a.jp("pg_p1dc")
    a.label("pg_p1u")
    a.se_i(0, 1); a.add_i(0, 0xFF)
    a.label("pg_p1dc")
    a.ld_i(11, 8); a.sknp(11); a.jp("pg_p1d")
    a.jp("pg_p1dr")
    a.label("pg_p1d")
    a.se_i(0, 25); a.add_i(0, 1)
    a.label("pg_p1dr")
    a.drw(10, 0, 6)

    # P2 paddle: Key C (Up) / Key D (Down) + Solo AI when V8 == 0
    a.ld_i(10, 60); a.ld_I("spr_pad"); a.drw(10, 1, 6)
    a.ld_i(11, 0xC); a.sknp(11); a.jp("pg_p2u")
    a.jp("pg_p2dc")
    a.label("pg_p2u")
    a.ld_i(8, 1); a.se_i(1, 1); a.add_i(1, 0xFF)
    a.label("pg_p2dc")
    a.ld_i(11, 0xD); a.sknp(11); a.jp("pg_p2d")
    a.jp("pg_p2ai")
    a.label("pg_p2d")
    a.ld_i(8, 1); a.se_i(1, 25); a.add_i(1, 1)
    a.jp("pg_p2dr")

    a.label("pg_p2ai")
    a.se_i(8, 0); a.jp("pg_p2dr")
    # Solo AI tracks ball Y every other frame
    a.ld_r(11, 9); a.ld_i(12, 1); a.and_r(11, 12)
    a.se_i(11, 0); a.jp("pg_p2dr")
    a.ld_r(11, 1); a.add_i(11, 2)  # paddle center
    a.ld_r(12, 3); a.sub_r(12, 11) # VF=1 if ballY >= center
    a.se_i(15, 1); a.jp("pg_ai_u")
    a.se_i(1, 25); a.add_i(1, 1); a.jp("pg_p2dr")
    a.label("pg_ai_u")
    a.se_i(1, 1); a.add_i(1, 0xFF)

    a.label("pg_p2dr")
    a.drw(10, 1, 6)

    # Ball movement
    a.add_i(9, 1)
    a.ld_I("spr_ball"); a.drw(2, 3, 2)
    a.add_r(2, 4); a.add_r(3, 5)

    # Top/bottom bounce
    a.sne_i(3, 0);  a.ld_i(5, 1)
    a.sne_i(3, 30); a.ld_i(5, 0xFF)

    # Left paddle hit (ballX == 3)
    a.se_i(2, 3); a.jp("pg_rp")
    a.ld_r(11, 3); a.add_i(11, 1); a.sub_r(11, 0)  # VF=1 if ballY+1 >= p1Y
    a.se_i(15, 1); a.jp("pg_rp")
    a.ld_i(12, 7); a.sub_r(12, 11)                 # VF=1 if (ballY+1-p1Y) <= 7
    a.se_i(15, 1); a.jp("pg_rp")
    a.ld_i(4, 1); a.ld_i(10, 2); a.set_st(10)

    # Right paddle hit (ballX == 59)
    a.label("pg_rp")
    a.se_i(2, 59); a.jp("pg_gl")
    a.ld_r(11, 3); a.add_i(11, 1); a.sub_r(11, 1)
    a.se_i(15, 1); a.jp("pg_gl")
    a.ld_i(12, 7); a.sub_r(12, 11)
    a.se_i(15, 1); a.jp("pg_gl")
    a.ld_i(4, 0xFF); a.ld_i(10, 2); a.set_st(10)

    # Left goal (ballX == 0 -> P2 scores)
    a.label("pg_gl")
    a.se_i(2, 0); a.jp("pg_gr")
    a.call("pg_draw_s2")
    a.add_i(7, 1); a.se_i(7, 10); a.jp("pg_s2ok"); a.ld_i(7, 0)
    a.label("pg_s2ok")
    a.call("pg_draw_s2")
    a.ld_i(2, 31); a.ld_i(3, 15); a.ld_i(4, 1)
    a.ld_i(10, 8); a.set_st(10)
    a.jp("pg_bdr")

    # Right goal (ballX == 62 -> P1 scores)
    a.label("pg_gr")
    a.se_i(2, 62); a.jp("pg_bdr")
    a.call("pg_draw_s1")
    a.add_i(6, 1); a.se_i(6, 10); a.jp("pg_s1ok"); a.ld_i(6, 0)
    a.label("pg_s1ok")
    a.call("pg_draw_s1")
    a.ld_i(2, 31); a.ld_i(3, 15); a.ld_i(4, 0xFF)
    a.ld_i(10, 8); a.set_st(10)

    a.label("pg_bdr")
    a.ld_I("spr_ball"); a.drw(2, 3, 2)
    a.jp("pg_loop")

    # Score digit subroutines (using built-in FX29 4x5 hex font!)
    a.label("pg_draw_s1")
    a.ld_i(10, 22); a.ld_i(11, 2); a.ld_f(6); a.drw(10, 11, 5); a.ret()

    a.label("pg_draw_s2")
    a.ld_i(10, 38); a.ld_i(11, 2); a.ld_f(7); a.drw(10, 11, 5); a.ret()

    a.align2()
    a.label("spr_dot");  a.db(0x80, 0x80)
    a.label("spr_pad");  a.db(0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0)
    a.label("spr_ball"); a.db(0xC0, 0xC0)

    rom = a.build()
    print(f"[ROM] C8PONG2P.CH8: {len(rom)} bytes")
    return rom


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    font_all = FONT_4X5 + FONT_8X10
    assert len(font_all) == 180
    lines = [
        "/* Auto-generated CHIP-8 (4x5) + SCHIP (8x10) built-in font table — DO NOT EDIT */",
        "#ifndef C8_FONT_GEN_H",
        "#define C8_FONT_GEN_H",
        "#include <stdint.h>",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#endif",
        "#define C8_FONT_OFFSET 0x0050u",
        f"#define C8_FONT_BYTES  {len(font_all)}u",
        f"static const uint8_t c8_font_rom[{len(font_all)}] PROGMEM = {{",
    ]
    for i in range(0, len(font_all), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in font_all[i:i + 16]) + ",")
    lines.append("};")
    lines.append("#endif")
    with open(OUT_FONT, "w") as f:
        f.write("\n".join(lines) + "\n")
    print(f"[FONT] Wrote {OUT_FONT}: {len(font_all)} bytes")

    for name, data in [
        ("C8BRIX.CH8", build_c8_brix()),
        ("C8INVAD.CH8", build_c8_invaders()),
        ("C8PONG2P.CH8", build_c8_pong2p()),
    ]:
        with open(os.path.join(OUT_DIR, name), "wb") as f:
            f.write(data)


if __name__ == "__main__":
    main()
