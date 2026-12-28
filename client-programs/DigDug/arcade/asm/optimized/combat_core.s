/* Hand-optimized Namco combat, harpoon, inflation, and scoring engine
 * (replaces all 18 compiler-baseline routines in combat_core.o). */

	.section .text.ArcadeDifficultyStep,"ax",@progbits
	.global ArcadeDifficultyStep
	.type ArcadeDifficultyStep,@function
ArcadeDifficultyStep:
	lds r24,arcade_game_state+53
	swap r24
	andi r24,15
	brne 1f
	lds r24,arcade_game_state+7
	cpi r24,16
	brlo 1f
	ldi r24,15
1:
	ret
	.size ArcadeDifficultyStep,.-ArcadeDifficultyStep

	.section .text.ArcadeScore,"ax",@progbits
	.global ArcadeScore
	.type ArcadeScore,@function
ArcadeScore:
	/* Returns uint32_t in r25:r24:r23:r22. 0 pushes! */
	lds r22,arcade_game_state+9
	lds r23,arcade_game_state+10
	clr r24
	clr r25
	lds r18,arcade_game_state+53
	sbrc r18,2
	inc r24
	ret
	.size ArcadeScore,.-ArcadeScore

	.section .text.ArcadeAddScore,"ax",@progbits
	.global ArcadeAddScore
	.type ArcadeAddScore,@function
ArcadeAddScore:
	/* r25:r24 = units (uint16). 0 pushes! */
	lds r18,arcade_intro
	sbrc r18,6
	ret
	lds r22,arcade_game_state+9
	lds r23,arcade_game_state+10
	clr r20
	lds r18,arcade_game_state+53
	sbrc r18,2
	inc r20
	add r22,r24
	adc r23,r25
	adc r20,r1
	/* Wrap at 100000 (0x0186A0). */
	cpi r22,0xA0
	ldi r19,0x86
	cpc r23,r19
	ldi r19,0x01
	cpc r20,r19
	brlo 1f
	subi r22,0xA0
	sbci r23,0x86
	sbci r20,0x01
1:
	sts arcade_game_state+9,r22
	sts arcade_game_state+10,r23
	andi r18,0xFB
	sbrc r20,0
	ori r18,4
	sts arcade_game_state+53,r18
	rjmp ArcadeLifeScoreChanged
	.size ArcadeAddScore,.-ArcadeAddScore

	.section .text.Award,"ax",@progbits
	.type Award,@function
Award:
	/* r24 = index in arcade_score_table (3 BCD bytes). Returns uint16 r25:r24. */
	ldi r30,lo8(arcade_score_table)
	ldi r31,hi8(arcade_score_table)
	add r30,r24
	adc r31,r1
	lpm r19,Z+                   /* a: high nibble = ones */
	lpm r18,Z+                   /* b: high=hundreds, low=tens */
	lpm r20,Z                    /* c: high=ten-thousands, low=thousands */
	/* Horner accumulate 5 BCD digits: (c>>4)*10 + (c&15) -> 0..99 */
	mov r24,r20
	swap r24
	andi r24,15
	ldi r21,10
	mul r24,r21
	mov r24,r0
	clr r1
	andi r20,15
	add r24,r20
	clr r25
	/* *10 + (b >> 4) */
	mov r20,r18
	swap r20
	andi r20,15
	rcall .L_aw_mul10_add
	/* *10 + (b & 15) */
	mov r20,r18
	andi r20,15
	rcall .L_aw_mul10_add
	/* *10 + (a >> 4) */
	mov r20,r19
	swap r20
	andi r20,15
.L_aw_mul10_add:
	/* r25:r24 = r25:r24 * 10 + r20 */
	movw r26,r24
	lsl r24
	rol r25
	lsl r24
	rol r25
	add r24,r26
	adc r25,r27                  /* *5 */
	lsl r24
	rol r25                      /* *10 */
	add r24,r20
	adc r25,r1
	ret
	.size Award,.-Award

	.section .text.ArcadeRockAward,"ax",@progbits
	.global ArcadeRockAward
	.type ArcadeRockAward,@function
ArcadeRockAward:
	mov r25,r24
	dec r25
	cpi r25,8
	brsh 1f
	mov r25,r24
	lsl r25
	add r24,r25
	subi r24,lo8(-21)
	rcall Award
	rjmp ArcadeAddScore
