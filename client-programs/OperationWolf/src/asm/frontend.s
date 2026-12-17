/* Initial assembly control-code import from src/main.c.
 * Kept as assembly in the cartridge; C remains the host behavior reference.
 * tools/import_reference_asm.py is a manual development utility, not a build step. */
	.file	"main.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.section	.text.clock_fields,"ax",@progbits
	.type	clock_fields, @function
clock_fields:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
.L2:
	lds r18,wolf_fields+1
	lds r24,wolf_fields
	lds r25,wolf_fields+1
	cpse r18,r25
	rjmp .L2
	ldi r25,0
	or r25,r18
	ret
	.size	clock_fields, .-clock_fields
	.section	.text.overlay_palette,"ax",@progbits
	.type	overlay_palette, @function
overlay_palette:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r30,lo8(wolf_palette+16)
	ldi r31,hi8(wolf_palette+16)
	ldi r24,lo8(16)
	ldi r25,0
.L7:
	movw r18,r24
	andi r18,192
	clr r19
	or r18,r19
	brne .L8
	movw r18,r24
	andi r18,48
	clr r19
	or r18,r19
	brne .L9
	movw r18,r24
	andi r18,15
	clr r19
	rjmp .L6
.L8:
	ldi r18,lo8(2)
	ldi r19,0
	rjmp .L6
.L9:
	ldi r18,lo8(1)
	ldi r19,0
.L6:
	movw r26,r18
	subi r26,lo8(-(wolf_palette))
	sbci r27,hi8(-(wolf_palette))
	ld r18,X
	st Z+,r18
	adiw r24,1
	cp r24,__zero_reg__
	ldi r18,1
	cpc r25,r18
	brne .L7
/* epilogue start */
	ret
	.size	overlay_palette, .-overlay_palette
	.section	.text.bus_wait,"ax",@progbits
	.type	bus_wait, @function
bus_wait:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
.L13:
	lds r24,video_ready
	tst r24
	breq .L11
	lds r24,sync_phase
	tst r24
	breq .L11
	lds r24,sync_pulse
	cpi r24,lo8(37)
	brlo .L11
	lds r24,sync_pulse
	cpi r24,lo8(-49)
	brlo .L13
.L11:
	ret
	.size	bus_wait, .-bus_wait
	.section	.text.hud_text,"ax",@progbits
	.type	hud_text, @function
hud_text:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r18,r24
.L22:
	movw r30,r20
/* #APP */
 ;  203 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/main.c" 1
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	tst r25
	breq .L21
	cpi r22,lo8(84)
	brsh .L21
	ldi r24,lo8(1)
	add r24,r22
	movw r30,r18
	add r30,r22
	adc r31,__zero_reg__
	ldi r22,lo8(-48)
	add r22,r25
	cpi r22,lo8(10)
	brsh .L23
	subi r25,lo8(-(-47))
	rjmp .L24
.L23:
	ldi r22,lo8(-65)
	add r22,r25
	cpi r22,lo8(26)
	brsh .L27
	subi r25,lo8(-(-54))
	rjmp .L24
.L27:
	ldi r25,0
.L24:
	st Z,r25
	subi r20,-1
	sbci r21,-1
	mov r22,r24
	rjmp .L22
.L21:
	ret
	.size	hud_text, .-hud_text
	.section	.text.hud_bcd,"ax",@progbits
	.type	hud_bcd, @function
hud_bcd:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	add r30,r22
	adc r31,__zero_reg__
	mov r25,r20
	swap r25
	andi r25,lo8(15)
	subi r25,lo8(-(1))
	st Z,r25
	andi r20,lo8(15)
	subi r20,lo8(-(1))
	std Z+1,r20
	ret
	.size	hud_bcd, .-hud_bcd
	.section	.text.field_tick,"ax",@progbits
	.type	field_tick, @function
field_tick:
	push r4
	push r5
	push r7
	push r8
	push r9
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
	in r28,__SP_L__
	in r29,__SP_H__
	sbiw r28,8
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
/* prologue: function */
/* frame size = 8 */
/* stack size = 23 */
.L__stack_usage = 23
	lds r24,wolf_test_override
	tst r24
	breq .L33
	ldi r24,lo8(8)
	ldi r30,lo8(wolf_test_inputs)
	ldi r31,hi8(wolf_test_inputs)
	movw r26,r28
	adiw r26,1
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	rjmp .L34
.L33:
	movw r24,r28
	adiw r24,1
	call WolfInputPoll
.L34:
	lds r26,input_write
	andi r26,lo8(3)
	ldi r18,lo8(8)
	mul r26,r18
	movw r26,r0
	clr __zero_reg__
	subi r26,lo8(-(samples))
	sbci r27,hi8(-(samples))
	ldi r24,lo8(8)
	movw r30,r28
	adiw r30,1
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	lds r24,input_write
	subi r24,lo8(-(1))
	sts input_write,r24
	lds r24,wolf_fields
	lds r25,wolf_fields+1
	adiw r24,1
	sts wolf_fields+1,r25
	sts wolf_fields,r24
	ldi r24,lo8(-128)
	ldi r30,lo8(wolf_overlay)
	ldi r31,hi8(wolf_overlay)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	lds r7,wolf_game+1430
	lds r24,wolf_net_port
	ldi r16,lo8(1)
	ldi r17,0
	add r16,r28
	adc r17,r29
	ldi r27,lo8(4)
	mul r24,r27
	add r16,r0
	adc r17,r1
	clr __zero_reg__
	ldi r22,lo8(wolf_cursor_y)
	ldi r23,hi8(wolf_cursor_y)
	movw r30,r28
	adiw r30,1
	movw r4,r30
	ldi r26,lo8(wolf_inputs)
	ldi r27,hi8(wolf_inputs)
	ldi r20,0
	ldi r21,0
	clr r9
	dec r9
	ldi r19,lo8(16)
	mov r14,r19
	mov r15,__zero_reg__
	ldi r30,lo8(32)
	mov r8,r30
.L36:
	mov r19,r20
	movw r30,r22
	st Z,r9
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L35
.L38:
	subi r20,-1
	sbci r21,-1
	subi r22,-1
	sbci r23,-1
	ldi r31,4
	add r4,r31
	adc r5,__zero_reg__
	adiw r26,4
	cpi r20,2
	cpc r21,__zero_reg__
	brne .L36
/* epilogue start */
	adiw r28,8
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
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
	pop r9
	pop r8
	pop r7
	pop r5
	pop r4
	ret
.L35:
	lds r24,wolf_players
	ldi r25,0
	mov r0,r20
	rjmp 2f
	1:
	asr r25
	ror r24
	2:
	dec r0
	brpl 1b
	sbrs r24,0
	rjmp .L38
	tst r7
	breq .L39
	movw r24,r20
	subi r24,lo8(-(wolf_game+1426))
	sbci r25,hi8(-(wolf_game+1426))
	movw r30,r24
	ld r24,Z
	cpi r24,lo8(27)
	brsh .L38
.L39:
	movw r30,r4
	ld r24,Z
	ldd r18,Z+1
	lds r25,wolf_net_state
	tst r25
	breq .L40
	ld r24,X
	adiw r26,1
	ld r18,X
	sbiw r26,1
	lds r25,wolf_net_local
	cpse r25,r19
	rjmp .L40
	movw r30,r16
	ld r24,Z
	ldd r18,Z+1
.L40:
	ldi r25,0
	adiw r24,7
	asr r25
	ror r24
	ldi r19,0
	subi r18,-7
	sbci r19,-1
	asr r19
	ror r18
	subi r18,lo8(-(8))
	movw r30,r22
	st Z,r18
	movw r12,r20
	lsl r12
	rol r13
	movw r18,r24
	subi r18,lo8(-(wolf_overlay))
	sbci r19,hi8(-(wolf_overlay))
	movw r10,r18
	movw r18,r14
	mov r0,r12
	rjmp 2f
	1:
	lsl r18
	2:
	dec r0
	brpl 1b
	movw r30,r10
	ld r19,Z
	or r18,r19
	st Z,r18
	ldi r18,lo8(-3)
	mov r13,r18
	add r13,r24
	mov r31,r8
	rjmp 2f
	1:
	lsl r31
	2:
	dec r12
	brpl 1b
	mov r12,r31
	adiw r24,3
.L41:
	mov r18,r13
	ldi r19,0
	cp r24,r18
	cpc r25,r19
	brge .+2
	rjmp .L38
	subi r18,lo8(-(wolf_overlay))
	sbci r19,hi8(-(wolf_overlay))
	movw r30,r18
	ld r11,Z
	or r11,r12
	st Z,r11
	inc r13
	rjmp .L41
	.size	field_tick, .-field_tick
	.section	.text.read_file,"ax",@progbits
	.type	read_file, @function
read_file:
	push r16
	push r17
	push r28
	push r29
	rcall .
	in r28,__SP_L__
	in r29,__SP_H__
/* prologue: function */
/* frame size = 2 */
/* stack size = 6 */
.L__stack_usage = 6
	movw r16,r24
	movw r20,r28
	subi r20,-1
	sbci r21,-1
	movw r22,r24
	ldi r24,lo8(work)
	ldi r25,hi8(work)
	call pf_read
	or r24,r25
	brne .L57
	ldi r24,lo8(1)
	ldd r18,Y+1
	ldd r19,Y+2
	cp r18,r16
	cpc r19,r17
	brne .L55
	ldi r24,0
	rjmp .L55
.L57:
	ldi r24,lo8(1)
.L55:
/* epilogue start */
	pop __tmp_reg__
	pop __tmp_reg__
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size	read_file, .-read_file
	.section	.text.pixel.constprop.3,"ax",@progbits
	.type	pixel.constprop.3, @function
pixel.constprop.3:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r30,r24
	lsr r30
	lds r25,span_left
	cp r30,r25
	brlo .L58
	lds r18,span_right
	cp r18,r30
	brlo .L58
	ldi r31,0
	sub r30,r25
	sbc r31,__zero_reg__
	subi r30,lo8(-(work))
	sbci r31,hi8(-(work))
	ld r25,Z
	sbrs r24,0
	rjmp .L60
	andi r25,lo8(-16)
	ori r25,lo8(2)
	st Z,r25
	ret
