.include	"sys/apu.i"

.include	"math.i"
.include	"mem.i"
.include	"mem_low.i"

.include	"sound.i"

.linecont	+

; ----------------------------------------------------------------------
; apu_sfx_enemy_kick_sweep - sweep values for enemy kick sfx
apu_sfx_enemy_kick_sweep:
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_4
	.byte	pulse_sweep::enable|pulse_sweep::shift_4
	.byte	pulse_sweep::enable|pulse_sweep::shift_3
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_5
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_5
	.byte	pulse_sweep::enable|pulse_sweep::shift_3
apu_sfx_enemy_kick_sweep_end:
; ----------------
; apu_sfx_enemy_bump_sweep - sweep values for enemy bump sfx
apu_sfx_enemy_bump_sweep:
	.byte	pulse_sweep::enable|pulse_sweep::shift_3
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_3
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_4
	.byte	pulse_sweep::enable|pulse_sweep::shift_3
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_3
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_4
apu_sfx_enemy_bump_sweep_end:
	.assert	((apu_sfx_enemy_bump_sweep_end-apu_sfx_enemy_bump_sweep)=(apu_sfx_enemy_kick_sweep_end-apu_sfx_enemy_kick_sweep))\
	,error\
	,"apu_sfx_enemy_bump_sweep mis-sized"
; ----------------------------------
; apu_sfx_player_death_sweep_tbl - sweep values for player death sfx
apu_sfx_player_death_sweep_tbl:
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_2
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_2
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_3
	.byte	pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_3
apu_sfx_player_death_sweep_tbl_end:
; ----------------
.if	!.defined(PAL_V2)
PLAYER_DEATH_TONE	= apu_chromatic_scale::A4
PLAYER_DEATH_CTD_TONE	= apu_chromatic_scale::C7
.else
PLAYER_DEATH_TONE_NTSC	= $FE
PLAYER_DEATH_CTD_TONE_NTSC = $35
PLAYER_DEATH_TONE	= PLAYER_DEATH_TONE_NTSC
PLAYER_DEATH_CTD_TONE	= PLAYER_DEATH_CTD_TONE_NTSC
.endif
; apu_sfx_player_death - player dying
apu_sfx_player_death:
	sty	apu_sfx_pulse_1_current
	lda	#133
	sta	apu_sfx_pulse_1_len
	lda	#PLAYER_DEATH_TONE
	sta	apu_pulse_1_freq
	ldx	#channel_vol::duty_500|channel_vol::envelope|4
	ldy	#pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_2
	lda	#sound_notes::A4
	jsr	apu_write_pulse_1
; ----------------
; apu_sfx_player_death_ctd - player dying continued
apu_sfx_player_death_ctd:
	dec	apu_sfx_pulse_1_len
	lda	apu_sfx_pulse_1_len
	bne	:+ ; if (--len == 0) {
		jmp	apu_sfx_pulse_1_silence
	: ; } else {
		cmp	#64
		beq	:++
		bcc	:+++
		cmp	#120
		bcc	:+
		lsr	a
		bcs	:+++++++ ; if (len >= 120 && !(len % 2)) {
			lda	apu_pulse_1_freq
			tay
			jsr	apu_dey_fourth
			sta	apu_pulse_1_freq
			sta	PULSE1_TIMER
		bne	:+++++++
		: ; } else if (len > 64 && len < 120) {
			jsr	apu_pulse_1_silence
		bne	:++++++
		: lda	#PLAYER_DEATH_CTD_TONE
		sta	apu_pulse_1_freq
		bne	:+++
		: ; } else {
			; if (len >= 24) {
				ldx	#channel_vol::duty_500|channel_vol::constant_vol|12
			cmp	#24
			bcs	:+ ; } else {
				lsr	a
				ora	#channel_vol::duty_500|channel_vol::constant_vol
				tax
			: ; }
			
			dec	apu_sfx_player_death_sweep
			bne	:++
			: ; if (len == 64 || --sweep == 0) {
				lda	#(apu_sfx_player_death_sweep_tbl_end-apu_sfx_player_death_sweep_tbl)
				sta	apu_sfx_player_death_sweep
				lda	apu_pulse_1_freq
				lsr	a
				lsr	a
				lsr	a
				lsr	a
				sec
				adc	apu_pulse_1_freq
				sta	apu_pulse_1_freq
				asl	a
				asl	a
				sta	PULSE1_TIMER
				lda	apu_pulse_1_freq
				rol	a
				rol	a
				rol	a
				and	#MOD_4
				sta	PULSE1_COUNTER
			: ; }
			
			ldy	apu_sfx_player_death_sweep
			lda	apu_sfx_player_death_sweep_tbl-1, y
			tay
			jsr	apu_write_base_pulse_1
		: ; }
		
		jmp	apu_music_play
	; }
