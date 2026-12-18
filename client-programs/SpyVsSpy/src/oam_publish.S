/* Buffered native $9085/$909A OAM publication for SPI-backed source RAM.
 * Source $0300/$0200 are never in the loaded working set. A 32-byte stack
 * buffer avoids touching live tiles, admission scratch or additional BSS.
 * The frame scheduler uses chunked copy/hide bursts, retaining all source
 * frame-end bytes without intermediate phase matching. The reference path
 * retains copy-all-then-hide ordering. No opcode fetch/dispatch is involved.
 * r25:r24=source ZP; r24=status; preserve r2-r17/Y, r1=0.
 * Work/NMI phase within publication still needs scheduler integration.
 */
#include <avr/io.h>
#include "source_abi.h"
#include "storage_config.h"
#ifdef SPY_OAM_PINGPONG
#include "frame_oam.h"
#endif
#if !SPY_BANKED_STATE
#error "Buffered publication requires the SPI-backed canonical source state"
#endif
#ifdef SPY_RAM13
.section .bss
.global spy_oam_stage_extent,spy_oam_previous_extent,spy_oam_extent_valid
spy_oam_stage_extent: .skip 1
spy_oam_previous_extent: .skip 1
spy_oam_extent_valid: .skip 1
#endif
.section .progmem.spy_oam_publish,"a",@progbits
spy_oam_publish_source_target:
    .incbin "../data/graphics-service-pointers.bin",14,2
SPUBLIC spy_oam_publish_9085,.Lpublish

/* Drop-in native graphics service wrapper. Only service 7 changes; every
 * other selector tail-calls the verified original native implementation.
 * Production --wrap routing leaves old native modules unchanged. */
.section .text.spy_gfx_fast_8f37,"ax",@progbits
.global spy_gfx_fast_8f37,__wrap_spy_gfx_service_8f37
spy_gfx_fast_8f37:
__wrap_spy_gfx_service_8f37:
    cpi r22,7
    breq .Lservice7
#if SPY_WRAP_GFX
    jmp __real_spy_gfx_service_8f37
#else
    jmp spy_gfx_service_8f37
#endif
.Lservice7:
    SENTER
    ldi r18,7
    ZSET 0x7a,r18
    ldi r18,14
    ZSET 0x60,r18
    ldi r30,lo8(spy_oam_publish_source_target)
    ldi r31,hi8(spy_oam_publish_source_target)
    lpm r18,Z+
    ZSET 0x5e,r18
    lpm r18,Z
    ZSET 0x5f,r18
    call .Lpublish
    call spy_gfx_sample
    ZSET 9,r24
    ZSET 10,r22
    ZSET 11,r20
    clr r24
    SLEAVE

.section .text.spy_oam_publish_helpers,"ax",@progbits
.Lpublish:
#ifdef SPY_OAM_PINGPONG
    jmp spy_oam_swap_publish
#else
    .rept 32
    push r1
    .endr
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    adiw r28,1
    clr r16
#ifdef SPY_RAM13
    /* After publication, the pages differ only at the previously visible Y
     * bytes. Track all subsequent staging writes, including partial records.
     * Copy through max(written,previously-visible), leaving the equal suffix
     * alone. Unknown state always takes the original 64-record path. */
    ldi r17,64
    lds r18,spy_oam_extent_valid
    tst r18
    breq .Lextent_ready
    lds r17,spy_oam_stage_extent
    lds r18,spy_oam_previous_extent
    cp r17,r18
    brsh .Lextent_ready
    mov r17,r18
.Lextent_ready:
    clr r13
    tst r17
    breq .Lcopy_done
#endif
.Lcopy_chunk:
#ifdef SPY_RAM13
    ldi r18,8
    cp r17,r18
    brsh .Lchunk_ready
    mov r18,r17
.Lchunk_ready:
    mov r12,r18
    lsl r18
    lsl r18
#else
    ldi r18,32
#endif
    ldi r24,hh8(SPY_SPI_STATE+0x300)
    mov r22,r16
    ldi r23,hi8(SPY_SPI_STATE+0x300)
    movw r20,r28
    clr r19
    call SpiRamReadInto
    ldi r24,hh8(SPY_SPI_STATE+0x200)
    mov r22,r16
    ldi r23,hi8(SPY_SPI_STATE+0x200)
    movw r20,r28
#ifdef SPY_RAM13
    mov r18,r12
    lsl r18
    lsl r18
#else
    ldi r18,32
#endif
    clr r19
    call SpiRamWriteFrom
#ifdef SPY_RAM13
    /* No native source consumer runs inside publication. Preserve frame-end
     * $0200/$0300 bytes while hiding each staged chunk with one SPI burst. */
    movw r26,r28
    mov r18,r12
    mov r19,r16
    lsr r19
    lsr r19
    inc r19
    ldi r20,0xf0
.Lhide_chunk_y:
    ld r21,X
    cp r21,r20
    breq .Lhidden_y
    mov r13,r19
.Lhidden_y:
    st X,r20
    adiw r26,4
    inc r19
    dec r18
    brne .Lhide_chunk_y
    ldi r24,hh8(SPY_SPI_STATE+0x300)
    mov r22,r16
    ldi r23,hi8(SPY_SPI_STATE+0x300)
    movw r20,r28
    mov r18,r12
    lsl r18
    lsl r18
    clr r19
    call SpiRamWriteFrom
    sub r17,r12
    mov r18,r12
    lsl r18
    lsl r18
    add r16,r18
    tst r17
    brne .Lcopy_chunk
.Lcopy_done:
    sts spy_oam_previous_extent,r13
    sts spy_oam_stage_extent,r1
    ldi r18,1
    sts spy_oam_extent_valid,r18
#else
    subi r16,lo8(-32)
    brne .Lcopy_chunk
#endif
    ZSET 0x7b,r1
#ifndef SPY_RAM13
    clr r22
    ldi r23,hi8(SPY_SPI_STATE+0x300)
    ldi r20,0xf0
.Lhide_y:
    ldi r24,hh8(SPY_SPI_STATE+0x300)
    call SpiRamWriteU8
    subi r22,lo8(-4)
    brne .Lhide_y
#endif
    .rept 32
    pop r0
    .endr
    clr r24
    ret
#endif
