/* Native AVR audio + ESP8266 UZMOD coprocessor client, compiled from audio/JnbAudio.c.
 * Maintained production assembly; no LTO or runtime C frontend. */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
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
	.section	.progmem.data.jnb_sfx_off,"a",@progbits
	.type	jnb_sfx_off, @object
	.size	jnb_sfx_off, 12
jnb_sfx_off:
	.word	28672
	.word	31232
	.word	-22856
	.word	-20794
	.word	-17814
	.word	-14618
	.section	.progmem.data.jnb_ad4_steps,"a",@progbits
	.type	jnb_ad4_steps, @object
	.size	jnb_ad4_steps, 16
jnb_ad4_steps:
	.byte	1
	.byte	2
	.byte	3
	.byte	4
	.byte	6
	.byte	9
	.byte	13
	.byte	18
	.byte	25
	.byte	35
	.byte	49
	.byte	68
	.byte	88
	.byte	106
	.byte	120
	.byte	127
	.section	.progmem.data.jnb_ad4_adj,"a",@progbits
	.type	jnb_ad4_adj, @object
	.size	jnb_ad4_adj, 8
jnb_ad4_adj:
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	0
	.byte	1
	.byte	2
	.byte	3
	.byte	4
	.section	.progmem.data.jnb_strip_src,"a",@progbits
	.type	jnb_strip_src, @object
	.size	jnb_strip_src, 8
jnb_strip_src:
	.word	3520
	.word	5632
	.word	7040
	.word	22528
	.section	.progmem.data.jnb_magic,"a",@progbits
	.type	jnb_magic, @object
	.size	jnb_magic, 8
jnb_magic:
	.byte	74
	.byte	78
	.byte	66
	.byte	65
	.byte	85
	.byte	68
	.byte	48
	.byte	54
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
	.section	.text.load_state,"ax",@progbits
	.type	load_state, @function
load_state:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r18,lo8(16)
	ldi r19,0
	movw r20,r24
	ldi r22,0
	ldi r23,lo8(-47)
	ldi r24,0
	call SpiRamReadInto
/* epilogue start */
	ret
	.size	load_state, .-load_state
	.section	.text.save_state,"ax",@progbits
	.type	save_state, @function
save_state:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r18,lo8(16)
	ldi r19,0
	movw r20,r24
	ldi r22,0
	ldi r23,lo8(-47)
	ldi r24,0
	call SpiRamWriteFrom
/* epilogue start */
	ret
	.size	save_state, .-save_state
	.section	.progmem.data.jnb_apu_start,"a",@progbits
	.type	jnb_apu_start, @object
	.size	jnb_apu_start, 34
jnb_apu_start:
	.byte	-90
	.byte	120
	.byte	24
	.byte	4
	.byte	2
	.byte	2
	.byte	1
	.byte	-69
	.byte	30
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	60
	.byte	0
	.byte	-26
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	-90
	.byte	121
	.byte	12
	.byte	17
	.byte	7
	.byte	0
	.byte	0
	.section	.progmem.data.jnb_cp_open,"a",@progbits
	.type	jnb_cp_open, @object
	.size	jnb_cp_open, 15
jnb_cp_open:
	.byte	-91
	.byte	1
	.byte	0
	.byte	0
	.byte	8
	.byte	0
	.byte	-100
	.byte	70
	.byte	2
	.byte	0
	.byte	0
	.byte	0
	.byte	8
	.byte	0
	.byte	-105
	.section	.progmem.data.jnb_fslot_hdr,"a",@progbits
	.type	jnb_fslot_hdr, @object
	.size	jnb_fslot_hdr, 6
jnb_fslot_hdr:
	.byte	-91
	.byte	83
	.byte	0
	.byte	4
	.byte	20
	.byte	0
	.section	.progmem.data.jnb_fslot_tail,"a",@progbits
	.type	jnb_fslot_tail, @object
	.size	jnb_fslot_tail, 19
jnb_fslot_tail:
	.byte	0
	.byte	0
	.byte	0
	.byte	74
	.byte	78
	.byte	66
	.byte	77
	.byte	79
	.byte	68
	.byte	48
	.byte	49
	.byte	0
	.byte	88
	.byte	1
	.byte	0
	.byte	8
	.byte	95
	.byte	-126
	.byte	-112
	.section	.progmem.data.jnb_fw_hdr,"a",@progbits
	.type	jnb_fw_hdr, @object
	.size	jnb_fw_hdr, 6
jnb_fw_hdr:
	.byte	-91
	.byte	81
	.byte	0
	.byte	4
	.byte	8
	.byte	2
	.section	.progmem.data.jnb_apu_ren,"a",@progbits
	.type	jnb_apu_ren, @object
	.size	jnb_apu_ren, 7
jnb_apu_ren:
	.byte	-90
	.byte	122
	.byte	4
	.byte	46
	.byte	0
	.byte	-1
	.byte	0
	.section	.progmem.data.jnb_cp_exit,"a",@progbits
	.type	jnb_cp_exit, @object
	.size	jnb_cp_exit, 3
