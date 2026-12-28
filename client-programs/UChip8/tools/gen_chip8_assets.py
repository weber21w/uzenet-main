#!/usr/bin/env python3
"""
Two-Pass CHIP-8 / Super-CHIP 1.1 / XO-CHIP Assembler & Asset Generator for UChip8:
  1. Standard 4x5 CHIP-8 Hex Font ($0000-$004F) + 8x10 Super-CHIP Font ($0050-$00EF)
  2. Four authentic playable ROMs showcasing all 3 standards:
       - default/INVADERS.CH8 : Classic 1977 CHIP-8 64x32 Space Invaders
       - default/BRIX.CH8     : Classic CHIP-8 64x32 Brick Breakout
       - default/RACER.SC8    : Super-CHIP 1.1 128x64 Hires Highway Racer (00FF, 00CN, DXY0, FX30)
       - default/DUNGEON.XO8  : XO-CHIP 128x64 4-Color Dungeon + 128-Bit Pattern Audio (FN01, F002, FX3A)
  3. Packs Font + all 4 ROMs into chip8_os_gen.h (zero SD card required!)
"""
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "default"
OUT_DIR.mkdir(parents=True, exist_ok=True)


# =========================================================================
# Standard 4x5 CHIP-8 Font (80 B) & 8x10 Super-CHIP Big Font (160 B)
# =========================================================================
FONT_4X5 = bytes([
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
])


def build_font_8x10():
    """Scale 4x5 CHIP-8 hex font cleanly to crisp 8x10 Super-CHIP font (160 B)."""
    out = bytearray()
    for d in range(16):
        for r in range(5):
            b = FONT_4X5[d * 5 + r]
            w = 0
            for c in range(4):
                if b & (0x80 >> c):
                    w |= (0xC0 >> (c * 2))
            out.append(w)
            out.append(w)
    return bytes(out)


