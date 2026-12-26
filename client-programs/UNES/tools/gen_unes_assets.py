#!/usr/bin/env python3
"""
Generate UNES assets:
  1. nes_io_vm_gen.h      (compiles nes_io_vm.c with vmcc.py + embeds PROGMEM code & data init)
  2. nes_os_gen.h         (built-in 4 KiB Open NES Test Cart + 2 KiB CHR tiles)
  3. default/NESJUMP.NES  (24,592 B iNES Mapper 0 1P platformer with real Sprite-0 HUD split!)
  4. default/NESDUEL.NES  (24,592 B iNES Mapper 0 2P arena using $4016 P1 + $4017 P2 for [NET2P])
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
VMCC = REPO / "custom-firmware" / "tools" / "vmcc" / "vmcc.py"

# =============================================================================
# 1. 2bpp NES CHR Tile Builder + Crisp 5x7 Font
# =============================================================================
FONT_CHARS = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-!:./"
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

def tile_2bpp(rows):
    """Convert 8 strings of 8 chars ('0'..'3') into 16-byte NES 2bpp CHR tile."""
    p0 = bytearray(8)
    p1 = bytearray(8)
    for y in range(8):
        s = rows[y]
        b0 = b1 = 0
        for x in range(8):
            c = int(s[x])
            bit = 1 << (7 - x)
            if c & 1: b0 |= bit
            if c & 2: b1 |= bit
        p0[y] = b0
        p1[y] = b1
    return bytes(p0) + bytes(p1)

def font_chr_tiles():
    """Generate 2bpp CHR tiles for FONT_CHARS (color 3 fg, 0 transparent)."""
    out = bytearray()
    for ch in FONT_CHARS:
        rows = FONT_5X7.get(ch, FONT_5X7[' '])
        p = bytes(rows) + b'\x00'
        out.extend(p)  # plane 0
        out.extend(p)  # plane 1 -> color 3!
    return bytes(out)

def encode_text(s):
    """Encode ASCII to tile indices starting at tile 64 (0-terminated)."""
    out = bytearray()
    for ch in s.upper():
        idx = FONT_CHARS.find(ch)
        if idx < 0: idx = 0
        out.append(64 + idx)
    out.append(0)
    return bytes(out)

# =============================================================================
# 2. Clean Two-Pass MOS 6502 Assembler
# =============================================================================
class Asm6502:
    def __init__(self, org=0xC000):
        self.org = org
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self):
        return self.org + len(self.buf)

    def label(self, name):
        self.labels[name] = self.pc

    def emit(self, *bs):
        self.buf.extend(b & 0xFF for b in bs)

    def db(self, *vals):
        for v in vals:
            if isinstance(v, (bytes, bytearray)):
                self.buf.extend(v)
            else:
                self.buf.append(v & 0xFF)

    def dw(self, *vals):
        for v in vals:
            self._u16(v)

    def _u16(self, v):
        if isinstance(v, str):
            self.fixups.append((len(self.buf), 'u16', v))
            self.buf.extend((0, 0))
        else:
            self.buf.extend((v & 0xFF, (v >> 8) & 0xFF))

    def _rel(self, target):
        self.fixups.append((len(self.buf), 'rel', target))
        self.buf.append(0)

    def pad_to(self, addr, fill=0xEA):
        n = addr - self.pc
        if n < 0:
            raise ValueError(f"pad_to({addr:#x}) overflow at PC={self.pc:#x}")
        self.buf.extend([fill] * n)

    # 6502 instructions
    def sei(self): self.emit(0x78)
    def cli(self): self.emit(0x58)
    def cld(self): self.emit(0xD8)
    def clc(self): self.emit(0x18)
    def sec(self): self.emit(0x38)
    def nop(self): self.emit(0xEA)
    def pha(self): self.emit(0x48)
    def pla(self): self.emit(0x68)
    def txa(self): self.emit(0x8A)
    def tya(self): self.emit(0x98)
    def tax(self): self.emit(0xAA)
    def tay(self): self.emit(0xA8)
    def txs(self): self.emit(0x9A)
    def inx(self): self.emit(0xE8)
    def dex(self): self.emit(0xCA)
    def iny(self): self.emit(0xC8)
    def dey(self): self.emit(0x88)
    def asl_a(self): self.emit(0x0A)
    def lsr_a(self): self.emit(0x4A)
    def rol_a(self): self.emit(0x2A)
    def ror_a(self): self.emit(0x6A)
    def rts(self): self.emit(0x60)
    def rti(self): self.emit(0x40)

    def lda_imm(self, n): self.emit(0xA9, n)
    def ldx_imm(self, n): self.emit(0xA2, n)
    def ldy_imm(self, n): self.emit(0xA0, n)
    def lda_zp(self, a):  self.emit(0xA5, a)
    def ldx_zp(self, a):  self.emit(0xA6, a)
    def ldy_zp(self, a):  self.emit(0xA4, a)
    def sta_zp(self, a):  self.emit(0x85, a)
    def stx_zp(self, a):  self.emit(0x86, a)
    def sty_zp(self, a):  self.emit(0x84, a)
    def inc_zp(self, a):  self.emit(0xE6, a)
    def dec_zp(self, a):  self.emit(0xC6, a)
    def asl_zp(self, a):  self.emit(0x06, a)
    def lsr_zp(self, a):  self.emit(0x46, a)
    def rol_zp(self, a):  self.emit(0x26, a)

    def lda_abs(self, a):  self.emit(0xAD); self._u16(a)
    def ldx_abs(self, a):  self.emit(0xAE); self._u16(a)
    def ldy_abs(self, a):  self.emit(0xAC); self._u16(a)
    def sta_abs(self, a):  self.emit(0x8D); self._u16(a)
    def stx_abs(self, a):  self.emit(0x8E); self._u16(a)
    def sty_abs(self, a):  self.emit(0x8C); self._u16(a)
    def lda_absx(self, a): self.emit(0xBD); self._u16(a)
    def lda_absy(self, a): self.emit(0xB9); self._u16(a)
    def sta_absx(self, a): self.emit(0x9D); self._u16(a)
    def sta_absy(self, a): self.emit(0x99); self._u16(a)
    def bit_abs(self, a):  self.emit(0x2C); self._u16(a)

    def adc_imm(self, n):  self.emit(0x69, n)
    def adc_zp(self, a):   self.emit(0x65, a)
    def sbc_imm(self, n):  self.emit(0xE9, n)
    def sbc_zp(self, a):   self.emit(0xE5, a)
    def and_imm(self, n):  self.emit(0x29, n)
    def and_zp(self, a):   self.emit(0x25, a)
    def ora_imm(self, n):  self.emit(0x09, n)
    def ora_zp(self, a):   self.emit(0x05, a)
    def eor_imm(self, n):  self.emit(0x49, n)
    def eor_zp(self, a):   self.emit(0x45, a)
    def cmp_imm(self, n):  self.emit(0xC9, n)
    def cmp_zp(self, a):   self.emit(0xC5, a)
    def cpx_imm(self, n):  self.emit(0xE0, n)
    def cpy_imm(self, n):  self.emit(0xC0, n)

    def beq(self, t): self.emit(0xF0); self._rel(t)
    def bne(self, t): self.emit(0xD0); self._rel(t)
    def bcc(self, t): self.emit(0x90); self._rel(t)
    def bcs(self, t): self.emit(0xB0); self._rel(t)
    def bmi(self, t): self.emit(0x30); self._rel(t)
    def bpl(self, t): self.emit(0x10); self._rel(t)
    def bvc(self, t): self.emit(0x50); self._rel(t)
    def bvs(self, t): self.emit(0x70); self._rel(t)

    def jmp(self, t): self.emit(0x4C); self._u16(t)
    def jsr(self, t): self.emit(0x20); self._u16(t)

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
                    raise ValueError(f"Branch out of range ({disp}) to {target}")
                self.buf[off] = disp & 0xFF
        return bytes(self.buf)

def make_ines(prg_16k, chr_8k, mapper=0, vertical_mirror=True):
    """Build standard iNES v1 .NES binary."""
    assert len(prg_16k) % 16384 == 0
    assert len(chr_8k) % 8192 == 0
    hdr = bytearray(16)
    hdr[0:4] = b"NES\x1A"
    hdr[4] = len(prg_16k) // 16384
    hdr[5] = len(chr_8k) // 8192
    hdr[6] = ((mapper & 0x0F) << 4) | (1 if vertical_mirror else 0)
    hdr[7] = mapper & 0xF0
    return bytes(hdr) + prg_16k + chr_8k

# =============================================================================
# 3. Shared CHR Tileset (8 KiB: BG tiles 0..127 at $0000, Sprites at $0000)
# =============================================================================
def build_common_chr(size=8192):
    chr_buf = bytearray(size)
    tiles = {
        0: tile_2bpp(["00000000"] * 8), # Sky / backdrop
        1: tile_2bpp([ # Brick block (Mario style)
            "33333333", "32222221", "32222221", "11111111",
            "22213222", "22213222", "22213222", "11111111",
        ]),
        2: tile_2bpp([ # Ground cobblestone
            "33333331", "32222211", "32222212", "32222122",
            "32221222", "32212222", "11122222", "12222221",
        ]),
        3: tile_2bpp([ # Question block
            "33333331", "32222221", "32133121", "32221321",
            "32213221", "32222221", "32213221", "11111111",
        ]),
        4: tile_2bpp([ # Pipe top-left
            "13333333", "13222222", "13233222", "11111111",
            "01323222", "01323222", "01323222", "01323222",
        ]),
        5: tile_2bpp([ # Pipe top-right
            "33333321", "22222111", "22221111", "11111111",
            "22211110", "22211110", "22211110", "22211110",
        ]),
        6: tile_2bpp([ # Cloud
            "00033300", "00333330", "03333333", "33333333",
            "33333332", "02222220", "00000000", "00000000",
        ]),
        7: tile_2bpp([ # Solid HUD divider bar (opaque color 1 -> great for Sprite-0 Hit!)
            "11111111", "22222222", "33333333", "22222222",
            "11111111", "00000000", "00000000", "00000000",
        ]),
        8: tile_2bpp([ # Hero head (hat + face)
            "00111100", "01111111", "02233200", "23233320",
            "23223332", "22333222", "00333300", "00121100",
        ]),
        9: tile_2bpp([ # Hero body/legs A
            "01121100", "11121210", "33222233", "33232333",
            "00222200", "02200220", "22200222", "00000000",
        ]),
        10: tile_2bpp([ # Hero body/legs B
            "01121100", "01121100", "03222230", "00232300",
            "00222200", "00222200", "02222200", "00000000",
        ]),
        11: tile_2bpp([ # Spinning gold coin
            "00222200", "02333220", "23313322", "23313322",
            "23313322", "23313322", "02333220", "00222200",
        ]),
        12: tile_2bpp([ # Goomba enemy
            "00111100", "01111110", "11311311", "11211211",
            "11111111", "00333300", "02200220", "22200222",
        ]),
        13: tile_2bpp([ # Star sprite / P1 ship
            "00033000", "00322300", "33211233", "03211230",
            "00322300", "03200230", "32000023", "00000000",
        ]),
        14: tile_2bpp([ # P1 fighter (facing right)
            "22000000", "21110000", "21331100", "21333311",
            "21333311", "21331100", "21110000", "22000000",
        ]),
        15: tile_2bpp([ # P2 fighter (facing left)
            "00000022", "00001112", "00113312", "11333312",
            "11333312", "00113312", "00001112", "00000022",
        ]),
        16: tile_2bpp([ # Laser bolt
            "00000000", "00000000", "02222220", "23333332",
            "02222220", "00000000", "00000000", "00000000",
        ]),
        17: tile_2bpp([ # Neon arena wall
            "33333333", "31111113", "31222213", "31200213",
            "31200213", "31222213", "31111113", "33333333",
        ]),
    }
    for tid, data in tiles.items():
        chr_buf[tid * 16 : (tid + 1) * 16] = data
    fbytes = font_chr_tiles()
    chr_buf[64 * 16 : 64 * 16 + len(fbytes)] = fbytes
    return bytes(chr_buf)

# =============================================================================
# 4. Shared 6502 PPU / Controller / APU Helper Subroutines
# =============================================================================
def emit_nes_helpers(a):
    # read_pad1 -> $00 (bits 7..0 = A,B,Sel,Start,U,D,L,R shifted left into $00!)
    # Standard NES order: first read = A -> bit 7, ..., last read = Right -> bit 0!
    a.label("read_pads")
    a.lda_imm(1); a.sta_abs(0x4016)
    a.lda_imm(0); a.sta_abs(0x4016)
    a.ldx_imm(8)
    a.label("rp_lp")
    a.lda_abs(0x4016); a.lsr_a(); a.rol_zp(0x00)
    a.lda_abs(0x4017); a.lsr_a(); a.rol_zp(0x01)
    a.dex(); a.bne("rp_lp")
    a.rts()

    # wait_vblank: waits for NMI to increment $02
    a.label("wait_nmi")
    a.lda_zp(0x02)
    a.label("wn_lp")
    a.cmp_zp(0x02); a.beq("wn_lp")
    a.rts()

    # ppu_clear_nt: clears $2000-$27FF (2 nametables = 2048 B) to 0
    a.label("ppu_clear_nt")
    a.lda_abs(0x2002)
    a.lda_imm(0x20); a.sta_abs(0x2006)
    a.lda_imm(0x00); a.sta_abs(0x2006)
    a.ldy_imm(8); a.ldx_imm(0); a.lda_imm(0)
    a.label("pcn_lp")
    a.sta_abs(0x2007); a.inx(); a.bne("pcn_lp")
    a.dey(); a.bne("pcn_lp")
    a.rts()

    # ppu_load_pal: loads 32 bytes from pal_tbl -> $3F00
    a.label("ppu_load_pal")
    a.lda_abs(0x2002)
    a.lda_imm(0x3F); a.sta_abs(0x2006)
    a.lda_imm(0x00); a.sta_abs(0x2006)
    a.ldx_imm(0)
    a.label("plp_lp")
    a.lda_absx("pal_tbl"); a.sta_abs(0x2007)
    a.inx(); a.cpx_imm(32); a.bne("plp_lp")
    a.rts()

    # oam_clear: sets $0200-$02FF to $FF (offscreen)
    a.label("oam_clear")
    a.ldx_imm(0); a.lda_imm(0xFF)
    a.label("oc_lp")
    a.sta_absx(0x0200); a.inx(); a.bne("oc_lp")
    a.rts()

# =============================================================================
# 5. Built-in Open NES Test Cart (4 KiB PRG @ $F000-$FFFF)
# =============================================================================
def build_open_nes():
    a = Asm6502(0xF000)
    a.label("reset")
    a.sei(); a.cld(); a.ldx_imm(0xFF); a.txs()
    a.lda_imm(0x00); a.sta_abs(0x2000); a.sta_abs(0x2001)
    a.lda_imm(0x0F); a.sta_abs(0x4015) # Enable Pulse 1, Pulse 2, Tri, Noise

    a.jsr("ppu_clear_nt")
    a.jsr("ppu_load_pal")
    a.jsr("oam_clear")

    # Draw decorative brick borders (row 4 & row 24)
    for row in (4, 24):
        addr = 0x2000 + row * 32
        a.lda_abs(0x2002)
        a.lda_imm(addr >> 8); a.sta_abs(0x2006)
        a.lda_imm(addr & 0xFF); a.sta_abs(0x2006)
        a.ldx_imm(32); a.lda_imm(1)
        a.label(f"br_{row}")
        a.sta_abs(0x2007); a.dex(); a.bne(f"br_{row}")

    # Text lines
    texts = [
        (7,  6, "UNES NINTENDO NES"),
        (9,  6, "2C02 PPU + 2A03 APU"),
        (13, 5, "PRESS SELECT FOR ROMS"),
        (15, 5, "D-PAD: MOVE  A/B: SFX"),
        (18, 6, "NROM / UXROM / AXROM"),
    ]
    for idx, (row, col, txt) in enumerate(texts):
        addr = 0x2000 + row * 32 + col
        a.lda_abs(0x2002)
        a.lda_imm(addr >> 8); a.sta_abs(0x2006)
        a.lda_imm(addr & 0xFF); a.sta_abs(0x2006)
        a.ldx_imm(0)
        a.label(f"ot_lp_{idx}")
        a.lda_absx(f"otxt_{idx}"); a.beq(f"ot_dn_{idx}")
        a.sta_abs(0x2007); a.inx(); a.jmp(f"ot_lp_{idx}")
        a.label(f"ot_dn_{idx}")

    # Init star sprite position ($10=X, $11=Y) & play 2-note startup jingle
    a.lda_imm(124); a.sta_zp(0x10)
    a.lda_imm(170); a.sta_zp(0x11)
    a.lda_imm(0x98); a.sta_abs(0x4000) # Pulse 1 50% duty vol 8
    a.lda_imm(0xD5); a.sta_abs(0x4002) # C5
    a.lda_imm(0x28); a.sta_abs(0x4003)

    # Reset scroll & turn on PPU + NMI
    a.lda_imm(0); a.sta_abs(0x2005); a.sta_abs(0x2005)
    a.lda_imm(0x80); a.sta_abs(0x2000)
    a.lda_imm(0x1E); a.sta_abs(0x2001)

    a.label("main_lp")
    a.jsr("wait_nmi")
    a.jsr("read_pads")

    # D-Pad ($00 bits: 3=U, 2=D, 1=L, 0=R, 7=A, 6=B)
    a.lda_zp(0x00); a.and_imm(0x08); a.beq("no_u")
    a.lda_zp(0x11); a.cmp_imm(48); a.bcc("no_u"); a.sec(); a.sbc_imm(2); a.sta_zp(0x11)
    a.label("no_u")
    a.lda_zp(0x00); a.and_imm(0x04); a.beq("no_d")
    a.lda_zp(0x11); a.cmp_imm(184); a.bcs("no_d"); a.clc(); a.adc_imm(2); a.sta_zp(0x11)
    a.label("no_d")
    a.lda_zp(0x00); a.and_imm(0x02); a.beq("no_l")
    a.lda_zp(0x10); a.cmp_imm(16); a.bcc("no_l"); a.sec(); a.sbc_imm(2); a.sta_zp(0x10)
    a.label("no_l")
    a.lda_zp(0x00); a.and_imm(0x01); a.beq("no_r")
    a.lda_zp(0x10); a.cmp_imm(232); a.bcs("no_r"); a.clc(); a.adc_imm(2); a.sta_zp(0x10)
    a.label("no_r")
    a.lda_zp(0x00); a.and_imm(0x80); a.beq("no_a")
    a.lda_imm(0x9A); a.sta_abs(0x4000); a.lda_imm(0x90); a.sta_abs(0x4002); a.lda_imm(0x18); a.sta_abs(0x4003)
    a.label("no_a")
    a.lda_zp(0x00); a.and_imm(0x40); a.beq("no_b")
    a.lda_imm(0x81); a.sta_abs(0x4008); a.lda_imm(0xB0); a.sta_abs(0x400A); a.lda_imm(0x18); a.sta_abs(0x400B)
    a.label("no_b")

    # Update OAM sprite 0 (star tile 13)
    a.lda_zp(0x11); a.sta_abs(0x0200)
    a.lda_imm(13);  a.sta_abs(0x0201)
    a.lda_imm(0);   a.sta_abs(0x0202)
    a.lda_zp(0x10); a.sta_abs(0x0203)
    a.jmp("main_lp")

    a.label("nmi")
    a.pha()
    a.inc_zp(0x02)
    a.lda_imm(0x02); a.sta_abs(0x4014) # OAM DMA
    a.lda_imm(0); a.sta_abs(0x2005); a.sta_abs(0x2005)
    a.pla(); a.rti()

    a.label("irq"); a.rti()

    emit_nes_helpers(a)

    for idx, (_, _, txt) in enumerate(texts):
        a.label(f"otxt_{idx}"); a.db(encode_text(txt))

    a.label("pal_tbl")
    # 16 BG + 16 Sprite NES 2C02 palette bytes
    a.db(0x0F, 0x16, 0x27, 0x30,  0x0F, 0x11, 0x21, 0x30,  0x0F, 0x1A, 0x2A, 0x30,  0x0F, 0x00, 0x10, 0x30)
    a.db(0x0F, 0x16, 0x28, 0x30,  0x0F, 0x11, 0x21, 0x30,  0x0F, 0x1A, 0x2A, 0x30,  0x0F, 0x14, 0x24, 0x30)

    a.pad_to(0xFFFA)
    a.dw("nmi", "reset", "irq")
    return a.link()

# =============================================================================
# 6. Build NESJUMP.NES (1P Mario-Style Side-Scroller with REAL Sprite-0 Split!)
# =============================================================================
def build_nesjump():
    # Zero-page vars
    PAD1   = 0x00; PAD2 = 0x01; NMI_F = 0x02
    SX     = 0x10; NT_X = 0x11
    PY     = 0x12; PVY  = 0x13; PREV1 = 0x14
    COIN_X = 0x15; COIN_Y = 0x16
    EN_X   = 0x17; SCORE0 = 0x18; SCORE1 = 0x19; SCORE2 = 0x1A
    LIVES  = 0x1B; INVULN = 0x1C; MUS_I = 0x1D; MUS_T = 0x1E; RNG = 0x1F; FRAME = 0x20

    a = Asm6502(0xC000)
    a.label("reset")
    a.sei(); a.cld(); a.ldx_imm(0xFF); a.txs()
    a.lda_imm(0x00); a.sta_abs(0x2000); a.sta_abs(0x2001)
    a.lda_imm(0x0F); a.sta_abs(0x4015)

    a.jsr("ppu_clear_nt")
    a.jsr("ppu_load_pal")
    a.jsr("oam_clear")

    # Populate BOTH nametables ($2000 & $2400) for seamless 512px horizontal scroll!
    for nt_base in (0x2000, 0x2400):
        # Row 4 (Y=32): opaque divider bar (tile 7) -> Sprite-0 Hit line!
        addr = nt_base + 4 * 32
        a.lda_abs(0x2002); a.lda_imm(addr >> 8); a.sta_abs(0x2006); a.lda_imm(addr & 0xFF); a.sta_abs(0x2006)
        a.ldx_imm(32); a.lda_imm(7)
        a.label(f"div_{nt_base:x}")
        a.sta_abs(0x2007); a.dex(); a.bne(f"div_{nt_base:x}")

        # Row 7: fluffy clouds
        for c in (4, 14, 24):
            ad = nt_base + 7 * 32 + c
            a.lda_abs(0x2002); a.lda_imm(ad >> 8); a.sta_abs(0x2006); a.lda_imm(ad & 0xFF); a.sta_abs(0x2006)
            a.lda_imm(6); a.sta_abs(0x2007); a.sta_abs(0x2007)

        # Row 17: floating Mario bricks + question blocks!
        for c, t in ((8, 1), (9, 3), (10, 1), (20, 3), (21, 1), (22, 3)):
            ad = nt_base + 17 * 32 + c
            a.lda_abs(0x2002); a.lda_imm(ad >> 8); a.sta_abs(0x2006); a.lda_imm(ad & 0xFF); a.sta_abs(0x2006)
            a.lda_imm(t); a.sta_abs(0x2007)

        # Rows 22..23: green pipes!
        for c in (12, 26):
            for r in (22, 23):
                ad = nt_base + r * 32 + c
                a.lda_abs(0x2002); a.lda_imm(ad >> 8); a.sta_abs(0x2006); a.lda_imm(ad & 0xFF); a.sta_abs(0x2006)
                a.lda_imm(4); a.sta_abs(0x2007); a.lda_imm(5); a.sta_abs(0x2007)

        # Rows 24..26: solid cobblestone ground!
        for r in (24, 25, 26):
            ad = nt_base + r * 32
            a.lda_abs(0x2002); a.lda_imm(ad >> 8); a.sta_abs(0x2006); a.lda_imm(ad & 0xFF); a.sta_abs(0x2006)
            a.ldx_imm(32); a.lda_imm(2)
            a.label(f"gnd_{nt_base:x}_{r}")
            a.sta_abs(0x2007); a.dex(); a.bne(f"gnd_{nt_base:x}_{r}")

        # Set attribute tables: top HUD pal 0, sky/clouds pal 1, pipes pal 2, ground pal 0
        at = nt_base + 0x03C0
        a.lda_abs(0x2002); a.lda_imm(at >> 8); a.sta_abs(0x2006); a.lda_imm(at & 0xFF); a.sta_abs(0x2006)
        a.ldx_imm(16); a.lda_imm(0x55) # clouds pal 1
        a.label(f"at1_{nt_base:x}"); a.sta_abs(0x2007); a.dex(); a.bne(f"at1_{nt_base:x}")
        a.ldx_imm(24); a.lda_imm(0x00) # bricks pal 0
        a.label(f"at2_{nt_base:x}"); a.sta_abs(0x2007); a.dex(); a.bne(f"at2_{nt_base:x}")
        a.ldx_imm(8); a.lda_imm(0xAA)  # green pipes pal 2
        a.label(f"at3_{nt_base:x}"); a.sta_abs(0x2007); a.dex(); a.bne(f"at3_{nt_base:x}")
        a.ldx_imm(16); a.lda_imm(0x00) # ground pal 0
        a.label(f"at4_{nt_base:x}"); a.sta_abs(0x2007); a.dex(); a.bne(f"at4_{nt_base:x}")

    # Static HUD text on rows 2..3 (Y=16..31) in NT0 ($2000)
    for idx, (row, col, txt) in enumerate([(2, 2, "SUPER UZE BROS  W1-1"), (3, 2, "SCORE:000      LIVES:3")]):
        ad = 0x2000 + row * 32 + col
        a.lda_abs(0x2002); a.lda_imm(ad >> 8); a.sta_abs(0x2006); a.lda_imm(ad & 0xFF); a.sta_abs(0x2006)
        a.ldx_imm(0)
        a.label(f"jh_{idx}")
        a.lda_absx(f"jtxt_{idx}"); a.beq(f"jhd_{idx}")
        a.sta_abs(0x2007); a.inx(); a.jmp(f"jh_{idx}")
        a.label(f"jhd_{idx}")

    # Init state
    a.lda_imm(0)
    for z in (SX, NT_X, PVY, PREV1, SCORE0, SCORE1, SCORE2, INVULN, MUS_I, FRAME):
        a.sta_zp(z)
    a.lda_imm(175); a.sta_zp(PY) # ground standing Y
    a.lda_imm(3);   a.sta_zp(LIVES)
    a.lda_imm(210); a.sta_zp(COIN_X)
    a.lda_imm(150); a.sta_zp(COIN_Y)
    a.lda_imm(240); a.sta_zp(EN_X)
    a.lda_imm(1);   a.sta_zp(MUS_T)
    a.lda_imm(0x6D);a.sta_zp(RNG)

    # Sprite 0 = opaque coin/marker at (X=16, Y=31) overlapping divider bar row 4 (Y=32) for REAL Sprite-0 Hit!
    a.lda_imm(31); a.sta_abs(0x0200)
    a.lda_imm(7);  a.sta_abs(0x0201)
    a.lda_imm(0);  a.sta_abs(0x0202)
    a.lda_imm(16); a.sta_abs(0x0203)

    a.lda_imm(0x80); a.sta_abs(0x2000)
    a.lda_imm(0x1E); a.sta_abs(0x2001)

    # Main game loop
    a.label("loop")
    a.jsr("wait_nmi")

    # Wait for Sprite-0 Hit (bit 6 of $2002) then switch horizontal scroll for world below HUD!
    a.label("w_s0_clr")
    a.bit_abs(0x2002); a.bvs("w_s0_clr")
    a.label("w_s0_set")
    a.bit_abs(0x2002); a.bvc("w_s0_set")
    a.lda_imm(0x80); a.ora_zp(NT_X); a.sta_abs(0x2000)
    a.lda_zp(SX); a.sta_abs(0x2005)
    a.lda_imm(0); a.sta_abs(0x2005)

    # Advance frame, RNG & smooth world scroll (+2 px/frame)
    a.inc_zp(FRAME)
    a.lda_zp(RNG); a.asl_a(); a.adc_imm(37); a.sta_zp(RNG)
    a.lda_zp(SX); a.clc(); a.adc_imm(2); a.sta_zp(SX)
    a.bcc("no_nt_flip")
    a.lda_zp(NT_X); a.eor_imm(1); a.sta_zp(NT_X)
    a.label("no_nt_flip")

    # Read P1 controller
    a.jsr("read_pads")
    a.lda_zp(PREV1); a.eor_imm(0xFF); a.and_zp(PAD1); a.tax() # X = newly pressed
    a.lda_zp(PAD1); a.sta_zp(PREV1)

    # Jump on A (bit 7) or Up (bit 3) when on ground (PY >= 175)
    a.lda_zp(PY); a.cmp_imm(175); a.bcc("in_air")
    a.txa(); a.and_imm(0x88); a.beq("on_gnd")
    a.lda_imm(0xF9); a.sta_zp(PVY) # -7 jump velocity!
    # Classic NES jump chirp on Pulse 2 ($4004..$4007)
    a.lda_imm(0x9C); a.sta_abs(0x4004)
    a.lda_imm(0x90); a.sta_abs(0x4006)
    a.lda_imm(0x18); a.sta_abs(0x4007)
    a.jmp("do_grav")
    a.label("on_gnd")
    a.lda_imm(0); a.sta_zp(PVY); a.jmp("after_phys")
    a.label("in_air")
    a.label("do_grav")
    a.lda_zp(FRAME); a.and_imm(1); a.bne("no_g")
    a.inc_zp(PVY)
    a.label("no_g")
    a.lda_zp(PY); a.clc(); a.adc_zp(PVY)
    a.cmp_imm(175); a.bcc("st_py")
    a.lda_imm(175)
    a.label("st_py"); a.sta_zp(PY)
    a.label("after_phys")

    # Move Coin (-2) and Goomba (-3)
    a.lda_zp(COIN_X); a.sec(); a.sbc_imm(2); a.sta_zp(COIN_X)
    a.cmp_imm(6); a.bcs("c_ok")
    a.lda_imm(246); a.sta_zp(COIN_X)
    a.lda_zp(RNG); a.and_imm(0x1F); a.clc(); a.adc_imm(132); a.sta_zp(COIN_Y)
    a.label("c_ok")

    a.lda_zp(EN_X); a.sec(); a.sbc_imm(3); a.sta_zp(EN_X)
    a.cmp_imm(6); a.bcs("e_ok")
    a.lda_imm(246); a.sta_zp(EN_X)
    a.label("e_ok")

    # Coin pickup check (Hero at X=48, Y=PY..PY+15)
    a.lda_zp(COIN_X); a.sec(); a.sbc_imm(42); a.cmp_imm(18); a.bcs("no_coin")
    a.lda_zp(PY); a.sec(); a.sbc_zp(COIN_Y); a.clc(); a.adc_imm(12); a.cmp_imm(24); a.bcs("no_coin")
    a.lda_imm(246); a.sta_zp(COIN_X)
    a.lda_zp(RNG); a.and_imm(0x1F); a.clc(); a.adc_imm(130); a.sta_zp(COIN_Y)
    # Coin ding on Pulse 2!
    a.lda_imm(0x9E); a.sta_abs(0x4004); a.lda_imm(0x55); a.sta_abs(0x4006); a.lda_imm(0x18); a.sta_abs(0x4007)
    a.inc_zp(SCORE0); a.lda_zp(SCORE0); a.cmp_imm(10); a.bcc("no_coin")
    a.lda_imm(0); a.sta_zp(SCORE0)
    a.inc_zp(SCORE1); a.lda_zp(SCORE1); a.cmp_imm(10); a.bcc("no_coin")
    a.lda_imm(0); a.sta_zp(SCORE1)
    a.inc_zp(SCORE2); a.lda_zp(SCORE2); a.cmp_imm(10); a.bcc("no_coin")
    a.lda_imm(0); a.sta_zp(SCORE2)
    a.label("no_coin")

    # Goomba collision check (Y=183)
    a.lda_zp(INVULN); a.beq("chk_en"); a.dec_zp(INVULN); a.jmp("no_en")
    a.label("chk_en")
    a.lda_zp(EN_X); a.sec(); a.sbc_imm(46); a.cmp_imm(12); a.bcs("no_en")
    a.lda_zp(PY); a.cmp_imm(166); a.bcc("no_en")
    a.lda_imm(40); a.sta_zp(INVULN)
    # Noise hit SFX ($400C..$400F)
    a.lda_imm(0x1D); a.sta_abs(0x400C); a.lda_imm(0x0B); a.sta_abs(0x400E); a.lda_imm(0x20); a.sta_abs(0x400F)
    a.dec_zp(LIVES); a.bne("no_en"); a.lda_imm(3); a.sta_zp(LIVES)
    a.label("no_en")

    # 3-channel Mario-style NES chiptune (Pulse 1 lead + Triangle bass + Noise snare)
    a.dec_zp(MUS_T); a.bne("no_mus")
    a.lda_imm(10); a.sta_zp(MUS_T)
    a.inc_zp(MUS_I); a.lda_zp(MUS_I); a.and_imm(15); a.sta_zp(MUS_I); a.tax()
    a.lda_imm(0x98); a.sta_abs(0x4000) # Pulse 1 50% duty vol 8
    a.lda_absx("mel_lo"); a.sta_abs(0x4002)
    a.lda_absx("mel_hi"); a.ora_imm(0x18); a.sta_abs(0x4003)
    # Triangle bassline
    a.txa(); a.and_imm(7); a.tax()
    a.lda_imm(0xFF); a.sta_abs(0x4008)
    a.lda_absx("bas_lo"); a.sta_abs(0x400A)
    a.lda_absx("bas_hi"); a.ora_imm(0x18); a.sta_abs(0x400B)
    a.label("no_mus")

    # Update OAM sprites 1..4 (Hero top, Hero bottom, Coin, Goomba)
    a.lda_zp(PY); a.sec(); a.sbc_imm(8); a.sta_abs(0x0204)
    a.lda_imm(8); a.sta_abs(0x0205); a.lda_imm(0); a.sta_abs(0x0206); a.lda_imm(48); a.sta_abs(0x0207)

    a.lda_zp(PY); a.sta_abs(0x0208)
    a.lda_zp(FRAME); a.and_imm(4); a.beq("f_leg0")
    a.lda_imm(10); a.jmp("f_leg_st")
    a.label("f_leg0"); a.lda_imm(9)
    a.label("f_leg_st"); a.sta_abs(0x0209); a.lda_imm(0); a.sta_abs(0x020A); a.lda_imm(48); a.sta_abs(0x020B)

    a.lda_zp(COIN_Y); a.sta_abs(0x020C); a.lda_imm(11); a.sta_abs(0x020D)
    a.lda_imm(1); a.sta_abs(0x020E); a.lda_zp(COIN_X); a.sta_abs(0x020F)

    a.lda_imm(183); a.sta_abs(0x0210); a.lda_imm(12); a.sta_abs(0x0211)
    a.lda_imm(2); a.sta_abs(0x0212); a.lda_zp(EN_X); a.sta_abs(0x0213)

    a.jmp("loop")

    # NMI: OAM DMA + update HUD digits + reset scroll to (0,0) for static HUD top!
    a.label("nmi")
    a.pha(); a.txa(); a.pha()
    a.inc_zp(NMI_F)
    a.lda_imm(0x02); a.sta_abs(0x4014)
    a.lda_abs(0x2002)
    a.lda_imm(0x20); a.sta_abs(0x2006); a.lda_imm(0x68); a.sta_abs(0x2006)
    a.lda_zp(SCORE2); a.clc(); a.adc_imm(65); a.sta_abs(0x2007)
    a.lda_zp(SCORE1); a.clc(); a.adc_imm(65); a.sta_abs(0x2007)
    a.lda_zp(SCORE0); a.clc(); a.adc_imm(65); a.sta_abs(0x2007)
    a.lda_imm(0x20); a.sta_abs(0x2006); a.lda_imm(0x77); a.sta_abs(0x2006)
    a.lda_zp(LIVES);  a.clc(); a.adc_imm(65); a.sta_abs(0x2007)
    a.lda_imm(0x80); a.sta_abs(0x2000) # NT0 for HUD
    a.lda_imm(0); a.sta_abs(0x2005); a.sta_abs(0x2005)
    a.pla(); a.tax(); a.pla(); a.rti()

    a.label("irq"); a.rti()
    emit_nes_helpers(a)

    a.label("jtxt_0"); a.db(encode_text("SUPER UZE BROS  W1-1"))
    a.label("jtxt_1"); a.db(encode_text("SCORE:000      LIVES:3"))

    # Authentic NES sky blue ($22) + Mario bricks/pipes/hero/coins/goomba palettes
    a.label("pal_tbl")
    a.db(0x22, 0x07, 0x17, 0x30,  0x22, 0x11, 0x21, 0x30,  0x22, 0x0A, 0x2A, 0x30,  0x22, 0x0F, 0x16, 0x30)
    a.db(0x22, 0x16, 0x12, 0x37,  0x22, 0x07, 0x27, 0x38,  0x22, 0x07, 0x17, 0x30,  0x22, 0x1A, 0x2A, 0x30)

    # Upbeat 16-step melody (2A03 11-bit timer values)
    mel = [170, 170, 214, 170, 143, 191, 214, 254, 170, 143, 127, 143, 170, 191, 214, 254]
    bas = [340, 340, 286, 286, 382, 382, 428, 340]
    a.label("mel_lo"); a.db(*(v & 0xFF for v in mel))
    a.label("mel_hi"); a.db(*(v >> 8 for v in mel))
    a.label("bas_lo"); a.db(*(v & 0xFF for v in bas))
    a.label("bas_hi"); a.db(*(v >> 8 for v in bas))

    a.pad_to(0xFFFA)
    a.dw("nmi", "reset", "irq")
    return make_ines(a.link(), build_common_chr(8192), mapper=0, vertical_mirror=True)

# =============================================================================
# 7. Build NESDUEL.NES (2P Neon Arena reading $4016 P1 & $4017 P2 for [NET2P])
# =============================================================================
def build_nesduel():
    PAD1 = 0x00; PAD2 = 0x01; NMI_F = 0x02
    P1X = 0x10; P1Y = 0x11; P1S = 0x12
    P2X = 0x13; P2Y = 0x14; P2S = 0x15
    B1X = 0x16; B1Y = 0x17; B1A = 0x18
    B2X = 0x19; B2Y = 0x1A; B2A = 0x1B

    a = Asm6502(0xC000)
    a.label("reset")
    a.sei(); a.cld(); a.ldx_imm(0xFF); a.txs()
    a.lda_imm(0x00); a.sta_abs(0x2000); a.sta_abs(0x2001)
    a.lda_imm(0x0F); a.sta_abs(0x4015)

    a.jsr("ppu_clear_nt")
    a.jsr("ppu_load_pal")
    a.jsr("oam_clear")

    # Arena border walls (rows 4 & 25, cols 0 & 31)
    for r in (4, 25):
        ad = 0x2000 + r * 32
        a.lda_abs(0x2002); a.lda_imm(ad >> 8); a.sta_abs(0x2006); a.lda_imm(ad & 0xFF); a.sta_abs(0x2006)
        a.ldx_imm(32); a.lda_imm(17)
        a.label(f"dw_{r}"); a.sta_abs(0x2007); a.dex(); a.bne(f"dw_{r}")
    for r in range(5, 25):
        for c in (0, 31):
            ad = 0x2000 + r * 32 + c
            a.lda_abs(0x2002); a.lda_imm(ad >> 8); a.sta_abs(0x2006); a.lda_imm(ad & 0xFF); a.sta_abs(0x2006)
            a.lda_imm(17); a.sta_abs(0x2007)

    # HUD text on row 2
    ad = 0x2000 + 2 * 32 + 2
    a.lda_abs(0x2002); a.lda_imm(ad >> 8); a.sta_abs(0x2006); a.lda_imm(ad & 0xFF); a.sta_abs(0x2006)
    a.ldx_imm(0)
    a.label("dh_lp")
    a.lda_absx("dtxt_0"); a.beq("dh_dn")
    a.sta_abs(0x2007); a.inx(); a.jmp("dh_lp")
    a.label("dh_dn")

    a.lda_imm(36);  a.sta_zp(P1X); a.lda_imm(120); a.sta_zp(P1Y)
    a.lda_imm(212); a.sta_zp(P2X); a.lda_imm(120); a.sta_zp(P2Y)
    a.lda_imm(0)
    for z in (P1S, P2S, B1A, B2A): a.sta_zp(z)

    a.lda_imm(0); a.sta_abs(0x2005); a.sta_abs(0x2005)
    a.lda_imm(0x80); a.sta_abs(0x2000)
    a.lda_imm(0x1E); a.sta_abs(0x2001)

    a.label("loop")
    a.jsr("wait_nmi")
    a.jsr("read_pads")

    # P1 controls ($00: 3=U, 2=D, 1=L, 0=R, 7=A)
    a.lda_zp(PAD1); a.and_imm(0x08); a.beq("p1_nu")
    a.lda_zp(P1Y); a.cmp_imm(44); a.bcc("p1_nu"); a.sec(); a.sbc_imm(2); a.sta_zp(P1Y)
    a.label("p1_nu")
    a.lda_zp(PAD1); a.and_imm(0x04); a.beq("p1_nd")
    a.lda_zp(P1Y); a.cmp_imm(188); a.bcs("p1_nd"); a.clc(); a.adc_imm(2); a.sta_zp(P1Y)
    a.label("p1_nd")
    a.lda_zp(PAD1); a.and_imm(0x02); a.beq("p1_nl")
    a.lda_zp(P1X); a.cmp_imm(12); a.bcc("p1_nl"); a.sec(); a.sbc_imm(2); a.sta_zp(P1X)
    a.label("p1_nl")
    a.lda_zp(PAD1); a.and_imm(0x01); a.beq("p1_nr")
    a.lda_zp(P1X); a.cmp_imm(116); a.bcs("p1_nr"); a.clc(); a.adc_imm(2); a.sta_zp(P1X)
    a.label("p1_nr")
    a.lda_zp(PAD1); a.and_imm(0xC0); a.beq("p1_nf")
    a.lda_zp(B1A); a.bne("p1_nf")
    a.lda_imm(1); a.sta_zp(B1A)
    a.lda_zp(P1X); a.clc(); a.adc_imm(8); a.sta_zp(B1X)
    a.lda_zp(P1Y); a.sta_zp(B1Y)
    a.lda_imm(0x9C); a.sta_abs(0x4000); a.lda_imm(0x80); a.sta_abs(0x4002); a.lda_imm(0x18); a.sta_abs(0x4003)
    a.label("p1_nf")

    # P2 controls ($01: 3=U, 2=D, 1=L, 0=R, 7=A)
    a.lda_zp(PAD2); a.and_imm(0x08); a.beq("p2_nu")
    a.lda_zp(P2Y); a.cmp_imm(44); a.bcc("p2_nu"); a.sec(); a.sbc_imm(2); a.sta_zp(P2Y)
    a.label("p2_nu")
    a.lda_zp(PAD2); a.and_imm(0x04); a.beq("p2_nd")
    a.lda_zp(P2Y); a.cmp_imm(188); a.bcs("p2_nd"); a.clc(); a.adc_imm(2); a.sta_zp(P2Y)
    a.label("p2_nd")
    a.lda_zp(PAD2); a.and_imm(0x02); a.beq("p2_nl")
    a.lda_zp(P2X); a.cmp_imm(132); a.bcc("p2_nl"); a.sec(); a.sbc_imm(2); a.sta_zp(P2X)
    a.label("p2_nl")
    a.lda_zp(PAD2); a.and_imm(0x01); a.beq("p2_nr")
    a.lda_zp(P2X); a.cmp_imm(236); a.bcs("p2_nr"); a.clc(); a.adc_imm(2); a.sta_zp(P2X)
    a.label("p2_nr")
    a.lda_zp(PAD2); a.and_imm(0xC0); a.beq("p2_nf")
    a.lda_zp(B2A); a.bne("p2_nf")
    a.lda_imm(1); a.sta_zp(B2A)
    a.lda_zp(P2X); a.sec(); a.sbc_imm(8); a.sta_zp(B2X)
    a.lda_zp(P2Y); a.sta_zp(B2Y)
    a.lda_imm(0x9C); a.sta_abs(0x4004); a.lda_imm(0xB0); a.sta_abs(0x4006); a.lda_imm(0x18); a.sta_abs(0x4007)
    a.label("p2_nf")

    # Move B1 (+5) & hit check P2
    a.lda_zp(B1A); a.beq("b1_dn")
    a.lda_zp(B1X); a.clc(); a.adc_imm(5); a.sta_zp(B1X)
    a.cmp_imm(244); a.bcc("b1_h")
    a.lda_imm(0); a.sta_zp(B1A); a.jmp("b1_dn")
    a.label("b1_h")
    a.lda_zp(P2X); a.sec(); a.sbc_zp(B1X); a.clc(); a.adc_imm(8); a.cmp_imm(16); a.bcs("b1_dn")
    a.lda_zp(P2Y); a.sec(); a.sbc_zp(B1Y); a.clc(); a.adc_imm(8); a.cmp_imm(16); a.bcs("b1_dn")
    a.lda_imm(0); a.sta_zp(B1A)
    a.inc_zp(P1S); a.lda_zp(P1S); a.cmp_imm(10); a.bcc("p1s_ok"); a.lda_imm(0); a.sta_zp(P1S)
    a.label("p1s_ok")
    a.lda_imm(0x1E); a.sta_abs(0x400C); a.lda_imm(0x0A); a.sta_abs(0x400E); a.lda_imm(0x20); a.sta_abs(0x400F)
    a.label("b1_dn")

    # Move B2 (-5) & hit check P1
    a.lda_zp(B2A); a.beq("b2_dn")
    a.lda_zp(B2X); a.sec(); a.sbc_imm(5); a.sta_zp(B2X)
    a.cmp_imm(10); a.bcs("b2_h")
    a.lda_imm(0); a.sta_zp(B2A); a.jmp("b2_dn")
    a.label("b2_h")
    a.lda_zp(P1X); a.sec(); a.sbc_zp(B2X); a.clc(); a.adc_imm(8); a.cmp_imm(16); a.bcs("b2_dn")
    a.lda_zp(P1Y); a.sec(); a.sbc_zp(B2Y); a.clc(); a.adc_imm(8); a.cmp_imm(16); a.bcs("b2_dn")
    a.lda_imm(0); a.sta_zp(B2A)
    a.inc_zp(P2S); a.lda_zp(P2S); a.cmp_imm(10); a.bcc("p2s_ok"); a.lda_imm(0); a.sta_zp(P2S)
    a.label("p2s_ok")
    a.lda_imm(0x1E); a.sta_abs(0x400C); a.lda_imm(0x0A); a.sta_abs(0x400E); a.lda_imm(0x20); a.sta_abs(0x400F)
    a.label("b2_dn")

    # Write OAM sprites
    a.lda_zp(P1Y); a.sta_abs(0x0200); a.lda_imm(14); a.sta_abs(0x0201); a.lda_imm(0); a.sta_abs(0x0202); a.lda_zp(P1X); a.sta_abs(0x0203)
    a.lda_zp(P2Y); a.sta_abs(0x0204); a.lda_imm(15); a.sta_abs(0x0205); a.lda_imm(1); a.sta_abs(0x0206); a.lda_zp(P2X); a.sta_abs(0x0207)

    a.lda_zp(B1A); a.beq("b1_hd"); a.lda_zp(B1Y); a.jmp("b1_ys")
    a.label("b1_hd"); a.lda_imm(0xFF)
    a.label("b1_ys"); a.sta_abs(0x0208); a.lda_imm(16); a.sta_abs(0x0209); a.lda_imm(2); a.sta_abs(0x020A); a.lda_zp(B1X); a.sta_abs(0x020B)

    a.lda_zp(B2A); a.beq("b2_hd"); a.lda_zp(B2Y); a.jmp("b2_ys")
    a.label("b2_hd"); a.lda_imm(0xFF)
    a.label("b2_ys"); a.sta_abs(0x020C); a.lda_imm(16); a.sta_abs(0x020D); a.lda_imm(2); a.sta_abs(0x020E); a.lda_zp(B2X); a.sta_abs(0x020F)

    a.jmp("loop")

    a.label("nmi")
    a.pha()
    a.inc_zp(NMI_F)
    a.lda_imm(0x02); a.sta_abs(0x4014)
    a.lda_abs(0x2002)
    a.lda_imm(0x20); a.sta_abs(0x2006); a.lda_imm(0x45); a.sta_abs(0x2006)
    a.lda_zp(P1S); a.clc(); a.adc_imm(65); a.sta_abs(0x2007)
    a.lda_imm(0x20); a.sta_abs(0x2006); a.lda_imm(0x5C); a.sta_abs(0x2006)
    a.lda_zp(P2S); a.clc(); a.adc_imm(65); a.sta_abs(0x2007)
    a.lda_imm(0); a.sta_abs(0x2005); a.sta_abs(0x2005)
    a.pla(); a.rti()

    a.label("irq"); a.rti()
    emit_nes_helpers(a)

    a.label("dtxt_0"); a.db(encode_text("P1:0   NES DUEL 2P    P2:0"))
    a.label("pal_tbl")
    a.db(0x0F, 0x11, 0x2C, 0x30,  0x0F, 0x16, 0x26, 0x30,  0x0F, 0x1A, 0x2A, 0x30,  0x0F, 0x00, 0x10, 0x30)
    a.db(0x0F, 0x11, 0x2C, 0x30,  0x0F, 0x16, 0x27, 0x30,  0x0F, 0x27, 0x28, 0x30,  0x0F, 0x1A, 0x2A, 0x30)

    a.pad_to(0xFFFA)
    a.dw("nmi", "reset", "irq")
    return make_ines(a.link(), build_common_chr(8192), mapper=0, vertical_mirror=False)

# =============================================================================
# 8. Compile nes_io_vm.c -> nes_io_vm_gen.h + Emit nes_os_gen.h & .NES ROMs
# =============================================================================
def fmt_c_array(name, data):
    lines = [f"static const uint8_t {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i:i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)

def build_vm_header():
    prefix = ROOT / "nes_io_vm_gen"
    subprocess.run([
        sys.executable, str(VMCC),
        str(ROOT / "nes_io_vm.c"),
        "-o", str(prefix),
        "--stack", "384",
        "--prefix", "NES_IO_VM",
    ], check=True)
    hdr_txt = (ROOT / "nes_io_vm_gen.h").read_text()
    code_bin = (ROOT / "nes_io_vm_gen.code.bin").read_bytes()
    data_bin = (ROOT / "nes_io_vm_gen.data.bin").read_bytes()

    nz = [i for i, b in enumerate(data_bin) if b != 0]
    d_off = nz[0] if nz else 0
    d_slice = data_bin[d_off : nz[-1] + 1] if nz else b"\x00"

    out = [
        "/* Auto-generated by tools/gen_unes_assets.py — do not edit. */",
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
        f"#define NES_IO_VM_DATA_INIT_OFF {d_off}u",
        f"#define NES_IO_VM_DATA_INIT_LEN {len(d_slice)}u",
        "",
        fmt_c_array("nes_io_vm_code", code_bin),
        "",
        fmt_c_array("nes_io_vm_data_init", d_slice),
        "",
        "#endif",
        "",
    ]
    (ROOT / "nes_io_vm_gen.h").write_text("\n".join(out))
    for ext in (".code.bin", ".data.bin", ".map"):
        p = ROOT / f"nes_io_vm_gen{ext}"
        if p.exists():
            p.unlink()
    print(f"Generated nes_io_vm_gen.h: code={len(code_bin)} B, data={len(data_bin)} B, data_init={len(d_slice)} B @ {d_off}")

def main():
    build_vm_header()

    open_prg = build_open_nes()
    open_chr = build_common_chr(2048)
    os_hdr = "\n".join([
        "/* Auto-generated by tools/gen_unes_assets.py — do not edit. */",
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
        f"#define NES_OPEN_PRG_SIZE {len(open_prg)}u",
        f"#define NES_OPEN_CHR_SIZE {len(open_chr)}u",
        fmt_c_array("nes_open_prg", open_prg),
        "",
        fmt_c_array("nes_open_chr", open_chr),
        "",
    ])
    (ROOT / "nes_os_gen.h").write_text(os_hdr)
    print(f"Generated nes_os_gen.h: open_prg={len(open_prg)} B, open_chr={len(open_chr)} B")

    jump = build_nesjump()
    duel = build_nesduel()
    (ROOT / "default" / "NESJUMP.NES").write_bytes(jump)
    (ROOT / "default" / "NESDUEL.NES").write_bytes(duel)
    print(f"Generated default/NESJUMP.NES ({len(jump)} B) and default/NESDUEL.NES ({len(duel)} B)")

if __name__ == "__main__":
    main()
