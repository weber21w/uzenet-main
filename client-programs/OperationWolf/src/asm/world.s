/* Initial assembly control-code import from src/game.c.
 * Kept as assembly in the cartridge; C remains the host behavior reference.
 * tools/import_reference_asm.py is a manual development utility, not a build step. */
	.file	"game.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.section	.text.swap_grenade,"ax",@progbits
	.type	swap_grenade, @function
swap_grenade:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r26,lo8(wolf_game+1431)
	ldi r27,hi8(wolf_game+1431)
	ldi r24,lo8(26)
	ldi r25,lo8(-63)
.L3:
	ldi r18,lo8(-26)
	add r18,r24
	movw r30,r24
	cpi r18,lo8(5)
	brlo .L2
	adiw r30,36
.L2:
	subi r30,lo8(-(wolf_game+16384))
	sbci r31,hi8(-(wolf_game+16384))
	ld r18,Z
	ld r19,X
	st Z,r19
	st X+,r18
	adiw r24,1
	cpi r24,33
	ldi r18,-63
	cpc r25,r18
	brne .L3
/* epilogue start */
	ret
	.size	swap_grenade, .-swap_grenade
	.section	.text.stage_entry,"ax",@progbits
	.type	stage_entry, @function
stage_entry:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24
	ldi r24,lo8(4)
	sts wolf_game+83,r24
	ldi r24,lo8(5)
	sts wolf_game+84,r24
	sts wolf_game+508,__zero_reg__
	mov r18,r22
	ldi r19,0
	ldi r20,0
	ldi r21,lo8(24)
	mul r18,r20
	movw r24,r0
	mul r18,r21
	add r25,r0
	mul r19,r20
	add r25,r0
	clr r1
	subi r25,-64
	sts wolf_game+509,r25
	cpi r22,lo8(5)
	brlo .L8
	ldi r24,lo8(6)
	sts wolf_game+83,r24
	ldi r24,lo8(7)
	sts wolf_game+84,r24
	cpi r22,lo8(5)
	brne .L13
	ldi r24,lo8(64)
	rjmp .L9
.L13:
	ldi r24,lo8(88)
.L9:
	sts wolf_game+509,r24
.L8:
	ldi r20,lo8(19)
	mul r20,r18
	movw r24,r0
	mul r20,r19
	add r25,r0
	clr __zero_reg__
	movw r30,r24
	subi r30,lo8(-(stage_info))
	sbci r31,hi8(-(stage_info))
/* #APP */
 ;  200 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	sts wolf_game+368,r30
	movw r30,r24
	subi r30,lo8(-(stage_info+1))
	sbci r31,hi8(-(stage_info+1))
/* #APP */
 ;  200 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	sts wolf_game+370,r30
	movw r30,r24
	subi r30,lo8(-(stage_info+2))
	sbci r31,hi8(-(stage_info+2))
/* #APP */
 ;  200 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	sts wolf_game+372,r30
	ldi r26,lo8(wolf_game+1056)
	ldi r27,hi8(wolf_game+1056)
	ldi r24,lo8(19)
	mul r22,r24
	movw r22,r0
	clr __zero_reg__
	ldi r24,0
	ldi r25,0
	subi r22,-3
	sbci r23,-1
.L10:
	movw r30,r22
	add r30,r24
	adc r31,r25
	subi r30,lo8(-(stage_info))
	sbci r31,hi8(-(stage_info))
/* #APP */
 ;  201 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	st X+,r30
	adiw r24,1
	cpi r24,16
	cpc r25,__zero_reg__
	brne .L10
	ldi r30,lo8(stage_sprite_palette)
	ldi r31,hi8(stage_sprite_palette)
	ldi r26,lo8(wolf_game+1072)
	ldi r27,hi8(wolf_game+1072)
.L11:
/* #APP */
 ;  202 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	st X+,r24
	adiw r30,1
	ldi r24,hi8(wolf_game+1088)
	cpi r26,lo8(wolf_game+1088)
	cpc r27,r24
	brne .L11
	sts wolf_game+417,__zero_reg__
	sts wolf_game+327,__zero_reg__
	sts wolf_game+128,__zero_reg__
	sts wolf_game+1024,__zero_reg__
	sts wolf_game+64,__zero_reg__
	sts wolf_game+8,__zero_reg__
	sts wolf_game+6,__zero_reg__
	sts wolf_game+502,__zero_reg__
	sts wolf_game+501,__zero_reg__
	sts wolf_game+510,__zero_reg__
	sts wolf_game+500,__zero_reg__
	sts wolf_game+497,__zero_reg__
	sts wolf_game+496,__zero_reg__
	ldi r20,lo8(64)
	ldi r21,0
	ldi r22,lo8(-64)
	ldi r23,0
	ldi r24,lo8(wolf_game+512)
	ldi r25,hi8(wolf_game+512)
	call memset
	ldi r24,lo8(-128)
	ldi r30,lo8(wolf_game+640)
	ldi r31,hi8(wolf_game+640)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	sts wolf_game+17,__zero_reg__
	movw r30,r28
	subi r30,111
	sbci r31,-6
	st Z,__zero_reg__
	sbiw r30,12
	st Z,__zero_reg__
	subi r28,122
	sbci r29,-6
	st Y,__zero_reg__
	lds r24,wolf_game+258
	cpi r24,lo8(4)
	brne .L7
	sts wolf_game+332,__zero_reg__
	sts wolf_game+335,__zero_reg__
	sts wolf_game+331,__zero_reg__
.L7:
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	stage_entry, .-stage_entry
	.section	.text.weapon_event,"ax",@progbits
	.type	weapon_event, @function
weapon_event:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,wolf_game+417
	cpse r24,__zero_reg__
	rjmp .L17
	ldi r24,lo8(1)
	sts wolf_game+417,r24
	ldi r24,lo8(72)
	sts wolf_game+420,r24
	sts wolf_game+418,r24
	ldi r24,lo8(120)
	sts wolf_game+421,r24
	sts wolf_game+419,r24
	lds r24,wolf_game+422
	sts wolf_game+423,r24
	sts wolf_game+433,__zero_reg__
	ret
.L17:
	lds r24,wolf_game+433
	subi r24,lo8(-(1))
	sts wolf_game+433,r24
	lds r25,wolf_game+428
	cp r25,r24
	brsh .L19
	sts wolf_game+433,__zero_reg__
	lds r24,wolf_game+423
	lds r25,wolf_game+422
	subi r24,lo8(-(-16))
	cp r24,r25
	brsh .L20
	mov r24,r25
.L20:
	sts wolf_game+423,r24
.L19:
	lds r24,wolf_game+418
	sts wolf_game+273,r24
	lds r24,wolf_game+419
	sts wolf_game+274,r24
	lds r24,wolf_game+435
	tst r24
	breq .L21
	lds r24,wolf_game+434
	subi r24,lo8(-(1))
	cpi r24,lo8(60)
	brsh .L22
	sts wolf_game+434,r24
	rjmp .L21
.L22:
	sts wolf_game+434,__zero_reg__
	lds r24,wolf_game+278
	cpi r24,lo8(5)
	brlo .+2
	rjmp .L24
	subi r24,lo8(-(1))
	sts wolf_game+278,r24
	ldi r24,lo8(1)
	sts wolf_game+297,r24
	rjmp .L24
