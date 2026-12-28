/* Authentic Playfield Map #3 attract-mode entrance (Logo, ArcadeEntranceInit,
 * ArcadeEntranceStep): deep navy sky (110), wavy navy/yellow horizon (111),
 * yellow ground (42), full-size 1:1 arcade bottom cartoons via mid-screen
 * bank split (arcade_entrance_bot_tiles at rows 18..25), seamless yellow-backed
 * DIG DUG logo in Phase 0 via pal[14] (LOGO_BG), authentic serrated tunnel
 * carving with rounded corners 0x04/0x05 (112..117), clean Phase 0->1 pit drop
 * with palette flip at tick 1066, and lossless 1-byte event stream with derived
 * namco/shovel slots. Zero extra SRAM. */

	.section .text.Logo,"ax",@progbits
	.type Logo,@function
Logo:
	/* Visible 6-row DIG DUG logo starts at row = ((logo_y + 20) >> 3) + 2 (6..8). */
	lds r24,arcade_enemies+70
	clr r25
	adiw r24,20
	lsr r25
	ror r24
	lsr r25
	ror r24
	lsr r25
	ror r24
	subi r24,lo8(-2)
	lds r18,arcade_game_state+11
	cp r18,r24
	breq .L_logo_ret
	sts arcade_game_state+11,r24
	lds r25,arcade_game_state+4  /* phase: 0=yellow ground, >=1=black pit */
	tst r25
	breq .L_logo_draw
	/* Clear pit rows 6..13, cols 4..23 to black (128); leave navy sky rows 4..5 untouched. */
	ldi r26,lo8(vram+172)        /* vram + 6*28 + 4 */
	ldi r27,hi8(vram+172)
	ldi r18,8
	ldi r21,128
.L_logo_clr_row:
	ldi r19,20
.L_logo_clr_col:
	st X+,r21
	dec r19
	brne .L_logo_clr_col
	adiw r26,8
	dec r18
	brne .L_logo_clr_row
.L_logo_draw:
	/* Stamp 6 rows x 20 cols from arcade_entrance_logo at vram + row*28 + 4. */
	ldi r18,28
	mul r24,r18
	movw r26,r0
	clr r1
	subi r26,lo8(-(vram+4))
	sbci r27,hi8(-(vram+4))
	ldi r30,lo8(arcade_logo_tiles)
	ldi r31,hi8(arcade_logo_tiles)
	ldi r18,6
.L_logo_row:
	ldi r19,20
.L_logo_col:
	lpm r20,Z+
	tst r25
	brne .L_logo_store
	tst r20
	brne .L_logo_store
	adiw r26,1                   /* keep yellow ground on empty outer corners in phase 0 */
	rjmp .L_logo_next
.L_logo_store:
	ori r20,128
	st X+,r20
.L_logo_next:
	dec r19
	brne .L_logo_col
	adiw r26,8
	dec r18
	brne .L_logo_row
.L_logo_ret:
	ret
	.size Logo,.-Logo

	.section .text.ArcadeEntranceInit,"ax",@progbits
	.global ArcadeEntranceInit
	.type ArcadeEntranceInit,@function
ArcadeEntranceInit:
	lds r24,arcade_intro
	andi r24,2
	ori r24,16                   /* FRONT_ENTRANCE */
	sts arcade_intro,r24
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ldi r24,12
1:
	st Z+,r1
	dec r24
	brne 1b
	ldi r24,255
	sts arcade_game_state+11,r24
	/* Copy 71 initial sprite bytes. */
	ldi r30,lo8(arcade_entrance_initial_sprites)
	ldi r31,hi8(arcade_entrance_initial_sprites)
	ldi r26,lo8(arcade_enemies)
	ldi r27,hi8(arcade_enemies)
	ldi r24,71
2:
	lpm r25,Z+
	st X+,r25
	dec r24
	brne 2b
	/* Paint authentic Playfield Map #3:
	 * rows 0..1 black (128), rows 2..4 navy sky (238), row 5 horizon (239),
	 * rows 6..33 yellow ground (170), rows 34..35 black (128). */
	ldi r26,lo8(vram)
	ldi r27,hi8(vram)
	ldi r24,56
	ldi r25,128
	rcall .L_ent_fill
	ldi r24,84
	ldi r25,238                  /* 128 + 110: deep navy sky */
	rcall .L_ent_fill
	ldi r24,28
	ldi r25,239                  /* 128 + 111: wavy navy/yellow horizon */
	rcall .L_ent_fill
	ldi r18,28                   /* 28 rows (6..33) x 28 cols = 784 yellow cells */
	ldi r25,170                  /* 128 + 42: solid yellow ground */
