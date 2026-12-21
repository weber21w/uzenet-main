/* SFA2 interruptible foreground audio producers, GPL-3.0-or-later.
 * ISR owns tails/decoder state. Producer publishes each head only after SPI
 * writes complete. Private cursors are (24-bit address, 24-bit bytes left):
 * 4 MiB hardware addresses and scaled 16-bit lengths fit without truncation.
 * SFX lengths deliberately retain the original 16-bit pairs*2 arithmetic.
 */
#include <avr/io.h>
#include "audio_runtime.inc"
.macro VAR name,n
.global \name
.type \name,@object
\name: .space \n
.size \name,\n
.endm
.section .bss.sfa_audio,"aw",@nobits
VAR audio_music_ring,192
VAR audio_sfx_ring,192
/* Contiguous heads/tails allow the common three-stream refill loop. */
VAR audio_music_head,1
VAR audio_sfx_head,2
VAR audio_music_tail,1
VAR audio_sfx_tail,2
VAR audio_music_underruns,1
VAR audio_sfx_underruns,2
VAR audio_music_eof,1
VAR audio_sfx_eof,2
VAR audio_music_reset_at,1
VAR audio_music_reset_pending,1
VAR spiram_adpcm_music_active,1
VAR spiram_adpcm_music_volume,1
VAR spiram_adpcm_music_loop,1
VAR spiram_adpcm_music_adpcm_state,1
VAR spiram_adpcm_music_boundary_pending,1
VAR spiram_adpcm_sfx_active,2
VAR spiram_adpcm_sfx_volume,2
VAR spiram_adpcm_sfx_pending_volume,2
VAR spiram_adpcm_sfx_adpcm_state,2
VAR audio_sfx_packed1,1
VAR audio_boundaries,2
VAR audio_effects,2
VAR audio_sfx_lane,1
VAR audio_sfx_current,2
VAR music_first,1
VAR music_end,1
VAR music_loop,1
VAR producer_segment,1
VAR audio_producer_cursors,18
.section .data.sfa_audio,"aw",@progbits
.global spiram_adpcm_music_accumulator,spiram_adpcm_sfx_accumulator,audio_sfx_last,audio_sfx_request
spiram_adpcm_music_accumulator: .byte 128
spiram_adpcm_sfx_accumulator: .byte 128,128
audio_sfx_last: .byte 255
audio_sfx_request: .byte 255

/* Build a full 32-bit AudioRead address from a 16-bit index in r23:r22. */
.macro ADDRESS base
    clr r24
    clr r25
    subi r22,lo8(-(\base))
    sbci r23,hi8(-(\base))
    sbci r24,hh8(-(\base))
    sbci r25,hhi8(-(\base))
.endm

.section .text.AudioSelectTrack,"ax",@progbits
.global AudioSelectTrack
.type AudioSelectTrack,@function
AudioSelectTrack:
    cpi r24,255
    brne 1f
    sts music_first,r24
    ret
1:  ldi r18,3
    mul r24,r18
    movw r22,r0
    clr r1
    ADDRESS (ASM_AUDIO_DIRECTORY_SLOT+ASM_AUDIO_SEGMENT_COUNT*6)
    ldi r20,lo8(music_first)
    ldi r21,hi8(music_first)
    ldi r18,3
    clr r19
    jmp AudioRead
.size AudioSelectTrack,.-AudioSelectTrack

/* Read segment address4/quads2 straight into the private cursor, then
 * repack it as address3/length3. No extra stack or shared temporary record. */
.section .text.AudioMusicSegment,"ax",@progbits
.type AudioMusicSegment,@function
AudioMusicSegment:
    lds r24,producer_segment
    ldi r18,6
    mul r24,r18
    movw r22,r0
    clr r1
    ADDRESS ASM_AUDIO_DIRECTORY_SLOT
    ldi r20,lo8(audio_producer_cursors)
    ldi r21,hi8(audio_producer_cursors)
    ldi r18,6
    clr r19
    call AudioRead
    ldi r30,lo8(audio_producer_cursors)
    ldi r31,hi8(audio_producer_cursors)
    ldd r18,Z+4
    ldd r19,Z+5
    clr r20
    lsl r18
    rol r19
    rol r20
    lsl r18
    rol r19
    rol r20
    std Z+3,r18
    std Z+4,r19
    std Z+5,r20
    ret
.size AudioMusicSegment,.-AudioMusicSegment

.section .text.AudioCancel,"ax",@progbits
.global AudioCancel
.type AudioCancel,@function
AudioCancel:
    ldi r30,lo8(spiram_adpcm_sfx_active)
    ldi r31,hi8(spiram_adpcm_sfx_active)
    add r30,r24
    adc r31,r1
    st Z,r1
    ldi r30,lo8(spiram_adpcm_sfx_volume)
    ldi r31,hi8(spiram_adpcm_sfx_volume)
    add r30,r24
    adc r31,r1
    st Z,r1
    ldi r30,lo8(audio_sfx_tail)
    ldi r31,hi8(audio_sfx_tail)
    add r30,r24
    adc r31,r1
    ld r18,Z
    subi r30,lo8(audio_sfx_tail-audio_sfx_head)
    sbci r31,hi8(audio_sfx_tail-audio_sfx_head)
    st Z,r18
    ldi r30,lo8(audio_producer_cursors+9)
    ldi r31,hi8(audio_producer_cursors+9)
    tst r24
    breq 1f
    adiw r30,6
