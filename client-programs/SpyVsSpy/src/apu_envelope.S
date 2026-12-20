/* Native pulse/noise envelope semantics from pinned Mesen ApuEnvelope.h:
 * SHA-256 04e24352ad23351b9b673f2158c3de750fc97f72a07d081915680f5e8ecd2b9d.
 * Original game controls requiring envelopes include $4000=$8F, $4004=$07
 * and $400C=$0A. This engine is not a replacement game sound sequencer.
 *
 * All entries: r25:r24=3-byte context; clobber r18/r24/Z/flags, retain every
 * other GPR including r1 and Y/X. r1 must be zero. reset/restart/tick return
 * r24=0; volume returns r24=amplitude. No I/O or global allocation.
 * tick: one actual quarter clock, r22=raw control, r20=current applied halt.
 * volume: r22=raw control, r20=current length (zero mutes).
 * Applied halt is separate from a just-written control's pending bit 5;
 * the existing native length core owns that delayed-write behavior.
 * Source-time quarter-clock binding and the output frontend remain separate.
 */
#include "apu_envelope.h"
.section .text.spy_envelope_reset,"ax",@progbits
.global spy_envelope_reset
spy_envelope_reset:
    movw r30,r24
    st Z,r1
    std Z+SPY_ENVELOPE_DIVIDER,r1
    std Z+SPY_ENVELOPE_DECAY,r1
    clr r24
    ret
.section .text.spy_envelope_restart,"ax",@progbits
.global spy_envelope_restart
spy_envelope_restart:
    movw r30,r24
    ldi r18,1
    st Z,r18
    clr r24
    ret
.section .text.spy_envelope_tick,"ax",@progbits
.global spy_envelope_tick
spy_envelope_tick:
    movw r30,r24
    ld r18,Z
    tst r18
    breq .Lenvelope_count
    st Z,r1
    ldi r18,15
    std Z+SPY_ENVELOPE_DECAY,r18
    rjmp .Lenvelope_period
.Lenvelope_count:
    ldd r18,Z+SPY_ENVELOPE_DIVIDER
    dec r18
    std Z+SPY_ENVELOPE_DIVIDER,r18
    brpl .Lenvelope_done
    mov r18,r22
    andi r18,15
    std Z+SPY_ENVELOPE_DIVIDER,r18
    ldd r18,Z+SPY_ENVELOPE_DECAY
    tst r18
    breq .Lenvelope_loop
    dec r18
    std Z+SPY_ENVELOPE_DECAY,r18
    rjmp .Lenvelope_done
.Lenvelope_loop:
    tst r20
    breq .Lenvelope_done
    ldi r18,15
    std Z+SPY_ENVELOPE_DECAY,r18
    rjmp .Lenvelope_done
.Lenvelope_period:
    mov r18,r22
    andi r18,15
    std Z+SPY_ENVELOPE_DIVIDER,r18
.Lenvelope_done:
    clr r24
    ret
.section .text.spy_envelope_volume,"ax",@progbits
.global spy_envelope_volume
spy_envelope_volume:
    movw r30,r24
    tst r20
    breq .Lenvelope_silent
    sbrs r22,4
    rjmp .Lenvelope_dynamic
    mov r24,r22
    andi r24,15
    ret
.Lenvelope_dynamic:
    ldd r24,Z+SPY_ENVELOPE_DECAY
    ret
.Lenvelope_silent:
    clr r24
    ret
