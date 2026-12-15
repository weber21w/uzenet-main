/* Apply a validated-epoch world atomically with respect to rejection.
 * players24, world22, epoch20, selected mask18. Return 0 stale, 1 applied,
 * 2 invalid spring, 3 invalid selected player. Preserve non-wire fields.
 * Validate all selected players before any mutation or SFX callback.
 * Foreground only; no SPI, runtime state or interrupt masking. */
#include "../gameplay/jnb_core_abi.h"
.section .text.JnbApplyWorld,"ax",@progbits
.global JnbApplyWorld
.type JnbApplyWorld,@function
JnbApplyWorld:
    movw r30,r22
    ld r19,Z
    ldd r0,Z+1
    cp r19,r20
    cpc r0,r21
    breq .Lapply_epoch
    clr r24
    ret
.Lapply_epoch:
    ldd r19,Z+3
    cpi r19,6
    brlo .Lapply_validate
    ldi r24,2
    ret
.Lapply_validate:
    adiw r30,4
    mov r19,r18
    ldi r23,4
.Lapply_check_player:
    sbrs r19,0
    rjmp .Lapply_check_next
    ld r20,Z
    ldd r21,Z+1
    /* Unsigned X <21568 also rejects every negative signed X. */
    cpi r20,lo8(21568)
    ldi r22,hi8(21568)
    cpc r21,r22
    brsh .Lapply_bad_player
    ldd r20,Z+2
    ldd r21,Z+3
    /* Signed Y <17409; all negative coordinates remain valid. */
    cpi r20,lo8(17409)
    ldi r22,hi8(17409)
    cpc r21,r22
    brge .Lapply_bad_player
    ldd r20,Z+6
    cpi r20,64
    brsh .Lapply_bad_player
    andi r20,7
    cpi r20,7
    breq .Lapply_bad_player
.Lapply_check_next:
    adiw r30,8
    lsr r19
    dec r23
    brne .Lapply_check_player
    rjmp .Lapply_valid
.Lapply_bad_player:
    ldi r24,3
    ret
.Lapply_valid:
 .irp reg,r12,r13,r16,r17,r28,r29
    push \reg
 .endr
    sbiw r30,32           /* first player, after the four-byte header */
    movw r12,r30
    movw r28,r24
    mov r16,r18
    ldi r17,4
.Lapply_player:
    sbrs r16,0
    rjmp .Lapply_next
#if JNB_AUDIO
    movw r30,r12
    ldd r20,Y+JNB_CORE_STATE
    ldd r21,Z+5
    sbrc r20,2
    rjmp .Lapply_water
    sbrs r21,2
    rjmp .Lapply_water
    ldi r24,2            /* death has priority over splash and jump */
    rjmp .Lapply_sound
.Lapply_water:
    sbrc r20,1
    rjmp .Lapply_jump
    sbrs r21,1
    rjmp .Lapply_jump
    ldi r24,4
    rjmp .Lapply_sound
.Lapply_jump:
    ldd r20,Y+JNB_CORE_ANIM
    andi r20,7
    cpi r20,2
    breq .Lapply_commit
    ldd r20,Z+6
    andi r20,7
    cpi r20,2
    brne .Lapply_commit
    ldi r24,0
.Lapply_sound:
    call JnbAudioSfx
#endif
.Lapply_commit:
    movw r30,r12
 .irp off,0,1,2,3
    ldd r18,Z+\off
    std Y+\off,r18
 .endr
    ldd r18,Z+4
    std Y+JNB_CORE_SCORE,r18
    ldd r18,Z+5
    std Y+JNB_CORE_STATE,r18
    ldd r18,Z+6
    std Y+JNB_CORE_ANIM,r18
    ldd r18,Z+7
    std Y+JNB_CORE_TICK,r18
.Lapply_next:
    movw r30,r12
    adiw r30,8
    movw r12,r30
    adiw r28,JNB_CORE_PLAYER_SIZE
    lsr r16
    dec r17
    breq .Lapply_header
    rjmp .Lapply_player
.Lapply_header:
    sbiw r30,36
#if JNB_AUDIO
    ldd r24,Z+3
    tst r24
    brne .Lapply_globals
    lds r24,jnb_spring_frame
    tst r24
    breq .Lapply_globals
    ldi r24,3
    call JnbAudioSfx
    movw r30,r12
    sbiw r30,36
#endif
.Lapply_globals:
    ldd r24,Z+2
    sts jnb_frame_counter,r24
    ldd r24,Z+3
    sts jnb_spring_frame,r24
    ldi r24,1
 .irp reg,r29,r28,r17,r16,r13,r12
    pop \reg
 .endr
    ret
.size JnbApplyWorld,.-JnbApplyWorld