# =========================================================================
# Clean Two-Pass CHIP-8 / Super-CHIP / XO-CHIP Assembler
# =========================================================================
class AsmChip8:
    def __init__(self, org=0x0200):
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

    def align2(self):
        if len(self.buf) & 1:
            self.buf.append(0)

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            else:
                self.buf.append(v & 0xFF)

    def op(self, w):
        assert (len(self.buf) & 1) == 0, f"Unaligned opcode at 0x{self.pc:04X}"
        self.buf.extend(((w >> 8) & 0xFF, w & 0xFF))

    def _op_nnn(self, hi4, tgt):
        assert (len(self.buf) & 1) == 0
        if isinstance(tgt, str):
            self.fixups.append((len(self.buf), "nnn", (hi4, tgt)))
            self.buf.extend((hi4 << 4, 0))
        else:
            w = ((hi4 & 0xF) << 12) | (tgt & 0xFFF)
            self.buf.extend(((w >> 8) & 0xFF, w & 0xFF))

    # Core CHIP-8 / SCHIP / XO-CHIP instructions
    def cls(self): self.op(0x00E0)
    def ret(self): self.op(0x00EE)
    def scd(self, n): self.op(0x00C0 | (n & 0xF))
    def scu(self, n): self.op(0x00D0 | (n & 0xF))
    def scr(self): self.op(0x00FB)
    def scl(self): self.op(0x00FC)
    def lowres(self): self.op(0x00FE)
    def hires(self): self.op(0x00FF)

    def jp(self, t): self._op_nnn(0x1, t)
    def call(self, t): self._op_nnn(0x2, t)
    def se_i(self, x, nn): self.op(0x3000 | ((x & 0xF) << 8) | (nn & 0xFF))
    def sne_i(self, x, nn): self.op(0x4000 | ((x & 0xF) << 8) | (nn & 0xFF))
    def se_r(self, x, y): self.op(0x5000 | ((x & 0xF) << 8) | ((y & 0xF) << 4))
    def ld_i(self, x, nn): self.op(0x6000 | ((x & 0xF) << 8) | (nn & 0xFF))
    def add_i(self, x, nn): self.op(0x7000 | ((x & 0xF) << 8) | (nn & 0xFF))
    def ld_r(self, x, y): self.op(0x8000 | ((x & 0xF) << 8) | ((y & 0xF) << 4))
    def or_r(self, x, y): self.op(0x8001 | ((x & 0xF) << 8) | ((y & 0xF) << 4))
    def and_r(self, x, y): self.op(0x8002 | ((x & 0xF) << 8) | ((y & 0xF) << 4))
    def xor_r(self, x, y): self.op(0x8003 | ((x & 0xF) << 8) | ((y & 0xF) << 4))
    def add_r(self, x, y): self.op(0x8004 | ((x & 0xF) << 8) | ((y & 0xF) << 4))
    def sub_r(self, x, y): self.op(0x8005 | ((x & 0xF) << 8) | ((y & 0xF) << 4))
    def shr(self, x): self.op(0x8006 | ((x & 0xF) << 8))
    def shl(self, x): self.op(0x800E | ((x & 0xF) << 8))
    def sne_r(self, x, y): self.op(0x9000 | ((x & 0xF) << 8) | ((y & 0xF) << 4))
    def ld_I(self, t): self._op_nnn(0xA, t)
    def rnd(self, x, nn): self.op(0xC000 | ((x & 0xF) << 8) | (nn & 0xFF))
    def drw(self, x, y, n): self.op(0xD000 | ((x & 0xF) << 8) | ((y & 0xF) << 4) | (n & 0xF))
    def skp(self, x): self.op(0xE09E | ((x & 0xF) << 8))
    def sknp(self, x): self.op(0xE0A1 | ((x & 0xF) << 8))

    def plane(self, m): self.op(0xF001 | ((m & 3) << 8))
    def audio(self): self.op(0xF002)
    def ld_dt(self, x): self.op(0xF007 | ((x & 0xF) << 8))
    def set_dt(self, x): self.op(0xF015 | ((x & 0xF) << 8))
    def set_st(self, x): self.op(0xF018 | ((x & 0xF) << 8))
    def add_I(self, x): self.op(0xF01E | ((x & 0xF) << 8))
    def ld_f(self, x): self.op(0xF029 | ((x & 0xF) << 8))
    def ld_hf(self, x): self.op(0xF030 | ((x & 0xF) << 8))
    def bcd(self, x): self.op(0xF033 | ((x & 0xF) << 8))
    def pitch(self, x): self.op(0xF03A | ((x & 0xF) << 8))
    def save_regs(self, x): self.op(0xF055 | ((x & 0xF) << 8))
    def load_regs(self, x): self.op(0xF065 | ((x & 0xF) << 8))

    def link(self):
        out = bytearray(self.buf)
        for off, kind, tgt in self.fixups:
            hi4, lbl = tgt
            assert lbl in self.labels, f"Undefined label {lbl}"
            addr = self.labels[lbl]
            assert addr <= 0xFFF, f"Label {lbl} @ 0x{addr:04X} > 0xFFF"
            w = ((hi4 & 0xF) << 12) | (addr & 0xFFF)
            out[off] = (w >> 8) & 0xFF
            out[off + 1] = w & 0xFF
        return bytes(out)


def bits8(rows):
    return bytes(int(r.replace('.', '0').replace('#', '1'), 2) for r in rows)


def bits16(rows):
    out = bytearray()
    for r in rows:
        v = int(r.replace('.', '0').replace('#', '1'), 2)
        out.extend(((v >> 8) & 0xFF, v & 0xFF))
    return bytes(out)


def bits16_dual(rows):
    """Encode 16x16 4-color XO-CHIP sprite ('0'/'.'=0, '1'=plane1, '2'=plane2, '3'=both) -> 64 B (p0 then p1)."""
    p0 = bytearray()
    p1 = bytearray()
    for r in rows:
        w0 = w1 = 0
        for x, ch in enumerate(r):
            c = 0 if ch in ('.', '0') else int(ch)
            m = 0x8000 >> x
            if c & 1: w0 |= m
            if c & 2: w1 |= m
        p0.extend(((w0 >> 8) & 0xFF, w0 & 0xFF))
        p1.extend(((w1 >> 8) & 0xFF, w1 & 0xFF))
    return bytes(p0 + p1)


