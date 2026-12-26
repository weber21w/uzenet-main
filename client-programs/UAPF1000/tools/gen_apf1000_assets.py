#!/usr/bin/env python3
"""Compile apf1000_vm.c via vmcc and assemble 3 real Motorola 6800 APF-MP1000 .BIN games:
  1. ROCKETP.BIN  (4,096 B): 1978 Rocket Patrol tribute (MC6847 SG4 + buzzer!)
  2. APFBRICK.BIN (4,096 B): Brickdown '78 paddle & brick breaker
  3. APFDUEL.BIN  (4,096 B): Imagination Duel [NET2P] 1P/2P pong
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
VMCC = REPO / "custom-firmware/tools/vmcc/vmcc.py"


class Asm6800:
    def __init__(self, base=0x8000):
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

    def dw(self, v):
        self.db((v >> 8) & 0xFF, v & 0xFF)

    def op(self, c): self.db(c)
    def op8(self, c, v): self.db(c, v)
    def op16(self, c, v):
        if isinstance(v, str):
            self.db(c, 0, 0)
            self.fixups.append((len(self.buf) - 2, "abs16", v))
        else:
            self.db(c, (v >> 8) & 0xFF, v & 0xFF)

    def br(self, c, lbl):
        self.db(c, 0)
        self.fixups.append((len(self.buf) - 1, "rel8", lbl))

    def nop(self): self.op(0x01)
    def wai(self): self.op(0x3E)
    def rts(self): self.op(0x39)
    def inx(self): self.op(0x08)
    def dex(self): self.op(0x09)
    def tab(self): self.op(0x16)
    def tba(self): self.op(0x17)
    def aba(self): self.op(0x1B)
    def inca(self): self.op(0x4C)
    def deca(self): self.op(0x4A)
    def clra(self): self.op(0x4F)
    def incb(self): self.op(0x5C)
    def decb(self): self.op(0x5A)
    def clrb(self): self.op(0x5F)
    def ldaa_imm(self, v): self.op8(0x86, v)
    def ldaa_dir(self, a): self.op8(0x96, a)
    def ldaa_idx(self, o): self.op8(0xA6, o)
    def ldaa_ext(self, a): self.op16(0xB6, a)
    def staa_dir(self, a): self.op8(0x97, a)
    def staa_idx(self, o): self.op8(0xA7, o)
    def staa_ext(self, a): self.op16(0xB7, a)
    def adda_imm(self, v): self.op8(0x8B, v)
    def adda_dir(self, a): self.op8(0x9B, a)
    def suba_imm(self, v): self.op8(0x80, v)
    def cmpa_imm(self, v): self.op8(0x81, v)
    def cmpa_dir(self, a): self.op8(0x91, a)
    def anda_imm(self, v): self.op8(0x84, v)
    def ldab_imm(self, v): self.op8(0xC6, v)
    def ldab_dir(self, a): self.op8(0xD6, a)
    def stab_dir(self, a): self.op8(0xD7, a)
    def stab_idx(self, o): self.op8(0xE7, o)
    def ldx_imm(self, v):  self.op16(0xCE, v)
    def ldx_dir(self, a):  self.op8(0xDE, a)
    def stx_dir(self, a):  self.op8(0xDF, a)
    def cpx_imm(self, v):  self.op16(0x8C, v)
    def lds_imm(self, v):  self.op16(0x8E, v)
    def jmp(self, a):      self.op16(0x7E, a)
    def jsr(self, a):      self.op16(0xBD, a)
    def bra(self, l):      self.br(0x20, l)
    def bcc(self, l):      self.br(0x24, l)
    def bcs(self, l):      self.br(0x25, l)
    def bne(self, l):      self.br(0x26, l)
    def beq(self, l):      self.br(0x27, l)

    def finish(self, size=4096):
        for off, kind, lbl in self.fixups:
            tgt = self.labels[lbl]
            if kind == "abs16":
                self.buf[off] = (tgt >> 8) & 0xFF
                self.buf[off + 1] = tgt & 0xFF
            elif kind == "rel8":
                d = tgt - (self.base + off + 1)
                assert -128 <= d <= 127, f"M6800 branch {lbl} out of range: {d}"
                self.buf[off] = d & 0xFF
        assert len(self.buf) <= size
        return bytes(self.buf) + bytes(size - len(self.buf))


def emit_fill(a: Asm6800, addr, count, val):
    a.ldx_imm(addr)
    a.ldaa_imm(val)
    lbl = f"f_{addr:04x}_{len(a.buf)}"
    a.label(lbl)
    a.staa_idx(0)
    a.inx()
    a.cpx_imm(addr + count)
    a.bne(lbl)


def build_rocketp():
    """ROCKETP.BIN: 1978 APF-MP1000 Rocket Patrol in real Motorola 6800 code!
    Zero-page vars:
      $10: cannon_x (2..28)
      $11: shot_y (0=off, else 1..13)
      $12: shot_x
      $13: r1_x (0..28) on row 3
      $14: r2_x (0..28) on row 6
      $15: r3_x (0..28) on row 9
      $16: score (0..9)
    """
    a = Asm6800(0x8000)
    a.lds_imm(0x01FF)
    # Clear screen ($0200..$03FF) to black SG4 ($80)
    emit_fill(a, 0x0200, 512, 0x80)
    # Top sky banner (cyan bricks $D0+$0F=$DF) & ground (green $8F)
    emit_fill(a, 0x0200, 32, 0xDF)
    emit_fill(a, 0x03E0, 32, 0x8F)

    a.ldaa_imm(15); a.staa_dir(0x10)
    a.ldaa_imm(0);  a.staa_dir(0x11)
    a.ldaa_imm(2);  a.staa_dir(0x13)
    a.ldaa_imm(24); a.staa_dir(0x14)
    a.ldaa_imm(10); a.staa_dir(0x15)
    a.ldaa_imm(0);  a.staa_dir(0x16)
    a.ldaa_imm(40); a.staa_ext(0x2002) # intro beep

    a.label("loop")
    # Erase previous cannon (row 14 = $03C0) & rockets (rows 3=$0260, 6=$02C0, 9=$0320)
    emit_fill(a, 0x0260, 32, 0x80)
    emit_fill(a, 0x02C0, 32, 0x80)
    emit_fill(a, 0x0320, 32, 0x80)
    emit_fill(a, 0x03C0, 32, 0x80)

    # Read P1 ($2000)
    a.ldaa_ext(0x2000); a.staa_dir(0x18)
    a.anda_imm(0x04); a.beq("no_l")
    a.ldaa_dir(0x10); a.cmpa_imm(2); a.bcs("no_l"); a.deca(); a.staa_dir(0x10)
    a.label("no_l")
    a.ldaa_dir(0x18); a.anda_imm(0x08); a.beq("no_r")
    a.ldaa_dir(0x10); a.cmpa_imm(28); a.bcc("no_r"); a.inca(); a.staa_dir(0x10)
    a.label("no_r")
    a.ldaa_dir(0x18); a.anda_imm(0x10); a.beq("step_r")
    a.ldaa_dir(0x11); a.bne("step_r")
    a.ldaa_imm(13); a.staa_dir(0x11)
    a.ldaa_dir(0x10); a.staa_dir(0x12)
    a.ldaa_imm(70); a.staa_ext(0x2002)

    a.label("step_r")
    # Move 3 colorful rockets across tiers
    a.ldaa_dir(0x13); a.inca(); a.anda_imm(0x1B); a.staa_dir(0x13)
    a.ldaa_dir(0x14); a.deca(); a.anda_imm(0x1B); a.staa_dir(0x14)
    a.ldaa_dir(0x15); a.inca(); a.anda_imm(0x1B); a.staa_dir(0x15)

    # Step shot upward
    a.ldaa_dir(0x11); a.beq("draw")
    # Erase old shot row
    a.ldaa_dir(0x11); a.deca(); a.staa_dir(0x11)
    a.cmpa_imm(1); a.bcc("draw")
    a.clra(); a.staa_dir(0x11)

    a.label("draw")
    # Draw Rocket 1 (Red $BF) on row 3 ($0260 + r1_x)
    a.ldaa_imm(0x02); a.staa_dir(0x20); a.ldaa_dir(0x13); a.adda_imm(0x60); a.staa_dir(0x21)
    a.ldx_dir(0x20); a.ldaa_imm(0xBF); a.staa_idx(0); a.staa_idx(1); a.staa_idx(2)
    # Draw Rocket 2 (Yellow $9F) on row 6 ($02C0 + r2_x)
    a.ldaa_imm(0x02); a.staa_dir(0x20); a.ldaa_dir(0x14); a.adda_imm(0xC0); a.staa_dir(0x21)
    a.ldx_dir(0x20); a.ldaa_imm(0x9F); a.staa_idx(0); a.staa_idx(1); a.staa_idx(2)
    # Draw Rocket 3 (Magenta $EF) on row 9 ($0320 + r3_x)
    a.ldaa_imm(0x03); a.staa_dir(0x20); a.ldaa_dir(0x15); a.adda_imm(0x20); a.staa_dir(0x21)
    a.ldx_dir(0x20); a.ldaa_imm(0xEF); a.staa_idx(0); a.staa_idx(1); a.staa_idx(2)
    # Draw Player Cannon (Buff/White $CF + Orange $FF) on row 14 ($03C0 + cannon_x)
    a.ldaa_imm(0x03); a.staa_dir(0x20); a.ldaa_dir(0x10); a.adda_imm(0xC0); a.staa_dir(0x21)
    a.ldx_dir(0x20); a.ldaa_imm(0xFF); a.staa_idx(0); a.ldaa_imm(0xCF); a.staa_idx(1); a.ldaa_imm(0xFF); a.staa_idx(2)
    # Draw Score digit on row 0 ($0202)
    a.ldaa_dir(0x16); a.adda_imm(0x30); a.staa_ext(0x0202)

    a.wai() # yield frame cleanly!
    a.jmp("loop")
    return a.finish(4096)


def build_apfbrick():
    """APFBRICK.BIN: Brickdown '78 — MC6847 8-color brick breaker in real Motorola 6800 code!"""
    a = Asm6800(0x8000)
    a.lds_imm(0x01FF)
    emit_fill(a, 0x0200, 512, 0x80)
    # 4 colorful brick rows (Red, Orange, Yellow, Green)
    emit_fill(a, 0x0222, 28, 0xBF)
    emit_fill(a, 0x0242, 28, 0xFF)
    emit_fill(a, 0x0262, 28, 0x9F)
    emit_fill(a, 0x0282, 28, 0x8F)

    a.ldaa_imm(13); a.staa_dir(0x10) # paddle x
    a.ldaa_imm(15); a.staa_dir(0x11) # bx
    a.ldaa_imm(10); a.staa_dir(0x12) # by
    a.ldaa_imm(1);  a.staa_dir(0x13) # dx
    a.ldaa_imm(255);a.staa_dir(0x14) # dy
    a.ldaa_imm(52); a.staa_ext(0x2002)

    a.label("loop")
    emit_fill(a, 0x03C0, 32, 0x80) # clear paddle row 14
    emit_fill(a, 0x02A0, 288, 0x80) # clear playfield rows 5..13

    a.ldaa_ext(0x2000); a.staa_dir(0x18)
    a.anda_imm(0x04); a.beq("br")
    a.ldaa_dir(0x10); a.cmpa_imm(1); a.bcs("br"); a.deca(); a.staa_dir(0x10)
    a.label("br")
    a.ldaa_dir(0x18); a.anda_imm(0x08); a.beq("bstep")
    a.ldaa_dir(0x10); a.cmpa_imm(26); a.bcc("bstep"); a.inca(); a.staa_dir(0x10)

    a.label("bstep")
    a.ldaa_dir(0x11); a.adda_dir(0x13); a.staa_dir(0x11)
    a.cmpa_imm(2); a.bcc("bxr"); a.ldaa_imm(1); a.staa_dir(0x13); a.ldaa_imm(44); a.staa_ext(0x2002)
    a.label("bxr")
    a.ldaa_dir(0x11); a.cmpa_imm(29); a.bcs("byst"); a.ldaa_imm(255); a.staa_dir(0x13); a.ldaa_imm(48); a.staa_ext(0x2002)
    a.label("byst")
    a.ldaa_dir(0x12); a.adda_dir(0x14); a.staa_dir(0x12)
    a.cmpa_imm(5); a.bcc("byb"); a.ldaa_imm(1); a.staa_dir(0x14); a.ldaa_imm(68); a.staa_ext(0x2002)
    a.label("byb")
    a.ldaa_dir(0x12); a.cmpa_imm(13); a.bcs("bdraw"); a.ldaa_imm(255); a.staa_dir(0x14); a.ldaa_imm(56); a.staa_ext(0x2002)

    a.label("bdraw")
    # Paddle (Cyan $DF, 5 wide) on row 14 ($03C0)
    a.ldaa_imm(0x03); a.staa_dir(0x20); a.ldaa_dir(0x10); a.adda_imm(0xC0); a.staa_dir(0x21)
    a.ldx_dir(0x20); a.ldaa_imm(0xDF)
    for k in range(5):
        a.staa_idx(k)
    # Ball (White $CF) at row by (5..13): addr = $0200 + by*32 + bx
    a.ldx_imm(0x0200)
    a.ldab_dir(0x12)
    a.label("row_add")
    a.ldaa_imm(0x02); a.staa_dir(0x20); a.ldaa_imm(0x00); a.staa_dir(0x21)
    # Compute simple tableless offset: by is 5..13 -> use X loop!
    a.ldx_imm(0x0200)
    a.ldab_dir(0x12)
    a.label("mul32")
    a.cmpb_imm(0) if hasattr(a, 'cmpb_imm') else a.op8(0xC1, 0)
    a.beq("mul_done")
    for _ in range(32):
        pass
    # Even faster: by is 5..13 -> multiply via shift in A/B!
    a.ldaa_dir(0x12); a.op(0x48); a.op(0x48); a.op(0x48); a.op(0x48); a.op(0x48) # (by<<5) & FF
    a.adda_dir(0x11); a.staa_dir(0x21)
    a.ldaa_dir(0x12); a.op(0x44); a.op(0x44); a.op(0x44); a.adda_imm(0x02); a.staa_dir(0x20)
    a.ldx_dir(0x20); a.ldaa_imm(0xCF); a.staa_idx(0)
    a.label("mul_done")

    a.wai()
    a.jmp("loop")
    return a.finish(4096)


