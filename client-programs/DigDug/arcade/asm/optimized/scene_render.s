/* Hand-optimized scene renderers for prototype.o:
 *   DrawRock, LargeActor, Enemy (with authentic Fygar fire telegraph),
 *   DrawStatus, DrawSceneBackground, DrawRocksAndEnemies.
 * Exact AVR-GCC ABI, zero extra SRAM, same draw order as arcade/game.c. */

	.section .text.DrawRock,"ax",@progbits
	.type DrawRock,@function
	/* Shared viewport Y cull: r23:r22=y, r19=height (16 or 24). Returns C=1 if visible. */
.L_cull_y:
	lds r26,arcade_camera_y
	mov r27,r26
	cpi r27,16
	brsh 1f
	ldi r27,16
1:
	movw r30,r22
	add r30,r19
	adc r31,r1
	cp r27,r30
	cpc r1,r31
	brsh 2f
	clr r27
	subi r26,lo8(-200)
	sbci r27,hi8(-200)
	cp r22,r26
	cpc r23,r27
	brlo 3f
2:
	clc
	ret
3:
	sec
	ret

DrawRock:
	/* r24=x (uint8), r23:r22=y (uint16), r20=frame, r18=stationary (0 or 1..6) */
	ldi r19,16
	rcall .L_cull_y
	brcs 3f
	ret
3:
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	mov r13,r24
	movw r14,r22
	clr r12                      /* ROM-overlay skip mask */
	tst r18
	breq .L_dr_no_mask
	cpi r20,100
	brne .L_dr_no_mask
	ldi r30,lo8(arcade_rock_rom-1)
	ldi r31,hi8(arcade_rock_rom-1)
	add r30,r18
	adc r31,r1
	ld r12,Z
.L_dr_no_mask:
	ldi r25,4
	mul r20,r25
	movw r16,r0
	clr r1
	subi r16,lo8(-(sprite_frames))
	sbci r17,hi8(-(sprite_frames))
	ldi r28,0
.L_dr_loop:
	lsr r12
	brcs .L_dr_next
	lds r25,arcade_draw_closed
	cpse r25,r1
	rjmp .L_dr_done
	movw r30,r16
	lpm r20,Z
	mov r24,r13
	clr r25
	sbrc r28,0
	adiw r24,8
	movw r22,r14
	sbrs r28,1
	rjmp 1f
	subi r22,lo8(-8)
	sbci r23,hi8(-8)
1:
	clr r18
	rcall TileSprite
.L_dr_next:
	ldi r24,1
	add r16,r24
	adc r17,r1
	inc r28
	cpi r28,4
	brne .L_dr_loop
.L_dr_done:
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	ret
	.size DrawRock,.-DrawRock

	.section .text.LargeActor,"ax",@progbits
	.type LargeActor,@function
LargeActor:
	/* r25:r24=x (int16), r23:r22=y (uint16), r20=frame (116..127) */
	ldi r19,24
	rcall .L_cull_y
	brcs 3f
	ret
3:
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	movw r16,r24
	movw r14,r22
	ldi r30,lo8(sprite_frame_flags)
	ldi r31,hi8(sprite_frame_flags)
	add r30,r20
	adc r31,r1
	lpm r13,Z                    /* flags */
	subi r20,116
	ldi r25,9
	mul r20,r25
	movw r28,r0
	clr r1
	subi r28,lo8(-(sprite_frames+464))
	sbci r29,hi8(-(sprite_frames+464))
	ldi r24,0x33                 /* high nibble = 3 rows, low nibble = 3 cols */
	mov r12,r24
.L_la_col:
	lds r25,arcade_draw_closed
	cpse r25,r1
	rjmp .L_la_done
	movw r30,r28
	lpm r20,Z+
	movw r28,r30
	movw r24,r16
	movw r22,r14
	mov r18,r13
	rcall TileSprite
	subi r16,lo8(-8)
	sbci r17,hi8(-8)
	dec r12
	mov r24,r12
	andi r24,15
	brne .L_la_col
	subi r16,24
	sbci r17,0
	ldi r24,8
	add r14,r24
	adc r15,r1
	ldi r24,16
	sub r12,r24
	breq .L_la_done
	ldi r24,3
	add r12,r24
	rjmp .L_la_col
.L_la_done:
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	ret
	.size LargeActor,.-LargeActor

	.section .text.Enemy,"ax",@progbits
	.global Enemy
	.type Enemy,@function
Enemy:
	/* r24 = slot (0..7). Zero pushes on inactive, culled, or non-flaming paths. */
	ldi r18,11
	mul r24,r18
	movw r30,r0
	clr r1
	subi r30,lo8(-(arcade_enemies))
	sbci r31,hi8(-(arcade_enemies))
	ldd r21,Z+8                  /* E_SPRITE */
	cpi r21,0x32
	breq .L_en_ret
	ld r18,Z                     /* E_STATE */
	ldd r19,Z+2                  /* E_CONTROL */
	sbrs r19,7
	rjmp .L_en_active
	sbrs r18,5
	ret
	ldd r25,Z+5                  /* E_FLAGS2 */
	sbrc r25,0
	ret
.L_en_active:
	ldd r25,Z+3                  /* E_X */
	ldd r22,Z+4                  /* E_Y */
	/* Inflated 24x24 (state & 56) */
	mov r20,r18
	andi r20,56
	breq .L_en_small
	ldi r20,2
	sbrc r18,5
	rjmp .L_en_inf_stage
	ldi r20,1
	sbrs r18,4
	clr r20
.L_en_inf_stage:
	cpi r24,4
	brlo .L_en_inf_pooka
	subi r20,lo8(-122)
	rjmp .L_en_inf_dir
.L_en_inf_pooka:
	subi r20,lo8(-116)
.L_en_inf_dir:
	sbrs r19,2                   /* right = !(control & 4) */
	subi r20,lo8(-3)
	mov r24,r25
	clr r25
	sbiw r24,13
	clr r23
	subi r22,lo8(-20)
	sbci r23,hi8(-20)
	rjmp LargeActor
.L_en_ret:
	ret
.L_en_small:
	/* worldY = E_Y + 16; cull if completely outside viewport. */
	clr r23
	subi r22,lo8(-16)
	sbci r23,hi8(-16)
	lds r20,arcade_camera_y
	mov r26,r20
	cpi r26,16
	brsh 1f
	ldi r26,16
1:
	mov r0,r26                   /* r0 = top = max(camera_y, 16) */
	movw r26,r22
	adiw r26,16                  /* r27:r26 = worldY + 16 */
	cp r0,r26
	cpc r1,r27
	brlo 2f
	ret
2:
	mov r26,r20
	clr r27
	subi r26,lo8(-200)
	sbci r27,hi8(-200)           /* r27:r26 = camera_y + 200 */
	cp r22,r26
	cpc r23,r27
	brlo 3f
	ret
