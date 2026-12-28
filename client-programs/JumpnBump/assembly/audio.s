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
	.comm	jnb_audio_ring,256,1
	.comm	jnb_audio_write,1,1
	.comm	jnb_audio_decode_state,1,1
	.comm	jnb_audio_underruns,1,1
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
	ldi r18,lo8(14)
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
	ldi r18,lo8(14)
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
	.byte	-1
	.byte	-1
	.byte	26
	.byte	0
	.byte	1
	.byte	4
	.byte	14
	.byte	0
	.byte	-67
	.section	.progmem.data.jnb_pa7_gate,"a",@progbits
	.type	jnb_pa7_gate, @object
	.size	jnb_pa7_gate, 10
jnb_pa7_gate:
	.byte	-91
	.byte	21
	.byte	0
	.byte	5
	.byte	4
	.byte	0
	.byte	0
	.byte	8
	.byte	0
	.byte	0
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
	.size	jnb_apu_ren, 6
jnb_apu_ren:
	.byte	-90
	.byte	122
	.byte	4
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
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
.L10:
	lds r25,192
	sbrs r25,5
	rjmp .L10
	sts 198,r24
/* epilogue start */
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
 ;  125 "../audio/JnbAudio.c" 1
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
.L20:
	call GetVsyncCounter
	sub r24,r28
	cpi r24,lo8(45)
	brlo .L22
	ldi r24,lo8(-1)
	ldi r25,lo8(-1)
.L17:
/* epilogue start */
	pop r28
	ret
.L22:
	lds r24,192
	sbrc r24,7
	rjmp .L19
	call JnbPrepLinesLeft
	cpi r24,lo8(16)
	brsh .L20
	ldi r24,0
	rcall cp_pa7
	ldi r24,0
.L21:
	lds r25,192
	sbrc r25,7
	rjmp .L19
	subi r24,lo8(-(-1))
	brne .L21
	ldi r24,lo8(1)
	ldi r25,0
	call WaitVsync
	ldi r24,lo8(1)
	rcall cp_pa7
	rjmp .L20
.L19:
	lds r24,198
	ldi r25,0
	rjmp .L17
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
	out 0x2b,__zero_reg__
	ldi r24,lo8(1)
	ldi r25,0
	call WaitVsync
	ldi r24,lo8(24)
	sts 193,r24
	ldi r22,lo8(15)
	ldi r24,lo8(jnb_cp_open)
	ldi r25,hi8(jnb_cp_open)
	rcall cp_tx_P
.L40:
	ldi r28,0
.L30:
	rcall cp_rx_boot
	sbrc r25,7
	rjmp .L33
	cpi r24,lo8(-127)
	brne .L28
	tst r28
	breq .L28
	rcall cp_rx_boot
.L27:
	ldi r24,0
	rcall cp_pa7
	tst r28
	breq .L31
	ldi r24,lo8(1)
	ldi r25,0
	call WaitVsync
	ldi r24,lo8(1)
	call JnbNetSetBaud
	ldi r22,lo8(10)
	ldi r24,lo8(jnb_pa7_gate)
	ldi r25,hi8(jnb_pa7_gate)
	rcall cp_tx_P
.L26:
	mov r24,r28
/* epilogue start */
	pop r28
	ret
.L28:
	ldi r28,lo8(1)
	cpi r24,lo8(-90)
	brne .L40
	rjmp .L30
.L33:
	ldi r28,0
	rjmp .L27
.L31:
	sts 193,__zero_reg__
	rjmp .L26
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
.L42:
	cpse r28,__zero_reg__
	rjmp .L44
	ldi r24,lo8(1)
.L41:
/* epilogue start */
	pop r28
	pop r17
	pop r16
	ret
.L44:
	rcall cp_rx_boot
	subi r28,lo8(-(-1))
	sbrc r25,7
	rjmp .L45
	movw r30,r16
	st Z+,r24
	movw r16,r30
	rjmp .L42
