/* Four-slot input traversal, AVR-GCC ABI. Foreground only; IRQs stay enabled. */
#include "jnb_core_abi.h"
.macro INPUT_REMEMBER
#if !JNB_AUDIO
    ldd r24,Y+8
    std Y+JNB_CORE_LAST_PAD,r24
#endif
.endm
.section .text.JnbCollectInput,"ax",@progbits
.global JnbCollectInput
.type JnbCollectInput,@function
JnbCollectInput:
 .irp reg,r16,r17,r28,r29
    push \reg
 .endr
    ldi YL,lo8(player)
    ldi YH,hi8(player)
    clr r16
    ldi r17,1
.Lcollect_slot:
    INPUT_REMEMBER
    lds r24,player_enabled
    and r24,r17
    breq .Lcollect_disabled
    lds r24,bot_enabled
    and r24,r17
    breq .Lcollect_human
    mov r24,r16
    call JnbBotInput
    rjmp .Lcollect_next
.Lcollect_human:
    mov r24,r16
    call ReadJoypad
    andi r24,239            /* BTN_UP does not jump in gameplay; use BTN_B. */
    std Y+8,r24             /* Match the original low-byte controller cast. */
    rjmp .Lcollect_next
.Lcollect_disabled:
    std Y+8,r1
.Lcollect_next:
    adiw YL,JNB_CORE_PLAYER_SIZE
    lsl r17
    inc r16
    cpi r16,4
    brlo .Lcollect_slot
 .irp reg,r29,r28,r17,r16
    pop \reg
 .endr
    ret
.size JnbCollectInput,.-JnbCollectInput

.section .text.JnbApplyInputPads,"ax",@progbits
.global JnbApplyInputPads
.type JnbApplyInputPads,@function
JnbApplyInputPads:          /* pads=25:24, human mask=22; bot_enabled set by caller. */
 .irp reg,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    movw r14,r24
    mov r17,r22
    clr r16
    ldi YL,lo8(player)
    ldi YH,hi8(player)
.Lapply_slot:
    INPUT_REMEMBER
    sbrs r17,0
    rjmp .Lapply_bot
    movw r30,r14
    add ZL,r16
    adc ZH,r1
    ld r24,Z
    std Y+8,r24
    rjmp .Lapply_next
.Lapply_bot:
    mov r24,r16
    call JnbBotInput
.Lapply_next:
    adiw YL,JNB_CORE_PLAYER_SIZE
    lsr r17
    inc r16
    cpi r16,4
    brlo .Lapply_slot
 .irp reg,r29,r28,r17,r16,r15,r14
    pop \reg
 .endr
    ret
.size JnbApplyInputPads,.-JnbApplyInputPads
