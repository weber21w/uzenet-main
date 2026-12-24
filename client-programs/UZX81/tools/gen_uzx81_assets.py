#!/usr/bin/env python3
"""
Generate UZX81 assets:
  - zx81_font.h  : Authentic 64-glyph 5x8 Sinclair ZX81 character set bitmap (512 B)
  - zx81_rom.h   : Clean-Room Open ZX81 ROM (2048 B, mirrored across $0000-$3FFF)
  - default/ZXBASIC.P  : Sinclair ZX81 16K Interactive BASIC ([K] cursor + 3D Demo)
  - default/MAZOGS81.P : First-Person 3D Monster Maze + Live Minimap + Rex AI + Zon X-81 Audio
  - default/DUEL81.P   : ZX81 Star Duel (2P UzeNet Lockstep & Solo AI + Zon X-81 Audio)
"""
import pathlib
import struct

ROOT = pathlib.Path(__file__).resolve().parents[1]
DEF_DIR = ROOT / "default"
DEF_DIR.mkdir(parents=True, exist_ok=True)

# =========================================================================
# Authentic Sinclair ZX81 Character Encoding (0x00..0x3F normal, +0x80 inv)
# =========================================================================
ZX_CHAR_MAP = {
    ' ': 0x00, '"': 0x0B, '#': 0x0C, '$': 0x0D, ':': 0x0E, '?': 0x0F,
    '(': 0x10, ')': 0x11, '>': 0x12, '<': 0x13, '=': 0x14, '+': 0x15,
    '-': 0x16, '*': 0x17, '/': 0x18, ';': 0x19, ',': 0x1A, '.': 0x1B,
}
for _i in range(10):
    ZX_CHAR_MAP[chr(ord('0') + _i)] = 0x1C + _i
for _i in range(26):
    ZX_CHAR_MAP[chr(ord('A') + _i)] = 0x26 + _i
    ZX_CHAR_MAP[chr(ord('a') + _i)] = 0x26 + _i

def zx_str(s: str, inv: bool = False) -> bytes:
    out = bytearray()
    for ch in s:
        b = ZX_CHAR_MAP.get(ch, 0x00)
        if inv:
            b |= 0x80
        out.append(b)
    return bytes(out)

# =========================================================================
# 1. Authentic 64-Glyph 5x8 Sinclair ZX81 Bitmap Font (512 B)
#    Bit 4 = leftmost pixel (x=0), Bit 0 = rightmost pixel (x=4)
# =========================================================================
GLYPHS_5X8 = {
    0x0B: [0x00, 0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00], # "
    0x0C: [0x00, 0x06, 0x09, 0x08, 0x1E, 0x08, 0x1F, 0x00], # £ (Pound)
    0x0D: [0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04, 0x00], # $
    0x0E: [0x00, 0x00, 0x04, 0x00, 0x00, 0x04, 0x00, 0x00], # :
    0x0F: [0x00, 0x0E, 0x11, 0x02, 0x04, 0x00, 0x04, 0x00], # ?
    0x10: [0x00, 0x02, 0x04, 0x04, 0x04, 0x04, 0x02, 0x00], # (
    0x11: [0x00, 0x08, 0x04, 0x04, 0x04, 0x04, 0x08, 0x00], # )
    0x12: [0x00, 0x08, 0x04, 0x02, 0x04, 0x08, 0x00, 0x00], # >
    0x13: [0x00, 0x02, 0x04, 0x08, 0x04, 0x02, 0x00, 0x00], # <
    0x14: [0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00, 0x00], # =
    0x15: [0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00, 0x00], # +
    0x16: [0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00, 0x00], # -
    0x17: [0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00, 0x00], # *
    0x18: [0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00, 0x00], # /
    0x19: [0x00, 0x00, 0x04, 0x00, 0x04, 0x04, 0x08, 0x00], # ;
    0x1A: [0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x08, 0x00], # ,
    0x1B: [0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C, 0x00], # .
    # Digits 0..9 (crisp Sinclair square-rounded aesthetic)
    0x1C: [0x00, 0x0E, 0x13, 0x15, 0x19, 0x11, 0x0E, 0x00], # 0
    0x1D: [0x00, 0x04, 0x0C, 0x04, 0x04, 0x04, 0x0E, 0x00], # 1
    0x1E: [0x00, 0x0E, 0x11, 0x02, 0x04, 0x08, 0x1F, 0x00], # 2
    0x1F: [0x00, 0x0E, 0x11, 0x06, 0x01, 0x11, 0x0E, 0x00], # 3
    0x20: [0x00, 0x02, 0x06, 0x0A, 0x1F, 0x02, 0x02, 0x00], # 4
    0x21: [0x00, 0x1F, 0x10, 0x1E, 0x01, 0x11, 0x0E, 0x00], # 5
    0x22: [0x00, 0x0E, 0x10, 0x1E, 0x11, 0x11, 0x0E, 0x00], # 6
    0x23: [0x00, 0x1F, 0x01, 0x02, 0x04, 0x04, 0x04, 0x00], # 7
    0x24: [0x00, 0x0E, 0x11, 0x0E, 0x11, 0x11, 0x0E, 0x00], # 8
    0x25: [0x00, 0x0E, 0x11, 0x0F, 0x01, 0x11, 0x0E, 0x00], # 9
    # Letters A..Z (iconic bold Sinclair uppercase!)
    0x26: [0x00, 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x00], # A
    0x27: [0x00, 0x1E, 0x11, 0x1E, 0x11, 0x11, 0x1E, 0x00], # B
    0x28: [0x00, 0x0E, 0x11, 0x10, 0x10, 0x11, 0x0E, 0x00], # C
    0x29: [0x00, 0x1E, 0x11, 0x11, 0x11, 0x11, 0x1E, 0x00], # D
    0x2A: [0x00, 0x1F, 0x10, 0x1E, 0x10, 0x10, 0x1F, 0x00], # E
    0x2B: [0x00, 0x1F, 0x10, 0x1E, 0x10, 0x10, 0x10, 0x00], # F
    0x2C: [0x00, 0x0E, 0x10, 0x10, 0x13, 0x11, 0x0E, 0x00], # G
    0x2D: [0x00, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11, 0x00], # H
    0x2E: [0x00, 0x0E, 0x04, 0x04, 0x04, 0x04, 0x0E, 0x00], # I
    0x2F: [0x00, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E, 0x00], # J
    0x30: [0x00, 0x11, 0x12, 0x1C, 0x12, 0x11, 0x11, 0x00], # K
    0x31: [0x00, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F, 0x00], # L
    0x32: [0x00, 0x11, 0x1B, 0x15, 0x11, 0x11, 0x11, 0x00], # M
    0x33: [0x00, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x00], # N
    0x34: [0x00, 0x0E, 0x11, 0x11, 0x11, 0x11, 0x0E, 0x00], # O
    0x35: [0x00, 0x1E, 0x11, 0x1E, 0x10, 0x10, 0x10, 0x00], # P
    0x36: [0x00, 0x0E, 0x11, 0x11, 0x15, 0x12, 0x0D, 0x00], # Q
    0x37: [0x00, 0x1E, 0x11, 0x1E, 0x14, 0x12, 0x11, 0x00], # R
    0x38: [0x00, 0x0E, 0x10, 0x0E, 0x01, 0x11, 0x0E, 0x00], # S
    0x39: [0x00, 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00], # T
    0x3A: [0x00, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E, 0x00], # U
    0x3B: [0x00, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04, 0x00], # V
    0x3C: [0x00, 0x11, 0x11, 0x11, 0x15, 0x1B, 0x11, 0x00], # W
    0x3D: [0x00, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11, 0x00], # X
    0x3E: [0x00, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x00], # Y
    0x3F: [0x00, 0x1F, 0x02, 0x04, 0x08, 0x10, 0x1F, 0x00], # Z
}

def emit_font_header():
    font = bytearray(512)
    for code, rows in GLYPHS_5X8.items():
        for r in range(8):
            font[code * 8 + r] = rows[r]
    lines = [
        "/* Auto-generated by tools/gen_uzx81_assets.py — Authentic 5x8 Sinclair ZX81 Font */",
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
        "static const uint8_t zx81_font_5x8[512] PROGMEM = {",
    ]
    for i in range(0, 512, 16):
        chunk = ", ".join(f"0x{b:02X}" for b in font[i:i+16])
        lines.append(f"    {chunk},")
    lines.append("};")
    (ROOT / "zx81_font.h").write_text("\n".join(lines) + "\n")
    print(f"Wrote zx81_font.h ({len(font)} B)")

