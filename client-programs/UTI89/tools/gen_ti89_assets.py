#!/usr/bin/env python3
"""
Generate UTI89 (TI-89 / TI-89 Titanium / TI-92 Plus Motorola 68000) assets:
  1. ti89_io_vm_gen.h       (compiles ti89_io_vm.c via vmcc.py --stack 512)
  2. ti89_os_gen.h          (Clean-Room Open 68K TI-89 OS: TRAP #0 graphics/OS API,
                             32-bit Calculator, Prime Factor CAS, 2D Grapher, AND
                             Real-Time 3D Wireframe Surface Grapher!)
  3. default/PHNX89.89Z     (Real **TI89** 160x100 4-shade grayscale Phoenix 89!)
  4. default/MARIO89.89Z    (Real **TI89** 160x100 4-shade grayscale Mario 89!)
  5. default/DUEL89.89Z     (Real **TI89** 160x100 4-shade 1P/2P [NET2P] Lightcycle 89!)
"""
import math
import pathlib
import struct
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
VMCC = REPO / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"

# =============================================================================
# 1. Crisp 5x7 Font (ASCII 0x20..0x5F -> 64 chars x 8 bytes)
# =============================================================================
FONT_5X7 = {
    ' ': [0x00,0x00,0x00,0x00,0x00,0x00,0x00],
    '!': [0x20,0x20,0x20,0x20,0x20,0x00,0x20],
    '"': [0x50,0x50,0x00,0x00,0x00,0x00,0x00],
    '#': [0x50,0xF8,0x50,0x50,0xF8,0x50,0x00],
    '$': [0x20,0x78,0xA0,0x70,0x28,0xF0,0x20],
    '%': [0xC8,0xC8,0x10,0x20,0x40,0x98,0x98],
    '&': [0x40,0xA0,0x40,0xA8,0x90,0x68,0x00],
    "'": [0x20,0x20,0x00,0x00,0x00,0x00,0x00],
    '(': [0x10,0x20,0x40,0x40,0x40,0x20,0x10],
    ')': [0x40,0x20,0x10,0x10,0x10,0x20,0x40],
    '*': [0x00,0xA8,0x70,0xF8,0x70,0xA8,0x00],
    '+': [0x00,0x20,0x20,0xF8,0x20,0x20,0x00],
    ',': [0x00,0x00,0x00,0x00,0x20,0x20,0x40],
    '-': [0x00,0x00,0x00,0xF8,0x00,0x00,0x00],
    '.': [0x00,0x00,0x00,0x00,0x00,0x60,0x60],
    '/': [0x08,0x10,0x10,0x20,0x40,0x40,0x80],
    '0': [0x70,0x88,0x98,0xA8,0xC8,0x88,0x70],
    '1': [0x20,0x60,0x20,0x20,0x20,0x20,0x70],
    '2': [0x70,0x88,0x08,0x30,0x40,0x80,0xF8],
    '3': [0x70,0x88,0x08,0x30,0x08,0x88,0x70],
    '4': [0x10,0x30,0x50,0x90,0xF8,0x10,0x10],
    '5': [0xF8,0x80,0xF0,0x08,0x08,0x88,0x70],
    '6': [0x70,0x80,0xF0,0x88,0x88,0x88,0x70],
    '7': [0xF8,0x08,0x10,0x20,0x20,0x20,0x20],
    '8': [0x70,0x88,0x88,0x70,0x88,0x88,0x70],
    '9': [0x70,0x88,0x88,0x78,0x08,0x10,0x60],
    ':': [0x00,0x60,0x60,0x00,0x60,0x60,0x00],
    ';': [0x00,0x60,0x60,0x00,0x60,0x20,0x40],
    '<': [0x10,0x20,0x40,0x80,0x40,0x20,0x10],
    '=': [0x00,0x00,0xF8,0x00,0xF8,0x00,0x00],
    '>': [0x40,0x20,0x10,0x08,0x10,0x20,0x40],
    '?': [0x70,0x88,0x08,0x30,0x20,0x00,0x20],
    '@': [0x70,0x88,0xA8,0xB8,0xA0,0x80,0x78],
    'A': [0x70,0x88,0x88,0xF8,0x88,0x88,0x88],
    'B': [0xF0,0x88,0x88,0xF0,0x88,0x88,0xF0],
    'C': [0x70,0x88,0x80,0x80,0x80,0x88,0x70],
    'D': [0xE0,0x90,0x88,0x88,0x88,0x90,0xE0],
    'E': [0xF8,0x80,0x80,0xF0,0x80,0x80,0xF8],
    'F': [0xF8,0x80,0x80,0xF0,0x80,0x80,0x80],
    'G': [0x70,0x88,0x80,0xB8,0x88,0x88,0x78],
    'H': [0x88,0x88,0x88,0xF8,0x88,0x88,0x88],
    'I': [0x70,0x20,0x20,0x20,0x20,0x20,0x70],
    'J': [0x38,0x10,0x10,0x10,0x90,0x90,0x60],
    'K': [0x88,0x90,0xA0,0xC0,0xA0,0x90,0x88],
    'L': [0x80,0x80,0x80,0x80,0x80,0x80,0xF8],
    'M': [0x88,0xD8,0xA8,0xA8,0x88,0x88,0x88],
    'N': [0x88,0xC8,0xA8,0x98,0x88,0x88,0x88],
    'O': [0x70,0x88,0x88,0x88,0x88,0x88,0x70],
    'P': [0xF0,0x88,0x88,0xF0,0x80,0x80,0x80],
    'Q': [0x70,0x88,0x88,0x88,0xA8,0x90,0x68],
    'R': [0xF0,0x88,0x88,0xF0,0xA0,0x90,0x88],
    'S': [0x78,0x80,0x80,0x70,0x08,0x08,0xF0],
    'T': [0xF8,0x20,0x20,0x20,0x20,0x20,0x20],
    'U': [0x88,0x88,0x88,0x88,0x88,0x88,0x70],
    'V': [0x88,0x88,0x88,0x88,0x88,0x50,0x20],
    'W': [0x88,0x88,0x88,0xA8,0xA8,0xD8,0x88],
    'X': [0x88,0x88,0x50,0x20,0x50,0x88,0x88],
    'Y': [0x88,0x88,0x50,0x20,0x20,0x20,0x20],
    'Z': [0xF8,0x08,0x10,0x20,0x40,0x80,0xF8],
    '[': [0x70,0x40,0x40,0x40,0x40,0x40,0x70],
    '\\':[0x80,0x40,0x40,0x20,0x10,0x10,0x08],
    ']': [0x70,0x10,0x10,0x10,0x10,0x10,0x70],
    '^': [0x20,0x50,0x88,0x00,0x00,0x00,0x00],
    '_': [0x00,0x00,0x00,0x00,0x00,0x00,0xF8],
}

def make_font_table():
    out = bytearray()
    for code in range(0x20, 0x60):
        out.extend(FONT_5X7.get(chr(code), FONT_5X7[' ']))
        out.append(0x00)
    return bytes(out)

