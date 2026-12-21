/* Foreground general-purpose SPI wrappers, normal AVR-GCC entry ABI.
 * The private guard preserves r18..r24 so the SPI arguments stay live.
 * No new SRAM, interrupt masks, SPI instructions or raster-height changes.
 */
#include <avr/io.h>
#if SFA2_ASM_BUS
.section .bss.audio_bus_waits,"aw",@nobits
.global audio_bus_waits
audio_bus_waits: .space 2
.section .text.AudioBusGuard,"ax",@progbits
.global AudioBusGuard
.type AudioBusGuard,@function
/* Count r19:r18. Clobbers r0,r25,X,Z and flags, including T.
 * Full signed 16-bit bounds match C promotions even for unusual rendering
 * parameters; the byte margin deliberately wraps after 2+(count>>6).
 * T marks the one counter increment per wait. Interrupts preserve SREG.
 */
AudioBusGuard:
    lds r0,walk_ready
    tst r0
    brne 1f
    ret
1:  lds r0,sync_phase
    tst r0
    brne 1f
    ret
1:  mov r25,r19
    lsl r25
    lsl r25
    mov r30,r18
    swap r30
    lsr r30
    lsr r30
    andi r30,3
    or r25,r30
    subi r25,-2
    clt
.Lbus_guard_test:
    lds r0,sync_phase
    tst r0
    breq .Lbus_guard_return
    ldi r26,252
    clr r27
    lds r0,first_render_line
    sub r26,r0
    sbc r27,r1
    lds r0,render_lines_count
    sub r26,r0
    sbc r27,r1
    lds r0,sync_pulse
    cp r0,r26
    cpc r1,r27
    brlt .Lbus_guard_return
    ldi r30,252
    clr r31
    lds r0,first_render_line
    sub r30,r0
    sbc r31,r1
    add r30,r25
    adc r31,r1
    lds r0,sync_pulse
    cp r30,r0
    cpc r31,r1
    brlt .Lbus_guard_return
    brts .Lbus_guard_test
    set
    lds r26,audio_bus_waits
    lds r27,audio_bus_waits+1
    adiw r26,1
    sts audio_bus_waits+1,r27
    sts audio_bus_waits,r26
    rjmp .Lbus_guard_test
.Lbus_guard_return:
    ret
.size AudioBusGuard,.-AudioBusGuard

.section .text.AudioBusWait,"ax",@progbits
.global AudioBusWait
.type AudioBusWait,@function
AudioBusWait:
    movw r18,r24
    jmp AudioBusGuard
.size AudioBusWait,.-AudioBusWait

.macro BUS_TRANSFER name,target
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
    call AudioBusGuard
    ldi r25,1
    sts walk_busy,r25
    call \target
    sts walk_busy,r1
    ret
.size \name,.-\name
.endm
BUS_TRANSFER AudioRead,SpiRamReadInto
BUS_TRANSFER AudioWrite,SpiRamWriteFrom

.section .text.AudioBlit,"ax",@progbits
.global AudioBlit
.type AudioBlit,@function
AudioBlit:
    clr r19
    call AudioBusGuard
    ldi r25,1
    sts walk_busy,r25
    call WalkSpiBlit
    sts walk_busy,r1
    ret
.size AudioBlit,.-AudioBlit
#endif