3:
	/* Select 16x16 frame: crushed, ghost, squished/eyes, Fygar flash, or walk. */
	sbrs r18,7
	rjmp .L_en_not_crush
	cpi r24,4
	brsh .L_en_crush_fygar
	ldi r20,78
	sbrs r19,2
	ldi r20,82
	rjmp .L_en_have_frame
.L_en_crush_fygar:
	ldi r20,88
	sbrs r19,2
	ldi r20,93
	rjmp .L_en_have_frame
.L_en_not_crush:
	sbrs r18,2
	rjmp .L_en_not_ghost
	cpi r24,4
	brsh .L_en_ghost_fygar
	ldi r20,81
	sbrs r19,2
	ldi r20,85
	rjmp .L_en_have_frame
.L_en_ghost_fygar:
	ldi r20,92
	sbrs r19,2
	ldi r20,97
	rjmp .L_en_have_frame
.L_en_not_ghost:
	andi r21,1                   /* E_SPRITE & 1 */
	sbrs r18,1
	rjmp .L_en_normal
	ldi r20,86
	cpi r24,4
	brlo 4f
	ldi r20,98
4:
	add r20,r21
	rjmp .L_en_have_frame
.L_en_normal:
	cpi r24,4
	brsh .L_en_fygar
	ldi r20,79
	sbrs r19,2
	ldi r20,83
	add r20,r21
	rjmp .L_en_have_frame
.L_en_fygar:
	/* Authentic Namco rev-2 CPU0 $2AA4 Fygar pre-fire & fire white-wing flash. */
	ldd r26,Z+1                  /* E_FLAGS */
	sbrs r26,6
	rjmp .L_en_fygar_walk
	ldd r27,Z+7                  /* E_TIMER */
	cpi r27,4
	brlo .L_en_fygar_flash
	sbrc r27,1
	rjmp .L_en_fygar_walk
.L_en_fygar_flash:
	ldi r20,91
	sbrs r19,2
	ldi r20,96
	rjmp .L_en_have_frame
.L_en_fygar_walk:
	ldi r20,89
	sbrs r19,2
	ldi r20,94
	add r20,r21
.L_en_have_frame:
	/* Fast 0-push tail-call when enemy cannot be emitting flames. */
	cpi r18,1
	brne .L_en_tail_actor
	ldd r26,Z+1                  /* E_FLAGS */
	sbrs r26,6
	rjmp .L_en_tail_actor
	ldd r27,Z+7                  /* E_TIMER */
	dec r27
	cpi r27,4
	brlo .L_en_flaming
.L_en_tail_actor:
	mov r24,r25
	clr r25
	sbiw r24,17
	jmp Actor
.L_en_flaming:
	/* Flaming Fygar path (1 <= E_TIMER <= 4): 6 pushes only. */
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	mov r12,r24                  /* slot */
	andi r19,4
	mov r13,r19                  /* 0=right, 4=left */
	movw r14,r22                 /* worldY */
	mov r16,r25
	clr r17
	subi r16,17
	sbci r17,0                   /* baseX = (int16_t)E_X - 17 */
	movw r24,r16
	call Actor
	mov r24,r12
	call ArcadeEnemyFireLength
	tst r24
	breq .L_en_flame_done
	mov r12,r24                  /* remaining flame parts (1..3) */
	ldi r25,104
	tst r13
	brne 5f
	ldi r25,110
5:
	cpi r24,1
	breq 6f
	inc r25                      /* length == 2 -> +1 */
	cpi r24,2
	breq 6f
	subi r25,lo8(-2)             /* length == 3 -> +3 total */
6:
	mov r13,r25                  /* current flame frame (104..109 L, 110..115 R) */
.L_en_flame_loop:
	lds r24,arcade_draw_closed
	cpse r24,r1
	rjmp .L_en_flame_done
	ldi r24,110
	cp r13,r24
	brlo .L_en_flame_left
	subi r16,lo8(-16)
	sbci r17,hi8(-16)
	rjmp .L_en_flame_draw
.L_en_flame_left:
	subi r16,16
	sbci r17,0
.L_en_flame_draw:
	movw r24,r16
	movw r22,r14
	mov r20,r13
	call Actor
	inc r13
	dec r12
	brne .L_en_flame_loop
.L_en_flame_done:
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	ret
	.size Enemy,.-Enemy

	.section .text.DrawStatus,"ax",@progbits
	.type DrawStatus,@function
DrawStatus:
	/* r24 = overlays (0 or 1). Zero pushes during normal gameplay. */
	tst r24
	breq 1f
	sts arcade_text_rom,r1
	sts arcade_text_rom+1,r1
1:
	lds r25,arcade_life          /* L_PHASE */
	cpi r25,5                    /* LIFE_READY = 5, LIFE_GAME_OVER = 6 */
	brlo .L_ds_early_ret
	brne .L_ds_check_go
	lds r25,arcade_life+1        /* L_TIMER */
	tst r25
	breq .L_ds_early_ret
	ldi r25,5                    /* READY: length=5, x=84 */
	ldi r26,84
	ldi r30,lo8(ready.2617)
	ldi r31,hi8(ready.2617)
	rjmp .L_ds_draw
.L_ds_early_ret:
	ret
.L_ds_check_go:
	push r24
	call ArcadeGameOverTextVisible
	tst r24
	pop r24
	breq .L_ds_early_ret
	ldi r25,9                    /* GAME OVER: length=9, x=72 */
	ldi r26,72
	ldi r30,lo8(over.2618)
	ldi r31,hi8(over.2618)
.L_ds_draw:
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	mov r12,r24                  /* overlays */
	mov r13,r26                  /* x */
	mov r28,r25                  /* remaining count */
	movw r16,r30                 /* glyph ptr */
	clr r14
	inc r14
	clr r15                      /* bitmask = 1 << n */
.L_ds_loop:
	movw r30,r16
	lpm r20,Z+
	movw r16,r30
	cpi r20,255
	breq .L_ds_next
	tst r12
	breq .L_ds_sprite
	mov r24,r13
	andi r24,7
	brne .L_ds_next
	mov r26,r13
	lsr r26
	lsr r26
	lsr r26
	clr r27
	subi r26,lo8(-(vram+588))
	sbci r27,hi8(-(vram+588))
	ld r25,X
	cpi r25,140
	brne .L_ds_next
	mov r30,r20
	clr r31
	subi r30,lo8(-(letters.2628))
	sbci r31,hi8(-(letters.2628))
	lpm r20,Z
	subi r20,lo8(-96)
	mov r24,r13
	ldi r22,168
	clr r23
	call SceneOverlay
	lds r24,arcade_text_rom
	lds r25,arcade_text_rom+1
	or r24,r14
	or r25,r15
	sts arcade_text_rom,r24
	sts arcade_text_rom+1,r25
	rjmp .L_ds_next
