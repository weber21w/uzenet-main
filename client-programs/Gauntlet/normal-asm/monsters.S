/* Maintained AVR assembly for the canonical normal128K cartridge.
 * Migrated from monsters.c using the verified
 * existing instruction sequence. This initial conversion is behavior/size
 * neutral; it is not a claim that compiler-emitted code is hand-optimized.
 * The C original remains a reference for alternate builds and regression work.
 * Do not regenerate over manual assembly changes. See normal-asm/README.md.
 */
	.file	"monsters.c"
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
 ;  -D VRAM_TILES_V=24 -D RTLIST_ENABLE=0 ../monsters.c -mn-flash=1
 ;  -mno-skip-bug -mstrict-X -mcall-prologues -mmcu=avr5
 ;  -auxbase-strip /home/datastream/dev/uzebox-master/demos/Gauntlet/normal-asm/monsters.S
 ;  -g0 -Os -Wall -Wextra -std=gnu99 -fsigned-char -ffunction-sections
 ;  -fdata-sections -fno-toplevel-reorder -fno-tree-switch-conversion
 ;  -fno-strict-aliasing -fno-common -fno-move-loop-invariants
 ;  -fno-tree-loop-optimize -fira-algorithm=priority -ftree-forwprop
 ;  -fno-tree-pre -fno-tree-dce -fverbose-asm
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
 ;  -ftree-dominator-opts -ftree-dse -ftree-forwprop -ftree-fre
 ;  -ftree-loop-if-convert -ftree-loop-im -ftree-loop-ivcanon
 ;  -ftree-parallelize-loops= -ftree-phiprop -ftree-pta -ftree-reassoc
 ;  -ftree-scev-cprop -ftree-sink -ftree-slsr -ftree-sra -ftree-tail-merge
 ;  -ftree-ter -ftree-vrp -funit-at-a-time -fverbose-asm
 ;  -fzero-initialized-in-bss -mcall-prologues -mstrict-X

.global	dragon_scene
	.section	.bss.dragon_scene,"aw",@nobits
	.type	dragon_scene, @object
	.size	dragon_scene, 1
dragon_scene:
	.zero	1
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
.global	hero_health_progression
	.section	.progmem.data.hero_health_progression,"a",@progbits
	.type	hero_health_progression, @object
	.size	hero_health_progression, 8
hero_health_progression:
	.byte	49
	.byte	4
	.byte	45
	.byte	5
	.byte	40
	.byte	5
	.byte	41
	.byte	6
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
/* #APP */
	.global hero_shot,exit_next,Ricochet,ProjectileImpact
	.global gauntlet_tas_compat
.set gauntlet_tas_compat,0
	.global gauntlet_passwords
.set gauntlet_passwords,0
/* #NOAPP */
.global	monster_paused
	.section	.bss.monster_paused,"aw",@nobits
	.type	monster_paused, @object
	.size	monster_paused, 1
monster_paused:
	.zero	1
.global	monster_stress
	.section	.bss.monster_stress,"aw",@nobits
	.type	monster_stress, @object
	.size	monster_stress, 1
monster_stress:
	.zero	1
.global	monster_active
	.section	.bss.monster_active,"aw",@nobits
	.type	monster_active, @object
	.size	monster_active, 1
monster_active:
	.zero	1
.global	monster_peak
	.section	.bss.monster_peak,"aw",@nobits
	.type	monster_peak, @object
	.size	monster_peak, 1
monster_peak:
	.zero	1
.global	monster_work_limit
	.section	.data.monster_work_limit,"aw",@progbits
	.type	monster_work_limit, @object
	.size	monster_work_limit, 1
monster_work_limit:
	.byte	2
.global	monster_work
	.section	.bss.monster_work,"aw",@nobits
	.type	monster_work, @object
	.size	monster_work, 1
monster_work:
	.zero	1
.global	monster_cursor
	.section	.bss.monster_cursor,"aw",@nobits
	.type	monster_cursor, @object
	.size	monster_cursor, 1
monster_cursor:
	.zero	1
.global	monster_tick
	.section	.bss.monster_tick,"aw",@nobits
	.type	monster_tick, @object
	.size	monster_tick, 2
monster_tick:
	.zero	2
.global	monster_spawns
	.section	.bss.monster_spawns,"aw",@nobits
	.type	monster_spawns, @object
	.size	monster_spawns, 2
monster_spawns:
	.zero	2
.global	monster_moves
	.section	.bss.monster_moves,"aw",@nobits
	.type	monster_moves, @object
	.size	monster_moves, 2
monster_moves:
	.zero	2
.global	monster_contacts
	.section	.bss.monster_contacts,"aw",@nobits
	.type	monster_contacts, @object
	.size	monster_contacts, 2
monster_contacts:
	.zero	2
.global	monster_tiles
	.section	.bss.monster_tiles,"aw",@nobits
	.type	monster_tiles, @object
	.size	monster_tiles, 2
monster_tiles:
	.zero	2
.global	monster_tiles_peak
	.section	.bss.monster_tiles_peak,"aw",@nobits
	.type	monster_tiles_peak, @object
	.size	monster_tiles_peak, 2
monster_tiles_peak:
	.zero	2
.global	monster_delay_peak
	.section	.bss.monster_delay_peak,"aw",@nobits
	.type	monster_delay_peak, @object
	.size	monster_delay_peak, 2
monster_delay_peak:
	.zero	2
	.section	.data.marker_x,"aw",@progbits
	.type	marker_x, @object
	.size	marker_x, 1
marker_x:
	.byte	-1
	.section	.bss.marker_y,"aw",@nobits
	.type	marker_y, @object
	.size	marker_y, 1
marker_y:
	.zero	1
	.section	.bss.previous,"aw",@nobits
	.type	previous, @object
	.size	previous, 2
previous:
	.zero	2
	.section	.bss.stress_cell,"aw",@nobits
	.type	stress_cell, @object
	.size	stress_cell, 2
stress_cell:
	.zero	2
/* #APP */
	.global previous
/* #NOAPP */
.global	player_enabled
	.section	.data.player_enabled,"aw",@progbits
	.type	player_enabled, @object
	.size	player_enabled, 1
player_enabled:
	.byte	1
.global	player_x
	.section	.data.player_x,"aw",@progbits
	.type	player_x, @object
	.size	player_x, 1
player_x:
	.byte	18
.global	player_y
	.section	.data.player_y,"aw",@progbits
	.type	player_y, @object
	.size	player_y, 1
player_y:
	.byte	10
.global	player_direction
	.section	.bss.player_direction,"aw",@nobits
	.type	player_direction, @object
	.size	player_direction, 1
player_direction:
	.zero	1
.global	player_health
	.section	.data.player_health,"aw",@progbits
	.type	player_health, @object
	.size	player_health, 2
player_health:
	.word	820
.global	player_moves
	.section	.bss.player_moves,"aw",@nobits
	.type	player_moves, @object
	.size	player_moves, 2
player_moves:
	.zero	2
.global	player_attacks
	.section	.bss.player_attacks,"aw",@nobits
	.type	player_attacks, @object
	.size	player_attacks, 2
player_attacks:
	.zero	2
.global	player_kills
	.section	.bss.player_kills,"aw",@nobits
	.type	player_kills, @object
	.size	player_kills, 2
player_kills:
	.zero	2
.global	player_hits
	.section	.bss.player_hits,"aw",@nobits
	.type	player_hits, @object
	.size	player_hits, 2
player_hits:
	.zero	2
.global	player_px
	.section	.bss.player_px,"aw",@nobits
	.type	player_px, @object
	.size	player_px, 2
player_px:
	.zero	2
.global	player_py
	.section	.bss.player_py,"aw",@nobits
	.type	player_py, @object
	.size	player_py, 2
player_py:
	.zero	2
.global	player_treasure
	.section	.bss.player_treasure,"aw",@nobits
	.type	player_treasure, @object
	.size	player_treasure, 2
player_treasure:
	.zero	2
.global	player_doors
	.section	.bss.player_doors,"aw",@nobits
	.type	player_doors, @object
	.size	player_doors, 2
player_doors:
	.zero	2
.global	player_keys
	.section	.bss.player_keys,"aw",@nobits
	.type	player_keys, @object
	.size	player_keys, 1
player_keys:
	.zero	1
.global	player_bombs
	.section	.bss.player_bombs,"aw",@nobits
	.type	player_bombs, @object
	.size	player_bombs, 1
player_bombs:
	.zero	1
.global	player_transition
	.section	.bss.player_transition,"aw",@nobits
	.type	player_transition, @object
	.size	player_transition, 1
player_transition:
	.zero	1
.global	player_pose
	.section	.bss.player_pose,"aw",@nobits
	.type	player_pose, @object
	.size	player_pose, 1
player_pose:
	.zero	1
.global	player_rank
	.section	.bss.player_rank,"aw",@nobits
	.type	player_rank, @object
	.size	player_rank, 1
player_rank:
	.zero	1
.global	player_notice
	.section	.bss.player_notice,"aw",@nobits
	.type	player_notice, @object
	.size	player_notice, 1
player_notice:
	.zero	1
.global	player_exit
	.section	.bss.player_exit,"aw",@nobits
	.type	player_exit, @object
	.size	player_exit, 1
player_exit:
	.zero	1
.global	player_class
	.section	.data.player_class,"aw",@progbits
	.type	player_class, @object
	.size	player_class, 1
player_class:
	.byte	3
.global	room_frames
	.section	.bss.room_frames,"aw",@nobits
	.type	room_frames, @object
	.size	room_frames, 2
room_frames:
	.zero	2
.global	monster_animation_phase
	.section	.bss.monster_animation_phase,"aw",@nobits
	.type	monster_animation_phase, @object
	.size	monster_animation_phase, 1
monster_animation_phase:
	.zero	1
.global	monster_animation_clock
	.section	.bss.monster_animation_clock,"aw",@nobits
	.type	monster_animation_clock, @object
	.size	monster_animation_clock, 1
monster_animation_clock:
	.zero	1
.global	render_enemy_shots
	.section	.bss.render_enemy_shots,"aw",@nobits
	.type	render_enemy_shots, @object
	.size	render_enemy_shots, 1
render_enemy_shots:
	.zero	1
	.section	.bss.exit_next,"aw",@nobits
	.type	exit_next, @object
	.size	exit_next, 1
exit_next:
	.zero	1
	.section	.bss.collect_fraction,"aw",@nobits
	.type	collect_fraction, @object
	.size	collect_fraction, 1
collect_fraction:
	.zero	1
.global	shots
	.section	.bss.shots,"aw",@nobits
	.type	shots, @object
	.size	shots, 12
shots:
	.zero	12
.global	player_shots
	.section	.bss.player_shots,"aw",@nobits
	.type	player_shots, @object
	.size	player_shots, 2
player_shots:
	.zero	2
.global	shot_hits
	.section	.bss.shot_hits,"aw",@nobits
	.type	shot_hits, @object
	.size	shot_hits, 2
shot_hits:
	.zero	2
	.section	.bss.dead_players,"aw",@nobits
	.type	dead_players, @object
	.size	dead_players, 1
dead_players:
	.zero	1
	.section	.bss.health_clock,"aw",@nobits
	.type	health_clock, @object
	.size	health_clock, 1
health_clock:
	.zero	1
	.section	.bss.arrival_health_due,"aw",@nobits
	.type	arrival_health_due, @object
	.size	arrival_health_due, 1
arrival_health_due:
	.zero	1
/* #APP */
	.global health_clock
/* #NOAPP */
	.section	.bss.plate_present,"aw",@nobits
	.type	plate_present, @object
	.size	plate_present, 1
plate_present:
	.zero	1
/* #APP */
	.global plate_present
/* #NOAPP */
.global	game_frame
	.section	.bss.game_frame,"aw",@nobits
	.type	game_frame, @object
	.size	game_frame, 2
game_frame:
	.zero	2
.global	password_key
	.section	.bss.password_key,"aw",@nobits
	.type	password_key, @object
	.size	password_key, 2
password_key:
	.zero	2
.global	player_upgrades
	.section	.bss.player_upgrades,"aw",@nobits
	.type	player_upgrades, @object
	.size	player_upgrades, 1
player_upgrades:
	.zero	1
.global	player_teleport
	.section	.bss.player_teleport,"aw",@nobits
	.type	player_teleport, @object
	.size	player_teleport, 1
player_teleport:
	.zero	1
.global	player_repellent
	.section	.bss.player_repellent,"aw",@nobits
	.type	player_repellent, @object
	.size	player_repellent, 1
player_repellent:
	.zero	1
.global	player_repellent_time
	.section	.bss.player_repellent_time,"aw",@nobits
	.type	player_repellent_time, @object
	.size	player_repellent_time, 1
player_repellent_time:
	.zero	1
.global	player_effects
	.section	.bss.player_effects,"aw",@nobits
	.type	player_effects, @object
	.size	player_effects, 4
