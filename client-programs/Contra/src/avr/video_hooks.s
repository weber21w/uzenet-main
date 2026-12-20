/* AVR assembly baseline derived from uzeboxVideoEngine.c.
 * GPL-3.0-or-later; normal builds assemble this source directly. */
	.file	"uzeboxVideoEngine.c"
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
 ;  /home/datastream/dev/uzebox-master/kernel/uzeboxVideoEngine.c
 ;  -mn-flash=1 -mno-skip-bug -mmcu=avr5
 ;  -auxbase-strip src/avr/video_hooks.s -Os -Wall -Wextra -std=gnu99
 ;  -fno-common -ffunction-sections -fdata-sections -fverbose-asm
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

	.section	.text.InitializeVideoMode,"ax",@progbits
.global	InitializeVideoMode
	.type	InitializeVideoMode, @function
InitializeVideoMode:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ret
	.size	InitializeVideoMode, .-InitializeVideoMode
	.section	.text.DisplayLogo,"ax",@progbits
.global	DisplayLogo
	.type	DisplayLogo, @function
DisplayLogo:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ret
	.size	DisplayLogo, .-DisplayLogo
	.section	.text.ClearVram,"ax",@progbits
.global	ClearVram
	.type	ClearVram, @function
ClearVram:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ret
	.size	ClearVram, .-ClearVram
	.section	.text.VideoModeVsync,"ax",@progbits
.global	VideoModeVsync
	.type	VideoModeVsync, @function
VideoModeVsync:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ret
	.size	VideoModeVsync, .-VideoModeVsync
	.section	.text.DrawMap,"ax",@progbits
.global	DrawMap
	.type	DrawMap, @function
DrawMap:
	push r7	 ; 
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
/* stack size = 13 */
.L__stack_usage = 13
	mov r9,r24	 ;  x, x
	mov r8,r22	 ;  y, y
	movw r30,r20	 ; , map
/* #APP */
 ;  43 "/home/datastream/dev/uzebox-master/kernel/uzeboxVideoEngine.c" 1
	lpm r14, Z	 ;  mapWidth
	
 ;  0 "" 2
/* #NOAPP */
	adiw r30,1	 ;  D.2734,
/* #APP */
 ;  44 "/home/datastream/dev/uzebox-master/kernel/uzeboxVideoEngine.c" 1
	lpm r15, Z	 ;  mapHeight
	
 ;  0 "" 2
/* #NOAPP */
	mov r10,r14	 ;  D.2735, mapWidth
	mov r11,__zero_reg__	 ;  D.2735
	movw r28,r20	 ;  ivtmp.100, map
	adiw r28,2	 ;  ivtmp.100,
	ldi r17,0	 ;  dy
.L6:
	cp r17,r15	 ;  dy, mapHeight
	breq .L11	 ; ,
	movw r12,r28	 ;  ivtmp.91, ivtmp.100
	ldi r16,0	 ;  dx
	mov r7,r17	 ;  D.2736, dy
	add r7,r8	 ;  D.2736, y
.L8:
	cp r16,r14	 ;  dx, mapWidth
	breq .L12	 ; ,
	movw r30,r12	 ; , ivtmp.91
/* #APP */
 ;  48 "/home/datastream/dev/uzebox-master/kernel/uzeboxVideoEngine.c" 1
	lpm r20, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	ldi r21,0	 ;  D.2737
	mov r22,r7	 ; , D.2736
	mov r24,r16	 ; , dx
	add r24,r9	 ; , x
	call SetTile	 ; 
	subi r16,lo8(-(1))	 ;  dx,
	ldi r31,-1	 ; ,
	sub r12,r31	 ;  ivtmp.91,
	sbc r13,r31	 ;  ivtmp.91,
	rjmp .L8	 ; 
.L12:
	subi r17,lo8(-(1))	 ;  dy,
	add r28,r10	 ;  ivtmp.100, D.2735
	adc r29,r11	 ;  ivtmp.100, D.2735
	rjmp .L6	 ; 
.L11:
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
	pop r7	 ; 
	ret
	.size	DrawMap, .-DrawMap
.global	DrawMap2
	.set	DrawMap2,DrawMap
	.section	.text.PrintLong,"ax",@progbits
.global	PrintLong
	.type	PrintLong, @function
