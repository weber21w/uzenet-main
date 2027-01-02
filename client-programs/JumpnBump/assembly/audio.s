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
	.comm	jnb_audio_write,1,1
	.comm	jnb_audio_wraps,1,1
	.comm	jnb_tx_busy,1,1
	.section	.data.effect_request,"aw",@progbits
	.type	effect_request, @object
	.size	effect_request, 1
effect_request:
	.byte	-1
	.section	.data.effect_gain,"aw",@progbits
	.type	effect_gain, @object
	.size	effect_gain, 1
effect_gain:
	.byte	96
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
	.section	.bss.sfx_active,"aw",@nobits
	.type	sfx_active, @object
	.size	sfx_active, 1
sfx_active:
	.zero	1
	.section	.text.ring_fill,"ax",@progbits
	.type	ring_fill, @function
ring_fill:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	add r22,r24
.L2:
	mov r30,r24
	ldi r31,0
	subi r30,lo8(-(jnb_audio_ring))
	sbci r31,hi8(-(jnb_audio_ring))
	st Z,r20
	subi r24,lo8(-(1))
	cpse r24,r22
	rjmp .L2
/* epilogue start */
	ret
	.size	ring_fill, .-ring_fill
	.section	.text.load_state,"ax",@progbits
	.type	load_state, @function
load_state:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r18,lo8(10)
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
	ldi r18,lo8(10)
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
	.size	jnb_apu_start, 40
jnb_apu_start:
	.byte	-91
	.byte	120
	.byte	0
	.byte	5
	.byte	24
	.byte	0
	.byte	4
	.byte	2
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
	.byte	-91
	.byte	121
	.byte	0
	.byte	5
	.byte	12
	.byte	0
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
	.byte	55
	.byte	-115
	.byte	4
	.byte	0
	.byte	1
	.byte	4
	.byte	14
	.byte	0
	.byte	-83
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
	.section	.progmem.data.jnb_cp_exit,"a",@progbits
	.type	jnb_cp_exit, @object
	.size	jnb_cp_exit, 3
jnb_cp_exit:
	.byte	-90
	.byte	-1
	.byte	0
	.section	.progmem.data.jnb_song_hdr,"a",@progbits
	.type	jnb_song_hdr, @object
	.size	jnb_song_hdr, 8
jnb_song_hdr:
	.byte	-91
	.byte	121
	.byte	0
	.byte	5
	.byte	6
	.byte	0
	.byte	18
	.byte	4
	.section	.progmem.data.jnb_mod_tail,"a",@progbits
	.type	jnb_mod_tail, @object
	.size	jnb_mod_tail, 3
jnb_mod_tail:
	.byte	1
	.byte	-1
	.byte	0
	.section	.text.cp_pa7,"ax",@progbits
	.type	cp_pa7, @function
cp_pa7:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cbi 0x2,7
	tst r24
	breq .L7
	sbi 0x1,7
	ret
.L7:
	cbi 0x1,7
/* epilogue start */
	ret
	.size	cp_pa7, .-cp_pa7
	.section	.text.cp_tx,"ax",@progbits
	.type	cp_tx, @function
cp_tx:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24
.L10:
	mov r24,r28
	call jnb_tx_put
	tst r24
	breq .L10
/* epilogue start */
	pop r28
	ret
	.size	cp_tx, .-cp_tx
	.section	.text.cp_tx_P,"ax",@progbits
	.type	cp_tx_P, @function
cp_tx_P:
	push r16
	push r17
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	mov r28,r22
	movw r16,r24
.L14:
	subi r28,1
	brcc .L15
/* epilogue start */
	pop r28
	pop r17
	pop r16
	ret
.L15:
	movw r30,r16
/* #APP */
 ;  119 "../audio/JnbAudio.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	rcall cp_tx
	subi r16,-1
	sbci r17,-1
	rjmp .L14
	.size	cp_tx_P, .-cp_tx_P
	.section	.text.cp_tx_page,"ax",@progbits
	.type	cp_tx_page, @function