1:
	ret
	.size ArcadeRockAward,.-ArcadeRockAward

	.section .text.ArcadePopupClear,"ax",@progbits
	.global ArcadePopupClear
	.type ArcadePopupClear,@function
ArcadePopupClear:
	sts arcade_popup+0,r1
	sts arcade_popup+1,r1
	sts arcade_popup+2,r1
	sts arcade_popup+3,r1
	ret
	.size ArcadePopupClear,.-ArcadePopupClear

	.section .text.ArcadeCombatInit,"ax",@progbits
	.global ArcadeCombatInit
	.type ArcadeCombatInit,@function
ArcadeCombatInit:
	rcall ArcadePopupClear
	sts arcade_popup+4,r1
	ldi r30,lo8(arcade_inflate)
	ldi r31,hi8(arcade_inflate)
	ldi r24,8
1:
	st Z+,r1
	dec r24
	brne 1b
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	std Z+20,r1
	std Z+21,r1
	ldd r24,Z+23
	andi r24,1
	std Z+23,r24
	ldd r24,Z+18
	andi r24,15
	std Z+18,r24
	ldd r24,Z+53
	andi r24,3
	std Z+53,r24
	ret
	.size ArcadeCombatInit,.-ArcadeCombatInit

	.section .text.ArcadeHarpoonClearCable,"ax",@progbits
	.global ArcadeHarpoonClearCable
	.type ArcadeHarpoonClearCable,@function
ArcadeHarpoonClearCable:
	lds r24,arcade_game_state+53
	andi r24,0xF7
	sts arcade_game_state+53,r24
	ret
	.size ArcadeHarpoonClearCable,.-ArcadeHarpoonClearCable

	.section .text.ArcadeHarpoonReset,"ax",@progbits
	.global ArcadeHarpoonReset
	.type ArcadeHarpoonReset,@function
ArcadeHarpoonReset:
	lds r24,arcade_game_state+5
	andi r24,0xF7
	sts arcade_game_state+5,r24
	sts arcade_game_state+20,r1
	rjmp ArcadeHarpoonClearCable
	.size ArcadeHarpoonReset,.-ArcadeHarpoonReset

	.section .text.ArcadeHarpoonCoordinate,"ax",@progbits
	.global ArcadeHarpoonCoordinate
	.type ArcadeHarpoonCoordinate,@function
ArcadeHarpoonCoordinate:
	/* r24=segment, r22=vertical. 0 pushes! */
	lds r18,arcade_game_state+53
	sbrs r18,3
	rjmp .L_hc_zero
	lds r19,arcade_game_state+0
	tst r22
	breq 1f
	lds r19,arcade_game_state+1
1:
	cpi r24,3
	brsh .L_hc_val
	lds r20,arcade_game_state+23
	swap r20
	lsr r20
	andi r20,7                   /* direction */
	/* Return value unchanged if ((dir & 2) != 0) == (vertical != 0). */
	tst r22
	breq 2f
	sbrc r20,1
	rjmp .L_hc_val
	rjmp 3f
2:
	sbrs r20,1
	rjmp .L_hc_val
3:
	/* limit = 18 + segment * 16 (0->18, 1->34, 2->50). */
	swap r24
	subi r24,lo8(-18)
	lds r25,arcade_game_state+20
	sub r24,r25                  /* limit - H_TIMER */
	brlo .L_hc_val               /* H_TIMER > limit -> delta = 0 */
	/* Negate delta iff ((dir & 4) != 0) != (vertical != 0). */
	sbrc r20,2
	rjmp 4f
	tst r22
	breq 5f
	neg r24
	rjmp 5f
4:
	tst r22
	brne 5f
	neg r24
5:
	add r24,r19
	ret
.L_hc_val:
	mov r24,r19
	ret
.L_hc_zero:
	clr r24
	ret
.L_hc_tip_y:
	ldi r22,1
	rjmp .L_hc_tip
.L_hc_tip_x:
	clr r22
.L_hc_tip:
	ldi r24,2
	rjmp ArcadeHarpoonCoordinate
	.size ArcadeHarpoonCoordinate,.-ArcadeHarpoonCoordinate

	.section .text.ArcadeHarpoonDirt,"ax",@progbits
	.global ArcadeHarpoonDirt
	.type ArcadeHarpoonDirt,@function
