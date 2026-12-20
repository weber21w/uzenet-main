/* Initial assembly control-code import from src/input.c.
 * Kept as assembly in the cartridge; C remains the host behavior reference.
 * tools/import_reference_asm.py is a manual development utility, not a build step. */
	.file	"input.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.section	.text.WolfInputProfile,"ax",@progbits
.global	WolfInputProfile
	.type	WolfInputProfile, @function
WolfInputProfile:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r26,r24
	ldi r23,0
	movw r30,r22
	lsl r30
	rol r31
	add r22,r30
	adc r23,r31
	movw r30,r22
	subi r30,lo8(-(profiles))
	sbci r31,hi8(-(profiles))
/* #APP */
 ;  18 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/input.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r26,5
	ld r24,X
	sbiw r26,5
	cp r30,r24
	breq .L1
	adiw r26,5
	st X,r30
	sbiw r26,5
	adiw r26,2
	st X,r30
	sbiw r26,2
	movw r30,r22
	subi r30,lo8(-(profiles+1))
	sbci r31,hi8(-(profiles+1))
/* #APP */
 ;  21 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/input.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r26,6
	st X,r30
	sbiw r26,6
	movw r30,r22
	subi r30,lo8(-(profiles+2))
	sbci r31,hi8(-(profiles+2))
/* #APP */
 ;  21 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/input.c" 1
	lpm r22, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r26,7
	st X,r22
	sbiw r26,7
	adiw r26,4
	st X,__zero_reg__
	sbiw r26,4
	adiw r26,3
	st X,__zero_reg__
.L1:
	ret
	.size	WolfInputProfile, .-WolfInputProfile
	.section	.text.WolfInputNextSpeed,"ax",@progbits
.global	WolfInputNextSpeed
	.type	WolfInputNextSpeed, @function
WolfInputNextSpeed:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r18,wolf_aim_speed
	mov r25,r18
	tst r24
	breq .L5
	lsr r25
	lsr r25
	lsr r25
.L5:
	andi r25,lo8(7)
	subi r25,lo8(-(1))
	cpi r25,lo8(6)
	brne .L7
	ldi r25,0
.L7:
	tst r24
	breq .L8
	andi r18,lo8(7)
	ldi r19,lo8(8)
	mul r25,r19
	movw r24,r0
	clr __zero_reg__
	or r24,r18
	rjmp .L9
.L8:
	mov r24,r18
	andi r24,lo8(56)
	or r24,r25
.L9:
	sts wolf_aim_speed,r24
	ret
	.size	WolfInputNextSpeed, .-WolfInputNextSpeed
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
	rjmp .L11
	cp r25,r24
	brlo .+2
	rjmp .L10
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
	brsh .L14
	mov r24,r25
.L14:
	adiw r26,2
	st X,r24
	ret
.L11:
	cp r25,r24
	brsh .L15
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
	brsh .L16
	mov r24,r25
.L16:
	adiw r26,2
	st X,r24
	sbiw r26,2
.L15:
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
 ;  52 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/input.c" 1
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
	rjmp .L17
	adiw r26,1
	ld r24,X
	sbiw r26,1
	sub r24,r30
	cpi r24,lo8(-64)
	brlo .L20
	ldi r24,0
	rjmp .L20
.L17:
	sbrs r22,1
	rjmp .L19
	adiw r26,1
	ld r24,X
	sbiw r26,1
	add r24,r30
	sbrc r24,7
	ldi r24,lo8(-128)
.L20:
	adiw r26,1
	st X,r24
	sbiw r26,1
.L19:
	sbrs r22,2
	rjmp .L21
	ld r24,X
	sub r24,r30
	cpi r24,lo8(8)
	brsh .L22
	ldi r24,lo8(8)
.L22:
	st X,r24
	ret
.L21:
	sbrs r22,3
	rjmp .L10
	ld r24,X
	ldi r31,0
	add r30,r24
	adc r31,__zero_reg__
	cpi r30,-15
	cpc r31,__zero_reg__
	brlo .L24
	ldi r30,lo8(-16)
	ldi r31,0
.L24:
	st X,r30
.L10:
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
	movw r28,r24
	movw r16,r22
	movw r14,r18
	ldd r24,Y+7
	movw r12,r22
	clr r12
	ldi r25,1
	and r13,r25
	sbrs r23,7
	rjmp .L34
	sbrc r24,7
	rjmp .L35
	ori r24,lo8(-128)
	std Y+7,r24
	std Y+4,__zero_reg__
	std Y+2,__zero_reg__
.L35:
	mov r24,r20
	andi r24,lo8(127)
	ldi r25,0
	sbrs r20,7
	rjmp .L37
	neg r25
	neg r24
	sbc r25,__zero_reg__
.L37:
	ldd r22,Y+5
	ldi r23,0
	mul r22,r24
	movw r18,r0
	mul r22,r25
	add r19,r0
	mul r23,r24
	add r19,r0
	clr r1
	ldd r24,Y+2
	add r18,r24
	adc r19,__zero_reg__
	mov r20,r21
	andi r20,lo8(127)
	sbrs r21,7
	rjmp .L38
	ldi r21,0
	neg r21
	neg r20
	sbc r21,__zero_reg__
	rjmp .L39
