/* Source-derived game state routines. All code is native AVR assembly.
 * C ABI: r25:r24 points to a source-addressed 2 KiB state image. Only these
 * functions' documented offsets are required; the flat image is presently
 * used by the flat oracle. SPY_BANKED_STATE builds map the known hot ranges
 * to phase-shared renderer scratch backed by canonical external SPI RAM.
 * The pointer and all call-saved AVR registers are preserved internally.
 * Emulated 6502 CPU flags/registers are not the interface between helpers.
 */
#include "state_access.h"
.section .progmem.spy_animation,"a",@progbits
spy_animation_window:
    .incbin "../data/animation-window.bin"
spy_timer_window:
    .incbin "../data/timer-window.bin"
spy_boundary_table:
    .incbin "../data/boundary-table.bin"

.macro SPY_ENTER
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r14,r24
    movw r28,r24
.endm
.macro SPY_LEAVE
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.endm

/* $8950..$898B: prepare candidate positions for both spies. */
.section .text.spy_motion_8950,"ax",@progbits
.global spy_motion_8950
.type spy_motion_8950,@function
spy_motion_8950:
    SPY_ENTER
    adiw r28,0x1d
    ldi r16,2
.Lmotion_player:
    ldd r18,Y+0                  /* $1D+X: active/dead flags */
    sbrs r18,7
    rjmp .Lmotion_next
    sbrc r18,2
    rjmp .Lmotion_next
    ldd r18,Y+9                  /* $26+X: action flags */
    andi r18,3
    brne .Lmotion_next
    ldd r18,Y+1
    std Y+3,r18
    ldd r18,Y+2
    std Y+4,r18
    ldd r18,Y+26                 /* $37+X */
    tst r18
    brne .Lmotion_next
    ldd r24,Y+8                  /* $25+X */
    sbrs r24,5
    rjmp .Lmotion_next
    ldd r18,Y+10                 /* $27+X */
    tst r18
    brne .Lmotion_next
    movw r26,r14
    adiw r26,0x1b
    st X+,r24
    call spy_direction_8990
    st X,r24                    /* source $1C scratch result */
    cpi r24,255
    breq .Lmotion_next
    mov r22,r24
    movw r24,r28
    adiw r24,1
    /* Original $899B changes candidate $1E/$1F, after copying their
     * pre-step values into $20/$21. Preserve that exact source ordering. */
    call spy_step_899b
.Lmotion_next:
    adiw r28,32
    dec r16
    brne .Lmotion_player
    clr r24
    SPY_LEAVE
.size spy_motion_8950,.-spy_motion_8950

/* $89B9..$8A18: animation selection for both spies, then $51 += $1D. */
.section .text.spy_animation_89b9,"ax",@progbits
.global spy_animation_89b9
.type spy_animation_89b9,@function
spy_animation_89b9:
    SPY_ENTER
    adiw r28,0x1d
    ldi r16,2
.Lanimation_player:
    ldd r18,Y+10
    tst r18
    brne .Lanimation_next
    clr r17                     /* default table $8914 */
    ldd r24,Y+8
    sbrs r24,5
    rjmp .Lanimation_direction
    ldd r18,Y+16                 /* $2D+X: animation phase */
    inc r18
    andi r18,15
    std Y+16,r18
    ldi r17,4                   /* $8918 */
    cpi r18,8
    brlo .Lanimation_direction
    ldi r17,8                   /* $891C */
.Lanimation_direction:
    movw r26,r14
    adiw r26,0x1b
    st X+,r24
    call spy_direction_8990
    st X,r24
    ldi r30,lo8(spy_animation_window)
    ldi r31,hi8(spy_animation_window)
    add r30,r24
    adc r31,r1
    add r30,r17
    adc r31,r1
    lpm r18,Z
    std Y+20,r18                /* $31+X */
.Lanimation_next:
    adiw r28,32
    dec r16
    brne .Lanimation_player
    movw r26,r14
    subi r26,lo8(-0x51)
    sbci r27,hi8(-0x51)
    ld r18,X
    subi r18,lo8(-0x1d)
    st X,r18
    clr r24
    SPY_LEAVE
.size spy_animation_89b9,.-spy_animation_89b9

/* $835F/$83B3 share one native implementation. X points to the first
 * ASCII timer digit ($0406 or $0400); r24 is the corresponding player flags.
 * Crucially, BRPL follows the subtraction N bit, not signed-overflow ordering.
 */