.L_ds_sprite:
	lds r24,arcade_text_rom
	lds r25,arcade_text_rom+1
	and r24,r14
	and r25,r15
	or r24,r25
	brne .L_ds_next
	subi r20,lo8(-44)            /* ARCADE_TEXT_BASE = 44 */
	ldi r18,64
	mov r24,r13
	clr r25
	ldi r22,168
	clr r23
	rcall TileSprite
.L_ds_next:
	lsl r14
	rol r15
	ldi r24,8
	add r13,r24
	dec r28
	brne .L_ds_loop
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
.L_ds_ret:
	ret
	.size DrawStatus,.-DrawStatus

	.section .text.DrawSceneBackground,"ax",@progbits
	.type DrawSceneBackground,@function
DrawSceneBackground:
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	/* 1. Install static rock ROM corners for stationary whole rocks. */
	ldi r24,1
	mov r12,r24                  /* slot n = 1..6 */
	ldi r24,lo8(arcade_rock_rom)
	ldi r25,hi8(arcade_rock_rom)
	movw r14,r24
	ldi r16,lo8(arcade_rocks)
	ldi r17,hi8(arcade_rocks)
.L_dsb_rock_loop:
	movw r30,r14
	st Z,r1                      /* arcade_rock_rom[n-1] = 0 */
	movw r30,r16
	ld r29,Z                     /* Y | sprite_code */
	ldd r25,Z+1                  /* flags | hit */
	andi r25,145                 /* skip if flags&(128|1) or absent bit 4 */
	breq .+2
	rjmp .L_dsb_rock_next
	mov r25,r29
	andi r25,7                   /* sprite == 0x1e iff low 3 bits == 0 */
	breq .+2
	rjmp .L_dsb_rock_next
	mov r24,r12
	call ArcadeRockX
	tst r24
	brne .+2
	rjmp .L_dsb_rock_next
	subi r24,17
	mov r28,r24                  /* rx = x - 17 */
	/* Compute vram_ptr0 = vram + ((rockY>>3)+2)*28 + (rx>>3) once. */
	mov r25,r29
	lsr r25
	lsr r25
	lsr r25
	subi r25,lo8(-2)
	ldi r19,28
	mul r25,r19
	mov r24,r28
	lsr r24
	lsr r24
	lsr r24
	add r0,r24
	clr r25
	adc r1,r25
	movw r10,r0
	clr r1
	ldi r24,lo8(vram)
	ldi r25,hi8(vram)
	add r10,r24
	adc r11,r25
	clr r13                      /* accumulated corner mask via ror */
	clr r21
.L_dsb_crn_lp:
	rcall .L_dsb_corner
	ror r13
	inc r21
	cpi r21,4
	brne .L_dsb_crn_lp
	swap r13
	movw r30,r14
	st Z,r13
.L_dsb_rock_next:
	ldi r24,1
	add r14,r24
	adc r15,r1
	subi r16,lo8(-3)
	sbci r17,hi8(-3)
	inc r12
	ldi r24,7
	cp r12,r24
	breq .+2
	rjmp .L_dsb_rock_loop
	/* 2. Status ROM overlays */
	ldi r24,1
	rcall DrawStatus
	/* 3. Fruit sprite or fruit score popup (skip ArcadeFruitIndex when inactive) */
	lds r28,arcade_fruit+4
	mov r24,r28
	andi r24,192
	brne .+2
	rjmp .L_dsb_popups
	call ArcadeFruitIndex
	sbrs r28,7
	rjmp .L_dsb_fruit_popup
	cpi r24,3
	brlo 1f
	subi r24,lo8(-3)
	lsr r24
1:
	lsl r24
	lsl r24
	mov r16,r24                  /* base tile = type * 4 */
	ldi r28,0                    /* q = 0..3 */
.L_dsb_fruit_loop:
	mov r20,r16
	add r20,r28
	ldi r24,96
	sbrc r28,0
	ldi r24,104
	clr r25
	ldi r22,144
	sbrc r28,1
	ldi r22,152
	clr r23
	ldi r18,64
	rcall TileSprite
	inc r28
	cpi r28,4
	brne .L_dsb_fruit_loop
	rjmp .L_dsb_popups
.L_dsb_fruit_popup:
	lsl r24
	lsl r24
	mov r16,r24
	clr r17
	subi r16,lo8(-(arcade_fruit_score_quads))
	sbci r17,hi8(-(arcade_fruit_score_quads))
	ldi r28,88
.L_dsb_fpop_loop:
	movw r30,r16
	lpm r20,Z+
	movw r16,r30
	cpi r20,255
	breq .L_dsb_fpop_next
	subi r20,lo8(-53)            /* ARCADE_TUTORIAL_SCORE_BASE = 53 */
	mov r24,r28
	clr r25
	ldi r22,148
	clr r23
	ldi r18,64
	rcall TileSprite
.L_dsb_fpop_next:
	subi r28,lo8(-8)
	cpi r28,120
	brne .L_dsb_fpop_loop
	/* 4. Rock & monster score popups */
.L_dsb_popups:
	lds r20,arcade_rock_popup+2
	rcall .L_dsb_pop_ptr
	brcc .L_dsb_monster_popup
	lds r24,arcade_rock_popup
	lds r22,arcade_rock_popup+1
	rcall .L_dsb_score_quad
	lds r24,arcade_rock_popup
	subi r24,lo8(-16)
	lds r22,arcade_rock_popup+1
	rcall .L_dsb_score_quad
.L_dsb_monster_popup:
	lds r20,arcade_popup+4
	rcall .L_dsb_pop_ptr
	brcc .L_dsb_done
	lds r24,arcade_fruit+4
	mov r25,r24
	andi r25,192
	brne .L_dsb_done
	sbrs r24,2
	rjmp .L_dsb_done
	lds r24,arcade_popup
	lds r22,arcade_popup+1
	rcall .L_dsb_score_quad
	lds r24,arcade_popup+2
	lds r22,arcade_popup+3
	rcall .L_dsb_score_quad
.L_dsb_done:
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	clr r24
	rjmp DrawStatus
.L_dsb_pop_ptr:
	subi r20,0x39
	cpi r20,14
	brsh 1f
	ldi r25,8
	mul r20,r25
	movw r16,r0
	clr r1
	subi r16,lo8(-(arcade_monster_score_quads))
	sbci r17,hi8(-(arcade_monster_score_quads))
	sec
	ret
1:
	clc
	ret

.L_dsb_corner:
	/* r10:r11=vram_ptr0, r28=rx, r29=rockY, r21=q (0..3). Returns C=1 if overlaid. */
	movw r26,r10
	mov r24,r28
	mov r22,r29
	clr r23
	subi r22,lo8(-16)
	sbci r23,hi8(-16)
	sbrs r21,0
	rjmp 1f
	adiw r26,1
	subi r24,lo8(-8)
1:
	sbrs r21,1
	rjmp 2f
	adiw r26,28
	subi r22,lo8(-8)
	sbci r23,hi8(-8)
