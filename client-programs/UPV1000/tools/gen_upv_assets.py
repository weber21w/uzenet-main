#!/usr/bin/env python3
"""
Generate 3 authentic 16 KiB Casio PV-1000 (.PV1) Z80 games for UPV1000:
  - default/PVPOOYN.PV1 : "Casio Balloon"  (Pooyan-style 8-color arcade action)
  - default/PVPANIC.PV1 : "Space Panic PV" (1983 ladder-and-pit platformer)
  - default/PVDUEL.PV1  : "Casio Arena 2P" (2P simultaneous matrix-joypad mech duel + Solo AI)

Hardware accuracy (NEC D65010G031):
  - Z80A @ 3.58 MHz, IM1 IRQ @ $0038 (cleared by IN A,($FC))
  - $0000-$1FFF: Z80 code & data tables
  - $2000-$3FFF: 256 x 32-byte RGB111 ROM tiles (OUT ($FF), $20 selects $2000 bank)
  - $B800-$BAFF: 32x24 Tilemap VRAM (visible cols 2..29 = 224x192)
  - $BB00-$BBFF: Work RAM & Stack ($BBFF)
  - $BC00-$BFFF: 32 PCG RAM tiles ($E0-$FF)
  - $F8-$FA: 3-channel square-wave PSG (freq = 3496 / (63 - (v & 63)), $3F = mute)
  - $FD: 2-Player Joystick Matrix (b0=SEL/STR, b1=D/R, b2=L/U, b3=A/B)
"""
import os
import struct

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "default")


class AsmZ80:
    """Minimal self-contained Z80 assembler for 16 KiB PV-1000 cartridges."""
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (offset, kind, label)

    def pc(self):
        return self.org + len(self.buf)

    def pad_to(self, addr, fill=0x00):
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

    def dw(self, v):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), "abs16", v))
            self.buf.extend(b"\x00\x00")
        else:
            self.buf.extend(struct.pack("<H", v & 0xFFFF))

    def _u8(self, v):
        self.buf.append(v & 0xFF)

    def _u16(self, v):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), "abs16", v))
            self.buf.extend(b"\x00\x00")
        else:
            self.buf.extend(struct.pack("<H", v & 0xFFFF))

    def _rel(self, lbl):
        self.fixups.append((len(self.buf), "rel8", lbl))
        self.buf.append(0)

    # Core Z80 instructions
    def nop(self): self.db(0x00)
    def di(self): self.db(0xF3)
    def ei(self): self.db(0xFB)
    def im1(self): self.db(0xED, 0x56)
    def halt(self): self.db(0x76)
    def ret(self): self.db(0xC9)
    def ret_z(self): self.db(0xC8)
    def ret_nz(self): self.db(0xC0)
    def ret_c(self): self.db(0xD8)
    def ret_nc(self): self.db(0xD0)
    def reti(self): self.db(0xED, 0x4D)
    def ex_de_hl(self): self.db(0xEB)
    def ldir(self): self.db(0xED, 0xB0)

    def push_af(self): self.db(0xF5)
    def pop_af(self): self.db(0xF1)
    def push_bc(self): self.db(0xC5)
    def pop_bc(self): self.db(0xC1)
    def push_de(self): self.db(0xD5)
    def pop_de(self): self.db(0xD1)
    def push_hl(self): self.db(0xE5)
    def pop_hl(self): self.db(0xE1)

    def ld_sp(self, v): self.db(0x31); self._u16(v)
    def ld_hl(self, v): self.db(0x21); self._u16(v)
    def ld_de(self, v): self.db(0x11); self._u16(v)
    def ld_bc(self, v): self.db(0x01); self._u16(v)

    def ld_a(self, v): self.db(0x3E); self._u8(v)
    def ld_b(self, v): self.db(0x06); self._u8(v)
    def ld_c(self, v): self.db(0x0E); self._u8(v)
    def ld_d(self, v): self.db(0x16); self._u8(v)
    def ld_e(self, v): self.db(0x1E); self._u8(v)
    def ld_h(self, v): self.db(0x26); self._u8(v)
    def ld_l(self, v): self.db(0x2E); self._u8(v)

    def ld_a_mem(self, addr): self.db(0x3A); self._u16(addr)
    def ld_mem_a(self, addr): self.db(0x32); self._u16(addr)
    def ld_a_hl(self): self.db(0x7E)
    def ld_hl_a(self): self.db(0x77)
    def ld_hl_imm(self, v): self.db(0x36); self._u8(v)
    def ld_hl_b(self): self.db(0x70)
    def ld_hl_c(self): self.db(0x71)
    def ld_hl_e(self): self.db(0x73)
    def ld_a_de(self): self.db(0x1A)
    def ld_de_a(self): self.db(0x12)
    def ld_b_hl(self): self.db(0x46)
    def ld_c_hl(self): self.db(0x4E)
    def ld_d_hl(self): self.db(0x56)
    def ld_e_hl(self): self.db(0x5E)

    def ld_a_b(self): self.db(0x78)
    def ld_a_c(self): self.db(0x79)
    def ld_a_d(self): self.db(0x7A)
    def ld_a_e(self): self.db(0x7B)
    def ld_a_h(self): self.db(0x7C)
    def ld_a_l(self): self.db(0x7D)
    def ld_b_a(self): self.db(0x47)
    def ld_c_a(self): self.db(0x4F)
    def ld_d_a(self): self.db(0x57)
    def ld_e_a(self): self.db(0x5F)
    def ld_h_a(self): self.db(0x67)
    def ld_l_a(self): self.db(0x6F)
    def ld_b_c(self): self.db(0x41)
    def ld_b_d(self): self.db(0x42)
    def ld_c_e(self): self.db(0x4B)
    def ld_d_b(self): self.db(0x50)
    def ld_e_c(self): self.db(0x59)

    def inc_a(self): self.db(0x3C)
    def dec_a(self): self.db(0x3D)
    def inc_b(self): self.db(0x04)
    def dec_b(self): self.db(0x05)
    def inc_c(self): self.db(0x0C)
    def dec_c(self): self.db(0x0D)
    def inc_d(self): self.db(0x14)
    def dec_d(self): self.db(0x15)
    def inc_e(self): self.db(0x1C)
    def dec_e(self): self.db(0x1D)
    def inc_hl(self): self.db(0x23)
    def dec_hl(self): self.db(0x2B)
    def inc_de(self): self.db(0x13)
    def inc_bc(self): self.db(0x03)
    def dec_bc(self): self.db(0x0B)
    def inc_mhl(self): self.db(0x34)
    def dec_mhl(self): self.db(0x35)

    def add_a_imm(self, v): self.db(0xC6); self._u8(v)
    def add_a_a(self): self.db(0x87)
    def add_a_b(self): self.db(0x80)
    def add_a_c(self): self.db(0x81)
    def add_a_d(self): self.db(0x82)
    def add_a_e(self): self.db(0x83)
    def add_a_l(self): self.db(0x85)
    def add_hl_bc(self): self.db(0x09)
    def add_hl_de(self): self.db(0x19)
    def add_hl_hl(self): self.db(0x29)
    def sub_imm(self, v): self.db(0xD6); self._u8(v)
    def sub_b(self): self.db(0x90)
    def sub_c(self): self.db(0x91)
    def sub_d(self): self.db(0x92)
    def sub_e(self): self.db(0x93)
    def and_imm(self, v): self.db(0xE6); self._u8(v)
    def or_imm(self, v): self.db(0xF6); self._u8(v)
    def or_a(self): self.db(0xB7)
    def or_b(self): self.db(0xB0)
    def or_c(self): self.db(0xB1)
    def xor_a(self): self.db(0xAF)
    def xor_imm(self, v): self.db(0xEE); self._u8(v)
    def cp_imm(self, v): self.db(0xFE); self._u8(v)
    def cp_b(self): self.db(0xB8)
    def cp_c(self): self.db(0xB9)
    def cp_d(self): self.db(0xBA)
    def cp_e(self): self.db(0xBB)
    def cp_hl(self): self.db(0xBE)
    def rlca(self): self.db(0x07)
    def rrca(self): self.db(0x0F)
    def srl_a(self): self.db(0xCB, 0x3F)
    def sla_a(self): self.db(0xCB, 0x27)
    def bit_a(self, b): self.db(0xCB, 0x47 | ((b & 7) << 3))

    def out_n_a(self, port): self.db(0xD3); self._u8(port)
    def in_a_n(self, port): self.db(0xDB); self._u8(port)

    def jp(self, lbl): self.db(0xC3); self._u16(lbl)
    def jp_z(self, lbl): self.db(0xCA); self._u16(lbl)
    def jp_nz(self, lbl): self.db(0xC2); self._u16(lbl)
    def jp_c(self, lbl): self.db(0xDA); self._u16(lbl)
    def jp_nc(self, lbl): self.db(0xD2); self._u16(lbl)
    def jr(self, lbl): self.db(0x18); self._rel(lbl)
    def jr_z(self, lbl): self.db(0x28); self._rel(lbl)
    def jr_nz(self, lbl): self.db(0x20); self._rel(lbl)
    def jr_c(self, lbl): self.db(0x38); self._rel(lbl)
    def jr_nc(self, lbl): self.db(0x30); self._rel(lbl)
    def djnz(self, lbl): self.db(0x10); self._rel(lbl)
    def call(self, lbl): self.db(0xCD); self._u16(lbl)
    def call_z(self, lbl): self.db(0xCC); self._u16(lbl)
    def call_nz(self, lbl): self.db(0xC4); self._u16(lbl)

    def finish_code(self, max_addr=0x2000):
        out = bytearray(self.buf)
        for off, kind, lbl in self.fixups:
            assert lbl in self.labels, f"Missing label {lbl}"
            tgt = self.labels[lbl]
            if kind == "abs16":
                struct.pack_into("<H", out, off, tgt)
            elif kind == "rel8":
                disp = tgt - (self.org + off + 1)
                assert -128 <= disp <= 127, f"JR out of range to {lbl}: {disp}"
                out[off] = disp & 0xFF
        assert len(out) <= max_addr, f"Code overflow: {len(out):#x} > {max_addr:#x}"
        out.extend(b"\x00" * (max_addr - len(out)))
        return out


