#!/usr/bin/env python3
"""
Generate UVIC20 Clean-Room Commodore VIC-20 Assets:
  1. vic20_os_gen.h:
       - vic20_font_7x8[2048]: 256-glyph crisp 7x8 1bpp PETSCII font (Upper/Gfx + Lower/Upper)
       - vic20_open_kernal[4096]: Clean-Room VIC-20 Open KERNAL + BASIC V2 ($F000-$FFFF)
           * Authentic Cyan-border / White-screen / Blue-text "**** CBM BASIC V2 ****" boot
           * Standard VIC-20 KERNAL jump table ($FF81..$FFF3) + 60 Hz VIA2 Timer 1 IRQ
           * A0CBM 8K cartridge autostart ($A000) + interactive PRINT/POKE/PEEK/SYS/DEMO/CLS/HELP
  2. default/VICINV.PRG: Native 6502 1P VIC Invaders (custom RAM charset $1C00 + 4-ch VIC-I sound!)
  3. default/VICTRON.PRG: Native 6502 2P VIC Lightcycles (Joy1 + User-Port Joy2 [NET2P] + VIC-I sound!)
"""
import pathlib
import struct

ROOT = pathlib.Path(__file__).resolve().parent.parent


class Asm6502:
    IMP = {
        "BRK": 0x00, "PHP": 0x08, "CLC": 0x18, "PLP": 0x28, "SEC": 0x38,
        "RTI": 0x40, "PHA": 0x48, "CLI": 0x58, "RTS": 0x60, "PLA": 0x68,
        "SEI": 0x78, "DEY": 0x88, "TXA": 0x8A, "TYA": 0x98, "TXS": 0x9A,
        "TAY": 0xA8, "TAX": 0xAA, "CLV": 0xB8, "TSX": 0xBA, "INY": 0xC8,
        "DEX": 0xCA, "CLD": 0xD8, "INX": 0xE8, "NOP": 0xEA, "SED": 0xF8,
    }
    ACC = {"ASL": 0x0A, "ROL": 0x2A, "LSR": 0x4A, "ROR": 0x6A}
    IMM = {
        "ORA": 0x09, "AND": 0x29, "EOR": 0x49, "ADC": 0x69,
        "LDA": 0xA9, "LDX": 0xA2, "LDY": 0xA0, "CMP": 0xC9,
        "CPX": 0xE0, "CPY": 0xC0, "SBC": 0xE9,
    }
    ZP = {
        "ORA": 0x05, "ASL": 0x06, "BIT": 0x24, "AND": 0x25, "ROL": 0x26,
        "EOR": 0x45, "LSR": 0x46, "ADC": 0x65, "ROR": 0x66, "STY": 0x84,
        "STA": 0x85, "STX": 0x86, "LDY": 0xA4, "LDA": 0xA5, "LDX": 0xA6,
        "CPY": 0xC4, "CMP": 0xC5, "DEC": 0xC6, "CPX": 0xE4, "SBC": 0xE5, "INC": 0xE6,
    }
    ZPX = {
        "ORA": 0x15, "ASL": 0x16, "AND": 0x35, "ROL": 0x36, "EOR": 0x55,
        "LSR": 0x56, "ADC": 0x75, "ROR": 0x76, "STY": 0x94, "STA": 0x95,
        "LDY": 0xB4, "LDA": 0xB5, "CMP": 0xD5, "DEC": 0xD6, "SBC": 0xF5, "INC": 0xF6,
    }
    ABS = {
        "ORA": 0x0D, "ASL": 0x0E, "JSR": 0x20, "BIT": 0x2C, "AND": 0x2D,
        "ROL": 0x2E, "JMP": 0x4C, "EOR": 0x4D, "LSR": 0x4E, "ADC": 0x6D,
        "ROR": 0x6E, "STY": 0x8C, "STA": 0x8D, "STX": 0x8E, "LDY": 0xAC,
        "LDA": 0xAD, "LDX": 0xAE, "CPY": 0xCC, "CMP": 0xCD, "DEC": 0xCE,
        "CPX": 0xEC, "SBC": 0xED, "INC": 0xEE,
    }
    ABSX = {
        "ORA": 0x1D, "ASL": 0x1E, "AND": 0x3D, "ROL": 0x3E, "EOR": 0x5D,
        "LSR": 0x5E, "ADC": 0x7D, "ROR": 0x7E, "STA": 0x9D, "LDY": 0xBC,
        "LDA": 0xBD, "CMP": 0xDD, "DEC": 0xDE, "SBC": 0xFD, "INC": 0xFE,
    }
    ABSY = {
        "ORA": 0x19, "AND": 0x39, "EOR": 0x59, "ADC": 0x79,
        "STA": 0x99, "LDA": 0xB9, "LDX": 0xBE, "CMP": 0xD9, "SBC": 0xF9,
    }
    INDY = {
        "ORA": 0x11, "AND": 0x31, "EOR": 0x51, "ADC": 0x71,
        "STA": 0x91, "LDA": 0xB1, "CMP": 0xD1, "SBC": 0xF1,
    }
    BRA = {
        "BPL": 0x10, "BMI": 0x30, "BVC": 0x50, "BVS": 0x70,
        "BCC": 0x90, "BCS": 0xB0, "BNE": 0xD0, "BEQ": 0xF0,
    }

    def __init__(self, org: int):
        self.org = org
        self.buf = bytearray()
        self.labels: dict[str, int] = {}
        self.fixups: list[tuple[int, str, str, int]] = []

    @property
    def pc(self) -> int:
        return self.org + len(self.buf)

    def label(self, name: str):
        assert name not in self.labels, f"Duplicate label: {name}"
        self.labels[name] = self.pc

    def pad_to(self, target_pc: int, fill: int = 0xEA):
        assert target_pc >= self.pc, f"pad_to overflow: pc=${self.pc:04X} > target=${target_pc:04X}"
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
                self.fixups.append((len(self.buf), "abs16", v, 0))
                self.buf.extend(b"\x00\x00")
            else:
                self.buf.extend(struct.pack("<H", v & 0xFFFF))

    def op(self, mnem: str, arg=None, mode: str = ""):
        m = mnem.upper()
        if arg is None and not mode:
            self.buf.append(self.IMP[m]); return
        if mode == "A":
            self.buf.append(self.ACC[m]); return
        if mode == "#":
            self.buf.append(self.IMM[m])
            if isinstance(arg, tuple):
                kind, lbl = arg
                self.fixups.append((len(self.buf), kind, lbl, 0))
                self.buf.append(0)
            else:
                self.buf.append(arg & 0xFF)
            return
        if m in self.BRA:
            self.buf.append(self.BRA[m])
            self.fixups.append((len(self.buf), "rel8", arg, self.pc + 1))
            self.buf.append(0)
            return
        if mode == "zp":
            self.buf.extend([self.ZP[m], arg & 0xFF]); return
        if mode == "zpx":
            self.buf.extend([self.ZPX[m], arg & 0xFF]); return
        if mode == "(zp),y":
            self.buf.extend([self.INDY[m], arg & 0xFF]); return
        if mode == "(abs)":
            assert m == "JMP"
            self.buf.append(0x6C); self._emit16(arg); return
        tbl = self.ABS if mode in ("", "abs") else self.ABSX if mode == "absx" else self.ABSY
        self.buf.append(tbl[m]); self._emit16(arg)

    def _emit16(self, arg):
        if isinstance(arg, str):
            self.fixups.append((len(self.buf), "abs16", arg, 0))
            self.buf.extend(b"\x00\x00")
        elif isinstance(arg, tuple):
            lbl, off = arg
            self.fixups.append((len(self.buf), "abs16", lbl, off))
            self.buf.extend(b"\x00\x00")
        else:
            self.buf.extend(struct.pack("<H", arg & 0xFFFF))

    def resolve(self) -> bytes:
        out = bytearray(self.buf)
        for pos, kind, lbl, extra in self.fixups:
            assert lbl in self.labels, f"Undefined label: {lbl}"
            val = self.labels[lbl] + extra
            if kind == "abs16":
                struct.pack_into("<H", out, pos, val & 0xFFFF)
            elif kind == "<":
                out[pos] = val & 0xFF
            elif kind == ">":
                out[pos] = (val >> 8) & 0xFF
            elif kind == "rel8":
                delta = self.labels[lbl] - extra
                assert -128 <= delta <= 127, f"Branch out of range to {lbl}: {delta}"
                out[pos] = delta & 0xFF
        return bytes(out)


# =============================================================================
# 1. Crisp 7x8 Bold PETSCII Font (256 glyphs * 8 B = 2048 B)
#    Built from font5x7.inc (widened cleanly to bold 6x7 in 7x8 cell) + PETSCII graphics!
# =============================================================================
def load_font5x7() -> list[list[int]]:
    txt = (ROOT / "font5x7.inc").read_text(encoding="utf-8")
    import re
    rows = []
    for m in re.finditer(r"\{\s*(0x[0-9A-Fa-f]+)\s*,\s*(0x[0-9A-Fa-f]+)\s*,\s*(0x[0-9A-Fa-f]+)\s*,\s*(0x[0-9A-Fa-f]+)\s*,\s*(0x[0-9A-Fa-f]+)\s*\}", txt):
        rows.append([int(m.group(i), 16) for i in range(1, 6)])
    assert len(rows) == 95
    return rows


