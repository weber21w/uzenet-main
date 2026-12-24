#!/usr/bin/env python3
"""
Generate 3 authentic Sega SG-1000 (.SG) Z80 + TMS9918A Graphics II + SN76489 games:
  - default/SGFLICK.SG : SG-1000 Flick-Dash (platformer + hero bird + chicks + cats)
  - default/SGJACK.SG  : Star Jacker SG     (vertical arcade space shooter + wingmen)
  - default/SGDUEL.SG  : Sega Duel 2P       (2P UzeNet lockstep + Solo AI Star Arena)

All 3 run on genuine Sega SG-1000 hardware:
  - Z80A @ 3.579545 MHz, ROM at $0000, RAM at $C000
  - TMS9918A VDP at ports $BE (data) / $BF (ctrl/status), IM 1 VBlank INT ($0038)
  - TI SN76489 PSG at port $7F
  - Joysticks at ports $DC (P1 + P2 U/D) and $DD (P2 L/R/B1/B2), active-low
"""
import os
import struct

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "default")


class Z80Asm:
    """Compact, exact Z80 macro assembler for SG-1000 cartridges."""

    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (offset, kind, label) kind in ('abs16', 'rel8')

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        assert name not in self.labels, f"Duplicate label {name}"
        self.labels[name] = self.pc

    def org_pad(self, target_pc, fill=0x00):
        assert target_pc >= self.pc, f"org_pad backwards: {hex(target_pc)} < {hex(self.pc)}"
        self.buf.extend([fill] * (target_pc - self.pc))

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            elif isinstance(v, str):
                self.buf.extend(v.encode("ascii"))
            else:
                self.buf.append(v & 0xFF)

    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((len(self.buf), "abs16", v))
                self.buf.extend(b"\x00\x00")
            else:
                self.buf.extend(struct.pack("<H", v & 0xFFFF))

    def _u16(self, v):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), "abs16", v))
            self.buf.extend(b"\x00\x00")
        else:
            self.buf.extend(struct.pack("<H", v & 0xFFFF))

    def _rel(self, lbl):
        self.fixups.append((len(self.buf), "rel8", lbl))
        self.buf.append(0)

    # ---- Control & Misc ----
    def nop(self):   self.db(0x00)
    def di(self):    self.db(0xF3)
    def ei(self):    self.db(0xFB)
    def halt(self):  self.db(0x76)
    def im1(self):   self.db(0xED, 0x56)
    def ret(self):   self.db(0xC9)
    def reti(self):  self.db(0xED, 0x4D)
    def retn(self):  self.db(0xED, 0x45)
    def ret_z(self): self.db(0xC8)
    def ret_nz(self): self.db(0xC0)
    def ret_c(self): self.db(0xD8)
    def ret_nc(self): self.db(0xD0)
    def exx(self):   self.db(0xD9)
    def ex_de_hl(self): self.db(0xEB)
    def ldir(self):  self.db(0xED, 0xB0)
    def cpl(self):   self.db(0x2F)
    def scf(self):   self.db(0x37)
    def ccf(self):   self.db(0x3F)

    # ---- Jumps / Calls / Branches ----
    def jp(self, t):    self.db(0xC3); self._u16(t)
    def jp_z(self, t):  self.db(0xCA); self._u16(t)
    def jp_nz(self, t): self.db(0xC2); self._u16(t)
    def jp_c(self, t):  self.db(0xDA); self._u16(t)
    def jp_nc(self, t): self.db(0xD2); self._u16(t)
    def jr(self, l):    self.db(0x18); self._rel(l)
    def jr_z(self, l):  self.db(0x28); self._rel(l)
    def jr_nz(self, l): self.db(0x20); self._rel(l)
    def jr_c(self, l):  self.db(0x38); self._rel(l)
    def jr_nc(self, l): self.db(0x30); self._rel(l)
    def djnz(self, l):  self.db(0x10); self._rel(l)
    def call(self, t):  self.db(0xCD); self._u16(t)
    def call_z(self, t):  self.db(0xCC); self._u16(t)
    def call_nz(self, t): self.db(0xC4); self._u16(t)
    def call_c(self, t):  self.db(0xDC); self._u16(t)
    def call_nc(self, t): self.db(0xD4); self._u16(t)

    # ---- Stack ----
    def push_af(self): self.db(0xF5)
    def push_bc(self): self.db(0xC5)
    def push_de(self): self.db(0xD5)
    def push_hl(self): self.db(0xE5)
    def pop_af(self):  self.db(0xF1)
    def pop_bc(self):  self.db(0xC1)
    def pop_de(self):  self.db(0xD1)
    def pop_hl(self):  self.db(0xE1)

    # ---- 8-bit Loads ----
    _R = {"B": 0, "C": 1, "D": 2, "E": 3, "H": 4, "L": 5, "(HL)": 6, "A": 7}

    def ld_r_r(self, dst, src):
        self.db(0x40 | (self._R[dst] << 3) | self._R[src])

    def ld_r_n(self, dst, n):
        self.db(0x06 | (self._R[dst] << 3), n & 0xFF)

    def ld_a_mem(self, addr): self.db(0x3A); self._u16(addr)
    def ld_mem_a(self, addr): self.db(0x32); self._u16(addr)
    def ld_a_bc(self):        self.db(0x0A)
    def ld_a_de(self):        self.db(0x1A)
    def ld_de_a(self):        self.db(0x12)
    def ld_hl_mem(self, addr): self.db(0x2A); self._u16(addr)
    def ld_mem_hl(self, addr): self.db(0x22); self._u16(addr)

    # ---- 16-bit Loads ----
    def ld_bc_nn(self, nn): self.db(0x01); self._u16(nn)
    def ld_de_nn(self, nn): self.db(0x11); self._u16(nn)
    def ld_hl_nn(self, nn): self.db(0x21); self._u16(nn)
    def ld_sp_nn(self, nn): self.db(0x31); self._u16(nn)

    # ---- 8-bit ALU ----
    def add_a_r(self, r): self.db(0x80 | self._R[r])
    def add_a_n(self, n): self.db(0xC6, n & 0xFF)
    def sub_r(self, r):   self.db(0x90 | self._R[r])
    def sub_n(self, n):   self.db(0xD6, n & 0xFF)
    def and_r(self, r):   self.db(0xA0 | self._R[r])
    def and_n(self, n):   self.db(0xE6, n & 0xFF)
    def xor_r(self, r):   self.db(0xA8 | self._R[r])
    def xor_n(self, n):   self.db(0xEE, n & 0xFF)
    def or_r(self, r):    self.db(0xB0 | self._R[r])
    def or_n(self, n):    self.db(0xF6, n & 0xFF)
    def cp_r(self, r):    self.db(0xB8 | self._R[r])
    def cp_n(self, n):    self.db(0xFE, n & 0xFF)
    def inc_r(self, r):   self.db(0x04 | (self._R[r] << 3))
    def dec_r(self, r):   self.db(0x05 | (self._R[r] << 3))

    # ---- 16-bit ALU ----
    def inc_bc(self): self.db(0x03)
    def inc_de(self): self.db(0x13)
    def inc_hl(self): self.db(0x23)
    def dec_bc(self): self.db(0x0B)
    def dec_de(self): self.db(0x1B)
    def dec_hl(self): self.db(0x2B)
    def add_hl_bc(self): self.db(0x09)
    def add_hl_de(self): self.db(0x19)
    def add_hl_hl(self): self.db(0x29)

    # ---- Shifts / Bits ----
    def rlca(self): self.db(0x07)
    def rrca(self): self.db(0x0F)
    def rla(self):  self.db(0x17)
    def rra(self):  self.db(0x1F)
    def srl_a(self): self.db(0xCB, 0x3F)
    def sla_a(self): self.db(0xCB, 0x27)
    def bit_a(self, b): self.db(0xCB, 0x47 | ((b & 7) << 3))

    # ---- I/O ----
    def out_n_a(self, port): self.db(0xD3, port & 0xFF)
    def in_a_n(self, port):  self.db(0xDB, port & 0xFF)
    def outi(self):          self.db(0xED, 0xA3)

    def build(self, pad_to=4096):
        out = bytearray(self.buf)
        for off, kind, lbl in self.fixups:
            assert lbl in self.labels, f"Undefined label: {lbl}"
            target = self.labels[lbl]
            if kind == "abs16":
                struct.pack_into("<H", out, off, target)
            elif kind == "rel8":
                disp = target - (self.org + off + 1)
                assert -128 <= disp <= 127, f"Branch out of range to {lbl}: {disp}"
                out[off] = disp & 0xFF
        if pad_to and len(out) < pad_to:
            out.extend(b"\xFF" * (pad_to - len(out)))
        return bytes(out)


# =============================================================================
# Shared TMS9918A Graphics II Helpers + 8x8 Pixel Font + Sprite Helpers
# =============================================================================
# TMS9918A Graphics II VRAM layout (standard Sega SG-1000):
#   $0000-$17FF : Pattern Generator Table (3 x 2048 B banks: top/mid/bot thirds)
#   $1800-$1AFF : Name Table (32x24 = 768 B)
#   $1B00-$1B7F : Sprite Attribute Table (32 x 4 B: Y, X, Pattern, Color)
#   $2000-$37FF : Color Table (3 x 2048 B banks, 1 color byte per pattern row!)
#   $3800-$3FFF : Sprite Pattern Generator Table (2048 B = 64 x 16x16 sprites!)
#
# TMS9918A Colors:
#   0=Trans, 1=Black, 2=MedGreen, 3=LtGreen, 4=DkBlue, 5=LtBlue, 6=DkRed,
#   7=Cyan, 8=MedRed, 9=LtRed, 10=DkYellow, 11=LtYellow, 12=DkGreen,
#   13=Magenta, 14=Gray, 15=White

FONT_5X7 = {
    " ": [0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00],
    "0": [0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0x00],
    "1": [0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00],
    "2": [0x3C,0x66,0x06,0x1C,0x30,0x60,0x7E,0x00],
    "3": [0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00],
    "4": [0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0x00],
    "5": [0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00],
    "6": [0x3C,0x60,0x7C,0x66,0x66,0x66,0x3C,0x00],
    "7": [0x7E,0x06,0x0C,0x18,0x30,0x30,0x30,0x00],
    "8": [0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0x00],
    "9": [0x3C,0x66,0x66,0x3E,0x06,0x0C,0x38,0x00],
    "A": [0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0x00],
    "B": [0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00],
    "C": [0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00],
    "D": [0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00],
    "E": [0x7E,0x60,0x60,0x7C,0x60,0x60,0x7E,0x00],
    "F": [0x7E,0x60,0x60,0x7C,0x60,0x60,0x60,0x00],
    "G": [0x3C,0x66,0x60,0x6E,0x66,0x66,0x3E,0x00],
    "H": [0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00],
    "I": [0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00],
    "J": [0x1E,0x0C,0x0C,0x0C,0x6C,0x6C,0x38,0x00],
    "K": [0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00],
    "L": [0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00],
    "M": [0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00],
    "N": [0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00],
    "O": [0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00],
    "P": [0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00],
    "Q": [0x3C,0x66,0x66,0x66,0x6A,0x6C,0x36,0x00],
    "R": [0x7C,0x66,0x66,0x7C,0x6C,0x66,0x66,0x00],
    "S": [0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00],
    "T": [0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00],
    "U": [0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00],
    "V": [0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00],
    "W": [0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00],
    "X": [0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00],
    "Y": [0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00],
    "Z": [0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00],
    "-": [0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00],
    ":": [0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00],
    "!": [0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00],
}