.L45:
	ldi r24,0
	rjmp .L41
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
	ldi r24,lo8(1)
	rcall cp_pa7
.L49:
	rcall cp_rx_boot
	sbrs r25,7
	rjmp .L47
.L50:
	ldi r28,0
.L48:
	ldi r24,0
	rcall cp_pa7
	mov r24,r28
/* epilogue start */
	pop r28
	ret
.L47:
	cpi r24,lo8(-91)
	brne .L49
	ldi r24,lo8(5)
	rcall cp_read_n
	tst r24
	breq .L50
	lds r24,rcproam_vm_ram_tiles+768
	cpse r24,r28
	rjmp .L50
	lds r24,rcproam_vm_ram_tiles+771
	rcall cp_read_n
	mov r28,r24
	rjmp .L48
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
	lds r19,uart_tx_head
	lds r18,uart_tx_tail
	cpse r19,r18
	rjmp .L56
	movw r28,r24
	call GetVsyncCounter
	mov r16,r24
	ldd r24,Y+2
	tst r24
	breq .L59
	ldd r24,Y+3
	mov r25,r16
	sub r25,r24
	cpi r25,lo8(4)
	brlo .L59
	std Y+2,__zero_reg__
	sts jnb_audio_decode_state,__zero_reg__
.L59:
	ldd r24,Y+6
	tst r24
	breq .L60
	ldi r22,lo8(40)
	ldi r24,lo8(jnb_apu_start)
	ldi r25,hi8(jnb_apu_start)
	rcall cp_tx_P
	ldd r24,Y+12
	ldd r25,Y+13
	rcall cp_tx_page
	ld r24,Y
	rcall cp_tx
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_mod_tail)
	ldi r25,hi8(jnb_mod_tail)
	rcall cp_tx_P
	std Y+6,__zero_reg__
.L56:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
.L60:
	lds r24,song_request
	cpi r24,lo8(3)
	brsh .L61
	lds r24,song_request
	ld r25,Y
	cp r25,r24
	breq .L62
	lds r24,song_request
	st Y,r24
	ldi r22,lo8(8)
	ldi r24,lo8(jnb_song_hdr)
	ldi r25,hi8(jnb_song_hdr)
	rcall cp_tx_P
	ld r24,Y
	rcall cp_tx
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_fslot_tail)
	ldi r25,hi8(jnb_fslot_tail)
	rcall cp_tx_P
.L62:
	ldi r24,lo8(-1)
	sts song_request,r24
	rjmp .L56
.L61:
	in r24,0x1e
	lds r25,jnb_audio_write
	ldd r18,Y+2
	cpse r18,__zero_reg__
	rjmp .L56
	subi r24,lo8(-(-1))
	mov r17,r24
	sub r17,r25
	cpi r17,lo8(32)
	brlo .L56
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_apu_ren)
	ldi r25,hi8(jnb_apu_ren)
	rcall cp_tx_P
	mov r24,r17
	cpi r17,lo8(-15)
	brlo .L64
	ldi r24,lo8(-16)
.L64:
	rcall cp_tx
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_apu_ren+3)
	ldi r25,hi8(jnb_apu_ren+3)
	rcall cp_tx_P
	std Y+3,r16
	ldi r24,lo8(1)
	std Y+2,r24
	rjmp .L56
	.size	cp_poll_tx, .-cp_poll_tx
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
.L69:
	movw r30,r16
	ldd r22,Z+8
	ldd r23,Z+9
	ldd r24,Z+10
	ldd r25,Z+11
	tst r29
	breq .L74
	cp r22,r24
	cpc r23,r25
	brne .L75
.L74:
	ldi r18,lo8(1)
	cp r22,r24
	cpc r23,r25
	brne .L76
	ldi r18,0
.L76:
	sts sfx_active,r18
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(5)
	jmp __epilogue_restores__ + ((18 - 5) * 2)
