/* Native AVR assembly baseline imported from audio.
 * Compiler-derived from the retained C references; no speed gain implied.
 * Original copyright/license notices apply; see LICENSES.md.
 * This is a maintained production source, not a generated build artifact.
 */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
.Ltext0:
.global	jnb_foreground_presence
	.section	.progmem.data.jnb_foreground_presence,"a",@progbits
	.type	jnb_foreground_presence, @object
	.size	jnb_foreground_presence, 352
jnb_foreground_presence:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	0
	.byte	0
	.byte	2
	.byte	3
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	3
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	2
	.byte	1
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	2
	.byte	1
	.byte	2
	.byte	3
	.byte	1
	.byte	2
	.byte	3
	.byte	1
	.byte	0
	.byte	0
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	2
	.byte	3
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	3
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.section	.progmem.data.jnb_clip_offsets,"a",@progbits
	.type	jnb_clip_offsets, @object
	.size	jnb_clip_offsets, 32
jnb_clip_offsets:
	.byte	0
	.byte	112
	.byte	0
	.byte	0
	.byte	0
	.byte	122
	.byte	0
	.byte	0
	.byte	-72
	.byte	-90
	.byte	0
	.byte	0
	.byte	-58
	.byte	-82
	.byte	0
	.byte	0
	.byte	106
	.byte	-70
	.byte	0
	.byte	0
	.byte	0
	.byte	96
	.byte	1
	.byte	0
	.byte	-42
	.byte	-88
	.byte	4
	.byte	0
	.byte	22
	.byte	99
	.byte	17
	.byte	0
	.section	.progmem.data.jnb_clip_bytes,"a",@progbits
	.type	jnb_clip_bytes, @object
	.size	jnb_clip_bytes, 32
jnb_clip_bytes:
	.byte	0
	.byte	10
	.byte	0
	.byte	0
	.byte	-72
	.byte	44
	.byte	0
	.byte	0
	.byte	14
	.byte	8
	.byte	0
	.byte	0
	.byte	-92
	.byte	11
	.byte	0
	.byte	0
	.byte	124
	.byte	12
	.byte	0
	.byte	0
	.byte	-42
	.byte	72
	.byte	3
	.byte	0
	.byte	64
	.byte	-70
	.byte	12
	.byte	0
	.byte	58
	.byte	91
	.byte	14
	.byte	0
	.section	.progmem.data.jnb_audio_spring_rows,"a",@progbits
	.type	jnb_audio_spring_rows, @object
	.size	jnb_audio_spring_rows, 576
jnb_audio_spring_rows:
	.word	4584
	.word	4584
	.word	4584
	.word	4584
	.word	4584
	.word	18184
	.word	18192
	.word	22568
	.word	3760
	.word	3760
	.word	3768
	.word	3776
	.word	3776
	.word	3784
	.word	3792
	.word	22576
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	22584
	.word	22592
	.word	22600
	.word	22608
	.word	18992
	.word	19000
	.word	19008
	.word	13432
	.word	22616
	.word	22624
	.word	22632
	.word	22640
	.word	19024
	.word	19032
	.word	19040
	.word	16248
	.word	3016
	.word	3016
	.word	3016
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	4584
	.word	4584
	.word	4584
	.word	4584
	.word	22648
	.word	22584
	.word	22592
	.word	22656
	.word	3760
	.word	3760
	.word	3768
	.word	3776
	.word	22576
	.word	22616
	.word	22624
	.word	22632
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	22664
	.word	22672
	.word	22680
	.word	22688
	.word	18992
	.word	19000
	.word	19008
	.word	13432
	.word	22696
	.word	22704
	.word	4600
	.word	22712
	.word	19024
	.word	19032
	.word	19040
	.word	16248
	.word	3016
	.word	3016
	.word	3016
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	22648
	.word	22584
	.word	22592
	.word	22720
	.word	22728
	.word	22736
	.word	22744
	.word	22752
	.word	22760
	.word	22616
	.word	22624
	.word	22632
	.word	22768
	.word	22776
	.word	3792
	.word	22784
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	22792
	.word	18968
	.word	22800
	.word	22808
	.word	18992
	.word	19000
	.word	19008
	.word	13432
	.word	22816
	.word	22824
	.word	22832
	.word	22840
	.word	19024
	.word	19032
	.word	19040
	.word	16248
	.word	3016
	.word	3016
	.word	3016
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	4584
	.word	4584
	.word	22648
	.word	22584
	.word	22592
	.word	22848
	.word	22856
	.word	22864
	.word	3760
	.word	3760
	.word	22872
	.word	22616
	.word	22624
	.word	22632
	.word	22880
	.word	22888
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	22896
	.word	22904
	.word	22912
	.word	18984
	.word	18992
	.word	19000
	.word	19008
	.word	13432
	.word	4592
	.word	22920
	.word	22816
	.word	22928
	.word	19024
	.word	19032
	.word	19040
	.word	16248
	.word	3016
	.word	3016
	.word	3016
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	4584
	.word	4584
	.word	4584
	.word	4584
	.word	22648
	.word	22584
	.word	22592
	.word	22656
	.word	3760
	.word	3760
	.word	3768
	.word	3776
	.word	22576
	.word	22616
	.word	22624
	.word	22632
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	22664
	.word	22672
	.word	22680
	.word	22688
	.word	18992
	.word	19000
	.word	19008
	.word	13432
	.word	22696
	.word	22704
	.word	4600
	.word	22712
	.word	19024
	.word	19032
	.word	19040
	.word	16248
	.word	3016
	.word	3016
	.word	3016
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	4584
	.word	4584
	.word	4584
	.word	4584
	.word	4584
	.word	18184
	.word	22936
	.word	22584
	.word	3760
	.word	3760
	.word	3768
	.word	3776
	.word	3776
	.word	3784
	.word	22576
	.word	22616
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	3016
	.word	22592
	.word	22944
	.word	22952
	.word	22808
	.word	18992
	.word	19000
	.word	19008
	.word	13432
	.word	22624
	.word	22632
	.word	22960
	.word	22968
	.word	19024
	.word	19032
	.word	19040
	.word	16248
	.word	3016
	.word	3016
	.word	3016
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.word	19048
	.section	.progmem.data.jnb_audio_digits_rows,"a",@progbits
	.type	jnb_audio_digits_rows, @object
	.size	jnb_audio_digits_rows, 160
