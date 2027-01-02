/* Local presentation state only: excluded from worlds, scores and bot PRNG.
 * Text lives in bank-zero gap D090..D0AB, after the 135-byte transport image.
 * Five AVR bytes preserve the existing 220-byte stack reserve. */
#include <avr/io.h>
.comm jnb_ui_menu,1,1
.comm jnb_ui_row,1,1
.comm jnb_ui_owner,1,1
.comm jnb_chat_flags,1,1
.comm jnb_chat_stamp,1,1
.extern rcproam_vm_ram_tiles
#define RX rcproam_vm_ram_tiles
#define CHAT_BUF 0xd090

.section .text.JnbUiControl,"ax",@progbits
.global JnbUiControl
.type JnbUiControl,@function
JnbUiControl:                 /* pressed=24, held=22; caller owns loading gate */
    lds r18,jnb_un_stage
    cpi r18,3
    brne .Luc_return
    lds r18,jnb_ui_menu
    tst r18
    brne .Luc_open
    sbrs r24,3
    ret
    ldi r18,1
    rjmp .Luc_store
.Luc_open:
    sbrs r18,7
    rjmp .Luc_selected
    tst r22
    brne .Luc_return
    clr r18
    rjmp .Luc_store
.Luc_selected:
    sbrc r24,4
    ldi r18,1
    sbrc r24,6
    ldi r18,1
    sbrc r24,5
    ldi r18,2
    sbrc r24,7
    ldi r18,2
    sbrc r24,3
    rjmp .Luc_close
    sbrs r24,0
    rjmp .Luc_store
    cpi r18,2
    brne .Luc_close
    call JnbUzeNet_Quit       /* restarts the music; nothing to do offline */
    jmp JnbUzeNet_Title
.Luc_store:
    sts jnb_ui_menu,r18
.Luc_return:
    ret
.Luc_close:
    ldi r18,128              /* consume menu buttons until released */
    rjmp .Luc_store
.size JnbUiControl,.-JnbUiControl

.section .text.JnbChatOp,"ax",@progbits
.global JnbChatOp
.type JnbChatOp,@function
JnbChatOp:                    /* at most one bounded transaction; world keeps running */
    clr r24
    lds r18,jnb_chat_flags
    sbrc r18,7
    ret
    sbrs r18,6
    rjmp 1f
    andi r18,191
    sts jnb_chat_flags,r18
    ldi r24,7
    ret
1:  lds r18,vsync_counter
    lds r19,jnb_chat_stamp
    sub r18,r19
    cpi r18,30
    brlo 2f
    lds r18,vsync_counter
    sts jnb_chat_stamp,r18
    ldi r24,6
2:  ret
.size JnbChatOp,.-JnbChatOp

.section .text.JnbChatReceive,"ax",@progbits
.global JnbChatReceive
.type JnbChatReceive,@function
.Lcr_bad_early:
    ldi r17,64
    rjmp .Lcr_store
JnbChatReceive:               /* channel-zero reply length in r24; never faults game */
 .irp r,r16,r17,r28,r29
    push \r
 .endr
    subi r24,9
    cpi r24,14
    brsh .Lcr_bad_early
    mov r16,r24
    inc r16                  /* payload 1..14 */
    lds r18,RX+6
    tst r18
    breq .Lcr_bad_early
    cpi r18,129
    brsh .Lcr_bad_early
    lds r19,RX+7
    cp r19,r18
    brsh .Lcr_bad_early
    sub r18,r19              /* remaining message bytes */
    cp r18,r16
    brlo .Lcr_bad_early
    cp r18,r16
    breq 1f
    cpi r16,14
    brne .Lcr_bad_early
1:  cpi r19,28
    brlo 2f
    subi r19,28
    rjmp 1b
2:  lds r17,jnb_chat_flags
    andi r17,31
    cp r17,r19
    brne .Lcr_bad_early
    cpi r17,15
    brsh .Lcr_bad_early
    push r18                 /* remaining count across SPI helpers */
    ldi r22,lo8(CHAT_BUF)
    ldi r23,hi8(CHAT_BUF)
    add r22,r17
    adc r23,r1
    clr r24
    call SpiRamSeqWriteStart
    ldi r28,lo8(RX+8)
    ldi r29,hi8(RX+8)
    add r17,r16
    push r16
