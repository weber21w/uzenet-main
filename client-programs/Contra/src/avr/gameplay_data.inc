	.section	.rodata
.LC0:
	.byte	2
	.byte	3
	.byte	4
	.byte	5
	.byte	3
	.byte	6
	.section	.text.JunglePlayerPose,"ax",@progbits
.global	JunglePlayerPose
	.type	JunglePlayerPose, @function
JunglePlayerPose:
	push r28	 ; 
	push r29	 ; 
	 ; SP -= 6	 ; 
	rcall .
	rcall .
	rcall .
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
/* prologue: function */
/* frame size = 6 */
/* stack size = 8 */
.L__stack_usage = 8
	movw r30,r24	 ;  p, p
	ldd r24,Z+13	 ;  p_4(D)->state, p_4(D)->state
	cpse r24,__zero_reg__	 ;  p_4(D)->state,
	rjmp .L736	 ; 
	ldd r24,Z+7	 ;  p_4(D)->jump, p_4(D)->jump
	tst r24	 ;  p_4(D)->jump
	breq .L730	 ; ,
	ldd r24,Z+16	 ;  p_4(D)->animation, p_4(D)->animation
	ldi r22,lo8(5)	 ; ,
	call __udivmodqi4
	andi r24,lo8(1)	 ;  D.5369,
	subi r24,lo8(-(8))	 ;  D.5368,
	rjmp .L729	 ; 
.L730:
	ldd r24,Z+17	 ;  p_4(D)->moving, p_4(D)->moving
	cpse r24,__zero_reg__	 ;  p_4(D)->moving,
	rjmp .L731	 ; 
	ldd r24,Z+8	 ;  p_4(D)->edge, p_4(D)->edge
	cpse r24,__zero_reg__	 ;  p_4(D)->edge,
	rjmp .L731	 ; 
	ldi r23,0	 ;  D.5370
	andi r22,15	 ;  D.5370,
	clr r23	 ;  D.5370
	cpi r22,4	 ;  D.5370,
	cpc r23,__zero_reg__	 ;  D.5370
	breq .L737	 ; ,
	cpi r22,8	 ;  D.5370,
	cpc r23,__zero_reg__	 ;  D.5370
	breq .L738	 ; ,
	ldi r24,lo8(15)	 ;  D.5368,
	rjmp .L729	 ; 
.L731:
	ldd r24,Z+16	 ;  p_4(D)->animation, p_4(D)->animation
	lsr r24	 ;  D.5369
	lsr r24	 ;  D.5369
	lsr r24	 ;  D.5369
	ldi r22,lo8(6)	 ; ,
	call __udivmodqi4
	mov r24,r25	 ;  tmp75,
	ldd r18,Z+11	 ;  D.5369, p_4(D)->aim
	cpi r18,lo8(1)	 ;  D.5369,
	breq .L732	 ; ,
	cpi r18,lo8(8)	 ;  D.5369,
	brne .L733	 ; ,
.L732:
	ldi r22,lo8(3)	 ; ,
	call __udivmodqi4
	ldi r24,lo8(16)	 ;  D.5368,
	rjmp .L745	 ; 
.L733:
	cpi r18,lo8(3)	 ;  D.5369,
	breq .L734	 ; ,
	cpi r18,lo8(6)	 ;  D.5369,
	brne .L735	 ; ,
.L734:
	ldi r22,lo8(3)	 ; ,
	call __udivmodqi4
	ldi r24,lo8(19)	 ;  D.5368,
.L745:
	add r24,r25	 ;  D.5368, D.5369
	rjmp .L729	 ; 
.L735:
	ldi r25,lo8(6)	 ;  tmp86,
	ldi r30,lo8(.LC0)	 ; ,
	ldi r31,hi8(.LC0)	 ; ,
	movw r26,r28	 ; ,
	adiw r26,1	 ; ,
	0:
	ld r0,Z+	 ; 
	st X+,r0	 ; 
	dec r25	 ;  tmp86
	brne 0b
	ldi r30,lo8(1)	 ;  tmp88,
	ldi r31,0	 ; 
	add r30,r28	 ;  tmp88,
	adc r31,r29	 ; ,
	add r30,r24	 ;  tmp88, tmp75
	adc r31,__zero_reg__	 ;  tmp88
	ld r24,Z	 ;  D.5368, D.5365
	rjmp .L729	 ; 
.L736:
	ldi r24,lo8(12)	 ;  D.5368,
	rjmp .L729	 ; 
.L737:
	ldi r24,lo8(23)	 ;  D.5368,
	rjmp .L729	 ; 
.L738:
	ldi r24,lo8(22)	 ;  D.5368,
.L729:
/* epilogue start */
	adiw r28,6	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
	pop r29	 ; 
	pop r28	 ; 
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
	movw r30,r24	 ;  tmp47, g
	subi r30,-36	 ;  tmp47,
	sbci r31,-2	 ; ,
	ld r22,Z	 ; , g_2(D)->old_pad
	jmp JunglePlayerPose	 ; 
	.size	JunglePlayerSprite, .-JunglePlayerSprite
	.section	.text.JungleEnemySprite,"ax",@progbits
.global	JungleEnemySprite
	.type	JungleEnemySprite, @function