cp_tx_page:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	mov r29,r24
	mov r28,r25
	ldi r24,0
	rcall cp_tx
	mov r24,r29
	rcall cp_tx
	mov r24,r28
	rcall cp_tx
	ldi r24,0
	rcall cp_tx
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	cp_tx_page, .-cp_tx_page
	.section	.text.cp_rx_boot,"ax",@progbits
	.type	cp_rx_boot, @function
cp_rx_boot:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	call GetVsyncCounter
	mov r28,r24
.L19:
	call UartReadChar
	sbrs r25,7
	rjmp .L17
	call GetVsyncCounter
	sub r24,r28
	cpi r24,lo8(45)
	brlo .L19
	ldi r24,lo8(-1)
	ldi r25,lo8(-1)
.L17:
/* epilogue start */
	pop r28
	ret
	.size	cp_rx_boot, .-cp_rx_boot
	.section	.text.cp_enter_at,"ax",@progbits
	.type	cp_enter_at, @function
cp_enter_at:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	sts 193,__zero_reg__
	cbi 0xb,1
	sbi 0xa,1
	ldi r24,lo8(-27)
	ldi r25,lo8(83)
/* #APP */
 ;  105 "/home/datastream/toolchains/avr-gcc-7.3/avr/include/util/delay_basic.h" 1
	1: sbiw r24,1
	brne 1b
 ;  0 "" 2
/* #NOAPP */
	ldi r24,0
	call JnbNetSetBaud
	ldi r24,lo8(1)
	ldi r25,0
	call WaitVsync
	ldi r24,lo8(24)
	sts 193,r24
	ldi r22,lo8(15)
	ldi r24,lo8(jnb_cp_open)
	ldi r25,hi8(jnb_cp_open)
	rcall cp_tx_P
.L33:
	ldi r28,0
.L26:
	rcall cp_rx_boot
	sbrc r25,7
	rjmp .L22
	cpi r24,lo8(-127)
	brne .L23
	tst r28
	breq .L23
	rcall cp_rx_boot
	ldi r24,lo8(3)
	ldi r25,0
	call WaitVsync
	ldi r24,lo8(11)
	call JnbNetSetBaud
.L21:
	mov r24,r28
/* epilogue start */
	pop r28
	ret
.L23:
	ldi r28,lo8(1)
	cpi r24,lo8(-90)
	brne .L33
	rjmp .L26
.L22:
	sts 193,__zero_reg__
	ldi r28,0
	rjmp .L21
	.size	cp_enter_at, .-cp_enter_at
	.section	.text.unlikely.cp_read_n,"ax",@progbits
	.type	cp_read_n, @function
cp_read_n:
	push r16
	push r17
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	mov r28,r24
	ldi r16,lo8(rcproam_vm_ram_tiles+768)
	ldi r17,hi8(rcproam_vm_ram_tiles+768)
.L35:
	cpse r28,__zero_reg__
	rjmp .L37
	ldi r24,lo8(1)
.L34:
/* epilogue start */
	pop r28
	pop r17
	pop r16
	ret
.L37:
	rcall cp_rx_boot
	subi r28,lo8(-(-1))
	sbrc r25,7
	rjmp .L38
	movw r30,r16
	st Z+,r24
	movw r16,r30
	rjmp .L35
.L38:
	ldi r24,0
	rjmp .L34
	.size	cp_read_n, .-cp_read_n
	.section	.text.unlikely.cp_recv_a5,"ax",@progbits
	.type	cp_recv_a5, @function
cp_recv_a5:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24
.L42:
	rcall cp_rx_boot
	sbrs r25,7
	rjmp .L40
.L43:
	ldi r24,0
.L39:
/* epilogue start */
	pop r28
	ret
