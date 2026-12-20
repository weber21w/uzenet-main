/* AVR assembly baseline derived from src/gameplay.c.
 * GPL-3.0-or-later; normal builds assemble this source directly. */
	.file	"gameplay.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.section	.text.spread_component,"ax",@progbits
	.type	spread_component, @function
spread_component:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r30,r24
	andi r30,lo8(15)
	cpi r30,lo8(9)
	brlo .L2
	ldi r25,lo8(16)
	sub r25,r30
	mov r30,r25
.L2:
	ldi r31,0
	ldi r25,lo8(9)
	mul r22,r25
	add r30,r0
	adc r31,r1
	clr __zero_reg__
	lsl r30
	rol r31
	subi r30,lo8(-(spread_velocity))
	sbci r31,hi8(-(spread_velocity))
/* #APP */
 ;  50 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
	sbrs r24,4
	rjmp .L4
	clr r24
	clr r25
	sub r24,r18
	sbc r25,r19
	ret
.L4:
	movw r24,r18
	ret
	.size	spread_component, .-spread_component
	.section	.text.integrate,"ax",@progbits
	.type	integrate, @function
integrate:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r26,r22
	ld r30,X
	movw r18,r20
	clr r19
	add r18,r30
	adc r19,__zero_reg__
	st X,r18
	mov r20,r21
	lsl r21
	sbc r21,r21
	add r20,r24
	adc r21,r25
	mov r24,r19
	clr r25
	add r24,r20
	adc r25,r21
	ret
	.size	integrate, .-integrate
	.section	.text.slot_of,"ax",@progbits
	.type	slot_of, @function
slot_of:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r25,r24
	ldi r24,lo8(15)
.L8:
	mov r30,r24
	ldi r31,0
	subi r30,lo8(-(jungle_game+343))
	sbci r31,hi8(-(jungle_game+343))
	ld r18,Z
	cp r18,r25
	breq .L12
	ldi r18,lo8(-1)
	add r18,r24
	tst r24
	breq .L11
	mov r24,r18
	rjmp .L8
.L12:
	ret
.L11:
	ldi r24,lo8(-1)
	ret
	.size	slot_of, .-slot_of
	.section	.text.enemies_attack,"ax",@progbits
	.type	enemies_attack, @function
enemies_attack:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,0
.L14:
	lds r25,jungle_game+326
	cp r24,r25
	brsh .L22
	ldi r30,lo8(jungle_game)
	ldi r31,hi8(jungle_game)
	tst r24
	breq .L15
	ldi r30,lo8(jungle_game+301)
	ldi r31,hi8(jungle_game+301)
.L15:
	ldd r25,Z+13
	cpse r25,__zero_reg__
	rjmp .L16
	ldd r25,Z+15
	tst r25
	breq .L21
	ldd r18,Z+21
	ldd r19,Z+22
	or r18,r19
	brne .L21
.L16:
	subi r24,lo8(-(1))
	rjmp .L14
.L22:
	ldi r24,0
	ret
.L21:
	ldi r24,lo8(1)
	ret
	.size	enemies_attack, .-enemies_attack
	.section	.text.enemy_vulnerable,"ax",@progbits
	.type	enemy_vulnerable, @function
enemy_vulnerable:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	ldd r25,Z+12
	mov r24,r25
	andi r24,lo8(-80)
	breq .L24
	mov r24,r25
	andi r24,lo8(64)
	ret
.L24:
	ldd r24,Z+13
	com r24
	rol r24
	clr r24
	rol r24
	ret
	.size	enemy_vulnerable, .-enemy_vulnerable
	.section	.text.spawn_player,"ax",@progbits
	.type	spawn_player, @function
spawn_player:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	ldi r24,lo8(23)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	ldi r18,lo8(80)
	ldi r19,0
	ldi r27,hi8(jungle_game)
	cpi r30,lo8(jungle_game)
	cpc r31,r27
	brne .L27
	ldi r18,lo8(48)
	ldi r19,0
.L27:
	add r24,r18
	adc r25,r19
	std Z+1,r25
	st Z,r24
	ldi r24,lo8(32)
	ldi r25,0
	std Z+3,r25
	std Z+2,r24
	ldi r24,lo8(1)
	std Z+7,r24
	ldi r24,lo8(-128)
	std Z+15,r24
	ldi r24,lo8(2)
	std Z+11,r24
	ret
	.size	spawn_player, .-spawn_player
	.section	.text.kill_player,"ax",@progbits
	.type	kill_player, @function
kill_player:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	ldd r24,Z+13
	cpse r24,__zero_reg__
	rjmp .L29
	ldi r24,lo8(1)
	std Z+13,r24
	std Z+14,__zero_reg__
	ldi r24,lo8(-128)
	ldi r25,lo8(-3)
	std Z+5,r25
	std Z+4,r24
	std Z+12,__zero_reg__
	std Z+8,__zero_reg__
	std Z+7,__zero_reg__
	lds r24,jungle_game+290
	lds r25,jungle_game+290+1
	adiw r24,1
	sts jungle_game+290+1,r25
	sts jungle_game+290,r24
	lds r24,jungle_game+334
	ori r24,lo8(4)
	sts jungle_game+334,r24
.L29:
	ret
	.size	kill_player, .-kill_player
	.section	.text.player_collision,"ax",@progbits
	.type	player_collision, @function
player_collision:
	push r16
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	movw r28,r24
	ldd r24,Y+13
	cpse r24,__zero_reg__
	rjmp .L36
	ldd r25,Y+12
	tst r25
	breq .L33
	sbrc r18,2
	rjmp .L32
	ldi r18,0
	rjmp .L34
.L33:
	ldd r24,Y+7
	cpse r24,__zero_reg__
	rjmp .L37
	ldd r24,Y+8
	cpse r24,__zero_reg__
	rjmp .L39
	andi r18,lo8(15)
	cpi r18,lo8(4)
	brne .L39
	ldi r18,lo8(2)
	rjmp .L34
.L37:
	ldi r18,lo8(1)
	rjmp .L34
.L39:
	ldi r18,lo8(3)
.L34:
	ldi r19,0
	ldi r24,lo8(4)
	mul r16,r24
	add r18,r0
	adc r19,r1
	clr __zero_reg__
	lsl r18
	rol r19
	lsl r18
	rol r19
	subi r18,lo8(-(boxes.2112))
	sbci r19,hi8(-(boxes.2112))
	movw r30,r18
/* #APP */
 ;  122 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r26, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r30,2
/* #APP */
 ;  122 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ld r24,Y
	ldd r25,Y+1
	sub r24,r22
	sbc r25,r23
	sub r24,r26
	sbc r25,__zero_reg__
	sbrc r26,7
	inc r25
	ldi r31,0
	cp r24,r30
	cpc r25,r31
	brsh .L36
	movw r30,r18
	adiw r30,1
/* #APP */
 ;  123 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r22, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r30,2
/* #APP */
 ;  123 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldd r24,Y+2
	ldd r25,Y+3
	sub r24,r20
	sbc r25,r21
	sub r24,r22
	sbc r25,__zero_reg__
	sbrc r22,7
	inc r25
	ldi r31,0
	cp r24,r30
	cpc r25,r31
	brsh .L36
	ldi r24,lo8(1)
	rjmp .L32
.L36:
	ldi r24,0
.L32:
/* epilogue start */
	pop r29
	pop r28
	pop r16
	ret
	.size	player_collision, .-player_collision
	.section	.text.enemy_target.isra.3,"ax",@progbits
	.type	enemy_target.isra.3, @function
enemy_target.isra.3:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r18,jungle_game+326
	cpi r18,lo8(2)
	brne .L45
	lds r18,jungle_game+314
	cpse r18,__zero_reg__
	rjmp .L45
	lds r18,jungle_game+13
	cpse r18,__zero_reg__
	rjmp .L47
	movw r30,r24
	ld r20,Z
	ldd r21,Z+1
	lds r24,jungle_game+301
	lds r25,jungle_game+301+1
	sub r24,r20
	sbc r25,r21
	movw r18,r24
	lsl r19
	sbc r18,r18
	mov r19,r18
	eor r24,r18
	eor r25,r19
	movw r22,r24
	sub r22,r18
	sbc r23,r19
	movw r18,r22
	lds r24,jungle_game
	lds r25,jungle_game+1
	sub r24,r20
	sbc r25,r21
	movw r20,r24
	lsl r21
	sbc r20,r20
	mov r21,r20
	eor r24,r20
	eor r25,r21
	sub r24,r20
	sbc r25,r21
	cp r18,r24
	cpc r19,r25
	brlt .L47
.L45:
	ldi r24,lo8(jungle_game)
	ldi r25,hi8(jungle_game)
	ret
.L47:
	ldi r24,lo8(jungle_game+301)
	ldi r25,hi8(jungle_game+301)
	ret
	.size	enemy_target.isra.3, .-enemy_target.isra.3
	.section	.text.gun_angle,"ax",@progbits
	.type	gun_angle, @function
gun_angle:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24
	call enemy_target.isra.3
	movw r30,r24
	ld r18,Z
	ldd r19,Z+1
	ld r22,Y
	ldd r23,Y+1
	ldd r20,Z+2
	ldd r21,Z+3
	ldd r24,Y+2
	ldd r25,Y+3
	ldd r30,Z+13
	cpse r30,__zero_reg__
	rjmp .L49
	sub r18,r22
	sbc r19,r23
	rjmp .L58
.L49:
	lds r18,jungle_game+282
	lds r19,jungle_game+282+1
	subi r18,-128
	sbci r19,-1
	sub r18,r22
	sbc r19,r23
	ldi r20,lo8(-1)
	ldi r21,0
.L58:
	sub r20,r24
	sbc r21,r25
	movw r24,r18
	lsl r25
	sbc r24,r24
	mov r25,r24
	movw r22,r24
	eor r22,r18
	eor r23,r19
	sub r22,r24
	sbc r23,r25
	movw r30,r20
	lsl r31
	sbc r30,r30
	mov r31,r30
	movw r24,r30
	eor r24,r20
	eor r25,r21
	sub r24,r30
	sbc r25,r31
	swap r24
	lsr r24
	andi r24,lo8(7)
	mov r30,r22
	swap r30
	lsr r30
	lsr r30
	andi r30,lo8(3)
	ldi r31,0
	ldi r25,lo8(4)
	mul r24,r25
	add r30,r0
	adc r31,r1
	clr __zero_reg__
	subi r30,lo8(-(gun_quadrant_aim))
	sbci r31,hi8(-(gun_quadrant_aim))
/* #APP */
 ;  532 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	sbrs r22,5
	swap r24
.L59:
	andi r24,lo8(15)
	sbrs r19,7
	rjmp .L53
	ldi r25,lo8(6)
	sub r25,r24
	mov r24,r25
	sbrc r21,7
	rjmp .L54
	rjmp .L55
.L53:
	sbrs r21,7
	rjmp .L56
.L54:
	ldi r25,lo8(12)
	sub r25,r24
	mov r24,r25
.L56:
	cpi r24,lo8(12)
	brne .L55
	ldi r24,0
.L55:
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	gun_angle, .-gun_angle
	.section	.text.free_enemy.part.6,"ax",@progbits
	.type	free_enemy.part.6, @function
free_enemy.part.6:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r18,0
.L63:
	ldi r19,lo8(15)
	mul r18,r19
	movw r24,r0
	clr __zero_reg__
	movw r30,r24
	subi r30,lo8(-(jungle_game))
	sbci r31,hi8(-(jungle_game))
	ldd r19,Z+35
	andi r19,lo8(-96)
	cpi r19,lo8(-96)
	breq .L61
	subi r24,lo8(-(jungle_game+23))
	sbci r25,hi8(-(jungle_game+23))
	ret
.L61:
	subi r18,lo8(-(1))
	cpi r18,lo8(7)
	brne .L63
	ldi r24,0
	ldi r25,0
	ret
	.size	free_enemy.part.6, .-free_enemy.part.6
	.section	.text.claim_slot,"ax",@progbits
	.type	claim_slot, @function
claim_slot:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	mov r28,r24
	mov r29,r22
	mov r24,r22
	call slot_of
	cpi r24,lo8(16)
	brsh .L72
	sbrc r29,7
	rjmp .L72
	mov r30,r24
	ldi r31,0
	subi r30,lo8(-(jungle_game+343))
	sbci r31,hi8(-(jungle_game+343))
	st Z,__zero_reg__
	rjmp .L72
.L88:
	cpi r18,lo8(12)
	brlo .L86
.L68:
	ldi r24,lo8(-1)
	add r24,r28
	tst r28
	breq .L87
	mov r28,r24
.L72:
	mov r30,r28
	ldi r31,0
	movw r22,r30
	subi r22,lo8(-(jungle_game+343))
	sbci r23,hi8(-(jungle_game+343))
	movw r30,r22
	ld r18,Z
	cpse r18,__zero_reg__
	rjmp .L88
	rjmp .L67
.L86:
	mov r24,r18
	ldi r25,0
	cpi r18,lo8(8)
	brlo .L69
	adiw r24,2
	ldi r18,lo8(11)
	mul r18,r24
	movw r26,r0
	mul r18,r25
	add r27,r0
	clr __zero_reg__
	subi r26,lo8(-(jungle_game+138))
	sbci r27,hi8(-(jungle_game+138))
	ld r24,X
	rjmp .L85
.L69:
	sbiw r24,1
	ldi r20,lo8(15)
	mul r20,r24
	movw r18,r0
	mul r20,r25
	add r19,r0
	clr __zero_reg__
	movw r24,r18
	subi r24,lo8(-(jungle_game))
	sbci r25,hi8(-(jungle_game))
	movw r30,r24
	ldd r24,Z+33
.L85:
	sbrc r24,7
	neg r24
	subi r24,lo8(-(-1))
	rol r24
	clr r24
	rol r24
	breq .L68
.L67:
	movw r30,r22
	st Z,r29
	rjmp .L71
.L87:
	ldi r28,lo8(-1)
.L71:
	mov r24,r28
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	claim_slot, .-claim_slot
	.section	.text.claim_blast,"ax",@progbits
	.type	claim_blast, @function
claim_blast:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	mov r29,r24
	subi r22,lo8(-(-128))
	ldi r24,lo8(15)
	call claim_slot
	mov r28,r24
	cpi r24,lo8(16)
	brsh .L89
	mov r24,r29
	call slot_of
	cp r24,r28
	brsh .L89
	mov r30,r28
	ldi r31,0
	subi r30,lo8(-(jungle_game+343))
	sbci r31,hi8(-(jungle_game+343))
	ld r24,Z
	subi r24,lo8(-(1))
	st Z,r24
.L89:
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	claim_blast, .-claim_blast
	.section	.text.place_shot,"ax",@progbits
	.type	place_shot, @function
place_shot:
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	movw r14,r24
	mov r28,r22
	mov r17,r20
	ldi r22,lo8(-2)
	add r22,r28
	ldi r24,lo8(15)
	call claim_slot
	mov r16,r24
	ldi r24,0
	cpi r16,lo8(16)
	brsh .L92
	ldi r24,lo8(11)
	mul r24,r28
	movw r28,r0
	clr __zero_reg__
	subi r28,lo8(-(jungle_game+128))
	sbci r29,hi8(-(jungle_game+128))
	movw r30,r28
	0:
	st Z+,__zero_reg__
	dec r24
	brne 0b
	movw r18,r14
	subi r18,lo8(jungle_game+23)
	sbci r19,hi8(jungle_game+23)
	ldi r20,lo8(-17)
	ldi r21,lo8(-18)
	mul r18,r20
	movw r24,r0
	mul r18,r21
	add r25,r0
	mul r19,r20
	add r25,r0
	clr r1
	subi r24,lo8(-(1))
	call slot_of
	cp r24,r16
	brlo .L95
	ldi r24,0
	rjmp .L93
.L95:
	ldi r24,lo8(64)
.L93:
	ori r17,lo8(-128)
	or r24,r17
	std Y+10,r24
	ldi r24,lo8(1)
.L92:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(6)
	jmp __epilogue_restores__ + ((18 - 6) * 2)
	.size	place_shot, .-place_shot
	.section	.text.new_soldier,"ax",@progbits
	.type	new_soldier, @function
new_soldier:
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	mov r16,r24
	mov r15,r22
	ldi r22,lo8(3)
.L97:
	mov r24,r22
.L98:
	ldi r17,lo8(15)
	mul r17,r24
	movw r28,r0
	clr __zero_reg__
	movw r30,r28
	subi r30,lo8(-(jungle_game))
	sbci r31,hi8(-(jungle_game))
	ldd r25,Z+33
	ldi r22,lo8(1)
	add r22,r24
	tst r25
	breq .L105
	ldi r24,0
	cpi r22,lo8(7)
	breq .L98
	cpi r22,lo8(3)
	brne .L97
	rjmp .L96
.L105:
	ldi r24,lo8(6)
	call claim_slot
	cpi r24,lo8(7)
	brsh .L96
	movw r30,r28
	subi r30,lo8(-(jungle_game+23))
	sbci r31,hi8(-(jungle_game+23))
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r17
	brne 0b
	ldi r24,lo8(1)
	std Z+10,r24
	ldi r24,lo8(-127)
	std Z+13,r24
	std Z+11,r15
	lds r18,jungle_game+340
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	add r24,r18
	adc r25,__zero_reg__
	std Z+1,r25
	st Z,r24
	lds r24,jungle_game+341
	ldi r25,0
	std Z+3,r25
	std Z+2,r24
	std Z+12,r16
.L96:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(5)
	jmp __epilogue_restores__ + ((18 - 5) * 2)
	.size	new_soldier, .-new_soldier
	.section	.text.fire_bullet,"ax",@progbits
	.type	fire_bullet, @function
fire_bullet:
	ldi r26,0
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 14) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 14 */
.L__stack_usage = 14
	movw r16,r24
	movw r30,r24
	ldd r12,Z+11
	ldd r24,Z+7
	tst r24
	breq .L107
	ldi r24,lo8(-4)
	add r24,r12
	cpi r24,lo8(2)
	brsh .L107
	ldi r29,lo8(11)
	mov r12,r29
.L107:
	ldi r28,lo8(5)
	mov r8,r28
	ldi r31,hi8(jungle_game)
	cpi r16,lo8(jungle_game)
	cpc r17,r31
	brne .L108
	mov r8,__zero_reg__
.L108:
	movw r30,r16
	ldd r24,Z+18
	ldi r26,lo8(5)
	mov r6,r26
	cpi r24,lo8(3)
	breq .L109
	ldi r27,lo8(4)
	mov r6,r27
	cpi r24,lo8(4)
	breq .L109
	clr r6
	inc r6
.L109:
	mov r25,r24
	andi r25,lo8(-3)
	ldi r31,lo8(4)
	mov r9,r31
	cpi r25,lo8(1)
	brne .L110
	ldi r30,lo8(5)
	mov r9,r30
.L110:
	lds r25,jungle_game+326
	cpi r25,lo8(1)
	brne .L111
	cpi r24,lo8(1)
	breq .L137
	cpi r24,lo8(3)
	brne .L111
	ldi r23,lo8(10)
	mov r9,r23
	rjmp .L111
.L137:
	ldi r22,lo8(6)
	mov r9,r22
.L111:
	mov r7,r8
	mov r13,__zero_reg__
.L112:
	mov r18,r7
	ldi r19,0
	mov r24,r9
	ldi r25,0
	add r24,r8
	adc r25,__zero_reg__
	cp r18,r24
	cpc r19,r25
	brlt .+2
	rjmp .L131
	ldi r24,lo8(11)
	mul r24,r18
	movw r28,r0
	mul r24,r19
	add r29,r0
	clr __zero_reg__
	subi r28,lo8(-(jungle_game+128))
	sbci r29,hi8(-(jungle_game+128))
	ldd r24,Y+10
	cpse r24,__zero_reg__
	rjmp .L113
	ldi r24,lo8(1)
	std Y+10,r24
	mov r14,r12
	mov r15,__zero_reg__
	movw r24,r14
	lsl r24
	rol r25
	movw r30,r16
	ldd r18,Z+7
	sbrc r18,7
	neg r18
	neg r18
	rol r18
	clr r18
	rol r18
	ldi r20,lo8(24)
	movw r30,r24
	mul r20,r18
	add r30,r0
	adc r31,r1
	clr __zero_reg__
	subi r30,lo8(-(bullet_origin))
	sbci r31,hi8(-(bullet_origin))
/* #APP */
 ;  147 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r26,r16
	ld r18,X+
	ld r19,X
	add r18,r30
	adc r19,__zero_reg__
	sbrc r30,7
	dec r19
	std Y+1,r19
	st Y,r18
	movw r30,r16
	ldd r18,Z+7
	sbrc r18,7
	neg r18
	neg r18
	rol r18
	clr r18
	rol r18
	movw r30,r24
	mul r20,r18
	add r30,r0
	adc r31,r1
	clr __zero_reg__
	subi r30,lo8(-(bullet_origin+1))
	sbci r31,hi8(-(bullet_origin+1))
/* #APP */
 ;  148 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r20, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r16
	ldd r18,Z+2
	ldd r19,Z+3
	add r18,r20
	adc r19,__zero_reg__
	sbrc r20,7
	dec r19
	std Y+3,r19
	std Y+2,r18
	ldd r18,Z+18
	cpi r18,lo8(3)
	brne .L114
	movw r30,r14
	subi r30,lo8(-(spread_aim))
	sbci r31,hi8(-(spread_aim))
/* #APP */
 ;  150 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	mov r30,r13
	ldi r31,0
	subi r30,lo8(-(fan.2139))
	sbci r31,hi8(-(fan.2139))
/* #APP */
 ;  150 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	add r30,r24
	andi r30,lo8(31)
	mov r11,r30
	movw r30,r16
	ldd r22,Z+19
	sbrc r22,7
	neg r22
	neg r22
	rol r22
	clr r22
	rol r22
	mov r24,r11
	call spread_component
	std Y+5,r25
	std Y+4,r24
	movw r30,r16
	ldd r22,Z+19
	sbrc r22,7
	neg r22
	neg r22
	rol r22
	clr r22
	rol r22
	ldi r24,lo8(24)
	add r24,r11
	call spread_component
	std Y+7,r25
	std Y+6,r24
	rjmp .L115
.L114:
	movw r30,r24
	subi r30,lo8(-(bullet_dx))
	sbci r31,hi8(-(bullet_dx))
/* #APP */
 ;  154 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r10, Z+
	lpm r11, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+5,r11
	std Y+4,r10
	movw r30,r24
	subi r30,lo8(-(bullet_dy))
	sbci r31,hi8(-(bullet_dy))
/* #APP */
 ;  155 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+7,r19
	std Y+6,r18
	movw r30,r16
	ldd r24,Z+19
	cpse r24,__zero_reg__
	rjmp .L116
	ldd r24,Z+18
	cpi r24,lo8(4)
	brne .L115
