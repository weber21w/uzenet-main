/* Hand-optimized Namco life cycle, death/respawn state machine, and fixed HUD
 * (replaces all 12 compiler-baseline routines in life_core.o, eliminating all 4 division calls). */

	.section .text.HudTile,"ax",@progbits
	.type HudTile,@function
HudTile:
	/* r24=column (0..31), r22=tile. 0 pushes! Preserves r18..r21, r26..r29. */
	andi r22,127
	ldi r25,32
	mul r22,r25
	movw r22,r0
	clr r1
	subi r22,lo8(-(arcade_game_tiles))
	sbci r23,hi8(-(arcade_game_tiles))
	mov r30,r24
	clr r31
	lsl r30
	rol r31
	subi r30,lo8(-(arcade_hud_pointers))
	sbci r31,hi8(-(arcade_hud_pointers))
	st Z+,r22
	st Z,r23
	ret
	.size HudTile,.-HudTile

	.section .text.ArcadeHudInit,"ax",@progbits
	.global ArcadeHudInit
	.type ArcadeHudInit,@function
ArcadeHudInit:
	/* Fill all 32 fixed HUD pointers with blank glyph (tile 127 = 255 & 127). 0 pushes! */
	ldi r30,lo8(arcade_hud_pointers)
	ldi r31,hi8(arcade_hud_pointers)
	ldi r24,lo8(arcade_game_tiles+127*32)
	ldi r25,hi8(arcade_game_tiles+127*32)
	ldi r22,32
1:
	st Z+,r24
	st Z+,r25
	dec r22
	brne 1b
	ret
	.size ArcadeHudInit,.-ArcadeHudInit

	.section .text.HudDigits,"ax",@progbits
	.type HudDigits,@function
HudDigits:
	/* r24=column, r23:r22:r21:r20=units (0..99999 -> fits 24-bit r22:r21:r20!).
	 * Zero division calls (__udivmodsi4 eliminated!), only 3 pushes instead of 10! */
	push r16
	push r17
	push r28
	mov r28,r24                  /* col */
	mov r16,r20                  /* val lo */
	mov r17,r21                  /* val mid */
	mov r20,r22                  /* val hi (0..1) */
	/* Trailing '0' at col + 5. */
	subi r24,lo8(-5)
	ldi r22,208
	rcall HudTile
	clr r19                      /* seen_nonzero = 0 */
	/* Place 0: 10000 (0x002710) */
	ldi r21,0x10
	ldi r26,0x27
	clr r27
	rcall .L_hd_place
	/* Place 1: 1000 (0x0003E8) */
	ldi r21,0xE8
	ldi r26,0x03
	rcall .L_hd_place
	/* Place 2: 100 (0x000064) */
	ldi r21,100
	clr r26
	rcall .L_hd_place
	/* Place 3: 10 (0x00000A) */
	ldi r21,10
	rcall .L_hd_place
	/* Place 4: ones (always displayed, even if 0!) -> remaining r16 */
	mov r24,r28
	mov r22,r16
	subi r22,lo8(-208)
	rcall HudTile
	pop r28
	pop r17
	pop r16
	ret

.L_hd_place:
	/* Subtract 24-bit r27:r26:r21 from r20:r17:r16, counting digit in r18. */
	clr r18
1:
	cp r16,r21
	cpc r17,r26
	cpc r20,r27
	brlo 2f
	sub r16,r21
	sbc r17,r26
	sbc r20,r27
	inc r18
	rjmp 1b
2:
	or r19,r18                   /* seen_nonzero |= digit */
	ldi r22,251
	tst r19
	breq 3f
	mov r22,r18
	subi r22,lo8(-208)
3:
	mov r24,r28
	inc r28
	rjmp HudTile
	.size HudDigits,.-HudDigits

	.section .text.ArcadeHighScore,"ax",@progbits
	.global ArcadeHighScore
	.type ArcadeHighScore,@function
ArcadeHighScore:
	lds r22,high_score+0
	lds r23,high_score+1
	lds r24,high_score+2
	clr r25
	ret
	.size ArcadeHighScore,.-ArcadeHighScore

	.section .text.ArcadeHudRound,"ax",@progbits
	.global ArcadeHudRound
	.type ArcadeHudRound,@function