def col5x7_to_row7x8(cols5: list[int]) -> list[int]:
    out = []
    for r in range(7):
        bits = 0
        for c in range(5):
            if (cols5[c] >> r) & 1:
                bits |= (0x80 >> c)
        # Slight Commodore-style bold right-thickening on 6-px width (bits 7..2)
        bits = (bits | (bits >> 1)) & 0xFC
        out.append(bits)
    out.append(0x00)
    return out


def build_petscii_font_7x8() -> bytes:
    f57 = load_font5x7()

    def glyph_ascii(ch: str) -> list[int]:
        ci = ord(ch) - 32
        if 0 <= ci < 95:
            return col5x7_to_row7x8(f57[ci])
        return [0] * 8

    sc_upper = "@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_ !\"#$%&'()*+,-./0123456789:;<=>?"
    sc_lower = "@abcdefghijklmnopqrstuvwxyz[\\]^_ !\"#$%&'()*+,-./0123456789:;<=>?"

    gfx = {
        64:  [0x00, 0x00, 0x00, 0xFE, 0xFE, 0x00, 0x00, 0x00],  # horiz line
        65:  [0x10, 0x38, 0x7C, 0xFE, 0xFE, 0x54, 0x38, 0x00],  # spade
        66:  [0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30],  # vert line
        77:  [0xC0, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x02, 0x00],  # diag \
        78:  [0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0x80, 0x00],  # diag /
        81:  [0x38, 0x7C, 0xFE, 0xFE, 0xFE, 0x7C, 0x38, 0x00],  # ball
        83:  [0x00, 0x6C, 0xFE, 0xFE, 0x7C, 0x38, 0x10, 0x00],  # heart
        86:  [0xAA, 0x54, 0xAA, 0x54, 0xAA, 0x54, 0xAA, 0x54],  # checker
        87:  [0x38, 0x6C, 0xC6, 0xC6, 0xC6, 0x6C, 0x38, 0x00],  # ring
        90:  [0x10, 0x38, 0x7C, 0xFE, 0x7C, 0x38, 0x10, 0x00],  # diamond
        91:  [0x30, 0x30, 0x30, 0xFE, 0xFE, 0x30, 0x30, 0x30],  # cross
        96:  [0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE],  # solid block
        97:  [0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0, 0xF0],  # left half
        98:  [0x00, 0x00, 0x00, 0x00, 0xFE, 0xFE, 0xFE, 0xFE],  # bottom half
        102: [0xAA, 0x54, 0xAA, 0x54, 0xAA, 0x54, 0xAA, 0x54],  # dither
    }

    out = bytearray()
    for sc in range(128):
        if sc < 64:
            out.extend(glyph_ascii(sc_upper[sc]))
        else:
            out.extend(gfx.get(sc, [0xFE, 0x82, 0x82, 0x82, 0x82, 0x82, 0xFE, 0x00]))
    for sc in range(128):
        if sc < 64:
            out.extend(glyph_ascii(sc_lower[sc]))
        elif 65 <= sc <= 90:
            out.extend(glyph_ascii(chr(ord("A") + (sc - 65))))
        else:
            out.extend(gfx.get(sc, [0xFE, 0x82, 0x82, 0x82, 0x82, 0x82, 0xFE, 0x00]))
    assert len(out) == 2048
    return bytes(out)


def ascii_to_sc(s: str) -> bytes:
    res = bytearray()
    for ch in s.upper():
        c = ord(ch)
        if 0x40 <= c <= 0x5F:
            res.append(c - 0x40)
        elif 0x20 <= c <= 0x3F:
            res.append(c)
        else:
            res.append(0x20)
    return bytes(res)


