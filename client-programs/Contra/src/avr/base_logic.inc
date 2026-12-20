/* Translated from the NES disassembly by tools/export_base.py; do not edit. */
.equ P_STRIDE,47
.equ P_300,0
.equ P_31a,1
.equ P_334,2
.equ P_34e,3
.equ P_0f1,4
.equ P_0f5,5
.equ P_032,6
.equ P_038,7
.equ P_192,8
.equ P_090,9
.equ P_092,10
.equ P_094,11
.equ P_096,12
.equ P_098,13
.equ P_09a,14
.equ P_09c,15
.equ P_09e,16
.equ P_0a0,17
.equ P_0a2,18
.equ P_0a4,19
.equ P_0a6,20
.equ P_0a8,21
.equ P_0aa,22
.equ P_0ac,23
.equ P_0ae,24
.equ P_0b0,25
.equ P_0b2,26
.equ P_0b4,27
.equ P_0b6,28
.equ P_0b8,29
.equ P_0ba,30
.equ P_0bc,31
.equ P_0be,32
.equ P_0c0,33
.equ P_0c2,34
.equ P_0c4,35
.equ P_0c6,36
.equ P_0c8,37
.equ P_0ca,38
.equ P_0cc,39
.equ P_0ce,40
.equ P_0d0,41
.equ P_0d2,42
.equ P_0d4,43
.equ P_0d6,44
.equ P_0d8,45
.equ P_0da,46
.equ E_STRIDE,24
.equ E_30a,0
.equ E_324,1
.equ E_33e,2
.equ E_358,3
.equ E_4b8,4
.equ E_4c8,5
.equ E_4d8,6
.equ E_4e8,7
.equ E_4f8,8
.equ E_508,9
.equ E_518,10
.equ E_528,11
.equ E_538,12
.equ E_548,13
.equ E_558,14
.equ E_568,15
.equ E_578,16
.equ E_588,17
.equ E_598,18
.equ E_5a8,19
.equ E_5b8,20
.equ E_5c8,21
.equ E_5d8,22
.equ E_5e8,23
.equ B_STRIDE,21
.equ B_368,0
.equ B_378,1
.equ B_388,2
.equ B_398,3
.equ B_3a8,4
.equ B_3b8,5
.equ B_3c8,6
.equ B_3d8,7
.equ B_3e8,8
.equ B_3f8,9
.equ B_408,10
.equ B_418,11
.equ B_428,12
.equ B_438,13
.equ B_448,14
.equ B_458,15
.equ B_468,16
.equ B_478,17
.equ B_488,18
.equ B_498,19
.equ B_4a8,20
.equ E_TYPE,11
.equ E_ROUTINE,4
.equ P_PAD,4
.equ P_PRESS,5
.L4:
F_weapon_item_routine_00:
	ldi r24,128
	std Y+18,r24
	ldi r24,34
	std Y+17,r24
	ldi r24,5
	std Y+3,r24
	ldd r24,Y+1
	std Y+20,r24
	call .L19697
	ldi r24,128
	std Y+23,r24
	ldi r24,253
	std Y+14,r24
	jmp .L18933
.L36:
F_weapon_item_advance_enemy_routine:
	jmp .L18933
.L40:
F_weapon_item_routine_01:
	call .L118
	ldd r24,Y+23
	ldi r18,18
	add r24,r18
	std Y+23,r24
	ldd r24,Y+14
	ldi r18,0
	adc r24,r18
	std Y+14,r24
	call .L19676
	ldd r24,Y+22
	tst r24
	brmi .L56
	ldi r24,164
	std Y+1,r24
	rjmp .L36
.L56:
	ret
.L106:
F_weapon_item_routine_02:
	call .L118
	lds r24,nes_065
	tst r24
	breq .L117
	jmp .L18989
.L117:
	ret
.L118:
F_set_weapon_item_sprite:
	ldi r24,0
	ldd r17,Y+15
	tst r17
	brne .L134
	ldd r24,Y+19
	andi r24,7
	mov r17,r24
	cpi r24,6
	brne .L133
	lds r24,nes_01a
	lsr r24
	lsr r24
	lsr r24
	andi r24,3
	ori r24,4
	std Y+3,r24
.L133:
	ldi r30,lo8(D_weapon_item_sprite_code_tbl)
	ldi r31,hi8(D_weapon_item_sprite_code_tbl)
	call lpm_y
	mov r24,r0
.L134:
	std Y+0,r24
	ret
.L141:
F_enemy_bullet_routine_00:
	ldd r17,Y+20
	ldi r30,lo8(D_bullet_collision_code_tbl)
	ldi r31,hi8(D_bullet_collision_code_tbl)
	call lpm_y
	mov r24,r0
	std Y+17,r24
	jmp .L18933
.L146:
F_enemy_bullet_routine_01:
	ldd r17,Y+20
	tst r17
	brne .L152
.L152:
	ldi r30,lo8(D_bullet_sprite_tbl)
	ldi r31,hi8(D_bullet_sprite_tbl)
	call lpm_y
	mov r24,r0
	std Y+0,r24
	ldi r30,lo8(D_bullet_palette_tbl)
	ldi r31,hi8(D_bullet_palette_tbl)
	call lpm_y
	mov r24,r0
	std Y+3,r24
	call .L19008
	ldd r17,Y+20
	tst r17
	brne .L164
.L164:
	dec r17
	breq .L189
	dec r17
	dec r17
	breq .L180
	dec r17
	brne .L178
	lds r24,nes_01a
	lsr r24
	lsr r24
	andi r24,3
	mov r17,r24
	ldi r30,lo8(D_bullet_04_palette_mirror_tbl)
	ldi r31,hi8(D_bullet_04_palette_mirror_tbl)
	call lpm_y
	mov r24,r0
	std Y+3,r24
.L178:
F_enemy_bullet_routine_01_exit:
	ret
.L180:
F_indoor_bullet_offscreen_check:
	ldd r24,Y+1
	cpi r24,180
	brcc .L188
	ldd r24,Y+2
	cpi r24,32
	brcs .L188
	cpi r24,224
	brcs .L212
.L188:
	jmp .L18989
.L189:
F_cannonball_add_gravity_explode:
	ldi r24,20
	call .L19404
	ldd r24,Y+1
	cpi r24,208
	brcs .L212
	std Y+15,r1
	ldi r24,1
	std Y+12,r24
.L198:
F_adv_bullet_routine:
	jmp .L18933
.L201:
F_enemy_bullet_routine_02:
	call .L19057
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L212
	ldi r24,8
	std Y+12,r24
	ldd r18,Y+15
	inc r18
	std Y+15,r18
	ldd r17,Y+15
	cpi r17,3
	brcc .L198
	ldi r30,lo8(D_cannonball_explosion_sprite_tbl)
	ldi r31,hi8(D_cannonball_explosion_sprite_tbl)
	call lpm_y
	mov r24,r0
	std Y+0,r24
.L212:
F_enemy_bullet_exit:
	ret
.L302:
F_play_explosion_sound:
	ldi r24,25
	call N_play_sound
	call .L19393
	call .L19336
	call ptr_Y_E
	ldd r24,Y+19
	andi r24,7
	std Y+19,r24
	call .L19738
	ldi r24,1
	std Y+4,r24
	std Y+11,r1
F_weapon_box_exit_1:
	ret
.L1392:
F_indoor_soldier_gen_routine_00:
	ldi r24,64
	std Y+12,r24
	jmp .L18933
.L1395:
F_indoor_soldier_gen_exit:
	ret
.L1396:
F_indoor_soldier_gen_routine_01:
	lds r24,nes_01a
	lsr r24
	brcc .L1395
	lds r24,nes_08a
	tst r24
	brne .L1395
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L1395
	ldd r24,Y+19
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_indoor_enemy_gen_tbl)
	ldi r31,hi8(D_indoor_enemy_gen_tbl)
	call lpm_y
	mov r24,r0
	mov r22,r24
	ldi r30,lo8(D_indoor_enemy_gen_tbl+1)
	ldi r31,hi8(D_indoor_enemy_gen_tbl+1)
	call lpm_y
	mov r24,r0
	mov r23,r24
	lds r24,nes_064
	lsl r24
	mov r17,r24
	movw r30,r22
	call lpm_y_k
	mov r24,r0
	mov r20,r24
	inc r17
	movw r30,r22
	call lpm_y_k
	mov r24,r0
	mov r21,r24
	ldd r17,Y+20
	movw r30,r20
	call lpm_y_k
	mov r24,r0
	andi r24,63
	mov r22,r24
	movw r30,r20
	call lpm_y_k
	mov r24,r0
	rol r24
	rol r24
	rol r24
	andi r24,3
	mov r23,r24
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	inc r17
	lsl r24
	brcc .L1441
	ldi r17,0
	push r24
	lds r18,nes_088
	inc r18
	sts nes_088,r18
	lds r24,nes_088
	cpi r24,7
	pop r24
	brcs .L1441
	jmp .L18989
.L1441:
	lsr r24
	std Y+12,r24
	mov r24,r17
	std Y+20,r24
	mov r17,r23
	tst r17
	breq .L1453
	dec r17
	breq .L1455
	dec r17
	breq .L1465
	ldi r24,23
	rjmp .L1456
.L1453:
	ldi r24,21
	rjmp .L1456
.L1455:
	ldi r24,22
.L1456:
	mov r20,r24
	call .L19719
	brne .L1478
	mov r24,r20
	call ptr_Y_E
	std Y+11,r24
	call .L19769
	mov r24,r22
	std Y+19,r24
	rjmp .L1478
.L1465:
	ldi r24,3
	mov r12,r24
.L1467:
	call .L19719
	brne .L1478
	ldi r24,24
	call ptr_Y_E
	std Y+11,r24
	call .L19769
	mov r24,r22
	std Y+19,r24
	mov r24,r12
	std Y+20,r24
	dec r12
	brpl .L1467
.L1478:
F_indoor_soldier_gen_routine_exit:
	lds r16,nes_083
	ret
.L1563:
F_boss_eye_routine_00:
	ldi r24,64
.L1564:
F_set_anim_delay_adv_enemy_routine_00:
	std Y+12,r24
	jmp .L18933
.L1566:
F_boss_eye_routine_01:
	lds r24,nes_087
	cpi r24,4
	brcs .L1582
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L1582
	ldi r24,64
	std Y+10,r24
	ldi r24,1
	std Y+9,r24
	ldi r24,16
	std Y+20,r24
	call .L19381
	ldi r24,32
	std Y+14,r24
	ldi r24,192
	rjmp .L1564
.L1582:
F_boss_eye_exit:
	ret
.L1583:
F_boss_eye_routine_02:
	ldi r17,0
	ldd r24,Y+12
	tst r24
	breq .L1593
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	lds r24,nes_01a
	lsr r24
	lsr r24
	lsr r24
	brcc .L1593
	ldi r17,4
.L1593:
	mov r20,r17
	ldd r18,Y+15
	inc r18
	std Y+15,r18
	ldd r24,Y+15
	lsr r24
	lsr r24
	lsr r24
	andi r24,3
	add r24,r20
	mov r17,r24
	ldi r30,lo8(D_boss_eye_sprite_code_tbl)
	ldi r31,hi8(D_boss_eye_sprite_code_tbl)
	call lpm_y
	mov r24,r0
	std Y+0,r24
	call .L19008
	ldd r24,Y+2
	ldd r17,Y+9
	tst r17
	brmi .L1612
	cpi r24,176
	brcs .L1615
	rjmp .L1614
.L1612:
	cpi r24,80
	brcc .L1615
.L1614:
	call .L19110
.L1615:
	lds r24,nes_08e
	tst r24
	breq .L1582
	ldd r18,Y+14
	dec r18
	std Y+14,r18
	brne .L1582
	lds r17,nes_02f
	ldi r30,lo8(D_boss_eye_attack_delay_tbl)
	ldi r31,hi8(D_boss_eye_attack_delay_tbl)
	call lpm_y
	mov r24,r0
	std Y+14,r24
	ldi r24,27
	jmp .L19411
.L1626:
F_boss_eye_routine_03:
	ldd r18,Y+20
	dec r18
	std Y+20,r18
	breq .L1658
	ldd r24,Y+20
	cpi r24,1
	brne .L1633
	ldi r24,82
	std Y+17,r24
.L1633:
	ldi r24,22
	call N_play_sound
	ldi r24,1
	std Y+16,r24
	ldi r24,32
	std Y+12,r24
	ldi r24,3
	jmp .L18996
.L1641:
F_boss_eye_routine_06:
	call .L18994
	ldi r24,96
	jmp .L19366
.L1649:
F_eye_projectile_routine_00:
	call .L19622
	mov r22,r17
	call .L19393
	ldi r24,6
	mov r14,r24
	ldi r24,1
	mov r7,r24
	call .L20523
	call .L20255
.L1658:
F_boss_eye_adv_routine:
	jmp .L18933
.L1659:
F_eye_projectile_routine_01:
	ldi r24,99
	ldd r17,Y+1
	cpi r17,72
	brcs .L1665
	call .L19381
	ldi r24,100
.L1665:
	std Y+0,r24
	lds r24,nes_01a
	lsr r24
	lsr r24
	andi r24,3
	mov r17,r24
	ldd r24,Y+3
	andi r24,63
	ldi r30,lo8(D_eye_projectile_sprite_attr_tbl)
	ldi r31,hi8(D_eye_projectile_sprite_attr_tbl)
	call lpm_y
	mov r18,r0
	or r24,r18
	std Y+3,r24
	jmp .L19008
.L1682:
F_roller_routine_00:
	ldi r24,114
	std Y+1,r24
	jmp .L18933
.L1685:
F_roller_routine_01:
	ldi r17,3
	ldd r24,Y+1
.L1687:
	ldi r30,lo8(D_roller_sprite_y_cutoff_tbl-1)
	ldi r31,hi8(D_roller_sprite_y_cutoff_tbl-1)
	call lpm_y
	mov r18,r0
	cp r24,r18
	brcc .L1691
	dec r17
	brne .L1687
.L1691:
	mov r24,r17
	subi r24,103
	std Y+0,r24
	cpi r17,2
	brcs .L1699
	ldi r24,46
	std Y+17,r24
.L1699:
	call .L19008
	ldd r24,Y+1
	cpi r24,172
	brcs .L1706
	cpi r24,188
	brcc .L1707
	jmp .L19381
.L1706:
	ret
.L1707:
	jmp .L18989
.L1715:
F_grenade_routine_00:
	ldd r24,Y+1
	std Y+20,r24
	std Y+23,r1
	ldi r24,253
	std Y+14,r24
.L1721:
F_grenade_adv_routine:
	jmp .L18933
.L1722:
F_grenade_routine_01:
	ldi r17,2
	ldd r24,Y+20
.L1724:
	ldi r30,lo8(D_grenade_sprite_tbl_y_cutoff_tbl-1)
	ldi r31,hi8(D_grenade_sprite_tbl_y_cutoff_tbl-1)
	call lpm_y
	mov r18,r0
	cp r24,r18
	brcc .L1728
	dec r17
	brne .L1724
.L1728:
	lds r24,nes_01a
	andi r24,7
	brne .L1732
	ldd r18,Y+15
	inc r18
	std Y+15,r18
.L1732:
	ldd r24,Y+15
	ldi r30,lo8(D_grenade_sprite_codes_len_tbl)
	ldi r31,hi8(D_grenade_sprite_codes_len_tbl)
	call lpm_y
	mov r18,r0
	cp r24,r18
	brcs .L1736
	ldi r24,0
.L1736:
	std Y+15,r24
	ldi r30,lo8(D_grenade_sprite_codes_len_tbl)
	ldi r31,hi8(D_grenade_sprite_codes_len_tbl)
	call lpm_y
	mov r24,r0
	mov r22,r24
	mov r24,r17
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_grenade_sprite_codes_ptr_tbl)
	ldi r31,hi8(D_grenade_sprite_codes_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r20,r24
	ldi r30,lo8(D_grenade_sprite_codes_ptr_tbl+1)
	ldi r31,hi8(D_grenade_sprite_codes_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	mov r21,r24
	ldd r17,Y+15
	movw r30,r20
	call lpm_y
	mov r24,r0
	std Y+0,r24
	mov r24,r17
	add r24,r22
	mov r17,r24
	movw r30,r20
	call lpm_y
	mov r24,r0
	std Y+3,r24
	ldd r24,Y+23
	ldi r18,12
	add r24,r18
	std Y+23,r24
	ldd r24,Y+14
	ldi r18,0
	adc r24,r18
	std Y+14,r24
	call .L19676
	ldd r24,Y+22
	tst r24
	brmi .Lo588
	rjmp .L1721
.Lo588:
	ret
.L1777:
F_grenade_routine_02:
	ldi r24,36
	call N_play_sound
	ldi r24,172
	std Y+1,r24
	call .L18909
	jmp .L18933
.L1791:
F_wall_turret_routine_00:
	ldd r17,Y+19
	ldi r30,lo8(D_wall_turret_initial_delay_tbl)
	ldi r31,hi8(D_wall_turret_initial_delay_tbl)
	call lpm_y
	mov r24,r0
	tst r24
	brne .L1804
.L1795:
F_wall_turret_routine_01:
	ldd r24,Y+20
	tst r24
	brne .L1801
	ldi r24,132
	call .L19504
	brcs .L1801
	call ptr_Y_E
	ldd r18,Y+20
	inc r18
	std Y+20,r18
.L1801:
	call ptr_Y_E
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L1832
	ldi r24,1
.L1804:
F_set_turret_delay_adv_routine:
	rjmp .L1564
.L1805:
F_wall_turret_routine_02:
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L1832
	ldi r24,8
	std Y+12,r24
	ldd r17,Y+15
	ldi r30,lo8(D_wall_turret_tile_animation_tbl)
	ldi r31,hi8(D_wall_turret_tile_animation_tbl)
	call lpm_y
	mov r24,r0
	call .L19454
	brcs .L1832
	call ptr_Y_E
	ldd r18,Y+15
	inc r18
	std Y+15,r18
	ldd r24,Y+15
	cpi r24,3
	brcs .L1832
	call .L19379
	ldi r24,128
	std Y+14,r24
.L1820:
F_wall_turret_adv_routine:
	jmp .L18933
.L1822:
F_wall_turret_routine_03:
	ldd r18,Y+14
	dec r18
	std Y+14,r18
	brne .L1832
	ldi r24,80
	std Y+14,r24
	call .L19622
	mov r22,r17
	call .L19393
	ldi r24,96
	ldi r17,4
	jmp .L20198
.L1832:
F_wall_turret_exit:
	ret
.L1833:
F_wall_turret_routine_04:
	ldi r24,131
	call .L19504
	brcc .L1820
	ret
.L1847:
F_wall_core_routine_00:
	ldd r24,Y+19
	lsr r24
	lsr r24
	andi r24,3
	mov r17,r24
	lsr r24
	ldi r24,37
	brcc .L1858
	ldi r24,4
	std Y+13,r24
	ldi r24,34
.L1858:
	std Y+17,r24
	ldi r30,lo8(D_wall_core_hp_tbl)
	ldi r31,hi8(D_wall_core_hp_tbl)
	call lpm_y
	mov r24,r0
	std Y+16,r24
	ldi r30,lo8(D_wall_core_init_dmg_tile_anim_tbl)
	ldi r31,hi8(D_wall_core_init_dmg_tile_anim_tbl)
	call lpm_y
	mov r24,r0
	std Y+21,r24
	ldi r17,0
	ldd r24,Y+19
	andi r24,4
	brne .L1870
	ldd r24,Y+19
	andi r24,3
	mov r17,r24
.L1870:
	ldi r30,lo8(D_core_opening_delay)
	ldi r31,hi8(D_core_opening_delay)
	call lpm_y
	mov r24,r0
	rjmp .L1899
.L1875:
F_wall_core_routine_01:
	ldd r24,Y+19
	andi r24,8
	brne .L1890
	ldd r24,Y+20
	tst r24
	brne .L1890
	ldd r24,Y+19
	lsr r24
	lsr r24
	lsr r24
	ldi r24,132
	brcc .L1887
	ldi r24,128
.L1887:
	call .L19504
	brcs .L1890
	call ptr_Y_E
	ldd r18,Y+20
	inc r18
	std Y+20,r18
.L1890:
	call ptr_Y_E
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	breq .Lo745
	rjmp .L1936
.Lo745:
	ldd r24,Y+19
	andi r24,4
	breq .L1896
	call .L1915
.L1896:
	ldi r24,1
	std Y+14,r24
	ldi r24,1
.L1899:
F_wall_core_adv_routine:
	rjmp .L1564
.L1900:
F_wall_core_routine_02:
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L1936
	ldd r24,Y+19
	andi r24,8
	brne .L1915
	ldi r24,8
	std Y+12,r24
	ldd r17,Y+15
	ldi r30,lo8(D_wall_core_nametable_update_tbl)
	ldi r31,hi8(D_wall_core_nametable_update_tbl)
	call lpm_y
	mov r24,r0
	call .L19454
	brcs .L1936
	call ptr_Y_E
	ldd r18,Y+15
	inc r18
	std Y+15,r18
	ldd r24,Y+15
	cpi r24,3
	brcs .L1936
.L1915:
F_wall_core_enable_collision_adv_routine:
	call .L19379
	jmp .L18933
.L1918:
F_wall_core_routine_03:
	lds r24,nes_088
	cpi r24,7
	brcs .L1936
	ldd r24,Y+21
	tst r24
	brne .L1936
	ldd r24,Y+1
	cpi r24,112
	brcc .L1936
	ldd r18,Y+14
	dec r18
	std Y+14,r18
	brne .L1936
	ldi r24,40
	std Y+14,r24
	call .L19622
	mov r22,r17
	call .L19393
	ldi r24,96
	ldi r17,5
	jmp .L20198
.L1936:
F_wall_core_exit_00:
	ret
.L1937:
F_wall_core_routine_04:
	ldd r17,Y+21
	ldd r24,Y+19
	andi r24,8
	breq .L1945
	mov r24,r17
	subi r24,252
	mov r17,r24
.L1945:
	ldi r30,lo8(D_wall_core_tile_anim_tbl)
	ldi r31,hi8(D_wall_core_tile_anim_tbl)
	call lpm_y
	mov r24,r0
	call .L19504
	brcs .L1936
	ldi r17,5
	call ptr_Y_E
	ldd r18,Y+21
	dec r18
	std Y+21,r18
	brmi .L1961
	brne .L1957
	std Y+13,r1
	ldi r24,37
	std Y+17,r24
	ldi r17,8
.L1957:
	mov r24,r17
	std Y+16,r24
	ldi r24,4
	jmp .L18996
.L1961:
	jmp .L18933
.L1963:
F_wall_core_routine_07:
	lds r18,nes_086
	dec r18
	sts nes_086,r18
	breq .Lo851
	rjmp .L2014
.Lo851:
	std Y+0,r1
	call .L19232
	ldi r24,3
	call ptr_Y_E
	std Y+22,r24
	ldi r24,4
.L1971:
F_wall_core_set_delay_adv_routine:
	rjmp .L1564
.L1972:
F_wall_core_routine_08:
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L2002
	ldd r17,Y+22
	ldi r30,lo8(D_wall_core_y_pos_tbl)
	ldi r31,hi8(D_wall_core_y_pos_tbl)
	call lpm_y
	mov r24,r0
	std Y+1,r24
	ldi r30,lo8(D_wall_core_x_pos_tbl)
	ldi r31,hi8(D_wall_core_x_pos_tbl)
	call lpm_y
	mov r24,r0
	std Y+2,r24
	ldi r30,lo8(D_wall_core_update_supertile_tbl)
	ldi r31,hi8(D_wall_core_update_supertile_tbl)
	call lpm_y
	mov r24,r0
	call .L19461
	brcs .L1997
	call ptr_Y_E
	ldd r17,Y+22
	mov r24,r17
	lsr r24
	lsr r24
	ldi r24,252
	brcc .L1989
	ldi r24,244
.L1989:
	ldi r30,lo8(D_wall_core_y_pos_tbl)
	ldi r31,hi8(D_wall_core_y_pos_tbl)
	call lpm_y
	mov r18,r0
	add r24,r18
	mov r20,r24
	ldi r30,lo8(D_wall_core_x_pos_tbl)
	ldi r31,hi8(D_wall_core_x_pos_tbl)
	call lpm_y
	mov r24,r0
	mov r21,r24
	call .L19332
	call ptr_Y_E
	ldd r18,Y+22
	dec r18
	std Y+22,r18
	brmi .L2000
.L1997:
	ldi r24,1
	call ptr_Y_E
	std Y+12,r24
.L1999:
F_wall_core_exit_01:
	ret
.L2000:
F_wall_core_set_delay_10_adv_routine:
	ldi r24,16
	rjmp .L1971
.L2002:
F_wall_core_wait_play_sound:
	ldd r24,Y+12
	cpi r24,1
	brne .L1999
	ldi r24,37
	jmp N_play_sound
.L2010:
F_wall_core_routine_09:
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L1999
	ldi r24,1
	sts nes_037,r24
.L2014:
F_wall_core_remove_enemy:
	jmp .L18989
.L2022:
F_indoor_soldier_routine_00:
	ldi r17,0
	call .L2445
	ldi r24,8
	std Y+14,r24
	jmp .L18933
.L2027:
F_indoor_soldier_routine_01:
	call .L2056
	call .L2463
	ldd r18,Y+14
	dec r18
	std Y+14,r18
	brne .L2055
	ldi r24,16
	std Y+14,r24
	ldd r24,Y+2
	cpi r24,104
	brcs .L2055
	cpi r24,152
	brcc .L2055
	ldd r24,Y+19
	lsr r24
	andi r24,3
	mov r17,r24
	tst r17
	brne .L2044
	rjmp .L2544
.L2044:
	dec r17
	brne .L2051
	ldd r18,Y+20
	inc r18
	std Y+20,r18
	ldd r24,Y+20
	lsr r24
	brcc .L2055
	rjmp .L2521
.L2051:
	ldi r17,8
	ldi r24,0
	call .L19395
	rjmp .L2491
.L2055:
	ret
.L2056:
F_init_sprite_from_frame:
	lds r24,nes_01a
	andi r24,3
	brne .L2065
	ldd r18,Y+15
	inc r18
	std Y+15,r18
	ldd r24,Y+15
	cpi r24,3
	brcs .L2064
	ldi r24,0
.L2064:
	std Y+15,r24
.L2065:
	call ptr_Y_E
	ldd r24,Y+15
	subi r24,109
	std Y+0,r24
	ldd r24,Y+3
	ldd r17,Y+9
	tst r17
	brmi .L2074
	andi r24,191
	brpl .L2075
.L2074:
	ori r24,64
.L2075:
	std Y+3,r24
.L2076:
F_shared_enemy_routine_01_exit:
	ret
.L2077:
F_shared_enemy_routine_00:
	call .L19374
	ldi r24,150
	std Y+0,r24
	ldi r24,128
	std Y+8,r24
	ldi r24,253
	std Y+7,r24
	call .L19080
	ldi r24,16
	rjmp .L1564
.L2087:
F_shared_enemy_routine_01:
	call .L19008
	ldi r24,56
	call .L19404
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L2076
	jmp .L18933
.L2101:
F_jumping_soldier_routine_00:
	ldd r24,Y+19
	lsr r24
	lsr r24
	brcc .L2115
	lds r24,nes_089
	tst r24
	brne .L2112
	lds r24,nes_088
	tst r24
	breq .L2112
	ldi r24,1
	sts nes_089,r24
	rjmp .L2115
.L2112:
	ldd r24,Y+19
	andi r24,253
	std Y+19,r24
.L2115:
	ldi r17,2
	call .L2445
	jmp .L18933
.L2118:
F_jumping_soldier_routine_01:
	ldi r24,151
	ldd r17,Y+12
	tst r17
	breq .L2125
	ldi r24,147
	cpi r17,4
	brcs .L2125
	ldi r24,152
.L2125:
	std Y+0,r24
	ldd r24,Y+19
	lsr r24
	lsr r24
	ldi r24,0
	brcc .L2132
	ldi r24,5
.L2132:
	mov r20,r24
	ldd r24,Y+3
	ldd r17,Y+9
	tst r17
	brmi .L2138
	andi r24,191
	brpl .L2139
.L2138:
	ori r24,64
.L2139:
	andi r24,248
	or r24,r20
	std Y+3,r24
	ldd r24,Y+12
	tst r24
	breq .L2157
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	ldd r24,Y+19
	andi r24,2
	brne .L2171
	ldd r24,Y+12
	cpi r24,8
	brne .L2171
	call .L19622
	mov r22,r17
	call .L19393
	ldi r24,96
	ldi r17,4
	jmp .L20198
.L2157:
	call .L2463
	ldd r17,Y+20
	ldi r30,lo8(D_jumping_soldier_y_vel_tbl)
	ldi r31,hi8(D_jumping_soldier_y_vel_tbl)
	call lpm_y
	mov r24,r0
	ldd r18,Y+1
	add r24,r18
	std Y+1,r24
	ldd r18,Y+20
	inc r18
	std Y+20,r18
	ldd r24,Y+20
	cpi r24,20
	brcs .L2171
	std Y+20,r1
	ldi r24,16
	std Y+12,r24
.L2171:
	ret
.L2174:
F_jumping_soldier_routine_04:
	ldd r24,Y+19
	andi r24,2
	breq .L2187
	ldd r24,Y+2
	cpi r24,100
	brcs .L2187
	cpi r24,156
	brcc .L2187
	ldd r24,Y+19
	tst r24
	brmi .L2187
	ldd r18,Y+19
	lsr r18
	std Y+19,r18
	ldd r18,Y+19
	lsr r18
	std Y+19,r18
	rjmp .L302
.L2187:
	jmp .L18933
.L2195:
F_grenade_launcher_routine_00:
	ldi r24,1
	sts nes_08a,r24
	call .L2269
	ldi r17,6
	call .L2445
	ldi r24,32
	rjmp .L1564
.L2202:
F_grenade_launcher_routine_01:
	ldd r24,Y+22
	tst r24
	breq .L2234
	ldi r24,150
	std Y+0,r24
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L2225
	ldi r24,8
	std Y+12,r24
	std Y+22,r1
	ldd r24,Y+2
	call .L19665
	mov r22,r24
	call .L2269
	call .L2433
	cp r24,r22
	ldi r24,0
	brcs .L2221
	ldi r24,128
.L2221:
	ldd r18,Y+9
	eor r24,r18
	brpl .L2224
	call .L19110
.L2224:
	ret
.L2225:
	ldd r24,Y+20
	tst r24
	breq .L2233
	ldd r18,Y+14
	dec r18
	std Y+14,r18
	brne .L2233
	ldi r24,20
	std Y+14,r24
	ldd r18,Y+20
	dec r18
	std Y+20,r18
	rjmp .L2521
.L2233:
	ret
.L2234:
F_grenade_launcher_apply_vel_aim:
	call .L2056
	ldd r24,Y+2
	ldd r17,Y+9
	tst r17
	brmi .L2241
	cpi r24,160
	brcc .L2246
	rjmp .L2243
.L2241:
	cpi r24,96
	brcs .L2246
.L2243:
	call .L2463
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L2268
.L2246:
	ldd r24,Y+2
	call .L19665
	mov r22,r24
	ldd r17,Y+21
	call .L2433
	ldi r17,24
	cp r24,r22
	in r19,0x3f
	ldi r18,1
	eor r19,r18
	out 0x3f,r19
	in r18,0x3f
	push r18
	brne .L2256
	ldi r17,56
.L2256:
	mov r24,r17
	std Y+12,r24
	ldd r18,Y+22
	inc r18
	std Y+22,r18
	ldi r24,4
	std Y+14,r24
	ldd r24,Y+19
	lsr r24
	andi r24,3
	pop r18
	andi r18,0x7f
	in r19,0x3f
	bst r19,7
	bld r18,7
	out 0x3f,r18
	breq .L2267
	ldi r24,0
.L2267:
	std Y+20,r24
.L2268:
F_grenade_launcher_exit:
	ret
.L2269:
F_set_enemy_var_2_to_closest_x_player:
	call .L19622
	call ptr_Z_P
	ldd r24,Z+9
	cpi r24,1
	breq .L2276
	mov r24,r17
	ldi r18,1
	eor r24,r18
	mov r17,r24
.L2276:
	mov r24,r17
	std Y+21,r24
	ret
.L2279:
F_grenade_launcher_routine_06:
	call .L18988
	sts nes_08a,r1
	ret
.L2291:
F_four_soldiers_routine_00:
	ldi r17,4
	call .L2445
	call .L2325
	jmp .L18933
.L2295:
F_four_soldiers_routine_01:
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L2307
	ldd r24,Y+21
	cpi r24,1
	brne .L2304
	ldd r24,Y+20
	cpi r24,2
	brcs .L2304
	call .L19110
.L2304:
	call .L2329
	ldi r30,lo8(D_four_soldiers_delay_running_tbl)
	ldi r31,hi8(D_four_soldiers_delay_running_tbl)
	call lpm_y
	mov r24,r0
	rjmp .L1564
.L2307:
	ldd r24,Y+12
	cpi r24,4
	brne .L2311
	rjmp .L2544
.L2311:
F_four_soldiers_exit:
	ret
.L2315:
F_four_soldiers_routine_02:
	call .L2056
	call .L2463
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L2311
	ldi r24,150
	std Y+0,r24
	ldd r18,Y+21
	inc r18
	std Y+21,r18
	call .L2325
	ldi r24,2
	jmp .L18996
.L2325:
F_four_soldiers_set_firing_delay:
	call .L2329
	ldi r30,lo8(D_four_soldiers_firing_delay_tbl)
	ldi r31,hi8(D_four_soldiers_firing_delay_tbl)
	call lpm_y
	mov r24,r0
	std Y+12,r24
	ret
.L2329:
F_four_soldiers_get_delay_offset:
	ldd r24,Y+21
	lsl r24
	lsl r24
	mov r20,r24
	ldd r24,Y+20
	add r24,r20
	mov r17,r24
	ret
.L2344:
F_indoor_roller_gen_routine_00:
	ldi r24,96
	rjmp .L1564
.L2346:
F_indoor_roller_gen_routine_01:
	lds r24,nes_088
	cpi r24,7
	brcs .L2350
	jmp .L18989
.L2350:
	lds r24,nes_01a
	lsr r24
	brcs .Lo1371
	rjmp .L2392
.Lo1371:
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L2392
	ldd r24,Y+19
	andi r24,7
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_roller_gen_init_tbl)
	ldi r31,hi8(D_roller_gen_init_tbl)
	call lpm_y
	mov r24,r0
	mov r8,r24
	ldi r30,lo8(D_roller_gen_init_tbl+1)
	ldi r31,hi8(D_roller_gen_init_tbl+1)
	call lpm_y
	mov r24,r0
	mov r9,r24
.L2363:
	ldd r17,Y+20
.L2364:
	movw r30,r8
	call lpm_y
	mov r24,r0
	cpi r24,255
	brne .L2369
	ldi r17,0
	rjmp .L2364
.L2369:
	mov r23,r24
	andi r24,15
	mov r22,r24
	inc r17
	movw r30,r8
	call lpm_y
	mov r24,r0
	std Y+12,r24
	inc r17
	mov r24,r17
	std Y+20,r24
	mov r24,r23
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	mov r17,r24
	ldi r30,lo8(D_roller_initial_x_pos_tbl)
	ldi r31,hi8(D_roller_initial_x_pos_tbl)
	call lpm_y
	mov r24,r0
	mov r21,r24
	ldi r24,112
	mov r20,r24
	mov r24,r17
	call .L2492
	call ptr_Y_E
	ldd r24,Y+12
	tst r24
	breq .L2363
.L2392:
	ret
.L2433:
F_find_close_segment:
	call ptr_Z_P
	ldd r24,Z+2
	ldi r17,6
.L2435:
	ldi r30,lo8(D_indoor_close_segment_tbl)
	ldi r31,hi8(D_indoor_close_segment_tbl)
	call lpm_y
	mov r18,r0
	cp r24,r18
	brcs .L2442
	dec r17
	brmi .L2440
	rjmp .L2435
.L2440:
	ldi r24,0
	ret
.L2442:
	mov r24,r17
	ret
.L2445:
F_init_indoor_enemy_pos_and_vel:
	ldi r30,lo8(D_indoor_soldier_x_velocity_tbl)
	ldi r31,hi8(D_indoor_soldier_x_velocity_tbl)
	call lpm_y
	mov r24,r0
	std Y+10,r24
	ldi r30,lo8(D_indoor_soldier_x_velocity_tbl+1)
	ldi r31,hi8(D_indoor_soldier_x_velocity_tbl+1)
	call lpm_y
	mov r24,r0
	std Y+9,r24
	ldd r24,Y+19
	lsr r24
	ldi r24,168
	brcc .L2455
	call .L19110
	ldi r24,88
.L2455:
	std Y+2,r24
	ldi r24,109
	std Y+1,r24
	ret
.L2463:
F_apply_enemy_velocity_set_bg_priority:
	ldd r24,Y+6
	ldd r18,Y+10
	add r24,r18
	std Y+6,r24
	ldd r24,Y+2
	ldd r18,Y+9
	adc r24,r18
	std Y+2,r24
	ldd r17,Y+9
	tst r17
	brmi .L2475
	cpi r24,176
	brcc .L2477
	rjmp .L2478
.L2475:
	cpi r24,80
	brcc .L2478
.L2477:
	jmp .L18989
.L2478:
	ldd r17,Y+3
	cpi r24,160
	brcc .L2483
	cpi r24,96
	brcc .L2486
.L2483:
	mov r24,r17
	ori r24,32
	rjmp .L2488
.L2486:
	mov r24,r17
	andi r24,223
.L2488:
	std Y+3,r24
	ret
.L2491:
F_create_roller:
	call .L19664
.L2492:
F_create_roller_with_segment_a:
	mov r7,r24
	lds r24,nes_08e
	tst r24
	breq .L2512
	call .L19719
	brne .L2512
	ldi r24,17
	call .L2580
	mov r24,r22
	std Y+19,r24
	mov r24,r7
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_roller_vel_code_tbl)
	ldi r31,hi8(D_roller_vel_code_tbl)
	call lpm_y
	mov r24,r0
	std Y+10,r24
	ldi r30,lo8(D_roller_vel_code_tbl+1)
	ldi r31,hi8(D_roller_vel_code_tbl+1)
	call lpm_y
	mov r24,r0
	std Y+9,r24
	ldi r24,128
	std Y+8,r24
	std Y+7,r1
