/* AVR assembly baseline derived from uzeboxCore.c.
 * GPL-3.0-or-later; normal builds assemble this source directly. */
	.file	"uzeboxCore.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
 ;  GNU C99 (GCC) version 5.4.0 (avr)
 ; 	compiled by GNU C version 11.2.0, GMP version 6.2.1, MPFR version 4.1.0, MPC version 1.2.1
 ;  GGC heuristics: --param ggc-min-expand=100 --param ggc-min-heapsize=131072
 ;  options passed:  -I /home/datastream/dev/uzebox-master/kernel
 ;  -I /home/datastream/dev/uzebox-master/demos/Contra/src
 ;  -I /home/datastream/dev/uzebox-master/demos/Contra/src/net/shared
 ;  -I /home/datastream/dev/uzebox-master/demos/Contra/build/jungle
 ;  -imultilib avr5 -D__AVR_ATmega644__ -D__AVR_DEVICE_NAME__=atmega644
 ;  -D CONTRA_RELEASE=1 -D F_CPU=28636360UL -D VIDEO_MODE=0
 ;  -D VIDEO_MODE_PATH=/home/datastream/dev/uzebox-master/demos/Contra/src/video
 ;  -D INTRO_LOGO=0 -D NO_EEPROM_FORMAT=1 -D SOUND_MIXER=3
 ;  -D CUSTOM_SOUND_MIXER=1 -D NO_CHANNELS=1 -D AUDIO_OUT_HSYNC_CYCLES=207
 ;  -D AUDIO_OUT_VSYNC_CYCLES=66 -D SCROLLING=0 -D UART=0 -D ENABLE_MIXER=0
 ;  -D PF_USE_LSEEK=1
 ;  /home/datastream/dev/uzebox-master/kernel/uzeboxCore.c -mn-flash=1
 ;  -mno-skip-bug -mmcu=avr5 -auxbase-strip src/avr/platform.s -Os -Wall
 ;  -Wextra -std=gnu99 -fno-common -ffunction-sections -fdata-sections
 ;  -fverbose-asm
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
 ;  -fmove-loop-invariants -fomit-frame-pointer -foptimize-sibling-calls
 ;  -fpartial-inlining -fpeephole -fpeephole2 -fprefetch-loop-arrays
 ;  -freg-struct-return -freorder-blocks -freorder-functions
 ;  -frerun-cse-after-loop -fsched-critical-path-heuristic
 ;  -fsched-dep-count-heuristic -fsched-group-heuristic -fsched-interblock
 ;  -fsched-last-insn-heuristic -fsched-rank-heuristic -fsched-spec
 ;  -fsched-spec-insn-heuristic -fsched-stalled-insns-dep -fschedule-fusion
 ;  -fsemantic-interposition -fshow-column -fshrink-wrap -fsigned-zeros
 ;  -fsplit-ivs-in-unroller -fsplit-wide-types -fssa-phiopt -fstdarg-opt
 ;  -fstrict-aliasing -fstrict-overflow -fstrict-volatile-bitfields
 ;  -fsync-libcalls -fthread-jumps -ftoplevel-reorder -ftrapping-math
 ;  -ftree-bit-ccp -ftree-builtin-call-dce -ftree-ccp -ftree-ch
 ;  -ftree-coalesce-vars -ftree-copy-prop -ftree-copyrename -ftree-dce
 ;  -ftree-dominator-opts -ftree-dse -ftree-forwprop -ftree-fre
 ;  -ftree-loop-if-convert -ftree-loop-im -ftree-loop-ivcanon
 ;  -ftree-loop-optimize -ftree-parallelize-loops= -ftree-phiprop
 ;  -ftree-pre -ftree-pta -ftree-reassoc -ftree-scev-cprop -ftree-sink
 ;  -ftree-slsr -ftree-sra -ftree-switch-conversion -ftree-tail-merge
 ;  -ftree-ter -ftree-vrp -funit-at-a-time -fverbose-asm
 ;  -fzero-initialized-in-bss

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
 ;  194 "/home/datastream/dev/uzebox-master/kernel/uzeboxCore.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	ldi r24,lo8(io_table)	 ;  ivtmp.50,
	ldi r25,hi8(io_table)	 ;  ivtmp.50,
.L3:
	movw r30,r24	 ;  __addr16, ivtmp.50
/* #APP */
 ;  200 "/home/datastream/dev/uzebox-master/kernel/uzeboxCore.c" 1
	lpm r18, Z+	 ;  val
	lpm r19, Z	 ;  val
	
 ;  0 "" 2
