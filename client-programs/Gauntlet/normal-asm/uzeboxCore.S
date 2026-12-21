/*
 *  Uzebox Kernel
 *  Copyright (C) 2008-2009 Alec Bourque
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 *  Uzebox is a reserved trade mark
*/
/* Maintained AVR assembly for the canonical normal128K cartridge.
 * Migrated from kernel/uzeboxCore.c using the verified
 * existing instruction sequence. This initial conversion is behavior/size
 * neutral; it is not a claim that compiler-emitted code is hand-optimized.
 * The C original remains a reference for alternate builds and regression work.
 * Do not regenerate over manual assembly changes. See normal-asm/README.md.
 */
	.file	"uzeboxCore.c"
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
 ;  -D VRAM_TILES_V=24 -D RTLIST_ENABLE=0 ../kernel/uzeboxCore.c
 ;  -mn-flash=1 -mno-skip-bug -mstrict-X -mcall-prologues -mmcu=avr5
 ;  -auxbase-strip /home/datastream/dev/uzebox-master/demos/Gauntlet/normal-asm/uzeboxCore.S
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

.global	joypadsConnectionStatus
	.section	.bss.joypadsConnectionStatus,"aw",@nobits
	.type	joypadsConnectionStatus, @object
	.size	joypadsConnectionStatus, 1
joypadsConnectionStatus:
	.zero	1
	.section	.init7,"ax",@progbits
.global	wdt_init
	.type	wdt_init, @function
wdt_init:
/* prologue: naked */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	out 0x34,__zero_reg__	 ;  MEM[(volatile uint8_t *)84B],
/* #APP */
 ;  515 "/usr/lib/avr/include/avr/wdt.h" 1
	in __tmp_reg__,__SREG__
	cli
	wdr
	lds r24,96	 ;  temp_reg,
	ori r24,24	 ;  temp_reg,
	sts 96,r24	 ; , temp_reg
	sts 96,__zero_reg__	 ; 
	out __SREG__,__tmp_reg__
	
 ;  0 "" 2
/* epilogue start */
/* #NOAPP */
	.size	wdt_init, .-wdt_init
	.section	.init8,"ax",@progbits
.global	Initialize
	.type	Initialize, @function
Initialize:
/* prologue: naked */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
/* #APP */
 ;  194 "../kernel/uzeboxCore.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	ldi r18,0	 ;  j
.L3:
	mov r30,r18	 ;  D.2508, j
	ldi r31,0	 ;  D.2508
	lsl r30	 ;  tmp52
	rol r31	 ;  tmp52
	subi r30,lo8(-(io_table))	 ;  __addr16,
	sbci r31,hi8(-(io_table))	 ;  __addr16,
/* #APP */
 ;  200 "../kernel/uzeboxCore.c" 1
	lpm r24, Z+	 ;  val
	lpm r25, Z	 ;  val
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r24	 ;  D.2510, val
	clr r31	 ;  D.2510
	st Z,r25	 ;  *ptr_11, val
	subi r18,lo8(-(1))	 ;  j,
	cpi r18,lo8(25)	 ;  j,
	brne .L3	 ; ,
	sts sync_phase,__zero_reg__	 ;  sync_phase,
	sts sync_flags,__zero_reg__	 ;  sync_flags,
	ldi r24,lo8(18)	 ;  tmp57,
	sts sync_pulse,r24	 ;  sync_pulse, tmp57
	ldi r24,lo8(-64)	 ;  tmp58,
	sts render_lines_count,r24	 ;  render_lines_count, tmp58
	ldi r24,lo8(16)	 ;  tmp59,
	sts first_render_line,r24	 ;  first_render_line, tmp59
	sts joypad1_status_hi+1,__zero_reg__	 ;  joypad1_status_hi,
	sts joypad1_status_hi,__zero_reg__	 ;  joypad1_status_hi,
	sts joypad2_status_hi+1,__zero_reg__	 ;  joypad2_status_hi,
	sts joypad2_status_hi,__zero_reg__	 ;  joypad2_status_hi,
	ldi r24,lo8(1)	 ;  tmp60,
	sts sound_enabled,r24	 ;  sound_enabled, tmp60
	call InitializeVideoMode	 ; 
/* #APP */
 ;  263 "../kernel/uzeboxCore.c" 1
	sei
 ;  0 "" 2
/* #NOAPP */
	call DisplayLogo	 ; 
/* epilogue start */
	.size	Initialize, .-Initialize
.global	debug_port1
	.section	.rodata.debug_port1,"a",@progbits
	.type	debug_port1, @object
	.size	debug_port1, 2
debug_port1:
	.word	57
