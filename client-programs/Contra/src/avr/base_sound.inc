/* Translated from the NES disassembly by tools/export_sound.py; do not edit. */
.L6724:
G_mute_pulse_channel:
	ldi r24,48
	mov r18,r24
	ldi r19,0
	call sound_port_x
	rjmp .L6736
.L6728:
G_mute_unmute_pulse_channel:
	call ptr_Y_S
	ldd r24,Y+36
	andi r24,65
	lds r18,nes_sound+47
	or r24,r18
	brne .L6724
.L6732:
G_unmute_pulse_channel:
	call ptr_Y_T
	ldd r24,Y+30
	ldd r18,Y+12
	or r24,r18
	mov r18,r24
	ldi r19,0
	call sound_port_y
.L6736:
G_set_pulse_timer_and_length:
	call ptr_Y_T
	ldd r24,Y+48
	mov r18,r24
	ldi r19,2
	call sound_port_y
	call ptr_Y_S
	ldd r24,Y+12
	mov r18,r24
	ldi r19,3
	call sound_port_y
	ret
.L6742:
G_sound_check_pause:
	lds r24,nes_025
	lds r18,nes_sound+47
	cp r24,r18
	breq .L6764
	sts nes_sound+47,r24
	tst r24
	breq .L6749
	rjmp .L7535
.L6749:
	lds r24,nes_sound+10
	tst r24
	breq .L6759
	lds r24,nes_sound+40
	tst r24
	brpl .L6755
	lds r24,nes_sound+45
	mov r18,r24
	ldi r19,1
	call sound_port
.L6755:
	ldi r16,4
	ldi r17,0
	call .L6732
	ret
.L6759:
	lds r24,nes_sound+6
	tst r24
	breq .L6764
	ldi r16,0
	ldi r17,0
	call .L6728
.L6764:
G_sound_check_exit:
	ret
S_handle_sound_slots:
.L6765:
G_handle_sound_slots:
	call .L6742
	ldi r16,0
	ldi r17,0
.L6768:
	sts nes_sound+32,r16
	sts nes_sound+35,r17
	call ptr_Y_S
	ldd r24,Y+6
	tst r24
	breq .L6774
	call .L6788
.L6774:
	inc r16
	cpi r16,6
	breq .L6787
	cpi r16,5
	brne .L6781
	ldi r24,12
	rjmp .L6785
.L6781:
	mov r24,r16
	lsl r24
	lsl r24
	andi r24,15
.L6785:
	mov r17,r24
	rjmp .L6768
.L6787:
G_sound_music_entry_exit:
	ret
.L6788:
G_handle_sound_code:
	lds r24,nes_sound+47
	tst r24
	breq .L6793
	ldd r24,Y+6
	cpi r24,84
	brne .L6787
.L6793:
	call .L7379
	ldd r24,Y+36
	ldd r18,Y+0
	dec r18
	std Y+0,r18
	brne .L6798
	rjmp .L6938
.L6798:
	andi r24,65
	breq .Lo123
	rjmp .L6848
.Lo123:
	cpi r16,2
	brne .Lo125
	rjmp .L6848
.Lo125:
	cpi r16,3
	brne .Lo127
	rjmp .L6848
.Lo127:
	cpi r16,2
	brcc .L6813
	call ptr_Y_T
	ldd r24,Y+54
	tst r24
	brmi .L6813
	ldd r18,Y+56
	inc r18
	std Y+56,r18
	ldd r24,Y+60
	ldd r18,Y+56
	cp r24,r18
	brcc .L6813
	call .L6891
.L6813:
	call ptr_Y_S
	ldd r24,Y+36
	andi r24,32
	brne .L6818
	ldd r24,Y+30
	tst r24
	brpl .Lo149
	rjmp .L6869
.Lo149:
.L6818:
	ldd r24,Y+36
	mov r17,r24
	andi r24,4
	breq .Lo154
	rjmp .L6859
.Lo154:
.L6822:
G_lvl_config_pulse:
	ldd r24,Y+30
	lsl r24
	mov r17,r24
	ldi r30,lo8(D_pulse_volume_ptr_tbl)
	ldi r31,hi8(D_pulse_volume_ptr_tbl)
	call lpm_y
	mov r24,r0
	mov r22,r24
	ldi r30,lo8(D_pulse_volume_ptr_tbl+1)
	ldi r31,hi8(D_pulse_volume_ptr_tbl+1)
	call lpm_y
	mov r24,r0
	mov r23,r24
.L6829:
G_lvl_pulse_volume_byte:
	ldd r24,Y+42
	mov r17,r24
	movw r30,r22
	call lpm_y
	mov r24,r0
	cpi r24,254
	brcc .L6849
	ldd r18,Y+42
	inc r18
	std Y+42,r18
	andi r24,31
.L6836:
G_set_pulse_config_a:
	call ptr_Y_T
	std Y+30,r24
.L6837:
G_set_pulse_config:
	cpi r24,2
	brcs .L6843
	lds r18,nes_sound+60
	sub r24,r18
	brpl .L6843
	ldi r24,0
.L6843:
	ldd r18,Y+12
	or r24,r18
	call .L7392
	brcs .L6847
	mov r18,r24
	ldi r19,0
	call sound_port_x
.L6847:
	lds r16,nes_sound+32
.L6848:
G_handle_sound_code_exit_00:
	ret
.L6849:
G_lvl_pulse_volume_ctrl_code:
	brne .L6855
	inc r17
	movw r30,r22
	call lpm_y
	mov r24,r0
	std Y+42,r24
	call .L6862
	rjmp .L6829
.L6855:
G_disable_lvl_pulse_ctrl_exit:
	ldd r24,Y+36
	ori r24,4
	std Y+36,r24
	ret
.L6859:
G_handle_possible_decrescendo:
	mov r24,r17
	andi r24,2
	brne .L6879
.L6862:
G_check_decrescendo_end_pause:
	ldd r24,Y+0
	ldd r18,Y+48
	cp r24,r18
	brcc .L6868
	ldd r24,Y+36
	ori r24,6
	std Y+36,r24
.L6868:
	ret
.L6869:
G_lower_pulse_volume:
	ldd r18,Y+42
	dec r18
	std Y+42,r18
	brmi .L6875
	call ptr_Y_T
	ldd r18,Y+30
	dec r18
	std Y+30,r18
	brmi .L6883
	ldd r24,Y+30
	rjmp .L6837
.L6875:
	ldd r24,Y+36
	ori r24,32
	std Y+36,r24
	rjmp .L6855
.L6879:
G_resume_decrescendo:
	call ptr_Y_T
	ldd r18,Y+30
	dec r18
	std Y+30,r18
	breq .L6883
	ldd r24,Y+30
	rjmp .L6837
.L6883:
G_handle_sound_code_exit_01:
	ldd r18,Y+30
	inc r18
	std Y+30,r18
	ret
.L6885:
G_read_low_sound_cmd:
	movw r30,r20
	call lpm_y
	mov r24,r0
	cpi r24,253
	brcs .L6890
	andi r24,15
	rjmp .L7201
.L6890:
	rjmp .L6995
.L6891:
G_pulse_sustain_note:
	mov r24,r17
	push r24
	lds r17,nes_sound+35
	ldd r18,Y+60
	sub r24,r18
	mov r22,r24
	ldd r24,Y+62
	andi r24,240
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	cp r24,r22
	brne .L6913
	ldd r24,Y+60
	std Y+56,r24
	ldd r18,Y+54
	inc r18
	std Y+54,r18
	ldd r24,Y+54
	cpi r24,4
	brcs .L6913
	std Y+54,r1
.L6913:
	ldd r24,Y+54
	andi r24,1
	brne .L6922
	ldd r24,Y+58
.L6917:
	mov r18,r24
	ldi r19,2
	call sound_port_y
	pop r24
	mov r17,r24
	ret
.L6922:
	ldd r24,Y+62
	andi r24,15
	mov r22,r24
	ldd r24,Y+54
	andi r24,2
	brne .L6934
	mov r24,r22
	ldd r18,Y+58
	add r24,r18
	brcc .L6917
	ldi r24,255
	rjmp .L6917
.L6934:
	ldd r24,Y+58
	sub r24,r22
	rjmp .L6917
.L6938:
G_read_sound_command_00:
	lsr r24
	brcc .Lo341
	rjmp .L6885