2:
	ld r25,X
	ldi r30,0
	cpi r25,142
	breq .L_dsb_hit
	ldi r30,4
	cpi r25,162
	breq .L_dsb_hit
	ldi r30,8
	cpi r25,182
	breq .L_dsb_hit
	ldi r30,12
	cpi r25,202
	brne .L_dsb_miss
.L_dsb_hit:
	add r30,r21
	clr r31
	subi r30,lo8(-(arcade_rock_background_tiles))
	sbci r31,hi8(-(arcade_rock_background_tiles))
	lpm r20,Z
	call SceneOverlay
	sec
	ret
.L_dsb_miss:
	clc
	ret

.L_dsb_score_quad:
	/* r24=x (uint8), r22=y (uint8), r16:r17=quad ptr (advanced by 4). */
	cpi r22,2
	brsh 1f
	subi r16,lo8(-4)
	sbci r17,hi8(-4)
	ret
1:
	mov r10,r24
	clr r11
	ldi r25,17
	sub r10,r25
	sbc r11,r1                   /* x0 = (int16_t)x - 17 */
	mov r14,r22
	clr r15
	ldi r25,16
	add r14,r25
	adc r15,r1                   /* y0 = (uint16_t)y + 16 */
	ldi r28,0                    /* q = 0..3 */
.L_dsb_sq_loop:
	movw r30,r16
	lpm r20,Z+
	movw r16,r30
	cpi r20,255
	breq .L_dsb_sq_next
	subi r20,lo8(-53)
	movw r24,r10
	sbrc r28,0
	adiw r24,8
	movw r22,r14
	sbrs r28,1
	rjmp 2f
	subi r22,lo8(-8)
	sbci r23,hi8(-8)
2:
	ldi r18,64
	rcall TileSprite
.L_dsb_sq_next:
	inc r28
	cpi r28,4
	brne .L_dsb_sq_loop
	ret
	.size DrawSceneBackground,.-DrawSceneBackground

	.section .text.DrawRocksAndEnemies,"ax",@progbits
	.type DrawRocksAndEnemies,@function
DrawRocksAndEnemies:
	/* r24 = hook */
	push r13
	push r14
	push r16
	push r17
	push r28
	push r29
	mov r13,r24
	ldi r24,1
	mov r14,r24                  /* slot n = 1..6 */
	ldi r16,lo8(arcade_rocks)
	ldi r17,hi8(arcade_rocks)
	ldi r28,lo8(arcade_rock_rom)
	ldi r29,hi8(arcade_rock_rom)
.L_dre_loop:
	lds r24,arcade_draw_closed
	cpse r24,r1
	rjmp .L_dre_done
	ld r24,Y+
	cpi r24,15
	breq .L_dre_next
	movw r30,r16
	ld r20,Z                     /* Y | sprite_code */
	ldd r21,Z+1                  /* flags | hit */
	sbrc r21,4                   /* inactive rock? */
	rjmp .L_dre_next
	andi r20,7
	cpi r20,4                    /* sprite == 0x32 (gone)? */
	brsh .L_dre_next
	mov r24,r14
	call ArcadeRockX
	tst r24
	breq .L_dre_next
	subi r24,17
	movw r30,r16
	ld r22,Z
	ldd r18,Z+1
	mov r20,r22
	andi r20,7
	subi r20,lo8(-100)           /* frame = 100..103 */
	andi r22,248
	clr r23
	subi r22,lo8(-16)
	sbci r23,hi8(-16)
	andi r18,129
	breq 1f
	clr r18
	rjmp 2f
1:
	mov r18,r14
2:
	rcall DrawRock
.L_dre_next:
	subi r16,lo8(-3)
	sbci r17,hi8(-3)
	inc r14
	ldi r24,7
	cp r14,r24
	brne .L_dre_loop
.L_dre_done:
	mov r24,r13
	pop r29
	pop r28
	pop r17
	pop r16
	pop r14
	pop r13
	jmp DrawEnemiesRotating
	.size DrawRocksAndEnemies,.-DrawRocksAndEnemies

	.section .text.ArcadeApplyRoundVisuals,"ax",@progbits
	.type ArcadeApplyRoundVisuals,@function
ArcadeApplyRoundVisuals:
	/* 1. Select authentic 3-bank dirt palette (retain logo palette on title/intro). */
	lds r24,arcade_intro
	andi r24,176                 /* FRONT_TITLE|FRONT_TUTORIAL|FRONT_ENTRANCE */
	brne .L_arv_default_pal
	lds r24,arcade_game_state+7  /* G_ROUND */
	tst r24
	breq 1f
	dec r24
1:
	cpi r24,12
	brlo 2f
	subi r24,12
	rjmp 1b
2:
	lsr r24
	lsr r24                      /* bank = ((round - 1) % 12) >> 2 */
	ldi r25,15
	mul r24,r25
	movw r24,r0
	clr r1
	subi r24,lo8(-(arcade_round_palettes))
	sbci r25,hi8(-(arcade_round_palettes))
	rjmp .L_arv_set_pal
.L_arv_default_pal:
	ldi r24,lo8(arcade_intro_black_palette)
	ldi r25,hi8(arcade_intro_black_palette)
	lds r18,arcade_intro
	sbrs r18,4                   /* FRONT_ENTRANCE? */
	rjmp .L_arv_set_pal
	lds r18,arcade_game_state+4  /* Phase 0 = yellow LOGO_BG */
	tst r18
	brne .L_arv_set_pal
	ldi r24,lo8(arcade_entrance_palette)
	ldi r25,hi8(arcade_entrance_palette)
.L_arv_set_pal:
	ldi r22,15
	call SetPalette
	/* 2. Stamp zero-RAM-tile surface round flowers on gameplay/demo stages. */
	lds r24,arcade_intro
	andi r24,180                 /* skip TITLE|TUTORIAL|ENTRANCE|CONTINUE */
	breq .+2
	ret
	ldi r25,14                   /* clear cols 14..26 (13 cols) */
	rcall .L_arv_row_ptrs
	ldi r18,13
	ldi r19,144                  /* row 3 sky (0x8d) */
	ldi r20,205                  /* row 4 horizon (0x7e) */
.L_arv_clear:
	st X+,r19
	st Z+,r20
	dec r18
	brne .L_arv_clear
	lds r24,arcade_game_state+7
	clr r18                      /* tens */
.L_arv_div10:
	cpi r24,10
	brlo .L_arv_have_digits
	subi r24,10
	inc r18
	rjmp .L_arv_div10
.L_arv_have_digits:
	cpi r18,6
	brlo 3f
	ldi r18,6
	cpi r24,2
	brlo 3f
	ldi r24,1
3:
	mov r19,r18
	lsl r19
	add r19,r24                  /* total flower columns */
	cpi r19,14
	brlo 4f
	ldi r19,13
	mov r24,r19
	sub r24,r18
	sub r24,r18
