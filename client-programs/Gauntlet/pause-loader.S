#include <avr/io.h>
#include "asset-catalog.h"
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
/* Same GPS2 checks and staged map transfer as pause.inc.  The first palette
 * sector remains the filesystem buffer until the final aligned read. */
.section .text.PauseLoad,"ax",@progbits
.global PauseLoad
.type PauseLoad,@function
PauseLoad:
    clr r24
.global SavePanelLoad
SavePanelLoad:
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r15,r24
    ldi r24,lo8(s240_workspace)
    ldi r25,hi8(s240_workspace)
    call pf_mount
    tst r24
    breq 1f
    ldi r24,1
    rjmp .Lpause_return
1:  ldi r24,ASSET_PAUSE
    call BootFsOpen
    tst r24
    breq 1f
    ldi r24,11
    rjmp .Lpause_return
1:  ldi r30,lo8(s240_workspace+23)
    ldi r31,hi8(s240_workspace+23)
    ld r24,Z+
    ld r25,Z+
    subi r25,45
    or r24,r25
    ld r25,Z+
    or r24,r25
    ld r25,Z
    or r24,r25
    brne .Lpause_format
    clr r22
    mov r23,r15
    clr r24
    clr r25
    call pf_lseek
    tst r24
    brne .Lpause_format_jump
    ldi r24,lo8(s240_pair_lut+240)
    ldi r25,hi8(s240_pair_lut+240)
    ldi r22,8
    clr r23
    call ReadExact
    tst r24
    breq .Lpause_format
    ldi r24,lo8(s240_pair_lut+240)
    ldi r25,hi8(s240_pair_lut+240)
    ldi r22,lo8(.Lpause_magic)
    ldi r23,hi8(.Lpause_magic)
    ldi r20,4
    clr r21
    call memcmp_P
    or r24,r25
    breq 1f
.Lpause_format_jump:
.Lpause_format:
    ldi r24,13
    rjmp .Lpause_return
1:  clr r24
    clr r25
    ldi r22,lo8(1016)
    ldi r23,hi8(1016)
    rcall .Lpause_exact
    ldi r24,lo8(s240_lut+512)
    ldi r25,hi8(s240_lut+512)
    ldi r22,lo8(769)
    ldi r23,hi8(769)
    rcall .Lpause_exact
    ldi r16,lo8(129306)
    ldi r17,hi8(129306)
    ldi r28,3
.Lpause_stage:
    ldi r24,lo8(s240_hud_map)
    ldi r25,hi8(s240_hud_map)
    ldi r22,31
    clr r23
    rcall .Lpause_exact
    movw r24,r16
    ldi r22,lo8(s240_hud_map)
    ldi r23,hi8(s240_hud_map)
    ldi r20,31
    call SpiWriteSmall1
    subi r16,-31
    sbci r17,-1
    dec r28
    brne .Lpause_stage
    ldi r28,lo8(s240_workspace)
    ldi r29,hi8(s240_workspace)
    ldi r16,8
    rjmp .Lpause_cache
.Lpause_row:
    movw r24,r28
    ldi r22,93
    clr r23
    rcall .Lpause_exact
.Lpause_cache:
    clr r24
    clr r25
    ldi r22,2
    clr r23
    rcall .Lpause_exact
    movw r24,r28
    subi r24,lo8(-95)
    sbci r25,hi8(-95)
    ldi r22,160
    clr r23
    rcall .Lpause_exact
    dec r16
    breq .Lpause_palette
    clr r24
    clr r25
    ldi r22,1
    clr r23
    rcall .Lpause_exact
    inc r29
    rjmp .Lpause_row
.Lpause_palette:
    clr r22
    ldi r23,2
    add r23,r15
    clr r24
    clr r25
    call pf_lseek
    tst r24
    brne .Lpause_read_error
    ldi r24,lo8(s240_lut)
    ldi r25,hi8(s240_lut)
    clr r22
    ldi r23,2
    rcall .Lpause_exact
    ldi r24,lo8(129306)
    ldi r25,hi8(129306)
    ldi r22,lo8(s240_workspace)
    ldi r23,hi8(s240_workspace)
    ldi r20,93
    call SpiReadSmall1
    clr r24
    rjmp .Lpause_return
.Lpause_exact:
    call ReadExact
    tst r24
    breq 1f
    ret
1:  pop r0
    pop r0
.Lpause_read_error:
    ldi r24,12
.Lpause_return:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    ret
.Lpause_magic: .ascii "GPS2"
.size PauseLoad,.-PauseLoad
#endif
