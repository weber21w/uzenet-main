#!/usr/bin/env python3
"""Generate local experimental forks; never modify the shared Uzebox kernel."""
from pathlib import Path
import sys

kernel, out = map(Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)


def replace_once(text, old, new):
    assert text.count(old) == 1, f"upstream source changed: {old[:70]}"
    return text.replace(old, new, 1)


font = (kernel / "videoMode80/m80_cp437.s").read_text()
# All eight glyph-zero heads occupy exactly four one-word instructions.
# test_video_timing.py also checks the linked code for inbound shared-tail jumps.
for row in range(8):
    marker = f"m80_tilerow_{row}:"
    start = font.index(marker) + len(marker)
    lines = font[start:].splitlines(keepends=True)
    used, end = 0, start
    for line in lines:
        end += len(line)
        if line.strip() and not line.lstrip().startswith(";"):
            assert line.strip().split()[0] in {"out", "movw", "ld", "rjmp"}
            used += 1
            if used == 4:
                break
    font = font[:start] + "\n\tjmp ru_uart_gap\n\tnop\n\tnop\n" + font[end:]
(out / "font.s").write_text(font)

mode = (kernel / "videoMode80/videoMode80core.s").read_text()
mode = replace_once(mode, '#define M80_TILESET_SOURCE "m80_cp437.s"', '#define M80_TILESET_SOURCE "font.s"')
# Break the frame-entry alignment wait into four evenly spaced polls.
# Each CALL costs 44 cycles; total is still exactly 1184 cycles.
mode = replace_once(mode, "\tWAIT  r18,     1184", "\n".join(["\tWAIT r18,252\n\tcall ru_uart_poll"] * 4))
(out / "mode.s").write_text(mode)

core = (kernel / "uzeboxVideoEngineCore.s").read_text()
core = replace_once(core, "#include VMODE_ASM_SOURCE", '#include "mode.s"\n#include "UartService.s"')
# Compare-kind dispatch adds six cycles on the equalization branch. Move its compare
# six clocks earlier to preserve the original sync rising edge, including jitter
# compensation. In normal hsync mode the compare only services the UART.
core = replace_once(core, "TIMER1_COMPB_vect:\n", """TIMER1_COMPB_vect:
    push ZH
    lds ZH,ru_compare_kind
    sbrc ZH,0
    rjmp ru_uart_compare_b
""")
core = replace_once(core, "\tpop   ZL\n\treti", "\tpop   ZL\n\tpop ZH\n\treti")
core = replace_once(core, "\t;clear interrupt flag\n", """    clr ZL
    sts ru_compare_kind,ZL
    ldi ZL,hi8(791)
    sts _SFR_MEM_ADDR(OCR1BH),ZL
    ldi ZL,lo8(791)
    sts _SFR_MEM_ADDR(OCR1BL),ZL
\t;clear interrupt flag
""")
# Alternate half-lines previously skipped UART/audio. Poll once after their
# precisely timed rising edge. Core already saves r0,r1,Z; preserve r18 here.
extra = "\n\tpush r18\n\tcall ru_uart_poll\n\tpop r18\n"
core = replace_once(core, "\tsbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN\t;TCNT1=0xAC\n\t\t", "\tsbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN\t;TCNT1=0xAC" + extra)
marker = "sync_post_eq_no_sound_update:"
a = core.index("\tsbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN", core.index(marker))
b = core.index("\n", a)
core = core[:b] + extra + core[b:]
core = replace_once(core, "\tbrtc sync_eq_skip", "\tbrtc ru_eq_no_sound")
core = replace_once(core, "sync_eq_skip:", "\trjmp sync_eq_skip\nru_eq_no_sound:" + extra + "sync_eq_skip:")
# While in user time schedule a second, separated poll at cycle 1010. The last line
# keeps the final mid-line poll even while software enters the vertical phase.
# ru_compare_kind describes the armed compare, not the already-updated phase.
core = replace_once(core, "no_render:\n", """no_render:
    ldi ZL,(1<<OCIE1A)
    sts _SFR_MEM_ADDR(TIMSK1),ZL
    ldi ZL,1
    sts ru_compare_kind,ZL
    ldi ZL,hi8(1010)
    sts _SFR_MEM_ADDR(OCR1BH),ZL
    ldi ZL,lo8(1010)
    sts _SFR_MEM_ADDR(OCR1BL),ZL
    ldi ZL,(1<<OCF1B)
    sts _SFR_MEM_ADDR(TIFR1),ZL
    ldi ZL,(1<<OCIE1A)|(1<<OCIE1B)
    sts _SFR_MEM_ADDR(TIMSK1),ZL
ru_no_compare:
""")
(out / "core.s").write_text(core)

mixer = (out.parent / "radioMixer/soundMixerSpyRadio.s").read_text()
a = mixer.index("\tlds ZL,mix_pos", mixer.index("update_sound:\n"))
b = mixer.index("\n\tpop ZL", a)
# Old sample generation (23) + UART (28) = silence wait (7) + poll call (44).
# The sync edges and AUDIO_OUT_* budgets remain unchanged.
mixer = mixer[:a] + "\tWAIT r18,7\n\tcall ru_uart_poll\n" + mixer[b:]
a = mixer.index("process_music:\n")
b = mixer.index("update_sound_buffer_fast:", a)
mixer = mixer[:a] + "process_music:\n\tret\n\n" + mixer[b:]
# Establish safe marker positions BEFORE Initialize() enables interrupts.
mixer = replace_once(mixer, ".section .text\n", """
    ldi XL,lo8(vram)
    ldi XH,hi8(vram)
    ldi r24,lo8(VRAM_SIZE)
    ldi r25,hi8(VRAM_SIZE)
    ldi r18,32
ru_init_vram:
    st X+,r18
    sbiw r24,1
    brne ru_init_vram
    ldi XL,lo8(vram+20)
    ldi XH,hi8(vram+20)
    ldi r24,SCREEN_TILES_V
    clr r18
ru_init_gaps:
    st X,r18
    adiw XL,20
    st X,r18
    adiw XL,20
    st X,r18
    adiw XL,40
    dec r24
    brne ru_init_gaps
.section .text
""")
(out / "mixer.s").write_text(mixer)
