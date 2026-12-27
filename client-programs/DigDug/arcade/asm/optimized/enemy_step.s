/* Compiler-derived movement body with manual entry/register optimization.
 * Deflation precedes the saved frame. Active movement saves ten registers;
 * the fire address reuses r16:r17, while r13 remains the byte slot in Walk. */
	.section .text.ArcadeEnemyStep,"ax",@progbits
.global ArcadeEnemyStep
.type ArcadeEnemyStep,@function
ArcadeEnemyStep:
    ldi r18,11
    mul r24,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(arcade_enemies))
    sbci r31,hi8(-(arcade_enemies))
    ld r25,Z
    mov r18,r25
    andi r18,188
    breq .L_step_active_frame
    jmp ArcadeEnemyDeflate
.L_step_active_frame:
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
    movw r28,r30
.L207:
	mov r13,r24
	ldd r24,Y+2
	sbrs r25,1
	rjmp .L208
.LBB68:
.LBB69:
	ldd r25,Y+7
	tst r25
	breq .L209
	cpi r25,lo8(1)
	brne .L210
	ldd r18,Y+1
	andi r18,lo8(-2)
	std Y+1,r18
.L210:
	subi r25,lo8(-(-1))
	std Y+7,r25
.L209:
	sbrc r24,7
	rjmp .L206
	lds r18,arcade_game_state+28
	ldd r25,Y+6
	mov r19,r25
	sub r19,r18
	std Y+6,r19
	cp r25,r18
	brlo .+2
	rjmp .L206
	ldd r17,Y+3
	cpi r17,lo8(1)
	brne .+2
	rjmp .L355
	ldd r16,Y+4
	rcall Random
	ldd r25,Y+1
	andi r25,lo8(-3)
	std Y+1,r25
	ldd r18,Y+2
	lds r21,arcade_game_state+35
	sbrc r18,6
	rjmp .L215
	sbrc r21,0
	rjmp .L215
.LBB70:
	lds r20,arcade_game_state
	sub r17,r20
	brcc 1f
	neg r17
1:
	lds r19,arcade_game_state+1
	sub r16,r19
	brcc 2f
	neg r16
2:
	cpi r17,32
	brsh .L215
	cpi r16,32
	brsh .L215
	std Y+9,r20
	std Y+10,r19
	ori r18,64
	std Y+2,r18
.L215:
.LBE70:
	andi r24,2
	sbrs r21,0
	rjmp .L220
	ldi r18,33
	tst r24
	breq .L283
	ldi r18,8
	rjmp .L221
.L220:
	ldd r18,Y+2
	sbrs r18,6
	rjmp .L223
	ldd r18,Y+9
	tst r24
	breq .L283
	ldd r18,Y+10
	rjmp .L221
.L223:
	lds r18,arcade_game_state
	tst r24
	breq .L283
	lds r18,arcade_game_state+1
.L221:
	ldi r30,4
	rjmp .L222
.L283:
	ldi r30,3
.L222:
	clr r31
	add r30,r28
	adc r31,r29
	ld r19,Z
	cp r19,r18
	breq .L227
	tst r24
	breq .L228
	ori r25,2
	std Y+1,r25
.L228:
	ldi r24,-2
	cp r19,r18
	brsh .L229
	ldi r24,2
.L229:
	add r24,r19
	st Z,r24
.L227:
	mov r14,__zero_reg__
.LBB71:
.LBB72:
.LBB73:
.LBB74:
.LBB75:
	ldi r20,lo8(-32)
	mov r13,r20
.LBE75:
.LBE74:
.LBE73:
	ldi r21,lo8(2)
	mov r12,r21
.L244:
	ldd r15,Y+1
	mov r24,r15
	andi r24,lo8(2)
	mov r10,r24
	sbrs r15,1
	rjmp .L230
	ldd r25,Y+4
	cpi r25,lo8(32)
	brlo .L231
	andi r25,lo8(15)
	ldi r24,lo8(1)
	breq .L233
	rjmp .L352
.L231:
	ldi r24,lo8(1)
	cpi r25,lo8(8)
	brne .L352
	rjmp .L233
.L230:
	ldd r25,Y+3
	andi r25,lo8(15)
	ldi r24,lo8(1)
	cpi r25,lo8(1)
	breq .L233
.L352:
	ldi r24,0
.L233:
	mov r25,r15
	andi r25,lo8(1)
	mov r11,r25
	sbrs r15,0
	rjmp .L236
.L239:
	cpse r14,__zero_reg__
	rjmp .L238
	mov r24,r15
	eor r24,r12
	std Y+1,r24
	rjmp .L238
.L236:
	tst r24
	breq .L239
.LBB78:
.LBB77:
.LBB76:
	ldd r16,Y+3
	subi r16,lo8(-(-17))
	lsr r16
	lsr r16
	lsr r16
	mov r18,r13
	mulsu r18,r16
	movw r16,r0
	clr __zero_reg__
	ldd r24,Y+4
	lsr r24
	lsr r24
	lsr r24
	add r16,r24
	adc r17,__zero_reg__