.L2512:
	lds r16,nes_083
	ret
.L2521:
F_enemy_launch_grenade:
	call .L19393
	call .L19664
	mov r7,r24
	lds r24,nes_08e
	tst r24
	breq .L2541
	call .L19719
	brne .L2541
	ldi r24,18
	call .L2580
	mov r24,r7
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_grenade_vel_code_tbl)
	ldi r31,hi8(D_grenade_vel_code_tbl)
	call lpm_y
	mov r24,r0
	std Y+10,r24
	ldi r30,lo8(D_grenade_vel_code_tbl+1)
	ldi r31,hi8(D_grenade_vel_code_tbl+1)
	call lpm_y
	mov r24,r0
	std Y+9,r24
	ldi r24,128
	std Y+8,r24
	std Y+7,r1
.L2541:
	lds r16,nes_083
	ret
.L2544:
F_create_indoor_bullet:
	call .L19393
	mov r24,r21
	cpi r24,160
	brcc .L2571
	cpi r24,96
	brcs .L2571
	lds r24,nes_08e
	tst r24
	breq .L2571
	call .L19664
	mov r7,r24
	call .L19719
	brne .L2571
	ldi r24,1
	call .L2580
	ldi r24,3
	std Y+20,r24
	mov r24,r7
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_indoor_bullet_velocity_tbl)
	ldi r31,hi8(D_indoor_bullet_velocity_tbl)
	call lpm_y
	mov r24,r0
	std Y+10,r24
	ldi r30,lo8(D_indoor_bullet_velocity_tbl+1)
	ldi r31,hi8(D_indoor_bullet_velocity_tbl+1)
	call lpm_y
	mov r24,r0
	std Y+9,r24
	ldi r24,64
	std Y+8,r24
	ldi r24,1
	std Y+7,r24
.L2571:
	lds r16,nes_083
	ret
.L2580:
F_init_enemy_set_type_and_pos:
	call ptr_Y_E
	std Y+11,r24
	call .L19769
	mov r24,r20
	std Y+1,r24
	mov r24,r21
	std Y+2,r24
	ret
.L10380:
F_set_players_paused_sprite_attr:
	ldi r16,1
.L10381:
	call .L10386
	dec r16
	brpl .L10381
	ret
.L10385:
F_set_player_sprite_and_attrs:
	call .L10429
.L10386:
F_set_player_paused_sprite_attr:
	call ptr_Y_P
	ldd r24,Y+30
	tst r24
	brne .L10394
	ldd r17,Y+44
	ldd r24,Y+24
	tst r24
	breq .L10395
	lds r24,nes_01a
	lsr r24
	brcc .L10395
.L10394:
	ldi r17,0
.L10395:
	mov r24,r17
	std Y+0,r24
	ldi r30,lo8(D_sprite_attr_start_tbl)
	ldi r31,hi8(D_sprite_attr_start_tbl)
	call lpm_x
	mov r24,r0
	ldd r17,Y+37
	tst r17
	breq .L10402
	ldi r24,2
	rjmp .L10405
.L10402:
	ldd r17,Y+25
	tst r17
	breq .L10413
	ldi r24,4
.L10405:
	mov r2,r24
	lds r24,nes_01a
	ldi r30,lo8(D_player_effect_xor_tbl)
	ldi r31,hi8(D_player_effect_xor_tbl)
	call lpm_x
	mov r18,r0
	eor r24,r18
	ldi r17,4
	and r24,r2
	breq .L10412
	ldi r17,5
.L10412:
	mov r24,r17
.L10413:
	ldd r17,Y+46
	tst r17
	brpl .L10416
	ori r24,32
.L10416:
	ldd r17,Y+40
	tst r17
	breq .L10421
	cpi r17,12
	brcs .L10421
	ori r24,8
.L10421:
	mov r2,r24
	ldd r24,Y+45
	andi r24,200
	or r24,r2
	std Y+3,r24
	ret
.L10429:
F_set_player_sprite:
	ldd r24,Y+26
	tst r24
	breq .L10432
	rjmp .L10558
.L10432:
	ldd r24,Y+19
	tst r24
	breq .L10435
	rjmp .L10517
.L10435:
	ldd r24,Y+17
	tst r24
	breq .L10438
	rjmp .L10527
.L10438:
	lds r24,nes_040
	tst r24
	brmi .L10442
	rjmp .L10704
.L10442:
	rjmp .L10750
.L10450:
F_set_player_frame_sprite:
	ldd r17,Y+34
	ldi r30,lo8(D_player_frame_sprite_type_tbl)
	ldi r31,hi8(D_player_frame_sprite_type_tbl)
	call lpm_y
	mov r24,r0
	tst r24
	brne .L10456
	ldd r17,Y+40
	tst r17
	breq .L10456
	ldi r24,1
