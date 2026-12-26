#!/usr/bin/env python3
"""
Generate USMS assets:
  1. sms_io_vm_gen.h  (compiles sms_io_vm.c with vmcc.py + embeds PROGMEM code & data init)
  2. sms_os_gen.h     (clean-room Open SMS BIOS splash + interactive Mode 4 hardware check)
  3. default/SMSRUN.SMS   (8 KiB 1P Mode 4 side-scrolling action game: Emerald Dash)
  4. default/SMSDUEL.SMS  (8 KiB 2P Mode 4 arena game: Cyber Duel for [NET2P])
  5. default/GGSTAR.GG    (8 KiB 1P Game Gear 1:1 160x144 shooter: GG Star)
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
VMCC = REPO / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"

# =============================================================================
# 1. Compact 5x7 -> 8x8 ASCII Font (0x20..0x5F) for SMS Mode 4 Planar Tiles
# =============================================================================
FONT_5X7 = {
    ' ': [0x00,0x00,0x00,0x00,0x00,0x00,0x00],
    '!': [0x10,0x10,0x10,0x10,0x10,0x00,0x10],
    '-': [0x00,0x00,0x00,0x7C,0x00,0x00,0x00],
    '.': [0x00,0x00,0x00,0x00,0x00,0x18,0x18],
    '/': [0x04,0x08,0x08,0x10,0x20,0x20,0x40],
    ':': [0x00,0x18,0x18,0x00,0x18,0x18,0x00],
    '0': [0x38,0x44,0x4C,0x54,0x64,0x44,0x38],
    '1': [0x10,0x30,0x10,0x10,0x10,0x10,0x38],
    '2': [0x38,0x44,0x04,0x18,0x20,0x40,0x7C],
    '3': [0x38,0x44,0x04,0x18,0x04,0x44,0x38],
    '4': [0x08,0x18,0x28,0x48,0x7C,0x08,0x08],
    '5': [0x7C,0x40,0x78,0x04,0x04,0x44,0x38],
    '6': [0x38,0x40,0x78,0x44,0x44,0x44,0x38],
    '7': [0x7C,0x04,0x08,0x10,0x10,0x10,0x10],
    '8': [0x38,0x44,0x44,0x38,0x44,0x44,0x38],
    '9': [0x38,0x44,0x44,0x3C,0x04,0x08,0x30],
    'A': [0x38,0x44,0x44,0x7C,0x44,0x44,0x44],
    'B': [0x78,0x44,0x44,0x78,0x44,0x44,0x78],
    'C': [0x38,0x44,0x40,0x40,0x40,0x44,0x38],
    'D': [0x70,0x48,0x44,0x44,0x44,0x48,0x70],
    'E': [0x7C,0x40,0x40,0x78,0x40,0x40,0x7C],
    'F': [0x7C,0x40,0x40,0x78,0x40,0x40,0x40],
    'G': [0x38,0x44,0x40,0x5C,0x44,0x44,0x3C],
    'H': [0x44,0x44,0x44,0x7C,0x44,0x44,0x44],
    'I': [0x38,0x10,0x10,0x10,0x10,0x10,0x38],
    'J': [0x1C,0x08,0x08,0x08,0x48,0x48,0x30],
    'K': [0x44,0x48,0x50,0x60,0x50,0x48,0x44],
    'L': [0x40,0x40,0x40,0x40,0x40,0x40,0x7C],
    'M': [0x44,0x6C,0x54,0x54,0x44,0x44,0x44],
    'N': [0x44,0x64,0x54,0x4C,0x44,0x44,0x44],
    'O': [0x38,0x44,0x44,0x44,0x44,0x44,0x38],
    'P': [0x78,0x44,0x44,0x78,0x40,0x40,0x40],
    'Q': [0x38,0x44,0x44,0x44,0x54,0x48,0x34],
    'R': [0x78,0x44,0x44,0x78,0x50,0x48,0x44],
    'S': [0x3C,0x40,0x40,0x38,0x04,0x04,0x78],
    'T': [0x7C,0x10,0x10,0x10,0x10,0x10,0x10],
    'U': [0x44,0x44,0x44,0x44,0x44,0x44,0x38],
    'V': [0x44,0x44,0x44,0x44,0x44,0x28,0x10],
    'W': [0x44,0x44,0x44,0x54,0x54,0x6C,0x44],
    'X': [0x44,0x44,0x28,0x10,0x28,0x44,0x44],
    'Y': [0x44,0x44,0x28,0x10,0x10,0x10,0x10],
    'Z': [0x7C,0x04,0x08,0x10,0x20,0x40,0x7C],
}

def tile_4bpp_planar(rows_8x8):
    """Convert 8 strings of 8 hex digits ('0'..'F') into 32-byte SMS Mode 4 planar tile."""
    out = bytearray()
    for r in range(8):
        s = rows_8x8[r]
        b0 = b1 = b2 = b3 = 0
        for x in range(8):
            c = int(s[x], 16)
            bit = 1 << (7 - x)
            if c & 1: b0 |= bit
            if c & 2: b1 |= bit
            if c & 4: b2 |= bit
            if c & 8: b3 |= bit
        out.extend((b0, b1, b2, b3))
    return bytes(out)

def font_1bpp_table(chars):
    """Return raw 8-byte 1bpp bitmaps for a string of characters (expanded to 4bpp at boot)."""
    out = bytearray()
    for ch in chars:
        rows = FONT_5X7.get(ch, FONT_5X7[' '])
        for r in range(7):
            out.append(rows[r])
        out.append(0x00)
    return bytes(out)

# =============================================================================
# 2. Clean Two-Pass Z80 Assembler
# =============================================================================
class Z80Asm:
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (offset, kind, expr)

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        self.labels[name] = self.pc

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            elif isinstance(v, str):
                self.buf.extend(v.encode('ascii'))
            else:
                self.buf.append(v & 0xFF)

    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((len(self.buf), 'u16', v))
                self.buf.extend((0, 0))
            else:
                self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))

    def pad_to(self, addr, fill=0x00):
        n = addr - self.pc
        if n < 0:
            raise ValueError(f"pad_to({addr:#x}) overflow at PC={self.pc:#x}")
        self.buf.extend([fill] * n)

    def _u16(self, v):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), 'u16', v))
            self.buf.extend((0, 0))
        else:
            self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))

    def _rel(self, target):
        self.fixups.append((len(self.buf), 'rel', target))
        self.buf.append(0)

    def emit(self, *bs):
        self.buf.extend(b & 0xFF for b in bs)

    # Core Z80 instructions
    def nop(self):   self.emit(0x00)
    def di(self):    self.emit(0xF3)
    def ei(self):    self.emit(0xFB)
    def im1(self):   self.emit(0xED, 0x56)
    def halt(self):  self.emit(0x76)
    def ret(self):   self.emit(0xC9)
    def reti(self):  self.emit(0xED, 0x4D)
    def retn(self):  self.emit(0xED, 0x45)
    def ret_z(self): self.emit(0xC8)
    def ret_nz(self):self.emit(0xC0)
    def ret_c(self): self.emit(0xD8)
    def ret_nc(self):self.emit(0xD0)
    def ldir(self):  self.emit(0xED, 0xB0)
    def otir(self):  self.emit(0xED, 0xB3)
    def ex_de_hl(self): self.emit(0xEB)
    def cpl(self):   self.emit(0x2F)
    def rlca(self):  self.emit(0x07)
    def rrca(self):  self.emit(0x0F)
    def rla(self):   self.emit(0x17)
    def rra(self):   self.emit(0x1F)
    def srl_a(self): self.emit(0xCB, 0x3F)
    def sla_a(self): self.emit(0xCB, 0x27)
    def srl_b(self): self.emit(0xCB, 0x38)

    def push_af(self): self.emit(0xF5)
    def push_bc(self): self.emit(0xC5)
    def push_de(self): self.emit(0xD5)
    def push_hl(self): self.emit(0xE5)
    def pop_af(self):  self.emit(0xF1)
    def pop_bc(self):  self.emit(0xC1)
    def pop_de(self):  self.emit(0xD1)
    def pop_hl(self):  self.emit(0xE1)

    def ld_a_n(self, n):  self.emit(0x3E, n)
    def ld_b_n(self, n):  self.emit(0x06, n)
    def ld_c_n(self, n):  self.emit(0x0E, n)
    def ld_d_n(self, n):  self.emit(0x16, n)
    def ld_e_n(self, n):  self.emit(0x1E, n)
    def ld_h_n(self, n):  self.emit(0x26, n)
    def ld_l_n(self, n):  self.emit(0x2E, n)
    def ld_hl_ind_n(self, n): self.emit(0x36, n)

    def ld_bc_nn(self, nn): self.emit(0x01); self._u16(nn)
    def ld_de_nn(self, nn): self.emit(0x11); self._u16(nn)
    def ld_hl_nn(self, nn): self.emit(0x21); self._u16(nn)
    def ld_sp_nn(self, nn): self.emit(0x31); self._u16(nn)

    def ld_a_mem(self, nn): self.emit(0x3A); self._u16(nn)
    def ld_mem_a(self, nn): self.emit(0x32); self._u16(nn)
    def ld_hl_mem(self, nn): self.emit(0x2A); self._u16(nn)
    def ld_mem_hl(self, nn): self.emit(0x22); self._u16(nn)

    def ld_a_hl(self): self.emit(0x7E)
    def ld_hl_a(self): self.emit(0x77)
    def ld_a_de(self): self.emit(0x1A)
    def ld_de_a(self): self.emit(0x12)
    def ld_a_bc(self): self.emit(0x0A)
    def ld_bc_a(self): self.emit(0x02)
    def ld_b_a(self):  self.emit(0x47)
    def ld_c_a(self):  self.emit(0x4F)
    def ld_d_a(self):  self.emit(0x57)
    def ld_e_a(self):  self.emit(0x5F)
    def ld_h_a(self):  self.emit(0x67)
    def ld_l_a(self):  self.emit(0x6F)
    def ld_a_b(self):  self.emit(0x78)
    def ld_a_c(self):  self.emit(0x79)
    def ld_a_d(self):  self.emit(0x7A)
    def ld_a_e(self):  self.emit(0x7B)
    def ld_a_h(self):  self.emit(0x7C)
    def ld_a_l(self):  self.emit(0x7D)
    def ld_b_hl(self): self.emit(0x46)
    def ld_c_hl(self): self.emit(0x4E)
    def ld_d_hl(self): self.emit(0x56)
    def ld_e_hl(self): self.emit(0x5E)
    def ld_hl_b(self): self.emit(0x70)
    def ld_hl_c(self): self.emit(0x71)
    def ld_hl_d(self): self.emit(0x72)
    def ld_hl_e(self): self.emit(0x73)

    def inc_a(self):  self.emit(0x3C)
    def dec_a(self):  self.emit(0x3D)
    def inc_b(self):  self.emit(0x04)
    def dec_b(self):  self.emit(0x05)
    def inc_c(self):  self.emit(0x0C)
    def dec_c(self):  self.emit(0x0D)
    def inc_d(self):  self.emit(0x14)
    def dec_d(self):  self.emit(0x15)
    def inc_e(self):  self.emit(0x1C)
    def dec_e(self):  self.emit(0x1D)
    def inc_l(self):  self.emit(0x2C)
    def dec_l(self):  self.emit(0x2D)
    def inc_hl_ind(self): self.emit(0x34)
    def dec_hl_ind(self): self.emit(0x35)
    def inc_bc(self): self.emit(0x03)
    def dec_bc(self): self.emit(0x0B)
    def inc_de(self): self.emit(0x13)
    def dec_de(self): self.emit(0x1B)
    def inc_hl(self): self.emit(0x23)
    def dec_hl(self): self.emit(0x2B)

    def add_a_n(self, n): self.emit(0xC6, n)
    def add_a_a(self):    self.emit(0x87)
    def add_a_b(self):    self.emit(0x80)
    def add_a_c(self):    self.emit(0x81)
    def add_a_d(self):    self.emit(0x82)
    def add_a_e(self):    self.emit(0x83)
    def add_a_hl(self):   self.emit(0x86)
    def add_hl_bc(self):  self.emit(0x09)
    def add_hl_de(self):  self.emit(0x19)
    def add_hl_hl(self):  self.emit(0x29)
    def sub_n(self, n):   self.emit(0xD6, n)
    def sub_b(self):      self.emit(0x90)
    def sub_c(self):      self.emit(0x91)
    def sub_d(self):      self.emit(0x92)
    def sub_e(self):      self.emit(0x93)
    def sub_hl(self):     self.emit(0x96)
    def and_n(self, n):   self.emit(0xE6, n)
    def and_b(self):      self.emit(0xA0)
    def or_a(self):       self.emit(0xB7)
    def or_b(self):       self.emit(0xB0)
    def or_c(self):       self.emit(0xB1)
    def or_d(self):       self.emit(0xB2)
    def or_e(self):       self.emit(0xB3)
    def or_n(self, n):    self.emit(0xF6, n)
    def xor_a(self):      self.emit(0xAF)
    def xor_n(self, n):   self.emit(0xEE, n)
    def cp_n(self, n):    self.emit(0xFE, n)
    def cp_b(self):       self.emit(0xB8)
    def cp_c(self):       self.emit(0xB9)
    def cp_d(self):       self.emit(0xBA)
    def cp_e(self):       self.emit(0xBB)
    def cp_hl(self):      self.emit(0xBE)
    def bit_a(self, b):   self.emit(0xCB, 0x47 | ((b & 7) << 3))
    def bit_b(self, b):   self.emit(0xCB, 0x40 | ((b & 7) << 3))

    def out_n_a(self, p): self.emit(0xD3, p)
    def in_a_n(self, p):  self.emit(0xDB, p)

    def jp(self, t):      self.emit(0xC3); self._u16(t)
    def jp_z(self, t):    self.emit(0xCA); self._u16(t)
    def jp_nz(self, t):   self.emit(0xC2); self._u16(t)
    def jp_c(self, t):    self.emit(0xDA); self._u16(t)
    def jp_nc(self, t):   self.emit(0xD2); self._u16(t)
    def call(self, t):    self.emit(0xCD); self._u16(t)
    def call_z(self, t):  self.emit(0xCC); self._u16(t)
    def call_nz(self, t): self.emit(0xC4); self._u16(t)
    def call_c(self, t):  self.emit(0xDC); self._u16(t)
    def call_nc(self, t): self.emit(0xD4); self._u16(t)

    def jr(self, t):      self.emit(0x18); self._rel(t)
    def jr_z(self, t):    self.emit(0x28); self._rel(t)
    def jr_nz(self, t):   self.emit(0x20); self._rel(t)
    def jr_c(self, t):    self.emit(0x38); self._rel(t)
    def jr_nc(self, t):   self.emit(0x30); self._rel(t)
    def djnz(self, t):    self.emit(0x10); self._rel(t)

    def link(self):
        for off, kind, target in self.fixups:
            if target not in self.labels:
                raise KeyError(f"Unresolved label: {target}")
            addr = self.labels[target]
            if kind == 'u16':
                self.buf[off]     = addr & 0xFF
                self.buf[off + 1] = (addr >> 8) & 0xFF
            elif kind == 'rel':
                disp = addr - (self.org + off + 1)
                if disp < -128 or disp > 127:
                    raise ValueError(f"JR out of range ({disp}) to {target}")
                self.buf[off] = disp & 0xFF
        return bytes(self.buf)

def finalize_sms_rom(rom_bytes, size=8192, is_gg=False):
    """Pad ROM to `size` bytes and stamp authentic TMR SEGA header + checksum."""
    b = bytearray(rom_bytes)
    if len(b) > size - 16:
        raise ValueError(f"ROM too big ({len(b)} > {size-16})")
    b.extend(b'\x00' * (size - len(b)))
    hdr = size - 16
    b[hdr:hdr + 8] = b"TMR SEGA"
    b[hdr + 8] = 0x00
    b[hdr + 9] = 0x00
    # Compute 16-bit checksum over 0..hdr-1
    ck = sum(b[:hdr]) & 0xFFFF
    b[hdr + 10] = ck & 0xFF
    b[hdr + 11] = (ck >> 8) & 0xFF
    b[hdr + 12] = 0x26
    b[hdr + 13] = 0x20
    b[hdr + 14] = 0x00
    # Region + size nibble (4=Export SMS / 6=Export GG, size=0xA for 8 KiB)
    b[hdr + 15] = (0x6A if is_gg else 0x4A)
    return bytes(b)

# =============================================================================
# Common SMS/GG VDP + Font + PSG Helper Subroutines for Z80 Programs
# =============================================================================
FONT_CHARS = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-!:./"

def emit_common_vdp_helpers(a, is_gg=False):
    """Emit reusable VDP & PSG helpers shared by Open BIOS and our native ROMs."""
    # vdp_set_addr: HL = VRAM/CRAM address + command bits ($4000=VRAM wr, $C000=CRAM wr)
    a.label("vdp_set_addr")
    a.ld_a_l(); a.out_n_a(0xBF)
    a.ld_a_h(); a.out_n_a(0xBF)
    a.ret()

    # vdp_init_regs: HL = table of 11 bytes (R0..R10)
    a.label("vdp_init_regs")
    a.ld_b_n(11); a.ld_c_n(0x80)
    a.label("vir_lp")
    a.ld_a_hl(); a.out_n_a(0xBF)
    a.ld_a_c();  a.out_n_a(0xBF)
    a.inc_hl(); a.inc_c()
    a.djnz("vir_lp")
    a.ret()

    # vdp_clear_vram: clears 16 KiB VRAM to 0
    a.label("vdp_clear_vram")
    a.ld_hl_nn(0x4000); a.call("vdp_set_addr")
    a.ld_bc_nn(0x4000)
    a.label("vcv_lp")
    a.xor_a(); a.out_n_a(0xBE)
    a.dec_bc(); a.ld_a_b(); a.or_c(); a.jr_nz("vcv_lp")
    a.ret()

    # vdp_load_cram: HL = src, B = byte count
    a.label("vdp_load_cram")
    a.push_hl()
    a.ld_hl_nn(0xC000); a.call("vdp_set_addr")
    a.pop_hl()
    a.ld_c_n(0xBE)
    a.otir()
    a.ret()

    # vdp_load_tiles: DE = VRAM dst (with $4000), HL = src, BC = byte count
    a.label("vdp_load_tiles")
    a.push_hl()
    a.ld_h_d() if False else None
    a.ex_de_hl(); a.call("vdp_set_addr"); a.ex_de_hl()
    a.pop_hl()
    a.label("vlt_lp")
    a.ld_a_hl(); a.out_n_a(0xBE)
    a.inc_hl(); a.dec_bc()
    a.ld_a_b(); a.or_c(); a.jr_nz("vlt_lp")
    a.ret()

    # vdp_expand_font: expands 1bpp font (len=len(FONT_CHARS)) at `font_1bpp`
    # into 4bpp planar tiles starting at tile 64 (VRAM $0800) with fg color D, bg color E.
    a.label("vdp_expand_font")
    a.ld_hl_nn(0x4800); a.call("vdp_set_addr")
    a.ld_hl_nn("font_1bpp")
    a.ld_bc_nn(len(FONT_CHARS) * 8)
    a.label("vef_lp")
    a.ld_a_hl() # 1bpp row byte in A
    a.push_bc()
    a.ld_b_a()  # B = fg mask
    a.cpl(); a.ld_c_a() # C = bg mask
    # Plane 0..3
    for bit in range(4):
        a.xor_a()
        a.bit_a(0) if False else None
        # check D bit `bit`
        a.push_af()
        a.ld_a_d(); a.and_n(1 << bit); a.jr_z(f"vef_nf{bit}")
        a.pop_af(); a.or_b(); a.jr(f"vef_bg{bit}")
        a.label(f"vef_nf{bit}")
        a.pop_af()
        a.label(f"vef_bg{bit}")
        a.push_af()
        a.ld_a_e(); a.and_n(1 << bit); a.jr_z(f"vef_nb{bit}")
        a.pop_af(); a.or_c(); a.jr(f"vef_out{bit}")
        a.label(f"vef_nb{bit}")
        a.pop_af()
        a.label(f"vef_out{bit}")
        a.out_n_a(0xBE)
    a.pop_bc()
    a.inc_hl(); a.dec_bc()
    a.ld_a_b(); a.or_c(); a.jr_nz("vef_lp")
    a.ret()

    # vdp_puts: DE = nametable VRAM addr ($7800 + row*64 + col*2), HL = null-term tile-index string
    # High attribute byte = B
    a.label("vdp_puts")
    a.push_hl()
    a.ex_de_hl(); a.call("vdp_set_addr"); a.ex_de_hl()
    a.pop_hl()
    a.label("vp_lp")
    a.ld_a_hl(); a.or_a(); a.ret_z()
    a.out_n_a(0xBE)
    a.ld_a_b(); a.out_n_a(0xBE)
    a.inc_hl()
    a.jr("vp_lp")

    # psg_mute: silences all 4 SN76489 channels
    a.label("psg_mute")
    for ch in (0x9F, 0xBF, 0xDF, 0xFF):
        a.ld_a_n(ch); a.out_n_a(0x7F)
    a.ret()

    # psg_tone: A = ch (0..2), HL = 10-bit divider, E = atten (0..15)
    a.label("psg_tone")
    a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a() # ch<<5
    a.or_n(0x80); a.ld_b_a()
    a.ld_a_l(); a.and_n(0x0F); a.or_b(); a.out_n_a(0x7F)
    # (HL >> 4) & 0x3F
    a.ld_a_l(); a.rrca(); a.rrca(); a.rrca(); a.rrca(); a.and_n(0x0F); a.ld_c_a()
    a.ld_a_h(); a.rlca(); a.rlca(); a.rlca(); a.rlca(); a.and_n(0x30); a.or_c()
    a.out_n_a(0x7F)
    a.ld_a_b(); a.or_n(0x10); a.or_e(); a.out_n_a(0x7F)
    a.ret()

    # wait_vblank: waits for IRQ handler to set $C000 != 0
    a.label("wait_vblank")
    a.xor_a(); a.ld_mem_a(0xC000)
    a.label("wvb_lp")
    a.halt()
    a.ld_a_mem(0xC000); a.or_a(); a.jr_z("wvb_lp")
    a.ret()

def encode_text(s):
    """Map ASCII string to tile indices starting at 64 (0-terminated)."""
    out = bytearray()
    for ch in s.upper():
        idx = FONT_CHARS.find(ch)
        if idx < 0: idx = 0
        out.append(64 + idx)
    out.append(0)
    return bytes(out)

# =============================================================================
# 3. Build Clean-Room Open SMS BIOS (4 KiB, Mode 4 Interactive Boot Screen)
# =============================================================================
def build_open_bios():
    a = Z80Asm(0x0000)
    # $0000 Reset vector
    a.di(); a.im1(); a.ld_sp_nn(0xDFF0); a.jp("start")
    a.pad_to(0x0038)
    # $0038 Mode 1 VBlank IRQ
    a.push_af()
    a.in_a_n(0xBF)
    a.ld_a_n(1); a.ld_mem_a(0xC000)
    a.pop_af(); a.ei(); a.reti()
    a.pad_to(0x0066)
    # $0066 Pause NMI
    a.retn()

    a.label("start")
    a.call("psg_mute")
    a.ld_hl_nn("vdp_regs_tbl"); a.call("vdp_init_regs")
    a.call("vdp_clear_vram")
    a.ld_hl_nn("pal_data"); a.ld_b_n(32); a.call("vdp_load_cram")

    # Load 4 custom Mode 4 tiles (tiles 0..3) at VRAM $0000
    a.ld_de_nn(0x4000); a.ld_hl_nn("tiles_data"); a.ld_bc_nn(4 * 32); a.call("vdp_load_tiles")
    # Expand 1bpp font at tile 64 (fg=1 white, bg=0 deep blue)
    a.ld_d_n(1); a.ld_e_n(0); a.call("vdp_expand_font")

    # Fill background sky & decorative Sega stripe band (rows 0..23)
    a.ld_hl_nn(0x7800); a.call("vdp_set_addr")
    a.ld_bc_nn(32 * 24)
    a.label("bg_fill")
    a.xor_a(); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)
    a.dec_bc(); a.ld_a_b(); a.or_c(); a.jr_nz("bg_fill")

    # Draw decorative cyan/red Sega ribbon on rows 4 & 10, checkerboard floor rows 19..23
    for row, tid in ((4, 1), (10, 1), (19, 2), (20, 2), (21, 2), (22, 2), (23, 2)):
        a.ld_hl_nn(0x7800 + row * 64); a.call("vdp_set_addr")
        a.ld_b_n(32)
        a.label(f"rib_{row}")
        a.ld_a_n(tid); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)
        a.djnz(f"rib_{row}")

    # Text lines
    lines = [
        (6,  7, "SEGA MASTER SYSTEM"),
        (8,  7, "USMS OPEN BIOS V1.0"),
        (13, 5, "PRESS SELECT FOR ROMS"),
        (15, 4, "D-PAD: MOVE  B1/B2: SFX"),
    ]
    for idx, (row, col, txt) in enumerate(lines):
        a.ld_de_nn(0x7800 + row * 64 + col * 2)
        a.ld_hl_nn(f"txt_{idx}")
        a.ld_b_n(0)
        a.call("vdp_puts")

    # Init sprite coords & chime timer in RAM
    a.ld_a_n(124); a.ld_mem_a(0xC002) # spr_x
    a.ld_a_n(96);  a.ld_mem_a(0xC003) # spr_y
    a.ld_a_n(28);  a.ld_mem_a(0xC004) # chime_tmr
    a.xor_a();     a.ld_mem_a(0xC005) # frame_lo

    # Play classic boot chime note 1 (C5: div ~214)
    a.xor_a(); a.ld_hl_nn(214); a.ld_e_n(3); a.call("psg_tone")

    # Enable display + VBlank IRQ (R1 = $E0)
    a.ld_a_n(0xE0); a.out_n_a(0xBF); a.ld_a_n(0x81); a.out_n_a(0xBF)
    a.ei()

    # Main loop
    a.label("main_loop")
    a.call("wait_vblank")

    # Frame counter & boot chime sequencer
    a.ld_a_mem(0xC005); a.inc_a(); a.ld_mem_a(0xC005)
    a.ld_a_mem(0xC004); a.or_a(); a.jr_z("no_chime")
    a.dec_a(); a.ld_mem_a(0xC004)
    a.cp_n(16); a.jr_nz("ch_chk2")
    a.xor_a(); a.ld_hl_nn(160); a.ld_e_n(2); a.call("psg_tone") # F5
    a.jr("no_chime")
    a.label("ch_chk2")
    a.or_a(); a.jr_nz("no_chime")
    a.call("psg_mute")
    a.label("no_chime")

    # Read Joypad P1 ($DC active-low: bit0=U, 1=D, 2=L, 3=R, 4=B1, 5=B2)
    a.in_a_n(0xDC); a.ld_b_a()
    a.bit_b(0); a.jr_nz("no_u")
    a.ld_a_mem(0xC003); a.cp_n(16); a.jr_c("no_u"); a.sub_n(2); a.ld_mem_a(0xC003)
    a.label("no_u")
    a.bit_b(1); a.jr_nz("no_d")
    a.ld_a_mem(0xC003); a.cp_n(168); a.jr_nc("no_d"); a.add_a_n(2); a.ld_mem_a(0xC003)
    a.label("no_d")
    a.bit_b(2); a.jr_nz("no_l")
    a.ld_a_mem(0xC002); a.cp_n(8); a.jr_c("no_l"); a.sub_n(2); a.ld_mem_a(0xC002)
    a.label("no_l")
    a.bit_b(3); a.jr_nz("no_r")
    a.ld_a_mem(0xC002); a.cp_n(240); a.jr_nc("no_r"); a.add_a_n(2); a.ld_mem_a(0xC002)
    a.label("no_r")
    a.bit_b(4); a.jr_nz("no_b1")
    a.ld_a_n(1); a.ld_hl_nn(180); a.ld_e_n(3); a.call("psg_tone")
    a.ld_a_n(10); a.ld_mem_a(0xC004)
    a.label("no_b1")
    a.bit_b(5); a.jr_nz("no_b2")
    a.ld_a_n(1); a.ld_hl_nn(120); a.ld_e_n(3); a.call("psg_tone")
    a.ld_a_n(10); a.ld_mem_a(0xC004)
    a.label("no_b2")

    # Update SAT at $3F00: 1 star sprite (tile 3) + $D0 terminator
    a.ld_hl_nn(0x7F00); a.call("vdp_set_addr")
    a.ld_a_mem(0xC003); a.out_n_a(0xBE)
    a.ld_a_n(0xD0);     a.out_n_a(0xBE)
    a.ld_hl_nn(0x7F80); a.call("vdp_set_addr")
    a.ld_a_mem(0xC002); a.out_n_a(0xBE)
    a.ld_a_n(3);        a.out_n_a(0xBE)

    # Gentle horizontal scroll on floor via R8? Keep text crisp (R8=0)
    a.jp("main_loop")

    emit_common_vdp_helpers(a)

    # Data tables
    a.label("vdp_regs_tbl")
    # R0=$04 (M4), R1=$80 (blank until ready), R2=$FF ($3800), R3=$FF, R4=$FF, R5=$FF ($3F00), R6=$FB (spr $0000), R7=$00, R8=0, R9=0, R10=$FF
    a.db(0x04, 0x80, 0xFF, 0xFF, 0xFF, 0xFF, 0xFB, 0x00, 0x00, 0x00, 0xFF)

    a.label("pal_data")
    # BG palette (16 SMS RGB222): 0=deep Sega blue, 1=white, 2=cyan, 3=red, 4=gold, 5=mid blue, 6=dark blue, 7=green...
    a.db(0x20, 0x3F, 0x3C, 0x03, 0x0F, 0x30, 0x10, 0x0C,
         0x2A, 0x3B, 0x15, 0x2F, 0x07, 0x33, 0x1C, 0x00)
    # Sprite palette (16 SMS RGB222): 0=deep blue (backdrop), 1=white, 2=yellow, 3=orange, 4=red, 5=cyan
    a.db(0x20, 0x3F, 0x0F, 0x0B, 0x03, 0x3C, 0x0C, 0x33,
         0x2A, 0x3B, 0x15, 0x2F, 0x07, 0x30, 0x1C, 0x00)

    a.label("tiles_data")
    # Tile 0: solid deep blue sky
    a.db(tile_4bpp_planar(["00000000"] * 8))
    # Tile 1: sleek cyan/white/red Sega stripe
    a.db(tile_4bpp_planar([
        "00000000", "22222222", "11111111", "22222222",
        "00000000", "33333333", "00000000", "00000000",
    ]))
    # Tile 2: Sega grid checkerboard floor
    a.db(tile_4bpp_planar([
        "55556666", "55556666", "55556666", "55556666",
        "66665555", "66665555", "66665555", "66665555",
    ]))
    # Tile 3: golden star sprite
    a.db(tile_4bpp_planar([
        "00022000", "00211200", "22211222", "02222220",
        "00222200", "02233220", "22300322", "00000000",
    ]))

    for idx, (_, _, txt) in enumerate(lines):
        a.label(f"txt_{idx}")
        a.db(encode_text(txt))

    a.label("font_1bpp")
    a.db(font_1bpp_table(FONT_CHARS))

    rom = a.link()
    if len(rom) > 4096:
        raise ValueError(f"Open BIOS too large: {len(rom)} B")
    return rom + b'\x00' * (4096 - len(rom))

# =============================================================================
# 4. Build SMSRUN.SMS (8 KiB 1P Mode 4 Side-Scrolling Runner: EMERALD DASH)
# =============================================================================
def build_smsrun():
    # RAM layout ($C000..$C03F)
    VBLK   = 0xC000
    FRAME  = 0xC001
    HSCROLL= 0xC002
    PY     = 0xC003  # Player Y (ground = 136)
    PVY    = 0xC004  # Signed velocity (-6..+6)
    PAUSE  = 0xC005
    SCORE0 = 0xC006  # Score ones (0..9)
    SCORE1 = 0xC007  # Score tens (0..9)
    SCORE2 = 0xC008  # Score hundreds (0..9)
    LIVES  = 0xC009
    GEM_X  = 0xC00A
    GEM_Y  = 0xC00B
    SPK_X  = 0xC00C
    INVULN = 0xC00D
    SFX_T  = 0xC00E
    MUS_I  = 0xC00F
    MUS_T  = 0xC010
    RNG    = 0xC011
    PREV_B = 0xC012

    a = Z80Asm(0x0000)
    a.di(); a.im1(); a.ld_sp_nn(0xDFF0); a.jp("start")
    a.pad_to(0x0038)
    a.push_af(); a.in_a_n(0xBF); a.ld_a_n(1); a.ld_mem_a(VBLK); a.pop_af(); a.ei(); a.reti()
    a.pad_to(0x0066)
    # Pause NMI toggles PAUSE flag
    a.push_af(); a.ld_a_mem(PAUSE); a.xor_n(1); a.ld_mem_a(PAUSE); a.pop_af(); a.retn()

    a.label("start")
    a.call("psg_mute")
    a.ld_hl_nn("vdp_regs_tbl"); a.call("vdp_init_regs")
    a.call("vdp_clear_vram")
    a.ld_hl_nn("pal_data"); a.ld_b_n(32); a.call("vdp_load_cram")

    # Load 12 colorful Mode 4 tiles (0..11)
    a.ld_de_nn(0x4000); a.ld_hl_nn("tiles_data"); a.ld_bc_nn(12 * 32); a.call("vdp_load_tiles")
    # Expand 1bpp font at tile 64 (fg=1 white, bg=7 dark navy HUD)
    a.ld_d_n(1); a.ld_e_n(7); a.call("vdp_expand_font")

    # Build nametable ($3800, 32x24):
    # Rows 0..1: locked HUD bar (tile 7 = dark navy)
    a.ld_hl_nn(0x7800); a.call("vdp_set_addr")
    a.ld_b_n(64)
    a.label("hud_bg")
    a.ld_a_n(7); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)
    a.djnz("hud_bg")

    # Rows 2..14: bright Sega sky with periodic clouds (rows 4 & 7) and distant palm hills (row 15..16)
    for row in range(2, 19):
        a.ld_hl_nn(0x7800 + row * 64); a.call("vdp_set_addr")
        for col in range(32):
            if row == 4 and (col % 8) in (2, 3):
                t = 1 # cloud
            elif row == 7 and (col % 10) in (6, 7):
                t = 1
            elif row == 15 and (col % 6) in (1, 2, 3):
                t = 2 # mountain peak
            elif row == 16 and (col % 6) in (0, 1, 2, 3, 4):
                t = 2
            elif row == 17:
                t = 3 # lush green grass top
            elif row == 18:
                t = 4 if (col & 1) == 0 else 5 # Sonic Green Hill checkerboard dirt!
            else:
                t = 0 # sky
            a.ld_a_n(t); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)

    # Rows 19..23: deep checkerboard earth
    for row in range(19, 24):
        a.ld_hl_nn(0x7800 + row * 64); a.call("vdp_set_addr")
        for col in range(32):
            t = 4 if ((row + col) & 1) == 0 else 5
            a.ld_a_n(t); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)

    # HUD text (top 2 locked rows!)
    a.ld_de_nn(0x7800 + 2); a.ld_hl_nn("txt_title"); a.ld_b_n(0); a.call("vdp_puts")
    a.ld_de_nn(0x7800 + 64 + 2); a.ld_hl_nn("txt_score"); a.ld_b_n(0); a.call("vdp_puts")

    # Init game state
    a.xor_a()
    for addr in (FRAME, HSCROLL, PVY, PAUSE, SCORE0, SCORE1, SCORE2, INVULN, SFX_T, MUS_I, PREV_B):
        a.ld_mem_a(addr)
    a.ld_a_n(128); a.ld_mem_a(PY)
    a.ld_a_n(3);   a.ld_mem_a(LIVES)
    a.ld_a_n(200); a.ld_mem_a(GEM_X)
    a.ld_a_n(108); a.ld_mem_a(GEM_Y)
    a.ld_a_n(240); a.ld_mem_a(SPK_X)
    a.ld_a_n(1);   a.ld_mem_a(MUS_T)
    a.ld_a_n(0x5A);a.ld_mem_a(RNG)

    # Display ON + VBlank IRQ + 8x8 sprites (R1=$E0)
    a.ld_a_n(0xE0); a.out_n_a(0xBF); a.ld_a_n(0x81); a.out_n_a(0xBF)
    a.ei()

    # Main loop
    a.label("loop")
    a.call("wait_vblank")

    # Check pause
    a.ld_a_mem(PAUSE); a.or_a(); a.jr_z("not_paused")
    a.call("psg_mute"); a.jp("loop")
    a.label("not_paused")

    # Advance frame & RNG
    a.ld_a_mem(FRAME); a.inc_a(); a.ld_mem_a(FRAME)
    a.ld_a_mem(RNG); a.rlca(); a.add_a_n(37); a.ld_mem_a(RNG)

    # Smooth horizontal scroll (R8 -= 2 every frame -> scrolls left!)
    a.ld_a_mem(HSCROLL); a.sub_n(2); a.ld_mem_a(HSCROLL)
    a.out_n_a(0xBF); a.ld_a_n(0x88); a.out_n_a(0xBF)

    # Read Joypad P1 ($DC active-low)
    a.in_a_n(0xDC); a.cpl(); a.ld_b_a() # B = pressed bits (bit4=B1, bit5=B2, bit0=U)
    a.ld_a_mem(PREV_B); a.cpl(); a.and_b(); a.ld_c_a() # C = newly pressed
    a.ld_a_b(); a.ld_mem_a(PREV_B)

    # Jump if on ground (PY >= 128) and (U or B1 or B2 pressed)
    a.ld_a_mem(PY); a.cp_n(128); a.jr_c("in_air")
    a.ld_a_c(); a.and_n(0x31); a.jr_z("on_ground")
    a.ld_a_n(0xF9); a.ld_mem_a(PVY) # -7 upward jump!
    # Jump SFX on ch1
    a.ld_a_n(1); a.ld_hl_nn(150); a.ld_e_n(2); a.call("psg_tone")
    a.ld_a_n(8); a.ld_mem_a(SFX_T)
    a.jr("do_phys")

    a.label("on_ground")
    a.xor_a(); a.ld_mem_a(PVY)
    a.jr("after_phys")

    a.label("in_air")
    a.label("do_phys")
    # Every 2 frames apply gravity (+1)
    a.ld_a_mem(FRAME); a.and_n(1); a.jr_nz("no_grav")
    a.ld_a_mem(PVY); a.inc_a(); a.ld_mem_a(PVY)
    a.label("no_grav")
    a.ld_a_mem(PY); a.ld_b_a(); a.ld_a_mem(PVY); a.add_a_b()
    a.cp_n(128); a.jr_c("store_py")
    a.ld_a_n(128)
    a.label("store_py")
    a.ld_mem_a(PY)
    a.label("after_phys")

    # Move Gem left by 2 px
    a.ld_a_mem(GEM_X); a.sub_n(2); a.ld_mem_a(GEM_X)
    a.cp_n(4); a.jr_nc("gem_ok")
    a.ld_a_n(248); a.ld_mem_a(GEM_X)
    a.ld_a_mem(RNG); a.and_n(0x1F); a.add_a_n(92); a.ld_mem_a(GEM_Y)
    a.label("gem_ok")

    # Move Spike hazard left by 3 px
    a.ld_a_mem(SPK_X); a.sub_n(3); a.ld_mem_a(SPK_X)
    a.cp_n(4); a.jr_nc("spk_ok")
    a.ld_a_n(248); a.ld_mem_a(SPK_X)
    a.label("spk_ok")

    # Check Gem pickup (player at X=48..63, Y=PY..PY+15)
    a.ld_a_mem(GEM_X); a.sub_n(44); a.cp_n(20); a.jr_nc("no_gem")
    a.ld_a_mem(GEM_Y); a.ld_b_a(); a.ld_a_mem(PY); a.sub_b(); a.add_a_n(12); a.cp_n(24); a.jr_nc("no_gem")
    # Collected emerald!
    a.ld_a_n(248); a.ld_mem_a(GEM_X)
    a.ld_a_mem(RNG); a.and_n(0x1F); a.add_a_n(90); a.ld_mem_a(GEM_Y)
    a.ld_a_n(1); a.ld_hl_nn(95); a.ld_e_n(1); a.call("psg_tone")
    a.ld_a_n(10); a.ld_mem_a(SFX_T)
    # Increment 3-digit score
    a.ld_a_mem(SCORE0); a.inc_a(); a.cp_n(10); a.jr_c("sc_ok0")
    a.xor_a(); a.ld_mem_a(SCORE0)
    a.ld_a_mem(SCORE1); a.inc_a(); a.cp_n(10); a.jr_c("sc_ok1")
    a.xor_a(); a.ld_mem_a(SCORE1)
    a.ld_a_mem(SCORE2); a.inc_a(); a.cp_n(10); a.jr_c("sc_ok2")
    a.xor_a()
    a.label("sc_ok2"); a.ld_mem_a(SCORE2); a.jr("no_gem")
    a.label("sc_ok1"); a.ld_mem_a(SCORE1); a.jr("no_gem")
    a.label("sc_ok0"); a.ld_mem_a(SCORE0)
    a.label("no_gem")

    # Check Invuln timer & Spike hit (spike at Y=128..135)
    a.ld_a_mem(INVULN); a.or_a(); a.jr_z("chk_spk")
    a.dec_a(); a.ld_mem_a(INVULN); a.jr("no_spk")
    a.label("chk_spk")
    a.ld_a_mem(SPK_X); a.sub_n(48); a.cp_n(12); a.jr_nc("no_spk")
    a.ld_a_mem(PY); a.cp_n(120); a.jr_c("no_spk")
    # Hit spike -> noise burst + invuln
    a.ld_a_n(45); a.ld_mem_a(INVULN)
    a.ld_a_n(0xE6); a.out_n_a(0x7F) # white noise
    a.ld_a_n(0xF2); a.out_n_a(0x7F) # loud
    a.ld_a_n(14); a.ld_mem_a(SFX_T)
    a.ld_a_mem(LIVES); a.dec_a(); a.jr_nz("lv_ok")
    a.ld_a_n(3)
    a.label("lv_ok"); a.ld_mem_a(LIVES)
    a.label("no_spk")

    # SFX decay
    a.ld_a_mem(SFX_T); a.or_a(); a.jr_z("no_sfx_dec")
    a.dec_a(); a.ld_mem_a(SFX_T); a.jr_nz("no_sfx_dec")
    a.ld_a_n(0xBF); a.out_n_a(0x7F) # mute ch1
    a.ld_a_n(0xFF); a.out_n_a(0x7F) # mute noise
    a.label("no_sfx_dec")

    # Upbeat Green Hill-style SN76489 melody (ch0 lead + ch2 bass)
    a.ld_a_mem(MUS_T); a.dec_a(); a.ld_mem_a(MUS_T); a.jr_nz("no_mus")
    a.ld_a_n(10); a.ld_mem_a(MUS_T)
    a.ld_a_mem(MUS_I); a.inc_a(); a.and_n(15); a.ld_mem_a(MUS_I)
    a.add_a_a() # *2
    a.ld_e_a(); a.ld_d_n(0)
    a.ld_hl_nn("melody_tbl"); a.add_hl_de()
    a.ld_e_hl(); a.inc_hl(); a.ld_d_hl()
    a.ex_de_hl(); a.xor_a(); a.ld_e_n(5); a.call("psg_tone")
    # Bass on ch2 (every even step)
    a.ld_a_mem(MUS_I); a.and_n(7); a.add_a_a()
    a.ld_e_a(); a.ld_d_n(0)
    a.ld_hl_nn("bass_tbl"); a.add_hl_de()
    a.ld_e_hl(); a.inc_hl(); a.ld_d_hl()
    a.ex_de_hl(); a.ld_a_n(2); a.ld_e_n(6); a.call("psg_tone")
    a.label("no_mus")

    # Update HUD Score & Lives digits in VRAM ($3840 + 18)
    a.ld_hl_nn(0x7840 + 18); a.call("vdp_set_addr")
    for saddr in (SCORE2, SCORE1, SCORE0):
        a.ld_a_mem(saddr); a.add_a_n(65); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)
    a.ld_hl_nn(0x7840 + 46); a.call("vdp_set_addr")
    a.ld_a_mem(LIVES); a.add_a_n(65); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)

    # Update SAT ($3F00): 2x16 hero (2 stacked 8x8 sprites: head tile 8, legs tile 9/10) + Gem (tile 11) + Spike (tile 6)
    a.ld_hl_nn(0x7F00); a.call("vdp_set_addr")
    # Sprite 0 (hero top), Sprite 1 (hero bottom), Sprite 2 (gem), Sprite 3 (spike)
    a.ld_a_mem(PY); a.sub_n(8); a.out_n_a(0xBE)
    a.ld_a_mem(PY); a.out_n_a(0xBE)
    a.ld_a_mem(GEM_Y); a.out_n_a(0xBE)
    a.ld_a_n(128); a.out_n_a(0xBE)
    a.ld_a_n(0xD0); a.out_n_a(0xBE)

    a.ld_hl_nn(0x7F80); a.call("vdp_set_addr")
    # Hero X=48, tiles 8 & (9 or 10 animated)
    a.ld_a_n(48); a.out_n_a(0xBE); a.ld_a_n(8); a.out_n_a(0xBE)
    a.ld_a_n(48); a.out_n_a(0xBE)
    a.ld_a_mem(FRAME); a.and_n(4); a.jr_z("leg0")
    a.ld_a_n(10); a.jr("leg_out")
    a.label("leg0"); a.ld_a_n(9)
    a.label("leg_out"); a.out_n_a(0xBE)
    # Gem X & tile 11
    a.ld_a_mem(GEM_X); a.out_n_a(0xBE); a.ld_a_n(11); a.out_n_a(0xBE)
    # Spike X & tile 6
    a.ld_a_mem(SPK_X); a.out_n_a(0xBE); a.ld_a_n(6); a.out_n_a(0xBE)

    a.jp("loop")

    emit_common_vdp_helpers(a)

    a.label("vdp_regs_tbl")
    # R0=$64 (Mode 4 + Top-2-rows scroll lock + Left-8-px blank!), R1=$80, R2=$FF, R5=$FF, R6=$FB
    a.db(0x64, 0x80, 0xFF, 0xFF, 0xFF, 0xFF, 0xFB, 0x00, 0x00, 0x00, 0xFF)

    a.label("pal_data")
    # BG palette (16 RGB222): 0=sky blue, 1=white, 2=light green, 3=dark green, 4=tan, 5=brown, 6=teal mountain, 7=navy HUD
    a.db(0x38, 0x3F, 0x0C, 0x08, 0x1B, 0x06, 0x28, 0x10,
         0x0F, 0x03, 0x30, 0x20, 0x2A, 0x3C, 0x15, 0x00)
    # Sprite palette: 0=sky, 1=white, 2=Sega Sonic blue, 3=red shoes, 4=peach, 5=emerald green, 6=yellow, 7=silver spike
    a.db(0x38, 0x3F, 0x30, 0x03, 0x1F, 0x0C, 0x0F, 0x2A,
         0x00, 0x15, 0x3C, 0x0B, 0x20, 0x08, 0x1B, 0x06)

    a.label("tiles_data")
    # 0: sky
    a.db(tile_4bpp_planar(["00000000"] * 8))
    # 1: fluffy cloud
    a.db(tile_4bpp_planar([
        "00111100", "01111110", "11111111", "11111111",
        "01111110", "00000000", "00000000", "00000000",
    ]))
    # 2: distant teal hill
    a.db(tile_4bpp_planar([
        "00066000", "00666600", "06666660", "66666666",
        "66666666", "66666666", "66666666", "66666666",
    ]))
    # 3: lush green grass ledge
    a.db(tile_4bpp_planar([
        "22222222", "22222222", "22322232", "33333333",
        "35335335", "55555555", "55445544", "55445544",
    ]))
    # 4: Green Hill light checkerboard dirt
    a.db(tile_4bpp_planar([
        "44445555", "44445555", "44445555", "44445555",
        "55554444", "55554444", "55554444", "55554444",
    ]))
    # 5: Green Hill dark checkerboard dirt
    a.db(tile_4bpp_planar([
        "55554444", "55554444", "55554444", "55554444",
        "44445555", "44445555", "44445555", "44445555",
    ]))
    # 6: red/silver spike hazard (sprite tile)
    a.db(tile_4bpp_planar([
        "00010000", "00070000", "00717000", "00737000",
        "07313700", "07333700", "73333370", "77777770",
    ]))
    # 7: solid navy HUD bar
    a.db(tile_4bpp_planar(["77777777"] * 8))
    # 8: Blue runner hero head
    a.db(tile_4bpp_planar([
        "00222200", "02222220", "22212120", "02212120",
        "22244440", "00244400", "00222200", "00244200",
    ]))
    # 9: Hero legs frame A
    a.db(tile_4bpp_planar([
        "00244200", "00222200", "02200220", "02000020",
        "33000033", "31300313", "33300333", "00000000",
    ]))
    # 10: Hero legs frame B
    a.db(tile_4bpp_planar([
        "00244200", "00222200", "00222200", "00022000",
        "00333300", "00311300", "00333300", "00000000",
    ]))
    # 11: Spinning golden ring / emerald gem
    a.db(tile_4bpp_planar([
        "00666600", "06555560", "65115556", "65155556",
        "65555556", "06555560", "00666600", "00000000",
    ]))

    a.label("txt_title"); a.db(encode_text("EMERALD DASH - USMS"))
    a.label("txt_score"); a.db(encode_text("SCORE:000      LIVES:3"))

    # Catchy 16-step melody (SN76489 10-bit dividers)
    a.label("melody_tbl")
    a.dw(214, 170, 143, 170, 191, 170, 214, 254,
         214, 170, 143, 127, 143, 170, 191, 214)
    a.label("bass_tbl")
    a.dw(428, 428, 340, 340, 382, 382, 508, 428)

    a.label("font_1bpp")
    a.db(font_1bpp_table(FONT_CHARS))

    return finalize_sms_rom(a.link(), size=8192, is_gg=False)

# =============================================================================
# 5. Build SMSDUEL.SMS (8 KiB 2P Mode 4 Arena: CYBER DUEL for [NET2P])
# =============================================================================
def build_smsduel():
    VBLK  = 0xC000
    P1X   = 0xC001; P1Y = 0xC002; P1S = 0xC003
    P2X   = 0xC004; P2Y = 0xC005; P2S = 0xC006
    B1X   = 0xC007; B1Y = 0xC008; B1A = 0xC009
    B2X   = 0xC00A; B2Y = 0xC00B; B2A = 0xC00C
    SFX_T = 0xC00D

    a = Z80Asm(0x0000)
    a.di(); a.im1(); a.ld_sp_nn(0xDFF0); a.jp("start")
    a.pad_to(0x0038)
    a.push_af(); a.in_a_n(0xBF); a.ld_a_n(1); a.ld_mem_a(VBLK); a.pop_af(); a.ei(); a.reti()
    a.pad_to(0x0066)
    a.retn()

    a.label("start")
    a.call("psg_mute")
    a.ld_hl_nn("vdp_regs_tbl"); a.call("vdp_init_regs")
    a.call("vdp_clear_vram")
    a.ld_hl_nn("pal_data"); a.ld_b_n(32); a.call("vdp_load_cram")
    a.ld_de_nn(0x4000); a.ld_hl_nn("tiles_data"); a.ld_bc_nn(6 * 32); a.call("vdp_load_tiles")
    a.ld_d_n(1); a.ld_e_n(0); a.call("vdp_expand_font")

    # Arena nametable ($3800, 32x24): border walls + center divider dots
    for row in range(24):
        a.ld_hl_nn(0x7800 + row * 64); a.call("vdp_set_addr")
        for col in range(32):
            if row in (2, 23) or col in (0, 31):
                t = 1 # neon border brick
            elif row > 2 and col == 16 and (row & 1):
                t = 2 # center line
            else:
                t = 0 # dark grid floor
            a.ld_a_n(t); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)

    a.ld_de_nn(0x7800 + 4); a.ld_hl_nn("txt_hud"); a.ld_b_n(0); a.call("vdp_puts")

    a.ld_a_n(40);  a.ld_mem_a(P1X); a.ld_a_n(100); a.ld_mem_a(P1Y)
    a.ld_a_n(208); a.ld_mem_a(P2X); a.ld_a_n(100); a.ld_mem_a(P2Y)
    a.xor_a()
    for addr in (P1S, P2S, B1A, B2A, SFX_T): a.ld_mem_a(addr)

    a.ld_a_n(0xE0); a.out_n_a(0xBF); a.ld_a_n(0x81); a.out_n_a(0xBF)
    a.ei()

    a.label("loop")
    a.call("wait_vblank")

    # Read P1 ($DC bits 0..5) and P2 ($DC bits 6..7 + $DD bits 0..3)
    a.in_a_n(0xDC); a.ld_b_a()
    a.in_a_n(0xDD); a.ld_c_a()

    # P1 movement (X in 12..116, Y in 28..172)
    a.bit_b(0); a.jr_nz("p1_nu")
    a.ld_a_mem(P1Y); a.cp_n(28); a.jr_c("p1_nu"); a.sub_n(2); a.ld_mem_a(P1Y)
    a.label("p1_nu")
    a.bit_b(1); a.jr_nz("p1_nd")
    a.ld_a_mem(P1Y); a.cp_n(172); a.jr_nc("p1_nd"); a.add_a_n(2); a.ld_mem_a(P1Y)
    a.label("p1_nd")
    a.bit_b(2); a.jr_nz("p1_nl")
    a.ld_a_mem(P1X); a.cp_n(12); a.jr_c("p1_nl"); a.sub_n(2); a.ld_mem_a(P1X)
    a.label("p1_nl")
    a.bit_b(3); a.jr_nz("p1_nr")
    a.ld_a_mem(P1X); a.cp_n(116); a.jr_nc("p1_nr"); a.add_a_n(2); a.ld_mem_a(P1X)
    a.label("p1_nr")
    # P1 fire (bit 4)
    a.bit_b(4); a.jr_nz("p1_nf")
    a.ld_a_mem(B1A); a.or_a(); a.jr_nz("p1_nf")
    a.ld_a_n(1); a.ld_mem_a(B1A)
    a.ld_a_mem(P1X); a.add_a_n(8); a.ld_mem_a(B1X)
    a.ld_a_mem(P1Y); a.ld_mem_a(B1Y)
    a.xor_a(); a.ld_hl_nn(130); a.ld_e_n(2); a.call("psg_tone")
    a.ld_a_n(6); a.ld_mem_a(SFX_T)
    a.label("p1_nf")

    # P2 movement (U=B6, D=B7, L=C0, R=C1, Fire=C2; X in 132..236)
    a.bit_b(6); a.jr_nz("p2_nu")
    a.ld_a_mem(P2Y); a.cp_n(28); a.jr_c("p2_nu"); a.sub_n(2); a.ld_mem_a(P2Y)
    a.label("p2_nu")
    a.bit_b(7); a.jr_nz("p2_nd")
    a.ld_a_mem(P2Y); a.cp_n(172); a.jr_nc("p2_nd"); a.add_a_n(2); a.ld_mem_a(P2Y)
    a.label("p2_nd")
    a.ld_a_c(); a.bit_a(0); a.jr_nz("p2_nl")
    a.ld_a_mem(P2X); a.cp_n(132); a.jr_c("p2_nl"); a.sub_n(2); a.ld_mem_a(P2X)
    a.label("p2_nl")
    a.ld_a_c(); a.bit_a(1); a.jr_nz("p2_nr")
    a.ld_a_mem(P2X); a.cp_n(236); a.jr_nc("p2_nr"); a.add_a_n(2); a.ld_mem_a(P2X)
    a.label("p2_nr")
    a.ld_a_c(); a.bit_a(2); a.jr_nz("p2_nf")
    a.ld_a_mem(B2A); a.or_a(); a.jr_nz("p2_nf")
    a.ld_a_n(1); a.ld_mem_a(B2A)
    a.ld_a_mem(P2X); a.sub_n(8); a.ld_mem_a(B2X)
    a.ld_a_mem(P2Y); a.ld_mem_a(B2Y)
    a.ld_a_n(1); a.ld_hl_nn(175); a.ld_e_n(2); a.call("psg_tone")
    a.ld_a_n(6); a.ld_mem_a(SFX_T)
    a.label("p2_nf")

    # Update Bullet 1 (moves right +5)
    a.ld_a_mem(B1A); a.or_a(); a.jr_z("b1_done")
    a.ld_a_mem(B1X); a.add_a_n(5); a.ld_mem_a(B1X)
    a.cp_n(244); a.jr_c("b1_hit")
    a.xor_a(); a.ld_mem_a(B1A); a.jr("b1_done")
    a.label("b1_hit")
    a.ld_b_a(); a.ld_a_mem(P2X); a.sub_b(); a.add_a_n(8); a.cp_n(16); a.jr_nc("b1_done")
    a.ld_a_mem(B1Y); a.ld_b_a(); a.ld_a_mem(P2Y); a.sub_b(); a.add_a_n(8); a.cp_n(16); a.jr_nc("b1_done")
    a.xor_a(); a.ld_mem_a(B1A)
    a.ld_a_mem(P1S); a.inc_a(); a.cp_n(10); a.jr_c("p1s_ok"); a.xor_a()
    a.label("p1s_ok"); a.ld_mem_a(P1S)
    a.ld_a_n(0xE6); a.out_n_a(0x7F); a.ld_a_n(0xF1); a.out_n_a(0x7F)
    a.ld_a_n(12); a.ld_mem_a(SFX_T)
    a.label("b1_done")

    # Update Bullet 2 (moves left -5)
    a.ld_a_mem(B2A); a.or_a(); a.jr_z("b2_done")
    a.ld_a_mem(B2X); a.sub_n(5); a.ld_mem_a(B2X)
    a.cp_n(10); a.jr_nc("b2_hit")
    a.xor_a(); a.ld_mem_a(B2A); a.jr("b2_done")
    a.label("b2_hit")
    a.ld_b_a(); a.ld_a_mem(P1X); a.sub_b(); a.add_a_n(8); a.cp_n(16); a.jr_nc("b2_done")
    a.ld_a_mem(B2Y); a.ld_b_a(); a.ld_a_mem(P1Y); a.sub_b(); a.add_a_n(8); a.cp_n(16); a.jr_nc("b2_done")
    a.xor_a(); a.ld_mem_a(B2A)
    a.ld_a_mem(P2S); a.inc_a(); a.cp_n(10); a.jr_c("p2s_ok"); a.xor_a()
    a.label("p2s_ok"); a.ld_mem_a(P2S)
    a.ld_a_n(0xE6); a.out_n_a(0x7F); a.ld_a_n(0xF1); a.out_n_a(0x7F)
    a.ld_a_n(12); a.ld_mem_a(SFX_T)
    a.label("b2_done")

    # SFX decay
    a.ld_a_mem(SFX_T); a.or_a(); a.jr_z("no_sd")
    a.dec_a(); a.ld_mem_a(SFX_T); a.jr_nz("no_sd")
    a.call("psg_mute")
    a.label("no_sd")

    # Update P1/P2 scores on HUD
    a.ld_hl_nn(0x7800 + 10); a.call("vdp_set_addr")
    a.ld_a_mem(P1S); a.add_a_n(65); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)
    a.ld_hl_nn(0x7800 + 54); a.call("vdp_set_addr")
    a.ld_a_mem(P2S); a.add_a_n(65); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)

    # Update SAT ($3F00): P1 (tile 3), P2 (tile 4), B1 (tile 5), B2 (tile 5)
    a.ld_hl_nn(0x7F00); a.call("vdp_set_addr")
    a.ld_a_mem(P1Y); a.out_n_a(0xBE)
    a.ld_a_mem(P2Y); a.out_n_a(0xBE)
    a.ld_a_mem(B1A); a.or_a(); a.jr_z("b1_hide")
    a.ld_a_mem(B1Y); a.jr("b1_yo")
    a.label("b1_hide"); a.ld_a_n(220)
    a.label("b1_yo"); a.out_n_a(0xBE)
    a.ld_a_mem(B2A); a.or_a(); a.jr_z("b2_hide")
    a.ld_a_mem(B2Y); a.jr("b2_yo")
    a.label("b2_hide"); a.ld_a_n(220)
    a.label("b2_yo"); a.out_n_a(0xBE)
    a.ld_a_n(0xD0); a.out_n_a(0xBE)

    a.ld_hl_nn(0x7F80); a.call("vdp_set_addr")
    a.ld_a_mem(P1X); a.out_n_a(0xBE); a.ld_a_n(3); a.out_n_a(0xBE)
    a.ld_a_mem(P2X); a.out_n_a(0xBE); a.ld_a_n(4); a.out_n_a(0xBE)
    a.ld_a_mem(B1X); a.out_n_a(0xBE); a.ld_a_n(5); a.out_n_a(0xBE)
    a.ld_a_mem(B2X); a.out_n_a(0xBE); a.ld_a_n(5); a.out_n_a(0xBE)

    a.jp("loop")

    emit_common_vdp_helpers(a)

    a.label("vdp_regs_tbl")
    a.db(0x04, 0x80, 0xFF, 0xFF, 0xFF, 0xFF, 0xFB, 0x00, 0x00, 0x00, 0xFF)

    a.label("pal_data")
    a.db(0x00, 0x3F, 0x20, 0x3C, 0x10, 0x0C, 0x03, 0x0F,
         0x2A, 0x33, 0x15, 0x2F, 0x07, 0x30, 0x1C, 0x00)
    a.db(0x00, 0x3F, 0x3C, 0x30, 0x03, 0x0B, 0x0F, 0x0C,
         0x2A, 0x33, 0x15, 0x2F, 0x07, 0x20, 0x1C, 0x00)

    a.label("tiles_data")
    # 0: subtle dark floor
    a.db(tile_4bpp_planar(["00000000"] * 7 + ["00040000"]))
    # 1: neon wall
    a.db(tile_4bpp_planar([
        "33333333", "32222223", "32000023", "32000023",
        "32000023", "32000023", "32222223", "33333333",
    ]))
    # 2: center divider
    a.db(tile_4bpp_planar(["00022000"] * 4 + ["00000000"] * 4))
    # 3: P1 cyan ship (facing right)
    a.db(tile_4bpp_planar([
        "33000000", "32220000", "32112200", "32111122",
        "32111122", "32112200", "32220000", "33000000",
    ]))
    # 4: P2 red ship (facing left)
    a.db(tile_4bpp_planar([
        "00000044", "00004554", "00451154", "45111154",
        "45111154", "00451154", "00004554", "00000044",
    ]))
    # 5: bright yellow laser bolt
    a.db(tile_4bpp_planar([
        "00000000", "00000000", "06666660", "61111116",
        "06666660", "00000000", "00000000", "00000000",
    ]))

    a.label("txt_hud"); a.db(encode_text("P1:0   CYBER DUEL 2P   P2:0"))
    a.label("font_1bpp"); a.db(font_1bpp_table(FONT_CHARS))

    return finalize_sms_rom(a.link(), size=8192, is_gg=False)

# =============================================================================
# 6. Build GGSTAR.GG (8 KiB Native 1:1 160x144 Game Gear Vertical Shooter)
# =============================================================================
def build_ggstar():
    VBLK  = 0xC000
    PX    = 0xC001; PY = 0xC002
    BX    = 0xC003; BY = 0xC004; BA = 0xC005
    EX    = 0xC006; EY = 0xC007
    VSC   = 0xC008; SCR= 0xC009; SFX = 0xC00A; RNG = 0xC00B

    a = Z80Asm(0x0000)
    a.di(); a.im1(); a.ld_sp_nn(0xDFF0); a.jp("start")
    a.pad_to(0x0038)
    a.push_af(); a.in_a_n(0xBF); a.ld_a_n(1); a.ld_mem_a(VBLK); a.pop_af(); a.ei(); a.reti()
    a.pad_to(0x0066)
    a.retn()

    a.label("start")
    a.call("psg_mute")
    a.ld_hl_nn("vdp_regs_tbl"); a.call("vdp_init_regs")
    a.call("vdp_clear_vram")
    # Game Gear 12-bit CRAM = 64 bytes (32 entries x 2 bytes little-endian 0BGR)
    a.ld_hl_nn("gg_pal_data"); a.ld_b_n(64); a.call("vdp_load_cram")
    a.ld_de_nn(0x4000); a.ld_hl_nn("tiles_data"); a.ld_bc_nn(5 * 32); a.call("vdp_load_tiles")
    a.ld_d_n(1); a.ld_e_n(0); a.call("vdp_expand_font")

    # Starfield across 32x28 nametable (GG shows cols 6..25, rows 3..20!)
    for row in range(28):
        a.ld_hl_nn(0x7800 + row * 64); a.call("vdp_set_addr")
        for col in range(32):
            t = 1 if ((row * 7 + col * 13) % 19 == 0) else 0
            a.ld_a_n(t); a.out_n_a(0xBE); a.xor_a(); a.out_n_a(0xBE)

    # GG banner inside 1:1 visible area (row 3, col 7 -> X=56..200)
    a.ld_de_nn(0x7800 + 3 * 64 + 7 * 2); a.ld_hl_nn("txt_gg"); a.ld_b_n(0); a.call("vdp_puts")

    a.ld_a_n(124); a.ld_mem_a(PX); a.ld_a_n(144); a.ld_mem_a(PY)
    a.ld_a_n(120); a.ld_mem_a(EX); a.ld_a_n(36);  a.ld_mem_a(EY)
    a.xor_a(); a.ld_mem_a(BA); a.ld_mem_a(VSC); a.ld_mem_a(SCR); a.ld_mem_a(SFX)
    a.ld_a_n(0x3D); a.ld_mem_a(RNG)

    a.ld_a_n(0xE0); a.out_n_a(0xBF); a.ld_a_n(0x81); a.out_n_a(0xBF)
    a.ei()

    a.label("loop")
    a.call("wait_vblank")
    # Check GG Start button on port $00 bit 7 (active-low -> freezes scroll while held)
    a.in_a_n(0x00); a.bit_a(7); a.jr_z("loop")

    a.ld_a_mem(RNG); a.rlca(); a.add_a_n(29); a.ld_mem_a(RNG)

    # Smooth vertical scroll (R9)
    a.ld_a_mem(VSC); a.dec_a(); a.cp_n(224); a.jr_c("vsc_ok"); a.ld_a_n(223)
    a.label("vsc_ok"); a.ld_mem_a(VSC)
    a.out_n_a(0xBF); a.ld_a_n(0x89); a.out_n_a(0xBF)

    # Move ship inside native 1:1 GG window (X=52..196, Y=40..156)
    a.in_a_n(0xDC); a.ld_b_a()
    a.bit_b(2); a.jr_nz("gg_nl")
    a.ld_a_mem(PX); a.cp_n(52); a.jr_c("gg_nl"); a.sub_n(2); a.ld_mem_a(PX)
    a.label("gg_nl")
    a.bit_b(3); a.jr_nz("gg_nr")
    a.ld_a_mem(PX); a.cp_n(196); a.jr_nc("gg_nr"); a.add_a_n(2); a.ld_mem_a(PX)
    a.label("gg_nr")
    a.bit_b(4); a.jr_nz("gg_nf")
    a.ld_a_mem(BA); a.or_a(); a.jr_nz("gg_nf")
    a.ld_a_n(1); a.ld_mem_a(BA)
    a.ld_a_mem(PX); a.ld_mem_a(BX)
    a.ld_a_mem(PY); a.sub_n(8); a.ld_mem_a(BY)
    a.xor_a(); a.ld_hl_nn(110); a.ld_e_n(3); a.call("psg_tone")
    a.ld_a_n(6); a.ld_mem_a(SFX)
    a.label("gg_nf")

    # Move enemy down
    a.ld_a_mem(EY); a.add_a_n(2); a.ld_mem_a(EY)
    a.cp_n(164); a.jr_c("ey_ok")
    a.ld_a_n(32); a.ld_mem_a(EY)
    a.ld_a_mem(RNG); a.and_n(0x7F); a.add_a_n(56); a.ld_mem_a(EX)
    a.label("ey_ok")

    # Move bullet up & check hit
    a.ld_a_mem(BA); a.or_a(); a.jr_z("b_done")
    a.ld_a_mem(BY); a.sub_n(5); a.ld_mem_a(BY)
    a.cp_n(28); a.jr_nc("b_chk")
    a.xor_a(); a.ld_mem_a(BA); a.jr("b_done")
    a.label("b_chk")
    a.ld_b_a(); a.ld_a_mem(EY); a.sub_b(); a.add_a_n(8); a.cp_n(16); a.jr_nc("b_done")
    a.ld_a_mem(BX); a.ld_b_a(); a.ld_a_mem(EX); a.sub_b(); a.add_a_n(8); a.cp_n(16); a.jr_nc("b_done")
    a.xor_a(); a.ld_mem_a(BA)
    a.ld_a_n(32); a.ld_mem_a(EY)
    a.ld_a_mem(RNG); a.and_n(0x7F); a.add_a_n(56); a.ld_mem_a(EX)
    a.ld_a_n(0xE5); a.out_n_a(0x7F); a.ld_a_n(0xF1); a.out_n_a(0x7F)
    a.ld_a_n(10); a.ld_mem_a(SFX)
    a.label("b_done")

    a.ld_a_mem(SFX); a.or_a(); a.jr_z("nsfx")
    a.dec_a(); a.ld_mem_a(SFX); a.jr_nz("nsfx")
    a.call("psg_mute")
    a.label("nsfx")

    # SAT ($3F00): Player (tile 2), Enemy (tile 3), Bullet (tile 4)
    a.ld_hl_nn(0x7F00); a.call("vdp_set_addr")
    a.ld_a_mem(PY); a.out_n_a(0xBE)
    a.ld_a_mem(EY); a.out_n_a(0xBE)
    a.ld_a_mem(BA); a.or_a(); a.jr_z("bh")
    a.ld_a_mem(BY); a.jr("bo")
    a.label("bh"); a.ld_a_n(220)
    a.label("bo"); a.out_n_a(0xBE)
    a.ld_a_n(0xD0); a.out_n_a(0xBE)

    a.ld_hl_nn(0x7F80); a.call("vdp_set_addr")
    a.ld_a_mem(PX); a.out_n_a(0xBE); a.ld_a_n(2); a.out_n_a(0xBE)
    a.ld_a_mem(EX); a.out_n_a(0xBE); a.ld_a_n(3); a.out_n_a(0xBE)
    a.ld_a_mem(BX); a.out_n_a(0xBE); a.ld_a_n(4); a.out_n_a(0xBE)

    a.jp("loop")

    emit_common_vdp_helpers(a, is_gg=True)

    a.label("vdp_regs_tbl")
    a.db(0x04, 0x80, 0xFF, 0xFF, 0xFF, 0xFF, 0xFB, 0x00, 0x00, 0x00, 0xFF)

    # 32 x 12-bit Game Gear RGB444 palette (0x0BGR little-endian)
    def gg12(r, g, b):
        v = (r & 15) | ((g & 15) << 4) | ((b & 15) << 8)
        return (v & 0xFF, (v >> 8) & 0xFF)

    a.label("gg_pal_data")
    bg_cols = [
        (0,0,2), (15,15,15), (6,12,15), (15,12,2), (15,3,3), (4,15,6), (12,4,15), (8,8,12),
        (2,2,6), (15,8,2), (2,15,15), (15,4,12), (10,10,10), (4,4,8), (15,15,6), (0,0,0),
    ]
    sp_cols = [
        (0,0,2), (15,15,15), (4,14,15), (15,3,4), (15,14,2), (15,8,2), (4,15,6), (12,4,15),
        (8,8,12), (2,6,15), (15,6,12), (10,10,10), (4,4,8), (15,15,6), (2,12,4), (0,0,0),
    ]
    for r, g, b in bg_cols + sp_cols:
        a.db(*gg12(r, g, b))

    a.label("tiles_data")
    a.db(tile_4bpp_planar(["00000000"] * 8))
    a.db(tile_4bpp_planar(["00000000", "00010000", "00000000", "00000000", "00000000", "00000200", "00000000", "00000000"]))
    # 2: Player starfighter
    a.db(tile_4bpp_planar([
        "00011000", "00022000", "00211200", "02211220",
        "22222222", "20244202", "00544500", "00055000",
    ]))
    # 3: Red alien saucer
    a.db(tile_4bpp_planar([
        "00333300", "03344330", "33133133", "33333333",
        "03555530", "00300300", "03000030", "00000000",
    ]))
    # 4: Plasma bolt
    a.db(tile_4bpp_planar([
        "00011000", "00044000", "00044000", "00055000",
        "00000000", "00000000", "00000000", "00000000",
    ]))

    a.label("txt_gg"); a.db(encode_text("GG STAR 1:1 160X144"))
    a.label("font_1bpp"); a.db(font_1bpp_table(FONT_CHARS))

    return finalize_sms_rom(a.link(), size=8192, is_gg=True)

# =============================================================================
# 7. Compile sms_io_vm.c -> sms_io_vm_gen.h & Emit sms_os_gen.h + ROMs
# =============================================================================
def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i:i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)

def build_vm_header():
    prefix = ROOT / "sms_io_vm_gen"
    subprocess.run([
        sys.executable, str(VMCC),
        str(ROOT / "sms_io_vm.c"),
        "-o", str(prefix),
        "--stack", "384",
        "--prefix", "SMS_IO_VM",
    ], check=True)
    hdr_txt = (ROOT / "sms_io_vm_gen.h").read_text()
    code_bin = (ROOT / "sms_io_vm_gen.code.bin").read_bytes()
    data_bin = (ROOT / "sms_io_vm_gen.data.bin").read_bytes()

    # Find minimal non-zero slice of data_bin so AVR flash isn't wasted on 16 KiB of zeros
    nz = [i for i, b in enumerate(data_bin) if b != 0]
    if nz:
        d_off = nz[0]
        d_end = nz[-1] + 1
        d_slice = data_bin[d_off:d_end]
    else:
        d_off = 0
        d_slice = b"\x00"

    out = [
        "/* Auto-generated by tools/gen_sms_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        hdr_txt.replace("#endif", "").rstrip(),
        "",
        f"#define SMS_IO_VM_DATA_INIT_OFF {d_off}u",
        f"#define SMS_IO_VM_DATA_INIT_LEN {len(d_slice)}u",
        "",
        fmt_c_array("sms_io_vm_code", code_bin),
        "",
        fmt_c_array("sms_io_vm_data_init", d_slice),
        "",
        "#endif",
        "",
    ]
    (ROOT / "sms_io_vm_gen.h").write_text("\n".join(out))
    for ext in (".code.bin", ".data.bin", ".map"):
        p = ROOT / f"sms_io_vm_gen{ext}"
        if p.exists():
            p.unlink()
    print(f"Generated sms_io_vm_gen.h: code={len(code_bin)} B, data={len(data_bin)} B, data_init={len(d_slice)} B @ {d_off}")

def main():
    build_vm_header()

    bios = build_open_bios()
    os_hdr = "\n".join([
        "/* Auto-generated by tools/gen_sms_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        "",
        f"#define SMS_OPEN_BIOS_SIZE {len(bios)}u",
        fmt_c_array("sms_open_bios", bios),
        "",
    ])
    (ROOT / "sms_os_gen.h").write_text(os_hdr)
    print(f"Generated sms_os_gen.h: open_bios={len(bios)} B")

    smsrun = build_smsrun()
    smsduel = build_smsduel()
    ggstar = build_ggstar()
    (ROOT / "default" / "SMSRUN.SMS").write_bytes(smsrun)
    (ROOT / "default" / "SMSDUEL.SMS").write_bytes(smsduel)
    (ROOT / "default" / "GGSTAR.GG").write_bytes(ggstar)
    print(f"Generated default/SMSRUN.SMS ({len(smsrun)} B), SMSDUEL.SMS ({len(smsduel)} B), GGSTAR.GG ({len(ggstar)} B)")

if __name__ == "__main__":
    main()