4:
	ldi r25,27
	sub r25,r19                  /* right-aligned start col (14..27) */
	rcall .L_arv_row_ptrs
	tst r18
	breq .L_arv_small
	ldi r20,206                  /* 128+78 big TL */
	ldi r21,207                  /* 128+79 big TR */
	ldi r22,220                  /* 128+92 big BL */
	ldi r23,221                  /* 128+93 big BR */
.L_arv_big_loop:
	st X+,r20
	st X+,r21
	st Z+,r22
	st Z+,r23
	dec r18
	brne .L_arv_big_loop
.L_arv_small:
	tst r24
	breq .L_arv_ret
	ldi r20,167                  /* 128+39 small top */
	ldi r21,187                  /* 128+59 small bottom */
.L_arv_small_loop:
	st X+,r20
	st Z+,r21
	dec r24
	brne .L_arv_small_loop
.L_arv_ret:
	ret
.L_arv_row_ptrs:
	ldi r26,lo8(vram+84)         /* row 3 */
	ldi r27,hi8(vram+84)
	add r26,r25
	adc r27,r1
	movw r30,r26
	adiw r30,28                  /* row 4 = row 3 + 28 */
	ret
	.size ArcadeApplyRoundVisuals,.-ArcadeApplyRoundVisuals

	.section .text.ArcadeBlink1P,"ax",@progbits
	.type ArcadeBlink1P,@function
ArcadeBlink1P:
	/* Authentic Namco CPU0 BIT 5 1P/2P blink during active unpaused gameplay. */
	ldi r24,lo8(arcade_game_tiles+81*32)
	ldi r25,hi8(arcade_game_tiles+81*32)
	lds r18,arcade_coop
	sbrs r18,0
	rjmp 1f
	ldi r24,lo8(arcade_game_tiles+82*32)
	ldi r25,hi8(arcade_game_tiles+82*32)
1:
	ldi r26,lo8(arcade_game_tiles+111*32)
	ldi r27,hi8(arcade_game_tiles+111*32)
	lds r18,arcade_intro
	tst r18
	brne .L_b1p_store
	lds r18,arcade_game_state+19 /* G_PAUSED */
	tst r18
	brne .L_b1p_store
	lds r18,arcade_life          /* LIFE_ACTIVE == 0 */
	tst r18
	brne .L_b1p_store
	ldi r18,104
	lds r19,arcade_progress+2    /* P_CLOCK_LO */
	sub r18,r19                  /* 0..31 ON, 32..63 OFF */
	sbrs r18,5
	rjmp .L_b1p_store
	ldi r24,lo8(arcade_game_tiles+127*32)
	ldi r25,hi8(arcade_game_tiles+127*32)
	movw r26,r24
.L_b1p_store:
	ldi r30,lo8(arcade_hud_pointers+2)
	ldi r31,hi8(arcade_hud_pointers+2)
	st Z+,r24
	st Z+,r25
	st Z+,r26
	st Z,r27
	ret
	.size ArcadeBlink1P,.-ArcadeBlink1P

	/* 1-byte difficulty DIP (0=NORM, 1=MED, 2=HARD, 3=PRO); fills existing
	 * 1-byte alignment pad after spritesOn in .dd_data (0 net SRAM bytes). */
	.section .data.arcade_difficulty_dip,"aw",@progbits
	.global arcade_difficulty_dip
	.type arcade_difficulty_dip,@object
	.size arcade_difficulty_dip,1
arcade_difficulty_dip:
	.byte 0

	.section .progmem.data.hose_tbl,"a",@progbits
.L_hose_tbl:
	/* x_sub, y_add, flags, head_tile for k=(ArcadeShotDirection()>>1)&3 */
	.byte 13,16,0,143            /* 0: UP */
	.byte 9,20,1,140             /* 1: RIGHT */
	.byte 13,24,2,143            /* 2: DOWN */
	.byte 17,20,0,140            /* 3: LEFT */

	.section .text.Hose,"ax",@progbits
	.type Hose,@function
Hose:
	/* 0-push early exit when harpoon is inactive; 8 pushes when active. */
	lds r24,arcade_game_state+53
	sbrs r24,3
	ret
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	lds r29,arcade_game_state+23
	swap r29
	lsr r29
	lsr r29
	andi r29,3                   /* bits 1:0 = dir (0=U,1=R,2=D,3=L), bit 2 = seg parity */
	ldi r22,0
	ldi r24,2
	call ArcadeHarpoonCoordinate
	mov r14,r24
	clr r15
	ldi r22,1
	ldi r24,2
	call ArcadeHarpoonCoordinate
	mov r16,r24
	clr r17
	mov r30,r29
	lsl r30
	lsl r30
	clr r31
	subi r30,lo8(-(.L_hose_tbl))
	sbci r31,hi8(-(.L_hose_tbl))
	lpm r24,Z+
	sub r14,r24
	sbc r15,r1
	lpm r24,Z+
	add r16,r24
	adc r17,r1
	lpm r13,Z+                   /* flags */
	lpm r20,Z                    /* head tile (143 or 140) */
	mov r12,r20
	inc r12                      /* body base = head + 1 (144 or 141) */
	movw r24,r14
	movw r22,r16
	mov r18,r13
	rcall TileSprite
	ldi r28,50
	lds r24,arcade_game_state+20 /* H_TIMER */
	sub r28,r24
	subi r28,8
	brcs .L_hose_done
	lsr r28
	lsr r28
	lsr r28                      /* count = (delta - 8) >> 3 */
	breq .L_hose_done
.L_hose_loop:
	lds r24,arcade_draw_closed
	cpse r24,r1
	rjmp .L_hose_done
	ldi r24,8
	sbrs r29,0
	rjmp .L_hose_step_v
	sbrs r29,1
	rjmp .L_hose_sub_x
	add r14,r24
	adc r15,r1
	rjmp .L_hose_seg
.L_hose_sub_x:
	sub r14,r24
	sbc r15,r1
	rjmp .L_hose_seg
.L_hose_step_v:
	sbrc r29,1
	rjmp .L_hose_sub_y
	add r16,r24
	adc r17,r1
	rjmp .L_hose_seg
.L_hose_sub_y:
	sub r16,r24
	sbc r17,r1
.L_hose_seg:
	mov r20,r12
	sbrc r29,2
	inc r20
	ldi r24,4
	eor r29,r24
	movw r24,r14
	movw r22,r16
	mov r18,r13
	rcall TileSprite
	dec r28
	brne .L_hose_loop
.L_hose_done:
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	ret
	.size Hose,.-Hose

	.section .text.rodata.title_diff_tbl,"a",@progbits
	.balign 2
.L_tdiff_tbl:
	.byte 228,220,230,225        /* MODE */
	.byte 226,220,229,228        /* 0: NORM */
	.byte 228,225,230,128        /* 1: MED  */
	.byte 133,222,229,230        /* 2: HARD */
	.byte 131,229,220,128        /* 3: PRO  */

	.section .text.ArcadeTitleDrawDiff,"ax",@progbits
	.global ArcadeTitleDrawDiff
	.type ArcadeTitleDrawDiff,@function
