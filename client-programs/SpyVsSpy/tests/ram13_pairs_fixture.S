/* Exercise the production palette-codebook setup without a renderer oracle. */
#include <avr/io.h>
#include "ram13_config.h"
.global ram_tiles,vram,spy_m13_bg_count,spy_r13_colors
.set ram_tiles,0x100
.set vram,0xa00
.section .bss
.global pairs_count
pairs_count: .skip 1
spy_m13_bg_count: .skip 1
spy_r13_colors: .skip 16
.section .text.main,"ax",@progbits
.global main,pairs_ready,pairs_done
main:
    cli
pairs_ready:
    lds r10,pairs_count
    ldi r28,lo8(0x200)
    ldi r29,hi8(0x200)
    ldi r18,lo8(0x400)
    mov r12,r18
    ldi r18,hi8(0x400)
    mov r13,r18
.Lcase:
    ldi r18,255
    sts SPY_R13_SCRATCH+10,r18
    ldi r30,lo8(spy_r13_colors)
    ldi r31,hi8(spy_r13_colors)
    ldi r18,16
.Lcopy:
    ld r19,Y+
    st Z+,r19
    dec r18
    brne .Lcopy
    ld r8,Y+
    call spy_r13_make_pairs
    ldi r30,lo8(SPY_R13_SCRATCH+12)
    ldi r31,hi8(SPY_R13_SCRATCH+12)
    movw r26,r12
    .rept 16
    ld r18,Z+
    st X+,r18
    .endr
    movw r12,r26
    dec r10
    breq pairs_done
    rjmp .Lcase
pairs_done:
    rjmp pairs_ready
