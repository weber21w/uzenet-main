/* Project one live actor's world position into the coarse descriptor window.
 * Custom ABI: r24=0 success, 1 outside supported full-piece region.
 * Origin is camera rounded down to 8 pixels; fine scroll is applied by raster.
 * This prototype rejects partially offscreen pieces; edge clipping pending.
 */
.global FullColorPieceProject
FullColorPieceProject:
    lds r22,fc_actor_px
    lds r23,fc_actor_px+1
    lds r24,fc_camera_x
    lds r25,fc_camera_x+1
    andi r24,248
    sub r22,r24
    sbc r23,r25
    tst r23
    brne 3f
#ifdef FC_FULL_HERO
    lds r24,0x5e1
    sbrs r24,0
    rjmp .Lhero_x_offset_done
    ldi r25,8
    add r22,r25
    brcs 3f
.Lhero_x_offset_done:
#endif
    cpi r22,240
    brsh 3f
    sts 0x501,r22
    lds r22,fc_actor_py
    lds r23,fc_actor_py+1
    lds r24,fc_camera_y
    lds r25,fc_camera_y+1
    andi r24,248
    sub r22,r24
    sbc r23,r25
    tst r23
    brne 3f
#ifdef FC_FULL_HERO
    lds r24,0x5e1
    sbrs r24,1
    rjmp .Lhero_y_offset_done
    ldi r25,8
    add r22,r25
    brcs 3f
.Lhero_y_offset_done:
#endif
    cpi r22,184
    brsh 3f
    sts 0x502,r22
    clr r24
    ret
3:  ldi r24,1
    ret
