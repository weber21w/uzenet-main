#include <avr/io.h>
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
.section .text.GameError,"ax",@progbits
.global GameError
.type GameError,@function
GameError:
    ldi r26,0
    ldi r27,0
    ldi r30,lo8(pm(.Lerror_start))
    ldi r31,hi8(pm(.Lerror_start))
#if GAUNTLET_TAS_COMPAT
    jmp __prologue_saves__+12
#else
    jmp __prologue_saves__+12
#endif
.Lerror_start:
    mov r16,r24
    clr r24
    clr r22
    call FadeIn
    sts s240_enabled,r1
    sts s240_busy,r1
    call ApuSilence
    sts SpeechEnabled,r1
    cpi r16,1
    brne .Lerror_code
    call BootFsAvailable
    tst r24
    brne .Lerror_code
    ldi r16,25
.Lerror_code:
    cpi r16,255
    breq .Lerror_ram
#if GAUNTLET_COLOR_WORDS
    cpi r16,27
#else
    cpi r16,26
#endif
    brlo 1f
    clr r16
1:  lsl r16
    ldi r30,lo8(.Lerror_messages)
    ldi r31,hi8(.Lerror_messages)
    add r30,r16
    adc r31,r1
    lpm r18,Z+
    lpm r19,Z
    ldi r30,lo8(.Lerror_words)
    ldi r31,hi8(.Lerror_words)
    add r30,r18
    adc r31,r1
    movw r8,r30
    ldi r30,lo8(.Lerror_words)
    ldi r31,hi8(.Lerror_words)
    add r30,r19
    adc r31,r1
    movw r10,r30
    movw r24,r8
#if GAUNTLET_TAS_COMPAT
    call __strlen_P
#else
    call __strlen_P
#endif
    mov r17,r24
    movw r24,r10
#if GAUNTLET_TAS_COMPAT
    call __strlen_P
#else
    call __strlen_P
#endif
    add r24,r17
    ldi r16,28
    sub r16,r24
    lsr r16
    rcall .Lerror_clear_lut
    ldi r28,lo8(.Lerror_prefix)
    ldi r29,hi8(.Lerror_prefix)
    rcall .Lerror_word
    movw r28,r8
    rcall .Lerror_word
    movw r28,r10
    rcall .Lerror_word
.Lerror_show:
    ldi r24,100
    ldi r22,8
    call SetRenderingParameters
    ldi r24,2
    sts s240_enabled,r24
.global gauntlet_error_ready
gauntlet_error_ready:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,12
#if GAUNTLET_TAS_COMPAT
    jmp __epilogue_restores__+12
#else
    jmp __epilogue_restores__+12
#endif
.Lerror_ram:
    rcall .Lerror_clear_lut
    ldi r28,lo8(s240_hud_map)
    ldi r29,hi8(s240_hud_map)
    ld r17,Y+
    ldi r16,32
    sub r16,r17
    lsr r16
1:  ld r24,Y+
    rcall .Lerror_draw_char
    dec r17
    brne 1b
    rjmp .Lerror_show
.Lerror_clear_lut:
    ldi r30,lo8(s240_pair_lut)
    ldi r31,hi8(s240_pair_lut)
    clr r18
.Lerror_clear:
    st Z+,r1
    inc r18
    brne .Lerror_clear
    ret
.Lerror_word:
    movw r30,r28
    lpm r24,Z+
    movw r28,r30
    tst r24
    breq .Lerror_word_end
    rcall .Lerror_draw_char
    rjmp .Lerror_word
.Lerror_draw_char:
    subi r24,65
    cpi r24,26
    brsh .Lerror_next
    ldi r18,5
    mul r24,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(error_font))
    sbci r31,hi8(-(error_font))
    ldi r26,lo8(s240_pair_lut)
    ldi r27,hi8(s240_pair_lut)
    add r26,r16
    adc r27,r1
    ldi r23,32
    call FontRows
.Lerror_next:
    inc r16
.Lerror_word_end:
    ret
.global FontRows
.type FontRows,@function
/* Transpose five columns into seven rows; advance X by r23. */
FontRows:
    lpm r18,Z+
    lpm r19,Z+
    lpm r20,Z+
    lpm r21,Z+
    lpm r22,Z
    ldi r25,7
.Lfont_row:
    clr r24
    lsr r22
    ror r24
    lsr r21
    ror r24
    lsr r20
    ror r24
    lsr r19
    ror r24
    lsr r18
    ror r24
    st X,r24
    add r26,r23
    adc r27,r1
    dec r25
    brne .Lfont_row
    ret
.size FontRows,.-FontRows
.size GameError,.-GameError
.section .text.SaveText,"ax",@progbits
.global SaveText
.type SaveText,@function
SaveText:
    push r16
    push r28
    push r29
    mov r16,r22
    movw r28,r24
    call .Lerror_word
    pop r29
    pop r28
    pop r16
    ret
.size SaveText,.-SaveText
.section .progmem.data.error_words,"a",@progbits
.Lerror_words:
.byte 76,73,78,75,32,0,83,68,32,0,83,80,73,32,0,76,69,86,69,76,32,0,77,85,83,73,67,32,0,77,69,78,85,32,0,72,69,82,79,32,0,77,65,80,32,0,83,80,69,69,67,72,32,0,71,85,73,32,0,80,82,69,83,83,32,83,84,65,82,84,0,73,78,73,84,0,82,65,77,0,70,73,76,69,0,82,69,65,68,0,68,65,84,65,0,73,78,68,69,88,0,65,83,83,69,84,83,0,67,79,76,79,82,83,0,66,79,79,84,76,79,65,68,69,82,32,0,82,69,81,85,73,82,69,68,0
.Lerror_messages:
.byte 0,59,6,71,10,76,15,80,15,85,15,90,15,95,22,80,22,85,0,101,0,59,29,80,29,85,29,90,35,80,35,85,35,90,35,108,41,80,41,85,41,90,46,80,46,85,54,80,54,85,115,127
#if GAUNTLET_COLOR_WORDS
    .byte 54,108 /* GUI COLORS */
#endif
.Lerror_prefix: .asciz "ERR "
#endif