.L75:
	mov r18,r15
	neg r18
	mov r28,r29
	tst r18
	breq .L70
	cp r18,r29
	brsh .L70
	mov r28,r18
.L70:
	sub r24,r22
	sbc r25,r23
	mov r18,r25
	clr r19
	or r18,r19
	brne .L72
	cp r24,r28
	brsh .L72
	mov r28,r24
.L72:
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
	ldd r24,Z+8
	ldd r25,Z+9
	add r24,r28
	adc r25,__zero_reg__
	std Z+9,r25
	std Z+8,r24
	add r15,r28
	sub r29,r28
	rjmp .L69
	.size	mix_sfx_wrap, .-mix_sfx_wrap
	.section	.text.cp_burst_rx,"ax",@progbits
	.type	cp_burst_rx, @function
cp_burst_rx:
	ldi r27,0
	ldi r26,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 10) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 10 */
.L__stack_usage = 10
	in r18,0x2b
	cpse r18,__zero_reg__
	rjmp .L81
	movw r28,r24
	call JnbPrepLinesLeft
	cpi r24,lo8(20)
	brlo .L81
	lds r12,jnb_audio_write
	in r11,0x1e
	dec r11
	lds r15,uart_rx_head
	ldi r24,lo8(1)
	rcall cp_pa7
	mov r14,r12
	ldi r16,lo8(-64)
	ldi r17,lo8(18)
	clr r13
	inc r13
	clr r10
	inc r10
.L85:
	tst r13
	breq .L87
	lds r24,uart_rx_tail
	subi r24,lo8(-(-1))
	sub r24,r15
	andi r24,lo8(48)
	brne .L88
.L91:
	ldi r24,0
	rcall cp_pa7
	ldi r16,0
	ldi r17,lo8(1)
	mov r13,__zero_reg__
.L87:
	lds r24,192
	sbrc r24,7
	rjmp .L92
	subi r16,1
	sbc r17,__zero_reg__
	brne .L87
	cpse r13,__zero_reg__
	rjmp .L91
.L93:
	ldi r24,0
	rcall cp_pa7
	sts uart_rx_head,r15
	mov r20,r14
	sub r20,r12
	breq .L81
	mov r22,r12
	movw r24,r28
	rcall mix_sfx_wrap
	sts jnb_audio_write,r14
.L81:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(10)
	jmp __epilogue_restores__ + ((18 - 10) * 2)
.L88:
	call JnbPrepLinesLeft
	cpi r24,lo8(16)
	brlo .L91
	rjmp .L87
.L92:
	lds r24,198
	lds r18,jnb_audio_decode_state
	ldd r25,Y+1
	tst r25
	breq .L94
	cpse r18,__zero_reg__
	rjmp .L95
	cpi r24,lo8(-90)
	brne .L96
	ldd r18,Y+7
	cpse r18,__zero_reg__
	rjmp .L97
	ldi r24,lo8(1)
.L98:
	sts jnb_audio_decode_state,r24
	rjmp .L106
.L96:
	cpi r25,lo8(1)
	breq .L106
.L94:
	cpi r24,lo8(126)
	brne .L99
	ldd r25,Y+7
	eor r25,r10
	std Y+7,r25
.L99:
	ldi r25,lo8(1)
	add r25,r15
	andi r25,lo8(63)
	lds r18,uart_rx_tail
	cp r18,r25
	breq .L106
	mov r30,r15
	ldi r31,0
	subi r30,lo8(-(uart_rx_buf))
	sbci r31,hi8(-(uart_rx_buf))
	st Z,r24
	mov r15,r25
.L106:
	ldi r16,0
	ldi r17,lo8(4)
	rjmp .L85
.L95:
	cpi r18,lo8(1)
	brne .L100
	ldi r25,lo8(1)
	cpi r24,lo8(-16)
	breq .L101
	ldi r25,0