.Lo341:
.L6940:
G_read_high_sound_cmd:
	lds r24,nes_sound+32
	cpi r24,3
	breq .L6961
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,240
	cpi r24,192
	brcc .L6948
	rjmp .L7079
.L6948:
	andi r24,48
	lsr r24
	lsr r24
	lsr r24
	mov r16,r24
	ldi r30,lo8(D_sound_cmd_ptr_tbl)
	ldi r31,hi8(D_sound_cmd_ptr_tbl)
	call lpm_x
	mov r24,r0
	mov r22,r24
	ldi r30,lo8(D_sound_cmd_ptr_tbl+1)
	ldi r31,hi8(D_sound_cmd_ptr_tbl+1)
	call lpm_x
	mov r24,r0
	mov r23,r24
	lds r16,nes_sound+32
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,15
	movw r30,r22
	ijmp
.L6961:
G_parse_percussion_cmd:
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,240
	cpi r24,240
	brne .L6968
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,15
	rjmp .L7201
.L6968:
	cpi r24,208
	breq .L6971
	rjmp .L7329
.L6971:
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,15
	call ptr_Y_T
	std Y+18,r24
	inc r17
	rjmp .L6961
.L6976:
G_play_percussive_sound:
	movw r30,r20
	call lpm_y
	mov r24,r0
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	cpi r24,12
	breq .L6992
	mov r16,r24
	sts nes_sound+33,r24
	ldi r30,lo8(D_percussion_tbl)
	ldi r31,hi8(D_percussion_tbl)
	call lpm_x
	mov r24,r0
	call .L14407
	lds r24,nes_sound+33
	cpi r24,3
	brcs .L6992
	ldi r24,2
	call .L14407
.L6992:
	lds r16,nes_sound+32
	ret
.L6995:
G_interpret_sound_byte:
	andi r24,240
	cpi r24,32
	brne .L7010
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,15
	brne .L7003
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
.L7003:
	call ptr_Y_T
	std Y+18,r24
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	std Y+12,r24
	inc r17
	breq .L7010
	rjmp .L6885
.L7010:
	cpi r24,16
	brne .L7040
	movw r30,r20
	call lpm_y
	mov r24,r0
	inc r17
	cpi r24,16
	brne .L7036
	movw r30,r20
	call lpm_y
	mov r24,r0
	tst r24
	brne .L7023
	call ptr_Y_S
	ldd r24,Y+36
	andi r24,127
	std Y+36,r24
	ldi r24,127
	rjmp .L7027
.L7023:
	call ptr_Y_S
	ldd r24,Y+36
	ori r24,128
	std Y+36,r24
	movw r30,r20
	call lpm_y
	mov r24,r0
.L7027:
	cpi r16,4
	brne .L7030
	sts nes_sound+45,r24
.L7030:
	call .L7392
	brcs .L7033
	mov r18,r24
	ldi r19,1
	call sound_port_x
.L7033:
	lds r16,nes_sound+32
	inc r17
	rjmp .L6885
.L7036:
	call ptr_Y_S
	ldd r24,Y+36
	ori r24,16
	std Y+36,r24
	rjmp .L6885
.L7040:
	call ptr_Y_T
	ldd r24,Y+18
	call ptr_Y_S
	std Y+0,r24
	movw r30,r20
	call lpm_y
	mov r24,r0
	cpi r24,248
	brne .L7047
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
.L7047:
	lsr r24
	lsr r24
	lsr r24
	lsr r24
	call ptr_Y_T
	std Y+0,r24
	ldd r24,Y+12
	andi r24,16
	breq .L7068
	ldd r24,Y+0
	ldd r18,Y+12
	or r24,r18
.L7057:
	call .L7392
	brcs .L7060
	mov r18,r24
	ldi r19,0
	call sound_port_x
.L7060:
	lds r16,nes_sound+32
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,15
	mov r9,r24
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	mov r8,r24
	rjmp .L7134
.L7068:
	ldd r24,Y+12
	rjmp .L7057
.L7070:
G_cfg_triangle_channel:
	lds r24,nes_sound+68
	mov r18,r24
	ldi r19,8
	call sound_port
	rjmp .L7089
.L7073:
G_prep_pulse_set_note:
	call ptr_Y_T
	ldd r24,Y+0
	call .L6836
	call ptr_Y_S
	ldd r24,Y+30
	andi r24,15
	std Y+42,r24
	rjmp .L7089
.L7079:
G_simple_sound_cmd:
	call .L7329
	cpi r16,2
	breq .L7070
	call ptr_Y_S
	ldd r24,Y+30
	tst r24
	brmi .L7073
	std Y+42,r1
	mov r2,r17
	call .L6822
	mov r17,r2
.L7089:
G_clear_mute_set_note:
	call ptr_Y_S
	ldd r24,Y+36
	andi r24,153
	std Y+36,r24
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,240
	lsr r24
	lsr r24
	lsr r24
	mov r16,r24
	mov r24,r17
	push r24
	lds r17,nes_sound+32
	call ptr_Z_S
	ldd r24,Z+50
	tst r24
	breq .L7107
	mov r24,r16
	ldd r18,Z+50
	add r24,r18
	mov r16,r24
.L7107:
	pop r24
	mov r17,r24
	ldi r30,lo8(D_note_period_tbl)
	ldi r31,hi8(D_note_period_tbl)
	call lpm_x
	mov r24,r0
	mov r8,r24
	ldi r30,lo8(D_note_period_tbl+1)
	ldi r31,hi8(D_note_period_tbl+1)
	call lpm_x
	mov r24,r0
	mov r9,r24
	lds r16,nes_sound+32
	call ptr_Y_T
	ldd r24,Y+24
	mov r16,r24
.L7116:
	cpi r16,4
	breq .L7122
	lsr r9
	ror r8
	inc r16
	brne .L7116
.L7122:
	lds r16,nes_sound+32
	cpi r16,2
	brcc .L7134
	call ptr_Y_T
	ldd r24,Y+54
	tst r24
	brmi .L7134
	mov r24,r8
	std Y+58,r24
	call ptr_Y_S
	ldd r24,Y+36
	andi r24,16
	breq .L7133
	call ptr_Y_T
	ldd r18,Y+58
	inc r18
	std Y+58,r18
.L7133:
	lds r16,nes_sound+32
.L7134:
G_set_note:
	call ptr_Y_S
	ldd r24,Y+36
	andi r24,16
	breq .L7140
	inc r8
	brne .L7140
	inc r9
.L7140:
	mov r24,r9
	cpi r16,2
	breq .L7153
	cpi r16,5
	breq .L7152
	ldd r18,Y+12
	cp r24,r18
	brne .L7153
	ldd r24,Y+36
	tst r24
	brmi .L7152
	call ptr_Y_T
	ldd r24,Y+12
	andi r24,16
	brne .L7158
.L7152:
	mov r24,r9
.L7153:
	call ptr_Y_S
	std Y+12,r24
	ori r24,8
	call .L7392
	brcs .L7158
	mov r18,r24
	ldi r19,3
	call sound_port_x
.L7158:
	mov r24,r8
	lds r16,nes_sound+32
	cpi r16,2
	brcc .L7163
	call ptr_Y_T
	std Y+48,r24
.L7163:
	call .L7392
	brcs .L7166
	mov r18,r24
	ldi r19,2
	call sound_port_x
.L7166:
	lds r16,nes_sound+32
.L7167:
G_adv_sound_cmd_addr:
	inc r17
	mov r24,r17
	add r24,r20
	call ptr_Y_S_k
	std Y+18,r24
	ldi r24,0
	adc r24,r21
	std Y+24,r24
	ret
.L7176:
G_restore_parent_sound_cmd_addr:
	call ptr_Y_T
	ldd r24,Y+36
	mov r20,r24
	ldd r24,Y+42
	mov r21,r24
	call ptr_Y_S
	ldd r24,Y+36
	andi r24,247
	std Y+36,r24
	ldi r17,0
	rjmp .L7227
.L7185:
G_low_nibble_f:
	call ptr_Y_S
	ldd r24,Y+36
	andi r24,8
	brne .L7176
	ldd r24,Y+6
	mov r2,r24
