/* SRAM-only 240x192 pause image, no HUD overlay, using the existing compact
 * gameplay pixels/timed line/world loop. Caller is the kernel's saving ISR.
 * Converted pause palette/map/cache must already be published. The frame
 * primes its own descriptor buffers; no SPI is used by the pause raster.
 */
#include <avr/io.h>
#include "raster-wait.h"
#ifndef FC_PRIME_FIXED_ZERO
#error Pause frame requires the fixed-zero prime-rows variant
#endif
#ifndef FC_PAUSE_ENTRY_WAIT
#define FC_PAUSE_ENTRY_WAIT 1082
#endif
.section .text.FullColorPauseFrame,"ax",@progbits
.global FullColorPauseFrame
.type FullColorPauseFrame,@function
FullColorPauseFrame:
    ldi r30,0
    ldi r31,1
    movw r10,r30
    ldi r30,0x21
    ldi r31,5
    movw r14,r30
    clr r25
    ldi r22,hi8(FC_FLASH_TILES)
    ldi r23,6
    call fc_prime_rows
    ldi r24,192
    mov r1,r24
    ldi r20,lo8(pm(fc0_runtime))
    ldi r21,hi8(pm(fc0_runtime))
    /* Let the counted loop RET directly into the shared frame epilogue.
     * AVR CALL pushes low PC byte then high byte; preserve that order.
     * Pushing here keeps this setup outside the timed visible interval. */
    ldi r24,lo8(pm(fc_frame_finish))
    push r24
    ldi r24,hi8(pm(fc_frame_finish))
    push r24
    fc_wait FC_PAUSE_ENTRY_WAIT-FC_DISPATCH_CYCLES
    jmp fc_world_loop
.size FullColorPauseFrame,.-FullColorPauseFrame