.L116:
	ldi r30,lo8(3)
	ldi r31,0
	movw r24,r10
	movw r22,r30
	call __divmodhi4
	add r10,r22
	adc r11,r23
	std Y+5,r11
	std Y+4,r10
	movw r24,r18
	movw r22,r30
	call __divmodhi4
	add r18,r22
	adc r19,r23
	std Y+7,r19
	std Y+6,r18
.L115:
	movw r30,r16
	ldd r24,Z+18
	cpi r24,lo8(4)
	brne .L117
	mov r24,r13
	lsl r24
	add r24,r13
	subi r24,lo8(-(6))
	std Y+10,r24
	rjmp .L118
.L117:
	cpi r24,lo8(2)
	breq .+2
	rjmp .L118
	ldd r18,Y+4
	ldd r19,Y+5
	mov r31,r19
	lsl r31
	adc r18,__zero_reg__
	adc r19,__zero_reg__
	asr r19
	ror r18
	std Y+5,r19
	std Y+4,r18
	ldd r24,Y+6
	ldd r25,Y+7
	sbrc r25,7
	adiw r24,1
	asr r25
	ror r24
	std Y+7,r25
	std Y+6,r24
	std Y+9,__zero_reg__
	std Y+8,__zero_reg__
	movw r30,r14
	subi r30,lo8(-(phases.2165))
	sbci r31,hi8(-(phases.2165))
/* #APP */
 ;  164 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r26, Z
	
 ;  0 "" 2
/* #NOAPP */
	cp r18,__zero_reg__
	cpc r19,__zero_reg__
	breq .L138
	ldi r30,lo8(11)
	sbiw r24,0
	brne .L119
.L138:
	ldi r30,lo8(16)
.L119:
	ldi r20,lo8(10)
	cp r12,r20
	breq .L140
	ldi r27,lo8(4)
	cp r27,r12
	brsh .L140
	ldi r27,lo8(32)
	rjmp .L120
.L140:
	ldi r27,0
.L120:
	cp r18,__zero_reg__
	cpc r19,__zero_reg__
	breq .L122
	ld r22,Y
	ldd r23,Y+1
	mov r20,r30
	ldi r21,0
	sbrs r19,7
	rjmp .L124
	neg r21
	neg r20
	sbc r21,__zero_reg__
.L124:
	add r20,r22
	adc r21,r23
	std Y+1,r21
	st Y,r20
.L122:
	sbiw r24,0
	breq .L125
	ldd r18,Y+2
	ldd r19,Y+3
	mov r20,r30
	ldi r21,0
	sbrs r25,7
	rjmp .L126
	clr r24
	clr r25
	sub r24,r20
	sbc r25,r21
	rjmp .L127
.L126:
	movw r24,r20
.L127:
	add r24,r18
	adc r25,r19
	std Y+3,r25
	std Y+2,r24
.L125:
	ldi r24,lo8(-1)
	cpse r27,__zero_reg__
	ldi r24,lo8(1)
.L128:
	add r24,r26
	mov r30,r24
	ldi r31,0
	andi r30,15
	clr r31
	subi r30,lo8(-(amounts.2130))
	sbci r31,hi8(-(amounts.2130))
/* #APP */
 ;  129 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ld r18,Y
	ldd r19,Y+1
	add r18,r30
	adc r19,__zero_reg__
	sbrc r30,7
	dec r19
	std Y+1,r19
	st Y,r18
	subi r24,lo8(-(-4))
	mov r30,r24
	ldi r31,0
	andi r30,15
	clr r31
	subi r30,lo8(-(amounts.2130))
	sbci r31,hi8(-(amounts.2130))
/* #APP */
 ;  129 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldd r24,Y+2
	ldd r25,Y+3
	add r24,r30
	adc r25,__zero_reg__
	sbrc r30,7
	dec r25
	std Y+3,r25
	std Y+2,r24
	ori r26,lo8(16)
	or r27,r26
	std Y+10,r27
.L118:
	movw r30,r16
	ldd r24,Z+12
	tst r24
	breq .L129
	andi r24,lo8(12)
	cpi r24,lo8(4)
	brne .L130
.L129:
	ldi r24,lo8(16)
	movw r30,r16
	std Z+14,r24
.L130:
	ldd r24,Y+10
	ori r24,lo8(-128)
	std Y+10,r24
	lds r24,jungle_game+288
	lds r25,jungle_game+288+1
	adiw r24,1
	sts jungle_game+288+1,r25
	sts jungle_game+288,r24
	lds r24,jungle_game+334
	ori r24,lo8(1)
	sts jungle_game+334,r24
	inc r13
	cp r6,r13
	breq .L131
.L113:
	inc r7
	rjmp .L112
.L131:
	mov r24,r13
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(14)
	jmp __epilogue_restores__ + ((18 - 14) * 2)
	.size	fire_bullet, .-fire_bullet
	.section	.text.place_enemy,"ax",@progbits
	.type	place_enemy, @function
place_enemy:
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	movw r14,r22
	mov r17,r20
	mov r16,r18
	ldi r25,0
.L162:
	ldi r18,lo8(15)
	mul r25,r18
	movw r28,r0
	clr __zero_reg__
	movw r30,r28
	subi r30,lo8(-(jungle_game))
	sbci r31,hi8(-(jungle_game))
	ldd r18,Z+33
	cpse r18,__zero_reg__
	rjmp .L160
	subi r28,lo8(-(jungle_game+23))
	sbci r29,hi8(-(jungle_game+23))
	rjmp .L161
.L160:
	subi r25,lo8(-(1))
	cpi r25,lo8(7)
	brne .L162
	tst r24
	breq .L165
	call free_enemy.part.6
	movw r28,r24
	or r24,r25
	breq .L163
.L161:
	movw r18,r28
	subi r18,lo8(jungle_game+23)
	sbci r19,hi8(jungle_game+23)
	ldi r24,lo8(-17)
	ldi r25,lo8(-18)
	mul r18,r24
	movw r22,r0
	mul r18,r25
	add r23,r0
	mul r19,r24
	add r23,r0
	clr r1
	subi r22,lo8(-(1))
	ldi r24,lo8(15)
	call claim_slot
	cpi r24,lo8(16)
	brsh .L165
	ldi r24,lo8(15)
	movw r30,r28
	0:
	st Z+,__zero_reg__
	dec r24
	brne 0b
	ldi r24,lo8(1)
	std Y+10,r24
	std Y+1,r15
	st Y,r14
	mov r20,r17
	ldi r21,0
	std Y+3,r21
	std Y+2,r20
	std Y+12,r16
	rjmp .L163
.L165:
	ldi r28,0
	ldi r29,0
.L163:
	movw r24,r28
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(6)
	jmp __epilogue_restores__ + ((18 - 6) * 2)
	.size	place_enemy, .-place_enemy
	.section	.text.enemy_fire.part.7,"ax",@progbits
	.type	enemy_fire.part.7, @function
enemy_fire.part.7:
	ldi r26,0
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 8) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 8 */
.L__stack_usage = 8
	movw r12,r22
	movw r14,r20
	mov r17,r18
	ldi r22,lo8(10)
.L171:
	ldi r18,lo8(11)
	mul r22,r18
	movw r28,r0
	clr __zero_reg__
	subi r28,lo8(-(jungle_game+128))
	sbci r29,hi8(-(jungle_game+128))
	ldd r18,Y+10
	tst r18
	breq .L170
	subi r22,lo8(-(1))
	cpi r22,lo8(14)
	brne .L171
	ldi r24,0
	rjmp .L172
.L170:
	ldi r20,lo8(2)
	call place_shot
	tst r24
	brne .+2
	rjmp .L172
	std Y+1,r13
	st Y,r12
	std Y+3,r15
	std Y+2,r14
	mov r24,r17
	cpi r17,lo8(12)
	brlo .L173
	ldi r24,lo8(-12)
	add r24,r17
.L173:
	cpi r24,lo8(7)
	brlo .L174
	ldi r25,lo8(12)
	sub r25,r24
	mov r24,r25
.L174:
	ldi r25,0
	lsl r24
	rol r25
	movw r30,r24
	subi r30,lo8(-(components.2367+1))
	sbci r31,hi8(-(components.2367+1))
/* #APP */
 ;  473 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r18, Z
	
 ;  0 "" 2
/* #NOAPP */
	mov r20,r18
	ldi r21,0
	cpi r16,lo8(5)
	brne .L175
	mov r22,r18
	lsr r22
	mov r30,r18
	lsr r30
	lsr r30
	lsr r30
	mov r18,r30
	ldi r19,0
	add r18,r22
	adc r19,__zero_reg__
	rjmp .L176
.L175:
	mov r30,r18
	cpi r16,lo8(4)
	brne .L177
	lsr r30
	rjmp .L187
.L177:
	lsr r30
	lsr r30
.L187:
	mov r18,r30
	ldi r19,0
.L176:
	add r18,r20
	adc r19,r21
	std Y+5,r19
	std Y+4,r18
	movw r30,r24
	subi r30,lo8(-(components.2367))
	sbci r31,hi8(-(components.2367))
/* #APP */
 ;  474 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	mov r20,r24
	ldi r21,0
	cpi r16,lo8(5)
	brne .L178
	mov r22,r24
	lsr r22
	lsr r24
	lsr r24
	lsr r24
	ldi r25,0
	movw r30,r24
	add r30,r22
	adc r31,__zero_reg__
	rjmp .L179
.L178:
	cpi r16,lo8(4)
	brne .L180
	lsr r24
	rjmp .L188
.L180:
	lsr r24
	lsr r24
.L188:
	mov r30,r24
	ldi r31,0
.L179:
	add r30,r20
	adc r31,r21
	std Y+7,r31
	std Y+6,r30
	ldi r24,lo8(-7)
	add r24,r17
	cpi r24,lo8(11)
	brsh .L181
	neg r19
	neg r18
	sbc r19,__zero_reg__
	std Y+5,r19
	std Y+4,r18
.L181:
	cpi r17,lo8(13)
	brlo .L183
	neg r31
	neg r30
	sbc r31,__zero_reg__
	std Y+7,r31
	std Y+6,r30
.L183:
	ldi r24,lo8(1)
.L172:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(8)
	jmp __epilogue_restores__ + ((18 - 8) * 2)
	.size	enemy_fire.part.7, .-enemy_fire.part.7
	.section	.text.JungleEnemyIsBackground,"ax",@progbits
.global	JungleEnemyIsBackground
	.type	JungleEnemyIsBackground, @function
JungleEnemyIsBackground:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	ldd r24,Z+12
	andi r24,lo8(-80)
	sbrc r24,5
	rjmp .L191
	cpi r24,lo8(16)
	breq .L191
	ldi r24,0
	ret
.L191:
	ldi r24,lo8(1)
	ret
	.size	JungleEnemyIsBackground, .-JungleEnemyIsBackground
	.section	.text.wreck,"ax",@progbits
	.type	wreck, @function
wreck:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r16,r24
	movw r30,r24
	ldd r28,Z+12
	mov r29,r28
	andi r29,lo8(-80)
	call JungleEnemyIsBackground
	tst r24
	breq .L200
	cpi r29,lo8(-80)
	brne .L193
.L200:
	movw r30,r16
	std Z+10,__zero_reg__
	rjmp .L192
.L193:
	ldi r24,lo8(3)
	movw r30,r16
	std Z+10,r24
	cpi r29,lo8(-96)
	brne .L196
	ldi r24,lo8(43)
	sbrs r28,0
	rjmp .L197
	ldi r24,lo8(40)
	rjmp .L197
.L196:
	ldi r24,lo8(22)
	cpi r29,lo8(16)
	brne .L197
	mov r24,r28
	andi r24,lo8(1)
	subi r24,lo8(-(22))
.L197:
	movw r30,r16
	std Z+14,r24
.L192:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size	wreck, .-wreck
	.section	.text.update_bullets,"ax",@progbits
	.type	update_bullets, @function
update_bullets:
	ldi r26,0
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 12) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 12 */
.L__stack_usage = 12
	mov r8,r24
	mov r9,__zero_reg__
.L226:
	ldi r24,lo8(11)
	mul r9,r24
	movw r28,r0
	clr __zero_reg__
	subi r28,lo8(-(jungle_game+128))
	sbci r29,hi8(-(jungle_game+128))
	ldd r17,Y+10
	tst r17
	brne .+2
	rjmp .L202
	cpi r17,lo8(3)
	brne .L203
	ldd r24,Y+4
	ldd r25,Y+5
	sbiw r24,1
	std Y+5,r25
	std Y+4,r24
	or r24,r25
	breq .+2
	rjmp .L202
	rjmp .L217
.L203:
	mov r24,r17
	andi r24,lo8(127)
	ldi r25,lo8(-6)
	add r25,r24
	cpi r25,lo8(10)
	brsh .L204
	subi r24,lo8(-(-1))
	rjmp .L307
.L204:
	mov r14,r17
	mov r15,__zero_reg__
	sbrs r17,6
	rjmp .L205
	sbrs r17,7
	rjmp .L206
.L307:
	std Y+10,r24
	rjmp .L202
.L206:
	andi r17,lo8(63)
	std Y+10,r17
	ld r24,Y
	ldd r25,Y+1
	add r24,r8
	adc r25,__zero_reg__
	std Y+1,r25
	st Y,r24
	rjmp .L207
.L205:
	ld r18,Y
	ldd r19,Y+1
	sbrs r17,7
	rjmp .L208
	std Y+10,r24
	subi r24,lo8(-(-2))
	andi r24,lo8(-3)
	brne .+2
	rjmp .L207
	add r18,r8
	adc r19,__zero_reg__
	std Y+1,r19
	st Y,r18
	rjmp .L207
.L208:
	movw r12,r14
	ldi r25,32
	and r12,r25
	clr r13
	ldi r24,lo8(-1)
	sbrc r17,5
	ldi r24,lo8(1)
.L209:
	movw r10,r14
	ldi r26,16
	and r10,r26
	clr r11
	sbrs r14,4
	rjmp .L210
	add r24,r17
	mov r30,r24
	ldi r31,0
	andi r30,15
	clr r31
	subi r30,lo8(-(amounts.2130))
	sbci r31,hi8(-(amounts.2130))
/* #APP */
 ;  129 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	sub r18,r30
	sbc r19,__zero_reg__
	sbrc r30,7
	inc r19
	std Y+1,r19
	st Y,r18
	subi r24,lo8(-(-4))
	mov r30,r24
	ldi r31,0
	andi r30,15
	clr r31
	subi r30,lo8(-(amounts.2130))
	sbci r31,hi8(-(amounts.2130))
/* #APP */
 ;  129 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldd r24,Y+2
	ldd r25,Y+3
	sub r24,r30
	sbc r25,__zero_reg__
	sbrc r30,7
	inc r25
	std Y+3,r25
	std Y+2,r24
.L210:
	cpi r17,lo8(4)
	brne .L211
	ldd r24,Y+2
	ldd r25,Y+3
	cpi r24,-48
	cpc r25,__zero_reg__
	brlt .L211
	ldd r24,Y+6
	ldd r25,Y+7
	sbiw r24,1
	std Y+7,r25
	std Y+6,r24
	or r24,r25
	breq .+2
	rjmp .L207
	std Y+10,__zero_reg__
	rjmp .L207
.L211:
	ldd r20,Y+4
	ldd r21,Y+5
	movw r22,r28
	subi r22,-8
	sbci r23,-1
	ld r24,Y
	ldd r25,Y+1
	call integrate
	std Y+1,r25
	st Y,r24
	ldd r20,Y+6
	ldd r21,Y+7
	movw r22,r28
	subi r22,-9
	sbci r23,-1
	ldd r24,Y+2
	ldd r25,Y+3
	call integrate
	std Y+3,r25
	std Y+2,r24
	cpi r17,lo8(4)
	brne .L212
	ldi r18,lo8(18)
	ldi r19,0
	cpi r24,-48
	cpc r25,__zero_reg__
	brge .L306
	ldd r18,Y+6
	ldd r19,Y+7
	subi r18,-20
	sbci r19,-1
.L306:
	std Y+7,r19
	std Y+6,r18
.L212:
	cp r10,__zero_reg__
	cpc r11,__zero_reg__
	breq .L207
	movw r30,r14
	andi r30,15
	clr r31
	subi r30,lo8(-(amounts.2130))
	sbci r31,hi8(-(amounts.2130))
/* #APP */
 ;  129 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ld r18,Y
	ldd r19,Y+1
	add r18,r30
	adc r19,__zero_reg__
	sbrc r30,7
	dec r19
	std Y+1,r19
	st Y,r18
	ldi r30,lo8(-4)
	add r30,r17
	ldi r31,0
	andi r30,15
	clr r31
	subi r30,lo8(-(amounts.2130))
	sbci r31,hi8(-(amounts.2130))
/* #APP */
 ;  129 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	add r24,r30
	adc r25,__zero_reg__
	sbrc r30,7
	dec r25
	std Y+3,r25
	std Y+2,r24
	mov r24,r17
	andi r24,lo8(48)
	ldi r25,lo8(1)
	cp r12,__zero_reg__
	cpc r13,__zero_reg__
	breq .L214
	ldi r25,lo8(-1)
.L214:
	add r17,r25
	andi r17,lo8(15)
	or r17,r24
	std Y+10,r17
.L207:
	ldd r20,Y+10
	subi r20,lo8(-(-2))
	andi r20,lo8(-3)
	ld r24,Y
	ldd r25,Y+1
	lds r18,jungle_game+282
	lds r19,jungle_game+282+1
	cpse r20,__zero_reg__
	rjmp .L215
	sbiw r24,8
	sub r24,r18
	sbc r25,r19
	cpi r24,-8
	cpc r25,__zero_reg__
	brsh .L260
	ldd r24,Y+2
	ldd r25,Y+3
	cpi r24,-24
	cpc r25,__zero_reg__
	brsh .L260
	ldi r24,0
	rjmp .L216
.L260:
	ldi r24,lo8(1)
.L216:
	cpse r24,__zero_reg__
	rjmp .L217
	ldi r17,0
	rjmp .L218
.L215:
	movw r20,r18
	subi r20,-5
	sbci r21,-1
	cp r24,r20
	cpc r25,r21
	brlo .L263
	subi r18,5
	sbci r19,-1
	cp r24,r18
	cpc r25,r19
	brsh .L263
	ldd r24,Y+2
	ldd r25,Y+3
	sbiw r24,5
	cpi r24,-29
	cpc r25,__zero_reg__
	brsh .L263
	ldi r24,0
	rjmp .L219
.L263:
	ldi r24,lo8(1)
.L219:
	tst r24
	breq .L202
.L217:
	std Y+10,__zero_reg__
	rjmp .L202
.L310:
	ldd r24,Y+10
	tst r24
	breq .L202
	ldi r18,lo8(jungle_game)
	mov r14,r18
	ldi r18,hi8(jungle_game)
	mov r15,r18
	tst r17
	breq .L220
	ldi r25,lo8(jungle_game+301)
	mov r14,r25
	ldi r25,hi8(jungle_game+301)
	mov r15,r25
.L220:
	movw r30,r14
	ldd r25,Z+13
	tst r25
	breq .L309
.L221:
	subi r17,lo8(-(1))
.L218:
	lds r24,jungle_game+326
	cp r17,r24
	brlo .L310
	rjmp .L202
.L309:
	ldd r25,Z+15
	cpse r25,__zero_reg__
	rjmp .L221
	ldi r16,lo8(3)
	cpi r24,lo8(4)
	brne .L222
	ldi r16,lo8(2)
.L222:
	lds r18,jungle_game+324
	cpse r17,__zero_reg__
	rjmp .L224
	lds r18,jungle_game+292
.L224:
	ldd r20,Y+2
	ldd r21,Y+3
	ld r22,Y
	ldd r23,Y+1
	movw r24,r14
	call player_collision
	tst r24
	breq .L221
	std Y+10,__zero_reg__
	movw r24,r14
	call kill_player
	rjmp .L221
.L202:
	inc r9
	ldi r31,lo8(14)
	cpse r9,r31
	rjmp .L226
	mov r15,__zero_reg__
.L255:
	ldi r24,lo8(15)
	mul r15,r24
	movw r28,r0
	clr __zero_reg__
	subi r28,lo8(-(jungle_game+23))
	sbci r29,hi8(-(jungle_game+23))
	ldd r24,Y+10
	cpi r24,lo8(1)
	breq .+2
	rjmp .L227
	ldd r17,Y+12
	andi r17,lo8(-80)
	cpi r17,lo8(48)
	breq .L228
	movw r24,r28
	call enemy_vulnerable
	tst r24
	brne .+2
	rjmp .L227
	cpi r17,lo8(-112)
	brne .L228
	ldd r24,Y+13
	sbrs r24,7
	rjmp .L227
.L228:
	ld r18,Y
	ldd r19,Y+1
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	movw r20,r18
	sub r20,r24
	sbc r21,r25
	cpi r20,-1
	cpc r21,__zero_reg__
	breq .+4
	brlo .+2
	rjmp .L227
	mov r26,r24
	mov r19,r18
	sub r19,r24
	cpi r17,lo8(16)
	brne .L229
	subi r19,lo8(-(-1))
	rjmp .L230
.L229:
	cpi r17,lo8(-96)
	brlo .L230
	subi r19,lo8(-(1))
.L230:
	mov r24,r17
	andi r24,lo8(-17)
	breq .L270
	ldi r23,lo8(1)
	cpi r17,lo8(-128)
	brne .L231
.L270:
	ldi r23,0
.L231:
	ldi r24,lo8(10)
.L233:
	ldi r22,lo8(-1)
	add r22,r24
	tst r24
	brne .+2
	rjmp .L227
	ldi r25,lo8(11)
	mul r22,r25
	movw r30,r0
	clr __zero_reg__
	subi r30,lo8(-(jungle_game+128))
	sbci r31,hi8(-(jungle_game+128))
	ldd r18,Z+10
	cp __zero_reg__,r18
	brlt .+2
	rjmp .L234
	cpi r18,lo8(3)
	brne .+2
	rjmp .L234
	ldi r24,lo8(-6)
	add r24,r18
	cpi r24,lo8(10)
	brsh .+2
	rjmp .L234
	ld r24,Z
	subi r24,lo8(-(10))
	sub r24,r26
	sub r24,r19
	cpi r24,lo8(22)
	brlo .+2
	rjmp .L234
	ldd r24,Z+2
	ldd r25,Z+3
	ldd r20,Y+2
	ldd r21,Y+3
	sub r24,r20
	sbc r25,r21
	sbiw r24,1
	ldi r20,lo8(18)
	ldi r21,0
	tst r23
	breq .L235
	ldi r20,lo8(11)
	ldi r21,0
.L235:
	add r24,r20
	adc r25,r21
	ldi r20,lo8(36)
	ldi r21,0
	tst r23
	breq .L236
	ldi r20,lo8(22)
	ldi r21,0
.L236:
	cp r24,r20
	cpc r25,r21
	brlo .+2
	rjmp .L234
	cpi r18,lo8(5)
	brne .L237
	ldi r24,lo8(5)
	ldi r25,0
	cpi r22,lo8(5)
	brsh .L238
	ldi r24,0
	ldi r25,0
