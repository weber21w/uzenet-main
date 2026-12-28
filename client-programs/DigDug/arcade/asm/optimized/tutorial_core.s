/* Hand-optimized tutorial_core.o routines:
 *   ArcadeTutorialInit, ArcadeTutorialStep.
 * Rows 0..13 render from arcade_title_tiles via dd_core mid-screen split so
 * the DIG DUG logo, black pit, and deep-navy sky remain seamlessly intact
 * across the Entrance -> Tutorial wipe and throughout the Tutorial screen.
 * Compact 1-byte dt + span cmd 73 stream saves ~398 bytes of flash. */

	.section .text.ArcadeTutorialInit,"ax",@progbits
.global ArcadeTutorialInit
	.type ArcadeTutorialInit,@function
ArcadeTutorialInit:
	lds r24,arcade_intro
	andi r24,2
	ori r24,32
	sts arcade_intro,r24
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ldi r20,6
0:
	st Z+,r1
	dec r20
	brne 0b
	ldi r24,2
	sts arcade_game_state+4,r24
	ldi r30,lo8(arcade_tutorial_initial_sprites)
	ldi r31,hi8(arcade_tutorial_initial_sprites)
	ldi r26,lo8(arcade_enemies)
	ldi r27,hi8(arcade_enemies)
	ldi r20,70
1:
	lpm r24,Z+
	st X+,r24
	dec r20
	brne 1b
	/* Paint rows 0..13 using arcade_title_tiles indices:
	 * rows 0..1 black (128), rows 2..5 navy sky (238),
	 * rows 6..13 cols 0..1 & 26..27 yellow (170), cols 2..25 black pit (128). */
	ldi r26,lo8(vram)
	ldi r27,hi8(vram)
	ldi r20,56
	ldi r21,128
	rcall .L_ti_fill
	ldi r20,112
	ldi r21,238                  /* 128 + 110: deep navy sky */
	rcall .L_ti_fill
	ldi r18,8
.L_ti_pit_row:
	ldi r20,2
	ldi r21,170                  /* 128 + 42: solid yellow wall */
	rcall .L_ti_fill
	ldi r20,24
	ldi r21,128                  /* black pit */
	rcall .L_ti_fill
	ldi r20,2
	ldi r21,170
	rcall .L_ti_fill
	dec r18
	brne .L_ti_pit_row
	/* RLE decode rows 14..35 (vram+392..vram+1007) from arcade_tutorial_init_runs_v2. */
	ldi r30,lo8(arcade_tutorial_init_runs_v2)
	ldi r31,hi8(arcade_tutorial_init_runs_v2)
	ldi r24,lo8(vram+1008)
	ldi r25,hi8(vram+1008)
2:
	lpm r20,Z+
	lpm r21,Z+
	subi r21,128
	tst r20
	breq 3f
	rcall .L_ti_fill
3:
	cp r26,r24
	cpc r27,r25
	brlo 2b
	/* Stamp DIG DUG logo (6 rows x 20 cols) at rows 8..13, cols 4..23 (vram + 228). */
	ldi r26,lo8(vram+228)
	ldi r27,hi8(vram+228)
	ldi r30,lo8(arcade_logo_tiles)
	ldi r31,hi8(arcade_logo_tiles)
	ldi r18,6
.L_ti_logo_row:
	ldi r19,20
.L_ti_logo_col:
	lpm r20,Z+
	ori r20,128
	st X+,r20
	dec r19
	brne .L_ti_logo_col
	adiw r26,8
	dec r18
	brne .L_ti_logo_row
	ret

.L_ti_fill:
	st X+,r21
	dec r20
	brne .L_ti_fill
	ret
	.size ArcadeTutorialInit,.-ArcadeTutorialInit

	.section .text.ArcadeTutorialStep,"ax",@progbits
.global ArcadeTutorialStep
	.type ArcadeTutorialStep,@function
ArcadeTutorialStep:
	lds r21,arcade_game_state+4
	cpi r21,6
	brne 9f
	ldi r24,0
	ret
9:
	lds r26,arcade_game_state
	lds r27,arcade_game_state+1
	adiw r26,1
	sts arcade_game_state,r26
	sts arcade_game_state+1,r27
	lds r30,arcade_game_state+2
	lds r31,arcade_game_state+3
	subi r30,lo8(-(arcade_tutorial_events_v2))
	sbci r31,hi8(-(arcade_tutorial_events_v2))
	lds r22,arcade_game_state+5  /* dt_wait */
	tst r22
	brne .L_ts_dec
	lpm r22,Z+                   /* fetch next 1-byte dt */
	rcall .L_ts_save_ptr
	subi r30,lo8(-(arcade_tutorial_events_v2))
	sbci r31,hi8(-(arcade_tutorial_events_v2))
.L_ts_dec:
	dec r22
	sts arcade_game_state+5,r22
	breq .+2
	rjmp .L_ts_ret1
	lpm r20,Z+                   /* command count */
.L_ts_cmd:
	tst r20
	brne .+2
	rjmp .L_ts_done
	dec r20
	lpm r24,Z+
	lpm r25,Z+
	cpi r24,70
	brsh 1f
	ldi r26,lo8(arcade_enemies)
	ldi r27,hi8(arcade_enemies)
	add r26,r24
	adc r27,r1
	st X,r25
	rjmp .L_ts_cmd
1:
	brne 2f
	mov r21,r25
	rjmp .L_ts_cmd
2:
	cpi r24,71
	brne 4f
	lpm r18,Z+
	subi r18,128
	ldi r19,28
	mul r25,r19
	movw r26,r0
	clr r1
	subi r26,lo8(-(vram))
	sbci r27,hi8(-(vram))
	/* Preserve DIG DUG logo in cols 4..23 when curtain wipe clears rows 8..13. */
	cpi r25,8
	brlo .L_ts_row_all
	cpi r25,14
	brsh .L_ts_row_all
	ldi r19,4
	rcall .L_ts_fill
	adiw r26,20
	ldi r19,4
	rcall .L_ts_fill
	rjmp .L_ts_cmd
.L_ts_row_all:
	ldi r19,28
	rcall .L_ts_fill
	rjmp .L_ts_cmd
4:
	cpi r24,72
	brne 5f
	mov r26,r25
	lpm r27,Z+
	lpm r18,Z+
	subi r18,128
	subi r26,lo8(-(vram))
	sbci r27,hi8(-(vram))
	st X,r18
	rjmp .L_ts_cmd
5:
	/* cmd 73: contiguous span (at_lo=r25, at_hi, len, tile0..tile_{len-1}). */
	mov r26,r25
	lpm r27,Z+
	lpm r19,Z+
	subi r26,lo8(-(vram))
	sbci r27,hi8(-(vram))
6:
	lpm r18,Z+
	subi r18,128
	st X+,r18
	dec r19
	brne 6b
	rjmp .L_ts_cmd
.L_ts_done:
	sts arcade_game_state+4,r21
	rcall .L_ts_save_ptr
	cpi r21,6
	breq .L_ts_ret0
.L_ts_ret1:
	ldi r24,1
	ret
.L_ts_ret0:
	ldi r24,0
	ret
.L_ts_fill:
	st X+,r18
	dec r19
	brne .L_ts_fill
	ret
.L_ts_save_ptr:
	subi r30,lo8(arcade_tutorial_events_v2)
	sbci r31,hi8(arcade_tutorial_events_v2)
	sts arcade_game_state+2,r30
	sts arcade_game_state+3,r31
	ret
	.size ArcadeTutorialStep,.-ArcadeTutorialStep
