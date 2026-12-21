/* C-ABI adapters for the game's actual HudInventoryText/HudDraw callers.
 * Compile foreground.S with GAUNTLET_FULL_COLOR=1. Glyph IDs live in the
 * existing 31-byte s240_hud_map; the 240-byte bitmap must be regenerated
 * after composition because scanout borrows it for descriptor buffers.
 * Call only in the foreground, after all other HUD-workspace users finish.
 */
.section .text.FullColorHudRefresh,"ax",@progbits
.global FullColorHudRefresh
.type FullColorHudRefresh,@function
FullColorHudRefresh:
    lds r24,player_health
    lds r25,player_health+1
    lds r22,player_treasure
    lds r23,player_treasure+1
    call HudInventoryText
    ldi r24,18
    jmp HudDraw
.size FullColorHudRefresh,.-FullColorHudRefresh

.section .text.FullColorHudDraw,"ax",@progbits
.global FullColorHudDraw
.type FullColorHudDraw,@function
FullColorHudDraw:
    /* Show at most 30 columns; keep byte 31 a defined blank guard. */
    cpi r24,31
    brlo 1f
    ldi r24,30
1:  ldi r30,lo8(s240_hud_map)
    ldi r31,hi8(s240_hud_map)
    add r30,r24
    adc r31,r1
    ldi r18,31
    sub r18,r24
    ldi r19,12
2:  st Z+,r19
    dec r18
    brne 2b
    ldi r24,lo8(s240_hud_map)
    ldi r25,hi8(s240_hud_map)
    jmp fc_hud_build
.size FullColorHudDraw,.-FullColorHudDraw