.L60:
	andi r25,lo8(15)
	ori r25,lo8(32)
	st Z,r25
.L58:
	ret
	.size	pixel.constprop.3, .-pixel.constprop.3
	.section	.text.net_poll,"ax",@progbits
	.type	net_poll, @function
net_poll:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,wolf_net_state
	tst r24
	breq .L61
	call clock_fields
	ldi r18,lo8(17)
	movw r20,r24
	mul r18,r20
	movw r24,r0
	mul r18,r21
	add r25,r0
	clr __zero_reg__
	jmp WolfNetPoll
.L61:
	ret
	.size	net_poll, .-net_poll
	.section	.text.hud,"ax",@progbits
	.type	hud, @function
hud:
	push r12
	push r13
	push r14
	push r15
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 7 */
.L__stack_usage = 7
	lds r17,wolf_hud_front
	ldi r24,lo8(1)
	eor r17,r24
	brne .L87
	ldi r28,lo8(wolf_hud0)
	ldi r29,hi8(wolf_hud0)
	rjmp .L64
.L87:
	ldi r28,lo8(wolf_hud1)
	ldi r29,hi8(wolf_hud1)
.L64:
	ldi r24,lo8(84)
	movw r26,r28
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	ldi r20,lo8(__c.2685)
	ldi r21,hi8(__c.2685)
	ldi r22,0
	movw r24,r28
	call hud_text
	lds r24,wolf_players
	cpi r24,lo8(2)
	breq .L88
	ldi r24,lo8(2)
	rjmp .L65
.L88:
	ldi r24,lo8(3)
.L65:
	std Y+1,r24
	lds r24,wolf_players
	ldi r25,lo8(1)
	cpi r24,lo8(2)
	breq .L66
	ldi r25,0
.L66:
	lds r24,wolf_players
	cpi r24,lo8(3)
	brne .L67
	lds r18,wolf_game+1426
	rjmp .L68
.L67:
	lds r18,wolf_game+261
.L68:
	cpi r18,lo8(27)
	brsh .L89
	ldi r24,lo8(27)
	sub r24,r18
	rjmp .L69
.L89:
	ldi r24,0
.L69:
	lsl r25
	lsl r25
	subi r25,lo8(-(37))
	movw r30,r28
	adiw r30,3
	movw r20,r28
	subi r20,-12
	sbci r21,-1
.L71:
	mov r18,r24
	cpi r24,lo8(4)
	brlo .L70
	ldi r18,lo8(3)
.L70:
	sub r24,r18
	add r18,r25
	st Z+,r18
	cp r30,r20
	cpc r31,r21
	brne .L71
	lds r13,wolf_game+281
	lds r15,wolf_game+280
	lds r20,wolf_game+278
	ldi r24,lo8(45)
	std Y+28,r24
	ldi r24,lo8(46)
	std Y+56,r24
	ldi r22,lo8(57)
	movw r24,r28
	call hud_bcd
	ldi r24,lo8(47)
	std Y+32,r24
	ldi r24,lo8(48)
	std Y+60,r24
	inc r15
	std Y+61,r15
	ldi r24,lo8(49)
	std Y+35,r24
	ldi r24,lo8(50)
	std Y+63,r24
	movw r14,r28
	ldi r27,64
	add r14,r27
	adc r15,__zero_reg__
	inc r13
	movw r30,r14
	st Z,r13
	ldi r20,lo8(__c.2687)
	ldi r21,hi8(__c.2687)
	ldi r22,lo8(52)
	movw r24,r28
	call hud_text
	lds r24,wolf_game+258
	subi r24,lo8(-(2))
	std Y+53,r24
	lds r24,wolf_players
	cpi r24,lo8(3)
	breq .+2
	rjmp .L72
	ldi r20,lo8(__c.2689)
	ldi r21,hi8(__c.2689)
	ldi r22,lo8(14)
	movw r24,r28
	call hud_text
	lds r25,wolf_game+1427
	cpi r25,lo8(27)
	brsh .L90
	ldi r24,lo8(27)
	sub r24,r25
	rjmp .L73
.L90:
	ldi r24,0
.L73:
	movw r30,r28
	adiw r30,17
	movw r18,r28
	subi r18,-26
	sbci r19,-1
.L75:
	mov r25,r24
	cpi r24,lo8(4)
	brlo .L74
	ldi r25,lo8(3)
.L74:
	sub r24,r25
	subi r25,lo8(-(41))
	st Z+,r25
	cp r18,r30
	cpc r19,r31
	brne .L75
	lds r13,wolf_game+1417
	lds r12,wolf_game+1416
	lds r20,wolf_game+1415
	ldi r24,lo8(45)
	std Y+42,r24
	ldi r24,lo8(46)
	movw r30,r28
	subi r30,-70
	sbci r31,-1
	st Z,r24
	ldi r22,lo8(71)
	movw r24,r28
	call hud_bcd
	ldi r24,lo8(47)
	std Y+46,r24
	ldi r24,lo8(48)
	movw r30,r28
	subi r30,-74
	sbci r31,-1
	st Z,r24
	adiw r30,1
	inc r12
	st Z,r12
	ldi r24,lo8(49)
	std Y+49,r24
	ldi r24,lo8(50)
	adiw r30,2
	st Z,r24
	adiw r30,1
	inc r13
	st Z,r13
.L72:
	lds r24,wolf_game+258
	cpi r24,lo8(4)
	brlo .L76
	ldi r20,lo8(__c.2691)
	ldi r21,hi8(__c.2691)
	ldi r22,lo8(66)
	movw r24,r28
	call hud_text
	lds r24,wolf_game+258
	cpi r24,lo8(4)
	breq .L91
	ldi r24,lo8(78)
	ldi r25,lo8(-63)
	rjmp .L77
.L91:
	ldi r24,lo8(76)
	ldi r25,lo8(-63)
.L77:
	movw r30,r28
	subi r30,-67
	sbci r31,-1
	movw r26,r24
	subi r26,lo8(-(wolf_game+16384))
	sbci r27,hi8(-(wolf_game+16384))
	ld r24,X
	subi r24,lo8(-(1))
	st Z,r24
.L76:
	lds r24,wolf_game+64
	tst r24
	brne .+2
	rjmp .L79
	ldi r25,lo8(28)
	movw r30,r28
	adiw r30,28
	movw r26,r30
	mov r18,r25
	0:
	st X+,__zero_reg__
	dec r18
	brne 0b
	movw r12,r28
	ldi r26,56
	add r12,r26
	adc r13,__zero_reg__
	movw r30,r12
	0:
	st Z+,__zero_reg__
	dec r25
	brne 0b
	cpi r24,lo8(1)
	breq .L92
	ldi r20,lo8(__c.2695)
	ldi r21,hi8(__c.2695)
	rjmp .L80
.L92:
	ldi r20,lo8(__c.2693)
	ldi r21,hi8(__c.2693)
.L80:
	ldi r22,lo8(56)
	movw r24,r28
	call hud_text
	lds r24,wolf_game+64
	cpi r24,lo8(1)
	brne .L81
	lds r24,wolf_game+258
	cpi r24,lo8(4)
	brne .L81
	lds r24,wolf_game+332
	cpse r24,__zero_reg__
	rjmp .L81
	ldi r24,lo8(28)
	movw r26,r12
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	ldi r20,lo8(__c.2697)
	ldi r21,hi8(__c.2697)
	ldi r22,lo8(56)
	movw r24,r28
	call hud_text
.L81:
	lds r24,wolf_game+64
	cpi r24,lo8(1)
	brne .L79
	lds r24,wolf_game+258
	cpi r24,lo8(5)
	brne .L79
	ldi r24,lo8(28)
	movw r30,r12
	0:
	st Z+,__zero_reg__
	dec r24
	brne 0b
	ldi r20,lo8(__c.2699)
	ldi r21,hi8(__c.2699)
	ldi r22,lo8(56)
	movw r24,r28
	call hud_text
	lds r24,wolf_game+334
	subi r24,lo8(-(1))
	movw r26,r14
	st X,r24
.L79:
	lds r24,wolf_net_state
	tst r24
	breq .L83
	lds r24,wolf_net_state
	cpi r24,lo8(5)
	breq .L93
	lds r24,wolf_net_state
	cpi r24,lo8(6)
	breq .L94
	ldi r20,lo8(__c.2705)
	ldi r21,hi8(__c.2705)
	rjmp .L84
.L93:
	ldi r20,lo8(__c.2701)
	ldi r21,hi8(__c.2701)
	rjmp .L84
.L94:
	ldi r20,lo8(__c.2703)
	ldi r21,hi8(__c.2703)
.L84:
	lds r24,wolf_game+64
	cpse r24,__zero_reg__
	rjmp .L95
	ldi r22,lo8(38)
	rjmp .L85
.L95:
	ldi r22,lo8(48)
.L85:
	movw r24,r28
	call hud_text
.L83:
	lds r24,wolf_game+64
	tst r24
	breq .L86
	ldi r20,lo8(__c.2707)
	ldi r21,hi8(__c.2707)
	ldi r22,lo8(28)
	movw r24,r28
	call hud_text
	lds r20,wolf_game+402
	ldi r22,lo8(34)
	movw r24,r28
	call hud_bcd
	lds r20,wolf_game+401
	ldi r22,lo8(36)
	movw r24,r28
	call hud_bcd
	lds r20,wolf_game+400
	ldi r22,lo8(38)
	movw r24,r28
	call hud_bcd
.L86:
	sts wolf_hud_front,r17
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r15
	pop r14
	pop r13
	pop r12
	ret
	.size	hud, .-hud
	.section	.text.show_stage,"ax",@progbits
	.type	show_stage, @function
show_stage:
	push r8
	push r9
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 11 */
.L__stack_usage = 11
	mov r17,r24
	sts video_ready,__zero_reg__
	lds r18,wolf_game+258
	ldi r19,0
	ldi r26,0
	ldi r27,lo8(-90)
	call __umulhisi3
	subi r23,-16
	sbci r24,-2
	sbci r25,-1
	call pf_lseek
	or r24,r25
	breq .+2
	rjmp .L108
	mov r14,__zero_reg__
	mov r15,__zero_reg__