ArcadeHudRound:
	/* Zero division calls (__udivmodqi4 eliminated!), 0 pushes! */
	ldi r24,25
	ldi r22,113
	rcall HudTile
	lds r18,arcade_game_state+7  /* round (0..255) */
	clr r19                      /* hundreds */
1:
	cpi r18,100
	brlo 2f
	subi r18,100
	inc r19
	rjmp 1b
2:
	ldi r22,255
	tst r19
	breq 3f
	mov r22,r19
	subi r22,lo8(-208)
3:
	ldi r24,26
	rcall HudTile
	clr r19                      /* tens */
4:
	cpi r18,10
	brlo 5f
	subi r18,10
	inc r19
	rjmp 4b
5:
	mov r22,r19
	subi r22,lo8(-208)
	ldi r24,27
	rcall HudTile
	mov r22,r18
	subi r22,lo8(-208)
	ldi r24,28
	rjmp HudTile
	.size ArcadeHudRound,.-ArcadeHudRound

	.section .text.ArcadeIntroStart,"ax",@progbits
	.global ArcadeIntroStart
	.type ArcadeIntroStart,@function
ArcadeIntroStart:
	ldi r24,1
	sts arcade_intro,r24
	ldi r25,4
	sts arcade_life+0,r25
	ldi r25,193
	sts arcade_demo+0,r25
	ldi r25,8
	sts arcade_demo+1,r25
	lds r25,arcade_game_state+7
	cpi r25,1
	breq 1f
	clr r24
1:
	sts arcade_demo+2,r24
	lds r24,arcade_game_state+5
	ori r24,16
	sts arcade_game_state+5,r24
	ldi r24,1
	jmp ArcadeLifeSound
	.size ArcadeIntroStart,.-ArcadeIntroStart

	.section .text.ArcadeLifeScoreChanged,"ax",@progbits
	.global ArcadeLifeScoreChanged
	.type ArcadeLifeScoreChanged,@function
ArcadeLifeScoreChanged:
	push r12
	push r13
	push r14
	push r15
	rcall ArcadeScore
	movw r12,r22
	movw r14,r24
	lds r20,high_score+0
	lds r21,high_score+1
	lds r22,high_score+2
	clr r23
	mov r24,r20
	or r24,r21
	or r24,r22
	brne 1f
	ldi r20,lo8(1000)
	ldi r21,hi8(1000)
1:
	cp r20,r12
	cpc r21,r13
	cpc r22,r14
	cpc r23,r15
	brsh 2f
	movw r20,r12
	movw r22,r14
2:
	sts high_score+0,r20
	sts high_score+1,r21
	sts high_score+2,r22
	ldi r24,14
	rcall HudDigits
	movw r20,r12
	movw r22,r14
	ldi r24,4
	rcall HudDigits
	ldi r24,1
	ldi r22,81
	lds r18,arcade_coop
	sbrc r18,0
	ldi r22,82
	rcall HudTile
	ldi r24,2
	ldi r22,111
	rcall HudTile
	ldi r24,11
	ldi r22,103
	rcall HudTile
	ldi r24,12
	ldi r22,104
	rcall HudTile
	pop r15
	pop r14
	pop r13
	pop r12
	rjmp ArcadeHudRound
	.size ArcadeLifeScoreChanged,.-ArcadeLifeScoreChanged

	.section .text.ArcadeLifeLivesChanged,"ax",@progbits
	.global ArcadeLifeLivesChanged
	.type ArcadeLifeLivesChanged,@function
ArcadeLifeLivesChanged:
	ldi r24,21
	ldi r22,90
	rcall HudTile
	ldi r24,22
	ldi r22,91
	rcall HudTile
	lds r22,arcade_life+2
	cpi r22,10
	brlo 1f
	ldi r22,9
1:
	subi r22,lo8(-208)
	ldi r24,23
	rjmp HudTile
	.size ArcadeLifeLivesChanged,.-ArcadeLifeLivesChanged

	.section .text.ArcadeLifeInit,"ax",@progbits
	.global ArcadeLifeInit
	.type ArcadeLifeInit,@function