def sprite16(rows_16):
    """Convert 16 strings of 16 chars ('#'=1, '.'=0) into 32-byte TMS9918A 16x16 sprite."""
    assert len(rows_16) == 16
    out = bytearray(32)
    # TMS9918A 16x16 order: Top-Left (0..7), Bot-Left (8..15), Top-Right (16..23), Bot-Right (24..31)
    for y in range(16):
        s = rows_16[y]
        assert len(s) == 16
        lo = 0
        hi = 0
        for x in range(8):
            if s[x] != ".":
                lo |= 0x80 >> x
            if s[x + 8] != ".":
                hi |= 0x80 >> x
        out[y] = lo
        out[16 + y] = hi
    return bytes(out)


def tile8(rows_8):
    """Convert 8 strings of 8 chars into 8-byte pattern."""
    assert len(rows_8) == 8
    out = bytearray(8)
    for y in range(8):
        s = rows_8[y]
        assert len(s) == 8
        b = 0
        for x in range(8):
            if s[x] != ".":
                b |= 0x80 >> x
        out[y] = b
    return bytes(out)


def emit_sg1000_preamble(a, ram_vblank_flag, ram_frame_cnt, ram_paused, init_label):
    """Emit $0000 reset, $0038 IM1 VBlank ISR, $0066 PAUSE NMI, and VDP/PSG helpers."""
    # $0000: Reset
    a.di()
    a.im1()
    a.ld_sp_nn(0xDFF0)
    a.jp(init_label)

    # $0038: Maskable INT (TMS9918A VBlank)
    a.org_pad(0x0038)
    a.push_af()
    a.in_a_n(0xBF)          # Clear VDP VBlank status & deassert INT
    a.ld_r_n("A", 1)
    a.ld_mem_a(ram_vblank_flag)
    a.ld_a_mem(ram_frame_cnt)
    a.inc_r("A")
    a.ld_mem_a(ram_frame_cnt)
    a.pop_af()
    a.ei()
    a.reti()

    # $0066: NMI (SG-1000 II PAUSE button toggles ram_paused)
    a.org_pad(0x0066)
    a.push_af()
    a.ld_a_mem(ram_paused)
    a.xor_n(1)
    a.ld_mem_a(ram_paused)
    a.pop_af()
    a.retn()

    # Helper: vdp_set_reg (B = reg 0..7, A = val)
    a.label("vdp_set_reg")
    a.out_n_a(0xBF)
    a.ld_r_r("A", "B")
    a.or_n(0x80)
    a.out_n_a(0xBF)
    a.ret()

    # Helper: vdp_set_waddr (HL = 14-bit VRAM address)
    a.label("vdp_set_waddr")
    a.ld_r_r("A", "L")
    a.out_n_a(0xBF)
    a.ld_r_r("A", "H")
    a.or_n(0x40)
    a.out_n_a(0xBF)
    a.ret()

    # Helper: vdp_copy (HL = src, DE = vram_dst, BC = len)
    a.label("vdp_copy")
    a.push_hl()
    a.ex_de_hl()
    a.call("vdp_set_waddr")
    a.pop_hl()
    a.label("vdp_copy_lp")
    a.ld_r_r("A", "(HL)")
    a.out_n_a(0xBE)
    a.inc_hl()
    a.dec_bc()
    a.ld_r_r("A", "B")
    a.or_r("C")
    a.jr_nz("vdp_copy_lp")
    a.ret()

    # Helper: vdp_fill (DE = vram_dst, BC = len, A = val)
    a.label("vdp_fill")
    a.push_af()
    a.ex_de_hl()
    a.call("vdp_set_waddr")
    a.pop_af()
    a.label("vdp_fill_lp")
    a.out_n_a(0xBE)
    a.dec_bc()
    a.push_af()
    a.ld_r_r("A", "B")
    a.or_r("C")
    a.jr_z("vdp_fill_dn")
    a.pop_af()
    a.jr("vdp_fill_lp")
    a.label("vdp_fill_dn")
    a.pop_af()
    a.ret()

    # Helper: psg_mute_all
    a.label("psg_mute_all")
    for b in (0x9F, 0xBF, 0xDF, 0xFF):
        a.ld_r_n("A", b)
        a.out_n_a(0x7F)
    a.ret()

    # Helper: wait_vblank (waits for VBlank ISR; skips frame while paused)
    a.label("wait_vblank")
    a.ld_a_mem(ram_vblank_flag)
    a.or_r("A")
    a.jr_nz("wait_vb_got")
    a.halt()
    a.jr("wait_vblank")
    a.label("wait_vb_got")
    a.xor_r("A")
    a.ld_mem_a(ram_vblank_flag)
    a.ld_a_mem(ram_paused)
    a.or_r("A")
    a.jr_nz("wait_vblank")
    a.ret()

    # Helper: vdp_init_gfx2 (A = backdrop color in R7)
    a.label("vdp_init_gfx2")
    a.push_af()
    # Clear all 16 KiB VRAM
    a.ld_de_nn(0x0000)
    a.ld_bc_nn(0x4000)
    a.xor_r("A")
    a.call("vdp_fill")
    # Set Graphics II registers (16x16 sprites, IRQ on, screen on)
    regs = [
        (0, 0x02),  # M3=1 (Graphics II)
        (1, 0xE2),  # 16K, Display ON, VBlank IRQ ON, 16x16 sprites (bit1=1)
        (2, 0x06),  # Name table = $1800
        (3, 0xFF),  # Color table = $2000 (full 3-bank 6 KiB)
        (4, 0x03),  # Pattern table = $0000 (full 3-bank 6 KiB)
        (5, 0x36),  # Sprite Attribute Table = $1B00
        (6, 0x07),  # Sprite Pattern Table = $3800
    ]
    for r, v in regs:
        a.ld_r_n("B", r)
        a.ld_r_n("A", v)
        a.call("vdp_set_reg")
    a.pop_af()
    a.ld_r_n("B", 7)
    a.call("vdp_set_reg")
    a.ret()

    # Helper: psg_tone (A = ch 0..2, HL = 10-bit divider, E = atten 0..15)
    a.label("psg_tone")
    a.rrca(); a.rrca(); a.rrca() # ch << 5
    a.and_n(0x60)
    a.or_n(0x80)
    a.ld_r_r("B", "A")
    a.ld_r_r("A", "L")
    a.and_n(0x0F)
    a.or_r("B")
    a.out_n_a(0x7F)
    # High 6 bits of divider: (H << 4) | (L >> 4)
    a.ld_r_r("A", "L")
    a.rrca(); a.rrca(); a.rrca(); a.rrca()
    a.and_n(0x0F)
    a.ld_r_r("C", "A")
    a.ld_r_r("A", "H")
    a.rlca(); a.rlca(); a.rlca(); a.rlca()
    a.and_n(0x30)
    a.or_r("C")
    a.out_n_a(0x7F)
    # Attenuation
    a.ld_r_r("A", "B")
    a.or_n(0x10)
    a.or_r("E")
    a.out_n_a(0x7F)
    a.ret()


def build_font_tiles(chars_str, fg, bg):
    """Build pattern bytes + color bytes for a list of tile characters."""
    pats = bytearray()
    cols = bytearray()
    cbyte = ((fg & 0xF) << 4) | (bg & 0xF)
    for ch in chars_str:
        pats.extend(FONT_5X7.get(ch, FONT_5X7[" "]))
        cols.extend([cbyte] * 8)
    return bytes(pats), bytes(cols)


