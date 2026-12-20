/* Prepare one original raw row natively, repeat its background240 times in
 * SPI RAM, and retain its composed foreground/palette. Timing fixture only;
 * this is not an original full image or a complete field foreground cache. */
#include <avr/io.h>
#include "../src/sparse_config.h"
.section .bss
.global direct_field_length,direct_field_mask,direct_field_status,direct_field_kind,direct_field_phase
.global direct_field_palpacked
direct_field_length: .skip 1
direct_field_mask: .skip 1
direct_field_status: .skip 1
direct_field_kind: .skip 1
direct_field_phase: .skip 1
direct_field_palpacked: .skip 4
.section .text.main,"ax",@progbits
.global main,direct_field_ready,direct_field_run,direct_field_armed,direct_field_done
main:
    cli
    sts render_lines_count,r1
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
    sbi _SFR_IO_ADDR(DDRB),PB5
    sbi _SFR_IO_ADDR(DDRB),PB7
    ldi r24,(1<<SPE)|(1<<MSTR)
    out _SFR_IO_ADDR(SPCR),r24
    ldi r24,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r24
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,1
    out _SFR_IO_ADDR(SPDR),r24
    .rept 16
    nop
    .endr
    ldi r24,0x40
    out _SFR_IO_ADDR(SPDR),r24
    .rept 16
    nop
    .endr
    sbi _SFR_IO_ADDR(PORTA),PA4
direct_field_ready:
    nop
direct_field_run:
    lds r18,direct_field_kind
    cpi r18,1
    brne .Ldirect_field_not_sample
    ldi r24,lo8(spy_packed_audio)
    ldi r25,hi8(spy_packed_audio)
    call spy_inline_output
    clr r24
    rjmp .Ldirect_field_done
.Ldirect_field_not_sample:
    cpi r18,2
    brne .Ldirect_field_prepare
    lds r30,direct_field_phase
    call update_sound
    clr r24
    rjmp .Ldirect_field_done
.Ldirect_field_prepare:
    cli
    sts render_lines_count,r1
    sbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,1
    ldi r22,0
    ldi r23,0xd0
    ldi r20,lo8(direct_workspace)
    ldi r21,hi8(direct_workspace)
    lds r18,direct_field_length
    clr r19
    call SpiRamReadInto
    ldi r24,lo8(direct_workspace)
    ldi r25,hi8(direct_workspace)
    lds r22,direct_field_length
    call spy_direct_split
    tst r24
    SPARSE_FAR_NE .Ldirect_field_done
    ldi r24,lo8(direct_lut)
    ldi r25,hi8(direct_lut)
    lds r22,direct_field_mask
    call spy_sparse_palette
    tst r24
    SPARSE_FAR_NE .Ldirect_field_done
    ldi r16,0
    ldi r17,0xd1
    ldi r18,15
    mov r13,r18
    ldi r18,lo8(spy_packed_palrow)
    ldi r19,hi8(spy_packed_palrow)
    movw r14,r18
.Ldirect_field_band:
    ldi r24,1
    movw r22,r16
    ldi r20,lo8(direct_field_palpacked)
    ldi r21,hi8(direct_field_palpacked)
    ldi r18,4
    clr r19
    call SpiRamReadInto
    ldi r26,lo8(direct_field_palpacked)
    ldi r27,hi8(direct_field_palpacked)
    movw r28,r14
    ldi r30,lo8(direct_workspace+256)
    ldi r31,hi8(direct_workspace+256)
    ldi r20,4
    ldi r22,hi8(direct_lut)
.Ldirect_field_palette_byte:
    ld r18,X+
    ldi r21,4
.Ldirect_field_palette:
    mov r19,r18
    andi r19,3
    st Z+,r19
    add r19,r22
    st Y+,r19
    lsr r18
    lsr r18
    dec r21
    brne .Ldirect_field_palette
    dec r20
    brne .Ldirect_field_palette_byte
    movw r14,r28
    subi r16,lo8(-4)
    sbci r17,hi8(-4)
    dec r13
    brne .Ldirect_field_band
    /* Mirror band0 at the end so the last row can prepare the next field. */
    ldi r26,lo8(spy_packed_palrow)
    ldi r27,hi8(spy_packed_palrow)
    ldi r18,16
.Ldirect_field_wrap:
    ld r19,X+
    st Y+,r19
    dec r18
    brne .Ldirect_field_wrap
    ldi r16,0
    ldi r17,0x80
    ldi r18,240
    mov r15,r18
.Ldirect_field_copy:
    ldi r24,1
    movw r22,r16
    ldi r20,lo8(direct_workspace+192)
    ldi r21,hi8(direct_workspace+192)
    ldi r18,64
    clr r19
    call SpiRamWriteFrom
    subi r16,lo8(-64)
    sbci r17,hi8(-64)
    dec r15
    brne .Ldirect_field_copy
    sts direct_field_status,r1
    sei
    ldi r24,2
    clr r25
    call WaitVsync
direct_field_armed:
    ldi r24,240
    sts render_lines_count,r24
    sei
.Ldirect_field_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Ldirect_field_wait
.Ldirect_field_done:
    sts direct_field_status,r24
direct_field_done:
    rjmp direct_field_run