player_effects:
	.zero	4
	.section	.bss.player_attack,"aw",@nobits
	.type	player_attack, @object
	.size	player_attack, 1
player_attack:
	.zero	1
	.section	.bss.player_invulnerable,"aw",@nobits
	.type	player_invulnerable, @object
	.size	player_invulnerable, 1
player_invulnerable:
	.zero	1
	.section	.bss.player_dirty,"aw",@nobits
	.type	player_dirty, @object
	.size	player_dirty, 1
player_dirty:
	.zero	1
	.section	.bss.player_firing,"aw",@nobits
	.type	player_firing, @object
	.size	player_firing, 1
player_firing:
	.zero	1
	.section	.bss.door_group,"aw",@nobits
	.type	door_group, @object
	.size	door_group, 1
door_group:
	.zero	1
	.section	.bss.door_cursor,"aw",@nobits
	.type	door_cursor, @object
	.size	door_cursor, 1
door_cursor:
	.zero	1
	.section	.bss.interaction_work,"aw",@nobits
	.type	interaction_work, @object
	.size	interaction_work, 1
interaction_work:
	.zero	1
	.section	.data.bomb_cursor,"aw",@progbits
	.type	bomb_cursor, @object
	.size	bomb_cursor, 1
bomb_cursor:
	.byte	-128
	.section	.bss.bomb_held,"aw",@nobits
	.type	bomb_held, @object
	.size	bomb_held, 1
bomb_held:
	.zero	1
	.section	.bss.bomb_class,"aw",@nobits
	.type	bomb_class, @object
	.size	bomb_class, 1
bomb_class:
	.zero	1
/* #APP */
	.global bomb_class,bomb_cursor,Remove,Move,Reveal,hero_potion_power
/* #NOAPP */
.global	player_count
	.section	.data.player_count,"aw",@progbits
	.type	player_count, @object
	.size	player_count, 1
player_count:
	.byte	1
.global	view_player
	.section	.bss.view_player,"aw",@nobits
	.type	view_player, @object
	.size	view_player, 1
view_player:
	.zero	1
.global	player2_buttons
	.section	.bss.player2_buttons,"aw",@nobits
	.type	player2_buttons, @object
	.size	player2_buttons, 2
player2_buttons:
	.zero	2
	.section	.bss.other,"aw",@nobits
	.type	other, @object
	.size	other, 37
other:
	.zero	37
/* #APP */
	.global other, player_invulnerable
/* #NOAPP */
	.section	.text.PlayerOtherClass,"ax",@progbits
.global	PlayerOtherClass
	.type	PlayerOtherClass, @function
PlayerOtherClass:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,other+28	 ; , other.character
	ret
	.size	PlayerOtherClass, .-PlayerOtherClass
/* #APP */
	.global dead_players
/* #NOAPP */
	.section	.text.PlayerSetOtherClass,"ax",@progbits
.global	PlayerSetOtherClass
	.type	PlayerSetOtherClass, @function
PlayerSetOtherClass:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	andi r24,lo8(3)	 ;  D.4530,
	sts other+28,r24	 ;  other.character, D.4530
	ret
	.size	PlayerSetOtherClass, .-PlayerSetOtherClass
/* #APP */
	.global player_dirty, bomb_held, player_firing
/* #NOAPP */
	.section	.text.PlayerJoin,"ax",@progbits
.global	PlayerJoin
	.type	PlayerJoin, @function
PlayerJoin:
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	ldi r28,lo8(other)	 ;  tmp49,
	ldi r29,hi8(other)	 ; ,
	ldd r24,Y+28	 ;  hero, other.character
	ldi r25,lo8(37)	 ;  tmp51,
	movw r30,r28	 ; , tmp49
	0:
	st Z+,__zero_reg__	 ; 
	dec r25	 ;  tmp51
	brne 0b
	lds r18,player_px	 ;  player_px, player_px
	lds r19,player_px+1	 ;  player_px, player_px
	std Y+1,r19	 ;  other.px, player_px
	st Y,r18	 ;  other.px, player_px
	lds r18,player_py	 ;  player_py, player_py
	lds r19,player_py+1	 ;  player_py, player_py
	std Y+3,r19	 ;  other.py, player_py
	std Y+2,r18	 ;  other.py, player_py
	lds r25,player_x	 ;  player_x, player_x
	std Y+14,r25	 ;  other.x, player_x
	lds r25,player_y	 ;  player_y, player_y
	std Y+15,r25	 ;  other.y, player_y
	lds r18,s240_x	 ;  D.4532, s240_x
	lds r19,s240_x+1	 ;  D.4532, s240_x
	std Y+11,r19	 ;  other.cx, D.4532
	std Y+10,r18	 ;  other.cx, D.4532
	lds r18,s240_y	 ;  D.4532, s240_y
	lds r19,s240_y+1	 ;  D.4532, s240_y
	std Y+13,r19	 ;  other.cy, D.4532
	std Y+12,r18	 ;  other.cy, D.4532
	call PlayerJoinClass	 ; 
	std Y+18,__zero_reg__	 ;  other.bombs,
	ldi r24,lo8(2)	 ;  tmp64,
	sts player_count,r24	 ;  player_count, tmp64
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	ret
	.size	PlayerJoin, .-PlayerJoin
	.section	.progmem.data.state_fields,"a",@progbits
	.type	state_fields, @object
	.size	state_fields, 112
state_fields:
	.word	dragon_scene-256
	.word	monster_paused-256
	.word	monster_stress-256
	.word	monster_active-256
	.word	monster_peak-256
	.word	monster_work_limit-256
	.word	monster_cursor-256
	.word	monster_tick+3840
	.word	previous+3840
	.word	player_enabled-256
	.word	player_x-256
	.word	player_y-256
	.word	player_direction-256
	.word	player_health+3840
	.word	player_px+3840
	.word	player_py+3840
	.word	player_treasure+3840
	.word	player_keys-256
	.word	player_bombs-256
	.word	player_transition-256
	.word	player_rank-256
	.word	player_notice-256
	.word	player_exit-256
	.word	player_class-256
	.word	room_frames+3840
	.word	exit_next-256
	.word	player_moves+3840
	.word	player_pose-256
	.word	shots-20736
	.word	player_attack-256
	.word	player_teleport-256
	.word	player_invulnerable-256
	.word	player_dirty-256
	.word	player_firing-256
	.word	door_group-256
	.word	door_cursor-256
	.word	bomb_cursor-256
	.word	bomb_held-256
	.word	bomb_class-256
	.word	other-4352
	.word	dead_players-256
	.word	player_count-256
	.word	s240_x+3840
	.word	s240_y+3840
	.word	gauntlet_level_request-256
	.word	health_clock-256
	.word	arrival_health_due-256
	.word	game_frame+3840
	.word	password_key+3840
	.word	player_upgrades-256
	.word	player_repellent-256
	.word	player_repellent_time-256
	.word	player_effects+12032
	.word	save_pending-256
	.word	monster_animation_phase-256
	.word	monster_animation_clock-256
	.type	state_fields_end, @object
	.size	state_fields_end, 0
state_fields_end:
/* #APP */
	.global state_fields, state_fields_end
/* #NOAPP */
	.section	.text.MonstersSave,"ax",@progbits
.global	MonstersSave
	.type	MonstersSave, @function
MonstersSave:
/* prologue: naked */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
/* #APP */
 ;  229 "../monsters.c" 1
	ldi r24,0
	rjmp StateCopy	 ; 
 ;  0 "" 2
/* epilogue start */
/* #NOAPP */
	.size	MonstersSave, .-MonstersSave
	.section	.text.MonstersLoad,"ax",@progbits
.global	MonstersLoad
	.type	MonstersLoad, @function
MonstersLoad:
/* prologue: naked */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
/* #APP */
 ;  230 "../monsters.c" 1
	ldi r24,1
	rjmp StateCopy	 ; 
 ;  0 "" 2
/* epilogue start */
/* #NOAPP */
	.size	MonstersLoad, .-MonstersLoad
	.section	.text.Facing,"ax",@progbits
	.type	Facing, @function
Facing:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r30,r22	 ;  tmp56, y
	lsl r30	 ;  tmp56
	add r30,r22	 ;  D.4537, y
	add r30,r24	 ;  x + 3*y, reduced modulo one byte
	subi r30,lo8(-4)	 ;  table index, same byte wrap as reference
	ldi r31,0	 ;  D.4538
	subi r30,lo8(-(PursuitFaces))	 ;  D.4539,
	sbci r31,hi8(-(PursuitFaces))	 ;  D.4539,
/* #APP */
 ;  235 "../monsters.c" 1
	lpm r24, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	ret
	.size	Facing, .-Facing
	.section	.progmem.data.dx,"a",@progbits
	.type	dx, @object
	.size	dx, 8
dx:
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	0
	.byte	-1
	.byte	-1
	.byte	-1
	.section	.progmem.data.dy,"a",@progbits
	.type	dy, @object
	.size	dy, 8
dy:
	.byte	1
	.byte	1
	.byte	0
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	0
	.byte	1
/* #APP */
	.global dx,dy
/* #NOAPP */
	.section	.progmem.data.lobber_quadrant,"a",@progbits
	.type	lobber_quadrant, @object
	.size	lobber_quadrant, 8
lobber_quadrant:
	.byte	-128
	.byte	32
	.byte	16
	.byte	-128
	.byte	16
	.byte	0
	.byte	0
	.byte	0
	.section	.progmem.data.lobber_aim_packed,"a",@progbits
	.type	lobber_aim_packed, @object
	.size	lobber_aim_packed, 50
lobber_aim_packed:
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	-113
	.byte	-120
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	127
	.byte	119
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	111
	.byte	102
	.byte	-1
	.byte	-1
	.byte	-1
	.byte	85
	.byte	102
	.byte	-1
	.byte	-1
	.byte	79
	.byte	85
	.byte	85
	.byte	-1
	.byte	-1
	.byte	67
	.byte	68
	.byte	85
	.byte	-1
	.byte	47
	.byte	50
	.byte	68
	.byte	-12
	.byte	0
	.byte	33
	.byte	50
	.byte	67
	.byte	-12
	.byte	0
	.byte	17
	.byte	34
	.byte	51
	.byte	-1
	.byte	0
	.byte	17
	.byte	34
	.byte	-1
	.byte	-1
	.section	.progmem.data.lobber_velocity,"a",@progbits
	.type	lobber_velocity, @object
	.size	lobber_velocity, 64
lobber_velocity:
	.byte	0
	.byte	24
	.byte	48
	.byte	70
	.byte	90
	.byte	106
	.byte	118
	.byte	124
	.byte	-128
	.byte	124
	.byte	118
	.byte	106
	.byte	90
	.byte	70
	.byte	48
	.byte	24
	.byte	0
	.byte	-23
	.byte	-47
	.byte	-69
	.byte	-89
	.byte	-105
	.byte	-117
	.byte	-125
	.byte	-127
	.byte	-125
	.byte	-117
	.byte	-105
	.byte	-89
	.byte	-69
	.byte	-47
	.byte	-23
	.byte	-128
	.byte	124
	.byte	118
	.byte	106
	.byte	90
	.byte	70
	.byte	48
	.byte	24
	.byte	0
	.byte	-23
	.byte	-47
	.byte	-69
	.byte	-89
	.byte	-105
	.byte	-117
	.byte	-125
	.byte	-127
	.byte	-125
	.byte	-117
	.byte	-105
	.byte	-89
	.byte	-69
	.byte	-47
	.byte	-23
	.byte	0
	.byte	24
	.byte	48
	.byte	70
	.byte	90
	.byte	106
	.byte	118
	.byte	124
	.section	.progmem.data.lobber_range,"a",@progbits
	.type	lobber_range, @object
	.size	lobber_range, 9
lobber_range:
	.byte	32
	.byte	32
	.byte	28
	.byte	28
	.byte	28
	.byte	24
	.byte	20
	.byte	16
	.byte	0
/* #APP */
	.global lobber_velocity
	.global lobber_quadrant,lobber_aim_packed,lobber_range
	.global FireballContact
	.global Touch,CollectGhost,InitContents
	.global DragonRemove
/* #NOAPP */
	.section	.text.DragonRemove,"ax",@progbits
	.type	DragonRemove, @function
DragonRemove:
	ldi r26,lo8(6)	 ; ,
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 4) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 6 */
/* stack size = 10 */
.L__stack_usage = 10
	mov r16,r24	 ;  slot, slot
	call DragonIndex	 ; 
	cpi r24,lo8(3)	 ;  i,
	brsh .L8	 ; ,
	ldi r22,lo8(-128)	 ; ,
	subi r24,lo8(-(-128))	 ; ,
	call DragonWrite	 ; 
.L8:
	ldi r17,0	 ;  i