.L101:
	std Y+5,r25
	ldi r24,lo8(2)
	rjmp .L98
.L100:
	ldd r25,Y+5
	cpi r18,lo8(2)
	brne .L102
	std Y+4,r24
	tst r25
	breq .L103
	ldi r25,lo8(-4)
	add r25,r24
	cpi r24,lo8(5)
	brsh .L103
	ldi r25,0
.L103:
	std Y+5,r25
	tst r24
	breq .L98
	ldi r24,lo8(3)
	rjmp .L98
.L102:
	ldd r19,Y+4
	cp r25,r19
	brlo .L104
	cp r14,r11
	breq .L104
	mov r30,r14
	ldi r31,0
	subi r30,lo8(-(jnb_audio_ring))
	sbci r31,hi8(-(jnb_audio_ring))
	st Z,r24
	inc r14
.L104:
	ldd r24,Y+4
	subi r24,lo8(-(-1))
	std Y+4,r24
	cpse r24,__zero_reg__
	rjmp .L109
	ldd r24,Y+5
	tst r24
	brne .+2
	rjmp .L98
	std Y+2,__zero_reg__
	ldd r24,Y+1
	cpi r24,lo8(1)
	brne .L110
	sts jnb_audio_decode_state,__zero_reg__
	rjmp .L93
.L109:
	mov r24,r18
	rjmp .L98
.L110:
	ldi r24,0
	rjmp .L98
.L97:
	cpi r25,lo8(1)
	breq .L106
	rjmp .L99
	.size	cp_burst_rx, .-cp_burst_rx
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
	rjmp .L134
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
	rjmp .L134
	ldi r22,lo8(121)
	ldi r23,0
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18BootFsSkipSectors
	tst r24
	brne .+2
	rjmp .L134
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSReadSector
	mov r28,r24
	cpse r24,__zero_reg__
	rjmp .L134
	ldi r30,lo8(jnb_magic)
	ldi r31,hi8(jnb_magic)
	ldi r26,lo8(rcproam_vm_ram_tiles)
	ldi r27,hi8(rcproam_vm_ram_tiles)
.L135:
	ld r25,X+
/* #APP */
 ;  342 "../audio/JnbAudio.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	cpse r25,r24
	rjmp .L134
	adiw r30,1
	ldi r24,hi8(rcproam_vm_ram_tiles+8)
	cpi r26,lo8(rcproam_vm_ram_tiles+8)
	cpc r27,r24
	brne .L135
	mov r15,__zero_reg__
	mov r14,__zero_reg__
	mov r13,__zero_reg__
	mov r12,__zero_reg__
	ldi r17,0
	ldi r16,0
	ldi r24,lo8(7)
	mov r7,r24
.L144:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSNextSector
	cpse r24,__zero_reg__
	rjmp .L134
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSReadSector
	cpse r24,__zero_reg__
	rjmp .L134
	ldi r30,lo8(rcproam_vm_ram_tiles)
	ldi r31,hi8(rcproam_vm_ram_tiles)
.L136:
	ld r24,Z+
	add r12,r24
	adc r13,__zero_reg__
	ldi r24,hi8(rcproam_vm_ram_tiles+512)
	cpi r30,lo8(rcproam_vm_ram_tiles+512)
	cpc r31,r24
	brne .L136
	mov r29,r14
	cpi r29,lo8(92)
	brsh .L137
	cpi r29,lo8(45)
	breq .L147
	ldi r19,0
	cpi r29,lo8(91)
	brne .L138
.L147:
	ldi r19,lo8(96)
.L138:
	ldi r30,lo8(rcproam_vm_ram_tiles)
	ldi r31,hi8(rcproam_vm_ram_tiles)
	ldi r18,0
.L141:
	ld r24,Z
	ldd r25,Z+1
	tst r19
	breq .L139
	cp r18,r19
	brsh .L140