.L21:
	lds r24,wolf_game+432
	tst r24
	breq .L25
	subi r24,lo8(-(-1))
	sts wolf_game+432,r24
.L25:
	lds r24,wolf_game+64
	cpse r24,__zero_reg__
	rjmp .L24
	lds r24,wolf_game+6
	sbrs r24,5
	rjmp .L27
	lds r24,wolf_game+432
	cpse r24,__zero_reg__
	rjmp .L27
	lds r24,wolf_game+424
	cpse r24,__zero_reg__
	rjmp .L28
	lds r24,wolf_game+278
	tst r24
	breq .L29
	mov r25,r24
	andi r25,lo8(15)
	brne .L40
	ldi r25,lo8(7)
	rjmp .L30
.L40:
	ldi r25,lo8(1)
.L30:
	sub r24,r25
	rjmp .L59
.L29:
	lds r24,wolf_game+280
	tst r24
	breq .L31
	subi r24,lo8(-(-1))
	sts wolf_game+280,r24
	ldi r24,lo8(32)
.L59:
	sts wolf_game+278,r24
	rjmp .L28
.L31:
	ldi r24,lo8(1)
	sts wolf_game+435,r24
	rjmp .L24
.L60:
	cp r18,r30
	cpc r19,r31
	breq .L34
.L35:
	ld r25,-Z
	ldi r24,lo8(1)
	add r24,r25
	mov r20,r24
	andi r20,lo8(15)
	cpi r20,lo8(10)
	brlo .L32
	ldi r24,lo8(7)
	add r24,r25
.L32:
	cpi r24,lo8(-96)
	brlo .+2
	rjmp .L41
	mov r25,r24
.L33:
	st Z,r25
	cpi r24,lo8(-96)
	brsh .L60
.L34:
	lds r24,wolf_game+424
	cpse r24,__zero_reg__
	rjmp .L42
	ldi r24,lo8(11)
.L36:
	sts wolf_game+432,r24
.L27:
	lds r24,wolf_game+137
	sbrs r24,2
	rjmp .L24
	lds r24,wolf_game+281
	tst r24
	breq .L24
	subi r24,lo8(-(-1))
	sts wolf_game+281,r24
	ldi r24,lo8(1)
	sts wolf_game+282,r24
	sts wolf_game+436,r24
	sts wolf_game+272,r24
	sts wolf_game+297,r24
	sts wolf_game+283,__zero_reg__
	ldi r24,lo8(17)
	sts wolf_game+267,r24
	sts wolf_game+266,r24
	ldi r24,lo8(12)
	call WolfSceneryShot
.L24:
	lds r24,wolf_game+424
	tst r24
	breq .L16
	lds r24,wolf_game+425
	subi r24,lo8(-(1))
	cpi r24,lo8(50)
	brsh .L38
	sts wolf_game+425,r24
	ret
.L38:
	sts wolf_game+425,__zero_reg__
	ldi r24,lo8(1)
	sts wolf_game+427,r24
	lds r24,wolf_game+426
	subi r24,lo8(-(-1))
	sts wolf_game+426,r24
	cpi r24,lo8(-1)
	brne .L16
	sts wolf_game+424,__zero_reg__
	ret
.L28:
	clr r24
	call WolfSceneryShot
	ldi r24,lo8(1)
	sts wolf_game+297,r24
	ldi r25,lo8(16)
	sts wolf_game+267,r25
	sts wolf_game+266,r25
	sts wolf_game+272,r24
	ldi r30,lo8(wolf_game+387)
	ldi r31,hi8(wolf_game+387)
	ldi r18,lo8(wolf_game+384)
	ldi r19,hi8(wolf_game+384)
	rjmp .L35
.L41:
	ldi r25,0
	rjmp .L33
.L42:
	ldi r24,lo8(10)
	rjmp .L36
.L16:
	ret
	.size	weapon_event, .-weapon_event
	.section	.text.swap_weapon,"ax",@progbits
	.type	swap_weapon, @function
swap_weapon:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r18,lo8(weapon_address)
	ldi r19,hi8(weapon_address)
	ldi r26,lo8(wolf_game+1415)
	ldi r27,hi8(wolf_game+1415)
.L62:
	movw r30,r18
/* #APP */
 ;  146 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r24, Z+
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r24
	subi r30,lo8(-(wolf_game+16384))
	sbci r31,hi8(-(wolf_game+16384))
	ld r24,Z
	ld r25,X
	st Z,r25
	st X+,r24
	subi r18,-2
	sbci r19,-1
	ldi r24,hi8(wolf_game+1425)
	cpi r26,lo8(wolf_game+1425)
	cpc r27,r24
	brne .L62
/* epilogue start */
	ret
	.size	swap_weapon, .-swap_weapon
	.section	.text.column,"ax",@progbits
	.type	column, @function
column:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r18,wolf_game+131
	lds r19,wolf_game+131+1
	lds r24,wolf_game+133
	lds r25,wolf_game+133+1
	lds r22,wolf_game+140
	lds r23,wolf_game+140+1
	lds r21,wolf_game+130
	lds r20,wolf_game+143
	sbrs r21,7
	rjmp .L65
	subi r18,2
	sbc r19,__zero_reg__
	cp r18,__zero_reg__
	ldi r21,56
	cpc r19,r21
	brsh .L66
	ldi r18,lo8(62)
	ldi r19,lo8(56)
.L66:
	subi r20,lo8(-(-1))
	andi r20,lo8(127)
	sts wolf_game+143,r20
	sbiw r24,18
	cp r24,r22
	cpc r25,r23
	brsh .L67
	movw r24,r22
	subi r24,18
	sbci r25,-9
	rjmp .L67
.L65:
	subi r18,-2
	sbci r19,-1
	cpi r18,64
	ldi r21,56
	cpc r19,r21
	brlo .L68
	ldi r18,0
	ldi r19,lo8(56)
.L68:
	subi r20,lo8(-(1))
	andi r20,lo8(127)
	sts wolf_game+143,r20
	adiw r24,18
	movw r20,r22
	subi r21,-9
	cp r24,r20
	cpc r25,r21
	brlo .L67
	movw r24,r22
.L67:
	sts wolf_game+131,r18
	sts wolf_game+132,r19
	sts wolf_game+133,r24
	sts wolf_game+134,r25
	ret
	.size	column, .-column
	.section	.text.grenade_event,"ax",@progbits
	.type	grenade_event, @function
grenade_event:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,wolf_game+282
	tst r24
	brne .+2
	rjmp .L72
	lds r24,wolf_game+283
	cpi r24,lo8(1)
	breq .L74
	brlo .L75
	cpi r24,lo8(2)
	breq .L76
	cpi r24,lo8(3)
	brne .+2
	rjmp .L77
	ret
.L75:
	ldi r24,lo8(1)
	rjmp .L86
.L74:
	lds r24,wolf_game+273
	sts wolf_game+284,r24
	lds r24,wolf_game+274
	sts wolf_game+285,r24
	ldi r24,lo8(2)
.L86:
	sts wolf_game+283,r24
	ret
