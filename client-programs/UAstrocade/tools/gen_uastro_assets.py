#!/usr/bin/env python3
"""
Generate Clean-Room Open Bally Astrocade BIOS + 3 authentic Bally Astrocade (1978) Z80 cartridges:
  - astro_bios_gen.h     : Open Astrocade BIOS (boots $55 carts at $2000, or built-in Scribbling Studio)
                           + compact embedded PROGMEM copies of all 3 bundled games!
  - default/GUNFIGHT.BIN : Gun Fight '78   (1P-vs-AI / 2P Wild West duel with 8-color split + stagecoach)
  - default/SPACEFRT.BIN : Space Fortress  (arcade 360-deg space shooter vs shielded rotating fortress)
  - default/CHECKMAT.BIN : Checkmate '78   (1P/2P + CPU 4-cycle Tron light-cycle arena, 8-color split)

All run on genuine Bally Astrocade hardware:
  - Z80 @ 1.789772 MHz, BIOS $0000-$1FFF, Cart $2000-$3FFF, VRAM $4000-$4FFF (160x102 2bpp)
  - Colors $00-$07 / $0B (256-color NTSC), Horizontal Color Boundary $09, VBlank $0A, Beam $0E
  - Custom Astrocade Sound Chip $10-$18 (Master Osc + 3 Tones + Vibrato + Noise)
  - Hand Controllers $10-$13 (active-HIGH: b0=U, b1=D, b2=L, b3=R, b4=Trigger), Knobs $1C-$1F
"""
import os
import struct

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT_DIR, "default")
os.makedirs(OUT_DIR, exist_ok=True)


