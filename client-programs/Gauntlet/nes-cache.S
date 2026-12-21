#include "nes-cache.h"
#if !GAUNTLET_TAS_COMPAT
/* Number of bytes overwritten in each 64-byte actor band, starting at
 * row offset 40. 64 also marks unknown ownership after modal/asset work.
 * A completed full transfer/writeback makes the suffix reusable. */
.section .data.nes_cache_prefix,"aw",@progbits
.global nes_cache_prefix
.type nes_cache_prefix,@object
.size nes_cache_prefix,1
nes_cache_prefix: .byte 64
#endif
/* Raw SPI bulk transfers and NesCachePair preserve r0. Bulk transfers also
 * preserve their address and source/destination arguments. Keep the mode in
 * r0 and advance those arguments instead of saving C registers/reloading. */
.section .text.NesCache,"ax",@progbits
.global NesCache
.type NesCache,@function
NesCache:
    mov r0,r24
    ldi r22,lo8(NES_CACHE_SPI_BASE)
    ldi r23,hi8(NES_CACHE_SPI_BASE)
    ldi r20,lo8(s240_cache+NES_CACHE_ZERO)
    ldi r21,hi8(s240_cache+NES_CACHE_ZERO)
    ldi r18,8
    ldi r19,0
    rcall .Lcache_transfer
    subi r22,lo8(-0x60)
    sbci r23,hi8(-0x60)
    subi r20,-8
    sbci r21,-1
    ldi r18,40
    ldi r19,0
    rcall .Lcache_transfer
    tst r0
    breq .Lcache_timers
    subi r22,lo8(-0x60)
    sbci r23,hi8(-0x60)
    subi r20,-40
    sbci r21,-1
    ldi r18,8
    ldi r19,0
    rcall .Lcache_transfer
    subi r22,lo8(-0x40)
    sbci r23,hi8(-0x40)
    ldi r20,lo8(s240_cache+NES_CACHE_HEADS)
    ldi r21,hi8(s240_cache+NES_CACHE_HEADS)
    ldi r18,32
    ldi r19,0
    rcall .Lcache_transfer
    ldi r24,lo8(NES_CACHE_SPI_BASE+0x380)
    ldi r25,hi8(NES_CACHE_SPI_BASE+0x380)
    ldi r22,lo8(s240_cache+NES_CACHE_LINKS)
    ldi r23,hi8(s240_cache+NES_CACHE_LINKS)
#if GAUNTLET_TAS_COMPAT
    ldi r20,1
    call NesCachePair
#else
    mov r20,r0
    rcall .Lcache_pair
#endif
    ldi r24,lo8(NES_CACHE_SPI_BASE+0x500)
    ldi r25,hi8(NES_CACHE_SPI_BASE+0x500)
    ldi r22,lo8(s240_cache+NES_CACHE_Y)
    ldi r23,hi8(s240_cache+NES_CACHE_Y)
#if GAUNTLET_TAS_COMPAT
    ldi r20,1
    call NesCachePair
#else
    mov r20,r0
    rcall .Lcache_pair
#endif
.Lcache_timers:
    ldi r24,lo8(NES_CACHE_SPI_BASE+0x600)
    ldi r25,hi8(NES_CACHE_SPI_BASE+0x600)
    ldi r22,lo8(s240_cache+NES_CACHE_TIMERS)
    ldi r23,hi8(s240_cache+NES_CACHE_TIMERS)
    mov r20,r0
#if GAUNTLET_TAS_COMPAT
    jmp NesCachePair
#else
    rcall .Lcache_pair
    sts nes_cache_prefix,r1
    ret
#endif
.Lcache_transfer:
    ldi r24,hh8(NES_CACHE_SPI_BASE)
    tst r0
    breq .Lcache_transfer_write
#if GAUNTLET_COLOR_WORDS && FC_WORD_GAME
    /* Header pages8/9 also retain native bytes when no DAC words touched
     * their borrowed bands. Mode3 alone permits reuse; mode1 stays full. */
    mov r25,r0
    cpi r25,3
    brne .Lcache_transfer_read
    lds r25,hero_background+16
    cp r25,r21
    brlo .Lcache_transfer_clean
.Lcache_transfer_read:
#endif
    jmp SpiRamReadInto
#if GAUNTLET_COLOR_WORDS && FC_WORD_GAME
.Lcache_transfer_clean:
    ret
#endif
.Lcache_transfer_write:
    jmp SpiRamWriteFrom
.size NesCache,.-NesCache

