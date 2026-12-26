#include <avr/io.h>
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
#ifndef GAUNTLET_DEADLINE_YIELD
#define GAUNTLET_DEADLINE_YIELD 1
#endif
#ifndef GAUNTLET_LOCAL_PREVIEW
#define GAUNTLET_LOCAL_PREVIEW 1
#endif
/* Rendering only. Preserve the C ordering of publication checkpoints,
 * hero swaps, preview, slot allocation, composition, shots, and HUD. */
.section .text.PlayerSpritesDraw,"ax",@progbits
.global PlayerSpritesDraw
.type PlayerSpritesDraw,@function
PlayerSpritesDraw:
    lds r24,player_enabled
    tst r24
    brne 1f
    ret
1:  lds r24,dragon_scene
    tst r24
    breq 1f
    jmp SpecialDraw
1:  ldi r26,5
    clr r27
    ldi r30,lo8(pm(.Ldraw_start))
    ldi r31,hi8(pm(.Ldraw_start))
    jmp __prologue_saves__+12
.Ldraw_start:
    ldi r24,1
    sts pair_lut_dirty,r24
    sts s240_pair_lut+153,r1
    sts s240_pair_lut+155,r1
    ldi r24,lo8(126912)
    ldi r25,hi8(126912)
    ldi r22,lo8(s240_pair_lut+160)
    ldi r23,hi8(s240_pair_lut+160)
    ldi r20,64
    call SpiReadSmall1
    lds r9,player_mask
    ldi r24,4
    mov r10,r24
    lds r24,room_frames
    lds r25,room_frames+1
    or r24,r25
    breq 1f
    inc r10
1:  clr r8
.Ldraw_who:
    cp r8,r10
    brlo 1f
    rjmp .Ldraw_tail
1:  clr r11
    ldi r24,16
    mov r25,r8
    cpi r25,4
    brne 1f
    inc r11
    ldi r24,8
1:  mov r12,r24
    clr r13
    tst r11
    brne .Ldraw_timer_position
    mov r24,r8
    call GameBit
    and r24,r9
    brne 1f
    rjmp .Ldraw_next
1:  tst r8
    breq 2f
    mov r13,r8
    mov r24,r8
    call PlayerRenderSwap
2:  lds r14,player_px
    lds r15,player_px+1
    lds r16,player_py
    lds r17,player_py+1
    rjmp .Ldraw_preview
.Ldraw_timer_position:
    lds r24,s240_x
    lds r25,s240_x+1
    subi r24,lo8(-112)
    sbci r25,hi8(-112)
    movw r14,r24
    lds r16,s240_y
    lds r17,s240_y+1
    subi r16,lo8(-24)
    sbci r17,hi8(-24)
.Ldraw_preview:
    lds r24,player_pose
    std Y+5,r24
#if GAUNTLET_LOCAL_PREVIEW
    tst r8
    brne 1f
    std Y+1,r14
    std Y+2,r15
    std Y+3,r16
    std Y+4,r17
    movw r24,r28
    adiw r24,1
    call PreviewLocal
    ldd r14,Y+1
    ldd r15,Y+2
    ldd r16,Y+3
    ldd r17,Y+4
1:
#endif
    tst r11
    brne .Ldraw_bounds
    lds r24,player_health
    lds r25,player_health+1
    or r24,r25
    breq .Ldraw_skip
    lds r24,player_pose
    cpi r24,255
    breq .Ldraw_skip
    lds r24,player_exit
    tst r24
    breq .Ldraw_bounds
    lds r24,player_transition
    cpi r24,1
    breq .Ldraw_skip
.Ldraw_bounds:
    lds r24,cached_x
    ldi r25,8
    mul r24,r25
    movw r22,r0
    clr r1
    movw r24,r14
    sub r24,r22
    sbc r25,r23
    adiw r24,16
    andi r25,1
    cpi r24,lo8(264)
    ldi r18,hi8(264)
    cpc r25,r18
    brsh .Ldraw_skip
    subi r24,lo8(-496)
    sbci r25,hi8(-496)
    add r24,r22
    adc r25,r23
    movw r14,r24
    lds r24,cached_y
    ldi r25,8
    mul r24,r25
    movw r22,r0
    clr r1
    subi r22,-8
    sbci r23,-1
    movw r24,r16
    add r24,r12
    adc r25,r1
    sbiw r24,1
    cp r24,r22
    cpc r25,r23
    brlo .Ldraw_skip
    subi r22,lo8(-192)
    sbci r23,hi8(-192)
    cp r16,r22
    cpc r17,r23
    brlo .Ldraw_visible
.Ldraw_skip:
    rjmp .Ldraw_next
.Ldraw_visible:
    tst r11
    brne .Ldraw_timer_visible
#if GAUNTLET_DEADLINE_YIELD
    /* Single checkpoint before unpack + HeroSlotsMasked + fast ComposeHeroRows. */
    mov r24,r14
    or r24,r16
    andi r24,7
    ldi r24,10
    brne 1f
    ldi r24,8
1:  rcall .Ldraw_checkpoint
#endif
    lds r22,player_class
    ldi r25,6
    mul r22,r25
    mov r25,r0
    clr r24
    clr r1
    ldd r18,Y+5
    lsr r18
    ror r24
    lsr r18
    ror r24
    add r25,r18
    subi r24,lo8(-120256)
    sbci r25,hi8(-120256)
    call UnpackHeroFrame
    push r16
    push r17
    mov r24,r14
    andi r24,7
    mov r22,r16
    andi r22,7
    mov r25,r24
    or r25,r22
    breq .Ldraw_mask_full
    call HeroTileMask
    movw r16,r24
    rjmp .Ldraw_slots_masked
