/* Online HUD: preserve each rabbit icon and draw six pairs of 3x5 glyphs.
 * Text is formatted by the endpoint and held in SPI RAM D0C4..D0F3.
 * One scanline per update, no persistent AVR SRAM or new renderer tiles. */
#include <avr/io.h>
.macro STATS_SEND reg
    out _SFR_IO_ADDR(SPDR),\reg
    ldi r23,5
1:  dec r23
    brne 1b
    rjmp .
.endm
.section .text.JnbStatsHud,"ax",@progbits
.global JnbStatsHud
.type JnbStatsHud,@function
JnbStatsHud:
 .irp reg,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    ldi r18,48
    clr r19
    ldi r20,lo8(rcproam_vm_ram_tiles+160)
    ldi r21,hi8(rcproam_vm_ram_tiles+160)
    ldi r22,0xc4
    ldi r23,0xd0
    clr r24
    call SpiRamReadInto
    ldi r28,lo8(rcproam_vm_ram_tiles+160)
    ldi r29,hi8(rcproam_vm_ram_tiles+160)
    lds r24,hud_score_cache
    andi r24,7
    mov r12,r24
    ldi r18,88
    mul r18,r24
    movw r16,r0
    clr r1
    subi r16,lo8(-0x5804)
    sbci r17,hi8(-0x5804)
    ldi r24,4
    mov r13,r24
.Lstats_player:
    movw r22,r16
    clr r24
    call SpiRamSeqWriteStart
    ldi r24,6
    mov r15,r24
.Lstats_pair:
    ld r24,Y+
    rcall .Lstats_glyph
    mov r14,r24
    ld r24,Y+
    rcall .Lstats_glyph
    lsl r24
    lsl r24
    lsl r24
    or r14,r24
    mov r30,r14
    clr r31
 .rept 3
    lsl r30
    rol r31
 .endr
    subi r30,lo8(-(jnb_stats_rows))
    sbci r31,hi8(-(jnb_stats_rows))
    STATS_SEND r30
    STATS_SEND r31
    dec r15
    brne .Lstats_pair
    call SpiRamSeqWriteEnd
    subi r16,lo8(-14)
    sbci r17,hi8(-14)
    dec r13
    brne .Lstats_player
    mov r24,r12
    inc r24
    andi r24,7
    sts hud_score_cache,r24
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12
    pop \reg
 .endr
    ret
.size JnbStatsHud,.-JnbStatsHud
.Lstats_glyph:
    mov r18,r12
    subi r18,1
    cpi r18,5
    brsh .Lstats_blank
    cpi r24,'+'
    breq .Lstats_plus
    call JnbTextGlyph
    cpi r24,255
    breq .Lstats_blank
    lsl r24
    mov r30,r24
    clr r31
    subi r30,lo8(-(net_font))
    sbci r31,hi8(-(net_font))
    lpm r24,Z+
    lpm r25,Z
    mov r18,r12
    dec r18
    breq .Lstats_bits
.Lstats_shift:
 .rept 3
    lsr r25
    ror r24
 .endr
    dec r18
    brne .Lstats_shift
.Lstats_bits:
    andi r24,7
    ret
.Lstats_plus:
    mov r24,r12
    cpi r24,3
    breq .Lstats_seven
    cpi r24,2
    breq .Lstats_two
    cpi r24,4
    breq .Lstats_two
.Lstats_blank:
    clr r24
    ret
.Lstats_two:
    ldi r24,2
    ret
.Lstats_seven:
    ldi r24,7
    ret
.section .progmem.data.jnb_stats_rows,"a",@progbits
.balign 8
.global jnb_stats_rows
.type jnb_stats_rows,@object
#include "jnb_stats_rows.inc"
.size jnb_stats_rows,.-jnb_stats_rows
