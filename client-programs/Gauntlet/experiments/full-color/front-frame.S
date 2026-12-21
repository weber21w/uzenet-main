/* Fixed 240x224 menu entry for the register-saving kernel ISR. Existing
 * frontend loaders, palette effects, cursor, mouth and wipe descriptors keep
 * their layouts. Two spare menu-cache gaps are descriptor line buffers.
 * Kernel CTC and all interrupt vectors remain active between pictures.
 */
#include <avr/io.h>
#ifndef FC_FRONT_ENTRY_WAIT
#define FC_FRONT_ENTRY_WAIT 1090
#endif
#include "raster-wait.h"
.section .text.FullColorFrontFrame,"ax",@progbits
.global FullColorFrontFrame,FullColorFrontFrameExit
.type FullColorFrontFrame,@function
FullColorFrontFrame:
    clr r2
    ldi r16,3
    mov r11,r16
    lds r12,fc_front_address
    lds r7,fc_front_address+1
    lds r6,fc_front_address+2
    ldi r30,lo8(fc_front_map_rows)
    ldi r31,hi8(fc_front_map_rows)
    lpm r4,Z+
    lpm r5,Z+
    lpm r18,Z+
    lpm r19,Z+
    movw r8,r30
    movw r30,r4
    ldi r26,0xe1
    ldi r27,12
    ldi r24,31
1:  ld r16,Z+
    st X+,r16
    dec r24
    brne 1b
    movw r4,r18
    ldi r20,0xe1
    ldi r21,13
    ldi r16,12
    mov r14,r16
    ldi r16,224
    mov r1,r16
    clr r25
    fc_wait FC_FRONT_ENTRY_WAIT-FC_DISPATCH_CYCLES
.Lfront_frame_line:
    call FullColorFrontLine
    dec r1
    brne .Lfront_frame_line
    nop
    /* The SPI mixer lowers SYNC three cycles after its entry. Match that
     * position when returning to the kernel's ordinary HSYNC routine. */
FullColorFrontFrameExit:
    jmp fc_frame_finish
.size FullColorFrontFrame,.-FullColorFrontFrame