3:
	ldi r24,28
	rcall .L_ent_fill
	dec r18
	brne 3b
	ldi r24,56
	ldi r25,128
	rcall .L_ent_fill
	/* Stamp full-size 1:1 arcade bottom cartoons (arcade_entrance_bot_tiles)
	 * at rows 18..25 so white-pill namco lands cleanly below at wy=212.
	 * Sequential tile counter r20 skips reserved slot 42 (solid yellow). */
	clr r20
	ldi r30,lo8(arcade_entrance_bot_mask)
	ldi r31,hi8(arcade_entrance_bot_mask)
	/* 1. Dig Dug (64x64): rows 18..25, cols 2..9 (vram + 506). */
	ldi r26,lo8(vram+506)
	ldi r27,hi8(vram+506)
	rcall .L_ent_stamp_mask8
	/* 2. Pooka (32x32): rows 22..25, cols 15..18 (vram + 631), all 16 cells. */
	ldi r26,lo8(vram+631)
	ldi r27,hi8(vram+631)
	ldi r18,4
4:
	ldi r19,4
5:
	rcall .L_ent_put_bot
	adiw r26,1
	dec r19
	brne 5b
	adiw r26,24
	dec r18
	brne 4b
	/* 3. Fygar (64x64): rows 18..25, cols 19..26 (vram + 523). */
	ldi r26,lo8(vram+523)
	ldi r27,hi8(vram+523)
	rcall .L_ent_stamp_mask8
	rjmp Logo

.L_ent_fill:
	st X+,r25
	dec r24
	brne .L_ent_fill
	ret
.L_ent_put_bot:
	cpi r20,42
	brne 6f
	inc r20
6:
	mov r21,r20
	ori r21,128
	st X,r21
	inc r20
	ret
.L_ent_stamp_mask8:
	ldi r18,8
7:
	lpm r22,Z+
	ldi r19,8
8:
	lsr r22
	brcc 9f
	rcall .L_ent_put_bot
9:
	adiw r26,1
	dec r19
	brne 8b
	adiw r26,20
	dec r18
	brne 7b
	ret
	.size ArcadeEntranceInit,.-ArcadeEntranceInit

	.section .text.ArcadeEntranceStep,"ax",@progbits
	.global ArcadeEntranceStep
	.type ArcadeEntranceStep,@function
ArcadeEntranceStep:
	push r28
	push r29
	ldi r28,lo8(arcade_game_state)
	ldi r29,hi8(arcade_game_state)
	ldd r20,Y+4                  /* old phase */
	cpi r20,2
	brne .+2
	rjmp .L_es_done0
	push r20                     /* save old phase for 0->1 pit transition */
	ld r18,Y
	ldd r19,Y+1
	subi r18,-1
	sbci r19,-1
	st Y,r18
	std Y+1,r19
	/* Compact 1-byte (dt_code<<6 | pid) repeat stream with dt countdown in G+9. */
	ldd r18,Y+9                  /* dt_wait */
	tst r18
	breq .+2
	rjmp .L_es_dec_wait
	ldd r24,Y+2                  /* stream_at */
	ldd r25,Y+3
	ldd r18,Y+5                  /* rep_count */
	tst r18
	brne .L_es_have_run
	movw r30,r24
	subi r30,lo8(-(arcade_entrance_stream))
	sbci r31,hi8(-(arcade_entrance_stream))
	lpm r18,Z+
	std Y+5,r18
	lpm r18,Z
	std Y+6,r18
	std Y+7,r1
.L_es_have_run:
	ldd r19,Y+7
	movw r22,r24
	subi r22,-2
	sbci r23,-1
	movw r30,r22
	add r30,r19
	adc r31,r1
	subi r30,lo8(-(arcade_entrance_stream))
	sbci r31,hi8(-(arcade_entrance_stream))
	lpm r26,Z                    /* token = (dt_code << 6) | pid */
	std Y+10,r26
	inc r19
	std Y+7,r19
	ldd r21,Y+6
	cpse r19,r21
	rjmp .L_es_keep_at
	std Y+7,r1
	ldd r21,Y+5
	dec r21
	std Y+5,r21
	cpse r21,r1
	rjmp .L_es_keep_at
	movw r24,r22
	add r24,r19
	adc r25,r1