.L238:
	ldi r18,lo8(11)
	mul r18,r24
	movw r30,r0
	mul r18,r25
	add r31,r0
	clr __zero_reg__
	subi r30,lo8(-(jungle_game+128))
	sbci r31,hi8(-(jungle_game+128))
.L239:
	ldd r24,Z+10
	cpi r24,lo8(5)
	breq .L237
	adiw r30,11
	rjmp .L239
.L237:
	ldi r24,lo8(6)
	ldi r25,0
	std Z+5,r25
	std Z+4,r24
	ldi r24,lo8(3)
	std Z+10,r24
	cpi r17,lo8(48)
	brne .L241
	movw r24,r28
	call enemy_vulnerable
	tst r24
	brne .+2
	rjmp .L227
	rjmp .L242
.L241:
	cpi r17,lo8(-112)
	brne .L242
	ldi r24,lo8(-125)
	std Y+13,r24
	ldd r24,Y+12
	andi r24,lo8(-65)
	std Y+12,r24
	rjmp .L227
.L242:
	movw r24,r28
	call JungleEnemyIsBackground
	tst r24
	brne .+2
	rjmp .L243
	ldd r24,Y+6
	ldd r25,Y+7
	sbiw r24,1
	std Y+7,r25
	std Y+6,r24
	cp __zero_reg__,r24
	cpc __zero_reg__,r25
	brge .+2
	rjmp .L227
	cpi r17,lo8(48)
	breq .+2
	rjmp .L244
	ldi r24,0
.L248:
	ldi r26,lo8(15)
	mul r24,r26
	movw r16,r0
	clr __zero_reg__
	movw r30,r16
	subi r30,lo8(-(jungle_game))
	sbci r31,hi8(-(jungle_game))
	ldd r25,Z+33
	cpse r25,__zero_reg__
	rjmp .L245
	subi r16,lo8(-(jungle_game+23))
	sbci r17,hi8(-(jungle_game+23))
	movw r18,r28
	subi r18,lo8(jungle_game+23)
	sbci r19,hi8(jungle_game+23)
	ldi r24,lo8(-17)
	mov r12,r24
	ldi r24,lo8(-18)
	mov r13,r24
	mul r18,r12
	movw r24,r0
	mul r18,r13
	add r25,r0
	mul r19,r12
	add r25,r0
	clr r1
	subi r24,lo8(-(1))
	call slot_of
	movw r18,r16
	subi r18,lo8(jungle_game+23)
	sbci r19,hi8(jungle_game+23)
	cpi r24,lo8(16)
	brsh .L247
	mov r30,r24
	ldi r31,0
	subi r30,lo8(-(jungle_game+343))
	sbci r31,hi8(-(jungle_game+343))
	mul r18,r12
	movw r24,r0
	mul r18,r13
	add r25,r0
	mul r19,r12
	add r25,r0
	clr r1
	subi r24,lo8(-(1))
	st Z,r24
	rjmp .L247
.L245:
	subi r24,lo8(-(1))
	cpi r24,lo8(7)
	brne .L248
	movw r20,r28
	subi r20,lo8(jungle_game+23)
	sbci r21,hi8(jungle_game+23)
	ldi r18,lo8(-17)
	ldi r19,lo8(-18)
	rjmp .L308
.L247:
	ldi r24,lo8(15)
	movw r30,r28
	movw r26,r16
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	movw r30,r16
	ldd r24,Z+12
	andi r24,lo8(7)
	ori r24,lo8(-112)
	std Z+12,r24
	ldi r24,lo8(1)
	std Z+10,r24
	ldi r24,lo8(-128)
	ldi r25,0
	std Z+5,r25
	std Z+4,r24
	ldi r24,0
	ldi r25,lo8(-3)
	std Z+7,r25
	std Z+6,r24
	std Z+11,__zero_reg__
	std Z+9,__zero_reg__
	std Z+8,__zero_reg__
	ldi r24,lo8(3)
	std Z+13,r24
	ldi r20,lo8(-17)
	ldi r21,lo8(-18)
.L308:
	mul r18,r20
	movw r24,r0
	mul r18,r21
	add r25,r0
	mul r19,r20
	add r25,r0
	clr r1
	subi r24,lo8(-(1))
	ldi r22,lo8(43)
	call claim_blast
	rjmp .L251
.L244:
	cpi r17,lo8(-80)
	brne .L251
	ldi r28,lo8(jungle_game+23)
	ldi r29,hi8(jungle_game+23)
.L253:
	ldd r24,Y+10
	tst r24
	breq .L252
	movw r24,r28
	call wreck
.L252:
	adiw r28,15
	ldi r31,hi8(jungle_game+128)
	cpi r28,lo8(jungle_game+128)
	cpc r29,r31
	brlo .L253
	ldi r24,lo8(-102)
	ldi r30,lo8(jungle_game+128)
	ldi r31,hi8(jungle_game+128)
	movw r26,r30
	0:
	st X+,__zero_reg__
	dec r24
	brne 0b
	sts jungle_game+338,__zero_reg__
	ldi r24,lo8(54)
	sts jungle_game+329,r24
	lds r24,jungle_game+334
	ori r24,lo8(16)
	sts jungle_game+334,r24
	rjmp .L250
.L251:
	movw r24,r28
	call wreck
	rjmp .L250
.L243:
	ldi r24,lo8(2)
	std Y+10,r24
	ldi r24,lo8(17)
	std Y+11,r24
.L250:
	lds r24,jungle_game+286
	lds r25,jungle_game+286+1
	adiw r24,1
	sts jungle_game+286+1,r25
	sts jungle_game+286,r24
	lds r24,jungle_game+334
	ori r24,lo8(2)
	sts jungle_game+334,r24
	rjmp .L227
.L234:
	mov r24,r22
	rjmp .L233
.L227:
	inc r15
	ldi r27,lo8(7)
	cpse r15,r27
	rjmp .L255
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(12)
	jmp __epilogue_restores__ + ((18 - 12) * 2)
	.size	update_bullets, .-update_bullets
	.section	.text.JungleCollision,"ax",@progbits
.global	JungleCollision
	.type	JungleCollision, @function
JungleCollision:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r18,r24
	lds r20,jungle_game+328
	tst r20
	breq .L312
	subi r24,-128
	sbci r25,12
	cpi r24,-128
	cpc r25,__zero_reg__
	brsh .L312
	movw r30,r22
	subi r30,-112
	sbc r31,__zero_reg__
	cpi r30,64
	cpc r31,__zero_reg__
	brsh .L312
	ldi r27,5
	1:
	lsr r25
	ror r24
	dec r27
	brne 1b
	lsl r24
	ldi r25,lo8(1)
	cpi r22,-80
	cpc r23,__zero_reg__
	brge .L313
	ldi r25,0
.L313:
	add r24,r25
	cp r24,r20
	brsh .L312
	ldi r30,lo8(1)
	cpi r18,-96
	sbci r19,12
	brsh .L314
	ldi r30,0
.L314:
	ldi r24,lo8(1)
	cpi r22,-64
	cpc r23,__zero_reg__
	brge .L315
	ldi r24,0
.L315:
	and r24,r30
	ret
.L312:
	movw r24,r22
	subi r24,112
	sbc r25,__zero_reg__
	sbiw r24,32
	brsh .L317
	ldi r20,0
	ldi r30,0
	ldi r31,lo8(3)
.L321:
	mov r26,r20
	ldi r27,0
	subi r26,lo8(-(jungle_game+332))
	sbci r27,hi8(-(jungle_game+332))
	ld r24,X
	cpi r24,lo8(32)
	brlo .L318
	cp r18,r30
	cpc r19,r31
	brlo .L318
	movw r26,r30
	subi r26,-128
	sbci r27,-1
	cp r18,r26
	cpc r19,r27
	brsh .L318
	movw r26,r18
	sub r26,r30
	sbc r27,r31
	movw r30,r26
	ldi r21,5
	1:
	lsr r31
	ror r30
	dec r21
	brne 1b
	ldi r25,0
	sbiw r24,32
	ldi r26,5
	1:
	asr r25
	ror r24
	dec r26
	brne 1b
	adiw r24,1
	cp r30,r24
	cpc r31,r25
	brlo .L325
.L318:
	subi r20,lo8(-(1))
	ldi r30,lo8(32)
	ldi r31,lo8(4)
	cpi r20,lo8(2)
	brne .L321
.L317:
	subi r22,16
	sbc r23,__zero_reg__
	cpi r22,-32
	cpc r23,__zero_reg__
	brsh .L325
	cp r18,__zero_reg__
	ldi r27,13
	cpc r19,r27
	brsh .L325
	ldi r24,4
	1:
	lsr r19
	ror r18
	dec r24
	brne 1b
	ldi r25,4
	1:
	asr r23
	ror r22
	dec r25
	brne 1b
	ldi r24,lo8(52)
	mul r24,r22
	movw r30,r0
	mul r24,r23
	add r31,r0
	clr __zero_reg__
	mov r24,r18
	lsr r24
	lsr r24
	add r30,r24
	adc r31,__zero_reg__
	subi r30,lo8(-(jungle_collision))
	sbci r31,hi8(-(jungle_collision))
/* #APP */
 ;  68 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	mov r24,r30
	ldi r25,0
	andi r18,3
	clr r19
	lsl r18
	rol r19
	ldi r20,lo8(6)
	ldi r21,0
	movw r22,r20
	sub r22,r18
	sbc r23,r19
	rjmp 2f
	1:
	asr r25
	ror r24
	2:
	dec r22
	brpl 1b
	andi r24,lo8(3)
	ret
.L325:
	ldi r24,0
	ret
	.size	JungleCollision, .-JungleCollision
	.section	.text.walk,"ax",@progbits
	.type	walk, @function
walk:
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	movw r28,r24
	mov r16,r22
	lds r24,jungle_game+328
	cpi r24,lo8(8)
	brne .L348
	lds r24,jungle_game+338
	ldi r17,lo8(1)
	cpi r24,lo8(2)
	brsh .L334
.L348:
	ldi r17,0
.L334:
	ld r14,Y
	ldd r15,Y+1
	tst r17
	breq .L335
	add r14,r16
	adc r15,__zero_reg__
	sbrc r16,7
	dec r15
	std Y+1,r15
	st Y,r14
	rjmp .L354
.L335:
	ldi r24,lo8(-8)
	ldi r25,lo8(-1)
	cp __zero_reg__,r16
	brge .L337
	ldi r24,lo8(8)
	ldi r25,0
.L337:
	add r14,r24
	adc r15,r25
	ldd r22,Y+2
	ldd r23,Y+3
	movw r24,r14
	call JungleCollision
	cpi r24,lo8(3)
	brne .+2
	rjmp .L357
	ldd r22,Y+2
	ldd r23,Y+3
	subi r22,10
	sbc r23,__zero_reg__
	movw r24,r14
	call JungleCollision
	cpi r24,lo8(3)
	brne .+2
	rjmp .L357
	ld r24,Y
	ldd r25,Y+1
	lds r20,jungle_game+282
	lds r21,jungle_game+282+1
	movw r18,r24
	sub r18,r20
	sbc r19,r21
	sbrs r16,7
	rjmp .L338
	sbiw r24,1
	cpi r18,26
	cpc r19,__zero_reg__
	brsh .L366
	rjmp .L357
.L338:
	cp r20,__zero_reg__
	ldi r22,12
	cpc r21,r22
	brne .L350
	ldi r22,lo8(-112)
	ldi r23,0
	rjmp .L339
.L350:
	ldi r22,lo8(-26)
	ldi r23,0
.L339:
	cp r18,r22
	cpc r19,r23
	brsh .L357
	ldd r22,Y+13
	cpse r22,__zero_reg__
	rjmp .L340
	cpi r20,-95
	ldi r22,11
	cpc r21,r22
	brsh .L340
	ldi r30,lo8(jungle_game)
	ldi r31,hi8(jungle_game)
	ldi r22,hi8(jungle_game)
	cpi r28,lo8(jungle_game)
	cpc r29,r22
	brne .L341
	ldi r30,lo8(jungle_game+301)
	ldi r31,hi8(jungle_game+301)
.L341:
	lds r22,jungle_game+326
	cpi r22,lo8(2)
	brne .L358
	ldd r22,Z+13
	cpi r22,lo8(2)
	breq .L358
	cpi r18,-80
	cpc r19,__zero_reg__
	brsh .L345
.L340:
	adiw r24,1
.L366:
	std Y+1,r25
	st Y,r24
	rjmp .L357
.L345:
	ld r24,Z
	ldd r25,Z+1
	sub r24,r20
	sbc r25,r21
	sbiw r24,33
	brsh .L346
.L354:
	ldi r17,0
	rjmp .L357
.L358:
	cpi r18,-128
	cpc r19,__zero_reg__
	brlo .L340
.L346:
	ldi r24,lo8(1)
	sts jungle_game+342,r24
	ld r24,Y
	ldd r25,Y+1
	adiw r24,1
	std Y+1,r25
	st Y,r24
	ldi r17,lo8(1)
.L357:
	mov r24,r17
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(6)
	jmp __epilogue_restores__ + ((18 - 6) * 2)
	.size	walk, .-walk
	.section	.text.update_player.part.9,"ax",@progbits
	.type	update_player.part.9, @function
update_player.part.9:
	ldi r26,0
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 7) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 7 */
.L__stack_usage = 7
	movw r28,r24
	mov r17,r22
	mov r14,r20
	ldd r16,Y+13
	tst r16
	brne .+2
	rjmp .L368
	cpi r16,lo8(2)
	brne .+2
	rjmp .L367
	ldd r24,Y+14
	cpse r24,__zero_reg__
	rjmp .L370
	ldd r24,Y+4
	ldd r25,Y+5
	cp r24,__zero_reg__
	sbci r25,2
	brlt .L371
	ldd r22,Y+2
	ldd r23,Y+3
	subi r22,-16
	sbci r23,-1
	ld r24,Y
	ldd r25,Y+1
	call JungleCollision
	ldd r18,Y+2
	ldd r19,Y+3
	sbrs r24,0
	rjmp .L372
	andi r18,240
	subi r18,-4
	sbci r19,-1
	std Y+3,r19
	std Y+2,r18
.L436:
	ldi r24,lo8(65)
	std Y+14,r24
.L371:
	ldd r20,Y+4
	ldd r21,Y+5
	subi r20,-35
	sbci r21,-1
	std Y+5,r21
	std Y+4,r20
	movw r22,r28
	subi r22,-6
	sbci r23,-1
	ldd r24,Y+2
	ldd r25,Y+3
	call integrate
	std Y+3,r25
	std Y+2,r24
	ldd r24,Y+11
	ldi r22,lo8(-1)
	cpi r24,lo8(5)
	brlo .L373
	ldi r22,lo8(1)
.L373:
	movw r24,r28
	call walk
	rjmp .L367
.L370:
	subi r24,lo8(-(-1))
	std Y+14,r24
	cpse r24,__zero_reg__
	rjmp .L367
	ldi r24,hi8(jungle_game)
	cpi r28,lo8(jungle_game)
	cpc r29,r24
	brne .L374
	lds r24,jungle_game+294
	ldi r30,lo8(jungle_game+294)
	ldi r31,hi8(jungle_game+294)
	rjmp .L375
.L374:
	lds r24,jungle_game+325
	ldi r30,lo8(jungle_game+325)
	ldi r31,hi8(jungle_game+325)
.L375:
	tst r24
	breq .L376
	ld r24,Z
	subi r24,lo8(-(-1))
	st Z,r24
	movw r24,r28
	call spawn_player
	rjmp .L367
.L376:
	ldi r24,lo8(2)
	std Y+13,r24
	rjmp .L367
.L368:
	ldd r24,Y+21
	ldd r25,Y+22
	sbiw r24,0
	breq .L377
	sbiw r24,1
	std Y+22,r25
	std Y+21,r24
	ldi r24,lo8(2)
	std Y+15,r24
.L377:
	ldd r24,Y+15
	tst r24
	breq .L378
	subi r24,lo8(-(-1))
	std Y+15,r24
.L378:
	mov r18,r17
	andi r18,lo8(15)
	mov r15,r18
	ldd r24,Y+10
	ldi r30,0
	ldi r31,0
	tst r24
	breq .L379
	ldi r30,lo8(16)
	ldi r31,0
.L379:
	add r30,r15
	adc r31,__zero_reg__
	subi r30,lo8(-(aim_table))
	sbci r31,hi8(-(aim_table))
/* #APP */
 ;  227 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+11,r30
	cpi r30,lo8(4)
	brsh .L380
	std Y+10,__zero_reg__
	rjmp .L381
.L380:
	cpi r30,lo8(6)
	brlo .L381
	ldi r24,lo8(1)
	std Y+10,r24
.L381:
	ldd r22,Y+2
	ldd r23,Y+3
	subi r22,-16
	sbci r23,-1
	ld r24,Y
	ldd r25,Y+1
	call JungleCollision
	mov r13,r24
	ldd r24,Y+7
	cpse r24,__zero_reg__
	rjmp .L382
	ldd r24,Y+8
	cpse r24,__zero_reg__
	rjmp .L382
	ldd r24,Y+12
	cpse r24,__zero_reg__
	rjmp .L382
	cpse r13,__zero_reg__
	rjmp .L383
	ldd r24,Y+10
	cpse r24,__zero_reg__
	rjmp .L439
	ldi r24,lo8(33)
	rjmp .L384
.L439:
	ldi r24,lo8(65)
.L384:
	std Y+8,r24
	ldd r24,Y+2
	subi r24,lo8(-(20))
	std Y+9,r24
	rjmp .L382
.L383:
	ldi r24,lo8(2)
	cpse r13,r24
	rjmp .L382
	ldi r24,lo8(1)
	std Y+12,r24
.L382:
	ldd r24,Y+12
	tst r24
	breq .L479
	ldd r24,Y+11
	subi r24,lo8(-(-3))
	cpi r24,lo8(4)
	brsh .+2
	rjmp .L386
.L479:
	ldd r24,Y+18
	cpi r24,lo8(1)
	brne .L387
	ldd r24,Y+20
	sbrs r17,6
	rjmp .L388
	ldi r25,lo8(1)
	add r25,r24
	std Y+20,r25
	mov r18,r25
	ldi r19,0
	andi r18,15
	clr r19
	cpi r25,lo8(96)
	brsh .+2
	rjmp .L389
	rjmp .L534
.L388:
	andi r24,lo8(15)
	cpi r24,lo8(7)
	brsh .L528
	subi r24,lo8(-(1))
.L528:
	std Y+20,r24
	rjmp .L386
.L387:
	mov r18,r14
	cpi r24,lo8(4)
	brne .L392
	sbrs r17,6
	rjmp .L392
	ldi r24,hi8(jungle_game)
	cpi r28,lo8(jungle_game)
	cpc r29,r24
	breq .L442
	ldi r24,lo8(5)
	ldi r25,0
	rjmp .L393
.L442:
	ldi r24,0
	ldi r25,0
.L393:
	ldi r20,lo8(11)
	mul r20,r24
	movw r30,r0
	mul r20,r25
	add r31,r0
	clr __zero_reg__
	subi r30,lo8(-(jungle_game+128))
	sbci r31,hi8(-(jungle_game+128))
	ldi r25,0
	ldi r24,0
.L395:
	sbrc r18,6
	std Z+10,__zero_reg__
.L394:
	ldd r20,Z+10
	or r24,r20
	subi r25,lo8(-(1))
	adiw r30,11
	cpi r25,lo8(4)
	brne .L395
	cpse r24,__zero_reg__
	rjmp .L386
	rjmp .L526
.L392:
	sbrs r18,6
	rjmp .L386
.L526:
	movw r24,r28
	call fire_bullet
.L386:
	ldd r24,Y+8
	tst r24
	brne .+2
	rjmp .L396
	ldd r24,Y+2
	ldd r25,Y+3
	ldd r18,Y+9
	ldi r19,0
	cp r24,r18
	cpc r25,r19
	brlt .L397
	tst r13
	breq .L397
	andi r24,240
	adiw r24,4
	std Y+3,r25
	std Y+2,r24
	std Y+5,__zero_reg__
	std Y+4,__zero_reg__
	std Y+9,__zero_reg__
	std Y+8,__zero_reg__
	std Y+7,__zero_reg__
	rjmp .L529
.L397:
	ldd r20,Y+4
	ldd r21,Y+5
	subi r20,-35
	sbci r21,-1
	std Y+5,r21
	std Y+4,r20
	movw r22,r28
	subi r22,-6
	sbci r23,-1
	call integrate
	std Y+3,r25
	std Y+2,r24
	ldd r18,Y+9
	ldi r19,0
	cp r24,r18
	cpc r25,r19
	brlt .L400
	mov r18,r17
	ldi r19,0
	movw r24,r18
	andi r24,3
	clr r25
	or r24,r25
	breq .L400
	ldd r24,Y+8
	andi r24,lo8(-97)
	ldi r25,lo8(32)
	sbrc r17,1
	ldi r25,lo8(64)
.L401:
	or r24,r25
	std Y+8,r24
.L400:
	ldd r22,Y+8
	ldi r23,0
	sbrc r22,6
	rjmp .L444
	ldi r18,5
	1:
	lsr r23
	ror r22
	dec r18
	brne 1b
	andi r22,lo8(1)
	rjmp .L449
.L396:
	ldd r16,Y+7
	tst r16
	brne .+2
	rjmp .L402
	ldd r24,Y+4
	ldd r25,Y+5
	ldd r22,Y+2
	ldd r23,Y+3
	sbrc r25,7
	rjmp .L403
	cpi r25,lo8(4)
	brsh .L404
	tst r25
	breq .L405
	movw r24,r22
	andi r24,15
	clr r25
	sbiw r24,8
	brge .L405
.L404:
	tst r13
	breq .L405
	andi r22,240
	subi r22,-4
	sbci r23,-1
	std Y+3,r23
	std Y+2,r22
	std Y+5,__zero_reg__
	std Y+4,__zero_reg__
	std Y+9,__zero_reg__
	std Y+8,__zero_reg__
	std Y+7,__zero_reg__
	std Y+12,__zero_reg__
	std Y+16,__zero_reg__
	ldi r24,lo8(1)
	rjmp .L406
.L403:
	lds r24,jungle_game+328
	cpi r24,lo8(8)
	brne .L480
	lds r24,jungle_game+338
	cpi r24,lo8(2)
	brsh .L405
.L480:
	subi r22,10
	sbc r23,__zero_reg__
	ld r24,Y
	ldd r25,Y+1
	call JungleCollision
	cpi r24,lo8(3)
	brne .L405
	std Y+5,__zero_reg__
	std Y+4,__zero_reg__
.L405:
	ldd r20,Y+4
	ldd r21,Y+5
	subi r20,-35
	sbci r21,-1
	std Y+5,r21
	std Y+4,r20
	movw r22,r28
	subi r22,-6
	sbci r23,-1
	ldd r24,Y+2
	ldd r25,Y+3
	call integrate
	std Y+3,r25
	std Y+2,r24
	ldi r24,0
