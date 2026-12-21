/* GPL-3.0-or-later. Original native 5x7 error/network font and setup UI.
 * Video continues throughout waits, text plotting and UART setup. */
#include <avr/io.h>
#include "loader_macros.inc"
#include "network_layout.h"
.section .text.ErrorText,"ax",@progbits
.global ErrorText
.type ErrorText,@function
/* y=r24, text=r22:r23, length=r20, flash=r18. */
ErrorText:
    push r16
    push r17
    push r28
    push r29
    mov r16,r20
    mov r17,r18
    movw r28,r22
    ldi r18,20
    mul r24,r18
    movw r26,r0
    clr r1
    ldi r18,6
    mul r20,r18
    ldi r24,160
    clr r25
    sub r24,r0
    sbc r25,r1
    clr r1
    sbrs r25,7
    rjmp 1f
    adiw r24,1
1:  asr r25
    ror r24
    mov r18,r24
    lsr r24
    lsr r24
    lsr r24
    add r26,r24
    adc r27,r1
    subi r26,lo8(-(bounds))
    sbci r27,hi8(-(bounds))
    andi r18,7
    ldi r19,128
1:  tst r18
    breq .Ltext_character
    lsr r19
    dec r18
    rjmp 1b
.Ltext_character:
    tst r16
    breq .Ltext_done
    tst r17
    breq 1f
    movw r30,r28
    lpm r23,Z
    adiw r28,1
    rjmp 2f
1:  ld r23,Y+
2:  cpi r23,'a'
    brlo 1f
    cpi r23,'z'+1
    brsh 1f
    subi r23,32
1:  subi r23,'A'
    cpi r23,26
    brlo .Ltext_glyph
    subi r23,lo8('0'-'A')
    cpi r23,10
    brlo 1f
    ldi r23,255
    rjmp .Ltext_glyph
1:  subi r23,-26
.Ltext_glyph:
    clr r20
.Ltext_column:
    clr r22
    cpi r20,5
    breq .Ltext_bits
    cpi r23,255
    breq .Ltext_bits
    ldi r18,5
    mul r23,r18
    movw r30,r0
    clr r1
    add r30,r20
    adc r31,r1
    subi r30,lo8(-(error_font))
    sbci r31,hi8(-(error_font))
    lpm r22,Z
.Ltext_bits:
    movw r30,r26
1:  tst r22
    breq .Ltext_next_column
    sbrs r22,0
    rjmp 2f
    ld r18,Z
    or r18,r19
    st Z,r18
2:  lsr r22
    adiw r30,20
    rjmp 1b
.Ltext_next_column:
    lsr r19
    brne 1f
    ldi r19,128
    adiw r26,1
1:  inc r20
    cpi r20,6
    brlo .Ltext_column
    dec r16
    rjmp .Ltext_character
.Ltext_done:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.section .text.ErrorTextP,"ax",@progbits
.global ErrorTextP
.type ErrorTextP,@function
ErrorTextP:
    movw r30,r22
    clr r20
1:  lpm r18,Z+
    tst r18
    breq 2f
    inc r20
    rjmp 1b
2:  ldi r18,1
    jmp ErrorText
.macro TEXT y,which
    ldi r24,\y
    ldi r22,lo8(\which)
    ldi r23,hi8(\which)
    call ErrorTextP
.endm
.macro CLEAR bytes
    ldi r30,lo8(bounds)
    ldi r31,hi8(bounds)
    ldi r24,lo8(\bytes)
    ldi r25,hi8(\bytes)
    clr r18
    call MainFill
.endm
.section .text.LoadError,"ax",@progbits
.global LoadError
.type LoadError,@function
LoadError:
    SPEED 0
    CLEAR 1280
    TEXT 4,ErrorTitle
    lds r24,walk_error
    cpi r24,2
    brne .Lerror_disk
    TEXT 20,ErrorRam
    lds r24,walk_spi_banks
    tst r24
    brne .Lerror_raster
    TEXT 34,ErrorNoRam
    rjmp .Lerror_raster