PrintLong:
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
	mov r29,r22	 ;  y, y
	movw r12,r18	 ;  val, val
	movw r14,r20	 ;  val, val
	movw r16,r24	 ;  ivtmp.114, x
	ldi r28,0	 ;  i
	ldi r24,lo8(10)	 ; ,
	mov r8,r24	 ;  tmp83,
	mov r9,__zero_reg__	 ; 
	mov r10,__zero_reg__	 ; 
	mov r11,__zero_reg__	 ; 
.L17:
	cp r12,__zero_reg__	 ;  val
	cpc r13,__zero_reg__	 ;  val
	cpc r14,__zero_reg__	 ;  val
	cpc r15,__zero_reg__	 ;  val
	brne .L14	 ; ,
	cpse r28,__zero_reg__	 ;  i,
	rjmp .L15	 ; 
.L14:
	movw r24,r14	 ; , val
	movw r22,r12	 ; , val
	movw r20,r10	 ; , tmp83
	movw r18,r8	 ; , tmp83
	call __udivmodsi4
	ldi r20,lo8(16)	 ;  D.2756,
	add r20,r22	 ;  D.2756, D.2754
	rjmp .L19	 ; 
.L15:
	ldi r20,0	 ; 
.L19:
	mov r22,r29	 ; , y
	mov r24,r16	 ; , ivtmp.114
	call SetFont	 ; 
	movw r24,r14	 ; , val
	movw r22,r12	 ; , val
	movw r20,r10	 ; , tmp83
	movw r18,r8	 ; , tmp83
	call __udivmodsi4
	movw r12,r18	 ;  val,
	movw r14,r20	 ;  val,
	subi r28,lo8(-(1))	 ;  i,
	subi r16,1	 ;  ivtmp.114,
	sbc r17,__zero_reg__	 ;  ivtmp.114
	cpi r28,lo8(10)	 ;  i,
	brne .L17	 ; ,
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
	.size	PrintLong, .-PrintLong
	.section	.text.PrintByte,"ax",@progbits
.global	PrintByte
	.type	PrintByte, @function
PrintByte:
	push r13	 ; 
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 7 */
.L__stack_usage = 7
	mov r15,r22	 ;  y, y
	mov r16,r20	 ;  val, val
	mov r13,r18	 ;  zeropad, zeropad
	movw r28,r24	 ;  ivtmp.126, x
	ldi r17,0	 ;  i
	ldi r24,lo8(10)	 ; ,
	mov r14,r24	 ;  tmp88,
.L25:
	cpse r16,__zero_reg__	 ;  val,
	rjmp .L21	 ; 
	cpse r17,__zero_reg__	 ;  i,
	rjmp .L22	 ; 
.L21:
	mov r24,r16	 ; , val
	mov r22,r14	 ; , tmp88
	call __udivmodqi4
	ldi r20,lo8(16)	 ;  D.2772,
	add r20,r25	 ;  D.2772, c
	rjmp .L27	 ; 
.L22:
	tst r13	 ;  zeropad
	breq .L24	 ; ,
	ldi r20,lo8(16)	 ; ,
	rjmp .L27	 ; 
.L24:
	ldi r20,0	 ; 
.L27:
	mov r22,r15	 ; , y
	mov r24,r28	 ; ,
	call SetFont	 ; 
	mov r24,r16	 ; , val
	mov r22,r14	 ; , tmp88
	call __udivmodqi4
	mov r16,r24	 ;  val,
	subi r17,lo8(-(1))	 ;  i,
	sbiw r28,1	 ;  ivtmp.126,
	cpi r17,lo8(3)	 ;  i,
	brne .L25	 ; ,
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	ret
	.size	PrintByte, .-PrintByte
	.section	.text.PrintInt,"ax",@progbits
.global	PrintInt
	.type	PrintInt, @function
PrintInt:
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
/* stack size = 8 */
.L__stack_usage = 8
	mov r12,r24	 ;  x, x
	mov r29,r22	 ;  y, y
	movw r16,r20	 ;  val, val
	mov r13,r18	 ;  zeropad, zeropad
	ldi r28,0	 ;  i
	ldi r24,lo8(10)	 ; ,
	mov r14,r24	 ;  tmp100,
	mov r15,__zero_reg__	 ; 
.L33:
	mov r18,r12	 ;  D.2787, x
	sub r18,r28	 ;  D.2787, i
	cp r16,__zero_reg__	 ;  val
	cpc r17,__zero_reg__	 ;  val
	brne .L29	 ; ,
	cpse r28,__zero_reg__	 ;  i,
	rjmp .L30	 ; 
