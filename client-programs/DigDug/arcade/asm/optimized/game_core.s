/* Hand-optimized arcade player, stage, and terrain engine (replaces compiler baseline in game_core.o).
 * Zero stack frame and zero cli in ArcadePlayerTerrain; 0-push ArcadeWriteTile & ArcadeSpawn. */

	.section .text.ArcadeWriteTile,"ax",@progbits
	.global ArcadeWriteTile
	.type ArcadeWriteTile,@function
ArcadeWriteTile:
	/* r25:r24 = native address, r22 = native code. 0 pushes!
	 * ArcadeScreenCell preserves r22 and r26:r27 (clobbers only r18,r19,r24,r25,r0). */
	movw r26,r24
	call ArcadeScreenCell
	subi r24,56
	sbci r25,0
	/* Valid visible+footer cells are 56..1007 -> (at - 56) < 952. */
	cpi r24,lo8(952)
	ldi r20,hi8(952)
	cpc r25,r20
	brlo 8f
	ret
8:
	movw r30,r24
	subi r30,lo8(-(vram+56))
	sbci r31,hi8(-(vram+56))
	/* Footer border check: at >= 952 <=> (at - 56) >= 896 (0x0380). */
	cpi r24,lo8(896)
	ldi r20,hi8(896)
	cpc r25,r20
	brlo .L_wt_not_border
	ldi r24,250
	cpi r22,127
	brne 9f
	st Z,r24
	ret
9:
	ldi r24,251
	cpi r22,140
	brne .L_wt_not_border
	st Z,r24
	ret
.L_wt_not_border:
	mov r24,r22
	subi r24,14
	cpi r24,2
	brsh 1f
	subi r24,lo8(-222)
	rjmp .L_wt_store
1:
	mov r24,r22
	andi r24,127
	subi r24,0x1A
	cpi r24,26
	brsh 2f
	subi r24,lo8(-224)
	rjmp .L_wt_store
2:
	mov r24,r22
	subi r24,0x10
	cpi r24,10
	brsh 3f
	subi r24,lo8(-208)
	rjmp .L_wt_store
3:
	/* Map terrain code to index (r25). */
	mov r25,r22
	cpi r22,13
	brlo .L_wt_got_idx
	ldi r25,13
	cpi r22,0x7E
	breq .L_wt_got_idx
	mov r24,r22
	subi r24,0x8C
	cpi r24,5
	brsh 4f
	subi r24,lo8(-15)
	mov r25,r24
	rjmp .L_wt_got_idx
4:
	ldi r25,14
.L_wt_got_idx:
	/* Playfield range: 0x8040 <= addr < 0x83C0 <=> addr - 0x8040 < 0x0380. */
	movw r18,r26
	subi r18,lo8(0x8040)
	sbci r19,hi8(0x8040)
	cpi r18,lo8(0x0380)
	ldi r20,hi8(0x0380)
	cpc r19,r20
	brsh .L_wt_depth3
	mov r18,r26
	andi r18,31
	subi r18,lo8(-2)             /* row = 2 + (addr & 31) */
	cpi r22,0x7E
	brne 5f
	cpi r18,4
	brne 5f
	ldi r24,205                  /* 128 + 77 scalloped surface */
	rjmp .L_wt_store
5:
	clr r24
	cpi r18,12
	brlo .L_wt_got_depth
	ldi r24,1
	cpi r18,19
	brlo .L_wt_got_depth
	ldi r24,2
	cpi r18,26
	brlo .L_wt_got_depth
.L_wt_depth3:
	ldi r24,3
.L_wt_got_depth:
	/* index == 12, 13, or 15..18 always use depth 0. */
	mov r18,r25
	subi r18,12
	cpi r18,2
	brlo 6f
	subi r18,3                   /* index - 15 */
	cpi r18,4
	brsh 7f
6:
	clr r24
7:
	ldi r18,20
	mul r24,r18
	mov r24,r0
	clr r1
	add r24,r25
	subi r24,lo8(-128)
.L_wt_store:
	st Z,r24
.L_wt_ret:
	ret
	.size ArcadeWriteTile,.-ArcadeWriteTile

	.section .text.ArcadeRoundIndex,"ax",@progbits
	.global ArcadeRoundIndex
	.type ArcadeRoundIndex,@function
