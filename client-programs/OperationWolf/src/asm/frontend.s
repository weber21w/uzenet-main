/* Initial assembly control-code import from src/main.c.
 * Kept as assembly in the cartridge; C remains the host behavior reference.
 * tools/import_reference_asm.py is a manual development utility, not a build step. */
	.file	"main.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.section	.text.title_screen,"ax",@progbits
	.type	title_screen, @function
title_screen:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L4
	lds r24,old_dirty
	tst r24
	breq .L5
	ldi r25,lo8(-37)
	add r25,r24
	ldi r24,lo8(1)
	cpi r25,lo8(4)
	brlo .L2
.L4:
	ldi r24,0
	ret
.L5:
	ldi r24,lo8(1)
.L2:
	ret
	.size	title_screen, .-title_screen
	.section	.text.clock_fields,"ax",@progbits
	.type	clock_fields, @function
clock_fields:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
.L8:
	lds r18,wolf_fields+1
	lds r24,wolf_fields
	lds r25,wolf_fields+1
	cpse r18,r25
	rjmp .L8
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
.L12:
	movw r18,r24
	andi r18,192
	clr r19
	or r18,r19
	brne .L13
	movw r18,r24
	andi r18,48
	clr r19
	or r18,r19
	brne .L14
	movw r18,r24
	andi r18,15
	clr r19
	rjmp .L11
.L13:
	ldi r18,lo8(2)
	ldi r19,0
	rjmp .L11
.L14:
	ldi r18,lo8(1)
	ldi r19,0
.L11:
	movw r26,r18
	subi r26,lo8(-(wolf_palette))
	sbci r27,hi8(-(wolf_palette))
	ld r18,X
	st Z+,r18
	adiw r24,1
	cp r24,__zero_reg__
	ldi r18,1
	cpc r25,r18
	brne .L12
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
.L18:
	lds r24,video_ready
	tst r24
	breq .L16
	lds r24,sync_phase
	tst r24
	breq .L16
	lds r24,sync_pulse
	cpi r24,lo8(37)
	brlo .L16
	lds r24,sync_pulse
	cpi r24,lo8(-49)
	brlo .L18
.L16:
	ret
	.size	bus_wait, .-bus_wait
	.section	.text.score_bonus,"ax",@progbits
	.type	score_bonus, @function
score_bonus:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r25,wolf_game+401
	mov r21,r25
	andi r21,lo8(15)
	swap r25
	andi r25,lo8(15)
	add r25,r24
	ldi r20,0
.L27:
	cpi r25,lo8(10)
	brlo .L32
	subi r25,lo8(-(-10))
	subi r20,lo8(-(1))
	rjmp .L27
.L32:
	ldi r22,lo8(16)
	mul r25,r22
	movw r18,r0
	clr __zero_reg__
	or r18,r21
	sts wolf_game+401,r18
	cpi r24,lo8(2)
	brlo .L26
	lds r25,wolf_game+402
	mov r24,r25
	andi r24,lo8(15)
	add r24,r20
	cpi r24,lo8(10)
	brlo .L30
	subi r24,lo8(-(-10))
	ldi r18,lo8(16)
	add r18,r25
	cpi r18,lo8(-96)
	brlo .L31
	subi r25,lo8(-(112))
	rjmp .L30
.L31:
	mov r25,r18
.L30:
	andi r25,lo8(-16)
	or r24,r25
	sts wolf_game+402,r24
.L26:
	ret
	.size	score_bonus, .-score_bonus
	.section	.text.counter_value,"ax",@progbits
	.type	counter_value, @function
counter_value:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r20,r24
	subi r20,lo8(-(wolf_game))
	sbci r21,hi8(-(wolf_game))
	movw r30,r20
	subi r31,-64
	ld r19,Z
	mov r25,r19
	swap r25
	andi r25,lo8(15)
	adiw r30,1
	ld r18,Z
	andi r19,lo8(15)
	ldi r22,lo8(10)
	ldi r20,lo8(10)
	mul r25,r20
	movw r24,r0
	clr __zero_reg__
	add r24,r19
	adc r25,__zero_reg__
	mul r22,r24
	movw r20,r0
	mul r22,r25
	add r21,r0
	clr __zero_reg__
	mov r24,r18
	swap r24
	andi r24,lo8(15)
	add r20,r24
	adc r21,__zero_reg__
	mul r22,r20
	movw r24,r0
	mul r22,r21
	add r25,r0
	clr __zero_reg__
	andi r18,lo8(15)
	add r24,r18
	adc r25,__zero_reg__
	ret
	.size	counter_value, .-counter_value
	.section	.text.hud_text,"ax",@progbits
	.type	hud_text, @function
hud_text:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r18,r24
.L35:
	movw r30,r20
/* #APP */
 ;  409 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/main.c" 1
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	tst r25
	breq .L34
	cpi r22,lo8(84)
	brsh .L34
	ldi r24,lo8(1)
	add r24,r22
	movw r30,r18
	add r30,r22
	adc r31,__zero_reg__
	ldi r22,lo8(-48)
	add r22,r25
	cpi r22,lo8(10)
	brsh .L36
	subi r25,lo8(-(-47))
	rjmp .L37
.L36:
	ldi r22,lo8(-65)
	add r22,r25
	cpi r22,lo8(26)
	brsh .L40
	subi r25,lo8(-(-54))
	rjmp .L37
.L40:
	ldi r25,0
.L37:
	st Z,r25
	subi r20,-1
	sbci r21,-1
	mov r22,r24
	rjmp .L35
.L34:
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
	.section	.text.hud_aim,"ax",@progbits
	.type	hud_aim, @function
hud_aim:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r23,0
	movw r30,r24
	add r30,r22
	adc r31,r23
	ldi r18,lo8(11)
	st Z,r18
	subi r22,-1
	sbci r23,-1
	movw r30,r24
	add r30,r22
	adc r31,r23
	ldi r24,lo8(4)
	mul r20,r24
	movw r26,r0
	clr __zero_reg__
	subi r26,lo8(-(wolf_inputs))
	sbci r27,hi8(-(wolf_inputs))
	adiw r26,3
	ld r24,X
	tst r24
	breq .L47
	subi r24,lo8(-(1))
	rjmp .L46
.L47:
	ldi r24,lo8(3)
.L46:
	st Z,r24
	ret
	.size	hud_aim, .-hud_aim
	.section	.text.options_hud,"ax",@progbits
	.type	options_hud, @function
options_hud:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	lds r16,wolf_hud_front
	ldi r24,lo8(1)
	eor r16,r24
	brne .L52
	ldi r28,lo8(wolf_hud0)
	ldi r29,hi8(wolf_hud0)
	rjmp .L49
.L52:
	ldi r28,lo8(wolf_hud1)
	ldi r29,hi8(wolf_hud1)
.L49:
	ldi r24,lo8(84)
	movw r30,r28
	0:
	st Z+,__zero_reg__
	dec r24
	brne 0b
	lds r17,wolf_inputs+3
	cpse r17,__zero_reg__
	rjmp .L50
	ldi r17,lo8(2)
.L50:
	ldi r20,lo8(__c.2815)
	ldi r21,hi8(__c.2815)
	ldi r22,0
	movw r24,r28
	call hud_text
	ldi r20,0
	ldi r22,lo8(3)
	movw r24,r28
	call hud_aim
	mov r24,r17
	ldi r25,0
	sbiw r24,1
	ldi r18,lo8(10)
	mul r18,r24
	movw r20,r0
	mul r18,r25
	add r21,r0
	clr __zero_reg__
	subi r20,lo8(-(names.2807))
	sbci r21,hi8(-(names.2807))
	ldi r22,lo8(7)
	movw r24,r28
	call hud_text
	lds r17,wolf_inputs+7
	cpse r17,__zero_reg__
	rjmp .L51
	ldi r17,lo8(2)
.L51:
	ldi r20,lo8(__c.2813)
	ldi r21,hi8(__c.2813)
	ldi r22,lo8(28)
	movw r24,r28
	call hud_text
	ldi r20,lo8(1)
	ldi r22,lo8(31)
	movw r24,r28
	call hud_aim
	mov r24,r17
	ldi r25,0
	sbiw r24,1
	ldi r18,lo8(10)
	mul r18,r24
	movw r20,r0
	mul r18,r25
	add r21,r0
	clr __zero_reg__
	subi r20,lo8(-(names.2807))
	sbci r21,hi8(-(names.2807))
	ldi r22,lo8(35)
	movw r24,r28
	call hud_text
	ldi r20,lo8(__c.2820)
	ldi r21,hi8(__c.2820)
	ldi r22,lo8(56)
	movw r24,r28
	call hud_text
	sts wolf_hud_front,r16
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size	options_hud, .-options_hud
	.section	.text.field_tick,"ax",@progbits
	.type	field_tick, @function
field_tick:
	push r2
	push r3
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
	sbiw r28,8
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
/* prologue: function */
/* frame size = 8 */
/* stack size = 25 */
.L__stack_usage = 25
	call WolfAudioTick
	lds r24,wolf_test_override
	tst r24
	breq .L56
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
	rjmp .L57
.L56:
	movw r24,r28
	adiw r24,1
	call WolfInputPoll
.L57:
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
	lds r5,wolf_game+64
	lds r6,wolf_game+1430
	lds r7,wolf_game+261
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
	movw r2,r30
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
.L59:
	mov r19,r20
	movw r30,r22
	st Z,r9
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L58
.L61:
	subi r20,-1
	sbci r21,-1
	subi r22,-1
	sbci r23,-1
	ldi r31,4
	add r2,r31
	adc r3,__zero_reg__
	adiw r26,4
	cpi r20,2
	cpc r21,__zero_reg__
	brne .L59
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
	pop r6
	pop r5
	pop r3
	pop r2
	ret
.L58:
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
	rjmp .L61
	ldi r18,lo8(2)
	cp r5,r18
	breq .L61
	tst r6
	breq .L62
	movw r24,r20
	subi r24,lo8(-(wolf_game+1426))
	sbci r25,hi8(-(wolf_game+1426))
	movw r30,r24
	ld r24,Z
	cpi r24,lo8(27)
	brsh .L61
	rjmp .L63
