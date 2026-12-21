.include	"sys/apu.i"

.include	"math.i"
.include	"mem.i"
.include	"mem_low.i"

.include	"sound.i"

; ----------------------------------------------------------------------
.if	!.defined(PAL_V2)
TIMER_TONE	= apu_chromatic_scale::C7-1
.else
TIMER_TONE_NTSC	= $34
TIMER_TONE	= TIMER_TONE_NTSC
.endif
; apu_sfx_timer - timer tick
apu_sfx_timer:
	lda	#8
	sta	apu_sfx_timer_len
	lda	#8
	sta	TRIANGLE_VOL
	lda	#TIMER_TONE
	sta	TRIANGLE_TIMER
	lda	#channel_counter::length_254
	sta	TRIANGLE_COUNTER
; ----------------
; apu_sfx_timer_ctd - timer tick continued
apu_sfx_timer_ctd:
	dec	apu_sfx_timer_len
	jmp	apu_music_play
; ----------------------------------------------------------------------
; apu_sfx_triangle_play - move on to triangle sound effects
	.export	apu_sfx_triangle_play
apu_sfx_triangle_play:
	lda	apu_triangle_offset
	bne	apu_music_play ; if (apu_triangle_offset == 0) {
		lda	apu_sfx_triangle_req
		lsr	a
		lsr	a
		ldx	apu_sfx_timer_len
		bne	apu_sfx_timer_ctd
		lsr	a
		bcs	apu_sfx_timer
		lsr	a
		bcs	apu_sfx_fireball
		ldx	apu_sfx_fireball_len
		bne	apu_sfx_fireball_ctd
		jmp	apu_music_play
	; }
; ----------------------------------------------------------------------
.if	!.defined(PAL_V2)
FIREBALL_TONE	= apu_chromatic_scale::A4
.else
FIREBALL_TONE_NTSC	= $FE
FIREBALL_TONE	= FIREBALL_TONE_NTSC
.endif
; apu_sfx_fireball - start fireball sound
apu_sfx_fireball:
	lda	#14
	sta	apu_sfx_fireball_len
	lda	#FIREBALL_TONE
	sta	apu_sfx_fire_freq
	lda	#8
	sta	TRIANGLE_VOL
	bne	apu_sfx_fireball_freq
; ----------------
; apu_sfx_fireball_ctd - continue fireball sound
apu_sfx_fireball_ctd:
	dec	apu_sfx_fireball_len
	lda	apu_sfx_fireball_len
	cmp	#8
	bcs	:+ ; if (--apu_sfx_fireball_len < 8) {
		ldy	apu_sfx_fire_freq
		jsr	apu_dey_32nd
		sta	apu_sfx_fire_freq
		lda	apu_sfx_fireball_len
		and	#MOD_4
		beq	:++
	: ; }
; ----------------
; apu_sfx_fireball_freq - use RNG to determine fireball frequency
apu_sfx_fireball_freq:
	lda	srand+0
	lsr	a
	bcc	:+ ; if ((srand[0] % 2)) {
		lda	apu_sfx_fire_freq
		clc
		rol	a
		sta	TRIANGLE_TIMER
		bne	:++
	: ; } else {
		lda	apu_sfx_fire_freq
		rol	a
		rol	a
		sta	TRIANGLE_TIMER
	: ; }
	rol	a
	and	#MOD_4
	sta	TRIANGLE_COUNTER
; ----------------------------------------------------------------------
; apu_music_play - move on to music tracks
	.export	apu_music_play
apu_music_play:
	lda	apu_music_base_req
	bne	apu_bitfield_decode
	lda	apu_header_loaded
	bne	apu_music_pulse_1
	jmp	apu_sfx_pulse_2_play
; ----------------------------------------------------------------------
	.include	"./bitfield_decode.s"
	.include	"./header_load.s"
	.include	"./pulse_1.s"
	.include	"./pulse_2.s"
; ----------------------------------------------------------------------
