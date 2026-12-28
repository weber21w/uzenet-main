/* Hand-optimized Namco dd1.7 sound sequencer (replaces compiler baseline in sound_driver.o).
 * Direct contiguous offsets into arcade_sound_ram (155 B) and arcade_sound_rom (base 0x0631),
 * eliminating SoundIndex(), Rom(), ClearRange() overhead, 18-push GCC frame, and all cli. */

	.section .text.ArcadeSoundRequest,"ax",@progbits
	.global ArcadeSoundRequest
	.type ArcadeSoundRequest,@function
ArcadeSoundRequest:
	cpi r24,21
	brsh 1f
	ldi r30,lo8(arcade_sound_ram)
	ldi r31,hi8(arcade_sound_ram)
	add r30,r24
	adc r31,r1
	ldi r25,1
	st Z,r25
1:
	ret
	.size ArcadeSoundRequest,.-ArcadeSoundRequest

	.section .text.ArcadeSoundPending,"ax",@progbits
	.global ArcadeSoundPending
	.type ArcadeSoundPending,@function
ArcadeSoundPending:
	cpi r24,21
	brsh 1f
	ldi r30,lo8(arcade_sound_ram)
	ldi r31,hi8(arcade_sound_ram)
	add r30,r24
	adc r31,r1
	ld r24,Z
	ret
1:
	clr r24
	ret
	.size ArcadeSoundPending,.-ArcadeSoundPending

	.section .text.ArcadeSoundInit,"ax",@progbits
	.global ArcadeSoundInit
	.type ArcadeSoundInit,@function
ArcadeSoundInit:
	clr r24
	ldi r22,155
	rcall .L_sd_clr_off
	ldi r30,lo8(arcade_sound_rom+455)
	ldi r31,hi8(arcade_sound_rom+455)
	lpm r24,Z
	sts arcade_sound_ram+126,r24
	sts arcade_sound_game_flags,r1
	sts arcade_sound_player_flags,r1
	sts arcade_sound_mode,r1
	sts arcade_sound_dips,r1
	ret
	.size ArcadeSoundInit,.-ArcadeSoundInit

	.section .text.ArcadeSoundClearRequests,"ax",@progbits
	.global ArcadeSoundClearRequests
	.type ArcadeSoundClearRequests,@function
ArcadeSoundClearRequests:
	/* 0x9a80..0x9a9f maps cleanly to contiguous indices 0..30 (31 bytes). */
	clr r24
	ldi r22,31
.L_sd_clr_off:
	ldi r30,lo8(arcade_sound_ram)
	ldi r31,hi8(arcade_sound_ram)
	add r30,r24
	adc r31,r1
.L_sd_clear:
	st Z+,r1
	dec r22
	brne .L_sd_clear
	ret
.L_sd_clr_req_act:
	ldi r30,lo8(arcade_sound_ram)
	ldi r31,hi8(arcade_sound_ram)
	add r30,r24
	adc r31,r1
	st Z,r1
	std Z+21,r1
	ret
	.size ArcadeSoundClearRequests,.-ArcadeSoundClearRequests

	.section .text.Track,"ax",@progbits
	.type Track,@function
Track:
	/* r24=id, r22=initialize, r20=effect. Zero stack frame, zero cli. */
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	mov r16,r24                  /* id */
	mov r17,r20                  /* effect */
	sts arcade_sound_ram+147,r24
	/* Load track descriptor (stream, voices, channel) from 0x754 + id*3. */
	ldi r25,3
	mul r24,r25
	movw r30,r0
	clr r1
	subi r30,lo8(-(arcade_sound_rom+291))
	sbci r31,hi8(-(arcade_sound_rom+291))
	lpm r15,Z+                   /* stream */
	lpm r14,Z+                   /* voices */
	lpm r13,Z                    /* channel */
	sts arcade_sound_ram+148,r15
	sts arcade_sound_ram+149,r14
	sts arcade_sound_ram+150,r13
	/* Preload invariant track tempo into r12. */
	cpi r16,17
	brne 1f
	lds r12,arcade_sound_ram+126
	rjmp 2f
