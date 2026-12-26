/* Maintained AVR assembly for the canonical normal128K cartridge.
 * Migrated from Gauntlet.c using the verified
 * existing instruction sequence. This initial conversion is behavior/size
 * neutral; it is not a claim that compiler-emitted code is hand-optimized.
 * The C original remains a reference for alternate builds and regression work.
 * Do not regenerate over manual assembly changes. See normal-asm/README.md.
 */
	.file	"Gauntlet.c"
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
 ;  -D VRAM_TILES_V=24 -D RTLIST_ENABLE=0 ../Gauntlet.c -mn-flash=1
 ;  -mno-skip-bug -mstrict-X -mcall-prologues -mmcu=avr5
 ;  -auxbase-strip /home/datastream/dev/uzebox-master/demos/Gauntlet/normal-asm/Gauntlet.S
 ;  -g0 -Os -Wall -Wextra -std=gnu99 -fsigned-char -ffunction-sections
 ;  -fdata-sections -fno-toplevel-reorder -fno-tree-switch-conversion
 ;  -fno-strict-aliasing -fno-common -fno-move-loop-invariants
 ;  -fira-algorithm=priority -fno-tree-dce -fno-tree-coalesce-vars
 ;  -fno-tree-forwprop -fno-tree-reassoc -fno-tree-fre -ftree-loop-optimize
 ;  -fno-if-conversion -fno-gcse -fno-tree-dominator-opts -fverbose-asm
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
 ;  -ffunction-sections -fgcse-lm -fgnu-runtime -fgnu-unique
 ;  -fguess-branch-probability -fhoist-adjacent-loads -fident
 ;  -fif-conversion2 -findirect-inlining -finline -finline-atomics
 ;  -finline-functions -finline-functions-called-once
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
 ;  -ftree-ch -ftree-copy-prop -ftree-copyrename -ftree-dse
 ;  -ftree-loop-if-convert -ftree-loop-im -ftree-loop-ivcanon
 ;  -ftree-loop-optimize -ftree-parallelize-loops= -ftree-phiprop
 ;  -ftree-pre -ftree-pta -ftree-scev-cprop -ftree-sink -ftree-slsr
 ;  -ftree-sra -ftree-tail-merge -ftree-ter -ftree-vrp -funit-at-a-time
 ;  -fverbose-asm -fzero-initialized-in-bss -mcall-prologues -mstrict-X

/* #APP */
	.global gauntlet_bl5
.set gauntlet_bl5,1
/* #NOAPP */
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
	.section	.progmem.data.pair_sequence,"a",@progbits
	.type	pair_sequence, @object
	.size	pair_sequence, 257
pair_sequence:
	.byte	0
	.byte	0
	.byte	1
	.byte	0
	.byte	2
	.byte	0
	.byte	3
	.byte	0
	.byte	4
	.byte	0
	.byte	5
	.byte	0
	.byte	6
	.byte	0
	.byte	7
	.byte	0
	.byte	8
	.byte	0
	.byte	9
	.byte	0
	.byte	10
	.byte	0
	.byte	11
	.byte	0
	.byte	12
	.byte	0
	.byte	13
	.byte	0
	.byte	14
	.byte	0
	.byte	15
	.byte	1
	.byte	1
	.byte	2
	.byte	1
	.byte	3
	.byte	1
	.byte	4
	.byte	1
	.byte	5
	.byte	1
	.byte	6
	.byte	1
	.byte	7
	.byte	1
	.byte	8
	.byte	1
	.byte	9
	.byte	1
	.byte	10
	.byte	1
	.byte	11
	.byte	1
	.byte	12
	.byte	1
	.byte	13
	.byte	1
	.byte	14
	.byte	1
	.byte	15
	.byte	2
	.byte	2
	.byte	3
	.byte	2
	.byte	4
	.byte	2
	.byte	5
	.byte	2
	.byte	6
	.byte	2
	.byte	7
	.byte	2
	.byte	8
	.byte	2
	.byte	9
	.byte	2
	.byte	10
	.byte	2
	.byte	11
	.byte	2
	.byte	12
	.byte	2
	.byte	13
	.byte	2
	.byte	14
	.byte	2
	.byte	15
	.byte	3
	.byte	3
	.byte	4
	.byte	3
	.byte	5
	.byte	3
	.byte	6
	.byte	3
	.byte	7
	.byte	3
	.byte	8
	.byte	3
	.byte	9
	.byte	3
	.byte	10
	.byte	3
	.byte	11
	.byte	3
	.byte	12
	.byte	3
	.byte	13
	.byte	3
	.byte	14
	.byte	3
	.byte	15
	.byte	4
	.byte	4
	.byte	5
	.byte	4
	.byte	6
	.byte	4
	.byte	7
	.byte	4
	.byte	8
	.byte	4
	.byte	9
	.byte	4
	.byte	10
	.byte	4
	.byte	11
	.byte	4
	.byte	12
	.byte	4
	.byte	13
	.byte	4
	.byte	14
	.byte	4
	.byte	15
	.byte	5
	.byte	5
	.byte	6
	.byte	5
	.byte	7
	.byte	5
	.byte	8
	.byte	5
	.byte	9
	.byte	5
	.byte	10
	.byte	5
	.byte	11
	.byte	5
	.byte	12
	.byte	5
	.byte	13
	.byte	5
	.byte	14
	.byte	5
	.byte	15
	.byte	6
	.byte	6
	.byte	7
	.byte	6
	.byte	8
	.byte	6
	.byte	9
	.byte	6
	.byte	10
	.byte	6
	.byte	11
	.byte	6
	.byte	12
	.byte	6
	.byte	13
	.byte	6
	.byte	14
	.byte	6
	.byte	15
	.byte	7
	.byte	7
	.byte	8
	.byte	7
	.byte	9
	.byte	7
	.byte	10
	.byte	7
	.byte	11
	.byte	7
	.byte	12
	.byte	7
	.byte	13
	.byte	7
	.byte	14
	.byte	7
	.byte	15
	.byte	8
	.byte	8
	.byte	9
	.byte	8
	.byte	10
	.byte	8
	.byte	11
	.byte	8
	.byte	12
	.byte	8
	.byte	13
	.byte	8
	.byte	14
	.byte	8
	.byte	15
	.byte	9
	.byte	9
	.byte	10
	.byte	9
	.byte	11
	.byte	9
	.byte	12
	.byte	9
	.byte	13
	.byte	9
	.byte	14
	.byte	9
	.byte	15
	.byte	10
	.byte	10
	.byte	11
	.byte	10
	.byte	12
	.byte	10
	.byte	13
	.byte	10
	.byte	14
	.byte	10
	.byte	15
	.byte	11
	.byte	11
	.byte	12
	.byte	11
	.byte	13
	.byte	11
	.byte	14
	.byte	11
	.byte	15
	.byte	12
	.byte	12
	.byte	13
	.byte	12
	.byte	14
	.byte	12
	.byte	15
	.byte	13
	.byte	13
	.byte	14
	.byte	13
	.byte	15
	.byte	14
	.byte	14
	.byte	15
	.byte	15
	.byte	0
	.section	.progmem.data.pair_encode,"a",@progbits
	.p2align	8
	.type	pair_encode, @object
	.size	pair_encode, 256
pair_encode:
	.byte	0
	.byte	1
	.byte	3
	.byte	5
	.byte	7
	.byte	9
	.byte	11
	.byte	13
	.byte	15
	.byte	17
	.byte	19
	.byte	21
	.byte	23
	.byte	25
	.byte	27
	.byte	29
	.byte	2
	.byte	31
	.byte	32
	.byte	34
	.byte	36
	.byte	38
	.byte	40
	.byte	42
	.byte	44
	.byte	46
	.byte	48
	.byte	50
	.byte	52
	.byte	54
	.byte	56
	.byte	58
	.byte	4
	.byte	33
	.byte	60
	.byte	61
	.byte	63
	.byte	65
	.byte	67
	.byte	69
	.byte	71
	.byte	73
	.byte	75
	.byte	77
	.byte	79
	.byte	81
	.byte	83
	.byte	85
	.byte	6
	.byte	35
	.byte	62
	.byte	87
	.byte	88
	.byte	90
	.byte	92
	.byte	94
	.byte	96
	.byte	98
	.byte	100
	.byte	102
	.byte	104
	.byte	106
	.byte	108
	.byte	110
	.byte	8
	.byte	37
	.byte	64
	.byte	89
	.byte	112
	.byte	113
	.byte	115
	.byte	117
	.byte	119
	.byte	121
	.byte	123
	.byte	125
	.byte	127
	.byte	-127
	.byte	-125
	.byte	-123
	.byte	10
	.byte	39
	.byte	66
	.byte	91
	.byte	114
	.byte	-121
	.byte	-120
	.byte	-118
	.byte	-116
	.byte	-114
	.byte	-112
	.byte	-110
	.byte	-108
	.byte	-106
	.byte	-104
	.byte	-102
	.byte	12
	.byte	41
	.byte	68
	.byte	93
	.byte	116
	.byte	-119
	.byte	-100
	.byte	-99
	.byte	-97
	.byte	-95
	.byte	-93
	.byte	-91
	.byte	-89
	.byte	-87
	.byte	-85
	.byte	-83
	.byte	14
	.byte	43
	.byte	70
	.byte	95
	.byte	118
	.byte	-117
	.byte	-98
	.byte	-81
	.byte	-80
	.byte	-78
	.byte	-76
	.byte	-74
	.byte	-72
	.byte	-70
	.byte	-68
	.byte	-66
	.byte	16
	.byte	45
	.byte	72
	.byte	97
	.byte	120
	.byte	-115
	.byte	-96
	.byte	-79
	.byte	-64
	.byte	-63
	.byte	-61
	.byte	-59
	.byte	-57
	.byte	-55
	.byte	-53
	.byte	-51
	.byte	18
	.byte	47
	.byte	74
	.byte	99
	.byte	122
	.byte	-113
	.byte	-94
	.byte	-77
	.byte	-62
	.byte	-49
	.byte	-48
	.byte	-46
	.byte	-44
	.byte	-42
	.byte	-40
	.byte	-38
	.byte	20
	.byte	49
	.byte	76
	.byte	101
	.byte	124
	.byte	-111
	.byte	-92
	.byte	-75
	.byte	-60
	.byte	-47
	.byte	-36
	.byte	-35
	.byte	-33
	.byte	-31
	.byte	-29
	.byte	-27
	.byte	22
	.byte	51
	.byte	78
	.byte	103
	.byte	126
	.byte	-109
	.byte	-90
	.byte	-73
	.byte	-58
	.byte	-45
	.byte	-34
	.byte	-25
	.byte	-24
	.byte	-22
	.byte	-20
	.byte	-18
	.byte	24
	.byte	53
	.byte	80
	.byte	105
	.byte	-128
	.byte	-107
	.byte	-88
	.byte	-71
	.byte	-56
	.byte	-43
	.byte	-32
	.byte	-23
	.byte	-16
	.byte	-15
	.byte	-13
	.byte	-11
	.byte	26
	.byte	55
	.byte	82
	.byte	107
	.byte	-126
	.byte	-105
	.byte	-86
	.byte	-69
	.byte	-54
	.byte	-41
	.byte	-30
	.byte	-21
	.byte	-14
	.byte	-9
	.byte	-8
	.byte	-6
	.byte	28
	.byte	57
	.byte	84
	.byte	109
	.byte	-124
	.byte	-103
	.byte	-84
	.byte	-67
	.byte	-52
	.byte	-39
	.byte	-28
	.byte	-19
	.byte	-12
	.byte	-7
	.byte	-4
	.byte	-3
	.byte	-1
	.byte	30
	.byte	59
	.byte	86
	.byte	111
	.byte	-122
	.byte	-101
	.byte	-82
	.byte	-65
	.byte	-50
	.byte	-37
	.byte	-26
	.byte	-17
	.byte	-10
	.byte	-5
	.byte	-2
	.section	.progmem.data.pair_decode,"a",@progbits
	.p2align	8
	.type	pair_decode, @object
	.size	pair_decode, 256
pair_decode:
	.byte	0
	.byte	1
	.byte	16
	.byte	2
	.byte	32
	.byte	3
	.byte	48
	.byte	4
	.byte	64
	.byte	5
	.byte	80
	.byte	6
	.byte	96
	.byte	7
	.byte	112
	.byte	8
	.byte	-128
	.byte	9
	.byte	-112
	.byte	10
	.byte	-96
	.byte	11
	.byte	-80
	.byte	12
	.byte	-64
	.byte	13
	.byte	-48
	.byte	14
	.byte	-32
	.byte	15
	.byte	-15
	.byte	17
	.byte	18
	.byte	33
	.byte	19
	.byte	49
	.byte	20
	.byte	65
	.byte	21
	.byte	81
	.byte	22
	.byte	97
	.byte	23
	.byte	113
	.byte	24
	.byte	-127
	.byte	25
	.byte	-111
	.byte	26
	.byte	-95
	.byte	27
	.byte	-79
	.byte	28
	.byte	-63
	.byte	29
	.byte	-47
	.byte	30
	.byte	-31
	.byte	31
	.byte	-14
	.byte	34
	.byte	35
	.byte	50
	.byte	36
	.byte	66
	.byte	37
	.byte	82
	.byte	38
	.byte	98
	.byte	39
	.byte	114
	.byte	40
	.byte	-126
	.byte	41
	.byte	-110
	.byte	42
	.byte	-94
	.byte	43
	.byte	-78
	.byte	44
	.byte	-62
	.byte	45
	.byte	-46
	.byte	46
	.byte	-30
	.byte	47
	.byte	-13
	.byte	51
	.byte	52
	.byte	67
	.byte	53
	.byte	83
	.byte	54
	.byte	99
	.byte	55
	.byte	115
	.byte	56
	.byte	-125
	.byte	57
	.byte	-109
	.byte	58
	.byte	-93
	.byte	59
	.byte	-77
	.byte	60
	.byte	-61
	.byte	61
	.byte	-45
	.byte	62
	.byte	-29
	.byte	63
	.byte	-12
	.byte	68
	.byte	69
	.byte	84
	.byte	70
	.byte	100
	.byte	71
	.byte	116
	.byte	72
	.byte	-124
	.byte	73
	.byte	-108
	.byte	74
	.byte	-92
	.byte	75
	.byte	-76
	.byte	76
	.byte	-60
	.byte	77
	.byte	-44
	.byte	78
	.byte	-28
	.byte	79
	.byte	-11
	.byte	85
	.byte	86
	.byte	101
	.byte	87
	.byte	117
	.byte	88
	.byte	-123
	.byte	89
	.byte	-107
	.byte	90
	.byte	-91
	.byte	91
	.byte	-75
	.byte	92
	.byte	-59
	.byte	93
	.byte	-43
	.byte	94
	.byte	-27
	.byte	95
	.byte	-10
	.byte	102
	.byte	103
	.byte	118
	.byte	104
	.byte	-122
	.byte	105
	.byte	-106
	.byte	106
	.byte	-90
	.byte	107
	.byte	-74
	.byte	108
	.byte	-58
	.byte	109
	.byte	-42
	.byte	110
	.byte	-26
	.byte	111
	.byte	-9
	.byte	119
	.byte	120
	.byte	-121
	.byte	121
	.byte	-105
	.byte	122
	.byte	-89
	.byte	123
	.byte	-73
	.byte	124
	.byte	-57
	.byte	125
	.byte	-41
	.byte	126
	.byte	-25
	.byte	127
	.byte	-8
	.byte	-120
	.byte	-119
	.byte	-104
	.byte	-118
	.byte	-88
	.byte	-117
	.byte	-72
	.byte	-116
	.byte	-56
	.byte	-115
	.byte	-40
	.byte	-114
	.byte	-24
	.byte	-113
	.byte	-7
	.byte	-103
	.byte	-102
	.byte	-87
	.byte	-101
	.byte	-71
	.byte	-100
	.byte	-55
	.byte	-99
	.byte	-39
	.byte	-98
	.byte	-23
	.byte	-97
	.byte	-6
	.byte	-86
	.byte	-85
	.byte	-70
	.byte	-84
	.byte	-54
	.byte	-83
	.byte	-38
	.byte	-82
	.byte	-22
	.byte	-81
	.byte	-5
	.byte	-69
	.byte	-68
	.byte	-53
	.byte	-67
	.byte	-37
	.byte	-66
	.byte	-21
	.byte	-65
	.byte	-4
	.byte	-52
	.byte	-51
	.byte	-36
	.byte	-50
	.byte	-20
	.byte	-49
	.byte	-3
	.byte	-35
	.byte	-34
	.byte	-19
	.byte	-33
	.byte	-2
	.byte	-18
	.byte	-17
	.byte	-1
	.byte	-16
	.section	.progmem.data.bg_pairs,"a",@progbits
	.type	bg_pairs, @object
	.size	bg_pairs, 64