.L76:
	lds r24,wolf_game+286
	subi r24,lo8(-(1))
	sts wolf_game+286,r24
	lds r18,wolf_game+284
	lds r25,wolf_game+285
	cpi r24,lo8(16)
	brsh .L78
	ldi r24,lo8(52)
	sts cpu,r24
	ldi r24,lo8(8)
	sts cpu+2,r24
	sts cpu+3,__zero_reg__
	sts cpu+4,r18
	sts cpu+5,r25
	ldi r24,lo8(86)
	sts cpu+6,r24
	ldi r24,lo8(-28)
	sts cpu+7,r24
	sts wolf_game+302,__zero_reg__
	rjmp .L84
.L78:
	lds r24,wolf_game+232
	cpse r24,__zero_reg__
	rjmp .L79
	ldi r24,lo8(1)
	sts wolf_game+295,r24
.L79:
	sts wolf_game+286,__zero_reg__
	ldi r24,lo8(3)
	sts wolf_game+283,r24
	sts wolf_game+323,r18
	sts wolf_game+324,r25
	ldi r24,lo8(12)
	sts cpu+2,r24
	ldi r24,lo8(52)
	sts cpu+3,r24
	ldi r24,lo8(10)
	rjmp .L85
.L77:
	sts wolf_game+302,__zero_reg__
	lds r24,wolf_game+286
	subi r24,lo8(-(1))
	sts wolf_game+286,r24
	cpi r24,lo8(32)
	brsh .L80
	ldi r25,lo8(52)
	sts cpu,r25
	ldi r25,lo8(6)
	sts cpu+2,r25
	andi r24,lo8(3)
	sts cpu+3,r24
	lds r24,wolf_game+284
	sts cpu+4,r24
	lds r24,wolf_game+285
	sts cpu+5,r24
	ldi r24,lo8(86)
	sts cpu+6,r24
	ldi r24,lo8(-108)
	sts cpu+7,r24
.L84:
	ldi r24,lo8(9)
.L85:
	jmp WolfNativeAsm
.L80:
	ldi r24,lo8(12)
	sts cpu+2,r24
	ldi r24,lo8(52)
	sts cpu+3,r24
	ldi r24,lo8(10)
	call WolfNativeAsm
	sts wolf_game+232,__zero_reg__
	sts wolf_game+286,__zero_reg__
	sts wolf_game+282,__zero_reg__
	sts wolf_game+283,__zero_reg__
.L72:
	ret
	.size	grenade_event, .-grenade_event
	.section	.text.interval_event,"ax",@progbits
	.type	interval_event, @function
interval_event:
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 7 */
.L__stack_usage = 7
	sts cpu+8,__zero_reg__
	sts secondary_sprites,__zero_reg__
	sts wolf_game+1429,__zero_reg__
	lds r18,wolf_game+64
	tst r18
	breq .L88
	lds r18,wolf_game+500
	cpse r18,__zero_reg__
	rjmp .L87
.L88:
	mov r17,r22
	movw r28,r24
	lds r24,wolf_game+497
	tst r24
	breq .L90
	ldi r24,0
	call WolfNativeAsm
.L90:
	lds r18,wolf_game+128
	lds r24,wolf_game+90
	cpse r18,__zero_reg__
	rjmp .L91
	cpse r24,__zero_reg__
	rjmp .L138
	lds r19,wolf_game+258
	subi r19,lo8(-(-1))
	ldi r25,lo8(1)
	cpi r19,lo8(3)
	brsh .L93
	ldi r25,0
.L93:
	lds r19,wolf_game+258
	ldi r22,0
	ldi r23,lo8(9)
	mul r19,r22
	movw r20,r0
	mul r19,r23
	add r21,r0
	clr __zero_reg__
	subi r20,10
	sbci r21,121
	rjmp .L94
.L138:
	ldi r25,0
	ldi r20,lo8(-10)
	ldi r21,lo8(-68)
.L94:
	sts wolf_game+259,__zero_reg__
	sts wolf_game+260,__zero_reg__
	ldi r19,lo8(1)
	sts wolf_game+128,r19
	tst r25
	breq .L140
	ldi r19,lo8(-1)
	rjmp .L95
.L140:
	ldi r19,lo8(1)
.L95:
	sts wolf_game+130,r19
	cpse r25,__zero_reg__
	ldi r18,lo8(127)
.L96:
	sts wolf_game+143,r18
	cpse r24,__zero_reg__
	rjmp .L141
	tst r25
	breq .L142
	ldi r24,lo8(62)
	rjmp .L97
.L141:
	ldi r24,0
	rjmp .L97
.L142:
	ldi r24,lo8(2)
.L97:
	sts wolf_game+131,r24
	ldi r24,lo8(56)
	sts wolf_game+132,r24
	ldi r24,lo8(-10)
	sts wolf_game+140,r24
	sts wolf_game+141,r21
	tst r25
	breq .L143
	ldi r18,lo8(-18)
	ldi r19,lo8(8)
	rjmp .L98
.L143:
	ldi r18,0
	ldi r19,0
.L98:
	movw r24,r20
	add r24,r18
	adc r25,r19
	sts wolf_game+133,r24
	sts wolf_game+134,r25
	ldi r16,lo8(32)
.L99:
	call column
	subi r16,lo8(-(-1))
	brne .L99
	ldi r24,lo8(1)
	sts wolf_game+297,r24
	sts wolf_game+296,r24
	rjmp .L100
.L91:
	tst r24
	breq .L101
.L105:
	lds r24,wolf_game+296
	tst r24
	breq .L194
	sts wolf_game+296,__zero_reg__
	rjmp .L100
.L101:
	lds r24,wolf_game+129
	subi r24,lo8(-(1))
	cpi r24,lo8(5)
	brsh .L104
	sts wolf_game+129,r24
	rjmp .L105
.L194:
	lds r24,wolf_game+427
	tst r24
	breq .L106
	sts wolf_game+427,__zero_reg__
	rjmp .L100
.L106:
	lds r24,wolf_game+262
	tst r24
	breq .L100
	sts wolf_game+262,__zero_reg__
	rjmp .L100
.L104:
	sts wolf_game+129,__zero_reg__
	lds r24,wolf_game+259
	lds r25,wolf_game+259+1
	lds r18,wolf_game+130
	sbrs r18,7
	rjmp .L144
	ldi r18,lo8(-1)
	ldi r19,lo8(-1)
	rjmp .L108
.L144:
	ldi r18,lo8(1)
	ldi r19,0
.L108:
	add r24,r18
	adc r25,r19
	sts wolf_game+259,r24
	sts wolf_game+260,r25
	andi r24,lo8(7)
	brne .L100
	call column
.L100:
	lds r24,wolf_game+501
	tst r24
	brne .+2
	rjmp .L110
	lds r24,wolf_game+502
	cpse r24,__zero_reg__
	rjmp .L111
	ldi r24,lo8(1)
	sts wolf_game+502,r24
	sts wolf_game+511,__zero_reg__
	sts wolf_game+504,__zero_reg__
	sts wolf_game+503,__zero_reg__
	lds r30,wolf_game+258
	cpi r30,lo8(1)
	brne .L112
	lds r24,wolf_game+310
	tst r24
	breq .L114
	ldi r24,lo8(112)
	rjmp .L113