.L40:
	cpi r24,lo8(-91)
	brne .L42
	ldi r24,lo8(5)
	rcall cp_read_n
	tst r24
	breq .L43
	lds r24,rcproam_vm_ram_tiles+768
	cpse r24,r28
	rjmp .L43
	lds r24,rcproam_vm_ram_tiles+771
	rcall cp_read_n
	rjmp .L39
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
	rcall cp_tx_P
	mov r24,r28
	rcall cp_tx
	ldi r22,lo8(19)
	ldi r24,lo8(jnb_fslot_tail)
	ldi r25,hi8(jnb_fslot_tail)
	rcall cp_tx_P
/* epilogue start */
	pop r28
	ret
	.size	cp_send_fslot, .-cp_send_fslot
	.section	.text.cp_start,"ax",@progbits
	.type	cp_start, @function
cp_start:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24
	std Y+1,r22
	ldi r24,lo8(1)
	rcall cp_pa7
	ldi r22,lo8(40)
	ldi r24,lo8(jnb_apu_start)
	ldi r25,hi8(jnb_apu_start)
	rcall cp_tx_P
	ldd r24,Y+8
	ldd r25,Y+9
	rcall cp_tx_page
	ld r24,Y
	rcall cp_tx
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_mod_tail)
	ldi r25,hi8(jnb_mod_tail)
	rcall cp_tx_P
	lds r24,jnb_audio_write
	out 0x21,r24
	ldi r24,lo8(5)
	out 0x2b,r24
	sts jnb_tx_busy,__zero_reg__
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	cp_start, .-cp_start
	.section	.text.mix_sfx_wrap,"ax",@progbits
	.type	mix_sfx_wrap, @function
mix_sfx_wrap:
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	movw r16,r24
	mov r15,r22
	mov r29,r20
.L51:
	movw r30,r16
	ldd r22,Z+4
	ldd r23,Z+5
	ldd r24,Z+6
	ldd r25,Z+7
	tst r29
	breq .L56
	cp r22,r24
	cpc r23,r25
	brne .L57
.L56:
	ldi r18,lo8(1)
	cp r22,r24
	cpc r23,r25
	brne .L58
	ldi r18,0
.L58:
	sts sfx_active,r18
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(5)
	jmp __epilogue_restores__ + ((18 - 5) * 2)
.L57:
	mov r18,r15
	neg r18
	mov r28,r29
	tst r18
	breq .L52
	cp r18,r29
	brsh .L52
	mov r28,r18
.L52:
	sub r24,r22
	sbc r25,r23
	mov r18,r25
	clr r19
	or r18,r19
	brne .L54
	cp r24,r28
	brsh .L54
	mov r28,r24
.L54:
	ldi r24,0
	call SpiRamSeqReadStart
	mov r24,r15
	ldi r25,0
	mov r22,r28
	subi r24,lo8(-(jnb_audio_ring))
	sbci r25,hi8(-(jnb_audio_ring))
	call JnbMixSfxSamples
	call SpiRamSeqReadEnd
	movw r30,r16
	ldd r24,Z+4
	ldd r25,Z+5
	add r24,r28
	adc r25,__zero_reg__
	std Z+5,r25
	std Z+4,r24
	add r15,r28
	sub r29,r28
	rjmp .L51
	.size	mix_sfx_wrap, .-mix_sfx_wrap
	.section	.text.JnbLoadAssets,"ax",@progbits
.global	JnbLoadAssets
	.type	JnbLoadAssets, @function
JnbLoadAssets:
	ldi r27,0
	ldi r26,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 13) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 13 */