1:
    st Z+,r1
    st Z+,r1
    st Z,r1
    ret
.size AudioCancel,.-AudioCancel

.section .text.AudioStreamsStop,"ax",@progbits
.global AudioStreamsStop
.type AudioStreamsStop,@function
AudioStreamsStop:
    sts spiram_adpcm_music_active,r1
    sts spiram_adpcm_music_volume,r1
    sts audio_producer_cursors+3,r1
    sts audio_producer_cursors+4,r1
    sts audio_producer_cursors+5,r1
    clr r24
    call AudioCancel
    ldi r24,1
    call AudioCancel
    ldi r24,128
    sts _SFR_MEM_ADDR(OCR2A),r24
    ldi r24,255
    sts audio_sfx_request,r24
    sts spiram_adpcm_music_boundary_pending,r1
    ret
.size AudioStreamsStop,.-AudioStreamsStop

.section .text.MbAdpcmVsyncService,"ax",@progbits
.global MbAdpcmVsyncService
.type MbAdpcmVsyncService,@function
MbAdpcmVsyncService:
    lds r24,spiram_adpcm_music_boundary_pending
    tst r24
    breq 1f
    sts spiram_adpcm_music_boundary_pending,r1
    lds r24,audio_boundaries
    lds r25,audio_boundaries+1
    adiw r24,1
    sts audio_boundaries,r24
    sts audio_boundaries+1,r25
1:  ret
.size MbAdpcmVsyncService,.-MbAdpcmVsyncService

.section .text.AudioRefill,"ax",@progbits
.global AudioRefill
.type AudioRefill,@function
/* r12 slot, r13 size, r14 head, r15 free, r17 burst,
 * Y private cursor. AudioRead preserves these normal AVR callee saves. */
AudioRefill:
    push r12
    push r13
    push r14
    push r15
    push r17
    push r28
    push r29
    clr r12
    ldi r28,lo8(audio_producer_cursors)
    ldi r29,hi8(audio_producer_cursors)
.Lstream:
    ldi r18,96
    tst r12
    brne 1f
    ldi r18,192
1:  mov r13,r18
    ldi r30,lo8(audio_music_head)
    ldi r31,hi8(audio_music_head)
    add r30,r12
    adc r31,r1
    ld r14,Z
    subi r30,lo8(audio_music_head-audio_music_tail)
    sbci r31,hi8(audio_music_head-audio_music_tail)
    ld r15,Z
    cp r14,r15
    brlo 1f
    add r15,r13
1:  sub r15,r14
    dec r15
.Lburst:
    tst r15
    brne 1f
    rjmp .Ladvance
1:
    ldd r18,Y+3
    ldd r19,Y+4
    ldd r20,Y+5
    mov r21,r18
    or r21,r19
    or r21,r20
    brne 1f
    rjmp .Ladvance
1:
    mov r17,r13
    sub r17,r14
    cp r17,r15
    brlo 1f
    mov r17,r15
1:  or r19,r20
    brne 2f
    cp r17,r18
    brlo 2f
    mov r17,r18
2:  ld r22,Y
    ldd r23,Y+1
    ldd r24,Y+2
    clr r25
    /* Reconstruct the ring base instead of saving another register pair
     * throughout the AudioRead -> video -> mixer nesting chain. */
    ldi r20,lo8(audio_music_ring)
    ldi r21,hi8(audio_music_ring)
    tst r12
    breq 3f
    subi r20,lo8(-192)
    sbci r21,hi8(-192)
    mov r18,r12
    dec r18
    breq 3f
    subi r20,lo8(-96)
    sbci r21,hi8(-96)
3:
    add r20,r14
    adc r21,r1
    mov r18,r17
    clr r19
    call AudioRead
    add r14,r17
    cp r14,r13
    brne 1f
    clr r14
1:  ldi r30,lo8(audio_music_head)
    ldi r31,hi8(audio_music_head)
    add r30,r12
    adc r31,r1
    st Z,r14
    ld r18,Y
    ldd r19,Y+1
    ldd r20,Y+2
    add r18,r17
    adc r19,r1
    adc r20,r1
    st Y,r18
    std Y+1,r19
    std Y+2,r20
    ldd r18,Y+3
    ldd r19,Y+4
    ldd r20,Y+5
    sub r18,r17
    sbci r19,0
    sbci r20,0
    std Y+3,r18
    std Y+4,r19
    std Y+5,r20
    sub r15,r17
    or r18,r19
    or r18,r20
    brne .Lmore
    tst r12
    brne .Lsfx_eof
    lds r24,producer_segment
    inc r24
    breq .Lsegment_loop
    lds r18,music_end
    cp r24,r18
    brlo 1f
.Lsegment_loop:
    lds r24,music_loop