jnb_cp_exit:
	.byte	-90
	.byte	-1
	.byte	0
	.section	.progmem.data.jnb_song_hdr,"a",@progbits
	.type	jnb_song_hdr, @object
	.size	jnb_song_hdr, 5
jnb_song_hdr:
	.byte	-90
	.byte	121
	.byte	6
	.byte	18
	.byte	4
	.section	.progmem.data.jnb_mod_tail,"a",@progbits
	.type	jnb_mod_tail, @object
	.size	jnb_mod_tail, 3
jnb_mod_tail:
	.byte	1
	.byte	-1
	.byte	0
	.section	.text.ring_free,"ax",@progbits
	.type	ring_free, @function
ring_free:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	in r24,0x1e
	lds r25,jnb_audio_write
	subi r24,lo8(-(-1))
	sub r24,r25
/* epilogue start */
	ret
	.size	ring_free, .-ring_free
	.section	.text.cp_vsync8,"ax",@progbits
	.type	cp_vsync8, @function
cp_vsync8:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	in r28,__SREG__
/* #APP */
 ;  50 "/home/datastream/toolchains/avr-gcc-7.3/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	call GetVsyncCounter
	out __SREG__,r28
/* epilogue start */
	pop r28
	ret
	.size	cp_vsync8, .-cp_vsync8
	.section	.text.cp_putc,"ax",@progbits
	.type	cp_putc, @function
cp_putc:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24
.L6:
	mov r24,r28
	call um_write
	tst r24
	breq .L6
/* epilogue start */
	pop r28
	ret
	.size	cp_putc, .-cp_putc
	.section	.text.cp_put_P,"ax",@progbits
	.type	cp_put_P, @function
cp_put_P:
	push r16
	push r17
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	mov r28,r22
	movw r16,r24
.L10:
	subi r28,1
	brcc .L11
/* epilogue start */
	pop r28
	pop r17
	pop r16
	ret
.L11:
	movw r30,r16
/* #APP */
 ;  118 "../audio/JnbAudio.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	rcall cp_putc
	subi r16,-1
	sbci r17,-1
	rjmp .L10
	.size	cp_put_P, .-cp_put_P
	.section	.text.cp_put_page,"ax",@progbits
	.type	cp_put_page, @function
cp_put_page:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	mov r29,r24
	mov r28,r25
	ldi r24,0
	rcall cp_putc
	mov r24,r29
	rcall cp_putc
	mov r24,r28
	rcall cp_putc
	ldi r24,0
	rcall cp_putc
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	cp_put_page, .-cp_put_page
	.section	.text.cp_getc,"ax",@progbits
	.type	cp_getc, @function
cp_getc:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	rcall cp_vsync8
	mov r28,r24
.L15:
	call UartReadChar
	sbrs r25,7
	rjmp .L13
	rcall cp_vsync8
	sub r24,r28
	cpi r24,lo8(30)
	brlo .L15
	ldi r24,lo8(-1)
	ldi r25,lo8(-1)
.L13:
/* epilogue start */
	pop r28
	ret
	.size	cp_getc, .-cp_getc
	.section	.text.cp_reset_ad,"ax",@progbits
	.type	cp_reset_ad, @function
cp_reset_ad:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	ldi r24,lo8(-128)
	st Z,r24
	std Z+1,__zero_reg__
	std Z+2,r24
	std Z+5,__zero_reg__
	std Z+6,__zero_reg__
	sts jnb_audio_decode_state,__zero_reg__
/* epilogue start */
	ret
	.size	cp_reset_ad, .-cp_reset_ad
	.section	.text.cp_enter_at,"ax",@progbits
	.type	cp_enter_at, @function
cp_enter_at:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	ldi r24,lo8(23)
	call JnbNetSetBaud
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_cp_exit)
	ldi r25,hi8(jnb_cp_exit)
	rcall cp_put_P
	ldi r24,lo8(2)
	ldi r25,0
	call WaitVsync
	ldi r24,0
	call JnbNetSetBaud
	ldi r24,lo8(24)
	sts 193,r24
	ldi r22,lo8(15)
	ldi r24,lo8(jnb_cp_open)
	ldi r25,hi8(jnb_cp_open)
	rcall cp_put_P
.L39:
	ldi r28,0
.L22:
	rcall cp_getc
	sbrc r25,7
	rjmp .L19
	cpi r24,lo8(129)
	breq .L20
.L24:
	ldi r28,lo8(1)
	cpi r24,lo8(166)
	brne .L39
	rjmp .L22
.L20:
	tst r28
	breq .L24
.L23:
	ldi r24,lo8(2)
	ldi r25,0
	call WaitVsync
	ldi r24,lo8(23)
	call JnbNetSetBaud
	ldi r24,lo8(1)
.L18:
/* epilogue start */
	pop r28
	ret
.L19:
	ldi r22,lo8(15)
	ldi r24,lo8(jnb_cp_open)
	ldi r25,hi8(jnb_cp_open)
	rcall cp_put_P
.L40:
	ldi r28,0
.L29:
	rcall cp_getc
	sbrc r25,7
	rjmp .L25
	cpi r24,lo8(129)
	brne .L26
	cpse r28,__zero_reg__
	rjmp .L23
