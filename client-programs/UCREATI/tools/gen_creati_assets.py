#!/usr/bin/env python3
"""Compile creati_io_vm.c via vmcc and assemble:
  - Built-in 2 KiB VTech CreatiVision 6502 BIOS ($F800-$FFFF)
  - 3 real 6502 CreatiVision 8 KiB .ROM cartridges ($A000-$BFFF):
      1. CRINVADR.ROM — Sonic Invaders (TMS9918A 16-color shooter + SN76489)
      2. CRCHICKY.ROM — Crazy Chicky Maze (TMS9918A 16-color maze + SN76489)
      3. CRDUEL2P.ROM — Wizzard Duel [NET2P] (1P/2P TMS9918A air hockey + SN76489)
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
VMCC = REPO / "custom-firmware/tools/vmcc/vmcc.py"


class Asm6502:
    def __init__(self, base):
        self.base = base
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self):
        return self.base + len(self.buf)

    def label(self, name):
        self.labels[name] = self.pc

    def db(self, *bs):
        for b in bs:
            self.buf.append(b & 0xFF)

    def dw(self, v):
        self.db(v & 0xFF, (v >> 8) & 0xFF)

    def op(self, code): self.db(code)
    def op8(self, code, v): self.db(code, v)
    def op16(self, code, v):
        if isinstance(v, str):
            self.db(code, 0, 0)
            self.fixups.append((len(self.buf) - 2, "abs16", v))
        else:
            self.db(code, v & 0xFF, (v >> 8) & 0xFF)

    def br(self, code, lbl):
        self.db(code, 0)
        self.fixups.append((len(self.buf) - 1, "rel8", lbl))

    def lda_imm(self, v): self.op8(0xA9, v)
    def ldx_imm(self, v): self.op8(0xA2, v)
    def ldy_imm(self, v): self.op8(0xA0, v)
    def lda_zp(self, a):  self.op8(0xA5, a)
    def ldx_zp(self, a):  self.op8(0xA6, a)
    def ldy_zp(self, a):  self.op8(0xA4, a)
    def sta_zp(self, a):  self.op8(0x85, a)
    def stx_zp(self, a):  self.op8(0x86, a)
    def sty_zp(self, a):  self.op8(0x84, a)
    def inc_zp(self, a):  self.op8(0xE6, a)
    def dec_zp(self, a):  self.op8(0xC6, a)
    def lda_abs(self, a): self.op16(0xAD, a)
    def lda_abx(self, a): self.op16(0xBD, a)
    def sta_abs(self, a): self.op16(0x8D, a)
    def sta_abx(self, a): self.op16(0x9D, a)
    def adc_imm(self, v): self.op8(0x69, v)
    def adc_zp(self, a):  self.op8(0x65, a)
    def sbc_imm(self, v): self.op8(0xE9, v)
    def sbc_zp(self, a):  self.op8(0xE5, a)
    def cmp_imm(self, v): self.op8(0xC9, v)
    def cmp_zp(self, a):  self.op8(0xC5, a)
    def cpx_imm(self, v): self.op8(0xE0, v)
    def cpy_imm(self, v): self.op8(0xC0, v)
    def and_imm(self, v): self.op8(0x29, v)
    def ora_imm(self, v): self.op8(0x09, v)
    def eor_imm(self, v): self.op8(0x49, v)
    def clc(self): self.op(0x18)
    def sec(self): self.op(0x38)
    def sei(self): self.op(0x78)
    def cli(self): self.op(0x58)
    def cld(self): self.op(0xD8)
    def inx(self): self.op(0xE8)
    def dex(self): self.op(0xCA)
    def iny(self): self.op(0xC8)
    def dey(self): self.op(0x88)
    def tax(self): self.op(0xAA)
    def txa(self): self.op(0x8A)
    def tay(self): self.op(0xA8)
    def tya(self): self.op(0x98)
    def txs(self): self.op(0x9A)
    def asl_a(self): self.op(0x0A)
    def lsr_a(self): self.op(0x4A)
    def pha(self): self.op(0x48)
    def pla(self): self.op(0x68)
    def jsr(self, a): self.op16(0x20, a)
    def jmp(self, a): self.op16(0x4C, a)
    def jmp_ind(self, a): self.op16(0x6C, a)
    def rts(self): self.op(0x60)
    def rti(self): self.op(0x40)
    def beq(self, l): self.br(0xF0, l)
    def bne(self, l): self.br(0xD0, l)
    def bcc(self, l): self.br(0x90, l)
    def bcs(self, l): self.br(0xB0, l)
    def bmi(self, l): self.br(0x30, l)
    def bpl(self, l): self.br(0x10, l)

    def finish(self, size, vectors=None):
        for off, kind, lbl in self.fixups:
            tgt = self.labels[lbl]
            if kind == "abs16":
                self.buf[off] = tgt & 0xFF
                self.buf[off + 1] = (tgt >> 8) & 0xFF
            elif kind == "rel8":
                d = tgt - (self.base + off + 1)
                assert -128 <= d <= 127, f"Branch {lbl} out of range: {d}"
                self.buf[off] = d & 0xFF
        assert len(self.buf) <= size - 6
        out = bytearray(self.buf) + bytearray([0xFF] * (size - len(self.buf)))
        if vectors:
            nmi, rst, irq = vectors
            for idx, v in enumerate((nmi, rst, irq)):
                val = self.labels[v] if isinstance(v, str) else v
                p = size - 6 + idx * 2
                out[p] = val & 0xFF
                out[p + 1] = (val >> 8) & 0xFF
        return bytes(out)


def build_bios():
    """Built-in 2 KiB VTech CreatiVision 6502 BIOS ($F800-$FFFF):
    Initializes 6821 PIA, silences SN76489, clears zero-page, and jumps through cart $BFFC."""
    a = Asm6502(0xF800)
    a.label("reset")
    a.sei(); a.cld()
    a.ldx_imm(0xFF); a.txs()
    # Configure 6821 PIA: Port A = output (joy select), Port B = input/output
    a.lda_imm(0x00); a.sta_abs(0x1001); a.sta_abs(0x1003)
    a.lda_imm(0xFF); a.sta_abs(0x1000); a.sta_abs(0x1002)
    a.lda_imm(0x04); a.sta_abs(0x1001); a.sta_abs(0x1003)
    # Silence SN76489
    for c in (0x9F, 0xBF, 0xDF, 0xFF):
        a.lda_imm(c); a.sta_abs(0x1002)
    a.jmp_ind(0xBFFC)

    a.label("irq")
    a.pha()
    a.lda_abs(0x2001)  # Ack TMS9918A VBlank
    a.inc_zp(0x00)     # Tick frame counter at $00
    a.pla()
    a.rti()

    a.label("nmi")
    a.rti()
    return a.finish(2048, ("nmi", "reset", "irq"))


def emit_vdp_helpers(a: Asm6502):
    """Common 6502 TMS9918A + SN76489 subroutines for CreatiVision carts."""
    # vdp_reg(A=val, X=reg)
    a.label("vdp_reg")
    a.sta_abs(0x3001)
    a.txa(); a.ora_imm(0x80); a.sta_abs(0x3001)
    a.rts()

    # vdp_set_wr(A=lo, X=hi)
    a.label("vdp_wr")
    a.sta_abs(0x3001)
    a.txa(); a.ora_imm(0x40); a.sta_abs(0x3001)
    a.rts()

    # vdp_init: Graphics I, Name=$1800, Color=$2000, Pattern=$0000, SAT=$1B00, SPT=$3800
    a.label("vdp_init")
    for r, v in ((0, 0x00), (1, 0xE2), (2, 0x06), (3, 0x80), (4, 0x00), (5, 0x36), (6, 0x07), (7, 0x01)):
        a.lda_imm(v); a.ldx_imm(r); a.jsr("vdp_reg")
    # Clear name table ($1800..$1AFF = 768 bytes) to space (0)
    a.lda_imm(0x00); a.ldx_imm(0x18); a.jsr("vdp_wr")
    a.ldy_imm(3); a.ldx_imm(0); a.lda_imm(0)
    a.label("clr_nt")
    a.sta_abs(0x3000); a.dex(); a.bne("clr_nt"); a.dey(); a.bne("clr_nt")
    # Upload rich 8x8 tiles (0..15) into Pattern Table ($0000) & Sprite Table ($3800)
    a.lda_imm(0x00); a.ldx_imm(0x00); a.jsr("vdp_wr")
    a.ldx_imm(0)
    a.label("ld_pat")
    a.lda_abx("tile_data"); a.sta_abs(0x3000); a.inx(); a.cpx_imm(128); a.bne("ld_pat")
    # Sprite patterns ($3800..$387F)
    a.lda_imm(0x00); a.ldx_imm(0x38); a.jsr("vdp_wr")
    a.ldx_imm(0)
    a.label("ld_spt")
    a.lda_abx("tile_data"); a.sta_abs(0x3000); a.inx(); a.cpx_imm(128); a.bne("ld_spt")
    # Color table ($2000..$201F): vibrant 16-color TMS9918A pairings
    a.lda_imm(0x00); a.ldx_imm(0x20); a.jsr("vdp_wr")
    for c in (0xF1, 0xB1, 0x71, 0x61, 0x31, 0xD1, 0xA1, 0x51):
        a.lda_imm(c); a.sta_abs(0x3000)
    a.rts()

    # wait_vsync: waits for IRQ frame counter $00 to increment
    a.label("wait_v")
    a.lda_zp(0x00)
    a.label("wv_lp")
    a.cmp_zp(0x00); a.beq("wv_lp")
    a.rts()

    # read_p1 -> A (active-high)
    a.label("read_p1")
    a.lda_imm(0xFE); a.sta_abs(0x1000)
    a.lda_abs(0x1002); a.eor_imm(0xFF)
    a.rts()

    # read_p2 -> A (active-high)
    a.label("read_p2")
    a.lda_imm(0xFD); a.sta_abs(0x1000)
    a.lda_abs(0x1002); a.eor_imm(0xFF)
    a.rts()

    # psg_beep(A=period_lo, X=period_hi, Y=vol 0..15)
    a.label("psg_ch0")
    a.and_imm(0x0F); a.ora_imm(0x80); a.sta_abs(0x1002)
    a.txa(); a.and_imm(0x3F); a.sta_abs(0x1002)
    a.tya(); a.and_imm(0x0F); a.ora_imm(0x90); a.sta_abs(0x1002)
    a.rts()

    a.label("tile_data")
    # 16 crisp 8x8 tiles (128 bytes):
    tiles = [
        [0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00], # 0: space
        [0xFF,0x81,0xBD,0xA5,0xA5,0xBD,0x81,0xFF], # 1: neon wall brick
        [0x18,0x3C,0x7E,0xFF,0xFF,0xDB,0x24,0x42], # 2: player ship
        [0x3C,0x7E,0xDB,0xFF,0xFF,0x5A,0x81,0x42], # 3: alien invader
        [0x18,0x18,0x18,0x18,0x18,0x18,0x00,0x00], # 4: laser bolt
        [0x3C,0x7E,0xFF,0xFF,0xFF,0xFF,0x7E,0x3C], # 5: ball / egg
        [0x7E,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x7E], # 6: solid shield / paddle
        [0x00,0x18,0x3C,0x3C,0x18,0x00,0x00,0x00], # 7: star / dot
        [0x3C,0x66,0x7E,0xDB,0xFF,0x7E,0x24,0x66], # 8: chicky hero
        [0x42,0xE7,0xFF,0xDB,0xFF,0x7E,0x3C,0x24], # 9: fox enemy
        [0xAA,0x55,0xAA,0x55,0xAA,0x55,0xAA,0x55], # 10: checker floor
        [0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00], # 11: center net
        [0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF], # 12: solid block
        [0x7E,0x66,0x66,0x66,0x66,0x66,0x7E,0x00], # 13: HUD bar
        [0x81,0x42,0x24,0x18,0x18,0x24,0x42,0x81], # 14: explosion
        [0xFF,0x00,0xFF,0x00,0xFF,0x00,0xFF,0x00], # 15: stripe
    ]
    for t in tiles:
        a.db(*t)


def build_crinvadr():
    """CRINVADR.ROM: Sonic Invaders (real 6502 TMS9918A shooter + SN76489!)."""
    a = Asm6502(0xA000)
    a.label("start")
    a.jsr("vdp_init")
    # Draw colorful starfield + top border + shields into Name Table ($1800)
    a.lda_imm(0x00); a.ldx_imm(0x18); a.jsr("vdp_wr")
    a.ldx_imm(32); a.lda_imm(1)
    a.label("top_b"); a.sta_abs(0x3000); a.dex(); a.bne("top_b")
    # Shields on row 19 ($1800 + 19*32 = $1A60)
    a.lda_imm(0x60); a.ldx_imm(0x1A); a.jsr("vdp_wr")
    a.ldx_imm(0)
    a.label("sh_lp")
    a.txa(); a.and_imm(7); a.cmp_imm(3); a.bcs("sh_sp")
    a.lda_imm(6); a.jmp("sh_wr")
    a.label("sh_sp"); a.lda_imm(0)
    a.label("sh_wr"); a.sta_abs(0x3000); a.inx(); a.cpx_imm(32); a.bne("sh_lp")

    # Init vars: $10=ship_x, $11=shot_y (0=off), $12=shot_x, $13=al_x, $14=al_dir, $15=al_y, $16=snd_tmr
    a.lda_imm(120); a.sta_zp(0x10)
    a.lda_imm(0);   a.sta_zp(0x11)
    a.lda_imm(24);  a.sta_zp(0x13)
    a.lda_imm(1);   a.sta_zp(0x14)
    a.lda_imm(32);  a.sta_zp(0x15)
    a.lda_imm(12);  a.sta_zp(0x16)
    a.lda_imm(4); a.ldx_imm(12); a.ldy_imm(3); a.jsr("psg_ch0")
    a.cli()

    a.label("loop")
    a.jsr("wait_v")
    a.jsr("read_p1"); a.sta_zp(0x18)
    # Left (b2) / Right (b3)
    a.and_imm(0x04); a.beq("no_l")
    a.lda_zp(0x10); a.cmp_imm(12); a.bcc("no_l"); a.sec(); a.sbc_imm(3); a.sta_zp(0x10)
    a.label("no_l")
    a.lda_zp(0x18); a.and_imm(0x08); a.beq("no_r")
    a.lda_zp(0x10); a.cmp_imm(232); a.bcs("no_r"); a.clc(); a.adc_imm(3); a.sta_zp(0x10)
    a.label("no_r")
    # Fire (b4)
    a.lda_zp(0x18); a.and_imm(0x10); a.beq("step_sh")
    a.lda_zp(0x11); a.bne("step_sh")
    a.lda_imm(164); a.sta_zp(0x11)
    a.lda_zp(0x10); a.sta_zp(0x12)
    a.lda_imm(6); a.ldx_imm(5); a.ldy_imm(2); a.jsr("psg_ch0")
    a.lda_imm(8); a.sta_zp(0x16)

    a.label("step_sh")
    a.lda_zp(0x11); a.beq("step_al")
    a.sec(); a.sbc_imm(6); a.sta_zp(0x11)
    a.cmp_imm(16); a.bcs("step_al")
    a.lda_imm(0); a.sta_zp(0x11)

    a.label("step_al")
    a.lda_zp(0x14); a.beq("al_left")
    a.lda_zp(0x13); a.clc(); a.adc_imm(2); a.sta_zp(0x13)
    a.cmp_imm(96); a.bcc("snd_dec")
    a.lda_imm(0); a.sta_zp(0x14); a.jmp("snd_dec")
    a.label("al_left")
    a.lda_zp(0x13); a.sec(); a.sbc_imm(2); a.sta_zp(0x13)
    a.cmp_imm(12); a.bcs("snd_dec")
    a.lda_imm(1); a.sta_zp(0x14)

    a.label("snd_dec")
    a.lda_zp(0x16); a.beq("sat_wr")
    a.dec_zp(0x16); a.bne("sat_wr")
    a.lda_imm(0x9F); a.sta_abs(0x1002)

    # Write TMS9918A Sprite Attribute Table ($1B00): player + shot + 6 colorful invaders!
    a.label("sat_wr")
    a.lda_imm(0x00); a.ldx_imm(0x1B); a.jsr("vdp_wr")
    # Spr 0: player ship (cyan 7)
    a.lda_imm(170); a.sta_abs(0x3000)
    a.lda_zp(0x10); a.sta_abs(0x3000)
    a.lda_imm(2);   a.sta_abs(0x3000)
    a.lda_imm(7);   a.sta_abs(0x3000)
    # Spr 1: laser (yellow 11)
    a.lda_zp(0x11); a.bne("sh_vis"); a.lda_imm(210)
    a.label("sh_vis"); a.sta_abs(0x3000)
    a.lda_zp(0x12); a.sta_abs(0x3000)
    a.lda_imm(4);   a.sta_abs(0x3000)
    a.lda_imm(11);  a.sta_abs(0x3000)
    # Spr 2..7: 6 invaders in 2 rows
    a.ldx_imm(0)
    a.label("inv_lp")
    a.txa(); a.and_imm(1); a.beq("ir0"); a.lda_imm(64); a.jmp("iy_ok")
    a.label("ir0"); a.lda_imm(36)
    a.label("iy_ok"); a.sta_abs(0x3000)
    a.txa(); a.asl_a(); a.asl_a(); a.asl_a(); a.asl_a(); a.clc(); a.adc_zp(0x13); a.sta_abs(0x3000)
    a.lda_imm(3); a.sta_abs(0x3000)
    a.txa(); a.and_imm(3); a.clc(); a.adc_imm(8); a.sta_abs(0x3000) # colors 8..11
    a.inx(); a.cpx_imm(6); a.bne("inv_lp")
    a.lda_imm(0xD0); a.sta_abs(0x3000)
    a.jmp("loop")

    emit_vdp_helpers(a)
    return a.finish(8192, ("start", "start", "start"))


def build_crchicky():
    """CRCHICKY.ROM: Crazy Chicky Maze (16-color TMS9918A maze chaser + SN76489!)."""
    a = Asm6502(0xA000)
    a.label("start")
    a.jsr("vdp_init")
    # Draw colorful maze border + egg pellets
    for row in (0, 23):
        addr = 0x1800 + row * 32
        a.lda_imm(addr & 0xFF); a.ldx_imm(addr >> 8); a.jsr("vdp_wr")
        a.ldx_imm(32); a.lda_imm(1)
        a.label(f"mb{row}"); a.sta_abs(0x3000); a.dex(); a.bne(f"mb{row}")
    for row in (6, 12, 18):
        addr = 0x1800 + row * 32 + 4
        a.lda_imm(addr & 0xFF); a.ldx_imm(addr >> 8); a.jsr("vdp_wr")
        a.ldx_imm(24); a.lda_imm(5)
        a.label(f"eg{row}"); a.sta_abs(0x3000); a.dex(); a.bne(f"eg{row}")

    a.lda_imm(120); a.sta_zp(0x10) # px
    a.lda_imm(96);  a.sta_zp(0x11) # py
    a.lda_imm(40);  a.sta_zp(0x12) # fox x
    a.lda_imm(48);  a.sta_zp(0x13) # fox y
    a.lda_imm(10);  a.sta_zp(0x14) # snd
    a.lda_imm(8); a.ldx_imm(9); a.ldy_imm(3); a.jsr("psg_ch0")
    a.cli()

    a.label("loop")
    a.jsr("wait_v")
    a.jsr("read_p1"); a.sta_zp(0x18)
    a.and_imm(0x04); a.beq("c_r"); a.dec_zp(0x10); a.dec_zp(0x10)
    a.label("c_r"); a.lda_zp(0x18); a.and_imm(0x08); a.beq("c_u"); a.inc_zp(0x10); a.inc_zp(0x10)
    a.label("c_u"); a.lda_zp(0x18); a.and_imm(0x01); a.beq("c_d"); a.dec_zp(0x11); a.dec_zp(0x11)
    a.label("c_d"); a.lda_zp(0x18); a.and_imm(0x02); a.beq("c_fox"); a.inc_zp(0x11); a.inc_zp(0x11)

    # Fox patrols toward player
    a.label("c_fox")
    a.lda_zp(0x12); a.cmp_zp(0x10); a.bcc("fx_p"); a.dec_zp(0x12); a.jmp("fy_c")
    a.label("fx_p"); a.inc_zp(0x12)
    a.label("fy_c")
    a.lda_zp(0x13); a.cmp_zp(0x11); a.bcc("fy_p"); a.dec_zp(0x13); a.jmp("csnd")
    a.label("fy_p"); a.inc_zp(0x13)

    a.label("csnd")
    a.lda_zp(0x14); a.beq("csat"); a.dec_zp(0x14); a.bne("csat")
    a.lda_imm(0x9F); a.sta_abs(0x1002)

    a.label("csat")
    a.lda_imm(0x00); a.ldx_imm(0x1B); a.jsr("vdp_wr")
    # Chicky (yellow 11)
    a.lda_zp(0x11); a.sta_abs(0x3000)
    a.lda_zp(0x10); a.sta_abs(0x3000)
    a.lda_imm(8);   a.sta_abs(0x3000)
    a.lda_imm(11);  a.sta_abs(0x3000)
    # Fox (red 8)
    a.lda_zp(0x13); a.sta_abs(0x3000)
    a.lda_zp(0x12); a.sta_abs(0x3000)
    a.lda_imm(9);   a.sta_abs(0x3000)
    a.lda_imm(8);   a.sta_abs(0x3000)
    a.lda_imm(0xD0); a.sta_abs(0x3000)
    a.jmp("loop")

    emit_vdp_helpers(a)
    return a.finish(8192, ("start", "start", "start"))


def build_crduel2p():
    """CRDUEL2P.ROM: Wizzard Duel [NET2P] — 1P/2P TMS9918A Pong + SN76489!"""
    a = Asm6502(0xA000)
    a.label("start")
    a.jsr("vdp_init")
    # Top/bottom rink walls + center net
    for row in (0, 23):
        addr = 0x1800 + row * 32
        a.lda_imm(addr & 0xFF); a.ldx_imm(addr >> 8); a.jsr("vdp_wr")
        a.ldx_imm(32); a.lda_imm(1)
        a.label(f"db{row}"); a.sta_abs(0x3000); a.dex(); a.bne(f"db{row}")
    for row in range(2, 22, 2):
        addr = 0x1800 + row * 32 + 16
        a.lda_imm(addr & 0xFF); a.ldx_imm(addr >> 8); a.jsr("vdp_wr")
        a.lda_imm(11); a.sta_abs(0x3000)

    a.lda_imm(88);  a.sta_zp(0x10) # p1 y
    a.lda_imm(88);  a.sta_zp(0x11) # p2 y
    a.lda_imm(124); a.sta_zp(0x12) # bx
    a.lda_imm(96);  a.sta_zp(0x13) # by
    a.lda_imm(3);   a.sta_zp(0x14) # dx
    a.lda_imm(2);   a.sta_zp(0x15) # dy
    a.lda_imm(0);   a.sta_zp(0x16) # p2 human
    a.lda_imm(10);  a.sta_zp(0x17) # snd
    a.lda_imm(5); a.ldx_imm(7); a.ldy_imm(3); a.jsr("psg_ch0")
    a.cli()

    a.label("loop")
    a.jsr("wait_v")
    a.jsr("read_p1"); a.sta_zp(0x18)
    a.and_imm(0x01); a.beq("p1d"); a.lda_zp(0x10); a.cmp_imm(16); a.bcc("p1d"); a.sec(); a.sbc_imm(3); a.sta_zp(0x10)
    a.label("p1d"); a.lda_zp(0x18); a.and_imm(0x02); a.beq("p2c"); a.lda_zp(0x10); a.cmp_imm(164); a.bcs("p2c"); a.clc(); a.adc_imm(3); a.sta_zp(0x10)

    a.label("p2c")
    a.jsr("read_p2"); a.sta_zp(0x19); a.beq("p2ai")
    a.lda_imm(1); a.sta_zp(0x16)
    a.lda_zp(0x19); a.and_imm(0x01); a.beq("p2d"); a.dec_zp(0x11); a.dec_zp(0x11); a.dec_zp(0x11)
    a.label("p2d"); a.lda_zp(0x19); a.and_imm(0x02); a.beq("bstep"); a.inc_zp(0x11); a.inc_zp(0x11); a.inc_zp(0x11)
    a.jmp("bstep")
    a.label("p2ai")
    a.lda_zp(0x16); a.bne("bstep")
    a.lda_zp(0x13); a.sta_zp(0x11)

    a.label("bstep")
    a.lda_zp(0x12); a.clc(); a.adc_zp(0x14); a.sta_zp(0x12)
    a.cmp_imm(24); a.bcs("br_chk")
    a.lda_imm(3); a.sta_zp(0x14)
    a.lda_imm(4); a.ldx_imm(6); a.ldy_imm(2); a.jsr("psg_ch0"); a.lda_imm(6); a.sta_zp(0x17)
    a.label("br_chk")
    a.lda_zp(0x12); a.cmp_imm(224); a.bcc("by_st")
    a.lda_imm(253); a.sta_zp(0x14)
    a.lda_imm(8); a.ldx_imm(8); a.ldy_imm(2); a.jsr("psg_ch0"); a.lda_imm(6); a.sta_zp(0x17)
    a.label("by_st")
    a.lda_zp(0x13); a.clc(); a.adc_zp(0x15); a.sta_zp(0x13)
    a.cmp_imm(16); a.bcs("by_b"); a.lda_imm(2); a.sta_zp(0x15)
    a.label("by_b")
    a.lda_zp(0x13); a.cmp_imm(172); a.bcc("dsnd"); a.lda_imm(254); a.sta_zp(0x15)

    a.label("dsnd")
    a.lda_zp(0x17); a.beq("dsat"); a.dec_zp(0x17); a.bne("dsat")
    a.lda_imm(0x9F); a.sta_abs(0x1002)

    a.label("dsat")
    a.lda_imm(0x00); a.ldx_imm(0x1B); a.jsr("vdp_wr")
    # P1 paddle (cyan 7)
    a.lda_zp(0x10); a.sta_abs(0x3000); a.lda_imm(16); a.sta_abs(0x3000); a.lda_imm(6); a.sta_abs(0x3000); a.lda_imm(7); a.sta_abs(0x3000)
    # P2 paddle (green 3)
    a.lda_zp(0x11); a.sta_abs(0x3000); a.lda_imm(232); a.sta_abs(0x3000); a.lda_imm(6); a.sta_abs(0x3000); a.lda_imm(3); a.sta_abs(0x3000)
    # Ball (white 15)
    a.lda_zp(0x13); a.sta_abs(0x3000); a.lda_zp(0x12); a.sta_abs(0x3000); a.lda_imm(5); a.sta_abs(0x3000); a.lda_imm(15); a.sta_abs(0x3000)
    a.lda_imm(0xD0); a.sta_abs(0x3000)
    a.jmp("loop")

    emit_vdp_helpers(a)
    return a.finish(8192, ("start", "start", "start"))


def main():
    out_prefix = ROOT / "creati_io_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(ROOT / "creati_io_vm.c"),
         "-o", str(out_prefix), "--prefix", "CREATI_IO_VM"],
        check=True,
    )
    code_b = (ROOT / "creati_io_vm_gen.code.bin").read_bytes()
    data_b = (ROOT / "creati_io_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "creati_io_vm_gen.h").read_text()
    bios_b = build_bios()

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
        "/* Auto-generated by tools/gen_creati_assets.py — DO NOT EDIT */\n"
        "#pragma once\n"
        "#include <stdint.h>\n"
        "#ifdef __AVR__\n#include <avr/pgmspace.h>\n#elif !defined(PROGMEM)\n#define PROGMEM\n#endif\n\n"
        + hdr_in
        + f"\n#define CREATI_IO_VM_DATA_INIT_OFF {init_off}u\n"
        + f"#define CREATI_IO_VM_DATA_INIT_LEN {len(init_slice)}u\n\n"
        + c_arr("creati_io_vm_code", code_b) + "\n\n"
        + c_arr("creati_io_vm_data_init", init_slice) + "\n\n"
        + c_arr("creati_builtin_bios", bios_b) + "\n"
    )
    (ROOT / "creati_io_vm_gen.h").write_text(out_h)
    for tmp in (ROOT / "creati_io_vm_gen.code.bin", ROOT / "creati_io_vm_gen.data.bin"):
        if tmp.exists():
            tmp.unlink()

    tot = len(code_b) + len(data_b)
    print(f"Generated creati_io_vm_gen.h: code={len(code_b)} B, data={len(data_b)} B, bios={len(bios_b)} B, arena={tot} B / 30720 B")
    assert tot <= 30720, f"Arena overflow: {tot}"

    ddir = ROOT / "default"
    ddir.mkdir(exist_ok=True)
    for fn, builder in (
        ("CRINVADR.ROM", build_crinvadr),
        ("CRCHICKY.ROM", build_crchicky),
        ("CRDUEL2P.ROM", build_crduel2p),
    ):
        rom = builder()
        (ddir / fn).write_bytes(rom)
        print(f"Generated default/{fn}: {len(rom)} B")


if __name__ == "__main__":
    main()
