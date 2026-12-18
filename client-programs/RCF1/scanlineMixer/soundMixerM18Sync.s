/*
 * Video Mode 18 timing-only custom mixer.
 *
 * This deliberately reproduces the hardware-proven stock VSYNC mixer's
 * 135-cycle HSync / 68-cycle EQ timing without allocating its 524-byte
 * double buffer.  Pass133/134 proved that substituting the MegaBomber
 * 224-cycle scanline mixer as the kernel update_sound breaks this custom
 * video shell, even before audio playback is useful.
 *
 * Pass177 uses this while validating the SD->4MB-SPI audio loader.  The
 * later Mode-18 ADPCM player must preserve this external update_sound timing.
 */
#include <avr/io.h>
#include <defines.h>

#if AUDIO_OUT_HSYNC_CYCLES != 135
#error M18 sync mixer requires AUDIO_OUT_HSYNC_CYCLES=135
#endif
#if AUDIO_OUT_VSYNC_CYCLES != 68
#error M18 sync mixer requires AUDIO_OUT_VSYNC_CYCLES=68
#endif

.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global update_sound
.global MixSound
.global sound_enabled

.section .bss
sound_enabled: .space 1

.section .text

/* Kernel compatibility hooks.  No stock channel engine is linked. */
process_music:
MixSound:
    ret

update_sound_buffer:
update_sound_buffer_fast:
    ldi ZL,6
1:  dec ZL
    brne 1b
    nop
    nop
    ret

update_sound_buffer_2:
    ldi ZL,19
1:  dec ZL
    brne 1b
    nop
    ret

/*
 * Match soundMixerVsyncControl.s instruction timing exactly at the sync
 * decision point.  The stock routine reaches its first SBRC 59 clocks after
 * entry.  Four PUSHes are 8 clocks and four POPs are 8; this body consumes
 * 43 clocks between them while holding the DAC at unsigned silence (128).
 */
update_sound:
    push r16                         /* 2 */
    push r17                         /* 4 */
    push r18                         /* 6 */
    push ZL                          /* 8 */

    ldi  r16,128                     /* 9 */
    sts  _SFR_MEM_ADDR(OCR2A),r16   /* 11 */
    ldi  r17,13                      /* 12 */
1:  dec  r17                         /* 13*1 */
    brne 1b                          /* 12*2 + final 1 */
    nop                              /* body through here = 51 clocks */

    pop ZL                           /* 53 */
    pop r18                          /* 55 */
    pop r17                          /* 57 */
    pop r16                          /* 59 */

    /* Byte-for-byte stock VSYNC sync tail. */
    sbrc ZL,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbrs ZL,0
    rjmp .+2
    ret

    ldi ZH,20
2:  dec ZH
    brne 2b
    rjmp .

    sbrc ZL,1
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbrs ZL,1
    rjmp .
    ret
