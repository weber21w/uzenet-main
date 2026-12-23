/* Canonical bank-zero/menu-bank text pointers, same 3x5 RGB332 font rows.
 * JnbTextLine updates one row; jnb_text_row retains the original whole-line API.
 * SPI writes use the existing hardware-safe 17-cycle cadence. */
#include <avr/io.h>
.global JnbPackedStatusFont
.set JnbPackedStatusFont,1
.macro TEXT_SEND reg
    out _SFR_IO_ADDR(SPDR),\reg
    ldi r23,5
1:  dec r23
    brne 1b
    rjmp .
.endm
.section .text.jnb_text_row,"ax",@progbits
.global jnb_text_row
.global jnb_text_row_n
.type jnb_text_row,@function
.type jnb_text_row_n,@function
jnb_text_row:
    ldi r20,30
jnb_text_row_n:
 .irp r,r14,r15,r16,r17,r28,r29
    push \r
 .endr
    movw r14,r24
    movw r28,r22
    mov r17,r20
    ldi r16,8
1:  movw r24,r14
    movw r22,r28
    mov r20,r17
    rcall JnbTextLine
    ldi r18,1
    add r14,r18
    adc r15,r1
    dec r16
    brne 1b
 .irp r,r29,r28,r17,r16,r15,r14
    pop \r
 .endr
    ret
.size jnb_text_row,.-jnb_text_row
.size jnb_text_row_n,.-jnb_text_row_n

.section .text.JnbTextLine,"ax",@progbits
.global JnbTextLine
.type JnbTextLine,@function
JnbTextLine:                 /* sy=24, text=22, count=20 (bit7: SRAM); null=restore HUD */
 .irp r,r12,r13,r14,r16,r17,r28,r29
    push \r
 .endr
    mov r12,r20
    movw r28,r22
    mov r13,r24
    mov r18,r13
    andi r18,7
    mov r13,r18
    ldi r18,88
    mul r24,r18
    movw r22,r0
    mul r25,r18
    add r23,r0
    clr r1
    subi r22,-4             /* leave HUD edge cells 0/1 and their cached pointers */
    movw r16,r22
    mov r18,r28
    or r18,r29
    brne .Ltext_draw
    ldi r18,88
    mul r13,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-0x6840)
    sbci r23,hi8(-0x6840)
    subi r22,-4
    ldi r20,lo8(rcproam_vm_ram_tiles)
    ldi r21,hi8(rcproam_vm_ram_tiles)
    ldi r18,56
    clr r19
    clr r24
    call SpiRamReadInto
    movw r22,r16
    ldi r20,lo8(rcproam_vm_ram_tiles)
    ldi r21,hi8(rcproam_vm_ram_tiles)
    ldi r18,56
    clr r19
    lds r24,rcproam_vm+2
    call SpiRamWriteFrom
    rjmp .Ltext_return
.Ltext_draw:
    lds r24,rcproam_vm+2
    call SpiRamSeqWriteStart
    ldi r18,28
    mov r14,r18
.Ltext_cell:
    clr r16
    clr r17
    mov r24,r13
    subi r24,1
    cpi r24,5
    brsh .Ltext_blank
    mov r18,r12
    andi r18,127
    breq .Ltext_blank
    dec r12
    sbrc r12,7
    rjmp .Ltext_ram
    movw r30,r28
    lpm r24,Z
    adiw r28,1
    tst r24
    brne .Ltext_placeholder
    clr r12                 /* zero remaining characters after flash terminator */
    rjmp .Ltext_blank
.Ltext_ram:
    ld r24,Y+
    rjmp .Ltext_glyph
.Ltext_placeholder:
    cpi r24,'#'
    breq 1f
    cpi r24,'@'
    brne .Ltext_glyph
1:  lds r18,jnb_un_network_mask
    ldi r19,'0'
2:  lsr r18
    adc r19,r1
    tst r18
    brne 2b
    cpi r24,'#'
    breq 3f
    ldi r18,'0'+'0'+4
    sub r18,r19
    mov r19,r18
3:  mov r24,r19
.Ltext_glyph:
    rcall JnbTextGlyph
    cpi r24,255
    breq .Ltext_blank
    lsl r24
    mov r30,r24
    clr r31
    subi r30,lo8(-(net_font))
    sbci r31,hi8(-(net_font))
    lpm r16,Z+
    lpm r17,Z
    mov r18,r13
1:  dec r18
    breq 2f
 .rept 3
    lsr r17
    ror r16
 .endr
    rjmp 1b
2:  andi r16,7
    clr r17
.Ltext_blank:
    lsl r16
    lsl r16
    lsl r16
    subi r16,lo8(-(net_rows))
    sbci r17,hi8(-(net_rows))
    TEXT_SEND r16
    TEXT_SEND r17
    dec r14
    breq .Ltext_done
    rjmp .Ltext_cell
.Ltext_done:
    call SpiRamSeqWriteEnd
.Ltext_return:
 .irp r,r29,r28,r17,r16,r14,r13,r12
    pop \r
 .endr
    ret
.size JnbTextLine,.-JnbTextLine

.section .text.JnbTextGlyph,"ax",@progbits
.global JnbTextGlyph
.type JnbTextGlyph,@function
JnbTextGlyph:
    mov r18,r24
    subi r24,'A'
    cpi r24,26
    brlo .Lglyph_ret
    mov r24,r18
    subi r24,'1'-26
    cpi r24,26
    brlo 1f
    cpi r24,35
    brlo .Lglyph_ret
1:  ldi r24,35
    cpi r18,'0'
    breq .Lglyph_ret
    ldi r24,36
    cpi r18,'?'
    breq .Lglyph_ret
    inc r24
    cpi r18,'.'
    breq .Lglyph_ret
    inc r24
    cpi r18,','
    breq .Lglyph_ret
    inc r24
    cpi r18,'-'
    breq .Lglyph_ret
    inc r24
    cpi r18,'<'
    breq .Lglyph_ret
    inc r24
    cpi r18,'>'
    breq .Lglyph_ret
    ldi r24,255
    cpi r18,' '
    breq .Lglyph_ret
    ldi r24,36
.Lglyph_ret:
    ret
.size JnbTextGlyph,.-JnbTextGlyph
