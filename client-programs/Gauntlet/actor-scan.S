#include "nes-cache.h"
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.NesActorScan,"ax",@progbits
.global NesActorScan
.type NesActorScan,@function
/* Y addresses the existing zero-page cache. All dispatched game routines
 * preserve Y, r16 (slot), r17 (potion); linked-list reads stay authoritative. */
NesActorScan:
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
    breq .Lscan_begin
    ldd r16,Y+29
    rjmp .Lscan_slot
.Lscan_begin:
    ldd r24,Y+56
    subi r24,-12
    lsr r24
    lsr r24
    lsr r24
    std Y+45,r24
    ldi r24,15
    std Y+46,r24
.Lscan_head:
    ldd r24,Y+45
    ldi r25,1
    call NesReadSlow
    mov r16,r24
.Lscan_slot:
    cpi r16,128
    brlo 1f
    rjmp .Lscan_column
1:
    std Y+29,r16
    std Y+27,r16
    cpi r16,2
    brsh 1f
    rjmp .Lscan_next
1:
    ldi r25,4
    rcall .Lscan_read
    ldd r18,Y+9
    sub r24,r18
    brsh .Lscan_range
    tst r17
    breq .Lscan_range
    subi r24,16
.Lscan_range:
    tst r17
    breq 2f
    cpi r24,8
    brlo .Lscan_next
    cpi r24,105
    rjmp 3f
2:  cpi r24,2
    brlo .Lscan_next
    cpi r24,112
3:  brsh .Lscan_next
    ldd r24,Y+22
    ldd r25,Y+23
    sub r24,r25
    andi r24,15
    cpi r24,3
    brlo 1f
    rjmp .Lscan_done
1:
    tst r17
    breq .Lscan_timer
    rcall .Lscan_link
    std Y+29,r24
    ldi r24,2
    rjmp .Lscan_call
.Lscan_timer:
    ldi r25,6
    rcall .Lscan_read
    tst r24
    brne .Lscan_next
    mov r24,r16
    ldi r25,4
    call NesReadSlow
    cpi r24,75
    brne 1f
    std Y+41,r1
    rjmp .Lscan_after
1:  cpi r24,72
    brne 1f
    mov r24,r16
    call DragonTail
    rjmp .Lscan_after
1:  cpi r24,3
    breq .Lscan_actor
    subi r24,18
    cpi r24,10
    brlo .Lscan_actor
    cpi r24,28
    brsh .Lscan_after
    ldd r24,Y+13
    sbrc r24,7
    rjmp .Lscan_after
    ldi r24,1
    rjmp .Lscan_call
.Lscan_actor:
    clr r24
.Lscan_call:
    mov r22,r16
    call NativeActor
.Lscan_after:
    ldd r16,Y+29
    tst r17
    breq .Lscan_next
    rjmp .Lscan_slot
.Lscan_next:
    rcall .Lscan_link
    mov r16,r24
    sbrs r16,7
    rjmp .Lscan_slot
.Lscan_column:
    ldd r24,Y+45
    inc r24
    andi r24,31
    std Y+45,r24
    ldd r24,Y+46
    dec r24
    std Y+46,r24
    breq 1f
    rjmp .Lscan_head
1:
    tst r17
    breq .Lscan_done
    ldd r24,Y+1
    andi r24,223
    std Y+1,r24
    ldd r24,Y+4
    andi r24,176
    std Y+4,r24
.Lscan_done:
    tst r17
    breq 1f
    std Y+57,r1
1:  pop r29
    pop r28
    pop r17
    pop r16
    ret
.Lscan_link:
    /* A dispatched handler may replace the cursor with a sentinel. Keep
     * the general mapping for those values, including SPI kind aliases. */
    sbrc r16,7
    rjmp .Lscan_link_general
    clr r25
    rjmp .Lscan_read
.Lscan_link_general:
    mov r24,r16
    clr r25
    subi r24,lo8(-0x380)
    sbci r25,hi8(-0x380)
    jmp NesReadSlow
/* Read slot r16 below128, band page r25 (0=link,4=Y,6=timer).
 * All these bands are loaded before actor logic;
 * actor handlers update the same authoritative cache in place. */
.Lscan_read:
    mov r30,r16
    andi r30,63
    mov r31,r25
    sbrc r16,6
    inc r31
    subi r30,lo8(-(s240_cache+NES_CACHE_LINKS))
    sbci r31,hi8(-(s240_cache+NES_CACHE_LINKS))
    ld r24,Z
    ret
.size NesActorScan,.-NesActorScan
#endif