.L10:
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	mov r24,r17	 ; , i
	call FireballGet	 ; 
	ldd r18,Y+6	 ;  s.life, s.life
	ldi r19,0	 ;  D.4543
	mov r24,r16	 ;  D.4543, slot
	ldi r25,0	 ;  D.4543
	adiw r24,1	 ;  D.4543,
	cp r18,r24	 ;  D.4543, D.4543
	cpc r19,r25	 ;  D.4543, D.4543
	brne .L9	 ; ,
	std Y+6,__zero_reg__	 ;  s.life,
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	mov r24,r17	 ; , i
	call FireballPut	 ; 
.L9:
	subi r17,lo8(-(1))	 ;  i,
	cpi r17,lo8(6)	 ;  i,
	brne .L10	 ; ,
/* epilogue start */
	adiw r28,6	 ; ,
	ldi r30, lo8(4)	 ; 
	jmp __epilogue_restores__ + ((18 - 4) * 2)	 ; 
	.size	DragonRemove, .-DragonRemove
/* #APP */
	.global ObjectX
/* #NOAPP */
	.section	.text.QueueDraw,"ax",@progbits
	.type	QueueDraw, @function
QueueDraw:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r30,lo8(s240_cache+574)	 ;  tmp46,
	ldi r31,hi8(s240_cache+574)	 ; ,
	ld r24,Z	 ;  MEM[(u8 *)&s240_cache + 574B], MEM[(u8 *)&s240_cache + 574B]
	subi r24,lo8(-(1))	 ;  D.4546,
	andi r24,lo8(15)	 ;  D.4545,
	st Z,r24	 ;  MEM[(u8 *)&s240_cache + 574B], D.4545
	ret
	.size	QueueDraw, .-QueueDraw
/* #APP */
	.global QueueDraw
/* #NOAPP */
	.section	.text.FireballContact,"ax",@progbits
	.type	FireballContact, @function
FireballContact:
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	mov r28,r24	 ;  object, object
	mov r29,r22	 ;  family, family
	ldi r25,0	 ;  D.4549
	subi r24,1	 ; ,
	sbci r25,-4	 ; ,
	call NesReadSlow	 ; 
	cpse r24,r29	 ;  kind, family
	rjmp .L14	 ; 
	call ShotFlags	 ; 
	mov r25,r24	 ;  D.4548,
	andi r25,lo8(1)	 ;  D.4548,
	rjmp .L15	 ; 
.L14:
	ldi r18,lo8(2)	 ; ,
	ldi r20,0	 ; 
	ldi r22,lo8(1)	 ; ,
	mov r24,r28	 ; , object
	call ProjectileImpact	 ; 
	ldi r25,lo8(1)	 ;  D.4548,
	cpse r24,__zero_reg__	 ; ,
	rjmp .L15	 ; 
	ldi r25,0	 ;  D.4548
.L15:
	mov r24,r25	 ; , D.4548
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	ret
	.size	FireballContact, .-FireballContact
	.section	.text.BumpMonster,"ax",@progbits
	.type	BumpMonster, @function
BumpMonster:
	ldi r26,lo8(8)	 ; ,
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 5) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 8 */
/* stack size = 13 */
.L__stack_usage = 13
	lds r25,interaction_work	 ;  interaction_work, interaction_work
	cpse r25,__zero_reg__	 ;  interaction_work,
	rjmp .L17	 ; 
	mov r17,r24	 ;  owner, owner
	subi r17,lo8(-(-1))	 ;  D.4554,
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	mov r24,r17	 ; , D.4554
	call Get	 ; 
	ldd r20,Y+3	 ;  D.4554, m.kind
	tst r20	 ;  D.4554
	brne .+2	 ; 
	rjmp .L17	 ; 
	lds r24,player_attack	 ;  player_attack, player_attack
	cpse r24,__zero_reg__	 ;  player_attack,
	rjmp .L17	 ; 
	lds r24,player_firing	 ;  player_firing, player_firing
	cpse r24,__zero_reg__	 ;  player_firing,
	rjmp .L17	 ; 
	ldi r24,lo8(18)	 ;  tmp86,
	sts player_attack,r24	 ;  player_attack, tmp86
	cpi r20,lo8(3)	 ;  D.4554,
	brne .L19	 ; ,
	lds r24,player_direction	 ;  player_direction, player_direction
	std Y+5,r24	 ;  m.hp, player_direction
	std Y+8,__zero_reg__	 ;  m.due,
	std Y+7,__zero_reg__	 ;  m.due,
	rjmp .L35	 ; 
.L19:
	ldi r24,lo8(-18)	 ;  D.4554,
	add r24,r20	 ;  D.4554, D.4554
	cpi r24,lo8(10)	 ;  D.4554,
	brsh .L20	 ; ,
	ldd r24,Y+5	 ;  m.hp, m.hp
	sbrc r24,7	 ;  m.hp,
	rjmp .L17	 ; 
.L20:
	lds r24,player_upgrades	 ;  D.4554, player_upgrades
	andi r24,lo8(16)	 ;  D.4554,
	ldi r25,0	 ;  D.4556
	asr r25	 ;  D.4556
	ror r24	 ;  D.4556
	asr r25	 ;  D.4556
	ror r24	 ;  D.4556
	lds r15,player_class	 ;  player_class, player_class
	or r15,r24	 ;  melee_class, D.4556
	mov r18,r15	 ;  D.4557, melee_class
	ldi r19,0	 ;  D.4557
	movw r30,r18	 ;  D.4558, D.4557
	subi r30,lo8(-(hero_melee))	 ;  D.4558,
	sbci r31,hi8(-(hero_melee))	 ;  D.4558,
/* #APP */
 ;  535 "../monsters.c" 1
	lpm r16, Z	 ;  amount
	
 ;  0 "" 2
/* #NOAPP */
	cpi r20,lo8(28)	 ;  D.4554,
	brlo .L21	 ; ,
	movw r30,r18	 ;  D.4558, D.4557
	subi r30,lo8(-(hero_melee_generator))	 ;  D.4558,
	sbci r31,hi8(-(hero_melee_generator))	 ;  D.4558,
/* #APP */
 ;  537 "../monsters.c" 1
	lpm r16, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r18	 ;  D.4558, D.4557
	subi r30,lo8(-(hero_melee_phase))	 ;  D.4558,
	sbci r31,hi8(-(hero_melee_phase))	 ;  D.4558,
/* #APP */
 ;  538 "../monsters.c" 1
	lpm r18, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	ldi r19,0	 ;  D.4559
	lds r24,game_frame	 ;  game_frame, game_frame
	lds r25,game_frame+1	 ;  game_frame, game_frame
	and r18,r24	 ;  D.4559, game_frame
	and r19,r25	 ;  D.4559, game_frame
	ldi r30,lo8(1)	 ;  D.4560,
	or r18,r19	 ;  D.4559
	breq .L22	 ; ,
	ldi r30,0	 ;  D.4560
.L22:
	add r16,r30	 ;  amount, D.4560
.L21:
	ldi r24,lo8(27)	 ; ,
	call GameSound	 ; 
	ldd r24,Y+3	 ;  m.kind, m.kind
	subi r24,lo8(-(-28))	 ;  D.4554,
	cpi r24,lo8(18)	 ;  D.4554,
	brsh .L23	 ; ,
	sbrs r15,0	 ;  melee_class,
	rjmp .L23	 ; 
	ldd r24,Y+5	 ;  D.4554, m.hp
	cp r16,r24	 ;  amount, D.4554
	brsh .L23	 ; ,
	sub r24,r16	 ;  D.4554, amount
	std Y+5,r24	 ;  m.hp, D.4554
.L35:
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	mov r24,r17	 ; , D.4554
	call Put	 ; 
	rjmp .L24	 ; 
.L23:
	mov r20,r16	 ; , amount
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	mov r24,r17	 ; , D.4554
	call Damage	 ; 
.L24:
	ldi r24,lo8(1)	 ;  tmp110,
	sts interaction_work,r24	 ;  interaction_work, tmp110
.L17:
/* epilogue start */
	adiw r28,8	 ; ,
	ldi r30, lo8(5)	 ; 
	jmp __epilogue_restores__ + ((18 - 5) * 2)	 ; 
	.size	BumpMonster, .-BumpMonster
	.section	.text.Teleporter,"ax",@progbits
	.type	Teleporter, @function
Teleporter:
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
	mov r17,r24	 ;  slot, slot
	movw r28,r22	 ;  m, m
	ldd r18,Y+4	 ;  D.4572, m_9(D)->hp
	mov r24,r18	 ; , D.4572
	andi r24,lo8(96)	 ; ,
	mov r15,r24	 ;  phase,
	breq .+2	 ; 
	rjmp .L37	 ; 
	lds r24,player_px	 ;  player_px, player_px
	lds r25,player_px+1	 ;  player_px, player_px
	lsr r25	 ;  D.4573
	ror r24	 ;  D.4573
	subi r24,lo8(-(2))	 ;  D.4572,
	andi r24,lo8(-8)	 ;  D.4572,
	mov r15,r24	 ;  x, D.4572
	lds r24,player_py	 ;  player_py, player_py
	lds r25,player_py+1	 ;  player_py, player_py
	lsr r25	 ;  D.4573
	ror r24	 ;  D.4573
	subi r24,lo8(-(2))	 ;  D.4572,
	mov r16,r24	 ;  y, D.4572
	andi r16,lo8(-8)	 ;  y,
	andi r18,lo8(7)	 ;  D.4572,
	mov r13,r18	 ;  direction, D.4572
	mov r14,__zero_reg__	 ;  i
.L40:
	mov r22,r16	 ; , y
	mov r24,r15	 ; , x
	call ProjectileTerrain	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L48	 ; 
	mov r22,r16	 ; , y
	mov r24,r15	 ; , x
	call TeleporterProbe.part.0	 ; 
	rjmp .L38	 ; 
.L48:
	ldi r24,lo8(2)	 ;  D.4581,
.L38:
	call ShotFlags	 ; 
	sbrc r24,0	 ; ,
	rjmp .L39	 ; 
	mov r24,r13	 ;  D.4575, direction
	ldi r25,0	 ;  D.4575
	movw r30,r24	 ;  D.4576, D.4575
	subi r30,lo8(-(dx))	 ;  D.4576,
	sbci r31,hi8(-(dx))	 ;  D.4576,
/* #APP */
 ;  19 "../teleporter.inc" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	ldi r18,lo8(8)	 ; ,
	mul r30,r18	 ;  __result,
	sub r15,r0	 ;  x
	clr __zero_reg__
	movw r30,r24	 ;  D.4576, D.4575
	subi r30,lo8(-(dy))	 ;  D.4576,
	sbci r31,hi8(-(dy))	 ;  D.4576,
/* #APP */
 ;  20 "../teleporter.inc" 1
	lpm r24, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	ldi r25,lo8(8)	 ; ,
	mul r24,r25	 ;  __result,
	sub r16,r0	 ;  y
	clr __zero_reg__
	inc r14	 ;  i
	ldi r18,lo8(4)	 ; ,
	cpse r14,r18	 ;  i,
	rjmp .L40	 ; 
.L39:
	mov r22,r16	 ; , y
	mov r24,r15	 ; , x
	call ProjectileTerrain	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L41	 ; 
	mov r22,r16	 ; , y
	mov r24,r15	 ; , x
	call TeleporterProbe.part.0	 ; 
	tst r24	 ; 
	breq .L42	 ; ,
.L41:
	ldd r24,Y+4	 ;  m_9(D)->hp, m_9(D)->hp
	subi r24,lo8(-(1))	 ;  D.4578,
	andi r24,lo8(7)	 ;  D.4579,
	ori r24,lo8(-128)	 ;  D.4579,
	std Y+4,r24	 ;  m_9(D)->hp, D.4579
	ldi r24,lo8(2)	 ;  tmp133,
	ldi r25,0	 ; 
	std Y+7,r25	 ;  m_9(D)->due, tmp133
	std Y+6,r24	 ;  m_9(D)->due, tmp133
	rjmp .L43	 ; 
.L42:
	ld r22,Y	 ; , m_9(D)->x
	mov r24,r17	 ; , slot
	call ObjectUnlink	 ; 
	ldi r20,0	 ; 
	ldd r22,Y+1	 ; , m_9(D)->y
	ld r24,Y	 ; , m_9(D)->x
	call Occupy	 ; 
	mov r22,r15	 ;  D.4572, x
	lsr r22	 ;  D.4572
	lsr r22	 ;  D.4572
	st Y,r22	 ;  m_9(D)->x, D.4572
	lsr r16	 ;  D.4572
	lsr r16	 ;  D.4572
	std Y+1,r16	 ;  m_9(D)->y, D.4572
	mov r24,r17	 ; , slot
	call ObjectInsert	 ; 
	ldi r20,lo8(1)	 ;  D.4572,
	add r20,r17	 ;  D.4572, slot
	ldd r22,Y+1	 ; , m_9(D)->y
	ld r24,Y	 ; , m_9(D)->x
	call Occupy	 ; 
	rjmp .L47	 ; 
