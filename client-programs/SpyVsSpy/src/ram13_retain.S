/* Frame presentation preflight. Compare actual published source OAM/palette
 * without borrowing the live 416-byte native game cache. The two 32-byte
 * buffers live on the AVR stack. A retained frame needs no cache commit/load.
 * Input r24=PPUCTRL, r22=effective PPUMASK; r24=1 retained / 0 needs drawing.
 * r2-r17/Y preserved, r1=0. Raster and source game state remain untouched.
 */
#include <avr/io.h>
#include "mode13_config.h"
#include "ppu_config.h"
.section .bss
.global spy_r13_preflight_ready
spy_r13_preflight_ready: .skip 1
.section .text.spy_r13_retain,"ax",@progbits
.global spy_r13_retain
spy_r13_retain:
    sts spy_r13_preflight_ready,r1
    lds r18,spy_m13_valid
    tst r18
    brne .Lvalid
    rjmp .Lnot_retained
.Lvalid:
    lds r18,spy_m13_bg_dirty
    tst r18
    brne .Lnot_retained
    lds r18,spy_r13_last_control
    cp r18,r24
    brne .Lnot_retained
    lds r18,spy_r13_last_mask
    cp r18,r22
    brne .Lnot_retained
    push r16
    push r17
    push r28
    push r29
    ldi r18,64
.Lallocate:
    push r1
    dec r18
    brne .Lallocate
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    adiw r28,1
    ldi r22,lo8(SPY_PPU_PALETTE)
    ldi r23,hi8(SPY_PPU_PALETTE)
    ldi r16,lo8(SPY_M13_PALETTE)
    ldi r17,hi8(SPY_M13_PALETTE)
    rcall .Lcompare
    tst r24
    breq .Lrelease
    clr r16
    ldi r17,hi8(SPY_M13_PREV_OAM)
.Loam:
    mov r22,r16
    ldi r23,2
#ifdef SPY_OAM_PINGPONG
    lds r25,spy_oam_swap
    eor r23,r25
#endif
    rcall .Lcompare
    tst r24
    brne .Loam_equal
    /* The exact palette/control/mask/background checks already succeeded.
     * The immediate producer may consume this result after saving game RAM.
     * No source execution or PPU writes may intervene. */
    ldi r18,1
    sts spy_r13_preflight_ready,r18
    rjmp .Lrelease
.Loam_equal:
    subi r16,lo8(-32)
    brne .Loam
    /* The scheduler paces logic independently of picture publication. */
.Lretained:
    ldi r24,1
.Lrelease:
    ldi r18,64
.Lfree:
    pop r0
    dec r18
    brne .Lfree
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.Lnot_retained:
    clr r24
    ret
.Lcompare:
    ldi r24,1
    movw r20,r28
    ldi r18,32
    clr r19
    call SpiRamReadInto
    ldi r24,1
    movw r22,r16
    movw r20,r28
    subi r20,lo8(-32)
    sbci r21,hi8(-32)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    movw r26,r28
    movw r30,r28
    adiw r30,32
    ldi r18,32
.Lbyte:
    ld r19,X+
    ld r20,Z+
    cp r19,r20
    brne .Lnot_retained
    dec r18
    brne .Lbyte
    ldi r24,1
    ret