.L139:
	cp r24,r8
	cpc r25,r9
	brlo .+2
	rjmp .L134
	movw r20,r24
	andi r20,7
	clr r21
	or r20,r21
	breq .+2
	rjmp .L134
.L140:
	add r24,r10
	adc r25,r11
	st Z+,r24
	st Z+,r25
	ldi r24,lo8(1)
	add r24,r18
	cpi r18,lo8(-1)
	breq .+2
	rjmp .L149
.L137:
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
	rjmp .L150
	cpi r29,lo8(91)
	breq .+2
	rjmp .L143
	lds r28,jnb_ram_banks
	subi r28,lo8(-(-1))
	ldi r16,0
	ldi r17,lo8(-48)
.L142:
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
	rjmp .L144
	ldi r24,-126
	cp r12,r24
	ldi r24,-85
	cpc r13,r24
	breq .+2
	rjmp .L134
	ldi r20,lo8(14)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles+800)
	ldi r25,hi8(rcproam_vm_ram_tiles+800)
	call memset
	rcall cp_sync_uzmod_flash.constprop.1
	tst r24
	breq .L145
	ldi r24,lo8(1)
	sts jnb_music_available,r24
.L145:
	sts jnb_audio_decode_state,__zero_reg__
	ldi r20,lo8(7)
	ldi r22,lo8(120)
	ldi r24,lo8(120)
	rcall ring_fill
	call M18BootFsSpiRamEarlySetup
	lds r24,jnb_music_available
	sts rcproam_vm_ram_tiles+801,r24
	sts rcproam_vm_ram_tiles+806,r24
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
.L133:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(13)
	jmp __epilogue_restores__ + ((18 - 13) * 2)
.L149:
	mov r18,r24
	rjmp .L141
.L143:
	cpi r29,lo8(113)
	breq .+2
	rjmp .L142
	ldi r28,0
	ldi r16,0
	ldi r17,lo8(112)
	rjmp .L142
.L150:
	ldi r17,0
	ldi r16,0
	ldi r28,lo8(1)
	rjmp .L142
.L134:
	ldi r24,lo8(1)
	sts jnb_asset_error,r24
	ldi r24,0
	rjmp .L133
	.size	JnbLoadAssets, .-JnbLoadAssets
	.section	.text.JnbAudioInit,"ax",@progbits
.global	JnbAudioInit
	.type	JnbAudioInit, @function
JnbAudioInit:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r20,lo8(-128)
	ldi r22,0
	ldi r24,0
	rcall ring_fill
	ldi r24,lo8(-128)
	out 0x2a,r24
	lds r24,jnb_music_available
	tst r24
	breq .L171
	ldi r24,lo8(-64)
	sts jnb_audio_write,r24
.L171:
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
	mov r25,r24
	andi r25,lo8(7)
	cpi r25,lo8(5)
	brsh .L175
	andi r24,lo8(-8)
	cpse r25,__zero_reg__
	rjmp .L177
	breq .L177
	lds r18,sfx_active
	cpse r18,__zero_reg__
	rjmp .L175
.L177:
	lds r18,effect_request
	cpi r18,lo8(-1)
	breq .L178
	cpi r25,lo8(2)
	breq .L178
	lds r18,effect_request
	cpi r18,lo8(2)
	breq .L175
	cpi r25,lo8(3)
	brlo .L175
.L178:
	sts effect_request,r25
	cpse r24,__zero_reg__
	rjmp .L179
	ldi r24,lo8(96)
.L179:
	sts effect_gain,r24
.L175:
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
	brsh .L193
	sts song_request,r24
.L193:
/* epilogue start */
	ret
	.size	JnbAudioMusic, .-JnbAudioMusic
	.section	.text.JnbAudioFillBorrow,"ax",@progbits
.global	JnbAudioFillBorrow
	.type	JnbAudioFillBorrow, @function
