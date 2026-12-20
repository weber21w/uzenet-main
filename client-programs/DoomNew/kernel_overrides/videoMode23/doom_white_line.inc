; In-bounds white Bresenham line for the 128x64 page-organized framebuffer.
; x0=r24, y0=r22, x1=r20, y1=r18. Coordinates are unsigned bytes; x0<=x1.
; The AVR C ABI's call-saved registers and zero register remain unchanged.
.section .text.DoomDrawClippedWhiteLine
.global DoomDrawClippedWhiteLine
.type DoomDrawClippedWhiteLine,@function
DoomDrawClippedWhiteLine:
	sub r20,r24
	ldi r21,1
	mov r19,r18
	sub r19,r22
	brcc doom_white_dy
	neg r19
	ldi r21,0xff
doom_white_dy:
	lds ZL,sBuffer
	lds ZH,sBuffer+1
	add ZL,r24
	adc ZH,r1
	mov r26,r22
	lsr r26
	lsr r26
	lsr r26
	lsr r26
	add ZH,r26
	sbrs r22,3
	rjmp doom_white_page
	subi ZL,lo8(-128)
	sbci ZH,hi8(-128)
doom_white_page:
	andi r22,7
	ldi r27,1
	tst r22
	breq doom_white_mask
doom_white_mask_shift:
	lsl r27
	dec r22
	brne doom_white_mask_shift
doom_white_mask:
	mov r22,r27
	cp r20,r19
	brlo doom_white_ymajor
	mov r24,r20
	mov r25,r20
	lsr r25
doom_white_xloop:
	ld r26,Z
	or r26,r22
	st Z,r26
	tst r24
	breq doom_white_return
	dec r24
	adiw ZL,1
	add r25,r19
	cp r25,r20
	brlo doom_white_xloop
	sub r25,r20
	rcall doom_white_step_y
	rjmp doom_white_xloop
doom_white_return:
	ret
doom_white_ymajor:
	mov r24,r19
	mov r25,r19
	lsr r25
doom_white_yloop:
	ld r26,Z
	or r26,r22
	st Z,r26
	tst r24
	breq doom_white_return
	dec r24
	rcall doom_white_step_y
	add r25,r20
	cp r25,r19
	brlo doom_white_yloop
	sub r25,r19
	adiw ZL,1
	rjmp doom_white_yloop
doom_white_step_y:
	sbrc r21,7
	rjmp doom_white_ydec
	lsl r22
	brcc doom_white_yreturn
	ldi r22,1
	subi ZL,lo8(-128)
	sbci ZH,hi8(-128)
	ret
doom_white_ydec:
	lsr r22
	brcc doom_white_yreturn
	ldi r22,128
	subi ZL,lo8(128)
	sbci ZH,hi8(128)
doom_white_yreturn:
	ret
.size DoomDrawClippedWhiteLine,.-DoomDrawClippedWhiteLine