# =============================================================================
# 2. Clean Two-Pass Motorola 68000 Assembler (Big-Endian, verified vs coproc_68k)
# =============================================================================
class M68kAsm:
    def __init__(self, org=0x0000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (off, kind, label)

    @property
    def pc(self):
        return self.org + len(self.buf)

    def align2(self):
        if len(self.buf) & 1:
            self.buf.append(0)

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
                self.buf.extend(((v >> 8) & 0xFF, v & 0xFF))

    def dl(self, *vals):
        for v in vals:
            if isinstance(v, str):
                self.fixups.append((len(self.buf), 'u32', v))
                self.buf.extend((0, 0, 0, 0))
            else:
                self.buf.extend(((v >> 24) & 0xFF, (v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF))

    def pad_to(self, addr, fill=0x00):
        n = addr - self.pc
        if n < 0:
            raise ValueError(f"pad_to({addr:#x}) overflow at PC={self.pc:#x}")
        self.buf.extend([fill] * n)

    def _rel16(self, target):
        self.fixups.append((len(self.buf), 'rel16', target))
        self.buf.extend((0, 0))

    # --- Control flow ---
    def nop(self):       self.dw(0x4E71)
    def rts(self):       self.dw(0x4E75)
    def rte(self):       self.dw(0x4E73)
    def trap(self, n):   self.dw(0x4E40 | (n & 0xF))
    def jmp_abs(self, t): self.dw(0x4EF9); self.dl(t)
    def jsr_abs(self, t): self.dw(0x4EB9); self.dl(t)
    def jsr_a(self, an):  self.dw(0x4E90 | (an & 7))
    def jmp_a(self, an):  self.dw(0x4ED0 | (an & 7))

    def _bcc(self, cc, t):
        self.dw(0x6000 | ((cc & 0xF) << 8))
        self._rel16(t)

    def bra(self, t):  self._bcc(0x0, t)
    def bsr(self, t):  self._bcc(0x1, t)
    def bhi(self, t):  self._bcc(0x2, t)
    def bls(self, t):  self._bcc(0x3, t)
    def bcc(self, t):  self._bcc(0x4, t)
    def bcs(self, t):  self._bcc(0x5, t)
    def bne(self, t):  self._bcc(0x6, t)
    def beq(self, t):  self._bcc(0x7, t)
    def bpl(self, t):  self._bcc(0xA, t)
    def bmi(self, t):  self._bcc(0xB, t)
    def bge(self, t):  self._bcc(0xC, t)
    def blt(self, t):  self._bcc(0xD, t)
    def bgt(self, t):  self._bcc(0xE, t)
    def ble(self, t):  self._bcc(0xF, t)
    def dbra(self, dn, t):
        self.dw(0x51C8 | (dn & 7))
        self._rel16(t)

    # --- Moves & Loads ---
    def moveq(self, imm8, dn):
        self.dw(0x7000 | ((dn & 7) << 9) | (imm8 & 0xFF))

    def _move_sz(self, sz):
        return {1: 1, 2: 3, 4: 2}[sz]

    def move_d_d(self, sz, src, dst):
        self.dw((self._move_sz(sz) << 12) | ((dst & 7) << 9) | (src & 7))

    def move_imm_d(self, sz, imm, dn):
        self.dw((self._move_sz(sz) << 12) | ((dn & 7) << 9) | 0x003C)
        if sz == 4: self.dl(imm)
        else:       self.dw(imm)

    def move_abs_d(self, sz, addr, dn):
        self.dw((self._move_sz(sz) << 12) | ((dn & 7) << 9) | 0x0039)
        self.dl(addr)

    def move_d_abs(self, sz, dn, addr):
        self.dw((self._move_sz(sz) << 12) | (1 << 9) | (7 << 6) | (dn & 7))
        self.dl(addr)

    def move_imm_abs(self, sz, imm, addr):
        self.dw((self._move_sz(sz) << 12) | (1 << 9) | (7 << 6) | 0x003C)
        if sz == 4: self.dl(imm)
        else:       self.dw(imm)
        self.dl(addr)

    def move_ind_d(self, sz, an, dn, postinc=False):
        m = 3 if postinc else 2
        self.dw((self._move_sz(sz) << 12) | ((dn & 7) << 9) | (m << 3) | (an & 7))

    def move_d_ind(self, sz, dn, an, postinc=False):
        dm = 3 if postinc else 2
        self.dw((self._move_sz(sz) << 12) | ((an & 7) << 9) | (dm << 6) | (dn & 7))

    def move_imm_ind(self, sz, imm, an, postinc=False):
        dm = 3 if postinc else 2
        self.dw((self._move_sz(sz) << 12) | ((an & 7) << 9) | (dm << 6) | 0x003C)
        if sz == 4: self.dl(imm)
        else:       self.dw(imm)

    def move_disp_d(self, sz, disp, an, dn):
        self.dw((self._move_sz(sz) << 12) | ((dn & 7) << 9) | (5 << 3) | (an & 7))
        self.dw(disp & 0xFFFF)

    def move_d_disp(self, sz, dn, disp, an):
        self.dw((self._move_sz(sz) << 12) | ((an & 7) << 9) | (5 << 6) | (dn & 7))
        self.dw(disp & 0xFFFF)

    def move_ind_ind(self, sz, sa, da, s_inc=False, d_inc=False):
        sm = 3 if s_inc else 2
        dm = 3 if d_inc else 2
        self.dw((self._move_sz(sz) << 12) | ((da & 7) << 9) | (dm << 6) | (sm << 3) | (sa & 7))

    def lea_abs(self, addr, an):
        self.dw(0x41F9 | ((an & 7) << 9))
        self.dl(addr)

    def movea_l_imm(self, imm, an):
        self.dw(0x207C | ((an & 7) << 9))
        self.dl(imm)

    def movea_l_d(self, dn, an):
        self.dw(0x2040 | ((an & 7) << 9) | (dn & 7))

    def move_l_a_d(self, an, dn):
        self.dw(0x2008 | ((dn & 7) << 9) | (an & 7))

    # Stack push/pop via MOVEM.L (bitmask: d0..d7 = bits 0..7, a0..a7 = bits 8..15)
    def push_regs(self, dregs=(), aregs=()):
        # Predecrement -(A7) reverses bit order: bit 15-rn!
        mask = 0
        for r in dregs: mask |= 1 << (15 - r)
        for r in aregs: mask |= 1 << (15 - (8 + r))
        self.dw(0x48E7, mask)

    def pop_regs(self, dregs=(), aregs=()):
        mask = 0
        for r in dregs: mask |= 1 << r
        for r in aregs: mask |= 1 << (8 + r)
        self.dw(0x4CDF, mask)

    # --- ALU ---
    def _sz2(self, sz): return {1: 0, 2: 1, 4: 2}[sz]

    def clr_d(self, sz, dn):   self.dw(0x4200 | (self._sz2(sz) << 6) | (dn & 7))
    def clr_abs(self, sz, a):  self.dw(0x4239 | (self._sz2(sz) << 6)); self.dl(a)
    def neg_d(self, sz, dn):   self.dw(0x4400 | (self._sz2(sz) << 6) | (dn & 7))
    def not_d(self, sz, dn):   self.dw(0x4600 | (self._sz2(sz) << 6) | (dn & 7))
    def tst_d(self, sz, dn):   self.dw(0x4A00 | (self._sz2(sz) << 6) | (dn & 7))
    def tst_abs(self, sz, a):  self.dw(0x4A39 | (self._sz2(sz) << 6)); self.dl(a)
    def ext_w(self, dn):       self.dw(0x4880 | (dn & 7))
    def ext_l(self, dn):       self.dw(0x48C0 | (dn & 7))
    def swap(self, dn):        self.dw(0x4840 | (dn & 7))

    def addq_d(self, sz, q, dn): self.dw(0x5000 | ((q & 7) << 9) | (self._sz2(sz) << 6) | (dn & 7))
    def subq_d(self, sz, q, dn): self.dw(0x5100 | ((q & 7) << 9) | (self._sz2(sz) << 6) | (dn & 7))
    def addq_a(self, q, an):     self.dw(0x5048 | ((q & 7) << 9) | (an & 7))
    def subq_a(self, q, an):     self.dw(0x5148 | ((q & 7) << 9) | (an & 7))

    def add_d_d(self, sz, s, d):  self.dw(0xD000 | ((d & 7) << 9) | (self._sz2(sz) << 6) | (s & 7))
    def sub_d_d(self, sz, s, d):  self.dw(0x9000 | ((d & 7) << 9) | (self._sz2(sz) << 6) | (s & 7))
    def adda_l_d(self, dn, an):   self.dw(0xD1C0 | ((an & 7) << 9) | (dn & 7))
    def adda_l_imm(self, imm, an): self.dw(0xD1FC | ((an & 7) << 9)); self.dl(imm)
    def and_d_d(self, sz, s, d):  self.dw(0xC000 | ((d & 7) << 9) | (self._sz2(sz) << 6) | (s & 7))
    def or_d_d(self, sz, s, d):   self.dw(0x8000 | ((d & 7) << 9) | (self._sz2(sz) << 6) | (s & 7))
    def or_d_ind(self, sz, dn, an):  self.dw(0x8110 | ((dn & 7) << 9) | (self._sz2(sz) << 6) | (an & 7))
    def and_d_ind(self, sz, dn, an): self.dw(0xC110 | ((dn & 7) << 9) | (self._sz2(sz) << 6) | (an & 7))
    def eor_d_d(self, sz, s, d):  self.dw(0xB100 | ((s & 7) << 9) | (self._sz2(sz) << 6) | (d & 7))
    def cmp_d_d(self, sz, s, d):  self.dw(0xB000 | ((d & 7) << 9) | (self._sz2(sz) << 6) | (s & 7))

    def addi_d(self, sz, imm, dn):
        self.dw(0x0600 | (self._sz2(sz) << 6) | (dn & 7))
        if sz == 4: self.dl(imm)
        else:       self.dw(imm)

    def subi_d(self, sz, imm, dn):
        self.dw(0x0400 | (self._sz2(sz) << 6) | (dn & 7))
        if sz == 4: self.dl(imm)
        else:       self.dw(imm)

    def andi_d(self, sz, imm, dn):
        self.dw(0x0200 | (self._sz2(sz) << 6) | (dn & 7))
        if sz == 4: self.dl(imm)
        else:       self.dw(imm)

    def ori_d(self, sz, imm, dn):
        self.dw(0x0000 | (self._sz2(sz) << 6) | (dn & 7))
        if sz == 4: self.dl(imm)
        else:       self.dw(imm)

    def cmpi_d(self, sz, imm, dn):
        self.dw(0x0C00 | (self._sz2(sz) << 6) | (dn & 7))
        if sz == 4: self.dl(imm)
        else:       self.dw(imm)

    def mulu_d(self, src, dst):    self.dw(0xC0C0 | ((dst & 7) << 9) | (src & 7))
    def muls_d(self, src, dst):    self.dw(0xC1C0 | ((dst & 7) << 9) | (src & 7))
    def mulu_imm(self, imm, dst):  self.dw(0xC0FC | ((dst & 7) << 9)); self.dw(imm & 0xFFFF)
    def muls_imm(self, imm, dst):  self.dw(0xC1FC | ((dst & 7) << 9)); self.dw(imm & 0xFFFF)
    def divu_d(self, src, dst):    self.dw(0x80C0 | ((dst & 7) << 9) | (src & 7))
    def divs_d(self, src, dst):    self.dw(0x81C0 | ((dst & 7) << 9) | (src & 7))
    def divu_imm(self, imm, dst):  self.dw(0x80FC | ((dst & 7) << 9)); self.dw(imm & 0xFFFF)
    def divs_imm(self, imm, dst):  self.dw(0x81FC | ((dst & 7) << 9)); self.dw(imm & 0xFFFF)

    def lsl_imm(self, sz, cnt, dn): self.dw(0xE108 | ((cnt & 7) << 9) | (self._sz2(sz) << 6) | (dn & 7))
    def lsr_imm(self, sz, cnt, dn): self.dw(0xE008 | ((cnt & 7) << 9) | (self._sz2(sz) << 6) | (dn & 7))
    def asr_imm(self, sz, cnt, dn): self.dw(0xE000 | ((cnt & 7) << 9) | (self._sz2(sz) << 6) | (dn & 7))
    def lsl_d(self, sz, cr, dn):    self.dw(0xE128 | ((cr & 7) << 9) | (self._sz2(sz) << 6) | (dn & 7))
    def lsr_d(self, sz, cr, dn):    self.dw(0xE028 | ((cr & 7) << 9) | (self._sz2(sz) << 6) | (dn & 7))

    def btst_imm_d(self, b, dn):   self.dw(0x0800 | (dn & 7), b & 31)
    def bset_d_ind(self, dn, an):  self.dw(0x01D0 | ((dn & 7) << 9) | (an & 7))
    def bclr_d_ind(self, dn, an):  self.dw(0x0190 | ((dn & 7) << 9) | (an & 7))
    def btst_d_ind(self, dn, an):  self.dw(0x0110 | ((dn & 7) << 9) | (an & 7))

    def build(self, size=None, fill=0x00):
        out = bytearray(self.buf)
        for off, kind, lbl in self.fixups:
            if lbl not in self.labels:
                raise KeyError(f"Undefined 68K label: {lbl}")
            val = self.labels[lbl]
            if kind == 'u16':
                out[off]     = (val >> 8) & 0xFF
                out[off + 1] = val & 0xFF
            elif kind == 'u32':
                out[off]     = (val >> 24) & 0xFF
                out[off + 1] = (val >> 16) & 0xFF
                out[off + 2] = (val >> 8) & 0xFF
                out[off + 3] = val & 0xFF
            elif kind == 'rel16':
                delta = val - (self.org + off)
                if delta < -32768 or delta > 32767:
                    raise ValueError(f"Branch out of range to {lbl}: {delta}")
                out[off]     = (delta >> 8) & 0xFF
                out[off + 1] = delta & 0xFF
        if size is not None:
            if len(out) > size:
                raise ValueError(f"68K binary {len(out)} B exceeds {size} B")
            out.extend([fill] * (size - len(out)))
        return bytes(out)

# =============================================================================
# 3. Official TI-89 .89Z File Packer (**TI89** container format with checksum!)
# =============================================================================
def pack_89z(prog_name, m68k_code, comment="UTI-89 Open 68000 Game"):
    """Wrap big-endian 68K code (origin $7000) in an authentic TI-89 .89Z file."""
    # TI-89 ASM payload: [u16_be size] + m68k_code + 0x00 0xF3 (ASM tag)
    # Prepend our 4-byte 68K launch marker right at start of raw code? No, loader writes marker at $6FFC
    # and loads raw m68k_code cleanly to $7000!
    raw_body = struct.pack(">H", len(m68k_code) + 2) + m68k_code + bytes([0x00, 0xF3])
    # Official **TI89** 86-byte file header:
    #   0..7:   "**TI89**"
    #   8..9:   0x01 0x00
    #   10..17: folder "main\0\0\0\0"
    #   18..57: comment (40 bytes)
    #   58..59: var count = 1 (u16le)
    #   60..63: var offset = 86 (u32le) -> wait standard is 52+20+14 = 86
    #   64..71: var name (8 bytes)
    #   72:     var type = 0x21 (ASM program!)
    #   73..75: attr/flags = 0
    #   76..79: total file size (u32le)
    #   80..85: 0xA5 0x5A 0x00 0x00 0x00 0x00 (data section marker + length prefix)
    folder = b"main".ljust(8, b"\x00")
    cmt40 = comment[:40].encode("ascii").ljust(40, b"\x00")
    name8 = prog_name.upper()[:8].encode("ascii").ljust(8, b"\x00")
    total_sz = 86 + len(raw_body) + 2
    hdr = (
        b"**TI89**" + bytes([0x01, 0x00]) + folder + cmt40
        + struct.pack("<HI", 1, 86) + name8 + bytes([0x21, 0x00, 0x00, 0x00])
        + struct.pack("<I", total_sz)
        + bytes([0xA5, 0x5A, 0x00, 0x00, 0x00, 0x00])
    )
    assert len(hdr) == 86
    chk = sum(raw_body) & 0xFFFF
    return hdr + raw_body + struct.pack("<H", chk)

# =============================================================================
# Memory Map Constants (Strict 30 KiB ESP8266 Arena Compatible!)
# =============================================================================
PLANE0      = 0x4C00  # Dark / Primary 160x100 LCD plane (2000 B)
PLANE1      = 0x5400  # Light Grayscale 160x100 LCD plane (2000 B)
IO_FRAME    = 0xFE00  # R: 60Hz host_frame, W: present LCD!
IO_STAT     = 0xFE01
IO_LINK     = 0xFE02  # W: 10 MHz 1-bit link speaker
IO_BEEP     = 0xFE03  # W: non-blocking APU square tone (1..255)
IO_KEY_MASK = 0xFE04  # W: active-low 7x8 keypad row select
IO_KEY_READ = 0xFE05  # R: active-low keypad col read
IO_P2_PAD   = 0xFE06  # R: [NET2P] P2 pad
IO_MODEL    = 0xFE07  # R: 0=TI-89, 1=TI-89T, 2=TI-92+
IO_LCD_CTL  = 0xFE08  # W: bit0=ON, bit1=4-shade grayscale
IO_RNG      = 0xFE0A  # R: fast LFSR RNG byte
IO_P1_PAD   = 0xFE0C  # R: live P1 game pad (active-low D,L,R,U,A,B,X,Y)

# OS RAM scratch ($6000-$67FF) & User .89Z program area ($7000-$9BFF)
OS_RAM      = 0x6000
OS_LAST_FRM = 0x6000  # byte
OS_MODEL    = 0x6001  # byte
OS_MODE     = 0x6002  # 0=HOME, 1=2D GRAPH, 2=3D GRAPH, 3=CAS FACTOR
OS_PREV_KEY = 0x6003  # byte
OS_GRAPH_F  = 0x6004  # 0..3
OS_TRACE_X  = 0x6005  # 0..159
OS_ROT_ANG  = 0x6006  # 0..7 3D rotation angle
OS_OP       = 0x6007  # 0=none, 1=+, 2=-, 3=*, 4=/
OS_HAS_IN   = 0x6008  # byte
OS_ACC      = 0x6010  # long (32-bit signed!)
OS_OP1      = 0x6014  # long
OS_ANS      = 0x6018  # long
OS_HIST1    = 0x601C  # long (previous answer history)
OS_NUM_BUF  = 0x6040  # 16 B ASCII scratch for decimal formatting

PROG_MAGIC  = 0x6FFC  # u32 = 0x4E718968 when a .89Z program is loaded!
USER_MEM_89 = 0x7000
STACK_TOP   = 0x9FE0

# TRAP #0 Syscall IDs (D7 = syscall id)
SYS_CLRSCR  = 0  # Clear both 160x100 planes
SYS_PRESENT = 1  # Write IO_FRAME -> present dirty grayscale strips!
SYS_SETPX   = 2  # D0=x, D1=y, D2=col(0..3)
SYS_LINE    = 3  # D0=x0, D1=y0, D2=x1, D3=y1, D4=col(0..3)
SYS_DRAWSTR = 4  # A0=str, D0=x, D1=y, D2=col(0..3)
SYS_DISPNUM = 5  # D0=signed32, D1=x, D2=y, D3=col(0..3)
SYS_FILLRCT = 6  # D0=x, D1=y, D2=w, D3=h, D4=col(0..3)
SYS_SPRITE  = 7  # A0=plane0(8px wide), A1=plane1(or 0), D0=x, D1=y, D2=h
SYS_GETKEY  = 8  # -> D0 = TI-89 scan code (1..56) or 0
SYS_WAITVS  = 9  # Present & wait for next 60 Hz host_frame!
SYS_BEEP    = 10 # D0 = pitch (1..255)

# =============================================================================
# 4. Clean-Room 8 KiB Open 68000 TI-89 OS (Home + CAS Factor + 2D + 3D Graph!)
# =============================================================================
def build_open_ti89_os():
    a = M68kAsm(0x0000)

    # 68000 Vector Table ($0000..$00FF)
    a.dl(STACK_TOP)       # $0000: Initial SSP
    a.dl("boot")          # $0004: Initial PC
    a.pad_to(0x0080)
    a.dl("trap0_handler") # $0080: TRAP #0 (vector 32)
    a.pad_to(0x0100)

    # --- Boot ---
    a.label("boot")
    a.move_abs_d(1, IO_MODEL, 0)
    a.move_d_abs(1, 0, OS_MODEL)
    a.move_imm_abs(1, 0x03, IO_LCD_CTL)  # LCD ON + 4-shade grayscale ON!
    a.move_abs_d(1, IO_FRAME, 0)
    a.move_d_abs(1, 0, OS_LAST_FRM)
    a.bsr("os_clrscr")

    # Check if a .89Z 68000 game was loaded at $7000 (magic 0x4E718968 @ $6FFC)
    a.move_abs_d(4, PROG_MAGIC, 0)
    a.cmpi_d(4, 0x4E718968, 0)
    a.bne("calc_init")
    a.jsr_abs(USER_MEM_89)

    # --- Interactive TI-89 / Titanium / TI-92+ Home + CAS + 2D + 3D OS ---
    a.label("calc_init")
    a.clr_abs(1, OS_MODE)
    a.clr_abs(1, OS_PREV_KEY)
    a.clr_abs(1, OS_GRAPH_F)
    a.clr_abs(1, OS_ROT_ANG)
    a.clr_abs(1, OS_OP)
    a.clr_abs(1, OS_HAS_IN)
    a.move_imm_abs(1, 80, OS_TRACE_X)
    a.clr_abs(4, OS_ACC)
    a.clr_abs(4, OS_OP1)
    a.move_imm_abs(4, 360, OS_ANS)  # Default 360 so pressing F4:CAS immediately shows 2*2*2*3*3*5!
    a.clr_abs(4, OS_HIST1)
    a.bsr("os_redraw")

    a.label("main_loop")
    a.bsr("os_wait_vsync")
    a.bsr("os_getkey")
    # Edge detect against OS_PREV_KEY
    a.move_abs_d(1, OS_PREV_KEY, 1)
    a.cmp_d_d(1, 1, 0)
    a.beq("main_loop")
    a.move_d_abs(1, 0, OS_PREV_KEY)
    a.tst_d(1, 0)
    a.beq("main_loop")

    # Crisp key click beep!
    a.push_regs((0,))
    a.moveq(28, 0)
    a.move_d_abs(1, 0, IO_BEEP)
    a.pop_regs((0,))

    # Soft-keys F1..F5 (Group 6 bits 4..0 -> scan codes 0x35, 0x34, 0x33, 0x32, 0x31)
    a.cmpi_d(1, 0x35, 0); a.bne("nk_f1")  # F1: HOME
    a.clr_abs(1, OS_MODE); a.bsr("os_redraw"); a.bra("main_loop")
    a.label("nk_f1")
    a.cmpi_d(1, 0x34, 0); a.bne("nk_f2")  # F2: 2D GRAPH
    a.move_imm_abs(1, 1, OS_MODE); a.bsr("os_redraw"); a.bra("main_loop")
    a.label("nk_f2")
    a.cmpi_d(1, 0x33, 0); a.bne("nk_f3")  # F3: 3D GRAPH!
    a.move_imm_abs(1, 2, OS_MODE); a.bsr("os_redraw"); a.bra("main_loop")
    a.label("nk_f3")
    a.cmpi_d(1, 0x32, 0); a.bne("nk_f4")  # F4: CAS FACTOR!
    a.move_imm_abs(1, 3, OS_MODE); a.bsr("os_redraw"); a.bra("main_loop")
    a.label("nk_f4")
    a.cmpi_d(1, 0x31, 0); a.bne("nk_f5")  # F5: CLEAR ALL
    a.clr_abs(4, OS_ACC); a.clr_abs(4, OS_OP1); a.clr_abs(1, OS_OP); a.clr_abs(1, OS_HAS_IN)
    a.clr_abs(1, OS_MODE); a.bsr("os_redraw"); a.bra("main_loop")
    a.label("nk_f5")

    # Mode-specific navigation (2D & 3D graph controls)
    a.move_abs_d(1, OS_MODE, 2)
    a.cmpi_d(1, 1, 2); a.beq("key_2d")
    a.cmpi_d(1, 2, 2); a.beq("key_3d")

    # HOME / CAS calculator keys:
    a.cmpi_d(1, 0x0F, 0); a.bne("nk_clr")  # CLEAR
    a.clr_abs(4, OS_ACC); a.clr_abs(4, OS_OP1); a.clr_abs(1, OS_OP); a.clr_abs(1, OS_HAS_IN)
    a.bsr("os_redraw"); a.bra("main_loop")
    a.label("nk_clr")

    a.cmpi_d(1, 0x38, 0); a.bne("nk_del")  # DEL / Backspace -> ACC /= 10
    a.move_abs_d(4, OS_ACC, 1)
    a.divs_imm(10, 1); a.ext_l(1)
    a.move_d_abs(4, 1, OS_ACC)
    a.bsr("os_redraw"); a.bra("main_loop")
    a.label("nk_del")

    a.cmpi_d(1, 0x11, 0); a.bne("nk_neg")  # (-) negate
    a.move_abs_d(4, OS_ACC, 1); a.neg_d(4, 1); a.move_d_abs(4, 1, OS_ACC)
    a.bsr("os_redraw"); a.bra("main_loop")
    a.label("nk_neg")

    a.cmpi_d(1, 0x2D, 0); a.bne("nk_sq")   # X^2
    a.move_abs_d(4, OS_ACC, 1)
    a.tst_abs(1, OS_HAS_IN); a.bne("sq_go")
    a.move_abs_d(4, OS_ANS, 1)
    a.label("sq_go")
    a.muls_d(1, 1)
    a.move_abs_d(4, OS_ANS, 2); a.move_d_abs(4, 2, OS_HIST1)
    a.move_d_abs(4, 1, OS_ANS)
    a.clr_abs(4, OS_ACC); a.clr_abs(1, OS_OP); a.clr_abs(1, OS_HAS_IN)
    a.bsr("os_redraw"); a.bra("main_loop")
    a.label("nk_sq")

    # Operators: + (0x0A), - (0x0B), * (0x0C), / (0x0D)
    for code, opid in [(0x0A, 1), (0x0B, 2), (0x0C, 3), (0x0D, 4)]:
        a.cmpi_d(1, code, 0); a.bne(f"nk_op{opid}")
        a.moveq(opid, 1); a.bra("set_op")
        a.label(f"nk_op{opid}")

    a.cmpi_d(1, 0x09, 0); a.beq("do_enter")  # ENTER

    # Digit table lookup (0..9)
    a.lea_abs("digit_tbl", 0)
    a.moveq(0, 1)
    a.label("dig_lp")
    a.move_ind_d(1, 0, 2, postinc=True)
    a.cmp_d_d(1, 2, 0); a.beq("dig_hit")
    a.addq_d(1, 1, 1)
    a.cmpi_d(1, 10, 1); a.bne("dig_lp")
    a.bra("main_loop")

    a.label("dig_hit")
    # OS_ACC = OS_ACC * 10 + D1 (capped at 999999)
    a.move_abs_d(4, OS_ACC, 2)
    a.cmpi_d(4, 99999, 2); a.bgt("main_loop")
    a.move_d_d(4, 2, 3)
    a.lsl_imm(4, 3, 2)      # *8
    a.add_d_d(4, 3, 2)      # *9
    a.add_d_d(4, 3, 2)      # *10
    a.andi_d(4, 0xFF, 1)
    a.add_d_d(4, 1, 2)
    a.move_d_abs(4, 2, OS_ACC)
    a.move_imm_abs(1, 1, OS_HAS_IN)
    a.bsr("os_redraw")
    a.bra("main_loop")

    a.label("set_op")
    a.move_d_abs(1, 1, OS_OP)
    a.tst_abs(1, OS_HAS_IN); a.bne("op_use_acc")
    a.move_abs_d(4, OS_ANS, 2); a.bra("op_st")
    a.label("op_use_acc")
    a.move_abs_d(4, OS_ACC, 2)
    a.label("op_st")
    a.move_d_abs(4, 2, OS_OP1)
    a.clr_abs(4, OS_ACC); a.clr_abs(1, OS_HAS_IN)
    a.bsr("os_redraw"); a.bra("main_loop")

    a.label("do_enter")
    a.move_abs_d(1, OS_OP, 3)
    a.tst_d(1, 3); a.bne("eval_bin")
    a.move_abs_d(4, OS_ACC, 1); a.bra("eval_done")
    a.label("eval_bin")
    a.move_abs_d(4, OS_OP1, 1)
    a.move_abs_d(4, OS_ACC, 2)
    a.cmpi_d(1, 1, 3); a.bne("ev_n1"); a.add_d_d(4, 2, 1); a.bra("eval_done")
    a.label("ev_n1")
    a.cmpi_d(1, 2, 3); a.bne("ev_n2"); a.sub_d_d(4, 2, 1); a.bra("eval_done")
    a.label("ev_n2")
    a.cmpi_d(1, 3, 3); a.bne("ev_n3"); a.muls_d(2, 1); a.bra("eval_done")
    a.label("ev_n3")
    a.tst_d(2, 2); a.beq("ev_z"); a.divs_d(2, 1); a.ext_l(1); a.bra("eval_done")
    a.label("ev_z"); a.moveq(0, 1)
    a.label("eval_done")
    a.move_abs_d(4, OS_ANS, 2); a.move_d_abs(4, 2, OS_HIST1)
    a.move_d_abs(4, 1, OS_ANS)
    a.clr_abs(4, OS_ACC); a.clr_abs(1, OS_OP); a.clr_abs(1, OS_HAS_IN)
    a.bsr("os_redraw"); a.bra("main_loop")

    # 2D Grapher keys: UP/DOWN switch curve, LEFT/RIGHT trace
    a.label("key_2d")
    a.cmpi_d(1, 0x04, 0); a.bne("k2_dn")
    a.move_abs_d(1, OS_GRAPH_F, 1); a.addq_d(1, 1, 1); a.andi_d(1, 3, 1); a.move_d_abs(1, 1, OS_GRAPH_F)
    a.bsr("os_redraw"); a.bra("main_loop")
    a.label("k2_dn")
    a.cmpi_d(1, 0x01, 0); a.bne("k2_lt")
    a.move_abs_d(1, OS_GRAPH_F, 1); a.subq_d(1, 1, 1); a.andi_d(1, 3, 1); a.move_d_abs(1, 1, OS_GRAPH_F)
    a.bsr("os_redraw"); a.bra("main_loop")
    a.label("k2_lt")
    a.cmpi_d(1, 0x02, 0); a.bne("k2_rt")
    a.move_abs_d(1, OS_TRACE_X, 1); a.cmpi_d(1, 6, 1); a.bcs("main_loop")
    a.subq_d(1, 6, 1); a.move_d_abs(1, 1, OS_TRACE_X)
    a.bsr("os_redraw"); a.bra("main_loop")
    a.label("k2_rt")
    a.cmpi_d(1, 0x03, 0); a.bne("main_loop")
    a.move_abs_d(1, OS_TRACE_X, 1); a.cmpi_d(1, 152, 1); a.bcc("main_loop")
    a.addq_d(1, 6, 1); a.move_d_abs(1, 1, OS_TRACE_X)
    a.bsr("os_redraw"); a.bra("main_loop")

    # 3D Wireframe Surface Grapher keys: LEFT/RIGHT rotate surface, UP/DOWN switch surface!
    a.label("key_3d")
    a.cmpi_d(1, 0x02, 0); a.bne("k3_rt")
    a.move_abs_d(1, OS_ROT_ANG, 1); a.subq_d(1, 1, 1); a.andi_d(1, 7, 1); a.move_d_abs(1, 1, OS_ROT_ANG)
    a.bsr("os_redraw"); a.bra("main_loop")
    a.label("k3_rt")
    a.cmpi_d(1, 0x03, 0); a.bne("k3_sw")
    a.move_abs_d(1, OS_ROT_ANG, 1); a.addq_d(1, 1, 1); a.andi_d(1, 7, 1); a.move_d_abs(1, 1, OS_ROT_ANG)
    a.bsr("os_redraw"); a.bra("main_loop")
    a.label("k3_sw")
    a.cmpi_d(1, 0x04, 0); a.beq("k3_tog")
    a.cmpi_d(1, 0x01, 0); a.bne("main_loop")
    a.label("k3_tog")
    a.move_abs_d(1, OS_GRAPH_F, 1); a.addq_d(1, 1, 1); a.andi_d(1, 1, 1); a.move_d_abs(1, 1, OS_GRAPH_F)
    a.bsr("os_redraw"); a.bra("main_loop")

    # -------------------------------------------------------------------------
    # Screen Redraw (Authentic TI-89 F1..F5 Menu Bar + Status Bar + 4 Modes!)
    # -------------------------------------------------------------------------
    a.label("os_redraw")
    a.bsr("os_clrscr")

    # Top TI-89 Menu Bar (y=0..9, shaded gray bar + F1..F5 labels!)
    a.moveq(0, 0); a.moveq(0, 1); a.move_imm_d(2, 160, 2); a.moveq(10, 3); a.moveq(1, 4)
    a.bsr("os_fillrect")
    a.moveq(0, 0); a.moveq(10, 1); a.move_imm_d(2, 159, 2); a.moveq(10, 3); a.moveq(3, 4)
    a.bsr("os_line")
    a.lea_abs("str_fbar", 0); a.moveq(2, 0); a.moveq(2, 1); a.moveq(3, 2); a.bsr("os_drawstr")

    # Bottom TI-89 Status Bar (y=90..99)
    a.moveq(0, 0); a.moveq(90, 1); a.move_imm_d(2, 159, 2); a.moveq(90, 3); a.moveq(3, 4)
    a.bsr("os_line")
    a.moveq(0, 0); a.moveq(91, 1); a.move_imm_d(2, 160, 2); a.moveq(9, 3); a.moveq(1, 4)
    a.bsr("os_fillrect")
    # Model name in status bar
    a.lea_abs("str_models", 0)
    a.move_abs_d(1, OS_MODEL, 0); a.andi_d(4, 3, 0); a.lsl_imm(4, 4, 0); a.adda_l_d(0, 0)
    a.moveq(2, 0); a.moveq(92, 1); a.moveq(3, 2); a.bsr("os_drawstr")
    a.lea_abs("str_stat_r", 0); a.moveq(92, 0); a.moveq(92, 1); a.moveq(2, 2); a.bsr("os_drawstr")

    a.move_abs_d(1, OS_MODE, 0)
    a.cmpi_d(1, 1, 0); a.beq("draw_2d")
    a.cmpi_d(1, 2, 0); a.beq("draw_3d")
    a.cmpi_d(1, 3, 0); a.beq("draw_cas")

    # --- Mode 0: HOME 32-Bit Scientific Calculator ---
    # History line 1 (y=16, dark gray)
    a.lea_abs("str_prev", 0); a.moveq(4, 0); a.moveq(16, 1); a.moveq(2, 2); a.bsr("os_drawstr")
    a.move_abs_d(4, OS_HIST1, 0); a.moveq(44, 1); a.moveq(16, 2); a.moveq(2, 3); a.bsr("os_dispnum")

    # Current ANS line (y=32, crisp black ink!)
    a.lea_abs("str_ans", 0); a.moveq(4, 0); a.moveq(32, 1); a.moveq(3, 2); a.bsr("os_drawstr")
    a.move_abs_d(4, OS_ANS, 0); a.moveq(44, 1); a.moveq(32, 2); a.moveq(3, 3); a.bsr("os_dispnum")

    # Divider above entry line (y=56)
    a.moveq(0, 0); a.moveq(56, 1); a.move_imm_d(2, 159, 2); a.moveq(56, 3); a.moveq(2, 4)
    a.bsr("os_line")

    # Entry line (y=62): OP1 [op] ACC_
    a.moveq(4, 5)  # D5 = current X
    a.move_abs_d(1, OS_OP, 4)
    a.tst_d(1, 4); a.beq("hm_no_op")
    a.move_abs_d(4, OS_OP1, 0); a.move_d_d(2, 5, 1); a.moveq(62, 2); a.moveq(3, 3)
    a.bsr("os_dispnum")
    # Return X in D1 from os_dispnum -> draw op char!
    a.lea_abs("op_str_tbl", 0)
    a.andi_d(4, 7, 4); a.lsl_imm(4, 1, 4); a.adda_l_d(4, 0)
    a.move_d_d(2, 1, 0); a.moveq(62, 1); a.moveq(3, 2); a.bsr("os_drawstr")
    a.move_d_d(2, 0, 5); a.addq_d(2, 6, 5)
    a.label("hm_no_op")
    a.move_abs_d(4, OS_ACC, 0); a.move_d_d(2, 5, 1); a.moveq(62, 2); a.moveq(3, 3)
    a.bsr("os_dispnum")
    a.lea_abs("str_cur", 0); a.move_d_d(2, 1, 0); a.moveq(62, 1); a.moveq(3, 2); a.bsr("os_drawstr")

    a.lea_abs("str_hint", 0); a.moveq(4, 0); a.moveq(78, 1); a.moveq(2, 2); a.bsr("os_drawstr")
    a.bra("os_present")

    # --- Mode 1: 160x100 2D Function Grapher ---
    a.label("draw_2d")
    # Axes in light/mid gray (x=80, y=52)
    a.moveq(0, 0); a.moveq(52, 1); a.move_imm_d(2, 159, 2); a.moveq(52, 3); a.moveq(2, 4); a.bsr("os_line")
    a.moveq(80, 0); a.moveq(12, 1); a.moveq(80, 2); a.moveq(88, 3); a.moveq(2, 4); a.bsr("os_line")
    # Plot curve_2d_tbl[OS_GRAPH_F * 160 + x] connected by crisp lines!
    a.lea_abs("curve_2d_tbl", 0)
    a.move_abs_d(1, OS_GRAPH_F, 0); a.andi_d(4, 3, 0); a.mulu_imm(160, 0); a.adda_l_d(0, 0)
    a.movea_l_d(0, 2)  # A2 = curve base
    a.moveq(0, 5)      # D5 = x (0..158)
    a.label("p2d_lp")
    a.move_d_d(2, 5, 0)
    a.move_ind_d(1, 0, 1, postinc=True); a.andi_d(2, 0xFF, 1)
    a.move_d_d(2, 5, 2); a.addq_d(2, 1, 2)
    a.move_ind_d(1, 0, 3); a.andi_d(2, 0xFF, 3)
    a.moveq(3, 4)
    a.push_regs((5,), (0,))
    a.bsr("os_line")
    a.pop_regs((5,), (0,))
    a.addq_d(2, 5, 5) if False else a.addq_d(2, 1, 5)
    a.cmpi_d(2, 159, 5); a.blt("p2d_lp")

    # Trace crosshair at OS_TRACE_X
    a.lea_abs("curve_2d_tbl", 0)
    a.move_abs_d(1, OS_GRAPH_F, 0); a.andi_d(4, 3, 0); a.mulu_imm(160, 0); a.adda_l_d(0, 0)
    a.move_abs_d(1, OS_TRACE_X, 5); a.andi_d(4, 0xFF, 5); a.adda_l_d(5, 0)
    a.move_ind_d(1, 0, 6); a.andi_d(2, 0xFF, 6)  # D5=tx, D6=ty
    a.move_d_d(2, 5, 0); a.subq_d(2, 3, 0); a.move_d_d(2, 6, 1)
    a.move_d_d(2, 5, 2); a.addq_d(2, 3, 2); a.move_d_d(2, 6, 3); a.moveq(3, 4); a.bsr("os_line")
    a.move_d_d(2, 5, 0); a.move_d_d(2, 6, 1); a.subq_d(2, 3, 1)
    a.move_d_d(2, 5, 2); a.move_d_d(2, 6, 3); a.addq_d(2, 3, 3); a.moveq(3, 4); a.bsr("os_line")

    # Curve equation label
    a.lea_abs("str_2d_names", 0)
    a.move_abs_d(1, OS_GRAPH_F, 0); a.andi_d(4, 3, 0); a.lsl_imm(4, 4, 0); a.adda_l_d(0, 0)
    a.moveq(2, 0); a.moveq(13, 1); a.moveq(3, 2); a.bsr("os_drawstr")
    a.bra("os_present")

    # --- Mode 2: REAL-TIME 3D WIREFRAME SURFACE GRAPHER (160x100 4-Shade!) ---
    # 7x7 projected vertex mesh (8 rotation angles x 2 surfaces = compact precomputed 3D meshes!)
    a.label("draw_3d")
    a.lea_abs("mesh3d_tbl", 0)
    # Index = (OS_GRAPH_F & 1) * 8 + (OS_ROT_ANG & 7); each mesh = 49 vertices * 2 bytes = 98 bytes!
    a.move_abs_d(1, OS_GRAPH_F, 0); a.andi_d(4, 1, 0); a.lsl_imm(4, 3, 0)
    a.move_abs_d(1, OS_ROT_ANG, 1); a.andi_d(4, 7, 1); a.or_d_d(4, 1, 0)
    a.mulu_imm(98, 0)
    a.adda_l_d(0, 0)  # A0 = projected 7x7 (x,y) byte pairs!
    a.movea_l_d(0, 2) # A2 = mesh base (saved!)

    # Draw 7 rows x 6 horizontal segments + 6 cols x 7 vertical segments with depth shading!
    a.moveq(0, 5)  # row r = 0..6
    a.label("m3_rlp")
    a.moveq(0, 6)  # col c = 0..6
    a.label("m3_clp")
    # Compute vertex ptr A1 = A2 + (r*7 + c)*2
    a.move_d_d(2, 5, 7); a.mulu_imm(7, 7); a.add_d_d(2, 6, 7); a.lsl_imm(4, 1, 7)
    a.move_l_a_d(2, 4); a.add_d_d(4, 7, 4); a.movea_l_d(4, 1)  # A1 = &v[r][c]
    # Depth color: back rows (r<3) = dark gray (2), front rows (r>=3) = crisp black (3)!
    a.moveq(2, 4)
    a.cmpi_d(2, 3, 5); a.blt("m3_col_ok"); a.moveq(3, 4)
    a.label("m3_col_ok")

    # Segment to right neighbor (c < 6): v[r][c] -> v[r][c+1]
    a.cmpi_d(2, 6, 6); a.bge("m3_no_r")
    a.push_regs((4,5,6), (1,2))
    a.move_disp_d(1, 0, 1, 0); a.andi_d(2, 0xFF, 0)
    a.move_disp_d(1, 1, 1, 1); a.andi_d(2, 0xFF, 1)
    a.move_disp_d(1, 2, 1, 2); a.andi_d(2, 0xFF, 2)
    a.move_disp_d(1, 3, 1, 3); a.andi_d(2, 0xFF, 3)
    a.bsr("os_line")
    a.pop_regs((4,5,6), (1,2))
    a.label("m3_no_r")

    # Segment to down neighbor (r < 6): v[r][c] -> v[r+1][c] (+14 bytes!)
    a.cmpi_d(2, 6, 5); a.bge("m3_no_d")
    a.push_regs((4,5,6), (1,2))
    a.move_disp_d(1, 0, 1, 0); a.andi_d(2, 0xFF, 0)
    a.move_disp_d(1, 1, 1, 1); a.andi_d(2, 0xFF, 1)
    a.move_disp_d(1, 14, 1, 2); a.andi_d(2, 0xFF, 2)
    a.move_disp_d(1, 15, 1, 3); a.andi_d(2, 0xFF, 3)
    a.bsr("os_line")
    a.pop_regs((4,5,6), (1,2))
    a.label("m3_no_d")

    a.addq_d(2, 1, 6); a.cmpi_d(2, 7, 6); a.blt("m3_clp")
    a.addq_d(2, 1, 5); a.cmpi_d(2, 7, 5); a.blt("m3_rlp")

    # 3D title label
    a.lea_abs("str_3d_names", 0)
    a.move_abs_d(1, OS_GRAPH_F, 0); a.andi_d(4, 1, 0); a.lsl_imm(4, 4, 0); a.adda_l_d(0, 0)
    a.moveq(2, 0); a.moveq(13, 1); a.moveq(3, 2); a.bsr("os_drawstr")
    a.lea_abs("str_3d_hint", 0); a.moveq(2, 0); a.moveq(81, 1); a.moveq(2, 2); a.bsr("os_drawstr")
    a.bra("os_present")

    # --- Mode 3: CAS Prime Factorization Engine (Live 68000 Integer Factoring!) ---
    a.label("draw_cas")
    a.lea_abs("str_cas_hdr", 0); a.moveq(4, 0); a.moveq(16, 1); a.moveq(3, 2); a.bsr("os_drawstr")
    a.move_abs_d(4, OS_ACC, 5)
    a.tst_abs(1, OS_HAS_IN); a.bne("cas_have_n")
    a.move_abs_d(4, OS_ANS, 5)
    a.label("cas_have_n")
    a.tst_d(4, 5); a.bpl("cas_pos"); a.neg_d(4, 5)
    a.label("cas_pos")
    a.cmpi_d(4, 2, 5); a.bge("cas_ok"); a.move_imm_d(4, 360, 5)
    a.label("cas_ok")
    # Display "N = <number>"
    a.move_d_d(4, 5, 0); a.moveq(68, 1); a.moveq(16, 2); a.moveq(3, 3); a.bsr("os_dispnum")
    # Trial division by d = 2, 3, 4... up to 255
    a.moveq(4, 6)   # D6 = cur X
    a.moveq(34, 7)  # D7 = cur Y
    a.moveq(2, 4)   # D4 = divisor
    a.label("fac_lp")
    a.cmpi_d(4, 1, 5); a.ble("fac_done")
    a.move_d_d(4, 5, 0)
    a.divu_d(4, 0)  # lo=quot, hi=rem
    a.move_d_d(4, 0, 1); a.swap(1); a.andi_d(4, 0xFFFF, 1)
    a.tst_d(2, 1); a.bne("fac_next_d")
    # Found factor D4! Update N = quot
    a.andi_d(4, 0xFFFF, 0); a.move_d_d(4, 0, 5)
    # Print factor D4 at (D6, D7)
    a.push_regs((4,5,7))
    a.move_d_d(4, 4, 0); a.move_d_d(2, 6, 1); a.move_d_d(2, 7, 2); a.moveq(3, 3)
    a.bsr("os_dispnum")
    a.move_d_d(2, 1, 6)  # updated X
    a.pop_regs((4,5,7))
    a.cmpi_d(4, 1, 5); a.ble("fac_done")
    # Print '*' separator
    a.push_regs((4,5,7))
    a.lea_abs("str_star", 0); a.move_d_d(2, 6, 0); a.move_d_d(2, 7, 1); a.moveq(2, 2); a.bsr("os_drawstr")
    a.pop_regs((4,5,7))
    a.addq_d(2, 6, 6)
    a.cmpi_d(2, 132, 6); a.blt("fac_lp")
    a.moveq(4, 6); a.addi_d(2, 10, 7)
    a.bra("fac_lp")

    a.label("fac_next_d")
    a.addq_d(4, 1, 4)
    a.cmpi_d(4, 255, 4); a.ble("fac_lp")
    # Remaining N > 255 is prime/cofactor -> print it!
    a.move_d_d(4, 5, 0); a.move_d_d(2, 6, 1); a.move_d_d(2, 7, 2); a.moveq(3, 3); a.bsr("os_dispnum")
    a.label("fac_done")
    a.lea_abs("str_cas_hint", 0); a.moveq(4, 0); a.moveq(76, 1); a.moveq(2, 2); a.bsr("os_drawstr")

    a.label("os_present")
    a.move_imm_abs(1, 1, IO_FRAME)
    a.rts()

    # -------------------------------------------------------------------------
    # TRAP #0 Syscall Dispatcher (D7 = syscall ID 0..10)
    # -------------------------------------------------------------------------
    a.label("trap0_handler")
    a.cmpi_d(2, SYS_CLRSCR, 7);  a.bne("t0_1"); a.bsr("os_clrscr");   a.rte()
    a.label("t0_1")
    a.cmpi_d(2, SYS_PRESENT, 7); a.bne("t0_2"); a.bsr("os_present");  a.rte()
    a.label("t0_2")
    a.cmpi_d(2, SYS_SETPX, 7);   a.bne("t0_3"); a.bsr("os_setpx");    a.rte()
    a.label("t0_3")
    a.cmpi_d(2, SYS_LINE, 7);    a.bne("t0_4"); a.bsr("os_line");     a.rte()
    a.label("t0_4")
    a.cmpi_d(2, SYS_DRAWSTR, 7); a.bne("t0_5"); a.bsr("os_drawstr");  a.rte()
    a.label("t0_5")
    a.cmpi_d(2, SYS_DISPNUM, 7); a.bne("t0_6"); a.bsr("os_dispnum");  a.rte()
    a.label("t0_6")
    a.cmpi_d(2, SYS_FILLRCT, 7); a.bne("t0_7"); a.bsr("os_fillrect"); a.rte()
    a.label("t0_7")
    a.cmpi_d(2, SYS_SPRITE, 7);  a.bne("t0_8"); a.bsr("os_sprite");   a.rte()
    a.label("t0_8")
    a.cmpi_d(2, SYS_GETKEY, 7);  a.bne("t0_9"); a.bsr("os_getkey");   a.rte()
    a.label("t0_9")
    a.cmpi_d(2, SYS_WAITVS, 7);  a.bne("t0_10"); a.bsr("os_wait_vsync"); a.rte()
    a.label("t0_10")
    a.cmpi_d(2, SYS_BEEP, 7);    a.bne("t0_end"); a.move_d_abs(1, 0, IO_BEEP)
    a.label("t0_end")
    a.rte()

    # -------------------------------------------------------------------------
    # Core 68000 Graphics & I/O Primitives (160x100 Dual-Plane Grayscale!)
    # -------------------------------------------------------------------------
    a.label("os_clrscr")
    a.push_regs((0,), (0, 1))
    a.movea_l_imm(PLANE0, 0)
    a.movea_l_imm(PLANE1, 1)
    a.move_imm_d(2, 499, 0)  # 500 longs = 2000 bytes!
    a.label("cls_lp")
    a.move_imm_ind(4, 0, 0, postinc=True)
    a.move_imm_ind(4, 0, 1, postinc=True)
    a.dbra(0, "cls_lp")
    a.pop_regs((0,), (0, 1))
    a.rts()

    a.label("os_wait_vsync")
    a.push_regs((0, 1, 2))
    a.move_imm_abs(1, 1, IO_FRAME)  # Present current LCD frame!
    a.move_abs_d(1, OS_LAST_FRM, 1)
    a.label("wvs_lp")
    a.move_abs_d(1, IO_FRAME, 0)
    a.cmp_d_d(1, 1, 0)
    a.bne("wvs_dn")
    a.move_imm_d(2, 255, 2)         # Idle backoff (~2560 cycles) so we don't spam IO VM
    a.label("wvs_idle")
    a.dbra(2, "wvs_idle")
    a.bra("wvs_lp")
    a.label("wvs_dn")
    a.move_d_abs(1, 0, OS_LAST_FRM)
    a.pop_regs((0, 1, 2))
    a.rts()

    # os_setpx: D0=x (0..159), D1=y (0..99), D2=col (0..3: bit1->PLANE0, bit0->PLANE1)
    a.label("os_setpx")
    a.push_regs((0, 1, 2, 3), (0,))
    a.cmpi_d(2, 0, 0);   a.blt("spx_dn")
    a.cmpi_d(2, 160, 0); a.bge("spx_dn")
    a.cmpi_d(2, 0, 1);   a.blt("spx_dn")
    a.cmpi_d(2, 100, 1); a.bge("spx_dn")
    # Byte offset = y*20 + (x>>3)
    a.andi_d(4, 0xFF, 1); a.mulu_imm(20, 1)
    a.move_d_d(2, 0, 3); a.andi_d(4, 0xFF, 3); a.lsr_imm(2, 3, 3)
    a.add_d_d(4, 3, 1)
    # Bit index = 7 - (x & 7)
    a.andi_d(2, 7, 0); a.neg_d(2, 0); a.addq_d(2, 7, 0)
    # Plane 0 (bit 1 of col)
    a.movea_l_imm(PLANE0, 0); a.adda_l_d(1, 0)
    a.btst_imm_d(1, 2); a.beq("spx_p0c")
    a.bset_d_ind(0, 0); a.bra("spx_p1")
    a.label("spx_p0c")
    a.bclr_d_ind(0, 0)
    # Plane 1 (bit 0 of col)
    a.label("spx_p1")
    a.movea_l_imm(PLANE1, 0); a.adda_l_d(1, 0)
    a.btst_imm_d(0, 2); a.beq("spx_p1c")
    a.bset_d_ind(0, 0); a.bra("spx_dn")
    a.label("spx_p1c")
    a.bclr_d_ind(0, 0)
    a.label("spx_dn")
    a.pop_regs((0, 1, 2, 3), (0,))
    a.rts()

    # Fast os_fillrect: D0=x, D1=y, D2=w, D3=h, D4=col (250x faster full-width fast path!)
    a.label("os_fillrect")
    a.push_regs((0, 1, 2, 3, 4, 5, 6, 7), (0, 1))
    a.tst_d(2, 2); a.ble("fr_dn")
    a.tst_d(2, 3); a.ble("fr_dn")
    # Fast path: full-width 160px strip (x==0 && w==160) -> 5 longs/row directly!
    a.tst_d(2, 0); a.bne("fr_gen")
    a.cmpi_d(2, 160, 2); a.bne("fr_gen")
    a.andi_d(4, 0xFF, 1); a.mulu_imm(20, 1)  # row byte offset
    a.movea_l_imm(PLANE0, 0); a.adda_l_d(1, 0)
    a.movea_l_imm(PLANE1, 1); a.adda_l_d(1, 1)
    a.moveq(0, 5); a.btst_imm_d(1, 4); a.beq("fr_f0"); a.moveq(-1, 5); a.label("fr_f0")
    a.moveq(0, 6); a.btst_imm_d(0, 4); a.beq("fr_f1"); a.moveq(-1, 6); a.label("fr_f1")
    a.mulu_imm(5, 3); a.subq_d(2, 1, 3)  # h * 5 longs - 1
    a.label("fr_flp")
    a.move_d_ind(4, 5, 0, postinc=True)
    a.move_d_ind(4, 6, 1, postinc=True)
    a.dbra(3, "fr_flp")
    a.bra("fr_dn")

    # General fast rectangle (inline row pointers, zero subroutine calls!)
    a.label("fr_gen")
    a.move_d_d(2, 0, 5)  # start X
    a.move_d_d(2, 3, 6)  # rows left
    a.label("fr_ylp")
    a.cmpi_d(2, 0, 1); a.blt("fr_ny")
    a.cmpi_d(2, 100, 1); a.bge("fr_dn")
    a.move_d_d(2, 1, 7); a.andi_d(4, 0xFF, 7); a.mulu_imm(20, 7)
    a.move_d_d(2, 5, 0)  # cur X
    a.push_regs((2,))
    a.label("fr_xlp")
    a.cmpi_d(2, 0, 0); a.blt("fr_nx"); a.cmpi_d(2, 160, 0); a.bge("fr_xdn")
    a.move_d_d(2, 0, 3); a.andi_d(4, 0xFF, 3); a.lsr_imm(2, 3, 3); a.add_d_d(4, 7, 3)
    a.push_regs((0,))
    a.andi_d(2, 7, 0); a.neg_d(2, 0); a.addq_d(2, 7, 0)
    a.movea_l_imm(PLANE0, 0); a.adda_l_d(3, 0)
    a.btst_imm_d(1, 4); a.beq("fr_p0c"); a.bset_d_ind(0, 0); a.bra("fr_p1")
    a.label("fr_p0c"); a.bclr_d_ind(0, 0)
    a.label("fr_p1")
    a.movea_l_imm(PLANE1, 0); a.adda_l_d(3, 0)
    a.btst_imm_d(0, 4); a.beq("fr_p1c"); a.bset_d_ind(0, 0); a.bra("fr_p1d")
    a.label("fr_p1c"); a.bclr_d_ind(0, 0)
    a.label("fr_p1d")
    a.pop_regs((0,))
    a.label("fr_nx")
    a.addq_d(2, 1, 0); a.subq_d(2, 1, 2); a.bgt("fr_xlp")
    a.label("fr_xdn")
    a.pop_regs((2,))
    a.label("fr_ny")
    a.addq_d(2, 1, 1); a.subq_d(2, 1, 6); a.bgt("fr_ylp")
    a.label("fr_dn")
    a.pop_regs((0, 1, 2, 3, 4, 5, 6, 7), (0, 1))
    a.rts()

    # Bresenham os_line: D0=x0, D1=y0, D2=x1, D3=y1, D4=col (with fast horizontal line path!)
    a.label("os_line")
    a.push_regs((0, 1, 2, 3, 4, 5, 6, 7), (0, 1))
    # Fast horizontal line path when y0 == y1 -> delegates to fast os_fillrect!
    a.cmp_d_d(2, 1, 3); a.bne("ln_bres")
    a.cmp_d_d(2, 0, 2); a.bge("ln_h_ok")
    a.move_d_d(2, 0, 5); a.move_d_d(2, 2, 0); a.move_d_d(2, 5, 2)
    a.label("ln_h_ok")
    a.sub_d_d(2, 0, 2); a.addq_d(2, 1, 2)  # w = x1 - x0 + 1
    a.moveq(1, 3)                           # h = 1
    a.bsr("os_fillrect")
    a.bra("ln_dn")
    a.label("ln_bres")
    # D5=dx=|x1-x0|, D6=dy=-|y1-y0|, A0=sx (+1/-1), A1=sy (+1/-1), D7=err
    a.move_d_d(2, 2, 5); a.sub_d_d(2, 0, 5)
    a.movea_l_imm(1, 0)
    a.tst_d(2, 5); a.bge("ln_dxp"); a.neg_d(2, 5); a.movea_l_imm(0xFFFFFFFF, 0)
    a.label("ln_dxp")
    a.move_d_d(2, 3, 6); a.sub_d_d(2, 1, 6)
    a.movea_l_imm(1, 1)
    a.tst_d(2, 6); a.bge("ln_dyp"); a.neg_d(2, 6); a.movea_l_imm(0xFFFFFFFF, 1)
    a.label("ln_dyp")
    a.neg_d(2, 6)  # dy = -|y1-y0|
    a.move_d_d(2, 5, 7); a.add_d_d(2, 6, 7)  # err = dx + dy

    a.label("ln_lp")
    a.push_regs((2,))
    a.move_d_d(2, 4, 2)
    a.bsr("os_setpx")
    a.pop_regs((2,))
    a.cmp_d_d(2, 2, 0); a.bne("ln_cont")
    a.cmp_d_d(2, 3, 1); a.beq("ln_dn")
    a.label("ln_cont")
    # e2 = err * 2 (use temp on stack or shift: save D4? Use A2 for e2? Let's push D2/D3!)
    a.push_regs((2, 3))
    a.move_d_d(2, 7, 2); a.add_d_d(2, 2, 2)  # D2 = e2
    a.cmp_d_d(2, 6, 2); a.blt("ln_nx")       # if e2 >= dy
    a.add_d_d(2, 6, 7)                       # err += dy
    a.move_l_a_d(0, 3); a.add_d_d(2, 3, 0)   # x0 += sx
    a.label("ln_nx")
    a.cmp_d_d(2, 5, 2); a.bgt("ln_ny")       # if e2 <= dx
    a.add_d_d(2, 5, 7)                       # err += dx
    a.move_l_a_d(1, 3); a.add_d_d(2, 3, 1)   # y0 += sy
    a.label("ln_ny")
    a.pop_regs((2, 3))
    a.bra("ln_lp")

    a.label("ln_dn")
    a.pop_regs((0, 1, 2, 3, 4, 5, 6, 7), (0, 1))
    a.rts()

    # Fast 30x 68000 barrel-shifted os_drawstr: A0=str, D0=x, D1=y, D2=col -> returns updated X in D0!
    a.label("os_drawstr")
    a.push_regs((1, 2, 3, 4, 5, 6, 7), (0, 1, 2, 3))
    a.andi_d(4, 0xFF, 1); a.mulu_imm(20, 1)  # D1 = y * 20 (base row byte offset)
    a.label("ds_lp")
    a.move_ind_d(1, 0, 3, postinc=True)
    a.tst_d(1, 3); a.beq("ds_dn")
    a.cmpi_d(2, 155, 0); a.bge("ds_dn")
    a.andi_d(4, 0xFF, 3)
    a.subi_d(4, 0x20, 3)
    a.cmpi_d(4, 0x40, 3); a.bcs("ds_ok"); a.moveq(0, 3)
    a.label("ds_ok")
    a.lsl_imm(4, 3, 3)
    a.lea_abs("font_tbl", 1); a.adda_l_d(3, 1)  # A1 = glyph ptr (7 rows)
    # Compute byte ptrs A2 = PLANE0 + y*20 + (x>>3), A3 = PLANE1 + y*20 + (x>>3)
    a.move_d_d(2, 0, 3); a.andi_d(4, 0xFF, 3); a.lsr_imm(2, 3, 3); a.add_d_d(4, 1, 3)
    a.movea_l_imm(PLANE0, 2); a.adda_l_d(3, 2)
    a.movea_l_imm(PLANE1, 3); a.adda_l_d(3, 3)
    a.move_d_d(2, 0, 6); a.andi_d(2, 7, 6)  # D6 = x & 7 shift (0..7)
    a.moveq(6, 4)  # 7 rows (dbra 6..0)
    a.label("ds_ylp")
    a.move_ind_d(1, 1, 5, postinc=True)
    a.andi_d(2, 0xFF, 5)
    a.lsl_imm(2, 8, 5)       # glyph byte in hi byte of D5
    a.lsr_d(2, 6, 5)         # 16-bit barrel shift right by (x & 7)!
    # D7 = hi byte (left), D5 = lo byte (right)
    a.move_d_d(2, 5, 7); a.lsr_imm(2, 8, 7)
    a.btst_imm_d(1, 2); a.beq("ds_p0c")
    a.or_d_ind(1, 7, 2); a.move_disp_d(1, 1, 2, 3); a.or_d_d(1, 5, 3); a.move_d_disp(1, 3, 1, 2)
    a.bra("ds_p1")
    a.label("ds_p0c")
    a.not_d(1, 7); a.and_d_ind(1, 7, 2); a.not_d(1, 7)
    a.move_disp_d(1, 1, 2, 3); a.not_d(1, 5); a.and_d_d(1, 5, 3); a.not_d(1, 5); a.move_d_disp(1, 3, 1, 2)
    a.label("ds_p1")
    a.btst_imm_d(0, 2); a.beq("ds_p1c")
    a.or_d_ind(1, 7, 3); a.move_disp_d(1, 1, 3, 3); a.or_d_d(1, 5, 3); a.move_d_disp(1, 3, 1, 3)
    a.bra("ds_ny")
    a.label("ds_p1c")
    a.not_d(1, 7); a.and_d_ind(1, 7, 3)
    a.move_disp_d(1, 1, 3, 3); a.not_d(1, 5); a.and_d_d(1, 5, 3); a.move_d_disp(1, 3, 1, 3)
    a.label("ds_ny")
    a.adda_l_imm(20, 2); a.adda_l_imm(20, 3)
    a.dbra(4, "ds_ylp")
    a.addq_d(2, 6, 0)
    a.bra("ds_lp")
    a.label("ds_dn")
    a.pop_regs((1, 2, 3, 4, 5, 6, 7), (0, 1, 2, 3))
    a.rts()

    # os_dispnum: D0=signed32 val, D1=x, D2=y, D3=col -> returns end X in D1!
    a.label("os_dispnum")
    a.push_regs((0, 2, 3, 4, 5), (0, 1))
    a.lea_abs(OS_NUM_BUF + 15, 0)
    a.move_imm_ind(1, 0, 0)
    a.moveq(0, 4)  # neg flag
    a.tst_d(4, 0); a.bge("dn_pos")
    a.neg_d(4, 0); a.moveq(1, 4)
    a.label("dn_pos")
    a.label("dn_lp")
    a.divu_imm(10, 0)  # lo=quot, hi=rem
    a.move_d_d(4, 0, 5); a.swap(5); a.andi_d(2, 0xFF, 5)
    a.addi_d(1, ord('0'), 5)
    a.subq_a(1, 0); a.move_d_ind(1, 5, 0)
    a.andi_d(4, 0xFFFF, 0)
    a.tst_d(4, 0); a.bne("dn_lp")
    a.tst_d(1, 4); a.beq("dn_draw")
    a.subq_a(1, 0); a.move_imm_ind(1, ord('-'), 0)
    a.label("dn_draw")
    a.move_d_d(2, 1, 0)  # D0 = x
    a.move_d_d(2, 2, 1)  # D1 = y
    a.move_d_d(2, 3, 2)  # D2 = col
    a.bsr("os_drawstr")  # returns end X in D0!
    a.move_d_d(2, 0, 1)  # return end X in D1!
    a.pop_regs((0, 2, 3, 4, 5), (0, 1))
    a.rts()

    # os_sprite: A0=plane0(8px wide), A1=plane1(or 0), D0=x, D1=y, D2=h -> draws 4-shade 8xH sprite!
    a.label("os_sprite")
    a.push_regs((0, 1, 2, 3, 4, 5, 6), (0, 1))
    a.moveq(0, 3)  # row = 0..h-1
    a.label("sp_ylp")
    a.cmp_d_d(2, 2, 3); a.bge("sp_dn")
    a.move_ind_d(1, 0, 4, postinc=True)  # D4 = plane0 byte
    a.moveq(0, 5)
    a.move_l_a_d(1, 6); a.tst_d(4, 6); a.beq("sp_nop1")
    a.move_ind_d(1, 1, 5, postinc=True)  # D5 = plane1 byte
    a.label("sp_nop1")
    a.moveq(0, 6)  # bit 0..7
    a.label("sp_xlp")
    a.push_regs((2,))
    a.moveq(0, 2)
    a.btst_imm_d(7, 4); a.beq("sp_n0"); a.ori_d(1, 2, 2); a.label("sp_n0")
    a.btst_imm_d(7, 5); a.beq("sp_n1"); a.ori_d(1, 1, 2); a.label("sp_n1")
    a.tst_d(1, 2); a.beq("sp_skpx")
    a.push_regs((0, 1))
    a.add_d_d(2, 6, 0); a.add_d_d(2, 3, 1)
    a.bsr("os_setpx")
    a.pop_regs((0, 1))
    a.label("sp_skpx")
    a.pop_regs((2,))
    a.lsl_imm(1, 1, 4); a.lsl_imm(1, 1, 5)
    a.addq_d(2, 1, 6); a.cmpi_d(2, 8, 6); a.blt("sp_xlp")
    a.addq_d(2, 1, 3); a.bra("sp_ylp")
    a.label("sp_dn")
    a.pop_regs((0, 1, 2, 3, 4, 5, 6), (0, 1))
    a.rts()

    # os_getkey: scans authentic 7x8 TI-89 matrix ($FE04/$FE05) -> returns 1..56 or 0 in D0
    a.label("os_getkey")
    a.push_regs((1, 2, 3, 4))
    a.move_imm_d(1, 0xFE, 1)  # row mask
    a.moveq(1, 2)             # base scan code
    a.moveq(6, 3)             # 7 groups (dbra 6..0)
    a.label("gk_grp")
    a.move_d_abs(1, 1, IO_KEY_MASK)
    a.move_abs_d(1, IO_KEY_READ, 0)
    a.not_d(1, 0)
    a.tst_d(1, 0); a.beq("gk_nxt")
    a.moveq(7, 4)
    a.label("gk_bit")
    a.btst_imm_d(0, 0); a.bne("gk_hit")
    a.lsr_imm(1, 1, 0)
    a.addq_d(1, 1, 2)
    a.dbra(4, "gk_bit")
    a.label("gk_nxt")
    a.addq_d(1, 8, 2)
    # Rotate row mask left: (mask << 1) | 1
    a.lsl_imm(1, 1, 1); a.ori_d(1, 1, 1)
    a.dbra(3, "gk_grp")
    a.moveq(0, 0)
    a.pop_regs((1, 2, 3, 4)); a.rts()
    a.label("gk_hit")
    a.move_d_d(1, 2, 0); a.andi_d(4, 0xFF, 0)
    a.pop_regs((1, 2, 3, 4)); a.rts()

    # -------------------------------------------------------------------------
    # Data Tables (Strings, 2D Curves, Pre-projected 3D Wireframe Meshes, Font)
    # -------------------------------------------------------------------------
    a.align2()
    a.label("digit_tbl")
    a.db(0x21, 0x22, 0x1A, 0x12, 0x23, 0x1B, 0x13, 0x24, 0x1C, 0x14)
    a.align2()
    a.label("op_str_tbl")
    a.db(" \x00+\x00-\x00*\x00/\x00")
    a.align2()
    a.label("str_fbar");     a.db("F1:HM F2:2D F3:3D F4:CAS\x00")
    a.label("str_prev");     a.db("PREV:\x00")
    a.label("str_ans");      a.db("ANS =\x00")
    a.label("str_cur");      a.db("_\x00")
    a.label("str_star");     a.db("*\x00")
    a.label("str_hint");     a.db("F3:3D PLOT  F4:FACTOR\x00")
    a.label("str_stat_r");   a.db("RAD EXACT\x00")
    a.label("str_cas_hdr");  a.db("FACTOR(N)=\x00")
    a.label("str_cas_hint"); a.db("TYPE NUM + F4  F1:HOME\x00")
    a.label("str_3d_hint");  a.db("L/R:ROTATE  U/D:SURF\x00")
    a.align2()
    a.label("str_models")
    a.db("TI-89  68K     \x00")
    a.db("TI-89 TITANIUM \x00")
    a.db("TI-92 PLUS 68K \x00")
    a.db("TI-89  68K     \x00")
    a.label("str_2d_names")
    a.db("Y1=SIN(X)      \x00")
    a.db("Y2=X^2/48 - 30 \x00")
    a.db("Y3=COS+SIN(2X) \x00")
    a.db("Y4=SINC(X)     \x00")
    a.label("str_3d_names")
    a.db("Z1=SIN(R)/R    \x00")
    a.db("Z2=X^2 - Y^2   \x00")

    # 4 x 160 precomputed 2D curves (Y range 18..86)
    a.label("curve_2d_tbl")
    for x in range(160):
        rad = (x - 80) * (2.0 * math.pi / 64.0)
        a.db(max(18, min(86, int(round(52 - 30 * math.sin(rad))))))
    for x in range(160):
        dx = (x - 80) / 2.8
        a.db(max(18, min(86, int(round(82 - (dx * dx) / 12.0)))))
    for x in range(160):
        rad = (x - 80) * (2.0 * math.pi / 64.0)
        a.db(max(18, min(86, int(round(52 - 16 * math.cos(rad) - 14 * math.sin(2.0 * rad))))))
    for x in range(160):
        r = abs(x - 80) * 0.16
        v = 1.0 if r < 1e-4 else math.sin(r) / r
        a.db(max(18, min(86, int(round(62 - 38 * v)))))

    # 2 surfaces x 8 rotation angles x 7x7 vertices (x, y) projected into 160x100 (y=18..82)!
    a.label("mesh3d_tbl")
    for surf in range(2):
        for ang_i in range(8):
            az = 0.45 + ang_i * (math.pi / 8.0)
            ca, sa = math.cos(az), math.sin(az)
            for ri in range(7):
                fy = (ri - 3) * 0.95
                for ci in range(7):
                    fx = (ci - 3) * 0.95
                    if surf == 0:
                        r = math.sqrt(fx * fx + fy * fy) * 1.45
                        fz = 1.65 * (1.0 if r < 1e-4 else math.sin(r) / r)
                    else:
                        fz = (fx * fx - fy * fy) * 0.16
                    # Rotate around Z, isometric tilt around X
                    rx = fx * ca - fy * sa
                    ry = fx * sa + fy * ca
                    sx = int(round(80 + rx * 17.5))
                    sy = int(round(54 + ry * 7.2 - fz * 16.5))
                    a.db(max(4, min(155, sx)), max(18, min(82, sy)))

    a.label("font_tbl")
    a.db(make_font_table())

    return a.build(size=8192, fill=0x00)

# =============================================================================
# 5. Game 1: PHNX89.89Z — 160x100 4-Shade Grayscale Phoenix 89 (68000!)
# =============================================================================
def build_phoenix89():
    a = M68kAsm(USER_MEM_89)
    PX    = 0x6200  # word
    BX    = 0x6202  # word
    BY    = 0x6204  # word (0=off)
    SCORE = 0x6208  # long
    FRAME = 0x620C  # word
    EN    = 0x6220  # 6 enemies x 8 bytes: [x.w, y.w, dx.w, alive.w]

    a.move_imm_abs(2, 76, PX)
    a.clr_abs(2, BY); a.clr_abs(2, FRAME); a.clr_abs(4, SCORE)
    # Init 6 enemies
    a.movea_l_imm(EN, 0)
    for i in range(6):
        a.move_imm_ind(2, 10 + i * 24, 0, postinc=True)
        a.move_imm_ind(2, 16 + (i & 1) * 10, 0, postinc=True)
        a.move_imm_ind(2, 1 if (i & 1) == 0 else 0xFFFF, 0, postinc=True)
        a.move_imm_ind(2, 1, 0, postinc=True)

    a.label("ph_loop")
    a.moveq(SYS_WAITVS, 7); a.trap(0)
    a.move_abs_d(2, FRAME, 0); a.addq_d(2, 1, 0); a.move_d_abs(2, 0, FRAME)

    # Read P1 game pad ($FE0C active-low: bit1=L, bit2=R, bit4=A/Fire)
    a.move_abs_d(1, IO_P1_PAD, 5)
    a.btst_imm_d(1, 5); a.bne("nl")
    a.move_abs_d(2, PX, 0); a.cmpi_d(2, 4, 0); a.ble("nl"); a.subq_d(2, 3, 0); a.move_d_abs(2, 0, PX)
    a.label("nl")
    a.btst_imm_d(2, 5); a.bne("nr")
    a.move_abs_d(2, PX, 0); a.cmpi_d(2, 148, 0); a.bge("nr"); a.addq_d(2, 3, 0); a.move_d_abs(2, 0, PX)
    a.label("nr")
    a.btst_imm_d(4, 5); a.bne("nf")
    a.tst_abs(2, BY); a.bne("nf")
    a.move_abs_d(2, PX, 0); a.addq_d(2, 3, 0); a.move_d_abs(2, 0, BX)
    a.move_imm_abs(2, 82, BY)
    a.moveq(45, 0); a.moveq(SYS_BEEP, 7); a.trap(0)
    a.label("nf")

    # Update bullet
    a.move_abs_d(2, BY, 0); a.tst_d(2, 0); a.beq("nb")
    a.subq_d(2, 5, 0); a.cmpi_d(2, 12, 0); a.bge("bok"); a.moveq(0, 0)
    a.label("bok"); a.move_d_abs(2, 0, BY)
    a.label("nb")

    # Update 6 enemies + collision
    a.movea_l_imm(EN, 2)
    a.moveq(5, 6)
    a.label("en_lp")
    a.move_disp_d(2, 6, 2, 0); a.tst_d(2, 0); a.bne("en_al")
    # Respawn
    a.move_abs_d(1, IO_RNG, 0); a.andi_d(2, 0x7F, 0); a.addi_d(2, 8, 0)
    a.move_d_disp(2, 0, 0, 2)
    a.moveq(14, 0); a.move_d_disp(2, 0, 2, 2)
    a.moveq(1, 0); a.move_d_disp(2, 0, 4, 2); a.move_d_disp(2, 0, 6, 2)
    a.bra("en_nx")
    a.label("en_al")
    a.move_disp_d(2, 0, 2, 0)  # X
    a.move_disp_d(2, 2, 2, 1)  # Y
    a.move_disp_d(2, 4, 2, 2)  # DX
    a.add_d_d(2, 2, 0)
    a.cmpi_d(2, 4, 0); a.bgt("el_ok"); a.moveq(1, 2); a.label("el_ok")
    a.cmpi_d(2, 148, 0); a.blt("er_ok"); a.move_imm_d(2, 0xFFFF, 2); a.label("er_ok")
    a.move_abs_d(2, FRAME, 3); a.andi_d(2, 7, 3); a.bne("ey_ok")
    a.addq_d(2, 1, 1); a.cmpi_d(2, 80, 1); a.blt("ey_ok"); a.moveq(14, 1)
    a.label("ey_ok")
    a.move_d_disp(2, 0, 0, 2); a.move_d_disp(2, 1, 2, 2); a.move_d_disp(2, 2, 4, 2)
    # Bullet hit check
    a.move_abs_d(2, BY, 3); a.tst_d(2, 3); a.beq("en_nx")
    a.sub_d_d(2, 1, 3); a.cmpi_d(2, -4, 3); a.blt("en_nx"); a.cmpi_d(2, 8, 3); a.bgt("en_nx")
    a.move_abs_d(2, BX, 3); a.sub_d_d(2, 0, 3); a.cmpi_d(2, -2, 3); a.blt("en_nx"); a.cmpi_d(2, 9, 3); a.bgt("en_nx")
    a.clr_abs(2, BY)
    a.moveq(0, 0); a.move_d_disp(2, 0, 6, 2)
    a.move_abs_d(4, SCORE, 0); a.addi_d(4, 25, 0); a.move_d_abs(4, 0, SCORE)
    a.moveq(12, 0); a.moveq(SYS_BEEP, 7); a.trap(0)
    a.label("en_nx")
    a.addq_a(8, 2); a.dbra(6, "en_lp")

    # Render 160x100 4-shade grayscale frame!
    a.moveq(SYS_CLRSCR, 7); a.trap(0)
    # Shaded top HUD bar
    a.moveq(0, 0); a.moveq(0, 1); a.move_imm_d(2, 160, 2); a.moveq(10, 3); a.moveq(1, 4)
    a.moveq(SYS_FILLRCT, 7); a.trap(0)
    a.lea_abs("hdr", 0); a.moveq(4, 0); a.moveq(2, 1); a.moveq(3, 2); a.moveq(SYS_DRAWSTR, 7); a.trap(0)
    a.move_abs_d(4, SCORE, 0); a.moveq(88, 1); a.moveq(2, 2); a.moveq(3, 3); a.moveq(SYS_DISPNUM, 7); a.trap(0)

    # 8 two-depth parallax grayscale stars!
    a.moveq(7, 6)
    a.label("st_lp")
    a.move_d_d(2, 6, 0); a.mulu_imm(19, 0); a.addi_d(2, 7, 0)
    a.move_abs_d(2, FRAME, 1); a.move_d_d(2, 6, 2); a.mulu_imm(11, 2); a.add_d_d(2, 2, 1)
    a.andi_d(2, 0x3F, 1); a.addi_d(2, 14, 1)
    a.move_d_d(2, 6, 2); a.andi_d(2, 1, 2); a.addq_d(2, 1, 2)  # col 1 or 2!
    a.moveq(SYS_SETPX, 7); a.trap(0)
    a.dbra(6, "st_lp")

    # Draw 6 grayscale enemies
    a.movea_l_imm(EN, 2); a.moveq(5, 6)
    a.label("de_lp")
    a.move_disp_d(2, 6, 2, 0); a.tst_d(2, 0); a.beq("de_sk")
    a.move_disp_d(2, 0, 2, 0); a.move_disp_d(2, 2, 2, 1)
    a.lea_abs("spr_en0", 0); a.lea_abs("spr_en1", 1); a.moveq(7, 2)
    a.moveq(SYS_SPRITE, 7); a.trap(0)
    a.label("de_sk")
    a.addq_a(8, 2); a.dbra(6, "de_lp")

    # Draw laser bolt
    a.move_abs_d(2, BY, 1); a.tst_d(2, 1); a.beq("db_sk")
    a.move_abs_d(2, BX, 0); a.moveq(2, 2); a.moveq(6, 3); a.moveq(3, 4)
    a.moveq(SYS_FILLRCT, 7); a.trap(0)
    a.label("db_sk")

    # Draw 4-shade player fighter
    a.move_abs_d(2, PX, 0); a.moveq(88, 1); a.moveq(8, 2)
    a.lea_abs("spr_pl0", 0); a.lea_abs("spr_pl1", 1)
    a.moveq(SYS_SPRITE, 7); a.trap(0)
    a.bra("ph_loop")

    a.align2()
    a.label("hdr");     a.db("PHOENIX 89  SC:\x00")
    a.label("spr_pl0"); a.db(0x18,0x18,0x3C,0x7E,0xFF,0xDB,0x99,0x81)
    a.label("spr_pl1"); a.db(0x18,0x3C,0x7E,0xFF,0xFF,0xFF,0xDB,0xC3)
    a.label("spr_en0"); a.db(0x42,0x3C,0x7E,0xDB,0xFF,0x5A,0x24)
    a.label("spr_en1"); a.db(0xC3,0x7E,0xFF,0xFF,0xFF,0x7E,0x42)
    a.align2()
    return pack_89z("PHNX89", a.build(), "Phoenix 89 4-Shade 68K Shooter")

# =============================================================================
# 6. Game 2: MARIO89.89Z — 160x100 4-Shade Grayscale Platformer (68000!)
# =============================================================================
def build_mario89():
    a = M68kAsm(USER_MEM_89)
    PX    = 0x6200  # word (10..150)
    PY    = 0x6202  # word (y top)
    VY    = 0x6204  # signed word
    ONGND = 0x6206  # byte
    COINS = 0x6208  # long
    CMASK = 0x620C  # byte (5 collectible coins bitmask)
    GX    = 0x620E  # goomba X
    GDX   = 0x6210  # goomba DX

    a.label("m_init")
    a.move_imm_abs(2, 12, PX); a.move_imm_abs(2, 74, PY)
    a.clr_abs(2, VY); a.move_imm_abs(1, 1, ONGND)
    a.move_imm_abs(1, 0x1F, CMASK); a.clr_abs(4, COINS)
    a.move_imm_abs(2, 92, GX); a.move_imm_abs(2, 0xFFFF, GDX)

    a.label("m_loop")
    a.moveq(SYS_WAITVS, 7); a.trap(0)
    a.move_abs_d(1, IO_P1_PAD, 5)

    # Left / Right movement
    a.btst_imm_d(1, 5); a.bne("ml_no")
    a.move_abs_d(2, PX, 0); a.cmpi_d(2, 4, 0); a.ble("ml_no"); a.subq_d(2, 2, 0); a.move_d_abs(2, 0, PX)
    a.label("ml_no")
    a.btst_imm_d(2, 5); a.bne("mr_no")
    a.move_abs_d(2, PX, 0); a.cmpi_d(2, 148, 0); a.bge("mr_no"); a.addq_d(2, 2, 0); a.move_d_abs(2, 0, PX)
    a.label("mr_no")

    # Jump (Up bit 3 OR A bit 4)
    a.tst_abs(1, ONGND); a.beq("mj_no")
    a.btst_imm_d(3, 5); a.beq("mj_go")
    a.btst_imm_d(4, 5); a.bne("mj_no")
    a.label("mj_go")
    a.move_imm_abs(2, 0xFFF9, VY)  # VY = -7
    a.clr_abs(1, ONGND)
    a.moveq(36, 0); a.moveq(SYS_BEEP, 7); a.trap(0)
    a.label("mj_no")

    # Gravity + platform landings (Ground y=74, Mid platform x=44..92 y=50, High platform x=96..136 y=30)
    a.move_abs_d(2, PY, 1)
    a.move_abs_d(2, VY, 2)
    a.add_d_d(2, 2, 1)
    a.addq_d(2, 1, 2); a.cmpi_d(2, 6, 2); a.ble("vg_ok"); a.moveq(6, 2)
    a.label("vg_ok")
    a.clr_abs(1, ONGND)
    a.move_abs_d(2, PX, 0)

    # Platform 1: x in [40..94], landing y=50 (when falling)
    a.tst_d(2, 2); a.blt("chk_gnd")
    a.cmpi_d(2, 40, 0); a.blt("chk_p2"); a.cmpi_d(2, 94, 0); a.bgt("chk_p2")
    a.cmpi_d(2, 48, 1); a.blt("chk_p2"); a.cmpi_d(2, 58, 1); a.bgt("chk_p2")
    a.moveq(50, 1); a.moveq(0, 2); a.move_imm_abs(1, 1, ONGND); a.bra("phy_done")

    a.label("chk_p2")
    a.cmpi_d(2, 92, 0); a.blt("chk_gnd"); a.cmpi_d(2, 138, 0); a.bgt("chk_gnd")
    a.cmpi_d(2, 28, 1); a.blt("chk_gnd"); a.cmpi_d(2, 38, 1); a.bgt("chk_gnd")
    a.moveq(30, 1); a.moveq(0, 2); a.move_imm_abs(1, 1, ONGND); a.bra("phy_done")

    a.label("chk_gnd")
    a.cmpi_d(2, 74, 1); a.blt("phy_done")
    a.moveq(74, 1); a.moveq(0, 2); a.move_imm_abs(1, 1, ONGND)
    a.label("phy_done")
    a.move_d_abs(2, 1, PY); a.move_d_abs(2, 2, VY)

    # Patrol Goomba along ground (x=48..136)
    a.move_abs_d(2, GX, 0); a.move_abs_d(2, GDX, 1); a.add_d_d(2, 1, 0)
    a.cmpi_d(2, 48, 0); a.bgt("gl_ok"); a.moveq(1, 1); a.label("gl_ok")
    a.cmpi_d(2, 136, 0); a.blt("gr_ok"); a.move_imm_d(2, 0xFFFF, 1); a.label("gr_ok")
    a.move_d_abs(2, 0, GX); a.move_d_abs(2, 1, GDX)

    # Collect 5 coins!
    a.lea_abs("coin_xy", 2); a.moveq(0, 6)
    a.label("cn_lp")
    a.move_abs_d(1, CMASK, 3)
    a.moveq(1, 4); a.lsl_d(1, 6, 4)
    a.and_d_d(1, 4, 3); a.beq("cn_nx")
    a.move_disp_d(2, 0, 2, 0); a.move_disp_d(2, 2, 2, 1)
    a.move_abs_d(2, PX, 3); a.sub_d_d(2, 0, 3); a.cmpi_d(2, -7, 3); a.blt("cn_nx"); a.cmpi_d(2, 7, 3); a.bgt("cn_nx")
    a.move_abs_d(2, PY, 3); a.sub_d_d(2, 1, 3); a.cmpi_d(2, -7, 3); a.blt("cn_nx"); a.cmpi_d(2, 7, 3); a.bgt("cn_nx")
    # Collected!
    a.not_d(1, 4); a.move_abs_d(1, CMASK, 3); a.and_d_d(1, 4, 3); a.move_d_abs(1, 3, CMASK)
    a.move_abs_d(4, COINS, 0); a.addi_d(4, 100, 0); a.move_d_abs(4, 0, COINS)
    a.moveq(58, 0); a.moveq(SYS_BEEP, 7); a.trap(0)
    a.tst_d(1, 3); a.bne("cn_nx")
    a.move_imm_abs(1, 0x1F, CMASK)  # Respawn wave of coins!
    a.label("cn_nx")
    a.addq_a(4, 2); a.addq_d(2, 1, 6); a.cmpi_d(2, 5, 6); a.blt("cn_lp")

    # Render 160x100 4-Shade Platformer Scene!
    a.moveq(SYS_CLRSCR, 7); a.trap(0)
    # HUD bar
    a.moveq(0, 0); a.moveq(0, 1); a.move_imm_d(2, 160, 2); a.moveq(10, 3); a.moveq(1, 4); a.moveq(SYS_FILLRCT, 7); a.trap(0)
    a.lea_abs("mhdr", 0); a.moveq(4, 0); a.moveq(2, 1); a.moveq(3, 2); a.moveq(SYS_DRAWSTR, 7); a.trap(0)
    a.move_abs_d(4, COINS, 0); a.moveq(88, 1); a.moveq(2, 2); a.moveq(3, 3); a.moveq(SYS_DISPNUM, 7); a.trap(0)

    # Shaded hills background (light gray!)
    a.moveq(12, 0); a.moveq(68, 1); a.moveq(32, 2); a.moveq(16, 3); a.moveq(1, 4); a.moveq(SYS_FILLRCT, 7); a.trap(0)
    a.moveq(110, 0); a.moveq(62, 1); a.moveq(38, 2); a.moveq(22, 3); a.moveq(1, 4); a.moveq(SYS_FILLRCT, 7); a.trap(0)

    # Ground + 2 brick platforms (dark gray fill + black top rim!)
    a.moveq(0, 0); a.moveq(84, 1); a.move_imm_d(2, 160, 2); a.moveq(16, 3); a.moveq(2, 4); a.moveq(SYS_FILLRCT, 7); a.trap(0)
    a.moveq(0, 0); a.moveq(84, 1); a.move_imm_d(2, 159, 2); a.moveq(84, 3); a.moveq(3, 4); a.moveq(SYS_LINE, 7); a.trap(0)
    # Plat 1
    a.moveq(44, 0); a.moveq(60, 1); a.moveq(50, 2); a.moveq(6, 3); a.moveq(2, 4); a.moveq(SYS_FILLRCT, 7); a.trap(0)
    a.moveq(44, 0); a.moveq(60, 1); a.moveq(93, 2); a.moveq(60, 3); a.moveq(3, 4); a.moveq(SYS_LINE, 7); a.trap(0)
    # Plat 2
    a.moveq(96, 0); a.moveq(40, 1); a.moveq(42, 2); a.moveq(6, 3); a.moveq(2, 4); a.moveq(SYS_FILLRCT, 7); a.trap(0)
    a.moveq(96, 0); a.moveq(40, 1); a.moveq(137, 2); a.moveq(40, 3); a.moveq(3, 4); a.moveq(SYS_LINE, 7); a.trap(0)

    # Draw active coins
    a.lea_abs("coin_xy", 2); a.moveq(0, 6)
    a.label("dc_lp")
    a.move_abs_d(1, CMASK, 3); a.moveq(1, 4); a.lsl_d(1, 6, 4); a.and_d_d(1, 4, 3); a.beq("dc_nx")
    a.move_disp_d(2, 0, 2, 0); a.move_disp_d(2, 2, 2, 1); a.moveq(6, 2)
    a.lea_abs("spr_cn0", 0); a.lea_abs("spr_cn1", 1); a.moveq(SYS_SPRITE, 7); a.trap(0)
    a.label("dc_nx")
    a.addq_a(4, 2); a.addq_d(2, 1, 6); a.cmpi_d(2, 5, 6); a.blt("dc_lp")

    # Draw Goomba
    a.move_abs_d(2, GX, 0); a.moveq(76, 1); a.moveq(8, 2)
    a.lea_abs("spr_gm0", 0); a.lea_abs("spr_gm1", 1); a.moveq(SYS_SPRITE, 7); a.trap(0)

    # Draw Mario!
    a.move_abs_d(2, PX, 0); a.move_abs_d(2, PY, 1); a.moveq(10, 2)
    a.lea_abs("spr_ma0", 0); a.lea_abs("spr_ma1", 1); a.moveq(SYS_SPRITE, 7); a.trap(0)
    a.bra("m_loop")

    a.align2()
    a.label("mhdr");    a.db("MARIO 89   PTS:\x00")
    a.align2()
    a.label("coin_xy")
    a.dw(56, 48, 76, 48, 108, 28, 124, 28, 144, 72)
    a.label("spr_ma0"); a.db(0x3C,0x7E,0x5A,0x3C,0x7E,0xFF,0x3C,0x3C,0x66,0xE7)
    a.label("spr_ma1"); a.db(0x3C,0x7E,0x7E,0x7E,0xFF,0xFF,0x7E,0x7E,0x66,0xE7)
    a.label("spr_gm0"); a.db(0x3C,0x7E,0xDB,0xFF,0xFF,0x3C,0x66,0xC3)
    a.label("spr_gm1"); a.db(0x3C,0x7E,0xFF,0xFF,0x7E,0x7E,0x66,0xC3)
    a.label("spr_cn0"); a.db(0x38,0x7C,0x6C,0x6C,0x7C,0x38)
    a.label("spr_cn1"); a.db(0x38,0x7C,0x7C,0x7C,0x7C,0x38)
    a.align2()
    return pack_89z("MARIO89", a.build(), "Mario 89 4-Shade 68K Platformer")

# =============================================================================
# 7. Game 3: DUEL89.89Z — 160x100 4-Shade 1P/2P [NET2P] Lightcycle 89!
# =============================================================================
def build_duel89():
    a = M68kAsm(USER_MEM_89)
    # 80x44 cell arena (each cell = 2x2 px -> x=0..159, y=12..99!)
    GRID  = 0x6300  # 80*44 = 3520 B (0=empty, 1=P1 ink, 2=P2 gray)
    P1X   = 0x6200; P1Y = 0x6202; P1D = 0x6204
    P2X   = 0x6206; P2Y = 0x6208; P2D = 0x620A
    P1SC  = 0x620C; P2SC = 0x6210; FRM = 0x6214

    a.clr_abs(4, P1SC); a.clr_abs(4, P2SC)

    a.label("d_round")
    # Clear arena grid (880 longs = 3520 B)
    a.movea_l_imm(GRID, 0); a.move_imm_d(2, 879, 0)
    a.label("dg_clr"); a.move_imm_ind(4, 0, 0, postinc=True); a.dbra(0, "dg_clr")
    a.move_imm_abs(2, 16, P1X); a.move_imm_abs(2, 22, P1Y); a.clr_abs(2, P1D)        # P1 Right
    a.move_imm_abs(2, 64, P2X); a.move_imm_abs(2, 22, P2Y); a.move_imm_abs(2, 2, P2D) # P2 Left
    a.clr_abs(2, FRM)

    a.moveq(SYS_CLRSCR, 7); a.trap(0)
    # Top HUD + Border
    a.moveq(0, 0); a.moveq(0, 1); a.move_imm_d(2, 160, 2); a.moveq(11, 3); a.moveq(1, 4); a.moveq(SYS_FILLRCT, 7); a.trap(0)
    a.lea_abs("dhdr", 0); a.moveq(4, 0); a.moveq(2, 1); a.moveq(3, 2); a.moveq(SYS_DRAWSTR, 7); a.trap(0)
    a.move_abs_d(4, P1SC, 0); a.moveq(76, 1); a.moveq(2, 2); a.moveq(3, 3); a.moveq(SYS_DISPNUM, 7); a.trap(0)
    a.move_abs_d(4, P2SC, 0); a.moveq(124, 1); a.moveq(2, 2); a.moveq(2, 3); a.moveq(SYS_DISPNUM, 7); a.trap(0)
    a.moveq(0, 0); a.moveq(11, 1); a.move_imm_d(2, 159, 2); a.moveq(11, 3); a.moveq(3, 4); a.moveq(SYS_LINE, 7); a.trap(0)

    a.label("d_loop")
    a.moveq(SYS_WAITVS, 7); a.trap(0)
    a.move_abs_d(2, FRM, 0); a.addq_d(2, 1, 0); a.move_d_abs(2, 0, FRM)

    # P1 controls ($FE0C: bit0=D,1=L,2=R,3=U)
    a.move_abs_d(1, IO_P1_PAD, 5); a.move_abs_d(2, P1D, 4)
    a.btst_imm_d(2, 5); a.bne("p1_nr"); a.cmpi_d(2, 2, 4); a.beq("p1_nr"); a.moveq(0, 4); a.label("p1_nr")
    a.btst_imm_d(0, 5); a.bne("p1_nd"); a.cmpi_d(2, 3, 4); a.beq("p1_nd"); a.moveq(1, 4); a.label("p1_nd")
    a.btst_imm_d(1, 5); a.bne("p1_nl"); a.cmpi_d(2, 0, 4); a.beq("p1_nl"); a.moveq(2, 4); a.label("p1_nl")
    a.btst_imm_d(3, 5); a.bne("p1_nu"); a.cmpi_d(2, 1, 4); a.beq("p1_nu"); a.moveq(3, 4); a.label("p1_nu")
    a.move_d_abs(2, 4, P1D)

    # P2 controls ($FE06 bit7=0 -> live [NET2P] human; else smart AI!)
    a.move_abs_d(1, IO_P2_PAD, 5); a.move_abs_d(2, P2D, 4)
    a.btst_imm_d(7, 5); a.bne("p2_ai")
    a.btst_imm_d(2, 5); a.bne("p2_nr"); a.cmpi_d(2, 2, 4); a.beq("p2_nr"); a.moveq(0, 4); a.label("p2_nr")
    a.btst_imm_d(0, 5); a.bne("p2_nd"); a.cmpi_d(2, 3, 4); a.beq("p2_nd"); a.moveq(1, 4); a.label("p2_nd")
    a.btst_imm_d(1, 5); a.bne("p2_nl"); a.cmpi_d(2, 0, 4); a.beq("p2_nl"); a.moveq(2, 4); a.label("p2_nl")
    a.btst_imm_d(3, 5); a.bne("p2_nu"); a.cmpi_d(2, 1, 4); a.beq("p2_nu"); a.moveq(3, 4); a.label("p2_nu")
    a.bra("p2_set")
    a.label("p2_ai")
    # Simple AI: turn periodically or near edge
    a.move_abs_d(2, P2X, 0); a.cmpi_d(2, 6, 0); a.bgt("ai1"); a.moveq(1, 4); a.bra("p2_set")
    a.label("ai1"); a.cmpi_d(2, 74, 0); a.blt("ai2"); a.moveq(3, 4); a.bra("p2_set")
    a.label("ai2"); a.move_abs_d(2, P2Y, 0); a.cmpi_d(2, 5, 0); a.bgt("ai3"); a.moveq(0, 4); a.bra("p2_set")
    a.label("ai3"); a.cmpi_d(2, 38, 0); a.blt("p2_set"); a.moveq(2, 4)
    a.label("p2_set"); a.move_d_abs(2, 4, P2D)

    # Step every 2 frames (30 cells/sec!)
    a.move_abs_d(2, FRM, 0); a.andi_d(2, 1, 0); a.bne("d_loop")

    # Step P1
    a.move_abs_d(2, P1X, 0); a.move_abs_d(2, P1Y, 1); a.move_abs_d(2, P1D, 2)
    a.bsr("step_xy")
    a.bsr("chk_cell"); a.tst_d(1, 3); a.beq("p1_ok")
    a.move_abs_d(4, P2SC, 0); a.addq_d(4, 1, 0); a.move_d_abs(4, 0, P2SC)
    a.moveq(10, 0); a.moveq(SYS_BEEP, 7); a.trap(0); a.bra("d_round")
    a.label("p1_ok")
    a.move_d_abs(2, 0, P1X); a.move_d_abs(2, 1, P1Y)
    a.moveq(1, 3); a.bsr("set_cell")
    a.lsl_imm(2, 1, 0); a.lsl_imm(2, 1, 1); a.addi_d(2, 12, 1)
    a.moveq(2, 2); a.moveq(2, 3); a.moveq(3, 4); a.moveq(SYS_FILLRCT, 7); a.trap(0)

    # Step P2
    a.move_abs_d(2, P2X, 0); a.move_abs_d(2, P2Y, 1); a.move_abs_d(2, P2D, 2)
    a.bsr("step_xy")
    a.bsr("chk_cell"); a.tst_d(1, 3); a.beq("p2_ok")
    a.move_abs_d(4, P1SC, 0); a.addq_d(4, 1, 0); a.move_d_abs(4, 0, P1SC)
    a.moveq(50, 0); a.moveq(SYS_BEEP, 7); a.trap(0); a.bra("d_round")
    a.label("p2_ok")
    a.move_d_abs(2, 0, P2X); a.move_d_abs(2, 1, P2Y)
    a.moveq(2, 3); a.bsr("set_cell")
    a.lsl_imm(2, 1, 0); a.lsl_imm(2, 1, 1); a.addi_d(2, 12, 1)
    a.moveq(2, 2); a.moveq(2, 3); a.moveq(2, 4); a.moveq(SYS_FILLRCT, 7); a.trap(0)
    a.bra("d_loop")

    a.label("step_xy")
    a.tst_d(2, 2); a.bne("s1"); a.addq_d(2, 1, 0); a.rts()
    a.label("s1"); a.cmpi_d(2, 1, 2); a.bne("s2"); a.addq_d(2, 1, 1); a.rts()
    a.label("s2"); a.cmpi_d(2, 2, 2); a.bne("s3"); a.subq_d(2, 1, 0); a.rts()
    a.label("s3"); a.subq_d(2, 1, 1); a.rts()

    # chk_cell: D0=x(0..79), D1=y(0..43) -> D3=nonzero if crash
    a.label("chk_cell")
    a.moveq(1, 3)
    a.cmpi_d(2, 0, 0); a.blt("cc_ret"); a.cmpi_d(2, 80, 0); a.bge("cc_ret")
    a.cmpi_d(2, 0, 1); a.blt("cc_ret"); a.cmpi_d(2, 44, 1); a.bge("cc_ret")
    a.move_d_d(2, 1, 4); a.andi_d(4, 0xFFFF, 4); a.mulu_imm(80, 4)
    a.move_d_d(2, 0, 3); a.andi_d(4, 0xFFFF, 3); a.add_d_d(4, 3, 4)
    a.movea_l_imm(GRID, 0); a.adda_l_d(4, 0)
    a.move_ind_d(1, 0, 3)
    a.label("cc_ret"); a.rts()

    a.label("set_cell")
    a.move_d_d(2, 1, 4); a.andi_d(4, 0xFFFF, 4); a.mulu_imm(80, 4)
    a.move_d_d(2, 0, 5); a.andi_d(4, 0xFFFF, 5); a.add_d_d(4, 5, 4)
    a.movea_l_imm(GRID, 0); a.adda_l_d(4, 0)
    a.move_d_ind(1, 3, 0)
    a.rts()

    a.align2()
    a.label("dhdr"); a.db("DUEL 89  P1:    P2:\x00")
    a.align2()
    return pack_89z("DUEL89", a.build(), "Lightcycle 89 1P/2P 68K Duel")

# =============================================================================
# 8. Build VM Header, Open 68K OS Header, and 3 Bundled .89Z Games!
# =============================================================================
def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i:i+16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)

def build_vm_header():
    prefix = ROOT / "ti89_io_vm_gen"
    subprocess.run([
        sys.executable, str(VMCC),
        str(ROOT / "ti89_io_vm.c"),
        "-o", str(prefix),
        "--stack", "512",
        "--prefix", "TI89_IO_VM",
    ], check=True)
    hdr_txt = (ROOT / "ti89_io_vm_gen.h").read_text()
    code_bin = (ROOT / "ti89_io_vm_gen.code.bin").read_bytes()
    data_bin = (ROOT / "ti89_io_vm_gen.data.bin").read_bytes()
    nz = [i for i, b in enumerate(data_bin) if b != 0]
    d_off = nz[0] if nz else 0
    d_slice = data_bin[d_off:nz[-1] + 1] if nz else b"\x00"

    out = [
        "/* Auto-generated by tools/gen_ti89_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        hdr_txt,
        f"#define TI89_IO_VM_DATA_INIT_OFF {d_off}u",
        f"#define TI89_IO_VM_DATA_INIT_LEN {len(d_slice)}u",
        fmt_c_array("ti89_io_vm_code", code_bin),
        fmt_c_array("ti89_io_vm_data_init", d_slice),
    ]
    (ROOT / "ti89_io_vm_gen.h").write_text("\n".join(out) + "\n")
    for ext in (".code.bin", ".data.bin"):
        p = ROOT / f"ti89_io_vm_gen{ext}"
        if p.exists():
            p.unlink()
    print(f"Generated ti89_io_vm_gen.h: code={len(code_bin)} B, data={len(data_bin)} B")

def main():
    build_vm_header()
    os_rom = build_open_ti89_os()
    os_hdr = "\n".join([
        "/* Auto-generated by tools/gen_ti89_assets.py — do not edit. */",
        "#pragma once",
        "#ifdef __AVR__",
        "#include <avr/pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#endif",
        "#include <stdint.h>",
        f"#define TI89_OPEN_OS_SIZE {len(os_rom)}u",
        fmt_c_array("ti89_open_os", os_rom),
    ]) + "\n"
    (ROOT / "ti89_os_gen.h").write_text(os_hdr)
    print(f"Generated ti89_os_gen.h: {len(os_rom)} B")

    def_dir = ROOT / "default"
    for fname, blob in [
        ("PHNX89.89Z",  build_phoenix89()),
        ("MARIO89.89Z", build_mario89()),
        ("DUEL89.89Z",  build_duel89()),
    ]:
        (def_dir / fname).write_bytes(blob)
        print(f"Generated default/{fname}: {len(blob)} B")

if __name__ == "__main__":
    main()
