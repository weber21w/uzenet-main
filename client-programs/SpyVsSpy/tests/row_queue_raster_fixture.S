/* Qualify the split handoff's register/state contract and constant cost.
 * Instructions execute outside scanout; no beam/deadline claim follows. */
#include <avr/io.h>
#include "../src/row_queue.h"
#include "../src/row_queue_raster.inc"
.section .bss
.global raster_queue_lut,raster_queue_storage,raster_queue_state,raster_queue_guard
.global raster_queue_command,raster_queue_status,raster_queue_pointer,raster_queue_length
raster_queue_lut: .skip 1025
raster_queue_storage: .skip SPY_ROW_QUEUE_STORAGE
raster_queue_state: .skip SPY_ROW_QUEUE_BYTES
raster_queue_guard: .skip 16
raster_queue_command: .skip 1
raster_queue_status: .skip 1
raster_queue_pointer: .skip 2
raster_queue_length: .skip 1
.section .text.main,"ax",@progbits
.global main,raster_queue_ready,raster_queue_run,raster_queue_done
main:
    cli
raster_queue_ready:
    nop
raster_queue_run:
    lds r18,raster_queue_command
    cpi r18,1
    breq .Lraster_queue_peek
    cpi r18,2
    breq .Lraster_queue_commit
    cpi r18,3
    breq .Lraster_queue_publish
    ldi r24,lo8(raster_queue_state)
    ldi r25,hi8(raster_queue_state)
    call spy_row_queue_take
    sts raster_queue_status,r24
    sts raster_queue_length,r20
    rjmp .Lraster_queue_result
.Lraster_queue_peek:
    call spy_row_queue_raster_peek
    rjmp .Lraster_queue_result
.Lraster_queue_commit:
    call spy_row_queue_raster_commit
    rjmp .Lraster_queue_result
.Lraster_queue_publish:
    push r0
    push r22
    push r23
    ldi r24,lo8(raster_queue_state)
    ldi r25,hi8(raster_queue_state)
    call spy_row_queue_publish
    pop r23
    pop r22
    pop r0
    sts raster_queue_status,r24
.Lraster_queue_result:
    sts raster_queue_pointer,r22
    sts raster_queue_pointer+1,r23
raster_queue_done:
    rjmp raster_queue_run
.section .text.spy_row_queue_raster_peek,"ax",@progbits
.global spy_row_queue_raster_peek
spy_row_queue_raster_peek:
    SPY_ROW_QUEUE_PEEK raster_queue_state,raster_queue_storage
    ret
.section .text.spy_row_queue_raster_commit,"ax",@progbits
.global spy_row_queue_raster_commit
spy_row_queue_raster_commit:
    SPY_ROW_QUEUE_COMMIT raster_queue_state
    ret
