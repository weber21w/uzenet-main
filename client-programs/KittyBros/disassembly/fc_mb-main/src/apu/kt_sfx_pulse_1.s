.include	"sys/apu.i"

.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; kt_apu_sfx_pulse_1_joypad_select - joypad selection sfx
kt_apu_sfx_pulse_1_joypad_select:
	sty	kt_apu_sfx_pulse_1_current
	lda	#24
	sta	kt_apu_sfx_pulse_1_len
	ldx	#channel_vol::duty_500|channel_vol::envelope|8
	ldy	#<~pulse_sweep::enable
	lda	#kt_sound_notes::Gx5
	bne	kt_apu_sfx_pulse_1_joypad_select_common
; ----------------
; kt_apu_sfx_pulse_1_joypad_select_ctd - joypad selection sfx continued
kt_apu_sfx_pulse_1_joypad_select_ctd:
	lda	kt_apu_sfx_pulse_1_len
	cmp	#20
	bne	:+ ; if (len == 32) {
		lda	#kt_sound_notes::B5
	bne	:++
	: cmp	#16
	bne	kt_apu_sfx_pulse_1_joypad_ctd ; } else if (len == 16) {
		lda	#kt_sound_notes::Dx6
	: ; } else kt_apu_sfx_pulse_1_joypad_ctd();
; ----------------
; kt_apu_sfx_pulse_1_joypad_select_common - joypad selection common routine
kt_apu_sfx_pulse_1_joypad_select_common:
	jsr	kt_apu_write_pulse_1
	bne	kt_apu_sfx_pulse_1_joypad_ctd
; ----------------------------------------------------------------------
; kt_apu_sfx_pulse_1_joypad_choice - joypad choice sfx
kt_apu_sfx_pulse_1_joypad_choice:
	sty	kt_apu_sfx_pulse_1_current
	lda	#16
	sta	kt_apu_sfx_pulse_1_len
	ldx	#channel_vol::duty_500|channel_vol::envelope|4
	ldy	#<~pulse_sweep::enable
	lda	#kt_sound_notes::Gx5
	jsr	kt_apu_write_pulse_1
; ----------------
; kt_apu_sfx_pulse_1_joypad_ctd - joypad sfx continued
kt_apu_sfx_pulse_1_joypad_ctd:
	jsr	kt_apu_write_bend_pulse_1
; ----------------
; kt_apu_sfx_pulse_1_finish - finish sound effect
kt_apu_sfx_pulse_1_finish:
	dec	kt_apu_sfx_pulse_1_len
	bne	:+ ; if (--len == 0) {
		lda	#channel_vol::duty_125|channel_vol::constant_vol|channel_vol::silent
		sta	PULSE1_VOL

		lda	#APU_NULL
		sta	kt_apu_sfx_pulse_1_current
	: ; }

	rts
; ----------------------------------------------------------------------
; kt_apu_sfx_pulse_1_play - play pulse 1 sound effects
	.export	kt_apu_sfx_pulse_1_play
kt_apu_sfx_pulse_1_play:
	ldy	kt_apu_sfx_pulse_1_req
	beq	:+ ; if (req != APU_NULL) {
		lda	#1
		sta	kt_apu_pulse_1_silenced

		lsr	kt_apu_sfx_pulse_1_req
		bcs	kt_apu_sfx_pulse_1_joypad_select
		lsr	kt_apu_sfx_pulse_1_req
		bcs	kt_apu_sfx_pulse_1_joypad_choice
		lsr	kt_apu_sfx_pulse_1_req
		bcs	kt_apu_sfx_pulse_1_actor_a
		lsr	kt_apu_sfx_pulse_1_req
		bcs	kt_apu_sfx_pulse_1_actor_b
		lsr	kt_apu_sfx_pulse_1_req
		bcs	kt_apu_sfx_pulse_1_actor_c
		lsr	kt_apu_sfx_pulse_1_req
		bcs	kt_apu_sfx_pulse_1_bent
		lsr	kt_apu_sfx_pulse_1_req
		lsr	kt_apu_sfx_pulse_1_req
		bcs	kt_apu_sfx_pulse_1_ramped_b
	: ; }

	lda	kt_apu_sfx_pulse_1_current
	lsr	a
	bcs	kt_apu_sfx_pulse_1_joypad_select_ctd
	lsr	a
	bcs	kt_apu_sfx_pulse_1_joypad_ctd
	lsr	a
	bcs	kt_apu_sfx_pulse_1_finish
	lsr	a
	bcs	kt_apu_sfx_pulse_1_actor_b_ctd
	lsr	a
	bcs	kt_apu_sfx_pulse_1_actor_c_ctd
	lsr	a
	bcs	kt_apu_sfx_pulse_1_bent_ctd
	lsr	a
	lsr	a
	bcs	kt_apu_sfx_pulse_1_ramped_ctd_b
	rts
