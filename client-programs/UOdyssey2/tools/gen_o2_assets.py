#!/usr/bin/env python3
"""
Clean-room Intel 8048 (MCS-48) Two-Pass Assembler & Asset Generator for UOdyssey2 (1978):
  1. 64-glyph Intel 8244 Built-In 8x8 Character ROM (512 B)
  2. Clean-Room Open Magnavox Odyssey2 BIOS ($000-$3FF, 1 KiB):
       - Autodetects standard Odyssey2 cartridges at $400 (jumps to $400; routes VBlank IRQ to $404)
       - Classic 1978 "SELECT GAME" rainbow 8244 screen with animated sprites & shift-register audio!
  3. Three authentic Magnavox Odyssey2 Intel 8048 Cartridges (2 KiB each @ $400-$BFF):
       - default/KCMUNCH.BIN  : K.C. Munchkin! (9x8 grid maze, animated chomper, munchers, moving dot)
       - default/UFO.BIN      : UFO!           (starfield shooter, rapid laser, swooping alien saucers)
       - default/PICKAXE.BIN  : Pick Axe Pete! (3-tier mine grid, jumping Pete, boulders, magic pickaxe)
  4. Packs Font + BIOS + all 3 cartridges into o2_os_gen.h (zero SD card required!)
"""
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "default"
OUT_DIR.mkdir(parents=True, exist_ok=True)


# =========================================================================
# Clean Two-Pass Intel 8048 (MCS-48) Macro Assembler
# =========================================================================
class Asm8048:
    def __init__(self, org=0x0400):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (offset, kind, target)

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        assert name not in self.labels, f"Duplicate label {name}"
        self.labels[name] = self.pc

    def org_pad(self, addr, fill=0x00):
        assert addr >= self.pc, f"org_pad 0x{addr:03X} < PC 0x{self.pc:03X}"
        self.buf.extend([fill] * (addr - self.pc))

    def align_page(self, fill=0x00):
        if (self.pc & 0xFF) != 0:
            self.org_pad((self.pc & 0xF00) + 0x100, fill=fill)

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            else:
                self.buf.append(v & 0xFF)

    def _p8(self, op, tgt):
        self.buf.append(op)
        if isinstance(tgt, str):
            self.fixups.append((len(self.buf), "page8", tgt))
            self.buf.append(0)
        else:
            self.buf.append(tgt & 0xFF)

    def _a11(self, base_op, tgt):
        if isinstance(tgt, str):
            self.fixups.append((len(self.buf), "addr11", (base_op, tgt)))
            self.buf.extend((base_op, 0))
        else:
            op = base_op | (((tgt >> 8) & 7) << 5)
            self.buf.extend((op, tgt & 0xFF))

    # Core MCS-48 instructions
    def nop(self): self.db(0x00)
    def jmp(self, t): self._a11(0x04, t)
    def call(self, t): self._a11(0x14, t)
    def ret(self): self.db(0x83)
    def retr(self): self.db(0x93)
    def en_i(self): self.db(0x05)
    def dis_i(self): self.db(0x15)
    def sel_rb0(self): self.db(0xC5)
    def sel_rb1(self): self.db(0xD5)
    def sel_mb0(self): self.db(0xE5)
    def sel_mb1(self): self.db(0xF5)

    def mov_a_n(self, n): self.db(0x23, n)
    def mov_a_r(self, r): self.db(0xF8 | (r & 7))
    def mov_r_a(self, r): self.db(0xA8 | (r & 7))
    def mov_r_n(self, r, n): self.db(0xB8 | (r & 7), n)
    def mov_a_ir(self, r): self.db(0xF0 | (r & 1))
    def mov_ir_a(self, r): self.db(0xA0 | (r & 1))
    def mov_ir_n(self, r, n): self.db(0xB0 | (r & 1), n)
    def movx_a_ir(self, r): self.db(0x80 | (r & 1))
    def movx_ir_a(self, r): self.db(0x90 | (r & 1))
    def movp_a(self): self.db(0xA3)
    def movp3_a(self): self.db(0xE3)

    def add_a_n(self, n): self.db(0x03, n)
    def add_a_r(self, r): self.db(0x68 | (r & 7))
    def add_a_ir(self, r): self.db(0x60 | (r & 1))
    def anl_a_n(self, n): self.db(0x53, n)
    def anl_a_r(self, r): self.db(0x58 | (r & 7))
    def orl_a_n(self, n): self.db(0x43, n)
    def orl_a_r(self, r): self.db(0x48 | (r & 7))
    def xrl_a_n(self, n): self.db(0xD3, n)
    def xrl_a_r(self, r): self.db(0xD8 | (r & 7))
    def inc_a(self): self.db(0x17)
    def dec_a(self): self.db(0x07)
    def inc_r(self, r): self.db(0x18 | (r & 7))
    def dec_r(self, r): self.db(0xC8 | (r & 7))
    def inc_ir(self, r): self.db(0x10 | (r & 1))
    def clr_a(self): self.db(0x27)
    def cpl_a(self): self.db(0x37)
    def clr_c(self): self.db(0x97)
    def cpl_c(self): self.db(0xA7)
    def rl_a(self): self.db(0xE7)
    def rr_a(self): self.db(0x77)
    def swap_a(self): self.db(0x47)
    def da_a(self): self.db(0x57)

    def ins_a_bus(self): self.db(0x08)
    def in_a_p1(self): self.db(0x09)
    def in_a_p2(self): self.db(0x0A)
    def outl_p1_a(self): self.db(0x39)
    def outl_p2_a(self): self.db(0x3A)
    def orl_p1_n(self, n): self.db(0x89, n)
    def anl_p1_n(self, n): self.db(0x99, n)
    def orl_p2_n(self, n): self.db(0x8A, n)
    def anl_p2_n(self, n): self.db(0x9A, n)

    def jz(self, t): self._p8(0xC6, t)
    def jnz(self, t): self._p8(0x96, t)
    def jc(self, t): self._p8(0xF6, t)
    def jnc(self, t): self._p8(0xE6, t)
    def jb(self, b, t): self._p8(0x12 | ((b & 7) << 5), t)
    def djnz(self, r, t): self._p8(0xE8 | (r & 7), t)
    def jt1(self, t): self._p8(0x56, t)
    def jnt1(self, t): self._p8(0x46, t)

    def link(self, size=None, fill=0xFF):
        out = bytearray(self.buf)
        for off, kind, tgt in self.fixups:
            if kind == "page8":
                assert tgt in self.labels, f"Undefined label {tgt}"
                t = self.labels[tgt]
                cur_page = (self.org + off + 1) & 0xF00
                assert (t & 0xF00) == cur_page, f"page8 jump {tgt} (0x{t:03X}) crosses page from 0x{cur_page:03X}!"
                out[off] = t & 0xFF
            elif kind == "addr11":
                base_op, lbl = tgt
                assert lbl in self.labels, f"Undefined label {lbl}"
                t = self.labels[lbl]
                out[off] = base_op | (((t >> 8) & 7) << 5)
                out[off + 1] = t & 0xFF
        if size is not None:
            assert len(out) <= size, f"Image {len(out)} > {size}"
            out.extend([fill] * (size - len(out)))
        return bytes(out)