# =========================================================================
# 1. INVADERS.CH8 — Classic 1977 CHIP-8 (64x32) Space Invaders!
#    V0..V2 = scratch, V3 = player X, V4 = player Y (27),
#    V5 = bullet X, V6 = bullet Y, V7 = bullet active,
#    V8 = fleet X, V9 = fleet Y, VA = fleet dir (+1 / -1),
#    VB = tick, VC = score, VD = anim frame
# =========================================================================
def build_invaders():
    a = AsmChip8()
    a.cls()
    a.ld_i(3, 28); a.ld_i(4, 27)   # Player cannon (28, 27)
    a.ld_i(5, 31); a.ld_i(6, 20); a.ld_i(7, 1)  # Active opening laser!
    a.ld_i(8, 8); a.ld_i(9, 7); a.ld_i(0xA, 1)  # Fleet origin & dir
    a.ld_i(0xB, 0); a.ld_i(0xC, 0); a.ld_i(0xD, 0)
    # Initial boot beep!
    a.ld_i(0, 6); a.set_st(0)

    # Draw initial player, fleet, laser, score
    a.call("inv_draw_score")
    a.call("inv_draw_fleet")
    a.ld_I("spr_ship"); a.drw(3, 4, 4)
    a.ld_I("spr_shot"); a.drw(5, 6, 3)

    # ---- Main Loop ----
    a.label("inv_loop")
    a.ld_i(0, 2); a.set_dt(0)
    a.label("inv_wdt")
    a.ld_dt(0); a.sne_i(0, 0); a.jp("inv_step"); a.jp("inv_wdt")

    a.label("inv_step")
    # Erase player, read Left(4)/Right(6), redraw player
    a.ld_I("spr_ship"); a.drw(3, 4, 4)
    a.ld_i(0, 4); a.sknp(0); a.add_i(3, 0xFE)
    a.ld_i(0, 6); a.sknp(0); a.add_i(3, 2)
    # Clamp V3 in [2..55]
    a.ld_i(0, 2); a.ld_r(1, 3); a.sub_r(1, 0); a.sne_i(0xF, 0); a.ld_i(3, 2)
    a.ld_i(0, 55); a.ld_r(1, 0); a.sub_r(1, 3); a.sne_i(0xF, 0); a.ld_i(3, 55)
    a.ld_I("spr_ship"); a.drw(3, 4, 4)

    # Fire button (key 5)
    a.sne_i(7, 0); a.jp("inv_mv_shot")
    a.ld_i(0, 5); a.skp(0); a.jp("inv_fleet_tick")
    a.ld_r(5, 3); a.add_i(5, 3); a.ld_i(6, 24); a.ld_i(7, 1)
    a.ld_I("spr_shot"); a.drw(5, 6, 3)
    a.ld_i(0, 3); a.set_st(0)
    a.jp("inv_fleet_tick")

    # Move laser upward
    a.label("inv_mv_shot")
    a.ld_I("spr_shot"); a.drw(5, 6, 3)  # Erase old laser
    a.add_i(6, 0xFE)                    # Y -= 2
    a.ld_i(0, 6); a.ld_r(1, 6); a.sub_r(1, 0)
    a.sne_i(0xF, 1); a.jp("inv_shot_off")
    a.ld_I("spr_shot"); a.drw(5, 6, 3)
    a.se_i(0xF, 1); a.jp("inv_fleet_tick")
    # HIT AN ALIEN! Erase laser, +5 score, crisp hit beep!
    a.ld_I("spr_shot"); a.drw(5, 6, 3)
    a.call("inv_draw_score")
    a.add_i(0xC, 5)
    a.call("inv_draw_score")
    a.ld_i(0, 5); a.set_st(0)
    a.label("inv_shot_off")
    # Auto-relaunch demo shot if player isn't pressing anything? Keep active for live action!
    a.ld_r(5, 3); a.add_i(5, 3); a.ld_i(6, 24); a.ld_i(7, 1)
    a.ld_I("spr_shot"); a.drw(5, 6, 3)

    # March alien fleet every 6 ticks!
    a.label("inv_fleet_tick")
    a.add_i(0xB, 1)
    a.se_i(0xB, 6); a.jp("inv_loop")
    a.ld_i(0xB, 0)
    # Erase laser briefly so fleet XOR stays clean
    a.se_i(7, 0); a.call("inv_tog_shot")
    a.call("inv_draw_fleet")   # Erase old fleet
    a.add_r(8, 0xA)            # Fleet X += dir
    a.ld_i(0, 1); a.xor_r(0xD, 0)  # Toggle alien wings!
    # Bounce X between 2 and 16
    a.sne_i(8, 16); a.ld_i(0xA, 0xFF)
    a.sne_i(8, 2);  a.ld_i(0xA, 1)
    a.call("inv_draw_fleet")   # Redraw fleet
    a.se_i(7, 0); a.call("inv_tog_shot")
    a.ld_i(0, 2); a.set_st(0)  # Classic march pulse!
    a.jp("inv_loop")

    a.label("inv_tog_shot")
    a.ld_I("spr_shot"); a.drw(5, 6, 3); a.ret()

    # Draw 5x2 formation of marching alien invaders!
    a.label("inv_draw_fleet")
    a.ld_I("spr_inv0")
    a.se_i(0xD, 0); a.ld_I("spr_inv1")
    a.ld_r(1, 9)  # Y = V9
    a.ld_i(2, 2)  # 2 rows
    a.label("idf_r")
    a.ld_r(0, 8)  # X = V8
    a.drw(0, 1, 5); a.add_i(0, 10)
    a.drw(0, 1, 5); a.add_i(0, 10)
    a.drw(0, 1, 5); a.add_i(0, 10)
    a.drw(0, 1, 5); a.add_i(0, 10)
    a.drw(0, 1, 5)
    a.add_i(1, 7)
    a.add_i(2, 0xFF)
    a.se_i(2, 0); a.jp("idf_r")
    a.ret()

    # Draw 2-digit BCD score at top-right (52, 0) using built-in 4x5 CHIP-8 font!
    a.label("inv_draw_score")
    a.ld_I("inv_bcd"); a.bcd(0xC)
    a.ld_I("inv_bcd"); a.load_regs(2)  # V0=hundreds, V1=tens, V2=ones
    a.ld_i(0, 50); a.ld_i(0xE, 0)
    a.ld_f(1); a.drw(0, 0xE, 5)
    a.add_i(0, 5)
    a.ld_f(2); a.drw(0, 0xE, 5)
    a.ret()

    a.label("spr_inv0")
    a.db(bits8(["..#..#..", ".######.", "##.##.##", "########", ".#....#."]))
    a.label("spr_inv1")
    a.db(bits8(["#.#..#.#", ".######.", "##.##.##", "########", "..#..#.."]))
    a.label("spr_ship")
    a.db(bits8(["...#....", "..###...", ".#####..", "#######."]))
    a.label("spr_shot")
    a.db(bits8(["#.......", "#.......", "#......."]))
    a.align2()
    a.label("inv_bcd")
    a.db(0, 0, 0, 0)
    return a.link()