bg_pairs:
	.byte	0
	.byte	1
	.byte	3
	.byte	5
	.byte	2
	.byte	31
	.byte	32
	.byte	34
	.byte	4
	.byte	33
	.byte	60
	.byte	61
	.byte	6
	.byte	35
	.byte	62
	.byte	87
	.byte	0
	.byte	9
	.byte	11
	.byte	13
	.byte	10
	.byte	-121
	.byte	-120
	.byte	-118
	.byte	12
	.byte	-119
	.byte	-100
	.byte	-99
	.byte	14
	.byte	-117
	.byte	-98
	.byte	-81
	.byte	0
	.byte	17
	.byte	19
	.byte	21
	.byte	18
	.byte	-49
	.byte	-48
	.byte	-46
	.byte	20
	.byte	-47
	.byte	-36
	.byte	-35
	.byte	22
	.byte	-45
	.byte	-34
	.byte	-25
	.byte	0
	.byte	25
	.byte	27
	.byte	29
	.byte	26
	.byte	-9
	.byte	-8
	.byte	-6
	.byte	28
	.byte	-7
	.byte	-4
	.byte	-3
	.byte	-1
	.byte	-10
	.byte	-5
	.byte	-2
	.section	.progmem.data.hero_speed,"a",@progbits
	.type	hero_speed, @object
	.size	hero_speed, 8
hero_speed:
	.byte	1
	.byte	2
	.byte	2
	.byte	3
	.byte	2
	.byte	3
	.byte	3
	.byte	4
	.section	.progmem.data.hero_diagonal,"a",@progbits
	.type	hero_diagonal, @object
	.size	hero_diagonal, 8
hero_diagonal:
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	1
	.byte	2
	.byte	2
	.byte	3
	.section	.progmem.data.hero_melee,"a",@progbits
	.type	hero_melee, @object
	.size	hero_melee, 8
hero_melee:
	.byte	3
	.byte	2
	.byte	1
	.byte	1
	.byte	4
	.byte	3
	.byte	2
	.byte	2
	.section	.progmem.data.hero_melee_generator,"a",@progbits
	.type	hero_melee_generator, @object
	.size	hero_melee_generator, 8
hero_melee_generator:
	.byte	2
	.byte	1
	.byte	0
	.byte	0
	.byte	3
	.byte	1
	.byte	0
	.byte	0
	.section	.progmem.data.hero_melee_phase,"a",@progbits
	.type	hero_melee_phase, @object
	.size	hero_melee_phase, 8
hero_melee_phase:
	.byte	1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.section	.progmem.data.hero_shot,"a",@progbits
	.type	hero_shot, @object
	.size	hero_shot, 4
hero_shot:
	.byte	3
	.byte	1
	.byte	2
	.byte	1
	.section	.progmem.data.hero_grunt,"a",@progbits
	.type	hero_grunt, @object
	.size	hero_grunt, 12
hero_grunt:
	.byte	4
	.byte	6
	.byte	8
	.byte	4
	.byte	5
	.byte	7
	.byte	5
	.byte	7
	.byte	10
	.byte	4
	.byte	6
	.byte	9
	.section	.progmem.data.hero_ghost,"a",@progbits
	.type	hero_ghost, @object
	.size	hero_ghost, 8
hero_ghost:
	.byte	8
	.byte	7
	.byte	10
	.byte	9
	.byte	7
	.byte	6
	.byte	9
	.byte	8
	.section	.progmem.data.hero_potion_power,"a",@progbits
	.type	hero_potion_power, @object
	.size	hero_potion_power, 32
hero_potion_power:
	.byte	2
	.byte	2
	.byte	0
	.byte	0
	.byte	2
	.byte	3
	.byte	0
	.byte	1
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	1
	.byte	1
	.byte	3
	.byte	3
	.byte	1
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.section	.progmem.data.bg_encode,"a",@progbits
	.type	wall_shape_rows, @object
	.size	wall_shape_rows, 32
wall_shape_rows:
	.byte	0
	.byte	8
	.byte	16
	.byte	24
	.byte	0
	.byte	8
	.byte	16
	.byte	24
	.byte	32
	.byte	40
	.byte	48
	.byte	56
	.byte	32
	.byte	64
	.byte	48
	.byte	72
	.byte	0
	.byte	8
	.byte	16
	.byte	24
	.byte	0
	.byte	8
	.byte	16
	.byte	24
	.byte	32
	.byte	40
	.byte	80
	.byte	88
	.byte	32
	.byte	64
	.byte	80
	.byte	96
	.section	.progmem.data.wall_shape,"a",@progbits
	.type	wall_shape, @object
	.size	wall_shape, 104
wall_shape:
	.byte	0
	.byte	0
	.byte	1
	.byte	1
	.byte	0
	.byte	0
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	3
	.byte	4
	.byte	2
	.byte	2
	.byte	3
	.byte	4
	.byte	5
	.byte	5
	.byte	6
	.byte	6
	.byte	5
	.byte	5
	.byte	7
	.byte	7
	.byte	8
	.byte	8
	.byte	9
	.byte	10
	.byte	8
	.byte	8
	.byte	11
	.byte	12
	.byte	13
	.byte	13
	.byte	14
	.byte	14
	.byte	13
	.byte	13
	.byte	14
	.byte	14
	.byte	15
	.byte	15
	.byte	16
	.byte	17
	.byte	15
	.byte	15
	.byte	16
	.byte	17
	.byte	19
	.byte	19
	.byte	20
	.byte	20
	.byte	19
	.byte	19
	.byte	21
	.byte	21
	.byte	22
	.byte	22
	.byte	23
	.byte	24
	.byte	22
	.byte	22
	.byte	25
	.byte	26
	.byte	27
	.byte	27
	.byte	28
	.byte	18
	.byte	27
	.byte	27
	.byte	28
	.byte	18
	.byte	29
	.byte	29
	.byte	30
	.byte	31
	.byte	29
	.byte	29
	.byte	33
	.byte	34
	.byte	37
	.byte	37
	.byte	36
	.byte	36
	.byte	37
	.byte	37
	.byte	38
	.byte	38
	.byte	39
	.byte	39
	.byte	40
	.byte	41
	.byte	39
	.byte	39
	.byte	32
	.byte	35
	.byte	42
	.byte	42
	.byte	43
	.byte	44
	.byte	42
	.byte	42
	.byte	45
	.byte	46
	.section	.progmem.data.wall_dx,"a",@progbits
	.type	wall_dx, @object
	.size	wall_dx, 8
wall_dx:
	.byte	-2
	.byte	0
	.byte	2
	.byte	-2
	.byte	2
	.byte	-2
	.byte	0
	.byte	2
	.section	.progmem.data.wall_dy,"a",@progbits
	.type	wall_dy, @object
	.size	wall_dy, 8
wall_dy:
	.byte	-2
	.byte	-2
	.byte	-2
	.byte	0
	.byte	0
	.byte	2
	.byte	2
	.byte	2
	.section	.progmem.data.wall_art,"a",@progbits
	.type	wall_art, @object
	.size	wall_art, 376
wall_art:
	.byte	1
	.byte	2
	.byte	9
	.byte	10
	.byte	1
	.byte	2
	.byte	3
	.byte	4
	.byte	1
	.byte	11
	.byte	9
	.byte	12
	.byte	1
	.byte	11
	.byte	3
	.byte	8
	.byte	1
	.byte	11
	.byte	3
	.byte	13
	.byte	11
	.byte	2
	.byte	12
	.byte	10
	.byte	11
	.byte	2
	.byte	7
	.byte	4
	.byte	11
	.byte	2
	.byte	13
	.byte	4
	.byte	11
	.byte	11
	.byte	12
	.byte	12
	.byte	11
	.byte	11
	.byte	7
	.byte	8
	.byte	11
	.byte	11
	.byte	7
	.byte	13
	.byte	11
	.byte	11
	.byte	13
	.byte	8
	.byte	11
	.byte	11
	.byte	13
	.byte	13
	.byte	3
	.byte	4
	.byte	9
	.byte	10
	.byte	3
	.byte	4
	.byte	3
	.byte	4
	.byte	3
	.byte	6
	.byte	9
	.byte	12
	.byte	3
	.byte	6
	.byte	3
	.byte	8
	.byte	3
	.byte	6
	.byte	3
	.byte	13
	.byte	3
	.byte	13
	.byte	3
	.byte	13
	.byte	5
	.byte	4
	.byte	12
	.byte	10
	.byte	5
	.byte	4
	.byte	7
	.byte	4
	.byte	5
	.byte	4
	.byte	13
	.byte	4
	.byte	5
	.byte	6
	.byte	12
	.byte	12
	.byte	5
	.byte	6
	.byte	7
	.byte	8
	.byte	5
	.byte	6
	.byte	7
	.byte	13
	.byte	5
	.byte	6
	.byte	13
	.byte	8
	.byte	5
	.byte	6
	.byte	13
	.byte	13
	.byte	3
	.byte	13
	.byte	9
	.byte	12
	.byte	3
	.byte	13
	.byte	3
	.byte	8
	.byte	5
	.byte	13
	.byte	12
	.byte	12
	.byte	5
	.byte	13
	.byte	7
	.byte	8
	.byte	5
	.byte	13
	.byte	7
	.byte	13
	.byte	13
	.byte	6
	.byte	13
	.byte	8
	.byte	5
	.byte	13
	.byte	13
	.byte	8
	.byte	5
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	6
	.byte	13
	.byte	13
	.byte	13
	.byte	4
	.byte	7
	.byte	4
	.byte	13
	.byte	4
	.byte	12
	.byte	10
	.byte	13
	.byte	4
	.byte	13
	.byte	4
	.byte	13
	.byte	6
	.byte	12
	.byte	12
	.byte	13
	.byte	6
	.byte	7
	.byte	8
	.byte	13
	.byte	6
	.byte	7
	.byte	13
	.byte	13
	.byte	13
	.byte	12
	.byte	12
	.byte	13
	.byte	13
	.byte	7
	.byte	8
	.byte	13
	.byte	13
	.byte	7
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	8
	.byte	13
	.byte	13
	.byte	13
	.byte	13
	.byte	14
	.byte	15
	.byte	22
	.byte	23
	.byte	14
	.byte	15
	.byte	16
	.byte	17
	.byte	14
	.byte	24
	.byte	22
	.byte	25
	.byte	14
	.byte	24
	.byte	16
	.byte	21
	.byte	14
	.byte	24
	.byte	16
	.byte	26
	.byte	24
	.byte	15
	.byte	25
	.byte	23
	.byte	24
	.byte	15
	.byte	20
	.byte	17
	.byte	24
	.byte	15
	.byte	26
	.byte	17
	.byte	24
	.byte	24
	.byte	25
	.byte	25
	.byte	24
	.byte	24
	.byte	20
	.byte	21
	.byte	24
	.byte	24
	.byte	20
	.byte	26
	.byte	24
	.byte	24
	.byte	26
	.byte	21
	.byte	24
	.byte	24
	.byte	26
	.byte	26
	.byte	16
	.byte	17
	.byte	22
	.byte	23
	.byte	16
	.byte	17
	.byte	16
	.byte	17
	.byte	16
	.byte	19
	.byte	22
	.byte	25
	.byte	16
	.byte	19
	.byte	16
	.byte	21
	.byte	16
	.byte	19
	.byte	16
	.byte	26
	.byte	16
	.byte	26
	.byte	16
	.byte	26
	.byte	18
	.byte	17
	.byte	25
	.byte	23
	.byte	18
	.byte	17
	.byte	20
	.byte	17
	.byte	18
	.byte	17
	.byte	26
	.byte	17
	.byte	18
	.byte	19
	.byte	25
	.byte	25
	.byte	18
	.byte	19
	.byte	20
	.byte	21
	.byte	18
	.byte	19
	.byte	20
	.byte	26
	.byte	18
	.byte	19
	.byte	26
	.byte	21
	.byte	18
	.byte	19
	.byte	26
	.byte	26
	.byte	16
	.byte	26
	.byte	22
	.byte	25
	.byte	16
	.byte	26
	.byte	16
	.byte	21
	.byte	18
	.byte	26
	.byte	25
	.byte	25
	.byte	18
	.byte	26
	.byte	20
	.byte	21
	.byte	18
	.byte	26
	.byte	20
	.byte	26
	.byte	26
	.byte	19
	.byte	26
	.byte	21
	.byte	18
	.byte	26
	.byte	26
	.byte	21
	.byte	18
	.byte	26
	.byte	26
	.byte	26
	.byte	26
	.byte	19
	.byte	26
	.byte	26
	.byte	26
	.byte	17
	.byte	20
	.byte	17
	.byte	26
	.byte	17
	.byte	25
	.byte	23
	.byte	26
	.byte	17
	.byte	26
	.byte	17
	.byte	26
	.byte	19
	.byte	25
	.byte	25
	.byte	26
	.byte	19
	.byte	20
	.byte	21
	.byte	26
	.byte	19
	.byte	20
	.byte	26
	.byte	26
	.byte	26
	.byte	25
	.byte	25
	.byte	26
	.byte	26
	.byte	25
	.byte	21
	.byte	26
	.byte	26
	.byte	20
	.byte	26
	.byte	26
	.byte	26
	.byte	26
	.byte	21
	.byte	26
	.byte	26
	.byte	26
	.byte	26
.global	s240_enabled
	.section	.bss.s240_enabled,"aw",@nobits
	.type	s240_enabled, @object
	.size	s240_enabled, 1
s240_enabled:
	.zero	1
.global	s240_busy
	.section	.bss.s240_busy,"aw",@nobits
	.type	s240_busy, @object
	.size	s240_busy, 1
s240_busy:
	.zero	1
.global	s240_missed
	.section	.bss.s240_missed,"aw",@nobits
	.type	s240_missed, @object
	.size	s240_missed, 1
s240_missed:
	.zero	1
.global	s240_error
	.section	.bss.s240_error,"aw",@nobits
	.type	s240_error, @object
	.size	s240_error, 1
s240_error:
	.zero	1
.global	s240_fine
	.section	.bss.s240_fine,"aw",@nobits
	.type	s240_fine, @object
	.size	s240_fine, 1
s240_fine:
	.zero	1
.global	s240_yfine
	.section	.bss.s240_yfine,"aw",@nobits
	.type	s240_yfine, @object
	.size	s240_yfine, 1
s240_yfine:
	.zero	1
.global	s240_yields
	.section	.bss.s240_yields,"aw",@nobits
	.type	s240_yields, @object
	.size	s240_yields, 1
s240_yields:
	.zero	1
.global	s240_frames
	.section	.bss.s240_frames,"aw",@nobits
	.type	s240_frames, @object
	.size	s240_frames, 2
s240_frames:
	.zero	2
.global	s240_x
	.section	.bss.s240_x,"aw",@nobits
	.type	s240_x, @object
	.size	s240_x, 2
s240_x:
	.zero	2
.global	s240_y
	.section	.bss.s240_y,"aw",@nobits
	.type	s240_y, @object
	.size	s240_y, 2
s240_y:
	.zero	2
.global	s240_address
	.section	.bss.s240_address,"aw",@nobits
	.type	s240_address, @object
	.size	s240_address, 3
s240_address:
	.zero	3
.global	s240_stride_lo
	.section	.bss.s240_stride_lo,"aw",@nobits
	.type	s240_stride_lo, @object
	.size	s240_stride_lo, 1
s240_stride_lo:
	.zero	1
.global	s240_stride_hi
	.section	.bss.s240_stride_hi,"aw",@nobits
	.type	s240_stride_hi, @object
	.size	s240_stride_hi, 1
s240_stride_hi:
	.zero	1
.global	w_delta
	.section	.bss.w_delta,"aw",@nobits
	.type	w_delta, @object
	.size	w_delta, 1
w_delta:
	.zero	1
.global	w_head
	.section	.bss.w_head,"aw",@nobits
	.type	w_head, @object
	.size	w_head, 1
w_head:
	.zero	1
.global	w_groups
	.section	.bss.w_groups,"aw",@nobits
	.type	w_groups, @object
	.size	w_groups, 1
w_groups:
	.zero	1
.global	w_mixer
	.section	.bss.w_mixer,"aw",@nobits
	.type	w_mixer, @object
	.size	w_mixer, 2
w_mixer:
	.zero	2
.global	w_entry_bg
	.section	.bss.w_entry_bg,"aw",@nobits
	.type	w_entry_bg, @object
	.size	w_entry_bg, 2
w_entry_bg:
	.zero	2
.global	gauntlet_ready
	.section	.bss.gauntlet_ready,"aw",@nobits
	.type	gauntlet_ready, @object
	.size	gauntlet_ready, 1
gauntlet_ready:
	.zero	1
.global	gauntlet_spi_banks
	.section	.bss.gauntlet_spi_banks,"aw",@nobits
	.type	gauntlet_spi_banks, @object
	.size	gauntlet_spi_banks, 1
gauntlet_spi_banks:
	.zero	1
.global	gauntlet_vram_updates
	.section	.bss.gauntlet_vram_updates,"aw",@nobits
	.type	gauntlet_vram_updates, @object
	.size	gauntlet_vram_updates, 2
gauntlet_vram_updates:
	.zero	2
.global	gauntlet_level
	.section	.bss.gauntlet_level,"aw",@nobits
	.type	gauntlet_level, @object
	.size	gauntlet_level, 1
gauntlet_level:
	.zero	1
.global	gauntlet_level_request
	.section	.data.gauntlet_level_request,"aw",@progbits
	.type	gauntlet_level_request, @object
	.size	gauntlet_level_request, 1
gauntlet_level_request:
	.byte	-1
.global	gauntlet_frontend
	.section	.bss.gauntlet_frontend,"aw",@nobits
	.type	gauntlet_frontend, @object
	.size	gauntlet_frontend, 1
gauntlet_frontend:
	.zero	1
.global	gauntlet_frontend_skip
	.section	.bss.gauntlet_frontend_skip,"aw",@nobits
	.type	gauntlet_frontend_skip, @object
	.size	gauntlet_frontend_skip, 1
