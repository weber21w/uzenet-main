/* Message scheduling/expiry and native popup countdowns. No private SRAM.
 * Original C and tables remain the independent reference. */
#include "joust_asm_offsets.h"
.text
.section .text.ClearHudDisplayStringBuffer,"ax",@progbits
.global ClearHudDisplayStringBuffer
ClearHudDisplayStringBuffer:
    ldi r30,lo8(ram+JO_HudDisplayStringBuffer)
    ldi r31,hi8(ram+JO_HudDisplayStringBuffer)
    ldi r24,12
    rcall .Mzero
    ldi r30,lo8(ram+JO_MessageIds)
    ldi r31,hi8(ram+JO_MessageIds)
    ldi r24,6
    rcall .Mzero
    ldi r18,255
    ldi r30,lo8(ram+JO_MessageLine0Enable)
    ldi r31,hi8(ram+JO_MessageLine0Enable)
    .rept 4
    st Z+,r18
    .endr
    ldi r30,lo8(ram+JO_MessageLine0Timer)
    ldi r31,hi8(ram+JO_MessageLine0Timer)
    .rept 4
    st Z+,r18
    .endr
    ldi r30,lo8(ram+JO_ScorePopup_ActiveTimerBase)
    ldi r31,hi8(ram+JO_ScorePopup_ActiveTimerBase)
    ldi r24,12
    rjmp .Mzero

.section .text.joust_message_zero,"ax",@progbits
.Mzero:
    st Z+,r1
    dec r24
    brne .Mzero
    ret

.section .text.DisplayGameMessage,"ax",@progbits
.global DisplayGameMessage
DisplayGameMessage:
    cpi r24,19
    brsh .Mschedule_done
    ldi r30,lo8(.Mlines)
    ldi r31,hi8(.Mlines)
    add r30,r24
    adc r31,r1
    lpm r18,Z
    ldi r30,lo8(ram+JO_MessageLine0Enable)
    ldi r31,hi8(ram+JO_MessageLine0Enable)
    add r30,r18
    adc r31,r1
    st Z,r24
.Mschedule_done:
    ret

.section .text.ManageMessageTimers,"ax",@progbits
.global ManageMessageTimers
/* Unroll admission so idle pending lines need only five cycles each.
 * The display helper preserves r20/r22/r23 and all ABI-saved registers. */
.macro MADMIT line
    lds r24,ram+JO_MessageLine0Enable+\line
    sbrc r24,7
    rjmp .Mnext\@
    lds r18,ram+JO_MessageLine0Timer+\line
    sbrs r18,7
    rjmp .Mnext\@
    rcall .Mdisplay
    ldi r18,255
    sts ram+JO_MessageLine0Enable+\line,r18
.Mnext\@:
.endm
ManageMessageTimers:
    MADMIT 3
    MADMIT 2
    MADMIT 1
    MADMIT 0
    ldi r20,3
    ldi r30,lo8(ram+JO_MessageLine0Timer+3)
    ldi r31,hi8(ram+JO_MessageLine0Timer+3)
.Mtimer:
    ld r18,Z
    sbrc r18,7
    rjmp .Mtimer_next
    dec r18
    st Z,r18
    brne .Mtimer_next
    movw r22,r30
    mov r18,r20
    ldi r30,lo8(ram+JO_MessageIds)
    ldi r31,hi8(ram+JO_MessageIds)
    add r30,r18
    adc r31,r1
    st Z,r1
    movw r30,r22
.Mtimer_next:
    sbiw r30,1
    dec r20
    brpl .Mtimer
    ret

/* Message in r24; invalid 19..127 retain the old state. Store a ROM ID.
 * Wave digits are captured at publication; zero tens starts blank. */
.Mdisplay:
    cpi r24,19
    brsh .Mdisplay_done
    ldi r30,lo8(.Mlines)
    ldi r31,hi8(.Mlines)
    add r30,r24
    adc r31,r1
    lpm r18,Z
    ldi r30,lo8(.Mtimes)
    ldi r31,hi8(.Mtimes)
    add r30,r24
    adc r31,r1
    lpm r19,Z
    ldi r30,lo8(ram+JO_MessageLine0Timer)
    ldi r31,hi8(ram+JO_MessageLine0Timer)
    add r30,r18
    adc r31,r1
    st Z,r19
    ldi r30,lo8(ram+JO_MessageIds)
    ldi r31,hi8(ram+JO_MessageIds)
    add r30,r18
    adc r31,r1
    mov r19,r24
    inc r19
    st Z,r19
    tst r24
    brne .Mdisplay_done
    sts ram+JO_MessageIds+4,r1
    lds r18,ram+JO_LevelBCD
    mov r19,r18
    swap r19
    andi r19,15
    breq .Mones
    subi r19,-12
    sts ram+JO_MessageIds+4,r19
.Mones:
    andi r18,15
    subi r18,-12
    sts ram+JO_MessageIds+5,r18
.Mdisplay_done:
    ret

.section .text.ProcessScorePopups,"ax",@progbits
.global ProcessScorePopups
ProcessScorePopups:
    ldi r30,lo8(ram+JO_ScorePopup_ActiveTimerBase+11)
    ldi r31,hi8(ram+JO_ScorePopup_ActiveTimerBase+11)
    ldi r18,12
.Mpopup:
    ld r24,Z
    tst r24
    breq .Mpopup_next
    dec r24
    st Z,r24
.Mpopup_next:
    sbiw r30,1
    dec r18
    brne .Mpopup
    ret

#include "joust_message_data.inc"