jnb_audio_digits_rows:
	.word	1280
	.word	22456
	.word	22464
	.word	22464
	.word	22464
	.word	22464
	.word	22456
	.word	1280
	.word	1280
	.word	22472
	.word	22472
	.word	22472
	.word	22472
	.word	22472
	.word	22472
	.word	1280
	.word	1280
	.word	22480
	.word	22472
	.word	22456
	.word	22488
	.word	22488
	.word	22496
	.word	1280
	.word	1280
	.word	22480
	.word	22472
	.word	22480
	.word	22472
	.word	22472
	.word	22480
	.word	1280
	.word	1280
	.word	22464
	.word	22464
	.word	22456
	.word	22472
	.word	22472
	.word	22472
	.word	1280
	.word	1280
	.word	22496
	.word	22488
	.word	22456
	.word	22472
	.word	22472
	.word	22480
	.word	1280
	.word	1280
	.word	22496
	.word	22488
	.word	22456
	.word	22464
	.word	22464
	.word	22456
	.word	1280
	.word	1280
	.word	22480
	.word	22472
	.word	22472
	.word	22472
	.word	22472
	.word	22472
	.word	1280
	.word	1280
	.word	22456
	.word	22464
	.word	22456
	.word	22464
	.word	22464
	.word	22456
	.word	1280
	.word	1280
	.word	22456
	.word	22464
	.word	22456
	.word	22472
	.word	22472
	.word	22480
	.word	1280
	.section	.progmem.data.jnb_clip_ad4_bytes,"a",@progbits
	.type	jnb_clip_ad4_bytes, @object
	.size	jnb_clip_ad4_bytes, 32
jnb_clip_ad4_bytes:
	.byte	0
	.byte	5
	.byte	0
	.byte	0
	.byte	92
	.byte	22
	.byte	0
	.byte	0
	.byte	7
	.byte	4
	.byte	0
	.byte	0
	.byte	-46
	.byte	5
	.byte	0
	.byte	0
	.byte	62
	.byte	6
	.byte	0
	.byte	0
	.byte	107
	.byte	-92
	.byte	1
	.byte	0
	.byte	32
	.byte	93
	.byte	6
	.byte	0
	.byte	-99
	.byte	45
	.byte	7
	.byte	0
	.section	.progmem.data.jnb_clip_crc32,"a",@progbits
	.type	jnb_clip_crc32, @object
	.size	jnb_clip_crc32, 32
jnb_clip_crc32:
	.byte	-115
	.byte	100
	.byte	48
	.byte	51
	.byte	116
	.byte	55
	.byte	-12
	.byte	29
	.byte	119
	.byte	52
	.byte	22
	.byte	-90
	.byte	-87
	.byte	-40
	.byte	-100
	.byte	-100
	.byte	-96
	.byte	72
	.byte	-96
	.byte	99
	.byte	-49
	.byte	-37
	.byte	-15
	.byte	106
	.byte	24
	.byte	87
	.byte	104
	.byte	-118
	.byte	-81
	.byte	-39
	.byte	-99
	.byte	-25
.global	jnb_adpcm_lut
	.section	.progmem.data.jnb_adpcm_lut,"a",@progbits
	.type	jnb_adpcm_lut, @object
	.size	jnb_adpcm_lut, 512