.L37:
	ldi r24,lo8(10)	 ;  tmp139,
	ldi r25,0	 ; 
	std Y+7,r25	 ;  m_9(D)->due, tmp139
	std Y+6,r24	 ;  m_9(D)->due, tmp139
	ldi r24,lo8(96)	 ; ,
	cpse r15,r24	 ;  phase,
	rjmp .L44	 ; 
	lds r24,game_frame	 ;  game_frame, game_frame
	andi r24,lo8(7)	 ;  D.4572,
	ori r24,lo8(-128)	 ;  D.4572,
	std Y+4,r24	 ;  m_9(D)->hp, D.4572
	std Y+5,__zero_reg__	 ;  m_9(D)->flags,
	ldd r22,Y+1	 ; , m_9(D)->y
	ld r24,Y	 ; , m_9(D)->x
	call LevelRestore	 ; 
	call QueueDraw	 ; 
	rjmp .L43	 ; 
.L44:
	ldi r20,lo8(1)	 ; ,
	mov r24,r17	 ; , slot
	call Pursuit	 ; 
	mov r16,r24	 ;  direction,
	ldi r25,lo8(32)	 ; ,
	cpse r15,r25	 ;  phase,
	rjmp .L45	 ; 
	std Y+3,r16	 ;  m_9(D)->direction, direction
	ldi r24,lo8(45)	 ; ,
	ldi r25,lo8(46)	 ; ,
	call SpiReadByte0	 ; 
	ldi r25,lo8(1)	 ;  D.4580,
	cpse r24,__zero_reg__	 ;  D.4572,
	rjmp .L46	 ; 
	ldi r25,0	 ;  D.4580
.L46:
	std Y+5,r25	 ;  m_9(D)->flags, D.4580
	tst r24	 ;  D.4572
	breq .L47	 ; ,
	mov r18,r16	 ; , direction
	ldi r20,lo8(26)	 ; ,
	ldd r22,Y+1	 ; , m_9(D)->y
	ld r24,Y	 ; , m_9(D)->x
	call LevelMonster	 ; 
	call QueueDraw	 ; 
	rjmp .L47	 ; 
.L45:
	mov r20,r16	 ; , direction
	movw r22,r28	 ; , m
	mov r24,r17	 ; , slot
	call EnemyShot	 ; 
	tst r24	 ; 
	breq .L47	 ; ,
	ldi r24,lo8(40)	 ; ,
	call GameSound	 ; 
.L47:
	ldd r24,Y+4	 ;  m_9(D)->hp, m_9(D)->hp
	subi r24,lo8(-(32))	 ;  D.4578,
	andi r24,lo8(103)	 ;  D.4572,
	std Y+4,r24	 ;  m_9(D)->hp, D.4572
.L43:
	movw r22,r28	 ; , m
	mov r24,r17	 ; , slot
	call PutMotion	 ; 
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(7)	 ; 
	jmp __epilogue_restores__ + ((18 - 7) * 2)	 ; 
	.size	Teleporter, .-Teleporter
/* #APP */
	.global Teleporter
/* #NOAPP */
	.section	.progmem.data.monsters_clear,"a",@progbits
	.type	monsters_clear, @object
	.size	monsters_clear, 44
monsters_clear:
	.word	dragon_scene-256
	.word	monster_animation_phase-256
	.word	monster_stress-256
	.word	monster_active-256
	.word	monster_work-256
	.word	monster_tick+3840
	.word	player_exit-256
	.word	player_notice-256
	.word	exit_next-256
	.word	player_teleport-256
	.word	other-226
	.word	player_moves+3840
	.word	door_group-256
	.word	door_cursor-256
	.word	player_direction-256
	.word	player_attack-256
	.word	player_invulnerable-256
	.word	player_dirty-256
	.word	player_firing-256
	.word	player_pose-256
	.word	shots-20736
	.word	previous+3840
	.section	.progmem.data.monsters_clear_other,"a",@progbits
	.type	monsters_clear_other, @object
	.size	monsters_clear_other, 20
monsters_clear_other:
	.word	other-229
	.word	other-230
	.word	other+3850
	.word	other+3852
	.word	other-236
	.word	other-235
	.word	other+3848
	.word	other-237
	.word	other-233
	.word	other-232
	.section	.progmem.data.monsters_clear_new,"a",@progbits
	.type	monsters_clear_new, @object
	.size	monsters_clear_new, 8
monsters_clear_new:
	.word	player_treasure+12032
	.word	player_rank-256
	.word	player_upgrades-256
	.word	player_repellent+20224
	.section	.progmem.data.monsters_clear_idle,"a",@progbits
	.type	monsters_clear_idle, @object
	.size	monsters_clear_idle, 2
monsters_clear_idle:
	.word	other+20255
/* #APP */
	.global monsters_clear,monsters_clear_other,monsters_clear_new,monsters_clear_idle
	.global interaction_work
	.global door_cursor,door_group
/* #NOAPP */
	.section	.text.CollectGhost,"ax",@progbits
	.type	CollectGhost, @function
CollectGhost:
	ldi r26,lo8(8)	 ; ,
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 3) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 8 */
/* stack size = 11 */
.L__stack_usage = 11
	ldi r17,lo8(-1)	 ;  D.4591,
	add r17,r24	 ;  D.4591, object
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	mov r24,r17	 ; , D.4591
	call Get	 ; 
	lds r24,player_health	 ;  D.4592, player_health
	lds r25,player_health+1	 ;  D.4592, player_health
	sbiw r24,0	 ;  D.4592,
	brne .+2	 ; 
	rjmp .L55	 ; 
	lds r18,player_firing	 ;  player_firing, player_firing
	cpse r18,__zero_reg__	 ;  player_firing,
	rjmp .L55	 ; 
	lds r18,player_invulnerable	 ;  player_invulnerable, player_invulnerable
	cpse r18,__zero_reg__	 ;  player_invulnerable,
	rjmp .L57	 ; 
	lds r18,player_effects	 ;  player_effects, player_effects
	sbrc r18,5	 ;  player_effects,
	rjmp .L57	 ; 
	call GameHurtVoice	 ; 
	lds r30,player_upgrades	 ;  player_upgrades, player_upgrades
	lsr r30	 ;  D.4591
	lsr r30	 ;  D.4591
	lsr r30	 ;  D.4591
	lds r24,player_class	 ;  player_class, player_class
	or r30,r24	 ;  D.4591, player_class
	andi r30,lo8(7)	 ;  D.4591,
	ldi r31,0	 ;  D.4593
	subi r30,lo8(-(hero_ghost))	 ;  D.4594,
	sbci r31,hi8(-(hero_ghost))	 ;  D.4594,
/* #APP */
 ;  508 "../monsters.c" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	ldd r24,Y+5	 ;  D.4591, m.hp
	cpi r24,lo8(4)	 ;  D.4591,
	brlo .L58	 ; ,
	ldi r24,lo8(3)	 ;  D.4591,
.L58:
	mul r24,r30	 ;  D.4591, __result
	mov r30,r0	 ;  damage
	clr r1
	ldi r31,0	 ;  D.4592
	lds r24,player_health	 ;  D.4592, player_health
	lds r25,player_health+1	 ;  D.4592, player_health
	cp r30,r24	 ;  D.4592, D.4592
	cpc r31,r25	 ;  D.4592, D.4592
	brsh .L60	 ; ,
	sub r24,r30	 ;  D.4595, D.4592
	sbc r25,r31	 ;  D.4595, D.4592
	rjmp .L59	 ; 
.L60:
	ldi r24,0	 ;  D.4595
	ldi r25,0	 ;  D.4595
.L59:
	sts player_health+1,r25	 ;  player_health, D.4595
	sts player_health,r24	 ;  player_health, D.4595
	ldi r24,lo8(27)	 ; ,
	call GameSound	 ; 
.L57:
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	mov r24,r17	 ; , D.4591
	call Remove	 ; 
	ldi r24,lo8(1)	 ;  tmp79,
	sts interaction_work,r24	 ;  interaction_work, tmp79
.L55:
/* epilogue start */
	adiw r28,8	 ; ,
	ldi r30, lo8(3)	 ; 
	jmp __epilogue_restores__ + ((18 - 3) * 2)	 ; 
	.size	CollectGhost, .-CollectGhost
	.section	.text.InitContents,"ax",@progbits
	.type	InitContents, @function
InitContents:
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	mov r28,r24	 ;  slot, slot
	mov r29,r22	 ;  kind, kind
	mov r17,r20	 ;  seed, seed
	call ObjectX	 ; 
	mov r14,r24	 ;  D.4599,
	mov r24,r17	 ; , seed
	call Initial	 ; 
	mov r15,r24	 ;  kind,
	sbrc r29,7	 ;  kind,
	rjmp .L71	 ; 
	ldi r24,lo8(-10)	 ;  D.4599,
	add r24,r29	 ;  D.4599, kind
	cpi r24,lo8(3)	 ;  D.4599,
	brsh .L66	 ; ,
	mov r16,r29	 ;  D.4601, kind
	ldi r17,0	 ;  D.4601
	subi r16,-92	 ;  D.4602,
	sbci r17,-1	 ;  D.4602,
	movw r24,r16	 ; , D.4602
	call NesReadSlow	 ; 
	mov r15,r24	 ;  kind,
	sbrc r24,7	 ;  kind,
	rjmp .L67	 ; 
	ldi r25,0	 ;  D.4602
	subi r24,-64	 ; ,
	sbci r25,-62	 ; ,
	call SpiReadByte0	 ; 
	mov r18,r28	 ;  D.4602, slot
	ldi r19,0	 ;  D.4602
	mov r22,r24	 ; , D.4599
	movw r24,r18	 ;  D.4602, D.4602
	subi r24,-64	 ; ,
	sbci r25,-62	 ; ,
	call SpiWriteByte0	 ; 
	mov r22,r28	 ; , slot
	movw r24,r16	 ; , D.4602
	call NesWriteSlow	 ; 
	rjmp .L69	 ; 
.L66:
	ldi r24,lo8(-49)	 ;  D.4599,
	add r24,r29	 ;  D.4599, kind
	cpi r24,lo8(2)	 ;  D.4599,
	brsh .+2	 ; 
	rjmp .L72	 ; 
	ldi r24,lo8(-18)	 ;  D.4599,
	add r24,r29	 ;  D.4599, kind
	cpi r24,lo8(28)	 ;  D.4599,
	brsh .L68	 ; ,
	call Initial	 ; 
	mov r15,r24	 ;  kind,
	rjmp .L69	 ; 
.L68:
	cpse r29,__zero_reg__	 ;  kind,
	rjmp .L69	 ; 
.L67:
	mov r24,r28	 ; , slot
	call EraseObject	 ; 
	rjmp .L64	 ; 
.L71:
	mov r15,r29	 ;  kind, kind
	ldi r29,lo8(17)	 ;  kind,
.L69:
	lsr r14	 ;  x
	lsr r14	 ;  x
	mov r16,r28	 ;  D.4602, slot
	ldi r17,0	 ;  D.4602
	mov r22,r29	 ; , kind
	movw r24,r16	 ; , D.4602
	subi r24,64	 ; ,
	sbci r25,-62	 ; ,
	call SpiWriteByte0	 ; 
	mov r22,r29	 ; , kind
	movw r24,r16	 ; , D.4602
	subi r25,-4	 ; ,
	call NesWriteSlow	 ; 
	mov r22,r15	 ; , kind
	movw r24,r16	 ; , D.4602
	subi r24,-64	 ; ,
	sbci r25,-63	 ; ,
	call SpiWriteByte0	 ; 
	mov r22,r15	 ; , kind
	movw r24,r16	 ; , D.4602
	subi r24,64	 ; ,
	sbci r25,127	 ; ,
	call SpiWriteByte1	 ; 
	mov r22,r14	 ; , x
	mov r24,r28	 ; , slot
	call ObjectUnlink	 ; 
	mov r22,r14	 ; , x
	mov r24,r28	 ; , slot
	call ObjectInsert	 ; 
	ldi r18,lo8(1)	 ; ,
	mov r20,r15	 ; , kind
	mov r22,r29	 ; , kind
	mov r24,r28	 ; , slot
	call PlaceContents	 ; 
	call QueueDraw	 ; 
	ldi r24,lo8(1)	 ;  tmp80,
	sts interaction_work,r24	 ;  interaction_work, tmp80
	rjmp .L64	 ; 
.L72:
	ldi r24,lo8(100)	 ; ,
	mov r15,r24	 ;  kind,
	rjmp .L69	 ; 
.L64:
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(6)	 ; 
	jmp __epilogue_restores__ + ((18 - 6) * 2)	 ; 
	.size	InitContents, .-InitContents
	.section	.text.PortalExits,"ax",@progbits
	.type	PortalExits, @function
PortalExits:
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
	mov r28,r24	 ;  slot, slot
	call ObjectX	 ; 
	mov r15,r24	 ;  x,
	mov r24,r28	 ;  D.4604, slot
	ldi r25,0	 ;  D.4604
	subi r25,-5	 ; ,
	call NesReadSlow	 ; 
	mov r14,r24	 ;  y,
	ldi r16,0	 ;  d
	ldi r17,0	 ;  mask
