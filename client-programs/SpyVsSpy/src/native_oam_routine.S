/* Original $917A..$91B8, one nonterminal metasprite/OAM iteration.
 * Requires >=108 quiet source CPU clocks, no prepaid I/O, source7B<64 and a
 * four-byte immutable ROM record. All other states use the exact scalar code.
 * Source first-byte$80 terminates through the scalar path. Register effects,
 * indexed page penalties, source clocks and CPU RAM writes are unchanged.
 * Private batch ABI: r24=1 taken,0 fallback; preserve native virtual registers
 * except original A/X/Y/C/NZ effects and pending/quiet clock accounting.
 */
#include "source_abi.h"
#include "timed_world.h"
#include "../data/storage.inc"
.section .spy_m13_low,"ax",@progbits
.macro NATIVE_GUARD branch
    \branch .Lguard_good\@
    rjmp .Lnone
.Lguard_good\@:
.endm
.global spy_native_oam_917a,spy_native_oam_taken,spy_native_oam_fallback
spy_native_oam_917a:
    cpi r16,108
    NATIVE_GUARD brsh
    tst r11
    NATIVE_GUARD breq
    lds r18,SPY_TIMED_NMI_CONTEXT+2
    tst r18
    NATIVE_GUARD breq
    ZGET r18,0x7b
    cpi r18,64
    NATIVE_GUARD brlo
    ZGET r22,0x7f
    ZGET r23,0x80
    cpi r23,0x80
    NATIVE_GUARD brsh
    cpi r23,0xff
    brne .Lrom
    cpi r22,0xfd
    NATIVE_GUARD brlo
.Lrom:
    sts spy_banked_dma_buffer+8,r22
    sts spy_banked_dma_buffer+9,r23
    sts spy_banked_dma_buffer+10,r18
    subi r22,lo8(0x8000-SPY_SOURCE_PRG_OFFSET)
    sbci r23,hi8(0x8000-SPY_SOURCE_PRG_OFFSET)
    clr r24
    ldi r20,lo8(spy_banked_dma_buffer)
    ldi r21,hi8(spy_banked_dma_buffer)
    ldi r18,4
    clr r19
    call SpiRamReadInto
    lds r18,spy_banked_dma_buffer
    cpi r18,0x80
    NATIVE_GUARD brne
spy_native_oam_taken:
    ZGET r19,0x7c
    add r18,r19
    sts spy_banked_dma_buffer+7,r18
    lds r18,spy_banked_dma_buffer+1
    ZGET r19,0x7d
    add r18,r19
    dec r18
    sts spy_banked_dma_buffer+4,r18
    lds r18,spy_banked_dma_buffer+2
    sts spy_banked_dma_buffer+6,r18
    lds r18,spy_banked_dma_buffer+3
    sts spy_banked_dma_buffer+5,r18
    lds r22,spy_banked_dma_buffer+10
    lsl r22
    lsl r22
    ldi r23,3
    ldi r24,1
    ldi r20,lo8(spy_banked_dma_buffer+4)
    ldi r21,hi8(spy_banked_dma_buffer+4)
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
#ifdef SPY_BULK_TRACE
    call spy_native_oam_trace
#endif
    lds r18,spy_banked_dma_buffer+10
    mov r3,r18
    lsl r3
    lsl r3
    inc r18
    ZSET 0x7b,r18
    mov r6,r18
    ldi r18,3
    mov r4,r18
    lds r18,spy_banked_dma_buffer+8
    mov r19,r18
    subi r18,lo8(-4)
    ZSET 0x7f,r18
    /* Compute original high-byte ADC from the actual low-byte wrap. */
    lds r2,spy_banked_dma_buffer+9
    clr r5
    cpi r19,252
    brlo .Lpointer
    inc r2
    brne .Lpointer
    inc r5
.Lpointer:
    ZSET 0x80,r2
    ldi r18,105
    cpi r19,253
    brlo .Lcycles
    subi r19,252
    add r18,r19
.Lcycles:
    add r13,r18
    sub r16,r18
    ldi r24,1
    ret
.Lnone:
spy_native_oam_fallback:
    clr r24
    ret