ArcadeHarpoonDirt:
	push r15
	push r16
	push r17
	push r28
	push r29
	lds r15,arcade_game_state+23
	swap r15
	lsr r15
	ldi r24,7
	and r15,r24                  /* direction */
	rcall .L_hc_tip_y
	mov r28,r24                  /* y */
	rcall .L_hc_tip_x            /* x */
	subi r24,17
	lsr r24
	lsr r24
	lsr r24
	lsr r28
	lsr r28
	lsr r28
	clr r29
	ldi r25,32
	mul r24,r25
	sub r28,r0
	sbc r29,r1
	clr r1
	subi r28,lo8(-0x83A0)
	sbci r29,hi8(-0x83A0)        /* a in Y */
	movw r16,r28
	/* Select (a=r17:r16, b=r29:r28) per direction. */
	tst r15
	breq .L_hd_0
	ldi r24,2
	cp r15,r24
	breq .L_hd_2
	ldi r24,4
	cp r15,r24
	breq .L_hd_4
	/* dir==6: b = a + 1 */
	adiw r28,1
	rjmp .L_hd_check
.L_hd_0:
	/* dir==0: b = a - 32 */
	sbiw r28,32
	rjmp .L_hd_check
.L_hd_2:
	/* dir==2: a -= 32; b = a + 1 */
	subi r16,32
	sbci r17,0
	movw r28,r16
	adiw r28,1
	rjmp .L_hd_check
.L_hd_4:
	/* dir==4: a++; b = a - 32 */
	subi r16,lo8(-1)
	sbci r17,hi8(-1)
	movw r28,r16
	sbiw r28,32
.L_hd_check:
	movw r24,r16
	rcall .L_hd_test_one
	breq .L_hd_ret
	movw r24,r28
	rcall .L_hd_test_one
.L_hd_ret:
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	ret

/* Check one address r25:r24; returns r24=1 (Z=0) if passable, r24=0 (Z=1) if blocked. */
.L_hd_test_one:
	movw r26,r24                 /* ArcadeScreenCell preserves X! */
	subi r25,0x80
	cpi r25,4
	brlo 1f
	ldi r24,255
	rjmp 3f
1:
	movw r24,r26
	call ArcadeScreenCell
	adiw r24,1
	brne 2f
	/* ScreenCell == 0xFFFF: 0x83C1 or 0x83E1 -> 127; 0x83C0 -> 0x8E; else 0. */
	ldi r24,127
	cpi r26,0xC1
	ldi r18,0x83
	cpc r27,r18
	breq 3f
	cpi r26,0xE1
	cpc r27,r18
	breq 3f
	ldi r24,0x8E
	cpi r26,0xC0
	cpc r27,r18
	breq 3f
	clr r24
	rjmp 3f
2:
	movw r24,r26
	call ArcadeReadTile
3:
	lds r25,arcade_game_state+20
	cpi r25,44
	brlo 4f
	cpi r24,127
	breq .L_hd_blocked
	ldi r24,1
	tst r24
	ret
4:
	mov r25,r24
	andi r25,127
	cpi r25,12
	breq .L_hd_ok
	cpi r24,126
	breq .L_hd_ok
	cpi r24,141
	breq .L_hd_ok
	ldi r25,2
	sbrc r15,1
	ldi r25,8
	sub r24,r25
	cpi r24,2
	brsh .L_hd_blocked
.L_hd_ok:
	ldi r24,1
	tst r24
	ret
.L_hd_blocked:
	clr r24
	tst r24
	ret
	.size ArcadeHarpoonDirt,.-ArcadeHarpoonDirt

	.section .text.ArcadeHarpoonHit,"ax",@progbits
	.global ArcadeHarpoonHit
	.type ArcadeHarpoonHit,@function
ArcadeHarpoonHit:
	/* r24=x, r22=y, r20=mx, r18=my, r16=dir (preserved), r14=large (preserved). 0 pushes! */
	ldi r21,12                   /* width = large ? 18 : 12 */
	tst r14
	breq 1f
	ldi r21,18
1:
	sbrc r16,1
	rjmp .L_hh_horiz
	/* Vertical shot */
	sub r24,r20
	ldi r25,8
	tst r14
	breq 2f
	ldi r25,3