1:  sts producer_segment,r24
    cpi r24,255
    breq .Lmusic_eof
    sts audio_music_reset_at,r14
    ldi r18,1
    sts audio_music_reset_pending,r18
    rcall AudioMusicSegment
.Lmore:
    rjmp .Lburst
.Lmusic_eof:
    ldi r18,1
    sts audio_music_eof,r18
    rjmp .Lburst
.Lsfx_eof:
    ldi r30,lo8(audio_sfx_eof-1)
    ldi r31,hi8(audio_sfx_eof-1)
    add r30,r12
    adc r31,r1
    ldi r18,1
    st Z,r18
    rjmp .Lburst
.Ladvance:
    adiw r28,6
    inc r12
    ldi r18,3
    cp r12,r18
    breq 1f
    rjmp .Lstream
1:  pop r29
    pop r28
    pop r17
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size AudioRefill,.-AudioRefill

.section .text.AudioStart,"ax",@progbits
.global AudioStart
.type AudioStart,@function
AudioStart:
    lds r24,music_first
    cpi r24,255
    breq .Lstart_done
    /* Deactivate before resetting the consumer-owned tail/decoder. */
    sts spiram_adpcm_music_active,r1
    sts producer_segment,r24
    sts audio_music_head,r1
    sts audio_music_tail,r1
    sts spiram_adpcm_music_adpcm_state,r1
    ldi r24,128
    sts spiram_adpcm_music_accumulator,r24
    out _SFR_IO_ADDR(GPIOR0),r1
    out _SFR_IO_ADDR(GPIOR1),r1
    out _SFR_IO_ADDR(GPIOR2),r1
    sts audio_sfx_packed1,r1
    sts audio_music_eof,r1
    rcall AudioMusicSegment
    call AudioRefill
    sts audio_music_reset_at,r1
    ldi r24,1
    sts audio_music_reset_pending,r24
    sts spiram_adpcm_music_boundary_pending,r1
    lds r18,music_loop
    cpi r18,255
    brne 1f
    clr r24
1:  sts spiram_adpcm_music_loop,r24
    ldi r24,192
    sts spiram_adpcm_music_volume,r24
    ldi r24,1
    sts spiram_adpcm_music_active,r24
.Lstart_done:
    ret
.size AudioStart,.-AudioStart

.section .text.AudioEffects,"ax",@progbits
.global AudioEffect
.type AudioEffect,@function
AudioEffect:
    mov r22,r24
    clr r24
    /* Fall through into the common lane-specific implementation. */
.size AudioEffect,.-AudioEffect

.global AudioEffectOn
.type AudioEffectOn,@function
AudioEffectOn:
    cpi r22,ASM_AUDIO_SFX_COUNT
    brlo 1f
    clr r24
    ret
1:
    ldi r30,lo8(spiram_adpcm_sfx_active)
    ldi r31,hi8(spiram_adpcm_sfx_active)
    add r30,r24
    adc r31,r1
    ld r18,Z
    tst r18
    breq 1f
    clr r24
    ret
1:  push r16
    push r17
    push r28
    push r29
    mov r16,r24
    mov r17,r22
    ldi r28,lo8(audio_producer_cursors+6)
    ldi r29,hi8(audio_producer_cursors+6)
    tst r24
    breq 1f
    adiw r28,6
1:
    ldi r18,8
    mul r22,r18
    movw r22,r0
    clr r1
    ADDRESS ASM_AUDIO_DESCRIPTOR_OFFSET
    movw r20,r28
    /* Decoder seeds in the final two descriptor bytes are unused by the
     * established ring decoder; only address and length are required. */
    ldi r18,6
    clr r19
    call AudioRead
    ldd r18,Y+4
    ldd r19,Y+5
    lsl r18
    rol r19
    std Y+3,r18
    std Y+4,r19
    std Y+5,r1
    ldi r30,lo8(audio_sfx_eof)
    ldi r31,hi8(audio_sfx_eof)
    add r30,r16
    adc r31,r1
    st Z,r1
    /* The cursor is no longer needed. Restore Y before the deep refill
     * call so its two saved bytes do not remain on the interrupt stack. */
    pop r29
    pop r28
    call AudioRefill
    ldi r30,lo8(spiram_adpcm_sfx_pending_volume)
    ldi r31,hi8(spiram_adpcm_sfx_pending_volume)
    add r30,r16
    adc r31,r1
    ldi r18,192
    st Z,r18
    ldi r30,lo8(spiram_adpcm_sfx_active)
    ldi r31,hi8(spiram_adpcm_sfx_active)
    add r30,r16
    adc r31,r1
    ldi r18,2
    st Z,r18
    ldi r30,lo8(audio_sfx_current)
    ldi r31,hi8(audio_sfx_current)
    add r30,r16
    adc r31,r1
    st Z,r17
    sts audio_sfx_last,r17
    sts audio_sfx_lane,r16
    lds r24,audio_effects
    lds r25,audio_effects+1
    adiw r24,1
    sts audio_effects,r24
    sts audio_effects+1,r25
    pop r17
    pop r16
    ldi r24,1
    ret
.size AudioEffectOn,.-AudioEffectOn