.L406:
	mov r18,r17
	ldi r19,0
	movw r20,r18
	andi r20,3
	clr r21
	or r20,r21
	breq .L408
	andi r16,lo8(-97)
	ldi r25,lo8(32)
	sbrc r17,1
	ldi r25,lo8(64)
.L409:
	or r16,r25
.L408:
	mov r22,r16
	ldi r23,0
	sbrc r16,6
	rjmp .L448
	ldi r25,5
	1:
	lsr r23
	ror r22
	dec r25
	brne 1b
	andi r22,lo8(1)
	rjmp .L410
.L448:
	ldi r22,lo8(-1)
.L410:
	cpse r24,__zero_reg__
	rjmp .L449
	std Y+7,r16
	rjmp .L449
.L402:
	ldd r18,Y+12
	sbrs r14,7
	rjmp .L411
	cpse r18,__zero_reg__
	rjmp .L411
	ldi r18,lo8(4)
	cpse r15,r18
	rjmp .L412
	ldd r16,Y+2
	ldd r17,Y+3
	subi r16,-32
	sbci r17,-1
	andi r16,240
.L413:
	cpi r16,-32
	cpc r17,__zero_reg__
	brge .L530
	movw r22,r16
	ld r24,Y
	ldd r25,Y+1
	call JungleCollision
	cpse r24,__zero_reg__
	rjmp .L414
	subi r16,-16
	sbci r17,-1
	rjmp .L413
.L412:
	ldd r24,Y+10
	cpse r24,__zero_reg__
	rjmp .L450
	ldi r24,lo8(17)
	rjmp .L416
.L450:
	ldi r24,lo8(-111)
.L416:
	std Y+7,r24
	ldi r24,lo8(-16)
	ldi r25,lo8(-5)
	std Y+5,r25
	std Y+4,r24
.L529:
	std Y+12,__zero_reg__
	std Y+16,__zero_reg__
.L530:
	ldi r17,0
	ldi r22,0
	rjmp .L399
.L411:
	mov r24,r17
	ldi r22,lo8(1)
	sbrc r17,0
	rjmp .L417
	ldi r22,0
	sbrc r17,1
	ldi r22,lo8(-1)
.L417:
	tst r18
	breq .L418
	sbrc r24,2
	ldi r22,0
.L418:
	mov r17,r22
	rjmp .L399
.L444:
	ldi r17,0
	ldi r22,lo8(-1)
	rjmp .L399
.L449:
	ldi r17,0
.L399:
	ldd r24,Y+12
	sbrc r24,7
	rjmp .L453
	tst r22
	breq .L453
	movw r24,r28
	call walk
	mov r20,r24
	rjmp .L419
.L453:
	ldi r20,0
.L419:
	ldd r25,Y+12
	tst r25
	brne .+2
	rjmp .L420
	ldd r22,Y+2
	ldd r23,Y+3
	sbrc r25,2
	rjmp .L421
	sbrc r25,4
	rjmp .L422
	ldd r24,Y+10
	cpse r24,__zero_reg__
	rjmp .L454
	ldi r24,lo8(-112)
	rjmp .L423
.L454:
	ldi r24,lo8(-110)
.L423:
	or r25,r24
	std Y+12,r25
	ldi r24,lo8(16)
	std Y+14,r24
	subi r22,-16
	sbci r23,-1
	std Y+3,r23
	std Y+2,r22
.L422:
	ldd r24,Y+14
	cpse r24,__zero_reg__
	rjmp .L531
	ldd r24,Y+12
	ori r24,lo8(4)
	andi r24,lo8(127)
	std Y+12,r24
	rjmp .L420
.L421:
	sbrs r25,3
	rjmp .L425
	ldd r24,Y+14
	cpse r24,__zero_reg__
	rjmp .L531
	std Y+12,__zero_reg__
	subi r22,16
	sbc r23,__zero_reg__
	std Y+3,r23
	std Y+2,r22
	std Y+16,__zero_reg__
	rjmp .L420
.L425:
	ld r24,Y
	ldd r25,Y+1
	cpse r20,__zero_reg__
	sbiw r24,1
.L427:
	call JungleCollision
	cpi r24,lo8(2)
	breq .L428
	ldd r24,Y+12
	andi r24,lo8(117)
	ori r24,lo8(-120)
	ldd r25,Y+10
	cpse r25,__zero_reg__
	ldi r25,lo8(2)
.L429:
	or r24,r25
	std Y+12,r24
	ldi r24,lo8(12)
	rjmp .L532
.L428:
	ldd r24,Y+14
	tst r24
	breq .L420
.L531:
	subi r24,lo8(-(-1))
.L532:
	std Y+14,r24
.L420:
	std Y+17,r17
	cpse r17,__zero_reg__
	rjmp .L430
	ldd r24,Y+7
	tst r24
	breq .L431
.L430:
	ldd r24,Y+16
	subi r24,lo8(-(1))
	cpi r24,lo8(-15)
	brne .L533
	ldi r24,lo8(1)
.L533:
	std Y+16,r24
.L431:
	ldd r24,Y+14
	tst r24
	breq .L433
	ldd r25,Y+12
	cpse r25,__zero_reg__
	rjmp .L433
	subi r24,lo8(-(-1))
	std Y+14,r24
.L433:
	ldd r24,Y+2
	ldd r25,Y+3
	cpi r24,-24
	cpc r25,__zero_reg__
	brlt .L367
	movw r24,r28
	call kill_player
	rjmp .L367
.L414:
	ldi r24,lo8(-127)
	std Y+8,r24
	ldd r24,Y+2
	subi r24,lo8(-(20))
	std Y+9,r24
	rjmp .L530
.L389:
	cpi r18,8
	cpc r19,__zero_reg__
	brge .+2
	rjmp .L386
	subi r24,lo8(-(17))
	mov r16,r24
	andi r16,lo8(-16)
.L434:
	std Y+20,r16
	movw r24,r28
	call fire_bullet
	cpse r24,__zero_reg__
	rjmp .L386
	ldi r24,lo8(7)
	rjmp .L528
.L534:
	cpi r18,15
	cpc r19,__zero_reg__
	breq .L434
	rjmp .L386
.L372:
	cpi r18,-1
	cpc r19,__zero_reg__
	breq .+4
	brlt .+2
	rjmp .L436
	rjmp .L371
.L367:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(7)
	jmp __epilogue_restores__ + ((18 - 7) * 2)
	.size	update_player.part.9, .-update_player.part.9
	.section	.text.update_enemies,"ax",@progbits
	.type	update_enemies, @function
update_enemies:
	ldi r26,0
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 16) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 16 */
.L__stack_usage = 16
	mov r11,r24
	lds r24,jungle_game+328
	cpse r24,__zero_reg__
	jmp .L535
	lds r24,jungle_game+329
	cpse r24,__zero_reg__
	jmp .L535
	ldi r17,0
.L540:
	mov r30,r17
	ldi r31,0
	movw r28,r30
	subi r28,lo8(-(jungle_game))
	sbci r29,hi8(-(jungle_game))
	movw r30,r28
	subi r30,-87
	sbci r31,-2
	ld r25,Z
	sbrs r25,7
	rjmp .L537
	cpi r25,lo8(-127)
	breq .L744
	subi r25,lo8(-(-1))
	rjmp .L538
.L537:
	tst r25
	breq .L538
	cpi r25,lo8(12)
	brsh .L538
	mov r18,r25
	ldi r19,0
	cpi r25,lo8(8)
	brlo .L539
	subi r18,-2
	sbci r19,-1
	ldi r24,lo8(11)
	mul r24,r18
	movw r30,r0
	mul r24,r19
	add r31,r0
	clr __zero_reg__
	subi r30,lo8(-(jungle_game+138))
	sbci r31,hi8(-(jungle_game+138))
	ld r24,Z
	cpse r24,__zero_reg__
	rjmp .L538
	rjmp .L744
.L539:
	subi r18,1
	sbc r19,__zero_reg__
	ldi r24,lo8(15)
	mul r24,r18
	movw r20,r0
	mul r24,r19
	add r21,r0
	clr __zero_reg__
	movw r30,r20
	subi r30,lo8(-(jungle_game))
	sbci r31,hi8(-(jungle_game))
	ldd r24,Z+33
	tst r24
	breq .L744
	cpi r24,lo8(2)
	brlo .L538
	movw r24,r20
	subi r24,lo8(-(jungle_game+23))
	sbci r25,hi8(-(jungle_game+23))
	call JungleEnemyIsBackground
	ldi r25,lo8(-79)
	tst r24
	breq .L538
	ldi r25,lo8(-85)
	rjmp .L538
.L744:
	ldi r25,0
.L538:
	movw r30,r28
	subi r30,-87
	sbci r31,-2
	st Z,r25
	subi r17,lo8(-(1))
	cpi r17,lo8(16)
	breq .+2
	rjmp .L540
	mov r10,__zero_reg__
.L690:
	ldi r20,lo8(15)
	mul r10,r20
	movw r28,r0
	clr __zero_reg__
	subi r28,lo8(-(jungle_game+23))
	sbci r29,hi8(-(jungle_game+23))
	ldd r24,Y+10
	tst r24
	brne .+2
	rjmp .L541
	cpi r24,lo8(3)
	brne .L542
	ld r24,Y
	ldd r25,Y+1
	adiw r24,20
	lds r18,jungle_game+282
	lds r19,jungle_game+282+1
	cp r24,r18
	cpc r25,r19
	brlo .+2
	rjmp .L541
	rjmp .L682
.L542:
	cpi r24,lo8(2)
	brne .L543
	ldd r24,Y+11
	cpi r24,lo8(17)
	brne .L544
	ldi r24,lo8(-128)
	ldi r25,lo8(-4)
	std Y+7,r25
	std Y+6,r24
	rjmp .L545
.L544:
	ldd r20,Y+6
	ldd r21,Y+7
	subi r20,-48
	sbci r21,-1
	std Y+7,r21
	std Y+6,r20
	movw r22,r28
	subi r22,-9
	sbci r23,-1
	ldd r24,Y+2
	ldd r25,Y+3
	call integrate
	std Y+3,r25
	std Y+2,r24
	ldd r24,Y+4
	ldd r25,Y+5
	ldi r20,lo8(-96)
	ldi r21,lo8(-1)
	sbrs r25,7
	rjmp .L546
	ldi r20,lo8(96)
	ldi r21,0
.L546:
	movw r22,r28
	subi r22,-8
	sbci r23,-1
	ld r24,Y
	ldd r25,Y+1
	call integrate
	std Y+1,r25
	st Y,r24
.L545:
	ldd r24,Y+11
	subi r24,lo8(-(-1))
	std Y+11,r24
	cpse r24,__zero_reg__
	rjmp .L541
	rjmp .L682
.L543:
	ldd r24,Y+12
	mov r18,r24
	andi r18,lo8(-80)
	cpi r18,lo8(-112)
	breq .L547
	tst r18
	breq .L547
	ld r22,Y
	ldd r23,Y+1
	cpi r22,-3
	ldi r21,12
	cpc r23,r21
	brlo .+2
	rjmp .L682
	lds r20,jungle_game+282
	lds r21,jungle_game+282+1
	subi r20,-8
	sbci r21,-1
	cp r22,r20
	cpc r23,r21
	brsh .+2
	rjmp .L682
.L547:
	cpi r18,lo8(-112)
	breq .+2
	rjmp .L549
	ldd r18,Y+13
	sbrs r18,7
	rjmp .L550
	cpi r18,lo8(-125)
	brne .L551
	ldd r16,Y+8
	ldd r17,Y+9
	movw r20,r28
	subi r20,lo8(jungle_game+23)
	sbci r21,hi8(jungle_game+23)
	ldi r18,lo8(-17)
	ldi r19,lo8(-18)
	mul r20,r18
	movw r24,r0
	mul r20,r19
	add r25,r0
	mul r21,r18
	add r25,r0
	clr r1
	ldi r22,lo8(42)
	subi r24,lo8(-(1))
	call claim_blast
	ldd r24,Y+12
	andi r24,lo8(7)
	ori r24,lo8(-112)
	std Y+12,r24
	ldi r24,lo8(2)
	std Y+13,r24
	ldi r24,lo8(1)
	std Y+10,r24
	ldi r24,lo8(-128)
	ldi r25,0
	std Y+5,r25
	std Y+4,r24
	ldi r24,0
	ldi r25,lo8(-3)
	std Y+7,r25
	std Y+6,r24
	std Y+11,__zero_reg__
	std Y+8,r16
	std Y+9,r17
	ld r24,Y
	ldd r25,Y+1
	add r24,r11
	adc r25,__zero_reg__
	std Y+1,r25
	st Y,r24
	rjmp .L552
.L551:
	ldd r24,Y+2
	ldd r25,Y+3
	cpi r18,lo8(-127)
	brne .L553
	std Y+14,r24
	adiw r24,32
	std Y+3,r25
	std Y+2,r24
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	adiw r24,16
	std Y+1,r25
	st Y,r24
	ldi r24,lo8(-128)
	rjmp .L915
.L553:
	ldd r18,Y+14
	sub r24,r18
	sbc r25,__zero_reg__
	lsl r24
	rol r25
	ldd r18,Y+6
	ldd r19,Y+7
	movw r22,r18
	sub r22,r24
	sbc r23,r25
	std Y+7,r23
	std Y+6,r22
	ldd r20,Y+4
	ldd r21,Y+5
	movw r22,r28
	subi r22,-8
	sbci r23,-1
	ld r24,Y
	ldd r25,Y+1
	call integrate
	std Y+1,r25
	st Y,r24
	ldd r20,Y+6
	ldd r21,Y+7
	movw r22,r28
	subi r22,-9
	sbci r23,-1
	ldd r24,Y+2
	ldd r25,Y+3
	call integrate
	std Y+3,r25
	std Y+2,r24
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	inc r25
	ld r18,Y
	ldd r19,Y+1
	cp r18,r24
	cpc r19,r25
	brsh .+2
	rjmp .L552
	rjmp .L566
.L550:
	cpi r18,lo8(3)
	brne .L554
	ldi r24,lo8(2)
.L915:
	std Y+13,r24
	rjmp .L552
.L554:
	ld r24,Y
	ldd r25,Y+1
	cpi r18,lo8(2)
	brne .L555
	add r24,r11
	adc r25,__zero_reg__
	std Y+1,r25
	st Y,r24
	std Y+13,__zero_reg__
	rjmp .L552
.L555:
	tst r18
	breq .L556
	ldd r22,Y+2
	ldd r23,Y+3
	subi r22,-8
	sbci r23,-1
	call JungleCollision
	cpse r24,__zero_reg__
	rjmp .L557
	std Y+13,__zero_reg__
	rjmp .L557
.L556:
	ldd r20,Y+4
	ldd r21,Y+5
	movw r22,r28
	subi r22,-8
	sbci r23,-1
	call integrate
	std Y+1,r25
	st Y,r24
	ldd r20,Y+6
	ldd r21,Y+7
	movw r22,r28
	subi r22,-9
	sbci r23,-1
	ldd r24,Y+2
	ldd r25,Y+3
	call integrate
	std Y+3,r25
	std Y+2,r24
	cpi r24,32
	cpc r25,__zero_reg__
	brlt .L558
	ldd r18,Y+6
	ldd r19,Y+7
	sbrc r19,7
	rjmp .L558
	movw r22,r24
	subi r22,-8
	sbci r23,-1
	ld r24,Y
	ldd r25,Y+1
	call JungleCollision
	tst r24
	breq .L558
	ldi r24,lo8(1)
	std Y+13,r24
	ldd r24,Y+2
	ldd r25,Y+3
	andi r24,240
	adiw r24,10
	std Y+3,r25
	std Y+2,r24
	std Y+7,__zero_reg__
	std Y+6,__zero_reg__
	std Y+5,__zero_reg__
	std Y+4,__zero_reg__
	rjmp .L557
.L558:
	ld r18,Y
	ldd r19,Y+1
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	movw r20,r18
	sub r20,r24
	sbc r21,r25
	ldd r25,Y+5
	cpi r20,-24
	cpc r21,__zero_reg__
	brlo .L779
	sbrs r25,7
	rjmp .L559
.L779:
	rol r25
	clr r25
	rol r25
	cpi r20,24
	cpc r21,__zero_reg__
	brsh .L780
	cpse r25,__zero_reg__
	rjmp .L559
.L780:
	ldd r22,Y+2
	ldd r23,Y+3
	cpse r25,__zero_reg__
	rjmp .L747
	ldi r24,lo8(10)
	ldi r25,0
	rjmp .L564
.L747:
	ldi r24,lo8(-10)
	ldi r25,lo8(-1)
.L564:
	add r24,r18
	adc r25,r19
	call JungleCollision
	cpi r24,lo8(3)
	brne .L565
.L559:
	ldd r24,Y+4
	ldd r25,Y+5
	neg r25
	neg r24
	sbc r25,__zero_reg__
	std Y+5,r25
	std Y+4,r24
.L565:
	ldd r24,Y+6
	ldd r25,Y+7
	adiw r24,16
	std Y+7,r25
	std Y+6,r24
.L557:
	ldd r24,Y+2
	ldd r25,Y+3
	ldi r17,0
	cpi r24,-24
	cpc r25,__zero_reg__
	brlt .L567
.L566:
	std Y+10,__zero_reg__
	rjmp .L552
.L576:
	cpse r17,__zero_reg__
	jmp .L568
	lds r18,jungle_game+292
	ldi r25,lo8(jungle_game)
	mov r14,r25
	ldi r25,hi8(jungle_game)
	mov r15,r25
.L741:
	ldd r20,Y+2
	ldd r21,Y+3
	ld r22,Y
	ldd r23,Y+1
	ldi r16,lo8(1)
	movw r24,r14
	call player_collision
	cpse r24,__zero_reg__
	rjmp .L570
	subi r17,lo8(-(1))
.L567:
	lds r24,jungle_game+326
	cp r17,r24
	brlo .L576
	rjmp .L552
.L570:
	ldd r24,Y+12
	andi r24,lo8(7)
	brne .L571
	ldi r24,lo8(1)
	movw r30,r14
	std Z+19,r24
	rjmp .L572
.L571:
	cpi r24,lo8(5)
	brne .L573
	ldi r24,lo8(-124)
	ldi r25,lo8(3)
	movw r30,r14
	std Z+22,r25
	std Z+21,r24
	rjmp .L572
.L573:
	cpi r24,lo8(5)
	brsh .L572
	movw r30,r14
	ldd r25,Z+18
	cp r24,r25
	breq .L574
	std Z+19,__zero_reg__
	ldi r25,0
	cpi r24,lo8(1)
	brne .L575
	ldi r25,lo8(7)
.L575:
	movw r30,r14
	std Z+20,r25
.L574:
	movw r30,r14
	std Z+18,r24
.L572:
	std Y+10,__zero_reg__
	lds r24,jungle_game+334
	ori r24,lo8(8)
	sts jungle_game+334,r24
.L552:
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	adiw r24,8
	ld r18,Y
	ldd r19,Y+1
	cp r18,r24
	cpc r19,r25
	brlo .+2
	rjmp .L541
	rjmp .L682
.L549:
	cpi r18,lo8(48)
	breq .+2
	rjmp .L577
	ldd r18,Y+13
	ld r20,Y
	ldd r21,Y+1
	cpse r18,__zero_reg__
	rjmp .L578
	add r20,r11
	adc r21,__zero_reg__
	std Y+1,r21
	st Y,r20
.L916:
	ldi r24,lo8(1)
.L917:
	std Y+13,r24
.L580:
	ldi r17,0
	rjmp .L579
.L578:
	lds r22,jungle_game+282
	lds r23,jungle_game+282+1
	sub r20,r22
	sbc r21,r23
	cpi r20,-16
	cpc r21,__zero_reg__
	brsh .L580
	cpi r20,24
	cpc r21,__zero_reg__
	brsh .L581
	cpi r18,lo8(7)
	brne .L582
	std Y+10,__zero_reg__
.L582:
	ldi r24,lo8(7)
	rjmp .L917
.L581:
	ldd r25,Y+11
	subi r25,lo8(-(-1))
	breq .L583
	std Y+11,r25
	rjmp .L580
.L583:
	ldi r25,lo8(8)
	std Y+11,r25
	ldi r19,0
	cpi r18,3
	cpc r19,__zero_reg__
	breq .L585
	brge .L586
	cpi r18,1
	cpc r19,__zero_reg__
	brne .+2
	rjmp .L928
	cpi r18,2
	cpc r19,__zero_reg__
	brne .L584
	ldi r24,lo8(1)
	std Y+14,r24
	rjmp .L927
.L586:
	cpi r18,4
	cpc r19,__zero_reg__
	brne .+2
	rjmp .L930
	cpi r18,5
	cpc r19,__zero_reg__
	brne .L584
	ldi r24,lo8(1)
	std Y+14,r24
	ldi r24,lo8(6)
	rjmp .L917
.L585:
	ldi r25,lo8(2)
	std Y+14,r25
	ori r24,lo8(64)
	std Y+12,r24
	ldi r24,lo8(64)
	rjmp .L929
.L584:
	std Y+14,__zero_reg__
	andi r24,lo8(-65)
	std Y+12,r24
	ldi r24,lo8(64)
	std Y+11,r24
	rjmp .L916
.L577:
	cpi r18,lo8(-96)
	breq .+2
	rjmp .L591
	ldd r25,Y+11
	subi r25,lo8(-(-1))
	std Y+11,r25
	cpse r25,__zero_reg__
	rjmp .L580
	sbrc r24,0
	rjmp .L749
	ldi r24,lo8(41)
	rjmp .L592
.L749:
	ldi r24,lo8(38)
.L592:
	std Y+14,r24
	ldd r25,Y+13
	tst r25
	breq .L593
	std Y+13,__zero_reg__
	ldi r24,lo8(40)
	rjmp .L918
.L593:
	subi r24,lo8(-(1))
	std Y+14,r24
	ldi r24,lo8(1)
	std Y+13,r24
	ldi r24,lo8(8)
	std Y+11,r24
	ldi r22,lo8(10)
.L595:
	ldi r31,lo8(11)
	mul r22,r31
	movw r16,r0
	clr __zero_reg__
	subi r16,lo8(-(jungle_game+128))
	sbci r17,hi8(-(jungle_game+128))
	movw r30,r16
	ldd r24,Z+10
	tst r24
	breq .L594
	subi r22,lo8(-(1))
	cpi r22,lo8(14)
	brne .L595
	rjmp .L580
.L594:
	lds r15,jungle_game+335
	ldi r20,lo8(4)
	movw r24,r28
	call place_shot
	tst r24
	brne .+2
	rjmp .L580
	mov r18,r15
	andi r18,lo8(3)
	ld r24,Y
	ldd r25,Y+1
	sbiw r24,7
	movw r30,r16
	std Z+1,r25
	st Z,r24
	ldd r24,Y+2
	ldd r25,Y+3
	std Z+3,r25
	std Z+2,r24
	mov r24,r18
	ldi r25,0
	movw r30,r24
	subi r30,lo8(-(speed_x.2535))
	sbci r31,hi8(-(speed_x.2535))
