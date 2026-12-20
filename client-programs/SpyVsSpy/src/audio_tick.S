/* Original $CD06/$CD4B and $CE5A..$D12A NMI audio sequencer, native AVR.
 * r25:r24=loaded ZP, r20=source A for pitch entries; raw source X r22 for
 * register emitters. r24=status; preserve r2-r17/Y/r1=0. Required device
 * hooks are those declared by direct_audio.S; no production APU/mixer here.
 */
#include "source_abi.h"
.macro GUARD
    tst r24
    breq .Lgood\@
    ret
.Lgood\@:
.endm
.macro CPUBLIC name,target,channel
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    ldi r16,\channel
    call \target
    SLEAVE
.endm
.macro XPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    call \target
    SLEAVE
.endm
.macro JEQ target
    brne .Lnot_equal\@
    rjmp \target
.Lnot_equal\@:
.endm
.macro IWRITE address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    call spy_action_io_write
    mov r24,r25
    GUARD
.endm
.macro GET address
    DREAD \address
.endm
.macro PUT address
    DWRITE \address
.endm
.macro PAGE_READ base
    ldi r22,lo8(\base)
    ldi r23,hi8(\base)
    add r22,r16
    adc r23,r1
    call spy_data_read
.endm
.macro PAGE_WRITE base
    ldi r22,lo8(\base)
    ldi r23,hi8(\base)
    add r22,r16
    adc r23,r1
    call spy_data_write
.endm
/* Fixed native channel selectors, not source opcode dispatch. */
SPUBLIC spy_audio_tick_cd06,.Ltick
SPUBLIC spy_audio_counters_cd4b,.Lcounters
CPUBLIC spy_audio_list_ce5a,.Llist,0
CPUBLIC spy_audio_list_ce9d,.Llist,1
CPUBLIC spy_audio_list_cec1,.Llist,2
CPUBLIC spy_audio_list_cee5,.Llist,3
CPUBLIC spy_audio_list_ce7e,.Llist,4
CPUBLIC spy_audio_note_cf0b,.Lnote,0
CPUBLIC spy_audio_note_cf71,.Lnote,1
CPUBLIC spy_audio_note_cfa7,.Lnote,2
CPUBLIC spy_audio_note_cfdd,.Lnote,3
CPUBLIC spy_audio_note_cf41,.Lnote,4
CPUBLIC spy_audio_pitch_d013,.Lpitch,0
CPUBLIC spy_audio_pitch_d07d,.Lpitch,1
CPUBLIC spy_audio_pitch_d0b2,.Lpitch,2
CPUBLIC spy_audio_pitch_d048,.Lpitch,4
XPUBLIC spy_audio_emit_d0e7,.Lemit_music
XPUBLIC spy_audio_emit_d10d,.Lemit_effect

.section .text.spy_audio_tick,"ax",@progbits
.Ltick:
    ZGET r18,0xe2
    tst r18
    breq .Ltick_enabled
    clr r24
    ret
.Ltick_enabled:
    call .Lcounters
    GUARD
    SCALL spy_ending_noise_tick_ff9e
    GUARD
    ZGET r18,0xd3
    tst r18
    brne .Ltick_lists
    clr r24
    ret
.Ltick_lists:
    clr r16
.Ltick_list:
    call .Llist
    GUARD
    inc r16
    cpi r16,5
    brne .Ltick_list
    clr r16
.Ltick_note:
    call .Lnote
    GUARD
    inc r16
    cpi r16,5
    brne .Ltick_note
    clr r24
    ret
.Lcounters:
    ldi r22,0x15
    ldi r23,0x40
    call spy_action_io_read
    tst r25
    breq .Lcounter_read
    mov r24,r25
    ret
.Lcounter_read:
    sbrc r24,1
    rjmp .Lcounter_decrement
    ZGET r18,0xdf
    andi r18,0xf2
    ZSET 0xdf,r18
.Lcounter_decrement:
    movw r26,r14
    subi r26,lo8(-0xd8)
    sbci r27,hi8(-0xd8)
    ldi r18,6
.Lcounter_byte:
    ld r19,X
    dec r19
    st X+,r19
    dec r18
    brne .Lcounter_byte
    clr r24
    ret
/* Common original list advancement: retain high-byte termination and INY
 * wrap separately from 16-bit pointer-plus-Y address formation. */
.Llist:
    PAGE_READ 0x0763
    tst r24
    breq .Llist_load
    clr r24
    ret
.Llist_load:
    PAGE_READ 0x0768
    mov r17,r24
    call .Lroot_read
    mov r20,r24
    call .Lpattern_set_low
    inc r17
    call .Lroot_read
    mov r20,r24
    mov r12,r24
    call .Lpattern_set_high
    tst r12
    breq .Llist_end
    inc r17
    mov r20,r17
    PAGE_WRITE 0x0768
    mov r24,r25
    ret
.Llist_end:
    call .Lchannel_mask
    com r18
    cpi r16,4
    breq .Llist_effect_end
    andi r18,0x1f
.Llist_effect_end:
    ZGET r19,0xd3
    and r19,r18
    ZSET 0xd3,r19
    cpi r16,4
    JEQ .Lok
    mov r20,r19
    andi r20,15
    cpi r16,3
    brne .Llist_disable
    ori r20,8
.Llist_disable:
    IWRITE 0x4015
    clr r24
    ret
.Lroot_read:
    ldi r18,0xbf
    rjmp .Lindirect
.Lpattern_read:
    ldi r18,0xc9
