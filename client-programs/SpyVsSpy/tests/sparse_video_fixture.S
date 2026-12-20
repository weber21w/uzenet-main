/* Host loads native-produced packed rows, never deployment screen assets. */
#include <avr/io.h>
.section .bss
.global sparse_video_mask,sparse_video_status
sparse_video_mask: .skip 1
sparse_video_status: .skip 1
.section .text.main,"ax",@progbits
.global main,sparse_video_ready,sparse_video_armed
main:
    cli
    sts render_lines_count,r1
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
sparse_video_ready:
    ldi r24,lo8(spy_sparse_video_lut)
    ldi r25,hi8(spy_sparse_video_lut)
    lds r22,sparse_video_mask
    call spy_sparse_palette
    sts sparse_video_status,r24
    call spy_sparse_video_prime
sparse_video_armed:
    ldi r24,240
    sts render_lines_count,r24
    sei
.Lsparse_video_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Lsparse_video_wait