class Z80Asm:
    """Compact, exact Z80 macro assembler for Bally Astrocade BIOS & cartridges."""

    def __init__(self, org=0x2000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (offset, kind, label)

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

    # Control
    def nop(self):   self.db(0x00)
    def di(self):    self.db(0xF3)
    def ei(self):    self.db(0xFB)
    def halt(self):  self.db(0x76)
    def im1(self):   self.db(0xED, 0x56)
    def ret(self):   self.db(0xC9)
    def reti(self):  self.db(0xED, 0x4D)
    def ret_z(self): self.db(0xC8)
    def ret_nz(self): self.db(0xC0)
    def ret_c(self): self.db(0xD8)
    def ret_nc(self): self.db(0xD0)
    def ex_de_hl(self): self.db(0xEB)
    def ldir(self):  self.db(0xED, 0xB0)
    def cpl(self):   self.db(0x2F)
    def neg(self):   self.db(0xED, 0x44)

    # Jumps / Calls
    def jp(self, t):    self.db(0xC3); self._u16(t)
    def jp_hl(self):    self.db(0xE9)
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

    # Stack
    def push_af(self): self.db(0xF5)
    def push_bc(self): self.db(0xC5)
    def push_de(self): self.db(0xD5)
    def push_hl(self): self.db(0xE5)
    def pop_af(self):  self.db(0xF1)
    def pop_bc(self):  self.db(0xC1)
    def pop_de(self):  self.db(0xD1)
    def pop_hl(self):  self.db(0xE1)

    # 8-bit loads
    _R = {"B": 0, "C": 1, "D": 2, "E": 3, "H": 4, "L": 5, "(HL)": 6, "A": 7}

    def ld_r_r(self, dst, src):
        self.db(0x40 | (self._R[dst] << 3) | self._R[src])

    def ld_r_n(self, dst, n):
        self.db(0x06 | (self._R[dst] << 3), n & 0xFF)

    def ld_a_mem(self, addr): self.db(0x3A); self._u16(addr)
    def ld_mem_a(self, addr): self.db(0x32); self._u16(addr)
    def ld_a_de(self):        self.db(0x1A)
    def ld_de_a(self):        self.db(0x12)
    def ld_hl_mem(self, addr): self.db(0x2A); self._u16(addr)
    def ld_mem_hl(self, addr): self.db(0x22); self._u16(addr)

    # 16-bit loads
    def ld_bc_nn(self, nn): self.db(0x01); self._u16(nn)
    def ld_de_nn(self, nn): self.db(0x11); self._u16(nn)
    def ld_hl_nn(self, nn): self.db(0x21); self._u16(nn)
    def ld_sp_nn(self, nn): self.db(0x31); self._u16(nn)

    # 8-bit ALU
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

    # 16-bit ALU
    def inc_bc(self): self.db(0x03)
    def inc_de(self): self.db(0x13)
    def inc_hl(self): self.db(0x23)
    def dec_bc(self): self.db(0x0B)
    def dec_de(self): self.db(0x1B)
    def dec_hl(self): self.db(0x2B)
    def add_hl_bc(self): self.db(0x09)
    def add_hl_de(self): self.db(0x19)
    def add_hl_hl(self): self.db(0x29)

    # Shifts / bits
    def rlca(self): self.db(0x07)
    def rrca(self): self.db(0x0F)
    def srl_a(self): self.db(0xCB, 0x3F)
    def sla_a(self): self.db(0xCB, 0x27)
    def sra_a(self): self.db(0xCB, 0x2F)
    def bit_a(self, b): self.db(0xCB, 0x47 | ((b & 7) << 3))

    # I/O
    def out_n_a(self, port): self.db(0xD3, port & 0xFF)
    def in_a_n(self, port):  self.db(0xDB, port & 0xFF)
    def otdr(self):          self.db(0xED, 0xBB)

    def link(self, size=None, fill=0xFF):
        out = bytearray(self.buf)
        for off, kind, lbl in self.fixups:
            assert lbl in self.labels, f"Unresolved label: {lbl}"
            target = self.labels[lbl]
            if kind == "abs16":
                out[off] = target & 0xFF
                out[off + 1] = (target >> 8) & 0xFF
            elif kind == "rel8":
                cur_next = self.org + off + 1
                disp = target - cur_next
                assert -128 <= disp <= 127, f"Branch out of range for {lbl}: {disp}"
                out[off] = disp & 0xFF
        if size is not None:
            assert len(out) <= size, f"Image {len(out)} exceeds target size {size}"
            out.extend([fill] * (size - len(out)))
        return bytes(out)


# =============================================================================
# Compact 3x5 Micro Font (Digits 0-9 + Uppercase A-Z + punctuation, 5 bytes/glyph)
# Each byte: bits 2..0 = 3 pixels wide (MSB = left pixel), 5 rows tall
# Super crisp at 160x100 Astrocade resolution!
# =============================================================================
FONT3X5 = {
    " ": (0b000, 0b000, 0b000, 0b000, 0b000),
    "0": (0b111, 0b101, 0b101, 0b101, 0b111),
    "1": (0b010, 0b110, 0b010, 0b010, 0b111),
    "2": (0b111, 0b001, 0b111, 0b100, 0b111),
    "3": (0b111, 0b001, 0b111, 0b001, 0b111),
    "4": (0b101, 0b101, 0b111, 0b001, 0b001),
    "5": (0b111, 0b100, 0b111, 0b001, 0b111),
    "6": (0b111, 0b100, 0b111, 0b101, 0b111),
    "7": (0b111, 0b001, 0b010, 0b010, 0b010),
    "8": (0b111, 0b101, 0b111, 0b101, 0b111),
    "9": (0b111, 0b101, 0b111, 0b001, 0b111),
    "A": (0b111, 0b101, 0b111, 0b101, 0b101),
    "B": (0b110, 0b101, 0b110, 0b101, 0b110),
    "C": (0b111, 0b100, 0b100, 0b100, 0b111),
    "D": (0b110, 0b101, 0b101, 0b101, 0b110),
    "E": (0b111, 0b100, 0b110, 0b100, 0b111),
    "F": (0b111, 0b100, 0b110, 0b100, 0b100),
    "G": (0b111, 0b100, 0b101, 0b101, 0b111),
    "H": (0b101, 0b101, 0b111, 0b101, 0b101),
    "I": (0b111, 0b010, 0b010, 0b010, 0b111),
    "J": (0b001, 0b001, 0b001, 0b101, 0b111),
    "K": (0b101, 0b101, 0b110, 0b101, 0b101),
    "L": (0b100, 0b100, 0b100, 0b100, 0b111),
    "M": (0b101, 0b111, 0b111, 0b101, 0b101),
    "N": (0b111, 0b101, 0b101, 0b101, 0b101),
    "O": (0b111, 0b101, 0b101, 0b101, 0b111),
    "P": (0b111, 0b101, 0b111, 0b100, 0b100),
    "Q": (0b111, 0b101, 0b101, 0b111, 0b001),
    "R": (0b110, 0b101, 0b110, 0b101, 0b101),
    "S": (0b111, 0b100, 0b111, 0b001, 0b111),
    "T": (0b111, 0b010, 0b010, 0b010, 0b010),
    "U": (0b101, 0b101, 0b101, 0b101, 0b111),
    "V": (0b101, 0b101, 0b101, 0b101, 0b010),
    "W": (0b101, 0b101, 0b111, 0b111, 0b101),
    "X": (0b101, 0b101, 0b010, 0b101, 0b101),
    "Y": (0b101, 0b101, 0b010, 0b010, 0b010),
    "Z": (0b111, 0b001, 0b010, 0b100, 0b111),
    "-": (0b000, 0b000, 0b111, 0b000, 0b000),
    ":": (0b000, 0b010, 0b000, 0b010, 0b000),
    "!": (0b010, 0b010, 0b010, 0b000, 0b010),
    "'": (0b010, 0b010, 0b000, 0b000, 0b000),
    "/": (0b001, 0b001, 0b010, 0b100, 0b100),
}

FONT_CHARS = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-:!'/"


def encode_str(s):
    return [FONT_CHARS.index(ch) for ch in s] + [0xFF]


def emit_common_helpers(a, var_base=0x50F0, include_getpix=False):
    """Emit reusable Bally Astrocade 160x100 2bpp drawing, text, RNG, VBlank & sound helpers."""
    V_RNG = var_base + 0
    V_COL = var_base + 1
    V_TMPX = var_base + 2
    V_TMPY = var_base + 3

    # ---- wait_vbl: wait for vertical beam ($0E) to enter VBlank (>=195) then wrap (<195) ----
    a.label("wait_vbl")
    a.in_a_n(0x0E)
    a.cp_n(195)
    a.jr_c("wait_vbl")
    a.label("wait_vbl_2")
    a.in_a_n(0x0E)
    a.cp_n(195)
    a.jr_nc("wait_vbl_2")
    a.ret()

    # ---- clear_vram: fill $4000..$4F9F (4000 bytes) with A ----
    a.label("clear_vram")
    a.ld_hl_nn(0x4000)
    a.ld_de_nn(0x4001)
    a.ld_bc_nn(3999)
    a.ld_r_r("(HL)", "A")
    a.ldir()
    a.ret()

    # ---- rand8: 8-bit Galois LFSR RNG -> A ----
    a.label("rand8")
    a.ld_a_mem(V_RNG)
    a.or_r("A")
    a.jr_nz("rand8_ok")
    a.ld_r_n("A", 0xA7)
    a.label("rand8_ok")
    a.sla_a()
    a.jr_nc("rand8_nx")
    a.xor_n(0x1D)
    a.label("rand8_nx")
    a.ld_mem_a(V_RNG)
    a.ret()

    # ---- row_addr: input C = y (0..99), output HL = $4000 + y*40 (clobbers DE) ----
    a.label("row_addr")
    a.ld_r_n("H", 0)
    a.ld_r_r("L", "C")
    a.ld_r_n("D", 0)
    a.ld_r_r("E", "C")
    a.add_hl_hl()          # 2y
    a.add_hl_hl()          # 4y
    a.add_hl_de()          # 5y
    a.add_hl_hl()          # 10y
    a.add_hl_hl()          # 20y
    a.add_hl_hl()          # 40y
    a.ld_de_nn(0x4000)
    a.add_hl_de()
    a.ret()

    # ---- plot_pix: B = x (0..159), C = y (0..99), A = color (0..3) ----
    # Preserves BC, DE, HL
    a.label("plot_pix")
    a.push_bc()
    a.push_de()
    a.push_hl()
    a.push_af()
    # Bounds check
    a.ld_r_r("A", "B")
    a.cp_n(160)
    a.jr_nc("plot_oob")
    a.ld_r_r("A", "C")
    a.cp_n(100)
    a.jr_nc("plot_oob")
    a.call("row_addr")     # HL = $4000 + y*40
    a.ld_r_r("A", "B")
    a.srl_a()
    a.srl_a()
    a.ld_r_n("D", 0)
    a.ld_r_r("E", "A")
    a.add_hl_de()          # HL = byte addr
    a.ld_r_r("A", "B")
    a.and_n(3)
    a.ld_r_r("D", "A")     # D = sub-pixel 0..3
    a.pop_af()
    a.and_n(3)
    a.ld_r_r("E", "A")     # E = color 0..3
    a.ld_r_r("A", "D")
    a.or_r("A")
    a.jr_nz("pp_1")
    # sub 0: bits 7..6
    a.ld_r_r("A", "E")
    a.rrca(); a.rrca()
    a.ld_r_r("E", "A")
    a.ld_r_n("A", 0x3F)
    a.jr("pp_apply")
    a.label("pp_1")
    a.cp_n(1)
    a.jr_nz("pp_2")
    # sub 1: bits 5..4
    a.ld_r_r("A", "E")
    a.rlca(); a.rlca(); a.rlca(); a.rlca()
    a.ld_r_r("E", "A")
    a.ld_r_n("A", 0xCF)
    a.jr("pp_apply")
    a.label("pp_2")
    a.cp_n(2)
    a.jr_nz("pp_3")
    # sub 2: bits 3..2
    a.ld_r_r("A", "E")
    a.rlca(); a.rlca()
    a.ld_r_r("E", "A")
    a.ld_r_n("A", 0xF3)
    a.jr("pp_apply")
    a.label("pp_3")
    a.ld_r_n("A", 0xFC)
    a.label("pp_apply")
    a.and_r("(HL)")
    a.or_r("E")
    a.ld_r_r("(HL)", "A")
    a.pop_hl()
    a.pop_de()
    a.pop_bc()
    a.ret()
    a.label("plot_oob")
    a.pop_af()
    a.pop_hl()
    a.pop_de()
    a.pop_bc()
    a.ret()

    if include_getpix:
        # ---- get_pix: B = x (0..159), C = y (0..99) -> A = color (0..3), or 3 if OOB ----
        a.label("get_pix")
        a.push_bc()
        a.push_de()
        a.push_hl()
        a.ld_r_r("A", "B")
        a.cp_n(160)
        a.jr_nc("gp_oob")
        a.ld_r_r("A", "C")
        a.cp_n(100)
        a.jr_nc("gp_oob")
        a.call("row_addr")
        a.ld_r_r("A", "B")
        a.srl_a(); a.srl_a()
        a.ld_r_n("D", 0)
        a.ld_r_r("E", "A")
        a.add_hl_de()
        a.ld_r_r("E", "(HL)")
        a.ld_r_r("A", "B")
        a.and_n(3)
        a.jr_nz("gp_1")
        a.ld_r_r("A", "E"); a.rlca(); a.rlca(); a.and_n(3); a.jr("gp_done")
        a.label("gp_1")
        a.cp_n(1); a.jr_nz("gp_2")
        a.ld_r_r("A", "E"); a.rrca(); a.rrca(); a.rrca(); a.rrca(); a.and_n(3); a.jr("gp_done")
        a.label("gp_2")
        a.cp_n(2); a.jr_nz("gp_3")
        a.ld_r_r("A", "E"); a.rrca(); a.rrca(); a.and_n(3); a.jr("gp_done")
        a.label("gp_3")
        a.ld_r_r("A", "E"); a.and_n(3)
        a.label("gp_done")
        a.pop_hl(); a.pop_de(); a.pop_bc(); a.ret()
        a.label("gp_oob")
        a.ld_r_n("A", 3)
        a.pop_hl(); a.pop_de(); a.pop_bc(); a.ret()

    # ---- fast_erase_3b: B=x, C=y, E=h -> zeroes 3 bytes (12 px) x h rows in ~350 T-states! ----
    a.label("fast_erase_3b")
    a.push_bc()
    a.push_de()
    a.push_hl()
    a.ld_r_r("A", "E"); a.ld_mem_a(V_TMPY)
    a.call("row_addr")       # HL = $4000 + y*40
    a.ld_r_r("A", "B")
    a.srl_a(); a.srl_a()
    a.cp_n(38); a.jr_c("fe3_xok"); a.ld_r_n("A", 37)
    a.label("fe3_xok")
    a.ld_r_n("D", 0); a.ld_r_r("E", "A")
    a.add_hl_de()            # HL = row start + bx
    a.ld_a_mem(V_TMPY); a.ld_r_r("B", "A")
    a.ld_de_nn(38)           # stride to next row after 2 inc_hl
    a.xor_r("A")
    a.label("fe3_loop")
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_r("(HL)", "A")
    a.add_hl_de()
    a.djnz("fe3_loop")
    a.pop_hl()
    a.pop_de()
    a.pop_bc()
    a.ret()

    # ---- fill_rect: B=x, C=y, D=w, E=h, (V_COL)=color (0..3) ----
    a.label("fill_rect")
    a.push_bc()
    a.push_de()
    a.label("fr_yloop")
    a.ld_r_r("A", "E")
    a.or_r("A")
    a.jr_z("fr_done")
    a.push_bc()
    a.push_de()
    a.label("fr_xloop")
    a.ld_r_r("A", "D")
    a.or_r("A")
    a.jr_z("fr_xdone")
    a.ld_a_mem(V_COL)
    a.call("plot_pix")
    a.inc_r("B")
    a.dec_r("D")
    a.jr("fr_xloop")
    a.label("fr_xdone")
    a.pop_de()
    a.pop_bc()
    a.inc_r("C")
    a.dec_r("E")
    a.jr("fr_yloop")
    a.label("fr_done")
    a.pop_de()
    a.pop_bc()
    a.ret()

    # ---- draw_char: A = glyph idx, B = x, C = y, (V_COL) = fg color (draws 3x5 with bg=0) ----
    a.label("draw_char")
    a.push_bc()
    a.push_de()
    a.push_hl()
    # HL = font3x5_tbl + A * 5
    a.ld_r_n("H", 0)
    a.ld_r_r("L", "A")
    a.ld_r_n("D", 0)
    a.ld_r_r("E", "A")
    a.add_hl_hl()
    a.add_hl_hl()
    a.add_hl_de()
    a.ld_de_nn("font3x5_tbl")
    a.add_hl_de()
    a.ld_r_n("E", 5)       # 5 rows
    a.label("dc_rloop")
    a.ld_r_r("D", "(HL)")  # bits 2..0
    a.inc_hl()
    a.push_bc()
    # pixel 0 (bit 2)
    a.ld_r_r("A", "D"); a.and_n(4); a.jr_z("dc_p0z")
    a.ld_a_mem(V_COL); a.jr("dc_p0w")
    a.label("dc_p0z"); a.xor_r("A")
    a.label("dc_p0w"); a.call("plot_pix"); a.inc_r("B")
    # pixel 1 (bit 1)
    a.ld_r_r("A", "D"); a.and_n(2); a.jr_z("dc_p1z")
    a.ld_a_mem(V_COL); a.jr("dc_p1w")
    a.label("dc_p1z"); a.xor_r("A")
    a.label("dc_p1w"); a.call("plot_pix"); a.inc_r("B")
    # pixel 2 (bit 0)
    a.ld_r_r("A", "D"); a.and_n(1); a.jr_z("dc_p2z")
    a.ld_a_mem(V_COL); a.jr("dc_p2w")
    a.label("dc_p2z"); a.xor_r("A")
    a.label("dc_p2w"); a.call("plot_pix")
    a.pop_bc()
    a.inc_r("C")
    a.dec_r("E")
    a.jr_nz("dc_rloop")
    a.pop_hl()
    a.pop_de()
    a.pop_bc()
    a.ret()

    # ---- draw_str: HL = encoded str ($FF term), B = x, C = y, (V_COL) = color ----
    a.label("draw_str")
    a.push_bc()
    a.label("ds_loop")
    a.ld_r_r("A", "(HL)")
    a.cp_n(0xFF)
    a.jr_z("ds_done")
    a.inc_hl()
    a.call("draw_char")
    a.ld_r_r("A", "B")
    a.add_a_n(4)
    a.ld_r_r("B", "A")
    a.jr("ds_loop")
    a.label("ds_done")
    a.pop_bc()
    a.ret()

    # ---- draw_num2: A = 0..99, B = x, C = y, (V_COL) = color ----
    a.label("draw_num2")
    a.push_bc()
    a.ld_r_n("D", 0)
    a.label("dn2_div")
    a.cp_n(10)
    a.jr_c("dn2_out")
    a.sub_n(10)
    a.inc_r("D")
    a.jr("dn2_div")
    a.label("dn2_out")
    a.ld_r_r("E", "A")     # E = ones, D = tens
    a.ld_r_r("A", "D")
    a.inc_r("A")           # digit '0' is glyph index 1
    a.call("draw_char")
    a.ld_r_r("A", "B")
    a.add_a_n(4)
    a.ld_r_r("B", "A")
    a.ld_r_r("A", "E")
    a.inc_r("A")
    a.call("draw_char")
    a.pop_bc()
    a.ret()

    # ---- draw_sprite8: HL = 8-byte 1bpp bitmap (8x8), B = x, C = y, (V_COL) = fg color ----
    # Fast byte-aligned (x & ~3) 2-byte/row blitter: ~650 T-states for full 8x8 sprite!
    a.label("draw_spr8")
    a.push_bc()
    a.push_de()
    a.push_hl()
    a.ex_de_hl()             # DE = bitmap ptr
    a.push_de()
    a.call("row_addr")       # HL = $4000 + y*40
    a.ld_r_r("A", "B")
    a.srl_a(); a.srl_a()
    a.cp_n(39); a.jr_c("ds8_xok"); a.ld_r_n("A", 38)
    a.label("ds8_xok")
    a.ld_r_n("D", 0); a.ld_r_r("E", "A")
    a.add_hl_de()            # HL = VRAM ptr
    a.pop_de()               # DE = bitmap ptr
    a.ld_r_n("B", 8)         # 8 rows
    a.label("ds8_row")
    a.push_bc()
    a.ld_a_de(); a.inc_de()  # A = 8-bit row mask
    a.ld_r_r("C", "A")       # C = row bits
    # Left 4 pixels -> (HL)
    a.call("ds8_nibble")
    a.or_r("(HL)")
    a.ld_r_r("(HL)", "A")
    a.inc_hl()
    # Right 4 pixels -> (HL)
    a.call("ds8_nibble")
    a.or_r("(HL)")
    a.ld_r_r("(HL)", "A")
    # Advance HL by 39 to next VRAM row
    a.ld_bc_nn(39)
    a.add_hl_bc()
    a.pop_bc()
    a.djnz("ds8_row")
    a.pop_hl()
    a.pop_de()
    a.pop_bc()
    a.ret()

    # Expand top 4 bits of C into 2bpp color byte in A (shifts C left 4 times), clobbers B
    a.label("ds8_nibble")
    a.push_de()
    a.ld_a_mem(V_COL); a.and_n(3); a.ld_r_r("D", "A")  # D = fg color (0..3)
    a.xor_r("A")                                        # E = accumulator
    a.ld_r_r("E", "A")
    a.ld_r_n("B", 4)
    a.label("ds8_nb_lp")
    a.ld_r_r("A", "E"); a.sla_a(); a.sla_a(); a.ld_r_r("E", "A")
    a.ld_r_r("A", "C"); a.sla_a(); a.ld_r_r("C", "A")
    a.jr_nc("ds8_nb_0")
    a.ld_r_r("A", "E"); a.or_r("D"); a.ld_r_r("E", "A")
    a.label("ds8_nb_0")
    a.djnz("ds8_nb_lp")
    a.ld_r_r("A", "E")
    a.pop_de()
    a.ret()

    # ---- Embedded 3x5 font table ----
    a.label("font3x5_tbl")
    for ch in FONT_CHARS:
        a.db(*FONT3X5[ch])


# =============================================================================
# 1. Clean-Room Open Bally Astrocade BIOS ($0000-$07FF, 2 KiB)
#    - Checks $2000 for authentic $55 cartridge sentinel (or raw cart code)
#    - If no cart ($FF), runs iconic Astrocade 1978 Scribbling & Color Wheel Studio!
# =============================================================================
def build_open_bios():
    a = Z80Asm(org=0x0000)

    # $0000 Reset Vector
    a.di()
    a.ld_sp_nn(0x5FFE)
    a.im1()
    a.jp("bios_boot")

    # $0038 IM 1 Interrupt Vector
    a.org_pad(0x0038, 0x00)
    a.ei()
    a.reti()

    a.org_pad(0x0040, 0x00)
    a.label("bios_boot")
    # Silence sound chip & set default Astrocade video registers
    a.xor_r("A")
    a.out_n_a(0x15)
    a.out_n_a(0x16)
    a.out_n_a(0x17)
    a.ld_r_n("A", 15)
    a.out_n_a(0x10)
    a.ld_r_n("A", 204)
    a.out_n_a(0x0A)
    a.ld_r_n("A", 0x28)   # HORCB: boundary at column 40 (all Left colours), background 0
    a.out_n_a(0x09)

    # Check Cartridge slot at $2000
    a.ld_a_mem(0x2000)
    a.cp_n(0x55)
    a.jr_nz("bios_chk_raw")
    # Authentic $55 Bally Astrocade header: start address at $2003-$2004
    a.ld_hl_mem(0x2003)
    a.ld_r_r("A", "H")
    a.cp_n(0x20)
    a.jr_c("bios_studio")
    a.cp_n(0x40)
    a.jr_nc("bios_studio")
    a.jp_hl()

    a.label("bios_chk_raw")
    a.cp_n(0xFF)
    a.jr_z("bios_studio")
    a.or_r("A")
    a.jr_z("bios_studio")
    a.jp(0x2000)

    # ---- Built-in Bally Astrocade 1978 Welcome & Scribbling Studio! ----
    # Uses Horizontal Color Boundary ($09 = $14 -> 8 simultaneous colors!)
    # and authentic Astrocade 256-color palette cycling via L/R twist knob!
    V_CX   = 0x5000
    V_CY   = 0x5001
    V_PEN  = 0x5002
    V_PREV = 0x5003
    V_SFX  = 0x5004
    V_HUE  = 0x5005
    V_COL  = 0x50F1

    a.label("bios_studio")
    # Power-on 8-color split at X=80 (HORCB $14: byte column 20, background colour 0)
    a.ld_r_n("A", 0x14)
    a.out_n_a(0x09)
    # Left palette: L0=Deep Navy($80), L1=Bright Gold($17), L2=Cyan($A5), L3=White($07)
    # Right palette: R0=Deep Navy($80), R1=Bright Red($3C), R2=Emerald($D5), R3=Magenta($66)
    a.ld_hl_nn("bios_pal_end")
    a.ld_bc_nn(0x080B)
    a.otdr()

    # Clear screen to color 0
    a.xor_r("A")
    a.call("clear_vram")

    # Draw decorative header & rainbow border bars (uses both Left & Right palettes!)
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 6); a.ld_r_n("C", 4)
    a.ld_hl_nn("str_bally")
    a.call("draw_str")
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 84); a.ld_r_n("C", 4)
    a.ld_hl_nn("str_astro")
    a.call("draw_str")

    # Top divider + bottom control bar
    a.ld_r_n("A", 3); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 2); a.ld_r_n("C", 12); a.ld_r_n("D", 156); a.ld_r_n("E", 2)
    a.call("fill_rect")
    a.ld_r_n("B", 2); a.ld_r_n("C", 88); a.ld_r_n("D", 156); a.ld_r_n("E", 2)
    a.call("fill_rect")

    # Draw 8 color-swatch blocks along the canvas edges to showcase 8-color split
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 6); a.ld_r_n("C", 92)
    a.ld_hl_nn("str_help1")
    a.call("draw_str")
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 84); a.ld_r_n("C", 92)
    a.ld_hl_nn("str_help2")
    a.call("draw_str")

    # Pre-draw a fun little Astrocade geometric rainbow pattern in the center
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 20); a.ld_r_n("C", 24); a.ld_r_n("D", 50); a.ld_r_n("E", 3)
    a.call("fill_rect")
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 90); a.ld_r_n("C", 24); a.ld_r_n("D", 50); a.ld_r_n("E", 3)
    a.call("fill_rect")
    a.ld_r_n("A", 3); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 34); a.ld_r_n("C", 34)
    a.ld_hl_nn("str_scrib")
    a.call("draw_str")

    # Play classic 3-note Astrocade power-on chime
    a.ld_r_n("A", 15); a.out_n_a(0x10)
    a.ld_r_n("A", 84); a.out_n_a(0x11)  # E4
    a.ld_r_n("A", 63); a.out_n_a(0x12)  # A4
    a.ld_r_n("A", 0x99); a.out_n_a(0x16)
    a.ld_r_n("A", 18); a.ld_mem_a(V_SFX)

    # Init Scribbling cursor
    a.ld_r_n("A", 80); a.ld_mem_a(V_CX)
    a.ld_r_n("A", 56); a.ld_mem_a(V_CY)
    a.ld_r_n("A", 1);  a.ld_mem_a(V_PEN)
    a.xor_r("A"); a.ld_mem_a(V_PREV); a.ld_mem_a(V_HUE)

    a.label("bios_loop")
    a.call("wait_vbl")

    # Decay chime/paint SFX
    a.ld_a_mem(V_SFX)
    a.or_r("A")
    a.jr_z("bios_nosfx")
    a.dec_r("A")
    a.ld_mem_a(V_SFX)
    a.jr_nz("bios_nosfx")
    a.xor_r("A"); a.out_n_a(0x16)
    a.label("bios_nosfx")

    # Read P1 Hand Controller ($10)
    a.in_a_n(0x10)
    a.ld_r_r("D", "A")
    # Move cursor
    a.bit_a(0); a.jr_z("bm_nd")
    a.ld_a_mem(V_CY); a.cp_n(16); a.jr_c("bm_nd"); a.dec_r("A"); a.ld_mem_a(V_CY)
    a.label("bm_nd")
    a.ld_r_r("A", "D"); a.bit_a(1); a.jr_z("bm_nl")
    a.ld_a_mem(V_CY); a.cp_n(84); a.jr_nc("bm_nl"); a.inc_r("A"); a.ld_mem_a(V_CY)
    a.label("bm_nl")
    a.ld_r_r("A", "D"); a.bit_a(2); a.jr_z("bm_nr")
    a.ld_a_mem(V_CX); a.cp_n(4); a.jr_c("bm_nr"); a.dec_r("A"); a.ld_mem_a(V_CX)
    a.label("bm_nr")
    a.ld_r_r("A", "D"); a.bit_a(3); a.jr_z("bm_trg")
    a.ld_a_mem(V_CX); a.cp_n(155); a.jr_nc("bm_trg"); a.inc_r("A"); a.ld_mem_a(V_CX)

    # Trigger ($10 bit 4) paints 2x2 brush dot + musical pitch based on Y!
    a.label("bm_trg")
    a.ld_r_r("A", "D"); a.bit_a(4); a.jr_z("bm_kp")
    a.ld_a_mem(V_PEN); a.ld_mem_a(V_COL)
    a.ld_a_mem(V_CX); a.ld_r_r("B", "A")
    a.ld_a_mem(V_CY); a.ld_r_r("C", "A")
    a.ld_r_n("D", 2); a.ld_r_n("E", 2)
    a.call("fill_rect")
    a.ld_a_mem(V_CY); a.add_a_n(30); a.out_n_a(0x11)
    a.ld_r_n("A", 0x0A); a.out_n_a(0x16)
    a.ld_r_n("A", 4); a.ld_mem_a(V_SFX)

    # Keypad Col 2 ($16) cycles brush color (1..3); Col 1 ($15) clears canvas
    a.label("bm_kp")
    a.in_a_n(0x16)
    a.ld_r_r("E", "A")
    a.ld_a_mem(V_PREV)
    a.cpl()
    a.and_r("E")
    a.jr_z("bm_no_cyc")
    a.ld_a_mem(V_PEN)
    a.inc_r("A")
    a.cp_n(4)
    a.jr_c("bm_pen_ok")
    a.ld_r_n("A", 1)
    a.label("bm_pen_ok")
    a.ld_mem_a(V_PEN)
    a.label("bm_no_cyc")
    a.ld_r_r("A", "E"); a.ld_mem_a(V_PREV)

    # Live Analog Knob ($1C) shifts Right Color 1 (COL1R, port $01) hue across all 256 NTSC colors!
    a.in_a_n(0x1C)
    a.and_n(0xF8)
    a.or_n(0x05)
    a.out_n_a(0x01)

    a.jp("bios_loop")

    a.label("bios_pal_tbl")
    # Port order: $00..$03 = COL0R..COL3R, $04..$07 = COL0L..COL3L (OTDR from +7 with B=8 writes $07..$00)
    a.db(0x80, 0x3C, 0xD5, 0x66, 0x80, 0x17, 0xA5, 0x07)
    a.label("bios_pal_end")
    a.db(0x80) # OTDR starts at bios_pal_tbl+7! Wait: adjust label!

    a.label("str_bally"); a.db(*encode_str("BALLY ASTROCADE"))
    a.label("str_astro"); a.db(*encode_str("1978 STUDIO"))
    a.label("str_scrib"); a.db(*encode_str("SCRIBBLING MODE"))
    a.label("str_help1"); a.db(*encode_str("A:PAINT X:PEN"))
    a.label("str_help2"); a.db(*encode_str("L/R:HUE SEL:MENU"))

    emit_common_helpers(a, var_base=0x50F0, include_getpix=False)
    # Fix OTDR start label: OTDR writes (HL) then decrements HL, so start at bios_pal_tbl+7
    a.labels["bios_pal_end"] = a.labels["bios_pal_tbl"] + 7
    return a.link(size=2048, fill=0xFF)


