/* Spawn terrain search and state initialization. Caller supplies RNG state.
 * Valid slot 0..3; same 96 attempts, RNG order, fallback and spacing as C. */
#include "jnb_core_abi.h"
.section .text.JnbChooseSpawn,"ax",@progbits
.global JnbChooseSpawn
.type JnbChooseSpawn,@function
JnbChooseSpawn: /* slot=24, seed pointer=22 */
 .irp reg,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    mov r17,r24
    movw r12,r22
    ldi r18,JNB_CORE_PLAYER_SIZE
    mul r24,r18
    movw r28,r0
    clr r1
    subi r28,lo8(-(player))
    sbci r29,hi8(-(player))
    ldd r11,Y+JNB_CORE_STATE
    ldi r16,96
.Lspawn_try:
    movw r24,r12
    call JnbRandomNext
.Lspawn_mod22:
    cpi r24,22
    brlo .Lspawn_col
    subi r24,22
    rjmp .Lspawn_mod22
.Lspawn_col:
    mov r14,r24
    movw r24,r12
    call JnbRandomNext
    andi r24,15
    mov r15,r24
    mov r22,r14
    call JnbBanAtCell
    tst r24
    brne .Lspawn_reject
    mov r24,r15
    inc r24
    mov r22,r14
    call JnbBanAtCell
    cpi r24,1
    breq .Lspawn_spacing
    cpi r24,3
    brne .Lspawn_reject
.Lspawn_spacing:
    /* floor(otherQ/64) is within 31 pixels of candidate iff
     * unsigned(otherQ - (candidateQ-31*64)) < 63*64.
     * Every candidate's interval fits the signed Q10.6 domain, including
     * the interval crossing zero. The low bound byte is always 0x40. */
    mov r24,r14
    lsl r24
    lsl r24
    subi r24,8
    mov r25,r15
    lsl r25
    lsl r25
    subi r25,8
    ldi r30,lo8(player)
    ldi r31,hi8(player)
    lds r22,player_enabled
    clr r21
    ldi r20,15
.Lspawn_other:
    cp r21,r17
    breq .Lspawn_next
    sbrs r22,0
    rjmp .Lspawn_next
    ldd r18,Z+JNB_CORE_STATE
    sbrc r18,2
    rjmp .Lspawn_next
    ld r18,Z
    ldd r19,Z+1
    subi r18,64
    sbc r19,r24
    cpi r18,192
    cpc r19,r20
    brsh .Lspawn_next
    ldd r18,Z+2
    ldd r19,Z+3
    subi r18,64
    sbc r19,r25
    cpi r18,192
    cpc r19,r20
    brlo .Lspawn_reject
.Lspawn_next:
    adiw r30,JNB_CORE_PLAYER_SIZE
    lsr r22
    inc r21
    cpi r21,4
    brlo .Lspawn_other
    rjmp .Lspawn_selected
.Lspawn_reject:
    dec r16
    breq .Lspawn_fallback
    rjmp .Lspawn_try
.Lspawn_fallback:
    mov r14,r17
    lsl r14
    lsl r14
    ldi r18,2
    add r14,r18
    ldi r18,3
    mov r15,r18
.Lspawn_selected:
    mov r18,r14
    lsl r18
    lsl r18
    st Y,r1
    std Y+1,r18
    mov r18,r15
    lsl r18
    lsl r18
    std Y+2,r1
    std Y+3,r18
    std Y+4,r1
    std Y+5,r1
    std Y+6,r1
    std Y+7,r1
    ldi r18,40             /* JUMP_READY | GROUNDED */
    std Y+JNB_CORE_STATE,r18
    mov r24,r15
    inc r24
    mov r22,r14
    call JnbBanAtCell
    cpi r24,3
    brne .Lspawn_anim
    ldi r18,56             /* plus ON_ICE */
    std Y+JNB_CORE_STATE,r18
.Lspawn_anim:
    std Y+JNB_CORE_ANIM,r1
    std Y+JNB_CORE_TICK,r1
    clr r18
    sbrs r11,2
    rjmp .Lspawn_timer
    ldi r18,120
    ldd r19,Y+JNB_CORE_STATE
    ori r19,128
    std Y+JNB_CORE_STATE,r19
.Lspawn_timer:
    std Y+JNB_CORE_RESPAWN,r18
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11
    pop \reg
 .endr
    ret
.size JnbChooseSpawn,.-JnbChooseSpawn