.L112:
	cpi r30,lo8(5)
	brne .L114
	lds r24,wolf_game+304
	tst r24
	breq .L114
	ldi r24,lo8(-120)
.L113:
	sts wolf_game+505,__zero_reg__
	sts wolf_game+506,r24
	cpi r30,lo8(1)
	brne .L146
	ldi r24,lo8(42)
	rjmp .L115
.L146:
	ldi r24,lo8(40)
.L115:
	sts wolf_game+111,r24
	ldi r24,lo8(6)
	sts wolf_game+83,r24
	ldi r24,lo8(7)
	sts wolf_game+84,r24
	rjmp .L110
.L114:
	lds r24,wolf_game+90
	cpse r24,__zero_reg__
	rjmp .L147
	ldi r31,0
	subi r30,lo8(-(counts.2157))
	sbci r31,hi8(-(counts.2157))
	rjmp .L116
.L147:
	ldi r30,lo8(counts.2157+6)
	ldi r31,hi8(counts.2157+6)
.L116:
/* #APP */
 ;  133 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	sts wolf_game+111,r30
	lds r24,wolf_game+510
	subi r24,lo8(-(1))
	sts wolf_game+510,r24
	andi r24,lo8(1)
	sts wolf_game+112,r24
	cpse r24,__zero_reg__
	rjmp .L148
	lds r25,wolf_game+508
	lds r24,wolf_game+509
	rjmp .L117
.L148:
	ldi r25,0
	ldi r24,lo8(-52)
.L117:
	sts wolf_game+505,r25
	sts wolf_game+506,r24
	rjmp .L110
.L111:
	lds r24,wolf_game+505
	lds r25,wolf_game+505+1
	subi r24,-128
	sbci r25,-1
	sts wolf_game+505,r24
	sts wolf_game+506,r25
	lds r24,wolf_game+511
	subi r24,lo8(-(1))
	sts wolf_game+511,r24
	lds r25,wolf_game+111
	cp r24,r25
	brlo .L118
	sts wolf_game+115,__zero_reg__
	sts wolf_game+511,__zero_reg__
	sts wolf_game+501,__zero_reg__
	sts wolf_game+502,__zero_reg__
	rjmp .L110
.L118:
	lds r24,wolf_game+503
	lds r25,wolf_game+503+1
	subi r24,-128
	sbci r25,-1
	sts wolf_game+503,r24
	sts wolf_game+504,r25
.L110:
	sts wolf_game+17,__zero_reg__
	ldi r20,lo8(42)
	ldi r21,0
	ldi r22,lo8(-32)
	ldi r23,0
	ldi r24,lo8(wolf_game+522)
	ldi r25,hi8(wolf_game+522)
	call memset
	cpi r17,lo8(2)
	brne .L149
	ldi r30,lo8(4)
	ldi r31,0
	rjmp .L119
.L149:
	ldi r30,0
	ldi r31,0
.L119:
	add r30,r28
	adc r31,r29
	lds r24,wolf_game+1430
	tst r24
	breq .L120
	lds r24,wolf_game+1426
	cpi r24,lo8(27)
	brsh .L150
.L120:
	ldd r18,Z+2
	rjmp .L121
.L150:
	ldi r18,0
.L121:
	mov r24,r18
	andi r24,lo8(1)
	sbrc r18,0
	ldi r24,lo8(32)
.L122:
	sts wolf_game+6,r24
	lds r24,wolf_game+1413
	ldi r25,0
	com r24
	com r25
	andi r24,2
	clr r25
	mov r20,r18
	ldi r21,0
	and r24,r20
	and r25,r21
	or r24,r25
	brne .L151
	ldi r24,0
	rjmp .L123
.L151:
	ldi r24,lo8(4)
.L123:
	sts wolf_game+137,r24
	sts wolf_game+1413,r18
	ld r24,Z
	sts wolf_game+419,r24
	ldd r24,Z+1
	sts wolf_game+418,r24
	call weapon_event
	call grenade_event
	ldi r24,lo8(2)
	call WolfNativeAsm
	ldi r24,lo8(3)
	call WolfNativeAsm
	ldi r24,lo8(4)
	call WolfNativeAsm
	ldi r24,lo8(5)
	call WolfNativeAsm
	ldi r24,lo8(6)
	call WolfNativeAsm
	lds r24,wolf_game+267
	tst r24
	breq .L124
	lds r24,wolf_game+266
	call WolfAudioRequest
.L124:
	sts wolf_game+267,__zero_reg__
	lds r24,wolf_game+1408
	lds r25,wolf_game+1408+1
	adiw r24,1
	sts wolf_game+1408+1,r25
	sts wolf_game+1408,r24
	cpi r17,lo8(3)
	brne .L125
	lds r17,wolf_game+64
	tst r17
	breq .L126
.L125:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	jmp WolfAudioCommit
.L126:
	call swap_weapon
	call swap_grenade
	ldi r24,lo8(1)
	sts secondary_sprites,r24
	sts wolf_game+1429,r24
	lds r13,wolf_game+272
	lds r14,wolf_game+273
	lds r15,wolf_game+274
	lds r16,wolf_game+436
	lds r24,wolf_game+1427
	cpi r24,lo8(27)
	brsh .L152
	ldd r18,Y+6
	rjmp .L127
.L152:
	ldi r18,0
.L127:
	sts wolf_game+436,__zero_reg__
	sts wolf_game+272,__zero_reg__
	mov r24,r18
	andi r24,lo8(1)
	sbrc r18,0
	ldi r24,lo8(32)
.L128:
	sts wolf_game+6,r24
	lds r24,wolf_game+1425
	ldi r25,0
	com r24
	com r25
	andi r24,2
	clr r25
	mov r20,r18
	ldi r21,0
	and r24,r20
	and r25,r21
	or r24,r25
	breq .L129
	ldi r17,lo8(4)
.L129:
	sts wolf_game+137,r17
	sts wolf_game+1425,r18
	ldd r24,Y+4
	sts wolf_game+419,r24
	ldd r24,Y+5
	sts wolf_game+418,r24
	call weapon_event
	call grenade_event
	lds r24,wolf_game+272
	tst r24
	breq .L137
	lds r24,wolf_game+224
	cpi r24,lo8(1)
	brne .L131
	ldi r24,lo8(8)
	call WolfNativeAsm
.L131:
	lds r24,wolf_game+272
	tst r24
	breq .L137
	ldi r24,lo8(-58)
	ldi r25,lo8(-63)
	sts cpu+9+1,r25
	sts cpu+9,r24
	lds r24,wolf_game+454
	cpi r24,lo8(2)
	brne .L132
	sts wolf_game+326,__zero_reg__
	ldi r24,lo8(1)
	call WolfNativeAsm
.L132:
	lds r24,wolf_game+272
	tst r24
	breq .L137
	ldi r24,lo8(-48)
	ldi r25,lo8(-63)
	sts cpu+9+1,r25
	sts cpu+9,r24
	lds r24,wolf_game+464
	cpi r24,lo8(2)
	breq .L133
.L135:
	ldi r24,lo8(7)
	call WolfNativeAsm
	rjmp .L134