.L__stack_usage = 13
	movw r10,r24
	movw r8,r22
	sts jnb_asset_error,__zero_reg__
	ldi r20,lo8(-1)
	ldi r22,lo8(-16)
	ldi r24,0
	rcall ring_fill
	call M18BootFsSharedSpiIdle
	call SpiRamInitGetSize
	sts jnb_ram_banks,r24
	cpi r24,lo8(2)
	brsh .+2
	rjmp .L64
	sts jnb_music_available,__zero_reg__
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18BootFsMount
	tst r24
	brne .+2
	rjmp .L64
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18BootFsOpenSelf
	tst r24
	brne .+2
	rjmp .L64
	ldi r22,lo8(121)
	ldi r23,0
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18BootFsSkipSectors
	tst r24
	brne .+2
	rjmp .L64
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSReadSector
	mov r28,r24
	cpse r24,__zero_reg__
	rjmp .L64
	ldi r30,lo8(jnb_magic)
	ldi r31,hi8(jnb_magic)
	ldi r26,lo8(rcproam_vm_ram_tiles)
	ldi r27,hi8(rcproam_vm_ram_tiles)
.L65:
	ld r25,X+
/* #APP */
 ;  266 "../audio/JnbAudio.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	cpse r25,r24
	rjmp .L64
	adiw r30,1
	ldi r24,hi8(rcproam_vm_ram_tiles+8)
	cpi r26,lo8(rcproam_vm_ram_tiles+8)
	cpc r27,r24
	brne .L65
	mov r15,__zero_reg__
	mov r14,__zero_reg__
	mov r13,__zero_reg__
	mov r12,__zero_reg__
	ldi r17,0
	ldi r16,0
	ldi r24,lo8(7)
	mov r7,r24
.L74:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSNextSector
	cpse r24,__zero_reg__
	rjmp .L64
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSReadSector
	cpse r24,__zero_reg__
	rjmp .L64
	ldi r30,lo8(rcproam_vm_ram_tiles)
	ldi r31,hi8(rcproam_vm_ram_tiles)
.L66:
	ld r24,Z+
	add r12,r24
	adc r13,__zero_reg__
	ldi r24,hi8(rcproam_vm_ram_tiles+512)
	cpi r30,lo8(rcproam_vm_ram_tiles+512)
	cpc r31,r24
	brne .L66
	mov r29,r14
	cpi r29,lo8(92)
	brsh .L67
	cpi r29,lo8(45)
	breq .L77
	ldi r19,0
	cpi r29,lo8(91)
	brne .L68
.L77:
	ldi r19,lo8(96)
.L68:
	ldi r30,lo8(rcproam_vm_ram_tiles)
	ldi r31,hi8(rcproam_vm_ram_tiles)
	ldi r18,0
.L71:
	ld r24,Z
	ldd r25,Z+1
	tst r19
	breq .L69
	cp r18,r19
	brsh .L70
.L69:
	cp r24,r8
	cpc r25,r9
	brlo .+2
	rjmp .L64
	movw r20,r24
	andi r20,7
	clr r21
	or r20,r21
	breq .+2
	rjmp .L64
.L70:
	add r24,r10
	adc r25,r11
	st Z+,r24
	st Z+,r25
	ldi r24,lo8(1)
	add r24,r18
	cpi r18,lo8(-1)
	breq .+2
	rjmp .L79
.L67:
	call M18BootFsSpiRamEarlySetup
	ldi r18,0
	ldi r19,lo8(2)
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	movw r22,r16
	mov r24,r28
	call SpiRamWriteFrom
	subi r17,-2
	cpi r29,lo8(45)
	brne .+2
	rjmp .L80
	cpi r29,lo8(91)
	breq .+2
	rjmp .L73
	lds r28,jnb_ram_banks
	subi r28,lo8(-(-1))
	ldi r16,0
	ldi r17,lo8(-48)