.global	debug_port2
	.section	.rodata.debug_port2,"a",@progbits
	.type	debug_port2, @object
	.size	debug_port2, 2
debug_port2:
	.word	58
	.section	.text.SetRenderingParameters,"ax",@progbits
.global	SetRenderingParameters
	.type	SetRenderingParameters, @function
SetRenderingParameters:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts render_lines_count,r22	 ;  render_lines_count, scanlinesToRender
	sts first_render_line,r24	 ;  first_render_line, firstScanlineToRender
	ret
	.size	SetRenderingParameters, .-SetRenderingParameters
.global	io_table
	.section	.progmem.data.io_table,"a",@progbits
	.type	io_table, @object
	.size	io_table, 50
io_table:
	.word	129
	.word	69
	.word	-163
	.word	4190
	.word	-217
	.word	-11734
	.word	32043
	.word	3105
	.word	-1246
	.word	133
	.word	132
	.word	905
	.word	-29304
	.word	2433
	.word	623
	.word	16964
	.word	71
	.word	325
	.word	-31824
	.word	179
	.word	433
	.word	-18140
	.word	22309
	.word	7562
	.word	907
	.section	.text.DetectControllers,"ax",@progbits
.global	DetectControllers
	.type	DetectControllers, @function
DetectControllers:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r18,joypadsConnectionStatus	 ;  D.2518, joypadsConnectionStatus
	sbrs r18,0	 ;  D.2518,
	rjmp .L9	 ; 
	lds r24,joypad1_status_lo	 ;  D.2519, joypad1_status_lo
	lds r25,joypad1_status_lo+1	 ;  D.2519, joypad1_status_lo
	mov r24,r25	 ;  tmp54,
	rol r24	 ;  tmp54
	clr r24	 ;  tmp54
	rol r24	 ;  tmp54
	subi r24,lo8(-(1))	 ;  resp,
	rjmp .L6	 ; 
.L9:
	ldi r24,0	 ;  resp
.L6:
	sbrs r18,1	 ;  D.2518,
	rjmp .L7	 ; 
	lds r18,joypad2_status_lo	 ;  D.2519, joypad2_status_lo
	lds r19,joypad2_status_lo+1	 ;  D.2519, joypad2_status_lo
	sbrs r19,7	 ;  D.2519,
	rjmp .L8	 ; 
	ori r24,lo8(8)	 ;  resp,
	ret
.L8:
	ori r24,lo8(4)	 ;  resp,
.L7:
	ret
	.size	DetectControllers, .-DetectControllers
	.section	.text.FormatEeprom,"ax",@progbits
.global	FormatEeprom
	.type	FormatEeprom, @function
FormatEeprom:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ret
	.size	FormatEeprom, .-FormatEeprom
	.section	.text.FormatEeprom2,"ax",@progbits
.global	FormatEeprom2
	.type	FormatEeprom2, @function
FormatEeprom2:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ret
	.size	FormatEeprom2, .-FormatEeprom2
	.section	.text.IsPowerSwitchPressed,"ax",@progbits
.global	IsPowerSwitchPressed
	.type	IsPowerSwitchPressed, @function
IsPowerSwitchPressed:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	in r25,0x9	 ;  D.2527, MEM[(volatile uint8_t *)41B]
	andi r25,lo8(12)	 ;  D.2527,
	ldi r24,lo8(1)	 ;  D.2528,
	cpi r25,lo8(12)	 ;  D.2527,
	brne .L18	 ; ,
	ldi r24,0	 ;  D.2528
.L18:
	ret
	.size	IsPowerSwitchPressed, .-IsPowerSwitchPressed
	.section	.text.EepromWriteBlock,"ax",@progbits
.global	EepromWriteBlock
	.type	EepromWriteBlock, @function
EepromWriteBlock:
	ldi r26,lo8(3)	 ; ,
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 5) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 3 */
/* stack size = 8 */
.L__stack_usage = 8
	movw r16,r24	 ;  block, block
	std Y+2,__zero_reg__	 ;  eepromAddr,
	std Y+1,__zero_reg__	 ;  eepromAddr,
	std Y+3,__zero_reg__	 ;  nextFreeBlock,
	movw r20,r28	 ; ,
	subi r20,-3	 ; ,
	sbci r21,-1	 ; ,
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	movw r30,r24	 ; , block
	ld r24,Z	 ; , block_9(D)->id
	ldd r25,Z+1	 ; , block_9(D)->id
	call EepromBlockExists	 ; 
	tst r24	 ;  D.2531
	breq .L20	 ; ,
	cpi r24,lo8(3)	 ;  D.2531,
	brne .L21	 ; ,