gauntlet_frontend_skip:
	.zero	1
.global	gauntlet_demo
	.section	.bss.gauntlet_demo,"aw",@nobits
	.type	gauntlet_demo, @object
	.size	gauntlet_demo, 1
gauntlet_demo:
	.zero	1
.global	gauntlet_online
	.section	.bss.gauntlet_online,"aw",@nobits
	.type	gauntlet_online, @object
	.size	gauntlet_online, 1
gauntlet_online:
	.zero	1
.set demo_position,serial
.set demo_wait,serial+2
.set demo_input,serial+3
.global	gauntlet_asset_crc
	.section	.bss.gauntlet_asset_crc,"aw",@nobits
	.type	gauntlet_asset_crc, @object
	.size	gauntlet_asset_crc, 2
gauntlet_asset_crc:
	.zero	2
.global	level_marker_tile
	.section	.data.level_marker_tile,"aw",@progbits
	.type	level_marker_tile, @object
	.size	level_marker_tile, 1
level_marker_tile:
	.byte	-8
	.section	.data.cached_x,"aw",@progbits
	.type	cached_x, @object
	.size	cached_x, 1
cached_x:
	.byte	-1
	.section	.data.cached_y,"aw",@progbits
	.type	cached_y, @object
	.size	cached_y, 1
cached_y:
	.byte	-1
	.section	.bss.sprite_count,"aw",@nobits
	.type	sprite_count, @object
	.size	sprite_count, 1
sprite_count:
	.zero	1
	.section	.bss.sprite_cells,"aw",@nobits
	.type	sprite_cells, @object
	.size	sprite_cells, 60
sprite_cells:
	.zero	60
	.section	.bss.hero_colors,"aw",@nobits
	.type	hero_colors, @object
	.size	hero_colors, 16
hero_colors:
	.zero	16
.global	hero_maps
	.section	.bss.hero_maps,"aw",@nobits
	.type	hero_maps, @object
	.size	hero_maps, 8
hero_maps:
	.zero	8
.global	pair_lut_dirty
	.section	.data.pair_lut_dirty,"aw",@progbits
	.type	pair_lut_dirty, @object
	.size	pair_lut_dirty, 1
pair_lut_dirty:
	.byte	1
	.section	.bss.hud_valid,"aw",@nobits
	.type	hud_valid, @object
	.size	hud_valid, 1
hud_valid:
	.zero	1
.global	hud_fg_colors
	.section	.bss.hud_fg_colors,"aw",@nobits
	.type	hud_fg_colors, @object
	.size	hud_fg_colors, 5
hud_fg_colors:
	.zero	5
	.section	.bss.join_notice,"aw",@nobits
	.type	join_notice, @object
	.size	join_notice, 1
join_notice:
	.zero	1
	.section	.progmem.data.error_font,"a",@progbits
	.type	error_font, @object
	.size	error_font, 130
error_font:
	.byte	126
	.byte	9
	.byte	9
	.byte	9
	.byte	126
	.byte	127
	.byte	73
	.byte	73
	.byte	73
	.byte	54
	.byte	62
	.byte	65
	.byte	65
	.byte	65
	.byte	34
	.byte	127
	.byte	65
	.byte	65
	.byte	65
	.byte	62
	.byte	127
	.byte	73
	.byte	73
	.byte	73
	.byte	65
	.byte	127
	.byte	9
	.byte	9
	.byte	9
	.byte	1
	.byte	62
	.byte	65
	.byte	73
	.byte	73
	.byte	122
	.byte	127
	.byte	8
	.byte	8
	.byte	8
	.byte	127
	.byte	0
	.byte	65
	.byte	127
	.byte	65
	.byte	0
	.byte	48
	.byte	64
	.byte	65
	.byte	63
	.byte	1
	.byte	127
	.byte	8
	.byte	20
	.byte	34
	.byte	65
	.byte	127
	.byte	64
	.byte	64
	.byte	64
	.byte	64
	.byte	127
	.byte	2
	.byte	12
	.byte	2
	.byte	127
	.byte	127
	.byte	2
	.byte	4
	.byte	8
	.byte	127
	.byte	62
	.byte	65
	.byte	65
	.byte	65
	.byte	62
	.byte	127
	.byte	9
	.byte	9
	.byte	9
	.byte	6
	.byte	62
	.byte	65
	.byte	81
	.byte	33
	.byte	94
	.byte	127
	.byte	9
	.byte	25
	.byte	41
	.byte	70
	.byte	70
	.byte	73
	.byte	73
	.byte	73
	.byte	49
	.byte	1
	.byte	1
	.byte	127
	.byte	1
	.byte	1
	.byte	63
	.byte	64
	.byte	64
	.byte	64
	.byte	63
	.byte	31
	.byte	32
	.byte	64
	.byte	32
	.byte	31
	.byte	63
	.byte	64
	.byte	56
	.byte	64
	.byte	63
	.byte	99
	.byte	20
	.byte	8
	.byte	20
	.byte	99
	.byte	3
	.byte	4
	.byte	120
	.byte	4
	.byte	3
	.byte	97
	.byte	81
	.byte	73
	.byte	69
	.byte	67
	.section	.text.ReadExact,"ax",@progbits
.global	ReadExact
	.type	ReadExact, @function
ReadExact:
	ldi r26,lo8(2)	 ; ,
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 4) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 2 */
/* stack size = 6 */
.L__stack_usage = 6
	movw r16,r22	 ;  count, count
	movw r20,r28	 ; ,
	subi r20,-1	 ; ,
	sbci r21,-1	 ; ,
	call pf_read	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L4	 ; 
	ldi r24,lo8(1)	 ;  D.4483,
	ldd r18,Y+1	 ;  got, got
	ldd r19,Y+2	 ;  got, got
	cp r18,r16	 ;  got, count
	cpc r19,r17	 ;  got, count
	breq .L2	 ; ,
.L4:
	ldi r24,0	 ;  D.4479
.L2:
/* epilogue start */
	adiw r28,2	 ; ,
	ldi r30, lo8(4)	 ; 
	jmp __epilogue_restores__ + ((18 - 4) * 2)	 ; 
	.size	ReadExact, .-ReadExact
	.section	.text.StreamAsset,"ax",@progbits
	.type	StreamAsset, @function
StreamAsset:
	ldi r26,0	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 16) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 16 */
.L__stack_usage = 16
	movw r8,r22	 ;  address, address
	movw r10,r24	 ;  address, address
	movw r12,r18	 ;  remaining, remaining
	movw r14,r20	 ;  remaining, remaining
	movw r28,r16	 ;  crc, crc
.L7:
	cp r12,__zero_reg__	 ;  remaining
	cpc r13,__zero_reg__	 ;  remaining
	cpc r14,__zero_reg__	 ;  remaining
	cpc r15,__zero_reg__	 ;  remaining
	breq .L23	 ; ,
	movw r4,r12	 ;  D.4486, remaining
	ldi r24,1	 ; ,
	cp r12,r24	 ;  remaining,
	ldi r24,2	 ; ,
	cpc r13,r24	 ;  remaining,
	cpc r14,__zero_reg__	 ;  remaining
	cpc r15,__zero_reg__	 ;  remaining
	brlo .L8	 ; ,
	mov r4,__zero_reg__	 ;  D.4486
	ldi r24,lo8(2)	 ; ,
	mov r5,r24	 ;  D.4486,
.L8:
	movw r22,r4	 ; , D.4486
	ldi r24,lo8(s240_workspace+41)	 ; ,
	ldi r25,hi8(s240_workspace+41)	 ; ,
	call ReadExact	 ; 
	tst r24	 ; 
	breq .L21	 ; ,
	sbiw r28,0	 ;  crc,
	breq .L10	 ; ,
	movw r20,r4	 ; , D.4486
	ldi r22,lo8(s240_workspace+41)	 ; ,
	ldi r23,hi8(s240_workspace+41)	 ; ,
	ld r24,Y	 ; , *crc_17(D)
	ldd r25,Y+1	 ; , *crc_17(D)
	call BlockCrc	 ; 
	std Y+1,r25	 ;  *crc_17(D),
	st Y,r24	 ;  *crc_17(D),
.L10:
	ldi r24,-1	 ; ,
	cp r8,r24	 ;  address,
	cpc r9,r24	 ;  address,
	cpc r10,r24	 ;  address,
	cpc r11,r24	 ;  address,
	breq .L11	 ; ,
	movw r18,r4	 ; , n
	ldi r20,lo8(s240_workspace+41)	 ; ,
	ldi r21,hi8(s240_workspace+41)	 ; ,
	movw r22,r8	 ; , address
	mov r24,r10	 ; , address
	call SpiRamWriteFrom	 ; 
	add r8,r4	 ;  address, D.4486
	adc r9,r5	 ;  address, D.4486
	adc r10,__zero_reg__	 ;  address
	adc r11,__zero_reg__	 ;  address
.L11:
	sub r12,r4	 ;  remaining, D.4486
	sbc r13,r5	 ;  remaining, D.4486
	sbc r14,__zero_reg__	 ;  remaining
	sbc r15,__zero_reg__	 ;  remaining
	rjmp .L7	 ; 
.L23:
	ldi r24,0	 ;  D.4485
	rjmp .L9	 ; 
.L21:
	ldi r24,lo8(1)	 ;  D.4485,
.L9:
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(16)	 ; 
	jmp __epilogue_restores__ + ((18 - 16) * 2)	 ; 
	.size	StreamAsset, .-StreamAsset
	.section	.text.CompressedAsset,"ax",@progbits
.global	CompressedAsset
	.type	CompressedAsset, @function
CompressedAsset:
	ldi r26,lo8(2)	 ; ,
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 15) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 2 */
/* stack size = 17 */
.L__stack_usage = 17
	movw r10,r24	 ;  address, address
	movw r8,r22	 ;  size, size
	mov r5,r20	 ;  bank, bank
	ldi r22,lo8(4)	 ; ,
	ldi r23,0	 ; 
	ldi r24,lo8(s240_workspace+41)	 ; ,
	ldi r25,hi8(s240_workspace+41)	 ; ,
	call ReadExact	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L25	 ; 
.L27:
	ldi r24,lo8(1)	 ;  D.4493,
	rjmp .L26	 ; 
.L25:
	ldi r30,lo8(s240_workspace)	 ;  tmp55,
	ldi r31,hi8(s240_workspace)	 ; ,
	ldd r18,Z+41	 ;  bytes, MEM[(u16 *)&s240_workspace + 41B]
	ldd r19,Z+42	 ;  bytes, MEM[(u16 *)&s240_workspace + 41B]
	ldd r6,Z+43	 ;  expected, MEM[(u16 *)&s240_workspace + 43B]
	ldd r7,Z+44	 ;  expected, MEM[(u16 *)&s240_workspace + 43B]
	ldi r24,lo8(-1)	 ;  tmp57,
	ldi r25,lo8(-1)	 ; ,
	std Y+2,r25	 ;  crc, tmp57
	std Y+1,r24	 ;  crc, tmp57
	cp r18,__zero_reg__	 ;  bytes
	cpc r19,__zero_reg__	 ;  bytes
	breq .L27	 ; ,
	ldd r12,Z+31	 ;  start, MEM[(struct FATFS *)&s240_workspace].fptr
	ldd r13,Z+32	 ;  start, MEM[(struct FATFS *)&s240_workspace].fptr
	ldd r14,Z+33	 ;  start, MEM[(struct FATFS *)&s240_workspace].fptr
	ldd r15,Z+34	 ;  start, MEM[(struct FATFS *)&s240_workspace].fptr
	ldi r20,0	 ;  D.4495
	ldi r21,0	 ;  D.4495
	movw r16,r28	 ; ,
	subi r16,-1	 ; ,
	sbci r17,-1	 ; ,
	ldi r22,lo8(-1)	 ; ,
	ldi r23,lo8(-1)	 ; ,
	movw r24,r22	 ; 
	call StreamAsset	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L27	 ; 
	ldd r24,Y+1	 ;  crc, crc
	ldd r25,Y+2	 ;  crc, crc
	cp r24,r6	 ;  crc, expected
	cpc r25,r7	 ;  crc, expected
	brne .L27	 ; ,
	movw r24,r14	 ; , start
	movw r22,r12	 ; , start
	call pf_lseek	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L27	 ; 
	mov r18,r5	 ; , bank
	movw r20,r8	 ; , size
	movw r22,r10	 ; , address
	ldi r24,lo8(s240_workspace+41)	 ; ,
	ldi r25,hi8(s240_workspace+41)	 ; ,
	call PackedAsset	 ; 
.L26:
/* epilogue start */
	adiw r28,2	 ; ,
	ldi r30, lo8(15)	 ; 
	jmp __epilogue_restores__ + ((18 - 15) * 2)	 ; 
	.size	CompressedAsset, .-CompressedAsset
	.section	.text.LevelRestore,"ax",@progbits
.global	LevelRestore
	.type	LevelRestore, @function
LevelRestore:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r20,lo8(15)	 ; ,
	jmp LevelRestorePart	 ;
	.size	LevelRestore, .-LevelRestore
/* #APP */
	.global wall_dx, wall_dy, wall_shape, wall_shape_rows, Stamp, bg_encode
	.global sprite_count, sprite_cells
	.global cached_x, cached_y, hero_colors
/* #NOAPP */
	.section	.text.HudByte,"ax",@progbits
	.type	HudByte, @function
HudByte:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r23,0	 ;  D.4499
	movw r18,r22	 ; , D.4499
	ldi r20,lo8(8)	 ; ,
	mul r24,r20	 ;  c,
	add r18,r0	 ; 
	adc r19,r1	 ; 
	clr __zero_reg__
	movw r24,r18	 ;  D.4499,
	subi r24,126	 ; ,
	sbci r25,1	 ; ,
	jmp SpiReadByte1	 ;
	.size	HudByte, .-HudByte
	.section	.progmem.data.bg_encode
	.type	hud_pair, @object
	.size	hud_pair, 4
hud_pair:
	.byte	0
	.byte	9
	.byte	10
	.byte	-121
	.section	.progmem.data.timer_pair,"a",@progbits
	.type	timer_pair, @object
	.size	timer_pair, 4
timer_pair:
	.byte	0
	.byte	5
	.byte	80
	.byte	85
/* #APP */
	.global error_font, hud_pair
/* #NOAPP */
	.section	.text.FireballArt,"ax",@progbits
.global	FireballArt
	.type	FireballArt, @function
FireballArt:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts s240_pair_lut+153,__zero_reg__	 ;  MEM[(u8 *)&s240_pair_lut + 153B],
	ldi r20,lo8(16)	 ; ,
	ldi r22,lo8(s240_pair_lut+128)	 ; ,
	ldi r23,hi8(s240_pair_lut+128)	 ; ,
	ldi r24,lo8(84)	 ; ,
	ldi r25,lo8(-95)	 ; ,
	call SpiReadSmall1	 ; 
	ldi r22,lo8(s240_pair_lut)	 ; ,
	ldi r23,hi8(s240_pair_lut)	 ; ,
	ldi r24,lo8(s240_pair_lut+128)	 ; ,
	ldi r25,hi8(s240_pair_lut+128)	 ; ,
	jmp FireballPixels	 ;
	.size	FireballArt, .-FireballArt
	.section	.text.RestorePairLut,"ax",@progbits
	.type	RestorePairLut, @function
RestorePairLut:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts pair_lut_dirty,__zero_reg__
	ldi r22,lo8(hero_colors)	 ; ,
	ldi r23,hi8(hero_colors)	 ; ,
	ldi r24,lo8(s240_pair_lut)	 ; ,
	ldi r25,hi8(s240_pair_lut)	 ; ,
	jmp PairLut	 ;
	.size	RestorePairLut, .-RestorePairLut
	.section	.text.RenderCheckpoint,"ax",@progbits
	.type	RenderCheckpoint, @function
RenderCheckpoint:
    /* The admitted path needs no preserved-register frame. RenderDeadline
     * obeys the C ABI and returns zero; leave its result intact. */
    call RenderDeadline
    tst r24
    brne .Lcheckpoint_wait
    ret
.Lcheckpoint_wait:
    push r17
    push r28
    push r29
    lds r17,s240_busy
    lds r24,pair_lut_dirty
    tst r24
    breq .Lcheckpoint_clean
    call RestorePairLut
.Lcheckpoint_clean:
    lds r28,s240_frames
    lds r29,s240_frames+1
    call ClearVsyncFlag
    sts s240_busy,r1
.global gauntlet_partial_ready
gauntlet_partial_ready:
    call WaitFrame
    sts s240_busy,r17
    lds r24,s240_frames
    lds r25,s240_frames+1
    cp r24,r28
    cpc r25,r29
    breq .Lcheckpoint_return
    lds r24,s240_missed
    inc r24
    sts s240_missed,r24
    lds r24,s240_yields
    inc r24
    sts s240_yields,r24
.Lcheckpoint_return:
    ldi r24,1
    pop r29
    pop r28
    pop r17
    ret
	.size	RenderCheckpoint, .-RenderCheckpoint
	.section	.text.RenderResume,"ax",@progbits
	.type	RenderResume, @function
