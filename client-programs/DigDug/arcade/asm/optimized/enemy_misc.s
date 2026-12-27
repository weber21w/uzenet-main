/* Hand-optimized remaining enemy_core.o routines:
 *   ArcadeEnemyNative, Random, ArcadeEnemyDifficulty, ArcadeEnemiesInit,
 *   Open, VerticalPassage, HorizontalPassage, Ghost, Move,
 *   ArcadeEnemyFireTick, GhostPassage.
 * Exact AVR-GCC ABI, zero extra SRAM, preserves arcade_difficulty_dip. */

	.section .text.ArcadeEnemyNative,"ax",@progbits
.global ArcadeEnemyNative
	.type ArcadeEnemyNative,@function
ArcadeEnemyNative:
	movw r30,r24
	cpi r22,2
	brne 1f
	ldd r24,Z+2
	andi r24,0xf8
	ret
1:
	cpi r22,5
	brne 2f
	ldd r24,Z+2
	andi r24,3
	ret
2:
	add r30,r22
	adc r31,r1
	ld r24,Z
	ret
	.size ArcadeEnemyNative,.-ArcadeEnemyNative

	.section .text.Random,"ax",@progbits
	.type Random,@function
Random:
	/* LCG: state = state * 5 + 1 via 2 shifts + add (no mul / no clr r1). */
	ldi r30,lo8(arcade_game_state+25)
	ldi r31,hi8(arcade_game_state+25)
	ld r18,Z
	ldd r19,Z+1
	movw r24,r18
	lsl r24
	rol r25
	lsl r24
	rol r25
	add r24,r18
	adc r25,r19
	adiw r24,1
	st Z,r24
	std Z+1,r25
	ret
	.size Random,.-Random

	.section .text.ArcadeEnemyDifficulty,"ax",@progbits
.global ArcadeEnemyDifficulty
	.type ArcadeEnemyDifficulty,@function
ArcadeEnemyDifficulty:
	lds r20,arcade_game_state+7
	lds r18,arcade_game_state+53
	swap r18
	andi r18,15
	brne 1f
	mov r18,r20
	cpi r20,16
	brlo 1f
	ldi r18,15
1:
	andi r24,3
	mov r25,r24
	swap r25
	add r18,r25
	dec r18
	ldi r30,lo8(arcade_enemy_difficulty)
	ldi r31,hi8(arcade_enemy_difficulty)
	add r30,r18
	adc r31,r1
	lpm r22,Z
	cpi r20,30
	brlo 2f
	subi r20,30
	add r22,r20
	brcc 2f
	ldi r22,255
2:
	sts arcade_game_state+28,r22
	ldi r26,lo8(arcade_game_state+29)
	ldi r27,hi8(arcade_game_state+29)
	ldi r21,6
3:
	subi r30,lo8(-64)
	sbci r31,hi8(-64)
	lpm r22,Z
	st X+,r22
	dec r21
	brne 3b
	lds r25,arcade_game_state+53
	andi r25,0xfc
	or r24,r25
	sts arcade_game_state+53,r24
	ret
	.size ArcadeEnemyDifficulty,.-ArcadeEnemyDifficulty

	.section .text.ArcadeEnemiesInit,"ax",@progbits
.global ArcadeEnemiesInit
	.type ArcadeEnemiesInit,@function
ArcadeEnemiesInit:
	push r15
	push r16
	push r17
	push r28
	push r29
	ldi r26,lo8(arcade_enemies)
	ldi r27,hi8(arcade_enemies)
	ldi r24,88
1:
	st X+,r1
	dec r24
	brne 1b
	lds r24,arcade_game_state+7
	ldi r25,2
	cpi r24,20
	brlo 2f
	dec r25
	cpi r24,32
	brlo 2f
	dec r25
2:
	mov r15,r25
	ldi r28,lo8(arcade_enemies)
	ldi r29,hi8(arcade_enemies)
	ldi r17,0
	ldi r16,2
.L_aei_loop:
	mov r22,r17
	ldi r24,0
	rcall ArcadeSpawn
	ldi r25,0
	ldi r22,32
	cpi r17,4
	brlo 3f
	ldi r25,1
	ldi r22,36
3:
	st Y,r25
	std Y+8,r22
	tst r24
	breq 4f
	mov r25,r24
	swap r25
	andi r25,0xf0
	inc r25
	std Y+3,r25
	andi r24,0xf0
	std Y+4,r24
	rjmp 5f
4:
	ldi r25,0x80
	std Y+2,r25
5:
	ldi r30,lo8(arcade_game_state+37)
	ldi r31,hi8(arcade_game_state+37)
	add r30,r17
	adc r31,r1
	st Z,r16
	std Z+8,r1
	sub r16,r15
	adiw r28,11
	inc r17
	cpi r17,8
	brne .L_aei_loop
	sts arcade_game_state+36,r1
	sts arcade_game_state+35,r1
	sts arcade_game_state+27,r1
	sts arcade_game_state+26,r1
	sts arcade_game_state+25,r1
	lds r24,arcade_difficulty_dip
	andi r24,3
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	rjmp ArcadeEnemyDifficulty
	.size ArcadeEnemiesInit,.-ArcadeEnemiesInit

	.section .text.Open,"ax",@progbits
	.type Open,@function