; ----------------------------------------------------------------------
kt_apu_sfx_pulse_1_ramped_b:		jmp	kt_apu_sfx_pulse_1_ramped
; ----------------------------------------------------------------------
kt_apu_sfx_pulse_1_ramped_ctd_b:	jmp	kt_apu_sfx_pulse_1_ramped_ctd
; ----------------------------------------------------------------------
; kt_apu_sfx_pulse_1_actor_a - actor sfx A
kt_apu_sfx_pulse_1_actor_a:
	sty	kt_apu_sfx_pulse_1_current
	lda	#48
	sta	kt_apu_sfx_pulse_1_len
	ldx	#channel_vol::duty_500|channel_vol::envelope|10
	ldy	#pulse_sweep::enable|pulse_sweep::period_4hf|pulse_sweep::negate|pulse_sweep::shift_5
	lda	#kt_sound_notes::F4
	jsr	kt_apu_write_pulse_1
	jmp	kt_apu_sfx_pulse_1_finish
; ----------------------------------------------------------------------
; kt_apu_sfx_pulse_1_actor_b - actor sfx B
kt_apu_sfx_pulse_1_actor_b:
	sty	kt_apu_sfx_pulse_1_current
	lda	#48
	sta	kt_apu_sfx_pulse_1_len
	ldx	#channel_vol::duty_500|channel_vol::envelope|8
	ldy	#<~pulse_sweep::enable
	lda	#kt_sound_notes::Dx6
	jsr	kt_apu_write_pulse_1
; ----------------
; kt_apu_sfx_pulse_1_actor_b_ctd - actor sfx B continued
kt_apu_sfx_pulse_1_actor_b_ctd:
	lda	kt_apu_sfx_pulse_1_len
	cmp	#44
	bne	:+ ; if (len == 44) {
		lda	#kt_sound_notes::Gx6
		jsr	kt_apu_write_note_pulse_1
	: ; }

	jmp	kt_apu_sfx_pulse_1_finish
; ----------------------------------------------------------------------
; kt_apu_sfx_pulse_1_actor_c - actor sfx C
kt_apu_sfx_pulse_1_actor_c:
	sty	kt_apu_sfx_pulse_1_current
	lda	#8
	sta	kt_apu_sfx_pulse_1_len
	ldx	#channel_vol::duty_500|channel_vol::envelope|2
	ldy	#pulse_sweep::enable|pulse_sweep::period_5hf|pulse_sweep::negate|pulse_sweep::shift_5
	lda	#kt_sound_notes::E5
	jsr	kt_apu_write_pulse_1
; ----------------
; kt_apu_sfx_pulse_1_actor_c_ctd - actor sfx C continued
kt_apu_sfx_pulse_1_actor_c_ctd:
	jmp	kt_apu_sfx_pulse_1_joypad_ctd
; ----------------------------------------------------------------------
; kt_apu_sfx_pulse_1_bent - pitch bent sfx
kt_apu_sfx_pulse_1_bent:
	sty	kt_apu_sfx_pulse_1_current
	lda	#8
	sta	kt_apu_sfx_pulse_1_len
	ldx	#channel_vol::duty_500|channel_vol::envelope|2
	ldy	#<~pulse_sweep::enable
	lda	#kt_sound_notes::Gx5
	bne	kt_apu_sfx_pulse_1_bent_common
; ----------------
; kt_apu_sfx_pulse_1_bent_ctd - pitch bent sfx continued
kt_apu_sfx_pulse_1_bent_ctd:
	lda	kt_apu_sfx_pulse_1_len
	cmp	#6
	bne	kt_apu_sfx_pulse_1_spec_common ; if () {
	        lda	#kt_sound_notes::B5
        ; } else kt_apu_sfx_pulse_1_fh_common();
; ----------------
; kt_apu_sfx_pulse_1_bent_common - pitch bent sfx common
kt_apu_sfx_pulse_1_bent_common:
	jsr	kt_apu_write_pulse_1
; ----------------
; kt_apu_sfx_pulse_1_spec_common - common special sfx
kt_apu_sfx_pulse_1_spec_common:
	jsr	kt_apu_write_bend_pulse_1
	jmp	kt_apu_sfx_pulse_1_finish
; ----------------------------------------------------------------------
; kt_apu_sfx_pulse_1_ramped - ramped sound effect
kt_apu_sfx_pulse_1_ramped:
	sty	kt_apu_sfx_pulse_1_current
	lda	#6
	sta	kt_apu_sfx_pulse_1_len
	ldx	#channel_vol::duty_500|channel_vol::envelope|2
	ldy	#<~pulse_sweep::enable
	jsr	kt_apu_write_base_pulse_1
	: ; while(kt_apu_sfx_pulse_1_ramp.in(0, 128))) {
		inc	kt_apu_sfx_pulse_1_ramp
		inc	kt_apu_sfx_pulse_1_ramp
		lda	kt_apu_sfx_pulse_1_ramp
		beq	:-
		cmp	#128
		beq	:-
	; }

	lda	kt_apu_sfx_pulse_1_ramp
	and	#KT_SND_NOTE_MASK
	jsr	kt_apu_write_note_pulse_1
; ----------------
; kt_apu_sfx_pulse_1_ramped_ctd - continued ramp sound effect
kt_apu_sfx_pulse_1_ramped_ctd:
	jmp	kt_apu_sfx_pulse_1_spec_common
