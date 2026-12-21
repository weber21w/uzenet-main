/* Maintained AVR assembly for the canonical normal128K cartridge.
 * Migrated from audio/game_audio.c using the verified
 * existing instruction sequence. This initial conversion is behavior/size
 * neutral; it is not a claim that compiler-emitted code is hand-optimized.
 * The C original remains a reference for alternate builds and regression work.
 * Do not regenerate over manual assembly changes. See normal-asm/README.md.
 */
	.file	"game_audio.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
 ;  GNU C99 (GCC) version 5.4.0 (avr)
 ; 	compiled by GNU C version 11.2.0, GMP version 6.2.1, MPFR version 4.1.0, MPC version 1.2.1
 ;  GGC heuristics: --param ggc-min-expand=100 --param ggc-min-heapsize=131072
 ;  options passed:  -I ../kernel -I ../videoMode14 -I ..
 ;  -I /home/datastream/dev/uzenet-master/custom-firmware/include
 ;  -I /home/datastream/dev/uzenet-master/custom-firmware/client
 ;  -imultilib avr5 -D__AVR_ATmega644__ -D__AVR_DEVICE_NAME__=atmega644
 ;  -D F_CPU=28636360UL -D VIDEO_MODE=0
 ;  -D VIDEO_MODE_PATH=/home/datastream/dev/uzebox-master/demos/Gauntlet/videoMode14
 ;  -D INTRO_LOGO=0 -D GAUNTLET_STREAM=1 -D VM14_SCROLL240=2
 ;  -D SCREEN_TILES_V=24 -D GAUNTLET_UZENET=1 -D GAUNTLET_LINK_CABLE=0
 ;  -D GAUNTLET_LOCAL_PREVIEW=1 -D GAUNTLET_TEST_PRESET=0 -D GAUNTLET_BL5=1
 ;  -D NO_EEPROM_FORMAT=1 -D GAUNTLET_TAS_COMPAT=0
 ;  -D GAUNTLET_DIAGNOSTICS=0 -D GAUNTLET_PASSWORDS=0
 ;  -D GAUNTLET_WRAP_RENDERER=1 -D SOUND_MIXER=3 -D ENABLE_MIXER=0
 ;  -D APU_MIXER_ENABLE=1 -D AUDIO_OUT_HSYNC_CYCLES=187
 ;  -D AUDIO_OUT_VSYNC_CYCLES=66 -D SPRITES_AUTO_PROCESS=0
 ;  -D SPRITES_VSYNC_PROCESS=0 -D VM14_RUNTIME_PALETTE=0 -D MAX_SPRITES=0
 ;  -D RAM_TILES_COUNT=1 -D SCROLLING=0 -D VRAM_TILES_H=30
 ;  -D VRAM_TILES_V=24 -D RTLIST_ENABLE=0 ../audio/game_audio.c -mn-flash=1
 ;  -mno-skip-bug -mstrict-X -mcall-prologues -mmcu=avr5
 ;  -auxbase-strip /home/datastream/dev/uzebox-master/demos/Gauntlet/normal-asm/game_audio.S
 ;  -g0 -Os -Wall -Wextra -std=gnu99 -fsigned-char -ffunction-sections
 ;  -fdata-sections -fno-toplevel-reorder -fno-tree-switch-conversion
 ;  -fno-strict-aliasing -fno-common -fno-move-loop-invariants
 ;  -fno-tree-loop-optimize -fira-algorithm=priority -fverbose-asm
 ;  options enabled:  -Wmisspelled-isr -faggressive-loop-optimizations
 ;  -falign-functions -falign-jumps -falign-labels -falign-loops
 ;  -fauto-inc-dec -fbranch-count-reg -fchkp-check-incomplete-type
 ;  -fchkp-check-read -fchkp-check-write -fchkp-instrument-calls
 ;  -fchkp-narrow-bounds -fchkp-optimize -fchkp-store-bounds
 ;  -fchkp-use-static-bounds -fchkp-use-static-const-bounds
 ;  -fchkp-use-wrappers -fcombine-stack-adjustments -fcompare-elim
 ;  -fcprop-registers -fcrossjumping -fcse-follow-jumps -fdata-sections
 ;  -fdefer-pop -fdevirtualize -fdevirtualize-speculatively
 ;  -fdwarf2-cfi-asm -fearly-inlining -feliminate-unused-debug-types
 ;  -fexpensive-optimizations -fforward-propagate -ffunction-cse
 ;  -ffunction-sections -fgcse -fgcse-lm -fgnu-runtime -fgnu-unique
 ;  -fguess-branch-probability -fhoist-adjacent-loads -fident
 ;  -fif-conversion -fif-conversion2 -findirect-inlining -finline
 ;  -finline-atomics -finline-functions -finline-functions-called-once
 ;  -finline-small-functions -fipa-cp -fipa-cp-alignment -fipa-icf
 ;  -fipa-icf-functions -fipa-icf-variables -fipa-profile -fipa-pure-const
 ;  -fipa-ra -fipa-reference -fipa-sra -fira-hoist-pressure
 ;  -fira-share-save-slots -fira-share-spill-slots
 ;  -fisolate-erroneous-paths-dereference -fivopts -fkeep-static-consts
 ;  -fleading-underscore -flifetime-dse -flra-remat -flto-odr-type-merging
 ;  -fmath-errno -fmerge-constants -fmerge-debug-strings
 ;  -fomit-frame-pointer -foptimize-sibling-calls -fpartial-inlining
 ;  -fpeephole -fpeephole2 -fprefetch-loop-arrays -freg-struct-return
 ;  -freorder-blocks -freorder-functions -frerun-cse-after-loop
 ;  -fsched-critical-path-heuristic -fsched-dep-count-heuristic
 ;  -fsched-group-heuristic -fsched-interblock -fsched-last-insn-heuristic
 ;  -fsched-rank-heuristic -fsched-spec -fsched-spec-insn-heuristic
 ;  -fsched-stalled-insns-dep -fschedule-fusion -fsemantic-interposition
 ;  -fshow-column -fshrink-wrap -fsigned-zeros -fsplit-ivs-in-unroller
 ;  -fsplit-wide-types -fssa-phiopt -fstdarg-opt -fstrict-overflow
 ;  -fstrict-volatile-bitfields -fsync-libcalls -fthread-jumps
 ;  -ftrapping-math -ftree-bit-ccp -ftree-builtin-call-dce -ftree-ccp
 ;  -ftree-ch -ftree-coalesce-vars -ftree-copy-prop -ftree-copyrename
 ;  -ftree-dce -ftree-dominator-opts -ftree-dse -ftree-forwprop -ftree-fre
 ;  -ftree-loop-if-convert -ftree-loop-im -ftree-loop-ivcanon
 ;  -ftree-parallelize-loops= -ftree-phiprop -ftree-pre -ftree-pta
 ;  -ftree-reassoc -ftree-scev-cprop -ftree-sink -ftree-slsr -ftree-sra
 ;  -ftree-tail-merge -ftree-ter -ftree-vrp -funit-at-a-time -fverbose-asm
 ;  -fzero-initialized-in-bss -mcall-prologues -mstrict-X

	.section	.progmem.data.nes_sound_25,"a",@progbits
	.type	nes_sound_25, @object
	.size	nes_sound_25, 8