ArcadeRoundIndex:
	cpi r24,16
	brlo 1f
	andi r24,3
	subi r24,lo8(-12)
	rjmp 2f
1:
	tst r24
	breq 3f
2:
	dec r24
3:
	ret
	.size ArcadeRoundIndex,.-ArcadeRoundIndex

	.section .text.ArcadeSpawn,"ax",@progbits
	.global ArcadeSpawn
	.type ArcadeSpawn,@function
ArcadeSpawn:
	/* r24=rock, r22=slot. 0 pushes! ArcadeRoundIndex touches only r24. */
	mov r20,r24
	lds r24,arcade_game_state+7
	rcall ArcadeRoundIndex
	lsl r24
	lsl r24
	lsl r24                      /* roundIndex <= 14 -> *8 <= 112 */
	add r24,r22
	ldi r30,lo8(arcade_round_monsters)
	ldi r31,hi8(arcade_round_monsters)
	tst r20
	breq 1f
	ldi r30,lo8(arcade_round_rocks)
	ldi r31,hi8(arcade_round_rocks)
1:
	add r30,r24
	adc r31,r1
	lpm r24,Z
	ret
	.size ArcadeSpawn,.-ArcadeSpawn

	.section .text.Stamp,"ax",@progbits
	.type Stamp,@function
Stamp:
	/* r25:r24=address, r22=vertical, r20=short_tunnel. */
	push r16
	push r17
	push r28
	push r29
	movw r16,r24
	tst r22
	breq .L_st_horiz
	ldi r28,8
	tst r20
	breq 1f
	ldi r28,4
1:
	/* Left column (bit 7 = 0 -> 0, count*2, 4), then Right column (bit 7 = 1 -> 1, count*3, 5). */
	rcall .L_st_vcol
	ldi r24,31
	sub r24,r28                  /* 31 - count = 32 - (count + 1) */
	add r16,r24
	adc r17,r1
	ori r28,128
	rcall .L_st_vcol
	rjmp .L_st_pop
.L_st_vcol:
	ldi r22,0
	rcall .L_st_vwr
	mov r29,r28
	andi r29,15
2:
	subi r16,lo8(-1)
	sbci r17,hi8(-1)
	ldi r22,2
	rcall .L_st_vwr
	dec r29
	brne 2b
	subi r16,lo8(-1)
	sbci r17,hi8(-1)
	ldi r22,4
.L_st_vwr:
	sbrc r28,7
	inc r22
	movw r24,r16
	rjmp ArcadeWriteTile
.L_st_horiz:
	ldi r28,6
	tst r20
	breq 4f
	ldi r28,4
4:
	ldi r29,10
	rcall .L_st_hpair
	ldi r29,8
5:
	subi r16,lo8(-32)
	sbci r17,hi8(-32)
	rcall .L_st_hpair
	dec r28
	brne 5b
	subi r16,lo8(-32)
	sbci r17,hi8(-32)
	ldi r29,6
	rcall .L_st_hpair
.L_st_pop:
	pop r29
	pop r28
	pop r17
	pop r16
	ret
.L_st_hpair:
	movw r24,r16
	mov r22,r29
	rcall ArcadeWriteTile
	movw r24,r16
	adiw r24,1
	mov r22,r29
	inc r22
	rjmp ArcadeWriteTile
	.size Stamp,.-Stamp

	.section .text.ArcadeInitStage,"ax",@progbits
	.global ArcadeInitStage
	.type ArcadeInitStage,@function
ArcadeInitStage:
	push r15
	push r16
	push r17
	push r28
	push r29
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ldi r25,54
1:
	st Z+,r1
	dec r25
	brne 1b
	tst r24
	brne 2f
	ldi r24,1
2:
	sts arcade_game_state+7,r24
	rcall ArcadeStageCacheRead
	tst r24
	breq 10f
	rjmp .L_is_cached
10:
	/* Clear 0x8000..0x83FF with code 12. */
	ldi r28,lo8(0x8000)
	ldi r29,hi8(0x8000)
3:
	movw r24,r28
	ldi r22,12
	rcall ArcadeWriteTile
	adiw r28,1
	cpi r29,hi8(0x8400)
	brne 3b
	/* Fill playfield 0x8040..0x83BF. */
	ldi r28,lo8(0x8040)
	ldi r29,hi8(0x8040)