.Ldraw_mask_full:
    ldi r16,255
    ldi r17,255
.Ldraw_slots_masked:
    pop r23
    pop r22
    push r22
    movw r24,r14
    mov r20,r12
    ldi r18,lo8(s240_pair_lut+144)
    ldi r19,hi8(s240_pair_lut+144)
    call HeroSlotsMasked
    pop r16
    rjmp .Ldraw_compose
.Ldraw_timer_visible:
#if GAUNTLET_DEADLINE_YIELD
    ldi r24,5
    rcall .Ldraw_checkpoint
    rcall .Ldraw_slots
    ldi r24,7
    call RenderCheckpoint
    tst r24
    breq 1f
    call RenderResume
    rcall .Ldraw_slots
1:
#endif
.Ldraw_timer_art:
    lds r24,room_frames
    lds r25,room_frames+1
    adiw r24,59
    ldi r22,60
    clr r23
    call __udivmodhi4
    mov r24,r22
    ldi r22,10
    call __udivmodqi4
    std Y+1,r25
    ldi r22,lo8(s240_pair_lut)
    ldi r23,hi8(s240_pair_lut)
    rcall .Ldraw_digit
    ldd r24,Y+1
    ldi r22,lo8(s240_pair_lut+4)
    ldi r23,hi8(s240_pair_lut+4)
    rcall .Ldraw_digit
.Ldraw_compose:
#if !GAUNTLET_DEADLINE_YIELD
    rcall .Ldraw_slots
#endif
    sts s240_pair_lut+155,r1
    clr r24
    tst r11
    brne .Ldraw_color
    call PlayerHurt
    tst r24
    breq .Ldraw_color
    lds r24,monster_tick
    andi r24,4
    breq .Ldraw_color
    lds r24,player_class
    lsl r24
    ldi r30,lo8(hero_maps+1)
    ldi r31,hi8(hero_maps+1)
    add r30,r24
    adc r31,r1
    ld r24,Z
    andi r24,15
    ori r24,128
.Ldraw_color:
    mov r20,r14
    andi r20,7
    mov r18,r16
    andi r18,7
    mov r16,r24
    mov r14,r12
    ldi r24,lo8(s240_pair_lut)
    ldi r25,hi8(s240_pair_lut)
    ldi r22,lo8(s240_pair_lut+144)
    ldi r23,hi8(s240_pair_lut+144)
    call ComposeHeroRows
.Ldraw_next:
    tst r13
    breq 1f
    mov r24,r13
    call PlayerRenderSwap
1:  inc r8
    rjmp .Ldraw_who
.Ldraw_tail:
    call SpecialDraw
.global gauntlet_draw_shots
gauntlet_draw_shots:
#if GAUNTLET_DEADLINE_YIELD
    call ShotReserve
    rcall .Ldraw_checkpoint
    lds r24,render_enemy_shots
    tst r24
    breq .Ldraw_shots
#endif
    lds r24,hud_valid
    tst r24
    breq .Ldraw_shots
    lds r24,s240_busy
    cpi r24,2
    ldi r24,0
    breq .Ldraw_shots
    ldi r24,2
    lds r25,player_count
    cpi r25,1
    breq .Ldraw_shots
    ldi r24,1
.Ldraw_shots:
    call DrawShots
.global gauntlet_draw_hud
gauntlet_draw_hud:
    call HudUpdate
    adiw r28,5
    ldi r30,12
    jmp __epilogue_restores__+12
.Ldraw_slots:
    movw r24,r14
    movw r22,r16
    mov r20,r12
    ldi r18,lo8(s240_pair_lut+144)
    ldi r19,hi8(s240_pair_lut+144)
    jmp HeroSlots
#if GAUNTLET_DEADLINE_YIELD
.Ldraw_checkpoint:
    call RenderCheckpoint
    tst r24
    breq 1f
    jmp RenderResume
1:  ret
#endif
.Ldraw_digit:
#if !GAUNTLET_TAS_COMPAT && GAUNTLET_WRAP_RENDERER
    /* Read 7 rows directly from ROM hud_font_rows (stride 47), plus blank row 7. */
    ldi r30,lo8(hud_font_rows)
    ldi r31,hi8(hud_font_rows)
    add r30,r24
    adc r31,r1
    ldi r26,lo8(s240_pair_lut+192)
    ldi r27,hi8(s240_pair_lut+192)
    ldi r18,7
1:  lpm r19,Z
    st X+,r19
    adiw r30,47
    dec r18
    brne 1b
    st X,r1
#else
    push r22
    push r23
    lsl r24
    lsl r24
    lsl r24
    clr r25
    subi r24,lo8(-130690)
    sbci r25,hi8(-130690)
    ldi r22,lo8(s240_pair_lut+192)
    ldi r23,hi8(s240_pair_lut+192)
    ldi r20,8
    call SpiReadSmall1
    pop r23
    pop r22
#endif
    ldi r24,lo8(s240_pair_lut+192)
    ldi r25,hi8(s240_pair_lut+192)
    ldi r20,8
    clr r21
    ldi r18,lo8(timer_pair)
    ldi r19,hi8(timer_pair)
    jmp MonoTile
.size PlayerSpritesDraw,.-PlayerSpritesDraw
#endif