# =========================================================================
# 2. Compact Two-Pass Z80 Assembler
# =========================================================================
class Z80Asm:
    def __init__(self, org: int):
        self.org = org
        self.buf = bytearray()
        self.labels: dict[str, int] = {}
        self.fixups: list[tuple[int, str, str, int]] = []  # (pos, kind, label, addend)

    @property
    def pc(self) -> int:
        return self.org + len(self.buf)

    def label(self, name: str):
        self.labels[name] = self.pc

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            else:
                self.buf.append(v & 0xFF)

    def dw(self, val):
        if isinstance(val, str):
            self.fixups.append((len(self.buf), "abs16", val, 0))
            self.buf.extend(b"\x00\x00")
        else:
            self.buf.extend(struct.pack("<H", val & 0xFFFF))

    def _imm16(self, v, add=0):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), "abs16", v, add))
            self.buf.extend(b"\x00\x00")
        else:
            self.buf.extend(struct.pack("<H", (v + add) & 0xFFFF))

    def _rel8(self, lbl: str):
        self.fixups.append((len(self.buf), "rel8", lbl, 0))
        self.buf.append(0)

    def finalize(self) -> bytes:
        for pos, kind, lbl, add in self.fixups:
            if lbl not in self.labels:
                raise ValueError(f"Undefined label: {lbl}")
            target = self.labels[lbl] + add
            if kind == "abs16":
                self.buf[pos] = target & 0xFF
                self.buf[pos + 1] = (target >> 8) & 0xFF
            elif kind == "rel8":
                cur_next = self.org + pos + 1
                diff = target - cur_next
                if diff < -128 or diff > 127:
                    raise ValueError(f"rel8 out of range ({diff}) to {lbl} from 0x{cur_next:04X}")
                self.buf[pos] = diff & 0xFF
        return bytes(self.buf)

    # Core Z80 instructions
    def nop(self): self.db(0x00)
    def di(self): self.db(0xF3)
    def ei(self): self.db(0xFB)
    def halt(self): self.db(0x76)
    def ret(self): self.db(0xC9)
    def ret_z(self): self.db(0xC8)
    def ret_nz(self): self.db(0xC0)
    def ret_c(self): self.db(0xD8)
    def ret_nc(self): self.db(0xD0)
    def ex_de_hl(self): self.db(0xEB)
    def ldir(self): self.db(0xED, 0xB0)

    def ld_a(self, n): self.db(0x3E, n)
    def ld_b(self, n): self.db(0x06, n)
    def ld_c(self, n): self.db(0x0E, n)
    def ld_d(self, n): self.db(0x16, n)
    def ld_e(self, n): self.db(0x1E, n)
    def ld_h(self, n): self.db(0x26, n)
    def ld_l(self, n): self.db(0x2E, n)

    def ld_bc(self, v, add=0): self.db(0x01); self._imm16(v, add)
    def ld_de(self, v, add=0): self.db(0x11); self._imm16(v, add)
    def ld_hl(self, v, add=0): self.db(0x21); self._imm16(v, add)
    def ld_sp(self, v, add=0): self.db(0x31); self._imm16(v, add)

    def ld_a_mem(self, v, add=0): self.db(0x3A); self._imm16(v, add)
    def ld_mem_a(self, v, add=0): self.db(0x32); self._imm16(v, add)
    def ld_hl_mem(self, v, add=0): self.db(0x2A); self._imm16(v, add)
    def ld_mem_hl(self, v, add=0): self.db(0x22); self._imm16(v, add)

    def ld_a_hl(self): self.db(0x7E)
    def ld_hl_a(self): self.db(0x77)
    def ld_hl_n(self, n): self.db(0x36, n)
    def ld_a_de(self): self.db(0x1A)
    def ld_de_a(self): self.db(0x12)
    def ld_a_bc(self): self.db(0x0A)
    def ld_bc_a(self): self.db(0x02)

    def ld_r_r(self, dst: str, src: str):
        regs = {"b": 0, "c": 1, "d": 2, "e": 3, "h": 4, "l": 5, "(hl)": 6, "a": 7}
        self.db(0x40 | (regs[dst] << 3) | regs[src])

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
    def inc_h(self): self.db(0x24)
    def dec_h(self): self.db(0x25)
    def inc_l(self): self.db(0x2C)
    def dec_l(self): self.db(0x2D)
    def inc_hl_m(self): self.db(0x34)
    def dec_hl_m(self): self.db(0x35)

    def inc_bc(self): self.db(0x03)
    def dec_bc(self): self.db(0x0B)
    def inc_de(self): self.db(0x13)
    def dec_de(self): self.db(0x1B)
    def inc_hl(self): self.db(0x23)
    def dec_hl(self): self.db(0x2B)

    def add_hl_bc(self): self.db(0x09)
    def add_hl_de(self): self.db(0x19)
    def add_hl_hl(self): self.db(0x29)

    def add_a_n(self, n): self.db(0xC6, n)
    def add_a_r(self, r: str):
        regs = {"b": 0, "c": 1, "d": 2, "e": 3, "h": 4, "l": 5, "(hl)": 6, "a": 7}
        self.db(0x80 | regs[r])
    def sub_n(self, n): self.db(0xD6, n)
    def sub_r(self, r: str):
        regs = {"b": 0, "c": 1, "d": 2, "e": 3, "h": 4, "l": 5, "(hl)": 6, "a": 7}
        self.db(0x90 | regs[r])
    def and_n(self, n): self.db(0xE6, n)
    def and_r(self, r: str):
        regs = {"b": 0, "c": 1, "d": 2, "e": 3, "h": 4, "l": 5, "(hl)": 6, "a": 7}
        self.db(0xA0 | regs[r])
    def xor_n(self, n): self.db(0xEE, n)
    def xor_a(self): self.db(0xAF)
    def xor_r(self, r: str):
        regs = {"b": 0, "c": 1, "d": 2, "e": 3, "h": 4, "l": 5, "(hl)": 6, "a": 7}
        self.db(0xA8 | regs[r])
    def or_n(self, n): self.db(0xF6, n)
    def or_a(self): self.db(0xB7)
    def or_r(self, r: str):
        regs = {"b": 0, "c": 1, "d": 2, "e": 3, "h": 4, "l": 5, "(hl)": 6, "a": 7}
        self.db(0xB0 | regs[r])
    def cp_n(self, n): self.db(0xFE, n)
    def cp_r(self, r: str):
        regs = {"b": 0, "c": 1, "d": 2, "e": 3, "h": 4, "l": 5, "(hl)": 6, "a": 7}
        self.db(0xB8 | regs[r])

    def rlca(self): self.db(0x07)
    def rrca(self): self.db(0x0F)
    def srl_a(self): self.db(0xCB, 0x3F)
    def sla_a(self): self.db(0xCB, 0x27)
    def bit_a(self, b): self.db(0xCB, 0x47 | ((b & 7) << 3))
    def neg(self): self.db(0xED, 0x44)

    def push_af(self): self.db(0xF5)
    def pop_af(self): self.db(0xF1)
    def push_bc(self): self.db(0xC5)
    def pop_bc(self): self.db(0xC1)
    def push_de(self): self.db(0xD5)
    def pop_de(self): self.db(0xD1)
    def push_hl(self): self.db(0xE5)
    def pop_hl(self): self.db(0xE1)

    def jp(self, v): self.db(0xC3); self._imm16(v)
    def jp_z(self, v): self.db(0xCA); self._imm16(v)
    def jp_nz(self, v): self.db(0xC2); self._imm16(v)
    def jp_c(self, v): self.db(0xDA); self._imm16(v)
    def jp_nc(self, v): self.db(0xD2); self._imm16(v)
    def jp_hl(self): self.db(0xE9)

    def jr(self, lbl): self.db(0x18); self._rel8(lbl)
    def jr_z(self, lbl): self.db(0x28); self._rel8(lbl)
    def jr_nz(self, lbl): self.db(0x20); self._rel8(lbl)
    def jr_c(self, lbl): self.db(0x38); self._rel8(lbl)
    def jr_nc(self, lbl): self.db(0x30); self._rel8(lbl)
    def djnz(self, lbl): self.db(0x10); self._rel8(lbl)

    def call(self, v): self.db(0xCD); self._imm16(v)
    def call_z(self, v): self.db(0xCC); self._imm16(v)
    def call_nz(self, v): self.db(0xC4); self._imm16(v)

    def in_a(self, port): self.db(0xDB, port)
    def out_a(self, port): self.db(0xD3, port)


# =========================================================================
# Standard Expanded ZX81 D_FILE Builder + Authentic .P Snapshot Wrapper
# =========================================================================
DFILE_ADDR = 0x4A00  # Expanded 24 x 33 = 793 B display file at $4A00..$4D18 (compact 3.3K .P!)

def make_p_file(code_bytes: bytes, init_rows: list[bytes] | None = None) -> bytes:
    """
    Create an authentic Sinclair ZX81 .P file (loaded at $4009 in ZX81 RAM):
      - $4009..$407C : authentic ZX81 system variables (D_FILE=$5800, VARS, E_LINE, FRAMES)
      - $407D..$4081 : BASIC line 10 REM header (00 0A len_lo len_hi EA)
      - $4082..      : Genuine Z80 machine code!
      - $5800..$5B18 : Expanded 32x24 ZX81 D_FILE (leading 0x76 + 24 x (32B + 0x76))
    """
    end_addr = DFILE_ADDR + 793
    mem = bytearray(end_addr - 0x4009)

    def wr8(addr, v): mem[addr - 0x4009] = v & 0xFF
    def wr16(addr, v):
        mem[addr - 0x4009] = v & 0xFF
        mem[addr - 0x4009 + 1] = (v >> 8) & 0xFF

    # ZX81 System Variables ($4009..$403B)
    wr8(0x4009, 0x00)           # VERSN
    wr16(0x400A, 0x0000)        # E_PPC
    wr16(0x400C, DFILE_ADDR)    # D_FILE
    wr16(0x400E, DFILE_ADDR + 1)# DF_CC
    wr16(0x4010, end_addr)      # VARS
    wr16(0x4014, end_addr + 1)  # E_LINE
    wr16(0x4016, end_addr + 1)  # CH_ADD
    wr16(0x401C, end_addr + 2)  # STKBOT
    wr16(0x401E, end_addr + 2)  # STKEND
    wr8(0x4021, 0x3D)           # MEM
    wr8(0x4022, 0x18)           # DF_SZ (24 lines)
    wr16(0x4029, 0x0000)        # S_TOP
    wr16(0x4034, 0xFFFF)        # FRAMES
    wr8(0x403B, 0x40)           # CDFLAG (SLOW mode active)

    # Line 10 REM <code_bytes> at $407D
    rem_len = len(code_bytes) + 2  # 0xEA + code + 0x76
    wr8(0x407D, 0x00)
    wr8(0x407E, 0x0A)  # Line 10
    wr16(0x407F, rem_len)
    wr8(0x4081, 0xEA)  # REM token
    assert 0x4082 + len(code_bytes) + 1 < DFILE_ADDR, f"Code too large: {len(code_bytes)}"
    mem[0x4082 - 0x4009 : 0x4082 - 0x4009 + len(code_bytes)] = code_bytes
    wr8(0x4082 + len(code_bytes), 0x76)

    # Initialize expanded D_FILE at $5800
    wr8(DFILE_ADDR, 0x76)
    for r in range(24):
        base = DFILE_ADDR + 1 + r * 33
        if init_rows and r < len(init_rows):
            row = init_rows[r][:32].ljust(32, b"\x00")
            mem[base - 0x4009 : base - 0x4009 + 32] = row
        wr8(base + 32, 0x76)

    return bytes(mem)


# =========================================================================
# Helper Z80 Subroutines shared by bundled .P programs
# =========================================================================
def emit_common_helpers(a: Z80Asm, vram_base: int = DFILE_ADDR + 1):
    # wait_vsync: polls port $F7 bit 0 (50 Hz VSync pulse)
    a.label("wait_vsync")
    a.in_a(0xF7)
    a.and_n(0x01)
    a.jr_z("wait_vsync")
    a.ret()

    # ay_wr: B = reg, C = val
    a.label("ay_wr")
    a.ld_r_r("a", "b")
    a.out_a(0xCF)
    a.ld_r_r("a", "c")
    a.out_a(0x0F)
    a.ret()

    # ay_mute: mute all 3 channels + noise
    a.label("ay_mute")
    a.ld_b(7); a.ld_c(0x3F); a.call("ay_wr")
    a.ld_b(8); a.ld_c(0); a.call("ay_wr")
    a.ld_b(9); a.ld_c(0); a.call("ay_wr")
    a.ld_b(10); a.ld_c(0); a.call("ay_wr")
    a.ret()

    # cls_dfile: fills all 24x32 cells with A, preserves 0x76 line ends
    a.label("cls_dfile")
    a.ld_r_r("d", "a")
    a.ld_hl(vram_base)
    a.ld_b(24)
    a.label("cls_row")
    a.ld_c(32)
    a.label("cls_col")
    a.ld_r_r("a", "d")
    a.ld_hl_a()
    a.inc_hl()
    a.dec_c()
    a.jr_nz("cls_col")
    a.ld_hl_n(0x76)
    a.inc_hl()
    a.djnz("cls_row")
    a.ret()

    # row_ptr: A = row (0..23) -> HL = DFILE_ADDR + 1 + A * 33
    a.label("row_ptr")
    a.push_de()
    a.ld_l(0)
    a.ld_h(0)
    a.ld_r_r("e", "a")
    a.ld_d(0)
    # HL = E * 33 = (E << 5) + E
    a.ld_r_r("l", "e")
    a.add_hl_hl() # *2
    a.add_hl_hl() # *4
    a.add_hl_hl() # *8
    a.add_hl_hl() # *16
    a.add_hl_hl() # *32
    a.add_hl_de() # *33
    a.ld_de(vram_base)
    a.add_hl_de()
    a.pop_de()
    a.ret()

    # blit_str: DE = src (0xFF terminated), B = row, C = col
    a.label("blit_str")
    a.ld_r_r("a", "b")
    a.call("row_ptr")
    a.ld_r_r("a", "c")
    a.add_a_r("l")
    a.ld_r_r("l", "a")
    a.jr_nc("bs_loop")
    a.inc_h()
    a.label("bs_loop")
    a.ld_a_de()
    a.cp_n(0xFF)
    a.ret_z()
    a.ld_hl_a()
    a.inc_de()
    a.inc_hl()
    a.jr("bs_loop")

    # print_dec2: A = value (0..99), HL = screen dest -> writes 2 ZX81 digits (C = inv mask 0 or 0x80)
    a.label("print_dec2")
    a.push_bc()
    a.ld_b(0)
    a.label("pd2_div")
    a.cp_n(10)
    a.jr_c("pd2_done")
    a.sub_n(10)
    a.inc_b()
    a.jr("pd2_div")
    a.label("pd2_done")
    a.push_af()
    a.ld_r_r("a", "b")
    a.add_a_n(0x1C)
    a.or_r("c")
    a.ld_hl_a()
    a.inc_hl()
    a.pop_af()
    a.add_a_n(0x1C)
    a.or_r("c")
    a.ld_hl_a()
    a.pop_bc()
    a.ret()


