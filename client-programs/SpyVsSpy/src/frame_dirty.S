/* Raster uses no SPI. Foreground transactions may remain selected across a
 * physical field. Only changed source NT writes invalidate the tile scene. */
#include "mode13_config.h"
#ifdef SPY_RAM13
.section .bss
.global spy_room_index_valid,spy_room_index_value
spy_room_index_valid: .skip 1
spy_room_index_value: .skip 1
#ifdef SPY_R13_JOBS
.global spy_frame_attributes_valid
spy_frame_attributes_valid: .skip 1
#endif
#endif
.section .text.__wrap_SpiRamWriteU8,"ax",@progbits
.global __wrap_SpiRamWriteU8
__wrap_SpiRamWriteU8:
#ifdef SPY_RAM13
    /* $057E is the source room-query index. Honor SDK bank aliases too. */
    sbrs r24,0
    rjmp .Lroom_write_done
#ifdef SPY_R13_JOBS
    /* A valid $0120->$23C0 publication survives unrelated sprite updates. */
    cpi r23,1
    breq .Linvalidate_attributes
    cpi r23,0x53
    brne .Lattributes_u8_done
.Linvalidate_attributes:
    sts spy_frame_attributes_valid,r1
.Lattributes_u8_done:
#endif
#ifdef SPY_OAM_PINGPONG
    cpi r23,2
    breq .Loam_write
    cpi r23,3
    brne .Lnot_oam_write
.Loam_write:
    jmp spy_oam_write_u8
.Lnot_oam_write:
#endif
    cpi r23,5
    brne .Lroom_write_done
    cpi r22,0x7e
    brne .Lroom_write_done
    sts spy_room_index_value,r20
    ldi r25,1
    sts spy_room_index_valid,r25
    rjmp .Lm13_write
.Lroom_write_done:
#endif
#if defined(SPY_RAM13) && defined(SPY_R13_JOBS)
    sbrs r24,0                 /* SDK bank aliases select the same cache */
    rjmp .Lm13_write
#else
    cpi r24,1
    brne .Lm13_write
#endif
#if defined(SPY_RAM13) && !defined(SPY_OAM_PINGPONG)
    cpi r23,2
    breq .Loam_u8_invalidate
    cpi r23,3
    brne .Loam_u8_done
    mov r25,r22
    lsr r25
    lsr r25
    inc r25
    push r18
    lds r18,spy_oam_stage_extent
    cp r18,r25
    brsh .Loam_u8_known
    sts spy_oam_stage_extent,r25
.Loam_u8_known:
    pop r18
    rjmp .Lm13_write
.Loam_u8_invalidate:
    sts spy_oam_extent_valid,r1
    rjmp .Lm13_write
.Loam_u8_done:
#endif
    cpi r23,0x50
    brlo .Lm13_write
    cpi r23,0x58
    brsh .Lm13_write
    push r24
    call __real_SpiRamReadU8
    cp r24,r20
#ifdef SPY_R13_JOBS
    mov r25,r24                 /* old source byte; POP restores the bank */
#endif
    pop r24
    brne .Lm13_changed
    clr r25
    ret
.Lm13_changed:
#ifdef SPY_R13_JOBS
    /* Only numeric-to-numeric writes to the six original clock cells may
     * use a map-only job. Any other change dominates with a full rebuild. */
    subi r25,0x30
    cpi r25,10
    brsh .Lm13_full_change
    mov r25,r20
    subi r25,0x30
    cpi r25,10
    brsh .Lm13_full_change
    mov r25,r23
    andi r25,0xfd
    cpi r25,0x50
    brne .Lm13_full_change
    mov r25,r22
    sbrc r23,1
    subi r25,lo8(-0x60)
    subi r25,0x79
    cpi r25,4
    brsh .Lm13_full_change
    cpi r25,1                  /* column26 is the colon, not a digit */
    breq .Lm13_full_change
    ldi r25,2
    lds r18,spy_m13_bg_dirty
    cpi r18,1
    brne .Lm13_mark_change
.Lm13_full_change:
#endif
    ldi r25,1
#ifdef SPY_R13_JOBS
.Lm13_mark_change:
#endif
    sts spy_m13_bg_dirty,r25
.Lm13_write:
    jmp __real_SpiRamWriteU8