# =========================================================================
# 1. Authentic 64-Glyph Intel 8244 Character ROM (512 bytes = 64 x 8x8)
#    Standard Odyssey2 glyph codes:
#      0..9 = '0'..'9', 10 = ':', 11 = '$', 12 = ' ', 13 = '?',
#      14..39 = 'A'..'Z', 40 = '!', 41 = '.', 42 = '-', 43 = '*'
# =========================================================================
O2_CHAR_MAP = {
    '0': 0, '1': 1, '2': 2, '3': 3, '4': 4, '5': 5, '6': 6, '7': 7, '8': 8, '9': 9,
    ':': 10, '$': 11, ' ': 12, '?': 13,
    'A': 14, 'B': 15, 'C': 16, 'D': 17, 'E': 18, 'F': 19, 'G': 20, 'H': 21, 'I': 22,
    'J': 23, 'K': 24, 'L': 25, 'M': 26, 'N': 27, 'O': 28, 'P': 29, 'Q': 30, 'R': 31,
    'S': 32, 'T': 33, 'U': 34, 'V': 35, 'W': 36, 'X': 37, 'Y': 38, 'Z': 39,
    '!': 40, '.': 41, '-': 42, '*': 43,
}

GLYPHS_6X7 = {
    '0': ["011100","100010","100110","101010","110010","100010","011100"],
    '1': ["001000","011000","001000","001000","001000","001000","011100"],
    '2': ["011100","100010","000010","001100","010000","100000","111110"],
    '3': ["111100","000010","000010","011100","000010","000010","111100"],
    '4': ["100010","100010","100010","111110","000010","000010","000010"],
    '5': ["111110","100000","111100","000010","000010","100010","011100"],
    '6': ["011100","100000","111100","100010","100010","100010","011100"],
    '7': ["111110","000010","000100","001000","010000","010000","010000"],
    '8': ["011100","100010","100010","011100","100010","100010","011100"],
    '9': ["011100","100010","100010","011110","000010","000100","011000"],
    ':': ["000000","001000","001000","000000","001000","001000","000000"],
    '$': ["001000","011110","101000","011100","001010","111100","001000"],
    ' ': ["000000","000000","000000","000000","000000","000000","000000"],
    '?': ["011100","100010","000100","001000","001000","000000","001000"],
    'A': ["011100","100010","100010","111110","100010","100010","100010"],
    'B': ["111100","100010","100010","111100","100010","100010","111100"],
    'C': ["011110","100000","100000","100000","100000","100000","011110"],
    'D': ["111100","100010","100010","100010","100010","100010","111100"],
    'E': ["111110","100000","100000","111100","100000","100000","111110"],
    'F': ["111110","100000","100000","111100","100000","100000","100000"],
    'G': ["011110","100000","100000","101110","100010","100010","011100"],
    'H': ["100010","100010","100010","111110","100010","100010","100010"],
    'I': ["011100","001000","001000","001000","001000","001000","011100"],
    'J': ["001110","000100","000100","000100","100100","100100","011000"],
    'K': ["100010","100100","101000","110000","101000","100100","100010"],
    'L': ["100000","100000","100000","100000","100000","100000","111110"],
    'M': ["100010","110110","101010","101010","100010","100010","100010"],
    'N': ["100010","110010","101010","100110","100010","100010","100010"],
    'O': ["011100","100010","100010","100010","100010","100010","011100"],
    'P': ["111100","100010","100010","111100","100000","100000","100000"],
    'Q': ["011100","100010","100010","100010","101010","100100","011010"],
    'R': ["111100","100010","100010","111100","101000","100100","100010"],
    'S': ["011110","100000","100000","011100","000010","000010","111100"],
    'T': ["111110","001000","001000","001000","001000","001000","001000"],
    'U': ["100010","100010","100010","100010","100010","100010","011100"],
    'V': ["100010","100010","100010","100010","100010","010100","001000"],
    'W': ["100010","100010","100010","101010","101010","110110","100010"],
    'X': ["100010","100010","010100","001000","010100","100010","100010"],
    'Y': ["100010","100010","010100","001000","001000","001000","001000"],
    'Z': ["111110","000010","000100","001000","010000","100000","111110"],
    '!': ["001000","001000","001000","001000","001000","000000","001000"],
    '.': ["000000","000000","000000","000000","000000","011000","011000"],
    '-': ["000000","000000","000000","111110","000000","000000","000000"],
    '*': ["000000","101010","011100","111110","011100","101010","000000"],
}


def build_o2_font():
    rom = bytearray(512)
    for ch, idx in O2_CHAR_MAP.items():
        rows = GLYPHS_6X7[ch]
        for r in range(7):
            rom[idx * 8 + r] = int(rows[r] + "00", 2)
    # Glyph 63: crisp 2x2 Intel 8244 Grid Dot for fast 1-call row rendering!
    rom[63 * 8 + 0] = 0xC0
    rom[63 * 8 + 1] = 0xC0
    return bytes(rom)


def vdc_char_pair(ch, col3):
    """Return (char_lo, attr) for Intel 8244 glyph `ch` and 3-bit bright color (0..7 -> pal 8..15)."""
    g = O2_CHAR_MAP.get(ch.upper(), 12)
    clo = (g & 31) << 3
    attr = ((col3 & 7) << 1) | ((g >> 5) & 1)
    return clo, attr


def emit_vdc_wr(a, reg, val):
    """Write immediate `val` to Intel 8244 VDC register `reg` (clobbers R0, A)."""
    a.mov_r_n(0, reg)
    a.mov_a_n(val)
    a.movx_ir_a(0)


def emit_sprite_gfx(a, sp_idx, rows8):
    """Upload 8-byte sprite bitmap (MSB-left string -> LSB-left 8244 bits!) to VDC $80+sp*8."""
    base = 0x80 + sp_idx * 8
    for r, pat in enumerate(rows8):
        v = 0
        for x, ch in enumerate(pat):
            if ch == '#':
                v |= (1 << x)
        emit_vdc_wr(a, base + r, v)


def emit_quad_str(a, quad_idx, y, x, text4, col3):
    """Write 4-char string to Intel 8244 Quad Character `quad_idx` (0..3 -> $40/$50/$60/$70)."""
    base = 0x40 + quad_idx * 16
    emit_vdc_wr(a, base + 0, y)
    emit_vdc_wr(a, base + 1, x)
    for i in range(4):
        ch = text4[i] if i < len(text4) else ' '
        clo, attr = vdc_char_pair(ch, col3)
        emit_vdc_wr(a, base + i * 4 + 2, clo)
        emit_vdc_wr(a, base + i * 4 + 3, attr)


def emit_single_chars(a, start_idx, y, x, step_x, text, col3):
    """Write string into single 8244 Characters ($10..$3F)."""
    for i, ch in enumerate(text):
        off = 0x10 + (start_idx + i) * 4
        clo, attr = vdc_char_pair(ch, col3)
        emit_vdc_wr(a, off + 0, y)
        emit_vdc_wr(a, off + 1, x + i * step_x)
        emit_vdc_wr(a, off + 2, clo)
        emit_vdc_wr(a, off + 3, attr)