# =========================================================================
# 3. Clean-Room Open ZX81 ROM (2048 B -> mirrored across $0000-$3FFF)
# =========================================================================
def build_clean_rom() -> bytes:
    a = Z80Asm(0x0000)
    a.di()
    a.ld_sp(0x7FFE)
    # Check if a .P machine-code program is already loaded at $407D (10 REM -> $4081 == 0xEA)
    a.ld_a_mem(0x4081)
    a.cp_n(0xEA)
    a.jp_z(0x4082)

    # Otherwise initialize expanded D_FILE at $5800 and run built-in ZX81 BASIC monitor!
    a.ld_hl(DFILE_ADDR)
    a.ld_mem_hl(0x400C)
    a.ld_hl_n(0x76)
    a.xor_a()
    a.call("cls_dfile")
    a.call("ay_mute")

    # Draw iconic ZX81 clean boot screen with blinking inverse [K] cursor at bottom-left!
    a.ld_de("str_hdr"); a.ld_b(1); a.ld_c(3); a.call("blit_str")
    a.ld_de("str_sub"); a.ld_b(3); a.ld_c(3); a.call("blit_str")
    a.ld_de("str_l1");  a.ld_b(6); a.ld_c(3); a.call("blit_str")
    a.ld_de("str_l2");  a.ld_b(8); a.ld_c(3); a.call("blit_str")
    a.ld_de("str_l3");  a.ld_b(10); a.ld_c(3); a.call("blit_str")
    a.ld_de("str_l4");  a.ld_b(13); a.ld_c(3); a.call("blit_str")

    # Variables in RAM: $7E00 = tick, $7E01 = col (0..29), $7E02 = cur_row (16..22)
    a.xor_a()
    a.ld_mem_a(0x7E00)
    a.ld_mem_a(0x7E01)
    a.ld_a(22)
    a.ld_mem_a(0x7E02)

    a.label("rom_loop")
    a.call("wait_vsync")
    a.ld_a_mem(0x7E00)
    a.inc_a()
    a.ld_mem_a(0x7E00)

    # Draw blinking inverse [K] cursor (0xB0) at (row=$7E02, col=$7E01)
    a.ld_a_mem(0x7E02)
    a.call("row_ptr")
    a.ld_a_mem(0x7E01)
    a.add_a_r("l")
    a.ld_r_r("l", "a")
    a.jr_nc("rom_cur_ok")
    a.inc_h()
    a.label("rom_cur_ok")
    a.ld_a_mem(0x7E00)
    a.and_n(0x10)
    a.ld_a(0xB0) # inverse K
    a.jr_z("rom_cur_wr")
    a.xor_a()    # blink off
    a.label("rom_cur_wr")
    a.ld_hl_a()

    # Poll PS/2 ASCII queue at port $FC
    a.in_a(0xFC)
    a.or_a()
    a.jr_z("rom_loop")

    # Erase cursor before handling char
    a.push_af()
    a.ld_hl_n(0x00)
    a.pop_af()

    a.cp_n(0x0D) # ENTER
    a.jr_z("rom_enter")
    a.cp_n(0x08) # BACKSPACE
    a.jr_z("rom_bs")

    # Convert ASCII A..Z / 0..9 / space / punctuation to ZX81 char
    a.call("ascii_to_zx")
    a.ld_hl_a()
    a.ld_a_mem(0x7E01)
    a.cp_n(30)
    a.jr_nc("rom_beep")
    a.inc_a()
    a.ld_mem_a(0x7E01)
    a.label("rom_beep")
    a.ld_a(1)
    a.out_a(0xFF)
    a.jr("rom_loop")

    a.label("rom_bs")
    a.ld_a_mem(0x7E01)
    a.or_a()
    a.jr_z("rom_loop")
    a.dec_a()
    a.ld_mem_a(0x7E01)
    a.dec_hl()
    a.ld_hl_n(0x00)
    a.jr("rom_loop")

    a.label("rom_enter")
    # Print "0/0 OK" on row 23 and reset col to 0!
    a.ld_de("str_ok"); a.ld_b(23); a.ld_c(0); a.call("blit_str")
    # Clear edit row 22
    a.ld_a(22); a.call("row_ptr")
    a.ld_b(32)
    a.label("rom_clr22")
    a.ld_hl_n(0x00); a.inc_hl(); a.djnz("rom_clr22")
    a.xor_a(); a.ld_mem_a(0x7E01)
    a.ld_a(2); a.out_a(0xFF)
    a.jr("rom_loop")

    # ascii_to_zx: A=ASCII -> A=ZX81 code
    a.label("ascii_to_zx")
    a.cp_n(ord('a'))
    a.jr_c("a2z_up")
    a.cp_n(ord('z') + 1)
    a.jr_nc("a2z_up")
    a.sub_n(32)
    a.label("a2z_up")
    a.cp_n(ord('A'))
    a.jr_c("a2z_dig")
    a.cp_n(ord('Z') + 1)
    a.jr_nc("a2z_dig")
    a.sub_n(ord('A') - 0x26)
    a.ret()
    a.label("a2z_dig")
    a.cp_n(ord('0'))
    a.jr_c("a2z_sym")
    a.cp_n(ord('9') + 1)
    a.jr_nc("a2z_sym")
    a.sub_n(ord('0') - 0x1C)
    a.ret()
    a.label("a2z_sym")
    a.cp_n(ord(' ')); a.jr_nz("s1"); a.xor_a(); a.ret()
    a.label("s1"); a.cp_n(ord('"')); a.jr_nz("s2"); a.ld_a(0x0B); a.ret()
    a.label("s2"); a.cp_n(ord(':')); a.jr_nz("s3"); a.ld_a(0x0E); a.ret()
    a.label("s3"); a.cp_n(ord('?')); a.jr_nz("s4"); a.ld_a(0x0F); a.ret()
    a.label("s4"); a.cp_n(ord('=')); a.jr_nz("s5"); a.ld_a(0x14); a.ret()
    a.label("s5"); a.cp_n(ord('+')); a.jr_nz("s6"); a.ld_a(0x15); a.ret()
    a.label("s6"); a.cp_n(ord('-')); a.jr_nz("s7"); a.ld_a(0x16); a.ret()
    a.label("s7"); a.cp_n(ord('*')); a.jr_nz("s8"); a.ld_a(0x17); a.ret()
    a.label("s8"); a.cp_n(ord('/')); a.jr_nz("s9"); a.ld_a(0x18); a.ret()
    a.label("s9"); a.cp_n(ord('.')); a.jr_nz("s10"); a.ld_a(0x1B); a.ret()
    a.label("s10"); a.cp_n(ord(',')); a.jr_nz("s11"); a.ld_a(0x1A); a.ret()
    a.label("s11"); a.ld_a(0x00); a.ret()

    emit_common_helpers(a)

    a.label("str_hdr"); a.db(zx_str(" SINCLAIR ZX81  16K RAM ", inv=True), 0xFF)
    a.label("str_sub"); a.db(zx_str("CLEAN-ROOM OPEN ZX81 ROM"), 0xFF)
    a.label("str_l1");  a.db(zx_str('10 PRINT "HELLO ZX81"'), 0xFF)
    a.label("str_l2");  a.db(zx_str("20 GOTO 10"), 0xFF)
    a.label("str_l3");  a.db(zx_str("PRESS X FOR .P BROWSER"), 0xFF)
    a.label("str_l4");  a.db(zx_str("SELECT: CYCLE CRT TINT"), 0xFF)
    a.label("str_ok");  a.db(zx_str("0/0 OK"), 0xFF)

    raw = a.finalize()
    assert len(raw) <= 2048, f"ROM too large: {len(raw)}"
    rom = raw + b"\x00" * (2048 - len(raw))

    lines = [
        "/* Auto-generated by tools/gen_uzx81_assets.py — Clean-Room Open ZX81 ROM (2048 B) */",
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
        "static const uint8_t zx81_clean_rom[2048] PROGMEM = {",
    ]
    for i in range(0, 2048, 16):
        chunk = ", ".join(f"0x{b:02X}" for b in rom[i:i+16])
        lines.append(f"    {chunk},")
    lines.append("};")
    (ROOT / "zx81_rom.h").write_text("\n".join(lines) + "\n")
    print(f"Wrote zx81_rom.h ({len(raw)} B used / 2048 B)")
    return rom


