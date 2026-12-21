.include	"sys/apu.i"

.include	"math.i"
.include	"mem.i"
.include	"mem_low.i"

.include	"sound.i"

.linecont	+

; ----------------------------------------------------------------------
; apu_sfx_slipice_explode_sweep - slipice exploding sweep values
apu_sfx_slipice_explode_sweep:
	.byte	pulse_sweep::enable|pulse_sweep::shift_3
	.byte	pulse_sweep::enable|pulse_sweep::shift_4
	.byte	pulse_sweep::enable|pulse_sweep::shift_2
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_6
apu_sfx_slipice_explode_sweep_end:
	.assert	((apu_sfx_slipice_explode_sweep_end-apu_sfx_slipice_explode_sweep)=MOD_4+1)\
	,error\
	,"apu_sfx_slipice_explode_sweep mis-sized"
; ----------------
; apu_sfx_slipice_explode - slipice exploding
apu_sfx_slipice_explode:
	sty	apu_sfx_pulse_2_current
	lda	#96
	sta	apu_sfx_pulse_2_len
	lda	#apu_chromatic_scale::Cx8
	sta	apu_pulse_2_freq
; ----------------
; apu_sfx_slipice_explode_ctd - slipice exploding continued
apu_sfx_slipice_explode_ctd:
	lda	apu_sfx_pulse_2_len
	and	#MOD_8
	bne	:++ ; if (!(len % 8)) {
		lda	apu_pulse_2_freq
		and	srand+0
		lsr	a
		lsr	a
		clc
		adc	apu_pulse_2_freq
		bcs	:+ ; if ((freq + (freq&srand)/4) < 256) {
			sta	apu_pulse_2_freq
		: ; }
		
		lda	apu_pulse_2_freq
		rol	a
		rol	a
		rol	a
		sta	PULSE2_TIMER
		rol	a
		and	#MOD_8
		ora	#channel_counter::length_254
		sta	PULSE2_COUNTER
	: ; }

	lda	srand+0
	and	#MOD_4
	lda	apu_sfx_slipice_explode_sweep, y
	sta	PULSE2_SWEEP
	jmp	apu_sfx_pulse_2_vol_write_b
; ----------------------------------------------------------------------
.if	!.defined(PAL_V2)
slipice_DEFEAT_TONE	= apu_chromatic_scale::A4
.else
slipice_DEFEAT_TONE_NTSC	= $FE
slipice_DEFEAT_TONE	= slipice_DEFEAT_TONE_NTSC
.endif
; apu_sfx_slipice_defeat - slipice defeated by player
apu_sfx_slipice_defeat:
	sty	apu_sfx_pulse_2_current
	lda	#40
	sta	apu_sfx_pulse_2_len
	lda	#slipice_DEFEAT_TONE
	sta	apu_pulse_2_freq
	jsr	apu_write_sfx_pulse_2_raw
; ----------------
; apu_sfx_slipice_defeat_ctd - slipice defeated by player continued
apu_sfx_slipice_defeat_ctd:
	ldy	apu_pulse_2_freq
	lda	apu_sfx_pulse_2_len
	and	#MOD_4
	beq	:+
	cmp	#3
	beq	:++
	tya
	jsr	apu_dey_half
	tay
	bne	:++
	: ; if (!(len % 4) || (len != 3 && ((freq / 2) > 0))) {
		tya
		jsr	apu_dey_fourth
		sta	apu_pulse_2_freq
	: ; }
	tya
	clc
	rol	a
	rol	a
	sta	PULSE2_TIMER
	rol	a
	sta	PULSE2_COUNTER
	jmp	apu_sfx_pulse_2_vol_write_b
; ----------------------------------------------------------------------
; apu_sfx_coin - coin collect
apu_sfx_coin:
	sty	apu_sfx_pulse_2_current
	lda	#29
	sta	apu_sfx_pulse_2_len
	lda	#8
	sta	apu_pulse_2_freq
	lda	#sound_notes::B5
	bne	:+