.L7191:
G_exe_channel_init_ptr_tbl_routine:
	call ptr_Y_S
	std Y+6,r1
	mov r24,r16
	lsl r24
	mov r16,r24
	ldi r30,lo8(D_channel_init_ptr_tbl)
	ldi r31,hi8(D_channel_init_ptr_tbl)
	call lpm_x
	mov r24,r0
	mov r22,r24
	ldi r30,lo8(D_channel_init_ptr_tbl+1)
	ldi r31,hi8(D_channel_init_ptr_tbl+1)
	call lpm_x
	mov r24,r0
	mov r23,r24
	lds r16,nes_sound+32
	tst r16
	movw r30,r22
	ijmp
.L7201:
G_sound_cmd_routine_03:
	cpi r24,14
	breq .L7218
	brcc .L7185
	call .L7385
	inc r17
	mov r24,r17
	add r24,r20
	call ptr_Y_T_k
	std Y+36,r24
	ldi r24,0
	adc r24,r21
	std Y+42,r24
	call ptr_Y_S
	ldd r24,Y+36
	ori r24,8
	std Y+36,r24
	rjmp .L7226
.L7218:
	call ptr_Y_T
	ldd r18,Y+6
	inc r18
	std Y+6,r18
	ldd r24,Y+6
	inc r17
	movw r30,r20
	call lpm_y
	mov r18,r0
	cp r24,r18
	breq .L7232
	brmi .L7225
	ldd r18,Y+6
	dec r18
	std Y+6,r18
.L7225:
	call .L7385
.L7226:
	call .L7379
.L7227:
G_read_sound_command_01:
	call ptr_Y_S
	ldd r24,Y+36
	lsr r24
	brcs .L7231
	rjmp .L6940
.L7231:
	rjmp .L6885
.L7232:
G_skip_3_read_sound_command_01:
	std Y+6,r1
	inc r17
	inc r17
	inc r17
	mov r24,r17
	add r24,r20
	mov r20,r24
	ldi r24,0
	mov r17,r24
	adc r24,r21
	mov r21,r24
	rjmp .L7227
.L7246:
G_sound_cmd_routine_00:
	call .L7331
	ldi r24,0
	cpi r16,2
	breq .L7251
	call ptr_Y_T
	ldd r24,Y+12
.L7251:
	call .L7392
	brcs .L7254
	mov r18,r24
	ldi r19,0
	call sound_port_x
.L7254:
	lds r16,nes_sound+32
	call ptr_Y_S
	ldd r24,Y+36
	ori r24,64
	std Y+36,r24
	rjmp .L7167
.L7259:
G_sound_cmd_routine_01:
	call ptr_Y_T
	std Y+18,r24
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	cpi r16,2
	breq .L7283
	andi r24,15
	lds r18,nes_sound+60
	sub r24,r18
	brpl .L7270
	rjmp .L7191
.L7270:
	std Y+0,r24
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,240
	std Y+12,r24
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	call ptr_Y_S
	std Y+30,r24
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,15
	std Y+54,r24
	inc r17
	rjmp .L6940
.L7283:
G_set_sound_triangle_config:
	sts nes_sound+68,r24
	inc r17
	rjmp .L6940
.L7286:
G_sound_cmd_routine_02:
	cpi r24,5
	brcc .L7291
	call ptr_Y_T
	std Y+24,r24
	inc r17
	rjmp .L6940
.L7291:
	cpi r24,8
	breq .L7299
	cpi r24,11
	breq .L7304
	cpi r24,12
	breq .L7320
	inc r17
	rjmp .L6940
.L7299:
	call ptr_Y_S
	ldd r24,Y+36
	ldi r18,16
	eor r24,r18
	std Y+36,r24
	inc r17
	rjmp .L6940
.L7304:
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	call ptr_Y_T
	std Y+60,r24
	cpi r24,255
	breq .L7316
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	std Y+62,r24
	std Y+54,r1
	inc r17
	rjmp .L6940
.L7316:
	ldi r24,128
	std Y+54,r24
	inc r17
	rjmp .L6940
.L7320:
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	lsl r24
	call ptr_Y_S
	std Y+50,r24
	inc r17
	rjmp .L6940
.L7326:
G_adv_sound_play_percussive:
	call .L7167
	dec r17
	rjmp .L6976
.L7329:
G_calc_cmd_len_play_percussion:
	movw r30,r20
	call lpm_y
	mov r24,r0
	andi r24,15
.L7331:
G_calc_cmd_delay:
	mov r22,r24
	breq .L7339
	call ptr_Y_T
	ldd r24,Y+18
.L7334:
	ldd r18,Y+18
	add r24,r18
	dec r22
	brne .L7334
	rjmp .L7340
.L7339:
	call ptr_Y_T
	ldd r24,Y+18
.L7340:
	call ptr_Y_S
	std Y+0,r24
	cpi r16,2
	brcc .L7347
	call ptr_Y_T
	ldd r24,Y+54
	tst r24
	brmi .L7347
	std Y+56,r1
.L7347:
	cpi r16,2
	breq .L7354
	cpi r16,3
	breq .L7326
	call ptr_Y_S
	ldd r24,Y+54
	call .L7355
	call ptr_Y_S
	std Y+48,r24
.L7354:
	ret
.L7355:
	andi r24,15
	mov r22,r24
	ldi r24,0
	mov r2,r1
	mov r3,r1
.L7360:
	dec r22
	brmi .L7369
	call ptr_Y_S
	ldd r24,Y+0
	add r24,r2
	mov r2,r24
	brcc .L7360
	inc r3
	brne .L7360
.L7369:
	lsl r24
	rol r3
	lsl r24
	rol r3
	lsl r24
	rol r3
	lsl r24
	rol r3
	mov r24,r3
	ret
.L7379:
G_load_sound_code_addr:
	ldi r17,0
	call ptr_Y_S
	ldd r24,Y+18
	mov r20,r24
	ldd r24,Y+24
	mov r21,r24
	ret
.L7385:
G_move_sound_code_read_addr:
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	call ptr_Y_S
	std Y+18,r24
	inc r17
	movw r30,r20
	call lpm_y
	mov r24,r0
	std Y+24,r24
	ret
.L7392:
G_ldx_pulse_triangle_reg:
	push r24
	cpi r16,1
	brcs .L7399
.L7395:
	lds r16,nes_sound+35
	pop r24
	clc
	ret
.L7399:
	inc r16
	inc r16
	inc r16
	inc r16
	call ptr_Y_S
	ldd r24,Y+6
	tst r24
	breq .L7395
	lds r16,nes_sound+32
	pop r24
	sec
.L7408:
G_sound_exit_00:
	ret
.L7409:
G_mute_channel:
	ldi r24,48
	call .L7392
	brcs .L7413
	mov r18,r24
	ldi r19,0
	call sound_port_x
.L7413:
	lds r16,nes_sound+32
	cpi r16,1
	breq .Ls7415
	in r19,0x3f
	ldi r18,1
	eor r19,r18
	out 0x3f,r19
	rjmp .L7408
.Ls7415:
	mov r24,r2
	cpi r24,87
	breq .Ls7418
	in r19,0x3f
	ldi r18,1
	eor r19,r18
	out 0x3f,r19
	rjmp .L7408
.Ls7418:
	lds r24,nes_194
	tst r24
	brne .Ls7420
	rol r0
	com r0
	ror r0
	rjmp .L7408
.Ls7420:
	ldi r24,70
	call .L14407
	ret
.L7424:
G_init_triangle_channel:
	ldi r24,11
	mov r18,r24
	ldi r19,21
	call sound_port
	mov r18,r1
	ldi r19,8
	call sound_port
	ldi r24,15
	mov r18,r24
	ldi r19,21
	call sound_port
	ret
.L7431:
G_init_pulse_channel:
	lds r16,nes_sound+35
	ldi r24,48
	mov r18,r24
	ldi r19,0
	call sound_port_x
	ldi r24,127
	mov r18,r24
	ldi r19,1
	call sound_port_x
	mov r24,r16
	lsr r24
	lsr r24
	mov r16,r24
	call ptr_Y_S_k
	ldd r24,Y+6
	tst r24
	breq .L7455
	lds r17,nes_sound+35
	call .L6728
	lds r16,nes_sound+32
	ret
.L7447:
G_mute_noise_channel:
	ldi r24,48
	mov r18,r24
	ldi r19,12
	call sound_port
	mov r24,r2
	cpi r24,74
	breq .Ls7451
	in r19,0x3f
	ldi r18,1
	eor r19,r18
	out 0x3f,r19
	rjmp .L7408