.L86:
	mov r18,r16	 ;  D.4608, d
	ldi r19,0	 ;  D.4608
	movw r30,r18	 ;  D.4609, D.4608
	subi r30,lo8(-(dx))	 ;  D.4609,
	sbci r31,hi8(-(dx))	 ;  D.4609,
/* #APP */
 ;  6 "../teleport.inc" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	mov r24,r15	 ;  D.4610, x
	ldi r25,lo8(8)	 ; ,
	mul r30,r25	 ;  __result,
	add r24,r0	 ;  D.4610
	clr __zero_reg__
	mov r28,r24	 ;  xx, D.4610
	andi r28,lo8(-4)	 ;  xx,
	movw r30,r18	 ;  D.4609, D.4608
	subi r30,lo8(-(dy))	 ;  D.4609,
	sbci r31,hi8(-(dy))	 ;  D.4609,
/* #APP */
 ;  7 "../teleport.inc" 1
	lpm r18, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	mov r24,r14	 ;  D.4610, y
	ldi r25,lo8(8)	 ; ,
	mul r18,r25	 ;  __result,
	add r24,r0	 ;  D.4610
	clr __zero_reg__
	andi r24,lo8(-4)	 ;  D.4610,
	mov r13,r24	 ;  yy, D.4610
	mov r22,r24	 ;  D.4605, yy
	lsr r22	 ;  D.4605
	lsr r22	 ;  D.4605
	mov r24,r28	 ; , xx
	lsr r24	 ; 
	lsr r24	 ; 
	call TerrainAt	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L74	 ; 
	mov r24,r28	 ;  D.4607, xx
	ldi r25,0	 ;  D.4607
	adiw r24,4	 ;  D.4607,
	ldi r18,3	 ; ,
	1:
	lsr r25	 ;  D.4607
	ror r24	 ;  D.4607
	dec r18	 ; 
	brne 1b
	inc r25	 ; 
.L94:
	call NesReadSlow	 ; 
	sbrc r24,7	 ;  o,
	rjmp .L85	 ; 
	mov r28,r24	 ;  D.4604, o
	ldi r29,0	 ;  D.4604
	movw r24,r28	 ; , D.4604
	subi r25,-5	 ; ,
	call NesReadSlow	 ; 
	andi r24,lo8(-4)	 ;  D.4605,
	ldi r25,0	 ;  D.4604
	mov r18,r13	 ;  D.4604, yy
	ldi r19,0	 ;  D.4604
	cp r24,r18	 ;  D.4604, D.4604
	cpc r25,r19	 ;  D.4604, D.4604
	breq .L76	 ; ,
	movw r24,r28	 ; , D.4604
	subi r24,-128	 ; ,
	sbci r25,-4	 ; ,
	rjmp .L94	 ; 
.L76:
	movw r24,r28	 ; , D.4604
	subi r25,-4	 ; ,
	call NesReadSlow	 ; 
	ldi r25,lo8(-13)	 ;  D.4605,
	add r25,r24	 ;  D.4605, kind
	cpi r25,lo8(2)	 ;  D.4605,
	brlo .L77	 ; ,
	cpi r24,lo8(47)	 ;  kind,
	brne .L78	 ; ,
.L77:
	lds r24,player_keys	 ;  player_keys, player_keys
	tst r24	 ;  player_keys
	breq .L74	 ; ,
	rjmp .L85	 ; 
.L78:
	ldi r25,lo8(-51)	 ;  D.4605,
	add r25,r24	 ;  D.4605, kind
	cpi r25,lo8(3)	 ;  D.4605,
	brsh .L81	 ; ,
	lds r18,player_keys	 ;  player_keys, player_keys
	lds r24,player_bombs	 ;  player_bombs, player_bombs
	ldi r25,0	 ;  D.4604
	add r24,r18	 ;  D.4604, player_keys
	adc r25,__zero_reg__	 ;  D.4604
	sbiw r24,16	 ;  D.4604,
	brge .L74	 ; ,
	rjmp .L85	 ; 
.L81:
	cpi r24,lo8(2)	 ;  kind,
	breq .L74	 ; ,
	ldi r25,lo8(-4)	 ;  D.4605,
	add r25,r24	 ;  D.4605, kind
	cpi r25,lo8(6)	 ;  D.4605,
	brlo .L74	 ; ,
	subi r24,lo8(-(-76))	 ;  D.4605,
	cpi r24,lo8(2)	 ;  D.4605,
	brlo .L74	 ; ,
.L85:
	mov r24,r16	 ; , d
	call GameBit	 ; 
	or r17,r24	 ;  mask,
.L74:
	subi r16,lo8(-(1))	 ;  d,
	cpi r16,lo8(8)	 ;  d,
	breq .+2	 ; 
	rjmp .L86	 ; 
	mov r24,r17	 ; , mask
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(7)	 ; 
	jmp __epilogue_restores__ + ((18 - 7) * 2)	 ; 
	.size	PortalExits, .-PortalExits
	.section	.text.PortalTarget,"ax",@progbits
	.type	PortalTarget, @function
PortalTarget:
	ldi r26,0	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 11) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 11 */
.L__stack_usage = 11
	mov r29,r24	 ;  source, source
	sts s240_cache+581,r24	 ;  MEM[(u8 *)&s240_cache + 581B], source
	call ObjectX	 ; 
	mov r12,r24	 ;  sx,
	mov r24,r29	 ;  D.4617, source
	ldi r25,0	 ;  D.4617
	subi r25,-5	 ; ,
	call NesReadSlow	 ; 
	mov r11,r24	 ;  sy,
	lds r28,s240_cache+569	 ;  source, MEM[(u8 *)&s240_cache + 569B]
	mov r14,r29	 ;  source, source
	ldi r24,lo8(-128)	 ; ,
	mov r9,r24	 ;  last,
	clr r10	 ;  last
	dec r10	 ;  last
.L96:
	sbrc r28,7	 ;  source,
	rjmp .L118	 ; 
	sts s240_cache+579,r28	 ;  MEM[(u8 *)&s240_cache + 579B], source
	mov r24,r28	 ; , source
	call ObjectX	 ; 
	mov r13,r24	 ;  x,
	mov r16,r28	 ;  D.4617, source
	ldi r17,0	 ;  D.4617
	movw r24,r16	 ; , D.4617
	subi r25,-5	 ; ,
	call NesReadSlow	 ; 
	mov r15,r24	 ;  y,
	lds r24,s240_cache+608	 ;  D.4616, MEM[(u8 *)&s240_cache + 608B]
	ldi r25,lo8(-8)	 ;  tmp94,
	mov r18,r25	 ;  D.4615, tmp94
	sub r18,r24	 ;  D.4615, D.4616
	lds r25,s240_cache+561	 ;  D.4616, MEM[(u8 *)&s240_cache + 561B]
	mov r24,r15	 ;  ry, y
	sub r24,r25	 ;  ry, D.4616
	cp r15,r25	 ;  y, D.4616
	brsh .L97	 ; ,
	subi r24,lo8(-(-16))	 ;  ry,
.L97:
	mov r25,r18	 ;  D.4616, D.4615
	add r25,r13	 ;  D.4616, x
	cpi r25,lo8(109)	 ;  D.4616,
	brsh .L98	 ; ,
	subi r24,lo8(-(-10))	 ;  D.4616,
	cpi r24,lo8(96)	 ;  D.4616,
	brsh .L98	 ; ,
	cp r28,r29	 ;  source, source
	breq .L98	 ; ,
	mov r24,r28	 ; , source
	call PortalExits	 ; 
	tst r24	 ; 
	breq .L98	 ; ,
	mov r24,r12	 ;  ax, sx
	sub r24,r13	 ;  ax, x
	cp r12,r13	 ;  sx, x
	brlo .L99	 ; ,
	mov r13,r24	 ;  ax, ax
	rjmp .L100	 ; 
.L99:
	sub r13,r12	 ;  ax, sx
.L100:
	mov r25,r11	 ;  D.4616, sy
	sub r25,r15	 ;  D.4616, y
	cp r11,r15	 ;  sy, y
	brlo .L101	 ; ,
	mov r18,r25	 ;  ay, D.4616
	rjmp .L102	 ; 
.L101:
	mov r18,r15	 ;  ay, y
	sub r18,r11	 ;  ay, sy
.L102:
	add r18,r13	 ;  last, ax
	andi r24,lo8(-128)	 ;  nx,
	sbrc r25,7	 ;  D.4616,
	rjmp .L103	 ; 
	cpse r24,__zero_reg__	 ;  nx,
	rjmp .L107	 ; 
	cp r18,r13	 ;  last, ax
	brlo .L110	 ; ,
	rjmp .L107	 ; 
.L103:
	tst r24	 ;  nx
	breq .L110	 ; ,
	cp r18,r13	 ;  last, ax
	brsh .L110	 ; ,
.L107:
	ldi r25,lo8(-128)	 ;  last,
	rjmp .L104	 ; 
.L110:
	mov r25,r18	 ;  last, last
.L104:
	cp r10,r18	 ;  last, last
	brlo .L98	 ; ,
	cpse r10,r18	 ;  last, last
	rjmp .L111	 ; 
	mov r24,r9	 ;  D.4616, last
	eor r24,r25	 ;  D.4616, last
	sbrc r24,7	 ;  D.4616,
	rjmp .L105	 ; 
	lds r24,game_frame	 ;  game_frame, game_frame
	sbrs r24,0	 ;  game_frame,
	rjmp .L113	 ; 
	rjmp .L98	 ; 
.L105:
	sbrs r25,7	 ;  last,
	rjmp .L113	 ; 
	rjmp .L98	 ; 
.L111:
	mov r9,r25	 ;  last, last
	mov r10,r18	 ;  last, last
	rjmp .L117	 ; 
.L113:
	mov r9,r25	 ;  last, last
.L117:
	mov r14,r28	 ;  source, source
.L98:
	movw r24,r16	 ; , D.4617
	subi r24,64	 ; ,
	sbci r25,127	 ; ,
	call SpiReadByte1	 ; 
	mov r28,r24	 ;  source,
	rjmp .L96	 ; 
.L118:
	sts s240_cache+599,r10	 ;  MEM[(u8 *)&s240_cache + 599B], last
	mov r24,r14	 ; , source
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(11)	 ; 
	jmp __epilogue_restores__ + ((18 - 11) * 2)	 ; 
	.size	PortalTarget, .-PortalTarget
	.section	.text.TeleportTick,"ax",@progbits
	.type	TeleportTick, @function
TeleportTick:
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	mov r29,r24	 ;  buttons, buttons
	mov r15,r22	 ;  who, who
	lds r28,player_teleport	 ;  D.4621, player_teleport
	cpse r28,__zero_reg__	 ;  D.4621,
	rjmp .L120	 ; 
	lds r24,player_attack	 ;  player_attack, player_attack
	sbrc r24,7	 ;  player_attack,
	rjmp .L121	 ; 
	lds r22,player_py	 ;  player_py, player_py
	lds r23,player_py+1	 ;  player_py, player_py
	lsr r23	 ;  D.4624
	ror r22	 ;  D.4624
	subi r22,lo8(-(4))	 ;  D.4622,
	lds r24,player_px	 ;  player_px, player_px
	lds r25,player_px+1	 ;  player_px, player_px
	lsr r25	 ;  D.4624
	ror r24	 ;  D.4624
	ldi r20,0	 ; 
	subi r24,lo8(-(4))	 ; ,
	call ContactAt	 ; 
	mov r17,r24	 ;  object,
	tst r24	 ;  object
	brne .+2	 ; 
	rjmp .L121	 ; 
	ldi r25,0	 ;  D.4625
	subi r24,1	 ; ,
	sbci r25,-4	 ; ,
	call NesReadSlow	 ; 
	cpi r24,lo8(62)	 ; ,
	breq .+2	 ; 
	rjmp .L121	 ; 
	ldi r24,lo8(-1)	 ; ,
	add r24,r17	 ; , object
	call PortalTarget	 ; 
	subi r24,lo8(-(1))	 ;  D.4622,
	sts player_teleport,r24	 ;  player_teleport, D.4622
	ldi r24,lo8(60)	 ;  tmp134,
	sts player_attack,r24	 ;  player_attack, tmp134
	ldi r24,lo8(35)	 ; ,
	call GameSound	 ; 
.L120:
	sts player_firing,__zero_reg__	 ;  player_firing,
	lds r25,player_attack	 ;  D.4622, player_attack
	lds r24,player_teleport	 ;  D.4622, player_teleport
	tst r25	 ;  D.4622
	breq .L122	 ; ,
	cpi r24,lo8(-1)	 ;  D.4622,
	breq .L131	 ; ,
	ldi r24,lo8(2)	 ;  step,
	rjmp .L123	 ; 