.L29:
	movw r24,r16	 ; , val
	movw r22,r14	 ; , tmp100
	call __udivmodhi4
	ldi r20,lo8(16)	 ;  D.2790,
	add r20,r24	 ;  D.2790, D.2788
	rjmp .L35	 ; 
.L30:
	tst r13	 ;  zeropad
	breq .L32	 ; ,
	ldi r20,lo8(16)	 ; ,
	rjmp .L35	 ; 
.L32:
	ldi r20,0	 ; 
.L35:
	mov r22,r29	 ; , y
	mov r24,r18	 ; , D.2787
	call SetFont	 ; 
	movw r24,r16	 ; , val
	movw r22,r14	 ; , tmp100
	call __udivmodhi4
	movw r16,r22	 ;  val,
	subi r28,lo8(-(1))	 ;  i,
	cpi r28,lo8(5)	 ;  i,
	brne .L33	 ; ,
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	ret
	.size	PrintInt, .-PrintInt
	.section	.text.PrintBinaryByte,"ax",@progbits
.global	PrintBinaryByte
	.type	PrintBinaryByte, @function
PrintBinaryByte:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	mov r17,r22	 ;  y, y
	mov r29,r20	 ;  byte, byte
	mov r28,r24	 ;  ivtmp.147, x
	ldi r16,lo8(8)	 ;  D.2804,
	add r16,r24	 ;  D.2804, ivtmp.147
.L39:
	sbrs r29,7	 ;  byte,
	rjmp .L37	 ; 
	ldi r20,lo8(17)	 ; ,
	rjmp .L41	 ; 
.L37:
	ldi r20,lo8(16)	 ; ,
.L41:
	mov r22,r17	 ; , y
	mov r24,r28	 ; , ivtmp.147
	call SetFont	 ; 
	lsl r29	 ;  byte
	subi r28,lo8(-(1))	 ;  ivtmp.147,
	cpse r28,r16	 ;  ivtmp.147, D.2804
	rjmp .L39	 ; 
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	PrintBinaryByte, .-PrintBinaryByte
	.section	.text.PrintHexByte,"ax",@progbits
.global	PrintHexByte
	.type	PrintHexByte, @function
PrintHexByte:
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	mov r29,r24	 ;  x, x
	mov r17,r22	 ;  y, y
	mov r28,r20	 ;  byte, byte
	swap r20	 ;  nibble
	andi r20,lo8(15)	 ;  nibble,
	cpi r20,lo8(10)	 ;  nibble,
	brsh .L43	 ; ,
	subi r20,lo8(-(16))	 ;  D.2807,
	rjmp .L46	 ; 
.L43:
	subi r20,lo8(-(23))	 ;  D.2807,
.L46:
	mov r22,r17	 ; , y
	mov r24,r29	 ; , x
	call SetFont	 ; 
	mov r20,r28	 ;  nibble, byte
	andi r20,lo8(15)	 ;  nibble,
	ldi r24,lo8(1)	 ;  D.2808,
	add r24,r29	 ;  D.2808, x
	cpi r20,lo8(10)	 ;  nibble,
	brsh .L45	 ; ,
	subi r20,lo8(-(16))	 ;  D.2807,
	rjmp .L47	 ; 
.L45:
	subi r20,lo8(-(23))	 ;  D.2807,
.L47:
	mov r22,r17	 ; , y
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	jmp SetFont	 ; 
	.size	PrintHexByte, .-PrintHexByte
	.section	.text.PrintHexInt,"ax",@progbits
.global	PrintHexInt
	.type	PrintHexInt, @function
PrintHexInt:
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	mov r28,r24	 ;  x, x
	mov r29,r22	 ;  y, y
	mov r17,r20	 ;  value, value
	mov r20,r21	 ;  value, value
	call PrintHexByte	 ; 
	mov r20,r17	 ; , value
	mov r22,r29	 ; , y
	ldi r24,lo8(2)	 ; ,
	add r24,r28	 ; , x
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	jmp PrintHexByte	 ; 
	.size	PrintHexInt, .-PrintHexInt
	.section	.text.PrintHexLong,"ax",@progbits
.global	PrintHexLong
	.type	PrintHexLong, @function