.Lindirect:
    movw r26,r14
    add r18,r16
    add r18,r16
    add r26,r18
    adc r27,r1
    ld r22,X+
    ld r23,X
    add r22,r17
    adc r23,r1
    jmp spy_data_read
.Lpattern_set_low:
    ldi r18,0xc9
    rjmp .Lpattern_set
.Lpattern_set_high:
    ldi r18,0xca
.Lpattern_set:
    add r18,r16
    add r18,r16
    movw r26,r14
    add r26,r18
    adc r27,r1
    st X,r20
    ret
.Lchannel_mask:
    ldi r18,1
    mov r19,r16
.Lmask_shift:
    tst r19
    breq .Lmask_ready
    lsl r18
    dec r19
    rjmp .Lmask_shift
.Lmask_ready:
    ret
.Lnote:
    call .Lchannel_mask
    ZGET r19,0xd3
    and r18,r19
    JEQ .Lok
    movw r26,r14
    subi r26,lo8(-0xd8)
    sbci r27,hi8(-0xd8)
    add r26,r16
    adc r27,r1
    ld r18,X
    tst r18
    SJNE .Lok
    PAGE_READ 0x0763
    mov r17,r24
    call .Lpattern_read
    tst r24
    JEQ .Lnote_end
    mov r20,r24
    cpi r16,3
    breq .Lnoise_note
    call .Lpitch
    rjmp .Lnote_ready
.Lnoise_note:
    PUT 0x077c
.Lnote_ready:
    cpi r16,4
    breq .Lnote_effect
    /* Source triangle and noise both test D3 bit $40. */
    ldi r18,0x40
    cpi r16,2
    brsh .Lnote_override
    ldi r18,0x10
    tst r16
    breq .Lnote_override
    ldi r18,0x20
.Lnote_override:
    ZGET r19,0xd3
    and r18,r19
    brne .Lnote_duration
    push r16
    lsl r16
    lsl r16
    call .Lemit_music
    pop r16
    GUARD
    rjmp .Lnote_duration
.Lnote_effect:
    push r16
    clr r16
    call .Lemit_effect
    pop r16
    GUARD
.Lnote_duration:
    PAGE_READ 0x0763
    mov r17,r24
    inc r17
    call .Lpattern_read
    movw r26,r14
    subi r26,lo8(-0xd8)
    sbci r27,hi8(-0xd8)
    add r26,r16
    adc r27,r1
    st X,r24
    inc r17
    mov r20,r17
    PAGE_WRITE 0x0763
    mov r24,r25
    ret
.Lnote_end:
    movw r26,r14
    subi r26,lo8(-0xd8)
    sbci r27,hi8(-0xd8)
    add r26,r16
    adc r27,r1
    ldi r18,1
    st X,r18
    clr r20
    PAGE_WRITE 0x0763
    mov r24,r25
    ret
/* Source DEY uses byte wrap: a zero octave sum shifts 255 times, not zero.
 * Save the pitch before the corresponding SPI read overwrites scratch. */
.Lpitch:
    ZSET 0xde,r20
    mov r17,r20
    swap r17
    andi r17,15
    PAGE_READ 0x075e
    add r17,r24
    ZGET r18,0xde
    andi r18,15
    lsl r18
    mov r12,r18
    ldi r22,lo8(0xd12b)
    ldi r23,hi8(0xd12b)
    add r22,r18
    adc r23,r1
    call spy_data_read
    mov r20,r24
    call .Lpitch_address
    call spy_data_write
    ldi r22,lo8(0xd12c)
    ldi r23,hi8(0xd12c)
    add r22,r12
    adc r23,r1
    call spy_data_read
    mov r20,r24
    call .Lpitch_address
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_write
.Lpitch_shift:
    dec r17
    breq .Lpitch_mask
    call .Lpitch_address
    call spy_data_read
    mov r12,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    lsr r24
    /* spy_data_write changes flags; save carry before writing high. */
    clr r13
    adc r13,r1
    mov r20,r24
    call spy_data_write
    lsr r13
    ror r12
    call .Lpitch_address
    mov r20,r12
    call spy_data_write
    rjmp .Lpitch_shift
.Lpitch_mask:
    call .Lpitch_address
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    mov r12,r24
    mov r22,r16
    cpi r22,1
    breq .Lmask_second
    cpi r22,2
    brne .Lmask_index
    ldi r22,1
    rjmp .Lmask_index
.Lmask_second:
    ldi r22,2
.Lmask_index:
    ldi r18,0x82
    add r22,r18
    ldi r23,0x07
    call spy_data_read
    mov r20,r24
    or r20,r12
    call .Lpitch_address
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_write
    mov r24,r25
    ret
.Lpitch_address:
    mov r22,r16
    lsl r22
    lsl r22
    ldi r23,0x07
    ldi r18,0x70
    add r22,r18
    adc r23,r1
    ret
.Lemit_music:
    ZGET r18,0xdf
    sbrc r18,3
    rjmp .Lok
    ldi r17,0x6e
    rjmp .Lemit
.Lemit_effect:
    ldi r17,0x7e
.Lemit:
    ldi r20,15
    IWRITE 0x4015
    clr r12
.Lemit_byte:
    mov r22,r17
    ldi r23,0x07
    add r22,r16
    adc r23,r1
    add r22,r12
    adc r23,r1
    call spy_data_read
    mov r20,r24
    mov r22,r16
    ldi r23,0x40
    add r22,r12
    adc r23,r1
    call spy_action_io_write
    tst r25
    breq .Lemit_next
    mov r24,r25
    ret
.Lemit_next:
    inc r12
    mov r18,r12
    cpi r18,4
    brne .Lemit_byte
.Lok:
    clr r24
    ret