.L131:
	ldi r24,lo8(1)	 ;  step,
.L123:
	cp r24,r25	 ;  step, D.4622
	brsh .L132	 ; ,
	sub r25,r24	 ;  D.4621, step
	rjmp .L124	 ; 
.L132:
	ldi r25,0	 ;  D.4621
.L124:
	sts player_attack,r25	 ;  player_attack, D.4621
	rjmp .L136	 ; 
.L122:
	cpi r24,lo8(-1)	 ;  D.4622,
	brne .+2	 ; 
	rjmp .L125	 ; 
	ldi r17,lo8(-1)	 ;  slot,
	add r17,r24	 ;  slot, D.4622
	mov r24,r17	 ; , slot
	call PortalExits	 ; 
	mov r14,r24	 ;  mask,
	bst r29,7	 ;  buttons,
	clr r24	 ;  D.4626
	bld r24,0	 ;  D.4626
	bst r29,6	 ;  buttons,
	clr r25	 ;  D.4626
	bld r25,0	 ;  D.4626
	sub r24,r25	 ;  x, D.4626
	bst r29,5	 ;  buttons,
	clr r22	 ;  D.4626
	bld r22,0	 ;  D.4626
	swap r29	 ;  D.4626
	andi r29,1	 ;  D.4626
	sub r22,r29	 ;  y, D.4626
	cpse r24,__zero_reg__	 ;  x,
	rjmp .L126	 ; 
	breq .L127	 ; ,
.L126:
	call Facing	 ; 
	mov r16,r24	 ;  preferred,
	rjmp .L128	 ; 
.L127:
	lds r16,game_frame	 ;  preferred, game_frame
.L128:
	ldi r29,0	 ;  i
.L130:
	mov r30,r29	 ;  D.4628, i
	ldi r31,0	 ;  D.4628
	subi r30,lo8(-(order.3058))	 ;  D.4629,
	sbci r31,hi8(-(order.3058))	 ;  D.4629,
/* #APP */
 ;  63 "../teleport.inc" 1
	lpm r28, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	add r28,r16	 ;  D.4627, preferred
	andi r28,lo8(7)	 ;  direction,
	mov r24,r28	 ; , direction
	call GameBit	 ; 
	and r24,r14	 ;  D.4622, mask
	brne .L129	 ; ,
	subi r29,lo8(-(1))	 ;  i,
	cpi r29,lo8(8)	 ;  i,
	brne .L130	 ; ,
.L129:
	mov r24,r17	 ; , slot
	call ObjectX	 ; 
	ldi r29,0	 ;  D.4628
	movw r30,r28	 ;  D.4629, D.4628
	subi r30,lo8(-(dx))	 ;  D.4629,
	sbci r31,hi8(-(dx))	 ;  D.4629,
/* #APP */
 ;  64 "../teleport.inc" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	ldi r25,lo8(8)	 ; ,
	mul r30,r25	 ;  __result,
	add r24,r0	 ;  D.4622
	clr __zero_reg__
	ldi r25,0	 ;  D.4622
	lsl r24	 ;  D.4624
	rol r25	 ;  D.4624
	sts player_px+1,r25	 ;  player_px, D.4624
	sts player_px,r24	 ;  player_px, D.4624
	mov r24,r17	 ;  D.4625, slot
	ldi r25,0	 ;  D.4625
	subi r25,-5	 ; ,
	call NesReadSlow	 ; 
	movw r30,r28	 ;  D.4629, D.4628
	subi r30,lo8(-(dy))	 ;  D.4629,
	sbci r31,hi8(-(dy))	 ;  D.4629,
/* #APP */
 ;  65 "../teleport.inc" 1
	lpm r28, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	ldi r25,lo8(8)	 ; ,
	mul r28,r25	 ;  __result,
	add r24,r0	 ;  D.4622
	clr __zero_reg__
	ldi r25,0	 ;  D.4622
	lsl r24	 ;  D.4624
	rol r25	 ;  D.4624
	sts player_py+1,r25	 ;  player_py, D.4624
	sts player_py,r24	 ;  player_py, D.4624
	lds r18,player_px	 ;  player_px, player_px
	lds r19,player_px+1	 ;  player_px, player_px
	ldi r20,3	 ; ,
	1:
	lsr r19	 ;  D.4624
	ror r18	 ;  D.4624
	dec r20	 ; 
	brne 1b
	sts player_x,r18	 ;  player_x, D.4624
	ldi r21,3	 ; ,
	1:
	lsr r25	 ;  D.4624
	ror r24	 ;  D.4624
	dec r21	 ; 
	brne 1b
	sts player_y,r24	 ;  player_y, D.4624
	mov r24,r15	 ; , who
	call PlayerRelink	 ; 
	ldi r24,lo8(-1)	 ;  tmp164,
	sts player_teleport,r24	 ;  player_teleport, tmp164
	ldi r24,lo8(59)	 ;  tmp165,
	sts player_attack,r24	 ;  player_attack, tmp165
	rjmp .L136	 ; 
.L125:
	sts player_teleport,__zero_reg__	 ;  player_teleport,
.L136:
	ldi r28,lo8(1)	 ;  D.4621,
.L121:
	mov r24,r28	 ; , D.4621
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(6)	 ; 
	jmp __epilogue_restores__ + ((18 - 6) * 2)	 ; 
	.size	TeleportTick, .-TeleportTick
/* #APP */
	.global hero_diagonal
/* #NOAPP */
	.section	.text.Reveal,"ax",@progbits
.global	Reveal
	.type	Reveal, @function
Reveal:
	ldi r26,0	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 15) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 15 */
.L__stack_usage = 15
	mov r10,r24	 ;  object, object
	mov r13,r22	 ;  amount, amount
	clr r15	 ;  slot
	dec r15	 ;  slot
	add r15,r24	 ;  slot, object
	mov r16,r15	 ;  D.4634, slot
	ldi r17,0	 ;  D.4634
	movw r24,r16	 ; , D.4634
	subi r24,64	 ; ,
	sbci r25,-62	 ; ,
	call SpiReadByte0	 ; 
	mov r14,r24	 ;  kind,
	ldi r24,lo8(-4)	 ;  D.4635,
	add r24,r14	 ;  D.4635, kind
	cpi r24,lo8(2)	 ;  D.4635,
	brlo .+2	 ; 
	rjmp .L137	 ; 
	movw r28,r16	 ;  D.4634, D.4634
	subi r28,-64	 ;  D.4634,
	sbci r29,-63	 ;  D.4634,
	movw r24,r28	 ; , D.4634
	call SpiReadByte0	 ; 
	mov r11,r24	 ;  state,
	ldi r24,lo8(4)	 ; ,
	cpse r14,r24	 ;  kind,
	rjmp .L139	 ; 
	lds r24,exit_next	 ;  D.4635, exit_next
	cpse r10,r24	 ;  object, D.4635
	rjmp .L140	 ; 
	mov r24,r15	 ; , slot
	call EraseObject	 ; 
	lds r24,s240_cache+574	 ;  MEM[(u8 *)&s240_cache + 574B], MEM[(u8 *)&s240_cache + 574B]
	subi r24,lo8(-(-1))	 ;  D.4636,
	andi r24,lo8(15)	 ;  D.4635,
	sts s240_cache+574,r24	 ;  MEM[(u8 *)&s240_cache + 574B], D.4635
	tst r11	 ;  state
	brne .+2	 ; 
	rjmp .L137	 ; 
	dec r11	 ;  child
	mov r24,r11	 ;  D.4637, child
	ldi r25,0	 ;  D.4637
	subi r25,-4	 ; ,
	call NesReadSlow	 ; 
	tst r24	 ;  contents
	brne .+2	 ; 
	rjmp .L137	 ; 
	ldi r18,0	 ; 
	ldi r20,0	 ; 
	mov r22,r24	 ; , contents
	mov r24,r11	 ; , child
	call PlaceContents	 ; 
	rjmp .L137	 ; 
.L140:
	lds r9,s240_cache+565	 ;  child, MEM[(u8 *)&s240_cache + 565B]
	sbrc r9,7	 ;  child,
	rjmp .L137	 ; 
	cpse r24,__zero_reg__	 ;  D.4635,
	rjmp .L137	 ; 
	mov r24,r15	 ; , slot
	call ObjectX	 ; 
	mov r7,r24	 ;  x,
	movw r24,r16	 ; , D.4634
	subi r25,-5	 ; ,
	call NesReadSlow	 ; 
	mov r8,r24	 ;  y,
	mov r6,r24	 ;  D.4635, y
	lsr r6	 ;  D.4635
	lsr r6	 ;  D.4635
	mov r5,r7	 ;  D.4635, x
	lsr r5	 ;  D.4635
	lsr r5	 ;  D.4635
	tst r11	 ;  state
	breq .L141	 ; ,
	mov r14,r9	 ;  D.4637, child
	mov r15,__zero_reg__	 ;  D.4637
	movw r12,r14	 ;  D.4634, D.4637
	ldi r24,-128	 ; ,
	sub r12,r24	 ;  D.4634,
	ldi r24,-4	 ; ,
	sbc r13,r24	 ;  D.4634,
	movw r24,r12	 ; , D.4634
	call NesReadSlow	 ; 
	sts s240_cache+565,r24	 ;  MEM[(u8 *)&s240_cache + 565B],
	ldi r22,lo8(-128)	 ; ,
	movw r24,r12	 ; , D.4634
	call NesWriteSlow	 ; 
	mov r22,r7	 ; , x
	movw r24,r14	 ; , D.4637
	subi r24,64	 ; ,
	sbci r25,-128	 ; ,
	call SpiWriteByte1	 ; 
	mov r22,r8	 ; , y
	movw r24,r14	 ; , D.4637
	subi r25,-5	 ; ,
	call NesWriteSlow	 ; 
	mov r20,r9	 ; , child
	mov r22,r11	 ; , state
	mov r24,r9	 ; , child
	call InitContents	 ; 
	movw r24,r14	 ; , D.4637
	subi r25,-4	 ; ,
	call NesReadSlow	 ; 
	tst r24	 ; 
	breq .L149	 ; ,
	clr r13	 ;  saved
	inc r13	 ;  saved
	add r13,r9	 ;  saved, child
	rjmp .L142	 ; 
.L141:
	ldi r20,0	 ; 
	mov r22,r6	 ; , D.4635
	mov r24,r5	 ; , D.4635
	call LevelObject	 ; 
	call QueueDraw	 ; 
.L149:
	mov r13,__zero_reg__	 ;  saved
.L142:
	mov r11,__zero_reg__	 ;  r
.L143:
	mov r12,__zero_reg__	 ;  c
.L144:
	mov r14,r11	 ;  D.4637, r
	mov r15,__zero_reg__	 ;  D.4637
	add r14,r6	 ;  D.4637, D.4635
	adc r15,__zero_reg__	 ;  D.4637
	movw r18,r14	 ;  D.4634, D.4637
	ldi r24,6	 ; ,
	1:
	lsl r18	 ;  D.4634
	rol r19	 ;  D.4634
	dec r24	 ; 
	brne 1b
	mov r14,r12	 ;  D.4637, c
	mov r15,__zero_reg__	 ;  D.4637
	add r14,r5	 ;  D.4637, D.4635
	adc r15,__zero_reg__	 ;  D.4637
	movw r24,r14	 ;  D.4634, D.4637
	andi r24,63	 ;  D.4634,
	clr r25	 ;  D.4634
	movw r14,r18	 ;  cell, D.4634
	add r14,r24	 ;  cell, D.4634
	adc r15,r25	 ;  cell, D.4634
	ldi r22,lo8(1)	 ; ,
	movw r24,r14	 ; , cell
	subi r24,-64	 ; ,
	sbci r25,-90	 ; ,
	call SpiWriteByte1	 ; 
	mov r22,r10	 ; , object
	movw r24,r14	 ; , cell
	subi r24,-64	 ; ,
	sbci r25,-47	 ; ,
	call SpiWriteByte0	 ; 
	inc r12	 ;  c
	ldi r24,lo8(2)	 ; ,
	cpse r12,r24	 ;  c,
	rjmp .L144	 ; 
	inc r11	 ;  r
	cpse r11,r24	 ;  r,
	rjmp .L143	 ; 
	mov r22,r13	 ; , saved
	movw r24,r28	 ; , D.4634
	call SpiWriteByte0	 ; 
	ldi r22,lo8(-128)	 ; ,
	movw r24,r16	 ; , D.4634
	subi r24,64	 ; ,
	sbci r25,127	 ; ,
	call SpiWriteByte1	 ; 
	sts exit_next,r10	 ;  exit_next, object
	rjmp .L156	 ; 
.L139:
	cp r13,r11	 ;  amount, state
	brlo .L146	 ; ,
	lds r24,exit_next	 ;  exit_next, exit_next
	cp r10,r24	 ;  object, exit_next
	breq .L147	 ; ,
	sts exit_next,r10	 ;  exit_next, object
	rjmp .L137	 ; 