PrintHexLong:
	push r12	 ; 
	push r13	 ; 
	push r14	 ; 
	push r15	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	mov r28,r24	 ;  x, x
	mov r29,r22	 ;  y, y
	movw r12,r18	 ;  value, value
	movw r14,r20	 ;  value, value
	mov r20,r21	 ;  D.2818, value
	clr r21	 ;  D.2818
	clr r22	 ;  D.2818
	clr r23	 ;  D.2818
	mov r22,r29	 ; , y
	mov r24,r28	 ; , x
	call PrintHexByte	 ; 
	movw r20,r14	 ;  D.2818, value
	clr r22	 ;  D.2818
	clr r23	 ;  D.2818
	mov r22,r29	 ; , y
	ldi r24,lo8(2)	 ; ,
	add r24,r28	 ; , x
	call PrintHexByte	 ; 
	clr r23	 ;  D.2818
	mov r22,r15	 ;  D.2818, value
	mov r21,r14	 ;  D.2818, value
	mov r20,r13	 ;  D.2818, value
	mov r22,r29	 ; , y
	ldi r24,lo8(4)	 ; ,
	add r24,r28	 ; , x
	call PrintHexByte	 ; 
	mov r20,r12	 ; , value
	mov r22,r29	 ; , y
	ldi r24,lo8(6)	 ; ,
	add r24,r28	 ; , x
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	jmp PrintHexByte	 ; 
	.size	PrintHexLong, .-PrintHexLong
	.section	.text.Print,"ax",@progbits
.global	Print
	.type	Print, @function
Print:
	push r13	 ; 
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 7 */
.L__stack_usage = 7
	movw r14,r24	 ;  x, x
	mov r13,r22	 ;  y, y
	movw r16,r20	 ;  string, string
	movw r28,r24	 ;  ivtmp.160, x
.L52:
	movw r30,r28	 ;  D.2840, ivtmp.160
	sub r30,r14	 ;  D.2840, x
	sbc r31,r15	 ;  D.2840, x
	add r30,r16	 ;  D.2841, string
	adc r31,r17	 ;  D.2841, string
/* #APP */
 ;  242 "/home/datastream/dev/uzebox-master/kernel/uzeboxVideoEngine.c" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	tst r30	 ;  __result
	breq .L50	 ; ,
	andi r30,lo8(127)	 ;  D.2838,
	ldi r20,lo8(-32)	 ;  D.2838,
	add r20,r30	 ;  D.2838, D.2838
	mov r22,r13	 ; , y
	mov r24,r28	 ; ,
	call SetFont	 ; 
	adiw r28,1	 ;  ivtmp.160,
	rjmp .L52	 ; 
.L50:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	ret
	.size	Print, .-Print
	.section	.text.PrintRam,"ax",@progbits
.global	PrintRam
	.type	PrintRam, @function
PrintRam:
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	mov r15,r22	 ;  y, y
	movw r16,r24	 ;  ivtmp.176, x
	movw r28,r20	 ; ,
.L55:
	ld r20,Y+	 ;  D.2862, MEM[base: _24, offset: 0B]
	tst r20	 ;  D.2862
	breq .L53	 ; ,
	andi r20,lo8(127)	 ;  D.2863,
	subi r20,lo8(-(-32))	 ;  D.2863,
	mov r22,r15	 ; , y
	mov r24,r16	 ; , ivtmp.176
	call SetFont	 ; 
	subi r16,-1	 ;  ivtmp.176,
	sbci r17,-1	 ;  ivtmp.176,
	rjmp .L55	 ; 
.L53:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	ret
	.size	PrintRam, .-PrintRam
	.section	.text.PrintChar,"ax",@progbits
.global	PrintChar
	.type	PrintChar, @function
PrintChar:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	subi r20,lo8(-(-32))	 ;  D.2868,
	jmp SetFont	 ; 
	.size	PrintChar, .-PrintChar
	.section	.text.Fill,"ax",@progbits
.global	Fill
	.type	Fill, @function
Fill:
	push r6	 ; 
	push r7	 ; 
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
/* stack size = 14 */
.L__stack_usage = 14
	mov r6,r24	 ;  x, x
	mov r7,r22	 ;  y, y
	movw r12,r20	 ;  width, width
	movw r10,r18	 ;  height, height
	movw r8,r16	 ;  tile, tile
	ldi r28,0	 ;  cy
	ldi r29,0	 ;  cy