.L115:
	movw r12,r14
	mov r13,r12
	clr r12
	lsl r13
	movw r10,r12
	ldi r26,-64
	sub r10,r26
	ldi r26,-2
	sbc r11,r26
	ldi r28,0
	ldi r29,0
.L114:
	ldi r24,lo8(64)
	ldi r25,0
	call read_file
	cpse r24,__zero_reg__
	rjmp .L131
	ldi r18,lo8(64)
	ldi r19,0
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	movw r8,r12
	add r8,r28
	adc r9,r29
	movw r22,r8
	ldi r24,0
	call SpiRamWriteFrom
	ldi r18,lo8(64)
	ldi r19,0
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	movw r22,r8
	ldi r24,lo8(1)
	call SpiRamWriteFrom
	movw r22,r28
	cpi r28,-64
	cpc r29,__zero_reg__
	brlo .L112
	subi r22,-64
	sbc r23,__zero_reg__
.L112:
	add r22,r10
	adc r23,r11
	ldi r24,lo8(1)
	cpi r28,-64
	cpc r29,__zero_reg__
	brsh .L113
	ldi r24,0
.L113:
	ldi r18,lo8(64)
	ldi r19,0
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	call SpiRamWriteFrom
	call net_poll
	subi r28,-64
	sbci r29,-1
	cpi r28,64
	ldi r18,1
	cpc r29,r18
	brne .L114
	ldi r19,-1
	sub r14,r19
	sbc r15,r19
	ldi r24,112
	cp r14,r24
	cpc r15,__zero_reg__
	breq .+2
	rjmp .L115
	ldi r24,lo8(16)
	ldi r25,0
	call read_file
	cpse r24,__zero_reg__
	rjmp .L131
	ldi r24,lo8(16)
	ldi r30,lo8(work)
	ldi r31,hi8(work)
	ldi r26,lo8(wolf_palette)
	ldi r27,hi8(wolf_palette)
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	call overlay_palette
	ldi r19,lo8(80)
	mov r12,r19
	mov r13,__zero_reg__
	rjmp .L118
.L119:
	ldi r18,lo8(64)
	ldi r19,0
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	movw r22,r14
	ldi r24,0
	call SpiRamWriteFrom
	call net_poll
	ldi r27,64
	add r14,r27
	adc r15,__zero_reg__
	cp r28,r14
	cpc r29,r15
	breq .L132
.L120:
	ldi r24,lo8(64)
	ldi r25,0
	call read_file
	tst r24
	breq .L119
.L131:
	ldi r24,lo8(6)
	sts wolf_error,r24
	rjmp .L107
.L132:
	ldi r18,-1
	sub r12,r18
	sbc r13,r18
	ldi r19,112
	cp r12,r19
	cpc r13,__zero_reg__
	breq .L121
.L118:
	movw r24,r12
	mov r25,r24
	clr r24
	lsl r25
	movw r14,r24
	ldi r26,-64
	sub r14,r26
	ldi r26,-2
	sbc r15,r26
	movw r28,r24
	subi r29,-2
	rjmp .L120
.L121:
	ldi r24,lo8(32)
	ldi r25,lo8(1)
	ldi r30,lo8(old_dirty)
	ldi r31,hi8(old_dirty)
	movw r26,r30
	movw r18,r24
	0:
	st X+,__zero_reg__
	subi r18,1
	sbci r19,0
	brne 0b
	sts old_camera+1,__zero_reg__
	sts old_camera,__zero_reg__
	mov r24,r17
	call WolfInputReset
	lds r24,wolf_game+1408
	lds r25,wolf_game+1408+1
	sts wolf_ticks+1,r25
	sts wolf_ticks,r24
	sts wolf_players,r17
	ldi r24,lo8(1)
	sts wolf_scene,r24
	cpi r17,lo8(2)
	breq .L125
	ldi r24,lo8(120)
	rjmp .L122
.L125:
	ldi r24,lo8(-96)
.L122:
	sts wolf_inputs,r24
	ldi r24,lo8(72)
	sts wolf_inputs+1,r24
	sts wolf_inputs+2,__zero_reg__
	sts wolf_inputs+3,__zero_reg__
	cpi r17,lo8(2)
	breq .L126
	ldi r24,lo8(-96)
	rjmp .L123
.L126:
	ldi r24,lo8(120)
.L123:
	sts wolf_inputs+4,r24
	ldi r24,lo8(72)
	sts wolf_inputs+5,r24
	sts wolf_inputs+6,__zero_reg__
	sts wolf_inputs+7,__zero_reg__
	lds r24,input_write
	sts input_read,r24
	lds r24,video_bank
	ldi r28,lo8(1)
	eor r24,r28
	sts back_buffer,r24
	sts schedule_reset,r28
	sts video_xbyte,__zero_reg__
	ldi r24,lo8(16)
	sts video_row_base,r24
	sts video_high,r24
	ldi r24,lo8(-96)
	sts video_row_limit,r24
	call hud
	sts video_ready,r28
	rjmp .L107
.L108:
	ldi r24,lo8(5)
	sts wolf_error,r24
.L107:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	pop r9
	pop r8
	ret
	.size	show_stage, .-show_stage
	.section	.text.start_stage,"ax",@progbits
	.type	start_stage, @function
start_stage:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L134
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameInit
	rjmp .L135
.L134:
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameContinue
	cpse r24,__zero_reg__
	rjmp .L135
	lds r22,wolf_game+258
	lds r24,wolf_game+64
	cpi r24,lo8(1)
	brne .L136
	cpi r22,lo8(5)
	brne .L136
	ldi r22,0
.L136:
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameInitStage
.L135:
	mov r24,r28
/* epilogue start */
	pop r28
	jmp show_stage
	.size	start_stage, .-start_stage
	.section	.text.sample_step,"ax",@progbits
	.type	sample_step, @function
sample_step:
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	in r28,__SP_L__
	in r29,__SP_H__
	sbiw r28,8
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
/* prologue: function */
/* frame size = 8 */
/* stack size = 16 */
.L__stack_usage = 16
	clr r13
	inc r13
	ldi r24,lo8(17)
	mov r12,r24
.L138:
	lds r25,input_read
	lds r24,input_write
	cp r25,r24
	brne .+2
	rjmp .L222
	lds r24,input_write
	sub r24,r25
	cpi r24,lo8(5)
	brlo .L139
	lds r24,input_write
	subi r24,lo8(-(-4))
	sts input_read,r24
	lds r24,wolf_lost_inputs
	subi r24,lo8(-(1))
	sts wolf_lost_inputs,r24
.L139:
	lds r24,input_read
	mov r30,r24
	andi r30,lo8(3)
	ldi r18,lo8(8)
	mul r30,r18
	movw r30,r0
	clr __zero_reg__
	subi r30,lo8(-(samples))
	sbci r31,hi8(-(samples))
	ldi r25,lo8(8)
	movw r26,r28
	adiw r26,1
	0:
	ld r0,Z+
	st X+,r0
	dec r25
	brne 0b
	subi r24,lo8(-(1))
	sts input_read,r24
	ldd r24,Y+3
	lds r17,old_buttons
	com r17
	and r17,r24
	sts old_buttons,r24
	ldd r24,Y+7
	lds r15,old_buttons+1
	com r15
	and r15,r24
	sts old_buttons+1,r24
	mov r14,r17
	or r14,r15
	sbrs r14,3
	rjmp .L140
	lds r24,wolf_net_state
	cpse r24,__zero_reg__
	rjmp .L141
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L142
	ldi r24,lo8(3)
	call start_stage
.L142:
	bst r17,3
	clr r24
	bld r24,0
	eor r24,r13
	sts wolf_net_port,r24
	sts network_started,__zero_reg__
	call clock_fields
	movw r18,r24
	mul r12,r18
	movw r24,r0
	mul r12,r19
	add r25,r0
	clr __zero_reg__
	call WolfNetStart
	rjmp .L140
.L141:
	call WolfNetStop
	sts wolf_game+1414,__zero_reg__
.L140:
	lds r24,wolf_mouse_ports
	sbrs r24,0
	rjmp .L171
	ldd r24,Y+3
	andi r24,lo8(3)
	ldi r16,lo8(1)
	cpi r24,lo8(3)
	breq .L143
.L171:
	ldi r16,0
.L143:
	lds r24,wolf_mouse_ports
	sbrs r24,1
	rjmp .L145
	ldd r24,Y+7
	andi r24,lo8(3)
	cpi r24,lo8(3)
	brne .L145
	ori r16,lo8(2)
	rjmp .L146
.L145:
	tst r16
	breq .L147
.L146:
	lds r24,mouse_chord
	cpi r24,lo8(60)
	brsh .L149
	subi r24,lo8(-(1))
	sts mouse_chord,r24
	cpi r24,lo8(60)
	brne .L149
	lds r24,wolf_net_state
	cpse r24,__zero_reg__
	rjmp .L151
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L152
	ldi r24,lo8(3)
	call start_stage
.L152:
	andi r16,lo8(1)
	eor r16,r13
	sts wolf_net_port,r16
	sts network_started,__zero_reg__
	call clock_fields
	movw r18,r24
	mul r12,r18
	movw r24,r0
	mul r12,r19
	add r25,r0
	clr __zero_reg__
	call WolfNetStart
	rjmp .L149
.L151:
	call WolfNetStop
	sts wolf_game+1414,__zero_reg__
	rjmp .L149
.L147:
	sts mouse_chord,__zero_reg__
.L149:
	lds r24,wolf_net_state
	cpse r24,__zero_reg__
	rjmp .L138
	ldi r24,lo8(8)
	movw r30,r28
	adiw r30,1
	ldi r26,lo8(wolf_inputs)
	ldi r27,hi8(wolf_inputs)
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L155
	mov r24,r14
	andi r24,lo8(5)
	brne .L221
.L155:
	lds r24,wolf_scene
	tst r24
	brne .+2
	rjmp .L138
	lds r24,wolf_game+64
	tst r24
	breq .L158
	lds r24,wolf_game+500
	tst r24
	breq .L160
	mov r24,r14
	andi r24,lo8(5)
	breq .L160
	lds r24,wolf_players
	cpi r24,lo8(3)
	breq .L162