; ----------------
.if	!.defined(PAL_V2)
COIN_VOL_ROLLOFF	= 6
.else
COIN_VOL_ROLLOFF	= 5
.endif	; PAL_V2
; apu_sfx_coin_ctd - coin collect continued
apu_sfx_coin_ctd:
	lda	apu_sfx_pulse_2_len
	cmp	#26
	bne	:++ ; if (len.in(29, 26)) {
		; if (len == 26) {
			lda	#sound_notes::E6
		: ; }
		jsr	apu_write_note_pulse_2
	: ; }

	; if (--freq > 0) {
		ldx	#channel_vol::duty_500|channel_vol::envelope|COIN_VOL_ROLLOFF
	dec	apu_pulse_2_freq
	bne	:+ ; } else {
		lda	#4
		sta	apu_pulse_2_freq
		ldx	#channel_vol::duty_250|channel_vol::envelope|COIN_VOL_ROLLOFF
	: ; }
	jsr	apu_write_sfx_pulse_2_raw
	bne	apu_sfx_pulse_2_tick
; ----------------------------------------------------------------------
; apu_sfx_pipe_coin - coin in pipe
apu_sfx_pipe_coin:
	sty	apu_sfx_pulse_2_current
	lda	#32
	sta	apu_sfx_pulse_2_len
	ldx	#channel_vol::duty_250|channel_vol::envelope|6
	ldy	#pulse_sweep::enable|pulse_sweep::period_4hf|pulse_sweep::negate|pulse_sweep::shift_6
	lda	#sound_notes::F5
	bne	apu_sfx_pulse_2_write
; ----------------------------------------------------------------------
apu_sfx_slipice_explode_b:	jmp	apu_sfx_slipice_explode
apu_sfx_slipice_explode_ctd_b:	jmp	apu_sfx_slipice_explode_ctd
; ----------------
; apu_sfx_pulse_2_play - move on to pulse 2 sound effects
	.export	apu_sfx_pulse_2_play
apu_sfx_pulse_2_play:
	ldy	apu_sfx_pulse_2_req
	lda	apu_sfx_pulse_2_current
	lsr	a
	bcs	apu_sfx_slipice_defeat_ctd
	lsr	apu_sfx_pulse_2_req
	bcs	apu_sfx_slipice_defeat
	lsr	apu_sfx_pulse_2_req
	bcs	apu_sfx_coin
	lsr	a
	bcs	apu_sfx_coin_ctd
	lsr	a
	bcs	apu_sfx_slipice_explode_ctd_b
	lsr	apu_sfx_pulse_2_req
	bcs	apu_sfx_slipice_explode_b
	lsr	apu_sfx_pulse_2_req
	bcs	apu_sfx_pipe_coin
	lsr	a
	bcs	apu_sfx_pulse_2_tick
	lsr	apu_sfx_pulse_2_req
	bcs	apu_sfx_pipe_shellcreeper
	lsr	a
	bcs	apu_sfx_pulse_2_tick
	lsr	apu_sfx_pulse_2_req
	bcs	apu_sfx_pipe_sidestepper
	lsr	a
	bcs	apu_sfx_pulse_2_tick
	lsr	apu_sfx_pulse_2_req
	bcs	apu_sfx_pipe_fighterfly
	lsr	a
	bcs	apu_sfx_pipe_fighterfly_ctd
	lsr	apu_sfx_pulse_2_req
	bcs	apu_sfx_splash
	lsr	a
	bcs	apu_sfx_splash_ctd

apu_sfx_pulse_2_play_rts:
	rts
; ----------------------------------------------------------------------
; apu_sfx_pipe_shellcreeper - shellcreeper in pipe
apu_sfx_pipe_shellcreeper:
	sty	apu_sfx_pulse_2_current
	lda	#24
	sta	apu_sfx_pulse_2_len
	ldx	#channel_vol::duty_250|channel_vol::envelope|4
	ldy	#pulse_sweep::enable|pulse_sweep::shift_6
	lda	#sound_notes::A4
; ----------------
; apu_sfx_pulse_2_write - write and tick
apu_sfx_pulse_2_write:
	jsr	apu_write_pulse_2
; ----------------
; apu_sfx_pulse_2_tick - tick the sound effect
apu_sfx_pulse_2_tick:
	dec	apu_sfx_pulse_2_len
	bne	apu_sfx_pulse_2_play_rts ; if (--len == 0) {
		lda	#APU_NULL
		sta	apu_sfx_pulse_2_current
		lda	#channel_vol::duty_125|channel_vol::constant_vol|channel_vol::silent
		sta	PULSE2_VOL
		rts
	; }