nes_sound_25:
	.byte	1
	.byte	1
	.byte	45
	.byte	-128
	.byte	37
	.byte	37
	.byte	0
	.byte	0
	.section	.progmem.data.bg_sequence,"a",@progbits
	.type	bg_sequence, @object
	.size	bg_sequence, 256
bg_sequence:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	2
	.byte	0
	.byte	0
	.byte	0
	.byte	3
	.byte	0
	.byte	0
	.byte	1
	.byte	1
	.byte	0
	.byte	0
	.byte	1
	.byte	2
	.byte	0
	.byte	0
	.byte	1
	.byte	3
	.byte	0
	.byte	0
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	2
	.byte	2
	.byte	0
	.byte	0
	.byte	2
	.byte	3
	.byte	0
	.byte	0
	.byte	3
	.byte	1
	.byte	0
	.byte	0
	.byte	3
	.byte	2
	.byte	0
	.byte	0
	.byte	3
	.byte	3
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	2
	.byte	0
	.byte	1
	.byte	0
	.byte	3
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	2
	.byte	0
	.byte	1
	.byte	1
	.byte	3
	.byte	0
	.byte	1
	.byte	2
	.byte	1
	.byte	0
	.byte	1
	.byte	2
	.byte	2
	.byte	0
	.byte	1
	.byte	2
	.byte	3
	.byte	0
	.byte	1
	.byte	3
	.byte	1
	.byte	0
	.byte	1
	.byte	3
	.byte	2
	.byte	0
	.byte	1
	.byte	3
	.byte	3
	.byte	0
	.byte	2
	.byte	0
	.byte	2
	.byte	0
	.byte	3
	.byte	0
	.byte	2
	.byte	1
	.byte	1
	.byte	0
	.byte	2
	.byte	1
	.byte	2
	.byte	0
	.byte	2
	.byte	1
	.byte	3
	.byte	0
	.byte	2
	.byte	2
	.byte	1
	.byte	0
	.byte	2
	.byte	2
	.byte	2
	.byte	0
	.byte	2
	.byte	2
	.byte	3
	.byte	0
	.byte	2
	.byte	3
	.byte	1
	.byte	0
	.byte	2
	.byte	3
	.byte	2
	.byte	0
	.byte	2
	.byte	3
	.byte	3
	.byte	0
	.byte	3
	.byte	0
	.byte	3
	.byte	1
	.byte	1
	.byte	0
	.byte	3
	.byte	1
	.byte	2
	.byte	0
	.byte	3
	.byte	1
	.byte	3
	.byte	0
	.byte	3
	.byte	2
	.byte	1
	.byte	0
	.byte	3
	.byte	2
	.byte	2
	.byte	0
	.byte	3
	.byte	2
	.byte	3
	.byte	0
	.byte	3
	.byte	3
	.byte	1
	.byte	0
	.byte	3
	.byte	3
	.byte	2
	.byte	0
	.byte	3
	.byte	3
	.byte	3
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	1
	.byte	1
	.byte	1
	.byte	3
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	1
	.byte	1
	.byte	2
	.byte	3
	.byte	1
	.byte	1
	.byte	3
	.byte	2
	.byte	1
	.byte	1
	.byte	3
	.byte	3
	.byte	1
	.byte	2
	.byte	1
	.byte	2
	.byte	1
	.byte	3
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	1
	.byte	2
	.byte	2
	.byte	3
	.byte	1
	.byte	2
	.byte	3
	.byte	2
	.byte	1
	.byte	2
	.byte	3
	.byte	3
	.byte	1
	.byte	3
	.byte	1
	.byte	3
	.byte	2
	.byte	2
	.byte	1
	.byte	3
	.byte	2
	.byte	3
	.byte	1
	.byte	3
	.byte	3
	.byte	2
	.byte	1
	.byte	3
	.byte	3
	.byte	3
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	2
	.byte	3
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.section	.progmem.data.bg_encode,"a",@progbits
	.type	bg_encode, @object
	.size	bg_encode, 256
