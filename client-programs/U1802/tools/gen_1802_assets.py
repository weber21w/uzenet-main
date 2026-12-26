#!/usr/bin/env python3
"""Compile cosmac1802_vm.c via vmcc and assemble 4 real RCA COSMAC CDP1802 showcase ROMs
covering ALL major 1802+CDP1861/1864 machines:
  1. VIPINVAD.VIP (2,048 B) — RCA COSMAC VIP / Telmac 1800 (CDP1861 64x32 + Q-tone)
  2. MPTCOLOR.MPT (2,048 B) — Victory MPT-02 / Studio III / Oscom Nano (CDP1864 8-color + OUT 4 tone!)
  3. VISDUEL.VIS  (2,048 B) — Toshiba Visicom COM-100 (4-color dual-plane Green/Red/Yellow + [NET2P]!)
  4. ST2RACER.ST2 (2,048 B) — RCA Studio II ("RCA2" .ST2 cart + $0900 Pixie + Q-tone!)
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
VMCC = REPO / "custom-firmware/tools/vmcc/vmcc.py"


class Asm1802:
    def __init__(self, base=0x0000):
        self.base = base
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self): return self.base + len(self.buf)
    def label(self, name): self.labels[name] = self.pc
    def db(self, *bs):
        for b in bs: self.buf.append(b & 0xFF)

    def _lbr(self, op, lbl):
        self.db(op, 0, 0)
        self.fixups.append((len(self.buf) - 2, "abs16", lbl))

    def idl(self): self.db(0x00)
    def nop(self): self.db(0xC4)
    def ldn(self, r): self.db(0x00 | (r & 15))
    def inc(self, r): self.db(0x10 | (r & 15))
    def dec(self, r): self.db(0x20 | (r & 15))
    def lda(self, r): self.db(0x40 | (r & 15))
    def str(self, r): self.db(0x50 | (r & 15))
    def out(self, n): self.db(0x60 | (n & 7))
    def inp(self, n): self.db(0x68 | (n & 7))
    def req(self): self.db(0x7A)
    def seq(self): self.db(0x7B)
    def glo(self, r): self.db(0x80 | (r & 15))
    def ghi(self, r): self.db(0x90 | (r & 15))
    def plo(self, r): self.db(0xA0 | (r & 15))
    def phi(self, r): self.db(0xB0 | (r & 15))
    def lbr(self, l):  self._lbr(0xC0, l)
    def lbz(self, l):  self._lbr(0xC2, l)
    def lbdf(self, l): self._lbr(0xC3, l)
    def lbnz(self, l): self._lbr(0xCA, l)
    def lbnf(self, l): self._lbr(0xCB, l)
    def sep(self, r): self.db(0xD0 | (r & 15))
    def sex(self, r): self.db(0xE0 | (r & 15))
    def ldi(self, v): self.db(0xF8, v)
    def ori(self, v): self.db(0xF9, v)
    def ani(self, v): self.db(0xFA, v)
    def xri(self, v): self.db(0xFB, v)
    def adi(self, v): self.db(0xFC, v)
    def smi(self, v): self.db(0xFF, v)
    def add(self):    self.db(0xF4)
    def shl(self):    self.db(0xFE)
    def shr(self):    self.db(0xF6)
    def ldx(self):    self.db(0xF0)

    def ldi16(self, r, v):
        self.ldi((v >> 8) & 0xFF); self.phi(r)
        self.ldi(v & 0xFF); self.plo(r)

    def finish(self, size=2048):
        for off, kind, lbl in self.fixups:
            tgt = self.labels[lbl]
            self.buf[off] = (tgt >> 8) & 0xFF
            self.buf[off + 1] = tgt & 0xFF
        assert len(self.buf) <= size
        return bytes(self.buf) + bytes(size - len(self.buf))


def emit_1802_clear(a: Asm1802, vbase, count=256):
    # Pulse OUT 3 Pixie VRAM clear (single 1802 instruction -> full 60 fps tear-free!)
    a.out(3); a.dec(2)


def build_vipinvad():
    """VIPINVAD.VIP: RCA COSMAC VIP / Telmac 1800 64x32 CDP1861 Space Shooter!
    RAM vars: R5=ship_col (0..7), R6=shot_row (0=off, else 2..26), R7=shot_col, R8=al_col, R9=snd_tmr
    VRAM: $0F00-$0FFF (32 rows x 8 bytes = 256 B)
    Scratch X pointer: R2 = $0E80
    """
    a = Asm1802(0x0000)
    a.ldi16(2, 0x0E80); a.sex(2)
    a.ldi(3); a.plo(5) # ship_col
    a.ldi(0); a.plo(6) # shot_row
    a.ldi(3); a.plo(7) # shot_col
    a.ldi(1); a.plo(8) # al_col
    a.ldi(12); a.plo(9) # snd_tmr
    a.seq() # intro Q-pin beep!

    a.label("loop")
    emit_1802_clear(a, 0x0F00, 256)

    # Read P1 pad (INP 1 -> mem[R2] & D)
    a.inp(1); a.str(2)
    # Left (b2)
    a.ani(0x04); a.lbz("vr")
    a.glo(5); a.lbz("vr"); a.dec(5)
    a.label("vr")
    a.ldx(); a.ani(0x08); a.lbz("vf")
    a.glo(5); a.smi(7); a.lbz("vf"); a.inc(5)
    a.label("vf")
    a.ldx(); a.ani(0x10); a.lbz("vs")
    a.glo(6); a.lbnz("vs")
    a.ldi(24); a.plo(6); a.glo(5); a.plo(7)
    a.seq(); a.ldi(8); a.plo(9)

    a.label("vs")
    a.glo(6); a.lbz("va")
    a.dec(6); a.dec(6); a.glo(6); a.smi(2); a.lbdf("va")
    a.ldi(0); a.plo(6)

    a.label("va")
    a.inc(10); a.glo(10); a.ani(7); a.lbnz("vsnd")
    a.inc(8); a.glo(8); a.ani(7); a.plo(8)

    a.label("vsnd")
    a.glo(9); a.lbz("vdraw")
    a.dec(9); a.glo(9); a.lbnz("vdraw")
    a.req()

    a.label("vdraw")
    # Top & bottom VIP border rows (row 0 = $0F00, row 31 = $0FF8)
    a.ldi16(3, 0x0F00)
    for _ in range(8):
        a.ldi(0xFF); a.str(3); a.inc(3)
    # Invader wave on rows 4..7 ($0F20 + al_col)
    for row in (4, 5, 6, 7):
        pat = 0x3C if row in (4, 7) else 0xDB
        a.ldi(0x0F); a.phi(3); a.glo(8); a.adi(row * 8); a.plo(3)
        a.ldi(pat); a.str(3)
        a.glo(8); a.adi(2); a.ani(7); a.adi(row * 8); a.plo(3)
        a.ldi(pat); a.str(3)
    # Player ship on rows 26..29 ($0FD0..$0FE8 + ship_col)
    for row, pat in ((26, 0x18), (27, 0x3C), (28, 0x7E), (29, 0xFF)):
        a.ldi(0x0F); a.phi(3); a.glo(5); a.adi(row * 8); a.plo(3)
        a.ldi(pat); a.str(3)
    # Shot bolt
    a.glo(6); a.lbz("vwait")
    a.ldi(0x0F); a.phi(3); a.glo(6); a.shl(); a.shl(); a.shl(); a.str(2)
    a.glo(7); a.add(); a.plo(3); a.ldi(0x18); a.str(3)

    a.label("vwait")
    a.idl()
    a.lbr("loop")
    return a.finish(2048)


def build_mptcolor():
    """MPTCOLOR.MPT: Victory MPT-02 / Studio III / Oscom Nano CDP1864 8-Color Brick Breaker!
    VRAM: $0900-$09FF (32x8 bytes), CDP1864 Color RAM: $0B00-$0B3F (8 rows of 8 color cells!)
    Tone: OUT 4 pitch + SEQ/REQ!
    """
    a = Asm1802(0x0000)
    a.ldi16(2, 0x0880); a.sex(2)
    # Paint vibrant 8-color CDP1864 Color RAM ($0B00..$0B3F):
    #   Row 0: Red(1), Row 1: Yellow(3), Row 2: Green(2), Row 3: Cyan(6),
    #   Rows 4..5: White(7), Row 6: Magenta(5), Row 7: Cyan(6) paddle!
    row_cols = (1, 3, 2, 6, 7, 7, 5, 6)
    a.ldi16(3, 0x0B00)
    for c in row_cols:
        for _ in range(8):
            a.ldi(c); a.str(3); a.inc(3)

    a.ldi(3); a.plo(5)  # paddle col (0..6)
    a.ldi(3); a.plo(6)  # ball col (0..7)
    a.ldi(16); a.plo(7) # ball row (8..26)
    a.ldi(1); a.plo(8)  # dx (+1 / -1)
    a.ldi(1); a.plo(9)  # dy (+1 / -1)
    a.ldi(12); a.plo(10)# snd_tmr
    # CDP1864 variable pitch OUT 4 + SEQ!
    a.ldi(0x38); a.str(2); a.out(4); a.dec(2); a.seq()

    a.label("loop")
    emit_1802_clear(a, 0x0900, 256)
    # Read P1 pad
    a.inp(1); a.str(2)
    a.ani(0x04); a.lbz("mr")
    a.glo(5); a.lbz("mr"); a.dec(5)
    a.label("mr")
    a.ldx(); a.ani(0x08); a.lbz("mb")
    a.glo(5); a.smi(6); a.lbz("mb"); a.inc(5)

    a.label("mb")
    a.inc(11); a.glo(11); a.ani(3); a.lbnz("msnd")
    # Step ball X
    a.glo(8); a.str(2); a.glo(6); a.add(); a.ani(7); a.plo(6)
    a.lbz("bx_f")
    a.smi(7); a.lbnz("by_s")
    a.ldi(255); a.plo(8); a.lbr("bx_s")
    a.label("bx_f"); a.ldi(1); a.plo(8)
    a.label("bx_s")
    a.ldi(0x28); a.str(2); a.out(4); a.dec(2); a.seq(); a.ldi(6); a.plo(10)
    a.label("by_s")
    a.glo(9); a.str(2); a.glo(7); a.add(); a.plo(7)
    a.smi(10); a.lbdf("by_h")
    a.ldi(1); a.plo(9); a.ldi(0x20); a.str(2); a.out(4); a.dec(2); a.seq(); a.ldi(6); a.plo(10)
    a.label("by_h")
    a.glo(7); a.smi(26); a.lbnf("msnd")
    a.ldi(255); a.plo(9); a.ldi(0x40); a.str(2); a.out(4); a.dec(2); a.seq(); a.ldi(6); a.plo(10)

    a.label("msnd")
    a.glo(10); a.lbz("mdraw")
    a.dec(10); a.glo(10); a.lbnz("mdraw"); a.req()

    a.label("mdraw")
    # 3 colorful brick tiers (rows 1..2, 4..5, 7..8 -> Red, Yellow, Green via CDP1864 Color RAM!)
    for r in (1, 2, 4, 5, 7, 8):
        a.ldi16(3, 0x0900 + r * 8)
        for _ in range(8):
            a.ldi(0x7E); a.str(3); a.inc(3)
    # Paddle (2 bytes wide on rows 28..29)
    for r in (28, 29):
        a.ldi(0x09); a.phi(3); a.glo(5); a.adi(r * 8); a.plo(3)
        a.ldi(0xFF); a.str(3); a.inc(3); a.str(3)
    # Ball (2 rows tall)
    a.ldi(0x09); a.phi(3); a.glo(7); a.shl(); a.shl(); a.shl(); a.str(2)
    a.glo(6); a.add(); a.plo(3); a.ldi(0x3C); a.str(3)
    a.glo(3); a.adi(8); a.plo(3); a.ldi(0x3C); a.str(3)

    a.idl()
    a.lbr("loop")
    return a.finish(2048)


def build_visduel():
    """VISDUEL.VIS: Toshiba Visicom COM-100 4-Color Dual-Plane 1P/2P [NET2P] Arena Duel!
    Plane A ($1100 Green) = P1 Paddle + Court; Plane B ($1300 Red) = P2 Paddle + Court;
    A+B together = Bright Yellow Ball & Center Net!"""
    a = Asm1802(0x0000)
    a.ldi16(2, 0x0880); a.sex(2)
    a.ldi(12); a.plo(5) # p1_y (2..24)
    a.ldi(12); a.plo(6) # p2_y
    a.ldi(3);  a.plo(7) # bx (1..6)
    a.ldi(14); a.plo(8) # by (2..28)
    a.ldi(1);  a.plo(9) # dx
    a.ldi(1);  a.plo(10)# dy
    a.ldi(0);  a.plo(11)# p2_human
    a.ldi(12); a.plo(12)# snd
    a.seq()

    a.label("loop")
    emit_1802_clear(a, 0x1100, 256) # Clears BOTH Visicom Green ($1100) + Red ($1300) planes!

    # P1 pad (INP 1)
    a.inp(1); a.str(2)
    a.ani(0x01); a.lbz("vp1d")
    a.glo(5); a.smi(3); a.lbnf("vp1d"); a.dec(5)
    a.label("vp1d")
    a.ldx(); a.ani(0x02); a.lbz("vp2")
    a.glo(5); a.smi(24); a.lbdf("vp2"); a.inc(5)

    # P2 pad (INP 2) or AI
    a.label("vp2")
    a.inp(2); a.str(2); a.lbz("vp2ai")
    a.ldi(1); a.plo(11)
    a.ldx(); a.ani(0x01); a.lbz("vp2d")
    a.glo(6); a.smi(3); a.lbnf("vp2d"); a.dec(6)
    a.label("vp2d")
    a.ldx(); a.ani(0x02); a.lbz("vball")
    a.glo(6); a.smi(24); a.lbdf("vball"); a.inc(6)
    a.lbr("vball")
    a.label("vp2ai")
    a.glo(11); a.lbnz("vball")
    a.glo(8); a.smi(24); a.lbnf("vaok"); a.ldi(24); a.plo(6); a.lbr("vball")
    a.label("vaok"); a.glo(8); a.plo(6)

    a.label("vball")
    a.inc(13); a.glo(13); a.ani(3); a.lbnz("vsnd")
    a.glo(9); a.str(2); a.glo(7); a.add(); a.ani(7); a.plo(7)
    a.smi(2); a.lbdf("vbr"); a.ldi(1); a.plo(9); a.seq(); a.ldi(6); a.plo(12)
    a.label("vbr")
    a.glo(7); a.smi(6); a.lbnf("vby"); a.ldi(255); a.plo(9); a.seq(); a.ldi(6); a.plo(12)
    a.label("vby")
    a.glo(10); a.str(2); a.glo(8); a.add(); a.plo(8)
    a.smi(3); a.lbdf("vby2"); a.ldi(1); a.plo(10)
    a.label("vby2")
    a.glo(8); a.smi(28); a.lbnf("vsnd"); a.ldi(255); a.plo(10)

    a.label("vsnd")
    a.glo(12); a.lbz("vdraw")
    a.dec(12); a.glo(12); a.lbnz("vdraw"); a.req()

    a.label("vdraw")
    # Top & Bottom Yellow borders (BOTH Green $1100 + Red $1300!)
    for row in (0, 31):
        a.ldi16(3, 0x1100 + row * 8); a.ldi16(4, 0x1300 + row * 8)
        for _ in range(8):
            a.ldi(0xFF); a.str(3); a.inc(3); a.str(4); a.inc(4)
    # P1 Green Paddle (col 0 on $1100, 6 rows tall)
    a.ldi(0x11); a.phi(3); a.glo(5); a.shl(); a.shl(); a.shl(); a.plo(3)
    for _ in range(6):
        a.ldi(0xC0); a.str(3); a.glo(3); a.adi(8); a.plo(3)
    # P2 Red Paddle (col 7 on $1300, 6 rows tall)
    a.ldi(0x13); a.phi(3); a.glo(6); a.shl(); a.shl(); a.shl(); a.adi(7); a.plo(3)
    for _ in range(6):
        a.ldi(0x03); a.str(3); a.glo(3); a.adi(8); a.plo(3)
    # Yellow Ball (BOTH $1100 + $1300, 2 rows tall!)
    a.glo(8); a.shl(); a.shl(); a.shl(); a.str(2); a.glo(7); a.add(); a.plo(3); a.plo(4)
    a.ldi(0x11); a.phi(3); a.ldi(0x13); a.phi(4)
    a.ldi(0x3C); a.str(3); a.str(4)
    a.glo(3); a.adi(8); a.plo(3); a.plo(4); a.ldi(0x3C); a.str(3); a.str(4)

    a.idl()
    a.lbr("loop")
    return a.finish(2048)


def build_st2racer():
    """ST2RACER.ST2: Authentic 'RCA2' .ST2 Studio II Highway Racer (real CDP1802 at $0400)!"""
    a = Asm1802(0x0400)
    a.ldi16(2, 0x0880); a.sex(2)
    a.ldi(3); a.plo(5) # car_col (1..6)
    a.ldi(2); a.plo(6) # rival1_row (0..28)
    a.ldi(2); a.plo(7) # rival1_col
    a.ldi(16); a.plo(8)# rival2_row
    a.ldi(5); a.plo(9) # rival2_col
    a.ldi(12); a.plo(10)# snd
    a.seq()

    a.label("loop")
    emit_1802_clear(a, 0x0900, 256)
    a.inp(1); a.str(2)
    a.ani(0x04); a.lbz("sr")
    a.glo(5); a.smi(2); a.lbnf("sr"); a.dec(5)
    a.label("sr")
    a.ldx(); a.ani(0x08); a.lbz("ss")
    a.glo(5); a.smi(6); a.lbdf("ss"); a.inc(5)

    a.label("ss")
    a.inc(11); a.glo(11); a.ani(1); a.lbnz("ssnd")
    a.inc(6); a.glo(6); a.smi(28); a.lbnf("s1"); a.ldi(0); a.plo(6)
    a.label("s1")
    a.inc(8); a.glo(8); a.smi(28); a.lbnf("ssnd"); a.ldi(0); a.plo(8)

    a.label("ssnd")
    a.glo(10); a.lbz("sdraw")
    a.dec(10); a.glo(10); a.lbnz("sdraw"); a.req()

    a.label("sdraw")
    # Road edges on col 0 & col 7
    a.ldi16(3, 0x0900); a.ldi(32); a.plo(4)
    a.label("sedge")
    a.ldi(0xC0); a.str(3); a.glo(3); a.adi(7); a.plo(3)
    a.ldi(0x03); a.str(3); a.inc(3)
    a.dec(4); a.glo(4); a.lbnz("sedge")
    # Rival cars
    a.ldi(0x09); a.phi(3); a.glo(6); a.shl(); a.shl(); a.shl(); a.str(2); a.glo(7); a.add(); a.plo(3)
    a.ldi(0x7E); a.str(3); a.glo(3); a.adi(8); a.plo(3); a.ldi(0x5A); a.str(3)
    a.glo(8); a.shl(); a.shl(); a.shl(); a.str(2); a.glo(9); a.add(); a.plo(3)
    a.ldi(0x7E); a.str(3); a.glo(3); a.adi(8); a.plo(3); a.ldi(0x5A); a.str(3)
    # Player car rows 24..27
    for r, p in ((24, 0x3C), (25, 0xFF), (26, 0x7E), (27, 0xFF)):
        a.ldi(0x09); a.phi(3); a.glo(5); a.adi(r * 8); a.plo(3); a.ldi(p); a.str(3)

    a.idl()
    a.lbr("loop")

    code = a.finish(1024) # 4 x 256 B pages ($0400..$07FF)
    # Wrap in authentic "RCA2" .ST2 cartridge format!
    hdr = bytearray(256)
    hdr[0:4] = b"RCA2"
    hdr[4] = 5 # 1 header block + 4 code blocks
    hdr[5] = 1
    hdr[16:20] = bytes([4, 5, 6, 7]) # map blocks into pages $04..$07 ($0400..$07FF)
    hdr[32:44] = b"ST2RACER 77\x00"
    return bytes(hdr) + code


def main():
    out_prefix = ROOT / "cosmac1802_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(ROOT / "cosmac1802_vm.c"),
         "-o", str(out_prefix), "--prefix", "C1802_VM"],
        check=True,
    )
    code_b = (ROOT / "cosmac1802_vm_gen.code.bin").read_bytes()
    data_b = (ROOT / "cosmac1802_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "cosmac1802_vm_gen.h").read_text()

    init_off = 0
    while init_off < len(data_b) and data_b[init_off] == 0:
        init_off += 1
    init_end = len(data_b)
    while init_end > init_off and data_b[init_end - 1] == 0:
        init_end -= 1
    init_slice = data_b[init_off:init_end] or b"\x00"

    def c_arr(name, blob):
        lines = [f"static const uint8_t {name}[{len(blob)}] PROGMEM = {{"]
        for i in range(0, len(blob), 16):
            lines.append("    " + ", ".join(f"0x{b:02X}u" for b in blob[i:i + 16]) + ",")
        lines.append("};")
        return "\n".join(lines)

    out_h = (
        "/* Auto-generated by tools/gen_1802_assets.py — DO NOT EDIT */\n"
        "#pragma once\n"
        "#include <stdint.h>\n"
        "#ifdef __AVR__\n#include <avr/pgmspace.h>\n#elif !defined(PROGMEM)\n#define PROGMEM\n#endif\n\n"
        + hdr_in
        + f"\n#define C1802_VM_DATA_INIT_OFF {init_off}u\n"
        + f"#define C1802_VM_DATA_INIT_LEN {len(init_slice)}u\n\n"
        + c_arr("c1802_vm_code", code_b) + "\n\n"
        + c_arr("c1802_vm_data_init", init_slice) + "\n"
    )
    (ROOT / "cosmac1802_vm_gen.h").write_text(out_h)
    for tmp in (ROOT / "cosmac1802_vm_gen.code.bin", ROOT / "cosmac1802_vm_gen.data.bin"):
        if tmp.exists():
            tmp.unlink()

    tot = len(code_b) + len(data_b) + 475
    print(f"Generated cosmac1802_vm_gen.h: code={len(code_b)} B, data={len(data_b)} B, init={len(init_slice)} B, total+font={tot} B / 30720 B")
    assert tot <= 30720, f"Arena overflow: {tot}"

    ddir = ROOT / "default"
    ddir.mkdir(exist_ok=True)
    for fn, builder in (
        ("VIPINVAD.VIP", build_vipinvad),
        ("MPTCOLOR.MPT", build_mptcolor),
        ("VISDUEL.VIS",  build_visduel),
        ("ST2RACER.ST2", build_st2racer),
    ):
        rom = builder()
        (ddir / fn).write_bytes(rom)
        print(f"Generated default/{fn}: {len(rom)} B")


if __name__ == "__main__":
    main()