4:
	mov r24,r28
	andi r24,31
	ldi r22,0x7F
	cpi r24,3
	brsh 5f
	ldi r22,0x7E
	cpi r24,1
	brne 5f
	ldi r22,0x8D
5:
	movw r24,r28
	rcall ArcadeWriteTile
	adiw r28,1
	cpi r28,lo8(0x83C0)
	ldi r25,hi8(0x83C0)
	cpc r29,r25
	brne 4b
	/* Border accents. */
	ldi r24,lo8(0x8041)
	ldi r25,hi8(0x8041)
	ldi r22,0x8F
	rcall ArcadeWriteTile
	ldi r24,lo8(0x83C0)
	ldi r25,hi8(0x83C0)
	ldi r22,0x8E
	rcall ArcadeWriteTile
	ldi r24,lo8(0x83A1)
	ldi r25,hi8(0x83A1)
	ldi r22,0x8F
	rcall ArcadeWriteTile
	/* Stamp 8 round tunnels. */
	lds r24,arcade_game_state+7
	rcall ArcadeRoundIndex
	mov r29,r24                  /* save roundIndex (0 => long tunnels) */
	ldi r25,16
	mul r24,r25
	movw r16,r0
	clr r1
	subi r16,lo8(-(arcade_round_tunnels))
	sbci r17,hi8(-(arcade_round_tunnels))
	clr r15
6:
	movw r30,r16
	lpm r24,Z+
	lpm r25,Z+
	movw r16,r30
	mov r20,r24
	or r20,r25
	breq 7f
	ldi r22,1
	ldi r20,4
	cp r15,r20
	brlo 8f
	clr r22
8:
	mov r20,r29                  /* short_tunnel = (roundIndex != 0) */
	rcall Stamp
7:
	inc r15
	ldi r24,8
	cp r15,r24
	brne 6b
	/* Center room. */
	ldi r24,lo8(0x81D0)
	ldi r25,hi8(0x81D0)
	clr r22
	ldi r20,1
	rcall Stamp
	/* Center shaft: 15 tiles at 0x8202+n and 0x8222+n. */
	ldi r28,lo8(0x8202)
	ldi r29,hi8(0x8202)
	ldi r16,lo8(arcade_center_shaft)
	ldi r17,hi8(arcade_center_shaft)
9:
	movw r30,r16
	lpm r22,Z
	movw r24,r28
	rcall ArcadeWriteTile
	movw r30,r16
	adiw r30,15
	lpm r22,Z
	movw r24,r28
	adiw r24,32
	rcall ArcadeWriteTile
	subi r16,lo8(-1)
	sbci r17,hi8(-1)
	adiw r28,1
	cpi r28,lo8(0x8211)
	brne 9b
	lds r24,arcade_game_state+7
	rcall ArcadeStageCacheWrite
.L_is_cached:
	call ArcadeHudInit
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ldi r24,0x71
	st Z,r24
	ldi r24,0x80
	std Z+1,r24
	ldi r24,2
	std Z+2,r24
	std Z+3,r24
	ldi r24,16
	std Z+5,r24
	ldi r24,0x30
	std Z+11,r24
	ldi r24,0x82
	std Z+12,r24
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	jmp CoopInitRound
	.size ArcadeInitStage,.-ArcadeInitStage

	.section .text.ArcadeTurnAllowed,"ax",@progbits
	.global ArcadeTurnAllowed
	.type ArcadeTurnAllowed,@function
ArcadeTurnAllowed:
	/* r24=dir, r22=x, r20=y */
	andi r24,0xFB                /* 0 or 4 -> 0; 2 or 6 -> 2 */
	brne 1f
	andi r22,15
	ldi r24,1
	cpi r22,1
	breq 3f
	clr r24
	ret
1:
	cpi r24,2
	brne 2f
	cpi r20,32
	brsh 4f
	ldi r24,1
	cpi r20,8
	breq 3f
	clr r24
	ret
4:
	andi r20,15
	ldi r24,1
	breq 3f
	clr r24
	ret
2:
	ldi r24,1
3:
	ret
	.size ArcadeTurnAllowed,.-ArcadeTurnAllowed

	.section .text.ArcadePlayerMoveTwo,"ax",@progbits
	.global ArcadePlayerMoveTwo
	.type ArcadePlayerMoveTwo,@function
