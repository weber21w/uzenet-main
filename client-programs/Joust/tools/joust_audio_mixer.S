/* Joust dual fast16 ADPCM scanline mixer. Private kernel, no music engine.
 * GPIOR0/1: packed voices; GPIOR2: alternating descriptor offset (0 or 8).
 * Voice: 24-bit position, 16-bit bytes left, mode, predictor, accumulator.
 * Modes: 0 stopped/acknowledged, 1 playing, 2 armed, 4 stop requested.
 * Foreground writes cursor/count only while acknowledged, publishes mode last.
 */
#include <avr/io.h>
#include <defines.h>
.extern joust_audio_voices
.extern joust_audio_enabled
.global sound_enabled, InitSound, process_music, update_sound
.global update_sound_buffer, update_sound_buffer_2, update_sound_buffer_fast
.section .bss
#if WITH_UZENET
sound_enabled: .space 1
#else
.extern sound_enabled
#endif
/* NO_CHANNELS excludes the stock MixerStruct and all of its users. */
.text
InitSound:
    ret
process_music:
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
    ret
.macro JPAD n
    /* Z is caller-clobbered and no pad spans a live LUT address. */
    .if (\n)>2
    ldi ZL,(\n)/3
9:  dec ZL
    brne 9b
    .endif
    .rept (\n)%3
    nop
    .endr
.endm
#include "joust_audio_uart.inc"
.macro JHEAD offset,io
    in r16,\io
    mov r17,r16
    andi r17,7
    swap r16
    out \io,r16
    lds ZH,joust_audio_voices+\offset+6
    lsr ZH
    or r17,ZH
    mov ZL,r17
    mov r17,r16         /* bit 7 = sign, after the swap; T belongs to serration */
    ldi ZH,hi8(joust_audio_delta)
.endm
.macro JTAIL offset,result
    lpm r16,Z
    sbrc r17,7
    neg r16
    subi ZL,128
    lpm r0,Z
    sts joust_audio_voices+\offset+6,r0
    lds \result,joust_audio_voices+\offset+7
    add \result,r16
    sts joust_audio_voices+\offset+7,\result
.endm
.macro JRESET offset,result
    sts joust_audio_voices+\offset+6,r1
    ldi r17,128
    sts joust_audio_voices+\offset+7,r17
    mov \result,r17
.endm
/* 30 cycles for either phase carry, LFSR feedback, waveform or output sign.
 * Backend 2 borrows the two descriptors; it never touches SPI or game RAM. */
.macro JSYNTH offset,result
    lds r16,joust_audio_voices+\offset
    lds r17,joust_audio_voices+\offset+1
    add r16,r17
    sts joust_audio_voices+\offset,r16
    lds r0,joust_audio_voices+\offset+2
    brcc .Lhold_noise\@
    lsr r0
    brcc .Lno_feedback\@
    ldi r17,0xb8
    eor r0,r17
    rjmp .Lfeedback_done\@
.Lno_feedback\@:
    JPAD 3
.Lfeedback_done\@:
    sts joust_audio_voices+\offset+2,r0
    rjmp .Lnoise_done\@
.Lhold_noise\@:
    JPAD 9
.Lnoise_done\@:
    lds r17,joust_audio_voices+\offset+7
    sbrc r17,0
    mov r16,r0
    lds r17,joust_audio_voices+\offset+6
    sbrc r16,7
    neg r17
    subi r17,128
    mov \result,r17
.endm
update_sound:
    push r16
    push r17
    push r28
    push r29
    mov YL,ZL
    JOUST_AUDIO_UART
    mov ZH,YL
    ldi YL,lo8(joust_audio_voices)
    ldi YH,hi8(joust_audio_voices)
    /* Sign-symmetric decoding uses six cycles reclaimed from this wait. */
    lds r0,joust_audio_enabled
    in r16,_SFR_IO_ADDR(GPIOR2)
    ldi r17,8
    eor r16,r17
    clr r1
    JPAD 12
    bst ZH,2            /* serration: COMPB raises SYNC, so skip the SBI below */
    sbrc ZH,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    /* All three modes consume a sample: 262 per field, no vertical-sync hole.
     * An equalizing call has raised SYNC already; its later SBI is a no-op. */
    JPAD 4
    sbrs r0,0
    rjmp .Ldisabled
    out _SFR_IO_ADDR(GPIOR2),r16
    add YL,r16
    adc YH,r1
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r17,3
    out _SFR_IO_ADDR(SPDR),r17
    lds r16,joust_audio_voices+5
    sbrc r16,0
    rjmp .Ldecode0
    JRESET 0,r17
    JPAD 21
    rjmp .Ldecoded0