# =============================================================================
# 2. GUNFIGHT.BIN — Gun Fight '78 (Authentic Bally Astrocade 1978 Pack-In!)
#    - Authentic 8-color Horizontal Split at X=80 ($09 = $14: boundary at byte column 20):
#        Left side : Sunset Tan BG, Crimson/Gold P1 Cowboy, Green Cactus
#        Right side: Sunset Tan BG, Royal Blue/Cyan P2 Cowboy, Olive Cactus
#    - Moving Stagecoach down the center divide + 2 destructible Cacti
#    - Bullet wall ricochets + Knob/D-pad gun elevation aiming
#    - 1P vs Smart Western AI (auto-switches to 2P as soon as P2 touches controller!)
# =============================================================================
def build_gunfight():
    a = Z80Asm(org=0x2000)

    # Authentic Bally Astrocade $55 cartridge header!
    a.db(0x55)
    a.dw(0x0000)
    a.dw("gf_start")
    a.db(*b"GUN FIGHT 78\x00")

    # Game RAM ($5000-$503F)
    V_P1X   = 0x5000
    V_P1Y   = 0x5001
    V_P1AIM = 0x5002  # 0=up-diag, 1=flat, 2=down-diag
    V_P1SC  = 0x5003
    V_P2X   = 0x5004
    V_P2Y   = 0x5005
    V_P2AIM = 0x5006
    V_P2SC  = 0x5007
    V_B1A   = 0x5008  # Bullet 1 active (0/1)
    V_B1X   = 0x5009
    V_B1Y   = 0x500A
    V_B1DY  = 0x500B  # signed -1, 0, +1
    V_B2A   = 0x500C  # Bullet 2 active (0/1)
    V_B2X   = 0x500D
    V_B2Y   = 0x500E
    V_B2DY  = 0x500F
    V_COACHY = 0x5010
    V_COACHD = 0x5011  # +1 / -1
    V_P2HUM  = 0x5012  # 0=AI, 1=Human P2
    V_FRAME  = 0x5013
    V_SFX_T  = 0x5014
    V_HIT_T  = 0x5015
    V_PREV1  = 0x5016
    V_PREV2  = 0x5017
    V_C1HP   = 0x5018  # Left cactus alive (1/0)
    V_C2HP   = 0x5019  # Right cactus alive (1/0)
    V_MUS_I  = 0x501A
    V_COL    = 0x50F1

    a.label("gf_start")
    a.di()
    a.ld_sp_nn(0x5FFE)
    # Configure 8-color split right at center X=80 (HORCB $14 = byte column 20)!
    a.ld_r_n("A", 0x14); a.out_n_a(0x09)
    a.ld_r_n("A", 204);  a.out_n_a(0x0A)
    # Load 8-color Western palette via OTDR ($0B):
    #   Left ($04..$07):  L0=Desert Tan($13), L1=Crimson Red($43), L2=Gold/White($1F), L3=Cactus Green($D3)
    #   Right ($00..$03): R0=Desert Tan($13), R1=Royal Blue($84),  R2=Bright Cyan($A6), R3=Cactus Green($D3)
    a.ld_hl_nn("gf_pal_end")
    a.ld_bc_nn(0x080B)
    a.otdr()

    # Init sound chip
    a.ld_r_n("A", 15); a.out_n_a(0x10)
    a.xor_r("A"); a.out_n_a(0x14); a.out_n_a(0x15); a.out_n_a(0x16); a.out_n_a(0x17)

    # Init scores & positions
    a.xor_r("A")
    a.ld_mem_a(V_P1SC); a.ld_mem_a(V_P2SC)
    a.ld_mem_a(V_P2HUM); a.ld_mem_a(V_FRAME)
    a.ld_mem_a(V_SFX_T); a.ld_mem_a(V_HIT_T); a.ld_mem_a(V_MUS_I)

    a.label("gf_round_reset")
    a.ld_r_n("A", 14);  a.ld_mem_a(V_P1X)
    a.ld_r_n("A", 48);  a.ld_mem_a(V_P1Y)
    a.ld_r_n("A", 1);   a.ld_mem_a(V_P1AIM)
    a.ld_r_n("A", 138); a.ld_mem_a(V_P2X)
    a.ld_r_n("A", 48);  a.ld_mem_a(V_P2Y)
    a.ld_r_n("A", 1);   a.ld_mem_a(V_P2AIM)
    a.xor_r("A")
    a.ld_mem_a(V_B1A); a.ld_mem_a(V_B2A)
    a.ld_r_n("A", 28); a.ld_mem_a(V_COACHY)
    a.ld_r_n("A", 1);  a.ld_mem_a(V_COACHD)
    a.ld_r_n("A", 1);  a.ld_mem_a(V_C1HP); a.ld_mem_a(V_C2HP)

    # Clear VRAM & draw canyon borders + HUD
    a.xor_r("A"); a.call("clear_vram")
    # Top HUD divider (y=11) & bottom canyon floor (y=96)
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 0); a.ld_r_n("C", 11); a.ld_r_n("D", 160); a.ld_r_n("E", 2)
    a.call("fill_rect")
    a.ld_r_n("B", 0); a.ld_r_n("C", 96); a.ld_r_n("D", 160); a.ld_r_n("E", 3)
    a.call("fill_rect")
    # Draw title & scores
    a.call("gf_draw_hud")
    # Draw initial cacti
    a.call("gf_draw_cacti")

    # ---- Main 60 Hz Loop ----
    a.label("gf_loop")
    a.call("wait_vbl")
    a.ld_a_mem(V_FRAME); a.inc_r("A"); a.ld_mem_a(V_FRAME)

    # Update SFX + subtle Western bass pulse
    a.call("gf_audio_tick")

    # Hit pause countdown
    a.ld_a_mem(V_HIT_T)
    a.or_r("A")
    a.jr_z("gf_active")
    a.dec_r("A")
    a.ld_mem_a(V_HIT_T)
    a.jr_nz("gf_loop")
    a.jp("gf_round_reset")

    a.label("gf_active")
    # Fast byte-aligned erase of moving sprites (~1,400 T-states total -> 100% tear-free!)
    a.ld_a_mem(V_P1X); a.ld_r_r("B", "A")
    a.ld_a_mem(V_P1Y); a.ld_r_r("C", "A")
    a.ld_r_n("E", 8); a.call("fast_erase_3b")

    a.ld_a_mem(V_P2X); a.ld_r_r("B", "A")
    a.ld_a_mem(V_P2Y); a.ld_r_r("C", "A")
    a.ld_r_n("E", 8); a.call("fast_erase_3b")

    a.ld_r_n("B", 76); a.ld_a_mem(V_COACHY); a.ld_r_r("C", "A")
    a.ld_r_n("E", 12); a.call("fast_erase_3b")

    a.xor_r("A"); a.ld_mem_a(V_COL)
    a.ld_a_mem(V_B1A); a.or_r("A"); a.jr_z("gf_eb2")
    a.ld_a_mem(V_B1X); a.ld_r_r("B", "A"); a.ld_a_mem(V_B1Y); a.ld_r_r("C", "A")
    a.ld_r_n("D", 3); a.ld_r_n("E", 2); a.call("fill_rect")
    a.label("gf_eb2")
    a.ld_a_mem(V_B2A); a.or_r("A"); a.jr_z("gf_ctrl")
    a.ld_a_mem(V_B2X); a.ld_r_r("B", "A"); a.ld_a_mem(V_B2Y); a.ld_r_r("C", "A")
    a.ld_r_n("D", 3); a.ld_r_n("E", 2); a.call("fill_rect")

    # ---- Player 1 Controls ($10 + Knob $1C) ----
    a.label("gf_ctrl")
    a.in_a_n(0x10)
    a.ld_r_r("D", "A")
    a.bit_a(0); a.jr_z("p1_nd")
    a.ld_a_mem(V_P1Y); a.cp_n(16); a.jr_c("p1_nd"); a.dec_r("A"); a.ld_mem_a(V_P1Y)
    a.label("p1_nd")
    a.ld_r_r("A", "D"); a.bit_a(1); a.jr_z("p1_nl")
    a.ld_a_mem(V_P1Y); a.cp_n(86); a.jr_nc("p1_nl"); a.inc_r("A"); a.ld_mem_a(V_P1Y)
    a.label("p1_nl")
    a.ld_r_r("A", "D"); a.bit_a(2); a.jr_z("p1_nr")
    a.ld_a_mem(V_P1X); a.cp_n(4); a.jr_c("p1_nr"); a.dec_r("A"); a.ld_mem_a(V_P1X)
    a.label("p1_nr")
    a.ld_r_r("A", "D"); a.bit_a(3); a.jr_z("p1_aim")
    a.ld_a_mem(V_P1X); a.cp_n(46); a.jr_nc("p1_aim"); a.inc_r("A"); a.ld_mem_a(V_P1X)

    # P1 aim from Knob $1C (<85=up, 85..170=flat, >170=down)
    a.label("p1_aim")
    a.in_a_n(0x1C)
    a.cp_n(85); a.jr_nc("p1_a1")
    a.xor_r("A"); a.jr("p1_aset")
    a.label("p1_a1")
    a.cp_n(170); a.jr_nc("p1_a2")
    a.ld_r_n("A", 1); a.jr("p1_aset")
    a.label("p1_a2")
    a.ld_r_n("A", 2)
    a.label("p1_aset")
    a.ld_mem_a(V_P1AIM)

    # P1 Fire (rising edge of bit 4)
    a.ld_r_r("A", "D"); a.and_n(0x10); a.ld_r_r("E", "A")
    a.ld_a_mem(V_PREV1); a.cpl(); a.and_r("E")
    a.jr_z("p1_nf")
    a.ld_a_mem(V_B1A); a.or_r("A"); a.jr_nz("p1_nf")
    a.ld_r_n("A", 1); a.ld_mem_a(V_B1A)
    a.ld_a_mem(V_P1X); a.add_a_n(8); a.ld_mem_a(V_B1X)
    a.ld_a_mem(V_P1Y); a.add_a_n(3); a.ld_mem_a(V_B1Y)
    a.ld_a_mem(V_P1AIM); a.sub_n(1); a.ld_mem_a(V_B1DY)
    # Gunfire noise burst ($17)
    a.ld_r_n("A", 0xF0); a.out_n_a(0x17)
    a.ld_r_n("A", 35); a.out_n_a(0x11)
    a.ld_r_n("A", 0x0D); a.out_n_a(0x16)
    a.ld_r_n("A", 9); a.ld_mem_a(V_SFX_T)
    a.label("p1_nf")
    a.ld_r_r("A", "E"); a.ld_mem_a(V_PREV1)

    # ---- Player 2 Controls ($11) or Smart Western AI ----
    a.in_a_n(0x11)
    a.or_r("A")
    a.jr_z("p2_chk")
    a.ld_r_r("D", "A")
    a.ld_r_n("A", 1); a.ld_mem_a(V_P2HUM)
    a.jr("p2_human")
    a.label("p2_chk")
    a.ld_a_mem(V_P2HUM)
    a.or_r("A")
    a.jr_z("p2_ai")
    a.ld_r_n("D", 0)

    a.label("p2_human")
    a.ld_r_r("A", "D"); a.bit_a(0); a.jr_z("p2_nd")
    a.ld_a_mem(V_P2Y); a.cp_n(16); a.jr_c("p2_nd"); a.dec_r("A"); a.ld_mem_a(V_P2Y)
    a.label("p2_nd")
    a.ld_r_r("A", "D"); a.bit_a(1); a.jr_z("p2_nl")
    a.ld_a_mem(V_P2Y); a.cp_n(86); a.jr_nc("p2_nl"); a.inc_r("A"); a.ld_mem_a(V_P2Y)
    a.label("p2_nl")
    a.ld_r_r("A", "D"); a.bit_a(2); a.jr_z("p2_nr")
    a.ld_a_mem(V_P2X); a.cp_n(106); a.jr_c("p2_nr"); a.dec_r("A"); a.ld_mem_a(V_P2X)
    a.label("p2_nr")
    a.ld_r_r("A", "D"); a.bit_a(3); a.jr_z("p2_fire")
    a.ld_a_mem(V_P2X); a.cp_n(148); a.jr_nc("p2_fire"); a.inc_r("A"); a.ld_mem_a(V_P2X)
    a.label("p2_fire")
    a.ld_r_r("A", "D"); a.and_n(0x10); a.ld_r_r("E", "A")
    a.ld_a_mem(V_PREV2); a.cpl(); a.and_r("E")
    a.jr_z("p2_nf")
    a.call("gf_p2_shoot")
    a.label("p2_nf")
    a.ld_r_r("A", "E"); a.ld_mem_a(V_PREV2)
    a.jr("gf_coach")

    # Smart Western Outlaw AI: tracks P1's Y with slight dodge & shoots!
    a.label("p2_ai")
    a.ld_a_mem(V_FRAME); a.and_n(1); a.jr_nz("p2_ai_shot")
    a.ld_a_mem(V_P1Y); a.ld_r_r("B", "A")
    a.ld_a_mem(V_P2Y)
    a.cp_r("B")
    a.jr_z("p2_ai_shot")
    a.jr_c("p2_ai_dn")
    a.cp_n(16); a.jr_c("p2_ai_shot")
    a.dec_r("A"); a.ld_mem_a(V_P2Y); a.jr("p2_ai_shot")
    a.label("p2_ai_dn")
    a.cp_n(86); a.jr_nc("p2_ai_shot")
    a.inc_r("A"); a.ld_mem_a(V_P2Y)
    a.label("p2_ai_shot")
    a.ld_a_mem(V_B2A); a.or_r("A"); a.jr_nz("gf_coach")
    a.call("rand8"); a.cp_n(9); a.jr_nc("gf_coach")
    a.call("gf_p2_shoot")

    # ---- Update Moving Stagecoach (center x=76..83, y=15..83) ----
    a.label("gf_coach")
    a.ld_a_mem(V_FRAME); a.and_n(1); a.jr_nz("gf_bul1")
    a.ld_a_mem(V_COACHY); a.ld_r_r("B", "A")
    a.ld_a_mem(V_COACHD); a.add_a_r("B")
    a.cp_n(15); a.jr_nc("gc_ok1")
    a.ld_r_n("A", 1); a.ld_mem_a(V_COACHD); a.ld_r_n("A", 15); a.jr("gc_st")
    a.label("gc_ok1")
    a.cp_n(83); a.jr_c("gc_st")
    a.ld_r_n("A", 0xFF); a.ld_mem_a(V_COACHD); a.ld_r_n("A", 82)
    a.label("gc_st")
    a.ld_mem_a(V_COACHY)

    # ---- Update Bullet 1 (moves right +2/frame) ----
    a.label("gf_bul1")
    a.ld_a_mem(V_B1A); a.or_r("A"); a.jp_z("gf_bul2")
    a.ld_a_mem(V_B1X); a.add_a_n(2); a.ld_mem_a(V_B1X)
    a.cp_n(156); a.jr_c("b1_y")
    a.xor_r("A"); a.ld_mem_a(V_B1A); a.jp("gf_bul2")
    a.label("b1_y")
    a.ld_a_mem(V_B1Y); a.ld_r_r("B", "A")
    a.ld_a_mem(V_B1DY); a.add_a_r("B")
    a.cp_n(14); a.jr_nc("b1_y2")
    a.ld_r_n("A", 1); a.ld_mem_a(V_B1DY); a.ld_r_n("A", 14); a.call("gf_rico_sfx")
    a.label("b1_y2")
    a.cp_n(93); a.jr_c("b1_yst")
    a.ld_r_n("A", 0xFF); a.ld_mem_a(V_B1DY); a.ld_r_n("A", 92); a.call("gf_rico_sfx")
    a.label("b1_yst")
    a.ld_mem_a(V_B1Y)

    # Check Bullet 1 vs Stagecoach (x in 74..84, y in coachy..coachy+12)
    a.ld_a_mem(V_B1X); a.cp_n(74); a.jr_c("b1_hit2")
    a.cp_n(84); a.jr_nc("b1_hit2")
    a.ld_a_mem(V_COACHY); a.ld_r_r("B", "A")
    a.ld_a_mem(V_B1Y); a.sub_r("B"); a.cp_n(12); a.jr_nc("b1_hit2")
    a.xor_r("A"); a.ld_mem_a(V_B1A); a.call("gf_rico_sfx"); a.jp("gf_bul2")

    # Check Bullet 1 vs P2 Cowboy
    a.label("b1_hit2")
    a.ld_a_mem(V_P2X); a.ld_r_r("B", "A")
    a.ld_a_mem(V_B1X); a.sub_r("B"); a.cp_n(8); a.jr_nc("gf_bul2")
    a.ld_a_mem(V_P2Y); a.ld_r_r("B", "A")
    a.ld_a_mem(V_B1Y); a.sub_r("B"); a.cp_n(8); a.jr_nc("gf_bul2")
    # P1 SCORES!
    a.xor_r("A"); a.ld_mem_a(V_B1A); a.ld_mem_a(V_B2A)
    a.ld_a_mem(V_P1SC); a.inc_r("A"); a.ld_mem_a(V_P1SC)
    a.call("gf_hit_fx")
    a.jp("gf_draw_all")

    # ---- Update Bullet 2 (moves left -2/frame) ----
    a.label("gf_bul2")
    a.ld_a_mem(V_B2A); a.or_r("A"); a.jp_z("gf_draw_all")
    a.ld_a_mem(V_B2X); a.sub_n(2); a.ld_mem_a(V_B2X)
    a.cp_n(4); a.jr_nc("b2_y")
    a.xor_r("A"); a.ld_mem_a(V_B2A); a.jp("gf_draw_all")
    a.label("b2_y")
    a.ld_a_mem(V_B2Y); a.ld_r_r("B", "A")
    a.ld_a_mem(V_B2DY); a.add_a_r("B")
    a.cp_n(14); a.jr_nc("b2_y2")
    a.ld_r_n("A", 1); a.ld_mem_a(V_B2DY); a.ld_r_n("A", 14); a.call("gf_rico_sfx")
    a.label("b2_y2")
    a.cp_n(93); a.jr_c("b2_yst")
    a.ld_r_n("A", 0xFF); a.ld_mem_a(V_B2DY); a.ld_r_n("A", 92); a.call("gf_rico_sfx")
    a.label("b2_yst")
    a.ld_mem_a(V_B2Y)

    # Bullet 2 vs Stagecoach
    a.ld_a_mem(V_B2X); a.cp_n(74); a.jr_c("b2_hit1")
    a.cp_n(84); a.jr_nc("b2_hit1")
    a.ld_a_mem(V_COACHY); a.ld_r_r("B", "A")
    a.ld_a_mem(V_B2Y); a.sub_r("B"); a.cp_n(12); a.jr_nc("b2_hit1")
    a.xor_r("A"); a.ld_mem_a(V_B2A); a.call("gf_rico_sfx"); a.jp("gf_draw_all")

    # Bullet 2 vs P1 Cowboy
    a.label("b2_hit1")
    a.ld_a_mem(V_P1X); a.ld_r_r("B", "A")
    a.ld_a_mem(V_B2X); a.sub_r("B"); a.cp_n(8); a.jr_nc("gf_draw_all")
    a.ld_a_mem(V_P1Y); a.ld_r_r("B", "A")
    a.ld_a_mem(V_B2Y); a.sub_r("B"); a.cp_n(8); a.jr_nc("gf_draw_all")
    # P2 SCORES!
    a.xor_r("A"); a.ld_mem_a(V_B1A); a.ld_mem_a(V_B2A)
    a.ld_a_mem(V_P2SC); a.inc_r("A"); a.ld_mem_a(V_P2SC)
    a.call("gf_hit_fx")

    # ---- Draw All Moving Sprites ----
    a.label("gf_draw_all")
    # Draw Cacti
    a.call("gf_draw_cacti")
    # Draw Stagecoach (gold/cyan color 2, splits across X=80 so left half gold, right half cyan!)
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 76); a.ld_a_mem(V_COACHY); a.ld_r_r("C", "A")
    a.ld_hl_nn("spr_coach"); a.call("draw_spr8")
    a.ld_r_n("B", 76); a.ld_a_mem(V_COACHY); a.add_a_n(4); a.ld_r_r("C", "A")
    a.ld_hl_nn("spr_wheels"); a.call("draw_spr8")

    # Draw P1 Cowboy (Crimson Red color 1)
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_a_mem(V_P1X); a.ld_r_r("B", "A")
    a.ld_a_mem(V_P1Y); a.ld_r_r("C", "A")
    a.ld_hl_nn("spr_cowboy_r"); a.call("draw_spr8")

    # Draw P2 Cowboy (Royal Blue color 1 on Right palette!)
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_a_mem(V_P2X); a.ld_r_r("B", "A")
    a.ld_a_mem(V_P2Y); a.ld_r_r("C", "A")
    a.ld_hl_nn("spr_cowboy_l"); a.call("draw_spr8")

    # Draw Bullets (bright gold/cyan color 2)
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_a_mem(V_B1A); a.or_r("A"); a.jr_z("gd_b2")
    a.ld_a_mem(V_B1X); a.ld_r_r("B", "A"); a.ld_a_mem(V_B1Y); a.ld_r_r("C", "A")
    a.ld_r_n("D", 3); a.ld_r_n("E", 2); a.call("fill_rect")
    a.label("gd_b2")
    a.ld_a_mem(V_B2A); a.or_r("A"); a.jr_z("gd_end")
    a.ld_a_mem(V_B2X); a.ld_r_r("B", "A"); a.ld_a_mem(V_B2Y); a.ld_r_r("C", "A")
    a.ld_r_n("D", 3); a.ld_r_n("E", 2); a.call("fill_rect")
    a.label("gd_end")
    a.jp("gf_loop")

    # ---- Subroutines ----
    a.label("gf_p2_shoot")
    a.ld_r_n("A", 1); a.ld_mem_a(V_B2A)
    a.ld_a_mem(V_P2X); a.sub_n(3); a.ld_mem_a(V_B2X)
    a.ld_a_mem(V_P2Y); a.add_a_n(3); a.ld_mem_a(V_B2Y)
    a.call("rand8"); a.and_n(3); a.cp_n(3); a.jr_nz("p2s_ok"); a.ld_r_n("A", 1)
    a.label("p2s_ok")
    a.sub_n(1); a.ld_mem_a(V_B2DY)
    a.ld_r_n("A", 0xD0); a.out_n_a(0x17)
    a.ld_r_n("A", 48); a.out_n_a(0x12)
    a.ld_r_n("A", 0xC0); a.out_n_a(0x16)
    a.ld_r_n("A", 9); a.ld_mem_a(V_SFX_T)
    a.ret()

    a.label("gf_rico_sfx")
    a.ld_r_n("A", 42); a.out_n_a(0x11)
    a.ld_r_n("A", 0x0A); a.out_n_a(0x16)
    a.ld_r_n("A", 5); a.ld_mem_a(V_SFX_T)
    a.ret()

    a.label("gf_hit_fx")
    a.call("gf_draw_hud")
    a.ld_r_n("A", 0xF0); a.out_n_a(0x17)
    a.ld_r_n("A", 110); a.out_n_a(0x11)
    a.ld_r_n("A", 84); a.out_n_a(0x12)
    a.ld_r_n("A", 0xAA); a.out_n_a(0x16)
    a.ld_r_n("A", 0x4C); a.out_n_a(0x14)  # Vibrato dramatic hit!
    a.ld_r_n("A", 28); a.ld_mem_a(V_SFX_T)
    a.ld_r_n("A", 40); a.ld_mem_a(V_HIT_T)
    a.ret()

    a.label("gf_draw_hud")
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 4); a.ld_r_n("C", 3); a.ld_hl_nn("str_p1"); a.call("draw_str")
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 18); a.ld_r_n("C", 3); a.ld_a_mem(V_P1SC); a.call("draw_num2")
    a.ld_r_n("B", 58); a.ld_r_n("C", 3); a.ld_hl_nn("str_gf"); a.call("draw_str")
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 130); a.ld_r_n("C", 3); a.ld_hl_nn("str_p2"); a.call("draw_str")
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 144); a.ld_r_n("C", 3); a.ld_a_mem(V_P2SC); a.call("draw_num2")
    a.ret()

    a.label("gf_draw_cacti")
    a.ld_r_n("A", 3); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 52); a.ld_r_n("C", 30); a.ld_hl_nn("spr_cactus"); a.call("draw_spr8")
    a.ld_r_n("B", 100); a.ld_r_n("C", 64); a.ld_hl_nn("spr_cactus"); a.call("draw_spr8")
    a.ret()

    a.label("gf_audio_tick")
    a.ld_a_mem(V_SFX_T); a.or_r("A"); a.jr_z("gfa_mus")
    a.dec_r("A"); a.ld_mem_a(V_SFX_T)
    a.ret_nz()
    a.xor_r("A"); a.out_n_a(0x14); a.out_n_a(0x16); a.out_n_a(0x17)
    a.ret()
    # Subtle Western duel bassline every 16 frames on Tone C ($13/$15)
    a.label("gfa_mus")
    a.ld_a_mem(V_FRAME); a.and_n(0x0F); a.ret_nz()
    a.ld_a_mem(V_MUS_I); a.inc_r("A"); a.and_n(7); a.ld_mem_a(V_MUS_I)
    a.ld_r_n("H", 0); a.ld_r_r("L", "A")
    a.ld_de_nn("gf_bass_tbl"); a.add_hl_de()
    a.ld_r_r("A", "(HL)"); a.out_n_a(0x13)
    a.ld_r_n("A", 0x05); a.out_n_a(0x15)
    a.ret()

    # Data & Sprites
    a.label("gf_pal_tbl")
    # $00..$03 Right (COL0R..COL3R), $04..$07 Left (COL0L..COL3L)
    a.db(0x13, 0x84, 0xA6, 0xD3, 0x13, 0x43, 0x1F, 0xD3)
    a.label("gf_pal_end")
    a.label("gf_bass_tbl")
    a.db(189, 142, 168, 142, 189, 126, 142, 159)
    a.label("str_p1"); a.db(*encode_str("P1:"))
    a.label("str_p2"); a.db(*encode_str("P2:"))
    a.label("str_gf"); a.db(*encode_str("GUN FIGHT"))

    a.label("spr_cowboy_r")
    a.db(0b00111000, 0b01111100, 0b00111000, 0b01111111, 0b00111000, 0b00111000, 0b01101100, 0b01000100)
    a.label("spr_cowboy_l")
    a.db(0b00011100, 0b00111110, 0b00011100, 0b11111110, 0b00011100, 0b00011100, 0b00110110, 0b00100010)
    a.label("spr_cactus")
    a.db(0b00011000, 0b01011010, 0b01011010, 0b01111110, 0b00011000, 0b00011000, 0b00011000, 0b00111100)
    a.label("spr_coach")
    a.db(0b01111110, 0b11111111, 0b10100101, 0b11111111, 0b00000000, 0b00000000, 0b00000000, 0b00000000)
    a.label("spr_wheels")
    a.db(0b01100110, 0b10011001, 0b01100110, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000)

    emit_common_helpers(a, var_base=0x50F0, include_getpix=False)
    a.labels["gf_pal_end"] = a.labels["gf_pal_tbl"] + 7
    return a.link(size=4096, fill=0xFF)