.L20:
	ldd r24,Y+1	 ;  eepromAddr, eepromAddr
	ldd r25,Y+2	 ;  eepromAddr, eepromAddr
	or r24,r25	 ;  eepromAddr
	brne .L22	 ; ,
	ldd r24,Y+3	 ;  D.2533, nextFreeBlock
	tst r24	 ;  D.2533
	breq .L24	 ; ,
	ldi r31,lo8(32)	 ; ,
	mul r24,r31	 ;  D.2533,
	movw r24,r0	 ;  D.2534
	clr __zero_reg__
	std Y+2,r25	 ;  eepromAddr, D.2534
	std Y+1,r24	 ;  eepromAddr, D.2534
.L22:
	mov r15,__zero_reg__	 ;  i
.L23:
	movw r30,r16	 ; , block
	ld r22,Z+	 ;  D.2533, MEM[(u8 *)block_36]
	movw r16,r30	 ;  block,
	ldd r24,Y+1	 ;  D.2532, eepromAddr
	ldd r25,Y+2	 ;  D.2532, eepromAddr
	movw r18,r24	 ;  D.2532, D.2532
	subi r18,-1	 ;  D.2532,
	sbci r19,-1	 ;  D.2532,
	std Y+2,r19	 ;  eepromAddr, D.2532
	std Y+1,r18	 ;  eepromAddr, D.2532
	call WriteEeprom	 ; 
	inc r15	 ;  i
	ldi r31,lo8(32)	 ; ,
	cpse r15,r31	 ;  i,
	rjmp .L23	 ; 
	ldi r24,0	 ;  D.2531
	rjmp .L21	 ; 
.L24:
	ldi r24,lo8(2)	 ;  D.2531,
.L21:
/* epilogue start */
	adiw r28,3	 ; ,
	ldi r30, lo8(5)	 ; 
	jmp __epilogue_restores__ + ((18 - 5) * 2)	 ; 
	.size	EepromWriteBlock, .-EepromWriteBlock
	.section	.text.EepromReadBlock,"ax",@progbits
.global	EepromReadBlock
	.type	EepromReadBlock, @function
EepromReadBlock:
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
	movw r16,r22	 ;  block, block
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	call EepromBlockExists	 ; 
	mov r15,r24	 ;  D.2537,
	cpse r24,__zero_reg__	 ;  D.2537,
	rjmp .L29	 ; 
	mov r14,__zero_reg__	 ;  i
.L30:
	ldd r24,Y+1	 ;  D.2538, eepromAddr
	ldd r25,Y+2	 ;  D.2538, eepromAddr
	movw r18,r24	 ;  D.2538, D.2538
	subi r18,-1	 ;  D.2538,
	sbci r19,-1	 ;  D.2538,
	std Y+2,r19	 ;  eepromAddr, D.2538
	std Y+1,r18	 ;  eepromAddr, D.2538
	call ReadEeprom	 ; 
	movw r30,r16	 ; , block
	st Z+,r24	 ;  MEM[(u8 *)block_26],
	movw r16,r30	 ;  block,
	inc r14	 ;  i
	ldi r31,lo8(32)	 ; ,
	cpse r14,r31	 ;  i,
	rjmp .L30	 ; 
.L29:
	mov r24,r15	 ; , D.2537
/* epilogue start */
	adiw r28,2	 ; ,
	ldi r30, lo8(6)	 ; 
	jmp __epilogue_restores__ + ((18 - 6) * 2)	 ; 
	.size	EepromReadBlock, .-EepromReadBlock
	.section	.text.EepromBlockExists,"ax",@progbits
.global	EepromBlockExists
	.type	EepromBlockExists, @function
EepromBlockExists:
	ldi r26,0	 ; 
	ldi r27,0	 ; 
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 12) * 2)	 ; 
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 12 */
.L__stack_usage = 12
	movw r30,r22	 ; , eepromAddr
	std Z+1,__zero_reg__	 ;  *eepromAddr_12(D),
	st Z,__zero_reg__	 ;  *eepromAddr_12(D),
	cpi r24,-1	 ;  blockId,
	ldi r31,-1	 ; ,
	cpc r25,r31	 ;  blockId,
	breq .L36	 ; ,
	movw r14,r20	 ;  nextFreeBlockId, nextFreeBlockId
	movw r10,r22	 ;  eepromAddr, eepromAddr
	movw r12,r24	 ;  blockId, blockId
	ldi r17,0	 ;  nextFreeBlock
	ldi r25,lo8(3)	 ; ,
	mov r8,r25	 ;  result,
	ldi r16,0	 ;  nextFreeBlock
