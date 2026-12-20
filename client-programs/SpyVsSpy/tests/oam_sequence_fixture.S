/* Exercise production write tracking with consecutive publications. The host
 * supplies writes, never extents, validity flags or expected output bytes. */
#include <avr/io.h>
.section .bss
.global oam_operation,oam_address,oam_length,oam_value,oam_bank,spy_m13_bg_dirty
oam_operation: .skip 1
oam_address: .skip 2
oam_length: .skip 2
oam_value: .skip 1
oam_bank: .skip 1
spy_m13_bg_dirty: .skip 1
.section .text.main,"ax",@progbits
.global main,oam_ready,oam_done
main:
    cli
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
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
    ldi r24,1
    sts oam_bank,r24
oam_ready:
    lds r24,oam_operation
    tst r24
    breq .Lpublish
    lds r22,oam_address
    lds r23,oam_address+1
#ifdef SPY_OAM_PINGPONG
    cpi r24,3
    breq .Lrecord
    cpi r24,4
    breq .Lread_pages
#endif
    cpi r24,1
    lds r24,oam_bank
    brne .Lbulk
    lds r20,oam_value
    call SpiRamWriteU8
    rjmp oam_done
.Lbulk:
    ldi r20,lo8(0x200)
    ldi r21,hi8(0x200)
    lds r18,oam_length
    lds r19,oam_length+1
    call SpiRamWriteFrom
    rjmp oam_done
#ifdef SPY_OAM_PINGPONG
.Lrecord:
    ldi r24,1
    ldi r20,lo8(0x200)
    ldi r21,hi8(0x200)
    lds r18,oam_length
    lds r19,oam_length+1
    call spy_oam_stage_write
    rjmp oam_done
.Lread_pages:
    clr r22
    ldi r23,2
    ldi r26,lo8(0x200)
    ldi r27,hi8(0x200)
.Lread_next:
    ldi r24,3 /* SDK bank alias of bank 1 */
    call spy_oam_read_u8
    st X+,r24
    subi r22,255
    sbci r23,255
    cpi r23,4
    brlo .Lread_next
    rjmp oam_done
#endif
.Lpublish:
    ldi r24,lo8(0x100)
    ldi r25,hi8(0x100)
    call spy_oam_publish_9085
    ldi r24,1
    ldi r22,0x7b
    clr r23
    clr r20
    call SpiRamWriteU8
oam_done:
    rjmp oam_ready