.L58:
	cp r28,r10	 ;  cy, height
	cpc r29,r11	 ;  cy, height
	brge .L57	 ; ,
	mov r14,__zero_reg__	 ;  cx
	mov r15,__zero_reg__	 ;  cx
	mov r17,r28	 ;  D.2884,
	add r17,r7	 ;  D.2884, y
.L61:
	cp r14,r12	 ;  cx, width
	cpc r15,r13	 ;  cx, width
	brge .L62	 ; ,
	movw r20,r8	 ; , tile
	mov r22,r17	 ; , D.2884
	mov r24,r6	 ; , x
	add r24,r14	 ; , cx
	call SetTile	 ; 
	ldi r24,-1	 ; ,
	sub r14,r24	 ;  cx,
	sbc r15,r24	 ;  cx,
	rjmp .L61	 ; 
.L62:
	adiw r28,1	 ;  cy,
	rjmp .L58	 ; 
.L57:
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
	pop r7	 ; 
	pop r6	 ; 
	ret
	.size	Fill, .-Fill
	.section	.text.FontFill,"ax",@progbits
.global	FontFill
	.type	FontFill, @function
FontFill:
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
	mov r8,r24	 ;  x, x
	mov r9,r22	 ;  y, y
	movw r12,r20	 ;  width, width
	movw r10,r18	 ;  height, height
	ldi r28,0	 ;  cy
	ldi r29,0	 ;  cy
	subi r16,lo8(-(-32))	 ;  D.2902,
.L64:
	cp r28,r10	 ;  cy, height
	cpc r29,r11	 ;  cy, height
	brge .L63	 ; ,
	mov r14,__zero_reg__	 ;  cx
	mov r15,__zero_reg__	 ;  cx
	mov r17,r28	 ;  D.2901,
	add r17,r9	 ;  D.2901, y
.L67:
	cp r14,r12	 ;  cx, width
	cpc r15,r13	 ;  cx, width
	brge .L68	 ; ,
	mov r20,r16	 ; , D.2902
	mov r22,r17	 ; , D.2901
	mov r24,r8	 ; , x
	add r24,r14	 ; , cx
	call SetFont	 ; 
	ldi r24,-1	 ; ,
	sub r14,r24	 ;  cx,
	sbc r15,r24	 ;  cx,
	rjmp .L67	 ; 
.L68:
	adiw r28,1	 ;  cy,
	rjmp .L64	 ; 
.L63:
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
	.size	FontFill, .-FontFill
	.section	.text.WaitVsync,"ax",@progbits
.global	WaitVsync
	.type	WaitVsync, @function
WaitVsync:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r16,r24	 ;  count, count
	ldi r28,0	 ;  i
	ldi r29,0	 ;  i
.L70:
	cp r28,r16	 ;  i, count
	cpc r29,r17	 ;  i, count
	brge .L75	 ; ,
.L73:
	call GetVsyncFlag	 ; 
	tst r24	 ; 
	breq .L73	 ; ,
	call ClearVsyncFlag	 ; 
	adiw r28,1	 ;  i,
	rjmp .L70	 ; 
.L75:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	WaitVsync, .-WaitVsync
	.section	.text.IsHsyncSafe,"ax",@progbits
.global	IsHsyncSafe
	.type	IsHsyncSafe, @function
IsHsyncSafe:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r20,r24	 ;  need, work_cycles
	subi r20,-96	 ;  need,
	sbci r21,-1	 ;  need,
	cpi r24,-96	 ;  work_cycles,
	sbci r25,-1	 ;  work_cycles,
	brsh .L81	 ; ,
	lds r24,sync_phase	 ;  D.2912, sync_phase
	tst r24	 ;  D.2912
	breq .L81	 ; ,
	lds r24,132	 ;  tcnt, MEM[(volatile uint16_t *)132B]
	lds r25,132+1	 ;  tcnt, MEM[(volatile uint16_t *)132B]
	cpi r24,27	 ;  tcnt,
	ldi r18,7	 ; ,
	cpc r25,r18	 ;  tcnt,
	brsh .L81	 ; ,
	ldi r18,lo8(27)	 ;  tmp51,
	ldi r19,lo8(7)	 ; ,
	sub r18,r24	 ;  D.2913, tcnt
	sbc r19,r25	 ;  D.2913, tcnt
	ldi r24,lo8(1)	 ;  D.2911,
	cp r20,r18	 ;  need, D.2913
	cpc r21,r19	 ;  need, D.2913
	brlo .L77	 ; ,
.L81:
	ldi r24,0	 ;  D.2911