.Lerror_disk:
    ldi r22,lo8(ErrorSeek)
    ldi r23,hi8(ErrorSeek)
    cpi r24,1
    brne 1f
    ldi r22,lo8(ErrorSd)
    ldi r23,hi8(ErrorSd)
1:  cpi r24,3
    brne 1f
    ldi r22,lo8(ErrorRom)
    ldi r23,hi8(ErrorRom)
1:  cpi r24,4
    brne 1f
    ldi r22,lo8(ErrorSize)
    ldi r23,hi8(ErrorSize)
1:  cpi r24,5
    brne 1f
    ldi r22,lo8(ErrorRead)
    ldi r23,hi8(ErrorRead)
1:  ldi r24,24
    call ErrorTextP
    TEXT 44,ErrorCheck
.Lerror_raster:
    call MainBlank
    ldi r24,100
    ldi r22,64
    call SetRenderingParameters
.global walk_error_ready
walk_error_ready:
    ret
.section .text.NetworkError,"ax",@progbits
.global NetworkError
.type NetworkError,@function
NetworkError:
    clr r24
    call ReadJoypad
    sbrc r24,2
    ret
    call AudioStop
    ldi r24,1
    sts walk_error,r24
    CLEAR 640
    ldi r22,lo8(ErrorNetwork)
    ldi r23,hi8(ErrorNetwork)
    lds r24,network+NS_ERROR
    tst r24
    brne 1f
    ldi r22,lo8(ErrorReply)
    ldi r23,hi8(ErrorReply)
1:  cpi r24,6
    brne 1f
    ldi r22,lo8(ErrorDesync)
    ldi r23,hi8(ErrorDesync)
1:  ldi r24,8
    call ErrorTextP
    call MainBlank
    ldi r24,116
    ldi r22,32
    call SetRenderingParameters
    ldi r24,180
    clr r25
    jmp WaitVsync
.section .text.NetworkJoin,"ax",@progbits
.global NetworkJoin
.type NetworkJoin,@function
/* r14:r15=initial VSYNC counter, r16=seat. Queue is exclusive scratch. */
NetworkJoin:
    push r14
    push r15
    push r16
    ldi r24,lo8(input_queue)
    ldi r25,hi8(input_queue)
    call NetworkBegin
    call AudioStop
    ldi r24,1
    sts walk_error,r24
    call MainBlank
    ldi r24,116
    ldi r22,32
    call SetRenderingParameters
    CLEAR 640
    TEXT 0,NetworkConnecting
    TEXT 16,NetworkCancel
    call GetVsyncCounter
    movw r14,r24
.Ljoin_wait:
    call .Ljoin_tick
    tst r24
    brne .Ljoin_drain
    lds r24,network+NS_PHASE
    cpi r24,NP_ROOM
    brlo .Ljoin_wait
.Ljoin_drain:
    lds r24,network+NS_PHASE
    cpi r24,NP_ROOM
    breq 9f
    rjmp .Ljoin_failed
9:
    lds r24,un_uart+NU_LENGTH
    tst r24
    breq 1f
    call NetworkPoll
    rjmp .Ljoin_drain
1:  CLEAR 640
    clr r16
.Ljoin_name:
    ldi r24,30
    sts un_uart+NU_REQUEST+2,r24
    sts un_uart+NU_REQUEST+3,r16
    ldi r24,20
    sts un_uart+NU_REQUEST+4,r24
    ldi r24,NP_NAME
    ldi r22,2
    call NetworkRequest
.Ljoin_name_wait:
    call .Ljoin_tick
    tst r24
    breq 9f
    rjmp .Ljoin_failed
9:
    lds r24,network+NS_PHASE
    cpi r24,NP_NAME
    breq .Ljoin_name_wait
    lds r25,un_uart+NU_LENGTH
    tst r25
    brne .Ljoin_name_wait
    cpi r24,NP_NAME_READY
    breq 9f
    rjmp .Ljoin_failed
