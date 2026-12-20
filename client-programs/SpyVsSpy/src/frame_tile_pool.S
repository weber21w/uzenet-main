/* Reserve every RAM tile referenced by the live map, plus the background
 * prefix. New composite tiles may be written directly only into unused slots.
 * Pool bitmap lives in the last8 bytes of the committed416-byte work area.
 */
#include "mode13_config.h"
#define POOL (SPY_M13_ZP+408)
#define RETIRED (SPY_M13_ZP+320)
.section .bss
spy_frame_deferred_tiles: .skip 8
.section .text.spy_frame_pool,"ax",@progbits
.global spy_frame_pool_begin,spy_frame_pool_allocate
spy_frame_pool_begin:
    ldi r26,lo8(spy_frame_deferred_tiles)
    ldi r27,hi8(spy_frame_deferred_tiles)
    .rept 8
    st X+,r1
    .endr
    ldi r26,lo8(POOL)
    ldi r27,hi8(POOL)
    .rept 8
    st X+,r1
    .endr
    clr r20
.Lprefix:
    lds r18,spy_m13_bg_count
    cp r20,r18
    brsh .Lmap
    rcall .Lmark
    inc r20
    rjmp .Lprefix
.Lmap:
    ldi r28,lo8(vram)
    ldi r29,hi8(vram)
    ldi r24,lo8(33*(SPY_FRAME_HEIGHT/8))
    ldi r25,hi8(33*(SPY_FRAME_HEIGHT/8))
.Lmap_byte:
    ld r20,Y+
    cpi r20,64
    brsh .Lnext
    rcall .Lmark
.Lnext:
    sbiw r24,1
    brne .Lmap_byte
    ret
.Lpointer:
    mov r18,r20
    lsr r18
    lsr r18
    lsr r18
    ldi r26,lo8(POOL)
    ldi r27,hi8(POOL)
    add r26,r18
    adc r27,r1
    mov r18,r20
    andi r18,7
    ldi r19,1
.Lbit:
    tst r18
    breq .Lpointed
    lsl r19
    dec r18
    rjmp .Lbit
.Lpointed:
    ret
.Lmark:
    rcall .Lpointer
    ld r21,X
    or r21,r19
    st X,r21
    ret
spy_frame_pool_allocate:
#if SPY_FRAME_HEIGHT == 192
    /* Scan eight bitmap bytes, not up to64 individual pointer lookups. */
    ldi r26,lo8(POOL)
    ldi r27,hi8(POOL)
    clr r20
.Lpool_byte:
    ld r21,X
    cpi r21,255
    brne .Lpool_find_bit
    adiw r26,1
    subi r20,lo8(-8)
    cpi r20,64
    brlo .Lpool_byte
    rjmp .Lfull
.Lpool_find_bit:
    ldi r18,1
.Lpool_bit:
    mov r19,r21
    and r19,r18
    breq .Lpool_found
    lsl r18
    inc r20
    rjmp .Lpool_bit
.Lpool_found:
    or r21,r18
    st X,r21
    mov r24,r20
    ret
#else
    lds r20,spy_m13_bg_count
.Lfind:
    cpi r20,64
    brsh .Lfull
    rcall .Lpointer
    ld r21,X
    mov r18,r21
    and r18,r19
    breq .Lfree
    inc r20
    rjmp .Lfind
.Lfree:
    or r21,r19
    st X,r21
    mov r24,r20
    ret
#endif
.Lfull:
    ldi r24,255
    ret

#if SPY_FRAME_HEIGHT == 192
.global spy_frame_retired_begin,spy_frame_retire_tile,spy_frame_retired_allocate
spy_frame_retired_begin:
    /* Damage/admission scratch no longer needs WORK320..327 after its pass. */
    ldi r26,lo8(RETIRED)
    ldi r27,hi8(RETIRED)
    .rept 8
    st X+,r1
    .endr
    ret
/* An old private tile whose new map reference changes can later hold a
 * deferred composite. Never write it directly: it still feeds scanout until
 * publication. Preserve r20, the replacement map ID. */
spy_frame_retire_tile:
    cpi r24,64
    brsh .Lretire_done
    lds r18,spy_m13_bg_count
    cp r24,r18
    brlo .Lretire_done
    push r20
    mov r20,r24
    rcall .Lpointer
    subi r26,lo8(POOL-RETIRED)
    sbci r27,hi8(POOL-RETIRED)
    ld r21,X
    or r21,r19
    st X,r21
    pop r20
.Lretire_done:
    ret
spy_frame_retired_allocate:
    ldi r26,lo8(RETIRED)
    ldi r27,hi8(RETIRED)
    clr r20
.Lretired_byte:
    ld r21,X
    tst r21
    brne .Lretired_find_bit
    adiw r26,1
    subi r20,lo8(-8)
    cpi r20,64
    brlo .Lretired_byte
    rjmp .Lfull
.Lretired_find_bit:
    ldi r18,1
.Lretired_bit:
    mov r19,r21
    and r19,r18
    brne .Lretired_found
    lsl r18
    inc r20
    rjmp .Lretired_bit
.Lretired_found:
    com r18
    and r21,r18
    st X,r21
    mov r24,r20
    ret
#endif

/* Composite RAM tiles are allocated once per map cell, never aliased between
 * cells. Only the background prefix is shared. A changed cell can therefore
 * retain its own physical composite ID: stage bytes now, copy during blank.
 * r24=private old tile ID; encoded32 bytes at WORK+256. */
.section .text.spy_frame_defer_tile,"ax",@progbits
.global spy_frame_defer_tile,spy_frame_commit_tiles,spy_frame_deferred_tile
spy_frame_defer_tile:
    mov r20,r24
    rcall .Lpointer
    subi r26,lo8(POOL)
    sbci r27,hi8(POOL)
    ldi r18,lo8(spy_frame_deferred_tiles)
    add r26,r18
    ldi r18,hi8(spy_frame_deferred_tiles)
    adc r27,r18
    ld r18,X
    or r18,r19
    st X,r18
    ldi r18,32
    mul r20,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-SPY_M13_STAGE)
    sbci r23,hi8(-SPY_M13_STAGE)
    ldi r24,1
    ldi r20,lo8(SPY_M13_ZP+256)
    ldi r21,hi8(SPY_M13_ZP+256)
    clr r19
    call SpiRamWriteFrom
spy_frame_deferred_tile:
    ret
spy_frame_commit_tiles:
    push r16
    clr r16
.Ldeferred_next:
    mov r20,r16
    rcall .Lpointer
    subi r26,lo8(POOL)
    sbci r27,hi8(POOL)
    ldi r18,lo8(spy_frame_deferred_tiles)
    add r26,r18
    ldi r18,hi8(spy_frame_deferred_tiles)
    adc r27,r18
    ld r18,X
    and r18,r19
    breq .Ldeferred_skip
    ldi r18,32
    mul r16,r18
    movw r22,r0
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    add r20,r0
    adc r21,r1
    clr r1
    subi r22,lo8(-SPY_M13_STAGE)
    sbci r23,hi8(-SPY_M13_STAGE)
    ldi r24,1
    clr r19
    call SpiRamReadInto
.Ldeferred_skip:
    inc r16
    cpi r16,64
    brlo .Ldeferred_next
    pop r16
    ret
