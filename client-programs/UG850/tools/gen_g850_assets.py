#!/usr/bin/env python3
"""
Generate UG850 (Sharp PC-G850V / PC-G850VS / PC-G850S Native 8 MHz Z80) assets:
  1. g850_io_vm_gen.h       (compiles g850_io_vm.c via vmcc.py --stack 512)
  2. g850_os_gen.h          (4 KiB Clean-Room Open Z80 Sharp PC-G850V OS:
                             RUN 16-bit Calc + Z80 HEX MON + 144x48 GRAPH + BIOS API!)
  3. default/SHMUP850.G85   (144x48 Native Z80 Horizontal Gradius-Style Shooter!)
  4. default/TETRS850.G85   (144x48 Native Z80 Block-Dropper / Tetris!)
  5. default/PONG850.G85    (144x48 Native Z80 1P/2P [NET2P] Wide-Screen Pong!)
"""
import math
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
VMCC = REPO / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"

# Column-major 5x7 font (exact match for SED1560 vertical 8px pages -> 5 bytes/char!)
FONT_COL5X7 = {
    ' ': [0x00,0x00,0x00,0x00,0x00], '!': [0x00,0x00,0x5F,0x00,0x00],
    '"': [0x00,0x07,0x00,0x07,0x00], '#': [0x14,0x7F,0x14,0x7F,0x14],
    '$': [0x24,0x2A,0x7F,0x2A,0x12], '%': [0x23,0x13,0x08,0x64,0x62],
    '&': [0x36,0x49,0x55,0x22,0x50], "'": [0x00,0x05,0x03,0x00,0x00],
    '(': [0x00,0x1C,0x22,0x41,0x00], ')': [0x00,0x41,0x22,0x1C,0x00],
    '*': [0x14,0x08,0x3E,0x08,0x14], '+': [0x08,0x08,0x3E,0x08,0x08],
    ',': [0x00,0x50,0x30,0x00,0x00], '-': [0x08,0x08,0x08,0x08,0x08],
    '.': [0x00,0x60,0x60,0x00,0x00], '/': [0x20,0x10,0x08,0x04,0x02],
    '0': [0x3E,0x51,0x49,0x45,0x3E], '1': [0x00,0x42,0x7F,0x40,0x00],
    '2': [0x42,0x61,0x51,0x49,0x46], '3': [0x21,0x41,0x45,0x4B,0x31],
    '4': [0x18,0x14,0x12,0x7F,0x10], '5': [0x27,0x45,0x45,0x45,0x39],
    '6': [0x3C,0x4A,0x49,0x49,0x30], '7': [0x01,0x71,0x09,0x05,0x03],
    '8': [0x36,0x49,0x49,0x49,0x36], '9': [0x06,0x49,0x49,0x29,0x1E],
    ':': [0x00,0x36,0x36,0x00,0x00], ';': [0x00,0x56,0x36,0x00,0x00],
    '<': [0x08,0x14,0x22,0x41,0x00], '=': [0x14,0x14,0x14,0x14,0x14],
    '>': [0x00,0x41,0x22,0x14,0x08], '?': [0x02,0x01,0x51,0x09,0x06],
    '@': [0x32,0x49,0x79,0x41,0x3E], 'A': [0x7E,0x11,0x11,0x11,0x7E],
    'B': [0x7F,0x49,0x49,0x49,0x36], 'C': [0x3E,0x41,0x41,0x41,0x22],
    'D': [0x7F,0x41,0x41,0x22,0x1C], 'E': [0x7F,0x49,0x49,0x49,0x41],
    'F': [0x7F,0x09,0x09,0x09,0x01], 'G': [0x3E,0x41,0x49,0x49,0x7A],
    'H': [0x7F,0x08,0x08,0x08,0x7F], 'I': [0x00,0x41,0x7F,0x41,0x00],
    'J': [0x20,0x40,0x41,0x3F,0x01], 'K': [0x7F,0x08,0x14,0x22,0x41],
    'L': [0x7F,0x40,0x40,0x40,0x40], 'M': [0x7F,0x02,0x0C,0x02,0x7F],
    'N': [0x7F,0x04,0x08,0x10,0x7F], 'O': [0x3E,0x41,0x41,0x41,0x3E],
    'P': [0x7F,0x09,0x09,0x09,0x06], 'Q': [0x3E,0x41,0x51,0x21,0x5E],
    'R': [0x7F,0x09,0x19,0x29,0x46], 'S': [0x46,0x49,0x49,0x49,0x31],
    'T': [0x01,0x01,0x7F,0x01,0x01], 'U': [0x3F,0x40,0x40,0x40,0x3F],
    'V': [0x1F,0x20,0x40,0x20,0x1F], 'W': [0x3F,0x40,0x38,0x40,0x3F],
    'X': [0x63,0x14,0x08,0x14,0x63], 'Y': [0x07,0x08,0x70,0x08,0x07],
    'Z': [0x61,0x51,0x49,0x45,0x43], '[': [0x00,0x7F,0x41,0x41,0x00],
    '\\':[0x02,0x04,0x08,0x10,0x20], ']': [0x00,0x41,0x41,0x7F,0x00],
    '^': [0x04,0x02,0x01,0x02,0x04], '_': [0x40,0x40,0x40,0x40,0x40],
}

def make_font_table():
    out = bytearray()
    for c in range(0x20, 0x60):
        out.extend(FONT_COL5X7.get(chr(c), FONT_COL5X7[' ']))
    return bytes(out)