.L62:
	ldi r31,lo8(26)
	cp r31,r7
	brlo .L61
.L63:
	movw r30,r2
	ld r24,Z
	ldd r18,Z+1
	lds r25,wolf_net_state
	tst r25
	breq .L64
	ld r24,X
	adiw r26,1
	ld r18,X
	sbiw r26,1
	lds r25,wolf_net_local
	cpse r25,r19
	rjmp .L64
	movw r30,r16
	ld r24,Z
	ldd r18,Z+1
.L64:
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
.L65:
	mov r18,r13
	ldi r19,0
	cp r24,r18
	cpc r25,r19
	brge .+2
	rjmp .L61
	subi r18,lo8(-(wolf_overlay))
	sbci r19,hi8(-(wolf_overlay))
	movw r30,r18
	ld r11,Z
	or r11,r12
	st Z,r11
	inc r13
	rjmp .L65
	.size	field_tick, .-field_tick
	.section	.text.read_file,"ax",@progbits
	.type	read_file, @function
read_file:
	ldi r26,lo8(2)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 4) * 2)
1:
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
	brne .L81
	ldi r24,lo8(1)
	ldd r18,Y+1
	ldd r19,Y+2
	cp r18,r16
	cpc r19,r17
	brne .L79
	ldi r24,0
	rjmp .L79
.L81:
	ldi r24,lo8(1)
.L79:
/* epilogue start */
	adiw r28,2
	ldi r30, lo8(4)
	jmp __epilogue_restores__ + ((18 - 4) * 2)
	.size	read_file, .-read_file
	.section	.text.card_read,"ax",@progbits
	.type	card_read, @function
card_read:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	mov r28,r24
	call bus_wait
	ldi r24,lo8(1)
	sts video_busy,r24
	ldi r29,0
	ldi r16,lo8(old_dirty)
	ldi r17,hi8(old_dirty)
	movw r30,r16
	ldd r22,Z+8
	ldd r23,Z+9
	movw r18,r28
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	call SpiRamReadInto
	movw r30,r16
	ldd r24,Z+8
	ldd r25,Z+9
	add r28,r24
	adc r29,r25
	std Z+9,r29
	std Z+8,r28
	sts video_busy,__zero_reg__
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size	card_read, .-card_read
	.section	.text.pixel.constprop.6,"ax",@progbits
	.type	pixel.constprop.6, @function
pixel.constprop.6:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r30,r24
	lsr r30
	lds r25,span_left
	cp r30,r25
	brlo .L83
	lds r18,span_right
	cp r18,r30
	brlo .L83
	ldi r31,0
	sub r30,r25
	sbc r31,__zero_reg__
	subi r30,lo8(-(work))
	sbci r31,hi8(-(work))
	ld r25,Z
	sbrs r24,0
	rjmp .L85
	andi r25,lo8(-16)
	ori r25,lo8(2)
	st Z,r25
	ret
.L85:
	andi r25,lo8(15)
	ori r25,lo8(32)
	st Z,r25
.L83:
	ret
	.size	pixel.constprop.6, .-pixel.constprop.6
	.section	.text.net_poll,"ax",@progbits
	.type	net_poll, @function
net_poll:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,wolf_net_state
	tst r24
	breq .L86
	call clock_fields
	ldi r18,lo8(17)
	movw r20,r24
	mul r18,r20
	movw r24,r0
	mul r18,r21
	add r25,r0
	clr __zero_reg__
	call WolfNetPoll
.L86:
	ret
	.size	net_poll, .-net_poll
	.section	.text.load_picture,"ax",@progbits
	.type	load_picture, @function
load_picture:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	subi r23,14
	sbci r24,-1
	sbci r25,-1
	call pf_lseek
	or r24,r25
	breq .+2
	rjmp .L97
	ldi r28,0
	ldi r29,0
.L95:
	ldi r24,lo8(64)
	ldi r25,0
	call read_file
	tst r24
	breq .L93
.L96:
	ldi r28,lo8(6)
	rjmp .L92
.L93:
	movw r16,r28
	mov r17,r16
	clr r16
	lsl r17
	ldi r18,lo8(64)
	ldi r19,0
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	movw r22,r16
	ldi r24,0
	call SpiRamWriteFrom
	mov r24,r28
	subi r24,lo8(-(-8))
	cpi r24,lo8(72)
	brsh .L94
	movw r22,r16
	subi r22,-64
	sbci r23,-1
	ldi r18,lo8(64)
	ldi r19,0
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	ldi r24,0
	call SpiRamWriteFrom
.L94:
	call net_poll
	adiw r28,1
	cpi r28,112
	cpc r29,__zero_reg__
	brne .L95
	ldi r24,lo8(16)
	ldi r25,0
	call read_file
	mov r28,r24
	cpse r24,__zero_reg__
	rjmp .L96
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
	sts video_xbyte,__zero_reg__
	sts video_row_base,__zero_reg__
	sts video_high,__zero_reg__
	sts video_bank,__zero_reg__
	ldi r24,lo8(-88)
	sts video_row_limit,r24
	rjmp .L92
.L97:
	ldi r28,lo8(5)
.L92:
	mov r24,r28
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size	load_picture, .-load_picture
	.section	.text.load_audio,"ax",@progbits
	.type	load_audio, @function
load_audio:
	push r16
	push r17
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	sts wolf_audio_ready,__zero_reg__
	sts wolf_audio_loaded,__zero_reg__
	ldi r22,0
	ldi r23,lo8(-74)
	ldi r24,lo8(10)
	ldi r25,0
	call pf_lseek
	or r24,r25
	brne .L102
	ldi r16,0
	ldi r17,lo8(-96)
.L101:
	ldi r24,lo8(64)
	ldi r25,0
	call read_file
	mov r28,r24
	cpse r24,__zero_reg__
	rjmp .L103
	ldi r18,lo8(64)
	ldi r19,0
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	movw r22,r16
	ldi r24,lo8(1)
	call SpiRamWriteFrom
	call net_poll
	subi r16,-64
	sbci r17,-1
	cp r16,__zero_reg__
	ldi r24,-40
	cpc r17,r24
	brne .L101
	call WolfAudioPrime
	rjmp .L100
.L102:
	ldi r28,lo8(5)
	rjmp .L100
.L103:
	ldi r28,lo8(6)
.L100:
	mov r24,r28
/* epilogue start */
	pop r28
	pop r17
	pop r16
	ret
	.size	load_audio, .-load_audio
	.section	.text.show_card,"ax",@progbits
	.type	show_card, @function
show_card:
	push r10
	push r11
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	rcall .
	in r28,__SP_L__
	in r29,__SP_H__
/* prologue: function */
/* frame size = 2 */
/* stack size = 11 */
.L__stack_usage = 11
	mov r15,r24
	sts video_ready,__zero_reg__
	sts wolf_audio_loaded,__zero_reg__
	sts wolf_scene,__zero_reg__
	ldi r24,lo8(-8)
	add r24,r15
	cpi r24,lo8(6)
	brsh .L107
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameAmbush
	tst r24
	breq .L107
	ldi r18,lo8(35)
	mov r15,r18
.L107:
	ldi r24,0
	call WolfAudioMusic
	tst r15
	breq .L137
	mov r26,r15
	ldi r27,0
	sbiw r26,1
	ldi r18,0
	ldi r19,lo8(30)
	call __usmulhisi3
	subi r23,88
	sbci r24,-5
	sbci r25,-1
	rjmp .L109
.L137:
	ldi r22,0
	ldi r23,0
	movw r24,r22
.L109:
	call load_picture
	sts wolf_error,r24
	cpse r15,__zero_reg__
	rjmp .L110
	ldi r24,lo8(8)
	ldi r30,lo8(old_dirty)
	ldi r31,hi8(old_dirty)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	ldi r24,lo8(33)
	call WolfAudioMusic
	rjmp .L111
.L110:
	lds r13,wolf_hud_front
	ldi r24,lo8(1)
	eor r13,r24
	brne .L138
	ldi r16,lo8(wolf_hud0)
	ldi r17,hi8(wolf_hud0)
	rjmp .L112
.L138:
	ldi r16,lo8(wolf_hud1)
	ldi r17,hi8(wolf_hud1)
.L112:
	movw r20,r28
	subi r20,-1
	sbci r21,-1
	ldi r22,lo8(8)
	ldi r23,0
	ldi r24,lo8(old_dirty)
	ldi r25,hi8(old_dirty)
	call pf_read
	or r24,r25
	breq .L113
.L115:
	ldi r24,lo8(6)
	sts wolf_error,r24
	rjmp .L114
.L113:
	ldd r24,Y+1
	ldd r25,Y+2
	sbiw r24,8
	brne .L115
	movw r20,r28
	subi r20,-1
	sbci r21,-1
	ldi r22,lo8(84)
	ldi r23,0
	movw r24,r16
	call pf_read
	or r24,r25
	brne .L115
	ldd r24,Y+1
	ldd r25,Y+2
	cpi r24,84
	cpc r25,__zero_reg__
	brne .L115
.L114:
	sts old_dirty,r15
	ldi r27,lo8(14)
	cpse r15,r27
	rjmp .L116
	ldi r24,lo8(1)
	call score_bonus
	ldi r25,lo8(6)
	mov r14,r25
	rjmp .L117
.L116:
	ldi r30,lo8(25)
	cpse r15,r30
	rjmp .L118
	lds r24,wolf_game+334
	subi r24,lo8(-(6))
	call score_bonus
	ldi r24,lo8(34)
	mov r14,r24
.L117:
	lds r20,wolf_game+402
	mov r22,r14
	movw r24,r16
	call hud_bcd
	ldi r22,lo8(2)
	add r22,r14
	lds r20,wolf_game+401
	movw r24,r16
	call hud_bcd
	ldi r22,lo8(4)
	add r22,r14
	lds r20,wolf_game+400
	movw r24,r16
	call hud_bcd
	ldi r31,lo8(25)
	cpse r15,r31
	rjmp .L118
	lds r25,wolf_game+334
	ldi r24,lo8(6)
	add r24,r25
	subi r25,lo8(-(1))
	movw r26,r16
	adiw r26,8
	st X,r25
	sbiw r26,8
	ldi r22,lo8(10)
	call __udivmodqi4
	subi r24,lo8(-(1))
	adiw r26,16
	st X,r24
	sbiw r26,16
	subi r25,lo8(-(1))
	adiw r26,17
	st X,r25
	rjmp .L119