.LBE76:
.LBE77:
	ldi r24,96
	rcall .L_es_gp
	breq .L239
	ldi r24,-128
	rcall .L_es_gp
	breq .L239
	ldi r24,95
	rcall .L_es_gp
	breq .L239
	ldi r24,127
	rcall .L_es_gp
	breq .L239
	ld r24,Y
	andi r24,lo8(-3)
	st Y,r24
	cpse r10,__zero_reg__
	rjmp .L240
	ldd r25,Y+4
	cpi r25,lo8(22)
	brlo .L285
	mov r24,r25
	andi r24,lo8(-16)
	cpi r25,lo8(32)
	brlo .L287
	andi r25,lo8(15)
	cpi r25,lo8(8)
	brlo .L242
.L287:
	ldi r19,lo8(16)
	mov r11,r19
.L242:
	add r24,r11
	rjmp .L241
.L285:
	ldi r24,lo8(8)
.L241:
	std Y+4,r24
	rjmp .L206
.L240:
	ldd r24,Y+3
	mov r18,r24
	andi r18,lo8(-16)
	andi r24,lo8(15)
	cpi r24,lo8(8)
	brsh .L288
	ldi r25,lo8(1)
	rjmp .L243
.L288:
	ldi r25,lo8(17)
.L243:
	add r25,r18
	std Y+3,r25
	cpi r24,lo8(8)
	brsh .+2
	rjmp .L239
	rjmp .L206
.L238:
.LBE78:
.LBE72:
	inc r14
	ldi r19,lo8(2)
	cpse r14,r19
	rjmp .L244
	rjmp .L206
.L208:
.LBE71:
.LBE69:
.LBE68:
.LBB79:
.LBB80:
	ldd r14,Y+3
	ldi r20,lo8(1)
	cpse r14,r20
	rjmp .L245
.L355:
	ori r24,lo8(-128)
	std Y+2,r24
	rjmp .L206
.L245:
	ldd r15,Y+4
	ldd r18,Y+5
	andi r18,lo8(-49)
	std Y+5,r18
	andi r24,lo8(-65)
	std Y+2,r24
	sbrc r24,7
	rjmp .L206
	mov r24,r25
	andi r24,lo8(1)
	ldi r22,lo8(8)
	cpse r15,r22
	rjmp .L246
.LBB81:
	lds r18,arcade_game_state+28
	sbrs r24,0
	rjmp .L249
	ldi r19,10
	add r18,r19
	brcc .L249
	ldi r18,255
	rjmp .L249
.L246:
.LBE81:
.LBB82:
	ldi r30,0
	sbrc r24,0
	ldi r30,3
	lds r25,arcade_game_state+24
	sbrs r25,3
	rjmp .L251
	subi r30,lo8(-2)
	rjmp .L252
.L251:
	lds r25,arcade_game_state+36
	sbrc r25,1
	inc r30
.L252:
	clr r31
	subi r30,lo8(-(arcade_game_state+29))
	sbci r31,hi8(-(arcade_game_state+29))
	ld r18,Z
.L249:
.LBE82:
	ldd r25,Y+9
	mov r19,r25
	andi r19,lo8(7)
	cpi r19,lo8(4)
	brne .L253
	lds r20,arcade_intro
	sbrc r20,6                   /* FRONT_DEMO: CPU0 $2880 applies down-bonus in attract mode */
	rjmp .L253_down
	lds r20,arcade_game_state+7
	cpi r20,lo8(4)
	brlo .L253
.L253_down:
	subi r18,lo8(-(30))
	cpi r18,lo8(40)
	brsh .L253
	ldi r18,lo8(-1)
.L253:
	ldd r20,Y+6
	mov r21,r20
	sub r21,r18
	std Y+6,r21
	cp r20,r18
	brlo .+2
	rjmp .L206
	mov r21,r14
	andi r21,lo8(15)
	ldi r18,lo8(31)
	cp r18,r15
	brsh .L254
	ldi r18,lo8(1)
	mov r20,r15
	andi r20,lo8(15)
	breq .L256
	rjmp .L353
.L254:
	ldi r18,lo8(1)
	ldi r20,lo8(8)
	cpse r15,r20
.L353:
	ldi r18,0
.L256:
	cpi r21,lo8(1)
	breq .L258
	cpse r18,__zero_reg__
	rjmp .L356
	rjmp .L278
.L258:
	tst r18
	brne .+2
	rjmp .L356
	tst r24
	brne .+2
	rjmp .L261
	ldd r24,Y+8
	subi r24,lo8(-(-42))
	cpi r24,lo8(2)
	brsh .+2
	rjmp .L261
	sbrs r25,1
	rjmp .L261
	ldi r24,lo8(-34)
	add r24,r14
	cpi r24,lo8(-81)
	brlo .+2
	rjmp .L261
.LBB83:
.LBB84:
	andi r25,lo8(3)
	cpi r25,lo8(2)
	breq .+2
	rjmp .L261