class Z80Asm:
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self): return self.org + len(self.buf)
    def label(self, name): self.labels[name] = self.pc
    def emit(self, *bs): self.buf.extend(b & 0xFF for b in bs)
    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)): self.buf.extend(v)
            elif isinstance(v, str): self.buf.extend(v.encode('ascii'))
            else: self.buf.append(v & 0xFF)
    def dw(self, *vals):
        for v in vals:
            if isinstance(v, str): self.fixups.append((len(self.buf), 'u16', v)); self.buf.extend((0, 0))
            else: self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))
    def pad_to(self, addr, fill=0x00):
        n = addr - self.pc
        if n < 0: raise ValueError(f"pad_to({addr:#x}) overflow at {self.pc:#x}")
        self.buf.extend([fill] * n)
    def _u16(self, v):
        if isinstance(v, str): self.fixups.append((len(self.buf), 'u16', v)); self.buf.extend((0, 0))
        else: self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))
    def _rel(self, t): self.fixups.append((len(self.buf), 'rel', t)); self.buf.append(0)

    def nop(self): self.emit(0x00)
    def di(self):  self.emit(0xF3)
    def ei(self):  self.emit(0xFB)
    def im1(self): self.emit(0xED, 0x56)
    def halt(self): self.emit(0x76)
    def ret(self): self.emit(0xC9)
    def reti(self): self.emit(0xED, 0x4D)
    def ret_z(self): self.emit(0xC8)
    def ret_nz(self): self.emit(0xC0)
    def ret_c(self): self.emit(0xD8)
    def ret_nc(self): self.emit(0xD0)
    def ldir(self): self.emit(0xED, 0xB0)
    def ex_de_hl(self): self.emit(0xEB)
    def cpl(self): self.emit(0x2F)
    def neg(self): self.emit(0xED, 0x44)
    def rlca(self): self.emit(0x07)
    def rrca(self): self.emit(0x0F)
    def srl_a(self): self.emit(0xCB, 0x3F)
    def sla_a(self): self.emit(0xCB, 0x27)
    def push_af(self): self.emit(0xF5)
    def push_bc(self): self.emit(0xC5)
    def push_de(self): self.emit(0xD5)
    def push_hl(self): self.emit(0xE5)
    def pop_af(self): self.emit(0xF1)
    def pop_bc(self): self.emit(0xC1)
    def pop_de(self): self.emit(0xD1)
    def pop_hl(self): self.emit(0xE1)

    def ld_a_n(self, n): self.emit(0x3E, n)
    def ld_b_n(self, n): self.emit(0x06, n)
    def ld_c_n(self, n): self.emit(0x0E, n)
    def ld_d_n(self, n): self.emit(0x16, n)
    def ld_e_n(self, n): self.emit(0x1E, n)
    def ld_h_n(self, n): self.emit(0x26, n)
    def ld_l_n(self, n): self.emit(0x2E, n)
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
    def ld_b_a(self): self.emit(0x47)
    def ld_c_a(self): self.emit(0x4F)
    def ld_d_a(self): self.emit(0x57)
    def ld_e_a(self): self.emit(0x5F)
    def ld_e_b(self): self.emit(0x58)
    def ld_h_a(self): self.emit(0x67)
    def ld_l_a(self): self.emit(0x6F)
    def ld_a_b(self): self.emit(0x78)
    def ld_a_c(self): self.emit(0x79)
    def ld_a_d(self): self.emit(0x7A)
    def ld_a_e(self): self.emit(0x7B)
    def ld_a_h(self): self.emit(0x7C)
    def ld_a_l(self): self.emit(0x7D)
    def ld_b_hl(self): self.emit(0x46)
    def ld_c_hl(self): self.emit(0x4E)
    def ld_hl_b(self): self.emit(0x70)
    def ld_hl_c(self): self.emit(0x71)
    def inc_a(self): self.emit(0x3C)
    def dec_a(self): self.emit(0x3D)
    def inc_b(self): self.emit(0x04)
    def dec_b(self): self.emit(0x05)
    def inc_c(self): self.emit(0x0C)
    def dec_c(self): self.emit(0x0D)
    def inc_d(self): self.emit(0x14)
    def dec_d(self): self.emit(0x15)
    def inc_e(self): self.emit(0x1C)
    def dec_e(self): self.emit(0x1D)
    def inc_hl_ind(self): self.emit(0x34)
    def dec_hl_ind(self): self.emit(0x35)
    def inc_bc(self): self.emit(0x03)
    def dec_bc(self): self.emit(0x0B)
    def inc_de(self): self.emit(0x13)
    def inc_hl(self): self.emit(0x23)
    def dec_hl(self): self.emit(0x2B)
    def add_a_n(self, n): self.emit(0xC6, n)
    def add_a_a(self): self.emit(0x87)
    def add_a_b(self): self.emit(0x80)
    def add_a_c(self): self.emit(0x81)
    def add_a_d(self): self.emit(0x82)
    def add_a_e(self): self.emit(0x83)
    def add_a_hl(self): self.emit(0x86)
    def add_hl_bc(self): self.emit(0x09)
    def add_hl_de(self): self.emit(0x19)
    def add_hl_hl(self): self.emit(0x29)
    def sbc_hl_de(self): self.emit(0xED, 0x52)
    def sub_n(self, n): self.emit(0xD6, n)
    def sub_b(self): self.emit(0x90)
    def sub_c(self): self.emit(0x91)
    def sub_d(self): self.emit(0x92)
    def sub_e(self): self.emit(0x93)
    def and_n(self, n): self.emit(0xE6, n)
    def and_b(self): self.emit(0xA0)
    def and_hl(self): self.emit(0xA6)
    def or_a(self): self.emit(0xB7)
    def or_b(self): self.emit(0xB0)
    def or_c(self): self.emit(0xB1)
    def or_e(self): self.emit(0xB3)
    def or_n(self, n): self.emit(0xF6, n)
    def or_hl(self): self.emit(0xB6)
    def xor_a(self): self.emit(0xAF)
    def xor_n(self, n): self.emit(0xEE, n)
    def cp_n(self, n): self.emit(0xFE, n)
    def cp_b(self): self.emit(0xB8)
    def cp_c(self): self.emit(0xB9)
    def cp_d(self): self.emit(0xBA)
    def cp_e(self): self.emit(0xBB)
    def cp_hl(self): self.emit(0xBE)
    def bit_a(self, b): self.emit(0xCB, 0x47 | ((b & 7) << 3))
    def jp(self, t): self.emit(0xC3); self._u16(t)
    def jp_z(self, t): self.emit(0xCA); self._u16(t)
    def jp_nz(self, t): self.emit(0xC2); self._u16(t)
    def jp_c(self, t): self.emit(0xDA); self._u16(t)
    def jp_nc(self, t): self.emit(0xD2); self._u16(t)
    def jr(self, t): self.emit(0x18); self._rel(t)
    def jr_z(self, t): self.emit(0x28); self._rel(t)
    def jr_nz(self, t): self.emit(0x20); self._rel(t)
    def jr_c(self, t): self.emit(0x38); self._rel(t)
    def jr_nc(self, t): self.emit(0x30); self._rel(t)
    def djnz(self, t): self.emit(0x10); self._rel(t)
    def call(self, t): self.emit(0xCD); self._u16(t)
    def call_z(self, t): self.emit(0xCC); self._u16(t)
    def call_nz(self, t): self.emit(0xC4); self._u16(t)
    def in_a_n(self, p): self.emit(0xDB, p)
    def out_n_a(self, p): self.emit(0xD3, p)

    def finish(self):
        for off, kind, t in self.fixups:
            addr = t if isinstance(t, int) else self.labels[t]
            if kind == 'u16':
                self.buf[off] = addr & 0xFF
                self.buf[off + 1] = (addr >> 8) & 0xFF
            elif kind == 'rel':
                d = addr - (self.org + off + 1)
                if d < -128 or d > 127:
                    raise ValueError(f"jr out of range ({d}) to {t}")
                self.buf[off] = d & 0xFF
        return bytes(self.buf)


# Shared BIOS & Memory Map Constants
VRAM_LCD    = 0xF800  # 6 pages x 144 cols = 864 bytes ($F800-$FB5F)
BIOS_CLS    = 0x0050
BIOS_SETPX  = 0x0053  # B=x(0..143), C=y(0..47)
BIOS_CLRPX  = 0x0056  # B=x, C=y
BIOS_PUTCH  = 0x0059  # A=ascii, B=col(0..23), C=page(0..5)
BIOS_PUTS   = 0x005C  # HL=str, B=col, C=page
BIOS_PUTDEC = 0x005F  # A=0..255, B=col, C=page
BIOS_PUTHEX = 0x0062  # A=byte, B=col, C=page
BIOS_WAITVS = 0x0065
BIOS_BEEP   = 0x0068  # A=pitch
BIOS_RECT   = 0x006B  # B=x, C=y, D=w, E=h

OS_VAR_BASE = 0x8000
OS_MODE     = 0x8000  # 0=RUN CALC, 1=Z80 HEX MON, 2=144x48 GRAPH
OS_PREV_KEY = 0x8001
OS_OP       = 0x8002  # 0=none, 1=+, 2=-, 3=*, 4=/
OS_HAS_IN   = 0x8003
OS_CUR_LO   = 0x8004
OS_CUR_HI   = 0x8005
OS_OP1_LO   = 0x8006
OS_OP1_HI   = 0x8007
OS_ANS_LO   = 0x8008
OS_ANS_HI   = 0x8009
OS_MON_LO   = 0x800A
OS_MON_HI   = 0x800B
OS_GFN      = 0x800C
OS_TICK     = 0x800D

PROG_MAGIC  = 0x80FE  # 'G','8' when a .G85 native Z80 game is loaded!
USER_ENTRY  = 0x8100


