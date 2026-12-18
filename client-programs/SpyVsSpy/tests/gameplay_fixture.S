/* Batch oracle. Input records and expected state mutations come from executing
 * the original ROM on a desktop 6502. This fixture executes production AVR
 * helper source and checks exact changed bytes, return values, and a CRC guard
 * over all non-stack source RAM. No simulation logic lives in this fixture.
 */
#include "../src/state_access.h"
.section .bss
.global oracle_state,oracle_status,oracle_remaining,oracle_reason
#if SPY_BANKED_STATE
/* Match the storage-enabled title's actual phase-shared SRAM addresses. */
.global spy_oam,spy_line_admission,spy_sd_context,spy_sd_buffer
.set spy_oam,0xd1c
.set spy_line_admission,0xe34
.set spy_sd_context,spy_line_admission
.set spy_sd_buffer,0x100
.set oracle_state,0
#else
oracle_state: .skip 2048
#endif
oracle_status: .skip 1
oracle_reason: .skip 1
oracle_remaining: .skip 2
.section .progmem.oracle,"a",@progbits
oracle_vectors:
    .incbin "../data/tests/gameplay-vectors.bin"

.macro CRC_BYTE source
    eor r25,\source
    ldi r22,8
.Lcrc_bit\@:
    lsl r24
    rol r25
    brcc .Lcrc_no_xor\@
    eor r24,r18
    eor r25,r19
.Lcrc_no_xor\@:
    dec r22
    brne .Lcrc_bit\@
.endm

.section .text.main,"ax",@progbits
.global main,oracle_done,oracle_state_ready
main:
    cli
    clr r1
#if SPY_BANKED_STATE
    call spy_sd_init
    tst r24
    breq .Lsd_ready
    ldi r18,5
    rjmp .Lfail
.Lsd_ready:
    call spy_ram_init
    cpi r24,2
    brsh oracle_state_ready
    ldi r18,6
    rjmp .Lfail
#endif
oracle_state_ready:
    ldi r30,lo8(oracle_vectors)
    ldi r31,hi8(oracle_vectors)
    lpm r16,Z+
    lpm r17,Z+
    movw r28,r30
.Lcase:
    movw r30,r28
    lpm r12,Z+                  /* routine selector */
    lpm r18,Z+                  /* initial state seed */
    lpm r13,Z+                  /* input patch count */
    movw r28,r30
#if SPY_BANKED_STATE
    clr r22
    clr r23
    ldi r24,1
    call SpiRamSeqWriteStart
    ldi r20,lo8(2048)
    ldi r21,hi8(2048)
.Lspi_seed:
    sbrc r12,7
    lpm r18,Z+
    mov r24,r18
    call SpiRamSeqWriteU8
    sbrs r12,7
    subi r18,lo8(-37)
    subi r20,1
    sbci r21,0
    brne .Lspi_seed
    call SpiRamSeqWriteEnd
    sbrs r12,7
    rjmp .Lspi_seeded
    mov r18,r12
    andi r18,127
    mov r12,r18
.Lspi_seeded:
    movw r28,r30
    rjmp .Lseed_done
#else
    ldi r26,lo8(oracle_state)
    ldi r27,hi8(oracle_state)
    ldi r24,lo8(2048)
    ldi r25,hi8(2048)
    sbrs r12,7                  /* captured states contain literal RAM */
    rjmp .Lseed
.Lliteral:
    lpm r18,Z+
    st X+,r18
    sbiw r24,1
    brne .Lliteral
    mov r18,r12
    andi r18,127
    mov r12,r18
    movw r28,r30
    rjmp .Lpatches_done
.Lseed:
    st X+,r18
    subi r18,lo8(-37)
    sbiw r24,1
    brne .Lseed
#endif
.Lseed_done:
    movw r30,r28
    tst r13
    breq .Lpatches_done
.Lpatch:
    lpm r26,Z+
    lpm r27,Z+
    subi r26,lo8(-(oracle_state))
    sbci r27,hi8(-(oracle_state))
    lpm r18,Z+
#if SPY_BANKED_STATE
    movw r22,r26
    mov r20,r18
    ldi r24,1
    call SpiRamWriteU8
#else
    st X,r18
#endif
    dec r13
    brne .Lpatch
.Lpatches_done:
    movw r28,r30