.section .text.__wrap_SpiRamWriteFrom,"ax",@progbits
.global __wrap_SpiRamWriteFrom
__wrap_SpiRamWriteFrom:
#ifdef SPY_RAM13
    /* Any burst may be a restore or cross a bank boundary. Conservatively
     * invalidate; ordinary room-query writes re-prime this scalar cache. */
    sts spy_room_index_valid,r1
#endif
#ifdef SPY_OAM_PINGPONG
    /* A burst can span pages or the 64 KiB bank boundary. Only overlapping
     * source OAM needs the logical-byte fallback; ordinary DMA stays native. */
    movw r26,r18
    sbiw r26,1
    add r26,r22
    adc r27,r23
    brcs .Loam_bulk_wrap
    sbrs r24,0
    rjmp .Loam_bulk_safe
    cpi r23,4
    brsh .Loam_bulk_safe
    cpi r27,2
    brlo .Loam_bulk_safe
    jmp spy_oam_write_from
.Loam_bulk_wrap:
    sbrs r24,0
    rjmp .Loam_bulk_low_wrap
    cpi r23,4
    brsh .Loam_bulk_safe
    jmp spy_oam_write_from
.Loam_bulk_low_wrap:
    cpi r27,2
    brlo .Loam_bulk_safe
    jmp spy_oam_write_from
.Loam_bulk_safe:
#ifdef SPY_R13_JOBS
    /* X is the inclusive end calculated above. Any wrap invalidates; other
     * bursts matter only if they intersect source page1 or PPU page$53. */
    cp r26,r22
    cpc r27,r23
    brlo .Lattributes_bulk_changed
    sbrs r24,0
    rjmp .Lattributes_bulk_done
    cpi r23,2
    brsh .Lattributes_bulk_ppu
    cpi r27,1
    brsh .Lattributes_bulk_changed
.Lattributes_bulk_ppu:
    cpi r23,0x54
    brsh .Lattributes_bulk_done
    cpi r27,0x53
    brlo .Lattributes_bulk_done
.Lattributes_bulk_changed:
    sts spy_frame_attributes_valid,r1
.Lattributes_bulk_done:
#endif
#endif
#if defined(SPY_R13_JOBS) && defined(SPY_OAM_PINGPONG)
    /* X remains the inclusive end from the OAM overlap check. Disqualify
     * clock-only updates for every burst intersecting the physical NT cache,
     * including a burst beginning below it and odd SDK bank aliases. */
    sbrs r24,0
    rjmp .Lm13_bulk
    cpi r23,0x58
    brsh .Lm13_bulk
    cp r26,r22
    cpc r27,r23
    brlo .Lm13_bulk_changed
    cpi r27,0x50
    brlo .Lm13_bulk
.Lm13_bulk_changed:
    ldi r25,1
    sts spy_m13_bg_dirty,r25
    rjmp .Lm13_bulk
#else
    cpi r24,1
    brne .Lm13_bulk
#if defined(SPY_RAM13) && !defined(SPY_OAM_PINGPONG)
    /* SDK permits any nonzero 16-bit burst. Invalidate if it can touch $0200,
     * including a state restore beginning below that page. X is SDK scratch. */
    cpi r23,4
    brsh .Loam_bulk_done
    movw r26,r22
    add r26,r18
    adc r27,r19
    brcs .Loam_bulk_invalidate
    sbiw r26,1
    cpi r23,3
    breq .Loam_bulk_stage
    cpi r27,2
    brlo .Lm13_bulk
.Loam_bulk_invalidate:
    sts spy_oam_extent_valid,r1
    rjmp .Lm13_bulk
.Loam_bulk_stage:
    ldi r25,64
    cpi r27,3
    brne .Loam_bulk_extent
    mov r25,r26
    lsr r25
    lsr r25
    inc r25
.Loam_bulk_extent:
    lds r26,spy_oam_stage_extent
    cp r26,r25
    brsh .Lm13_bulk
    sts spy_oam_stage_extent,r25
    rjmp .Lm13_bulk
.Loam_bulk_done:
#endif
    cpi r23,0x50
    brlo .Lm13_bulk
    cpi r23,0x58
    brsh .Lm13_bulk
    ldi r25,1
    sts spy_m13_bg_dirty,r25
#endif
.Lm13_bulk:
    jmp __real_SpiRamWriteFrom