.L221:
	andi r17,lo8(5)
	brne .L173
	ldi r24,lo8(2)
	rjmp .L162
.L173:
	ldi r24,lo8(1)
.L162:
	call start_stage
	rjmp .L138
.L158:
	andi r17,lo8(5)
	breq .L163
	lds r24,wolf_players
	ori r24,lo8(1)
	sts wolf_players,r24
.L163:
	mov r24,r15
	andi r24,lo8(5)
	breq .L160
	lds r24,wolf_players
	ori r24,lo8(2)
	sts wolf_players,r24
.L160:
	lds r20,wolf_players
	movw r22,r28
	subi r22,-1
	sbci r23,-1
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameSample
	lds r24,wolf_game+1408
	lds r25,wolf_game+1408+1
	sts wolf_ticks+1,r25
	sts wolf_ticks,r24
	rjmp .L138
.L222:
	lds r24,wolf_net_state
	tst r24
	brne .+2
	rjmp .L137
	lds r24,wolf_net_state
	cpi r24,lo8(6)
	brne .+2
	rjmp .L137
	call clock_fields
	movw r16,r24
	lds r30,input_write
	subi r30,lo8(-(-1))
	andi r30,lo8(3)
	ldi r19,lo8(8)
	mul r30,r19
	movw r30,r0
	clr __zero_reg__
	subi r30,lo8(-(samples))
	sbci r31,hi8(-(samples))
	ldi r24,lo8(8)
	movw r26,r28
	adiw r26,1
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	lds r24,last_grant
	lds r25,last_grant+1
	cp r16,r24
	cpc r17,r25
	brne .+2
	rjmp .L137
	call clock_fields
	lds r18,wolf_net_port
	ldi r19,lo8(17)
	mul r19,r24
	movw r20,r0
	mul r19,r25
	add r21,r0
	clr __zero_reg__
	ldi r22,lo8(wolf_inputs)
	ldi r23,hi8(wolf_inputs)
	ldi r24,lo8(1)
	ldi r25,0
	add r24,r28
	adc r25,r29
	ldi r19,lo8(4)
	mul r18,r19
	add r24,r0
	adc r25,r1
	clr __zero_reg__
	call WolfNetStep
	tst r24
	brne .+2
	rjmp .L137
	sts last_grant+1,r17
	sts last_grant,r16
	lds r24,network_started
	cpse r24,__zero_reg__
	rjmp .L169
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameInit
	ldi r24,lo8(3)
	call show_stage
	ldi r24,lo8(1)
	sts network_started,r24
	ldi r24,lo8(3)
	sts wolf_players,r24
	sts net_buttons+1,__zero_reg__
	sts net_buttons,__zero_reg__
.L169:
	lds r25,wolf_inputs+2
	lds r19,net_buttons
	sts net_buttons,r25
	lds r24,wolf_inputs+6
	lds r18,net_buttons+1
	sts net_buttons+1,r24
	lds r20,wolf_game+64
	tst r20
	breq .L170
	lds r20,wolf_game+500
	tst r20
	breq .L170
	com r19
	and r25,r19
	com r18
	and r24,r18
	or r24,r25
	andi r24,lo8(5)
	breq .L170
	ldi r24,lo8(3)
	call start_stage
.L170:
	ldi r20,lo8(3)
	ldi r22,lo8(wolf_inputs)
	ldi r23,hi8(wolf_inputs)
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameSample
	lds r24,wolf_game+1408
	lds r25,wolf_game+1408+1
	sts wolf_ticks+1,r25
	sts wolf_ticks,r24
.L137:
/* epilogue start */
	adiw r28,8
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	ret
	.size	sample_step, .-sample_step
	.section	.text.compose,"ax",@progbits
	.type	compose, @function
compose:
	push r2
	push r3
	push r4
	push r5
	push r6
	push r7
	push r8
	push r9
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
	in r28,__SP_L__
	in r29,__SP_H__
	sbiw r28,9
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
/* prologue: function */
/* frame size = 9 */
/* stack size = 27 */
.L__stack_usage = 27
	lds r24,wolf_scene
	tst r24
	brne .+2
	rjmp .L223
	lds r24,wolf_game+260
	ldi r16,lo8(64)
	mul r24,r16
	movw r24,r0
	clr __zero_reg__
	lds r13,wolf_game+259
	lsr r13
	lsr r13
	or r13,r24
	sts fx_radius,__zero_reg__
	sts fx_mask+1,__zero_reg__
	sts fx_mask,__zero_reg__
	lds r24,wolf_players
	cpi r24,lo8(3)
	brne .+2
	rjmp .L372
.L226:
	sts sprite_count,__zero_reg__
	lds r17,wolf_game+258
	std Y+1,r17
	lds r5,wolf_game+112
	lds r8,wolf_game+502
	lds r6,wolf_game+511
	mov r7,__zero_reg__
	lsl r6
	rol r7
	lsl r6
	rol r7
	cpse r17,__zero_reg__
	rjmp .L373
	ldi r16,lo8(37)
.L231:
	ldi r17,0
	movw r24,r16
	lsl r24
	rol r25
	lsl r24
	rol r25
	std Y+3,r25
	std Y+2,r24
	ldi r30,lo8(wolf_game+512)
	ldi r31,hi8(wolf_game+512)
	ldi r17,lo8(wolf_game+640)
	mov r2,r17
	ldi r17,hi8(wolf_game+640)
	mov r3,r17
	mov r11,__zero_reg__
	mov r12,__zero_reg__
	ldi r18,0
	ldi r22,0
	ldi r23,lo8(-2)
	subi r22,lo8(wolf_game)
	sbci r23,hi8(wolf_game)
	ldi r24,lo8(1)
	mov r4,r5
	eor r4,r24
	rjmp .L245
.L375:
	subi r24,-1
	sbc r25,__zero_reg__
	sbrc r25,7
	rjmp .L369
.L364:
	asr r25
	ror r24
	adiw r24,8
	movw r14,r24
	ldi r26,1
	sub r14,r26
	sbc r15,__zero_reg__
	ldi r27,79
	cp r14,r27
	cpc r15,__zero_reg__
	brlo .+2
	rjmp .L240
	movw r26,r2
	adiw r26,1
	ld r9,X
	mov r27,r9
	andi r27,lo8(-2)
	mov r9,r27
	tst r8
	brne .+2
	rjmp .L311
	mov r14,r27
	mov r15,__zero_reg__
	cp r14,r6
	cpc r15,r7
	brsh .+2
	rjmp .L312
	mov r10,r4
.L241:
	ldd r16,Y+2
	ldd r17,Y+3
	cp r14,r16
	cpc r15,r17
	brlt .L242
	mov r10,__zero_reg__
.L242:
	ldd r17,Y+1
	cpse r17,__zero_reg__
	rjmp .L243
	ldi r19,lo8(-128)
	mul r10,r19
	movw r10,r0
	clr __zero_reg__
.L244:
	mov r14,r18
	mov r15,__zero_reg__
	lsl r14
	rol r15
	lsl r14
	rol r15
	movw r16,r14
	subi r16,lo8(-(sprites))
	sbci r17,hi8(-(sprites))
	movw r26,r2
	ld r25,X
	lsr r25
	movw r26,r16
	st X,r25
	adiw r26,1
	st X,r24
	sbiw r26,1
	clr r12
	inc r12
	add r12,r18
	lsr r9
	or r10,r9
	mov r21,r20
	clr r20
	lsl r21
	or r10,r20
	or r11,r21
	adiw r26,2+1
	st X,r11
	st -X,r10
	sbiw r26,2
	mov r18,r12
	clr r11
	inc r11
.L240:
	ldi r27,2
	add r2,r27
	adc r3,__zero_reg__
	ldi r16,lo8(wolf_game+576)
	ldi r17,hi8(wolf_game+576)
	cp r16,r30
	cpc r17,r31
	brne .+2
	rjmp .L374
.L245:
	movw r20,r22
	add r20,r30
	adc r21,r31
	ld r24,Z+
	ldi r25,0
	cpi r24,lo8(-16)
	brlo .+2
	rjmp .L375
.L369:
	adiw r24,1
	rjmp .L364
.L223:
/* epilogue start */
	adiw r28,9
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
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
	pop r9
	pop r8
	pop r7
	pop r6
	pop r5
	pop r4
	pop r3
	pop r2
	ret
.L373:
	cpi r17,lo8(3)
	brsh .+2
	rjmp .L232
	cpi r17,lo8(3)
	brne .+2
	rjmp .L376
	lds r24,wolf_game+505
	lds r25,wolf_game+505+1
	ldi r16,lo8(16)
.L234:
	ldd r20,Y+1
	cpi r20,lo8(5)
	brne .L310
	subi r25,-120
	ldi r21,lo8(1)
	std Y+1,r21
	cpi r24,1
	sbci r25,20
	brsh .+2
	rjmp .L231
.L310:
	std Y+1,__zero_reg__
	rjmp .L231
.L243:
	tst r8
	breq .L315
	cp r14,r6
	cpc r15,r7
	brlo .L315
	ldi r26,lo8(-128)
	mul r10,r26
	movw r10,r0
	clr __zero_reg__
	rjmp .L244
.L311:
	mov r10,r5
	mov r14,r27
	mov r15,__zero_reg__
	rjmp .L241
.L315:
	mov r10,__zero_reg__
	clr r11
	inc r11
	rjmp .L244
.L312:
	mov r10,r5
	rjmp .L241
.L374:
	cpse r11,__zero_reg__
	rjmp .L377
.L246:
	cpi r18,lo8(2)
	brsh .+2
	rjmp .L247
	ldi r17,lo8(2)
	ldi r19,lo8(1)
	std Y+2,r19
.L248:
	ldd r21,Y+2
	mov r30,r21
	ldi r31,0
	movw r20,r30
	lsl r20
	rol r21
	lsl r20
	rol r21
	movw r26,r20
	subi r26,lo8(-(sprites))
	sbci r27,hi8(-(sprites))
	ld r16,X
	adiw r26,1
	ld r22,X
	sbiw r26,1
	std Y+1,r22
	adiw r26,2
	ld r22,X+
	ld r23,X
	sbiw r26,2+1
	ldd r24,Y+2
	tst r24
	brne .+2
	rjmp .L249
	movw r24,r30
	sbiw r24,1
	lsl r24
	rol r25
	lsl r24
	rol r25
	movw r30,r24
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ldd r19,Z+1
	ldd r26,Y+1
	cp r26,r19
	brsh .L250
	ldd r19,Y+2
	rjmp .L251