; ----------------------------------------------------------------------
; apu_sfx_pow - pow block hit
apu_sfx_pow:
	sty	apu_sfx_pulse_1_current
	lda	#20
	sta	apu_sfx_pulse_1_len
	ldx	#channel_vol::duty_500|channel_vol::envelope|5
	ldy	#pulse_sweep::enable|pulse_sweep::shift_5
	lda	#sound_notes::C3
	jsr	apu_write_pulse_1
; ----------------
; apu_sfx_pow_ctd - pow block hit continued
apu_sfx_pow_ctd:
	lda	apu_sfx_pulse_1_len
	cmp	#13
	bne	:+ ; if (len == 13) {
		lda	#sound_notes::C3
		jsr	apu_write_note_pulse_1
	: ; }
	
	jmp	apu_sfx_pulse_1_tick
; ----------------------------------------------------------------------
; apu_sfx_enemies_dead - all enemies dead
apu_sfx_enemies_dead:
	ldx	#110
	lda	#sound_notes::G5
	jsr	apu_write_sfx_pulse_1
	bne	apu_sfx_enemy_death_kick_common
; ----------------
; apu_sfx_enemies_dead_ctd - all enemies dead continued
apu_sfx_enemies_dead_ctd:
	lda	apu_sfx_pulse_1_len
	cmp	#80
	bcs	apu_sfx_enemy_kick_ctd
	cmp	#70
	bcs	apu_sfx_enemy_bump_ctd
	cmp	#55
	bcs	apu_sfx_enemy_kick_ctd
	bcc	apu_sfx_enemy_bump_ctd
; ----------------
; apu_sfx_enemy_kick - kick an enemy
apu_sfx_enemy_kick:
	ldx	#30
	lda	#sound_notes::C5
	jsr	apu_write_sfx_pulse_1
; ----------------
; apu_sfx_enemy_death_kick_common - common for all enemies dead and kick
apu_sfx_enemy_death_kick_common:
	lda	#(apu_sfx_enemy_kick_sweep_end-apu_sfx_enemy_kick_sweep)
	sta	apu_pulse_1_freq
; ----------------
; apu_sfx_enemy_kick_ctd - kick an enemy continued
apu_sfx_enemy_kick_ctd:
	ldx	apu_pulse_1_freq
	ldy	apu_sfx_enemy_kick_sweep-1, x
	bne	apu_sfx_enemy_kick_bump_ctd
; ----------------
; apu_sfx_enemy bump - bump an enemy
apu_sfx_enemy_bump:
	ldx	#16
	lda	#sound_notes::E4
	jsr	apu_write_sfx_pulse_1
	lda	#(apu_sfx_enemy_bump_sweep_end-apu_sfx_enemy_bump_sweep)
	sta	apu_pulse_1_freq
; ----------------
; apu_sfx_enemy_bump_ctd - bump an enemy continued
apu_sfx_enemy_bump_ctd:
	ldx	apu_pulse_1_freq
	ldy	apu_sfx_enemy_bump_sweep-1, x
; ----------------
; apu_sfx_enemy_kick_bump_ctd - kick/bump common
apu_sfx_enemy_kick_bump_ctd:
	dec	apu_pulse_1_freq
	bne	:+ ; if (--apu_pulse_1_freq) {
		lda	#(apu_sfx_enemy_kick_sweep_end-apu_sfx_enemy_kick_sweep)
		sta	apu_pulse_1_freq
	: ; }
	
	ldx	#154
	lda	apu_sfx_pulse_1_len
	cmp	#10
	bcs	apu_sfx_pulse_1_write
	bcc	apu_sfx_pulse_1_vol_write
; ----------------------------------------------------------------------
apu_sfx_player_die_b:		jmp	apu_sfx_player_death
apu_sfx_player_die_ctd_b:	jmp	apu_sfx_player_death_ctd
apu_sfx_pow_b:			jmp	apu_sfx_pow
; ----------------
; apu_sfx_pulse_1_play - start with pulse 1-based sound effects
	.export	apu_sfx_pulse_1_play
apu_sfx_pulse_1_play:
	lda	apu_pulse_1_offset
	bne	:+ ; if (apu_pulse_1_offset == 0) {
		ldy	apu_sfx_pulse_1_req
		lda	apu_sfx_pulse_1_current
		lsr	a
		bcs	apu_sfx_player_die_ctd_b
		lsr	apu_sfx_pulse_1_req
		bcs	apu_sfx_player_die_b
		lsr	a
		bcs	apu_sfx_pow_ctd
		lsr	apu_sfx_pulse_1_req
		bcs	apu_sfx_pow_b
		lsr	a
		bcs	apu_sfx_enemies_dead_ctd
		lsr	apu_sfx_pulse_1_req
		bcs	apu_sfx_enemies_dead
		lsr	apu_sfx_pulse_1_req
		bcs	apu_sfx_enemy_kick
		lsr	a
		bcs	apu_sfx_enemy_kick_ctd
		lsr	a
		bcs	apu_sfx_enemy_bump_ctd
		lsr	apu_sfx_pulse_1_req
		bcs	apu_sfx_enemy_bump
		lsr	a
		bcs	apu_sfx_jump_ctd
		lsr	apu_sfx_pulse_1_req
		bcs	apu_sfx_jump
		lsr	a
		bcs	apu_sfx_skid_ctd
		lsr	apu_sfx_pulse_1_req
		bcs	apu_sfx_skid
		lsr	a
		bcs	apu_sfx_step_ctd
		lsr	apu_sfx_pulse_1_req
		bcs	apu_sfx_step
	: ; }