# =============================================================================
# Authentic 32-Byte RGB111 Tile Builder (+0..7 unused, +8..15 R, +16..23 G, +24..31 B)
# Palette indices: 0=Blk 1=Red 2=Grn 3=Yel 4=Blu 5=Mag 6=Cyn 7=Wht
# =============================================================================
COLOR_MAP = {
    ".": 0, "0": 0,
    "R": 1, "1": 1,
    "G": 2, "2": 2,
    "Y": 3, "3": 3,
    "B": 4, "4": 4,
    "M": 5, "5": 5,
    "C": 6, "6": 6,
    "W": 7, "7": 7,
}


def make_pv_tile(rows):
    assert len(rows) == 8
    r_p = bytearray(8)
    g_p = bytearray(8)
    b_p = bytearray(8)
    for y, row in enumerate(rows):
        assert len(row) == 8
        rv = gv = bv = 0
        for x, ch in enumerate(row):
            col = COLOR_MAP[ch]
            bit = 0x80 >> x
            if col & 1: rv |= bit
            if col & 2: gv |= bit
            if col & 4: bv |= bit
        r_p[y] = rv
        g_p[y] = gv
        b_p[y] = bv
    return bytes(8) + bytes(r_p) + bytes(g_p) + bytes(b_p)


FONT_8X8 = {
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
    "E": [0x7E,0x60,0x60,0x78,0x60,0x60,0x7E,0x00],
    "F": [0x7E,0x60,0x60,0x78,0x60,0x60,0x60,0x00],
    "G": [0x3C,0x66,0x60,0x6E,0x66,0x66,0x3E,0x00],
    "H": [0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00],
    "I": [0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00],
    "K": [0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00],
    "L": [0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00],
    "M": [0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00],
    "N": [0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00],
    "O": [0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00],
    "P": [0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00],
    "R": [0x7C,0x66,0x66,0x7C,0x6C,0x66,0x66,0x00],
    "S": [0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00],
    "T": [0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00],
    "U": [0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00],
    "V": [0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00],
    "W": [0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00],
    "Y": [0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00],
    "-": [0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00],
    ":": [0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00],
    "!": [0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00],
}


def make_font_tile(ch, fg_col=7, bg_col=0):
    glyph = FONT_8X8.get(ch, FONT_8X8[" "])
    rows = []
    inv_map = {0:".", 1:"R", 2:"G", 3:"Y", 4:"B", 5:"M", 6:"C", 7:"W"}
    fc, bc = inv_map[fg_col], inv_map[bg_col]
    for y in range(8):
        b = glyph[y]
        rows.append("".join(fc if (b & (0x80 >> x)) else bc for x in range(8)))
    return make_pv_tile(rows)


def build_base_tileset(fg_text=7, bg_text=4):
    """Build 256-tile (8192 B) RGB111 tileset with ASCII 0x20..0x5F + custom sprites at 0x60.."""
    bank = bytearray(8192)
    # Tile 0x00 = pure black space
    # Fill ASCII 0x20..0x5F with crisp HUD font (fg on bg)
    for code in range(0x20, 0x60):
        ch = chr(code)
        t = make_font_tile(ch, fg_col=fg_text, bg_col=bg_text)
        bank[code * 32:(code + 1) * 32] = t
    # Alternate bright yellow digits 0x10..0x19 on bg_text
    for d in range(10):
        t = make_font_tile(str(d), fg_col=3, bg_col=bg_text)
        bank[(0x10 + d) * 32:(0x11 + d) * 32] = t
    return bank


def set_tile(bank, code, rows):
    bank[code * 32:(code + 1) * 32] = make_pv_tile(rows)


def emit_common_z80(a):
    """Emit shared PV-1000 Z80 helpers:
      - wait_vb: waits for VBLANK IRQ flag at RAM_VB
      - put_tile: B=col(2..29), C=row(0..23), A=tile -> writes $B800 + row*32 + col
      - get_tile: B=col, C=row -> A = tile at $B800 + row*32 + col
      - print_str: HL=null-terminated ASCII, B=col, C=row
      - read_pads: reads $FD matrix into RAM_P1 and RAM_P2:
                   b0=D, b1=R, b2=L, b3=U, b4=A, b5=B, b6=SEL, b7=START
      - print_score: A=score(0..99), B=col, C=row (uses yellow digits 0x10..0x19)
    """
    # RAM variables at $BB00..$BB3F
    RAM_VB  = 0xBB00
    RAM_FR  = 0xBB01
    RAM_P1  = 0xBB02
    RAM_P2  = 0xBB03

    a.label("wait_vb")
    a.ld_a_mem(RAM_VB)
    a.or_a()
    a.jr_z("wait_vb")
    a.xor_a()
    a.ld_mem_a(RAM_VB)
    a.ret()

    # addr_bc: B=col(0..31), C=row(0..23) -> HL = $B800 + C*32 + B
    a.label("addr_bc")
    a.ld_a_c()
    a.ld_l_a()
    a.ld_h(0)
    a.add_hl_hl()
    a.add_hl_hl()
    a.add_hl_hl()
    a.add_hl_hl()
    a.add_hl_hl()
    a.ld_a_l()
    a.add_a_b()
    a.ld_l_a()
    a.ld_a_h()
    a.add_a_imm(0xB8)
    a.ld_h_a()
    a.ret()

    a.label("put_tile")
    a.push_af()
    a.call("addr_bc")
    a.pop_af()
    a.ld_hl_a()
    a.ret()

    a.label("get_tile")
    a.call("addr_bc")
    a.ld_a_hl()
    a.ret()

    a.label("print_str")
    a.push_hl()
    a.call("addr_bc")
    a.ex_de_hl()
    a.pop_hl()
    a.label("ps_lp")
    a.ld_a_hl()
    a.or_a()
    a.ret_z()
    a.ld_de_a()
    a.inc_hl()
    a.inc_de()
    a.jr("ps_lp")

    a.label("print_score")
    # A=0..99, B=col, C=row
    a.push_bc()
    a.ld_d(0)
    a.label("psc_div")
    a.cp_imm(10)
    a.jr_c("psc_dn")
    a.sub_imm(10)
    a.inc_d()
    a.jr("psc_div")
    a.label("psc_dn")
    a.ld_e_a()
    a.call("addr_bc")
    a.ld_a_d()
    a.add_a_imm(0x10)
    a.ld_hl_a()
    a.inc_hl()
    a.ld_a_e()
    a.add_a_imm(0x10)
    a.ld_hl_a()
    a.pop_bc()
    a.ret()

    # read_pads -> RAM_P1 & RAM_P2: b0=D, b1=R, b2=L, b3=U, b4=A, b5=B, b6=SEL, b7=STR
    a.label("read_pads")
    a.ld_d(0) # P1 acc
    a.ld_e(0) # P2 acc
    # Row 0x02: b0=P1_D, b1=P1_R, b2=P2_D, b3=P2_R
    a.ld_a(0x02); a.out_n_a(0xFD); a.in_a_n(0xFD)
    a.ld_b_a()
    a.and_imm(0x03); a.or_imm(0); a.ld_d_a()
    a.ld_a_b(); a.srl_a(); a.srl_a(); a.and_imm(0x03); a.ld_e_a()
    # Row 0x04: b0=P1_L, b1=P1_U, b2=P2_L, b3=P2_U -> bits 2..3
    a.ld_a(0x04); a.out_n_a(0xFD); a.in_a_n(0xFD)
    a.ld_b_a()
    a.and_imm(0x03); a.sla_a(); a.sla_a(); a.or_imm(0); a.add_a_d(); a.ld_d_a()
    a.ld_a_b(); a.and_imm(0x0C); a.add_a_e(); a.ld_e_a()
    # Row 0x08: b0=P1_A, b1=P1_B, b2=P2_A, b3=P2_B -> bits 4..5
    a.ld_a(0x08); a.out_n_a(0xFD); a.in_a_n(0xFD)
    a.ld_b_a()
    a.and_imm(0x03); a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a(); a.add_a_d(); a.ld_d_a()
    a.ld_a_b(); a.and_imm(0x0C); a.sla_a(); a.sla_a(); a.add_a_e(); a.ld_e_a()
    # Row 0x01: b0=P1_SEL, b1=P1_STR, b2=P2_SEL, b3=P2_STR -> bits 6..7
    a.ld_a(0x01); a.out_n_a(0xFD); a.in_a_n(0xFD)
    a.ld_b_a()
    a.and_imm(0x03); a.rrca(); a.rrca(); a.add_a_d(); a.ld_d_a()
    a.ld_a_b(); a.and_imm(0x0C); a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a(); a.add_a_e(); a.ld_e_a()
    a.ld_a_d(); a.ld_mem_a(RAM_P1)
    a.ld_a_e(); a.ld_mem_a(RAM_P2)
    a.ret()

    # Clear entire 32x24 tilemap ($B800-$BAFF) with tile A
    a.label("clear_vram")
    a.ld_hl(0xB800)
    a.ld_bc(768)
    a.label("cv_lp")
    a.ld_hl_a()
    a.inc_hl()
    a.dec_bc()
    a.ld_d_a()
    a.ld_a_b()
    a.or_c()
    a.ld_a_d()
    a.jr_nz("cv_lp")
    a.ret()


