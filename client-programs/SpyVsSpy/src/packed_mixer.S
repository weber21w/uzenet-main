/* SPDX-License-Identifier: GPL-3.0-or-later
 * SMB3/Zelda four-voice output on the packed raster's non-visible lines.
 * Source driver controls and physical NES waveform fidelity remain work.
 * No SPI, SD or program-flash writes. The kernel saves r0/Z and SREG.
 * update_sound preserves r1-r29, X/Y and uses a saved r18 for video phase.
 * ZL bit 0: pre/post-EQ; bit 1: normal HSYNC; bit 2: serration (no SBI).
 * Normal return: 141 clocks, SBI at 135. EQ return: 192, SBI at 62.
 * Serration return: 140 clocks, no SBI (kernel compare B owns the edge).
 */
#include <avr/io.h>
#include <defines.h>
#include "apu_inline.h"
.section .bss
.global sound_enabled,mixer
sound_enabled: .skip 1
mixer: .skip 1
.section .text.spy_packed_sound_init,"ax",@progbits
.global InitSound
InitSound:
    ldi r24,1
    sts sound_enabled,r24
    ldi r24,lo8(spy_packed_audio)
    ldi r25,hi8(spy_packed_audio)
    jmp spy_inline_reset
.section .text.spy_packed_sound_stubs,"ax",@progbits
.global process_music,update_sound_buffer,update_sound_buffer_2,update_sound_buffer_fast
process_music:
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
    ret
#include "data/sparse/packed-mixer.inc"