# =========================================================================
# 2. BRIX.CH8 — Classic CHIP-8 (64x32) Brick Breakout!
#    V3 = paddle X, V4 = paddle Y (29), V5 = ball X, V6 = ball Y,
#    V7 = ball DX, V8 = ball DY, V9 = score
# =========================================================================
def build_brix():
    a = AsmChip8()
    a.cls()
    # Draw 3 rows x 10 bricks across top (y=7, 10, 13; x=2..56 step 6)
    a.ld_I("spr_brick")
    a.ld_i(1, 7)
    a.ld_i(2, 3)
    a.label("bx_row")
    a.ld_i(0, 2)
    a.label("bx_col")
    a.drw(0, 1, 2)
    a.add_i(0, 6)
    a.se_i(0, 62); a.jp("bx_col")
    a.add_i(1, 3)
    a.add_i(2, 0xFF)
    a.se_i(2, 0); a.jp("bx_row")

    a.ld_i(3, 28); a.ld_i(4, 29)
    a.ld_i(5, 30); a.ld_i(6, 22)
    a.ld_i(7, 1);  a.ld_i(8, 0xFF)
    a.ld_i(9, 0)
    a.ld_i(0, 5); a.set_st(0)

    a.call("bx_score")
    a.ld_I("spr_pad"); a.drw(3, 4, 2)
    a.ld_I("spr_ball"); a.drw(5, 6, 2)

    a.label("bx_loop")
    a.ld_i(0, 2); a.set_dt(0)
    a.label("bx_wdt")
    a.ld_dt(0); a.sne_i(0, 0); a.jp("bx_step"); a.jp("bx_wdt")

    a.label("bx_step")
    # Move paddle (4=Left, 6=Right)
    a.ld_I("spr_pad"); a.drw(3, 4, 2)
    a.ld_i(0, 4); a.sknp(0); a.add_i(3, 0xFE)
    a.ld_i(0, 6); a.sknp(0); a.add_i(3, 2)
    a.ld_i(0, 1); a.ld_r(1, 3); a.sub_r(1, 0); a.sne_i(0xF, 0); a.ld_i(3, 1)
    a.ld_i(0, 55); a.ld_r(1, 0); a.sub_r(1, 3); a.sne_i(0xF, 0); a.ld_i(3, 55)
    a.ld_I("spr_pad"); a.drw(3, 4, 2)

    # Erase ball, step, wall bounce, draw & check XOR collision!
    a.ld_I("spr_ball"); a.drw(5, 6, 2)
    a.add_r(5, 7); a.add_r(6, 8)
    # Left/right wall bounce (1..61)
    a.sne_i(5, 1);  a.ld_i(7, 1)
    a.sne_i(5, 61); a.ld_i(7, 0xFF)
    # Top wall bounce (y=6)
    a.sne_i(6, 6);  a.ld_i(8, 1)
    # Bottom reset / auto-bounce
    a.sne_i(6, 28); a.ld_i(8, 0xFF)

    a.ld_I("spr_ball"); a.drw(5, 6, 2)
    a.se_i(0xF, 1); a.jp("bx_loop")
    # COLLISION (paddle or brick)! Invert DY, +1 score, beep!
    a.ld_i(0, 0); a.sub_r(0, 8); a.ld_r(8, 0)
    a.call("bx_score"); a.add_i(9, 1); a.call("bx_score")
    a.ld_i(0, 3); a.set_st(0)
    a.jp("bx_loop")

    a.label("bx_score")
    a.ld_I("bx_bcd"); a.bcd(9)
    a.ld_I("bx_bcd"); a.load_regs(2)
    a.ld_i(0, 2); a.ld_i(0xE, 0)
    a.ld_f(1); a.drw(0, 0xE, 5); a.add_i(0, 5)
    a.ld_f(2); a.drw(0, 0xE, 5)
    a.ret()

    a.label("spr_brick"); a.db(bits8(["#####...", "#####..."]))
    a.label("spr_pad");   a.db(bits8(["########", "########"]))
    a.label("spr_ball");  a.db(bits8(["##......", "##......"]))
    a.align2()
    a.label("bx_bcd"); a.db(0, 0, 0, 0)
    return a.link()