/* #APP */
 ;  698 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldi r31,0
	tst r18
	breq .L750
	ldi r18,0
	ldi r19,lo8(1)
	rjmp .L596
.L750:
	ldi r18,0
	ldi r19,0
.L596:
	add r18,r30
	adc r19,r31
	neg r19
	neg r18
	sbc r19,__zero_reg__
	movw r30,r16
	std Z+5,r19
	std Z+4,r18
	movw r30,r24
	subi r30,lo8(-(speed_y.2536))
	sbci r31,hi8(-(speed_y.2536))
/* #APP */
 ;  698 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldi r25,0
	neg r25
	neg r24
	sbc r25,__zero_reg__
	movw r30,r16
	std Z+7,r25
	std Z+6,r24
	rjmp .L580
.L591:
	cpi r18,lo8(-80)
	brne .+2
	rjmp .L541
	ldd r25,Y+13
	cpi r18,lo8(16)
	breq .+2
	rjmp .L597
	tst r25
	brne .+2
	rjmp .L926
	ld r18,Y
	ldd r19,Y+1
	lds r20,jungle_game+282
	lds r21,jungle_game+282+1
	sub r18,r20
	sbc r19,r21
	cpi r25,lo8(1)
	brne .L599
	add r18,r11
	adc r19,__zero_reg__
	cpi r18,-16
	cpc r19,__zero_reg__
	brlo .+2
	rjmp .L580
	std Y+11,r25
	rjmp .L928
.L599:
	ldi r20,lo8(-2)
	add r20,r25
	andi r20,lo8(-3)
	brne .L600
	ldd r18,Y+11
	subi r18,lo8(-(-1))
	breq .L601
	std Y+11,r18
	rjmp .L580
.L601:
	ldi r18,lo8(4)
	std Y+11,r18
	ldd r18,Y+4
	ldd r19,Y+5
	movw r20,r18
	clr r21
	ldi r30,0
	ldi r31,0
	sbrs r24,0
	rjmp .L602
	ldi r30,lo8(4)
	ldi r31,0
.L602:
	add r30,r20
	adc r31,r21
	subi r30,lo8(-(turret_frames))
	sbci r31,hi8(-(turret_frames))
/* #APP */
 ;  575 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+14,r30
	cpi r25,lo8(4)
	brne .L603
	subi r18,1
	sbc r19,__zero_reg__
	std Y+5,r19
	std Y+4,r18
	sbrs r19,7
	rjmp .L580
	rjmp .L919
.L603:
	subi r18,-1
	sbci r19,-1
	cpi r18,4
	cpc r19,__zero_reg__
	breq .L604
	std Y+5,r19
	std Y+4,r18
	rjmp .L580
.L604:
	ldi r18,lo8(4)
	ldi r19,lo8(2)
	std Y+5,r19
	std Y+4,r18
	ldi r25,lo8(40)
	std Y+9,r25
	ldi r25,lo8(16)
	std Y+11,r25
	ldi r25,lo8(3)
	std Y+13,r25
	ori r24,lo8(64)
	rjmp .L920
.L600:
	cpi r18,48
	cpc r19,__zero_reg__
	brsh .L605
	ldi r18,lo8(2)
	ldi r19,0
	std Y+5,r19
	std Y+4,r18
	ldi r25,lo8(1)
	std Y+11,r25
	ldi r25,lo8(4)
	std Y+13,r25
	andi r24,lo8(-65)
.L920:
	std Y+12,r24
	rjmp .L580
.L605:
	ldd r24,Y+11
	subi r24,lo8(-(-1))
	breq .L606
	std Y+11,r24
	rjmp .L607
.L606:
	ldi r24,lo8(16)
	std Y+11,r24
	movw r24,r28
	call gun_angle
	ldd r30,Y+8
	sub r24,r30
	subi r24,lo8(-(12))
	cpi r24,lo8(12)
	brlo .L608
	subi r24,lo8(-(-12))
.L608:
	tst r24
	breq .L607
	cpi r24,lo8(6)
	brsh .L609
	cpi r30,lo8(8)
	brsh .L607
	ldi r24,lo8(1)
	rjmp .L610
.L609:
	ldi r24,lo8(-1)
	cpi r30,lo8(7)
	brlo .L607
.L610:
	add r30,r24
	std Y+8,r30
	ldi r31,0
	subi r30,lo8(-(turret_frames+2))
	sbci r31,hi8(-(turret_frames+2))
/* #APP */
 ;  589 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+14,r30
.L607:
	ldd r24,Y+9
	subi r24,lo8(-(-1))
	std Y+9,r24
	cpse r24,__zero_reg__
	rjmp .L580
	ldd r24,Y+4
	ldd r25,Y+5
	movw r18,r24
	clr r18
	or r18,r19
	breq .L611
	dec r25
	std Y+5,r25
	std Y+4,r24
	ldi r24,lo8(16)
	rjmp .L921
.L611:
	ori r25,2
	std Y+5,r25
	std Y+4,r24
	ldi r24,lo8(80)
.L921:
	std Y+9,r24
	movw r24,r28
	call enemy_target.isra.3
	movw r20,r24
	lds r24,jungle_game+326
	ld r12,Y
	ldd r13,Y+1
	cpi r24,lo8(2)
	brne .L613
	ldi r26,lo8(jungle_game)
	ldi r27,hi8(jungle_game)
	ldi r31,hi8(jungle_game)
	cpi r20,lo8(jungle_game)
	cpc r21,r31
	brne .L614
	ldi r26,lo8(jungle_game+301)
	ldi r27,hi8(jungle_game+301)
.L614:
	movw r30,r26
	ldd r24,Z+13
	cpse r24,__zero_reg__
	rjmp .L613
	ld r24,X+
	ld r25,X
	sbiw r26,1
	cp r12,r24
	cpc r13,r25
	brlo .L613
	ldd r24,Y+2
	ldd r25,Y+3
	adiw r24,32
	ldd r18,Z+2
	ldd r19,Z+3
	cp r24,r18
	cpc r25,r19
	brlt .L613
	movw r30,r20
	ldd r18,Z+13
	cpse r18,__zero_reg__
	rjmp .L755
	ld r18,Z
	ldd r19,Z+1
	cp r12,r18
	cpc r13,r19
	brlo .L755
	ldd r18,Z+2
	ldd r19,Z+3
	cp r24,r18
	cpc r25,r19
	brge .L613
.L755:
	movw r20,r26
.L613:
	movw r30,r20
	ld r24,Z
	ldd r25,Z+1
	cp r12,r24
	cpc r13,r25
	brsh .+2
	rjmp .L580
	ldd r14,Y+2
	ldd r15,Y+3
	movw r24,r14
	adiw r24,32
	ldd r18,Z+2
	ldd r19,Z+3
	cp r24,r18
	cpc r25,r19
	brge .+2
	rjmp .L580
	ldd r24,Y+8
	mov r17,r24
	lsl r17
	subi r24,lo8(-(-6))
	ldi r25,0
	movw r30,r24
	subi r30,lo8(-(turret_muzzle_y))
	sbci r31,hi8(-(turret_muzzle_y))
/* #APP */
 ;  604 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	add r14,r30
	adc r15,__zero_reg__
	sbrc r30,7
	dec r15
	movw r30,r24
	subi r30,lo8(-(turret_muzzle_x))
	sbci r31,hi8(-(turret_muzzle_x))
/* #APP */
 ;  603 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldi r31,1
	sub r12,r31
	sbc r13,__zero_reg__
	add r12,r30
	adc r13,__zero_reg__
	sbrc r30,7
	dec r13
	call enemies_attack
	tst r24
	brne .+2
	rjmp .L580
	ldi r16,lo8(5)
	mov r18,r17
	movw r20,r14
	movw r22,r12
	movw r24,r28
	call enemy_fire.part.7
	rjmp .L580
.L597:
	mov r18,r24
	ldi r19,0
	movw r20,r18
	andi r20,176
	clr r21
	cpi r20,32
	cpc r21,__zero_reg__
	breq .+2
	rjmp .L615
	cpse r25,__zero_reg__
	rjmp .L616
.L926:
	ldi r24,lo8(6)
	std Y+8,r24
	rjmp .L916
.L616:
	ld r16,Y
	ldd r17,Y+1
	lds r18,jungle_game+282
	lds r19,jungle_game+282+1
	movw r20,r16
	sub r20,r18
	sbc r21,r19
	cpi r25,lo8(1)
	brne .L617
	cpi r20,-16
	cpc r21,__zero_reg__
	brlo .+2
	rjmp .L580
	ldi r24,lo8(8)
	std Y+11,r24
	rjmp .L928
.L617:
	cpi r25,lo8(5)
	brne .L618
	ldi r24,lo8(3)
	std Y+14,r24
.L919:
	std Y+10,__zero_reg__
	rjmp .L580
.L618:
	cpi r20,24
	cpc r21,__zero_reg__
	brsh .L619
	cpi r25,lo8(3)
	brlo .L619
.L930:
	ldi r24,lo8(5)
	rjmp .L917
.L619:
	ldd r18,Y+11
	subi r18,lo8(-(-1))
	std Y+11,r18
	cpse r18,__zero_reg__
	rjmp .L580
	cpi r25,lo8(2)
	brne .L622
	ldi r25,lo8(8)
	std Y+11,r25
	ldd r18,Y+4
	ldd r19,Y+5
	movw r20,r18
	subi r20,-1
	sbci r21,-1
	std Y+5,r21
	std Y+4,r20
	subi r18,lo8(-(3))
	std Y+14,r18
	cpi r20,3
	cpc r21,__zero_reg__
	breq .+2
	rjmp .L580
	ori r24,lo8(64)
	std Y+12,r24
	rjmp .L927
.L622:
	cpi r25,lo8(3)
	brne .L623
	lds r30,strength_now
	ldi r31,0
	subi r30,lo8(-(gun_rotation_delay))
	sbci r31,hi8(-(gun_rotation_delay))
/* #APP */
 ;  549 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+11,r30
	movw r24,r28
	call gun_angle
	ldd r25,Y+8
	mov r18,r24
	sub r18,r25
	subi r18,lo8(-(12))
	cpi r18,lo8(12)
	brlo .L624
	subi r18,lo8(-(-12))
.L624:
	tst r18
	breq .L625
	cpi r18,lo8(6)
	brlo .L756
	ldi r18,lo8(11)
	rjmp .L626
.L756:
	ldi r18,lo8(1)
.L626:
	add r25,r18
	std Y+8,r25
	cpi r25,lo8(12)
	brlo .L625
	subi r25,lo8(-(-12))
	std Y+8,r25
.L625:
	ldd r18,Y+8
	ldi r25,lo8(6)
	add r25,r18
	cpi r25,lo8(12)
	brlo .L627
	ldi r25,lo8(-6)
	add r25,r18
.L627:
	subi r25,lo8(-(5))
	std Y+14,r25
	cpse r24,r18
	rjmp .L580
	ldd r30,Y+12
	ldi r31,0
	andi r30,3
	clr r31
	subi r30,lo8(-(gun_burst_count))
	sbci r31,hi8(-(gun_burst_count))
/* #APP */
 ;  556 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+9,r30
	ldi r24,lo8(8)
.L929:
	std Y+11,r24
	ldi r24,lo8(4)
	rjmp .L917
.L623:
	ldd r14,Y+8
	mov r24,r14
	ldi r25,0
	movw r30,r24
	subi r30,lo8(-(gun_muzzle_y))
	sbci r31,hi8(-(gun_muzzle_y))
/* #APP */
 ;  560 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r13, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r24
	subi r30,lo8(-(gun_muzzle_x))
	sbci r31,hi8(-(gun_muzzle_x))
/* #APP */
 ;  559 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r15, Z
	
 ;  0 "" 2
/* #NOAPP */
	call enemies_attack
	tst r24
	breq .L628
	mov r18,r14
	lsl r18
	ldd r20,Y+2
	ldd r21,Y+3
	add r20,r13
	adc r21,__zero_reg__
	sbrc r13,7
	dec r21
	movw r22,r16
	add r22,r15
	adc r23,__zero_reg__
	sbrc r15,7
	dec r23
	ldi r16,lo8(4)
	movw r24,r28
	call enemy_fire.part.7
.L628:
	ldi r24,lo8(16)
	std Y+11,r24
	ldd r24,Y+9
	subi r24,lo8(-(-1))
	std Y+9,r24
	cpse r24,__zero_reg__
	rjmp .L580
	lds r30,strength_now
	ldi r31,0
	subi r30,lo8(-(gun_attack_delay))
	sbci r31,hi8(-(gun_attack_delay))
/* #APP */
 ;  562 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+11,r30
	rjmp .L927
.L615:
	cpi r20,-128
	cpc r21,__zero_reg__
	breq .+2
	rjmp .L629
	mov r16,r24
	andi r16,lo8(3)
	ldd r18,Y+9
	tst r18
	breq .L630
	subi r18,lo8(-(-1))
	std Y+9,r18
.L630:
	mov r18,r25
	cpse r25,__zero_reg__
	rjmp .L631
	ld r24,Y
	ldd r25,Y+1
	add r24,r11
	adc r25,__zero_reg__
	std Y+1,r25
	st Y,r24
	ldd r18,Y+2
	ldd r19,Y+3
	ldi r24,lo8(4)
	ldi r25,0
	cpi r16,lo8(1)
	brne .L632
	ldi r24,lo8(9)
	ldi r25,0
.L632:
	add r24,r18
	adc r25,r19
	std Y+3,r25
	std Y+2,r24
	ldi r17,0
	movw r30,r16
	subi r30,lo8(-(sniper_initial_delay))
	sbci r31,hi8(-(sniper_initial_delay))
/* #APP */
 ;  498 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+11,r30
	movw r30,r16
	subi r30,lo8(-(sniper_initial_frame))
	sbci r31,hi8(-(sniper_initial_frame))
/* #APP */
 ;  499 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r16, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+14,r16
	rjmp .L916
.L631:
	ldd r17,Y+11
	subi r17,lo8(-(-1))
	std Y+11,r17
	cpse r17,__zero_reg__
	rjmp .L580
	cpi r25,lo8(1)
	brne .L633
	tst r16
	breq .L634
	ldi r25,lo8(8)
	std Y+11,r25
	ldd r25,Y+14
	ldi r18,lo8(1)
	add r18,r25
	std Y+14,r18
	cpi r18,lo8(3)
	brsh .+2
	rjmp .L580
	cpi r16,lo8(1)
	brne .L635
	std Y+14,r25
	rjmp .L634
.L635:
	ldd r18,Y+2
	ldd r19,Y+3
	subi r18,14
	sbc r19,__zero_reg__
	std Y+3,r19
	std Y+2,r18
	ld r18,Y
	ldd r19,Y+1
	subi r18,-1
	sbci r19,-1
	std Y+1,r19
	st Y,r18
.L634:
	ori r24,lo8(64)
	std Y+12,r24
	ldi r17,0
	movw r30,r16
	subi r30,lo8(-(sniper_attack_delay))
	sbci r31,hi8(-(sniper_attack_delay))
/* #APP */
 ;  511 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+11,r30
	movw r30,r16
	subi r30,lo8(-(sniper_burst_count))
	sbci r31,hi8(-(sniper_burst_count))
/* #APP */
 ;  512 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r16, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+8,r16
.L928:
	ldi r24,lo8(2)
	rjmp .L917
.L633:
	cpi r25,lo8(2)
	breq .+2
	rjmp .L636
	ldd r24,Y+8
	tst r24
	brne .+2
	rjmp .L637
	subi r24,lo8(-(-1))
	std Y+8,r24
	ldi r24,lo8(24)
	std Y+11,r24
	movw r24,r28
	call enemy_target.isra.3
	ld r6,Y
	ldd r7,Y+1
	ldd r8,Y+2
	ldd r9,Y+3
	movw r30,r24
	ld r18,Z
	ldd r19,Z+1
	cpi r16,lo8(1)
	brne .L638
	cp r18,r6
	cpc r19,r7
	brlo .+2
	rjmp .L639
	ldi r17,lo8(12)
	rjmp .L639
.L638:
	sub r18,r6
	sbc r19,r7
	movw r30,r24
	ldd r24,Z+2
	ldd r25,Z+3
	ldi r20,0
	ldi r21,0
	cpi r16,lo8(2)
	brne .L640
	ldi r20,lo8(16)
	ldi r21,0
.L640:
	movw r22,r8
	sub r22,r20
	sbc r23,r21
	sub r24,r22
	sbc r25,r23
	movw r20,r18
	lsl r21
	sbc r20,r20
	mov r21,r20
	movw r22,r20
	eor r22,r18
	eor r23,r19
	sub r22,r20
	sbc r23,r21
	movw r30,r24
	lsl r31
	sbc r30,r30
	mov r31,r30
	movw r20,r30
	eor r20,r24
	eor r21,r25
	sub r20,r30
	sbc r21,r31
	swap r20
	lsr r20
	andi r20,lo8(7)
	mov r30,r22
	swap r30
	lsr r30
	lsr r30
	andi r30,lo8(3)
	ldi r31,0
	ldi r21,lo8(4)
	mul r20,r21
	add r30,r0
	adc r31,r1
	clr __zero_reg__
	subi r30,lo8(-(sniper_quadrant_aim))
	sbci r31,hi8(-(sniper_quadrant_aim))
/* #APP */
 ;  432 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	sbrs r22,5
	swap r30
.L922:
	andi r30,lo8(15)
	sbrs r19,7
	rjmp .L643
	ldi r18,lo8(12)
	sub r18,r30
	mov r30,r18
.L643:
	sbrs r25,7
	rjmp .L760
	ldi r24,lo8(24)
	sub r24,r30
	cpi r24,lo8(24)
	breq .L639
	mov r17,r24
	rjmp .L639
.L760:
	mov r17,r30
.L639:
	ldi r24,lo8(6)
	add r24,r17
	cpi r24,lo8(24)
	brlo .L644
	ldi r24,lo8(-18)
	add r24,r17
	rjmp .L645
.L644:
	cpi r24,lo8(12)
	brlo .L645
	ldi r25,lo8(24)
	sub r25,r24
	mov r24,r25
.L645:
	ldi r30,0
	cpi r24,lo8(5)
	brlo .L646
	ldi r30,lo8(2)
	cpi r24,lo8(8)
	brsh .L646
	ldi r30,lo8(1)
.L646:
	mov r12,r30
	mov r13,__zero_reg__
	cpi r16,lo8(1)
	breq .L647
	movw r30,r12
	subi r30,lo8(-(sniper_aim_frames))
	sbci r31,hi8(-(sniper_aim_frames))
/* #APP */
 ;  486 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+14,r30
.L647:
	movw r24,r28
	call enemy_target.isra.3
	movw r30,r24
	ld r24,Z
	ldd r25,Z+1
	cp r24,r6
	cpc r25,r7
	brsh .L763
	ldi r24,0
	ldi r25,lo8(-1)
	rjmp .L648
.L763:
	ldi r24,0
	ldi r25,lo8(1)
.L648:
	std Y+5,r25
	std Y+4,r24
	movw r30,r12
	subi r30,lo8(-(sniper_muzzle_x))
	sbci r31,hi8(-(sniper_muzzle_x))
/* #APP */
 ;  488 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r14, Z
	
 ;  0 "" 2
/* #NOAPP */
	mov r30,r16
	ldi r31,0
	subi r30,lo8(-(sniper_speed))
	sbci r31,hi8(-(sniper_speed))
/* #APP */
 ;  490 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r16, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r12
	subi r30,lo8(-(sniper_muzzle_y))
	sbci r31,hi8(-(sniper_muzzle_y))
/* #APP */
 ;  489 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	add r8,r30
	adc r9,__zero_reg__
	sbrc r30,7
	dec r9
	mov __tmp_reg__,r14
	lsl r0
	sbc r15,r15
	sbrc r25,7
	rjmp .L650
	neg r15
	neg r14
	sbc r15,__zero_reg__
.L650:
	add r14,r6
	adc r15,r7
	call enemies_attack
	tst r24
	brne .+2
	rjmp .L580
	mov r18,r17
	movw r20,r8
	movw r22,r14
	movw r24,r28
	call enemy_fire.part.7
	tst r24
	brne .+2
	rjmp .L580
	ldi r24,lo8(6)
	std Y+9,r24
	rjmp .L580
.L637:
	cpse r16,__zero_reg__
	rjmp .L651
	ldi r30,lo8(sniper_burst_count)
	ldi r31,hi8(sniper_burst_count)
/* #APP */
 ;  515 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+8,r30
	ldi r24,lo8(-128)
.L918:
	std Y+11,r24
	rjmp .L580
.L651:
	cpi r16,lo8(1)
	breq .L652
	ldi r18,lo8(3)
.L652:
	std Y+14,r18
	ldi r24,lo8(-128)
	std Y+11,r24
.L927:
	ldi r24,lo8(3)
	rjmp .L917
.L636:
	andi r24,lo8(-65)
	std Y+12,r24
	ldi r24,lo8(8)
	std Y+11,r24
	ldd r24,Y+14
	subi r24,lo8(-(-1))
	std Y+14,r24
	cpse r24,__zero_reg__
	rjmp .L653
	mov r30,r16
	ldi r31,0
	subi r30,lo8(-(sniper_hidden_delay))
	sbci r31,hi8(-(sniper_hidden_delay))
/* #APP */
 ;  519 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+11,r30
	rjmp .L916
.L653:
	cpi r16,lo8(2)
	breq .+2
	rjmp .L580
	cpi r24,lo8(2)
	breq .+2
	rjmp .L580
	ldd r24,Y+2
	ldd r25,Y+3
	adiw r24,14
	std Y+3,r25
	std Y+2,r24
	ld r24,Y
	ldd r25,Y+1
	sbiw r24,1
	std Y+1,r25
	st Y,r24
	rjmp .L580
.L629:
	ld r14,Y
	ldd r15,Y+1
	cpi r25,lo8(-127)
	brne .L654
	ldd r18,Y+2
	ldd r19,Y+3
	andi r18,240
	subi r18,-4
	sbci r19,-1
	std Y+3,r19
	std Y+2,r18
	ldi r24,lo8(-128)
	std Y+13,r24
	lds r18,jungle_game+282
	lds r19,jungle_game+282+1
	subi r18,-8
	sbci r19,-1
	cp r14,r18
	cpc r15,r19
	brlo .+2
	rjmp .L541
	rjmp .L682
.L654:
	add r14,r11
	adc r15,__zero_reg__
	sbrs r25,7
	rjmp .L656
	std Y+1,r15
	st Y,r14
	tst r11
	breq .L657
	sbrs r24,0
	rjmp .L658
	lds r24,jungle_game+284
	sbrc r24,0
	rjmp .L657
	rjmp .L541
.L658:
	ldd r24,Y+11
	subi r24,lo8(-(-1))
	std Y+11,r24
	tst r24
	breq .L659
.L657:
	ldd r24,Y+11
	subi r24,lo8(-(-1))
	std Y+11,r24
	cpse r24,__zero_reg__
	rjmp .L541
