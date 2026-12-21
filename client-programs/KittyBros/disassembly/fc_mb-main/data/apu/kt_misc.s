.include	"sys/apu.i"

.segment	"PR_SIDEA_CODE"

	.export kt_apu_pulse_envelope
	.export	kt_apu_pulse_envelope_a
	.export	kt_apu_pulse_envelope_b
	.export	kt_apu_pulse_envelope_c
	.export	kt_apu_pulse_envelope_d
	.export	kt_apu_pulse_envelope_e
	.export	kt_apu_pulse_envelope_f
	.export	kt_apu_pulse_envelope_g
	.export	kt_apu_pulse_envelope_h
	.export	kt_apu_pulse_envelope_i
	.export	kt_apu_pulse_envelope_j
	.export	kt_apu_pulse_envelope_k
kt_apu_pulse_envelope:
kt_apu_pulse_envelope_a:
	.byte	channel_vol::duty_500|channel_vol::constant_vol|6
	.byte	channel_vol::duty_500|channel_vol::constant_vol|6
	.byte	channel_vol::duty_500|channel_vol::constant_vol|6
	.byte	channel_vol::duty_500|channel_vol::constant_vol|6
	.byte	channel_vol::duty_500|channel_vol::constant_vol|6
	.byte	channel_vol::duty_500|channel_vol::constant_vol|8
	.byte	channel_vol::duty_500|channel_vol::constant_vol|10
	.byte	channel_vol::duty_500|channel_vol::constant_vol|12

kt_apu_pulse_envelope_b:
	.byte	channel_vol::duty_250|channel_vol::constant_vol|6
	.byte	channel_vol::duty_250|channel_vol::constant_vol|6
	.byte	channel_vol::duty_250|channel_vol::constant_vol|6
	.byte	channel_vol::duty_250|channel_vol::constant_vol|6
	.byte	channel_vol::duty_250|channel_vol::constant_vol|6
	.byte	channel_vol::duty_250|channel_vol::constant_vol|8
	.byte	channel_vol::duty_250|channel_vol::constant_vol|10
	.byte	channel_vol::duty_250|channel_vol::constant_vol|12

kt_apu_pulse_envelope_c:
	.byte	channel_vol::duty_500|channel_vol::constant_vol|2
	.byte	channel_vol::duty_500|channel_vol::constant_vol|2
	.byte	channel_vol::duty_500|channel_vol::constant_vol|2
	.byte	channel_vol::duty_500|channel_vol::constant_vol|2
	.byte	channel_vol::duty_500|channel_vol::constant_vol|4
	.byte	channel_vol::duty_500|channel_vol::constant_vol|8
	.byte	channel_vol::duty_500|channel_vol::constant_vol|10
	.byte	channel_vol::duty_500|channel_vol::constant_vol|12

kt_apu_pulse_envelope_d:
	.byte	channel_vol::duty_500|channel_vol::constant_vol|4
	.byte	channel_vol::duty_500|channel_vol::constant_vol|4
	.byte	channel_vol::duty_500|channel_vol::constant_vol|4
	.byte	channel_vol::duty_500|channel_vol::constant_vol|4
	.byte	channel_vol::duty_500|channel_vol::constant_vol|4
	.byte	channel_vol::duty_500|channel_vol::constant_vol|6
	.byte	channel_vol::duty_500|channel_vol::constant_vol|8
	.byte	channel_vol::duty_500|channel_vol::constant_vol|10

kt_apu_pulse_envelope_e:
	.byte	channel_vol::duty_500|channel_vol::constant_vol|0
	.byte	channel_vol::duty_500|channel_vol::constant_vol|2
	.byte	channel_vol::duty_500|channel_vol::constant_vol|2
	.byte	channel_vol::duty_500|channel_vol::constant_vol|4
	.byte	channel_vol::duty_500|channel_vol::constant_vol|6
	.byte	channel_vol::duty_500|channel_vol::constant_vol|8
	.byte	channel_vol::duty_500|channel_vol::constant_vol|10
	.byte	channel_vol::duty_500|channel_vol::constant_vol|12

kt_apu_pulse_envelope_f:
	.byte	channel_vol::duty_250|channel_vol::constant_vol|0
	.byte	channel_vol::duty_250|channel_vol::constant_vol|2
	.byte	channel_vol::duty_250|channel_vol::constant_vol|2
	.byte	channel_vol::duty_250|channel_vol::constant_vol|4
	.byte	channel_vol::duty_250|channel_vol::constant_vol|6
	.byte	channel_vol::duty_250|channel_vol::constant_vol|8
	.byte	channel_vol::duty_250|channel_vol::constant_vol|10
	.byte	channel_vol::duty_250|channel_vol::constant_vol|12

