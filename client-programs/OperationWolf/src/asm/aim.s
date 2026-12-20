/* Initial assembly control-code import from src/input.c.
 * Kept as assembly in the cartridge; C remains the host behavior reference.
 * tools/import_reference_asm.py is a manual development utility, not a build step. */
	.file	"input.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.section	.text.WolfAimPad,"ax",@progbits
.global	WolfAimPad
	.type	WolfAimPad, @function
WolfAimPad:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r26,r24
	adiw r26,3
	ld r24,X
	sbiw r26,3
	subi r24,lo8(-(1))
	adiw r26,3
	st X,r24
	sbiw r26,3
	mov r18,r22
	andi r18,lo8(15)
	adiw r26,7
	ld r25,X
	sbiw r26,7
	cpse r18,__zero_reg__
	rjmp .L2
	cp r25,r24
	brlo .+2
	rjmp .L1
	adiw r26,3
	st X,__zero_reg__
	sbiw r26,3
	adiw r26,2
	ld r24,X
	sbiw r26,2
	adiw r26,5
	ld r25,X
	sbiw r26,5
	subi r24,lo8(-(-16))
	cp r24,r25
	brsh .L5
	mov r24,r25
.L5:
	adiw r26,2
	st X,r24
	ret
.L2:
	cp r25,r24
	brsh .L6
	adiw r26,3
	st X,__zero_reg__
	sbiw r26,3
	adiw r26,2
	ld r24,X
	sbiw r26,2
	adiw r26,6
	ld r25,X
	sbiw r26,6
	subi r24,lo8(-(16))
	cp r25,r24
	brsh .L7
	mov r24,r25
.L7:
	adiw r26,2
	st X,r24
	sbiw r26,2
.L6:
	adiw r26,2
	ld r24,X
	sbiw r26,2
	mov r25,r24
	andi r25,lo8(15)
	adiw r26,3
	ld r18,X
	sbiw r26,3
	bst r18,3
	clr r19
	bld r19,0
	mov r30,r19
	ldi r31,0
	add r30,r25
	adc r31,__zero_reg__
	add r30,r25
	adc r31,__zero_reg__
	subi r30,lo8(-(fractions))
	sbci r31,hi8(-(fractions))
/* #APP */
 ;  34 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/input.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldi r31,0
	ldi r19,0
	subi r18,-1
	sbci r19,-1
	andi r18,7
	clr r19
	rjmp 2f
	1:
	asr r31
	ror r30
	2:
	dec r18
	brpl 1b
	andi r30,lo8(1)
	swap r24
	andi r24,lo8(15)
	add r30,r24
	adiw r26,4
	st X,r30
	sbiw r26,4
	sbrs r22,0
	rjmp .L8
	adiw r26,1
	ld r24,X
	sbiw r26,1
	sub r24,r30
	cpi r24,lo8(-64)
	brlo .L11
	ldi r24,0
	rjmp .L11
.L8:
	sbrs r22,1
	rjmp .L10
	adiw r26,1
	ld r24,X
	sbiw r26,1
	add r24,r30
	sbrc r24,7
	ldi r24,lo8(-128)
.L11:
	adiw r26,1
	st X,r24
	sbiw r26,1
.L10:
	sbrs r22,2
	rjmp .L12
	ld r24,X
	sub r24,r30
	cpi r24,lo8(8)
	brsh .L13
	ldi r24,lo8(8)
.L13:
	st X,r24
	ret
.L12:
	sbrs r22,3
	rjmp .L1
	ld r24,X
	ldi r31,0
	add r30,r24
	adc r31,__zero_reg__
	cpi r30,-15
	cpc r31,__zero_reg__
	brlo .L15
	ldi r30,lo8(-16)
	ldi r31,0
.L15:
	st X,r30
.L1:
	ret
	.size	WolfAimPad, .-WolfAimPad
	.section	.text.WolfInputDecode,"ax",@progbits
.global	WolfInputDecode
	.type	WolfInputDecode, @function
WolfInputDecode:
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 8 */
.L__stack_usage = 8
	movw r16,r24
	movw r28,r22
	mov r30,r21
	movw r14,r18
	movw r12,r22
	clr r12
	ldi r24,1
	and r13,r24
	sbrs r23,7
	rjmp .L26
	movw r26,r16
	ld r24,X
	mov r22,r24
	ldi r23,0
	mov r18,r20
	andi r18,lo8(127)
	sbrs r20,7
	rjmp .L27
	ldi r19,0
	clr r24
	clr r25
	sub r24,r18
	sbc r25,r19
	rjmp .L28