JnbAudioFillBorrow:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	lds r18,jnb_audio_loaded
	tst r18
	brne .+2
	rjmp .L195
	lds r18,service_busy
	cpse r18,__zero_reg__
	rjmp .L195
	movw r28,r24
	ldi r17,lo8(1)
	sts service_busy,r17
	rcall load_state
	lds r24,effect_request
	cpi r24,lo8(5)
	brsh .L197
	lds r18,effect_request
	ldi r19,0
	lsl r18
	rol r19
	movw r30,r18
	subi r30,lo8(-(jnb_sfx_off))
	sbci r31,hi8(-(jnb_sfx_off))
/* #APP */
 ;  269 "../audio/JnbAudio.c" 1
	lpm r24, Z+
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+9,r25
	std Y+8,r24
	movw r30,r18
	subi r30,lo8(-(jnb_sfx_off+2))
	sbci r31,hi8(-(jnb_sfx_off+2))
/* #APP */
 ;  270 "../audio/JnbAudio.c" 1
	lpm r24, Z+
	lpm r25, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+11,r25
	std Y+10,r24
	sts sfx_active,r17
	lds r24,effect_gain
	sts jnb_sfx_gain,r24
	ldi r24,lo8(-1)
	sts effect_request,r24
.L197:
	ldd r24,Y+1
	ldi r17,lo8(-1)
	tst r24
	breq .L198
	cpi r24,lo8(1)
	brne .L204
	ldd r24,Y+2
	tst r24
	breq .L200
	call JnbPrepLinesLeft
	cpi r24,lo8(90)
	brsh .L200
	movw r24,r28
	rcall cp_burst_rx
.L200:
	movw r24,r28
	rcall cp_poll_tx
.L204:
	ldi r17,lo8(32)
.L198:
	lds r16,jnb_audio_write
	in r24,0x1e
	mov r25,r16
	sub r25,r24
	cp r25,r17
	brsh .L202
	sub r17,r25
	ldi r20,lo8(-128)
	mov r22,r17
	mov r24,r16
	rcall ring_fill
	mov r20,r17
	mov r22,r16
	movw r24,r28
	rcall mix_sfx_wrap
	mov r22,r16
	add r22,r17
	sts jnb_audio_write,r22
.L202:
	movw r24,r28
	rcall save_state
	sts service_busy,__zero_reg__
.L195:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size	JnbAudioFillBorrow, .-JnbAudioFillBorrow
	.section	.text.JnbAudioFill,"ax",@progbits
.global	JnbAudioFill
	.type	JnbAudioFill, @function
JnbAudioFill:
	ldi r26,lo8(14)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 2) * 2)
1:
/* prologue: function */
/* frame size = 14 */
/* stack size = 16 */
.L__stack_usage = 16
	movw r24,r28
	adiw r24,1
	rcall JnbAudioFillBorrow
/* epilogue start */
	adiw r28,14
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
	rjmp .L209
	ldi r24,lo8(1)
	sts m18_loading_raster,r24
	rcall JnbAudioFill
	sts m18_loading_raster,__zero_reg__
.L209:
/* epilogue start */
	ret
	.size	JnbAudioService, .-JnbAudioService
	.section	.text.JnbAudioCoproc,"ax",@progbits
.global	JnbAudioCoproc
	.type	JnbAudioCoproc, @function
JnbAudioCoproc:
	ldi r26,lo8(14)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 4) * 2)
1:
/* prologue: function */
/* frame size = 14 */
/* stack size = 18 */
.L__stack_usage = 18
	mov r17,r24
	mov r16,r22
	movw r24,r28
	adiw r24,1
	rcall load_state
	cpi r17,lo8(6)
	brne .L212
	movw r24,r28
	adiw r24,1
	rcall cp_burst_rx
.L213:
	movw r24,r28
	adiw r24,1
	rcall save_state
.L211:
/* epilogue start */
	adiw r28,14
	ldi r30, lo8(4)
	jmp __epilogue_restores__ + ((18 - 4) * 2)
