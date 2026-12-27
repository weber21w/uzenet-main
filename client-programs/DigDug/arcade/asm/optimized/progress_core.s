/* Hand-optimized Namco round progression, bonus life, dirt scoring, escape, and loader
 * (replaces all 10 compiler-baseline routines in progress_core.o). */

	.section .text.ArcadeProgressRespawn,"ax",@progbits
	.global ArcadeProgressRespawn
	.type ArcadeProgressRespawn,@function
ArcadeProgressRespawn:
	ldi r30,lo8(arcade_progress)
	ldi r31,hi8(arcade_progress)
	ld r24,Z
	andi r24,0x87                /* P_BONUS_FIRST|P_BONUS_SECOND|P_DIRT_HALF|P_ISOLATED */
	st Z+,r24
	st Z+,r1
	ldi r24,104
	st Z+,r24
	ldi r24,16
	st Z,r24
	sts arcade_game_state+36,r1
	ret
	.size ArcadeProgressRespawn,.-ArcadeProgressRespawn

	.section .text.ArcadeProgressInit,"ax",@progbits
	.global ArcadeProgressInit
	.type ArcadeProgressInit,@function
ArcadeProgressInit:
	sts arcade_progress+0,r1
	rjmp ArcadeProgressRespawn
	.size ArcadeProgressInit,.-ArcadeProgressInit

	.section .text.ArcadeBonusFrame,"ax",@progbits
	.global ArcadeBonusFrame
	.type ArcadeBonusFrame,@function
ArcadeBonusFrame:
	/* 0 pushes! */
	rcall .L_prog_iso
	brcs 3f
	rcall ArcadeScore
	/* if (score >= 90000 = 0x015F90) return */
	cpi r22,0x90
	ldi r18,0x5F
	cpc r23,r18
	ldi r18,0x01
	cpc r24,r18
	cpc r25,r1
	brsh 3f
	lds r20,arcade_progress+0
	ldi r21,1
	ldi r18,lo8(2000)
	ldi r19,hi8(2000)
	sbrs r20,0
	rjmp 1f
	ldi r21,2
	ldi r18,lo8(6000)
	ldi r19,hi8(6000)
1:
	mov r25,r20
	and r25,r21
	brne 3f
	cp r22,r18
	cpc r23,r19
	cpc r24,r1
	brlo 3f
	or r20,r21
	sts arcade_progress+0,r20
	lds r24,arcade_life+2
	inc r24
	sts arcade_life+2,r24
	rcall ArcadeLifeLivesChanged
	ldi r24,7
	jmp ArcadeLifeSound
3:
	ret
	.size ArcadeBonusFrame,.-ArcadeBonusFrame

	.section .text.ArcadeDirtScore,"ax",@progbits
	.global ArcadeDirtScore
	.type ArcadeDirtScore,@function
ArcadeDirtScore:
	/* 0 pushes! */
	lds r25,arcade_game_state+8
	sbrs r25,2
	ret
	lds r24,arcade_progress+0
	sbrc r24,7
	rjmp .L_ds_add1
	lds r18,arcade_life+3
	sbrc r18,7
	rjmp .L_ds_add1
	andi r25,0xFB
	sts arcade_game_state+8,r25
	lds r18,arcade_game_state+1
	cpi r18,24
	brsh 1f
	andi r24,0xFB
	sts arcade_progress+0,r24
	ret
1:
	sbrs r24,2
	rjmp 2f
	andi r24,0xFB
	sts arcade_progress+0,r24
.L_ds_add1:
	ldi r24,1
	clr r25
	rjmp ArcadeAddScore
2:
	ori r24,4
	sts arcade_progress+0,r24
	ret
	.size ArcadeDirtScore,.-ArcadeDirtScore

	.section .text.ArcadeRoundTimers,"ax",@progbits
	.global ArcadeRoundTimers
	.type ArcadeRoundTimers,@function
ArcadeRoundTimers:
	rcall .L_prog_iso
	brcc .+2
	ret
	push r28
	push r29
	lds r28,arcade_progress+2
	lds r29,arcade_progress+3
	cpi r28,lo8(2400)
	ldi r24,hi8(2400)
	cpc r29,r24
	brne 1f
	lds r24,arcade_game_state+36
	ori r24,2
	sts arcade_game_state+36,r24
	rjmp 2f
1:
	sbiw r28,0
	brne 3f
	lds r24,arcade_game_state+24
	ori r24,8
	sts arcade_game_state+24,r24
	rjmp 4f
3:
	cpi r28,150
	cpc r29,r1
	brne 2f
	lds r24,arcade_life+3
	sbrc r24,5
	rjmp 2f
	ori r24,32
	sts arcade_life+3,r24
	lds r24,arcade_game_state+35
	sbrc r24,0
	rjmp 2f
	ldi r24,9
	call ArcadeLifeSound
2:
	sbiw r28,1