jnb_adpcm_lut:
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	3
	.byte	2
	.byte	4
	.byte	-1
	.byte	0
	.byte	-1
	.byte	0
	.byte	-1
	.byte	0
	.byte	-1
	.byte	0
	.byte	-1
	.byte	1
	.byte	-1
	.byte	2
	.byte	-2
	.byte	3
	.byte	-2
	.byte	4
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	2
	.byte	1
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	4
	.byte	4
	.byte	5
	.byte	-1
	.byte	0
	.byte	-1
	.byte	0
	.byte	-1
	.byte	0
	.byte	-2
	.byte	1
	.byte	-2
	.byte	2
	.byte	-3
	.byte	3
	.byte	-3
	.byte	4
	.byte	-4
	.byte	5
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	1
	.byte	3
	.byte	2
	.byte	3
	.byte	3
	.byte	4
	.byte	4
	.byte	5
	.byte	5
	.byte	6
	.byte	6
	.byte	-1
	.byte	1
	.byte	-1
	.byte	1
	.byte	-2
	.byte	1
	.byte	-3
	.byte	2
	.byte	-3
	.byte	3
	.byte	-4
	.byte	4
	.byte	-5
	.byte	5
	.byte	-6
	.byte	6
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	2
	.byte	4
	.byte	3
	.byte	5
	.byte	4
	.byte	6
	.byte	5
	.byte	7
	.byte	6
	.byte	8
	.byte	7
	.byte	-1
	.byte	2
	.byte	-2
	.byte	2
	.byte	-3
	.byte	2
	.byte	-4
	.byte	3
	.byte	-5
	.byte	4
	.byte	-6
	.byte	5
	.byte	-7
	.byte	6
	.byte	-8
	.byte	7
	.byte	1
	.byte	3
	.byte	2
	.byte	3
	.byte	4
	.byte	3
	.byte	5
	.byte	4
	.byte	7
	.byte	5
	.byte	8
	.byte	6
	.byte	10
	.byte	7
	.byte	11
	.byte	8
	.byte	-1
	.byte	3
	.byte	-2
	.byte	3
	.byte	-4
	.byte	3
	.byte	-5
	.byte	4
	.byte	-7
	.byte	5
	.byte	-8
	.byte	6
	.byte	-10
	.byte	7
	.byte	-11
	.byte	8
	.byte	1
	.byte	4
	.byte	3
	.byte	4
	.byte	6
	.byte	4
	.byte	8
	.byte	5
	.byte	10
	.byte	6
	.byte	12
	.byte	7
	.byte	15
	.byte	8
	.byte	17
	.byte	9
	.byte	-1
	.byte	4
	.byte	-3
	.byte	4
	.byte	-6
	.byte	4
	.byte	-8
	.byte	5
	.byte	-10
	.byte	6
	.byte	-12
	.byte	7
	.byte	-15
	.byte	8
	.byte	-17
	.byte	9
	.byte	2
	.byte	5
	.byte	5
	.byte	5
	.byte	8
	.byte	5
	.byte	11
	.byte	6
	.byte	15
	.byte	7
	.byte	18
	.byte	8
	.byte	21
	.byte	9
	.byte	24
	.byte	10
	.byte	-2
	.byte	5
	.byte	-5
	.byte	5
	.byte	-8
	.byte	5
	.byte	-11
	.byte	6
	.byte	-15
	.byte	7
	.byte	-18
	.byte	8
	.byte	-21
	.byte	9
	.byte	-24
	.byte	10
	.byte	2
	.byte	6
	.byte	7
	.byte	6
	.byte	11
	.byte	6
	.byte	16
	.byte	7
	.byte	20
	.byte	8
	.byte	25
	.byte	9
	.byte	29
	.byte	10
	.byte	34
	.byte	11
	.byte	-2
	.byte	6
	.byte	-7
	.byte	6
	.byte	-11
	.byte	6
	.byte	-16
	.byte	7
	.byte	-20
	.byte	8
	.byte	-25
	.byte	9
	.byte	-29
	.byte	10
	.byte	-34
	.byte	11
	.byte	3
	.byte	7
	.byte	9
	.byte	7
	.byte	16
	.byte	7
	.byte	22
	.byte	8
	.byte	28
	.byte	9
	.byte	34
	.byte	10
	.byte	41
	.byte	11
	.byte	47
	.byte	12
	.byte	-3
	.byte	7
	.byte	-9
	.byte	7
	.byte	-16
	.byte	7
	.byte	-22
	.byte	8
	.byte	-28
	.byte	9
	.byte	-34
	.byte	10
	.byte	-41
	.byte	11
	.byte	-47
	.byte	12
	.byte	4
	.byte	8
	.byte	13
	.byte	8
	.byte	22
	.byte	8
	.byte	31
	.byte	9
	.byte	39
	.byte	10
	.byte	48
	.byte	11
	.byte	57
	.byte	12
	.byte	66
	.byte	13
	.byte	-4
	.byte	8
	.byte	-13
	.byte	8
	.byte	-22
	.byte	8
	.byte	-31
	.byte	9
	.byte	-39
	.byte	10
	.byte	-48
	.byte	11
	.byte	-57
	.byte	12
	.byte	-66
	.byte	13
	.byte	6
	.byte	9
	.byte	18
	.byte	9
	.byte	31
	.byte	9
	.byte	43
	.byte	10
	.byte	55
	.byte	11
	.byte	67
	.byte	12
	.byte	80
	.byte	13
	.byte	92
	.byte	14
	.byte	-6
	.byte	9
	.byte	-18
	.byte	9
	.byte	-31
	.byte	9
	.byte	-43
	.byte	10
	.byte	-55
	.byte	11
	.byte	-67
	.byte	12
	.byte	-80
	.byte	13
	.byte	-92
	.byte	14
	.byte	9
	.byte	10
	.byte	26
	.byte	10
	.byte	43
	.byte	10
	.byte	60
	.byte	11
	.byte	77
	.byte	12
	.byte	94
	.byte	13
	.byte	111
	.byte	14
	.byte	127
	.byte	15
	.byte	-9
	.byte	10
	.byte	-26
	.byte	10
	.byte	-43
	.byte	10
	.byte	-60
	.byte	11
	.byte	-77
	.byte	12
	.byte	-94
	.byte	13
	.byte	-111
	.byte	14
	.byte	-127
	.byte	15
	.byte	11
	.byte	11
	.byte	33
	.byte	11
	.byte	55
	.byte	11
	.byte	77
	.byte	12
	.byte	99
	.byte	13
	.byte	121
	.byte	14
	.byte	127
	.byte	15
	.byte	127
	.byte	15
	.byte	-11
	.byte	11
	.byte	-33
	.byte	11
	.byte	-55
	.byte	11
	.byte	-77
	.byte	12
	.byte	-99
	.byte	13
	.byte	-121
	.byte	14
	.byte	-127
	.byte	15
	.byte	-127
	.byte	15
	.byte	13
	.byte	12
	.byte	40
	.byte	12
	.byte	66
	.byte	12
	.byte	93
	.byte	13
	.byte	119
	.byte	14
	.byte	127
	.byte	15
	.byte	127
	.byte	15
	.byte	127
	.byte	15
	.byte	-13
	.byte	12
	.byte	-40
	.byte	12
	.byte	-66
	.byte	12
	.byte	-93
	.byte	13
	.byte	-119
	.byte	14
	.byte	-127
	.byte	15
	.byte	-127
	.byte	15
	.byte	-127
	.byte	15
	.byte	15
	.byte	13
	.byte	45
	.byte	13
	.byte	75
	.byte	13
	.byte	105
	.byte	14
	.byte	127
	.byte	15
	.byte	127
	.byte	15
	.byte	127
	.byte	15
	.byte	127
	.byte	15
	.byte	-15
	.byte	13
	.byte	-45
	.byte	13
	.byte	-75
	.byte	13
	.byte	-105
	.byte	14
	.byte	-127
	.byte	15
	.byte	-127
	.byte	15
	.byte	-127
	.byte	15
	.byte	-127
	.byte	15
	.byte	16
	.byte	14
	.byte	48
	.byte	14
	.byte	79
	.byte	14
	.byte	111
	.byte	15
	.byte	127
	.byte	15
	.byte	127
	.byte	15
	.byte	127
	.byte	15
	.byte	127
	.byte	15
	.byte	-16
	.byte	14
	.byte	-48
	.byte	14
	.byte	-79
	.byte	14
	.byte	-111
	.byte	15
	.byte	-127
	.byte	15
	.byte	-127
	.byte	15
	.byte	-127
	.byte	15
	.byte	-127
	.byte	15
	.comm	jnb_ram_banks,1,1
	.comm	jnb_music_available,1,1
	.comm	jnb_audio_loaded,1,1
	.comm	jnb_asset_error,1,1
	.comm	jnb_audio_ring,256,1
	.comm	jnb_audio_write,1,1
	.comm	jnb_audio_decode_state,1,1
	.comm	jnb_audio_underruns,1,1
	.section	.data.effect_request,"aw",@progbits
	.type	effect_request, @object
	.size	effect_request, 1
effect_request:
	.byte	-1
	.section	.data.song_request,"aw",@progbits
	.type	song_request, @object
	.size	song_request, 1
song_request:
	.byte	-1
	.section	.bss.service_busy,"aw",@nobits
	.type	service_busy, @object
	.size	service_busy, 1
service_busy:
	.zero	1
	.section	.text.JnbLoadAssets,"ax",@progbits
.global	JnbLoadAssets
	.type	JnbLoadAssets, @function
JnbLoadAssets:
.LFB3:
.LVL0:
	ldi r26,lo8(18)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 18) * 2)
1:
.LCFI0:
/* prologue: function */
/* frame size = 18 */
/* stack size = 36 */
.L__stack_usage = 36
	std Y+14,r25
	std Y+13,r24
	std Y+16,r23
	std Y+15,r22
	sts jnb_asset_error,__zero_reg__
	ldi r20,lo8(-16)
	ldi r21,0
	ldi r22,lo8(-1)
	ldi r23,0
.LVL1:
	ldi r24,lo8(jnb_audio_ring)
	ldi r25,hi8(jnb_audio_ring)
.LVL2:
	call memset
.LVL3:
	call M18BootFsSharedSpiIdle
.LVL4:
	call SpiRamInitGetSize
.LVL5:
	sts jnb_ram_banks,r24
	cpi r24,lo8(2)
	brsh .L2
	ldi r24,lo8(1)