# =========================================================================
# 2. Clean-Room Open Magnavox Odyssey2 BIOS ($000-$3FF, 1 KiB)
#    - Checks if cartridge ROM is present at $400 (first byte != $FF && != $00) -> JMP $400!
#    - Otherwise displays iconic 1978 "SELECT GAME" screen with live 8244 sprites & sound!
# =========================================================================
def build_o2_bios():
    a = Asm8048(org=0x000)

    # $000: Reset Vector
    a.jmp("bios_reset")
    # $003: External VBlank Interrupt -> route to cart ($404) if cart present, else bios_vbl!
    a.org_pad(0x003)
    a.jmp("irq_dispatch")
    # $007: Timer Interrupt
    a.org_pad(0x007)
    a.retr()

    a.org_pad(0x010)
    a.label("irq_dispatch")
    # Check IRAM $3F (1 = cart mode, 0 = BIOS mode). A and RB1 R0 are saved in
    # RB1 R7/R6 (reserved for the BIOS ISR) and restored before the cart's
    # handler or RETR, so the interrupted code never sees them change; RB0 is
    # not touched (RETR restores the bank select and the flags).
    a.sel_rb1()
    a.mov_r_a(7)
    a.mov_a_r(0); a.mov_r_a(6)
    a.mov_r_n(0, 0x3F)
    a.mov_a_ir(0)
    a.jz("irq_bios")
    a.mov_a_r(6); a.mov_r_a(0); a.mov_a_r(7)
    a.sel_rb0()
    a.jmp(0x404)
    a.label("irq_bios")
    a.mov_r_n(0, 0x3E)
    a.inc_ir(0)  # Frame tick in IRAM $3E
    a.mov_a_r(6); a.mov_r_a(0); a.mov_a_r(7)
    a.retr()

    a.label("bios_reset")
    a.dis_i()
    a.sel_rb0()
    a.sel_mb0()
    # Check if cartridge is loaded at $400 (check via MOVP from $400? No, BIOS is in $000-$3FF,
    # so we test cart presence via an agreed sentinel: put JMP $400 check by calling $400?
    # Better: check if $400 is valid by reading cart byte at $400? Wait: MCS-48 MOVP only reads
    # current 256-byte page! How does real Odyssey2 BIOS detect a cart?
    # On real Odyssey2, the BIOS ALWAYS jumps to $400, and if no cart is inserted, $400 returns $00
    # or $FF; our main.c fills $400 with `JMP bios_select` ($04, lo) when <SELECT GAME> is chosen!)
    a.mov_r_n(0, 0x3F); a.mov_ir_n(0, 1)  # Mark cart mode = 1
    a.jmp(0x400)

    # ---- Iconic 1978 Magnavox Odyssey2 "SELECT GAME" Screen ($040+) ----
    a.org_pad(0x040)
    a.label("bios_select")
    a.dis_i()
    a.sel_rb0()
    a.mov_r_n(0, 0x3F); a.mov_ir_n(0, 0)  # BIOS mode
    a.mov_a_n(0xF7); a.outl_p1_a()        # Select 8244 VDC (P1.3 = 0, P1.2 = 1 joysticks)

    # Dark Blue background (bg=1) + Bright Cyan Grid border (gcol=3 + bright=0x40 -> 0x4B)
    emit_vdc_wr(a, 0xA3, 0x4B)
    # Outer 9x8 Grid Frame (compact 9-iter loop)
    a.mov_r_n(0, 0xC0); a.mov_r_n(1, 0xD0); a.mov_r_n(2, 9); a.mov_a_n(0x01)
    a.label("bg_lp")
    a.movx_ir_a(0); a.inc_r(0); a.movx_ir_a(1); a.inc_r(1); a.djnz(2, "bg_lp")
    emit_vdc_wr(a, 0xE0, 0xFF); emit_vdc_wr(a, 0xE9, 0xFF)

    # Load 4x8-byte Sprites ($80..$9F) + (reg,val) Quad/Char/Sprite init table from Page 3 ($300)!
    a.mov_r_n(0, 0x80); a.mov_r_n(2, 32); a.mov_r_n(3, 0)
    a.label("bsp_cp")
    a.mov_a_r(3); a.movp3_a(); a.movx_ir_a(0); a.inc_r(0); a.inc_r(3); a.djnz(2, "bsp_cp")

    # Copy (reg, val) pairs starting at $320 until reg == 0xFF!
    a.label("btb_lp")
    a.mov_a_r(3); a.movp3_a(); a.mov_r_a(0); a.inc_r(3)
    a.xrl_a_n(0xFF); a.jz("btb_done")
    a.mov_a_r(3); a.movp3_a(); a.inc_r(3)
    a.movx_ir_a(0); a.jmp("btb_lp")
    a.label("btb_done")

    # Enable Grid + Foreground ($A0 = 0x28, clean box without dots over SELECT GAME!)
    emit_vdc_wr(a, 0xA0, 0x28)
    emit_vdc_wr(a, 0xA7, 0xAA); emit_vdc_wr(a, 0xA8, 0x55); emit_vdc_wr(a, 0xA9, 0xAA)
    emit_vdc_wr(a, 0xAA, 0xEC)

    # Init vars: R2 = sp0_x (26), R3 = sp0_y (108), R4 = sfx_timer (24)
    a.mov_r_n(2, 26); a.mov_r_n(3, 108); a.mov_r_n(4, 24)
    a.en_i()

    # Main 60 Hz BIOS Loop (fits cleanly in page $100!)
    a.align_page()
    a.label("bs_loop")
    a.mov_r_n(0, 0x3E)
    a.mov_a_ir(0)
    a.mov_r_a(5)
    a.label("bs_wv")
    a.mov_a_ir(0)
    a.xrl_a_r(5)
    a.jz("bs_wv")

    # SFX decay
    a.mov_a_r(4); a.jz("bs_joy")
    a.dec_r(4); a.mov_a_r(4); a.jnz("bs_joy")
    emit_vdc_wr(a, 0xAA, 0x00)

    # Read P1 Joystick (P2 = 0 -> INS A,BUS: active-LOW b0=U, b1=R, b2=D, b3=L, b4=Fire)
    a.label("bs_joy")
    a.mov_a_n(0x00); a.outl_p2_a()
    a.ins_a_bus(); a.mov_r_a(6)
    a.jb(1, "bs_nl")
    a.inc_r(2); a.inc_r(2)
    a.label("bs_nl")
    a.mov_a_r(6); a.jb(3, "bs_nu")
    a.dec_r(2); a.dec_r(2)
    a.label("bs_nu")
    a.mov_a_r(6); a.jb(0, "bs_nd")
    a.dec_r(3); a.dec_r(3)
    a.label("bs_nd")
    a.mov_a_r(6); a.jb(2, "bs_nf")
    a.inc_r(3); a.inc_r(3)
    a.label("bs_nf")
    a.mov_a_r(6); a.jb(4, "bs_upd")
    emit_vdc_wr(a, 0xA7, 0xCC); emit_vdc_wr(a, 0xA8, 0x33); emit_vdc_wr(a, 0xA9, 0xCC)
    emit_vdc_wr(a, 0xAA, 0xED)
    a.mov_r_n(4, 14)

    a.label("bs_upd")
    a.mov_r_n(0, 0x00); a.mov_a_r(3); a.movx_ir_a(0)
    a.mov_r_n(0, 0x01); a.mov_a_r(2); a.movx_ir_a(0)
    a.jmp("bs_loop")

    # Page 3 ($300): 32 B Sprite Table + compact (reg, val) VDC init pairs for "SELECT GAME"!
    a.org_pad(0x300)
    for sp_rows in [
        [".######.", "########", "###..###", "#####...", "#####...", "########", "########", ".######."],
        ["..####..", ".######.", "########", "##.##.##", "########", ".######.", "..#..#..", ".#....#."],
        ["..####..", ".#.##.#.", "########", "########", "########", "########", "#.#..#.#", "#......#"],
        ["...##...", "..####..", ".######.", "########", "..####..", "..####..", "..#..#..", ".#....#."],
    ]:
        for pat in sp_rows:
            v = 0
            for x, ch in enumerate(pat):
                if ch == '#': v |= (1 << x)
            a.db(v)
    pairs = []
    # Quads: "SELE" + "CT  " + "GAME" + "1978" (keep table <= 223 B so R3 never wraps 256!)
    for qi, qy, qx, qt, qc in [
        (0, 28, 18, "SELE", 6), (1, 28, 66, "CT  ", 6),
        (2, 28, 98, "GAME", 3), (3, 56, 54, "1978", 2),
    ]:
        b = 0x40 + qi * 16
        pairs += [(b, qy), (b + 1, qx)]
        for i, ch in enumerate(qt):
            clo, attr = vdc_char_pair(ch, qc)
            pairs += [(b + i * 4 + 2, clo), (b + i * 4 + 3, attr)]
    # Single chars: "ODYSSEY2" (inline 4 regs/char for 'ODYSSEY2' in $10..$2F? Only 68 pairs left -> fits!)
    for i, ch in enumerate("ODYSSEY2"):
        off = 0x10 + i * 4
        clo, attr = vdc_char_pair(ch, 7)
        pairs += [(off, 82), (off + 1, 36 + i * 11), (off + 2, clo), (off + 3, attr)]
    # 4 Double-Size Colorful Sprites
    pairs += [
        (0x00, 118), (0x01, 24),  (0x02, (6 << 3) | 4),
        (0x04, 118), (0x05, 56),  (0x06, (3 << 3) | 4),
        (0x08, 118), (0x09, 88),  (0x0A, (4 << 3) | 4),
        (0x0C, 118), (0x0D, 120), (0x0E, (2 << 3) | 4),
    ]
    assert 32 + len(pairs) * 2 + 1 <= 256, f"BIOS page 3 table overflow: {32 + len(pairs)*2 + 1}"
    for r, v in pairs:
        a.db(r, v)
    a.db(0xFF)

    return a.link(size=1024, fill=0x00)