.L118:
	ldi r27,lo8(20)
	cpse r15,r27
	rjmp .L120
	lds r24,wolf_game+334
	subi r24,lo8(-(1))
	movw r30,r16
	std Z+49,r24
	rjmp .L119
.L120:
	ldi r31,lo8(31)
	cpse r15,r31
	rjmp .L121
	lds r20,wolf_game+385
	ldi r22,lo8(4)
	movw r24,r16
	call hud_bcd
	lds r20,wolf_game+386
	ldi r22,lo8(6)
	movw r24,r16
	call hud_bcd
	lds r20,wolf_game+388
	ldi r22,lo8(13)
	movw r24,r16
	call hud_bcd
	lds r20,wolf_game+389
	ldi r22,lo8(15)
	movw r24,r16
	call hud_bcd
	ldi r24,lo8(-127)
	ldi r25,lo8(-63)
	call counter_value
	movw r10,r24
	or r24,r25
	breq .L139
	ldi r24,lo8(-124)
	ldi r25,lo8(-63)
	call counter_value
	movw r18,r24
	ldi r26,lo8(100)
	ldi r27,0
	call __umulhisi3
	movw r18,r10
	ldi r20,0
	ldi r21,0
	call __udivmodsi4
	movw r24,r20
	movw r22,r18
	ldi r18,lo8(100)
	ldi r19,0
	ldi r20,0
	ldi r21,0
	call __udivmodsi4
	mov r24,r22
	rjmp .L122
.L139:
	ldi r24,0
.L122:
	ldi r22,lo8(10)
	call __udivmodqi4
	mov r20,r25
	ldi r18,lo8(16)
	mul r24,r18
	add r20,r0
	clr __zero_reg__
	ldi r22,lo8(23)
	movw r24,r16
	call hud_bcd
	lds r20,wolf_game+391
	ldi r22,lo8(32)
	movw r24,r16
	call hud_bcd
	lds r20,wolf_game+392
	ldi r22,lo8(34)
	movw r24,r16
	call hud_bcd
	lds r20,wolf_game+394
	ldi r22,lo8(41)
	movw r24,r16
	call hud_bcd
	lds r20,wolf_game+395
	ldi r22,lo8(43)
	movw r24,r16
	call hud_bcd
	ldi r24,lo8(-121)
	ldi r25,lo8(-63)
	call counter_value
	movw r10,r24
	or r24,r25
	breq .L140
	ldi r24,lo8(-118)
	ldi r25,lo8(-63)
	call counter_value
	movw r18,r24
	ldi r26,lo8(100)
	ldi r27,0
	call __umulhisi3
	movw r18,r10
	ldi r20,0
	ldi r21,0
	call __udivmodsi4
	movw r24,r20
	movw r22,r18
	ldi r18,lo8(100)
	ldi r19,0
	ldi r20,0
	ldi r21,0
	call __udivmodsi4
	mov r24,r22
	rjmp .L123
.L140:
	ldi r24,0
.L123:
	ldi r22,lo8(10)
	call __udivmodqi4
	mov r20,r25
	ldi r26,lo8(16)
	mul r24,r26
	add r20,r0
	clr __zero_reg__
	ldi r22,lo8(51)
	movw r24,r16
	call hud_bcd
	lds r20,wolf_game+402
	ldi r22,lo8(62)
	movw r24,r16
	call hud_bcd
	lds r20,wolf_game+401
	ldi r22,lo8(64)
	movw r24,r16
	call hud_bcd
	lds r20,wolf_game+400
	ldi r22,lo8(66)
	movw r24,r16
	call hud_bcd
	rjmp .L119
.L121:
	ldi r27,lo8(29)
	cpse r15,r27
	rjmp .L119
	lds r24,wolf_players
	cpi r24,lo8(2)
	breq .L141
	ldi r24,lo8(2)
	rjmp .L124
.L141:
	ldi r24,lo8(3)
.L124:
	movw r30,r16
	std Z+1,r24
	lds r24,wolf_game+280
	subi r24,lo8(-(1))
	std Z+9,r24
	lds r24,wolf_game+281
	subi r24,lo8(-(1))
	std Z+20,r24
	lds r24,wolf_players
	cpi r24,lo8(3)
	brne .L125
	lds r24,wolf_game+1416
	subi r24,lo8(-(1))
	std Z+37,r24
	lds r24,wolf_game+1417
	subi r24,lo8(-(1))
	std Z+48,r24
	rjmp .L119
.L125:
	movw r30,r16
	adiw r30,28
	ldi r24,lo8(28)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
.L119:
	sts wolf_hud_front,r13
	call title_screen
	tst r24
	breq .L126
	sts video_row_base,__zero_reg__
	sts video_high,__zero_reg__
	ldi r24,lo8(-88)
	sts video_row_limit,r24
	rjmp .L127
.L126:
	ldi r24,lo8(16)
	sts video_row_base,r24
	sts video_high,r24
	ldi r24,lo8(-96)
	sts video_row_limit,r24
.L127:
	lds r24,old_dirty+6
	tst r24
	breq .L129
	ldi r22,0
	ldi r23,lo8(74)
	ldi r24,lo8(10)
	ldi r25,0
	call pf_lseek
	or r24,r25
	breq .L130
	ldi r24,lo8(5)
	sts wolf_error,r24
.L130:
	ldi r16,0
	ldi r17,0
.L132:
	ldi r24,lo8(64)
	ldi r25,0
	call read_file
	tst r24
	breq .L131
	ldi r24,lo8(6)
	sts wolf_error,r24
	rjmp .L129
.L131:
	ldi r18,lo8(64)
	ldi r19,0
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	movw r22,r16
	ldi r24,lo8(1)
	call SpiRamWriteFrom
	call net_poll
	subi r16,-64
	sbci r17,-1
	cpi r16,-64
	ldi r27,107
	cpc r17,r27
	brne .L132
.L129:
	sts old_dirty+8+1,__zero_reg__
	sts old_dirty+8,__zero_reg__
	lds r24,old_dirty+7
	cpi r24,lo8(-1)
	brne .L134
	ldi r24,0
.L134:
	call WolfAudioMusic
.L111:
	ldi r24,lo8(1)
	sts back_buffer,r24
	lds r25,input_write
	sts input_read,r25
	sts schedule_reset,r24
	call WolfAudioPrime
	lds r25,wolf_error
	ldi r24,lo8(1)
	cpse r25,__zero_reg__
	ldi r24,0
.L135:
	sts video_ready,r24
	ldi r30,lo8(36)
	cpse r15,r30
	rjmp .L105
	call options_hud
.L105:
/* epilogue start */
	pop __tmp_reg__
	pop __tmp_reg__
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r11
	pop r10
	ret
	.size	show_card, .-show_card
	.section	.text.hud,"ax",@progbits
	.type	hud, @function
hud:
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	lds r17,wolf_hud_front
	ldi r24,lo8(1)
	eor r17,r24
	brne .L172
	ldi r28,lo8(wolf_hud0)
	ldi r29,hi8(wolf_hud0)
	rjmp .L154
.L172:
	ldi r28,lo8(wolf_hud1)
	ldi r29,hi8(wolf_hud1)
.L154:
	ldi r24,lo8(84)
	movw r26,r28
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	ldi r20,lo8(__c.2827)
	ldi r21,hi8(__c.2827)
	ldi r22,0
	movw r24,r28
	call hud_text
	lds r24,wolf_players
	cpi r24,lo8(2)
	breq .L173
	ldi r24,lo8(2)
	rjmp .L155
.L173:
	ldi r24,lo8(3)
.L155:
	std Y+1,r24
	lds r24,wolf_players
	ldi r25,lo8(1)
	cpi r24,lo8(2)
	breq .L156
	ldi r25,0
.L156:
	lds r24,wolf_players
	cpi r24,lo8(3)
	brne .L157
	lds r18,wolf_game+1426
	rjmp .L158
.L157:
	lds r18,wolf_game+261
.L158:
	cpi r18,lo8(27)
	brsh .L174
	ldi r24,lo8(27)
	sub r24,r18
	rjmp .L159
.L174:
	ldi r24,0
.L159:
	lsl r25
	lsl r25
	subi r25,lo8(-(37))
	movw r30,r28
	adiw r30,3
	movw r20,r28
	subi r20,-12
	sbci r21,-1
.L161:
	mov r18,r24
	cpi r24,lo8(4)
	brlo .L160
	ldi r18,lo8(3)
.L160:
	sub r24,r18
	add r18,r25
	st Z+,r18
	cp r30,r20
	cpc r31,r21
	brne .L161
	lds r16,wolf_game+281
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
	movw r30,r28
	subi r30,-64
	sbci r31,-1
	subi r16,lo8(-(1))
	st Z,r16
	lds r24,wolf_players
	ldi r20,lo8(1)
	cpi r24,lo8(2)
	breq .L162
	ldi r20,0
.L162:
	ldi r22,lo8(38)
	movw r24,r28
	call hud_aim
	ldi r20,lo8(__c.2829)
	ldi r21,hi8(__c.2829)
	ldi r22,lo8(40)
	movw r24,r28
	call hud_text
	lds r24,wolf_game+258
	subi r24,lo8(-(2))
	std Y+41,r24
	lds r24,wolf_players
	cpi r24,lo8(3)
	breq .+2
	rjmp .L163
	ldi r20,lo8(__c.2831)
	ldi r21,hi8(__c.2831)
	ldi r22,lo8(14)
	movw r24,r28
	call hud_text
	lds r25,wolf_game+1427
	cpi r25,lo8(27)
	brsh .L175
	ldi r24,lo8(27)
	sub r24,r25
	rjmp .L164
.L175:
	ldi r24,0
.L164:
	movw r30,r28
	adiw r30,17
	movw r18,r28
	subi r18,-26
	sbci r19,-1
.L166:
	mov r25,r24
	cpi r24,lo8(4)
	brlo .L165
	ldi r25,lo8(3)