ArcadePlayerMoveTwo:
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ld r18,Z
	ldd r19,Z+1
	ldd r24,Z+2
	andi r24,15
	breq 1f
	cpi r24,2
	breq 2f
	cpi r24,4
	breq 3f
	cpi r24,6
	brne 5f
	subi r18,2
	rjmp 4f
1:
	subi r19,2
	rjmp 4f
2:
	subi r18,lo8(-2)
	rjmp 4f
3:
	subi r19,lo8(-2)
4:
	mov r24,r18
	subi r24,17
	cpi r24,209                  /* 225 - 17 + 1 */
	brsh 5f
	mov r24,r19
	subi r24,8
	cpi r24,233                  /* 240 - 8 + 1 */
	brsh 5f
	/* In 2P mode while both players are alive, keep both inside the 200-line viewport. */
	lds r24,arcade_coop
	andi r24,7
	cpi r24,1
	brne .L_pmt_store
	lds r24,arcade_camera_y
	ldd r25,Z+1
	cp r19,r25
	breq .L_pmt_store
	brlo .L_pmt_top
	subi r24,lo8(-168)
	cp r24,r19
	brlo 5f
	rjmp .L_pmt_store
.L_pmt_top:
	cpi r24,24
	brlo .L_pmt_store
	subi r24,16
	cp r19,r24
	brlo 5f
.L_pmt_store:
	st Z,r18
	std Z+1,r19
5:
	ret
	.size ArcadePlayerMoveTwo,.-ArcadePlayerMoveTwo

	.section .text.ArcadePlayerFrame,"ax",@progbits
	.global ArcadePlayerFrame
	.type ArcadePlayerFrame,@function
ArcadePlayerFrame:
	push r16
	push r17
	push r28
	push r29
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ldd r18,Z+2
	cpi r24,8
	brne 1f
	ori r18,64
	std Z+2,r18
	rjmp 2f
1:
	mov r25,r18
	andi r25,63
	std Z+3,r25
	andi r18,15
	cp r18,r24
	breq 3f
	ori r24,128
3:
	std Z+2,r24
2:
	ldd r24,Z+2
	mov r28,r24
	andi r28,15
	ldd r29,Z+1
	cpi r29,8
	brne 4f
	tst r28
	brne 4f
	ldi r24,2
	std Z+2,r24
	rjmp .L_pf_ret
4:
	ldd r16,Z+5
	ldi r25,64
	sbrc r16,4
	ldi r25,80
	mov r16,r25                  /* speed */
	ld r17,Z                     /* x */
	mov r24,r28
	mov r22,r17
	mov r20,r29
	rcall ArcadeTurnAllowed
	ldd r18,Z+3
	andi r18,15
	tst r24
	brne 5f
	std Z+2,r18
	rjmp 6f
5:
	cp r28,r18
	breq 6f
	lds r24,arcade_intro
	sbrc r24,6                   /* FRONT_DEMO: CPU1 $118F skips turn clock reset in attract mode */
	rjmp 6f
	ldi r24,2
	std Z+4,r24
6:
	ldd r28,Z+2
	andi r28,15
	/* RockAhead(direction): shift (r17=x, r29=y) by 16 in direction. */
	tst r28
	breq .L_pf_ru
	cpi r28,2
	breq .L_pf_rr
	cpi r28,4
	breq .L_pf_rd
	cpi r28,6
	brne .L_pf_norock
	subi r17,16
	rjmp .L_pf_rloop_init
.L_pf_ru:
	subi r29,16
	rjmp .L_pf_rloop_init
.L_pf_rr:
	subi r17,lo8(-16)
	rjmp .L_pf_rloop_init
.L_pf_rd:
	subi r29,lo8(-16)
.L_pf_rloop_init:
	ldi r22,1
.L_pf_rloop:
	mov r24,r22
	push r22
	call ArcadeRockX
	pop r22
	tst r24
	breq .L_pf_rnext
	cp r24,r17
	brne .L_pf_rnext
	mov r24,r22
	push r22
	call ArcadeRockY
	pop r22
	cp r24,r29
	breq .L_pf_rockhit
.L_pf_rnext:
	inc r22
	cpi r22,7
	brne .L_pf_rloop
.L_pf_norock:
	clt
	rjmp 1f
.L_pf_rockhit:
	set
