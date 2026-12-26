#include <avr/io.h>
#if GAUNTLET_UZENET && !GAUNTLET_C_REFERENCE
#define STATE (s240_workspace+41)
#define BASE (STATE+128)
/* Cold, exact snapshot codec. r2 mode,r4:r5 next,
 * r7 bank,r8:r9 live address,r10:r11 cursor,r12:r13 CRC,r14:r15 offset.
 * The C implementation remains available for fixtures/reference builds. */
.section .text.JoinCodec,"ax",@progbits
.global JoinCodec
.type JoinCodec,@function
JoinCodec:
    clr r26
    clr r27
    ldi r30,lo8(pm(.Ljc_start))
    ldi r31,hi8(pm(.Ljc_start))
    jmp __prologue_saves__
.Ljc_start:
    mov r2,r24
    clr r14
    clr r15
    ldi r24,16
    mov r10,r24
    clr r11
    ldi r24,255
    mov r4,r24
    mov r5,r24
    mov r12,r24
    mov r13,r24
    tst r2
    breq .Ljc_loop
    rcall .Ljc_get
.Ljc_loop:
    movw r24,r14
    adiw r24,16
    call StateAddress
    mov r7,r24
    movw r8,r22
    movw r24,r14
    subi r25,-64
    ldi r22,lo8(BASE)
    ldi r23,hi8(BASE)
    ldi r20,32
    call SpiReadSmall0
    tst r2
    breq .Ljc_encode
    cp r4,r14
    cpc r5,r15
    brsh 1f
    rjmp .Ljc_bad
1:  brne .Ljc_store
    movw r24,r10
    adiw r24,34
    lds r18,local_input+4
    lds r19,local_input+5
    cp r18,r24
    cpc r19,r25
    brsh 1f
    rjmp .Ljc_bad
1:  movw r24,r10
    ldi r22,lo8(BASE)
    ldi r23,hi8(BASE)
    ldi r20,32
    call JoinStreamRead
    ldi r24,32
    add r10,r24
    adc r11,r1
    rcall .Ljc_get
.Ljc_store:
    ldi r22,lo8(BASE)
    ldi r23,hi8(BASE)
    rcall .Ljc_crc
    mov r24,r7
    movw r22,r8
    ldi r20,lo8(BASE)
    ldi r21,hi8(BASE)
    ldi r18,32
    call SpiWriteSmall
    rjmp .Ljc_next
.Ljc_encode:
    mov r24,r7
    movw r22,r8
    ldi r20,lo8(STATE)
    ldi r21,hi8(STATE)
    ldi r18,32
    call SpiReadSmall
    ldi r22,lo8(STATE)
    ldi r23,hi8(STATE)
    rcall .Ljc_crc
    ldi r24,lo8(STATE)
    ldi r25,hi8(STATE)
    ldi r22,lo8(BASE)
    ldi r23,hi8(BASE)
    ldi r20,32
    clr r21
    call memcmp
    or r24,r25
    breq .Ljc_next
    sts BASE,r14
    sts BASE+1,r15
    movw r24,r10
    ldi r22,lo8(BASE)
    ldi r23,hi8(BASE)
    ldi r20,2
    call JoinStreamWrite
    ldi r24,2
    add r10,r24
    adc r11,r1
    movw r24,r10
    ldi r22,lo8(STATE)
    ldi r23,hi8(STATE)
    ldi r20,32
    call JoinStreamWrite
    ldi r24,32
    add r10,r24
    adc r11,r1
.Ljc_next:
    ldi r24,32
    add r14,r24
    adc r15,r1
    ldi r24,lo8(30720)
    ldi r25,hi8(30720)
    cp r14,r24
    cpc r15,r25
    breq .Ljc_end
    rjmp .Ljc_loop
.Ljc_end:
    tst r2
    breq .Ljc_header
    ldi r24,255
    cp r4,r24
    cpc r5,r24
    brne .Ljc_bad
    lds r24,local_input+2
    lds r25,local_input+3
    cp r12,r24
    cpc r13,r25
    brne .Ljc_bad
    lds r24,local_input+4
    lds r25,local_input+5
    sub r24,r10
    sbc r25,r11
    cpi r24,16
    cpc r25,r1
    brsh .Ljc_bad
    ldi r24,1
    rjmp .Ljc_return
.Ljc_bad:
    clr r24
    rjmp .Ljc_return
.Ljc_header:
    /* Write sentinel and all alignment bytes in one bounded transaction. */
    ldi r30,lo8(STATE)
    ldi r31,hi8(STATE)
    ldi r24,32
1:  st Z+,r1
    dec r24
    brne 1b
    ldi r24,255
    sts STATE,r24
    sts STATE+1,r24
    movw r16,r10
    subi r16,-17
    sbci r17,-1
    andi r16,240
    mov r20,r16
    sub r20,r10
    movw r24,r10
    ldi r22,lo8(STATE)
    ldi r23,hi8(STATE)
    call JoinStreamWrite
    ldi r30,lo8(STATE)
    ldi r31,hi8(STATE)
    ldi r24,'G'
    st Z+,r24
    ldi r24,'N'
    st Z+,r24
    ldi r24,'D'
    st Z+,r24
    ldi r24,'3'
    st Z+,r24
    lds r24,gauntlet_level
    st Z+,r24
    lds r24,gauntlet_asset_crc
    st Z+,r24
    lds r24,gauntlet_asset_crc+1
    st Z+,r24
    st Z+,r16
    st Z+,r17
    st Z+,r12
    st Z+,r13
    /* GND3 header byte 11 carries gn_new_mask (bits 1..3 = newly joined seats). */
    lds r24,s240_workspace+1791
    swap r24
    andi r24,14
    st Z+,r24
    clr r24
    clr r25
    ldi r22,lo8(STATE)
    ldi r23,hi8(STATE)
    ldi r20,16
    call JoinStreamWrite
    movw r24,r16
    rjmp .Ljc_exit
.Ljc_return:
    clr r25
.Ljc_exit:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,18
    jmp __epilogue_restores__
.Ljc_get:
    movw r24,r10
    ldi r22,lo8(STATE+32)
    ldi r23,hi8(STATE+32)
    ldi r20,2
    call JoinStreamRead
    lds r4,STATE+32
    lds r5,STATE+33
    ldi r24,2
    add r10,r24
    adc r11,r1
    ret
.Ljc_crc:
    movw r24,r12
    ldi r20,32
    clr r21
    call BlockCrc
    movw r12,r24
    ret
.size JoinCodec,.-JoinCodec
#endif