; ----------------------------------------------------------------------
.if	!.defined(CLS)
SFX_PIPE_sidestepper_NOTE	= sound_notes::E3
.else
SFX_PIPE_sidestepper_NOTE	= sound_notes::Dx3
.endif	; CLS
; apu_sfx_pipe_sidestepper - sidestepper in pipe
apu_sfx_pipe_sidestepper:
	sty	apu_sfx_pulse_2_current
	lda	#20
	sta	apu_sfx_pulse_2_len
	ldx	#channel_vol::duty_500|channel_vol::counter_halt|channel_vol::envelope|channel_vol::silent
	ldy	#pulse_sweep::enable|pulse_sweep::period_2hf|pulse_sweep::negate|pulse_sweep::shift_5
	lda	#SFX_PIPE_sidestepper_NOTE
	bne	apu_sfx_pulse_2_write
; ----------------------------------------------------------------------
; apu_sfx_pipe_fighterfly - fighterfly in pipe
apu_sfx_pipe_fighterfly:
	sty	apu_sfx_pulse_2_current
	lda	#42
	sta	apu_sfx_pulse_2_len
	bne	apu_sfx_pipe_fighterfly_write_a
; ----------------
; apu_sfx_pipe_fighterfly_ctd - fighterfly in pipe continued
apu_sfx_pipe_fighterfly_ctd:
	dec	apu_pulse_2_freq
	bne	apu_sfx_pipe_fighterfly_write_b
; ----------------
; apu_sfx_pipe_fighterfly_write - write fighterfly in pipe value
apu_sfx_pipe_fighterfly_write_a:
	lda	#sound_notes::C6
	jsr	apu_write_note_pulse_2
	lda	#<(apu_sfx_pipe_fighterfly_sweep_end-apu_sfx_pipe_fighterfly_sweep)
	sta	apu_pulse_2_freq
;-----------------
; apu_sfx_pipe_fighterfly_write_vol - write fighterfly in pipe value
apu_sfx_pipe_fighterfly_write_b:
	ldy	apu_pulse_2_freq
	lda	apu_sfx_pipe_fighterfly_sweep-1, y
	tay
	ldx	#channel_vol::duty_500|channel_vol::envelope|8
	stx	PULSE2_VOL
	jsr	apu_write_base_pulse_2
	bne	apu_sfx_pulse_2_tick
; ----------------------------------------------------------------------
; apu_sfx_splash - water splash
apu_sfx_splash:
	sty	apu_sfx_pulse_2_current
	lda	#28
	sta	apu_sfx_pulse_2_len
	lda	#sound_notes::C4
	ldx	#channel_vol::duty_500|channel_vol::constant_vol|5
	ldy	#pulse_sweep::enable|pulse_sweep::period_2hf|pulse_sweep::shift_5
	jsr	apu_write_pulse_2
; ----------------
; apu_sfx_splash_ctd - water splash continued
apu_sfx_splash_ctd:
	lda	apu_sfx_pulse_2_len
	cmp	#23
	bcc	:+
	bne	apu_sfx_pulse_2_tick ; if (len <= 23) {
		; if (len == 23) {
			lda	#sound_notes::G4
			jsr	apu_write_note_pulse_2
		: ; }

		; if (len >= 14) {
			ldy	#channel_vol::duty_500|channel_vol::constant_vol|7
		lda	apu_sfx_pulse_2_len
		cmp	#14
		bcs	apu_sfx_pulse_1_write_b ; } else {
		apu_sfx_pulse_2_vol_write:
			lsr	a
			ora	#channel_vol::duty_500|channel_vol::constant_vol
			tay
		; }

	apu_sfx_pulse_1_write_b:
		sty	PULSE2_VOL
		jmp	apu_sfx_pulse_2_tick
	; }
; ----------------------------------------------------------------------
; apu_sfx_pulse_2_vol_write_b - secondary length based volume effect
apu_sfx_pulse_2_vol_write_b:
	ldy	#channel_vol::duty_500|channel_vol::constant_vol|10
	lda	apu_sfx_pulse_2_len
	cmp	#20 ; if (len >= 20) {
		bcs	apu_sfx_pulse_1_write_b
	; } else {
		bcc	apu_sfx_pulse_2_vol_write
	; }