.L26:
	ldi r28,lo8(1)
	cpi r24,lo8(166)
	brne .L40
	rjmp .L29
.L25:
	sts 193,__zero_reg__
	ldi r24,0
	rjmp .L18
	.size	cp_enter_at, .-cp_enter_at
	.section	.text.unlikely.cp_recv_a5,"ax",@progbits
	.type	cp_recv_a5, @function
cp_recv_a5:
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	mov r29,r24
.L44:
	rcall cp_getc
	sbrs r25,7
	rjmp .L42
.L61:
	ldi r24,0
	rjmp .L41
.L42:
	cpi r24,lo8(-91)
	brne .L44
	ldi r16,lo8(rcproam_vm_ram_tiles+768)
	ldi r17,hi8(rcproam_vm_ram_tiles+768)
	movw r14,r16
	ldi r28,lo8(6)
.L45:
	subi r28,lo8(-(-1))
	brne .L47
	lds r24,rcproam_vm_ram_tiles+772
	cpse r24,__zero_reg__
	rjmp .L61
	lds r15,rcproam_vm_ram_tiles+768
	lds r28,rcproam_vm_ram_tiles+771
	lds r24,rcproam_vm_ram_tiles+770
	sbrs r24,2
	subi r28,lo8(-(1))
.L51:
	cpse r28,__zero_reg__
	rjmp .L52
	ldi r24,lo8(1)
	cpse r15,r29
	rjmp .L61
.L41:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(6)
	jmp __epilogue_restores__ + ((18 - 6) * 2)
.L47:
	rcall cp_getc
	sbrc r25,7
	rjmp .L61
	movw r30,r14
	st Z+,r24
	movw r14,r30
	rjmp .L45
.L52:
	rcall cp_getc
	subi r28,lo8(-(-1))
	sbrc r25,7
	rjmp .L61
	movw r30,r16
	st Z+,r24
	movw r16,r30
	rjmp .L51
	.size	cp_recv_a5, .-cp_recv_a5
	.section	.text.unlikely.cp_send_fslot,"ax",@progbits
	.type	cp_send_fslot, @function
cp_send_fslot:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24
	ldi r22,lo8(6)
	ldi r24,lo8(jnb_fslot_hdr)
	ldi r25,hi8(jnb_fslot_hdr)
	rcall cp_put_P
	mov r24,r28
	rcall cp_putc
	ldi r22,lo8(19)
	ldi r24,lo8(jnb_fslot_tail)
	ldi r25,hi8(jnb_fslot_tail)
	rcall cp_put_P
/* epilogue start */
	pop r28
	ret
	.size	cp_send_fslot, .-cp_send_fslot
	.section	.text.cp_poll_tx,"ax",@progbits
	.type	cp_poll_tx, @function
cp_poll_tx:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r28,r24
	lds r17,uart_tx_tail
	lds r24,uart_tx_head
	subi r17,lo8(-(-1))
	sub r17,r24
	andi r17,lo8(63)
	rcall cp_vsync8
	mov r16,r24
	ldd r24,Y+5
	tst r24
	breq .L64
	ldd r24,Y+6
	mov r25,r16
	sub r25,r24
	cpi r25,lo8(12)
	brlo .L64
	std Y+5,__zero_reg__
	sts jnb_audio_decode_state,__zero_reg__
.L64:
	ldd r24,Y+9
	tst r24
	breq .L65
	cpi r17,lo8(44)
	brlo .L63
	ldi r22,lo8(34)
	ldi r24,lo8(jnb_apu_start)
	ldi r25,hi8(jnb_apu_start)
	rcall cp_put_P
	ldd r24,Y+14
	ldd r25,Y+15
	rcall cp_put_page
	ldd r24,Y+3
	rcall cp_putc
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_mod_tail)
	ldi r25,hi8(jnb_mod_tail)
	rcall cp_put_P
	std Y+9,__zero_reg__
.L63:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
.L65:
	lds r24,song_request
	cpi r24,lo8(3)
	brsh .L68
	cpi r17,lo8(10)
	brlo .L63
	lds r24,song_request
	ldd r25,Y+3
	cp r25,r24
	breq .L70
	lds r24,song_request
	std Y+3,r24
	ldi r22,lo8(5)
	ldi r24,lo8(jnb_song_hdr)
	ldi r25,hi8(jnb_song_hdr)
	rcall cp_put_P
	ldd r24,Y+3
	rcall cp_putc
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_fslot_tail)
	ldi r25,hi8(jnb_fslot_tail)
	rcall cp_put_P
.L70:
	ldi r24,lo8(-1)
	sts song_request,r24
	rjmp .L63
.L68:
	ldd r24,Y+5
	cpi r24,lo8(2)
	brsh .L63
	ldd r24,Y+4
	cpi r24,lo8(1)
	brne .L71
.L73:
	cpi r17,lo8(8)
	brlo .L63
	ldi r22,lo8(7)
	ldi r24,lo8(jnb_apu_ren)
	ldi r25,hi8(jnb_apu_ren)
	rcall cp_put_P
	std Y+6,r16
	ldd r24,Y+5
	subi r24,lo8(-(1))
	std Y+5,r24
	rjmp .L63