.L_es_keep_at:
	std Y+2,r24
	std Y+3,r25
	/* Decode dt_code (0->1, 1->2, 2->4, 3->60). */
	ldi r18,1
	cpi r26,64
	brlo .L_es_dec_wait
	ldi r18,2
	cpi r26,128
	brlo .L_es_dec_wait
	ldi r18,4
	cpi r26,192
	brlo .L_es_dec_wait
	ldi r18,60
.L_es_dec_wait:
	dec r18
	std Y+9,r18
	breq .+2
	rjmp .L_es_after_pat
	/* Event fires on this tick: apply pair-table deltas for pid = token & 63. */
	ldd r18,Y+8
	inc r18
	std Y+8,r18
	ldd r18,Y+10
	andi r18,63
	clr r19
	lsl r18
	rol r19
	movw r30,r18
	subi r30,lo8(-(arcade_entrance_offsets))
	sbci r31,hi8(-(arcade_entrance_offsets))
	lpm r24,Z+
	lpm r25,Z
	movw r30,r24
	subi r30,lo8(-(arcade_entrance_patterns))
	sbci r31,hi8(-(arcade_entrance_patterns))
	lpm r21,Z+                   /* change count */
.L_es_pat_loop:
	lpm r22,Z+                   /* pair_id */
	movw r18,r30                 /* save pattern pointer */
	clr r23
	lsl r22
	rol r23
	movw r30,r22
	subi r30,lo8(-(arcade_entrance_pairs))
	sbci r31,hi8(-(arcade_entrance_pairs))
	lpm r28,Z+                   /* target index */
	lpm r26,Z                    /* delta */
	movw r30,r18                 /* restore pattern pointer */
	cpi r28,71
	brsh .L_es_not_spr
	clr r29
	subi r28,lo8(-(arcade_enemies))
	sbci r29,hi8(-(arcade_enemies))
	ld r24,Y
	add r24,r26
	st Y,r24
	rjmp .L_es_pat_next
.L_es_not_spr:
	add r20,r26
.L_es_pat_next:
	dec r21
	brne .L_es_pat_loop
	sts arcade_game_state+4,r20
	/* Derive namco slots 10..12 (arcade_enemies+50..64) from slot 9 (+45..49). */
	lds r24,arcade_enemies+47    /* x0 */
	lds r25,arcade_enemies+48    /* y0 */
	ldi r28,lo8(arcade_enemies+50)
	ldi r29,hi8(arcade_enemies+50)
	ldi r21,3
.L_es_namco:
	subi r24,lo8(-16)
	brcc .L_es_nam_clamp
	cpi r24,242
	brlo .L_es_nam_ok
.L_es_nam_clamp:
	ldi r24,241
.L_es_nam_ok:
	std Y+2,r24
	std Y+3,r25
	adiw r28,5
	dec r21
	brne .L_es_namco
	/* Derive shovel slot 13 (Y already == arcade_enemies+65 after 3x adiw 5!). */
	ldi r24,56
	st Y,r24
	ldi r24,6
	std Y+1,r24
	std Y+4,r1
	lds r24,arcade_enemies       /* Dig Dug code */
	cpi r24,4
	brsh .L_es_sh_off
	lds r24,arcade_enemies+2
	lds r25,arcade_enemies+3
	rjmp .L_es_sh_set
.L_es_sh_off:
	clr r24
	clr r25
.L_es_sh_set:
	std Y+2,r24
	std Y+3,r25
.L_es_after_pat:
	pop r18                      /* r18 = old phase, r20 = new phase */
	tst r20
	breq .L_es_carve
	tst r18
	breq .+2
	rjmp .L_es_finish
	/* Phase 0 -> 1 (tick 1066): erase horizon row 5 to navy sky, open black pit
	 * rows 6..13 cols 2..25, flip pal[14] (LOGO_BG) from yellow to black, and
	 * force Logo() redraw onto the black pit. */
	ldi r26,lo8(vram+140)        /* row 5, col 0 */
	ldi r27,hi8(vram+140)
	ldi r24,28
	ldi r25,238                  /* 128 + 110: deep navy sky */
	rcall .L_ent_fill
	ldi r26,lo8(vram+170)        /* row 6, col 2 */
	ldi r27,hi8(vram+170)
	ldi r18,8
	ldi r25,128                  /* black pit */
