.include	"sys/cpu.i"
.include	"sys/apu.i"

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
	.export	kt_apu_music_pitch_shifts
kt_apu_music_pitch_shifts:
	.byte	(2*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(7*WORD_SIZE)
	.byte	(7*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(12*WORD_SIZE)
	.byte	(9*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(7*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(0*WORD_SIZE)
	.byte	(4*WORD_SIZE)

	.export	kt_apu_music_noise_envs_a
kt_apu_music_noise_envs_a:
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::C10<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(13<<BITS_IN_NIBBLE)|(noise_period::C9<<0)

	.export	kt_apu_music_noise_envs_b
kt_apu_music_noise_envs_b:
	.byte	(15<<BITS_IN_NIBBLE)|(noise_period::D9<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(0<<BITS_IN_NIBBLE)|(noise_period::D8<<0)
	.byte	(4<<BITS_IN_NIBBLE)|(noise_period::F9<<0)
	.byte	(6<<BITS_IN_NIBBLE)|(noise_period::A9<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(noise_period::E8<<0)
	.byte	(4<<BITS_IN_NIBBLE)|(noise_period::G8<<0)
	.byte	(6<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(noise_period::D9<<0)
	.byte	(10<<BITS_IN_NIBBLE)|(noise_period::F9<<0)
	.byte	(12<<BITS_IN_NIBBLE)|(noise_period::A9<<0)
	.byte	(4<<BITS_IN_NIBBLE)|(noise_period::E8<<0)
	.byte	(6<<BITS_IN_NIBBLE)|(noise_period::G8<<0)
	.byte	(8<<BITS_IN_NIBBLE)|(noise_period::B8<<0)
	.byte	(10<<BITS_IN_NIBBLE)|(noise_period::D9<<0)
	.byte	(12<<BITS_IN_NIBBLE)|(noise_period::F9<<0)
	.byte	(14<<BITS_IN_NIBBLE)|(noise_period::A9<<0)
