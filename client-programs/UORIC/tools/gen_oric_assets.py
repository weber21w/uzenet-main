#!/usr/bin/env python3
"""Compile oric_io_vm.c via vmcc and assemble:
  - Built-in 4 KiB Oric-1 / Atmos 6502 Boot Monitor ROM ($F000-$FFFF)
  - 3 real 6502 Oric .TAP cassette games (authentic $16 $16 $16 $24 .TAP header!):
      1. XENON1.TAP   — Oric-1 Xenon 1 Hi-Res 8-color space shooter + AY-3-8912
      2. DEFENCE.TAP  — Oric Atmos Defence Force Hi-Res mountain defender + AY-3-8912
      3. ORICDUEL.TAP — Atmos Duel [NET2P] 1P/2P Hi-Res neon pong + AY-3-8912
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
VMCC = REPO / "custom-firmware/tools/vmcc/vmcc.py"


class Asm6502:
    def __init__(self, base):
        self.base = base
        self.buf = bytearray()
        self.labels = {}
        self.fixups = []

    @property
    def pc(self): return self.base + len(self.buf)
    def label(self, name): self.labels[name] = self.pc
    def db(self, *bs):
        for b in bs: self.buf.append(b & 0xFF)
    def op(self, c): self.db(c)
    def op8(self, c, v): self.db(c, v)
    def op16(self, c, v):
        if isinstance(v, str):
            self.db(c, 0, 0); self.fixups.append((len(self.buf) - 2, "abs16", v))
        else:
            self.db(c, v & 0xFF, (v >> 8) & 0xFF)
    def br(self, c, l):
        self.db(c, 0); self.fixups.append((len(self.buf) - 1, "rel8", l))

    def lda_imm(self, v): self.op8(0xA9, v)
    def ldx_imm(self, v): self.op8(0xA2, v)
    def ldy_imm(self, v): self.op8(0xA0, v)
    def lda_zp(self, a):  self.op8(0xA5, a)
    def ldx_zp(self, a):  self.op8(0xA6, a)
    def ldy_zp(self, a):  self.op8(0xA4, a)
    def sta_zp(self, a):  self.op8(0x85, a)
    def stx_zp(self, a):  self.op8(0x86, a)
    def sty_zp(self, a):  self.op8(0x84, a)
    def inc_zp(self, a):  self.op8(0xE6, a)
    def dec_zp(self, a):  self.op8(0xC6, a)
    def lda_abs(self, a): self.op16(0xAD, a)
    def sta_abs(self, a): self.op16(0x8D, a)
    def sta_iny(self, z): self.op8(0x91, z)
    def adc_imm(self, v): self.op8(0x69, v)
    def adc_zp(self, a):  self.op8(0x65, a)
    def sbc_imm(self, v): self.op8(0xE9, v)
    def cmp_imm(self, v): self.op8(0xC9, v)
    def cmp_zp(self, a):  self.op8(0xC5, a)
    def cpy_imm(self, v): self.op8(0xC0, v)
    def and_imm(self, v): self.op8(0x29, v)
    def ora_imm(self, v): self.op8(0x09, v)
    def clc(self): self.op(0x18)
    def sec(self): self.op(0x38)
    def sei(self): self.op(0x78)
    def cli(self): self.op(0x58)
    def cld(self): self.op(0xD8)
    def inx(self): self.op(0xE8)
    def dex(self): self.op(0xCA)
    def iny(self): self.op(0xC8)
    def dey(self): self.op(0x88)
    def tax(self): self.op(0xAA)
    def txa(self): self.op(0x8A)
    def tay(self): self.op(0xA8)
    def tya(self): self.op(0x98)
    def txs(self): self.op(0x9A)
    def asl_a(self): self.op(0x0A)
    def pha(self): self.op(0x48)
    def pla(self): self.op(0x68)
    def jsr(self, a): self.op16(0x20, a)
    def jmp(self, a): self.op16(0x4C, a)
    def jmp_ind(self, a): self.op16(0x6C, a)
    def rts(self): self.op(0x60)
    def rti(self): self.op(0x40)
    def beq(self, l): self.br(0xF0, l)
    def bne(self, l): self.br(0xD0, l)
    def bcc(self, l): self.br(0x90, l)
    def bcs(self, l): self.br(0xB0, l)

    def resolve(self):
        for off, kind, lbl in self.fixups:
            tgt = self.labels[lbl]
            if kind == "abs16":
                self.buf[off] = tgt & 0xFF
                self.buf[off + 1] = (tgt >> 8) & 0xFF
            elif kind == "rel8":
                d = tgt - (self.base + off + 1)
                assert -128 <= d <= 127, f"6502 branch {lbl} out of range: {d}"
                self.buf[off] = d & 0xFF
        return bytes(self.buf)

    def finish_rom(self, size, vectors):
        code = self.resolve()
        assert len(code) <= size - 6
        out = bytearray(code) + bytearray([0xFF] * (size - len(code)))
        for idx, v in enumerate(vectors):
            val = self.labels[v] if isinstance(v, str) else v
            p = size - 6 + idx * 2
            out[p] = val & 0xFF
            out[p + 1] = (val >> 8) & 0xFF
        return bytes(out)


def wrap_oric_tap(name: str, start_addr: int, payload: bytes) -> bytes:
    """Wrap raw 6502 machine code in an authentic Oric-1 / Atmos .TAP cassette image!"""
    end_addr = start_addr + len(payload) - 1
    hdr = bytearray([0x16, 0x16, 0x16, 0x24])  # Oric sync + start marker
    hdr.extend([
        0x00, 0x00,                            # reserved
        0x80,                                  # machine code flag
        0xC7,                                  # autostart flag
        (end_addr >> 8) & 0xFF, end_addr & 0xFF,
        (start_addr >> 8) & 0xFF, start_addr & 0xFF,
        0x00,                                  # unused
    ])
    hdr.extend(name.encode("ascii")[:15] + b"\x00")
    return bytes(hdr) + payload


def build_oric_boot_rom():
    """Built-in 4 KiB Oric-1/Atmos Boot Monitor ROM ($F000-$FFFF):
    Enables 6522 VIA Timer 1 IRQ, silences AY-3-8912, and jumps to loaded .TAP entry point!"""
    a = Asm6502(0xF000)
    a.label("reset")
    a.sei(); a.cld()
    a.ldx_imm(0xFF); a.txs()
    a.lda_imm(0xC0); a.sta_abs(0x030E) # VIA IER: enable Timer 1 IRQ (bit 6)
    a.lda_imm(0x00); a.sta_zp(0x00)
    # Fetch .TAP entry point from $0312/$0313 -> store in ZP $F0/$F1 and JMP ($00F0)
    a.lda_abs(0x0312); a.sta_zp(0xF0)
    a.lda_abs(0x0313); a.sta_zp(0xF1)
    a.ora_imm(0x00); a.bne("go_tap")
    a.lda_imm(0x05); a.sta_zp(0xF1); a.lda_imm(0x00); a.sta_zp(0xF0)
    a.label("go_tap")
    a.jmp_ind(0x00F0)

    a.label("irq")
    a.pha()
    a.lda_abs(0x0304) # Ack VIA Timer 1 IRQ
    a.inc_zp(0x00)    # Frame counter $00
    a.pla()
    a.rti()

    a.label("nmi")
    a.rti()
    return a.finish_rom(4096, ("nmi", "reset", "irq"))


def emit_oric_helpers(a: Asm6502):
    """Common 6502 Oric ULA Hi-Res + AY-3-8912 subroutines."""
    # ay_wr(X=reg, A=val) using exact Oric VIA PCR protocol ($030F / $030C)
    a.label("ay_wr")
    a.pha()
    a.stx_zp(0x02)
    a.lda_zp(0x02); a.sta_abs(0x030F)
    a.lda_imm(0xFF); a.sta_abs(0x030C) # Latch reg
    a.lda_imm(0xDD); a.sta_abs(0x030C)
    a.pla(); a.sta_abs(0x030F)
    a.lda_imm(0xEC); a.sta_abs(0x030C) # Write data
    a.lda_imm(0xDD); a.sta_abs(0x030C)
    a.rts()

    # ay_beep(A=period_lo, Y=vol) on AY Channel A
    a.label("ay_beep")
    a.ldx_imm(0); a.jsr("ay_wr")
    a.lda_imm(0); a.ldx_imm(1); a.jsr("ay_wr")
    a.lda_imm(0x3E); a.ldx_imm(7); a.jsr("ay_wr") # Enable Ch A tone
    a.tya(); a.ldx_imm(8); a.jsr("ay_wr")
    a.rts()

    # wait_v: wait for VIA 60 Hz frame counter ($00)
    a.label("wait_v")
    a.lda_zp(0x00)
    a.label("wv_lp")
    a.cmp_zp(0x00); a.beq("wv_lp")
    a.rts()

    # draw_hires_box: ZP $30=y(0..180, multiple of 4), $31=x(1..38), $32=h, $33=ink_attr(0..7), $34=pat(0x40..0x7F)
    # Writes serial ink attribute at col x-1, pattern at col x, and restores white ink (7) at col x+1!
    a.label("draw_box")
    # Compute $A000 + y*40 into ZP $40/$41 using simple repeated addition of 40 (y is in steps of 4 -> y>>2 times 160)
    a.lda_imm(0x00); a.sta_zp(0x40)
    a.lda_imm(0xA0); a.sta_zp(0x41)
    a.ldx_zp(0x30)
    a.label("db_mul")
    a.beq("db_go")
    a.lda_zp(0x40); a.clc(); a.adc_imm(40); a.sta_zp(0x40)
    a.bcc("db_nc"); a.inc_zp(0x41)
    a.label("db_nc")
    a.dex(); a.bne("db_mul")
    a.label("db_go")
    a.ldx_zp(0x32) # height
    a.label("db_row")
    a.ldy_zp(0x31); a.dey()
    a.lda_zp(0x33); a.sta_iny(0x40) # Oric serial ink attribute!
    a.iny()
    a.lda_zp(0x34); a.sta_iny(0x40) # 6-px graphic cell
    a.iny()
    a.lda_imm(0x07); a.sta_iny(0x40) # Restore white ink
    a.lda_zp(0x40); a.clc(); a.adc_imm(40); a.sta_zp(0x40)
    a.bcc("db_rnc"); a.inc_zp(0x41)
    a.label("db_rnc")
    a.dex(); a.bne("db_row")
    a.rts()


def draw_oric_box(a: Asm6502, y, x, h, ink, pat):
    if isinstance(y, int): a.lda_imm(y)
    else: a.lda_zp(y)
    a.sta_zp(0x30)
    if isinstance(x, int): a.lda_imm(x)
    else: a.lda_zp(x)
    a.sta_zp(0x31)
    a.lda_imm(h); a.sta_zp(0x32)
    a.lda_imm(ink); a.sta_zp(0x33)
    a.lda_imm(pat); a.sta_zp(0x34)
    a.jsr("draw_box")


def build_xenon1():
    """XENON1.TAP: Oric-1 Xenon 1 Hi-Res 8-color space shooter + AY-3-8912!"""
    a = Asm6502(0x0500)
    a.label("start")
    a.lda_imm(19); a.sta_zp(0x10) # ship x (2..36)
    a.lda_imm(0);  a.sta_zp(0x11) # shot y (0=off)
    a.lda_imm(19); a.sta_zp(0x12) # shot x
    a.lda_imm(4);  a.sta_zp(0x13) # alien1 x
    a.lda_imm(28); a.sta_zp(0x14) # alien2 x
    a.lda_imm(12); a.sta_zp(0x15) # snd_tmr
    a.lda_imm(90); a.ldy_imm(12); a.jsr("ay_beep")
    a.cli()

    a.label("loop")
    a.jsr("wait_v")
    a.sta_abs(0x0318) # Clear Hi-Res VRAM to clean black ($40)

    a.lda_abs(0x0310); a.sta_zp(0x18)
    a.and_imm(0x04); a.beq("no_l")
    a.lda_zp(0x10); a.cmp_imm(3); a.bcc("no_l"); a.dec_zp(0x10)
    a.label("no_l")
    a.lda_zp(0x18); a.and_imm(0x08); a.beq("no_r")
    a.lda_zp(0x10); a.cmp_imm(36); a.bcs("no_r"); a.inc_zp(0x10)
    a.label("no_r")
    a.lda_zp(0x18); a.and_imm(0x10); a.beq("step_s")
    a.lda_zp(0x11); a.bne("step_s")
    a.lda_imm(152); a.sta_zp(0x11)
    a.lda_zp(0x10); a.sta_zp(0x12)
    a.lda_imm(50); a.ldy_imm(13); a.jsr("ay_beep")
    a.lda_imm(8); a.sta_zp(0x15)

    a.label("step_s")
    a.lda_zp(0x11); a.beq("step_a")
    a.sec(); a.sbc_imm(8); a.sta_zp(0x11)
    a.cmp_imm(16); a.bcs("step_a"); a.lda_imm(0); a.sta_zp(0x11)

    a.label("step_a")
    a.lda_zp(0x00); a.and_imm(3); a.bne("snd_d")
    a.inc_zp(0x13); a.lda_zp(0x13); a.cmp_imm(36); a.bcc("a1ok"); a.lda_imm(3); a.sta_zp(0x13)
    a.label("a1ok")
    a.dec_zp(0x14); a.lda_zp(0x14); a.cmp_imm(3); a.bcs("a2ok"); a.lda_imm(35); a.sta_zp(0x14)
    a.label("a2ok")

    a.label("snd_d")
    a.lda_zp(0x15); a.beq("draw"); a.dec_zp(0x15); a.bne("draw")
    a.lda_imm(0); a.ldx_imm(8); a.jsr("ay_wr")

    a.label("draw")
    # Colorful Oric top & bottom energy bars + starbase shields
    draw_oric_box(a, 12, 4, 4, 6, 0x7F)
    draw_oric_box(a, 12, 18, 4, 3, 0x7F)
    draw_oric_box(a, 12, 32, 4, 6, 0x7F)
    draw_oric_box(a, 136, 8, 8, 4, 0x7F)
    draw_oric_box(a, 136, 20, 8, 4, 0x7F)
    draw_oric_box(a, 136, 30, 8, 4, 0x7F)
    # Red & Magenta Xenon fighters
    draw_oric_box(a, 32, 0x13, 12, 1, 0x7E)
    draw_oric_box(a, 64, 0x14, 12, 5, 0x7E)
    draw_oric_box(a, 96, 0x13, 10, 2, 0x6D)
    # Player Cyan/Yellow Xenon Ship
    draw_oric_box(a, 160, 0x10, 8, 6, 0x7F)
    draw_oric_box(a, 168, 0x10, 8, 3, 0x5E)
    # Laser bolt (Yellow=3)
    a.lda_zp(0x11); a.beq("l_end")
    draw_oric_box(a, 0x11, 0x12, 12, 3, 0x4C)
    a.label("l_end")
    a.jmp("loop")

    emit_oric_helpers(a)
    return wrap_oric_tap("XENON1", 0x0500, a.resolve())


def build_defence():
    """DEFENCE.TAP: Oric Atmos Defence Force Hi-Res 8-color defender + AY-3-8912!"""
    a = Asm6502(0x0500)
    a.label("start")
    a.lda_imm(88); a.sta_zp(0x10) # ship y (20..144)
    a.lda_imm(0);  a.sta_zp(0x11) # beam x (0=off)
    a.lda_imm(88); a.sta_zp(0x12) # beam y
    a.lda_imm(34); a.sta_zp(0x13) # pod x
    a.lda_imm(12); a.sta_zp(0x14) # snd
    a.lda_imm(110); a.ldy_imm(12); a.jsr("ay_beep")
    a.cli()

    a.label("loop")
    a.jsr("wait_v")
    a.sta_abs(0x0318)

    a.lda_abs(0x0310); a.sta_zp(0x18)
    a.and_imm(0x01); a.beq("dn")
    a.lda_zp(0x10); a.cmp_imm(24); a.bcc("dn"); a.sec(); a.sbc_imm(4); a.sta_zp(0x10)
    a.label("dn")
    a.lda_zp(0x18); a.and_imm(0x02); a.beq("fr")
    a.lda_zp(0x10); a.cmp_imm(140); a.bcs("fr"); a.clc(); a.adc_imm(4); a.sta_zp(0x10)
    a.label("fr")
    a.lda_zp(0x18); a.and_imm(0x10); a.beq("stp")
    a.lda_zp(0x11); a.bne("stp")
    a.lda_imm(8); a.sta_zp(0x11); a.lda_zp(0x10); a.sta_zp(0x12)
    a.lda_imm(65); a.ldy_imm(13); a.jsr("ay_beep"); a.lda_imm(8); a.sta_zp(0x14)

    a.label("stp")
    a.lda_zp(0x11); a.beq("pod")
    a.inc_zp(0x11); a.inc_zp(0x11); a.lda_zp(0x11); a.cmp_imm(36); a.bcc("pod")
    a.lda_imm(0); a.sta_zp(0x11)

    a.label("pod")
    a.lda_zp(0x00); a.and_imm(1); a.bne("sd")
    a.dec_zp(0x13); a.lda_zp(0x13); a.cmp_imm(4); a.bcs("sd"); a.lda_imm(35); a.sta_zp(0x13)

    a.label("sd")
    a.lda_zp(0x14); a.beq("dr"); a.dec_zp(0x14); a.bne("dr")
    a.lda_imm(0); a.ldx_imm(8); a.jsr("ay_wr")

    a.label("dr")
    # Green & Yellow Atmos mountains along bottom
    draw_oric_box(a, 172, 6, 16, 2, 0x7F)
    draw_oric_box(a, 164, 16, 24, 3, 0x7F)
    draw_oric_box(a, 172, 28, 16, 2, 0x7F)
    # Defender ship (Cyan=6) & Enemy Lander (Red=1)
    draw_oric_box(a, 0x10, 4, 12, 6, 0x7F)
    draw_oric_box(a, 60, 0x13, 14, 1, 0x7E)
    draw_oric_box(a, 112, 0x13, 12, 5, 0x6D)
    a.lda_zp(0x11); a.beq("dl")
    draw_oric_box(a, 0x12, 0x11, 4, 3, 0x7F)
    a.label("dl")
    a.jmp("loop")

    emit_oric_helpers(a)
    return wrap_oric_tap("DEFENCE", 0x0500, a.resolve())


def build_oricduel():
    """ORICDUEL.TAP: 1P/2P [NET2P] Atmos Duel Hi-Res 8-color Pong + AY-3-8912!"""
    a = Asm6502(0x0500)
    a.label("start")
    a.lda_imm(80); a.sta_zp(0x10) # p1 y
    a.lda_imm(80); a.sta_zp(0x11) # p2 y
    a.lda_imm(18); a.sta_zp(0x12) # bx (3..35)
    a.lda_imm(88); a.sta_zp(0x13) # by (16..168)
    a.lda_imm(1);  a.sta_zp(0x14) # dx
    a.lda_imm(3);  a.sta_zp(0x15) # dy
    a.lda_imm(0);  a.sta_zp(0x16) # p2_human
    a.lda_imm(10); a.sta_zp(0x17) # snd
    a.lda_imm(75); a.ldy_imm(12); a.jsr("ay_beep")
    a.cli()

    a.label("loop")
    a.jsr("wait_v")
    a.sta_abs(0x0318)

    a.lda_abs(0x0310); a.sta_zp(0x18)
    a.and_imm(0x01); a.beq("p1d"); a.lda_zp(0x10); a.cmp_imm(20); a.bcc("p1d"); a.sec(); a.sbc_imm(4); a.sta_zp(0x10)
    a.label("p1d"); a.lda_zp(0x18); a.and_imm(0x02); a.beq("p2c"); a.lda_zp(0x10); a.cmp_imm(152); a.bcs("p2c"); a.clc(); a.adc_imm(4); a.sta_zp(0x10)

    a.label("p2c")
    a.lda_abs(0x0311); a.sta_zp(0x19); a.beq("p2ai")
    a.lda_imm(1); a.sta_zp(0x16)
    a.lda_zp(0x19); a.and_imm(0x01); a.beq("p2d"); a.lda_zp(0x11); a.cmp_imm(20); a.bcc("p2d"); a.sec(); a.sbc_imm(4); a.sta_zp(0x11)
    a.label("p2d"); a.lda_zp(0x19); a.and_imm(0x02); a.beq("bst"); a.lda_zp(0x11); a.cmp_imm(152); a.bcs("bst"); a.clc(); a.adc_imm(4); a.sta_zp(0x11)
    a.jmp("bst")
    a.label("p2ai")
    a.lda_zp(0x16); a.bne("bst")
    a.lda_zp(0x13); a.cmp_imm(152); a.bcc("aok"); a.lda_imm(152)
    a.label("aok"); a.sta_zp(0x11)

    a.label("bst")
    a.lda_zp(0x00); a.and_imm(1); a.bne("bys")
    a.lda_zp(0x12); a.clc(); a.adc_zp(0x14); a.sta_zp(0x12)
    a.cmp_imm(5); a.bcs("br"); a.lda_imm(1); a.sta_zp(0x14)
    a.lda_imm(60); a.ldy_imm(13); a.jsr("ay_beep"); a.lda_imm(6); a.sta_zp(0x17)
    a.label("br")
    a.lda_zp(0x12); a.cmp_imm(34); a.bcc("bys"); a.lda_imm(255); a.sta_zp(0x14)
    a.lda_imm(95); a.ldy_imm(13); a.jsr("ay_beep"); a.lda_imm(6); a.sta_zp(0x17)
    a.label("bys")
    a.lda_zp(0x13); a.clc(); a.adc_zp(0x15); a.sta_zp(0x13)
    a.cmp_imm(16); a.bcs("byb"); a.lda_imm(3); a.sta_zp(0x15)
    a.label("byb")
    a.lda_zp(0x13); a.cmp_imm(172); a.bcc("ds"); a.lda_imm(253); a.sta_zp(0x15)

    a.label("ds")
    a.lda_zp(0x17); a.beq("dd"); a.dec_zp(0x17); a.bne("dd")
    a.lda_imm(0); a.ldx_imm(8); a.jsr("ay_wr")

    a.label("dd")
    draw_oric_box(a, 0x10, 3, 28, 6, 0x7F)    # P1 Cyan
    draw_oric_box(a, 0x11, 36, 28, 2, 0x7F)   # P2 Green
    draw_oric_box(a, 0x13, 0x12, 8, 3, 0x7E)  # Yellow Ball
    draw_oric_box(a, 32, 20, 16, 4, 0x4C)     # Center net
    draw_oric_box(a, 88, 20, 16, 4, 0x4C)
    draw_oric_box(a, 144, 20, 16, 4, 0x4C)
    a.jmp("loop")

    emit_oric_helpers(a)
    return wrap_oric_tap("ORICDUEL", 0x0500, a.resolve())


def main():
    out_prefix = ROOT / "oric_io_vm_gen"
    subprocess.run(
        [sys.executable, str(VMCC), str(ROOT / "oric_io_vm.c"),
         "-o", str(out_prefix), "--prefix", "ORIC_IO_VM"],
        check=True,
    )
    code_b = (ROOT / "oric_io_vm_gen.code.bin").read_bytes()
    data_b = (ROOT / "oric_io_vm_gen.data.bin").read_bytes()
    hdr_in = (ROOT / "oric_io_vm_gen.h").read_text()
    bios_b = build_oric_boot_rom()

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
        "/* Auto-generated by tools/gen_oric_assets.py — DO NOT EDIT */\n"
        "#pragma once\n"
        "#include <stdint.h>\n"
        "#ifdef __AVR__\n#include <avr/pgmspace.h>\n#elif !defined(PROGMEM)\n#define PROGMEM\n#endif\n\n"
        + hdr_in
        + f"\n#define ORIC_IO_VM_DATA_INIT_OFF {init_off}u\n"
        + f"#define ORIC_IO_VM_DATA_INIT_LEN {len(init_slice)}u\n\n"
        + c_arr("oric_io_vm_code", code_b) + "\n\n"
        + c_arr("oric_io_vm_data_init", init_slice) + "\n\n"
        + c_arr("oric_boot_rom", bios_b) + "\n"
    )
    (ROOT / "oric_io_vm_gen.h").write_text(out_h)
    for tmp in (ROOT / "oric_io_vm_gen.code.bin", ROOT / "oric_io_vm_gen.data.bin"):
        if tmp.exists():
            tmp.unlink()

    tot = len(code_b) + len(data_b)
    print(f"Generated oric_io_vm_gen.h: code={len(code_b)} B, data={len(data_b)} B, rom={len(bios_b)} B, arena={tot} B / 30720 B")
    assert tot <= 30720, f"Arena overflow: {tot}"

    ddir = ROOT / "default"
    ddir.mkdir(exist_ok=True)
    for fn, builder in (
        ("XENON1.TAP", build_xenon1),
        ("DEFENCE.TAP", build_defence),
        ("ORICDUEL.TAP", build_oricduel),
    ):
        tap = builder()
        (ddir / fn).write_bytes(tap)
        print(f"Generated default/{fn}: {len(tap)} B")


if __name__ == "__main__":
    main()