.L133:
	ldi r24,lo8(1)
	sts wolf_game+326,r24
	call WolfNativeAsm
	lds r24,wolf_game+272
	cpse r24,__zero_reg__
	rjmp .L135
.L137:
	lds r24,wolf_game+295
	cpse r24,__zero_reg__
	rjmp .L135
.L134:
	call swap_grenade
	sts secondary_sprites,__zero_reg__
	sts wolf_game+272,r13
	sts wolf_game+273,r14
	sts wolf_game+274,r15
	sts wolf_game+436,r16
	call swap_weapon
	lds r24,wolf_game+267
	tst r24
	breq .L136
	lds r24,wolf_game+266
	call WolfAudioRequest
.L136:
	call WolfAudioCommit
	sts wolf_game+267,__zero_reg__
.L87:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	ret
	.size	interval_event, .-interval_event
	.section	.text.WolfGameJoin,"ax",@progbits
.global	WolfGameJoin
	.type	WolfGameJoin, @function
WolfGameJoin:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r26,r24
	subi r26,106
	sbci r27,-6
	ld r18,X
	cpse r18,__zero_reg__
	rjmp .L195
	ldi r18,lo8(1)
	ldi r19,0
	cpi r22,lo8(2)
	breq .L197
	ldi r18,0
	ldi r19,0
.L197:
	add r18,r24
	adc r19,r25
	movw r30,r18
	subi r30,110
	sbci r31,-6
	lds r18,wolf_game+261
	st Z,r18
	ldi r18,lo8(1)
	st X,r18
	cpi r22,lo8(2)
	brne .L198
	movw r28,r24
	call swap_weapon
	call swap_grenade
	ldi r20,lo8(12)
	ldi r21,0
	ldi r22,lo8(-64)
	ldi r23,0
	ldi r24,lo8(wolf_game+564)
	ldi r25,hi8(wolf_game+564)
	call memset
	ldi r24,lo8(24)
	ldi r30,lo8(wolf_game+744)
	ldi r31,hi8(wolf_game+744)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	movw r30,r28
	subi r30,111
	sbci r31,-6
	subi r28,123
	sbci r29,-6
	ld r24,Y
	st Z,r24
	st Y,__zero_reg__
.L198:
	sts wolf_game+261,__zero_reg__
.L195:
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	WolfGameJoin, .-WolfGameJoin
	.section	.text.advance_world_30,"ax",@progbits
	.type	advance_world_30, @function
advance_world_30:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r16,r24
	mov r29,r22
	mov r28,r20
	cpi r20,lo8(3)
	brne .L203
	lds r24,wolf_game+1430
	cpse r24,__zero_reg__
	rjmp .L203
	lds r22,wolf_game+1448
	cpi r22,lo8(2)
	breq .L204
	ldi r22,lo8(1)
.L204:
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameJoin
.L203:
	lds r24,wolf_game+497
	cpse r24,__zero_reg__
	rjmp .L208
	ldi r24,lo8(1)
	lds r25,wolf_game+64
	cpse r25,__zero_reg__
	rjmp .L205
	ldi r24,0
	rjmp .L205
.L208:
	ldi r24,lo8(1)
.L205:
	sts interval_render,r24
	mov r22,r28
	ldi r24,lo8(wolf_game+1438)
	ldi r25,hi8(wolf_game+1438)
	call interval_event
	sts wolf_game+1448,r28
	cpi r29,lo8(3)
	brne .L207
	lds r24,wolf_game+1430
	cpse r24,__zero_reg__
	rjmp .L207
	mov r22,r28
	ldi r24,lo8(wolf_game)
	ldi r25,hi8(wolf_game)
	call WolfGameJoin
.L207:
	ldi r24,lo8(1)
	sts interval_render,r24
	mov r22,r29
	movw r24,r16
	call interval_event
	sts wolf_game+1448,r29
	lds r24,wolf_game+1446
	lds r25,wolf_game+1446+1
	adiw r24,1
	sts wolf_game+1446+1,r25
	sts wolf_game+1446,r24
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size	advance_world_30, .-advance_world_30
	.section	.text.WolfGameInit,"ax",@progbits
.global	WolfGameInit
	.type	WolfGameInit, @function
WolfGameInit:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24
	ldi r24,lo8(-87)
	ldi r25,lo8(5)
	movw r26,r28
	movw r30,r24
	0:
	st X+,__zero_reg__
	sbiw r30,1
	brne 0b
	ldi r24,lo8(13)
	ldi r30,lo8(cpu)
	ldi r31,hi8(cpu)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	ldi r24,0
	ldi r25,lo8(-64)
	sts cpu+11+1,r25
	sts cpu+11,r24
	sts cpu+9+1,r25
	sts cpu+9,r24
	ldi r24,lo8(game_initial)
	ldi r25,hi8(game_initial)
	ldi r18,lo8(game_initial+171)
	ldi r19,hi8(game_initial+171)
.L213:
	movw r30,r24
/* #APP */
 ;  171 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r26, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r30,1
/* #APP */
 ;  171 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r20, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r30,1
/* #APP */
 ;  172 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldi r27,0
	or r27,r20
	add r26,r28
	adc r27,r29
	st X,r30
	adiw r24,3
	cp r18,r24
	cpc r19,r25
	brne .L213
	ldi r20,lo8(64)
	ldi r21,0
	ldi r22,lo8(-64)
	ldi r23,0
	movw r24,r28
	subi r25,-2
	call memset
	ldi r24,lo8(1)
	sts wolf_game+416,r24
	ldi r24,lo8(weapon_address)
	ldi r25,hi8(weapon_address)
	movw r26,r28
	subi r26,121
	sbci r27,-6
	subi r28,111
	sbci r29,-6
.L214:
	movw r30,r24
/* #APP */
 ;  146 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r18
	subi r30,lo8(-(wolf_game+16384))
	sbci r31,hi8(-(wolf_game+16384))
	ld r18,Z
	st X+,r18
	adiw r24,2
	cp r26,r28
	cpc r27,r29
	brne .L214
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	WolfGameInit, .-WolfGameInit
	.section	.text.WolfGameInitStage,"ax",@progbits
.global	WolfGameInitStage
	.type	WolfGameInitStage, @function
WolfGameInitStage:
	push r16
	push r17
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	movw r16,r24
	mov r28,r22
	cpi r22,lo8(6)
	brlo .L218
	ldi r28,0
.L218:
	movw r24,r16
	call WolfGameInit
	mov r22,r28
	ldi r23,0
	movw r30,r22
	lsl r30
	rol r31
	subi r30,lo8(-(stage_patches))
	sbci r31,hi8(-(stage_patches))
/* #APP */
 ;  183 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r24, Z+
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r22
	subi r30,lo8(-(stage_patch_counts))
	sbci r31,hi8(-(stage_patch_counts))
/* #APP */
 ;  192 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r22, Z
	
 ;  0 "" 2
/* #NOAPP */
.L219:
	tst r22
	breq .L221
	movw r30,r24
/* #APP */
 ;  193 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r26, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r30,1
/* #APP */
 ;  193 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r18, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r30,1
/* #APP */
 ;  193 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldi r27,0
	or r27,r18
	add r26,r16
	adc r27,r17
	st X,r30
	subi r22,lo8(-(-1))
	adiw r24,3
	rjmp .L219
