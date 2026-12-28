/* Hand-optimized frontend_core.o routines:
 *   ArcadeTitleInit, ArcadeTitleTick, ContinueText, ContinueClock,
 *   ArcadeContinueInit, ArcadeContinueTick, ArcadeDemoInit, ArcadeDemoStep,
 *   ArcadeDemoCommand, ArcadeDemoFinished.
 * Eliminates __udivmodsi4 via inline 32-bit restoring div-by-10 (0 pushes!). */

	.section .text.ArcadeTitleInit,"ax",@progbits
.global ArcadeTitleInit
	.type ArcadeTitleInit,@function
ArcadeTitleInit:
	lds r24,arcade_intro
	sbrs r24,6
	rjmp 1f
	com r24
	andi r24,2
	rjmp 2f
1:
	ldi r24,2
2:
	ori r24,0x80
	sts arcade_intro,r24
	sts arcade_demo,r1
	ldi r24,255
	sts arcade_demo+1,r24
	sts arcade_demo+2,r1
	sts arcade_progress,r1
	/* RLE decode title tilemap into vram[0..1007]. */
	ldi r30,lo8(arcade_title_runs)
	ldi r31,hi8(arcade_title_runs)
	ldi r26,lo8(vram)
	ldi r27,hi8(vram)
	ldi r24,lo8(vram+1008)
	ldi r25,hi8(vram+1008)
3:
	lpm r20,Z+
	lpm r21,Z+
	subi r21,128
	tst r20
	breq 5f
4:
	st X+,r21
	dec r20
	brne 4b
5:
	cp r26,r24
	cpc r27,r25
	brlo 3b
	/* Stamp DIG DUG logo (rows 6..11, cols 4..23) from arcade_entrance_logo. */
	ldi r26,lo8(vram+172)
	ldi r27,hi8(vram+172)
	ldi r30,lo8(arcade_logo_tiles)
	ldi r31,hi8(arcade_logo_tiles)
	ldi r19,6
51:
	ldi r20,20
52:
	lpm r21,Z+
	ori r21,128
	st X+,r21
	dec r20
	brne 52b
	adiw r26,8
	dec r19
	brne 51b
	/* Format 5-digit high score + trailing '0' at vram[45..50], 0 pushes, no libgcc div. */
	rcall ArcadeHighScore
	ldi r30,lo8(arcade_title_digits)
	ldi r31,hi8(arcade_title_digits)
	lpm r20,Z
	subi r20,128
	ldi r26,lo8(vram+50)
	ldi r27,hi8(vram+50)
	st X,r20
	ldi r19,0
.L_ati_digit:
	mov r20,r22
	or r20,r23
	or r20,r24
	or r20,r25
	brne .L_ati_div
	tst r19
	breq .L_ati_div
	ldi r20,0x80
	rjmp .L_ati_store
.L_ati_div:
	/* 32-bit unsigned divide by 10: r25:r24:r23:r22 -> quotient, r20 -> remainder 0..9. */
	clr r20
	ldi r21,32
6:
	lsl r22
	rol r23
	rol r24
	rol r25
	rol r20
	cpi r20,10
	brlo 7f
	subi r20,10
	inc r22
7:
	dec r21
	brne 6b
	ldi r30,lo8(arcade_title_digits)
	ldi r31,hi8(arcade_title_digits)
	add r30,r20
	adc r31,r1
	lpm r20,Z
	subi r20,128
.L_ati_store:
	st -X,r20
	inc r19
	cpi r19,5
	brne .L_ati_digit
	ret
	.size ArcadeTitleInit,.-ArcadeTitleInit

	.section .text.ArcadeTitleTick,"ax",@progbits
.global ArcadeTitleTick
	.type ArcadeTitleTick,@function
ArcadeTitleTick:
	lds r24,arcade_demo+1
	tst r24
	breq 1f
	dec r24
	sts arcade_demo+1,r24
	breq 1f
	ldi r24,1
1:
	ret
	.size ArcadeTitleTick,.-ArcadeTitleTick

	.section .text.ContinueText,"ax",@progbits
	.type ContinueText,@function
ContinueText:
	movw r26,r24
	subi r26,lo8(-(vram))
	sbci r27,hi8(-(vram))
	movw r30,r22
1:
	lpm r25,Z+
	tst r25
	breq 3f
	cpi r25,32
	breq 2f
	subi r25,97
	st X+,r25
	rjmp 1b
2:
	ldi r25,0xff
	st X+,r25
	rjmp 1b
3:
	ret
	.size ContinueText,.-ContinueText

	.section .text.ContinueClock,"ax",@progbits
	.type ContinueClock,@function
ContinueClock:
	lds r24,arcade_demo
	mov r25,r24
	swap r25
	andi r25,15
	subi r25,48
	sts vram+685,r25
	andi r24,15
	subi r24,48
	sts vram+686,r24
	ret
	.size ContinueClock,.-ContinueClock

	.section .text.ArcadeContinueInit,"ax",@progbits