.L60:
	sts jnb_asset_error,r24
	std Y+17,__zero_reg__
.L1:
	ldd r24,Y+17
/* epilogue start */
	adiw r28,18
.LVL6:
	ldi r30, lo8(18)
	jmp __epilogue_restores__ + ((18 - 18) * 2)
.LVL7:
.L2:
	ldi r25,lo8(1)
	cpi r24,lo8(32)
	brsh .L4
	ldi r25,0
.L4:
	sts jnb_music_available,r25
.LVL8:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
.LVL9:
	call M18BootFsMount
.LVL10:
	std Y+17,r24
	cpse r24,__zero_reg__
	rjmp .L5
	ldi r24,lo8(2)
.L59:
	sts jnb_asset_error,r24
	rjmp .L1
.L5:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
.LVL11:
	call M18BootFsOpenSelf
.LVL12:
	std Y+17,r24
	cpse r24,__zero_reg__
	rjmp .L6
	ldi r24,lo8(3)
	rjmp .L59
.L6:
	ldi r22,lo8(121)
	ldi r23,0
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
.LVL13:
	call M18BootFsSkipSectors
.LVL14:
	std Y+17,r24
	cpse r24,__zero_reg__
	rjmp .L7
	ldi r24,lo8(4)
	rjmp .L59
.L7:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
.LVL15:
	call M18FSReadSector
.LVL16:
	tst r24
	breq .L8
	ldi r24,lo8(5)
	rjmp .L60
.L8:
.LVL17:
	ldi r20,lo8(8)
	ldi r21,0
	ldi r22,lo8(__c.1941)
	ldi r23,hi8(__c.1941)
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call memcmp_P
.LVL18:
	or r24,r25
	breq .L9
	ldi r24,lo8(6)
	rjmp .L60
.L9:
.LVL19:
.LBB47:
	ldi r30,lo8(jnb_clip_ad4_bytes)
	ldi r31,hi8(jnb_clip_ad4_bytes)
/* #APP */
 ;  61 "../audio/JnbAudio.c" 1
	lpm r4, Z+
	lpm r5, Z+
	lpm r6, Z+
	lpm r7, Z
	
 ;  0 "" 2
.LVL20:
/* #NOAPP */
.LBE47:
	lds r24,jnb_music_available
	tst r24
	breq .L39
	ldi r18,lo8(32)
	ldi r19,lo8(8)
	std Y+5,r19
	std Y+4,r18
.L10:
.LVL21:
	std Y+6,__zero_reg__
	ldi r16,0
	ldi r17,0
.LBB48:
	mov r11,__zero_reg__
	mov r10,__zero_reg__
.LBE48:
	mov r9,__zero_reg__
	mov r8,__zero_reg__
	ldi r21,lo8(-128)
	std Y+18,r21
	ldi r22,lo8(5)
	std Y+1,r22
	mov r3,__zero_reg__
	mov r2,__zero_reg__
	mov r12,__zero_reg__
	mov r13,__zero_reg__
	movw r14,r12
.LVL22:
.L33:
.LBB69:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
.LVL23:
	call M18FSNextSector
.LVL24:
	tst r24
	breq .L11
	ldi r24,lo8(12)
	rjmp .L60
.LVL25:
.L39:
.LBE69:
	ldi r20,lo8(-120)
	ldi r21,0
	std Y+5,r21
	std Y+4,r20
	rjmp .L10
.LVL26:
.L11:
.LBB70:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
.LVL27:
	call M18FSReadSector
.LVL28:
	std Y+17,r24
	tst r24
	breq .L12
	ldi r24,lo8(7)
	rjmp .L60
.L12:
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	std Y+8,r25
	std Y+7,r24
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
.LVL29:
	ldi r30,lo8(rcproam_vm_ram_tiles)
	ldi r31,hi8(rcproam_vm_ram_tiles)
	std Y+3,r31
	std Y+2,r30
.L13:
.LVL30:
.LBB49:
	ldd r30,Y+2
	ldd r31,Y+3
	ld r18,Z+
	std Y+3,r31
	std Y+2,r30
.LVL31:
	add r2,r18
	adc r3,__zero_reg__
.LVL32:
	cp r24,r30
	cpc r25,r31
	brne .L13
.LBE49:
	ldi r31,92
	cp r10,r31
	cpc r11,__zero_reg__
	brsh .L14
.LBB50:
.LBB51:
	movw r24,r10
.LVL33:
	ldi r22,lo8(46)
	ldi r23,0
	call __udivmodhi4
	lsl r24
	std Y+10,r24
	std Y+9,__zero_reg__
	ldi r30,lo8(rcproam_vm_ram_tiles)
	ldi r31,hi8(rcproam_vm_ram_tiles)
.LVL34:
	ldd r18,Y+9
	ldd r19,Y+10
	subi r18,lo8(rcproam_vm_ram_tiles)
	sbci r19,hi8(rcproam_vm_ram_tiles)
.L17:
.LVL35:
	ldd r25,Z+1
	ld r24,Z
.LVL36:
	movw r20,r18
	add r20,r30
	adc r21,r31
	cpi r20,-64
	sbci r21,90
	brsh .L15
	ldd r20,Y+15
	ldd r21,Y+16
	cp r24,r20
	cpc r25,r21
	brsh .L16
	movw r20,r24
	andi r20,7
	clr r21
	or r20,r21
	breq .L15
.L16:
	ldi r24,lo8(8)
.LVL37:
	rjmp .L59
.LVL38:
.L15:
	ldd r20,Y+13
	ldd r21,Y+14
	add r24,r20
	adc r25,r21
.LVL39:
	st Z,r24
	std Z+1,r25
.LVL40:
	adiw r30,2
.LVL41:
.LBE51:
	ldd r24,Y+2
	ldd r25,Y+3
.LVL42:
	cp r30,r24
	cpc r31,r25
	brne .L17
.LVL43:
.L14:
.LBE50:
	call M18BootFsSpiRamEarlySetup
.LVL44:
	std Y+12,r13
	std Y+11,r12
	movw r24,r14
	clr r26
	clr r27
	ldi r22,lo8(rcproam_vm_ram_tiles+768)
	ldi r23,hi8(rcproam_vm_ram_tiles+768)
.LVL45:
	ldi r30,114
	cp r10,r30
	cpc r11,__zero_reg__
	brsh .L24
	ldi r18,0
	ldi r19,lo8(2)
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	movw r22,r12
.LVL46:
	call SpiRamWriteFrom