kt_apu_pulse_envelope_g:
	.byte	channel_vol::duty_125|channel_vol::constant_vol|0
	.byte	channel_vol::duty_125|channel_vol::constant_vol|2
	.byte	channel_vol::duty_125|channel_vol::constant_vol|2
	.byte	channel_vol::duty_125|channel_vol::constant_vol|4
	.byte	channel_vol::duty_125|channel_vol::constant_vol|6
	.byte	channel_vol::duty_125|channel_vol::constant_vol|8
	.byte	channel_vol::duty_125|channel_vol::constant_vol|10
	.byte	channel_vol::duty_125|channel_vol::constant_vol|12

kt_apu_pulse_envelope_h:
	.byte	channel_vol::duty_500|channel_vol::constant_vol|0
	.byte	channel_vol::duty_500|channel_vol::constant_vol|2
	.byte	channel_vol::duty_500|channel_vol::constant_vol|2
	.byte	channel_vol::duty_500|channel_vol::constant_vol|4
	.byte	channel_vol::duty_500|channel_vol::constant_vol|6
	.byte	channel_vol::duty_500|channel_vol::constant_vol|8
	.byte	channel_vol::duty_500|channel_vol::constant_vol|10
	.byte	channel_vol::duty_500|channel_vol::constant_vol|12

kt_apu_pulse_envelope_i:
	.byte	channel_vol::duty_500|channel_vol::constant_vol|7
	.byte	channel_vol::duty_500|channel_vol::constant_vol|7
	.byte	channel_vol::duty_500|channel_vol::constant_vol|7
	.byte	channel_vol::duty_500|channel_vol::constant_vol|7
	.byte	channel_vol::duty_500|channel_vol::constant_vol|7
	.byte	channel_vol::duty_500|channel_vol::constant_vol|9
	.byte	channel_vol::duty_500|channel_vol::constant_vol|11
	.byte	channel_vol::duty_500|channel_vol::constant_vol|13

kt_apu_pulse_envelope_j:
	.byte	channel_vol::duty_500|channel_vol::constant_vol|4
	.byte	channel_vol::duty_500|channel_vol::constant_vol|5
	.byte	channel_vol::duty_500|channel_vol::constant_vol|6
	.byte	channel_vol::duty_500|channel_vol::constant_vol|7
	.byte	channel_vol::duty_500|channel_vol::constant_vol|8
	.byte	channel_vol::duty_500|channel_vol::constant_vol|9
	.byte	channel_vol::duty_500|channel_vol::constant_vol|10
	.byte	channel_vol::duty_500|channel_vol::constant_vol|12

kt_apu_pulse_envelope_k:
	.byte	channel_vol::duty_500|channel_vol::constant_vol|9
	.byte	channel_vol::duty_500|channel_vol::constant_vol|9
	.byte	channel_vol::duty_500|channel_vol::constant_vol|9
	.byte	channel_vol::duty_500|channel_vol::constant_vol|9
	.byte	channel_vol::duty_500|channel_vol::constant_vol|9
	.byte	channel_vol::duty_500|channel_vol::constant_vol|10
	.byte	channel_vol::duty_500|channel_vol::constant_vol|12
	.byte	channel_vol::duty_500|channel_vol::constant_vol|14

	.export kt_apu_music_noise_data
	.export	kt_apu_music_noise_data_00
	.export	kt_apu_music_noise_data_01
	.export	kt_apu_music_noise_data_02
	.export	kt_apu_music_noise_data_03
	.export	kt_apu_music_noise_data_04
	.export	kt_apu_music_noise_data_05
kt_apu_music_noise_data:
kt_apu_music_noise_data_00:	.byte	channel_vol::constant_vol|14, noise_period::F8, 56, 0
kt_apu_music_noise_data_01:	.byte	channel_vol::constant_vol|12, noise_period::B8, 56, 0
kt_apu_music_noise_data_02:	.byte	channel_vol::constant_vol|12, noise_period::D9, 56, 0
kt_apu_music_noise_data_03:	.byte	channel_vol::constant_vol|12, noise_period::F9, 56, 0
kt_apu_music_noise_data_04:	.byte	channel_vol::constant_vol|6, noise_period::C9, 152, 0
kt_apu_music_noise_data_05:	.byte	channel_vol::constant_vol|channel_vol::silent