.L35:
	ldi r18,lo8(32)	 ; ,
	mul r17,r18	 ;  nextFreeBlock,
	movw r28,r0	 ;  D.2543
	clr __zero_reg__
	movw r24,r28	 ; , D.2543
	call ReadEeprom	 ; 
	mov r9,r24	 ;  D.2545,
	movw r24,r28	 ; , D.2543
	adiw r24,1	 ; ,
	call ReadEeprom	 ; 
	mov r18,r24	 ;  D.2543, D.2545
	ldi r19,0	 ;  D.2543
	mov r19,r18	 ;  D.2543, D.2543
	clr r18	 ;  D.2543
	add r18,r9	 ;  id, D.2545
	adc r19,__zero_reg__	 ;  id
	cp r12,r18	 ;  blockId, id
	cpc r13,r19	 ;  blockId, id
	brne .L33	 ; ,
	movw r30,r10	 ; , eepromAddr
	std Z+1,r29	 ;  *eepromAddr_12(D), D.2543
	st Z,r28	 ;  *eepromAddr_12(D), D.2543
	mov r8,__zero_reg__	 ;  result
	rjmp .L34	 ; 
.L33:
	cpi r18,-1	 ;  id,
	sbci r19,-1	 ;  id,
	brne .L34	 ; ,
	cpse r16,__zero_reg__	 ;  nextFreeBlock,
	rjmp .L34	 ; 
	cp r14,__zero_reg__	 ;  nextFreeBlockId
	cpc r15,__zero_reg__	 ;  nextFreeBlockId
	breq .L37	 ; ,
	movw r30,r14	 ; , nextFreeBlockId
	st Z,r17	 ;  *nextFreeBlockId_33(D), nextFreeBlock
.L37:
	mov r16,r17	 ;  nextFreeBlock, nextFreeBlock
.L34:
	subi r17,lo8(-(1))	 ;  nextFreeBlock,
	cpi r17,lo8(64)	 ;  nextFreeBlock,
	brne .L35	 ; ,
	mov r24,r8	 ;  D.2542, result
	rjmp .L32	 ; 
.L36:
	ldi r24,lo8(1)	 ;  D.2542,
.L32:
/* epilogue start */
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	ldi r30, lo8(12)	 ; 
	jmp __epilogue_restores__ + ((18 - 12) * 2)	 ; 
	.size	EepromBlockExists, .-EepromBlockExists
	.section	.text.GetPrngNumber,"ax",@progbits
.global	GetPrngNumber
	.type	GetPrngNumber, @function
GetPrngNumber:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sbiw r24,0	 ;  seed,
	breq .L39	 ; ,
	sts prng_state.2362+1,r25	 ;  prng_state, seed
	sts prng_state.2362,r24	 ;  prng_state, seed
.L39:
	lds r18,prng_state.2362	 ;  D.2548, prng_state
	lds r19,prng_state.2362+1	 ;  D.2548, prng_state
	movw r20,r18	 ;  D.2548, D.2548
	lsr r21	 ;  D.2548
	ror r20	 ;  D.2548
	lsr r21	 ;  D.2548
	ror r20	 ;  D.2548
	movw r24,r18	 ;  D.2548, D.2548
	ldi r22,3	 ; ,
	1:
	lsr r25	 ;  D.2548
	ror r24	 ;  D.2548
	dec r22	 ; 
	brne 1b
	eor r24,r20	 ;  D.2548, D.2548
	eor r25,r21	 ;  D.2548, D.2548
	eor r24,r18	 ;  D.2548, D.2548
	eor r25,r19	 ;  D.2548, D.2548
	movw r20,r18	 ;  D.2548, D.2548
	ldi r23,5	 ; ,
	1:
	lsr r21	 ;  D.2548
	ror r20	 ;  D.2548
	dec r23	 ; 
	brne 1b
	eor r24,r20	 ;  D.2548, D.2548
	eor r25,r21	 ;  D.2548, D.2548
	clr r25	 ;  D.2548
	lsr r24	 ;  D.2548
	ror r25	 ;  D.2548
	clr r24	 ;  D.2548
	lsr r19	 ;  D.2548
	ror r18	 ;  D.2548
	or r24,r18	 ;  D.2548, D.2548
	or r25,r19	 ;  D.2548, D.2548
	sts prng_state.2362+1,r25	 ;  prng_state, D.2548
	sts prng_state.2362,r24	 ;  prng_state, D.2548
	ret
	.size	GetPrngNumber, .-GetPrngNumber
	.section	.bss.prng_state.2362,"aw",@nobits
	.type	prng_state.2362, @object
	.size	prng_state.2362, 2
prng_state.2362:
	.zero	2
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