.LVL47:
	ldi r31,45
	cp r10,r31
	cpc r11,__zero_reg__
	brne .+2
	rjmp .L19
	ldi r22,91
	cp r10,r22
	cpc r11,__zero_reg__
	breq .+2
	rjmp .L27
	ldi r24,7
	cp r2,r24
	ldi r24,117
	cpc r3,r24
	brne .+2
	rjmp .L28
	ldi r24,lo8(13)
	rjmp .L59
.LVL48:
.L24:
.LBB52:
.LBB53:
	ldd r30,Y+7
	ldd r31,Y+8
	ld r20,Z+
	std Y+8,r31
	std Y+7,r30
.LVL49:
.LBB54:
.LBB55:
.LBB56:
	mov r18,r20
	swap r18
	andi r18,lo8(15)
.LVL50:
.LBE56:
	ldd r31,Y+1
	ldi r19,lo8(-128)
	cp r17,r31
	brsh .L21
.LVL51:
.LBB61:
	andi r20,lo8(15)
.LVL52:
	ldi r19,lo8(16)
	mul r16,r19
	movw r30,r0
	clr __zero_reg__
.LVL53:
	add r20,r30
	mov r21,r31
	adc r21,__zero_reg__
.LVL54:
	lsl r20
	rol r21
.LVL55:
.LBB57:
	movw r30,r20
	subi r30,lo8(-(jnb_adpcm_lut))
	sbci r31,hi8(-(jnb_adpcm_lut))
.LVL56:
/* #APP */
 ;  91 "../audio/JnbAudio.c" 1
	lpm r30, Z
	
 ;  0 "" 2
.LVL57:
/* #NOAPP */
.LBE57:
	ldd r31,Y+18
	add r31,r30
	std Y+18,r31
.LVL58:
.LBB58:
	movw r30,r20
.LVL59:
	subi r30,lo8(-(jnb_adpcm_lut+1))
	sbci r31,hi8(-(jnb_adpcm_lut+1))
.LVL60:
/* #APP */
 ;  92 "../audio/JnbAudio.c" 1
	lpm r16, Z
	
 ;  0 "" 2
.LVL61:
/* #NOAPP */
.LBE58:
	ldd r19,Y+18
.LVL62:
.L21:
.LBE61:
	movw r30,r22
	st Z,r19
.LVL63:
	ldd r31,Y+1
	cp r17,r31
	brlo .+2
	rjmp .L41
.LVL64:
.LBB62:
	ldi r19,lo8(16)
	mul r16,r19
	movw r30,r0
	clr __zero_reg__
	add r18,r30
	mov r19,r31
	adc r19,__zero_reg__
.LVL65:
	lsl r18
	rol r19
.LVL66:
.LBB59:
	movw r30,r18
	subi r30,lo8(-(jnb_adpcm_lut))
	sbci r31,hi8(-(jnb_adpcm_lut))
.LVL67:
/* #APP */
 ;  91 "../audio/JnbAudio.c" 1
	lpm r30, Z
	
 ;  0 "" 2
.LVL68:
/* #NOAPP */
.LBE59:
	ldd r20,Y+18
	add r20,r30
	std Y+18,r20
.LVL69:
.LBB60:
	movw r30,r18
.LVL70:
	subi r30,lo8(-(jnb_adpcm_lut+1))
	sbci r31,hi8(-(jnb_adpcm_lut+1))
.LVL71:
/* #APP */
 ;  92 "../audio/JnbAudio.c" 1
	lpm r16, Z
	
 ;  0 "" 2
.LVL72:
/* #NOAPP */
.LBE60:
	mov r18,r20
.LVL73:
.L22:
.LBE62:
	movw r30,r22
	std Z+1,r18
.LVL74:
.LBE55:
.LBE54:
	ldd r31,Y+1
	cp r17,r31
	brsh .L23
	ldi r18,1
	sub r4,r18
	sbc r5,__zero_reg__
	sbc r6,__zero_reg__
	sbc r7,__zero_reg__
.LVL75:
	brne .L23
	subi r17,lo8(-(1))
.LVL76:
	cp r17,r31
	brsh .L42
.LBB64:
	ldi r19,lo8(4)
	mul r17,r19
	movw r30,r0
	clr __zero_reg__
	subi r30,lo8(-(jnb_clip_ad4_bytes))
	sbci r31,hi8(-(jnb_clip_ad4_bytes))
.LVL77:
/* #APP */
 ;  99 "../audio/JnbAudio.c" 1
	lpm r4, Z+
	lpm r5, Z+
	lpm r6, Z+
	lpm r7, Z
	
 ;  0 "" 2
.LVL78:
/* #NOAPP */
.LBE64:
	ldi r16,0
	ldi r20,lo8(-128)
	std Y+18,r20
.LVL79:
.L23:
	subi r22,-2
	sbci r23,-1
.LBE53:
	ldd r30,Y+7
	ldd r31,Y+8
	ldd r18,Y+2
	ldd r19,Y+3
	cp r30,r18
	cpc r31,r19
	breq .+2
	rjmp .L24
.LBE52:
	ldi r18,0
	ldi r19,lo8(4)
	ldi r20,lo8(rcproam_vm_ram_tiles+768)
	ldi r21,hi8(rcproam_vm_ram_tiles+768)
.LVL80:
	ldd r22,Y+11
	ldd r23,Y+12
	call SpiRamWriteFrom
.LVL81:
	ldi r19,4
	add r13,r19
	adc r14,__zero_reg__
	adc r15,__zero_reg__
.LVL82:
	ldi r20,-121
	cp r10,r20
	cpc r11,__zero_reg__
	brne .L26
	ldi r21,22
	cp r2,r21
	ldi r21,-36
	cpc r3,r21
	brne .+2
	rjmp .L30
	ldi r24,lo8(10)
	rjmp .L59
.LVL83:
.L41:
.LBB67:
.LBB66:
.LBB65:
.LBB63:
	ldi r18,lo8(-128)
	rjmp .L22
.LVL84:
.L42:
.LBE63:
.LBE65:
	ldi r16,0
	ldi r21,lo8(-128)
	std Y+18,r21
	rjmp .L23
.LVL85:
.L19:
.LBE66:
.LBE67:
	ldi r21,44
	cp r2,r21
	ldi r21,8
	cpc r3,r21
	brne .+2
	rjmp .L43
	ldi r24,lo8(9)
	rjmp .L59
.L28:
.LVL86:
	lds r12,jnb_ram_banks
.LVL87:
	mov r30,r12
	subi r30,1
	sbc r31,r31
	movw r12,r30
	mov __tmp_reg__,r13
	lsl r0
	sbc r14,r14
	sbc r15,r15
	movw r14,r12
	clr r13
	clr r12
	ldi r31,208
	or r13,r31
.LVL88:
	mov r3,__zero_reg__
	mov r2,__zero_reg__
.LVL89:
.L26:
	ldi r25,-16
	add r8,r25
	adc r9,__zero_reg__