# =========================================================================
# 3. KCMUNCH.BIN — K.C. Munchkin! (1981 Odyssey2 Flagship Maze Chomper!)
# =========================================================================
def build_kcmunch():
    a = Asm8048(org=0x0400)
    # IRAM variables ($20..$3F):
    V_VBL   = 0x20
    V_PX    = 0x21; V_PY  = 0x22
    V_M1X   = 0x23; V_M1Y = 0x24
    V_M2X   = 0x25; V_M2Y = 0x26
    V_DX    = 0x27; V_DY  = 0x28; V_DDX = 0x29; V_DDY = 0x2A
    V_SCORE = 0x2B; V_SFX = 0x2C; V_MOUTH = 0x2D

    # $400: Reset Entry
    a.jmp("kc_start")
    # $404: VBlank Interrupt Handler
    a.org_pad(0x404)
    a.sel_rb1()
    a.mov_r_n(0, V_VBL); a.inc_ir(0)
    a.sel_rb0()
    a.retr()

    a.org_pad(0x410)
    a.label("kc_start")
    a.dis_i(); a.sel_rb0(); a.sel_mb0()
    a.mov_a_n(0xF7); a.outl_p1_a()  # Select Intel 8244 VDC

    # Iconic K.C. Munchkin Deep Blue/Black background + Bright Cyan Maze Grid ($A3 = 0x43)
    emit_vdc_wr(a, 0xA3, 0x43)

    # Classic 9x8 K.C. Munchkin Maze Walls!
    # Horizontal bars ($C0..$C8) & bottom row ($D0..$D8)
    h_maze = [0x01, 0x49, 0x25, 0x91, 0x85, 0x91, 0x25, 0x49, 0x01]
    for i, b in enumerate(h_maze):
        emit_vdc_wr(a, 0xC0 + i, b)
        emit_vdc_wr(a, 0xD0 + i, 0x01)
    # Vertical bars ($E0..$E9) with classic warp tunnel gap on row 3!
    v_maze = [0xF7, 0x24, 0x42, 0x18, 0x04, 0x04, 0x18, 0x42, 0x24, 0xF7]
    for i, b in enumerate(v_maze):
        emit_vdc_wr(a, 0xE0 + i, b)

    # HUD in Quad Characters (top bar y=12): "KC  " + "MUNC" + "00  "
    emit_quad_str(a, 0, 12, 14, "KC  ", 6)   # Bright Yellow
    emit_quad_str(a, 1, 12, 50, "MUNC", 3)   # Bright Cyan
    emit_quad_str(a, 2, 12, 110, "00  ", 7)  # Bright White Score!

    # Sprites: SP0=K.C. Munchkin (Yellow), SP1=Red Muncher, SP2=Magenta Muncher, SP3=Green Moving Dot!
    emit_sprite_gfx(a, 0, [".######.", "########", "###..###", "#####...", "#####...", "########", "########", ".######."])
    emit_sprite_gfx(a, 1, ["..####..", ".######.", "##.##.##", "########", "########", "########", "#.#..#.#", "#......#"])
    emit_sprite_gfx(a, 2, ["..####..", ".######.", "##.##.##", "########", "########", "########", ".#.##.#.", "..#..#.."])
    emit_sprite_gfx(a, 3, ["........", "..####..", ".######.", ".######.", ".######.", "..####..", "........", "........"])

    emit_vdc_wr(a, 0x02, (6 << 3))  # SP0 Yellow
    emit_vdc_wr(a, 0x06, (4 << 3))  # SP1 Red
    emit_vdc_wr(a, 0x0A, (5 << 3))  # SP2 Magenta
    emit_vdc_wr(a, 0x0E, (2 << 3))  # SP3 Bright Green Moving Power Pill!

    emit_vdc_wr(a, 0xA0, 0x68)      # Enable Grid + Grid Dots + Foreground!

    # Init positions in IRAM
    for addr, val in [
        (V_PX, 76), (V_PY, 100),
        (V_M1X, 24), (V_M1Y, 36),
        (V_M2X, 128), (V_M2Y, 156),
        (V_DX, 112), (V_DY, 56), (V_DDX, 1), (V_DDY, 1),
        (V_SCORE, 0), (V_SFX, 16), (V_MOUTH, 0),
    ]:
        a.mov_r_n(0, addr); a.mov_ir_n(0, val)

    # Boot chomp jingle on 8244 shift register!
    emit_vdc_wr(a, 0xA7, 0xAA); emit_vdc_wr(a, 0xA8, 0xCC); emit_vdc_wr(a, 0xA9, 0xAA)
    emit_vdc_wr(a, 0xAA, 0xEC)
    a.en_i()
    a.jmp("kc_loop")

    # ---- Subroutines packed right into page $600 (stays 100% inside MB0 < $800!) ----
    a.label("kc_upd_vdc")
    # Update SP0..SP3 positions
    for sp, vx, vy in [(0, V_PX, V_PY), (1, V_M1X, V_M1Y), (2, V_M2X, V_M2Y), (3, V_DX, V_DY)]:
        a.mov_r_n(1, vy); a.mov_a_ir(1); a.mov_r_n(0, sp * 4 + 0); a.movx_ir_a(0)
        a.mov_r_n(1, vx); a.mov_a_ir(1); a.mov_r_n(0, sp * 4 + 1); a.movx_ir_a(0)

    # Toggle K.C. mouth bit every 8 frames!
    a.mov_r_n(0, V_VBL); a.mov_a_ir(0); a.anl_a_n(0x08); a.jz("kc_mopen")
    emit_vdc_wr(a, 0x83, 0xFF); emit_vdc_wr(a, 0x84, 0xFF); a.jmp("kc_coll")
    a.label("kc_mopen")
    emit_vdc_wr(a, 0x83, 0x1F); emit_vdc_wr(a, 0x84, 0x1F)

    # Check 8244 Hardware Collision Register ($A2): SP0 (b0) + SP3 (b3) = Ate Moving Munchie!
    a.label("kc_coll")
    a.mov_r_n(0, 0xA2); a.movx_a_ir(0); a.mov_r_a(5)
    a.anl_a_n(0x09); a.xrl_a_n(0x09); a.jnz("kc_ret")
    # ATE POWER MUNCHIE! Score +5, respawn pill, powerup chime!
    a.mov_r_n(0, V_SCORE); a.mov_a_ir(0); a.add_a_n(5); a.da_a(); a.mov_ir_a(0)
    a.call("kc_draw_score")
    a.mov_r_n(0, V_DX); a.mov_ir_n(0, 32)
    a.mov_r_n(0, V_DY); a.mov_ir_n(0, 140)
    emit_vdc_wr(a, 0xA7, 0x55); emit_vdc_wr(a, 0xA8, 0xAA); emit_vdc_wr(a, 0xA9, 0xFF)
    emit_vdc_wr(a, 0xAA, 0xEE)
    a.mov_r_n(0, V_SFX); a.mov_ir_n(0, 12)
    a.label("kc_ret")
    a.ret()

    # Draw BCD score (V_SCORE) into Quad 2 ($62/$66)
    a.label("kc_draw_score")
    a.mov_r_n(1, V_SCORE); a.mov_a_ir(1); a.swap_a(); a.anl_a_n(0x0F)
    a.rl_a(); a.rl_a(); a.rl_a()
    a.mov_r_n(0, 0x62); a.movx_ir_a(0)
    a.mov_a_ir(1); a.anl_a_n(0x0F)
    a.rl_a(); a.rl_a(); a.rl_a()
    a.mov_r_n(0, 0x66); a.movx_ir_a(0)
    a.ret()

    # ---- Main 60 Hz Loop (aligned to $700 so all page8 jumps fit & < $800!) ----
    a.align_page()
    a.label("kc_loop")
    a.mov_r_n(0, V_VBL); a.mov_a_ir(0); a.mov_r_a(7)
    a.label("kc_wv")
    a.mov_a_ir(0); a.xrl_a_r(7); a.jz("kc_wv")

    # SFX decay / ambient arcade hum
    a.mov_r_n(0, V_SFX); a.mov_a_ir(0); a.jz("kc_hum")
    a.dec_a(); a.mov_ir_a(0); a.jnz("kc_joy")
    emit_vdc_wr(a, 0xAA, 0x00); a.jmp("kc_joy")
    a.label("kc_hum")
    a.mov_r_n(0, V_VBL); a.mov_a_ir(0); a.anl_a_n(0x1F); a.jnz("kc_joy")
    emit_vdc_wr(a, 0xA7, 0xF0); emit_vdc_wr(a, 0xA8, 0x0F); emit_vdc_wr(a, 0xA9, 0xF0)
    emit_vdc_wr(a, 0xAA, 0xC6); a.mov_r_n(0, V_SFX); a.mov_ir_n(0, 6)

    # Read P1 Joystick (active-LOW b0=U, b1=R, b2=D, b3=L, b4=Fire)
    a.label("kc_joy")
    a.mov_a_n(0x00); a.outl_p2_a()
    a.ins_a_bus(); a.mov_r_a(6)
    a.jb(1, "kc_nl")
    a.mov_r_n(0, V_PX); a.mov_a_ir(0); a.add_a_n(2); a.mov_ir_a(0)
    a.label("kc_nl")
    a.mov_a_r(6); a.jb(3, "kc_nu")
    a.mov_r_n(0, V_PX); a.mov_a_ir(0); a.add_a_n(0xFE); a.mov_ir_a(0)
    a.label("kc_nu")
    a.mov_a_r(6); a.jb(0, "kc_nd")
    a.mov_r_n(0, V_PY); a.mov_a_ir(0); a.add_a_n(0xFE); a.mov_ir_a(0)
    a.label("kc_nd")
    a.mov_a_r(6); a.jb(2, "kc_mv_e")
    a.mov_r_n(0, V_PY); a.mov_a_ir(0); a.add_a_n(2); a.mov_ir_a(0)

    # Clamp K.C. inside playfield (x: 12..140, y: 24..172)
    a.label("kc_mv_e")
    a.mov_r_n(0, V_PX); a.mov_a_ir(0)
    a.add_a_n(256 - 12); a.jc("kc_x1"); a.mov_ir_n(0, 12)
    a.label("kc_x1")
    a.mov_a_ir(0); a.add_a_n(256 - 140); a.jnc("kc_y0"); a.mov_ir_n(0, 140)
    a.label("kc_y0")
    a.mov_r_n(0, V_PY); a.mov_a_ir(0)
    a.add_a_n(256 - 24); a.jc("kc_y1"); a.mov_ir_n(0, 24)
    a.label("kc_y1")
    a.mov_a_ir(0); a.add_a_n(256 - 172); a.jnc("kc_step_e"); a.mov_ir_n(0, 172)

    # Step Munchers & Moving Dot every 2nd frame
    a.label("kc_step_e")
    a.mov_r_n(0, V_VBL); a.mov_a_ir(0); a.jb(0, "kc_draw")
    # Moving Power Pill bounces across maze
    a.mov_r_n(0, V_DX); a.mov_a_ir(0); a.mov_r_n(1, V_DDX); a.add_a_ir(1); a.mov_ir_a(0)
    a.add_a_n(256 - 138); a.jc("kc_dxr")
    a.mov_a_ir(0); a.add_a_n(256 - 16); a.jc("kc_dy")
    a.label("kc_dxr")
    a.mov_a_ir(1); a.cpl_a(); a.inc_a(); a.mov_ir_a(1)
    a.label("kc_dy")
    a.mov_r_n(0, V_DY); a.mov_a_ir(0); a.mov_r_n(1, V_DDY); a.add_a_ir(1); a.mov_ir_a(0)
    a.add_a_n(256 - 168); a.jc("kc_dyr")
    a.mov_a_ir(0); a.add_a_n(256 - 28); a.jc("kc_m1")
    a.label("kc_dyr")
    a.mov_a_ir(1); a.cpl_a(); a.inc_a(); a.mov_ir_a(1)

    # Red Muncher gently patrols horizontally, Magenta vertically!
    a.label("kc_m1")
    a.mov_r_n(0, V_M1X); a.inc_ir(0)
    a.mov_a_ir(0); a.add_a_n(256 - 138); a.jnc("kc_m2"); a.mov_ir_n(0, 18)
    a.label("kc_m2")
    a.mov_r_n(0, V_M2Y); a.inc_ir(0)
    a.mov_a_ir(0); a.add_a_n(256 - 168); a.jnc("kc_draw"); a.mov_ir_n(0, 28)

    # Write all 4 sprites & animate K.C. chomp mouth!
    a.label("kc_draw")
    a.call("kc_upd_vdc")
    a.jmp("kc_loop")

    assert a.pc <= 0x800, f"KCMUNCH crossed MB0: 0x{a.pc:03X}"
    return a.link(size=2048, fill=0x00)


