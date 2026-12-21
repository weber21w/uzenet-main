/* GPL-3.0-or-later. Original SPI presentation scripts, foreground only.
 * Record workspace [176,182) never overlaps tick inputs or selected banks. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "loader_macros.inc"
#include "combat_scratch.h"
#include "presentation_assets.h"
#ifdef PRESENTATION_RANDOM_COUNTS
.section .progmem.PresentationRandomCounts,"a",@progbits
PresentationRandomCounts: .byte PRESENTATION_RANDOM_COUNTS
#endif
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
FUNC PresentationNext
    push r16
    mov r16,r24
    mov r18,r24
    lsl r18
    ldi r30,lo8(presentation_cursor)
    ldi r31,hi8(presentation_cursor)
    add r30,r18
    adc r31,r1
    ld r24,Z
    ldd r25,Z+1
    ldi r18,6
    mul r24,r18
    movw r26,r0
    mul r25,r18
    add r27,r0
    clr r1
#ifdef L_PRESENTATION_DIRECTORY_BYTES
    subi r26,lo8(-L_PRESENTATION_DIRECTORY_BYTES)
    sbci r27,hi8(-L_PRESENTATION_DIRECTORY_BYTES)
#else
    subi r26,lo8(-72)
    sbci r27,hi8(-72)
#endif
    LI32 r22,r23,r24,r25,L_PRESENTATION_OFFSET
    call CombatShared4
    ldi r20,lo8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r21,hi8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r18,6
    clr r19
    call AudioRead
    ldi r26,lo8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r27,hi8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r30,lo8(presentation_wait)
    ldi r31,hi8(presentation_wait)
    add r30,r16
    adc r31,r1
    ld r24,X+
    st Z,r24
    mov r18,r16
    lsl r18
    ldi r30,lo8(presentation_pose)
    ldi r31,hi8(presentation_pose)
    add r30,r18
    adc r31,r1
    ld r24,X+
    st Z+,r24
    ld r24,X+
    st Z,r24
    ldi r30,lo8(presentation_cursor)
    ldi r31,hi8(presentation_cursor)
    add r30,r18
    adc r31,r1
    ld r24,X+
    st Z+,r24
    ld r24,X+
    st Z,r24
    ldi r30,lo8(game_voice)
    ldi r31,hi8(game_voice)
    add r30,r16
    adc r31,r1
    ld r24,X
    st Z,r24
    pop r16
    ret
FUNC PresentationBegin
    push r14
    push r15
    push r16
    push r17
    mov r16,r24
    mov r17,r22
    tst r22
    breq 1f
    call GameActor
    adiw r26,9
    ld r18,X
    ldi r30,lo8(game_display_wins)
    ldi r31,hi8(game_display_wins)
    add r30,r16
    adc r31,r1
    st Z,r18
1:  mov r24,r16
    call FighterIdentity
#ifdef L_PRESENTATION_STRIDE
    mov r14,r24
    tst r17
    brne .Lwin_pick
    rjmp .Lwin_address
.Lwin_pick:
    ldi r19,1
    cpi r24,18
    brsh .Lwin_count_ready
    ldi r30,lo8(PresentationRandomCounts)
    ldi r31,hi8(PresentationRandomCounts)
    add r30,r24
    adc r31,r1
    lpm r19,Z
.Lwin_count_ready:
    lds r18,game+28
1:  cp r18,r19
    brlo 2f
    sub r18,r19
    rjmp 1b
2:  mov r15,r18
    mov r24,r16
    call GameActor
    adiw r26,5
    ld r20,X
    ldi r18,4
    cp r14,r18
    brne .Lwin_dan
    cpi r20,144
    brne .Lwin_selected
    ldi r18,2
    mov r15,r18
    rjmp .Lwin_selected
.Lwin_dan:
    ldi r18,7
    cp r14,r18
    brne .Lwin_akuma
    cpi r20,144
    brne 1f
    lds r18,game+28
    andi r18,63
    brne 1f
    ldi r18,2
    mov r15,r18
1:  mov r24,r16
    ldi r18,1
    eor r24,r18
    call FighterIdentity
    cpi r24,2
    brne .Lwin_selected
    lds r18,game+27
    mov r19,r16
    inc r19
    cp r18,r19
    brne .Lwin_selected
    ldi r18,1
    mov r15,r18
    rjmp .Lwin_selected
.Lwin_akuma:
    ldi r18,10
    cp r14,r18
    brne .Lwin_selected
    mov r18,r15
    cpi r18,1
    breq 1f
    cpi r18,3
    brne .Lwin_selected
1:  mov r24,r16
    call GameActor
    adiw r26,4
    ld r18,X
    tst r18
    brne .Lwin_selected
    ldi r18,4
    mov r19,r15
    cpi r19,1
    breq 1f
    inc r18
1:  mov r15,r18
.Lwin_selected:
    mov r17,r15
    inc r17
.Lwin_address:
    mov r24,r14
    ldi r18,(L_PRESENTATION_STRIDE*2)
#else
    ldi r18,4
#endif
    mul r24,r18
    movw r26,r0
    ldi r18,2
    mul r17,r18
    add r26,r0
    adc r27,r1
    clr r1
    LI32 r22,r23,r24,r25,L_PRESENTATION_OFFSET
    call CombatShared4
    ldi r20,lo8(presentation_cursor)
    ldi r21,hi8(presentation_cursor)
    mov r18,r16
    lsl r18
    add r20,r18
    adc r21,r1
    ldi r18,2
    clr r19
    call AudioRead
    ldi r18,1
    tst r16
    breq 1f
    lsl r18
1:  lds r24,presentation_mask
    or r24,r18
    sts presentation_mask,r24
    mov r24,r16
    pop r17
    pop r16
    pop r15
    pop r14
    jmp PresentationNext
.macro PRESENTATION_ACTOR slot
    lds r24,presentation_mask
    sbrs r24,\slot
    rjmp .Lpresentation_done_\@
    lds r24,presentation_wait+\slot
    dec r24
    sts presentation_wait+\slot,r24
    brne .Lpresentation_done_\@
    lds r24,presentation_cursor+(\slot*2)
    lds r25,presentation_cursor+(\slot*2)+1
    and r24,r25
    cpi r24,255
    breq .Lpresentation_end_\@
    ldi r24,\slot
    call PresentationNext
    rjmp .Lpresentation_done_\@
.Lpresentation_end_\@:
    lds r24,presentation_mask
    andi r24,lo8(~(1<<\slot))
    sts presentation_mask,r24
.Lpresentation_done_\@:
.endm
FUNC PresentationStep
    PRESENTATION_ACTOR 0
    PRESENTATION_ACTOR 1
    lds r24,presentation_mask
    tst r24
    brne 1f
    sts presentation_mode,r1
1:  ret
