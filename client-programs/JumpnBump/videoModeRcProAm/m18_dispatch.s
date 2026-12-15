/* Common 16x16 material sprite setup. Same six arguments as the C fallback:
 * sprite24, screen line22, run length20, tile row18, fine X16, row map14:15.
 * Called on supported descriptors from the active-sprite collector. Other
 * material/stride shapes retain the generic C compositor. */
#include "m18_material_frame.inc"
.section .text.M18CompositeSpriteRun,"ax",@progbits
.global M18CompositeSpriteRun
.type M18CompositeSpriteRun,@function
M18CompositeSpriteRun:
    movw r30,r24
    ldd r19,Z+4
    cpi r19,16
    brne .Ldispatch_fallback
    ldd r19,Z+5
    cpi r19,16
    brne .Ldispatch_fallback
    ldd r19,Z+6
    tst r19
    breq 1f
    cpi r19,16
    brne .Ldispatch_fallback
1:  ldd r19,Z+7
    tst r19
    breq 1f
    cpi r19,2
    brne .Ldispatch_fallback
1:  ldd r19,Z+10
    ldd r21,Z+11
    or r19,r21
    breq .Ldispatch_fallback
    ldd r19,Z+12
    ldd r21,Z+13
    or r19,r21
    breq .Ldispatch_fallback
    rjmp .Ldispatch_fast
.Ldispatch_fallback:
#if JNB_GAME_SPRITES_ONLY
    /* Canonical game's four primary slots are always 16x16 rabbits.
     * Decorative 8x8 butterflies use their own lower-priority final pass.
     * Retain the generic compositor in explicit non-game profiles. */
    ldi r24,1
    sts m18_sprite_overflow,r24
    ret
#else
    jmp m18_composite_sprite_run_split
#endif
.Ldispatch_fast:
    M18_SAVE_MATERIAL_FRAME
    movw r28,r24
    mov r17,r18
    sub r17,r22
    add r20,r22
    dec r20
    call M18ClipSpriteRun
    tst r24
    breq .Ldispatch_done
    mov r12,r24
    /* Clipped display X is in 0..239; fine X adds at most seven. */
    ld r18,Y
    add r18,r16
    add r18,r22
    mov r19,r18
    andi r19,7
    lsr r18
    lsr r18
    lsr r18
    add r14,r18
    adc r15,r1
    ldd r18,Y+2
    add r18,r23
    add r18,r17
    lsl r18
    lsl r18
    lsl r18
    add r18,r19
    mov r16,r22
    mov r22,r23
    mov r20,r25
    movw r24,r28
    jmp M18CompositeMaterialRowsSaved
.Ldispatch_done:
    M18_RESTORE_MATERIAL_FRAME
    ret
.size M18CompositeSpriteRun,.-M18CompositeSpriteRun
