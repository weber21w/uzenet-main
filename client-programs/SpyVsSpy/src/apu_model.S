/* Deterministic native NTSC APU status/length/frame-counter core.
 * Caller supplies 48-byte state in r25:r24. All entries preserve r2-r17/Y/r1=0.
 * reset: power-reset state, including pending 3-cycle frame-counter reset.
 * write: r23:r22=register, r20=value. r24=0/2 (unsupported DMC enable/address).
 * status: r20=open-bus byte; r22=status, r24=0. Bit 5 comes from open bus.
 * advance: r23:r22=elapsed source CPU clocks, r22=quarter ticks, r23=half ticks,
 *          r24=0. No wall clock, SPI, waveform, or source opcode execution.
 * State includes delayed length/halt updates, 4017 reset, IRQ clear and parity
 * for rollback. Registers 4010..13 are retained; DMC enable is unsupported.
 */
#include "source_abi.h"
#include "apu_model.h"
SPUBLIC spy_apu_reset,.Lreset
SPUBLIC spy_apu_write,.Lwrite
SPUBLIC spy_apu_status,.Lstatus
.section .text.spy_apu_advance,"ax",@progbits
.global spy_apu_advance
spy_apu_advance:
    push r10
    push r11
    SENTER
    movw r28,r14
    movw r16,r22
    clr r10
    clr r11
    call .Ladvance
    mov r22,r10
    mov r23,r11
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    ret

.section .progmem.spy_apu_hardware,"a",@progbits
/* Hardware length table, not game artwork/music data. */
.Llengths:
    .byte 10,254,20,2,40,4,80,6,160,8,60,10,14,12,26,14
    .byte 12,16,24,18,48,20,96,22,192,24,72,26,16,28,32,30
.Levents:
    .word 7457,14913,22371,29828,29829,29830
    .word 7457,14913,22371,29829,37281,37282

.section .text.spy_apu_model,"ax",@progbits
.Lreset:
    movw r26,r14
    ldi r18,SPY_APU_STATE_BYTES
.Lzero:
    st X+,r1
    dec r18
    brne .Lzero
    movw r28,r14
    ldi r18,3
    std Y+SPY_APU_WRITE_DELAY,r18
    clr r24
    ret
.Lunsupported:
    ldi r24,2
    ret
.Lwrite:
    movw r28,r14
    cpi r23,0x40
    breq .Lwrite_page
    rjmp .Lunsupported
.Lwrite_page:
    cpi r22,0x14
    brlo .Lwrite_register
    cpi r22,0x15
    breq .Lenable
    cpi r22,0x17
    breq .Lframe_write
    rjmp .Lunsupported
.Lframe_write:
    std Y+SPY_APU_WRITE_VALUE,r20
    ldd r18,Y+SPY_APU_PARITY
    subi r18,lo8(-3)
    std Y+SPY_APU_WRITE_DELAY,r18
    clr r18
    sbrc r20,6
    inc r18
    std Y+SPY_APU_INHIBIT,r18
    tst r18
    breq .Lwrite_done
    std Y+SPY_APU_IRQ,r1
    std Y+SPY_APU_IRQ_CLEAR_DELAY,r1
.Lwrite_done:
    clr r24
    ret
.Lenable:
    sbrc r20,4
    rjmp .Lunsupported
    mov r18,r20
    andi r18,15
    std Y+SPY_APU_ENABLED,r18
    movw r26,r14
    adiw r26,SPY_APU_LENGTHS
    ldi r19,4
.Lenable_next:
    sbrs r18,0
    st X,r1
    adiw r26,1
    lsr r18
    dec r19
    brne .Lenable_next
    clr r24
    ret
.Lwrite_register:
    movw r26,r14
    add r26,r22
    adc r27,r1
    st X,r20
    cpi r22,16
    brsh .Lwrite_done
    mov r16,r22
    lsr r16
    lsr r16
    mov r18,r22
    andi r18,3
    breq .Lhalt_write
    cpi r18,3
    breq .Lreload_write
    rjmp .Lwrite_done
/* New halt becomes active after the next APU cycle, following any length tick. */
.Lhalt_write:
    call .Lbit
    ldd r19,Y+SPY_APU_NEW_HALT
    mov r21,r18
    com r21
    and r19,r21
    ldd r21,Y+SPY_APU_HALT
    and r21,r18
    clr r22
    cpi r16,2
    breq .Ltriangle_halt
    sbrc r20,5
    mov r22,r18
    rjmp .Lhalt_compare