.L221:
/* epilogue start */
	pop r28
	pop r17
	pop r16
	ret
	.size	WolfGameInitStage, .-WolfGameInitStage
	.section	.text.WolfGamePlan,"ax",@progbits
.global	WolfGamePlan
	.type	WolfGamePlan, @function
WolfGamePlan:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r25,r22
	mov r24,r23
	add r22,r24
	adc r23,r25
	sts wolf_game+81,r22
	sts wolf_game+82,r23
	sts wolf_game+80,r22
	mov r24,r22
	andi r24,lo8(3)
	subi r24,lo8(-(1))
	sts wolf_game+88,r24
	bst r22,2
	clr r22
	bld r22,0
	sts wolf_game+89,r22
	sts wolf_game+91,__zero_reg__
	ret
	.size	WolfGamePlan, .-WolfGamePlan
	.section	.text.WolfGameAmbush,"ax",@progbits
.global	WolfGameAmbush
	.type	WolfGameAmbush, @function
WolfGameAmbush:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r18,r24
	lds r25,wolf_game+91
	cpse r25,__zero_reg__
	rjmp .L225
	lds r24,wolf_game+258
	ldi r20,lo8(-1)
	add r20,r24
	cpi r20,lo8(4)
	brsh .L224
	lds r20,wolf_game+88
	cpse r24,r20
	rjmp .L224
	movw r24,r18
	ldi r18,lo8(1)
	sts wolf_game+90,r18
	lds r22,wolf_game+89
	andi r22,lo8(1)
	subi r22,lo8(-(6))
	call stage_entry
	ldi r25,lo8(1)
	rjmp .L224
.L225:
	ldi r25,0
.L224:
	mov r24,r25
	ret
	.size	WolfGameAmbush, .-WolfGameAmbush
	.section	.text.WolfGameContinue,"ax",@progbits
.global	WolfGameContinue
	.type	WolfGameContinue, @function
WolfGameContinue:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r20,r24
	lds r18,wolf_game+64
	cpi r18,lo8(1)
	breq .+2
	rjmp .L238
	lds r25,wolf_game+500
	tst r25
	brne .+2
	rjmp .L245
	lds r22,wolf_game+258
	lds r25,wolf_game+90
	tst r25
	breq .L228
	sts wolf_game+264,__zero_reg__
	sts wolf_game+90,__zero_reg__
	sts wolf_game+91,r18
	movw r24,r20
	call stage_entry
	ldi r25,lo8(2)
	rjmp .L245
.L228:
	cpi r22,lo8(5)
	brlo .+2
	rjmp .L245
	cpi r22,lo8(4)
	brne .L229
	lds r24,wolf_game+332
	tst r24
	brne .+2
	rjmp .L245
.L229:
	mov r30,r22
	ldi r31,0
	subi r30,lo8(-(wolf_game+768))
	sbci r31,hi8(-(wolf_game+768))
	ldi r24,lo8(1)
	st Z,r24
	movw r30,r20
	subi r30,106
	sbci r31,-6
	cpi r22,lo8(3)
	brne .L230
	ldi r18,lo8(9)
	sts wolf_game+281,r18
	sts wolf_game+280,r18
	ld r24,Z
	tst r24
	brne .+2
	rjmp .L231
	movw r26,r20
	subi r26,119
	sbci r27,-6
	st X,r18
	sbiw r26,1
	st X,r18
	rjmp .L231
.L230:
	cpi r22,lo8(2)
	brne .L231
	ldi r18,lo8(20)
.L237:
	lds r19,wolf_game+261
	cp r19,r18
	brlo .L240
	sub r19,r18
	rjmp .L232
.L240:
	ldi r19,0
.L232:
	sts wolf_game+261,r19
	ld r24,Z
	tst r24
	breq .L233
	movw r30,r20
	subi r30,110
	sbci r31,-6
	ld r19,Z
	cp r19,r18
	brlo .L241
	sub r19,r18
	rjmp .L234
.L241:
	ldi r19,0
.L234:
	st Z,r19
	movw r30,r20
	subi r30,109
	sbci r31,-6
	ld r24,Z
	cp r24,r18
	brlo .L235
	mov r25,r24
	sub r25,r18
.L235:
	st Z,r25
.L233:
	sts wolf_game+264,__zero_reg__
	cpi r22,lo8(4)
	brne .L236
	lds r24,wolf_game+332
	sts wolf_game+333,r24
	sts wolf_game+331,__zero_reg__
	sts wolf_game+334,__zero_reg__
.L236:
	subi r22,lo8(-(1))
	sts wolf_game+258,r22
	movw r24,r20
	call stage_entry
	ldi r25,lo8(1)
	rjmp .L245
.L238:
	ldi r25,0
	rjmp .L245
.L231:
	ldi r18,lo8(3)
	rjmp .L237
.L245:
	mov r24,r25
	ret
	.size	WolfGameContinue, .-WolfGameContinue
	.section	.text.WolfGameRetry,"ax",@progbits
.global	WolfGameRetry
	.type	WolfGameRetry, @function
WolfGameRetry:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r18,lo8(reset.2275)
	ldi r19,hi8(reset.2275)
.L255:
	movw r30,r18
/* #APP */
 ;  249 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/game.c" 1
	lpm r20, Z+
	lpm r21, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r24
	add r30,r20
	adc r31,r21
	st Z,__zero_reg__
	subi r18,-2
	sbci r19,-1
	ldi r20,hi8(reset.2275+36)
	cpi r18,lo8(reset.2275+36)
	cpc r19,r20
	brne .L255
	sts wolf_game+6,__zero_reg__
	ldi r18,lo8(1)
	sts wolf_game+102,r18
	sts wolf_game+264,r18
	ldi r19,lo8(32)
	sts wolf_game+278,r19
	ldi r18,lo8(5)
	sts wolf_game+281,r18
	sts wolf_game+280,r18
	movw r30,r24
	subi r30,109
	sbci r31,-6
	st Z,__zero_reg__
	sbiw r30,1
	st Z,__zero_reg__
	sbiw r30,11
	st Z,r19
	adiw r30,2
	st Z,r18
	sbiw r30,1
	st Z,r18
	adiw r30,5
	ldi r18,lo8(4)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r18
	brne 0b
	adiw r30,10
	ldi r18,lo8(7)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r18
	brne 0b
	lds r22,wolf_game+258
	jmp stage_entry
	.size	WolfGameRetry, .-WolfGameRetry
	.section	.text.WolfGameSample,"ax",@progbits
.global	WolfGameSample
	.type	WolfGameSample, @function
WolfGameSample:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r26,r24
	movw r30,r22
	movw r28,r24
	subi r28,122
	sbci r29,-6
	ld r25,Y
	cpse r25,__zero_reg__
	rjmp .L258
	subi r26,98
	sbci r27,-6
	ldi r24,lo8(8)
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	mov r22,r20
	lsl r22
	ori r22,lo8(1)
	st Y,r22
	rjmp .L259
.L258:
	mov r22,r20
	st Y,__zero_reg__
	mov r20,r25
	lsr r20
	movw r24,r30
	call advance_world_30
	ldi r25,lo8(1)