RenderResume:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(1)
	sts pair_lut_dirty,r24
	ldi r20,lo8(64)	 ; ,
	ldi r22,lo8(s240_pair_lut+160)	 ; ,
	ldi r23,hi8(s240_pair_lut+160)	 ; ,
	ldi r24,lo8(126912)	 ; ,
	ldi r25,hi8(126912)	 ; ,
	call SpiReadSmall1	 ; 
	sts s240_pair_lut+155,__zero_reg__	 ;  s240_pair_lut,
	sts s240_pair_lut+153,__zero_reg__	 ;  s240_pair_lut,
	ret
	.size	RenderResume, .-RenderResume
/* #APP */
	.global pair_decode
	.global pair_encode
	.global timer_pair
	.global join_notice, hud_valid, RestorePairLut
	.global RenderCheckpoint,RenderResume
/* #NOAPP */
	.section	.text.LinkJoinProgress,"ax",@progbits
.global	LinkJoinProgress
	.type	LinkJoinProgress, @function
LinkJoinProgress:
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24	 ;  percent, percent
	cpi r24,lo8(101)	 ;  percent,
	brlo .L38	 ; ,
	ldi r28,lo8(100)	 ;  percent,
.L38:
	call ClearVsyncFlag	 ; 
	call WaitFrame	 ; 
	ldi r24,lo8(1)	 ;  tmp45,
	sts s240_busy,r24	 ;  s240_busy, tmp45
	ldi r20,lo8(14)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(message.3056)	 ; ,
	ldi r23,hi8(message.3056)	 ; ,
	ldi r24,lo8(s240_pair_lut)	 ; ,
	ldi r25,hi8(s240_pair_lut)	 ; ,
	call memcpy_P	 ; 
	mov r22,r28	 ;  D.4510, percent
	ldi r23,0	 ;  D.4510
	ldi r20,lo8(3)	 ; ,
	ldi r24,lo8(s240_pair_lut+13)	 ; ,
	ldi r25,hi8(s240_pair_lut+13)	 ; ,
	call Decimal	 ; 
	cpi r28,lo8(100)	 ;  percent,
	breq .L40	 ; ,
	ldi r30,lo8(s240_pair_lut)	 ;  tmp47,
	ldi r31,hi8(s240_pair_lut)	 ; ,
	ldi r24,lo8(12)	 ;  tmp48,
	std Z+10,r24	 ;  s240_pair_lut, tmp48
	cpi r28,lo8(10)	 ;  percent,
	brsh .L40	 ; ,
	std Z+11,r24	 ;  s240_pair_lut, tmp48
.L40:
	ldi r24,lo8(14)	 ; ,
	call HudDraw	 ; 
	call RestorePairLut	 ; 
	ldi r24,lo8(1)
	sts hud_valid,r24	 ;  hud_valid,
	sts s240_busy,__zero_reg__	 ;  s240_busy,
/* epilogue start */
	pop r28	 ; 
	ret
	.size	LinkJoinProgress, .-LinkJoinProgress
	.section	.text.LinkJoined,"ax",@progbits
.global	LinkJoined
	.type	LinkJoined, @function
LinkJoined:
    push r16
    push r28
    push r29
    movw r28,r24
    mov r16,r22
    call ClearVsyncFlag
    call WaitFrame
    ldi r24,1
    sts s240_busy,r24
    ldi r26,lo8(s240_pair_lut)
    ldi r27,hi8(s240_pair_lut)
    ldi r18,13
    clr r19
.Lname_loop:
    tst r16
    breq .Lname_space
    ld r24,Y+
    dec r16
    subi r24,65
    cpi r24,26
    brlo .Lname_letter
    subi r24,-17
    cpi r24,10
    brlo .Lname_store
.Lname_space:
    ldi r24,12
    rjmp .Lname_store
.Lname_letter:
    subi r24,-20
.Lname_store:
    st X+,r24
    cpi r24,12
    breq 1f
    inc r19
1:  dec r18
    brne .Lname_loop
    tst r19
    brne .Lname_draw
    ldi r24,lo8(s240_pair_lut)
    ldi r25,hi8(s240_pair_lut)
    ldi r22,lo8(fallback.3067)
    ldi r23,hi8(fallback.3067)
    ldi r20,6
    clr r21
    call memcpy_P
.Lname_draw:
    ldi r24,13
    call HudDraw
    call RestorePairLut
    ldi r24,1
    sts hud_valid,r24
    ldi r24,240
    sts join_notice,r24
    sts s240_busy,r1
    pop r29
    pop r28
    pop r16
    ret
	.size	LinkJoined, .-LinkJoined
	.section	.text.LevelMarker,"ax",@progbits
.global	LevelMarker
	.type	LevelMarker, @function
LevelMarker:
	ldi r26,lo8(21)	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__	 ; 
1:
/* prologue: function */
/* frame size = 21 */
/* stack size = 39 */
.L__stack_usage = 39
	mov r5,r24	 ;  x, x
	mov r13,r22	 ;  y, y
	mov r9,r20	 ;  show, show
	mov r6,r22	 ;  y, y
	mov r7,__zero_reg__	 ;  y
	mov r10,r24	 ;  D.4549, x
	mov r11,__zero_reg__	 ;  D.4549
	movw r16,r10	 ;  cell, D.4549
	ldi r18,lo8(64)	 ; ,
	mul r22,r18	 ;  y,
	add r16,r0	 ;  cell
	adc r17,r1	 ;  cell
	clr __zero_reg__
	lds r12,level_marker_tile	 ;  ref, level_marker_tile
	movw r14,r16	 ;  D.4549, cell
	ldi r24,-32	 ; ,
	sub r14,r24	 ;  D.4549,
	ldi r24,-17	 ; ,
	sbc r15,r24	 ;  D.4549,
	movw r24,r14	 ; , D.4549
	call SpiReadByte0	 ; 
	mov r8,r24	 ;  old,
	cpse r9,__zero_reg__	 ;  show,
	rjmp .L67	 ; 
	movw r24,r16	 ; , cell
	subi r24,-64	 ; ,
	sbci r25,-60	 ; ,
	call SpiReadByte1	 ; 
	mov r12,r24	 ;  ref,
	movw r24,r16	 ; , cell
	subi r24,-64	 ; ,
	sbci r25,-75	 ; ,
	call SpiReadByte1	 ; 
	mov r9,r24	 ;  pal,
	movw r24,r16	 ; , cell
	subi r24,-64	 ; ,
	sbci r25,-105	 ; ,
	call SpiReadByte1	 ; 
	tst r24	 ;  owner
	brne .+2	 ; 
	rjmp .L52	 ; 
	ldi r25,0	 ;  D.4549
	subi r24,25	 ;  D.4549,
	sbci r25,-15	 ;  D.4549,
	ldi r20,lo8(8)	 ; ,
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	ldi r18,3	 ; ,
	1:
	lsl r24	 ; 
	rol r25	 ; 
	dec r18	 ; 
	brne 1b
	call SpiReadSmall1	 ; 
	ldd r24,Y+6	 ;  m.flags, m.flags
	sbrs r24,0	 ;  m.flags,
	rjmp .L52	 ; 
	ldd r18,Y+3	 ;  D.4550, m.kind
	ldi r24,lo8(-18)	 ;  D.4550,
	add r24,r18	 ;  D.4550, D.4550
	cpi r24,lo8(3)	 ;  D.4550,
	brsh .L52	 ; ,
	ldi r20,lo8(40)
	mul r24,r20
	mov r24,r0
	ldd r30,Y+4	 ;  D.4550, m.direction
	ldi r18,lo8(5)
	mul r30,r18
	add r24,r0
	mov r25,r1
	clr __zero_reg__
	adc r25,__zero_reg__
	subi r24,-64
	sbci r25,-64
	ldi r20,lo8(5)	 ; ,
	movw r22,r28	 ; ,
	subi r22,-17	 ; ,
	sbci r23,-1	 ; ,
	call SpiReadSmall0	 ; 
	ldd r24,Y+2	 ;  m.y, m.y
	movw r30,r6	 ;  D.4551, y
	sub r30,r24	 ;  D.4551, m.y
	sbc r31,__zero_reg__	 ;  D.4551
	ldd r24,Y+1	 ;  m.x, m.x
	lsl r30	 ;  tmp181
	rol r31	 ;  tmp181
	add r30,r10	 ;  tmp180, D.4549
	adc r31,r11	 ; , D.4549
	sub r30,r24	 ;  D.4551, m.x
	sbc r31,__zero_reg__	 ;  D.4551
	ldi r24,lo8(17)	 ; ,
	ldi r25,0	 ; 
	add r24,r28	 ; ,
	adc r25,r29	 ; ,
	add r30,r24	 ;  tmp183,
	adc r31,r25	 ; ,
	ld r12,Z	 ;  ref, art
	ldd r9,Y+21	 ;  pal, art
	rjmp .L52	 ; 
.L67:
	mov r9,__zero_reg__	 ;  pal
.L52:
	cp r8,r12	 ;  old, ref
	brne .+2	 ; 
	rjmp .L51	 ; 
	ldi r18,lo8(16)	 ; ,
	mul r12,r18	 ;  ref,
	movw r24,r0	 ;  D.4549
	clr __zero_reg__
	ldi r26,0	 ;  D.4552
	ldi r27,0	 ;  D.4552
	adiw r24,32	 ;  D.4552,
	adc r26,__zero_reg__	 ;  D.4552
	adc r27,__zero_reg__	 ;  D.4552
	ldi r18,lo8(16)	 ; ,
	movw r20,r28	 ; ,
	subi r20,-1	 ; ,
	sbci r21,-1	 ; ,
	movw r22,r24	 ; , D.4552
	mov r24,r26	 ; , D.4552
	call SpiReadSmall	 ; 
	movw r26,r28	 ;  ivtmp.180,
	adiw r26,1	 ;  ivtmp.180,
	movw r24,r28	 ;  D.4556,
	adiw r24,17	 ;  D.4556,
.L58:
	ld r30,X	 ;  MEM[base: _195, offset: 0B], MEM[base: _195, offset: 0B]
	ldi r31,0	 ;  D.4553
	subi r30,lo8(-(bg_encode))	 ;  D.4554,
	sbci r31,hi8(-(bg_encode))	 ;  D.4554,
/* #APP */
 ;  552 "../Gauntlet.c" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	st X+,r30	 ;  MEM[base: _194, offset: 0B], __result
	cp r26,r24	 ;  ivtmp.180, D.4556
	cpc r27,r25	 ;  ivtmp.180, D.4556
	brne .L58	 ; ,
	mov r22,r12	 ; , ref
	movw r24,r14	 ; , D.4549
	call SpiWriteByte0	 ; 
	mov r22,r9	 ; , pal
	movw r24,r16	 ; , cell
	subi r24,-32	 ; ,
	sbci r25,-32	 ; ,
	call SpiWriteByte0	 ; 
	mov r20,r9	 ; , pal
	mov r22,r13	 ; , y
	mov r24,r5	 ; , x
	call Descriptor	 ; 
	ldi r24,lo8(8)	 ; ,
	mul r13,r24	 ;  y,
	movw r18,r0	 ;  y*8
	clr __zero_reg__
	ldi r26,lo8(-122)	 ;  134
	ldi r27,0
	call __umulhisi3
	mov r20,r5
	clr r21
	lsl r20
	rol r21
	add r22,r20
	adc r23,r21
	adc r24,__zero_reg__
	subi r23,-64	 ;  +LEVEL_PANORAMA (0x4000)
	sbci r24,-1
	movw r12,r22
	mov r14,r24
	movw r6,r28
	adiw r28,0	 ; 
	ldi r18,1
	add r6,r18
	adc r7,__zero_reg__
	ldi r16,8
.L65:
	ldi r18,lo8(2)	 ; ,
	movw r20,r6	 ; , ivtmp.169
	movw r22,r12	 ; , D.4552
	mov r24,r14	 ; , D.4552
	call SpiWriteSmall	 ; 
	ldi r25,lo8(2)	 ; ,
	cp r25,r5	 ; , x
	brlo .L62	 ; ,
	movw r22,r12
	mov r24,r14
	subi r22,-128
	sbci r23,-1
	sbci r24,-1
	ldi r18,lo8(2)	 ; ,
	movw r20,r6	 ; , ivtmp.169
	call SpiWriteSmall	 ; 
.L62:
	ldi r18,lo8(-122)
	add r12,r18
	adc r13,__zero_reg__
	adc r14,__zero_reg__
	ldi r18,2	 ; ,
	add r6,r18	 ;  ivtmp.169,
	adc r7,__zero_reg__	 ;  ivtmp.169
	dec r16
	brne .L65	 ; ,
.L51:
/* epilogue start */
	adiw r28,21	 ; ,
	ldi r30,lo8(18)	 ; 
	jmp __epilogue_restores__	 ; 
	.size	LevelMarker, .-LevelMarker
/* #APP */
	.global StreamAsset
/* #NOAPP */
	.section	.text.WorldPalette,"ax",@progbits
	.type	WorldPalette, @function
WorldPalette:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r20,lo8(16)	 ; ,
	ldi r22,lo8(s240_pair_lut)	 ; ,
	ldi r23,hi8(s240_pair_lut)	 ; ,
	ldi r24,lo8(16)	 ; ,
	ldi r25,0	 ; 
	call SpiReadSmall0	 ; 
	ldi r18,lo8(1)	 ; ,
	ldi r20,lo8(s240_pair_lut)	 ; ,
	ldi r21,hi8(s240_pair_lut)	 ; ,
	ldi r22,lo8(100)	 ; ,
	ldi r23,lo8(-95)	 ; ,
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	jmp PaletteSpi	 ;
	.size	WorldPalette, .-WorldPalette
.global	join_baseline
	.section	.bss.join_baseline,"aw",@nobits
	.type	join_baseline, @object
	.size	join_baseline, 1
join_baseline:
	.zero	1
	.section	.text.PackedLoad,"ax",@progbits
	.type	PackedLoad, @function
PackedLoad:
	ldi r26,0	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 7) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 7 */
.L__stack_usage = 7
	movw r28,r24	 ;  requested_crc, requested_crc
	mov r15,r22	 ;  menu_clock, menu_clock
	ldi r20,lo8(32)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(-4)	 ; ,
	ldi r23,0	 ; 
	ldi r24,lo8(s240_pair_lut+224)	 ; ,
	ldi r25,hi8(s240_pair_lut+224)	 ; ,
	call memset	 ; 
	ldi r24,lo8(-1)	 ;  tmp111,
	out 0x7,r24	 ;  MEM[(volatile uint8_t *)39B], tmp111
	ldi r24,lo8(2)	 ;  tmp112,
	sts s240_enabled,r24	 ;  s240_enabled, tmp112
	ldi r24,lo8(9)	 ; ,
	call BootFsOpen	 ; 
	tst r24	 ; 
	breq .L70	 ; ,
.L72:
	ldi r24,lo8(3)	 ;  D.4568,
	rjmp .L71	 ; 
.L70:
	ldi r22,0	 ; 
	ldi r23,lo8(2)	 ; ,
	rcall .Lpk_read41
	tst r24	 ; 
	breq .L72	 ; ,
	lds r30,gauntlet_level	 ;  D.4569, gauntlet_level
	cpi r30,lo8(101)	 ;  D.4569,
	brsh .L72	 ; ,
	ldi r24,lo8(4)	 ; ,
	mul r30,r24	 ;  D.4569,
	movw r30,r0	 ;  tmp116
	clr __zero_reg__
	subi r30,lo8(-(s240_workspace+57))	 ;  tmp117,
	sbci r31,hi8(-(s240_workspace+57))	 ;  tmp117,
	ld r22,Z	 ;  MEM[(u32 *)_23], MEM[(u32 *)_23]
	ldd r23,Z+1	 ;  MEM[(u32 *)_23], MEM[(u32 *)_23]
	ldd r24,Z+2	 ;  MEM[(u32 *)_23], MEM[(u32 *)_23]
	ldd r25,Z+3	 ;  MEM[(u32 *)_23], MEM[(u32 *)_23]
	call pf_lseek	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L72	 ; 
	ldi r22,lo8(4)	 ; ,
	ldi r23,0	 ; 
	rcall .Lpk_read41
	tst r24	 ; 
	breq .L72	 ; ,
	ldi r30,lo8(s240_workspace)	 ;  tmp119,
	ldi r31,hi8(s240_workspace)	 ; ,
	ldd r16,Z+41	 ;  count, MEM[(u8 *)&s240_workspace + 41B]
	ldi r24,lo8(-1)	 ;  D.4569,
	add r24,r16	 ;  D.4569, count
	cpi r24,lo8(24)	 ;  D.4569,
	brsh .L72	 ; ,
	ldd r17,Z+42	 ;  seed, MEM[(u8 *)&s240_workspace + 42B]
	ldd r14,Z+43	 ;  salt, MEM[(u8 *)&s240_workspace + 43B]
	lds r13,gauntlet_level	 ;  D.4569, gauntlet_level
	mov r22,r16	 ;  D.4569, count
	lsl r22	 ;  D.4569
	lsl r22	 ;  D.4569
	ldi r23,0	 ;  D.4573
	rcall .Lpk_read41
	tst r24	 ; 
	breq .L72	 ; ,
	mov r24,r13	 ;  D.4572, D.4569
	lsl r24	 ;  D.4572
	subi r24,lo8(-(-88))	 ;  address,
	cpi r24,lo8(8)	 ;  address,
	brne .L73	 ; ,
	lds r25,player_transition	 ;  player_transition, player_transition
	cpse r25,__zero_reg__	 ;  player_transition,
	rjmp .L80	 ; 
