/* Floating score admission and placement; all state accesses use the native map. */
#include "joust_asm_offsets.h"
#if JO_ScorePopup_XCoordBase-JO_ScorePopup_ActiveTimerBase != 12 || JO_ScorePopup_ZoneIndexBase-JO_ScorePopup_ActiveTimerBase != 24 || JO_ScorePopup_CharDataLoBase-JO_ScorePopup_ActiveTimerBase != 36
#error Popup arrays must have twelve parallel slots
#endif
.section .text.CreateScorePopupAtObjectLocation,"ax",@progbits
.global CreateScorePopupAtObjectLocation
.type CreateScorePopupAtObjectLocation,@function
CreateScorePopupAtObjectLocation:
    ldi r30,lo8(ram+JO_ScorePopup_ActiveTimerBase+11)
    ldi r31,hi8(ram+JO_ScorePopup_ActiveTimerBase+11)
    ldi r18,11
.Lpopup_scan:
    ld r19,Z
    tst r19
    breq .Lpopup_slot
    sbiw r30,1
    dec r18
    brpl .Lpopup_scan
    adiw r30,12                 /* All busy: replace slot 11. */
.Lpopup_slot:
    ldi r18,30
    st Z,r18
    lds r18,ram+JO_Temp5E
    subi r18,16
    cpi r18,224                  /* >= E0 already implies bit 7. */
    brlo .Lpopup_zone
    lds r19,ram+JO_Temp5F
    subi r19,18
    sts ram+JO_Temp5F,r19
    clr r18
.Lpopup_zone:
    lsr r18
    lsr r18
    lsr r18
    std Z+24,r18
    lds r18,ram+JO_Temp5F
    subi r18,38
    cpi r18,145
    brlo .Lpopup_x
    cpi r18,192
    ldi r18,144                  /* LDI preserves the comparison flags. */
    brlo .Lpopup_x
    clr r18
.Lpopup_x:
    std Z+12,r18
    lds r18,ram+JO_Temp60
    ldi r19,171
    mul r18,r19
    mov r19,r1
    lsr r19
    lsr r19                     /* floor(x*171/1024) == floor(x/6), 0..255. */
    ldi r20,6
    mul r19,r20
    sub r18,r0
    clr r1
    lsl r18
    lsl r18
    subi r18,lo8(-179)          /* Original six glyphs: B3 + 4*(x%6). */
    std Z+36,r18
    ret
.size CreateScorePopupAtObjectLocation,.-CreateScorePopupAtObjectLocation