.L71:
	rcall ring_free
	cpi r24,lo8(64)
	brsh .L73
	rjmp .L63
	.size	cp_poll_tx, .-cp_poll_tx
	.section	.text.decode_ad4_nib,"ax",@progbits
	.type	decode_ad4_nib, @function
decode_ad4_nib:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r26,r24
	mov r20,r22
	andi r20,lo8(7)
	adiw r26,1
	ld r25,X
	sbiw r26,1
	mov r30,r25
	ldi r31,0
	subi r30,lo8(-(jnb_ad4_steps))
	sbci r31,hi8(-(jnb_ad4_steps))
/* #APP */
 ;  235 "../audio/JnbAudio.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	mov r18,r20
	lsl r18
	subi r18,lo8(-(1))
	mul r18,r30
	movw r18,r0
	clr __zero_reg__
	subi r18,-4
	sbci r19,-1
	ldi r24,3
	1:
	lsr r19
	ror r18
	dec r24
	brne 1b
	sbrc r18,7
	rjmp .L83
	tst r18
	breq .L84
.L78:
	ld r24,X
	sbrs r22,3
	rjmp .L79
	sub r24,r18
.L80:
	st X,r24
	mov r30,r20
	ldi r31,0
	subi r30,lo8(-(jnb_ad4_adj))
	sbci r31,hi8(-(jnb_ad4_adj))
/* #APP */
 ;  240 "../audio/JnbAudio.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	add r30,r25
	cpi r30,lo8(16)
	brlt .L81
	ldi r30,lo8(15)
.L81:
	sbrc r30,7
	ldi r30,0
.L82:
	adiw r26,1
	st X,r30
/* epilogue start */
	ret
.L83:
	ldi r18,lo8(127)
	rjmp .L78
.L84:
	ldi r18,lo8(1)
	rjmp .L78
.L79:
	add r24,r18
	rjmp .L80
	.size	decode_ad4_nib, .-decode_ad4_nib
	.section	.text.mix_sfx_span,"ax",@progbits
	.type	mix_sfx_span, @function
mix_sfx_span:
	push r14
	push r15
	push r16
	push r17
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	movw r16,r24
	movw r14,r22
	mov r28,r20
	movw r30,r24
	ldd r22,Z+10
	ldd r23,Z+11
	ldd r24,Z+12
	ldd r25,Z+13
	cp r22,r24
	cpc r23,r25
	breq .L85
	sub r24,r22
	sbc r25,r23
	cp r20,r24
	cpc __zero_reg__,r25
	breq .L87
	brlo .L87
	mov r28,r24
.L87:
	ldi r24,0
	call SpiRamSeqReadStart
	mov r22,r28
	movw r24,r14
	call JnbMixSfxSamples
	call SpiRamSeqReadEnd
	movw r30,r16
	ldd r20,Z+10
	ldd r21,Z+11
	add r20,r28
	adc r21,__zero_reg__
	std Z+11,r21
	std Z+10,r20
.L85:
/* epilogue start */
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	ret
	.size	mix_sfx_span, .-mix_sfx_span
	.section	.text.feed_coproc_rx_byte,"ax",@progbits
	.type	feed_coproc_rx_byte, @function
feed_coproc_rx_byte:
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	movw r28,r24
	lds r16,jnb_audio_decode_state
	cpse r16,__zero_reg__
	rjmp .L89
	ldi r16,lo8(1)
	cpi r22,lo8(-90)
	breq .L91
.L115:
	ldi r16,0
	rjmp .L91
.L89:
	cpi r16,lo8(1)
	brne .L92
	ldi r24,lo8(1)
	cpi r22,lo8(-16)
	breq .L93
	ldi r24,0
.L93:
	std Y+8,r24
	ldi r16,lo8(2)
.L91:
	sts jnb_audio_decode_state,r16
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(5)
	jmp __epilogue_restores__ + ((18 - 5) * 2)
.L92:
	cpi r16,lo8(2)
	brne .L94
	std Y+7,r22
	tst r22
	breq .L115
	ldd r24,Y+8
	tst r24
	breq .L96
	ldi r24,lo8(-4)
	add r24,r22
	cpi r22,lo8(5)
	brsh .L96
	ldi r24,0
.L96:
	std Y+8,r24
	ldi r16,lo8(3)
	rjmp .L91
.L94:
	mov r17,r22
	ldd r25,Y+7
	ldd r24,Y+8
	cp r24,r25
	brlo .L97
	andi r22,lo8(15)
	movw r24,r28
	rcall decode_ad4_nib
	mov r15,r24
	mov r22,r17
	swap r22
	andi r22,lo8(15)
	movw r24,r28
	rcall decode_ad4_nib
	lds r17,jnb_audio_write
	andi r17,lo8(-4)
	mov r30,r17
	ldi r31,0
	subi r30,lo8(-(jnb_audio_ring))
	sbci r31,hi8(-(jnb_audio_ring))
	mov r18,r15
	ldi r19,0
	ldd r20,Y+2
	add r20,r18
	mov r21,r19
	adc r21,__zero_reg__
	lsr r21
	ror r20
	st Z,r20
	std Z+1,r15
	add r18,r24
	adc r19,__zero_reg__
	lsr r19
	ror r18
	std Z+2,r18
	std Z+3,r24
	std Y+2,r24
	ldi r20,lo8(4)
	movw r22,r30
	movw r24,r28
	rcall mix_sfx_span
	subi r17,lo8(-(4))
	sts jnb_audio_write,r17