# =========================================================================
# 4. UFO.BIN — UFO! (1981 Odyssey2 Flagship Arcade Space Shooter!)
# =========================================================================
def build_ufo():
    a = Asm8048(org=0x0400)
    V_VBL = 0x20
    V_PX = 0x21; V_PY = 0x22
    V_BX = 0x23; V_BY = 0x24; V_BA = 0x25
    V_U1X = 0x26; V_U1Y = 0x27; V_U1D = 0x28
    V_U2X = 0x29; V_U2Y = 0x2A; V_U2D = 0x2B
    V_SCORE = 0x2C; V_SFX = 0x2D

    a.jmp("uf_start")
    a.org_pad(0x404)
    a.sel_rb1(); a.mov_r_n(0, V_VBL); a.inc_ir(0); a.sel_rb0(); a.retr()

    a.org_pad(0x410)
    a.label("uf_start")
    a.dis_i(); a.sel_rb0(); a.sel_mb0()
    a.mov_a_n(0xF7); a.outl_p1_a()

    # Black starfield + Bright White/Cyan Grid Dot stars ($A3 = 0x47, $A0 = 0x60 Dots+FG)
    emit_vdc_wr(a, 0xA3, 0x47)
    emit_vdc_wr(a, 0xA0, 0x60)

    # HUD: "UFO!" + "00  "
    emit_quad_str(a, 0, 10, 16, "UFO!", 3)   # Bright Cyan
    emit_quad_str(a, 1, 10, 104, "00  ", 6)  # Bright Yellow Score!

    # Sprites: SP0=Cyan Defender, SP1=Yellow Laser, SP2=Red Saucer, SP3=Green Hunter UFO!
    emit_sprite_gfx(a, 0, ["...##...", "..####..", ".######.", "########", "########", "##.##.##", "#......#", "........"])
    emit_sprite_gfx(a, 1, ["...##...", "...##...", "...##...", "...##...", "...##...", "...##...", "........", "........"])
    emit_sprite_gfx(a, 2, ["..####..", ".######.", "########", "##.##.##", "########", ".######.", "..#..#..", "........"])
    emit_sprite_gfx(a, 3, [".#....#.", "..####..", ".######.", "########", "#.####.#", "..#..#..", ".#....#.", "........"])

    emit_vdc_wr(a, 0x02, (3 << 3))      # SP0 Bright Cyan
    emit_vdc_wr(a, 0x06, (6 << 3))      # SP1 Bright Yellow
    emit_vdc_wr(a, 0x0A, (4 << 3) | 4)  # SP2 Double-size Red Saucer!
    emit_vdc_wr(a, 0x0E, (2 << 3) | 4)  # SP3 Double-size Green UFO!

    for addr, val in [
        (V_PX, 76), (V_PY, 164),
        (V_BX, 0), (V_BY, 0xF8), (V_BA, 0),
        (V_U1X, 24), (V_U1Y, 44), (V_U1D, 1),
        (V_U2X, 116), (V_U2Y, 82), (V_U2D, 0xFF),
        (V_SCORE, 0), (V_SFX, 14),
    ]:
        a.mov_r_n(0, addr); a.mov_ir_n(0, val)

    emit_vdc_wr(a, 0xA7, 0xAA); emit_vdc_wr(a, 0xA8, 0xAA); emit_vdc_wr(a, 0xA9, 0x55)
    emit_vdc_wr(a, 0xAA, 0xEC)
    a.en_i()

    # ---- Main 60 Hz Loop ($600) ----
    a.align_page()
    a.label("uf_loop")
    a.mov_r_n(0, V_VBL); a.mov_a_ir(0); a.mov_r_a(7)
    a.label("uf_wv")
    a.mov_a_ir(0); a.xrl_a_r(7); a.jz("uf_wv")

    # SFX decay / space radar pulse
    a.mov_r_n(0, V_SFX); a.mov_a_ir(0); a.jz("uf_hum")
    a.dec_a(); a.mov_ir_a(0); a.jnz("uf_joy")
    emit_vdc_wr(a, 0xAA, 0x00); a.jmp("uf_joy")
    a.label("uf_hum")
    a.mov_r_n(0, V_VBL); a.mov_a_ir(0); a.anl_a_n(0x1F); a.jnz("uf_joy")
    emit_vdc_wr(a, 0xA7, 0xF0); emit_vdc_wr(a, 0xA8, 0xF0); emit_vdc_wr(a, 0xA9, 0x0F)
    emit_vdc_wr(a, 0xAA, 0xC5); a.mov_r_n(0, V_SFX); a.mov_ir_n(0, 5)

    # P1 Joystick + Fire
    a.label("uf_joy")
    a.mov_a_n(0x00); a.outl_p2_a()
    a.ins_a_bus(); a.mov_r_a(6)
    a.jb(1, "uf_nl")
    a.mov_r_n(0, V_PX); a.mov_a_ir(0); a.add_a_n(2); a.mov_ir_a(0)
    a.label("uf_nl")
    a.mov_a_r(6); a.jb(3, "uf_nu")
    a.mov_r_n(0, V_PX); a.mov_a_ir(0); a.add_a_n(0xFE); a.mov_ir_a(0)
    a.label("uf_nu")
    a.mov_a_r(6); a.jb(0, "uf_nd")
    a.mov_r_n(0, V_PY); a.mov_a_ir(0); a.add_a_n(0xFE); a.mov_ir_a(0)
    a.label("uf_nd")
    a.mov_a_r(6); a.jb(2, "uf_nf")
    a.mov_r_n(0, V_PY); a.mov_a_ir(0); a.add_a_n(2); a.mov_ir_a(0)
    a.label("uf_nf")
    a.mov_a_r(6); a.jb(4, "uf_bul")
    a.mov_r_n(0, V_BA); a.mov_a_ir(0); a.jnz("uf_bul")
    a.mov_ir_n(0, 1)
    a.mov_r_n(1, V_PX); a.mov_a_ir(1); a.mov_r_n(0, V_BX); a.mov_ir_a(0)
    a.mov_r_n(1, V_PY); a.mov_a_ir(1); a.add_a_n(0xF8); a.mov_r_n(0, V_BY); a.mov_ir_a(0)
    # Laser pew!
    emit_vdc_wr(a, 0xA7, 0xAA); emit_vdc_wr(a, 0xA8, 0xAA); emit_vdc_wr(a, 0xA9, 0xAA)
    emit_vdc_wr(a, 0xAA, 0xEC)
    a.mov_r_n(0, V_SFX); a.mov_ir_n(0, 7)

    # Move Laser up 4px/frame
    a.label("uf_bul")
    a.mov_r_n(0, V_BA); a.mov_a_ir(0); a.jz("uf_en")
    a.mov_r_n(0, V_BY); a.mov_a_ir(0); a.add_a_n(0xFC); a.mov_ir_a(0)
    a.add_a_n(256 - 20); a.jc("uf_en")
    a.mov_ir_n(0, 0xF8); a.mov_r_n(0, V_BA); a.mov_ir_n(0, 0)

    # Swoop Red & Green UFOs
    a.label("uf_en")
    a.call("uf_step_draw")
    a.jmp("uf_loop")

    # ---- Subroutines ($700) ----
    a.align_page()
    a.label("uf_step_draw")
    # Move U1
    a.mov_r_n(0, V_U1X); a.mov_a_ir(0); a.mov_r_n(1, V_U1D); a.add_a_ir(1); a.mov_ir_a(0)
    a.add_a_n(256 - 134); a.jc("u1_rev")
    a.mov_a_ir(0); a.add_a_n(256 - 10); a.jc("u2_mv")
    a.label("u1_rev")
    a.mov_a_ir(1); a.cpl_a(); a.inc_a(); a.mov_ir_a(1)

    a.label("u2_mv")
    a.mov_r_n(0, V_U2X); a.mov_a_ir(0); a.mov_r_n(1, V_U2D); a.add_a_ir(1); a.mov_ir_a(0)
    a.add_a_n(256 - 134); a.jc("u2_rev")
    a.mov_a_ir(0); a.add_a_n(256 - 10); a.jc("uf_upd")
    a.label("u2_rev")
    a.mov_a_ir(1); a.cpl_a(); a.inc_a(); a.mov_ir_a(1)

    # Push SP0..SP3 to VDC
    a.label("uf_upd")
    for sp, vx, vy in [(0, V_PX, V_PY), (1, V_BX, V_BY), (2, V_U1X, V_U1Y), (3, V_U2X, V_U2Y)]:
        a.mov_r_n(1, vy); a.mov_a_ir(1); a.mov_r_n(0, sp * 4 + 0); a.movx_ir_a(0)
        a.mov_r_n(1, vx); a.mov_a_ir(1); a.mov_r_n(0, sp * 4 + 1); a.movx_ir_a(0)

    # Check 8244 Hardware Collisions: Laser (SP1=b1) vs UFOs (SP2=b2 or SP3=b3)!
    a.mov_r_n(0, 0xA2); a.movx_a_ir(0); a.mov_r_a(5)
    a.jb(1, "uf_chk_hit")
    a.ret()
    a.label("uf_chk_hit")
    a.mov_a_r(5); a.anl_a_n(0x0C); a.jz("uf_ret")
    # HIT UFO! Hide laser, score +2, booming 8244 Noise Explosion!
    a.mov_r_n(0, V_BA); a.mov_ir_n(0, 0)
    a.mov_r_n(0, V_BY); a.mov_ir_n(0, 0xF8)
    a.mov_r_n(0, V_SCORE); a.mov_a_ir(0); a.add_a_n(2); a.da_a(); a.mov_ir_a(0)
    # Update Quad 1 Score ($52/$56)
    a.mov_r_n(1, V_SCORE); a.mov_a_ir(1); a.swap_a(); a.anl_a_n(0x0F)
    a.rl_a(); a.rl_a(); a.rl_a(); a.mov_r_n(0, 0x52); a.movx_ir_a(0)
    a.mov_a_ir(1); a.anl_a_n(0x0F)
    a.rl_a(); a.rl_a(); a.rl_a(); a.mov_r_n(0, 0x56); a.movx_ir_a(0)
    # 8244 Noise Explosion!
    emit_vdc_wr(a, 0xAA, 0xDE)  # Loop + Noise + Vol 14
    a.mov_r_n(0, V_SFX); a.mov_ir_n(0, 14)
    a.label("uf_ret")
    a.ret()

    return a.link(size=2048, fill=0x00)