bg_encode:
	.byte	0
	.byte	1
	.byte	5
	.byte	9
	.byte	2
	.byte	13
	.byte	17
	.byte	21
	.byte	6
	.byte	25
	.byte	29
	.byte	33
	.byte	10
	.byte	37
	.byte	41
	.byte	45
	.byte	3
	.byte	49
	.byte	51
	.byte	55
	.byte	14
	.byte	59
	.byte	63
	.byte	67
	.byte	18
	.byte	71
	.byte	75
	.byte	79
	.byte	22
	.byte	83
	.byte	87
	.byte	91
	.byte	7
	.byte	53
	.byte	95
	.byte	97
	.byte	26
	.byte	101
	.byte	105
	.byte	109
	.byte	30
	.byte	113
	.byte	117
	.byte	121
	.byte	34
	.byte	125
	.byte	-127
	.byte	-123
	.byte	11
	.byte	57
	.byte	99
	.byte	-119
	.byte	38
	.byte	-117
	.byte	-113
	.byte	-109
	.byte	42
	.byte	-105
	.byte	-101
	.byte	-97
	.byte	46
	.byte	-93
	.byte	-89
	.byte	-85
	.byte	4
	.byte	16
	.byte	28
	.byte	40
	.byte	50
	.byte	62
	.byte	74
	.byte	86
	.byte	52
	.byte	104
	.byte	116
	.byte	-128
	.byte	56
	.byte	-114
	.byte	-102
	.byte	-90
	.byte	15
	.byte	61
	.byte	103
	.byte	-115
	.byte	60
	.byte	-81
	.byte	-80
	.byte	-76
	.byte	64
	.byte	-79
	.byte	-72
	.byte	-68
	.byte	68
	.byte	-75
	.byte	-64
	.byte	-60
	.byte	19
	.byte	65
	.byte	107
	.byte	-111
	.byte	72
	.byte	-78
	.byte	-56
	.byte	-54
	.byte	76
	.byte	-71
	.byte	-50
	.byte	-46
	.byte	80
	.byte	-67
	.byte	-42
	.byte	-38
	.byte	23
	.byte	69
	.byte	111
	.byte	-107
	.byte	84
	.byte	-74
	.byte	-52
	.byte	-34
	.byte	88
	.byte	-63
	.byte	-32
	.byte	-28
	.byte	92
	.byte	-59
	.byte	-24
	.byte	-20
	.byte	8
	.byte	20
	.byte	32
	.byte	44
	.byte	54
	.byte	66
	.byte	78
	.byte	90
	.byte	96
	.byte	108
	.byte	120
	.byte	-124
	.byte	98
	.byte	-110
	.byte	-98
	.byte	-86
	.byte	27
	.byte	73
	.byte	115
	.byte	-103
	.byte	102
	.byte	-77
	.byte	-69
	.byte	-61
	.byte	106
	.byte	-55
	.byte	-47
	.byte	-39
	.byte	110
	.byte	-53
	.byte	-29
	.byte	-21
	.byte	31
	.byte	77
	.byte	119
	.byte	-99
	.byte	114
	.byte	-70
	.byte	-48
	.byte	-30
	.byte	118
	.byte	-49
	.byte	-16
	.byte	-15
	.byte	122
	.byte	-45
	.byte	-14
	.byte	-11
	.byte	35
	.byte	81
	.byte	123
	.byte	-95
	.byte	126
	.byte	-66
	.byte	-44
	.byte	-26
	.byte	-126
	.byte	-41
	.byte	-13
	.byte	-7
	.byte	-122
	.byte	-37
	.byte	-10
	.byte	-5
	.byte	-1
	.byte	12
	.byte	24
	.byte	36
	.byte	48
	.byte	58
	.byte	70
	.byte	82
	.byte	94
	.byte	100
	.byte	112
	.byte	124
	.byte	-120
	.byte	-118
	.byte	-106
	.byte	-94
	.byte	39
	.byte	85
	.byte	127
	.byte	-91
	.byte	-116
	.byte	-82
	.byte	-73
	.byte	-65
	.byte	-112
	.byte	-57
	.byte	-51
	.byte	-43
	.byte	-108
	.byte	-35
	.byte	-33
	.byte	-25
	.byte	43
	.byte	89
	.byte	-125
	.byte	-87
	.byte	-104
	.byte	-62
	.byte	-40
	.byte	-22
	.byte	-100
	.byte	-31
	.byte	-17
	.byte	-12
	.byte	-96
	.byte	-27
	.byte	-8
	.byte	-6
	.byte	-2
	.byte	47
	.byte	93
	.byte	-121
	.byte	-92
	.byte	-83
	.byte	-58
	.byte	-36
	.byte	-88
	.byte	-23
	.byte	-18
	.byte	-9
	.byte	-3
	.byte	-84
	.byte	-19
	.byte	-4
	.section	.bss.music,"aw",@nobits
	.type	music, @object
	.size	music, 2