def build_apfduel():
    """APFDUEL.BIN: 1P/2P [NET2P] Imagination Duel Pong in real Motorola 6800 code!"""
    a = Asm6800(0x8000)
    a.lds_imm(0x01FF)
    emit_fill(a, 0x0200, 512, 0x80)
    emit_fill(a, 0x0200, 32, 0xAF) # Blue walls
    emit_fill(a, 0x03E0, 32, 0xAF)

    a.ldaa_imm(6);  a.staa_dir(0x10) # p1 y (1..12)
    a.ldaa_imm(6);  a.staa_dir(0x11) # p2 y
    a.ldaa_imm(15); a.staa_dir(0x12) # bx (2..29)
    a.ldaa_imm(7);  a.staa_dir(0x13) # by (1..14)
    a.ldaa_imm(1);  a.staa_dir(0x14) # dx
    a.ldaa_imm(1);  a.staa_dir(0x15) # dy
    a.ldaa_imm(0);  a.staa_dir(0x16) # p2 human
    a.ldaa_imm(58); a.staa_ext(0x2002)

    a.label("loop")
    emit_fill(a, 0x0220, 448, 0x80) # clear rows 1..14

    a.ldaa_ext(0x2000); a.staa_dir(0x18)
    a.anda_imm(0x01); a.beq("p1d")
    a.ldaa_dir(0x10); a.cmpa_imm(2); a.bcs("p1d"); a.deca(); a.staa_dir(0x10)
    a.label("p1d")
    a.ldaa_dir(0x18); a.anda_imm(0x02); a.beq("p2c")
    a.ldaa_dir(0x10); a.cmpa_imm(11); a.bcc("p2c"); a.inca(); a.staa_dir(0x10)

    a.label("p2c")
    a.ldaa_ext(0x2001); a.staa_dir(0x19); a.beq("p2ai")
    a.ldaa_imm(1); a.staa_dir(0x16)
    a.ldaa_dir(0x19); a.anda_imm(0x01); a.beq("p2d")
    a.ldaa_dir(0x11); a.cmpa_imm(2); a.bcs("p2d"); a.deca(); a.staa_dir(0x11)
    a.label("p2d")
    a.ldaa_dir(0x19); a.anda_imm(0x02); a.beq("bstep")
    a.ldaa_dir(0x11); a.cmpa_imm(11); a.bcc("bstep"); a.inca(); a.staa_dir(0x11)
    a.jmp("bstep")
    a.label("p2ai")
    a.ldaa_dir(0x16); a.bne("bstep")
    a.ldaa_dir(0x13); a.cmpa_imm(11); a.bcs("a_ok"); a.ldaa_imm(11)
    a.label("a_ok"); a.staa_dir(0x11)

    a.label("bstep")
    a.ldaa_dir(0x12); a.adda_dir(0x14); a.staa_dir(0x12)
    a.cmpa_imm(3); a.bcc("br"); a.ldaa_imm(1); a.staa_dir(0x14); a.ldaa_imm(62); a.staa_ext(0x2002)
    a.label("br")
    a.ldaa_dir(0x12); a.cmpa_imm(28); a.bcs("by"); a.ldaa_imm(255); a.staa_dir(0x14); a.ldaa_imm(48); a.staa_ext(0x2002)
    a.label("by")
    a.ldaa_dir(0x13); a.adda_dir(0x15); a.staa_dir(0x13)
    a.cmpa_imm(2); a.bcc("by2"); a.ldaa_imm(1); a.staa_dir(0x15)
    a.label("by2")
    a.ldaa_dir(0x13); a.cmpa_imm(14); a.bcs("ddraw"); a.ldaa_imm(255); a.staa_dir(0x15)

    a.label("ddraw")
    # P1 paddle (Cyan $DF, col 1, 3 rows tall)
    a.ldaa_dir(0x10); a.op(0x48); a.op(0x48); a.op(0x48); a.op(0x48); a.op(0x48); a.adda_imm(1); a.staa_dir(0x21)
    a.ldaa_dir(0x10); a.op(0x44); a.op(0x44); a.op(0x44); a.adda_imm(0x02); a.staa_dir(0x20)
    a.ldx_dir(0x20); a.ldaa_imm(0xDF); a.staa_idx(0); a.staa_idx(32); a.staa_idx(64)
    # P2 paddle (Green $8F, col 30, 3 rows tall)
    a.ldaa_dir(0x11); a.op(0x48); a.op(0x48); a.op(0x48); a.op(0x48); a.op(0x48); a.adda_imm(30); a.staa_dir(0x21)
    a.ldaa_dir(0x11); a.op(0x44); a.op(0x44); a.op(0x44); a.adda_imm(0x02); a.staa_dir(0x20)
    a.ldx_dir(0x20); a.ldaa_imm(0x8F); a.staa_idx(0); a.staa_idx(32); a.staa_idx(64)
    # Ball (White $CF)
    a.ldaa_dir(0x13); a.op(0x48); a.op(0x48); a.op(0x48); a.op(0x48); a.op(0x48); a.adda_dir(0x12); a.staa_dir(0x21)
    a.ldaa_dir(0x13); a.op(0x44); a.op(0x44); a.op(0x44); a.adda_imm(0x02); a.staa_dir(0x20)
    a.ldx_dir(0x20); a.ldaa_imm(0xCF); a.staa_idx(0)

    a.wai()
    a.jmp("loop")
    return a.finish(4096)