1:
	ldi r30,lo8(arcade_sound_rom+438)
	ldi r31,hi8(arcade_sound_rom+438)
	add r30,r16
	adc r31,r1
	lpm r12,Z
2:
	/* Initialize stream counters if initialize || (effect && !active[id]). */
	ldi r26,lo8(arcade_sound_ram+21)
	ldi r27,hi8(arcade_sound_ram+21)
	add r26,r16
	adc r27,r1
	ld r24,X
	tst r22
	brne .L_tr_init
	tst r17
	breq .L_tr_voice
	tst r24
	brne .L_tr_voice
.L_tr_init:
	inc r24
	st X,r24
	ldi r24,84
	add r24,r15
	mov r22,r14
	rcall .L_sd_clr_off
	ldi r24,42
	add r24,r15
	mov r22,r14
	rcall .L_sd_clr_off
.L_tr_voice:
	/* tick = ++arcade_sound_ram[42 + stream] */
	ldi r24,42
	rcall .L_tr_x_s
	ld r22,X
	inc r22
	st X,r22
	/* note_ptr = Word(0x700 + stream*2) + offset[stream] */
	mov r24,r15
	lsl r24
	ldi r30,lo8(arcade_sound_rom+207)
	ldi r31,hi8(arcade_sound_rom+207)
	add r30,r24
	adc r31,r1
	lpm r24,Z+
	lpm r25,Z
	push r24
	ldi r24,84
	rcall .L_tr_x_s
	pop r24
	ld r18,X
	add r24,r18
	adc r25,r1
	sts arcade_sound_ram+152,r24
	sts arcade_sound_ram+153,r25
	andi r25,15
	movw r28,r24
	subi r28,lo8(-(arcade_sound_rom-1585))
	sbci r29,hi8(-(arcade_sound_rom-1585))
	movw r30,r28
	lpm r19,Z                    /* note */
	/* X = arcade_sound_ram + 128 + channel * 5 */
	ldi r24,5
	mul r13,r24
	movw r26,r0
	clr r1
	subi r26,lo8(-(arcade_sound_ram+128))
	sbci r27,hi8(-(arcade_sound_ram+128))
	cpi r19,255
	brne .L_tr_note
	adiw r26,4
	st X,r1
	ldi r24,1
	sts arcade_sound_ram+151,r24
	rjmp .L_tr_next_voice
.L_tr_note:
	/* tune = Rom(0x7bd + stream): table offset 0, 26, or 52. */
	ldi r30,lo8(arcade_sound_rom+396)
	ldi r31,hi8(arcade_sound_rom+396)
	add r30,r15
	adc r31,r1
	lpm r25,Z
	clr r24
	tst r25
	breq 3f
	ldi r24,26
	dec r25
	breq 3f
	ldi r24,52
3:
	mov r25,r19
	swap r25
	andi r25,15
	lsl r25
	add r24,r25
	ldi r30,lo8(arcade_sound_rom)
	ldi r31,hi8(arcade_sound_rom)
	add r30,r24
	adc r31,r1
	lpm r24,Z+
	lpm r25,Z
	mov r18,r19
	andi r18,15
	breq 5f
4:
	lsr r25
	ror r24
	dec r18
	brne 4b
5:
	st X+,r24
	swap r24
	st X+,r24
	st X+,r25
	swap r25
	st X+,r25
	/* Volume (X now points to freq_base + 4). */
	clr r24
	cpi r19,0xC0
	breq .L_tr_vol_store
	ldi r25,4
	cp r15,r25
	breq .L_tr_decay
	cpi r22,6
	brsh .L_tr_decay
	mov r24,r22
	ldi r25,5
	cp r15,r25
	brne 6f
	lsl r24
	rjmp .L_tr_vol_store
6:
	com r24
	rjmp .L_tr_vol_store