.L146:
	mov r22,r11	 ;  state, state
	sub r22,r13	 ;  state, amount
	movw r24,r28	 ; , D.4634
	call SpiWriteByte0	 ; 
.L156:
	ldi r24,lo8(1)	 ;  tmp140,
	sts interaction_work,r24	 ;  interaction_work, tmp140
	rjmp .L148	 ; 
.L147:
	mov r24,r15	 ; , slot
	call EraseObject	 ; 
.L148:
	ldi r24,lo8(27)	 ; ,
	call GameSound	 ; 
.L137:
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(15)	 ; 
	jmp __epilogue_restores__ + ((18 - 15) * 2)	 ; 
	.size	Reveal, .-Reveal
	.section	.text.Ricochet,"ax",@progbits
	.type	Ricochet, @function
Ricochet:
	ldi r26,0	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 11) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 11 */
.L__stack_usage = 11
	movw r28,r24	 ;  s, s
	mov r12,r20	 ;  x, x
	mov r10,r18	 ;  y, y
	ldi r17,lo8(29)	 ;  D.4654,
	add r17,r22	 ;  D.4654, shot
	mov r24,r17	 ; , D.4654
	call LobRead	 ; 
	ldi r22,lo8(1)	 ;  count,
	add r22,r24	 ;  count,
	cpi r22,lo8(4)	 ;  count,
	brlo .L158	 ; ,
	ldi r22,0	 ; 
	mov r24,r17	 ; , D.4654
	call LobWrite	 ; 
	rjmp .L172	 ; 
.L158:
	mov r24,r17	 ; , D.4654
	call LobWrite	 ; 
	ld r24,Y	 ;  s_23(D)->x, s_23(D)->x
	ldd r25,Y+1	 ;  s_23(D)->x, s_23(D)->x
	adiw r24,2	 ;  D.4655,
	lsr r25	 ;  D.4655
	ror r24	 ;  D.4655
	mov r18,r24	 ;  rx,
	sub r18,r12	 ;  rx, x
	ldd r24,Y+2	 ;  s_23(D)->y, s_23(D)->y
	ldd r25,Y+3	 ;  s_23(D)->y, s_23(D)->y
	adiw r24,2	 ;  D.4655,
	lsr r25	 ;  D.4655
	ror r24	 ;  D.4655
	sub r24,r10	 ;  ry, y
	cpi r18,lo8(3)	 ;  rx,
	brlo .L173	 ; ,
	cpi r18,lo8(6)	 ;  rx,
	brlo .L174	 ; ,
	ldi r25,lo8(6)	 ;  D.4651,
	rjmp .L160	 ; 
.L173:
	ldi r25,0	 ;  D.4651
	rjmp .L160	 ; 
.L174:
	ldi r25,lo8(3)	 ;  D.4651,
.L160:
	cpi r24,lo8(3)	 ;  ry,
	brlo .L175	 ; ,
	cpi r24,lo8(6)	 ;  ry,
	brlo .L176	 ; ,
	ldi r24,lo8(2)	 ;  D.4651,
	rjmp .L161	 ; 
.L175:
	ldi r24,0	 ;  D.4651
	rjmp .L161	 ; 
.L176:
	ldi r24,lo8(1)	 ;  D.4651,
.L161:
	add r24,r25	 ;  sector, D.4651
	ldi r25,0	 ;  D.4655
	subi r24,-50	 ; ,
	sbci r25,46	 ; ,
	call SpiReadByte1	 ; 
	mov r17,r24	 ;  side,
	cpi r24,lo8(8)	 ;  side,
	brne .+2	 ; 
	rjmp .L172	 ; 
	sbrs r24,0	 ;  side,
	rjmp .L163	 ; 
	ldi r16,0	 ;  n
	mov r13,__zero_reg__	 ;  mask
.L170:
	mov r14,r16	 ;  n, n
	mov r15,__zero_reg__	 ;  n
	lsl r14	 ;  D.4656
	rol r15	 ;  D.4656
	mov r24,r17	 ;  D.4654, side
	lsr r24	 ;  D.4654
	ldi r18,lo8(8)	 ; ,
	mul r24,r18	 ;  D.4654,
	add r14,r0	 ;  D.4655
	adc r15,r1	 ;  D.4655
	clr __zero_reg__
	movw r24,r14	 ; , D.4655
	subi r24,-59	 ; ,
	sbci r25,46	 ; ,
	call SpiReadByte1	 ; 
	mov r11,r24	 ;  D.4654,
	movw r24,r14	 ; , D.4655
	subi r24,-60	 ; ,
	sbci r25,46	 ; ,
	call SpiReadByte1	 ; 
	mov r18,r13	 ;  D.4656, mask
	ldi r19,0	 ;  D.4656
	movw r14,r18	 ;  D.4656, D.4656
	lsl r14	 ;  D.4656
	rol r15	 ;  D.4656
	ldi r25,lo8(-1)	 ; ,
	cp r11,r25	 ;  D.4654,
	breq .L177	 ; ,
	mov r9,r10	 ;  D.4654, y
	add r9,r24	 ;  D.4654, D.4654
	mov r13,r12	 ;  D.4654, x
	add r13,r11	 ;  D.4654, D.4654
	ldi r20,0	 ; 
	mov r22,r9	 ; , D.4654
	mov r24,r13	 ; , D.4654
	call ContactAt	 ; 
	tst r24	 ;  object
	breq .L165	 ; ,
	ldi r25,0	 ;  D.4656
	subi r24,1	 ; ,
	sbci r25,-4	 ; ,
	call NesReadSlow	 ; 
	cpi r24,lo8(76)	 ;  kind,
	brsh .L188	 ; ,
	rjmp .L166	 ; 
.L165:
	mov r22,r9	 ;  D.4654, D.4654
	lsr r22	 ;  D.4654
	lsr r22	 ;  D.4654
	mov r24,r13	 ; , D.4654
	lsr r24	 ; 
	lsr r24	 ; 
	call TerrainAt	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L178	 ; 
.L166:
	mov r30,r24	 ;  D.4654, kind
	lsr r30	 ;  D.4654
	lsr r30	 ;  D.4654
	lsr r30	 ;  D.4654
	ldi r31,0	 ;  D.4657
	subi r30,lo8(-(solid.3129))	 ;  D.4658,
	sbci r31,hi8(-(solid.3129))	 ;  D.4658,
/* #APP */
 ;  5 "../ricochet.inc" 1
	lpm r13, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	andi r24,lo8(7)	 ; ,
	call GameBit	 ; 
	and r24,r13	 ;  D.4654, __result
	ldi r18,lo8(1)	 ;  D.4653,
	brne .L164	 ; ,
.L188:
	ldi r18,0	 ;  D.4653
	rjmp .L164	 ; 
.L177:
	ldi r18,lo8(1)	 ;  D.4652,
.L164:
	mov r13,r18	 ;  mask, D.4652
	or r13,r14	 ;  mask, D.4656
	subi r16,lo8(-(1))	 ;  n,
	cpi r16,lo8(4)	 ;  n,
	breq .+2	 ; 
	rjmp .L170	 ; 
	mov r24,r13	 ;  D.4655, mask
	ldi r25,0	 ;  D.4655
	subi r24,-91	 ; ,
	sbci r25,46	 ; ,
	call SpiReadByte1	 ; 
	mov r17,r24	 ;  side,
	cpi r24,lo8(8)	 ;  side,
	breq .L172	 ; ,
.L163:
	ldd r24,Y+4	 ;  D.4654, s_23(D)->direction
	ldi r18,lo8(8)	 ; ,
	mul r24,r18	 ;  D.4654,
	movw r24,r0	 ;  D.4656
	clr __zero_reg__
	subi r24,-107	 ;  D.4655,
	sbci r25,46	 ;  D.4655,
	add r24,r17	 ; , side
	adc r25,__zero_reg__	 ; 
	call SpiReadByte1	 ; 
	cpi r24,lo8(8)	 ;  side,
	brne .L171	 ; ,
.L172:
	std Y+5,__zero_reg__	 ;  s_23(D)->life,
	rjmp .L157	 ; 
.L171:
	std Y+4,r24	 ;  s_23(D)->direction, side
	rjmp .L157	 ; 
.L178:
	ldi r24,lo8(2)	 ;  kind,
	rjmp .L166	 ; 
.L157:
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(11)	 ; 
	jmp __epilogue_restores__ + ((18 - 11) * 2)	 ; 
	.size	Ricochet, .-Ricochet
/* #APP */
	.global PlayerObstruction, DiagonalTarget, Walkover, BumpMonster, BumpObject, interaction_work, player_attack
	.global Facing,hero_speed,hero_diagonal
	.global PlayerDeath,TeleportTick,collect_fraction,bomb_cursor,bomb_class,dead_players
	.global health_clock,arrival_health_due,player_dirty
/* #NOAPP */
	.section	.text.MonstersTick,"ax",@progbits
.global	MonstersTick
	.type	MonstersTick, @function
MonstersTick:
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	movw r28,r24	 ; ,
	lds r24,dragon_scene	 ;  D.4667, dragon_scene
	tst r24	 ;  D.4667
	breq .L190	 ; ,
	call DragonDefeatTick	 ; 
	rjmp .L189	 ; 
.L190:
	lds r24,player_enabled	 ;  D.4667, player_enabled
	lds r18,monster_paused	 ;  D.4667, monster_paused
	tst r24	 ;  D.4667
	breq .L192	 ; ,
	lds r24,player_health	 ;  D.4668, player_health
	lds r25,player_health+1	 ;  D.4668, player_health
	or r24,r25	 ;  D.4668
	breq .L193	 ; ,
	sbrs r28,3	 ;  buttons,
	rjmp .L193	 ; 
	lds r24,previous	 ;  D.4668, previous
	sbrc r24,3	 ;  D.4668,
	rjmp .L193	 ; 
	cpi r18,lo8(1)	 ;  D.4667,
	brne .L194	 ; ,
	lds r24,player_attack	 ;  D.4667, player_attack
	sbrc r24,7	 ;  D.4667,
	sts player_attack,__zero_reg__	 ;  player_attack,
.L195:
	call PlayerSwap	 ; 
	lds r24,player_attack	 ;  D.4667, player_attack
	sbrc r24,7	 ;  D.4667,
	sts player_attack,__zero_reg__	 ;  player_attack,
.L196:
	call PlayerSwap	 ; 
.L194:
	lds r25,monster_paused	 ;  D.4667, monster_paused
	ldi r24,lo8(1)	 ;  D.4669,
	tst r25	 ;  D.4667
	breq .L198	 ; ,
	rjmp .L295	 ; 
.L192:
	sbrs r28,0	 ;  buttons,
	rjmp .L193	 ; 
	lds r24,previous	 ;  D.4668, previous
	sbrc r24,0	 ;  D.4668,
	rjmp .L193	 ; 
	ldi r24,lo8(1)	 ;  D.4669,
	cpse r18,__zero_reg__	 ;  D.4667
.L295:
	ldi r24,0	 ;  D.4669
.L198:
	sts monster_paused,r24	 ;  monster_paused, D.4669
.L193:
	sts previous,r28	 ;  previous, buttons
	sts previous+1,r29	 ;  previous, buttons
	sts monster_work,__zero_reg__	 ;  monster_work,
	lds r24,monster_paused	 ;  D.4667, monster_paused
	cpse r24,__zero_reg__	 ;  D.4667,
	rjmp .L189	 ; 
	ldi r24,lo8(2)	 ; ,
	call NesCache	 ; 
	lds r24,monster_tick	 ;  D.4668, monster_tick
	lds r25,monster_tick+1	 ;  D.4668, monster_tick
	adiw r24,1	 ;  D.4668,
	sts monster_tick+1,r25	 ;  monster_tick, D.4668
	sts monster_tick,r24	 ;  monster_tick, D.4668
	sts interaction_work,__zero_reg__	 ;  interaction_work,
	lds r18,player_transition	 ;  D.4666, player_transition
	tst r18	 ;  D.4666
	breq .L199	 ; ,
	cpi r18,lo8(3)	 ;  D.4666,
	brsh .L200	 ; ,
	ldi r24,lo8(1)	 ;  tmp135,
	sts player_transition,r24	 ;  player_transition, tmp135
	lds r24,exit_next	 ;  D.4667, exit_next
	sts gauntlet_level_request,r24	 ;  gauntlet_level_request, D.4667
	rjmp .L201	 ; 
.L200:
	subi r18,lo8(-(-2))	 ;  D.4667,
	sts player_transition,r18	 ;  player_transition, D.4667
.L201:
	lds r28,player_exit	 ;  D.4667, player_exit
	cpse r28,__zero_reg__	 ;  D.4667,
	rjmp .L202	 ; 
	call PlayerSwap	 ; 