# =========================================================================
# 3. RACER.SC8 — Super-CHIP 1.1 (128x64 Hires) Highway Turbo Racer!
#    Showcases: 00FF (128x64), 00CN (scroll down), DXY0 (16x16 cars), FX30 (8x10 font)!
# =========================================================================
def build_racer():
    a = AsmChip8()
    a.hires()
    a.cls()
    # V3=playerX(56), V4=playerY(44), V5=car1X(32), V6=car1Y(10), V7=car2X(76), V8=car2Y(26),
    # V9=road phase, VA=score, VB=tick
    a.ld_i(3, 56); a.ld_i(4, 44)
    a.ld_i(5, 34); a.ld_i(6, 10)
    a.ld_i(7, 76); a.ld_i(8, 22)
    a.ld_i(9, 0); a.ld_i(0xA, 0); a.ld_i(0xB, 0)

    # Pre-fill vertical highway curbs & dashed center line across 64 rows!
    a.ld_i(1, 0)
    a.label("rc_fill")
    a.ld_i(0, 16); a.ld_I("spr_curb"); a.drw(0, 1, 4)
    a.ld_i(0, 104); a.ld_I("spr_curb"); a.drw(0, 1, 4)
    a.ld_i(0, 62); a.ld_I("spr_dash"); a.drw(0, 1, 4)
    a.add_i(1, 8)
    a.se_i(1, 64); a.jp("rc_fill")

    # Draw cars & big Super-CHIP 8x10 score!
    a.call("rc_cars")
    a.call("rc_score")
    a.ld_i(0, 5); a.set_st(0)

    a.label("rc_loop")
    a.ld_i(0, 2); a.set_dt(0)
    a.label("rc_wdt")
    a.ld_dt(0); a.sne_i(0, 0); a.jp("rc_step"); a.jp("rc_wdt")

    a.label("rc_step")
    # Erase cars & score before hardware 00C2 downward highway scroll!
    a.call("rc_cars")
    a.call("rc_score")
    a.scd(2)  # Super-CHIP hardware scroll down 2px!

    # Inject fresh highway curb & center dash at top every 4 frames!
    a.add_i(9, 1)
    a.se_i(9, 4); a.jp("rc_ctrl")
    a.ld_i(9, 0)
    a.ld_i(1, 0)
    a.ld_i(0, 16); a.ld_I("spr_curb"); a.drw(0, 1, 4)
    a.ld_i(0, 104); a.ld_I("spr_curb"); a.drw(0, 1, 4)
    a.ld_i(0, 62); a.ld_I("spr_dash"); a.drw(0, 1, 4)

    # Steer player turbo coupe (4=Left, 6=Right)
    a.label("rc_ctrl")
    a.ld_i(0, 4); a.sknp(0); a.add_i(3, 0xFD)
    a.ld_i(0, 6); a.sknp(0); a.add_i(3, 3)
    a.ld_i(0, 26); a.ld_r(1, 3); a.sub_r(1, 0); a.sne_i(0xF, 0); a.ld_i(3, 26)
    a.ld_i(0, 86); a.ld_r(1, 0); a.sub_r(1, 3); a.sne_i(0xF, 0); a.ld_i(3, 86)

    # Advance oncoming traffic cars!
    a.add_i(6, 2)
    a.ld_i(0, 52); a.ld_r(1, 0); a.sub_r(1, 6); a.sne_i(0xF, 1); a.jp("rc_c1ok")
    a.ld_i(6, 4); a.rnd(5, 0x1F); a.add_i(5, 28); a.add_i(0xA, 1)
    a.ld_i(0, 2); a.set_st(0)
    a.label("rc_c1ok")
    a.add_i(8, 1)
    a.ld_i(0, 52); a.ld_r(1, 0); a.sub_r(1, 8); a.sne_i(0xF, 1); a.jp("rc_c2ok")
    a.ld_i(8, 2); a.rnd(7, 0x1F); a.add_i(7, 62); a.add_i(0xA, 1)
    a.label("rc_c2ok")

    a.call("rc_cars")
    a.call("rc_score")
    a.jp("rc_loop")

    a.label("rc_cars")
    a.ld_I("spr_pcar"); a.drw(3, 4, 0)  # 16x16 Super-CHIP Player Car!
    a.ld_I("spr_ecar"); a.drw(5, 6, 0)  # 16x16 Traffic Car 1!
    a.ld_I("spr_ecar"); a.drw(7, 8, 0)  # 16x16 Traffic Car 2!
    a.ret()

    # Giant Super-CHIP 8x10 score using FX30!
    a.label("rc_score")
    a.ld_I("rc_bcd"); a.bcd(0xA)
    a.ld_I("rc_bcd"); a.load_regs(2)
    a.ld_i(0, 114); a.ld_i(0xE, 4)
    a.ld_hf(1); a.drw(0, 0xE, 10)
    a.add_i(0xE, 12)
    a.ld_hf(2); a.drw(0, 0xE, 10)
    a.ret()

    a.label("spr_curb")
    a.db(bits8(["####....", "####....", "####....", "####...."]))
    a.label("spr_dash")
    a.db(bits8(["##......", "##......", "##......", "##......"]))
    a.label("spr_pcar")
    a.db(bits16([
        "......####......",
        ".....######.....",
        "....########....",
        "..##..####..##..",
        "..##.######.##..",
        "..############..",
        "....########....",
        "....##....##....",
        "....##....##....",
        "....########....",
        "..############..",
        "..##.######.##..",
        "..##.######.##..",
        "....########....",
        ".....##..##.....",
        "................",
    ]))
    a.label("spr_ecar")
    a.db(bits16([
        "................",
        ".....######.....",
        "....########....",
        "..##.######.##..",
        "..############..",
        "..##.##..##.##..",
        "....########....",
        "....########....",
        "....##....##....",
        "..############..",
        "..##.######.##..",
        "..##..####..##..",
        "....########....",
        ".....######.....",
        "......####......",
        "................",
    ]))
    a.align2()
    a.label("rc_bcd"); a.db(0, 0, 0, 0)
    return a.link()