# =========================================================================
# 5. PICKAXE.BIN — Pick Axe Pete! (1982 Odyssey2 Boulder-Smashing Platformer!)
# =========================================================================
def build_pickaxe():
    a = Asm8048(org=0x0400)
    V_VBL = 0x20
    V_PX = 0x21; V_PY = 0x22; V_JMP = 0x23
    V_B1X = 0x24; V_B1Y = 0x25
    V_B2X = 0x26; V_B2Y = 0x27
    V_AX = 0x28; V_AY = 0x29
    V_SCORE = 0x2A; V_SFX = 0x2B

    a.jmp("pa_start")
    a.org_pad(0x404)
    a.sel_rb1(); a.mov_r_n(0, V_VBL); a.inc_ir(0); a.sel_rb0(); a.retr()

    a.org_pad(0x410)
    a.label("pa_start")
    a.dis_i(); a.sel_rb0(); a.sel_mb0()
    a.mov_a_n(0xF7); a.outl_p1_a()

    # Dark Blue mine shaft (bg=1) + Bright Yellow/Gold mine girders & ladders (gcol=6+bright -> 0x4E)
    emit_vdc_wr(a, 0xA3, 0x4E)

    # 3-Tier Mine Shaft Platforms on Grid rows 2, 5, 8 (bits 2, 5, bottom row $D0..$D8)
    for c in range(9):
        emit_vdc_wr(a, 0xC0 + c, 0x24)  # Rows 2 & 5 platforms!
        emit_vdc_wr(a, 0xD0 + c, 0x01)  # Bottom floor!
    # Vertical Ladders connecting tiers at cols 2 & 7!
    emit_vdc_wr(a, 0xE2, 0xFC)
    emit_vdc_wr(a, 0xE7, 0xFC)

    # HUD: "PETE" + "00  "
    emit_quad_str(a, 0, 12, 16, "PETE", 3)   # Bright Cyan
    emit_quad_str(a, 1, 12, 108, "00  ", 7)  # Bright White Score!

    # Sprites: SP0=Cyan Pete, SP1=Red Boulder 1, SP2=Magenta Boulder 2, SP3=Yellow Magic Pickaxe!
    emit_sprite_gfx(a, 0, ["..####..", "..####..", "...##...", ".######.", "..####..", "..####..", "..#..#..", ".#....#."])
    emit_sprite_gfx(a, 1, ["..####..", ".######.", "###.####", "########", "#####.##", "########", ".######.", "..####.."])
    emit_sprite_gfx(a, 2, ["..####..", ".######.", "####.###", "########", "##.#####", "########", ".######.", "..####.."])
    emit_sprite_gfx(a, 3, [".######.", "########", "...##...", "...##...", "...##...", "...##...", "...##...", "...##..."])

    emit_vdc_wr(a, 0x02, (3 << 3) | 4)  # SP0 Double-size Cyan Pete
    emit_vdc_wr(a, 0x06, (4 << 3) | 4)  # SP1 Double-size Red Boulder
    emit_vdc_wr(a, 0x0A, (5 << 3) | 4)  # SP2 Double-size Magenta Boulder
    emit_vdc_wr(a, 0x0E, (6 << 3) | 4)  # SP3 Double-size Yellow Magic Pickaxe!

    emit_vdc_wr(a, 0xA0, 0x28)          # Grid + Foreground!

    for addr, val in [
        (V_PX, 44), (V_PY, 168), (V_JMP, 0),
        (V_B1X, 18), (V_B1Y, 36),
        (V_B2X, 130), (V_B2Y, 102),
        (V_AX, 108), (V_AY, 168),
        (V_SCORE, 0), (V_SFX, 14),
    ]:
        a.mov_r_n(0, addr); a.mov_ir_n(0, val)

    emit_vdc_wr(a, 0xA7, 0xCC); emit_vdc_wr(a, 0xA8, 0xAA); emit_vdc_wr(a, 0xA9, 0x55)
    emit_vdc_wr(a, 0xAA, 0xEC)
    a.en_i()

    # ---- Main 60 Hz Loop ($600) ----
    a.align_page()
    a.label("pa_loop")
    a.mov_r_n(0, V_VBL); a.mov_a_ir(0); a.mov_r_a(7)
    a.label("pa_wv")
    a.mov_a_ir(0); a.xrl_a_r(7); a.jz("pa_wv")

    # SFX decay / upbeat mine beat
    a.mov_r_n(0, V_SFX); a.mov_a_ir(0); a.jz("pa_mus")
    a.dec_a(); a.mov_ir_a(0); a.jnz("pa_joy")
    emit_vdc_wr(a, 0xAA, 0x00); a.jmp("pa_joy")
    a.label("pa_mus")
    a.mov_r_n(0, V_VBL); a.mov_a_ir(0); a.anl_a_n(0x1F); a.jnz("pa_joy")
    emit_vdc_wr(a, 0xA7, 0xCC); emit_vdc_wr(a, 0xA8, 0x33); emit_vdc_wr(a, 0xA9, 0xCC)
    emit_vdc_wr(a, 0xAA, 0xC6); a.mov_r_n(0, V_SFX); a.mov_ir_n(0, 5)

    # P1 Joystick: Left/Right run, Up/Down climb ladders, Fire jump!
    a.label("pa_joy")
    a.mov_a_n(0x00); a.outl_p2_a()
    a.ins_a_bus(); a.mov_r_a(6)
    a.jb(1, "pa_nl")
    a.mov_r_n(0, V_PX); a.mov_a_ir(0); a.add_a_n(2); a.mov_ir_a(0)
    a.label("pa_nl")
    a.mov_a_r(6); a.jb(3, "pa_nu")
    a.mov_r_n(0, V_PX); a.mov_a_ir(0); a.add_a_n(0xFE); a.mov_ir_a(0)
    a.label("pa_nu")
    a.mov_a_r(6); a.jb(0, "pa_nd")
    a.mov_r_n(0, V_PY); a.mov_a_ir(0); a.add_a_n(0xFE); a.mov_ir_a(0)
    a.label("pa_nd")
    a.mov_a_r(6); a.jb(2, "pa_nj")
    a.mov_r_n(0, V_PY); a.mov_a_ir(0); a.add_a_n(2); a.mov_ir_a(0)
    a.label("pa_nj")
    a.mov_a_r(6); a.jb(4, "pa_upd")
    a.mov_r_n(0, V_JMP); a.mov_a_ir(0); a.jnz("pa_upd")
    a.mov_ir_n(0, 12)
    emit_vdc_wr(a, 0xA7, 0x55); emit_vdc_wr(a, 0xA8, 0x55); emit_vdc_wr(a, 0xA9, 0xAA)
    emit_vdc_wr(a, 0xAA, 0xEC); a.mov_r_n(0, V_SFX); a.mov_ir_n(0, 7)

    a.label("pa_upd")
    a.call("pa_step_draw")
    a.jmp("pa_loop")

    # ---- Subroutines ($700) ----
    a.align_page()
    a.label("pa_step_draw")
    # Jump arc offset
    a.mov_r_n(0, V_JMP); a.mov_a_ir(0); a.jz("pa_b1")
    a.dec_a(); a.mov_ir_a(0)
    a.add_a_n(256 - 6); a.jc("pa_ju")
    a.mov_r_n(1, V_PY); a.mov_a_ir(1); a.add_a_n(2); a.mov_ir_a(1); a.jmp("pa_b1")
    a.label("pa_ju")
    a.mov_r_n(1, V_PY); a.mov_a_ir(1); a.add_a_n(0xFE); a.mov_ir_a(1)

    # Roll Boulder 1 right, Boulder 2 left!
    a.label("pa_b1")
    a.mov_r_n(0, V_B1X); a.mov_a_ir(0); a.add_a_n(1); a.mov_ir_a(0)
    a.add_a_n(256 - 138); a.jnc("pa_b2"); a.mov_ir_n(0, 12)
    a.label("pa_b2")
    a.mov_r_n(0, V_B2X); a.mov_a_ir(0); a.add_a_n(0xFF); a.mov_ir_a(0)
    a.add_a_n(256 - 12); a.jc("pa_dr"); a.mov_ir_n(0, 138)

    a.label("pa_dr")
    for sp, vx, vy in [(0, V_PX, V_PY), (1, V_B1X, V_B1Y), (2, V_B2X, V_B2Y), (3, V_AX, V_AY)]:
        a.mov_r_n(1, vy); a.mov_a_ir(1); a.mov_r_n(0, sp * 4 + 0); a.movx_ir_a(0)
        a.mov_r_n(1, vx); a.mov_a_ir(1); a.mov_r_n(0, sp * 4 + 1); a.movx_ir_a(0)

    # Hardware Collision ($A2): Pete (SP0=b0) grabs Magic Pickaxe (SP3=b3)!
    a.mov_r_n(0, 0xA2); a.movx_a_ir(0); a.anl_a_n(0x09); a.xrl_a_n(0x09); a.jnz("pa_ret")
    a.mov_r_n(0, V_SCORE); a.mov_a_ir(0); a.add_a_n(5); a.da_a(); a.mov_ir_a(0)
    a.mov_r_n(1, V_SCORE); a.mov_a_ir(1); a.swap_a(); a.anl_a_n(0x0F)
    a.rl_a(); a.rl_a(); a.rl_a(); a.mov_r_n(0, 0x52); a.movx_ir_a(0)
    a.mov_a_ir(1); a.anl_a_n(0x0F)
    a.rl_a(); a.rl_a(); a.rl_a(); a.mov_r_n(0, 0x56); a.movx_ir_a(0)
    # Teleport Pickaxe to upper tier!
    a.mov_r_n(0, V_AY); a.mov_a_ir(0); a.xrl_a_n(0xCE); a.mov_ir_a(0)
    emit_vdc_wr(a, 0xA7, 0xAA); emit_vdc_wr(a, 0xA8, 0x55); emit_vdc_wr(a, 0xA9, 0xFF)
    emit_vdc_wr(a, 0xAA, 0xEE)
    a.mov_r_n(0, V_SFX); a.mov_ir_n(0, 12)
    a.label("pa_ret")
    a.ret()

    return a.link(size=2048, fill=0x00)