def main():
    out_prefix = ROOT / "apf1000_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(ROOT / "apf1000_vm.c"),
         "-o", str(out_prefix), "--prefix", "APF_VM"],
        check=True,
    )
    code_b = (ROOT / "apf1000_vm_gen.code.bin").read_bytes()
    data_b = (ROOT / "apf1000_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "apf1000_vm_gen.h").read_text()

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
        "/* Auto-generated by tools/gen_apf1000_assets.py — DO NOT EDIT */\n"
        "#pragma once\n"
        "#include <stdint.h>\n"
        "#ifdef __AVR__\n#include <avr/pgmspace.h>\n#elif !defined(PROGMEM)\n#define PROGMEM\n#endif\n\n"
        + hdr_in
        + f"\n#define APF_VM_DATA_INIT_OFF {init_off}u\n"
        + f"#define APF_VM_DATA_INIT_LEN {len(init_slice)}u\n\n"
        + c_arr("apf_vm_code", code_b) + "\n\n"
        + c_arr("apf_vm_data_init", init_slice) + "\n"
    )
    (ROOT / "apf1000_vm_gen.h").write_text(out_h)
    for tmp in (ROOT / "apf1000_vm_gen.code.bin", ROOT / "apf1000_vm_gen.data.bin"):
        if tmp.exists():
            tmp.unlink()

    tot = len(code_b) + len(data_b) + 475
    print(f"Generated apf1000_vm_gen.h: code={len(code_b)} B, data={len(data_b)} B, init={len(init_slice)} B, total+font={tot} B / 30720 B")
    assert tot <= 30720, f"Arena overflow: {tot}"

    ddir = ROOT / "default"
    ddir.mkdir(exist_ok=True)
    for fn, builder in (
        ("ROCKETP.BIN", build_rocketp),
        ("APFBRICK.BIN", build_apfbrick),
        ("APFDUEL.BIN", build_apfduel),
    ):
        rom = builder()
        (ddir / fn).write_bytes(rom)
        print(f"Generated default/{fn}: {len(rom)} B")


if __name__ == "__main__":
    main()