music:
	.zero	2
	.section	.bss.effect,"aw",@nobits
	.type	effect, @object
	.size	effect, 2
effect:
	.zero	2
	.section	.bss.music_wait,"aw",@nobits
	.type	music_wait, @object
	.size	music_wait, 1
music_wait:
	.zero	1
	.section	.bss.effect_wait,"aw",@nobits
	.type	effect_wait, @object
	.size	effect_wait, 1
effect_wait:
	.zero	1
	.section	.bss.effect_mask,"aw",@nobits
	.type	effect_mask, @object
	.size	effect_mask, 1
effect_mask:
	.zero	1
	.section	.bss.music_state,"aw",@nobits
	.type	music_state, @object
	.size	music_state, 16
music_state:
	.zero	16
	.section	.bss.effect_state,"aw",@nobits
	.type	effect_state, @object
	.size	effect_state, 16
effect_state:
	.zero	16
.global	game_sfx
	.section	.bss.game_sfx,"aw",@nobits
	.type	game_sfx, @object
	.size	game_sfx, 1
game_sfx:
	.zero	1
.global	game_music_frames
	.section	.bss.game_music_frames,"aw",@nobits
	.type	game_music_frames, @object
	.size	game_music_frames, 2
game_music_frames:
	.zero	2
.global	game_music_track
	.section	.bss.game_music_track,"aw",@nobits
	.type	game_music_track, @object
	.size	game_music_track, 1