.L202:
	lds r24,player_transition	 ;  D.4667, player_transition
	ldi r25,0	 ;  D.4671
	sbiw r24,1	 ;  D.4671,
	asr r25	 ;  D.4671
	ror r24	 ;  D.4671
	asr r25	 ;  D.4671
	ror r24	 ;  D.4671
	andi r24,lo8(7)	 ;  D.4667,
	subi r24,lo8(-(8))	 ;  D.4667,
	sts player_pose,r24	 ;  player_pose, D.4667
	cpse r28,__zero_reg__	 ;  D.4667,
	rjmp .L203	 ; 
	rjmp .L294	 ; 
.L199:
	lds r24,room_frames	 ;  D.4668, room_frames
	lds r25,room_frames+1	 ;  D.4668, room_frames
	sbiw r24,0	 ;  D.4668,
	breq .L204	 ; ,
	sbiw r24,1	 ;  D.4668,
	sts room_frames+1,r25	 ;  room_frames, D.4668
	sts room_frames,r24	 ;  room_frames, D.4668
	or r24,r25	 ;  D.4668
	brne .L204	 ; ,
	ldi r24,lo8(1)	 ;  tmp136,
	sts player_transition,r24	 ;  player_transition, tmp136
	lds r24,gauntlet_level	 ;  D.4667, gauntlet_level
	cpi r24,lo8(99)	 ;  D.4667,
	brsh .L205	 ; ,
	ldi r18,lo8(1)	 ;  D.4666,
	add r18,r24	 ;  D.4666, D.4667
.L205:
	sts gauntlet_level_request,r18	 ;  gauntlet_level_request, D.4666
	rjmp .L293	 ; 
.L204:
	lds r24,player_enabled	 ;  D.4667, player_enabled
	tst r24	 ;  D.4667
	breq .L206	 ; ,
	ldi r22,0	 ; 
	movw r24,r28	 ; ,
	call PlayerTick	 ; 
.L206:
	lds r24,player_enabled	 ;  D.4667, player_enabled
	tst r24	 ;  D.4667
	breq .L207	 ; ,
	lds r24,player_count	 ;  D.4667, player_count
	cpi r24,lo8(2)	 ;  D.4667,
	brne .L208	 ; ,
	lds r24,player_transition	 ;  D.4667, player_transition
	cpse r24,__zero_reg__	 ;  D.4667,
	rjmp .L208	 ; 
	call PlayerSwap	 ; 
	ldi r22,lo8(1)	 ; ,
	lds r24,player2_buttons	 ; , player2_buttons
	lds r25,player2_buttons+1	 ; , player2_buttons
	call PlayerTick	 ; 
.L294:
	call PlayerSwap	 ; 
.L203:
	lds r24,player_enabled	 ;  D.4667, player_enabled
	tst r24	 ;  D.4667
	breq .L207	 ; ,
.L208:
	lds r24,exit_next	 ;  D.4667, exit_next
	tst r24	 ;  D.4667
	breq .L209	 ; ,
	lds r25,player_transition	 ;  D.4667, player_transition
	cpse r25,__zero_reg__	 ;  D.4667,
	rjmp .L209	 ; 
	lds r25,interaction_work	 ;  D.4667, interaction_work
	cpse r25,__zero_reg__	 ;  D.4667,
	rjmp .L209	 ; 
	ldi r22,lo8(-1)	 ; ,
	call Reveal	 ; 
	sts exit_next,__zero_reg__	 ;  exit_next,
.L209:
	ldi r24,lo8(1)	 ; ,
	call FireballsTick	 ; 
.L207:
	lds r24,door_group	 ;  D.4667, door_group
	cpse r24,__zero_reg__	 ;  D.4667
	call OpenNextDoor	 ; 
.L210:
	call OpenKeyDoors	 ; 
	lds r24,interaction_work	 ;  D.4667, interaction_work
	cpse r24,__zero_reg__	 ;  D.4667,
	rjmp .L212	 ; 
	call LevelWallTick	 ; 
	tst r24	 ; 
	breq .L212	 ; ,
	ldi r24,lo8(1)	 ;  tmp137,
	sts interaction_work,r24	 ;  interaction_work, tmp137
.L212:
	lds r24,player_count	 ;  D.4667, player_count
	cpi r24,lo8(2)	 ;  D.4667,
	brne .L240	 ; ,
	lds r24,player_health	 ;  D.4668, player_health
	lds r25,player_health+1	 ;  D.4668, player_health
	or r24,r25	 ;  D.4668
	breq .L239	 ; ,
	lds r28,s240_cache+599	 ;  side, MEM[(u8 *)&s240_cache + 599B]
	lds r24,other+4	 ;  D.4668, other.health
	lds r25,other+4+1	 ;  D.4668, other.health
	or r24,r25	 ;  D.4668
	breq .L240	 ; ,
	rjmp .L214	 ; 
.L239:
	ldi r28,lo8(1)	 ;  side,
	rjmp .L214	 ; 
.L240:
	ldi r28,0	 ;  side
.L214:
	mov r24,r28	 ; , side
	call ActorViewport	 ; 
/* #APP */
 ;  1389 "../monsters.c" 1
	.global gauntlet_actor_scan_begin
gauntlet_actor_scan_begin:
 ;  0 "" 2
/* #NOAPP */
	lds r24,monster_work_limit	 ;  D.4667, monster_work_limit
	cpse r24,__zero_reg__	 ;  D.4667
	call NesActorScan	 ; 
.L215:
	lds r24,s240_cache+581	 ;  D.4667, MEM[(u8 *)&s240_cache + 581B]
	sts monster_cursor,r24	 ;  monster_cursor, D.4667
	lds r24,s240_cache+556	 ;  D.4667, MEM[(u8 *)&s240_cache + 556B]
	sbrc r24,6	 ;  D.4667,
	rjmp .L216	 ; 
	ldi r24,lo8(-128)	 ;  tmp145,
	sts bomb_cursor,r24	 ;  bomb_cursor, tmp145
.L216:
	lds r24,s240_cache+598	 ;  D.4667, MEM[(u8 *)&s240_cache + 598B]
	cpse r24,__zero_reg__	 ;  D.4667,
	rjmp .L217	 ; 
	ldi r24,lo8(1)	 ;  tmp148,
	eor r28,r24	 ;  D.4667, tmp148
	sts s240_cache+599,r28	 ;  MEM[(u8 *)&s240_cache + 599B], D.4667
.L217:
	call ActorTimers	 ; 
	call DragonDefeatTick	 ; 
	lds r24,plate_present	 ;  D.4667, plate_present
	cpse r24,__zero_reg__	 ;  D.4667,
	rjmp .L218	 ; 
.L225:
	lds r24,player_enabled	 ;  D.4667, player_enabled
	tst r24	 ;  D.4667
	brne .+2	 ; 
	rjmp .L293	 ; 
	lds r17,player_count	 ;  who, player_count
	rjmp .L226	 ; 
.L218:
	lds r17,game_frame	 ;  D.4668, game_frame
	andi r17,lo8(15)	 ;  D.4667,
	subi r17,lo8(-(2))	 ;  slot,
.L221:
	sbrc r17,7	 ;  slot,
	rjmp .L225	 ; 
	mov r28,r17	 ;  D.4671, slot
	ldi r29,0	 ;  D.4671
	movw r24,r28	 ; , D.4671
	subi r25,-4	 ; ,
	call NesReadSlow	 ; 
	mov r16,r24	 ;  kind,
	ldi r24,lo8(-10)	 ;  D.4667,
	add r24,r16	 ;  D.4667, kind
	cpi r24,lo8(3)	 ;  D.4667,
	brsh .L222	 ; ,
	lds r24,game_frame	 ;  D.4668, game_frame
	clr r15	 ;  D.4669
	inc r15	 ;  D.4669
	sbrc r24,4	 ;  D.4668,
	mov r15,__zero_reg__	 ;  D.4669
.L223:
	movw r24,r28	 ; , D.4671
	subi r25,-5	 ; ,
	call NesReadSlow	 ; 
	mov r22,r24	 ;  D.4671, D.4667
	ldi r23,0	 ;  D.4671
	movw r28,r22	 ;  D.4671, D.4671
	asr r29	 ;  D.4671
	ror r28	 ;  D.4671
	asr r29	 ;  D.4671
	ror r28	 ;  D.4671
	mov r24,r17	 ; , slot
	call ObjectX	 ; 
	mov r18,r15	 ; , D.4669
	mov r20,r16	 ; , kind
	mov r22,r28	 ; ,
	lsr r24	 ; 
	lsr r24	 ; 
	call LevelFloorFlash	 ; 
.L222:
	subi r17,lo8(-(16))	 ;  slot,
	rjmp .L221	 ; 
.L237:
	subi r17,lo8(-(-1))	 ;  who,
	brne .L296	 ; ,
.L227:
	ldi r24,lo8(50)	 ;  threshold,
	ldi r25,0	 ;  threshold
	ldi r16,0	 ;  rank
.L230:
	lds r18,player_treasure	 ;  D.4668, player_treasure
	lds r19,player_treasure+1	 ;  D.4668, player_treasure
	cp r18,r24	 ;  D.4668, threshold
	cpc r19,r25	 ;  D.4668, threshold
	brlo .L231	 ; ,
	subi r16,lo8(-(1))	 ;  rank,
	lsl r24	 ;  threshold
	rol r25	 ;  threshold
	cpi r16,lo8(8)	 ;  rank,
	brne .L230	 ; ,
.L231:
	lds r24,player_rank	 ;  D.4667, player_rank
	cp r24,r16	 ;  D.4667, rank
	brlo .L297	 ; ,
.L234:
	tst r17	 ;  who
	breq .L292	 ; ,
	call PlayerSwap	 ; 
.L226:
	cpse r17,__zero_reg__	 ;  who,
	rjmp .L237	 ; 
	rjmp .L292	 ; 
.L296:
	lds r24,other+6	 ;  D.4668, other.treasure
	lds r25,other+6+1	 ;  D.4668, other.treasure
	sbiw r24,50	 ;  D.4668,
	brlo .L226	 ; ,
	call PlayerSwap	 ; 
	rjmp .L227	 ; 
.L297:
	call HealthLimit	 ; 
	movw r28,r24	 ;  previous_limit,
	sts player_rank,r16	 ;  player_rank, rank
	ldi r24,0	 ; 
	call NesCache	 ; 
	movw r24,r28	 ; , previous_limit
	call RankScreen	 ; 
	ldi r24,lo8(1)	 ; ,
	call NesCache	 ; 
	sts s240_cache+574,__zero_reg__	 ;  MEM[(u8 *)&s240_cache + 574B],
	sts s240_cache+575,__zero_reg__	 ;  MEM[(u8 *)&s240_cache + 575B],
	lds r24,player_attack	 ;  D.4667, player_attack
	sbrs r24,7	 ;  D.4667,
	rjmp .L234	 ; 
	sts player_attack,__zero_reg__	 ;  player_attack,
	rjmp .L234	 ; 
.L292:
	call EffectsClock	 ; 
	ldi r24,lo8(1)	 ; ,
	call HealthTick	 ; 
	call ShotsTick	 ; 
    /* Complete player/actor batches before the projectile collision pass.
     * No sprite pixels are allocated yet and no SPI transaction is live. */
    ldi r24,20
    call RenderCheckpoint
	ldi r24,0	 ; 
	call FireballsTick	 ; 
.L293:
    /* Actor writes are complete, sprite descriptors have been restored,
     * and the cache writeback has not started. Publish before that batch
     * can consume the palette-cleanup margin. Drawing reloads its scratch. */
    ldi r24,8
    call RenderCheckpoint
	ldi r24,0	 ; 
	call NesCache	 ; 
.L189:
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(5)	 ; 
	jmp __epilogue_restores__ + ((18 - 5) * 2)	 ; 
	.size	MonstersTick, .-MonstersTick
	.section	.progmem.data.order.3058,"a",@progbits
	.type	order.3058, @object
	.size	order.3058, 8
order.3058:
	.byte	0
	.byte	1
	.byte	-1
	.byte	2
	.byte	-2
	.byte	3
	.byte	-3
	.byte	4
	.section	.progmem.data.solid.3129,"a",@progbits
	.type	solid.3129, @object
	.size	solid.3129, 10
solid.3129:
	.byte	-52
	.byte	99
	.byte	0
	.byte	2
	.byte	0
	.byte	-64
	.byte	21
	.byte	16
	.byte	0
	.byte	9
	.section	.text.TeleporterProbe.part.0,"ax",@progbits
	.type	TeleporterProbe.part.0, @function
TeleporterProbe.part.0:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r20,0	 ; 
	call ContactAt	 ; 
	tst r24	 ;  object
	breq .L300	 ; ,
	ldi r25,0	 ;  D.4673
	subi r24,1	 ; ,
	sbci r25,-4	 ; ,
	call NesReadSlow	 ; 
	ret
.L300:
	ldi r24,0	 ;  D.4675
	ret
	.size	TeleporterProbe.part.0, .-TeleporterProbe.part.0
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