.section .text.spy_decrement_timer,"ax",@progbits
.type spy_decrement_timer,@function
spy_decrement_timer:
    sbrc r24,2
    ret
    adiw r26,4
    ld r18,X
    dec r18
    st X,r18
    cpi r18,0x30
    brpl .Ltimer_return
    ldi r18,0x39
    st X,r18
    sbiw r26,1
    ld r18,X
    dec r18
    st X,r18
    cpi r18,0x30
    brpl .Ltimer_return
    ldi r18,0x35
    st X,r18
    sbiw r26,2
    ld r18,X
    dec r18
    st X,r18
    cpi r18,0x30
    brpl .Ltimer_return
    ldi r18,0x39
    st X,r18
    sbiw r26,1
    ld r18,X
    dec r18
    st X,r18
    cpi r18,0x30
    brpl .Ltimer_return
    ldi r18,0x30
    st X+,r18
    st X+,r18
    adiw r26,1                  /* retain separator at digit offset 2 */
    st X+,r18
    st X,r18
    ori r24,4
.Ltimer_return:
    ret
.size spy_decrement_timer,.-spy_decrement_timer

/* $8341 logical countdown effects. r24 returns 1 when the source would
 * call the HUD update $8407, or 0 when its N-bit gate skips. That rendering
 * service is an explicit caller responsibility, not silently executed here.
 */
.section .text.spy_clock_8341,"ax",@progbits
.global spy_clock_8341
.type spy_clock_8341,@function
spy_clock_8341:
    SPY_ENTER
    ldd r18,Y+12
    cpi r18,0x3c
    brmi .Lclock_skipped
    std Y+12,r1
    SPY_STATE_PTR r26,r27,0x406
    ldd r24,Y+0x3d
    call spy_decrement_timer
    std Y+0x3d,r24
    SPY_STATE_PTR r26,r27,0x400
    ldd r24,Y+0x1d
    call spy_decrement_timer
    std Y+0x1d,r24
    ldi r24,1
    SPY_LEAVE
.Lclock_skipped:
    clr r24
    SPY_LEAVE
.size spy_clock_8341,.-spy_clock_8341

/* $82E7..$8340 timer initialization, same explicit HUD-update return ABI. */
.section .text.spy_clock_init_82e7,"ax",@progbits
.global spy_clock_init_82e7
.type spy_clock_init_82e7,@function
spy_clock_init_82e7:
    SPY_ENTER
    SPY_STATE_PTR r26,r27,0x7af
    ld r18,X
    cpi r18,2
    breq .Ltimer_fifteen
    SPY_STATE_PTR r26,r27,0x5d
    ld r18,X
    lsl r18                     /* original 8-bit ASL/X wrap */
    ldi r30,lo8(spy_timer_window)
    ldi r31,hi8(spy_timer_window)
    add r30,r18
    adc r31,r1
    lpm r18,Z+
    lpm r19,Z
    rjmp .Ltimer_init_digits
.Ltimer_fifteen:
    ldi r18,0x31
    ldi r19,0x35
.Ltimer_init_digits:
    SPY_STATE_PTR r26,r27,0x400
    st X,r18
    adiw r26,6
    st X,r18
    sbiw r26,5
    st X,r19
    adiw r26,6
    st X,r19
    ldi r18,0x3a
    sbiw r26,5
    st X,r18
    adiw r26,6
    st X,r18
    ldi r18,0x30
    sbiw r26,5
    st X+,r18
    st X,r18
    adiw r26,5
    st X+,r18
    st X,r18
    ldi r18,0x80
    sbiw r26,5
    st X,r18                    /* offset $0405 */
    adiw r26,6
    st X,r18                    /* offset $040B */
    std Y+12,r18
    ldi r24,1
    SPY_LEAVE
.size spy_clock_init_82e7,.-spy_clock_init_82e7

/* $E050..$E0C3: choose human/AI input for both spies and update held
 * action/direction bits. A changed direction first clears movement; holding
 * the same nibble sets it unless inventory/action $2A equals $0D. Preserve
 * the source's zero-direction behavior and $0D/$0E scratch writes too. */
.section .text.spy_input_e050,"ax",@progbits
.global spy_input_e050
.type spy_input_e050,@function
spy_input_e050:
    SPY_ENTER
    adiw r28,0x1d
    ldi r16,2
    clr r17