2:
	add r24,r25
	cp r24,r21
	brsh .L_hh_miss
	sub r22,r18
	sbrs r16,2
	rjmp 4f
	tst r14
	breq 3f
	subi r22,lo8(-16)
	rjmp 4f
3:
	com r22
4:
	ldi r25,2
	tst r14
	breq 5f
	ldi r25,3
5:
	sub r22,r25
	cp r22,r21
	brlo .L_hh_hit
.L_hh_miss:
	clr r24
	ret
.L_hh_horiz:
	sub r22,r18
	ldi r25,8
	tst r14
	breq 6f
	ldi r25,7
6:
	add r22,r25
	cp r22,r21
	brsh .L_hh_miss
	sub r24,r20
	sbrc r16,2
	rjmp 8f
	tst r14
	breq 7f
	subi r24,lo8(-16)
	rjmp 8f
7:
	com r24
8:
	ldi r25,2
	tst r14
	breq 9f
	ldi r25,7
9:
	sub r24,r25
	cp r24,r21
	brsh .L_hh_miss
.L_hh_hit:
	ldi r24,1
	ret
	.size ArcadeHarpoonHit,.-ArcadeHarpoonHit

	.section .text.ArcadePumpAdvance,"ax",@progbits
	.global ArcadePumpAdvance
	.type ArcadePumpAdvance,@function
ArcadePumpAdvance:
	push r16
	push r17
	push r28
	push r29
	lds r16,arcade_game_state+18
	swap r16
	andi r16,15
	dec r16                      /* hook - 1 */
	cpi r16,8
	brlo 1f
	rjmp .L_pa_ret
1:
	mov r24,r16
	rcall .L_cb_enemy_z
	movw r28,r30
	rcall .L_cb_deflate_time
	ldi r26,lo8(arcade_inflate)
	ldi r27,hi8(arcade_inflate)
	add r26,r16
	adc r27,r1
	st X,r24
	ldd r25,Y+5
	sbrc r25,5
	rjmp .L_pa_ret
	lds r18,arcade_game_state+17
	ori r18,16
	sts arcade_game_state+17,r18
	ld r24,Y
	sbrc r24,7
	rjmp .L_pa_ret
	mov r19,r24
	lsl r19
	andi r19,0x38
	brne 2f
	ori r24,4
	st Y,r24
	rjmp .L_pa_ret
2:
	sbrs r24,2
	rjmp 3f
	andi r24,0xFB
	ori r24,8
	rjmp 4f
3:
	sbrs r24,3
	rjmp 5f
	andi r24,0xF7
	ori r24,16
4:
	st Y,r24
	ori r25,16
	std Y+5,r25
	rjmp .L_pa_ret
5:
	sbrs r24,4
	rjmp .L_pa_ret
	/* Pop! */
	mov r25,r24
	andi r25,0xAF
	ori r25,32
	st Y,r25
	ldd r25,Y+2
	ori r25,128
	std Y+2,r25
	ori r18,32                   /* SOUND_PUMP|SOUND_POP */
	sts arcade_game_state+17,r18
	lds r25,arcade_game_state+23
	ori r25,16
	sts arcade_game_state+23,r25
	/* In 2P double-pumping, immediately release teammate's tether if hooked to same slot. */
	lds r25,arcade_coop
	sbrs r25,0
	rjmp 51f
	ldi r30,lo8(arcade_p2_state)
	ldi r31,hi8(arcade_p2_state)
	ldd r25,Z+13
	mov r19,r25
	swap r19
	andi r19,15
	dec r19
	cp r19,r16
	brne 51f
	andi r25,3
	std Z+13,r25
	ldd r25,Z+12
	andi r25,0xFD
	std Z+12,r25
	ldd r25,Z+5
	andi r25,0xF7
	std Z+5,r25
	std Z+9,r1
51:
	ldi r25,22
	st X,r25
	lds r25,arcade_fruit+4
	andi r25,0xBB
	ori r25,4
	sts arcade_fruit+4,r25
	clr r17                      /* horizontal = 0 */
	sbrs r24,0
	rjmp 6f
	lds r17,arcade_game_state+2
	andi r17,2                   /* horizontal = (state & 1) && (G_DIR & 2) */
	rcall ArcadeDifficultyStep
	cpi r24,10
	brsh 6f
	inc r24
	swap r24
	lds r25,arcade_game_state+53
	andi r25,15
	or r24,r25
	sts arcade_game_state+53,r24
	andi r24,3
	call ArcadeEnemyDifficulty