# =============================================================================
# GAME 1: SGFLICK.SG ("SG-1000 FLICK-DASH")
# =============================================================================
def build_sgflick():
    a = Z80Asm(0x0000)
    # RAM layout ($C000+)
    RAM_VB      = 0xC000
    RAM_FRAME   = 0xC001
    RAM_PAUSED  = 0xC002
    RAM_PX      = 0xC004
    RAM_PY      = 0xC005
    RAM_PVY     = 0xC006  # signed vertical velocity (-4..+4)
    RAM_PGND    = 0xC007  # 1 if on ground
    RAM_PDIR    = 0xC008  # 0=right, 1=left
    RAM_SCORE   = 0xC009
    RAM_CARRY   = 0xC00A  # chicks following hero (0..3)
    RAM_SFX_T   = 0xC00B
    RAM_SFX_F   = 0xC00C
    RAM_NOISE_T = 0xC00D
    RAM_MUS_POS = 0xC00E
    # 3 chicks: [x, y, state(0=wild,1=follow,2=saved)]
    RAM_CHICKS  = 0xC010  # 3 * 3 = 9 bytes
    # 2 cats: [x, y, dir]
    RAM_CATS    = 0xC020  # 2 * 3 = 6 bytes
    # Sprite attribute shadow buffer (32 bytes = 8 sprites + terminator)
    RAM_SAT     = 0xC040

    emit_sg1000_preamble(a, RAM_VB, RAM_FRAME, RAM_PAUSED, "init")

    a.label("init")
    a.call("psg_mute_all")
    # Clear RAM $C000..$C0FF
    a.ld_hl_nn(0xC000)
    a.ld_de_nn(0xC001)
    a.ld_bc_nn(0x00FF)
    a.ld_r_n("(HL)", 0)
    a.ldir()

    # Init TMS9918A Graphics II with Dark Blue backdrop
    a.ld_r_n("A", 0xF4)
    a.call("vdp_init_gfx2")

    # Upload tile patterns & colors to all 3 Graphics II banks ($0000/$0800/$1000 and $2000/$2800/$3000)
    for bank in range(3):
        a.ld_hl_nn("tile_pats")
        a.ld_de_nn(bank * 0x0800)
        a.ld_bc_nn("tile_pats_len")
        a.call("vdp_copy")
        a.ld_hl_nn("tile_cols")
        a.ld_de_nn(0x2000 + bank * 0x0800)
        a.ld_bc_nn("tile_pats_len")
        a.call("vdp_copy")

    # Upload 16x16 sprite patterns to $3800
    a.ld_hl_nn("spr_pats")
    a.ld_de_nn(0x3800)
    a.ld_bc_nn("spr_pats_len")
    a.call("vdp_copy")

    # Upload 32x24 name table to $1800
    a.ld_hl_nn("nametable")
    a.ld_de_nn(0x1800)
    a.ld_bc_nn(768)
    a.call("vdp_copy")

    # Initialize player, chicks, cats
    a.call("reset_stage")
    a.ei()

    # ---- Main 60 Hz Game Loop ----
    a.label("main_loop")
    a.call("wait_vblank")

    # Copy SAT shadow buffer to VRAM $1B00 during VBlank
    a.ld_hl_nn(RAM_SAT)
    a.ld_de_nn(0x1B00)
    a.ld_bc_nn(36)
    a.call("vdp_copy")

    # Update score pips in HUD row 0 cols 22..30
    a.call("draw_hud_score")

    # Read SG-1000 Port $DC (active-low: b0=U, b1=D, b2=L, b3=R, b4=B1, b5=B2)
    a.in_a_n(0xDC)
    a.cpl()
    a.ld_r_r("D", "A")  # D = active-high buttons

    # Horizontal movement (2 px/frame)
    a.ld_a_mem(RAM_PX)
    a.ld_r_r("B", "A")
    a.ld_r_r("A", "D")
    a.bit_a(2) # Left
    a.jr_z("no_left")
    a.ld_r_r("A", "B")
    a.sub_n(2)
    a.cp_n(8)
    a.jr_nc("left_ok")
    a.ld_r_n("A", 232) # wrap
    a.label("left_ok")
    a.ld_r_r("B", "A")
    a.ld_r_n("A", 1)
    a.ld_mem_a(RAM_PDIR)
    a.label("no_left")

    a.ld_r_r("A", "D")
    a.bit_a(3) # Right
    a.jr_z("no_right")
    a.ld_r_r("A", "B")
    a.add_a_n(2)
    a.cp_n(234)
    a.jr_c("right_ok")
    a.ld_r_n("A", 8)
    a.label("right_ok")
    a.ld_r_r("B", "A")
    a.xor_r("A")
    a.ld_mem_a(RAM_PDIR)
    a.label("no_right")
    a.ld_r_r("A", "B")
    a.ld_mem_a(RAM_PX)

    # Jump trigger (Up or Button 1 while grounded)
    a.ld_a_mem(RAM_PGND)
    a.or_r("A")
    a.jr_z("no_jump")
    a.ld_r_r("A", "D")
    a.and_n(0x11) # Up (0x01) or B1 (0x10)
    a.jr_z("no_jump")
    a.ld_r_n("A", 0xFC) # -4 px/frame jump velocity
    a.ld_mem_a(RAM_PVY)
    a.xor_r("A")
    a.ld_mem_a(RAM_PGND)
    a.ld_r_n("A", 8)
    a.ld_mem_a(RAM_SFX_T)
    a.ld_r_n("A", 90)
    a.ld_mem_a(RAM_SFX_F)
    a.label("no_jump")

    # Apply gravity every 3rd frame
    a.ld_a_mem(RAM_FRAME)
    a.and_n(3)
    a.jr_nz("skip_grav")
    a.ld_a_mem(RAM_PVY)
    a.cp_n(4)
    a.jr_z("skip_grav")
    a.inc_r("A")
    a.ld_mem_a(RAM_PVY)
    a.label("skip_grav")

    # Apply vertical velocity to PY
    a.ld_a_mem(RAM_PVY)
    a.ld_r_r("C", "A")
    a.ld_a_mem(RAM_PY)
    a.add_a_r("C")
    # Clamp ceiling at Y=24
    a.cp_n(24)
    a.jr_nc("ceil_ok")
    a.ld_r_n("A", 24)
    a.label("ceil_ok")
    a.ld_r_r("E", "A") # E = new PY
    a.xor_r("A")
    a.ld_mem_a(RAM_PGND)

    # Check platform landing only when falling (PVY >= 0, bit 7 == 0)
    a.ld_r_r("A", "C")
    a.bit_a(7)
    a.jr_nz("store_py")

    # Floor at Y=160 (tile row 22 = 176, sprite height 16 -> top=160)
    a.ld_r_r("A", "E")
    a.cp_n(160)
    a.jr_c("chk_plat2")
    a.ld_r_n("E", 160)
    a.jr("landed")

    # Mid platform 2 at Y=112 (rows 16 = 128, top=112), X in [16..104] or [144..224]
    a.label("chk_plat2")
    a.cp_n(109)
    a.jr_c("chk_plat1")
    a.cp_n(116)
    a.jr_nc("chk_plat1")
    a.ld_a_mem(RAM_PX)
    a.cp_n(108)
    a.jr_c("p2_hit")
    a.cp_n(136)
    a.jr_c("store_py")
    a.label("p2_hit")
    a.ld_r_n("E", 112)
    a.jr("landed")

    # Upper platform 1 at Y=64 (row 10 = 80, top=64), X in [48..196]
    a.label("chk_plat1")
    a.ld_r_r("A", "E")
    a.cp_n(61)
    a.jr_c("store_py")
    a.cp_n(68)
    a.jr_nc("store_py")
    a.ld_a_mem(RAM_PX)
    a.cp_n(40)
    a.jr_c("store_py")
    a.cp_n(200)
    a.jr_nc("store_py")
    a.ld_r_n("E", 64)

    a.label("landed")
    a.xor_r("A")
    a.ld_mem_a(RAM_PVY)
    a.ld_r_n("A", 1)
    a.ld_mem_a(RAM_PGND)

    a.label("store_py")
    a.ld_r_r("A", "E")
    a.ld_mem_a(RAM_PY)

    # ---- Update Chicks (collect wild -> follow hero -> deliver to EXIT door at X>=208, Y>=148) ----
    a.ld_hl_nn(RAM_CHICKS)
    a.ld_r_n("B", 3)
    a.ld_r_n("C", 1) # follow offset index (1,2,3)
    a.label("chick_lp")
    a.push_bc()
    a.ld_r_r("E", "(HL)") # chick X
    a.inc_hl()
    a.ld_r_r("D", "(HL)") # chick Y
    a.inc_hl()
    a.ld_r_r("A", "(HL)") # state
    a.or_r("A")
    a.jr_nz("chick_not_wild")
    # Wild: check proximity to hero (|px - cx| < 16 && |py - cy| < 16)
    a.ld_a_mem(RAM_PX)
    a.sub_r("E")
    a.add_a_n(15)
    a.cp_n(31)
    a.jr_nc("chick_next")
    a.ld_a_mem(RAM_PY)
    a.sub_r("D")
    a.add_a_n(15)
    a.cp_n(31)
    a.jr_nc("chick_next")
    # Collected!
    a.ld_r_n("(HL)", 1)
    a.ld_a_mem(RAM_CARRY)
    a.inc_r("A")
    a.ld_mem_a(RAM_CARRY)
    a.ld_r_n("A", 10)
    a.ld_mem_a(RAM_SFX_T)
    a.ld_r_n("A", 60)
    a.ld_mem_a(RAM_SFX_F)
    a.jr("chick_next")

    a.label("chick_not_wild")
    a.cp_n(1)
    a.jr_nz("chick_next")
    # Following hero: target X = PX +/- 14*C, target Y = PY
    a.dec_hl(); a.dec_hl() # back to X
    a.pop_bc()
    a.push_bc()
    a.ld_r_r("A", "C")
    a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a() # C * 16
    a.ld_r_r("B", "A")
    a.ld_a_mem(RAM_PDIR)
    a.or_r("A")
    a.jr_nz("ch_right")
    a.ld_a_mem(RAM_PX)
    a.sub_r("B")
    a.jr("ch_setx")
    a.label("ch_right")
    a.ld_a_mem(RAM_PX)
    a.add_a_r("B")
    a.label("ch_setx")
    a.ld_r_r("(HL)", "A")
    a.inc_hl()
    a.ld_a_mem(RAM_PY)
    a.ld_r_r("(HL)", "A")
    a.inc_hl()
    # Check EXIT door delivery (PX >= 204 && PY >= 152)
    a.ld_a_mem(RAM_PX)
    a.cp_n(204)
    a.jr_c("chick_next")
    a.ld_a_mem(RAM_PY)
    a.cp_n(152)
    a.jr_c("chick_next")
    a.ld_r_n("(HL)", 2) # Saved!
    a.ld_a_mem(RAM_SCORE)
    a.inc_r("A")
    a.ld_mem_a(RAM_SCORE)
    a.ld_r_n("A", 14)
    a.ld_mem_a(RAM_SFX_T)
    a.ld_r_n("A", 42)
    a.ld_mem_a(RAM_SFX_F)

    a.label("chick_next")
    a.inc_hl()
    a.pop_bc()
    a.inc_r("C")
    a.dec_r("B")
    a.jp_nz("chick_lp")

    # Respawn chicks if all 3 saved
    a.ld_a_mem(RAM_CHICKS + 2)
    a.cp_n(2)
    a.jr_nz("no_respawn")
    a.ld_a_mem(RAM_CHICKS + 5)
    a.cp_n(2)
    a.jr_nz("no_respawn")
    a.ld_a_mem(RAM_CHICKS + 8)
    a.cp_n(2)
    a.jr_nz("no_respawn")
    a.call("reset_chicks")
    a.label("no_respawn")

    # ---- Update 2 Patrolling Alley Cats ----
    a.ld_hl_nn(RAM_CATS)
    a.ld_r_n("B", 2)
    a.label("cat_lp")
    a.push_bc()
    a.ld_r_r("E", "(HL)") # cat X
    a.inc_hl()
    a.ld_r_r("D", "(HL)") # cat Y
    a.inc_hl()
    a.ld_r_r("C", "(HL)") # cat dir (0=+1, 1=-1)
    a.ld_a_mem(RAM_FRAME)
    a.and_n(1)
    a.jr_nz("cat_hit_chk")
    a.ld_r_r("A", "C")
    a.or_r("A")
    a.jr_nz("cat_mv_l")
    a.inc_r("E")
    a.ld_r_r("A", "E")
    a.cp_n(216)
    a.jr_c("cat_stx")
    a.ld_r_n("(HL)", 1)
    a.jr("cat_stx")
    a.label("cat_mv_l")
    a.dec_r("E")
    a.ld_r_r("A", "E")
    a.cp_n(24)
    a.jr_nc("cat_stx")
    a.ld_r_n("(HL)", 0)
    a.label("cat_stx")
    a.dec_hl(); a.dec_hl()
    a.ld_r_r("(HL)", "E")
    a.inc_hl(); a.inc_hl()

    a.label("cat_hit_chk")
    # Hero collision with cat
    a.ld_a_mem(RAM_PX)
    a.sub_r("E")
    a.add_a_n(11)
    a.cp_n(23)
    a.jr_nc("cat_nxt")
    a.ld_a_mem(RAM_PY)
    a.sub_r("D")
    a.add_a_n(11)
    a.cp_n(23)
    a.jr_nc("cat_nxt")
    # Bump hero back to start & trigger noise
    a.ld_r_n("A", 32)
    a.ld_mem_a(RAM_PX)
    a.ld_r_n("A", 160)
    a.ld_mem_a(RAM_PY)
    a.ld_r_n("A", 12)
    a.ld_mem_a(RAM_NOISE_T)

    a.label("cat_nxt")
    a.inc_hl()
    a.pop_bc()
    a.djnz("cat_lp")

    # ---- Build SAT (Hero + 3 Chicks + 2 Cats + 0xD0 terminator) ----
    a.call("build_sat")

    # ---- Update SN76489 Chiptune + SFX ----
    a.call("update_audio")
    a.jp("main_loop")

    # ---- Subroutines ----
    a.label("reset_stage")
    a.ld_r_n("A", 32)
    a.ld_mem_a(RAM_PX)
    a.ld_r_n("A", 160)
    a.ld_mem_a(RAM_PY)
    a.ld_r_n("A", 1)
    a.ld_mem_a(RAM_PGND)
    # Cat 0 on upper platform (Y=64), Cat 1 on floor (Y=160)
    a.ld_hl_nn(RAM_CATS)
    for v in (152, 64, 1, 168, 160, 0):
        a.ld_r_n("(HL)", v)
        a.inc_hl()
    a.call("reset_chicks")
    a.call("build_sat")
    a.ret()

    a.label("reset_chicks")
    a.ld_hl_nn(RAM_CHICKS)
    for v in (84, 64, 0, 48, 112, 0, 184, 112, 0):
        a.ld_r_n("(HL)", v)
        a.inc_hl()
    a.xor_r("A")
    a.ld_mem_a(RAM_CARRY)
    a.ret()

    a.label("build_sat")
    a.ld_hl_nn(RAM_SAT)
    # Sprite 0: Hero Bird (Light Blue = 5, pattern 0 or 4 depending on frame flap)
    a.ld_a_mem(RAM_PY)
    a.dec_r("A")
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_a_mem(RAM_PX)
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_a_mem(RAM_FRAME)
    a.and_n(8)
    a.srl_a() # 0 or 4
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 7); a.inc_hl() # Cyan hero bird!

    # Sprites 1..3: 3 Yellow Chicks (pattern 8, color 11 = Light Yellow)
    a.ld_de_nn(RAM_CHICKS)
    a.ld_r_n("B", 3)
    a.label("sat_ch")
    a.ld_a_de(); a.inc_de(); a.ld_r_r("C", "A") # X
    a.ld_a_de(); a.inc_de(); a.push_af()        # Y
    a.ld_a_de(); a.inc_de()                     # state
    a.cp_n(2)
    a.jr_nz("sat_ch_vis")
    a.pop_af()
    a.ld_r_n("(HL)", 200); a.inc_hl() # hide offscreen (never 0xD0=208 terminator!)
    a.ld_r_n("(HL)", 0); a.inc_hl()
    a.ld_r_n("(HL)", 8); a.inc_hl()
    a.ld_r_n("(HL)", 11); a.inc_hl()
    a.jr("sat_ch_nx")
    a.label("sat_ch_vis")
    a.pop_af()
    a.dec_r("A")
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_r("(HL)", "C"); a.inc_hl()
    a.ld_r_n("(HL)", 8); a.inc_hl()
    a.ld_r_n("(HL)", 11); a.inc_hl()
    a.label("sat_ch_nx")
    a.djnz("sat_ch")

    # Sprites 4..5: 2 Red Alley Cats (pattern 12, color 8 = Medium Red)
    a.ld_de_nn(RAM_CATS)
    a.ld_r_n("B", 2)
    a.label("sat_cat")
    a.ld_a_de(); a.inc_de(); a.ld_r_r("C", "A") # X
    a.ld_a_de(); a.inc_de()                     # Y
    a.dec_r("A")
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_r("(HL)", "C"); a.inc_hl()
    a.ld_r_n("(HL)", 12); a.inc_hl()
    a.ld_r_n("(HL)", 8); a.inc_hl()
    a.inc_de() # skip dir
    a.djnz("sat_cat")

    # Terminator
    a.ld_r_n("(HL)", 0xD0)
    a.ret()

    a.label("draw_hud_score")
    a.ld_hl_nn(0x1800 + 22) # row 0 col 22
    a.call("vdp_set_waddr")
    a.ld_a_mem(RAM_SCORE)
    a.ld_r_r("C", "A")
    a.ld_r_n("B", 8)
    a.label("hud_lp")
    a.ld_r_r("A", "C")
    a.or_r("A")
    a.jr_z("hud_empty")
    a.dec_r("C")
    a.ld_r_n("A", 6) # Golden star tile
    a.jr("hud_out")
    a.label("hud_empty")
    a.ld_r_n("A", 7) # Dim HUD bar tile
    a.label("hud_out")
    a.out_n_a(0xBE)
    a.djnz("hud_lp")
    a.ret()

    a.label("update_audio")
    # Advance upbeat melody every 10 frames
    a.ld_a_mem(RAM_FRAME)
    a.and_n(7)
    a.jr_nz("aud_sfx")
    a.ld_a_mem(RAM_MUS_POS)
    a.inc_r("A")
    a.and_n(15)
    a.ld_mem_a(RAM_MUS_POS)
    # Melody Ch0
    a.ld_hl_nn("melody_tbl")
    a.ld_r_n("D", 0)
    a.ld_r_r("E", "A")
    a.add_hl_de()
    a.add_hl_de()
    a.ld_r_r("E", "(HL)"); a.inc_hl()
    a.ld_r_r("D", "(HL)")
    a.ex_de_hl()
    a.xor_r("A") # ch 0
    a.ld_r_n("E", 7) # medium volume
    a.call("psg_tone")
    # Bass Ch1 (1 octave lower on even beats)
    a.ld_a_mem(RAM_MUS_POS)
    a.and_n(3)
    a.ld_hl_nn("bass_tbl")
    a.ld_r_n("D", 0)
    a.ld_r_r("E", "A")
    a.add_hl_de(); a.add_hl_de()
    a.ld_r_r("E", "(HL)"); a.inc_hl()
    a.ld_r_r("D", "(HL)")
    a.ex_de_hl()
    a.ld_r_n("A", 1)
    a.ld_r_n("E", 9)
    a.call("psg_tone")

    a.label("aud_sfx")
    a.ld_a_mem(RAM_SFX_T)
    a.or_r("A")
    a.jr_z("sfx_off")
    a.dec_r("A")
    a.ld_mem_a(RAM_SFX_T)
    a.ld_a_mem(RAM_SFX_F)
    a.sub_n(3)
    a.ld_mem_a(RAM_SFX_F)
    a.ld_r_r("L", "A")
    a.ld_r_n("H", 0)
    a.ld_r_n("A", 2)
    a.ld_r_n("E", 3)
    a.call("psg_tone")
    a.jr("aud_noise")
    a.label("sfx_off")
    a.ld_r_n("A", 0xDF) # mute ch 2
    a.out_n_a(0x7F)

    a.label("aud_noise")
    a.ld_a_mem(RAM_NOISE_T)
    a.or_r("A")
    a.jr_z("noise_off")
    a.dec_r("A")
    a.ld_mem_a(RAM_NOISE_T)
    a.ld_r_n("A", 0xE5) # white noise med
    a.out_n_a(0x7F)
    a.ld_r_n("A", 0xF4) # loud noise
    a.out_n_a(0x7F)
    a.ret()
    a.label("noise_off")
    a.ld_r_n("A", 0xFF) # mute noise
    a.out_n_a(0x7F)
    a.ret()

    # ---- Music Tables (SN76489 10-bit dividers: f = 111860 / div) ----
    a.label("melody_tbl")
    for div in (214, 190, 170, 143, 170, 190, 214, 254,
                214, 170, 143, 127, 143, 170, 190, 214):
        a.dw(div)
    a.label("bass_tbl")
    for div in (428, 340, 381, 320):
        a.dw(div)

    # ---- Tiles (0..7 graphics + 8..47 HUD text characters) ----
    tiles_pat = bytearray()
    tiles_col = bytearray()
    # Tile 0: Sky backdrop with subtle starlight dots (LtBlue on DkBlue)
    tiles_pat.extend(tile8(["........","........","........","........","........","........","........","........"]))
    tiles_col.extend([0x54] * 8)
    # Tile 1: Red/Gold Arcade Brick Platform
    tiles_pat.extend(tile8(["########","#..##..#","#..##..#","########","##..##..","##..##..","########","........"]))
    tiles_col.extend([0xB6,0x86,0x86,0xA6,0x86,0x86,0x61,0x54])
    # Tile 2: Checkered Arcade Floor (White/Red)
    tiles_pat.extend(tile8(["####....","####....","####....","####....","....####","....####","....####","....####"]))
    tiles_col.extend([0xF8] * 8)
    # Tile 3: Side Wall Pillar (Gray/White)
    tiles_pat.extend(tile8(["#.####.#","#.####.#","#.####.#","#.####.#","#.####.#","#.####.#","#.####.#","#.####.#"]))
    tiles_col.extend([0xFE,0xEE,0xFE,0xEE,0xFE,0xEE,0xFE,0xEE])
    # Tile 4: Glowing Green EXIT Door Top
    tiles_pat.extend(tile8(["########","#......#","#.####.#","#.#..#.#","#.#..#.#","#.####.#","#......#","#..##..#"]))
    tiles_col.extend([0x32,0xF2,0x32,0xF2,0xF2,0x32,0xF2,0xB2])
    # Tile 5: Golden Bonus Bell / Pillar Deco
    tiles_pat.extend(tile8(["...##...","..####..",".######.",".######.","########","...##...","........","........"]))
    tiles_col.extend([0xB4,0xB4,0xA4,0xB4,0xA4,0xF4,0x54,0x54])
    # Tile 6: HUD Gold Star Pip (on Dark Blue)
    tiles_pat.extend(tile8(["...##...","...##...",".######.","..####..",".######.","..#..#..","........","........"]))
    tiles_col.extend([0xB4,0xF4,0xB4,0xA4,0xB4,0xA4,0x44,0x44])
    # Tile 7: HUD Empty Pip
    tiles_pat.extend(tile8(["........","........","..####..","..#..#..","..####..","........","........","........"]))
    tiles_col.extend([0x54] * 8)

    hud_chars = " FLICKY-SG1000:EXIT"
    fp, fc = build_font_tiles(hud_chars, fg=15, bg=4)
    tiles_pat.extend(fp)
    tiles_col.extend(fc)

    a.label("tile_pats")
    a.db(tiles_pat)
    a.label("tile_cols")
    a.db(tiles_col)
    a.labels["tile_pats_len"] = len(tiles_pat)

    # ---- 16x16 Hardware Sprites (4 sprites * 32 B = 128 B) ----
    # Pattern 0: Hero Bird (wings up)
    s_bird0 = sprite16([
        "....######......",
        "...########.....",
        "..###..#####....",
        "..##########..##",
        "###.###########.",
        "############....",
        "..##########....",
        "...########.....",
        "....######......",
        "...########.....",
        "..##########....",
        "...########.....",
        "....##..##......",
        "....##..##......",
        "...###..###.....",
        "................",
    ])
    # Pattern 4: Hero Bird (wings down)
    s_bird1 = sprite16([
        "....######......",
        "...########.....",
        "..###..#####....",
        "..##########....",
        "###.###########.",
        "#############.##",
        "..###########...",
        "...########.....",
        "....######......",
        "...########.....",
        "..##########....",
        "...########.....",
        "....##..##......",
        "...##....##.....",
        "..###....###....",
        "................",
    ])
    # Pattern 8: Yellow Chick
    s_chick = sprite16([
        "................",
        "................",
        ".....#####......",
        "....#######.....",
        "...##.######....",
        "..###########...",
        "...#########....",
        "....#######.....",
        "...#########....",
        "...#########....",
        "....#######.....",
        ".....#####......",
        ".....#...#......",
        "....##...##.....",
        "................",
        "................",
    ])
    # Pattern 12: Alley Cat
    s_cat = sprite16([
        "..##......##....",
        "..###....###....",
        "..##########....",
        "..##.####.##....",
        "..##########....",
        "...########.....",
        "....######...##.",
        "...########..##.",
        "..##########.##.",
        "..############..",
        "..##########....",
        "...########.....",
        "...##....##.....",
        "...##....##.....",
        "..###....###....",
        "................",
    ])
    a.label("spr_pats")
    a.db(s_bird0, s_bird1, s_chick, s_cat)
    a.labels["spr_pats_len"] = 128

    # ---- 32x24 Name Table ----
    nt = bytearray([0] * 768)
    # Row 0: HUD title " FLICKY-SG1000" at cols 1..14 + pips 22..29
    title = "FLICKY-SG1000"
    for i, ch in enumerate(title):
        nt[1 + i] = 8 + hud_chars.index(ch)
    for c in range(22, 30):
        nt[c] = 7
    # Row 1: Top brick border
    for c in range(32):
        nt[32 + c] = 1
    # Side walls cols 0 and 31 (rows 2..21)
    for r in range(2, 22):
        nt[r * 32 + 0] = 3
        nt[r * 32 + 31] = 3
    # Upper platform (row 10, cols 6..25)
    for c in range(6, 26):
        nt[10 * 32 + c] = 1
    # Mid platforms (row 16, cols 2..13 and 18..29)
    for c in range(2, 14):
        nt[16 * 32 + c] = 1
    for c in range(18, 30):
        nt[16 * 32 + c] = 1
    # Decorative golden bells
    nt[9 * 32 + 15] = 5
    nt[9 * 32 + 16] = 5
    nt[15 * 32 + 7] = 5
    nt[15 * 32 + 24] = 5
    # EXIT door at bottom right (rows 20..21, cols 27..29)
    for r in (20, 21):
        for c in (27, 28, 29):
            nt[r * 32 + c] = 4
    # Bottom checkered floor (rows 22..23)
    for r in (22, 23):
        for c in range(32):
            nt[r * 32 + c] = 2

    a.label("nametable")
    a.db(nt)
    return a.build(pad_to=4096)