.L165:
	sub r24,r25
	subi r25,lo8(-(41))
	st Z+,r25
	cp r18,r30
	cpc r19,r31
	brne .L166
	lds r16,wolf_game+1417
	lds r15,wolf_game+1416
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
	inc r15
	st Z,r15
	ldi r24,lo8(49)
	std Y+49,r24
	ldi r24,lo8(50)
	adiw r30,2
	st Z,r24
	adiw r30,1
	subi r16,lo8(-(1))
	st Z,r16
	ldi r20,lo8(1)
	ldi r22,lo8(52)
	movw r24,r28
	call hud_aim
.L163:
	lds r24,wolf_game+90
	cpse r24,__zero_reg__
	rjmp .L167
	lds r24,wolf_game+258
	cpi r24,lo8(4)
	brlo .L167
	ldi r20,lo8(__c.2833)
	ldi r21,hi8(__c.2833)
	ldi r22,lo8(80)
	movw r24,r28
	call hud_text
	lds r24,wolf_game+258
	cpi r24,lo8(4)
	breq .L176
	ldi r24,lo8(78)
	ldi r25,lo8(-63)
	rjmp .L168
.L176:
	ldi r24,lo8(76)
	ldi r25,lo8(-63)
.L168:
	movw r30,r28
	subi r30,-81
	sbci r31,-1
	movw r26,r24
	subi r26,lo8(-(wolf_game+16384))
	sbci r27,hi8(-(wolf_game+16384))
	ld r24,X
	subi r24,lo8(-(1))
	st Z,r24
.L167:
	lds r24,wolf_net_state
	tst r24
	breq .L169
	lds r24,wolf_net_state
	cpi r24,lo8(5)
	breq .L177
	lds r24,wolf_net_state
	cpi r24,lo8(6)
	breq .L178
	ldi r20,lo8(__c.2839)
	ldi r21,hi8(__c.2839)
	rjmp .L170
.L177:
	ldi r20,lo8(__c.2835)
	ldi r21,hi8(__c.2835)
	rjmp .L170
.L178:
	ldi r20,lo8(__c.2837)
	ldi r21,hi8(__c.2837)
.L170:
	ldi r22,lo8(66)
	movw r24,r28
	call hud_text
.L169:
	lds r24,wolf_game+8
	tst r24
	breq .L171
	movw r30,r28
	adiw r30,28
	ldi r24,lo8(56)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	ldi r20,lo8(__c.2841)
	ldi r21,hi8(__c.2841)
	ldi r22,lo8(38)
	movw r24,r28
	call hud_text
.L171:
	sts wolf_hud_front,r17
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(5)
	jmp __epilogue_restores__ + ((18 - 5) * 2)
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
	sts wolf_game+1427,__zero_reg__
	sts wolf_game+1426,__zero_reg__
	sts wolf_game+262,__zero_reg__
	sts wolf_game+261,__zero_reg__
	sts wolf_audio_loaded,__zero_reg__
	ldi r24,0
	call WolfAudioMusic
	lds r24,wolf_game+90
	cpse r24,__zero_reg__
	rjmp .L211
	lds r18,wolf_game+258
	rjmp .L194
.L211:
	ldi r18,lo8(6)
.L194:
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
	rjmp .L195
	mov r14,__zero_reg__
	mov r15,__zero_reg__
.L202:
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
.L201:
	ldi r24,lo8(64)
	ldi r25,0
	call read_file
	cpse r24,__zero_reg__
	rjmp .L219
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
	brlo .L199
	subi r22,-64
	sbc r23,__zero_reg__
.L199:
	add r22,r10
	adc r23,r11
	ldi r24,lo8(1)
	cpi r28,-64
	cpc r29,__zero_reg__
	brsh .L200
	ldi r24,0
.L200:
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
	brne .L201
	ldi r19,-1
	sub r14,r19
	sbc r15,r19
	ldi r24,112
	cp r14,r24
	cpc r15,__zero_reg__
	breq .+2
	rjmp .L202
	ldi r24,lo8(16)
	ldi r25,0
	call read_file
	cpse r24,__zero_reg__
	rjmp .L219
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
	rjmp .L205
.L206:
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
	breq .L220
.L207:
	ldi r24,lo8(64)
	ldi r25,0
	call read_file
	tst r24
	breq .L206
.L219:
	ldi r24,lo8(6)
	sts wolf_error,r24
	rjmp .L193
.L220:
	ldi r18,-1
	sub r12,r18
	sbc r13,r18
	ldi r19,112
	cp r12,r19
	cpc r13,__zero_reg__
	breq .L208
.L205:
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
	rjmp .L207
.L208:
	call load_audio
	sts wolf_error,r24
	lds r24,wolf_error
	cpse r24,__zero_reg__
	rjmp .L193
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
	breq .L213
	ldi r24,lo8(120)
	rjmp .L209
.L213:
	ldi r24,lo8(-96)
.L209:
	sts wolf_inputs,r24
	ldi r24,lo8(72)
	sts wolf_inputs+1,r24
	sts wolf_inputs+2,__zero_reg__
	sts wolf_inputs+3,__zero_reg__
	cpi r17,lo8(2)
	breq .L214
	ldi r24,lo8(-96)
	rjmp .L210
.L214:
	ldi r24,lo8(120)
.L210:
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
	rjmp .L193
.L195:
	ldi r24,lo8(5)
	sts wolf_error,r24
.L193:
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
	.section	.text.debug_action,"ax",@progbits
	.type	debug_action, @function
debug_action:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24
	call title_screen
	cpse r24,__zero_reg__
	rjmp .L228
	sbrs r28,5
	rjmp .L223
	lds r24,wolf_game+258
	ldi r25,0
	adiw r24,1
	ldi r22,lo8(6)
	ldi r23,0
	call __divmodhi4
	mov r22,r24
	rjmp .L235
.L223:
	mov r24,r28
	andi r24,lo8(16)
	sbrs r28,4
	rjmp .L222
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L224
	lds r28,wolf_players
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameContinue
	cpse r24,__zero_reg__
	rjmp .L225
	lds r24,wolf_game+64
	tst r24
	breq .L225
	lds r22,wolf_game+258
	cpi r24,lo8(1)
	brne .L226
	cpi r22,lo8(5)
	brne .L226
	ldi r22,0
.L226:
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameInitStage
.L225:
	mov r24,r28
	call show_stage
	ldi r24,lo8(1)
	rjmp .L222
.L224:
	lds r24,wolf_game+64
	cpi r24,lo8(2)
	brne .L227
	lds r22,wolf_game+258
.L235:
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameInitStage
	lds r24,wolf_players
	call show_stage
	ldi r24,lo8(1)
	rjmp .L222
.L227:
	sts wolf_game+1427,__zero_reg__
	sts wolf_game+1426,__zero_reg__
	sts wolf_game+262,__zero_reg__
	sts wolf_game+261,__zero_reg__
	ldi r24,0
	rjmp .L222
.L228:
	ldi r24,0
.L222:
/* epilogue start */
	pop r28
	ret
	.size	debug_action, .-debug_action
	.section	.text.play_sample,"ax",@progbits
	.type	play_sample, @function
play_sample:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r18,r24
	mov r28,r20
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L237
	lds r24,old_dirty
	tst r24
	brne .+2
	rjmp .L238
	call title_screen
	tst r24
	breq .L239
	mov r24,r28
	andi r24,lo8(5)
	breq .L240
	ldi r24,0
	call show_card
	rjmp .L236
.L240:
	andi r28,lo8(-3)
.L239:
	lds r18,old_dirty
	cpi r18,lo8(36)
	brne .L242
	call options_hud
	andi r28,lo8(5)
	breq .+2
	rjmp .L304
	lds r24,old_dirty+4
	lds r25,old_dirty+4+1
	adiw r24,1
	sts old_dirty+4+1,r25
	sts old_dirty+4,r24
	cp r24,__zero_reg__
	sbci r25,8
	brlo .+2
	rjmp .L304
	rjmp .L236
.L242:
	mov r24,r28
	andi r24,lo8(7)
	breq .+2
	rjmp .L245
	lds r20,old_dirty+2
	lds r21,old_dirty+2+1
	cp r20,__zero_reg__
	cpc r21,__zero_reg__
	brne .L246
.L249:
	lds r24,old_dirty+6
	cpse r24,__zero_reg__
	rjmp .L247
	rjmp .L236
.L246:
	lds r24,old_dirty+4
	lds r25,old_dirty+4+1
	adiw r24,1
	sts old_dirty+4+1,r25
	sts old_dirty+4,r24
	cp r24,r20
	cpc r25,r21
	brlo .L249
	rjmp .L245
.L247:
	lds r24,old_dirty+4
	sbrc r24,0
	rjmp .L236
.L253:
	ldi r24,lo8(1)
	call card_read
	lds r28,work
	cpi r28,lo8(-2)
	brlo .L250
	cpi r28,lo8(-2)
	brne .L251
	sts old_dirty+6,__zero_reg__
	rjmp .L251
.L250:
	ldi r24,lo8(2)
	call card_read
	lds r29,work
	lds r16,work+1
	mov r24,r16
	call card_read
	ldi r17,0
	mov r18,r28
	ldi r19,0
	mov r19,r18
	clr r18
	lsl r19
	lds r24,back_buffer
	cpse r24,__zero_reg__
	rjmp .L278
	ldi r22,0
	ldi r23,0
	rjmp .L252
.L278:
	ldi r22,lo8(64)
	ldi r23,0
.L252:
	add r18,r29
	adc r19,__zero_reg__
	movw r28,r18
	add r28,r22
	adc r29,r23
	call bus_wait
	ldi r24,lo8(1)
	sts video_busy,r24
	movw r18,r16
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	movw r22,r28
	ldi r24,0
	call SpiRamWriteFrom
	sts video_busy,__zero_reg__
	rjmp .L253
.L251:
	call bus_wait
	lds r25,back_buffer
	cpse r25,__zero_reg__
	rjmp .L279
	ldi r24,0
	rjmp .L254
.L279:
	ldi r24,lo8(64)
.L254:
	sts video_xbyte,r24
	ldi r24,lo8(1)
	eor r24,r25
	sts back_buffer,r24
	rjmp .L236
