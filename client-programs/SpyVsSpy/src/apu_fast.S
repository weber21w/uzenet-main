/* Exact no-event fast path for the48-byte source APU counter model.
 * Preserve original deferred reload/halt/reset/IRQ behavior through fallback.
 * Only a stable interval strictly before the next frame event can bypass it.
 * Same advance ABI and all48 state bytes, including parity; no waveform.
 */
#include "apu_model.h"
.section .progmem.spy_fast_apu_events,"a",@progbits
.Lowned_apu_events:
    .word 7457,14913,22371,29828,29829,29830
    .word 7457,14913,22371,29829,37281,37282
.section .text.__wrap_spy_apu_advance,"ax",@progbits
.global __wrap_spy_apu_advance
__wrap_spy_apu_advance:
    push r28
    push r29
    movw r28,r24
    movw r26,r22
    ldd r18,Y+SPY_APU_NEW_HALT
    ldd r19,Y+SPY_APU_RELOADS
    or r18,r19
    ldd r19,Y+SPY_APU_RELOADS+1
    or r18,r19
    ldd r19,Y+SPY_APU_RELOADS+2
    or r18,r19
    ldd r19,Y+SPY_APU_RELOADS+3
    or r18,r19
    ldd r19,Y+SPY_APU_WRITE_DELAY
    or r18,r19
    ldd r19,Y+SPY_APU_BLOCK_CLOCK
    or r18,r19
    ldd r19,Y+SPY_APU_IRQ_CLEAR_DELAY
    or r18,r19
    brne .Lowned_apu_fallback
    ldd r18,Y+SPY_APU_STEP
    cpi r18,6
    brsh .Lowned_apu_fallback
    lsl r18
    ldd r19,Y+SPY_APU_MODE
    cpi r19,2
    brsh .Lowned_apu_fallback
    tst r19
    breq .Lowned_apu_table
    subi r18,lo8(-12)
.Lowned_apu_table:
    ldi r30,lo8(.Lowned_apu_events)
    ldi r31,hi8(.Lowned_apu_events)
    add r30,r18
    adc r31,r1
    lpm r22,Z+
    lpm r23,Z
    ldd r18,Y+SPY_APU_PHASE
    ldd r19,Y+SPY_APU_PHASE+1
    sub r22,r18
    sbc r23,r19
    brcs .Lowned_apu_fallback
    cp r26,r22
    cpc r27,r23
    brsh .Lowned_apu_fallback
.global spy_fast_apu_stable
spy_fast_apu_stable:
    add r18,r26
    adc r19,r27
    std Y+SPY_APU_PHASE,r18
    std Y+SPY_APU_PHASE+1,r19
    ldd r18,Y+SPY_APU_PARITY
    mov r19,r26
    andi r19,1
    eor r18,r19
    std Y+SPY_APU_PARITY,r18
    clr r22
    clr r23
    clr r24
    pop r29
    pop r28
    ret
.Lowned_apu_fallback:
    movw r22,r26
    pop r29
    pop r28
    jmp __real_spy_apu_advance
