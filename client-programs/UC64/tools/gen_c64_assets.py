#!/usr/bin/env python3
"""
Generate UC64 Clean-Room Commodore 64 Assets:
  1. c64_os_gen.h:
       - c64_font_4x8[2048]: 256-glyph 4x8 1bpp PETSCII font (128 Upper/Gfx + 128 Lower/Upper)
       - c64_open_kernal[4096]: Clean-Room C64 Open KERNAL + BASIC V2 ($F000-$FFFF)
           * Authentic C64 Light-Blue-on-Dark-Blue boot banner + blinking cursor
           * Full standard KERNAL jump table ($FF81..$FFF3: CHROUT, GETIN, PLOT, SCNKEY, RDTIM, etc.)
           * 60 Hz CIA1 IRQ handler ($EA31 / $EA81 via $0314/$0315) + CBM80 cart autostart
           * Interactive BASIC V2: PRINT, POKE, PEEK, SYS, DEMO (8-sprite + 3-voice SID!), HELP, CLS
  2. default/C64STAR.PRG: Native 6502 1P Cyber Starfighter (VIC-II sprites + 3-voice SID 6581)
  3. default/C64DUEL.PRG: Native 6502 2P Neon Tank Duel (Port 2 vs Port 1 + [NET2P] + SID SFX)
"""
import pathlib
import struct

ROOT = pathlib.Path(__file__).resolve().parent.parent


# =============================================================================
# Minimal 2-Pass 6502 Assembler (zero external dependencies)
# =============================================================================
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
    ZPY = {"STX": 0x96, "LDX": 0xB6}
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
            self.buf.append(self.IMP[m])
            return
        if mode == "A":
            self.buf.append(self.ACC[m])
            return
        if mode == "#":
            self.buf.append(self.IMM[m])
            if isinstance(arg, tuple):
                kind, lbl = arg  # ("<", "LBL") or (">", "LBL")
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
            self.buf.extend([self.ZP[m], arg & 0xFF])
            return
        if mode == "zpx":
            self.buf.extend([self.ZPX[m], arg & 0xFF])
            return
        if mode == "zpy":
            self.buf.extend([self.ZPY[m], arg & 0xFF])
            return
        if mode == "(zp),y":
            self.buf.extend([self.INDY[m], arg & 0xFF])
            return
        if mode == "(abs)":
            assert m == "JMP"
            self.buf.append(0x6C)
            self._emit16(arg)
            return
        tbl = self.ABS if mode in ("", "abs") else self.ABSX if mode == "absx" else self.ABSY
        self.buf.append(tbl[m])
        self._emit16(arg)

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
# 1. Authentic 4x8 PETSCII Font (128 Upper/Gfx + 128 Lower/Upper = 2048 B)
#    Each glyph = 8 bytes; top nibble (bits 7..4) holds the 4 pixels per row!
# =============================================================================
def build_petscii_font_4x8() -> bytes:
    # 4-wide (3px glyph + 1px space, bits 7..4) crisp bitmap dictionary for ASCII 32..95
    g = {
        " ": [0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0],
        "!": [0x4, 0x4, 0x4, 0x4, 0x4, 0x0, 0x4, 0x0],
        '"': [0xA, 0xA, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0],
        "#": [0xA, 0xF, 0xA, 0xA, 0xF, 0xA, 0x0, 0x0],
        "$": [0x4, 0xE, 0x8, 0x6, 0x2, 0xE, 0x4, 0x0],
        "%": [0xA, 0x2, 0x4, 0x4, 0x8, 0xA, 0x0, 0x0],
        "&": [0x4, 0xA, 0x4, 0xA, 0xA, 0x5, 0x0, 0x0],
        "'": [0x4, 0x4, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0],
        "(": [0x2, 0x4, 0x8, 0x8, 0x8, 0x4, 0x2, 0x0],
        ")": [0x8, 0x4, 0x2, 0x2, 0x2, 0x4, 0x8, 0x0],
        "*": [0x0, 0xA, 0x4, 0xE, 0x4, 0xA, 0x0, 0x0],
        "+": [0x0, 0x4, 0x4, 0xE, 0x4, 0x4, 0x0, 0x0],
        ",": [0x0, 0x0, 0x0, 0x0, 0x0, 0x4, 0x4, 0x8],
        "-": [0x0, 0x0, 0x0, 0xE, 0x0, 0x0, 0x0, 0x0],
        ".": [0x0, 0x0, 0x0, 0x0, 0x0, 0x4, 0x4, 0x0],
        "/": [0x2, 0x2, 0x4, 0x4, 0x8, 0x8, 0x0, 0x0],
        "0": [0x6, 0xA, 0xA, 0xA, 0xA, 0xA, 0x6, 0x0],
        "1": [0x4, 0xC, 0x4, 0x4, 0x4, 0x4, 0xE, 0x0],
        "2": [0x6, 0xA, 0x2, 0x4, 0x8, 0x8, 0xE, 0x0],
        "3": [0xE, 0x2, 0x2, 0x6, 0x2, 0x2, 0xE, 0x0],
        "4": [0xA, 0xA, 0xA, 0xE, 0x2, 0x2, 0x2, 0x0],
        "5": [0xE, 0x8, 0x8, 0xC, 0x2, 0x2, 0xC, 0x0],
        "6": [0x6, 0x8, 0x8, 0xE, 0xA, 0xA, 0x6, 0x0],
        "7": [0xE, 0x2, 0x2, 0x4, 0x4, 0x4, 0x4, 0x0],
        "8": [0x6, 0xA, 0xA, 0x6, 0xA, 0xA, 0x6, 0x0],
        "9": [0x6, 0xA, 0xA, 0x6, 0x2, 0x2, 0xC, 0x0],
        ":": [0x0, 0x4, 0x4, 0x0, 0x4, 0x4, 0x0, 0x0],
        ";": [0x0, 0x4, 0x4, 0x0, 0x4, 0x4, 0x8, 0x0],
        "<": [0x2, 0x4, 0x8, 0x8, 0x4, 0x2, 0x0, 0x0],
        "=": [0x0, 0x0, 0xE, 0x0, 0xE, 0x0, 0x0, 0x0],
        ">": [0x8, 0x4, 0x2, 0x2, 0x4, 0x8, 0x0, 0x0],
        "?": [0x6, 0xA, 0x2, 0x4, 0x4, 0x0, 0x4, 0x0],
        "@": [0x6, 0xA, 0xE, 0xE, 0x8, 0x6, 0x0, 0x0],
        "A": [0x4, 0xA, 0xA, 0xE, 0xA, 0xA, 0xA, 0x0],
        "B": [0xC, 0xA, 0xA, 0xC, 0xA, 0xA, 0xC, 0x0],
        "C": [0x6, 0x8, 0x8, 0x8, 0x8, 0x8, 0x6, 0x0],
        "D": [0xC, 0xA, 0xA, 0xA, 0xA, 0xA, 0xC, 0x0],
        "E": [0xE, 0x8, 0x8, 0xC, 0x8, 0x8, 0xE, 0x0],
        "F": [0xE, 0x8, 0x8, 0xC, 0x8, 0x8, 0x8, 0x0],
        "G": [0x6, 0x8, 0x8, 0xA, 0xA, 0xA, 0x6, 0x0],
        "H": [0xA, 0xA, 0xA, 0xE, 0xA, 0xA, 0xA, 0x0],
        "I": [0xE, 0x4, 0x4, 0x4, 0x4, 0x4, 0xE, 0x0],
        "J": [0x2, 0x2, 0x2, 0x2, 0xA, 0xA, 0x4, 0x0],
        "K": [0xA, 0xA, 0xC, 0x8, 0xC, 0xA, 0xA, 0x0],
        "L": [0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0xE, 0x0],
        "M": [0xA, 0xE, 0xE, 0xA, 0xA, 0xA, 0xA, 0x0],
        "N": [0xA, 0xE, 0xE, 0xE, 0xA, 0xA, 0xA, 0x0],
        "O": [0x4, 0xA, 0xA, 0xA, 0xA, 0xA, 0x4, 0x0],
        "P": [0xC, 0xA, 0xA, 0xC, 0x8, 0x8, 0x8, 0x0],
        "Q": [0x4, 0xA, 0xA, 0xA, 0xE, 0x4, 0x2, 0x0],
        "R": [0xC, 0xA, 0xA, 0xC, 0xA, 0xA, 0xA, 0x0],
        "S": [0x6, 0x8, 0x8, 0x4, 0x2, 0x2, 0xC, 0x0],
        "T": [0xE, 0x4, 0x4, 0x4, 0x4, 0x4, 0x4, 0x0],
        "U": [0xA, 0xA, 0xA, 0xA, 0xA, 0xA, 0x6, 0x0],
        "V": [0xA, 0xA, 0xA, 0xA, 0xA, 0x4, 0x4, 0x0],
        "W": [0xA, 0xA, 0xA, 0xA, 0xE, 0xE, 0xA, 0x0],
        "X": [0xA, 0xA, 0x4, 0x4, 0x4, 0xA, 0xA, 0x0],
        "Y": [0xA, 0xA, 0xA, 0x4, 0x4, 0x4, 0x4, 0x0],
        "Z": [0xE, 0x2, 0x4, 0x4, 0x8, 0x8, 0xE, 0x0],
        "[": [0x6, 0x4, 0x4, 0x4, 0x4, 0x4, 0x6, 0x0],
        "£": [0x6, 0x4, 0xE, 0x4, 0x4, 0xE, 0x0, 0x0],
        "]": [0xC, 0x4, 0x4, 0x4, 0x4, 0x4, 0xC, 0x0],
        "^": [0x4, 0xE, 0x4, 0x4, 0x4, 0x4, 0x0, 0x0],
        "_": [0x0, 0x4, 0x8, 0xE, 0x8, 0x4, 0x0, 0x0],
        # Lowercase for charset 2
        "a": [0x0, 0x0, 0x6, 0x2, 0x6, 0xA, 0x6, 0x0],
        "b": [0x8, 0x8, 0xC, 0xA, 0xA, 0xA, 0xC, 0x0],
        "c": [0x0, 0x0, 0x6, 0x8, 0x8, 0x8, 0x6, 0x0],
        "d": [0x2, 0x2, 0x6, 0xA, 0xA, 0xA, 0x6, 0x0],
        "e": [0x0, 0x0, 0x6, 0xA, 0xE, 0x8, 0x6, 0x0],
        "f": [0x2, 0x4, 0xE, 0x4, 0x4, 0x4, 0x4, 0x0],
        "g": [0x0, 0x0, 0x6, 0xA, 0x6, 0x2, 0xC, 0x0],
        "h": [0x8, 0x8, 0xC, 0xA, 0xA, 0xA, 0xA, 0x0],
        "i": [0x0, 0x4, 0x0, 0xC, 0x4, 0x4, 0xE, 0x0],
        "j": [0x0, 0x2, 0x0, 0x6, 0x2, 0xA, 0x4, 0x0],
        "k": [0x8, 0x8, 0xA, 0xC, 0xC, 0xA, 0xA, 0x0],
        "l": [0xC, 0x4, 0x4, 0x4, 0x4, 0x4, 0xE, 0x0],
        "m": [0x0, 0x0, 0xA, 0xE, 0xE, 0xA, 0xA, 0x0],
        "n": [0x0, 0x0, 0xC, 0xA, 0xA, 0xA, 0xA, 0x0],
        "o": [0x0, 0x0, 0x6, 0xA, 0xA, 0xA, 0x6, 0x0],
        "p": [0x0, 0x0, 0xC, 0xA, 0xC, 0x8, 0x8, 0x0],
        "q": [0x0, 0x0, 0x6, 0xA, 0x6, 0x2, 0x2, 0x0],
        "r": [0x0, 0x0, 0x6, 0x8, 0x8, 0x8, 0x8, 0x0],
        "s": [0x0, 0x0, 0x6, 0x8, 0x4, 0x2, 0xC, 0x0],
        "t": [0x4, 0x4, 0xE, 0x4, 0x4, 0x4, 0x2, 0x0],
        "u": [0x0, 0x0, 0xA, 0xA, 0xA, 0xA, 0x6, 0x0],
        "v": [0x0, 0x0, 0xA, 0xA, 0xA, 0x4, 0x4, 0x0],
        "w": [0x0, 0x0, 0xA, 0xA, 0xE, 0xE, 0xA, 0x0],
        "x": [0x0, 0x0, 0xA, 0x4, 0x4, 0xA, 0xA, 0x0],
        "y": [0x0, 0x0, 0xA, 0xA, 0x6, 0x2, 0xC, 0x0],
        "z": [0x0, 0x0, 0xE, 0x2, 0x4, 0x8, 0xE, 0x0],
    }
    # Screen code order 0..63: @, A..Z, [, £, ], ^, _, SP..?, and 64..127: PETSCII graphics!
    sc_upper = "@ABCDEFGHIJKLMNOPQRSTUVWXYZ[£]^_ !\"#$%&'()*+,-./0123456789:;<=>?"
    sc_lower = "@abcdefghijklmnopqrstuvwxyz[£]^_ !\"#$%&'()*+,-./0123456789:;<=>?"

    # Key iconic PETSCII graphics for screen codes 64..127 (bars, corners, ball, heart, checkerboard, blocks)
    gfx = {
        64: [0x0, 0x0, 0x0, 0xF, 0x0, 0x0, 0x0, 0x0],  # horiz line
        65: [0x4, 0xE, 0xE, 0xE, 0x4, 0x4, 0xE, 0x0],  # spade
        66: [0x4, 0x4, 0x4, 0x4, 0x4, 0x4, 0x4, 0x4],  # vert line
        67: [0x0, 0x0, 0x0, 0xF, 0x0, 0x0, 0x0, 0x0],  # horiz line
        77: [0x8, 0x8, 0x4, 0x4, 0x2, 0x2, 0x1, 0x1],  # diag \
        78: [0x1, 0x1, 0x2, 0x2, 0x4, 0x4, 0x8, 0x8],  # diag /
        81: [0x0, 0x6, 0xF, 0xF, 0xF, 0xF, 0x6, 0x0],  # filled ball
        83: [0x0, 0xA, 0xF, 0xF, 0xE, 0x4, 0x0, 0x0],  # heart
        86: [0xA, 0x5, 0xA, 0x5, 0xA, 0x5, 0xA, 0x5],  # checkerboard
        87: [0x0, 0x6, 0x9, 0x9, 0x9, 0x9, 0x6, 0x0],  # ring
        88: [0x4, 0xE, 0x4, 0xE, 0xE, 0x4, 0xE, 0x0],  # club
        90: [0x0, 0x4, 0xE, 0xF, 0xE, 0x4, 0x0, 0x0],  # diamond
        91: [0x4, 0x4, 0x4, 0xF, 0x4, 0x4, 0x4, 0x4],  # cross
        96: [0xF, 0xF, 0xF, 0xF, 0xF, 0xF, 0xF, 0xF],  # solid block (screen code 96 / 160)
        97: [0xC, 0xC, 0xC, 0xC, 0xC, 0xC, 0xC, 0xC],  # left half
        98: [0x0, 0x0, 0x0, 0x0, 0xF, 0xF, 0xF, 0xF],  # bottom half
        102: [0xA, 0x5, 0xA, 0x5, 0xA, 0x5, 0xA, 0x5], # dither 50%
        108: [0x0, 0x0, 0x0, 0x0, 0xC, 0xC, 0xC, 0xC], # lower-left quad
        109: [0x4, 0x4, 0x4, 0x7, 0x0, 0x0, 0x0, 0x0], # corner BL
        110: [0x0, 0x0, 0x0, 0xE, 0x4, 0x4, 0x4, 0x4], # corner TR
        112: [0x0, 0x0, 0x0, 0x7, 0x4, 0x4, 0x4, 0x4], # corner TL
        113: [0x4, 0x4, 0x4, 0xF, 0x0, 0x0, 0x0, 0x0], # T-up
        114: [0x0, 0x0, 0x0, 0xF, 0x4, 0x4, 0x4, 0x4], # T-down
        115: [0x4, 0x4, 0x4, 0x7, 0x4, 0x4, 0x4, 0x4], # T-right
        116: [0xC, 0xC, 0xC, 0xC, 0xC, 0xC, 0xC, 0xC], # left bar
        123: [0x4, 0x4, 0x4, 0xF, 0x4, 0x4, 0x4, 0x4], # plus
        124: [0x0, 0x0, 0x0, 0x0, 0xC, 0xC, 0xC, 0xC], # quad BL
        125: [0x4, 0x4, 0x4, 0xE, 0x0, 0x0, 0x0, 0x0], # corner BR
        126: [0xC, 0xC, 0xC, 0xC, 0x0, 0x0, 0x0, 0x0], # quad TL
        127: [0xC, 0xC, 0xC, 0xC, 0x3, 0x3, 0x3, 0x3], # checker quad
    }

    out = bytearray()
    # Set 0 (0..127): Uppercase + PETSCII Graphics
    for sc in range(128):
        if sc < 64:
            rows = g[sc_upper[sc]]
        else:
            rows = gfx.get(sc, [0xF, 0x9, 0x9, 0x9, 0x9, 0x9, 0xF, 0x0])
        for r in rows:
            out.append((r & 0x0F) << 4)
    # Set 1 (128..255): Lowercase + Uppercase (65..90 = A..Z)
    for sc in range(128):
        if sc < 64:
            rows = g[sc_lower[sc]]
        elif 65 <= sc <= 90:
            rows = g[chr(ord("A") + (sc - 65))]
        else:
            rows = gfx.get(sc, [0xF, 0x9, 0x9, 0x9, 0x9, 0x9, 0xF, 0x0])
        for r in rows:
            out.append((r & 0x0F) << 4)
    assert len(out) == 2048
    return bytes(out)


