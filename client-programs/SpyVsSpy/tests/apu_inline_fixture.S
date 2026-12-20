#include <avr/io.h>
#include "../src/apu_inline.h"
.section .bss
.global inline_state,inline_guard,reference_state,reference_guard,inline_count,inline_mode
.global inline_input,inline_output
inline_state: .skip SPY_INLINE_BYTES
inline_guard: .skip 16
reference_state: .skip SPY_INLINE_BYTES
reference_guard: .skip 16
inline_count: .skip 1
inline_mode: .skip 1
inline_input: .skip 32*SPY_INLINE_BYTES
inline_output: .skip 32*60
/* Test-only state for the unchanged upstream mixer, with PCM disabled. */
.global PcmEnabled,PcmRunMask,PcmBank,PcmPosition,PcmPhase,PcmLast,PcmBusHolds,sync_pulse
PcmEnabled: .skip 1
PcmRunMask: .skip 1
PcmBank: .skip 1
PcmPosition: .skip 2
PcmPhase: .skip 1
PcmLast: .skip 1
PcmBusHolds: .skip 1
sync_pulse: .skip 1
#include "../data/tests/apu-inline/reference_aliases.inc"
.section .text.main,"ax",@progbits
.global main,inline_ready,inline_run,inline_done
main:
    cli
    /* Finish the boot environment's pending SPI status-read sequence before
     * testing that the synthesis stage itself leaves the bus untouched. */
    in r0,_SFR_IO_ADDR(SPSR)
    in r0,_SFR_IO_ADDR(SPDR)
    ldi r24,1
    sts _SFR_MEM_ADDR(TCCR1B),r24
    ldi r24,lo8(inline_state)
    ldi r25,hi8(inline_state)
    call spy_inline_reset
inline_ready:
    nop
inline_run:
    lds r4,inline_count
    ldi r24,lo8(inline_input)
    mov r8,r24
    ldi r24,hi8(inline_input)
    mov r9,r24
    ldi r24,lo8(inline_output)
    mov r6,r24
    ldi r24,hi8(inline_output)
    mov r7,r24
.Linline_case:
    movw r26,r8
    ldi r28,lo8(inline_state)
    ldi r29,hi8(inline_state)
    ldi r30,lo8(reference_state)
    ldi r31,hi8(reference_state)
    ldi r18,SPY_INLINE_BYTES
.Linline_seed:
    ld r19,X+
    st Y+,r19
    st Z+,r19
    dec r18
    brne .Linline_seed
    movw r8,r26
    ldi r18,0xa5
    out _SFR_IO_ADDR(PORTA),r18
    ldi r18,0xa4
    out _SFR_IO_ADDR(PORTB),r18
    ldi r18,0x5a
    out _SFR_IO_ADDR(PORTD),r18
    ldi r18,0x67
    sts _SFR_MEM_ADDR(OCR2A),r18
    ldi r24,lo8(inline_state)
    ldi r25,hi8(inline_state)
    lds r18,inline_mode
    tst r18
    brne .Linline_emit
    lds r12,_SFR_MEM_ADDR(TCNT1L)
    lds r13,_SFR_MEM_ADDR(TCNT1H)
    call spy_inline_sample
    rjmp .Linline_after_sample
.Linline_emit:
    lds r12,_SFR_MEM_ADDR(TCNT1L)
    lds r13,_SFR_MEM_ADDR(TCNT1H)
    call spy_inline_output
    rjmp .Linline_after_sample
.Linline_after_sample:
    lds r18,_SFR_MEM_ADDR(TCNT1L)
    lds r19,_SFR_MEM_ADDR(TCNT1H)
    sub r18,r12
    sbc r19,r13
    movw r30,r6
    adiw r30,56
    st Z+,r18
    st Z,r19
    movw r30,r6
    adiw r30,48
    st Z+,r24
    lds r18,_SFR_MEM_ADDR(OCR2A)
    st Z+,r18
    in r18,_SFR_IO_ADDR(PORTA)
    st Z+,r18
    in r18,_SFR_IO_ADDR(PORTB)
    st Z+,r18
    in r18,_SFR_IO_ADDR(PORTD)
    st Z+,r18
    in r18,_SFR_IO_ADDR(SPDR)
    st Z+,r18
    in r18,_SFR_IO_ADDR(SPCR)
    st Z+,r18
    in r18,_SFR_IO_ADDR(SPSR)
    st Z+,r18
    movw r30,r6
    ldi r26,lo8(inline_state)
    ldi r27,hi8(inline_state)
    ldi r18,SPY_INLINE_BYTES
.Linline_copy_native:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Linline_copy_native
    ldi ZL,2
    lds r12,_SFR_MEM_ADDR(TCNT1L)
    lds r13,_SFR_MEM_ADDR(TCNT1H)
    call update_sound
    lds r18,_SFR_MEM_ADDR(TCNT1L)
    lds r19,_SFR_MEM_ADDR(TCNT1H)
    sub r18,r12
    sbc r19,r13
    movw r30,r6
    adiw r30,58
    st Z+,r18
    st Z,r19
    movw r30,r6
    adiw r30,24
    ldi r26,lo8(reference_state)
    ldi r27,hi8(reference_state)
    ldi r18,SPY_INLINE_BYTES
.Linline_copy_reference:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Linline_copy_reference
    movw r30,r6
    adiw r30,60
    movw r6,r30
    dec r4
    breq inline_done
    rjmp .Linline_case
inline_done:
    rjmp inline_run
