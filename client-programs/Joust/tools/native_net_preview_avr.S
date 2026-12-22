#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Public ABI: live r24, two-byte output r23:r22, count r24. Preserve the
 * existing age update even when a pending/current menu input suppresses pose. */
.section .text.JoustNet_Preview,"ax",@progbits
.global JoustNet_Preview
.type JoustNet_Preview,@function
JoustNet_Preview:
    push r16
    push r28
    push r29
    mov r16,r24
    movw r28,r22
    call JoustNet_Playing
    tst r24
    breq .Lnet_preview_none
    lds r18,net+JN_PREVIEW
    lds r19,net+JN_PREVIEW+1
    mov r20,r19
    andi r20,192
    cpi r20,192
    breq .Lnet_preview_none
    lds r20,net+JN_STATUS
    sbrc r20,7
    rjmp .Lnet_preview_none
    subi r20,-32
    sts net+JN_STATUS,r20
    mov r20,r19
    swap r20
    andi r20,3
    breq .Lnet_preview_current
    sbrc r18,3
    rjmp .Lnet_preview_none
    cpi r20,2
    brlo .Lnet_preview_current
    sbrc r18,7
    rjmp .Lnet_preview_none
    cpi r20,3
    brlo .Lnet_preview_current
    sbrc r19,3
    rjmp .Lnet_preview_none
.Lnet_preview_current:
    mov r24,r16
    andi r24,192
    brne .Lnet_preview_none
    mov r24,r16
    lsr r24
    lsr r24
    andi r24,3
    andi r16,48
    breq 1f
    ori r24,4
1:  mov r21,r24
    tst r20
    breq 2f
    mov r21,r18
    andi r21,15
2:  st Y,r21
    cpi r20,2
    brlo 3f
    mov r24,r18
    swap r24
    andi r24,15
3:  std Y+1,r24
    ldi r24,1
    tst r20
    breq .Lnet_preview_done
    ldi r24,2
    rjmp .Lnet_preview_done
.Lnet_preview_none:
    clr r24
.Lnet_preview_done:
    pop r29
    pop r28
    pop r16
    ret
.size JoustNet_Preview,.-JoustNet_Preview
#endif