.L73:
	ldi r25,lo8(-19)	 ;  D.4569,
	add r25,r24	 ;  D.4569, address
	cpi r25,lo8(10)	 ;  D.4569,
	brsh .L75	 ; ,
	lds r25,player_transition	 ;  player_transition, player_transition
	tst r25	 ;  player_transition
	breq .L81	 ; ,
	ldi r25,0	 ;  D.4573
	subi r24,-64	 ; ,
	sbci r25,-124	 ; ,
	call SpiReadByte1	 ; 
	mov r17,r24	 ;  seed,
	rjmp .L74	 ; 
.L75:
	cpi r24,lo8(-82)	 ;  address,
	brne .L76	 ; ,
	lds r17,player_keys	 ;  seed, player_keys
	rjmp .L74	 ; 
.L76:
	cpi r24,lo8(-74)	 ;  address,
	brne .L74	 ; ,
	lds r17,player_treasure	 ;  seed, player_treasure
	rjmp .L74	 ; 
.L80:
	mov r17,r15	 ;  seed, menu_clock
	rjmp .L74	 ; 
.L81:
	ldi r17,0	 ;  seed
.L74:
	lds r24,game_frame	 ;  game_frame, game_frame
	subi r24,lo8(-(-1))	 ;  D.4569,
	eor r24,r17	 ;  D.4569, seed
	eor r24,r14	 ;  dividend, salt
	mov r22,r16	 ;  divisor, count
/* #APP */
 ;  33 "../packed-level.inc" 1
	call __udivmodqi4
 ;  0 "" 2
/* #NOAPP */
	sbiw r28,0	 ;  requested_crc,
	breq .L77	 ; ,
	ldi r30,lo8(s240_workspace)	 ;  ivtmp.189,
	ldi r31,hi8(s240_workspace)	 ;  ivtmp.189,
	ldi r25,0	 ;  choice
.L79:
	ldd r18,Z+43	 ;  MEM[base: _83, offset: 43B], MEM[base: _83, offset: 43B]
	ldd r19,Z+44	 ;  MEM[base: _83, offset: 43B], MEM[base: _83, offset: 43B]
	cp r18,r28	 ;  MEM[base: _83, offset: 43B], requested_crc
	cpc r19,r29	 ;  MEM[base: _83, offset: 43B], requested_crc
	breq .L77	 ; ,
	subi r25,lo8(-(1))	 ;  choice,
	adiw r30,4	 ;  ivtmp.189,
	cpse r25,r16	 ;  choice, count
	rjmp .L79	 ; 
	rjmp .L72	 ; 
.L77:
	cp r25,r16	 ;  choice, count
	brlo .+2	 ; 
	rjmp .L72	 ; 
	lsl r25	 ;  D.4569
	lsl r25	 ;  D.4569
	mov r30,r25	 ;  D.4570, D.4569
	ldi r31,0	 ;  D.4570
	subi r30,lo8(-(s240_workspace+41))	 ;  tmp141,
	sbci r31,hi8(-(s240_workspace+41))	 ;  tmp141,
	ldi r22,lo8(s240_workspace+41)	 ; ,
	ldi r23,hi8(s240_workspace+41)	 ; ,
	ld r24,Z	 ; , *_73
	ldd r25,Z+1	 ; , *_73
	call PackedChain	 ; 
	cpse r24,__zero_reg__	 ;  error,
	rjmp .L71	 ; 
	lds r24,join_baseline	 ;  join_baseline, join_baseline
	cpse r24,__zero_reg__	 ;  join_baseline,
	rjmp .L83	 ; 
	call LinkRebuildWorld	 ; 
.L83:
	ldi r24,0	 ;  D.4568
.L71:
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(7)	 ; 
	jmp __epilogue_restores__ + ((18 - 7) * 2)	 ; 
.Lpk_read41:
	ldi r24,lo8(s240_workspace+41)
	ldi r25,hi8(s240_workspace+41)
	jmp ReadExact
	.size	PackedLoad, .-PackedLoad
/* #APP */
	.global PackedLoad,StreamAsset,level_marker_tile
/* #NOAPP */
	.section	.text.LoadLevel,"ax",@progbits
	.type	LoadLevel, @function
LoadLevel:
	push r16	 ; 
	push r17	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	call LoadWorld	 ; 
	cpse r24,__zero_reg__	 ;  error,
	rjmp .L85	 ; 
	ldi r24,lo8(-1)	 ;  tmp54,
	ldi r25,lo8(-1)	 ; ,
	sts s240_pair_lut+254+1,r25	 ;  MEM[(u16 *)&s240_pair_lut + 254B], tmp54
	sts s240_pair_lut+254,r24	 ;  MEM[(u16 *)&s240_pair_lut + 254B], tmp54
	ldi r22,lo8(100)	 ; ,
	ldi r23,lo8(-95)	 ; ,
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	call GuiLoad	 ; 
	cpse r24,__zero_reg__	 ;  error,
	rjmp .L85	 ; 
	sts s240_enabled,__zero_reg__	 ;  s240_enabled,
	ldi r24,lo8(1)	 ; ,
	call HeroesLoad	 ; 
	cpse r24,__zero_reg__	 ;  error,
	rjmp .L85	 ; 
	lds r24,gauntlet_demo	 ;  gauntlet_demo, gauntlet_demo
	tst r24	 ;  gauntlet_demo
	breq .L86	 ; ,
	ldi r24,lo8(7)	 ; ,
	call BootFsOpen	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L91	 ; 
	lds r18,s240_workspace+23	 ;  D.4582, MEM[(struct FATFS *)&s240_workspace].fsize
	lds r19,s240_workspace+23+1	 ;  D.4582, MEM[(struct FATFS *)&s240_workspace].fsize
	lds r20,s240_workspace+23+2	 ;  D.4582, MEM[(struct FATFS *)&s240_workspace].fsize
	lds r21,s240_workspace+23+3	 ;  D.4582, MEM[(struct FATFS *)&s240_workspace].fsize
	cpi r18,1	 ;  D.4582,
	ldi r24,12	 ; ,
	cpc r19,r24	 ;  D.4582,
	cpc r20,__zero_reg__	 ;  D.4582
	cpc r21,__zero_reg__	 ;  D.4582
	brsh .L91	 ; ,
	ldi r16,0	 ; 
	ldi r17,0	 ; 
	ldi r22,lo8(-64)	 ; ,
	ldi r23,lo8(-31)	 ; ,
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	call StreamAsset	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L92	 ; 
	sts demo_position+1,__zero_reg__	 ;  demo_position,
	sts demo_position,__zero_reg__	 ;  demo_position,
	sts demo_wait,__zero_reg__	 ;  demo_wait,
.L86:
	call WorldPalette	 ; 
	ldi r24,0	 ;  D.4580
	rjmp .L85	 ; 
.L91:
	ldi r24,lo8(11)	 ;  D.4580,
	rjmp .L85	 ; 
.L92:
	ldi r24,lo8(12)	 ;  D.4580,
.L85:
/* epilogue start */
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	LoadLevel, .-LoadLevel
/* #APP */
	.global Prepare
/* #NOAPP */
	.section	.text.LinkBaseline,"ax",@progbits
.global	LinkBaseline
	.type	LinkBaseline, @function
LinkBaseline:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(s240_workspace)	 ; ,
	ldi r25,hi8(s240_workspace)	 ; ,
	call pf_mount	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L96	 ; 
	ldi r24,lo8(1)	 ;  tmp48,
	sts join_baseline,r24	 ;  join_baseline, tmp48
	ldi r22,0	 ; 
	lds r24,gauntlet_asset_crc	 ; , gauntlet_asset_crc
	lds r25,gauntlet_asset_crc+1	 ; , gauntlet_asset_crc
	call PackedLoad	 ; 
	sts join_baseline,__zero_reg__	 ;  join_baseline,
	ldi r25,lo8(1)	 ;  D.4584,
	cpse r24,__zero_reg__	 ; 
.L96:
	ldi r25,0	 ;  D.4584
.L94:
	mov r24,r25	 ; , D.4584
	ret
	.size	LinkBaseline, .-LinkBaseline
	.section	.text.LinkJoinScreen,"ax",@progbits
.global	LinkJoinScreen
	.type	LinkJoinScreen, @function
LinkJoinScreen:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call WorldPalette	 ; 
	sts hud_valid,__zero_reg__	 ;  hud_valid,
	sts gauntlet_frontend,__zero_reg__	 ;  gauntlet_frontend,
	ldi r22,lo8(8)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call SetRenderingParameters	 ; 
	ldi r24,0	 ; 
	call LinkJoinProgress	 ; 
	ldi r24,lo8(1)	 ;  tmp42,
	sts s240_enabled,r24	 ;  s240_enabled, tmp42
	ret
	.size	LinkJoinScreen, .-LinkJoinScreen
	.section	.text.LinkLoadLevel,"ax",@progbits
.global	LinkLoadLevel
	.type	LinkLoadLevel, @function
LinkLoadLevel:
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r22	 ;  crc, crc
	sts gauntlet_level,r24	 ;  gauntlet_level, level
	movw r24,r22	 ; , crc
	call LoadLevel	 ; 
	sts s240_error,r24	 ;  s240_error, D.4591
	cpse r24,__zero_reg__	 ;  D.4591,
	rjmp .L101	 ; 
	ldi r24,lo8(1)	 ;  D.4594,
	lds r18,gauntlet_asset_crc	 ;  gauntlet_asset_crc, gauntlet_asset_crc
	lds r19,gauntlet_asset_crc+1	 ;  gauntlet_asset_crc, gauntlet_asset_crc
	cp r18,r28	 ;  gauntlet_asset_crc, crc
	cpc r19,r29	 ;  gauntlet_asset_crc, crc
	breq .L99	 ; ,
.L101:
	ldi r24,0	 ;  D.4590
.L99:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	ret
	.size	LinkLoadLevel, .-LinkLoadLevel
	.section	.text.LinkRebuildWorld,"ax",@progbits
.global	LinkRebuildWorld
	.type	LinkRebuildWorld, @function
LinkRebuildWorld:
	ldi r26,0	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 10) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 10 */
.L__stack_usage = 10
	ldi r24,lo8(-1)	 ;  tmp71,
	sts cached_y,r24	 ;  cached_y, tmp71
	sts cached_x,r24	 ;  cached_x, tmp71
	mov r14,__zero_reg__	 ;  ivtmp.215
	mov r15,__zero_reg__	 ;  ivtmp.215
	mov r13,__zero_reg__	 ;  y
.L103:
	movw r28,r14	 ;  ivtmp.201, ivtmp.215
	subi r28,-32	 ;  ivtmp.201,
	sbci r29,-17	 ;  ivtmp.201,
	mov r12,__zero_reg__	 ;  x
.L104:
	ldi r22,lo8(s240_pair_lut+64)
	movw r24,r28
	rcall .Lrw_read2
	ldi r22,lo8(s240_pair_lut+68)
	movw r24,r28
	subi r25,-15
	rcall .Lrw_read2
	movw r16,r28
	subi r16,-64
	sbci r17,-1
	ldi r22,lo8(s240_pair_lut+66)
	movw r24,r16
	rcall .Lrw_read2
	ldi r22,lo8(s240_pair_lut+70)
	movw r24,r16
	subi r25,-15
	rcall .Lrw_read2
	ldi r16,lo8(15)	 ; ,
	ldi r18,lo8(s240_pair_lut+68)	 ; ,
	ldi r19,hi8(s240_pair_lut+68)	 ; ,
	ldi r20,lo8(s240_pair_lut+64)	 ; ,
	ldi r21,hi8(s240_pair_lut+64)	 ; ,
	mov r22,r13	 ; , y
	mov r24,r12	 ; , x
	call Stamp	 ; 
	inc r12	 ;  x
	inc r12	 ;  x
	adiw r28,2	 ;  ivtmp.201,
	ldi r24,lo8(64)	 ; ,
	cpse r12,r24	 ;  x,
	rjmp .L104	 ; 
	mov r30,r13	 ;  D.4619, y
	lsr r30	 ;  D.4619
	ldi r31,0	 ;  D.4620
	subi r30,lo8(-(s240_pair_lut+224))	 ;  tmp81,
	sbci r31,hi8(-(s240_pair_lut+224))	 ;  tmp81,
	ldi r24,lo8(-1)	 ;  tmp82,
	st Z,r24	 ;  s240_pair_lut, tmp82
	inc r13	 ;  y
	inc r13	 ;  y
	ldi r24,-128	 ; ,
	add r14,r24	 ;  ivtmp.215,
	adc r15,__zero_reg__	 ;  ivtmp.215
	ldi r24,lo8(60)	 ; ,
	cpse r13,r24	 ;  y,
	rjmp .L103	 ; 
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(10)	 ; 
	jmp __epilogue_restores__ + ((18 - 10) * 2)	 ; 
.Lrw_read2:
	ldi r20,lo8(2)
	ldi r23,hi8(s240_pair_lut+64)
	jmp SpiReadSmall0
	.size	LinkRebuildWorld, .-LinkRebuildWorld
	.section	.text.LinkVideoRestore,"ax",@progbits
.global	LinkVideoRestore
	.type	LinkVideoRestore, @function
LinkVideoRestore:
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	ldi r24,0	 ; 
	call HeroesLoad	 ; 
	sts s240_error,r24	 ;  s240_error, D.4623
	tst r24	 ;  D.4623
	breq .L107	 ; ,
	call GameError	 ; 
	ldi r24,0	 ;  D.4622
	rjmp .L108	 ; 
.L107:
	sts gauntlet_frontend,__zero_reg__	 ;  gauntlet_frontend,
	call WorldPalette	 ; 
	call ResetSpriteCache	 ; 
	ldi r28,lo8(1)	 ;  tmp47,
	sts render_enemy_shots,r28	 ;  render_enemy_shots, tmp47
	sts plate_present,r28	 ;  plate_present, tmp47
	call GameAudioStart	 ; 
	call DrawPlayerView	 ; 
	ldi r22,lo8(-64)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call PresentScreen	 ; 
	sts gauntlet_ready,r28	 ;  gauntlet_ready, tmp47
	ldi r24,lo8(1)	 ;  D.4622,
.L108:
/* epilogue start */
	pop r28	 ; 
	ret
	.size	LinkVideoRestore, .-LinkVideoRestore
	.section	.text.FrontPalette,"ax",@progbits
	.type	FrontPalette, @function
FrontPalette:
	ldi r26,lo8(32)	 ; ,
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 2) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 32 */
/* stack size = 34 */
.L__stack_usage = 34
	ldi r18,lo8(32)	 ; ,
	movw r20,r28	 ; ,
	subi r20,-1	 ; ,
	sbci r21,-1	 ; ,
	call SpiReadSmall	 ; 
	ldi r18,lo8(1)	 ; ,
	movw r20,r28	 ; ,
	subi r20,-1	 ; ,
	sbci r21,-1	 ; ,
	ldi r22,lo8(-60)	 ; ,
	ldi r23,lo8(-53)	 ; ,
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	call PaletteSpi	 ; 
	ldi r18,0	 ; 
	movw r20,r28	 ; ,
	subi r20,-17	 ; ,
	sbci r21,-1	 ; ,
	ldi r22,lo8(-60)	 ; ,
	ldi r23,lo8(-52)	 ; ,
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	call PaletteSpi	 ; 
	ldd r24,Y+17	 ;  colors, colors
	sts s240_pair_lut+256,r24	 ;  s240_pair_lut, colors
/* epilogue start */
	adiw r28,32	 ; ,
	ldi r30, lo8(2)	 ; 
	jmp __epilogue_restores__ + ((18 - 2) * 2)	 ; 
	.size	FrontPalette, .-FrontPalette
	.section	.text.ScreenFade,"ax",@progbits
	.type	ScreenFade, @function
ScreenFade:
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24	 ;  in, in
	ldi r24,lo8(64)	 ;  tmp45,
	sts nes_cache_prefix,r24	 ;  nes_cache_prefix, tmp45
	sts nes_cache_low_prefix,r24	 ;  nes_cache_low_prefix, tmp45
	call ApuSilence	 ; 
	sts s240_busy,__zero_reg__	 ;  s240_busy,
	tst r28	 ;  in
	breq .L114	 ; ,
	out 0x7,__zero_reg__	 ;  MEM[(volatile uint8_t *)39B],
	ldi r24,lo8(1)	 ;  tmp47,
	sts s240_enabled,r24	 ;  s240_enabled, tmp47
	ldi r22,0	 ; 
	call FadeIn	 ; 
	rjmp .L115	 ; 
.L114:
	ldi r22,0	 ; 
	ldi r24,lo8(1)	 ; ,
	call FadeOut	 ; 
.L115:
	call WaitFrame	 ; 
	lds r24,fadeActive	 ;  D.4630, fadeActive
	cpi r24,lo8(1)	 ;  D.4630,
	brne .L117	 ; ,
	call ProcessFading	 ; 
	rjmp .L115	 ; 
.L117:
	sts s240_enabled,r28	 ;  s240_enabled, in
	cpse r28,__zero_reg__	 ;  in,
	rjmp .L113	 ; 
	call WaitFrame	 ; 
.L113:
/* epilogue start */
	pop r28	 ; 
	ret
	.size	ScreenFade, .-ScreenFade
	.section	.text.FrontPreload,"ax",@progbits
	.type	FrontPreload, @function