/* #NOAPP */
	movw r30,r18	 ;  D.2511, val
	clr r31	 ;  D.2511
	st Z,r19	 ;  *ptr_11, val
	adiw r24,2	 ;  ivtmp.50,
	ldi r18,hi8(io_table+50)	 ; ,
	cpi r24,lo8(io_table+50)	 ;  ivtmp.50,
	cpc r25,r18	 ;  ivtmp.50,
	brne .L3	 ; ,
	sts sync_phase,__zero_reg__	 ;  sync_phase,
	sts sync_flags,__zero_reg__	 ;  sync_flags,
	ldi r24,lo8(18)	 ;  tmp56,
	sts sync_pulse,r24	 ;  sync_pulse, tmp56
	ldi r24,lo8(-32)	 ;  tmp57,
	sts render_lines_count,r24	 ;  render_lines_count, tmp57
	ldi r24,lo8(20)	 ;  tmp58,
	sts first_render_line,r24	 ;  first_render_line, tmp58
	sts joypad1_status_hi+1,__zero_reg__	 ;  joypad1_status_hi,
	sts joypad1_status_hi,__zero_reg__	 ;  joypad1_status_hi,
	sts joypad2_status_hi+1,__zero_reg__	 ;  joypad2_status_hi,
	sts joypad2_status_hi,__zero_reg__	 ;  joypad2_status_hi,
	ldi r24,lo8(1)	 ;  tmp59,
	sts sound_enabled,r24	 ;  sound_enabled, tmp59
	call InitializeVideoMode	 ; 
/* #APP */
 ;  263 "/home/datastream/dev/uzebox-master/kernel/uzeboxCore.c" 1
	sei
 ;  0 "" 2
/* #NOAPP */
	call DisplayLogo	 ; 
/* epilogue start */
	.size	Initialize, .-Initialize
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
	.section	.text.ReadButtons,"ax",@progbits
.global	ReadButtons
	.type	ReadButtons, @function
ReadButtons:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sbi 0x2,2	 ; ,
/* #APP */
 ;  283 "/home/datastream/dev/uzebox-master/kernel/uzeboxCore.c" 1
	lpm
	lpm
	
 ;  0 "" 2
 ;  284 "/home/datastream/dev/uzebox-master/kernel/uzeboxCore.c" 1
	lpm
	lpm
	
 ;  0 "" 2
/* #NOAPP */
	cbi 0x2,2	 ; ,
	ldi r20,lo8(16)	 ;  D.2525,
	ldi r24,0	 ;  p2ButtonsLo
	ldi r25,0	 ;  p2ButtonsLo
	ldi r18,0	 ;  p1ButtonsLo
	ldi r19,0	 ;  p1ButtonsLo
.L9:
	lsr r19	 ;  p1ButtonsLo
	ror r18	 ;  p1ButtonsLo
	lsr r25	 ;  p2ButtonsLo
	ror r24	 ;  p2ButtonsLo
/* #APP */
 ;  303 "/home/datastream/dev/uzebox-master/kernel/uzeboxCore.c" 1
	lpm
	lpm
	
 ;  0 "" 2
 ;  304 "/home/datastream/dev/uzebox-master/kernel/uzeboxCore.c" 1
	lpm
	lpm
	
 ;  0 "" 2
/* #NOAPP */
	cbi 0x2,3	 ; ,
	sbis 0,0	 ; ,
	ori r19,128	 ;  p1ButtonsLo,
.L7:
	sbis 0,1	 ; ,
	ori r25,128	 ;  p2ButtonsLo,
.L8:
	sbi 0x2,3	 ; ,
/* #APP */
 ;  323 "/home/datastream/dev/uzebox-master/kernel/uzeboxCore.c" 1
	lpm
	lpm
	
 ;  0 "" 2
 ;  324 "/home/datastream/dev/uzebox-master/kernel/uzeboxCore.c" 1
	lpm
	lpm
	
 ;  0 "" 2
/* #NOAPP */
	subi r20,lo8(-(-1))	 ;  D.2525,
	brne .L9	 ; ,
	sts joypad1_status_lo+1,r19	 ;  joypad1_status_lo, p1ButtonsLo
	sts joypad1_status_lo,r18	 ;  joypad1_status_lo, p1ButtonsLo
	sts joypad2_status_lo+1,r25	 ;  joypad2_status_lo, p2ButtonsLo
	sts joypad2_status_lo,r24	 ;  joypad2_status_lo, p2ButtonsLo
	lds r24,joypad1_status_lo	 ;  D.2526, joypad1_status_lo
	lds r25,joypad1_status_lo+1	 ;  D.2526, joypad1_status_lo
	sbiw r24,15	 ;  D.2526,
	breq .L10	 ; ,
	lds r24,joypad2_status_lo	 ;  D.2526, joypad2_status_lo
	lds r25,joypad2_status_lo+1	 ;  D.2526, joypad2_status_lo
	sbiw r24,15	 ;  D.2526,
	brne .L6	 ; ,