6:
	ldd r24,Y+4
	cpi r24,32
	brlo 7f
	subi r24,8
7:
	swap r24
	lsr r24
	lsr r24
	andi r24,3                   /* depth 0..3 */
	ldi r25,1
	sts arcade_popup+1,r25
	tst r17
	breq 8f
	ldi r25,59
	tst r24
	breq 9f
	ldi r25,60
	add r25,r24
	rjmp 9f
8:
	ldi r25,57
	add r25,r24
9:
	sts arcade_popup+4,r25
	tst r17
	breq 10f
	mov r25,r24
	lsl r25
	add r24,r25
	subi r24,lo8(-15)
	rjmp 11f
10:
	inc r24
	mov r25,r24
	lsl r25
	add r24,r25
11:
	rcall Award
	pop r29
	pop r28
	pop r17
	pop r16
	rjmp ArcadeAddScore
.L_pa_ret:
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size ArcadePumpAdvance,.-ArcadePumpAdvance

	.section .text.ArcadeCombatPlayer,"ax",@progbits
	.global ArcadeCombatPlayer
	.type ArcadeCombatPlayer,@function
ArcadeCombatPlayer:
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ldd r25,Z+5
	sbrc r25,3
	ret
	ldd r25,Z+24
	sbrc r25,0
	ret
	ldd r25,Z+23
	sbrc r25,1
	rjmp 1f
	call ArcadePlayerFrame
	lds r25,arcade_game_state+23
	andi r25,0xF7
	sts arcade_game_state+23,r25
	ret
1:
	cpi r24,8
	breq 2f
	tst r22
	breq 3f
2:
	ldi r25,1
	std Z+21,r25
	ret
3:
	ldd r22,Z+21
	mov r18,r22
	andi r18,15
	breq 4f
	dec r22
	std Z+21,r22
	ret
4:
	andi r25,0xF5
	std Z+23,r25
	std Z+22,r1
	ldd r25,Z+53
	andi r25,0xF7
	std Z+53,r25
	jmp ArcadePlayerFrame
	.size ArcadeCombatPlayer,.-ArcadeCombatPlayer

	.section .text.ArcadeHarpoonFrame,"ax",@progbits
	.global ArcadeHarpoonFrame
	.type ArcadeHarpoonFrame,@function
ArcadeHarpoonFrame:
	/* Fast 0-push early checks for the common idle/tethered/dead states! */
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ldd r18,Z+5
	sbrc r18,7
	rjmp .L_hf_reset
	ldd r25,Z+23
	sbrs r25,1
	rjmp .L_hf_not_tether
	sbrc r25,4
	ret
	sbrc r25,3
	rjmp 2f
	andi r25,0xFB
	sbrs r24,5
	ori r25,8
	std Z+23,r25
	std Z+22,r1
	ret
2:
	ldd r18,Z+22
	inc r18
	std Z+22,r18
	andi r18,31
	cpi r18,9
	brlo 3f
	breq 4f
	cpi r18,18
	breq 3f
	brlo 5f
	cpi r18,31
	brne 6f
	std Z+22,r1
6:
	sbrs r24,5
	ret
	andi r25,0xF7
	std Z+23,r25
5:
	ret
3:
	andi r25,0xFB
	std Z+23,r25
	ret
4:
	ori r25,4
	std Z+23,r25
	rjmp ArcadePumpAdvance
.L_hf_not_tether:
	sbrc r18,3
	rjmp .L_hf_flying
	sbrc r24,4
	ret
	ori r18,8
	std Z+5,r18
	ldi r24,50
	lds r18,arcade_intro
	sbrc r18,6                   /* FRONT_DEMO: CPU0 $0DD6 uses 0x36 (54) harpoon timer */
	ldi r24,54
	std Z+20,r24
	ldd r24,Z+2
	swap r24
	lsl r24
	andi r24,0xE0
	andi r25,31
	or r25,r24
	std Z+23,r25
	ldd r24,Z+53
	ori r24,8
	std Z+53,r24
	ldd r24,Z+18
	andi r24,15
	std Z+18,r24
	ldd r24,Z+17
	ori r24,8
	std Z+17,r24
	ret
