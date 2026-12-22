/* Foreground timing helpers. Preserve stable pulse/phase/pulse sampling and
 * the fresh-boundary clear/wait/clear sequence. No saved/local state.
 */
#include "defines.h"
.section .text.JoustBlankLinesRemaining,"ax",@progbits
.global JoustBlankLinesRemaining
.type JoustBlankLinesRemaining,@function
JoustBlankLinesRemaining:
.Lblank_sample:
    lds r24,sync_pulse
    lds r25,sync_phase
    lds r18,sync_pulse
    cp r24,r18
    brne .Lblank_sample
    tst r25
    brne .Lblank_hsync
    lsr r24
    subi r24,-(FIRST_RENDER_LINE-1)
    ret
.Lblank_hsync:
    cpi r24,SYNC_HSYNC_PULSES-FIRST_RENDER_LINE+1
    brsh .Lblank_before_render
    cpi r24,SYNC_HSYNC_PULSES-FIRST_RENDER_LINE-FRAME_LINES
    brlo .Lblank_after_render
    clr r24
    ret
.Lblank_before_render:
    subi r24,SYNC_HSYNC_PULSES-FIRST_RENDER_LINE+1
    ret
.Lblank_after_render:
    subi r24,-(9+FIRST_RENDER_LINE-1)
    ret
.size JoustBlankLinesRemaining,.-JoustBlankLinesRemaining

.section .text.JoustWaitFreshVsync,"ax",@progbits
.global JoustWaitFreshVsync
.type JoustWaitFreshVsync,@function
JoustWaitFreshVsync:
    call ClearVsyncFlag
.Lfresh_check:
    call GetVsyncFlag
    tst r24
    brne .Lfresh_done
#if WITH_UZENET
    lds r18,joust_native_stream_phase
    cpi r18,2
    breq .Lfresh_audio
    call JoustNet_Pump
.Lfresh_audio:
#endif
#if JOUST_SAMPLE_AUDIO
    call JoustAudio_Service
#endif
    rjmp .Lfresh_check
.Lfresh_done:
    jmp ClearVsyncFlag
.size JoustWaitFreshVsync,.-JoustWaitFreshVsync