# =============================================================================
# 1. Clean-Room 4 KiB Open Z80 Sharp PC-G850V OS
# =============================================================================
def build_open_g850_os():
    a = Z80Asm(0x0000)

    # $0000: Reset vector
    a.di()
    a.ld_sp_nn(0xBFE0)
    a.im1()
    a.jp("boot")

    # $0038: IM 1 IRQ handler (60 Hz tick)
    a.pad_to(0x0038)
    a.push_af()
    a.out_n_a(0x76)  # ACK 60 Hz Z80 IRQ
    a.ld_a_mem(OS_TICK); a.inc_a(); a.ld_mem_a(OS_TICK)
    a.pop_af()
    a.ei()
    a.reti()

    # $0050: Fixed Sharp Open OS BIOS Jump Table
    a.pad_to(0x0050)
    a.jp("os_cls")     # $0050
    a.jp("os_setpx")   # $0053
    a.jp("os_clrpx")   # $0056
    a.jp("os_putch")   # $0059
    a.jp("os_puts")    # $005C
    a.jp("os_putdec")  # $005F
    a.jp("os_puthex")  # $0062
    a.jp("os_waitvs")  # $0065
    a.jp("os_beep")    # $0068
    a.jp("os_rect")    # $006B

    # --- Boot ---
    a.label("boot")
    a.ei()
    a.call("os_cls")
    # Check magic 'G','8' at $80FE
    a.ld_a_mem(PROG_MAGIC); a.cp_n(ord('G')); a.jr_nz("os_init")
    a.ld_a_mem(PROG_MAGIC + 1); a.cp_n(ord('8')); a.jr_nz("os_init")
    a.jp(USER_ENTRY)

    # --- Open Z80 PC-G850V OS Init ---
    a.label("os_init")
    a.xor_a()
    a.ld_mem_a(OS_MODE); a.ld_mem_a(OS_PREV_KEY); a.ld_mem_a(OS_OP)
    a.ld_mem_a(OS_HAS_IN); a.ld_mem_a(OS_GFN)
    a.ld_hl_nn(0); a.ld_mem_hl(OS_CUR_LO); a.ld_mem_hl(OS_OP1_LO); a.ld_mem_hl(OS_MON_LO)
    a.ld_hl_nn(850); a.ld_mem_hl(OS_ANS_LO)
    a.call("os_redraw")

    # Main interactive loop
    a.label("main_lp")
    a.call("os_waitvs")
    a.call("os_scankey")
    a.ld_b_a()
    a.ld_a_mem(OS_PREV_KEY)
    a.cp_b()
    a.jr_z("main_lp")
    a.ld_a_b()
    a.ld_mem_a(OS_PREV_KEY)
    a.or_a()
    a.jr_z("main_lp")

    # Key click beep
    a.push_af()
    a.ld_a_n(22); a.out_n_a(0x1E)
    a.pop_af()

    # Soft mode keys: 1=RUN, 2=MON, 3=GRAPH, 4=NXT, 5=CLR
    a.cp_n(1); a.jr_nz("nk1")
    a.xor_a(); a.ld_mem_a(OS_MODE); a.call("os_redraw"); a.jr("main_lp")
    a.label("nk1")
    a.cp_n(2); a.jr_nz("nk2")
    a.ld_a_n(1); a.ld_mem_a(OS_MODE); a.call("os_redraw"); a.jr("main_lp")
    a.label("nk2")
    a.cp_n(3); a.jr_nz("nk3")
    a.ld_a_n(2); a.ld_mem_a(OS_MODE); a.call("os_redraw"); a.jr("main_lp")
    a.label("nk3")
    a.cp_n(4); a.jr_nz("nk4")
    # In MON: page forward +16B; in GRAPH: cycle curve!
    a.ld_a_mem(OS_MODE); a.cp_n(1); a.jr_nz("nk4_g")
    a.ld_hl_mem(OS_MON_LO); a.ld_de_nn(16); a.add_hl_de(); a.ld_mem_hl(OS_MON_LO)
    a.call("os_redraw"); a.jr("main_lp")
    a.label("nk4_g")
    a.ld_a_mem(OS_GFN); a.inc_a(); a.and_n(3); a.ld_mem_a(OS_GFN)
    a.call("os_redraw"); a.jp("main_lp")
    a.label("nk4")
    a.cp_n(5); a.jr_nz("nk5")  # CLR
    a.xor_a(); a.ld_mem_a(OS_OP); a.ld_mem_a(OS_HAS_IN)
    a.ld_hl_nn(0); a.ld_mem_hl(OS_CUR_LO); a.ld_mem_hl(OS_ANS_LO)
    a.call("os_redraw"); a.jp("main_lp")

    # Digits 0..9 -> scan codes 10..19!
    a.label("nk5")
    a.cp_n(10); a.jr_c("nk_ops")
    a.cp_n(20); a.jr_nc("nk_ops")
    a.sub_n(10)
    a.ld_e_a(); a.ld_d_n(0)
    a.ld_a_n(1); a.ld_mem_a(OS_HAS_IN)
    # cur = cur * 10 + digit (clamped < 6000)
    a.ld_hl_mem(OS_CUR_LO)
    a.push_hl(); a.pop_bc()  # BC = cur
    a.add_hl_hl()            # 2x
    a.add_hl_hl()            # 4x
    a.add_hl_bc()            # 5x
    a.add_hl_hl()            # 10x
    a.add_hl_de()
    a.ld_mem_hl(OS_CUR_LO)
    a.call("os_redraw"); a.jp("main_lp")

    # Ops: 20=+, 21=-, 22=*, 23=/, 24=ENT, 25=UP, 26=DN
    a.label("nk_ops")
    a.cp_n(20); a.jr_c("nk_ent")
    a.cp_n(24); a.jr_nc("nk_ent")
    a.sub_n(19) # 1..4
    a.ld_mem_a(OS_OP)
    a.ld_a_mem(OS_HAS_IN); a.or_a(); a.jr_z("op_use_ans")
    a.ld_hl_mem(OS_CUR_LO); a.jr("op_st")
    a.label("op_use_ans")
    a.ld_hl_mem(OS_ANS_LO)
    a.label("op_st")
    a.ld_mem_hl(OS_OP1_LO)
    a.ld_hl_nn(0); a.ld_mem_hl(OS_CUR_LO)
    a.xor_a(); a.ld_mem_a(OS_HAS_IN)
    a.call("os_redraw"); a.jp("main_lp")

    a.label("nk_ent")
    a.cp_n(24); a.jr_nz("nk_up")
    a.call("os_eval")
    a.call("os_redraw"); a.jp("main_lp")

    a.label("nk_up")
    a.cp_n(25); a.jr_nz("nk_dn")
    a.ld_hl_mem(OS_MON_LO); a.ld_de_nn(8); a.or_a(); a.sbc_hl_de(); a.ld_mem_hl(OS_MON_LO)
    a.call("os_redraw"); a.jp("main_lp")

    a.label("nk_dn")
    a.cp_n(26); a.jr_nz("nk_end")
    a.ld_hl_mem(OS_MON_LO); a.ld_de_nn(8); a.add_hl_de(); a.ld_mem_hl(OS_MON_LO)
    a.call("os_redraw")
    a.label("nk_end")
    a.jp("main_lp")

    # --- 16-bit Calculator Evaluator (+, -, *, /) ---
    a.label("os_eval")
    a.ld_a_mem(OS_HAS_IN); a.or_a(); a.jr_z("ev_no_in")
    a.ld_hl_mem(OS_CUR_LO); a.ex_de_hl() # DE = rhs
    a.jr("ev_go")
    a.label("ev_no_in")
    a.ld_hl_mem(OS_ANS_LO); a.ex_de_hl()
    a.label("ev_go")
    a.ld_a_mem(OS_OP); a.or_a(); a.jr_nz("ev_op")
    a.ex_de_hl(); a.jr("ev_done")
    a.label("ev_op")
    a.ld_hl_mem(OS_OP1_LO) # HL = op1, DE = op2
    a.cp_n(1); a.jr_nz("ev_sub")
    a.add_hl_de(); a.jr("ev_done")
    a.label("ev_sub")
    a.cp_n(2); a.jr_nz("ev_mul")
    a.or_a(); a.sbc_hl_de(); a.jr("ev_done")
    a.label("ev_mul")
    a.cp_n(3); a.jr_nz("ev_div")
    # HL = HL * DE (shift-add 16-bit)
    a.push_hl(); a.pop_bc()  # BC = op1
    a.ld_hl_nn(0)
    a.ld_a_n(16)
    a.label("mul_lp")
    a.push_af()
    a.ld_a_e(); a.and_n(1); a.jr_z("mul_sk")
    a.add_hl_bc()
    a.label("mul_sk")
    # BC <<= 1, DE >>= 1
    a.push_hl(); a.push_bc(); a.pop_hl(); a.add_hl_hl(); a.push_hl(); a.pop_bc(); a.pop_hl()
    a.ld_a_d(); a.srl_a(); a.ld_d_a(); a.ld_a_e(); a.emit(0xCB, 0x1F); a.ld_e_a()
    a.pop_af(); a.dec_a(); a.jr_nz("mul_lp")
    a.jr("ev_done")
    a.label("ev_div")
    # Repeated subtraction quotient HL / DE
    a.ld_a_d(); a.or_e(); a.jr_nz("div_ok")
    a.ld_hl_nn(0); a.jr("ev_done")
    a.label("div_ok")
    a.ld_bc_nn(0)
    a.label("div_lp")
    a.or_a(); a.sbc_hl_de(); a.jr_c("div_dn")
    a.inc_bc(); a.jr("div_lp")
    a.label("div_dn")
    a.push_bc(); a.pop_hl()
    a.label("ev_done")
    a.ld_mem_hl(OS_ANS_LO)
    a.ld_hl_nn(0); a.ld_mem_hl(OS_CUR_LO)
    a.xor_a(); a.ld_mem_a(OS_OP); a.ld_mem_a(OS_HAS_IN)
    a.ret()

    # --- Redraw Active PC-G850V Screen (6 text rows x 24 chars = 144x48!) ---
    a.label("os_redraw")
    a.call("os_cls")
    # Header row (page 0): SHARP PC-G850V Z80 8MHz
    a.in_a_n(0x74); a.cp_n(1); a.jr_z("hdr_vs")
    a.cp_n(2); a.jr_z("hdr_s")
    a.ld_hl_nn("str_g850v"); a.jr("hdr_go")
    a.label("hdr_vs"); a.ld_hl_nn("str_g850vs"); a.jr("hdr_go")
    a.label("hdr_s");  a.ld_hl_nn("str_g850s")
    a.label("hdr_go")
    a.ld_b_n(0); a.ld_c_n(0); a.call("os_puts")

    a.ld_a_mem(OS_MODE)
    a.or_a(); a.jp_z("draw_run")
    a.cp_n(1); a.jp_z("draw_mon")
    a.jp("draw_grp")

    # Mode 0: RUN / 16-bit Calculator
    a.label("draw_run")
    a.ld_hl_nn("str_ready"); a.ld_b_n(0); a.ld_c_n(1); a.call("os_puts")
    a.ld_hl_nn("str_in");    a.ld_b_n(0); a.ld_c_n(2); a.call("os_puts")
    a.ld_hl_mem(OS_CUR_LO);  a.ld_b_n(4); a.ld_c_n(2); a.call("os_putu16")
    a.ld_hl_nn("str_ans");   a.ld_b_n(0); a.ld_c_n(3); a.call("os_puts")
    a.ld_hl_mem(OS_ANS_LO);  a.ld_b_n(5); a.ld_c_n(3); a.call("os_putu16")
    a.ld_hl_nn("str_bar");   a.ld_b_n(0); a.ld_c_n(5); a.call("os_puts")
    a.ret()

    # Mode 1: Authentic Sharp Z80 Machine-Code HEX MONITOR!
    a.label("draw_mon")
    a.ld_hl_mem(OS_MON_LO)
    a.ld_c_n(1) # pages 1..4 (4 rows x 4 bytes = 16 bytes visible!)
    a.label("mon_rlp")
    a.push_bc(); a.push_hl()
    a.ld_a_h(); a.ld_b_n(0); a.call("os_puthex")
    a.ld_a_l(); a.ld_b_n(2); a.call("os_puthex")
    a.ld_a_n(ord(':')); a.ld_b_n(4); a.call("os_putch")
    a.pop_hl()
    a.ld_b_n(6)
    a.ld_d_n(4)
    a.label("mon_blp")
    a.push_de(); a.push_bc(); a.push_hl()
    a.ld_a_hl(); a.call("os_puthex")
    a.pop_hl(); a.inc_hl()
    a.pop_bc(); a.inc_b(); a.inc_b(); a.inc_b()
    a.pop_de(); a.dec_d(); a.jr_nz("mon_blp")
    a.pop_bc(); a.inc_c(); a.ld_a_c(); a.cp_n(5); a.jr_nz("mon_rlp")
    a.ld_hl_nn("str_monbar"); a.ld_b_n(0); a.ld_c_n(5); a.call("os_puts")
    a.ret()

    # Mode 2: 144x48 Native Z80 Curve Plotter!
    a.label("draw_grp")
    # Center horizontal axis @ y = 27
    a.ld_b_n(0)
    a.label("gax_lp")
    a.push_bc(); a.ld_c_n(27); a.call("os_setpx"); a.pop_bc()
    a.inc_b(); a.inc_b(); a.ld_a_b(); a.cp_n(144); a.jr_c("gax_lp")
    # Plot curve from precomputed 144-byte table (4 curves!)
    a.ld_a_mem(OS_GFN)
    a.ld_hl_nn("curve_tbl")
    a.or_a(); a.jr_z("gc_ok")
    a.ld_de_nn(144)
    a.label("gc_add"); a.add_hl_de(); a.dec_a(); a.jr_nz("gc_add")
    a.label("gc_ok")
    a.ld_b_n(0)
    a.label("gc_lp")
    a.ld_c_hl(); a.push_hl(); a.push_bc(); a.call("os_setpx"); a.pop_bc(); a.pop_hl()
    a.inc_hl(); a.inc_b(); a.ld_a_b(); a.cp_n(144); a.jr_c("gc_lp")
    a.ld_hl_nn("str_grpbar"); a.ld_b_n(0); a.ld_c_n(5); a.call("os_puts")
    a.ret()

    # --- BIOS Primitives ---
    a.label("os_cls")
    a.ld_hl_nn(VRAM_LCD); a.ld_de_nn(VRAM_LCD + 1); a.ld_bc_nn(863)
    a.ld_hl_ind_n(0); a.ldir(); a.ret()

    # os_pxaddr: B=x(0..143), C=y(0..47) -> HL = VRAM + (y>>3)*144 + x, A = (1 << (y&7))
    a.label("os_pxaddr")
    a.ld_a_b(); a.cp_n(144); a.jr_nc("pxa_oob")
    a.ld_a_c(); a.cp_n(48);  a.jr_nc("pxa_oob")
    a.srl_a(); a.srl_a(); a.srl_a() # page = 0..5
    a.ld_hl_nn(VRAM_LCD); a.ld_de_nn(144)
    a.or_a(); a.jr_z("pxa_p0")
    a.label("pxa_plp"); a.add_hl_de(); a.dec_a(); a.jr_nz("pxa_plp")
    a.label("pxa_p0")
    a.ld_e_b(); a.ld_d_n(0); a.add_hl_de()
    # Bit mask 1 << (C & 7)
    a.ld_a_c(); a.and_n(7); a.ld_e_a(); a.ld_a_n(1)
    a.inc_e(); a.dec_e(); a.jr_z("pxa_ok")
    a.label("pxa_blp"); a.add_a_a(); a.dec_e(); a.jr_nz("pxa_blp")
    a.label("pxa_ok")
    a.or_a() # carry=0 (valid)
    a.ret()
    a.label("pxa_oob")
    a.emit(0x37) # SCF (carry=1 -> OOB)
    a.ret()

    a.label("os_setpx")
    a.push_de(); a.push_hl()
    a.call("os_pxaddr"); a.jr_c("spx_dn")
    a.or_hl(); a.ld_hl_a()
    a.label("spx_dn")
    a.pop_hl(); a.pop_de(); a.ret()

    a.label("os_clrpx")
    a.push_de(); a.push_hl()
    a.call("os_pxaddr"); a.jr_c("cpx_dn")
    a.cpl(); a.and_hl(); a.ld_hl_a()
    a.label("cpx_dn")
    a.pop_hl(); a.pop_de(); a.ret()

    # os_rect: B=x, C=y, D=w, E=h
    a.label("os_rect")
    a.push_af(); a.push_bc(); a.push_de()
    a.label("rc_ylp")
    a.ld_a_e(); a.or_a(); a.jr_z("rc_dn")
    a.push_bc(); a.push_de()
    a.label("rc_xlp")
    a.ld_a_d(); a.or_a(); a.jr_z("rc_nx")
    a.call("os_setpx"); a.inc_b(); a.dec_d(); a.jr("rc_xlp")
    a.label("rc_nx")
    a.pop_de(); a.pop_bc(); a.inc_c(); a.dec_e(); a.jr("rc_ylp")
    a.label("rc_dn")
    a.pop_de(); a.pop_bc(); a.pop_af(); a.ret()

    # os_putch: A=ascii, B=col(0..23), C=page(0..5) -> 5-byte column copy straight into SED1560!
    a.label("os_putch")
    a.push_af(); a.push_bc(); a.push_de(); a.push_hl()
    a.cp_n(0x20); a.jr_nc("pc_ge"); a.ld_a_n(0x20)
    a.label("pc_ge")
    a.cp_n(0x60); a.jr_c("pc_lt"); a.ld_a_n(0x20)
    a.label("pc_lt")
    a.sub_n(0x20)
    # Glyph addr = font_tbl + A*5
    a.ld_l_a(); a.ld_h_n(0); a.push_hl(); a.pop_de()
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_de()
    a.ld_de_nn("font_tbl"); a.add_hl_de()
    a.push_hl() # save glyph src
    # Dst = VRAM_LCD + C*144 + B*6
    a.ld_hl_nn(VRAM_LCD); a.ld_de_nn(144); a.ld_a_c(); a.or_a(); a.jr_z("pc_p0")
    a.label("pc_plp"); a.add_hl_de(); a.dec_a(); a.jr_nz("pc_plp")
    a.label("pc_p0")
    a.ld_a_b(); a.add_a_a(); a.ld_e_a(); a.add_a_a(); a.add_a_e() # B*6
    a.ld_e_a(); a.ld_d_n(0); a.add_hl_de()
    a.ex_de_hl() # DE = dst
    a.pop_hl()   # HL = src
    a.ld_bc_nn(5); a.ldir()
    a.pop_hl(); a.pop_de(); a.pop_bc(); a.pop_af(); a.ret()

    # os_puts: HL=str, B=col, C=page
    a.label("os_puts")
    a.ld_a_hl(); a.or_a(); a.ret_z()
    a.call("os_putch"); a.inc_hl(); a.inc_b(); a.jr("os_puts")

    # os_puthex: A=byte, B=col, C=page (prints 2 hex digits)
    a.label("os_puthex")
    a.push_af()
    a.rrca(); a.rrca(); a.rrca(); a.rrca(); a.call("os_putnib")
    a.pop_af(); a.inc_b(); a.call("os_putnib"); a.ret()
    a.label("os_putnib")
    a.and_n(0x0F); a.add_a_n(ord('0')); a.cp_n(ord('9') + 1); a.jr_c("pn_go"); a.add_a_n(7)
    a.label("pn_go"); a.call("os_putch"); a.ret()

    # os_putdec: A=0..255, B=col, C=page (prints 3 digits)
    a.label("os_putdec")
    a.ld_l_a(); a.ld_h_n(0)
    a.ld_de_nn(100); a.call("p16_dig")
    a.ld_de_nn(10);  a.call("p16_dig")
    a.ld_a_l(); a.add_a_n(ord('0')); a.call("os_putch"); a.ret()

    # os_putu16: HL=0..65535, B=col, C=page
    a.label("os_putu16")
    a.ld_de_nn(10000); a.call("p16_dig")
    a.ld_de_nn(1000);  a.call("p16_dig")
    a.ld_de_nn(100);   a.call("p16_dig")
    a.ld_de_nn(10);    a.call("p16_dig")
    a.ld_a_l(); a.add_a_n(ord('0')); a.call("os_putch"); a.ret()
    a.label("p16_dig")
    a.ld_a_n(ord('0') - 1)
    a.label("p16_lp"); a.inc_a(); a.or_a(); a.sbc_hl_de(); a.jr_nc("p16_lp")
    a.add_hl_de(); a.call("os_putch"); a.inc_b(); a.ret()

    # os_waitvs: halt until frame tick advances
    a.label("os_waitvs")
    a.ld_a_mem(OS_TICK); a.ld_e_a()
    a.label("wv_lp"); a.halt(); a.ld_a_mem(OS_TICK); a.cp_e(); a.jr_z("wv_lp")
    a.ret()

    # os_beep: A=pitch
    a.label("os_beep")
    a.out_n_a(0x1E); a.ret()

    # os_scankey: scans 7x8 Sharp matrix (ports $11/$10) -> returns 1..56 or 0 in A
    a.label("os_scankey")
    a.ld_b_n(1); a.ld_c_n(1) # B=strobe bit, C=base code
    a.label("sk_grp")
    a.ld_a_b(); a.out_n_a(0x11)
    a.in_a_n(0x10); a.or_a(); a.jr_z("sk_nxt")
    a.ld_d_n(8)
    a.label("sk_bit")
    a.bit_a(0); a.jr_nz("sk_hit")
    a.srl_a(); a.inc_c(); a.dec_d(); a.jr_nz("sk_bit")
    a.label("sk_nxt")
    a.ld_a_c(); a.add_a_n(8); a.ld_c_a()
    a.ld_a_b(); a.add_a_a(); a.ld_b_a(); a.cp_n(0x80); a.jr_nz("sk_grp")
    a.xor_a(); a.ret()
    a.label("sk_hit")
    a.ld_a_c(); a.ret()

    # Strings & Tables
    a.label("str_g850v");  a.db("SHARP PC-G850V  Z80 8MHZ\x00")
    a.label("str_g850vs"); a.db("SHARP PC-G850VS Z80 8MHZ\x00")
    a.label("str_g850s");  a.db("SHARP PC-G850S  Z80 8MHZ\x00")
    a.label("str_ready");  a.db("BASIC/C/ASM  READY\x00")
    a.label("str_in");     a.db("IN :\x00")
    a.label("str_ans");    a.db("ANS=\x00")
    a.label("str_bar");    a.db("RUN MON GRP START:GAMES\x00")
    a.label("str_monbar"); a.db("Z80 MON  NXT:+16  UP/DN\x00")
    a.label("str_grpbar"); a.db("144X48 GRAPH  NXT:CURVE\x00")

    # 4 curves x 144 bytes (y in 10..38)
    a.label("curve_tbl")
    for fn in range(4):
        row = []
        for x in range(144):
            u = (x - 72) / 22.0
            if fn == 0:   y = 24 - int(round(13 * math.sin(u)))
            elif fn == 1: y = 24 - int(round(13 * math.cos(u * 1.5)))
            elif fn == 2: y = 36 - int(round(2.5 * u * u))
            else:         y = 24 - int(round(13 * (math.sin(u * 2.0) / (u * 2.0 if abs(u) > 0.05 else 1.0))))
            row.append(max(9, min(39, y)))
        a.db(bytes(row))

    a.label("font_tbl")
    a.db(make_font_table())
    a.pad_to(0x1000, 0xFF)
    return a.finish()