# =========================================================================
# 4. Bundled .P #1: ZXBASIC.P (Iconic Sinclair ZX81 16K BASIC + 3D Demo!)
# =========================================================================
def build_zxbasic_p():
    a = Z80Asm(0x4082)
    a.di()
    a.ld_sp(0x7FFE)
    a.call("ay_mute")

    # State in $7D00: [0]=tick, [1]=mode (0=BASIC, 1=DEMO), [2]=prev_pad, [3]=col, [4]=demo_phase
    a.xor_a()
    a.ld_mem_a(0x7D00)
    a.ld_mem_a(0x7D01)
    a.ld_mem_a(0x7D02)
    a.ld_mem_a(0x7D03)
    a.ld_mem_a(0x7D04)

    a.call("draw_basic_screen")

    a.label("main_loop")
    a.call("wait_vsync")
    a.ld_a_mem(0x7D00)
    a.inc_a()
    a.ld_mem_a(0x7D00)

    # Check Joypad A/START edge -> toggle BASIC <-> 3D Block Graphics Demo!
    a.in_a(0xDF)
    a.ld_r_r("b", "a")
    a.ld_a_mem(0x7D02)
    a.xor_n(0xFF)
    a.and_r("b")
    a.ld_r_r("c", "a") # newly pressed
    a.ld_r_r("a", "b")
    a.ld_mem_a(0x7D02)

    a.ld_r_r("a", "c")
    a.and_n(0x90) # BTN_A (0x10) | BTN_START (0x80)
    a.jr_z("no_toggle")
    a.ld_a_mem(0x7D01)
    a.xor_n(0x01)
    a.ld_mem_a(0x7D01)
    a.or_a()
    a.jr_z("go_basic")
    a.call("init_demo_screen")
    a.jr("no_toggle")
    a.label("go_basic")
    a.call("ay_mute")
    a.call("draw_basic_screen")

    a.label("no_toggle")
    a.ld_a_mem(0x7D01)
    a.or_a()
    a.jp_nz("tick_demo")

    # ---- MODE 0: Interactive Sinclair ZX81 16K BASIC ----
    a.ld_a(22); a.call("row_ptr")
    a.ld_a_mem(0x7D03)
    a.add_a_r("l"); a.ld_r_r("l", "a")
    a.jr_nc("bc_ok"); a.inc_h()
    a.label("bc_ok")
    a.ld_a_mem(0x7D00)
    a.and_n(0x10)
    a.ld_a(0xB0) # Iconic inverse [K] cursor!
    a.jr_z("bc_wr")
    a.xor_a()
    a.label("bc_wr")
    a.ld_hl_a()

    a.in_a(0xFC)
    a.or_a()
    a.jp_z("main_loop")
    a.push_af(); a.ld_hl_n(0x00); a.pop_af()
    a.cp_n(0x0D); a.jr_z("b_enter")
    a.cp_n(0x08); a.jr_z("b_bs")
    a.call("b_ascii_to_zx")
    a.ld_hl_a()
    a.ld_a_mem(0x7D03)
    a.cp_n(30); a.jr_nc("b_beep")
    a.inc_a(); a.ld_mem_a(0x7D03)
    a.label("b_beep")
    a.ld_a(1); a.out_a(0xFF)
    a.jp("main_loop")

    a.label("b_bs")
    a.ld_a_mem(0x7D03); a.or_a(); a.jp_z("main_loop")
    a.dec_a(); a.ld_mem_a(0x7D03)
    a.dec_hl(); a.ld_hl_n(0x00)
    a.jp("main_loop")

    a.label("b_enter")
    # If first char on line 22 is 'R' (RUN) or 'D' (DEMO), launch demo!
    a.ld_a(22); a.call("row_ptr")
    a.ld_a_hl()
    a.cp_n(0x37) # 'R'
    a.jr_z("b_run_demo")
    a.cp_n(0x29) # 'D'
    a.jr_z("b_run_demo")
    # Clear input line & show "0/0"
    a.ld_b(32)
    a.label("b_clr22")
    a.ld_hl_n(0x00); a.inc_hl(); a.djnz("b_clr22")
    a.xor_a(); a.ld_mem_a(0x7D03)
    a.ld_de("str_rep"); a.ld_b(23); a.ld_c(0); a.call("blit_str")
    a.ld_a(2); a.out_a(0xFF)
    a.jp("main_loop")

    a.label("b_run_demo")
    a.ld_a(1); a.ld_mem_a(0x7D01)
    a.call("init_demo_screen")
    a.jp("main_loop")

    # ---- MODE 1: Animated Sinclair ZX81 Block & Grey-Stipple Showcase ----
    a.label("tick_demo")
    a.ld_a_mem(0x7D00)
    a.and_n(0x03)
    a.jp_nz("main_loop")

    a.ld_a_mem(0x7D04)
    a.inc_a()
    a.and_n(0x1F)
    a.ld_mem_a(0x7D04)

    # Play gentle Zon X-81 arpeggio
    a.ld_r_r("e", "a")
    a.and_n(0x07)
    a.ld_hl("arp_tbl")
    a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("arp_ok"); a.inc_h()
    a.label("arp_ok")
    a.ld_c(0)
    a.ld_r_r("c", "(hl)")
    a.ld_b(0); a.call("ay_wr")
    a.ld_b(1); a.ld_c(1); a.call("ay_wr")
    a.ld_b(7); a.ld_c(0x3E); a.call("ay_wr")
    a.ld_b(8); a.ld_c(10); a.call("ay_wr")

    # Render 16 animated shaded vertical bars across rows 5..19!
    a.ld_d(0) # bar index 0..15
    a.label("bar_loop")
    a.ld_a_mem(0x7D04)
    a.add_a_r("d")
    a.add_a_r("d")
    a.and_n(0x1F)
    a.ld_hl("sin_tbl")
    a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("sin_ok"); a.inc_h()
    a.label("sin_ok")
    a.ld_r_r("e", "(hl)") # bar height 1..12

    # Draw column x = d*2 (2 chars wide!) from row 6 to 19
    a.ld_b(14) # 14 rows (rows 6..19)
    a.label("bar_y")
    a.ld_a(20)
    a.sub_r("b") # row = 6..19
    a.push_de()
    a.push_bc()
    a.call("row_ptr")
    # col = d*2
    a.ld_r_r("a", "d")
    a.add_a_r("a")
    a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("bcx_ok"); a.inc_h()
    a.label("bcx_ok")
    # Check if b <= e (inside bar)
    a.ld_r_r("a", "e")
    a.cp_r("b")
    a.jr_c("bar_empty")
    # Inside bar: top cap=0x08 (light stipple), mid=0x88 (dark stipple), base=0x80 (solid black)
    a.jr_z("bar_cap")
    a.ld_r_r("a", "b")
    a.cp_n(4)
    a.jr_c("bar_solid")
    a.ld_a(0x88) # dark grey stipple
    a.jr("bar_put")
    a.label("bar_cap")
    a.ld_a(0x08) # light grey stipple
    a.jr("bar_put")
    a.label("bar_solid")
    a.ld_a(0x80) # solid black block
    a.jr("bar_put")
    a.label("bar_empty")
    a.xor_a()    # white paper
    a.label("bar_put")
    a.ld_hl_a()
    a.inc_hl()
    a.ld_hl_a()
    a.pop_bc()
    a.pop_de()
    a.djnz("bar_y")

    a.inc_d()
    a.ld_r_r("a", "d")
    a.cp_n(16)
    a.jr_nz("bar_loop")
    a.jp("main_loop")

    # ---- Subroutines ----
    a.label("draw_basic_screen")
    a.xor_a(); a.call("cls_dfile")
    a.ld_de("str_b0"); a.ld_b(0); a.ld_c(0); a.call("blit_str")
    a.ld_de("str_b1"); a.ld_b(2); a.ld_c(1); a.call("blit_str")
    a.ld_de("str_b2"); a.ld_b(3); a.ld_c(1); a.call("blit_str")
    a.ld_de("str_b3"); a.ld_b(4); a.ld_c(1); a.call("blit_str")
    a.ld_de("str_b4"); a.ld_b(5); a.ld_c(1); a.call("blit_str")
    a.ld_de("str_b5"); a.ld_b(6); a.ld_c(1); a.call("blit_str")
    a.ld_de("str_b6"); a.ld_b(9); a.ld_c(1); a.call("blit_str")
    a.ld_de("str_b7"); a.ld_b(11); a.ld_c(1); a.call("blit_str")
    a.ld_de("str_b8"); a.ld_b(13); a.ld_c(1); a.call("blit_str")
    a.ld_de("str_b9"); a.ld_b(15); a.ld_c(1); a.call("blit_str")
    a.ld_de("str_rep"); a.ld_b(23); a.ld_c(0); a.call("blit_str")
    a.xor_a(); a.ld_mem_a(0x7D03)
    a.ret()

    a.label("init_demo_screen")
    a.xor_a(); a.call("cls_dfile")
    a.ld_de("str_d0"); a.ld_b(0); a.ld_c(0); a.call("blit_str")
    a.ld_de("str_d1"); a.ld_b(2); a.ld_c(2); a.call("blit_str")
    a.ld_de("str_d2"); a.ld_b(22); a.ld_c(2); a.call("blit_str")
    a.ret()

    a.label("b_ascii_to_zx")
    a.cp_n(ord('a')); a.jr_c("ba_u"); a.cp_n(ord('z') + 1); a.jr_nc("ba_u"); a.sub_n(32)
    a.label("ba_u")
    a.cp_n(ord('A')); a.jr_c("ba_d"); a.cp_n(ord('Z') + 1); a.jr_nc("ba_d"); a.sub_n(ord('A') - 0x26); a.ret()
    a.label("ba_d")
    a.cp_n(ord('0')); a.jr_c("ba_s"); a.cp_n(ord('9') + 1); a.jr_nc("ba_s"); a.sub_n(ord('0') - 0x1C); a.ret()
    a.label("ba_s")
    a.cp_n(ord(' ')); a.jr_nz("bs1"); a.xor_a(); a.ret()
    a.label("bs1"); a.cp_n(ord('"')); a.jr_nz("bs2"); a.ld_a(0x0B); a.ret()
    a.label("bs2"); a.cp_n(ord('=')); a.jr_nz("bs3"); a.ld_a(0x14); a.ret()
    a.label("bs3"); a.cp_n(ord('.')); a.jr_nz("bs4"); a.ld_a(0x1B); a.ret()
    a.label("bs4"); a.ld_a(0x00); a.ret()

    emit_common_helpers(a)

    a.label("sin_tbl")
    a.db(7, 8, 9, 10, 11, 12, 12, 12, 12, 12, 11, 10, 9, 8, 7, 6,
         5, 4, 3, 2, 2, 1, 1, 1, 1, 1, 2, 2, 3, 4, 5, 6)
    a.label("arp_tbl")
    a.db(190, 160, 142, 127, 106, 127, 142, 160)

    a.label("str_b0"); a.db(zx_str("   SINCLAIR ZX81  16K BASIC     ", inv=True), 0xFF)
    a.label("str_b1"); a.db(zx_str('10 REM SINCLAIR ZX81 (1981)'), 0xFF)
    a.label("str_b2"); a.db(zx_str('20 PRINT "16K RAM PACK READY"'), 0xFF)
    a.label("str_b3"); a.db(zx_str('30 PRINT "Z80 3.25MHZ  50HZ"'), 0xFF)
    a.label("str_b4"); a.db(zx_str('40 FOR N=1 TO 16'), 0xFF)
    a.label("str_b5"); a.db(zx_str('50 NEXT N'), 0xFF)
    a.label("str_b6"); a.db(zx_str("A/START: RUN 3D BLOCK DEMO"), 0xFF)
    a.label("str_b7"); a.db(zx_str("SELECT : CYCLE CRT PALETTE"), 0xFF)
    a.label("str_b8"); a.db(zx_str("TYPE R + ENTER FOR DEMO"), 0xFF)
    a.label("str_b9"); a.db(zx_str("X      : OPEN .P BROWSER"), 0xFF)
    a.label("str_rep"); a.db(zx_str("0/0"), 0xFF)
    a.label("str_d0"); a.db(zx_str("   ZX81 GREY-STIPPLE WAVE DEMO  ", inv=True), 0xFF)
    a.label("str_d1"); a.db(zx_str("ZON X-81 AY AUDIO + 4BPP ULA"), 0xFF)
    a.label("str_d2"); a.db(zx_str("PRESS A/START FOR BASIC [K]"), 0xFF)

    p = make_p_file(a.finalize())
    (DEF_DIR / "ZXBASIC.P").write_bytes(p)
    print(f"Wrote default/ZXBASIC.P ({len(p)} B)")