ArcadeTitleDrawDiff:
	ldi r26,lo8(vram+597)        /* row 21, col 9 */
	ldi r27,hi8(vram+597)
	ldi r30,lo8(.L_tdiff_tbl)
	ldi r31,hi8(.L_tdiff_tbl)
	rcall .L_td_cp4
	adiw r26,1                   /* col 13 blank space */
	lds r24,arcade_difficulty_dip
	andi r24,3
	lsl r24
	lsl r24
	add r30,r24
	adc r31,r1
	rcall .L_td_cp4
	/* Draw yellow arrow cursor (tile 118 = 246) at row 14/16/18, col 9. */
	ldi r26,lo8(vram+401)
	ldi r27,hi8(vram+401)
	ldi r24,128
	st X,r24
	adiw r26,56
	st X,r24
	adiw r26,56
	st X,r24
	/* Clear row 20 status text (cols 10..16, vram+570..576) while keeping X=vram+513. */
	ldi r30,lo8(vram+570)
	ldi r31,hi8(vram+570)
	ldi r25,7
4:
	st Z+,r24
	dec r25
	brne 4b
	lds r25,arcade_coop
	ldi r24,246
	sbrc r25,7                   /* UZENET (0x80): row 18 */
	rjmp 3f
	sbiw r26,56                  /* LOCAL 2P (0x40): row 16 */
	sbrs r25,6
	sbiw r26,56                  /* LOCAL 1P (0x00): row 14 */
3:
	st X,r24
	ret
.L_td_cp4:
	ldi r24,4
1:
	lpm r25,Z+
	st X+,r25
	dec r24
	brne 1b
	ret
	.size ArcadeTitleDrawDiff,.-ArcadeTitleDrawDiff

	/* Pre-encoded VRAM tile codes (255=black, 224..249=A..Z, 210='2', 209='1'). */
	.section .text.rodata.menu_box,"a",@progbits
.L_dmo_menu:
	.byte 255,255,255,225,224,226,234,255 /* "   BACK " */
	.byte 255,255,255,240,244,232,243,255 /* "   QUIT " */
.L_dmo_peer:
	.byte 255,239,235,224,248,228,241,255,210,255,240,244,232,243,255 /* " PLAYER 2 QUIT " */
	.byte 255,255,239,241,228,242,242,255,242,243,224,241,243,255,255 /* "  PRESS START  " */
.L_dmo_lost:
	.byte 235,238,242,243                 /* "LOST" */

	/* Zero-RAM-tile centered overlay box for BACK/QUIT menu & UzeNet peer notices.
	 * Uses existing arcade_game_tiles A-Z/1-2/black/arrow + ram_tiles_restore! */
	.section .text.DrawMenuOverlay,"ax",@progbits
.global DrawMenuOverlay
	.type DrawMenuOverlay,@function
DrawMenuOverlay:
	lds r18,arcade_menu
	andi r18,0x0d
	brne 1f
	ret
1:
	push r15
	push r16
	push r17
	push r28
	push r29
	lds r24,arcade_camera_y
	lsr r24
	lsr r24
	lsr r24
	subi r24,lo8(-10)
	ldi r25,28
	mul r24,r25
	movw r28,r0
	clr r1
	subi r28,lo8(-(vram+6))
	sbci r29,hi8(-(vram+6))
	ldi r16,15                   /* peer notice width */
	ldi r30,lo8(.L_dmo_peer)
	ldi r31,hi8(.L_dmo_peer)
	sbrs r18,0
	rjmp .L_dmo_go
	adiw r28,4                   /* col 10 for menu */
	ldi r16,8
	ldi r30,lo8(.L_dmo_menu)
	ldi r31,hi8(.L_dmo_menu)
.L_dmo_go:
	clr r15                      /* char index 0..29 */
	ldi r17,2
.L_dmo_row:
	mov r21,r16
.L_dmo_col:
	lpm r20,Z+
	sbrs r18,0
	rjmp .L_dmo_peer_sub
	ldi r24,1
	sbrc r18,1
	ldi r24,9
	cp r15,r24
	brne .L_dmo_stamp
	ldi r20,254                  /* yellow arrow cursor */
	rjmp .L_dmo_stamp
.L_dmo_peer_sub:
	mov r24,r15
	cpi r24,8
	brne 2f
	lds r25,net_flags
	sbrc r25,6                   /* NF_LOCALP2 -> remote peer is PLAYER 1 */
	dec r20                      /* 210 ('2') -> 209 ('1') */
	rjmp .L_dmo_stamp
2:
	sbrs r18,3                   /* PEER LOST? swap indices 10..13 -> "LOST" */
	rjmp .L_dmo_stamp
	subi r24,10
	cpi r24,4
	brsh .L_dmo_stamp
	movw r26,r30
	ldi r30,lo8(.L_dmo_lost)
	ldi r31,hi8(.L_dmo_lost)
	add r30,r24
	adc r31,r1
	lpm r20,Z
	movw r30,r26
.L_dmo_stamp:
	ld r22,Y
	sbrs r22,7
	rjmp .L_dmo_st
	lds r23,free_tile_index
	cpi r23,63
	brsh .L_dmo_next
	ldi r24,3
	mul r23,r24
	inc r23
	sts free_tile_index,r23
	movw r26,r0
	clr r1
	subi r26,lo8(-(ram_tiles_restore))
	sbci r27,hi8(-(ram_tiles_restore))
	st X+,r28
	st X+,r29
	st X,r22
.L_dmo_st:
	st Y,r20
.L_dmo_next:
	adiw r28,1
	inc r15
	dec r21
	brne .L_dmo_col
	ldi r24,28
	sub r24,r16
	add r28,r24
	adc r29,r1
	dec r17
	brne .L_dmo_row
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	ret
	.size DrawMenuOverlay,.-DrawMenuOverlay

	/* Uzebox 32-byte block table EEPROM persistence (block ID 0x4444 = "DD").
	 * Payload: +2..+4 = high_score[0..2], +5 = difficulty (0..3), +6 = XOR^0xA5. */
	.section .text.ArcadeEeprom,"ax",@progbits
.L_ee_get:
	movw r24,r28
	adiw r28,1
	jmp ReadEeprom
.L_ee_put:
	movw r24,r28
	call ReadEeprom
	cp r24,r22
	breq 1f
	movw r24,r28
	call WriteEeprom
1:
	adiw r28,1
	ret
.L_ee_find:
	ldi r28,32
	clr r29
	clr r16
	clr r17
.L_eef_loop:
	movw r20,r28
	rcall .L_ee_get
	mov r18,r24
	rcall .L_ee_get
	cpi r18,0x44
	brne .L_eef_chk_free
	cpi r24,0x44
	brne .L_eef_next
	movw r28,r20
	ldi r22,1
	ret
