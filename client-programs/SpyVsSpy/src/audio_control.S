/* Original music/effect initialization $CD33/$CD3D, native AVR.
 * r25:r24=source ZP, r20=original command A. Return r24=status.
 * Preserve r2-r17/Y, r1=0. This initializes original audio state; waveform
 * sequencing, APU register output and Uzebox mixing remain separate work.
 */
#include "source_abi.h"
.macro CPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    ZSET 0xde,r20
    call \target
    SLEAVE
.endm
CPUBLIC spy_music_start_cd33,.Lmusic
CPUBLIC spy_effect_start_cd3d,.Leffect

.section .text.spy_audio_control_helpers,"ax",@progbits
.Lmusic:
    ldi r16,0xd4
    ldi r17,0x48
    call .Lselect
    ldi r28,lo8(.Lmusic_destinations)
    ldi r29,hi8(.Lmusic_destinations)
    ldi r16,0xd4
    ldi r17,19
    call .Lcopy
    tst r24
    brne .Lreturn
    ldi r28,lo8(.Lmusic_clear)
    ldi r29,hi8(.Lmusic_clear)
    ldi r17,12
    call .Lclear
    ldi r18,1
    ZSET 0xd8,r18
    ZSET 0xd9,r18
    ZSET 0xda,r18
    ZSET 0xdb,r18
    ZGET r18,0xd3
    ori r18,15
    ZSET 0xd3,r18
    clr r24
.Lreturn:
    ret
.Leffect:
    ldi r16,0xd6
    ldi r17,0x4c
    call .Lselect
    ldi r28,lo8(.Leffect_destinations)
    ldi r29,hi8(.Leffect_destinations)
    ldi r16,0xd6
    ldi r17,5
    call .Lcopy
    tst r24
    brne .Lreturn
    ldi r28,lo8(.Leffect_clear)
    ldi r29,hi8(.Leffect_clear)
    ldi r17,3
    call .Lclear
    ldi r18,1
    ZSET 0xdc,r18
    ZGET r18,0xd3
    ori r18,16
    ZSET 0xd3,r18
    clr r24
    ret
/* Directories use ASL/Y with an eight-bit index, then INY before the high
 * byte, including its wrap. Keep pointer stores in the original order. */
.Lselect:
    ZGET r18,0xde
    lsl r18
    mov r12,r18
    mov r22,r17
    ldi r23,0xd2
    add r22,r12
    adc r23,r1
    call spy_data_read
    movw r26,r14
    add r26,r16
    adc r27,r1
    st X,r24
    inc r12
    mov r22,r17
    ldi r23,0xd2
    add r22,r12
    adc r23,r1
    call spy_data_read
    movw r26,r14
    add r26,r16
    adc r27,r1
    adiw r26,1
    st X,r24
    ret
.Lcopy:
    clr r13
.Lcopy_byte:
    movw r26,r14
    add r26,r16
    adc r27,r1
    ld r22,X+
    ld r23,X
    add r22,r13
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Lread_error
    mov r20,r24
    movw r30,r28
    lpm r22,Z+
    lpm r23,Z+
    movw r28,r30
    call spy_data_write
    inc r13
    dec r17
    brne .Lcopy_byte
    clr r24
    ret
.Lread_error:
    ldi r24,1
    ret
.Lclear:
    movw r30,r28
    lpm r22,Z+
    lpm r23,Z+
    movw r28,r30
    clr r20
    call spy_data_write
    dec r17
    brne .Lclear
    ret
.section .progmem.spy_audio_control_destinations,"a",@progbits
.Lmusic_destinations:
    .word 0xbf,0xc0,0xc1,0xc2,0xc3,0xc4,0xc5,0xc6
    .word 0x75e,0x75f,0x760,0x76e,0x772,0x776,0x77a
    .word 0x782,0x784,0x783,0x785
.Lmusic_clear:
    .word 0x763,0x764,0x765,0x766,0x768,0x769,0x76a,0x76b
    .word 0x76f,0x773,0x777,0x77b
.Leffect_destinations: .word 0xc7,0xc8,0x762,0x77e,0x786
.Leffect_clear: .word 0x767,0x76c,0x77f