.L_hf_flying:
	ldd r24,Z+20
	cpi r24,51
	brlo 7f
	dec r24
	std Z+20,r24
	ret
7:
	cpi r24,6
	brlo .L_hf_reset
	rcall .L_hc_tip_y
	cpi r24,8
	brlo .L_hf_reset
	rcall ArcadeHarpoonDirt
	tst r24
	breq .L_hf_reset
	lds r24,arcade_game_state+23
	andi r24,0xEF
	sts arcade_game_state+23,r24
	rcall .L_hf_cable_step
	rcall .L_hc_tip_y
	cpi r24,242
	brlo 11f
.L_hf_reset:
	rjmp ArcadeHarpoonReset
11:
	/* Only push registers when actually scanning enemies for a flying harpoon! */
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	mov r15,r24                  /* tip y */
	rcall .L_hc_tip_x
	mov r17,r24                  /* tip x (constant across enemy scan!) */
	lds r16,arcade_game_state+23
	swap r16
	lsr r16
	andi r16,7                   /* dir (preserved by ArcadeHarpoonHit) */
	ldi r28,lo8(arcade_enemies)
	ldi r29,hi8(arcade_enemies)
	ldi r26,1                    /* n + 1 (1..8) */
.L_hf_scan:
	ld r24,Y
	sbrc r24,7
	rjmp .L_hf_next
	ldd r25,Y+2
	sbrc r25,7
	rjmp .L_hf_next
	clr r14
	ldd r25,Y+8
	cpi r25,64
	brlo 12f
	inc r14
12:
	mov r24,r17                  /* x */
	mov r22,r15                  /* y */
	ldd r20,Y+3                  /* mx */
	ldd r18,Y+4                  /* my */
	push r26
	rcall ArcadeHarpoonHit
	pop r26
	tst r24
	breq .L_hf_next
	/* Hook enemy (r26 = n + 1)! */
	lds r24,arcade_game_state+18
	andi r24,15
	swap r26
	or r24,r26
	sts arcade_game_state+18,r24
	lds r24,arcade_game_state+5
	andi r24,0xF7
	sts arcade_game_state+5,r24
	ld r24,Y
	andi r24,0xBF
	st Y,r24
	lds r24,arcade_game_state+23
	andi r24,0xFB
	ori r24,2
	sts arcade_game_state+23,r24
	rcall ArcadePumpAdvance
	lds r24,arcade_game_state+23
	sbrs r24,1
	rjmp .L_hf_pop
	rcall .L_hf_cable_step
	rcall .L_hf_cable_step
	rjmp .L_hf_pop
.L_hf_next:
	adiw r28,11
	inc r26
	cpi r26,9
	brne .L_hf_scan
.L_hf_pop:
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	ret
.L_hf_cable_step:
	lds r24,arcade_game_state+20
	tst r24
	breq 13f
	subi r24,2
	sts arcade_game_state+20,r24
13:
	ret
	.size ArcadeHarpoonFrame,.-ArcadeHarpoonFrame

	.section .text.ArcadeEnemyInflationSprite,"ax",@progbits
	.global ArcadeEnemyInflationSprite
	.type ArcadeEnemyInflationSprite,@function
ArcadeEnemyInflationSprite:
	mov r22,r24
	inc r22                      /* slot_1based for CoopUntetherSlot cable clear */
	rcall .L_cb_enemy_z
	ldd r24,Z+5
	sbrc r24,0
	ret
	ld r25,Z
	sbrs r25,2
	rjmp 1f
	ldi r18,0x23
	sbrc r25,0
	ldi r18,0x27
	std Z+8,r18
	sbrs r24,5
	ret
	andi r24,0xDF
	std Z+5,r24
	ldd r18,Z+3
	subi r18,lo8(-8)
	std Z+3,r18
	rjmp .L_eis_addy4
1:
	sbrs r25,3
	rjmp 2f
	ldi r18,0x80
	sbrc r25,0
	ldi r18,0x83
	std Z+8,r18
	sbrs r24,5
	rjmp 3f
	andi r24,0xDF
	std Z+5,r24