.LVL90:
.L31:
	ldd r20,Y+4
	ldd r21,Y+5
	cp r8,r20
	cpc r9,r21
	brlo .+2
	rjmp .L32
	ldi r21,-1
	sub r10,r21
	sbc r11,r21
.LVL91:
	ldd r24,Y+4
	ldd r25,Y+5
	cp r24,r10
	cpc r25,r11
	breq .+2
	rjmp .L33
.LBE70:
	lds r25,jnb_music_available
	std Y+1,r25
.LVL92:
	tst r25
	brne .+2
	rjmp .L58
	ldi r30,114
	cp r2,r30
	ldi r30,106
	cpc r3,r30
	brne .+2
	rjmp .L46
	ldi r24,lo8(11)
	rjmp .L59
.LVL93:
.L27:
.LBB71:
	ldi r18,113
	cp r10,r18
	cpc r11,__zero_reg__
	breq .L29
	ldi r19,2
	add r13,r19
	adc r14,__zero_reg__
	adc r15,__zero_reg__
.LVL94:
	rjmp .L26
.LVL95:
.L29:
	ldi r20,80
	cp r2,r20
	ldi r20,-80
	cpc r3,r20
	breq .L44
	ldi r24,lo8(14)
	rjmp .L59
.LVL96:
.L30:
.LBB68:
	ldi r30,lo8(jnb_clip_ad4_bytes+20)
	ldi r31,hi8(jnb_clip_ad4_bytes+20)
.LVL97:
/* #APP */
 ;  120 "../audio/JnbAudio.c" 1
	lpm r4, Z+
	lpm r5, Z+
	lpm r6, Z+
	lpm r7, Z
	
 ;  0 "" 2
.LVL98:
/* #NOAPP */
.LBE68:
	ldi r16,0
	ldi r22,lo8(-128)
	std Y+18,r22
	ldi r24,lo8(8)
	std Y+1,r24
	ldi r17,lo8(5)
	mov r3,__zero_reg__
	mov r2,__zero_reg__
	mov r12,__zero_reg__
	ldi r18,lo8(96)
	mov r13,r18
	clr r14
	inc r14
	mov r15,__zero_reg__
	rjmp .L26
.LVL99:
.L43:
	mov r3,__zero_reg__
	mov r2,__zero_reg__
.LVL100:
	mov r12,__zero_reg__
	mov r13,__zero_reg__
	movw r14,r12
	inc r14
.LVL101:
	rjmp .L26
.LVL102:
.L44:
	mov r3,__zero_reg__
	mov r2,__zero_reg__
.LVL103:
	mov r12,__zero_reg__
	ldi r24,lo8(112)
	mov r13,r24
	mov r14,__zero_reg__
	mov r15,__zero_reg__
.LVL104:
	rjmp .L26
.LVL105:
.L32:
	ldd r30,Y+4
	ldd r31,Y+5
	sub r8,r30
	sbc r9,r31
.LVL106:
	ldd r18,Y+6
	mov r30,r18
	ldi r31,0
	subi r30,lo8(-(jnb_audio_ring))
	sbci r31,hi8(-(jnb_audio_ring))
	ldi r19,lo8(7)
	st Z,r19
	subi r18,lo8(-(1))
.LVL107:
	std Y+6,r18
	rjmp .L31
.LVL108:
.L38:
.LBE71:
.LBB72:
.LBB73:
	ldd r31,Y+1
	ldi r24,lo8(64)
	ldi r25,0
	cpi r31,lo8(1)
	breq .L35
	ldi r24,lo8(80)
	ldi r25,0
	cpi r31,lo8(2)
	breq .L35
.LVL109:
	ldi r24,0
	ldi r25,lo8(1)
.LVL110:
.L35:
	ldi r18,64
	sub r14,r18
	ldi r18,-3
	sbc r15,r18
.LVL111:
.L36:
	ldi r19,lo8(88)
	mul r19,r24
	movw r12,r0
	mul r19,r25
	add r13,r0
	clr __zero_reg__
.LBE73:
.LBE72:
	ldi r17,0
	ldi r16,0
.LBB83:
.LBB82:
.LBB74:
.LBB75:
.LBB76:
.LBB77:
	movw r10,r14
	ldi r20,-96
	sub r11,r20
.LVL112:
.L37:
.LBE77:
.LBE76:
.LBB79:
.LBB80:
	movw r22,r12
	add r22,r16
	adc r23,r17
	ldi r18,lo8(88)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r24,0
	call SpiRamReadInto
.LVL113:
.LBE80:
.LBE79:
.LBB81:
.LBB78:
	movw r22,r10
	add r22,r16
	adc r23,r17
	ldi r18,lo8(88)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r24,0
	call SpiRamWriteFrom
.LVL114:
	subi r16,-88
	sbci r17,-1
.LBE78:
.LBE81:
.LBE75:
	cpi r16,-64
	ldi r21,2
	cpc r17,r21
	brne .L37
.LBE74:
.LBE82:
	ldd r22,Y+1
	subi r22,lo8(-(1))
	std Y+1,r22
.LVL115:
	cpi r22,lo8(4)
	brne .L38
.LBE83:
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call JnbBuildEdgeCache
.LVL116:
	ldi r24,lo8(1)
	std Y+17,r24
	rjmp .L1
.LVL117:
.L46:
	std Y+1,__zero_reg__
.L58:
	mov r15,__zero_reg__
	mov r14,__zero_reg__
	ldi r24,lo8(40)
	ldi r25,0
	rjmp .L36
.LFE3:
	.size	JnbLoadAssets, .-JnbLoadAssets
	.section	.text.select_stream,"ax",@progbits
	.type	select_stream, @function
select_stream:
.LFB4:
.LVL118:
	push r16
.LCFI1:
	push r17
.LCFI2:
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r26,r24
	mov r24,r22
.LVL119:
.LBB84:
	ldi r25,lo8(4)
	mul r22,r25
	movw r18,r0
	clr __zero_reg__
	movw r30,r18
	subi r30,lo8(-(jnb_clip_offsets))
	sbci r31,hi8(-(jnb_clip_offsets))
.LVL120:
/* #APP */
 ;  146 "../audio/JnbAudio.c" 1
	lpm r20, Z+
	lpm r21, Z+
	lpm r22, Z+
	lpm r23, Z
	
 ;  0 "" 2
.LVL121:
/* #NOAPP */
.LBE84:
	st X+,r20
	st X+,r21
	st X+,r22
	st X,r23
	sbiw r26,3
.LBB85:
	movw r30,r18
	subi r30,lo8(-(jnb_clip_bytes))
	sbci r31,hi8(-(jnb_clip_bytes))