JungleEnemySprite:
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24	 ;  e, e
	call JungleEnemyIsBackground	 ; 
	tst r24	 ; 
	breq .L748	 ; ,
	ldd r30,Y+14	 ;  e_5(D)->frame, e_5(D)->frame
	ldi r24,lo8(-128)	 ;  D.5380,
	add r24,r30	 ;  D.5380, e_5(D)->frame
	rjmp .L749	 ; 
.L748:
	ldd r24,Y+12	 ;  e_5(D)->attributes, e_5(D)->attributes
	ldi r25,0	 ;  D.5383
	movw r20,r24	 ;  D.5383, D.5383
	andi r20,176	 ;  D.5383,
	clr r21	 ;  D.5383
	cpi r20,-112	 ;  D.5383,
	cpc r21,__zero_reg__	 ;  D.5383
	brne .L750	 ; ,
	ldd r18,Y+13	 ;  e_5(D)->turns, e_5(D)->turns
	sbrc r18,7	 ;  e_5(D)->turns,
	rjmp .L754	 ; 
	andi r24,7	 ;  D.5383,
	clr r25	 ;  D.5383
	ldi r22,lo8(6)	 ; ,
	ldi r23,0	 ; 
	call __divmodhi4
	movw r30,r24	 ;  D.5385, D.5383
	subi r30,lo8(-(items.2607))	 ;  D.5385,
	sbci r31,hi8(-(items.2607))	 ;  D.5385,
	rjmp .L758	 ; 
.L750:
	ldd r18,Y+10	 ;  e_5(D)->state, e_5(D)->state
	cpi r20,-128	 ;  D.5383,
	cpc r21,__zero_reg__	 ;  D.5383
	brne .L751	 ; ,
	andi r24,3	 ;  D.5383,
	clr r25	 ;  D.5383
	sbiw r24,2	 ;  D.5383,
	breq .L755	 ; ,
	ldi r24,0	 ;  D.5381
	ldi r25,0	 ;  D.5381
	rjmp .L752	 ; 
.L755:
	ldi r24,lo8(7)	 ;  D.5381,
	ldi r25,0	 ;  D.5381
.L752:
	cpi r18,lo8(2)	 ;  e_5(D)->state,
	breq .L756	 ; ,
	ldd r30,Y+14	 ;  e_5(D)->frame, e_5(D)->frame
	ldi r31,0	 ;  D.5381
	rjmp .L753	 ; 
.L756:
	ldi r30,lo8(6)	 ;  D.5381,
	ldi r31,0	 ;  D.5381
.L753:
	add r30,r24	 ;  D.5381, D.5381
	adc r31,r25	 ;  D.5381, D.5381
	subi r30,lo8(-(sniper_sprite_codes))	 ;  D.5385,
	sbci r31,hi8(-(sniper_sprite_codes))	 ;  D.5385,
	rjmp .L758	 ; 
.L751:
	cpi r18,lo8(2)	 ;  e_5(D)->state,
	breq .L757	 ; ,
	ldd r24,Y+14	 ;  e_5(D)->frame, e_5(D)->frame
	lsr r24	 ;  D.5382
	lsr r24	 ;  D.5382
	lsr r24	 ;  D.5382
	ldi r22,lo8(6)	 ; ,
	call __udivmodqi4
	mov r30,r25	 ;  D.5381, D.5382
	ldi r31,0	 ;  D.5381
	subi r30,lo8(-(walking.2614))	 ;  D.5385,
	sbci r31,hi8(-(walking.2614))	 ;  D.5385,
.L758:
/* #APP */
 ;  761 "/home/datastream/dev/uzebox-master/demos/Contra/src/gameplay.c" 1
	lpm r24, Z	 ;  D.5380
	
 ;  0 "" 2
/* #NOAPP */
	rjmp .L749	 ; 
.L754:
	ldi r24,lo8(77)	 ;  D.5380,
	rjmp .L749	 ; 
.L757:
	ldi r24,lo8(39)	 ;  D.5380,
.L749:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	ret
	.size	JungleEnemySprite, .-JungleEnemySprite
	.section	.progmem.data.walking.2614,"a",@progbits
	.type	walking.2614, @object
	.size	walking.2614, 6
walking.2614:
	.byte	59
	.byte	60
	.byte	61
	.byte	63
	.byte	60
	.byte	62
	.section	.progmem.data.items.2607,"a",@progbits
	.type	items.2607, @object
	.size	items.2607, 6
items.2607:
	.byte	51
	.byte	52
	.byte	49
	.byte	47
	.byte	50
	.byte	48
	.section	.progmem.data.boxes.2105,"a",@progbits
	.type	boxes.2105, @object
	.size	boxes.2105, 48
boxes.2105:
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
	.section	.progmem.data.components.2260,"a",@progbits
	.type	components.2260, @object
	.size	components.2260, 14
components.2260:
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
	.section	.progmem.data.fan.2125,"a",@progbits
	.type	fan.2125, @object
	.size	fan.2125, 5
fan.2125:
	.byte	0
	.byte	1
	.byte	-1
	.byte	2
	.byte	-2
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
	.size	jungle_game, 337
jungle_game:
	.zero	337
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
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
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
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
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
	.byte	32
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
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
	.byte	0
	.byte	0
	.byte	0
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
	.byte	0
	.byte	0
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
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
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
	.byte	84
	.byte	0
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
	.byte	0
	.byte	0
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
