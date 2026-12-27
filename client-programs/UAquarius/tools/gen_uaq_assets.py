#!/usr/bin/env python3
"""
UAquarius Asset Generator:
  1. 256-glyph Mattel Aquarius (1983) 4x8 Character & 2x3 Block-Mosaic ROM (1,024 B)
  2. Clean-Room Open Aquarius S2 BASIC ROM ($0000-$0FFF)
  3. Three authentic Mattel Aquarius (1983) + Mini-Expander (AY-3-8910) Z80 cartridges ($E000):
       - default/ASTROSM.BIN : Astrosmash '83  (falling meteors, spinners, UFOs & laser cannon)
       - default/STALKER.BIN : Night Stalker   (bunker maze shooter vs patrolling robots)
       - default/SNAFU.BIN   : Aqua Snafu      (4-trail 16-color 1P/2P/Netplay light-cycle arena)
  4. Embeds Character ROM + Open BASIC + all 3 cartridges into aq_os_gen.h (zero SD required!)
"""
import os
import struct

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT_DIR, "default")
os.makedirs(OUT_DIR, exist_ok=True)


# =============================================================================
# Compact Z80 Two-Pass Assembler
# =============================================================================
class Z80Asm:
    def __init__(self, org=0xE000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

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

    def nop(self): self.db(0x00)
    def di(self): self.db(0xF3)
    def ei(self): self.db(0xFB)
    def ret(self): self.db(0xC9)
    def ret_z(self): self.db(0xC8)
    def ret_nz(self): self.db(0xC0)
    def ret_c(self): self.db(0xD8)
    def ret_nc(self): self.db(0xD0)
    def ex_de_hl(self): self.db(0xEB)
    def ldir(self): self.db(0xED, 0xB0)
    def cpl(self): self.db(0x2F)

    def jp(self, t): self.db(0xC3); self._u16(t)
    def jp_z(self, t): self.db(0xCA); self._u16(t)
    def jp_nz(self, t): self.db(0xC2); self._u16(t)
    def jp_c(self, t): self.db(0xDA); self._u16(t)
    def jp_nc(self, t): self.db(0xD2); self._u16(t)
    def jr(self, l): self.db(0x18); self._rel(l)
    def jr_z(self, l): self.db(0x28); self._rel(l)
    def jr_nz(self, l): self.db(0x20); self._rel(l)
    def jr_c(self, l): self.db(0x38); self._rel(l)
    def jr_nc(self, l): self.db(0x30); self._rel(l)
    def djnz(self, l): self.db(0x10); self._rel(l)
    def call(self, t): self.db(0xCD); self._u16(t)

    def push_af(self): self.db(0xF5)
    def push_bc(self): self.db(0xC5)
    def push_de(self): self.db(0xD5)
    def push_hl(self): self.db(0xE5)
    def pop_af(self): self.db(0xF1)
    def pop_bc(self): self.db(0xC1)
    def pop_de(self): self.db(0xD1)
    def pop_hl(self): self.db(0xE1)

    _R = {"B": 0, "C": 1, "D": 2, "E": 3, "H": 4, "L": 5, "(HL)": 6, "A": 7}
    def ld_r_r(self, d, s): self.db(0x40 | (self._R[d] << 3) | self._R[s])
    def ld_r_n(self, d, n): self.db(0x06 | (self._R[d] << 3), n & 0xFF)
    def ld_a_mem(self, a): self.db(0x3A); self._u16(a)
    def ld_mem_a(self, a): self.db(0x32); self._u16(a)
    def ld_bc_nn(self, n): self.db(0x01); self._u16(n)
    def ld_de_nn(self, n): self.db(0x11); self._u16(n)
    def ld_hl_nn(self, n): self.db(0x21); self._u16(n)
    def ld_sp_nn(self, n): self.db(0x31); self._u16(n)

    def add_a_r(self, r): self.db(0x80 | self._R[r])
    def add_a_n(self, n): self.db(0xC6, n & 0xFF)
    def sub_r(self, r): self.db(0x90 | self._R[r])
    def sub_n(self, n): self.db(0xD6, n & 0xFF)
    def and_r(self, r): self.db(0xA0 | self._R[r])
    def and_n(self, n): self.db(0xE6, n & 0xFF)
    def xor_r(self, r): self.db(0xA8 | self._R[r])
    def xor_n(self, n): self.db(0xEE, n & 0xFF)
    def or_r(self, r): self.db(0xB0 | self._R[r])
    def or_n(self, n): self.db(0xF6, n & 0xFF)
    def cp_r(self, r): self.db(0xB8 | self._R[r])
    def cp_n(self, n): self.db(0xFE, n & 0xFF)
    def inc_r(self, r): self.db(0x04 | (self._R[r] << 3))
    def dec_r(self, r): self.db(0x05 | (self._R[r] << 3))

    def inc_bc(self): self.db(0x03)
    def inc_de(self): self.db(0x13)
    def inc_hl(self): self.db(0x23)
    def dec_hl(self): self.db(0x2B)
    def add_hl_bc(self): self.db(0x09)
    def add_hl_de(self): self.db(0x19)
    def add_hl_hl(self): self.db(0x29)
    def sla_a(self): self.db(0xCB, 0x27)
    def srl_a(self): self.db(0xCB, 0x3F)
    def rrca(self): self.db(0x0F)
    def bit_a(self, b): self.db(0xCB, 0x47 | ((b & 7) << 3))

    def out_n_a(self, p): self.db(0xD3, p & 0xFF)
    def in_a_n(self, p): self.db(0xDB, p & 0xFF)

    def link(self, size=None, fill=0xFF):
        out = bytearray(self.buf)
        for off, kind, lbl in self.fixups:
            assert lbl in self.labels, f"Unresolved label: {lbl}"
            t = self.labels[lbl]
            if kind == "abs16":
                out[off] = t & 0xFF
                out[off + 1] = (t >> 8) & 0xFF
            elif kind == "rel8":
                d = t - (self.org + off + 1)
                assert -128 <= d <= 127, f"Branch out of range for {lbl}: {d}"
                out[off] = d & 0xFF
        if size is not None:
            assert len(out) <= size, f"Image {len(out)} exceeds size {size}"
            out.extend([fill] * (size - len(out)))
        return bytes(out)


# =============================================================================
# 256-Glyph Mattel Aquarius 4x8 Character & 2x3 Block-Mosaic ROM (1,024 bytes)
# =============================================================================
def pack4x8(rows8):
    assert len(rows8) == 8
    out = bytearray(4)
    for i in range(4):
        hi = int(rows8[i * 2].replace(".", "0").replace("#", "1"), 2)
        lo = int(rows8[i * 2 + 1].replace(".", "0").replace("#", "1"), 2)
        out[i] = (hi << 4) | lo
    return bytes(out)


ASCII_4X8 = {
    " ": ("....", "....", "....", "....", "....", "....", "....", "...."),
    "!": (".#..", ".#..", ".#..", ".#..", ".#..", "....", ".#..", "...."),
    '"': ("#.#.", "#.#.", "....", "....", "....", "....", "....", "...."),
    "#": ("#.#.", "####", "#.#.", "#.#.", "####", "#.#.", "....", "...."),
    "$": (".##.", "#.#.", ".##.", "..#.", "###.", ".#..", "....", "...."),
    "%": ("#.#.", "..#.", ".#..", "#...", "#.#.", "....", "....", "...."),
    "&": (".#..", "#.#.", ".#..", "#.#.", ".##.", "....", "....", "...."),
    "'": (".#..", ".#..", "....", "....", "....", "....", "....", "...."),
    "(": ("..#.", ".#..", ".#..", ".#..", ".#..", "..#.", "....", "...."),
    ")": (".#..", "..#.", "..#.", "..#.", "..#.", ".#..", "....", "...."),
    "*": ("....", "#.#.", ".#..", "###.", ".#..", "#.#.", "....", "...."),
    "+": ("....", ".#..", ".#..", "###.", ".#..", ".#..", "....", "...."),
    ",": ("....", "....", "....", "....", "....", ".#..", "#...", "...."),
    "-": ("....", "....", "....", "###.", "....", "....", "....", "...."),
    ".": ("....", "....", "....", "....", "....", ".#..", ".#..", "...."),
    "/": ("..#.", "..#.", ".#..", ".#..", "#...", "#...", "....", "...."),
    "0": (".##.", "#..#", "#..#", "#..#", "#..#", ".##.", "....", "...."),
    "1": (".#..", "##..", ".#..", ".#..", ".#..", "###.", "....", "...."),
    "2": (".##.", "#..#", "..#.", ".#..", "#...", "####", "....", "...."),
    "3": ("###.", "...#", ".##.", "...#", "...#", "###.", "....", "...."),
    "4": ("#..#", "#..#", "####", "...#", "...#", "...#", "....", "...."),
    "5": ("####", "#...", "###.", "...#", "...#", "###.", "....", "...."),
    "6": (".##.", "#...", "###.", "#..#", "#..#", ".##.", "....", "...."),
    "7": ("####", "...#", "..#.", ".#..", ".#..", ".#..", "....", "...."),
    "8": (".##.", "#..#", ".##.", "#..#", "#..#", ".##.", "....", "...."),
    "9": (".##.", "#..#", ".###", "...#", "...#", ".##.", "....", "...."),
    ":": ("....", ".#..", "....", "....", ".#..", "....", "....", "...."),
    ";": ("....", ".#..", "....", "....", ".#..", "#...", "....", "...."),
    "<": ("..#.", ".#..", "#...", ".#..", "..#.", "....", "....", "...."),
    "=": ("....", "....", "###.", "....", "###.", "....", "....", "...."),
    ">": ("#...", ".#..", "..#.", ".#..", "#...", "....", "....", "...."),
    "?": (".##.", "#..#", "..#.", ".#..", "....", ".#..", "....", "...."),
    "@": (".##.", "#..#", "#.##", "#.##", "#...", ".###", "....", "...."),
    "A": (".##.", "#..#", "#..#", "####", "#..#", "#..#", "....", "...."),
    "B": ("###.", "#..#", "###.", "#..#", "#..#", "###.", "....", "...."),
    "C": (".###", "#...", "#...", "#...", "#...", ".###", "....", "...."),
    "D": ("###.", "#..#", "#..#", "#..#", "#..#", "###.", "....", "...."),
    "E": ("####", "#...", "###.", "#...", "#...", "####", "....", "...."),
    "F": ("####", "#...", "###.", "#...", "#...", "#...", "....", "...."),
    "G": (".###", "#...", "#.##", "#..#", "#..#", ".###", "....", "...."),
    "H": ("#..#", "#..#", "####", "#..#", "#..#", "#..#", "....", "...."),
    "I": ("###.", ".#..", ".#..", ".#..", ".#..", "###.", "....", "...."),
    "J": ("..##", "...#", "...#", "#..#", "#..#", ".##.", "....", "...."),
    "K": ("#..#", "#.#.", "##..", "#.#.", "#..#", "#..#", "....", "...."),
    "L": ("#...", "#...", "#...", "#...", "#...", "####", "....", "...."),
    "M": ("#..#", "####", "####", "#..#", "#..#", "#..#", "....", "...."),
    "N": ("#..#", "##.#", "####", "#.##", "#..#", "#..#", "....", "...."),
    "O": (".##.", "#..#", "#..#", "#..#", "#..#", ".##.", "....", "...."),
    "P": ("###.", "#..#", "###.", "#...", "#...", "#...", "....", "...."),
    "Q": (".##.", "#..#", "#..#", "#.##", "#..#", ".###", "....", "...."),
    "R": ("###.", "#..#", "###.", "#.#.", "#..#", "#..#", "....", "...."),
    "S": (".###", "#...", ".##.", "...#", "...#", "###.", "....", "...."),
    "T": ("###.", ".#..", ".#..", ".#..", ".#..", ".#..", "....", "...."),
    "U": ("#..#", "#..#", "#..#", "#..#", "#..#", ".##.", "....", "...."),
    "V": ("#..#", "#..#", "#..#", "#..#", ".##.", ".#..", "....", "...."),
    "W": ("#..#", "#..#", "#..#", "####", "####", "#..#", "....", "...."),
    "X": ("#..#", "#..#", ".##.", ".##.", "#..#", "#..#", "....", "...."),
    "Y": ("#..#", "#..#", ".##.", ".#..", ".#..", ".#..", "....", "...."),
    "Z": ("####", "...#", "..#.", ".#..", "#...", "####", "....", "...."),
}

# Custom Aquarius game/graphic glyphs ($01..$1F & $C0..$CF)
G_BLOCK   = 0x01  # Solid full block
G_BRICK   = 0x02  # Brick wall (Night Stalker / Snafu border)
G_CANNON  = 0x03  # Astrosmash Laser Cannon
G_METEOR  = 0x04  # Astrosmash Meteor boulder
G_SPINNER = 0x05  # Astrosmash Spinner
G_UFO     = 0x06  # Astrosmash UFO saucer
G_LASER   = 0x07  # Vertical Laser beam
G_EXPLODE = 0x08  # Explosion starburst
G_MOUNT   = 0x09  # Mountain ridge
G_HERO    = 0x0A  # Night Stalker Runner
G_ROBOT   = 0x0B  # Night Stalker Robot
G_GUN     = 0x0C  # Night Stalker Gun pickup
G_BULLET  = 0x0D  # Small energy bolt
G_SNAKE   = 0x0E  # Rounded Snafu trail block
G_HEART   = 0x0F  # Life heart
G_STAR    = 0x10  # Background star dot

CUSTOM_GLYPHS = {
    G_BLOCK:   ("####", "####", "####", "####", "####", "####", "####", "####"),
    G_BRICK:   ("####", "#.##", "#.##", "####", "####", "##.#", "##.#", "####"),
    G_CANNON:  (".#..", ".##.", "####", "####", "####", "#..#", "....", "...."),
    G_METEOR:  (".##.", "####", "##.#", "####", "####", ".##.", "....", "...."),
    G_SPINNER: ("#..#", ".##.", "####", ".##.", "#..#", ".##.", "....", "...."),
    G_UFO:     (".##.", "####", "#.##", "####", ".##.", "....", "....", "...."),
    G_LASER:   (".#..", ".#..", ".#..", ".#..", ".#..", ".#..", "....", "...."),
    G_EXPLODE: ("#..#", ".##.", "####", ".##.", "#..#", ".#.#", "....", "...."),
    G_MOUNT:   ("....", "....", ".#..", ".##.", "###.", "####", "####", "####"),
    G_HERO:    (".##.", ".##.", "####", ".##.", ".##.", "#..#", "#..#", "...."),
    G_ROBOT:   ("####", "#..#", "####", ".##.", "####", "#..#", "#..#", "...."),
    G_GUN:     ("....", "####", "####", "#...", "#...", "....", "....", "...."),
    G_BULLET:  ("....", "....", ".##.", ".##.", "....", "....", "....", "...."),
    G_SNAKE:   (".##.", "####", "####", "####", "####", "####", ".##.", "...."),
    G_HEART:   ("....", "#.#.", "####", "####", ".##.", ".#..", "....", "...."),
    G_STAR:    ("....", "....", "....", "..#.", "....", "....", "....", "...."),
}


def build_aquarius_chr_rom():
    rom = bytearray(1024)
    for ch in range(256):
        if ch in CUSTOM_GLYPHS:
            g = pack4x8(CUSTOM_GLYPHS[ch])
        elif 32 <= ch < 128:
            c = chr(ch).upper()
            g = pack4x8(ASCII_4X8.get(c, ASCII_4X8[" "]))
        elif 0x80 <= ch <= 0xBF:
            # Authentic 2x3 Aquarius Block-Mosaic Graphics! (bits 0..5 = 6 sub-blocks)
            m = ch & 0x3F
            r0 = ("##" if (m & 1) else "..") + ("##" if (m & 2) else "..")
            r1 = ("##" if (m & 4) else "..") + ("##" if (m & 8) else "..")
            r2 = ("##" if (m & 16) else "..") + ("##" if (m & 32) else "..")
            g = pack4x8((r0, r0, r0, r1, r1, r2, r2, r2))
        else:
            # Checkerboard / shaded bar tiles ($C0..$FF)
            if ch & 1:
                g = pack4x8(("#.#.", ".#.#", "#.#.", ".#.#", "#.#.", ".#.#", "#.#.", ".#.#"))
            else:
                g = pack4x8(("####", "####", "####", "####", "####", "####", "####", "####"))
        rom[ch * 4:ch * 4 + 4] = g
    return bytes(rom)


def emit_aq_helpers(a, var_base=0x39F0):
    """Reusable Z80 Mattel Aquarius screen/text/VSync/AY-3-8910 helpers."""
    V_RNG  = var_base + 0
    V_ATTR = var_base + 1

    # wait_vsync: wait for port $FD bit 0 high then low
    a.label("wait_vsync")
    a.in_a_n(0xFD); a.and_n(1); a.jr_z("wait_vsync")
    a.label("wv_2")
    a.in_a_n(0xFD); a.and_n(1); a.jr_nz("wv_2")
    a.ret()

    # ay_wr: B = reg (0..13), A = val -> writes Mini-Expander AY-3-8910 ($F7/$F6)
    a.label("ay_wr")
    a.push_af()
    a.ld_r_r("A", "B")
    a.out_n_a(0xF7)
    a.pop_af()
    a.out_n_a(0xF6)
    a.ret()

    # read_pad1 -> A = active-HIGH bits (b0=Dn, b1=Rt, b2=Up, b3=Lt, b4=Fire1, b5=Fire2)
    a.label("read_pad1")
    a.ld_r_n("A", 14); a.out_n_a(0xF7)
    a.in_a_n(0xF6); a.cpl(); a.ret()

    # read_pad2 -> A = active-HIGH bits
    a.label("read_pad2")
    a.ld_r_n("A", 15); a.out_n_a(0xF7)
    a.in_a_n(0xF6); a.cpl(); a.ret()

    # rand8 -> A
    a.label("rand8")
    a.ld_a_mem(V_RNG); a.or_r("A"); a.jr_nz("r8_ok"); a.ld_r_n("A", 0x9B)
    a.label("r8_ok")
    a.sla_a(); a.jr_nc("r8_nx"); a.xor_n(0x1D)
    a.label("r8_nx"); a.ld_mem_a(V_RNG); a.ret()

    # cls: A = fill char, E = color attr -> fills all 1024 bytes ($3000..$33FF & $3400..$37FF)
    a.label("cls")
    a.push_de()
    a.ld_hl_nn(0x3000); a.ld_de_nn(0x3001); a.ld_bc_nn(1023)
    a.ld_r_r("(HL)", "A"); a.ldir()
    a.pop_de()
    a.ld_r_r("A", "E")
    a.ld_hl_nn(0x3400); a.ld_de_nn(0x3401); a.ld_bc_nn(1023)
    a.ld_r_r("(HL)", "A"); a.ldir()
    a.ret()

    # cell_addr: B = x (0..39), C = y (0..23) -> HL = $3028 + y*40 + x (clobbers DE)
    a.label("cell_addr")
    a.ld_r_n("H", 0); a.ld_r_r("L", "C")
    a.ld_r_n("D", 0); a.ld_r_r("E", "C")
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_de()  # 5y
    a.add_hl_hl(); a.add_hl_hl(); a.add_hl_hl()  # 40y
    a.ld_r_n("D", 0); a.ld_r_r("E", "B"); a.add_hl_de()
    a.ld_de_nn(0x3028); a.add_hl_de()
    a.ret()

    # put_cell: B = x, C = y, A = char, (V_ATTR) = color attr
    a.label("put_cell")
    a.push_hl(); a.push_de(); a.push_af()
    a.call("cell_addr")
    a.pop_af()
    a.ld_r_r("(HL)", "A")
    a.ld_de_nn(0x0400); a.add_hl_de()
    a.ld_a_mem(V_ATTR); a.ld_r_r("(HL)", "A")
    a.pop_de(); a.pop_hl(); a.ret()

    # get_cell: B = x, C = y -> A = char at (x, y)
    a.label("get_cell")
    a.push_hl(); a.push_de()
    a.call("cell_addr")
    a.ld_r_r("A", "(HL)")
    a.pop_de(); a.pop_hl(); a.ret()

    # put_str: HL = null-term ASCII string, B = x, C = y, (V_ATTR) = attr
    a.label("put_str")
    a.push_bc()
    a.label("ps_lp")
    a.ld_r_r("A", "(HL)"); a.or_r("A"); a.jr_z("ps_end")
    a.inc_hl()
    a.call("put_cell")
    a.inc_r("B")
    a.jr("ps_lp")
    a.label("ps_end")
    a.pop_bc(); a.ret()

    # put_num2: A = 0..99, B = x, C = y, (V_ATTR) = attr
    a.label("put_num2")
    a.push_bc()
    a.ld_r_n("D", 0)
    a.label("pn2_div")
    a.cp_n(10); a.jr_c("pn2_out")
    a.sub_n(10); a.inc_r("D"); a.jr("pn2_div")
    a.label("pn2_out")
    a.ld_r_r("E", "A")
    a.ld_r_r("A", "D"); a.add_a_n(ord("0")); a.call("put_cell")
    a.inc_r("B")
    a.ld_r_r("A", "E"); a.add_a_n(ord("0")); a.call("put_cell")
    a.pop_bc(); a.ret()


# =============================================================================
# 1. Clean-Room Open Mattel Aquarius S2 BASIC ROM ($0000-$0FFF, 4 KiB)
# =============================================================================
def build_open_aq_os():
    a = Z80Asm(org=0x0000)
    V_ATTR = 0x39F1
    V_CX   = 0x3900
    V_CY   = 0x3901
    V_SFX  = 0x3902
    V_PREV = 0x3903

    a.di()
    a.ld_sp_nn(0x3FFE)
    # Check $E000 cartridge slot (magic 'A','Q' at $E000 -> jump $E002, or raw $F3/$C3/$31 -> jump $E000)
    a.ld_a_mem(0xE000)
    a.cp_n(ord("A")); a.jr_nz("chk_raw")
    a.ld_a_mem(0xE001); a.cp_n(ord("Q")); a.jr_nz("chk_raw")
    a.jp(0xE002)
    a.label("chk_raw")
    a.ld_a_mem(0xE000)
    a.cp_n(0xFF); a.jr_z("aq_basic")
    a.or_r("A"); a.jr_z("aq_basic")
    a.jp(0xE000)

    # ---- Iconic 1983 Mattel Aquarius Cyan-and-Black BASIC Screen! ----
    a.label("aq_basic")
    # Classic Aquarius light-cyan background ($06 = Black text on Cyan bg!)
    a.ld_r_n("A", 0x20); a.ld_r_n("E", 0x06); a.call("cls")

    # Top blue banner
    a.ld_r_n("A", 0x7B); a.ld_mem_a(V_ATTR)  # White on Dark Blue
    a.ld_r_n("B", 0); a.ld_r_n("C", 0); a.ld_hl_nn("s_b0"); a.call("put_str")
    a.ld_r_n("A", 0x06); a.ld_mem_a(V_ATTR)  # Black on Cyan
    a.ld_r_n("B", 1); a.ld_r_n("C", 2); a.ld_hl_nn("s_b1"); a.call("put_str")
    a.ld_r_n("B", 1); a.ld_r_n("C", 4); a.ld_hl_nn("s_b2"); a.call("put_str")
    a.ld_r_n("B", 1); a.ld_r_n("C", 6); a.ld_hl_nn("s_b3"); a.call("put_str")

    # 16-Color TEA1002 Palette Bar on row 8!
    a.ld_r_n("B", 4); a.ld_r_n("C", 8); a.ld_r_n("D", 0)
    a.label("aq_pbar")
    a.ld_r_r("A", "D"); a.sla_a(); a.sla_a(); a.sla_a(); a.sla_a(); a.or_r("D")
    a.ld_mem_a(V_ATTR)
    a.ld_r_n("A", G_BLOCK); a.call("put_cell"); a.inc_r("B")
    a.ld_r_n("A", G_BLOCK); a.call("put_cell"); a.inc_r("B")
    a.inc_r("D"); a.ld_r_r("A", "D"); a.cp_n(16); a.jr_c("aq_pbar")

    a.ld_r_n("A", 0x06); a.ld_mem_a(V_ATTR)
    a.ld_r_n("B", 1); a.ld_r_n("C", 10); a.ld_hl_nn("s_b4"); a.call("put_str")
    a.ld_r_n("B", 1); a.ld_r_n("C", 11); a.ld_hl_nn("s_b5"); a.call("put_str")
    a.ld_r_n("B", 1); a.ld_r_n("C", 13); a.ld_hl_nn("s_ok"); a.call("put_str")
    a.ld_r_n("A", 0x74); a.ld_mem_a(V_ATTR)  # White on Blue footer
    a.ld_r_n("B", 0); a.ld_r_n("C", 23); a.ld_hl_nn("s_hlp"); a.call("put_str")

    # Power-on Mini-Expander AY-3-8910 chord chime!
    a.ld_r_n("B", 7); a.ld_r_n("A", 0x38); a.call("ay_wr")
    a.ld_r_n("B", 0); a.ld_r_n("A", 214);  a.call("ay_wr")
    a.ld_r_n("B", 1); a.ld_r_n("A", 0);    a.call("ay_wr")
    a.ld_r_n("B", 2); a.ld_r_n("A", 142);  a.call("ay_wr")
    a.ld_r_n("B", 3); a.ld_r_n("A", 0);    a.call("ay_wr")
    a.ld_r_n("B", 8); a.ld_r_n("A", 11);   a.call("ay_wr")
    a.ld_r_n("B", 9); a.ld_r_n("A", 11);   a.call("ay_wr")
    a.ld_r_n("A", 18); a.ld_mem_a(V_SFX)

    a.ld_r_n("A", 1);  a.ld_mem_a(V_CX)
    a.ld_r_n("A", 15); a.ld_mem_a(V_CY)
    a.xor_r("A"); a.ld_mem_a(V_PREV)

    a.label("aq_bloop")
    a.call("wait_vsync")
    a.ld_a_mem(V_SFX); a.or_r("A"); a.jr_z("aq_nosfx")
    a.dec_r("A"); a.ld_mem_a(V_SFX); a.jr_nz("aq_nosfx")
    a.ld_r_n("B", 8); a.xor_r("A"); a.call("ay_wr")
    a.ld_r_n("B", 9); a.xor_r("A"); a.call("ay_wr")

    a.label("aq_nosfx")
    # Gamepad A button -> musical AY tone demo!
    a.call("read_pad1"); a.and_n(0x10); a.ld_r_r("E", "A")
    a.ld_a_mem(V_PREV); a.cpl(); a.and_r("E"); a.jr_z("aq_kbd")
    a.ld_r_n("B", 0); a.ld_r_n("A", 160); a.call("ay_wr")
    a.ld_r_n("B", 8); a.ld_r_n("A", 12);  a.call("ay_wr")
    a.ld_r_n("A", 10); a.ld_mem_a(V_SFX)
    a.label("aq_kbd")
    a.ld_r_r("A", "E"); a.ld_mem_a(V_PREV)

    # PS/2 fast ASCII typing ($F0/$F1)
    a.in_a_n(0xF0); a.or_r("A"); a.jr_z("aq_bloop")
    a.in_a_n(0xF1)
    a.cp_n(13); a.jr_nz("aq_prch")
    a.ld_r_n("A", 1); a.ld_mem_a(V_CX)
    a.ld_a_mem(V_CY); a.inc_r("A"); a.cp_n(22); a.jr_c("aq_cyok"); a.ld_r_n("A", 15)
    a.label("aq_cyok"); a.ld_mem_a(V_CY); a.jp("aq_bloop")

    a.label("aq_prch")
    a.push_af()
    a.ld_r_n("A", 0x06); a.ld_mem_a(V_ATTR)
    a.ld_a_mem(V_CX); a.ld_r_r("B", "A")
    a.ld_a_mem(V_CY); a.ld_r_r("C", "A")
    a.pop_af()
    a.call("put_cell")
    a.ld_a_mem(V_CX); a.inc_r("A"); a.cp_n(38); a.jr_c("aq_cxok"); a.ld_r_n("A", 1)
    a.label("aq_cxok"); a.ld_mem_a(V_CX)
    a.ld_r_n("B", 0); a.ld_r_n("A", 110); a.call("ay_wr")
    a.ld_r_n("B", 8); a.ld_r_n("A", 9);   a.call("ay_wr")
    a.ld_r_n("A", 3); a.ld_mem_a(V_SFX)
    a.jp("aq_bloop")

    a.label("s_b0");  a.db("   MATTEL ELECTRONICS AQUARIUS (1983)   \x00")
    a.label("s_b1");  a.db("OPEN S2 BASIC + 16K MINI-EXPANDER\x00")
    a.label("s_b2");  a.db("Z80A 3.58MHZ TEA1002 16-COL AY-3-8910\x00")
    a.label("s_b3");  a.db("16-COLOR TEA1002 PALETTE:\x00")
    a.label("s_b4");  a.db("10 PRINT \"MATTEL AQUARIUS 1983\"\x00")
    a.label("s_b5");  a.db("20 POKE 12328,1:GOTO 10\x00")
    a.label("s_ok");  a.db("OK\x00")
    a.label("s_hlp"); a.db(" A:CHIME   TYPE:PS2   SELECT:GAME MENU  \x00")

    emit_aq_helpers(a, var_base=0x39F0)
    return a.link(size=2048, fill=0xFF)


# =============================================================================
# 2. ASTROSM.BIN — Astrosmash '83 (Mattel Aquarius Flagship Arcade Cartridge!)
#    - Deep midnight sky + green mountain silhouette + 4 simultaneous falling
#      Meteors / Spinners / UFOs + rapid laser cannon + AY-3-8910 arcade audio!
# =============================================================================
def build_astrosmash():
    a = Z80Asm(org=0xE000)
    a.db("AQ")  # Clean boot sentinel

    V_ATTR  = 0x39F1
    V_PX    = 0x3900  # Cannon X (1..38)
    V_BX    = 0x3901  # Laser X
    V_BY    = 0x3902  # Laser Y (0=inactive)
    V_SCORE = 0x3903
    V_LIVES = 0x3904
    V_WAVE  = 0x3905
    V_FRAME = 0x3906
    V_SFX_T = 0x3907
    V_MUS_I = 0x3908
    # 4 Enemies @ $3910 (4 bytes each: x, y, type[0=meteor,1=spinner,2=ufo], alive)
    V_EN    = 0x3910
    V_EI    = 0x3920

    a.di()
    a.ld_sp_nn(0x3FFE)
    # AY-3-8910 init: enable Tone A/B/C + Noise on C
    a.ld_r_n("B", 7); a.ld_r_n("A", 0x18); a.call("ay_wr")
    a.ld_r_n("B", 6); a.ld_r_n("A", 14);   a.call("ay_wr")
    a.ld_r_n("B", 8); a.ld_r_n("A", 0);    a.call("ay_wr")
    a.ld_r_n("B", 9); a.ld_r_n("A", 0);    a.call("ay_wr")
    a.ld_r_n("B", 10); a.ld_r_n("A", 0);   a.call("ay_wr")

    # Black sky ($70 = White on Black)
    a.ld_r_n("A", 0x20); a.ld_r_n("E", 0x70); a.call("cls")

    # Starfield dots
    a.ld_r_n("A", 0x80); a.ld_mem_a(V_ATTR)  # Light grey on Black
    a.ld_r_n("E", 24)
    a.label("as_st")
    a.call("rand8"); a.and_n(31); a.add_a_n(4); a.ld_r_r("B", "A")
    a.call("rand8"); a.and_n(15); a.add_a_n(2); a.ld_r_r("C", "A")
    a.ld_r_n("A", G_STAR); a.call("put_cell")
    a.dec_r("E"); a.jr_nz("as_st")

    # Green mountain silhouette on row 22 & ground floor on row 23!
    a.ld_r_n("A", 0x20); a.ld_mem_a(V_ATTR)  # Green on Black
    a.ld_r_n("B", 0); a.ld_r_n("C", 22)
    a.label("as_mt")
    a.ld_r_n("A", G_MOUNT); a.call("put_cell")
    a.inc_r("B"); a.ld_r_r("A", "B"); a.cp_n(40); a.jr_c("as_mt")

    a.ld_r_n("A", 0xD2); a.ld_mem_a(V_ATTR)  # Light Green on Green ground
    a.ld_r_n("B", 0); a.ld_r_n("C", 23)
    a.label("as_gr")
    a.ld_r_n("A", G_BLOCK); a.call("put_cell")
    a.inc_r("B"); a.ld_r_r("A", "B"); a.cp_n(40); a.jr_c("as_gr")

    # Init state
    a.ld_r_n("A", 20); a.ld_mem_a(V_PX)
    a.xor_r("A"); a.ld_mem_a(V_BY); a.ld_mem_a(V_SCORE); a.ld_mem_a(V_FRAME)
    a.ld_mem_a(V_SFX_T); a.ld_mem_a(V_MUS_I)
    a.ld_r_n("A", 3); a.ld_mem_a(V_LIVES)
    a.ld_r_n("A", 1); a.ld_mem_a(V_WAVE)

    # Seed 4 initial enemies
    a.ld_hl_nn("as_en_init"); a.ld_de_nn(V_EN); a.ld_bc_nn(16); a.ldir()
    a.call("as_draw_hud")

    # ---- Main 60 Hz Loop ----
    a.label("as_loop")
    a.call("wait_vsync")
    a.ld_a_mem(V_FRAME); a.inc_r("A"); a.ld_mem_a(V_FRAME)
    a.call("as_audio_tick")

    # Erase cannon on row 21
    a.ld_r_n("A", 0x70); a.ld_mem_a(V_ATTR)
    a.ld_a_mem(V_PX); a.ld_r_r("B", "A"); a.ld_r_n("C", 21)
    a.ld_r_n("A", 0x20); a.call("put_cell")

    # Read P1 Controller (active-HIGH: b1=Rt, b3=Lt, b4=Fire)
    a.call("read_pad1"); a.ld_r_r("D", "A")
    a.ld_a_mem(V_FRAME); a.and_n(1); a.jr_nz("as_fire")
    a.ld_r_r("A", "D"); a.bit_a(3); a.jr_z("as_nr")
    a.ld_a_mem(V_PX); a.cp_n(2); a.jr_c("as_nr"); a.dec_r("A"); a.ld_mem_a(V_PX)
    a.label("as_nr")
    a.ld_r_r("A", "D"); a.bit_a(1); a.jr_z("as_fire")
    a.ld_a_mem(V_PX); a.cp_n(38); a.jr_nc("as_fire"); a.inc_r("A"); a.ld_mem_a(V_PX)

    a.label("as_fire")
    a.ld_r_r("A", "D"); a.bit_a(4); a.jr_z("as_bul")
    a.ld_a_mem(V_BY); a.or_r("A"); a.jr_nz("as_bul")
    a.ld_a_mem(V_PX); a.ld_mem_a(V_BX)
    a.ld_r_n("A", 20); a.ld_mem_a(V_BY)
    # Laser pew on AY Tone A!
    a.ld_r_n("B", 0); a.ld_r_n("A", 95); a.call("ay_wr")
    a.ld_r_n("B", 1); a.ld_r_n("A", 0);  a.call("ay_wr")
    a.ld_r_n("B", 8); a.ld_r_n("A", 13); a.call("ay_wr")
    a.ld_r_n("A", 6); a.ld_mem_a(V_SFX_T)

    # Update Laser Bolt (moves up 1 row/frame!)
    a.label("as_bul")
    a.ld_a_mem(V_BY); a.or_r("A"); a.jr_z("as_enemies")
    a.ld_r_n("A", 0x70); a.ld_mem_a(V_ATTR)
    a.ld_a_mem(V_BX); a.ld_r_r("B", "A"); a.ld_a_mem(V_BY); a.ld_r_r("C", "A")
    a.ld_r_n("A", 0x20); a.call("put_cell")
    a.ld_a_mem(V_BY); a.dec_r("A"); a.ld_mem_a(V_BY)
    a.cp_n(2); a.jr_nc("as_bchk")
    a.xor_r("A"); a.ld_mem_a(V_BY); a.jr("as_enemies")

    # Check laser hit against all 4 enemies
    a.label("as_bchk")
    a.call("as_check_hit")
    a.ld_a_mem(V_BY); a.or_r("A"); a.jr_z("as_enemies")
    a.ld_r_n("A", 0x30); a.ld_mem_a(V_ATTR)  # Bright Yellow laser on Black
    a.ld_a_mem(V_BX); a.ld_r_r("B", "A"); a.ld_a_mem(V_BY); a.ld_r_r("C", "A")
    a.ld_r_n("A", G_LASER); a.call("put_cell")

    # Update all 4 Falling Enemies every 8th frame
    a.label("as_enemies")
    a.ld_a_mem(V_FRAME); a.and_n(7); a.jr_nz("as_draw_c")
    a.xor_r("A"); a.ld_mem_a(V_EI)
    a.label("as_elp")
    a.ld_a_mem(V_EI); a.call("as_step_enemy")
    a.ld_a_mem(V_EI); a.inc_r("A"); a.ld_mem_a(V_EI)
    a.cp_n(4); a.jr_c("as_elp")

    # Draw Player Laser Cannon (Cyan on Black)
    a.label("as_draw_c")
    a.ld_r_n("A", 0x60); a.ld_mem_a(V_ATTR)
    a.ld_a_mem(V_PX); a.ld_r_r("B", "A"); a.ld_r_n("C", 21)
    a.ld_r_n("A", G_CANNON); a.call("put_cell")
    a.jp("as_loop")

    # ---- Subroutines ----
    a.label("as_check_hit")
    a.ld_hl_nn(V_EN); a.ld_r_n("E", 4)
    a.label("ach_lp")
    a.ld_r_r("B", "(HL)"); a.inc_hl()  # ex
    a.ld_r_r("C", "(HL)"); a.inc_hl()  # ey
    a.inc_hl()                          # etype
    a.ld_r_r("A", "(HL)"); a.or_r("A"); a.jr_z("ach_nx")
    a.ld_a_mem(V_BX); a.sub_r("B"); a.add_a_n(1); a.cp_n(3); a.jr_nc("ach_nx")
    a.ld_a_mem(V_BY); a.sub_r("C"); a.add_a_n(1); a.cp_n(3); a.jr_nc("ach_nx")
    # HIT! Respawn enemy at top, score +2, explosion sound!
    a.push_hl(); a.push_bc()
    a.ld_r_n("A", 0x70); a.ld_mem_a(V_ATTR); a.ld_r_n("A", 0x20); a.call("put_cell")
    a.xor_r("A"); a.ld_mem_a(V_BY)
    a.ld_a_mem(V_SCORE); a.add_a_n(2); a.ld_mem_a(V_SCORE)
    a.call("as_draw_hud")
    a.ld_r_n("B", 10); a.ld_r_n("A", 14); a.call("ay_wr")
    a.ld_r_n("A", 9); a.ld_mem_a(V_SFX_T)
    a.pop_bc(); a.pop_hl()
    a.dec_hl(); a.dec_hl(); a.dec_hl()
    a.call("rand8"); a.and_n(31); a.add_a_n(4); a.ld_r_r("(HL)", "A"); a.inc_hl()
    a.ld_r_n("(HL)", 2); a.inc_hl(); a.inc_hl()
    a.ret()
    a.label("ach_nx")
    a.inc_hl(); a.dec_r("E"); a.jr_nz("ach_lp")
    a.ret()

    a.label("as_step_enemy")
    a.sla_a(); a.sla_a()
    a.ld_r_n("H", 0); a.ld_r_r("L", "A"); a.ld_de_nn(V_EN); a.add_hl_de()
    a.push_hl()
    a.ld_r_r("B", "(HL)"); a.inc_hl()
    a.ld_r_r("C", "(HL)"); a.inc_hl()
    a.ld_r_r("D", "(HL)")
    # Erase old position
    a.ld_r_n("A", 0x70); a.ld_mem_a(V_ATTR); a.ld_r_n("A", 0x20); a.call("put_cell")
    a.inc_r("C")
    a.ld_r_r("A", "C"); a.cp_n(21); a.jr_c("ase_ok")
    # Hit ground -> respawn at top!
    a.call("rand8"); a.and_n(31); a.add_a_n(4); a.ld_r_r("B", "A")
    a.ld_r_n("C", 2)
    a.label("ase_ok")
    a.pop_hl()
    a.ld_r_r("(HL)", "B"); a.inc_hl()
    a.ld_r_r("(HL)", "C")
    # Choose glyph & color by type D (0=Orange Meteor, 1=Magenta Spinner, 2=Cyan UFO)
    a.ld_r_r("A", "D"); a.or_r("A"); a.jr_nz("ase_t1")
    a.ld_r_n("A", 0xE0); a.ld_mem_a(V_ATTR); a.ld_r_n("A", G_METEOR); a.jr("ase_dr")
    a.label("ase_t1"); a.cp_n(1); a.jr_nz("ase_t2")
    a.ld_r_n("A", 0xA0); a.ld_mem_a(V_ATTR); a.ld_r_n("A", G_SPINNER); a.jr("ase_dr")
    a.label("ase_t2")
    a.ld_r_n("A", 0x60); a.ld_mem_a(V_ATTR); a.ld_r_n("A", G_UFO)
    a.label("ase_dr")
    a.call("put_cell")
    a.ret()

    a.label("as_draw_hud")
    a.ld_r_n("A", 0x3B); a.ld_mem_a(V_ATTR)  # Yellow on Dark Blue top bar
    a.ld_r_n("B", 0); a.ld_r_n("C", 0); a.ld_hl_nn("s_hud"); a.call("put_str")
    a.ld_r_n("A", 0x7B); a.ld_mem_a(V_ATTR)
    a.ld_a_mem(V_SCORE); a.ld_r_n("B", 7); a.ld_r_n("C", 0); a.call("put_num2")
    a.ld_a_mem(V_LIVES); a.ld_r_n("B", 37); a.ld_r_n("C", 0); a.call("put_num2")
    a.ret()

    a.label("as_audio_tick")
    a.ld_a_mem(V_SFX_T); a.or_r("A"); a.jr_z("asa_mus")
    a.dec_r("A"); a.ld_mem_a(V_SFX_T); a.jr_nz("asa_mus")
    a.ld_r_n("B", 8); a.xor_r("A"); a.call("ay_wr")
    a.ld_r_n("B", 10); a.xor_r("A"); a.call("ay_wr")
    a.label("asa_mus")
    a.ld_a_mem(V_FRAME); a.and_n(0x0F); a.ret_nz()
    a.ld_a_mem(V_MUS_I); a.inc_r("A"); a.and_n(7); a.ld_mem_a(V_MUS_I)
    a.ld_r_n("H", 0); a.ld_r_r("L", "A"); a.ld_de_nn("as_bass"); a.add_hl_de()
    a.ld_r_r("A", "(HL)"); a.ld_r_n("B", 2); a.call("ay_wr")
    a.ld_r_n("B", 3); a.ld_r_n("A", 2); a.call("ay_wr")
    a.ld_r_n("B", 9); a.ld_r_n("A", 8); a.call("ay_wr")
    a.ret()

    a.label("as_en_init")
    a.db(8, 3, 0, 1,  16, 6, 1, 1,  25, 4, 2, 1,  32, 9, 0, 1)
    a.label("as_bass")
    a.db(180, 150, 120, 150, 180, 90, 120, 140)
    a.label("s_hud")
    a.db(" SCORE:00    ASTROSMASH '83    LIVES:03 \x00")

    emit_aq_helpers(a, var_base=0x39F0)
    return a.link(size=4096, fill=0xFF)


# =============================================================================
# 3. STALKER.BIN — Night Stalker (1983 Mattel Aquarius Maze Shooter!)
#    - Classic Blue-brick maze with central safe bunker + Red & Grey Robots!
#    - Move freely in corridors, fire directional laser bolts, blast robots!
# =============================================================================
def build_stalker():
    a = Z80Asm(org=0xE000)
    a.db("AQ")

    V_ATTR  = 0x39F1
    V_PX    = 0x3900
    V_PY    = 0x3901
    V_DIR   = 0x3902  # 0=U, 1=R, 2=D, 3=L
    V_BX    = 0x3903
    V_BY    = 0x3904
    V_BDX   = 0x3905
    V_BDY   = 0x3906
    V_BA    = 0x3907
    V_R1X   = 0x3908
    V_R1Y   = 0x3909
    V_R2X   = 0x390A
    V_R2Y   = 0x390B
    V_SCORE = 0x390C
    V_LIVES = 0x390D
    V_FRAME = 0x390E
    V_SFX_T = 0x390F
    V_PREV  = 0x3910

    a.di()
    a.ld_sp_nn(0x3FFE)
    a.ld_r_n("B", 7); a.ld_r_n("A", 0x18); a.call("ay_wr")
    a.ld_r_n("B", 6); a.ld_r_n("A", 12);   a.call("ay_wr")

    a.ld_r_n("A", 0x20); a.ld_r_n("E", 0x70); a.call("cls")
    a.call("ns_draw_maze")

    a.ld_r_n("A", 20); a.ld_mem_a(V_PX)
    a.ld_r_n("A", 12); a.ld_mem_a(V_PY)
    a.ld_r_n("A", 1);  a.ld_mem_a(V_DIR)
    a.xor_r("A"); a.ld_mem_a(V_BA); a.ld_mem_a(V_SCORE); a.ld_mem_a(V_FRAME)
    a.ld_mem_a(V_SFX_T); a.ld_mem_a(V_PREV)
    a.ld_r_n("A", 3);  a.ld_mem_a(V_LIVES)
    a.ld_r_n("A", 4);  a.ld_mem_a(V_R1X); a.ld_r_n("A", 4);  a.ld_mem_a(V_R1Y)
    a.ld_r_n("A", 35); a.ld_mem_a(V_R2X); a.ld_r_n("A", 19); a.ld_mem_a(V_R2Y)
    a.call("ns_draw_hud")

    # ---- Main 60 Hz Loop ----
    a.label("ns_loop")
    a.call("wait_vsync")
    a.ld_a_mem(V_FRAME); a.inc_r("A"); a.ld_mem_a(V_FRAME)
    a.call("ns_audio_tick")

    # Move player every 4th frame
    a.ld_a_mem(V_FRAME); a.and_n(3); a.jp_nz("ns_bul")
    a.call("read_pad1"); a.ld_r_r("D", "A")
    # Erase player
    a.ld_r_n("A", 0x70); a.ld_mem_a(V_ATTR)
    a.ld_a_mem(V_PX); a.ld_r_r("B", "A"); a.ld_a_mem(V_PY); a.ld_r_r("C", "A")
    a.ld_r_n("A", 0x20); a.call("put_cell")

    a.ld_r_r("A", "D"); a.bit_a(2); a.jr_z("ns_nd")  # Up
    a.xor_r("A"); a.ld_mem_a(V_DIR)
    a.dec_r("C"); a.call("get_cell"); a.cp_n(G_BRICK); a.jr_z("ns_u_blk")
    a.ld_r_r("A", "C"); a.ld_mem_a(V_PY); a.jr("ns_fire")
    a.label("ns_u_blk"); a.inc_r("C")

    a.label("ns_nd")
    a.ld_r_r("A", "D"); a.bit_a(0); a.jr_z("ns_nl")  # Down
    a.ld_r_n("A", 2); a.ld_mem_a(V_DIR)
    a.inc_r("C"); a.call("get_cell"); a.cp_n(G_BRICK); a.jr_z("ns_d_blk")
    a.ld_r_r("A", "C"); a.ld_mem_a(V_PY); a.jr("ns_fire")
    a.label("ns_d_blk"); a.dec_r("C")

    a.label("ns_nl")
    a.ld_r_r("A", "D"); a.bit_a(3); a.jr_z("ns_nr")  # Left
    a.ld_r_n("A", 3); a.ld_mem_a(V_DIR)
    a.dec_r("B"); a.call("get_cell"); a.cp_n(G_BRICK); a.jr_z("ns_l_blk")
    a.ld_r_r("A", "B"); a.ld_mem_a(V_PX); a.jr("ns_fire")
    a.label("ns_l_blk"); a.inc_r("B")

    a.label("ns_nr")
    a.ld_r_r("A", "D"); a.bit_a(1); a.jr_z("ns_fire")  # Right
    a.ld_r_n("A", 1); a.ld_mem_a(V_DIR)
    a.inc_r("B"); a.call("get_cell"); a.cp_n(G_BRICK); a.jr_z("ns_r_blk")
    a.ld_r_r("A", "B"); a.ld_mem_a(V_PX)
    a.label("ns_r_blk")

    # Fire laser in facing direction
    a.label("ns_fire")
    a.ld_r_r("A", "D"); a.bit_a(4); a.jp_z("ns_bul")
    a.ld_a_mem(V_BA); a.or_r("A"); a.jp_nz("ns_bul")
    a.ld_r_n("A", 1); a.ld_mem_a(V_BA)
    a.ld_a_mem(V_PX); a.ld_mem_a(V_BX)
    a.ld_a_mem(V_PY); a.ld_mem_a(V_BY)
    a.ld_a_mem(V_DIR)
    a.or_r("A"); a.jr_nz("nsf1")
    a.xor_r("A"); a.ld_mem_a(V_BDX); a.ld_r_n("A", 0xFF); a.ld_mem_a(V_BDY); a.jr("ns_fsfx")
    a.label("nsf1"); a.cp_n(1); a.jr_nz("nsf2")
    a.ld_r_n("A", 1); a.ld_mem_a(V_BDX); a.xor_r("A"); a.ld_mem_a(V_BDY); a.jr("ns_fsfx")
    a.label("nsf2"); a.cp_n(2); a.jr_nz("nsf3")
    a.xor_r("A"); a.ld_mem_a(V_BDX); a.ld_r_n("A", 1); a.ld_mem_a(V_BDY); a.jr("ns_fsfx")
    a.label("nsf3")
    a.ld_r_n("A", 0xFF); a.ld_mem_a(V_BDX); a.xor_r("A"); a.ld_mem_a(V_BDY)
    a.label("ns_fsfx")
    a.ld_r_n("B", 0); a.ld_r_n("A", 75); a.call("ay_wr")
    a.ld_r_n("B", 1); a.ld_r_n("A", 0);  a.call("ay_wr")
    a.ld_r_n("B", 8); a.ld_r_n("A", 12); a.call("ay_wr")
    a.ld_r_n("A", 5); a.ld_mem_a(V_SFX_T)

    # Update Bullet
    a.label("ns_bul")
    a.ld_a_mem(V_BA); a.or_r("A"); a.jr_z("ns_bots")
    a.ld_r_n("A", 0x70); a.ld_mem_a(V_ATTR)
    a.ld_a_mem(V_BX); a.ld_r_r("B", "A"); a.ld_a_mem(V_BY); a.ld_r_r("C", "A")
    a.ld_r_n("A", 0x20); a.call("put_cell")
    a.ld_a_mem(V_BDX); a.add_a_r("B"); a.ld_r_r("B", "A"); a.ld_mem_a(V_BX)
    a.ld_a_mem(V_BDY); a.add_a_r("C"); a.ld_r_r("C", "A"); a.ld_mem_a(V_BY)
    a.call("get_cell"); a.cp_n(G_BRICK); a.jr_nz("ns_bh1")
    a.xor_r("A"); a.ld_mem_a(V_BA); a.jr("ns_bots")

    # Hit Robot 1?
    a.label("ns_bh1")
    a.ld_a_mem(V_R1X); a.cp_r("B"); a.jr_nz("ns_bh2")
    a.ld_a_mem(V_R1Y); a.cp_r("C"); a.jr_nz("ns_bh2")
    a.xor_r("A"); a.ld_mem_a(V_BA)
    a.ld_r_n("A", 4); a.ld_mem_a(V_R1X); a.ld_r_n("A", 4); a.ld_mem_a(V_R1Y)
    a.call("ns_kill_bot"); a.jr("ns_bots")

    # Hit Robot 2?
    a.label("ns_bh2")
    a.ld_a_mem(V_R2X); a.cp_r("B"); a.jr_nz("ns_bdr")
    a.ld_a_mem(V_R2Y); a.cp_r("C"); a.jr_nz("ns_bdr")
    a.xor_r("A"); a.ld_mem_a(V_BA)
    a.ld_r_n("A", 35); a.ld_mem_a(V_R2X); a.ld_r_n("A", 19); a.ld_mem_a(V_R2Y)
    a.call("ns_kill_bot"); a.jr("ns_bots")

    a.label("ns_bdr")
    a.ld_r_n("A", 0x30); a.ld_mem_a(V_ATTR)
    a.ld_r_n("A", G_BULLET); a.call("put_cell")

    # Chase Robots every 16 frames
    a.label("ns_bots")
    a.ld_a_mem(V_FRAME); a.and_n(15); a.jr_nz("ns_draw_all")
    a.ld_hl_nn(V_R1X); a.call("ns_chase")
    a.ld_hl_nn(V_R2X); a.call("ns_chase")

    # Draw Robots + Hero
    a.label("ns_draw_all")
    a.ld_r_n("A", 0x80); a.ld_mem_a(V_ATTR)  # Grey Robot 1
    a.ld_a_mem(V_R1X); a.ld_r_r("B", "A"); a.ld_a_mem(V_R1Y); a.ld_r_r("C", "A")
    a.ld_r_n("A", G_ROBOT); a.call("put_cell")
    a.ld_r_n("A", 0x10); a.ld_mem_a(V_ATTR)  # Red Robot 2
    a.ld_a_mem(V_R2X); a.ld_r_r("B", "A"); a.ld_a_mem(V_R2Y); a.ld_r_r("C", "A")
    a.ld_r_n("A", G_ROBOT); a.call("put_cell")
    a.ld_r_n("A", 0xD0); a.ld_mem_a(V_ATTR)  # Light Green Hero
    a.ld_a_mem(V_PX); a.ld_r_r("B", "A"); a.ld_a_mem(V_PY); a.ld_r_r("C", "A")
    a.ld_r_n("A", G_HERO); a.call("put_cell")
    a.jp("ns_loop")

    # ---- Subroutines ----
    a.label("ns_kill_bot")
    a.ld_a_mem(V_SCORE); a.add_a_n(5); a.ld_mem_a(V_SCORE)
    a.call("ns_draw_hud")
    a.ld_r_n("B", 10); a.ld_r_n("A", 14); a.call("ay_wr")
    a.ld_r_n("A", 10); a.ld_mem_a(V_SFX_T)
    a.ret()

    a.label("ns_chase")
    a.push_hl()
    a.ld_r_r("B", "(HL)"); a.inc_hl(); a.ld_r_r("C", "(HL)")
    a.ld_r_n("A", 0x70); a.ld_mem_a(V_ATTR); a.ld_r_n("A", 0x20); a.call("put_cell")
    a.ld_a_mem(V_PX); a.cp_r("B"); a.jr_z("nc_y"); a.jr_c("nc_l")
    a.inc_r("B"); a.call("get_cell"); a.cp_n(G_BRICK); a.jr_nz("nc_y"); a.dec_r("B"); a.jr("nc_y")
    a.label("nc_l")
    a.dec_r("B"); a.call("get_cell"); a.cp_n(G_BRICK); a.jr_nz("nc_y"); a.inc_r("B")
    a.label("nc_y")
    a.ld_a_mem(V_PY); a.cp_r("C"); a.jr_z("nc_st"); a.jr_c("nc_u")
    a.inc_r("C"); a.call("get_cell"); a.cp_n(G_BRICK); a.jr_nz("nc_st"); a.dec_r("C"); a.jr("nc_st")
    a.label("nc_u")
    a.dec_r("C"); a.call("get_cell"); a.cp_n(G_BRICK); a.jr_nz("nc_st"); a.inc_r("C")
    a.label("nc_st")
    a.pop_hl()
    a.ld_r_r("(HL)", "B"); a.inc_hl(); a.ld_r_r("(HL)", "C")
    a.ret()

    a.label("ns_draw_maze")
    a.ld_r_n("A", 0x4B); a.ld_mem_a(V_ATTR)  # Blue brick on Dark Blue
    # Outer border (rows 1..23, cols 0..39)
    a.ld_r_n("B", 0)
    a.label("ndm_tb")
    a.ld_r_n("C", 1);  a.ld_r_n("A", G_BRICK); a.call("put_cell")
    a.ld_r_n("C", 23); a.ld_r_n("A", G_BRICK); a.call("put_cell")
    a.inc_r("B"); a.ld_r_r("A", "B"); a.cp_n(40); a.jr_c("ndm_tb")
    a.ld_r_n("C", 1)
    a.label("ndm_lr")
    a.ld_r_n("B", 0);  a.ld_r_n("A", G_BRICK); a.call("put_cell")
    a.ld_r_n("B", 39); a.ld_r_n("A", G_BRICK); a.call("put_cell")
    a.inc_r("C"); a.ld_r_r("A", "C"); a.cp_n(24); a.jr_c("ndm_lr")
    # Classic Night Stalker central bunker + 4 interior pillars
    for bx in range(15, 25):
        if bx not in (19, 20):
            a.ld_r_n("B", bx); a.ld_r_n("C", 9);  a.ld_r_n("A", G_BRICK); a.call("put_cell")
            a.ld_r_n("B", bx); a.ld_r_n("C", 15); a.ld_r_n("A", G_BRICK); a.call("put_cell")
    for px in (7, 8, 9, 30, 31, 32):
        for py in (5, 6, 17, 18):
            a.ld_r_n("B", px); a.ld_r_n("C", py); a.ld_r_n("A", G_BRICK); a.call("put_cell")
    # Glowing yellow ammo pickup
    a.ld_r_n("A", 0x30); a.ld_mem_a(V_ATTR)
    a.ld_r_n("B", 20); a.ld_r_n("C", 5); a.ld_r_n("A", G_GUN); a.call("put_cell")
    a.ret()

    a.label("ns_draw_hud")
    a.ld_r_n("A", 0x6B); a.ld_mem_a(V_ATTR)
    a.ld_r_n("B", 0); a.ld_r_n("C", 0); a.ld_hl_nn("s_hud"); a.call("put_str")
    a.ld_r_n("A", 0x7B); a.ld_mem_a(V_ATTR)
    a.ld_a_mem(V_SCORE); a.ld_r_n("B", 7); a.ld_r_n("C", 0); a.call("put_num2")
    a.ld_a_mem(V_LIVES); a.ld_r_n("B", 37); a.ld_r_n("C", 0); a.call("put_num2")
    a.ret()

    a.label("ns_audio_tick")
    a.ld_a_mem(V_SFX_T); a.or_r("A"); a.jr_z("nsa_hb")
    a.dec_r("A"); a.ld_mem_a(V_SFX_T); a.jr_nz("nsa_hb")
    a.ld_r_n("B", 8); a.xor_r("A"); a.call("ay_wr")
    a.ld_r_n("B", 10); a.xor_r("A"); a.call("ay_wr")
    # Iconic Night Stalker suspenseful heartbeat thump on AY Tone B!
    a.label("nsa_hb")
    a.ld_a_mem(V_FRAME); a.and_n(31)
    a.cp_n(0); a.jr_z("nhb_on")
    a.cp_n(6); a.jr_z("nhb_on2")
    a.cp_n(4); a.jr_z("nhb_off")
    a.cp_n(10); a.jr_z("nhb_off")
    a.ret()
    a.label("nhb_on")
    a.ld_r_n("B", 2); a.ld_r_n("A", 180); a.call("ay_wr")
    a.ld_r_n("B", 3); a.ld_r_n("A", 4);   a.call("ay_wr")
    a.ld_r_n("B", 9); a.ld_r_n("A", 11);  a.call("ay_wr"); a.ret()
    a.label("nhb_on2")
    a.ld_r_n("B", 2); a.ld_r_n("A", 240); a.call("ay_wr")
    a.ld_r_n("B", 3); a.ld_r_n("A", 4);   a.call("ay_wr")
    a.ld_r_n("B", 9); a.ld_r_n("A", 9);   a.call("ay_wr"); a.ret()
    a.label("nhb_off")
    a.ld_r_n("B", 9); a.xor_r("A"); a.call("ay_wr"); a.ret()

    a.label("s_hud")
    a.db(" SCORE:00   NIGHT STALKER '83  LIVES:03 \x00")

    emit_aq_helpers(a, var_base=0x39F0)
    return a.link(size=4096, fill=0xFF)


# =============================================================================
# 4. SNAFU.BIN — Aqua Snafu (1983 Mattel 4-Trail 16-Color Light-Cycle Arena!)
#    - 1P vs 3 Smart AI OR 2P Co-op / UzeNet Lockstep Netplay!
# =============================================================================
def build_snafu():
    a = Z80Asm(org=0xE000)
    a.db("AQ")

    V_ATTR  = 0x39F1
    V_CYC   = 0x3900  # 4 trails x 4 B: x, y, dir(0=U,1=R,2=D,3=L), alive
    V_P1SC  = 0x3910
    V_P2SC  = 0x3911
    V_P2HUM = 0x3912
    V_FRAME = 0x3913
    V_PAUSE = 0x3914
    V_SFX_T = 0x3915
    V_MUS_I = 0x3916
    V_CUR   = 0x3917

    a.di()
    a.ld_sp_nn(0x3FFE)
    a.ld_r_n("B", 7); a.ld_r_n("A", 0x18); a.call("ay_wr")
    a.ld_r_n("B", 6); a.ld_r_n("A", 16);   a.call("ay_wr")

    a.xor_r("A")
    a.ld_mem_a(V_P1SC); a.ld_mem_a(V_P2SC); a.ld_mem_a(V_P2HUM)
    a.ld_mem_a(V_FRAME); a.ld_mem_a(V_SFX_T); a.ld_mem_a(V_MUS_I)

    a.label("sn_round")
    a.xor_r("A"); a.ld_mem_a(V_PAUSE)
    a.ld_r_n("A", 0x20); a.ld_r_n("E", 0x7B); a.call("cls")  # White on Dark Blue arena!

    # Border walls (Orange on Dark Blue)
    a.ld_r_n("A", 0xEB); a.ld_mem_a(V_ATTR)
    a.ld_r_n("B", 0)
    a.label("snb_tb")
    a.ld_r_n("C", 1);  a.ld_r_n("A", G_BRICK); a.call("put_cell")
    a.ld_r_n("C", 23); a.ld_r_n("A", G_BRICK); a.call("put_cell")
    a.inc_r("B"); a.ld_r_r("A", "B"); a.cp_n(40); a.jr_c("snb_tb")
    a.ld_r_n("C", 1)
    a.label("snb_lr")
    a.ld_r_n("B", 0);  a.ld_r_n("A", G_BRICK); a.call("put_cell")
    a.ld_r_n("B", 39); a.ld_r_n("A", G_BRICK); a.call("put_cell")
    a.inc_r("C"); a.ld_r_r("A", "C"); a.cp_n(24); a.jr_c("snb_lr")

    a.call("sn_draw_hud")
    a.ld_hl_nn("sn_init_tbl"); a.ld_de_nn(V_CYC); a.ld_bc_nn(16); a.ldir()

    # ---- Main 60 Hz Loop ----
    a.label("sn_loop")
    a.call("wait_vsync")
    a.ld_a_mem(V_FRAME); a.inc_r("A"); a.ld_mem_a(V_FRAME)
    a.call("sn_audio_tick")

    a.ld_a_mem(V_PAUSE); a.or_r("A"); a.jr_z("sn_poll")
    a.dec_r("A"); a.ld_mem_a(V_PAUSE); a.jr_nz("sn_loop")
    a.jp("sn_round")

    # Poll P1 & P2 steering every frame
    a.label("sn_poll")
    a.call("read_pad1"); a.ld_hl_nn(V_CYC + 2); a.call("sn_steer")
    a.call("read_pad2"); a.or_r("A"); a.jr_z("sn_step")
    a.ld_r_r("D", "A"); a.ld_r_n("A", 1); a.ld_mem_a(V_P2HUM)
    a.ld_r_r("A", "D"); a.ld_hl_nn(V_CYC + 6); a.call("sn_steer")

    # Step 4 trails every 6 frames (10 cells/sec — smooth Snafu speed!)
    a.label("sn_step")
    a.ld_a_mem(V_FRAME); a.and_n(7); a.jr_nz("sn_loop")
    a.xor_r("A"); a.ld_mem_a(V_CUR)
    a.label("sn_clp")
    a.ld_a_mem(V_CUR); a.call("sn_step_one")
    a.ld_a_mem(V_CUR); a.inc_r("A"); a.ld_mem_a(V_CUR)
    a.cp_n(4); a.jr_c("sn_clp")

    # Count alive -> if <= 1, award point & reset round
    a.ld_r_n("B", 0)
    a.ld_a_mem(V_CYC + 3);  a.add_a_r("B"); a.ld_r_r("B", "A")
    a.ld_a_mem(V_CYC + 7);  a.add_a_r("B"); a.ld_r_r("B", "A")
    a.ld_a_mem(V_CYC + 11); a.add_a_r("B"); a.ld_r_r("B", "A")
    a.ld_a_mem(V_CYC + 15); a.add_a_r("B"); a.ld_r_r("B", "A")
    a.ld_r_r("A", "B"); a.cp_n(2); a.jp_nc("sn_loop")

    a.ld_a_mem(V_CYC + 3); a.or_r("A"); a.jr_z("sn_w2")
    a.ld_a_mem(V_P1SC); a.inc_r("A"); a.ld_mem_a(V_P1SC)
    a.label("sn_w2")
    a.ld_a_mem(V_CYC + 7); a.or_r("A"); a.jr_z("sn_we")
    a.ld_a_mem(V_P2SC); a.inc_r("A"); a.ld_mem_a(V_P2SC)
    a.label("sn_we")
    a.call("sn_draw_hud")
    a.ld_r_n("A", 45); a.ld_mem_a(V_PAUSE)
    a.jp("sn_loop")

    # Steer: A = pad bits (b0=Dn, b1=Rt, b2=Up, b3=Lt), HL = &dir
    a.label("sn_steer")
    a.ld_r_r("D", "A")
    a.bit_a(2); a.jr_z("ss_d")
    a.ld_r_r("A", "(HL)"); a.cp_n(2); a.ret_z(); a.ld_r_n("(HL)", 0); a.ret()
    a.label("ss_d"); a.ld_r_r("A", "D"); a.bit_a(0); a.jr_z("ss_l")
    a.ld_r_r("A", "(HL)"); a.cp_n(0); a.ret_z(); a.ld_r_n("(HL)", 2); a.ret()
    a.label("ss_l"); a.ld_r_r("A", "D"); a.bit_a(3); a.jr_z("ss_r")
    a.ld_r_r("A", "(HL)"); a.cp_n(1); a.ret_z(); a.ld_r_n("(HL)", 3); a.ret()
    a.label("ss_r"); a.ld_r_r("A", "D"); a.bit_a(1); a.ret_z()
    a.ld_r_r("A", "(HL)"); a.cp_n(3); a.ret_z(); a.ld_r_n("(HL)", 1); a.ret()

    a.label("sn_step_one")
    a.sla_a(); a.sla_a()
    a.ld_r_n("H", 0); a.ld_r_r("L", "A"); a.ld_de_nn(V_CYC); a.add_hl_de()
    a.push_hl(); a.inc_hl(); a.inc_hl(); a.inc_hl(); a.ld_r_r("A", "(HL)"); a.pop_hl()
    a.or_r("A"); a.ret_z()

    a.ld_a_mem(V_CUR); a.or_r("A"); a.jr_z("sso_mv")
    a.cp_n(1); a.jr_nz("sso_ai")
    a.ld_a_mem(V_P2HUM); a.or_r("A"); a.jr_nz("sso_mv")

    # Smart look-ahead AI
    a.label("sso_ai")
    a.push_hl()
    a.ld_r_r("B", "(HL)"); a.inc_hl(); a.ld_r_r("C", "(HL)"); a.inc_hl(); a.ld_r_r("A", "(HL)")
    a.call("sn_nxt"); a.call("get_cell")
    a.pop_hl()
    a.cp_n(0x20); a.jr_z("sso_mv")
    a.push_hl()
    a.ld_r_r("B", "(HL)"); a.inc_hl(); a.ld_r_r("C", "(HL)"); a.inc_hl()
    a.ld_r_r("A", "(HL)"); a.inc_r("A"); a.and_n(3)
    a.push_af(); a.call("sn_nxt"); a.call("get_cell")
    a.cp_n(0x20); a.jr_nz("sso_tl")
    a.pop_af(); a.ld_r_r("(HL)", "A"); a.pop_hl(); a.jr("sso_mv")
    a.label("sso_tl")
    a.pop_af(); a.add_a_n(2); a.and_n(3); a.ld_r_r("(HL)", "A"); a.pop_hl()

    a.label("sso_mv")
    a.push_hl()
    a.ld_r_r("B", "(HL)"); a.inc_hl(); a.ld_r_r("C", "(HL)"); a.inc_hl(); a.ld_r_r("A", "(HL)")
    a.call("sn_nxt"); a.call("get_cell")
    a.cp_n(0x20); a.jr_z("sso_ok")
    a.pop_hl(); a.inc_hl(); a.inc_hl(); a.inc_hl(); a.ld_r_n("(HL)", 0)
    a.ld_r_n("B", 10); a.ld_r_n("A", 14); a.call("ay_wr")
    a.ld_r_n("A", 10); a.ld_mem_a(V_SFX_T); a.ret()

    a.label("sso_ok")
    a.pop_hl(); a.ld_r_r("(HL)", "B"); a.inc_hl(); a.ld_r_r("(HL)", "C")
    a.ld_a_mem(V_CUR); a.ld_r_n("H", 0); a.ld_r_r("L", "A")
    a.ld_de_nn("sn_col_tbl"); a.add_hl_de(); a.ld_r_r("A", "(HL)")
    a.ld_mem_a(V_ATTR)
    a.ld_r_n("A", G_SNAKE); a.call("put_cell")
    a.ret()

    a.label("sn_nxt")
    a.or_r("A"); a.jr_nz("snx1"); a.dec_r("C"); a.ret()
    a.label("snx1"); a.cp_n(1); a.jr_nz("snx2"); a.inc_r("B"); a.ret()
    a.label("snx2"); a.cp_n(2); a.jr_nz("snx3"); a.inc_r("C"); a.ret()
    a.label("snx3"); a.dec_r("B"); a.ret()

    a.label("sn_draw_hud")
    a.ld_r_n("A", 0x70); a.ld_mem_a(V_ATTR)
    a.ld_r_n("B", 0); a.ld_r_n("C", 0); a.ld_hl_nn("s_hud"); a.call("put_str")
    a.ld_r_n("A", 0x30); a.ld_mem_a(V_ATTR)
    a.ld_a_mem(V_P1SC); a.ld_r_n("B", 4); a.ld_r_n("C", 0); a.call("put_num2")
    a.ld_r_n("A", 0x60); a.ld_mem_a(V_ATTR)
    a.ld_a_mem(V_P2SC); a.ld_r_n("B", 37); a.ld_r_n("C", 0); a.call("put_num2")
    a.ret()

    a.label("sn_audio_tick")
    a.ld_a_mem(V_SFX_T); a.or_r("A"); a.jr_z("sna_mus")
    a.dec_r("A"); a.ld_mem_a(V_SFX_T); a.jr_nz("sna_mus")
    a.ld_r_n("B", 10); a.xor_r("A"); a.call("ay_wr")
    a.label("sna_mus")
    a.ld_a_mem(V_FRAME); a.and_n(7); a.ret_nz()
    a.ld_a_mem(V_MUS_I); a.inc_r("A"); a.and_n(7); a.ld_mem_a(V_MUS_I)
    a.ld_r_n("H", 0); a.ld_r_r("L", "A"); a.ld_de_nn("sn_arp"); a.add_hl_de()
    a.ld_r_r("A", "(HL)"); a.ld_r_n("B", 0); a.call("ay_wr")
    a.ld_r_n("B", 1); a.ld_r_n("A", 1); a.call("ay_wr")
    a.ld_r_n("B", 8); a.ld_r_n("A", 9); a.call("ay_wr")
    a.ret()

    a.label("sn_col_tbl"); a.db(0x3B, 0x6B, 0xAB, 0xDB)  # Yellow, Cyan, Magenta, Light Green on Dark Blue
    a.label("sn_arp"); a.db(190, 150, 110, 80, 110, 150, 170, 210)
    a.label("sn_init_tbl")
    a.db(6, 6, 1, 1,  33, 18, 3, 1,  6, 18, 0, 1,  33, 6, 2, 1)
    a.label("s_hud")
    a.db(" P1:00       AQUA SNAFU '83       P2:00 \x00")

    emit_aq_helpers(a, var_base=0x39F0)
    return a.link(size=4096, fill=0xFF)


def trim_ff(data):
    end = len(data)
    while end > 0 and data[end - 1] == 0xFF:
        end -= 1
    return data[:end]


def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    chr_rom = build_aquarius_chr_rom()
    os_rom = build_open_aq_os()
    astrosm = build_astrosmash()
    stalker = build_stalker()
    snafu = build_snafu()

    for fname, rom in [
        ("ASTROSM.BIN", astrosm),
        ("STALKER.BIN", stalker),
        ("SNAFU.BIN", snafu),
    ]:
        p = os.path.join(OUT_DIR, fname)
        with open(p, "wb") as f:
            f.write(rom)
        print(f"Wrote {p}: {len(rom)} B (used {len(trim_ff(rom))} B)")

    os_t = trim_ff(os_rom)
    as_t = trim_ff(astrosm)
    st_t = trim_ff(stalker)
    sn_t = trim_ff(snafu)
    total_pm = len(chr_rom) + len(os_t) + len(as_t) + len(st_t) + len(sn_t)

    hdr = [
        "/* Auto-generated by tools/gen_uaq_assets.py -- do not edit. */",
        "#pragma once",
        "#include <avr/pgmspace.h>",
        "#include <stdint.h>",
        "",
        f"#define AQ_CHR_LEN      {len(chr_rom)}u",
        f"#define AQ_OS_LEN       {len(os_t)}u",
        f"#define AQ_ASTROSM_LEN  {len(as_t)}u",
        f"#define AQ_STALKER_LEN  {len(st_t)}u",
        f"#define AQ_SNAFU_LEN    {len(sn_t)}u",
        "",
        fmt_c_array("aq_chr_rom", chr_rom),
        "",
        fmt_c_array("aq_os_rom", os_t),
        "",
        fmt_c_array("aq_rom_astrosm", as_t),
        "",
        fmt_c_array("aq_rom_stalker", st_t),
        "",
        fmt_c_array("aq_rom_snafu", sn_t),
        "",
    ]
    hdr_path = os.path.join(ROOT_DIR, "aq_os_gen.h")
    with open(hdr_path, "w") as f:
        f.write("\n".join(hdr))
    print(f"Wrote {hdr_path}: CHR={len(chr_rom)} + OS={len(os_t)} + 3 carts = {total_pm} B total PROGMEM!")


if __name__ == "__main__":
    main()
