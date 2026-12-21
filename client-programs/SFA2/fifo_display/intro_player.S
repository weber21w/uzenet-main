/* GPL-3.0-or-later. Hand-written movie streamer, normal AVR ABI.
 * The 526-byte startup scratch overlays inactive combat bounds, as before.
 * AudioRead/Write retain the existing interruptible raster/SPI guard. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "loader_macros.inc"
#define I_LOADED bounds+512
#define I_SHOWN bounds+514
#define I_START bounds+516
#define I_DROPPED bounds+518
#define I_RESIDENT bounds+520
#define I_PART bounds+524
#define I_SKIPPED bounds+525
.section .text.IntroBase,"ax",@progbits
.global IntroBase
.type IntroBase,@function
IntroBase:
    andi r24,31
    ldi r18,40
    mul r24,r18
    clr r22
    mov r23,r0
    mov r24,r1
    clr r25
    clr r1
    inc r24
    ret
.size IntroBase,.-IntroBase

.section .text.IntroWrite,"ax",@progbits
.global IntroWrite
.type IntroWrite,@function
IntroWrite:
    mov r0,r18
    or r0,r19
    brne 1f
    ret
1:  push r10
    push r11
    push r12
    push r14
    push r15
    push r16
    push r28
    push r29
    movw r10,r22
    mov r12,r24
    movw r28,r20
    movw r14,r18
.Lintro_write_loop:
    ldi r16,128
    tst r15
    brne 1f
    cp r14,r16
    brsh 1f
    mov r16,r14
1:  mov r24,r12
    movw r22,r10
    movw r20,r28
    mov r18,r16
    clr r19
    call AudioWrite
    add r10,r16
    adc r11,r1
    adc r12,r1
    add r28,r16
    adc r29,r1
    sub r14,r16
    sbc r15,r1
    mov r18,r14
    or r18,r15
    brne .Lintro_write_loop
    pop r29
    pop r28
    pop r16
    pop r15
    pop r14
    pop r12
    pop r11
    pop r10
    ret
.size IntroWrite,.-IntroWrite

.section .text.IntroShow,"ax",@progbits
.global IntroShow,intro_presented
.type IntroShow,@function
IntroShow:
    push r12
    push r13
    push r16
    push r17
    movw r16,r24
    call IntroBase
    mov r12,r23
    mov r13,r24
    ldi r20,lo8(bounds)
    ldi r21,hi8(bounds)
    ldi r18,16
    clr r19
    call AudioRead
    ldi r24,0
    ldi r25,2
    call AudioBusWait
    ldi r26,lo8(bounds)
    ldi r27,hi8(bounds)
    ldi r30,lo8(walk_palette)
    ldi r31,hi8(walk_palette)
    ldi r18,16
1:  ld r0,X+
    st Z+,r0
    dec r18
    brne 1b
    /* Queue bases have low byte0 and fit in24 physical address bits. */
    clr r22
    mov r23,r12
    mov r24,r13
    subi r22,lo8(-544)
    sbci r23,hi8(-544)
    sbci r24,hh8(-544)
    ldi r26,lo8(walk_scanrows)
    ldi r27,hi8(walk_scanrows)
    ldi r18,119
1:  st X+,r24
    st X+,r23
    st X+,r22
    subi r22,lo8(-80)
    sbci r23,hi8(-80)
    sbci r24,hh8(-80)
    dec r18
    brne 1b
    ldi r26,lo8(walk_scanrows)
    ldi r27,hi8(walk_scanrows)
    sts walk_scanstart+1,r27
    sts walk_scanstart,r26
    sts I_SHOWN+1,r17
    sts I_SHOWN,r16
intro_presented:
    pop r17
    pop r16
    pop r13
    pop r12
    ret
.size IntroShow,.-IntroShow

.section .text.IntroSector,"ax",@progbits
.global IntroSector
.type IntroSector,@function
IntroSector:
    lds r18,I_PART
    cpi r18,20
    brne .Lintro_sector_read
    lds r18,walk_ready
    tst r18
    breq .Lintro_skip_test
    lds r18,I_LOADED
    lds r19,I_SHOWN
    sub r18,r19
    cpi r18,4
    brsh .Lintro_skip_test
    lds r18,I_SKIPPED
    ori r18,2
    sts I_SKIPPED,r18