.L_eis_addy4:
	ldd r18,Z+4
	subi r18,lo8(-4)
	std Z+4,r18
	ret
3:
	sbrs r24,4
	ret
	andi r24,0xEF
	std Z+5,r24
	ldd r18,Z+3
	subi r18,8
	std Z+3,r18
	rjmp .L_eis_suby4
2:
	sbrs r25,4
	rjmp 4f
	ldi r18,0x81
	sbrc r25,0
	ldi r18,0x84
	std Z+8,r18
	sbrs r24,4
	ret
	andi r24,0xEF
	std Z+5,r24
.L_eis_suby4:
	ldd r18,Z+4
	subi r18,4
	std Z+4,r18
	ret
4:
	sbrs r25,5
	ret
	ldi r18,0x82
	sbrc r25,0
	ldi r18,0x85
	std Z+8,r18
	ori r22,0x80
	mov r24,r22
	jmp CoopUntetherSlot
	.size ArcadeEnemyInflationSprite,.-ArcadeEnemyInflationSprite

	.section .text.ArcadeEnemyDeflate,"ax",@progbits
	.global ArcadeEnemyDeflate
	.type ArcadeEnemyDeflate,@function
ArcadeEnemyDeflate:
	/* Zero pushes! Fast exit when enemy is not inflated. */
	rcall .L_cb_enemy_z
	ldd r19,Z+5
	sbrc r19,4
	ret
	ld r20,Z
	mov r18,r20
	andi r18,60
	brne 6f
	ret
6:
	ldi r26,lo8(arcade_inflate)
	ldi r27,hi8(arcade_inflate)
	add r26,r24
	adc r27,r1
	ld r21,X
	dec r21
	st X,r21
	cpi r21,13
	brne 1f
	sbrs r20,5
	ret
	ldd r18,Z+3
	sts arcade_popup+0,r18
	subi r18,lo8(-16)
	sts arcade_popup+2,r18
	ldd r18,Z+4
	subi r18,lo8(-7)
	sts arcade_popup+1,r18
	sts arcade_popup+3,r18
	ori r19,1
	std Z+5,r19
	ldd r18,Z+2
	ori r18,128
	std Z+2,r18
	ldi r18,241
	std Z+3,r18
	std Z+4,r1
	ldi r18,0x32
	std Z+8,r18
	lds r18,arcade_fruit+4
	andi r18,0xBB
	ori r18,4
	sts arcade_fruit+4,r18
	subi r24,lo8(-33)            /* (slot + 1) | 0x20: timer==13 tether-only clear */
	jmp CoopUntetherSlot
1:
	tst r21
	brne .L_ed_ret
	/* timer == 0: reload deflate time (ArcadeDifficultyStep touches only r24!). */
	mov r22,r24                  /* save slot */
	push r30
	push r31
	rcall .L_cb_deflate_time
	pop r31
	pop r30
	st X,r24
	sbrs r20,2
	rjmp 2f
	andi r20,0xBB
	st Z,r20
	inc r22
	mov r24,r22
	jmp CoopUntetherSlot
2:
	sbrs r20,3
	rjmp 3f
	andi r20,0xF7
	ori r20,4
	rjmp 4f
3:
	sbrs r20,4
	rjmp 5f
	andi r20,0xEF
	ori r20,8
4:
	st Z,r20
	ori r19,32
	std Z+5,r19
	ret
5:
	sbrs r20,5
	ret
	rcall ArcadePopupClear
	andi r20,0xDF
	st Z,r20
	clr r24
	call CoopUntetherSlot
	lds r24,arcade_fruit+4
	andi r24,0xBB
	sts arcade_fruit+4,r24
.L_ed_ret:
	ret
.L_cb_enemy_z:
	ldi r18,11
	mul r24,r18
	movw r30,r0
	clr r1
	subi r30,lo8(-(arcade_enemies))
	sbci r31,hi8(-(arcade_enemies))
	ret
.L_cb_deflate_time:
	rcall ArcadeDifficultyStep
	ldi r30,lo8(arcade_deflate_times-1)
	ldi r31,hi8(arcade_deflate_times-1)
	add r30,r24
	adc r31,r1
	lpm r24,Z
	ret
	.size ArcadeEnemyDeflate,.-ArcadeEnemyDeflate