.L77:
	ret
	.size	IsHsyncSafe, .-IsHsyncSafe
	.section	.text.WaitHsyncSafe,"ax",@progbits
.global	WaitHsyncSafe
	.type	WaitHsyncSafe, @function
WaitHsyncSafe:
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24	 ;  work_cycles, work_cycles
.L83:
	movw r24,r28	 ; , work_cycles
	call IsHsyncSafe	 ; 
	tst r24	 ; 
	breq .L83	 ; ,
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	ret
	.size	WaitHsyncSafe, .-WaitHsyncSafe
	.section	.text.IsVsyncSafe,"ax",@progbits
.global	IsVsyncSafe
	.type	IsVsyncSafe, @function
IsVsyncSafe:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r18,r24	 ;  need, work_cycles
	inc r19	 ;  need
	cp r24,__zero_reg__	 ;  work_cycles
	sbci r25,-1	 ;  work_cycles,
	brsh .L93	 ; ,
.L96:
	lds r24,sync_pulse	 ;  pulse1, sync_pulse
	lds r25,sync_phase	 ;  phase, sync_phase
	lds r22,132	 ;  tcnt, MEM[(volatile uint16_t *)132B]
	lds r23,132+1	 ;  tcnt, MEM[(volatile uint16_t *)132B]
	lds r20,sync_pulse	 ;  pulse2, sync_pulse
	cpse r24,r20	 ;  pulse1, pulse2
	rjmp .L96	 ; 
	tst r25	 ;  phase
	breq .L93	 ; ,
	tst r24	 ;  pulse1
	breq .L93	 ; ,
	cpi r22,27	 ;  tcnt,
	ldi r25,7	 ; ,
	cpc r23,r25	 ;  tcnt,
	brsh .L93	 ; ,
	ldi r20,lo8(27)	 ;  tmp56,
	ldi r21,lo8(7)	 ; ,
	sub r20,r22	 ;  remain, tcnt
	sbc r21,r23	 ;  remain, tcnt
	cp r18,r20	 ;  need, remain
	cpc r19,r21	 ;  need, remain
	brlo .L95	 ; ,
	subi r24,lo8(-(-1))	 ;  full_lines,
	cpi r24,lo8(37)	 ;  full_lines,
	brsh .L95	 ; ,
	sub r18,r20	 ;  need, remain
	sbc r19,r21	 ;  need, remain
	ldi r22,lo8(28)	 ;  tmp60,
	ldi r23,lo8(7)	 ; ,
	mul r24,r22	 ;  full_lines, tmp60
	movw r20,r0	 ;  D.2920
	mul r24,r23	 ;  full_lines, tmp60
	add r21,r0	 ;  D.2920
	clr __zero_reg__
	ldi r24,lo8(1)	 ;  D.2919,
	cp r18,r20	 ;  need, D.2920
	cpc r19,r21	 ;  need, D.2920
	brlo .L87	 ; ,
.L93:
	ldi r24,0	 ;  D.2919
	ret
.L95:
	ldi r24,lo8(1)	 ;  D.2919,
.L87:
	ret
	.size	IsVsyncSafe, .-IsVsyncSafe
	.section	.text.WaitVsyncSafe,"ax",@progbits
.global	WaitVsyncSafe
	.type	WaitVsyncSafe, @function
WaitVsyncSafe:
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24	 ;  work_cycles, work_cycles
.L99:
	movw r24,r28	 ; , work_cycles
	call IsVsyncSafe	 ; 
	tst r24	 ; 
	breq .L99	 ; ,
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	ret
	.size	WaitVsyncSafe, .-WaitVsyncSafe
	.section	.text.doFade,"ax",@progbits
.global	doFade
	.type	doFade, @function
doFade:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts fadeSpeed,r24	 ;  fadeSpeed, speed
	sts currFadeFrame,__zero_reg__	 ;  currFadeFrame,
	ldi r24,lo8(1)	 ;  tmp45,
	sts fadeActive,r24	 ;  fadeActive, tmp45
	tst r22	 ;  blocking
	breq .L102	 ; ,
.L107:
	lds r24,fadeActive	 ;  D.2928, fadeActive
	cpse r24,__zero_reg__	 ;  D.2928,
	rjmp .L107	 ; 
.L102:
	ret
	.size	doFade, .-doFade
	.section	.text.FadeIn,"ax",@progbits
.global	FadeIn
	.type	FadeIn, @function