.L72:
	movw r30,r14
	subi r30,lo8(-(jnb_audio_ring))
	sbci r31,hi8(-(jnb_audio_ring))
	st Z,r7
	ldi r24,-1
	sub r14,r24
	sbc r15,r24
	ldi r24,-98
	cp r14,r24
	cpc r15,__zero_reg__
	breq .+2
	rjmp .L74
	ldi r24,-126
	cp r12,r24
	ldi r24,-85
	cpc r13,r24
	breq .+2
	rjmp .L64
	ldi r20,lo8(10)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles+800)
	ldi r25,hi8(rcproam_vm_ram_tiles+800)
	call memset
	rcall cp_sync_uzmod_flash.constprop.1
	tst r24
	breq .L75
	ldi r24,lo8(1)
	sts jnb_music_available,r24
.L75:
	ldi r20,lo8(7)
	ldi r22,lo8(120)
	ldi r24,lo8(120)
	rcall ring_fill
	call M18BootFsSpiRamEarlySetup
	ldi r24,lo8(rcproam_vm_ram_tiles+800)
	ldi r25,hi8(rcproam_vm_ram_tiles+800)
	rcall save_state
	ldi r18,lo8(-64)
	ldi r19,lo8(2)
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r22,0
	ldi r23,lo8(88)
	ldi r24,0
	call SpiRamReadInto
	ldi r18,lo8(-64)
	ldi r19,lo8(2)
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r22,lo8(64)
	ldi r23,lo8(104)
	ldi r24,0
	call SpiRamWriteFrom
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call JnbBuildEdgeCache
	ldi r24,lo8(1)
.L63:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(13)
	jmp __epilogue_restores__ + ((18 - 13) * 2)
.L79:
	mov r18,r24
	rjmp .L71
.L73:
	cpi r29,lo8(113)
	breq .+2
	rjmp .L72
	ldi r28,0
	ldi r16,0
	ldi r17,lo8(112)
	rjmp .L72
.L80:
	ldi r17,0
	ldi r16,0
	ldi r28,lo8(1)
	rjmp .L72
.L64:
	ldi r24,lo8(1)
	sts jnb_asset_error,r24
	ldi r24,0
	rjmp .L63
	.size	JnbLoadAssets, .-JnbLoadAssets
	.section	.text.JnbAudioInit,"ax",@progbits
.global	JnbAudioInit
	.type	JnbAudioInit, @function
JnbAudioInit:
	ldi r26,lo8(10)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 2) * 2)
1:
/* prologue: function */
/* frame size = 10 */
/* stack size = 12 */
.L__stack_usage = 12
	ldi r20,lo8(-128)
	ldi r22,0
	ldi r24,0
	rcall ring_fill
	ldi r24,lo8(-128)
	out 0x2a,r24
	lds r24,jnb_music_available
	tst r24
	breq .L101
	movw r24,r28
	adiw r24,1
	rcall load_state
	ldi r24,lo8(-64)
	sts jnb_audio_write,r24
	ldi r22,lo8(1)
	movw r24,r28
	adiw r24,1
	rcall cp_start
	movw r24,r28
	adiw r24,1
	rcall save_state
.L101:
	ldi r24,lo8(1)
	sts jnb_audio_loaded,r24
	rcall JnbAudioFill
/* epilogue start */
	adiw r28,10
	ldi r30, lo8(2)
	jmp __epilogue_restores__ + ((18 - 2) * 2)
	.size	JnbAudioInit, .-JnbAudioInit
	.section	.text.JnbAudioSfx,"ax",@progbits
.global	JnbAudioSfx
	.type	JnbAudioSfx, @function
JnbAudioSfx:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r25,r24
	andi r25,lo8(7)
	cpi r25,lo8(5)
	brsh .L105
	andi r24,lo8(-8)
	cpse r25,__zero_reg__
	rjmp .L107
	breq .L107
	lds r18,sfx_active
	cpse r18,__zero_reg__
	rjmp .L105
.L107:
	lds r18,effect_request
	cpi r18,lo8(-1)
	breq .L108
	cpi r25,lo8(2)
	breq .L108
	lds r18,effect_request
	cpi r18,lo8(2)
	breq .L105
	cpi r25,lo8(3)
	brlo .L105