#if SPY_BANKED_STATE
    call spy_state_load
    ldi r24,lo8(SPY_STATE_ZP)
    ldi r25,hi8(SPY_STATE_ZP)
#else
    ldi r24,lo8(oracle_state)
    ldi r25,hi8(oracle_state)
#endif
    mov r18,r12
    cpi r18,0
    brne .Lnot_motion
    call spy_motion_8950
    rjmp .Lreturned
.Lnot_motion:
    cpi r18,1
    brne .Lnot_animation
    call spy_animation_89b9
    rjmp .Lreturned
.Lnot_animation:
    cpi r18,2
    brne .Lnot_clock
    call spy_clock_8341
    rjmp .Lreturned
.Lnot_clock:
    cpi r18,3
    brne .Lnot_clock_init
    call spy_clock_init_82e7
    rjmp .Lreturned
.Lnot_clock_init:
    cpi r18,4
    brne .Lnot_input
    call spy_input_e050
    rjmp .Lreturned
.Lnot_input:
    cpi r18,5
    brne .Lnot_boundary
    call spy_boundary_da55
    rjmp .Lreturned
.Lnot_boundary:
    call spy_reject_daac
.Lreturned:
    mov r13,r24                 /* explicit native return contract */
#if SPY_BANKED_STATE
    call spy_state_commit
    clr r22
    clr r23
    ldi r24,1
    call SpiRamSeqReadStart
#endif
    ldi r26,lo8(oracle_state)
    ldi r27,hi8(oracle_state)
    ldi r20,lo8(2048)
    ldi r21,hi8(2048)
    ldi r24,255
    ldi r25,255
    ldi r18,0x21
    ldi r19,0x10
.Lcrc:
    /* Original call-stack writes have no native state-image counterpart. */
    cpi r26,lo8(oracle_state+0x1e0)
    brne .Lcrc_read
    cpi r27,hi8(oracle_state+0x1e0)
    brne .Lcrc_read
#if SPY_BANKED_STATE
    push r24
    push r25
    ldi r23,32
.Lskip_stack:
    call SpiRamSeqReadU8
    dec r23
    brne .Lskip_stack
    pop r25
    pop r24
#endif
    adiw r26,32
    subi r20,32
    sbci r21,0
.Lcrc_read:
#if SPY_BANKED_STATE
    push r24
    push r25
    call SpiRamSeqReadU8
    mov r23,r24
    pop r25
    pop r24
    adiw r26,1
#else
    ld r23,X+
#endif
    CRC_BYTE r23
    subi r20,1
    sbci r21,0
    brne .Lcrc
#if SPY_BANKED_STATE
    push r25
    call SpiRamSeqReadEnd
    pop r25
#endif
    movw r30,r28
    lpm r18,Z+
    lpm r19,Z+
    cp r24,r18
    cpc r25,r19
    breq .Lcrc_matches
    ldi r18,2
    rjmp .Lfail
.Lcrc_matches:
    lpm r18,Z+
    cp r13,r18
    breq .Lreturn_matches
    ldi r18,3
    rjmp .Lfail
.Lreturn_matches:
    lpm r20,Z+
    lpm r21,Z+                  /* exact output mutation count */
    mov r18,r20
    or r18,r21
    breq .Lexact_done
.Lexact:
    lpm r26,Z+
    lpm r27,Z+
    subi r26,lo8(-(oracle_state))
    sbci r27,hi8(-(oracle_state))
    lpm r18,Z+
#if SPY_BANKED_STATE
    movw r22,r26
    ldi r24,1
    call SpiRamReadU8
    mov r19,r24
#else
    ld r19,X
#endif
    cp r18,r19
    breq .Lexact_matches
    ldi r18,4
    rjmp .Lfail
.Lexact_matches:
    subi r20,1
    sbci r21,0
    brne .Lexact
.Lexact_done:
    movw r28,r30
    subi r16,1
    sbci r17,0
    breq .Lpassed
    rjmp .Lcase
.Lpassed:
    ldi r18,1
    sts oracle_status,r18
    rjmp oracle_done
.Lfail:
    sts oracle_reason,r18
    ldi r18,2
    sts oracle_status,r18
    sts oracle_remaining,r16
    sts oracle_remaining+1,r17
oracle_done:
    rjmp oracle_done