.L27:
	mov r24,r18
	ldi r25,0
.L28:
	add r24,r22
	adc r25,r23
	cpi r24,8
	cpc r25,__zero_reg__
	brlt .L45
	cpi r24,-15
	cpc r25,__zero_reg__
	brlt .L29
	ldi r24,lo8(-16)
	rjmp .L29
.L45:
	ldi r24,lo8(8)
.L29:
	movw r26,r16
	st X,r24
	adiw r26,1
	ld r24,X
	mov r20,r24
	ldi r21,0
	mov r18,r30
	andi r18,lo8(127)
	sbrs r30,7
	rjmp .L30
	ldi r19,0
	clr r24
	clr r25
	sub r24,r18
	sbc r25,r19
	rjmp .L31
.L30:
	mov r24,r18
	ldi r25,0
.L31:
	add r24,r20
	adc r25,r21
	sbrc r25,7
	rjmp .L47
	cpi r24,-127
	cpc r25,__zero_reg__
	brlt .L32
	ldi r24,lo8(-128)
	rjmp .L32
.L47:
	ldi r24,0
.L32:
	movw r30,r16
	std Z+1,r24
	mov r24,r29
	lsr r24
	andi r24,1
	ldd r25,Z+3
	or r12,r13
	breq .L33
	ori r24,lo8(2)
	cpi r24,lo8(3)
	brne .L49
	cpi r25,lo8(60)
	brsh .L35
	subi r25,lo8(-(1))
	std Z+3,r25
	cpi r25,lo8(60)
	brne .L35
	ldi r24,lo8(11)
	rjmp .L35
.L49:
	ldi r24,lo8(2)
.L33:
	subi r25,lo8(-(-30))
	cpi r25,lo8(30)
	brsh .L37
	ori r24,lo8(4)
.L37:
	movw r26,r16
	adiw r26,3
	st X,__zero_reg__
	rjmp .L35
.L26:
	ldi r24,4
	1:
	lsr r23
	ror r22
	dec r24
	brne 1b
	andi r22,lo8(1)
	sbrc r28,5
	rjmp .L51
	ldi r24,0
	rjmp .L38
.L51:
	ldi r24,lo8(2)
.L38:
	or r22,r24
	sbrc r28,6
	rjmp .L52
	ldi r24,0
	rjmp .L39
.L52:
	ldi r24,lo8(4)
.L39:
	or r22,r24
	sbrc r28,7
	rjmp .L53
	ldi r24,0
	rjmp .L40
.L53:
	ldi r24,lo8(8)
.L40:
	or r22,r24
	movw r24,r16
	call WolfAimPad
	movw r18,r28
	andi r18,1
	clr r19
	mov r24,r18
	or r12,r13
	breq .L41
	ori r24,lo8(2)
.L41:
	sbrc r28,3
	ori r24,lo8(4)
.L42:
	sbrc r28,2
	ori r24,lo8(8)
.L43:
	sbrc r29,1
	ori r24,lo8(16)
.L44:
	sbrc r28,1
	ori r24,lo8(32)
.L35:
	movw r30,r16
	ld r18,Z
	ldd r25,Z+1
	movw r26,r14
	st X,r18
	adiw r26,1
	st X,r25
	sbiw r26,1
	adiw r26,2
	st X,r24
	sbiw r26,2
	adiw r26,3
	st X,__zero_reg__
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	ret
	.size	WolfInputDecode, .-WolfInputDecode
	.section	.progmem.data.fractions,"a",@progbits
	.type	fractions, @object
	.size	fractions, 32
fractions:
	.byte	0
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	17
	.byte	16
	.byte	17
	.byte	17
	.byte	17
	.byte	41
	.byte	37
	.byte	37
	.byte	37
	.byte	85
	.byte	85
	.byte	85
	.byte	107
	.byte	85
	.byte	107
	.byte	107
	.byte	107
	.byte	119
	.byte	119
	.byte	119
	.byte	119
	.byte	127
	.byte	127
	.byte	127
	.byte	127
	.byte	-1
.global	wolf_mouse_ports
	.section	.bss.wolf_mouse_ports,"aw",@nobits
	.type	wolf_mouse_ports, @object
	.size	wolf_mouse_ports, 1
wolf_mouse_ports:
	.zero	1
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
