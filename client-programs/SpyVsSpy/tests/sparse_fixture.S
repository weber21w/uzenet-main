/* Bare native compositor fixture. Full source RAM remains at $0100..$08FF;
 * reserve the future 1025-byte lookup area before caller-owned line scratch.
 * The host supplies original ROM bytes/state, never deployed screen assets. */
#include <avr/io.h>
#include "../src/sparse_config.h"
.section .bss
.global sparse_lut_guard,sparse_workspace,sparse_guard,sparse_kind,sparse_control,sparse_mask,sparse_y,sparse_status,sparse_length
sparse_lut_guard: .skip 1025
sparse_workspace: .skip SPY_SPARSE_BYTES
sparse_guard: .skip 16
sparse_kind: .skip 1
sparse_control: .skip 1
sparse_mask: .skip 1
sparse_y: .skip 1
sparse_status: .skip 1
sparse_length: .skip 1
.section .text.main,"ax",@progbits
.global main,sparse_ready,sparse_run,sparse_done
main:
    cli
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
sparse_ready:
    nop
sparse_run:
    ldi r24,lo8(sparse_workspace)
    ldi r25,hi8(sparse_workspace)
    lds r18,sparse_kind
    tst r18
    breq .Lsparse_line
    cpi r18,2
    breq .Lsparse_palette
    call spy_sparse_encode
    rjmp .Lsparse_complete
.Lsparse_palette:
    ldi r24,lo8(sparse_lut_guard)
    ldi r25,hi8(sparse_lut_guard)
    lds r22,sparse_mask
    call spy_sparse_palette
    rjmp .Lsparse_complete
.Lsparse_line:
    lds r22,sparse_control
    lds r20,sparse_mask
    lds r18,sparse_y
    call spy_sparse_line
.Lsparse_complete:
    sts sparse_status,r24
    sts sparse_length,r22
sparse_done:
    rjmp sparse_run