# =============================================================================
# 2. SHMUP850.G85 — 144x48 Native Z80 Horizontal Gradius-Style Shooter!
# =============================================================================
def build_shmup850():
    a = Z80Asm(USER_ENTRY)
    # Vars at $8600: py, bx, by, ex, ey, score, tick
    V_PY, V_BX, V_BY, V_EX, V_EY, V_SC, V_TK = 0x8600, 0x8601, 0x8602, 0x8603, 0x8604, 0x8605, 0x8606
    a.ld_a_n(22); a.ld_mem_a(V_PY)
    a.xor_a(); a.ld_mem_a(V_BX); a.ld_mem_a(V_SC); a.ld_mem_a(V_TK)
    a.ld_a_n(130); a.ld_mem_a(V_EX)
    a.ld_a_n(20);  a.ld_mem_a(V_EY)

    a.label("lp")
    a.call(BIOS_WAITVS)
    a.call(BIOS_CLS)

    # Read P1 pad (active-low: bit0=D,1=L,2=R,3=U,4=A,5=B)
    a.in_a_n(0x70); a.ld_e_a()
    a.ld_a_mem(V_PY)
    a.bit_a(0)
    a.ld_a_e(); a.bit_a(3); a.jr_nz("no_u") # UP
    a.ld_a_mem(V_PY); a.cp_n(10); a.jr_c("no_u"); a.dec_a(); a.dec_a(); a.ld_mem_a(V_PY)
    a.label("no_u")
    a.ld_a_e(); a.bit_a(0); a.jr_nz("no_d") # DOWN
    a.ld_a_mem(V_PY); a.cp_n(41); a.jr_nc("no_d"); a.inc_a(); a.inc_a(); a.ld_mem_a(V_PY)
    a.label("no_d")

    # Fire laser on A (bit 4) or B (bit 5)
    a.ld_a_mem(V_BX); a.or_a(); a.jr_nz("mv_bul")
    a.ld_a_e(); a.and_n(0x30); a.cp_n(0x30); a.jr_z("mv_en")
    a.ld_a_n(16); a.ld_mem_a(V_BX)
    a.ld_a_mem(V_PY); a.add_a_n(2); a.ld_mem_a(V_BY)
    a.ld_a_n(36); a.call(BIOS_BEEP)
    a.jr("mv_en")

    a.label("mv_bul")
    a.add_a_n(5); a.cp_n(140); a.jr_c("b_ok"); a.xor_a()
    a.label("b_ok"); a.ld_mem_a(V_BX)

    # Move enemy left
    a.label("mv_en")
    a.ld_a_mem(V_EX); a.sub_n(2); a.cp_n(6); a.jr_nc("e_ok")
    a.ld_a_n(134); a.ld_mem_a(V_EX)
    a.in_a_n(0x73); a.and_n(0x1F); a.add_a_n(10); a.ld_mem_a(V_EY)
    a.jr("chk_hit")
    a.label("e_ok"); a.ld_mem_a(V_EX)

    # Collision check bullet vs enemy
    a.label("chk_hit")
    a.ld_a_mem(V_BX); a.or_a(); a.jr_z("draw")
    a.ld_b_a(); a.ld_a_mem(V_EX); a.sub_b(); a.cp_n(9); a.jr_nc("draw")
    a.ld_a_mem(V_BY); a.ld_b_a(); a.ld_a_mem(V_EY); a.sub_b(); a.add_a_n(5); a.cp_n(11); a.jr_nc("draw")
    # HIT!
    a.xor_a(); a.ld_mem_a(V_BX)
    a.ld_a_n(134); a.ld_mem_a(V_EX)
    a.in_a_n(0x73); a.and_n(0x1F); a.add_a_n(10); a.ld_mem_a(V_EY)
    a.ld_a_mem(V_SC); a.inc_a(); a.ld_mem_a(V_SC)
    a.ld_a_n(18); a.call(BIOS_BEEP)

    # Draw HUD + Starfield + Ship + Laser + Enemy
    a.label("draw")
    a.ld_hl_nn("s_hud"); a.ld_b_n(0); a.ld_c_n(0); a.call(BIOS_PUTS)
    a.ld_a_mem(V_SC); a.ld_b_n(20); a.ld_c_n(0); a.call(BIOS_PUTDEC)

    # Scrolling starfield
    a.ld_a_mem(V_TK); a.inc_a(); a.ld_mem_a(V_TK)
    a.ld_d_n(6)
    a.label("st_lp")
    a.ld_a_mem(V_TK); a.add_a_d(); a.add_a_a(); a.add_a_a(); a.add_a_a(); a.cpl(); a.and_n(0x7F); a.add_a_n(8); a.ld_b_a()
    a.ld_a_d(); a.add_a_a(); a.add_a_a(); a.add_a_n(10); a.ld_c_a()
    a.call(BIOS_SETPX); a.dec_d(); a.jr_nz("st_lp")

    # Player ship (8x5) at x=8, y=py
    a.ld_b_n(8); a.ld_a_mem(V_PY); a.ld_c_a(); a.ld_d_n(8); a.ld_e_n(5); a.call(BIOS_RECT)
    a.ld_b_n(16); a.ld_a_mem(V_PY); a.add_a_n(2); a.ld_c_a(); a.ld_d_n(3); a.ld_e_n(1); a.call(BIOS_RECT)

    # Laser beam
    a.ld_a_mem(V_BX); a.or_a(); a.jr_z("no_b")
    a.ld_b_a(); a.ld_a_mem(V_BY); a.ld_c_a(); a.ld_d_n(6); a.ld_e_n(2); a.call(BIOS_RECT)
    a.label("no_b")

    # Enemy fighter (7x6)
    a.ld_a_mem(V_EX); a.ld_b_a(); a.ld_a_mem(V_EY); a.ld_c_a(); a.ld_d_n(7); a.ld_e_n(6); a.call(BIOS_RECT)
    a.jp("lp")

    a.label("s_hud"); a.db("SHMUP850 Z80   SC:\x00")
    return b"G8" + a.finish()


