#include <avr/io.h>
.section .bss
.global room_command,room_bank,room_address,room_length,room_value,room_result
.global spy_m13_state_valid,spy_m13_bg_dirty
.global spy_oam_extent_valid,spy_oam_stage_extent
room_command: .skip 1
room_bank: .skip 1
room_address: .skip 2
room_length: .skip 2
room_value: .skip 1
room_result: .skip 1
spy_m13_state_valid: .skip 1
spy_m13_bg_dirty: .skip 1
spy_oam_extent_valid: .skip 1
spy_oam_stage_extent: .skip 1
.section .text.main,"ax",@progbits
.global main,room_ready,room_done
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
room_ready:
    lds r24,room_bank
    lds r22,room_address
    lds r23,room_address+1
    lds r18,room_command
    tst r18
    breq .Lread
    cpi r18,1
    brne .Lbulk
    lds r20,room_value
    call SpiRamWriteU8
    rjmp room_done
.Lbulk:
    ldi r20,lo8(0x200)
    ldi r21,hi8(0x200)
    lds r18,room_length
    lds r19,room_length+1
    call SpiRamWriteFrom
    rjmp room_done
.Lread:
    call SpiRamReadU8
    sts room_result,r24
room_done:
    rjmp room_ready