.L_tr_decay:
	ldi r30,lo8(arcade_sound_rom+501)
	ldi r31,hi8(arcade_sound_rom+501)
	add r30,r15
	adc r31,r1
	lpm r25,Z
	ldi r24,10
	tst r25
	breq .L_tr_vol_store
	cp r22,r25
	brlo .L_tr_vol_store
	mov r18,r22
	sub r18,r25
	sub r24,r18
	brsh .L_tr_vol_store
	clr r24
.L_tr_vol_store:
	st X,r24
	/* Waveform: arcade_sound_ram[143 + channel] = Rom(0x793 + stream). */
	ldi r30,lo8(arcade_sound_rom+354)
	ldi r31,hi8(arcade_sound_rom+354)
	add r30,r15
	adc r31,r1
	lpm r24,Z
	ldi r26,lo8(arcade_sound_ram+143)
	ldi r27,hi8(arcade_sound_ram+143)
	add r26,r13
	adc r27,r1
	st X,r24
	/* Advance note if (uint8_t)(tempo * Rom(note_ptr + 1)) == tick. */
	movw r30,r28
	adiw r30,1
	lpm r24,Z
	mul r24,r12
	mov r24,r0
	clr r1
	cp r24,r22
	brne .L_tr_next_voice
	ldi r24,84
	rcall .L_tr_x_s
	ld r24,X
	subi r24,-2
	st X,r24
	ldi r24,42
	rcall .L_tr_x_s
	st X,r1
.L_tr_next_voice:
	dec r14
	sts arcade_sound_ram+149,r14
	breq .L_tr_loop_done
	inc r15
	sts arcade_sound_ram+148,r15
	inc r13
	sts arcade_sound_ram+150,r13
	rjmp .L_tr_voice
.L_tr_loop_done:
	lds r24,arcade_sound_ram+151
	tst r24
	brne 9f
	rjmp .L_tr_ret
9:
	sts arcade_sound_ram+151,r1
	ldi r26,lo8(arcade_sound_ram+21)
	ldi r27,hi8(arcade_sound_ram+21)
	add r26,r16
	adc r27,r1
	st X,r1
	tst r17
	breq .L_tr_complete
	ldi r26,lo8(arcade_sound_ram)
	ldi r27,hi8(arcade_sound_ram)
	add r26,r16
	adc r27,r1
	tst r16
	breq .L_tr_dec_req
	cpi r16,20
	breq .L_tr_dec_req
	st X,r1
	rjmp .L_tr_complete
.L_tr_dec_req:
	ld r24,X
	dec r24
	st X,r24
	rjmp .L_tr_ret
.L_tr_complete:
	cpi r16,1
	brne .L_tr_c12
	ldi r24,20
	rcall .L_sd_clr_req_act
	rjmp .L_tr_ret
.L_tr_c12:
	cpi r16,12
	brne .L_tr_c49
	ldi r24,13
	rcall .L_sd_clr_req_act
	rjmp .L_tr_ret
.L_tr_c49:
	mov r24,r16
	subi r24,4
	cpi r24,6
	brsh .L_tr_c14
	cpi r24,2
	brlo .L_tr_c458
	cpi r16,8
	brne .L_tr_c697
.L_tr_c458:
	ldi r24,6
	rcall .L_sd_clr_req_act
	ldi r24,9
	rcall .L_sd_clr_req_act
	ldi r24,19
	rcall .L_sd_clr_req_act
	cpi r16,4
	breq .L_tr_clr9
	ldi r24,16
.L_tr_set_tempo17:
	sts arcade_sound_ram+126,r24
	sts arcade_sound_ram+38,r1
.L_tr_clr9:
	ldi r20,9
	rjmp .L_tr_clr_pair
.L_tr_c697:
	cpi r16,6
	brne 7f
	ldi r24,10
	rjmp .L_tr_set_tempo17
7:
	cpi r16,9
	brne 8f
	ldi r24,12
	rjmp .L_tr_set_tempo17
8:
	/* id == 7 */
	ldi r24,19
	rcall .L_sd_clr_req_act
	rjmp .L_tr_clr9