ArcadeLifeInit:
	ldi r30,lo8(arcade_life)
	ldi r31,hi8(arcade_life)
	st Z+,r1
	st Z+,r1
	ldi r24,2
	st Z+,r24
	st Z,r1
	rcall ArcadeLifeLivesChanged
	rjmp ArcadeLifeScoreChanged
	.size ArcadeLifeInit,.-ArcadeLifeInit

	.section .text.ArcadePlayerHit,"ax",@progbits
	.global ArcadePlayerHit
	.type ArcadePlayerHit,@function
ArcadePlayerHit:
	call CoopTryKnockout
	tst r25
	brne .L_aph_1p
	ret
.L_aph_1p:
	lds r25,arcade_life+3
	andi r25,0xFE
	or r25,r24
	sts arcade_life+3,r25
	lds r25,arcade_game_state+5
	sbrc r25,7
	ret
	ori r25,128
	sts arcade_game_state+5,r25
	sts arcade_life+0,r1
	ldi r25,160
	sts arcade_life+1,r25
	tst r24
	brne 1f
	ldi r24,11
	mul r22,r24
	movw r30,r0
	clr r1
	subi r30,lo8(-(arcade_enemies))
	sbci r31,hi8(-(arcade_enemies))
	ld r24,Z
	andi r24,0xFD
	st Z,r24
	ldi r25,0x20
	sbrc r24,0
	ldi r25,0x24
	std Z+8,r25
1:
	sts arcade_game_state+17,r1
	ldi r24,4
	call ArcadeLifeSound
	lds r25,arcade_game_state+2
	ldi r24,0x4C
	sbrc r25,1
	ldi r24,0x4D
	sts arcade_game_state+6,r24
	lds r25,arcade_coop
	sbrc r25,3
	jmp CoopCopyToP2
	ret
	.size ArcadePlayerHit,.-ArcadePlayerHit

	.section .text.ArcadeGameOverTextVisible,"ax",@progbits
	.global ArcadeGameOverTextVisible
	.type ArcadeGameOverTextVisible,@function
ArcadeGameOverTextVisible:
	lds r24,arcade_life+0
	cpi r24,6
	brlo 1f
	lds r24,arcade_life+1
	cpi r24,65
	breq 1f
	ldi r24,1
	ret
1:
	clr r24
	ret
	.size ArcadeGameOverTextVisible,.-ArcadeGameOverTextVisible

	.section .text.ArcadeLifeFrame,"ax",@progbits
	.global ArcadeLifeFrame
	.type ArcadeLifeFrame,@function
ArcadeLifeFrame:
	/* Fast 0-push path for normal active gameplay (phase==0 && !(G_FLAGS&128))! */
	ldi r30,lo8(arcade_life)
	ldi r31,hi8(arcade_life)
	ldd r25,Z+3
	sbrs r25,7
	rjmp 1f
	clr r24
	ret
1:
	ld r25,Z
	tst r25
	breq 18f
	rjmp .L_lf_not_active
18:
	lds r18,arcade_game_state+5
	sbrs r18,7
	rjmp .L_lf_ret0
	lds r24,arcade_game_state+35
	sbrc r24,1
	rjmp .L_lf_ret0
	/* Active death animation timer countdown. */
	ldd r24,Z+1
	dec r24
	std Z+1,r24
	cpi r24,100
	brne .L_lf_d80
	rcall ArcadePopupClear
	sts arcade_rock_popup+0,r1
	sts arcade_rock_popup+1,r1
	lds r24,arcade_fruit+4
	andi r24,0x3B
	sts arcade_fruit+4,r24
	lds r24,arcade_game_state+24
	sbrs r24,1
	rjmp 2f
	ldi r24,128
	sts arcade_game_state+24,r24
2:
	ldi r30,lo8(arcade_enemies)
	ldi r31,hi8(arcade_enemies)
	ldi r18,8
	ldi r19,0x32
3:
	ldd r24,Z+1
	andi r24,0xBF
	std Z+1,r24
	ldd r24,Z+2
	andi r24,0xBB
	std Z+2,r24
	std Z+8,r19
	adiw r30,11
	dec r18
	brne 3b
	sts arcade_life+3,r1
	rcall ArcadeHarpoonClearCable
	rjmp .L_lf_ret1
