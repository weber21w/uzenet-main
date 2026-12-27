/* Both ports are read together: sixteen bits for pads, thirty-two when either
 * port has a mouse. At 28.63636 MHz: >=12 us latch, >=8 us before the first
 * clock, >8 us between reads, >=16 us at the button/motion boundary.
 * Interrupts may extend these minima; compatibility never relies on that.
 * Cursor-overlay clearing, packet initialization and menu/signature decoding
 * occupy settling time. WolfInputPoll clears wolf_overlay on every call. */
#include <avr/io.h>
.macro DELAY cycles
    ldi r16,(\cycles / 3)
.Ldelay143\@:
    dec r16
    brne .Ldelay143\@
    .rept (\cycles % 3)
    nop
    .endr
.endm
.macro READ_BIT pin,lo,hi
    clc
    sbrs r15,\pin
    sec
    ror \hi
    ror \lo
.endm
.section .bss.wolf_controller_reset,"aw",@nobits
wolf_reset_players: .space 1
.section .data.wolf_aim,"aw",@progbits
wolf_aim:
    .byte 96,64,32,0,0,32,88,8,160,64,32,0,0,32,88,8
.section .text.WolfInputReset,"ax",@progbits
.global WolfInputReset
.type WolfInputReset,@function
WolfInputReset:
    sts wolf_reset_players,r24
    ret
.size WolfInputReset,.-WolfInputReset
.section .text.WolfInputPoll,"ax",@progbits
.global WolfInputPoll
.type WolfInputPoll,@function
WolfInputPoll:
    .irp reg,2,3,4,5,14,15,16,17,28,29
    push r\reg
    .endr
    movw r28,r24
    lds r17,wolf_reset_players
    tst r17
    breq .Lpoll_begin
    sts wolf_reset_players,r1
    ldi r30,lo8(wolf_aim)
    ldi r31,hi8(wolf_aim)
    ldi r18,120
    ldi r19,160
    cpi r17,2
    brne .Lreset_centers
    mov r20,r18
    mov r18,r19
    mov r19,r20
.Lreset_centers:
    ldi r17,2
.Lreset_aim:
    st Z+,r18
    ldi r16,72
    st Z+,r16
    ldi r16,32
    st Z+,r16
    st Z+,r1
    st Z+,r1
    st Z+,r16
    ldi r16,88
    st Z+,r16
    ldi r16,8
    st Z+,r16
    mov r18,r19
    dec r17
    brne .Lreset_aim
.Lpoll_begin:
    sbi _SFR_IO_ADDR(PORTA),3
    sbi _SFR_IO_ADDR(PORTA),2
    /* Useful work during latch-high, included in the minimum pulse width. */
    clr r18
    clr r19
    clr r20
    clr r21
    clr r22
    clr r23
    clr r24
    clr r25
    /* This field needs a cleared overlay anyway. Its 128 stores hold latch
     * high for >22 us, replacing the old pure delay without extra work. */
    ldi r30,lo8(wolf_overlay)
    ldi r31,hi8(wolf_overlay)
    ldi r16,128
.Lclear_overlay:
    st Z+,r1
    dec r16
    brne .Lclear_overlay
    cbi _SFR_IO_ADDR(PORTA),2
    ldi r16,16
    mov r14,r16
    /* 87 + the first DELAY 143, plus instructions: >8 us after latch fall. */
    ldi r16,29
.Lfirst_clock:
    dec r16
    brne .Lfirst_clock
.Lbuttons:
    DELAY 143
    cbi _SFR_IO_ADDR(PORTA),3
    lpm
    lpm
    in r15,_SFR_IO_ADDR(PINA)
    READ_BIT 0,r18,r19
    READ_BIT 1,r20,r21
    sbi _SFR_IO_ADDR(PORTA),3
    DELAY 83
    dec r14
    brne .Lbuttons
    /* Raw up/down edges are only needed by the local mode chooser.
     * Store in the HUD's unscanned spare byte; wire profiles stay 1..6. */
    lds r16,wolf_scene
    tst r16
    brne .Lmenu_keys_done
    mov r16,r18
    swap r16
    andi r16,3
    mov r17,r20
    swap r17
    andi r17,3
    lsl r17
    lsl r17
    or r16,r17
    sts wolf_menu_keys,r16
.Lmenu_keys_done:
    /* Decode completed buttons while a Hyperkin prepares motion data. */
    clr r16
    sbrc r19,7
    ori r16,1
    sbrc r21,7
    ori r16,2
    sts wolf_mouse_ports,r16
    tst r16
    breq .Ldecode_ports
    DELAY 203
    ldi r16,16
    mov r14,r16
.Lmotion:
    DELAY 143
    cbi _SFR_IO_ADDR(PORTA),3
    lpm
    lpm
    in r15,_SFR_IO_ADDR(PINA)
    lsl r22
    rol r23
    sbrs r15,0
    ori r22,1
    lsl r24
    rol r25
    sbrs r15,1
    ori r24,1
    sbi _SFR_IO_ADDR(PORTA),3
    DELAY 83
    dec r14
    brne .Lmotion
.Ldecode_ports:
    .irp reg,18,19,20,21,22,23,24,25
    push r\reg
    .endr
    movw r2,r18
    movw r4,r22
    lds r17,wolf_aim_speed
    andi r17,7
    mov r22,r17
    ldi r24,lo8(wolf_aim)
    ldi r25,hi8(wolf_aim)
    call WolfInputProfile
    movw r18,r28
    movw r22,r2
    movw r20,r4
    ldi r24,lo8(wolf_aim)
    ldi r25,hi8(wolf_aim)
    call WolfInputDecode
    inc r17
    std Y+3,r17
    .irp reg,25,24,23,22,21,20,19,18
    pop r\reg
    .endr
    movw r2,r20
    movw r4,r24
    adiw r28,4
    lds r17,wolf_aim_speed
    lsr r17
    lsr r17
    lsr r17
    andi r17,7
    mov r22,r17
    ldi r24,lo8(wolf_aim+8)
    ldi r25,hi8(wolf_aim+8)
    call WolfInputProfile
    movw r18,r28
    movw r22,r2
    movw r20,r4
    ldi r24,lo8(wolf_aim+8)
    ldi r25,hi8(wolf_aim+8)
    call WolfInputDecode
    inc r17
    std Y+3,r17
    .irp reg,29,28,17,16,15,14,5,4,3,2
    pop r\reg
    .endr
    ret
.size WolfInputPoll,.-WolfInputPoll