.L_tr_c14:
	ldi r20,4
	cpi r16,14
	breq .L_tr_clr_pair
	ldi r20,7
	cpi r16,19
	brne .L_tr_ret
.L_tr_clr_pair:
	ldi r24,10
	mov r22,r20
	rcall .L_sd_clr_off
	ldi r24,31
	mov r22,r20
	rcall .L_sd_clr_off
.L_tr_ret:
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	ret
.L_tr_x_s:
	ldi r26,lo8(arcade_sound_ram)
	ldi r27,hi8(arcade_sound_ram)
	add r24,r15
	add r26,r24
	adc r27,r1
	ret
	.size Track,.-Track

	.section .text.Music,"ax",@progbits
	.type Music,@function
Music:
	/* r24 = id. 0 pushes! */
	sts arcade_sound_ram+147,r24
	ldi r30,lo8(arcade_sound_ram)
	ldi r31,hi8(arcade_sound_ram)
	add r30,r24
	adc r31,r1
	ld r25,Z
	tst r25
	breq 1f
	st Z,r1
	ldi r22,1
	clr r20
	rjmp Track
1:
	ldd r25,Z+21
	tst r25
	breq 2f
	clr r22
	clr r20
	rjmp Track
2:
	ret
	.size Music,.-Music

	.section .text.ArcadeSoundTick,"ax",@progbits
	.global ArcadeSoundTick
	.type ArcadeSoundTick,@function
ArcadeSoundTick:
	push r16
	push r17
	push r28
	push r29
	/* Clear 0x9b20..0x9b2f (indices 127..142, 16 bytes). */
	ldi r24,127
	ldi r22,16
	rcall .L_sd_clr_off
	lds r17,arcade_sound_mode
	andi r17,2
	breq .L_st_gameplay
	lds r24,arcade_sound_dips
	sbrs r24,4
	rjmp .L_st_attract_clear
	/* ClearRange(0x9a80, 40) -> contiguous indices 0..38 (39 bytes). */
	clr r24
	ldi r22,39
	rcall .L_sd_clr_off
	rjmp .L_st_done
.L_st_attract_clear:
	clr r24
	ldi r22,10
	rcall .L_sd_clr_off
	ldi r24,21
	ldi r22,10
	rcall .L_sd_clr_off
	ldi r24,14
	rcall .L_sd_clr_req_act
	ldi r24,16
	ldi r22,3
	rcall .L_sd_clr_off
	ldi r24,37
	ldi r22,3
	rcall .L_sd_clr_off
	ldi r24,20
	rcall .L_sd_clr_req_act
	rjmp .L_st_music
.L_st_gameplay:
	lds r24,arcade_sound_ram+146
	tst r24
	breq 1f
	lds r25,arcade_sound_ram
	add r24,r25
	sts arcade_sound_ram,r24
	sts arcade_sound_ram+146,r1
1:
	ldi r28,lo8(.L_sd_priority)
	ldi r29,hi8(.L_sd_priority)
	ldi r16,8
.L_st_prio_loop:
	movw r30,r28
	lpm r24,Z+
	movw r28,r30
	ldi r30,lo8(arcade_sound_ram)
	ldi r31,hi8(arcade_sound_ram)
	add r30,r24
	adc r31,r1
	ld r25,Z
	tst r25
	breq 2f
	rcall .L_st_sfx
	rjmp .L_st_coin
2:
	dec r16
	brne .L_st_prio_loop
	lds r24,arcade_sound_ram+17
	tst r24
	breq 3f
	ldi r24,17
	rcall .L_st_sfx
	ldi r24,80
	sts arcade_sound_ram+154,r24
	rjmp .L_st_music
3:
	lds r24,arcade_sound_ram+154
	dec r24
	breq 4f
	sts arcade_sound_ram+154,r24
	rjmp .L_st_music
4:
	ldi r24,1
	sts arcade_sound_ram+154,r24
	lds r24,arcade_sound_ram+18
	tst r24
	breq .L_st_music
	ldi r24,18
	rcall .L_st_sfx