# =============================================================================
# GAME 1: PVPOOYN.PV1 ("CASIO BALLOON" — Pooyan-Style 8-Color Arcade Action)
# =============================================================================
def build_pvpooyn():
    bank = build_base_tileset(fg_text=7, bg_text=4)
    # Custom 8-color RGB111 tiles
    T_SKY    = 0x60
    T_STAR   = 0x61
    T_LEAF   = 0x62
    T_CLIFF  = 0x63
    T_ROPE   = 0x64
    T_GOND_T = 0x65 # Gondola top (arch + rider)
    T_GOND_B = 0x66 # Gondola basket
    T_ARROW  = 0x67 # Golden flying arrow
    T_BAL_R  = 0x68 # Red balloon
    T_BAL_M  = 0x69 # Magenta balloon
    T_BAL_Y  = 0x6A # Yellow balloon
    T_WOLF   = 0x6B # Wolf rider dangling under balloon
    T_POP    = 0x6C # Balloon pop burst
    T_GRASS  = 0x6D # Lush ground grass

    set_tile(bank, T_SKY,    ["........"]*8)
    set_tile(bank, T_STAR,   ["........","...W....","........","........","........","......C.","........","........"])
    set_tile(bank, T_LEAF,   [
        "GGGGGGGG",
        "GYGGGGYG",
        "GGGGGGGG",
        "GGYGGYGG",
        "GGGGGGGG",
        "G.GGGG.G",
        "..G..G..",
        "........",
    ])
    set_tile(bank, T_CLIFF,  [
        "YYYYYYYY",
        "RRRRRRRY",
        "RRRRRRRY",
        "YYYYYYYY",
        "RRRYRRRR",
        "RRRYRRRR",
        "YYYYYYYY",
        "RRRRRRRY",
    ])
    set_tile(bank, T_ROPE,   [
        "...YY...",
        "...YY...",
        "...YY...",
        "...YY...",
        "...YY...",
        "...YY...",
        "...YY...",
        "...YY...",
    ])
    set_tile(bank, T_GOND_T, [
        "..YYYY..",
        ".Y....Y.",
        "Y.WWWW.Y",
        "Y.WMMW.Y",
        "Y.WWWW.Y",
        "Y..MM..Y",
        "YYYYYYYY",
        "CCCCCCCC",
    ])
    set_tile(bank, T_GOND_B, [
        "CWWCCWWC",
        "CCCCCCCC",
        "CYYCCYYC",
        "CCCCCCCC",
        ".CCCCCC.",
        "..CCCC..",
        "........",
        "........",
    ])
    set_tile(bank, T_ARROW,  [
        "........",
        "..Y.....",
        ".YY.....",
        "YYYYYYWW",
        ".YY.....",
        "..Y.....",
        "........",
        "........",
    ])
    set_tile(bank, T_BAL_R,  [
        "..RRRR..",
        ".RRWWRR.",
        "RRWRRRRR",
        "RRRRRRRR",
        "RRRRRRRR",
        ".RRRRRR.",
        "..RRRR..",
        "...YY...",
    ])
    set_tile(bank, T_BAL_M,  [
        "..MMMM..",
        ".MMWWMM.",
        "MMWMMMMM",
        "MMMMMMMM",
        "MMMMMMMM",
        ".MMMMMM.",
        "..MMMM..",
        "...CC...",
    ])
    set_tile(bank, T_BAL_Y,  [
        "..YYYY..",
        ".YYWWYY.",
        "YYWYYYYY",
        "YYYYYYYY",
        "YYYYYYYY",
        ".YYYYYY.",
        "..YYYY..",
        "...RR...",
    ])
    set_tile(bank, T_WOLF,   [
        "...YY...",
        "..CCCC..",
        ".CWCCWC.",
        ".CCCCCC.",
        "..CWWC..",
        ".CC..CC.",
        ".R....R.",
        "........",
    ])
    set_tile(bank, T_POP,    [
        "Y..W..Y.",
        ".Y.W.Y..",
        "..RRR...",
        "WWWRRWWW",
        "..RRR...",
        ".Y.W.Y..",
        "Y..W..Y.",
        "........",
    ])
    set_tile(bank, T_GRASS,  [
        "GGGGGGGG",
        "GYGGGGYG",
        "GGGGGGGG",
        "RRRRRRRR",
        "RRYYRRYY",
        "RRRRRRRR",
        "YYRRYYRR",
        "RRRRRRRR",
    ])

    a = AsmZ80(0x0000)
    RAM_VB   = 0xBB00
    RAM_FR   = 0xBB01
    RAM_P1   = 0xBB02
    RAM_GY   = 0xBB10  # Gondola row (4..19)
    RAM_OGY  = 0xBB11
    RAM_AX   = 0xBB12  # Arrow col (0=inactive, 3..25)
    RAM_AY   = 0xBB13
    RAM_OAX  = 0xBB14
    RAM_OAY  = 0xBB15
    RAM_SC   = 0xBB16  # Score (0..99)
    RAM_SFX  = 0xBB17
    RAM_MUS  = 0xBB18
    # 4 Balloons: (col, row, color_tile, pop_timer) at $BB20..$BB2F
    RAM_B0   = 0xBB20

    # Reset @ $0000
    a.di()
    a.jp("start")
    a.pad_to(0x0038)
    # IM1 IRQ @ $0038
    a.push_af()
    a.in_a_n(0xFC) # Ack IRQ
    a.ld_a(1); a.ld_mem_a(RAM_VB)
    a.ld_a_mem(RAM_FR); a.inc_a(); a.ld_mem_a(RAM_FR)
    a.pop_af()
    a.ei()
    a.reti()

    a.label("start")
    a.ld_sp(0xBBFF)
    a.im1()
    a.ld_a(0xB8); a.out_n_a(0xFE) # Tilemap $B800
    a.ld_a(0x20); a.out_n_a(0xFF) # ROM tiles at $2000, border black
    a.ld_a(0x3F); a.out_n_a(0xF8); a.out_n_a(0xF9); a.out_n_a(0xFA)
    a.ld_a(0x00); a.out_n_a(0xFB)
    a.ld_a(0xFF); a.out_n_a(0xFC)

    # Clear Work RAM $BB00-$BB40
    a.ld_hl(0xBB00); a.ld_b(0x40); a.xor_a()
    a.label("cram"); a.ld_hl_a(); a.inc_hl(); a.djnz("cram")

    # Fill playfield with dark night sky
    a.ld_a(T_SKY); a.call("clear_vram")

    # Top blue HUD bar (rows 0..1)
    a.ld_hl(0xB800); a.ld_b(64); a.ld_a(0x20)
    a.label("hudf"); a.ld_hl_a(); a.inc_hl(); a.djnz("hudf")
    a.ld_hl("str_title"); a.ld_b(3); a.ld_c(0); a.call("print_str")
    a.ld_hl("str_sc");    a.ld_b(20); a.ld_c(0); a.call("print_str")

    # Row 2: lush pine canopy (cols 2..27) + cliff top (28..29)
    a.ld_b(2)
    a.label("leaf_lp")
    a.ld_c(2); a.ld_a(T_LEAF); a.call("put_tile")
    a.inc_b(); a.ld_a_b(); a.cp_imm(28); a.jr_nz("leaf_lp")

    # Right cliff wall (cols 28..29, rows 2..22) + rope col 26
    a.ld_c(2)
    a.label("clf_lp")
    a.ld_b(28); a.ld_a(T_CLIFF); a.call("put_tile")
    a.ld_b(29); a.ld_a(T_CLIFF); a.call("put_tile")
    a.ld_b(26); a.ld_a(T_ROPE);  a.call("put_tile")
    a.inc_c(); a.ld_a_c(); a.cp_imm(23); a.jr_nz("clf_lp")

    # Bottom lush ground (row 23, cols 2..29)
    a.ld_b(2)
    a.label("grs_lp")
    a.ld_c(23); a.ld_a(T_GRASS); a.call("put_tile")
    a.inc_b(); a.ld_a_b(); a.cp_imm(30); a.jr_nz("grs_lp")

    # Sprinkle crisp stars in the sky
    for sc, sr in ((5,6),(12,5),(19,8),(8,14),(16,17),(22,12)):
        a.ld_b(sc); a.ld_c(sr); a.ld_a(T_STAR); a.call("put_tile")

    # Init gondola & 4 balloons
    a.ld_a(11); a.ld_mem_a(RAM_GY); a.ld_mem_a(RAM_OGY)
    a.ld_hl(RAM_B0)
    for bc, br, bt in ((6, 20, T_BAL_R), (11, 14, T_BAL_M), (16, 18, T_BAL_Y), (21, 9, T_BAL_R)):
        a.ld_hl_imm(bc); a.inc_hl()
        a.ld_hl_imm(br); a.inc_hl()
        a.ld_hl_imm(bt); a.inc_hl()
        a.ld_hl_imm(0);  a.inc_hl()

    a.call("draw_gondola")
    a.ld_a(0); a.ld_b(26); a.ld_c(0); a.call("print_score")
    a.ei()

    # ---- Main 60 Hz Loop ----
    a.label("loop")
    a.call("wait_vb")
    a.call("read_pads")

    # Gondola Up/Down every 3 frames
    a.ld_a_mem(RAM_FR); a.and_imm(3); a.jp_nz("skip_gmove")
    a.ld_a_mem(RAM_GY); a.ld_mem_a(RAM_OGY)
    a.ld_a_mem(RAM_P1); a.and_imm(0x08); a.jr_z("no_up") # U=bit3
    a.ld_a_mem(RAM_GY); a.cp_imm(4); a.jr_c("no_up"); a.dec_a(); a.ld_mem_a(RAM_GY)
    a.label("no_up")
    a.ld_a_mem(RAM_P1); a.and_imm(0x01); a.jr_z("no_dn") # D=bit0
    a.ld_a_mem(RAM_GY); a.cp_imm(20); a.jr_nc("no_dn"); a.inc_a(); a.ld_mem_a(RAM_GY)
    a.label("no_dn")
    a.ld_a_mem(RAM_GY); a.ld_b_a(); a.ld_a_mem(RAM_OGY); a.cp_b(); a.jr_z("skip_gmove")
    # Erase old gondola (replace with rope)
    a.ld_c_a(); a.ld_b(26); a.ld_a(T_ROPE); a.call("put_tile")
    a.inc_c();  a.ld_b(26); a.ld_a(T_ROPE); a.call("put_tile")
    a.call("draw_gondola")
    a.label("skip_gmove")

    # Fire golden arrow (A or B)
    a.ld_a_mem(RAM_P1); a.and_imm(0x30); a.jr_z("no_fire")
    a.ld_a_mem(RAM_AX); a.or_a(); a.jr_nz("no_fire")
    a.ld_a(25); a.ld_mem_a(RAM_AX)
    a.ld_a_mem(RAM_GY); a.ld_mem_a(RAM_AY)
    a.ld_a(54); a.out_n_a(0xF9) # Bright arrow twang on Ch1
    a.ld_a(8);  a.ld_mem_a(RAM_SFX)
    a.label("no_fire")

    # Move arrow left every 2 frames
    a.ld_a_mem(RAM_FR); a.and_imm(1); a.jp_nz("skip_arrow")
    a.ld_a_mem(RAM_AX); a.or_a(); a.jr_z("skip_arrow")
    a.ld_b_a(); a.ld_a_mem(RAM_AY); a.ld_c_a()
    a.ld_a(T_SKY); a.call("put_tile")
    a.dec_b(); a.ld_a_b(); a.cp_imm(3); a.jr_nc("arr_ok")
    a.xor_a(); a.ld_mem_a(RAM_AX); a.jr("skip_arrow")
    a.label("arr_ok")
    a.ld_mem_a(RAM_AX)
    a.ld_a(T_ARROW); a.call("put_tile")
    a.label("skip_arrow")

    # Update 4 Balloons every 6 frames (and check arrow hits every frame!)
    a.ld_hl(RAM_B0)
    a.ld_d(4)
    a.label("bal_lp")
    a.push_de()
    a.push_hl()
    # Read (col, row, tile, pop)
    a.ld_b_hl(); a.inc_hl()
    a.ld_c_hl(); a.inc_hl()
    a.ld_e_hl(); a.inc_hl()
    a.ld_a_hl() # pop timer
    a.or_a(); a.jp_z("bal_alive")
    # Popping countdown
    a.dec_a(); a.ld_hl_a()
    a.jp_nz("bal_next")
    # Clear pop & respawn at bottom
    a.ld_a(T_SKY); a.call("put_tile")
    a.pop_hl(); a.push_hl()
    a.inc_hl(); a.ld_hl_imm(21) # row = 21
    a.jp("bal_next")

    a.label("bal_alive")
    # Check arrow hit (|ax - bx| <= 1 and (ay == by or ay == by+1))
    a.ld_a_mem(RAM_AX); a.or_a(); a.jr_z("bal_move")
    a.sub_b(); a.add_a_imm(1); a.cp_imm(3); a.jr_nc("bal_move")
    a.ld_a_mem(RAM_AY); a.sub_c(); a.cp_imm(2); a.jr_nc("bal_move")
    # HIT!! Erase arrow + wolf, draw T_POP, score++, pop SFX!
    a.push_bc()
    a.ld_a_mem(RAM_AX); a.ld_b_a(); a.ld_a_mem(RAM_AY); a.ld_c_a()
    a.ld_a(T_SKY); a.call("put_tile")
    a.xor_a(); a.ld_mem_a(RAM_AX)
    a.pop_bc()
    a.ld_a(T_POP); a.call("put_tile")
    a.inc_c(); a.ld_a(T_SKY); a.call("put_tile")
    a.pop_hl(); a.push_hl()
    a.inc_hl(); a.inc_hl(); a.inc_hl(); a.ld_hl_imm(10)
    a.ld_a_mem(RAM_SC); a.inc_a(); a.cp_imm(100); a.jr_c("sc_ok"); a.xor_a()
    a.label("sc_ok")
    a.ld_mem_a(RAM_SC)
    a.ld_b(26); a.ld_c(0); a.call("print_score")
    a.ld_a(58); a.out_n_a(0xF9) # Pop chirp on Ch1
    a.ld_a(10); a.ld_mem_a(RAM_SFX)
    a.jp("bal_next")

    a.label("bal_move")
    a.ld_a_mem(RAM_FR); a.and_imm(7); a.jr_nz("bal_draw")
    # Erase old balloon + wolf
    a.ld_a(T_SKY); a.call("put_tile")
    a.inc_c(); a.ld_a(T_SKY); a.call("put_tile")
    a.dec_c(); a.dec_c()
    a.ld_a_c(); a.cp_imm(4); a.jr_nc("by_ok"); a.ld_c(21)
    a.label("by_ok")
    a.pop_hl(); a.push_hl()
    a.inc_hl(); a.ld_hl_c()

    a.label("bal_draw")
    a.ld_a_e(); a.call("put_tile")
    a.inc_c(); a.ld_a(T_WOLF); a.call("put_tile")

    a.label("bal_next")
    a.pop_hl()
    a.inc_hl(); a.inc_hl(); a.inc_hl(); a.inc_hl()
    a.pop_de()
    a.dec_d()
    a.jp_nz("bal_lp")

    # SFX decay on Ch1 + bouncy 2-channel Pooyan theme on Ch0 & Ch2!
    a.ld_a_mem(RAM_SFX); a.or_a(); a.jr_z("sfx_dn")
    a.dec_a(); a.ld_mem_a(RAM_SFX)
    a.jr_nz("sfx_dn")
    a.ld_a(0x3F); a.out_n_a(0xF9)
    a.label("sfx_dn")

    a.ld_a_mem(RAM_FR); a.and_imm(15); a.jp_nz("loop")
    a.ld_a_mem(RAM_MUS); a.inc_a(); a.and_imm(7); a.ld_mem_a(RAM_MUS)
    a.ld_hl("mel_tbl"); a.ld_d(0); a.ld_e_a(); a.add_hl_de()
    a.ld_a_hl(); a.out_n_a(0xF8)
    a.ld_a_mem(RAM_MUS); a.ld_hl("bas_tbl"); a.ld_d(0); a.ld_e_a(); a.add_hl_de()
    a.ld_a_hl(); a.out_n_a(0xFA)
    a.jp("loop")

    a.label("draw_gondola")
    a.ld_a_mem(RAM_GY); a.ld_c_a(); a.ld_b(26)
    a.ld_a(T_GOND_T); a.call("put_tile")
    a.inc_c(); a.ld_a(T_GOND_B); a.call("put_tile")
    a.ret()

    emit_common_z80(a)
    a.label("str_title"); a.db(b"CASIO BALLOON\x00")
    a.label("str_sc");    a.db(b"SCORE:\x00")
    # Cheerful major-key PV-1000 PSG note periods (63 - div)
    a.label("mel_tbl"); a.db(52, 54, 56, 54, 52, 49, 52, 56)
    a.label("bas_tbl"); a.db(34, 34, 41, 41, 38, 38, 41, 34)

    rom = a.finish_code(0x2000)
    rom.extend(bank)
    return bytes(rom)