.Ltriangle_halt:
    sbrc r20,7
    mov r22,r18
.Lhalt_compare:
    eor r21,r22
    or r19,r21
    std Y+SPY_APU_NEW_HALT,r19
    clr r24
    ret
.Lreload_write:
    call .Lbit
    ldd r19,Y+SPY_APU_ENABLED
    and r19,r18
    breq .Lwrite_done
    mov r18,r20
    lsr r18
    lsr r18
    lsr r18
    ldi r30,lo8(.Llengths)
    ldi r31,hi8(.Llengths)
    add r30,r18
    adc r31,r1
    lpm r19,Z
    movw r26,r14
    adiw r26,SPY_APU_RELOADS
    add r26,r16
    adc r27,r1
    st X,r19
    sbiw r26,SPY_APU_RELOADS-SPY_APU_LENGTHS
    ld r19,X
    adiw r26,SPY_APU_PREVIOUS-SPY_APU_LENGTHS
    st X,r19
    clr r24
    ret
.Lbit:
    ldi r18,1
    mov r19,r16
.Lbit_loop:
    tst r19
    breq .Lbit_done
    lsl r18
    dec r19
    rjmp .Lbit_loop
.Lbit_done:
    ret
.Lstatus:
    movw r28,r14
    ldd r22,Y+SPY_APU_IRQ
    andi r20,0x20
    or r22,r20
    ldi r18,1
    movw r26,r14
    adiw r26,SPY_APU_LENGTHS
    ldi r19,4
.Lstatus_channel:
    ld r21,X+
    tst r21
    breq .Lstatus_next
    or r22,r18
.Lstatus_next:
    lsl r18
    dec r19
    brne .Lstatus_channel
    ldd r18,Y+SPY_APU_IRQ
    tst r18
    breq .Lstatus_done
    ldd r18,Y+SPY_APU_IRQ_CLEAR_DELAY
    tst r18
    brne .Lstatus_done
    ldd r18,Y+SPY_APU_PARITY
    inc r18
    std Y+SPY_APU_IRQ_CLEAR_DELAY,r18
.Lstatus_done:
    clr r24
    ret
/* Resolve next event's absolute phase into r23:r22. */
.Levent_phase:
    ldd r18,Y+SPY_APU_STEP
    lsl r18
    ldd r19,Y+SPY_APU_MODE
    tst r19
    breq .Levent_table
    subi r18,lo8(-12)
.Levent_table:
    ldi r30,lo8(.Levents)
    ldi r31,hi8(.Levents)
    add r30,r18
    adc r31,r1
    lpm r22,Z+
    lpm r23,Z
    ret
.Ladvance:
    mov r18,r16
    or r18,r17
    brne .Ladvance_more
    clr r24
    ret
.Ladvance_more:
    call .Levent_phase
    ldd r18,Y+SPY_APU_PHASE
    ldd r19,Y+SPY_APU_PHASE+1
    sub r22,r18
    sbc r23,r19
    movw r12,r22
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
    breq .Lchoose_clear
    ldi r18,1
    mov r12,r18
    clr r13
.Lchoose_clear:
    ldd r18,Y+SPY_APU_IRQ_CLEAR_DELAY
    tst r18
    breq .Lchoose_remaining
    cp r18,r12
    cpc r1,r13
    brsh .Lchoose_remaining
    mov r12,r18
    clr r13
.Lchoose_remaining:
    cp r16,r12
    cpc r17,r13
    brsh .Ladvance_chunk
    movw r12,r16
.Ladvance_chunk:
    sub r16,r12
    sbc r17,r13
    ldd r18,Y+SPY_APU_PHASE
    ldd r19,Y+SPY_APU_PHASE+1
    add r18,r12
    adc r19,r13
    std Y+SPY_APU_PHASE,r18
    std Y+SPY_APU_PHASE+1,r19
    ldd r18,Y+SPY_APU_PARITY
    mov r19,r12
    andi r19,1
    eor r18,r19
    std Y+SPY_APU_PARITY,r18
    ldd r18,Y+SPY_APU_IRQ_CLEAR_DELAY
    tst r18
    breq .Lcheck_event
    sub r18,r12
    std Y+SPY_APU_IRQ_CLEAR_DELAY,r18
    brne .Lcheck_event
    std Y+SPY_APU_IRQ,r1