.L_st_music:
	ldi r24,15
	sts arcade_sound_ram+147,r24
	lds r25,arcade_sound_ram+15
	lds r18,arcade_sound_ram+36
	or r25,r18
	brne 5f
	ldi r24,16
5:
	rcall Music
	ldi r24,10
	sts arcade_sound_ram+147,r24
	lds r25,arcade_sound_ram+10
	lds r18,arcade_sound_ram+31
	or r25,r18
	breq 6f
	rcall Music
	rjmp .L_st_m14
6:
	ldi r16,11
.L_st_11_13:
	ldi r30,lo8(arcade_sound_ram)
	ldi r31,hi8(arcade_sound_ram)
	add r30,r16
	adc r31,r1
	ld r25,Z
	tst r25
	breq 7f
	mov r24,r16
	rcall .L_st_sfx
	rjmp .L_st_m14
7:
	inc r16
	cpi r16,14
	brne .L_st_11_13
.L_st_m14:
	ldi r24,14
	rcall Music
	lds r24,arcade_sound_ram+9
	tst r24
	breq .L_st_check6
	lds r24,arcade_sound_game_flags
	sbrs r24,0
	rjmp 8f
	ldi r24,9
	rcall .L_sd_clr_req_act
	rjmp .L_st_check6
8:
	ldi r24,9
	rcall .L_st_sfx
	rjmp .L_st_check19
.L_st_check6:
	lds r24,arcade_sound_ram+6
	tst r24
	breq .L_st_check19
	lds r24,arcade_sound_game_flags
	sbrc r24,0
	rjmp .L_st_clr6
	lds r24,arcade_sound_player_flags
	sbrc r24,7
	rjmp .L_st_clr6
	ldi r24,6
	rcall .L_st_sfx
	rjmp .L_st_check19
.L_st_clr6:
	ldi r24,6
	rcall .L_sd_clr_req_act
.L_st_check19:
	lds r24,arcade_sound_ram+19
	tst r24
	breq .L_st_coin
	tst r17
	brne 9f
	lds r24,arcade_sound_player_flags
	sbrs r24,5
	rjmp .L_st_clr19
9:
	ldi r24,19
	rcall .L_st_sfx
	rjmp .L_st_coin
.L_st_clr19:
	ldi r24,19
	rcall .L_sd_clr_req_act
.L_st_coin:
	lds r24,arcade_sound_ram
	tst r24
	breq .L_st_done
	clr r24
	pop r29
	pop r28
	pop r17
	pop r16
.L_st_sfx:
	clr r22
	ldi r20,1
	rjmp Track
.L_st_done:
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size ArcadeSoundTick,.-ArcadeSoundTick

	.section .progmem.data.sd_priority,"a",@progbits
.L_sd_priority:
	.byte 1,8,2,3,20,7,4,5

	.section .text.ArcadeSoundApply,"ax",@progbits
	.global ArcadeSoundApply
	.type ArcadeSoundApply,@function
ArcadeSoundApply:
	push r16
	push r17
	push r28
	push r29
	clr r17
	ldi r28,lo8(arcade_sound_ram+128)
	ldi r29,hi8(arcade_sound_ram+128)
.L_sa_loop:
	ldi r30,lo8(arcade_sound_ram+143)
	ldi r31,hi8(arcade_sound_ram+143)
	add r30,r17
	adc r31,r1
	ld r18,Z                     /* wave */
	ld r20,Y
	swap r20
	andi r20,0xF0                /* low = reg[0] << 4 */
	ldd r21,Y+1
	andi r21,0x0F
	ldd r25,Y+2
	swap r25
	andi r25,0xF0
	or r21,r25                   /* middle */
	ldd r22,Y+3
	andi r22,0x0F                /* high */
	clr r23
	ldd r16,Y+4                  /* vol (ABI-preserved arg) */
	mov r24,r17
	call NamcoSetVoice
	adiw r28,5
	inc r17
	cpi r17,3
	brne .L_sa_loop
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size ArcadeSoundApply,.-ArcadeSoundApply
