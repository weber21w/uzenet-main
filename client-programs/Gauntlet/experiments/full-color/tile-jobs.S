/* Prototype aligned draw list: one overlay per RAM pattern in catalog order.
 * FC_JOB_REMAP names a flash list of (SPI bank-3 offset word, byte length).
 * FC_JOB_LENGTHS_ONLY omits unused offsets for a sequential streamed list.
 * Each overlay row has opacity + four encoded pairs; empty rows omit pairs.
 * Allocation dictionary remains in HUD scratch until done. Source scratch
 * is 0x581..0x5a8 (at most 40 bytes), beyond the dictionary. No new SRAM.
 */
#include "spi-layout.h"
#if defined(FC_JOB_LENGTHS_ONLY) && !defined(FC_STREAMED_JOBS)
#error Length-only jobs require sequential SPI streaming
#endif
#ifdef FC_JOB_LENGTHS_ONLY
#if FC_JOB_COUNT < 1 || FC_JOB_COUNT > 64
#error Length-only catalog must contain 1..64 jobs
#endif
#endif
.global FullColorTileJobs
FullColorTileJobs:
#ifndef FC_JOB_LENGTHS_ONLY
    push r16
#endif
    push r28
    push r29
#ifndef FC_JOB_LENGTHS_ONLY
    clr r16
#endif
    ldi r28,lo8(FC_JOB_REMAP)
    ldi r29,hi8(FC_JOB_REMAP)
#ifdef FC_STREAMED_JOBS
    ldi r24,(FC_JOB_STREAM_BASE >> 16)
    ldi r22,lo8(FC_JOB_STREAM_BASE)
    ldi r23,hi8(FC_JOB_STREAM_BASE)
    call FullColorStreamBegin
#endif
1:  movw r30,r28
#ifdef FC_STREAMED_JOBS
#ifndef FC_JOB_LENGTHS_ONLY
    adiw r30,2
#endif
#else
    lpm r22,Z+
    lpm r23,Z+
#endif
    lpm r18,Z
#ifndef FC_STREAMED_JOBS
    ldi r24,3
#endif
    ldi r20,0x81
    ldi r21,5
    clr r19
#ifdef FC_STREAMED_JOBS
    call FullColorStreamRead
#else
    call SpiRamReadInto
#endif
#ifdef FC_JOB_LENGTHS_ONLY
    /* Each length occupies one byte. Recover its catalog ID directly from
     * Y, including table-page crossings, rather than saving another counter.
     * A maximum of 64 jobs keeps the resulting dictionary in page five. */
    mov r30,r28
#if FC_WORLD_MAP
    subi r30,lo8(FC_JOB_REMAP-0x501)
#else
    subi r30,lo8(FC_JOB_REMAP-(0x501+FC_FLASH_COUNT))
#endif
    ldi r31,5
#else
#if FC_WORLD_MAP
    ldi r30,lo8(0x501)
    ldi r31,hi8(0x501)
    add r30,r16
#else
    ldi r30,lo8(0x501+FC_FLASH_COUNT)
    ldi r31,hi8(0x501+FC_FLASH_COUNT)
    add r30,r16
#endif
#endif
    /* Catalog IDs stay below 128, so the dictionary stays in page five. */
    ld r22,Z
    cpi r22,255
    breq .Ljob_next
    ldi r24,0x81
    ldi r25,5
    call FullColorTileBlend
.Ljob_next:
#ifdef FC_JOB_LENGTHS_ONLY
    adiw r28,1
    cpi r28,lo8(FC_JOB_REMAP+FC_JOB_COUNT)
#else
    adiw r28,3
    inc r16
    cpi r16,FC_JOB_COUNT
#endif
    brne 1b
#ifdef FC_STREAMED_JOBS
    call FullColorStreamEnd
#endif
    pop r29
    pop r28
#ifndef FC_JOB_LENGTHS_ONLY
    pop r16
#endif
    ret