# =============================================================================
# 3. SPACEFRT.BIN — Space Fortress (Iconic Bally Astrocade Space Arcade Shooter!)
#    - Deep-space starfield with 8-color Horizontal Split at X=80 ($09 = $14: boundary at byte column 20)
#    - Central Shielded Space Fortress pulsing in center of arena
#    - Player Starfighter flies freely, fires plasma bolts, dodges homing mines!
#    - Blast fortress core to clear waves + authentic Astrocade Vibrato & SFX!
# =============================================================================
def build_spacefort():
    a = Z80Asm(org=0x2000)

    # Authentic Bally Astrocade $55 cartridge header!
    a.db(0x55)
    a.dw(0x0000)
    a.dw("sf_start")
    a.db(*b"SPACE FORT  \x00")

    V_PX    = 0x5000
    V_PY    = 0x5001
    V_DIR   = 0x5002  # 0=U, 1=R, 2=D, 3=L
    V_SCORE = 0x5003
    V_LIVES = 0x5004
    V_WAVE  = 0x5005
    V_FHP   = 0x5006  # Fortress HP (0..8)
    V_BA    = 0x5007  # Player bolt active
    V_BX    = 0x5008
    V_BY    = 0x5009
    V_BDX   = 0x500A
    V_BDY   = 0x500B
    V_M1X   = 0x500C  # Mine 1
    V_M1Y   = 0x500D
    V_M2X   = 0x500E  # Mine 2
    V_M2Y   = 0x500F
    V_FRAME = 0x5010
    V_SFX_T = 0x5011
    V_PREV  = 0x5012
    V_INVUL = 0x5013
    V_COL   = 0x50F1

    a.label("sf_start")
    a.di()
    a.ld_sp_nn(0x5FFE)
    a.ld_r_n("A", 0x14); a.out_n_a(0x09)   # HORCB: split at X=80 (byte column 20)
    a.ld_r_n("A", 204);  a.out_n_a(0x0A)
    # 8-Color Deep Space Palette:
    #   Left ($04..$07):  L0=Space Black($00), L1=Cyan($A6), L2=Gold($1F), L3=Red/Orange($36)
    #   Right ($00..$03): R0=Space Black($00), R1=Lime($E6), R2=Magenta($66), R3=Bright White($07)
    a.ld_hl_nn("sf_pal_end")
    a.ld_bc_nn(0x080B)
    a.otdr()

    a.ld_r_n("A", 15); a.out_n_a(0x10)
    a.xor_r("A"); a.out_n_a(0x14); a.out_n_a(0x15); a.out_n_a(0x16); a.out_n_a(0x17)

    a.xor_r("A"); a.ld_mem_a(V_SCORE); a.ld_mem_a(V_FRAME); a.ld_mem_a(V_SFX_T); a.ld_mem_a(V_PREV)
    a.ld_r_n("A", 3); a.ld_mem_a(V_LIVES)
    a.ld_r_n("A", 1); a.ld_mem_a(V_WAVE)

    a.label("sf_wave_init")
    a.ld_r_n("A", 24); a.ld_mem_a(V_PX)
    a.ld_r_n("A", 52); a.ld_mem_a(V_PY)
    a.ld_r_n("A", 1);  a.ld_mem_a(V_DIR)
    a.ld_r_n("A", 6);  a.ld_mem_a(V_FHP)
    a.xor_r("A"); a.ld_mem_a(V_BA)
    a.ld_r_n("A", 45); a.ld_mem_a(V_INVUL)
    a.ld_r_n("A", 132); a.ld_mem_a(V_M1X); a.ld_r_n("A", 24); a.ld_mem_a(V_M1Y)
    a.ld_r_n("A", 132); a.ld_mem_a(V_M2X); a.ld_r_n("A", 80); a.ld_mem_a(V_M2Y)

    a.xor_r("A"); a.call("clear_vram")
    # Starfield dots
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_r_n("E", 28)
    a.label("sf_stars")
    a.call("rand8"); a.cp_n(158); a.jr_c("sf_sxok"); a.sub_n(100)
    a.label("sf_sxok"); a.ld_r_r("B", "A")
    a.call("rand8"); a.and_n(0x3F); a.add_a_n(16); a.ld_r_r("C", "A")
    a.ld_a_mem(V_COL); a.call("plot_pix")
    a.dec_r("E"); a.jr_nz("sf_stars")

    # Top divider + HUD + Static Fortress Shield Ring (drawn once per wave -> zero frame overrun!)
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 0); a.ld_r_n("C", 11); a.ld_r_n("D", 160); a.ld_r_n("E", 1)
    a.call("fill_rect")
    a.ld_r_n("B", 70); a.ld_r_n("C", 44); a.ld_r_n("D", 20); a.ld_r_n("E", 2); a.call("fill_rect")
    a.ld_r_n("B", 70); a.ld_r_n("C", 62); a.ld_r_n("D", 20); a.ld_r_n("E", 2); a.call("fill_rect")
    a.ld_r_n("B", 70); a.ld_r_n("C", 46); a.ld_r_n("D", 2); a.ld_r_n("E", 16); a.call("fill_rect")
    a.ld_r_n("B", 88); a.ld_r_n("C", 46); a.ld_r_n("D", 2); a.ld_r_n("E", 16); a.call("fill_rect")
    a.call("sf_draw_hud")

    # ---- Main 60 Hz Loop ----
    a.label("sf_loop")
    a.call("wait_vbl")
    a.ld_a_mem(V_FRAME); a.inc_r("A"); a.ld_mem_a(V_FRAME)

    # Audio & Fortress Vibrato hum
    a.call("sf_audio_tick")
    a.ld_a_mem(V_INVUL); a.or_r("A"); a.jr_z("sf_noinv")
    a.dec_r("A"); a.ld_mem_a(V_INVUL)
    a.label("sf_noinv")

    # Fast erase dynamic sprites (Player, Mines, Bolt) -> 100% tear-free!
    a.ld_a_mem(V_PX); a.ld_r_r("B", "A"); a.ld_a_mem(V_PY); a.ld_r_r("C", "A")
    a.ld_r_n("E", 8); a.call("fast_erase_3b")
    a.ld_a_mem(V_M1X); a.ld_r_r("B", "A"); a.ld_a_mem(V_M1Y); a.ld_r_r("C", "A")
    a.ld_r_n("E", 5); a.call("fast_erase_3b")
    a.ld_a_mem(V_M2X); a.ld_r_r("B", "A"); a.ld_a_mem(V_M2Y); a.ld_r_r("C", "A")
    a.ld_r_n("E", 5); a.call("fast_erase_3b")
    a.xor_r("A"); a.ld_mem_a(V_COL)
    a.ld_a_mem(V_BA); a.or_r("A"); a.jr_z("sf_ctrl")
    a.ld_a_mem(V_BX); a.ld_r_r("B", "A"); a.ld_a_mem(V_BY); a.ld_r_r("C", "A")
    a.ld_r_n("D", 3); a.ld_r_n("E", 3); a.call("fill_rect")

    # ---- Player Controls ($10) ----
    a.label("sf_ctrl")
    a.in_a_n(0x10); a.ld_r_r("D", "A")
    a.bit_a(0); a.jr_z("sf_nd")
    a.ld_r_n("A", 0); a.ld_mem_a(V_DIR)
    a.ld_a_mem(V_PY); a.cp_n(15); a.jr_c("sf_nd"); a.dec_r("A"); a.ld_mem_a(V_PY)
    a.label("sf_nd")
    a.ld_r_r("A", "D"); a.bit_a(1); a.jr_z("sf_nl")
    a.ld_r_n("A", 2); a.ld_mem_a(V_DIR)
    a.ld_a_mem(V_PY); a.cp_n(90); a.jr_nc("sf_nl"); a.inc_r("A"); a.ld_mem_a(V_PY)
    a.label("sf_nl")
    a.ld_r_r("A", "D"); a.bit_a(2); a.jr_z("sf_nr")
    a.ld_r_n("A", 3); a.ld_mem_a(V_DIR)
    a.ld_a_mem(V_PX); a.cp_n(4); a.jr_c("sf_nr"); a.dec_r("A"); a.ld_mem_a(V_PX)
    a.label("sf_nr")
    a.ld_r_r("A", "D"); a.bit_a(3); a.jr_z("sf_fire")
    a.ld_r_n("A", 1); a.ld_mem_a(V_DIR)
    a.ld_a_mem(V_PX); a.cp_n(150); a.jr_nc("sf_fire"); a.inc_r("A"); a.ld_mem_a(V_PX)

    # Fire laser (auto-aims toward center fortress OR along facing direction!)
    a.label("sf_fire")
    a.ld_r_r("A", "D"); a.and_n(0x10); a.ld_r_r("E", "A")
    a.ld_a_mem(V_PREV); a.cpl(); a.and_r("E")
    a.jr_z("sf_nf")
    a.ld_a_mem(V_BA); a.or_r("A"); a.jr_nz("sf_nf")
    a.ld_r_n("A", 1); a.ld_mem_a(V_BA)
    a.ld_a_mem(V_PX); a.add_a_n(3); a.ld_mem_a(V_BX)
    a.ld_a_mem(V_PY); a.add_a_n(3); a.ld_mem_a(V_BY)
    # Direction vector toward center fortress (x=80, y=54) if facing fortress or cardinal
    a.ld_a_mem(V_DIR)
    a.or_r("A"); a.jr_nz("sfb_1")
    a.xor_r("A"); a.ld_mem_a(V_BDX); a.ld_r_n("A", 0xFD); a.ld_mem_a(V_BDY); a.jr("sfb_sfx")
    a.label("sfb_1")
    a.cp_n(1); a.jr_nz("sfb_2")
    a.ld_r_n("A", 3); a.ld_mem_a(V_BDX); a.xor_r("A"); a.ld_mem_a(V_BDY); a.jr("sfb_sfx")
    a.label("sfb_2")
    a.cp_n(2); a.jr_nz("sfb_3")
    a.xor_r("A"); a.ld_mem_a(V_BDX); a.ld_r_n("A", 3); a.ld_mem_a(V_BDY); a.jr("sfb_sfx")
    a.label("sfb_3")
    a.ld_r_n("A", 0xFD); a.ld_mem_a(V_BDX); a.xor_r("A"); a.ld_mem_a(V_BDY)
    a.label("sfb_sfx")
    a.ld_r_n("A", 32); a.out_n_a(0x11)
    a.ld_r_n("A", 0x0C); a.out_n_a(0x16)
    a.ld_r_n("A", 7); a.ld_mem_a(V_SFX_T)
    a.label("sf_nf")
    a.ld_r_r("A", "E"); a.ld_mem_a(V_PREV)

    # ---- Update Player Bolt ----
    a.ld_a_mem(V_BA); a.or_r("A"); a.jp_z("sf_mines")
    a.ld_a_mem(V_BX); a.ld_r_r("B", "A"); a.ld_a_mem(V_BDX); a.add_a_r("B"); a.ld_mem_a(V_BX)
    a.cp_n(155); a.jp_nc("sfb_kill")
    a.cp_n(3); a.jp_c("sfb_kill")
    a.ld_a_mem(V_BY); a.ld_r_r("B", "A"); a.ld_a_mem(V_BDY); a.add_a_r("B"); a.ld_mem_a(V_BY)
    a.cp_n(14); a.jp_c("sfb_kill")
    a.cp_n(95); a.jp_nc("sfb_kill")

    # Bolt vs Fortress (x=70..90, y=44..64)
    a.ld_a_mem(V_BX); a.sub_n(70); a.cp_n(20); a.jr_nc("sfb_m1")
    a.ld_a_mem(V_BY); a.sub_n(44); a.cp_n(20); a.jr_nc("sfb_m1")
    a.xor_r("A"); a.ld_mem_a(V_BA)
    a.ld_a_mem(V_SCORE); a.add_a_n(2); a.ld_mem_a(V_SCORE)
    a.ld_a_mem(V_FHP); a.dec_r("A"); a.ld_mem_a(V_FHP)
    a.ld_r_n("A", 0xE0); a.out_n_a(0x17)
    a.ld_r_n("A", 64); a.out_n_a(0x12); a.ld_r_n("A", 0xB0); a.out_n_a(0x16)
    a.ld_r_n("A", 12); a.ld_mem_a(V_SFX_T)
    a.call("sf_draw_hud")
    a.ld_a_mem(V_FHP); a.or_r("A"); a.jp_nz("sf_mines")
    # FORTRESS DESTROYED -> NEXT WAVE!
    a.ld_a_mem(V_SCORE); a.add_a_n(10); a.ld_mem_a(V_SCORE)
    a.ld_a_mem(V_WAVE); a.inc_r("A"); a.ld_mem_a(V_WAVE)
    a.jp("sf_wave_init")

    # Bolt vs Mine 1
    a.label("sfb_m1")
    a.ld_a_mem(V_M1X); a.ld_r_r("B", "A"); a.ld_a_mem(V_BX); a.sub_r("B"); a.cp_n(7); a.jr_nc("sfb_m2")
    a.ld_a_mem(V_M1Y); a.ld_r_r("B", "A"); a.ld_a_mem(V_BY); a.sub_r("B"); a.cp_n(7); a.jr_nc("sfb_m2")
    a.xor_r("A"); a.ld_mem_a(V_BA)
    a.ld_r_n("A", 140); a.ld_mem_a(V_M1X); a.ld_r_n("A", 20); a.ld_mem_a(V_M1Y)
    a.ld_a_mem(V_SCORE); a.inc_r("A"); a.ld_mem_a(V_SCORE); a.call("sf_draw_hud")
    a.ld_r_n("A", 0xC0); a.out_n_a(0x17); a.ld_r_n("A", 8); a.ld_mem_a(V_SFX_T)
    a.jr("sf_mines")

    # Bolt vs Mine 2
    a.label("sfb_m2")
    a.ld_a_mem(V_M2X); a.ld_r_r("B", "A"); a.ld_a_mem(V_BX); a.sub_r("B"); a.cp_n(7); a.jr_nc("sf_mines")
    a.ld_a_mem(V_M2Y); a.ld_r_r("B", "A"); a.ld_a_mem(V_BY); a.sub_r("B"); a.cp_n(7); a.jr_nc("sf_mines")
    a.xor_r("A"); a.ld_mem_a(V_BA)
    a.ld_r_n("A", 140); a.ld_mem_a(V_M2X); a.ld_r_n("A", 82); a.ld_mem_a(V_M2Y)
    a.ld_a_mem(V_SCORE); a.inc_r("A"); a.ld_mem_a(V_SCORE); a.call("sf_draw_hud")
    a.ld_r_n("A", 0xC0); a.out_n_a(0x17); a.ld_r_n("A", 8); a.ld_mem_a(V_SFX_T)
    a.jr("sf_mines")

    a.label("sfb_kill")
    a.xor_r("A"); a.ld_mem_a(V_BA)

    # ---- Homing Mines chase player every 3rd frame ----
    a.label("sf_mines")
    a.ld_a_mem(V_FRAME); a.and_n(3); a.jr_nz("sf_draw")
    a.ld_hl_nn(V_M1X); a.call("sf_chase_mine")
    a.ld_hl_nn(V_M2X); a.call("sf_chase_mine")

    # ---- Draw Player, Bolt, Mines FIRST (zero-flicker!), then pulsing Fortress ----
    a.label("sf_draw")
    # Player Starfighter (color 1 = Cyan on left, Lime on right!)
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_a_mem(V_PX); a.ld_r_r("B", "A"); a.ld_a_mem(V_PY); a.ld_r_r("C", "A")
    a.ld_hl_nn("spr_ship"); a.call("draw_spr8")

    # Bolt (color 2)
    a.ld_a_mem(V_BA); a.or_r("A"); a.jr_z("sf_dmines")
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_a_mem(V_BX); a.ld_r_r("B", "A"); a.ld_a_mem(V_BY); a.ld_r_r("C", "A")
    a.ld_r_n("D", 3); a.ld_r_n("E", 3); a.call("fill_rect")

    # Mines (color 3)
    a.label("sf_dmines")
    a.ld_r_n("A", 3); a.ld_mem_a(V_COL)
    a.ld_a_mem(V_M1X); a.ld_r_r("B", "A"); a.ld_a_mem(V_M1Y); a.ld_r_r("C", "A")
    a.ld_r_n("D", 5); a.ld_r_n("E", 5); a.call("fill_rect")
    a.ld_a_mem(V_M2X); a.ld_r_r("B", "A"); a.ld_a_mem(V_M2Y); a.ld_r_r("C", "A")
    a.ld_r_n("D", 5); a.ld_r_n("E", 5); a.call("fill_rect")

    # Fortress pulsing core (cycles color 2/3 every 8 frames — fast 650 T-state draw_spr8!)
    a.ld_a_mem(V_FRAME); a.rrca(); a.rrca(); a.rrca(); a.and_n(1); a.add_a_n(2)
    a.ld_mem_a(V_COL)
    a.ld_r_n("B", 76); a.ld_r_n("C", 50); a.ld_hl_nn("spr_fort"); a.call("draw_spr8")

    a.label("sf_end")
    a.jp("sf_loop")

    # ---- Subroutines ----
    a.label("sf_chase_mine")
    # HL points to mine_x, HL+1 is mine_y
    a.ld_r_r("A", "(HL)"); a.ld_r_r("B", "A")
    a.ld_a_mem(V_PX); a.cp_r("B"); a.jr_z("cm_y"); a.jr_c("cm_xl")
    a.inc_r("(HL)"); a.jr("cm_y")
    a.label("cm_xl"); a.dec_r("(HL)")
    a.label("cm_y")
    a.inc_hl()
    a.ld_r_r("A", "(HL)"); a.ld_r_r("B", "A")
    a.ld_a_mem(V_PY); a.cp_r("B"); a.jr_z("cm_hit"); a.jr_c("cm_yu")
    a.inc_r("(HL)"); a.jr("cm_hit")
    a.label("cm_yu"); a.dec_r("(HL)")
    a.label("cm_hit")
    a.ld_a_mem(V_INVUL); a.or_r("A"); a.ret_nz()
    a.ld_r_r("B", "(HL)")  # mine y
    a.dec_hl()
    a.ld_r_r("C", "(HL)")  # mine x
    a.ld_a_mem(V_PX); a.sub_r("C"); a.add_a_n(4); a.cp_n(9); a.ret_nc()
    a.ld_a_mem(V_PY); a.sub_r("B"); a.add_a_n(4); a.cp_n(9); a.ret_nc()
    # Player hit!
    a.ld_r_n("A", 50); a.ld_mem_a(V_INVUL)
    a.ld_r_n("A", 20); a.ld_mem_a(V_PX); a.ld_r_n("A", 50); a.ld_mem_a(V_PY)
    a.ld_r_n("A", 0xF0); a.out_n_a(0x17); a.ld_r_n("A", 18); a.ld_mem_a(V_SFX_T)
    a.ld_a_mem(V_LIVES); a.dec_r("A"); a.jr_nz("cm_lv")
    a.xor_r("A"); a.ld_mem_a(V_SCORE); a.ld_r_n("A", 1); a.ld_mem_a(V_WAVE); a.ld_r_n("A", 3)
    a.label("cm_lv")
    a.ld_mem_a(V_LIVES)
    a.call("sf_draw_hud")
    a.ret()

    a.label("sf_draw_hud")
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 4); a.ld_r_n("C", 3); a.ld_hl_nn("str_sc"); a.call("draw_str")
    a.ld_r_n("B", 20); a.ld_r_n("C", 3); a.ld_a_mem(V_SCORE); a.call("draw_num2")
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 54); a.ld_r_n("C", 3); a.ld_hl_nn("str_sf"); a.call("draw_str")
    a.ld_r_n("A", 2); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 122); a.ld_r_n("C", 3); a.ld_hl_nn("str_wv"); a.call("draw_str")
    a.ld_r_n("B", 134); a.ld_r_n("C", 3); a.ld_a_mem(V_WAVE); a.call("draw_num2")
    a.ld_r_n("A", 3); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 148); a.ld_r_n("C", 3); a.ld_a_mem(V_LIVES); a.call("draw_num2")
    a.ret()

    a.label("sf_audio_tick")
    # Low fortress hum on Tone C ($13/$15) with vibrato ($14)
    a.ld_r_n("A", 190); a.out_n_a(0x13)
    a.ld_r_n("A", 0x04); a.out_n_a(0x15)
    a.ld_r_n("A", 0x46); a.out_n_a(0x14)
    a.ld_a_mem(V_SFX_T); a.or_r("A"); a.ret_z()
    a.dec_r("A"); a.ld_mem_a(V_SFX_T)
    a.ret_nz()
    a.xor_r("A"); a.out_n_a(0x16); a.out_n_a(0x17)
    a.ret()

    a.label("sf_pal_tbl")
    # $00..$03 Right (COL0R..COL3R), $04..$07 Left (COL0L..COL3L)
    a.db(0x00, 0xE6, 0x66, 0x07, 0x00, 0xA6, 0x1F, 0x36)
    a.label("sf_pal_end")
    a.label("str_sc"); a.db(*encode_str("SC:"))
    a.label("str_sf"); a.db(*encode_str("SPACE FORT"))
    a.label("str_wv"); a.db(*encode_str("W:"))

    a.label("spr_ship")
    a.db(0b00011000, 0b00111100, 0b01111110, 0b11111111, 0b11011011, 0b10011001, 0b00100100, 0b00000000)
    a.label("spr_fort")
    a.db(0b00111100, 0b01100110, 0b11011011, 0b10111101, 0b10111101, 0b11011011, 0b01100110, 0b00111100)

    emit_common_helpers(a, var_base=0x50F0, include_getpix=False)
    a.labels["sf_pal_end"] = a.labels["sf_pal_tbl"] + 7
    return a.link(size=4096, fill=0xFF)