.global ArcadeContinueInit
	.type ArcadeContinueInit,@function
ArcadeContinueInit:
	ldi r24,4
	sts arcade_intro,r24
	ldi r24,23
	sts arcade_demo,r24
	ldi r24,58
	sts arcade_demo+1,r24
	ldi r30,lo8(vram+56)
	ldi r31,hi8(vram+56)
	ldi r24,0xff
	ldi r25,hi8(vram+1008)
1:
	st Z+,r24
	cpi r30,lo8(vram+1008)
	cpc r31,r25
	brne 1b
	ldi r26,lo8(.L_ci_tbl)
	ldi r27,hi8(.L_ci_tbl)
	ldi r20,4
2:
	movw r30,r26
	lpm r24,Z+
	lpm r25,Z+
	lpm r22,Z+
	lpm r23,Z+
	movw r26,r30
	push r20
	push r26
	push r27
	rcall ContinueText
	pop r27
	pop r26
	pop r20
	dec r20
	brne 2b
	rjmp ContinueClock
.L_ci_tbl:
	.word 230,heading.2192,345,pump.2193,398,start.2194,537,before.2195
	.size ArcadeContinueInit,.-ArcadeContinueInit

	.section .text.ArcadeContinueTick,"ax",@progbits
.global ArcadeContinueTick
	.type ArcadeContinueTick,@function
ArcadeContinueTick:
	lds r24,arcade_demo+1
	cpi r24,59
	brne 1f
	lds r24,arcade_demo
	tst r24
	breq 3f
	sts arcade_demo+1,r1
	dec r24
	cpi r24,15
	brne 2f
	ldi r24,9
2:
	sts arcade_demo,r24
	rcall ContinueClock
	ldi r24,1
3:
	ret
1:
	inc r24
	sts arcade_demo+1,r24
	ldi r24,1
	ret
	.size ArcadeContinueTick,.-ArcadeContinueTick

	.section .text.ArcadeDemoInit,"ax",@progbits
.global ArcadeDemoInit
	.type ArcadeDemoInit,@function
ArcadeDemoInit:
	andi r24,2
	ori r24,64
	sts arcade_intro,r24
	sts arcade_demo,r1
	sts arcade_demo+1,r1
	sts arcade_demo+2,r1
	ret
	.size ArcadeDemoInit,.-ArcadeDemoInit

	.section .text.ArcadeDemoStep,"ax",@progbits
.global ArcadeDemoStep
	.type ArcadeDemoStep,@function
ArcadeDemoStep:
	lds r20,arcade_demo
	cpi r20,126
	brsh .L_ads_ret0
	lds r24,arcade_demo+1
	lds r25,arcade_demo+2
	sbiw r24,0
	brne .L_ads_dec
	rcall .L_ad_ptr
	adiw r30,1
	/* Duration is stored big-endian at bytes +1 (hi), +2 (lo). */
	lpm r25,Z+
	lpm r24,Z
	sbiw r24,0
	brne 2f
	ldi r24,126
	sts arcade_demo,r24
.L_ads_ret0:
	ldi r24,0
	ret
2:
	inc r20
	sts arcade_demo,r20
.L_ads_dec:
	sbiw r24,1
	sts arcade_demo+1,r24
	sts arcade_demo+2,r25
	ldi r24,1
	ret
.L_ad_ptr:
	ldi r30,lo8(arcade_demo_scripts)
	ldi r31,hi8(arcade_demo_scripts)
	lds r18,arcade_intro
	sbrc r18,1
	adiw r30,63
	sbrc r18,1
	adiw r30,63
	sbrc r18,1
	adiw r30,12
	ldi r18,3
	mul r20,r18
	add r30,r0
	adc r31,r1
	clr r1
	ret
	.size ArcadeDemoStep,.-ArcadeDemoStep

	.section .text.ArcadeDemoCommand,"ax",@progbits
.global ArcadeDemoCommand
	.type ArcadeDemoCommand,@function
ArcadeDemoCommand:
	lds r20,arcade_demo
	dec r20
	rcall .L_ad_ptr
	lpm r24,Z
	ret
	.size ArcadeDemoCommand,.-ArcadeDemoCommand

	.section .text.ArcadeDemoFinished,"ax",@progbits
.global ArcadeDemoFinished
	.type ArcadeDemoFinished,@function
ArcadeDemoFinished:
	lds r24,arcade_demo
	ldi r18,46
	lds r19,arcade_intro
	sbrc r19,1
	ldi r18,49
	cp r24,r18
	brlo 1f
	lds r24,arcade_demo+1
	lds r25,arcade_demo+2
	or r24,r25
	brne 1f
	ldi r24,1
	ret
1:
	ldi r24,0
	ret
	.size ArcadeDemoFinished,.-ArcadeDemoFinished