.L379:
	mov r30,r19
	ldi r31,0
	movw r24,r30
	sbiw r24,1
	lsl r24
	rol r25
	lsl r24
	rol r25
	movw r26,r24
	subi r26,lo8(-(sprites))
	sbci r27,hi8(-(sprites))
	adiw r26,1
	ld r20,X
	ldd r27,Y+1
	cp r27,r20
	brsh .L378
	movw r20,r30
	lsl r20
	rol r21
	lsl r20
	rol r21
.L251:
	movw r30,r20
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	movw r26,r24
	subi r26,lo8(-(sprites))
	sbci r27,hi8(-(sprites))
	ld r24,X+
	ld r25,X+
	ld __tmp_reg__,X+
	ld r27,X
	mov r26,__tmp_reg__
	st Z,r24
	std Z+1,r25
	std Z+2,r26
	std Z+3,r27
	subi r19,lo8(-(-1))
	brne .L379
	ldi r20,0
	ldi r21,0
.L250:
	movw r30,r20
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	st Z,r16
	ldd r16,Y+1
	std Z+1,r16
	std Z+3,r23
	std Z+2,r22
	cp r17,r18
	brsh .L247
.L252:
	subi r17,lo8(-(1))
	ldd r20,Y+2
	subi r20,lo8(-(1))
	std Y+2,r20
	rjmp .L248
.L378:
	movw r20,r30
	lsl r20
	rol r21
	lsl r20
	rol r21
	rjmp .L250
.L247:
	lds r20,back_buffer
	ldi r21,0
	movw r30,r20
	subi r30,lo8(-(old_camera))
	sbci r31,hi8(-(old_camera))
	ld r24,Z
	ldi r25,0
	sub r24,r13
	sbc r25,__zero_reg__
	movw r4,r24
	asr r5
	ror r4
	asr r5
	ror r4
	ldi r19,lo8(-112)
	mul r19,r20
	movw r22,r0
	mul r19,r21
	add r23,r0
	clr __zero_reg__
	movw r20,r22
	subi r20,lo8(-(old_dirty))
	sbci r21,hi8(-(old_dirty))
	movw r6,r20
	ldi r22,lo8(8)
	ldi r23,0
	std Y+9,r23
	std Y+8,r22
	mov r2,__zero_reg__
	std Y+1,__zero_reg__
	ldi r20,lo8(-1)
	ldi r19,lo8(-1)
	ldi r17,0
	mov r14,__zero_reg__
	movw r26,r24
	andi r26,3
	clr r27
	std Y+3,r27
	std Y+2,r26
	movw r30,r4
	adiw r30,15
	std Y+5,r31
	std Y+4,r30
	clr r22
	clr r23
	sub r22,r4
	sbc r23,r5
	std Y+7,r23
	std Y+6,r22
.L253:
	ldd r15,Y+8
	cp r14,r18
	brlo .L365
	rjmp .L258
.L345:
	inc r14
	cp r14,r18
	brsh .L258
.L365:
	mov r30,r14
	ldi r31,0
	lsl r30
	rol r31
	lsl r30
	rol r31
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ldd r24,Z+1
	ldi r25,0
	adiw r24,7
	ldd r26,Y+8
	ldd r27,Y+9
	cp r24,r26
	cpc r25,r27
	brlt .L345
.L258:
	cp r17,r18
	brsh .L255
	mov r30,r17
	ldi r31,0
	lsl r30
	rol r31
	lsl r30
	rol r31
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ldd r24,Z+1
	cp r15,r24
	brsh .L344
	rjmp .L255
.L380:
	mov r30,r17
	ldi r31,0
	lsl r30
	rol r31
	lsl r30
	rol r31
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ldd r24,Z+1
	cp r15,r24
	brlo .L255
.L344:
	subi r17,lo8(-(1))
	cp r17,r18
	brlo .L380
.L255:
	cp r14,r19
	brne .+2
	rjmp .L381
.L260:
	sts row_count,__zero_reg__
	cp r14,r17
	brlo .+2
	rjmp .L262
	mov r22,r14
	mov r12,__zero_reg__
	ldi r16,0
	ldi r24,0
.L268:
	cpi r24,lo8(8)
	brne .+2
	rjmp .L382
	ldi r16,lo8(1)
	add r16,r24
	tst r24
	brne .+2
	rjmp .L319
	mov r30,r22
	ldi r31,0
	lsl r30
	rol r31
	lsl r30
	rol r31
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ldd r18,Z+2
	ldd r19,Z+3
	mov r26,r24
	ldi r27,0
	movw r30,r26
	sbiw r30,1
	mov r23,r16
	clr r12
	inc r12
.L265:
	subi r30,lo8(-(row_sprites))
	sbci r31,hi8(-(row_sprites))
	ld r25,Z
	mov r30,r25
	ldi r31,0
	lsl r30
	rol r31
	lsl r30
	rol r31
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ldd r20,Z+2
	ldd r21,Z+3
	subi r26,lo8(-(row_sprites))
	sbci r27,hi8(-(row_sprites))
	cp r18,r20
	cpc r19,r21
	brlo .L267
	rjmp .L266
.L383:
	mov r26,r24
	ldi r27,0
	subi r26,lo8(-(row_sprites))
	sbci r27,hi8(-(row_sprites))
	movw r30,r26
	sbiw r30,1
	ld r25,Z
	mov r30,r25
	ldi r31,0
	lsl r30
	rol r31
	lsl r30
	rol r31
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ldd r20,Z+2
	ldd r21,Z+3
	cp r18,r20
	cpc r19,r21
	brsh .L266
.L267:
	st X,r25
	subi r24,lo8(-(-1))
	brne .L383
	ldi r26,lo8(row_sprites)
	ldi r27,hi8(row_sprites)
.L266:
	st X,r22
.L264:
	subi r22,lo8(-(1))
	mov r24,r23
	cpse r22,r17
	rjmp .L268
	cpse r12,__zero_reg__
	rjmp .L384
.L269:
	tst r23
	brne .+2
	rjmp .L270
	ldi r26,lo8(row_sprites)
	ldi r27,hi8(row_sprites)
	subi r23,lo8(-(-1))
	mov r24,r23
	ldi r25,0
	subi r24,lo8(-(row_sprites+1))
	sbci r25,hi8(-(row_sprites+1))
	mov r10,__zero_reg__
	mov r11,__zero_reg__
.L271:
	ld r30,X+
	ldi r31,0
	lsl r30
	rol r31
	lsl r30
	rol r31
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ld r30,Z
	ldi r31,0
	lsl r30
	rol r31
	subi r30,lo8(-(sprite_masks))
	sbci r31,hi8(-(sprite_masks))
/* #APP */
 ;  300 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/main.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
	or r10,r18
	or r11,r19
	cp r24,r26
	cpc r25,r27
	brne .L271
.L261:
	lds r25,fx_radius
	tst r25
	brne .+2
	rjmp .L323
.L305:
	lds r24,fx_y
	mov r18,r24
	ldi r19,0
	mov r24,r25
	ldi r25,0
	movw r20,r18
	sub r20,r24
	sbc r21,r25
	ldd r30,Y+8
	ldd r31,Y+9
	cp r30,r20
	cpc r31,r21
	brge .+2
	rjmp .L323
	add r24,r18
	adc r25,r19
	cp r24,r30
	cpc r25,r31
	brge .+2
	rjmp .L323
.L306:
	lds r24,fx_mask
	lds r25,fx_mask+1
	mov r2,r10
	std Y+1,r11
	or r10,r24
	or r11,r25
	cp r10,__zero_reg__
	cpc r11,__zero_reg__
	brne .+2
	rjmp .L273
.L389:
	movw r26,r6
	ld r8,X+
	ld r9,X
.L274:
	ldd r18,Y+2
	ldd r19,Y+3
	movw r24,r10
	or r18,r19
	breq .L276
	lsr r25
	ror r24
	and r24,r10
	and r25,r11
.L276:
	ldd r20,Y+4
	ldd r21,Y+5
	cpi r20,31
	cpc r21,__zero_reg__
	brlo .+2
	rjmp .L325
	cp __zero_reg__,r4
	cpc __zero_reg__,r5
	brlt .+2
	rjmp .L278
	mov r0,r4
	rjmp 2f
	1:
	lsr r25
	ror r24
	2:
	dec r0
	brpl 1b
	com r24
	com r25
.L277:
	and r8,r24
	and r9,r25
	cp r8,__zero_reg__
	cpc r9,__zero_reg__
	breq .L288
	mov r12,__zero_reg__
.L287:
	cpse r8,__zero_reg__
	rjmp .L367
	mov r8,r9
	clr r9
	ldi r27,lo8(8)
	add r12,r27
	rjmp .L367
.L285:
	lsr r9
	ror r8
	inc r12
.L367:
	sbrs r8,0
	rjmp .L285
	mov r3,r12
	lsl r3
	lsl r3
	ldi r16,0
.L286:
	lsr r9
	ror r8
	inc r12
	subi r16,lo8(-(4))
	sbrc r8,0
	rjmp .L286
	lds r30,back_buffer
	ldi r31,0
	subi r30,lo8(-(old_camera))
	sbci r31,hi8(-(old_camera))
	mov r18,r16
	mov r20,r3
	ld r22,Z
	mov r24,r15
	call WolfBackground
	lds r24,back_buffer
	mov r30,r24
	ldi r31,0
	subi r30,lo8(-(old_camera))
	sbci r31,hi8(-(old_camera))
	mov r18,r3
	ld r20,Z
	mov r22,r15
	call WolfWorldWrite
	cp r8,__zero_reg__
	cpc r9,__zero_reg__
	brne .L287
.L288:
	movw r26,r6
	st X+,r10
	st X,r11
	cp r10,__zero_reg__
	cpc r11,__zero_reg__
	brne .+2
	rjmp .L282
	mov r12,__zero_reg__