# =========================================================================
# 5. Bundled .P #2: MAZOGS81.P (First-Person 3D Monster Maze + Live Map!)
# =========================================================================
def build_mazogs81_p():
    """
    Authentic ZX81 First-Person 3D Monster Maze tribute!
    - 16x16 dungeon maze (walls=1, corridor=0, exit=2)
    - First-person perspective corridor viewport (cols 0..21, rows 2..20)
      with depth 0, 1, 2, 3 left/right walls, openings, shaded grey-stipple walls,
      exit archway, and towering T-Rex ("REX") sprite when spotted!
    - Crisp 9x9 live automap on the right (cols 22..31, rows 2..12) + HUD stats!
    - Bottom tension ticker ("REX LIES IN WAIT", "HE IS HUNTING YOU", "FOOTSTEPS BEHIND YOU"...)
    - Zon X-81 heartbeat bass & step SFX!
    """
    # 16x16 classic labyrinth (1=wall, 0=open, 2=exit)
    MAZE_STR = [
        "################",
        "#......#.......#",
        "#.####.#.#####.#",
        "#.#....#.....#.#",
        "#.#.########.#.#",
        "#.#.#......#.#.#",
        "#...#.####.#...#",
        "###.#.#..#.#.###",
        "#...#.#..#.#...#",
        "#.###.##.#.###.#",
        "#.#......#...#.#",
        "#.#.######.#.#.#",
        "#.#........#.#.#",
        "#.#####.##.#.#.#",
        "#.......#....#E#",
        "################",
    ]
    maze_bytes = bytearray()
    for row in MAZE_STR:
        for ch in row:
            maze_bytes.append(1 if ch == '#' else (2 if ch == 'E' else 0))

    # RAM vars at $7C00:
    V_PX     = 0x7C00  # player x (1..14)
    V_PY     = 0x7C01  # player y (1..14)
    V_DIR    = 0x7C02  # 0=N, 1=E, 2=S, 3=W
    V_RX     = 0x7C03  # Rex x
    V_RY     = 0x7C04  # Rex y
    V_SCORE  = 0x7C05  # steps/score (0..99)
    V_PREV   = 0x7C06  # prev pad
    V_TICK   = 0x7C07  # frame tick
    V_STATE  = 0x7C08  # 0=playing, 1=escaped, 2=caught
    V_SFX    = 0x7C09  # sfx timer
    V_REXSEE = 0x7C0A  # 0=not seen, 1=far, 2=mid, 3=close!
    V_CURX   = 0x7C0B  # temp ray x
    V_CURY   = 0x7C0C  # temp ray y
    V_TMP    = 0x7C0D  # temp
    V_REXMOV = 0x7C0E  # rex move counter

    a = Z80Asm(0x4082)
    a.di()
    a.ld_sp(0x7FFE)
    a.call("ay_mute")

    a.label("new_game")
    a.ld_a(1); a.ld_mem_a(V_PX)
    a.ld_a(1); a.ld_mem_a(V_PY)
    a.ld_a(1); a.ld_mem_a(V_DIR) # Facing East down long scenic corridor!
    a.ld_a(6); a.ld_mem_a(V_RX)
    a.ld_a(1); a.ld_mem_a(V_RY)  # Rex visible right down the opening corridor!
    a.xor_a()
    a.ld_mem_a(V_SCORE)
    a.ld_mem_a(V_STATE)
    a.ld_mem_a(V_SFX)
    a.ld_mem_a(V_REXMOV)
    a.call("redraw_all")

    a.label("game_loop")
    a.call("wait_vsync")
    a.ld_a_mem(V_TICK); a.inc_a(); a.ld_mem_a(V_TICK)

    # Decay SFX / heartbeat
    a.ld_a_mem(V_SFX)
    a.or_a()
    a.jr_z("sfx_idle")
    a.dec_a(); a.ld_mem_a(V_SFX)
    a.or_a()
    a.jr_nz("sfx_done")
    a.call("ay_mute")
    a.jr("sfx_done")
    a.label("sfx_idle")
    # Subtle ZX81 heartbeat thump every 48 frames
    a.ld_a_mem(V_TICK)
    a.and_n(0x3F)
    a.cp_n(0x01)
    a.jr_nz("sfx_done")
    a.ld_b(0); a.ld_c(0x90); a.call("ay_wr")
    a.ld_b(1); a.ld_c(0x06); a.call("ay_wr")
    a.ld_b(7); a.ld_c(0x3E); a.call("ay_wr")
    a.ld_b(8); a.ld_c(7); a.call("ay_wr")
    a.ld_a(4); a.ld_mem_a(V_SFX)
    a.label("sfx_done")

    # Read P1 gamepad ($DF) edge
    a.in_a(0xDF)
    a.ld_r_r("b", "a")
    a.ld_a_mem(V_PREV)
    a.xor_n(0xFF)
    a.and_r("b")
    a.ld_r_r("c", "a")
    a.ld_r_r("a", "b")
    a.ld_mem_a(V_PREV)

    # If escaped or caught, A/START restarts!
    a.ld_a_mem(V_STATE)
    a.or_a()
    a.jr_z("check_input")
    a.ld_r_r("a", "c")
    a.and_n(0x90)
    a.jp_nz("new_game")
    a.jp("game_loop")

    a.label("check_input")
    # Left (0x02) -> turn left
    a.ld_r_r("a", "c"); a.and_n(0x02); a.jr_z("chk_rt")
    a.ld_a_mem(V_DIR); a.dec_a(); a.and_n(3); a.ld_mem_a(V_DIR)
    a.call("step_sfx")
    a.call("redraw_all")
    a.jp("game_loop")

    a.label("chk_rt")
    # Right (0x01) -> turn right
    a.ld_r_r("a", "c"); a.and_n(0x01); a.jr_z("chk_up")
    a.ld_a_mem(V_DIR); a.inc_a(); a.and_n(3); a.ld_mem_a(V_DIR)
    a.call("step_sfx")
    a.call("redraw_all")
    a.jp("game_loop")

    a.label("chk_up")
    # Up (0x04) or A (0x10) -> step forward!
    a.ld_r_r("a", "c"); a.and_n(0x14); a.jr_z("chk_dn")
    a.ld_a_mem(V_DIR)
    a.call("try_move")
    a.jp("game_loop")

    a.label("chk_dn")
    # Down (0x08) -> turn around 180 deg
    a.ld_r_r("a", "c"); a.and_n(0x08); a.jr_z("chk_rex_auto")
    a.ld_a_mem(V_DIR); a.add_a_n(2); a.and_n(3); a.ld_mem_a(V_DIR)
    a.call("step_sfx")
    a.call("redraw_all")
    a.jp("game_loop")

    a.label("chk_rex_auto")
    # Rex stalks one tile every ~90 frames automatically!
    a.ld_a_mem(V_REXMOV); a.inc_a(); a.ld_mem_a(V_REXMOV)
    a.cp_n(90)
    a.jp_c("game_loop")
    a.xor_a(); a.ld_mem_a(V_REXMOV)
    a.call("move_rex")
    a.call("redraw_all")
    a.jp("game_loop")

    # try_move: A = direction (0..3)
    a.label("try_move")
    a.call("dir_delta") # B=dx, C=dy
    a.ld_a_mem(V_PX); a.add_a_r("b"); a.ld_r_r("d", "a")
    a.ld_a_mem(V_PY); a.add_a_r("c"); a.ld_r_r("e", "a")
    a.call("maze_get") # A = cell at (D,E)
    a.cp_n(1)
    a.jr_nz("tm_ok")
    # Bump wall thud
    a.ld_b(0); a.ld_c(0x20); a.call("ay_wr")
    a.ld_b(1); a.ld_c(0x05); a.call("ay_wr")
    a.ld_b(7); a.ld_c(0x3E); a.call("ay_wr")
    a.ld_b(8); a.ld_c(10); a.call("ay_wr")
    a.ld_a(5); a.ld_mem_a(V_SFX)
    a.ret()

    a.label("tm_ok")
    a.ld_r_r("a", "d"); a.ld_mem_a(V_PX)
    a.ld_r_r("a", "e"); a.ld_mem_a(V_PY)
    a.ld_a_mem(V_SCORE); a.cp_n(99); a.jr_nc("tm_sc_ok"); a.inc_a(); a.ld_mem_a(V_SCORE)
    a.label("tm_sc_ok")
    a.call("step_sfx")
    # Check exit (cell == 2)
    a.call("maze_get")
    a.cp_n(2)
    a.jr_nz("tm_not_exit")
    a.ld_a(1); a.ld_mem_a(V_STATE)
    a.call("redraw_all")
    a.ret()
    a.label("tm_not_exit")
    # Move Rex every 2 steps
    a.ld_a_mem(V_SCORE)
    a.and_n(0x01)
    a.call_z("move_rex")
    a.call("redraw_all")
    a.ret()

    # move_rex: greedy 1-step Manhattan stalk toward player
    a.label("move_rex")
    a.ld_a_mem(V_RX); a.ld_r_r("d", "a")
    a.ld_a_mem(V_RY); a.ld_r_r("e", "a")
    # Try X step first
    a.ld_a_mem(V_PX); a.cp_r("d"); a.jr_z("mr_y")
    a.jr_c("mr_xm")
    a.inc_d(); a.call("maze_get"); a.cp_n(1); a.jr_nz("mr_commit")
    a.dec_d(); a.jr("mr_y")
    a.label("mr_xm")
    a.dec_d(); a.call("maze_get"); a.cp_n(1); a.jr_nz("mr_commit")
    a.inc_d()
    a.label("mr_y")
    a.ld_a_mem(V_PY); a.cp_r("e"); a.jr_z("mr_chk")
    a.jr_c("mr_ym")
    a.inc_e(); a.call("maze_get"); a.cp_n(1); a.jr_nz("mr_commit")
    a.dec_e(); a.jr("mr_chk")
    a.label("mr_ym")
    a.dec_e(); a.call("maze_get"); a.cp_n(1); a.jr_nz("mr_commit")
    a.inc_e(); a.jr("mr_chk")
    a.label("mr_commit")
    a.ld_r_r("a", "d"); a.ld_mem_a(V_RX)
    a.ld_r_r("a", "e"); a.ld_mem_a(V_RY)
    a.label("mr_chk")
    a.ld_a_mem(V_PX); a.cp_r("d"); a.ret_nz()
    a.ld_a_mem(V_PY); a.cp_r("e"); a.ret_nz()
    a.ld_a(2); a.ld_mem_a(V_STATE)
    a.ret()

    a.label("step_sfx")
    a.ld_b(0); a.ld_c(0xC0); a.call("ay_wr")
    a.ld_b(1); a.ld_c(0x01); a.call("ay_wr")
    a.ld_b(7); a.ld_c(0x3E); a.call("ay_wr")
    a.ld_b(8); a.ld_c(9); a.call("ay_wr")
    a.ld_a(3); a.ld_mem_a(V_SFX)
    a.ret()

    # dir_delta: A=dir(0=N,1=E,2=S,3=W) -> B=dx, C=dy
    a.label("dir_delta")
    a.and_n(3)
    a.jr_nz("dd1"); a.ld_b(0); a.ld_c(0xFF); a.ret()
    a.label("dd1"); a.cp_n(1); a.jr_nz("dd2"); a.ld_b(1); a.ld_c(0); a.ret()
    a.label("dd2"); a.cp_n(2); a.jr_nz("dd3"); a.ld_b(0); a.ld_c(1); a.ret()
    a.label("dd3"); a.ld_b(0xFF); a.ld_c(0); a.ret()

    # maze_get: D=x, E=y -> A=cell (1 if out of bounds)
    a.label("maze_get")
    a.ld_r_r("a", "d"); a.cp_n(16); a.jr_nc("mg_oob")
    a.ld_r_r("a", "e"); a.cp_n(16); a.jr_nc("mg_oob")
    a.push_hl()
    a.rlca(); a.rlca(); a.rlca(); a.rlca()
    a.and_n(0xF0); a.or_r("d")
    a.ld_hl("maze_data")
    a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("mg_ok"); a.inc_h()
    a.label("mg_ok")
    a.ld_a_hl()
    a.pop_hl()
    a.ret()
    a.label("mg_oob")
    a.ld_a(1); a.ret()

    # =====================================================================
    # First-Person 3D Perspective Corridor Renderer + Live Right Minimap
    # Viewport: cols 0..21 (width 22), rows 2..20 (height 19)
    # =====================================================================
    a.label("redraw_all")
    a.xor_a(); a.call("cls_dfile")
    # Top inverse header
    a.ld_de("str_top"); a.ld_b(0); a.ld_c(0); a.call("blit_str")

    # Fill 3D viewport ceiling (rows 2..9 = paper 0x00) and floor (rows 11..20 = light grey 0x08)
    a.ld_b(10) # rows 11..20
    a.label("fl_loop")
    a.ld_a(21); a.sub_r("b"); a.call("row_ptr")
    a.ld_c(22)
    a.label("fl_col")
    a.ld_hl_n(0x08); a.inc_hl(); a.dec_c(); a.jr_nz("fl_col")
    a.djnz("fl_loop")

    # Raycast depth 0..3 straight ahead from (PX, PY) along DIR
    a.ld_a_mem(V_PX); a.ld_mem_a(V_CURX)
    a.ld_a_mem(V_PY); a.ld_mem_a(V_CURY)
    a.xor_a(); a.ld_mem_a(V_REXSEE)

    # Render depth 0, 1, 2, 3 (outer to inner, stopping at first front wall!)
    # Depth 0: x_l=0..2, x_r=19..21, top=2, bot=20
    a.ld_a(0); a.call("draw_depth_layer")
    a.or_a(); a.jp_nz("vp_done")
    # Depth 1: x_l=3..5, x_r=16..18, top=4, bot=18
    a.ld_a(1); a.call("draw_depth_layer")
    a.or_a(); a.jp_nz("vp_done")
    # Depth 2: x_l=6..8, x_r=13..15, top=6, bot=16
    a.ld_a(2); a.call("draw_depth_layer")
    a.or_a(); a.jp_nz("vp_done")
    # Depth 3: center hall (cols 9..12, rows 8..14)
    a.ld_a(3); a.call("draw_depth_layer")

    a.label("vp_done")
    # Draw T-Rex monster in corridor if V_REXSEE > 0!
    a.ld_a_mem(V_REXSEE)
    a.or_a()
    a.jr_z("no_rex_draw")
    a.call("draw_rex_3d")
    a.label("no_rex_draw")

    # Vertical divider on col 22 (rows 1..20)
    a.ld_b(20)
    a.label("div_y")
    a.ld_a(21); a.sub_r("b"); a.call("row_ptr")
    a.ld_de(22); a.add_hl_de(); a.ld_hl_n(0x80)
    a.djnz("div_y")

    # Draw 9x9 live automap centered on player at cols 23..31, rows 2..10!
    a.ld_b(0) # my = 0..8
    a.label("map_y")
    a.ld_r_r("a", "b"); a.add_a_n(2); a.call("row_ptr")
    a.ld_de(23); a.add_hl_de()
    a.ld_c(0) # mx = 0..8
    a.label("map_x")
    a.push_hl()
    a.ld_a_mem(V_PX); a.add_a_r("c"); a.sub_n(4); a.ld_r_r("d", "a")
    a.ld_a_mem(V_PY); a.add_a_r("b"); a.sub_n(4); a.ld_r_r("e", "a")
    # Check player center (mx==4, my==4)
    a.ld_r_r("a", "c"); a.cp_n(4); a.jr_nz("mx_notp")
    a.ld_r_r("a", "b"); a.cp_n(4); a.jr_nz("mx_notp")
    a.ld_a_mem(V_DIR)
    a.ld_hl("dir_glyphs")
    a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("dg_ok"); a.inc_h()
    a.label("dg_ok")
    a.ld_a_hl()
    a.jr("mx_put")
    a.label("mx_notp")
    # Check Rex
    a.ld_a_mem(V_RX); a.cp_r("d"); a.jr_nz("mx_notr")
    a.ld_a_mem(V_RY); a.cp_r("e"); a.jr_nz("mx_notr")
    a.ld_a(0xB7) # Inverse 'R' for Rex!
    a.jr("mx_put")
    a.label("mx_notr")
    a.call("maze_get")
    a.cp_n(1); a.jr_nz("mx_notw"); a.ld_a(0x80); a.jr("mx_put")
    a.label("mx_notw")
    a.cp_n(2); a.jr_nz("mx_open"); a.ld_a(0xAA); a.jr("mx_put") # Inverse 'E' exit!
    a.label("mx_open")
    a.ld_a(0x00)
    a.label("mx_put")
    a.pop_hl()
    a.ld_hl_a(); a.inc_hl()
    a.inc_c(); a.ld_r_r("a", "c"); a.cp_n(9); a.jr_nz("map_x")
    a.inc_b(); a.ld_r_r("a", "b"); a.cp_n(9); a.jr_nz("map_y")

    # Right sidebar stats (rows 12..20, col 23)
    a.ld_de("str_map"); a.ld_b(1); a.ld_c(24); a.call("blit_str")
    a.ld_de("str_st");  a.ld_b(12); a.ld_c(23); a.call("blit_str")
    a.ld_a(13); a.call("row_ptr"); a.ld_de(25); a.add_hl_de()
    a.ld_a_mem(V_SCORE); a.ld_c(0x00); a.call("print_dec2")
    a.ld_de("str_ctl1"); a.ld_b(15); a.ld_c(23); a.call("blit_str")
    a.ld_de("str_ctl2"); a.ld_b(16); a.ld_c(23); a.call("blit_str")
    a.ld_de("str_ctl3"); a.ld_b(18); a.ld_c(23); a.call("blit_str")

    # Bottom status ticker (rows 22..23)
    a.ld_a_mem(V_STATE)
    a.cp_n(1); a.jr_nz("chk_st2")
    a.ld_de("str_win"); a.ld_b(22); a.ld_c(2); a.call("blit_str")
    a.ld_de("str_rst"); a.ld_b(23); a.ld_c(4); a.call("blit_str")
    a.ret()
    a.label("chk_st2")
    a.cp_n(2); a.jr_nz("st_play")
    a.ld_de("str_die"); a.ld_b(22); a.ld_c(2); a.call("blit_str")
    a.ld_de("str_rst"); a.ld_b(23); a.ld_c(4); a.call("blit_str")
    a.ret()
    a.label("st_play")
    a.ld_a_mem(V_REXSEE)
    a.or_a(); a.jr_z("st_far")
    a.ld_de("str_see"); a.ld_b(22); a.ld_c(1); a.call("blit_str")
    a.ret()
    a.label("st_far")
    a.ld_de("str_hunt"); a.ld_b(22); a.ld_c(2); a.call("blit_str")
    a.ret()

    # draw_depth_layer: A = depth (0..3) -> draws left wall, right wall, steps forward,
    # checks front wall & Rex! Returns A=1 if front wall hit, 0 if corridor continues.
    a.label("draw_depth_layer")
    a.ld_mem_a(V_TMP) # save depth
    # Check left wall relative to (CURX, CURY)
    a.ld_a_mem(V_DIR); a.dec_a(); a.and_n(3); a.call("dir_delta")
    a.ld_a_mem(V_CURX); a.add_a_r("b"); a.ld_r_r("d", "a")
    a.ld_a_mem(V_CURY); a.add_a_r("c"); a.ld_r_r("e", "a")
    a.call("maze_get")
    a.cp_n(1)
    a.jr_nz("ddl_nol")
    # Draw left perspective wall strip!
    a.ld_a_mem(V_TMP); a.call("draw_left_wall")
    a.label("ddl_nol")

    # Check right wall relative to (CURX, CURY)
    a.ld_a_mem(V_DIR); a.inc_a(); a.and_n(3); a.call("dir_delta")
    a.ld_a_mem(V_CURX); a.add_a_r("b"); a.ld_r_r("d", "a")
    a.ld_a_mem(V_CURY); a.add_a_r("c"); a.ld_r_r("e", "a")
    a.call("maze_get")
    a.cp_n(1)
    a.jr_nz("ddl_nor")
    a.ld_a_mem(V_TMP); a.call("draw_right_wall")
    a.label("ddl_nor")

    # Advance (CURX, CURY) 1 tile forward along DIR
    a.ld_a_mem(V_DIR); a.call("dir_delta")
    a.ld_a_mem(V_CURX); a.add_a_r("b"); a.ld_mem_a(V_CURX); a.ld_r_r("d", "a")
    a.ld_a_mem(V_CURY); a.add_a_r("c"); a.ld_mem_a(V_CURY); a.ld_r_r("e", "a")

    # Is Rex standing on this forward tile?
    a.ld_a_mem(V_RX); a.cp_r("d"); a.jr_nz("ddl_norex")
    a.ld_a_mem(V_RY); a.cp_r("e"); a.jr_nz("ddl_norex")
    a.ld_a(3); a.ld_hl(V_TMP); a.sub_r("(hl)") # 3=close, 2=mid, 1=far
    a.or_a(); a.jr_nz("ddl_rs"); a.ld_a(1)
    a.label("ddl_rs")
    a.ld_mem_a(V_REXSEE)
    a.label("ddl_norex")

    # Check if forward tile is a solid wall (1) or Exit (2)
    a.call("maze_get")
    a.or_a()
    a.jr_z("ddl_cont")
    # Draw front wall (solid shaded block for wall=1, bright archway for exit=2!)
    a.ld_r_r("c", "a") # 1=wall, 2=exit
    a.ld_a_mem(V_TMP)
    a.call("draw_front_wall")
    a.ld_a(1)
    a.ret()
    a.label("ddl_cont")
    a.xor_a()
    a.ret()

    # draw_rect: B=row0, C=height, D=col0, E=width, A=fill_char
    a.label("draw_rect")
    a.push_af()
    a.label("dr_y")
    a.ld_r_r("a", "b"); a.call("row_ptr")
    a.ld_r_r("a", "d"); a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("dr_x"); a.inc_h()
    a.label("dr_x")
    a.pop_af(); a.push_af()
    a.push_de()
    a.label("dr_col")
    a.ld_hl_a(); a.inc_hl(); a.dec_e(); a.jr_nz("dr_col")
    a.pop_de()
    a.inc_b(); a.dec_c(); a.jr_nz("dr_y")
    a.pop_af()
    a.ret()

    # draw_left_wall: A=depth (0..3)
    a.label("draw_left_wall")
    a.cp_n(0); a.jr_nz("dlw1")
    a.ld_b(2); a.ld_c(19); a.ld_d(0); a.ld_e(3); a.ld_a(0x80); a.jp("draw_rect")
    a.label("dlw1"); a.cp_n(1); a.jr_nz("dlw2")
    a.ld_b(4); a.ld_c(15); a.ld_d(3); a.ld_e(3); a.ld_a(0x88); a.jp("draw_rect")
    a.label("dlw2"); a.cp_n(2); a.jr_nz("dlw3")
    a.ld_b(6); a.ld_c(11); a.ld_d(6); a.ld_e(3); a.ld_a(0x08); a.jp("draw_rect")
    a.label("dlw3")
    a.ld_b(8); a.ld_c(7); a.ld_d(9); a.ld_e(1); a.ld_a(0x80); a.jp("draw_rect")

    # draw_right_wall: A=depth (0..3)
    a.label("draw_right_wall")
    a.cp_n(0); a.jr_nz("drw1")
    a.ld_b(2); a.ld_c(19); a.ld_d(19); a.ld_e(3); a.ld_a(0x80); a.jp("draw_rect")
    a.label("drw1"); a.cp_n(1); a.jr_nz("drw2")
    a.ld_b(4); a.ld_c(15); a.ld_d(16); a.ld_e(3); a.ld_a(0x88); a.jp("draw_rect")
    a.label("drw2"); a.cp_n(2); a.jr_nz("drw3")
    a.ld_b(6); a.ld_c(11); a.ld_d(13); a.ld_e(3); a.ld_a(0x08); a.jp("draw_rect")
    a.label("drw3")
    a.ld_b(8); a.ld_c(7); a.ld_d(12); a.ld_e(1); a.ld_a(0x80); a.jp("draw_rect")

    # draw_front_wall: A=depth (0..3), C=cell (1=wall, 2=exit)
    a.label("draw_front_wall")
    a.push_bc()
    a.ld_r_r("h", "a") # save depth in H
    a.ld_r_r("a", "c"); a.cp_n(2); a.ld_a(0x88); a.jr_nz("dfw_col"); a.ld_a(0x00)
    a.label("dfw_col")
    a.ld_r_r("l", "a") # fill char in L
    a.ld_r_r("a", "h")
    a.cp_n(0); a.jr_nz("dfw1")
    a.ld_b(4); a.ld_c(15); a.ld_d(3); a.ld_e(16); a.ld_r_r("a", "l"); a.call("draw_rect"); a.jr("dfw_frm")
    a.label("dfw1"); a.cp_n(1); a.jr_nz("dfw2")
    a.ld_b(6); a.ld_c(11); a.ld_d(6); a.ld_e(10); a.ld_r_r("a", "l"); a.call("draw_rect"); a.jr("dfw_frm")
    a.label("dfw2"); a.cp_n(2); a.jr_nz("dfw3")
    a.ld_b(8); a.ld_c(7); a.ld_d(9); a.ld_e(4); a.ld_r_r("a", "l"); a.call("draw_rect"); a.jr("dfw_frm")
    a.label("dfw3")
    a.ld_b(9); a.ld_c(5); a.ld_d(10); a.ld_e(2); a.ld_r_r("a", "l"); a.call("draw_rect")
    a.label("dfw_frm")
    a.pop_bc()
    # If exit, print "EXIT" in center!
    a.ld_r_r("a", "c"); a.cp_n(2); a.ret_nz()
    a.ld_de("str_exit"); a.ld_b(11); a.ld_c(9); a.jp("blit_str")

    # draw_rex_3d: towering blocky ZX81 T-Rex in center corridor!
    a.label("draw_rex_3d")
    a.ld_de("str_r0"); a.ld_b(7);  a.ld_c(8); a.call("blit_str")
    a.ld_de("str_r1"); a.ld_b(8);  a.ld_c(8); a.call("blit_str")
    a.ld_de("str_r2"); a.ld_b(9);  a.ld_c(8); a.call("blit_str")
    a.ld_de("str_r3"); a.ld_b(10); a.ld_c(8); a.call("blit_str")
    a.ld_de("str_r4"); a.ld_b(11); a.ld_c(8); a.call("blit_str")
    a.ld_de("str_r5"); a.ld_b(12); a.ld_c(8); a.call("blit_str")
    a.ld_de("str_r6"); a.ld_b(13); a.ld_c(8); a.call("blit_str")
    a.ld_de("str_r7"); a.ld_b(14); a.ld_c(8); a.call("blit_str")
    a.ret()

    emit_common_helpers(a)

    a.label("maze_data"); a.db(maze_bytes)
    a.label("dir_glyphs"); a.db(0x39 | 0x80, 0x12 | 0x80, 0x3B | 0x80, 0x13 | 0x80) # inv T,>,V,<

    a.label("str_top");  a.db(zx_str(" 3D MONSTER MAZE    ZX81 16K    ", inv=True), 0xFF)
    a.label("str_map");  a.db(zx_str("MAP 9X9"), 0xFF)
    a.label("str_st");   a.db(zx_str("STEPS:"), 0xFF)
    a.label("str_ctl1"); a.db(zx_str("UP:WALK"), 0xFF)
    a.label("str_ctl2"); a.db(zx_str("L/R:TRN"), 0xFF)
    a.label("str_ctl3"); a.db(zx_str("FIND:E"), 0xFF)
    a.label("str_exit"); a.db(zx_str("EXIT", inv=True), 0xFF)
    a.label("str_hunt"); a.db(zx_str("REX IS HUNTING YOU IN THE MAZE"), 0xFF)
    a.label("str_see");  a.db(zx_str(" RUN - REX HAS SEEN YOU AHEAD ", inv=True), 0xFF)
    a.label("str_win");  a.db(zx_str(" YOU ESCAPED THE MONSTER MAZE ", inv=True), 0xFF)
    a.label("str_die");  a.db(zx_str(" REX GOT YOU - YOU ARE EATEN  ", inv=True), 0xFF)
    a.label("str_rst");  a.db(zx_str("PRESS A OR START TO RETRY"), 0xFF)

    # Iconic chunky ZX81 T-Rex silhouette (6 chars wide x 8 rows)
    B = 0x80; G = 0x88; W = 0x00; E = 0x00 # eye cutout = white paper
    a.label("str_r0"); a.db(W, B, B, B, B, W, 0xFF)
    a.label("str_r1"); a.db(B, E, B, B, E, B, 0xFF)
    a.label("str_r2"); a.db(B, B, B, B, B, B, 0xFF)
    a.label("str_r3"); a.db(W, B, W, W, B, W, 0xFF)
    a.label("str_r4"); a.db(B, G, B, B, G, B, 0xFF)
    a.label("str_r5"); a.db(W, B, G, G, B, W, 0xFF)
    a.label("str_r6"); a.db(W, B, W, W, B, W, 0xFF)
    a.label("str_r7"); a.db(B, B, W, W, B, B, 0xFF)

    p = make_p_file(a.finalize())
    (DEF_DIR / "MAZOGS81.P").write_bytes(p)
    print(f"Wrote default/MAZOGS81.P ({len(p)} B)")


