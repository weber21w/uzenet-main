/* Private continuation from ArcadeBlitTile after common validation.
 * x=r24,Y=r23:r22,source=r20,flags=r18,top=r19,bottom=r27:r26.
 * Retains row/cell state in11 ABI-preserved registers instead of a C frame.
 * Existing assembly blitters do the packed pixel work. */
#include <defines.h>
.section .text.ArcadeBlitFragment,"ax",@progbits
.global ArcadeBlitFragment
.type ArcadeBlitFragment,@function
ArcadeBlitFragment:
    push r5
    push r6
    push r7
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r28
    push r29
    mov r5,r24
    ldi r25,7
    and r5,r25
    mov r6,r22
    and r6,r25
    ldi r25,1
    mov r7,r25
    tst r5
    breq 1f
    cpi r24,216
    brsh 1f
    inc r7
1:
    /* Convert viewport clipping to a two-bit destination-row mask before
     * any nested blitter call. No saved world-Y/top/bottom registers. */
    movw r30,r26
    sbiw r30,1
    lsr r31
    ror r30
    lsr r31
    ror r30
    lsr r31
    ror r30
    lsr r19
    lsr r19
    lsr r19
    mov r25,r22
    lsr r25
    lsr r25
    lsr r25
    sbrc r23,0
    ori r25,32
    mov r0,r25                   /* retain the original world row */
    clr r21
    cpi r25,36
    brsh .L_fragment_mask_second
    cp r25,r19
    brlo .L_fragment_mask_second
    cp r30,r25
    brlo .L_fragment_mask_second
    ori r21,1
.L_fragment_mask_second:
    tst r6
    breq .L_fragment_mask_ready
    inc r25
    cpi r25,36
    brsh .L_fragment_mask_ready
    cp r25,r19
    brlo .L_fragment_mask_ready
    cp r30,r25
    brlo .L_fragment_mask_ready
    ori r21,2
.L_fragment_mask_ready:
    mov r8,r21
    mov r25,r0
    ldi r19,VRAM_TILES_H
    mul r25,r19
    lsr r24
    lsr r24
    lsr r24
    add r0,r24
    clr r25
    adc r1,r25
    movw r12,r0
    clr r1
    ldi r25,lo8(vram)
    add r12,r25
    ldi r25,hi8(vram)
    adc r13,r25
    /* Preserve general guards; use measured budgets for enemy atlas tiles. */
    clr r21                      /* optional enemy bounds marker */
    ldi r24,4
    sbrc r5,0
    ldi r24,6
    mov r25,r5
    or r25,r6
    sbrc r25,0
    rjmp .L_fragment_guard
    mov r25,r18
    andi r25,194
    brne .L_fragment_guard
    subi r20,80
    cpi r20,34
    brsh .L_fragment_guard
    mov r21,r20
    inc r21
    /* Even/even enemy fragments fit the three-line budget. One-axis fragments
     * unconditionally fit the two-line budget now that RestoreBackground runs
     * at frame_end rather than at the end of ProcessSprites. */
    ldi r24,3
    tst r5
    breq 3f
    tst r6
    brne .L_fragment_guard
3:
    ldi r24,2
.L_fragment_guard:
    lds r25,sync_phase
    tst r25
    breq .L_fragment_start
    subi r24,lo8(-(SYNC_HSYNC_PULSES-FIRST_RENDER_LINE))
    lds r25,sync_pulse
    cp r24,r25
    brlo .L_fragment_start
    ldi r25,1
    sts arcade_draw_closed,r25
    rjmp .L_fragment_done
.L_fragment_start:
    tst r21
    breq .L_fragment_rows
    dec r21
    ldi r30,lo8(arcade_enemy_pair_bounds)
    ldi r31,hi8(arcade_enemy_pair_bounds)
    add r30,r21
    adc r31,r1
    lpm r20,Z
    tst r6
    breq .L_fragment_crop_x
    mov r25,r20
    swap r25
    ldi r21,8
    sub r21,r6
    lsr r21
    rcall .L_fragment_pair_mask
    and r8,r25
.L_fragment_crop_x:
    tst r5
    breq .L_fragment_rows
    mov r25,r20
    ldi r21,8
    sub r21,r5
    sbrc r18,0
    mov r21,r5
    lsr r21
    rcall .L_fragment_pair_mask
    cpi r25,3
    breq .L_fragment_rows
    sbrs r18,0
    rjmp .L_fragment_have_x
    ldi r21,3
    eor r25,r21
.L_fragment_have_x:
    dec r25                      /* left only -> 0, right only -> 1 */
    breq .L_fragment_left_only
    /* Right-only at the screen edge is entirely off screen. */
    dec r7
    brne .L_fragment_right_only
    rjmp .L_fragment_done
.L_fragment_right_only:
    clr r7
    rjmp .L_fragment_rows
