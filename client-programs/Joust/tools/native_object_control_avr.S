/* Two-pass renderer control. All entry points use the ordinary AVR ABI.
 * No persistent scratch or saved-register frames. Callback pointers passed
 * to the C traversal are AVR word addresses; data pointers are byte addresses.
 */
#define BITMAP_BYTES ((20*((FRAME_LINES+7)/8)+7)/8)
#define VRAM_BYTES (20*((FRAME_LINES+7)/8))

.section .text.JoustStreamCell,"ax",@progbits
.global JoustStreamCell
.type JoustStreamCell,@function
JoustStreamCell:
    lds r24,joust_native_stream_phase
    cpi r24,1
    brne 1f
    jmp JoustBlitCommand
1:  ldi r24,lo8(joust_native_command)
    ldi r25,hi8(joust_native_command)
    ldi r22,1
    ldi r20,lo8(joust_native_tile_scratch)
    ldi r21,hi8(joust_native_tile_scratch)
    call JoustMarkCellsAndBlits
    lds r24,joust_native_candidate_blits
    add r24,r25
    sts joust_native_candidate_blits,r24
    ret
.size JoustStreamCell,.-JoustStreamCell

.section .text.JoustSpriteRoom,"ax",@progbits
.global JoustSpriteRoom
.type JoustSpriteRoom,@function
JoustSpriteRoom:
    call JoustBlankLinesRemaining
    cpi r24,12
    brsh 1f
    lds r24,joust_native_sprite_overflow
    ori r24,128
    sts joust_native_sprite_overflow,r24
    lds r24,joust_native_rejected+2
    inc r24
    sts joust_native_rejected+2,r24
1:  lds r24,joust_native_sprite_overflow
    sbrc r24,7
    rjmp 2f
    lds r24,joust_native_cell_count
    cpi r24,254
    clr r24
    adc r24,r1
    ret
2:  clr r24
    ret
.size JoustSpriteRoom,.-JoustSpriteRoom

/* Tail reservation: all title/UI modes reserve five tiles, except normal
 * game (2) and attract play (5). Pause (3) is reserved despite drawing actors.
 * The original title predicate is true except in game, pause and attract.
 */
.section .text.JoustObjectPlanReset,"ax",@progbits
.global JoustObjectPlanReset
.type JoustObjectPlanReset,@function
JoustObjectPlanReset:
    ldi r30,lo8(joust_native_object_plan)
    ldi r31,hi8(joust_native_object_plan)
    ldi r24,8
1:  st Z+,r1
    dec r24
    brne 1b
    sts joust_native_stream_phase,r1
    ldi r24,RAM_TILES_COUNT-5
    lds r18,joust_frontend_mode
    cpi r18,2
    breq .Lreset_game
    cpi r18,5
    brne .Lreset_limit
.Lreset_game:
#if WITH_UZENET
    lds r18,joust_network_phase
    subi r18,15
    cpi r18,3
    brlo .Lreset_limit
#endif
    ldi r24,RAM_TILES_COUNT
.Lreset_limit:
    sts joust_native_tile_limit,r24
    ret
.size JoustObjectPlanReset,.-JoustObjectPlanReset

.section .text.JoustPlanObjects,"ax",@progbits
.global JoustPlanObjects
.type JoustPlanObjects,@function
JoustPlanObjects:
    call JoustSeedBackground
    ldi r24,lo8(joust_native_tile_scratch)
    ldi r25,hi8(joust_native_tile_scratch)
    ldi r22,BITMAP_BYTES
    call JoustCountBackgroundCells
    sts joust_native_sprite_overflow,r24
    andi r24,127
    ldi r18,8
    mul r24,r18
    sts planned_work,r0
    sts planned_work+1,r1
    clr r1
    ldi r24,lo8(joust_native_plan_preview)
    ldi r25,hi8(joust_native_plan_preview)
    call JoustPreview_Build
