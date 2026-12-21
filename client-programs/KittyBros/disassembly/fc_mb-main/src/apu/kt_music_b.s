.include	"sys/cpu.i"

.include	"mem.i"
.include	"sound.i"

.segment	"PRG_SOUND_B_A_CODE"

; kt_apu_music_b - secondary music library
	.export	kt_apu_music_b
kt_apu_music_b:
	.addr	0+KT_APU_MUSIC_OFFSET_B_A
	sta	kt_apu_note_len_offset
	lda	1+KT_APU_MUSIC_OFFSET_B_A, y
	sta	kt_apu_track
	lda	2+KT_APU_MUSIC_OFFSET_B_A, y
	sta	kt_apu_track+1
	lda	3+KT_APU_MUSIC_OFFSET_B_A, y
	sta	kt_apu_triangle_offset
	lda	4+KT_APU_MUSIC_OFFSET_B_A, y
	sta	kt_apu_pulse_1_offset
	lda	5+KT_APU_MUSIC_OFFSET_B_A, y
	sta	kt_apu_noise_offset
	sta	kt_apu_noise_offset_b
	lda	6+KT_APU_MUSIC_OFFSET_B_A, y
	sta	kt_apu_wave_offset
	lda	7+KT_APU_MUSIC_OFFSET_B_A, y
	sta	kt_apu_pulse_2_env_offset
	lda	8+KT_APU_MUSIC_OFFSET_B_A, y
	sta	kt_apu_pulse_1_env_offset
	jmp	kt_apu_music_base_selected

	lda	0+KT_APU_MUSIC_OFFSET_B_B, y
	sta	kt_apu_note_len_offset
	lda	1+KT_APU_MUSIC_OFFSET_B_B, y
	sta	kt_apu_track
	lda	2+KT_APU_MUSIC_OFFSET_B_B, y
	sta	kt_apu_track+1
	lda	3+KT_APU_MUSIC_OFFSET_B_B, y
	sta	kt_apu_triangle_offset
	lda	4+KT_APU_MUSIC_OFFSET_B_B, y
	sta	kt_apu_pulse_1_offset
	lda	5+KT_APU_MUSIC_OFFSET_B_B, y
	sta	kt_apu_noise_offset
	sta	kt_apu_noise_offset_b
	lda	6+KT_APU_MUSIC_OFFSET_B_B, y
	sta	kt_apu_wave_offset
	lda	7+KT_APU_MUSIC_OFFSET_B_B, y
	sta	kt_apu_pulse_2_env_offset
	.byte	CPU_OPCODE_LDA_AY
	.byte	<(8+KT_APU_MUSIC_OFFSET_B_B)
