#include "../../nes-cache.h"
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.NesActorScanReference,"ax",@progbits
.global NesActorScanReference
.type NesActorScanReference,@function
/* Y addresses the existing zero-page cache. All dispatched game routines
 * preserve Y, r16 (slot), r17 (potion); linked-list reads stay authoritative. */
NesActorScanReference:
    push r16
    push r17
    push r28
    push r29
    ldi r28,lo8(s240_cache+NES_CACHE_ZERO)
    ldi r29,hi8(s240_cache+NES_CACHE_ZERO)
    ldd r17,Y+4
    andi r17,64
    breq 1f
    ldd r24,Y+1
    ori r24,32
    std Y+1,r24
1:  ldd r24,Y+46
    tst r24
    breq .Lreference_scan_begin
    ldd r16,Y+29
    rjmp .Lreference_scan_slot
.Lreference_scan_begin:
    ldd r24,Y+56
    subi r24,-12
    lsr r24
    lsr r24
    lsr r24
    std Y+45,r24
    ldi r24,15
    std Y+46,r24
.Lreference_scan_head:
    ldd r24,Y+45
    ldi r25,1
    call NesReadSlow
    mov r16,r24
.Lreference_scan_slot:
    cpi r16,128
    brlo 1f
    rjmp .Lreference_scan_column
1:
    std Y+29,r16
    std Y+27,r16
    cpi r16,2
    brsh 1f
    rjmp .Lreference_scan_next
1:
    mov r24,r16
    ldi r25,5
    call NesReadSlow
    ldd r18,Y+9
    sub r24,r18
    brsh .Lreference_scan_range
    tst r17
    breq .Lreference_scan_range
    subi r24,16
.Lreference_scan_range:
    tst r17
    breq 2f
    cpi r24,8
    brlo .Lreference_scan_next
    cpi r24,105
    rjmp 3f
2:  cpi r24,2
    brlo .Lreference_scan_next
    cpi r24,112
3:  brsh .Lreference_scan_next
    ldd r24,Y+22
    ldd r25,Y+23
    sub r24,r25
    andi r24,15
    cpi r24,3
    brlo 1f
    rjmp .Lreference_scan_done
1:
    tst r17
    breq .Lreference_scan_timer
    rcall .Lreference_scan_link
    std Y+29,r24
    ldi r24,2
    rjmp .Lreference_scan_call
.Lreference_scan_timer:
    mov r24,r16
    ldi r25,6
    call NesReadSlow
    tst r24
    brne .Lreference_scan_next
    mov r24,r16
    ldi r25,4
    call NesReadSlow
    cpi r24,75
    brne 1f
    std Y+41,r1
    rjmp .Lreference_scan_after
1:  cpi r24,72
    brne 1f
    mov r24,r16
    call DragonTail
    rjmp .Lreference_scan_after
1:  cpi r24,3
    breq .Lreference_scan_actor
    subi r24,18
    cpi r24,10
    brlo .Lreference_scan_actor
    cpi r24,28
    brsh .Lreference_scan_after
    ldd r24,Y+13
    sbrc r24,7
    rjmp .Lreference_scan_after
    ldi r24,1
    rjmp .Lreference_scan_call
.Lreference_scan_actor:
    clr r24
.Lreference_scan_call:
    mov r22,r16
    call NativeActor
.Lreference_scan_after:
    ldd r16,Y+29
    tst r17
    breq .Lreference_scan_next
    rjmp .Lreference_scan_slot
.Lreference_scan_next:
    rcall .Lreference_scan_link
    mov r16,r24
    sbrs r16,7
    rjmp .Lreference_scan_slot
.Lreference_scan_column:
    ldd r24,Y+45
    inc r24
    andi r24,31
    std Y+45,r24
    ldd r24,Y+46
    dec r24
    std Y+46,r24
    breq 1f
    rjmp .Lreference_scan_head
1:
    tst r17
    breq .Lreference_scan_done
    ldd r24,Y+1
    andi r24,223
    std Y+1,r24
    ldd r24,Y+4
    andi r24,176
    std Y+4,r24
.Lreference_scan_done:
    tst r17
    breq 1f
    std Y+57,r1
1:  pop r29
    pop r28
    pop r17
    pop r16
    ret
.Lreference_scan_link:
    mov r24,r16
    clr r25
    subi r24,lo8(-0x380)
    sbci r25,hi8(-0x380)
    jmp NesReadSlow
.size NesActorScanReference,.-NesActorScanReference
#endif