FadeIn:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cpse r24,__zero_reg__	 ;  speed,
	rjmp .L111	 ; 
	ldi r24,lo8(-1)	 ;  tmp45,
	out 0x7,r24	 ;  MEM[(volatile uint8_t *)39B], tmp45
	ret
.L111:
	ldi r25,lo8(1)	 ;  tmp46,
	sts fadeStep,r25	 ;  fadeStep, tmp46
	sts fadeDir,r25	 ;  fadeDir, tmp46
	jmp doFade	 ; 
	.size	FadeIn, .-FadeIn
	.section	.text.FadeOut,"ax",@progbits
.global	FadeOut
	.type	FadeOut, @function
FadeOut:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cpse r24,__zero_reg__	 ;  speed,
	rjmp .L115	 ; 
	out 0x7,__zero_reg__	 ;  MEM[(volatile uint8_t *)39B],
	ret
.L115:
	ldi r25,lo8(12)	 ;  tmp45,
	sts fadeStep,r25	 ;  fadeStep, tmp45
	ldi r25,lo8(-1)	 ;  tmp46,
	sts fadeDir,r25	 ;  fadeDir, tmp46
	jmp doFade	 ; 
	.size	FadeOut, .-FadeOut
	.section	.text.ProcessFading,"ax",@progbits
.global	ProcessFading
	.type	ProcessFading, @function
ProcessFading:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,fadeActive	 ;  D.2935, fadeActive
	tst r24	 ;  D.2935
	breq .L118	 ; ,
	lds r24,currFadeFrame	 ;  D.2936, currFadeFrame
	cpse r24,__zero_reg__	 ;  D.2936,
	rjmp .L121	 ; 
	lds r24,fadeSpeed	 ;  fadeSpeed, fadeSpeed
	sts currFadeFrame,r24	 ;  currFadeFrame, fadeSpeed
	lds r30,fadeStep	 ;  fadeStep, fadeStep
	ldi r31,0	 ;  D.2937
	subi r30,lo8(-(fader-1))	 ;  D.2938,
	sbci r31,hi8(-(fader-1))	 ;  D.2938,
/* #APP */
 ;  480 "/home/datastream/dev/uzebox-master/kernel/uzeboxVideoEngine.c" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	out 0x7,r30	 ;  MEM[(volatile uint8_t *)39B], __result
	lds r25,fadeStep	 ;  fadeStep, fadeStep
	lds r24,fadeDir	 ;  fadeDir, fadeDir
	add r24,r25	 ;  D.2936, fadeStep
	sts fadeStep,r24	 ;  fadeStep, D.2936
	tst r24	 ;  D.2936
	breq .L122	 ; ,
	cpi r24,lo8(13)	 ;  D.2936,
	brne .L118	 ; ,
.L122:
	sts fadeActive,__zero_reg__	 ;  fadeActive,
	ret
.L121:
	subi r24,lo8(-(-1))	 ;  D.2936,
	sts currFadeFrame,r24	 ;  currFadeFrame, D.2936
.L118:
	ret
	.size	ProcessFading, .-ProcessFading
.global	fadeActive
	.section	.bss.fadeActive,"aw",@nobits
	.type	fadeActive, @object
	.size	fadeActive, 1
fadeActive:
	.zero	1
.global	fadeDir
	.section	.bss.fadeDir,"aw",@nobits
	.type	fadeDir, @object
	.size	fadeDir, 1
fadeDir:
	.zero	1
.global	currFadeFrame
	.section	.bss.currFadeFrame,"aw",@nobits
	.type	currFadeFrame, @object
	.size	currFadeFrame, 1
currFadeFrame:
	.zero	1
.global	fadeSpeed
	.section	.bss.fadeSpeed,"aw",@nobits
	.type	fadeSpeed, @object
	.size	fadeSpeed, 1
fadeSpeed:
	.zero	1
.global	fadeStep
	.section	.bss.fadeStep,"aw",@nobits
	.type	fadeStep, @object
	.size	fadeStep, 1
fadeStep:
	.zero	1
.global	fader
	.section	.progmem.data.fader,"a",@progbits
	.type	fader, @object
	.size	fader, 12
fader:
	.byte	0
	.byte	64
	.byte	-120
	.byte	-111
	.byte	-46
	.byte	-28
	.byte	-83
	.byte	-75
	.byte	-74
	.byte	-66
	.byte	-65
	.byte	-1
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