.L_eef_chk_free:
	cpi r18,0xff
	brne .L_eef_next
	cpi r24,0xff
	brne .L_eef_next
	mov r24,r16
	or r24,r17
	brne .L_eef_next
	movw r16,r20
.L_eef_next:
	adiw r28,30
	cpi r29,8
	brne .L_eef_loop
	movw r28,r16
	clr r22
	ret

.L_ee_chk:
	mov r22,r16
	eor r22,r17
	eor r22,r18
	eor r22,r19
	ldi r25,0xa5
	eor r22,r25
	ret

	.global ArcadeEepromLoad
	.type ArcadeEepromLoad,@function
ArcadeEepromLoad:
	push r16
	push r17
	push r28
	push r29
	rcall .L_ee_find
	tst r22
	breq .L_eel_done
	adiw r28,2
	rcall .L_ee_get
	mov r16,r24
	rcall .L_ee_get
	mov r17,r24
	rcall .L_ee_get
	mov r18,r24
	rcall .L_ee_get
	mov r19,r24
	rcall .L_ee_get
	rcall .L_ee_chk
	cp r24,r22
	brne .L_eel_done
	cpi r19,4
	brsh .L_eel_done
	sts arcade_difficulty_dip,r19
	cpi r18,16
	brsh .L_eel_done
	mov r24,r16
	or r24,r17
	or r24,r18
	breq .L_eel_done
	sts high_score,r16
	sts high_score+1,r17
	sts high_score+2,r18
.L_eel_done:
	rjmp .L_ees_done
	.size ArcadeEepromLoad,.-ArcadeEepromLoad

	.global ArcadeEepromSave
	.type ArcadeEepromSave,@function
ArcadeEepromSave:
	push r16
	push r17
	push r28
	push r29
	rcall .L_ee_find
	mov r24,r28
	or r24,r29
	breq .L_ees_done
	lds r16,high_score
	lds r17,high_score+1
	lds r18,high_score+2
	lds r19,arcade_difficulty_dip
	andi r19,3
	tst r22
	brne .L_ees_write
	tst r19
	brne .L_ees_write
	tst r18
	brne .L_ees_write
	cpi r16,lo8(1001)
	ldi r24,hi8(1001)
	cpc r17,r24
	brlo .L_ees_done
.L_ees_write:
	ldi r22,0x44
	rcall .L_ee_put
	rcall .L_ee_put
	mov r22,r16
	rcall .L_ee_put
	mov r22,r17
	rcall .L_ee_put
	mov r22,r18
	rcall .L_ee_put
	mov r22,r19
	rcall .L_ee_put
	rcall .L_ee_chk
	rcall .L_ee_put
.L_ees_done:
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size ArcadeEepromSave,.-ArcadeEepromSave

	/* Hand-optimized DrawTutorial for both FRONT_ENTRANCE and FRONT_TUTORIAL.
	 * Fixes: smooth 2px even alignment (eliminating 8px jitter & odd-X flame
	 * blitter overruns), authentic Entrance shovel/upward poses, fl&2 enemy
	 * facing (Pooka/Fygar 16x16 & 24x24), Pooka/Fygar drawn before flames,
	 * and clamped namco landing inside the 200-line Entrance viewport. */
	.section .text.DrawTutorial,"ax",@progbits
	.type DrawTutorial,@function
.L_dt_actor_even:
	/* r24=x (uint8), r22=y (uint8), r20=frame -> Actor((x-17)&~1, (y+16)&~1, frame) */
	clr r25
	sbiw r24,17
	andi r24,254
	clr r23
	subi r22,lo8(-16)
	sbci r23,hi8(-16)
	andi r22,254
	jmp Actor

.L_dt_slot_xy:
	/* Load Y+2->r24, Y+3->r22; C=1 if draw_closed, else Z=1 if x==0 or y==0. */
	lds r24,arcade_draw_closed
	tst r24
	brne 1f
	ldd r24,Y+2
	tst r24
	breq 2f
	ldd r22,Y+3
	tst r22
2:
	clc
	ret
1:
	sec
	ret

DrawTutorial:
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	/* 1. Hose slots 3..5 behind player (arcade_enemies+15, stride 5). */
	ldi r28,lo8(arcade_enemies+15)
	ldi r29,hi8(arcade_enemies+15)
	ldi r17,3
.L_dt_hose_loop:
	rcall .L_dt_slot_xy
	brcc .+2
	rjmp .L_dt_done
	breq .L_dt_hose_next
	ld r20,Y
	cpi r20,50
	breq .L_dt_hose_next
	ldd r18,Y+4
	ldi r19,1
	sbrc r18,1
	clr r19
	mov r14,r19                  /* flip: 0=left, 1=right */
	ldi r19,142
	cpi r20,54
	brne 1f
	ldi r19,140
1:
	mov r15,r19                  /* end tile: 140 tip or 142 cable */
	clr r25
	sbiw r24,17
	andi r24,254
	movw r12,r24                 /* even wx */
	clr r23
	subi r22,lo8(-20)
	sbci r23,hi8(-20)
	mov r20,r15
	tst r14
	breq 2f
	ldi r20,141
2:
	mov r18,r14
	rcall TileSprite
	movw r24,r12
	adiw r24,8
	ldd r22,Y+3
	clr r23
	subi r22,lo8(-20)
	sbci r23,hi8(-20)
	ldi r20,141
	tst r14
	breq 3f
	mov r20,r15
3:
	mov r18,r14
	rcall TileSprite
.L_dt_hose_next:
	adiw r28,5
	dec r17
	brne .L_dt_hose_loop
	/* 2. Player slot 0 (arcade_enemies+0). */
	lds r24,arcade_draw_closed
	cpse r24,r1
	rjmp .L_dt_done
	lds r24,arcade_enemies+2
	tst r24
	breq .L_dt_enemies
	lds r22,arcade_enemies+3
	tst r22
	breq .L_dt_enemies
	lds r18,arcade_enemies
	cpi r18,50
	breq .L_dt_enemies
	lds r19,arcade_enemies+4
	ldi r21,65
	sbrc r19,1
	ldi r21,52
	lds r20,arcade_intro
	sbrs r20,4
	rjmp .L_dt_pl_tut
	/* FRONT_ENTRANCE: vertical iff code<2 || code==5; shovel on codes 0..3. */
	cpi r18,2
	brlo .L_dt_pl_vert
	cpi r18,5
	brne .L_dt_pl_epose
.L_dt_pl_vert:
	ldi r21,0
	sbrc r19,0
	ldi r21,26
.L_dt_pl_epose:
	mov r20,r18
	andi r20,1
	cpi r18,4
	brsh .L_dt_pl_draw
	subi r20,lo8(-2)
	rjmp .L_dt_pl_draw
.L_dt_pl_tut:
	ldi r20,0
	cpi r18,17
	brne 1f
	ldi r20,6
