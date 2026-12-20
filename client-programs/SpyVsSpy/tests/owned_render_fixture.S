/* Test-only bootstrap. Host supplies ROM-derived/synthetic screen data via
 * the debugger before scanout. No host-provided screen is a game asset. */
#include <avr/io.h>
.section .bss
.global stream_build_enable,stream_build_control,stream_build_mask,stream_build_status,spy_device_context
stream_build_enable: .skip 1
stream_build_control: .skip 1
stream_build_mask: .skip 1
stream_build_status: .skip 1
spy_device_context: .skip 1
.global stream_write_control
stream_write_control: .skip 1
.section .spy_rom_tiles,"a",@progbits
.space 4096,0
.section .text.main,"ax",@progbits
.global main,stream_ready,stream_built
main:
    cli
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
    ldi r24,(1<<SPE)|(1<<MSTR)
    out _SFR_IO_ADDR(SPCR),r24
    ldi r24,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r24
    /* Put the serial RAM in sequential mode. */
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
stream_ready:
    lds r18,stream_write_control
    sts spy_device_context,r18
    ldi r16,lo8(0xf800)
    ldi r17,hi8(0xf800)
    ldi r18,lo8(0x15000)
    mov r14,r18
    ldi r18,hi8(0x15000)
    mov r15,r18
    lds r18,stream_build_control
    sbrc r18,0
    inc r15
    sbrc r18,0
    inc r15
    sbrc r18,0
    inc r15
    sbrc r18,0
    inc r15
    clr r12
    ldi r18,4
    mov r13,r18
    rcall .Ltest_copy_segment
    ldi r18,lo8(0x15800)
    mov r14,r18
    ldi r18,hi8(0x15800)
    mov r15,r18
    ldi r18,32
    mov r12,r18
    clr r13
    rcall .Ltest_copy_segment
    ldi r18,lo8(0x15824)
    mov r14,r18
    ldi r18,hi8(0x15824)
    mov r15,r18
    clr r12
    ldi r18,1
    mov r13,r18
    rcall .Ltest_copy_segment
    ldi r24,1
    ldi r22,0x20
    ldi r23,0x58
    lds r20,stream_build_mask
    call SpiRamWriteU8
    lds r18,stream_build_control
    sts spy_device_context,r18
    call spy_owned_render
    sts stream_build_status,r24
.global owned_render_done
owned_render_done:
    rjmp stream_ready
.Ltest_copy_segment:
    clr r24
    movw r22,r16
    ldi r20,lo8(spy_source_ram)
    ldi r21,hi8(spy_source_ram)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    ldi r26,lo8(spy_source_ram)
    ldi r27,hi8(spy_source_ram)
    movw r22,r14
    ldi r18,32
.Ltest_copy_byte:
    ld r20,X+
    ldi r24,1
    call SpiRamWriteU8
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    dec r18
    brne .Ltest_copy_byte
    movw r14,r22
    subi r16,lo8(-32)
    sbci r17,hi8(-32)
    ldi r18,32
    sub r12,r18
    sbc r13,r1
    mov r18,r12
    or r18,r13
    brne .Ltest_copy_segment
    ret
