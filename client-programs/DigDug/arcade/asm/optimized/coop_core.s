/* Local simultaneous 2-player co-op engine for Dig Dug Arcade 128K.
 * 17 bytes BSS (arcade_coop[1], arcade_p2_state[14], arcade_p2_old_pad[2]).
 * Zero 1P runtime overhead; P2 yellow/green recolor reuses blitter_odd.inc (0 extra Flash tiles). */

	.section .bss.arcade_coop,"aw",@nobits
.global arcade_coop
	.type arcade_coop,@object
	.size arcade_coop,1
arcade_coop:
	.zero 1

	.section .bss.arcade_p2_state,"aw",@nobits
.global arcade_p2_state
	.type arcade_p2_state,@object
	.size arcade_p2_state,14
arcade_p2_state:
	.zero 14

	.section .bss.arcade_p2_old_pad,"aw",@nobits
.global arcade_p2_old_pad
	.type arcade_p2_old_pad,@object
	.size arcade_p2_old_pad,2
arcade_p2_old_pad:
	.zero 2

/* Swap 14 per-player bytes/bits between arcade_game_state and arcade_p2_state,
 * flipping COOP_IS_P2 (bit 3). CoopCopyToP2 copies current state into arcade_p2_state
 * without modifying arcade_game_state or bit 3. 0 pushes; preserves r22..r25, Y, r2..r17. */
	.section .text.CoopSwapPlayer,"ax",@progbits
.global CoopSwapPlayer
	.type CoopSwapPlayer,@function
CoopSwapPlayer:
	clt
	rjmp .L_coop_xfer
.global CoopCopyToP2
	.type CoopCopyToP2,@function
CoopCopyToP2:
	set
.L_coop_xfer:
	ldi r26,lo8(arcade_p2_state)
	ldi r27,hi8(arcade_p2_state)
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ldi r20,7                    /* bytes 0..6 */
	rcall .L_coop_xfer_n
	adiw r30,4                   /* bytes 11..12 */
	ldi r20,2
	rcall .L_coop_xfer_n
	adiw r30,7                   /* bytes 20..22 */
	ldi r20,3
	rcall .L_coop_xfer_n
	/* Z is now arcade_game_state+23! Use Z-relative offsets (-5 -> +18, +1 -> +24, +30 -> +53)! */
	ld r18,X
	ld r19,Z
	mov r20,r19
	andi r19,0xFE
	st X+,r19
	brts 1f
	andi r20,1
	or r18,r20
	st Z,r18
1:
	ld r18,X                     /* old p2[13] */
	sbiw r30,5                   /* Z = arcade_game_state+18 */
	ld r20,Z
	mov r19,r20
	andi r19,0xF0
	brts 2f
	andi r20,0x0F
	mov r21,r18
	andi r21,0xF0
	or r20,r21
	st Z,r20
2:
	ldd r20,Z+35                 /* arcade_game_state+53 */
	sbrc r20,3
	ori r19,8
	brts 3f
	andi r20,0xF7
	sbrc r18,3
	ori r20,8
	std Z+35,r20
3:
	ldd r20,Z+6                  /* arcade_game_state+24 */
	mov r21,r20
	andi r21,3
	or r19,r21
	st X,r19
	brts 4f
	andi r20,0xFC
	andi r18,3
	or r20,r18
	std Z+6,r20
	lds r18,arcade_coop
	ldi r19,8
	eor r18,r19
	sts arcade_coop,r18
4:
	ret
.L_coop_xfer_n:
	ld r18,X
	ld r19,Z
	st X+,r19
	brts 5f
	st Z+,r18
	rjmp 6f
5:
	adiw r30,1
6:
	dec r20
	brne .L_coop_xfer_n
	ret
	.size CoopCopyToP2,.-CoopCopyToP2
	.size CoopSwapPlayer,.-CoopSwapPlayer

/* Position P1 at (97,128) left and P2 at (129,128) right in center room when 2P active. */
	.section .text.CoopInitRound,"ax",@progbits
.global CoopInitRound
	.type CoopInitRound,@function
CoopInitRound:
	lds r24,arcade_coop
	sbrs r24,0
	ret
	andi r24,0xC1
	sts arcade_coop,r24
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	ldi r24,97
	st Z,r24
	ldi r24,6
	std Z+2,r24
	std Z+3,r24
	ldi r24,0x70
	std Z+11,r24
	ldi r30,lo8(arcade_p2_state)
	ldi r31,hi8(arcade_p2_state)
	ldi r24,14
1:
	st Z+,r1
	dec r24
	brne 1b
	sbiw r30,14
	ldi r24,129
	st Z,r24
	ldi r24,128
	std Z+1,r24
	ldi r24,2
	std Z+2,r24
	std Z+3,r24
	ldi r24,16
	std Z+5,r24
	ldi r24,0xF0
	std Z+7,r24
	ldi r24,0x81
	std Z+8,r24
	lds r24,arcade_p2_old_pad+1
	andi r24,0x3F
	sts arcade_p2_old_pad+1,r24
	ret
	.size CoopInitRound,.-CoopInitRound

/* Shared tether/cable/pop-wait cleanup across P1 and P2.
 * r24 == 0: clear pop-wait bit 4 on P1 and P2.
 * r24 = 1..8: untether matching player(s) hooked to slot r24.
 * r24 = 0x80|(1..8): clear cable bit 3 only for matching player(s) (unconditional in 1P).
 * Preserves r22, r23, r28, r29, Z (r30:r31), and r2..r17. */
	.section .text.CoopUntetherSlot,"ax",@progbits
.global CoopUntetherSlot
	.type CoopUntetherSlot,@function
CoopUntetherSlot:
	tst r24
	brne .L_cu_slot
	lds r25,arcade_game_state+23
	andi r25,0xEF
	sts arcade_game_state+23,r25
	lds r25,arcade_p2_state+12
	andi r25,0xEF
	sts arcade_p2_state+12,r25
	ret
.L_cu_slot:
	push r24
	rcall .L_cu_one
	pop r24
	lds r20,arcade_coop
	sbrs r20,0
	ret
	push r30
	push r31
	rcall CoopSwapPlayer
	rcall .L_cu_one
	rcall CoopSwapPlayer
	pop r31
	pop r30
	ret
.L_cu_one:
	mov r19,r24
	andi r19,15
	lds r20,arcade_coop
	sbrc r20,0                   /* in 2P, always require matching hook slot */
	rjmp .L_cu_chk
	sbrc r24,7
	jmp ArcadeHarpoonClearCable  /* 1P mode: unconditional cable clear */
	sbrc r24,5
	rjmp .L_cu_tether_only       /* 1P mode: unconditional H_TETHER clear (timer==13) */
.L_cu_chk:
	lds r18,arcade_game_state+18
	swap r18
	andi r18,15
	cp r18,r19
	brne 2f
	sbrc r24,7
	jmp ArcadeHarpoonClearCable
	sbrc r24,5
	rjmp .L_cu_tether_only
	sbrc r24,6                   /* crushed enemy (enemy_update) also resets H_TIMER */
	sts arcade_game_state+20,r1
	lds r18,arcade_game_state+5
	andi r18,0xF7
	sts arcade_game_state+5,r18
	call ArcadeHarpoonClearCable
.L_cu_tether_only:
	lds r18,arcade_game_state+23
	andi r18,0xFD
	sts arcade_game_state+23,r18
2:
	ret
	.size CoopUntetherSlot,.-CoopUntetherSlot

/* Shared 4-way D-pad + pump button decoder for P1 and P2. */
	.section .text.CoopDecodePad,"ax",@progbits
.global CoopDecodePad
	.type CoopDecodePad,@function
CoopDecodePad:
	mov r20,r24
	or r20,r25
	ldi r25,32
	sbrc r20,0
	ldi r25,0
	mov r20,r24
	andi r20,0xC0
	cpi r20,0xC0
	breq .L_cdp_none
	mov r20,r24
	andi r20,0x30
	cpi r20,0x30
	breq .L_cdp_none
	mov r20,r24
	andi r20,0x90
	cpi r20,0x90
	breq .L_cdp_r
	sbrc r24,4
	rjmp .L_cdp_u
	sbrc r24,6
	rjmp .L_cdp_l
	sbrc r24,5
	rjmp .L_cdp_d
	sbrs r24,7
	rjmp .L_cdp_none
.L_cdp_r:
	ldi r24,2
	ret
.L_cdp_u:
	ldi r24,0
	ret
.L_cdp_l:
	ldi r24,6
	ret
.L_cdp_d:
	ldi r24,4
	ret
.L_cdp_none:
	ldi r24,8
	ret
	.size CoopDecodePad,.-CoopDecodePad

/* Shared pump edge/hold latch for P1 and P2. */
	.section .text.CoopLatchPump,"ax",@progbits
.global CoopLatchPump
	.type CoopLatchPump,@function
CoopLatchPump:
	mov r25,r24
	ori r24,16
	ld r18,X
	sbrs r25,5
	rjmp 1f
	sbrs r18,6
	andi r18,0x7F
	andi r18,0xBF
	rjmp 2f
1:
	sbrs r18,6
	rjmp 3f
	sbrs r18,7
	andi r24,0xEF
	ori r18,0x80
3:
	ori r18,0x40
2:
	st X,r18
	ret
	.size CoopLatchPump,.-CoopLatchPump

/* Shared 2P single-player knockout check (used by ArcadePlayerHit & CoopCrushTick).
 * Returns r25 = 0 if game should continue (single player knocked out or already down);
 * returns r25 = 1 if caller should proceed with full 1P death / 2P team wipe!
 * Preserves r24 and r22 when returning r25 = 1! */
	.section .text.CoopTryKnockout,"ax",@progbits
.global CoopTryKnockout
	.type CoopTryKnockout,@function
CoopTryKnockout:
	lds r18,arcade_coop
	ldi r25,1
	sbrs r18,0
	ret
	ldi r19,2
	sbrc r18,3
	ldi r19,4
	mov r20,r18
	and r20,r19
	breq 1f
	clr r25
	ret
1:
	or r18,r19
	sts arcade_coop,r18
	ldi r20,6
	eor r20,r19
	and r20,r18
	breq 2f
	sbrc r18,3
	ori r18,16                   /* COOP_WIPE_P2 */
	sts arcade_coop,r18
	ret                          /* r25 == 1: team wipe! */
2:
	/* Teammate still alive: clean out downed player & play death vanish SFX. */
	call ArcadeHarpoonReset
	ldi r30,lo8(arcade_game_state+18)
	ldi r31,hi8(arcade_game_state+18)
	ld r18,Z
	andi r18,15
	st Z,r18
	ldd r18,Z+5
	andi r18,1
	std Z+5,r18
	ldd r18,Z+6
	andi r18,0xFC
	std Z+6,r18
	ldi r24,5
	call ArcadeSoundRequest
	clr r25
	ret
	.size CoopTryKnockout,.-CoopTryKnockout

/* Per-player rock-crush countdown (G_STATUS bit 1, H_COUNTER). */
	.section .text.CoopCrushTick,"ax",@progbits
.global CoopCrushTick
	.type CoopCrushTick,@function
CoopCrushTick:
	lds r24,arcade_game_state+24
	sbrs r24,1
	ret
	lds r25,arcade_game_state+22
	tst r25
	breq 1f
	dec r25
	sts arcade_game_state+22,r25
	ret
1:
	rcall CoopTryKnockout
	tst r25
	breq 2f
	lds r24,arcade_game_state+5
	ori r24,0x80
	sts arcade_game_state+5,r24
	lds r24,arcade_coop
	sbrc r24,3
	rjmp CoopCopyToP2
2:
	ret
	.size CoopCrushTick,.-CoopCrushTick

/* Nearest living player coordinates for 2P enemy AI.
 * Input: r24 = ex, r22 = ey. Output: r24 = tx, r22 = ty. 0 pushes! */
	.section .text.CoopNearestPlayer,"ax",@progbits
.global CoopNearestPlayer
	.type CoopNearestPlayer,@function
CoopNearestPlayer:
	lds r18,arcade_coop
	sbrc r18,1
	rjmp .L_cnp_p2
	sbrc r18,2
	rjmp .L_cnp_p1
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	rcall .L_cnp_dist
	movw r20,r18
	ldi r30,lo8(arcade_p2_state)
	ldi r31,hi8(arcade_p2_state)
	rcall .L_cnp_dist
	cp r18,r20
	cpc r19,r21
	brlo .L_cnp_load             /* Z is already arcade_p2_state! */
.L_cnp_p1:
	ldi r30,lo8(arcade_game_state)
	ldi r31,hi8(arcade_game_state)
	rjmp .L_cnp_load
.L_cnp_p2:
	ldi r30,lo8(arcade_p2_state)
	ldi r31,hi8(arcade_p2_state)
.L_cnp_load:
	ld r24,Z
	ldd r22,Z+1
	ret
.L_cnp_dist:
	ld r18,Z
	ldd r19,Z+1
	sub r18,r24
	brcc 1f
	neg r18
1:
	sub r19,r22
	brcc 2f
	neg r19
2:
	add r18,r19
	clr r19
	adc r19,r1
	ret
	.size CoopNearestPlayer,.-CoopNearestPlayer