.L300:
	cpse r10,__zero_reg__
	rjmp .L368
	mov r10,r11
	clr r11
	ldi r30,lo8(8)
	add r12,r30
	rjmp .L368
.L293:
	lsr r11
	ror r10
	inc r12
.L368:
	sbrs r10,0
	rjmp .L293
	mov r20,r12
	lsl r20
	lsl r20
	sts span_left,r20
	ldi r24,0
	rjmp .L294
.L326:
	mov r24,r16
.L294:
	lsr r11
	ror r10
	inc r12
	ldi r16,lo8(4)
	add r16,r24
	sbrc r10,0
	rjmp .L326
	ldi r25,lo8(3)
	add r25,r20
	add r24,r25
	sts span_right,r24
	mov r18,r16
	mov r22,r13
	mov r24,r15
	call WolfBackground
	mov r24,r15
	call WolfDrawSprites
	lds r8,fx_radius
	tst r8
	breq .L296
	lds r24,fx_y
	ldd r18,Y+8
	ldd r19,Y+9
	sub r18,r24
	sbc r19,__zero_reg__
	movw r24,r18
	sbrc r19,7
	rjmp .L385
.L297:
	mov r9,__zero_reg__
	cp r8,r24
	cpc r9,r25
	brlt .L296
	sub r8,r24
	sbc r9,r25
	lds r18,fx_x
	ldi r19,0
	movw r24,r18
	sub r24,r8
	sbc r25,r9
	add r8,r18
	adc r9,r19
	cpi r24,-128
	cpc r25,__zero_reg__
	brsh .+2
	rjmp .L386
	ldi r19,-128
	cp r8,r19
	cpc r9,__zero_reg__
	brsh .+2
	rjmp .L387
.L296:
	lds r18,span_left
	mov r20,r13
	mov r22,r15
	lds r24,back_buffer
	call WolfWorldWrite
	cp r10,__zero_reg__
	cpc r11,__zero_reg__
	breq .+2
	rjmp .L300
.L282:
	call sample_step
	lds r24,wolf_net_state
	cpse r24,__zero_reg__
	rjmp .L388
.L290:
	lds r24,schedule_reset
	cpse r24,__zero_reg__
	rjmp .L223
.L275:
	ldi r21,2
	add r6,r21
	adc r7,__zero_reg__
	ldd r22,Y+8
	ldd r23,Y+9
	subi r22,-1
	sbci r23,-1
	std Y+9,r23
	std Y+8,r22
	cpi r22,80
	cpc r23,__zero_reg__
	brne .+2
	rjmp .L302
	lds r18,sprite_count
	mov r20,r17
	mov r19,r14
	rjmp .L253
.L382:
	mov r30,r22
	ldi r31,0
	lsl r30
	rol r31
	lsl r30
	rol r31
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ldd r18,Z+2
	ldd r19,Z+3
	lds r30,row_sprites+7
	ldi r31,0
	lsl r30
	rol r31
	lsl r30
	rol r31
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ldd r24,Z+2
	ldd r25,Z+3
	ldi r23,lo8(8)
	cp r18,r24
	cpc r19,r25
	brlo .+2
	rjmp .L264
	ldi r30,lo8(6)
	ldi r31,0
	ldi r26,lo8(7)
	ldi r27,0
	ldi r24,lo8(7)
	rjmp .L265
.L323:
	mov r2,r10
	std Y+1,r11
	cp r10,__zero_reg__
	cpc r11,__zero_reg__
	breq .+2
	rjmp .L389
.L273:
	movw r30,r6
	ld r8,Z
	ldd r9,Z+1
	cp r8,__zero_reg__
	cpc r9,__zero_reg__
	breq .L275
	mov r10,__zero_reg__
	mov r11,__zero_reg__
	rjmp .L274
.L385:
	neg r25
	neg r24
	sbc r25,__zero_reg__
	rjmp .L297
.L386:
	call pixel.constprop.3
	ldi r19,-128
	cp r8,r19
	cpc r9,__zero_reg__
	brlo .+2
	rjmp .L296
.L387:
	mov r24,r8
	call pixel.constprop.3
	rjmp .L296
.L325:
	ldi r24,lo8(-1)
	ldi r25,lo8(-1)
	rjmp .L277
.L319:
	clr r12
	inc r12
	ldi r16,lo8(1)
	ldi r23,lo8(1)
	ldi r26,lo8(row_sprites)
	ldi r27,hi8(row_sprites)
	rjmp .L266
.L381:
	cpse r20,r17
	rjmp .L260
	mov r10,r2
	ldd r11,Y+1
	rjmp .L261
.L388:
	call clock_fields
	ldi r18,lo8(17)
	movw r20,r24
	mul r18,r20
	movw r24,r0
	mul r18,r21
	add r25,r0
	clr __zero_reg__
	call WolfNetPoll
	rjmp .L290
.L278:
	cp r4,__zero_reg__
	cpc r5,__zero_reg__
	brne .L390
.L366:
	com r24
	com r25
	rjmp .L277
.L262:
	lds r25,fx_radius
	cpse r25,__zero_reg__
	rjmp .L328
.L327:
	mov r2,__zero_reg__
	std Y+1,__zero_reg__
	rjmp .L273
.L328:
	mov r10,__zero_reg__
	mov r11,__zero_reg__
	rjmp .L305
.L390:
	ldd r0,Y+6
	rjmp 2f
	1:
	lsl r24
	rol r25
	2:
	dec r0
	brpl 1b
	rjmp .L366
.L249:
	sts sprites,r16
	ldd r27,Y+1
	sts sprites+1,r27
	sts sprites+2+1,r23
	sts sprites+2,r22
	rjmp .L252
.L302:
	lds r30,back_buffer
	ldi r31,0
	subi r30,lo8(-(old_camera))
	sbci r31,hi8(-(old_camera))
	st Z,r13
/* epilogue start */
	adiw r28,9
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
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
	pop r9
	pop r8
	pop r7
	pop r6
	pop r5
	pop r4
	pop r3
	pop r2
	jmp hud
.L372:
	lds r24,wolf_game+64
	cpse r24,__zero_reg__
	rjmp .L226
	lds r24,wolf_game+1431
	tst r24
	brne .+2
	rjmp .L226
	lds r25,wolf_game+1432
	cpi r25,lo8(2)
	brsh .+2
	rjmp .L226
	lds r20,wolf_game+1434
	lsr r20
	sts fx_x,r20
	lds r24,wolf_game+1433
	lsr r24
	subi r24,lo8(-(8))
	sts fx_y,r24
	lds r24,wolf_game+1435
	cpi r25,lo8(3)
	brne .+2
	rjmp .L391
	bst r24,2
	clr r24
	bld r24,0
	subi r24,lo8(-(3))
.L228:
	sts fx_radius,r24
	ldi r21,0
	ldi r25,0
	movw r18,r20
	sub r18,r24
	sbc r19,r25
	add r24,r20
	adc r25,r21
	cpi r24,-128
	cpc r25,__zero_reg__
	brlt .L229
	ldi r24,lo8(127)
	ldi r25,0
.L229:
	movw r30,r24
	asr r31
	ror r30
	asr r31
	ror r30
	asr r31
	ror r30
	lsl r30
	rol r31
	subi r30,lo8(-(prefix+2))
	sbci r31,hi8(-(prefix+2))
/* #APP */
 ;  50 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/main.c" 1
	lpm r20, Z+
	lpm r21, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r24,r18
	sbrs r19,7
	rjmp .L230
	ldi r24,0
	ldi r25,0
.L230:
	movw r30,r24
	asr r31
	ror r30
	asr r31
	ror r30
	asr r31
	ror r30
	lsl r30
	rol r31
	subi r30,lo8(-(prefix))
	sbci r31,hi8(-(prefix))
/* #APP */
 ;  50 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/main.c" 1
	lpm r24, Z+
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	eor r24,r20
	eor r25,r21
	sts fx_mask+1,r25
	sts fx_mask,r24
	rjmp .L226
.L232:
	lds r24,wolf_game+505
	lds r25,wolf_game+505+1
	ldd r18,Y+1
	cpi r18,lo8(1)
	brne .L309
	subi r25,112
	cpi r24,1
	sbci r25,21
	brlo .L235
	std Y+1,__zero_reg__
.L235:
	ldi r16,lo8(36)
	rjmp .L231
.L376:
	std Y+1,__zero_reg__
	ldi r16,lo8(34)
	rjmp .L231
.L309:
	ldi r16,lo8(36)
	rjmp .L234
.L391:
	lsr r24
	lsr r24
	lsr r24
	lsl r24
	subi r24,lo8(-(6))
	rjmp .L228
.L270:
	lds r18,fx_radius
	tst r18
	brne .+2
	rjmp .L327
	lds r24,fx_y
	ldi r25,0
	ldi r19,0
	movw r20,r24
	sub r20,r18
	sbc r21,r19
	ldd r30,Y+8
	ldd r31,Y+9
	cp r30,r20
	cpc r31,r21
	brge .+2
	rjmp .L327
	add r24,r18
	adc r25,r19
	ldd r18,Y+8
	ldd r19,Y+9
	cp r24,r18
	cpc r25,r19
	brge .+2
	rjmp .L327
	mov r10,__zero_reg__
	mov r11,__zero_reg__
	rjmp .L306
.L384:
	sts row_count,r16
	rjmp .L269
.L377:
	sts sprite_count,r12
	rjmp .L246
	.size	compose, .-compose
	.section	.text.WolfBackgroundReference,"ax",@progbits
.global	WolfBackgroundReference
	.type	WolfBackgroundReference, @function