.L_fragment_left_only:
    ldi r25,1
    mov r7,r25
.L_fragment_rows:
    clr r9
.L_fragment_row:
    lsr r8
    brcs .+2
    rjmp .L_fragment_next_row
    movw r28,r12
    clr r10
    tst r7
    brne .L_fragment_cell
    inc r10
    adiw r28,1                   /* right only */
.L_fragment_cell:
    ld r11,Y
    sbrs r11,7
    rjmp .L_fragment_existing
    lds r24,free_tile_index
    cpi r24,SPRITE_RAM_TILES_COUNT
    brsh .L_fragment_existing
    mov r20,r11
    mov r11,r24
    inc r24
    sts free_tile_index,r24
    ldi r25,3
    mul r11,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ram_tiles_restore))
    sbci r31,hi8(-(ram_tiles_restore))
    st Z+,r28
    st Z+,r29
    st Z,r20
    subi r20,128
    mov r24,r20
    mov r22,r11
    rcall CopyGameTileToRam
    st Y,r11
.L_fragment_existing:
    ldi r25,SPRITE_RAM_TILES_COUNT
    cp r11,r25
    brsh .L_fragment_next_cell
    clr r24
    mov r22,r11
    mov r20,r10
    mov r21,r9
    mov r18,r5
    mov r19,r6
    call BlitSpriteExtended
.L_fragment_next_cell:
    adiw r28,1
    inc r10
    cp r10,r7
    brlo .L_fragment_cell
.L_fragment_next_row:
    movw r24,r12
    adiw r24,VRAM_TILES_H
    movw r12,r24
    inc r9
    tst r8
    breq .L_fragment_done
    rjmp .L_fragment_row
.L_fragment_done:
    pop r29
    pop r28
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    ret
/* r25: packed min/max pair indices; r21: split pair index. Return
 * bits for the source portions that can contain ink. */
.L_fragment_pair_mask:
    mov r19,r25
    andi r19,3
    cp r19,r21
    brsh .L_fragment_far_pair
    lsr r25
    lsr r25
    andi r25,3
    cp r25,r21
    brlo .L_fragment_near_pair
    ldi r25,3
    ret
.L_fragment_far_pair:
    ldi r25,2
    ret
.L_fragment_near_pair:
    ldi r25,1
    ret
.size ArcadeBlitFragment,.-ArcadeBlitFragment

/* Unrolled 32-byte RAM-tile fill for empty tunnel (12), sky (13), and the four
 * 5-speck undug soil depths (14, 34, 54, 74) in arcade_game_tiles.
 * Non-game banks fall back to the generic CopyTileToRam routine. */
.section .text.CopyEmptyTunnelToRam,"ax",@progbits
.global CopyEmptyTunnelToRam
.type CopyEmptyTunnelToRam,@function
CopyEmptyTunnelToRam:
    lds r25,tile_table_hi
    cpi r25,hi8(arcade_game_tiles)
    brne .L_copy_actor_rom
    clr r18
    clr r19
    clr r20
.L_fill_32_ram:
    ldi r25,32
    mul r22,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(ram_tiles))
    sbci r31,hi8(-(ram_tiles))
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r19
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r20
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r19
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r19
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r18
    st Z+,r19
    st Z+,r18
    ret
.L_copy_actor_rom:
    jmp CopyTileToRam
.size CopyEmptyTunnelToRam,.-CopyEmptyTunnelToRam

.global CopyGameTileToRam
.type CopyGameTileToRam,@function
CopyGameTileToRam:
    cpi r24,12
    breq CopyEmptyTunnelToRam
    cpi r24,13
    breq CopySoilToRam
    cpi r24,14
    breq CopySoilToRam
    cpi r24,34
    breq CopySoilToRam
    cpi r24,54
    breq CopySoilToRam
    cpi r24,74
    breq CopySoilToRam
    jmp CopyTileToRam
.size CopyGameTileToRam,.-CopyGameTileToRam

.global CopySoilToRam
.type CopySoilToRam,@function
CopySoilToRam:
    lds r25,tile_table_hi
    cpi r25,hi8(arcade_game_tiles)
    brne .L_copy_actor_rom
    cpi r24,13
    brne 1f
    ldi r18,4
    ldi r19,4
    ldi r20,4
    rjmp .L_fill_32_ram
1:
    ldi r30,lo8(arcade_soil_fill_bytes)
    ldi r31,hi8(arcade_soil_fill_bytes)
    cpi r24,14
    breq 2f
    adiw r30,3
    cpi r24,34
    breq 2f
    adiw r30,3
    cpi r24,54
    breq 2f
    adiw r30,3
2:
    lpm r18,Z+
    lpm r19,Z+
    lpm r20,Z
    rjmp .L_fill_32_ram
.size CopySoilToRam,.-CopySoilToRam