# =========================================================================
# 6. Bundled .P #3: DUEL81.P (ZX81 Star Duel — 2P UzeNet Lockstep & Solo AI)
# =========================================================================
def build_duel81_p():
    V_P1X   = 0x7B00
    V_P2X   = 0x7B01
    V_B1X   = 0x7B02
    V_B1Y   = 0x7B03  # 0 = inactive, 2..20 = active
    V_B2X   = 0x7B04
    V_B2Y   = 0x7B05  # 0 = inactive, 2..20 = active
    V_S1    = 0x7B06
    V_S2    = 0x7B07
    V_TICK  = 0x7B08
    V_AIDIR = 0x7B09
    V_P2HUM = 0x7B0A  # 0=Solo AI, 1=2P Human!
    V_SFX   = 0x7B0B
    V_BOOMY = 0x7B0C
    V_BOOMX = 0x7B0D
    V_BOOMT = 0x7B0E

    a = Z80Asm(0x4082)
    a.di()
    a.ld_sp(0x7FFE)
    a.call("ay_mute")

    # Init state
    a.ld_a(14); a.ld_mem_a(V_P1X)
    a.ld_a(14); a.ld_mem_a(V_P2X)
    a.xor_a()
    a.ld_mem_a(V_B1Y); a.ld_mem_a(V_B2Y)
    a.ld_mem_a(V_S1);  a.ld_mem_a(V_S2)
    a.ld_mem_a(V_TICK); a.ld_mem_a(V_P2HUM)
    a.ld_mem_a(V_SFX);  a.ld_mem_a(V_BOOMT)
    a.ld_a(1); a.ld_mem_a(V_AIDIR)

    # Check initial net2p flag (port $F7 bit 1)
    a.in_a(0xF7); a.and_n(0x02); a.jr_z("init_clr")
    a.ld_a(1); a.ld_mem_a(V_P2HUM)

    a.label("init_clr")
    a.xor_a(); a.call("cls_dfile")
    a.call("draw_static_hud")

    a.label("duel_loop")
    a.call("wait_vsync")
    a.ld_a_mem(V_TICK); a.inc_a(); a.ld_mem_a(V_TICK)

    # Decay SFX
    a.ld_a_mem(V_SFX); a.or_a(); a.jr_z("dsfx_done")
    a.dec_a(); a.ld_mem_a(V_SFX); a.or_a(); a.jr_nz("dsfx_done")
    a.call("ay_mute")
    a.label("dsfx_done")

    # Erase dynamic actors before update
    a.ld_a(20); a.ld_b(0); a.ld_a_mem(V_P1X); a.call("erase_ship_p1")
    a.ld_a_mem(V_P2X); a.call("erase_ship_p2")
    a.call("erase_bullets")

    # ---- P1 Input (port $DF) every 2nd frame for smooth speed ----
    a.in_a(0xDF)
    a.ld_r_r("d", "a") # P1 pad
    a.ld_a_mem(V_TICK); a.and_n(0x01); a.jr_nz("p1_fire_chk")
    a.ld_r_r("a", "d"); a.and_n(0x02); a.jr_z("p1_rt") # Left
    a.ld_a_mem(V_P1X); a.cp_n(2); a.jr_c("p1_rt"); a.dec_a(); a.ld_mem_a(V_P1X)
    a.label("p1_rt")
    a.ld_r_r("a", "d"); a.and_n(0x01); a.jr_z("p1_fire_chk") # Right
    a.ld_a_mem(V_P1X); a.cp_n(27); a.jr_nc("p1_fire_chk"); a.inc_a(); a.ld_mem_a(V_P1X)
    a.label("p1_fire_chk")
    a.ld_r_r("a", "d"); a.and_n(0x10); a.jr_z("p2_update") # BTN_A fire!
    a.ld_a_mem(V_B1Y); a.or_a(); a.jr_nz("p2_update")
    a.ld_a_mem(V_P1X); a.inc_a(); a.ld_mem_a(V_B1X)
    a.ld_a(19); a.ld_mem_a(V_B1Y)
    # Laser pew SFX
    a.ld_b(0); a.ld_c(0x50); a.call("ay_wr")
    a.ld_b(1); a.ld_c(0x00); a.call("ay_wr")
    a.ld_b(7); a.ld_c(0x3E); a.call("ay_wr")
    a.ld_b(8); a.ld_c(12); a.call("ay_wr")
    a.ld_a(4); a.ld_mem_a(V_SFX)

    # ---- P2 Input (port $EF) or Solo AI ----
    a.label("p2_update")
    a.in_a(0xEF)
    a.ld_r_r("e", "a")
    a.or_a(); a.jr_z("p2_mode_chk")
    a.ld_a(1); a.ld_mem_a(V_P2HUM)
    a.label("p2_mode_chk")
    a.ld_a_mem(V_P2HUM); a.or_a(); a.jr_z("p2_ai")

    # Human P2 control
    a.ld_a_mem(V_TICK); a.and_n(0x01); a.jr_nz("p2_fire_chk")
    a.ld_r_r("a", "e"); a.and_n(0x02); a.jr_z("p2_rt")
    a.ld_a_mem(V_P2X); a.cp_n(2); a.jr_c("p2_rt"); a.dec_a(); a.ld_mem_a(V_P2X)
    a.label("p2_rt")
    a.ld_r_r("a", "e"); a.and_n(0x01); a.jr_z("p2_fire_chk")
    a.ld_a_mem(V_P2X); a.cp_n(27); a.jr_nc("p2_fire_chk"); a.inc_a(); a.ld_mem_a(V_P2X)
    a.label("p2_fire_chk")
    a.ld_r_r("a", "e"); a.and_n(0x10); a.jr_z("upd_bullets")
    a.ld_a_mem(V_B2Y); a.or_a(); a.jr_nz("upd_bullets")
    a.ld_a_mem(V_P2X); a.inc_a(); a.ld_mem_a(V_B2X)
    a.ld_a(4); a.ld_mem_a(V_B2Y)
    a.ld_b(2); a.ld_c(0x70); a.call("ay_wr")
    a.ld_b(3); a.ld_c(0x00); a.call("ay_wr")
    a.ld_b(7); a.ld_c(0x3D); a.call("ay_wr")
    a.ld_b(9); a.ld_c(12); a.call("ay_wr")
    a.ld_a(4); a.ld_mem_a(V_SFX)
    a.jr("upd_bullets")

    # Solo AI P2 patrol & fire
    a.label("p2_ai")
    a.ld_a_mem(V_TICK); a.and_n(0x03); a.jr_nz("p2_ai_fire")
    a.ld_a_mem(V_AIDIR); a.or_a(); a.jr_z("ai_left")
    a.ld_a_mem(V_P2X); a.inc_a(); a.ld_mem_a(V_P2X)
    a.cp_n(26); a.jr_c("p2_ai_fire")
    a.xor_a(); a.ld_mem_a(V_AIDIR); a.jr("p2_ai_fire")
    a.label("ai_left")
    a.ld_a_mem(V_P2X); a.dec_a(); a.ld_mem_a(V_P2X)
    a.cp_n(3); a.jr_nc("p2_ai_fire")
    a.ld_a(1); a.ld_mem_a(V_AIDIR)
    a.label("p2_ai_fire")
    a.ld_a_mem(V_B2Y); a.or_a(); a.jr_nz("upd_bullets")
    a.ld_a_mem(V_TICK); a.and_n(0x1F); a.jr_nz("upd_bullets")
    a.ld_a_mem(V_P2X); a.inc_a(); a.ld_mem_a(V_B2X)
    a.ld_a(4); a.ld_mem_a(V_B2Y)

    # ---- Bullet physics & hit detection ----
    a.label("upd_bullets")
    a.ld_a_mem(V_B1Y); a.or_a(); a.jr_z("upd_b2")
    a.dec_a(); a.ld_mem_a(V_B1Y)
    a.cp_n(3); a.jr_nz("b1_chk_top")
    # Hit P2? (|B1X - (P2X+1)| <= 1)
    a.ld_a_mem(V_P2X); a.ld_r_r("b", "a")
    a.ld_a_mem(V_B1X); a.sub_r("b"); a.cp_n(3); a.jr_nc("b1_chk_top")
    a.xor_a(); a.ld_mem_a(V_B1Y)
    a.ld_a_mem(V_S1); a.cp_n(99); a.jr_nc("b1_boom"); a.inc_a(); a.ld_mem_a(V_S1)
    a.label("b1_boom")
    a.ld_a_mem(V_P2X); a.ld_mem_a(V_BOOMX); a.ld_a(3); a.ld_mem_a(V_BOOMY)
    a.ld_a(8); a.ld_mem_a(V_BOOMT)
    a.call("boom_sfx")
    a.jr("upd_b2")
    a.label("b1_chk_top")
    a.ld_a_mem(V_B1Y); a.cp_n(2); a.jr_nc("upd_b2")
    a.xor_a(); a.ld_mem_a(V_B1Y)

    a.label("upd_b2")
    a.ld_a_mem(V_B2Y); a.or_a(); a.jr_z("draw_frame")
    a.inc_a(); a.ld_mem_a(V_B2Y)
    a.cp_n(20); a.jr_nz("b2_chk_bot")
    a.ld_a_mem(V_P1X); a.ld_r_r("b", "a")
    a.ld_a_mem(V_B2X); a.sub_r("b"); a.cp_n(3); a.jr_nc("b2_chk_bot")
    a.xor_a(); a.ld_mem_a(V_B2Y)
    a.ld_a_mem(V_S2); a.cp_n(99); a.jr_nc("b2_boom"); a.inc_a(); a.ld_mem_a(V_S2)
    a.label("b2_boom")
    a.ld_a_mem(V_P1X); a.ld_mem_a(V_BOOMX); a.ld_a(20); a.ld_mem_a(V_BOOMY)
    a.ld_a(8); a.ld_mem_a(V_BOOMT)
    a.call("boom_sfx")
    a.jr("draw_frame")
    a.label("b2_chk_bot")
    a.ld_a_mem(V_B2Y); a.cp_n(22); a.jr_c("draw_frame")
    a.xor_a(); a.ld_mem_a(V_B2Y)

    # ---- Render frame ----
    a.label("draw_frame")
    a.call("draw_static_hud")
    a.call("draw_bunkers_stars")
    a.call("draw_ships")
    a.call("draw_bullets")

    # Optional explosion burst
    a.ld_a_mem(V_BOOMT); a.or_a(); a.jr_z("no_boom")
    a.dec_a(); a.ld_mem_a(V_BOOMT)
    a.ld_a_mem(V_BOOMY); a.call("row_ptr")
    a.ld_a_mem(V_BOOMX); a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("bm_ok"); a.inc_h()
    a.label("bm_ok")
    a.ld_hl_n(0x08); a.inc_hl(); a.ld_hl_n(0x88); a.inc_hl(); a.ld_hl_n(0x08)
    a.label("no_boom")
    a.jp("duel_loop")

    # ---- Subroutines ----
    a.label("boom_sfx")
    a.ld_b(6); a.ld_c(12); a.call("ay_wr")
    a.ld_b(7); a.ld_c(0x37); a.call("ay_wr")
    a.ld_b(8); a.ld_c(14); a.call("ay_wr")
    a.ld_a(8); a.ld_mem_a(V_SFX)
    a.ret()

    a.label("draw_static_hud")
    a.ld_de("str_hdr"); a.ld_b(0); a.ld_c(0); a.call("blit_str")
    # Update NET 2P vs SOLO AI label
    a.ld_a_mem(V_P2HUM); a.or_a(); a.jr_z("dsh_solo")
    a.ld_de("str_2p"); a.jr("dsh_lbl")
    a.label("dsh_solo")
    a.ld_de("str_ai")
    a.label("dsh_lbl")
    a.ld_b(0); a.ld_c(13); a.call("blit_str")
    # Print scores P1 & P2 in inverse digits
    a.ld_a(0); a.call("row_ptr"); a.ld_de(4); a.add_hl_de()
    a.ld_a_mem(V_S1); a.ld_c(0x80); a.call("print_dec2")
    a.ld_a(0); a.call("row_ptr"); a.ld_de(27); a.add_hl_de()
    a.ld_a_mem(V_S2); a.ld_c(0x80); a.call("print_dec2")
    a.ld_de("str_bot"); a.ld_b(23); a.ld_c(0); a.call("blit_str")
    a.ret()

    a.label("draw_bunkers_stars")
    # 3 crisp ZX81 grey-stipple energy bunkers on row 11 & 12
    a.ld_de("str_bnk"); a.ld_b(11); a.ld_c(4);  a.call("blit_str")
    a.ld_de("str_bnk"); a.ld_b(11); a.ld_c(14); a.call("blit_str")
    a.ld_de("str_bnk"); a.ld_b(11); a.ld_c(24); a.call("blit_str")
    # Subtle stars
    a.ld_a(6);  a.call("row_ptr"); a.ld_de(7);  a.add_hl_de(); a.ld_hl_n(0x1B)
    a.ld_a(8);  a.call("row_ptr"); a.ld_de(22); a.add_hl_de(); a.ld_hl_n(0x17)
    a.ld_a(15); a.call("row_ptr"); a.ld_de(10); a.add_hl_de(); a.ld_hl_n(0x17)
    a.ld_a(17); a.call("row_ptr"); a.ld_de(26); a.add_hl_de(); a.ld_hl_n(0x1B)
    a.ret()

    a.label("erase_ship_p1")
    a.push_af(); a.ld_a(20); a.call("row_ptr"); a.pop_af()
    a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("ep1"); a.inc_h()
    a.label("ep1"); a.ld_hl_n(0); a.inc_hl(); a.ld_hl_n(0); a.inc_hl(); a.ld_hl_n(0)
    a.ld_de(31); a.add_hl_de(); a.ld_hl_n(0); a.inc_hl(); a.ld_hl_n(0); a.inc_hl(); a.ld_hl_n(0)
    a.ret()

    a.label("erase_ship_p2")
    a.push_af(); a.ld_a(2); a.call("row_ptr"); a.pop_af()
    a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("ep2"); a.inc_h()
    a.label("ep2"); a.ld_hl_n(0); a.inc_hl(); a.ld_hl_n(0); a.inc_hl(); a.ld_hl_n(0)
    a.ld_de(31); a.add_hl_de(); a.ld_hl_n(0); a.inc_hl(); a.ld_hl_n(0); a.inc_hl(); a.ld_hl_n(0)
    a.ret()

    a.label("draw_ships")
    # P1 bottom fighter (rows 20..21): crisp block wings + nose
    a.ld_a(20); a.call("row_ptr")
    a.ld_a_mem(V_P1X); a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("dp1a"); a.inc_h()
    a.label("dp1a"); a.ld_hl_n(0x83); a.inc_hl(); a.ld_hl_n(0x80); a.inc_hl(); a.ld_hl_n(0x83)
    a.ld_de(31); a.add_hl_de(); a.ld_hl_n(0x80); a.inc_hl(); a.ld_hl_n(0x88); a.inc_hl(); a.ld_hl_n(0x80)
    # P2 top fighter (rows 2..3): dark grey stipple + solid wings
    a.ld_a(2); a.call("row_ptr")
    a.ld_a_mem(V_P2X); a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("dp2a"); a.inc_h()
    a.label("dp2a"); a.ld_hl_n(0x80); a.inc_hl(); a.ld_hl_n(0x88); a.inc_hl(); a.ld_hl_n(0x80)
    a.ld_de(31); a.add_hl_de(); a.ld_hl_n(0x03); a.inc_hl(); a.ld_hl_n(0x80); a.inc_hl(); a.ld_hl_n(0x03)
    a.ret()

    a.label("erase_bullets")
    a.ld_a_mem(V_B1Y); a.or_a(); a.jr_z("eb2")
    a.call("row_ptr"); a.ld_a_mem(V_B1X); a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("eb1a"); a.inc_h()
    a.label("eb1a"); a.ld_hl_n(0x00)
    a.label("eb2")
    a.ld_a_mem(V_B2Y); a.or_a(); a.ret_z()
    a.call("row_ptr"); a.ld_a_mem(V_B2X); a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("eb2a"); a.inc_h()
    a.label("eb2a"); a.ld_hl_n(0x00)
    a.ret()

    a.label("draw_bullets")
    a.ld_a_mem(V_B1Y); a.or_a(); a.jr_z("db2")
    a.call("row_ptr"); a.ld_a_mem(V_B1X); a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("db1a"); a.inc_h()
    a.label("db1a"); a.ld_hl_n(0x80)
    a.label("db2")
    a.ld_a_mem(V_B2Y); a.or_a(); a.ret_z()
    a.call("row_ptr"); a.ld_a_mem(V_B2X); a.add_a_r("l"); a.ld_r_r("l", "a"); a.jr_nc("db2a"); a.inc_h()
    a.label("db2a"); a.ld_hl_n(0x88)
    a.ret()

    emit_common_helpers(a)

    a.label("str_hdr"); a.db(zx_str(" P1:00       SOLO AI    P2:00   ", inv=True), 0xFF)
    a.label("str_2p");  a.db(zx_str("NET 2P ", inv=True), 0xFF)
    a.label("str_ai");  a.db(zx_str("SOLO AI", inv=True), 0xFF)
    a.label("str_bnk"); a.db(0x08, 0x88, 0x88, 0x08, 0xFF)
    a.label("str_bot"); a.db(zx_str("   ZX81 STAR DUEL  L/R + A:FIRE ", inv=True), 0xFF)

    p = make_p_file(a.finalize())
    (DEF_DIR / "DUEL81.P").write_bytes(p)
    print(f"Wrote default/DUEL81.P ({len(p)} B)")


if __name__ == "__main__":
    emit_font_header()
    build_clean_rom()
    build_zxbasic_p()
    build_mazogs81_p()
    build_duel81_p()