.L10:
	jmp SoftReset	 ; 
.L6:
	ret
	.size	ReadButtons, .-ReadButtons
	.section	.text.ReadControllers,"ax",@progbits
.global	ReadControllers
	.type	ReadControllers, @function
ReadControllers:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts joypadsConnectionStatus,__zero_reg__	 ;  joypadsConnectionStatus,
	sbic 0,0	 ; ,
	rjmp .L18	 ; 
	ldi r24,lo8(1)	 ;  tmp50,
	sts joypadsConnectionStatus,r24	 ;  joypadsConnectionStatus, tmp50
.L18:
	sbic 0,1	 ; ,
	rjmp .L19	 ; 
	lds r24,joypadsConnectionStatus	 ;  joypadsConnectionStatus, joypadsConnectionStatus
	ori r24,lo8(2)	 ;  D.2529,
	sts joypadsConnectionStatus,r24	 ;  joypadsConnectionStatus, D.2529
.L19:
	jmp ReadButtons	 ; 
	.size	ReadControllers, .-ReadControllers
	.section	.text.DetectControllers,"ax",@progbits
.global	DetectControllers
	.type	DetectControllers, @function
DetectControllers:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r25,joypadsConnectionStatus	 ;  D.2532, joypadsConnectionStatus
	sbrs r25,0	 ;  D.2532,
	rjmp .L24	 ; 
	lds r18,joypad1_status_lo	 ;  D.2533, joypad1_status_lo
	lds r19,joypad1_status_lo+1	 ;  D.2533, joypad1_status_lo
	mov r24,r19	 ;  tmp54,
	rol r24	 ;  tmp54
	clr r24	 ;  tmp54
	rol r24	 ;  tmp54
	subi r24,lo8(-(1))	 ;  resp,
	rjmp .L21	 ; 
.L24:
	ldi r24,0	 ;  resp
.L21:
	sbrs r25,1	 ;  D.2532,
	rjmp .L22	 ; 
	lds r18,joypad2_status_lo	 ;  D.2533, joypad2_status_lo
	lds r19,joypad2_status_lo+1	 ;  D.2533, joypad2_status_lo
	sbrs r19,7	 ;  D.2533,
	rjmp .L23	 ; 
	ori r24,lo8(8)	 ;  resp,
	ret
.L23:
	ori r24,lo8(4)	 ;  resp,
.L22:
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
	in r25,0x9	 ;  D.2541, MEM[(volatile uint8_t *)41B]
	andi r25,lo8(12)	 ;  D.2541,
	ldi r24,lo8(1)	 ;  D.2542,
	cpi r25,lo8(12)	 ;  D.2541,
	brne .L32	 ; ,
	ldi r24,0	 ;  D.2542
.L32:
	ret
	.size	IsPowerSwitchPressed, .-IsPowerSwitchPressed
	.section	.text.EepromBlockExists,"ax",@progbits
.global	EepromBlockExists
	.type	EepromBlockExists, @function
EepromBlockExists:
	push r8	 ; 
	push r9	 ; 
	push r10	 ; 
	push r11	 ; 
	push r12	 ; 
	push r13	 ; 
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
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
	breq .L38	 ; ,
	movw r12,r20	 ;  nextFreeBlockId, nextFreeBlockId
	movw r14,r22	 ;  eepromAddr, eepromAddr
	movw r16,r24	 ;  blockId, blockId
	ldi r28,0	 ;  ivtmp.81
	ldi r29,0	 ;  ivtmp.81
	mov r11,__zero_reg__	 ;  nextFreeBlock
	ldi r25,lo8(3)	 ; ,
	mov r10,r25	 ;  result,
	mov r9,__zero_reg__	 ;  nextFreeBlock
.L37:
	movw r24,r28	 ; , ivtmp.81
	call ReadEeprom	 ; 
	mov r8,r24	 ;  D.2555,
	movw r24,r28	 ; , ivtmp.81
	adiw r24,1	 ; ,
	call ReadEeprom	 ; 
	mov r18,r24	 ;  D.2556, D.2555
	ldi r19,0	 ;  D.2556
	mov r19,r18	 ;  D.2556, D.2556
	clr r18	 ;  D.2556
	add r18,r8	 ;  id, D.2555
	adc r19,__zero_reg__	 ;  id
	cp r16,r18	 ;  blockId, id
	cpc r17,r19	 ;  blockId, id
	brne .L35	 ; ,
	movw r30,r14	 ; , eepromAddr
	std Z+1,r29	 ;  *eepromAddr_12(D), ivtmp.81
	st Z,r28	 ;  *eepromAddr_12(D), ivtmp.81
	mov r10,__zero_reg__	 ;  result
	rjmp .L36	 ; 
