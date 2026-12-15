#include "../gameplay/jnb_core_abi.h"
/* Lossless eleven-byte snapshot decoder. r24:r25 destination, r22:r23
 * record. Same validation and commit order as the portable reference.
 * Only call-clobbered registers, no stack, r1 unchanged. */
.section .text.JnbStreamUnpack,"ax",@progbits
.global JnbStreamUnpack
.type JnbStreamUnpack,@function
JnbStreamUnpack:
    movw r26,r24
    movw r30,r22
    ld r18,Z
    cpi r18,4
    brsh .Lbad_head
    ldd r18,Z+3
    cpi r18,16
    brsh .Lbad_head
    ldd r18,Z+5
    cpi r18,96
    brsh .Lbad_head
    ldd r18,Z+6
    cpi r18,64
    brsh .Lbad_head
    andi r18,7
    cpi r18,7
    brne .Lcoordinates
.Lbad_head:
    clr r24
    ret
.Lcoordinates:
    ldd r24,Z+1
    mov r25,r24
    lsr r25
    lsr r25
    ldd r18,Z+2
    bst r18,0
    bld r25,6
    bst r18,1
    bld r25,7
    swap r24
    lsl r24
    lsl r24
    andi r24,192
    ldd r19,Z+4
    andi r19,63
    or r24,r19
    /* Unsigned x <= 21567 (0x543f), including fractional edge tail. */
    cpi r24,64
    ldi r19,84
    cpc r25,r19
    brsh .Lbad_coordinates
    /* y Q10.6 is a rearrangement of the packed bits, biased by 0x8000.
     * The validated ten-bit whole coordinate plus six fractional bits
     * already spans exactly -32768..32767, so no widening is needed. */
    mov r20,r18
    swap r20
    andi r20,192
    swap r18
    andi r18,15
    ldd r21,Z+3
    swap r21
    or r21,r18
    ldi r19,128
    eor r21,r19
    ldd r18,Z+4
    swap r18
    lsr r18
    lsr r18
    andi r18,3
    or r20,r18
    ldd r18,Z+5
    lsl r18
    lsl r18
    andi r18,60
    or r20,r18
    /* Signed y <= 17408 (0x4400); negative positions remain valid. */
    cpi r20,1
    ldi r19,68
    cpc r21,r19
    brge .Lbad_coordinates
    st X+,r24
    st X+,r25
    st X+,r20
    st X+,r21
    ldd r18,Z+8
    st X+,r18
    ldd r18,Z+7
    st X+,r18
    ldd r18,Z+6
    st X+,r18
    ldd r18,Z+9
    st X,r18
    ldi r24,1
    ret
.Lbad_coordinates:
    clr r24
    ret
.size JnbStreamUnpack,.-JnbStreamUnpack

/* Encoder: destination r24:r25, car r22, state r20:r21, spring r18,
 * frame r16 (read-only callee-saved argument). Full 16-bit coordinates,
 * including signed negative Y, match the portable bit-packing reference. */
.section .text.JnbStreamPack,"ax",@progbits
.global JnbStreamPack
.type JnbStreamPack,@function
JnbStreamPack:
    movw r26,r24
    movw r30,r20
    st X+,r22
    ld r24,Z
    ldd r25,Z+1
    ldd r22,Z+2
    ldd r23,Z+3
    mov r19,r25
    swap r19
    lsr r19
    lsr r19
    andi r19,3
    lsl r25
    lsl r25
    mov r20,r24
    swap r20
    lsr r20
    lsr r20
    andi r20,3
    or r25,r20
    st X+,r25
    mov r20,r22
    swap r20
    andi r20,12
    or r19,r20
    mov r20,r23
    swap r20
    andi r20,240
    or r19,r20
    st X+,r19
    swap r23
    andi r23,15
    ldi r19,8
    eor r23,r19
    st X+,r23
    andi r24,63
    mov r19,r22
    swap r19
    lsl r19
    lsl r19
    andi r19,192
    or r24,r19
    st X+,r24
    lsr r22
    lsr r22
    andi r22,15
    swap r18
    andi r18,240
    or r22,r18
    st X+,r22
    ldd r19,Z+6
    st X+,r19
    ldd r19,Z+5
    st X+,r19
    ldd r19,Z+4
    st X+,r19
    ldd r19,Z+7
    st X+,r19
    st X,r16
    ret
.size JnbStreamPack,.-JnbStreamPack

/* Capture the four-player world: world24, players22, epoch20, frame18,
 * spring16. Read-only players and callee-saved spring; no private stack,
 * SRAM or interrupt masking. Fields not present on the wire are untouched. */
.section .text.JnbCaptureWorld,"ax",@progbits
.global JnbCaptureWorld
.type JnbCaptureWorld,@function
JnbCaptureWorld:
    movw r26,r24
    movw r30,r22
    st X+,r20
    st X+,r21
    st X+,r18
    st X+,r16
    ldi r21,4
.Lcapture_player:
    .rept 4
        ld r18,Z+
        st X+,r18
    .endr
    ldd r18,Z+(JNB_CORE_SCORE-4)
    st X+,r18
    ldd r18,Z+(JNB_CORE_STATE-4)
    st X+,r18
    ldd r18,Z+(JNB_CORE_ANIM-4)
    st X+,r18
    ldd r18,Z+(JNB_CORE_TICK-4)
    st X+,r18
    adiw r30,(JNB_CORE_PLAYER_SIZE-4)
    dec r21
    brne .Lcapture_player
    ret
.size JnbCaptureWorld,.-JnbCaptureWorld