.Ldecode0:
    JHEAD 0,_SFR_IO_ADDR(GPIOR0)
    JTAIL 0,r17
.Ldecoded0:
    ldd r16,Y+2
    out _SFR_IO_ADDR(SPDR),r16
    lds r16,joust_audio_voices+8+5
    sbrs r16,0
    rjmp .Lsilent1
    JHEAD 8,_SFR_IO_ADDR(GPIOR1)
    brts .+2
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    JTAIL 8,r0
    rjmp .Ldecoded1
.Lsilent1:
    JRESET 8,r0
    JPAD 5
    brts .+2
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    JPAD 16
    rjmp .Ldecoded1
.Ldecoded1:
    ldd r16,Y+1
    out _SFR_IO_ADDR(SPDR),r16
    ldd r16,Y+3
    ldd r17,Y+4
    ldd ZH,Y+5
    JPAD 10
    ldd ZL,Y+0
    out _SFR_IO_ADDR(SPDR),ZL
    /* Only the selected playing/armed voice may mutate its cursor. */
    cpi ZH,2
    brlo .Lordinary
    breq .Larmed
    rjmp .Lstop
.Larmed:
    ldi ZH,1
    std Y+5,ZH
    JPAD 2
    rjmp .Ladvance
.Lordinary:
    tst ZH
    breq .Lstopped
    JPAD 6
.Ladvance:
    subi r16,1
    sbci r17,0
    brcs .Lterminal
    std Y+3,r16
    std Y+4,r17
    out _SFR_IO_ADDR(SPDR),r1
    ldd r16,Y+0
    subi r16,255
    std Y+0,r16
    ldd r16,Y+1
    sbci r16,255
    std Y+1,r16
    ldd r16,Y+2
    sbci r16,255
    std Y+2,r16
    rjmp .Lfetch
.Lterminal:
    JPAD 3
    out _SFR_IO_ADDR(SPDR),r1
    clr ZH
    std Y+5,ZH
    JPAD 12
    rjmp .Lfetch
.Lstop:
    JPAD 13
    out _SFR_IO_ADDR(SPDR),r1
    clr ZH
    std Y+5,ZH
    JPAD 12
    rjmp .Lfetch
.Lstopped:
    JPAD 12
    out _SFR_IO_ADDR(SPDR),r1
    JPAD 17
.Lfetch:
    JPAD 7
    in r16,_SFR_IO_ADDR(SPDR)
    sbi _SFR_IO_ADDR(PORTA),4
    neg ZH
    and r16,ZH
    in r17,_SFR_IO_ADDR(GPIOR2)
    sbrs r17,3
    out _SFR_IO_ADDR(GPIOR0),r16
    sbrc r17,3
    out _SFR_IO_ADDR(GPIOR1),r16
    lds r17,joust_audio_voices+7
    add r17,r0
    ror r17
    sts _SFR_MEM_ADDR(OCR2A),r17
    rjmp .Lrestore
.Ldisabled:
    sbrc r0,1
    rjmp .Lsynth
    JPAD 56
    brts .+2
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    JPAD 99
    rjmp .Lrestore
.Lsynth:
    JPAD 55
    brts .+2
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    JSYNTH 0,YL
    JSYNTH 8,r17
    add YL,r17
    ror YL
    sts _SFR_MEM_ADDR(OCR2A),YL
    JPAD 37
.Lrestore:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.section .joust_audio_lut,"a",@progbits
.balign 256
.global joust_audio_delta
joust_audio_delta:
#include "joust_audio_lut.inc"
