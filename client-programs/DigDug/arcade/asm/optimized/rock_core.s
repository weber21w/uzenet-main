/* Hand-optimized Namco rock physics, wobble, fall, crush, and shatter
 * (replaces all 6 remaining compiler-baseline routines in rock_core.o). */

	.section .text.ArcadeRockSet,"ax",@progbits
	.global ArcadeRockSet
	.type ArcadeRockSet,@function
ArcadeRockSet:
	/* r24=slot, r22=y, r20=flags, r18=hit, r16=timer (preserved), r14=sprite (preserved).
	 * 0 pushes! */
	mov r25,r24
	dec r25
	cpi r25,6
	brsh .L_rs_ret
	ldi r19,3
	mul r25,r19
	movw r30,r0
	clr r1
	subi r30,lo8(-(arcade_rocks))
	sbci r31,hi8(-(arcade_rocks))
	/* Map sprite (r14) to 3-bit code: 0x1e->0, 0x1f->1, 0x74->2, 0x75->3, else->4. */
	mov r19,r14
	clr r25
	cpi r19,0x1E
	breq 1f
	ldi r25,1
	cpi r19,0x1F
	breq 1f
	ldi r25,2
	cpi r19,0x74
	breq 1f
	ldi r25,3
	cpi r19,0x75
	breq 1f
	ldi r25,4
1:
	andi r22,0xF8
	or r25,r22
	st Z,r25
	cpi r20,255
	breq 2f
	andi r20,0xDF
	tst r18
	breq 2f
	ori r20,32
2:
	std Z+1,r20
	std Z+2,r16
.L_rs_ret:
	ret
	.size ArcadeRockSet,.-ArcadeRockSet

	.section .text.ArcadeRocksInit,"ax",@progbits
	.global ArcadeRocksInit
	.type ArcadeRocksInit,@function
ArcadeRocksInit:
	push r28
	push r29
	sts arcade_rock_popup+0,r1
	sts arcade_rock_popup+1,r1
	sts arcade_rock_popup+2,r1
	ldi r28,1
	ldi r30,lo8(arcade_rocks)
	ldi r31,hi8(arcade_rocks)
1:
	push r30
	push r31
	ldi r24,1
	mov r22,r28
	call ArcadeSpawn
	pop r31
	pop r30
	tst r24
	breq 2f
	andi r24,0xF0
	st Z+,r24
	st Z+,r1
	rjmp 3f
2:
	ldi r24,96
	st Z+,r24
	ldi r24,255
	st Z+,r24
3:
	st Z+,r1
	inc r28
	cpi r28,7
	brne 1b
	ldi r30,lo8(arcade_game_state+17)
	ldi r31,hi8(arcade_game_state+17)
	st Z,r1
	std Z+1,r1
	std Z+5,r1
	std Z+6,r1
	pop r29
	pop r28
	ret
	.size ArcadeRocksInit,.-ArcadeRocksInit

	.section .text.Cap,"ax",@progbits
.L_cap_tbl:
	.byte 2,3,255,255,2,3,3,3,12,12,2,2
	.type Cap,@function
Cap:
	/* r25:r24 = address. 0 pushes! ArcadeReadTile preserves r26:r27. */
	movw r26,r24
	sbiw r24,1
	call ArcadeReadTile
	cpi r24,0x7F
	breq 4f
	movw r24,r26
	call ArcadeReadTile
	cpi r24,12
	brsh 4f
	ldi r30,lo8(.L_cap_tbl)
	ldi r31,hi8(.L_cap_tbl)
	add r30,r24
	adc r31,r1
	lpm r22,Z
	sbrc r22,7
	ret
	movw r24,r26
	jmp ArcadeWriteTile
4:
	ret
	.size Cap,.-Cap

	.section .text.Shatter,"ax",@progbits
	.type Shatter,@function
Shatter:
	/* r24=slot, r22=y, r20=flags, r18=hit, r16=timer (preserved), r14=sprite (preserved). */
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	mov r28,r24                  /* slot */
	mov r29,r22                  /* y */
	mov r17,r20                  /* flags */
	mov r15,r18                  /* hit */
	/* r16=timer, r14=sprite already in callee-saved regs! */
	sbrc r17,3
	rjmp .L_sh_active
	ori r17,0x88
	ldi r16,20
	sbrs r15,0
	rjmp 1f
	lds r24,arcade_game_state+24
	sbrc r24,0
	rjmp 1f
	lds r24,arcade_coop
	sbrs r24,0
	rjmp 11f
	lds r24,arcade_p2_state+13
	sbrc r24,0
	rjmp 1f