.LVL122:
/* #APP */
 ;  147 "../audio/JnbAudio.c" 1
	lpm r16, Z+
	lpm r17, Z+
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
.LVL123:
/* #NOAPP */
.LBE85:
	add r20,r16
	adc r21,r17
	adc r22,r18
	adc r23,r19
.LVL124:
	adiw r26,4
	st X+,r20
	st X+,r21
	st X+,r22
	st X,r23
	sbiw r26,4+3
	adiw r26,8
	st X,r24
/* epilogue start */
	pop r17
	pop r16
.LVL125:
	ret
.LFE4:
	.size	select_stream, .-select_stream
	.section	.text.JnbAudioInit,"ax",@progbits
.global	JnbAudioInit
	.type	JnbAudioInit, @function
JnbAudioInit:
.LFB5:
	ldi r26,lo8(20)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 2) * 2)
1:
.LCFI3:
/* prologue: function */
/* frame size = 20 */
/* stack size = 22 */
.L__stack_usage = 22
	ldi r20,lo8(20)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	movw r24,r28
	adiw r24,1
	call memset
.LVL126:
	ldi r22,lo8(5)
	movw r24,r28
	adiw r24,1
	call select_stream
.LVL127:
	ldi r22,0
	movw r24,r28
	adiw r24,10
	call select_stream
.LVL128:
	ldd r24,Y+14
	ldd r25,Y+15
	ldd r26,Y+16
	ldd r27,Y+17
	std Y+10,r24
	std Y+11,r25
	std Y+12,r26
	std Y+13,r27
	ldi r20,0
	ldi r21,lo8(1)
	ldi r22,lo8(-128)
	ldi r23,0
	ldi r24,lo8(jnb_audio_ring)
	ldi r25,hi8(jnb_audio_ring)
	call memset
.LVL129:
	out 0x1e,__zero_reg__
	ldi r24,lo8(-128)
	out 0x2a,r24
	out 0x2b,__zero_reg__
	sts jnb_audio_decode_state,__zero_reg__
	sts jnb_audio_write,__zero_reg__
	sts jnb_audio_underruns,__zero_reg__
.LVL130:
.LBB86:
.LBB87:
	ldi r18,lo8(20)
	ldi r19,0
	movw r20,r28
	subi r20,-1
	sbci r21,-1
	ldi r22,0
	ldi r23,lo8(-47)
	ldi r24,0
	call SpiRamWriteFrom
.LVL131:
.LBE87:
.LBE86:
	ldi r24,lo8(1)
	sts jnb_audio_loaded,r24
	call JnbAudioFill
.LVL132:
/* epilogue start */
	adiw r28,20
	ldi r30, lo8(2)
	jmp __epilogue_restores__ + ((18 - 2) * 2)
.LFE5:
	.size	JnbAudioInit, .-JnbAudioInit
	.section	.text.JnbAudioSfx,"ax",@progbits
.global	JnbAudioSfx
	.type	JnbAudioSfx, @function
JnbAudioSfx:
.LFB6:
.LVL133:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cpi r24,lo8(5)
	brsh .L63
	lds r25,effect_request
	cpi r25,lo8(-1)
	breq .L65
	cpi r24,lo8(2)
	breq .L65
	lds r25,effect_request
	cpi r25,lo8(2)
	breq .L63
	cpi r24,lo8(3)
	brlo .L63
.L65:
	sts effect_request,r24
.L63:
/* epilogue start */
	ret
.LFE6:
	.size	JnbAudioSfx, .-JnbAudioSfx
	.section	.text.JnbAudioMusic,"ax",@progbits
.global	JnbAudioMusic
	.type	JnbAudioMusic, @function
JnbAudioMusic:
.LFB7:
.LVL134:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cpi r24,lo8(3)
	brsh .L75
	sts song_request,r24
.L75:
/* epilogue start */
	ret
.LFE7:
	.size	JnbAudioMusic, .-JnbAudioMusic
	.section	.text.JnbAudioFillBorrow,"ax",@progbits
.global	JnbAudioFillBorrow
	.type	JnbAudioFillBorrow, @function
JnbAudioFillBorrow:
.LFB8:
.LVL135:
	ldi r27,0
	ldi r26,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 18) * 2)
1:
.LCFI4:
/* prologue: function */
/* frame size = 0 */
/* stack size = 18 */
.L__stack_usage = 18
	movw r28,r24
	lds r24,jnb_audio_loaded
.LVL136:
	tst r24
	brne .+2
	rjmp .L77
	lds r24,service_busy
	cpse r24,__zero_reg__
	rjmp .L77
	lds r25,jnb_audio_write
	in r24,0x1e
	subi r25,lo8(-(1))
	cp r25,r24
	brne .+2
	rjmp .L77
.LVL137:
.LBB100:
.LBB101:
	ldi r24,lo8(1)
	sts service_busy,r24
.LVL138:
.LBB102:
.LBB103:
	ldi r18,lo8(20)
	ldi r19,0
	movw r20,r28
	ldi r22,0
	ldi r23,lo8(-47)
	ldi r24,0
	call SpiRamReadInto
.LVL139:
.LBE103:
.LBE102:
	lds r24,effect_request
	cpi r24,lo8(5)
	brsh .L79
	lds r22,effect_request
	movw r24,r28
	adiw r24,9
	call select_stream
.LVL140:
	ldi r24,lo8(-1)
	sts effect_request,r24
.L79:
	lds r24,song_request
	cpi r24,lo8(3)
	brsh .L80
	lds r24,song_request
	ldd r25,Y+19
	cp r25,r24
	breq .L81
	lds r22,song_request
	subi r22,lo8(-(5))
	movw r24,r28
	call select_stream
.LVL141:
	lds r24,song_request
	std Y+19,r24
.L81:
	ldi r24,lo8(-1)
	sts song_request,r24
.L80:
.LBE101:
.LBE100:
	ldi r24,lo8(64)
	mov r14,r24
	clr r15
	inc r15
.LBB116:
.LBB114:
.LBB104:
.LBB105:
	ldi r16,lo8(-128)
.L93:
.LVL142:
.LBE105:
	in r17,0x1e
	ldd r24,Y+18
	subi r17,lo8(-(-1))
	sub r17,r24
.LVL143:
	brne .+2
	rjmp .L82
	cpi r17,lo8(65)
	brlo .L83
	ldi r17,lo8(64)
.LVL144:
.L83:
	cp r17,r14
	cpc __zero_reg__,r15
	breq .L84
	brlo .L84
	mov r17,r14
.LVL145:
.L84:
	ldi r18,0
	ldi r19,lo8(1)
	sub r18,r24
	sbc r19,__zero_reg__
.LVL146:
	cp r17,r18
	cpc __zero_reg__,r19
	breq .L85
	brlo .L85
	mov r17,r18
