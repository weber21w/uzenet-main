#!/usr/bin/env python3
"""Compile advvis_vm.c via vmcc and assemble 3 real Intel 8048 (MCS-48) Adventure Vision .BIN games!
  1. ADVDEFND.BIN (4,096 B): Crimson-LED scrolling shooter (Red Horizon Defender)
  2. ADVCOBRA.BIN (4,096 B): Crimson-LED cavern flyer (Crimson Cobra)
  3. ADVDUEL.BIN  (4,096 B): Crimson-LED 1P/2P [NET2P] Mirror Duel Pong
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
VMCC = REPO / "custom-firmware/tools/vmcc/vmcc.py"


class Asm8048:
    """Compact two-pass Intel 8048 (MCS-48) assembler generating real 4,096 B .BIN carts at $400."""
    def __init__(self, base=0x400):
        self.base = base
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (offset, kind, target_label)

    @property
    def pc(self):
        return self.base + len(self.buf)

    def label(self, name):
        self.labels[name] = self.pc

    def emit(self, *bs):
        for b in bs:
            self.buf.append(b & 0xFF)

    def align_page(self):
        while (self.pc & 0xFF) != 0:
            self.emit(0x00)

    def jmp(self, lbl):
        off = len(self.buf)
        self.emit(0x04, 0x00)
        self.fixups.append((off, "jmp11", lbl))

    def call(self, lbl):
        off = len(self.buf)
        self.emit(0x14, 0x00)
        self.fixups.append((off, "call11", lbl))

    def _br8(self, op, lbl):
        off = len(self.buf)
        self.emit(op, 0x00)
        self.fixups.append((off, "br8", lbl))

    def jz(self, lbl):   self._br8(0xC6, lbl)
    def jnz(self, lbl):  self._br8(0x96, lbl)
    def jc(self, lbl):   self._br8(0xF6, lbl)
    def jnc(self, lbl):  self._br8(0xE6, lbl)
    def jnt0(self, lbl): self._br8(0x26, lbl)
    def jb(self, bit, lbl): self._br8(0x12 | ((bit & 7) << 5), lbl)
    def djnz(self, r, lbl): self._br8(0xE8 | (r & 7), lbl)

    def mov_a_imm(self, v):  self.emit(0x23, v)
    def mov_r_imm(self, r, v): self.emit(0xB8 | (r & 7), v)
    def mov_r_a(self, r):    self.emit(0xA8 | (r & 7))
    def mov_a_r(self, r):    self.emit(0xF8 | (r & 7))
    def mov_ir_a(self, i):   self.emit(0xA0 | (i & 1))
    def mov_a_ir(self, i):   self.emit(0xF0 | (i & 1))
    def movx_a_ir(self, i):  self.emit(0x80 | (i & 1))
    def movx_ir_a(self, i):  self.emit(0x90 | (i & 1))
    def inc_r(self, r):      self.emit(0x18 | (r & 7))
    def dec_r(self, r):      self.emit(0xC8 | (r & 7))
    def inc_a(self):         self.emit(0x17)
    def dec_a(self):         self.emit(0x07)
    def clr_a(self):         self.emit(0x27)
    def cpl_a(self):         self.emit(0x37)
    def clr_c(self):         self.emit(0x97)
    def add_imm(self, v):    self.emit(0x03, v)
    def add_r(self, r):      self.emit(0x68 | (r & 7))
    def anl_imm(self, v):    self.emit(0x53, v)
    def orl_imm(self, v):    self.emit(0x43, v)
    def orl_r(self, r):      self.emit(0x48 | (r & 7))
    def xrl_imm(self, v):    self.emit(0xD3, v)
    def rl_a(self):          self.emit(0xE7)
    def rr_a(self):          self.emit(0x77)
    def in_p1(self):         self.emit(0x09)
    def in_p2(self):         self.emit(0x0A)
    def outl_p1(self):       self.emit(0x39)
    def outl_p2(self):       self.emit(0x3A)
    def sel_rb0(self):       self.emit(0xC5)
    def sel_rb1(self):       self.emit(0xD5)
    def ret(self):           self.emit(0x83)

    def finish(self, size=4096):
        for off, kind, lbl in self.fixups:
            tgt = self.labels[lbl]
            if kind in ("jmp11", "call11"):
                hi3 = ((tgt >> 8) & 7) << 5
                self.buf[off] = (0x04 if kind == "jmp11" else 0x14) | hi3
                self.buf[off + 1] = tgt & 0xFF
            elif kind == "br8":
                src_page = (self.base + off + 2) & 0x0F00
                tgt_page = tgt & 0x0F00
                assert src_page == tgt_page, f"8048 branch page mismatch for {lbl}: {hex(src_page)} vs {hex(tgt_page)}"
                self.buf[off + 1] = tgt & 0xFF
        assert len(self.buf) <= size, f"8048 ROM too large: {len(self.buf)}"
        return bytes(self.buf) + bytes(size - len(self.buf))


def emit_common_subroutines(a: Asm8048):
    """Reusable real 8048 subroutines:
       - sound(A=code): triggers COP411L sound via P1 + P2 0xE0 strobe
       - clear_led: clears xram 0..749 (150x40 LEDs)
       - write_col(R2=col 0..149, R3=b0, R4=b1, R5=b2, R6=b3, R7=b4): writes 5-byte column to xram!
         Wait: faster! Keep xram column write helper: set_bank_ptr(R2=col 0..149 -> P2=hi, R0=lo)
    """
    a.label("sound")
    a.outl_p1()
    a.mov_a_imm(0x00)
    a.outl_p2()
    a.mov_a_imm(0xE0)
    a.outl_p2()
    a.mov_a_imm(0x00)
    a.outl_p2()
    a.ret()

    # clear_xram: pulse P2 mirror reset (0x60 -> 0x68 -> 0x00) to blank LED matrix cleanly in 6 cycles!
    a.label("clear_xram")
    a.mov_a_imm(0x60)
    a.outl_p2()
    a.mov_a_imm(0x68)
    a.outl_p2()
    a.mov_a_imm(0x00)
    a.outl_p2()
    a.ret()

    # draw_vbar: draws solid byte R3 into 10 consecutive columns starting at (bank=R4, off=R0) step +5
    # Uses R0=off, R4=bank (0..2), R3=pattern, R5=count (columns)
    a.label("draw_strip")
    a.mov_a_r(4)
    a.outl_p2()
    a.label("ds_lp")
    a.mov_a_r(3)
    a.movx_ir_a(0)
    a.mov_a_r(0)
    a.clr_c()
    a.add_imm(5)
    a.mov_r_a(0)
    a.jnc("ds_nc")
    a.inc_r(4)
    a.mov_a_r(4)
    a.outl_p2()
    a.label("ds_nc")
    a.djnz(5, "ds_lp")
    a.ret()

    # col_to_ptr: converts column X (in A, 0..149) + band B (in R1, 0..4) -> bank in R4, lo in R0
    # X * 5 = (X << 2) + X; fits in 10 bits (0..749).
    a.label("col_to_ptr")
    a.mov_r_a(2)      # R2 = X
    a.mov_r_imm(4, 0) # R4 = hi
    a.mov_r_imm(0, 0) # R0 = lo
    a.mov_r_imm(5, 5)
    a.label("c2p_lp")
    a.mov_a_r(0)
    a.clr_c()
    a.add_r(2)
    a.mov_r_a(0)
    a.jnc("c2p_nc")
    a.inc_r(4)
    a.label("c2p_nc")
    a.djnz(5, "c2p_lp")
    a.mov_a_r(0)
    a.clr_c()
    a.add_r(1)
    a.mov_r_a(0)
    a.jnc("c2p_done")
    a.inc_r(4)
    a.label("c2p_done")
    a.ret()


def build_advdefnd():
    """ADVDEFND.BIN: Red Horizon Defender — real 8048 crimson-LED side-scrolling shooter!
    IRAM vars (32..47):
      32: ship_band (0..3)
      33: ship_y_mask (bitmask in band)
      34: laser_x (0=off, else 18..145)
      35: laser_band (0..3)
      36: enemy_x (20..140)
      37: enemy_band (0..3)
      38: scroll (0..255)
      39: score (0..99)
    """
    a = Asm8048(0x400)
    a.jmp("start")
    emit_common_subroutines(a)

    a.align_page()
    a.label("start")
    a.mov_r_imm(0, 32)
    a.mov_a_imm(1); a.mov_ir_a(0); a.inc_r(0)   # 32: ship_band = 1
    a.mov_a_imm(0x18); a.mov_ir_a(0); a.inc_r(0)# 33: ship_mask
    a.mov_a_imm(0); a.mov_ir_a(0); a.inc_r(0)   # 34: laser_x = 0
    a.mov_a_imm(1); a.mov_ir_a(0); a.inc_r(0)   # 35: laser_band = 1
    a.mov_a_imm(120); a.mov_ir_a(0); a.inc_r(0) # 36: enemy_x = 120
    a.mov_a_imm(1); a.mov_ir_a(0); a.inc_r(0)   # 37: enemy_band = 1
    a.mov_a_imm(0); a.mov_ir_a(0); a.inc_r(0)   # 38: scroll
    a.mov_a_imm(0); a.mov_ir_a(0)               # 39: score
    a.mov_a_imm(48); a.call("sound")

    a.align_page()
    a.label("frame")
    a.call("clear_xram")

    # Read P1 (inverted active-low -> invert so active-high)
    a.in_p1()
    a.cpl_a()
    a.mov_r_a(7) # R7 = pad

    # Up (b0): dec ship_band (min 0)
    a.mov_a_r(7)
    a.jb(0, "move_up")
    a.jmp("chk_dn")
    a.label("move_up")
    a.mov_r_imm(0, 32); a.mov_a_ir(0)
    a.jz("chk_dn")
    a.dec_a(); a.mov_ir_a(0)

    a.label("chk_dn")
    a.mov_a_r(7)
    a.jb(1, "move_dn")
    a.jmp("chk_fire")
    a.label("move_dn")
    a.mov_r_imm(0, 32); a.mov_a_ir(0)
    a.xrl_imm(3); a.jz("chk_fire")
    a.mov_a_ir(0); a.inc_a(); a.mov_ir_a(0)

    a.label("chk_fire")
    a.mov_a_r(7)
    a.jb(4, "try_fire")
    a.jmp("step_laser")
    a.label("try_fire")
    a.mov_r_imm(0, 34); a.mov_a_ir(0)
    a.jnz("step_laser")
    a.mov_a_imm(22); a.mov_ir_a(0) # laser_x = 22
    a.mov_r_imm(0, 32); a.mov_a_ir(0)
    a.mov_r_imm(0, 35); a.mov_ir_a(0)
    a.mov_a_imm(75); a.call("sound")

    a.label("step_laser")
    a.mov_r_imm(0, 34); a.mov_a_ir(0)
    a.jz("step_enemy")
    a.clr_c(); a.add_imm(8); a.mov_ir_a(0)
    a.clr_c(); a.add_imm(116) # carry if >= 140
    a.jnc("chk_hit")
    a.clr_a(); a.mov_ir_a(0)
    a.jmp("step_enemy")

    a.label("chk_hit")
    # Compare laser_band (35) == enemy_band (37) and laser_x >= enemy_x - 8
    a.mov_r_imm(0, 35); a.mov_a_ir(0); a.mov_r_a(6)
    a.mov_r_imm(0, 37); a.mov_a_ir(0); a.xrl_imm(0)
    a.mov_r_a(5); a.mov_a_r(6); a.cpl_a(); a.inc_a(); a.add_r(5)
    a.jnz("step_enemy")
    a.mov_r_imm(0, 36); a.mov_a_ir(0); a.mov_r_a(5) # enemy_x
    a.mov_r_imm(0, 34); a.mov_a_ir(0); a.cpl_a(); a.inc_a(); a.add_r(5)
    a.clr_c(); a.add_imm(240) # hit if |ex - lx| small
    a.jc("step_enemy")
    # HIT!
    a.mov_r_imm(0, 34); a.clr_a(); a.mov_ir_a(0)
    a.mov_r_imm(0, 36); a.mov_a_imm(132); a.mov_ir_a(0)
    a.mov_r_imm(0, 37); a.mov_a_ir(0); a.inc_a(); a.anl_imm(3); a.mov_ir_a(0)
    a.mov_r_imm(0, 39); a.mov_a_ir(0); a.inc_a(); a.mov_ir_a(0)
    a.mov_a_imm(0x98); a.call("sound")

    a.label("step_enemy")
    a.mov_r_imm(0, 36); a.mov_a_ir(0)
    a.dec_a(); a.dec_a(); a.mov_ir_a(0)
    a.clr_c(); a.add_imm(240) # wrap if < 16
    a.jc("draw_all")
    a.mov_a_imm(136); a.mov_ir_a(0)
    a.mov_r_imm(0, 37); a.mov_a_ir(0); a.inc_a(); a.anl_imm(3); a.mov_ir_a(0)

    a.label("draw_all")
    # 1. Scrolling jagged crimson horizon on band 4 (bottom 8 rows!)
    a.mov_r_imm(0, 38); a.mov_a_ir(0); a.inc_a(); a.mov_ir_a(0)
    a.anl_imm(31); a.mov_r_a(6)
    a.mov_r_imm(1, 4); a.mov_a_imm(4); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xC0); a.mov_r_imm(5, 24); a.call("draw_strip")
    # Moving mountain peaks
    a.mov_r_imm(1, 4); a.mov_a_r(6); a.add_imm(32); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xFC); a.mov_r_imm(5, 16); a.call("draw_strip")
    a.mov_r_imm(1, 4); a.mov_a_r(6); a.add_imm(88); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xF8); a.mov_r_imm(5, 20); a.call("draw_strip")

    # 2. Player Defender ship at x=10..20
    a.mov_r_imm(0, 32); a.mov_a_ir(0); a.mov_r_a(1)
    a.mov_a_imm(10); a.call("col_to_ptr")
    a.mov_r_imm(3, 0x3C); a.mov_r_imm(5, 6); a.call("draw_strip")
    a.mov_r_imm(3, 0x18); a.mov_r_imm(5, 6); a.call("draw_strip")

    # 3. Laser beam
    a.mov_r_imm(0, 34); a.mov_a_ir(0)
    a.jz("draw_en")
    a.mov_r_a(6)
    a.mov_r_imm(0, 35); a.mov_a_ir(0); a.mov_r_a(1)
    a.mov_a_r(6); a.call("col_to_ptr")
    a.mov_r_imm(3, 0x18); a.mov_r_imm(5, 14); a.call("draw_strip")

    # 4. Enemy alien pod
    a.label("draw_en")
    a.mov_r_imm(0, 37); a.mov_a_ir(0); a.mov_r_a(1)
    a.mov_r_imm(0, 36); a.mov_a_ir(0); a.call("col_to_ptr")
    a.mov_r_imm(3, 0x7E); a.mov_r_imm(5, 10); a.call("draw_strip")

    # 5. Top score pips on band 0 (x=4..score*2)
    a.mov_r_imm(0, 39); a.mov_a_ir(0); a.anl_imm(15); a.inc_a(); a.mov_r_a(5)
    a.mov_r_imm(1, 0); a.mov_a_imm(4); a.call("col_to_ptr")
    a.mov_r_imm(3, 0x03); a.call("draw_strip")

    # Wait VSync (JNT0 triggers clean frame yield in advvis_vm!)
    a.align_page()
    a.label("wait_v")
    a.jnt0("wait_v")
    a.jmp("frame")
    return a.finish(4096)


def build_advcobra():
    """ADVCOBRA.BIN: Crimson Cobra — cavern chopper with bombs & scrolling pillars!"""
    a = Asm8048(0x400)
    a.jmp("start")
    emit_common_subroutines(a)

    a.align_page()
    a.label("start")
    a.mov_r_imm(0, 32)
    a.mov_a_imm(2); a.mov_ir_a(0); a.inc_r(0)   # 32: chopper_band (1..3)
    a.mov_a_imm(130); a.mov_ir_a(0); a.inc_r(0) # 33: pillar1_x
    a.mov_a_imm(70); a.mov_ir_a(0); a.inc_r(0)  # 34: pillar2_x
    a.mov_a_imm(0); a.mov_ir_a(0); a.inc_r(0)   # 35: bomb_x
    a.mov_a_imm(0); a.mov_ir_a(0)               # 36: score
    a.mov_a_imm(62); a.call("sound")

    a.align_page()
    a.label("frame")
    a.call("clear_xram")
    a.in_p1(); a.cpl_a(); a.mov_r_a(7)
    a.jb(0, "cu"); a.jmp("cd")
    a.label("cu")
    a.mov_r_imm(0, 32); a.mov_a_ir(0); a.xrl_imm(1); a.jz("cd")
    a.mov_a_ir(0); a.dec_a(); a.mov_ir_a(0)
    a.label("cd")
    a.mov_a_r(7); a.jb(1, "cdn"); a.jmp("cfire")
    a.label("cdn")
    a.mov_r_imm(0, 32); a.mov_a_ir(0); a.xrl_imm(3); a.jz("cfire")
    a.mov_a_ir(0); a.inc_a(); a.mov_ir_a(0)
    a.label("cfire")
    a.mov_a_r(7); a.jb(4, "cbomb"); a.jmp("cstep")
    a.label("cbomb")
    a.mov_r_imm(0, 35); a.mov_a_ir(0); a.jnz("cstep")
    a.mov_a_imm(26); a.mov_ir_a(0)
    a.mov_a_imm(90); a.call("sound")

    a.label("cstep")
    # Scroll pillars
    a.mov_r_imm(0, 33); a.mov_a_ir(0); a.dec_a(); a.dec_a(); a.mov_ir_a(0)
    a.clr_c(); a.add_imm(244); a.jc("p2")
    a.mov_a_imm(134); a.mov_ir_a(0)
    a.mov_r_imm(0, 36); a.mov_a_ir(0); a.inc_a(); a.mov_ir_a(0)
    a.label("p2")
    a.mov_r_imm(0, 34); a.mov_a_ir(0); a.dec_a(); a.dec_a(); a.mov_ir_a(0)
    a.clr_c(); a.add_imm(244); a.jc("cb_step")
    a.mov_a_imm(134); a.mov_ir_a(0)
    a.label("cb_step")
    a.mov_r_imm(0, 35); a.mov_a_ir(0); a.jz("cdraw")
    a.clr_c(); a.add_imm(6); a.mov_ir_a(0)
    a.clr_c(); a.add_imm(120); a.jnc("cdraw")
    a.clr_a(); a.mov_ir_a(0)
    a.mov_a_imm(0x8C); a.call("sound")

    a.label("cdraw")
    # Cavern ceiling (band 0) + floor (band 4)
    a.mov_r_imm(1, 0); a.mov_a_imm(4); a.call("col_to_ptr")
    a.mov_r_imm(3, 0x0F); a.mov_r_imm(5, 28); a.call("draw_strip")
    a.mov_r_imm(1, 4); a.mov_a_imm(4); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xF0); a.mov_r_imm(5, 28); a.call("draw_strip")
    # Hanging stalactite & rising stalagmite
    a.mov_r_imm(1, 1); a.mov_r_imm(0, 33); a.mov_a_ir(0); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xFF); a.mov_r_imm(5, 10); a.call("draw_strip")
    a.mov_r_imm(1, 3); a.mov_r_imm(0, 34); a.mov_a_ir(0); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xFF); a.mov_r_imm(5, 10); a.call("draw_strip")
    # Chopper
    a.mov_r_imm(0, 32); a.mov_a_ir(0); a.mov_r_a(1)
    a.mov_a_imm(14); a.call("col_to_ptr")
    a.mov_r_imm(3, 0x24); a.mov_r_imm(5, 4); a.call("draw_strip")
    a.mov_r_imm(3, 0x7E); a.mov_r_imm(5, 8); a.call("draw_strip")
    # Bomb
    a.mov_r_imm(0, 35); a.mov_a_ir(0); a.jz("cwait")
    a.mov_r_imm(1, 4); a.call("col_to_ptr")
    a.mov_r_imm(3, 0x1E); a.mov_r_imm(5, 6); a.call("draw_strip")

    a.label("cwait")
    a.jnt0("cwait")
    a.jmp("frame")
    return a.finish(4096)


def build_advduel():
    """ADVDUEL.BIN: 1P/2P [NET2P] Crimson Mirror Duel Pong in real 8048 code!"""
    a = Asm8048(0x400)
    a.jmp("start")
    emit_common_subroutines(a)

    a.align_page()
    a.label("start")
    a.mov_r_imm(0, 32)
    a.mov_a_imm(2); a.mov_ir_a(0); a.inc_r(0)   # 32: p1_band (0..4)
    a.mov_a_imm(2); a.mov_ir_a(0); a.inc_r(0)   # 33: p2_band (0..4)
    a.mov_a_imm(72); a.mov_ir_a(0); a.inc_r(0)  # 34: bx (12..136)
    a.mov_a_imm(2); a.mov_ir_a(0); a.inc_r(0)   # 35: by_band (0..4)
    a.mov_a_imm(3); a.mov_ir_a(0); a.inc_r(0)   # 36: dx (+3 / -3 = 253)
    a.mov_a_imm(1); a.mov_ir_a(0); a.inc_r(0)   # 37: dy_dir (0=up, 1=down)
    a.mov_a_imm(0); a.mov_ir_a(0)               # 38: p2_human
    a.mov_a_imm(55); a.call("sound")

    a.align_page()
    a.label("frame")
    a.call("clear_xram")

    # P1 pad
    a.in_p1(); a.cpl_a(); a.mov_r_a(7)
    a.jb(0, "p1u"); a.jmp("p1d_chk")
    a.label("p1u")
    a.mov_r_imm(0, 32); a.mov_a_ir(0); a.jz("p1d_chk")
    a.dec_a(); a.mov_ir_a(0)
    a.label("p1d_chk")
    a.mov_a_r(7); a.jb(1, "p1d"); a.jmp("p2_ctl")
    a.label("p1d")
    a.mov_r_imm(0, 32); a.mov_a_ir(0); a.xrl_imm(4); a.jz("p2_ctl")
    a.mov_a_ir(0); a.inc_a(); a.mov_ir_a(0)

    # P2 pad (or AI tracking ball)
    a.label("p2_ctl")
    a.in_p2(); a.cpl_a(); a.mov_r_a(7)
    a.jz("p2_ai")
    a.mov_r_imm(0, 38); a.mov_a_imm(1); a.mov_ir_a(0)
    a.mov_a_r(7); a.jb(0, "p2u"); a.jmp("p2d_chk")
    a.label("p2u")
    a.mov_r_imm(0, 33); a.mov_a_ir(0); a.jz("p2d_chk")
    a.dec_a(); a.mov_ir_a(0)
    a.label("p2d_chk")
    a.mov_a_r(7); a.jb(1, "p2d"); a.jmp("bstep")
    a.label("p2d")
    a.mov_r_imm(0, 33); a.mov_a_ir(0); a.xrl_imm(4); a.jz("bstep")
    a.mov_a_ir(0); a.inc_a(); a.mov_ir_a(0)
    a.jmp("bstep")

    a.label("p2_ai")
    a.mov_r_imm(0, 38); a.mov_a_ir(0); a.jnz("bstep")
    a.mov_r_imm(0, 35); a.mov_a_ir(0)
    a.mov_r_imm(0, 33); a.mov_ir_a(0)

    a.label("bstep")
    a.mov_r_imm(0, 36); a.mov_a_ir(0); a.mov_r_a(6) # dx
    a.mov_r_imm(0, 34); a.mov_a_ir(0); a.clr_c(); a.add_r(6); a.mov_ir_a(0)
    # Left bounce < 14
    a.clr_c(); a.add_imm(242); a.jc("chk_r")
    a.mov_a_imm(14); a.mov_ir_a(0)
    a.mov_r_imm(0, 36); a.mov_a_imm(4); a.mov_ir_a(0)
    a.mov_r_imm(0, 35); a.mov_a_ir(0); a.inc_a(); a.anl_imm(3); a.mov_ir_a(0)
    a.mov_a_imm(70); a.call("sound")
    a.jmp("ddraw")

    a.label("chk_r")
    a.mov_r_imm(0, 34); a.mov_a_ir(0)
    a.clr_c(); a.add_imm(122); a.jnc("ddraw")
    a.mov_a_imm(132); a.mov_ir_a(0)
    a.mov_r_imm(0, 36); a.mov_a_imm(252); a.mov_ir_a(0) # -4
    a.mov_r_imm(0, 35); a.mov_a_ir(0); a.inc_a(); a.anl_imm(3); a.mov_ir_a(0)
    a.mov_a_imm(84); a.call("sound")

    a.label("ddraw")
    # Center dashed crimson net (x=74)
    a.mov_r_imm(1, 0); a.mov_a_imm(74); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xAA); a.mov_r_imm(5, 2); a.call("draw_strip")
    a.mov_r_imm(1, 2); a.mov_a_imm(74); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xAA); a.mov_r_imm(5, 2); a.call("draw_strip")
    a.mov_r_imm(1, 4); a.mov_a_imm(74); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xAA); a.mov_r_imm(5, 2); a.call("draw_strip")
    # P1 paddle (x=6..10)
    a.mov_r_imm(0, 32); a.mov_a_ir(0); a.mov_r_a(1)
    a.mov_a_imm(6); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xFF); a.mov_r_imm(5, 4); a.call("draw_strip")
    # P2 paddle (x=140..144)
    a.mov_r_imm(0, 33); a.mov_a_ir(0); a.mov_r_a(1)
    a.mov_a_imm(140); a.call("col_to_ptr")
    a.mov_r_imm(3, 0xFF); a.mov_r_imm(5, 4); a.call("draw_strip")
    # Ball
    a.mov_r_imm(0, 35); a.mov_a_ir(0); a.mov_r_a(1)
    a.mov_r_imm(0, 34); a.mov_a_ir(0); a.call("col_to_ptr")
    a.mov_r_imm(3, 0x3C); a.mov_r_imm(5, 4); a.call("draw_strip")

    a.label("dwait")
    a.jnt0("dwait")
    a.jmp("frame")
    return a.finish(4096)


def main():
    out_prefix = ROOT / "advvis_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(ROOT / "advvis_vm.c"),
         "-o", str(out_prefix), "--prefix", "ADVVIS_VM"],
        check=True,
    )
    code_b = (ROOT / "advvis_vm_gen.code.bin").read_bytes()
    data_b = (ROOT / "advvis_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "advvis_vm_gen.h").read_text()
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
        "/* Auto-generated by tools/gen_advvis_assets.py — DO NOT EDIT */\n"
        "#pragma once\n"
        "#include <stdint.h>\n"
        "#ifdef __AVR__\n#include <avr/pgmspace.h>\n#elif !defined(PROGMEM)\n#define PROGMEM\n#endif\n\n"
        + hdr_in
        + f"\n#define ADVVIS_VM_DATA_INIT_OFF {init_off}u\n"
        + f"#define ADVVIS_VM_DATA_INIT_LEN {len(init_slice)}u\n\n"
        + c_arr("advvis_vm_code", code_b) + "\n\n"
        + c_arr("advvis_vm_data_init", init_slice) + "\n"
    )
    (ROOT / "advvis_vm_gen.h").write_text(out_h)
    for tmp in (ROOT / "advvis_vm_gen.code.bin", ROOT / "advvis_vm_gen.data.bin"):
        if tmp.exists():
            tmp.unlink()

    tot = len(code_b) + len(data_b) + 475
    print(f"Generated advvis_vm_gen.h: code={len(code_b)} B, data={len(data_b)} B, init={len(init_slice)} B @ {init_off}, total+font={tot} B / 30720 B")
    assert tot <= 30720, f"Arena overflow: {tot}"

    ddir = ROOT / "default"
    ddir.mkdir(exist_ok=True)
    for fn, builder in (
        ("ADVDEFND.BIN", build_advdefnd),
        ("ADVCOBRA.BIN", build_advcobra),
        ("ADVDUEL.BIN", build_advduel),
    ):
        rom = builder()
        (ddir / fn).write_bytes(rom)
        print(f"Generated default/{fn}: {len(rom)} B")


if __name__ == "__main__":
    main()