1:
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ldd r24,Z+5
	andi r24,0xFB
	brts 2f
	rjmp .L_pf_rstore
2:
	ori r24,4
.L_pf_rstore:
	std Z+5,r24
	cpi r28,8
	breq .L_pf_ret
	ldd r24,Z+2
	sbrc r24,6
	rjmp .L_pf_ret
	ldd r25,Z+4
	mov r18,r25
	sub r18,r16
	std Z+4,r18
	cp r25,r16
	brsh .L_pf_ret
	sbrc r24,7
	rjmp .L_pf_ret
	ldd r24,Z+6
	inc r24
	std Z+6,r24
	ldd r24,Z+5
	sbrs r24,2
	rcall ArcadePlayerMoveTwo
.L_pf_ret:
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size ArcadePlayerFrame,.-ArcadePlayerFrame

	.section .text.ArcadeCarveFront,"ax",@progbits
	.global ArcadeCarveFront
	.type ArcadeCarveFront,@function
ArcadeCarveFront:
	/* r25:r24 = q[4] ptr, r22 = direction */
	push r14
	push r15
	push r16
	push r17
	push r28
	movw r30,r24
	tst r22
	breq 1f
	cpi r22,2
	breq 2f
	cpi r22,4
	breq 3f
	cpi r22,6
	brne .L_cf_done
	ldd r14,Z+2
	ldd r15,Z+3
	ldd r16,Z+6
	ldd r17,Z+7
	clr r28
	rjmp .L_cf_pair
1:
	ldd r14,Z+4
	ldd r15,Z+5
	ldd r16,Z+6
	ldd r17,Z+7
	ldi r28,1
	rjmp .L_cf_pair
2:
	ld r14,Z
	ldd r15,Z+1
	ldd r16,Z+4
	ldd r17,Z+5
	clr r28
	rjmp .L_cf_pair
3:
	ld r14,Z
	ldd r15,Z+1
	ldd r16,Z+2
	ldd r17,Z+3
	ldi r28,1
.L_cf_pair:
	movw r24,r14
	ldi r20,8
	sbrc r28,0
	ldi r20,3
	rcall .L_cf_one
	brcs .L_cf_done
	movw r24,r16
	ldi r20,9
	sbrc r28,0
	ldi r20,2
	rcall .L_cf_one
.L_cf_done:
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	ret
	.size ArcadeCarveFront,.-ArcadeCarveFront

	.section .text.ArcadeCarveBack,"ax",@progbits
	.global ArcadeCarveBack
	.type ArcadeCarveBack,@function
ArcadeCarveBack:
	/* r25:r24=q[4] ptr, r22=dir, r20=previous, r18=reverse */
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	movw r30,r24
	tst r18
	brne 1f
	mov r24,r22
	subi r24,lo8(-4)
	andi r24,7
	ldi r28,1
	cp r24,r20
	breq 2f
	clr r28
	rjmp 2f
1:
	ldi r28,1
2:
	tst r22
	breq .L_cb_0
	cpi r22,2
	breq .L_cb_2
	cpi r22,4
	breq .L_cb_4
	cpi r22,6
	brne .L_cb_done
	ldd r14,Z+2
	ldd r15,Z+3
	ldd r16,Z+6
	ldd r17,Z+7
	ldi r24,10
	mov r13,r24
	ldi r29,11
	rjmp .L_cb_do
.L_cb_0:
	ldd r14,Z+4
	ldd r15,Z+5
	ldd r16,Z+6
	ldd r17,Z+7
	ldi r24,5
	mov r13,r24
	ldi r29,4
	rjmp .L_cb_do
.L_cb_2:
	ld r14,Z
	ldd r15,Z+1
	ldd r16,Z+4
	ldd r17,Z+5
	ldi r24,6
	mov r13,r24
	ldi r29,7
	rjmp .L_cb_do
.L_cb_4:
	ld r14,Z
	ldd r15,Z+1
	ldd r16,Z+2
	ldd r17,Z+3
	clr r13
	inc r13
	clr r29
.L_cb_do:
	movw r24,r14
	mov r22,r13
	rcall .L_cb_one
	movw r24,r16
	mov r22,r29
	rcall .L_cb_one
.L_cb_done:
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	ret
	.size ArcadeCarveBack,.-ArcadeCarveBack

	.section .text.ArcadePlayerTerrain,"ax",@progbits
	.global ArcadePlayerTerrain
	.type ArcadePlayerTerrain,@function