.L_lf_d80:
	cpi r24,80
	brne .L_lf_d52
	ldi r24,5
	call ArcadeLifeSound
	ldi r24,0x14
	sts arcade_game_state+6,r24
	lds r24,arcade_game_state+24
	sbrs r24,7
	rjmp 4f
	andi r24,0x7F
	sts arcade_game_state+24,r24
	ldi r24,34
	sts arcade_life+1,r24
	rjmp .L_lf_dface
4:
	lds r24,arcade_game_state+8
	ori r24,8
	sts arcade_game_state+8,r24
	rjmp .L_lf_dface
.L_lf_d52:
	ldi r25,0x15
	cpi r24,52
	breq .L_lf_danim
	ldi r25,0x16
	cpi r24,32
	breq .L_lf_danim
	ldi r25,0x17
	cpi r24,20
	breq .L_lf_danim
	tst r24
	brne .L_lf_ret1
	ldi r24,0x32
	sts arcade_game_state+6,r24
	sts arcade_game_state+0,r1
	ldi r24,80
	sts arcade_game_state+1,r24
	ldi r24,1
	st Z,r24
	ldi r24,60
	std Z+1,r24
.L_lf_ret1:
	ldi r24,1
	ret
.L_lf_ret0:
	clr r24
	ret
.L_lf_danim:
	sts arcade_game_state+6,r25
.L_lf_dface:
	lds r24,arcade_game_state+2
	sbrs r24,1
	rjmp .L_lf_ret1
	lds r24,arcade_game_state+6
	subi r24,lo8(-4)
	sts arcade_game_state+6,r24
	rjmp .L_lf_ret1

.L_lf_not_active:
	cpi r25,7                    /* LIFE_FINISHED */
	breq .L_lf_ret1
	cpi r25,6                    /* LIFE_GAME_OVER */
	brne .L_lf_chk2
	ldd r25,Z+1
	tst r25
	breq 5f
	cpi r25,56
	brne 6f
	tst r24
	brne .L_lf_ret1
6:
	dec r25
	std Z+1,r25
	rjmp .L_lf_ret1
5:
	ldi r24,7
	st Z,r24
	rjmp .L_lf_ret1
.L_lf_chk2:
	cpi r25,2                    /* LIFE_RESTAGE */
	brne 19f
	rjmp .L_lf_restage
19:
	cpi r25,3                    /* LIFE_SPAWN */
	brne 20f
	rjmp .L_lf_spawn
20:
	cpi r25,4                    /* LIFE_READY_SETUP */
	brne .L_lf_chk5
	lds r24,arcade_game_state+5
	ori r24,32
	sts arcade_game_state+5,r24
	ldi r24,120
	std Z+1,r24
	ldi r24,5
	st Z,r24
	rjmp .L_lf_ret1
.L_lf_chk5:
	cpi r25,5                    /* LIFE_READY */
	brne .L_lf_post
	lds r24,arcade_intro
	cpi r24,1
	brne 21f
	ret
21:
	ldd r24,Z+1
	tst r24
	breq 7f
	dec r24
	std Z+1,r24
	rjmp .L_lf_ret1
7:
	st Z,r1
	/* Fall through to active dead check (phase is still 5 != 1, so only if G_FLAGS&128). */
	lds r18,arcade_game_state+5
	sbrs r18,7
	rjmp .L_lf_ret0
	lds r24,arcade_game_state+35
	sbrc r24,1
	rjmp .L_lf_ret0
	ldd r24,Z+1
	dec r24
	std Z+1,r24
	rjmp .L_lf_d80
.L_lf_post:
	/* phase == 1 (LIFE_POST) */
	lds r18,arcade_game_state+5
	sbrs r18,7
	rjmp .L_lf_ret0
	lds r24,arcade_game_state+35
	sbrc r24,1
	rjmp .L_lf_ret0
	ldd r24,Z+1
	tst r24
	breq 8f
	dec r24
	std Z+1,r24
	rjmp .L_lf_ret1