.L245:
	lds r29,old_dirty+1
	cpi r18,lo8(1)
	brne .L255
	lds r24,wolf_net_state
	cpse r24,__zero_reg__
	rjmp .L256
	call clock_fields
	rjmp .L257
.L256:
	lds r24,wolf_net_frame
	lds r25,wolf_net_frame+1
.L257:
	movw r22,r24
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGamePlan
.L255:
	cpi r29,lo8(-1)
	brne .L258
	lds r24,wolf_players
	call show_stage
	rjmp .L236
.L258:
	cpi r29,lo8(-2)
	brne .L259
	lds r24,wolf_game+334
	tst r24
	brne .+2
	rjmp .L282
	lds r28,wolf_game+123
	subi r28,lo8(-(1))
	andi r28,lo8(3)
	lds r16,wolf_game+400
	lds r17,wolf_game+401
	lds r29,wolf_game+402
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameInit
	sts wolf_game+123,r28
	sts wolf_game+400,r16
	sts wolf_game+401,r17
	sts wolf_game+402,r29
.L304:
	ldi r24,lo8(1)
	rjmp .L306
.L259:
	cpi r29,lo8(-3)
	brne .L261
	lds r24,wolf_game+258
	cpi r24,lo8(5)
	brne .L262
	lds r24,wolf_game+334
	cpi r24,lo8(4)
	brsh .L280
	cpi r24,lo8(2)
	brsh .L281
	subi r24,lo8(-(21))
	rjmp .L306
.L280:
	ldi r24,lo8(24)
	rjmp .L306
.L281:
	ldi r24,lo8(23)
	rjmp .L306
.L262:
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameContinue
	lds r24,wolf_game+258
	subi r24,lo8(-(2))
	call show_card
	rjmp .L236
.L261:
	cpi r29,lo8(-4)
	brne .L264
	lds r24,wolf_game+258
	cpi r24,lo8(4)
	brne .L265
	lds r25,wolf_game+332
	tst r25
	breq .L282
.L265:
	subi r24,lo8(-(15))
	rjmp .L306
.L282:
	ldi r24,lo8(28)
	rjmp .L306
.L264:
	cpi r29,lo8(-5)
	brne .L267
	lds r24,wolf_game+264
	cpse r24,__zero_reg__
	rjmp .L285
	lds r24,wolf_game+90
	cpse r24,__zero_reg__
	rjmp .L284
	lds r24,wolf_game+258
	cpi r24,lo8(4)
	brsh .L285
.L284:
	ldi r24,lo8(30)
	rjmp .L306
.L285:
	ldi r24,lo8(31)
	rjmp .L306
.L267:
	cpi r29,lo8(-6)
	brne .L269
	mov r24,r28
	andi r24,lo8(5)
	breq .L270
	sbrc r28,1
	rjmp .L270
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameRetry
	lds r24,wolf_game+258
	subi r24,lo8(-(2))
	call show_card
	rjmp .L236
.L270:
	ldi r24,lo8(31)
	call show_card
	rjmp .L236
.L269:
	mov r24,r29
	call show_card
	rjmp .L236
.L238:
	andi r28,lo8(5)
	breq .L271
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameInit
	ldi r24,lo8(1)
	call show_card
	rjmp .L236
.L271:
	lds r24,old_dirty+4
	lds r25,old_dirty+4+1
	adiw r24,1
	sts old_dirty+4+1,r25
	sts old_dirty+4,r24
	cp r24,__zero_reg__
	sbci r25,5
	brsh .+2
	rjmp .L236
	ldi r24,lo8(37)
	call show_card
	rjmp .L236
.L237:
	lds r24,wolf_scene
	tst r24
	breq .L272
	lds r25,wolf_game+64
	ldi r24,lo8(-1)
	add r24,r25
	cpi r24,lo8(2)
	brsh .L272
	lds r24,wolf_game+500
	tst r24
	breq .L272
	cpi r25,lo8(1)
	brne .L273
	lds r24,wolf_game+90
	tst r24
	breq .L286
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameContinue
	lds r24,wolf_game+258
	subi r24,lo8(-(8))
.L306:
	call show_card
	rjmp .L236
.L273:
	lds r24,wolf_game+280
	cpse r24,__zero_reg__
	rjmp .L288
	lds r24,wolf_game+281
	cpse r24,__zero_reg__
	rjmp .L288
	ldi r24,lo8(27)
	rjmp .L306
.L286:
	ldi r24,lo8(14)
	rjmp .L306
.L288:
	ldi r24,lo8(26)
	rjmp .L306
.L272:
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L275
.L276:
	mov r20,r22
	movw r22,r18
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameSample
	lds r24,wolf_game+1408
	lds r25,wolf_game+1408+1
	sts wolf_ticks+1,r25
	sts wolf_ticks,r24
	rjmp .L236
.L275:
	lds r24,wolf_game+64
	cpse r24,__zero_reg__
	rjmp .L276
	lds r24,wolf_game+497
	cpse r24,__zero_reg__
	rjmp .L276
	sbrs r28,2
	rjmp .L277
	lds r24,wolf_game+8
	ldi r25,lo8(1)
	eor r25,r24
	sts wolf_game+8,r25
.L277:
	lds r25,wolf_game+8
	tst r25
	breq .L276
.L236:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size	play_sample, .-play_sample
	.section	.text.sample_step,"ax",@progbits
	.type	sample_step, @function
sample_step:
/* Most calls occur between raster rows with no new input or sound work.
 * Bypass the imported stack frame only when every producer is caught up.
 * Online polling always takes the full path. Scratch r24/r25 are call-clobbered. */
	lds r24,input_read
	lds r25,input_write
	cp r24,r25
	brne .Lsample_work
	lds r24,wolf_net_state
	tst r24
	brne .Lsample_work
	lds r24,wolf_audio_ready
	tst r24
	breq .Lsample_work
	ret
.Lsample_work:
	ldi r26,lo8(10)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 9) * 2)
1:
/* prologue: function */
/* frame size = 10 */
/* stack size = 19 */
.L__stack_usage = 19
	ldi r24,lo8(17)
	mov r15,r24
.L308:
	lds r25,input_read
	lds r24,input_write
	cp r25,r24
	brne .+2
	rjmp .L396
	lds r24,input_write
	sub r24,r25
	cpi r24,lo8(5)
	brlo .L309
	lds r24,input_write
	subi r24,lo8(-(-4))
	sts input_read,r24
	lds r24,wolf_lost_inputs
	subi r24,lo8(-(1))
	sts wolf_lost_inputs,r24
.L309:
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
	std Y+9,r17
	sts old_buttons,r24
	ldd r25,Y+7
	lds r24,old_buttons+1
	com r24
	mov r11,r24
	and r11,r25
	std Y+10,r11
	sts old_buttons+1,r25
	call title_screen
	mov r14,r24
	lds r24,wolf_scene
	tst r24
	breq .L310
.L312:
	movw r12,r28
	ldi r19,9
	add r12,r19
	adc r13,__zero_reg__
	ldi r16,0
	rjmp .L311
.L310:
	lds r24,old_dirty
	cpi r24,lo8(36)
	brne .L312
	sbrs r17,1
	rjmp .L313
	mov r24,r17
	andi r24,lo8(13)
	brne .L313
	call WolfInputNextSpeed
.L313:
	sbrs r11,1
	rjmp .L312
	mov r24,r11
	andi r24,lo8(13)
	brne .L312
	ldi r24,lo8(1)
	call WolfInputNextSpeed
	rjmp .L312
.L399:
	sbrc r25,6
	rjmp .L319
	cpse r14,__zero_reg__
	rjmp .L319
	lds r24,wolf_net_state
	cpse r24,__zero_reg__
	rjmp .L397
.L320:
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L323
	lds r24,old_dirty
	cpi r24,lo8(36)
	brne .L323
	andi r25,lo8(5)
	breq .L323
.L315:
	subi r16,lo8(-(1))
	cpi r16,lo8(2)
	breq .L398
.L311:
	movw r30,r12
	ld r25,Z+
	movw r12,r30
	mov r24,r25
	andi r24,lo8(72)
	breq .L315
	rjmp .L399
.L397:
	lds r24,network_started
	cpse r24,__zero_reg__
	rjmp .L320
.L319:
	lds r24,wolf_net_state
	cpse r24,__zero_reg__
	rjmp .L400
	sts wolf_net_port,r16
	sts network_started,__zero_reg__
	call clock_fields
	movw r18,r24
	mul r15,r18
	movw r24,r0
	mul r15,r19
	add r25,r0
	clr __zero_reg__
	call WolfNetStart
	tst r14
	brne .+2
	rjmp .L308
	ldi r24,lo8(33)
	call show_card
	rjmp .L308
.L400:
	call WolfNetStop
	sts wolf_game+1414,__zero_reg__
	lds r24,network_started
	cpse r24,__zero_reg__
	rjmp .L308
	rjmp .L395
.L323:
	mov r24,r16
	call WolfInputNextSpeed
	rjmp .L315
.L398:
	lds r24,wolf_net_state
	cpse r24,__zero_reg__
	rjmp .L308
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
	mov r16,r17
	or r16,r11
	mov r24,r16
	call debug_action
	cpse r24,__zero_reg__
	rjmp .L308
	tst r14
	breq .L325
	lds r24,old_dirty
	cpse r24,__zero_reg__
	rjmp .L326
	mov r24,r17
	andi r24,lo8(5)
	brne .L346
	ldi r24,lo8(2)
	rjmp .L327
.L346:
	ldi r24,lo8(1)
.L327:
	sts wolf_players,r24
	sbrs r16,1
	rjmp .L326
	mov r24,r16
	andi r24,lo8(5)
	brne .L326
	sbrc r17,1
	rjmp .L347
	ldi r24,lo8(2)
	rjmp .L328
.L347:
	ldi r24,lo8(1)
.L328:
	sts wolf_players,r24
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameInit
	ldi r24,lo8(36)
.L395:
	call show_card
	rjmp .L308