.Linput_player:
    movw r26,r14
    adiw r26,9
    add r26,r17
    adc r27,r1
    ld r18,X                    /* $09/$0A: human pad */
    movw r26,r14
    subi r26,lo8(-0x6a)
    sbci r27,hi8(-0x6a)
    add r26,r17
    adc r27,r1
    ld r19,X                    /* $6A/$6B: AI pad */
    movw r26,r14
    adiw r26,13
    st X+,r18
    st X,r19
    ldd r20,Y+0
    sbrc r20,0
    mov r18,r19
    movw r30,r14
    subi r30,lo8(-0xe6)
    sbci r31,hi8(-0xe6)
    add r30,r17
    adc r31,r1
    st Z,r18                    /* $E6/$E7: chosen source pad */
    mov r19,r18
    andi r19,0xc0
    ldd r20,Y+8
    or r20,r19
    std Y+8,r20
    mov r19,r20
    andi r19,15
    sbiw r26,1
    st X,r19                    /* $0D: old direction nibble */
    andi r18,15
    cp r18,r19
    breq .Linput_same
    andi r20,0xdf
    std Y+8,r20
    tst r18
    breq .Linput_next
    st X,r18
    andi r20,0xf0
    or r20,r18
    std Y+8,r20
    rjmp .Linput_next
.Linput_same:
    ldd r18,Y+13
    cpi r18,13
    breq .Linput_next
    ori r20,0x20
    std Y+8,r20
.Linput_next:
    adiw r28,32
    inc r17
    dec r16
    brne .Linput_player
    movw r26,r14
    subi r26,lo8(-0x6a)
    sbci r27,hi8(-0x6a)
    st X+,r1
    st X,r1
    clr r24
    SPY_LEAVE
.size spy_input_e050,.-spy_input_e050

/* $DA55..$DAA5: room silhouette boundary test for both candidate positions.
 * Original BMI/BPL comparisons test the wrapped subtraction's N bit. Keep
 * that behavior even for coordinates outside ordinary room bounds. */
.section .text.spy_boundary_da55,"ax",@progbits
.global spy_boundary_da55
.type spy_boundary_da55,@function
spy_boundary_da55:
    SPY_ENTER
    adiw r28,0x1d
    ldi r16,2
.Lboundary_player:
    clr r17
    ldd r18,Y+1
    cpi r18,0x40
    brmi .Lboundary_region
    inc r17
    cpi r18,0x90
    brmi .Lboundary_region
    inc r17
.Lboundary_region:
    ldi r30,lo8(spy_boundary_table)
    ldi r31,hi8(spy_boundary_table)
    add r30,r17
    adc r31,r1
    lpm r19,Z
    adiw r30,3
    lpm r21,Z
    add r18,r19
    ldd r20,Y+2
    add r20,r21
    movw r26,r14
    adiw r26,13
    st X,r18                    /* $0D: adjusted X */
    adiw r26,4
    st X,r20                    /* $11: adjusted Y */
    tst r17
    breq .Lboundary_left
    cpi r17,1
    breq .Lboundary_middle
    subi r18,0x50
    rjmp .Lboundary_compare
.Lboundary_left:
    ldi r19,0x80
    sub r19,r18
    mov r18,r19
    rjmp .Lboundary_compare
.Lboundary_middle:
    ldi r18,0x40
.Lboundary_compare:
    sub r18,r20
    brpl .Lboundary_blocked
    ldd r18,Y+2
    subi r18,lo8(-4)
    cpi r18,0x70
    brmi .Lboundary_next
.Lboundary_blocked:
    ldd r18,Y+0
    ori r18,0x10
    std Y+0,r18
.Lboundary_next:
    adiw r28,32
    dec r16
    brne .Lboundary_player
    clr r24
    SPY_LEAVE
.size spy_boundary_da55,.-spy_boundary_da55

/* $DAAC..$DAD0: save flags to $0420+X, then reject a blocked candidate
 * using the exact pre-step $20/$21 coordinates and clear movement. */
.section .text.spy_reject_daac,"ax",@progbits
.global spy_reject_daac
.type spy_reject_daac,@function
spy_reject_daac:
    SPY_ENTER
    adiw r28,0x1d
    SPY_STATE_PTR r26,r27,0x420
    ldi r16,2
.Lreject_player:
    ldd r18,Y+0
    st X,r18
    sbrs r18,4
    rjmp .Lreject_next
    andi r18,0xef
    std Y+0,r18
    ldd r18,Y+8
    andi r18,0xdf
    std Y+8,r18
    ldd r18,Y+3
    std Y+1,r18
    ldd r18,Y+4
    std Y+2,r18
.Lreject_next:
    adiw r28,32
    adiw r26,32
    dec r16
    brne .Lreject_player
    clr r24
    SPY_LEAVE
.size spy_reject_daac,.-spy_reject_daac