FrontPreload:
	ldi r26,lo8(2)	 ; ,
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 6) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 2 */
/* stack size = 8 */
.L__stack_usage = 8
	sts s240_enabled,__zero_reg__	 ;  s240_enabled,
	sts s240_busy,__zero_reg__	 ;  s240_busy,
	sts SpeechEnabled,__zero_reg__	 ;  SpeechEnabled,
	call ApuSilence	 ; 
	ldi r22,lo8(1)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call SetRenderingParameters	 ; 
	call WaitFrame	 ; 
	ldi r24,lo8(s240_workspace)	 ; ,
	ldi r25,hi8(s240_workspace)	 ; ,
	call pf_mount	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L125	 ; 
	call SpiRamInitGetSize	 ; 
	sts gauntlet_spi_banks,r24	 ;  gauntlet_spi_banks, D.4633
	cpi r24,lo8(2)	 ;  D.4633,
	brsh .+2	 ; 
	rjmp .L126	 ; 
	ldi r24,lo8(1)	 ; ,
	call BootFsOpen	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L127	 ; 
	ldi r22,lo8(16)	 ; ,
	ldi r23,0	 ; 
	ldi r24,lo8(s240_workspace+41)	 ; ,
	ldi r25,hi8(s240_workspace+41)	 ; ,
	call ReadExact	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L121	 ; 
.L124:
	ldi r24,lo8(12)	 ;  D.4632,
	rjmp .L120	 ; 
.L121:
	ldi r20,lo8(4)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(__c.3245)	 ; ,
	ldi r23,hi8(__c.3245)	 ; ,
	ldi r24,lo8(s240_workspace+41)	 ; ,
	ldi r25,hi8(s240_workspace+41)	 ; ,
	call memcmp_P	 ; 
	or r24,r25	 ; 
	breq .L122	 ; ,
.L123:
	ldi r24,lo8(13)	 ;  D.4632,
	rjmp .L120	 ; 
.L122:
	ldi r30,lo8(s240_workspace)	 ;  tmp59,
	ldi r31,hi8(s240_workspace)	 ; ,
	ldd r24,Z+23	 ;  MEM[(struct FATFS *)&s240_workspace].fsize, MEM[(struct FATFS *)&s240_workspace].fsize
	ldd r25,Z+24	 ;  MEM[(struct FATFS *)&s240_workspace].fsize, MEM[(struct FATFS *)&s240_workspace].fsize
	ldd r26,Z+25	 ;  MEM[(struct FATFS *)&s240_workspace].fsize, MEM[(struct FATFS *)&s240_workspace].fsize
	ldd r27,Z+26	 ;  MEM[(struct FATFS *)&s240_workspace].fsize, MEM[(struct FATFS *)&s240_workspace].fsize
	cpi r24,-90	 ;  MEM[(struct FATFS *)&s240_workspace].fsize,
	sbci r25,87	 ;  MEM[(struct FATFS *)&s240_workspace].fsize,
	sbci r26,1	 ;  MEM[(struct FATFS *)&s240_workspace].fsize,
	cpc r27,__zero_reg__	 ;  MEM[(struct FATFS *)&s240_workspace].fsize
	brne .L123	 ; ,
	ldd r14,Z+49	 ;  expected, MEM[(u8 *)&s240_workspace + 49B]
	ldd r15,Z+50	 ;  expected, MEM[(u8 *)&s240_workspace + 49B]
	ldi r24,lo8(-1)	 ;  tmp67,
	ldi r25,lo8(-1)	 ; ,
	std Y+2,r25	 ;  crc, tmp67
	std Y+1,r24	 ;  crc, tmp67
	movw r16,r28	 ; ,
	subi r16,-1	 ; ,
	sbci r17,-1	 ; ,
	ldi r18,lo8(-106)	 ; ,
	ldi r19,lo8(87)	 ; ,
	ldi r20,lo8(1)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(16)	 ; ,
	ldi r23,lo8(-128)	 ; ,
	ldi r24,0	 ; 
	ldi r25,0	 ; 
	call StreamAsset	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L124	 ; 
	ldd r24,Y+1	 ;  crc, crc
	ldd r25,Y+2	 ;  crc, crc
	cp r24,r14	 ;  crc, expected
	cpc r25,r15	 ;  crc, expected
	brne .L123	 ; ,
	ldi r16,lo8(8)	 ; ,
	ldi r17,lo8(28)	 ; ,
	ldi r18,lo8(120)	 ; ,
	ldi r19,lo8(-32)	 ; ,
	ldi r20,lo8(1)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(96)	 ; ,
	ldi r23,lo8(-72)	 ; ,
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	call SpiCopy	 ; 
	ldi r22,lo8(-60)	 ; ,
	ldi r23,lo8(-53)	 ; ,
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	call GuiLoad	 ; 
	rjmp .L120	 ; 
.L125:
	ldi r24,lo8(1)	 ;  D.4632,
	rjmp .L120	 ; 
.L126:
	ldi r24,lo8(2)	 ;  D.4632,
	rjmp .L120	 ; 
.L127:
	ldi r24,lo8(11)	 ;  D.4632,
.L120:
/* epilogue start */
	adiw r28,2	 ; ,
	ldi r30, lo8(6)	 ; 
	jmp __epilogue_restores__ + ((18 - 6) * 2)	 ; 
	.size	FrontPreload, .-FrontPreload
	.section	.text.FrontWipeRow,"ax",@progbits
	.type	FrontWipeRow, @function
FrontWipeRow:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r25,gauntlet_frontend	 ;  gauntlet_frontend, gauntlet_frontend
	cpi r25,lo8(4)	 ;  gauntlet_frontend,
	brne .L132	 ; ,
	ldi r20,lo8(19)	 ;  x,
	rjmp .L129	 ; 
.L132:
	ldi r20,lo8(5)	 ;  x,
.L129:
	ldi r21,0	 ;  D.4639
	mov r30,r24	 ;  y, y
	ldi r31,0	 ;  y
	lsl r30	 ;  D.4640
	rol r31	 ;  D.4640
	subi r30,lo8(-(s240_map_rows))	 ;  __addr16,
	sbci r31,hi8(-(s240_map_rows))	 ;  __addr16,
/* #APP */
 ;  52 "../frontend.inc" 1
	lpm r18, Z+	 ;  __result
	lpm r19, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	add r18,r20	 ;  row, D.4639
	adc r19,r21	 ;  row, D.4639
	tst r22	 ;  reveal
	breq .L130	 ; ,
	movw r22,r20	 ; , D.4639
	ldi r30,lo8(31)	 ; ,
	mul r24,r30	 ;  y,
	add r22,r0	 ; 
	adc r23,r1	 ; 
	clr __zero_reg__
	movw r24,r22	 ;  D.4640,
	ldi r20,lo8(6)	 ; ,
	movw r22,r18	 ; , row
	subi r25,-112	 ; ,
	jmp SpiReadSmall0	 ;
.L130:
	ldi r20,lo8(6)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(-36)	 ; ,
	ldi r23,0	 ; 
	movw r24,r18	 ; , row
	jmp memset	 ;
	.size	FrontWipeRow, .-FrontWipeRow
/* #APP */
	.global FrontPalette,FrontWipeRow
/* #NOAPP */
	.section	.text.FrontLevel,"ax",@progbits
	.type	FrontLevel, @function
FrontLevel:
	clr r26
	clr r27
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 12) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 12 */
.L__stack_usage = 12
	call ApuSilence	 ; 
	ldi r22,lo8(8)	 ; ,
	ldi r24,lo8(100)	 ; ,
	call SetRenderingParameters	 ; 
	mov r14,__zero_reg__	 ;  previous
	mov r15,__zero_reg__	 ;  previous
.L147:
	ldi r30,lo8(s240_pair_lut)	 ;  tmp129,
	ldi r31,hi8(s240_pair_lut)	 ; ,
	movw r26,r30	 ; , tmp129
	clr r18
	0:
	st X+,__zero_reg__	 ; 
	dec r18	 ; 
	brne 0b
	movw r28,r30	 ;  ivtmp.253,
	mov r11,__zero_reg__	 ;  y
.L134:
	movw r12,r28	 ;  ivtmp.243, ivtmp.253
	ldi r18,11	 ; ,
	add r12,r18	 ;  ivtmp.243,
	adc r13,__zero_reg__	 ;  ivtmp.243
	ldi r24,lo8(__c.3280+5)	 ; ,
	mov r8,r24	 ;  D.4681,
	ldi r24,hi8(__c.3280+5)	 ; ,
	mov r9,r24	 ;  D.4681,
	ldi r16,lo8(__c.3280)	 ;  __addr16,
	ldi r17,hi8(__c.3280)	 ;  __addr16,
.L135:
	movw r30,r16	 ; , __addr16
/* #APP */
 ;  183 "../frontend.inc" 1
	lpm r24, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	mov r22,r11	 ; , y
	call HudByte	 ; 
	movw r26,r12	 ; , ivtmp.243
	st X+,r24	 ;  MEM[base: _97, offset: 0B],
	movw r12,r26	 ;  ivtmp.243,
	subi r16,-1	 ;  __addr16,
	sbci r17,-1	 ;  __addr16,
	cp r16,r8	 ;  __addr16, D.4681
	cpc r17,r9	 ;  __addr16, D.4681
	brne .L135	 ; ,
	lds r24,gauntlet_level	 ;  gauntlet_level, gauntlet_level
	subi r24,lo8(-(1))	 ;  value,
	movw r16,r28	 ;  ivtmp.233, ivtmp.253
	ldi r25,lo8(3)	 ; ,
	mov r13,r25	 ;  D.4683,
.L136:
	ldi r22,lo8(10)	 ; ,
	call __udivmodqi4
	mov r12,r24	 ;  tmp136,
	mov r24,r25	 ;  D.4680,
	mov r22,r11	 ; , y
	call HudByte	 ; 
	movw r30,r16	 ; , ivtmp.233
	std Z+19,r24	 ;  MEM[base: _3, offset: 19B],
	mov r24,r12	 ;  value, tmp136
	dec r13	 ;  D.4683
	subi r16,1	 ;  ivtmp.233,
	sbc r17,__zero_reg__	 ;  ivtmp.233
	cpse r13,__zero_reg__	 ;  D.4683,
	rjmp .L136	 ; 
	inc r11	 ;  y
	adiw r28,32	 ;  ivtmp.253,
	ldi r31,lo8(7)	 ; ,
	cpse r11,r31	 ;  y,
	rjmp .L134	 ; 
	ldi r24,lo8(2)	 ;  tmp142,
	sts s240_enabled,r24	 ;  s240_enabled, tmp142
	ldi r22,0	 ; 
	ldi r24,0	 ; 
	call FadeIn	 ; 
/* #APP */
 ;  188 "../frontend.inc" 1
	.global gauntlet_level_select_ready
gauntlet_level_select_ready:
 ;  0 "" 2
/* #NOAPP */
	call WaitFrame	 ; 
	ldi r24,0	 ; 
	call ReadJoypad	 ; 
	movw r20,r24	 ;  buttons,
	movw r18,r14	 ;  D.4681, previous
	com r18	 ;  D.4681
	com r19	 ;  D.4681
	and r18,r24	 ;  pressed, buttons
	and r19,r25	 ;  pressed, buttons
	movw r24,r18	 ;  D.4681, pressed
	andi r24,8	 ;  D.4681,
	andi r25,1	 ;  D.4681,
	or r24,r25	 ;  D.4681
	brne .L139	 ; ,
	lds r25,gauntlet_level	 ;  D.4680, gauntlet_level
	sbrc r18,7	 ;  pressed,
	subi r25,lo8(-(1))	 ;  level,
.L141:
	sbrc r18,6	 ;  pressed,
	subi r25,lo8(-(-1))	 ;  level,
.L142:
	sbrc r18,4	 ;  pressed,
	subi r25,lo8(-(10))	 ;  level,
.L143:
	sbrc r18,5	 ;  pressed,
	subi r25,lo8(-(-10))	 ;  level,
.L144:
	sbrs r25,7	 ;  level,
	rjmp .L145	 ; 
	subi r25,lo8(-(100))	 ;  level,
	rjmp .L146	 ; 
.L145:
	cpi r25,lo8(100)	 ;  level,
	brlt .L146	 ; ,
	subi r25,lo8(-(-100))	 ;  level,
.L146:
	sts gauntlet_level,r25	 ;  gauntlet_level, level
	movw r14,r20	 ;  previous, buttons
	rjmp .L147	 ; 
.L139:
	ldi r24,0	 ; 
	call ReadJoypad	 ; 
	andi r24,8	 ;  D.4681,
	andi r25,1	 ;  D.4681,
	or r24,r25	 ;  D.4681
	breq .L149	 ; ,
	call WaitFrame	 ; 
	rjmp .L139	 ; 
.L149:
	sts s240_enabled,__zero_reg__	 ;  s240_enabled,
	ldi r22,0	 ; 
	ldi r24,0	 ; 
	call FadeOut	 ; 
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30,lo8(12)
	jmp __epilogue_restores__+((18 - 12) * 2)	 ; 
	.size	FrontLevel, .-FrontLevel
/* #APP */
	.global FrontPreload,ScreenFade,FrontLevel
/* #NOAPP */
.global	save_pending
	.section	.bss.save_pending,"aw",@nobits
	.type	save_pending, @object
	.size	save_pending, 1
save_pending:
	.zero	1
.global	save_magic
	.section	.progmem.data.save_magic,"a",@progbits
	.type	save_magic, @object
	.size	save_magic, 4
save_magic:
	.byte	71
	.byte	83
	.byte	86
	.byte	50
	.section	.progmem.data.pause_digits,"a",@progbits
	.type	pause_digits, @object
	.size	pause_digits, 10
pause_digits:
	.byte	-68
	.byte	-100
	.byte	-52
	.byte	-40
	.byte	-36
	.byte	-32
	.byte	-28
	.byte	-24
	.byte	-60
	.byte	-20
/* #APP */
	.global pause_digits
/* #NOAPP */
	.section	.text.PauseScreen,"ax",@progbits
	.type	PauseScreen, @function
PauseScreen:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	mov r17,r24	 ;  show, show
	ldi r24,0	 ; 
	call ScreenFade	 ; 
	tst r17	 ;  show
	brne 1f	 ; 
	rjmp .L151	 ; 
1:	call PauseLoad	 ; 
	sts s240_error,r24	 ;  s240_error, D.4705
	tst r24	 ;  D.4705
	breq .L152	 ; ,
	call GameError	 ; 
	ldi r24,lo8(-128)	 ;  tmp88,
	sts hud_valid,r24	 ;  hud_valid, tmp88
	rjmp .L150	 ; 
.L152:
	lds r20,gauntlet_level	 ;  gauntlet_level, gauntlet_level
	clr r21	 ;  D.4706
	inc r20	 ;  D.4706,
	ldi r22,2	 ; ,
	ldi r24,23	 ; ,
	call PauseNumber	 ; 
	lds r24,player_mask
	cpi r24,4
	brsh 1f
	rjmp .Lpause_2p
1:	/* 3-4 player unified table: knock out central divider (cols 14..15) and
	 * clear cols 8..26 on rows 6..15 (cols 3..26 on row 7), left-align MAX. */
	ldi r24,12
	ldi r20,128
.Lpw_clr_row:
	rcall .Lpause_row
	adiw r26,3
	ldi r18,24
	cpi r24,14
	breq 1f
	adiw r26,5
	ldi r18,19
1:	st X+,r20
	dec r18
	brne 1b
	subi r24,-2
	cpi r24,32
	brne .Lpw_clr_row
	ldi r24,24
	rcall .Lpause_row
	ldd r18,Z+5
	std Z+3,r18
	ldd r18,Z+6
	std Z+4,r18
	ldd r18,Z+7
	std Z+5,r18
	std Z+6,r20
	std Z+7,r20
	/* 4P: x=11, stride=5 (cols 11,16,21,26) with 4-char labels (PTS/PWR/MAX/KEYS/BOMB)
	 * so col 7 stays a clean 1-tile gutter before 4-digit 1P values.
	 * <=3 active: x=12, stride=6 (cols 12,18,24) keeping full SCORE/POWER/BOMBS labels. */
	ldi r28,12
	ldi r16,6
	lds r24,player_count
	cpi r24,4
	brne 1f
	dec r28
	dec r16
	ldi r24,20	 ;  row 10: SCORE -> PTS
	rcall .Lpause_row
	ldi r18,160	 ;  'P'
	std Z+3,r18
	ldi r18,244	 ;  'T'
	std Z+4,r18
	ldi r18,180	 ;  'S'
	std Z+5,r18
	std Z+6,r20
	std Z+7,r20
	ldi r24,22	 ;  row 11: POWER -> PWR
	rcall .Lpause_row
	ldi r18,192	 ;  'W'
	std Z+4,r18
	ldi r18,144	 ;  'R'
	std Z+5,r18
	std Z+6,r20
	std Z+7,r20
	ldi r24,28	 ;  row 14: BOMBS -> BOMB
	rcall .Lpause_row
	std Z+7,r20
1:	clr r29
.Lpw_player:
	cpi r29,4
	brsh .L162
	mov r24,r29
	call GameBit
	lds r25,player_mask
	and r24,r25
	breq .Lpw_skip
	/* Header "1P".."4P" on row 8 at cols (x-1, x). */
	ldi r30,lo8(pause_digits+1)
	ldi r31,hi8(pause_digits+1)
	add r30,r29
	adc r31,__zero_reg__
	lpm r18,Z
	ldi r24,16
	rcall .Lpause_row
	add r26,r28
	adc r27,__zero_reg__
	ldi r19,160
	st X,r19
	st -X,r18
	rcall .Lpause_stats
	add r28,r16