.Lcheck_event:
    call .Levent_phase
    ldd r18,Y+SPY_APU_PHASE
    ldd r19,Y+SPY_APU_PHASE+1
    cp r22,r18
    cpc r23,r19
    brne .Lpending_frame
    ldd r18,Y+SPY_APU_STEP
    cpi r18,3
    brlo .Levent_tick
    ldd r19,Y+SPY_APU_MODE
    tst r19
    brne .Levent_tick
    ldi r19,0x40
    std Y+SPY_APU_IRQ,r19
    std Y+SPY_APU_IRQ_CLEAR_DELAY,r1
    cpi r18,5
    brne .Levent_tick
    ldd r19,Y+SPY_APU_INHIBIT
    tst r19
    breq .Levent_tick
    std Y+SPY_APU_IRQ,r1
.Levent_tick:
    cpi r18,0
    breq .Lquarter_event
    cpi r18,2
    breq .Lquarter_event
    cpi r18,1
    breq .Lhalf_event
    cpi r18,4
    brne .Levent_next
.Lhalf_event:
    call .Lclock_half
    rjmp .Levent_next
.Lquarter_event:
    call .Lclock_quarter
.Levent_next:
    ldd r18,Y+SPY_APU_STEP
    inc r18
    cpi r18,6
    brne .Levent_store
    clr r18
    std Y+SPY_APU_PHASE,r1
    std Y+SPY_APU_PHASE+1,r1
.Levent_store:
    std Y+SPY_APU_STEP,r18
.Lpending_frame:
    ldd r18,Y+SPY_APU_WRITE_DELAY
    tst r18
    breq .Lblock_clock
    dec r18
    std Y+SPY_APU_WRITE_DELAY,r18
    brne .Lblock_clock
    ldd r18,Y+SPY_APU_WRITE_VALUE
    clr r19
    sbrc r18,7
    inc r19
    std Y+SPY_APU_MODE,r19
    std Y+SPY_APU_WRITE_VALUE,r1
    std Y+SPY_APU_PHASE,r1
    std Y+SPY_APU_PHASE+1,r1
    std Y+SPY_APU_STEP,r1
    tst r19
    breq .Lblock_clock
    call .Lclock_half
.Lblock_clock:
    ldd r18,Y+SPY_APU_BLOCK_CLOCK
    tst r18
    breq .Lcommit_next
    dec r18
    std Y+SPY_APU_BLOCK_CLOCK,r18
.Lcommit_next:
    call .Lcommit
    rjmp .Ladvance
/* A half frame also clocks the quarter-frame units. Return counts to the
 * future waveform engine; this core implements status/length feedback only. */
.Lclock_half:
    ldd r18,Y+SPY_APU_BLOCK_CLOCK
    tst r18
    brne .Lclock_done
    inc r11
    movw r26,r14
    adiw r26,SPY_APU_LENGTHS
    ldd r18,Y+SPY_APU_HALT
    ldi r19,4
.Lhalf_channel:
    ld r20,X
    tst r20
    breq .Lhalf_next
    sbrc r18,0
    rjmp .Lhalf_next
    dec r20
    st X,r20
.Lhalf_next:
    adiw r26,1
    lsr r18
    dec r19
    brne .Lhalf_channel
    rjmp .Lquarter_add
.Lclock_quarter:
    ldd r18,Y+SPY_APU_BLOCK_CLOCK
    tst r18
    brne .Lclock_done
.Lquarter_add:
    inc r10
    ldi r18,2
    std Y+SPY_APU_BLOCK_CLOCK,r18
.Lclock_done:
    ret
/* Deferred reload succeeds only if the old length survived this clock.
 * Apply halt changes after the clock, preserving the hardware edge races. */
.Lcommit:
    clr r22
.Lcommit_channel:
    movw r26,r14
    adiw r26,SPY_APU_RELOADS
    add r26,r22
    adc r27,r1
    ld r18,X
    tst r18
    breq .Lcommit_halt
    st X,r1
    adiw r26,SPY_APU_PREVIOUS-SPY_APU_RELOADS
    ld r19,X
    sbiw r26,SPY_APU_PREVIOUS-SPY_APU_LENGTHS
    ld r20,X
    cp r19,r20
    brne .Lcommit_halt
    st X,r18
.Lcommit_halt:
    inc r22
    cpi r22,4
    brne .Lcommit_channel
    ldd r18,Y+SPY_APU_HALT
    ldd r19,Y+SPY_APU_NEW_HALT
    eor r18,r19
    std Y+SPY_APU_HALT,r18
    std Y+SPY_APU_NEW_HALT,r1
    ret
