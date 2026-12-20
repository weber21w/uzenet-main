/* Cold allocation/startup from the prior fixture. Mode0 runs the native
 * allocator through every row, saving header/refill/count transport probes.
 * Mode1 calls init alone for malformed input tests. No host row intervention.
 */
#define spy_mux_foreground spy_mux_stream_fixture_run
#define spy_mux_background_row spy_mux_stream_init
#include "mux_foreground_fixture.S"
#include "../src/mux_stream_plan.h"
.section .text.spy_mux_stream_fixture_run,"ax",@progbits
.global spy_mux_stream_fixture_run
spy_mux_stream_fixture_run:
    SPARSE_ENTER
    call spy_mux_stream_init
    tst r24
    SPARSE_FAR_NE .Lmux_stream_fixture_error
    clr r2
    ldi r18,lo8(SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    mov r6,r18
    ldi r18,hi8(SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    mov r7,r18
.Lmux_stream_fixture_row:
    movw r24,r14
    mov r22,r2
    call spy_mux_stream_row
    tst r24
    SPARSE_FAR_NE .Lmux_stream_fixture_missing
    mov r17,r22
    movw r22,r6
    ldi r24,1
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamWriteFrom
    movw r22,r6
    subi r22,lo8(-8)
    sbci r23,hi8(-8)
    ldi r24,1
    SPARSE_PTR r20,r21,132
    mov r18,r17
    clr r19
    call SpiRamWriteFrom
    movw r22,r6
    subi r22,lo8(-43)
    sbci r23,hi8(-43)
    ldi r24,1
    mov r20,r17
    call SpiRamWriteU8
    ldi r18,92
    add r6,r18
    adc r7,r1
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lmux_stream_fixture_row
    clr r24
.Lmux_stream_fixture_missing:
    mov r22,r2
    clr r23
    SPARSE_LEAVE
.Lmux_stream_fixture_error:
    clr r22
    clr r23
    SPARSE_LEAVE
