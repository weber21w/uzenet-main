.include	"sys/apu.i"
.include	"sys/fds.i"

.include	"mem.i"
.include	"mem_low.i"
.include	"sound.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
kt_apu_music_wave_b:	jmp	kt_apu_music_wave
; ----------------
; kt_apu_music_noise - noise music track
        .export kt_apu_music_noise
kt_apu_music_noise:
	lda	kt_apu_noise_offset
	beq	kt_apu_music_wave_b ; if (offset > 0) {
		dec	kt_apu_noise_note_len
		beq	:++
		bne	:++++++ ; if (--note_len == 0) {
			: ; while (note == len) {
				; if (got_len) {
					jsr	kt_apu_note_length_load
					sta	kt_apu_noise_note_len_b
				: ; }
		
				ldy	kt_apu_noise_offset
				inc	kt_apu_noise_offset
				lda	(kt_apu_track), y
				bmi	:--
				bne	:+ ; if (*track == 0) {
					lda	kt_apu_noise_offset_b
					sta	kt_apu_noise_offset
					bne	:-
				; }
			: ; }
			tay
			lda	kt_apu_sfx_noise_current
			bne	:++ ; if (sfx_current == APU_NULL) {
				tya
				asl	a
				asl	a
				bcs	:+ ; if (!(sfx_current & KT_SND_NOISE_ENV_SWAP)) {
					lda	#0
					sta	kt_apu_music_noise_env_ctl
		
					lda	kt_apu_music_noise_data-2, y
					sta	NOISE_VOL
					lda	kt_apu_music_noise_data-1, y
					sta	NOISE_PERIOD
					lda	kt_apu_music_noise_data, y
					sta	NOISE_COUNTER
					bne	:++
				: ; } else {
					sta	kt_apu_music_noise_env_swap
		
					lda	#16
					sta	kt_apu_music_noise_env_ctl
		
					lda	#SND_NOISE_SHORT_COUNT
					sta	NOISE_COUNTER
				; }
			: ; }
		
			lda	kt_apu_noise_note_len_b
			sta	kt_apu_noise_note_len
		: ; }
	
		ldy	kt_apu_sfx_noise_current
		bne	:+++
		ldy	kt_apu_music_noise_env_ctl
		beq	:+++
		dec	kt_apu_music_noise_env_ctl
		beq	:+++ ; if (sfx_current == APU_NULL) {
			lda	kt_apu_music_noise_env_swap
			bne	:+ ; if (!swap) {
				lda	kt_apu_music_noise_envs_a, y
			bne	:++
			: ; } else {
				lda	kt_apu_music_noise_envs_b, y
			: ; }
			tax
			.repeat	BITS_IN_NIBBLE
			lsr	a
			.endrep
			ora	#channel_vol::constant_vol
			sta	NOISE_VOL
			txa
			and	#noise_period::mask
			sta	NOISE_PERIOD
		; }
	: ; }
