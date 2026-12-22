/* One existing 16-byte hash batch. Pump retains phase/idle gating and its
 * original scheduling position; this helper never borrows a later frame. */
#include "joust_asm_offsets.h"
#include "native_net_queries_avr.h"
#if WITH_UZENET
.section .text.JoustNet_HashBatch,"ax",@progbits
.global JoustNet_HashBatch
.type JoustNet_HashBatch,@function
JoustNet_HashBatch:
    ldi r30,lo8(net+JN_SUM1)
    ldi r31,hi8(net+JN_SUM1)
    ld r20,Z+
    ld r21,Z+
    ld r22,Z+
    ld r23,Z
    lds r24,net+JN_CURSOR
    lds r25,net+JN_CURSOR+1
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r25
    ldi r18,16
    ldi r19,hi8(JO_RAM_BYTES)
.Lhash_byte:
    cpi r24,lo8(JO_RAM_BYTES)
    cpc r25,r19
    brsh .Lhash_flush
    ld r0,X+
    add r20,r0
    adc r21,r1
    add r22,r20
    adc r23,r21
    adiw r24,1
    dec r18
    brne .Lhash_byte
.Lhash_flush:
    /* Publish the completed batch before the carry/request callbacks. */
    rcall .Lhash_store
    cpi r24,lo8(JO_RAM_BYTES)
    cpc r25,r19
    brne .Lhash_check
    call Cpu_GetCarry
    mov r18,r24
    ldi r30,lo8(net+JN_SUM1)
    ldi r31,hi8(net+JN_SUM1)
    ld r20,Z+
    ld r21,Z+
    ld r22,Z+
    ld r23,Z
    add r20,r18
    adc r21,r1
    add r22,r20
    adc r23,r21
    lds r24,net+JN_CURSOR
    lds r25,net+JN_CURSOR+1
    adiw r24,1
    rcall .Lhash_store
.Lhash_check:
    cpi r24,lo8(JO_RAM_BYTES+1)
    ldi r18,hi8(JO_RAM_BYTES+1)
    cpc r25,r18
    breq 1f
    ret
1:  push r16
    push r17
    lds r16,net+JN_STARTED
    lds r17,net+JN_STARTED+1
    ldi r24,JN_CHECK
    ldi r22,JN_OP_CHECK
    ldi r20,4
    call JoustNet_Request
    sts net+JN_STARTED+1,r17
    sts net+JN_STARTED,r16
    pop r17
    pop r16
    ret
.Lhash_store:
    ldi r30,lo8(net+JN_SUM1)
    ldi r31,hi8(net+JN_SUM1)
    st Z+,r20
    st Z+,r21
    st Z+,r22
    st Z,r23
    sts net+JN_CURSOR+1,r25
    sts net+JN_CURSOR,r24
    ret
.size JoustNet_HashBatch,.-JoustNet_HashBatch
#endif