# =============================================================================
# GAME 2: SGJACK.SG ("STAR JACKER SG")
# =============================================================================
def build_sgjack():
    a = Z80Asm(0x0000)
    RAM_VB      = 0xC000
    RAM_FRAME   = 0xC001
    RAM_PAUSED  = 0xC002
    RAM_PX      = 0xC004
    RAM_PY      = 0xC005
    RAM_BX      = 0xC006 # player laser X
    RAM_BY      = 0xC007 # player laser Y (0xFF = inactive)
    RAM_SCORE   = 0xC008
    RAM_SFX_T   = 0xC009
    RAM_SFX_F   = 0xC00A
    RAM_EXP_T   = 0xC00B
    RAM_EXP_X   = 0xC00C
    RAM_EXP_Y   = 0xC00D
    RAM_BASS_P  = 0xC00E
    # 5 enemy saucers: [x, y, dx, color]
    RAM_ENEM    = 0xC010 # 5 * 4 = 20 bytes
    RAM_SAT     = 0xC040 # 44 bytes

    emit_sg1000_preamble(a, RAM_VB, RAM_FRAME, RAM_PAUSED, "init")

    a.label("init")
    a.call("psg_mute_all")
    a.ld_hl_nn(0xC000)
    a.ld_de_nn(0xC001)
    a.ld_bc_nn(0x00FF)
    a.ld_r_n("(HL)", 0)
    a.ldir()

    # Black space backdrop
    a.ld_r_n("A", 0xF1)
    a.call("vdp_init_gfx2")

    for bank in range(3):
        a.ld_hl_nn("tile_pats")
        a.ld_de_nn(bank * 0x0800)
        a.ld_bc_nn("tile_pats_len")
        a.call("vdp_copy")
        a.ld_hl_nn("tile_cols")
        a.ld_de_nn(0x2000 + bank * 0x0800)
        a.ld_bc_nn("tile_pats_len")
        a.call("vdp_copy")

    a.ld_hl_nn("spr_pats")
    a.ld_de_nn(0x3800)
    a.ld_bc_nn("spr_pats_len")
    a.call("vdp_copy")

    a.ld_hl_nn("nametable")
    a.ld_de_nn(0x1800)
    a.ld_bc_nn(768)
    a.call("vdp_copy")

    # Init player & saucer formation
    a.ld_r_n("A", 120); a.ld_mem_a(RAM_PX)
    a.ld_r_n("A", 148); a.ld_mem_a(RAM_PY)
    a.ld_r_n("A", 0xFF); a.ld_mem_a(RAM_BY)
    a.ld_hl_nn(RAM_ENEM)
    for v in (40, 32, 1, 8,  96, 48, 0xFF, 13,  152, 32, 1, 10,  196, 56, 0xFF, 9,  120, 72, 1, 3):
        a.ld_r_n("(HL)", v); a.inc_hl()
    a.call("build_sat")
    a.ei()

    # ---- Main 60 Hz Loop ----
    a.label("main_loop")
    a.call("wait_vblank")

    a.ld_hl_nn(RAM_SAT)
    a.ld_de_nn(0x1B00)
    a.ld_bc_nn(44)
    a.call("vdp_copy")
    a.call("draw_hud_score")

    # Read Port $DC
    a.in_a_n(0xDC)
    a.cpl()
    a.ld_r_r("D", "A")

    # Move ship (X: 32..208, Y: 96..168)
    a.ld_a_mem(RAM_PX)
    a.ld_r_r("B", "A")
    a.ld_r_r("A", "D")
    a.bit_a(2) # Left
    a.jr_z("sj_nl")
    a.ld_r_r("A", "B")
    a.sub_n(2)
    a.cp_n(32)
    a.jr_c("sj_nl")
    a.ld_r_r("B", "A")
    a.label("sj_nl")
    a.ld_r_r("A", "D")
    a.bit_a(3) # Right
    a.jr_z("sj_nr")
    a.ld_r_r("A", "B")
    a.add_a_n(2)
    a.cp_n(208)
    a.jr_nc("sj_nr")
    a.ld_r_r("B", "A")
    a.label("sj_nr")
    a.ld_r_r("A", "B")
    a.ld_mem_a(RAM_PX)

    a.ld_a_mem(RAM_PY)
    a.ld_r_r("B", "A")
    a.ld_r_r("A", "D")
    a.bit_a(0) # Up
    a.jr_z("sj_nu")
    a.ld_r_r("A", "B")
    a.sub_n(2)
    a.cp_n(88)
    a.jr_c("sj_nu")
    a.ld_r_r("B", "A")
    a.label("sj_nu")
    a.ld_r_r("A", "D")
    a.bit_a(1) # Down
    a.jr_z("sj_nd")
    a.ld_r_r("A", "B")
    a.add_a_n(2)
    a.cp_n(168)
    a.jr_nc("sj_nd")
    a.ld_r_r("B", "A")
    a.label("sj_nd")
    a.ld_r_r("A", "B")
    a.ld_mem_a(RAM_PY)

    # Fire laser (Button 1 or 2)
    a.ld_r_r("A", "D")
    a.and_n(0x30)
    a.jr_z("sj_nf")
    a.ld_a_mem(RAM_BY)
    a.cp_n(0xFF)
    a.jr_nz("sj_nf")
    a.ld_a_mem(RAM_PX)
    a.ld_mem_a(RAM_BX)
    a.ld_a_mem(RAM_PY)
    a.sub_n(10)
    a.ld_mem_a(RAM_BY)
    a.ld_r_n("A", 8)
    a.ld_mem_a(RAM_SFX_T)
    a.ld_r_n("A", 48)
    a.ld_mem_a(RAM_SFX_F)
    a.label("sj_nf")

    # Move laser upward 5 px/frame
    a.ld_a_mem(RAM_BY)
    a.cp_n(0xFF)
    a.jr_z("sj_mv_en")
    a.sub_n(5)
    a.cp_n(18)
    a.jr_nc("sj_by_ok")
    a.ld_r_n("A", 0xFF)
    a.label("sj_by_ok")
    a.ld_mem_a(RAM_BY)

    # Update 5 enemy saucers + check laser hits
    a.label("sj_mv_en")
    a.ld_hl_nn(RAM_ENEM)
    a.ld_r_n("B", 5)
    a.label("en_lp")
    a.push_bc()
    a.ld_r_r("E", "(HL)"); a.inc_hl() # X
    a.ld_r_r("D", "(HL)"); a.inc_hl() # Y
    a.ld_r_r("C", "(HL)")             # dx (+1 or -1)
    a.ld_r_r("A", "E")
    a.add_a_r("C")
    a.cp_n(28)
    a.jr_nc("en_ok_l")
    a.ld_r_n("C", 1)
    a.ld_r_n("A", 28)
    a.jr("en_ok_r")
    a.label("en_ok_l")
    a.cp_n(212)
    a.jr_c("en_ok_r")
    a.ld_r_n("C", 0xFF)
    a.ld_r_n("A", 212)
    a.label("en_ok_r")
    a.ld_r_r("E", "A")
    # Slowly descend every 4 frames, wrap at Y=160 -> 24
    a.ld_a_mem(RAM_FRAME)
    a.and_n(3)
    a.jr_nz("en_noy")
    a.inc_r("D")
    a.ld_r_r("A", "D")
    a.cp_n(160)
    a.jr_c("en_noy")
    a.ld_r_n("D", 24)
    a.label("en_noy")

    # Laser hit check
    a.ld_a_mem(RAM_BY)
    a.cp_n(0xFF)
    a.jr_z("en_save")
    a.sub_r("D")
    a.add_a_n(12)
    a.cp_n(25)
    a.jr_nc("en_save")
    a.ld_a_mem(RAM_BX)
    a.sub_r("E")
    a.add_a_n(12)
    a.cp_n(25)
    a.jr_nc("en_save")
    # HIT!!
    a.ld_r_r("A", "E"); a.ld_mem_a(RAM_EXP_X)
    a.ld_r_r("A", "D"); a.ld_mem_a(RAM_EXP_Y)
    a.ld_r_n("A", 14);  a.ld_mem_a(RAM_EXP_T)
    a.ld_r_n("A", 0xFF); a.ld_mem_a(RAM_BY)
    a.ld_r_n("D", 24)   # respawn saucer at top
    a.ld_a_mem(RAM_SCORE)
    a.inc_r("A")
    a.ld_mem_a(RAM_SCORE)

    a.label("en_save")
    a.ld_r_r("(HL)", "C"); a.dec_hl()
    a.ld_r_r("(HL)", "D"); a.dec_hl()
    a.ld_r_r("(HL)", "E")
    a.inc_hl(); a.inc_hl(); a.inc_hl(); a.inc_hl()
    a.pop_bc()
    a.djnz("en_lp")

    a.call("build_sat")
    a.call("update_audio")
    a.jp("main_loop")

    # ---- Build SAT: Hero + 2 Wingmen + Laser + 5 Saucers + Explosion ----
    a.label("build_sat")
    a.ld_hl_nn(RAM_SAT)
    # 0: Cyan Leader Ship (pat 0, color 7)
    a.ld_a_mem(RAM_PY); a.dec_r("A"); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_a_mem(RAM_PX); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 0); a.inc_hl()
    a.ld_r_n("(HL)", 7); a.inc_hl()
    # 1: Left Wingman (pat 0, color 5)
    a.ld_a_mem(RAM_PY); a.add_a_n(7); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_a_mem(RAM_PX); a.sub_n(16); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 0); a.inc_hl()
    a.ld_r_n("(HL)", 5); a.inc_hl()
    # 2: Right Wingman (pat 0, color 5)
    a.ld_a_mem(RAM_PY); a.add_a_n(7); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_a_mem(RAM_PX); a.add_a_n(16); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 0); a.inc_hl()
    a.ld_r_n("(HL)", 5); a.inc_hl()
    # 3: Laser Bolt (pat 4, color 11)
    a.ld_a_mem(RAM_BY)
    a.cp_n(0xFF)
    a.jr_nz("sat_b_vis")
    a.ld_r_n("A", 200)
    a.label("sat_b_vis")
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_a_mem(RAM_BX); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 4); a.inc_hl()
    a.ld_r_n("(HL)", 11); a.inc_hl()
    # 4..8: 5 Enemy Saucers (pat 8)
    a.ld_de_nn(RAM_ENEM)
    a.ld_r_n("B", 5)
    a.label("sat_en")
    a.ld_a_de(); a.inc_de(); a.ld_r_r("C", "A") # X
    a.ld_a_de(); a.inc_de()                     # Y
    a.dec_r("A"); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_r("(HL)", "C"); a.inc_hl()
    a.ld_r_n("(HL)", 8); a.inc_hl()
    a.inc_de() # skip dx
    a.ld_a_de(); a.inc_de() # color
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.djnz("sat_en")
    # 9: Explosion Starburst (pat 12, color 11/8 alternating)
    a.ld_a_mem(RAM_EXP_T)
    a.or_r("A")
    a.jr_z("sat_no_exp")
    a.ld_a_mem(RAM_EXP_Y); a.dec_r("A"); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_a_mem(RAM_EXP_X); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 12); a.inc_hl()
    a.ld_a_mem(RAM_FRAME); a.and_n(2); a.add_a_n(8); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.jr("sat_end")
    a.label("sat_no_exp")
    a.ld_r_n("(HL)", 200); a.inc_hl()
    a.ld_r_n("(HL)", 0); a.inc_hl()
    a.ld_r_n("(HL)", 12); a.inc_hl()
    a.ld_r_n("(HL)", 11); a.inc_hl()
    a.label("sat_end")
    a.ld_r_n("(HL)", 0xD0)
    a.ret()

    a.label("draw_hud_score")
    a.ld_hl_nn(0x1800 + 22)
    a.call("vdp_set_waddr")
    a.ld_a_mem(RAM_SCORE)
    a.ld_r_r("C", "A")
    a.ld_r_n("B", 8)
    a.label("sj_hlp")
    a.ld_r_r("A", "C")
    a.or_r("A")
    a.jr_z("sj_he")
    a.dec_r("C")
    a.ld_r_n("A", 5)
    a.jr("sj_ho")
    a.label("sj_he")
    a.ld_r_n("A", 6)
    a.label("sj_ho")
    a.out_n_a(0xBE)
    a.djnz("sj_hlp")
    a.ret()

    a.label("update_audio")
    # Driving sci-fi bassline every 8 frames on Ch0
    a.ld_a_mem(RAM_FRAME)
    a.and_n(7)
    a.jr_nz("sj_sfx")
    a.ld_a_mem(RAM_BASS_P)
    a.inc_r("A"); a.and_n(7); a.ld_mem_a(RAM_BASS_P)
    a.ld_hl_nn("sj_bass")
    a.ld_r_n("D", 0); a.ld_r_r("E", "A")
    a.add_hl_de(); a.add_hl_de()
    a.ld_r_r("E", "(HL)"); a.inc_hl(); a.ld_r_r("D", "(HL)")
    a.ex_de_hl()
    a.xor_r("A"); a.ld_r_n("E", 8)
    a.call("psg_tone")

    a.label("sj_sfx")
    a.ld_a_mem(RAM_SFX_T)
    a.or_r("A")
    a.jr_z("sj_sfx_off")
    a.dec_r("A"); a.ld_mem_a(RAM_SFX_T)
    a.ld_a_mem(RAM_SFX_F); a.add_a_n(12); a.ld_mem_a(RAM_SFX_F)
    a.ld_r_r("L", "A"); a.ld_r_n("H", 0)
    a.ld_r_n("A", 1); a.ld_r_n("E", 3)
    a.call("psg_tone")
    a.jr("sj_exp")
    a.label("sj_sfx_off")
    a.ld_r_n("A", 0xBF); a.out_n_a(0x7F)

    a.label("sj_exp")
    a.ld_a_mem(RAM_EXP_T)
    a.or_r("A")
    a.jr_z("sj_exp_off")
    a.dec_r("A"); a.ld_mem_a(RAM_EXP_T)
    a.ld_r_n("A", 0xE6); a.out_n_a(0x7F)
    a.ld_r_n("A", 0xF3); a.out_n_a(0x7F)
    a.ret()
    a.label("sj_exp_off")
    a.ld_r_n("A", 0xFF); a.out_n_a(0x7F)
    a.ret()

    a.label("sj_bass")
    for div in (454, 454, 381, 454, 340, 340, 303, 381):
        a.dw(div)

    # Tiles
    tiles_pat = bytearray()
    tiles_col = bytearray()
    # 0: Black space
    tiles_pat.extend([0]*8); tiles_col.extend([0xF1]*8)
    # 1: Bright white/yellow star
    tiles_pat.extend(tile8(["........","........","...#....","..###...","...#....","........","........","........"]))
    tiles_col.extend([0xB1,0xB1,0xF1,0xB1,0xF1,0x11,0x11,0x11])
    # 2: Cyan distant star
    tiles_pat.extend(tile8(["........","........","........","....#...","........","........","........","........"]))
    tiles_col.extend([0x71]*8)
    # 3: Left space-station girder (Green/Gray)
    tiles_pat.extend(tile8(["##..####","##.##.##","####..##","##..####","##.##.##","####..##","##..####","##.##.##"]))
    tiles_col.extend([0xE4,0x24,0x34,0xE4,0x24,0x34,0xE4,0x24])
    # 4: HUD solid dark blue bar
    tiles_pat.extend([0]*8); tiles_col.extend([0xF4]*8)
    # 5: HUD score pip (Cyan)
    tiles_pat.extend(tile8(["........",".######.",".######.",".######.",".######.",".######.","........","........"]))
    tiles_col.extend([0x74]*8)
    # 6: HUD empty pip
    tiles_pat.extend(tile8(["........","........","..####..","..#..#..","..####..","........","........","........"]))
    tiles_col.extend([0x54]*8)

    hud_chars = " STAR JACKER"
    fp, fc = build_font_tiles(hud_chars, fg=15, bg=4)
    tiles_pat.extend(fp); tiles_col.extend(fc)

    a.label("tile_pats"); a.db(tiles_pat)
    a.label("tile_cols"); a.db(tiles_col)
    a.labels["tile_pats_len"] = len(tiles_pat)

    # Sprites
    s_ship = sprite16([
        ".......##.......",
        "......####......",
        "......####......",
        ".....######.....",
        ".....######.....",
        "....########....",
        "...##########...",
        "..############..",
        ".###.######.###.",
        "####.######.####",
        "###..######..###",
        "##...######...##",
        ".....##..##.....",
        "....###..###....",
        "....##....##....",
        "................",
    ])
    s_laser = sprite16([
        ".......##.......",
        "......####......",
        "......####......",
        ".......##.......",
        ".......##.......",
        ".......##.......",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
    ])
    s_saucer = sprite16([
        "................",
        ".....######.....",
        "...##########...",
        "..############..",
        ".##.##.##.##.##.",
        "################",
        "################",
        ".##############.",
        "..############..",
        "....###..###....",
        "...##......##...",
        "................",
        "................",
        "................",
        "................",
        "................",
    ])
    s_exp = sprite16([
        "..#..........#..",
        "...#...##...#...",
        "....#..##..#....",
        "..##.######.##..",
        "....########....",
        ".##############.",
        "...##########...",
        "....########....",
        ".##############.",
        "....########....",
        "..##.######.##..",
        "....#..##..#....",
        "...#...##...#...",
        "..#..........#..",
        "................",
        "................",
    ])
    a.label("spr_pats"); a.db(s_ship, s_laser, s_saucer, s_exp)
    a.labels["spr_pats_len"] = 128

    # Name table
    nt = bytearray([0] * 768)
    for c in range(32):
        nt[c] = 4
    title = "STAR JACKER"
    for i, ch in enumerate(title):
        nt[1 + i] = 7 + hud_chars.index(ch)
    for c in range(22, 30):
        nt[c] = 6
    for r in range(1, 24):
        nt[r * 32 + 0] = 3
        nt[r * 32 + 1] = 3
        nt[r * 32 + 30] = 3
        nt[r * 32 + 31] = 3
    # Starfield
    stars = [(4,6,1),(6,22,2),(8,14,1),(11,26,1),(13,8,2),(15,19,1),(17,5,1),(19,24,2),(21,12,1),(22,27,1),(5,17,2),(10,4,1)]
    for r, c, t in stars:
        nt[r * 32 + c] = t

    a.label("nametable"); a.db(nt)
    return a.build(pad_to=4096)