4:
	lds r18,arcade_life+3
	sbrc r18,4
	rjmp 7f
	rcall .L_prog_cnt_act
	tst r19
	breq 7f
	lds r25,arcade_game_state+7  /* round */
	cpi r25,24
	brsh 6f
	/* threshold = min(7, (round >> 2) + 2) */
	mov r24,r25
	lsr r24
	lsr r24
	subi r24,lo8(-2)
	cpi r24,7
	brlo 8f
	ldi r24,7
8:
	cp r19,r24
	brsh 7f
6:
	ori r18,16
	sts arcade_life+3,r18
	ldi r28,lo8(260)
	ldi r29,hi8(260)
7:
	sts arcade_progress+2,r28
	sts arcade_progress+3,r29
	pop r29
	pop r28
	ret
	.size ArcadeRoundTimers,.-ArcadeRoundTimers

	.section .text.ArcadeEscapeFrame,"ax",@progbits
	.global ArcadeEscapeFrame
	.type ArcadeEscapeFrame,@function
ArcadeEscapeFrame:
	rcall .L_prog_iso
	brcc .+2
	ret
	sbrc r24,4                   /* P_EXIT_OPEN */
	ret
	sbrs r24,3                   /* P_EXIT_REQUEST */
	rjmp .L_ef_check
	ldi r24,0xA1
	rcall .L_ef_wr
	ldi r24,lo8(0x83A2)
	ldi r25,hi8(0x83A2)
	call ArcadeReadTile
	subi r24,14
	cpi r24,2
	brsh 1f
	ldi r24,0xA2
	rcall .L_ef_wr
1:
	ldi r24,0xC1
	rcall .L_ef_wr
	ldi r24,0xC2
	rcall .L_ef_wr
	ldi r24,0xE1
	rcall .L_ef_wr
	ldi r24,0xE2
	rcall .L_ef_wr
	lds r24,arcade_progress+0
	ori r24,16
	sts arcade_progress+0,r24
	ldi r24,6
	call ArcadeLifeSound
	rjmp .L_ef_timer
.L_ef_check:
	lds r24,arcade_game_state+35
	sbrc r24,0
	rjmp .L_ef_timer_do
	sts arcade_progress+1,r1
	rcall .L_prog_cnt_act
	cpi r19,1                    /* 1 active == 7 inactive */
	brne 3f
	ori r24,1
	sts arcade_game_state+35,r24
3:
	ret
.L_ef_timer:
	lds r24,arcade_game_state+35
	sbrs r24,0
	ret
.L_ef_timer_do:
	lds r24,arcade_progress+1
	cpi r24,30
	brne 4f
	lds r24,arcade_progress+0
	ori r24,8
	sts arcade_progress+0,r24
	ret
4:
	inc r24
	sts arcade_progress+1,r24
	ret
.L_ef_wr:
	ldi r25,0x83
	ldi r22,126
	jmp ArcadeWriteTile
.L_prog_iso:
	lds r24,arcade_progress+0
	sbrc r24,7
	rjmp 1f
	lds r25,arcade_life+3
	sbrs r25,7
	clc
	sbrc r25,7
1:
	sec
	ret
.L_prog_cnt_act:
	ldi r30,lo8(arcade_enemies)
	ldi r31,hi8(arcade_enemies)
	ldi r25,8
	clr r19
2:
	ldd r20,Z+2
	sbrs r20,7
	inc r19
	adiw r30,11
	dec r25
	brne 2b
	ret
	.size ArcadeEscapeFrame,.-ArcadeEscapeFrame

	.section .text.ArcadeRoundClear,"ax",@progbits
	.global ArcadeRoundClear
	.type ArcadeRoundClear,@function
ArcadeRoundClear:
	/* r24=bonus_busy. 0 pushes! */
	tst r24
	breq 4f
	clr r24
	ret
4:
	lds r24,arcade_progress+0
	sbrc r24,7
	rjmp .L_rc_no
	lds r24,arcade_life+3
	sbrc r24,7
	rjmp .L_rc_no
	lds r24,arcade_rock_popup+1
	tst r24
	breq 5f
	rjmp .L_rc_no
5:
	lds r24,arcade_popup+1
	tst r24
	breq 6f
	rjmp .L_rc_no
6:
	lds r24,arcade_game_state+23
	sbrs r24,1
	rjmp 11f
	lds r24,arcade_game_state+5
	sbrc r24,7
	rjmp 11f
	lds r24,arcade_game_state+24
	andi r24,3
	brne .+2
	rjmp .L_rc_no
11:
	lds r24,arcade_coop
	sbrs r24,0
	rjmp 1f
	sbrc r24,2
	rjmp 1f
	lds r24,arcade_p2_state+12
	sbrs r24,1
	rjmp 1f
	lds r24,arcade_p2_state+13
	andi r24,3
	brne .+2
	rjmp .L_rc_no
1:
	ldi r30,lo8(arcade_enemies)
	ldi r31,hi8(arcade_enemies)
	ldi r25,8
