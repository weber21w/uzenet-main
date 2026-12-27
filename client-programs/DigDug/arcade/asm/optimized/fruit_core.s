/* Hand-optimized Namco bonus vegetable logic
 * (replaces all 5 compiler-baseline routines in fruit_core.o). */

	.section .text.ArcadeFruitIndex,"ax",@progbits
	.global ArcadeFruitIndex
	.type ArcadeFruitIndex,@function
ArcadeFruitIndex:
	lds r24,arcade_game_state+7
	tst r24
	breq 1f
	cpi r24,19
	brlo 2f
	ldi r24,18
2:
	dec r24
1:
	ret
	.size ArcadeFruitIndex,.-ArcadeFruitIndex

	.section .text.ArcadeFruitValue,"ax",@progbits
	.global ArcadeFruitValue
	.type ArcadeFruitValue,@function
ArcadeFruitValue:
	rcall ArcadeFruitIndex
	lsl r24
	lsl r24
	ldi r30,lo8(arcade_fruit_table+2)
	ldi r31,hi8(arcade_fruit_table+2)
	add r30,r24
	adc r31,r1
	lpm r18,Z
	mov r19,r18
	swap r19
	andi r19,15
	ldi r20,100
	mul r19,r20
	movw r24,r0
	andi r18,15
	ldi r20,10
	mul r18,r20
	add r24,r0
	adc r25,r1
	clr r1
	ret
	.size ArcadeFruitValue,.-ArcadeFruitValue

	.section .text.ArcadeFruitInit,"ax",@progbits
	.global ArcadeFruitInit
	.type ArcadeFruitInit,@function
ArcadeFruitInit:
	ldi r30,lo8(arcade_fruit)
	ldi r31,hi8(arcade_fruit)
	ldi r24,5
1:
	st Z+,r1
	dec r24
	brne 1b
	lds r24,arcade_game_state+35
	andi r24,0x9F
	sts arcade_game_state+35,r24
	ret
	.size ArcadeFruitInit,.-ArcadeFruitInit

	.section .text.ArcadeFruitScore,"ax",@progbits
	.global ArcadeFruitScore
	.type ArcadeFruitScore,@function
ArcadeFruitScore:
	lds r24,arcade_fruit+4
	sbrs r24,1
	ret
	andi r24,0xFD
	sts arcade_fruit+4,r24
	rcall ArcadeFruitValue
	jmp ArcadeAddScore
	.size ArcadeFruitScore,.-ArcadeFruitScore

	.section .text.ArcadeFruitFrame,"ax",@progbits
	.global ArcadeFruitFrame
	.type ArcadeFruitFrame,@function
ArcadeFruitFrame:
	/* Fast 0-push exit when isolated! */
	lds r25,arcade_progress+0
	sbrc r25,7
	ret
	lds r24,arcade_life+3
	sbrc r24,7
	ret
	ldi r30,lo8(arcade_fruit)
	ldi r31,hi8(arcade_fruit)
	ld r18,Z                     /* count */
	ldd r26,Z+1                  /* timer lo */
	ldd r27,Z+2                  /* timer hi */
	ldd r19,Z+4                  /* state */
	sbrs r19,0                   /* F_ROCK */
	rjmp 1f
	andi r19,0xFE
	std Z+4,r19
	inc r18
1:
	lds r20,arcade_game_state+35
	cpi r18,2
	brne 2f
	andi r20,0xBF
	ori r20,32
	sts arcade_game_state+35,r20
	ldi r24,70
	std Z+3,r24
	andi r19,0xBF
	ori r19,128
	std Z+4,r19
	ldi r18,3
	rjmp .L_ff_save
2:
	sbrs r20,5
	rjmp 3f
	adiw r26,1
	cpi r26,lo8(600)
	ldi r24,hi8(600)
	cpc r27,r24
	brne 3f
	andi r19,0x7F
	std Z+4,r19
	andi r20,0xDF
	sts arcade_game_state+35,r20
	rjmp .L_ff_save
3:
	lds r24,arcade_game_state+5
	sbrc r24,7
	ret
	sbrc r25,5                   /* P_ROUND_WAIT */
	ret
	sbrs r19,7                   /* F_VISIBLE */
	rjmp 4f
	lds r25,arcade_coop
	sbrc r25,1
	rjmp .L_ff_p2
	lds r24,arcade_game_state+0
	cpi r24,113
	brne .L_ff_p2
	lds r24,arcade_game_state+1
	cpi r24,128
	breq .L_ff_pick
.L_ff_p2:
	sbrs r25,0
	rjmp 4f
	sbrc r25,2
	rjmp 4f
	lds r24,arcade_p2_state+0
	cpi r24,113
	brne 4f
	lds r24,arcade_p2_state+1
	cpi r24,128
	brne 4f
.L_ff_pick:
	ori r20,64
	sts arcade_game_state+35,r20
4:
	sbrs r20,6
	rjmp .L_ff_save
	ldd r24,Z+3
	tst r24
	breq .L_ff_save
	dec r24
	std Z+3,r24
	cpi r24,68
	brne 5f
	/* Only push when actually calling ArcadeLifeSound(19)! */
	push r18
	push r26
	push r27
	ldi r24,105
	sts arcade_popup+0,r24
	ldi r24,121
	sts arcade_popup+2,r24
	ldi r24,128
	sts arcade_popup+1,r24
	sts arcade_popup+3,r24
	ldi r24,19
	call ArcadeLifeSound
	lds r24,arcade_fruit+4
	andi r24,0x7B
	ori r24,0x42
	sts arcade_fruit+4,r24
	pop r27
	pop r26
	pop r18
	rjmp .L_ff_save_z
5:
	cpi r24,2
	brne 6f
	call ArcadePopupClear
	lds r24,arcade_fruit+4
	andi r24,0xBB
	sts arcade_fruit+4,r24
	rjmp .L_ff_save_z
6:
	cpi r24,1
	brne .L_ff_save
	std Z+3,r1
	andi r20,0xBF
	sts arcade_game_state+35,r20
	rjmp .L_ff_save
.L_ff_save_z:
	ldi r30,lo8(arcade_fruit)
	ldi r31,hi8(arcade_fruit)
.L_ff_save:
	st Z,r18
	std Z+1,r26
	std Z+2,r27
	ret
	.size ArcadeFruitFrame,.-ArcadeFruitFrame