9:
    lds r24,network+NS_COUNT
    tst r24
    breq .Ljoin_name
    cpi r24,5
    brsh 9f
    rjmp .Ljoin_failed
9:
    lds r25,un_uart+3
    cp r25,r16
    breq 9f
    rjmp .Ljoin_failed
9:
    lds r20,un_uart+4
    cpi r20,21
    brlo 9f
    rjmp .Ljoin_failed
9:
    mov r25,r20
    subi r25,-5
    cp r24,r25
    breq 9f
    rjmp .Ljoin_failed
9:
    mov r24,r16
    swap r24
    ldi r22,lo8(un_uart+5)
    ldi r23,hi8(un_uart+5)
    clr r18
    call ErrorText
    inc r16
    cpi r16,2
    brlo .Ljoin_name
.global network_names_ready
network_names_ready:
    ldi r24,120
    clr r25
    call WaitVsync
    ldi r24,1
    call GameNetworkState
    sts network+NS_COUNT,r1
    ldi r24,NP_ROOM
    sts network+NS_PHASE,r24
    sts game_player,r1
    sts game_opponent,r1
    ldi r24,1
    sts game_mode,r24
    sts game_difficulty,r24
    sts game_campaign,r24
    ldi r24,128
    sts game_net_hold,r24
    call GameOpenSelect
    rjmp .Ljoin_done
.Ljoin_failed:
    call NetworkError
    call NetworkClose
    call GameOpenTitle
.Ljoin_done:
    call MainQueueClear
    ldi r24,255
    sts loaded_menu,r24
    pop r16
    pop r15
    pop r14
    ret
/* Return nonzero when SELECT or the1800-field timeout requests cancellation. */
.Ljoin_tick:
    call FrontendShared5
    clr r24
    call ReadJoypad
    andi r24,4
    brne 1f
    call GetVsyncCounter
    sub r24,r14
    sbc r25,r15
    subi r24,lo8(1801)
    sbci r25,hi8(1801)
    ldi r24,0
    brlo 1f
    inc r24
1:  ret
.section .progmem.main_errors,"a",@progbits
ErrorTitle: .asciz "ERROR"
ErrorRam: .asciz "NEED 4 MB SPI RAM"
ErrorNoRam: .asciz "NO SPI RAM"
ErrorSd: .asciz "SD FAILED"
ErrorRom: .asciz "NO ROM"
ErrorSize: .asciz "ROM SIZE"
ErrorRead: .asciz "READ FAILED"
ErrorSeek: .asciz "SEEK FAILED"
ErrorCheck: .asciz "CHECK SD"
ErrorNetwork: .asciz "NETWORK ERROR"
ErrorReply: .asciz "NO REPLY"
ErrorDesync: .asciz "DESYNC"
NetworkConnecting: .asciz "UZENET CONNECTING"
NetworkCancel: .asciz "SELECT TO CANCEL"
error_font:
.byte 126,9,9,9,126,127,73,73,73,54,62,65,65,65,34,127,65,65,65,62,127,73,73,73,65,127,9,9,9,1,62,65,73,73,122,127,8,8,8,127,0,65,127,65,0,48,64,65,63,1,127,8,20,34,65,127,64,64,64,64,127,2,12,2,127,127,2,4,8,127,62,65,65,65,62,127,9,9,9,6,62,65,81,33,94,127,9,25,41,70,70,73,73,73,49,1,1,127,1,1,63,64,64,64,63,31,32,64,32,31,63,64,56,64,63,99,20,8,20,99,3,4,120,4,3,97,81,73,69,67,62,81,73,69,62,0,66,127,64,0,66,97,81,73,70,33,65,69,75,49,24,20,18,127,16,39,69,69,69,57,60,74,73,73,48,1,113,9,5,3,54,73,73,73,54,6,73,73,41,30
