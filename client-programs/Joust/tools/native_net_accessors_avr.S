#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Foreground queries: byte returns use r24; Seed uses r24:r25. */
.section .text.JoustNet_Status,"ax",@progbits
.global JoustNet_Status
.type JoustNet_Status,@function
JoustNet_Status:
    lds r24,net+JN_STATUS
    andi r24,15
    ret
.size JoustNet_Status,.-JoustNet_Status

.section .text.JoustNet_Seat,"ax",@progbits
.global JoustNet_Seat
.type JoustNet_Seat,@function
JoustNet_Seat:
    lds r24,net+JN_SCORE_FLAGS
    andi r24,1
    ret
.size JoustNet_Seat,.-JoustNet_Seat

.section .text.JoustNet_Reason,"ax",@progbits
.global JoustNet_Reason
.type JoustNet_Reason,@function
JoustNet_Reason:
    lds r24,net+JN_REASON
    ret
.size JoustNet_Reason,.-JoustNet_Reason

.section .text.JoustNet_Seed,"ax",@progbits
.global JoustNet_Seed
.type JoustNet_Seed,@function
JoustNet_Seed:
    lds r24,net+JN_CURSOR
    lds r25,net+JN_CURSOR+1
    ret
.size JoustNet_Seed,.-JoustNet_Seed

.section .text.JoustNet_Players,"ax",@progbits
.global JoustNet_Players
.type JoustNet_Players,@function
JoustNet_Players:
    lds r24,net+JN_RX_INPUT1
    lsr r24
    ret
.size JoustNet_Players,.-JoustNet_Players

.section .text.JoustNet_Name,"ax",@progbits
.global JoustNet_Name
.type JoustNet_Name,@function
JoustNet_Name:
    /* Workspace may mutate state and clobber every caller-used register.
     * Preserve the raw seat, and keep all eight seat bits in its u16 offset. */
    push r16
    mov r16,r24
    call JoustNet_Workspace
    ldi r18,8
    mul r16,r18
    add r24,r0
    adc r25,r1
    clr r1
    subi r24,lo8(-(MAX_SPRITES*4-16))
    sbci r25,hi8(-(MAX_SPRITES*4-16))
    pop r16
    ret
.size JoustNet_Name,.-JoustNet_Name

.section .text.JoustNet_Stalled,"ax",@progbits
.global JoustNet_Stalled
.type JoustNet_Stalled,@function
JoustNet_Stalled:
    call JoustNet_Playing
    tst r24
    breq .Lstalled_done
    lds r18,net+JN_STATUS
    andi r18,15
    cpi r18,JN_STATUS_WAIT_INPUT
    brlo .Lstalled_false
    call GetVsyncCounter
    /* now() is the low 16 bits of VSYNC*17. Load started only AFTER the
     * counter callback, matching the linked build-126 C access order. */
    ldi r18,17
    mul r18,r24
    movw r20,r0
    mul r18,r25
    add r21,r0
    clr r1
    lds r18,net+JN_STARTED
    lds r19,net+JN_STARTED+1
    sub r20,r18
    sbc r21,r19
    cpi r20,lo8(500)
    sbci r21,hi8(500)
    sbc r24,r24
    inc r24
    ret
.Lstalled_false:
    clr r24
.Lstalled_done:
    ret
.size JoustNet_Stalled,.-JoustNet_Stalled
#endif