.Lintro_skip_test:
    lds r18,I_SKIPPED
    tst r18
    breq .Lintro_sector_read
    sts I_PART,r1
    lds r24,I_LOADED
    lds r25,I_LOADED+1
    adiw r24,1
    sts I_LOADED+1,r25
    sts I_LOADED,r24
    lds r22,walk_cache+22
    lds r23,walk_cache+23
    lds r24,walk_cache+24
    lds r25,walk_cache+25
    ADDI32 r22,r23,r24,r25,2560
    call pf_lseek
    or r24,r25
    breq 1f
    ldi r24,6
1:  ret
.Lintro_sector_read:
    push r16
    push r17
    push r28
    push r29
    push r1
    push r1
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r24,lo8(bounds)
    ldi r25,hi8(bounds)
    ldi r22,0
    ldi r23,2
    movw r20,r28
    subi r20,255
    sbci r21,255
    call pf_read
    or r24,r25
    breq 1f
    rjmp .Lintro_sector_error
1:  ldd r18,Y+1
    ldd r19,Y+2
    tst r18
    breq 1f
    rjmp .Lintro_sector_error
1:  cpi r19,2
    breq 1f
    rjmp .Lintro_sector_error
1:  lds r18,I_PART
    cpi r18,20
    brlo 1f
    rjmp .Lintro_resident
1:  lds r24,I_LOADED
    lds r25,I_LOADED+1
    call IntroBase
    lds r18,I_PART
    clr r19
    lsl r18
    rol r19
    add r23,r18
    adc r24,r19
    adc r25,r1
    ldi r20,lo8(bounds)
    ldi r21,hi8(bounds)
    ldi r18,0
    ldi r19,2
    call IntroWrite
    lds r18,I_PART
    cpi r18,2
    brlo 1f
    rjmp .Lintro_sector_advance
1:  lds r18,I_LOADED
    lds r19,I_LOADED+1
    ldi r27,250
    mul r18,r27
    movw r22,r0
    clr r24
    clr r25
    mul r19,r27
    add r23,r0
    adc r24,r1
    clr r1
    adc r25,r1
    add r23,r18
    adc r24,r19
    adc r25,r1
    ADDI32 r22,r23,r24,r25,L_MUSIC_SLOT
    lds r18,I_PART
    tst r18
    breq .Lintro_audio_first
    ADDI32 r22,r23,r24,r25,480
    ldi r20,lo8(bounds)
    ldi r21,hi8(bounds)
    ldi r18,26
    clr r19
    rjmp .Lintro_audio_write
.Lintro_audio_first:
    ldi r20,lo8(bounds+32)
    ldi r21,hi8(bounds+32)
    ldi r18,lo8(480)
    ldi r19,hi8(480)
.Lintro_audio_write:
    call IntroWrite
    rjmp .Lintro_sector_advance
.Lintro_resident:
    lds r16,bounds+4
    lds r17,bounds+5
    ldi r18,lo8(507)
    ldi r19,hi8(507)
    cp r16,r18
    cpc r17,r19
    brsh .Lintro_sector_error
    lds r22,bounds
    lds r23,bounds+1
    lds r24,bounds+2
    lds r25,bounds+3
    ldi r20,lo8(bounds+6)
    ldi r21,hi8(bounds+6)
    movw r18,r16
    call IntroWrite
    lds r22,I_RESIDENT
    lds r23,I_RESIDENT+1
    lds r24,I_RESIDENT+2
    lds r25,I_RESIDENT+3
    add r22,r16
    adc r23,r17
    adc r24,r1
    adc r25,r1
    sts I_RESIDENT,r22
    sts I_RESIDENT+1,r23
    sts I_RESIDENT+2,r24
    sts I_RESIDENT+3,r25
.Lintro_sector_advance:
    lds r18,I_PART
    inc r18
    cpi r18,25
    brne 1f
    clr r18
    lds r24,I_LOADED
    lds r25,I_LOADED+1
    adiw r24,1
    sts I_LOADED+1,r25
    sts I_LOADED,r24
1:  sts I_PART,r18
    clr r24
    rjmp .Lintro_sector_done
.Lintro_sector_error:
    ldi r24,5
.Lintro_sector_done:
    pop r0
    pop r0
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size IntroSector,.-IntroSector

.section .text.IntroPlay,"ax",@progbits
.global IntroPlay,intro_started,intro_finished
.type IntroPlay,@function
IntroPlay:
    /* bounds+512 holds the streaming state, so release any loader cache. */
    call SdCacheEnd
    push r16
    push r17
    ldi r26,lo8(bounds)
    ldi r27,hi8(bounds)
    ldi r24,lo8(526)
    ldi r25,hi8(526)
