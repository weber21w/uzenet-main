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
.section .data.nes_cache_low_prefix,"aw",@progbits
.global nes_cache_low_prefix
.type nes_cache_low_prefix,@object
.size nes_cache_low_prefix,1
nes_cache_low_prefix: .byte 64
.section .bss.nes_cache_live,"aw",@nobits
.global nes_cache_live
.type nes_cache_live,@object
.size nes_cache_live,1
nes_cache_live: .skip 1
.section .bss.nes_lob_dirty,"aw",@nobits
.global nes_lob_dirty
.type nes_lob_dirty,@object
.size nes_lob_dirty,1
nes_lob_dirty: .skip 1
/* Bitmask (bits 0..5) of potentially active flat enemy fireballs (120160).
 * Conservative 0x3f on boot/ResetSpriteCache; cleared in MonstersInit and
 * maintained exactly by EnemyShot and FireballPut. */
.section .data.fireball_active_mask,"aw",@progbits
.global fireball_active_mask
.type fireball_active_mask,@object
.size fireball_active_mask,1
fireball_active_mask: .byte 0x3f
/* Per-band (0..63, 64..127) upper bound on nonzero actor timers and dirty
 * writeback bounds [lo..hi) so ActorTimers and NesCache(0) skip empty/clean
 * timer ranges while keeping SPI RAM $600..$67f bit-for-bit identical. */
.section .data.timers_bounds,"aw",@progbits
.global timers_max0,timers_max1,timers_lo0,timers_hi0,timers_lo1,timers_hi1
timers_max0: .byte 64
timers_max1: .byte 64
timers_lo0:  .byte 64
timers_hi0:  .byte 0
timers_lo1:  .byte 64
timers_hi1:  .byte 0
#endif
/* Raw SPI bulk transfers and NesCachePair preserve r0. Bulk transfers also
 * preserve their address and source/destination arguments. Keep the mode in
 * r0 and advance those arguments instead of saving C registers/reloading. */
.section .text.NesCache,"ax",@progbits
.global NesCache
.type NesCache,@function
NesCache:
    mov r0,r24
#if !GAUNTLET_TAS_COMPAT
    tst r24
    brne 1f
    rjmp .Lcache_writeback_all
1:  cpi r24,2
    brne .Lcache_load_full_headers
    lds r19,nes_cache_prefix
    tst r19
    brne 2f
    /* All upper bands (ZERO/HEADS/LINKS/Y/TIMERS at offset 96..159) are
     * completely intact when sprite_count <= 24: skip all upper SPI reads! */
    rjmp .Lcache_load_low_only
2:  cpi r19,64
    brsh .Lcache_load_full_headers
    /* Partial upper-band reload for 25..39 sprite cells (4P): only reload the
     * overwritten prefix of ZERO (+0..7, +8..47, +48..55) and HEADS (+0..31). */
    ldi r22,lo8(NES_CACHE_SPI_BASE)
    ldi r23,hi8(NES_CACHE_SPI_BASE)
    ldi r20,lo8(s240_cache+NES_CACHE_ZERO)
    ldi r21,hi8(s240_cache+NES_CACHE_ZERO)
    mov r18,r19
    cpi r18,8
    brlo 3f
    ldi r18,8
3:  clr r19
    rcall .Lcache_transfer
    lds r19,nes_cache_prefix
    subi r19,8
    brcs .Lcache_partial_heads
    breq .Lcache_partial_heads
    mov r18,r19
    cpi r18,40
    brlo 4f
    ldi r18,40
4:  subi r22,lo8(-0x60)
    sbci r23,hi8(-0x60)
    subi r20,-8
    sbci r21,-1
    clr r19
    rcall .Lcache_transfer
    lds r19,nes_cache_prefix
    subi r19,48
    brcs .Lcache_partial_heads
    breq .Lcache_partial_heads
    mov r18,r19
    cpi r18,8
    brlo 5f
    ldi r18,8
5:  subi r22,lo8(-0x60)
    sbci r23,hi8(-0x60)
    subi r20,-40
    sbci r21,-1
    clr r19
    rcall .Lcache_transfer
.Lcache_partial_heads:
    ldi r22,lo8(NES_CACHE_SPI_BASE+0x100)
    ldi r23,hi8(NES_CACHE_SPI_BASE+0x100)
    ldi r20,lo8(s240_cache+NES_CACHE_HEADS)
    ldi r21,hi8(s240_cache+NES_CACHE_HEADS)
    lds r18,nes_cache_prefix
    cpi r18,32
    brlo 6f
    ldi r18,32