.L38:
	ldi r21,0
.L39:
	mul r22,r20
	movw r24,r0
	mul r22,r21
	add r25,r0
	mul r23,r20
	add r25,r0
	clr r1
	ldd r20,Y+4
	add r24,r20
	adc r25,__zero_reg__
	mov r20,r18
	andi r20,lo8(31)
	std Y+2,r20
	mov r20,r24
	andi r20,lo8(31)
	std Y+4,r20
	ld r20,Y
	ldi r21,5
	1:
	asr r19
	ror r18
	dec r21
	brne 1b
	add r18,r20
	adc r19,__zero_reg__
	cpi r18,8
	cpc r19,__zero_reg__
	brlt .L57
	cpi r18,-15
	cpc r19,__zero_reg__
	brlt .L40
	ldi r18,lo8(-16)
	rjmp .L40
.L57:
	ldi r18,lo8(8)
.L40:
	st Y,r18
	ldd r18,Y+1
	ldi r19,5
	1:
	asr r25
	ror r24
	dec r19
	brne 1b
	add r24,r18
	adc r25,__zero_reg__
	sbrc r25,7
	rjmp .L59
	cpi r24,-127
	cpc r25,__zero_reg__
	brlt .L41
	ldi r24,lo8(-128)
	rjmp .L41
.L59:
	ldi r24,0
.L41:
	std Y+1,r24
	bst r17,1
	clr r24
	bld r24,0
	ldd r25,Y+3
	or r12,r13
	breq .L42
	ori r24,lo8(2)
	cpi r24,lo8(3)
	brne .L61
	cpi r25,lo8(120)
	brlo .+2
	rjmp .L44
	subi r25,lo8(-(1))
	std Y+3,r25
	cpi r25,lo8(120)
	breq .+2
	rjmp .L44
	ldi r24,lo8(67)
	rjmp .L44
.L61:
	ldi r24,lo8(2)
.L42:
	ldi r18,lo8(-30)
	add r18,r25
	cpi r18,lo8(30)
	brsh .L46
	ori r24,lo8(4)
.L46:
	subi r25,lo8(-(-60))
	cpi r25,lo8(60)
	brsh .L47
	ori r24,lo8(8)
.L47:
	std Y+3,__zero_reg__
	rjmp .L44
.L34:
	sbrs r24,7
	rjmp .L48
	andi r24,lo8(127)
	std Y+7,r24
	ldd r24,Y+5
	std Y+2,r24
	std Y+4,__zero_reg__
	std Y+3,__zero_reg__
.L48:
	movw r22,r16
	ldi r24,4
	1:
	lsr r23
	ror r22
	dec r24
	brne 1b
	andi r22,lo8(1)
	sbrc r16,5
	rjmp .L63
	ldi r24,0
	rjmp .L49
.L63:
	ldi r24,lo8(2)
.L49:
	or r22,r24
	sbrc r16,6
	rjmp .L64
	ldi r24,0
	rjmp .L50
.L64:
	ldi r24,lo8(4)
.L50:
	or r22,r24
	sbrc r16,7
	rjmp .L65
	ldi r24,0
	rjmp .L51
.L65:
	ldi r24,lo8(8)
.L51:
	or r22,r24
	movw r24,r28
	call WolfAimPad
	movw r18,r16
	andi r18,1
	clr r19
	mov r24,r18
	or r12,r13
	breq .L52
	ori r24,lo8(2)
.L52:
	sbrc r16,3
	ori r24,lo8(4)
.L53:
	sbrc r16,2
	ori r24,lo8(8)
.L54:
	mov r25,r24
	andi r25,lo8(12)
	cpi r25,lo8(12)
	brne .L55
	andi r24,lo8(-77)
	ori r24,lo8(64)
.L55:
	sbrc r17,1
	ori r24,lo8(16)
.L56:
	sbrc r16,1
	ori r24,lo8(32)
.L44:
	ld r18,Y
	ldd r25,Y+1
	movw r30,r14
	st Z,r18
	std Z+1,r25
	std Z+2,r24
	std Z+3,__zero_reg__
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
	.section	.progmem.data.profiles,"a",@progbits
	.type	profiles, @object
	.size	profiles, 18
profiles:
	.byte	16
	.byte	44
	.byte	8
	.byte	32
	.byte	88
	.byte	8
	.byte	36
	.byte	96
	.byte	10
	.byte	40
	.byte	112
	.byte	12
	.byte	48
	.byte	120
	.byte	14
	.byte	56
	.byte	-128
	.byte	16
.global	wolf_aim_speed
	.section	.data.wolf_aim_speed,"aw",@progbits
	.type	wolf_aim_speed, @object
	.size	wolf_aim_speed, 1
wolf_aim_speed:
	.byte	9
.global	wolf_mouse_ports
	.section	.bss.wolf_mouse_ports,"aw",@nobits
	.type	wolf_mouse_ports, @object
	.size	wolf_mouse_ports, 1
wolf_mouse_ports:
	.zero	1
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