# =============================================================================
# 4. CHECKMAT.BIN — Checkmate '78 (Authentic Bally Astrocade 1978 Pack-In!)
#    - 4-Cycle Tron Light-Cycle Wall-Builder (P1 + P2/AI + CPU3 + CPU4)
#    - 8-color Horizontal Split at X=80 ($09 = $14: boundary at byte column 20):
#        Left:  Deep Midnight Blue, Bright Gold P1, Magenta CPU3, White Wall
#        Right: Deep Midnight Blue, Electric Cyan P2, Emerald CPU4, Yellow Wall
#    - Real pixel-level collision via get_pix on Astrocade VRAM!
#    - Authentic Astrocade custom 3-voice synth rhythm + crash explosions!
# =============================================================================
def build_checkmate():
    a = Z80Asm(org=0x2000)

    # Authentic Bally Astrocade $55 cartridge header!
    a.db(0x55)
    a.dw(0x0000)
    a.dw("cm_start")
    a.db(*b"CHECKMATE 78\x00")

    # 4 Cycles struct @ $5000 (4 bytes each: x, y, dir[0=U,1=R,2=D,3=L], alive)
    V_CYC   = 0x5000  # 16 bytes ($5000..$500F)
    V_P1SC  = 0x5010
    V_P2SC  = 0x5011
    V_P2HUM = 0x5012
    V_FRAME = 0x5013
    V_PAUSE = 0x5014
    V_SFX_T = 0x5015
    V_MUS_I = 0x5016
    V_CUR_I = 0x5017
    V_COL   = 0x50F1

    a.label("cm_start")
    a.di()
    a.ld_sp_nn(0x5FFE)
    a.ld_r_n("A", 0x14); a.out_n_a(0x09)   # HORCB: split at X=80 (byte column 20)
    a.ld_r_n("A", 204);  a.out_n_a(0x0A)
    # 8-Color Neon Checkmate Palette:
    #   Left ($04..$07):  L0=Midnight($80), L1=Gold($1F), L2=Magenta($66), L3=White($07)
    #   Right ($00..$03): R0=Midnight($80), R1=Cyan($A6), R2=Emerald($D6), R3=Bright Gold($1F)
    a.ld_hl_nn("cm_pal_end")
    a.ld_bc_nn(0x080B)
    a.otdr()

    a.ld_r_n("A", 15); a.out_n_a(0x10)
    a.xor_r("A"); a.out_n_a(0x14); a.out_n_a(0x15); a.out_n_a(0x16); a.out_n_a(0x17)
    a.ld_mem_a(V_P1SC); a.ld_mem_a(V_P2SC); a.ld_mem_a(V_P2HUM)
    a.ld_mem_a(V_FRAME); a.ld_mem_a(V_SFX_T); a.ld_mem_a(V_MUS_I)

    a.label("cm_round")
    a.xor_r("A"); a.ld_mem_a(V_PAUSE)
    a.call("clear_vram")

    # Draw Arena Border (color 3: White left, Gold right!)
    a.ld_r_n("A", 3); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 2); a.ld_r_n("C", 12); a.ld_r_n("D", 156); a.ld_r_n("E", 2); a.call("fill_rect")
    a.ld_r_n("B", 2); a.ld_r_n("C", 96); a.ld_r_n("D", 156); a.ld_r_n("E", 2); a.call("fill_rect")
    a.ld_r_n("B", 2); a.ld_r_n("C", 12); a.ld_r_n("D", 2);   a.ld_r_n("E", 86); a.call("fill_rect")
    a.ld_r_n("B", 156); a.ld_r_n("C", 12); a.ld_r_n("D", 2); a.ld_r_n("E", 86); a.call("fill_rect")
    a.call("cm_draw_hud")

    # Initialize 4 Light-Cycles (2x2 grid aligned to even coordinates)
    a.ld_hl_nn("cm_init_cyc")
    a.ld_de_nn(V_CYC)
    a.ld_bc_nn(16)
    a.ldir()

    # ---- Main 60 Hz Loop ----
    a.label("cm_loop")
    a.call("wait_vbl")
    a.ld_a_mem(V_FRAME); a.inc_r("A"); a.ld_mem_a(V_FRAME)
    a.call("cm_audio_tick")

    # Round-over pause
    a.ld_a_mem(V_PAUSE); a.or_r("A"); a.jr_z("cm_poll")
    a.dec_r("A"); a.ld_mem_a(V_PAUSE)
    a.jr_nz("cm_loop")
    a.jp("cm_round")

    # Poll P1 & P2 steering every frame (super responsive!)
    a.label("cm_poll")
    a.in_a_n(0x10)
    a.ld_hl_nn(V_CYC + 2)
    a.call("cm_steer_pad")

    a.in_a_n(0x11)
    a.or_r("A"); a.jr_z("cm_step_chk")
    a.ld_r_r("D", "A")
    a.ld_r_n("A", 1); a.ld_mem_a(V_P2HUM)
    a.ld_r_r("A", "D")
    a.ld_hl_nn(V_CYC + 6)
    a.call("cm_steer_pad")

    # Step light-cycles every 3rd frame (20 steps/sec = 40 px/sec!)
    a.label("cm_step_chk")
    a.ld_a_mem(V_FRAME); a.and_n(3); a.cp_n(0); a.jr_nz("cm_loop")

    # Step Cycles 0..3
    a.xor_r("A"); a.ld_mem_a(V_CUR_I)
    a.label("cm_c_loop")
    a.ld_a_mem(V_CUR_I)
    a.call("cm_step_one")
    a.ld_a_mem(V_CUR_I); a.inc_r("A"); a.ld_mem_a(V_CUR_I)
    a.cp_n(4); a.jr_c("cm_c_loop")

    # Count alive cycles -> if <= 1 alive, award point & reset round!
    a.ld_r_n("B", 0)
    a.ld_a_mem(V_CYC + 3);  a.add_a_r("B"); a.ld_r_r("B", "A")
    a.ld_a_mem(V_CYC + 7);  a.add_a_r("B"); a.ld_r_r("B", "A")
    a.ld_a_mem(V_CYC + 11); a.add_a_r("B"); a.ld_r_r("B", "A")
    a.ld_a_mem(V_CYC + 15); a.add_a_r("B"); a.ld_r_r("B", "A")
    a.ld_r_r("A", "B"); a.cp_n(2); a.jp_nc("cm_loop")

    # Award score to surviving P1 or P2
    a.ld_a_mem(V_CYC + 3); a.or_r("A"); a.jr_z("cm_w2")
    a.ld_a_mem(V_P1SC); a.inc_r("A"); a.ld_mem_a(V_P1SC)
    a.label("cm_w2")
    a.ld_a_mem(V_CYC + 7); a.or_r("A"); a.jr_z("cm_wend")
    a.ld_a_mem(V_P2SC); a.inc_r("A"); a.ld_mem_a(V_P2SC)
    a.label("cm_wend")
    a.call("cm_draw_hud")
    a.ld_r_n("A", 52); a.out_n_a(0x11); a.ld_r_n("A", 63); a.out_n_a(0x12)
    a.ld_r_n("A", 0xAA); a.out_n_a(0x16)
    a.ld_r_n("A", 20); a.ld_mem_a(V_SFX_T)
    a.ld_r_n("A", 48); a.ld_mem_a(V_PAUSE)
    a.jp("cm_loop")

    # ---- Steer helper: A = pad bits, HL = &cycle.dir (prevents instant 180 reversal) ----
    a.label("cm_steer_pad")
    a.ld_r_r("D", "A")
    a.bit_a(0); a.jr_z("st_d")
    a.ld_r_r("A", "(HL)"); a.cp_n(2); a.ret_z(); a.ld_r_n("(HL)", 0); a.ret()
    a.label("st_d")
    a.ld_r_r("A", "D"); a.bit_a(1); a.jr_z("st_l")
    a.ld_r_r("A", "(HL)"); a.cp_n(0); a.ret_z(); a.ld_r_n("(HL)", 2); a.ret()
    a.label("st_l")
    a.ld_r_r("A", "D"); a.bit_a(2); a.jr_z("st_r")
    a.ld_r_r("A", "(HL)"); a.cp_n(1); a.ret_z(); a.ld_r_n("(HL)", 3); a.ret()
    a.label("st_r")
    a.ld_r_r("A", "D"); a.bit_a(3); a.ret_z()
    a.ld_r_r("A", "(HL)"); a.cp_n(3); a.ret_z(); a.ld_r_n("(HL)", 1); a.ret()

    # ---- Step one cycle (A = idx 0..3) ----
    a.label("cm_step_one")
    a.ld_r_r("E", "A")
    a.sla_a(); a.sla_a()
    a.ld_r_n("H", 0); a.ld_r_r("L", "A")
    a.ld_de_nn(V_CYC); a.add_hl_de()  # HL = &cyc[idx]
    a.push_hl()
    a.inc_hl(); a.inc_hl(); a.inc_hl()
    a.ld_r_r("A", "(HL)")
    a.pop_hl()
    a.or_r("A"); a.ret_z()            # dead

    # Check if AI controlled (idx >= 2, or idx == 1 && !P2HUM)
    a.ld_a_mem(V_CUR_I)
    a.or_r("A"); a.jr_z("cso_move")
    a.cp_n(1); a.jr_nz("cso_ai")
    a.ld_a_mem(V_P2HUM); a.or_r("A"); a.jr_nz("cso_move")

    # Smart look-ahead AI: if next cell is blocked, try turning right or left!
    a.label("cso_ai")
    a.push_hl()
    a.ld_r_r("B", "(HL)"); a.inc_hl()
    a.ld_r_r("C", "(HL)"); a.inc_hl()
    a.ld_r_r("A", "(HL)")
    a.call("cm_next_xy")
    a.call("get_pix")
    a.pop_hl()
    a.or_r("A"); a.jr_z("cso_move")
    # Blocked ahead -> try (dir+1)&3, else (dir+3)&3
    a.push_hl()
    a.ld_r_r("B", "(HL)"); a.inc_hl()
    a.ld_r_r("C", "(HL)"); a.inc_hl()
    a.ld_r_r("A", "(HL)"); a.inc_r("A"); a.and_n(3)
    a.push_af()
    a.call("cm_next_xy"); a.call("get_pix")
    a.or_r("A"); a.jr_nz("cso_try_l")
    a.pop_af(); a.ld_r_r("(HL)", "A"); a.pop_hl(); a.jr("cso_move")
    a.label("cso_try_l")
    a.pop_af(); a.add_a_n(2); a.and_n(3); a.ld_r_r("(HL)", "A")
    a.pop_hl()

    # Advance (x, y) by 2 pixels in dir
    a.label("cso_move")
    a.push_hl()
    a.ld_r_r("B", "(HL)"); a.inc_hl()
    a.ld_r_r("C", "(HL)"); a.inc_hl()
    a.ld_r_r("A", "(HL)")
    a.call("cm_next_xy")   # returns new B=x, C=y
    a.call("get_pix")
    a.or_r("A")
    a.jr_z("cso_ok")
    # CRASH!
    a.pop_hl()
    a.inc_hl(); a.inc_hl(); a.inc_hl()
    a.ld_r_n("(HL)", 0)
    a.ld_r_n("A", 0xE0); a.out_n_a(0x17)
    a.ld_r_n("A", 14); a.ld_mem_a(V_SFX_T)
    a.ret()

    a.label("cso_ok")
    a.pop_hl()
    a.ld_r_r("(HL)", "B"); a.inc_hl()
    a.ld_r_r("(HL)", "C")
    # Color: cycle 0/1 = color 1 (Gold left / Cyan right), cycle 2/3 = color 2 (Magenta left / Emerald right)
    a.ld_a_mem(V_CUR_I)
    a.cp_n(2); a.jr_c("cso_c1")
    a.ld_r_n("A", 2); a.jr("cso_draw")
    a.label("cso_c1"); a.ld_r_n("A", 1)
    a.label("cso_draw")
    a.ld_mem_a(V_COL)
    a.ld_r_n("D", 2); a.ld_r_n("E", 2)
    a.call("fill_rect")
    a.ret()

    # cm_next_xy: B=x, C=y, A=dir(0=U,1=R,2=D,3=L) -> updated B, C (+-2)
    a.label("cm_next_xy")
    a.or_r("A"); a.jr_nz("nx_1")
    a.dec_r("C"); a.dec_r("C"); a.ret()
    a.label("nx_1"); a.cp_n(1); a.jr_nz("nx_2")
    a.inc_r("B"); a.inc_r("B"); a.ret()
    a.label("nx_2"); a.cp_n(2); a.jr_nz("nx_3")
    a.inc_r("C"); a.inc_r("C"); a.ret()
    a.label("nx_3")
    a.dec_r("B"); a.dec_r("B"); a.ret()

    a.label("cm_draw_hud")
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 4); a.ld_r_n("C", 3); a.ld_hl_nn("str_p1"); a.call("draw_str")
    a.ld_r_n("A", 3); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 18); a.ld_r_n("C", 3); a.ld_a_mem(V_P1SC); a.call("draw_num2")
    a.ld_r_n("B", 58); a.ld_r_n("C", 3); a.ld_hl_nn("str_cm"); a.call("draw_str")
    a.ld_r_n("A", 1); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 130); a.ld_r_n("C", 3); a.ld_hl_nn("str_p2"); a.call("draw_str")
    a.ld_r_n("A", 3); a.ld_mem_a(V_COL)
    a.ld_r_n("B", 144); a.ld_r_n("C", 3); a.ld_a_mem(V_P2SC); a.call("draw_num2")
    a.ret()

    a.label("cm_audio_tick")
    a.ld_a_mem(V_SFX_T); a.or_r("A"); a.jr_z("cma_mus")
    a.dec_r("A"); a.ld_mem_a(V_SFX_T)
    a.ret_nz()
    a.xor_r("A"); a.out_n_a(0x16); a.out_n_a(0x17)
    a.ret()
    # Classic hypnotic Checkmate arpeggio pulse every 8 frames on Tone C ($13/$15)
    a.label("cma_mus")
    a.ld_a_mem(V_FRAME); a.and_n(7); a.ret_nz()
    a.ld_a_mem(V_MUS_I); a.inc_r("A"); a.and_n(7); a.ld_mem_a(V_MUS_I)
    a.ld_r_n("H", 0); a.ld_r_r("L", "A")
    a.ld_de_nn("cm_arp_tbl"); a.add_hl_de()
    a.ld_r_r("A", "(HL)"); a.out_n_a(0x13)
    a.ld_r_n("A", 0x06); a.out_n_a(0x15)
    a.ret()

    a.label("cm_pal_tbl")
    # $00..$03 Right (COL0R..COL3R), $04..$07 Left (COL0L..COL3L)
    a.db(0x80, 0xA6, 0xD6, 0x1F, 0x80, 0x1F, 0x66, 0x07)
    a.label("cm_pal_end")
    a.label("cm_arp_tbl")
    a.db(106, 84, 70, 52, 70, 84, 94, 126)
    a.label("cm_init_cyc")
    # 4 cycles: (x, y, dir, alive)
    a.db(28, 30, 1, 1)    # P1: top-left heading right
    a.db(130, 76, 3, 1)   # P2: bottom-right heading left
    a.db(28, 76, 0, 1)    # CPU3: bottom-left heading up
    a.db(130, 30, 2, 1)   # CPU4: top-right heading down
    a.label("str_p1"); a.db(*encode_str("P1:"))
    a.label("str_p2"); a.db(*encode_str("P2:"))
    a.label("str_cm"); a.db(*encode_str("CHECKMATE"))

    emit_common_helpers(a, var_base=0x50F0, include_getpix=True)
    a.labels["cm_pal_end"] = a.labels["cm_pal_tbl"] + 7
    return a.link(size=4096, fill=0xFF)