2:
	ldi r24,24
	rcall .L_ent_fill
	adiw r26,4
	dec r18
	brne 2b
	ldi r24,255
	sts arcade_game_state+11,r24
	ldi r22,15
	ldi r24,lo8(arcade_intro_black_palette)
	ldi r25,hi8(arcade_intro_black_palette)
	call SetPalette
	rjmp .L_es_finish
.L_es_carve:
	/* Procedural serrated tunnel carving tracking Dig Dug (x, y) during phase 0.
	 * Tile indices: 238=navy, 240=0x02(R), 241=0x03(L), 242=0x04(BR),
	 *               243=0x05(BL), 244=0x08(T), 245=0x09(B). */
	lds r24,arcade_enemies+2     /* x */
	lds r22,arcade_enemies+3     /* y */
	cpi r22,20
	brlo .L_es_carve_done
	cpi r24,33
	brne .L_es_chk_horiz
	/* Left vertical shaft going down (cols 2..3). */
	ldi r25,238                  /* erase horizon at row 5 cols 2..3 */
	sts vram+142,r25
	sts vram+143,r25
	mov r18,r22
	subi r18,lo8(-24)
	lsr r18
	lsr r18
	lsr r18                      /* r = (y + 24) >> 3 */
	cpi r18,6
	brlo .L_es_carve_done
	cpi r18,14
	brlo 9f
.L_es_carve_done:
	rjmp .L_es_finish
9:
	ldi r24,241                  /* 0x03 left serrated */
	ldi r25,240                  /* 0x02 right serrated */
	cpi r18,13
	brne 4f
	ldi r24,243                  /* 0x05 rounded bottom-left corner */
	ldi r25,245                  /* 0x09 bottom serrated */
4:
	ldi r19,2
	rcall .L_es_vpair
	rjmp .L_es_finish
.L_es_chk_horiz:
	cpi r22,80
	brne .L_es_chk_right
	cpi r24,209
	breq .L_es_chk_right
	/* Bottom horizontal tunnel going right (rows 12..13, cols 3..25). */
	mov r18,r24
	subi r18,9
	lsr r18
	lsr r18
	lsr r18                      /* c = (x - 9) >> 3 */
	cpi r18,3
	brlo .L_es_finish
	cpi r18,26
	brsh .L_es_finish
	ldi r30,lo8(vram+336)        /* row 12 */
	ldi r31,hi8(vram+336)
	add r30,r18
	adc r31,r1
	ldi r24,244                  /* 0x08 top serrated */
	ldi r25,245                  /* 0x09 bottom serrated */
	cpi r18,3
	brne 5f
	ldi r24,128                  /* black inner corner at (12,3) */
5:
	cpi r18,25
	brne 6f
	ldi r24,240                  /* 0x02 right wall */
	ldi r25,242                  /* 0x04 rounded bottom-right corner */
6:
	st Z,r24
	std Z+28,r25
	rjmp .L_es_finish
.L_es_chk_right:
	cpi r24,209
	brne .L_es_finish
	/* Right vertical shaft going up (cols 24..25). */
	mov r18,r22
	subi r18,lo8(-16)
	lsr r18
	lsr r18
	lsr r18                      /* r = (y + 16) >> 3 */
	cpi r18,5
	brne 7f
	ldi r25,238                  /* erase horizon at row 5 cols 24..25 */
	sts vram+164,r25
	sts vram+165,r25
	rjmp .L_es_finish
7:
	cpi r18,6
	brlo .L_es_finish
	cpi r18,13
	brsh .L_es_finish
	ldi r24,241                  /* 0x03 left serrated */
	ldi r25,240                  /* 0x02 right serrated */
	ldi r19,24
	rcall .L_es_vpair
	cpi r18,12
	brne .L_es_finish
	ldi r24,128                  /* black inner corner at (12,24) */
	st Z,r24
	ldi r19,242                  /* 0x04 rounded bottom-right corner at (13,25) */
	std Z+29,r19
.L_es_finish:
	rcall Logo
	ldi r24,1
	lds r25,arcade_game_state+4
	cpi r25,2
	brne .L_es_ret
.L_es_done0:
	clr r24
.L_es_ret:
	pop r29
	pop r28
	ret
.L_es_vpair:
	ldi r22,28
	mul r18,r22
	movw r30,r0
	clr r1
	add r30,r19
	adc r31,r1
	subi r30,lo8(-(vram))
	sbci r31,hi8(-(vram))
	st Z,r24
	std Z+1,r25
	ret
	.size ArcadeEntranceStep,.-ArcadeEntranceStep