.L35:
	cpi r18,-1	 ;  id,
	sbci r19,-1	 ;  id,
	brne .L36	 ; ,
	cpse r9,__zero_reg__	 ;  nextFreeBlock,
	rjmp .L36	 ; 
	cp r12,__zero_reg__	 ;  nextFreeBlockId
	cpc r13,__zero_reg__	 ;  nextFreeBlockId
	breq .L39	 ; ,
	movw r30,r12	 ; , nextFreeBlockId
	st Z,r11	 ;  *nextFreeBlockId_33(D), nextFreeBlock
.L39:
	mov r9,r11	 ;  nextFreeBlock, nextFreeBlock
.L36:
	inc r11	 ;  nextFreeBlock
	adiw r28,32	 ;  ivtmp.81,
	ldi r31,lo8(64)	 ; ,
	cpse r11,r31	 ;  nextFreeBlock,
	rjmp .L37	 ; 
	mov r24,r10	 ;  D.2554, result
	rjmp .L34	 ; 
.L38:
	ldi r24,lo8(1)	 ;  D.2554,
.L34:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	pop r11	 ; 
	pop r10	 ; 
	pop r9	 ; 
	pop r8	 ; 
	ret
	.size	EepromBlockExists, .-EepromBlockExists
	.section	.text.EepromWriteBlock,"ax",@progbits
.global	EepromWriteBlock
	.type	EepromWriteBlock, @function
EepromWriteBlock:
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
	 ; SP -= 3	 ; 
	rcall .
	push __zero_reg__
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
/* prologue: function */
/* frame size = 3 */
/* stack size = 9 */
.L__stack_usage = 9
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
	tst r24	 ;  D.2570
	breq .L42	 ; ,
	cpi r24,lo8(3)	 ;  D.2570,
	brne .L43	 ; ,
.L42:
	ldd r24,Y+1	 ;  eepromAddr, eepromAddr
	ldd r25,Y+2	 ;  eepromAddr, eepromAddr
	or r24,r25	 ;  eepromAddr
	brne .L44	 ; ,
	ldd r24,Y+3	 ;  D.2572, nextFreeBlock
	tst r24	 ;  D.2572
	breq .L46	 ; ,
	ldi r31,lo8(32)	 ; ,
	mul r24,r31	 ;  D.2572,
	movw r24,r0	 ;  D.2573
	clr __zero_reg__
	std Y+2,r25	 ;  eepromAddr, D.2573
	std Y+1,r24	 ;  eepromAddr, D.2573
.L44:
	movw r14,r16	 ;  D.2569, block
	ldi r18,32	 ; ,
	add r14,r18	 ;  D.2569,
	adc r15,__zero_reg__	 ;  D.2569
.L45:
	movw r30,r16	 ; , block
	ld r22,Z+	 ;  D.2572, MEM[base: block_36, offset: 0B]
	movw r16,r30	 ;  block,
	ldd r24,Y+1	 ;  D.2571, eepromAddr
	ldd r25,Y+2	 ;  D.2571, eepromAddr
	movw r18,r24	 ;  D.2571, D.2571
	subi r18,-1	 ;  D.2571,
	sbci r19,-1	 ;  D.2571,
	std Y+2,r19	 ;  eepromAddr, D.2571
	std Y+1,r18	 ;  eepromAddr, D.2571
	call WriteEeprom	 ; 
	cp r14,r16	 ;  D.2569, block
	cpc r15,r17	 ;  D.2569, block
	brne .L45	 ; ,
	ldi r24,0	 ;  D.2570
	rjmp .L43	 ; 
.L46:
	ldi r24,lo8(2)	 ;  D.2570,
.L43:
/* epilogue start */
	 ; SP += 3	 ; 
	pop __tmp_reg__
	pop __tmp_reg__
	pop __tmp_reg__
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	ret
	.size	EepromWriteBlock, .-EepromWriteBlock
	.section	.text.EepromReadBlock,"ax",@progbits
.global	EepromReadBlock
	.type	EepromReadBlock, @function