# =========================================================================
# 4. DUNGEON.XO8 — Full 4-Color XO-CHIP (128x64) + 128-Bit Pattern Audio!
#    Showcases: 00FF (128x64), FN01 (2-bitplane 4-color!), DXY0 (16x16 4-color sprites),
#               F002 + FX3A (real XO-CHIP wavetable pattern music & chimes!)
# =========================================================================
def build_dungeon():
    a = AsmChip8()
    a.hires()
    a.plane(3); a.cls()

    # Draw 4-color dungeon chamber walls (Plane 1 = Gold, Plane 2 = Crimson, Plane 3 = Cyan corners!)
    a.plane(1)
    a.ld_i(0, 0); a.ld_i(1, 0)
    a.label("dn_tb")
    a.ld_I("tile_wall"); a.drw(0, 1, 4)
    a.ld_i(2, 60); a.drw(0, 2, 4)
    a.add_i(0, 8); a.se_i(0, 128); a.jp("dn_tb")

    a.ld_i(1, 4)
    a.label("dn_lr")
    a.ld_i(0, 0); a.ld_I("tile_wall"); a.drw(0, 1, 4)
    a.ld_i(0, 120); a.drw(0, 1, 4)
    a.add_i(1, 4); a.se_i(1, 60); a.jp("dn_lr")

    # Cyan decorative pillars inside chamber (Plane 3!)
    a.plane(3)
    a.ld_i(0, 32); a.ld_i(1, 20); a.ld_I("tile_pil"); a.drw(0, 1, 8)
    a.ld_i(0, 88); a.ld_i(1, 20); a.drw(0, 1, 8)
    a.ld_i(0, 32); a.ld_i(1, 40); a.drw(0, 1, 8)
    a.ld_i(0, 88); a.ld_i(1, 40); a.drw(0, 1, 8)

    # Load XO-CHIP 128-bit synth audio pattern (F002) & play opening arpeggio!
    a.ld_I("xo_pat_lead"); a.audio()
    a.ld_i(0, 64); a.pitch(0)
    a.ld_i(0, 10); a.set_st(0)

    # Init entities: V3=heroX(56), V4=heroY(26), V5=s1X(16), V6=s1Y(10),
    #                V7=s2X(96), V8=s2Y(42), V9=gemX(56), VA=gemY(8),
    #                VB=score, VC=music step, VD=music timer
    a.ld_i(3, 56); a.ld_i(4, 26)
    a.ld_i(5, 16); a.ld_i(6, 10)
    a.ld_i(7, 96); a.ld_i(8, 42)
    a.ld_i(9, 56); a.ld_i(0xA, 8)
    a.ld_i(0xB, 0); a.ld_i(0xC, 0); a.ld_i(0xD, 0)

    a.call("dn_draw_all")

    a.label("dn_loop")
    a.ld_i(0, 2); a.set_dt(0)
    a.label("dn_wdt")
    a.ld_dt(0); a.sne_i(0, 0); a.jp("dn_step"); a.jp("dn_wdt")

    a.label("dn_step")
    # Play XO-CHIP melodic pattern notes every 10 frames via FX3A pitch!
    a.add_i(0xD, 1)
    a.se_i(0xD, 10); a.jp("dn_mv")
    a.ld_i(0xD, 0)
    a.ld_I("xo_notes"); a.add_I(0xC); a.load_regs(0)  # V0 = pitch byte
    a.pitch(0)
    a.ld_i(0, 5); a.set_st(0)
    a.add_i(0xC, 1); a.ld_i(0, 7); a.and_r(0xC, 0)

    a.label("dn_mv")
    a.call("dn_draw_all")  # Erase entities cleanly

    # 4-way Hero Knight controls (2=Up, 8=Down, 4=Left, 6=Right)
    a.ld_i(0, 4); a.sknp(0); a.add_i(3, 0xFE)
    a.ld_i(0, 6); a.sknp(0); a.add_i(3, 2)
    a.ld_i(0, 2); a.sknp(0); a.add_i(4, 0xFE)
    a.ld_i(0, 8); a.sknp(0); a.add_i(4, 2)
    # Clamp Hero inside chamber (x: 10..102, y: 6..42)
    a.ld_i(0, 10); a.ld_r(1, 3); a.sub_r(1, 0); a.sne_i(0xF, 0); a.ld_i(3, 10)
    a.ld_i(0, 102); a.ld_r(1, 0); a.sub_r(1, 3); a.sne_i(0xF, 0); a.ld_i(3, 102)
    a.ld_i(0, 6);  a.ld_r(1, 4); a.sub_r(1, 0); a.sne_i(0xF, 0); a.ld_i(4, 6)
    a.ld_i(0, 42); a.ld_r(1, 0); a.sub_r(1, 4); a.sne_i(0xF, 0); a.ld_i(4, 42)

    # Patrol Crimson Slimes!
    a.add_i(5, 1); a.se_i(5, 100); a.jp("dn_s1ok"); a.ld_i(5, 12)
    a.label("dn_s1ok")
    a.add_i(7, 0xFF); a.se_i(7, 12); a.jp("dn_s2ok"); a.ld_i(7, 100)
    a.label("dn_s2ok")

    a.call("dn_draw_all")  # Redraw all 4-color sprites!
    a.jp("dn_loop")

    a.label("dn_draw_all")
    a.plane(3)  # Draw BOTH planes simultaneously -> 4 vivid colors per 16x16 sprite!
    a.ld_I("spr_knight"); a.drw(3, 4, 0)
    a.ld_I("spr_slime");  a.drw(5, 6, 0)
    a.ld_I("spr_slime");  a.drw(7, 8, 0)
    a.ld_I("spr_gem");    a.drw(9, 0xA, 0)
    a.ret()

    # XO-CHIP 128-bit square/pulse lead audio pattern (8 cycles / 128 bits = rich synth tone!)
    a.label("xo_pat_lead")
    a.db(*([0xFF, 0x00] * 8))
    # 8-note adventurous dungeon arpeggio (FX3A pitch values)
    a.label("xo_notes")
    a.db(52, 64, 76, 84, 76, 64, 59, 71)

    a.label("tile_wall")
    a.db(bits8(["########", "#..##..#", "########", ".##..##."]))
    a.label("tile_pil")
    pil_b = bits8([".######.", ".##..##.", ".##..##.", ".######.", ".##..##.", ".##..##.", ".##..##.", "########"])
    a.db(pil_b, pil_b)  # Both plane 0 & plane 1 -> crisp Cyan pillars!

    # 4-Color 16x16 Hero Knight (1=Gold helmet/sword, 2=Crimson plume/cape, 3=Cyan shield/visor!)
    a.label("spr_knight")
    a.db(bits16_dual([
        "......2222......",
        ".....222222.....",
        ".....111111.....",
        "....11111111....",
        "....13333331...3",
        "....11111111...3",
        ".....111111...3.",
        "...333111111.1..",
        "..331312222111..",
        "..3113122221....",
        "..3313111111....",
        "...33311..11....",
        "......11..11....",
        ".....22....22...",
        ".....22....22...",
        "................",
    ]))

    # 4-Color 16x16 Crimson/Cyan Dungeon Slime!
    a.label("spr_slime")
    a.db(bits16_dual([
        "................",
        "................",
        ".....222222.....",
        "...2222222222...",
        "..222233222222..",
        ".22223322222222.",
        ".22222222222222.",
        "2222132222132222",
        "2222112222112222",
        "2222222222222222",
        "2222221111222222",
        ".22222222222222.",
        "..222222222222..",
        "................",
        "................",
        "................",
    ]))

    # 4-Color 16x16 Sparkling Cyan/Gold Treasure Gem!
    a.label("spr_gem")
    a.db(bits16_dual([
        ".......1........",
        "......131.......",
        ".....13331......",
        "....1333331.....",
        "...133111331....",
        "..13313331331...",
        ".1333133313331..",
        "..13313331331...",
        "...133111331....",
        "....1333331.....",
        ".....13331......",
        "......131.......",
        ".......1........",
        "................",
        "................",
        "................",
    ]))
    return a.link()


