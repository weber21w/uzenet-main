/* AVR-GCC ABI. All functions preserve r2-r17, r28:r29 and leave r1 zero.
 * These foreground routines do not mask interrupts or touch peripherals. */
#include "jnb_core_abi.h"

.section .text.JnbBanAtPixel,"ax",@progbits
.global JnbBanAtPixel
.type JnbBanAtPixel,@function
JnbBanAtPixel:                 /* signed px=r25:24, py=r23:22 */
    sbrc r25,7
    rjmp .Lvoid
    sbrc r23,7
    rjmp .Lvoid
    mov r18,r24
    swap r18
    andi r18,15
    mov r19,r25
    swap r19
    andi r19,240
    or r18,r19                /* exactly (uint8_t)(px >> 4), including wrap */
    mov r24,r22
    swap r24
    andi r24,15
    swap r23
    andi r23,240
    or r24,r23
    mov r22,r18
    rjmp JnbBanAtCell
.size JnbBanAtPixel,.-JnbBanAtPixel

.section .text.JnbBanAtCell,"ax",@progbits
.global JnbBanAtCell
.type JnbBanAtCell,@function
JnbBanAtCell:                  /* row=r24, col=r22 */
    cpi r24,17
    brsh .Lvoid
    cpi r22,22
    brsh .Lvoid
    ldi r18,11
    mul r24,r18
    movw r30,r0
    /* row<=16: product<=176, so MUL already leaves the ABI zero register 0. */
    mov r18,r22
    lsr r18
    add r30,r18
    adc r31,r1
    subi r30,lo8(-(ban_map))
    sbci r31,hi8(-(ban_map))
    lpm r24,Z
    sbrc r22,0
    swap r24
    andi r24,15
    ret
.Lvoid:
    clr r24
    ret
.size JnbBanAtCell,.-JnbBanAtCell

.section .text.JnbRandomNext,"ax",@progbits
.global JnbRandomNext
.type JnbRandomNext,@function
JnbRandomNext:                 /* state pointer=r25:24; taps 0,2,3,5 */
    movw r30,r24
    ld r24,Z
    ldd r25,Z+1
    mov r18,r24
    lsr r18
    lsr r18
    eor r18,r24
    mov r19,r24
    lsr r19
    lsr r19
    lsr r19
    eor r18,r19
    lsr r19
    lsr r19
    eor r18,r19
    bst r18,0
    lsr r25
    ror r24
    bld r25,7
    st Z,r24
    std Z+1,r25
    ret
.size JnbRandomNext,.-JnbRandomNext

/* Z points to animation a's ten-byte flash record, r18=a, r19=frame.
 * Return the table base in r23:r22, then Z may address individual fields. */
.macro ANIMATION_BASE
    movw r26,r24
    adiw r26,JNB_CORE_ANIM
    ld r18,X
    mov r19,r18
    andi r18,7
    swap r19
    andi r19,15
    ldi r20,10
    mul r18,r20
    movw r22,r0
    clr r1
    subi r22,lo8(-(jnb_anim_table))
    sbci r23,hi8(-(jnb_anim_table))
    movw r30,r22
.endm

.section .text.JnbPlayerImage,"ax",@progbits
.global JnbPlayerImage
.type JnbPlayerImage,@function
JnbPlayerImage:
    movw r30,r24
    ldd r18,Z+JNB_CORE_ANIM
    mov r19,r18
    andi r18,7
    swap r19
    andi r19,15
    ldi r20,10
    mul r18,r20
    movw r30,r0
    clr r1
    lsl r19
    add r30,r19
    adc r31,r1
    subi r30,lo8(-(jnb_anim_table+2))
    sbci r31,hi8(-(jnb_anim_table+2))
    lpm r24,Z
    ret
.size JnbPlayerImage,.-JnbPlayerImage

.section .text.JnbTickAnimation,"ax",@progbits
.global JnbTickAnimation
.type JnbTickAnimation,@function
JnbTickAnimation:
    ANIMATION_BASE
    mov r20,r19
    lsl r20
    add r30,r20
    adc r31,r1
    adiw r30,3
    lpm r20,Z
    cpi r20,255
    breq .Lanim_done
    adiw r26,1
    ld r21,X
    cpi r21,254
    breq .Lanim_done
    inc r21
    cp r21,r20
    brsh .Lnext_frame
    st X,r21
    ret
.Lnext_frame:
    st X,r1
    inc r19
    movw r30,r22
    lpm r20,Z+
    cp r19,r20
    brlo .Lstore_frame
    cpi r18,6
    breq .Lcorpse
    lpm r19,Z
.Lstore_frame:
    swap r19
    or r18,r19
    sbiw r26,1
    st X,r18
.Lanim_done:
    ret
.Lcorpse:
    ldi r21,254
    st X,r21
    ret
.size JnbTickAnimation,.-JnbTickAnimation