.L659:
	ldd r22,Y+2
	ldd r23,Y+3
	subi r22,-16
	sbci r23,-1
	movw r24,r14
	call JungleCollision
	tst r24
	brne .+2
	rjmp .L682
	std Y+13,__zero_reg__
	ldi r24,0
	ldi r25,lo8(-1)
	std Y+5,r25
	std Y+4,r24
	ldd r24,Y+12
	sbrs r24,0
	rjmp .L580
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	adiw r24,10
	std Y+1,r25
	st Y,r24
	ldi r24,lo8(64)
	ldi r25,lo8(1)
	std Y+5,r25
	std Y+4,r24
	rjmp .L580
.L656:
	sbrs r25,6
	rjmp .L662
	ldd r24,Y+11
	cpi r24,lo8(17)
	brne .L663
	ldd r18,Y+2
	ldd r19,Y+3
	subi r18,-16
	sbci r19,-1
	rjmp .L923
.L663:
	cpi r24,lo8(9)
	brne .L664
	ldd r18,Y+2
	ldd r19,Y+3
	subi r18,-8
	sbci r19,-1
.L923:
	std Y+3,r19
	std Y+2,r18
.L664:
	std Y+1,r15
	st Y,r14
	subi r24,lo8(-(-1))
	std Y+11,r24
	cpse r24,__zero_reg__
	rjmp .L665
	std Y+10,__zero_reg__
.L665:
	ldd r24,Y+10
	cpse r24,__zero_reg__
	rjmp .L580
	rjmp .L541
.L662:
	ldd r24,Y+14
	sbrs r24,7
	rjmp .L666
	ldd r24,Y+6
	ldd r25,Y+7
	sbrc r25,7
	rjmp .L667
	ldd r22,Y+2
	ldd r23,Y+3
	subi r22,-16
	sbci r23,-1
	movw r24,r14
	call JungleCollision
	cpi r24,lo8(2)
	brne .L668
	ldi r24,lo8(64)
	std Y+13,r24
	ldi r24,lo8(17)
	std Y+11,r24
	rjmp .L669
.L668:
	tst r24
	breq .L667
	ldd r24,Y+2
	ldd r25,Y+3
	andi r24,240
	adiw r24,4
	std Y+3,r25
	std Y+2,r24
	std Y+7,__zero_reg__
	std Y+6,__zero_reg__
	std Y+14,__zero_reg__
	ldd r24,Y+4
	ldd r25,Y+5
	sbrc r25,7
	rjmp .L931
	rjmp .L765
.L667:
	ldd r24,Y+6
	ldd r25,Y+7
	adiw r24,16
	std Y+7,r25
	std Y+6,r24
	rjmp .L671
.L666:
	subi r24,lo8(-(1))
	cpi r24,lo8(48)
	breq .L672
	std Y+14,r24
	rjmp .L673
.L672:
	std Y+14,__zero_reg__
.L673:
	lds r18,jungle_game+282
	lds r19,jungle_game+282+1
	ldd r22,Y+2
	ldd r23,Y+3
	subi r22,-16
	sbci r23,-1
	ldd r25,Y+5
	sub r25,r18
	add r25,r14
	movw r20,r18
	add r20,r25
	adc r21,__zero_reg__
	movw r24,r20
	call JungleCollision
	andi r24,lo8(-3)
	cpi r24,lo8(1)
	brne .+2
	rjmp .L671
	ldd r24,Y+12
	ldd r16,Y+4
	ldd r17,Y+5
	sbrs r24,1
	rjmp .L674
	ldd r24,Y+13
	cpi r24,lo8(2)
	brsh .L674
	subi r24,lo8(-(1))
	std Y+13,r24
	sbrc r17,7
	rjmp .L765
.L931:
	ldi r24,0
	ldi r25,lo8(-1)
	rjmp .L675
.L765:
	ldi r24,lo8(64)
	ldi r25,lo8(1)
.L675:
	std Y+5,r25
	std Y+4,r24
	rjmp .L671
.L674:
	movw r24,r28
	call enemy_target.isra.3
	lds r18,jungle_game+335
	andi r18,lo8(3)
	ldd r20,Y+2
	ldd r21,Y+3
	subi r20,-15
	sbci r21,-1
	movw r30,r24
	ldd r24,Z+2
	ldd r25,Z+3
	cp r20,r24
	cpc r21,r25
	brlt .L676
	ldi r24,lo8(2)
	eor r24,r18
	subi r24,lo8(-(-1))
	rjmp .L924
.L676:
	ldi r24,lo8(1)
	eor r24,r18
	neg r24
.L924:
	rol r24
	clr r24
	rol r24
	breq .L766
	ldi r24,lo8(96)
	ldi r25,lo8(-1)
	ldi r18,0
	ldi r19,lo8(-1)
	rjmp .L678
.L766:
	ldi r24,lo8(72)
	ldi r25,lo8(-1)
	ldi r18,0
	ldi r19,lo8(-2)
.L678:
	std Y+7,r19
	std Y+6,r18
	sbrc r17,7
	rjmp .L679
	neg r25
	neg r24
	sbc r25,__zero_reg__
.L679:
	std Y+5,r25
	std Y+4,r24
	ldi r24,lo8(-128)
	std Y+14,r24
	rjmp .L669
.L671:
	ldd r24,Y+13
	cpi r24,lo8(2)
	brsh .L669
	ldd r24,Y+4
	ldd r25,Y+5
	sbrc r25,7
	rjmp .L768
	ldi r24,lo8(8)
	ldi r25,0
	rjmp .L680
.L768:
	ldi r24,lo8(-8)
	ldi r25,lo8(-1)
.L680:
	add r24,r14
	adc r25,r15
	lds r18,jungle_game+282
	lds r19,jungle_game+282+1
	movw r20,r24
	sub r20,r18
	sbc r21,r19
	movw r18,r20
	subi r18,16
	sbc r19,__zero_reg__
	cpi r18,-32
	cpc r19,__zero_reg__
	brsh .L669
	ldd r22,Y+2
	ldd r23,Y+3
	call JungleCollision
	cpi r24,lo8(3)
	brne .L669
	ldd r24,Y+13
	subi r24,lo8(-(1))
	std Y+13,r24
	ldd r24,Y+4
	ldd r25,Y+5
	sbrc r25,7
	rjmp .L769
	ldi r24,0
	ldi r25,lo8(-1)
	rjmp .L681
.L769:
	ldi r24,lo8(64)
	ldi r25,lo8(1)
.L681:
	std Y+5,r25
	std Y+4,r24
.L669:
	ldd r20,Y+4
	ldd r21,Y+5
	movw r22,r28
	subi r22,-8
	sbci r23,-1
	ld r24,Y
	ldd r25,Y+1
	call integrate
	std Y+1,r25
	st Y,r24
	ldd r20,Y+6
	ldd r21,Y+7
	movw r22,r28
	subi r22,-9
	sbci r23,-1
	ldd r24,Y+2
	ldd r25,Y+3
	call integrate
	std Y+3,r25
	std Y+2,r24
	ld r18,Y
	ldd r19,Y+1
	subi r18,8
	sbc r19,__zero_reg__
	lds r20,jungle_game+282
	lds r21,jungle_game+282+1
	sub r18,r20
	sbc r19,r21
	cpi r18,-8
	cpc r19,__zero_reg__
	brsh .L682
	cpi r24,-24
	cpc r25,__zero_reg__
	brge .+2
	rjmp .L580
.L682:
	std Y+10,__zero_reg__
	rjmp .L541
.L689:
	ldi r24,lo8(jungle_game)
	mov r14,r24
	ldi r24,hi8(jungle_game)
	mov r15,r24
	tst r17
	breq .L683
	ldi r16,lo8(jungle_game+301)
	mov r14,r16
	ldi r16,hi8(jungle_game+301)
	mov r15,r16
.L683:
	movw r30,r14
	ldd r24,Z+21
	ldd r25,Z+22
	or r24,r25
	brne .L684
	ldd r24,Z+15
	tst r24
	breq .L684
.L685:
	subi r17,lo8(-(1))
.L579:
	lds r24,jungle_game+326
	cp r17,r24
	brlo .L689
	rjmp .L541
.L684:
	ldd r24,Y+10
	cpi r24,lo8(1)
	brne .L685
	movw r24,r28
	call enemy_vulnerable
	tst r24
	breq .L685
	movw r24,r28
	call JungleEnemyIsBackground
	cpse r24,__zero_reg__
	rjmp .L685
	lds r18,jungle_game+324
	cpse r17,__zero_reg__
	rjmp .L687
	lds r18,jungle_game+292
.L687:
	ldd r20,Y+2
	ldd r21,Y+3
	ld r22,Y
	ldd r23,Y+1
	ldi r16,0
	movw r24,r14
	call player_collision
	tst r24
	breq .L685
	movw r30,r14
	ldd r24,Z+21
	ldd r25,Z+22
	or r24,r25
	breq .L688
	ldi r24,lo8(2)
	std Y+10,r24
	ldi r24,lo8(17)
	std Y+11,r24
	lds r24,jungle_game+286
	lds r25,jungle_game+286+1
	adiw r24,1
	sts jungle_game+286+1,r25
	sts jungle_game+286,r24
	lds r24,jungle_game+334
	ori r24,lo8(2)
	sts jungle_game+334,r24
	rjmp .L685
.L688:
	movw r24,r14
	call kill_player
	rjmp .L685
.L541:
	inc r10
	ldi r31,lo8(7)
	cpse r10,r31
	rjmp .L690
.L693:
	lds r24,jungle_game+327
	cpi r24,lo8(10)
	brlo .+2
	rjmp .L701
	mov r20,r24
	ldi r21,0
	movw r30,r20
	lsl r30
	rol r31
	movw r18,r30
	subi r18,lo8(-(extra_triggers))
	sbci r19,hi8(-(extra_triggers))
	movw r30,r18
/* #APP */
 ;  910 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r22, Z+
	lpm r23, Z
	
 ;  0 "" 2
/* #NOAPP */
	lds r30,jungle_game+282
	lds r31,jungle_game+282+1
	cp r30,r22
	cpc r31,r23
	brsh .+2
	rjmp .L701
	subi r24,lo8(-(1))
	sts jungle_game+327,r24
	movw r30,r20
	subi r30,lo8(-(extra_kinds))
	sbci r31,hi8(-(extra_kinds))
/* #APP */
 ;  616 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r16, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r20
	subi r30,lo8(-(extra_attributes))
	sbci r31,hi8(-(extra_attributes))
/* #APP */
 ;  616 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r17, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r20
	subi r30,lo8(-(extra_y))
	sbci r31,hi8(-(extra_y))
/* #APP */
 ;  617 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r20, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r18
/* #APP */
 ;  617 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r22, Z+
	lpm r23, Z
	
 ;  0 "" 2
/* #NOAPP */
	subi r22,16
	sbci r23,-1
	ldi r24,lo8(1)
	cpi r16,lo8(16)
	brsh .L692
	ldi r24,0
.L692:
	ldi r18,0
	call place_enemy
	movw r28,r24
	or r24,r25
	brne .+2
	rjmp .L693
	ldi r24,lo8(32)
	std Y+11,r24
	cpi r16,lo8(2)
	brne .L694
	ori r17,lo8(48)
	std Y+12,r17
	std Y+14,__zero_reg__
	ldi r24,lo8(1)
	ldi r25,0
	std Y+7,r25
	std Y+6,r24
	std Y+13,__zero_reg__
	rjmp .L693
.L694:
	cpi r16,lo8(3)
	brne .L696
	ori r17,lo8(-48)
	std Y+12,r17
	ldi r24,lo8(-127)
	std Y+13,r24
	ldi r24,lo8(-128)
	ldi r25,lo8(1)
	std Y+5,r25
	std Y+4,r24
	rjmp .L693
.L696:
	cpi r16,lo8(16)
	brne .L697
	mov r24,r17
	ori r24,lo8(-32)
	std Y+12,r24
	ldi r24,lo8(33)
	std Y+11,r24
	ldi r24,lo8(16)
	ldi r25,0
	std Y+7,r25
	std Y+6,r24
	ldi r24,lo8(41)
	cpse r17,__zero_reg__
	ldi r24,lo8(38)
.L698:
	std Y+14,r24
	rjmp .L693
.L697:
	ldi r24,lo8(-16)
	std Y+12,r24
	ldi r24,lo8(32)
	ldi r25,0
	std Y+7,r25
	std Y+6,r24
	rjmp .L693
.L932:
	mov r20,r18
	ldi r21,0
	movw r30,r20
	lsl r30
	rol r31
	movw r24,r30
	subi r24,lo8(-(soldier_triggers))
	sbci r25,hi8(-(soldier_triggers))
	movw r30,r24
/* #APP */
 ;  912 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r22, Z+
	lpm r23, Z
	
 ;  0 "" 2
/* #NOAPP */
	lds r30,jungle_game+282
	lds r31,jungle_game+282+1
	cp r30,r22
	cpc r31,r23
	brsh .+2
	rjmp .L704
	subi r18,lo8(-(1))
	sts jungle_game+295,r18
	movw r30,r24
/* #APP */
 ;  914 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r22, Z+
	lpm r23, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r20
	subi r30,lo8(-(soldier_spawn_attributes))
	sbci r31,hi8(-(soldier_spawn_attributes))
/* #APP */
 ;  915 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r18, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r20
	subi r30,lo8(-(soldier_spawn_y))
	sbci r31,hi8(-(soldier_spawn_y))
/* #APP */
 ;  915 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r20, Z
	
 ;  0 "" 2
/* #NOAPP */
	subi r20,lo8(-(-4))
	subi r22,16
	sbci r23,-1
	ldi r24,0
	call place_enemy
	sbiw r24,0
	breq .L701
	ldi r18,lo8(-127)
	movw r28,r24
	std Y+13,r18
	ldi r18,lo8(1)
	std Y+11,r18
.L701:
	lds r18,jungle_game+295
	cpi r18,lo8(3)
	brsh .+2
	rjmp .L932
	rjmp .L704
.L933:
	mov r20,r24
	ldi r21,0
	movw r30,r20
	lsl r30
	rol r31
	movw r22,r30
	subi r22,lo8(-(sniper_triggers))
	sbci r23,hi8(-(sniper_triggers))
	movw r30,r22
/* #APP */
 ;  917 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
	lds r30,jungle_game+282
	lds r31,jungle_game+282+1
	cp r30,r18
	cpc r31,r19
	brsh .+2
	rjmp .L707
	subi r24,lo8(-(1))
	sts jungle_game+298,r24
	movw r30,r20
	subi r30,lo8(-(sniper_spawn_attributes))
	sbci r31,hi8(-(sniper_spawn_attributes))
/* #APP */
 ;  920 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r18, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r20
	subi r30,lo8(-(sniper_spawn_y))
	sbci r31,hi8(-(sniper_spawn_y))
/* #APP */
 ;  920 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r20, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r22
/* #APP */
 ;  919 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r22, Z+
	lpm r23, Z
	
 ;  0 "" 2
/* #NOAPP */
	ori r18,lo8(-128)
	subi r22,16
	sbci r23,-1
	ldi r24,0
	call place_enemy
	sbiw r24,0
	breq .L704
	ldi r18,0
	ldi r19,lo8(-1)
	movw r30,r24
	std Z+5,r19
	std Z+4,r18
.L704:
	lds r24,jungle_game+298
	cpi r24,lo8(7)
	brsh .+2
	rjmp .L933
	rjmp .L707
.L934:
	mov r20,r24
	ldi r21,0
	movw r30,r20
	lsl r30
	rol r31
	movw r22,r30
	subi r22,lo8(-(gun_triggers))
	sbci r23,hi8(-(gun_triggers))
	movw r30,r22
/* #APP */
 ;  922 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
	lds r30,jungle_game+282
	lds r31,jungle_game+282+1
	cp r30,r18
	cpc r31,r19
	brsh .+2
	rjmp .L710
	subi r24,lo8(-(1))
	sts jungle_game+299,r24
	movw r30,r20
	subi r30,lo8(-(gun_spawn_attributes))
	sbci r31,hi8(-(gun_spawn_attributes))
/* #APP */
 ;  925 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r18, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r20
	subi r30,lo8(-(gun_spawn_y))
	sbci r31,hi8(-(gun_spawn_y))
/* #APP */
 ;  925 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r20, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r22
/* #APP */
 ;  924 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r22, Z+
	lpm r23, Z
	
 ;  0 "" 2
/* #NOAPP */
	ori r18,lo8(32)
	subi r22,16
	sbci r23,-1
	ldi r24,0
	call place_enemy
	sbiw r24,0
	breq .L707
	ldi r18,lo8(8)
	ldi r19,0
	movw r28,r24
	std Y+7,r19
	std Y+6,r18
	ldi r18,lo8(3)
	std Y+14,r18
.L707:
	lds r24,jungle_game+299
	cpi r24,lo8(5)
	brsh .+2
	rjmp .L934
	rjmp .L710
.L935:
	mov r20,r25
	ldi r21,0
	movw r30,r20
	lsl r30
	rol r31
	movw r18,r30
	subi r18,lo8(-(turret_triggers))
	sbci r19,hi8(-(turret_triggers))
	movw r30,r18
/* #APP */
 ;  927 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r22, Z+
	lpm r23, Z
	
 ;  0 "" 2
/* #NOAPP */
	cp r12,r22
	cpc r13,r23
	brlo .L711
	subi r25,lo8(-(1))
	sts jungle_game+300,r25
	movw r30,r20
	subi r30,lo8(-(turret_spawn_attributes))
	sbci r31,hi8(-(turret_spawn_attributes))
/* #APP */
 ;  930 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r28, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r20
	subi r30,lo8(-(turret_spawn_y))
	sbci r31,hi8(-(turret_spawn_y))
/* #APP */
 ;  930 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r20, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r18
/* #APP */
 ;  929 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r22, Z+
	lpm r23, Z
	
 ;  0 "" 2
/* #NOAPP */
	mov r18,r28
	ori r18,lo8(16)
	subi r22,16
	sbci r23,-1
	ldi r24,0
	call place_enemy
	sbiw r24,0
	breq .L710
	ldi r18,lo8(8)
	ldi r19,0
	movw r30,r24
	std Z+7,r19
	std Z+6,r18
	mov r30,r28
	andi r30,lo8(1)
	subi r30,lo8(-(22))
	movw r28,r24
	std Y+14,r30
.L710:
	lds r25,jungle_game+300
	lds r12,jungle_game+282
	lds r13,jungle_game+282+1
	cpi r25,lo8(3)
	brsh .+2
	rjmp .L935
.L711:
	mov r16,r13
	clr r17
	lds r28,jungle_game+284
	lds r15,jungle_game+335
	lds r24,jungle_game+338
	cp r24,r16
	breq .L713
	sts jungle_game+338,r16
	sts jungle_game+339,__zero_reg__
.L713:
	lds r18,jungle_game+337
	cpi r18,lo8(2)
	brlo .+2
	rjmp .L714
	tst r18
	breq .L772
	lds r24,jungle_game+296
	tst r11
	breq .L716
	sbrs r28,0
	rjmp .L716
	subi r24,lo8(-(-1))
	sts jungle_game+296,r24
	ldi r25,lo8(1)
	tst r24
	breq .L715
	rjmp .L535
.L716:
	ldi r25,lo8(-2)
	add r25,r24
	sts jungle_game+296,r25
	cpi r24,lo8(2)
	brlo .+2
	rjmp .L535
.L772:
	ldi r25,0
.L715:
	lds r24,strength_now
	mov r19,r24
	lsl r19
	lsl r19
	add r24,r19
	ldi r19,lo8(-112)
	sub r19,r24
	sts jungle_game+296,r19
	cpse r24,__zero_reg__
	ldi r25,lo8(1)
.L717:
	cpse r18,__zero_reg__
	rjmp .L718
	ldi r24,lo8(1)
	sts jungle_game+337,r24
	rjmp .L535
.L718:
	mov r18,r28
	ldi r19,0
	add r18,r15
	adc r19,__zero_reg__
	add r18,r25
	adc r19,__zero_reg__
	lds r29,jungle_game+2
	sbrs r18,0
	rjmp .L720
	lds r24,jungle_game+326
	lds r29,jungle_game+303
	cpi r24,lo8(2)
	breq .L720
	ldi r29,0
.L720:
	mov r24,r28
	andi r24,lo8(3)
	breq .L774
	ldi r17,lo8(-16)
	cpi r24,lo8(1)
	brne .L721
	ldi r29,lo8(-16)
	rjmp .L721
.L774:
	ldi r17,lo8(16)
	ldi r29,0
.L721:
	ldi r24,lo8(-4)
	sts jungle_game+340,r24
	lds r24,jungle_game+339
	cpi r24,lo8(30)
	brlo .L722
	add r28,r15
	add r28,r19
	mov r24,r28
	andi r24,lo8(15)
	bst r28,3
	clr r4
	bld r4,0
	mov r5,__zero_reg__
	movw r30,r4
	subi r30,lo8(-(left_side.2599))
	sbci r31,hi8(-(left_side.2599))
/* #APP */
 ;  837 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldi r31,0
	andi r24,lo8(7)
	rjmp 2f
	1:
	asr r31
	ror r30
	2:
	dec r24
	brpl 1b
	ldi r24,lo8(-6)
	sbrc r30,0
	ldi r24,lo8(10)
.L723:
	sts jungle_game+340,r24
.L722:
	mov r28,r29
.L725:
	mov r22,r28
	ldi r23,0
	lds r18,jungle_game+340
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	add r24,r18
	adc r25,__zero_reg__
	call JungleCollision
	cpi r24,lo8(1)
	brne .L724
	ldi r24,lo8(-16)
	add r24,r28
	sts jungle_game+341,r24
	ldi r24,lo8(2)
	sts jungle_game+337,r24
	cpse r29,r28
	rjmp .L535
.L724:
	add r28,r17
	cpse r29,r28
	rjmp .L725
	rjmp .L535
.L714:
	sts jungle_game+337,__zero_reg__
	lds r8,jungle_game+341
	ldi r24,lo8(-64)
	add r24,r8
	cpi r24,lo8(-96)
	brlo .+2
	rjmp .L535
	lds r10,jungle_game+340
	mov r29,r10
	rol r29
	clr r29
	rol r29
	ldi r24,0
	mov r14,__zero_reg__
.L726:
	lds r25,jungle_game+326
	cp r24,r25
	brsh .L936
	ldi r30,lo8(jungle_game)
	ldi r31,hi8(jungle_game)
	tst r24
	breq .L727
	ldi r30,lo8(jungle_game+301)
	ldi r31,hi8(jungle_game+301)
.L727:
	ld r25,Z
	ldd r18,Z+13
	cpi r18,lo8(2)
	breq .L728
	sub r25,r12
	tst r29
	breq .L729
	cpi r25,lo8(-64)
	brsh .L834
	rjmp .L728
.L729:
	cpi r25,lo8(64)
	brsh .L728
.L834:
	clr r14
	inc r14
.L728:
	subi r24,lo8(-(1))
	rjmp .L726
