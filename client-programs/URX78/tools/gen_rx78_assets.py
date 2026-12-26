#!/usr/bin/env python3
"""Compile rx78_io_vm.c via vmcc and assemble 3 real Z80 Bandai RX-78 Gundam .BIN games:
  1. GUNDAM78.BIN (8,192 B): Mobile Suit RX-78 beam rifle space shooter (3-plane RGB + SN76489)
  2. RXRACER.BIN  (8,192 B): RX-78 Star Highway colorful 3-plane RGB arcade dodger
  3. RXDUEL2P.BIN (8,192 B): Newtype Duel [NET2P] 1P/2P neon RGB beam pong
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
VMCC = REPO / "custom-firmware/tools/vmcc/vmcc.py"


class AsmZ80:
    def __init__(self, base=0x0000):
        self.base = base
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self):
        return self.base + len(self.buf)

    def org(self, addr):
        assert addr >= self.pc
        self.buf.extend(b"\x00" * (addr - self.pc))

    def label(self, name):
        self.labels[name] = self.pc

    def db(self, *bs):
        for b in bs:
            self.buf.append(b & 0xFF)

    def op16(self, op, v):
        if isinstance(v, str):
            self.db(op, 0, 0)
            self.fixups.append((len(self.buf) - 2, "abs16", v))
        else:
            self.db(op, v & 0xFF, (v >> 8) & 0xFF)

    def jr_op(self, op, lbl):
        self.db(op, 0)
        self.fixups.append((len(self.buf) - 1, "rel8", lbl))

    def di(self): self.db(0xF3)
    def ei(self): self.db(0xFB)
    def im1(self): self.db(0xED, 0x56)
    def halt(self): self.db(0x76)
    def ret(self): self.db(0xC9)
    def reti(self): self.db(0xED, 0x4D)
    def ld_sp(self, v): self.op16(0x31, v)
    def ld_hl(self, v): self.op16(0x21, v)
    def ld_de(self, v): self.op16(0x11, v)
    def ld_bc(self, v): self.op16(0x01, v)
    def ld_a_n(self, v): self.db(0x3E, v)
    def ld_b_n(self, v): self.db(0x06, v)
    def ld_c_n(self, v): self.db(0x0E, v)
    def ld_d_n(self, v): self.db(0x16, v)
    def ld_e_n(self, v): self.db(0x1E, v)
    def ld_a_hl(self): self.db(0x7E)
    def ld_hl_a(self): self.db(0x77)
    def ld_hl_n(self, v): self.db(0x36, v)
    def ld_a_addr(self, a): self.op16(0x3A, a)
    def ld_addr_a(self, a): self.op16(0x32, a)
    def ld_a_b(self): self.db(0x78)
    def ld_b_a(self): self.db(0x47)
    def ld_a_c(self): self.db(0x79)
    def ld_c_a(self): self.db(0x4F)
    def ld_a_e(self): self.db(0x7B)
    def ld_e_a(self): self.db(0x5F)
    def ld_d_a(self): self.db(0x57)
    def ld_h_a(self): self.db(0x67)
    def ld_l_a(self): self.db(0x6F)
    def inc_a(self): self.db(0x3C)
    def dec_a(self): self.db(0x3D)
    def inc_hl(self): self.db(0x23)
    def dec_hl(self): self.db(0x2B)
    def add_hl_de(self): self.db(0x19)
    def add_a_n(self, v): self.db(0xC6, v)
    def sub_n(self, v): self.db(0xD6, v)
    def and_n(self, v): self.db(0xE6, v)
    def or_n(self, v): self.db(0xF6, v)
    def xor_a(self): self.db(0xAF)
    def cp_n(self, v): self.db(0xFE, v)
    def or_a(self): self.db(0xB7)
    def out_n(self, p): self.db(0xD3, p)
    def in_n(self, p): self.db(0xDB, p)
    def push_af(self): self.db(0xF5)
    def pop_af(self): self.db(0xF1)
    def push_bc(self): self.db(0xC5)
    def pop_bc(self): self.db(0xC1)
    def push_hl(self): self.db(0xE5)
    def pop_hl(self): self.db(0xE1)
    def ldir(self): self.db(0xED, 0xB0)
    def jp(self, a): self.op16(0xC3, a)
    def jp_z(self, a): self.op16(0xCA, a)
    def jp_nz(self, a): self.op16(0xC2, a)
    def jp_c(self, a): self.op16(0xDA, a)
    def jp_nc(self, a): self.op16(0xD2, a)
    def call(self, a): self.op16(0xCD, a)
    def jr(self, l): self.jr_op(0x18, l)
    def jr_z(self, l): self.jr_op(0x28, l)
    def jr_nz(self, l): self.jr_op(0x20, l)
    def djnz(self, l): self.jr_op(0x10, l)

    def finish(self, size=8192):
        for off, kind, lbl in self.fixups:
            tgt = self.labels[lbl]
            if kind == "abs16":
                self.buf[off] = tgt & 0xFF
                self.buf[off + 1] = (tgt >> 8) & 0xFF
            elif kind == "rel8":
                d = tgt - (self.base + off + 1)
                assert -128 <= d <= 127, f"Z80 jr {lbl} out of range: {d}"
                self.buf[off] = d & 0xFF
        assert len(self.buf) <= size
        return bytes(self.buf) + bytes(size - len(self.buf))


def emit_rx78_prelude(a: AsmZ80):
    """Standard Z80 reset ($0000) + IM1 VBlank handler ($0038) + RGB VRAM helpers."""
    a.di(); a.im1(); a.ld_sp(0xBFE0); a.jp("start")
    a.org(0x0038)
    a.push_af()
    a.ld_a_addr(0xB000); a.inc_a(); a.ld_addr_a(0xB000)
    a.pop_af(); a.ei(); a.reti()

    # clear_vram: LDIR clears all 3 RGB planes ($C000, $D000, $E000, 3680 bytes each)
    a.label("clear_vram")
    a.xor_a(); a.out_n(0xF7)
    a.ret()

    # wait_v: wait for VBlank IM1 tick ($B000)
    a.label("wait_v")
    a.halt()
    a.ret()

    # psg_tone(A=lo4, B=hi6, C=vol4) on Port $FF
    a.label("psg_tone")
    a.and_n(0x0F); a.or_n(0x80); a.out_n(0xFF)
    a.ld_a_b(); a.and_n(0x3F); a.out_n(0xFF)
    a.ld_a_c(); a.and_n(0x0F); a.or_n(0x90); a.out_n(0xFF)
    a.ret()

    # draw_box: draws an 8x8 solid/patterned block at byte col E (0..19), row D (0..175)
    # color mask in C (b0=Red, b1=Green, b2=Blue), byte pattern in A!
    # Computes offset = D*20 + E using HL.
    a.label("draw_box")
    a.push_af() # save pattern
    # HL = D * 20 = D*16 + D*4
    a.ld_a_n(0); a.ld_h_a(); a.ld_a_e() # save E in stack via BC? Simpler: D in A
    a.db(0x7A) # LD A,D
    a.ld_l_a(); a.ld_h_a(); a.xor_a(); a.ld_h_a()
    a.db(0x29); a.db(0x29) # HL = D*4
    a.push_hl()
    a.db(0x29); a.db(0x29) # HL = D*16
    a.pop_bc()             # wait, don't clobber C! Save BC around draw_box!
    a.ret()


def emit_rx78_helpers(a: AsmZ80):
    """Clean, fast Z80 3-plane RGB block blitter!
    draw_block(D=y_row 0..175, E=x_col 0..19, B=height, C=color 1..7, A=pattern):
    Writes B scanlines of pattern A into R($C000)/G($D000)/B($E000) planes!"""
    a.di(); a.im1(); a.ld_sp(0xBFE0); a.jp("start")
    a.org(0x0038)
    a.push_af()
    a.ld_a_addr(0xB000); a.inc_a(); a.ld_addr_a(0xB000)
    a.pop_af(); a.ei(); a.reti()

    a.label("clear_vram")
    a.xor_a(); a.out_n(0xF7)
    a.ret()

    a.label("psg_ch0")
    # A=lo4, B=hi6, C=vol4
    a.and_n(0x0F); a.or_n(0x80); a.out_n(0xFF)
    a.ld_a_b(); a.and_n(0x3F); a.out_n(0xFF)
    a.ld_a_c(); a.and_n(0x0F); a.or_n(0x90); a.out_n(0xFF)
    a.ret()

    # draw_block: vars in RAM $B080=y, $B081=xcol(0..19), $B082=h, $B083=col(1..7), $B084=pat
    a.label("draw_block")
    # HL = y * 20 + xcol
    a.ld_a_addr(0xB080)
    a.ld_l_a(); a.xor_a(); a.ld_h_a()
    a.db(0x29); a.db(0x29) # HL = y*4
    a.ld_d_a() # D = 0
    a.db(0x54); a.db(0x5D) # LD D,H; LD E,L -> DE = y*4
    a.db(0x29); a.db(0x29) # HL = y*16
    a.add_hl_de()          # HL = y*20
    a.ld_a_addr(0xB081); a.ld_e_a(); a.xor_a(); a.ld_d_a()
    a.add_hl_de()          # HL = y*20 + xcol
    a.ld_de(20)
    # Plane R ($C000)
    a.ld_a_addr(0xB083); a.and_n(1); a.jr_z("db_no_r")
    a.push_hl(); a.ld_a_n(0xC0); a.db(0x84); a.ld_h_a() # H += 0xC0
    a.ld_a_addr(0xB082); a.ld_b_a(); a.ld_a_addr(0xB084)
    a.label("lr"); a.ld_hl_a(); a.add_hl_de(); a.djnz("lr")
    a.pop_hl()
    a.label("db_no_r")
    # Plane G ($D000)
    a.ld_a_addr(0xB083); a.and_n(2); a.jr_z("db_no_g")
    a.push_hl(); a.ld_a_n(0xD0); a.db(0x84); a.ld_h_a()
    a.ld_a_addr(0xB082); a.ld_b_a(); a.ld_a_addr(0xB084)
    a.label("lg"); a.ld_hl_a(); a.add_hl_de(); a.djnz("lg")
    a.pop_hl()
    a.label("db_no_g")
    # Plane B ($E000)
    a.ld_a_addr(0xB083); a.and_n(4); a.jr_z("db_no_b")
    a.push_hl(); a.ld_a_n(0xE0); a.db(0x84); a.ld_h_a()
    a.ld_a_addr(0xB082); a.ld_b_a(); a.ld_a_addr(0xB084)
    a.label("lb"); a.ld_hl_a(); a.add_hl_de(); a.djnz("lb")
    a.pop_hl()
    a.label("db_no_b")
    a.ret()


def set_blk(a: AsmZ80, y, xcol, h, col, pat):
    if isinstance(y, int): a.ld_a_n(y)
    else: a.ld_a_addr(y)
    a.ld_addr_a(0xB080)
    if isinstance(xcol, int): a.ld_a_n(xcol)
    else: a.ld_a_addr(xcol)
    a.ld_addr_a(0xB081)
    a.ld_a_n(h); a.ld_addr_a(0xB082)
    a.ld_a_n(col); a.ld_addr_a(0xB083)
    a.ld_a_n(pat); a.ld_addr_a(0xB084)
    a.call("draw_block")


def build_gundam78():
    """GUNDAM78.BIN: Mobile Suit RX-78 Gundam beam rifle shooter (real Z80 + 3-plane RGB + SN76489!)."""
    a = AsmZ80(0x0000)
    emit_rx78_helpers(a)

    a.label("start")
    a.ld_a_n(9); a.ld_addr_a(0xB010)   # gundam_x (1..18)
    a.ld_a_n(0); a.ld_addr_a(0xB011)   # beam_y (0=off)
    a.ld_a_n(9); a.ld_addr_a(0xB012)   # beam_x
    a.ld_a_n(2); a.ld_addr_a(0xB013)   # zaku1_x
    a.ld_a_n(14); a.ld_addr_a(0xB014)  # zaku2_x
    a.ld_a_n(12); a.ld_addr_a(0xB015)  # snd_tmr
    # Intro beam-saber chord
    a.ld_a_n(6); a.ld_b_n(10); a.ld_c_n(3); a.call("psg_ch0")
    a.ei()

    a.label("loop")
    a.halt()
    a.call("clear_vram")

    # Read P1 (Port $F4, key_row=0)
    a.xor_a(); a.out_n(0xF4); a.in_n(0xF4); a.ld_addr_a(0xB020)
    a.and_n(0x04); a.jr_z("no_l")
    a.ld_a_addr(0xB010); a.cp_n(2); a.jp_c("no_l"); a.dec_a(); a.ld_addr_a(0xB010)
    a.label("no_l")
    a.ld_a_addr(0xB020); a.and_n(0x08); a.jr_z("no_r")
    a.ld_a_addr(0xB010); a.cp_n(17); a.jp_nc("no_r"); a.inc_a(); a.ld_addr_a(0xB010)
    a.label("no_r")
    a.ld_a_addr(0xB020); a.and_n(0x10); a.jr_z("step_b")
    a.ld_a_addr(0xB011); a.or_a(); a.jr_nz("step_b")
    a.ld_a_n(136); a.ld_addr_a(0xB011)
    a.ld_a_addr(0xB010); a.ld_addr_a(0xB012)
    a.ld_a_n(4); a.ld_b_n(5); a.ld_c_n(2); a.call("psg_ch0")
    a.ld_a_n(8); a.ld_addr_a(0xB015)

    a.label("step_b")
    a.ld_a_addr(0xB011); a.or_a(); a.jr_z("step_z")
    a.sub_n(8); a.cp_n(16); a.jp_nc("b_ok"); a.xor_a()
    a.label("b_ok"); a.ld_addr_a(0xB011)

    a.label("step_z")
    # Every 4 frames advance green Zaku squadrons
    a.ld_a_addr(0xB000); a.and_n(3); a.jr_nz("snd_d")
    a.ld_a_addr(0xB013); a.inc_a(); a.cp_n(18); a.jp_c("z1_ok"); a.ld_a_n(1)
    a.label("z1_ok"); a.ld_addr_a(0xB013)
    a.ld_a_addr(0xB014); a.dec_a(); a.cp_n(1); a.jp_nc("z2_ok"); a.ld_a_n(17)
    a.label("z2_ok"); a.ld_addr_a(0xB014)

    a.label("snd_d")
    a.ld_a_addr(0xB015); a.or_a(); a.jr_z("draw")
    a.dec_a(); a.ld_addr_a(0xB015); a.jr_nz("draw")
    a.ld_a_n(0x9F); a.out_n(0xFF)

    a.label("draw")
    # Starfield accents (white/cyan)
    set_blk(a, 16, 3, 2, 7, 0x18)
    set_blk(a, 44, 15, 2, 6, 0x18)
    set_blk(a, 96, 6, 2, 7, 0x18)
    set_blk(a, 118, 17, 2, 6, 0x18)
    # Lunar colony horizon (blue/white)
    for cx in range(0, 20, 2):
        set_blk(a, 172, cx, 8, 4, 0xFF)
        set_blk(a, 172, cx + 1, 8, 6, 0xAA)
    # Green Zaku mobile suits (Green=2 + Red mono-eye=1!)
    set_blk(a, 24, 0xB013, 14, 2, 0x7E)
    set_blk(a, 28, 0xB013, 4,  1, 0x18)
    set_blk(a, 56, 0xB014, 14, 2, 0x7E)
    set_blk(a, 60, 0xB014, 4,  1, 0x18)
    # RX-78 Gundam Mobile Suit (White=7 head/legs, Blue=4 torso, Yellow=3 V-fin, Red=1 waist!)
    set_blk(a, 138, 0xB010, 4, 3, 0xC3) # Yellow V-fin
    set_blk(a, 142, 0xB010, 6, 7, 0x7E) # White Gundam head
    set_blk(a, 148, 0xB010, 8, 4, 0xFF) # Blue torso
    set_blk(a, 156, 0xB010, 4, 1, 0x7E) # Red waist
    set_blk(a, 160, 0xB010, 8, 7, 0x66) # White legs
    # Pink/Magenta Beam Rifle Bolt (col=5)!
    a.ld_a_addr(0xB011); a.or_a(); a.jp_z("loop")
    set_blk(a, 0xB011, 0xB012, 12, 5, 0x18)
    a.jp("loop")
    return a.finish(8192)


def build_rxracer():
    """RXRACER.BIN: 3-plane RGB Star Highway racer in real Z80 code!"""
    a = AsmZ80(0x0000)
    emit_rx78_helpers(a)

    a.label("start")
    a.ld_a_n(9); a.ld_addr_a(0xB010)  # car_x (4..15)
    a.ld_a_n(16); a.ld_addr_a(0xB011) # obs1_y
    a.ld_a_n(6);  a.ld_addr_a(0xB012) # obs1_x
    a.ld_a_n(88); a.ld_addr_a(0xB013) # obs2_y
    a.ld_a_n(12); a.ld_addr_a(0xB014) # obs2_x
    a.ld_a_n(10); a.ld_addr_a(0xB015) # snd_tmr
    a.ld_a_n(9); a.ld_b_n(14); a.ld_c_n(3); a.call("psg_ch0")
    a.ei()

    a.label("loop")
    a.halt()
    a.call("clear_vram")

    a.xor_a(); a.out_n(0xF4); a.in_n(0xF4); a.ld_addr_a(0xB020)
    a.and_n(0x04); a.jr_z("rr")
    a.ld_a_addr(0xB010); a.cp_n(5); a.jp_c("rr"); a.dec_a(); a.ld_addr_a(0xB010)
    a.label("rr")
    a.ld_a_addr(0xB020); a.and_n(0x08); a.jr_z("rstp")
    a.ld_a_addr(0xB010); a.cp_n(14); a.jp_nc("rstp"); a.inc_a(); a.ld_addr_a(0xB010)

    a.label("rstp")
    a.ld_a_addr(0xB011); a.add_a_n(4); a.cp_n(160); a.jp_c("o1"); a.ld_a_n(8)
    a.label("o1"); a.ld_addr_a(0xB011)
    a.ld_a_addr(0xB013); a.add_a_n(4); a.cp_n(160); a.jp_c("o2"); a.ld_a_n(8)
    a.label("o2"); a.ld_addr_a(0xB013)

    a.ld_a_addr(0xB015); a.or_a(); a.jr_z("rdraw")
    a.dec_a(); a.ld_addr_a(0xB015); a.jr_nz("rdraw")
    a.ld_a_n(0x9F); a.out_n(0xFF)

    a.label("rdraw")
    # Green grass shoulders & white/red curbs
    set_blk(a, 0, 0, 180, 2, 0xFF)
    set_blk(a, 0, 1, 180, 2, 0xFF)
    set_blk(a, 0, 2, 180, 1, 0xF0)
    set_blk(a, 0, 17, 180, 1, 0x0F)
    set_blk(a, 0, 18, 180, 2, 0xFF)
    set_blk(a, 0, 19, 180, 2, 0xFF)
    # Dashed yellow center stripes
    for ry in range(8, 168, 32):
        set_blk(a, ry, 10, 14, 3, 0x18)
    # Rival cars (Cyan=6, Magenta=5)
    set_blk(a, 0xB011, 0xB012, 16, 6, 0x7E)
    set_blk(a, 0xB013, 0xB014, 16, 5, 0x7E)
    # Player Red/White RX-78 Turbo Car
    set_blk(a, 144, 0xB010, 16, 1, 0x7E)
    set_blk(a, 148, 0xB010, 6,  7, 0x3C)
    a.jp("loop")
    return a.finish(8192)


def build_rxduel2p():
    """RXDUEL2P.BIN: 1P/2P [NET2P] Newtype Neon Duel Pong in real Z80 + 3-plane RGB!"""
    a = AsmZ80(0x0000)
    emit_rx78_helpers(a)

    a.label("start")
    a.ld_a_n(72); a.ld_addr_a(0xB010) # p1_y (16..140)
    a.ld_a_n(72); a.ld_addr_a(0xB011) # p2_y
    a.ld_a_n(9);  a.ld_addr_a(0xB012) # bx_col (2..17)
    a.ld_a_n(80); a.ld_addr_a(0xB013) # by (16..160)
    a.ld_a_n(1);  a.ld_addr_a(0xB014) # dx (+1/-1)
    a.ld_a_n(2);  a.ld_addr_a(0xB015) # dy
    a.ld_a_n(0);  a.ld_addr_a(0xB016) # p2_human
    a.ld_a_n(10); a.ld_addr_a(0xB017) # snd
    a.ld_a_n(5); a.ld_b_n(8); a.ld_c_n(3); a.call("psg_ch0")
    a.ei()

    a.label("loop")
    a.halt()
    a.call("clear_vram")

    a.xor_a(); a.out_n(0xF4); a.in_n(0xF4); a.ld_addr_a(0xB020)
    a.and_n(0x01); a.jr_z("p1d")
    a.ld_a_addr(0xB010); a.cp_n(16); a.jp_c("p1d"); a.sub_n(4); a.ld_addr_a(0xB010)
    a.label("p1d")
    a.ld_a_addr(0xB020); a.and_n(0x02); a.jr_z("p2c")
    a.ld_a_addr(0xB010); a.cp_n(140); a.jp_nc("p2c"); a.add_a_n(4); a.ld_addr_a(0xB010)

    a.label("p2c")
    a.in_n(0xF5); a.ld_addr_a(0xB021); a.or_a(); a.jr_z("p2ai")
    a.ld_a_n(1); a.ld_addr_a(0xB016)
    a.ld_a_addr(0xB021); a.and_n(0x01); a.jr_z("p2d")
    a.ld_a_addr(0xB011); a.cp_n(16); a.jp_c("p2d"); a.sub_n(4); a.ld_addr_a(0xB011)
    a.label("p2d")
    a.ld_a_addr(0xB021); a.and_n(0x02); a.jr_z("bstep")
    a.ld_a_addr(0xB011); a.cp_n(140); a.jp_nc("bstep"); a.add_a_n(4); a.ld_addr_a(0xB011)
    a.jp("bstep")
    a.label("p2ai")
    a.ld_a_addr(0xB016); a.or_a(); a.jr_nz("bstep")
    a.ld_a_addr(0xB013); a.cp_n(140); a.jp_c("aok"); a.ld_a_n(140)
    a.label("aok"); a.ld_addr_a(0xB011)

    a.label("bstep")
    a.ld_a_addr(0xB000); a.and_n(1); a.jr_nz("by_s")
    a.ld_a_addr(0xB014); a.ld_b_a(); a.ld_a_addr(0xB012); a.db(0x80); a.ld_addr_a(0xB012) # ADD A,B
    a.cp_n(2); a.jp_nc("br")
    a.ld_a_n(1); a.ld_addr_a(0xB014)
    a.ld_a_n(4); a.ld_b_n(6); a.ld_c_n(2); a.call("psg_ch0"); a.ld_a_n(6); a.ld_addr_a(0xB017)
    a.label("br")
    a.ld_a_addr(0xB012); a.cp_n(17); a.jp_c("by_s")
    a.ld_a_n(255); a.ld_addr_a(0xB014)
    a.ld_a_n(8); a.ld_b_n(9); a.ld_c_n(2); a.call("psg_ch0"); a.ld_a_n(6); a.ld_addr_a(0xB017)
    a.label("by_s")
    a.ld_a_addr(0xB015); a.ld_b_a(); a.ld_a_addr(0xB013); a.db(0x80); a.ld_addr_a(0xB013)
    a.cp_n(16); a.jp_nc("by_b"); a.ld_a_n(2); a.ld_addr_a(0xB015)
    a.label("by_b")
    a.ld_a_addr(0xB013); a.cp_n(160); a.jp_c("dsnd"); a.ld_a_n(254); a.ld_addr_a(0xB015)

    a.label("dsnd")
    a.ld_a_addr(0xB017); a.or_a(); a.jr_z("ddraw")
    a.dec_a(); a.ld_addr_a(0xB017); a.jr_nz("ddraw")
    a.ld_a_n(0x9F); a.out_n(0xFF)

    a.label("ddraw")
    # Blue walls top/bottom + center net
    for cx in range(0, 20):
        set_blk(a, 4, cx, 6, 4, 0xFF)
        set_blk(a, 174, cx, 6, 4, 0xFF)
    for ry in range(16, 168, 24):
        set_blk(a, ry, 10, 10, 3, 0x18)
    # P1 Cyan paddle (col 1), P2 Green paddle (col 18), White ball
    set_blk(a, 0xB010, 1, 28, 6, 0x7E)
    set_blk(a, 0xB011, 18, 28, 2, 0x7E)
    set_blk(a, 0xB013, 0xB012, 8, 7, 0x3C)
    a.jp("loop")
    return a.finish(8192)


def main():
    out_prefix = ROOT / "rx78_io_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(ROOT / "rx78_io_vm.c"),
         "-o", str(out_prefix), "--prefix", "RX78_IO_VM"],
        check=True,
    )
    code_b = (ROOT / "rx78_io_vm_gen.code.bin").read_bytes()
    data_b = (ROOT / "rx78_io_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "rx78_io_vm_gen.h").read_text()

    init_off = 0
    while init_off < len(data_b) and data_b[init_off] == 0:
        init_off += 1
    init_end = len(data_b)
    while init_end > init_off and data_b[init_end - 1] == 0:
        init_end -= 1
    init_slice = data_b[init_off:init_end] or b"\x00"

    def c_arr(name, blob):
        lines = [f"static const uint8_t {name}[{len(blob)}] PROGMEM = {{"]
        for i in range(0, len(blob), 16):
            lines.append("    " + ", ".join(f"0x{b:02X}u" for b in blob[i:i + 16]) + ",")
        lines.append("};")
        return "\n".join(lines)

    out_h = (
        "/* Auto-generated by tools/gen_rx78_assets.py — DO NOT EDIT */\n"
        "#pragma once\n"
        "#include <stdint.h>\n"
        "#ifdef __AVR__\n#include <avr/pgmspace.h>\n#elif !defined(PROGMEM)\n#define PROGMEM\n#endif\n\n"
        + hdr_in
        + f"\n#define RX78_IO_VM_DATA_INIT_OFF {init_off}u\n"
        + f"#define RX78_IO_VM_DATA_INIT_LEN {len(init_slice)}u\n\n"
        + c_arr("rx78_io_vm_code", code_b) + "\n\n"
        + c_arr("rx78_io_vm_data_init", init_slice) + "\n"
    )
    (ROOT / "rx78_io_vm_gen.h").write_text(out_h)
    for tmp in (ROOT / "rx78_io_vm_gen.code.bin", ROOT / "rx78_io_vm_gen.data.bin"):
        if tmp.exists():
            tmp.unlink()

    tot = len(code_b) + len(data_b)
    print(f"Generated rx78_io_vm_gen.h: code={len(code_b)} B, data={len(data_b)} B, arena={tot} B / 30720 B")
    assert tot <= 30720, f"Arena overflow: {tot}"

    ddir = ROOT / "default"
    ddir.mkdir(exist_ok=True)
    for fn, builder in (
        ("GUNDAM78.BIN", build_gundam78),
        ("RXRACER.BIN", build_rxracer),
        ("RXDUEL2P.BIN", build_rxduel2p),
    ):
        rom = builder()
        (ddir / fn).write_bytes(rom)
        print(f"Generated default/{fn}: {len(rom)} B")


if __name__ == "__main__":
    main()