EepromReadBlock:
	push r12	 ; 
	push r13	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
	 ; SP -= 2	 ; 
	rcall .
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
/* prologue: function */
/* frame size = 2 */
/* stack size = 9 */
.L__stack_usage = 9
	movw r16,r22	 ;  block, block
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	movw r22,r28	 ; ,
	subi r22,-1	 ; ,
	sbci r23,-1	 ; ,
	call EepromBlockExists	 ; 
	mov r15,r24	 ;  D.2586,
	cpse r24,__zero_reg__	 ;  D.2586,
	rjmp .L52	 ; 
	movw r12,r16	 ;  D.2589, block
	ldi r24,32	 ; ,
	add r12,r24	 ;  D.2589,
	adc r13,__zero_reg__	 ;  D.2589
.L53:
	ldd r24,Y+1	 ;  D.2587, eepromAddr
	ldd r25,Y+2	 ;  D.2587, eepromAddr
	movw r18,r24	 ;  D.2587, D.2587
	subi r18,-1	 ;  D.2587,
	sbci r19,-1	 ;  D.2587,
	std Y+2,r19	 ;  eepromAddr, D.2587
	std Y+1,r18	 ;  eepromAddr, D.2587
	call ReadEeprom	 ; 
	movw r30,r16	 ; , block
	st Z+,r24	 ;  MEM[base: block_26, offset: 0B],
	movw r16,r30	 ;  block,
	cp r30,r12	 ;  block, D.2589
	cpc r31,r13	 ;  block, D.2589
	brne .L53	 ; ,
.L52:
	mov r24,r15	 ; , D.2586
/* epilogue start */
	 ; SP += 2	 ; 
	pop __tmp_reg__
	pop __tmp_reg__
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r13	 ; 
	pop r12	 ; 
	ret
	.size	EepromReadBlock, .-EepromReadBlock
	.section	.text.GetPrngNumber,"ax",@progbits
.global	GetPrngNumber
	.type	GetPrngNumber, @function
GetPrngNumber:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sbiw r24,0	 ;  seed,
	breq .L56	 ; ,
	sts prng_state.2312+1,r25	 ;  prng_state, seed
	sts prng_state.2312,r24	 ;  prng_state, seed
.L56:
	lds r18,prng_state.2312	 ;  D.2592, prng_state
	lds r19,prng_state.2312+1	 ;  D.2592, prng_state
	movw r20,r18	 ;  D.2592, D.2592
	lsr r21	 ;  D.2592
	ror r20	 ;  D.2592
	lsr r21	 ;  D.2592
	ror r20	 ;  D.2592
	movw r24,r18	 ;  D.2592, D.2592
	ldi r22,3	 ; ,
	1:
	lsr r25	 ;  D.2592
	ror r24	 ;  D.2592
	dec r22	 ; 
	brne 1b
	eor r24,r20	 ;  D.2592, D.2592
	eor r25,r21	 ;  D.2592, D.2592
	eor r24,r18	 ;  D.2592, D.2592
	eor r25,r19	 ;  D.2592, D.2592
	movw r20,r18	 ;  D.2592, D.2592
	ldi r23,5	 ; ,
	1:
	lsr r21	 ;  D.2592
	ror r20	 ;  D.2592
	dec r23	 ; 
	brne 1b
	eor r24,r20	 ;  D.2592, D.2592
	eor r25,r21	 ;  D.2592, D.2592
	clr r25	 ;  D.2592
	lsr r24	 ;  D.2592
	ror r25	 ;  D.2592
	clr r24	 ;  D.2592
	lsr r19	 ;  D.2592
	ror r18	 ;  D.2592
	or r24,r18	 ;  D.2592, D.2592
	or r25,r19	 ;  D.2592, D.2592
	sts prng_state.2312+1,r25	 ;  prng_state, D.2592
	sts prng_state.2312,r24	 ;  prng_state, D.2592
	ret
	.size	GetPrngNumber, .-GetPrngNumber
	.section	.bss.prng_state.2312,"aw",@nobits
	.type	prng_state.2312, @object
	.size	prng_state.2312, 2
prng_state.2312:
	.zero	2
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
.global	debug_port2
	.section	.rodata.debug_port2,"a",@progbits
	.type	debug_port2, @object
	.size	debug_port2, 2
debug_port2:
	.word	58
.global	debug_port1
	.section	.rodata.debug_port1,"a",@progbits
	.type	debug_port1, @object
	.size	debug_port1, 2
debug_port1:
	.word	57
.global	joypadsConnectionStatus
	.section	.bss.joypadsConnectionStatus,"aw",@nobits
	.type	joypadsConnectionStatus, @object
	.size	joypadsConnectionStatus, 1
joypadsConnectionStatus:
	.zero	1
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