.L108:
	sts effect_request,r25
	cpse r24,__zero_reg__
	rjmp .L109
	ldi r24,lo8(96)
.L109:
	sts effect_gain,r24
.L105:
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
	brsh .L123
	sts song_request,r24
.L123:
/* epilogue start */
	ret
	.size	JnbAudioMusic, .-JnbAudioMusic
	.section	.text.JnbAudioFillBorrow,"ax",@progbits
.global	JnbAudioFillBorrow
	.type	JnbAudioFillBorrow, @function
JnbAudioFillBorrow:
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
	lds r18,jnb_audio_loaded
	tst r18
	brne .+2
	rjmp .L125
	lds r17,service_busy
	cpse r17,__zero_reg__
	rjmp .L125
	movw r28,r24
	in r24,0x2b
	cpi r24,lo8(5)
	brlo .+2
	rjmp .L129
.L134:
	ldi r16,lo8(1)
	sts service_busy,r16
	movw r24,r28
	rcall load_state
	lds r24,effect_request
	cpi r24,lo8(5)
	brsh .L131
	ldi r25,0
	lsl r24
	rol r25
	movw r30,r24
	subi r30,lo8(-(jnb_sfx_off))
	sbci r31,hi8(-(jnb_sfx_off))
/* #APP */
 ;  248 "../audio/JnbAudio.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+5,r19
	std Y+4,r18
	movw r30,r24
	subi r30,lo8(-(jnb_sfx_off+2))
	sbci r31,hi8(-(jnb_sfx_off+2))
/* #APP */
 ;  249 "../audio/JnbAudio.c" 1
	lpm r24, Z+
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+7,r25
	std Y+6,r24
	sts sfx_active,r16
	lds r24,effect_gain
	sts jnb_sfx_gain,r24
	ldi r24,lo8(-1)
	sts effect_request,r24
.L135:
	lds r24,jnb_audio_wraps
	lds r25,jnb_audio_write
	lds r18,jnb_audio_wraps
	cpse r24,r18
	rjmp .L135
	eor r24,r25
	eor r25,r24
	eor r24,r25
	subi r24,-1
	sbc r25,__zero_reg__
	std Y+3,r25
	std Y+2,r24
.L131:
	in r24,0x2b
	cpi r24,lo8(5)
	brsh .+2
	rjmp .L136
	lds r16,song_request
	cpi r16,lo8(3)
	brsh .L137
	lds r24,jnb_tx_busy
	cpse r24,__zero_reg__
	rjmp .L137
	lds r24,uart_tx_tail
	lds r25,uart_tx_head
	subi r24,lo8(-(-1))
	sub r24,r25
	andi r24,lo8(48)
	breq .L137
	ld r24,Y
	cp r16,r24
	breq .L138
	st Y,r16
	ldi r24,lo8(1)
	sts jnb_tx_busy,r24
	ldi r22,lo8(8)
	ldi r24,lo8(jnb_song_hdr)
	ldi r25,hi8(jnb_song_hdr)
	rcall cp_tx_P
	mov r24,r16
	rcall cp_tx
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_fslot_tail)
	ldi r25,hi8(jnb_fslot_tail)
	rcall cp_tx_P
	sts jnb_tx_busy,__zero_reg__
.L138:
	ldi r24,lo8(-1)
	sts song_request,r24
.L137:
	lds r24,sfx_active
	tst r24
	breq .L140
.L139:
	lds r14,jnb_audio_wraps
	lds r24,jnb_audio_write
	lds r25,jnb_audio_wraps
	cpse r14,r25
	rjmp .L139
	mov r15,r14
	mov r14,r24
	ldd r24,Y+2
	ldd r25,Y+3
	movw r18,r14
	sub r18,r24
	sbc r19,r25
	movw r24,r18
	in r18,0x1e
	mov r19,r14
	sub r19,r18
	cpi r19,lo8(4)
	brlo .L141
	ldi r17,lo8(-3)
	add r17,r19
