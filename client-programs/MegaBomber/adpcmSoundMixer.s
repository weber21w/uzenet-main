/* Vexed custom VSYNC sound output.
 *
 * The kernel owns the scanline-rate PWM output and a two-bank circular buffer.
 * The foreground VexAudioService() routine fills the inactive bank after
 * each WaitVsync(), following Tower of Rubble's stable frame-bank design.
 */
#include <avr/io.h>
#include <defines.h>

.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global update_sound
.global process_music
.global MixSound
.global mix_pos
.global mix_buf
.global mix_bank
.global mix_block
.global sound_enabled
.global mixer
.global tr4_params
.global tr4_barrel_lo
.global tr4_barrel_hi

.section .bss
.balign 2
mix_buf:       .space MIX_BUF_SIZE
mix_bank:      .space 1
mix_block:     .space 1

/* Match the kernel's VSYNC/noise MixerStruct layout exactly.  Although the
 * stock mixer is disabled, Initialize() still clears channel volumes and
 * seeds the channel-4 LFSR through these public labels. */
mixer:
tr1_vol:       .space 1
tr1_step_lo:   .space 1
tr1_step_hi:   .space 1
tr1_pos_frac:  .space 1
tr1_pos_lo:    .space 1
tr1_pos_hi:    .space 1
tr2_vol:       .space 1
tr2_step_lo:   .space 1
tr2_step_hi:   .space 1
tr2_pos_frac:  .space 1
tr2_pos_lo:    .space 1
tr2_pos_hi:    .space 1
tr3_vol:       .space 1
tr3_step_lo:   .space 1
tr3_step_hi:   .space 1
tr3_pos_frac:  .space 1
tr3_pos_lo:    .space 1
tr3_pos_hi:    .space 1
tr4_vol:       .space 1
tr4_params:    .space 1
tr4_barrel_lo: .space 1
tr4_barrel_hi: .space 1
tr4_divider:   .space 1
tr4_reserved:  .space 1

/* Keep the scanline reader valid before main() reaches VexAudioInit(). */
.section .data
.balign 2
mix_pos:       .word mix_buf
sound_enabled: .byte 1

.section .text

MixSound:
process_music:
    /* The bank that was just filled becomes active for the next frame. */
    lds r0,mix_bank
    tst r0
    brne 1f
    ldi XL,lo8(mix_buf)
    ldi XH,hi8(mix_buf)
    rjmp 2f
1:
    ldi XL,lo8(mix_buf+MIX_BANK_SIZE)
    ldi XH,hi8(mix_buf+MIX_BANK_SIZE)
2:
    ldi r18,1
    eor r0,r18
    sts mix_bank,r0
    ldi r18,2
    sts mix_block,r18
    ret

/* VSYNC runs at double horizontal rate for 18 half-lines.  Audio remains at
 * one sample per normal scanline, so only every second half-line advances the
 * PCM ring: 18 half-lines contribute 9 samples.  Both paths are exactly 62
 * cycles excluding CALL, matching the original inline-mixer timing slot.
 *
 * mix_block is reset to 2 by MixSound() at the start of each VSYNC interval.
 * First half-line: 2->1, hold the previous PWM sample.
 * Second half-line: 1->0, advance one ring-buffer sample and reset to 2.
 *
 * Hold path:    LDS 2 + DEC 1 + BREQ 1 + STS 2 + LDI 1 + loop(17)=50 + NOP 1 + RET 4 = 62
 * Advance path: LDS 2 + DEC 1 + BREQ 2 + LDI 1 + STS 2 + LDI 1 + loop(10)=29
 *               + buffered-output body 24 = 62
 */
update_sound_buffer:
update_sound_buffer_fast:
    /* These names are not used by MegaBomber's raster core; keep the same
     * full-rate buffered reader for compatibility with kernel references. */
    lds ZL,mix_pos
    lds ZH,mix_pos+1
    ld r16,Z+
    nop
    sts _SFR_MEM_ADDR(OCR2A),r16

    ldi r16,hi8(MIX_BUF_SIZE+mix_buf)
    cpi ZL,lo8(MIX_BUF_SIZE+mix_buf)
    cpc ZH,r16
    ldi r16,lo8(mix_buf)
    ldi r17,hi8(mix_buf)
    brlo .+2
    movw ZL,r16
    sts mix_pos,ZL
    sts mix_pos+1,ZH
    ret

update_sound_buffer_2:
    lds ZL,mix_block
    dec ZL
    breq .Lvsync_advance

    /* Hold current OCR2A value for this first half-line. */
    sts mix_block,ZL
    ldi ZL,17
.Lvsync_hold_delay:
    dec ZL
    brne .Lvsync_hold_delay
    nop
    ret

.Lvsync_advance:
    ldi ZL,2
    sts mix_block,ZL
    ldi ZL,10
.Lvsync_advance_delay:
    dec ZL
    brne .Lvsync_advance_delay

    lds ZL,mix_pos
    lds ZH,mix_pos+1
    ld r16,Z+
    nop
    sts _SFR_MEM_ADDR(OCR2A),r16

    ldi r16,hi8(MIX_BUF_SIZE+mix_buf)
    cpi ZL,lo8(MIX_BUF_SIZE+mix_buf)
    cpc ZH,r16
    ldi r16,lo8(mix_buf)
    ldi r17,hi8(mix_buf)
    brlo .+2
    movw ZL,r16
    sts mix_pos,ZL
    sts mix_pos+1,ZH
    ret

/* Regular HBLANK path, retaining the kernel's expected sync timing. */
update_sound:
    push r16
    push r17
    push r18
    push ZL

    lds ZL,mix_pos
    lds ZH,mix_pos+1
    ld r16,Z+
    sts _SFR_MEM_ADDR(OCR2A),r16

    ldi r16,hi8(MIX_BUF_SIZE+mix_buf)
    cpi ZL,lo8(MIX_BUF_SIZE+mix_buf)
    cpc ZH,r16
    ldi r16,lo8(mix_buf)
    ldi r17,hi8(mix_buf)
    brlo .+2
    movw ZL,r16
    sts mix_pos,ZL
    sts mix_pos+1,ZH

#if UART_RX_BUFFER == 1
    ldi ZL,lo8(uart_rx_buf)
    ldi ZH,hi8(uart_rx_buf)
    lds r16,uart_rx_buf_end
    clr r17
    add ZL,r16
    adc ZH,r17
    lds r17,_SFR_MEM_ADDR(UCSR0A)
    lds r18,_SFR_MEM_ADDR(UDR0)
    st Z,r18
    sbrc r17,RXC0
    inc r16
    andi r16,(UART_RX_BUFFER_SIZE-1)
    sts uart_rx_buf_end,r16
    rjmp .
    rjmp .
    rjmp .
#else
    ldi ZL,8
    dec ZL
    brne .-4
#endif

    pop ZL
    pop r18
    pop r17
    pop r16

    sbrc ZL,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbrs ZL,0
    rjmp .+2
    ret

    ldi ZH,20
    dec ZH
    brne .-4
    rjmp .

    sbrc ZL,1
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbrs ZL,1
    rjmp .
    ret