def ascii_to_sc(s: str) -> bytes:
    """Convert ASCII string to C64 screen codes (0..63)."""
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
# 2. Clean-Room Open C64 KERNAL + BASIC V2 (4 KiB at $F000-$FFFF)
# =============================================================================
def build_open_kernal() -> bytes:
    a = Asm6502(0xF000)

    # Zero-page C64 KERNAL compatible locations:
    #   $A0-$A2: jiffy clock (24-bit)
    #   $C6:     keyboard buffer count
    #   $CC:     cursor blink enable (0=enabled)
    #   $CD:     cursor blink countdown
    #   $CE:     character under cursor
    #   $CF:     cursor visible phase (0/1)
    #   $D1-$D2: current screen line pointer
    #   $D3:     cursor column (0..39)
    #   $D6:     cursor row (0..24)
    #   $F3-$F4: current color RAM line pointer
    #   $0286:   current text color (14 = Light Blue)
    #   $0277..$0280: 10-byte keyboard buffer
    #   $0314-$0315: IRQ vector (points to $F200 = standard IRQ handler!)
    #   $0200..$0258: BASIC input line buffer
    #   $FA-$FB: temp pointer / value
    #   $FC-$FD: temp2 / addr
    #   $FE:     temp3 / parse idx
    #   $FF:     temp4 / demo timer

    # --- $F000: COLD RESET ENTRY ---
    a.label("RESET")
    a.op("SEI")
    a.op("CLD")
    a.op("LDX", 0xFF, "#")
    a.op("TXS")
    # Seed 6510 port $00/$01 = $2F/$37
    a.op("LDA", 0x2F, "#"); a.op("STA", 0x00, "zp")
    a.op("LDA", 0x37, "#"); a.op("STA", 0x01, "zp")
    # Clear zero page $02..$FF
    a.op("LDA", 0x00, "#")
    a.op("LDX", 0x02, "#")
    a.label("CLR_ZP")
    a.op("STA", 0x00, "zpx")
    a.op("INX")
    a.op("BNE", "CLR_ZP")
    # Set $0314/$0315 IRQ vector -> IRQ_STD ($EA31-compatible handler)
    a.op("LDA", ("<", "IRQ_STD"), "#"); a.op("STA", 0x0314, "abs")
    a.op("LDA", (">", "IRQ_STD"), "#"); a.op("STA", 0x0315, "abs")
    # Init I/O & Screen
    a.op("JSR", "IOINIT", "abs")
    a.op("JSR", "CINT", "abs")
    # Check CBM80 cartridge autostart signature at $8004..$8008 ("CBM80": C3 C2 CD 38 30)
    a.op("LDX", 0x04, "#")
    a.label("CHK_CART")
    a.op("LDA", 0x8004, "absx")
    a.op("CMP", "SIG_CBM80", "absx")
    a.op("BNE", "NO_CART")
    a.op("DEX")
    a.op("BPL", "CHK_CART")
    a.op("CLI")
    a.op("JMP", 0x8000, "(abs)")

    a.label("NO_CART")
    # Print authentic C64 BASIC V2 banner
    a.op("LDA", ("<", "STR_BANNER"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_BANNER"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "PRINT_STR", "abs")
    a.op("CLI")

    # --- Interactive BASIC V2 REPL Loop ---
    a.label("READY_PROMPT")
    a.op("LDA", ("<", "STR_READY"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_READY"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "PRINT_STR", "abs")

    a.label("REPL_LOOP")
    a.op("LDA", 0x00, "#"); a.op("STA", 0xFE, "zp")  # line length = 0
    a.label("GET_LINE")
    a.op("JSR", "GETIN", "abs")
    a.op("CMP", 0x00, "#")
    a.op("BEQ", "GET_LINE")
    a.op("CMP", 0x0D, "#")
    a.op("BEQ", "GOT_ENTER")
    a.op("CMP", 0x14, "#")  # DEL / Backspace
    a.op("BEQ", "GOT_DEL")
    a.op("CMP", 0x08, "#")
    a.op("BEQ", "GOT_DEL")
    # Printable ASCII?
    a.op("CMP", 0x20, "#")
    a.op("BCC", "GET_LINE")
    a.op("LDX", 0xFE, "zp")
    a.op("CPX", 38, "#")
    a.op("BCS", "GET_LINE")
    # Uppercase a-z -> A-Z
    a.op("CMP", 0x61, "#")
    a.op("BCC", "NO_UP")
    a.op("CMP", 0x7B, "#")
    a.op("BCS", "NO_UP")
    a.op("SEC"); a.op("SBC", 0x20, "#")
    a.label("NO_UP")
    a.op("STA", 0x0200, "absx")
    a.op("INC", 0xFE, "zp")
    a.op("JSR", "CHROUT", "abs")
    a.op("JMP", "GET_LINE", "abs")

    a.label("GOT_DEL")
    a.op("LDX", 0xFE, "zp")
    a.op("BEQ", "GET_LINE")
    a.op("DEC", 0xFE, "zp")
    a.op("LDA", 0x14, "#")
    a.op("JSR", "CHROUT", "abs")
    a.op("JMP", "GET_LINE", "abs")

    a.label("GOT_ENTER")
    a.op("LDX", 0xFE, "zp")
    a.op("LDA", 0x00, "#")
    a.op("STA", 0x0200, "absx")  # null-terminate line
    a.op("LDA", 0x0D, "#")
    a.op("JSR", "CHROUT", "abs")
    a.op("LDX", 0xFE, "zp")
    a.op("BEQ", "REPL_LOOP")     # empty line -> no READY spam

    # --- Dispatch BASIC Commands ---
    # 1. HELP
    a.op("LDA", 0x0200, "abs"); a.op("CMP", ord("H"), "#"); a.op("BNE", "CHK_CLS")
    a.op("LDA", ("<", "STR_HELP"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_HELP"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "PRINT_STR", "abs")
    a.op("JMP", "READY_PROMPT", "abs")

    # 2. CLS
    a.label("CHK_CLS")
    a.op("LDA", 0x0200, "abs"); a.op("CMP", ord("C"), "#"); a.op("BNE", "CHK_DEMO")
    a.op("LDA", 0x0201, "abs"); a.op("CMP", ord("L"), "#"); a.op("BNE", "CHK_DEMO")
    a.op("JSR", "CLS_SCR", "abs")
    a.op("JMP", "READY_PROMPT", "abs")

    # 3. DEMO (8-sprite rainbow + 3-voice SID arpeggio!)
    a.label("CHK_DEMO")
    a.op("LDA", 0x0200, "abs"); a.op("CMP", ord("D"), "#"); a.op("BNE", "CHK_PRINT")
    a.op("LDA", 0x0201, "abs"); a.op("CMP", ord("E"), "#"); a.op("BNE", "CHK_PRINT")
    a.op("JSR", "RUN_DEMO", "abs")
    a.op("JMP", "READY_PROMPT", "abs")

    # 4. PRINT / ?
    a.label("CHK_PRINT")
    a.op("LDA", 0x0200, "abs")
    a.op("CMP", ord("?"), "#"); a.op("BEQ", "DO_PRINT_Q")
    a.op("CMP", ord("P"), "#"); a.op("BNE", "CHK_SYS")
    a.op("LDA", 0x0201, "abs"); a.op("CMP", ord("R"), "#"); a.op("BEQ", "DO_PRINT_FULL")
    a.op("CMP", ord("O"), "#"); a.op("BEQ", "DO_POKE")
    a.op("JMP", "SYNTAX_ERR", "abs")

    a.label("DO_PRINT_Q")
    a.op("LDX", 1, "#"); a.op("JMP", "PRINT_ARG", "abs")
    a.label("DO_PRINT_FULL")
    a.op("LDX", 5, "#")
    a.label("PRINT_ARG")
    a.op("JSR", "SKIP_SP", "abs")
    a.op("LDA", 0x0200, "absx")
    a.op("CMP", ord('"'), "#"); a.op("BNE", "PRINT_NUM")
    a.op("INX")
    a.label("PR_STR_LP")
    a.op("LDA", 0x0200, "absx")
    a.op("BEQ", "PR_DONE")
    a.op("CMP", ord('"'), "#"); a.op("BEQ", "PR_DONE")
    a.op("JSR", "CHROUT", "abs")
    a.op("INX")
    a.op("JMP", "PR_STR_LP", "abs")
    a.label("PRINT_NUM")
    # Support PEEK(addr) or decimal number
    a.op("CMP", ord("P"), "#"); a.op("BNE", "PR_DEC")
    a.op("INX"); a.op("INX"); a.op("INX"); a.op("INX")  # skip PEEK
    a.op("JSR", "SKIP_SEP", "abs")
    a.op("JSR", "PARSE_DEC", "abs")
    a.op("LDY", 0, "#")
    a.op("LDA", 0xFC, "(zp),y")
    a.op("STA", 0xFC, "zp")
    a.op("LDA", 0, "#"); a.op("STA", 0xFD, "zp")
    a.op("JSR", "PRINT_U16", "abs")
    a.op("JMP", "PR_DONE", "abs")
    a.label("PR_DEC")
    a.op("JSR", "PARSE_DEC", "abs")
    a.op("JSR", "PRINT_U16", "abs")
    a.label("PR_DONE")
    a.op("LDA", 0x0D, "#"); a.op("JSR", "CHROUT", "abs")
    a.op("JMP", "READY_PROMPT", "abs")

    # 5. POKE addr,val
    a.label("DO_POKE")
    a.op("LDX", 4, "#")
    a.op("JSR", "PARSE_DEC", "abs")
    a.op("LDA", 0xFC, "zp"); a.op("STA", 0xFA, "zp")
    a.op("LDA", 0xFD, "zp"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "SKIP_SEP", "abs")
    a.op("JSR", "PARSE_DEC", "abs")
    a.op("LDA", 0xFC, "zp")
    a.op("LDY", 0, "#")
    a.op("STA", 0xFA, "(zp),y")
    a.op("JMP", "READY_PROMPT", "abs")

    # 6. SYS addr
    a.label("CHK_SYS")
    a.op("LDA", 0x0200, "abs"); a.op("CMP", ord("S"), "#"); a.op("BNE", "SYNTAX_ERR")
    a.op("LDA", 0x0201, "abs"); a.op("CMP", ord("Y"), "#"); a.op("BNE", "SYNTAX_ERR")
    a.op("LDX", 3, "#")
    a.op("JSR", "PARSE_DEC", "abs")
    a.op("JSR", "CALL_FC", "abs")
    a.op("JMP", "READY_PROMPT", "abs")
    a.label("CALL_FC")
    a.op("JMP", 0x00FC, "(abs)")

    a.label("SYNTAX_ERR")
    a.op("LDA", ("<", "STR_ERR"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_ERR"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "PRINT_STR", "abs")
    a.op("JMP", "READY_PROMPT", "abs")

    # --- Helpers: SKIP_SP, SKIP_SEP, PARSE_DEC ($0200,X -> $FC/$FD), PRINT_U16 ---
    a.label("SKIP_SP")
    a.op("LDA", 0x0200, "absx")
    a.op("CMP", ord(" "), "#")
    a.op("BNE", "SKIP_DONE")
    a.op("INX")
    a.op("JMP", "SKIP_SP", "abs")
    a.label("SKIP_DONE")
    a.op("RTS")

    a.label("SKIP_SEP")
    a.op("LDA", 0x0200, "absx")
    a.op("CMP", ord(" "), "#"); a.op("BEQ", "SKIP_SEP_N")
    a.op("CMP", ord(","), "#"); a.op("BEQ", "SKIP_SEP_N")
    a.op("CMP", ord("("), "#"); a.op("BEQ", "SKIP_SEP_N")
    a.op("RTS")
    a.label("SKIP_SEP_N")
    a.op("INX")
    a.op("JMP", "SKIP_SEP", "abs")

    a.label("PARSE_DEC")
    a.op("JSR", "SKIP_SP", "abs")
    a.op("LDA", 0, "#"); a.op("STA", 0xFC, "zp"); a.op("STA", 0xFD, "zp")
    a.label("PD_LP")
    a.op("LDA", 0x0200, "absx")
    a.op("CMP", ord("0"), "#"); a.op("BCC", "PD_DONE")
    a.op("CMP", ord("9") + 1, "#"); a.op("BCS", "PD_DONE")
    a.op("SEC"); a.op("SBC", ord("0"), "#")
    a.op("PHA")
    # val = val * 10 = (val * 4 + val) * 2
    a.op("LDA", 0xFC, "zp"); a.op("STA", 0xF8, "zp")
    a.op("LDA", 0xFD, "zp"); a.op("STA", 0xF9, "zp")
    a.op("ASL", 0xFC, "zp"); a.op("ROL", 0xFD, "zp")
    a.op("ASL", 0xFC, "zp"); a.op("ROL", 0xFD, "zp")
    a.op("CLC")
    a.op("LDA", 0xFC, "zp"); a.op("ADC", 0xF8, "zp"); a.op("STA", 0xFC, "zp")
    a.op("LDA", 0xFD, "zp"); a.op("ADC", 0xF9, "zp"); a.op("STA", 0xFD, "zp")
    a.op("ASL", 0xFC, "zp"); a.op("ROL", 0xFD, "zp")
    a.op("PLA")
    a.op("CLC"); a.op("ADC", 0xFC, "zp"); a.op("STA", 0xFC, "zp")
    a.op("BCC", "PD_NC"); a.op("INC", 0xFD, "zp")
    a.label("PD_NC")
    a.op("INX")
    a.op("JMP", "PD_LP", "abs")
    a.label("PD_DONE")
    a.op("RTS")

    a.label("PRINT_U16")
    # Print $FC/$FD in decimal (up to 65535)
    a.op("LDA", 0, "#"); a.op("STA", 0xF7, "zp")  # leading-zero suppression flag
    a.op("LDY", 0, "#")
    a.label("PU_DIG")
    a.op("LDA", 0, "#"); a.op("STA", 0xF8, "zp")
    a.label("PU_SUB")
    a.op("SEC")
    a.op("LDA", 0xFC, "zp"); a.op("SBC", "POW10_LO", "absy"); a.op("STA", 0xF9, "zp")
    a.op("LDA", 0xFD, "zp"); a.op("SBC", "POW10_HI", "absy")
    a.op("BCC", "PU_EMIT")
    a.op("STA", 0xFD, "zp")
    a.op("LDA", 0xF9, "zp"); a.op("STA", 0xFC, "zp")
    a.op("INC", 0xF8, "zp")
    a.op("JMP", "PU_SUB", "abs")
    a.label("PU_EMIT")
    a.op("LDA", 0xF8, "zp")
    a.op("BNE", "PU_OUT")
    a.op("CPY", 4, "#"); a.op("BEQ", "PU_OUT")
    a.op("LDX", 0xF7, "zp"); a.op("BEQ", "PU_NEXT")
    a.label("PU_OUT")
    a.op("INC", 0xF7, "zp")
    a.op("CLC"); a.op("ADC", ord("0"), "#")
    a.op("TYA"); a.op("PHA")
    a.op("LDA", 0xF8, "zp"); a.op("CLC"); a.op("ADC", ord("0"), "#")
    a.op("JSR", "CHROUT", "abs")
    a.op("PLA"); a.op("TAY")
    a.label("PU_NEXT")
    a.op("INY")
    a.op("CPY", 5, "#")
    a.op("BNE", "PU_DIG")
    a.op("RTS")

    a.label("POW10_LO"); a.db(10000 & 0xFF, 1000 & 0xFF, 100, 10, 1)
    a.label("POW10_HI"); a.db(10000 >> 8, 1000 >> 8, 0, 0, 0)

    # --- Built-in DEMO: 8 Bouncing Hardware Sprites + 3-Voice SID 6581 Arpeggio ---
    a.label("RUN_DEMO")
    a.op("JSR", "CLS_SCR", "abs")
    a.op("LDA", 0, "#"); a.op("STA", 0xD020, "abs"); a.op("STA", 0xD021, "abs")
    # Print demo header
    a.op("LDA", 1, "#"); a.op("STA", 0x0286, "abs")
    a.op("LDA", ("<", "STR_DEMO"), "#"); a.op("STA", 0xFA, "zp")
    a.op("LDA", (">", "STR_DEMO"), "#"); a.op("STA", 0xFB, "zp")
    a.op("JSR", "PRINT_STR", "abs")
    # Color bars across rows 20..23
    a.op("LDX", 0, "#")
    a.label("DM_BAR")
    a.op("LDA", 96, "#")  # solid PETSCII block
    a.op("STA", 0x0400 + 21 * 40, "absx")
    a.op("STA", 0x0400 + 22 * 40, "absx")
    a.op("TXA"); a.op("LSR", None, "A"); a.op("AND", 0x0F, "#")
    a.op("STA", 0xD800 + 21 * 40, "absx")
    a.op("STA", 0xD800 + 22 * 40, "absx")
    a.op("INX"); a.op("CPX", 40, "#"); a.op("BNE", "DM_BAR")
    # Build 64-byte diamond/ball sprite at $0340 (pointer 13 = $0340 / 64)
    a.op("LDX", 0, "#")
    a.label("DM_SPRCP")
    a.op("LDA", "SPR_BALL", "absx")
    a.op("STA", 0x0340, "absx")
    a.op("INX"); a.op("CPX", 63, "#"); a.op("BNE", "DM_SPRCP")
    # Set all 8 sprite pointers to 13 ($0340) & rainbow colors
    a.op("LDX", 0, "#")
    a.label("DM_SPINIT")
    a.op("LDA", 13, "#"); a.op("STA", 0x07F8, "absx")
    a.op("LDA", "DM_COLS", "absx"); a.op("STA", 0xD027, "absx")
    a.op("INX"); a.op("CPX", 8, "#"); a.op("BNE", "DM_SPINIT")
    a.op("LDA", 0xFF, "#"); a.op("STA", 0xD015, "abs")  # Enable all 8 sprites!
    # Setup SID 6581 3-voice synth (Pulse lead + Saw bass + Tri chime + SVF LP filter)
    a.op("LDA", 0x08, "#"); a.op("STA", 0xD403, "abs")  # V1 PW=50%
    a.op("LDA", 0x18, "#"); a.op("STA", 0xD405, "abs")  # V1 AD
    a.op("LDA", 0xA6, "#"); a.op("STA", 0xD406, "abs")  # V1 SR
    a.op("LDA", 0x09, "#"); a.op("STA", 0xD40C, "abs")  # V2 AD
    a.op("LDA", 0x86, "#"); a.op("STA", 0xD40D, "abs")  # V2 SR
    a.op("LDA", 0x80, "#"); a.op("STA", 0xD416, "abs")  # Filter cutoff
    a.op("LDA", 0x62, "#"); a.op("STA", 0xD417, "abs")  # Res=6, filter Voice 2
    a.op("LDA", 0x1F, "#"); a.op("STA", 0xD418, "abs")  # LP filter + Vol 15
    a.op("LDA", 0, "#"); a.op("STA", 0xFF, "zp")

    a.label("DM_LOOP")
    # Wait 1 jiffy (60 Hz)
    a.op("LDA", 0xA2, "zp")
    a.label("DM_WAIT")
    a.op("CMP", 0xA2, "zp")
    a.op("BEQ", "DM_WAIT")
    a.op("INC", 0xFF, "zp")
    # Update 8 sprites in smooth sine wave
    a.op("LDA", 0, "#"); a.op("STA", 0xD010, "abs")
    a.op("LDX", 0, "#")
    a.label("DM_MV")
    a.op("TXA"); a.op("ASL", None, "A"); a.op("TAY")  # Y = s*2
    # X = 44 + s*32
    a.op("TXA"); a.op("ASL", None, "A"); a.op("ASL", None, "A"); a.op("ASL", None, "A")
    a.op("ASL", None, "A"); a.op("ASL", None, "A")
    a.op("CLC"); a.op("ADC", 44, "#")
    a.op("STA", 0xD000, "absy")
    a.op("BCC", "DM_NOHI")
    a.op("LDA", "BIT_TBL", "absx"); a.op("ORA", 0xD010, "abs"); a.op("STA", 0xD010, "abs")
    a.label("DM_NOHI")
    # Y = 90 + sin[(frame + s*4) & 31]
    a.op("TXA"); a.op("ASL", None, "A"); a.op("ASL", None, "A")
    a.op("CLC"); a.op("ADC", 0xFF, "zp")
    a.op("AND", 31, "#")
    a.op("STX", 0xF8, "zp")
    a.op("TAX")
    a.op("LDA", "SIN_TBL", "absx")
    a.op("LDX", 0xF8, "zp")
    a.op("STA", 0xD001, "absy")
    a.op("INX"); a.op("CPX", 8, "#"); a.op("BNE", "DM_MV")

    # Play SID arpeggio every 8 frames (7.5 notes/sec!)
    a.op("LDA", 0xFF, "zp")
    a.op("AND", 0x07, "#")
    a.op("BNE", "DM_KEY")
    a.op("LDA", 0xFF, "zp")
    a.op("LSR", None, "A"); a.op("LSR", None, "A"); a.op("LSR", None, "A")
    a.op("AND", 0x07, "#"); a.op("TAX")
    a.op("LDA", "ARP_LO", "absx"); a.op("STA", 0xD400, "abs")
    a.op("LDA", "ARP_HI", "absx"); a.op("STA", 0xD401, "abs")
    a.op("LDA", 0x40, "#"); a.op("STA", 0xD404, "abs")  # gate off
    a.op("LDA", 0x41, "#"); a.op("STA", 0xD404, "abs")  # Pulse gate on!
    # Bass on Voice 2 (Sawtooth)
    a.op("LDA", "BAS_LO", "absx"); a.op("STA", 0xD407, "abs")
    a.op("LDA", "BAS_HI", "absx"); a.op("STA", 0xD408, "abs")
    a.op("LDA", 0x20, "#"); a.op("STA", 0xD40B, "abs")
    a.op("LDA", 0x21, "#"); a.op("STA", 0xD40B, "abs")
    # Sweep filter cutoff
    a.op("LDA", 0xFF, "zp"); a.op("ASL", None, "A"); a.op("STA", 0xD416, "abs")

    # Exit demo on any key or Joystick Port 2 Fire
    a.label("DM_KEY")
    a.op("JSR", "GETIN", "abs")
    a.op("BNE", "DM_EXIT")
    a.op("LDA", 0xDC00, "abs"); a.op("AND", 0x10, "#"); a.op("BEQ", "DM_EXIT")
    a.op("JMP", "DM_LOOP", "abs")

    a.label("DM_EXIT")
    a.op("LDA", 0, "#")
    a.op("STA", 0xD015, "abs")  # sprites off
    a.op("STA", 0xD404, "abs"); a.op("STA", 0xD40B, "abs"); a.op("STA", 0xD412, "abs")
    a.op("JSR", "CINT", "abs")
    a.op("RTS")

    # --- Standard KERNAL Subroutines ---
    a.label("IOINIT")
    a.op("LDA", 0xFF, "#"); a.op("STA", 0xDC02, "abs")  # CIA1 DDRA = output
    a.op("LDA", 0x00, "#"); a.op("STA", 0xDC03, "abs")  # CIA1 DDRB = input
    a.op("LDA", 0x81, "#"); a.op("STA", 0xDC0D, "abs")  # Enable CIA1 Timer A IRQ
    a.op("LDA", 0x01, "#"); a.op("STA", 0xDC0E, "abs")  # Start CIA1 Timer A
    a.op("LDA", 0x03, "#"); a.op("STA", 0xDD02, "abs"); a.op("STA", 0xDD00, "abs")
    a.op("RTS")

    a.label("CINT")
    a.op("LDA", 0x1B, "#"); a.op("STA", 0xD011, "abs")
    a.op("LDA", 0xC8, "#"); a.op("STA", 0xD016, "abs")
    a.op("LDA", 0x14, "#"); a.op("STA", 0xD018, "abs")
    a.op("LDA", 14, "#");   a.op("STA", 0xD020, "abs"); a.op("STA", 0x0286, "abs")
    a.op("LDA", 6, "#");    a.op("STA", 0xD021, "abs")
    a.op("LDA", 0, "#");    a.op("STA", 0xD015, "abs")
    a.op("JMP", "CLS_SCR", "abs")

    a.label("CLS_SCR")
    a.op("LDX", 0, "#")
    a.label("CLS_LP")
    a.op("LDA", 0x20, "#")
    a.op("STA", 0x0400, "absx"); a.op("STA", 0x0500, "absx")
    a.op("STA", 0x0600, "absx"); a.op("STA", 0x0700, "absx")
    a.op("LDA", 0x0286, "abs")
    a.op("STA", 0xD800, "absx"); a.op("STA", 0xD900, "absx")
    a.op("STA", 0xDA00, "absx"); a.op("STA", 0xDB00, "absx")
    a.op("INX"); a.op("BNE", "CLS_LP")
    a.op("LDA", 0, "#"); a.op("STA", 0xD3, "zp"); a.op("STA", 0xD6, "zp")
    a.op("STA", 0xCF, "zp"); a.op("STA", 0xCC, "zp")
    a.op("LDA", 0x20, "#"); a.op("STA", 0xCE, "zp")
    a.op("JSR", "SYNC_ROW_PTR", "abs")
    a.op("RTS")

    a.label("SYNC_ROW_PTR")
    a.op("LDX", 0xD6, "zp")
    a.op("LDA", "ROW_LO", "absx"); a.op("STA", 0xD1, "zp"); a.op("STA", 0xF3, "zp")
    a.op("LDA", "ROW_HI", "absx"); a.op("STA", 0xD2, "zp")
    a.op("CLC"); a.op("ADC", 0xD4, "#"); a.op("STA", 0xF4, "zp")  # $04+$D4=$D8 Color RAM!
    a.op("RTS")

    a.label("HIDE_CURSOR")
    a.op("LDA", 0xCF, "zp"); a.op("BEQ", "HC_DONE")
    a.op("LDY", 0xD3, "zp")
    a.op("LDA", 0xCE, "zp")
    a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 0, "#"); a.op("STA", 0xCF, "zp")
    a.label("HC_DONE")
    a.op("RTS")

    a.label("CHROUT")
    a.op("STA", 0xF6, "zp")
    a.op("TXA"); a.op("PHA"); a.op("TYA"); a.op("PHA")
    a.op("JSR", "HIDE_CURSOR", "abs")
    a.op("LDA", 0xF6, "zp")
    a.op("CMP", 0x0D, "#"); a.op("BEQ", "CO_CR")
    a.op("CMP", 0x93, "#"); a.op("BEQ", "CO_CLS")
    a.op("CMP", 0x13, "#"); a.op("BEQ", "CO_HOME")
    a.op("CMP", 0x14, "#"); a.op("BEQ", "CO_DEL")
    a.op("CMP", 0x20, "#"); a.op("BCC", "CO_END")
    # Convert ASCII -> C64 screen code
    a.op("CMP", 0x60, "#"); a.op("BCC", "CO_SC1")
    a.op("AND", 0x5F, "#")
    a.label("CO_SC1")
    a.op("CMP", 0x40, "#"); a.op("BCC", "CO_PUT")
    a.op("SEC"); a.op("SBC", 0x40, "#")
    a.label("CO_PUT")
    a.op("LDY", 0xD3, "zp")
    a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 0x0286, "abs")
    a.op("STA", 0xF3, "(zp),y")
    a.op("INC", 0xD3, "zp")
    a.op("LDA", 0xD3, "zp"); a.op("CMP", 40, "#"); a.op("BCC", "CO_END")
    a.label("CO_CR")
    a.op("LDA", 0, "#"); a.op("STA", 0xD3, "zp")
    a.op("INC", 0xD6, "zp")
    a.op("LDA", 0xD6, "zp"); a.op("CMP", 25, "#"); a.op("BCC", "CO_SYNC")
    # Scroll up 1 row
    a.op("LDA", 24, "#"); a.op("STA", 0xD6, "zp")
    a.op("JSR", "SCROLL_UP", "abs")
    a.label("CO_SYNC")
    a.op("JSR", "SYNC_ROW_PTR", "abs")
    a.op("JMP", "CO_END", "abs")
    a.label("CO_CLS")
    a.op("JSR", "CLS_SCR", "abs"); a.op("JMP", "CO_END", "abs")
    a.label("CO_HOME")
    a.op("LDA", 0, "#"); a.op("STA", 0xD3, "zp"); a.op("STA", 0xD6, "zp")
    a.op("JSR", "SYNC_ROW_PTR", "abs"); a.op("JMP", "CO_END", "abs")
    a.label("CO_DEL")
    a.op("LDA", 0xD3, "zp"); a.op("BEQ", "CO_END")
    a.op("DEC", 0xD3, "zp")
    a.op("LDY", 0xD3, "zp")
    a.op("LDA", 0x20, "#"); a.op("STA", 0xD1, "(zp),y")
    a.label("CO_END")
    a.op("PLA"); a.op("TAY"); a.op("PLA"); a.op("TAX")
    a.op("LDA", 0xF6, "zp")
    a.op("RTS")

    a.label("SCROLL_UP")
    a.op("LDX", 0, "#")
    a.label("SC_ROW")
    a.op("LDA", "ROW_LO", "absx"); a.op("STA", 0xD1, "zp"); a.op("STA", 0xF3, "zp")
    a.op("LDA", "ROW_HI", "absx"); a.op("STA", 0xD2, "zp")
    a.op("CLC"); a.op("ADC", 0xD4, "#"); a.op("STA", 0xF4, "zp")
    a.op("LDA", ("ROW_LO", 1), "absx"); a.op("STA", 0xF8, "zp"); a.op("STA", 0xFA, "zp")
    a.op("LDA", ("ROW_HI", 1), "absx"); a.op("STA", 0xF9, "zp")
    a.op("CLC"); a.op("ADC", 0xD4, "#"); a.op("STA", 0xFB, "zp")
    a.op("LDY", 39, "#")
    a.label("SC_COL")
    a.op("LDA", 0xF8, "(zp),y"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 0xFA, "(zp),y"); a.op("STA", 0xF3, "(zp),y")
    a.op("DEY"); a.op("BPL", "SC_COL")
    a.op("INX"); a.op("CPX", 24, "#"); a.op("BNE", "SC_ROW")
    # Clear row 24
    a.op("LDX", 39, "#")
    a.label("SC_CLR")
    a.op("LDA", 0x20, "#"); a.op("STA", 0x0400 + 24 * 40, "absx")
    a.op("LDA", 0x0286, "abs"); a.op("STA", 0xD800 + 24 * 40, "absx")
    a.op("DEX"); a.op("BPL", "SC_CLR")
    a.op("RTS")

    a.label("PRINT_STR")
    a.op("LDY", 0, "#")
    a.label("PS_LP")
    a.op("LDA", 0xFA, "(zp),y")
    a.op("BEQ", "PS_DONE")
    a.op("JSR", "CHROUT", "abs")
    a.op("INY"); a.op("BNE", "PS_LP")
    a.label("PS_DONE")
    a.op("RTS")

    a.label("GETIN")
    a.op("LDA", 0xC6, "zp")
    a.op("BEQ", "GI_NONE")
    a.op("SEI")
    a.op("LDA", 0x0277, "abs")
    a.op("PHA")
    a.op("LDX", 0, "#")
    a.label("GI_SH")
    a.op("LDA", 0x0278, "absx"); a.op("STA", 0x0277, "absx")
    a.op("INX"); a.op("CPX", 9, "#"); a.op("BNE", "GI_SH")
    a.op("DEC", 0xC6, "zp")
    a.op("CLI")
    a.op("PLA")
    a.op("CLC")
    a.op("RTS")
    a.label("GI_NONE")
    a.op("LDA", 0, "#"); a.op("CLC"); a.op("RTS")

    a.label("SCNKEY")
    # Read fast direct ASCII port $DF00 (populated by AVR keyboard driver)
    a.op("LDA", 0xDF00, "abs")
    a.op("BEQ", "SK_DONE")
    a.op("LDX", 0xC6, "zp")
    a.op("CPX", 10, "#"); a.op("BCS", "SK_DONE")
    a.op("STA", 0x0277, "absx")
    a.op("INC", 0xC6, "zp")
    a.label("SK_DONE")
    a.op("RTS")

    a.label("UDTIM")
    a.op("INC", 0xA2, "zp"); a.op("BNE", "UT_DONE")
    a.op("INC", 0xA1, "zp"); a.op("BNE", "UT_DONE")
    a.op("INC", 0xA0, "zp")
    a.label("UT_DONE")
    a.op("RTS")

    a.label("RDTIM")
    a.op("LDA", 0xA2, "zp"); a.op("LDX", 0xA1, "zp"); a.op("LDY", 0xA0, "zp"); a.op("RTS")

    a.label("SETTIM")
    a.op("STA", 0xA2, "zp"); a.op("STX", 0xA1, "zp"); a.op("STY", 0xA0, "zp"); a.op("RTS")

    a.label("PLOT")
    a.op("BCS", "PL_GET")
    a.op("STX", 0xD6, "zp"); a.op("STY", 0xD3, "zp")
    a.op("JSR", "SYNC_ROW_PTR", "abs")
    a.op("RTS")
    a.label("PL_GET")
    a.op("LDX", 0xD6, "zp"); a.op("LDY", 0xD3, "zp"); a.op("RTS")

    a.label("STOP_KEY")
    a.op("LDA", 1, "#"); a.op("RTS")  # Z=0 (not pressed)

    a.label("NOOP_RTS")
    a.op("CLC"); a.op("RTS")

    # --- 60 Hz Standard IRQ Handler (called via $FFFE -> $0314/$0315) ---
    a.label("IRQ_VEC")
    a.op("PHA"); a.op("TXA"); a.op("PHA"); a.op("TYA"); a.op("PHA")
    a.op("JMP", 0x0314, "(abs)")

    a.label("IRQ_STD")
    a.op("JSR", "UDTIM", "abs")
    a.op("JSR", "SCNKEY", "abs")
    # Cursor blink every 20 jiffies when $CC == 0
    a.op("LDA", 0xCC, "zp"); a.op("BNE", "IRQ_ACK")
    a.op("DEC", 0xCD, "zp"); a.op("BPL", "IRQ_ACK")
    a.op("LDA", 20, "#"); a.op("STA", 0xCD, "zp")
    a.op("LDY", 0xD3, "zp")
    a.op("LDA", 0xCF, "zp"); a.op("BNE", "CUR_OFF")
    a.op("LDA", 0xD1, "(zp),y"); a.op("STA", 0xCE, "zp")
    a.op("EOR", 0x80, "#"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 1, "#"); a.op("STA", 0xCF, "zp")
    a.op("JMP", "IRQ_ACK", "abs")
    a.label("CUR_OFF")
    a.op("LDA", 0xCE, "zp"); a.op("STA", 0xD1, "(zp),y")
    a.op("LDA", 0, "#"); a.op("STA", 0xCF, "zp")
    a.label("IRQ_ACK")
    a.op("LDA", 0xDC0D, "abs")  # Ack CIA1 Timer A IRQ
    a.label("IRQ_EXIT")
    a.op("PLA"); a.op("TAY"); a.op("PLA"); a.op("TAX"); a.op("PLA")
    a.op("RTI")

    a.label("NMI_VEC")
    a.op("RTI")

    # --- Tables & Strings ---
    a.label("SIG_CBM80"); a.db(0xC3, 0xC2, 0xCD, 0x38, 0x30)
    a.label("ROW_LO"); a.db(*[(0x0400 + r * 40) & 0xFF for r in range(25)])
    a.label("ROW_HI"); a.db(*[(0x0400 + r * 40) >> 8 for r in range(25)])
    a.label("BIT_TBL"); a.db(1, 2, 4, 8, 16, 32, 64, 128)
    a.label("DM_COLS"); a.db(2, 8, 7, 5, 3, 14, 4, 1)
    import math
    a.label("SIN_TBL"); a.db(*[int(120 + 48 * math.sin(2 * math.pi * i / 32)) for i in range(32)])
    # Authentic C64 NTSC SID frequencies (C4, E4, G4, B4, C5, B4, G4, E4)
    arp = [4411, 5557, 6609, 8327, 8822, 8327, 6609, 5557]
    bas = [1103, 1103, 1389, 1389, 1652, 1652, 1472, 1472]
    a.label("ARP_LO"); a.db(*[v & 0xFF for v in arp])
    a.label("ARP_HI"); a.db(*[v >> 8 for v in arp])
    a.label("BAS_LO"); a.db(*[v & 0xFF for v in bas])
    a.label("BAS_HI"); a.db(*[v >> 8 for v in bas])
    # 24x21 Ball/Star Sprite (63 bytes)
    spr_rows = [
        0x001800, 0x007E00, 0x01FF80, 0x03FFC0, 0x07FFE0, 0x0FDB70, 0x1FFFF8,
        0x1FE7F8, 0x3FC3FC, 0x3FC3FC, 0x3FFFFC, 0x3FFFFC, 0x1FFFF8, 0x1FE7F8,
        0x0F99F0, 0x07FFE0, 0x03FFC0, 0x01FF80, 0x007E00, 0x001800, 0x000000,
    ]
    a.label("SPR_BALL")
    for w in spr_rows:
        a.db((w >> 16) & 0xFF, (w >> 8) & 0xFF, w & 0xFF)

    a.label("STR_BANNER")
    a.db("\r    **** COMMODORE 64 BASIC V2 ****\r\r 64K RAM SYSTEM  38911 BASIC BYTES FREE\r\r", 0)
    a.label("STR_READY")
    a.db("READY.\r", 0)
    a.label("STR_HELP")
    a.db("COMMANDS: DEMO  PRINT  POKE  PEEK  SYS\r          CLS   HELP  (SEL=MENU)\r", 0)
    a.label("STR_DEMO")
    a.db("  UC64 VIC-II 8-SPRITE + SID 6581 DEMO\r   PRESS ANY KEY OR FIRE TO EXIT\r", 0)
    a.label("STR_ERR")
    a.db("?SYNTAX ERROR\r", 0)

    # --- Standard C64 KERNAL Jump Table ($FF81..$FFF3) ---
    jt = [
        (0xFF81, "CINT"),
        (0xFF84, "IOINIT"),
        (0xFF87, "NOOP_RTS"),
        (0xFF8A, "NOOP_RTS"),
        (0xFF9F, "SCNKEY"),
        (0xFFBA, "NOOP_RTS"),
        (0xFFBD, "NOOP_RTS"),
        (0xFFD2, "CHROUT"),
        (0xFFDB, "SETTIM"),
        (0xFFDE, "RDTIM"),
        (0xFFE1, "STOP_KEY"),
        (0xFFE4, "GETIN"),
        (0xFFEA, "UDTIM"),
        (0xFFF0, "PLOT"),
    ]
    for addr, target in jt:
        a.pad_to(addr)
        a.op("JMP", target, "abs")

    # Hardware 6502 Vectors ($FFFA-$FFFF)
    a.pad_to(0xFFFA)
    a.dw("NMI_VEC", "RESET", "IRQ_VEC")

    rom = a.resolve()
    assert len(rom) == 4096, f"Expected 4096 B, got {len(rom)}"
    return rom


# =============================================================================
# 3. Native C64 .PRG Helper ($0801 BASIC "10 SYS 2061" stub + 6502 ML at $080D)
# =============================================================================
def make_prg_stub(entry_addr: int = 0x080D) -> bytes:
    # Standard C64 BASIC V2 line: 10 SYS 2061
    # [0801]: next_line=$080B, line_no=10, token=$9E (SYS), "2061", 0, 0, 0
    s = str(entry_addr).encode("ascii")
    next_addr = 0x0801 + 2 + 2 + 1 + len(s) + 1
    body = struct.pack("<HHB", next_addr, 10, 0x9E) + s + b"\x00\x00\x00"
    assert 0x0801 + len(body) == entry_addr
    return body


# =============================================================================
# 4. Bundled Game 1: C64STAR.PRG (1P Cyber Starfighter — VIC-II Sprites + SID 6581!)
# =============================================================================
def build_c64star_prg() -> bytes:
    stub = make_prg_stub(0x080D)
    a = Asm6502(0x080D)

    # Zero page variables ($20..$4F)
    PX      = 0x20  # Player X (16..152 in 2px units -> *2 for VIC X)
    BX      = 0x21  # Bullet X (0 = inactive)
    BY      = 0x22  # Bullet Y
    SCORE_L = 0x23
    SCORE_H = 0x24
    LIVES   = 0x25
    FRAME   = 0x26
    FLASH   = 0x27
    MUSIC_I = 0x28
    SFX_TMR = 0x29
    EBX     = 0x2A  # Enemy shot X (0 = inactive)
    EBY     = 0x2B  # Enemy shot Y
    EX      = 0x30  # 4 enemy X (in 2px units)
    EY      = 0x34  # 4 enemy Y
    EDX     = 0x38  # 4 enemy dx (+1 / -1)

    a.label("START")
    a.op("SEI")
    # Black border & space background, standard 40x25 text at $0400
    a.op("LDA", 0x1B, "#"); a.op("STA", 0xD011, "abs")
    a.op("LDA", 0xC8, "#"); a.op("STA", 0xD016, "abs")
    a.op("LDA", 0x14, "#"); a.op("STA", 0xD018, "abs")
    a.op("LDA", 0, "#"); a.op("STA", 0xD020, "abs"); a.op("STA", 0xD021, "abs")
    # Clear screen + scatter PETSCII starfield
    a.op("LDX", 0, "#")
    a.label("CLR")
    a.op("LDA", 0x20, "#")
    a.op("STA", 0x0400, "absx"); a.op("STA", 0x0500, "absx")
    a.op("STA", 0x0600, "absx"); a.op("STA", 0x0700, "absx")
    a.op("LDA", 11, "#")  # Dark gray stars
    a.op("STA", 0xD800, "absx"); a.op("STA", 0xD900, "absx")
    a.op("STA", 0xDA00, "absx"); a.op("STA", 0xDB00, "absx")
    a.op("INX"); a.op("BNE", "CLR")

    # Scatter subtle star dots on rows 2..23
    a.op("LDX", 0, "#")
    a.label("STARS")
    a.op("LDA", 0x2E, "#")  # '.'
    a.op("LDY", "STAR_OFS", "absx")
    a.op("STA", 0x0450, "absy")
    a.op("STA", 0x0580, "absy")
    a.op("STA", 0x06A0, "absy")
    a.op("LDA", 15, "#")
    a.op("STA", 0xD850, "absy")
    a.op("LDA", 14, "#")
    a.op("STA", 0xD980, "absy")
    a.op("INX"); a.op("CPX", 16, "#"); a.op("BNE", "STARS")

    # Draw HUD row 0 ("C64 STARFIGHTER   SC:000   LIVES:3")
    a.op("LDX", 0, "#")
    a.label("HUD_CP")
    a.op("LDA", "HUD_TXT", "absx")
    a.op("STA", 0x0400, "absx")
    a.op("LDA", 3, "#")  # Cyan HUD
    a.op("STA", 0xD800, "absx")
    a.op("INX"); a.op("CPX", 40, "#"); a.op("BNE", "HUD_CP")

    # Copy 4 sprite shapes to $2000 (ptr 128), $2040 (129), $2080 (130), $20C0 (131)
    a.op("LDX", 0, "#")
    a.label("SPR_CP")
    a.op("LDA", "SPR_DATA", "absx"); a.op("STA", 0x2000, "absx")
    a.op("INX"); a.op("BNE", "SPR_CP")

    # Sprite pointers: 0=ship(128), 1..4=aliens(129), 5=laser(130), 6=enemy shot(131)
    a.op("LDA", 128, "#"); a.op("STA", 0x07F8, "abs")
    a.op("LDA", 129, "#")
    a.op("STA", 0x07F9, "abs"); a.op("STA", 0x07FA, "abs")
    a.op("STA", 0x07FB, "abs"); a.op("STA", 0x07FC, "abs")
    a.op("LDA", 130, "#"); a.op("STA", 0x07FD, "abs")
    a.op("LDA", 131, "#"); a.op("STA", 0x07FE, "abs")

    # Sprite colors
    a.op("LDA", 3, "#");  a.op("STA", 0xD027, "abs")  # Ship = Cyan
    a.op("LDA", 7, "#");  a.op("STA", 0xD028, "abs")  # Alien 1 = Yellow
    a.op("LDA", 10, "#"); a.op("STA", 0xD029, "abs")  # Alien 2 = Light Red
    a.op("LDA", 13, "#"); a.op("STA", 0xD02A, "abs")  # Alien 3 = Light Green
    a.op("LDA", 4, "#");  a.op("STA", 0xD02B, "abs")  # Alien 4 = Purple
    a.op("LDA", 1, "#");  a.op("STA", 0xD02C, "abs")  # Laser = White
    a.op("LDA", 8, "#");  a.op("STA", 0xD02D, "abs")  # Enemy shot = Orange

    # Init SID 6581 (V1=Pulse melody, V2=Saw bassline w/ SVF LP, V3=Noise/Saw SFX)
    a.op("LDA", 0x06, "#"); a.op("STA", 0xD403, "abs")  # V1 PW
    a.op("LDA", 0x08, "#"); a.op("STA", 0xD405, "abs"); a.op("LDA", 0x65, "#"); a.op("STA", 0xD406, "abs")
    a.op("LDA", 0x09, "#"); a.op("STA", 0xD40C, "abs"); a.op("LDA", 0x95, "#"); a.op("STA", 0xD40D, "abs")
    a.op("LDA", 0x07, "#"); a.op("STA", 0xD413, "abs"); a.op("LDA", 0x26, "#"); a.op("STA", 0xD414, "abs")
    a.op("LDA", 0x70, "#"); a.op("STA", 0xD416, "abs")
    a.op("LDA", 0x52, "#"); a.op("STA", 0xD417, "abs")
    a.op("LDA", 0x1F, "#"); a.op("STA", 0xD418, "abs")  # LP + Vol 15

    # Init game state
    a.label("RESET_GAME")
    a.op("LDA", 88, "#"); a.op("STA", PX, "zp")
    a.op("LDA", 0, "#")
    a.op("STA", BX, "zp"); a.op("STA", BY, "zp")
    a.op("STA", EBX, "zp"); a.op("STA", EBY, "zp")
    a.op("STA", SCORE_L, "zp"); a.op("STA", SCORE_H, "zp")
    a.op("STA", FLASH, "zp"); a.op("STA", FRAME, "zp"); a.op("STA", SFX_TMR, "zp")
    a.op("LDA", 3, "#"); a.op("STA", LIVES, "zp")
    a.op("LDX", 0, "#")
    a.label("INIT_EN")
    a.op("LDA", "EN_X0", "absx"); a.op("STA", EX, "zpx")
    a.op("LDA", "EN_Y0", "absx"); a.op("STA", EY, "zpx")
    a.op("LDA", "EN_D0", "absx"); a.op("STA", EDX, "zpx")
    a.op("INX"); a.op("CPX", 4, "#"); a.op("BNE", "INIT_EN")

    # --- Main 60 Hz Game Loop (sync on VIC-II raster line >= 248) ---
    a.label("MAIN_LP")
    a.label("WAIT_V1")
    a.op("LDA", 0xD012, "abs"); a.op("CMP", 248, "#"); a.op("BCC", "WAIT_V1")
    a.label("WAIT_V2")
    a.op("LDA", 0xD012, "abs"); a.op("CMP", 248, "#"); a.op("BCS", "WAIT_V2")
    a.op("INC", FRAME, "zp")

    # Border flash decay
    a.op("LDA", FLASH, "zp"); a.op("BEQ", "NO_FL")
    a.op("DEC", FLASH, "zp")
    a.op("LDA", FLASH, "zp"); a.op("STA", 0xD020, "abs")
    a.label("NO_FL")

    # Read Joystick Port 2 ($DC00) AND Port 1 ($DC01) so either works!
    a.op("LDA", 0xDC00, "abs"); a.op("AND", 0xDC01, "abs"); a.op("STA", 0x2E, "zp")
    # Left (bit 2 = 0)
    a.op("LDA", 0x2E, "zp"); a.op("AND", 0x04, "#"); a.op("BNE", "CHK_R")
    a.op("LDA", PX, "zp"); a.op("CMP", 18, "#"); a.op("BCC", "CHK_R")
    a.op("DEC", PX, "zp"); a.op("DEC", PX, "zp")
    a.label("CHK_R")
    a.op("LDA", 0x2E, "zp"); a.op("AND", 0x08, "#"); a.op("BNE", "CHK_F")
    a.op("LDA", PX, "zp"); a.op("CMP", 156, "#"); a.op("BCS", "CHK_F")
    a.op("INC", PX, "zp"); a.op("INC", PX, "zp")
    a.label("CHK_F")
    a.op("LDA", 0x2E, "zp"); a.op("AND", 0x10, "#"); a.op("BNE", "MV_BUL")
    a.op("LDA", BX, "zp"); a.op("BNE", "MV_BUL")
    # Fire laser!
    a.op("LDA", PX, "zp"); a.op("STA", BX, "zp")
    a.op("LDA", 214, "#"); a.op("STA", BY, "zp")
    # SID Voice 3 laser pew
    a.op("LDA", 0x00, "#"); a.op("STA", 0xD40E, "abs")
    a.op("LDA", 0x38, "#"); a.op("STA", 0xD40F, "abs")
    a.op("LDA", 0x20, "#"); a.op("STA", 0xD412, "abs")
    a.op("LDA", 0x21, "#"); a.op("STA", 0xD412, "abs")
    a.op("LDA", 8, "#"); a.op("STA", SFX_TMR, "zp")

    # Move player bullet
    a.label("MV_BUL")
    a.op("LDA", BX, "zp"); a.op("BEQ", "MV_EN")
    a.op("LDA", BY, "zp"); a.op("SEC"); a.op("SBC", 6, "#"); a.op("STA", BY, "zp")
    a.op("CMP", 54, "#"); a.op("BCS", "MV_EN")
    a.op("LDA", 0, "#"); a.op("STA", BX, "zp")

    # Move 4 enemies & check laser collision
    a.label("MV_EN")
    a.op("LDX", 0, "#")
    a.label("EN_LP")
    a.op("LDA", EX, "zpx"); a.op("CLC"); a.op("ADC", EDX, "zpx"); a.op("STA", EX, "zpx")
    a.op("CMP", 20, "#"); a.op("BCC", "EN_REV")
    a.op("CMP", 154, "#"); a.op("BCC", "EN_YMV")
    a.label("EN_REV")
    a.op("LDA", 0, "#"); a.op("SEC"); a.op("SBC", EDX, "zpx"); a.op("STA", EDX, "zpx")
    a.op("LDA", EY, "zpx"); a.op("CLC"); a.op("ADC", 6, "#"); a.op("STA", EY, "zpx")
    a.op("CMP", 210, "#"); a.op("BCC", "EN_YMV")
    a.op("LDA", 64, "#"); a.op("STA", EY, "zpx")
    a.label("EN_YMV")
    # Check bullet hit enemy X
    a.op("LDA", BX, "zp"); a.op("BEQ", "EN_NEXT")
    a.op("SEC"); a.op("SBC", EX, "zpx")
    a.op("CLC"); a.op("ADC", 8, "#")
    a.op("CMP", 17, "#"); a.op("BCS", "EN_NEXT")
    a.op("LDA", BY, "zp"); a.op("SEC"); a.op("SBC", EY, "zpx")
    a.op("CLC"); a.op("ADC", 10, "#")
    a.op("CMP", 21, "#"); a.op("BCS", "EN_NEXT")
    # HIT!
    a.op("LDA", 0, "#"); a.op("STA", BX, "zp")
    a.op("LDA", 64, "#"); a.op("STA", EY, "zpx")
    a.op("LDA", 0xD41B, "abs"); a.op("AND", 0x7F, "#"); a.op("CLC"); a.op("ADC", 24, "#")
    a.op("STA", EX, "zpx")
    a.op("INC", SCORE_L, "zp")
    a.op("LDA", 7, "#"); a.op("STA", FLASH, "zp")
    # SID Voice 3 noise boom!
    a.op("LDA", 0x12, "#"); a.op("STA", 0xD40F, "abs")
    a.op("LDA", 0x80, "#"); a.op("STA", 0xD412, "abs")
    a.op("LDA", 0x81, "#"); a.op("STA", 0xD412, "abs")
    a.op("LDA", 12, "#"); a.op("STA", SFX_TMR, "zp")
    a.label("EN_NEXT")
    a.op("INX"); a.op("CPX", 4, "#"); a.op("BNE", "EN_LP")

    # Enemy shot logic
    a.op("LDA", EBX, "zp"); a.op("BNE", "MV_EB")
    a.op("LDA", FRAME, "zp"); a.op("AND", 31, "#"); a.op("BNE", "SFX_DEC")
    a.op("LDA", FRAME, "zp"); a.op("LSR", None, "A"); a.op("LSR", None, "A"); a.op("AND", 3, "#"); a.op("TAX")
    a.op("LDA", EX, "zpx"); a.op("STA", EBX, "zp")
    a.op("LDA", EY, "zpx"); a.op("CLC"); a.op("ADC", 10, "#"); a.op("STA", EBY, "zp")
    a.op("JMP", "SFX_DEC", "abs")
    a.label("MV_EB")
    a.op("LDA", EBY, "zp"); a.op("CLC"); a.op("ADC", 3, "#"); a.op("STA", EBY, "zp")
    a.op("CMP", 242, "#"); a.op("BCC", "CHK_PHIT")
    a.op("LDA", 0, "#"); a.op("STA", EBX, "zp"); a.op("JMP", "SFX_DEC", "abs")
    a.label("CHK_PHIT")
    a.op("CMP", 214, "#"); a.op("BCC", "SFX_DEC")
    a.op("LDA", EBX, "zp"); a.op("SEC"); a.op("SBC", PX, "zp")
    a.op("CLC"); a.op("ADC", 7, "#"); a.op("CMP", 15, "#"); a.op("BCS", "SFX_DEC")
    # Player hit!
    a.op("LDA", 0, "#"); a.op("STA", EBX, "zp")
    a.op("LDA", 2, "#"); a.op("STA", FLASH, "zp")
    a.op("DEC", LIVES, "zp")
    a.op("BNE", "SFX_DEC")
    a.op("JMP", "RESET_GAME", "abs")

    # Decay SFX & advance SID music every 10 frames
    a.label("SFX_DEC")
    a.op("LDA", SFX_TMR, "zp"); a.op("BEQ", "MUSIC_UPD")
    a.op("DEC", SFX_TMR, "zp"); a.op("BNE", "MUSIC_UPD")
    a.op("LDA", 0x00, "#"); a.op("STA", 0xD412, "abs")

    a.label("MUSIC_UPD")
    a.op("LDA", FRAME, "zp"); a.op("AND", 0x0F, "#"); a.op("BNE", "UPD_SPR")
    a.op("INC", MUSIC_I, "zp")
    a.op("LDA", MUSIC_I, "zp"); a.op("AND", 0x07, "#"); a.op("TAX")
    a.op("LDA", "MEL_LO", "absx"); a.op("STA", 0xD400, "abs")
    a.op("LDA", "MEL_HI", "absx"); a.op("STA", 0xD401, "abs")
    a.op("LDA", 0x40, "#"); a.op("STA", 0xD404, "abs")
    a.op("LDA", 0x41, "#"); a.op("STA", 0xD404, "abs")
    a.op("LDA", "BS_LO", "absx"); a.op("STA", 0xD407, "abs")
    a.op("LDA", "BS_HI", "absx"); a.op("STA", 0xD408, "abs")
    a.op("LDA", 0x20, "#"); a.op("STA", 0xD40B, "abs")
    a.op("LDA", 0x21, "#"); a.op("STA", 0xD40B, "abs")

    # Update all VIC-II sprite positions & enable mask
    a.label("UPD_SPR")
    a.op("LDA", 0, "#"); a.op("STA", 0xD010, "abs")
    # Sprite 0: Player (X = PX*2, Y = 224)
    a.op("LDA", PX, "zp"); a.op("ASL", None, "A"); a.op("STA", 0xD000, "abs")
    a.op("BCC", "P_NH"); a.op("LDA", 1, "#"); a.op("ORA", 0xD010, "abs"); a.op("STA", 0xD010, "abs")
    a.label("P_NH")
    a.op("LDA", 224, "#"); a.op("STA", 0xD001, "abs")

    # Sprites 1..4: Enemies
    a.op("LDX", 0, "#")
    a.label("SP_EN")
    a.op("TXA"); a.op("ASL", None, "A"); a.op("TAY")
    a.op("LDA", EX, "zpx"); a.op("ASL", None, "A"); a.op("STA", 0xD002, "absy")
    a.op("BCC", "E_NH")
    a.op("LDA", "EBITS", "absx"); a.op("ORA", 0xD010, "abs"); a.op("STA", 0xD010, "abs")
    a.label("E_NH")
    a.op("LDA", EY, "zpx"); a.op("STA", 0xD003, "absy")
    a.op("INX"); a.op("CPX", 4, "#"); a.op("BNE", "SP_EN")

    # Enable mask starts with 0x1F (player + 4 aliens)
    a.op("LDA", 0x1F, "#"); a.op("STA", 0x2F, "zp")
    # Sprite 5: Laser
    a.op("LDA", BX, "zp"); a.op("BEQ", "NO_B5")
    a.op("ASL", None, "A"); a.op("STA", 0xD00A, "abs")
    a.op("BCC", "B5_NH"); a.op("LDA", 0x20, "#"); a.op("ORA", 0xD010, "abs"); a.op("STA", 0xD010, "abs")
    a.label("B5_NH")
    a.op("LDA", BY, "zp"); a.op("STA", 0xD00B, "abs")
    a.op("LDA", 0x20, "#"); a.op("ORA", 0x2F, "zp"); a.op("STA", 0x2F, "zp")
    a.label("NO_B5")
    # Sprite 6: Enemy shot
    a.op("LDA", EBX, "zp"); a.op("BEQ", "NO_B6")
    a.op("ASL", None, "A"); a.op("STA", 0xD00C, "abs")
    a.op("BCC", "B6_NH"); a.op("LDA", 0x40, "#"); a.op("ORA", 0xD010, "abs"); a.op("STA", 0xD010, "abs")
    a.label("B6_NH")
    a.op("LDA", EBY, "zp"); a.op("STA", 0xD00D, "abs")
    a.op("LDA", 0x40, "#"); a.op("ORA", 0x2F, "zp"); a.op("STA", 0x2F, "zp")
    a.label("NO_B6")
    a.op("LDA", 0x2F, "zp"); a.op("STA", 0xD015, "abs")

    # Update Score (2 decimal digits at $0415..$0417) & Lives ($0421)
    a.op("LDA", SCORE_L, "zp"); a.op("LDX", 0, "#")
    a.label("DIV10")
    a.op("CMP", 10, "#"); a.op("BCC", "DIV_D")
    a.op("SEC"); a.op("SBC", 10, "#"); a.op("INX"); a.op("JMP", "DIV10", "abs")
    a.label("DIV_D")
    a.op("CLC"); a.op("ADC", 0x30, "#"); a.op("STA", 0x0417, "abs")
    a.op("TXA"); a.op("CLC"); a.op("ADC", 0x30, "#"); a.op("STA", 0x0416, "abs")
    a.op("LDA", LIVES, "zp"); a.op("CLC"); a.op("ADC", 0x30, "#"); a.op("STA", 0x0421, "abs")
    a.op("JMP", "MAIN_LP", "abs")

    # Data tables
    a.label("EN_X0"); a.db(36, 72, 108, 140)
    a.label("EN_Y0"); a.db(68, 86, 68, 96)
    a.label("EN_D0"); a.db(1, 0xFF, 1, 0xFF)
    a.label("EBITS"); a.db(0x02, 0x04, 0x08, 0x10)
    a.label("STAR_OFS"); a.db(3, 19, 34, 47, 62, 79, 95, 111, 128, 143, 158, 177, 193, 212, 229, 244)
    a.label("HUD_TXT"); a.db(ascii_to_sc("C64 STARFIGHTER  SC:000   LIVES:3       "))
    mel = [4411, 5246, 6609, 5246, 7418, 6609, 5888, 5246]  # C-Eb-G-Eb-A-G-F-Eb synthwave!
    bs  = [1103, 1103, 1311, 1311, 1472, 1472, 1652, 1472]
    a.label("MEL_LO"); a.db(*[v & 0xFF for v in mel])
    a.label("MEL_HI"); a.db(*[v >> 8 for v in mel])
    a.label("BS_LO");  a.db(*[v & 0xFF for v in bs])
    a.label("BS_HI");  a.db(*[v >> 8 for v in bs])

    def pack_spr(rows21):
        out = bytearray()
        for w in rows21:
            out.extend([(w >> 16) & 0xFF, (w >> 8) & 0xFF, w & 0xFF])
        out.append(0)
        return bytes(out)

    ship = [
        0x001800, 0x001800, 0x003C00, 0x003C00, 0x007E00, 0x00FF00, 0x01FF80,
        0x03DBC0, 0x07FFE0, 0x0FFFF0, 0x1FFFF8, 0x3FFFFC, 0x7FFFFE, 0x7E7E7E,
        0x7C3C3E, 0x703C0E, 0x601806, 0x001800, 0x003C00, 0x000000, 0x000000,
    ]
    alien = [
        0x007E00, 0x03FFC0, 0x0FFFF0, 0x3FFFFC, 0x7E7E7E, 0xFFFFFF, 0xFF99FF,
        0xFFFFFF, 0x7FFFFE, 0x3FFFFC, 0x0FFFF0, 0x03C3C0, 0x0F00F0, 0x1C0038,
        0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
    ]
    laser = [
        0x003C00, 0x003C00, 0x003C00, 0x003C00, 0x003C00, 0x003C00, 0x003C00,
        0x003C00, 0x001800, 0x001800, 0x000000, 0x000000, 0x000000, 0x000000,
        0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
    ]
    eshot = [
        0x001800, 0x007E00, 0x00FF00, 0x00FF00, 0x007E00, 0x001800, 0x000000,
        0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
        0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
    ]
    a.label("SPR_DATA")
    a.db(pack_spr(ship), pack_spr(alien), pack_spr(laser), pack_spr(eshot))

    ml = a.resolve()
    return struct.pack("<H", 0x0801) + stub + ml


# =============================================================================
# 5. Bundled Game 2: C64DUEL.PRG (2P Neon Tank Duel — Port 2 vs Port 1 + [NET2P]!)
# =============================================================================
def build_c64duel_prg() -> bytes:
    stub = make_prg_stub(0x080D)
    a = Asm6502(0x080D)

    P1X, P1Y, P1D = 0x20, 0x21, 0x22
    P2X, P2Y, P2D = 0x23, 0x24, 0x25
    B1X, B1Y, B1DX, B1DY = 0x26, 0x27, 0x28, 0x29
    B2X, B2Y, B2DX, B2DY = 0x2A, 0x2B, 0x2C, 0x2D
    SC1, SC2, FL, SFX = 0x2E, 0x2F, 0x30, 0x31

    a.label("START")
    a.op("SEI")
    a.op("LDA", 0x1B, "#"); a.op("STA", 0xD011, "abs")
    a.op("LDA", 0xC8, "#"); a.op("STA", 0xD016, "abs")
    a.op("LDA", 0x14, "#"); a.op("STA", 0xD018, "abs")
    a.op("LDA", 11, "#"); a.op("STA", 0xD020, "abs")  # Dark gray border
    a.op("LDA", 0, "#");  a.op("STA", 0xD021, "abs")  # Black arena

    # Clear screen + draw arena walls
    a.op("LDX", 0, "#")
    a.label("CLR")
    a.op("LDA", 0x20, "#")
    a.op("STA", 0x0400, "absx"); a.op("STA", 0x0500, "absx")
    a.op("STA", 0x0600, "absx"); a.op("STA", 0x0700, "absx")
    a.op("LDA", 14, "#")
    a.op("STA", 0xD800, "absx"); a.op("STA", 0xD900, "absx")
    a.op("STA", 0xDA00, "absx"); a.op("STA", 0xDB00, "absx")
    a.op("INX"); a.op("BNE", "CLR")

    # HUD + Top/Bottom walls + Center Pillars
    a.op("LDX", 0, "#")
    a.label("WALLS")
    a.op("LDA", "HUD2", "absx"); a.op("STA", 0x0400, "absx")
    a.op("LDA", 1, "#"); a.op("STA", 0xD800, "absx")
    a.op("LDA", 96, "#")
    a.op("STA", 0x0400 + 40, "absx"); a.op("STA", 0x0400 + 24 * 40, "absx")
    a.op("LDA", 6, "#")
    a.op("STA", 0xD800 + 40, "absx"); a.op("STA", 0xD800 + 24 * 40, "absx")
    a.op("INX"); a.op("CPX", 40, "#"); a.op("BNE", "WALLS")

    # Center barriers (rows 9..15, col 19..20)
    a.op("LDA", 96, "#")
    for r in (8, 9, 10, 14, 15, 16):
        a.op("STA", 0x0400 + r * 40 + 19, "abs")
        a.op("STA", 0x0400 + r * 40 + 20, "abs")
        a.op("LDA", 14, "#")
        a.op("STA", 0xD800 + r * 40 + 19, "abs")
        a.op("STA", 0xD800 + r * 40 + 20, "abs")
        a.op("LDA", 96, "#")

    # Copy sprites: tank(128) & shell(129) to $2000/$2040
    a.op("LDX", 0, "#")
    a.label("SCP")
    a.op("LDA", "TANK_SPR", "absx"); a.op("STA", 0x2000, "absx")
    a.op("INX"); a.op("CPX", 128, "#"); a.op("BNE", "SCP")

    a.op("LDA", 128, "#"); a.op("STA", 0x07F8, "abs"); a.op("STA", 0x07F9, "abs")
    a.op("LDA", 129, "#"); a.op("STA", 0x07FA, "abs"); a.op("STA", 0x07FB, "abs")
    a.op("LDA", 3, "#");  a.op("STA", 0xD027, "abs")   # P1 Cyan
    a.op("LDA", 10, "#"); a.op("STA", 0xD028, "abs")   # P2 Light Red
    a.op("LDA", 7, "#");  a.op("STA", 0xD029, "abs")   # B1 Yellow
    a.op("LDA", 1, "#");  a.op("STA", 0xD02A, "abs")   # B2 White

    # Init SID
    a.op("LDA", 0x06, "#"); a.op("STA", 0xD405, "abs"); a.op("LDA", 0x26, "#"); a.op("STA", 0xD406, "abs")
    a.op("LDA", 0x06, "#"); a.op("STA", 0xD40C, "abs"); a.op("LDA", 0x26, "#"); a.op("STA", 0xD40D, "abs")
    a.op("LDA", 0x0F, "#"); a.op("STA", 0xD418, "abs")

    a.op("LDA", 0, "#"); a.op("STA", SC1, "zp"); a.op("STA", SC2, "zp")

    a.label("ROUND_INIT")
    a.op("LDA", 32, "#");  a.op("STA", P1X, "zp")
    a.op("LDA", 140, "#"); a.op("STA", P1Y, "zp")
    a.op("LDA", 3, "#");   a.op("STA", P1D, "zp")  # right
    a.op("LDA", 142, "#"); a.op("STA", P2X, "zp")
    a.op("LDA", 140, "#"); a.op("STA", P2Y, "zp")
    a.op("LDA", 2, "#");   a.op("STA", P2D, "zp")  # left
    a.op("LDA", 0, "#")
    a.op("STA", B1X, "zp"); a.op("STA", B2X, "zp"); a.op("STA", FL, "zp"); a.op("STA", SFX, "zp")

    a.label("LOOP")
    a.label("WV1")
    a.op("LDA", 0xD012, "abs"); a.op("CMP", 248, "#"); a.op("BCC", "WV1")
    a.label("WV2")
    a.op("LDA", 0xD012, "abs"); a.op("CMP", 248, "#"); a.op("BCS", "WV2")

    a.op("LDA", FL, "zp"); a.op("BEQ", "NOFL")
    a.op("DEC", FL, "zp"); a.op("LDA", FL, "zp"); a.op("STA", 0xD020, "abs")
    a.label("NOFL")
    a.op("LDA", SFX, "zp"); a.op("BEQ", "P1_IN")
    a.op("DEC", SFX, "zp"); a.op("BNE", "P1_IN")
    a.op("LDA", 0, "#"); a.op("STA", 0xD404, "abs"); a.op("STA", 0xD40B, "abs")

    # P1 (Joystick Port 2 = $DC00)
    a.label("P1_IN")
    a.op("LDA", 0xDC00, "abs"); a.op("STA", 0x32, "zp")
    a.op("AND", 1, "#"); a.op("BNE", "P1_D")
    a.op("LDA", P1Y, "zp"); a.op("CMP", 72, "#"); a.op("BCC", "P1_D")
    a.op("DEC", P1Y, "zp"); a.op("DEC", P1Y, "zp"); a.op("LDA", 0, "#"); a.op("STA", P1D, "zp")
    a.label("P1_D")
    a.op("LDA", 0x32, "zp"); a.op("AND", 2, "#"); a.op("BNE", "P1_L")
    a.op("LDA", P1Y, "zp"); a.op("CMP", 218, "#"); a.op("BCS", "P1_L")
    a.op("INC", P1Y, "zp"); a.op("INC", P1Y, "zp"); a.op("LDA", 1, "#"); a.op("STA", P1D, "zp")
    a.label("P1_L")
    a.op("LDA", 0x32, "zp"); a.op("AND", 4, "#"); a.op("BNE", "P1_R")
    a.op("LDA", P1X, "zp"); a.op("CMP", 20, "#"); a.op("BCC", "P1_R")
    a.op("DEC", P1X, "zp"); a.op("LDA", 2, "#"); a.op("STA", P1D, "zp")
    a.label("P1_R")
    a.op("LDA", 0x32, "zp"); a.op("AND", 8, "#"); a.op("BNE", "P1_F")
    a.op("LDA", P1X, "zp"); a.op("CMP", 156, "#"); a.op("BCS", "P1_F")
    a.op("INC", P1X, "zp"); a.op("LDA", 3, "#"); a.op("STA", P1D, "zp")
    a.label("P1_F")
    a.op("LDA", 0x32, "zp"); a.op("AND", 16, "#"); a.op("BNE", "P2_IN")
    a.op("LDA", B1X, "zp"); a.op("BNE", "P2_IN")
    a.op("LDA", P1X, "zp"); a.op("STA", B1X, "zp")
    a.op("LDA", P1Y, "zp"); a.op("STA", B1Y, "zp")
    a.op("LDX", P1D, "zp")
    a.op("LDA", "DX_T", "absx"); a.op("STA", B1DX, "zp")
    a.op("LDA", "DY_T", "absx"); a.op("STA", B1DY, "zp")
    a.op("LDA", 0x22, "#"); a.op("STA", 0xD401, "abs")
    a.op("LDA", 0x41, "#"); a.op("STA", 0xD404, "abs")
    a.op("LDA", 8, "#"); a.op("STA", SFX, "zp")

    # P2 (Joystick Port 1 = $DC01)
    a.label("P2_IN")
    a.op("LDA", 0xDC01, "abs"); a.op("STA", 0x32, "zp")
    a.op("AND", 1, "#"); a.op("BNE", "P2_D")
    a.op("LDA", P2Y, "zp"); a.op("CMP", 72, "#"); a.op("BCC", "P2_D")
    a.op("DEC", P2Y, "zp"); a.op("DEC", P2Y, "zp"); a.op("LDA", 0, "#"); a.op("STA", P2D, "zp")
    a.label("P2_D")
    a.op("LDA", 0x32, "zp"); a.op("AND", 2, "#"); a.op("BNE", "P2_L")
    a.op("LDA", P2Y, "zp"); a.op("CMP", 218, "#"); a.op("BCS", "P2_L")
    a.op("INC", P2Y, "zp"); a.op("INC", P2Y, "zp"); a.op("LDA", 1, "#"); a.op("STA", P2D, "zp")
    a.label("P2_L")
    a.op("LDA", 0x32, "zp"); a.op("AND", 4, "#"); a.op("BNE", "P2_R")
    a.op("LDA", P2X, "zp"); a.op("CMP", 20, "#"); a.op("BCC", "P2_R")
    a.op("DEC", P2X, "zp"); a.op("LDA", 2, "#"); a.op("STA", P2D, "zp")
    a.label("P2_R")
    a.op("LDA", 0x32, "zp"); a.op("AND", 8, "#"); a.op("BNE", "P2_F")
    a.op("LDA", P2X, "zp"); a.op("CMP", 156, "#"); a.op("BCS", "P2_F")
    a.op("INC", P2X, "zp"); a.op("LDA", 3, "#"); a.op("STA", P2D, "zp")
    a.label("P2_F")
    a.op("LDA", 0x32, "zp"); a.op("AND", 16, "#"); a.op("BNE", "MV_B1")
    a.op("LDA", B2X, "zp"); a.op("BNE", "MV_B1")
    a.op("LDA", P2X, "zp"); a.op("STA", B2X, "zp")
    a.op("LDA", P2Y, "zp"); a.op("STA", B2Y, "zp")
    a.op("LDX", P2D, "zp")
    a.op("LDA", "DX_T", "absx"); a.op("STA", B2DX, "zp")
    a.op("LDA", "DY_T", "absx"); a.op("STA", B2DY, "zp")
    a.op("LDA", 0x1A, "#"); a.op("STA", 0xD408, "abs")
    a.op("LDA", 0x21, "#"); a.op("STA", 0xD40B, "abs")
    a.op("LDA", 8, "#"); a.op("STA", SFX, "zp")

    # Move B1 & check P2 hit
    a.label("MV_B1")
    a.op("LDA", B1X, "zp"); a.op("BEQ", "MV_B2")
    a.op("CLC"); a.op("ADC", B1DX, "zp"); a.op("STA", B1X, "zp")
    a.op("CMP", 16, "#"); a.op("BCC", "KILL_B1")
    a.op("CMP", 162, "#"); a.op("BCS", "KILL_B1")
    a.op("LDA", B1Y, "zp"); a.op("CLC"); a.op("ADC", B1DY, "zp"); a.op("STA", B1Y, "zp")
    a.op("CMP", 66, "#"); a.op("BCC", "KILL_B1")
    a.op("CMP", 232, "#"); a.op("BCS", "KILL_B1")
    a.op("LDA", B1X, "zp"); a.op("SEC"); a.op("SBC", P2X, "zp")
    a.op("CLC"); a.op("ADC", 6, "#"); a.op("CMP", 13, "#"); a.op("BCS", "MV_B2")
    a.op("LDA", B1Y, "zp"); a.op("SEC"); a.op("SBC", P2Y, "zp")
    a.op("CLC"); a.op("ADC", 10, "#"); a.op("CMP", 21, "#"); a.op("BCS", "MV_B2")
    a.op("INC", SC1, "zp"); a.op("LDA", 3, "#"); a.op("STA", FL, "zp")
    a.op("LDA", 0x10, "#"); a.op("STA", 0xD401, "abs"); a.op("LDA", 0x81, "#"); a.op("STA", 0xD404, "abs")
    a.op("LDA", 14, "#"); a.op("STA", SFX, "zp")
    a.op("JMP", "ROUND_INIT", "abs")
    a.label("KILL_B1")
    a.op("LDA", 0, "#"); a.op("STA", B1X, "zp")

    # Move B2 & check P1 hit
    a.label("MV_B2")
    a.op("LDA", B2X, "zp"); a.op("BEQ", "DRAW_SP")
    a.op("CLC"); a.op("ADC", B2DX, "zp"); a.op("STA", B2X, "zp")
    a.op("CMP", 16, "#"); a.op("BCC", "KILL_B2")
    a.op("CMP", 162, "#"); a.op("BCS", "KILL_B2")
    a.op("LDA", B2Y, "zp"); a.op("CLC"); a.op("ADC", B2DY, "zp"); a.op("STA", B2Y, "zp")
    a.op("CMP", 66, "#"); a.op("BCC", "KILL_B2")
    a.op("CMP", 232, "#"); a.op("BCS", "KILL_B2")
    a.op("LDA", B2X, "zp"); a.op("SEC"); a.op("SBC", P1X, "zp")
    a.op("CLC"); a.op("ADC", 6, "#"); a.op("CMP", 13, "#"); a.op("BCS", "DRAW_SP")
    a.op("LDA", B2Y, "zp"); a.op("SEC"); a.op("SBC", P1Y, "zp")
    a.op("CLC"); a.op("ADC", 10, "#"); a.op("CMP", 21, "#"); a.op("BCS", "DRAW_SP")
    a.op("INC", SC2, "zp"); a.op("LDA", 2, "#"); a.op("STA", FL, "zp")
    a.op("LDA", 0x10, "#"); a.op("STA", 0xD408, "abs"); a.op("LDA", 0x81, "#"); a.op("STA", 0xD40B, "abs")
    a.op("LDA", 14, "#"); a.op("STA", SFX, "zp")
    a.op("JMP", "ROUND_INIT", "abs")
    a.label("KILL_B2")
    a.op("LDA", 0, "#"); a.op("STA", B2X, "zp")

    # Write VIC-II sprite registers
    a.label("DRAW_SP")
    a.op("LDA", 0, "#"); a.op("STA", 0xD010, "abs")
    a.op("LDA", 0x03, "#"); a.op("STA", 0x33, "zp")
    for idx, (vx, vy, bit) in enumerate([(P1X, P1Y, 1), (P2X, P2Y, 2), (B1X, B1Y, 4), (B2X, B2Y, 8)]):
        lbl_nh = f"NH_{idx}"
        lbl_sk = f"SK_{idx}"
        if idx >= 2:
            a.op("LDA", vx, "zp"); a.op("BEQ", lbl_sk)
            a.op("LDA", bit, "#"); a.op("ORA", 0x33, "zp"); a.op("STA", 0x33, "zp")
        a.op("LDA", vx, "zp"); a.op("ASL", None, "A"); a.op("STA", 0xD000 + idx * 2, "abs")
        a.op("BCC", lbl_nh)
        a.op("LDA", bit, "#"); a.op("ORA", 0xD010, "abs"); a.op("STA", 0xD010, "abs")
        a.label(lbl_nh)
        a.op("LDA", vy, "zp"); a.op("STA", 0xD001 + idx * 2, "abs")
        a.label(lbl_sk)
    a.op("LDA", 0x33, "zp"); a.op("STA", 0xD015, "abs")

    # Update P1/P2 score digits on row 0
    a.op("LDA", SC1, "zp"); a.op("AND", 15, "#"); a.op("CLC"); a.op("ADC", 0x30, "#"); a.op("STA", 0x0407, "abs")
    a.op("LDA", SC2, "zp"); a.op("AND", 15, "#"); a.op("CLC"); a.op("ADC", 0x30, "#"); a.op("STA", 0x0426, "abs")
    a.op("JMP", "LOOP", "abs")

    a.label("DX_T"); a.db(0, 0, 0xFD, 3)
    a.label("DY_T"); a.db(0xFA, 6, 0, 0)
    a.label("HUD2"); a.db(ascii_to_sc("  P1:  0     C64 TANK DUEL     P2:  0   "))

    tank = [
        0x000000, 0x000000, 0x3FFFFC, 0x7FFFFE, 0x7E007E, 0x7FFFFE, 0x07FFE0,
        0x0FFFF0, 0x0FF3F0, 0x0FFFFF, 0x0FFFFF, 0x0FF3F0, 0x0FFFF0, 0x07FFE0,
        0x7FFFFE, 0x7E007E, 0x7FFFFE, 0x3FFFFC, 0x000000, 0x000000, 0x000000,
    ]
    shell = [
        0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
        0x003C00, 0x007E00, 0x007E00, 0x007E00, 0x003C00, 0x000000, 0x000000,
        0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
    ]
    def pack_spr(rows21):
        out = bytearray()
        for w in rows21:
            out.extend([(w >> 16) & 0xFF, (w >> 8) & 0xFF, w & 0xFF])
        out.append(0)
        return bytes(out)

    a.label("TANK_SPR")
    a.db(pack_spr(tank), pack_spr(shell))

    return struct.pack("<H", 0x0801) + stub + a.resolve()


def emit_c_array(name: str, data: bytes) -> str:
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i:i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def main():
    font = build_petscii_font_4x8()
    kernal = build_open_kernal()
    star_prg = build_c64star_prg()
    duel_prg = build_c64duel_prg()

    hdr = [
        "/* Auto-generated by tools/gen_c64_assets.py. Do not edit by hand. */",
        "#pragma once",
        "#include <stdint.h>",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "",
        f"#define C64_FONT_BYTES {len(font)}",
        f"#define C64_OPEN_KERNAL_BYTES {len(kernal)}",
        "",
        emit_c_array("c64_font_4x8", font),
        "",
        emit_c_array("c64_open_kernal", kernal),
        "",
    ]
    (ROOT / "c64_os_gen.h").write_text("\n".join(hdr), encoding="utf-8")
    (ROOT / "default" / "C64STAR.PRG").write_bytes(star_prg)
    (ROOT / "default" / "C64DUEL.PRG").write_bytes(duel_prg)
    print(f"Generated c64_os_gen.h (font={len(font)} B, open_kernal={len(kernal)} B)")
    print(f"Generated default/C64STAR.PRG ({len(star_prg)} B)")
    print(f"Generated default/C64DUEL.PRG ({len(duel_prg)} B)")


if __name__ == "__main__":
    main()
