/* Gauntlet's used subset of the Uzebox video service API.
 * Derived from Uzebox kernel/uzeboxVideoEngine.c, copyright Alec Bourque,
 * licensed GPL-3.0-or-later. No scanline, controller or mixer ISR changes.
 */
#include <avr/io.h>
.section .bss.fadeStep,"aw",@nobits
.global fadeStep,fadeSpeed,currFadeFrame,fadeDir,fadeActive
fadeStep: .space 1
fadeSpeed: .space 1
currFadeFrame: .space 1
fadeDir: .space 1
fadeActive: .space 1

.section .progmem.fader,"a",@progbits
.global fader
fader: .byte 0x00,0x40,0x88,0x91,0xd2,0xe4,0xad,0xb5,0xb6,0xbe,0xbf,0xff

/* The stream renderer supplies its own initialization and foreground work.
 * These three hooks are already empty in the selected video-mode C source. */
.section .text.VideoModeHooks,"ax",@progbits
.global DisplayLogo,InitializeVideoMode,VideoModeVsync
DisplayLogo:
InitializeVideoMode:
VideoModeVsync:
    ret

.section .text.WaitVsync,"ax",@progbits
.global WaitVsync,WaitVsync8
.type WaitVsync,@function
/* Signed int count. Preserve the existing consume-a-pending-flag behavior. */
WaitVsync8:
    clr r25
WaitVsync:
    sbiw r24,0
    breq 2f
    brmi 2f
1:  lds r18,sync_flags
    sbrs r18,0
    rjmp 1b
    /* Reload through the kernel helper at the actual clear, as C did. */
    call ClearVsyncFlag
    sbiw r24,1
    brne 1b
2:  ret
.size WaitVsync,.-WaitVsync

.section .text.Fade,"ax",@progbits
.global FadeIn,FadeOut,doFade
.type FadeIn,@function
FadeIn:
    ldi r18,1
    ldi r19,1
    rjmp .Lfade_start
.size FadeIn,.-FadeIn
.type FadeOut,@function
FadeOut:
    ldi r18,12
    ldi r19,255
.Lfade_start:
    tst r24
    brne 1f
    ldi r20,255
    sbrc r19,7
    clr r20
    out _SFR_IO_ADDR(DDRC),r20
    ret
1:  sts fadeStep,r18
    sts fadeDir,r19
.size FadeOut,.-FadeOut
.type doFade,@function
doFade:
    sts fadeSpeed,r24
    sts currFadeFrame,r1
    ldi r24,1
    sts fadeActive,r24
    tst r22
    breq 2f
1:  lds r24,fadeActive
    cpi r24,1
    breq 1b
2:  ret
.size doFade,.-doFade

.section .text.ProcessFading,"ax",@progbits
.global ProcessFading
.type ProcessFading,@function
ProcessFading:
    lds r24,fadeActive
    cpi r24,1
    brne 3f
    lds r24,currFadeFrame
    tst r24
    breq 1f
    dec r24
    sts currFadeFrame,r24
    ret
1:  lds r24,fadeSpeed
    sts currFadeFrame,r24
    lds r24,fadeStep
    ldi r30,lo8(fader-1)
    ldi r31,hi8(fader-1)
    add r30,r24
    adc r31,r1
    lpm r18,Z
    out _SFR_IO_ADDR(DDRC),r18
    lds r18,fadeDir
    add r24,r18
    sts fadeStep,r24
    cpi r24,13
    breq 2f
    cpse r24,r1
    ret
2:  sts fadeActive,r1
3:  ret
.size ProcessFading,.-ProcessFading