.Lpw_skip:
	inc r29
	rjmp .Lpw_player
.Lpause_2p:
	ldi r28,12	 ;  x,
	clr r29	 ;  who
.L154:
	lds r24,player_count	 ;  player_count, player_count
	cp r29,r24	 ;  who, player_count
	brsh .L162	 ; ,
	tst r29	 ;  who
	breq .L155	 ; ,
	ldi r24,14	 ;  row 7 * 2
.L156:
	rcall .Lpause_row
	adiw r26,16	 ;  D.4709
	adiw r30,3	 ;  D.4708
	ldi r18,11	 ;  tmp97,
0:	ld r0,Z+	 ; 
	st X+,r0	 ; 
	dec r18	 ;  tmp97
	brne 0b
	subi r24,-2
	cpi r24,30
	brne .L156	 ; ,
	ldi r24,14
	rcall .Lpause_row
	ldi r18,204	 ;  pause_digits[2]
	std Z+24,r18	 ;  *_45, __result
.L155:
	rcall .Lpause_stats
	inc r29	 ;  who,
	subi r28,-13	 ;  x,
	rjmp .L154	 ; 
.L162:
	sts w_delta,__zero_reg__	 ;  w_delta,
	sts s240_yfine,__zero_reg__	 ;  s240_yfine,
	sts s240_fine,__zero_reg__	 ;  s240_fine,
	ldi r24,lo8(-128)	 ;  D.4704,
	rjmp .L159	 ; 
.Lpause_row:
	ldi r30,lo8(s240_map_rows)
	ldi r31,hi8(s240_map_rows)
	add r30,r24
	adc r31,__zero_reg__
	lpm r26,Z+
	lpm r27,Z
	movw r30,r26
	ret
.Lpause_stats:
	mov r24,r29
	call PlayerSwap
	lds r20,player_treasure	 ;  player_treasure, player_treasure
	lds r21,player_treasure+1	 ;  player_treasure, player_treasure
	ldi r22,10	 ; ,
	rcall .Lpn
	lds r20,player_health	 ;  player_health, player_health
	lds r21,player_health+1	 ;  player_health, player_health
	ldi r22,11	 ; ,
	rcall .Lpn
	lds r22,player_rank	 ; , player_rank
	lds r24,player_class	 ; , player_class
	call HeroHealth	 ; 
	movw r20,r24	 ; , D.4707
	ldi r22,12	 ; ,
	rcall .Lpn
	lds r20,player_keys	 ;  player_keys, player_keys
	clr r21	 ;  D.4707
	ldi r22,13	 ; ,
	rcall .Lpn
	lds r20,player_bombs	 ;  player_bombs, player_bombs
	clr r21	 ;  D.4707
	ldi r22,14	 ; ,
	rcall .Lpn
	mov r24,r29
	jmp PlayerSwap
.Lpn:
	mov r24,r28	 ; , x
	jmp PauseNumber	 ; 
.L151:
	call WorldPalette	 ; 
	call ResetSpriteCache	 ; 
	call DrawPlayerView	 ; 
	lds r24,s240_error	 ;  D.4705, s240_error
	tst r24	 ;  D.4705
	breq .L160	 ; ,
.L161:
	lds r24,sync_phase	 ;  D.4705, sync_phase
	cpse r24,__zero_reg__	 ;  D.4705,
	rjmp .L161	 ; 
	ldi r22,lo8(-64)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call SetRenderingParameters	 ; 
	call ClearVsyncFlag	 ; 
	sts s240_error,__zero_reg__	 ;  s240_error,
.L160:
	ldi r24,0	 ;  D.4704
.L159:
	sts hud_valid,r24	 ;  hud_valid, D.4704
	ldi r24,lo8(1)	 ; ,
	call ScreenFade	 ; 
	mov r24,r17	 ; , show
	call SpeechPause	 ; 
.L150:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	PauseScreen, .-PauseScreen
	.section	.text.RankScreen,"ax",@progbits
.global	RankScreen
	.type	RankScreen, @function
RankScreen:
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	movw r28,r24	 ;  previous_limit, previous_limit
	ldi r24,lo8(1)	 ; ,
	call PauseScreen	 ; 
	call LinkResume	 ; 
	ldi r24,lo8(8)	 ;  tmp54,
	ldi r25,lo8(7)	 ; ,
	sts game_frame+1,r25	 ;  game_frame, tmp54
	sts game_frame,r24	 ;  game_frame, tmp54
	call HealthLimit	 ; 
	movw r16,r24	 ;  limit,
	ldi r24,lo8(2)	 ; ,
.L172:
	call RouteTick	 ; 
	sbrs r24,3	 ;  buttons,
	rjmp .L169	 ; 
	ldi r24,lo8(3)	 ; ,
	rjmp .L172	 ; 
.L166:
	movw r20,r28	 ; , previous_limit
	ldi r24,12	 ; ,
	lds r22,player_count
	cpi r22,4
	brne 1f
	dec r24
1:	ldi r22,12	 ; ,
	call PauseNumber	 ; 
	cp r28,r16	 ;  previous_limit, limit
	cpc r29,r17	 ;  previous_limit, limit
	brsh .L173	 ; ,
.L167:
	sbrc r15,3	 ;  buttons,
	rjmp .L170	 ; 
.L169:
	ldi r24,lo8(3)	 ; ,
	call RouteTick	 ; 
	mov r15,r24	 ;  buttons,
	cp r28,r16	 ;  previous_limit, limit
	cpc r29,r17	 ;  previous_limit, limit
	brsh .L166	 ; ,
	adiw r28,1	 ;  previous_limit,
	rjmp .L166	 ; 
.L173:
	lds r24,game_frame	 ;  game_frame, game_frame
	lds r25,game_frame+1	 ;  game_frame, game_frame
	or r24,r25	 ;  game_frame
	brne .L167	 ; ,
.L170:
	ldi r28,lo8(32)	 ;  D.4726,
.L168:
	ldi r24,lo8(3)	 ; ,
	call RouteTick	 ; 
	subi r28,lo8(-(-1))	 ;  D.4726,
	brne .L168	 ; ,
	ldi r24,0	 ; 
	call ScreenFade	 ; 
	rcall .Lrt_rel
	ldi r24,0	 ; 
	call PauseScreen	 ; 
	call LinkResume	 ; 
	ldi r24,lo8(1)	 ;  tmp59,
	sts s240_busy,r24	 ;  s240_busy, tmp59
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(5)	 ; 
	jmp __epilogue_restores__ + ((18 - 5) * 2)	 ; 
	.size	RankScreen, .-RankScreen
	.section	.text.RouteScreen,"ax",@progbits
	.type	RouteScreen, @function
RouteScreen:
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	lds r24,gauntlet_level	 ;  gauntlet_level, gauntlet_level
	cpi r24,lo8(99)	 ;  gauntlet_level,
	brlo .+2	 ; 
	rjmp .L174	 ; 
	ldi r24,lo8(4)	 ; ,
	ldi r25,lo8(124)	 ; ,
	call SpiReadByte1	 ; 
	mov r17,r24	 ;  room,
	sbrs r24,7	 ;  room,
	rjmp .L176	 ; 
	call HintScreen	 ; 
	call LinkResume	 ; 
/* #APP */
 ;  120 "../routes.inc" 1
	.global gauntlet_hint_ready
gauntlet_hint_ready:
 ;  0 "" 2
/* #NOAPP */
	ldi r24,0	 ; 
	call RouteTick	 ; 
.L212:
	ldi r28,0	 ;  scroll
	ldi r29,0	 ;  scroll
.L177:
	ldi r24,0	 ; 
	call RouteTick	 ; 
	sbrc r24,3	 ; ,
	rjmp .L204	 ; 
	ldi r20,lo8(-25)	 ; ,
	ldi r21,lo8(60)	 ; ,
	ldi r22,lo8(76)	 ; ,
	ldi r23,lo8(2)	 ; ,
	movw r24,r28	 ; , scroll
	call SceneScroll	 ; 
	adiw r28,1	 ;  scroll,
	cpi r28,88	 ;  scroll,
	ldi r24,8	 ; ,
	cpc r29,r24	 ;  scroll,
	brne .L177	 ; ,
	rjmp .L212	 ; 
.L204:
	rcall .Lrt_rel
.L183:
	ldi r24,0	 ; 
	call ScreenFade	 ; 
	andi r17,lo8(-112)	 ;  D.4739,
	cpi r17,lo8(16)	 ;  D.4739,
	breq .L181	 ; ,
	rjmp .L182	 ; 
.L176:
	sbrs r24,4	 ;  room,
	rjmp .L183	 ; 
	ldi r24,lo8(1)	 ; ,
	call PauseScreen	 ; 
	call LinkResume	 ; 
	ldi r24,lo8(8)	 ;  tmp81,
	ldi r25,lo8(7)	 ; ,
	sts room_frames+1,r25	 ;  room_frames, tmp81
	sts room_frames,r24	 ;  room_frames, tmp81
	sts game_frame+1,r25	 ;  game_frame, tmp81
	sts game_frame,r24	 ;  game_frame, tmp81
	ldi r24,lo8(2)	 ; ,
.L213:
	call RouteTick	 ; 
	sbrs r24,3	 ;  buttons,
	rjmp .L215	 ; 
	ldi r24,lo8(1)	 ; ,
	rjmp .L213	 ; 
.L215:
	ldi r28,lo8(15)	 ;  pending,
.L187:
	ldi r24,lo8(1)	 ; ,
	call RouteTick	 ; 
	mov r29,r24	 ;  buttons,
	mov r24,r28	 ; , pending
	call PlayerResults	 ; 
	mov r28,r24	 ;  pending,
	tst r24	 ;  pending
	breq .L196	 ; ,
	sbrs r29,3	 ;  buttons,
	rjmp .L187	 ; 
.L196:
	ldi r28,lo8(32)	 ;  D.4740,
.L188:
	ldi r24,lo8(1)	 ; ,
	call RouteTick	 ; 
	subi r28,lo8(-(-1))	 ;  D.4740,
	brne .L188	 ; ,
	rjmp .L183	 ; 
.L181:
	rcall .Lrt_rel
	ldi r24,0	 ; 
	call PlayerResults	 ; 
	lds r24,game_frame	 ;  game_frame, game_frame
	lds r25,game_frame+1	 ;  game_frame, game_frame
	adiw r24,1	 ;  D.4738,
	sts game_frame+1,r25	 ;  game_frame, D.4738
	sts game_frame,r24	 ;  game_frame, D.4738
.L182:
	sts player_enabled,__zero_reg__	 ;  player_enabled,
	sts gauntlet_ready,__zero_reg__	 ;  gauntlet_ready,
	call ApuSilence	 ; 
	sts SpeechEnabled,__zero_reg__	 ;  SpeechEnabled,
.L214:
	ldi r22,lo8(1)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call SetRenderingParameters	 ; 
	call WaitFrame	 ; 
	lds r24,gauntlet_level_request	 ; , gauntlet_level_request
	call RouteLoad	 ; 
	sts s240_error,r24	 ;  s240_error, D.4736
	tst r24	 ;  D.4736
	breq .L216	 ; ,
	call GameError	 ; 
.L190:
	ldi r24,0	 ; 
	call ReadJoypad	 ; 
	sbrc r24,3	 ; ,
	rjmp .L217	 ; 
	call WaitFrame	 ; 
	rjmp .L190	 ; 
.L217:
	sts s240_enabled,__zero_reg__	 ;  s240_enabled,
	rjmp .L214	 ; 
.L216:
	call SceneShow	 ; 
	call LinkResume	 ; 
/* #APP */
 ;  160 "../routes.inc" 1
	.global gauntlet_route_ready
gauntlet_route_ready:
 ;  0 "" 2
/* #NOAPP */
	ldi r28,0	 ;  pressed
.L193:
	ldi r24,0	 ; 
	call RouteTick	 ; 
	andi r24,13	 ;  buttons,
	andi r25,1	 ;  buttons,
	or r24,r25	 ;  buttons
	breq .L218	 ; ,
	ldi r28,lo8(1)	 ;  pressed,
	rjmp .L193	 ; 
.L218:
	tst r28	 ;  pressed
	breq .L193	 ; ,
	ldi r24,0	 ; 
	call ScreenFade	 ; 
	ldi r24,lo8(1)	 ;  tmp90,
	sts player_enabled,r24	 ;  player_enabled, tmp90
.L174:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	ret
.Lrt_rel:
	ldi r24,lo8(2)
	call RouteTick
	sbrc r24,3
	rjmp .Lrt_rel
	ret
	.size	RouteScreen, .-RouteScreen
	.section	.text.SceneBegin,"ax",@progbits
	.type	SceneBegin, @function
SceneBegin:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,0	 ; 
	call ScreenFade	 ; 
	sts SpeechEnabled,__zero_reg__	 ;  SpeechEnabled,
	sts gauntlet_ready,__zero_reg__	 ;  gauntlet_ready,
	sts player_enabled,__zero_reg__	 ;  player_enabled,
	ldi r22,lo8(1)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call SetRenderingParameters	 ; 
	jmp WaitFrame	 ; 
	.size	SceneBegin, .-SceneBegin
	.section	.text.SceneShow,"ax",@progbits
	.type	SceneShow, @function
SceneShow:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r22,lo8(-32)	 ; ,
	ldi r24,lo8(20)	 ; ,
	call PresentScreen	 ; 
	ldi r24,lo8(1)	 ; ,
	jmp ScreenFade	 ; 
	.size	SceneShow, .-SceneShow
/* #APP */
	.global SceneBegin,SceneShow
/* #NOAPP */
	.section	.text.startup.main,"ax",@progbits
.global	main
	.type	main, @function
main:
	 ; SP -= 4	 ; 
	rcall .
	rcall .
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
/* prologue: function */
/* frame size = 4 */
/* stack size = 4 */
.L__stack_usage = 4
	ldi r22,lo8(1)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call SetRenderingParameters	 ; 
	call ApuReset	 ; 
	call LinkInit	 ; 
/* #APP */
 ;  951 "../Gauntlet.c" 1
	.global gauntlet_boot_ready
gauntlet_boot_ready:
 ;  0 "" 2
/* #NOAPP */
.L222:
	call FrontendRun	 ; 
	ldi r24,lo8(16)	 ;  tmp151,
	ldi r30,lo8(s240_lut)	 ;  tmp150,
	ldi r31,hi8(s240_lut)	 ; ,
	movw r26,r30	 ; , tmp150
	0:
	st X+,__zero_reg__	 ; 
	dec r24	 ;  tmp151
	brne 0b
	ldi r20,lo8(16)	 ; ,
	movw r22,r30	 ; ,
	ldi r24,lo8(-80)	 ; ,
	ldi r25,lo8(-43)	 ; ,
	call SpiWriteSmall1	 ; 
	call LinkInit	 ; 
	ldi r16,0	 ;  previous
	ldi r17,0	 ;  previous
.L223:
	sts sprite_count,__zero_reg__	 ;  sprite_count,
	sts hud_valid,__zero_reg__	 ;  hud_valid,
	sts s240_enabled,__zero_reg__	 ;  s240_enabled,
	ldi r22,lo8(1)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call SetRenderingParameters	 ; 
	sts s240_busy,__zero_reg__	 ;  s240_busy,
	sts gauntlet_ready,__zero_reg__	 ;  gauntlet_ready,
	sts SpeechEnabled,__zero_reg__	 ;  SpeechEnabled,
	call ApuSilence	 ; 
	call WaitFrame	 ; 
	sts s240_x+1,__zero_reg__	 ;  s240_x,
	sts s240_x,__zero_reg__	 ;  s240_x,
	sts s240_y+1,__zero_reg__	 ;  s240_y,
	sts s240_y,__zero_reg__	 ;  s240_y,
	ldi r24,lo8(-1)	 ;  tmp153,
	sts cached_x,r24	 ;  cached_x, tmp153
	sts cached_y,r24	 ;  cached_y, tmp153
	ldi r24,0	 ; 
	ldi r25,0	 ; 
	call LoadLevel	 ; 
	sts s240_error,r24	 ;  s240_error, D.4748
	tst r24	 ;  D.4748
	breq .L224	 ; ,
	call GameError	 ; 
.L225:
	ldi r24,0	 ; 
	call ReadJoypad	 ; 
	sbrc r24,3	 ; ,
	rjmp .L223	 ; 
	call WaitFrame	 ; 
	rjmp .L225	 ; 
.L224:
/* #APP */
 ;  974 "../Gauntlet.c" 1
	.global gauntlet_level_loaded
gauntlet_level_loaded:
 ;  0 "" 2
/* #NOAPP */
	call MonstersInit	 ; 
	call SaveApply	 ; 
	call GameAudioStart	 ; 
	lds r24,gauntlet_demo	 ;  gauntlet_demo, gauntlet_demo
	tst r24	 ;  gauntlet_demo
	breq .L228	 ; ,
	ldi r24,lo8(52)	 ;  tmp157,
	ldi r25,lo8(3)	 ; ,
	sts player_health+1,r25	 ;  player_health, tmp157
	sts player_health,r24	 ;  player_health, tmp157
	sts player_bombs,__zero_reg__	 ;  player_bombs,
	ldi r24,lo8(1)	 ;  tmp158,
	ldi r25,0	 ; 
	sts game_frame+1,r25	 ;  game_frame, tmp158
	sts game_frame,r24	 ;  game_frame, tmp158
