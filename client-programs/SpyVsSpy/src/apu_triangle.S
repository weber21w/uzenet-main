/* Native triangle linear-counter semantics, pinned Mesen TriangleChannel.h.
 * All: r25:r24=2-byte context; clobber r18/r24/Z/flags, retain all other GPRs.
 * r1 must be zero. reset/restart/tick return r24=0.
 * tick: r22=raw $4008. gate: r20=current length, returns r24=1 iff the
 * hardware sequencer may advance. The closed gate holds phase/output.
 * Clock binding and waveform progression remain the caller's responsibility.
 */
#include "apu_triangle.h"
.section .text.spy_triangle_reset,"ax",@progbits
.global spy_triangle_reset
spy_triangle_reset:
    movw r30,r24
    st Z,r1
    std Z+SPY_TRI_LINEAR_RELOAD,r1
    clr r24
    ret
.section .text.spy_triangle_restart,"ax",@progbits
.global spy_triangle_restart
spy_triangle_restart:
    movw r30,r24
    ldi r18,1
    std Z+SPY_TRI_LINEAR_RELOAD,r18
    clr r24
    ret
.section .text.spy_triangle_tick,"ax",@progbits
.global spy_triangle_tick
spy_triangle_tick:
    movw r30,r24
    ldd r18,Z+SPY_TRI_LINEAR_RELOAD
    tst r18
    breq .Ltri_count
    mov r18,r22
    andi r18,0x7f
    st Z,r18
    rjmp .Ltri_clear
.Ltri_count:
    ld r18,Z
    tst r18
    breq .Ltri_clear
    dec r18
    st Z,r18
.Ltri_clear:
    sbrs r22,7
    std Z+SPY_TRI_LINEAR_RELOAD,r1
    clr r24
    ret
.section .text.spy_triangle_gate,"ax",@progbits
.global spy_triangle_gate
spy_triangle_gate:
    movw r30,r24
    clr r24
    tst r20
    breq .Ltri_gate_done
    ld r18,Z
    tst r18
    breq .Ltri_gate_done
    inc r24
.Ltri_gate_done:
    ret