11:
	subi r29,8
1:
	lds r24,arcade_game_state+17
	ori r24,2                    /* ROCK_SOUND_IMPACT */
	sts arcade_game_state+17,r24
	rjmp .L_sh_commit
.L_sh_active:
	tst r16
	brne .L_sh_tick
	ldi r29,144
	ldi r17,0x11
	clr r15
	lds r24,arcade_game_state+35
	andi r24,0xFD
	sts arcade_game_state+35,r24
	sts arcade_rock_popup+0,r1
	sts arcade_rock_popup+1,r1
	lds r24,arcade_fruit+4
	ori r24,1                    /* F_ROCK */
	sts arcade_fruit+4,r24
	rjmp .L_sh_commit
.L_sh_tick:
	mov r25,r16                  /* old */
	dec r16
	cpi r25,4
	breq .+2
	rjmp .L_sh_anim
	ldi r24,200
	sts arcade_life+1,r24
	lds r24,arcade_game_state+23
	andi r24,0xFE
	sts arcade_game_state+23,r24
	clr r22                      /* count */
	ldi r30,lo8(arcade_enemies)
	ldi r31,hi8(arcade_enemies)
	ldi r24,8
2:
	ld r25,Z
	sbrs r25,7
	rjmp 3f
	inc r22
	st Z,r1
	ldd r25,Z+2
	ori r25,128
	std Z+2,r25
	std Z+3,r1
	std Z+4,r1
3:
	adiw r30,11
	dec r24
	brne 2b
	lds r24,arcade_game_state+18
	andi r24,0xF0
	or r24,r22
	sts arcade_game_state+18,r24
	lds r24,arcade_game_state+24
	sbrs r24,0
	rjmp 41f
	ldi r25,60
	sts arcade_game_state+22,r25
	ori r24,2
	sts arcade_game_state+24,r24
41:
	lds r24,arcade_coop
	sbrs r24,0
	rjmp 4f
	sbrc r24,2
	rjmp 4f
	lds r24,arcade_p2_state+13
	sbrs r24,0
	rjmp 4f
	ldi r25,60
	sts arcade_p2_state+11,r25
	ori r24,2
	sts arcade_p2_state+13,r24
4:
	tst r22
	breq .L_sh_commit
	push r22
	mov r24,r28
	call ArcadeRockX
	subi r24,8
	sts arcade_rock_popup+0,r24
	sts arcade_rock_popup+1,r29
	pop r22
	mov r24,r22
	subi r24,lo8(-62)
	sts arcade_rock_popup+2,r24
	clr r29
	mov r24,r22
	rcall ArcadeRockAward
	rjmp .L_sh_commit
.L_sh_anim:
	lds r24,arcade_game_state+23
	sbrc r24,0
	rjmp .L_sh_commit
	ldi r24,0x74
	cpi r25,18
	breq 5f
	ldi r24,0x75
	cpi r25,9
	breq 5f
	ldi r24,0x32
	cpi r25,5
	brne .L_sh_commit
5:
	mov r14,r24
.L_sh_commit:
	mov r24,r28
	mov r22,r29
	mov r20,r17
	mov r18,r15
	/* r16=timer, r14=sprite already set! */
	rcall ArcadeRockSet
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	ret
	.size Shatter,.-Shatter

	.section .text.ArcadeRockStep,"ax",@progbits
	.global ArcadeRockStep
	.type ArcadeRockStep,@function
ArcadeRockStep:
	/* Fast 0-push exit for inactive rocks (flags & 16). */
	push r24
	call ArcadeRockFlags
	pop r25                      /* slot */
	sbrs r24,4
	rjmp 1f
	ret
1:
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	mov r12,r25                  /* slot */
	mov r13,r24                  /* flags */
	mov r24,r12
	call ArcadeRockX
	mov r17,r24                  /* x */
	mov r24,r12
	call ArcadeRockY
	mov r29,r24                  /* y */
	mov r24,r12
	call ArcadeRockHit
	mov r15,r24                  /* hit */
	mov r24,r12
	call ArcadeRockTimer
	mov r16,r24                  /* timer */
	mov r24,r12
	call ArcadeRockSprite
	mov r14,r24                  /* sprite */
	sbrs r13,7
	rjmp .L_rst_check_sup
	rjmp .L_rst_shatter
.L_rst_check_sup:
	/* Supported(x=r17, y=r29) */
	tst r17
	brne 17f
	rjmp .L_rst_supported
17:
	cpi r29,240
	brlo 18f
	rjmp .L_rst_supported
18:
	/* a = Tile(x, y) + 1 = 0x83A1 - ((x-17)>>3)*32 + (y>>3) -> X (preserved by ArcadeReadTile!) */
	mov r24,r17
	subi r24,17
	lsr r24
	lsr r24
	lsr r24
	mov r26,r29
	lsr r26
	lsr r26
	lsr r26
	clr r27
	ldi r18,32
	mul r24,r18
	sub r26,r0
	sbc r27,r1
	clr r1
	subi r26,lo8(-0x83A1)
	sbci r27,hi8(-0x83A1)
	movw r24,r26
	adiw r24,1                   /* a + 1 -> l */
	call ArcadeReadTile
	mov r28,r24                  /* save l (callee-saved, preserved by Cap) */
	movw r24,r26
	subi r24,31
	sbci r25,0                   /* a - 31 -> r */
	call ArcadeReadTile
	cpi r28,0x7F
	breq .L_rst_nocap
	cpi r24,0x7F
	breq .L_rst_nocap
	push r24                     /* save r across Cap(a) and Cap(a-32) (disjoint from a+1, a-31!) */
	push r26
	push r27
	movw r24,r26
	rcall Cap
	pop r25
	pop r24
	subi r24,32
	sbci r25,0
	rcall Cap
	pop r24
.L_rst_nocap:
	/* left = l==12 || (l-5)<5 || (l<4 && (l&1)) */
	cpi r28,12
	breq .L_rst_left_ok
	mov r18,r28
	subi r18,5
	cpi r18,5
	brlo .L_rst_left_ok
	cpi r28,4
	brsh .L_rst_supported
	sbrs r28,0
	rjmp .L_rst_supported
.L_rst_left_ok:
	/* right = (r<=4 && !(r&1)) || (r-8)<5 */
	cpi r24,5
	brsh 2f
	sbrs r24,0
	rjmp .L_rst_unsupported
	rjmp .L_rst_supported
2:
	subi r24,8
	cpi r24,5
	brlo .L_rst_unsupported
.L_rst_supported:
	ldi r24,0xFD
	and r13,r24
	rjmp .L_rst_after_sup
.L_rst_unsupported:
	ldi r24,3
	or r13,r24
	lds r24,arcade_game_state+35
	ori r24,2
	sts arcade_game_state+35,r24
.L_rst_after_sup:
	sbrs r13,0
	rjmp .L_rst_commit
	sbrs r13,1
	rjmp .L_rst_shatter
	sbrc r13,2
	rjmp .L_rst_falling
	ldi r24,4
	or r13,r24
	ldi r16,12
	rjmp .L_rst_commit
.L_rst_falling:
	cpi r16,12
	breq 3f
	cpi r16,6
	brne 4f
3:
	ldi r24,0x1F
	mov r14,r24
	rjmp .L_rst_fall_tick
4:
	cpi r16,9
	breq 5f
	cpi r16,3
	brne 6f
5:
	ldi r24,0x1E
	mov r14,r24
	rjmp .L_rst_fall_tick
6:
	cpi r16,10
	brsh .L_rst_fall_tick
	/* Force upward-moving enemies to turn down (dir=4). */
	ldi r30,lo8(arcade_enemies)
	ldi r31,hi8(arcade_enemies)
	ldi r24,8
	ldi r25,4
7:
	ldd r18,Z+9
	andi r18,7
	brne 8f
	std Z+9,r25
8:
	adiw r30,11
	dec r24
	brne 7b
.L_rst_fall_tick:
	tst r16
	breq .L_rst_crush
	cpi r16,1
	brne 9f
	lds r24,arcade_game_state+17
	ori r24,4                    /* ROCK_SOUND_FALL */
	sts arcade_game_state+17,r24
9:
	dec r16
	rjmp .L_rst_commit
.L_rst_crush:
	/* Inline Crush(x=r17, y=r29) for P1 and (if 2P) P2. */
	clr r28                      /* crushed = 0 */
	lds r24,arcade_coop
	sbrs r24,1
	rcall .L_cr_one_player
	lds r24,arcade_coop
	sbrs r24,0
	rjmp .L_cr_enemies
	sbrc r24,2
	rjmp .L_cr_enemies
	call CoopSwapPlayer
	rcall .L_cr_one_player
	call CoopSwapPlayer
	rjmp .L_cr_enemies
.L_cr_one_player:
	lds r24,arcade_game_state+24
	sbrs r24,0
	rjmp .L_cr_pcheck
	lds r25,arcade_game_state+1
	subi r25,lo8(-8)
	cpi r25,238
	brlo 10f
	ldi r25,238
10:
	sts arcade_game_state+1,r25
	ret
.L_cr_pcheck:
	lds r25,arcade_game_state+0
	sub r25,r17
	brsh 11f
	neg r25
11:
	cpi r25,7
	brsh .L_cr_pret
	lds r25,arcade_game_state+1
	mov r18,r25
	sub r18,r29
	cpi r18,18
	brsh .L_cr_pret
	ori r24,1
	sts arcade_game_state+24,r24
	lds r24,arcade_game_state+17
	ori r24,1                    /* ROCK_SOUND_CRUSH */
	sts arcade_game_state+17,r24
	subi r25,2
	sts arcade_game_state+1,r25
	ldi r28,1
	lds r24,arcade_life+3
	sbrc r24,7
	ret
	ldi r24,0x1C
	sts arcade_game_state+6,r24
.L_cr_pret:
	ret
.L_cr_enemies:
	ldi r30,lo8(arcade_enemies)
	ldi r31,hi8(arcade_enemies)
	ldi r22,8
.L_cr_eloop:
	ld r24,Z
	sbrs r24,7
	rjmp 12f
	ldd r25,Z+4
	subi r25,lo8(-8)
	std Z+4,r25
	rjmp .L_cr_enext
12:
	sbrc r24,5
	rjmp .L_cr_enext
	ldd r18,Z+3                  /* mx */
	ldd r19,Z+4                  /* my */
	ldd r20,Z+8                  /* sprite */
	cpi r20,0x3F
	brlo .L_cr_small
	/* Inflated enemy hit box */
	cp r17,r18
	brsh 13f
	mov r25,r18
	sub r25,r17
	cpi r25,9
	brsh .L_cr_enext
	rjmp 14f
13:
	mov r25,r17
	sub r25,r18
	cpi r25,25
	brsh .L_cr_enext
14:
	mov r25,r19
	sub r25,r29
	cpi r25,12
	brsh .L_cr_enext
	mov r25,r29
	subi r25,lo8(-8)
	std Z+4,r25
	subi r18,lo8(-8)
	std Z+3,r18
	ldi r25,0x22
	sbrc r24,0
	ldi r25,0x26
	std Z+8,r25
	mov r19,r29
	subi r19,lo8(-8)             /* updated my for E_Y -= 2 below! */
	rjmp .L_cr_ehit
.L_cr_small:
	mov r25,r17
	sub r25,r18
	brsh 15f
	neg r25
15:
	cpi r25,12
	brsh .L_cr_enext
	mov r25,r19
	sub r25,r29
	cpi r25,12
	brsh .L_cr_enext
.L_cr_ehit:
	andi r24,0xC3
	ori r24,128
	st Z,r24
	subi r19,2
	std Z+4,r19
	lds r24,arcade_game_state+17
	ori r24,1
	sts arcade_game_state+17,r24
	lds r24,arcade_game_state+23
	ori r24,1
	sts arcade_game_state+23,r24
	ldi r28,1
.L_cr_enext:
	adiw r30,11
	dec r22
	breq 19f
	rjmp .L_cr_eloop
19:
	tst r28
	breq 16f
	ldi r24,255
	mov r15,r24
16:
	subi r29,lo8(-8)
.L_rst_commit:
	clt
	rjmp 20f
.L_rst_shatter:
	set
20:
	mov r24,r12
	mov r22,r29
	mov r20,r13
	mov r18,r15
	brts 21f
	rcall ArcadeRockSet
	rjmp .L_rst_done
21:
	rcall Shatter
.L_rst_done:
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	ret
	.size ArcadeRockStep,.-ArcadeRockStep

	.section .text.ArcadeRocksFrame,"ax",@progbits
	.global ArcadeRocksFrame
	.type ArcadeRocksFrame,@function
ArcadeRocksFrame:
	lds r24,arcade_game_state+27
	andi r24,3
	brne 1f
	ldi r24,1
	rjmp ArcadeRockStep
1:
	cpi r24,1
	brne 2f
	ldi r24,6
	rjmp ArcadeRockStep
2:
	cpi r24,2
	brne 3f
	ldi r24,4
	rcall ArcadeRockStep
	ldi r24,5
	rjmp ArcadeRockStep
3:
	ldi r24,2
	rcall ArcadeRockStep
	ldi r24,3
	rjmp ArcadeRockStep
	.size ArcadeRocksFrame,.-ArcadeRocksFrame