.Ls7451:
	ldi r24,78
	call .L14407
	ret
.L7455:
G_sound_code_00:
	lds r16,nes_sound+32
	mov r24,r2
	rjmp .L7408
.L7505:
G_init_pulse_and_noise_channels:
	mov r24,r16
	push r24
	mov r24,r17
	push r24
	ldi r24,0
	mov r16,r24
.L7511:
	call ptr_Y_S
	std Y+6,r1
	inc r16
	cpi r16,6
	brcs .L7511
	sts nes_sound+64,r1
	sts nes_sound+62,r1
	sts nes_sound+60,r1
	call .L7424
	ldi r24,48
	mov r18,r24
	ldi r19,0
	call sound_port
	mov r18,r24
	ldi r19,4
	call sound_port
	mov r18,r24
	ldi r19,12
	call sound_port
	ldi r16,127
	mov r18,r16
	ldi r19,1
	call sound_port
	mov r18,r16
	ldi r19,5
	call sound_port
	pop r24
	mov r17,r24
	pop r24
	mov r16,r24
	ret
.L7535:
G_reset_channels:
	call .L7424
	ldi r24,48
	mov r18,r24
	ldi r19,0
	call sound_port
	mov r18,r24
	ldi r19,4
	call sound_port
	mov r18,r24
	ldi r19,12
	call sound_port
	ldi r16,127
	mov r18,r16
	ldi r19,1
	call sound_port
	mov r18,r16
	ldi r19,5
	call sound_port
	ret
.L7569:
G_init_sound_code_vars:
	sts nes_sound+34,r24
	cpi r24,1
	brne .L7573
	rjmp .L7505
.L7573:
	cpi r24,90
	brcs .L7576
	rjmp .L7703
.L7576:
	cpi r24,87
	brne .L7580
	call .L7505
	rjmp .L7595
.L7580:
	cpi r24,70
	brne .L7589
	lds r24,nes_sound+7
	cpi r24,87
	brne .L7586
	ret
.L7586:
	cpi r24,70
	brne .L7589
	ret
.L7589:
	cpi r24,42
	breq .L7593
	cpi r24,46
	brne .L7595
.L7593:
	mov r18,r1
	ldi r19,17
	call sound_port
.L7595:
	mov r24,r16
	push r24
	mov r24,r17
	push r24
	ldi r30,lo8(D_sound_master_ptr_tbl)
	ldi r31,hi8(D_sound_master_ptr_tbl)
	lpm r24,Z
	mov r6,r24
	ldi r30,lo8(D_sound_master_ptr_tbl+1)
	ldi r31,hi8(D_sound_master_ptr_tbl+1)
	lpm r24,Z
	mov r7,r24
	ldi r24,3
	mov r10,r24
.L7605:
	lds r24,nes_sound+34
	add r24,r6
	mov r6,r24
	ldi r24,0
	adc r24,r7
	mov r7,r24
	dec r10
	brne .L7605
	ldi r17,0
	mov r11,r1
	movw r30,r6
	call lpm_y
	mov r24,r0
	lsr r24
	lsr r24
	lsr r24
	andi r24,3
	mov r10,r24
.L7622:
G_load_sound_code_entry:
	mov r24,r11
	lsl r24
	add r24,r11
	mov r17,r24
	movw r30,r6
	call lpm_y
	mov r24,r0
	andi r24,7
	mov r16,r24
	lds r24,nes_sound+34
	call ptr_Y_S
	ldd r18,Y+6
	cp r24,r18
	brcc .Lo1301
	rjmp .L7688
.Lo1301:
	std Y+6,r1
	inc r17
	movw r30,r6
	call lpm_y
	mov r24,r0
	std Y+18,r24
	mov r4,r24
	inc r17
	movw r30,r6
	call lpm_y
	mov r24,r0
	std Y+24,r24
	mov r5,r24
	ldi r24,248
	std Y+12,r24
	ldi r24,1
	std Y+0,r24
	cpi r16,3
	brcc .L7655
	cpi r16,2
	breq .L7653
	ldi r24,128
	call ptr_Y_T
	std Y+54,r24
.L7653:
	call ptr_Y_S
	std Y+50,r1
.L7655:
	ldi r24,0
	call ptr_Y_T
	std Y+6,r1
	mov r17,r24
	movw r30,r4
	call lpm_y
	mov r24,r0
	inc r17
	cpi r24,48
	brcs .L7665
	dec r17
	sts nes_sound+62,r1
	sts nes_sound+60,r1
.L7665:
	mov r24,r17
	call ptr_Y_S
	std Y+36,r24
	lds r24,nes_sound+34
	std Y+6,r24
	mov r24,r16
	cpi r24,1
	brcs .L7697
	cpi r16,5
	brne .L7676
	ldi r24,12
	rjmp .L7679
.L7676:
G_convert_slot_to_offset:
	lsl r24
	lsl r24
	andi r24,15
.L7679:
G_cfg_channel:
	mov r16,r24
	ldi r24,0
	cpi r16,8
	breq .L7684
	ldi r24,48
.L7684:
	mov r18,r24
	ldi r19,0
	call sound_port_x
	ldi r24,127
	mov r18,r24
	ldi r19,1
	call sound_port_x
.L7688:
G_play_sound_code_exit:
	inc r11
	dec r10
	brpl .L7696
	pop r24
	mov r17,r24
	pop r24
	mov r16,r24
	ret
.L7696:
	rjmp .L7622
.L7697:
G_move_to_pulse_2:
	ori r24,4
	mov r17,r24
	call ptr_Z_S
	ldd r24,Z+6
	tst r24
	brne .L7688
	mov r24,r16
	rjmp .L7676
.L7703:
G_play_dpcm_sample:
	subi r24,90
	sts nes_sound+34,r24
	mov r24,r17
	push r24
	lds r24,nes_sound+34
	lsl r24
	lsl r24
	mov r17,r24
	ldi r24,15
	mov r18,r24
	ldi r19,21
	call sound_port
	ldi r30,lo8(D_dpcm_sample_data_tbl)
	ldi r31,hi8(D_dpcm_sample_data_tbl)
	call lpm_y
	mov r24,r0
	mov r18,r24
	ldi r19,16
	call sound_port
	ldi r30,lo8(D_dpcm_sample_data_tbl+1)
	ldi r31,hi8(D_dpcm_sample_data_tbl+1)
	call lpm_y
	mov r24,r0
	mov r18,r24
	ldi r19,17
	call sound_port
	ldi r30,lo8(D_dpcm_sample_data_tbl+2)
	ldi r31,hi8(D_dpcm_sample_data_tbl+2)
	call lpm_y
	mov r24,r0
	mov r18,r24
	ldi r19,18
	call sound_port
	ldi r30,lo8(D_dpcm_sample_data_tbl+3)
	ldi r31,hi8(D_dpcm_sample_data_tbl+3)
	call lpm_y
	mov r24,r0
	mov r18,r24
	ldi r19,19
	call sound_port
	ldi r24,31
	mov r18,r24
	ldi r19,21
	call sound_port
	pop r24
	mov r17,r24
	ret
S_play_sound:
.L14407:
G_play_sound:
	push r24
	lds r24,nes_s01b
	ori r24,128
	sts nes_s01b,r24
	pop r24
	call .L7569
	lds r24,nes_s01b
	andi r24,127
	sts nes_s01b,r24
	ret