#if !GAUNTLET_TAS_COMPAT
/* Mode 2 is the regular frame load. The two 64-byte bands are persistent
 * outside the prior sprite-cell prefix. Modes 0/1 retain full transfers.
 * Raw bulk reads preserve r0, r20:r23 and Z; no extra saved registers. */
.Lcache_pair:
#if GAUNTLET_COLOR_WORDS && FC_WORD_GAME
    cpi r20,3
    breq .Lcache_word_pair
    jmp NesCachePair
.Lcache_word_pair:
    jmp FullColorWordCachePair
#else
    cpi r20,2
    brne .Lcache_full_pair
    lds r18,nes_cache_prefix
    cpi r18,64
    brsh .Lcache_full_pair
    tst r18
    breq .Lcache_prefix_done
    movw r30,r24
    movw r20,r22
    movw r22,r30
    ldi r24,1
    clr r19
    call SpiRamReadInto
    subi r22,lo8(-64)
    sbci r23,hi8(-64)
    inc r21
    lds r18,nes_cache_prefix
    ldi r24,1
    clr r19
    jmp SpiRamReadInto
.Lcache_prefix_done:
    ret
.Lcache_full_pair:
#if GAUNTLET_COLOR_WORDS
    /* The separate color renderer may place the shared transfer helper
     * beyond RJMP range. The normal cartridge keeps its existing encoding. */
    jmp NesCachePair
#else
    rjmp NesCachePair
#endif
#endif
#endif

/* Foreground cache access only. No raster timing or interrupt state changes.
 * AVR ABI: address r25:r24, write value r22; read result r24.
 * Kind bytes ($400..$47f) live only in SPI. Other cached writes are mirrored
 * to SPI for $100..$5ff, and unchanged cached values do not issue a write. */
.section .text.NesCacheAccess,"ax",@progbits
.global NesReadSlow
.type NesReadSlow,@function
NesReadSlow:
    cpi r25,4
    brne .Lread_cache
    sbrs r24,7
    rjmp .Lread_spi
.Lread_cache:
    rcall .Lcache_address
    ld r24,Z
    ret
.Lread_spi:
    movw r22,r24
    subi r22,lo8(-NES_CACHE_SPI_BASE)
    sbci r23,hi8(-NES_CACHE_SPI_BASE)
    ldi r24,hh8(NES_CACHE_SPI_BASE)
    jmp SpiRamReadU8
.size NesReadSlow,.-NesReadSlow

.global NesWriteSlow
.type NesWriteSlow,@function
NesWriteSlow:
    cpi r25,4
    brne .Lwrite_cache
    sbrs r24,7
    rjmp .Lwrite_spi
.Lwrite_cache:
    rcall .Lcache_address
    ld r18,Z
    cp r18,r22
    breq .Lwrite_done
    st Z,r22
    tst r25
    breq .Lwrite_done
    cpi r25,6
    brsh .Lwrite_done
.Lwrite_spi:
    mov r20,r22
    movw r22,r24
    subi r22,lo8(-NES_CACHE_SPI_BASE)
    sbci r23,hi8(-NES_CACHE_SPI_BASE)
    ldi r24,hh8(NES_CACHE_SPI_BASE)
    jmp SpiRamWriteU8
.Lwrite_done:
    ret
.size NesWriteSlow,.-NesWriteSlow

/* Same mapping as NesCached(). Preserve both input arguments so the write
 * path needs no register saves before its optional SPI tail call. */
.Lcache_address:
    movw r30,r24
    tst r25
    breq .Lcache_zero
    cpi r25,1
    brne .Lcache_actor
    cpi r24,32
    brsh .Lcache_actor
    ldi r31,3
    rjmp .Lcache_base
.Lcache_actor:
    lsl r31
    subi r31,6
    sbrc r24,6
    inc r31
    andi r30,63
    rjmp .Lcache_base
.Lcache_zero:
    ldi r31,2
    cpi r24,8
    brlo .Lcache_base
    cpi r24,0xc0
    brlo .Lcache_middle
    subi r30,0xc0-48
    cpi r24,0xdc
    brne .Lcache_base
    ldi r30,57
    rjmp .Lcache_base
.Lcache_middle:
    subi r30,0x60-8
    cpi r24,0x5f
    brne .Lcache_base
    ldi r30,56
.Lcache_base:
    subi r30,lo8(-(s240_cache+NES_CACHE_LINKS))
    sbci r31,hi8(-(s240_cache+NES_CACHE_LINKS))
    ret