.LBB85:
.LBB86:
	ldi r18,lo8(-17)
	add r18,r14
	lsr r18
	lsr r18
	lsr r18
	mov r24,r15
	lsr r24
	lsr r24
	lsr r24
	ldi r25,0
	ldi r22,lo8(32)
	mul r18,r22
	sub r24,r0
	sbc r25,r1
	clr __zero_reg__
	movw r16,r24
	subi r16,96
	sbci r17,124
.LBE86:
.LBE85:
	cpi r19,lo8(6)
	brne .L262
	movw r16,r24
	subi r16,-128
	sbci r17,124
	rjmp .L354
.L262:
	cpi r19,lo8(2)
	breq .L291
.L354:
	ldi r18,lo8(64)
	mov r10,r18
	mov r11,__zero_reg__
	rjmp .L263
.L291:
	ldi r25,lo8(-64)
	mov r10,r25
	clr r11
	dec r11
.L263:
	ldi r24,lo8(3)
	mov r12,r24
.L265:
	add r16,r10
	adc r17,r11
	movw r24,r16
	rcall .L_es_open
	breq .L264
	movw r24,r16
	adiw r24,1
	rcall .L_es_open
	breq .L264
	dec r12
	cpse r12,__zero_reg__
	rjmp .L265
.L264:
.LBB87:
.LBB88:
	ldd r24,Y+2
	andi r24,lo8(-4)
	or r24,r12
	std Y+2,r24
.LBE88:
.LBE87:
.LBE84:
.LBE83:
	ldi r20,lo8(3)
	cp r12,r20
	brne .+2
	rjmp .L261
.LBB89:
	ldd r24,Y+1
	sbrs r24,6
	rjmp .L266
	movw r24,r28
/* epilogue start */
.LBE89:
.LBE80:
.LBE79:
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
.LBB95:
.LBB92:
.LBB91:
	rjmp ArcadeEnemyFireTick
.L266:
.LBB90:
	lds r30,arcade_game_state+7
	cpi r30,lo8(16)
	brlo .L267
	ldi r30,lo8(15)
.L267:
	ldi r31,0
	subi r30,lo8(-(arcade_fire_probability-1))
	sbci r31,hi8(-(arcade_fire_probability-1))
/* #APP */
 ;  169 "../enemy_core.c" 1
	lpm r12, Z
	
 ;  0 "" 2
/* #NOAPP */
.LBE90:
	lds r25,arcade_game_state
	sub r25,r14
	brcc 3f
	neg r25
3:
	lds r24,arcade_game_state+1
	sub r24,r15
	brcc 4f
	neg r24
4:
	cpi r25,60
	brsh .L272
	cpi r24,60
	brsh .L272
	lsl r12
	lsl r12
.L272:
	rcall Random
	cp r24,r12
	brsh .L261
	ldd r24,Y+1
	ori r24,64
	std Y+1,r24
	ldi r24,14
	std Y+7,r24
	rjmp .L206
.L261:
.LBE91:
	rcall Random
	andi r24,lo8(1)
	mov r12,r24
	mov r22,r24
	movw r24,r28
	rcall Pursue
	cpse r24,__zero_reg__
	rjmp .L274
	ldi r22,lo8(1)
	eor r22,r12
	movw r24,r28
	rcall Pursue
	cpse r24,__zero_reg__
	rjmp .L274
	ldi r20,0
	rcall .L_es_try
	brne .L274
	rcall Random
	andi r24,15
	cpi r24,10
	brsh .L275
	ldi r20,-2
	rcall .L_es_try
	breq .L276
	rcall .L_es_z37
	ldi r24,3
	st Z,r24
	rjmp .L274
.L276:
	ldi r20,2
	rcall .L_es_try
	breq .L275
.L279:
	rcall .L_es_z37
	ld r24,Z
	inc r24
	st Z,r24
	rjmp .L274
.L275:
	ldi r20,4
	rcall .L_es_try
	brne .L279
.L278:
	mov r22,r13
	movw r24,r28
	rcall Ghost
	rjmp .L206
.L274:
	rcall .L_es_z37
	ld r24,Z
	subi r24,6
	cpi r24,lo8(-70)
	brlo .L278
	ldd r24,Y+10
	andi r24,7
	std Y+9,r24
.L356:
	mov r22,r13
	movw r24,r28
	rcall Move
.L206:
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
	ret
.L_es_gp:
	mov r25,r16
	sub r25,r24
	mov r24,r25
	mov r25,r17
	sbci r25,124
	rcall GhostPassage
	tst r24
	ret
.L_es_try:
	ldd r18,Y+9
	add r20,r18
	std Y+10,r20
	mov r22,r15
	mov r24,r14
	rcall ArcadeEnemyWalkable
	tst r24
	ret
.L_es_z37:
	ldi r30,lo8(arcade_game_state+37)
	ldi r31,hi8(arcade_game_state+37)
	add r30,r13
	adc r31,r1
	ret
.L_es_open:
	rcall Read
	rcall Open
	tst r24
	ret
	.size	ArcadeEnemyStep, .-ArcadeEnemyStep