game_music_track:
	.zero	1
	.section	.text.GameAudioStart,"ax",@progbits
.global	GameAudioStart
	.type	GameAudioStart, @function
GameAudioStart:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,gauntlet_frontend	 ;  gauntlet_frontend, gauntlet_frontend
	cpse r24,__zero_reg__	 ;  gauntlet_frontend,
	rjmp .L3	 ; 
	ldi r24,lo8(2)	 ;  D.2604,
	ldi r25,0	 ;  D.2604
	rjmp .L2	 ; 
.L3:
	ldi r24,0	 ;  D.2604
	ldi r25,0	 ;  D.2604
.L2:
	sts music+1,r25	 ;  music, D.2604
	sts music,r24	 ;  music, D.2604
	sts music_wait,__zero_reg__	 ;  music_wait,
	sts effect+1,__zero_reg__	 ;  effect,
	sts effect,__zero_reg__	 ;  effect,
	sts effect_wait,__zero_reg__	 ;  effect_wait,
	sts game_sfx,__zero_reg__	 ;  game_sfx,
	sts game_music_frames+1,__zero_reg__	 ;  game_music_frames,
	sts game_music_frames,__zero_reg__	 ;  game_music_frames,
	ldi r24,lo8(16)	 ;  tmp46,
	ldi r30,lo8(music_state)	 ;  tmp45,
	ldi r31,hi8(music_state)	 ; ,
	movw r26,r30	 ; , tmp45
	0:
	st X+,__zero_reg__	 ; 
	dec r24	 ;  tmp46
	brne 0b
	ret
	.size	GameAudioStart, .-GameAudioStart
	.section	.progmem.data.game_cues,"a",@progbits
	.type	game_cues, @object
	.size	game_cues, 54
game_cues:
 ;  id:
	.byte	38
 ;  stream:
	.word	-10424
 ;  id:
	.byte	18
 ;  stream:
	.word	-11861
 ;  id:
	.byte	-45
 ;  stream:
	.word	-11727
 ;  id:
	.byte	104
 ;  stream:
	.word	-11467
 ;  id:
	.byte	35
 ;  stream:
	.word	-11127
 ;  id:
	.byte	17
 ;  stream:
	.word	32064
 ;  id:
	.byte	100
 ;  stream:
	.word	-32320
 ;  id:
	.byte	37
 ;  stream:
	.word	nes_sound_25
 ;  id:
	.byte	-94
 ;  stream:
	.word	-23964
 ;  id:
	.byte	16
 ;  stream:
	.word	-32768
 ;  id:
	.byte	24
 ;  stream:
	.word	32186
 ;  id:
	.byte	22
 ;  stream:
	.word	-222
 ;  id:
	.byte	26
 ;  stream:
	.word	-11177
 ;  id:
	.byte	91
 ;  stream:
	.word	32236
 ;  id:
	.byte	87
 ;  stream:
	.word	-11341
 ;  id:
	.byte	92
 ;  stream:
	.word	-11405
 ;  id:
	.byte	15
 ;  stream:
	.word	-32150
 ;  id:
	.byte	85
 ;  stream:
	.word	-32022
/* #APP */
	.global game_cues
	.global effect, effect_wait, effect_mask, effect_state
	.global music, music_wait, music_state
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