#if WITH_UZENET
    lds r24,joust_network_phase
    subi r24,15
    cpi r24,3
    brlo .Lplan_publish_birds
#endif
    ldi r24,lo8(pm(JoustPlanSprite))
    ldi r25,hi8(pm(JoustPlanSprite))
    ldi r22,lo8(joust_native_plan_preview)
    ldi r23,hi8(joust_native_plan_preview)
    lds r20,joust_native_rotation
    ldi r18,lo8(pm(JoustSpriteRoom))
    ldi r19,hi8(pm(JoustSpriteRoom))
    call JoustView_VisitNativeCommands
.Lplan_publish_birds:
    lds r24,joust_native_object_plan
    lds r25,joust_native_object_plan+1
    andi r25,3
    sts joust_native_admitted_birds,r24
    sts joust_native_admitted_birds+1,r25
    ret
.size JoustPlanObjects,.-JoustPlanObjects

.section .text.ProcessSprites,"ax",@progbits
.global ProcessSprites
.type ProcessSprites,@function
ProcessSprites:
    sts joust_native_blit_count,r1
    sts i,r1
    lds r24,joust_frontend_mode
    mov r18,r24
    andi r18,254
    cpi r18,2
    breq .Lreplay_game
    cpi r24,5
    brne .Lreplay_rotate
.Lreplay_game:
    ldi r24,1
    sts joust_native_stream_phase,r24
    ldi r24,lo8(pm(JoustDrawPlannedSprite))
    ldi r25,hi8(pm(JoustDrawPlannedSprite))
    ldi r22,lo8(joust_native_plan_preview)
    ldi r23,hi8(joust_native_plan_preview)
    lds r20,joust_native_rotation
    ldi r18,lo8(pm(JoustDrawRoom))
    ldi r19,hi8(pm(JoustDrawRoom))
    call JoustView_VisitNativeCommands
.Lreplay_rotate:
    lds r24,joust_native_rotation
    inc r24
    sts joust_native_rotation,r24
    ret
.size ProcessSprites,.-ProcessSprites
.section .text.JoustDrawRoom,"ax",@progbits
.global JoustDrawRoom
.type JoustDrawRoom,@function
JoustDrawRoom:
    ldi r24,1
    ret
.size JoustDrawRoom,.-JoustDrawRoom

.section .text.JoustBorrowWorkspace,"ax",@progbits
.global JoustBorrowWorkspace
.type JoustBorrowWorkspace,@function
JoustBorrowWorkspace:
    lds r24,joust_native_tile_limit
    cpi r24,RAM_TILES_COUNT-5+1
    brlo .Lborrow_done
    ldi r24,RAM_TILES_COUNT-5
    sts joust_native_tile_limit,r24
    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    ldi r24,lo8(VRAM_BYTES)
    ldi r25,hi8(VRAM_BYTES)
    ldi r19,128
.Lborrow_cell:
    ld r18,Z
    cpi r18,RAM_TILES_COUNT-5
    brlo .Lborrow_next
    sbrs r18,7
    st Z,r19
.Lborrow_next:
    adiw r30,1
    sbiw r24,1
    brne .Lborrow_cell
.Lborrow_done:
    ldi r24,lo8(sprites)
    ldi r25,hi8(sprites)
    ret
.size JoustBorrowWorkspace,.-JoustBorrowWorkspace

#if WITH_UZENET
/* These public names are the borrower itself: no compiled C forwarding body,
 * extra call frame or jump. Keep the labels in this defining object. */
.global JoustNet_Workspace
.type JoustNet_Workspace,@function
.set JoustNet_Workspace,JoustBorrowWorkspace
.global JoustScores_Data
.type JoustScores_Data,@function
.set JoustScores_Data,JoustBorrowWorkspace
#endif

#ifdef JOUST_ASM_LOCAL_SCORE_WORKSPACE
.global JoustLocalScores_Workspace
.type JoustLocalScores_Workspace,@function
.set JoustLocalScores_Workspace,JoustBorrowWorkspace
#endif