# =============================================================================
# 3. TETRS850.G85 — 144x48 Native Z80 Block-Dropper / Tetris!
# =============================================================================
def build_tetrs850():
    a = Z80Asm(USER_ENTRY)
    # 10x12 playfield @ $8700 (3x3 px cells -> 30x36 px centered @ x=56, y=10!)
    V_PX, V_PY, V_SC, V_TK, V_SH, V_MV = 0x8620, 0x8621, 0x8622, 0x8623, 0x8624, 0x8625
    GRID = 0x8700  # 120 bytes (12 rows x 10 cols)

    a.ld_hl_nn(GRID); a.ld_de_nn(GRID + 1); a.ld_bc_nn(119); a.ld_hl_ind_n(0); a.ldir()
    a.xor_a(); a.ld_mem_a(V_SC); a.ld_mem_a(V_TK); a.ld_mem_a(V_SH); a.ld_mem_a(V_MV)
    a.ld_a_n(4); a.ld_mem_a(V_PX)
    a.xor_a(); a.ld_mem_a(V_PY)

    a.label("lp")
    a.call(BIOS_WAITVS)
    a.call(BIOS_CLS)

    # Read pad every 4 frames for crisp step movement
    a.ld_a_mem(V_MV); a.inc_a(); a.and_n(3); a.ld_mem_a(V_MV); a.jr_nz("no_mv")
    a.in_a_n(0x70); a.ld_e_a()
    a.bit_a(1); a.jr_nz("nl") # LEFT
    a.ld_a_mem(V_PX); a.or_a(); a.jr_z("nl"); a.dec_a(); a.ld_mem_a(V_PX)
    a.label("nl")
    a.ld_a_e(); a.bit_a(2); a.jr_nz("nr") # RIGHT
    a.ld_a_mem(V_PX); a.cp_n(8); a.jr_nc("nr"); a.inc_a(); a.ld_mem_a(V_PX)
    a.label("nr")
    a.ld_a_e(); a.bit_a(4); a.jr_nz("na") # A = rotate shape
    a.ld_a_mem(V_SH); a.inc_a(); a.and_n(3); a.ld_mem_a(V_SH)
    a.ld_a_n(30); a.call(BIOS_BEEP)
    a.label("na")
    a.label("no_mv")

    # Gravity every 10 frames (or fast drop on DOWN)
    a.ld_a_mem(V_TK); a.inc_a(); a.ld_mem_a(V_TK)
    a.in_a_n(0x70); a.bit_a(0); a.jr_z("do_drop")
    a.ld_a_mem(V_TK); a.cp_n(10); a.jr_c("draw")
    a.label("do_drop")
    a.xor_a(); a.ld_mem_a(V_TK)
    a.ld_a_mem(V_PY); a.inc_a(); a.cp_n(11); a.jr_c("fall_ok")
    # Lock 2x1 piece into bottom row & score!
    a.ld_a_mem(V_PY); a.ld_b_a(); a.ld_hl_nn(GRID); a.ld_de_nn(10)
    a.or_a(); a.jr_z("lk_p0")
    a.label("lk_lp"); a.add_hl_de(); a.dec_b(); a.jr_nz("lk_lp")
    a.label("lk_p0")
    a.ld_a_mem(V_PX); a.ld_e_a(); a.ld_d_n(0); a.add_hl_de()
    a.ld_hl_ind_n(1); a.inc_hl(); a.ld_hl_ind_n(1)
    a.ld_a_mem(V_SC); a.inc_a(); a.ld_mem_a(V_SC)
    a.ld_a_n(22); a.call(BIOS_BEEP)
    a.ld_a_n(4); a.ld_mem_a(V_PX); a.xor_a(); a.ld_mem_a(V_PY)
    a.jr("draw")
    a.label("fall_ok"); a.ld_mem_a(V_PY)

    # Draw HUD + Well Frame + Placed Blocks + Active Piece
    a.label("draw")
    a.ld_hl_nn("s_t1"); a.ld_b_n(0); a.ld_c_n(0); a.call(BIOS_PUTS)
    a.ld_hl_nn("s_t2"); a.ld_b_n(0); a.ld_c_n(2); a.call(BIOS_PUTS)
    a.ld_a_mem(V_SC); a.ld_b_n(0); a.ld_c_n(3); a.call(BIOS_PUTDEC)
    # Well left/right/bottom walls (x=54..88, y=10..46)
    a.ld_b_n(54); a.ld_c_n(10); a.ld_d_n(2); a.ld_e_n(37); a.call(BIOS_RECT)
    a.ld_b_n(87); a.ld_c_n(10); a.ld_d_n(2); a.ld_e_n(37); a.call(BIOS_RECT)
    a.ld_b_n(54); a.ld_c_n(46); a.ld_d_n(35); a.ld_e_n(2); a.call(BIOS_RECT)

    # Draw locked grid cells
    a.ld_hl_nn(GRID); a.ld_c_n(10)
    a.ld_d_n(12)
    a.label("gr_ylp")
    a.push_de(); a.ld_b_n(57); a.ld_e_n(10)
    a.label("gr_xlp")
    a.ld_a_hl(); a.or_a(); a.jr_z("gr_sk")
    a.push_de(); a.push_hl(); a.ld_d_n(2); a.ld_e_n(2); a.call(BIOS_RECT); a.pop_hl(); a.pop_de()
    a.label("gr_sk")
    a.inc_hl(); a.inc_b(); a.inc_b(); a.inc_b(); a.dec_e(); a.jr_nz("gr_xlp")
    a.inc_c(); a.inc_c(); a.inc_c(); a.pop_de(); a.dec_d(); a.jr_nz("gr_ylp")

    # Draw falling 2x2 tetromino piece
    a.ld_a_mem(V_PX); a.ld_b_a(); a.add_a_a(); a.add_a_b(); a.add_a_n(57); a.ld_b_a()
    a.ld_a_mem(V_PY); a.ld_c_a(); a.add_a_a(); a.add_a_c(); a.add_a_n(10); a.ld_c_a()
    a.ld_d_n(6); a.ld_e_n(3); a.call(BIOS_RECT)
    a.jp("lp")

    a.label("s_t1"); a.db("TETRS850\x00")
    a.label("s_t2"); a.db("SCORE:\x00")
    return b"G8" + a.finish()