.L259:
	mov r24,r25
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	WolfGameSample, .-WolfGameSample
	.section	.progmem.data.counts.2157,"a",@progbits
	.type	counts.2157, @object
	.size	counts.2157, 7
counts.2157:
	.byte	37
	.byte	36
	.byte	36
	.byte	34
	.byte	16
	.byte	16
	.byte	34
	.section	.progmem.data.reset.2275,"a",@progbits
	.type	reset.2275, @object
	.size	reset.2275, 36
reset.2275:
	.word	90
	.word	96
	.word	97
	.word	102
	.word	120
	.word	224
	.word	259
	.word	260
	.word	261
	.word	282
	.word	283
	.word	400
	.word	401
	.word	402
	.word	424
	.word	425
	.word	426
	.word	427
	.section	.progmem.data.weapon_address,"a",@progbits
	.type	weapon_address, @object
	.size	weapon_address, 20
weapon_address:
	.word	-16106
	.word	-16104
	.word	-16103
	.word	-15952
	.word	-15950
	.word	-15949
	.word	-15960
	.word	-15959
	.word	-15958
	.word	-15957
	.section	.progmem.data.stage_patches,"a",@progbits
	.type	stage_patches, @object
	.size	stage_patches, 12
stage_patches:
	.word	stage_patch_0
	.word	stage_patch_1
	.word	stage_patch_2
	.word	stage_patch_3
	.word	stage_patch_4
	.word	stage_patch_5
	.section	.progmem.data.stage_patch_counts,"a",@progbits
	.type	stage_patch_counts, @object
	.size	stage_patch_counts, 6
stage_patch_counts:
	.byte	0
	.byte	19
	.byte	19
	.byte	16
	.byte	19
	.byte	18
	.section	.progmem.data.stage_patch_5,"a",@progbits
	.type	stage_patch_5, @object
	.size	stage_patch_5, 54
stage_patch_5:
	.byte	83
	.byte	0
	.byte	6
	.byte	84
	.byte	0
	.byte	7
	.byte	2
	.byte	1
	.byte	5
	.byte	112
	.byte	1
	.byte	-123
	.byte	114
	.byte	1
	.byte	17
	.byte	116
	.byte	1
	.byte	4
	.byte	33
	.byte	4
	.byte	7
	.byte	34
	.byte	4
	.byte	1
	.byte	35
	.byte	4
	.byte	11
	.byte	36
	.byte	4
	.byte	25
	.byte	37
	.byte	4
	.byte	10
	.byte	38
	.byte	4
	.byte	5
	.byte	39
	.byte	4
	.byte	4
	.byte	40
	.byte	4
	.byte	9
	.byte	41
	.byte	4
	.byte	16
	.byte	42
	.byte	4
	.byte	56
	.byte	43
	.byte	4
	.byte	47
	.byte	46
	.byte	4
	.byte	41
	.section	.progmem.data.stage_patch_4,"a",@progbits
	.type	stage_patch_4, @object
	.size	stage_patch_4, 57
stage_patch_4:
	.byte	2
	.byte	1
	.byte	4
	.byte	112
	.byte	1
	.byte	117
	.byte	114
	.byte	1
	.byte	18
	.byte	116
	.byte	1
	.byte	0
	.byte	-3
	.byte	1
	.byte	-96
	.byte	33
	.byte	4
	.byte	58
	.byte	34
	.byte	4
	.byte	4
	.byte	35
	.byte	4
	.byte	8
	.byte	36
	.byte	4
	.byte	7
	.byte	37
	.byte	4
	.byte	2
	.byte	38
	.byte	4
	.byte	1
	.byte	39
	.byte	4
	.byte	21
	.byte	40
	.byte	4
	.byte	42
	.byte	41
	.byte	4
	.byte	24
	.byte	42
	.byte	4
	.byte	16
	.byte	43
	.byte	4
	.byte	5
	.byte	44
	.byte	4
	.byte	10
	.byte	45
	.byte	4
	.byte	6
	.byte	46
	.byte	4
	.byte	51
	.section	.progmem.data.stage_patch_3,"a",@progbits
	.type	stage_patch_3, @object
	.size	stage_patch_3, 48
stage_patch_3:
	.byte	2
	.byte	1
	.byte	3
	.byte	112
	.byte	1
	.byte	80
	.byte	114
	.byte	1
	.byte	7
	.byte	-3
	.byte	1
	.byte	-120
	.byte	33
	.byte	4
	.byte	3
	.byte	34
	.byte	4
	.byte	1
	.byte	35
	.byte	4
	.byte	22
	.byte	36
	.byte	4
	.byte	7
	.byte	37
	.byte	4
	.byte	6
	.byte	38
	.byte	4
	.byte	56
	.byte	39
	.byte	4
	.byte	4
	.byte	40
	.byte	4
	.byte	9
	.byte	41
	.byte	4
	.byte	20
	.byte	42
	.byte	4
	.byte	5
	.byte	43
	.byte	4
	.byte	21
	.byte	44
	.byte	4
	.byte	41
	.section	.progmem.data.stage_patch_2,"a",@progbits
	.type	stage_patch_2, @object
	.size	stage_patch_2, 57
stage_patch_2:
	.byte	2
	.byte	1
	.byte	2
	.byte	112
	.byte	1
	.byte	69
	.byte	114
	.byte	1
	.byte	6
	.byte	116
	.byte	1
	.byte	3
	.byte	-3
	.byte	1
	.byte	112
	.byte	33
	.byte	4
	.byte	16
	.byte	34
	.byte	4
	.byte	1
	.byte	35
	.byte	4
	.byte	2
	.byte	36
	.byte	4
	.byte	3
	.byte	37
	.byte	4
	.byte	20
	.byte	38
	.byte	4
	.byte	24
	.byte	39
	.byte	4
	.byte	4
	.byte	40
	.byte	4
	.byte	9
	.byte	41
	.byte	4
	.byte	5
	.byte	42
	.byte	4
	.byte	21
	.byte	43
	.byte	4
	.byte	27
	.byte	44
	.byte	4
	.byte	52
	.byte	45
	.byte	4
	.byte	6
	.byte	46
	.byte	4
	.byte	7
	.section	.progmem.data.stage_patch_1,"a",@progbits
	.type	stage_patch_1, @object
	.size	stage_patch_1, 57
stage_patch_1:
	.byte	2
	.byte	1
	.byte	1
	.byte	112
	.byte	1
	.byte	96
	.byte	114
	.byte	1
	.byte	8
	.byte	116
	.byte	1
	.byte	8
	.byte	-3
	.byte	1
	.byte	88
	.byte	33
	.byte	4
	.byte	2
	.byte	34
	.byte	4
	.byte	3
	.byte	35
	.byte	4
	.byte	6
	.byte	36
	.byte	4
	.byte	1
	.byte	37
	.byte	4
	.byte	20
	.byte	38
	.byte	4
	.byte	10
	.byte	39
	.byte	4
	.byte	4
	.byte	40
	.byte	4
	.byte	9
	.byte	41
	.byte	4
	.byte	5
	.byte	42
	.byte	4
	.byte	7
	.byte	43
	.byte	4
	.byte	25
	.byte	44
	.byte	4
	.byte	52
	.byte	45
	.byte	4
	.byte	21
	.byte	46
	.byte	4
	.byte	42
	.section	.progmem.data.stage_patch_0,"a",@progbits
	.type	stage_patch_0, @object
	.size	stage_patch_0, 1