.L97:
	ldd r24,Y+7
	subi r24,lo8(-(-1))
	std Y+7,r24
	cpse r24,__zero_reg__
	rjmp .L91
	ldd r24,Y+8
	tst r24
	brne .+2
	rjmp .L115
	ldd r24,Y+5
	tst r24
	brne .+2
	rjmp .L115
	subi r24,lo8(-(-1))
	std Y+5,r24
	rjmp .L115
	.size	feed_coproc_rx_byte, .-feed_coproc_rx_byte
	.section	.text.JnbLoadAssets,"ax",@progbits
.global	JnbLoadAssets
	.type	JnbLoadAssets, @function
JnbLoadAssets:
	ldi r27,0
	ldi r26,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 14) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 14 */
.L__stack_usage = 14
	movw r10,r24
	movw r8,r22
	sts jnb_asset_error,__zero_reg__
	ldi r20,lo8(-16)
	ldi r21,0
	ldi r22,lo8(-1)
	ldi r23,0
	ldi r24,lo8(jnb_audio_ring)
	ldi r25,hi8(jnb_audio_ring)
	call memset
	call M18BootFsSharedSpiIdle
	call SpiRamInitGetSize
	sts jnb_ram_banks,r24
	cpi r24,lo8(2)
	brsh .+2
	rjmp .L133
	sts jnb_music_available,__zero_reg__
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18BootFsMount
	tst r24
	brne .+2
	rjmp .L134
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18BootFsOpenSelf
	tst r24
	brne .+2
	rjmp .L135
	ldi r22,lo8(121)
	ldi r23,0
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18BootFsSkipSectors
	tst r24
	brne .+2
	rjmp .L136
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSReadSector
	mov r7,r24
	cpse r24,__zero_reg__
	rjmp .L137
	ldi r30,lo8(jnb_magic)
	ldi r31,hi8(jnb_magic)
	ldi r24,lo8(rcproam_vm_ram_tiles+8)
	ldi r25,hi8(rcproam_vm_ram_tiles+8)
	ldi r26,lo8(rcproam_vm_ram_tiles)
	ldi r27,hi8(rcproam_vm_ram_tiles)
.L118:
	ld r19,X+
/* #APP */
 ;  319 "../audio/JnbAudio.c" 1
	lpm r18, Z
	
 ;  0 "" 2
/* #NOAPP */
	cpse r19,r18
	rjmp .L138
	adiw r30,1
	cp r24,r26
	cpc r25,r27
	brne .L118
	mov r15,__zero_reg__
	mov r14,__zero_reg__
	mov r13,__zero_reg__
	mov r12,__zero_reg__
	ldi r17,0
	ldi r16,0
	ldi r24,lo8(7)
	mov r6,r24
.L129:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSNextSector
	cpse r24,__zero_reg__
	rjmp .L139
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSReadSector
	mov r29,r24
	cpse r24,__zero_reg__
	rjmp .L140
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	ldi r30,lo8(rcproam_vm_ram_tiles)
	ldi r31,hi8(rcproam_vm_ram_tiles)
.L119:
	ld r18,Z+
	add r12,r18
	adc r13,__zero_reg__
	cp r24,r30
	cpc r25,r31
	brne .L119
	mov r28,r14
	cpi r28,lo8(92)
	brsh .L120
	cpi r28,lo8(45)
	breq .L141
	ldi r19,0
	cpi r28,lo8(91)
	brne .L121
.L141:
	ldi r19,lo8(96)
.L121:
	ldi r30,lo8(rcproam_vm_ram_tiles)
	ldi r31,hi8(rcproam_vm_ram_tiles)
	ldi r18,0
.L124:
	ld r24,Z
	ldd r25,Z+1
	tst r19
	breq .L122
	cp r18,r19
	brsh .L123
.L122:
	cp r24,r8
	cpc r25,r9
	brlo .+2
	rjmp .L144
	movw r20,r24
	andi r20,7
	clr r21
	or r20,r21
	breq .+2
	rjmp .L144
.L123:
	add r24,r10
	adc r25,r11
	st Z+,r24
	st Z+,r25
	ldi r24,lo8(1)
	add r24,r18
	cpi r18,lo8(-1)
	brne .L145
.L120:
	call M18BootFsSpiRamEarlySetup
	ldi r18,0
	ldi r19,lo8(2)
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	movw r22,r16
	mov r24,r7
	call SpiRamWriteFrom
	subi r17,-2
	cpi r28,lo8(45)
	brne .+2
	rjmp .L146
	cpi r28,lo8(91)
	brne .L126
	lds r29,jnb_ram_banks
	subi r29,lo8(-(-1))
	ldi r16,0
	ldi r17,lo8(-48)
.L127:
	mov r7,r29
	rjmp .L125
.L145:
	mov r18,r24
	rjmp .L124
