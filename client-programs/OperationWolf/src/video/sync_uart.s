/* Silent bring-up mixer with correctly positioned sync edges and fixed-cost
 * UART service. No source PSG audio is implemented yet.
 *
 * At entry: HSYNC rises at clock 127 (136 including kernel lead-in), returns
 * at 208. Pre/post-EQ rises at clock 60 (68 including lead-in), returns at 66.
 * UART servicing happens AFTER the sync edge, never moving it with traffic.
 */
#include <avr/io.h>
#include <defines.h>
.section .bss
.global sound_enabled,mixer
sound_enabled: .space 1
mixer: .space 1
.section .text
.global InitSound,process_music,update_sound
.global update_sound_buffer,update_sound_buffer_2,update_sound_buffer_fast
InitSound:
process_music:
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
    ret
update_sound:
    sbrs ZL,0
    rjmp .Lnormal
    .rept 58
    nop
    .endr
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    ret
.Lnormal:
    sbrs ZL,1
    rjmp .Leq
    push r18
    .rept 120
    nop
    .endr
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    rcall .Luart
    pop r18
.Leq:
    ret
.Luart:
#include "uartFast.s"
    ret