# =============================================================================
# GAME 2: PVPANIC.PV1 ("SPACE PANIC PV" — 1983 Ladder & Pit Platformer)
# =============================================================================
def build_pvpanic():
    bank = build_base_tileset(fg_text=7, bg_text=1) # White on Red Casio header
    T_BG     = 0x60
    T_FLOOR  = 0x61 # Cyan/Yellow space girder
    T_LADDER = 0x62 # Bright Red ladder
    T_PIT    = 0x63 # Dug trap pit
    T_HERO   = 0x64 # White/Cyan astronaut
    T_ALIEN  = 0x65 # Magenta/Green space alien
    T_GEM    = 0x66 # Sparkling yellow bonus crystal
    T_WALL   = 0x67 # Blue side hull

    set_tile(bank, T_BG,     ["........"]*8)
    set_tile(bank, T_FLOOR,  [
        "CCCCCCCC",
        "CYYCCYYC",
        "CCYCCYCC",
        "CCCCCCCC",
        "BBBBBBBB",
        "........",
        "........",
        "........",
    ])
    set_tile(bank, T_LADDER, [
        ".R....R.",
        ".RRRRRR.",
        ".R....R.",
        ".RRRRRR.",
        ".R....R.",
        ".RRRRRR.",
        ".R....R.",
        ".RRRRRR.",
    ])
    set_tile(bank, T_PIT,    [
        "R......R",
        "R......R",
        "Y......Y",
        "........",
        "........",
        "........",
        "........",
        "........",
    ])
    set_tile(bank, T_HERO,   [
        "..WWWW..",
        ".WCCCCW.",
        ".WWWWWW.",
        "..CCCC..",
        ".WCCCCW.",
        "..CCCC..",
        "..W..W..",
        ".YY..YY.",
    ])
    set_tile(bank, T_ALIEN,  [
        ".G....G.",
        "..MMMM..",
        ".MYMMYM.",
        "MMMMMMMM",
        "MGMMMMGM",
        ".MMMMMM.",
        ".M.MM.M.",
        "M......M",
    ])
    set_tile(bank, T_GEM,    [
        "...YY...",
        "..YWWY..",
        ".YYWWYY.",
        "YYYYYYYY",
        ".YYYYYY.",
        "..YYYY..",
        "...YY...",
        "........",
    ])
    set_tile(bank, T_WALL,   [
        "BBBBBBBB",
        "BCBBBBBC",
        "BBBBBBBB",
        "BBCBBCBB",
        "BBBBBBBB",
        "BCBBBBBC",
        "BBBBBBBB",
        "BBCBBCBB",
    ])

    a = AsmZ80(0x0000)
    RAM_VB  = 0xBB00
    RAM_FR  = 0xBB01
    RAM_P1  = 0xBB02
    RAM_HX  = 0xBB10 # Hero col (4..27)
    RAM_HY  = 0xBB11 # Hero row (4, 8, 12, 16, 20)
    RAM_SC  = 0xBB12
    RAM_MUS = 0xBB13
    RAM_SFX = 0xBB14
    # 3 Aliens: (col, row, dir_dx, pause) at $BB20..$BB2B
    RAM_A0  = 0xBB20

    a.di()
    a.jp("start")
    a.pad_to(0x0038)
    a.push_af()
    a.in_a_n(0xFC)
    a.ld_a(1); a.ld_mem_a(RAM_VB)
    a.ld_a_mem(RAM_FR); a.inc_a(); a.ld_mem_a(RAM_FR)
    a.pop_af()
    a.ei()
    a.reti()

    a.label("start")
    a.ld_sp(0xBBFF)
    a.im1()
    a.ld_a(0xB8); a.out_n_a(0xFE)
    a.ld_a(0x20); a.out_n_a(0xFF)
    a.ld_a(0x3F); a.out_n_a(0xF8); a.out_n_a(0xF9); a.out_n_a(0xFA)
    a.ld_a(0x00); a.out_n_a(0xFB)
    a.ld_a(0xFF); a.out_n_a(0xFC)

    a.ld_hl(0xBB00); a.ld_b(0x40); a.xor_a()
    a.label("cram"); a.ld_hl_a(); a.inc_hl(); a.djnz("cram")

    a.ld_a(T_BG); a.call("clear_vram")

    # Top Red HUD bar (rows 0..1)
    a.ld_hl(0xB800); a.ld_b(64); a.ld_a(0x20)
    a.label("hudf"); a.ld_hl_a(); a.inc_hl(); a.djnz("hudf")
    a.ld_hl("str_title"); a.ld_b(3); a.ld_c(0); a.call("print_str")
    a.ld_hl("str_sc");    a.ld_b(20); a.ld_c(0); a.call("print_str")

    # Side hull walls (cols 2 & 29, rows 2..23)
    a.ld_c(2)
    a.label("wl_lp")
    a.ld_b(2);  a.ld_a(T_WALL); a.call("put_tile")
    a.ld_b(29); a.ld_a(T_WALL); a.call("put_tile")
    a.inc_c(); a.ld_a_c(); a.cp_imm(24); a.jr_nz("wl_lp")

    # 5 Platform floors at rows 5, 9, 13, 17, 21 (cols 3..28)
    for fr in (5, 9, 13, 17, 21):
        a.ld_b(3)
        a.label(f"fl_{fr}")
        a.ld_c(fr); a.ld_a(T_FLOOR); a.call("put_tile")
        a.inc_b(); a.ld_a_b(); a.cp_imm(29); a.jr_nz(f"fl_{fr}")

    # Vertical ladders connecting floors (cols 7, 15, 23)
    for lc, r0, r1 in ((7, 4, 21), (15, 4, 21), (23, 4, 21)):
        for r in range(r0, r1):
            a.ld_b(lc); a.ld_c(r); a.ld_a(T_LADDER); a.call("put_tile")

    # Bonus gold gems on platforms
    for gx, gy in ((5,4),(20,4),(11,8),(26,12),(10,16),(20,20)):
        a.ld_b(gx); a.ld_c(gy); a.ld_a(T_GEM); a.call("put_tile")

    # Init hero at bottom center (col 15, row 20) & 3 patrolling aliens
    a.ld_a(15); a.ld_mem_a(RAM_HX)
    a.ld_a(20); a.ld_mem_a(RAM_HY)
    a.ld_hl(RAM_A0)
    for ac, ar, ad in ((5, 4, 1), (24, 12, 0xFF), (9, 16, 1)):
        a.ld_hl_imm(ac); a.inc_hl()
        a.ld_hl_imm(ar); a.inc_hl()
        a.ld_hl_imm(ad); a.inc_hl()
        a.ld_hl_imm(0);  a.inc_hl()

    a.ld_b(15); a.ld_c(20); a.ld_a(T_HERO); a.call("put_tile")
    a.ld_a(0); a.ld_b(26); a.ld_c(0); a.call("print_score")
    a.ei()

    # ---- Main 60 Hz Loop ----
    a.label("loop")
    a.call("wait_vb")
    a.call("read_pads")

    # Hero movement every 5 frames
    a.ld_a_mem(RAM_FR); a.and_imm(7); a.jp_nz("do_aliens")
    a.ld_a_mem(RAM_HX); a.ld_b_a()
    a.ld_a_mem(RAM_HY); a.ld_c_a()
    a.call("restore_bg_bc") # Restore ladder or space under hero

    a.ld_a_mem(RAM_P1)
    a.ld_d_a()
    # Left (bit 2)
    a.and_imm(0x04); a.jr_z("pn_nl")
    a.ld_a_b(); a.cp_imm(4); a.jr_c("pn_nl"); a.dec_b()
    a.label("pn_nl")
    # Right (bit 1)
    a.ld_a_d(); a.and_imm(0x02); a.jr_z("pn_nr")
    a.ld_a_b(); a.cp_imm(28); a.jr_nc("pn_nr"); a.inc_b()
    a.label("pn_nr")
    # Up (bit 3) if on ladder col (7, 15, or 23)
    a.ld_a_d(); a.and_imm(0x08); a.jr_z("pn_nu")
    a.call("is_ladder_b"); a.jr_nz("pn_nu")
    a.ld_a_c(); a.cp_imm(5); a.jr_c("pn_nu"); a.dec_c()
    a.label("pn_nu")
    # Down (bit 0) if on ladder col
    a.ld_a_d(); a.and_imm(0x01); a.jr_z("pn_nd")
    a.call("is_ladder_b"); a.jr_nz("pn_nd")
    a.ld_a_c(); a.cp_imm(20); a.jr_nc("pn_nd"); a.inc_c()
    a.label("pn_nd")

    # Dig trap pit below hero with A/B (bits 4..5)
    a.ld_a_d(); a.and_imm(0x30); a.jr_z("pn_ndig")
    a.push_bc()
    a.inc_c()
    a.call("get_tile"); a.cp_imm(T_FLOOR); a.jr_nz("pn_dig_dn")
    a.ld_a(T_PIT); a.call("put_tile")
    a.ld_a(44); a.out_n_a(0xF9); a.ld_a(8); a.ld_mem_a(RAM_SFX)
    a.label("pn_dig_dn")
    a.pop_bc()
    a.label("pn_ndig")

    # Check if hero picked up a gold gem!
    a.call("get_tile"); a.cp_imm(T_GEM); a.jr_nz("pn_ngem")
    a.ld_a_mem(RAM_SC); a.add_a_imm(5); a.cp_imm(100); a.jr_c("gsc_ok"); a.xor_a()
    a.label("gsc_ok")
    a.ld_mem_a(RAM_SC)
    a.push_bc(); a.ld_b(26); a.ld_c(0); a.call("print_score"); a.pop_bc()
    a.ld_a(57); a.out_n_a(0xF9); a.ld_a(10); a.ld_mem_a(RAM_SFX)
    a.label("pn_ngem")

    a.ld_a_b(); a.ld_mem_a(RAM_HX)
    a.ld_a_c(); a.ld_mem_a(RAM_HY)
    a.ld_a(T_HERO); a.call("put_tile")

    # Update 3 patrolling aliens every 12 frames
    a.label("do_aliens")
    a.ld_a_mem(RAM_FR); a.and_imm(15); a.cp_imm(4); a.jp_nz("do_audio")
    a.ld_hl(RAM_A0); a.ld_d(3)
    a.label("al_lp")
    a.push_de(); a.push_hl()
    a.ld_b_hl(); a.inc_hl()
    a.ld_c_hl(); a.inc_hl()
    a.ld_e_hl() # dx (+1 or -1)
    a.call("restore_bg_bc")
    a.ld_a_b(); a.add_a_e()
    a.cp_imm(4); a.jr_c("al_rev")
    a.cp_imm(28); a.jr_nc("al_rev")
    a.ld_b_a(); a.jr("al_mv")
    a.label("al_rev")
    a.xor_a(); a.sub_e(); a.ld_e_a()
    a.ld_a_b(); a.add_a_e(); a.ld_b_a()
    a.label("al_mv")
    # If pit below alien -> score +10 and repair pit!
    a.inc_c(); a.call("get_tile"); a.dec_c()
    a.cp_imm(T_PIT); a.jr_nz("al_draw")
    a.inc_c(); a.ld_a(T_FLOOR); a.call("put_tile"); a.dec_c()
    a.ld_a_mem(RAM_SC); a.add_a_imm(10); a.cp_imm(100); a.jr_c("asc_ok"); a.xor_a()
    a.label("asc_ok")
    a.ld_mem_a(RAM_SC)
    a.push_bc(); a.ld_b(26); a.ld_c(0); a.call("print_score"); a.pop_bc()
    a.ld_a(59); a.out_n_a(0xF9); a.ld_a(12); a.ld_mem_a(RAM_SFX)
    a.ld_b(15) # Respawn alien center
    a.label("al_draw")
    a.pop_hl(); a.push_hl()
    a.ld_hl_b(); a.inc_hl(); a.ld_hl_c(); a.inc_hl(); a.ld_hl_e()
    a.ld_a(T_ALIEN); a.call("put_tile")
    a.pop_hl()
    a.inc_hl(); a.inc_hl(); a.inc_hl(); a.inc_hl()
    a.pop_de()
    a.dec_d()
    a.jp_nz("al_lp")

    # Audio tick
    a.label("do_audio")
    a.ld_a_mem(RAM_SFX); a.or_a(); a.jr_z("psfx_dn")
    a.dec_a(); a.ld_mem_a(RAM_SFX); a.jr_nz("psfx_dn")
    a.ld_a(0x3F); a.out_n_a(0xF9)
    a.label("psfx_dn")
    a.ld_a_mem(RAM_FR); a.and_imm(15); a.jp_nz("loop")
    a.ld_a_mem(RAM_MUS); a.inc_a(); a.and_imm(7); a.ld_mem_a(RAM_MUS)
    a.ld_hl("pmus_tbl"); a.ld_d(0); a.ld_e_a(); a.add_hl_de()
    a.ld_a_hl(); a.out_n_a(0xF8)
    a.jp("loop")

    # is_ladder_b: returns Z if B in {7, 15, 23}
    a.label("is_ladder_b")
    a.ld_a_b(); a.cp_imm(7); a.ret_z()
    a.cp_imm(15); a.ret_z()
    a.cp_imm(23); a.ret()

    # restore_bg_bc: restores T_LADDER on ladder cols or T_FLOOR on floor rows else T_BG
    a.label("restore_bg_bc")
    a.call("is_ladder_b"); a.jr_nz("rbg_fl")
    a.ld_a(T_LADDER); a.jp("put_tile")
    a.label("rbg_fl")
    a.ld_a_c(); a.cp_imm(5); a.jr_z("rbg_isfl")
    a.cp_imm(9); a.jr_z("rbg_isfl")
    a.cp_imm(13); a.jr_z("rbg_isfl")
    a.cp_imm(17); a.jr_z("rbg_isfl")
    a.cp_imm(21); a.jr_z("rbg_isfl")
    a.ld_a(T_BG); a.jp("put_tile")
    a.label("rbg_isfl")
    a.ld_a(T_FLOOR); a.jp("put_tile")

    emit_common_z80(a)
    a.label("str_title"); a.db(b"SPACE PANIC PV\x00")
    a.label("str_sc");    a.db(b"SCORE:\x00")
    a.label("pmus_tbl");  a.db(36, 40, 43, 40, 38, 42, 45, 42)

    rom = a.finish_code(0x2000)
    rom.extend(bank)
    return bytes(rom)