.L126:
	cpi r28,lo8(113)
	brne .+2
	rjmp .L147
	cpi r28,lo8(120)
	brsh .+2
	rjmp .L125
.L128:
	ldi r24,-1
	sub r14,r24
	sbc r15,r24
	ldi r24,-98
	cp r14,r24
	cpc r15,__zero_reg__
	breq .+2
	rjmp .L129
	ldi r24,-126
	cp r12,r24
	ldi r24,-85
	cpc r13,r24
	breq .+2
	rjmp .L148
	ldi r20,lo8(16)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles+800)
	ldi r25,hi8(rcproam_vm_ram_tiles+800)
	call memset
	rcall cp_sync_uzmod_flash.constprop.2
	tst r24
	breq .L130
	ldi r24,lo8(1)
	sts jnb_music_available,r24
.L130:
	ldi r24,lo8(rcproam_vm_ram_tiles+800)
	ldi r25,hi8(rcproam_vm_ram_tiles+800)
	rcall cp_reset_ad
	ldi r20,lo8(120)
	ldi r21,0
	ldi r22,lo8(7)
	ldi r23,0
	ldi r24,lo8(jnb_audio_ring+120)
	ldi r25,hi8(jnb_audio_ring+120)
	call memset
	call M18BootFsSpiRamEarlySetup
	lds r24,jnb_music_available
	sts rcproam_vm_ram_tiles+804,r24
	sts rcproam_vm_ram_tiles+809,r24
	ldi r24,lo8(rcproam_vm_ram_tiles+800)
	ldi r25,hi8(rcproam_vm_ram_tiles+800)
	rcall save_state
	ldi r16,lo8(jnb_strip_src)
	ldi r17,hi8(jnb_strip_src)
	ldi r28,0
	ldi r29,lo8(96)
.L131:
	movw r30,r16
/* #APP */
 ;  364 "../audio/JnbAudio.c" 1
	lpm r22, Z+
	lpm r23, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldi r18,lo8(-64)
	ldi r19,lo8(2)
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r24,0
	call SpiRamReadInto
	ldi r18,lo8(-64)
	ldi r19,lo8(2)
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	movw r22,r28
	ldi r24,0
	call SpiRamWriteFrom
	subi r28,64
	sbci r29,-3
	subi r16,-2
	sbci r17,-1
	cp r28,__zero_reg__
	ldi r24,107
	cpc r29,r24
	brne .L131
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call JnbBuildEdgeCache
	ldi r24,lo8(1)
.L116:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(14)
	jmp __epilogue_restores__ + ((18 - 14) * 2)
.L146:
	ldi r17,0
	ldi r16,0
	clr r7
	inc r7
.L125:
	movw r30,r14
	subi r30,lo8(-(jnb_audio_ring))
	sbci r31,hi8(-(jnb_audio_ring))
	st Z,r6
	rjmp .L128
.L133:
	ldi r24,lo8(1)
.L117:
	sts jnb_asset_error,r24
	ldi r24,0
	rjmp .L116
.L134:
	ldi r24,lo8(2)
	rjmp .L117
.L135:
	ldi r24,lo8(3)
	rjmp .L117
.L136:
	ldi r24,lo8(4)
	rjmp .L117
.L137:
	ldi r24,lo8(5)
	rjmp .L117
.L138:
	ldi r24,lo8(6)
	rjmp .L117
.L139:
	ldi r24,lo8(12)
	rjmp .L117
.L140:
	ldi r24,lo8(7)
	rjmp .L117
.L144:
	ldi r24,lo8(8)
	rjmp .L117
.L148:
	ldi r24,lo8(10)
	rjmp .L117
.L147:
	ldi r16,0
	ldi r17,lo8(112)
	rjmp .L127
	.size	JnbLoadAssets, .-JnbLoadAssets
	.section	.text.JnbAudioInit,"ax",@progbits
.global	JnbAudioInit
	.type	JnbAudioInit, @function
JnbAudioInit:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r20,0
	ldi r21,lo8(1)
	ldi r22,lo8(-128)
	ldi r23,0
	ldi r24,lo8(jnb_audio_ring)
	ldi r25,hi8(jnb_audio_ring)
	call memset
	out 0x1e,__zero_reg__
	ldi r24,lo8(-128)
	out 0x2a,r24
	out 0x2b,__zero_reg__
	lds r24,jnb_music_available
	cpse r24,__zero_reg__
	ldi r24,lo8(-64)
.L160:
	sts jnb_audio_write,r24
	sts jnb_audio_underruns,__zero_reg__
	ldi r24,lo8(1)
	sts jnb_audio_loaded,r24
	rcall JnbAudioFill
/* epilogue start */
	ret
	.size	JnbAudioInit, .-JnbAudioInit
	.section	.text.JnbAudioSfx,"ax",@progbits
.global	JnbAudioSfx
	.type	JnbAudioSfx, @function
JnbAudioSfx:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cpi r24,lo8(5)
	brsh .L162
	lds r25,effect_request
	cpi r25,lo8(-1)
	breq .L164
	cpi r24,lo8(2)
	breq .L164
	lds r25,effect_request
	cpi r25,lo8(2)
	breq .L162
	cpi r24,lo8(3)
	brlo .L162