.L936:
	call enemies_attack
	tst r24
	brne .+2
	rjmp .L535
	add r12,r10
	adc r13,__zero_reg__
	mov r9,__zero_reg__
	movw r22,r8
	movw r24,r12
	call JungleCollision
	cpi r24,lo8(3)
	brne .+2
	rjmp .L535
	ldi r24,lo8(8)
	ldi r25,0
	tst r29
	breq .L734
	ldi r24,lo8(-8)
	ldi r25,lo8(-1)
.L734:
	movw r22,r8
	add r24,r12
	adc r25,r13
	call JungleCollision
	cpi r24,lo8(3)
	brne .+2
	rjmp .L535
	ldi r24,0
.L736:
	ldi r20,lo8(15)
	mul r24,r20
	movw r30,r0
	clr __zero_reg__
	subi r30,lo8(-(jungle_game))
	sbci r31,hi8(-(jungle_game))
	ldd r25,Z+33
	tst r25
	breq .L735
	subi r24,lo8(-(1))
	cpi r24,lo8(7)
	brne .L736
	rjmp .L535
.L568:
	lds r18,jungle_game+324
	ldi r24,lo8(jungle_game+301)
	mov r14,r24
	ldi r24,hi8(jungle_game+301)
	mov r15,r24
	jmp .L741
.L735:
	movw r30,r16
	subi r30,lo8(-(rules.2598))
	sbci r31,hi8(-(rules.2598))
/* #APP */
 ;  857 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	cpi r30,lo8(-1)
	brne .+2
	rjmp .L535
	sbrs r30,7
	rjmp .L737
	sbrc r28,0
	rjmp .L535
.L737:
	sbrs r30,6
	rjmp .L738
	mov r24,r28
	ldi r25,0
	andi r24,3
	clr r25
	or r24,r25
	brne .L535
.L738:
	tst r14
	breq .L739
	lds r24,jungle_game+339
	cpi r24,lo8(30)
	brlo .L535
.L739:
	ldi r25,lo8(1)
	eor r29,r25
	tst r11
	breq .L740
	mov r24,r15
	ldi r25,0
	andi r24,3
	clr r25
	or r24,r25
	brne .L740
	lds r28,jungle_game+336
	subi r28,lo8(-(1))
	mov r24,r28
	andi r24,lo8(2)
	ldi r22,lo8(32)
	or r24,r29
	call new_soldier
	subi r28,lo8(-(1))
	mov r24,r28
	andi r24,lo8(2)
	ldi r22,lo8(16)
	or r24,r29
	call new_soldier
	ldi r24,lo8(1)
	add r24,r28
	andi r24,lo8(2)
	ldi r22,lo8(1)
	or r24,r29
	call new_soldier
	rjmp .L535
.L740:
	add r28,r15
	mov r24,r28
	andi r24,lo8(2)
	ldi r22,lo8(1)
	or r24,r29
	call new_soldier
	lds r24,jungle_game+339
	subi r24,lo8(-(1))
	sts jungle_game+339,r24
.L535:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(16)
	jmp __epilogue_restores__ + ((18 - 16) * 2)
	.size	update_enemies, .-update_enemies
	.section	.text.JungleGameStart,"ax",@progbits
.global	JungleGameStart
	.type	JungleGameStart, @function
JungleGameStart:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	ldi r18,lo8(103)
	ldi r19,lo8(1)
	ldi r30,lo8(jungle_game)
	ldi r31,hi8(jungle_game)
	movw r26,r30
	movw r20,r18
	0:
	st X+,__zero_reg__
	subi r20,1
	sbci r21,0
	brne 0b
	ldi r25,lo8(2)
	sts jungle_game+294,r25
	cpi r24,lo8(2)
	breq .L941
	ldi r24,lo8(1)
	rjmp .L938
.L941:
	ldi r24,lo8(2)
.L938:
	sts jungle_game+326,r24
	ldi r28,lo8(2)
	sts jungle_game+325,r28
	ldi r24,lo8(-31)
	ldi r25,lo8(-84)
	sts jungle_game+335+1,r25
	sts jungle_game+335,r24
	ldi r24,lo8(1)
	sts jungle_game+337,r24
	ldi r24,lo8(-112)
	sts jungle_game+296,r24
	ldi r24,lo8(jungle_game)
	ldi r25,hi8(jungle_game)
	call spawn_player
	lds r24,jungle_game+326
	cpi r24,lo8(2)
	brne .L939
	ldi r24,lo8(jungle_game+301)
	ldi r25,hi8(jungle_game+301)
	call spawn_player
	rjmp .L937
.L939:
	sts jungle_game+314,r28
.L937:
/* epilogue start */
	pop r28
	ret
	.size	JungleGameStart, .-JungleGameStart
	.section	.text.JungleGameInit,"ax",@progbits
.global	JungleGameInit
	.type	JungleGameInit, @function
JungleGameInit:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(1)
	call JungleGameStart
	ret
	.size	JungleGameInit, .-JungleGameInit
	.section	.text.JungleGameTickPair,"ax",@progbits
.global	JungleGameTickPair
	.type	JungleGameTickPair, @function
JungleGameTickPair:
	ldi r26,lo8(2)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 6) * 2)
1:
/* prologue: function */
/* frame size = 2 */
/* stack size = 8 */
.L__stack_usage = 8
	mov r14,r24
	mov r16,r22
	sts jungle_game+334,__zero_reg__
	lds r24,jungle_game+328
	cpi r24,lo8(8)
	breq .+2
	rjmp .L944
	lds r24,jungle_game+293
	cpse r24,__zero_reg__
	rjmp .L944
	std Y+1,r14
	std Y+2,r22
	lds r25,jungle_game+338
	lds r24,jungle_game+329
	cpse r25,__zero_reg__
	rjmp .L945
	cpse r24,__zero_reg__
	rjmp .L946
	lds r25,jungle_game+13
	tst r25
	breq .L947
	lds r25,jungle_game+314
	cpse r25,__zero_reg__
	rjmp .L946
.L947:
	ldi r25,lo8(1)
	sts jungle_game+338,r25
.L945:
	std Y+2,__zero_reg__
	std Y+1,__zero_reg__
	sts jungle_game+324,__zero_reg__
	sts jungle_game+292,__zero_reg__
	cpse r24,__zero_reg__
	rjmp .L946
	lds r24,jungle_game+338
	cpi r24,lo8(3)
	brne .L948
	ldi r24,lo8(9)
	sts jungle_game+328,r24
	rjmp .L946
.L948:
	cpi r24,lo8(1)
	brne .L949
	lds r25,jungle_game+13
	cpi r25,lo8(2)
	breq .L950
	lds r24,jungle_game+7
	cpse r24,__zero_reg__
	rjmp .L946
.L950:
	lds r24,jungle_game+314
	cpi r24,lo8(2)
	breq .L951
	lds r18,jungle_game+308
	cpse r18,__zero_reg__
	rjmp .L946
.L951:
	ldi r18,lo8(2)
	eor r25,r18
	sbrc r25,7
	neg r25
	neg r25
	rol r25
	clr r25
	rol r25
	sts jungle_game+340,r25
	eor r24,r18
	sbrc r24,7
	neg r24
	neg r24
	rol r24
	clr r24
	rol r24
	sts jungle_game+341,r24
	sts jungle_game+338,r18
	ldi r24,lo8(-16)
	sts jungle_game+296,r24
	ldi r24,lo8(33)
	rjmp .L1059
.L949:
	ldi r19,0
	ldi r24,0
	ldi r26,lo8(jungle_game)
	ldi r27,hi8(jungle_game)
	ldi r16,lo8(jungle_game+340)
	ldi r17,hi8(jungle_game+340)
.L957:
	movw r30,r16
	ld r18,Z
	tst r18
	breq .L952
	ld r25,X
	lds r20,jungle_game+282
	sub r25,r20
	cpi r18,lo8(2)
	brne .L953
	movw r30,r26
	ldd r20,Z+7
	tst r20
	breq .L953
	ldi r18,lo8(3)
	rjmp .L1058
.L953:
	ldi r20,lo8(1)
	ldi r21,0
	add r20,r28
	adc r21,r29
	add r20,r24
	adc r21,__zero_reg__
	ldi r22,lo8(-127)
	cpi r18,lo8(2)
	breq .L955
	ldi r22,lo8(1)
.L955:
	movw r30,r20
	st Z,r22
	cpi r18,lo8(1)
	brne .L954
	cpi r25,lo8(-112)
	brlo .L956
	ldi r18,lo8(2)
.L1058:
	movw r30,r16
	st Z,r18
.L954:
	cpi r25,lo8(-8)
	brlo .L956
	movw r30,r16
	st Z,__zero_reg__
	ldi r20,lo8(64)
	ldi r21,lo8(13)
	st X+,r20
	st X,r21
.L956:
	movw r30,r16
	ld r25,Z
	or r19,r25
.L952:
	subi r24,lo8(-(1))
	subi r16,-1
	sbci r17,-1
	ldi r26,lo8(jungle_game+301)
	ldi r27,hi8(jungle_game+301)
	cpi r24,lo8(2)
	brne .L957
	lds r24,jungle_game+284
	sbrs r24,0
	rjmp .L958
	lds r24,jungle_game+296
	subi r24,lo8(-(-1))
	sts jungle_game+296,r24
	tst r24
	breq .L959
.L958:
	cpse r19,__zero_reg__
	rjmp .L946
.L959:
	ldi r24,lo8(3)
	sts jungle_game+338,r24
	ldi r24,lo8(-96)
.L1059:
	sts jungle_game+329,r24
.L946:
	lds r24,jungle_game+328
	cpi r24,lo8(9)
	brne .+2
	rjmp .L943
	ldd r14,Y+1
	ldd r16,Y+2
.L944:
	lds r20,jungle_game+292
	com r20
	and r20,r14
	sts jungle_game+292,r14
	lds r17,jungle_game+324
	com r17
	and r17,r16
	sts jungle_game+324,r16
	lds r24,jungle_game+326
	cpi r24,lo8(1)
	brne .L962
	sbrc r20,5
	rjmp .L963
.L962:
	mov r25,r17
	or r25,r20
	sbrs r25,4
	rjmp .L964
	lds r25,jungle_game+328
	cpi r25,lo8(9)
	breq .L963
	lds r25,jungle_game+13
	cpi r25,lo8(2)
	brne .L965
	cpi r24,lo8(1)
	breq .L963
	lds r25,jungle_game+314
	cpi r25,lo8(2)
	brne .L965
.L963:
	call JungleGameStart
	sts jungle_game+292,r14
	sts jungle_game+324,r16
	rjmp .L943
.L965:
	lds r25,jungle_game+293
	ldi r24,lo8(1)
	eor r24,r25
	sts jungle_game+293,r24
.L964:
	lds r24,jungle_game+293
	cpse r24,__zero_reg__
	rjmp .L943
	lds r24,jungle_game+328
	cpi r24,lo8(9)
	brne .+2
	rjmp .L943
	lds r24,jungle_game+284
	lds r25,jungle_game+284+1
	adiw r24,1
	sts jungle_game+284+1,r25
	sts jungle_game+284,r24
	lds r24,jungle_game+335
	lds r25,jungle_game+335+1
	mov r18,r17
	eor r18,r20
	eor r25,r18
	sbiw r24,0
	brne .L966
	ldi r24,lo8(-31)
	ldi r25,lo8(-84)
.L966:
	movw r18,r24
	lsr r19
	mov r19,r18
	clr r18
	ror r19
	ror r18
	eor r24,r18
	eor r25,r19
	movw r18,r24
	mov r18,r19
	clr r19
	lsr r18
	eor r24,r18
	eor r25,r19
	mov r19,r24
	clr r18
	eor r24,r18
	eor r25,r19
	sts jungle_game+335+1,r25
	sts jungle_game+335,r24
	lds r15,jungle_game+282
	lds r24,jungle_game
	lds r25,jungle_game+1
	cp r24,__zero_reg__
	sbci r25,13
	brsh .L967
	mov r22,r14
	ldi r24,lo8(jungle_game)
	ldi r25,hi8(jungle_game)
	call update_player.part.9
.L967:
	lds r24,jungle_game+326
	cpi r24,lo8(2)
	brne .L968
	lds r24,jungle_game+301
	lds r25,jungle_game+301+1
	cp r24,__zero_reg__
	sbci r25,13
	brsh .L968
	mov r20,r17
	mov r22,r16
	ldi r24,lo8(jungle_game+301)
	ldi r25,hi8(jungle_game+301)
	call update_player.part.9
.L968:
	ldi r25,0
	ldi r24,0
.L969:
	lds r18,jungle_game+326
	cp r25,r18
	brsh .L1060
	ldi r18,lo8(jungle_game)
	ldi r19,hi8(jungle_game)
	tst r25
	breq .L970
	ldi r18,lo8(jungle_game+301)
	ldi r19,hi8(jungle_game+301)
.L970:
	movw r30,r18
	ldd r20,Z+18
	mov r30,r20
	ldi r31,0
	andi r30,7
	clr r31
	subi r30,lo8(-(strength.2236))
	sbci r31,hi8(-(strength.2236))
/* #APP */
 ;  351 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r20, Z
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r18
	ldd r18,Z+13
	cpi r18,lo8(2)
	breq .L999
	cp r24,r20
	brlo .L971
.L999:
	mov r20,r24
.L971:
	subi r25,lo8(-(1))
	mov r24,r20
	rjmp .L969
.L1060:
	sts strength_now,r24
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	lds r18,jungle_game+342
	cpse r18,__zero_reg__
	rjmp .L975
	movw r18,r24
	subi r18,-95
	sbci r19,11
	cpi r18,95
	cpc r19,__zero_reg__
	brsh .L976
.L975:
	sts jungle_game+342,__zero_reg__
	adiw r24,1
	sts jungle_game+282+1,r25
	sts jungle_game+282,r24
	ldi r30,lo8(jungle_game)
	ldi r31,hi8(jungle_game)
.L978:
	movw r18,r24
	subi r18,-25
	sbci r19,-1
	ld r20,Z
	ldd r21,Z+1
	cp r20,r18
	cpc r21,r19
	brsh .L977
	std Z+1,r19
	st Z,r18
.L977:
	subi r30,lo8(jungle_game+301)
	sbci r31,hi8(jungle_game+301)
	breq .L976
	ldi r30,lo8(jungle_game+301)
	ldi r31,hi8(jungle_game+301)
	rjmp .L978
.L976:
	lds r24,jungle_game
	lds r25,jungle_game+1
	lds r18,jungle_game+326
	cpi r18,lo8(2)
	brne .L979
	lds r18,jungle_game+314
	cpi r18,lo8(2)
	breq .L979
	lds r20,jungle_game+13
	lds r18,jungle_game+301
	lds r19,jungle_game+301+1
	cpi r20,lo8(2)
	breq .L980
	cp r24,r18
	cpc r25,r19
	brsh .L979
.L980:
	movw r24,r18
.L979:
	ldi r18,lo8(1)
	cpi r24,-26
	sbci r25,12
	brsh .L981
	ldi r18,0
.L981:
	sts jungle_game+297,r18
	mov r14,__zero_reg__
	ldi r20,lo8(16)
	ldi r21,lo8(3)
.L992:
	ldi r18,0
.L982:
	lds r24,jungle_game+326
	mov r16,r14
	ldi r17,0
	cp r18,r24
	brsh .L1061
	ldi r30,lo8(jungle_game)
	ldi r31,hi8(jungle_game)
	tst r18
	breq .L983
	ldi r30,lo8(jungle_game+301)
	ldi r31,hi8(jungle_game+301)
.L983:
	movw r26,r16
	subi r26,lo8(-(jungle_game+330))
	sbci r27,hi8(-(jungle_game+330))
	ld r24,X
	cpse r24,__zero_reg__
	rjmp .L984
	ldd r24,Z+13
	cpse r24,__zero_reg__
	rjmp .L984
	ld r24,Z
	ldd r25,Z+1
	adiw r24,23
	sub r24,r20
	sbc r25,r21
	sbiw r24,47
	brsh .L984
	ldi r24,lo8(6)
	st X,r24
.L984:
	subi r18,lo8(-(1))
	rjmp .L982
.L1061:
	subi r16,lo8(-(jungle_game))
	sbci r17,hi8(-(jungle_game))
	movw r30,r16
	subi r30,-74
	sbci r31,-2
	ld r24,Z
	cpse r24,__zero_reg__
	rjmp .L986
	subi r20,-16
	sbc r21,__zero_reg__
	lds r24,jungle_game+282
	lds r25,jungle_game+282+1
	cp r24,r20
	cpc r25,r21
	brlo .L987
	ldi r17,lo8(12)
	add r17,r14
	mov r24,r17
	call slot_of
	cpi r24,lo8(16)
	brlo .L987
	mov r22,r17
	ldi r24,lo8(15)
	call claim_slot
	rjmp .L987
.L986:
	ldi r25,lo8(-1)
	add r25,r24
	st Z,r25
	movw r30,r16
	subi r30,-76
	sbci r31,-2
	ld r18,Z
	cpi r25,lo8(5)
	brne .L988
	cpi r18,lo8(-128)
	brne .L988
	ldi r24,lo8(12)
	add r24,r14
	call slot_of
	cpi r24,lo8(16)
	brsh .L989
	mov r30,r24
	ldi r31,0
	subi r30,lo8(-(jungle_game+343))
	sbci r31,hi8(-(jungle_game+343))
	st Z,__zero_reg__
.L989:
	movw r30,r16
	subi r30,-74
	sbci r31,-2
	ldi r24,lo8(6)
	st Z,r24
	rjmp .L987
.L988:
	cpse r25,__zero_reg__
	rjmp .L990
	movw r30,r16
	subi r30,-76
	sbci r31,-2
	subi r18,lo8(-(32))
	st Z,r18
	sbiw r30,2
	ldi r18,lo8(56)
	st Z,r18
.L990:
	andi r24,lo8(-5)
	cpi r24,lo8(1)
	breq .L1000
	cpi r25,lo8(52)
	brne .L987
.L1000:
	ldi r22,lo8(43)
	ldi r24,lo8(12)
	add r24,r14
	call claim_blast
.L987:
	inc r14
	ldi r20,lo8(48)
	ldi r21,lo8(4)
	ldi r24,lo8(2)
	cpse r14,r24
	rjmp .L992
	lds r24,jungle_game+282
	sub r24,r15
	call update_enemies
	lds r24,jungle_game+282
	sub r24,r15
	call update_bullets
	lds r24,jungle_game+329
	tst r24
	breq .L943
	subi r24,lo8(-(-1))
	sts jungle_game+329,r24
	cpse r24,__zero_reg__
	rjmp .L943
	lds r24,jungle_game+328
	cpi r24,lo8(8)
	brsh .L943
	subi r24,lo8(-(1))
	sts jungle_game+328,r24
	cpi r24,lo8(8)
	brne .L998
	ldi r24,lo8(55)
	rjmp .L993
.L998:
	ldi r24,lo8(8)
.L993:
	sts jungle_game+329,r24
.L943:
/* epilogue start */
	adiw r28,2
	ldi r30, lo8(6)
	jmp __epilogue_restores__ + ((18 - 6) * 2)
	.size	JungleGameTickPair, .-JungleGameTickPair
	.section	.text.JungleGameTick,"ax",@progbits
.global	JungleGameTick
	.type	JungleGameTick, @function
JungleGameTick:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r22,0
	call JungleGameTickPair
	ret
	.size	JungleGameTick, .-JungleGameTick
	.section	.text.JunglePlayerPose,"ax",@progbits
.global	JunglePlayerPose
	.type	JunglePlayerPose, @function
JunglePlayerPose:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	ldd r24,Z+13
	cpse r24,__zero_reg__
	rjmp .L1075
	ldd r24,Z+12
	tst r24
	breq .L1065
	sbrc r24,2
	rjmp .L1066
	ldd r24,Z+14
	cpi r24,lo8(11)
	brlo .+2
	rjmp .L1082
	ldi r24,lo8(30)
	ret
.L1066:
	sbrs r24,3
	rjmp .L1067
	ldd r24,Z+14
	cpi r24,lo8(4)
	brsh .+2
	rjmp .L1082
	ldi r24,lo8(26)
	ret
.L1067:
	ldd r24,Z+11
	ldi r25,lo8(-3)
	add r25,r24
	cpi r25,lo8(4)
	brsh .+2
	rjmp .L1078
	ldd r25,Z+14
	tst r25
	brne .+2
	rjmp .L1079
	cpi r24,lo8(9)
	brne .+2
	rjmp .L1080
	tst r24
	brne .+2
	rjmp .L1080
	cpi r24,lo8(8)
	brne .+2
	rjmp .L1081
	cpi r24,lo8(1)
	brne .+2
	rjmp .L1081
	ldi r24,lo8(29)
	ret
.L1065:
	ldd r24,Z+8
	cpse r24,__zero_reg__
	rjmp .L1082
	ldd r24,Z+16
	subi r24,lo8(-(-1))
	ldd r25,Z+7
	tst r25
	breq .L1068
	ldi r22,lo8(5)
	call __udivmodqi4
	andi r24,lo8(1)
	subi r24,lo8(-(8))
	ret
.L1068:
	ldd r25,Z+17
	cpse r25,__zero_reg__
	rjmp .L1069
	ldi r23,0
	andi r22,15
	clr r23
	cpi r22,4
	cpc r23,__zero_reg__
	breq .L1083
	cpi r22,8
	cpc r23,__zero_reg__
	breq .L1084
	ldi r24,lo8(15)
	ret
.L1069:
	lsr r24
	lsr r24
	lsr r24
	ldi r18,lo8(6)
	mov r22,r18
	call __udivmodqi4
	mov r24,r25
	ldd r25,Z+11
	cpi r25,lo8(8)
	breq .L1085
	cpi r25,lo8(1)
	brne .L1070
.L1085:
	ldi r22,lo8(3)
	call __udivmodqi4
	ldi r24,lo8(16)
	rjmp .L1093
.L1070:
	cp r25,r18
	breq .L1086
	cpi r25,lo8(3)
	brne .L1072
.L1086:
	ldi r22,lo8(3)
	call __udivmodqi4
	ldi r24,lo8(19)
	rjmp .L1093
.L1072:
	ldd r25,Z+14
	tst r25
	breq .L1074
	ldi r22,lo8(3)
	call __udivmodqi4
	ldi r24,lo8(13)
.L1093:
	add r24,r25
	ret
.L1074:
	mov r30,r24
	ldi r31,0
	subi r30,lo8(-(running.2805))
	sbci r31,hi8(-(running.2805))
/* #APP */
 ;  1127 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	ret
.L1075:
	ldi r24,lo8(12)
	ret
.L1078:
	ldi r24,lo8(24)
	ret
.L1079:
	ldi r24,lo8(25)
	ret
.L1080:
	ldi r24,lo8(27)
	ret
.L1081:
	ldi r24,lo8(28)
	ret
.L1082:
	ldi r24,lo8(5)
	ret
.L1083:
	ldi r24,lo8(23)
	ret