6:  clr r19
    rcall .Lcache_transfer
    rjmp .Lcache_load_pairs
.Lcache_load_full_headers:
    ldi r18,64
    sts timers_max0,r18
    sts timers_max1,r18
    sts timers_lo0,r18
    sts timers_hi0,r1
    sts timers_lo1,r18
    sts timers_hi1,r1
#endif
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
#if GAUNTLET_TAS_COMPAT
    tst r0
    breq .Lcache_timers
#endif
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
.Lcache_load_pairs:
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
.Lcache_load_low_only:
    ldi r24,lo8(NES_CACHE_SPI_BASE+0x400)
    ldi r25,hi8(NES_CACHE_SPI_BASE+0x400)
    ldi r22,lo8(s240_cache+NES_CACHE_KINDS)
    ldi r23,hi8(s240_cache+NES_CACHE_KINDS)
    mov r20,r0
    rcall .Lcache_pair_low
    ldi r18,64
    mov r19,r0
    cpi r19,2
    brne .Lcache_lob_read
    lds r18,nes_cache_low_prefix
    tst r18
    breq .Lcache_lob_done
    cpi r18,64
    brlo .Lcache_lob_read
    ldi r18,64
.Lcache_lob_read:
    ldi r24,hh8(NES_CACHE_SPI_BASE)
    ldi r22,lo8(NES_CACHE_SPI_BASE+0x1f)
    ldi r23,hi8(NES_CACHE_SPI_BASE+0x1f)
    ldi r20,lo8(s240_cache+NES_CACHE_LOB)
    ldi r21,hi8(s240_cache+NES_CACHE_LOB)
    clr r19
    call SpiRamReadInto
.Lcache_lob_done:
    ldi r24,1
    sts nes_cache_live,r24
    sts nes_lob_dirty,r1
#endif
    rjmp .Lcache_timers
#if !GAUNTLET_TAS_COMPAT
.Lcache_writeback_all:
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
    sts nes_cache_live,r1
    lds r18,nes_lob_dirty
    tst r18
    breq .Lcache_timers
    ldi r24,hh8(NES_CACHE_SPI_BASE)
    ldi r22,lo8(NES_CACHE_SPI_BASE+0x1f)
    ldi r23,hi8(NES_CACHE_SPI_BASE+0x1f)
    ldi r20,lo8(s240_cache+NES_CACHE_LOB)
    ldi r21,hi8(s240_cache+NES_CACHE_LOB)
    ldi r18,64
    clr r19
    call SpiRamWriteFrom
    sts nes_lob_dirty,r1
#endif
.Lcache_timers:
#if GAUNTLET_TAS_COMPAT
    ldi r24,lo8(NES_CACHE_SPI_BASE+0x600)
    ldi r25,hi8(NES_CACHE_SPI_BASE+0x600)
    ldi r22,lo8(s240_cache+NES_CACHE_TIMERS)
    ldi r23,hi8(s240_cache+NES_CACHE_TIMERS)
    mov r20,r0
    jmp NesCachePair
#else
    tst r0
    brne .Lcache_timers_load
    /* Mode 0 writeback: write only the modified [lo..hi) slice of each band. */
    lds r25,timers_lo0
    lds r18,timers_hi0
    cp r25,r18
    brsh .Lcache_timers_wb1
    sub r18,r25
    clr r19
    ldi r22,lo8(NES_CACHE_SPI_BASE+0x600)
    ldi r23,hi8(NES_CACHE_SPI_BASE+0x600)
    add r22,r25
    adc r23,r1
    ldi r20,lo8(s240_cache+NES_CACHE_TIMERS)
    ldi r21,hi8(s240_cache+NES_CACHE_TIMERS)
    add r20,r25
    ldi r24,hh8(NES_CACHE_SPI_BASE)
    call SpiRamWriteFrom
    ldi r24,64
    sts timers_lo0,r24
    sts timers_hi0,r1
.Lcache_timers_wb1:
    lds r25,timers_lo1
    lds r18,timers_hi1
    cp r25,r18
    brsh .Lcache_timers_done
    sub r18,r25
    clr r19
    ldi r22,lo8(NES_CACHE_SPI_BASE+0x640)
    ldi r23,hi8(NES_CACHE_SPI_BASE+0x640)
    add r22,r25
    adc r23,r1
    ldi r20,lo8(s240_cache+NES_CACHE_TIMERS+256)
    ldi r21,hi8(s240_cache+NES_CACHE_TIMERS+256)
    add r20,r25
    ldi r24,hh8(NES_CACHE_SPI_BASE)
    call SpiRamWriteFrom
    ldi r24,64
    sts timers_lo1,r24
    sts timers_hi1,r1
    rjmp .Lcache_timers_done
.Lcache_timers_load:
    ldi r24,lo8(NES_CACHE_SPI_BASE+0x600)
    ldi r25,hi8(NES_CACHE_SPI_BASE+0x600)
    ldi r22,lo8(s240_cache+NES_CACHE_TIMERS)
    ldi r23,hi8(s240_cache+NES_CACHE_TIMERS)
    mov r20,r0
    rcall .Lcache_pair
.Lcache_timers_done:
    sts nes_cache_prefix,r1
    sts nes_cache_low_prefix,r1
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
    lds r18,nes_cache_prefix
    rjmp .Lcache_pair_prefixed
.Lcache_pair_low:
    lds r18,nes_cache_low_prefix
.Lcache_pair_prefixed:
    cpi r20,2
    brne .Lcache_full_pair
    cpi r18,52
    brsh .Lcache_full_pair
    tst r18
    breq .Lcache_prefix_done
    movw r30,r24
    movw r20,r22
    movw r22,r30
    ldi r24,1
    clr r19
    push r18
    call SpiRamReadInto
    pop r18
    subi r22,lo8(-64)
    sbci r23,hi8(-64)
    inc r21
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
#if GAUNTLET_TAS_COMPAT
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
#else
    rcall .Lcache_address
    ld r24,Z
    ret
#endif
.size NesReadSlow,.-NesReadSlow

.global NesWriteSlow
.type NesWriteSlow,@function
NesWriteSlow:
#if GAUNTLET_TAS_COMPAT
    cpi r25,4
    brne .Lwrite_cache
    sbrs r24,7
    rjmp .Lwrite_spi
.Lwrite_cache:
#endif
    rcall .Lcache_address
    ld r18,Z
    cp r18,r22
    breq .Lwrite_done
    st Z,r22
    tst r25
    breq .Lwrite_done
    cpi r25,6
#if GAUNTLET_TAS_COMPAT
    brsh .Lwrite_done
#else
    brlo .Lwrite_spi
    brne .Lwrite_done
    mov r18,r24
    mov r20,r22
.global TimerMarkDirty
TimerMarkDirty:
    /* Mark timer slot r18 (0..127) dirty with new value r20; preserves r19. */
    mov r30,r18
    andi r30,63
    mov r31,r30
    inc r31
    sbrc r18,6
    rjmp .Lwrite_timer_b1
    lds r18,timers_lo0
    cp r30,r18
    brsh 1f
    sts timers_lo0,r30
1:  lds r18,timers_hi0
    cp r18,r31
    brsh 2f
    sts timers_hi0,r31
2:  tst r20
    breq .Lwrite_done
    lds r18,timers_max0
    cp r18,r31
    brsh .Lwrite_done
    sts timers_max0,r31
    ret
.Lwrite_timer_b1:
    lds r18,timers_lo1
    cp r30,r18
    brsh 3f
    sts timers_lo1,r30
3:  lds r18,timers_hi1
    cp r18,r31
    brsh 4f
    sts timers_hi1,r31
4:  tst r20
    breq .Lwrite_done
    lds r18,timers_max1
    cp r18,r31
    brsh .Lwrite_done
    sts timers_max1,r31
    ret
#endif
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
#if !GAUNTLET_TAS_COMPAT
    cpi r25,4
    breq .Lcache_low_band
#endif
    lsl r31
    subi r31,6
    sbrc r24,6
    inc r31
    andi r30,63
    rjmp .Lcache_base
#if !GAUNTLET_TAS_COMPAT
.Lcache_low_band:
    ldi r31,4
    sbrc r24,6
    inc r31
    andi r30,63
    subi r30,lo8(-(s240_cache+NES_CACHE_LOW))
    sbci r31,hi8(-(s240_cache+NES_CACHE_LOW))
    ret
#endif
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