8:
	ldd r24,Z+2
	tst r24
	breq 9f
	andi r18,87
	sts arcade_game_state+5,r18
	lds r24,arcade_game_state+23
	andi r24,0xE9
	sts arcade_game_state+23,r24
	sts arcade_game_state+24,r1
	ldi r24,2
	st Z,r24
	rjmp .L_lf_ret1
9:
	ldi r24,6
	st Z,r24
	ldi r24,65
	std Z+1,r24
	ldi r24,3
	call ArcadeLifeSound
	rjmp .L_lf_ret1

.L_lf_spawn:
	lds r24,arcade_game_state+7
	ldi r25,0
	cpi r24,32
	brsh 10f
	ldi r25,1
	cpi r24,20
	brsh 10f
	ldi r25,2
10:
	ldi r30,lo8(arcade_game_state+37)
	ldi r31,hi8(arcade_game_state+37)
	ldi r24,2
	ldi r18,8
11:
	st Z+,r24
	sub r24,r25
	dec r18
	brne 11b
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	std Z+4,r1
	std Z+6,r1
	std Z+25,r1
	std Z+26,r1
	std Z+27,r1
	std Z+35,r1
	sts arcade_life+3,r1
	ldi r24,113
	st Z,r24
	ldi r24,128
	std Z+1,r24
	ldi r24,2
	std Z+2,r24
	std Z+3,r24
	ldi r24,48
	std Z+11,r24
	ldi r24,130
	std Z+12,r24
	ldd r24,Z+5
	andi r24,0x8F
	ori r24,16
	std Z+5,r24
	lds r24,arcade_life+2
	dec r24
	sts arcade_life+2,r24
	rcall ArcadeLifeLivesChanged
	ldi r24,4
	sts arcade_life+0,r24
	rcall ArcadeProgressRespawn
	call CoopInitRound
	rjmp .L_lf_ret1

.L_lf_restage:
	push r14
	push r16
	push r17
	push r28
	push r29
	lds r24,arcade_game_state+53
	andi r24,15
	sts arcade_game_state+53,r24
	andi r24,3
	call ArcadeEnemyDifficulty
	ldi r28,lo8(arcade_enemies)
	ldi r29,hi8(arcade_enemies)
	clr r17
12:
	clr r24
	mov r22,r17
	call ArcadeSpawn
	ldd r25,Y+2
	tst r24
	brne 13f
	ori r25,128
	std Y+2,r25
13:
	clr r18
	clr r19
	tst r24
	breq 14f
	sbrc r25,7
	rjmp 14f
	mov r18,r24
	swap r18
	andi r18,0xF0
	inc r18
	mov r19,r24
	andi r19,0xF0
14:
	std Y+3,r18
	std Y+4,r19
	clr r18
	ldi r19,0x20
	cpi r17,4
	brlo 15f
	inc r18
	ldi r19,0x24
15:
	st Y,r18
	std Y+8,r19
	andi r25,0xF8
	std Y+2,r25
	adiw r28,11
	inc r17
	cpi r17,8
	brne 12b
	/* Restage rocks 1..6 */
	ldi r28,1
16:
	ldi r24,1
	mov r22,r28
	call ArcadeSpawn
	mov r17,r24                  /* raw */
	mov r24,r28
	call ArcadeRockFlags
	mov r29,r24                  /* flags */
	mov r24,r28
	call ArcadeRockTimer
	mov r16,r24                  /* timer (ABI arg to ArcadeRockSet) */
	mov r24,r28
	call ArcadeRockHit
	mov r18,r24                  /* hit */
	ldi r22,96
	ldi r20,255
	sbrc r29,0
	rjmp 17f
	tst r17
	breq 17f
	mov r22,r17
	andi r22,0xF0
	mov r20,r29
17:
	ldi r24,0x1E
	mov r14,r24
	mov r24,r28
	call ArcadeRockSet
	inc r28
	cpi r28,7
	brne 16b
	ldi r24,3
	sts arcade_life+0,r24
	ldi r24,1
	pop r29
	pop r28
	pop r17
	pop r16
	pop r14
	ret
	.size ArcadeLifeFrame,.-ArcadeLifeFrame