.L325:
	lds r24,wolf_game+64
	cpse r24,__zero_reg__
	rjmp .L326
	lds r24,wolf_players
	sbrc r24,0
	rjmp .L329
	andi r17,lo8(5)
	breq .L329
	lds r25,wolf_players
	ori r25,lo8(1)
	sts wolf_players,r25
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	andi r16,lo8(-5)
.L329:
	lds r24,wolf_players
	sbrc r24,1
	rjmp .L326
	mov r24,r11
	andi r24,lo8(5)
	breq .L326
	lds r24,wolf_players
	ori r24,lo8(2)
	sts wolf_players,r24
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	andi r16,lo8(-5)
.L326:
	lds r22,wolf_players
	mov r20,r16
	movw r24,r28
	adiw r24,1
	call play_sample
	rjmp .L308
.L396:
	lds r24,wolf_net_state
	cpi r24,lo8(6)
	brne .L333
	lds r24,wolf_scene
	cpse r24,__zero_reg__
	rjmp .L333
	lds r24,old_dirty
	cpi r24,lo8(33)
	brne .L333
	ldi r24,lo8(34)
	call show_card
.L333:
	lds r24,wolf_net_state
	tst r24
	brne .+2
	rjmp .L334
	lds r24,wolf_net_state
	cpi r24,lo8(6)
	brne .+2
	rjmp .L334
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
	rjmp .L334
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
	ldi r30,lo8(4)
	mul r18,r30
	add r24,r0
	adc r25,r1
	clr __zero_reg__
	call WolfNetStep
	tst r24
	breq .L334
	sts last_grant+1,r17
	sts last_grant,r16
	lds r24,network_started
	cpse r24,__zero_reg__
	rjmp .L338
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameInit
	ldi r24,lo8(3)
	sts wolf_players,r24
	ldi r24,lo8(36)
	call show_card
	ldi r24,lo8(1)
	sts network_started,r24
	sts net_buttons+1,__zero_reg__
	sts net_buttons,__zero_reg__
.L338:
	lds r25,wolf_inputs+2
	lds r17,net_buttons
	com r17
	mov r24,r17
	and r24,r25
	sts net_buttons,r25
	lds r25,wolf_inputs+6
	lds r17,net_buttons+1
	com r17
	and r17,r25
	or r17,r24
	sts net_buttons+1,r25
	mov r24,r17
	call debug_action
	cpse r24,__zero_reg__
	rjmp .L334
	mov r20,r17
	ldi r22,lo8(3)
	ldi r24,lo8(wolf_inputs)
	ldi r25,hi8(wolf_inputs)
	call play_sample
.L334:
	lds r18,wolf_game+64
	lds r25,wolf_game+1430
	lds r24,wolf_game+261
	cpi r18,lo8(2)
	brne .L339
.L342:
	ldi r19,lo8(-1)
	sts wolf_cursor_y,r19
	rjmp .L340
.L339:
	cpse r25,__zero_reg__
	rjmp .L341
	cpi r24,lo8(27)
	brsh .L342
	rjmp .L340
.L341:
	lds r19,wolf_game+1426
	cpi r19,lo8(27)
	brsh .L342
.L340:
	cpi r18,lo8(2)
	breq .L343
	tst r25
	breq .L344
	lds r24,wolf_game+1427
	cpi r24,lo8(27)
	brsh .L343
	rjmp .L345
.L344:
	cpi r24,lo8(27)
	brlo .L345
.L343:
	ldi r24,lo8(-1)
	sts wolf_cursor_y+1,r24
.L345:
	call WolfAudioPump
/* epilogue start */
	adiw r28,10
	ldi r30, lo8(9)
	jmp __epilogue_restores__ + ((18 - 9) * 2)
	.size	sample_step, .-sample_step
	.section	.text.compose,"ax",@progbits
	.type	compose, @function
compose:
	ldi r26,lo8(10)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 18) * 2)
1:
/* prologue: function */
/* frame size = 10 */
/* stack size = 28 */
.L__stack_usage = 28
	lds r24,wolf_scene
	tst r24
	brne .+2
	rjmp .L401
	lds r24,wolf_game+260
	ldi r18,lo8(64)
	mul r24,r18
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
	rjmp .L559
.L404:
	sts sprite_count,__zero_reg__
	lds r6,wolf_game+90
	tst r6
	brne .+2
	rjmp .L560
	lds r27,wolf_game+112
	std Y+1,r27
	lds r7,wolf_game+502
	lds r8,wolf_game+511
	mov r9,__zero_reg__
	lsl r8
	rol r9
	lsl r8
	rol r9
	mov r6,__zero_reg__
	ldi r24,lo8(34)
.L410:
	mov r10,r24
	mov r11,__zero_reg__
	lsl r10
	rol r11
	lsl r10
	rol r11
	ldi r30,lo8(wolf_game+512)
	ldi r31,hi8(wolf_game+512)
	ldi r26,lo8(wolf_game+640)
	mov r2,r26
	ldi r26,hi8(wolf_game+640)
	mov r3,r26
	ldi r27,lo8(wolf_game+576)
	mov r14,r27
	ldi r27,hi8(wolf_game+576)
	mov r15,r27
	ldi r26,0
	ldi r19,0
	ldi r18,0
	ldi r16,0
	ldi r17,lo8(-2)
	subi r16,lo8(wolf_game)
	sbci r17,hi8(wolf_game)
	ldi r24,lo8(1)
	ldd r22,Y+1
	eor r22,r24
	std Y+2,r22
	rjmp .L425
.L562:
	subi r24,-1
	sbc r25,__zero_reg__
	sbrc r25,7
	rjmp .L556
.L549:
	asr r25
	ror r24
	adiw r24,8
	movw r22,r24
	subi r22,1
	sbc r23,__zero_reg__
	cpi r22,79
	cpc r23,__zero_reg__
	brsh .L420
	movw r26,r2
	adiw r26,1
	ld r19,X
	andi r19,lo8(-2)
	mov r12,r19
	tst r7
	brne .+2
	rjmp .L490
	mov r26,r19
	ldi r27,0
	cp r26,r8
	cpc r27,r9
	brsh .+2
	rjmp .L491
	ldd r22,Y+2
.L421:
	cp r26,r10
	cpc r27,r11
	brlt .L422
	ldi r22,0
.L422:
	cpse r6,__zero_reg__
	rjmp .L423
	ldi r27,lo8(-128)
	mul r22,r27
	movw r22,r0
	clr __zero_reg__
.L424:
	mov r26,r18
	ldi r27,0
	movw r4,r26
	lsl r4
	rol r5
	lsl r4
	rol r5
	movw r26,r4
	subi r26,lo8(-(sprites))
	sbci r27,hi8(-(sprites))
	movw r4,r26
	movw r26,r2
	ld r25,X
	lsr r25
	movw r26,r4
	st X,r25
	adiw r26,1
	st X,r24
	sbiw r26,1
	ldi r19,lo8(1)
	add r19,r18
	lsr r12
	or r22,r12
	mov r21,r20
	clr r20
	lsl r21
	or r22,r20
	or r23,r21
	adiw r26,2+1
	st X,r23
	st -X,r22
	sbiw r26,2
	mov r18,r19
	ldi r26,lo8(1)
.L420:
	ldi r27,2
	add r2,r27
	adc r3,__zero_reg__
	cp r14,r30
	cpc r15,r31
	breq .L561
.L425:
	movw r20,r16
	add r20,r30
	adc r21,r31
	ld r24,Z+
	ldi r25,0
	cpi r24,lo8(-16)
	brlo .+2
	rjmp .L562
.L556:
	adiw r24,1
	rjmp .L549
.L483:
	lds r30,back_buffer
	ldi r31,0
	subi r30,lo8(-(old_camera))
	sbci r31,hi8(-(old_camera))
	st Z,r13
	call hud
.L401:
/* epilogue start */
	adiw r28,10
	ldi r30, lo8(18)
	jmp __epilogue_restores__ + ((18 - 18) * 2)
.L560:
	lds r25,wolf_game+258
	lds r19,wolf_game+112
	std Y+1,r19
	lds r7,wolf_game+502
	lds r8,wolf_game+511
	mov r9,__zero_reg__
	lsl r8
	rol r9
	lsl r8
	rol r9
	cpse r25,__zero_reg__
	rjmp .L563
	ldi r24,lo8(37)
	rjmp .L410
.L423:
	tst r7
	breq .L494
	cp r26,r8
	cpc r27,r9
	brlo .L494
	ldi r19,lo8(-128)
	mul r22,r19
	movw r22,r0
	clr __zero_reg__
	rjmp .L424
.L490:
	ldd r22,Y+1
	mov r26,r19
	ldi r27,0
	rjmp .L421
.L494:
	ldi r22,0
	ldi r23,lo8(1)
	rjmp .L424
.L491:
	ldd r22,Y+1
	rjmp .L421
.L561:
	cpse r26,__zero_reg__
	rjmp .L564
.L426:
	cpi r18,lo8(2)
	brsh .+2
	rjmp .L427
	ldi r17,lo8(2)
	ldi r30,lo8(1)
	std Y+2,r30
.L428:
	ldd r4,Y+2
	mov r30,r4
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
	ld r5,X
	sbiw r26,1
	std Y+1,r5
	adiw r26,2
	ld r22,X+
	ld r23,X
	sbiw r26,2+1
	tst r4
	brne .+2
	rjmp .L429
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
	cp r5,r19
	brsh .L430
	mov r19,r4
	rjmp .L431
.L566:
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
	ldd r21,Y+1
	cp r21,r20
	brsh .L565
	movw r20,r30
	lsl r20
	rol r21
	lsl r20
	rol r21
.L431:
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
	brne .L566
	ldi r20,0
	ldi r21,0
.L430:
	movw r30,r20
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	st Z,r16
	ldd r24,Y+1
	std Z+1,r24
	std Z+3,r23
	std Z+2,r22
	cp r17,r18
	brsh .L427
.L432:
	subi r17,lo8(-(1))
	ldd r31,Y+2
	subi r31,lo8(-(1))
	std Y+2,r31
	rjmp .L428
.L565:
	movw r20,r30
	lsl r20
	rol r21
	lsl r20
	rol r21
	rjmp .L430