.L1084:
	ldi r24,lo8(22)
	ret
	.size	JunglePlayerPose, .-JunglePlayerPose
	.section	.text.JunglePlayerSprite,"ax",@progbits
.global	JunglePlayerSprite
	.type	JunglePlayerSprite, @function
JunglePlayerSprite:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	subi r30,-36
	sbci r31,-2
	ld r22,Z
	call JunglePlayerPose
	ret
	.size	JunglePlayerSprite, .-JunglePlayerSprite
	.section	.text.JungleEnemySprite,"ax",@progbits
.global	JungleEnemySprite
	.type	JungleEnemySprite, @function
JungleEnemySprite:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24
	call JungleEnemyIsBackground
	tst r24
	breq .L1096
	ldd r30,Y+14
	ldi r24,lo8(-128)
	add r24,r30
	rjmp .L1097
.L1096:
	ldd r24,Y+12
	ldi r25,0
	movw r20,r24
	andi r20,176
	clr r21
	cpi r20,-112
	cpc r21,__zero_reg__
	brne .L1098
	ldd r18,Y+13
	sbrc r18,7
	rjmp .L1102
	andi r24,7
	clr r25
	ldi r22,lo8(6)
	ldi r23,0
	call __divmodhi4
	movw r30,r24
	subi r30,lo8(-(items.2815))
	sbci r31,hi8(-(items.2815))
	rjmp .L1106
.L1098:
	ldd r18,Y+10
	cpi r20,-128
	cpc r21,__zero_reg__
	brne .L1099
	andi r24,3
	clr r25
	sbiw r24,2
	breq .L1103
	ldi r24,0
	ldi r25,0
	rjmp .L1100
.L1103:
	ldi r24,lo8(7)
	ldi r25,0
.L1100:
	ldi r30,lo8(6)
	ldi r31,0
	cpi r18,lo8(2)
	breq .L1101
	ldd r30,Y+14
	ldi r31,0
.L1101:
	add r30,r24
	adc r31,r25
	subi r30,lo8(-(sniper_sprite_codes))
	sbci r31,hi8(-(sniper_sprite_codes))
	rjmp .L1106
.L1099:
	ldi r24,lo8(39)
	cpi r18,lo8(2)
	breq .L1097
	ldd r24,Y+14
	lsr r24
	lsr r24
	lsr r24
	ldi r22,lo8(6)
	call __udivmodqi4
	mov r30,r25
	ldi r31,0
	subi r30,lo8(-(walking.2822))
	sbci r31,hi8(-(walking.2822))
.L1106:
/* #APP */
 ;  1139 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/gameplay.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	rjmp .L1097
.L1102:
	ldi r24,lo8(77)
.L1097:
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	JungleEnemySprite, .-JungleEnemySprite
	.section	.progmem.data.walking.2822,"a",@progbits
	.type	walking.2822, @object
	.size	walking.2822, 6
walking.2822:
	.byte	59
	.byte	60
	.byte	61
	.byte	63
	.byte	60
	.byte	62
	.section	.progmem.data.items.2815,"a",@progbits
	.type	items.2815, @object
	.size	items.2815, 6
items.2815:
	.byte	51
	.byte	52
	.byte	49
	.byte	47
	.byte	50
	.byte	48
	.section	.progmem.data.running.2805,"a",@progbits
	.type	running.2805, @object
	.size	running.2805, 6
running.2805:
	.byte	2
	.byte	3
	.byte	4
	.byte	5
	.byte	3
	.byte	6
	.section	.progmem.data.rules.2598,"a",@progbits
	.type	rules.2598, @object
	.size	rules.2598, 13
rules.2598:
	.byte	-1
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	-128
	.byte	64
	.byte	64
	.byte	-128
	.byte	-1
	.byte	-1
	.section	.progmem.data.left_side.2599,"a",@progbits
	.type	left_side.2599, @object
	.size	left_side.2599, 2
left_side.2599:
	.byte	82
	.byte	103
	.section	.progmem.data.boxes.2112,"a",@progbits
	.type	boxes.2112, @object
	.size	boxes.2112, 64
boxes.2112:
	.byte	-9
	.byte	-15
	.byte	18
	.byte	40
	.byte	-8
	.byte	-22
	.byte	16
	.byte	30
	.byte	-15
	.byte	-12
	.byte	30
	.byte	13
	.byte	-8
	.byte	-13
	.byte	16
	.byte	36
	.byte	-13
	.byte	-8
	.byte	26
	.byte	26
	.byte	-11
	.byte	-15
	.byte	22
	.byte	18
	.byte	-19
	.byte	-20
	.byte	38
	.byte	16
	.byte	-11
	.byte	-22
	.byte	22
	.byte	43
	.byte	-8
	.byte	-3
	.byte	16
	.byte	16
	.byte	-7
	.byte	-11
	.byte	14
	.byte	14
	.byte	-14
	.byte	-15
	.byte	28
	.byte	6
	.byte	-7
	.byte	-18
	.byte	14
	.byte	35
	.byte	-7
	.byte	-2
	.byte	20
	.byte	20
	.byte	-6
	.byte	-10
	.byte	12
	.byte	12
	.byte	-12
	.byte	-13
	.byte	24
	.byte	4
	.byte	-5
	.byte	-16
	.byte	10
	.byte	31
	.section	.progmem.data.components.2367,"a",@progbits
	.type	components.2367, @object
	.size	components.2367, 14
components.2367:
	.byte	0
	.byte	-1
	.byte	66
	.byte	-9
	.byte	-128
	.byte	-35
	.byte	-75
	.byte	-75
	.byte	-35
	.byte	-128
	.byte	-9
	.byte	66
	.byte	-1
	.byte	0
	.section	.progmem.data.speed_y.2536,"a",@progbits
	.type	speed_y.2536, @object
	.size	speed_y.2536, 4
speed_y.2536:
	.byte	96
	.byte	-96
	.byte	-48
	.byte	-16
	.section	.progmem.data.speed_x.2535,"a",@progbits
	.type	speed_x.2535, @object
	.size	speed_x.2535, 4
speed_x.2535:
	.byte	-91
	.byte	20
	.byte	102
	.byte	-99
	.section	.progmem.data.strength.2236,"a",@progbits
	.type	strength.2236, @object
	.size	strength.2236, 8
strength.2236:
	.byte	0
	.byte	2
	.byte	1
	.byte	3
	.byte	2
	.byte	0
	.byte	0
	.byte	0
	.section	.progmem.data.amounts.2130,"a",@progbits
	.type	amounts.2130, @object
	.size	amounts.2130, 16
amounts.2130:
	.byte	-15
	.byte	-14
	.byte	-11
	.byte	-6
	.byte	0
	.byte	6
	.byte	11
	.byte	14
	.byte	15
	.byte	14
	.byte	11
	.byte	6
	.byte	0
	.byte	-6
	.byte	-11
	.byte	-14
	.section	.progmem.data.phases.2165,"a",@progbits
	.type	phases.2165, @object
	.size	phases.2165, 12
phases.2165:
	.byte	12
	.byte	14
	.byte	0
	.byte	2
	.byte	0
	.byte	8
	.byte	6
	.byte	8
	.byte	10
	.byte	12
	.byte	12
	.byte	4
	.section	.progmem.data.fan.2139,"a",@progbits
	.type	fan.2139, @object
	.size	fan.2139, 5
fan.2139:
	.byte	0
	.byte	1
	.byte	-1
	.byte	2
	.byte	-2
	.section	.bss.strength_now,"aw",@nobits
	.type	strength_now, @object
	.size	strength_now, 1
strength_now:
	.zero	1
	.section	.progmem.data.spread_aim,"a",@progbits
	.type	spread_aim, @object
	.size	spread_aim, 12
spread_aim:
	.byte	0
	.byte	4
	.byte	8
	.byte	12
	.byte	8
	.byte	24
	.byte	20
	.byte	24
	.byte	28
	.byte	0
	.byte	0
	.byte	16
	.section	.progmem.data.spread_velocity,"a",@progbits
	.type	spread_velocity, @object
	.size	spread_velocity, 36
spread_velocity:
	.word	0
	.word	147
	.word	291
	.word	426
	.word	543
	.word	636
	.word	708
	.word	753
	.word	765
	.word	0
	.word	171
	.word	339
	.word	497
	.word	633
	.word	742
	.word	826
	.word	878
	.word	892
	.section	.progmem.data.bullet_dy,"a",@progbits
	.type	bullet_dy, @object
	.size	bullet_dy, 24
bullet_dy:
	.word	-768
	.word	-543
	.word	0
	.word	543
	.word	0
	.word	0
	.word	543
	.word	0
	.word	-543
	.word	-768
	.word	-768
	.word	768
	.section	.progmem.data.bullet_dx,"a",@progbits
	.type	bullet_dx, @object
	.size	bullet_dx, 24
bullet_dx:
	.word	0
	.word	543
	.word	768
	.word	543
	.word	768
	.word	-768
	.word	-543
	.word	-768
	.word	-543
	.word	0
	.word	0
	.word	0
	.section	.progmem.data.bullet_origin,"a",@progbits
	.type	bullet_origin, @object
	.size	bullet_origin, 48
bullet_origin:
	.byte	5
	.byte	-27
	.byte	13
	.byte	-16
	.byte	16
	.byte	-5
	.byte	13
	.byte	6
	.byte	16
	.byte	9
	.byte	-16
	.byte	9
	.byte	-13
	.byte	6
	.byte	-16
	.byte	-5
	.byte	-13
	.byte	-16
	.byte	-5
	.byte	-27
	.byte	0
	.byte	0
	.byte	0
	.byte	16
	.byte	0
	.byte	-16
	.byte	15
	.byte	-15
	.byte	16
	.byte	0
	.byte	15
	.byte	15
	.byte	0
	.byte	16
	.byte	0
	.byte	16
	.byte	-15
	.byte	15
	.byte	-16
	.byte	0
	.byte	-15
	.byte	-15
	.byte	0
	.byte	-16
	.byte	0
	.byte	16
	.byte	0
	.byte	16
	.section	.progmem.data.aim_table,"a",@progbits
	.type	aim_table, @object
	.size	aim_table, 32
aim_table:
	.byte	2
	.byte	2
	.byte	7
	.byte	2
	.byte	4
	.byte	3
	.byte	6
	.byte	2
	.byte	0
	.byte	1
	.byte	8
	.byte	2
	.byte	7
	.byte	2
	.byte	7
	.byte	2
	.byte	7
	.byte	2
	.byte	7
	.byte	2
	.byte	5
	.byte	3
	.byte	6
	.byte	2
	.byte	9
	.byte	1
	.byte	8
	.byte	2
	.byte	7
	.byte	2
	.byte	7
	.byte	2
.global	jungle_game
	.section	.bss.jungle_game,"aw",@nobits
	.type	jungle_game, @object
	.size	jungle_game, 359
jungle_game:
	.zero	359
	.section	.progmem.data.extra_attributes,"a",@progbits
	.type	extra_attributes, @object
	.size	extra_attributes, 10
extra_attributes:
	.byte	1
	.byte	0
	.byte	3
	.byte	2
	.byte	3
	.byte	0
	.byte	4
	.byte	1
	.byte	0
	.byte	0
	.section	.progmem.data.extra_y,"a",@progbits
	.type	extra_y, @object
	.size	extra_y, 10
extra_y:
	.byte	-96
	.byte	64
	.byte	64
	.byte	-96
	.byte	-64
	.byte	64
	.byte	-80
	.byte	-128
	.byte	-80
	.byte	-128
	.section	.progmem.data.extra_kinds,"a",@progbits
	.type	extra_kinds, @object
	.size	extra_kinds, 10
extra_kinds:
	.byte	2
	.byte	3
	.byte	3
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	16
	.byte	17
	.byte	16
	.section	.progmem.data.extra_triggers,"a",@progbits
	.type	extra_triggers, @object
	.size	extra_triggers, 20
extra_triggers:
	.word	96
	.word	240
	.word	1120
	.word	1344
	.word	2048
	.word	2320
	.word	2320
	.word	2984
	.word	2992
	.word	3008
	.section	.progmem.data.turret_muzzle_x,"a",@progbits
	.type	turret_muzzle_x, @object
	.size	turret_muzzle_x, 3
turret_muzzle_x:
	.byte	-14
	.byte	-14
	.byte	-8
	.section	.progmem.data.turret_muzzle_y,"a",@progbits
	.type	turret_muzzle_y, @object
	.size	turret_muzzle_y, 3
turret_muzzle_y:
	.byte	0
	.byte	-8
	.byte	-16
	.section	.progmem.data.turret_frames,"a",@progbits
	.type	turret_frames, @object
	.size	turret_frames, 11
turret_frames:
	.byte	22
	.byte	20
	.byte	24
	.byte	17
	.byte	23
	.byte	21
	.byte	24
	.byte	17
	.byte	17
	.byte	18
	.byte	19
	.section	.progmem.data.turret_spawn_attributes,"a",@progbits
	.type	turret_spawn_attributes, @object
	.size	turret_spawn_attributes, 3
turret_spawn_attributes:
	.byte	0
	.byte	1
	.byte	1
	.section	.progmem.data.turret_spawn_y,"a",@progbits
	.type	turret_spawn_y, @object
	.size	turret_spawn_y, 3
turret_spawn_y:
	.byte	-96
	.byte	64
	.byte	-128
	.section	.progmem.data.turret_triggers,"a",@progbits
	.type	turret_triggers, @object
	.size	turret_triggers, 6
turret_triggers:
	.word	1824
	.word	1952
	.word	2528
	.section	.progmem.data.gun_quadrant_aim,"a",@progbits
	.type	gun_quadrant_aim, @object
	.size	gun_quadrant_aim, 32
gun_quadrant_aim:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	50
	.byte	17
	.byte	0
	.byte	0
	.byte	50
	.byte	17
	.byte	17
	.byte	17
	.byte	50
	.byte	34
	.byte	17
	.byte	17
	.byte	51
	.byte	34
	.byte	17
	.byte	17
	.byte	51
	.byte	34
	.byte	34
	.byte	17
	.byte	51
	.byte	34
	.byte	34
	.byte	17
	.byte	51
	.byte	34
	.byte	34
	.byte	34
	.section	.progmem.data.gun_muzzle_x,"a",@progbits
	.type	gun_muzzle_x, @object
	.size	gun_muzzle_x, 12
gun_muzzle_x:
	.byte	13
	.byte	12
	.byte	7
	.byte	0
	.byte	-7
	.byte	-12
	.byte	-13
	.byte	-12
	.byte	-7
	.byte	0
	.byte	7
	.byte	12
	.section	.progmem.data.gun_muzzle_y,"a",@progbits
	.type	gun_muzzle_y, @object
	.size	gun_muzzle_y, 12
gun_muzzle_y:
	.byte	0
	.byte	7
	.byte	12
	.byte	13
	.byte	12
	.byte	7
	.byte	0
	.byte	-7
	.byte	-12
	.byte	-13
	.byte	-12
	.byte	-7
	.section	.progmem.data.gun_attack_delay,"a",@progbits
	.type	gun_attack_delay, @object
	.size	gun_attack_delay, 4
gun_attack_delay:
	.byte	-128
	.byte	96
	.byte	64
	.byte	48
	.section	.progmem.data.gun_rotation_delay,"a",@progbits
	.type	gun_rotation_delay, @object
	.size	gun_rotation_delay, 4
gun_rotation_delay:
	.byte	48
	.byte	40
	.byte	32
	.byte	24
	.section	.progmem.data.gun_burst_count,"a",@progbits
	.type	gun_burst_count, @object
	.size	gun_burst_count, 4
gun_burst_count:
	.byte	1
	.byte	2
	.byte	3
	.byte	3
	.section	.progmem.data.gun_spawn_attributes,"a",@progbits
	.type	gun_spawn_attributes, @object
	.size	gun_spawn_attributes, 5
gun_spawn_attributes:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	3
	.section	.progmem.data.gun_spawn_y,"a",@progbits
	.type	gun_spawn_y, @object
	.size	gun_spawn_y, 5
gun_spawn_y:
	.byte	-96
	.byte	-128
	.byte	-128
	.byte	-64
	.byte	-64
	.section	.progmem.data.gun_triggers,"a",@progbits
	.type	gun_triggers, @object
	.size	gun_triggers, 10
gun_triggers:
	.word	1024
	.word	1408
	.word	1600
	.word	2752
	.word	2880
	.section	.progmem.data.sniper_quadrant_aim,"a",@progbits
	.type	sniper_quadrant_aim, @object
	.size	sniper_quadrant_aim, 32
sniper_quadrant_aim:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	99
	.byte	33
	.byte	17
	.byte	17
	.byte	100
	.byte	50
	.byte	33
	.byte	17
	.byte	101
	.byte	67
	.byte	34
	.byte	34
	.byte	101
	.byte	68
	.byte	51
	.byte	34
	.byte	101
	.byte	84
	.byte	51
	.byte	50
	.byte	101
	.byte	84
	.byte	67
	.byte	51
	.byte	101
	.byte	84
	.byte	68
	.byte	51
	.section	.progmem.data.sniper_sprite_codes,"a",@progbits
	.type	sniper_sprite_codes, @object
	.size	sniper_sprite_codes, 14
sniper_sprite_codes:
	.byte	68
	.byte	69
	.byte	70
	.byte	67
	.byte	66
	.byte	65
	.byte	41
	.byte	68
	.byte	69
	.byte	70
	.byte	44
	.byte	66
	.byte	45
	.byte	41
	.section	.progmem.data.sniper_speed,"a",@progbits
	.type	sniper_speed, @object
	.size	sniper_speed, 3
sniper_speed:
	.byte	3
	.byte	5
	.byte	3
	.section	.progmem.data.sniper_muzzle_x,"a",@progbits
	.type	sniper_muzzle_x, @object
	.size	sniper_muzzle_x, 3
sniper_muzzle_x:
	.byte	-13
	.byte	-15
	.byte	-15
	.section	.progmem.data.sniper_muzzle_y,"a",@progbits
	.type	sniper_muzzle_y, @object
	.size	sniper_muzzle_y, 3
sniper_muzzle_y:
	.byte	-18
	.byte	-11
	.byte	6
	.section	.progmem.data.sniper_aim_frames,"a",@progbits
	.type	sniper_aim_frames, @object
	.size	sniper_aim_frames, 3
sniper_aim_frames:
	.byte	4
	.byte	3
	.byte	5
	.section	.progmem.data.sniper_burst_count,"a",@progbits
	.type	sniper_burst_count, @object
	.size	sniper_burst_count, 3
sniper_burst_count:
	.byte	3
	.byte	1
	.byte	3
	.section	.progmem.data.sniper_attack_delay,"a",@progbits
	.type	sniper_attack_delay, @object
	.size	sniper_attack_delay, 3
sniper_attack_delay:
	.byte	64
	.byte	4
	.byte	16
	.section	.progmem.data.sniper_initial_frame,"a",@progbits
	.type	sniper_initial_frame, @object
	.size	sniper_initial_frame, 3
sniper_initial_frame:
	.byte	3
	.byte	0
	.byte	0
	.section	.progmem.data.sniper_hidden_delay,"a",@progbits
	.type	sniper_hidden_delay, @object
	.size	sniper_hidden_delay, 3
sniper_hidden_delay:
	.byte	1
	.byte	96
	.byte	-128
	.section	.progmem.data.sniper_initial_delay,"a",@progbits
	.type	sniper_initial_delay, @object
	.size	sniper_initial_delay, 3
sniper_initial_delay:
	.byte	1
	.byte	48
	.byte	-128
	.section	.progmem.data.sniper_spawn_attributes,"a",@progbits
	.type	sniper_spawn_attributes, @object
	.size	sniper_spawn_attributes, 7
sniper_spawn_attributes:
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	1
	.byte	0
	.byte	2
	.section	.progmem.data.sniper_spawn_y,"a",@progbits
	.type	sniper_spawn_y, @object
	.size	sniper_spawn_y, 7
sniper_spawn_y:
	.byte	-64
	.byte	-64
	.byte	96
	.byte	96
	.byte	64
	.byte	-128
	.byte	80
	.section	.progmem.data.sniper_triggers,"a",@progbits
	.type	sniper_triggers, @object
	.size	sniper_triggers, 14
sniper_triggers:
	.word	80
	.word	400
	.word	1040
	.word	1104
	.word	1312
	.word	2128
	.word	2996
	.section	.progmem.data.soldier_spawn_attributes,"a",@progbits
	.type	soldier_spawn_attributes, @object
	.size	soldier_spawn_attributes, 3
soldier_spawn_attributes:
	.zero	3
	.section	.progmem.data.soldier_spawn_y,"a",@progbits
	.type	soldier_spawn_y, @object
	.size	soldier_spawn_y, 3
soldier_spawn_y:
	.byte	100
	.byte	100
	.byte	100
	.section	.progmem.data.soldier_triggers,"a",@progbits
	.type	soldier_triggers, @object
	.size	soldier_triggers, 6
soldier_triggers:
	.word	16
	.word	64
	.word	128
	.section	.progmem.data.jungle_collision,"a",@progbits
	.type	jungle_collision, @object
	.size	jungle_collision, 728
jungle_collision:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	3
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	63
	.byte	-1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	5
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	80
	.byte	0
	.byte	0
	.byte	85
	.byte	85
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	85
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	63
	.byte	-1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	63
	.byte	-1
	.byte	5
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	85
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	85
	.byte	85
	.byte	85
	.byte	80
	.byte	0
	.byte	0
	.byte	85
	.byte	0
	.byte	0
	.byte	5
	.byte	80
	.byte	5
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	85
	.byte	85
	.byte	0
	.byte	63
	.byte	-1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	63
	.byte	-1
	.byte	0
	.byte	0
	.byte	5
	.byte	85
	.byte	0
	.byte	0
	.byte	5
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	85
	.byte	85
	.byte	85
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	85
	.byte	80
	.byte	5
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	85
	.byte	85
	.byte	80
	.byte	0
	.byte	0
	.byte	85
	.byte	0
	.byte	0
	.byte	80
	.byte	63
	.byte	-1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	85
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	5
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	5
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	5
	.byte	85
	.byte	0
	.byte	63
	.byte	-1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	80
	.byte	5
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	85
	.byte	5
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	85
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	5
	.byte	80
	.byte	0
	.byte	0
	.byte	0
	.byte	5
	.byte	63
	.byte	-1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	63
	.byte	-1
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-91
	.byte	90
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-91
	.byte	90
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	85
	.byte	90
	.byte	-86
	.byte	-86
	.byte	-86
	.byte	85
	.byte	85
	.byte	85
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	5
	.byte	0
	.byte	0
	.byte	80
	.byte	0
	.byte	0
	.byte	5
	.byte	85
	.byte	0
	.byte	0
	.byte	0
	.byte	85
	.byte	85
	.byte	85
	.byte	87
	.byte	-1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	-86
	.byte	-86
	.byte	0
	.byte	0
	.byte	0
	.byte	-86
	.byte	-86
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	10
	.byte	-86
	.byte	-86
	.byte	0
	.byte	0
	.byte	10
	.byte	-96
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	3
	.byte	-1
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