.L228:
	call DrawPlayerView	 ; 
	ldi r22,lo8(-64)	 ; ,
	ldi r24,lo8(36)	 ; ,
	call PresentScreen	 ; 
	sts gauntlet_ready,r24	 ;  gauntlet_ready, tmp159 (PresentScreen returns 1 in r24)
	lds r24,save_pending
	cpi r24,2
	brlo .Lcheckpoint_no_wait
.global gauntlet_checkpoint_waiting
gauntlet_checkpoint_waiting:
	call SaveWait
.Lcheckpoint_no_wait:
	ldi r24,lo8(1)	 ;  ScreenFade(1)
	call ScreenFade	 ; 
	call LinkResume	 ; 
.L229:
	call LinkService	 ; 
	call ReadPlayerPads
	lds r24,player_buttons
	lds r25,player_buttons+1
	std Y+4,r25	 ;  buttons, D.4749
	std Y+3,r24	 ;  buttons, D.4749
	sts preview_pad+1,r25	 ;  preview_pad, D.4749
	sts preview_pad,r24	 ;  preview_pad, D.4749
	lds r18,gauntlet_demo	 ;  gauntlet_demo, gauntlet_demo
	tst r18	 ;  gauntlet_demo
	brne .+2	 ; 
	rjmp .L230	 ; 
	ldi r30,lo8(player_buttons)
	ldi r31,hi8(player_buttons)
	clr r18
	ldi r19,8
1:	ld r24,Z+
	or r18,r24
	dec r19
	brne 1b
	tst r18
	breq .+2	 ; 
	rjmp .L234	 ; 
	lds r24,demo_wait	 ;  demo_wait, demo_wait
	cpse r24,__zero_reg__	 ;  demo_wait,
	rjmp .L232	 ; 
	lds r24,demo_position	 ;  demo_position, demo_position
	lds r25,demo_position+1	 ;  demo_position, demo_position
	ldi r20,lo8(2)	 ; ,
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	subi r24,64	 ; ,
	sbci r25,30	 ; ,
	call SpiReadSmall1	 ; 
	lds r24,demo_position	 ;  demo_position, demo_position
	lds r25,demo_position+1	 ;  demo_position, demo_position
	adiw r24,2	 ;  D.4749,
	sts demo_position+1,r25	 ;  demo_position, D.4749
	sts demo_position,r24	 ;  demo_position, D.4749
	ldd r24,Y+1	 ;  D.4748, pair
	sts demo_wait,r24	 ;  demo_wait, D.4748
	ldd r25,Y+2	 ;  pair, pair
	sts demo_input,r25	 ;  demo_input, pair
	tst r24	 ;  D.4748
	brne .+2	 ; 
	rjmp .L234	 ; 
.L232:
	lds r24,demo_wait	 ;  demo_wait, demo_wait
	subi r24,lo8(-(-1))	 ;  D.4748,
	sts demo_wait,r24	 ;  demo_wait, D.4748
	lds r22,demo_input	 ;  D.4748, demo_input
	clr r18
	clr r19
	bst r22,0
	bld r18,7
	bst r22,1
	bld r18,6
	bst r22,2
	bld r18,5
	bst r22,3
	bld r18,4
	bst r22,6
	bld r18,0
	bst r22,7
	bld r19,0
	std Y+4,r19	 ;  buttons, D.4747
	std Y+3,r18	 ;  buttons, D.4747
	rjmp .L240	 ; 
.L230:
	ldi r24,lo8(player_buttons)
	ldi r25,hi8(player_buttons)
	call LinkTick	 ; 
	lds r18,player_buttons
	lds r19,player_buttons+1
	std Y+3,r18
	std Y+4,r19
	cpse r24,__zero_reg__	 ; ,
	rjmp .L240	 ; 
	lds r24,link_state	 ;  D.4748, link_state
	cpi r24,lo8(3)	 ;  D.4748,
	brne .L241	 ; ,
	lds r24,hud_valid	 ;  hud_valid, hud_valid
	sbrs r24,7	 ;  hud_valid,
	rjmp .L242	 ; 
.L241:
	lds r24,link_state	 ;  D.4748, link_state
	cpi r24,lo8(2)	 ;  D.4748,
	brne .+2	 ; 
	rjmp .L229	 ; 
    /* A failed online attempt stays visible; START returns to selection. */
    cpi r24,4
    breq .Lcheckpoint_cancel_check
    lds r24,save_pending
    cpi r24,2
    brlo .Lnet_error_wait
.Lcheckpoint_cancel_check:
    ldd r24,Y+3
    sbrc r24,3
    rjmp .L234
.Lnet_error_wait:
	call WaitFrame	 ; 
	rjmp .L229	 ; 
.L240:
	call GetVsyncCounter	 ; 
	sts preview_confirm+1,r25	 ;  preview_confirm,
	sts preview_confirm,r24	 ;  preview_confirm,
	clr r15	 ;  confirmed
	inc r15	 ;  confirmed
.L265:
	call ClearVsyncFlag	 ; 
	call WaitFrame	 ; 
	ldi r24,lo8(1)	 ;  tmp180,
	sts s240_busy,r24	 ;  s240_busy, tmp180
/* #APP */
 ;  1040 "../Gauntlet.c" 1
	.global gauntlet_update_begin
gauntlet_update_begin:
 ;  0 "" 2
/* #NOAPP */
	lds r24,hud_valid	 ;  hud_valid, hud_valid
	sbrs r24,7	 ;  hud_valid,
	call PlayerSpritesRestore	 ; 
.L244:
	tst r15	 ;  confirmed
	brne .+2	 ; 
	rjmp .L245	 ; 
	lds r24,link_state	 ;  D.4748, link_state
	cpi r24,lo8(3)	 ;  D.4748,
	breq .L273	 ; ,
.L246:
	ldd r14,Y+3	 ;  D.4749, buttons
	ldd r15,Y+4	 ;  D.4749, buttons
	lds r24,gauntlet_level_request	 ;  D.4748, gauntlet_level_request
	cpi r24,lo8(-2)	 ;  D.4748,
	breq .+2	 ; 
	rjmp .L247	 ; 
	call SceneBegin	 ; 
	ldi r24,lo8(-1)	 ; ,
	call SceneLoad	 ; 
	sts s240_error,r24	 ;  s240_error, D.4748
	tst r24	 ;  D.4748
	breq .L248	 ; ,
	call GameError	 ; 
.L234:
	ldi r24,0	 ; 
	call ScreenFade	 ; 
	sts save_pending,__zero_reg__
	sts gauntlet_demo,__zero_reg__	 ;  gauntlet_demo,
	sts gauntlet_level,__zero_reg__	 ;  gauntlet_level,
	ldi r24,lo8(-1)	 ;  tmp212,
	sts gauntlet_level_request,r24	 ;  gauntlet_level_request, tmp212
	sts player_transition,__zero_reg__	 ;  player_transition,
	call LinkInit	 ; 
	rjmp .L222	 ; 
.L273:
	lds r24,link_frame	 ;  D.4749, link_frame
	lds r25,link_frame+1	 ;  D.4749, link_frame
	sbiw r24,1	 ;  D.4749,
	brne .L246	 ; ,
	ldd r16,Y+3	 ;  previous, buttons
	ldd r17,Y+4	 ;  previous, buttons
	rjmp .L246	 ; 
.L248:
	call SceneShow	 ; 
	sts gauntlet_frontend,__zero_reg__	 ;  gauntlet_frontend,
	call GameAudioStart	 ; 
/* #APP */
 ;  63 "../ending.inc" 1
	.global gauntlet_ending_ready
gauntlet_ending_ready:
 ;  0 "" 2
/* #NOAPP */
	ldi r16,0	 ;  scroll
	ldi r17,0	 ;  scroll
	ldi r24,lo8(8)	 ; ,
	mov r14,r24	 ;  previous,
.L249:
	ldi r24,lo8(2)	 ; ,
	call RouteTick	 ; 
	mov r15,r24	 ;  buttons,
	ldi r24,0	 ; 
	call GameAudioTick	 ; 
	sbrs r15,3	 ;  buttons,
	rjmp .L250	 ; 
	sbrs r14,3	 ;  previous,
	rjmp .L234	 ; 
.L250:
	ldi r20,lo8(-9)	 ; ,
	ldi r21,lo8(58)	 ; ,
	ldi r22,lo8(88)	 ; ,
	ldi r23,lo8(1)	 ; ,
	movw r24,r16	 ; , scroll
	call SceneScroll	 ; 
	subi r16,-1	 ;  scroll,
	sbci r17,-1	 ;  scroll,
	cpi r16,-120	 ;  scroll,
	ldi r27,4	 ; ,
	cpc r17,r27	 ;  scroll,
	brne .L251	 ; ,
	ldi r16,0	 ;  scroll
	ldi r17,0	 ;  scroll
.L251:
	mov r14,r15	 ;  previous, buttons
	rjmp .L249	 ; 
.L247:
	cpi r24,lo8(101)	 ;  D.4748,
	brsh .L253	 ; ,
	lds r24,player_transition	 ;  player_transition, player_transition
	cpse r24,__zero_reg__	 ;  player_transition
	call RouteScreen	 ; 
.L254:
	lds r24,gauntlet_level_request	 ;  gauntlet_level_request, gauntlet_level_request
	sts gauntlet_level,r24	 ;  gauntlet_level, gauntlet_level_request
	ldi r24,lo8(-1)	 ;  tmp188,
	sts gauntlet_level_request,r24	 ;  gauntlet_level_request, tmp188
	movw r16,r14	 ;  previous, D.4749
	andi r16,252	 ;  previous,
	clr r17	 ;  previous
	rjmp .L223	 ; 
.L253:
	lds r24,hud_valid	 ;  hud_valid, hud_valid
	sbrs r24,7	 ;  hud_valid,
	rjmp .L256	 ; 
	mov r24,r16	 ;  D.4749, previous
	com r24	 ;  D.4749
	and r24,r14	 ;  D.4749, D.4749
	sbrs r24,2	 ;  D.4749,
	rjmp .L257	 ; 
	lds r24,gauntlet_online
	tst r24
	breq 1f
	lds r24,view_player
	cpse r24,__zero_reg__
	rjmp .L257
1:	ldi r24,lo8(1)	 ; ,
	call SaveMenu	 ; 
	ldi r24,lo8(1)	 ; ,
	call PauseScreen	 ; 
	call LinkResume	 ; 
	ldi r24,0	 ; 
	call ReadJoypad	 ; 
	movw r16,r24	 ;  previous,
	sts s240_busy,__zero_reg__	 ;  s240_busy,
	rjmp .L229	 ; 
.L257:
	call PauseMenu	 ; 
	cpi r24,lo8(2)	 ;  action,
	brne .+2	 ; 
	rjmp .L234	 ; 
	cpi r24,lo8(1)	 ;  action,
	brne .L256	 ; ,
	ldd r24,Y+3	 ;  buttons, buttons
	ldd r25,Y+4	 ;  buttons, buttons
	ori r24,8	 ;  D.4749,
	std Y+4,r25	 ;  buttons, D.4749
	std Y+3,r24	 ;  buttons, D.4749
.L256:
	lds r24,hud_valid	 ;  hud_valid, hud_valid
	sbrs r24,7	 ;  hud_valid,
	rjmp .L259	 ; 
	com r16	 ;  D.4749
	ldd r24,Y+3	 ;  buttons, buttons
	and r16,r24	 ;  D.4749, buttons
	sbrs r16,3	 ;  D.4749,
	rjmp .L259	 ; 
	ldi r24,0	 ; 
	call PauseScreen	 ; 
	call LinkResume	 ; 
	ldi r24,lo8(1)	 ;  tmp199,
	sts s240_busy,r24	 ;  s240_busy, tmp199
	call PlayerSpritesRestore	 ; 
.L259:
	ldd r16,Y+3	 ;  previous, buttons
	ldd r17,Y+4	 ;  previous, buttons
/* #APP */
 ;  1097 "../Gauntlet.c" 1
	.global gauntlet_monsters_begin
gauntlet_monsters_begin:
 ;  0 "" 2
/* #NOAPP */
	/* Offline local drop-in: any inactive pad 1..3 pressing START joins. */
	lds r24,gauntlet_online
	lds r25,monster_paused
	or r24,r25
	brne .L260
	lds r24,player_enabled
	tst r24
	breq .L260
	ldi r24,1
.Ldropin_chk:
	push r24
	call GameBit
	lds r25,player_mask
	and r24,r25
	pop r24
	brne .Ldropin_next
	mov r25,r24
	lsl r25
	ldi r30,lo8(player_buttons)
	ldi r31,hi8(player_buttons)
	add r30,r25
	adc r31,__zero_reg__
	ld r25,Z
	sbrs r25,3
	rjmp .Ldropin_next
	push r24
	call PlayerJoin
	pop r24
.Ldropin_next:
	inc r24
	cpi r24,4
	brlo .Ldropin_chk
.L260:
	ldd r24,Y+3	 ; , buttons
	ldd r25,Y+4	 ; , buttons
	call MonstersTick	 ; 
	lds r24,monster_paused	 ;  monster_paused, monster_paused
	cpse r24,__zero_reg__	 ;  monster_paused,
	rjmp .L272	 ; 
	lds r24,hud_valid	 ;  hud_valid, hud_valid
	rol r24	 ;  D.4748
	clr r24	 ;  D.4748
	rol r24	 ;  D.4748
	rjmp .L261	 ; 
.L272:
	ldi r24,lo8(1)	 ;  D.4747,
.L261:
	call GameAudioTick	 ; 
/* #APP */
 ;  1100 "../Gauntlet.c" 1
	.global gauntlet_monsters_end
gauntlet_monsters_end:
 ;  0 "" 2
/* #NOAPP */
	lds r25,monster_paused	 ;  monster_paused, monster_paused
	ldi r24,0
	cpi r25,lo8(1)	 ;  monster_paused,
	brne .L262	 ; ,
	inc r24
.L262:
	lds r18,hud_valid	 ;  hud_valid, hud_valid
	rol r18	 ;  D.4748
	clr r18	 ;  D.4748
	rol r18	 ;  D.4748
	cp r24,r18	 ;  D.4747, D.4747
	breq .L245	 ; ,
	call PauseScreen	 ; 
	call LinkResume	 ; 
.L245:
	/* Offline dead-viewer fallback: if local view_player is dead, follow lowest alive seat. */
	lds r24,gauntlet_online
	tst r24
	brne .L245_draw
	lds r24,player_enabled
	tst r24
	breq .L245_draw
	lds r24,view_player
	tst r24
	brne 1f
	lds r20,player_health
	lds r21,player_health+1
	rjmp 2f
1:	dec r24
	swap r24
	ldi r30,lo8(other+4)
	ldi r31,hi8(other+4)
	add r30,r24
	adc r31,__zero_reg__
	ld r20,Z+
	ld r21,Z
2:	or r20,r21
	brne .L245_draw
	lds r18,player_mask
	clr r19
	ldi r30,lo8(other+4)
	ldi r31,hi8(other+4)
3:	lsr r18
	brcc 5f
	tst r19
	brne 4f
	lds r20,player_health
	lds r21,player_health+1
	rjmp 6f
4:	ld r20,Z
	ldd r21,Z+1
6:	or r20,r21
	breq 5f
	sts view_player,r19
	call PlayerViewSwap
	clr r24
	call CameraUpdate
	call PlayerViewSwap
	rjmp .L245_draw
5:	tst r19
	breq 7f
	adiw r30,16
7:	inc r19
	tst r18
	brne 3b
.L245_draw:
	lds r24,hud_valid	 ;  hud_valid, hud_valid
	sbrs r24,7	 ;  hud_valid,
	call DrawPlayerView	 ; 
.L263:
	sts s240_busy,__zero_reg__	 ;  s240_busy,
/* #APP */
 ;  1121 "../Gauntlet.c" 1
	.global gauntlet_frame_ready
gauntlet_frame_ready:
 ;  0 "" 2
/* #NOAPP */
	rjmp .L229	 ; 
.L242:
	mov r15,__zero_reg__	 ;  confirmed
	rjmp .L265	 ; 
	.size	main, .-main
	.section	.progmem.data.message.3056,"a",@progbits
	.type	message.3056, @object
	.size	message.3056, 14
message.3056:
	.byte	29
	.byte	34
	.byte	28
	.byte	33
	.byte	12
	.byte	38
	.byte	44
	.byte	33
	.byte	22
	.byte	12
	.byte	0
	.byte	0
	.byte	0
	.byte	46
	.section	.progmem.data.fallback.3067,"a",@progbits
	.type	fallback.3067, @object
	.size	fallback.3067, 6
fallback.3067:
	.byte	35
	.byte	31
	.byte	20
	.byte	44
	.byte	24
	.byte	37
	.section	.progmem.data.__c.3245,"a",@progbits
	.type	__c.3245, @object
	.size	__c.3245, 5
__c.3245:
	.string	"GFA1"
	.section	.progmem.data.__c.3280,"a",@progbits
	.type	__c.3280, @object
	.size	__c.3280, 6
__c.3280:
	.string	"\017\020\021\020\017"
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