def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    fonts = FONT_4X5 + build_font_8x10()
    assert len(fonts) == 240
    roms = [
        ("INVADERS.CH8", "c8_rom_invaders", build_invaders()),
        ("BRIX.CH8",     "c8_rom_brix",     build_brix()),
        ("RACER.SC8",    "c8_rom_racer",    build_racer()),
        ("DUNGEON.XO8",  "c8_rom_dungeon",  build_dungeon()),
    ]
    hdr = [
        "/* Auto-generated by tools/gen_chip8_assets.py -- do not edit. */",
        "#pragma once",
        "#include <avr/pgmspace.h>",
        "#include <stdint.h>",
        "",
        f"#define C8_FONTS_LEN {len(fonts)}u",
        fmt_c_array("c8_fonts_rom", fonts),
        "",
    ]
    total = len(fonts)
    for fname, cname, rom in roms:
        p = OUT_DIR / fname
        p.write_bytes(rom)
        total += len(rom)
        print(f"Wrote {p}: {len(rom)} B")
        up = cname.upper()
        hdr.append(f"#define {up}_LEN {len(rom)}u")
        hdr.append(fmt_c_array(cname, rom))
        hdr.append("")

    out_h = ROOT / "chip8_os_gen.h"
    out_h.write_text("\n".join(hdr))
    print(f"Wrote {out_h}: total={total} B PROGMEM across fonts + all 4 ROMs!")


if __name__ == "__main__":
    main()