.L427:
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
	movw r26,r22
	subi r26,lo8(-(old_dirty))
	sbci r27,hi8(-(old_dirty))
	movw r6,r26
	ldi r30,lo8(8)
	ldi r31,0
	std Y+10,r31
	std Y+9,r30
	std Y+1,__zero_reg__
	std Y+2,__zero_reg__
	clr r12
	dec r12
	ldi r19,lo8(-1)
	ldi r17,0
	mov r14,__zero_reg__
	movw r20,r24
	andi r20,3
	clr r21
	std Y+4,r21
	std Y+3,r20
	movw r22,r4
	subi r22,-15
	sbci r23,-1
	std Y+6,r23
	std Y+5,r22
	clr r24
	clr r25
	sub r24,r4
	sbc r25,r5
	std Y+8,r25
	std Y+7,r24
.L433:
	ldd r15,Y+9
	cp r14,r18
	brsh .L552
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
	ldd r26,Y+9
	ldd r27,Y+10
	cp r24,r26
	cpc r25,r27
	brlt .L528
	rjmp .L552
.L567:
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
	ldd r26,Y+9
	ldd r27,Y+10
	cp r24,r26
	cpc r25,r27
	brge .L552
.L528:
	inc r14
	cp r14,r18
	brlo .L567
	cp r17,r18
	brsh .L435
.L568:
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
	brlo .L435
	subi r17,lo8(-(1))
.L552:
	cp r17,r18
	brlo .L568
.L435:
	cp r14,r19
	brne .+2
	rjmp .L569
.L440:
	sts row_count,__zero_reg__
	cp r14,r17
	brlo .+2
	rjmp .L442
	mov r22,r14
	mov r12,__zero_reg__
	ldi r16,0
	ldi r24,0
.L448:
	cpi r24,lo8(8)
	brne .+2
	rjmp .L570
	ldi r16,lo8(1)
	add r16,r24
	tst r24
	brne .+2
	rjmp .L498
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
.L445:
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
	brlo .L447
	rjmp .L446
.L571:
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
	brsh .L446
.L447:
	st X,r25
	subi r24,lo8(-(-1))
	brne .L571
	ldi r26,lo8(row_sprites)
	ldi r27,hi8(row_sprites)
.L446:
	st X,r22
.L444:
	subi r22,lo8(-(1))
	mov r24,r23
	cpse r22,r17
	rjmp .L448
	cpse r12,__zero_reg__
	rjmp .L572
.L449:
	tst r23
	brne .+2
	rjmp .L450
	ldi r26,lo8(row_sprites)
	ldi r27,hi8(row_sprites)
	subi r23,lo8(-(-1))
	mov r24,r23
	ldi r25,0
	subi r24,lo8(-(row_sprites+1))
	sbci r25,hi8(-(row_sprites+1))
	mov r10,__zero_reg__
	mov r11,__zero_reg__
.L452:
	ld r30,X+
	ldi r31,0
	lsl r30
	rol r31
	lsl r30
	rol r31
	subi r30,lo8(-(sprites))
	sbci r31,hi8(-(sprites))
	ld r20,Z
	mov r30,r20
	lsr r30
	lsr r30
	lsr r30
	ldi r31,0
	lsl r30
	rol r31
	subi r30,lo8(-(sprite_bits))
	sbci r31,hi8(-(sprite_bits))
/* #APP */
 ;  513 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/main.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
	andi r20,lo8(7)
	cpi r20,lo8(5)
	brlo .L451
	movw r20,r18
	lsl r20
	rol r21
	or r18,r20
	or r19,r21
.L451:
	or r10,r18
	or r11,r19
	cp r24,r26
	cpc r25,r27
	brne .L452
	mov r12,r17
.L441:
	lds r25,fx_radius
	tst r25
	brne .+2
	rjmp .L502
.L486:
	lds r24,fx_y
	mov r18,r24
	ldi r19,0
	mov r24,r25
	ldi r25,0
	movw r20,r18
	sub r20,r24
	sbc r21,r25
	ldd r30,Y+9
	ldd r31,Y+10
	cp r30,r20
	cpc r31,r21
	brge .+2
	rjmp .L502
	add r24,r18
	adc r25,r19
	cp r24,r30
	cpc r25,r31
	brge .+2
	rjmp .L502
.L487:
	lds r24,fx_mask
	lds r25,fx_mask+1
	std Y+1,r10
	std Y+2,r11
	or r10,r24
	or r11,r25
	cp r10,__zero_reg__
	cpc r11,__zero_reg__
	brne .+2
	rjmp .L454
.L577:
	movw r26,r6
	ld r8,X+
	ld r9,X
.L455:
	ldd r18,Y+3
	ldd r19,Y+4
	movw r24,r10
	or r18,r19
	breq .L457
	lsr r25
	ror r24
	and r24,r10
	and r25,r11
.L457:
	ldd r20,Y+5
	ldd r21,Y+6
	cpi r20,31
	cpc r21,__zero_reg__
	brlo .+2
	rjmp .L504
	cp __zero_reg__,r4
	cpc __zero_reg__,r5
	brlt .+2
	rjmp .L459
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
.L458:
	and r8,r24
	and r9,r25
	cp r8,__zero_reg__
	cpc r9,__zero_reg__
	breq .L469
	mov r3,__zero_reg__
.L468:
	cpse r8,__zero_reg__
	rjmp .L554
	mov r8,r9
	clr r9
	ldi r27,lo8(8)
	add r3,r27
	rjmp .L554
.L466:
	lsr r9
	ror r8
	inc r3
.L554:
	sbrs r8,0
	rjmp .L466
	mov r2,r3
	lsl r2
	lsl r2
	ldi r16,0
.L467:
	lsr r9
	ror r8
	inc r3
	subi r16,lo8(-(4))
	sbrc r8,0
	rjmp .L467
	lds r30,back_buffer
	ldi r31,0
	subi r30,lo8(-(old_camera))
	sbci r31,hi8(-(old_camera))
	mov r18,r16
	mov r20,r2
	ld r22,Z
	mov r24,r15
	call WolfBackground
	lds r24,back_buffer
	mov r30,r24
	ldi r31,0
	subi r30,lo8(-(old_camera))
	sbci r31,hi8(-(old_camera))
	mov r18,r2
	ld r20,Z
	mov r22,r15
	call WolfWorldWrite
	cp r8,__zero_reg__
	cpc r9,__zero_reg__
	brne .L468
.L469:
	movw r26,r6
	st X+,r10
	st X,r11
	cp r10,__zero_reg__
	cpc r11,__zero_reg__
	brne .+2
	rjmp .L463
	mov r3,__zero_reg__
.L481:
	cpse r10,__zero_reg__
	rjmp .L555
	mov r10,r11
	clr r11
	ldi r30,lo8(8)
	add r3,r30
	rjmp .L555
.L474:
	lsr r11
	ror r10
	inc r3
.L555:
	sbrs r10,0
	rjmp .L474
	mov r20,r3
	lsl r20
	lsl r20
	sts span_left,r20
	ldi r24,0
	rjmp .L475
.L505:
	mov r24,r16
.L475:
	lsr r11
	ror r10
	inc r3
	ldi r16,lo8(4)
	add r16,r24
	sbrc r10,0
	rjmp .L505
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
	breq .L477
	lds r24,fx_y
	ldd r18,Y+9
	ldd r19,Y+10
	sub r18,r24
	sbc r19,__zero_reg__
	movw r24,r18
	sbrc r19,7
	rjmp .L573
.L478:
	mov r9,__zero_reg__
	cp r8,r24
	cpc r9,r25
	brlt .L477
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
	rjmp .L574
	ldi r19,-128
	cp r8,r19
	cpc r9,__zero_reg__
	brsh .+2
	rjmp .L575
.L477:
	lds r18,span_left
	mov r20,r13
	mov r22,r15
	lds r24,back_buffer
	call WolfWorldWrite
	cp r10,__zero_reg__
	cpc r11,__zero_reg__
	breq .+2
	rjmp .L481
.L463:
	call sample_step
	lds r24,wolf_net_state
	cpse r24,__zero_reg__
	rjmp .L576
.L471:
	lds r24,schedule_reset
	cpse r24,__zero_reg__
	rjmp .L401
.L456:
	ldi r21,2
	add r6,r21
	adc r7,__zero_reg__
	ldd r22,Y+9
	ldd r23,Y+10
	subi r22,-1
	sbci r23,-1
	std Y+10,r23
	std Y+9,r22
	cpi r22,80
	cpc r23,__zero_reg__
	brne .+2
	rjmp .L483
	lds r18,sprite_count
	mov r19,r14
	rjmp .L433
.L570:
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
	rjmp .L444
	ldi r26,lo8(7)
	ldi r27,0
	ldi r30,lo8(6)
	ldi r31,0
	ldi r24,lo8(7)
	rjmp .L445
.L502:
	std Y+1,r10
	std Y+2,r11
	cp r10,__zero_reg__
	cpc r11,__zero_reg__
	breq .+2
	rjmp .L577
.L454:
	movw r30,r6
	ld r8,Z
	ldd r9,Z+1
	cp r8,__zero_reg__
	cpc r9,__zero_reg__
	breq .L456
	mov r10,__zero_reg__
	mov r11,__zero_reg__
	rjmp .L455
.L573:
	neg r25
	neg r24
	sbc r25,__zero_reg__
	rjmp .L478
.L574:
	call pixel.constprop.6
	ldi r19,-128
	cp r8,r19
	cpc r9,__zero_reg__
	brlo .+2
	rjmp .L477
.L575:
	mov r24,r8
	call pixel.constprop.6
	rjmp .L477
.L504:
	ldi r24,lo8(-1)
	ldi r25,lo8(-1)
	rjmp .L458
.L498:
	clr r12
	inc r12
	ldi r16,lo8(1)
	ldi r23,lo8(1)
	ldi r26,lo8(row_sprites)
	ldi r27,hi8(row_sprites)
	rjmp .L446
.L569:
	cpse r17,r12
	rjmp .L440
	ldd r10,Y+1
	ldd r11,Y+2
	rjmp .L441
.L576:
	call clock_fields
	ldi r18,lo8(17)
	movw r20,r24
	mul r18,r20
	movw r24,r0
	mul r18,r21
	add r25,r0
	clr __zero_reg__
	call WolfNetPoll
	rjmp .L471
.L459:
	cp r4,__zero_reg__
	cpc r5,__zero_reg__
	brne .L578