apu_sfx_triangle_play_b:
	jmp	apu_sfx_triangle_play
; ----------------------------------------------------------------------
.if	!.defined(CLS)
SFX_JUMP_NOTE	= sound_notes::E3
.else
SFX_JUMP_NOTE	= sound_notes::Dx3
.endif	; CLS
; apu_sfx_jump - jumping
apu_sfx_jump:
	ldx	#17
	lda	#SFX_JUMP_NOTE
	jsr	apu_write_sfx_pulse_1
; ----------------
; apu_sfx_jump_ctd - jumping continued
apu_sfx_jump_ctd:
	; if (apu_sfx_pulse_1_len >= 8) {
		lda	apu_sfx_pulse_1_len
	ldy	#$8C
	cmp	#8
	bcc	:+ ; } else {
		lda	#8
	: ; }
; ----------------
; apu_sfx_pulse_1_vol_write - write with constant volume
apu_sfx_pulse_1_vol_write:
	ora	#channel_vol::duty_500|channel_vol::constant_vol
	tax
; ----------------
; apu_sfx_pulse_1_write - write and tick
apu_sfx_pulse_1_write:
	jsr	apu_write_base_pulse_1
; ----------------
; apu_sfx_pulse_1_tick - tick the sound effect
apu_sfx_pulse_1_tick:
	dec	apu_sfx_pulse_1_len
	bne	apu_sfx_triangle_play_b ; if (--len == 0) {
	; apu_sfx_pulse_1_silence - quiet pulse 1
	apu_sfx_pulse_1_silence:
		jsr	apu_pulse_1_silence
		lda	#APU_NULL
		sta	apu_sfx_pulse_1_current
		beq	apu_sfx_triangle_play_b
	; }
; ----------------
	.assert	(APU_NULL=0)\
	,error\
	,"APU_NULL 0 assumed"
; ----------------------------------------------------------------------
; apu_sfx_skid - skidding
apu_sfx_skid:
	ldx	#9
	lda	#sound_notes::C6
	jsr	apu_write_sfx_pulse_1
; ----------------
; apu_sfx_skid_ctd - skidding continued
apu_sfx_skid_ctd:
	ldy	#pulse_sweep::enable|pulse_sweep::shift_4
	lda	apu_sfx_pulse_1_len
	cmp	#4 ; if (len == 4) {
		beq	apu_sfx_pulse_1_silence
	cmp	#8 ; } else if (len >= 8) {
		bcs	apu_sfx_pulse_1_vol_write
	; } else {
		ldy	#pulse_sweep::enable|pulse_sweep::negate|pulse_sweep::shift_3
		bne	apu_sfx_pulse_1_vol_write
	; }
; ----------------------------------------------------------------------
; apu_sfx_step - stepping
apu_sfx_step:
	sty	apu_sfx_pulse_1_current
	lda	#5
	sta	apu_sfx_pulse_1_len
	inc	apu_sfx_step_counter
	lda	apu_sfx_step_counter
	and	#MOD_8
	tay
	lda	apu_sfx_step_notes, y
	jsr	apu_write_note_pulse_1
; ----------------
; apu_sfx_step_ctd - stepping continued
apu_sfx_step_ctd:
	lda	apu_sfx_pulse_1_len
	ldy	#<~pulse_sweep::enable
	ldx	#channel_vol::duty_500|channel_vol::constant_vol|channel_vol::silent
	cmp	#4 ; if (len >= 4) {
		bcs	apu_sfx_pulse_1_vol_write
	; } else {
		lda	#sound_notes::C6
		bcc	apu_sfx_pulse_1_write
	; }
; ----------------
; apu_sfx_step_notes - notes for step sfx
apu_sfx_step_notes:
	.byte	sound_notes::G4
	.byte	sound_notes::E4
	.byte	sound_notes::G4
	.byte	sound_notes::E4
	.byte	sound_notes::G4
	.byte	sound_notes::E4
	.byte	sound_notes::C4
	.byte	sound_notes::E4
apu_sfx_step_notes_end:
	.assert	((apu_sfx_step_notes_end-apu_sfx_step_notes)=MOD_8+1)\
	,error\
	,"apu_sfx_step_notes mis-sized"