.LVL147:
.L85:
	lds r24,jnb_music_available
.LVL148:
	tst r24
	breq .L86
.LBB106:
	ld r20,Y
	ldd r21,Y+1
	ldd r22,Y+2
	ldd r23,Y+3
	ldd r24,Y+4
	ldd r25,Y+5
	ldd r26,Y+6
	ldd r27,Y+7
	cp r20,r24
	cpc r21,r25
	cpc r22,r26
	cpc r23,r27
	brne .L87
	ldd r22,Y+8
	movw r24,r28
	call select_stream
.LVL149:
.L87:
	ldd r24,Y+4
	ldd r25,Y+5
	ldd r26,Y+6
	ldd r27,Y+7
	ld r20,Y
	ldd r21,Y+1
	ldd r22,Y+2
	ldd r23,Y+3
	sub r24,r20
	sbc r25,r21
	sbc r26,r22
	sbc r27,r23
.LVL150:
/* Hand change: n <= 64. Any nonzero upper remainder byte is already >= n.
 * Collapse the 32-bit comparison without changing subtraction/wrap behavior. */
	or r25,r26
	or r25,r27
	brne .L86
	cp r24,r17
	brsh .L86
	mov r17,r24
.LVL151:
.L86:
.LBE106:
	ldd r4,Y+9
	ldd r5,Y+10
	ldd r6,Y+11
	ldd r7,Y+12
	ldd r8,Y+13
	ldd r9,Y+14
	ldd r10,Y+15
	ldd r11,Y+16
.LVL152:
	cp r4,r8
	cpc r5,r9
	cpc r6,r10
	cpc r7,r11
	breq .L88
.LBB107:
	movw r26,r10
	movw r24,r8
	sub r24,r4
	sbc r25,r5
	sbc r26,r6
	sbc r27,r7
.LVL153:
	or r25,r26
	or r25,r27
	brne .L88
	cp r24,r17
	brsh .L88
	mov r17,r24
.LVL154:
.L88:
.LBE107:
	ldd r12,Y+18
	mov r13,__zero_reg__
	movw r24,r12
	subi r24,lo8(-(jnb_audio_ring))
	sbci r25,hi8(-(jnb_audio_ring))
	movw r12,r24
.LVL155:
	mov r2,r17
	mov r3,__zero_reg__
	lds r24,jnb_music_available
	tst r24
	brne .+2
	rjmp .L94
.LBB108:
	ld r30,Y
	ldd r25,Y+1
	ldd r24,Y+2
.LVL156:
	movw r18,r2
	movw r20,r12
	mov r22,r30
	mov r23,r25
	call SpiRamReadInto
.LVL157:
	ld r24,Y
	ldd r25,Y+1
	ldd r26,Y+2
	ldd r27,Y+3
	add r24,r17
	adc r25,__zero_reg__
	adc r26,__zero_reg__
	adc r27,__zero_reg__
	st Y,r24
	std Y+1,r25
	std Y+2,r26
	std Y+3,r27
.L90:
.LBE108:
	cp r4,r8
	cpc r5,r9
	cpc r6,r10
	cpc r7,r11
	breq .L92
.LBB109:
	ldd r18,Y+9
	ldd r25,Y+10
	ldd r24,Y+11
.LVL158:
	mov r22,r18
	mov r23,r25
	call SpiRamSeqReadStart
.LVL159:
	mov r22,r17
	movw r24,r12
	call JnbMixSfxSamples
.LVL160:
	call SpiRamSeqReadEnd
.LVL161:
	ldd r24,Y+9
	ldd r25,Y+10
	ldd r26,Y+11
	ldd r27,Y+12
	add r24,r17
	adc r25,__zero_reg__
	adc r26,__zero_reg__
	adc r27,__zero_reg__
	std Y+9,r24
	std Y+10,r25
	std Y+11,r26
	std Y+12,r27
.LVL162:
.L92:
.LBE109:
	ldd r24,Y+18
	add r17,r24
	std Y+18,r17
	sts jnb_audio_write,r17
	sub r14,r2
	sbc r15,r3
.LVL163:
.LBE104:
	breq .+2
	rjmp .L93
.LVL164:
.L82:
.LBB111:
.LBB112:
	ldi r18,lo8(20)
	ldi r19,0
	movw r20,r28
	ldi r22,0
	ldi r23,lo8(-47)
	ldi r24,0
	call SpiRamWriteFrom
.LVL165:
.LBE112:
.LBE111:
	sts service_busy,__zero_reg__
.LVL166:
.L77:
/* epilogue start */
.LBE114:
.LBE116:
	in r28,__SP_L__
	in r29,__SP_H__
.LVL167:
	ldi r30, lo8(18)
	jmp __epilogue_restores__ + ((18 - 18) * 2)
.LVL168:
.L94:
/* Hand change: advance the silence destination once per sample, avoiding
 * repeated base+index address formation. Keep the zero-length behavior. */
	movw r30,r12
	mov r24,r17
	tst r24
	breq .Lsilence_done
.Lsilence_loop:
	st Z+,r16
	dec r24
	brne .Lsilence_loop
.Lsilence_done:
	rjmp .L90
.LFE8:
	.size	JnbAudioFillBorrow, .-JnbAudioFillBorrow
	.section	.text.JnbAudioFill,"ax",@progbits
.global	JnbAudioFill
	.type	JnbAudioFill, @function
JnbAudioFill:
.LFB9:
	ldi r26,lo8(20)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 2) * 2)
1:
.LCFI5:
/* prologue: function */
/* frame size = 20 */
/* stack size = 22 */
.L__stack_usage = 22
	movw r24,r28
	adiw r24,1
	call JnbAudioFillBorrow
.LVL172:
/* epilogue start */
	adiw r28,20
	ldi r30, lo8(2)
	jmp __epilogue_restores__ + ((18 - 2) * 2)
.LFE9:
	.size	JnbAudioFill, .-JnbAudioFill
	.section	.text.JnbAudioService,"ax",@progbits
.global	JnbAudioService
	.type	JnbAudioService, @function
JnbAudioService:
.LFB10:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,m18_loading_raster
	cpse r24,__zero_reg__
	rjmp .L106
	ldi r24,lo8(1)
	sts m18_loading_raster,r24
	call JnbAudioFill
.LVL173:
	sts m18_loading_raster,__zero_reg__
.L106:
/* epilogue start */
	ret
.LFE10:
	.size	JnbAudioService, .-JnbAudioService
	.section	.progmem.data.__c.1941,"a",@progbits
	.type	__c.1941, @object
	.size	__c.1941, 9
__c.1941:
	.string	"JNBAUD05"
	.text
.Letext0:
