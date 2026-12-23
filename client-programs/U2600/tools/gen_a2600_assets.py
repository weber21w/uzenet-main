#!/usr/bin/env python3
"""Generate two clean-room 4 KiB Atari 2600 (6507 + TIA + RIOT) homebrew ROMs
with exact 262-scanline NTSC 2-line kernels (zero scanline overruns):
  1. default/GALAXY26.BIN — 1P racing-the-beam space shooter
  2. default/TANKDUEL.BIN — 2P Combat-style tank duel (for 2P UzeNet Netplay)
"""
from pathlib import Path
import struct

# TIA Write Registers ($00-$2C)
VSYNC  = 0x00
VBLANK = 0x01
WSYNC  = 0x02
NUSIZ0 = 0x04
NUSIZ1 = 0x05
COLUP0 = 0x06
COLUP1 = 0x07
COLUPF = 0x08
COLUBK = 0x09
CTRLPF = 0x0A
REFP0  = 0x0B
REFP1  = 0x0C
PF0    = 0x0D
PF1    = 0x0E
PF2    = 0x0F
RESP0  = 0x10
RESP1  = 0x11
RESM0  = 0x12
RESM1  = 0x13
RESBL  = 0x14
AUDC0  = 0x15
AUDC1  = 0x16
AUDF0  = 0x17
AUDF1  = 0x18
AUDV0  = 0x19
AUDV1  = 0x1A
GRP0   = 0x1B
GRP1   = 0x1C
ENAM0  = 0x1D
ENAM1  = 0x1E
ENABL  = 0x1F
HMP0   = 0x20
HMP1   = 0x21
HMM0   = 0x22
HMM1   = 0x23
HMBL   = 0x24
VDELP0 = 0x25
VDELP1 = 0x26
RESMP0 = 0x28
RESMP1 = 0x29
HMOVE  = 0x2A
HMCLR  = 0x2B
CXCLR  = 0x2C

# TIA Read Registers ($00-$0D)
CXM0P  = 0x00
CXM1P  = 0x01
CXP0FB = 0x02
CXP1FB = 0x03
CXM0FB = 0x04
CXM1FB = 0x05
CXBLPF = 0x06
CXPPMM = 0x07
INPT4  = 0x0C
INPT5  = 0x0D

# RIOT 6532 Registers ($280-$297)
SWCHA  = 0x280
SWCHB  = 0x282
INTIM  = 0x284
TIM64T = 0x296


class Asm6502:
    """Minimal, exact two-pass 6502/6507 assembler targeting 4 KiB @ $F000."""
    def __init__(self, org=0xF000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        self.labels[name] = self.pc()

    def align_page(self):
        while (self.pc() & 0xFF) != 0:
            self.buf.append(0x00)

    def db(self, *vals):
        for v in vals:
            self.buf.append(v & 0xFF)

    def _emit_op(self, op, arg=None, kind=None):
        self.buf.append(op)
        if kind is None:
            return
        if kind in ('imm', 'zp'):
            self.buf.append(arg & 0xFF)
        elif kind == 'rel':
            self.fixups.append((len(self.buf), 'rel', arg))
            self.buf.append(0)
        elif kind == 'abs':
            if isinstance(arg, str):
                self.fixups.append((len(self.buf), 'abs', arg))
                self.buf.extend((0, 0))
            else:
                self.buf.extend((arg & 0xFF, (arg >> 8) & 0xFF))

    def sei(self): self._emit_op(0x78)
    def cld(self): self._emit_op(0xD8)
    def clc(self): self._emit_op(0x18)
    def sec(self): self._emit_op(0x38)
    def txs(self): self._emit_op(0x9A)
    def tax(self): self._emit_op(0xAA)
    def tay(self): self._emit_op(0xA8)
    def txa(self): self._emit_op(0x8A)
    def tya(self): self._emit_op(0x98)
    def inx(self): self._emit_op(0xE8)
    def dex(self): self._emit_op(0xCA)
    def iny(self): self._emit_op(0xC8)
    def dey(self): self._emit_op(0x88)
    def asl_a(self): self._emit_op(0x0A)
    def lsr_a(self): self._emit_op(0x4A)
    def rts(self): self._emit_op(0x60)

    def lda_i(self, v): self._emit_op(0xA9, v, 'imm')
    def lda_z(self, a): self._emit_op(0xA5, a, 'zp')
    def lda_zx(self, a): self._emit_op(0xB5, a, 'zp')
    def lda_a(self, a): self._emit_op(0xAD, a, 'abs')
    def lda_ax(self, a): self._emit_op(0xBD, a, 'abs')
    def lda_ay(self, a): self._emit_op(0xB9, a, 'abs')
    def ldx_i(self, v): self._emit_op(0xA2, v, 'imm')
    def ldx_z(self, a): self._emit_op(0xA6, a, 'zp')
    def ldy_i(self, v): self._emit_op(0xA0, v, 'imm')
    def ldy_z(self, a): self._emit_op(0xA4, a, 'zp')
    def sta_z(self, a): self._emit_op(0x85, a, 'zp')
    def sta_zx(self, a): self._emit_op(0x95, a, 'zp')
    def sta_a(self, a): self._emit_op(0x8D, a, 'abs')
    def stx_z(self, a): self._emit_op(0x86, a, 'zp')
    def sty_z(self, a): self._emit_op(0x84, a, 'zp')

    def adc_i(self, v): self._emit_op(0x69, v, 'imm')
    def sbc_i(self, v): self._emit_op(0xE9, v, 'imm')
    def sbc_z(self, a): self._emit_op(0xE5, a, 'zp')
    def and_i(self, v): self._emit_op(0x29, v, 'imm')
    def ora_i(self, v): self._emit_op(0x09, v, 'imm')
    def ora_z(self, a): self._emit_op(0x05, a, 'zp')
    def eor_i(self, v): self._emit_op(0x49, v, 'imm')
    def cmp_i(self, v): self._emit_op(0xC9, v, 'imm')
    def cpx_i(self, v): self._emit_op(0xE0, v, 'imm')
    def cpy_i(self, v): self._emit_op(0xC0, v, 'imm')
    def bit_z(self, a): self._emit_op(0x24, a, 'zp')
    def inc_z(self, a): self._emit_op(0xE6, a, 'zp')
    def dec_z(self, a): self._emit_op(0xC6, a, 'zp')

    def bpl(self, lbl): self._emit_op(0x10, lbl, 'rel')
    def bmi(self, lbl): self._emit_op(0x30, lbl, 'rel')
    def bcc(self, lbl): self._emit_op(0x90, lbl, 'rel')
    def bcs(self, lbl): self._emit_op(0xB0, lbl, 'rel')
    def bne(self, lbl): self._emit_op(0xD0, lbl, 'rel')
    def beq(self, lbl): self._emit_op(0xF0, lbl, 'rel')
    def jmp(self, lbl): self._emit_op(0x4C, lbl, 'abs')
    def jsr(self, lbl): self._emit_op(0x20, lbl, 'abs')

    def link_4k(self, reset_label='start'):
        rom = bytearray(4096)
        assert len(self.buf) <= 4090, f"ROM overflow: {len(self.buf)} bytes"
        for off, kind, target in self.fixups:
            addr = self.labels[target]
            if kind == 'abs':
                self.buf[off] = addr & 0xFF
                self.buf[off + 1] = (addr >> 8) & 0xFF
            elif kind == 'rel':
                src_pc = self.org + off + 1
                delta = addr - src_pc
                assert -128 <= delta <= 127, f"Branch out of range to {target}: {delta}"
                self.buf[off] = delta & 0xFF
        rom[:len(self.buf)] = self.buf
        rv = self.labels[reset_label]
        struct.pack_into('<HHH', rom, 0x0FFA, rv, rv, rv)
        return bytes(rom)


def emit_pos_object(a: Asm6502):
    """Standard Atari 2600 PosObject subroutine: A = X (0..145), X = obj (0..4)."""
    a.label('pos_obj')
    a.sta_z(WSYNC)
    a.sec()
    a.label('pos_div')
    a.sbc_i(15)
    a.bcs('pos_div')
    a.eor_i(7)
    a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a()
    a.sta_zx(HMP0)
    a.sta_zx(RESP0)
    a.rts()


# =============================================================================
# ROM 1: GALAXY26.BIN — 1P Racing-the-Beam Atari 2600 Space Shooter
# Exact 262-line NTSC kernel:
#   3 VSYNC + 37 VBLANK + 16 HUD + 76*2 (=152) 2-line space + 24 planet + 30 OS = 262!
# =============================================================================
def build_galaxy26():
    a = Asm6502(0xF000)
    P0_X    = 0x80
    P0_Y    = 0x81  # in 2-line units (0..75, visible space = 76 double-lines)
    P1_X    = 0x82
    P1_Y    = 0x83  # in 2-line units (0..75)
    P1_DX   = 0x84
    M0_X    = 0x85
    M0_Y    = 0x86  # in 2-line units
    M0_ON   = 0x87
    M1_X    = 0x88
    M1_Y    = 0x89  # in 2-line units
    M1_ON   = 0x8A
    SCORE   = 0x8B
    LIVES   = 0x8C
    FRAME   = 0x8D
    SFX_T   = 0x8E
    EXP_T   = 0x8F
    TMP0    = 0x90
    RNG     = 0x91
    HIT_CD  = 0x92

    a.label('start')
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()
    a.lda_i(0)
    a.label('clr_loop')
    a.sta_zx(0x00); a.dex(); a.bne('clr_loop')
    a.lda_i(0x5B); a.sta_z(RNG)

    a.label('reset_game')
    a.lda_i(74); a.sta_z(P0_X)
    a.lda_i(60); a.sta_z(P0_Y)  # near bottom of space (y_px = 16 + 60*2 = 136)
    a.lda_i(40); a.sta_z(P1_X)
    a.lda_i(8);  a.sta_z(P1_Y)  # upper space (y_px = 16 + 8*2 = 32)
    a.lda_i(1);  a.sta_z(P1_DX)
    a.lda_i(0)
    a.sta_z(M0_ON); a.sta_z(M1_ON)
    a.sta_z(SCORE); a.sta_z(SFX_T); a.sta_z(EXP_T); a.sta_z(HIT_CD)
    a.lda_i(3); a.sta_z(LIVES)

    a.label('frame')
    a.lda_i(2); a.sta_z(VBLANK); a.sta_z(VSYNC)
    a.sta_z(WSYNC); a.sta_z(WSYNC); a.sta_z(WSYNC)
    a.lda_i(0); a.sta_z(VSYNC)
    a.lda_i(43); a.sta_a(TIM64T)

    a.inc_z(FRAME)
    a.lda_z(RNG); a.lsr_a(); a.bcc('rng_nc'); a.eor_i(0xB8)
    a.label('rng_nc'); a.sta_z(RNG)

    # Console Reset
    a.lda_a(SWCHB); a.and_i(0x01); a.bne('no_reset')
    a.jmp('reset_game')
    a.label('no_reset')

    # P0 Joystick
    a.lda_a(SWCHA); a.sta_z(TMP0)
    a.and_i(0x40); a.bne('chk_r')
    a.lda_z(P0_X); a.cmp_i(12); a.bcc('chk_r')
    a.dec_z(P0_X); a.dec_z(P0_X)
    a.label('chk_r')
    a.lda_z(TMP0); a.and_i(0x80); a.bne('chk_u')
    a.lda_z(P0_X); a.cmp_i(136); a.bcs('chk_u')
    a.inc_z(P0_X); a.inc_z(P0_X)
    a.label('chk_u')
    a.lda_z(TMP0); a.and_i(0x10); a.bne('chk_d')
    a.lda_z(P0_Y); a.cmp_i(42); a.bcc('chk_d')
    a.dec_z(P0_Y)
    a.label('chk_d')
    a.lda_z(TMP0); a.and_i(0x20); a.bne('chk_fire')
    a.lda_z(P0_Y); a.cmp_i(66); a.bcs('chk_fire')
    a.inc_z(P0_Y)

    # P0 Laser Fire
    a.label('chk_fire')
    a.lda_z(M0_ON); a.bne('upd_m0')
    a.bit_z(INPT4); a.bmi('upd_m0')
    a.lda_i(1); a.sta_z(M0_ON)
    a.lda_z(P0_X); a.clc(); a.adc_i(3); a.sta_z(M0_X)
    a.lda_z(P0_Y); a.sec(); a.sbc_i(2); a.sta_z(M0_Y)
    a.lda_i(12); a.sta_z(SFX_T)

    a.label('upd_m0')
    a.lda_z(M0_ON); a.beq('upd_enemy')
    a.lda_z(M0_Y); a.sec(); a.sbc_i(2); a.sta_z(M0_Y)
    a.cmp_i(2); a.bcs('upd_enemy')
    a.lda_i(0); a.sta_z(M0_ON)

    # Enemy Patrol & Plasma Bolt
    a.label('upd_enemy')
    a.lda_z(P1_DX); a.bpl('en_right')
    a.dec_z(P1_X)
    a.lda_z(P1_X); a.cmp_i(12); a.bcs('en_y')
    a.lda_i(1); a.sta_z(P1_DX); a.jmp('en_y')
    a.label('en_right')
    a.inc_z(P1_X)
    a.lda_z(P1_X); a.cmp_i(104); a.bcc('en_y')
    a.lda_i(0xFF); a.sta_z(P1_DX)

    a.label('en_y')
    a.lda_z(FRAME); a.and_i(0x07); a.bne('en_fire')
    a.inc_z(P1_Y)
    a.lda_z(P1_Y); a.cmp_i(46); a.bcc('en_fire')
    a.lda_i(6); a.sta_z(P1_Y)

    a.label('en_fire')
    a.lda_z(M1_ON); a.bne('upd_m1')
    a.lda_z(FRAME); a.and_i(0x3F); a.bne('upd_m1')
    a.lda_i(1); a.sta_z(M1_ON)
    a.lda_z(P1_X); a.clc(); a.adc_i(4); a.sta_z(M1_X)
    a.lda_z(P1_Y); a.clc(); a.adc_i(8); a.sta_z(M1_Y)

    a.label('upd_m1')
    a.lda_z(M1_ON); a.beq('upd_sfx')
    a.inc_z(M1_Y)
    a.lda_z(M1_Y); a.cmp_i(73); a.bcc('upd_sfx')
    a.lda_i(0); a.sta_z(M1_ON)

    # TIA Audio
    a.label('upd_sfx')
    a.lda_z(SFX_T); a.beq('sfx0_off')
    a.dec_z(SFX_T)
    a.lda_i(4); a.sta_z(AUDC0)
    a.lda_i(20); a.sec(); a.sbc_z(SFX_T); a.sta_z(AUDF0)
    a.lda_i(11); a.sta_z(AUDV0)
    a.jmp('sfx1_chk')
    a.label('sfx0_off')
    a.lda_i(0); a.sta_z(AUDV0)

    a.label('sfx1_chk')
    a.lda_z(EXP_T); a.beq('sfx1_beat')
    a.dec_z(EXP_T)
    a.lda_i(8); a.sta_z(AUDC1)
    a.lda_i(26); a.sec(); a.sbc_z(EXP_T); a.sta_z(AUDF1)
    a.lda_z(EXP_T); a.lsr_a(); a.ora_i(4); a.sta_z(AUDV1)
    a.jmp('pos_all')
    a.label('sfx1_beat')
    a.lda_z(FRAME); a.and_i(0x0F); a.cmp_i(3); a.bcs('sfx1_mute')
    a.lda_i(12); a.sta_z(AUDC1)
    a.lda_z(FRAME); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.lsr_a()
    a.and_i(0x03); a.clc(); a.adc_i(20); a.sta_z(AUDF1)
    a.lda_i(4); a.sta_z(AUDV1)
    a.jmp('pos_all')
    a.label('sfx1_mute')
    a.lda_i(0); a.sta_z(AUDV1)

    # Position Objects
    a.label('pos_all')
    a.lda_z(P0_X); a.ldx_i(0); a.jsr('pos_obj')
    a.lda_z(P1_X); a.ldx_i(1); a.jsr('pos_obj')
    a.lda_z(M0_X); a.ldx_i(2); a.jsr('pos_obj')
    a.lda_z(M1_X); a.ldx_i(3); a.jsr('pos_obj')
    a.sta_z(WSYNC); a.sta_z(HMOVE)

    a.lda_i(0x10); a.sta_z(NUSIZ0)
    a.lda_i(0x12); a.sta_z(NUSIZ1)  # 2 alien saucers + 2px plasma
    a.lda_i(0xAA); a.sta_z(COLUP0)  # Cyan starfighter
    a.lda_i(0x46); a.sta_z(COLUP1)  # Red/Orange saucers
    a.lda_i(0x00); a.sta_z(CTRLPF)
    a.sta_z(CXCLR)

    a.label('wait_vb')
    a.lda_a(INTIM); a.bne('wait_vb')
    a.sta_z(WSYNC)
    a.lda_i(0); a.sta_z(VBLANK)

    # --- Band 1: 16-line Score/Lives HUD ---
    a.lda_i(0x80); a.sta_z(COLUBK)
    a.lda_i(0x1E); a.sta_z(COLUPF)
    a.lda_i(0); a.sta_z(GRP0); a.sta_z(GRP1); a.sta_z(ENAM0); a.sta_z(ENAM1); a.sta_z(PF0)
    a.ldy_i(16)
    a.label('hud_loop')
    a.sta_z(WSYNC)
    a.cpy_i(12); a.bcs('hud_off')
    a.cpy_i(4);  a.bcc('hud_off')
    a.ldx_z(SCORE); a.lda_ax('score_mask'); a.sta_z(PF1)
    a.ldx_z(LIVES); a.lda_ax('lives_mask'); a.sta_z(PF2)
    a.jmp('hud_nxt')
    a.label('hud_off')
    a.lda_i(0); a.sta_z(PF1); a.sta_z(PF2)
    a.label('hud_nxt')
    a.dey(); a.bne('hud_loop')

    # --- Band 2: 76 x 2-line (= 152 lines) Space Combat Kernel ---
    a.lda_i(0); a.sta_z(COLUBK); a.sta_z(PF0); a.sta_z(PF1); a.sta_z(PF2)
    a.ldx_i(0)
    a.label('space_loop')
    # Scanline A: update P0 + M0 (max ~35 CPU cycles!)
    a.sta_z(WSYNC)
    a.txa(); a.sec(); a.sbc_z(P0_Y); a.cmp_i(8); a.bcs('no_p0')
    a.tay(); a.lda_ay('ship_gfx'); a.sta_z(GRP0); a.jmp('do_m0')
    a.label('no_p0')
    a.lda_i(0); a.sta_z(GRP0)
    a.label('do_m0')
    a.lda_z(M0_ON); a.beq('m0_off')
    a.txa(); a.sec(); a.sbc_z(M0_Y); a.cmp_i(3); a.bcs('m0_off')
    a.lda_i(2); a.sta_z(ENAM0); a.jmp('line_b')
    a.label('m0_off')
    a.lda_i(0); a.sta_z(ENAM0)

    # Scanline B: update P1 + M1 + loop (max ~42 CPU cycles!)
    a.label('line_b')
    a.sta_z(WSYNC)
    a.txa(); a.sec(); a.sbc_z(P1_Y); a.cmp_i(8); a.bcs('no_p1')
    a.tay(); a.lda_ay('alien_gfx'); a.sta_z(GRP1); a.jmp('do_m1')
    a.label('no_p1')
    a.lda_i(0); a.sta_z(GRP1)
    a.label('do_m1')
    a.lda_z(M1_ON); a.beq('m1_off')
    a.txa(); a.sec(); a.sbc_z(M1_Y); a.cmp_i(3); a.bcs('m1_off')
    a.lda_i(2); a.sta_z(ENAM1); a.jmp('sp_nxt')
    a.label('m1_off')
    a.lda_i(0); a.sta_z(ENAM1)
    a.label('sp_nxt')
    a.inx(); a.cpx_i(76); a.bne('space_loop')

    # --- Band 3: 24-line Racing-the-Beam Alien Planet Surface ---
    a.lda_i(0); a.sta_z(GRP0); a.sta_z(GRP1); a.sta_z(ENAM0); a.sta_z(ENAM1)
    a.lda_i(0xC8); a.sta_z(COLUPF)
    a.ldy_i(0)
    a.label('planet_loop')
    a.sta_z(WSYNC)
    a.lda_ay('planet_col'); a.sta_z(COLUBK)
    a.lda_ay('planet_pf');  a.sta_z(PF1); a.sta_z(PF2)
    a.iny(); a.cpy_i(24); a.bne('planet_loop')

    # --- Overscan (30 lines) + Collisions ---
    a.sta_z(WSYNC)
    a.lda_i(2); a.sta_z(VBLANK)
    a.lda_i(35); a.sta_a(TIM64T)

    a.bit_z(CXM0P); a.bpl('chk_p0_hit')
    a.lda_i(0); a.sta_z(M0_ON)
    a.lda_i(20); a.sta_z(EXP_T)
    a.inc_z(SCORE); a.lda_z(SCORE); a.and_i(0x0F); a.sta_z(SCORE)
    a.lda_z(RNG); a.and_i(0x3F); a.clc(); a.adc_i(20); a.sta_z(P1_X)
    a.lda_i(6); a.sta_z(P1_Y)

    a.label('chk_p0_hit')
    a.lda_z(HIT_CD); a.beq('do_p0_hit')
    a.dec_z(HIT_CD); a.jmp('wait_os')
    a.label('do_p0_hit')
    a.lda_z(CXM1P); a.ora_z(CXPPMM); a.bpl('wait_os')
    a.lda_i(0); a.sta_z(M1_ON)
    a.lda_i(24); a.sta_z(EXP_T)
    a.lda_i(45); a.sta_z(HIT_CD)
    a.dec_z(LIVES); a.bne('wait_os')
    a.lda_i(3); a.sta_z(LIVES); a.lda_i(0); a.sta_z(SCORE)

    a.label('wait_os')
    a.lda_a(INTIM); a.bne('wait_os')
    a.jmp('frame')

    emit_pos_object(a)

    a.align_page()
    a.label('ship_gfx')
    a.db(0x18, 0x18, 0x3C, 0x7E, 0xFF, 0xFF, 0xDB, 0x81)
    a.label('alien_gfx')
    a.db(0x3C, 0x7E, 0xDB, 0xFF, 0xFF, 0x66, 0x42, 0x81)
    a.label('score_mask')
    a.db(0x00, 0x80, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC, 0xFE,
         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF)
    a.label('lives_mask')
    a.db(0x00, 0x03, 0x1B, 0xDB, 0xDB)
    a.label('planet_col')
    a.db(0x80, 0x80, 0x92, 0x92, 0xC4, 0xC4, 0xC4, 0xC6,
         0xC6, 0xC6, 0xC6, 0xD4, 0xD4, 0x22, 0x22, 0x22,
         0x22, 0x22, 0x20, 0x20, 0x20, 0x00, 0x00, 0x00)
    a.label('planet_pf')
    a.db(0x00, 0x18, 0x3C, 0x7E, 0xFF, 0xFF, 0xE7, 0xC3,
         0x81, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00)

    return a.link_4k('start')


# =============================================================================
# ROM 2: TANKDUEL.BIN — 2P Combat-Style Atari 2600 Tank Duel
# Exact 262-line NTSC kernel:
#   3 VSYNC + 37 VBLANK + 16 Score + 88*2 (=176) 2-line Arena + 30 OS = 262!
# =============================================================================
def build_tankduel():
    a = Asm6502(0xF000)
    P0_X    = 0x80
    P0_Y    = 0x81  # in 2-line units (0..87)
    P0_OX   = 0x82
    P0_OY   = 0x83
    P0_DIR  = 0x84
    P0_REF  = 0x85
    P1_X    = 0x86
    P1_Y    = 0x87  # in 2-line units (0..87)
    P1_OX   = 0x88
    P1_OY   = 0x89
    P1_DIR  = 0x8A
    P1_REF  = 0x8B
    M0_X    = 0x8C
    M0_Y    = 0x8D  # in 2-line units
    M0_DIR  = 0x8E
    M0_ON   = 0x8F
    M1_X    = 0x90
    M1_Y    = 0x91  # in 2-line units
    M1_DIR  = 0x92
    M1_ON   = 0x93
    S0      = 0x94
    S1      = 0x95
    FRAME   = 0x96
    SFX0    = 0x97
    EXP_T   = 0x98
    SPIN_T  = 0x99
    SPIN_W  = 0x9A
    TMP0    = 0x9B
    MOVED   = 0x9C

    a.label('start')
    a.sei(); a.cld()
    a.ldx_i(0xFF); a.txs()
    a.lda_i(0)
    a.label('clr_loop')
    a.sta_zx(0x00); a.dex(); a.bne('clr_loop')

    a.label('reset_match')
    a.lda_i(0); a.sta_z(S0); a.sta_z(S1)
    a.label('reset_round')
    a.lda_i(22);  a.sta_z(P0_X); a.sta_z(P0_OX)
    a.lda_i(40);  a.sta_z(P0_Y); a.sta_z(P0_OY)  # center of arena (y_px = 16 + 40*2 = 96)
    a.lda_i(0);   a.sta_z(P0_DIR); a.sta_z(P0_REF)
    a.lda_i(126); a.sta_z(P1_X); a.sta_z(P1_OX)
    a.lda_i(40);  a.sta_z(P1_Y); a.sta_z(P1_OY)
    a.lda_i(1);   a.sta_z(P1_DIR)
    a.lda_i(8);   a.sta_z(P1_REF)
    a.lda_i(0);   a.sta_z(M0_ON); a.sta_z(M1_ON); a.sta_z(SPIN_T)

    a.label('frame')
    a.lda_i(2); a.sta_z(VBLANK); a.sta_z(VSYNC)
    a.sta_z(WSYNC); a.sta_z(WSYNC); a.sta_z(WSYNC)
    a.lda_i(0); a.sta_z(VSYNC)
    a.lda_i(43); a.sta_a(TIM64T)
    a.inc_z(FRAME)
    a.lda_i(0); a.sta_z(MOVED)

    a.lda_a(SWCHB); a.and_i(0x01); a.bne('chk_spin')
    a.jmp('reset_match')

    a.label('chk_spin')
    a.lda_z(SPIN_T); a.beq('read_inputs')
    a.dec_z(SPIN_T); a.bne('spin_anim')
    a.jmp('reset_round')
    a.label('spin_anim')
    a.lda_z(FRAME); a.and_i(0x04); a.asl_a()
    a.ldx_z(SPIN_W); a.bne('spin_p1')
    a.sta_z(P0_REF); a.jmp('upd_sfx')
    a.label('spin_p1')
    a.sta_z(P1_REF); a.jmp('upd_sfx')

    a.label('read_inputs')
    a.lda_z(P0_X); a.sta_z(P0_OX); a.lda_z(P0_Y); a.sta_z(P0_OY)
    a.lda_z(P1_X); a.sta_z(P1_OX); a.lda_z(P1_Y); a.sta_z(P1_OY)

    a.lda_a(SWCHA); a.sta_z(TMP0)

    # P0 Move
    a.lda_z(TMP0); a.and_i(0x80); a.bne('p0_l')
    a.lda_z(P0_X); a.cmp_i(138); a.bcs('p0_l')
    a.inc_z(P0_X); a.lda_i(0); a.sta_z(P0_DIR); a.sta_z(P0_REF); a.inc_z(MOVED)
    a.label('p0_l')
    a.lda_z(TMP0); a.and_i(0x40); a.bne('p0_u')
    a.lda_z(P0_X); a.cmp_i(10); a.bcc('p0_u')
    a.dec_z(P0_X); a.lda_i(1); a.sta_z(P0_DIR); a.lda_i(8); a.sta_z(P0_REF); a.inc_z(MOVED)
    a.label('p0_u')
    a.lda_z(TMP0); a.and_i(0x10); a.bne('p0_d')
    a.lda_z(P0_Y); a.cmp_i(10); a.bcc('p0_d')
    a.dec_z(P0_Y); a.lda_i(2); a.sta_z(P0_DIR); a.inc_z(MOVED)
    a.label('p0_d')
    a.lda_z(TMP0); a.and_i(0x20); a.bne('p1_r')
    a.lda_z(P0_Y); a.cmp_i(70); a.bcs('p1_r')
    a.inc_z(P0_Y); a.lda_i(3); a.sta_z(P0_DIR); a.inc_z(MOVED)

    # P1 Move
    a.label('p1_r')
    a.lda_z(TMP0); a.and_i(0x08); a.bne('p1_l')
    a.lda_z(P1_X); a.cmp_i(138); a.bcs('p1_l')
    a.inc_z(P1_X); a.lda_i(0); a.sta_z(P1_DIR); a.sta_z(P1_REF); a.inc_z(MOVED)
    a.label('p1_l')
    a.lda_z(TMP0); a.and_i(0x04); a.bne('p1_u')
    a.lda_z(P1_X); a.cmp_i(10); a.bcc('p1_u')
    a.dec_z(P1_X); a.lda_i(1); a.sta_z(P1_DIR); a.lda_i(8); a.sta_z(P1_REF); a.inc_z(MOVED)
    a.label('p1_u')
    a.lda_z(TMP0); a.and_i(0x01); a.bne('p1_d')
    a.lda_z(P1_Y); a.cmp_i(10); a.bcc('p1_d')
    a.dec_z(P1_Y); a.lda_i(2); a.sta_z(P1_DIR); a.inc_z(MOVED)
    a.label('p1_d')
    a.lda_z(TMP0); a.and_i(0x02); a.bne('chk_fires')
    a.lda_z(P1_Y); a.cmp_i(70); a.bcs('chk_fires')
    a.inc_z(P1_Y); a.lda_i(3); a.sta_z(P1_DIR); a.inc_z(MOVED)

    # P0 & P1 Fire
    a.label('chk_fires')
    a.lda_z(M0_ON); a.bne('chk_f1')
    a.bit_z(INPT4); a.bmi('chk_f1')
    a.lda_i(1); a.sta_z(M0_ON)
    a.lda_z(P0_X); a.clc(); a.adc_i(3); a.sta_z(M0_X)
    a.lda_z(P0_Y); a.clc(); a.adc_i(3); a.sta_z(M0_Y)
    a.lda_z(P0_DIR); a.sta_z(M0_DIR)
    a.lda_i(10); a.sta_z(SFX0)

    a.label('chk_f1')
    a.lda_z(M1_ON); a.bne('upd_shells')
    a.bit_z(INPT5); a.bmi('upd_shells')
    a.lda_i(1); a.sta_z(M1_ON)
    a.lda_z(P1_X); a.clc(); a.adc_i(3); a.sta_z(M1_X)
    a.lda_z(P1_Y); a.clc(); a.adc_i(3); a.sta_z(M1_Y)
    a.lda_z(P1_DIR); a.sta_z(M1_DIR)
    a.lda_i(10); a.sta_z(SFX0)

    # Advance Shells
    a.label('upd_shells')
    a.lda_z(M0_ON); a.beq('upd_m1')
    a.lda_z(M0_DIR)
    a.bne('m0_n0')
    a.lda_z(M0_X); a.clc(); a.adc_i(3); a.sta_z(M0_X); a.cmp_i(150); a.bcc('upd_m1'); a.jmp('m0_kill')
    a.label('m0_n0')
    a.cmp_i(1); a.bne('m0_n1')
    a.lda_z(M0_X); a.sec(); a.sbc_i(3); a.sta_z(M0_X); a.cmp_i(8); a.bcs('upd_m1'); a.jmp('m0_kill')
    a.label('m0_n1')
    a.cmp_i(2); a.bne('m0_n2')
    a.lda_z(M0_Y); a.sec(); a.sbc_i(2); a.sta_z(M0_Y); a.cmp_i(6); a.bcs('upd_m1'); a.jmp('m0_kill')
    a.label('m0_n2')
    a.lda_z(M0_Y); a.clc(); a.adc_i(2); a.sta_z(M0_Y); a.cmp_i(82); a.bcc('upd_m1')
    a.label('m0_kill')
    a.lda_i(0); a.sta_z(M0_ON)

    a.label('upd_m1')
    a.lda_z(M1_ON); a.beq('upd_sfx')
    a.lda_z(M1_DIR)
    a.bne('m1_n0')
    a.lda_z(M1_X); a.clc(); a.adc_i(3); a.sta_z(M1_X); a.cmp_i(150); a.bcc('upd_sfx'); a.jmp('m1_kill')
    a.label('m1_n0')
    a.cmp_i(1); a.bne('m1_n1')
    a.lda_z(M1_X); a.sec(); a.sbc_i(3); a.sta_z(M1_X); a.cmp_i(8); a.bcs('upd_sfx'); a.jmp('m1_kill')
    a.label('m1_n1')
    a.cmp_i(2); a.bne('m1_n2')
    a.lda_z(M1_Y); a.sec(); a.sbc_i(2); a.sta_z(M1_Y); a.cmp_i(6); a.bcs('upd_sfx'); a.jmp('m1_kill')
    a.label('m1_n2')
    a.lda_z(M1_Y); a.clc(); a.adc_i(2); a.sta_z(M1_Y); a.cmp_i(82); a.bcc('upd_sfx')
    a.label('m1_kill')
    a.lda_i(0); a.sta_z(M1_ON)

    # TIA Audio
    a.label('upd_sfx')
    a.lda_z(SFX0); a.beq('s0_off')
    a.dec_z(SFX0)
    a.lda_i(8); a.sta_z(AUDC0)
    a.lda_i(14); a.sec(); a.sbc_z(SFX0); a.sta_z(AUDF0)
    a.lda_i(12); a.sta_z(AUDV0)
    a.jmp('s1_chk')
    a.label('s0_off')
    a.lda_i(0); a.sta_z(AUDV0)

    a.label('s1_chk')
    a.lda_z(EXP_T); a.beq('s1_eng')
    a.dec_z(EXP_T)
    a.lda_i(8); a.sta_z(AUDC1)
    a.lda_i(31); a.sec(); a.sbc_z(EXP_T); a.sta_z(AUDF1)
    a.lda_i(14); a.sta_z(AUDV1)
    a.jmp('pos_all')
    a.label('s1_eng')
    a.lda_z(MOVED); a.beq('s1_idle')
    a.lda_i(15); a.sta_z(AUDC1); a.lda_i(22); a.sta_z(AUDF1); a.lda_i(5); a.sta_z(AUDV1)
    a.jmp('pos_all')
    a.label('s1_idle')
    a.lda_i(15); a.sta_z(AUDC1); a.lda_i(29); a.sta_z(AUDF1); a.lda_i(2); a.sta_z(AUDV1)

    # Position Objects
    a.label('pos_all')
    a.lda_z(P0_X); a.ldx_i(0); a.jsr('pos_obj')
    a.lda_z(P1_X); a.ldx_i(1); a.jsr('pos_obj')
    a.lda_z(M0_X); a.ldx_i(2); a.jsr('pos_obj')
    a.lda_z(M1_X); a.ldx_i(3); a.jsr('pos_obj')
    a.sta_z(WSYNC); a.sta_z(HMOVE)

    a.lda_i(0x10); a.sta_z(NUSIZ0); a.sta_z(NUSIZ1)
    a.lda_z(P0_REF); a.sta_z(REFP0)
    a.lda_z(P1_REF); a.sta_z(REFP1)
    a.lda_i(0x1E); a.sta_z(COLUP0)  # P1 Yellow Tank
    a.lda_i(0x46); a.sta_z(COLUP1)  # P2 Red Tank
    a.sta_z(CXCLR)

    a.label('wait_vb')
    a.lda_a(INTIM); a.bne('wait_vb')
    a.sta_z(WSYNC)
    a.lda_i(0); a.sta_z(VBLANK)

    # --- Band 1: 16-line Score Bar (CTRLPF score mode) ---
    a.lda_i(0x80); a.sta_z(COLUBK)
    a.lda_i(0x02); a.sta_z(CTRLPF)
    a.lda_i(0); a.sta_z(GRP0); a.sta_z(GRP1); a.sta_z(ENAM0); a.sta_z(ENAM1); a.sta_z(PF0)
    a.ldy_i(16)
    a.label('hud_loop')
    a.sta_z(WSYNC)
    a.cpy_i(12); a.bcs('hud_off')
    a.cpy_i(4);  a.bcc('hud_off')
    a.ldx_z(S0); a.lda_ax('pips'); a.sta_z(PF1)
    a.ldx_z(S1); a.lda_ax('pips'); a.sta_z(PF2)
    a.jmp('hud_nxt')
    a.label('hud_off')
    a.lda_i(0); a.sta_z(PF1); a.sta_z(PF2)
    a.label('hud_nxt')
    a.dey(); a.bne('hud_loop')

    # --- Band 2: 88 x 2-line (= 176 lines) Symmetric Combat Arena ---
    a.lda_i(0xC6); a.sta_z(COLUBK)  # Forest Green arena
    a.lda_i(0x28); a.sta_z(COLUPF)  # Warm Orange walls
    a.lda_i(0x01); a.sta_z(CTRLPF)  # Reflected playfield!
    a.ldx_i(0)
    a.label('arena_loop')
    # Scanline A: Playfield walls + P0 Tank + M0 Shell (~56 CPU cycles <= 76!)
    a.sta_z(WSYNC)
    a.txa(); a.lsr_a(); a.lsr_a(); a.lsr_a(); a.tay()  # 11 bands of 8 double-lines = 16 px
    a.lda_ay('wall_pf0'); a.sta_z(PF0)
    a.lda_ay('wall_pf1'); a.sta_z(PF1)
    a.lda_ay('wall_pf2'); a.sta_z(PF2)
    a.txa(); a.sec(); a.sbc_z(P0_Y); a.cmp_i(8); a.bcs('no_t0')
    a.tay(); a.lda_ay('tank_gfx'); a.sta_z(GRP0); a.jmp('do_m0')
    a.label('no_t0')
    a.lda_i(0); a.sta_z(GRP0)
    a.label('do_m0')
    a.lda_z(M0_ON); a.beq('tm0_off')
    a.txa(); a.sec(); a.sbc_z(M0_Y); a.cmp_i(2); a.bcs('tm0_off')
    a.lda_i(2); a.sta_z(ENAM0); a.jmp('arena_b')
    a.label('tm0_off')
    a.lda_i(0); a.sta_z(ENAM0)

    # Scanline B: P1 Tank + M1 Shell + Loop (~40 CPU cycles <= 76!)
    a.label('arena_b')
    a.sta_z(WSYNC)
    a.txa(); a.sec(); a.sbc_z(P1_Y); a.cmp_i(8); a.bcs('no_t1')
    a.tay(); a.lda_ay('tank_gfx'); a.sta_z(GRP1); a.jmp('do_m1')
    a.label('no_t1')
    a.lda_i(0); a.sta_z(GRP1)
    a.label('do_m1')
    a.lda_z(M1_ON); a.beq('tm1_off')
    a.txa(); a.sec(); a.sbc_z(M1_Y); a.cmp_i(2); a.bcs('tm1_off')
    a.lda_i(2); a.sta_z(ENAM1); a.jmp('arena_nxt')
    a.label('tm1_off')
    a.lda_i(0); a.sta_z(ENAM1)
    a.label('arena_nxt')
    a.inx(); a.cpx_i(88); a.bne('arena_loop')

    # --- Overscan (30 lines) + Collisions ---
    a.sta_z(WSYNC)
    a.lda_i(2); a.sta_z(VBLANK)
    a.lda_i(35); a.sta_a(TIM64T)

    a.bit_z(CXP0FB); a.bpl('chk_w1')
    a.lda_z(P0_OX); a.sta_z(P0_X); a.lda_z(P0_OY); a.sta_z(P0_Y)
    a.label('chk_w1')
    a.bit_z(CXP1FB); a.bpl('chk_mw0')
    a.lda_z(P1_OX); a.sta_z(P1_X); a.lda_z(P1_OY); a.sta_z(P1_Y)
    a.label('chk_mw0')
    a.bit_z(CXM0FB); a.bpl('chk_mw1')
    a.lda_i(0); a.sta_z(M0_ON)
    a.label('chk_mw1')
    a.bit_z(CXM1FB); a.bpl('chk_hit_p1')
    a.lda_i(0); a.sta_z(M1_ON)

    a.label('chk_hit_p1')
    a.lda_z(SPIN_T); a.bne('wait_os')
    a.bit_z(CXM0P); a.bpl('chk_hit_p0')
    a.lda_i(0); a.sta_z(M0_ON); a.sta_z(M1_ON)
    a.inc_z(S0); a.lda_z(S0); a.and_i(0x07); a.sta_z(S0)
    a.lda_i(26); a.sta_z(EXP_T); a.lda_i(40); a.sta_z(SPIN_T); a.lda_i(1); a.sta_z(SPIN_W)
    a.jmp('wait_os')

    a.label('chk_hit_p0')
    a.bit_z(CXM1P); a.bpl('wait_os')
    a.lda_i(0); a.sta_z(M0_ON); a.sta_z(M1_ON)
    a.inc_z(S1); a.lda_z(S1); a.and_i(0x07); a.sta_z(S1)
    a.lda_i(26); a.sta_z(EXP_T); a.lda_i(40); a.sta_z(SPIN_T); a.lda_i(0); a.sta_z(SPIN_W)

    a.label('wait_os')
    a.lda_a(INTIM); a.bne('wait_os')
    a.jmp('frame')

    emit_pos_object(a)

    a.align_page()
    a.label('tank_gfx')
    a.db(0x7E, 0x7E, 0x18, 0x3F, 0x3F, 0x18, 0x7E, 0x7E)
    a.label('pips')
    a.db(0x00, 0x80, 0xA0, 0xA8, 0xAA, 0xEA, 0xFA, 0xFE)
    # 11 symmetric vertical bands of 16 lines each (176 lines total):
    a.label('wall_pf0')
    a.db(0xF0, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0xF0)
    a.label('wall_pf1')
    a.db(0xFF, 0x00, 0x00, 0x0C, 0x04, 0x00, 0x04, 0x0C, 0x00, 0x00, 0xFF)
    a.label('wall_pf2')
    a.db(0xFF, 0x00, 0x20, 0x20, 0x00, 0x80, 0x00, 0x20, 0x20, 0x00, 0xFF)

    return a.link_4k('start')


def main():
    out_dir = Path(__file__).resolve().parent.parent / 'default'
    out_dir.mkdir(parents=True, exist_ok=True)
    g = build_galaxy26()
    t = build_tankduel()
    (out_dir / 'GALAXY26.BIN').write_bytes(g)
    (out_dir / 'TANKDUEL.BIN').write_bytes(t)
    print(f"Generated GALAXY26.BIN ({len(g)} B) and TANKDUEL.BIN ({len(t)} B) in {out_dir}")


if __name__ == '__main__':
    main()
