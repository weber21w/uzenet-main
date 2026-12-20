/* Isolated native queue/transport exerciser. Fill is a bounded foreground
 * equivalent of the raster receiver: it advances only the armed write slot.
 * No active pixel deadlines or game integration are claimed by this fixture. */
#include <avr/io.h>
#include "../src/row_queue.h"
.section .bss
.global queue_lut,queue_storage,queue_state,queue_guard,queue_command
.global queue_quota,queue_base,queue_address,queue_bank,queue_status,queue_length
.global queue_pointer,queue_spi_status
.global queue_batch_status
queue_lut: .skip 1025
/* Extra128 bytes allow testing all low-seven-bit base alignments. */
queue_storage: .skip SPY_ROW_QUEUE_STORAGE+128
queue_state: .skip SPY_ROW_QUEUE_BYTES
queue_guard: .skip 16
queue_command: .skip 1
queue_quota: .skip 1
queue_base: .skip 2
queue_address: .skip 2
queue_bank: .skip 1
queue_status: .skip 1
queue_length: .skip 1
queue_pointer: .skip 2
queue_spi_status: .skip 1
queue_batch_status: .skip 7
.section .text.main,"ax",@progbits
.global main,queue_ready,queue_run,queue_done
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
queue_ready:
    nop
queue_run:
    in r18,_SFR_IO_ADDR(SPSR)
    in r18,_SFR_IO_ADDR(SPDR)
    ldi r24,lo8(queue_state)
    ldi r25,hi8(queue_state)
    lds r18,queue_command
    cpi r18,6
    brlo .Lqueue_dispatch
    rjmp .Lqueue_batch
.Lqueue_dispatch:
    cpi r18,1
    breq .Lqueue_begin
    cpi r18,2
    breq .Lqueue_fill
    cpi r18,3
    breq .Lqueue_publish
    cpi r18,4
    breq .Lqueue_take
    cpi r18,5
    breq .Lqueue_start
    lds r22,queue_base
    lds r23,queue_base+1
    call spy_row_queue_init
    rjmp .Lqueue_result_zero
.Lqueue_begin:
    call spy_row_queue_begin
    clr r20
    mov r20,r22
    clr r22
    clr r23
    rjmp .Lqueue_result
.Lqueue_publish:
    call spy_row_queue_publish
    rjmp .Lqueue_result_zero
.Lqueue_take:
    call spy_row_queue_take
    rjmp .Lqueue_result
.Lqueue_start:
    lds r24,queue_bank
    lds r22,queue_address
    lds r23,queue_address+1
    call spy_sparse_prefetch_begin
    clr r24
    rjmp .Lqueue_result_zero
.Lqueue_fill:
    lds r22,queue_quota
    call .Lqueue_fill_bytes
    mov r20,r22
    clr r22
    clr r23
    rjmp .Lqueue_result
.Lqueue_fill_bytes:
    lds r18,queue_state+SPY_ROW_QUEUE_BUSY
    ldi r24,SPY_ROW_QUEUE_FAULT
    cpi r18,SPY_ROW_QUEUE_FAULT
    breq .Lqueue_fill_error
    ldi r24,SPY_ROW_QUEUE_IDLE
    tst r18
    breq .Lqueue_fill_error
    ldi r24,7
    tst r22
    breq .Lqueue_fill_error
    cpi r22,129
    brsh .Lqueue_fill_error
    lds r19,queue_state+SPY_ROW_QUEUE_REMAINING
    ldi r24,SPY_ROW_QUEUE_PENDING
    tst r19
    breq .Lqueue_fill_error
    cp r22,r19
    brlo .Lqueue_fill_count
    mov r22,r19
.Lqueue_fill_count:
    lds r24,queue_state+SPY_ROW_QUEUE_POINTER
    lds r25,queue_state+SPY_ROW_QUEUE_POINTER+1
    call spy_spi_pipeline_read
    sts queue_state+SPY_ROW_QUEUE_POINTER,r26
    sts queue_state+SPY_ROW_QUEUE_POINTER+1,r27
    lds r19,queue_state+SPY_ROW_QUEUE_REMAINING
    sub r19,r22
    sts queue_state+SPY_ROW_QUEUE_REMAINING,r19
    ret
.Lqueue_fill_error:
    clr r22
    ret
.macro QUEUE_CONTEXT
    ldi r24,lo8(queue_state)
    ldi r25,hi8(queue_state)
.endm
.Lqueue_batch:
    cpi r18,6
    brne .Lqueue_batch_flow
    /* One complete interior split experiment. Return every intermediate API
     * status so host checks cannot silently accept premature publication. */
    call spy_row_queue_begin
    sts queue_batch_status,r24
    lds r22,queue_quota
    call .Lqueue_fill_bytes
    sts queue_batch_status+1,r24
    QUEUE_CONTEXT
    call spy_row_queue_publish
    sts queue_batch_status+2,r24
    QUEUE_CONTEXT
    call spy_row_queue_take
    sts queue_batch_status+3,r24
    ldi r22,128
    call .Lqueue_fill_bytes
    sts queue_batch_status+4,r24
    QUEUE_CONTEXT
    call spy_row_queue_publish
    sts queue_batch_status+5,r24
    QUEUE_CONTEXT
    call spy_row_queue_take
    sts queue_batch_status+6,r24
    rjmp .Lqueue_result
.Lqueue_batch_flow:
    /* Acquire the next complete row, then fill/publish a successor in the
     * freed slot. The displayed slot is retained throughout all partial reads.
     * This foreground test sequence is not an active scanline schedule. */
    call spy_row_queue_take
    tst r24
    brne .Lqueue_result
    push r20
    push r22
    push r23
    QUEUE_CONTEXT
    call spy_row_queue_begin
    tst r24
    brne .Lqueue_batch_restore
.Lqueue_batch_read:
    lds r22,queue_quota
    call .Lqueue_fill_bytes
    tst r24
    brne .Lqueue_batch_restore
    lds r18,queue_state+SPY_ROW_QUEUE_REMAINING
    tst r18
    brne .Lqueue_batch_read
    QUEUE_CONTEXT
    call spy_row_queue_publish
.Lqueue_batch_restore:
    pop r23
    pop r22
    pop r20
    rjmp .Lqueue_result
.Lqueue_result_zero:
    clr r20
    clr r22
    clr r23
.Lqueue_result:
    sts queue_status,r24
    sts queue_length,r20
    sts queue_pointer,r22
    sts queue_pointer+1,r23
    in r18,_SFR_IO_ADDR(SPSR)
    sts queue_spi_status,r18
queue_done:
    rjmp queue_run