1:  st X+,r1
    sbiw r24,1
    brne 1b
    LI32 r22,r23,r24,r25,(61952+L_FMV_DISK)
    call pf_lseek
    or r24,r25
    breq .Lintro_prefill
    rjmp .Lintro_seek_error
.Lintro_prefill:
    lds r24,I_LOADED
    lds r25,I_LOADED+1
    cpi r24,8
    cpc r25,r1
    brsh .Lintro_begin
    call IntroSector
    tst r24
    breq .Lintro_prefill
    rjmp .Lintro_play_done
.Lintro_begin:
    clr r24
    clr r25
    call IntroShow
    ldi r24,20
    call AudioSelectTrack
    call AudioStart
    call GetVsyncCounter
    sts I_START+1,r25
    sts I_START,r24
1:  lds r18,sync_phase
    tst r18
    brne 1b
    sts walk_error,r1
    ldi r18,1
    sts walk_ready,r18
    ldi r24,L_FIRST_RENDER_LINE
    ldi r22,L_SFA2_VISIBLE_HEIGHT
    call SetRenderingParameters
intro_started:
.Lintro_play_loop:
    call AudioRefill
    call GetVsyncCounter
    lds r18,I_START
    lds r19,I_START+1
    sub r24,r18
    sbc r25,r19
    lsr r25
    ror r24
    lsr r25
    ror r24
    movw r16,r24
    cpi r24,lo8(765)
    ldi r18,hi8(765)
    cpc r25,r18
    brlo 1f
    rjmp .Lintro_final
1:  clr r24
    call ReadJoypad
    sbrc r24,3
    rjmp .Lintro_final
    lds r18,I_SHOWN
    lds r19,I_SHOWN+1
    cp r18,r16
    cpc r19,r17
    brsh .Lintro_try_load
    lds r20,I_LOADED
    lds r21,I_LOADED+1
    cp r16,r20
    cpc r17,r21
    brsh .Lintro_try_load
    movw r24,r16
    sub r24,r18
    sbc r25,r19
    sbiw r24,1
    lds r18,I_DROPPED
    lds r19,I_DROPPED+1
    add r24,r18
    adc r25,r19
    sts I_DROPPED+1,r25
    sts I_DROPPED,r24
    movw r24,r16
    call IntroShow
.Lintro_try_load:
    lds r18,I_LOADED
    lds r19,I_LOADED+1
    cpi r18,lo8(L_FMV_FRAMES)
    ldi r20,hi8(L_FMV_FRAMES)
    cpc r19,r20
    brsh .Lintro_wait
    lds r20,I_SHOWN
    lds r21,I_SHOWN+1
    sub r18,r20
    sbc r19,r21
    cpi r18,31
    cpc r19,r1
    brsh .Lintro_wait
    call IntroSector
    tst r24
    brne 991f
    rjmp .Lintro_play_loop
991:rjmp .Lintro_play_done
.Lintro_wait:
    ldi r24,1
    call WaitVsync
    rjmp .Lintro_play_loop
.Lintro_final:
    call AudioStop
    lds r18,I_SKIPPED
    ori r18,1
    sts I_SKIPPED,r18
    ldi r18,lo8(L_FMV_FRAMES-1)
    ldi r19,hi8(L_FMV_FRAMES-1)
    sts I_LOADED+1,r19
    sts I_LOADED,r18
    sts I_PART,r1
    LI32 r22,r23,r24,r25,(61952+L_FMV_DISK+(L_FMV_FRAMES-1)*L_FMV_DISK_FRAME_BYTES)
    call pf_lseek
    or r24,r25
    brne .Lintro_seek_error
.Lintro_tail:
    lds r18,I_LOADED
    lds r19,I_LOADED+1
    cpi r18,lo8(L_FMV_FRAMES)
    ldi r20,hi8(L_FMV_FRAMES)
    cpc r19,r20
    brsh .Lintro_last
    call IntroSector
    tst r24
    breq .Lintro_tail
    rjmp .Lintro_play_done
.Lintro_last:
    ldi r24,lo8(L_FMV_FRAMES-1)
    ldi r25,hi8(L_FMV_FRAMES-1)
    call IntroShow
    ldi r24,21
    call AudioSelectTrack
    call AudioStart
    ldi r18,21
    sts loaded_music,r18
intro_finished:
    clr r24
    rjmp .Lintro_play_done
.Lintro_seek_error:
    ldi r24,6
.Lintro_play_done:
    pop r17
    pop r16
    ret
.size IntroPlay,.-IntroPlay