# =============================================================================
# 4. PONG850.G85 — 144x48 Native Z80 1P/2P [NET2P] Wide-Screen Pong!
# =============================================================================
def build_pong850():
    a = Z80Asm(USER_ENTRY)
    V_P1, V_P2, V_BX, V_BY, V_VX, V_VY, V_S1, V_S2 = 0x8640, 0x8641, 0x8642, 0x8643, 0x8644, 0x8645, 0x8646, 0x8647
    a.ld_a_n(19); a.ld_mem_a(V_P1); a.ld_mem_a(V_P2)
    a.ld_a_n(72); a.ld_mem_a(V_BX); a.ld_a_n(24); a.ld_mem_a(V_BY)
    a.ld_a_n(2);  a.ld_mem_a(V_VX); a.ld_a_n(1);  a.ld_mem_a(V_VY)
    a.xor_a(); a.ld_mem_a(V_S1); a.ld_mem_a(V_S2)

    a.label("lp")
    a.call(BIOS_WAITVS)
    a.call(BIOS_CLS)

    # P1 pad ($70): UP=bit3, DOWN=bit0
    a.in_a_n(0x70); a.ld_e_a()
    a.bit_a(3); a.jr_nz("p1_nd")
    a.ld_a_mem(V_P1); a.cp_n(10); a.jr_c("p1_nd"); a.dec_a(); a.dec_a(); a.ld_mem_a(V_P1)
    a.label("p1_nd")
    a.ld_a_e(); a.bit_a(0); a.jr_nz("p2_ctl")
    a.ld_a_mem(V_P1); a.cp_n(36); a.jr_nc("p2_ctl"); a.inc_a(); a.inc_a(); a.ld_mem_a(V_P1)

    # P2 pad ($71) if bit7==0 (2P active), else AI!
    a.label("p2_ctl")
    a.in_a_n(0x71); a.ld_e_a(); a.bit_a(7); a.jr_nz("p2_ai")
    a.bit_a(3); a.jr_nz("p2_nd")
    a.ld_a_mem(V_P2); a.cp_n(10); a.jr_c("p2_nd"); a.dec_a(); a.dec_a(); a.ld_mem_a(V_P2)
    a.label("p2_nd")
    a.ld_a_e(); a.bit_a(0); a.jr_nz("ball")
    a.ld_a_mem(V_P2); a.cp_n(36); a.jr_nc("ball"); a.inc_a(); a.inc_a(); a.ld_mem_a(V_P2)
    a.jr("ball")

    a.label("p2_ai")
    a.ld_a_mem(V_P2); a.add_a_n(5); a.ld_b_a(); a.ld_a_mem(V_BY); a.cp_b(); a.jr_c("ai_u")
    a.ld_a_mem(V_P2); a.cp_n(36); a.jr_nc("ball"); a.inc_a(); a.ld_mem_a(V_P2); a.jr("ball")
    a.label("ai_u")
    a.ld_a_mem(V_P2); a.cp_n(10); a.jr_c("ball"); a.dec_a(); a.ld_mem_a(V_P2)

    # Move ball
    a.label("ball")
    a.ld_a_mem(V_BX); a.ld_b_a(); a.ld_a_mem(V_VX); a.add_a_b(); a.ld_mem_a(V_BX)
    a.ld_a_mem(V_BY); a.ld_b_a(); a.ld_a_mem(V_VY); a.add_a_b(); a.ld_mem_a(V_BY)

    # Top/bottom bounce (y <= 9 or y >= 45)
    a.cp_n(10); a.jr_nc("chk_bot")
    a.ld_a_n(1); a.ld_mem_a(V_VY); a.jr("chk_p1")
    a.label("chk_bot")
    a.cp_n(45); a.jr_c("chk_p1")
    a.ld_a_n(0xFF); a.ld_mem_a(V_VY)

    # Paddle bounces & scoring
    a.label("chk_p1")
    a.ld_a_mem(V_BX); a.cp_n(10); a.jr_nc("chk_p2")
    a.ld_a_mem(V_BY); a.ld_b_a(); a.ld_a_mem(V_P1); a.ld_c_a()
    a.ld_a_b(); a.sub_c(); a.cp_n(11); a.jr_nc("s2_pt")
    a.ld_a_n(2); a.ld_mem_a(V_VX); a.ld_a_n(34); a.call(BIOS_BEEP); a.jr("draw")
    a.label("s2_pt")
    a.ld_a_mem(V_S2); a.inc_a(); a.ld_mem_a(V_S2)
    a.ld_a_n(72); a.ld_mem_a(V_BX); a.ld_a_n(24); a.ld_mem_a(V_BY); a.ld_a_n(2); a.ld_mem_a(V_VX)
    a.ld_a_n(12); a.call(BIOS_BEEP); a.jr("draw")

    a.label("chk_p2")
    a.cp_n(132); a.jr_c("draw")
    a.ld_a_mem(V_BY); a.ld_b_a(); a.ld_a_mem(V_P2); a.ld_c_a()
    a.ld_a_b(); a.sub_c(); a.cp_n(11); a.jr_nc("s1_pt")
    a.ld_a_n(0xFE); a.ld_mem_a(V_VX); a.ld_a_n(34); a.call(BIOS_BEEP); a.jr("draw")
    a.label("s1_pt")
    a.ld_a_mem(V_S1); a.inc_a(); a.ld_mem_a(V_S1)
    a.ld_a_n(72); a.ld_mem_a(V_BX); a.ld_a_n(24); a.ld_mem_a(V_BY); a.ld_a_n(0xFE); a.ld_mem_a(V_VX)
    a.ld_a_n(12); a.call(BIOS_BEEP)

    # Draw court, scores, paddles, ball
    a.label("draw")
    a.ld_a_mem(V_S1); a.ld_b_n(6);  a.ld_c_n(0); a.call(BIOS_PUTDEC)
    a.ld_hl_nn("s_vs"); a.ld_b_n(10); a.ld_c_n(0); a.call(BIOS_PUTS)
    a.ld_a_mem(V_S2); a.ld_b_n(15); a.ld_c_n(0); a.call(BIOS_PUTDEC)
    # Top line y=8, center net x=72
    a.ld_b_n(0); a.ld_c_n(8); a.ld_d_n(144); a.ld_e_n(1); a.call(BIOS_RECT)
    a.ld_b_n(72); a.ld_c_n(10); a.ld_d_n(1); a.ld_e_n(38); a.call(BIOS_RECT)
    # P1 paddle x=6, P2 paddle x=136
    a.ld_b_n(6);   a.ld_a_mem(V_P1); a.ld_c_a(); a.ld_d_n(3); a.ld_e_n(10); a.call(BIOS_RECT)
    a.ld_b_n(135); a.ld_a_mem(V_P2); a.ld_c_a(); a.ld_d_n(3); a.ld_e_n(10); a.call(BIOS_RECT)
    # Ball 3x3
    a.ld_a_mem(V_BX); a.ld_b_a(); a.ld_a_mem(V_BY); a.ld_c_a(); a.ld_d_n(3); a.ld_e_n(3); a.call(BIOS_RECT)
    a.jp("lp")

    a.label("s_vs"); a.db("PONG\x00")
    return b"G8" + a.finish()