WolfBackgroundReference:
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
/* prologue: function */
/* frame size = 0 */
/* stack size = 10 */
.L__stack_usage = 10
	mov r16,r20
	ldi r17,0
	add r16,r22
	adc r17,__zero_reg__
	mov r28,r24
	ldi r29,0
	mov r29,r28
	clr r28
	lsl r29
	subi r28,-64
	sbci r29,-2
	mov r12,r18
	mov r13,__zero_reg__
	cpi r16,-64
	cpc r17,__zero_reg__
	brsh .L393
	movw r24,r12
	add r24,r16
	adc r25,r17
	cpi r24,-63
	cpc r25,__zero_reg__
	brlo .L393
	ldi r24,lo8(-64)
	mov r14,r24
	sub r14,r20
	sub r14,r22
	mov r15,__zero_reg__
	movw r10,r16
	add r10,r28
	adc r11,r29
	call bus_wait
	ldi r17,lo8(1)
	sts video_busy,r17
	movw r18,r14
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	movw r22,r10
	ldi r24,0
	call SpiRamReadInto
	sts video_busy,__zero_reg__
	call bus_wait
	sts video_busy,r17
	movw r18,r12
	sub r18,r14
	sbc r19,r15
	movw r20,r14
	subi r20,lo8(-(work))
	sbci r21,hi8(-(work))
	movw r22,r28
	ldi r24,lo8(1)
	call SpiRamReadInto
	sts video_busy,__zero_reg__
	rjmp .L392
.L393:
	movw r24,r16
	cpi r16,-64
	cpc r17,__zero_reg__
	brlo .L395
	subi r24,-64
	sbc r25,__zero_reg__
.L395:
	add r28,r24
	adc r29,r25
	call bus_wait
	ldi r24,lo8(1)
	sts video_busy,r24
	cpi r16,-64
	cpc r17,__zero_reg__
	brsh .L396
	ldi r24,0
.L396:
	movw r18,r12
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	movw r22,r28
	call SpiRamReadInto
	sts video_busy,__zero_reg__
.L392:
/* epilogue start */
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
	.size	WolfBackgroundReference, .-WolfBackgroundReference
	.section	.rodata
.LC0:
	.byte	96
	.byte	64
	.byte	0
	.byte	0
.LC1:
	.byte	-96
	.byte	64
	.byte	0
	.byte	0
	.section	.text.startup.main,"ax",@progbits
.global	main
	.type	main, @function
main:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(32)
	ldi r25,lo8(1)
	ldi r30,lo8(old_dirty)
	ldi r31,hi8(old_dirty)
	movw r26,r30
	movw r18,r24
	0:
	st X+,__zero_reg__
	subi r18,1
	sbci r19,0
	brne 0b
	ldi r24,lo8(filesystem)
	ldi r25,hi8(filesystem)
	call pf_mount
	or r24,r25
	breq .+2
	rjmp .L416
	call SpiRamInit
	tst r24
	brne .+2
	rjmp .L417
	ldi r22,lo8(__c.2588)
	ldi r23,hi8(__c.2588)
	ldi r24,lo8(work)
	ldi r25,hi8(work)
	call strcpy_P
	ldi r24,lo8(work)
	ldi r25,hi8(work)
	call pf_open
	or r24,r25
	breq .+2
	rjmp .L418
	lds r24,filesystem+26
	lds r25,filesystem+26+1
	lds r26,filesystem+26+2
	lds r27,filesystem+26+3
	cp r24,__zero_reg__
	sbci r25,-12
	sbci r26,4
	cpc r27,__zero_reg__
	breq .+2
	rjmp .L419
	ldi r22,0
	ldi r23,lo8(-14)
	ldi r24,0
	ldi r25,0
	call pf_lseek
	or r24,r25
	breq .+2
	rjmp .L420
	ldi r28,0
	ldi r29,0
.L401:
	ldi r24,lo8(64)
	ldi r25,0
	call read_file
	tst r24
	breq .L400
.L402:
	ldi r28,lo8(6)
	rjmp .L399
.L400:
	mov r23,r28
	lsl r23
	ldi r18,lo8(64)
	ldi r19,0
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	ldi r22,0
	ldi r24,0
	call SpiRamWriteFrom
	adiw r28,1
	cpi r28,112
	cpc r29,__zero_reg__
	brne .L401
	ldi r24,lo8(16)
	ldi r25,0
	call read_file
	mov r28,r24
	cpse r24,__zero_reg__
	rjmp .L402
	ldi r24,lo8(16)
	ldi r30,lo8(work)
	ldi r31,hi8(work)
	ldi r26,lo8(wolf_palette)
	ldi r27,hi8(wolf_palette)
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	call overlay_palette
	sts video_bank,__zero_reg__
	sts video_high,__zero_reg__
	sts video_row_base,__zero_reg__
	ldi r24,lo8(-88)
	sts video_row_limit,r24
	sts video_xbyte,__zero_reg__
	ldi r24,lo8(1)
	sts video_ready,r24
	rjmp .L399
.L416:
	ldi r28,lo8(1)
	rjmp .L399
.L417:
	ldi r28,lo8(2)
	rjmp .L399
.L418:
	ldi r28,lo8(3)
	rjmp .L399
.L419:
	ldi r28,lo8(4)
	rjmp .L399
.L420:
	ldi r28,lo8(5)
.L399:
	sts wolf_error,r28
	lds r24,wolf_error
	cpse r24,__zero_reg__
.L435:
	rjmp .L435
.L403:
	lds r24,.LC0
	lds r25,.LC0+1
	lds r26,.LC0+2
	lds r27,.LC0+3
	sts wolf_inputs,r24
	sts wolf_inputs+1,r25
	sts wolf_inputs+2,r26
	sts wolf_inputs+3,r27
	lds r24,.LC1
	lds r25,.LC1+1
	lds r26,.LC1+2
	lds r27,.LC1+3
	sts wolf_inputs+4,r24
	sts wolf_inputs+4+1,r25
	sts wolf_inputs+4+2,r26
	sts wolf_inputs+4+3,r27
	ldi r24,lo8(gs(field_tick))
	ldi r25,hi8(gs(field_tick))
	call SetUserPostVsyncCallback
	call clock_fields
	movw r28,r24
	ldi r17,lo8(1)
.L414:
	call sample_step
	call net_poll
	lds r24,schedule_reset
	tst r24
	breq .L405
	call clock_fields
	movw r28,r24
	sts schedule_reset,__zero_reg__
.L405:
	call compose
.L406:
	call clock_fields
	sub r24,r28
	sbc r25,r29
	sbiw r24,2
	brsh .L408
	call sample_step
	call net_poll
	rjmp .L406
.L436:
	lds r24,sync_pulse
	cpi r24,lo8(37)
	brlo .L409
	lds r24,sync_pulse
	cpi r24,lo8(-49)
	brsh .L409
	call sample_step
	call net_poll
.L408:
	lds r24,sync_phase
	cpse r24,__zero_reg__
	rjmp .L436
.L409:
	call clock_fields
	movw r18,r24
	sub r18,r28
	sbc r19,r29
	cpi r18,3
	cpc r19,__zero_reg__
	brsh .L411
	cpi r18,2
	cpc r19,__zero_reg__
	brne .L412
	lds r24,sync_phase
	tst r24
	breq .L412
	lds r24,sync_pulse
	cpi r24,lo8(-49)
	brsh .L412
.L411:
	lds r24,wolf_late_draws
	lds r25,wolf_late_draws+1
	adiw r24,1
	sts wolf_late_draws+1,r25
	sts wolf_late_draws,r24
.L412:
	lds r24,wolf_scene
	tst r24
	breq .L413
	lds r25,back_buffer
	sts video_bank,r25
	mov r30,r25
	ldi r31,0
	subi r30,lo8(-(old_camera))
	sbci r31,hi8(-(old_camera))
	ld r24,Z
	sts video_xbyte,r24
	eor r25,r17
	sts back_buffer,r25
.L413:
	lds r24,wolf_presented
	lds r25,wolf_presented+1
	adiw r24,1
	sts wolf_presented+1,r25
	sts wolf_presented,r24
	adiw r28,2
	cpi r18,3
	cpc r19,__zero_reg__
	brsh .+2
	rjmp .L414
	call clock_fields
	movw r28,r24
	rjmp .L414
	.size	main, .-main
	.section	.progmem.data.__c.2707,"a",@progbits
	.type	__c.2707, @object
	.size	__c.2707, 6
__c.2707:
	.string	"SCORE"
	.section	.progmem.data.__c.2705,"a",@progbits
	.type	__c.2705, @object
	.size	__c.2705, 5
__c.2705:
	.string	"NETW"
	.section	.progmem.data.__c.2703,"a",@progbits
	.type	__c.2703, @object
	.size	__c.2703, 5
__c.2703:
	.string	"NETE"
	.section	.progmem.data.__c.2701,"a",@progbits
	.type	__c.2701, @object
	.size	__c.2701, 5
__c.2701:
	.string	"NETP"
	.section	.progmem.data.__c.2699,"a",@progbits
	.type	__c.2699, @object
	.size	__c.2699, 15
__c.2699:
	.string	"RESCUED 0 OF 5"
	.section	.progmem.data.__c.2697,"a",@progbits
	.type	__c.2697, @object
	.size	__c.2697, 16
__c.2697:
	.string	"NO RESCUE RETRY"
	.section	.progmem.data.__c.2695,"a",@progbits
	.type	__c.2695, @object
	.size	__c.2695, 16
__c.2695:
	.string	"GAME OVER RETRY"
	.section	.progmem.data.__c.2693,"a",@progbits
	.type	__c.2693, @object
	.size	__c.2693, 18
__c.2693:
	.string	"STAGE CLEAR START"
	.section	.progmem.data.__c.2691,"a",@progbits
	.type	__c.2691, @object
	.size	__c.2691, 3
__c.2691:
	.string	"R0"
	.section	.progmem.data.__c.2689,"a",@progbits
	.type	__c.2689, @object
	.size	__c.2689, 3
__c.2689:
	.string	"P2"
	.section	.progmem.data.__c.2687,"a",@progbits
	.type	__c.2687, @object
	.size	__c.2687, 3
__c.2687:
	.string	"M0"
	.section	.progmem.data.__c.2685,"a",@progbits
	.type	__c.2685, @object
	.size	__c.2685, 3
__c.2685:
	.string	"P1"
	.section	.progmem.data.__c.2588,"a",@progbits
	.type	__c.2588, @object
	.size	__c.2588, 11
__c.2588:
	.string	"OPWOLF.UZE"
	.section	.progmem.data.sprite_masks,"a",@progbits
	.type	sprite_masks, @object
	.size	sprite_masks, 256