# =============================================================================
# GAME 3: SGDUEL.SG ("SEGA DUEL 2P" — 2P UzeNet Lockstep + Solo AI Star Arena)
# =============================================================================
def build_sgduel():
    a = Z80Asm(0x0000)
    RAM_VB      = 0xC000
    RAM_FRAME   = 0xC001
    RAM_PAUSED  = 0xC002
    RAM_P1X     = 0xC004
    RAM_P2X     = 0xC005
    RAM_B1X     = 0xC006
    RAM_B1Y     = 0xC007 # 0xFF = inactive
    RAM_B2X     = 0xC008
    RAM_B2Y     = 0xC009 # 0xFF = inactive
    RAM_S1      = 0xC00A
    RAM_S2      = 0xC00B
    RAM_P2_HUM  = 0xC00C # becomes 1 once any P2 button pressed
    RAM_AI_DIR  = 0xC00D
    RAM_SFX1_T  = 0xC00E
    RAM_SFX2_T  = 0xC00F
    RAM_EXP_T   = 0xC010
    RAM_EXP_X   = 0xC011
    RAM_EXP_Y   = 0xC012
    RAM_SAT     = 0xC040

    emit_sg1000_preamble(a, RAM_VB, RAM_FRAME, RAM_PAUSED, "init")

    a.label("init")
    a.call("psg_mute_all")
    a.ld_hl_nn(0xC000)
    a.ld_de_nn(0xC001)
    a.ld_bc_nn(0x00FF)
    a.ld_r_n("(HL)", 0)
    a.ldir()

    a.ld_r_n("A", 0xF1)
    a.call("vdp_init_gfx2")

    for bank in range(3):
        a.ld_hl_nn("tile_pats")
        a.ld_de_nn(bank * 0x0800)
        a.ld_bc_nn("tile_pats_len")
        a.call("vdp_copy")
        a.ld_hl_nn("tile_cols")
        a.ld_de_nn(0x2000 + bank * 0x0800)
        a.ld_bc_nn("tile_pats_len")
        a.call("vdp_copy")

    a.ld_hl_nn("spr_pats")
    a.ld_de_nn(0x3800)
    a.ld_bc_nn("spr_pats_len")
    a.call("vdp_copy")

    a.ld_hl_nn("nametable")
    a.ld_de_nn(0x1800)
    a.ld_bc_nn(768)
    a.call("vdp_copy")

    a.ld_r_n("A", 120); a.ld_mem_a(RAM_P1X)
    a.ld_r_n("A", 120); a.ld_mem_a(RAM_P2X)
    a.ld_r_n("A", 0xFF); a.ld_mem_a(RAM_B1Y)
    a.ld_r_n("A", 0xFF); a.ld_mem_a(RAM_B2Y)
    a.call("build_sat")
    a.ei()

    # ---- Main 60 Hz Loop ----
    a.label("main_loop")
    a.call("wait_vblank")

    a.ld_hl_nn(RAM_SAT)
    a.ld_de_nn(0x1B00)
    a.ld_bc_nn(28)
    a.call("vdp_copy")
    a.call("draw_scores")

    # Read Port $DC (P1 + P2 U/D) and Port $DD (P2 L/R/B1/B2)
    a.in_a_n(0xDC)
    a.cpl()
    a.ld_r_r("D", "A") # D = P1 (b2=L, b3=R, b4=B1, b5=B2)

    a.in_a_n(0xDD)
    a.cpl()
    a.and_n(0x0F)      # E = P2 (b0=L, b1=R, b2=B1, b3=B2)
    a.ld_r_r("E", "A")
    a.or_r("A")
    a.jr_z("p2_chk_hum")
    a.ld_r_n("A", 1)
    a.ld_mem_a(RAM_P2_HUM)
    a.label("p2_chk_hum")

    # ---- P1 Movement & Fire ----
    a.ld_a_mem(RAM_P1X); a.ld_r_r("B", "A")
    a.ld_r_r("A", "D"); a.bit_a(2)
    a.jr_z("p1_nl")
    a.ld_r_r("A", "B"); a.sub_n(2); a.cp_n(16); a.jr_c("p1_nl"); a.ld_r_r("B", "A")
    a.label("p1_nl")
    a.ld_r_r("A", "D"); a.bit_a(3)
    a.jr_z("p1_nr")
    a.ld_r_r("A", "B"); a.add_a_n(2); a.cp_n(224); a.jr_nc("p1_nr"); a.ld_r_r("B", "A")
    a.label("p1_nr")
    a.ld_r_r("A", "B"); a.ld_mem_a(RAM_P1X)

    a.ld_r_r("A", "D"); a.and_n(0x30)
    a.jr_z("p1_nf")
    a.ld_a_mem(RAM_B1Y); a.cp_n(0xFF); a.jr_nz("p1_nf")
    a.ld_a_mem(RAM_P1X); a.ld_mem_a(RAM_B1X)
    a.ld_r_n("A", 150); a.ld_mem_a(RAM_B1Y)
    a.ld_r_n("A", 8); a.ld_mem_a(RAM_SFX1_T)
    a.label("p1_nf")

    # ---- P2 Human or Solo AI ----
    a.ld_a_mem(RAM_P2_HUM)
    a.or_r("A")
    a.jr_z("p2_ai")
    # Human P2 (E: b0=L, b1=R, b2=B1, b3=B2)
    a.ld_a_mem(RAM_P2X); a.ld_r_r("B", "A")
    a.ld_r_r("A", "E"); a.bit_a(0)
    a.jr_z("p2_nl")
    a.ld_r_r("A", "B"); a.sub_n(2); a.cp_n(16); a.jr_c("p2_nl"); a.ld_r_r("B", "A")
    a.label("p2_nl")
    a.ld_r_r("A", "E"); a.bit_a(1)
    a.jr_z("p2_nr")
    a.ld_r_r("A", "B"); a.add_a_n(2); a.cp_n(224); a.jr_nc("p2_nr"); a.ld_r_r("B", "A")
    a.label("p2_nr")
    a.ld_r_r("A", "B"); a.ld_mem_a(RAM_P2X)

    a.ld_r_r("A", "E"); a.and_n(0x0C)
    a.jr_z("p2_done")
    a.ld_a_mem(RAM_B2Y); a.cp_n(0xFF); a.jr_nz("p2_done")
    a.ld_a_mem(RAM_P2X); a.ld_mem_a(RAM_B2X)
    a.ld_r_n("A", 36); a.ld_mem_a(RAM_B2Y)
    a.ld_r_n("A", 8); a.ld_mem_a(RAM_SFX2_T)
    a.jr("p2_done")

    # Solo AI P2: tracks P1 slowly and fires periodically
    a.label("p2_ai")
    a.ld_a_mem(RAM_FRAME); a.and_n(1); a.jr_nz("p2_ai_fire")
    a.ld_a_mem(RAM_P2X); a.ld_r_r("B", "A")
    a.ld_a_mem(RAM_P1X)
    a.cp_r("B")
    a.jr_z("p2_ai_fire")
    a.jr_c("p2_ai_l")
    a.inc_r("B"); a.jr("p2_ai_sx")
    a.label("p2_ai_l")
    a.dec_r("B")
    a.label("p2_ai_sx")
    a.ld_r_r("A", "B"); a.ld_mem_a(RAM_P2X)
    a.label("p2_ai_fire")
    a.ld_a_mem(RAM_FRAME); a.and_n(31); a.jr_nz("p2_done")
    a.ld_a_mem(RAM_B2Y); a.cp_n(0xFF); a.jr_nz("p2_done")
    a.ld_a_mem(RAM_P2X); a.ld_mem_a(RAM_B2X)
    a.ld_r_n("A", 36); a.ld_mem_a(RAM_B2Y)
    a.ld_r_n("A", 8); a.ld_mem_a(RAM_SFX2_T)

    a.label("p2_done")

    # ---- Move P1 Bolt Up + Hit Check on P2 (Y=24) ----
    a.ld_a_mem(RAM_B1Y)
    a.cp_n(0xFF); a.jr_z("mv_b2")
    a.sub_n(4)
    a.cp_n(16)
    a.jr_nc("b1_chk_p2")
    a.ld_r_n("A", 0xFF); a.ld_mem_a(RAM_B1Y); a.jr("mv_b2")
    a.label("b1_chk_p2")
    a.ld_mem_a(RAM_B1Y)
    a.cp_n(36); a.jr_nc("mv_b2")
    a.ld_a_mem(RAM_B1X); a.ld_r_r("B", "A")
    a.ld_a_mem(RAM_P2X); a.sub_r("B"); a.add_a_n(12); a.cp_n(25)
    a.jr_nc("mv_b2")
    # P1 scores!
    a.ld_r_n("A", 0xFF); a.ld_mem_a(RAM_B1Y)
    a.ld_a_mem(RAM_S1); a.inc_r("A"); a.ld_mem_a(RAM_S1)
    a.ld_a_mem(RAM_P2X); a.ld_mem_a(RAM_EXP_X)
    a.ld_r_n("A", 24); a.ld_mem_a(RAM_EXP_Y)
    a.ld_r_n("A", 14); a.ld_mem_a(RAM_EXP_T)

    # ---- Move P2 Bolt Down + Hit Check on P1 (Y=160) ----
    a.label("mv_b2")
    a.ld_a_mem(RAM_B2Y)
    a.cp_n(0xFF); a.jr_z("duel_sat")
    a.add_a_n(4)
    a.cp_n(176)
    a.jr_c("b2_chk_p1")
    a.ld_r_n("A", 0xFF); a.ld_mem_a(RAM_B2Y); a.jr("duel_sat")
    a.label("b2_chk_p1")
    a.ld_mem_a(RAM_B2Y)
    a.cp_n(152); a.jr_c("duel_sat")
    a.ld_a_mem(RAM_B2X); a.ld_r_r("B", "A")
    a.ld_a_mem(RAM_P1X); a.sub_r("B"); a.add_a_n(12); a.cp_n(25)
    a.jr_nc("duel_sat")
    # P2 scores!
    a.ld_r_n("A", 0xFF); a.ld_mem_a(RAM_B2Y)
    a.ld_a_mem(RAM_S2); a.inc_r("A"); a.ld_mem_a(RAM_S2)
    a.ld_a_mem(RAM_P1X); a.ld_mem_a(RAM_EXP_X)
    a.ld_r_n("A", 160); a.ld_mem_a(RAM_EXP_Y)
    a.ld_r_n("A", 14); a.ld_mem_a(RAM_EXP_T)

    a.label("duel_sat")
    a.call("build_sat")
    a.call("update_audio")
    a.jp("main_loop")

    # ---- Build SAT (P1 + P2 + B1 + B2 + Explosion) ----
    a.label("build_sat")
    a.ld_hl_nn(RAM_SAT)
    # 0: P1 Cyan Fighter (Y=160, pat 0, color 7)
    a.ld_r_n("(HL)", 159); a.inc_hl()
    a.ld_a_mem(RAM_P1X); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 0); a.inc_hl()
    a.ld_r_n("(HL)", 7); a.inc_hl()
    # 1: P2 Magenta Fighter (Y=24, pat 4, color 13)
    a.ld_r_n("(HL)", 23); a.inc_hl()
    a.ld_a_mem(RAM_P2X); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 4); a.inc_hl()
    a.ld_r_n("(HL)", 13); a.inc_hl()
    # 2: P1 Yellow Bolt (pat 8, color 11)
    a.ld_a_mem(RAM_B1Y); a.cp_n(0xFF); a.jr_nz("db1_v"); a.ld_r_n("A", 200)
    a.label("db1_v")
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_a_mem(RAM_B1X); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 8); a.inc_hl()
    a.ld_r_n("(HL)", 11); a.inc_hl()
    # 3: P2 Light-Red Bolt (pat 8, color 9)
    a.ld_a_mem(RAM_B2Y); a.cp_n(0xFF); a.jr_nz("db2_v"); a.ld_r_n("A", 200)
    a.label("db2_v")
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_a_mem(RAM_B2X); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 8); a.inc_hl()
    a.ld_r_n("(HL)", 9); a.inc_hl()
    # 4: Explosion Starburst (pat 12)
    a.ld_a_mem(RAM_EXP_T); a.or_r("A"); a.jr_z("d_no_exp")
    a.ld_a_mem(RAM_EXP_Y); a.dec_r("A"); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_a_mem(RAM_EXP_X); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 12); a.inc_hl()
    a.ld_r_n("(HL)", 11); a.inc_hl()
    a.jr("d_sat_end")
    a.label("d_no_exp")
    a.ld_r_n("(HL)", 200); a.inc_hl()
    a.ld_r_n("(HL)", 0); a.inc_hl()
    a.ld_r_n("(HL)", 12); a.inc_hl()
    a.ld_r_n("(HL)", 11); a.inc_hl()
    a.label("d_sat_end")
    a.ld_r_n("(HL)", 0xD0)
    a.ret()

    a.label("draw_scores")
    # P1 cyan pips at row 0 cols 1..8
    a.ld_hl_nn(0x1801)
    a.call("vdp_set_waddr")
    a.ld_a_mem(RAM_S1); a.ld_r_r("C", "A"); a.ld_r_n("B", 8)
    a.label("ds1")
    a.ld_r_r("A", "C"); a.or_r("A"); a.jr_z("ds1e"); a.dec_r("C"); a.ld_r_n("A", 5); a.jr("ds1o")
    a.label("ds1e"); a.ld_r_n("A", 4)
    a.label("ds1o"); a.out_n_a(0xBE); a.djnz("ds1")
    # P2 magenta pips at row 0 cols 23..30
    a.ld_hl_nn(0x1800 + 23)
    a.call("vdp_set_waddr")
    a.ld_a_mem(RAM_S2); a.ld_r_r("C", "A"); a.ld_r_n("B", 8)
    a.label("ds2")
    a.ld_r_r("A", "C"); a.or_r("A"); a.jr_z("ds2e"); a.dec_r("C"); a.ld_r_n("A", 6); a.jr("ds2o")
    a.label("ds2e"); a.ld_r_n("A", 4)
    a.label("ds2o"); a.out_n_a(0xBE); a.djnz("ds2")
    a.ret()

    a.label("update_audio")
    a.ld_a_mem(RAM_SFX1_T); a.or_r("A"); a.jr_z("da1_off")
    a.dec_r("A"); a.ld_mem_a(RAM_SFX1_T)
    a.rlca(); a.rlca(); a.rlca(); a.add_a_n(40)
    a.ld_r_r("L", "A"); a.ld_r_n("H", 0)
    a.xor_r("A"); a.ld_r_n("E", 3); a.call("psg_tone"); a.jr("da2")
    a.label("da1_off"); a.ld_r_n("A", 0x9F); a.out_n_a(0x7F)

    a.label("da2")
    a.ld_a_mem(RAM_SFX2_T); a.or_r("A"); a.jr_z("da2_off")
    a.dec_r("A"); a.ld_mem_a(RAM_SFX2_T)
    a.rlca(); a.rlca(); a.rlca(); a.add_a_n(72)
    a.ld_r_r("L", "A"); a.ld_r_n("H", 0)
    a.ld_r_n("A", 1); a.ld_r_n("E", 3); a.call("psg_tone"); a.jr("da_exp")
    a.label("da2_off"); a.ld_r_n("A", 0xBF); a.out_n_a(0x7F)

    a.label("da_exp")
    a.ld_a_mem(RAM_EXP_T); a.or_r("A"); a.jr_z("da_eoff")
    a.dec_r("A"); a.ld_mem_a(RAM_EXP_T)
    a.ld_r_n("A", 0xE6); a.out_n_a(0x7F)
    a.ld_r_n("A", 0xF2); a.out_n_a(0x7F); a.ret()
    a.label("da_eoff"); a.ld_r_n("A", 0xFF); a.out_n_a(0x7F); a.ret()

    # Tiles
    tiles_pat = bytearray()
    tiles_col = bytearray()
    # 0: Black space
    tiles_pat.extend([0]*8); tiles_col.extend([0xF1]*8)
    # 1: Yellow star
    tiles_pat.extend(tile8(["........","........","...#....","..###...","...#....","........","........","........"]))
    tiles_col.extend([0xB1]*8)
    # 2: Cyan star
    tiles_pat.extend(tile8(["........","........","...#....","..###...","...#....","........","........","........"]))
    tiles_col.extend([0x71]*8)
    # 3: Green energy bunker
    tiles_pat.extend(tile8(["........","########","##.##.##","########","########","##.##.##","########","........"]))
    tiles_col.extend([0x11,0x31,0xF2,0x32,0x21,0xF2,0x31,0x11])
    # 4: HUD dark blue background
    tiles_pat.extend([0]*8); tiles_col.extend([0xF4]*8)
    # 5: P1 Cyan score pip
    tiles_pat.extend(tile8(["........",".######.",".######.",".######.",".######.",".######.","........","........"]))
    tiles_col.extend([0x74]*8)
    # 6: P2 Magenta score pip
    tiles_pat.extend(tile8(["........",".######.",".######.",".######.",".######.",".######.","........","........"]))
    tiles_col.extend([0xD4]*8)
    # 7: Bottom trim border (Light Blue / Dark Blue)
    tiles_pat.extend(tile8(["########","########","........","........","........","........","........","........"]))
    tiles_col.extend([0x54,0x74,0x44,0x44,0x44,0x44,0x44,0x44])

    hud_chars = " SEGA-2P"
    fp, fc = build_font_tiles(hud_chars, fg=11, bg=2)
    tiles_pat.extend(fp); tiles_col.extend(fc)

    a.label("tile_pats"); a.db(tiles_pat)
    a.label("tile_cols"); a.db(tiles_col)
    a.labels["tile_pats_len"] = len(tiles_pat)

    # Sprites
    s_p1 = sprite16([
        ".......##.......",
        "......####......",
        ".....######.....",
        "....########....",
        "...##########...",
        "..############..",
        ".###.######.###.",
        "####.######.####",
        "####.######.####",
        "##...######...##",
        ".....##..##.....",
        "....###..###....",
        "................",
        "................",
        "................",
        "................",
    ])
    s_p2 = sprite16([
        "................",
        "................",
        "................",
        "................",
        "....###..###....",
        ".....##..##.....",
        "##...######...##",
        "####.######.####",
        "####.######.####",
        ".###.######.###.",
        "..############..",
        "...##########...",
        "....########....",
        ".....######.....",
        "......####......",
        ".......##.......",
    ])
    s_bolt = sprite16([
        "......####......",
        "......####......",
        "......####......",
        "......####......",
        "......####......",
        "......####......",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
    ])
    s_exp = sprite16([
        "..#..........#..",
        "...#...##...#...",
        "....#..##..#....",
        "..##.######.##..",
        "....########....",
        ".##############.",
        "...##########...",
        "....########....",
        ".##############.",
        "....########....",
        "..##.######.##..",
        "....#..##..#....",
        "...#...##...#...",
        "..#..........#..",
        "................",
        "................",
    ])
    a.label("spr_pats"); a.db(s_p1, s_p2, s_bolt, s_exp)
    a.labels["spr_pats_len"] = 128

    nt = bytearray([0] * 768)
    for c in range(32):
        nt[c] = 4
    badge = "SEGA-2P"
    for i, ch in enumerate(badge):
        nt[12 + i] = 8 + hud_chars.index(ch)
    # 3 Midline green energy bunkers (row 12)
    for base in (4, 14, 24):
        for dx in range(4):
            nt[12 * 32 + base + dx] = 3
    # Stars
    for r, c, t in ((5,4,1),(7,26,2),(9,11,1),(16,6,2),(18,22,1),(15,28,2)):
        nt[r * 32 + c] = t
    # Bottom Sega trim
    for c in range(32):
        nt[23 * 32 + c] = 7

    a.label("nametable"); a.db(nt)
    return a.build(pad_to=4096)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    for name, fn in (
        ("SGFLICK.SG", build_sgflick),
        ("SGJACK.SG",  build_sgjack),
        ("SGDUEL.SG",  build_sgduel),
    ):
        data = fn()
        p = os.path.join(OUT_DIR, name)
        with open(p, "wb") as f:
            f.write(data)
        print(f"[USG1000] Generated {p} ({len(data)} bytes)")


if __name__ == "__main__":
    main()
