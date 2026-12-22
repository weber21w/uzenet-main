/* Native world dispatcher. Public ABI: sink r25:r24, context r23:r22,
 * rotation r20, nonnull room r19:r18. One 13-byte frame, no static scratch.
 * Keep the original rotation separately: callbacks may mutate the frame.
 */
.macro SCENE_FRAME
    movw r24,r28
    adiw r24,1
.endm
.section .text.JoustView_VisitNativeCommands,"ax",@progbits
.global JoustView_VisitNativeCommands
.type JoustView_VisitNativeCommands,@function
JoustView_VisitNativeCommands:
    push r17
    push r28
    push r29
    mov r17,r20
    .rept 13
    push r1
    .endr
    in r28,0x3d
    in r29,0x3e
    std Y+3,r24
    std Y+4,r25
    std Y+5,r22
    std Y+6,r23
    std Y+7,r18
    std Y+8,r19
    std Y+11,r20
    ldi r24,1
    std Y+12,r24
    SCENE_FRAME
    clr r22
    ldi r20,2
    call JoustView_BirdRange
    rcall .Lscene_birds
    sbrs r17,0
    rjmp .Lscene_eggs_first
    SCENE_FRAME
    call JoustView_Pterries
    SCENE_FRAME
    call JoustView_EggRiders
    rjmp .Lscene_riderless
.Lscene_eggs_first:
    SCENE_FRAME
    call JoustView_EggRiders
    SCENE_FRAME
    call JoustView_Pterries
.Lscene_riderless:
    ldi r24,2
    std Y+12,r24
    rcall .Lscene_birds
    ldi r24,1
    std Y+12,r24
    SCENE_FRAME
    call JoustView_Effects
    SCENE_FRAME
    call JoustView_Flames
    adiw r28,13
    in r0,0x3f
    cli
    out 0x3e,r29
    out 0x3f,r0
    out 0x3d,r28
    pop r29
    pop r28
    pop r17
    ret
.Lscene_birds:
    SCENE_FRAME
    ldi r22,2
    ldi r20,10
    jmp JoustView_BirdRange
.size JoustView_VisitNativeCommands,.-JoustView_VisitNativeCommands