Open:
	/* Open tiles: {2, 3, 8, 9, 12, 126, 140, 141}. Check tunnel 140/141 first. */
	mov r25,r24
	andi r25,0xfe
	cpi r25,140
	breq 1f
	cpi r25,8
	breq 1f
	cpi r25,2
	breq 1f
	cpi r24,12
	breq 1f
	cpi r24,126
	breq 1f
	clr r24
	ret
1:
	ldi r24,1
	ret
	.size Open,.-Open

	.section .text.VerticalPassage,"ax",@progbits
	.type VerticalPassage,@function
VerticalPassage:
	/* Vertical passage tiles: {2, 3, 12, 126, 140, 142, 143}. */
	rcall Read
	mov r25,r24
	andi r25,0x7f
	cpi r25,12
	breq 1f
	cpi r24,126
	breq 1f
	mov r25,r24
	andi r25,0xfe
	cpi r25,2
	breq 1f
	cpi r25,142
	breq 1f
	clr r24
	ret
1:
	ldi r24,1
	ret
	.size VerticalPassage,.-VerticalPassage

	.section .text.HorizontalPassage,"ax",@progbits
	.type HorizontalPassage,@function
HorizontalPassage:
	/* Horizontal passage tiles: {8, 9, 12, 126, 140, 141}. */
	rcall Read
	mov r25,r24
	andi r25,0xfe
	cpi r25,140
	breq 1f
	cpi r25,8
	breq 1f
	cpi r24,12
	breq 1f
	cpi r24,126
	breq 1f
	clr r24
	ret
1:
	ldi r24,1
	ret
	.size HorizontalPassage,.-HorizontalPassage

	.section .text.Ghost,"ax",@progbits
	.type Ghost,@function
Ghost:
	movw r30,r24
	ld r24,Z
	ori r24,2
	st Z,r24
	ldd r24,Z+1
	ori r24,1
	std Z+1,r24
	ldi r24,40
	std Z+7,r24
	ldd r24,Z+9
	subi r24,lo8(-2)
	std Z+9,r24
	ldi r30,lo8(arcade_game_state+37)
	ldi r31,hi8(arcade_game_state+37)
	add r30,r22
	adc r31,r1
	ldi r24,3
	st Z,r24
	ret
	.size Ghost,.-Ghost

	.section .text.Move,"ax",@progbits
	.type Move,@function
Move:
	movw r30,r24
	ldd r24,Z+4
	cpi r24,8
	brne 1f
	lds r25,arcade_game_state+35
	sbrs r25,0
	rjmp 1f
	ldi r24,6
	std Z+9,r24
	rjmp .L_mv_left
1:
	ldd r25,Z+9
	andi r25,7
	breq .L_mv_up
	cpi r25,2
	breq .L_mv_right
	cpi r25,4
	brne .L_mv_left
	lds r25,arcade_game_state+35
	sbrs r25,0
	rjmp .L_mv_down
	movw r24,r30
	rjmp Ghost
.L_mv_down:
	subi r24,lo8(-2)
	std Z+4,r24
	ret
.L_mv_up:
	subi r24,2
	std Z+4,r24
	ret
.L_mv_right:
	ldd r24,Z+3
	subi r24,lo8(-2)
	std Z+3,r24
	ret
.L_mv_left:
	ldd r24,Z+3
	subi r24,2
	std Z+3,r24
	ret
	.size Move,.-Move

	.section .text.ArcadeEnemyFireTick,"ax",@progbits
.global ArcadeEnemyFireTick
	.type ArcadeEnemyFireTick,@function
ArcadeEnemyFireTick:
	/* Zero pushes: branch on step==1 before tail-calling ArcadePlayerFireHit. */
	movw r30,r24
	ldd r25,Z+7
	dec r25
	std Z+7,r25
	ldd r18,Z+2
	andi r18,3
	mov r19,r18
	cpi r19,2
	brlo 1f
	ldi r19,2
1:
	cp r25,r19
	brne .L_ft_emit
	ldd r19,Z+1
	andi r19,0xbf
	std Z+1,r19
	ldi r24,0
	ldi r22,80
	rjmp ArcadePlayerFireHit
.L_ft_emit:
	cpi r25,4
	breq .L_ft_step1
	cpi r25,3
	brne 2f
	cpi r18,2
	brsh .L_ft_step1
	ldi r20,2
	rjmp .L_ft_hit
2:
	cpi r25,2
	brne 3f
	ldi r20,2
	cpi r18,1
	breq .L_ft_hit
	ldi r20,3
	rjmp .L_ft_hit
3:
	cpi r25,1
	brne .L_ft_ret
	tst r18
	brne .L_ft_ret
	ldi r20,3
	rjmp .L_ft_hit
.L_ft_step1:
	ldi r20,1
.L_ft_hit:
	mov r24,r20
	swap r24
	ldd r25,Z+9
	andi r25,7
	cpi r25,2
	breq 4f
	neg r24
4:
	ldd r18,Z+3
	add r24,r18
	ldd r22,Z+4
	cpi r20,1
	breq 5f
	rjmp ArcadePlayerFireHit
5:
	rcall ArcadePlayerFireHit
	ldi r24,14
	jmp ArcadeLifeSound
.L_ft_ret:
	ret
	.size ArcadeEnemyFireTick,.-ArcadeEnemyFireTick

	.section .text.GhostPassage,"ax",@progbits
	.type GhostPassage,@function
GhostPassage:
	rcall Read
	andi r24,0x7f
	cpi r24,16
	brlo 1f
	cpi r24,126
	breq 1f
	clr r24
	ret
1:
	ldi r24,1
	ret
	.size GhostPassage,.-GhostPassage