.section .progmem.sound_data,"a",@progbits
D_pulse_volume_ptr_tbl:
	.word D_lvl_1_pulse_volume_00+0
	.word D_lvl_1_pulse_volume_01+0
	.word D_lvl_1_pulse_volume_02+0
	.word D_lvl_1_pulse_volume_03+0
	.word D_lvl_1_pulse_volume_04+0
	.word D_lvl_1_pulse_volume_05+0
	.word D_lvl_1_pulse_volume_06+0
	.word D_lvl_1_pulse_volume_07+0
	.word D_lvl_2_pulse_volume_00+0
	.word D_lvl_2_pulse_volume_01+0
	.word D_lvl_2_pulse_volume_02+0
	.word D_lvl_2_pulse_volume_03+0
	.word D_lvl_2_pulse_volume_04+0
	.word D_lvl_2_pulse_volume_05+0
	.word D_lvl_2_pulse_volume_06+0
	.word D_lvl_2_pulse_volume_07+0
	.word D_lvl_3_pulse_volume_00+0
	.word D_lvl_3_pulse_volume_01+0
	.word D_lvl_3_pulse_volume_02+0
	.word D_lvl_3_pulse_volume_03+0
	.word D_lvl_3_pulse_volume_04+0
	.word D_lvl_3_pulse_volume_05+0
	.word D_lvl_3_pulse_volume_06+0
	.word D_lvl_3_pulse_volume_07+0
	.word D_lvl_4_pulse_volume_00+0
	.word D_lvl_4_pulse_volume_01+0
	.word D_lvl_4_pulse_volume_02+0
	.word D_lvl_4_pulse_volume_03+0
	.word D_lvl_4_pulse_volume_04+0
	.word D_lvl_4_pulse_volume_05+0
	.word D_lvl_4_pulse_volume_06+0
	.word D_lvl_4_pulse_volume_07+0
	.word D_lvl_5_pulse_volume_00+0
	.word D_lvl_5_pulse_volume_01+0
	.word D_lvl_5_pulse_volume_02+0
	.word D_lvl_5_pulse_volume_03+0
	.word D_lvl_5_pulse_volume_04+0
	.word D_lvl_5_pulse_volume_05+0
	.word D_lvl_5_pulse_volume_06+0
	.word D_lvl_5_pulse_volume_07+0
	.word D_lvl_6_pulse_volume_00+0
	.word D_lvl_6_pulse_volume_01+0
	.word D_lvl_6_pulse_volume_02+0
	.word D_lvl_6_pulse_volume_03+0
	.word D_lvl_6_pulse_volume_04+0
	.word D_lvl_6_pulse_volume_05+0
	.word D_lvl_6_pulse_volume_06+0
	.word D_lvl_6_pulse_volume_07+0
	.word D_lvl_7_pulse_volume_00+0
	.word D_lvl_7_pulse_volume_01+0
	.word D_lvl_7_pulse_volume_02+0
	.word D_lvl_7_pulse_volume_03+0
	.word D_lvl_7_pulse_volume_04+0
	.word D_lvl_7_pulse_volume_05+0
D_percussion_tbl:
	.byte 2,90,91,90,91,37,92,93
D_channel_init_ptr_tbl:
	.word pm(.L7409)
	.word pm(.L7409)
	.word pm(.L7424)
	.word pm(.L7447)
	.word pm(.L7431)
	.word pm(.L7447)
	.word pm(.L7409)
D_sound_cmd_ptr_tbl:
	.word pm(.L7246)
	.word pm(.L7259)
	.word pm(.L7286)
	.word pm(.L7201)
D_note_period_tbl:
	.byte 174,6
	.byte 78,6
	.byte 244,5
	.byte 158,5
	.byte 78,5
	.byte 1,5
	.byte 185,4
	.byte 118,4
	.byte 54,4
	.byte 249,3
	.byte 192,3
	.byte 138,3
	.byte 87,3
	.byte 39,3
	.byte 250,2
	.byte 207,2
	.byte 167,2
	.byte 129,2
	.byte 93,2
	.byte 59,2
	.byte 27,2
	.byte 253,1
	.byte 224,1
	.byte 197,1
D_sound_master_ptr_tbl:
	.word D_sound_table_00+0
D_dpcm_sample_data_tbl:
	.byte 15,47,240,5
	.byte 15,117,243,37
	.byte 15,0,240,5
	.byte 15
D_sound_table_00:
	.byte 0,243,37
	.byte 3
	.word 0
	.byte 5
	.word D_sound_02+0
	.byte 12
	.word D_sound_03+0
	.byte 5
	.word D_sound_04+0
	.byte 4
	.word 0
	.byte 12
	.word 0
	.byte 5
	.word 0
	.byte 5
	.word 0
	.byte 5
	.word 0
	.byte 12
	.word D_sound_0a+0
	.byte 5
	.word D_sound_0b+0
	.byte 12
	.word D_sound_0c+0
	.byte 5
	.word D_sound_0d+0
	.byte 12
	.word D_sound_0e+0
	.byte 5
	.word D_sound_0f+0
	.byte 12
	.word D_sound_10+0
	.byte 5
	.word D_sound_11+0
	.byte 12
	.word D_sound_12+0
	.byte 5
	.word D_sound_13+0
	.byte 4
	.word 0
	.byte 4
	.word 0
	.byte 12
	.word D_sound_16+0
	.byte 5
	.word D_sound_17+0
	.byte 4
	.word 0
	.byte 4
	.word D_sound_19+0
	.byte 4
	.word 0
	.byte 4
	.word 0
	.byte 12
	.word D_sound_1c+0
	.byte 5
	.word D_sound_1d+0
	.byte 4
	.word 0
	.byte 4
	.word D_sound_1f+0
	.byte 4
	.word D_sound_20+0
	.byte 20
	.word 0
	.byte 1
	.word 0
	.byte 5
	.word 0
	.byte 5
	.word D_sound_24+0
	.byte 5
	.word D_sound_25+0
	.byte 24
	.word 0
	.byte 1
	.word 0
	.byte 2
	.word 0
	.byte 3
	.word 0
	.byte 24
	.word 0
	.byte 1
	.word 0
	.byte 2
	.word 0
	.byte 3
	.word 0
	.byte 24
	.word 0
	.byte 1
	.word 0
	.byte 2
	.word 0
	.byte 3
	.word 0
	.byte 24
	.word 0
	.byte 1
	.word 0
	.byte 2
	.word 0
	.byte 3
	.word 0
	.byte 24
	.word 0
	.byte 1
	.word 0
	.byte 2
	.word 0
	.byte 3
	.word 0
	.byte 24
	.word 0
	.byte 1
	.word 0
	.byte 2
	.word 0
	.byte 3
	.word 0
	.byte 24
	.word D_sound_3e+0
	.byte 1
	.word D_sound_3f+0
	.byte 2
	.word D_sound_40+0
	.byte 3
	.word D_sound_41+0
	.byte 24
	.word D_sound_42+0
	.byte 1
	.word D_sound_43+0
	.byte 2
	.word D_sound_44+0
	.byte 3
	.word D_sound_45+0
	.byte 24
	.word D_sound_46+0
	.byte 1
	.word D_sound_47+0
	.byte 2
	.word D_sound_48+0
	.byte 3
	.word D_sound_49+0
	.byte 24
	.word 0
	.byte 1
	.word 0
	.byte 2
	.word 0
	.byte 3
	.word 0
	.byte 24
	.word 0
	.byte 1
	.word 0
	.byte 2
	.word 0
	.byte 3
	.word 0
	.byte 12
	.word D_sound_52+0
	.byte 5
	.word D_sound_53+0
	.byte 4
	.word D_sound_54+0
	.byte 12
	.word 0
	.byte 5
	.word 0
	.byte 20
	.word D_sound_57+0
	.byte 1
	.word D_sound_58+0
	.byte 5
	.word D_sound_59+0
	.byte 3
	.word 0
	.byte 3
	.word 0
	.byte 3
	.word 0
	.byte 3
	.word 0
D_sound_02:
	.byte 33,48,96,3,248,16,1,255
D_sound_54:
	.byte 37,130,0,213,0,142,0,169,34,176,224,106,208,106,176,106,160,106,144,106,112,106,80,106,64,106
D_sound_01:
	.byte 255
D_sound_03:
	.byte 33,48,64,240,0,0,0,0,33,240,248,32,10,248,16,11,255
D_sound_04:
	.byte 33,15,160,12,0,0,35,48,48,2,255
D_sound_0a:
	.byte 37,112,16,131,210,134,176,192,33,240,160,9,37,112,96,242,33,240,160,10,37,112,81,43,65,118,49,211,248,34,68,248,18,221,248,19,153,248,20,126,255
D_sound_0b:
	.byte 33,48,240,9,208,14,248,32,10,248,32,9,0,0,254,2
	.word D_sound_0b+0
D_sound_0b_part_00:
	.byte 35,48,112,11,248,32,14,48,14,248,32,11,0,0,48,10,248,32,13,248,16,11,255
D_sound_0c:
	.byte 33,240,16,131,194,59,129,13,113,197,192,8,254,2
	.word D_sound_0c+0