.L141:
	mov r20,r17
	ldi r21,0
	cp r24,r20
	cpc r25,r21
	brsh .L142
	movw r20,r24
.L142:
	mov r22,r14
	sub r22,r20
	movw r24,r28
	rcall mix_sfx_wrap
	std Y+3,r15
	std Y+2,r14
.L140:
	movw r24,r28
	rcall save_state
	sts service_busy,__zero_reg__
	rjmp .L125
.L129:
	lds r24,jnb_un_active
	tst r24
	breq .L132
	lds r24,jnb_un_stage
	cpi r24,lo8(4)
	brne .L133
.L132:
	lds r24,uart_rx_head
	sts uart_rx_tail,r24
	ldi r24,lo8(1)
	rcall cp_pa7
.L133:
	lds r24,effect_request
	lds r25,song_request
	and r24,r25
	cpi r24,lo8(-1)
	breq .+2
	rjmp .L134
	lds r24,sfx_active
	cpse r24,__zero_reg__
	rjmp .L134
.L125:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(6)
	jmp __epilogue_restores__ + ((18 - 6) * 2)
.L136:
	lds r16,jnb_audio_write
	in r17,0x1e
	subi r17,lo8(-(-1))
	mov r15,r17
	sub r15,r16
	breq .L140
	ldi r20,lo8(-128)
	mov r22,r15
	mov r24,r16
	rcall ring_fill
	mov r20,r15
	mov r22,r16
	movw r24,r28
	rcall mix_sfx_wrap
	sts jnb_audio_write,r17
	rjmp .L140
	.size	JnbAudioFillBorrow, .-JnbAudioFillBorrow
	.section	.text.JnbAudioFill,"ax",@progbits
.global	JnbAudioFill
	.type	JnbAudioFill, @function
JnbAudioFill:
	ldi r26,lo8(10)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 2) * 2)
1:
/* prologue: function */
/* frame size = 10 */
/* stack size = 12 */
.L__stack_usage = 12
	movw r24,r28
	adiw r24,1
	rcall JnbAudioFillBorrow
/* epilogue start */
	adiw r28,10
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
	rjmp .L160
	ldi r24,lo8(1)
	sts m18_loading_raster,r24
	rcall JnbAudioFill
	sts m18_loading_raster,__zero_reg__
.L160:
/* epilogue start */
	ret
	.size	JnbAudioService, .-JnbAudioService
	.section	.text.JnbAudioCoproc,"ax",@progbits
.global	JnbAudioCoproc
	.type	JnbAudioCoproc, @function
JnbAudioCoproc:
	ldi r26,lo8(10)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 4) * 2)
1:
/* prologue: function */
/* frame size = 10 */
/* stack size = 14 */
.L__stack_usage = 14
	mov r17,r24
	mov r16,r22
	movw r24,r28
	adiw r24,1
	rcall load_state
	lds r24,jnb_music_available
	tst r24
	breq .L162
	ldd r24,Y+2
	std Y+2,__zero_reg__
	out 0x2b,__zero_reg__
	ldi r25,lo8(-128)
	sts jnb_tx_busy,r25
	cpi r17,lo8(2)
	brne .L164
	cpi r24,lo8(1)
	brne .L165
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_cp_exit)
	ldi r25,hi8(jnb_cp_exit)
	rcall cp_tx_P
	ldi r24,lo8(2)
	ldi r25,0
	call WaitVsync
.L165:
	ldi r24,0
	rcall cp_pa7
.L166:
	movw r24,r28
	adiw r24,1
	rcall save_state
.L162:
/* epilogue start */
	adiw r28,10
	ldi r30, lo8(4)
	jmp __epilogue_restores__ + ((18 - 4) * 2)