3:  ld r24,Y+
    mov r18,r24
    subi r18,'a'
    cpi r18,26
    brsh 4f
    subi r24,32
4:  call SpiRamSeqWriteU8
    dec r16
    brne 3b
    call SpiRamSeqWriteEnd
    pop r16
    pop r18
    ori r17,64               /* NEXT owns acknowledgement, not READ */
    cpi r17,64+28
    breq .Lcr_visible
    cp r18,r16
    brne .Lcr_store
.Lcr_visible:
    ori r17,128
    lds r18,vsync_counter
    sts jnb_chat_stamp,r18
.Lcr_store:
    sts jnb_chat_flags,r17
.Lcr_return:
 .irp r,r29,r28,r17,r16
    pop \r
 .endr
    ret
.size JnbChatReceive,.-JnbChatReceive

.section .text.JnbUiFooter,"ax",@progbits
.global JnbUiFooter
.type JnbUiFooter,@function
JnbUiFooter:                 /* 1 suppresses scores; exactly one VRAM row per call */
    push r16
    push r17
    lds r16,jnb_ui_menu
    sbrc r16,7
    clr r16
    tst r16
    brne .Luf_menu
    lds r18,jnb_chat_flags
    sbrs r18,7
    rjmp .Luf_choose
    lds r19,vsync_counter
    lds r20,jnb_chat_stamp
    sub r19,r20
    cpi r19,180
    brlo .Luf_chat
    lds r19,jnb_ui_row
    tst r19
    brne .Luf_chat
    ldi r18,64
    sts jnb_chat_flags,r18
    rjmp .Luf_choose
.Luf_chat:
    ldi r16,3
    rjmp .Luf_choose
.Luf_menu:                   /* menu selection is part of the cached owner */
    lds r19,vsync_counter
    sts jnb_chat_stamp,r19   /* a hidden message must not age out behind the menu */
.Luf_choose:
    lds r18,jnb_ui_owner
    cp r18,r16
    breq 1f
    sts jnb_ui_owner,r16
    cpi r16,3
    brne 2f
    lds r19,vsync_counter
    sts jnb_chat_stamp,r19
2:
    ldi r18,1
    sts jnb_ui_row,r18
1:  lds r17,jnb_ui_row
    tst r17
    breq .Luf_result
    ldi r22,lo8(.Lui_back)
    ldi r23,hi8(.Lui_back)
    cpi r16,2
    brne 2f
    ldi r22,lo8(.Lui_quit)
    ldi r23,hi8(.Lui_quit)
2:  ldi r20,30
    cpi r16,3
    brne 3f
    ldi r18,28
    clr r19
    ldi r20,lo8(RX+64)
    ldi r21,hi8(RX+64)
    ldi r22,lo8(CHAT_BUF)
    ldi r23,hi8(CHAT_BUF)
    clr r24
    call SpiRamReadInto
    ldi r22,lo8(RX+64)
    ldi r23,hi8(RX+64)
    lds r20,jnb_chat_flags
    andi r20,31
    ori r20,128
3:  tst r16
    brne 4f
    clr r22
    clr r23
4:  ldi r25,1
    mov r24,r17
    dec r24
    rcall JnbTextLine
    inc r17
    cpi r17,9
    brlo 5f
    clr r17
    ldi r24,255
    sts hud_score_cache,r24
    sts hud_score_cache+1,r24
    sts hud_score_cache+2,r24
    sts hud_score_cache+3,r24
5:  sts jnb_ui_row,r17
    ldi r24,1
    rjmp .Luf_return
.Luf_result:
    mov r24,r16
.Luf_return:
    pop r17
    pop r16
    ret
.size JnbUiFooter,.-JnbUiFooter
.section .progmem.data.jnb_ui_strings,"a",@progbits
.Lui_back: .asciz " < BACK >   QUIT    B OK"
.Lui_quit: .asciz "   BACK   < QUIT >  B OK"
#ifndef JNB_UI_TEST
#include "jnb_leave.inc"
#endif
