/* Hand-optimized boot.o routine: ArcadeBoot.
 * Eliminates __udivmodhi4 completely via nested row/column crosshatch loop
 * and 126x8 block noise fill. Only 2 saved registers (down from 5). */

	.section .text.ArcadeBoot,"ax",@progbits
.global ArcadeBoot
	.type ArcadeBoot,@function
ArcadeBoot:
	push r28
	push r29
	ldi r24,8
	sts arcade_intro,r24
	ldi r24,0
	call SetSpriteVisibility
	ldi r28,0
.L_boot_phase:
	sts arcade_demo,r28
	ldi r30,lo8(vram)
	ldi r31,hi8(vram)
	tst r28
	brne .L_boot_p12
	/* Phase 0: 1008 bytes = 126 groups of 8: ((n >> 3) + (uint8_t)(n * 73)) | 0xE0. */
	ldi r20,0
	ldi r22,0
1:
	ldi r21,8
2:
	mov r24,r22
	add r24,r20
	ori r24,0xe0
	st Z+,r24
	subi r20,lo8(-73)
	dec r21
	brne 2b
	inc r22
	cpi r22,126
	brne 1b
	rjmp .L_boot_wait
.L_boot_p12:
	cpi r28,2
	breq .L_boot_p2
	/* Phase 1: fill 1008 bytes with 0xFF, then stamp RAM/ROM OK banner. */
	ldi r24,0xff
	ldi r20,lo8(vram+1008)
	ldi r21,hi8(vram+1008)
3:
	st Z+,r24
	cp r30,r20
	cpc r31,r21
	brne 3b
	ldi r30,lo8(ok.2395)
	ldi r31,hi8(ok.2395)
	ldi r26,lo8(vram+288)
	ldi r27,hi8(vram+288)
	ldi r20,6
4:
	lpm r24,Z+
	adiw r26,56
	st X,r24
	sbiw r26,56
	st X+,r24
	dec r20
	brne 4b
	ldi r24,0xee
	sts vram+345,r24
	rjmp .L_boot_wait
.L_boot_p2:
	/* Phase 2: 36 rows x 28 cols (7 x 4) crosshatch grid without division. */
	ldi r20,36
5:
	ldi r24,0xfe
	mov r25,r20
	andi r25,3
	brne 6f
	ldi r24,0xfc
6:
	mov r25,r24
	inc r25
	ldi r21,7
7:
	st Z+,r24
	st Z+,r25
	st Z+,r25
	st Z+,r25
	dec r21
	brne 7b
	dec r20
	brne 5b
.L_boot_wait:
	ldi r29,60
8:
	ldi r24,1
	ldi r25,0
	call WaitVsync
	ldi r24,0
	call ReadJoypad
	andi r24,12
	brne .L_boot_clear
	dec r29
	brne 8b
	inc r28
	cpi r28,3
	breq .L_boot_clear
	rjmp .L_boot_phase
.L_boot_clear:
	ldi r30,lo8(palette)
	ldi r31,hi8(palette)
	ldi r24,0
9:
	st Z+,r1
	dec r24
	brne 9b
	pop r29
	pop r28
	ret
	.size ArcadeBoot,.-ArcadeBoot
