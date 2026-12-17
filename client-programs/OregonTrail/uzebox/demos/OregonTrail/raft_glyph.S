/* Bank-0 HGR glyph rows, used only inside the guarded blanking interval.
 * AVR ABI: address r25:r24, packed pixel mask r23:r22, shift r20,
 * SRAM glyph rows r19:r18, row count r16. Preserve call-saved r16/r17.
 * Every SPI byte has at least18 clocks to complete, including relaxed calls. */
#include <avr/io.h>
#define SR_PORT _SFR_IO_ADDR(PORTA)
#define SR_PIN PA4
#define SR_DR _SFR_IO_ADDR(SPDR)
.section .text.OregonRaftPaintGlyphRows,"ax",@progbits
.global OregonRaftPaintGlyphRows
.type OregonRaftPaintGlyphRows,@function
OregonRaftPaintGlyphRows:
    tst r16
    brne .Lglyph_enter
    ret
.Lglyph_enter:
    push r16
    push r17
    movw r26,r24
    movw r30,r18
    lsl r23
    sbrc r22,7
    ori r23,1
    andi r22,127
    com r22
    andi r23,127
    com r23
.Lglyph_row:
    ld r24,Z+
    clr r25
    mov r17,r20
    tst r17
    breq .Lglyph_pack
.Lglyph_shift:
    lsl r24
    rol r25
    dec r17
    brne .Lglyph_shift
.Lglyph_pack:
    lsl r25
    sbrc r24,7
    ori r25,1
    andi r24,127
    cbi SR_PORT,SR_PIN
    ldi r21,3
    out SR_DR,r21
    rcall .Lglyph_wait18
    out SR_DR,r1
    rcall .Lglyph_wait18
    out SR_DR,r27
    rcall .Lglyph_wait18
    out SR_DR,r26
    rcall .Lglyph_wait18
    out SR_DR,r1
    rcall .Lglyph_wait18
    in r18,SR_DR
    out SR_DR,r1
    rcall .Lglyph_wait18
    in r19,SR_DR
    sbi SR_PORT,SR_PIN
    and r18,r22
    or r18,r24
    and r19,r23
    or r19,r25
    cbi SR_PORT,SR_PIN
    ldi r21,2
    out SR_DR,r21
    rcall .Lglyph_wait18
    out SR_DR,r1
    rcall .Lglyph_wait18
    out SR_DR,r27
    rcall .Lglyph_wait18
    out SR_DR,r26
    rcall .Lglyph_wait18
    out SR_DR,r18
    rcall .Lglyph_wait18
    out SR_DR,r19
    rcall .Lglyph_wait18
    sbi SR_PORT,SR_PIN
    adiw r26,40
    dec r16
    breq .Lglyph_done
    rjmp .Lglyph_row
.Lglyph_done:
    pop r17
    pop r16
.Lglyph_return:
    ret
/* RCALL3 + LDI1 + DEC/BRNE8 + NOP2 + RET4 =18 clocks. */
.Lglyph_wait18:
    ldi r21,3
.Lglyph_wait_loop:
    dec r21
    brne .Lglyph_wait_loop
    nop
    nop
    ret
.size OregonRaftPaintGlyphRows,.-OregonRaftPaintGlyphRows