.L553:
	com r24
	com r25
	rjmp .L458
.L442:
	lds r25,fx_radius
	cpse r25,__zero_reg__
	rjmp .L507
.L506:
	mov r12,r17
	std Y+1,__zero_reg__
	std Y+2,__zero_reg__
	rjmp .L454
.L507:
	mov r12,r17
	mov r10,__zero_reg__
	mov r11,__zero_reg__
	rjmp .L486
.L578:
	ldd r0,Y+7
	rjmp 2f
	1:
	lsl r24
	rol r25
	2:
	dec r0
	brpl 1b
	rjmp .L553
.L429:
	sts sprites,r16
	ldd r30,Y+1
	sts sprites+1,r30
	sts sprites+2+1,r23
	sts sprites+2,r22
	rjmp .L432
.L559:
	lds r24,wolf_game+64
	cpse r24,__zero_reg__
	rjmp .L404
	lds r24,wolf_game+1431
	tst r24
	brne .+2
	rjmp .L404
	lds r25,wolf_game+1432
	cpi r25,lo8(2)
	brsh .+2
	rjmp .L404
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
	rjmp .L579
	bst r24,2
	clr r24
	bld r24,0
	subi r24,lo8(-(3))
.L406:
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
	brlt .L407
	ldi r24,lo8(127)
	ldi r25,0
.L407:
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
 ;  68 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/main.c" 1
	lpm r20, Z+
	lpm r21, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r24,r18
	sbrs r19,7
	rjmp .L408
	ldi r24,0
	ldi r25,0
.L408:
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
 ;  68 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/main.c" 1
	lpm r24, Z+
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	eor r24,r20
	eor r25,r21
	sts fx_mask+1,r25
	sts fx_mask,r24
	rjmp .L404
.L563:
	cpi r25,lo8(3)
	brsh .+2
	rjmp .L411
	cpi r25,lo8(3)
	breq .L412
	cpi r25,lo8(6)
	breq .L412
	lds r18,wolf_game+505
	lds r19,wolf_game+505+1
	ldi r24,lo8(16)
.L414:
	cpi r25,lo8(5)
	breq .+2
	rjmp .L410
	subi r19,-120
	clr r6
	inc r6
	cpi r18,1
	sbci r19,20
	brsh .+2
	rjmp .L410
	mov r6,__zero_reg__
	rjmp .L410
.L579:
	lsr r24
	lsr r24
	lsr r24
	lsl r24
	subi r24,lo8(-(6))
	rjmp .L406
.L450:
	lds r18,fx_radius
	tst r18
	brne .+2
	rjmp .L506
	lds r24,fx_y
	ldi r25,0
	ldi r19,0
	movw r20,r24
	sub r20,r18
	sbc r21,r19
	ldd r22,Y+9
	ldd r23,Y+10
	cp r22,r20
	cpc r23,r21
	brge .+2
	rjmp .L506
	add r24,r18
	adc r25,r19
	ldd r26,Y+9
	ldd r27,Y+10
	cp r24,r26
	cpc r25,r27
	brge .+2
	rjmp .L506
	mov r12,r17
	mov r10,__zero_reg__
	mov r11,__zero_reg__
	rjmp .L487
.L572:
	sts row_count,r16
	rjmp .L449
.L564:
	sts sprite_count,r19
	rjmp .L426
.L412:
	lds r18,wolf_game+505
	lds r19,wolf_game+505+1
	ldi r24,lo8(34)
	rjmp .L414
.L411:
	lds r18,wolf_game+505
	lds r19,wolf_game+505+1
	cpi r25,lo8(1)
	brne .L489
	subi r19,112
	clr r6
	inc r6
	cpi r18,1
	sbci r19,21
	brlo .L415
	mov r6,__zero_reg__
.L415:
	ldi r24,lo8(36)
	rjmp .L410
.L489:
	ldi r24,lo8(36)
	rjmp .L414
	.size	compose, .-compose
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
	brne .L595
	call SpiRamInit
	tst r24
	breq .L596
	ldi r22,lo8(__c.2641)
	ldi r23,hi8(__c.2641)
	ldi r24,lo8(work)
	ldi r25,hi8(work)
	call strcpy_P
	ldi r24,lo8(work)
	ldi r25,hi8(work)
	call pf_open_root_sfn
	or r24,r25
	brne .L597
	lds r24,filesystem+26
	lds r25,filesystem+26+1
	lds r26,filesystem+26+2
	lds r27,filesystem+26+3
	cp r24,__zero_reg__
	sbci r25,-18
	sbci r26,10
	cpc r27,__zero_reg__
	brne .L598
	ldi r22,0
	ldi r23,0
	movw r24,r22
	call load_picture
	cpse r24,__zero_reg__
	rjmp .L581
	call load_audio
	cpse r24,__zero_reg__
	rjmp .L581
	ldi r24,lo8(33)
	call WolfAudioMusic
	sts video_bank,__zero_reg__
	sts video_high,__zero_reg__
	sts video_row_base,__zero_reg__
	ldi r24,lo8(-88)
	sts video_row_limit,r24
	sts video_xbyte,__zero_reg__
	ldi r24,lo8(1)
	sts video_ready,r24
	ldi r24,0
	rjmp .L581
.L595:
	ldi r24,lo8(1)
	rjmp .L581
.L596:
	ldi r24,lo8(2)
	rjmp .L581
.L597:
	ldi r24,lo8(3)
	rjmp .L581
.L598:
	ldi r24,lo8(4)
.L581:
	sts wolf_error,r24
	lds r24,wolf_error
	cpse r24,__zero_reg__
.L614:
	rjmp .L614
.L582:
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
.L593:
	call sample_step
	call net_poll
	lds r24,schedule_reset
	tst r24
	breq .L584
	call clock_fields
	movw r28,r24
	sts schedule_reset,__zero_reg__
.L584:
	call compose
.L585:
	call clock_fields
	sub r24,r28
	sbc r25,r29
	sbiw r24,2
	brsh .L587
	call sample_step
	call net_poll
	rjmp .L585
.L615:
	lds r24,sync_pulse
	cpi r24,lo8(37)
	brlo .L588
	lds r24,sync_pulse
	cpi r24,lo8(-49)
	brsh .L588
	call sample_step
	call net_poll
.L587:
	lds r24,sync_phase
	cpse r24,__zero_reg__
	rjmp .L615
.L588:
	call clock_fields
	movw r18,r24
	sub r18,r28
	sbc r19,r29
	cpi r18,3
	cpc r19,__zero_reg__
	brsh .L590
	cpi r18,2
	cpc r19,__zero_reg__
	brne .L591
	lds r24,sync_phase
	tst r24
	breq .L591
	lds r24,sync_pulse
	cpi r24,lo8(-49)
	brsh .L591
.L590:
	lds r24,wolf_late_draws
	lds r25,wolf_late_draws+1
	adiw r24,1
	sts wolf_late_draws+1,r25
	sts wolf_late_draws,r24
.L591:
	lds r24,wolf_scene
	tst r24
	breq .L592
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
.L592:
	lds r24,wolf_presented
	lds r25,wolf_presented+1
	adiw r24,1
	sts wolf_presented+1,r25
	sts wolf_presented,r24
	adiw r28,2
	cpi r18,3
	cpc r19,__zero_reg__
	brsh .+2
	rjmp .L593
	call clock_fields
	movw r28,r24
	rjmp .L593
	.size	main, .-main
	.section	.progmem.data.__c.2820,"a",@progbits
	.type	__c.2820, @object
	.size	__c.2820, 22
__c.2820:
	.string	"START OR FIRE TO PLAY"
	.section	.progmem.data.names.2807,"a",@progbits
	.type	names.2807, @object
	.size	names.2807, 60
names.2807:
	.ascii	"EXTRA SLOW"
	.string	"SLOWEST"
	.zero	2
	.string	"SLOWER"
	.zero	3
	.string	"MEDIUM"
	.zero	3
	.string	"FASTER"
	.zero	3
	.string	"FASTEST"
	.zero	2
	.section	.progmem.data.__c.2815,"a",@progbits
	.type	__c.2815, @object
	.size	__c.2815, 3
__c.2815:
	.string	"P1"
	.section	.progmem.data.__c.2813,"a",@progbits
	.type	__c.2813, @object
	.size	__c.2813, 3
__c.2813:
	.string	"P2"
	.section	.progmem.data.__c.2841,"a",@progbits
	.type	__c.2841, @object
	.size	__c.2841, 7
__c.2841:
	.string	"PAUSED"
	.section	.progmem.data.__c.2839,"a",@progbits
	.type	__c.2839, @object
	.size	__c.2839, 5
__c.2839:
	.string	"NETW"
	.section	.progmem.data.__c.2837,"a",@progbits
	.type	__c.2837, @object
	.size	__c.2837, 5
__c.2837:
	.string	"NETE"
	.section	.progmem.data.__c.2835,"a",@progbits
	.type	__c.2835, @object
	.size	__c.2835, 5
__c.2835:
	.string	"NETP"
	.section	.progmem.data.__c.2833,"a",@progbits
	.type	__c.2833, @object
	.size	__c.2833, 3
__c.2833:
	.string	"R0"
	.section	.progmem.data.__c.2831,"a",@progbits
	.type	__c.2831, @object
	.size	__c.2831, 3
__c.2831:
	.string	"P2"
	.section	.progmem.data.__c.2829,"a",@progbits
	.type	__c.2829, @object
	.size	__c.2829, 3
__c.2829:
	.string	"M0"
	.section	.progmem.data.__c.2827,"a",@progbits
	.type	__c.2827, @object
	.size	__c.2827, 3
__c.2827:
	.string	"P1"
	.section	.progmem.data.__c.2641,"a",@progbits
	.type	__c.2641, @object
	.size	__c.2641, 12
__c.2641:
	.string	"OPWOLF  UZE"
	.section	.progmem.data.sprite_bits,"a",@progbits
	.type	sprite_bits, @object
	.size	sprite_bits, 32
sprite_bits:
	.word	1
	.word	2
	.word	4
	.word	8
	.word	16
	.word	32
	.word	64
	.word	128
	.word	256
	.word	512
	.word	1024
	.word	2048
	.word	4096
	.word	8192
	.word	16384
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