.L212:
	lds r24,jnb_music_available
	tst r24
	breq .L211
	ldd r24,Y+2
	cpse r17,__zero_reg__
	rjmp .L215
	cpi r24,lo8(2)
	brne .L213
	movw r24,r28
	adiw r24,1
	rcall cp_poll_tx
	rjmp .L213
.L215:
	std Y+3,__zero_reg__
	std Y+8,__zero_reg__
	sts jnb_audio_decode_state,__zero_reg__
	std Y+2,__zero_reg__
	cpi r17,lo8(2)
	brne .L217
	cpi r24,lo8(1)
	brne .L213
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_cp_exit)
	ldi r25,hi8(jnb_cp_exit)
	rcall cp_tx_P
	ldi r24,lo8(2)
	ldi r25,0
	call WaitVsync
	rjmp .L213
.L217:
	cpi r17,lo8(5)
	brsh .L219
	cpi r16,lo8(1)
	brne .L213
	cpi r17,lo8(4)
	brne .L221
	ldi r24,lo8(1)
	call JnbNetSetBaud
.L222:
	std Y+2,r16
	ldi r24,lo8(1)
	std Y+7,r24
	rjmp .L213
.L219:
	rcall cp_enter_at
	tst r24
	breq .L213
.L221:
	ldi r16,lo8(2)
	cpi r17,lo8(3)
	breq .L222
	ldi r16,lo8(1)
	rjmp .L222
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
	breq .L228
	ldi r24,0
	rcall cp_send_fslot
	ldi r24,lo8(-47)
	rcall cp_recv_a5
	cpse r24,__zero_reg__
	rjmp .L230
.L232:
	ldi r22,lo8(3)
	ldi r24,lo8(jnb_cp_exit)
	ldi r25,hi8(jnb_cp_exit)
	rcall cp_tx_P
	sts 193,__zero_reg__
	ldi r24,0
.L228:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(7)
	jmp __epilogue_restores__ + ((18 - 7) * 2)
.L230:
	lds r16,rcproam_vm_ram_tiles+773
	lds r17,rcproam_vm_ram_tiles+773+1
	sts rcproam_vm_ram_tiles+812+1,r17
	sts rcproam_vm_ram_tiles+812,r16
	lds r24,rcproam_vm_ram_tiles+768
	cpi r24,lo8(1)
	brne .L231
.L235:
	ldi r24,lo8(1)
	rjmp .L228
.L231:
	cpi r24,lo8(2)
	brne .L232
	ldi r28,lo8(84)
	ldi r29,0
	ldi r25,lo8(7)
	mov r13,r25
.L234:
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSNextSector
	cpse r24,__zero_reg__
	rjmp .L232
	ldi r24,lo8(rcproam_vm_ram_tiles+512)
	ldi r25,hi8(rcproam_vm_ram_tiles+512)
	call M18FSReadSector
	cpse r24,__zero_reg__
	rjmp .L232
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
.L233:
	movw r30,r14
	ld r24,Z+
	movw r14,r30
	rcall cp_tx
	ldi r31,lo8(rcproam_vm_ram_tiles+512)
	cp r14,r31
	ldi r31,hi8(rcproam_vm_ram_tiles+512)
	cpc r15,r31
	brne .L233
	ldi r24,lo8(-126)
	rcall cp_recv_a5
	tst r24
	brne .+2
	rjmp .L232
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
	brne .L234
	ldi r24,lo8(1)
	rcall cp_send_fslot
	ldi r24,lo8(-47)
	rcall cp_recv_a5
	tst r24
	brne .+2
	rjmp .L232
	lds r24,rcproam_vm_ram_tiles+768
	cpi r24,lo8(5)
	breq .+2
	rjmp .L232
	rjmp .L235
	.size	cp_sync_uzmod_flash.constprop.1, .-cp_sync_uzmod_flash.constprop.1
.global __do_copy_data
.global __do_clear_bss