.L164:
	cpi r17,lo8(5)
	brsh .L167
	cpi r16,lo8(11)
	brne .L166
	cpi r17,lo8(4)
	brne .L169
	ldi r24,lo8(11)
	call JnbNetSetBaud
.L177:
	ldi r22,lo8(1)
	rjmp .L171
.L167:
	rcall cp_enter_at
	tst r24
	breq .L166
.L169:
	ldi r22,lo8(2)
	cpi r17,lo8(3)
	brne .L177
.L171:
	movw r24,r28
	adiw r24,1
	rcall cp_start
	rjmp .L166
	.size	JnbAudioCoproc, .-JnbAudioCoproc
	.section	.text.unlikely.cp_sync_uzmod_flash.constprop.1,"ax",@progbits
	.type	cp_sync_uzmod_flash.constprop.1, @function
cp_sync_uzmod_flash.constprop.1:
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
	rcall cp_enter_at
	tst r24
	breq .L178
	ldi r24,0
	rcall cp_send_fslot
	ldi r24,lo8(-47)
	rcall cp_recv_a5
	cpse r24,__zero_reg__
	rjmp .L180
.L182:
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_cp_exit)
	ldi r25,hi8(jnb_cp_exit)
	rcall cp_tx_P
	sts 193,__zero_reg__
	ldi r24,0
.L178:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(7)
	jmp __epilogue_restores__ + ((18 - 7) * 2)
.L180:
	lds r16,rcproam_vm_ram_tiles+773
	lds r17,rcproam_vm_ram_tiles+773+1
	sts rcproam_vm_ram_tiles+808+1,r17
	sts rcproam_vm_ram_tiles+808,r16
	lds r24,rcproam_vm_ram_tiles+768
	cpi r24,lo8(1)
	brne .L181
.L185:
	ldi r24,lo8(1)
	rjmp .L178
.L181:
	cpi r24,lo8(2)
	brne .L182
	ldi r28,lo8(84)
	ldi r29,0
	ldi r25,lo8(7)
	mov r13,r25
.L184:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSNextSector
	cpse r24,__zero_reg__
	rjmp .L182
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSReadSector
	cpse r24,__zero_reg__
	rjmp .L182
	ldi r22,lo8(6)
	ldi r24,lo8(jnb_fw_hdr)
	ldi r25,hi8(jnb_fw_hdr)
	rcall cp_tx_P
	movw r24,r16
	rcall cp_tx_page
	ldi r24,lo8(2)
	ldi r25,0
	rcall cp_tx_page
	ldi r24,lo8(rcproam_vm_ram_tiles)
	mov r14,r24
	ldi r24,hi8(rcproam_vm_ram_tiles)
	mov r15,r24
.L183:
	movw r30,r14
	ld r24,Z+
	movw r14,r30
	rcall cp_tx
	ldi r31,lo8(rcproam_vm_ram_tiles+512)
	cp r14,r31
	ldi r31,hi8(rcproam_vm_ram_tiles+512)
	cpc r15,r31
	brne .L183
	ldi r24,lo8(-126)
	rcall cp_recv_a5
	tst r24
	brne .+2
	rjmp .L182
	subi r16,-2
	sbci r17,-1
	movw r30,r28
	subi r30,lo8(-(jnb_audio_ring))
	sbci r31,hi8(-(jnb_audio_ring))
	st Z,r13
	adiw r28,1
	cp r28,__zero_reg__
	ldi r24,1
	cpc r29,r24
	brne .L184
	ldi r24,lo8(1)
	rcall cp_send_fslot
	ldi r24,lo8(-47)
	rcall cp_recv_a5
	tst r24
	brne .+2
	rjmp .L182
	lds r24,rcproam_vm_ram_tiles+768
	cpi r24,lo8(5)
	breq .+2
	rjmp .L182
	rjmp .L185
	.size	cp_sync_uzmod_flash.constprop.1, .-cp_sync_uzmod_flash.constprop.1
.global __do_copy_data
.global __do_clear_bss