stage_patch_0:
	.zero	1
	.section	.progmem.data.stage_sprite_palette,"a",@progbits
	.type	stage_sprite_palette, @object
	.size	stage_sprite_palette, 16
stage_sprite_palette:
	.byte	16
	.byte	1
	.byte	6
	.byte	27
	.byte	4
	.byte	8
	.byte	9
	.byte	3
	.byte	11
	.byte	15
	.byte	52
	.byte	56
	.byte	0
	.byte	21
	.byte	42
	.byte	63
	.section	.progmem.data.stage_info,"a",@progbits
	.type	stage_info, @object
	.size	stage_info, 152
stage_info:
	.byte	85
	.byte	4
	.byte	5
	.byte	0
	.byte	1
	.byte	2
	.byte	3
	.byte	5
	.byte	11
	.byte	7
	.byte	6
	.byte	27
	.byte	4
	.byte	9
	.byte	57
	.byte	21
	.byte	42
	.byte	62
	.byte	63
	.byte	96
	.byte	8
	.byte	8
	.byte	0
	.byte	2
	.byte	3
	.byte	6
	.byte	1
	.byte	20
	.byte	10
	.byte	4
	.byte	9
	.byte	5
	.byte	7
	.byte	25
	.byte	52
	.byte	21
	.byte	42
	.byte	63
	.byte	69
	.byte	6
	.byte	3
	.byte	0
	.byte	16
	.byte	1
	.byte	2
	.byte	3
	.byte	20
	.byte	24
	.byte	4
	.byte	9
	.byte	5
	.byte	21
	.byte	27
	.byte	52
	.byte	6
	.byte	7
	.byte	63
	.byte	80
	.byte	7
	.byte	5
	.byte	0
	.byte	3
	.byte	1
	.byte	22
	.byte	7
	.byte	6
	.byte	56
	.byte	4
	.byte	9
	.byte	20
	.byte	5
	.byte	21
	.byte	41
	.byte	42
	.byte	62
	.byte	63
	.byte	117
	.byte	18
	.byte	0
	.byte	0
	.byte	58
	.byte	4
	.byte	8
	.byte	7
	.byte	2
	.byte	1
	.byte	21
	.byte	42
	.byte	24
	.byte	16
	.byte	5
	.byte	10
	.byte	6
	.byte	51
	.byte	63
	.byte	-123
	.byte	17
	.byte	4
	.byte	0
	.byte	7
	.byte	1
	.byte	11
	.byte	25
	.byte	10
	.byte	5
	.byte	4
	.byte	9
	.byte	16
	.byte	56
	.byte	47
	.byte	21
	.byte	42
	.byte	41
	.byte	63
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	2
	.byte	6
	.byte	7
	.byte	6
	.byte	6
	.byte	27
	.byte	4
	.byte	8
	.byte	9
	.byte	5
	.byte	60
	.byte	60
	.byte	42
	.byte	63
	.byte	64
	.byte	3
	.byte	0
	.byte	0
	.byte	1
	.byte	2
	.byte	6
	.byte	7
	.byte	6
	.byte	6
	.byte	27
	.byte	4
	.byte	8
	.byte	9
	.byte	5
	.byte	60
	.byte	60
	.byte	42
	.byte	63
	.section	.progmem.data.game_initial,"a",@progbits
	.type	game_initial, @object
	.size	game_initial, 171
game_initial:
	.byte	2
	.byte	0
	.byte	1
	.byte	67
	.byte	0
	.byte	25
	.byte	80
	.byte	0
	.byte	-54
	.byte	81
	.byte	0
	.byte	-54
	.byte	82
	.byte	0
	.byte	-54
	.byte	83
	.byte	0
	.byte	4
	.byte	84
	.byte	0
	.byte	5
	.byte	88
	.byte	0
	.byte	3
	.byte	98
	.byte	0
	.byte	1
	.byte	100
	.byte	0
	.byte	1
	.byte	102
	.byte	0
	.byte	1
	.byte	105
	.byte	0
	.byte	1
	.byte	106
	.byte	0
	.byte	1
	.byte	-23
	.byte	0
	.byte	-66
	.byte	-22
	.byte	0
	.byte	85
	.byte	-21
	.byte	0
	.byte	-58
	.byte	22
	.byte	1
	.byte	32
	.byte	24
	.byte	1
	.byte	7
	.byte	25
	.byte	1
	.byte	5
	.byte	112
	.byte	1
	.byte	85
	.byte	114
	.byte	1
	.byte	4
	.byte	116
	.byte	1
	.byte	5
	.byte	-96
	.byte	1
	.byte	1
	.byte	-90
	.byte	1
	.byte	32
	.byte	-84
	.byte	1
	.byte	8
	.byte	-82
	.byte	1
	.byte	88
	.byte	-3
	.byte	1
	.byte	64
	.byte	33
	.byte	4
	.byte	1
	.byte	34
	.byte	4
	.byte	2
	.byte	35
	.byte	4
	.byte	3
	.byte	36
	.byte	4
	.byte	5
	.byte	37
	.byte	4
	.byte	11
	.byte	38
	.byte	4
	.byte	7
	.byte	39
	.byte	4
	.byte	6
	.byte	40
	.byte	4
	.byte	27
	.byte	41
	.byte	4
	.byte	4
	.byte	42
	.byte	4
	.byte	9
	.byte	43
	.byte	4
	.byte	57
	.byte	44
	.byte	4
	.byte	21
	.byte	45
	.byte	4
	.byte	42
	.byte	46
	.byte	4
	.byte	62
	.byte	47
	.byte	4
	.byte	63
	.byte	48
	.byte	4
	.byte	16
	.byte	49
	.byte	4
	.byte	1
	.byte	50
	.byte	4
	.byte	6
	.byte	51
	.byte	4
	.byte	27
	.byte	52
	.byte	4
	.byte	4
	.byte	53
	.byte	4
	.byte	8
	.byte	54
	.byte	4
	.byte	9
	.byte	55
	.byte	4
	.byte	3
	.byte	56
	.byte	4
	.byte	11
	.byte	57
	.byte	4
	.byte	15
	.byte	58
	.byte	4
	.byte	52
	.byte	59
	.byte	4
	.byte	56
	.byte	61
	.byte	4
	.byte	21
	.byte	62
	.byte	4
	.byte	42
	.byte	63
	.byte	4
	.byte	63
.global	interval_render
	.section	.data.interval_render,"aw",@progbits
	.type	interval_render, @object
	.size	interval_render, 1
interval_render:
	.byte	1
.global	secondary_sprites
	.section	.bss.secondary_sprites,"aw",@nobits
	.type	secondary_sprites, @object
	.size	secondary_sprites, 1
secondary_sprites:
	.zero	1
.global	cpu
	.section	.bss.cpu,"aw",@nobits
	.type	cpu, @object
	.size	cpu, 13
cpu:
	.zero	13
.global	wolf_game
	.section	.bss.wolf_game,"aw",@nobits
	.type	wolf_game, @object
	.size	wolf_game, 1449
wolf_game:
	.zero	1449
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
