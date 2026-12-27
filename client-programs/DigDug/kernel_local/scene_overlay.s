#include <defines.h>
/* Packed temporary ROM overlays. Native callers cap x<224, Y<288 and
 * submissions at32 (six rock quads plus eight status letters).
 * Backgrounds140..202 fit six bits; the world cell fits ten bits.
 * All registers are call-clobbered. No stack or SRAM scratch. */
.section .text.SceneOverlay,"ax",@progbits
.global SceneOverlay
.type SceneOverlay,@function
SceneOverlay:
    mov r25,r22
    lsr r25
    lsr r25
    lsr r25
    sbrc r23,0
    ori r25,32
    ldi r19,28
    mul r25,r19
    lsr r24
    lsr r24
    lsr r24
    add r0,r24
    clr r25
    adc r1,r25
    movw r22,r0
    clr r1
#ifdef DD_GAME_FOOTER_SCENE
    cpi r22,lo8(952)
    ldi r25,hi8(952)
    cpc r23,r25
    brlo .L_scene_visible
    ret
.L_scene_visible:
#endif
    movw r26,r22
    subi r26,lo8(-(vram))
    sbci r27,hi8(-(vram))
    ld r18,X
    subi r18,140
    lsl r18
    lsl r18
    or r23,r18
    lds r19,arcade_scene_count
    mov r25,r19
    lsl r25
    ldi r30,lo8(arcade_scene_restore)
    ldi r31,hi8(arcade_scene_restore)
#ifdef DD_GAME_FOOTER_SCENE
    cpi r19,28
    brlo .L_scene_slot
    subi r25,56
    ldi r30,lo8(arcade_scene_spill)
    ldi r31,hi8(arcade_scene_spill)
.L_scene_slot:
#endif
    add r30,r25
    adc r31,r1
    st Z+,r22
    st Z,r23
    inc r19
    sts arcade_scene_count,r19
    ori r20,128
    st X,r20
    ret
.size SceneOverlay,.-SceneOverlay

.section .text.RestoreSceneTiles,"ax",@progbits
.global RestoreSceneTiles
.type RestoreSceneTiles,@function
#ifdef DD_GAME_FOOTER_SCENE
RestoreSceneTiles:
    lds r24,arcade_scene_count
    tst r24
    breq .L_scene_done
    cpi r24,29
    brlo .L_scene_footer_begin
    mov r25,r24
    subi r25,28
    lsl r25
    ldi r30,lo8(arcade_scene_spill)
    ldi r31,hi8(arcade_scene_spill)
    add r30,r25
    adc r31,r1
.L_scene_spill_restore:
    ld r27,-Z
    ld r26,-Z
    mov r19,r27
    andi r27,3
    subi r26,lo8(-(vram))
    sbci r27,hi8(-(vram))
    lsr r19
    lsr r19
    subi r19,lo8(-140)
    st X,r19
    dec r24
    sts arcade_scene_count,r24
    cpi r24,28
    brne .L_scene_spill_restore
.L_scene_footer_begin:
    mov r25,r24
    lsl r25
    ldi r30,lo8(arcade_scene_restore)
    ldi r31,hi8(arcade_scene_restore)
    add r30,r25
    adc r31,r1
    ldi r20,140
.L_scene_footer_restore:
    ld r27,-Z
    ld r26,-Z
    mov r19,r27
    andi r27,3
    subi r26,lo8(-(vram))
    sbci r27,hi8(-(vram))
    lsr r19
    lsr r19
    subi r19,lo8(-140)
    st X,r19
    /* Return only occupied footer bytes to logical blank12 before logic. */
    st Z,r20
    std Z+1,r20
    dec r24
    sts arcade_scene_count,r24
    brne .L_scene_footer_restore
.L_scene_done:
    ret
#else
RestoreSceneTiles:
    lds r24,arcade_scene_count
    tst r24
    breq .L_scene_done
    mov r25,r24
    lsl r25
    ldi r30,lo8(arcade_scene_restore)
    ldi r31,hi8(arcade_scene_restore)
    add r30,r25
    adc r31,r1
.L_scene_restore:
    ld r27,-Z
    ld r26,-Z
    mov r19,r27
    andi r27,3
    subi r26,lo8(-(vram))
    sbci r27,hi8(-(vram))
    lsr r19
    lsr r19
    subi r19,lo8(-140)
    st X,r19
    dec r24
    sts arcade_scene_count,r24
    brne .L_scene_restore
.L_scene_done:
    ret
#endif
.size RestoreSceneTiles,.-RestoreSceneTiles
