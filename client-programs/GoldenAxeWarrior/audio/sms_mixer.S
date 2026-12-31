/* Game-focused SMS PSG: three square DDS oscillators and Sega 16-bit noise.
 * Uses Zelda3's 217/66-cycle video contract, with no SPI or sample buffer.
 * Tone-2 noise shares its frequency, not an exact hardware divider phase.
 * Tonal periods >= 8 are supported; observed audible tones start at 13.
 * Ultrasonic white-noise clocks are capped to one shift per HSYNC.
 * UART polling replaces balanced padding; r18/r19/ZL are saved around it.
 * Only r0/Z and flags are clobbered, as permitted by the Mode 3 caller. */
#include <avr/io.h>
#include <defines.h>
#if AUDIO_OUT_HSYNC_CYCLES != 217 || AUDIO_OUT_VSYNC_CYCLES != 66
#error SMS mixer requires the 217/66 cycle kernel contract
#endif
.macro PAD count
 .rept \count
 nop
 .endr
.endm
/* 19 cycles, independent of square-wave polarity. */
.macro TONE index
 lds ZH,sms_phase+2*\index
 lds r0,sms_step+2*\index
 add ZH,r0
 sts sms_phase+2*\index,ZH
 lds ZH,sms_phase+2*\index+1
 lds r0,sms_step+2*\index+1
 adc ZH,r0
 sts sms_phase+2*\index+1,ZH
 lds r0,sms_amp+\index
 sbrs ZH,7
 neg r0
 add ZL,r0
.endm
#if defined(GAW_FRONTEND) || defined(GAW_DUNGEON_PREVIEW)
.macro LINK_UART
 PAD 40
.endm
#else
#include "network/uart.inc"
#endif
.macro UART_SAFE
 push r18
 push r19
 push ZL
 LINK_UART
 pop ZL
 pop r19
 pop r18
.endm
.section .bss
.global sound_enabled, mixer
sound_enabled: .space 1
mixer: .space 1
.section .text
.global InitSound, process_music, update_sound
.global update_sound_buffer, update_sound_buffer_2, update_sound_buffer_fast
InitSound:
 ldi r24,1
 sts sound_enabled,r24
 ret
process_music:
 jmp sms_audio_vsync
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
 ret
update_sound:
 lds r0,sms_last
 sts _SFR_MEM_ADDR(OCR2A),r0
 sbrs ZL,0
 rjmp .Lnormal
 UART_SAFE
 PAD 2
 sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
 ldi ZL,0
.Lnormal:
 /* EQ and serration lines synthesize too. T marks normal HSYNC, the only
  * mode that raises its edge below; UART_SAFE leaves T alone. */
 bst ZL,1
 ldi ZL,128
 TONE 0
 TONE 1
 TONE 2
 UART_SAFE
 PAD 8
 brtc .+2
 sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
 /* 40 cycles including either the LFSR clock or its balanced idle path. */
 lds ZH,sms_noise_phase
 lds r0,sms_noise_step
 add ZH,r0
 sts sms_noise_phase,ZH
 lds ZH,sms_noise_phase+1
 lds r0,sms_noise_step+1
 adc ZH,r0
 sts sms_noise_phase+1,ZH
 brcc .Lhold
 lds ZH,sms_lfsr
 lsr ZH
 lsr ZH
 lsr ZH
 lds r0,sms_white
 and ZH,r0
 lds r0,sms_lfsr
 eor ZH,r0
 bst ZH,0
 lds ZH,sms_lfsr+1
 lsr ZH
 ror r0
 bld ZH,7
 sts sms_lfsr,r0
 sts sms_lfsr+1,ZH
 PAD 2
 rjmp .Lnoise
.Lhold:
 PAD 24
.Lnoise:
 lds r0,sms_lfsr
 lds ZH,sms_noise_amp
 sbrs r0,0
 neg ZH
 add ZL,ZH
 sts sms_last,ZL
 PAD 35
 ret