# =============================================================================
# 2. Clean-Room Open VIC-20 KERNAL + BASIC V2 (4 KiB at $F000-$FFFF)
# =============================================================================
def build_open_kernal() -> bytes:
    a = Asm6502(0xF000)

    # Zero-page VIC-20 KERNAL compatible locations:
    #   $A0-$A2: jiffy clock (24-bit)
    #   $C6:     keyboard buffer count
    #   $CC/$CD/$CE/$CF: cursor blink state
    #   $D1-$D2: current screen line pointer ($1E00 unexp, $1000 expanded!)
    #   $D3:     cursor col (0..21), $D6: cursor row (0..22)
    #   $F3-$F4: current color RAM pointer ($9600 unexp, $9400 expanded!)
    #   $0286:   current text color (6 = Blue)
    #   $0288:   screen base high byte ($1E or $10)
    #   $0289:   color base high byte ($96 or $94)
    #   $0277..$0280: 10-byte keyboard buffer
    #   $0314-$0315: IRQ vector

    a.label("RESET")
    a.op("SEI")
    a.op("CLD")
    a.op("LDX", 0xFF, "#")
    a.op("TXS")
    a.op("LDA", 0, "#")
    a.op("LDX", 0, "#")
    a.label("CLR_ZP")
    a.op("STA", 0x00, "zpx")
    a.op("INX"); a.op("BNE", "CLR_ZP")
    a.op("LDA", ("<", "IRQ_STD"), "#"); a.op("STA", 0x0314, "abs")
    a.op("LDA", (">", "IRQ_STD"), "#"); a.op("STA", 0x0315, "abs")
    a.op("JSR", "IOINIT", "abs")
    a.op("JSR", "CINT", "abs")

    # Check A0CBM cartridge autostart at $A004..$A008 (41 30 C3 C2 CD)
    a.op("LDX", 4, "#")
    a.label("CHK_CART")
    a.op("LDA", 0xA004, "absx")
    a.op("CMP", "SIG_A0CBM", "absx")
    a.op("BNE", "NO_CART")
    a.op("DEX"); a.op("BPL", "CHK_CART")
    a.op("CLI")
    a.op("JMP", 0xA000, "(abs)")

    a.label("NO_CART")
    a.op("LDA", ("<", "STR_BANNER"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_BANNER"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "PRINT_STR", "abs")
    # Print free bytes according to $9F01 (0=3583 unexp, 1=28159 +24K)
    a.op("LDA", 0x9F01, "abs"); a.op("BNE", "PR_EXP")
    a.op("LDA", ("<", "STR_3583"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_3583"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JMP", "PR_FREE", "abs")
    a.label("PR_EXP")
    a.op("LDA", ("<", "STR_28K"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_28K"), "#"); a.op("STA", 0xFB, "zp")
    a.label("PR_FREE")
    a.op("JSR", "PRINT_STR", "abs")
    a.op("CLI")

    a.label("READY_PROMPT")
    a.op("LDA", ("<", "STR_READY"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_READY"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "PRINT_STR", "abs")

    a.label("REPL_LOOP")
    a.op("LDA", 0, "#"); a.op("STA", 0xFE, "zp")
    a.label("GET_LINE")
    a.op("JSR", "GETIN", "abs")
    a.op("CMP", 0, "#"); a.op("BEQ", "GET_LINE")
    a.op("CMP", 0x0D, "#"); a.op("BEQ", "GOT_ENTER")
    a.op("CMP", 0x14, "#"); a.op("BEQ", "GOT_DEL")
    a.op("CMP", 0x08, "#"); a.op("BEQ", "GOT_DEL")
    a.op("CMP", 0x20, "#"); a.op("BCC", "GET_LINE")
    a.op("LDX", 0xFE, "zp"); a.op("CPX", 21, "#"); a.op("BCS", "GET_LINE")
    a.op("CMP", 0x61, "#"); a.op("BCC", "NO_UP")
    a.op("CMP", 0x7B, "#"); a.op("BCS", "NO_UP")
    a.op("SEC"); a.op("SBC", 0x20, "#")
    a.label("NO_UP")
    a.op("STA", 0x0200, "absx")
    a.op("INC", 0xFE, "zp")
    a.op("JSR", "CHROUT", "abs")
    a.op("JMP", "GET_LINE", "abs")

    a.label("GOT_DEL")
    a.op("LDX", 0xFE, "zp"); a.op("BEQ", "GET_LINE")
    a.op("DEC", 0xFE, "zp")
    a.op("LDA", 0x14, "#"); a.op("JSR", "CHROUT", "abs")
    a.op("JMP", "GET_LINE", "abs")

    a.label("GOT_ENTER")
    a.op("LDX", 0xFE, "zp")
    a.op("LDA", 0, "#"); a.op("STA", 0x0200, "absx")
    a.op("LDA", 0x0D, "#"); a.op("JSR", "CHROUT", "abs")
    a.op("LDX", 0xFE, "zp"); a.op("BEQ", "REPL_LOOP")

    # Command dispatch: HELP, CLS, DEMO, PRINT/?, POKE, SYS
    a.op("LDA", 0x0200, "abs"); a.op("CMP", ord("H"), "#"); a.op("BNE", "CHK_CLS")
    a.op("LDA", ("<", "STR_HELP"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_HELP"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "PRINT_STR", "abs")
    a.op("JMP", "READY_PROMPT", "abs")

    a.label("CHK_CLS")
    a.op("LDA", 0x0200, "abs"); a.op("CMP", ord("C"), "#"); a.op("BNE", "CHK_DEMO")
    a.op("LDA", 0x0201, "abs"); a.op("CMP", ord("L"), "#"); a.op("BNE", "CHK_DEMO")
    a.op("JSR", "CLS_SCR", "abs")
    a.op("JMP", "READY_PROMPT", "abs")

    a.label("CHK_DEMO")
    a.op("LDA", 0x0200, "abs"); a.op("CMP", ord("D"), "#"); a.op("BNE", "CHK_PRINT")
    a.op("LDA", 0x0201, "abs"); a.op("CMP", ord("E"), "#"); a.op("BNE", "CHK_PRINT")
    a.op("JSR", "RUN_DEMO", "abs")
    a.op("JMP", "READY_PROMPT", "abs")

    a.label("CHK_PRINT")
    a.op("LDA", 0x0200, "abs")
    a.op("CMP", ord("?"), "#"); a.op("BEQ", "DO_PQ")
    a.op("CMP", ord("P"), "#"); a.op("BNE", "CHK_SYS")
    a.op("LDA", 0x0201, "abs"); a.op("CMP", ord("R"), "#"); a.op("BEQ", "DO_PF")
    a.op("CMP", ord("O"), "#"); a.op("BEQ", "DO_POKE")
    a.op("JMP", "SYNTAX_ERR", "abs")

    a.label("DO_PQ")
    a.op("LDX", 1, "#"); a.op("JMP", "PR_ARG", "abs")
    a.label("DO_PF")
    a.op("LDX", 5, "#")
    a.label("PR_ARG")
    a.op("JSR", "SKIP_SP", "abs")
    a.op("LDA", 0x0200, "absx")
    a.op("CMP", ord('"'), "#"); a.op("BNE", "PR_NUM")
    a.op("INX")
    a.label("PR_SLP")
    a.op("LDA", 0x0200, "absx"); a.op("BEQ", "PR_END")
    a.op("CMP", ord('"'), "#"); a.op("BEQ", "PR_END")
    a.op("JSR", "CHROUT", "abs"); a.op("INX"); a.op("JMP", "PR_SLP", "abs")
    a.label("PR_NUM")
    a.op("CMP", ord("P"), "#"); a.op("BNE", "PR_DEC")
    a.op("INX"); a.op("INX"); a.op("INX"); a.op("INX")
    a.op("JSR", "SKIP_SEP", "abs"); a.op("JSR", "PARSE_DEC", "abs")
    a.op("LDY", 0, "#"); a.op("LDA", 0xFC, "(zp),y"); a.op("STA", 0xFC, "zp")
    a.op("LDA", 0, "#"); a.op("STA", 0xFD, "zp")
    a.op("JSR", "PRINT_U16", "abs"); a.op("JMP", "PR_END", "abs")
    a.label("PR_DEC")
    a.op("JSR", "PARSE_DEC", "abs"); a.op("JSR", "PRINT_U16", "abs")
    a.label("PR_END")
    a.op("LDA", 0x0D, "#"); a.op("JSR", "CHROUT", "abs")
    a.op("JMP", "READY_PROMPT", "abs")

    a.label("DO_POKE")
    a.op("LDX", 4, "#"); a.op("JSR", "PARSE_DEC", "abs")
    a.op("LDA", 0xFC, "zp"); a.op("STA", 0xFA, "zp")
    a.op("LDA", 0xFD, "zp"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "SKIP_SEP", "abs"); a.op("JSR", "PARSE_DEC", "abs")
    a.op("LDA", 0xFC, "zp"); a.op("LDY", 0, "#"); a.op("STA", 0xFA, "(zp),y")
    a.op("JMP", "READY_PROMPT", "abs")

    a.label("CHK_SYS")
    a.op("LDA", 0x0200, "abs"); a.op("CMP", ord("S"), "#"); a.op("BNE", "SYNTAX_ERR")
    a.op("LDA", 0x0201, "abs"); a.op("CMP", ord("Y"), "#"); a.op("BNE", "SYNTAX_ERR")
    a.op("LDX", 3, "#"); a.op("JSR", "PARSE_DEC", "abs")
    a.op("JSR", "CALL_FC", "abs"); a.op("JMP", "READY_PROMPT", "abs")
    a.label("CALL_FC"); a.op("JMP", 0x00FC, "(abs)")

    a.label("SYNTAX_ERR")
    a.op("LDA", ("<", "STR_ERR"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_ERR"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "PRINT_STR", "abs"); a.op("JMP", "READY_PROMPT", "abs")

    # Helpers
    a.label("SKIP_SP")
    a.op("LDA", 0x0200, "absx"); a.op("CMP", ord(" "), "#"); a.op("BNE", "SK_D")
    a.op("INX"); a.op("JMP", "SKIP_SP", "abs")
    a.label("SK_D"); a.op("RTS")

    a.label("SKIP_SEP")
    a.op("LDA", 0x0200, "absx")
    a.op("CMP", ord(" "), "#"); a.op("BEQ", "SKS_N")
    a.op("CMP", ord(","), "#"); a.op("BEQ", "SKS_N")
    a.op("CMP", ord("("), "#"); a.op("BEQ", "SKS_N")
    a.op("RTS")
    a.label("SKS_N"); a.op("INX"); a.op("JMP", "SKIP_SEP", "abs")

    a.label("PARSE_DEC")
    a.op("JSR", "SKIP_SP", "abs")
    a.op("LDA", 0, "#"); a.op("STA", 0xFC, "zp"); a.op("STA", 0xFD, "zp")
    a.label("PD_LP")
    a.op("LDA", 0x0200, "absx")
    a.op("CMP", ord("0"), "#"); a.op("BCC", "PD_D")
    a.op("CMP", ord("9") + 1, "#"); a.op("BCS", "PD_D")
    a.op("SEC"); a.op("SBC", ord("0"), "#"); a.op("PHA")
    a.op("LDA", 0xFC, "zp"); a.op("STA", 0xF8, "zp")
    a.op("LDA", 0xFD, "zp"); a.op("STA", 0xF9, "zp")
    a.op("ASL", 0xFC, "zp"); a.op("ROL", 0xFD, "zp")
    a.op("ASL", 0xFC, "zp"); a.op("ROL", 0xFD, "zp")
    a.op("CLC")
    a.op("LDA", 0xFC, "zp"); a.op("ADC", 0xF8, "zp"); a.op("STA", 0xFC, "zp")
    a.op("LDA", 0xFD, "zp"); a.op("ADC", 0xF9, "zp"); a.op("STA", 0xFD, "zp")
    a.op("ASL", 0xFC, "zp"); a.op("ROL", 0xFD, "zp")
    a.op("PLA"); a.op("CLC"); a.op("ADC", 0xFC, "zp"); a.op("STA", 0xFC, "zp")
    a.op("BCC", "PD_NC"); a.op("INC", 0xFD, "zp")
    a.label("PD_NC"); a.op("INX"); a.op("JMP", "PD_LP", "abs")
    a.label("PD_D"); a.op("RTS")

    a.label("PRINT_U16")
    a.op("LDA", 0, "#"); a.op("STA", 0xF7, "zp")
    a.op("LDY", 0, "#")
    a.label("PU_DIG")
    a.op("LDA", 0, "#"); a.op("STA", 0xF8, "zp")
    a.label("PU_SUB")
    a.op("SEC")
    a.op("LDA", 0xFC, "zp"); a.op("SBC", "POW10_LO", "absy"); a.op("STA", 0xF9, "zp")
    a.op("LDA", 0xFD, "zp"); a.op("SBC", "POW10_HI", "absy")
    a.op("BCC", "PU_EM")
    a.op("STA", 0xFD, "zp"); a.op("LDA", 0xF9, "zp"); a.op("STA", 0xFC, "zp")
    a.op("INC", 0xF8, "zp"); a.op("JMP", "PU_SUB", "abs")
    a.label("PU_EM")
    a.op("LDA", 0xF8, "zp"); a.op("BNE", "PU_O")
    a.op("CPY", 4, "#"); a.op("BEQ", "PU_O")
    a.op("LDX", 0xF7, "zp"); a.op("BEQ", "PU_NX")
    a.label("PU_O")
    a.op("INC", 0xF7, "zp")
    a.op("TYA"); a.op("PHA")
    a.op("LDA", 0xF8, "zp"); a.op("CLC"); a.op("ADC", ord("0"), "#")
    a.op("JSR", "CHROUT", "abs")
    a.op("PLA"); a.op("TAY")
    a.label("PU_NX"); a.op("INY"); a.op("CPY", 5, "#"); a.op("BNE", "PU_DIG")
    a.op("RTS")
    a.label("POW10_LO"); a.db(10000 & 0xFF, 1000 & 0xFF, 100, 10, 1)
    a.label("POW10_HI"); a.db(10000 >> 8, 1000 >> 8, 0, 0, 0)

    # --- Built-in DEMO: 22x23 Rainbow PETSCII Wave + 4-Ch VIC-I Chiptune ---
    a.label("RUN_DEMO")
    a.op("JSR", "CLS_SCR", "abs")
    a.op("LDA", 0x08, "#"); a.op("STA", 0x900F, "abs")  # Black bg, Black border
    a.op("LDA", 0x0F, "#"); a.op("STA", 0x900E, "abs")  # Max volume
    a.op("LDA", 1, "#"); a.op("STA", 0x0286, "abs")
    a.op("LDA", ("<", "STR_DEMO"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_DEMO"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "PRINT_STR", "abs")
    a.op("LDA", 0, "#"); a.op("STA", 0xFF, "zp")
    a.label("DM_LP")
    a.op("LDA", 0xA2, "zp")
    a.label("DM_W"); a.op("CMP", 0xA2, "zp"); a.op("BEQ", "DM_W")
    a.op("INC", 0xFF, "zp")
    # Paint cycling rainbow diamond/block wave across rows 4..20
    a.op("LDA", 4, "#"); a.op("STA", 0xD6, "zp")
    a.label("DM_ROW")
    a.op("JSR", "SYNC_ROW_PTR", "abs")
    a.op("LDY", 0, "#")
    a.label("DM_COL")
    a.op("TYA"); a.op("CLC"); a.op("ADC", 0xD6, "zp"); a.op("ADC", 0xFF, "zp")
    a.op("AND", 7, "#"); a.op("TAX")
    a.op("LDA", "DM_CH", "absx"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", "DM_CL", "absx"); a.op("STA", 0xF3, "(zp),y")
    a.op("INY"); a.op("CPY", 22, "#"); a.op("BNE", "DM_COL")
    a.op("INC", 0xD6, "zp"); a.op("LDA", 0xD6, "zp"); a.op("CMP", 21, "#"); a.op("BNE", "DM_ROW")
    # Cycle border color slowly & play 4-ch VIC-I melody every 8 frames
    a.op("LDA", 0xFF, "zp"); a.op("LSR", None, "A"); a.op("LSR", None, "A"); a.op("LSR", None, "A")
    a.op("AND", 7, "#"); a.op("TAX")
    a.op("ORA", 0x08, "#"); a.op("STA", 0x900F, "abs")
    a.op("LDA", "VIC_BASS", "absx"); a.op("STA", 0x900A, "abs")
    a.op("LDA", "VIC_ALTO", "absx"); a.op("STA", 0x900B, "abs")
    a.op("LDA", "VIC_SOP", "absx");  a.op("STA", 0x900C, "abs")
    # Exit on any key or Joy1 Fire ($9111 bit 5 == 0)
    a.op("JSR", "GETIN", "abs"); a.op("BNE", "DM_EX")
    a.op("LDA", 0x9111, "abs"); a.op("AND", 0x20, "#"); a.op("BEQ", "DM_EX")
    a.op("JMP", "DM_LP", "abs")
    a.label("DM_EX")
    a.op("LDA", 0, "#")
    a.op("STA", 0x900A, "abs"); a.op("STA", 0x900B, "abs")
    a.op("STA", 0x900C, "abs"); a.op("STA", 0x900D, "abs")
    a.op("JSR", "CINT", "abs"); a.op("RTS")

    # --- Standard VIC-20 KERNAL Subroutines ---
    a.label("IOINIT")
    a.op("LDA", 0xFF, "#"); a.op("STA", 0x9122, "abs")  # VIA2 DDRB
    a.op("LDA", 0x00, "#"); a.op("STA", 0x9123, "abs")  # VIA2 DDRA
    a.op("LDA", 0xC0, "#"); a.op("STA", 0x912E, "abs")  # VIA2 IER T1
    a.op("RTS")

    a.label("CINT")
    a.op("LDA", 0x9F01, "abs"); a.op("BNE", "CINT_EXP")
    a.op("LDA", 0x96, "#"); a.op("STA", 0x9002, "abs")
    a.op("LDA", 0xF0, "#"); a.op("STA", 0x9005, "abs")
    a.op("LDA", 0x1E, "#"); a.op("STA", 0x0288, "abs")
    a.op("LDA", 0x96, "#"); a.op("STA", 0x0289, "abs")
    a.op("JMP", "CINT_CMN", "abs")
    a.label("CINT_EXP")
    a.op("LDA", 0x16, "#"); a.op("STA", 0x9002, "abs")
    a.op("LDA", 0xC0, "#"); a.op("STA", 0x9005, "abs")
    a.op("LDA", 0x10, "#"); a.op("STA", 0x0288, "abs")
    a.op("LDA", 0x94, "#"); a.op("STA", 0x0289, "abs")
    a.label("CINT_CMN")
    a.op("LDA", 0x2E, "#"); a.op("STA", 0x9003, "abs")
    a.op("LDA", 0x1B, "#"); a.op("STA", 0x900F, "abs")  # White bg, Cyan border!
    a.op("LDA", 6, "#");    a.op("STA", 0x0286, "abs")  # Blue text!
    a.op("JMP", "CLS_SCR", "abs")

    a.label("CLS_SCR")
    a.op("LDA", 0, "#"); a.op("STA", 0xD1, "zp"); a.op("STA", 0xF3, "zp")
    a.op("LDA", 0x0288, "abs"); a.op("STA", 0xD2, "zp")
    a.op("LDA", 0x0289, "abs"); a.op("STA", 0xF4, "zp")
    a.op("LDX", 2, "#")  # 2 * 256 = 512 bytes (> 22*23=506)
    a.label("CLS_PG")
    a.op("LDY", 0, "#")
    a.label("CLS_B")
    a.op("LDA", 0x20, "#"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 0x0286, "abs"); a.op("STA", 0xF3, "(zp),y")
    a.op("INY"); a.op("BNE", "CLS_B")
    a.op("INC", 0xD2, "zp"); a.op("INC", 0xF4, "zp")
    a.op("DEX"); a.op("BNE", "CLS_PG")
    a.op("LDA", 0, "#"); a.op("STA", 0xD3, "zp"); a.op("STA", 0xD6, "zp")
    a.op("STA", 0xCF, "zp"); a.op("STA", 0xCC, "zp")
    a.op("LDA", 0x20, "#"); a.op("STA", 0xCE, "zp")
    a.op("JSR", "SYNC_ROW_PTR", "abs")
    a.op("RTS")

    a.label("SYNC_ROW_PTR")
    a.op("LDX", 0xD6, "zp")
    a.op("LDA", "VROW_LO", "absx"); a.op("STA", 0xD1, "zp"); a.op("STA", 0xF3, "zp")
    a.op("LDA", "VROW_HI", "absx"); a.op("CLC"); a.op("ADC", 0x0288, "abs"); a.op("STA", 0xD2, "zp")
    a.op("LDA", "VROW_HI", "absx"); a.op("CLC"); a.op("ADC", 0x0289, "abs"); a.op("STA", 0xF4, "zp")
    a.op("RTS")

    a.label("HIDE_CUR")
    a.op("LDA", 0xCF, "zp"); a.op("BEQ", "HC_D")
    a.op("LDY", 0xD3, "zp"); a.op("LDA", 0xCE, "zp"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 0, "#"); a.op("STA", 0xCF, "zp")
    a.label("HC_D"); a.op("RTS")

    a.label("CHROUT")
    a.op("STA", 0xF6, "zp")
    a.op("TXA"); a.op("PHA"); a.op("TYA"); a.op("PHA")
    a.op("JSR", "HIDE_CUR", "abs")
    a.op("LDA", 0xF6, "zp")
    a.op("CMP", 0x0D, "#"); a.op("BEQ", "CO_CR")
    a.op("CMP", 0x93, "#"); a.op("BEQ", "CO_CL")
    a.op("CMP", 0x14, "#"); a.op("BEQ", "CO_DL")
    a.op("CMP", 0x20, "#"); a.op("BCC", "CO_EN")
    a.op("CMP", 0x60, "#"); a.op("BCC", "CO_S1"); a.op("AND", 0x5F, "#")
    a.label("CO_S1")
    a.op("CMP", 0x40, "#"); a.op("BCC", "CO_PT"); a.op("SEC"); a.op("SBC", 0x40, "#")
    a.label("CO_PT")
    a.op("LDY", 0xD3, "zp"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 0x0286, "abs"); a.op("STA", 0xF3, "(zp),y")
    a.op("INC", 0xD3, "zp"); a.op("LDA", 0xD3, "zp"); a.op("CMP", 22, "#"); a.op("BCC", "CO_EN")
    a.label("CO_CR")
    a.op("LDA", 0, "#"); a.op("STA", 0xD3, "zp")
    a.op("INC", 0xD6, "zp"); a.op("LDA", 0xD6, "zp"); a.op("CMP", 23, "#"); a.op("BCC", "CO_SY")
    a.op("LDA", 22, "#"); a.op("STA", 0xD6, "zp"); a.op("JSR", "SCROLL_UP", "abs")
    a.label("CO_SY"); a.op("JSR", "SYNC_ROW_PTR", "abs"); a.op("JMP", "CO_EN", "abs")
    a.label("CO_CL"); a.op("JSR", "CLS_SCR", "abs"); a.op("JMP", "CO_EN", "abs")
    a.label("CO_DL")
    a.op("LDA", 0xD3, "zp"); a.op("BEQ", "CO_EN")
    a.op("DEC", 0xD3, "zp"); a.op("LDY", 0xD3, "zp")
    a.op("LDA", 0x20, "#"); a.op("STA", 0xD1, "(zp),y")
    a.label("CO_EN")
    a.op("PLA"); a.op("TAY"); a.op("PLA"); a.op("TAX"); a.op("LDA", 0xF6, "zp"); a.op("RTS")

    a.label("SCROLL_UP")
    a.op("LDX", 0, "#")
    a.label("SCR_R")
    a.op("LDA", "VROW_LO", "absx"); a.op("STA", 0xD1, "zp"); a.op("STA", 0xF3, "zp")
    a.op("LDA", "VROW_HI", "absx"); a.op("CLC"); a.op("ADC", 0x0288, "abs"); a.op("STA", 0xD2, "zp")
    a.op("LDA", "VROW_HI", "absx"); a.op("CLC"); a.op("ADC", 0x0289, "abs"); a.op("STA", 0xF4, "zp")
    a.op("LDA", ("VROW_LO", 1), "absx"); a.op("STA", 0xF8, "zp"); a.op("STA", 0xFA, "zp")
    a.op("LDA", ("VROW_HI", 1), "absx"); a.op("CLC"); a.op("ADC", 0x0288, "abs"); a.op("STA", 0xF9, "zp")
    a.op("LDA", ("VROW_HI", 1), "absx"); a.op("CLC"); a.op("ADC", 0x0289, "abs"); a.op("STA", 0xFB, "zp")
    a.op("LDY", 21, "#")
    a.label("SCR_C")
    a.op("LDA", 0xF8, "(zp),y"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 0xFA, "(zp),y"); a.op("STA", 0xF3, "(zp),y")
    a.op("DEY"); a.op("BPL", "SCR_C")
    a.op("INX"); a.op("CPX", 22, "#"); a.op("BNE", "SCR_R")
    a.op("LDA", 22, "#"); a.op("STA", 0xD6, "zp"); a.op("JSR", "SYNC_ROW_PTR", "abs")
    a.op("LDY", 21, "#")
    a.label("SCR_B")
    a.op("LDA", 0x20, "#"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 0x0286, "abs"); a.op("STA", 0xF3, "(zp),y")
    a.op("DEY"); a.op("BPL", "SCR_B")
    a.op("RTS")

    a.label("PRINT_STR")
    a.op("LDY", 0, "#")
    a.label("PS_LP")
    a.op("LDA", 0xFA, "(zp),y"); a.op("BEQ", "PS_D")
    a.op("JSR", "CHROUT", "abs"); a.op("INY"); a.op("BNE", "PS_LP")
    a.label("PS_D"); a.op("RTS")

    a.label("GETIN")
    a.op("LDA", 0xC6, "zp"); a.op("BEQ", "GI_N")
    a.op("SEI"); a.op("LDA", 0x0277, "abs"); a.op("PHA")
    a.op("LDX", 0, "#")
    a.label("GI_SH"); a.op("LDA", 0x0278, "absx"); a.op("STA", 0x0277, "absx")
    a.op("INX"); a.op("CPX", 9, "#"); a.op("BNE", "GI_SH")
    a.op("DEC", 0xC6, "zp"); a.op("CLI"); a.op("PLA"); a.op("CLC"); a.op("RTS")
    a.label("GI_N"); a.op("LDA", 0, "#"); a.op("CLC"); a.op("RTS")

    a.label("SCNKEY")
    a.op("LDA", 0x9F00, "abs"); a.op("BEQ", "SK_D2")
    a.op("LDX", 0xC6, "zp"); a.op("CPX", 10, "#"); a.op("BCS", "SK_D2")
    a.op("STA", 0x0277, "absx"); a.op("INC", 0xC6, "zp")
    a.label("SK_D2"); a.op("RTS")

    a.label("UDTIM")
    a.op("INC", 0xA2, "zp"); a.op("BNE", "UT_D")
    a.op("INC", 0xA1, "zp"); a.op("BNE", "UT_D")
    a.op("INC", 0xA0, "zp")
    a.label("UT_D"); a.op("RTS")
    a.label("RDTIM"); a.op("LDA", 0xA2, "zp"); a.op("LDX", 0xA1, "zp"); a.op("LDY", 0xA0, "zp"); a.op("RTS")
    a.label("SETTIM"); a.op("STA", 0xA2, "zp"); a.op("STX", 0xA1, "zp"); a.op("STY", 0xA0, "zp"); a.op("RTS")
    a.label("PLOT")
    a.op("BCS", "PL_G"); a.op("STX", 0xD6, "zp"); a.op("STY", 0xD3, "zp"); a.op("JSR", "SYNC_ROW_PTR", "abs"); a.op("RTS")
    a.label("PL_G"); a.op("LDX", 0xD6, "zp"); a.op("LDY", 0xD3, "zp"); a.op("RTS")
    a.label("STOP_KEY"); a.op("LDA", 1, "#"); a.op("RTS")
    a.label("NOOP_RTS"); a.op("CLC"); a.op("RTS")

    a.label("IRQ_VEC")
    a.op("PHA"); a.op("TXA"); a.op("PHA"); a.op("TYA"); a.op("PHA")
    a.op("JMP", 0x0314, "(abs)")

    a.label("IRQ_STD")
    a.op("JSR", "UDTIM", "abs"); a.op("JSR", "SCNKEY", "abs")
    a.op("LDA", 0xCC, "zp"); a.op("BNE", "IRQ_ACK")
    a.op("DEC", 0xCD, "zp"); a.op("BPL", "IRQ_ACK")
    a.op("LDA", 20, "#"); a.op("STA", 0xCD, "zp")
    a.op("LDY", 0xD3, "zp")
    a.op("LDA", 0xCF, "zp"); a.op("BNE", "CUR_OFF")
    a.op("LDA", 0xD1, "(zp),y"); a.op("STA", 0xCE, "zp")
    a.op("EOR", 0x80, "#"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 1, "#"); a.op("STA", 0xCF, "zp"); a.op("JMP", "IRQ_ACK", "abs")
    a.label("CUR_OFF")
    a.op("LDA", 0xCE, "zp"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 0, "#"); a.op("STA", 0xCF, "zp")
    a.label("IRQ_ACK")
    a.op("LDA", 0x9124, "abs")  # Ack VIA2 Timer 1 IRQ
    a.op("PLA"); a.op("TAY"); a.op("PLA"); a.op("TAX"); a.op("PLA"); a.op("RTI")
    a.label("NMI_VEC"); a.op("RTI")

    # Tables & Strings
    a.label("SIG_A0CBM"); a.db(0x41, 0x30, 0xC3, 0xC2, 0xCD)
    a.label("VROW_LO"); a.db(*[(r * 22) & 0xFF for r in range(24)])
    a.label("VROW_HI"); a.db(*[(r * 22) >> 8 for r in range(24)])
    a.label("DM_CH"); a.db(81, 90, 83, 96, 86, 87, 91, 96)
    a.label("DM_CL"); a.db(2, 7, 5, 3, 4, 6, 1, 7)
    a.label("VIC_BASS"); a.db(195, 195, 207, 207, 215, 215, 207, 195)
    a.label("VIC_ALTO"); a.db(225, 232, 235, 238, 240, 238, 235, 232)
    a.label("VIC_SOP");  a.db(225, 235, 240, 243, 245, 243, 240, 235)
    a.label("STR_BANNER"); a.db("\r**** CBM BASIC V2 ****\r\r", 0)
    a.label("STR_3583");   a.db(" 3583 BYTES FREE\r\r", 0)
    a.label("STR_28K");    a.db(" 28159 BYTES FREE\r\r", 0)
    a.label("STR_READY");  a.db("READY.\r", 0)
    a.label("STR_HELP");   a.db("DEMO PRINT POKE PEEK\rSYS CLS HELP SEL:MENU\r", 0)
    a.label("STR_DEMO");   a.db("  VIC-20 4-CH DEMO!\r PRESS KEY/FIRE EXIT\r", 0)
    a.label("STR_ERR");    a.db("?SYNTAX ERROR\r", 0)

    jt = [
        (0xFF81, "CINT"), (0xFF84, "IOINIT"), (0xFF87, "NOOP_RTS"), (0xFF8A, "NOOP_RTS"),
        (0xFF9F, "SCNKEY"), (0xFFBA, "NOOP_RTS"), (0xFFBD, "NOOP_RTS"), (0xFFD2, "CHROUT"),
        (0xFFDB, "SETTIM"), (0xFFDE, "RDTIM"), (0xFFE1, "STOP_KEY"), (0xFFE4, "GETIN"),
        (0xFFEA, "UDTIM"), (0xFFF0, "PLOT"),
    ]
    for addr, tgt in jt:
        a.pad_to(addr); a.op("JMP", tgt, "abs")
    a.pad_to(0xFFFA)
    a.dw("NMI_VEC", "RESET", "IRQ_VEC")
    rom = a.resolve()
    assert len(rom) == 4096
    return rom


def make_vic_prg_stub(load_addr: int, entry_addr: int) -> bytes:
    s = str(entry_addr).encode("ascii")
    next_addr = load_addr + 2 + 2 + 1 + len(s) + 1
    body = struct.pack("<HHB", next_addr, 10, 0x9E) + s + b"\x00\x00\x00"
    assert load_addr + len(body) == entry_addr
    return body


# =============================================================================
# 3. Bundled Game 1: VICINV.PRG (1P VIC Invaders — Unexpanded $1001, 4-ch VIC Sound!)
# =============================================================================
def build_vicinv_prg() -> bytes:
    # Unexpanded VIC-20 ($1001 BASIC "10 SYS 4109" -> $100D ML, Screen=$1E00, Color=$9600!)
    stub = make_vic_prg_stub(0x1001, 0x100D)
    a = Asm6502(0x100D)

    PX, BX, BY, EBX, EBY = 0x20, 0x21, 0x22, 0x23, 0x24
    SCORE, LIVES, FRAME, FL, SFX = 0x25, 0x26, 0x27, 0x28, 0x29
    ADIR, AX, AY, STEP_N = 0x2A, 0x2B, 0x2C, 0x2D
    # 18 invader alive flags at $30..$41 (3 rows x 6 cols)
    ALIVE = 0x30

    a.label("START")
    a.op("SEI")
    a.op("LDA", 0x96, "#"); a.op("STA", 0x9002, "abs")  # 22 cols, $1E00/$9600
    a.op("LDA", 0x2E, "#"); a.op("STA", 0x9003, "abs")  # 23 rows
    a.op("LDA", 0xF0, "#"); a.op("STA", 0x9005, "abs")  # Screen=$1E00, CharROM=$8000
    a.op("LDA", 0x08, "#"); a.op("STA", 0x900F, "abs")  # Black bg & border
    a.op("LDA", 0x0F, "#"); a.op("STA", 0x900E, "abs")  # Max volume

    a.label("NEW_GAME")
    a.op("LDA", 10, "#"); a.op("STA", PX, "zp")
    a.op("LDA", 0, "#")
    a.op("STA", BX, "zp"); a.op("STA", BY, "zp")
    a.op("STA", EBX, "zp"); a.op("STA", EBY, "zp")
    a.op("STA", SCORE, "zp"); a.op("STA", FRAME, "zp"); a.op("STA", FL, "zp")
    a.op("STA", SFX, "zp"); a.op("STA", STEP_N, "zp")
    a.op("LDA", 3, "#"); a.op("STA", LIVES, "zp")

    a.label("NEW_WAVE")
    a.op("LDA", 2, "#"); a.op("STA", AX, "zp")
    a.op("LDA", 3, "#"); a.op("STA", AY, "zp")
    a.op("LDA", 1, "#"); a.op("STA", ADIR, "zp")
    a.op("LDX", 17, "#")
    a.op("LDA", 1, "#")
    a.label("AL_INIT")
    a.op("STA", ALIVE, "zpx"); a.op("DEX"); a.op("BPL", "AL_INIT")

    a.label("MAIN_LP")
    # Wait raster wrap ($9004 >= 120 then < 120)
    a.label("WV1"); a.op("LDA", 0x9004, "abs"); a.op("CMP", 120, "#"); a.op("BCC", "WV1")
    a.label("WV2"); a.op("LDA", 0x9004, "abs"); a.op("CMP", 120, "#"); a.op("BCS", "WV2")
    a.op("INC", FRAME, "zp")

    # Border flash decay
    a.op("LDA", FL, "zp"); a.op("BEQ", "NOFL")
    a.op("DEC", FL, "zp")
    a.op("LDA", FL, "zp"); a.op("ORA", 0x08, "#"); a.op("STA", 0x900F, "abs")
    a.label("NOFL")
    a.op("LDA", SFX, "zp"); a.op("BEQ", "READ_J")
    a.op("DEC", SFX, "zp"); a.op("BNE", "READ_J")
    a.op("LDA", 0, "#"); a.op("STA", 0x900C, "abs"); a.op("STA", 0x900D, "abs")

    # Read authentic VIC-20 Joystick (VIA1 PA4=Left, PA5=Fire; VIA2 PB7=Right)
    a.label("READ_J")
    a.op("LDA", FRAME, "zp"); a.op("AND", 1, "#"); a.op("BNE", "CHK_FIRE")
    a.op("LDA", 0x9111, "abs"); a.op("AND", 0x10, "#"); a.op("BNE", "CHK_R")
    a.op("LDA", PX, "zp"); a.op("CMP", 1, "#"); a.op("BCC", "CHK_R")
    a.op("DEC", PX, "zp")
    a.label("CHK_R")
    a.op("LDA", 0x9120, "abs"); a.op("AND", 0x80, "#"); a.op("BNE", "CHK_FIRE")
    a.op("LDA", PX, "zp"); a.op("CMP", 20, "#"); a.op("BCS", "CHK_FIRE")
    a.op("INC", PX, "zp")
    a.label("CHK_FIRE")
    a.op("LDA", 0x9111, "abs"); a.op("AND", 0x20, "#"); a.op("BNE", "MV_BUL")
    a.op("LDA", BY, "zp"); a.op("BNE", "MV_BUL")
    a.op("LDA", PX, "zp"); a.op("STA", BX, "zp")
    a.op("LDA", 20, "#"); a.op("STA", BY, "zp")
    a.op("LDA", 242, "#"); a.op("STA", 0x900C, "abs")  # Soprano pew!
    a.op("LDA", 6, "#"); a.op("STA", SFX, "zp")

    # Move player bullet (every 2 frames)
    a.label("MV_BUL")
    a.op("LDA", FRAME, "zp"); a.op("AND", 1, "#"); a.op("BNE", "MV_AL")
    a.op("LDA", BY, "zp"); a.op("BEQ", "MV_AL")
    a.op("DEC", BY, "zp")
    a.op("LDA", BY, "zp"); a.op("CMP", 1, "#"); a.op("BCS", "CHK_HIT")
    a.op("LDA", 0, "#"); a.op("STA", BY, "zp"); a.op("JMP", "MV_AL", "abs")

    # Check bullet hit against 18 invaders (3 rows x 6 cols, spacing 2 cols, 2 rows)
    a.label("CHK_HIT")
    a.op("LDX", 0, "#")
    a.label("HIT_LP")
    a.op("LDA", ALIVE, "zpx"); a.op("BEQ", "HIT_NX")
    a.op("LDA", "AL_COL", "absx"); a.op("CLC"); a.op("ADC", AX, "zp")
    a.op("CMP", BX, "zp"); a.op("BNE", "HIT_NX")
    a.op("LDA", "AL_ROW", "absx"); a.op("CLC"); a.op("ADC", AY, "zp")
    a.op("CMP", BY, "zp"); a.op("BNE", "HIT_NX")
    # Destroy invader!
    a.op("LDA", 0, "#"); a.op("STA", ALIVE, "zpx"); a.op("STA", BY, "zp")
    a.op("INC", SCORE, "zp")
    a.op("LDA", 7, "#"); a.op("STA", FL, "zp")
    a.op("LDA", 210, "#"); a.op("STA", 0x900D, "abs")  # VIC-I noise boom!
    a.op("LDA", 10, "#"); a.op("STA", SFX, "zp")
    a.op("JMP", "MV_AL", "abs")
    a.label("HIT_NX")
    a.op("INX"); a.op("CPX", 18, "#"); a.op("BNE", "HIT_LP")

    # March invaders every 16 frames + Bass pulse!
    a.label("MV_AL")
    a.op("LDA", FRAME, "zp"); a.op("AND", 15, "#"); a.op("BNE", "MV_EB")
    a.op("INC", STEP_N, "zp")
    a.op("LDA", STEP_N, "zp"); a.op("AND", 3, "#"); a.op("TAX")
    a.op("LDA", "MARCH_N", "absx"); a.op("STA", 0x900A, "abs")  # Bass march!
    a.op("LDA", AX, "zp"); a.op("CLC"); a.op("ADC", ADIR, "zp"); a.op("STA", AX, "zp")
    a.op("CMP", 1, "#"); a.op("BCC", "AL_REV")
    a.op("CMP", 10, "#"); a.op("BCC", "CHK_CLR")
    a.label("AL_REV")
    a.op("LDA", 0, "#"); a.op("SEC"); a.op("SBC", ADIR, "zp"); a.op("STA", ADIR, "zp")
    a.op("INC", AY, "zp")
    a.op("LDA", AY, "zp"); a.op("CMP", 15, "#"); a.op("BCC", "CHK_CLR")
    a.op("JMP", "NEW_GAME", "abs")

    # Check if all invaders cleared
    a.label("CHK_CLR")
    a.op("LDX", 17, "#")
    a.label("CC_LP"); a.op("LDA", ALIVE, "zpx"); a.op("BNE", "MV_EB")
    a.op("DEX"); a.op("BPL", "CC_LP")
    a.op("JMP", "NEW_WAVE", "abs")

    # Enemy bomb
    a.label("MV_EB")
    a.op("LDA", FRAME, "zp"); a.op("AND", 3, "#"); a.op("BNE", "REDRAW")
    a.op("LDA", EBY, "zp"); a.op("BNE", "EB_DOWN")
    a.op("LDA", AX, "zp"); a.op("CLC"); a.op("ADC", 4, "#"); a.op("STA", EBX, "zp")
    a.op("LDA", AY, "zp"); a.op("CLC"); a.op("ADC", 4, "#"); a.op("STA", EBY, "zp")
    a.op("JMP", "REDRAW", "abs")
    a.label("EB_DOWN")
    a.op("INC", EBY, "zp")
    a.op("LDA", EBY, "zp"); a.op("CMP", 21, "#"); a.op("BNE", "EB_END")
    a.op("LDA", EBX, "zp"); a.op("CMP", PX, "zp"); a.op("BNE", "EB_END")
    a.op("LDA", 0, "#"); a.op("STA", EBY, "zp")
    a.op("LDA", 2, "#"); a.op("STA", FL, "zp")
    a.op("LDA", 180, "#"); a.op("STA", 0x900D, "abs"); a.op("LDA", 12, "#"); a.op("STA", SFX, "zp")
    a.op("DEC", LIVES, "zp"); a.op("BNE", "REDRAW"); a.op("JMP", "NEW_GAME", "abs")
    a.label("EB_END")
    a.op("LDA", EBY, "zp"); a.op("CMP", 22, "#"); a.op("BCC", "REDRAW")
    a.op("LDA", 0, "#"); a.op("STA", EBY, "zp")

    # Redraw 22x23 screen cleanly
    a.label("REDRAW")
    # Clear rows 1..22
    a.op("LDX", 0, "#")
    a.label("CL1")
    a.op("LDA", 0x20, "#")
    a.op("STA", 0x1E00 + 22, "absx"); a.op("STA", 0x1F00, "absx")
    a.op("INX"); a.op("BNE", "CL1")
    # HUD row 0 ("VIC INVADERS S:00 L:3 ")
    a.op("LDX", 21, "#")
    a.label("HUD_L")
    a.op("LDA", "HUD_T", "absx"); a.op("STA", 0x1E00, "absx")
    a.op("LDA", 3, "#"); a.op("STA", 0x9600, "absx")
    a.op("DEX"); a.op("BPL", "HUD_L")
    # Score 2 digits at $1E0F..$1E10, Lives at $1E14
    a.op("LDA", SCORE, "zp"); a.op("LDX", 0, "#")
    a.label("D10"); a.op("CMP", 10, "#"); a.op("BCC", "D10_D")
    a.op("SEC"); a.op("SBC", 10, "#"); a.op("INX"); a.op("JMP", "D10", "abs")
    a.label("D10_D")
    a.op("CLC"); a.op("ADC", 0x30, "#"); a.op("STA", 0x1E10, "abs")
    a.op("TXA"); a.op("CLC"); a.op("ADC", 0x30, "#"); a.op("STA", 0x1E0F, "abs")
    a.op("LDA", LIVES, "zp"); a.op("CLC"); a.op("ADC", 0x30, "#"); a.op("STA", 0x1E14, "abs")

    # Draw 18 invaders
    a.op("LDX", 0, "#")
    a.label("DR_AL")
    a.op("LDA", ALIVE, "zpx"); a.op("BEQ", "DR_NX")
    a.op("LDA", "AL_ROW", "absx"); a.op("CLC"); a.op("ADC", AY, "zp"); a.op("TAY")
    a.op("LDA", "R_LO", "absy"); a.op("STA", 0xF0, "zp"); a.op("STA", 0xF2, "zp")
    a.op("LDA", "R_HI", "absy"); a.op("CLC"); a.op("ADC", 0x1E, "#"); a.op("STA", 0xF1, "zp")
    a.op("LDA", "R_HI", "absy"); a.op("CLC"); a.op("ADC", 0x96, "#"); a.op("STA", 0xF3, "zp")
    a.op("LDA", "AL_COL", "absx"); a.op("CLC"); a.op("ADC", AX, "zp"); a.op("TAY")
    a.op("LDA", "AL_GLY", "absx"); a.op("STA", 0xF0, "(zp),y")
    a.op("LDA", "AL_CLR", "absx"); a.op("STA", 0xF2, "(zp),y")
    a.label("DR_NX")
    a.op("INX"); a.op("CPX", 18, "#"); a.op("BNE", "DR_AL")

    # Draw Player Cannon on row 21 (Cyan '^' + solid base)
    a.op("LDY", PX, "zp")
    a.op("LDA", 30, "#"); a.op("STA", 0x1E00 + 21 * 22, "absy")  # '^' ship
    a.op("LDA", 3, "#");  a.op("STA", 0x9600 + 21 * 22, "absy")
    a.op("LDA", 96, "#"); a.op("STA", 0x1E00 + 22 * 22, "absy")
    a.op("LDA", 5, "#");  a.op("STA", 0x9600 + 22 * 22, "absy")

    # Draw Player Laser
    a.op("LDA", BY, "zp"); a.op("BEQ", "DR_EB")
    a.op("TAY")
    a.op("LDA", "R_LO", "absy"); a.op("STA", 0xF0, "zp"); a.op("STA", 0xF2, "zp")
    a.op("LDA", "R_HI", "absy"); a.op("CLC"); a.op("ADC", 0x1E, "#"); a.op("STA", 0xF1, "zp")
    a.op("LDA", "R_HI", "absy"); a.op("CLC"); a.op("ADC", 0x96, "#"); a.op("STA", 0xF3, "zp")
    a.op("LDY", BX, "zp")
    a.op("LDA", 66, "#"); a.op("STA", 0xF0, "(zp),y")  # vert beam
    a.op("LDA", 1, "#");  a.op("STA", 0xF2, "(zp),y")  # White

    # Draw Enemy Bomb
    a.label("DR_EB")
    a.op("LDA", EBY, "zp"); a.op("BEQ", "DONE_DR")
    a.op("TAY")
    a.op("LDA", "R_LO", "absy"); a.op("STA", 0xF0, "zp"); a.op("STA", 0xF2, "zp")
    a.op("LDA", "R_HI", "absy"); a.op("CLC"); a.op("ADC", 0x1E, "#"); a.op("STA", 0xF1, "zp")
    a.op("LDA", "R_HI", "absy"); a.op("CLC"); a.op("ADC", 0x96, "#"); a.op("STA", 0xF3, "zp")
    a.op("LDY", EBX, "zp")
    a.op("LDA", 81, "#"); a.op("STA", 0xF0, "(zp),y")  # ball
    a.op("LDA", 2, "#");  a.op("STA", 0xF2, "(zp),y")  # Red

    a.label("DONE_DR")
    a.op("JMP", "MAIN_LP", "abs")

    a.label("R_LO"); a.db(*[(r * 22) & 0xFF for r in range(23)])
    a.label("R_HI"); a.db(*[(r * 22) >> 8 for r in range(23)])
    a.label("AL_COL"); a.db(*[(i % 6) * 2 for i in range(18)])
    a.label("AL_ROW"); a.db(*[(i // 6) * 2 for i in range(18)])
    a.label("AL_GLY"); a.db(*([90]*6 + [83]*6 + [87]*6))   # Diamond, Heart, Ring aliens!
    a.label("AL_CLR"); a.db(*([7]*6 + [4]*6 + [5]*6))      # Yellow, Purple, Green!
    a.label("MARCH_N"); a.db(180, 172, 164, 156)
    a.label("HUD_T"); a.db(ascii_to_sc("VIC INVADERS S:00 L:3 "))

    return struct.pack("<H", 0x1001) + stub + a.resolve()


# =============================================================================
# 4. Bundled Game 2: VICTRON.PRG (2P VIC Lightcycles — Joy1 vs User-Port Joy2 [NET2P]!)
# =============================================================================
def build_victron_prg() -> bytes:
    stub = make_vic_prg_stub(0x1001, 0x100D)
    a = Asm6502(0x100D)

    P1X, P1Y, P1D = 0x20, 0x21, 0x22
    P2X, P2Y, P2D = 0x23, 0x24, 0x25
    SC1, SC2, FR, PAUSE = 0x26, 0x27, 0x28, 0x29

    a.label("START")
    a.op("SEI")
    a.op("LDA", 0x96, "#"); a.op("STA", 0x9002, "abs")
    a.op("LDA", 0x2E, "#"); a.op("STA", 0x9003, "abs")
    a.op("LDA", 0xF0, "#"); a.op("STA", 0x9005, "abs")
    a.op("LDA", 0x0E, "#"); a.op("STA", 0x900F, "abs")  # Black bg, Blue border
    a.op("LDA", 0x0F, "#"); a.op("STA", 0x900E, "abs")
    a.op("LDA", 0, "#"); a.op("STA", SC1, "zp"); a.op("STA", SC2, "zp")

    a.label("ROUND")
    # Clear screen
    a.op("LDX", 0, "#")
    a.label("CLR")
    a.op("LDA", 0x20, "#"); a.op("STA", 0x1E00, "absx"); a.op("STA", 0x1F00, "absx")
    a.op("LDA", 6, "#"); a.op("STA", 0x9600, "absx"); a.op("STA", 0x9700, "absx")
    a.op("INX"); a.op("BNE", "CLR")
    # Draw HUD row 0 + Blue arena border (rows 1 & 22, cols 0 & 21)
    a.op("LDX", 21, "#")
    a.label("HUD_L")
    a.op("LDA", "HUD2", "absx"); a.op("STA", 0x1E00, "absx")
    a.op("LDA", 1, "#"); a.op("STA", 0x9600, "absx")
    a.op("LDA", 96, "#"); a.op("STA", 0x1E00 + 22, "absx"); a.op("STA", 0x1E00 + 22 * 22, "absx")
    a.op("LDA", 6, "#"); a.op("STA", 0x9600 + 22, "absx"); a.op("STA", 0x9600 + 22 * 22, "absx")
    a.op("DEX"); a.op("BPL", "HUD_L")
    for r in range(2, 22):
        a.op("LDA", 96, "#")
        a.op("STA", 0x1E00 + r * 22, "abs"); a.op("STA", 0x1E00 + r * 22 + 21, "abs")
        a.op("LDA", 6, "#")
        a.op("STA", 0x9600 + r * 22, "abs"); a.op("STA", 0x9600 + r * 22 + 21, "abs")
    # Scores
    a.op("LDA", SC1, "zp"); a.op("AND", 15, "#"); a.op("CLC"); a.op("ADC", 0x30, "#"); a.op("STA", 0x1E04, "abs")
    a.op("LDA", SC2, "zp"); a.op("AND", 15, "#"); a.op("CLC"); a.op("ADC", 0x30, "#"); a.op("STA", 0x1E14, "abs")

    a.op("LDA", 4, "#");  a.op("STA", P1X, "zp")
    a.op("LDA", 12, "#"); a.op("STA", P1Y, "zp")
    a.op("LDA", 3, "#");  a.op("STA", P1D, "zp")  # Right
    a.op("LDA", 17, "#"); a.op("STA", P2X, "zp")
    a.op("LDA", 12, "#"); a.op("STA", P2Y, "zp")
    a.op("LDA", 2, "#");  a.op("STA", P2D, "zp")  # Left
    a.op("LDA", 0, "#");  a.op("STA", FR, "zp"); a.op("STA", PAUSE, "zp")
    a.op("STA", 0x900D, "abs")
    a.op("LDA", 185, "#"); a.op("STA", 0x900A, "abs")  # Engine hum Bass
    a.op("LDA", 215, "#"); a.op("STA", 0x900B, "abs")  # Engine hum Alto

    a.label("LOOP")
    a.label("WV1"); a.op("LDA", 0x9004, "abs"); a.op("CMP", 120, "#"); a.op("BCC", "WV1")
    a.label("WV2"); a.op("LDA", 0x9004, "abs"); a.op("CMP", 120, "#"); a.op("BCS", "WV2")
    a.op("INC", FR, "zp")

    # Poll P1 (VIA1 PA2=U,PA3=D,PA4=L + VIA2 PB7=R) every frame so steering is responsive!
    a.op("LDA", 0x9111, "abs"); a.op("STA", 0x2A, "zp")
    a.op("AND", 0x04, "#"); a.op("BNE", "P1_D"); a.op("LDA", 0, "#"); a.op("STA", P1D, "zp")
    a.label("P1_D"); a.op("LDA", 0x2A, "zp"); a.op("AND", 0x08, "#"); a.op("BNE", "P1_L"); a.op("LDA", 1, "#"); a.op("STA", P1D, "zp")
    a.label("P1_L"); a.op("LDA", 0x2A, "zp"); a.op("AND", 0x10, "#"); a.op("BNE", "P1_R"); a.op("LDA", 2, "#"); a.op("STA", P1D, "zp")
    a.label("P1_R"); a.op("LDA", 0x9120, "abs"); a.op("AND", 0x80, "#"); a.op("BNE", "P2_IN"); a.op("LDA", 3, "#"); a.op("STA", P1D, "zp")

    # Poll P2 (User-Port VIA1 PB0=U,PB1=D,PB2=L,PB3=R)
    a.label("P2_IN")
    a.op("LDA", 0x9110, "abs"); a.op("STA", 0x2A, "zp")
    a.op("AND", 0x01, "#"); a.op("BNE", "P2_D"); a.op("LDA", 0, "#"); a.op("STA", P2D, "zp")
    a.label("P2_D"); a.op("LDA", 0x2A, "zp"); a.op("AND", 0x02, "#"); a.op("BNE", "P2_L"); a.op("LDA", 1, "#"); a.op("STA", P2D, "zp")
    a.label("P2_L"); a.op("LDA", 0x2A, "zp"); a.op("AND", 0x04, "#"); a.op("BNE", "P2_R"); a.op("LDA", 2, "#"); a.op("STA", P2D, "zp")
    a.label("P2_R"); a.op("LDA", 0x2A, "zp"); a.op("AND", 0x08, "#"); a.op("BNE", "STEP_CHK"); a.op("LDA", 3, "#"); a.op("STA", P2D, "zp")

    # Step cycles every 6 frames (~10 cells/sec)
    a.label("STEP_CHK")
    a.op("LDA", FR, "zp"); a.op("AND", 7, "#"); a.op("BNE", "LOOP")

    # Step P1
    a.op("LDX", P1D, "zp")
    a.op("LDA", P1X, "zp"); a.op("CLC"); a.op("ADC", "DX", "absx"); a.op("STA", P1X, "zp")
    a.op("LDA", P1Y, "zp"); a.op("CLC"); a.op("ADC", "DY", "absx"); a.op("STA", P1Y, "zp")
    a.op("TAY")
    a.op("LDA", "R_LO", "absy"); a.op("STA", 0xF0, "zp"); a.op("STA", 0xF2, "zp")
    a.op("LDA", "R_HI", "absy"); a.op("CLC"); a.op("ADC", 0x1E, "#"); a.op("STA", 0xF1, "zp")
    a.op("LDA", "R_HI", "absy"); a.op("CLC"); a.op("ADC", 0x96, "#"); a.op("STA", 0xF3, "zp")
    a.op("LDY", P1X, "zp")
    a.op("LDA", 0xF0, "(zp),y"); a.op("CMP", 0x20, "#"); a.op("BNE", "P1_CRASH")
    a.op("LDA", 96, "#"); a.op("STA", 0xF0, "(zp),y")
    a.op("LDA", 3, "#");  a.op("STA", 0xF2, "(zp),y")  # Cyan trail

    # Step P2
    a.op("LDX", P2D, "zp")
    a.op("LDA", P2X, "zp"); a.op("CLC"); a.op("ADC", "DX", "absx"); a.op("STA", P2X, "zp")
    a.op("LDA", P2Y, "zp"); a.op("CLC"); a.op("ADC", "DY", "absx"); a.op("STA", P2Y, "zp")
    a.op("TAY")
    a.op("LDA", "R_LO", "absy"); a.op("STA", 0xF0, "zp"); a.op("STA", 0xF2, "zp")
    a.op("LDA", "R_HI", "absy"); a.op("CLC"); a.op("ADC", 0x1E, "#"); a.op("STA", 0xF1, "zp")
    a.op("LDA", "R_HI", "absy"); a.op("CLC"); a.op("ADC", 0x96, "#"); a.op("STA", 0xF3, "zp")
    a.op("LDY", P2X, "zp")
    a.op("LDA", 0xF0, "(zp),y"); a.op("CMP", 0x20, "#"); a.op("BNE", "P2_CRASH")
    a.op("LDA", 96, "#"); a.op("STA", 0xF0, "(zp),y")
    a.op("LDA", 2, "#");  a.op("STA", 0xF2, "(zp),y")  # Red trail
    a.op("JMP", "LOOP", "abs")

    a.label("P1_CRASH")
    a.op("INC", SC2, "zp"); a.op("LDA", 0x0A, "#"); a.op("JMP", "CRASH_FX", "abs")
    a.label("P2_CRASH")
    a.op("INC", SC1, "zp"); a.op("LDA", 0x0B, "#")
    a.label("CRASH_FX")
    a.op("STA", 0x900F, "abs")
    a.op("LDA", 0, "#"); a.op("STA", 0x900A, "abs"); a.op("STA", 0x900B, "abs")
    a.op("LDA", 200, "#"); a.op("STA", 0x900D, "abs")  # Crash noise!
    a.op("LDX", 30, "#")
    a.label("C_WT")
    a.label("CW1"); a.op("LDA", 0x9004, "abs"); a.op("CMP", 120, "#"); a.op("BCC", "CW1")
    a.label("CW2"); a.op("LDA", 0x9004, "abs"); a.op("CMP", 120, "#"); a.op("BCS", "CW2")
    a.op("DEX"); a.op("BNE", "C_WT")
    a.op("LDA", 0x0E, "#"); a.op("STA", 0x900F, "abs")
    a.op("JMP", "ROUND", "abs")

    a.label("DX"); a.db(0, 0, 0xFF, 1)
    a.label("DY"); a.db(0xFF, 1, 0, 0)
    a.label("R_LO"); a.db(*[(r * 22) & 0xFF for r in range(23)])
    a.label("R_HI"); a.db(*[(r * 22) >> 8 for r in range(23)])
    a.label("HUD2"); a.db(ascii_to_sc("P1: 0  VIC TRON  P2: 0"))

    return struct.pack("<H", 0x1001) + stub + a.resolve()


def emit_c_array(name: str, data: bytes) -> str:
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in data[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    font = build_petscii_font_7x8()
    kernal = build_open_kernal()
    inv_prg = build_vicinv_prg()
    tron_prg = build_victron_prg()

    hdr = [
        "/* Auto-generated by tools/gen_vic20_assets.py. Do not edit by hand. */",
        "#pragma once",
        "#include <stdint.h>",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "",
        f"#define VIC20_FONT_BYTES {len(font)}",
        f"#define VIC20_OPEN_KERNAL_BYTES {len(kernal)}",
        "",
        emit_c_array("vic20_font_7x8", font),
        "",
        emit_c_array("vic20_open_kernal", kernal),
        "",
    ]
    (ROOT / "vic20_os_gen.h").write_text("\n".join(hdr), encoding="utf-8")
    (ROOT / "default" / "VICINV.PRG").write_bytes(inv_prg)
    (ROOT / "default" / "VICTRON.PRG").write_bytes(tron_prg)
    print(f"Generated vic20_os_gen.h (font={len(font)} B, open_kernal={len(kernal)} B)")
    print(f"Generated default/VICINV.PRG ({len(inv_prg)} B)")
    print(f"Generated default/VICTRON.PRG ({len(tron_prg)} B)")


if __name__ == "__main__":
    main()
