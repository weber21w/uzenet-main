/* Background-only adapters use the six-byte tile/context frame prefix.
 * Static tiles and messages consume offsets 0..1 and 4..5 only. The span
 * callback is unused by the native renderer. World sprite frames stay 13B.
 */
.section .text.JoustView_VisitBackground,"ax",@progbits
.global JoustView_VisitBackground
.type JoustView_VisitBackground,@function
JoustView_VisitBackground:
    movw r20,r22
    rjmp .Lbackground_frame
.size JoustView_VisitBackground,.-JoustView_VisitBackground
.global JoustView_VisitBackgroundSpans
.type JoustView_VisitBackgroundSpans,@function
JoustView_VisitBackgroundSpans:
.Lbackground_frame:
    push r28
    push r29
#ifdef JOUST_BACKGROUND_FRAME_GUARDS
    ldi r18,0xa5
    push r18
#endif
    .rept 6
    push r1
    .endr
#ifdef JOUST_BACKGROUND_FRAME_GUARDS
    push r18
    .set BG_FRAME_OFFSET,2
    .set BG_FRAME_SIZE,8
#else
    .set BG_FRAME_OFFSET,1
    .set BG_FRAME_SIZE,6
#endif
    in r28,0x3d
    in r29,0x3e
    std Y+BG_FRAME_OFFSET,r24
    std Y+BG_FRAME_OFFSET+1,r25
    std Y+BG_FRAME_OFFSET+4,r20
    std Y+BG_FRAME_OFFSET+5,r21
    movw r24,r28
    adiw r24,BG_FRAME_OFFSET
    ldi r22,lo8(JoustView_StaticTables)
    ldi r23,hi8(JoustView_StaticTables)
    call JoustView_StaticTiles
#ifdef JOUST_BACKGROUND_FRAME_GUARDS
    ldd r18,Y+1
    cpi r18,0xa5
    brne .Lbackground_bad_guard
    ldd r18,Y+8
    cpi r18,0xa5
    breq .Lbackground_release
.Lbackground_bad_guard:
    ldi r18,1
    sts background_guard_error,r18
.Lbackground_release:
#endif
    adiw r28,BG_FRAME_SIZE
    in r0,0x3f
    cli
    out 0x3e,r29
    out 0x3f,r0
    out 0x3d,r28
    pop r29
    pop r28
    ret
.size JoustView_VisitBackgroundSpans,.-JoustView_VisitBackgroundSpans