D_sound_0c_part_00:
	.byte 37,240,96,242,33,240,176,8,37,240,81,43,65,118,49,211,248,34,68,248,18,221,248,19,153,248,20,126,255
D_sound_0d:
	.byte 33,48,240,9,208,14,248,32,10,248,16,9,254,2
	.word D_sound_0d+0
D_sound_0d_part_00:
	.byte 35,48,112,11,248,32,14,48,14,248,32,11,0,0,48,10,248,32,13,248,16,11,255
D_sound_0e:
	.byte 34,48,16,131,48,57,64,64,80,71,96,80,112,90,128,101,144,113,160,127,160,143,144,160,144,180,128,202,128,226,128,254,129,29,113,64,113,104,97,148,97,197,97,252,98,54,98,129,82,207,83,39,83,138,255
D_sound_0f:
	.byte 33,48,48,11,64,10,80,9,96,8,112,7,112,6,128,6,128,6,128,6,128,6,128,6,128,6,128,7,128,6,128,7,128,7,128,8,128,7,128,8,128,8,128,9,128,8,128,9,128,9,128,10,112,9,112,10,112,10,112,11,112,10,112,11,112,11,112,12,112,11,112,12,112,12,96,13,96,12,96,13,96,13,80,14,80,13,80,14,80,14,80,14,80,14,64,14,64,14,255
D_sound_10:
	.byte 35,240,16,130,176,53,144,80,112,120,254,3
	.word D_sound_10+0
D_sound_10_part_00:
	.byte 48,180,248,33,13,255
D_sound_11:
	.byte 35,48,64,6,80,8,96,10,254,3
	.word D_sound_11+0
D_sound_11_part_00:
	.byte 48,12,248,16,13,255
D_sound_12:
	.byte 42,48,16,139,178,102,114,102,50,102,248,18,102,255
D_sound_13:
	.byte 33,48,176,14,176,13,176,12,176,11,176,10,176,9,176,8,176,7,176,6,176,5,112,14,112,13,112,12,112,11,112,10,112,9,112,8,112,7,112,6,112,5,48,14,48,13,48,12,48,11,48,10,48,9,48,8,48,7,48,6,48,5,248,16,14,248,16,13,248,16,12,248,16,11,248,16,10,248,16,9,248,16,8,248,16,7,248,16,6,255
D_sound_16:
	.byte 35,240,16,130,176,51,34,48,16,142,176,102,112,90,80,80,64,72,48,64,48,63,248,32,63,248,32,63,248,16,63,248,16,63,255
D_sound_17:
	.byte 33,48,208,11,80,10,48,9,112,10,80,9,80,9,64,10,64,11,48,11,64,11,48,11,248,32,11,248,32,11,248,16,11,248,16,10,255
D_sound_19:
	.byte 40,176,16,131,241,13,40,240,16,130,240,254,192,213,80,179,48,160,248,16,160,255
D_sound_1f:
	.byte 40,176,16,139,163,250,177,125,112,127,80,95,64,95,48,95,248,32,95,248,16,95,255
D_sound_20:
	.byte 34,48,240,127,33,48,240,127,0,0,0,0,37,240,208,63,34,48,208,127,37,240,176,63,34,48,176,127,37,240,144,63,34,48,144,127,37,240,112,63,34,48,112,127,37,240,80,63,34,80,48,127,37,240,48,63,34,48,48,127,37,240,248,16,63,34,48,248,16,127,255
D_sound_1c:
	.byte 33,48,16,137,209,253,254,40
	.word D_sound_1c+0
D_sound_1c_part_00:
	.byte 193,253,177,253,177,253,145,253,145,253,113,253,97,253,81,253,81,253,49,253,49,253,255
D_sound_1d:
	.byte 33,48,112,6,254,40
	.word D_sound_1d+0
D_sound_1d_part_00:
	.byte 96,6,96,6,80,6,80,6,80,6,64,6,64,6,64,6,48,6,48,6,255
D_sound_24:
	.byte 33,48,240,14,240,15,254,2
	.word D_sound_24+0
D_sound_24_part_00:
	.byte 34,48,240,15,240,8,240,15,240,8,240,15,240,12,240,11,240,11,240,11,224,11,208,11,192,13,176,12,160,11,144,11,176,11,112,11,96,11,35,48,80,11,64,11,48,12,248,32,12,248,16,11,255
D_sound_25:
	.byte 33,48,240,14,240,15,254,4
	.word D_sound_25+0
D_sound_25_part_00:
	.byte 34,48,240,15,240,8,240,15,39,48,240,12,240,11,240,11,240,11,224,11,208,11,192,13,176,12,160,11,144,11,128,11,112,11,96,12,80,11,64,11,48,12
D_sound_25_part_01:
	.byte 248,32,12,248,16,11,255
D_sound_57:
	.byte 33,176,0,0
D_sound_58:
	.byte 37,176,16,131,241,253,16,131,240,254,47,176,16,131,240,254,16,131,145,18,16,131,177,35,16,131,209,1,16,131,145,18,16,131,81,29,16,131,65,46,16,131,49,64,16,131,49,29,16,131,248,33,46,16,131,248,33,64,16,131,248,17,29,36,176,0,0,255
D_sound_59:
	.byte 33,48,240,14,240,15,254,4
	.word D_sound_59+0
D_sound_59_part_00:
	.byte 34,48,240,15,240,8,240,15,42,48,240,12,240,11,240,11,240,11,224,11,208,11,192,13,176,12,160,11,144,11,128,11,112,11,96,12,80,11,64,11,48,12,248,32,12,248,16,11,255
D_sound_52:
	.byte 35,240,16,129,240,254,112,254,48,254,34,48,0,0,34,48,16,131,240,142,240,151,240,155,240,173,240,183,240,205,240,217,240,244,225,2,225,33,225,50,225,87,209,107,209,151,209,175,209,228,194,1,194,63,194,97,194,171,178,211,179,43,179,91,179,196,179,250,180,118,180,186,181,78,181,158,182,78,182,174,182,174,255
D_sound_53:
	.byte 35,48,80,12,64,6,48,3,34,48,0,0,36,48,80,2,80,3,80,4,80,5,80,6,80,7,96,8,96,9,96,10,96,11,112,12,112,13,112,14,112,15,255
D_lvl_1_pulse_volume_00:
	.byte 5,6,7,6,5,4,3,255
D_lvl_1_pulse_volume_01:
	.byte 3,4,3,2,255
D_lvl_1_pulse_volume_02:
	.byte 7,6,5,4,3,2,1,0,0,0,2,2,255
D_lvl_1_pulse_volume_03:
	.byte 6,5,4,3,2,1,0,0,0,0,1,1,255
D_lvl_1_pulse_volume_04:
	.byte 7,6,5,4,3,3,2,1,0,0,0,0,0,0,0,2
	.byte 2,255
D_lvl_1_pulse_volume_05:
	.byte 7,6,5,4,3,0,0,0,0,0,0,0,1,1,1,1
	.byte 1,1,255
D_lvl_1_pulse_volume_06:
	.byte 5,4,3,2,1,1,0,0,0,0,0,0,1,1,1,1
	.byte 1,1,255
D_lvl_1_pulse_volume_07:
	.byte 6,5,4,3,2,2,2,1,0,0,0,0,0,0,0,1
	.byte 1,255
D_lvl_3_pulse_volume_07:
	.byte 7,6,5,4,3,3,0,0,0,2,255
D_lvl_4_pulse_volume_00:
	.byte 3,4,5,6,7,7,7,6,6,6,6,5,5,5,5,4
	.byte 4,4,4,3,255
D_lvl_4_pulse_volume_01:
	.byte 6,7,6,5,4,3,255
D_lvl_4_pulse_volume_02:
	.byte 6,7,6,5,4,3,0,0,0,0,1,255
D_lvl_4_pulse_volume_03:
	.byte 4,5,6,5,4,3,255
D_lvl_4_pulse_volume_04:
	.byte 4,5,4,3,255
D_lvl_4_pulse_volume_05:
	.byte 3,4,3,3,3,3,0,0,0,0,1,255
D_lvl_4_pulse_volume_06:
	.byte 4,5,6,5,4,3,255
D_lvl_4_pulse_volume_07:
	.byte 8,7,6,5,4,3,0,0,0,0,1,255
