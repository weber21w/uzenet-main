#!/usr/bin/env python3
"""Compile arcadia_vm.c via vmcc and assemble 3 real Signetics 2650 Arcadia 2001 .BIN games:
  1. CATTRAX.BIN (4,096 B): Cat Trax maze chaser (2637 UVI + 4 hardware sprites + audio)
  2. JUNGLER.BIN (4,096 B): Jungler Arena maze shooter
  3. ARCDUEL.BIN (4,096 B): Arcadia Duel [NET2P] 1P/2P pong
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
VMCC = REPO / "custom-firmware/tools/vmcc/vmcc.py"


class Asm2650:
    def __init__(self, base=0x0000):
        self.base = base
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self):
        return self.base + len(self.buf)

    def label(self, name):
        self.labels[name] = self.pc

    def db(self, *bs):
        for b in bs:
            self.buf.append(b & 0xFF)

    def _abs15(self, op, addr, ix=0):
        if isinstance(addr, str):
            self.db(op, ix << 5, 0)
            self.fixups.append((len(self.buf) - 2, "abs15", addr, ix))
        else:
            self.db(op, ((ix & 3) << 5) | ((addr >> 8) & 0x1F), addr & 0xFF)

    def _br15(self, op, lbl):
        self.db(op, 0, 0)
        self.fixups.append((len(self.buf) - 2, "br15", lbl, 0))

    def halt(self):           self.db(0x40)
    def nop(self):            self.db(0xC0)
    def lodi(self, r, v):     self.db(0x04 | (r & 3), v)
    def lodz(self, r):        self.db(0x00 | (r & 3))
    def strz(self, r):        self.db(0xC4 | (r & 3))
    def loda(self, r, a, ix=0): self._abs15(0x0C | (r & 3), a, ix)
    def stra(self, r, a, ix=0): self._abs15(0xCC | (r & 3), a, ix)
    def addi(self, r, v):     self.db(0x84 | (r & 3), v)
    def addz(self, r):        self.db(0x80 | (r & 3))
    def subi(self, r, v):     self.db(0xA4 | (r & 3), v)
    def andi(self, r, v):     self.db(0x44 | (r & 3), v)
    def iori(self, r, v):     self.db(0x64 | (r & 3), v)
    def comi(self, r, v):     self.db(0xE4 | (r & 3), v)
    def coma(self, r, a):     self._abs15(0xEC | (r & 3), a)
    def bcta(self, cc, lbl):  self._br15(0x1C | (cc & 3), lbl)
    def bcfa(self, cc, lbl):  self._br15(0x9C | (cc & 3), lbl)
    def bsta(self, cc, lbl):  self._br15(0x3C | (cc & 3), lbl)
    def retc(self, cc=3):     self.db(0x14 | (cc & 3))
    def bdra(self, r, lbl):   self._br15(0xFC | (r & 3), lbl)
    def bira(self, r, lbl):   self._br15(0xDC | (r & 3), lbl)

    def finish(self, size=4096):
        for off, kind, lbl, ix in self.fixups:
            tgt = self.labels[lbl]
            if kind == "abs15":
                self.buf[off] = ((ix & 3) << 5) | ((tgt >> 8) & 0x1F)
                self.buf[off + 1] = tgt & 0xFF
            elif kind == "br15":
                self.buf[off] = (tgt >> 8) & 0x7F
                self.buf[off + 1] = tgt & 0xFF
        assert len(self.buf) <= size
        return bytes(self.buf) + bytes(size - len(self.buf))


def emit_fill_row(a: Asm2650, base_addr, val, count=16):
    # Fill count tiles starting at base_addr using indexed STRA R0, base_addr, R1 (ix=2 dec)
    a.lodi(1, count)
    a.lodi(0, val)
    lbl = f"fr_{base_addr:04x}_{len(a.buf)}"
    a.label(lbl)
    a.stra(1, base_addr - 1, ix=2) # pre-dec R1 -> stores R0 at base+count-1 .. base+0!
    a.comi(1, 0)
    a.bcfa(0, lbl)


def build_cattrax():
    """CATTRAX.BIN: Arcadia 2001 Cat Trax maze chaser in real Signetics 2650 code!
    UVI RAM vars ($1940..$194F):
      $1940: cat_x, $1941: cat_y, $1942: dog1_x, $1943: dog1_y, $1944: dog2_x, $1945: dog2_y, $1946: snd_tmr
    """
    a = Asm2650(0x0000)
    # Colors: bg=6 (Blue), fg=1 (Yellow) -> (1<<3)|6 = 0x0E
    a.lodi(0, 0x0E); a.stra(0, 0x18F9)
    # Draw colorful top/bottom walls & maze lanes
    emit_fill_row(a, 0x1800, 0xA1, 16) # Cyan bricks row 0
    emit_fill_row(a, 0x1AA0, 0xA1, 16) # Cyan bricks row 23
    for row in (3, 6, 9, 12):
        emit_fill_row(a, 0x1800 + row * 16 + 2, 0x92, 12) # Yellow pellets
    for row in (15, 18, 21):
        emit_fill_row(a, 0x1A00 + (row - 13) * 16 + 2, 0xB2, 12) # Green pellets

    # Sprite attributes ($18FA..$18FD): [color<<4 | glyph]
    a.lodi(0, 0x18); a.stra(0, 0x18FA) # Spr0: Yellow Cat (glyph 8)
    a.lodi(0, 0x59); a.stra(0, 0x18FB) # Spr1: Red Dog (glyph 9)
    a.lodi(0, 0x49); a.stra(0, 0x18FC) # Spr2: Magenta Dog (glyph 9)
    a.lodi(0, 0x03); a.stra(0, 0x18FD) # Spr3: White Bonus (glyph 3)

    a.lodi(0, 60); a.stra(0, 0x1940)
    a.lodi(0, 96); a.stra(0, 0x1941)
    a.lodi(0, 20); a.stra(0, 0x1942)
    a.lodi(0, 32); a.stra(0, 0x1943)
    a.lodi(0, 100); a.stra(0, 0x1944)
    a.lodi(0, 152); a.stra(0, 0x1945)
    a.lodi(0, 14); a.stra(0, 0x1946)
    # Intro jingle on UVI audio ($18FD pitch, $18FE vol)
    a.lodi(0, 24); a.stra(0, 0x18FD)
    a.lodi(0, 6);  a.stra(0, 0x18FE)

    a.label("loop")
    # Read P1 ($1900)
    a.loda(2, 0x1900)
    # Up (b0)
    a.lodi(0, 0); a.lodz(2); a.andi(0, 0x01); a.bcta(0, "c_dn")
    a.loda(0, 0x1941); a.subi(0, 2); a.stra(0, 0x1941)
    a.label("c_dn")
    a.lodz(2); a.andi(0, 0x02); a.bcta(0, "c_lt")
    a.loda(0, 0x1941); a.addi(0, 2); a.stra(0, 0x1941)
    a.label("c_lt")
    a.lodz(2); a.andi(0, 0x04); a.bcta(0, "c_rt")
    a.loda(0, 0x1940); a.subi(0, 2); a.stra(0, 0x1940)
    a.label("c_rt")
    a.lodz(2); a.andi(0, 0x08); a.bcta(0, "c_ai")
    a.loda(0, 0x1940); a.addi(0, 2); a.stra(0, 0x1940)

    # Dogs patrol toward cat
    a.label("c_ai")
    a.loda(0, 0x1942); a.coma(0, 0x1940); a.bcta(2, "d1_r")
    a.subi(0, 1); a.bcta(3, "d1_x")
    a.label("d1_r"); a.addi(0, 1)
    a.label("d1_x"); a.stra(0, 0x1942)
    a.loda(0, 0x1943); a.coma(0, 0x1941); a.bcta(2, "d1_d")
    a.subi(0, 1); a.bcta(3, "d1_y")
    a.label("d1_d"); a.addi(0, 1)
    a.label("d1_y"); a.stra(0, 0x1943)

    a.loda(0, 0x1944); a.addi(0, 1); a.andi(0, 0x7F); a.stra(0, 0x1944)

    # Sound timer
    a.loda(0, 0x1946); a.comi(0, 0); a.bcta(0, "upd_spr")
    a.subi(0, 1); a.stra(0, 0x1946); a.bcfa(0, "upd_spr")
    a.lodi(0, 0); a.stra(0, 0x18FE)

    # Update UVI hardware sprite positions ($18F0..$18F7)
    a.label("upd_spr")
    a.loda(0, 0x1941); a.stra(0, 0x18F0); a.loda(0, 0x1940); a.stra(0, 0x18F1)
    a.loda(0, 0x1943); a.stra(0, 0x18F2); a.loda(0, 0x1942); a.stra(0, 0x18F3)
    a.loda(0, 0x1945); a.stra(0, 0x18F4); a.loda(0, 0x1944); a.stra(0, 0x18F5)
    a.lodi(0, 72);     a.stra(0, 0x18F6); a.lodi(0, 60);     a.stra(0, 0x18F7)

    a.halt() # yield frame cleanly!
    a.bcta(3, "loop")
    return a.finish(4096)


def build_jungler():
    """JUNGLER.BIN: Arcadia 2001 Jungler Arena shooter in real Signetics 2650 code!"""
    a = Asm2650(0x0000)
    a.lodi(0, 0x17); a.stra(0, 0x18F9) # Black bg (7), Cyan fg (2)
    emit_fill_row(a, 0x1800, 0xB1, 16) # Green borders
    emit_fill_row(a, 0x1AA0, 0xB1, 16)
    emit_fill_row(a, 0x1840, 0xE1, 16) # Blue arena barrier
    emit_fill_row(a, 0x1A40, 0xE1, 16)

    a.lodi(0, 0x2A); a.stra(0, 0x18FA) # Spr0: Cyan Ship
    a.lodi(0, 0x1B); a.stra(0, 0x18FB) # Spr1: Yellow Laser
    a.lodi(0, 0x59); a.stra(0, 0x18FC) # Spr2: Red Jungler
    a.lodi(0, 0x49); a.stra(0, 0x18FD) # Spr3: Magenta Jungler

    a.lodi(0, 60); a.stra(0, 0x1940)  # ship_x
    a.lodi(0, 0);  a.stra(0, 0x1941)  # laser_y (0=off)
    a.lodi(0, 60); a.stra(0, 0x1942)  # laser_x
    a.lodi(0, 20); a.stra(0, 0x1943)  # en1_x
    a.lodi(0, 96); a.stra(0, 0x1944)  # en2_x
    a.lodi(0, 12); a.stra(0, 0x1945)  # snd_tmr
    a.lodi(0, 18); a.stra(0, 0x18FD); a.lodi(0, 6); a.stra(0, 0x18FE)

    a.label("loop")
    a.loda(2, 0x1900)
    a.lodz(2); a.andi(0, 0x04); a.bcta(0, "jr")
    a.loda(0, 0x1940); a.subi(0, 2); a.stra(0, 0x1940)
    a.label("jr")
    a.lodz(2); a.andi(0, 0x08); a.bcta(0, "jf")
    a.loda(0, 0x1940); a.addi(0, 2); a.stra(0, 0x1940)
    a.label("jf")
    a.lodz(2); a.andi(0, 0x10); a.bcta(0, "jstep")
    a.loda(0, 0x1941); a.comi(0, 0); a.bcfa(0, "jstep")
    a.lodi(0, 152); a.stra(0, 0x1941)
    a.loda(0, 0x1940); a.stra(0, 0x1942)
    a.lodi(0, 10); a.stra(0, 0x18FD); a.lodi(0, 6); a.stra(0, 0x18FE)
    a.lodi(0, 8); a.stra(0, 0x1945)

    a.label("jstep")
    a.loda(0, 0x1941); a.comi(0, 0); a.bcta(0, "jen")
    a.subi(0, 6); a.comi(0, 16); a.bcta(1, "jok")
    a.lodi(0, 0)
    a.label("jok"); a.stra(0, 0x1941)

    a.label("jen")
    a.loda(0, 0x1943); a.addi(0, 2); a.andi(0, 0x7F); a.stra(0, 0x1943)
    a.loda(0, 0x1944); a.subi(0, 2); a.andi(0, 0x7F); a.stra(0, 0x1944)

    a.loda(0, 0x1945); a.comi(0, 0); a.bcta(0, "jspr")
    a.subi(0, 1); a.stra(0, 0x1945); a.bcfa(0, "jspr")
    a.lodi(0, 0); a.stra(0, 0x18FE)

    a.label("jspr")
    a.lodi(0, 160);    a.stra(0, 0x18F0); a.loda(0, 0x1940); a.stra(0, 0x18F1)
    a.loda(0, 0x1941); a.stra(0, 0x18F2); a.loda(0, 0x1942); a.stra(0, 0x18F3)
    a.lodi(0, 48);     a.stra(0, 0x18F4); a.loda(0, 0x1943); a.stra(0, 0x18F5)
    a.lodi(0, 88);     a.stra(0, 0x18F6); a.loda(0, 0x1944); a.stra(0, 0x18F7)

    a.halt()
    a.bcta(3, "loop")
    return a.finish(4096)


def build_arcduel():
    """ARCDUEL.BIN: 1P/2P [NET2P] Arcadia 2001 Duel Pong in real Signetics 2650 code!"""
    a = Asm2650(0x0000)
    a.lodi(0, 0x07); a.stra(0, 0x18F9) # Black bg, White fg
    emit_fill_row(a, 0x1800, 0xB1, 16)
    emit_fill_row(a, 0x1AA0, 0xB1, 16)
    for row in range(2, 13, 2):
        a.lodi(0, 0xEB); a.stra(0, 0x1800 + row * 16 + 8)
    for row in range(14, 22, 2):
        a.lodi(0, 0xEB); a.stra(0, 0x1A00 + (row - 13) * 16 + 8)

    a.lodi(0, 0x2D); a.stra(0, 0x18FA) # Spr0: Cyan P1 paddle
    a.lodi(0, 0x3D); a.stra(0, 0x18FB) # Spr1: Green P2 paddle
    a.lodi(0, 0x03); a.stra(0, 0x18FC) # Spr2: White Ball

    a.lodi(0, 88); a.stra(0, 0x1940)  # p1_y
    a.lodi(0, 88); a.stra(0, 0x1941)  # p2_y
    a.lodi(0, 64); a.stra(0, 0x1942)  # bx
    a.lodi(0, 92); a.stra(0, 0x1943)  # by
    a.lodi(0, 2);  a.stra(0, 0x1944)  # dx
    a.lodi(0, 2);  a.stra(0, 0x1945)  # dy
    a.lodi(0, 0);  a.stra(0, 0x1946)  # p2_human
    a.lodi(0, 12); a.stra(0, 0x1947)  # snd_tmr
    a.lodi(0, 20); a.stra(0, 0x18FD); a.lodi(0, 6); a.stra(0, 0x18FE)

    a.label("loop")
    a.loda(2, 0x1900)
    a.lodz(2); a.andi(0, 0x01); a.bcta(0, "p1d")
    a.loda(0, 0x1940); a.subi(0, 3); a.stra(0, 0x1940)
    a.label("p1d")
    a.lodz(2); a.andi(0, 0x02); a.bcta(0, "p2c")
    a.loda(0, 0x1940); a.addi(0, 3); a.stra(0, 0x1940)

    a.label("p2c")
    a.loda(2, 0x1904); a.comi(2, 0); a.bcta(0, "p2ai")
    a.lodi(0, 1); a.stra(0, 0x1946)
    a.lodz(2); a.andi(0, 0x01); a.bcta(0, "p2d")
    a.loda(0, 0x1941); a.subi(0, 3); a.stra(0, 0x1941)
    a.label("p2d")
    a.lodz(2); a.andi(0, 0x02); a.bcta(0, "ball")
    a.loda(0, 0x1941); a.addi(0, 3); a.stra(0, 0x1941)
    a.bcta(3, "ball")

    a.label("p2ai")
    a.loda(0, 0x1946); a.comi(0, 0); a.bcfa(0, "ball")
    a.loda(0, 0x1943); a.stra(0, 0x1941)

    a.label("ball")
    a.loda(0, 0x1942); a.loda(1, 0x1944); a.addz(1); a.stra(0, 0x1942)
    a.comi(0, 16); a.bcta(1, "br")
    a.lodi(0, 2); a.stra(0, 0x1944)
    a.lodi(0, 14); a.stra(0, 0x18FD); a.lodi(0, 6); a.stra(0, 0x18FE); a.lodi(0, 6); a.stra(0, 0x1947)
    a.label("br")
    a.loda(0, 0x1942); a.comi(0, 108); a.bcta(2, "by")
    a.lodi(0, 254); a.stra(0, 0x1944)
    a.lodi(0, 22); a.stra(0, 0x18FD); a.lodi(0, 6); a.stra(0, 0x18FE); a.lodi(0, 6); a.stra(0, 0x1947)
    a.label("by")
    a.loda(0, 0x1943); a.loda(1, 0x1945); a.addz(1); a.stra(0, 0x1943)
    a.comi(0, 16); a.bcta(1, "by2"); a.lodi(0, 2); a.stra(0, 0x1945)
    a.label("by2")
    a.loda(0, 0x1943); a.comi(0, 172); a.bcta(2, "dsnd"); a.lodi(0, 254); a.stra(0, 0x1945)

    a.label("dsnd")
    a.loda(0, 0x1947); a.comi(0, 0); a.bcta(0, "dspr")
    a.subi(0, 1); a.stra(0, 0x1947); a.bcfa(0, "dspr")
    a.lodi(0, 0); a.stra(0, 0x18FE)

    a.label("dspr")
    a.loda(0, 0x1940); a.stra(0, 0x18F0); a.lodi(0, 8);   a.stra(0, 0x18F1)
    a.loda(0, 0x1941); a.stra(0, 0x18F2); a.lodi(0, 112); a.stra(0, 0x18F3)
    a.loda(0, 0x1943); a.stra(0, 0x18F4); a.loda(0, 0x1942); a.stra(0, 0x18F5)

    a.halt()
    a.bcta(3, "loop")
    return a.finish(4096)


def main():
    out_prefix = ROOT / "arcadia_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(ROOT / "arcadia_vm.c"),
         "-o", str(out_prefix), "--prefix", "ARCADIA_VM"],
        check=True,
    )
    code_b = (ROOT / "arcadia_vm_gen.code.bin").read_bytes()
    data_b = (ROOT / "arcadia_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "arcadia_vm_gen.h").read_text()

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
        "/* Auto-generated by tools/gen_arcadia_assets.py — DO NOT EDIT */\n"
        "#pragma once\n"
        "#include <stdint.h>\n"
        "#ifdef __AVR__\n#include <avr/pgmspace.h>\n#elif !defined(PROGMEM)\n#define PROGMEM\n#endif\n\n"
        + hdr_in
        + f"\n#define ARCADIA_VM_DATA_INIT_OFF {init_off}u\n"
        + f"#define ARCADIA_VM_DATA_INIT_LEN {len(init_slice)}u\n\n"
        + c_arr("arcadia_vm_code", code_b) + "\n\n"
        + c_arr("arcadia_vm_data_init", init_slice) + "\n"
    )
    (ROOT / "arcadia_vm_gen.h").write_text(out_h)
    for tmp in (ROOT / "arcadia_vm_gen.code.bin", ROOT / "arcadia_vm_gen.data.bin"):
        if tmp.exists():
            tmp.unlink()

    tot = len(code_b) + len(data_b) + 475
    print(f"Generated arcadia_vm_gen.h: code={len(code_b)} B, data={len(data_b)} B, init={len(init_slice)} B, total+font={tot} B / 30720 B")
    assert tot <= 30720, f"Arena overflow: {tot}"

    ddir = ROOT / "default"
    ddir.mkdir(exist_ok=True)
    for fn, builder in (
        ("CATTRAX.BIN", build_cattrax),
        ("JUNGLER.BIN", build_jungler),
        ("ARCDUEL.BIN", build_arcduel),
    ):
        rom = builder()
        (ddir / fn).write_bytes(rom)
        print(f"Generated default/{fn}: {len(rom)} B")


if __name__ == "__main__":
    main()