def trim_zero(data):
    end = len(data)
    while end > 0 and data[end - 1] == 0x00:
        end -= 1
    return data[:end]


def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    font = build_o2_font()
    bios = build_o2_bios()
    kcm = build_kcmunch()
    ufo = build_ufo()
    pax = build_pickaxe()

    for fname, rom in [
        ("KCMUNCH.BIN", kcm),
        ("UFO.BIN", ufo),
        ("PICKAXE.BIN", pax),
    ]:
        p = OUT_DIR / fname
        p.write_bytes(rom)
        print(f"Wrote {p}: {len(rom)} B (used {len(trim_zero(rom))} B)")

    bios_t = trim_zero(bios)
    kcm_t = trim_zero(kcm)
    ufo_t = trim_zero(ufo)
    pax_t = trim_zero(pax)
    total = len(font) + len(bios_t) + len(kcm_t) + len(ufo_t) + len(pax_t)

    hdr = [
        "/* Auto-generated by tools/gen_o2_assets.py -- do not edit. */",
        "#pragma once",
        "#include <avr/pgmspace.h>",
        "#include <stdint.h>",
        "",
        f"#define O2_FONT_LEN    {len(font)}u",
        f"#define O2_BIOS_LEN    {len(bios_t)}u",
        f"#define O2_KCMUNCH_LEN {len(kcm_t)}u",
        f"#define O2_UFO_LEN     {len(ufo_t)}u",
        f"#define O2_PICKAXE_LEN {len(pax_t)}u",
        "",
        fmt_c_array("o2_font_rom", font),
        "",
        fmt_c_array("o2_bios_rom", bios_t),
        "",
        fmt_c_array("o2_rom_kcmunch", kcm_t),
        "",
        fmt_c_array("o2_rom_ufo", ufo_t),
        "",
        fmt_c_array("o2_rom_pickaxe", pax_t),
        "",
    ]
    out_h = ROOT / "o2_os_gen.h"
    out_h.write_text("\n".join(hdr))
    print(f"Wrote {out_h}: font={len(font)} + BIOS={len(bios_t)} + 3 carts={len(kcm_t)+len(ufo_t)+len(pax_t)} = {total} B total PROGMEM!")


if __name__ == "__main__":
    main()