2:
	ldd r24,Z+8
	cpi r24,0x82
	brne .+2
	rjmp .L_rc_no
	cpi r24,0x85
	brne .+2
	rjmp .L_rc_no
	adiw r30,11
	dec r25
	brne 2b
	ldi r30,lo8(arcade_enemies)
	ldi r31,hi8(arcade_enemies)
	ldi r25,8
3:
	ldd r24,Z+2
	sbrs r24,7
	rjmp .L_rc_no
	andi r24,0xBF
	std Z+2,r24
	adiw r30,11
	dec r25
	brne 3b
	lds r24,arcade_game_state+24
	sbrc r24,0
	rjmp .L_rc_no
	lds r24,arcade_coop
	sbrs r24,0
	rjmp 31f
	sbrc r24,2
	rjmp 31f
	lds r24,arcade_p2_state+13
	sbrc r24,0
	rjmp .L_rc_no
31:
	call ArcadeHarpoonClearCable
	sts arcade_game_state+24,r1
	lds r24,arcade_game_state+5
	andi r24,0xD7
	sts arcade_game_state+5,r24
	lds r24,arcade_p2_state+13
	andi r24,0xF4
	sts arcade_p2_state+13,r24
	lds r24,arcade_p2_state+5
	andi r24,0xD7
	sts arcade_p2_state+5,r24
	lds r24,arcade_life+2
	inc r24
	sts arcade_life+2,r24
	sts arcade_life+3,r1
	lds r24,arcade_progress+0
	ori r24,32
	sts arcade_progress+0,r24
	ldi r24,8
	call ArcadeLifeSound
	ldi r24,1
	ret
.L_rc_no:
	clr r24
	ret
	.size ArcadeRoundClear,.-ArcadeRoundClear

	.section .text.ArcadeRoundWait,"ax",@progbits
	.global ArcadeRoundWait
	.type ArcadeRoundWait,@function
ArcadeRoundWait:
	/* r24=busy. 0 pushes! */
	lds r25,arcade_progress+0
	sbrc r25,7
	rjmp 1f
	lds r18,arcade_life+3
	sbrc r18,7
	rjmp 1f
	sbrs r25,5                   /* P_ROUND_WAIT */
	rjmp 1f
	tst r24
	brne 2f
	ori r25,64                   /* P_ROUND_LOAD */
	sts arcade_progress+0,r25
2:
	ldi r24,1
	ret
1:
	clr r24
	ret
	.size ArcadeRoundWait,.-ArcadeRoundWait

	.section .text.ArcadeLoadNextRound,"ax",@progbits
	.global ArcadeLoadNextRound
	.type ArcadeLoadNextRound,@function
ArcadeLoadNextRound:
	lds r24,arcade_game_state+7
	inc r24
	brne 1f
	/* Native round-256 wrap -> LIFE_FINISHED. 0 pushes! */
	sts arcade_game_state+7,r1
	lds r24,arcade_game_state+5
	ori r24,128
	sts arcade_game_state+5,r24
	ldi r24,0x32
	sts arcade_game_state+6,r24
	ldi r24,7
	sts arcade_life+0,r24
	lds r24,arcade_progress+0
	andi r24,7
	sts arcade_progress+0,r24
	ret
1:
	push r11
	push r12
	push r13
	push r14
	push r16
	push r17
	push r28
	push r29
	/* Save score (17-bit: G_SCORE_LO, G_SCORE_HI, G_DIFFICULTY&4), reserves, and G_TIME_0..3. */
	lds r12,arcade_game_state+9
	lds r13,arcade_game_state+10
	lds r25,arcade_game_state+53
	andi r25,4
	mov r14,r25
	lds r11,arcade_life+2
	lds r16,arcade_game_state+13
	lds r17,arcade_game_state+14
	lds r28,arcade_game_state+15
	lds r29,arcade_game_state+16
	call ArcadeInitStage
	call ArcadeEnemiesInit
	call ArcadeRocksInit
	call ArcadeCombatInit
	rcall ArcadeFruitInit
	sts arcade_life+1,r1
	sts arcade_life+3,r1
	sts arcade_life+2,r11
	ldi r24,3
	sts arcade_life+0,r24
	sts arcade_game_state+9,r12
	sts arcade_game_state+10,r13
	lds r24,arcade_game_state+53
	andi r24,0xFB
	or r24,r14
	sts arcade_game_state+53,r24
	sts arcade_game_state+13,r16
	sts arcade_game_state+14,r17
	sts arcade_game_state+15,r28
	sts arcade_game_state+16,r29
	rcall ArcadeProgressRespawn
	rcall ArcadeLifeLivesChanged
	pop r29
	pop r28
	pop r17
	pop r16
	pop r14
	pop r13
	pop r12
	pop r11
	rjmp ArcadeLifeScoreChanged
	.size ArcadeLoadNextRound,.-ArcadeLoadNextRound
