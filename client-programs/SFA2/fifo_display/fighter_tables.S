/* Immutable sixteen-byte table-line cache. GPL-3.0-or-later.
 * Foreground alone owns the tag and walk_cache[240..255]. The video ISR
 * consumes framebuffer SPI and compressed audio SRAM; it cannot touch this
 * line. C callers retain the ABI until their assembly conversion is complete.
 */
#include <avr/io.h>
#include "fighter_table_assets.h"
.section .bss.fighter_cached_tag,"aw",@nobits
.global fighter_cached_tag
fighter_cached_tag: .space 2
.section .progmem.sfa_cache,"ax",@progbits
/* These routines occupy lookup-table alignment padding. Request word
 * alignment explicitly: an odd-sized preceding constant must not place an
 * AVR function at an odd byte address or truncate its PM relocation. */
.balign 2
.global FighterTableInvalidate
.type FighterTableInvalidate,@function
FighterTableInvalidate:
    ldi r24,255
    sts fighter_cached_tag,r24
    sts fighter_cached_tag+1,r24
    ret
.size FighterTableInvalidate,.-FighterTableInvalidate

/* dst r25:r24; reference r23:r22; byte count r20. */
.section .progmem.sfa_cache,"ax",@progbits
.global FighterTableRead
.type FighterTableRead,@function
FighterTableRead:
    tst r20
    brne 1f
    ret
1:  push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r28,r24
    movw r14,r22
    mov r16,r20
.Lline:
    movw r24,r14
    andi r24,240
    lds r18,fighter_cached_tag
    lds r19,fighter_cached_tag+1
    cp r24,r18
    cpc r25,r19
    breq .Lcopy
    movw r22,r24
    clr r24
    clr r25
    subi r22,lo8(-(FIGHTER_TABLES_OFFSET))
    sbci r23,hi8(-(FIGHTER_TABLES_OFFSET))
    sbci r24,hh8(-(FIGHTER_TABLES_OFFSET))
    sbci r25,hhi8(-(FIGHTER_TABLES_OFFSET))
    ldi r20,lo8(walk_cache+240)
    ldi r21,hi8(walk_cache+240)
    ldi r18,16
    clr r19
    call AudioRead
    /* Publish only after the complete SPI read has returned. */
    mov r24,r14
    andi r24,240
    sts fighter_cached_tag,r24
    sts fighter_cached_tag+1,r15
.Lcopy:
    mov r18,r14
    andi r18,15
    ldi r17,16
    sub r17,r18
    cp r16,r17
    brsh 1f
    mov r17,r16
1:  ldi r30,lo8(walk_cache+240)
    ldi r31,hi8(walk_cache+240)
    add r30,r18
    adc r31,r1
    mov r19,r17
1:  ld r0,Z+
    st Y+,r0
    dec r19
    brne 1b
    add r14,r17
    adc r15,r1
    sub r16,r17
    brne .Lline
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size FighterTableRead,.-FighterTableRead

#include "combat_padding.inc"