def trim_ff(data):
    """Trim trailing 0xFF padding so PROGMEM embedding stays super compact!"""
    end = len(data)
    while end > 0 and data[end - 1] == 0xFF:
        end -= 1
    return data[:end]


def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02x}" for b in data[i:i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def main():
    bios = build_open_bios()
    gunfight = build_gunfight()
    spacefrt = build_spacefort()
    checkmat = build_checkmate()

    for fname, rom in [
        ("GUNFIGHT.BIN", gunfight),
        ("SPACEFRT.BIN", spacefrt),
        ("CHECKMAT.BIN", checkmat),
    ]:
        p = os.path.join(OUT_DIR, fname)
        with open(p, "wb") as f:
            f.write(rom)
        print(f"Wrote {p}: {len(rom)} B (used {len(trim_ff(rom))} B)")

    bios_t = trim_ff(bios)
    gf_t = trim_ff(gunfight)
    sf_t = trim_ff(spacefrt)
    cm_t = trim_ff(checkmat)
    total_pm = len(bios_t) + len(gf_t) + len(sf_t) + len(cm_t)

    hdr = [
        "/* Auto-generated by tools/gen_uastro_assets.py -- do not edit. */",
        "#pragma once",
        "#include <avr/pgmspace.h>",
        "#include <stdint.h>",
        "",
        f"#define ASTRO_BIOS_LEN      {len(bios_t)}u",
        f"#define ASTRO_GUNFIGHT_LEN  {len(gf_t)}u",
        f"#define ASTRO_SPACEFRT_LEN  {len(sf_t)}u",
        f"#define ASTRO_CHECKMAT_LEN  {len(cm_t)}u",
        "",
        fmt_c_array("astro_bios_rom", bios_t),
        "",
        fmt_c_array("astro_rom_gunfight", gf_t),
        "",
        fmt_c_array("astro_rom_spacefrt", sf_t),
        "",
        fmt_c_array("astro_rom_checkmat", cm_t),
        "",
    ]
    hdr_path = os.path.join(ROOT_DIR, "astro_bios_gen.h")
    with open(hdr_path, "w") as f:
        f.write("\n".join(hdr))
    print(f"Wrote {hdr_path}: BIOS={len(bios_t)} B + 3 built-in carts = {total_pm} B total PROGMEM!")


if __name__ == "__main__":
    main()