.L10456:
F_set_player_frame_sprite_from_a:
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_player_frame_sprite_ptr_tbl)
	ldi r31,hi8(D_player_frame_sprite_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r3,r24
	ldi r30,lo8(D_player_frame_sprite_ptr_tbl+1)
	ldi r31,hi8(D_player_frame_sprite_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	sts nes_002,r24
	ldd r24,Y+20
	mov r17,r24
	mov r30,r3
	lds r31,nes_002
	call lpm_y
	mov r24,r0
	std Y+44,r24
	ldd r18,Y+16
	inc r18
	std Y+16,r18
	ldd r24,Y+16
	andi r24,7
	brne .L10476
	ldd r18,Y+20
	inc r18
	std Y+20,r18
	ldd r24,Y+20
	cpi r24,6
	brcs .L10476
	std Y+20,r1
.L10476:
	rjmp .L10519
.L10517:
F_set_player_sprite_05:
	ldi r24,5
F_set_player_sprite_to_a:
	std Y+44,r24
.L10519:
F_set_player_horizontal_flip:
	ldd r24,Y+45
	andi r24,63
	ldd r17,Y+34
	cpi r17,5
	brcs .L10525
	ori r24,64
.L10525:
	std Y+45,r24
	ret
.L10527:
F_set_player_jump_sprite:
	ldd r24,Y+17
	lsl r24
	ldi r24,0
	brcc .L10532
	ldi r24,64
.L10532:
	mov r20,r24
	ldd r24,Y+45
	andi r24,63
	ldd r17,Y+20
	cpi r17,2
	brcs .L10539
	ori r24,192
.L10539:
	eor r24,r20
	std Y+45,r24
	ldd r17,Y+20
	ldi r30,lo8(D_player_curled_sprite_code_tbl)
	ldi r31,hi8(D_player_curled_sprite_code_tbl)
	call lpm_y
	mov r24,r0
	std Y+44,r24
	ldd r18,Y+42
	inc r18
	std Y+42,r18
	ldd r24,Y+42
	cpi r24,5
	brcs .L10556
	std Y+42,r1
	ldd r18,Y+20
	inc r18
	std Y+20,r18
	ldd r24,Y+20
	cpi r24,4
	brcs .L10555
	ldi r24,0
.L10555:
	std Y+20,r24
.L10556:
	ret
.L10558:
F_set_player_water_sprite_and_state:
	ldd r24,Y+26
	andi r24,4
	brne .L10603
	ldd r24,Y+26
	andi r24,16
	brne .L10583
	std Y+20,r1
	ldi r24,5
	std Y+44,r24
	ldd r24,Y+1
	subi r24,240
	std Y+1,r24
	ldd r24,Y+34
	cpi r24,5
	brcs .L10578
	ldd r24,Y+26
	ori r24,2
	std Y+26,r24
.L10578:
	ldi r24,16
	std Y+39,r24
	ldd r24,Y+26
	ori r24,144
	std Y+26,r24
.L10583:
	std Y+13,r1
	ldd r24,Y+39
	tst r24
	breq .L10603
	cpi r24,12
	brcc .L10595
	ldi r24,115
	std Y+44,r24
.L10595:
F_set_player_water_sprite_flip:
	ldd r18,Y+39
	dec r18
	std Y+39,r18
	ldd r24,Y+26
	andi r24,2
	breq .L10602
	ldd r24,Y+45
	ori r24,64
	std Y+45,r24
.L10602:
	ret
.L10603:
F_set_player_in_water_sprite:
	ldd r24,Y+26
	andi r24,8
	breq .L10607
	rjmp .L10664
.L10607:
	ldd r24,Y+26
	ori r24,4
	andi r24,127
	std Y+26,r24
	ldd r24,Y+34
	lsl r24
	mov r17,r24
	ldd r24,Y+40
	tst r24
	breq .L10620
	ldi r30,lo8(D_player_water_firing_sprite_tbl)
	ldi r31,hi8(D_player_water_firing_sprite_tbl)
	call lpm_y
	mov r24,r0
	std Y+44,r24
	ldi r30,lo8(D_player_water_firing_sprite_tbl+1)
	ldi r31,hi8(D_player_water_firing_sprite_tbl+1)
	call lpm_y
	mov r24,r0
	rjmp .L10623
.L10620:
	ldi r30,lo8(D_player_water_sprite_tbl)
	ldi r31,hi8(D_player_water_sprite_tbl)
	call lpm_y
	mov r24,r0
	std Y+44,r24
	ldi r30,lo8(D_player_water_sprite_tbl+1)
	ldi r31,hi8(D_player_water_sprite_tbl+1)
	call lpm_y
	mov r24,r0
.L10623:
	mov r3,r24
	ldd r24,Y+45
	andi r24,15
	or r24,r3
	std Y+45,r24
	lds r24,nes_01a
	andi r24,15
	brne .L10632
	ldd r18,Y+20
	inc r18
	std Y+20,r18
.L10632:
	ldd r24,Y+20
	andi r24,1
	brne .L10638
	ldd r24,Y+45
	ori r24,8
	rjmp .L10640
.L10638:
	ldd r24,Y+45
	andi r24,247
.L10640:
	std Y+45,r24
	ldd r24,Y+1
	mov r17,r24
	ldd r24,Y+2
	ldd r24,Y+26
	ori r24,136
	std Y+26,r24
	ldi r24,12
	std Y+39,r24
	ldi r24,26
	std Y+44,r24
	ldd r24,Y+34
	cpi r24,5
	brcs .L10660
	ldd r24,Y+26
	ori r24,2
	rjmp .L10662
.L10660:
	ldd r24,Y+26
	andi r24,253
.L10662:
	std Y+26,r24
	ret
.L10664:
F_player_walk_out_of_water:
	ldi r24,6
	std Y+13,r24
	ldd r24,Y+39
	tst r24
	breq .L10676
	cpi r24,5
	brcs .L10671
	rjmp .L10595
.L10671:
	ldi r24,5
	std Y+44,r24
	rjmp .L10595
.L10676:
F_clear_water_vars_set_y_pos:
	std Y+26,r1
	std Y+20,r1
	ldd r24,Y+1
	subi r24,16
	std Y+1,r24
	ret
.L10704:
F_set_indoor_player_sprite_for_sequence:
	ldd r24,Y+31
	ldi r30,lo8(T_10705)
	ldi r31,hi8(T_10705)
	jmp dispatch_a
.L10714:
F_player_sprite_indoor_walking_animation:
	ldd r24,Y+40
	tst r24
	breq .L10717
	ldi r24,4
.L10717:
	rjmp .L10456
.L10718:
F_player_sprite_indoor_elevator:
	ldi r24,145
	rjmp .L10725
.L10720:
F_player_sprite_indoor_facing_up:
	ldi r24,80
	rjmp .L10725
.L10722:
F_player_sprite_indoor_electrocuted:
	ldi r24,85
	rjmp .L10725
.L10724:
F_player_sprite_indoor_crouch:
	ldi r24,84
.L10725:
F_set_player_sprite_code_to_a:
	std Y+44,r24
	ret
.L10727:
F_player_sprite_indoor_walking_to_back:
	ldd r18,Y+16
	dec r18
	std Y+16,r18
	brpl .L10734
	ldi r24,3
	call N_play_sound
	ldi r24,10
	std Y+16,r24
	ldd r18,Y+20
	inc r18
	std Y+20,r18
.L10734:
	ldd r24,Y+20
	andi r24,1
	subi r24,169
	std Y+44,r24
	ret
.L10740:
F_player_sprite_indoor_dead:
	ldd r24,Y+42
	cpi r24,27
	ldi r24,86
	brcc .L10746
	ldd r18,Y+42
	inc r18
	std Y+42,r18
	ldi r24,85
.L10746:
	std Y+44,r24
	std Y+45,r1
	ret
.L10750:
F_indoor_boss_set_player_sprite:
	ldd r24,Y+31
	ldi r30,lo8(T_10751)
	ldi r31,hi8(T_10751)
	jmp dispatch_a
.L10757:
F_indoor_boss_player_aiming_up_sprite:
	ldd r24,Y+45
	andi r24,63
	std Y+45,r24
	ldi r24,80
	std Y+44,r24
	ret
.L10867:
F_load_screen_enemy_data:
	lds r24,nes_030
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_level_enemy_screen_ptr_ptr_tbl)
	ldi r31,hi8(D_level_enemy_screen_ptr_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r20,r24
	ldi r30,lo8(D_level_enemy_screen_ptr_ptr_tbl+1)
	ldi r31,hi8(D_level_enemy_screen_ptr_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	mov r21,r24
	lds r24,nes_064
	lsl r24
	mov r17,r24
	movw r30,r20
	call lpm_y
	mov r24,r0
	mov r22,r24
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	mov r23,r24
	rjmp .L10944
.L10943:
F_load_screen_enemy_data_exit:
	ret
.L10944:
F_load_enemy_indoor_level:
	lds r24,nes_082
	tst r24
	brne .L10943
	lds r18,nes_082
	inc r18
	sts nes_082,r18
	sts nes_088,r1
	sts nes_087,r1
	sts nes_089,r1
	sts nes_08a,r1
	call .L19254
	ldi r17,0
	movw r30,r22
	call lpm_y
	mov r24,r0
	cpi r24,255
	breq .L10943
	sts nes_086,r24
	tst r24
	brne .L10962
	ldi r24,1
	sts nes_037,r24
.L10962:
	inc r17
	ldi r16,15
.L10964:
	movw r30,r22
	call lpm_y
	mov r24,r0
	cpi r24,255
	breq .L10943
	mov r7,r24
	inc r17
	movw r30,r22
	call lpm_y
	mov r24,r0
	mov r20,r24
	andi r24,63
	call ptr_Y_E
	std Y+11,r24
	call .L19769
	mov r24,r7
	andi r24,240
	lsl r20
	brcc .L10979
	subi r24,248
.L10979:
	std Y+1,r24
	mov r24,r7
	lsl r24
	lsl r24
	lsl r24
	lsl r24
	lsl r20
	brcc .L10988
	subi r24,248
.L10988:
	std Y+2,r24
	inc r17
	movw r30,r22
	call lpm_y
	mov r24,r0
	std Y+19,r24
	inc r17
	dec r16
	brpl .L10964
	ret
.L12907:
F_run_end_level_sequence_routine:
	sts nes_P+4,r1
	sts nes_P+51,r1
	sts nes_P+5,r1
	sts nes_P+52,r1
	lds r24,nes_02d
	ldi r30,lo8(T_12913)
	ldi r31,hi8(T_12913)
	jmp dispatch_a
.L12917:
F_end_level_sequence_00:
	mov r20,r1
	ldi r16,1
.L12920:
	ldi r24,0
	call ptr_Y_P
	ldd r17,Y+7
	tst r17
	brne .L12927
	ldd r24,Y+17
	or r24,r20
	mov r20,r24
	ldi r24,1
.L12927:
	std Y+8,r24
	dec r16
	brpl .L12920
	mov r24,r20
	tst r24
	breq .L12933
	ret
.L12933:
	ldi r24,129
	sts nes_03b,r24
	ldi r24,240
	sts nes_191,r24
	ldi r24,32
	rjmp .L12962
.L12939:
F_end_level_sequence_01:
	lds r24,nes_190
	tst r24
	breq .L12943
	lds r18,nes_190
	dec r18
	sts nes_190,r18
	ret
.L12943:
	ldi r16,1
.L12944:
	call ptr_Y_P
	ldd r17,Y+8
	tst r17
	breq .L12950
	dec r17
	mov r20,r17
	call .L12966
	call .L13096
.L12950:
	dec r16
	brpl .L12944
	lds r24,nes_01a
	lsr r24
	brcc .L12957
	lds r18,nes_191
	dec r18
	sts nes_191,r18
	breq .L12960
.L12957:
	lds r24,nes_P+8
	lds r18,nes_P+55
	or r24,r18
	brne .L12964
.L12960:
	lds r17,nes_030
	ldi r30,lo8(D_level_end_level_delay_timer_tbl)
	ldi r31,hi8(D_level_end_level_delay_timer_tbl)
	call lpm_y
	mov r24,r0
.L12962:
F_set_delay_adv_routine:
	sts nes_190,r24
	lds r18,nes_02d
	inc r18
	sts nes_02d,r18
.L12964:
F_end_level_sequence_01_exit:
	ret
.L12966:
F_run_end_of_lvl_lvl_routine:
	lds r24,nes_030
	ldi r30,lo8(T_12967)
	ldi r31,hi8(T_12967)
	jmp dispatch_a
.L13001:
F_end_of_lvl_routine_indoor:
	mov r17,r20
	tst r17
	brne .L13015
	ldi r30,lo8(D_indoor_lvl_end_input_tbl)
	ldi r31,hi8(D_indoor_lvl_end_input_tbl)
	call lpm_x
	mov r24,r0
	std Y+4,r24
	ldd r24,Y+2
	ldi r30,lo8(D_indoor_lvl_elevator_pos_tbl)
	ldi r31,hi8(D_indoor_lvl_elevator_pos_tbl)
	call lpm_x
	mov r18,r0
	sub r24,r18
	brcc .L13011
	ldi r18,255
	eor r24,r18
	subi r24,255
.L13011:
	cpi r24,2
	brcc .L13014
.L13013:
F_routine_indoor_lvl_adv_lvl_state_exit:
	call ptr_Y_P
	ldd r18,Y+8
	inc r18
	std Y+8,r18
.L13014:
F_routine_indoor_lvl_exit:
	ret
.L13015:
F_end_of_lvl_routine_indoor_01:
	dec r17
	brne .L13023
	ldi r24,3
	std Y+9,r24
	ldi r30,lo8(D_indoor_lvl_elevator_attr_tbl)
	ldi r31,hi8(D_indoor_lvl_elevator_attr_tbl)
	call lpm_x
	mov r24,r0
	std Y+3,r24
	call .L13037
	rjmp .L13013
.L13023:
F_end_of_lvl_routine_indoor_02:
	dec r17
	brne .L13036
	mov r8,r16
	mov r24,r16
	ldi r18,1
	eor r24,r18
	mov r16,r24
	call ptr_Y_P
	ldd r24,Y+8
	mov r16,r8
	mov r17,r24
	tst r17
	breq .L13013
	cpi r24,3
	brcc .L13013
	ret
.L13036:
F_end_of_lvl_routine_indoor_03:
	ldd r18,Y+1
	dec r18
	std Y+1,r18
.L13037:
F_set_player_on_elevator_sprite:
	ldi r24,145
	std Y+0,r24
	ret
.L13088:
F_end_level_sequence_02:
	ldi r24,2
	sts nes_03b,r24
	lds r18,nes_190
	dec r18
	sts nes_190,r18
	brne .L13095
	ldi r24,5
	rjmp .L16059
.L13095:
	ret
.L13096:
F_make_off_screen_player_invisible_exit:
	call ptr_Y_P
	ldd r24,Y+1
	cpi r24,8
	brcs .L13104
	ldd r24,Y+2
	cpi r24,248
	brcc .L13104
	cpi r24,4
	brcc .L13109
.L13104:
F_make_player_invisible:
	ldi r24,255
	std Y+30,r24
	std Y+8,r1
	std Y+0,r1
.L13109:
F_end_level_sequence_02_exit:
	ret
.L13203:
F_check_player_fire:
	ldd r24,Y+30
	ldd r18,Y+37
	or r24,r18
	brne .L13232
	ldd r24,Y+26
	tst r24
	breq .L13213
	ldd r24,Y+34
	cpi r24,3
	brcs .L13213
	cpi r24,7
	brcs .L13232
.L13213:
	ldd r24,Y+22
	andi r24,15
	mov r17,r24
	ldi r24,64
	cpi r17,1
	breq .L13221
	cpi r17,4
	brne .L13224
.L13221:
	ldd r18,Y+4
	and r24,r18
	brne .L13233
	rjmp .L13226
.L13224:
	ldd r18,Y+5
	and r24,r18
	brne .L13233
.L13226:
	ldd r24,Y+23
	andi r24,15
	cpi r24,7
	brcc .L13231
	subi r24,255
.L13231:
	std Y+23,r24
.L13232:
F_check_player_fire_exit:
	ret
.L13233:
F_run_create_bullet_routine:
	mov r9,r16
	call .L13237
	mov r16,r9
	ret
.L13237:
	mov r20,r17
	ldd r24,Y+22
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	andi r24,1
	mov r21,r24
	ldd r24,Y+34
	ldd r17,Y+17
	mov r22,r17
	tst r17
	breq .L13254
	cpi r24,4
	breq .L13253
	cpi r24,5
	brne .L13254
.L13253:
	ldi r24,11
.L13254:
	mov r23,r24
	ldd r24,Y+2
	mov r12,r24
	ldd r24,Y+1
	sts nes_00d,r24
	mov r24,r20
	lds r17,nes_040
	tst r17
	brmi .L13265
	subi r24,251
.L13265:
F_fire_weapon_routine:
	ldi r30,lo8(T_13265)
	ldi r31,hi8(T_13265)
	jmp dispatch_a
.L13276:
F_fire_weapon_routine_standard:
	call .L13398
	brne .L13288
.L13278:
F_init_bullet_pos_and_velocity:
	call .L13441
	rjmp .L13551
.L13280:
F_fire_weapon_routine_indoor_standard:
	call .L13398
	brne .L13288
.L13282:
F_init_indoor_bullet_pos_and_vel:
	call .L13514
	call .L13639
	rjmp .L13431
.L13285:
F_fire_weapon_routine_m:
	call .L13292
	breq .L13278
.L13287:
F_gen_m_bullet_exit:
	ldi r24,1
	tst r24
.L13288:
F_weapon_routine_exit:
	ret
.L13289:
F_fire_weapon_routine_indoor_m:
	call .L13292
	breq .L13282
	ret
.L13292:
F_gen_m_bullet_if_delay_met:
	ldd r18,Y+23
	inc r18
	std Y+23,r18
	ldd r24,Y+23
	cpi r24,96
	ldi r17,8
	brcs .L13298
	ldi r17,15
.L13298:
	mov r7,r17
	andi r24,15
	cp r24,r7
	brcs .L13287
	ldd r24,Y+23
	subi r24,240
	cpi r24,112
	brcs .L13307
	ldi r24,0
.L13307:
	andi r24,240
	std Y+23,r24
	ldi r24,5
	call .L13399
	brne .L13313
	ret
.L13313:
	mov r17,r9
	ldi r24,7
	call ptr_Z_P
	std Z+23,r24
	tst r24
	ret
.L13317:
F_fire_weapon_routine_f:
	call .L13398
	brne .L13288
	call .L13278
	rjmp .L13668
.L13321:
F_fire_weapon_routine_indoor_f:
	call .L13398
	brne .L13288
	call .L13282
	call .L13702
	mov r24,r21
	std Y+15,r24
	ret
.L13328:
F_fire_weapon_routine_s:
	mov r13,r1
.L13330:
	ldi r24,9
	ldi r16,6
	call .L13400
	brne .L13339
	call .L13340
	inc r13
	mov r24,r13
	cpi r24,5
	brcs .L13330
.L13339:
F_weapon_s_l_exit:
	ret
.L13340:
F_init_s_bullet_pos_and_vel:
	mov r24,r13
	call ptr_Y_B
	std Y+20,r24
	lds r17,nes_040
	tst r17
	brmi .L13352
	call .L13514
	call .L13639
	ldd r24,Y+6
	std Y+17,r24
	mov r24,r21
	std Y+18,r24
	rjmp .L13431
.L13352:
	call .L13441
	rjmp .L13711
.L13354:
F_fire_weapon_routine_l:
	ldi r24,1
	mov r21,r24
	ldi r17,10
	mov r24,r16
	tst r24
	brne .L13360
	ldi r17,0
.L13360:
	mov r8,r17
	ldi r24,3
	mov r2,r24
	ldd r24,Y+5
	andi r24,64
	brne .L13371
.L13366:
	call ptr_Z_B
	ldd r24,Z+2
	tst r24
	brne .L13339
	inc r17
	dec r2
	brpl .L13366
.L13371:
	ldi r24,3
	mov r2,r24
.L13373:
	mov r16,r8
	call .L13410
	call .L13380
	inc r8
	dec r2
	brpl .L13373
	ret
.L13380:
	mov r17,r2
	lds r24,nes_040
	tst r24
	brmi .L13388
	inc r17
	inc r17
	inc r17
	inc r17
.L13388:
	ldi r30,lo8(D_laser_bullet_delay_tbl)
	ldi r31,hi8(D_laser_bullet_delay_tbl)
	call lpm_y
	mov r24,r0
	std Y+11,r24
	lds r24,nes_040
	tst r24
	brmi .L13395
	call .L13514
	rjmp .L13639
.L13395:
	rjmp .L13278
.L13398:
F_create_bullet_max_04:
	ldi r24,3
.L13399:
F_create_bullet_max_a_p2_0a:
	ldi r16,10
.L13400:
F_create_bullet_max_a:
	mov r2,r24
	mov r17,r9
	tst r17
	brne .L13404
	ldi r16,0
.L13404:
	call ptr_Y_B
	ldd r24,Y+2
	tst r24
	breq .L13410
	inc r16
	dec r2
	brpl .L13404
	ret
.L13410:
F_create_enemy_bullet:
	mov r17,r9
	ldi r24,15
	call ptr_Z_P
	std Z+40,r24
	call .L14100
	mov r24,r17
	std Y+14,r24
	mov r24,r20
	subi r24,255
	std Y+2,r24
	mov r17,r24
	ldi r30,lo8(D_weapon_sound_tbl-1)
	ldi r31,hi8(D_weapon_sound_tbl-1)
	call lpm_y
	mov r24,r0
	call N_play_sound
	ldi r30,lo8(D_weapon_bullet_sprite_code_tbl)
	ldi r31,hi8(D_weapon_bullet_sprite_code_tbl)
	call lpm_y
	mov r24,r0
	std Y+0,r24
	mov r24,r23
	std Y+12,r24
	ldi r24,0
	tst r24
	ret
.L13431:
F_set_indoor_bullet_delay:
	ldi r17,42
	mov r24,r20
	cpi r24,4
	breq .L13438
	mov r24,r21
	tst r24
	breq .L13438
	ldi r17,21
.L13438:
	mov r24,r17
	std Y+11,r24
	ret
.L13441:
F_init_bullet_sprite_pos:
	ldi r17,4
	mov r24,r22
	tst r24
	breq .L13449
	inc r17
	inc r17
.L13449:
	ldi r30,lo8(D_bullet_initial_pos_ptr_tbl)
	ldi r31,hi8(D_bullet_initial_pos_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r6,r24
	ldi r30,lo8(D_bullet_initial_pos_ptr_tbl+1)
	ldi r31,hi8(D_bullet_initial_pos_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	mov r7,r24
	mov r24,r23
	lsl r24
	mov r17,r24
	movw r30,r6
	call lpm_y
	mov r24,r0
	add r24,r12
	call ptr_Y_B
	std Y+6,r24
	inc r17
	movw r30,r6
	call lpm_y
	mov r24,r0
	lds r18,nes_00d
	add r24,r18
	std Y+5,r24
	ret
.L13514:
F_set_indoor_bullet_pos_and_slot:
	mov r6,r1
	ldi r17,0
	mov r24,r22
	tst r24
	brne .L13530
	ldi r17,244
	dec r6
	mov r24,r23
	cpi r24,4
	breq .L13530
	cpi r24,5
	breq .L13530
	ldi r17,232
	brcc .L13530
	ldi r24,1
	mov r6,r24
.L13530:
	mov r24,r17
	lds r18,nes_00d
	add r24,r18
	call ptr_Y_B
	std Y+5,r24
	mov r24,r6
	add r24,r12
	std Y+6,r24
	cpi r17,244
	brne .L13543
	ldd r24,Y+2
	ori r24,128
	std Y+2,r24
.L13543:
	mov r24,r22
	tst r24
	breq .L13550
	ldd r24,Y+5
	cpi r24,152
	brcs .L13550
	ldi r24,152
	std Y+5,r24
.L13550:
	ret
.L13551:
F_set_bullet_velocity:
	ldi r17,4
	mov r24,r20
	cpi r24,2
	breq .L13559
	ldi r17,2
	cpi r24,4
	breq .L13559
	ldi r17,0
.L13559:
	mov r24,r21
	tst r24
	breq .L13562
	inc r17
.L13562:
	mov r24,r17
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_bullet_velocity_ptr_tbl)
	ldi r31,hi8(D_bullet_velocity_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r3,r24
	ldi r30,lo8(D_bullet_velocity_ptr_tbl+1)
	ldi r31,hi8(D_bullet_velocity_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	sts nes_002,r24
	mov r24,r23
	lsl r24
	lsl r24
	mov r17,r24
	mov r30,r3
	lds r31,nes_002
	call lpm_y
	mov r24,r0
	std Y+10,r24
	inc r17
	mov r30,r3
	lds r31,nes_002
	call lpm_y
	mov r24,r0
	std Y+8,r24
	inc r17
	mov r30,r3
	lds r31,nes_002
	call lpm_y
	mov r24,r0
	std Y+9,r24
	inc r17
	mov r30,r3
	lds r31,nes_002
	call lpm_y
	mov r24,r0
	std Y+7,r24
	ret
.L13639:
F_set_indoor_bullet_vel:
	mov r10,r1
	ldi r24,64
	call .L13660
	mov r24,r7
	std Y+9,r24
	mov r24,r6
	std Y+7,r24
	mov r24,r12
	subi r24,128
	mov r10,r24
	brcc .L13654
	ldi r18,255
	eor r24,r18
	subi r24,255
.L13654:
	call .L13660
	mov r24,r7
	std Y+10,r24
	mov r24,r6
	std Y+8,r24
	ret
.L13660:
	mov r7,r24
	mov r6,r1
	ldi r17,6
	mov r24,r21
	tst r24
	breq .L13667
	dec r17
.L13667:
	rjmp .L17131
.L13668:
F_f_bullet_outdoor_init_center:
	mov r24,r23
	lsl r24
	add r24,r23
	mov r17,r24
	ldi r30,lo8(D_f_bullet_initialization_tbl)
	ldi r31,hi8(D_f_bullet_initialization_tbl)
	call lpm_y
	mov r24,r0
	std Y+11,r24
	ldi r30,lo8(D_f_bullet_initialization_tbl+1)
	ldi r31,hi8(D_f_bullet_initialization_tbl+1)
	call lpm_y
	mov r24,r0
	ldd r18,Y+6
	add r24,r18
	std Y+17,r24
	ldi r30,lo8(D_f_bullet_initialization_tbl+2)
	ldi r31,hi8(D_f_bullet_initialization_tbl+2)
	call lpm_y
	mov r24,r0
	tst r24
	brmi .L13685
	ldd r18,Y+5
	add r24,r18
	brcs .L13689
	rjmp .L13687
.L13685:
	ldd r18,Y+5
	add r24,r18
	brcc .L13689
.L13687:
	std Y+18,r24
	ret
.L13689:
	rjmp .L14100
.L13702:
F_indoor_f_weapon_set_fs_x:
	ldi r24,4
	std Y+16,r24
	ldd r24,Y+6
	std Y+17,r24
	ldd r24,Y+5
	subi r24,2
	std Y+18,r24
	ret
.L13711:
F_s_weapon_init_bullet_velocities:
	ldi r17,0
	mov r24,r21
	tst r24
	breq .L13715
	ldi r17,2
.L13715:
	ldi r30,lo8(D_s_bullet_y_vel_ptr_tbl)
	ldi r31,hi8(D_s_bullet_y_vel_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r4,r24
	ldi r30,lo8(D_s_bullet_y_vel_ptr_tbl+1)
	ldi r31,hi8(D_s_bullet_y_vel_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	mov r5,r24
	ldi r30,lo8(D_s_bullet_x_vel_ptr_tbl)
	ldi r31,hi8(D_s_bullet_x_vel_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r14,r24
	ldi r30,lo8(D_s_bullet_x_vel_ptr_tbl+1)
	ldi r31,hi8(D_s_bullet_x_vel_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	mov r15,r24
	mov r17,r23
	ldi r30,lo8(D_player_aim_dir_ptr_tbl)
	ldi r31,hi8(D_player_aim_dir_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r17,r13
	ldi r30,lo8(D_s_bullet_num_index_modifier_tbl)
	ldi r31,hi8(D_s_bullet_num_index_modifier_tbl)
	call lpm_y
	mov r18,r0
	add r24,r18
	andi r24,31
	lsl r24
	mov r17,r24
	movw r30,r4
	call lpm_y
	mov r24,r0
	std Y+7,r24
	movw r30,r14
	call lpm_y
	mov r24,r0
	std Y+8,r24
	inc r17
	movw r30,r4
	call lpm_y
	mov r24,r0
	std Y+9,r24
	movw r30,r14
	call lpm_y
	mov r24,r0
	std Y+10,r24
	ret
.L13827:
F_run_player_bullet_routines:
	ldi r16,0
.L13828:
	call ptr_Y_B
	ldd r24,Y+2
	tst r24
	breq .L13834
	mov r8,r16
	ldd r24,Y+14
	mov r9,r24
	call .L13838
.L13834:
	inc r16
	cpi r16,16
	brcs .L13828
F_player_bullet_routine_00_ptr_tbl:
	ret
.L13838:
F_run_player_bullet_routine:
	ldd r24,Y+2
	andi r24,15
	lds r17,nes_040
	tst r17
	brmi .L13845
	subi r24,250
.L13845:
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_player_bullet_routine_ptr_tbl)
	ldi r31,hi8(D_player_bullet_routine_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r22,r24
	ldi r30,lo8(D_player_bullet_routine_ptr_tbl+1)
	ldi r31,hi8(D_player_bullet_routine_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	mov r23,r24
	ldd r24,Y+13
	lsl r24
	mov r17,r24
	movw r30,r22
	call lpm_y
	mov r24,r0
	mov r20,r24
	inc r17
	movw r30,r22
	call lpm_y
	mov r24,r0
	mov r21,r24
	movw r30,r20
	ijmp
.L13902:
F_inc_player_bullet_routine_far:
	rjmp .L13945
.L13903:
F_player_l_bullet_routine_00:
	ldd r24,Y+6
	lds r18,nes_068
	sub r24,r18
	std Y+6,r24
.L13914:
	ldd r18,Y+11
	dec r18
	std Y+11,r18
	breq .L13917
	ret
.L13917:
F_l_bullet_set_sprite_adv_bullet_routine:
	call .L13945
	ldd r24,Y+12
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_l_bullet_sprite_code_tbl)
	ldi r31,hi8(D_l_bullet_sprite_code_tbl)
	call lpm_y
	mov r24,r0
	std Y+0,r24
	ldi r30,lo8(D_l_bullet_sprite_code_tbl+1)
	ldi r31,hi8(D_l_bullet_sprite_code_tbl+1)
	call lpm_y
	mov r24,r0
	std Y+1,r24
.L13925:
F_player_l_bullet_exit:
	ret
.L13938:
F_inc_player_bullet_routine_far_2:
	rjmp .L13945
.L13939:
F_player_l_indoor_bullet_routine_00:
	ldd r18,Y+11
	dec r18
	std Y+11,r18
	brne .L13925
	call .L13945
	ldi r24,21
	std Y+11,r24
	rjmp .L14213
.L13945:
F_inc_player_bullet_routine:
	ldd r18,Y+13
	inc r18
	std Y+13,r18
F_player_f_bullet_routine_01_exit:
	ret
.L13947:
F_player_shared_bullet_routine_01:
	call .L14064
	call .L14027
	rjmp .L14090
.L13950:
F_player_f_bullet_routine_01:
	call .L14081
	call .L14038
	call .L14049
	call .L13991
	rjmp .L14090
.L13956:
F_player_s_bullet_routine_01:
	ldd r18,Y+16
	inc r18
	std Y+16,r18
	ldd r24,Y+16
	ldi r17,2
	cpi r24,32
	brcc .L13965
	dec r17
	cpi r24,16
	brcc .L13965
	dec r17
.L13965:
	mov r24,r17
	subi r24,225
	std Y+0,r24
	rjmp .L13947
.L13970:
F_player_shared_indoor_bullet_routine_01:
	call .L14064
	rjmp .L14229
.L13972:
F_player_f_indoor_bullet_routine_01:
	call .L14049
	call .L14127
	rjmp .L14229
.L13975:
F_player_s_indoor_bullet_routine_01:
	ldi r17,0
	ldd r24,Y+11
	cpi r24,26
	brcc .L13983
	inc r17
	cpi r24,10
	brcc .L13983
	inc r17
.L13983:
	mov r24,r17
	subi r24,225
	std Y+0,r24
	call .L14178
	rjmp .L14229
.L13989:
F_player_l_indoor_bullet_routine_01:
	call .L14064
	rjmp .L14229
.L13991:
F_adjust_f_outdoor_bullet_pos_for_swirl:
	ldd r24,Y+11
	andi r24,15
	mov r17,r24
	ldi r30,lo8(D_f_bullet_outdoor_x_swirl_amt_tbl)
	ldi r31,hi8(D_f_bullet_outdoor_x_swirl_amt_tbl)
	call lpm_y
	mov r24,r0
	ldd r18,Y+17
	add r24,r18
	std Y+6,r24
	ldi r30,lo8(D_f_bullet_outdoor_y_swirl_amt_tbl)
	ldi r31,hi8(D_f_bullet_outdoor_y_swirl_amt_tbl)
	call lpm_y
	mov r24,r0
	ldd r18,Y+18
	add r24,r18
	std Y+5,r24
	ldd r24,Y+12
	cpi r24,10
	breq .L14008
	cpi r24,5
	ldi r24,255
	brcc .L14009
.L14008:
	ldi r24,1
.L14009:
	ldd r18,Y+11
	add r24,r18
	std Y+11,r24
	ret
.L14027:
F_add_scroll_to_bullet_pos:
	lds r24,nes_068
	tst r24
	breq .L14037
	ldd r18,Y+6
	dec r18
	std Y+6,r18
.L14037:
F_add_scroll_to_bullet_pos_exit:
	ret
.L14038:
F_adjust_f_bullet_if_scrolling:
	lds r24,nes_068
	tst r24
	breq .L14048
	lds r17,nes_041
	ldd r18,Y+17
	dec r18
	std Y+17,r18
	rjmp .L14037
.L14048:
	ret
.L14049:
F_update_player_f_bullet_center_pos:
	call ptr_Y_B
	ldd r24,Y+20
	ldd r18,Y+7
	add r24,r18
	std Y+20,r24
	ldd r24,Y+18
	ldd r18,Y+9
	adc r24,r18
	std Y+18,r24
.L14056:
F_update_player_fs_bullet_x_pos:
	ldd r24,Y+19
	ldd r18,Y+8
	add r24,r18
	std Y+19,r24
	ldd r24,Y+17
	ldd r18,Y+10
	adc r24,r18
	std Y+17,r24
	ret
.L14064:
F_update_player_bullet_pos:
	call .L14081
	ldd r24,Y+4
	ldd r18,Y+8
	add r24,r18
	std Y+4,r24
	ldd r24,Y+6
	ldd r18,Y+10
	adc r24,r18
	std Y+6,r24
.L14073:
F_update_player_bullet_y_pos:
	ldd r24,Y+3
	ldd r18,Y+7
	add r24,r18
	std Y+3,r24
	ldd r24,Y+5
	ldd r18,Y+9
	adc r24,r18
	std Y+5,r24
.L14080:
F_bullet_logic_exit:
	ret
.L14081:
F_check_bullet_solid_bg_collision:
	rjmp .L14080
.L14090:
F_destroy_bullet_if_off_screen:
	call ptr_Y_B
	ldd r24,Y+6
	cpi r24,5
	brcs .L14100
	cpi r24,251
	brcc .L14100
	ldd r24,Y+5
	cpi r24,5
	brcs .L14100
	cpi r24,232
	brcs .L14118
.L14100:
F_clear_bullet_values:
	call ptr_Y_B
	std Y+2,r1
	std Y+0,r1
	std Y+1,r1
	std Y+13,r1
	std Y+14,r1
	std Y+11,r1
	std Y+17,r1
	std Y+19,r1
	std Y+18,r1
	std Y+20,r1
	std Y+15,r1
	std Y+16,r1
	std Y+12,r1
	std Y+10,r1
	std Y+8,r1
	std Y+9,r1
	std Y+7,r1
.L14118:
F_clear_bullet_exit:
	ret
.L14119:
F_player_bullet_collision_routine:
	lds r24,nes_037
	tst r24
	brne .L14100
	ldi r24,71
	std Y+0,r24
	call .L14027
	call ptr_Y_B
	ldd r18,Y+11
	dec r18
	std Y+11,r18
	breq .L14100
	ret
.L14127:
F_f_bullet_indoor_update_pos:
	ldi r17,0
	ldd r24,Y+15
	tst r24
	breq .L14131
	ldi r17,2
.L14131:
	ldi r24,2
	mov r23,r24
	ldd r24,Y+11
	cpi r24,2
	brcc .L14141
	ldd r24,Y+17
	std Y+6,r24
	ldd r24,Y+18
	std Y+5,r24
	ret
.L14141:
	ldi r30,lo8(D_f_bullet_indoor_delay_cutoff_tbl)
	ldi r31,hi8(D_f_bullet_indoor_delay_cutoff_tbl)
	call lpm_y
	mov r18,r0
	cp r24,r18
	brcc .L14146
	inc r17
	dec r23
	brne .L14141
.L14146:
	mov r24,r23
	lsl r24
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_f_bullet_indoor_pos_adj_ptr_tbl)
	ldi r31,hi8(D_f_bullet_indoor_pos_adj_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r20,r24
	ldi r30,lo8(D_f_bullet_indoor_pos_adj_ptr_tbl+1)
	ldi r31,hi8(D_f_bullet_indoor_pos_adj_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	mov r21,r24
	ldi r30,lo8(D_f_bullet_indoor_pos_adj_ptr_tbl+2)
	ldi r31,hi8(D_f_bullet_indoor_pos_adj_ptr_tbl+2)
	call lpm_y
	mov r24,r0
	mov r22,r24
	ldi r30,lo8(D_f_bullet_indoor_pos_adj_ptr_tbl+3)
	ldi r31,hi8(D_f_bullet_indoor_pos_adj_ptr_tbl+3)
	call lpm_y
	mov r24,r0
	mov r23,r24
	ldd r24,Y+16
	andi r24,15
	mov r17,r24
	movw r30,r20
	call lpm_y
	mov r24,r0
	ldd r18,Y+17
	add r24,r18
	std Y+6,r24
	movw r30,r22
	call lpm_y
	mov r24,r0
	ldd r18,Y+18
	add r24,r18
	std Y+5,r24
	ldd r24,Y+15
	subi r24,255
	ldd r18,Y+16
	add r24,r18
	std Y+16,r24
	ret
.L14178:
F_update_s_bullet_indoor_pos:
	call .L14056
	call .L14073
	ldd r24,Y+19
	ldd r18,Y+16
	add r24,r18
	std Y+4,r24
	ldd r24,Y+17
	ldd r18,Y+15
	add r24,r18
	std Y+6,r24
	ldd r24,Y+18
	lsr r24
	ldd r24,Y+20
	brcc .L14193
	subi r24,251
.L14193:
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_s_bullet_pos_mod_tbl)
	ldi r31,hi8(D_s_bullet_pos_mod_tbl)
	call lpm_y
	mov r24,r0
	ldd r18,Y+16
	add r24,r18
	std Y+16,r24
	ldi r30,lo8(D_s_bullet_pos_mod_tbl+1)
	ldi r31,hi8(D_s_bullet_pos_mod_tbl+1)
	call lpm_y_k
	mov r24,r0
	ldd r18,Y+15
	adc r24,r18
	std Y+15,r24
	ret
.L14213:
F_set_indoor_l_bullet_sprite:
	ldd r24,Y+6
	ldi r17,8
.L14215:
	ldi r30,lo8(D_l_bullet_indoor_x_cutoff_tbl-1)
	ldi r31,hi8(D_l_bullet_indoor_x_cutoff_tbl-1)
	call lpm_y
	mov r18,r0
	cp r24,r18
	brcc .L14219
	dec r17
	brne .L14215
.L14219:
	ldi r30,lo8(D_l_bullet_indoor_sprite_code_tbl)
	ldi r31,hi8(D_l_bullet_indoor_sprite_code_tbl)
	call lpm_y
	mov r24,r0
	std Y+0,r24
	ldi r24,64
	cpi r17,4
	brcs .L14225
	ldi r24,0
.L14225:
	std Y+1,r24
	ret
.L14229:
F_dec_bullet_delay_possibly_adv_routine:
	ldd r18,Y+11
	dec r18
	std Y+11,r18
	brne .L14232
	rjmp .L18544
.L14232:
	ret
.L14442:
F_load_bank_6_run_player_bullet_routines:
	rjmp .L13827
.L14445:
F_load_bank_6_check_player_fire:
	ldi r17,6
	rjmp .L13203
.L14448:
F_load_bank_0_exe_all_enemy_routine:
	jmp .L18757
.L14451:
F_load_bank_2_load_screen_enemy_data:
	rjmp .L10867
.L14460:
F_load_bank_3_handle_scroll:
	ldi r17,3
	rjmp .L17554
.L14471:
F_load_bank_2_set_player_sprite:
	ldi r17,2
	rjmp .L10385
.L14474:
F_load_bank_2_set_players_paused_sprite_attr:
	rjmp .L10380
.L14488:
F_load_bank_3_run_end_lvl_sequence_routine:
	rjmp .L12907
.L14593:
F_decrement_delay_timer:
	lds r24,nes_02a
	lds r18,nes_02b
	or r24,r18
	breq .L14602
	lds r18,nes_02a
	dec r18
	sts nes_02a,r18
	brne .L14602
	lds r24,nes_02b
	tst r24
	breq .L14601
	lds r18,nes_02b
	dec r18
	sts nes_02b,r18
.L14601:
	ldi r24,1
	tst r24
.L14602:
	ret
.L14789:
F_add_player_low_score:
	mov r3,r1
.L14793:
F_add_player_score:
	mov r24,r17
	sts nes_002,r24
	lsl r24
	mov r17,r24
	mov r24,r2
	ldi r30,lo8(nes_7e2)
	ldi r31,hi8(nes_7e2)
	call add_y_k
	ld r18,Z
	adc r24,r18
	ldi r30,lo8(nes_7e2)
	ldi r31,hi8(nes_7e2)
	call add_y_k
	st Z,r24
	mov r24,r3
	ldi r30,lo8(nes_7e3)
	ldi r31,hi8(nes_7e3)
	call add_y_k
	ld r18,Z
	adc r24,r18
	brcc .L14805
	ldi r24,255
	ldi r30,lo8(nes_7e2)
	ldi r31,hi8(nes_7e2)
	call add_y
	st Z,r24
.L14805:
	ldi r30,lo8(nes_7e3)
	ldi r31,hi8(nes_7e3)
	call add_y
	st Z,r24
	mov r16,r3
	tst r16
	breq .L14811
	ldi r24,136
	rjmp .L14821
.L14811:
	ldi r30,lo8(nes_03d)
	ldi r31,hi8(nes_03d)
	call add_y
	ld r18,Z
	cp r24,r18
	brcc .Lo3529
	rjmp .L14843
.Lo3529:
	brne .L14817
	ldi r30,lo8(nes_7e2)
	ldi r31,hi8(nes_7e2)
	call add_y
	ld r24,Z
	ldi r30,lo8(nes_03c)
	ldi r31,hi8(nes_03c)
	call add_y
	ld r18,Z
	cp r24,r18
	brcs .L14843
.L14817:
	ldi r30,lo8(nes_03d)
	ldi r31,hi8(nes_03d)
	call add_y
	ld r24,Z
	cpi r24,117
	brcc .L14843
	ldi r24,44
.L14821:
	ldi r30,lo8(nes_03c)
	ldi r31,hi8(nes_03c)
	call add_y
	ld r18,Z
	add r24,r18
	ldi r30,lo8(nes_03c)
	ldi r31,hi8(nes_03c)
	call add_y_k
	st Z,r24
	ldi r24,1
	mov r16,r3
	tst r16
	breq .L14827
	ldi r24,19
.L14827:
	ldi r30,lo8(nes_03d)
	ldi r31,hi8(nes_03d)
	call add_y_k
	ld r18,Z
	adc r24,r18
	brcc .L14831
	ldi r24,255
	ldi r30,lo8(nes_03c)
	ldi r31,hi8(nes_03c)
	call add_y
	st Z,r24
.L14831:
	ldi r30,lo8(nes_03d)
	ldi r31,hi8(nes_03d)
	call add_y
	st Z,r24
	lds r16,nes_002
	call ptr_Y_P
	ldd r18,Y+6
	inc r18
	std Y+6,r18
	ldd r24,Y+6
	cpi r24,99
	brcs .L14838
	ldi r24,99
.L14838:
	std Y+6,r24
	mov r24,r3
	tst r24
	brne .L14843
	ldi r24,32
	call N_play_sound
.L14843:
	ldi r30,lo8(nes_7e3)
	ldi r31,hi8(nes_7e3)
	call add_y
	ld r24,Z
	lds r18,nes_7e1
	cp r24,r18
	brcs .L14854
	brne .L14850
	ldi r30,lo8(nes_7e2)
	ldi r31,hi8(nes_7e2)
	call add_y
	ld r24,Z
	lds r18,nes_7e0
	cp r24,r18
	brcs .L14854
.L14850:
	ldi r30,lo8(nes_7e2)
	ldi r31,hi8(nes_7e2)
	call add_y
	ld r24,Z
	sts nes_7e0,r24
	ldi r30,lo8(nes_7e3)
	ldi r31,hi8(nes_7e3)
	call add_y
	ld r24,Z
	sts nes_7e1,r24
.L14854:
F_score_exit:
	ret
R_level_routine_04:
.L16030:
F_level_routine_04:
	call .L16183
	lds r24,nes_025
	tst r24
	brne .L16045
	lds r24,nes_03b
	tst r24
	brne .L16058
.L16035:
F_check_game_over_run_enemy_logic:
	call .L16470
	lds r24,nes_P+7
	lds r18,nes_P+54
	and r24,r18
	brne .L16046
.L16039:
F_run_level_enemy_logic:
	call .L14460
	call .L14448
	call .L14451
.L16045:
F_level_routine_04_exit:
	ret
.L16046:
F_init_game_over:
	ldi r24,96
	sts nes_029,r24
	ldi r24,10
	rjmp .L16059
.L16050:
F_set_to_level_routine_05:
	sts nes_03b,r1
	ldi r24,5
	call .L16059
	ret
.L16058:
F_set_to_level_routine_08:
	ldi r24,8
.L16059:
F_set_a_as_current_level_routine:
	sts nes_02c,r24
	sts nes_02d,r1
	ret
R_level_routine_08:
.L16147:
F_level_routine_08:
	call .L16035
	lds r24,nes_02c
	cpi r24,10
	breq .L16173
	lds r17,nes_02a
	tst r17
	breq .L16157
	inc r17
	breq .L16173
	call .L14593
	brne .L16173
.L16157:
	ldi r16,1
	ldi r17,0
.L16159:
	call ptr_Y_P
	ldd r24,Y+7
	tst r24
	brne .L16165
	call ptr_Y_P
	ldd r24,Y+9
	cpi r24,1
	brne .L16165
	inc r17
.L16165:
	dec r16
	brpl .L16159
	mov r24,r17
	sts nes_194,r24
	tst r24
	breq .L16173
	ldi r24,70
	call N_play_sound
	lds r18,nes_02c
	inc r18
	sts nes_02c,r18
.L16173:
F_level_routine_exit:
	ret
R_level_routine_09:
.L16174:
F_level_routine_09:
	call .L14488
	call .L16470
	call .L14460
	call .L14448
	ret
R_level_routine_0a:
.L16179:
F_level_routine_0a:
	call .L16039
	lds r18,nes_029
	dec r18
	sts nes_029,r18
	brne .L16173
	rjmp .L16050
.L16183:
F_check_for_pause:
	lds r24,nes_01c
	lds r18,nes_026
	or r24,r18
	lds r18,nes_020
	or r24,r18
	brne .L16203
	lds r24,nes_P+5
	lds r17,nes_025
	tst r17
	brne .L16196
	andi r24,16
	breq .L16203
	ldi r24,1
	sts nes_025,r24
	ldi r24,84
	jmp N_play_sound
.L16196:
	call .L14474
	lds r24,nes_P+5
	andi r24,16
	breq .L16203
	sts nes_025,r1
.L16203:
F_pause_exit_00:
F_pause_exit:
	ret
.L16470:
F_set_frame_scroll_draw_player_bullets:
	call .L16501
	lds r24,nes_073
	cpi r24,2
	brcs .L16475
	ldi r24,0
.L16475:
	sts nes_073,r24
.L16481:
	call .L14442
	ret
.L16501:
F_set_frame_scroll_weapon_strength:
	ldi r24,0
	sts nes_068,r1
	sts nes_P+18,r1
	sts nes_P+65,r1
	sts nes_08e,r1
	sts nes_02f,r1
	lds r17,nes_P+7
	tst r17
	brne .L16510
	ori r24,1
.L16510:
	lds r17,nes_P+54
	tst r17
	brne .L16513
	ori r24,2
.L16513:
F_run_player_invincibility_and_weapon_strength:
	mov r16,r24
	tst r16
	breq .L16527
	dec r16
	sts nes_0df,r16
	mov r24,r16
	andi r24,1
	mov r16,r24
	call .L16588
	lds r24,nes_0df
	cpi r24,2
	brne .L16527
	inc r16
	call .L16588
	call .L16562
.L16527:
F_player_state_routine_03:
	lds r24,nes_02c
	cpi r24,4
	brne .L16561
	lds r24,nes_022
	tst r24
	breq .L16561
	ldi r16,1
.L16533:
	call ptr_Y_P
	ldd r24,Y+7
	tst r24
	brne .L16538
	dec r16
	brpl .L16533
	rjmp .L16561
.L16538:
	ldd r24,Y+5
	andi r24,128
	breq .L16561
	mov r24,r16
	ldi r18,1
	eor r24,r18
	mov r17,r24
	call ptr_Z_P
	ldd r24,Z+6
	tst r24
	breq .L16561
	cpi r24,1
	brne .L16551
	ldd r24,Z+9
	cpi r24,1
	brne .L16561
.L16551:
	call ptr_Z_P
	ldd r24,Z+6
	subi r24,1
	cpi r24,255
	brne .L16557
	ldi r24,0
.L16557:
	call ptr_Z_P
	std Z+6,r24
	call .L17367
	std Y+9,r1
	std Y+7,r1
.L16561:
	ret
.L16562:
F_scroll_player:
.L16580:
	ret
.L16588:
F_handle_invincibility_and_weapon_strength:
	call .L16622
	call ptr_Y_P
	ldd r24,Y+24
	tst r24
	breq .L16593
	ldd r18,Y+24
	dec r18
	std Y+24,r18
	rjmp .L16598
.L16593:
F_set_enemies_to_attack:
	ldd r24,Y+9
	cpi r24,1
	brne .L16598
	ldi r24,1
	sts nes_08e,r24
.L16598:
F_decrement_invincibility_effect:
	ldd r24,Y+25
	tst r24
	breq .L16604
	lds r24,nes_01a
	andi r24,7
	brne .L16604
	ldd r18,Y+25
	dec r18
	std Y+25,r18
.L16604:
	ldd r24,Y+40
	tst r24
	breq .L16607
	ldd r18,Y+40
	dec r18
	std Y+40,r18
.L16607:
F_set_player_weapon_strength:
	std Y+43,r1
	ldd r24,Y+22
	andi r24,7
	mov r17,r24
	ldi r30,lo8(D_weapon_strength)
	ldi r31,hi8(D_weapon_strength)
	call lpm_y
	mov r24,r0
	lds r18,nes_02f
	cp r24,r18
	brcs .L16616
	sts nes_02f,r24
.L16616:
	ret
.L16622:
F_run_player_state_routine:
	lds r17,nes_030
	lds r24,nes_040
	lsl r24
	ldi r30,lo8(D_level_spawn_position_index)
	ldi r31,hi8(D_level_spawn_position_index)
	call lpm_y_k
	mov r24,r0
	brcc .L16628
	ldi r24,3
.L16628:
	mov r20,r24
	call ptr_Y_P
	ldd r24,Y+9
	ldi r30,lo8(T_16630)
	ldi r31,hi8(T_16630)
	jmp dispatch_a
.L16636:
F_player_state_routine_00:
	call .L17369
	mov r24,r16
	lsl r24
	lsl r24
	add r24,r20
	mov r17,r24
	ldi r30,lo8(D_vertical_spawn_position)
	ldi r31,hi8(D_vertical_spawn_position)
	call lpm_y
	mov r24,r0
	std Y+1,r24
	ldi r30,lo8(D_horizontal_spawn_position)
	ldi r31,hi8(D_horizontal_spawn_position)
	call lpm_y
	mov r24,r0
	std Y+2,r24
	ldi r24,1
	std Y+17,r24
.L16666:
	ldi r24,2
	std Y+20,r24
	std Y+36,r1
	ldi r24,128
	std Y+24,r24
	ldd r18,Y+9
	inc r18
	std Y+9,r18
	ret
.L16686:
F_player_state_routine_01:
	call .L16712
	call .L14471
	ldd r24,Y+34
	std Y+33,r24
	ldd r24,Y+30
	tst r24
	brne .L16695
	ldd r24,Y+1
	cpi r24,232
	brcc .L16696
.L16695:
	ret
.L16696:
F_kill_player:
	ldi r24,82
	call N_play_sound
	call .L17093
	std Y+26,r1
	std Y+37,r1
	std Y+42,r1
	std Y+20,r1
	std Y+16,r1
	ldi r24,1
	std Y+27,r24
	ldi r24,253
	std Y+36,r24
	ldi r24,128
	std Y+35,r24
	ldd r18,Y+9
	inc r18
	std Y+9,r18
	ret
.L16712:
F_player_state_routine_01_logic:
	call .L17163
	call .L17188
	call .L14445
	call .L16771
.L16716:
F_auto_scroll_player:
.L16728:
	ret
.L16729:
F_player_state_routine_02:
	call .L16716
	call .L16960
	ldi r30,lo8(D_player_sprite_sequence_tbl)
	ldi r31,hi8(D_player_sprite_sequence_tbl)
	call lpm_y
	mov r24,r0
	std Y+31,r24
	ldd r24,Y+16
	tst r24
	breq .L16738
	ldd r18,Y+16
	dec r18
	std Y+16,r18
	brne .L16766
	rjmp .L17253
.L16738:
	std Y+13,r1
	ldd r24,Y+34
	cpi r24,5
	brcs .L16750
	ldd r24,Y+27
	ori r24,2
	std Y+27,r24
	ldi r24,0
	ldd r18,Y+13
	sub r24,r18
	std Y+13,r24
.L16750:
	ldd r24,Y+36
	tst r24
	brmi .L16764
	cpi r24,2
	brcs .L16764
	ldd r24,Y+30
	cpi r24,1
	breq .L16762
	call .L17209
	breq .L16764
	call .L17146
.L16762:
	ldi r24,64
	std Y+16,r24
.L16764:
	call .L17227
	call .L16777
.L16766:
	rjmp .L14471
.L16771:
F_handle_player_state_calc_x_vel:
	call ptr_Y_P
	ldd r24,Y+41
	tst r24
	brne .L16776
	std Y+13,r1
	std Y+12,r1
.L16776:
	call .L16824
.L16777:
F_calc_player_x_vel:
	call ptr_Y_P
	ldd r24,Y+13
	ldd r18,Y+43
	add r24,r18
	std Y+13,r24
	ldd r24,Y+26
	tst r24
	brpl .Lo4067
	rjmp .L16821
.Lo4067:
	ldd r24,Y+13
	ldd r18,Y+12
	or r24,r18
	brne .Lo4071
	rjmp .L16821
.Lo4071:
	ldd r24,Y+13
	tst r24
	brmi .L16805
	lds r24,nes_03b
	tst r24
	brmi .L16802
	ldi r24,8
	call .L17409
	call .L16960
	ldd r24,Y+2
	ldi r30,lo8(D_level_right_edge_x_pos_tbl)
	ldi r31,hi8(D_level_right_edge_x_pos_tbl)
	call lpm_y
	mov r18,r0
	cp r24,r18
	brcc .L16821
	lds r17,nes_084
	tst r17
	breq .L16802
	lds r17,nes_030
	ldi r30,lo8(D_calc_player_x_vel_lvl_boss_max_x_scroll_tbl)
	ldi r31,hi8(D_calc_player_x_vel_lvl_boss_max_x_scroll_tbl)
	call lpm_y
	mov r18,r0
	cp r24,r18
	brcc .L16821
.L16802:
	call .L17262
	rjmp .L16814
.L16805:
	ldi r24,248
	call .L17409
	lds r24,nes_03b
	tst r24
	brmi .L16814
	call .L16960
	ldd r24,Y+2
	ldi r30,lo8(D_level_left_edge_x_pos_tbl)
	ldi r31,hi8(D_level_left_edge_x_pos_tbl)
	call lpm_y
	mov r18,r0
	cp r24,r18
	brcs .L16821
.L16814:
	ldd r24,Y+10
	ldd r18,Y+12
	add r24,r18
	std Y+10,r24
	ldd r24,Y+2
	ldd r18,Y+13
	adc r24,r18
	std Y+2,r24
.L16821:
	ret
.L16824:
F_handle_player_state:
	ldi r24,3
	std Y+31,r24
	ldd r24,Y+38
	tst r24
	breq .L16833
	std Y+38,r1
	std Y+41,r1
	call .L17070
	rjmp .L16873
.L16833:
	ldd r24,Y+37
	tst r24
	breq .L16836
	rjmp .L17050
.L16836:
	ldd r24,Y+19
	tst r24
	breq .L16839
	rjmp .L16968
.L16839:
	ldd r24,Y+17
	tst r24
	breq .L16842
	rjmp .L16988
.L16842:
	ldd r24,Y+41
	tst r24
	breq .L16845
	rjmp .L17058
.L16845:
	ldd r24,Y+26
	tst r24
	brne .L16893
	ldd r24,Y+5
	andi r24,128
	breq .L16893
	ldd r24,Y+4
	andi r24,7
	cpi r24,4
	brne .L16873
	ldi r24,2
	std Y+31,r24
	call .L17331
	rjmp .L16872
.L16860:
F_walk_off_ledge:
	ldd r24,Y+34
	cpi r24,5
	ldi r24,33
	brcs .L16865
	ldi r24,65
.L16865:
F_set_edge_fall_code:
	std Y+19,r24
	ldd r24,Y+1
	ldi r18,20
	add r24,r18
	brcc .L16871
	ldi r24,255
.L16871:
	std Y+29,r24
.L16872:
F_player_sprite_animation_exit:
	ret
.L16873:
F_set_jump_status_and_y_velocity:
	ldd r24,Y+34
	cpi r24,5
	ldi r24,145
	brcc .L16878
	ldi r24,17
.L16878:
	std Y+17,r24
	std Y+16,r1
	std Y+20,r1
	lds r24,nes_040
	lsr r24
	ldi r24,251
	ldi r17,240
	brcc .L16889
	ldi r24,252
	ldi r17,144
.L16889:
	std Y+36,r24
	mov r24,r17
	std Y+35,r24
	ret
.L16893:
F_handle_d_pad:
	ldd r24,Y+4
	lsr r24
	brcc .Lo4219
	rjmp .L16948
.Lo4219:
	lsr r24
	brcc .Lo4221
	rjmp .L16950
.Lo4221:
	ldi r17,2
	lsr r24
	brcs .L16905
	dec r17
	lsr r24
	brcs .L16908
	dec r17
.L16905:
F_set_sprite_sequence_to_y:
	mov r24,r17
.L16906:
F_set_sprite_sequence_to_a:
	call ptr_Y_P
	std Y+31,r24
	ret
.L16908:
F_d_pad_up_pressed:
	lds r24,nes_040
	lsr r24
	brcc .L16905
	call .L16905
	lds r24,nes_037
	tst r24
	brne .L16918
	ldi r24,48
	std Y+37,r24
	ldi r24,28
	jmp N_play_sound
.L16918:
	mov r8,r16
	mov r24,r16
	ldi r18,1
	eor r24,r18
	mov r16,r24
	call ptr_Y_P
	ldd r24,Y+7
	tst r24
	brne .L16929
	ldd r24,Y+9
	cpi r24,1
	brne .L16945
	ldd r24,Y+17
	tst r24
	brne .L16945
.L16929:
	ldi r16,1
.L16930:
	ldi r24,5
	call ptr_Y_P
	std Y+31,r24
	ldd r24,Y+41
	tst r24
	brne .L16941
	ldi r24,1
	sts nes_073,r24
	std Y+41,r24
	std Y+20,r1
	std Y+16,r1
	call .L17103
.L16941:
	dec r16
	brpl .L16930
	mov r16,r8
	ret
.L16945:
F_set_player_standing_sprite_sequence:
	mov r16,r8
	ldi r24,0
	rjmp .L16906
.L16948:
F_set_player_positive_x_velocity:
	ldi r24,1
	rjmp .L16951
.L16950:
F_set_player_negative_x_velocity:
	ldi r24,255
.L16951:
F_set_player_x_vel_to_a:
	ldd r17,Y+26
	tst r17
	breq .L16958
	mov r20,r24
	ldd r24,Y+4
	andi r24,4
	brne .L16959
	mov r24,r20
.L16958:
	std Y+13,r24
.L16959:
	ret
.L16960:
F_sty_level_screen_type:
	ldi r17,0
	lds r24,nes_040
	inc r17
	lsl r24
	brcs .L16967
	inc r17
.L16967:
	ret
.L16968:
F_set_x_velocity_for_edge_fall_code:
	ldd r24,Y+1
	ldd r18,Y+29
	cp r24,r18
	brcs .L16975
	call .L17209
	breq .L16975
	call .L17146
	rjmp .L17077
.L16975:
	call .L17227
	ldd r24,Y+1
	ldd r18,Y+29
	cp r24,r18
	brcs .L16986
	call .L17040
	breq .L16986
	mov r20,r24
	ldd r24,Y+19
	andi r24,159
	or r24,r20
	std Y+19,r24
.L16986:
	ldd r24,Y+19
	rjmp .L17034
.L16988:
F_handle_jump:
	ldd r24,Y+36
	tst r24
	brmi .L17008
	lds r17,nes_040
.L17003:
	call .L17209
	breq .L17020
	call .L17146
	call .L17026
	rjmp .L17077
.L17008:
	lds r24,nes_03b
	tst r24
	brmi .L17020
	ldd r24,Y+1
	subi r24,10
	mov r17,r24
	ldd r24,Y+2
.L17020:
	call .L17245
.L17025:
	call .L17228
.L17026:
	call .L17040
	breq .L17033
	mov r20,r24
	ldd r24,Y+17
	andi r24,159
	or r24,r20
	std Y+17,r24
.L17033:
	ldd r24,Y+17
.L17034:
F_set_x_velocity_from_a_code:
	lsl r24
	brpl .L17037
	rjmp .L16950
.L17037:
	lsl r24
	brpl .L17049
	rjmp .L16948
.L17040:
F_get_x_velocity_d_pad_code:
	ldi r17,0
	ldd r24,Y+4
	lsr r24
	brcc .L17045
	ldi r17,32
.L17045:
	lsr r24
	brcc .L17048
	ldi r17,64
.L17048:
	mov r24,r17
	tst r24
.L17049:
F_x_velocity_exit:
	ret
.L17050:
F_update_indoor_electrocution:
	ldi r24,1
	std Y+31,r24
	ldd r18,Y+37
	dec r18
	std Y+37,r18
	lds r24,nes_037
	tst r24
	breq .L17057
	std Y+37,r1
.L17057:
	ret
.L17058:
F_indoor_transition_set_pos:
	ldi r24,5
	std Y+31,r24
	ldd r24,Y+11
	ldd r18,Y+14
	add r24,r18
	std Y+11,r24
	ldd r24,Y+1
	ldd r18,Y+15
	adc r24,r18
	std Y+1,r24
	lds r24,nes_073
	cpi r24,2
	brcs .L17076
.L17070:
F_indoor_transition_end:
	std Y+41,r1
	ldd r24,Y+21
	std Y+1,r24
	ldd r24,Y+32
	std Y+2,r24
.L17076:
F_indoor_transition_exit:
	ret
.L17077:
F_player_land_on_ground:
	ldd r24,Y+17
	ldd r18,Y+19
	or r24,r18
	breq .L17086
	std Y+20,r1
	std Y+16,r1
	std Y+29,r1
	ldi r24,3
	call N_play_sound
.L17086:
	ldd r24,Y+34
	cpi r24,5
	ldd r24,Y+45
	andi r24,63
	brcs .L17092
	ori r24,64
.L17092:
	std Y+45,r24
.L17093:
F_init_player_data:
	std Y+17,r1
	std Y+19,r1
	std Y+31,r1
	std Y+35,r1
	std Y+36,r1
	std Y+14,r1
	std Y+15,r1
	ret
.L17103:
F_set_player_advancing_vel:
	mov r10,r1
	ldi r24,88
	call .L17127
	mov r24,r7
	std Y+15,r24
	mov r24,r6
	std Y+14,r24
	ldd r24,Y+1
	std Y+21,r24
	ldd r24,Y+2
	std Y+32,r24
	subi r24,128
	mov r10,r24
	brcc .L17121
	ldi r18,255
	eor r24,r18
	subi r24,255
.L17121:
	call .L17127
	mov r24,r7
	std Y+13,r24
	mov r24,r6
	std Y+12,r24
	ret
.L17127:
F_set_vel_for_speed_code_a:
	mov r7,r24
	mov r6,r1
	ldi r17,7
.L17131:
F_set_vel_for_speed_vars:
	lsr r7
	ror r6
	dec r17
	brne .L17131
	mov r24,r10
	tst r24
	brpl .L17138
	ret
.L17138:
	ldi r24,0
	sub r24,r6
	mov r6,r24
	ldi r24,0
	sbc r24,r7
	mov r7,r24
	ret
.L17146:
F_set_player_landing_y_offset:
	call .L16960
	ldi r30,lo8(D_landing_y_position_tbl)
	ldi r31,hi8(D_landing_y_position_tbl)
	call lpm_y
	mov r24,r0
.L17160:
	std Y+1,r24
	ret
.L17163:
F_set_player_aim_for_input:
	ldi r17,32
	lds r24,nes_P+17
	tst r24
	breq .L17167
	ldi r17,48
.L17167:
	mov r24,r20
	cpi r24,3
	breq .L17175
	ldi r17,0
	ldd r24,Y+33
	cpi r24,5
	brcs .L17175
	ldi r17,16
.L17175:
	mov r20,r17
	call ptr_Y_P
	ldd r24,Y+4
	andi r24,15
	add r24,r20
	mov r17,r24
	ldi r30,lo8(D_d_pad_player_aim_tbl)
	ldi r31,hi8(D_d_pad_player_aim_tbl)
	call lpm_y
	mov r24,r0
	std Y+34,r24
	ret
.L17188:
F_check_player_ledge:
	ldd r24,Y+28
	tst r24
	brne .L17202
	ldd r24,Y+26
	ldd r18,Y+17
	or r24,r18
	ldd r18,Y+19
	or r24,r18
	ldd r18,Y+41
	or r24,r18
	brne .L17204
	ldd r24,Y+46
	lsr r24
	brcs .L17202
	call .L17209
	breq .L17208
.L17202:
	std Y+19,r1
.L17204:
	ret
.L17208:
F_jmp_walk_off_ledge:
	rjmp .L16860
.L17209:
F_get_player_bg_collision_code:
	lds r24,nes_040
	tst r24
	brmi .L17221
.L17219:
	ldi r24,160
	rjmp .L17222
.L17221:
	ldi r24,200
.L17222:
	ldd r18,Y+1
	cp r24,r18
	ldi r24,1
	brcc .Ls17224
	tst r24
	rjmp .L17226
.Ls17224:
	ldi r24,0
	tst r24
.L17226:
	ret
.L17227:
F_apply_gravity_set_y_pos:
	call .L17245
.L17228:
F_player_jumping_set_y_pos:
	ldd r24,Y+36
	lsl r24
	ldi r24,0
	brcc .L17233
	ldi r24,255
.L17233:
	mov r20,r24
	ldd r24,Y+11
	ldd r18,Y+35
	add r24,r18
	std Y+11,r24
	ldd r24,Y+1
	ldd r18,Y+36
	adc r24,r18
	std Y+1,r24
	ldd r24,Y+30
	adc r24,r20
	std Y+30,r24
	ret
.L17245:
F_apply_gravity:
	ldd r24,Y+35
	ldi r18,35
	add r24,r18
	std Y+35,r24
	ldd r24,Y+36
	ldi r18,0
	adc r24,r18
	std Y+36,r24
	ret
.L17253:
F_init_player_dec_num_lives:
	call .L17367
	std Y+9,r1
	ldd r24,Y+6
	tst r24
	breq .L17259
	ldd r18,Y+6
	dec r18
	std Y+6,r18
	ret
.L17259:
	ldi r24,1
	std Y+7,r24
	ret
.L17262:
F_set_frame_scroll_if_appropriate:
.L17304:
	ret
.L17331:
F_can_player_drop_down:
	lds r24,nes_058
	cpi r24,255
	breq .L17336
.L17336:
	ldd r24,Y+1
	subi r24,240
F_check_collision_below:
	mov r17,r24
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	mov r20,r24
	ldd r24,Y+2
.L17348:
	inc r20
	mov r24,r20
	cpi r24,14
	brcc .L17364
	mov r24,r11
	andi r24,192
	mov r13,r24
	mov r24,r11
	subi r24,252
	andi r24,63
	or r24,r13
	mov r17,r24
	rjmp .L17348
.L17364:
F_can_player_drop_down_exit:
	ret
.L17367:
F_init_player_and_weapon:
	std Y+22,r1
.L17369:
F_init_player_attributes:
	std Y+0,r1
	std Y+1,r1
	std Y+2,r1
	std Y+3,r1
	std Y+10,r1
	std Y+11,r1
	std Y+12,r1
	std Y+13,r1
	std Y+14,r1
	std Y+15,r1
	std Y+16,r1
	std Y+17,r1
	std Y+18,r1
	std Y+19,r1
	std Y+20,r1
	std Y+21,r1
	std Y+23,r1
	std Y+24,r1
	std Y+25,r1
	std Y+26,r1
	std Y+27,r1
	std Y+28,r1
	std Y+29,r1
	std Y+30,r1
	std Y+31,r1
	std Y+32,r1
	std Y+33,r1
	std Y+34,r1
	std Y+35,r1
	std Y+36,r1
	std Y+37,r1
	std Y+38,r1
	std Y+39,r1
	std Y+40,r1
	std Y+41,r1
	std Y+44,r1
	std Y+45,r1
	std Y+46,r1
	ret
.L17409:
F_check_player_solid_bg_collision:
	ldd r18,Y+2
	add r24,r18
	mov r22,r24
	ldi r17,11
	ldd r24,Y+44
	cpi r24,23
	brne .L17417
	ldi r17,0
.L17417:
	mov r20,r17
	ldd r24,Y+30
	tst r24
	brne .L17426
	ldd r24,Y+1
	sub r24,r20
	brcs .L17426
	cpi r24,16
	brcc .L17427
.L17426:
	ldi r24,10
.L17427:
	mov r21,r24
	call .L17209
	brne .L17434
	ldd r24,Y+17
	lsr r24
	ldi r24,27
	brcs .L17437
.L17434:
	ldi r24,10
	add r24,r20
.L17437:
	mov r20,r24
	mov r24,r21
	lds r18,nes_0fc
	add r24,r18
	andi r24,15
	mov r23,r24
	ldi r24,16
	sub r24,r23
	mov r23,r24
	mov r24,r22
	mov r17,r21
.L17451:
	mov r24,r23
	cp r24,r20
	brcc .L17469
	subi r24,240
	mov r23,r24
	mov r24,r11
	andi r24,192
	mov r13,r24
	mov r24,r11
	subi r24,252
	andi r24,63
	or r24,r13
	mov r17,r24
	rjmp .L17451
.L17469:
	ret
.L17554:
F_handle_scroll:
.L17557:
.L17688:
F_handle_indoor_scroll:
	lds r24,nes_037
	tst r24
	brmi .Lo4811
	rjmp .L17737
.Lo4811:
	lds r24,nes_061
	tst r24
	brpl .Lo4814
	rjmp .L17738
.Lo4814:
	breq .Lo4815
	rjmp .L17728
.Lo4815:
	lds r24,nes_073
	tst r24
	brne .Lo4818
	rjmp .L17736
.Lo4818:
	sts nes_060,r1
	sts nes_062,r1
	sts nes_066,r1
	ldi r24,32
	sts nes_061,r24
	lds r24,nes_063
	ldi r18,4
	eor r24,r18
	sts nes_063,r24
	lds r24,nes_067
	ldi r18,4
	eor r24,r18
	sts nes_067,r24
	lds r24,nes_064
	lds r18,nes_048
	cp r24,r18
	brne .L17722
	lds r24,nes_065
	cpi r24,3
	brne .L17722
	ldi r17,0
.L17714:
	ldi r30,lo8(D_level_2_4_boss_graphics_data)
	ldi r31,hi8(D_level_2_4_boss_graphics_data)
	call lpm_y
	mov r24,r0
	ldi r30,lo8(nes_042)
	ldi r31,hi8(nes_042)
	call add_y
	st Z,r24
	inc r17
	cpi r17,6
	brne .L17714
	lds r24,nes_030
	lsr r24
	rjmp .L17727
.L17722:
	lds r24,nes_064
	lsl r24
	lsl r24
	lds r18,nes_065
	sec
	adc r24,r18
.L17727:
	call N_load_supertiles_screen_indexes
.L17728:
	call N_load_column_of_tiles_to_cpu_buffer
	call N_write_col_attribute_to_cpu_memory
	lds r18,nes_060
	inc r18
	sts nes_060,r18
	lds r18,nes_062
	inc r18
	sts nes_062,r18
	lds r18,nes_061
	dec r18
	sts nes_061,r18
	brne .L17736
	ldi r24,128
	sts nes_061,r24
.L17736:
	ret
.L17737:
	jmp N_animate_indoor_fence
.L17738:
	sts nes_061,r1
	lds r18,nes_073
	inc r18
	sts nes_073,r18
	lds r18,nes_065
	inc r18
	sts nes_065,r18
	lds r24,nes_065
	cpi r24,4
	brne .L17773
	lds r18,nes_P+38
	inc r18
	sts nes_P+38,r18
	lds r18,nes_P+85
	inc r18
	sts nes_P+85,r18
	sts nes_037,r1
	sts nes_065,r1
	sts nes_082,r1
	lds r18,nes_064
	inc r18
	sts nes_064,r18
	lds r24,nes_064
	lds r18,nes_058
	cp r24,r18
	brne .L17769
	ldi r24,128
	sts nes_040,r24
	call N_load_alternate_graphics
	call N_init_APU_channels
	lds r24,nes_030
	lsr r24
	ori r24,8
	call N_load_A_offset_graphic_data
	ldi r24,66
	call N_play_sound
	ldi r24,177
	sts nes_0ff,r24
	ldi r24,224
	sts nes_0fc,r24
.L17769:
	ldi r24,12
	sts nes_074,r24
.L17773:
	lds r24,nes_0ff
	ldi r18,1
	eor r24,r18
	sts nes_0ff,r24
	ret
.L18303:
F_check_players_collision:
	ldi r16,1
.L18304:
	lds r17,nes_083
	call ptr_Y_P
	ldd r24,Y+9
	cpi r24,1
	breq .Lo4941
	rjmp .L18368
.Lo4941:
	lds r24,nes_040
	lsr r24
	brcc .L18318
	call ptr_Z_E
	ldd r24,Z+11
	cpi r24,1
	brne .L18342
	ldd r24,Y+31
	cpi r24,2
	brne .L18342
	rjmp .L18368
.L18318:
	call ptr_Z_E
	ldd r24,Z+18
	lsl r24
	brpl .L18342
	lsl r24
	brpl .L18335
	ldd r24,Z+1
	ldd r18,Y+1
	sub r24,r18
	brcs .L18331
	cpi r24,8
	ldd r24,Z+18
	andi r24,239
	brcc .L18333
.L18331:
	call ptr_Z_E
	ldd r24,Z+18
	ori r24,16
.L18333:
	call ptr_Z_E_k
	std Z+18,r24
	brne .L18342
.L18335:
	ldd r24,Y+17
	tst r24
	breq .L18342
	ldd r24,Y+36
	tst r24
	brmi .L18368
	cpi r24,1
	brcs .L18368
.L18342:
	ldi r17,0
	ldd r24,Y+26
	tst r24
	breq .L18349
	ldd r24,Y+4
	andi r24,4
	brne .L18368
	rjmp .L18357
.L18349:
	inc r17
	ldd r24,Y+17
	tst r24
	brne .L18357
	inc r17
	ldd r24,Y+44
	cpi r24,23
	breq .L18357
	inc r17
.L18357:
	call .L18574
	call ptr_Y_P
	ldd r24,Y+1
	sub r24,r20
	cp r24,r22
	brcc .L18368
	ldd r24,Y+2
	sub r24,r21
	cp r24,r23
	brcs .L18400
.L18368:
	dec r16
	brmi .L18371
	rjmp .L18304
.L18371:
	lds r16,nes_083
	ret
.L18373:
	ldd r24,Y+1
	ldd r18,Y+29
	cp r24,r18
	brcs .L18368
	ldi r24,1
	call ptr_Z_E
	std Z+15,r24
	ldd r24,Z+10
	ldd r18,Z+6
	add r24,r18
	ldd r24,Z+9
	ldi r18,0
	adc r24,r18
	ldd r18,Y+43
	add r24,r18
	std Y+43,r24
	ldd r24,Z+18
	lsl r24
	lsl r24
	lsl r24
	ldi r24,228
	brcc .L18393
	ldi r24,232
.L18393:
	call ptr_Z_E
	ldd r18,Z+1
	add r24,r18
	std Y+1,r24
	ldi r24,1
	std Y+28,r24
	call .L17077
	rjmp .L18368
.L18400:
	lds r17,nes_083
	call ptr_Z_E
	ldd r24,Z+2
	ldd r18,Y+2
	sub r24,r18
	brcc .L18407
	ldi r18,255
	eor r24,r18
	subi r24,255
.L18407:
	cpi r24,128
	brcc .L18368
	call ptr_Z_E
	ldd r24,Z+18
	lsl r24
	brpl .L18414
	andi r24,32
	breq .L18373
.L18414:
	call ptr_Z_E
	ldd r24,Z+11
	tst r24
	breq .L18436
	ldd r24,Y+24
	tst r24
	breq .Lo5081
	rjmp .L18368
.Lo5081:
	ldd r24,Y+25
	tst r24
	brne .L18426
	call .L16696
	call ptr_Z_E
	ldd r24,Z+11
	cpi r24,1
	brne .Lo5089
	rjmp .L18477
.Lo5089:
	lds r16,nes_083
	ret
.L18426:
	mov r13,r16
	lds r16,nes_083
	call ptr_Y_E
	ldd r24,Y+16
	tst r24
	breq .L18435
	cpi r24,240
	brcc .L18435
	std Y+16,r1
	call .L19126
.L18435:
	ret
.L18436:
F_pick_up_weapon_item:
	mov r8,r16
	ldi r24,10
	mov r2,r24
	mov r24,r16
	mov r17,r24
	call .L14789
	mov r16,r8
	lds r17,nes_083
	ldi r24,31
	call N_play_sound
	call ptr_Z_E
	ldd r24,Z+19
	andi r24,7
	breq .L18463
	cpi r24,5
	brcs .L18467
	breq .L18456
	call .L19232
	ldi r24,32
	sts nes_07d,r24
	rjmp .L18477
.L18456:
	ldi r24,128
.L18461:
	call ptr_Y_P
	std Y+25,r24
	rjmp .L18477
.L18463:
	ldi r24,16
	mov r20,r24
	ldi r17,255
	rjmp .L18473
.L18467:
	ldi r17,240
	mov r20,r24
	call ptr_Y_P
	ldd r18,Y+22
	eor r24,r18
	andi r24,15
	breq .L18473
	ldi r17,224
.L18473:
	mov r24,r17
	call ptr_Y_P
	ldd r18,Y+22
	and r24,r18
	or r24,r20
	std Y+22,r24
.L18477:
F_remove_current_enemy:
	lds r16,nes_083
	rjmp .L18989
.L18479:
F_bullet_enemy_collision_test:
	ldd r24,Y+18
	andi r24,48
	lsl r24
	lsl r24
	mov r8,r24
	ldi r17,4
	call .L18574
	ldi r16,15
.L18487:
	call ptr_Y_B
	ldd r24,Y+0
	tst r24
	breq .L18511
	ldd r24,Y+13
	cpi r24,1
	brne .L18511
	lds r24,nes_040
	lsr r24
	brcs .Ls18494
	clc
	rjmp .L18503
.Ls18494:
	mov r17,r8
	tst r17
	brpl .L18500
	ldd r24,Y+2
	tst r24
	brpl .Ls18498
	sec
	rjmp .L18503
.Ls18498:
	rjmp .L18511
.L18500:
	ldd r24,Y+11
	cpi r24,2
	brcc .L18511
	clc
.L18503:
	ldd r24,Y+5
	rol r0
	com r0
	ror r0
	sbc r24,r20
	cp r24,r22
	brcc .L18511
	ldd r24,Y+6
	sec
	sbc r24,r21
	cp r24,r23
	brcs .L18515
.L18511:
	dec r16
	brpl .L18487
	lds r16,nes_083
	ret
.L18515:
	lds r17,nes_083
	call ptr_Z_E
	ldd r24,Z+2
	ldd r18,Y+6
	sub r24,r18
	brcc .L18522
	ldi r18,255
	eor r24,r18
	subi r24,255
.L18522:
	cpi r24,128
	brcc .L18511
	ldd r24,Y+14
	call .L18549
	call ptr_Y_B
	ldd r24,Y+2
	cpi r24,5
	brne .L18541
	mov r20,r16
	mov r24,r16
	ldi r16,0
	cpi r24,10
	brcs .L18535
	ldi r16,10
.L18535:
	call ptr_Y_B
	ldd r24,Y+13
	cpi r24,1
	breq .L18541
	inc r16
	cp r16,r20
	brne .L18535
.L18541:
	call .L18544
	lds r16,nes_083
	ret
.L18544:
F_set_bullet_routine_to_2:
	ldi r24,2
	call ptr_Y_B
	std Y+13,r24
	ldi r24,6
	std Y+11,r24
	ret
.L18549:
F_bullet_collision_logic:
	mov r13,r24
	mov r9,r16
	lds r17,nes_083
	call ptr_Z_E
	ldd r24,Z+16
	tst r24
	breq .L18572
	cpi r24,240
	brcc .L18572
	sec
	sbci r24,0
	brcs .Ls18557
	tst r24
	rjmp .L18559
.Ls18557:
	ldi r24,0
	tst r24
.L18559:
	call ptr_Z_E_k
	std Z+16,r24
	brne .L18565
	lds r16,nes_083
	call .L19126
	mov r16,r9
	ret
.L18565:
	call ptr_Z_E
	ldd r24,Z+18
	andi r24,4
	breq .L18572
	ldd r24,Z+13
	mov r17,r24
	ldi r30,lo8(D_bullet_hit_sound_tbl)
	ldi r31,hi8(D_bullet_hit_sound_tbl)
	call lpm_y
	mov r24,r0
	call N_play_sound
.L18572:
	ret
.L18574:
F_set_enemy_collision_box:
	mov r9,r16
	lds r16,nes_083
	mov r24,r17
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_collision_box_codes_tbl)
	ldi r31,hi8(D_collision_box_codes_tbl)
	call lpm_y
	mov r24,r0
	mov r6,r24
	ldi r30,lo8(D_collision_box_codes_tbl+1)
	ldi r31,hi8(D_collision_box_codes_tbl+1)
	call lpm_y
	mov r24,r0
	mov r7,r24
	call ptr_Y_E
	ldd r24,Y+17
	andi r24,15
	cpi r24,15
	breq .L18606
	lsl r24
	lsl r24
	mov r17,r24
	ldd r24,Y+1
	movw r30,r6
	call lpm_y
	mov r18,r0
	add r24,r18
	mov r20,r24
	inc r17
	ldd r24,Y+2
	movw r30,r6
	call lpm_y
	mov r18,r0
	add r24,r18
	mov r21,r24
	inc r17
	movw r30,r6
	call lpm_y
	mov r24,r0
	mov r22,r24
	inc r17
	movw r30,r6
	call lpm_y
	mov r24,r0
	mov r23,r24
	mov r16,r9
	ret
.L18606:
	ldd r24,Y+19
	lsl r24
	lsl r24
	ldd r24,Y+20
	brcc .L18613
	ldi r18,255
	eor r24,r18
	subi r24,255
.L18613:
	subi r24,248
	mov r12,r24
	mov r24,r17
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_collision_code_f_base_tbl)
	ldi r31,hi8(D_collision_code_f_base_tbl)
	call lpm_y
	mov r24,r0
	mov r20,r24
	ldi r30,lo8(D_collision_code_f_base_tbl+1)
	ldi r31,hi8(D_collision_code_f_base_tbl+1)
	call lpm_y
	mov r24,r0
	mov r21,r24
	ldi r30,lo8(D_collision_code_f_base_tbl+2)
	ldi r31,hi8(D_collision_code_f_base_tbl+2)
	call lpm_y
	mov r24,r0
	mov r22,r24
	ldi r30,lo8(D_collision_code_f_base_tbl+3)
	ldi r31,hi8(D_collision_code_f_base_tbl+3)
	call lpm_y
	mov r24,r0
	mov r23,r24
	ldd r24,Y+19
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	andi r24,12
	mov r17,r24
	ldi r30,lo8(D_collision_code_f_adj_tbl)
	ldi r31,hi8(D_collision_code_f_adj_tbl)
	call lpm_y
	mov r24,r0
	call .L18660
	add r24,r20
	ldd r18,Y+1
	add r24,r18
	mov r20,r24
	ldi r30,lo8(D_collision_code_f_adj_tbl+1)
	ldi r31,hi8(D_collision_code_f_adj_tbl+1)
	call lpm_y
	mov r24,r0
	call .L18660
	add r24,r21
	ldd r18,Y+2
	add r24,r18
	mov r21,r24
	ldi r30,lo8(D_collision_code_f_adj_tbl+2)
	ldi r31,hi8(D_collision_code_f_adj_tbl+2)
	call lpm_y
	mov r24,r0
	call .L18660
	add r24,r22
	mov r22,r24
	ldi r30,lo8(D_collision_code_f_adj_tbl+3)
	ldi r31,hi8(D_collision_code_f_adj_tbl+3)
	call lpm_y
	mov r24,r0
	call .L18660
	add r24,r23
	mov r23,r24
	mov r16,r9
	ret
.L18660:
	cpi r24,254
	brcs .L18667
	lsr r24
	mov r24,r12
	brcs .L18667
	ldi r18,255
	eor r24,r18
	subi r24,255
.L18667:
	ret
.L18757:
F_exe_all_enemy_routine:
	sts nes_P+28,r1
	sts nes_P+75,r1
	ldi r16,15
.L18761:
F_exe_enemy_routine_loop:
	call ptr_Y_E
	ldd r24,Y+4
	tst r24
	breq .L18782
	sts nes_083,r16
	lsl r24
	mov r4,r24
	call N_exe_enemy_routine
	ldd r24,Y+0
	tst r24
	breq .L18782
	lds r24,nes_040
	lsr r24
	brcc .L18775
	ldd r24,Y+1
	cpi r24,156
	brcs .L18779
.L18775:
	ldd r24,Y+18
	lsr r24
	brcs .L18779
	call .L18303
.L18779:
	call ptr_Y_E
	ldd r24,Y+18
	tst r24
	brmi .L18782
	call .L18479
.L18782:
F_advance_enemy:
	dec r16
	brpl .L18761
	ret
.L18898:
F_wall_core_routine_05:
	call .L18906
	std Y+15,r1
	ret
.L18902:
F_boss_defeated_routine:
	call N_init_APU_channels
	ldi r24,87
	call .L19360
	call .L19232
.L18906:
F_enemy_routine_init_explosion:
	call ptr_Y_E
	ldd r24,Y+18
	ori r24,129
	rjmp .L18914
.L18909:
F_mortar_shot_routine_03:
	ldi r24,13
	std Y+17,r24
	ldd r24,Y+18
	andi r24,190
	ori r24,128
.L18914:
F_explosion_sound_hide_enemy:
	std Y+18,r24
	andi r24,2
	breq .L18919
	ldi r24,25
	call N_play_sound
.L18919:
	ldd r24,Y+3
	andi r24,252
	ori r24,6
	std Y+3,r24
	ldd r24,Y+0
	tst r24
	brne .L18926
	rjmp .L18989
.L18926:
	ldi r24,255
	std Y+15,r24
	ldi r24,1
	std Y+0,r24
	call .L19057
	ldi r24,1
F_set_enemy_delay_adv_routine:
	std Y+12,r24
.L18933:
F_advance_enemy_routine:
	call ptr_Y_E
	ldd r24,Y+4
	tst r24
	brne .Lo5533
	rjmp .L18991
.Lo5533:
	ldd r18,Y+4
	inc r18
	std Y+4,r18
	ret
.L18942:
F_roller_routine_04:
	ldi r24,3
	ldi r17,2
	rjmp .L18954
.L18945:
F_shared_enemy_routine_03:
	ldi r24,2
	ldi r17,3
	rjmp .L18954
.L18948:
F_enemy_routine_explosion:
	ldd r24,Y+18
	ldi r17,3
	andi r24,8
	breq .L18953
	inc r17
.L18953:
	ldi r24,0
.L18954:
F_show_explosion_a:
	mov r20,r17
	mov r21,r24
	call .L19057
	ldd r24,Y+4
	tst r24
	breq .L18987
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L18987
	ldd r18,Y+15
	inc r18
	std Y+15,r18
	ldd r17,Y+15
	cp r17,r20
	brcc .L18933
	inc r17
	cp r17,r20
	brcs .L18969
	call .L19374
.L18969:
	ldi r24,10
	std Y+12,r24
	mov r17,r21
	tst r17
	brne .L18977
	ldd r24,Y+18
	andi r24,8
	breq .L18977
	inc r17
.L18977:
	mov r24,r17
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_explosion_type_ptr_tbl)
	ldi r31,hi8(D_explosion_type_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r22,r24
	ldi r30,lo8(D_explosion_type_ptr_tbl+1)
	ldi r31,hi8(D_explosion_type_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	mov r23,r24
	ldd r17,Y+15
	movw r30,r22
	call lpm_y
	mov r24,r0
	std Y+0,r24
.L18987:
F_enemy_routine_explosion_exit:
	ret
.L18988:
F_enemy_routine_remove_enemy:
	call .L19057
.L18989:
F_remove_enemy:
	call ptr_Y_E
	std Y+4,r1
.L18991:
F_set_sprite_0:
	std Y+0,r1
	ret
.L18994:
F_shared_enemy_routine_clear_sprite:
	call .L18991
	rjmp .L18933
.L18996:
F_set_enemy_routine_to_a:
	ldd r17,Y+4
	tst r17
	breq .L18991
	std Y+4,r24
	ret
.L19008:
F_update_enemy_pos:
	rjmp .L19017
.L19013:
F_update_enemy_x_pos_rem_off_screen:
	call .L19102
	cpi r24,8
	brcs .L19023
.L19016:
F_apply_vel_exit:
	ret
.L19017:
F_update_enemy_x_pos_rem_if_off_screen:
	call .L19097
	cpi r24,8
	brcs .L19023
F_set_enemy_y_vel_rem_off_screen:
	call .L19089
	cpi r24,232
	brcs .L19016
.L19023:
F_jmp_remove_enemy:
	rjmp .L18989
.L19040:
F_remove_enemy_far:
	rjmp .L18989
.L19057:
F_add_scroll_to_enemy_pos:
.L19066:
F_add_horizontal_scroll:
	ldd r24,Y+2
	lds r18,nes_068
	sub r24,r18
	std Y+2,r24
	cpi r24,8
	brcs .L19040
	ret
.L19080:
F_set_enemy_x_velocity_to_0:
	std Y+10,r1
	std Y+9,r1
	ret
.L19089:
F_update_enemy_y_pos:
	ldd r24,Y+5
	ldd r18,Y+8
	add r24,r18
	std Y+5,r24
	ldd r24,Y+1
	ldd r18,Y+7
	adc r24,r18
	std Y+1,r24
	ret
.L19097:
F_update_enemy_x_pos_with_scroll:
	call .L19102
	lds r18,nes_068
	sub r24,r18
	std Y+2,r24
	ret
.L19102:
F_update_enemy_x_pos:
	ldd r24,Y+6
	ldd r18,Y+10
	add r24,r18
	std Y+6,r24
	ldd r24,Y+2
	ldd r18,Y+9
	adc r24,r18
	std Y+2,r24
	ret
.L19110:
F_reverse_enemy_x_direction:
	ldi r24,0
	ldd r18,Y+10
	sub r24,r18
	std Y+10,r24
	ldi r24,0
	ldd r18,Y+9
	sbc r24,r18
	std Y+9,r24
	ret
.L19126:
F_add_enemy_score_set_enemy_routine:
	call ptr_Y_E
	ldd r24,Y+17
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	mov r17,r24
	cpi r17,10
	brne .L19141
	ldi r24,136
	mov r2,r24
	ldi r24,19
	mov r3,r24
	mov r17,r13
	call .L14793
	rjmp .L19146
.L19141:
	ldi r30,lo8(D_score_codes_tbl)
	ldi r31,hi8(D_score_codes_tbl)
	call lpm_y
	mov r24,r0
	tst r24
	breq .L19146
	mov r2,r24
	mov r17,r13
	call .L14789
.L19146:
	lds r16,nes_083
	call ptr_Y_E
	ldd r24,Y+17
	andi r24,15
	std Y+17,r24
.L19150:
F_set_destroyed_enemy_routine:
	ldd r24,Y+11
	cpi r24,16
	ldi r17,16
	brcs .L19157
	lds r24,nes_030
	lsl r24
	mov r17,r24
.L19157:
	ldi r30,lo8(D_enemy_destroyed_routine_ptr_tbl)
	ldi r31,hi8(D_enemy_destroyed_routine_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r20,r24
	ldi r30,lo8(D_enemy_destroyed_routine_ptr_tbl+1)
	ldi r31,hi8(D_enemy_destroyed_routine_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	mov r21,r24
	ldd r24,Y+11
	lsr r24
	mov r17,r24
	movw r30,r20
	call lpm_y_k
	mov r24,r0
	brcs .L19170
	lsr r24
	lsr r24
	lsr r24
	lsr r24
.L19170:
	andi r24,15
	ldd r18,Y+4
	cp r24,r18
	brcs .L19174
	std Y+4,r24
.L19174:
	ret
.L19232:
F_destroy_all_enemies:
	mov r8,r16
	ldi r16,15
.L19234:
	call ptr_Y_E
	ldd r24,Y+4
	tst r24
	breq .L19250
	ldd r24,Y+0
	tst r24
	breq .L19250
	ldd r24,Y+11
	cpi r24,2
	breq .L19250
	cpi r24,3
	breq .L19250
	ldd r24,Y+16
	cpi r24,240
	breq .L19250
	call .L19150
	ldd r24,Y+19
	ori r24,128
	std Y+19,r24
.L19250:
	dec r16
	brpl .L19234
	mov r16,r8
	ret
.L19254:
F_remove_all_enemies:
	mov r8,r16
	ldi r16,15
.L19256:
	call .L18989
	dec r16
	brpl .L19256
	ret
.L19332:
F_create_explosion_89:
	ldi r24,137
	mov r22,r24
	ldi r24,9
	rjmp .L19341
.L19336:
F_create_two_explosion_89:
	ldi r24,137
.L19339:
F_create_explosion_a:
	mov r22,r24
	ldi r24,6
.L19341:
F_create_explosion_sequence:
	mov r23,r24
	mov r8,r16
	call .L19719
	brne .L19358
	ldi r24,2
	call ptr_Y_E
	std Y+11,r24
	call .L19769
	mov r24,r23
	std Y+4,r24
	ldi r24,1
	std Y+0,r24
	mov r24,r22
	std Y+18,r24
	mov r24,r20
	std Y+1,r24
	mov r24,r21
	std Y+2,r24
.L19358:
	mov r16,r8
	ret
.L19360:
F_level_boss_defeated:
	call N_play_sound
	ldi r24,255
	sts nes_02a,r24
	ldi r24,1
	sts nes_03b,r24
	ret
.L19366:
F_set_delay_remove_enemy:
	sts nes_02a,r24
	sts nes_02b,r1
	rjmp .L18989
.L19374:
F_disable_enemy_collision:
	ldi r24,129
F_enemy_state_width_or_a:
	ldd r18,Y+18
	or r24,r18
	brne .L19383
F_enable_enemy_player_collision_check:
	ldi r24,254
	rjmp .L19382
.L19379:
F_enable_bullet_enemy_collision:
	ldi r24,127
	rjmp .L19382
.L19381:
F_enable_enemy_collision:
	ldi r24,126
.L19382:
F_enemy_state_width_and_a:
	ldd r18,Y+18
	and r24,r18
.L19383:
F_set_enemy_state_width_to_a:
	std Y+18,r24
	ret
.L19393:
F_set_08_09_to_enemy_pos:
	ldi r24,0
	mov r17,r24
.L19395:
F_add_with_enemy_pos:
	call ptr_Y_E
	ldd r18,Y+2
	add r24,r18
	mov r21,r24
	mov r24,r17
	ldd r18,Y+1
	add r24,r18
	mov r20,r24
	ret
.L19404:
F_add_a_to_enemy_y_fract_vel:
	ldd r18,Y+8
	add r24,r18
	std Y+8,r24
	ldd r24,Y+7
	ldi r18,0
	adc r24,r18
	std Y+7,r24
	ret
.L19411:
F_generate_enemy_a:
	mov r22,r24
F_generate_enemy_at_pos:
	mov r20,r1
	mov r21,r1
	mov r24,r16
	mov r17,r24
	call .L19719
	brne .L19436
	mov r24,r22
	call ptr_Y_E
	std Y+11,r24
	call .L19769
	call ptr_Z_E
	ldd r24,Z+1
	add r24,r20
	std Y+1,r24
	ldd r24,Z+2
	add r24,r21
	std Y+2,r24
	lds r16,nes_083
	ret
.L19436:
	lds r16,nes_083
	ret
.L19454:
F_update_nametable_tiles_set_delay:
	call .L19503
	rjmp .L19457
.L19456:
F_draw_enemy_supertile_a_set_delay:
	call .L19461
.L19457:
F_update_nametable_set_anim_delay_exit:
	brcs .Ls19457
	clc
	rjmp .L19460
.Ls19457:
	ldi r24,1
	call ptr_Y_E
	std Y+12,r24
	sec
.L19460:
	ret
.L19461:
F_draw_enemy_supertile_a:
	mov r8,r24
F_draw_enemy_supertile_10:
	ldd r24,Y+1
	subi r24,12
	brcs .L19517
	mov r17,r24
	ldd r24,Y+2
	subi r24,12
	brcs .L19517
	call N_load_bank_3_update_nametable_supertile
	lds r16,nes_083
	ret
.L19503:
F_update_enemy_nametable_tiles_no_palette:
	ori r24,128
.L19504:
F_update_enemy_nametable_tiles:
	mov r8,r24
	ldd r24,Y+1
	subi r24,4
	brcs .L19517
	mov r17,r24
	ldd r24,Y+2
	subi r24,4
	brcs .L19517
	call N_load_bank_3_update_nametable_tiles
	lds r16,nes_083
	ret
.L19517:
F_nametable_update_exit:
	lds r16,nes_083
	clc
	ret
.L19622:
F_player_enemy_x_dist:
	lds r24,nes_P+2
	ldd r18,Y+2
	sub r24,r18
	brcc .L19628
	ldi r18,255
	eor r24,r18
	subi r24,255
.L19628:
	mov r20,r24
	lds r24,nes_P+49
	ldd r18,Y+2
	sub r24,r18
.L19643:
F_lda_closer_distance:
	brcc .L19646
	ldi r18,255
	eor r24,r18
	subi r24,255
.L19646:
	mov r21,r24
	ldi r17,254
	lds r24,nes_P+9
	cpi r24,1
	breq .L19652
	mov r20,r17
.L19652:
	ldi r17,255
	lds r24,nes_P+56
	cpi r24,1
	breq .L19657
	mov r21,r17
.L19657:
	mov r24,r21
	ldi r17,1
	cp r24,r20
	brcs .L19663
	dec r17
.L19663:
	ret
.L19664:
F_find_far_segment_for_x_pos:
	mov r24,r21
.L19665:
F_find_far_segment_for_a:
	ldi r17,6
.L19666:
	ldi r30,lo8(D_far_segment_code_tbl)
	ldi r31,hi8(D_far_segment_code_tbl)
	call lpm_y
	mov r18,r0
	cp r24,r18
	brcs .L19673
	dec r17
	brmi .L19671
	rjmp .L19666
.L19671:
	ldi r24,0
	ret
.L19673:
	mov r24,r17
	ret
.L19676:
F_set_enemy_falling_arc_pos:
	ldd r24,Y+21
	ldd r18,Y+23
	add r24,r18
	std Y+21,r24
	ldd r24,Y+22
	ldd r18,Y+14
	adc r24,r18
	std Y+22,r24
	ldd r24,Y+5
	ldd r18,Y+8
	add r24,r18
	std Y+5,r24
	ldd r24,Y+20
	ldd r18,Y+7
	adc r24,r18
	std Y+20,r24
	cpi r24,240
	brcc .L19696
	ldd r18,Y+22
	add r24,r18
	std Y+1,r24
	rjmp .L19013
.L19696:
	rjmp .L18989
.L19697:
F_set_weapon_item_indoor_velocity:
	ldd r24,Y+2
	call .L19665
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_weapon_item_indoor_vel_tbl)
	ldi r31,hi8(D_weapon_item_indoor_vel_tbl)
	call lpm_y
	mov r24,r0
	std Y+10,r24
	ldi r30,lo8(D_weapon_item_indoor_vel_tbl+1)
	ldi r31,hi8(D_weapon_item_indoor_vel_tbl+1)
	call lpm_y
	mov r24,r0
	std Y+9,r24
	std Y+8,r1
	ldi r24,1
	std Y+7,r24
	ret
.L19719:
F_find_next_enemy_slot:
	ldi r16,15
.L19720:
F_find_next_enemy_slot_x_to_0:
	call ptr_Y_E
	ldd r24,Y+4
	tst r24
	breq .L19724
	dec r16
	brpl .L19720
.L19724:
F_find_enemy_routine_slot_exit:
	ret
.L19738:
F_clear_sprite_clear_enemy_pt_3:
	std Y+0,r1
	rjmp .L19753
.L19748:
F_clear_enemy_pt_2:
	std Y+19,r1
	std Y+1,r1
	std Y+2,r1
	std Y+5,r1
	std Y+6,r1
.L19753:
F_clear_enemy_pt_3:
	std Y+3,r1
	std Y+8,r1
	std Y+10,r1
	std Y+7,r1
	std Y+9,r1
	std Y+12,r1
	std Y+13,r1
	std Y+14,r1
	std Y+15,r1
	std Y+18,r1
	std Y+17,r1
F_clear_enemy_pt_4:
	std Y+20,r1
	std Y+21,r1
	std Y+22,r1
	std Y+23,r1
	ret
.L19769:
F_initialize_enemy:
	ldi r24,1
	std Y+4,r24
	std Y+0,r24
	call .L19748
	mov r24,r17
	push r24
	ldd r24,Y+11
	cpi r24,16
	ldi r17,16
	brcs .L19783
	lds r24,nes_030
	lsl r24
	mov r17,r24
.L19783:
	ldi r30,lo8(D_enemy_prop_ptr_tbl)
	ldi r31,hi8(D_enemy_prop_ptr_tbl)
	call lpm_y
	mov r24,r0
	sts nes_08c,r24
	ldi r30,lo8(D_enemy_prop_ptr_tbl+1)
	ldi r31,hi8(D_enemy_prop_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	sts nes_08d,r24
	ldd r24,Y+11
	lsl r24
	lsl r24
	mov r17,r24
	lds r30,nes_08c
	lds r31,nes_08d
	call lpm_y
	mov r24,r0
	std Y+18,r24
	inc r17
	lds r30,nes_08c
	lds r31,nes_08d
	call lpm_y
	mov r24,r0
	std Y+17,r24
	inc r17
	lds r30,nes_08c
	lds r31,nes_08d
	call lpm_y
	mov r24,r0
	std Y+16,r24
	inc r17
	lds r30,nes_08c
	lds r31,nes_08d
	call lpm_y
	mov r24,r0
	std Y+13,r24
	pop r24
	mov r17,r24
	ret
.L19892:
F_wall_cannon_routine_00:
	ldi r24,8
	std Y+20,r24
	ldi r24,80
.L19895:
F_set_anim_delay_adv_enemy_routine:
	std Y+12,r24
	rjmp .L18933
.L19897:
F_wall_cannon_routine_01:
	lds r24,nes_08e
	tst r24
	breq .L19907
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L19907
	call .L19914
	brcs .L19907
	call ptr_Y_E
	ldd r24,Y+15
	cpi r24,2
	brcc .L19908
	ldd r18,Y+15
	inc r18
	std Y+15,r18
.L19907:
F_wall_cannon_exit:
	ret
.L19908:
F_wall_cannon_set_delays:
	ldd r24,Y+20
	std Y+16,r24
	ldi r24,4
	std Y+14,r24
	ldi r24,64
	rjmp .L19895
.L19914:
F_animate_wall_cannon:
	ldi r24,6
	std Y+12,r24
	ldd r24,Y+15
	rjmp .L19456
.L19918:
F_wall_cannon_routine_02:
	ldd r24,Y+14
	tst r24
	breq .L19934
	ldd r18,Y+14
	dec r18
	std Y+14,r18
	brne .L19934
	ldi r24,2
	sts nes_016,r24
.L19924:
	lds r17,nes_016
	ldi r30,lo8(D_wall_cannon_bullet_x_offset)
	ldi r31,hi8(D_wall_cannon_bullet_x_offset)
	call lpm_y
	mov r24,r0
	ldi r17,8
	call .L19395
	lds r17,nes_016
	ldi r30,lo8(D_wall_cannon_bullet_type_and_angle)
	ldi r31,hi8(D_wall_cannon_bullet_type_and_angle)
	call lpm_y
	mov r24,r0
	ldi r17,7
	call .L20213
	lds r18,nes_016
	dec r18
	sts nes_016,r18
	brpl .L19924
.L19934:
	call ptr_Y_E
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L19907
	ldd r24,Y+16
	std Y+20,r24
	ldi r24,241
	std Y+16,r24
	ldi r24,6
	rjmp .L19895
.L19944:
F_wall_cannon_routine_03:
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	breq .Lo6305
	rjmp .L19907
.Lo6305:
	call .L19914
	brcs .L19951
	call ptr_Y_E
	ldd r24,Y+15
	tst r24
	breq .L19952
	ldd r18,Y+15
	dec r18
	std Y+15,r18
.L19951:
F_wall_cannon_exit_01:
	ret
.L19952:
F_wall_cannon_calc_delay_set_routine_01:
	lds r24,nes_02f
	cpi r24,2
	ldi r24,192
	brcs .L19957
	ldi r24,96
.L19957:
	std Y+12,r24
	ldi r24,2
	rjmp .L18996
.L19960:
F_wall_cannon_routine_04:
	ldi r24,5
	call .L19461
	brcs .L19951
	rjmp .L18933
.L19971:
F_wall_plating_routine_00:
	ldi r24,128
	rjmp .L19895
.L19973:
F_wall_plating_routine_01:
	ldd r18,Y+12
	dec r18
	std Y+12,r18
	brne .L19989
	ldi r24,4
	std Y+12,r24
	ldd r24,Y+15
	subi r24,253
	call .L19456
	brcs .L19989
	call ptr_Y_E
	ldd r18,Y+15
	inc r18
	std Y+15,r18
	ldd r24,Y+15
	cpi r24,2
	brcs .L19989
	ldi r24,10
	std Y+16,r24
	rjmp .L19994
.L19989:
F_wall_plating_routine_02:
	ret
.L19990:
F_wall_plating_routine_03:
	ldi r24,5
	call .L19461
	brcs .L19989
	lds r18,nes_087
	inc r18
	sts nes_087,r18
.L19994:
F_wall_plating_adv_enemy_routine:
	rjmp .L18933
.L20198:
F_aim_and_create_enemy_bullet:
	mov r14,r17
	mov r2,r24
	ldi r24,1
	mov r7,r24
	mov r24,r22
	tst r24
	brpl .L20208
	mov r24,r12
	mov r22,r24
	call .L20548
	rjmp .L20209
.L20208:
	call .L20523
.L20209:
	or r24,r2
	mov r22,r24
	rjmp .L20226
.L20213:
F_create_enemy_bullet_angle_a:
	mov r14,r17
	mov r22,r24
	andi r24,31
	ldi r17,0
	cpi r24,7
	brcs .L20222
	cpi r24,18
	brcc .L20222
	ldi r17,2
.L20222:
	cpi r24,13
	brcs .L20225
	inc r17
.L20225:
	mov r15,r17
.L20226:
F_create_enemy_bullet_if_attack_enabled:
	mov r24,r22
	andi r24,224
	cpi r24,32
	breq .L20232
	lds r24,nes_08e
	tst r24
	breq .L20267
.L20232:
	call .L19719
	brne .L20267
	ldi r24,1
	call ptr_Y_E
	std Y+11,r24
	call .L19769
	mov r24,r22
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	std Y+20,r24
	mov r24,r14
	cpi r24,7
	brcs .L20248
	ldi r24,7
.L20248:
	mov r14,r24
	mov r24,r20
	std Y+1,r24
	mov r24,r21
	std Y+2,r24
	mov r24,r22
	andi r24,31
.L20255:
F_set_bullet_velocities:
	call .L20270
	mov r24,r5
	std Y+7,r24
	mov r24,r4
	std Y+8,r24
	mov r24,r23
	std Y+9,r24
	mov r24,r22
	std Y+10,r24
	lds r16,nes_083
	ret
.L20267:
F_bullet_gen_exit:
	lds r16,nes_083
	ret
.L20270:
F_calc_bullet_velocities:
	mov r17,r24
	ldi r30,lo8(D_bullet_fract_vel_dir_lookup_tbl)
	ldi r31,hi8(D_bullet_fract_vel_dir_lookup_tbl)
	call lpm_y
	mov r24,r0
	mov r17,r24
	ldi r30,lo8(D_bullet_fract_vel_tbl+1)
	ldi r31,hi8(D_bullet_fract_vel_tbl+1)
	call lpm_y
	mov r24,r0
	mov r4,r24
	mov r5,r1
	call .L20320
	mov r24,r4
	mov r22,r24
	mov r24,r5
	mov r23,r24
	ldi r30,lo8(D_bullet_fract_vel_tbl)
	ldi r31,hi8(D_bullet_fract_vel_tbl)
	call lpm_y
	mov r24,r0
	mov r4,r24
	mov r5,r1
	call .L20320
	mov r24,r15
	lsr r24
	brcc .L20297
	ldi r24,0
	sub r24,r4
	mov r4,r24
	ldi r24,0
	sbc r24,r5
	mov r5,r24
.L20297:
	mov r24,r15
	lsr r24
	lsr r24
	brcc .L20308
	ldi r24,0
	sub r24,r22
	mov r22,r24
	ldi r24,0
	sbc r24,r23
	mov r23,r24
.L20308:
	ret
.L20320:
F_adjust_bullet_velocity:
	mov r24,r14
	andi r24,7
	ldi r30,lo8(T_20322)
	ldi r31,hi8(T_20322)
	jmp dispatch_a
.L20332:
F_bullet_velocity_adjust_00:
	lsr r5
	ror r4
	ret
.L20335:
F_bullet_velocity_adjust_01:
	lsr r5
	ror r4
	rjmp .L20344
.L20338:
F_bullet_velocity_adjust_03:
	mov r24,r5
	lsr r24
	mov r24,r4
	ror r24
	lsr r24
	rjmp .L20348
.L20344:
F_bullet_velocity_adjust_04:
	mov r24,r5
	lsr r24
	mov r24,r4
	ror r24
.L20348:
F_bullet_velocity_adjust_add_a:
	add r24,r4
	mov r4,r24
	mov r24,r5
	ldi r18,0
	adc r24,r18
	mov r5,r24
.L20354:
F_bullet_velocity_adjust_02:
	ret
.L20355:
F_bullet_velocity_adjust_05:
	mov r24,r5
	lsr r24
	mov r24,r4
	ror r24
	mov r2,r24
	lsr r24
	rjmp .L20367
.L20362:
F_bullet_velocity_adjust_06:
	mov r24,r5
	lsr r24
	mov r24,r4
	ror r24
	mov r2,r24
.L20367:
F_bullet_dir_half_a_add_to_vel:
	lsr r24
	add r24,r2
	rjmp .L20348
.L20371:
F_bullet_velocity_adjust_07:
	mov r24,r5
	lsr r24
	mov r24,r4
	ror r24
	mov r2,r24
	lsr r24
	mov r3,r24
	add r24,r2
	lsr r3
	add r24,r3
	rjmp .L20348
.L20523:
F_get_quadrant_aim_dir_for_player:
	mov r24,r22
	andi r24,1
	mov r17,r24
	call ptr_Z_P
	ldd r24,Z+9
	cpi r24,1
	breq .L20540
	mov r24,r17
	ldi r18,1
	eor r24,r18
	mov r17,r24
	call ptr_Z_P
	ldd r24,Z+9
	cpi r24,1
	breq .L20540
	ldi r24,255
	mov r22,r24
	ldi r24,128
	mov r23,r24
	rjmp .L20548
.L20540:
	lds r24,nes_040
	lsr r24
	ldi r24,176
	brcs .L20545
	call ptr_Z_P
	ldd r24,Z+1
.L20545:
	mov r22,r24
	call ptr_Z_P
	ldd r24,Z+2
	mov r23,r24
.L20548:
F_get_quadrant_aim_dir:
	ldi r17,0
	mov r24,r22
	sub r24,r20
	brcc .L20556
	ldi r18,255
	eor r24,r18
	subi r24,255
	inc r17
.L20556:
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	mov r22,r24
	mov r24,r23
	sub r24,r21
	brcc .L20570
	ldi r18,255
	eor r24,r18
	subi r24,255
	inc r17
	inc r17
.L20570:
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	mov r15,r17
	lsr r24
	mov r23,r24
	in r18,0x3f
	push r18
	mov r24,r7
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_quadrant_aim_dir_lookup_ptr_tbl)
	ldi r31,hi8(D_quadrant_aim_dir_lookup_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r12,r24
	ldi r30,lo8(D_quadrant_aim_dir_lookup_ptr_tbl+1)
	ldi r31,hi8(D_quadrant_aim_dir_lookup_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	sts nes_00d,r24
	mov r24,r22
	lsl r24
	lsl r24
	adc r24,r23
	mov r17,r24
	mov r30,r12
	lds r31,nes_00d
	call lpm_y
	mov r24,r0
	pop r18
	andi r18,0x7f
	in r19,0x3f
	bst r19,7
	bld r18,7
	out 0x3f,r18
	brcs .L20598
	lsr r24
	lsr r24
	lsr r24
	lsr r24
.L20598:
	andi r24,15
	ret
.section .progmem.base_data,"a",@progbits
enemy_tables:
	.word D_weapon_item_routine_ptr_tbl
	.word D_enemy_bullet_routine_ptr_tbl
	.word D_weapon_box_routine_ptr_tbl
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word D_wall_cannon_routine_ptr_tbl
	.word 0
	.word D_wall_plating_routine_ptr_tbl
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word D_boss_eye_routine_ptr_tbl
	.word D_roller_routine_ptr_tbl
	.word D_grenade_routine_ptr_tbl
	.word D_wall_turret_routine_ptr_tbl
	.word D_wall_core_routine_ptr_tbl
	.word D_indoor_soldier_routine_ptr_tbl
	.word D_jumping_soldier_routine_ptr_tbl
	.word D_grenade_launcher_routine_ptr_tbl
	.word D_four_soldiers_routine_ptr_tbl
	.word D_indoor_soldier_gen_routine_ptr_tbl
	.word D_indoor_roller_gen_routine_ptr_tbl
	.word D_eye_projectile_routine_ptr_tbl
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
T_10705:
	.word pm(.L10720)
	.word pm(.L10722)
	.word pm(.L10724)
	.word pm(.L10714)
	.word pm(.L10714)
	.word pm(.L10727)
	.word pm(.L10740)
	.word pm(.L10718)
T_10751:
	.word pm(.L10757)
	.word pm(.L10757)
	.word pm(.L10757)
	.word pm(.L10450)
	.word pm(.L10740)
T_12913:
	.word pm(.L12917)
	.word pm(.L12939)
	.word pm(.L13088)
T_12967:
	.word 0
	.word pm(.L13001)
T_13265:
	.word pm(.L13276)
	.word pm(.L13285)
	.word pm(.L13317)
	.word pm(.L13328)
	.word pm(.L13354)
	.word pm(.L13280)
	.word pm(.L13289)
	.word pm(.L13321)
	.word pm(.L13328)
	.word pm(.L13354)
T_16630:
	.word pm(.L16636)
	.word pm(.L16686)
	.word pm(.L16729)
	.word pm(.L16527)
T_20322:
	.word pm(.L20332)
	.word pm(.L20335)
	.word pm(.L20354)
	.word pm(.L20338)
	.word pm(.L20344)
	.word pm(.L20355)
	.word pm(.L20362)
	.word pm(.L20371)
D_weapon_item_routine_ptr_tbl:
	.word pm(.L4)
	.word pm(.L40)
	.word pm(.L106)
D_weapon_item_sprite_code_tbl:
	.byte 51,52,49,47,50,48,78
D_enemy_bullet_routine_ptr_tbl:
	.word pm(.L141)
	.word pm(.L146)
	.word pm(.L201)
	.word pm(.L18989)
D_bullet_collision_code_tbl:
	.byte 1,5,5,1,2,0
D_bullet_04_palette_mirror_tbl:
	.byte 1,65,193,129
D_bullet_sprite_tbl:
	.byte 30,33,33,30,121,7
D_bullet_palette_tbl:
	.byte 1,2,2,1,1,2
D_cannonball_explosion_sprite_tbl:
	.byte 55,54,55
D_weapon_box_routine_ptr_tbl:
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
D_flying_capsule_routine_ptr_tbl:
	.word 0
	.word 0
	.word 0
D_rotating_gun_routine_ptr_tbl:
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
D_red_turret_routine_ptr_tbl:
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
D_soldier_routine_ptr_tbl:
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
	.word 0
	.word 0
D_sniper_routine_ptr_tbl:
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word 0
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
D_indoor_soldier_gen_routine_ptr_tbl:
	.word pm(.L1392)
	.word pm(.L1396)
	.word pm(.L18989)
D_indoor_enemy_gen_tbl:
	.word D_lvl_2_enemy_gen_tbl+0
	.word D_lvl_4_enemy_gen_tbl+0
D_lvl_2_enemy_gen_tbl:
	.word D_lvl_2_enemy_gen_screen_00+0
	.word D_lvl_2_enemy_gen_screen_01+0
	.word D_lvl_2_enemy_gen_screen_02+0
	.word D_lvl_2_enemy_gen_screen_03+0
	.word D_lvl_2_enemy_gen_screen_04+0
D_lvl_2_enemy_gen_screen_00:
	.byte 66,48
	.byte 1,1
	.byte 0,192
D_lvl_2_enemy_gen_screen_01:
	.byte 70,48
	.byte 129,80
	.byte 1,16
	.byte 0,48
	.byte 0,16
	.byte 1,224
D_lvl_2_enemy_gen_screen_02:
	.byte 0,48
	.byte 197,160
D_lvl_2_enemy_gen_screen_03:
	.byte 70,32
	.byte 129,96
	.byte 195,225
D_lvl_2_enemy_gen_screen_04:
	.byte 64,48
	.byte 129,96
	.byte 0,16
	.byte 3,48
	.byte 2,16
	.byte 1,64
	.byte 71,16
	.byte 74,224
D_lvl_4_enemy_gen_tbl:
	.word D_lvl_4_enemy_gen_screen_00+0
	.word D_lvl_4_enemy_gen_screen_01+0
	.word D_lvl_4_enemy_gen_screen_02+0
	.word D_lvl_4_enemy_gen_screen_03+0
	.word D_lvl_4_enemy_gen_screen_04+0
	.word D_lvl_4_enemy_gen_screen_05+0
	.word D_lvl_4_enemy_gen_screen_06+0
	.word D_lvl_4_enemy_gen_screen_07+0
D_lvl_4_enemy_gen_screen_00:
	.byte 4,48
	.byte 5,96
	.byte 65,96
	.byte 2,48
	.byte 3,96
	.byte 128,224
D_lvl_4_enemy_gen_screen_01:
	.byte 74,80
	.byte 195,32
	.byte 194,32
	.byte 4,32
	.byte 5,80
	.byte 71,80
	.byte 194,176
D_lvl_4_enemy_gen_screen_02:
	.byte 5,64
	.byte 128,96
	.byte 83,96
	.byte 128,224
D_lvl_4_enemy_gen_screen_03:
	.byte 87,96
	.byte 64,96
	.byte 65,96
	.byte 64,224
D_lvl_4_enemy_gen_screen_04:
	.byte 5,48
	.byte 4,96
	.byte 66,224
D_lvl_4_enemy_gen_screen_05:
	.byte 78,64
	.byte 129,96
	.byte 65,96
	.byte 64,224
D_lvl_4_enemy_gen_screen_06:
	.byte 4,32
	.byte 3,64
	.byte 75,96
	.byte 7,32
	.byte 2,64
	.byte 75,224
D_lvl_4_enemy_gen_screen_07:
	.byte 2,48
	.byte 71,64
	.byte 128,96
	.byte 3,32
	.byte 4,208
D_boss_eye_routine_ptr_tbl:
	.word pm(.L1563)
	.word pm(.L1566)
	.word pm(.L1583)
	.word pm(.L1626)
	.word pm(.L18902)
	.word pm(.L18948)
	.word pm(.L1641)
D_boss_eye_attack_delay_tbl:
	.byte 112,80,64,40
D_boss_eye_sprite_code_tbl:
	.byte 93,94,95,94,96,97,98,97
D_eye_projectile_routine_ptr_tbl:
	.word pm(.L1649)
	.word pm(.L1659)
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
D_eye_projectile_sprite_attr_tbl:
	.byte 0,64,192,128
D_roller_routine_ptr_tbl:
	.word pm(.L1682)
	.word pm(.L1685)
	.word pm(.L18906)
	.word pm(.L18942)
	.word pm(.L18988)
D_roller_sprite_y_cutoff_tbl:
	.byte 124,140,156
D_grenade_routine_ptr_tbl:
	.word pm(.L1715)
	.word pm(.L1722)
	.word pm(.L1777)
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
D_grenade_sprite_tbl_y_cutoff_tbl:
	.byte 128,144
D_grenade_sprite_codes_len_tbl:
	.byte 4,8,8
D_grenade_sprite_codes_ptr_tbl:
	.word D_grenade_sprite_codes_00+0
	.word D_grenade_sprite_codes_01+0
	.word D_grenade_sprite_codes_02+0
D_grenade_sprite_codes_00:
	.byte 168,169,166,169
	.byte 0,0,0,192
D_grenade_sprite_codes_01:
	.byte 164,165,166,165,164,167,166,167
	.byte 0,0,0,192,192,0,0,192
D_grenade_sprite_codes_02:
	.byte 160,161,162,161,160,163,162,163
	.byte 0,0,0,192,192,0,0,192
D_wall_turret_routine_ptr_tbl:
	.word pm(.L1791)
	.word pm(.L1795)
	.word pm(.L1805)
	.word pm(.L1822)
	.word pm(.L1833)
	.word pm(.L18898)
	.word pm(.L18948)
	.word pm(.L18988)
D_wall_turret_initial_delay_tbl:
	.byte 80,128,176,240
D_wall_turret_tile_animation_tbl:
	.byte 133,136,137
D_wall_core_routine_ptr_tbl:
	.word pm(.L1847)
	.word pm(.L1875)
	.word pm(.L1900)
	.word pm(.L1918)
	.word pm(.L1937)
	.word pm(.L18898)
	.word pm(.L18948)
	.word pm(.L1963)
	.word pm(.L1972)
	.word pm(.L2010)
D_core_opening_delay:
	.byte 32,128,176,240
D_wall_core_hp_tbl:
	.byte 8,5,16,5
D_wall_core_init_dmg_tile_anim_tbl:
	.byte 0,3,0,3
D_wall_core_nametable_update_tbl:
	.byte 133,134,135
D_wall_core_tile_anim_tbl:
	.byte 131,135,130,129,131,138,130,129
D_wall_core_update_supertile_tbl:
	.byte 2,3,1,0
D_wall_core_y_pos_tbl:
	.byte 120,120,88,88
D_wall_core_x_pos_tbl:
	.byte 112,144,144,112
D_indoor_soldier_routine_ptr_tbl:
	.word pm(.L2022)
	.word pm(.L2027)
	.word pm(.L2077)
	.word pm(.L2087)
	.word pm(.L18906)
	.word pm(.L18945)
	.word pm(.L18988)
D_jumping_soldier_routine_ptr_tbl:
	.word pm(.L2101)
	.word pm(.L2118)
	.word pm(.L2077)
	.word pm(.L2087)
	.word pm(.L2174)
	.word pm(.L18906)
	.word pm(.L18945)
	.word pm(.L18988)
D_jumping_soldier_y_vel_tbl:
	.byte 253,253,254,254,254,255,255,255,0,0,0,0,1,1,1,2
	.byte 2,2,3,3
D_grenade_launcher_routine_ptr_tbl:
	.word pm(.L2195)
	.word pm(.L2202)
	.word pm(.L2077)
	.word pm(.L2087)
	.word pm(.L18906)
	.word pm(.L18945)
	.word pm(.L2279)
D_four_soldiers_routine_ptr_tbl:
	.word pm(.L2291)
	.word pm(.L2295)
	.word pm(.L2315)
	.word pm(.L2077)
	.word pm(.L2087)
	.word pm(.L18906)
	.word pm(.L18945)
	.word pm(.L18988)
D_four_soldiers_delay_running_tbl:
	.byte 63,57,51,45
	.byte 24,16,16,24
	.byte 255,255,255,255
D_four_soldiers_firing_delay_tbl:
	.byte 1,7,13,19
	.byte 24,24,24,24
	.byte 16,24,24,16
D_indoor_roller_gen_routine_ptr_tbl:
	.word pm(.L2344)
	.word pm(.L2346)
	.word pm(.L18989)
D_roller_initial_x_pos_tbl:
	.byte 152,144,136,128,120,112,104
D_roller_gen_init_tbl:
	.word D_roller_gen_init_00+0
	.word D_roller_gen_init_01+0
D_roller_gen_init_00:
	.byte 0,0
	.byte 16,0
	.byte 32,0
	.byte 48,0
	.byte 64,0
	.byte 80,0
	.byte 96,240
	.byte 1,0
	.byte 17,0
	.byte 33,0
	.byte 49,0
	.byte 65,0
	.byte 81,0
	.byte 97,240
	.byte 48,16
	.byte 32,0
	.byte 64,16
	.byte 16,0
	.byte 80,16
	.byte 0,0
	.byte 96,240
	.byte 0,0
	.byte 96,16
	.byte 16,0
	.byte 80,16
	.byte 32,0
	.byte 64,16
	.byte 48,240
	.byte 255
D_roller_gen_init_01:
	.byte 0,0
	.byte 32,0
	.byte 64,0
	.byte 96,240
	.byte 16,0
	.byte 48,0
	.byte 80,240
	.byte 255
D_indoor_close_segment_tbl:
	.byte 255,188,164,140,116,92,68
D_indoor_soldier_x_velocity_tbl:
	.byte 32,255
	.byte 64,255
	.byte 64,255
	.byte 64,255
D_roller_vel_code_tbl:
	.byte 85,0
	.byte 56,0
	.byte 28,0
	.byte 0,0
	.byte 228,255
	.byte 200,255
	.byte 171,255
D_grenade_vel_code_tbl:
	.byte 85,0,56,0,28,0,0,0,228,255,200,255,171,255
D_indoor_bullet_velocity_tbl:
	.byte 212,0
	.byte 141,0
	.byte 70,0
	.byte 0,0
	.byte 186,255
	.byte 115,255
	.byte 44,255
D_level_2_4_boss_supertiles_screen_ptr_table:
	.word D_level_2_4_boss_supertiles_screen_00+0
	.word D_level_2_4_boss_supertiles_screen_01+0
D_level_2_4_boss_supertiles_screen_00:
	.byte 1,2,3,9,14,15,16,17,4,5,6,0,0,18,11,19
	.byte 7,8,74,83,86,74,13,12,7,5,89,113,101,89,11,10
	.byte 7,20,92,110,107,92,29,10,22,21,23,25,28,24,30,31
	.byte 26,27,33,34,35,36,27,32,0,0,0,0,0,0,0,0
D_level_2_4_boss_supertiles_screen_01:
	.byte 44,45,46,47,59,60,61,62,48,49,50,98,95,64,65,66
	.byte 48,52,53,80,104,53,68,66,55,56,74,83,86,74,70,71
	.byte 48,72,73,40,57,57,58,66,41,42,43,69,54,51,39,38
	.byte 67,63,63,63,63,63,63,37,0,0,0,0,0,0,0,0
D_sprite_attr_start_tbl:
	.byte 0,5
D_player_effect_xor_tbl:
	.byte 0,255
D_player_frame_sprite_type_tbl:
	.byte 0,2,0,3,0,0,3,0,2,0
D_player_frame_sprite_ptr_tbl:
	.word D_player_frame_sprite_tbl_00+0
	.word D_player_frame_sprite_tbl_01+0
	.word D_player_frame_sprite_tbl_02+0
	.word D_player_frame_sprite_tbl_03+0
	.word D_player_frame_sprite_tbl_04+0
D_player_frame_sprite_tbl_00:
	.byte 2,3,4,5,3,6
D_player_frame_sprite_tbl_01:
	.byte 13,14,15,13,14,15
D_player_frame_sprite_tbl_02:
	.byte 16,17,18,16,17,18
D_player_frame_sprite_tbl_03:
	.byte 19,20,21,19,20,21
D_player_frame_sprite_tbl_04:
	.byte 81,82,83,81,82,83
D_player_curled_sprite_code_tbl:
	.byte 8,9,8,9
D_player_water_sprite_tbl:
	.byte 25,0
	.byte 25,0
	.byte 25,0
	.byte 24,0
	.byte 24,0
	.byte 24,64
	.byte 24,64
	.byte 25,64
	.byte 25,64
	.byte 25,64
D_player_water_firing_sprite_tbl:
	.byte 27,0
	.byte 28,0
	.byte 29,0
	.byte 24,0
	.byte 24,0
	.byte 24,64
	.byte 24,64
	.byte 29,64
	.byte 28,64
	.byte 27,64
D_level_enemy_screen_ptr_ptr_tbl:
	.word D_level_1_enemy_screen_ptr_tbl+0
	.word D_level_2_enemy_screen_ptr_tbl+0
	.word D_level_3_enemy_screen_ptr_tbl+0
	.word D_level_4_enemy_screen_ptr_tbl+0
	.word D_level_5_enemy_screen_ptr_tbl+0
	.word D_level_6_enemy_screen_ptr_tbl+0
	.word D_level_7_enemy_screen_ptr_tbl+0
	.word D_level_8_enemy_screen_ptr_tbl+0
D_level_1_enemy_screen_ptr_tbl:
	.word D_level_1_enemy_screen_00+0
	.word D_level_1_enemy_screen_01+0
	.word D_level_1_enemy_screen_02+0
	.word D_level_1_enemy_screen_03+0
	.word D_level_1_enemy_screen_04+0
	.word D_level_1_enemy_screen_05+0
	.word D_level_1_enemy_screen_06+0
	.word D_level_1_enemy_screen_07+0
	.word D_level_1_enemy_screen_08+0
	.word D_level_1_enemy_screen_09+0
	.word D_level_1_enemy_screen_0a+0
	.word D_level_1_enemy_screen_0b+0
	.word D_level_1_enemy_screen_0c+0
D_level_1_enemy_screen_00:
	.byte 16,5,96
	.byte 64,5,96
	.byte 80,6,192
	.byte 96,2,161
	.byte 128,5,96
	.byte 240,3,64
	.byte 255
D_level_1_enemy_screen_01:
	.byte 144,6,192
	.byte 255
D_level_1_enemy_screen_02:
	.byte 32,18,128
	.byte 255
D_level_1_enemy_screen_03:
	.byte 64,18,128
	.byte 255
D_level_1_enemy_screen_04:
	.byte 0,4,160
	.byte 16,6,96
	.byte 80,6,97
	.byte 96,3,67
	.byte 255
D_level_1_enemy_screen_05:
	.byte 32,6,65
	.byte 64,2,162
	.byte 128,4,128
	.byte 255
D_level_1_enemy_screen_06:
	.byte 64,4,128
	.byte 255
D_level_1_enemy_screen_07:
	.byte 32,7,160
	.byte 160,7,65
	.byte 255
D_level_1_enemy_screen_08:
	.byte 0,2,195
	.byte 80,6,128
	.byte 255
D_level_1_enemy_screen_09:
	.byte 16,67,64,180
	.byte 224,7,129
	.byte 255
D_level_1_enemy_screen_0a:
	.byte 192,4,192
	.byte 255
D_level_1_enemy_screen_0b:
	.byte 64,4,195
	.byte 168,16,129
	.byte 177,17,176
	.byte 180,6,82
	.byte 192,16,128
	.byte 255
D_level_1_enemy_screen_0c:
	.byte 255
D_level_2_enemy_screen_ptr_tbl:
	.word D_level_2_enemy_screen_00+0
	.word D_level_2_enemy_screen_01+0
	.word D_level_2_enemy_screen_02+0
	.word D_level_2_enemy_screen_03+0
	.word D_level_2_enemy_screen_04+0
	.word D_level_2_enemy_screen_05+0
D_level_2_enemy_screen_00:
	.byte 1
	.byte 17,25,0
	.byte 104,148,3
	.byte 255
D_level_2_enemy_screen_01:
	.byte 1
	.byte 17,89,0
	.byte 102,212,3
	.byte 105,211,0
	.byte 255
D_level_2_enemy_screen_02:
	.byte 1
	.byte 17,89,0
	.byte 120,20,3
	.byte 102,211,0
	.byte 105,211,0
	.byte 255
D_level_2_enemy_screen_03:
	.byte 1
	.byte 17,89,0
	.byte 17,26,0
	.byte 88,147,0
	.byte 104,148,3
	.byte 255
D_level_2_enemy_screen_04:
	.byte 1
	.byte 17,89,0
	.byte 104,148,11
	.byte 102,211,0
	.byte 105,211,0
	.byte 88,19,0
	.byte 255
D_level_2_enemy_screen_05:
	.byte 1
	.byte 72,16,0
	.byte 101,8,0
	.byte 104,10,1
	.byte 107,8,0
	.byte 149,10,0
	.byte 152,10,0
	.byte 155,10,0
	.byte 255
D_level_3_enemy_screen_ptr_tbl:
	.word D_level_3_enemy_screen_00+0
	.word D_level_3_enemy_screen_01+0
	.word D_level_3_enemy_screen_02+0
	.word D_level_3_enemy_screen_03+0
	.word D_level_3_enemy_screen_04+0
	.word D_level_3_enemy_screen_05+0
	.word D_level_3_enemy_screen_06+0
	.word D_level_3_enemy_screen_07+0
	.word D_level_3_enemy_screen_08+0
	.word D_level_3_enemy_screen_08+0
D_level_3_enemy_screen_00:
	.byte 8,5,33
	.byte 34,18,53
	.byte 64,2,146
	.byte 72,5,35
	.byte 98,18,209
	.byte 104,69,51,150
	.byte 130,18,181
	.byte 162,18,85
	.byte 192,2,148
	.byte 226,18,149
	.byte 255
D_level_3_enemy_screen_01:
	.byte 56,6,224
	.byte 96,12,160
	.byte 255
D_level_3_enemy_screen_02:
	.byte 64,4,245
	.byte 115,81,83,178
	.byte 128,6,224
	.byte 208,67,53,160
	.byte 224,4,16
	.byte 255
D_level_3_enemy_screen_03:
	.byte 17,16,80
	.byte 32,6,32
	.byte 129,16,113
	.byte 192,4,16
	.byte 208,12,80
	.byte 255
D_level_3_enemy_screen_04:
	.byte 56,5,114
	.byte 80,12,224
	.byte 96,2,179
	.byte 136,5,166
	.byte 160,4,240
	.byte 168,5,70
	.byte 216,69,133,228
	.byte 224,4,16
	.byte 255
D_level_3_enemy_screen_05:
	.byte 32,2,17
	.byte 48,7,225
	.byte 56,5,102
	.byte 64,4,48
	.byte 121,16,129
	.byte 255
D_level_3_enemy_screen_06:
	.byte 40,5,198
	.byte 64,5,21
	.byte 88,5,149
	.byte 120,6,32
	.byte 232,5,101
	.byte 255
D_level_3_enemy_screen_07:
	.byte 8,5,228
	.byte 168,85,81,176
	.byte 193,20,128
D_level_3_enemy_screen_08:
	.byte 255
D_level_4_enemy_screen_ptr_tbl:
	.word D_level_4_enemy_screen_00+0
	.word D_level_4_enemy_screen_01+0
	.word D_level_4_enemy_screen_02+0
	.word D_level_4_enemy_screen_03+0
	.word D_level_4_enemy_screen_04+0
	.word D_level_4_enemy_screen_05+0
	.word D_level_4_enemy_screen_06+0
	.word D_level_4_enemy_screen_07+0
	.word D_level_4_enemy_screen_08+0
D_level_4_enemy_screen_00:
	.byte 1
	.byte 17,25,1
	.byte 104,148,4
	.byte 102,211,0
	.byte 105,211,0
	.byte 255
D_level_4_enemy_screen_01:
	.byte 4
	.byte 17,25,1
	.byte 118,84,3
	.byte 119,84,1
	.byte 120,84,1
	.byte 121,84,3
	.byte 255
D_level_4_enemy_screen_02:
	.byte 2
	.byte 17,25,1
	.byte 103,212,4
	.byte 104,212,4
	.byte 88,147,0
	.byte 255
D_level_4_enemy_screen_03:
	.byte 2
	.byte 17,25,1
	.byte 104,19,0
	.byte 119,84,3
	.byte 120,84,3
	.byte 255
D_level_4_enemy_screen_04:
	.byte 2
	.byte 17,25,1
	.byte 102,212,3
	.byte 104,147,0
	.byte 105,212,3
	.byte 255
D_level_4_enemy_screen_05:
	.byte 1
	.byte 17,26,1
	.byte 17,25,1
	.byte 104,148,3
	.byte 255
D_level_4_enemy_screen_06:
	.byte 1
	.byte 17,25,1
	.byte 88,148,3
	.byte 104,147,0
	.byte 255
D_level_4_enemy_screen_07:
	.byte 1
	.byte 17,25,1
	.byte 88,19,0
	.byte 102,211,0
	.byte 104,148,11
	.byte 105,211,0
	.byte 255
D_level_4_enemy_screen_08:
	.byte 2
	.byte 17,32,0
	.byte 54,92,0
	.byte 57,92,0
	.byte 88,8,0
	.byte 133,10,0
	.byte 136,10,1
	.byte 139,10,0
	.byte 255
D_level_5_enemy_screen_ptr_tbl:
	.word D_level_5_enemy_screen_00+0
	.word D_level_5_enemy_screen_01+0
	.word D_level_5_enemy_screen_02+0
	.word D_level_5_enemy_screen_03+0
	.word D_level_5_enemy_screen_04+0
	.word D_level_5_enemy_screen_05+0
	.word D_level_5_enemy_screen_06+0
	.word D_level_5_enemy_screen_07+0
	.word D_level_5_enemy_screen_08+0
	.word D_level_5_enemy_screen_09+0
	.word D_level_5_enemy_screen_0a+0
	.word D_level_5_enemy_screen_0b+0
	.word D_level_5_enemy_screen_0c+0
	.word D_level_5_enemy_screen_0d+0
	.word D_level_5_enemy_screen_0e+0
	.word D_level_5_enemy_screen_0f+0
	.word D_level_5_enemy_screen_10+0
	.word D_level_5_enemy_screen_11+0
	.word D_level_5_enemy_screen_12+0
	.word D_level_5_enemy_screen_13+0
	.word D_level_5_enemy_screen_14+0
	.word D_level_5_enemy_screen_15+0
D_level_5_enemy_screen_00:
	.byte 32,16,96
	.byte 80,16,97
	.byte 96,14,130
	.byte 216,16,96
	.byte 255
D_level_5_enemy_screen_01:
	.byte 0,14,129
	.byte 8,16,99
	.byte 128,2,161
	.byte 255
D_level_5_enemy_screen_02:
	.byte 96,14,130
	.byte 192,14,178
	.byte 255
D_level_5_enemy_screen_03:
	.byte 32,14,81
	.byte 96,3,48
	.byte 216,16,67
	.byte 240,16,67
	.byte 255
D_level_5_enemy_screen_04:
	.byte 128,16,83
	.byte 192,16,83
	.byte 208,14,129
	.byte 255
D_level_5_enemy_screen_05:
	.byte 96,2,130
	.byte 255
D_level_5_enemy_screen_06:
	.byte 64,131,48,118,179
	.byte 64,12,216
	.byte 255
D_level_5_enemy_screen_07:
	.byte 16,12,216
	.byte 160,6,128
	.byte 255
D_level_5_enemy_screen_08:
	.byte 0,19,176
	.byte 64,19,176
	.byte 128,19,176
	.byte 192,19,176
	.byte 255
D_level_5_enemy_screen_09:
	.byte 1,18,50
	.byte 0,19,176
	.byte 255
D_level_5_enemy_screen_0a:
	.byte 128,19,176
	.byte 192,19,176
	.byte 255
D_level_5_enemy_screen_0b:
	.byte 168,14,161
	.byte 255
D_level_5_enemy_screen_0c:
	.byte 64,19,176
	.byte 128,19,176
	.byte 192,19,176
	.byte 255
D_level_5_enemy_screen_0d:
	.byte 1,18,51
	.byte 0,19,176
	.byte 255
D_level_5_enemy_screen_0e:
	.byte 128,19,176
	.byte 192,19,176
	.byte 208,14,161
	.byte 255
D_level_5_enemy_screen_0f:
	.byte 96,16,82
	.byte 160,16,83
	.byte 232,16,83
	.byte 255
D_level_5_enemy_screen_10:
	.byte 96,2,164
	.byte 255
D_level_5_enemy_screen_11:
	.byte 0,16,128
	.byte 96,16,129
	.byte 176,14,129
	.byte 192,16,130
	.byte 255
D_level_5_enemy_screen_12:
	.byte 0,19,176
	.byte 64,19,176
	.byte 128,19,176
	.byte 192,19,176
	.byte 255
D_level_5_enemy_screen_13:
	.byte 255
D_level_5_enemy_screen_14:
	.byte 1,20,48
D_level_5_enemy_screen_15:
	.byte 255
D_level_6_enemy_screen_ptr_tbl:
	.word D_level_6_enemy_screen_00+0
	.word D_level_6_enemy_screen_01+0
	.word D_level_6_enemy_screen_02+0
	.word D_level_6_enemy_screen_03+0
	.word D_level_6_enemy_screen_04+0
	.word D_level_6_enemy_screen_05+0
	.word D_level_6_enemy_screen_06+0
	.word D_level_6_enemy_screen_07+0
	.word D_level_6_enemy_screen_08+0
	.word D_level_6_enemy_screen_09+0
	.word D_level_6_enemy_screen_0a+0
	.word D_level_6_enemy_screen_0b+0
	.word D_level_6_enemy_screen_0c+0
D_level_6_enemy_screen_00:
	.byte 64,5,132
	.byte 96,5,104
	.byte 192,2,161
	.byte 224,6,96
	.byte 255
D_level_6_enemy_screen_01:
	.byte 128,14,97
	.byte 224,14,97
	.byte 240,14,193
	.byte 255
D_level_6_enemy_screen_02:
	.byte 160,14,193
	.byte 160,6,144
	.byte 255
D_level_6_enemy_screen_03:
	.byte 64,2,172
	.byte 72,16,38
	.byte 200,16,37
	.byte 224,14,145
	.byte 240,14,193
	.byte 255
D_level_6_enemy_screen_04:
	.byte 40,16,39
	.byte 184,145,88,132,178
	.byte 255
D_level_6_enemy_screen_05:
	.byte 88,81,108,153
	.byte 168,16,38
	.byte 160,2,173
	.byte 200,6,48
	.byte 248,17,194
	.byte 255
D_level_6_enemy_screen_06:
	.byte 88,81,57,100
	.byte 168,18,110
	.byte 255
D_level_6_enemy_screen_07:
	.byte 64,14,97
	.byte 72,18,153
	.byte 104,16,37
	.byte 168,18,192
	.byte 232,16,39
	.byte 255
D_level_6_enemy_screen_08:
	.byte 96,78,145,193
	.byte 104,82,106,202
	.byte 232,18,100
	.byte 240,14,145
	.byte 255
D_level_6_enemy_screen_09:
	.byte 104,16,35
	.byte 255
D_level_6_enemy_screen_0a:
	.byte 255
D_level_6_enemy_screen_0b:
	.byte 177,19,160
	.byte 255
D_level_6_enemy_screen_0c:
	.byte 255
D_level_7_enemy_screen_ptr_tbl:
	.word D_level_7_enemy_screen_00+0
	.word D_level_7_enemy_screen_01+0
	.word D_level_7_enemy_screen_02+0
	.word D_level_7_enemy_screen_03+0
	.word D_level_7_enemy_screen_04+0
	.word D_level_7_enemy_screen_05+0
	.word D_level_7_enemy_screen_06+0
	.word D_level_7_enemy_screen_07+0
	.word D_level_7_enemy_screen_08+0
	.word D_level_7_enemy_screen_09+0
	.word D_level_7_enemy_screen_0a+0
	.word D_level_7_enemy_screen_0b+0
	.word D_level_7_enemy_screen_0c+0
	.word D_level_7_enemy_screen_0d+0
	.word D_level_7_enemy_screen_0e+0
D_level_7_enemy_screen_00:
	.byte 71,16,161
	.byte 103,16,165
	.byte 135,16,169
	.byte 151,16,64
	.byte 167,80,68
	.byte 173,183,16
	.byte 72
	.byte 199,80,76
	.byte 161
	.byte 255
D_level_7_enemy_screen_01:
	.byte 0,3,162
	.byte 128,21,192
	.byte 151,16,66
	.byte 167,16,70
	.byte 247,16,172
	.byte 255
D_level_7_enemy_screen_02:
	.byte 7,16,168
	.byte 24,14,96
	.byte 100,17,176
	.byte 132,17,177
	.byte 144,3,176
	.byte 255
D_level_7_enemy_screen_03:
	.byte 4,18,146
	.byte 68,18,146
	.byte 132,18,146
	.byte 255
D_level_7_enemy_screen_04:
	.byte 4,17,114
	.byte 7,16,173
	.byte 39,80,72,169
	.byte 71,80,68,165
	.byte 103,80,64,161
	.byte 112,19,64
	.byte 132,17,115
	.byte 135,16,173
	.byte 160,21,192
	.byte 255
D_level_7_enemy_screen_05:
	.byte 32,2,101
	.byte 199,16,74
	.byte 231,16,66
	.byte 255
D_level_7_enemy_screen_06:
	.byte 48,21,192
	.byte 255
D_level_7_enemy_screen_07:
	.byte 16,19,64
	.byte 240,6,96
	.byte 255
D_level_7_enemy_screen_08:
	.byte 0,3,49
	.byte 88,21,192
	.byte 128,3,195
	.byte 132,18,112
	.byte 135,16,171
	.byte 167,16,171
	.byte 196,18,112
	.byte 199,16,167
	.byte 231,16,167
	.byte 255
D_level_7_enemy_screen_09:
	.byte 4,18,112
	.byte 7,16,163
	.byte 164,17,147
	.byte 196,17,151
	.byte 228,17,155
	.byte 255
D_level_7_enemy_screen_0a:
	.byte 215,16,134
	.byte 231,16,142
	.byte 247,16,134
	.byte 255
D_level_7_enemy_screen_0b:
	.byte 7,16,142
	.byte 23,16,134
	.byte 39,16,142
	.byte 68,17,223
	.byte 240,14,192
	.byte 255
D_level_7_enemy_screen_0c:
	.byte 32,14,192
	.byte 168,14,160
	.byte 254,14,160
	.byte 255
D_level_7_enemy_screen_0d:
	.byte 105,23,209
	.byte 169,23,208
	.byte 217,22,128
	.byte 225,24,160
	.byte 255
D_level_7_enemy_screen_0e:
	.byte 255
D_level_8_enemy_screen_ptr_tbl:
	.word D_level_8_enemy_screen_00+0
	.word D_level_8_enemy_screen_01+0
	.word D_level_8_enemy_screen_02+0
	.word D_level_8_enemy_screen_03+0
	.word D_level_8_enemy_screen_04+0
	.word D_level_8_enemy_screen_05+0
	.word D_level_8_enemy_screen_06+0
	.word D_level_8_enemy_screen_07+0
	.word D_level_8_enemy_screen_08+0
	.word D_level_8_enemy_screen_09+0
	.word D_level_8_enemy_screen_0a+0
D_level_8_enemy_screen_00:
	.byte 64,67,49,197
	.byte 240,17,161
	.byte 255
D_level_8_enemy_screen_01:
	.byte 96,17,81
	.byte 160,17,97
	.byte 168,17,97
	.byte 176,16,96
	.byte 255
D_level_8_enemy_screen_02:
	.byte 190,18,64
	.byte 222,18,64
	.byte 255
D_level_8_enemy_screen_03:
	.byte 30,18,96
	.byte 62,18,96
	.byte 222,18,96
	.byte 224,3,195
	.byte 254,18,96
	.byte 255
D_level_8_enemy_screen_04:
	.byte 222,18,224
	.byte 254,18,224
	.byte 255
D_level_8_enemy_screen_05:
	.byte 30,18,224
	.byte 222,18,128
	.byte 254,18,128
	.byte 255
D_level_8_enemy_screen_06:
	.byte 126,18,224
	.byte 158,18,224
	.byte 254,18,128
	.byte 255
D_level_8_enemy_screen_07:
	.byte 30,18,128
	.byte 190,18,224
	.byte 222,18,224
	.byte 255
D_level_8_enemy_screen_08:
	.byte 62,18,96
	.byte 94,18,96
	.byte 160,20,200
	.byte 192,20,200
	.byte 240,20,200
	.byte 255
D_level_8_enemy_screen_09:
	.byte 48,20,200
	.byte 62,18,224
	.byte 112,20,32
	.byte 184,20,200
	.byte 192,21,64
	.byte 194,21,192
	.byte 209,22,112
	.byte 224,21,64
	.byte 226,21,192
D_level_8_enemy_screen_0a:
	.byte 255
	.byte 3
D_level_2_4_boss_supertile_data:
	.byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
	.byte 51,7,0,0,52,7,0,9,53,7,54,0,0,7,55,0
	.byte 0,32,33,1,9,32,33,1,0,32,33,1,0,32,33,2
	.byte 0,8,0,163,162,163,163,162,0,163,162,8,48,4,4,4
	.byte 0,7,56,51,0,7,0,52,0,7,0,53,0,7,0,0
	.byte 0,32,33,5,0,32,33,6,0,32,33,1,0,32,33,1
	.byte 49,0,0,0,49,0,0,0,49,0,0,0,49,0,0,0
	.byte 0,7,0,0,0,7,0,0,0,7,0,0,0,7,0,0
	.byte 0,32,33,2,0,32,33,1,10,32,33,1,0,32,33,2
	.byte 162,163,8,163,0,163,163,162,8,162,163,0,4,4,4,4
	.byte 0,0,7,0,0,0,7,0,0,0,7,0,0,0,7,0
	.byte 5,81,80,0,6,81,80,0,1,81,80,0,1,81,80,0
	.byte 0,0,7,0,9,0,7,0,0,0,7,0,0,0,7,0
	.byte 2,81,80,0,1,81,80,9,1,81,80,0,2,81,80,0
	.byte 0,8,162,8,163,163,0,163,163,162,8,163,4,4,4,4
	.byte 162,163,0,162,163,8,163,8,162,163,8,0,4,4,4,96
	.byte 1,81,80,0,1,81,80,0,1,81,80,0,2,81,80,0
	.byte 0,0,7,99,0,0,7,100,0,102,7,101,0,103,7,0
	.byte 0,0,0,97,0,0,0,97,0,0,0,97,0,0,0,97
	.byte 99,104,7,0,100,0,7,0,101,0,7,0,0,0,7,0
	.byte 0,32,33,1,34,35,36,2,37,38,39,154,40,41,42,155
	.byte 43,44,45,16,12,46,47,16,13,13,13,13,14,14,14,14
	.byte 0,7,0,0,12,7,12,12,13,7,13,13,14,7,14,14
	.byte 16,16,16,16,16,16,16,16,13,13,13,13,14,14,14,74
	.byte 16,16,16,16,16,16,16,16,13,13,13,13,122,14,14,14
	.byte 16,16,16,16,50,3,3,3,75,77,152,152,128,129,130,131
	.byte 15,7,15,15,15,7,15,15,15,15,15,15,17,17,17,17
	.byte 15,15,15,15,15,15,15,15,15,15,15,15,17,17,17,17
	.byte 16,16,16,16,3,3,3,98,152,152,125,123,132,133,133,134
	.byte 1,81,80,0,2,84,83,82,154,87,86,85,155,90,89,88
	.byte 16,93,92,91,16,95,94,12,13,13,13,13,14,14,14,14
	.byte 0,0,7,0,12,12,7,12,13,13,7,13,14,14,7,14
	.byte 15,15,7,15,15,15,7,15,15,15,15,15,17,17,17,17
	.byte 15,15,73,135,15,73,77,152,73,77,152,152,17,17,17,17
	.byte 136,137,138,139,152,152,144,145,152,152,148,149,17,17,17,17
	.byte 140,141,142,143,146,147,152,152,149,150,152,152,17,17,17,17
	.byte 125,121,15,15,152,125,121,15,152,152,125,121,17,17,17,17
	.byte 15,124,7,0,15,15,7,0,15,15,15,124,15,15,15,15
	.byte 157,0,7,0,157,0,7,0,157,0,7,0,109,0,7,0
	.byte 151,151,126,127,160,158,158,108,9,9,9,157,158,158,158,159
	.byte 164,165,164,165,166,167,166,167,164,165,164,165,161,69,161,161
	.byte 0,7,0,157,0,7,0,157,0,7,0,157,0,7,0,61
	.byte 126,127,151,151,60,158,158,160,157,9,9,9,159,158,158,158
	.byte 5,151,60,160,6,151,157,126,9,9,157,151,158,158,159,158
	.byte 0,7,0,60,0,7,0,157,0,7,0,157,0,7,0,157
	.byte 158,158,158,158,151,57,58,58,151,59,0,0,151,59,0,0
	.byte 79,78,158,160,58,58,58,58,0,0,0,0,0,0,0,0
	.byte 160,158,158,160,58,58,58,156,0,0,0,0,0,0,0,0
	.byte 0,7,0,157,0,7,0,157,0,7,0,157,0,7,0,157
	.byte 151,59,0,0,151,59,0,0,57,58,58,58,59,0,0,0
	.byte 0,0,0,0,0,0,0,0,58,58,58,58,0,0,0,0
	.byte 160,108,151,5,158,159,151,6,126,127,9,9,158,158,158,158
	.byte 70,0,164,165,67,0,166,167,67,0,164,165,67,0,166,167
	.byte 164,165,164,165,166,167,166,167,164,165,164,165,166,167,166,167
	.byte 158,158,160,158,160,60,158,158,9,157,126,127,158,109,151,160
	.byte 0,7,0,62,0,7,0,157,0,7,0,157,0,7,0,157
	.byte 158,158,158,71,63,72,72,64,66,0,0,65,67,0,0,0
	.byte 164,165,164,165,166,167,166,167,164,165,164,165,161,161,117,161
	.byte 164,165,0,115,166,167,0,115,164,165,0,115,161,161,161,116
	.byte 160,158,158,160,156,106,106,106,0,0,0,0,0,0,0,0
	.byte 160,158,79,78,106,106,106,106,0,0,0,0,0,0,0,0
	.byte 158,158,158,158,106,106,105,151,0,0,107,151,0,0,107,151
	.byte 108,0,7,0,157,0,7,0,157,0,7,0,157,0,7,0
	.byte 15,15,15,15,15,15,15,15,15,15,15,15,15,15,15,15
	.byte 0,0,0,0,0,0,0,0,106,106,106,106,0,0,0,0
	.byte 0,0,107,151,0,0,107,151,106,106,106,105,0,0,0,107
	.byte 157,0,7,0,157,0,7,0,157,0,7,0,157,0,7,0
	.byte 0,7,76,15,0,7,15,15,76,15,15,15,15,15,15,15
	.byte 164,165,0,118,166,167,0,115,164,165,0,115,166,167,0,115
	.byte 158,160,158,158,127,151,160,157,126,127,9,157,160,151,158,159
	.byte 119,158,158,158,112,120,120,111,113,0,0,118,0,0,0,115
	.byte 110,0,7,0,157,0,7,0,157,0,7,0,157,0,7,0
	.byte 67,0,164,165,67,0,166,167,67,0,164,165,68,161,161,161
	.byte 164,165,164,165,166,167,166,167,164,165,164,165,161,69,161,161
D_level_2_4_boss_palette_data:
	.byte 0,4,85,95,17,85,17,17,85,94,68,85,69,85,94,91
	.byte 85,0,68,68,85,4,0,5,5,69,0,0,21,85,1,0
	.byte 0,0,5,5,0,4,85,85,0,85,85,85,85,21,5,5
	.byte 85,85,80,85,17,0,85,85,85,0,0,5,5,69,85,0
	.byte 80,84,85,1,68,85,85,85,1,0
D_level_end_level_delay_timer_tbl:
	.byte 160,160,224,160,160,160,160,160
D_indoor_lvl_end_input_tbl:
	.byte 2,1
D_indoor_lvl_elevator_pos_tbl:
	.byte 12,244
D_indoor_lvl_elevator_attr_tbl:
	.byte 0,69
	.byte 6
D_laser_bullet_delay_tbl:
	.byte 10,7,4,1
	.byte 7,5,3,1
D_weapon_sound_tbl:
	.byte 10,12,16,18
D_weapon_bullet_sprite_code_tbl:
	.byte 14,30,31,34,31,0
D_bullet_initial_pos_ptr_tbl:
	.word D_bullet_initial_pos_00+0
	.word D_bullet_initial_pos_01+0
	.word D_bullet_initial_pos_02+0
	.word D_bullet_initial_pos_03+0
D_bullet_initial_pos_00:
	.byte 5,229
	.byte 13,240
	.byte 16,251
	.byte 13,6
	.byte 16,9
	.byte 240,9
	.byte 243,6
	.byte 240,251
	.byte 243,240
	.byte 251,229
D_bullet_initial_pos_01:
	.byte 0,240
	.byte 15,241
	.byte 16,0
	.byte 15,15
	.byte 0,16
	.byte 0,16
	.byte 241,15
	.byte 240,0
	.byte 241,241
	.byte 0,240
	.byte 0,16
	.byte 0,16
D_bullet_initial_pos_02:
	.byte 255,232
	.byte 15,240
	.byte 16,250
	.byte 15,8
	.byte 16,11
	.byte 240,11
	.byte 241,8
	.byte 240,250
	.byte 241,240
	.byte 255,232
D_bullet_initial_pos_03:
	.byte 0,240
	.byte 15,241
	.byte 16,0
	.byte 15,15
	.byte 0,16
	.byte 0,16
	.byte 241,15
	.byte 240,0
	.byte 241,241
	.byte 0,240
	.byte 0,240
	.byte 0,240
D_bullet_velocity_ptr_tbl:
	.word D_bullet_velocity_normal+0
	.word D_bullet_velocity_rapid+0
	.word D_bullet_velocity_rapid+0
	.word D_bullet_velocity_rapid+0
	.word D_bullet_velocity_f+0
	.word D_bullet_velocity_f_rapid+0
D_bullet_velocity_normal:
	.byte 0,0,253,0
	.byte 2,31,253,225
	.byte 3,0,0,0
	.byte 2,31,2,31
	.byte 3,0,0,0
	.byte 253,0,0,0
	.byte 253,225,2,31
	.byte 253,0,0,0
	.byte 253,225,253,225
	.byte 0,0,253,0
	.byte 0,0,253,0
	.byte 0,0,3,0
D_bullet_velocity_rapid:
	.byte 0,0,252,0
	.byte 2,212,253,44
	.byte 4,0,0,0
	.byte 2,212,2,212
	.byte 4,0,0,0
	.byte 252,0,0,0
	.byte 253,44,2,212
	.byte 252,0,0,0
	.byte 253,44,253,44
	.byte 0,0,252,0
	.byte 0,0,252,0
	.byte 0,0,4,0
D_bullet_velocity_f_rapid:
	.byte 0,0,254,0
	.byte 1,106,254,150
	.byte 2,0,0,0
	.byte 1,106,1,106
	.byte 2,0,0,0
	.byte 254,0,0,0
	.byte 254,150,1,106
	.byte 254,0,0,0
	.byte 254,150,254,150
	.byte 0,0,254,0
	.byte 0,0,254,0
	.byte 0,0,2,0
D_bullet_velocity_f:
	.byte 0,0,254,128
	.byte 1,15,254,241
	.byte 1,128,0,0
	.byte 1,15,1,15
	.byte 1,128,0,0
	.byte 254,128,0,0
	.byte 254,241,1,15
	.byte 254,128,0,0
	.byte 254,241,254,241
	.byte 0,0,254,128
	.byte 0,0,254,128
	.byte 0,0,1,128
D_f_bullet_initialization_tbl:
	.byte 12,0,240
	.byte 14,11,245
	.byte 0,16,0
	.byte 2,11,11
	.byte 0,16,0
	.byte 8,240,0
	.byte 6,245,11
	.byte 8,240,0
	.byte 10,245,245
	.byte 12,0,240
	.byte 12,0,240
	.byte 4,0,16
D_player_aim_dir_ptr_tbl:
	.byte 0,4,8,12,8,24,20,24,28,0,0,16
D_s_bullet_num_index_modifier_tbl:
	.byte 0,1,255,2,254
D_s_bullet_y_vel_ptr_tbl:
	.word D_s_bullet_y_vel_normal_tbl+0
	.word D_s_bullet_y_vel_rapid_fire_tbl+0
D_s_bullet_x_vel_ptr_tbl:
	.word D_s_bullet_x_vel_normal_tbl+0
	.word D_s_bullet_x_vel_rapid_fire_tbl+0
D_s_bullet_y_vel_normal_tbl:
	.byte 3,253
	.byte 15,253
	.byte 60,253
	.byte 132,253
	.byte 225,253
	.byte 86,254
	.byte 221,254
	.byte 109,255
D_s_bullet_x_vel_normal_tbl:
	.byte 0,0
	.byte 147,0
	.byte 35,1
	.byte 170,1
	.byte 31,2
	.byte 124,2
	.byte 196,2
	.byte 241,2
	.byte 253,2
	.byte 241,2
	.byte 196,2
	.byte 124,2
	.byte 31,2
	.byte 170,1
	.byte 35,1
	.byte 147,0
	.byte 0,0
	.byte 109,255
	.byte 221,254
	.byte 86,254
	.byte 225,253
	.byte 132,253
	.byte 60,253
	.byte 15,253
	.byte 3,253
	.byte 15,253
	.byte 60,253
	.byte 132,253
	.byte 225,253
	.byte 86,254
	.byte 221,254
	.byte 109,255
D_s_bullet_y_vel_rapid_fire_tbl:
	.byte 132,252
	.byte 146,252
	.byte 198,252
	.byte 26,253
	.byte 135,253
	.byte 15,254
	.byte 173,254
	.byte 85,255
D_s_bullet_x_vel_rapid_fire_tbl:
	.byte 0,0
	.byte 171,0
	.byte 83,1
	.byte 241,1
	.byte 121,2
	.byte 230,2
	.byte 58,3
	.byte 110,3
	.byte 124,3
	.byte 110,3
	.byte 58,3
	.byte 230,2
	.byte 121,2
	.byte 241,1
	.byte 83,1
	.byte 171,0
	.byte 0,0
	.byte 85,255
	.byte 173,254
	.byte 15,254
	.byte 135,253
	.byte 26,253
	.byte 198,252
	.byte 146,252
	.byte 132,252
	.byte 146,252
	.byte 198,252
	.byte 26,253
	.byte 135,253
	.byte 15,254
	.byte 173,254
	.byte 85,255
D_player_bullet_routine_ptr_tbl:
	.word 0
	.word D_player_bullet_routine_01_ptr_tbl+0
	.word D_player_bullet_routine_02_ptr_tbl+0
	.word D_player_bullet_routine_03_ptr_tbl+0
	.word D_player_bullet_routine_04_ptr_tbl+0
	.word D_player_bullet_routine_05_ptr_tbl+0
	.word 0
	.word D_player_bullet_routine_indoor_01_ptr_tbl+0
	.word D_player_bullet_routine_indoor_02_ptr_tbl+0
	.word D_player_bullet_routine_indoor_03_ptr_tbl+0
	.word D_player_bullet_routine_indoor_04_ptr_tbl+0
	.word D_player_bullet_routine_indoor_05_ptr_tbl+0
D_player_bullet_routine_01_ptr_tbl:
	.word pm(.L13902)
	.word pm(.L13947)
	.word pm(.L14119)
D_player_bullet_routine_02_ptr_tbl:
	.word pm(.L13902)
	.word pm(.L13947)
	.word pm(.L14119)
D_player_bullet_routine_03_ptr_tbl:
	.word pm(.L13902)
	.word pm(.L13950)
	.word pm(.L14119)
D_player_bullet_routine_04_ptr_tbl:
	.word pm(.L13902)
	.word pm(.L13956)
	.word pm(.L14119)
D_player_bullet_routine_05_ptr_tbl:
	.word pm(.L13903)
	.word pm(.L13947)
	.word pm(.L14119)
D_player_bullet_routine_indoor_01_ptr_tbl:
	.word pm(.L13938)
	.word pm(.L13970)
	.word pm(.L14119)
D_player_bullet_routine_indoor_02_ptr_tbl:
	.word pm(.L13938)
	.word pm(.L13970)
	.word pm(.L14119)
D_player_bullet_routine_indoor_03_ptr_tbl:
	.word pm(.L13938)
	.word pm(.L13972)
	.word pm(.L14119)
D_player_bullet_routine_indoor_04_ptr_tbl:
	.word pm(.L13938)
	.word pm(.L13975)
	.word pm(.L14119)
D_player_bullet_routine_indoor_05_ptr_tbl:
	.word pm(.L13939)
	.word pm(.L13989)
	.word pm(.L14119)
D_l_bullet_sprite_code_tbl:
	.byte 35,0
	.byte 37,128
	.byte 36,0
	.byte 37,0
	.byte 36,0
	.byte 36,64
	.byte 37,64
	.byte 36,64
	.byte 37,192
	.byte 35,0
	.byte 35,128
	.byte 35,128
D_f_bullet_outdoor_y_swirl_amt_tbl:
	.byte 0,250,245,242
D_f_bullet_outdoor_x_swirl_amt_tbl:
	.byte 241,242,245,250,0,6,11,14,15,14,11,6,0,250,245,242
D_f_bullet_indoor_pos_adj_ptr_tbl:
	.word D_f_bullet_indoor_x_adj_tbl_00+0
	.word D_f_bullet_indoor_y_adj_tbl_00+0
	.word D_f_bullet_indoor_x_adj_tbl_01+0
	.word D_f_bullet_indoor_y_adj_tbl_01+0
	.word D_f_bullet_indoor_x_adj_tbl_02+0
	.word D_f_bullet_indoor_y_adj_tbl_02+0
D_f_bullet_indoor_y_adj_tbl_02:
	.byte 0,252,248,245
D_f_bullet_indoor_x_adj_tbl_02:
	.byte 245,245,248,252,0,4,8,11,11,11,8,4,0,252,248,245
D_f_bullet_indoor_y_adj_tbl_01:
	.byte 0,253,251,249
D_f_bullet_indoor_x_adj_tbl_01:
	.byte 249,249,251,253,0,3,5,7,7,7,5,3,0,253,251,249
D_f_bullet_indoor_y_adj_tbl_00:
	.byte 0,255,254,253
D_f_bullet_indoor_x_adj_tbl_00:
	.byte 253,253,254,255,0,1,2,3,3,3,2,1,0,255,254,253
D_f_bullet_indoor_delay_cutoff_tbl:
	.byte 28,14
	.byte 14,7
D_s_bullet_pos_mod_tbl:
	.byte 0,0
	.byte 32,0
	.byte 224,255
	.byte 64,0
	.byte 192,255
	.byte 0,0
	.byte 64,0
	.byte 192,255
	.byte 128,0
	.byte 128,255
D_l_bullet_indoor_x_cutoff_tbl:
	.byte 64,80,96,116,140,160,176,192
D_l_bullet_indoor_sprite_code_tbl:
	.byte 146,132,131,130,35,130,131,132,146
D_weapon_strength:
	.byte 0
	.byte 2
	.byte 1
	.byte 3
	.byte 2
D_level_spawn_position_index:
	.byte 0,1,2,1,0,0,0,0
D_vertical_spawn_position:
	.byte 32,96,80,96
	.byte 32,96,80,96
D_horizontal_spawn_position:
	.byte 48,112,48,112
	.byte 32,144,32,144
D_player_sprite_sequence_tbl:
	.byte 4,4,6
D_player_died_x_velocity_tbl:
	.byte 255
	.byte 0
	.byte 0
D_calc_player_x_vel_lvl_boss_max_x_scroll_tbl:
	.byte 144,255,255,255,160,208,176,176
D_level_right_edge_x_pos_tbl:
	.byte 230,224,208
D_level_left_edge_x_pos_tbl:
	.byte 26,32,48
D_landing_y_position_tbl:
	.byte 0,201,168
D_d_pad_player_aim_tbl:
	.byte 2,2,7,2,4,3,6,2,0,1,8,2,7,2,7,2
	.byte 7,2,7,2,5,3,6,2,9,1,8,2,7,2,7,2
	.byte 0,2,7,0,0,2,7,2,0,1,8,2,7,2,7,2
	.byte 0,2,7,0,10,3,6,2,0,1,8,2,7,2,7,2
D_level_2_4_boss_graphics_data:
	.word D_level_2_4_boss_supertiles_screen_ptr_table+0
	.word D_level_2_4_boss_supertile_data+0
	.word D_level_2_4_boss_palette_data+0
D_bullet_hit_sound_tbl:
	.byte 22,22,22,24,20
D_collision_code_f_base_tbl:
	.byte 0,251,10,10
	.byte 248,252,16,8
	.byte 244,245,4,22
	.byte 241,252,29,8
	.byte 254,254,4,4
D_collision_code_f_adj_tbl:
	.byte 250,248,12,255
	.byte 250,254,12,255
	.byte 248,250,255,12
	.byte 254,246,255,20
D_collision_box_codes_tbl:
	.word D_collision_box_codes_00+0
	.word D_collision_box_codes_01+0
	.word D_collision_box_codes_02+0
	.word D_collision_box_codes_03+0
	.word D_collision_box_codes_04+0
D_collision_box_codes_00:
	.byte 241,247,40,18
	.byte 254,249,20,20
	.byte 248,243,26,26
	.byte 242,237,38,38
	.byte 224,240,8,32
	.byte 253,248,16,16
	.byte 245,247,32,18
	.byte 231,226,60,60
	.byte 241,226,40,60
	.byte 228,211,72,90
	.byte 0,246,22,22
	.byte 8,241,18,30
	.byte 245,241,32,30
	.byte 234,236,55,40
	.byte 243,243,17,26
D_collision_box_codes_01:
	.byte 234,248,30,16
	.byte 246,250,12,12
	.byte 241,245,18,22
	.byte 234,238,36,36
	.byte 224,240,8,32
	.byte 245,249,14,14
	.byte 237,248,30,16
	.byte 223,227,58,58
	.byte 233,227,38,58
	.byte 220,212,70,88
	.byte 248,247,20,20
	.byte 0,242,16,28
	.byte 237,242,30,28
	.byte 226,237,53,38
	.byte 243,241,18,30
D_collision_box_codes_02:
	.byte 244,241,13,30
	.byte 243,244,4,24
	.byte 236,237,16,38
	.byte 230,231,28,50
	.byte 224,240,8,32
	.byte 241,242,6,28
	.byte 233,241,22,30
	.byte 219,220,50,72
	.byte 229,220,30,72
	.byte 216,205,62,102
	.byte 244,240,25,34
	.byte 252,235,8,42
	.byte 227,242,26,28
	.byte 222,230,45,52
	.byte 233,234,13,44
D_collision_box_codes_03:
	.byte 243,248,36,16
	.byte 240,251,31,10
	.byte 234,245,43,22
	.byte 227,238,57,36
	.byte 224,240,8,32
	.byte 238,249,35,14
	.byte 230,248,51,16
	.byte 216,227,79,58
	.byte 226,227,59,58
	.byte 213,212,91,88
	.byte 241,247,41,20
	.byte 249,242,37,28
	.byte 228,242,53,28
	.byte 218,237,74,38
	.byte 230,241,42,30
D_collision_box_codes_04:
	.byte 238,245,36,22
	.byte 252,252,8,8
	.byte 245,245,22,22
	.byte 239,239,34,34
	.byte 224,240,8,32
	.byte 250,250,12,12
	.byte 243,250,22,12
	.byte 228,228,56,56
	.byte 238,228,36,56
	.byte 225,213,68,86
	.byte 253,248,18,18
	.byte 5,243,14,26
	.byte 243,243,26,26
	.byte 231,238,51,36
	.byte 242,242,19,28
D_enemy_routine_ptr_tbl:
	.word D_weapon_item_routine_ptr_tbl+-2
	.word D_enemy_bullet_routine_ptr_tbl+-2
	.word D_weapon_box_routine_ptr_tbl+-2
	.word D_flying_capsule_routine_ptr_tbl+-2
	.word D_rotating_gun_routine_ptr_tbl+-2
	.word D_soldier_routine_ptr_tbl+-2
	.word D_sniper_routine_ptr_tbl+-2
	.word D_red_turret_routine_ptr_tbl+-2
	.word D_wall_cannon_routine_ptr_tbl+-2
	.word D_enemy_routine_do_nothing_ptr_tbl+-2
	.word D_wall_plating_routine_ptr_tbl+-2
	.word D_mortar_shot_routine_ptr_tbl+-2
	.word D_scuba_soldier_routine_ptr_tbl+-2
	.word D_enemy_routine_do_nothing_ptr_tbl+-2
	.word D_turret_man_routine_ptr_tbl+-2
	.word D_turret_man_bullet_routine_ptr_tbl+-2
D_enemy_routine_do_nothing_ptr_tbl:
	.word 0
D_explosion_type_ptr_tbl:
	.word D_explosion_type_00+0
	.word D_explosion_type_01+0
	.word D_explosion_type_02+0
	.word D_explosion_type_03+0
D_explosion_type_00:
	.byte 56,57,58
D_explosion_type_01:
	.byte 55,53,54,55
D_explosion_type_02:
	.byte 157,158,159
D_explosion_type_03:
	.byte 54,55
D_score_codes_tbl:
	.byte 0
	.byte 1
	.byte 3
	.byte 5
	.byte 10
	.byte 20
	.byte 30
	.byte 50
	.byte 100
	.byte 150
D_enemy_destroyed_routine_ptr_tbl:
	.word D_enemy_destroyed_routine_00+0
	.word D_enemy_destroyed_routine_01+0
	.word D_enemy_destroyed_routine_02+0
	.word D_enemy_destroyed_routine_01+0
	.word D_enemy_destroyed_routine_03+0
	.word D_enemy_destroyed_routine_04+0
	.word D_enemy_destroyed_routine_05+0
	.word D_enemy_destroyed_routine_06+0
	.word D_enemy_destroyed_routine_00+0
D_enemy_destroyed_routine_00:
	.byte 4
	.byte 83
D_enemy_destroyed_routine_01:
	.byte 117
	.byte 86
	.byte 80
	.byte 68
	.byte 68
	.byte 67
	.byte 51
	.byte 32
	.byte 67
D_enemy_destroyed_routine_02:
	.byte 69
	.byte 83
	.byte 51
D_enemy_destroyed_routine_03:
	.byte 67
	.byte 51
	.byte 67
	.byte 84
D_enemy_destroyed_routine_04:
	.byte 48
	.byte 34
	.byte 36
D_enemy_destroyed_routine_05:
	.byte 101
	.byte 51
	.byte 80
	.byte 165
	.byte 32
D_enemy_destroyed_routine_06:
	.byte 0
	.byte 7
	.byte 48
	.byte 5
	.byte 48
	.byte 68
	.byte 53
	.byte 80
	.byte 67
	.byte 52
	.byte 99
	.byte 64
D_far_segment_code_tbl:
	.byte 255,148,140,132,124,116,108
D_weapon_item_indoor_vel_tbl:
	.byte 170,0
	.byte 113,0
	.byte 56,0
	.byte 0,0
	.byte 200,255
	.byte 143,255
	.byte 86,255
D_enemy_prop_ptr_tbl:
	.word D_enemy_prop_00+0
	.word D_enemy_prop_01+0
	.word D_enemy_prop_02+0
	.word D_enemy_prop_01+0
	.word D_enemy_prop_04+0
	.word D_enemy_prop_05+0
	.word D_enemy_prop_06+0
	.word D_enemy_prop_07+0
	.word D_enemy_prop_00+0
D_enemy_prop_00:
	.byte 130,34,1,0
	.byte 128,0,1,0
	.byte 15,50,240,0
D_enemy_prop_01:
	.byte 11,50,1,0
	.byte 143,34,8,0
	.byte 131,16,1,0
	.byte 131,48,1,0
	.byte 143,48,8,0
	.byte 15,82,241,0
	.byte 0,0,1,0
	.byte 15,66,240,0
	.byte 138,5,1,0
	.byte 131,66,1,0
	.byte 0,0,1,0
	.byte 14,51,10,0
	.byte 128,1,1,0
	.byte 15,66,16,0
	.byte 12,130,32,0
	.byte 137,0,1,0
	.byte 141,2,1,0
D_enemy_prop_02:
	.byte 47,34,5,0
	.byte 129,3,1,0
	.byte 159,53,4,0
	.byte 159,5,1,0
	.byte 19,22,1,0
	.byte 19,22,1,0
D_enemy_prop_04:
	.byte 19,54,1,0
	.byte 19,22,1,0
	.byte 137,0,241,0
	.byte 129,0,241,0
	.byte 143,19,2,1
	.byte 143,2,1,0
	.byte 10,21,1,0
D_enemy_prop_05:
	.byte 3,48,1,0
	.byte 3,48,1,0
	.byte 129,0,241,0
	.byte 192,4,240,0
	.byte 128,2,240,0
D_enemy_prop_06:
	.byte 129,0,240,0
	.byte 143,49,5,0
	.byte 141,131,241,2
	.byte 14,82,241,0
	.byte 129,0,240,0
	.byte 129,2,241,0
	.byte 133,121,240,0
	.byte 129,0,240,0
	.byte 141,147,32,0
D_enemy_prop_07:
	.byte 2,32,1,0
	.byte 10,18,1,0
	.byte 129,15,240,0
	.byte 129,15,240,0
	.byte 129,15,240,0
	.byte 4,157,1,2
	.byte 128,5,1,0
	.byte 128,10,240,0
	.byte 141,15,16,0
	.byte 12,15,16,0
	.byte 129,0,240,0
	.byte 110,12,3,0
	.byte 110,12,3,0
	.byte 12,147,32,0
	.byte 143,114,8,0
	.byte 137,0,1,0
	.byte 4,120,1,2
	.byte 6,34,1,1
	.byte 6,66,1,1
	.byte 2,34,1,0
	.byte 6,51,1,1
	.byte 6,98,16,1
	.byte 4,167,1,3
D_wall_cannon_routine_ptr_tbl:
	.word pm(.L19892)
	.word pm(.L19897)
	.word pm(.L19918)
	.word pm(.L19944)
	.word pm(.L19960)
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
D_wall_cannon_bullet_x_offset:
	.byte 248,0,8
D_wall_cannon_bullet_type_and_angle:
	.byte 72,70,68
D_wall_plating_routine_ptr_tbl:
	.word pm(.L19971)
	.word pm(.L19973)
	.word pm(.L19989)
	.word pm(.L19990)
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
D_turret_man_routine_ptr_tbl:
	.word 0
	.word 0
	.word 0
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
D_turret_man_bullet_routine_ptr_tbl:
	.word 0
	.word 0
	.word pm(.L18989)
D_scuba_soldier_routine_ptr_tbl:
	.word 0
	.word 0
	.word 0
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
D_mortar_shot_routine_ptr_tbl:
	.word 0
	.word 0
	.word 0
	.word pm(.L18906)
	.word pm(.L18948)
	.word pm(.L18988)
	.word pm(.L18909)
	.word pm(.L18948)
	.word pm(.L18988)
D_bullet_fract_vel_dir_lookup_tbl:
	.byte 0,2,4,6,8,10
	.byte 12,10,8,6,4,2
	.byte 0,2,4,6,8,10
	.byte 12,10,8,6,4,2
D_bullet_fract_vel_tbl:
	.byte 0,255
	.byte 66,247
	.byte 128,221
	.byte 181,181
	.byte 221,128
	.byte 247,66
	.byte 255,0
D_quadrant_aim_dir_lookup_ptr_tbl:
	.word D_quadrant_aim_dir_00+0
	.word D_quadrant_aim_dir_01+0
	.word D_quadrant_aim_dir_02+0
D_quadrant_aim_dir_00:
	.byte 0,0,0,0
	.byte 50,17,0,0
	.byte 50,17,17,17
	.byte 50,34,17,17
	.byte 51,34,17,17
	.byte 51,34,34,17
	.byte 51,34,34,17
	.byte 51,34,34,34
D_quadrant_aim_dir_01:
	.byte 0,0,0,0
	.byte 99,33,17,17
	.byte 100,50,33,17
	.byte 101,67,34,34
	.byte 101,68,51,34
	.byte 101,84,51,50
	.byte 101,84,67,51
	.byte 101,84,68,51
D_quadrant_aim_dir_02:
	.byte 128,0,0,0
	.byte 248,83,50,33
	.byte 251,134,84,51
	.byte 253,168,117,84
	.byte 254,185,135,101
	.byte 254,203,152,118
	.byte 254,219,169,135
	.byte 255,220,186,152
.balign 2
.section .bss.base,"aw",@nobits
.global nes_globals
nes_globals:
.global nes_002
nes_002: .space 1
.global nes_00d
nes_00d: .space 1
.global nes_016
nes_016: .space 1
.global nes_01a
nes_01a: .space 1
.global nes_01c
nes_01c: .space 1
.global nes_020
nes_020: .space 1
.global nes_022
nes_022: .space 1
.global nes_025
nes_025: .space 1
.global nes_026
nes_026: .space 1
.global nes_029
nes_029: .space 1
.global nes_02a
nes_02a: .space 1
.global nes_02b
nes_02b: .space 1
.global nes_02c
nes_02c: .space 1
.global nes_02d
nes_02d: .space 1
.global nes_02f
nes_02f: .space 1
.global nes_030
nes_030: .space 1
.global nes_037
nes_037: .space 1
.global nes_03b
nes_03b: .space 1
.global nes_03c
nes_03c: .space 1
.global nes_03d
nes_03d: .space 1
.global nes_03e
nes_03e: .space 1
.global nes_03f
nes_03f: .space 1
.global nes_040
nes_040: .space 1
.global nes_041
nes_041: .space 1
.global nes_042
nes_042: .space 1
.global nes_043
nes_043: .space 1
.global nes_044
nes_044: .space 1
.global nes_045
nes_045: .space 1
.global nes_046
nes_046: .space 1
.global nes_047
nes_047: .space 1
.global nes_048
nes_048: .space 1
.global nes_058
nes_058: .space 1
.global nes_060
nes_060: .space 1
.global nes_061
nes_061: .space 1
.global nes_062
nes_062: .space 1
.global nes_063
nes_063: .space 1
.global nes_064
nes_064: .space 1
.global nes_065
nes_065: .space 1
.global nes_066
nes_066: .space 1
.global nes_067
nes_067: .space 1
.global nes_068
nes_068: .space 1
.global nes_073
nes_073: .space 1
.global nes_074
nes_074: .space 1
.global nes_07d
nes_07d: .space 1
.global nes_082
nes_082: .space 1
.global nes_083
nes_083: .space 1
.global nes_084
nes_084: .space 1
.global nes_086
nes_086: .space 1
.global nes_087
nes_087: .space 1
.global nes_088
nes_088: .space 1
.global nes_089
nes_089: .space 1
.global nes_08a
nes_08a: .space 1
.global nes_08c
nes_08c: .space 1
.global nes_08d
nes_08d: .space 1
.global nes_08e
nes_08e: .space 1
.global nes_0df
nes_0df: .space 1
.global nes_0fc
nes_0fc: .space 1
.global nes_0ff
nes_0ff: .space 1
.global nes_190
nes_190: .space 1
.global nes_191
nes_191: .space 1
.global nes_194
nes_194: .space 1
.global nes_7e0
nes_7e0: .space 1
.global nes_7e1
nes_7e1: .space 1
.global nes_7e2
nes_7e2: .space 1
.global nes_7e3
nes_7e3: .space 1
.global nes_7e4
nes_7e4: .space 1
.global nes_7e5
nes_7e5: .space 1
.global base_scratch
base_scratch: .space 18
.global base_buffer
base_buffer: .space 1
.global base_sound_head
base_sound_head: .space 1
.global base_sound_tail
base_sound_tail: .space 1
.global base_sounds
base_sounds: .space 8
.global base_patch_head
base_patch_head: .space 1
.global base_fence
base_fence: .space 1
.global base_patches
base_patches: .space 48
.global nes_P
nes_P: .space 94
.global nes_E
nes_E: .space 384
.global nes_B
nes_B: .space 336
.global nes_globals_end
nes_globals_end:
