.include	"sys/ppu.i"

.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"sound.i"
.include	"actor_base.i"

; ----------------------------------------------------------------------
; game_state_reload - reload from a state callout
	.export	game_state_reload
game_state_reload:
	lda	timers_nmi+0
	.if	!.defined(KT)
	beq	:+
	cmp	#10
	bne	:+++ ; if (!KT && timers[0] == 10) {
		lda	ppu_ctlr1_b
		ora	#ppu_ctlr1::objblk_off
		.if	!.defined(V2)
			sta	PPU_CTLR1
			sta	ppu_ctlr1_b
		.endif	; V2
	.endif	; KT
	bne	:+++
	: ; } else if (timers[0] == 0) {
		.if	.defined(CLS)
			lda	apu_sfx_triangle_req_b
			sta	apu_sfx_triangle_req
		.endif	; CLS

		ldx	#(timers_end-timers)-1
		: ; for (timer of timers) {
			lda	timers_b, x
			sta	timers, x
			dex
			bpl	:-
		; }

		lda	game_state_b

	game_state_load:
		sta	game_state

		.if	.defined(CLS)
		cmp	#game_states::course_proc
		bne	:+ ; if (CLS && game_state == course_proc) {
			jmp	course_proc
		; }
		.endif	; CLS
	: ; }

.if	!.defined(KT)
	.if	.defined(V2)
	jsr	actor_ani_b_check
	.endif
	rts
.else
	jmp	actor_ani_b_check
.endif	; KT
