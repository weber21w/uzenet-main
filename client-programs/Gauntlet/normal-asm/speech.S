/* Maintained AVR assembly for the canonical normal128K cartridge.
 * Migrated from audio/speech.c using the verified
 * existing instruction sequence. This initial conversion is behavior/size
 * neutral; it is not a claim that compiler-emitted code is hand-optimized.
 * The C original remains a reference for alternate builds and regression work.
 * Do not regenerate over manual assembly changes. See normal-asm/README.md.
 */
	.file	"speech.c"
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
 ;  -D VRAM_TILES_V=24 -D RTLIST_ENABLE=0 ../audio/speech.c -mn-flash=1
 ;  -mno-skip-bug -mstrict-X -mcall-prologues -mmcu=avr5
 ;  -auxbase-strip /home/datastream/dev/uzebox-master/demos/Gauntlet/normal-asm/speech.S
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

.global	SpeechEnabled
	.section	.bss.SpeechEnabled,"aw",@nobits
	.type	SpeechEnabled, @object
	.size	SpeechEnabled, 1
SpeechEnabled:
	.zero	1
.global	SpeechPacked
	.section	.bss.SpeechPacked,"aw",@nobits
	.type	SpeechPacked, @object
	.size	SpeechPacked, 1
SpeechPacked:
	.zero	1
.global	SpeechLast
	.section	.bss.SpeechLast,"aw",@nobits
	.type	SpeechLast, @object
	.size	SpeechLast, 1
SpeechLast:
	.zero	1
.global	SpeechPosition
	.section	.bss.SpeechPosition,"aw",@nobits
	.type	SpeechPosition, @object
	.size	SpeechPosition, 2
SpeechPosition:
	.zero	2
.global	SpeechRead
	.section	.bss.SpeechRead,"aw",@nobits
	.type	SpeechRead, @object
	.size	SpeechRead, 1
SpeechRead:
	.zero	1
.global	SpeechBuffer
	.section	.bss.SpeechBuffer,"aw",@nobits
	.type	SpeechBuffer, @object
	.size	SpeechBuffer, 37
SpeechBuffer:
	.zero	37
	.section	.text.SpeechStart,"ax",@progbits
.global	SpeechStart
	.type	SpeechStart, @function
SpeechStart:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts SpeechEnabled,__zero_reg__	 ;  SpeechEnabled,
	cpi r24,lo8(2)	 ;  cue,
	brne .L2	 ; ,
	lds r24,player_class	 ;  D.2372, player_class
	tst r24	 ;  D.2372
	breq .L4	 ; ,
	cpi r24,lo8(1)	 ;  D.2372,
	breq .L5	 ; ,
	ldi r24,lo8(-48)	 ;  D.2371,
	ldi r25,lo8(-107)	 ;  D.2371,
	rjmp .L3	 ; 
.L2:
	cpse r24,__zero_reg__	 ;  cue,
	rjmp .L6	 ; 
	lds r24,player_class	 ;  player_class, player_class
	cpi r24,lo8(1)	 ;  player_class,
	breq .L7	 ; ,
	ldi r24,lo8(64)	 ;  D.2371,
	ldi r25,lo8(-125)	 ;  D.2371,
	rjmp .L3	 ; 
.L4:
	ldi r24,lo8(-98)	 ;  D.2371,
	ldi r25,lo8(-103)	 ;  D.2371,
	rjmp .L3	 ; 
.L5:
	ldi r24,lo8(-96)	 ;  D.2371,
	ldi r25,lo8(-99)	 ;  D.2371,
	rjmp .L3	 ; 
.L6:
	ldi r24,lo8(-109)	 ;  D.2371,
	ldi r25,lo8(-115)	 ;  D.2371,
	rjmp .L3	 ; 
.L7:
	ldi r24,lo8(-81)	 ;  D.2371,
	ldi r25,lo8(-120)	 ;  D.2371,
.L3:
	sts SpeechPosition+1,r25	 ;  SpeechPosition, D.2371
	sts SpeechPosition,r24	 ;  SpeechPosition, D.2371
	sts SpeechLast,__zero_reg__	 ;  SpeechLast,
	sts SpeechPacked,__zero_reg__	 ;  SpeechPacked,
	sts SpeechRead,__zero_reg__	 ;  SpeechRead,
	lds r22,SpeechPosition	 ;  D.2371, SpeechPosition
	lds r23,SpeechPosition+1	 ;  D.2371, SpeechPosition
	ldi r18,lo8(37)	 ; ,
	ldi r19,0	 ; 
	ldi r20,lo8(SpeechBuffer)	 ; ,
	ldi r21,hi8(SpeechBuffer)	 ; ,
	ldi r24,lo8(1)	 ; ,
	call SpiRamReadInto	 ; 
	ldi r24,lo8(1)	 ;  tmp48,
	sts SpeechEnabled,r24	 ;  SpeechEnabled, tmp48
	ret
	.size	SpeechStart, .-SpeechStart
	.section	.text.SpeechPause,"ax",@progbits
.global	SpeechPause
	.type	SpeechPause, @function
SpeechPause:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	in r25,__SREG__	 ;  saved, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  19 "../audio/speech.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	lds r18,SpeechEnabled	 ;  D.2376, SpeechEnabled
	tst r18	 ;  D.2376
	breq .L10	 ; ,
	cpse r24,__zero_reg__	 ;  paused,
	rjmp .L12	 ; 
	ldi r24,lo8(1)	 ;  D.2375,
	rjmp .L11	 ; 
.L12:
	ldi r24,lo8(2)	 ;  D.2375,
.L11:
	sts SpeechEnabled,r24	 ;  SpeechEnabled, D.2375
.L10:
	out __SREG__,r25	 ;  MEM[(volatile uint8_t *)95B], saved
	ret
	.size	SpeechPause, .-SpeechPause
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