1:
	cpi r18,12
	brne 2f
	ldi r20,4
2:
	cpi r18,13
	brne .L_dt_pl_draw
	ldi r20,5
.L_dt_pl_draw:
	add r20,r21
	rcall .L_dt_actor_even
	/* 3. Pooka (slot 1) & Fygar (slot 2) BEFORE flames, honoring fl&2 facing. */
.L_dt_enemies:
	ldi r28,lo8(arcade_enemies+5)
	ldi r29,hi8(arcade_enemies+5)
	ldi r17,0
.L_dt_en_loop:
	rcall .L_dt_slot_xy
	brcs .L_dt_done_j
	breq .L_dt_en_skip
	ld r20,Y
	cpi r20,50
	brne 0f
.L_dt_en_skip:
	rjmp .L_dt_en_next
.L_dt_done_j:
	rjmp .L_dt_done
0:
	ldd r19,Y+4                  /* fl: bit 1 = LEFT */
	ldi r18,128
	tst r17
	breq 1f
	ldi r18,131
1:
	mov r21,r20
	sub r21,r18
	cpi r21,3
	brsh .L_dt_en_small
	/* Inflated 24x24: Pooka 116..118 L / 119..121 R; Fygar 122..124 L / 125..127 R. */
	ldi r20,116
	tst r17
	breq 2f
	ldi r20,122
2:
	add r20,r21
	sbrs r19,1
	subi r20,lo8(-3)
	clr r25
	sbiw r24,13
	andi r24,254
	clr r23
	subi r22,lo8(-20)
	sbci r23,hi8(-20)
	andi r22,254
	rcall LargeActor
	rjmp .L_dt_en_next
.L_dt_en_small:
	tst r17
	brne .L_dt_en_fygar
	cpi r20,35
	brne .L_dt_pk_walk
	ldi r20,81
	rjmp .L_dt_en_face
.L_dt_pk_walk:
	andi r20,1
	subi r20,lo8(-79)
	rjmp .L_dt_en_face
.L_dt_en_fygar:
	cpi r20,39
	brne .L_dt_fy_chk_flash
	ldi r20,92
	rjmp .L_dt_en_face
.L_dt_fy_chk_flash:
	ldd r18,Y+1
	cpi r18,12
	brne .L_dt_fy_walk
	ldi r20,91
	rjmp .L_dt_en_face
.L_dt_fy_walk:
	andi r20,1
	subi r20,lo8(-89)
.L_dt_en_face:
	sbrc r19,1
	rjmp .L_dt_en_draw
	subi r20,lo8(-4)             /* Pooka R = L + 4; Fygar R = L + 5 */
	tst r17
	breq .L_dt_en_draw
	inc r20
.L_dt_en_draw:
	rcall .L_dt_actor_even
.L_dt_en_next:
	adiw r28,5
	inc r17
	cpi r17,2
	breq .+2
	rjmp .L_dt_en_loop
	/* 4. Flames slots 6..8 (arcade_enemies+30, stride 5) with even alignment. */
	ldi r28,lo8(arcade_enemies+30)
	ldi r29,hi8(arcade_enemies+30)
	ldi r17,3
.L_dt_fl_loop:
	rcall .L_dt_slot_xy
	brcs .L_dt_done_j
	breq .L_dt_fl_next
	ld r20,Y
	subi r20,44
	cpi r20,6
	brsh .L_dt_fl_next
	subi r20,lo8(-104)
	rcall .L_dt_actor_even
.L_dt_fl_next:
	adiw r28,5
	dec r17
	brne .L_dt_fl_loop
	/* 5. Score popups & namco logo slots 9..13 (Y already == arcade_enemies+45). */
	ldi r17,5
.L_dt_sc_loop:
	rcall .L_dt_slot_xy
	brcc .+2
	rjmp .L_dt_done
	brne 0f
.L_dt_sc_skip:
	rjmp .L_dt_sc_next
0:
	ld r18,Y
	ldd r19,Y+1
	ldi r30,lo8(arcade_tutorial_score_pairs)
	ldi r31,hi8(arcade_tutorial_score_pairs)
	clr r25
.L_dt_sc_find:
	lpm r20,Z+
	lpm r21,Z+
	cp r20,r18
	brne 1f
	cp r21,r19
	breq .L_dt_sc_found
1:
	inc r25
	cpi r25,9
	brne .L_dt_sc_find
	rjmp .L_dt_sc_next
.L_dt_sc_found:
	/* Clamp namco logo Y in FRONT_ENTRANCE so it lands cleanly at wy=212 below cartoons. */
	lds r18,arcade_intro
	sbrs r18,4
	rjmp 2f
	cpi r22,197
	brlo 2f
	ldi r22,196
2:
	mov r12,r24
	mov r13,r22
	ldi r30,lo8(arcade_tutorial_score_quad_masks)
	ldi r31,hi8(arcade_tutorial_score_quad_masks)
	add r30,r25
	adc r31,r1
	lpm r15,Z                    /* quad mask */
	lsl r25
	lsl r25
	mov r14,r25                  /* glyph * 4 */
	ldi r16,0                    /* q = 0..3 */
.L_dt_sc_q:
	lsr r15
	brcc .L_dt_sc_qnext
	ldi r30,lo8(arcade_tutorial_score_quad_indices)
	ldi r31,hi8(arcade_tutorial_score_quad_indices)
	add r30,r14
	adc r31,r1
	add r30,r16
	adc r31,r1
	lpm r20,Z
	subi r20,lo8(-53)
	mov r24,r12
	clr r25
	sbiw r24,17
	andi r24,254
	sbrc r16,0
	adiw r24,8
	mov r22,r13
	clr r23
	subi r22,lo8(-16)
	sbci r23,hi8(-16)
	sbrs r16,1
	rjmp 3f
	subi r22,lo8(-8)
	sbci r23,hi8(-8)
3:
	/* In FRONT_ENTRANCE rows >= 14 (wy >= 112), blit namco against arcade_entrance_bot_tiles
	 * so it composites cleanly over Pooka's full-size cartoon tiles as it falls past. */
	clr r19
	lds r18,arcade_intro
	sbrs r18,4
	rjmp 4f
	tst r23
	brne 4f
	cpi r22,112
	brlo 4f
	ldi r19,hi8(arcade_entrance_bot_tiles)
	sts tile_table_hi,r19
4:
	ldi r18,64
	push r19
	rcall TileSprite
	pop r19
	tst r19
	breq .L_dt_sc_qnext
	ldi r19,hi8(arcade_title_tiles)
	sts tile_table_hi,r19
.L_dt_sc_qnext:
	inc r16
	cpi r16,4
	brne .L_dt_sc_q
.L_dt_sc_next:
	adiw r28,5
	dec r17
	breq .+2
	rjmp .L_dt_sc_loop
.L_dt_done:
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	ret
	.size DrawTutorial,.-DrawTutorial