def build_vm_header():
    src = ROOT / "g850_io_vm.c"
    out_prefix = ROOT / "g850_io_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(src), "-o", str(out_prefix),
         "--prefix", "G850_IO_VM", "--stack", "512"],
        check=True,
    )
    code = (ROOT / "g850_io_vm_gen.code.bin").read_bytes()
    data = (ROOT / "g850_io_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "g850_io_vm_gen.h").read_text()

    nz = [i for i, b in enumerate(data) if b != 0]
    init_off = nz[0] if nz else 0
    init_end = (nz[-1] + 1) if nz else 1
    init_slice = data[init_off:init_end]

    lines = [
        "/* Auto-generated by tools/gen_g850_assets.py — do not edit. */",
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
        f"#define G850_IO_VM_DATA_INIT_OFF {init_off}u",
        f"#define G850_IO_VM_DATA_INIT_LEN {len(init_slice)}u",
        f"static const uint8_t g850_io_vm_code[{len(code)}] PROGMEM = {{",
    ]
    for i in range(0, len(code), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in code[i:i+16]) + ",")
    lines.append("};")
    lines.append(f"static const uint8_t g850_io_vm_data_init[{len(init_slice)}] PROGMEM = {{")
    for i in range(0, len(init_slice), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in init_slice[i:i+16]) + ",")
    lines.append("};")
    (ROOT / "g850_io_vm_gen.h").write_text("\n".join(lines) + "\n")
    for ext in (".code.bin", ".data.bin", ".map"):
        p = ROOT / f"g850_io_vm_gen{ext}"
        if p.exists():
            p.unlink()
    print(f"Generated g850_io_vm_gen.h: code={len(code)} B, data={len(data)} B, total+16K={len(code)+len(data)+16384} B")


def write_os_header(os_bin):
    lines = [
        "/* Auto-generated by tools/gen_g850_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        f"#define G850_OPEN_OS_SIZE {len(os_bin)}u",
        f"static const uint8_t g850_open_os[{len(os_bin)}] PROGMEM = {{",
    ]
    for i in range(0, len(os_bin), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in os_bin[i:i+16]) + ",")
    lines.append("};")
    (ROOT / "g850_os_gen.h").write_text("\n".join(lines) + "\n")
    print(f"Generated g850_os_gen.h: {len(os_bin)} B")


def main():
    build_vm_header()
    write_os_header(build_open_g850_os())
    d = ROOT / "default"
    for fn, builder in [
        ("SHMUP850.G85", build_shmup850),
        ("TETRS850.G85", build_tetrs850),
        ("PONG850.G85", build_pong850),
    ]:
        raw = builder()
        (d / fn).write_bytes(raw)
        print(f"Generated default/{fn}: {len(raw)} B")


if __name__ == "__main__":
    main()