# =============================================================================
# GAME 3: PVDUEL.PV1 ("CASIO ARENA 2P" — 2P Simultaneous Matrix Mech Duel + AI)
# =============================================================================
def build_pvduel():
    bank = build_base_tileset(fg_text=7, bg_text=4) # White on Blue Casio HUD
    T_BG     = 0x60
    T_STAR   = 0x61
    T_BORDER = 0x62 # Green/Yellow arena trim
    T_BUNKER = 0x63 # Destructible Yellow/Red cover block
    T_P1_L   = 0x64 # Cyan P1 Battle Mech (left half)
    T_P1_R   = 0x65 # Cyan P1 Battle Mech (right half)
    T_P2_L   = 0x66 # Magenta P2 Battle Mech (left half)
    T_P2_R   = 0x67 # Magenta P2 Battle Mech (right half)
    T_BOLT1  = 0x68 # Cyan/White P1 plasma bolt
    T_BOLT2  = 0x69 # Magenta/Yellow P2 plasma bolt

    set_tile(bank, T_BG,     ["........"]*8)
    set_tile(bank, T_STAR,   ["........","....W...","........","........","........","........","........","........"])
    set_tile(bank, T_BORDER, [
        "GGGGGGGG",
        "GYGGGGYG",
        "GGGGGGGG",
        "........",
        "........",
        "GGGGGGGG",
        "GYGGGGYG",
        "GGGGGGGG",
    ])
    set_tile(bank, T_BUNKER, [
        ".YYYYYY.",
        "YRRRRRRY",
        "YRYYYYRY",
        "YRRRRRRY",
        "YRRRRRRY",
        "YRYYYYRY",
        "YRRRRRRY",
        ".YYYYYY.",
    ])
    set_tile(bank, T_P1_L,   [
        "......CC",
        ".....CWW",
        "....CCWW",
        "...CCCWC",
        "..CCCCWC",
        ".CCCCCCC",
        "CCYYCCCC",
        ".C..CC..",
    ])
    set_tile(bank, T_P1_R,   [
        "CC......",
        "WWC.....",
        "WWCC....",
        "CWCCC...",
        "CWCCCC..",
        "CCCCCCC.",
        "CCCCYYCC",
        "..CC..C.",
    ])
    set_tile(bank, T_P2_L,   [
        ".M..MM..",
        "MMYYMMMM",
        ".MMMMMMM",
        "..MMMMWM",
        "...MMMWM",
        "....MMWW",
        ".....MWW",
        "......MM",
    ])
    set_tile(bank, T_P2_R,   [
        "..MM..M.",
        "MMMMYYMM",
        "MMMMMMM.",
        "MWMMMM..",
        "MWMMM...",
        "WWMM....",
        "WWM.....",
        "MM......",
    ])
    set_tile(bank, T_BOLT1,  [
        "...CC...",
        "..CWWC..",
        "..CWWC..",
        "..CWWC..",
        "..CWWC..",
        "...CC...",
        "........",
        "........",
    ])
    set_tile(bank, T_BOLT2,  [
        "........",
        "........",
        "...MM...",
        "..MYYM..",
        "..MYYM..",
        "..MYYM..",
        "..MYYM..",
        "...MM...",
    ])

    a = AsmZ80(0x0000)
    RAM_VB   = 0xBB00
    RAM_FR   = 0xBB01
    RAM_P1   = 0xBB02
    RAM_P2   = 0xBB03
    RAM_P1X  = 0xBB10 # P1 left col (3..27)
    RAM_P2X  = 0xBB11 # P2 left col (3..27)
    RAM_B1X  = 0xBB12
    RAM_B1Y  = 0xBB13 # 0 = inactive
    RAM_B2X  = 0xBB14
    RAM_B2Y  = 0xBB15 # 0 = inactive
    RAM_S1   = 0xBB16
    RAM_S2   = 0xBB17
    RAM_P2H  = 0xBB18 # 1 once P2 presses any input on $FD
    RAM_SFX1 = 0xBB19
    RAM_SFX2 = 0xBB1A

    a.di()
    a.jp("start")
    a.pad_to(0x0038)
    a.push_af()
    a.in_a_n(0xFC)
    a.ld_a(1); a.ld_mem_a(RAM_VB)
    a.ld_a_mem(RAM_FR); a.inc_a(); a.ld_mem_a(RAM_FR)
    a.pop_af()
    a.ei()
    a.reti()

    a.label("start")
    a.ld_sp(0xBBFF)
    a.im1()
    a.ld_a(0xB8); a.out_n_a(0xFE)
    a.ld_a(0x20); a.out_n_a(0xFF)
    a.ld_a(0x3F); a.out_n_a(0xF8); a.out_n_a(0xF9); a.out_n_a(0xFA)
    a.ld_a(0x00); a.out_n_a(0xFB)
    a.ld_a(0xFF); a.out_n_a(0xFC)

    a.ld_hl(0xBB00); a.ld_b(0x40); a.xor_a()
    a.label("cram"); a.ld_hl_a(); a.inc_hl(); a.djnz("cram")

    a.ld_a(T_BG); a.call("clear_vram")

    # Top Blue HUD bar (rows 0..1)
    a.ld_hl(0xB800); a.ld_b(64); a.ld_a(0x20)
    a.label("hudf"); a.ld_hl_a(); a.inc_hl(); a.djnz("hudf")
    a.ld_hl("str_p1");    a.ld_b(3);  a.ld_c(0); a.call("print_str")
    a.ld_hl("str_title"); a.ld_b(11); a.ld_c(0); a.call("print_str")
    a.ld_hl("str_p2");    a.ld_b(23); a.ld_c(0); a.call("print_str")

    # Top & Bottom Green/Yellow arena trim (rows 2 and 23)
    a.ld_b(2)
    a.label("trm_lp")
    a.ld_c(2);  a.ld_a(T_BORDER); a.call("put_tile")
    a.ld_c(23); a.ld_a(T_BORDER); a.call("put_tile")
    a.inc_b(); a.ld_a_b(); a.cp_imm(30); a.jr_nz("trm_lp")

    # 3 Midline destructible Yellow/Red cover clusters (row 12)
    for bc in (6, 7, 8, 14, 15, 16, 17, 23, 24, 25):
        a.ld_b(bc); a.ld_c(12); a.ld_a(T_BUNKER); a.call("put_tile")

    # Arena starfield
    for sx, sy in ((4,6),(26,7),(11,9),(20,15),(6,17),(24,18)):
        a.ld_b(sx); a.ld_c(sy); a.ld_a(T_STAR); a.call("put_tile")

    # Init P1 & P2 at center (col 15)
    a.ld_a(15); a.ld_mem_a(RAM_P1X); a.ld_mem_a(RAM_P2X)
    a.call("draw_p1"); a.call("draw_p2")
    a.ld_a(0); a.ld_b(6);  a.ld_c(0); a.call("print_score")
    a.ld_a(0); a.ld_b(26); a.ld_c(0); a.call("print_score")
    a.ei()

    # ---- Main 60 Hz Loop ----
    a.label("loop")
    a.call("wait_vb")
    a.call("read_pads")

    # Detect human P2 activity on $FD
    a.ld_a_mem(RAM_P2); a.or_a(); a.jr_z("no_p2h")
    a.ld_a(1); a.ld_mem_a(RAM_P2H)
    a.label("no_p2h")

    # Move ships every 3 frames
    a.ld_a_mem(RAM_FR); a.and_imm(3); a.jp_nz("do_bolts")

    # P1 Move (L=bit2, R=bit1)
    a.ld_a_mem(RAM_P1X); a.ld_b_a()
    a.ld_a_mem(RAM_P1); a.and_imm(0x04); a.jr_z("p1_nl")
    a.ld_a_b(); a.cp_imm(4); a.jr_c("p1_nl"); a.dec_b()
    a.label("p1_nl")
    a.ld_a_mem(RAM_P1); a.and_imm(0x02); a.jr_z("p1_nr")
    a.ld_a_b(); a.cp_imm(27); a.jr_nc("p1_nr"); a.inc_b()
    a.label("p1_nr")
    a.ld_a_mem(RAM_P1X); a.cp_b(); a.jr_z("p1_fchk")
    a.push_bc(); a.ld_b_a(); a.ld_c(21); a.ld_a(T_BG); a.call("put_tile")
    a.inc_b(); a.ld_a(T_BG); a.call("put_tile"); a.pop_bc()
    a.ld_a_b(); a.ld_mem_a(RAM_P1X); a.call("draw_p1")

    a.label("p1_fchk")
    a.ld_a_mem(RAM_P1); a.and_imm(0x30); a.jr_z("do_p2")
    a.ld_a_mem(RAM_B1Y); a.or_a(); a.jr_nz("do_p2")
    a.ld_a_mem(RAM_P1X); a.ld_mem_a(RAM_B1X)
    a.ld_a(20); a.ld_mem_a(RAM_B1Y)
    a.ld_a(55); a.out_n_a(0xF8); a.ld_a(6); a.ld_mem_a(RAM_SFX1)

    # P2 Move (Human or Solo AI)
    a.label("do_p2")
    a.ld_a_mem(RAM_P2X); a.ld_b_a()
    a.ld_a_mem(RAM_P2H); a.or_a(); a.jr_z("p2_ai")
    a.ld_a_mem(RAM_P2); a.and_imm(0x04); a.jr_z("p2_nl")
    a.ld_a_b(); a.cp_imm(4); a.jr_c("p2_nl"); a.dec_b()
    a.label("p2_nl")
    a.ld_a_mem(RAM_P2); a.and_imm(0x02); a.jr_z("p2_nr")
    a.ld_a_b(); a.cp_imm(27); a.jr_nc("p2_nr"); a.inc_b()
    a.label("p2_nr")
    a.jr("p2_apply")

    a.label("p2_ai")
    a.ld_a_mem(RAM_P1X); a.cp_b(); a.jr_z("p2_apply")
    a.jr_c("p2_ail"); a.inc_b(); a.jr("p2_apply")
    a.label("p2_ail"); a.dec_b()

    a.label("p2_apply")
    a.ld_a_mem(RAM_P2X); a.cp_b(); a.jr_z("p2_fchk")
    a.push_bc(); a.ld_b_a(); a.ld_c(4); a.ld_a(T_BG); a.call("put_tile")
    a.inc_b(); a.ld_a(T_BG); a.call("put_tile"); a.pop_bc()
    a.ld_a_b(); a.ld_mem_a(RAM_P2X); a.call("draw_p2")

    a.label("p2_fchk")
    a.ld_a_mem(RAM_P2H); a.or_a(); a.jr_z("p2_aif")
    a.ld_a_mem(RAM_P2); a.and_imm(0x30); a.jr_z("do_bolts"); a.jr("p2_fire")
    a.label("p2_aif")
    a.ld_a_mem(RAM_FR); a.and_imm(31); a.jr_nz("do_bolts")
    a.label("p2_fire")
    a.ld_a_mem(RAM_B2Y); a.or_a(); a.jr_nz("do_bolts")
    a.ld_a_mem(RAM_P2X); a.ld_mem_a(RAM_B2X)
    a.ld_a(5); a.ld_mem_a(RAM_B2Y)
    a.ld_a(50); a.out_n_a(0xF9); a.ld_a(6); a.ld_mem_a(RAM_SFX2)

    # Move plasma bolts every 2 frames
    a.label("do_bolts")
    a.ld_a_mem(RAM_FR); a.and_imm(1); a.jp_nz("do_sfx")

    # Bolt 1 (upward)
    a.ld_a_mem(RAM_B1Y); a.or_a(); a.jp_z("do_b2")
    a.ld_c_a(); a.ld_a_mem(RAM_B1X); a.ld_b_a()
    a.ld_a(T_BG); a.call("put_tile")
    a.dec_c(); a.ld_a_c(); a.cp_imm(4); a.jr_nc("b1_chk")
    a.xor_a(); a.ld_mem_a(RAM_B1Y); a.jp("do_b2")
    a.label("b1_chk")
    # Hit bunker?
    a.call("get_tile"); a.cp_imm(T_BUNKER); a.jr_nz("b1_p2")
    a.ld_a(T_BG); a.call("put_tile")
    a.xor_a(); a.ld_mem_a(RAM_B1Y)
    a.ld_a(35); a.out_n_a(0xFA); a.ld_a(8); a.ld_mem_a(RAM_SFX1)
    a.jp("do_b2")
    a.label("b1_p2")
    a.ld_a_c(); a.cp_imm(4); a.jr_nz("b1_draw")
    a.ld_a_mem(RAM_P2X); a.ld_d_a(); a.ld_a_b(); a.sub_d(); a.cp_imm(2); a.jr_nc("b1_draw")
    # Hit P2!!
    a.xor_a(); a.ld_mem_a(RAM_B1Y)
    a.ld_a_mem(RAM_S1); a.inc_a(); a.cp_imm(100); a.jr_c("s1ok"); a.xor_a()
    a.label("s1ok"); a.ld_mem_a(RAM_S1)
    a.ld_b(6); a.ld_c(0); a.call("print_score")
    a.ld_a(28); a.out_n_a(0xFA); a.ld_a(12); a.ld_mem_a(RAM_SFX1)
    a.jp("do_b2")
    a.label("b1_draw")
    a.ld_a_c(); a.ld_mem_a(RAM_B1Y)
    a.ld_a(T_BOLT1); a.call("put_tile")

    # Bolt 2 (downward)
    a.label("do_b2")
    a.ld_a_mem(RAM_B2Y); a.or_a(); a.jp_z("do_sfx")
    a.ld_c_a(); a.ld_a_mem(RAM_B2X); a.ld_b_a()
    a.ld_a(T_BG); a.call("put_tile")
    a.inc_c(); a.ld_a_c(); a.cp_imm(22); a.jr_c("b2_chk")
    a.xor_a(); a.ld_mem_a(RAM_B2Y); a.jp("do_sfx")
    a.label("b2_chk")
    a.call("get_tile"); a.cp_imm(T_BUNKER); a.jr_nz("b2_p1")
    a.ld_a(T_BG); a.call("put_tile")
    a.xor_a(); a.ld_mem_a(RAM_B2Y)
    a.ld_a(35); a.out_n_a(0xFA); a.ld_a(8); a.ld_mem_a(RAM_SFX2)
    a.jp("do_sfx")
    a.label("b2_p1")
    a.ld_a_c(); a.cp_imm(21); a.jr_nz("b2_draw")
    a.ld_a_mem(RAM_P1X); a.ld_d_a(); a.ld_a_b(); a.sub_d(); a.cp_imm(2); a.jr_nc("b2_draw")
    # Hit P1!!
    a.xor_a(); a.ld_mem_a(RAM_B2Y)
    a.ld_a_mem(RAM_S2); a.inc_a(); a.cp_imm(100); a.jr_c("s2ok"); a.xor_a()
    a.label("s2ok"); a.ld_mem_a(RAM_S2)
    a.ld_b(26); a.ld_c(0); a.call("print_score")
    a.ld_a(28); a.out_n_a(0xFA); a.ld_a(12); a.ld_mem_a(RAM_SFX2)
    a.jp("do_sfx")
    a.label("b2_draw")
    a.ld_a_c(); a.ld_mem_a(RAM_B2Y)
    a.ld_a(T_BOLT2); a.call("put_tile")

    a.label("do_sfx")
    a.ld_a_mem(RAM_SFX1); a.or_a(); a.jr_z("sf1_dn")
    a.dec_a(); a.ld_mem_a(RAM_SFX1); a.jr_nz("sf1_dn")
    a.ld_a(0x3F); a.out_n_a(0xF8); a.out_n_a(0xFA)
    a.label("sf1_dn")
    a.ld_a_mem(RAM_SFX2); a.or_a(); a.jr_z("sf2_dn")
    a.dec_a(); a.ld_mem_a(RAM_SFX2); a.jr_nz("sf2_dn")
    a.ld_a(0x3F); a.out_n_a(0xF9); a.out_n_a(0xFA)
    a.label("sf2_dn")
    a.jp("loop")

    a.label("draw_p1")
    a.ld_a_mem(RAM_P1X); a.ld_b_a(); a.ld_c(21)
    a.ld_a(T_P1_L); a.call("put_tile"); a.inc_b(); a.ld_a(T_P1_R); a.call("put_tile")
    a.ret()

    a.label("draw_p2")
    a.ld_a_mem(RAM_P2X); a.ld_b_a(); a.ld_c(4)
    a.ld_a(T_P2_L); a.call("put_tile"); a.inc_b(); a.ld_a(T_P2_R); a.call("put_tile")
    a.ret()

    emit_common_z80(a)
    a.label("str_p1");    a.db(b"P1:\x00")
    a.label("str_title"); a.db(b"PV-1000 2P\x00")
    a.label("str_p2");    a.db(b"P2:\x00")

    rom = a.finish_code(0x2000)
    rom.extend(bank)
    return bytes(rom)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    for name, fn in (
        ("PVPOOYN.PV1", build_pvpooyn),
        ("PVPANIC.PV1", build_pvpanic),
        ("PVDUEL.PV1",  build_pvduel),
    ):
        data = fn()
        assert len(data) == 16384
        p = os.path.join(OUT_DIR, name)
        with open(p, "wb") as f:
            f.write(data)
        print(f"[UPV] Generated {p} ({len(data)} bytes)")


if __name__ == "__main__":
    main()