.L164:
	sts effect_request,r24
.L162:
/* epilogue start */
	ret
	.size	JnbAudioSfx, .-JnbAudioSfx
	.section	.text.JnbAudioMusic,"ax",@progbits
.global	JnbAudioMusic
	.type	JnbAudioMusic, @function
JnbAudioMusic:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cpi r24,lo8(3)
	brsh .L174
	sts song_request,r24
.L174:
/* epilogue start */
	ret
	.size	JnbAudioMusic, .-JnbAudioMusic
	.section	.text.JnbAudioFillBorrow,"ax",@progbits
.global	JnbAudioFillBorrow
	.type	JnbAudioFillBorrow, @function
JnbAudioFillBorrow:
	ldi r27,0
	ldi r26,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 7) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 7 */
.L__stack_usage = 7
	lds r18,jnb_audio_loaded
	tst r18
	brne .+2
	rjmp .L176
	lds r18,service_busy
	cpse r18,__zero_reg__
	rjmp .L176
	movw r28,r24
	ldi r24,lo8(1)
	sts service_busy,r24
	movw r24,r28
	rcall load_state
	lds r24,effect_request
	cpi r24,lo8(5)
	brsh .L178
	lds r18,effect_request
	ldi r19,0
	lsl r18
	rol r19
	movw r30,r18
	subi r30,lo8(-(jnb_sfx_off))
	sbci r31,hi8(-(jnb_sfx_off))
/* #APP */
 ;  267 "../audio/JnbAudio.c" 1
	lpm r24, Z+
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+11,r25
	std Y+10,r24
	movw r30,r18
	subi r30,lo8(-(jnb_sfx_off+2))
	sbci r31,hi8(-(jnb_sfx_off+2))
/* #APP */
 ;  268 "../audio/JnbAudio.c" 1
	lpm r24, Z+
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+13,r25
	std Y+12,r24
	ldi r24,lo8(-1)
	sts effect_request,r24
.L178:
	ldd r24,Y+4
	clr r13
	dec r13
	tst r24
	breq .L187
	cpi r24,lo8(1)
	breq .L180
.L197:
	ldi r24,lo8(32)
	mov r13,r24
.L187:
	lds r17,jnb_audio_write
	in r24,0x1e
	mov r18,r17
	sub r18,r24
	cp r18,r13
	brsh .L184
	mov r16,r13
	sub r16,r18
	mov r24,r17
	neg r24
	tst r24
	breq .L185
	cp r24,r16
	brsh .L185
	mov r16,r24
.L185:
	mov r24,r17
	ldi r25,0
	movw r18,r24
	subi r18,lo8(-(jnb_audio_ring))
	sbci r19,hi8(-(jnb_audio_ring))
	movw r14,r18
	mov r20,r16
	ldi r21,0
	ldi r22,lo8(-128)
	ldi r23,0
	movw r24,r18
	call memset
	mov r20,r16
	movw r22,r14
	movw r24,r28
	rcall mix_sfx_span
	add r17,r16
	sts jnb_audio_write,r17
	rjmp .L187
.L181:
	call UartReadChar
	sbrc r25,7
	rjmp .L183
	mov r22,r24
	movw r24,r28
	rcall feed_coproc_rx_byte
.L180:
	rcall ring_free
	cpi r24,lo8(4)
	brsh .L181
.L183:
	movw r24,r28
	rcall cp_poll_tx
	rjmp .L197
.L184:
	movw r24,r28
	rcall save_state
	sts service_busy,__zero_reg__
.L176:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(7)
	jmp __epilogue_restores__ + ((18 - 7) * 2)
	.size	JnbAudioFillBorrow, .-JnbAudioFillBorrow
	.section	.text.JnbAudioFill,"ax",@progbits
.global	JnbAudioFill
	.type	JnbAudioFill, @function
JnbAudioFill:
	ldi r26,lo8(16)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 2) * 2)
1:
/* prologue: function */
/* frame size = 16 */
/* stack size = 18 */
.L__stack_usage = 18
	movw r24,r28
	adiw r24,1
	rcall JnbAudioFillBorrow
/* epilogue start */
	adiw r28,16
	ldi r30, lo8(2)
	jmp __epilogue_restores__ + ((18 - 2) * 2)
	.size	JnbAudioFill, .-JnbAudioFill
	.section	.text.JnbAudioService,"ax",@progbits
.global	JnbAudioService
	.type	JnbAudioService, @function
JnbAudioService:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,m18_loading_raster
	cpse r24,__zero_reg__
	rjmp .L199
	ldi r24,lo8(1)
	sts m18_loading_raster,r24
	rcall JnbAudioFill
	sts m18_loading_raster,__zero_reg__
.L199:
/* epilogue start */
	ret
	.size	JnbAudioService, .-JnbAudioService
	.section	.text.JnbAudioCoproc,"ax",@progbits
.global	JnbAudioCoproc
	.type	JnbAudioCoproc, @function
JnbAudioCoproc:
	ldi r26,lo8(16)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 4) * 2)