D_lvl_5_pulse_volume_00:
	.byte 255
D_lvl_5_pulse_volume_03:
	.byte 8,7,6,5,4,0,0,0,0,0,0,1,255
D_lvl_5_pulse_volume_04:
	.byte 8,7,6,5,4,3,2,1,255
D_lvl_5_pulse_volume_05:
	.byte 7,6,5,4,3,2,1,0,0,0,1,255
D_lvl_5_pulse_volume_06:
	.byte 4,3,2,2,2,0,0,0,0,0,1,255
D_lvl_5_pulse_volume_01:
	.byte 8,7,6,5,4,3,0,0,0,0,1,255
D_lvl_5_pulse_volume_02:
	.byte 6,7,6,5,4,3,255
D_lvl_6_pulse_volume_03:
	.byte 5,4,3,3,3,3,0,0,0,0,1,255
D_lvl_6_pulse_volume_04:
	.byte 8,7,6,5,4,3,3,0,0,0,1,255
D_lvl_6_pulse_volume_05:
	.byte 6,5,4,3,2,0,0,0,0,0,1,255
D_lvl_5_pulse_volume_07:
	.byte 7,6,5,4,3,3,3,3,0,0,0,0,1,255
D_lvl_6_pulse_volume_00:
	.byte 5,4,3,3,3,3,3,3,0,0,0,0,1,255
D_lvl_6_pulse_volume_01:
	.byte 5,6,7,6,5,4,3,255
D_lvl_6_pulse_volume_02:
	.byte 11,10,9,8,7,6,5,4,3,255
D_lvl_2_pulse_volume_00:
	.byte 7,7,6,5,4,3,0,0,0,1,1,1,255
D_lvl_2_pulse_volume_01:
	.byte 7,6,5,4,3,255
D_lvl_2_pulse_volume_02:
	.byte 3,4,5,4,3,2,255
D_lvl_2_pulse_volume_03:
	.byte 6,7,6,5,4,3,0,0,0,0,1,1,255
D_lvl_2_pulse_volume_04:
	.byte 7,6,5,4,3,0,0,0,0,0,1,1,255
D_lvl_2_pulse_volume_05:
	.byte 5,4,3,3,3,0,0,0,0,0,1,1,255
D_sound_3e_part_00:
	.byte 214,53,8,2,226,65,65,214,53,10,1,113,65,178,146,113,254,3
	.word D_sound_3e_part_00+0
D_sound_3e_part_01:
	.byte 214,53,8,2,226,65,65,214,53,10,1,113,65,146,178,225,1
D_sound_3e_part_02:
	.byte 214,247,8,2,226,81,81,214,53,10,1,145,81,225,2,226,178,145,254,3
	.word D_sound_3e_part_02+0
D_sound_3e_part_03:
	.byte 214,247,8,2,81,81,214,53,10,1,145,81,178,225,2,17,255
D_sound_3e:
	.byte 236,1,214,247,8,2,226,65,65,214,245,10,1,113,65,178,146,113,254,3
	.word D_sound_3e+0
D_sound_3e_part_04:
	.byte 214,247,8,2,226,65,65,214,245,10,1,113,65,146,178,225,1
D_sound_3e_part_05:
	.byte 214,247,8,2,226,81,81,214,245,10,1,145,81,225,2,226,178,145,254,3
	.word D_sound_3e_part_05+0
D_sound_3e_part_06:
	.byte 214,247,8,2,81,81,214,245,10,1,145,81,178,225,2,17
D_sound_3e_part_07:
	.byte 214,55,11,2,226,0,1,227,180,214,247,13,3,226,145,145,179,214,55,11,2,227,144,145,180,214,247,13,3,225,1,1,35,214,55,11,2,226,0,1,227,180,214,247,13,3,225,65,65,83,214,55,11,2,227,144,145,180,214,247,13,2,225,144,146,144,146,253
	.word D_sound_3e_part_00+0
D_sound_3e_part_08:
	.byte 214,53,132,8,227,115,67,131,67,254,4
	.word D_sound_3e_part_08+0
D_sound_3e_part_09:
	.byte 113,113,65,65,129,129,65,65,254,4
	.word D_sound_3e_part_09+0
	.byte 253
	.word D_sound_3e_part_00+0
	.byte 254,255
	.word D_sound_3e_part_07+0
D_sound_3e_part_0a:
	.byte 214,247,8,2,226,145,145,214,247,9,1,225,1,226,145,225,50,34,1,254,3
	.word D_sound_3e_part_0a+0
D_sound_3e_part_0b:
	.byte 214,247,8,2,226,145,145,214,247,9,1,225,1,226,145,225,34,50,65
D_sound_3e_part_0c:
	.byte 214,247,8,2,226,177,177,214,247,9,1,225,33,226,177,225,82,66,33,254,3
	.word D_sound_3e_part_0c+0
D_sound_3e_part_0d:
	.byte 214,247,8,2,226,177,177,214,247,9,1,225,33,226,177,225,66,82,97,255
D_sound_3f:
	.byte 236,1,253
	.word D_sound_3e_part_0a+0
D_sound_3f_part_00:
	.byte 214,247,11,2,226,80,81,68,214,183,12,3,225,33,33,67,214,247,11,2,226,32,33,68,214,183,12,3,225,81,81,115,214,247,11,2,226,80,81,68,214,183,12,3,225,145,145,179,214,247,11,2,226,32,33,68,214,183,12,3,224,32,34,64,66,253
	.word D_sound_3e_part_0a+0
D_sound_3f_part_01:
	.byte 214,56,135,8,226,3,227,147,226,19,227,147,254,4
	.word D_sound_3f_part_01+0
D_sound_3f_part_02:
	.byte 226,1,1,227,145,145,226,17,17,227,145,145,254,4
	.word D_sound_3f_part_02+0
	.byte 254,255
	.word D_sound_3f+0
D_sound_3f_part_03:
	.byte 214,16,227
D_sound_3f_part_04:
	.byte 145,254,32
	.word D_sound_3f_part_04+0
D_sound_3f_part_05:
	.byte 177,254,32
	.word D_sound_3f_part_05+0
	.byte 255
D_sound_40:
	.byte 236,1,214,16,226,145,145,203,254,4
	.word D_sound_40+0
D_sound_40_part_00:
	.byte 227,177,254,32
	.word D_sound_40_part_00+0
D_sound_40_part_01:
	.byte 214,16,226,80,80,192,214,127,68,214,16,33,33,67,32,32,192,214,127,68,214,16,81,81,115,80,80,192,214,127,68,214,16,145,145,179,32,32,192,214,127,68,214,16,32,34,64,66,253
	.word D_sound_3f_part_03+0
D_sound_40_part_02:
	.byte 214,21,226,3,147,19,147,254,4
	.word D_sound_40_part_02+0
D_sound_40_part_03:
	.byte 1,1,145,145,17,17,145,145,254,4
	.word D_sound_40_part_03+0
	.byte 253
	.word D_sound_3f_part_03+0
	.byte 254,255
	.word D_sound_40_part_01+0
D_sound_40_part_04:
	.byte 49,1,65,1,49,49,65,1,254,3
	.word D_sound_40_part_04+0
D_sound_40_part_05:
	.byte 49,1,65,1,49,49,65,64,64
D_sound_40_part_06:
	.byte 49,1,65,1,49,49,65,1,254,3
	.word D_sound_40_part_06+0
D_sound_40_part_07:
	.byte 49,1,65,1,64,64,65,65,64,64,255
D_sound_41:
	.byte 214,49,49,3,3,3,254,3
	.word D_sound_41+0
D_sound_41_part_00:
	.byte 49,49,51,51,64,64,65
D_sound_41_part_01:
	.byte 49,1,65,1,49,49,65,1,254,3
	.word D_sound_41_part_01+0
D_sound_41_part_02:
	.byte 49,1,65,1,49,49,65,64,64
D_sound_41_part_03:
	.byte 64,64,48,64,0,0,49,49,49,65,0,0,254,3
	.word D_sound_41_part_03+0
D_sound_41_part_04:
	.byte 64,64,48,64,0,0,49,64,64,0,0,64,64,0,0,253
	.word D_sound_40_part_04+0
D_sound_41_part_05:
	.byte 49,49,65,1,49,49,65,1,49,1,65,1,49,49,65,1,49,49,65,1,49,49,65,1,49,1,65,1,49,49,64,64,64,64
D_sound_41_part_06:
	.byte 49,49,65,49,254,3
	.word D_sound_41_part_06+0
D_sound_41_part_07:
	.byte 49,49,65,65
D_sound_41_part_08:
	.byte 49,49,65,49,254,3
	.word D_sound_41_part_08+0
D_sound_41_part_09:
	.byte 64,64,65,64,64,64,64,253
	.word D_sound_40_part_04+0
	.byte 254,255
	.word D_sound_41_part_03+0
D_lvl_2_pulse_volume_06:
	.byte 5,6,5,4,3,2,0,0,0,0,0,1,255
D_lvl_6_pulse_volume_06:
	.byte 12,11,10,9,8,7,6,255
D_lvl_6_pulse_volume_07:
	.byte 8,7,6,5,4,3,3,0,0,0,0,1,255
D_lvl_7_pulse_volume_00:
	.byte 10,9,8,7,6,5,4,0,0,0,0,1,255
D_sound_43_part_00:
	.byte 228,96,128,96,144,96,128,96,128,96,176,96,128,254,2
	.word D_sound_43_part_00+0
D_sound_43_part_01:
	.byte 228,128,144,128,176,128,144,128,144,128,227,16,228,128,144,254,2
	.word D_sound_43_part_01+0
D_sound_43_part_02:
	.byte 228,144,176,144,227,16,228,144,176,144,176,144,227,16,228,144,176,254,2
	.word D_sound_43_part_02+0
D_sound_43_part_03:
	.byte 228,176,227,16,228,176,227,32,228,176,227,16,228,176,227,16,228,176,227,32,228,176,227,16,16,32,16,64,16,32,16,64,16,80,16,128,255
D_sound_42:
	.byte 215,54,14,0,226,96,97,96,144,128,99,64,80,226,96,227,97,96,226,144,128,145,129,65,128,129,128,176,144,131,96,112,226,128,227,129,128,226,176,144,177,145,129,144,145,144,225,16,226,176,147,226,112,128,144,227,145,144,225,16,226,176,225,17,226,177,145,176,177,176,225,32,16,226,179,226,176,225,0,16,226,17,16,225,64,80,17,81,129,254,2
	.word D_sound_42+0
D_sound_42_part_00:
	.byte 232,215,56,47,0,226,32,33,227,176,177,215,56,135,0,226,32,32,32,32,32,32,32,32,32,32,32,16,32,32,32,32,32,32,215,56,47,0,226,32,33,128,129,225,16,16,16,16,16,16,16,16,16,16,16,226,176,225,16,16,16,16,16,16,226,96,97,64,65,215,56,135,0,226,32,32,32,32,32,32,32,32,32,32,32,16,32,32,32,32,32,32,215,54,47,0,226,32,33,128,129,225,16,16,16,16,16,16,16,16,16,16,16,16,64,64,64,64,64,64,215,246,47,0,232,225,96,96,96,96,97,197,254,255
	.word D_sound_42+0
D_sound_43:
	.byte 215,248,46,0,253
	.word D_sound_43_part_00+0
	.byte 253
	.word D_sound_43_part_00+0
D_sound_43_part_04:
	.byte 215,248,48,0,226,96,97,64,65,215,248,135,0,225,96,96,96,96,96,96,128,128,128,128,128,128,144,144,144,144,144,144,176,176,176,176,176,176,96,96,96,96,96,96,128,128,128,128,128,128,144,144,144,144,144,144,224,16,16,16,16,16,16,225,96,96,96,96,96,96,128,128,128,128,128,128,144,144,144,144,144,144,176,176,176,176,176,176,96,96,96,96,96,96,128,128,128,128,128,128,144,144,144,144,144,144,224,16,16,16,16,215,248,48,0,17,197,254,255
	.word D_sound_43+0
D_sound_44:
	.byte 215,18,226,96,96,192,96,144,128,215,127,99,215,16,64,80,226,96,215,18,227,97,96,226,144,128,209,47,226,128,221,40,144,215,40,129,65,215,18,128,128,192,128,176,144,215,127,131,215,16,96,112,226,128,215,18,227,129,128,226,176,144,215,47,177,145,129,215,18,144,144,192,144,225,16,226,176,215,127,147,215,16,226,112,128,144,227,145,144,225,16,226,176,215,47,225,17,226,177,145,215,18,176,176,192,176,225,32,16,215,127,226,179,215,16,226,176,225,0,16,215,18,226,17,16,225,64,80,215,47,17,81,129,254,2
	.word D_sound_44+0
D_sound_44_part_00:
	.byte 215,18,226,96,97,64,65,215,16,226,32,32,32,32,32,32,32,32,32,32,32,16,32,32,32,32,32,32,215,18,226,32,33,128,129,215,16,96,96,96,96,96,96,96,96,96,96,96,64,96,96,96,96,96,96,215,18,226,96,97,64,65,215,16,32,32,32,32,32,32,32,32,32,32,32,16,32,32,32,32,32,32,215,18,32,33,128,129,215,15,96,96,96,96,96,96,128,128,128,128,128,128,144,144,144,144,144,144,215,15,96,96,96,96,96,192,197,254,255
	.word D_sound_44+0
D_sound_45_part_00:
	.byte 64,64,0,64,64,0
D_sound_45_part_01:
	.byte 64,64,64,64,64,48,254,3
	.word D_sound_45_part_01+0
	.byte 255
D_sound_45:
	.byte 215,48,64,16,48,64,48,48,16,0,16,64,64,48,64,16,48,64,48,64,48,64,48,64,64,254,7
	.word D_sound_45+0
D_sound_45_part_02:
	.byte 48,64,16,48,64,48,48,16,0,16,64,64,48,64,16,48,64,48,64,64,64,64,64,64,253
	.word D_sound_45_part_00+0
	.byte 253
	.word D_sound_45_part_00+0
	.byte 253
	.word D_sound_45_part_00+0
	.byte 253
	.word D_sound_45_part_00+0
D_sound_45_part_03:
	.byte 64,64,64,64,64,0,64,48,64,48,64,64,254,255
	.word D_sound_45+0
D_lvl_2_pulse_volume_07:
	.byte 8,7,6,5,4,3,3,0,0,0,0,1,255
D_lvl_3_pulse_volume_00:
	.byte 6,7,6,5,4,3,255
D_lvl_3_pulse_volume_01:
	.byte 4,5,4,3,255
D_lvl_3_pulse_volume_06:
	.byte 9,8,7,6,5,4,3,0,0,0,0,1,255
D_lvl_7_pulse_volume_05:
	.byte 8,7,6,5,4,3,3,0,0,0,0,1,255
D_sound_46:
	.byte 215,247,53,0,225,192,16,16,16,18,48,48,48,48,226,176,176,176,177,215,247,15,0,226,64,80,144,215,247,17,2,189,255
D_sound_47:
	.byte 215,247,22,0,225,192,64,64,64,66,96,96,96,96,32,32,32,33,215,247,15,0,226,144,176,225,32,215,247,16,2,77,255
D_sound_48:
	.byte 215,16,226,192,144,144,144,144,193,176,176,176,176,112,112,112,112,192,227,112,144,226,0,215,144,77,255
D_sound_49:
	.byte 215,192,64,64,64,64,17,64,64,64,64,64,64,64,64,192,48,64,64,64,255
D_lvl_3_pulse_volume_02:
	.byte 8,7,6,5,4,3,3,0,0,0,0,1,255
D_lvl_3_pulse_volume_03:
	.byte 6,5,4,3,3,3,3,0,0,0,0,1,255
D_lvl_3_pulse_volume_04:
	.byte 5,4,3,2,2,2,0,0,0,1,255
D_lvl_3_pulse_volume_05:
	.byte 8,7,6,5,4,3,0,0,0,1,255
D_lvl_7_pulse_volume_01:
	.byte 7,8,7,6,5,4,3,255
D_lvl_7_pulse_volume_02:
	.byte 7,6,5,4,3,3,3,3,3,3,0,0,0,0,1,255
D_lvl_7_pulse_volume_03:
	.byte 255
D_lvl_7_pulse_volume_04:
	.byte 255
.balign 2
.section .bss.sound,"aw",@nobits
.global nes_sound
nes_sound: .space 132
.global nes_s01b
nes_s01b: .space 1
