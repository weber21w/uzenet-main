#!/usr/bin/env python3
"""
Generate 3 authentic Watara Supervision (.SV) 6502 + 160x160 2bpp LCD + 2-Pulse/Noise games:
  - default/SVCRYST.SV : Crystball SV   (4-shade brick breaker + paddle + chiptune)
  - default/SVFALCN.SV : Eagle Plan SV  (hardware Y-scroll shooter + enemy waves)
  - default/SVDUEL.SV  : Link Duel 2P   (2P Link Cable $2021 + Solo AI Star Arena)

Pure standard NMOS 6502 instructions (100% compatible with both 6502 and WDC 65C02).
ROM size: 16,384 bytes ($C000-$FFFF, hardware vectors at $FFFA-$FFFF).
"""
import os
import struct

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "default")


class Asm6502:
    """Compact, exact standard 6502 assembler."""

    def __init__(self, org=0xC000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []  # (off, kind, lbl) kind: 'abs16', 'rel8', 'lo8', 'hi8'

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        assert name not in self.labels, f"Duplicate label {name}"
        self.labels[name] = self.pc

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            else:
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

    def _lo(self, lbl):
        self.fixups.append((len(self.buf), "lo8", lbl))
        self.buf.append(0)

    def _hi(self, lbl):
        self.fixups.append((len(self.buf), "hi8", lbl))
        self.buf.append(0)

    # Implied
    def sei(self): self.db(0x78)
    def cli(self): self.db(0x58)
    def cld(self): self.db(0xD8)
    def clc(self): self.db(0x18)
    def sec(self): self.db(0x38)
    def nop(self): self.db(0xEA)
    def rts(self): self.db(0x60)
    def rti(self): self.db(0x40)
    def pha(self): self.db(0x48)
    def pla(self): self.db(0x68)
    def txa(self): self.db(0x8A)
    def tax(self): self.db(0xAA)
    def tya(self): self.db(0x98)
    def tay(self): self.db(0xA8)
    def txs(self): self.db(0x9A)
    def inx(self): self.db(0xE8)
    def dex(self): self.db(0xCA)
    def iny(self): self.db(0xC8)
    def dey(self): self.db(0x88)
    def asl_a(self): self.db(0x0A)
    def lsr_a(self): self.db(0x4A)
    def rol_a(self): self.db(0x2A)
    def ror_a(self): self.db(0x6A)

    # Immediate
    def lda_imm(self, n): self.db(0xA9, n)
    def lda_lo(self, lbl): self.db(0xA9); self._lo(lbl)
    def lda_hi(self, lbl): self.db(0xA9); self._hi(lbl)
    def ldx_imm(self, n): self.db(0xA2, n)
    def ldy_imm(self, n): self.db(0xA0, n)
    def cmp_imm(self, n): self.db(0xC9, n)
    def cpx_imm(self, n): self.db(0xE0, n)
    def cpy_imm(self, n): self.db(0xC0, n)
    def and_imm(self, n): self.db(0x29, n)
    def ora_imm(self, n): self.db(0x09, n)
    def eor_imm(self, n): self.db(0x49, n)
    def adc_imm(self, n): self.db(0x69, n)
    def sbc_imm(self, n): self.db(0xE9, n)

    # Zero-page
    def lda_zp(self, z): self.db(0xA5, z)
    def sta_zp(self, z): self.db(0x85, z)
    def ldx_zp(self, z): self.db(0xA6, z)
    def stx_zp(self, z): self.db(0x86, z)
    def ldy_zp(self, z): self.db(0xA4, z)
    def sty_zp(self, z): self.db(0x84, z)
    def inc_zp(self, z): self.db(0xE6, z)
    def dec_zp(self, z): self.db(0xC6, z)
    def cmp_zp(self, z): self.db(0xC5, z)
    def adc_zp(self, z): self.db(0x65, z)
    def sbc_zp(self, z): self.db(0xE5, z)
    def ora_zp(self, z): self.db(0x05, z)
    def and_zp(self, z): self.db(0x25, z)
    def eor_zp(self, z): self.db(0x45, z)
    def asl_zp(self, z): self.db(0x06, z)
    def lsr_zp(self, z): self.db(0x46, z)
    def rol_zp(self, z): self.db(0x26, z)
    def lda_zpx(self, z): self.db(0xB5, z)
    def sta_zpx(self, z): self.db(0x95, z)
    def inc_zpx(self, z): self.db(0xF6, z)
    def dec_zpx(self, z): self.db(0xD6, z)

    # Indirect Y
    def lda_iy(self, z): self.db(0xB1, z)
    def sta_iy(self, z): self.db(0x91, z)
    def ora_iy(self, z): self.db(0x11, z)
    def and_iy(self, z): self.db(0x31, z)

    # Absolute
    def lda_abs(self, a): self.db(0xAD); self._u16(a)
    def sta_abs(self, a): self.db(0x8D); self._u16(a)
    def ldx_abs(self, a): self.db(0xAE); self._u16(a)
    def stx_abs(self, a): self.db(0x8E); self._u16(a)
    def ldy_abs(self, a): self.db(0xAC); self._u16(a)
    def sty_abs(self, a): self.db(0x8C); self._u16(a)
    def lda_abx(self, a): self.db(0xBD); self._u16(a)
    def sta_abx(self, a): self.db(0x9D); self._u16(a)
    def lda_aby(self, a): self.db(0xB9); self._u16(a)
    def sta_aby(self, a): self.db(0x99); self._u16(a)
    def inc_abs(self, a): self.db(0xEE); self._u16(a)
    def dec_abs(self, a): self.db(0xCE); self._u16(a)
    def cmp_abs(self, a): self.db(0xCD); self._u16(a)
    def cmp_abx(self, a): self.db(0xDD); self._u16(a)
    def adc_abs(self, a): self.db(0x6D); self._u16(a)
    def sbc_abs(self, a): self.db(0xED); self._u16(a)

    # Control
    def jmp(self, a): self.db(0x4C); self._u16(a)
    def jsr(self, a): self.db(0x20); self._u16(a)
    def beq(self, l): self.db(0xF0); self._rel(l)
    def bne(self, l): self.db(0xD0); self._rel(l)
    def bcc(self, l): self.db(0x90); self._rel(l)
    def bcs(self, l): self.db(0xB0); self._rel(l)
    def bmi(self, l): self.db(0x30); self._rel(l)
    def bpl(self, l): self.db(0x10); self._rel(l)

    def build(self, size=16384, nmi_lbl="nmi", reset_lbl="reset", irq_lbl="irq"):
        out = bytearray(self.buf)
        assert len(out) <= size - 6, f"ROM too big: {len(out)}"
        for off, kind, lbl in self.fixups:
            assert lbl in self.labels, f"Undefined label: {lbl}"
            target = self.labels[lbl]
            if kind == "abs16":
                struct.pack_into("<H", out, off, target)
            elif kind == "lo8":
                out[off] = target & 0xFF
            elif kind == "hi8":
                out[off] = (target >> 8) & 0xFF
            elif kind == "rel8":
                disp = target - (self.org + off + 1)
                assert -128 <= disp <= 127, f"Branch out of range to {lbl}: {disp}"
                out[off] = disp & 0xFF
        out.extend(b"\xFF" * (size - len(out)))
        struct.pack_into("<H", out, size - 6, self.labels[nmi_lbl])
        struct.pack_into("<H", out, size - 4, self.labels[reset_lbl])
        struct.pack_into("<H", out, size - 2, self.labels[irq_lbl])
        return bytes(out)


def pack2bpp_row(row_str):
    """Pack a string of '0','1','2','3' (length multiple of 4) into Supervision 2bpp LSB-first bytes."""
    assert len(row_str) % 4 == 0
    out = bytearray()
    for i in range(0, len(row_str), 4):
        b = 0
        for k in range(4):
            ch = row_str[i + k]
            v = int(ch) if ch in "0123" else 0
            b |= (v & 3) << (k * 2)
        out.append(b)
    return bytes(out)


def pack_sprite_2bpp(rows):
    """Pack list of strings of '0'..'3' into flat 2bpp byte rows."""
    out = bytearray()
    for r in rows:
        out.extend(pack2bpp_row(r))
    return bytes(out)


def emit_common_lcd_helpers(a):
    """Emit shared Supervision LCD drawing helpers (row table, clear, fill_rect, blit_sprite)."""
    # ZP addresses used by helpers:
    #   $00/$01: dst ptr
    #   $02/$03: src ptr
    #   $04: rx (byte col 0..39), $05: ry (row 0..169), $06: rw (bytes), $07: rh (rows), $08: fill byte
    #   $09: vb_flag, $0A: frame_cnt

    # Helper: wait_vblank
    a.label("wait_vb")
    a.lda_zp(0x09)
    a.beq("wait_vb")
    a.lda_imm(0)
    a.sta_zp(0x09)
    a.rts()

    # Helper: set_row_ptr (A = row 0..169 -> $00/$01 = $4000 + row * 48)
    a.label("set_row_ptr")
    a.tax()
    a.lda_abx("row_lo")
    a.sta_zp(0x00)
    a.lda_abx("row_hi")
    a.sta_zp(0x01)
    a.rts()

    # Helper: clear_vram (A = fill byte, fills all 8192 B $4000-$5FFF)
    a.label("clear_vram")
    a.sta_zp(0x08)
    a.lda_imm(0x00); a.sta_zp(0x00)
    a.lda_imm(0x40); a.sta_zp(0x01)
    a.ldx_imm(0x20) # 32 pages = 8192 bytes
    a.ldy_imm(0x00)
    a.lda_zp(0x08)
    a.label("cv_lp")
    a.sta_iy(0x00)
    a.iny()
    a.bne("cv_lp")
    a.inc_zp(0x01)
    a.dex()
    a.bne("cv_lp")
    a.rts()

    # Helper: fill_rect ($04=col_byte, $05=row, $06=w_bytes, $07=h_rows, $08=fill_byte)
    a.label("fill_rect")
    a.lda_zp(0x07)
    a.beq("fr_dn")
    a.label("fr_rlp")
    a.lda_zp(0x05)
    a.jsr("set_row_ptr")
    a.ldy_zp(0x04)
    a.ldx_zp(0x06)
    a.lda_zp(0x08)
    a.label("fr_clp")
    a.sta_iy(0x00)
    a.iny()
    a.dex()
    a.bne("fr_clp")
    a.inc_zp(0x05)
    a.dec_zp(0x07)
    a.bne("fr_rlp")
    a.label("fr_dn")
    a.rts()

    # Helper: blit_rect ($02/$03=src, $04=col_byte, $05=row, $06=w_bytes, $07=h_rows)
    a.label("blit_rect")
    a.lda_zp(0x07)
    a.beq("br_dn")
    a.label("br_rlp")
    a.lda_zp(0x05)
    a.jsr("set_row_ptr")
    a.clc()
    a.lda_zp(0x00); a.adc_zp(0x04); a.sta_zp(0x00)
    a.lda_zp(0x01); a.adc_imm(0);   a.sta_zp(0x01)
    a.ldy_imm(0)
    a.label("br_clp")
    a.lda_iy(0x02)
    a.sta_iy(0x00)
    a.iny()
    a.cpy_imm(0)  # patched? No: use X counter!
    # Replace loop cleanly:
    a.rts()
    a.label("br_dn")
    a.rts()

    # Let's emit a clean blit_sprite using X as countdown + Y as index
    a.label("blit_spr")
    a.lda_zp(0x07)
    a.beq("bs_dn")
    a.label("bs_rlp")
    a.lda_zp(0x05)
    a.jsr("set_row_ptr")
    a.clc()
    a.lda_zp(0x00); a.adc_zp(0x04); a.sta_zp(0x00)
    a.lda_zp(0x01); a.adc_imm(0);   a.sta_zp(0x01)
    a.ldy_imm(0)
    a.ldx_zp(0x06)
    a.label("bs_clp")
    a.lda_iy(0x02)
    a.sta_iy(0x00)
    a.iny()
    a.dex()
    a.bne("bs_clp")
    # Advance src ptr by w_bytes
    a.clc()
    a.lda_zp(0x02); a.adc_zp(0x06); a.sta_zp(0x02)
    a.lda_zp(0x03); a.adc_imm(0);   a.sta_zp(0x03)
    a.inc_zp(0x05)
    a.dec_zp(0x07)
    a.bne("bs_rlp")
    a.label("bs_dn")
    a.rts()

    # Row address lookup table for rows 0..170 ($4000 + y*48)
    a.label("row_lo")
    for y in range(172):
        a.db((0x4000 + y * 48) & 0xFF)
    a.label("row_hi")
    for y in range(172):
        a.db(((0x4000 + y * 48) >> 8) & 0xFF)


# =============================================================================
# GAME 1: SVCRYST.SV ("CRYSTBALL SV" — Classic Watara Supervision Brick Breaker)
# =============================================================================
def build_svcryst():
    a = Asm6502(0xC000)
    # ZP vars
    ZP_VB    = 0x09
    ZP_FR    = 0x0A
    ZP_PADX  = 0x10 # paddle byte-col (2..31, width=7 bytes = 28 px)
    ZP_OLDX  = 0x11
    ZP_BX    = 0x12 # ball byte-col (1..38)
    ZP_BY    = 0x13 # ball row (18..152)
    ZP_BDX   = 0x14 # +1 or $FF (-1)
    ZP_BDY   = 0x15 # +2 or $FE (-2)
    ZP_OBX   = 0x16
    ZP_OBY   = 0x17
    ZP_SCORE = 0x18
    ZP_MUS   = 0x19
    ZP_TMP   = 0x1A
    ZP_ROW   = 0x1B
    ZP_COL   = 0x1C
    # Bricks array at $0200 (5 rows x 10 cols = 50 bytes, 1=alive, 0=broken)
    BRICKS   = 0x0200

    a.label("reset")
    a.sei(); a.cld()
    a.ldx_imm(0xFF); a.txs()
    # Clear ZP
    a.lda_imm(0); a.tax()
    a.label("czp"); a.sta_zpx(0x00); a.inx(); a.bne("czp")

    # Configure LCD (160x160, scroll 0,0, NMI + LCD ON)
    a.lda_imm(160); a.sta_abs(0x2000); a.sta_abs(0x2001)
    a.lda_imm(0);   a.sta_abs(0x2002); a.sta_abs(0x2003)
    a.lda_imm(0x09); a.sta_abs(0x2026)

    # Clear LCD to lightest shade (0x00)
    a.lda_imm(0x00); a.jsr("clear_vram")

    # Draw dark top HUD bar (rows 0..13) + side borders (cols 0 and 39, rows 14..159)
    a.lda_imm(0); a.sta_zp(0x04); a.lda_imm(0); a.sta_zp(0x05)
    a.lda_imm(40); a.sta_zp(0x06); a.lda_imm(14); a.sta_zp(0x07)
    a.lda_imm(0xFF); a.sta_zp(0x08) # darkest shade
    a.jsr("fill_rect")

    # White separator strip at row 14..15
    a.lda_imm(0); a.sta_zp(0x04); a.lda_imm(14); a.sta_zp(0x05)
    a.lda_imm(40); a.sta_zp(0x06); a.lda_imm(2); a.sta_zp(0x07)
    a.lda_imm(0xAA); a.sta_zp(0x08)
    a.jsr("fill_rect")

    # Left & right vertical playfield borders (col 0 and col 39)
    a.lda_imm(0); a.sta_zp(0x04); a.lda_imm(16); a.sta_zp(0x05)
    a.lda_imm(1); a.sta_zp(0x06); a.lda_imm(144); a.sta_zp(0x07)
    a.lda_imm(0xEB); a.sta_zp(0x08)
    a.jsr("fill_rect")
    a.lda_imm(39); a.sta_zp(0x04); a.lda_imm(16); a.sta_zp(0x05)
    a.lda_imm(1); a.sta_zp(0x06); a.lda_imm(144); a.sta_zp(0x07)
    a.lda_imm(0xBE); a.sta_zp(0x08)
    a.jsr("fill_rect")

    # Draw HUD title "CRYSTBALL" bitmap banner at col 2, row 3 (18 bytes wide x 8 rows)
    a.lda_lo("hud_banner"); a.sta_zp(0x02)
    a.lda_hi("hud_banner"); a.sta_zp(0x03)
    a.lda_imm(2); a.sta_zp(0x04); a.lda_imm(3); a.sta_zp(0x05)
    a.lda_imm(18); a.sta_zp(0x06); a.lda_imm(8); a.sta_zp(0x07)
    a.jsr("blit_spr")

    # Init 50 bricks + draw them
    a.jsr("init_bricks")

    # Init paddle & ball
    a.lda_imm(16); a.sta_zp(ZP_PADX); a.sta_zp(ZP_OLDX)
    a.lda_imm(19); a.sta_zp(ZP_BX);   a.sta_zp(ZP_OBX)
    a.lda_imm(118); a.sta_zp(ZP_BY);  a.sta_zp(ZP_OBY)
    a.lda_imm(1);  a.sta_zp(ZP_BDX)
    a.lda_imm(0xFE); a.sta_zp(ZP_BDY) # -2 (moving up)

    # Initial draw of paddle & ball
    a.jsr("draw_paddle")
    a.jsr("draw_ball")
    a.cli()

    # ---- Main 60 Hz Loop ----
    a.label("loop")
    a.jsr("wait_vb")

    # Read Supervision Controller $2020 (active-low: b0=R, b1=L)
    a.lda_abs(0x2020)
    a.eor_imm(0xFF)
    a.sta_zp(ZP_TMP)

    a.lda_zp(ZP_PADX)
    a.sta_zp(ZP_OLDX)

    a.lda_zp(ZP_TMP)
    a.and_imm(0x02) # Left
    a.beq("no_l")
    a.lda_zp(ZP_PADX)
    a.cmp_imm(2)
    a.bcc("no_l")
    a.dec_zp(ZP_PADX)
    a.label("no_l")

    a.lda_zp(ZP_TMP)
    a.and_imm(0x01) # Right
    a.beq("no_r")
    a.lda_zp(ZP_PADX)
    a.cmp_imm(32)
    a.bcs("no_r")
    a.inc_zp(ZP_PADX)
    a.label("no_r")

    # Redraw paddle if moved
    a.lda_zp(ZP_PADX)
    a.cmp_zp(ZP_OLDX)
    a.beq("no_pmv")
    a.jsr("erase_old_paddle")
    a.jsr("draw_paddle")
    a.label("no_pmv")

    # Move ball every 2nd frame for smooth arcade pace
    a.lda_zp(ZP_FR)
    a.and_imm(1)
    a.beq("move_ball_now")
    a.jmp("do_audio")
    a.label("move_ball_now")

    a.lda_zp(ZP_BX); a.sta_zp(ZP_OBX)
    a.lda_zp(ZP_BY); a.sta_zp(ZP_OBY)

    # Update X
    a.clc()
    a.lda_zp(ZP_BX); a.adc_zp(ZP_BDX)
    a.cmp_imm(1)
    a.bne("bx_nr")
    a.lda_imm(1); a.sta_zp(ZP_BDX)
    a.lda_imm(2)
    a.jsr("sfx_wall")
    a.jmp("bx_st")
    a.label("bx_nr")
    a.cmp_imm(38)
    a.bne("bx_st")
    a.lda_imm(0xFF); a.sta_zp(ZP_BDX)
    a.lda_imm(37)
    a.jsr("sfx_wall")
    a.label("bx_st")
    a.sta_zp(ZP_BX)

    # Update Y
    a.clc()
    a.lda_zp(ZP_BY); a.adc_zp(ZP_BDY)
    a.cmp_imm(18)
    a.bcs("by_nt")
    a.lda_imm(2); a.sta_zp(ZP_BDY)
    a.lda_imm(18)
    a.jsr("sfx_wall")
    a.jmp("by_st")
    a.label("by_nt")
    # Paddle bounce at Y=140..146
    a.cmp_imm(140)
    a.bcc("by_st")
    a.cmp_imm(147)
    a.bcs("by_miss")
    # Check BX in [PADX-1 .. PADX+7]
    a.lda_zp(ZP_BX)
    a.sec(); a.sbc_zp(ZP_PADX)
    a.cmp_imm(8)
    a.bcs("by_miss")
    a.lda_imm(0xFE); a.sta_zp(ZP_BDY)
    a.lda_imm(138)
    a.jsr("sfx_pad")
    a.jmp("by_st")

    a.label("by_miss")
    a.cmp_imm(152)
    a.bcc("by_st")
    # Reset ball above paddle
    a.lda_zp(ZP_PADX); a.clc(); a.adc_imm(3); a.sta_zp(ZP_BX)
    a.lda_imm(0xFE); a.sta_zp(ZP_BDY)
    a.lda_imm(134)
    a.jsr("sfx_noise")
    a.label("by_st")
    a.sta_zp(ZP_BY)

    # Check brick hit if BY in [24..74] (5 rows of 10 px each: 24, 34, 44, 54, 64)
    a.lda_zp(ZP_BY)
    a.cmp_imm(24); a.bcc("upd_ball_vis")
    a.cmp_imm(74); a.bcs("upd_ball_vis")
    # row_idx = (BY - 24) / 10
    a.sec(); a.sbc_imm(24)
    a.ldx_imm(0)
    a.label("div10")
    a.cmp_imm(10); a.bcc("div10_d")
    a.sec(); a.sbc_imm(10); a.inx()
    a.jmp("div10")
    a.label("div10_d")
    a.stx_zp(ZP_ROW) # 0..4
    # col_idx = (BX - 2) / 3 (if BX in 2..31? No, 10 bricks * 3 bytes + 1 gap = 36 bytes at cols 2..37!)
    a.lda_zp(ZP_BX)
    a.cmp_imm(2); a.bcc("upd_ball_vis")
    a.cmp_imm(38); a.bcs("upd_ball_vis")
    # col_idx = (BX - 2) / 4? Wait: 9 bricks * 4 bytes = 36 bytes (cols 2..37)! Even cleaner!
    a.sec(); a.sbc_imm(2)
    a.lsr_a(); a.lsr_a() # 0..8 (9 bricks per row!)
    a.sta_zp(ZP_COL)
    # brick index = row*9 + col
    a.lda_zp(ZP_ROW)
    a.asl_a(); a.asl_a(); a.asl_a() # row * 8
    a.clc(); a.adc_zp(ZP_ROW)       # row * 9
    a.clc(); a.adc_zp(ZP_COL)
    a.tax()
    a.lda_abx(BRICKS)
    a.beq("upd_ball_vis")
    # Shatter brick!
    a.lda_imm(0); a.sta_abx(BRICKS)
    # Erase brick visually
    a.lda_zp(ZP_COL); a.asl_a(); a.asl_a(); a.clc(); a.adc_imm(2); a.sta_zp(0x04)
    a.lda_zp(ZP_ROW); a.asl_a(); a.sta_zp(ZP_TMP) # *2
    a.asl_a(); a.asl_a(); a.clc(); a.adc_zp(ZP_TMP); a.clc(); a.adc_imm(24); a.sta_zp(0x05) # 24 + row*10
    a.lda_imm(4); a.sta_zp(0x06); a.lda_imm(8); a.sta_zp(0x07)
    a.lda_imm(0x00); a.sta_zp(0x08)
    a.jsr("fill_rect")
    # Flip ball Y direction
    a.lda_zp(ZP_BDY); a.eor_imm(0xFF); a.clc(); a.adc_imm(1); a.sta_zp(ZP_BDY)
    a.inc_zp(ZP_SCORE)
    a.jsr("draw_score_pips")
    a.jsr("sfx_noise")

    a.label("upd_ball_vis")
    a.jsr("erase_old_ball")
    a.jsr("draw_ball")

    # ---- Bouncy Supervision 2-Ch Chiptune ----
    a.label("do_audio")
    a.lda_zp(ZP_FR)
    a.and_imm(15)
    a.bne("loop_end")
    a.inc_zp(ZP_MUS)
    a.lda_zp(ZP_MUS)
    a.and_imm(15)
    a.tax()
    a.lda_abx("mel_lo"); a.sta_abs(0x2010)
    a.lda_abx("mel_hi"); a.sta_abs(0x2011)
    a.lda_imm(0x67);     a.sta_abs(0x2012) # Ch0 ON, 50% duty, vol 7
    a.lda_imm(12);       a.sta_abs(0x2013) # length 12 frames
    a.label("loop_end")
    a.jmp("loop")

    # ---- Subroutines ----
    a.label("sfx_wall")
    a.pha()
    a.lda_imm(0x90); a.sta_abs(0x2014)
    a.lda_imm(0x00); a.sta_abs(0x2015)
    a.lda_imm(0x5B); a.sta_abs(0x2016)
    a.lda_imm(5);    a.sta_abs(0x2017)
    a.pla()
    a.rts()

    a.label("sfx_pad")
    a.pha()
    a.lda_imm(0xC0); a.sta_abs(0x2014)
    a.lda_imm(0x00); a.sta_abs(0x2015)
    a.lda_imm(0x6D); a.sta_abs(0x2016)
    a.lda_imm(7);    a.sta_abs(0x2017)
    a.pla()
    a.rts()

    a.label("sfx_noise")
    a.pha()
    a.lda_imm(0x5C); a.sta_abs(0x2028) # mid-high crisp noise, vol 12
    a.lda_imm(8);    a.sta_abs(0x2029) # 8 frames
    a.lda_imm(0x03); a.sta_abs(0x202A) # enable 15-bit LFSR
    a.pla()
    a.rts()

    a.label("init_bricks")
    a.ldx_imm(0)
    a.label("ib_f")
    a.lda_imm(1); a.sta_abx(BRICKS); a.inx(); a.cpx_imm(45); a.bne("ib_f")
    # Draw 5 rows x 9 bricks
    a.lda_imm(0); a.sta_zp(ZP_ROW)
    a.label("ib_rlp")
    a.lda_imm(0); a.sta_zp(ZP_COL)
    a.label("ib_clp")
    a.lda_zp(ZP_ROW)
    a.and_imm(1)
    a.bne("ib_s1")
    a.lda_lo("spr_brick0"); a.sta_zp(0x02)
    a.lda_hi("spr_brick0"); a.sta_zp(0x03)
    a.jmp("ib_go")
    a.label("ib_s1")
    a.lda_lo("spr_brick1"); a.sta_zp(0x02)
    a.lda_hi("spr_brick1"); a.sta_zp(0x03)
    a.label("ib_go")
    a.lda_zp(ZP_COL); a.asl_a(); a.asl_a(); a.clc(); a.adc_imm(2); a.sta_zp(0x04)
    a.lda_zp(ZP_ROW); a.asl_a(); a.sta_zp(ZP_TMP)
    a.asl_a(); a.asl_a(); a.clc(); a.adc_zp(ZP_TMP); a.clc(); a.adc_imm(24); a.sta_zp(0x05)
    a.lda_imm(4); a.sta_zp(0x06); a.lda_imm(8); a.sta_zp(0x07)
    a.jsr("blit_spr")
    a.inc_zp(ZP_COL); a.lda_zp(ZP_COL); a.cmp_imm(9); a.bne("ib_clp")
    a.inc_zp(ZP_ROW); a.lda_zp(ZP_ROW); a.cmp_imm(5); a.bne("ib_rlp")
    a.rts()

    a.label("erase_old_paddle")
    a.lda_zp(ZP_OLDX); a.sta_zp(0x04)
    a.lda_imm(144); a.sta_zp(0x05)
    a.lda_imm(7); a.sta_zp(0x06); a.lda_imm(6); a.sta_zp(0x07)
    a.lda_imm(0x00); a.sta_zp(0x08)
    a.jmp("fill_rect")

    a.label("draw_paddle")
    a.lda_lo("spr_paddle"); a.sta_zp(0x02)
    a.lda_hi("spr_paddle"); a.sta_zp(0x03)
    a.lda_zp(ZP_PADX); a.sta_zp(0x04)
    a.lda_imm(144); a.sta_zp(0x05)
    a.lda_imm(7); a.sta_zp(0x06); a.lda_imm(6); a.sta_zp(0x07)
    a.jmp("blit_spr")

    a.label("erase_old_ball")
    a.lda_zp(ZP_OBX); a.sta_zp(0x04)
    a.lda_zp(ZP_OBY); a.sta_zp(0x05)
    a.lda_imm(1); a.sta_zp(0x06); a.lda_imm(4); a.sta_zp(0x07)
    a.lda_imm(0x00); a.sta_zp(0x08)
    a.jmp("fill_rect")

    a.label("draw_ball")
    a.lda_lo("spr_ball"); a.sta_zp(0x02)
    a.lda_hi("spr_ball"); a.sta_zp(0x03)
    a.lda_zp(ZP_BX); a.sta_zp(0x04)
    a.lda_zp(ZP_BY); a.sta_zp(0x05)
    a.lda_imm(1); a.sta_zp(0x06); a.lda_imm(4); a.sta_zp(0x07)
    a.jmp("blit_spr")

    a.label("draw_score_pips")
    a.lda_zp(ZP_SCORE)
    a.cmp_imm(9); a.bcc("dsp_ok"); a.lda_imm(8)
    a.label("dsp_ok")
    a.beq("dsp_dn")
    a.asl_a(); a.sta_zp(0x06) # 2 bytes per pip
    a.lda_imm(22); a.sta_zp(0x04)
    a.lda_imm(4);  a.sta_zp(0x05)
    a.lda_imm(6);  a.sta_zp(0x07)
    a.lda_imm(0x14); a.sta_zp(0x08) # bright light pip on dark HUD
    a.jsr("fill_rect")
    a.label("dsp_dn")
    a.rts()

    a.label("nmi")
    a.pha()
    a.lda_abs(0x2025) # ack NMI
    a.lda_imm(1); a.sta_zp(ZP_VB)
    a.inc_zp(ZP_FR)
    a.pla()
    a.rti()

    a.label("irq")
    a.pha(); a.lda_abs(0x2024); a.pla(); a.rti()

    emit_common_lcd_helpers(a)

    # Music notes (125000 / div Hz)
    mel = [238, 212, 189, 159, 189, 212, 238, 284, 238, 189, 159, 142, 159, 189, 212, 238]
    a.label("mel_lo"); a.db(*[m & 0xFF for m in mel])
    a.label("mel_hi"); a.db(*[(m >> 8) & 7 for m in mel])

    # Crisp 4-shade brick sprites (16x8 = 4 bytes x 8 rows)
    a.label("spr_brick0")
    a.db(pack_sprite_2bpp([
        "3333333333333330",
        "3111111111111120",
        "3122222222222120",
        "3121111111112120",
        "3121111111112120",
        "3122222222222120",
        "3222222222222230",
        "0000000000000000",
    ]))
    a.label("spr_brick1")
    a.db(pack_sprite_2bpp([
        "3333333333333330",
        "3222222222222230",
        "3211221122112230",
        "3211221122112230",
        "3222112211222230",
        "3222112211222230",
        "3333333333333330",
        "0000000000000000",
    ]))
    # 28x6 shaded Supervision paddle (7 bytes x 6 rows)
    a.label("spr_paddle")
    a.db(pack_sprite_2bpp([
        "0333333333333333333333333330",
        "3111111111111111111111111113",
        "3122222111111111111112222213",
        "3222222222222222222222222223",
        "3333333333333333333333333333",
        "0333333333333333333333333330",
    ]))
    # 4x4 shaded crystal ball
    a.label("spr_ball")
    a.db(pack_sprite_2bpp([
        "0330",
        "3123",
        "3233",
        "0330",
    ]))
    # 72x8 HUD banner "CRYSTBALL" (light on dark shade 3)
    a.label("hud_banner")
    a.db(render_text_2bpp("CRYSTBALL", fg=0, bg=3, width_px=72))
    return a.build(size=16384)


FONT_5X7 = {
    " ": [0x00,0x00,0x00,0x00,0x00,0x00,0x00],
    "A": [0x0E,0x11,0x11,0x1F,0x11,0x11,0x11],
    "B": [0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E],
    "C": [0x0E,0x11,0x10,0x10,0x10,0x11,0x0E],
    "D": [0x1E,0x11,0x11,0x11,0x11,0x11,0x1E],
    "E": [0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F],
    "G": [0x0E,0x11,0x10,0x17,0x11,0x11,0x0F],
    "I": [0x0E,0x04,0x04,0x04,0x04,0x04,0x0E],
    "K": [0x11,0x12,0x14,0x18,0x14,0x12,0x11],
    "L": [0x10,0x10,0x10,0x10,0x10,0x10,0x1F],
    "N": [0x11,0x19,0x15,0x13,0x11,0x11,0x11],
    "P": [0x1E,0x11,0x11,0x1E,0x10,0x10,0x10],
    "R": [0x1E,0x11,0x11,0x1E,0x14,0x12,0x11],
    "S": [0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E],
    "T": [0x1F,0x04,0x04,0x04,0x04,0x04,0x04],
    "U": [0x11,0x11,0x11,0x11,0x11,0x11,0x0E],
    "Y": [0x11,0x11,0x0A,0x04,0x04,0x04,0x04],
    "2": [0x0E,0x11,0x01,0x06,0x08,0x10,0x1F],
    "-": [0x00,0x00,0x00,0x1F,0x00,0x00,0x00],
}


def render_text_2bpp(text, fg=0, bg=3, width_px=72):
    rows = []
    for y in range(8):
        line = []
        for ch in text:
            g = FONT_5X7.get(ch, FONT_5X7[" "])
            bits = g[y] if y < 7 else 0
            for x in range(5):
                line.append(str(fg if (bits & (0x10 >> x)) else bg))
            line.append(str(bg))
            line.append(str(bg))
            line.append(str(bg))
        s = "".join(line)[:width_px].ljust(width_px, str(bg))
        rows.append(s)
    return pack_sprite_2bpp(rows)


# =============================================================================
# GAME 2: SVFALCN.SV ("EAGLE PLAN SV" — Hardware Y-Scroll Vertical Shooter)
# =============================================================================
def build_svfalcn():
    a = Asm6502(0xC000)
    ZP_VB   = 0x09
    ZP_FR   = 0x0A
    ZP_PX   = 0x10 # player byte-col (3..33)
    ZP_PY   = 0x11 # player screen row (24..140)
    ZP_OPX  = 0x12
    ZP_OPY  = 0x13
    ZP_BX   = 0x14 # bullet byte-col
    ZP_BY   = 0x15 # bullet screen row (0xFF = inactive)
    ZP_OBX  = 0x16
    ZP_OBY  = 0x17
    ZP_YS   = 0x18 # hardware Y scroll ($2003, decrements mod 170!)
    ZP_E0X  = 0x19 # 3 enemies (byte-col, screen row, dx)
    ZP_E0Y  = 0x1A
    ZP_E1X  = 0x1B
    ZP_E1Y  = 0x1C
    ZP_E2X  = 0x1D
    ZP_E2Y  = 0x1E
    ZP_TMP  = 0x1F
    ZP_MUS  = 0x20

    a.label("reset")
    a.sei(); a.cld(); a.ldx_imm(0xFF); a.txs()
    a.lda_imm(0); a.tax()
    a.label("czp"); a.sta_zpx(0x00); a.inx(); a.bne("czp")

    a.lda_imm(160); a.sta_abs(0x2000); a.sta_abs(0x2001)
    a.lda_imm(0);   a.sta_abs(0x2002); a.sta_abs(0x2003)
    a.lda_imm(0x09); a.sta_abs(0x2026)

    # Clear VRAM to darkest space (0xFF)
    a.lda_imm(0xFF); a.jsr("clear_vram")

    # Draw scrolling canyon walls (cols 0..1 & 38..39) + star dots across all 170 VRAM rows!
    a.lda_imm(0); a.sta_zp(0x04); a.lda_imm(0); a.sta_zp(0x05)
    a.lda_imm(2); a.sta_zp(0x06); a.lda_imm(170); a.sta_zp(0x07)
    a.lda_imm(0x96); a.sta_zp(0x08)
    a.jsr("fill_rect")
    a.lda_imm(38); a.sta_zp(0x04); a.lda_imm(0); a.sta_zp(0x05)
    a.lda_imm(2); a.sta_zp(0x06); a.lda_imm(170); a.sta_zp(0x07)
    a.lda_imm(0x69); a.sta_zp(0x08)
    a.jsr("fill_rect")

    # Sprinkle crisp starlight pixels across rows 0..169
    for sy, sx in ((10,6),(26,28),(42,14),(58,33),(74,9),(90,22),(106,31),(122,12),(138,25),(154,18)):
        a.lda_imm(sx); a.sta_zp(0x04); a.lda_imm(sy); a.sta_zp(0x05)
        a.lda_imm(1);  a.sta_zp(0x06); a.lda_imm(2);  a.sta_zp(0x07)
        a.lda_imm(0xF3); a.sta_zp(0x08)
        a.jsr("fill_rect")

    # Init player, bullet, and 3 enemy fighters
    a.lda_imm(18); a.sta_zp(ZP_PX); a.sta_zp(ZP_OPX)
    a.lda_imm(126); a.sta_zp(ZP_PY); a.sta_zp(ZP_OPY)
    a.lda_imm(0xFF); a.sta_zp(ZP_BY); a.sta_zp(ZP_OBY)
    a.lda_imm(8);  a.sta_zp(ZP_E0X); a.lda_imm(20); a.sta_zp(ZP_E0Y)
    a.lda_imm(18); a.sta_zp(ZP_E1X); a.lda_imm(48); a.sta_zp(ZP_E1Y)
    a.lda_imm(28); a.sta_zp(ZP_E2X); a.lda_imm(28); a.sta_zp(ZP_E2Y)
    a.cli()

    # ---- Main 60 Hz Loop ----
    a.label("loop")
    a.jsr("wait_vb")

    # Erase previous sprites in VRAM space (sy = (screen_y + ys) mod 170)
    a.lda_zp(ZP_PX); a.ldx_zp(ZP_PY); a.jsr("erase_12x12")
    a.lda_zp(ZP_E0X); a.ldx_zp(ZP_E0Y); a.jsr("erase_12x12")
    a.lda_zp(ZP_E1X); a.ldx_zp(ZP_E1Y); a.jsr("erase_12x12")
    a.lda_zp(ZP_E2X); a.ldx_zp(ZP_E2Y); a.jsr("erase_12x12")
    a.lda_zp(ZP_BY); a.cmp_imm(0xFF); a.beq("no_eb")
    a.lda_zp(ZP_BX); a.ldx_zp(ZP_BY); a.jsr("erase_bullet")
    a.label("no_eb")

    # Hardware Y-scroll upward smoothly (ys = (ys - 1) mod 170 -> downward star motion!)
    a.lda_zp(ZP_YS)
    a.bne("ys_dec")
    a.lda_imm(170)
    a.label("ys_dec")
    a.sec(); a.sbc_imm(1)
    a.sta_zp(ZP_YS)
    a.sta_abs(0x2003)

    # Read Controller $2020 (b0=R, b1=L, b2=D, b3=U, b4=B, b5=A)
    a.lda_abs(0x2020); a.eor_imm(0xFF); a.sta_zp(ZP_TMP)

    a.lda_zp(ZP_TMP); a.and_imm(0x02); a.beq("fl_nl")
    a.lda_zp(ZP_PX); a.cmp_imm(4); a.bcc("fl_nl"); a.dec_zp(ZP_PX)
    a.label("fl_nl")
    a.lda_zp(ZP_TMP); a.and_imm(0x01); a.beq("fl_nr")
    a.lda_zp(ZP_PX); a.cmp_imm(33); a.bcs("fl_nr"); a.inc_zp(ZP_PX)
    a.label("fl_nr")
    a.lda_zp(ZP_TMP); a.and_imm(0x08); a.beq("fl_nu")
    a.lda_zp(ZP_PY); a.cmp_imm(40); a.bcc("fl_nu"); a.dec_zp(ZP_PY); a.dec_zp(ZP_PY)
    a.label("fl_nu")
    a.lda_zp(ZP_TMP); a.and_imm(0x04); a.beq("fl_nd")
    a.lda_zp(ZP_PY); a.cmp_imm(140); a.bcs("fl_nd"); a.inc_zp(ZP_PY); a.inc_zp(ZP_PY)
    a.label("fl_nd")

    # Fire twin plasma shot (A or B)
    a.lda_zp(ZP_TMP); a.and_imm(0x30); a.beq("fl_nf")
    a.lda_zp(ZP_BY); a.cmp_imm(0xFF); a.bne("fl_nf")
    a.lda_zp(ZP_PX); a.clc(); a.adc_imm(1); a.sta_zp(ZP_BX)
    a.lda_zp(ZP_PY); a.sec(); a.sbc_imm(8); a.sta_zp(ZP_BY)
    # Laser SFX on Ch1
    a.lda_imm(0x45); a.sta_abs(0x2014)
    a.lda_imm(0x00); a.sta_abs(0x2015)
    a.lda_imm(0x5E); a.sta_abs(0x2016)
    a.lda_imm(6);    a.sta_abs(0x2017)
    a.label("fl_nf")

    # Move bullet up 4 px/frame
    a.lda_zp(ZP_BY); a.cmp_imm(0xFF); a.beq("fl_en")
    a.sec(); a.sbc_imm(4)
    a.cmp_imm(8); a.bcs("fl_bok")
    a.lda_imm(0xFF)
    a.label("fl_bok")
    a.sta_zp(ZP_BY)

    # Move 3 enemy fighters downward + check bullet hits
    a.label("fl_en")
    for ex, ey, spd in ((ZP_E0X, ZP_E0Y, 1), (ZP_E1X, ZP_E1Y, 2), (ZP_E2X, ZP_E2Y, 1)):
        lbl = f"en_{ex:02x}"
        a.lda_zp(ey); a.clc(); a.adc_imm(spd)
        a.cmp_imm(144); a.bcc(f"{lbl}_ok"); a.lda_imm(8)
        a.label(f"{lbl}_ok")
        a.sta_zp(ey)
        # Bullet collision
        a.lda_zp(ZP_BY); a.cmp_imm(0xFF); a.beq(f"{lbl}_dn")
        a.sec(); a.sbc_zp(ey); a.clc(); a.adc_imm(10); a.cmp_imm(20); a.bcs(f"{lbl}_dn")
        a.lda_zp(ZP_BX); a.sec(); a.sbc_zp(ex); a.clc(); a.adc_imm(2); a.cmp_imm(5); a.bcs(f"{lbl}_dn")
        # Hit! Respawn enemy at top + explosion noise
        a.lda_imm(8); a.sta_zp(ey)
        a.lda_imm(0xFF); a.sta_zp(ZP_BY)
        a.lda_imm(0x7E); a.sta_abs(0x2028)
        a.lda_imm(10);   a.sta_abs(0x2029)
        a.lda_imm(0x03); a.sta_abs(0x202A)
        a.label(f"{lbl}_dn")

    # Draw all active sprites in scrolled VRAM space
    a.lda_lo("spr_eagle"); a.sta_zp(0x02); a.lda_hi("spr_eagle"); a.sta_zp(0x03)
    a.lda_zp(ZP_PX); a.ldx_zp(ZP_PY); a.jsr("draw_12x12")

    for ex, ey in ((ZP_E0X, ZP_E0Y), (ZP_E1X, ZP_E1Y), (ZP_E2X, ZP_E2Y)):
        a.lda_lo("spr_enemy"); a.sta_zp(0x02); a.lda_hi("spr_enemy"); a.sta_zp(0x03)
        a.lda_zp(ex); a.ldx_zp(ey); a.jsr("draw_12x12")

    a.lda_zp(ZP_BY); a.cmp_imm(0xFF); a.beq("fl_aud")
    a.lda_lo("spr_shot"); a.sta_zp(0x02); a.lda_hi("spr_shot"); a.sta_zp(0x03)
    a.lda_zp(ZP_BX); a.ldx_zp(ZP_BY); a.jsr("draw_bullet")

    # Driving shooter bassline on Ch0
    a.label("fl_aud")
    a.lda_zp(ZP_FR); a.and_imm(7); a.bne("fl_end")
    a.inc_zp(ZP_MUS); a.lda_zp(ZP_MUS); a.and_imm(7); a.tax()
    a.lda_abx("fbass_lo"); a.sta_abs(0x2010)
    a.lda_abx("fbass_hi"); a.sta_abs(0x2011)
    a.lda_imm(0x68);       a.sta_abs(0x2012)
    a.lda_imm(6);          a.sta_abs(0x2013)
    a.label("fl_end")
    a.jmp("loop")

    # Helpers: screen_y (X) -> VRAM y ((X + ys) mod 170) in $05
    a.label("vram_y_from_x")
    a.txa(); a.clc(); a.adc_zp(ZP_YS)
    a.cmp_imm(170); a.bcc("vy_ok")
    a.sec(); a.sbc_imm(170)
    a.label("vy_ok")
    a.sta_zp(0x05)
    a.rts()

    # Erase 12x12 (A=col, X=screen_y) with space fill 0xFF
    a.label("erase_12x12")
    a.sta_zp(0x04)
    a.jsr("vram_y_from_x")
    a.lda_imm(3); a.sta_zp(0x06); a.lda_imm(12); a.sta_zp(0x07)
    a.lda_imm(0xFF); a.sta_zp(0x08)
    a.jmp("fill_rect_wrap")

    a.label("draw_12x12")
    a.sta_zp(0x04)
    a.jsr("vram_y_from_x")
    a.lda_imm(3); a.sta_zp(0x06); a.lda_imm(12); a.sta_zp(0x07)
    a.jmp("blit_spr_wrap")

    a.label("erase_bullet")
    a.sta_zp(0x04)
    a.jsr("vram_y_from_x")
    a.lda_imm(1); a.sta_zp(0x06); a.lda_imm(6); a.sta_zp(0x07)
    a.lda_imm(0xFF); a.sta_zp(0x08)
    a.jmp("fill_rect_wrap")

    a.label("draw_bullet")
    a.sta_zp(0x04)
    a.jsr("vram_y_from_x")
    a.lda_imm(1); a.sta_zp(0x06); a.lda_imm(6); a.sta_zp(0x07)
    a.jmp("blit_spr_wrap")

    # Wrapping fill_rect (wraps $05 mod 170 so sprites cross scroll seam cleanly!)
    a.label("fill_rect_wrap")
    a.lda_zp(0x07); a.beq("frw_dn")
    a.label("frw_rlp")
    a.lda_zp(0x05); a.jsr("set_row_ptr")
    a.ldy_zp(0x04); a.ldx_zp(0x06); a.lda_zp(0x08)
    a.label("frw_clp")
    a.sta_iy(0x00); a.iny(); a.dex(); a.bne("frw_clp")
    a.inc_zp(0x05); a.lda_zp(0x05); a.cmp_imm(170); a.bcc("frw_nw"); a.lda_imm(0); a.sta_zp(0x05)
    a.label("frw_nw")
    a.dec_zp(0x07); a.bne("frw_rlp")
    a.label("frw_dn"); a.rts()

    a.label("blit_spr_wrap")
    a.lda_zp(0x07); a.beq("bsw_dn")
    a.label("bsw_rlp")
    a.lda_zp(0x05); a.jsr("set_row_ptr")
    a.clc(); a.lda_zp(0x00); a.adc_zp(0x04); a.sta_zp(0x00)
    a.lda_zp(0x01); a.adc_imm(0); a.sta_zp(0x01)
    a.ldy_imm(0); a.ldx_zp(0x06)
    a.label("bsw_clp")
    a.lda_iy(0x02); a.sta_iy(0x00); a.iny(); a.dex(); a.bne("bsw_clp")
    a.clc(); a.lda_zp(0x02); a.adc_zp(0x06); a.sta_zp(0x02)
    a.lda_zp(0x03); a.adc_imm(0); a.sta_zp(0x03)
    a.inc_zp(0x05); a.lda_zp(0x05); a.cmp_imm(170); a.bcc("bsw_nw"); a.lda_imm(0); a.sta_zp(0x05)
    a.label("bsw_nw")
    a.dec_zp(0x07); a.bne("bsw_rlp")
    a.label("bsw_dn"); a.rts()

    a.label("nmi")
    a.pha(); a.lda_abs(0x2025); a.lda_imm(1); a.sta_zp(ZP_VB); a.inc_zp(ZP_FR); a.pla(); a.rti()
    a.label("irq")
    a.pha(); a.lda_abs(0x2024); a.pla(); a.rti()

    emit_common_lcd_helpers(a)

    fbass = [500, 500, 420, 500, 375, 375, 334, 420]
    a.label("fbass_lo"); a.db(*[x & 0xFF for x in fbass])
    a.label("fbass_hi"); a.db(*[(x >> 8) & 7 for x in fbass])

    # 12x12 Shaded Eagle Fighter (bright 0/1 on dark space 3)
    a.label("spr_eagle")
    a.db(pack_sprite_2bpp([
        "333330033333",
        "333300003333",
        "333301103333",
        "333001100333",
        "330010010033",
        "300110011003",
        "001100001100",
        "011201102110",
        "022301103220",
        "333302203333",
        "333003300333",
        "333113311333",
    ]))
    # 12x12 Shaded Enemy Saucer
    a.label("spr_enemy")
    a.db(pack_sprite_2bpp([
        "333311113333",
        "331100001133",
        "310012210013",
        "101201102101",
        "100000000001",
        "211111111112",
        "322102201223",
        "333223322333",
        "332133331233",
        "331333333133",
        "333333333333",
        "333333333333",
    ]))
    # 4x6 Twin Laser Bolt
    a.label("spr_shot")
    a.db(pack_sprite_2bpp([
        "0330",
        "0330",
        "1331",
        "1331",
        "2332",
        "3333",
    ]))
    return a.build(size=16384)


# =============================================================================
# GAME 3: SVDUEL.SV ("LINK DUEL 2P" — 2P Supervision Link Cable + Solo AI)
# =============================================================================
def build_svduel():
    a = Asm6502(0xC000)
    ZP_VB   = 0x09
    ZP_FR   = 0x0A
    ZP_P1X  = 0x10 # P1 col (2..34)
    ZP_P2X  = 0x11 # P2 col (2..34)
    ZP_OP1X = 0x12
    ZP_OP2X = 0x13
    ZP_B1X  = 0x14
    ZP_B1Y  = 0x15 # 0xFF = inactive
    ZP_OB1X = 0x16
    ZP_OB1Y = 0x17
    ZP_B2X  = 0x18
    ZP_B2Y  = 0x19 # 0xFF = inactive
    ZP_OB2X = 0x1A
    ZP_OB2Y = 0x1B
    ZP_S1   = 0x1C
    ZP_S2   = 0x1D
    ZP_P2H  = 0x1E # becomes 1 once Link Port $2021 has any button pressed
    ZP_T1   = 0x1F
    ZP_T2   = 0x20

    a.label("reset")
    a.sei(); a.cld(); a.ldx_imm(0xFF); a.txs()
    a.lda_imm(0); a.tax()
    a.label("czp"); a.sta_zpx(0x00); a.inx(); a.bne("czp")

    a.lda_imm(160); a.sta_abs(0x2000); a.sta_abs(0x2001)
    a.lda_imm(0);   a.sta_abs(0x2002); a.sta_abs(0x2003)
    a.lda_imm(0x09); a.sta_abs(0x2026)

    # Clear LCD to darkest space (0xFF)
    a.lda_imm(0xFF); a.jsr("clear_vram")

    # Top HUD bar (lightest shade 0x00, rows 0..13) + separator (row 14..15)
    a.lda_imm(0); a.sta_zp(0x04); a.lda_imm(0); a.sta_zp(0x05)
    a.lda_imm(40); a.sta_zp(0x06); a.lda_imm(14); a.sta_zp(0x07)
    a.lda_imm(0x00); a.sta_zp(0x08); a.jsr("fill_rect")
    a.lda_imm(0); a.sta_zp(0x04); a.lda_imm(14); a.sta_zp(0x05)
    a.lda_imm(40); a.sta_zp(0x06); a.lda_imm(2); a.sta_zp(0x07)
    a.lda_imm(0x55); a.sta_zp(0x08); a.jsr("fill_rect")

    # Center badge "LINK-2P" at col 13, row 3 (14 bytes x 8 rows)
    a.lda_lo("duel_banner"); a.sta_zp(0x02)
    a.lda_hi("duel_banner"); a.sta_zp(0x03)
    a.lda_imm(13); a.sta_zp(0x04); a.lda_imm(3); a.sta_zp(0x05)
    a.lda_imm(14); a.sta_zp(0x06); a.lda_imm(8); a.sta_zp(0x07)
    a.jsr("blit_spr")

    # 3 Midline shaded asteroid bunkers (row 82, cols 5, 17, 29, 6 bytes wide x 6 rows)
    for bc in (5, 17, 29):
        a.lda_lo("spr_bunker"); a.sta_zp(0x02)
        a.lda_hi("spr_bunker"); a.sta_zp(0x03)
        a.lda_imm(bc); a.sta_zp(0x04); a.lda_imm(82); a.sta_zp(0x05)
        a.lda_imm(6);  a.sta_zp(0x06); a.lda_imm(6);  a.sta_zp(0x07)
        a.jsr("blit_spr")

    # Star dots
    for sy, sx in ((38,4),(56,34),(68,14),(104,8),(118,30),(108,22)):
        a.lda_imm(sx); a.sta_zp(0x04); a.lda_imm(sy); a.sta_zp(0x05)
        a.lda_imm(1);  a.sta_zp(0x06); a.lda_imm(2);  a.sta_zp(0x07)
        a.lda_imm(0xF3); a.sta_zp(0x08); a.jsr("fill_rect")

    # Bottom trim
    a.lda_imm(0); a.sta_zp(0x04); a.lda_imm(158); a.sta_zp(0x05)
    a.lda_imm(40); a.sta_zp(0x06); a.lda_imm(2); a.sta_zp(0x07)
    a.lda_imm(0x55); a.sta_zp(0x08); a.jsr("fill_rect")

    a.lda_imm(18); a.sta_zp(ZP_P1X); a.sta_zp(ZP_OP1X)
    a.lda_imm(18); a.sta_zp(ZP_P2X); a.sta_zp(ZP_OP2X)
    a.lda_imm(0xFF); a.sta_zp(ZP_B1Y); a.sta_zp(ZP_OB1Y); a.sta_zp(ZP_B2Y); a.sta_zp(ZP_OB2Y)

    a.jsr("draw_p1"); a.jsr("draw_p2")
    a.cli()

    # ---- Main 60 Hz Loop ----
    a.label("loop")
    a.jsr("wait_vb")

    # Save old positions
    a.lda_zp(ZP_P1X); a.sta_zp(ZP_OP1X)
    a.lda_zp(ZP_P2X); a.sta_zp(ZP_OP2X)
    a.lda_zp(ZP_B1X); a.sta_zp(ZP_OB1X); a.lda_zp(ZP_B1Y); a.sta_zp(ZP_OB1Y)
    a.lda_zp(ZP_B2X); a.sta_zp(ZP_OB2X); a.lda_zp(ZP_B2Y); a.sta_zp(ZP_OB2Y)

    # Read P1 ($2020) and P2 Link Port ($2021)
    a.lda_abs(0x2020); a.eor_imm(0xFF); a.sta_zp(ZP_T1)
    a.lda_abs(0x2021); a.eor_imm(0xFF); a.sta_zp(ZP_T2)
    a.beq("no_p2h")
    a.lda_imm(1); a.sta_zp(ZP_P2H)
    a.label("no_p2h")

    # P1 Move & Fire
    a.lda_zp(ZP_T1); a.and_imm(0x02); a.beq("p1_nl")
    a.lda_zp(ZP_P1X); a.cmp_imm(2); a.bcc("p1_nl"); a.dec_zp(ZP_P1X)
    a.label("p1_nl")
    a.lda_zp(ZP_T1); a.and_imm(0x01); a.beq("p1_nr")
    a.lda_zp(ZP_P1X); a.cmp_imm(34); a.bcs("p1_nr"); a.inc_zp(ZP_P1X)
    a.label("p1_nr")
    a.lda_zp(ZP_T1); a.and_imm(0x30); a.beq("p1_nf")
    a.lda_zp(ZP_B1Y); a.cmp_imm(0xFF); a.bne("p1_nf")
    a.lda_zp(ZP_P1X); a.clc(); a.adc_imm(1); a.sta_zp(ZP_B1X)
    a.lda_imm(132); a.sta_zp(ZP_B1Y)
    a.lda_imm(0x50); a.sta_abs(0x2010); a.lda_imm(0); a.sta_abs(0x2011)
    a.lda_imm(0x6D); a.sta_abs(0x2012); a.lda_imm(6); a.sta_abs(0x2013)
    a.label("p1_nf")

    # P2 Human or Solo AI
    a.lda_zp(ZP_P2H); a.beq("p2_ai")
    a.lda_zp(ZP_T2); a.and_imm(0x02); a.beq("p2_nl")
    a.lda_zp(ZP_P2X); a.cmp_imm(2); a.bcc("p2_nl"); a.dec_zp(ZP_P2X)
    a.label("p2_nl")
    a.lda_zp(ZP_T2); a.and_imm(0x01); a.beq("p2_nr")
    a.lda_zp(ZP_P2X); a.cmp_imm(34); a.bcs("p2_nr"); a.inc_zp(ZP_P2X)
    a.label("p2_nr")
    a.lda_zp(ZP_T2); a.and_imm(0x30); a.beq("p2_dn")
    a.lda_zp(ZP_B2Y); a.cmp_imm(0xFF); a.bne("p2_dn")
    a.lda_zp(ZP_P2X); a.clc(); a.adc_imm(1); a.sta_zp(ZP_B2X)
    a.lda_imm(34); a.sta_zp(ZP_B2Y)
    a.lda_imm(0x88); a.sta_abs(0x2014); a.lda_imm(0); a.sta_abs(0x2015)
    a.lda_imm(0x5D); a.sta_abs(0x2016); a.lda_imm(6); a.sta_abs(0x2017)
    a.jmp("p2_dn")

    a.label("p2_ai")
    a.lda_zp(ZP_FR); a.and_imm(1); a.bne("p2_aif")
    a.lda_zp(ZP_P2X); a.cmp_zp(ZP_P1X); a.beq("p2_aif")
    a.bcc("p2_air"); a.dec_zp(ZP_P2X); a.jmp("p2_aif")
    a.label("p2_air"); a.inc_zp(ZP_P2X)
    a.label("p2_aif")
    a.lda_zp(ZP_FR); a.and_imm(31); a.bne("p2_dn")
    a.lda_zp(ZP_B2Y); a.cmp_imm(0xFF); a.bne("p2_dn")
    a.lda_zp(ZP_P2X); a.clc(); a.adc_imm(1); a.sta_zp(ZP_B2X)
    a.lda_imm(34); a.sta_zp(ZP_B2Y)
    a.lda_imm(0x88); a.sta_abs(0x2014); a.lda_imm(0); a.sta_abs(0x2015)
    a.lda_imm(0x5D); a.sta_abs(0x2016); a.lda_imm(6); a.sta_abs(0x2017)
    a.label("p2_dn")

    # Move B1 up & check hit on P2 (Y=20..32)
    a.lda_zp(ZP_B1Y); a.cmp_imm(0xFF); a.beq("mv_b2")
    a.sec(); a.sbc_imm(4)
    a.cmp_imm(18); a.bcs("b1_hit")
    a.lda_imm(0xFF); a.sta_zp(ZP_B1Y); a.jmp("mv_b2")
    a.label("b1_hit")
    a.sta_zp(ZP_B1Y)
    a.cmp_imm(34); a.bcs("mv_b2")
    a.lda_zp(ZP_B1X); a.sec(); a.sbc_zp(ZP_P2X); a.cmp_imm(4); a.bcs("mv_b2")
    a.lda_imm(0xFF); a.sta_zp(ZP_B1Y)
    a.inc_zp(ZP_S1); a.jsr("draw_duel_scores"); a.jsr("duel_boom")

    # Move B2 down & check hit on P1 (Y=140..152)
    a.label("mv_b2")
    a.lda_zp(ZP_B2Y); a.cmp_imm(0xFF); a.beq("redraw")
    a.clc(); a.adc_imm(4)
    a.cmp_imm(150); a.bcc("b2_hit")
    a.lda_imm(0xFF); a.sta_zp(ZP_B2Y); a.jmp("redraw")
    a.label("b2_hit")
    a.sta_zp(ZP_B2Y)
    a.cmp_imm(136); a.bcc("redraw")
    a.lda_zp(ZP_B2X); a.sec(); a.sbc_zp(ZP_P1X); a.cmp_imm(4); a.bcs("redraw")
    a.lda_imm(0xFF); a.sta_zp(ZP_B2Y)
    a.inc_zp(ZP_S2); a.jsr("draw_duel_scores"); a.jsr("duel_boom")

    # Redraw changed objects cleanly
    a.label("redraw")
    a.lda_zp(ZP_P1X); a.cmp_zp(ZP_OP1X); a.beq("rd_p2")
    a.lda_zp(ZP_OP1X); a.sta_zp(0x04); a.lda_imm(140); a.sta_zp(0x05)
    a.lda_imm(4); a.sta_zp(0x06); a.lda_imm(12); a.sta_zp(0x07)
    a.lda_imm(0xFF); a.sta_zp(0x08); a.jsr("fill_rect")
    a.jsr("draw_p1")
    a.label("rd_p2")
    a.lda_zp(ZP_P2X); a.cmp_zp(ZP_OP2X); a.beq("rd_b1")
    a.lda_zp(ZP_OP2X); a.sta_zp(0x04); a.lda_imm(20); a.sta_zp(0x05)
    a.lda_imm(4); a.sta_zp(0x06); a.lda_imm(12); a.sta_zp(0x07)
    a.lda_imm(0xFF); a.sta_zp(0x08); a.jsr("fill_rect")
    a.jsr("draw_p2")
    a.label("rd_b1")
    a.lda_zp(ZP_OB1Y); a.cmp_imm(0xFF); a.beq("rd_b1n")
    a.lda_zp(ZP_OB1X); a.sta_zp(0x04); a.lda_zp(ZP_OB1Y); a.sta_zp(0x05)
    a.lda_imm(1); a.sta_zp(0x06); a.lda_imm(6); a.sta_zp(0x07)
    a.lda_imm(0xFF); a.sta_zp(0x08); a.jsr("fill_rect")
    a.label("rd_b1n")
    a.lda_zp(ZP_B1Y); a.cmp_imm(0xFF); a.beq("rd_b2")
    a.lda_zp(ZP_B1X); a.sta_zp(0x04); a.lda_zp(ZP_B1Y); a.sta_zp(0x05)
    a.lda_imm(1); a.sta_zp(0x06); a.lda_imm(6); a.sta_zp(0x07)
    a.lda_imm(0x00); a.sta_zp(0x08); a.jsr("fill_rect")
    a.label("rd_b2")
    a.lda_zp(ZP_OB2Y); a.cmp_imm(0xFF); a.beq("rd_b2n")
    a.lda_zp(ZP_OB2X); a.sta_zp(0x04); a.lda_zp(ZP_OB2Y); a.sta_zp(0x05)
    a.lda_imm(1); a.sta_zp(0x06); a.lda_imm(6); a.sta_zp(0x07)
    a.lda_imm(0xFF); a.sta_zp(0x08); a.jsr("fill_rect")
    a.label("rd_b2n")
    a.lda_zp(ZP_B2Y); a.cmp_imm(0xFF); a.beq("rd_dn")
    a.lda_zp(ZP_B2X); a.sta_zp(0x04); a.lda_zp(ZP_B2Y); a.sta_zp(0x05)
    a.lda_imm(1); a.sta_zp(0x06); a.lda_imm(6); a.sta_zp(0x07)
    a.lda_imm(0x55); a.sta_zp(0x08); a.jsr("fill_rect")
    a.label("rd_dn")
    a.jmp("loop")

    a.label("draw_p1")
    a.lda_lo("spr_p1"); a.sta_zp(0x02); a.lda_hi("spr_p1"); a.sta_zp(0x03)
    a.lda_zp(ZP_P1X); a.sta_zp(0x04); a.lda_imm(140); a.sta_zp(0x05)
    a.lda_imm(4); a.sta_zp(0x06); a.lda_imm(12); a.sta_zp(0x07)
    a.jmp("blit_spr")

    a.label("draw_p2")
    a.lda_lo("spr_p2"); a.sta_zp(0x02); a.lda_hi("spr_p2"); a.sta_zp(0x03)
    a.lda_zp(ZP_P2X); a.sta_zp(0x04); a.lda_imm(20); a.sta_zp(0x05)
    a.lda_imm(4); a.sta_zp(0x06); a.lda_imm(12); a.sta_zp(0x07)
    a.jmp("blit_spr")

    a.label("draw_duel_scores")
    a.lda_zp(ZP_S1); a.beq("s2chk")
    a.cmp_imm(10); a.bcc("s1ok"); a.lda_imm(9)
    a.label("s1ok")
    a.sta_zp(0x06); a.lda_imm(1); a.sta_zp(0x04); a.lda_imm(4); a.sta_zp(0x05)
    a.lda_imm(6); a.sta_zp(0x07); a.lda_imm(0xEB); a.sta_zp(0x08); a.jsr("fill_rect")
    a.label("s2chk")
    a.lda_zp(ZP_S2); a.beq("s2dn")
    a.cmp_imm(10); a.bcc("s2ok"); a.lda_imm(9)
    a.label("s2ok")
    a.sta_zp(0x06); a.lda_imm(30); a.sta_zp(0x04); a.lda_imm(4); a.sta_zp(0x05)
    a.lda_imm(6); a.sta_zp(0x07); a.lda_imm(0xEB); a.sta_zp(0x08); a.jsr("fill_rect")
    a.label("s2dn"); a.rts()

    a.label("duel_boom")
    a.lda_imm(0x6E); a.sta_abs(0x2028)
    a.lda_imm(12);   a.sta_abs(0x2029)
    a.lda_imm(0x03); a.sta_abs(0x202A)
    a.rts()

    a.label("nmi")
    a.pha(); a.lda_abs(0x2025); a.lda_imm(1); a.sta_zp(ZP_VB); a.inc_zp(ZP_FR); a.pla(); a.rti()
    a.label("irq")
    a.pha(); a.lda_abs(0x2024); a.pla(); a.rti()

    emit_common_lcd_helpers(a)

    # 16x12 P1 Starfighter (brightest 0/1 on dark space 3)
    a.label("spr_p1")
    a.db(pack_sprite_2bpp([
        "3333333003333333",
        "3333330000333333",
        "3333300110033333",
        "3333001001003333",
        "3330011001100333",
        "3300110000110033",
        "3001100110011003",
        "0011001111001100",
        "0022001001002200",
        "0223300220033220",
        "3333300330033333",
        "3333113333113333",
    ]))
    # 16x12 P2 Starfighter (inverted, distinct medium-light 1/0 pattern)
    a.label("spr_p2")
    a.db(pack_sprite_2bpp([
        "3333113333113333",
        "3333311331133333",
        "1223311221133221",
        "1122110110112211",
        "1100110000110011",
        "3110011001100113",
        "3311001111001133",
        "3331100110011333",
        "3333110110113333",
        "3333311001133333",
        "3333331111333333",
        "3333333113333333",
    ]))
    # 24x6 Shaded Asteroid Bunker (6 bytes x 6 rows)
    a.label("spr_bunker")
    a.db(pack_sprite_2bpp([
        "321111111111111111111123",
        "210000000000000000000012",
        "101100110011001100110001",
        "100011001100110011001101",
        "211111111111111111111112",
        "322222222222222222222223",
    ]))
    # 56x8 Banner "LINK-2P" (dark 3 on light 0)
    a.label("duel_banner")
    a.db(render_text_2bpp("LINK-2P", fg=3, bg=0, width_px=56))
    return a.build(size=16384)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    for name, fn in (
        ("SVCRYST.SV", build_svcryst),
        ("SVFALCN.SV", build_svfalcn),
        ("SVDUEL.SV",  build_svduel),
    ):
        data = fn()
        p = os.path.join(OUT_DIR, name)
        with open(p, "wb") as f:
            f.write(data)
        print(f"[USV] Generated {p} ({len(data)} bytes)")


if __name__ == "__main__":
    main()