1:
/* prologue: function */
/* frame size = 16 */
/* stack size = 20 */
.L__stack_usage = 20
	lds r25,jnb_music_available
	tst r25
	breq .L201
	mov r16,r22
	mov r17,r24
	movw r24,r28
	adiw r24,1
	rcall load_state
	cpse r17,__zero_reg__
	rjmp .L203
	movw r24,r28
	adiw r24,1
	rcall cp_poll_tx
.L204:
	movw r24,r28
	adiw r24,1
	rcall save_state
.L201:
/* epilogue start */
	adiw r28,16
	ldi r30, lo8(4)
	jmp __epilogue_restores__ + ((18 - 4) * 2)
.L203:
	cpi r17,lo8(1)
	brne .L205
	mov r22,r16
	movw r24,r28
	adiw r24,1
	rcall feed_coproc_rx_byte
	rjmp .L204
.L205:
	ldd r16,Y+5
	movw r24,r28
	adiw r24,1
	rcall cp_reset_ad
	std Y+5,__zero_reg__
	cpi r17,lo8(2)
	brne .L206
	cpi r16,lo8(1)
	brne .L204
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_cp_exit)
	ldi r25,hi8(jnb_cp_exit)
	rcall cp_put_P
	ldi r24,lo8(2)
	ldi r25,0
	call WaitVsync
	rjmp .L204
.L206:
	cpi r17,lo8(4)
	brne .L208
	cbi 0xa,3
	ldi r24,lo8(24)
	sts 193,r24
	ldi r24,lo8(1)
	std Y+5,r24
.L219:
	std Y+10,r24
	rjmp .L204
.L208:
	ldi r24,lo8(2)
	cpi r17,lo8(3)
	breq .L209
	rcall cp_enter_at
	tst r24
	breq .L204
	ldi r24,lo8(1)
.L209:
	std Y+5,r24
	ldi r24,lo8(1)
	rjmp .L219
	.size	JnbAudioCoproc, .-JnbAudioCoproc
	.section	.text.unlikely.cp_sync_uzmod_flash.constprop.2,"ax",@progbits
	.type	cp_sync_uzmod_flash.constprop.2, @function
cp_sync_uzmod_flash.constprop.2:
	push r10
	push r11
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 9 */
.L__stack_usage = 9
	rcall cp_enter_at
	tst r24
	breq .L220
	ldi r24,0
	rcall cp_send_fslot
	ldi r24,lo8(-47)
	rcall cp_recv_a5
	cpse r24,__zero_reg__
	rjmp .L222
.L224:
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_cp_exit)
	ldi r25,hi8(jnb_cp_exit)
	rcall cp_put_P
	sts 193,__zero_reg__
	ldi r24,0
.L220:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r11
	pop r10
	ret
.L222:
	lds r16,rcproam_vm_ram_tiles+773
	lds r17,rcproam_vm_ram_tiles+773+1
	sts rcproam_vm_ram_tiles+814+1,r17
	sts rcproam_vm_ram_tiles+814,r16
	lds r24,rcproam_vm_ram_tiles+768
	cpi r24,lo8(1)
	brne .L223
.L227:
	ldi r24,lo8(1)
	rjmp .L220
.L223:
	cpi r24,lo8(2)
	brne .L224
	ldi r28,lo8(84)
	ldi r29,0
	ldi r18,lo8(7)
	mov r13,r18
.L226:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSNextSector
	cpse r24,__zero_reg__
	rjmp .L224
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSReadSector
	cpse r24,__zero_reg__
	rjmp .L224
	ldi r22,lo8(6)
	ldi r24,lo8(jnb_fw_hdr)
	ldi r25,hi8(jnb_fw_hdr)
	rcall cp_put_P
	movw r24,r16
	rcall cp_put_page
	ldi r24,lo8(2)
	ldi r25,0
	rcall cp_put_page
	ldi r24,lo8(rcproam_vm_ram_tiles)
	mov r14,r24
	ldi r24,hi8(rcproam_vm_ram_tiles)
	mov r15,r24
	ldi r25,lo8(rcproam_vm_ram_tiles+512)
	mov r10,r25
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	mov r11,r25
.L225:
	movw r30,r14
	ld r24,Z+
	movw r14,r30
	rcall cp_putc
	cp r10,r14
	cpc r11,r15
	brne .L225
	ldi r24,lo8(-126)
	rcall cp_recv_a5
	tst r24
	brne .+2
	rjmp .L224
	subi r16,-2
	sbci r17,-1
	movw r30,r28
	subi r30,lo8(-(jnb_audio_ring))
	sbci r31,hi8(-(jnb_audio_ring))
	st Z,r13
	adiw r28,1
	cp r28,__zero_reg__
	ldi r31,1
	cpc r29,r31
	brne .L226
	ldi r24,lo8(1)
	rcall cp_send_fslot
	ldi r24,lo8(-47)
	rcall cp_recv_a5
	tst r24
	brne .+2
	rjmp .L224
	lds r24,rcproam_vm_ram_tiles+768
	cpi r24,lo8(5)
	breq .+2
	rjmp .L224
	rjmp .L227
	.size	cp_sync_uzmod_flash.constprop.2, .-cp_sync_uzmod_flash.constprop.2
.global __do_copy_data
.global __do_clear_bss
