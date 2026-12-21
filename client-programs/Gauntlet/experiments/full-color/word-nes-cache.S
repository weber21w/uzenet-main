/* Native cache and DAC pages share eight SRAM bands. Game-only byte16 records
 * the highest physical LUT page touched since native writeback. Current live
 * pages supplement that mark; retired epochs mark before reset. Standalone
 * contexts retain the original full-load behavior. */
.section .text.NesCache,"ax",@progbits
.global NesCache
.type NesCache,@function
NesCache:
    cpi r24,2
    brne .Lword_cache_normal
#if FC_WORD_GAME
    lds r18,nes_cache_prefix
    tst r18
    brne .Lword_cache_full
    ldi r24,lo8(hero_background)
    ldi r25,hi8(hero_background)
    call FullColorWordCacheMark
    ldi r24,3
    jmp NativeNesCache
.Lword_cache_full:
#endif
    ldi r24,1
.Lword_cache_normal:
#if FC_WORD_GAME
    sts hero_background+16,r1
#endif
    jmp NativeNesCache
.size NesCache,.-NesCache

#if FC_WORD_GAME
/* Context r25:r24. Logical0..3 do not overlap cache; logical4..11 correspond
 * to physical6..13. Never lower a prior mark, and preserve r0 (native mode). */
.section .text.FullColorWordCacheMark,"ax",@progbits
.global FullColorWordCacheMark
.type FullColorWordCacheMark,@function
FullColorWordCacheMark:
    movw r30,r24
    ldd r18,Z+11
    ldd r24,Z+4
    ldd r25,Z+5
    or r24,r25
    breq .Lword_mark_static
    /* The last dynamic page borrows native bytes only when its end exceeds136.
     * Earlier pages are full; unallocated colors are written before use. */
    cpi r18,4
    brlo .Lword_mark_done
    ldd r24,Z+8
    ldd r25,Z+9
    tst r25
    brne .Lword_mark_page
    cpi r24,137
    brsh .Lword_mark_page
    dec r18
    rjmp .Lword_mark_page
.Lword_mark_static:
    ldd r18,Z+10
    tst r18
    breq .Lword_mark_done
    dec r18
.Lword_mark_page:
    cpi r18,4
    brlo .Lword_mark_done
    subi r18,-2
    cpi r18,14
    brlo 1f
    ldi r18,13
1:  lds r19,hero_background+16
    cp r19,r18
    brsh .Lword_mark_done
    sts hero_background+16,r18
.Lword_mark_done:
    ret
.size FullColorWordCacheMark,.-FullColorWordCacheMark

/* Internal NativeNesCache mode3. Source SPI r25:r24, destination r23:r22
 * (first page6/10/12). Dirty bands are contiguous, so reload two, one or zero.
 * Raw transfers and this helper preserve r0; no saved-register frame. */
.section .text.FullColorWordCachePair,"ax",@progbits
.global FullColorWordCachePair
.type FullColorWordCachePair,@function
FullColorWordCachePair:
    lds r18,hero_background+16
    cp r18,r23
    brlo .Lword_pair_clean
    cpse r18,r23
    jmp NesCachePair
    movw r30,r24
    movw r20,r22
    movw r22,r30
    ldi r24,1
    ldi r18,64
    clr r19
    jmp SpiRamReadInto
.Lword_pair_clean:
    ret
.size FullColorWordCachePair,.-FullColorWordCachePair
#endif
