/* Constant silence with the qualified 66/135/54-cycle sync contracts.
 * Active audio remains disabled; no oscillator compatibility state is retained.
 */
.macro DELAY count
 .if (\count)/3
  ldi r16,(\count)/3
  1: dec r16
  brne 1b
 .endif
 .rept (\count)%3
  nop
 .endr
.endm
.global InitSound,process_music,update_sound,update_sound_buffer
.global update_sound_buffer_2,update_sound_buffer_fast
.global InitSoundPort,EnableSoundEngine,DisableSoundEngine,sound_enabled
.section .bss
sound_enabled: .space 1
.section .text
InitSound:
 jmp ApuReset
process_music:
 ret
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
 clr r0
 sts 0xb3,r0
 nop
 ret
update_sound:
 push r16
 clr r0
 sts 0xb3,r0
 sbrs r30,0
 rjmp .Lnot_vsync
 DELAY 51
 pop r16
 sbi 5,0
 ret
.Lnot_vsync:
 sbrs r30,1
 rjmp .Lother
 DELAY 117
 sbi 5,0
 pop r16
 ret
.Lother:
 DELAY 37
 pop r16
 ret
.section .text.EnableSoundEngine
EnableSoundEngine:
 ldi r24,1
 sts sound_enabled,r24
 ret
.section .text.DisableSoundEngine
DisableSoundEngine:
 ldi r24,0
 sts sound_enabled,r24
 ret