sprite_masks:
	.word	1
	.word	1
	.word	1
	.word	1
	.word	1
	.word	3
	.word	3
	.word	3
	.word	2
	.word	2
	.word	2
	.word	2
	.word	2
	.word	6
	.word	6
	.word	6
	.word	4
	.word	4
	.word	4
	.word	4
	.word	4
	.word	12
	.word	12
	.word	12
	.word	8
	.word	8
	.word	8
	.word	8
	.word	8
	.word	24
	.word	24
	.word	24
	.word	16
	.word	16
	.word	16
	.word	16
	.word	16
	.word	48
	.word	48
	.word	48
	.word	32
	.word	32
	.word	32
	.word	32
	.word	32
	.word	96
	.word	96
	.word	96
	.word	64
	.word	64
	.word	64
	.word	64
	.word	64
	.word	192
	.word	192
	.word	192
	.word	128
	.word	128
	.word	128
	.word	128
	.word	128
	.word	384
	.word	384
	.word	384
	.word	256
	.word	256
	.word	256
	.word	256
	.word	256
	.word	768
	.word	768
	.word	768
	.word	512
	.word	512
	.word	512
	.word	512
	.word	512
	.word	1536
	.word	1536
	.word	1536
	.word	1024
	.word	1024
	.word	1024
	.word	1024
	.word	1024
	.word	3072
	.word	3072
	.word	3072
	.word	2048
	.word	2048
	.word	2048
	.word	2048
	.word	2048
	.word	6144
	.word	6144
	.word	6144
	.word	4096
	.word	4096
	.word	4096
	.word	4096
	.word	4096
	.word	12288
	.word	12288
	.word	12288
	.word	8192
	.word	8192
	.word	8192
	.word	8192
	.word	8192
	.word	24576
	.word	24576
	.word	24576
	.word	16384
	.word	16384
	.word	16384
	.word	16384
	.word	16384
	.word	-16384
	.word	-16384
	.word	-16384
	.word	-32768
	.word	-32768
	.word	-32768
	.word	-32768
	.word	-32768
	.word	-32768
	.word	-32768
	.word	-32768
	.section	.progmem.data.prefix,"a",@progbits
	.type	prefix, @object
	.size	prefix, 34
prefix:
	.word	0
	.word	1
	.word	3
	.word	7
	.word	15
	.word	31
	.word	63
	.word	127
	.word	255
	.word	511
	.word	1023
	.word	2047
	.word	4095
	.word	8191
	.word	16383
	.word	32767
	.word	-1
	.section	.bss.fx_mask,"aw",@nobits
	.type	fx_mask, @object
	.size	fx_mask, 2
fx_mask:
	.zero	2
	.section	.bss.fx_radius,"aw",@nobits
	.type	fx_radius, @object
	.size	fx_radius, 1
fx_radius:
	.zero	1
	.section	.bss.fx_y,"aw",@nobits
	.type	fx_y, @object
	.size	fx_y, 1
fx_y:
	.zero	1
	.section	.bss.fx_x,"aw",@nobits
	.type	fx_x, @object
	.size	fx_x, 1
fx_x:
	.zero	1
	.section	.bss.net_buttons,"aw",@nobits
	.type	net_buttons, @object
	.size	net_buttons, 2
net_buttons:
	.zero	2
	.section	.bss.last_grant,"aw",@nobits
	.type	last_grant, @object
	.size	last_grant, 2
last_grant:
	.zero	2
	.section	.bss.schedule_reset,"aw",@nobits
	.type	schedule_reset, @object
	.size	schedule_reset, 1
schedule_reset:
	.zero	1
	.section	.bss.network_started,"aw",@nobits
	.type	network_started, @object
	.size	network_started, 1
network_started:
	.zero	1
	.section	.bss.mouse_chord,"aw",@nobits
	.type	mouse_chord, @object
	.size	mouse_chord, 1
mouse_chord:
	.zero	1
	.section	.bss.old_buttons,"aw",@nobits
	.type	old_buttons, @object
	.size	old_buttons, 2
old_buttons:
	.zero	2
	.section	.data.back_buffer,"aw",@progbits
	.type	back_buffer, @object
	.size	back_buffer, 1
back_buffer:
	.byte	1
.global	row_sprites
	.section	.bss.row_sprites,"aw",@nobits
	.type	row_sprites, @object
	.size	row_sprites, 8
row_sprites:
	.zero	8
.global	row_count
	.section	.bss.row_count,"aw",@nobits
	.type	row_count, @object
	.size	row_count, 1
row_count:
	.zero	1
	.section	.bss.sprite_count,"aw",@nobits
	.type	sprite_count, @object
	.size	sprite_count, 1
sprite_count:
	.zero	1
.global	sprites
	.section	.bss.sprites,"aw",@nobits
	.type	sprites, @object
	.size	sprites, 256
sprites:
	.zero	256
.global	span_right
	.section	.bss.span_right,"aw",@nobits
	.type	span_right, @object
	.size	span_right, 1
span_right:
	.zero	1
.global	span_left
	.section	.bss.span_left,"aw",@nobits
	.type	span_left, @object
	.size	span_left, 1
span_left:
	.zero	1
	.section	.bss.old_dirty,"aw",@nobits
	.type	old_dirty, @object
	.size	old_dirty, 288
old_dirty:
	.zero	288
	.section	.bss.old_camera,"aw",@nobits
	.type	old_camera, @object
	.size	old_camera, 2
old_camera:
	.zero	2
.global	work
	.section	.bss.work,"aw",@nobits
	.type	work, @object
	.size	work, 64
work:
	.zero	64
	.section	.bss.filesystem,"aw",@nobits
	.type	filesystem, @object
	.size	filesystem, 42
filesystem:
	.zero	42
	.section	.bss.input_read,"aw",@nobits
	.type	input_read, @object
	.size	input_read, 1
input_read:
	.zero	1
	.section	.bss.input_write,"aw",@nobits
	.type	input_write, @object
	.size	input_write, 1
input_write:
	.zero	1
	.section	.bss.samples,"aw",@nobits
	.type	samples, @object
	.size	samples, 32
samples:
	.zero	32
.global	wolf_inputs
	.section	.bss.wolf_inputs,"aw",@nobits
	.type	wolf_inputs, @object
	.size	wolf_inputs, 8
wolf_inputs:
	.zero	8
.global	wolf_test_inputs
	.section	.bss.wolf_test_inputs,"aw",@nobits
	.type	wolf_test_inputs, @object
	.size	wolf_test_inputs, 8
wolf_test_inputs:
	.zero	8
.global	wolf_net_port
	.section	.bss.wolf_net_port,"aw",@nobits
	.type	wolf_net_port, @object
	.size	wolf_net_port, 1
wolf_net_port:
	.zero	1
.global	wolf_lost_inputs
	.section	.bss.wolf_lost_inputs,"aw",@nobits
	.type	wolf_lost_inputs, @object
	.size	wolf_lost_inputs, 1
wolf_lost_inputs:
	.zero	1
.global	wolf_players
	.section	.bss.wolf_players,"aw",@nobits
	.type	wolf_players, @object
	.size	wolf_players, 1
wolf_players:
	.zero	1
.global	wolf_test_override
	.section	.bss.wolf_test_override,"aw",@nobits
	.type	wolf_test_override, @object
	.size	wolf_test_override, 1
wolf_test_override:
	.zero	1
.global	wolf_scene
	.section	.bss.wolf_scene,"aw",@nobits
	.type	wolf_scene, @object
	.size	wolf_scene, 1
wolf_scene:
	.zero	1
.global	wolf_error
	.section	.bss.wolf_error,"aw",@nobits
	.type	wolf_error, @object
	.size	wolf_error, 1
wolf_error:
	.zero	1
.global	wolf_late_draws
	.section	.bss.wolf_late_draws,"aw",@nobits
	.type	wolf_late_draws, @object
	.size	wolf_late_draws, 2
wolf_late_draws:
	.zero	2
.global	wolf_ticks
	.section	.bss.wolf_ticks,"aw",@nobits
	.type	wolf_ticks, @object
	.size	wolf_ticks, 2
wolf_ticks:
	.zero	2
.global	wolf_presented
	.section	.bss.wolf_presented,"aw",@nobits
	.type	wolf_presented, @object
	.size	wolf_presented, 2
wolf_presented:
	.zero	2
.global	wolf_fields
	.section	.bss.wolf_fields,"aw",@nobits
	.type	wolf_fields, @object
	.size	wolf_fields, 2
wolf_fields:
	.zero	2
.global	video_row_limit
	.section	.bss.video_row_limit,"aw",@nobits
	.type	video_row_limit, @object
	.size	video_row_limit, 1
video_row_limit:
	.zero	1
.global	video_row_base
	.section	.bss.video_row_base,"aw",@nobits
	.type	video_row_base, @object
	.size	video_row_base, 1
video_row_base:
	.zero	1
.global	video_xbyte
	.section	.bss.video_xbyte,"aw",@nobits
	.type	video_xbyte, @object
	.size	video_xbyte, 1
video_xbyte:
	.zero	1
.global	video_high
	.section	.bss.video_high,"aw",@nobits
	.type	video_high, @object
	.size	video_high, 1
video_high:
	.zero	1
.global	video_bank
	.section	.bss.video_bank,"aw",@nobits
	.type	video_bank, @object
	.size	video_bank, 1
video_bank:
	.zero	1
.global	video_misses
	.section	.bss.video_misses,"aw",@nobits
	.type	video_misses, @object
	.size	video_misses, 1
video_misses:
	.zero	1
.global	video_busy
	.section	.bss.video_busy,"aw",@nobits
	.type	video_busy, @object
	.size	video_busy, 1
video_busy:
	.zero	1
.global	video_ready
	.section	.bss.video_ready,"aw",@nobits
	.type	video_ready, @object
	.size	video_ready, 1
video_ready:
	.zero	1
.global	wolf_cursor_y
	.section	.bss.wolf_cursor_y,"aw",@nobits
	.type	wolf_cursor_y, @object
	.size	wolf_cursor_y, 2
wolf_cursor_y:
	.zero	2
.global	wolf_overlay
	.section	.bss.wolf_overlay,"aw",@nobits
	.type	wolf_overlay, @object
	.size	wolf_overlay, 128
wolf_overlay:
	.zero	128
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