ArcadePlayerTerrain:
	/* Zero stack frame, zero cli! q[0..3] are {q0, q0-32, q0+1, q0-31}. */
	push r16
	push r17
	push r28
	push r29
	lds r28,arcade_game_state+2
	andi r28,15
	mov r24,r28
	rcall .L_pt_quad0            /* r17:r16 = q0 */
	lds r24,arcade_game_state+5
	ori r24,16
	sts arcade_game_state+5,r24
	/* Probe all 4 quad tiles for undug dirt (0x7F). */
	movw r24,r16
	rcall .L_pt_probe
	movw r24,r16
	subi r24,32
	sbci r25,0
	rcall .L_pt_probe
	movw r24,r16
	adiw r24,1
	rcall .L_pt_probe
	movw r24,r16
	subi r24,31
	sbci r25,0
	rcall .L_pt_probe
	lds r18,arcade_game_state+11
	lds r19,arcade_game_state+12
	sts arcade_game_state+11,r16
	sts arcade_game_state+12,r17
	lds r24,arcade_game_state+24
	sbrc r24,0
	rjmp .L_pt_ret
	cp r18,r16
	cpc r19,r17
	breq .L_pt_same_quad
	rcall .L_pt_carve_front
	rcall .L_pt_carve_front
.L_pt_same_quad:
	lds r29,arcade_game_state+3
	mov r24,r28
	eor r24,r29
	andi r24,7
	brne 10f
	rjmp .L_pt_ret
10:
	mov r24,r29
	andi r24,15
	rcall .L_pt_quad0            /* r17:r16 = q0(prev) */
	sts arcade_game_state+11,r16
	sts arcade_game_state+12,r17
	/* Inline ArcadeCarveBack on q0 without stack array! */
	lds r18,arcade_game_state+5
	andi r18,128
	mov r20,r29
	andi r20,7
	mov r22,r28                  /* direction */
	/* Compute reverse flag in r28 (dir is in r22). */
	tst r18
	brne 1f
	mov r24,r22
	subi r24,lo8(-4)
	andi r24,7
	ldi r28,1
	cp r24,r20
	breq 2f
	clr r28
	rjmp 2f
1:
	ldi r28,1
2:
	/* Select (off_a, off_b, ca, cb) from .L_pt_tbl[dir*2]. */
	mov r24,r22
	rcall .L_pt_tbl_ptr
	brcc .L_pt_ret
	lpm r24,Z+                   /* off_a */
	lpm r20,Z+                   /* off_b */
	lpm r22,Z+                   /* ca */
	lpm r21,Z                    /* cb */
	push r20
	push r21
	rcall .L_pt_add_s8
	rcall .L_cb_one
	pop r22
	pop r24
	rcall .L_pt_add_s8
	rcall .L_cb_one
.L_pt_ret:
	pop r29
	pop r28
	pop r17
	pop r16
	ret

.L_pt_tbl_ptr:
	cpi r24,8
	brsh 1f
	sbrc r24,0
1:
	rjmp 2f
	ldi r30,lo8(.L_pt_tbl)
	ldi r31,hi8(.L_pt_tbl)
	lsl r24
	add r30,r24
	adc r31,r1
	sec
	ret
2:
	clc
	ret

.L_pt_add_s8:
	clr r25
	sbrc r24,7
	dec r25
	add r24,r16
	adc r25,r17
	ret

	.section .progmem.data.pt_tbl,"a",@progbits
.L_pt_tbl:
	.byte  1,-31, 5, 4           /* dir 0 (U) */
	.byte  0,  1, 6, 7           /* dir 2 (R) */
	.byte  0,-32, 1, 0           /* dir 4 (D) */
	.byte -32,-31,10,11          /* dir 6 (L) */
	.section .text.ArcadePlayerTerrain,"ax",@progbits

/* Compute q0 = TileAddress(x, y) for direction r24 -> r17:r16. */
.L_pt_quad0:
	lds r25,arcade_game_state+0
	lds r18,arcade_game_state+1
	tst r24
	breq 1f
	cpi r24,6
	breq 1f
	subi r25,lo8(-6)
	subi r18,lo8(-6)
1:
	subi r25,17
	lsr r25
	lsr r25
	lsr r25
	lsr r18
	lsr r18
	lsr r18
	clr r19
	ldi r24,32
	mul r25,r24
	sub r18,r0
	sbc r19,r1
	clr r1
	subi r18,lo8(-0x83A0)
	sbci r19,hi8(-0x83A0)
	movw r16,r18
	ret

.L_pt_probe:
	rcall ArcadeReadTile
	cpi r24,0x7F
	brne 1f
	lds r24,arcade_game_state+5
	andi r24,0xEF
	sts arcade_game_state+5,r24
1:
	ret

/* Carve front on q0 in r17:r16 for direction in r28 (preserves r16,r17,r28). */
.L_pt_carve_front:
	mov r24,r28
	rcall .L_pt_tbl_ptr
	brcs 1f
	ret
1:
	push r28
	lpm r24,Z+                   /* off_a */
	lpm r29,Z                    /* off_b (r29 is free before .L_pt_same_quad!) */
	ldi r20,1
	sbrc r28,1                   /* dir 0,4 -> vert=1; dir 2,6 -> vert=0 */
	clr r20
	mov r28,r20                  /* r28 = vert */
	rcall .L_pt_add_s8
	ldi r20,8
	sbrc r28,0
	ldi r20,3
	rcall .L_cf_one
	brcs .L_ptf_done
	mov r24,r29
	rcall .L_pt_add_s8
	ldi r20,9
	sbrc r28,0
	ldi r20,2
	rcall .L_cf_one
.L_ptf_done:
	pop r28
.L_ptf_ret:
	ret

.L_cf_one:
	movw r26,r24
	rcall ArcadeReadTile
	ldi r18,2
	sbrc r28,0
	ldi r18,8
	mov r19,r24
	sub r19,r18
	cpi r19,2
	brsh 4f
	movw r24,r26
	ldi r22,12
	rcall ArcadeWriteTile
	sec
	ret
4:
	cpi r24,12
	breq .L_cf_skip
	mov r18,r24
	subi r18,0x8C
	cpi r18,4
	brlo .L_cf_skip
	cpi r24,0x7E
	brne 5f
	sbrs r28,0
	rjmp .L_cf_skip
	ldi r20,0x8C
	rjmp 6f
5:
	cpi r24,0x7F
	brne 6f
	lds r18,arcade_game_state+8
	ori r18,4
	sts arcade_game_state+8,r18
6:
	movw r24,r26
	mov r22,r20
	rcall ArcadeWriteTile
.L_cf_skip:
	clc
	ret

.L_cb_one:
	movw r26,r24
	rcall ArcadeReadTile
	cpi r24,0x7F
	brne 3f
	lds r18,arcade_game_state+8
	ori r18,4
	sts arcade_game_state+8,r18
	rjmp 4f
3:
	tst r28
	brne 5f
	cpi r24,2
	brlo 4f
	subi r24,4
	cpi r24,4
	brlo 4f
	subi r24,6
	cpi r24,2
	brsh 5f
4:
	movw r24,r26
	rjmp ArcadeWriteTile
5:
	ret
	.size ArcadePlayerTerrain,.-ArcadePlayerTerrain

	.section .text.ArcadeGameTicks,"ax",@progbits
	.global ArcadeGameTicks
	.type ArcadeGameTicks,@function
ArcadeGameTicks:
	ldi r30,lo8(arcade_game_state+13)
	ldi r31,hi8(arcade_game_state+13)
	ld r20,Z
	ldd r21,Z+1
	ldd r22,Z+2
	ldd r23,Z+3
	/* remainder += 217003 (0x00034FAB) */
	subi r20,lo8(-217003)
	sbci r21,hi8(-217003)
	sbci r22,hlo8(-217003)
	sbci r23,hhi8(-217003)
	ldi r24,1
	/* Compare against 23624997 (0x01687D25) */
	cpi r20,0x25
	ldi r18,0x7D
	cpc r21,r18
	ldi r18,0x68
	cpc r22,r18
	ldi r18,0x01
	cpc r23,r18
	brlo 1f
	subi r20,0x25
	sbci r21,0x7D
	sbci r22,0x68
	sbci r23,0x01
	ldi r24,2
1:
	st Z,r20
	std Z+1,r21
	std Z+2,r22
	std Z+3,r23
	ret
	.size ArcadeGameTicks,.-ArcadeGameTicks
