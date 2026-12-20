/* AVR assembly baseline derived from src/audio/2a03.c.
 * GPL-3.0-or-later; normal builds assemble this source directly. */
	.file	"2a03.c"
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
 ;  /home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c
 ;  -mn-flash=1 -mno-skip-bug -mmcu=avr5 -auxbase-strip src/avr/audio.s -Os
 ;  -Wall -Wextra -std=gnu99 -fno-common -ffunction-sections
 ;  -fdata-sections -fverbose-asm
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

	.section	.text.ApuRefreshHotAmps,"ax",@progbits
	.type	ApuRefreshHotAmps, @function
ApuRefreshHotAmps:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r25,ApuPulse1Ctrl	 ;  D.2522, ApuPulse1Ctrl
	mov r24,r25	 ;  D.2523, D.2522
	andi r24,lo8(-64)	 ;  D.2523,
	cpi r24,lo8(64)	 ;  D.2523,
	breq .L5	 ; ,
	cpi r24,lo8(-128)	 ;  D.2523,
	breq .L5	 ; ,
	tst r24	 ;  D.2523
	breq .L16	 ; ,
	ldi r24,lo8(-64)	 ;  D.2523,
	rjmp .L5	 ; 
.L16:
	ldi r24,lo8(32)	 ;  D.2523,
.L5:
	sts ApuPulse1DutyLimit,r24	 ;  ApuPulse1DutyLimit, D.2523
	lds r24,ApuPulse2Ctrl	 ;  D.2522, ApuPulse2Ctrl
	mov r18,r24	 ;  D.2523, D.2522
	andi r18,lo8(-64)	 ;  D.2523,
	cpi r18,lo8(64)	 ;  D.2523,
	breq .L9	 ; ,
	cpi r18,lo8(-128)	 ;  D.2523,
	breq .L9	 ; ,
	tst r18	 ;  D.2523
	breq .L17	 ; ,
	ldi r18,lo8(-64)	 ;  D.2523,
	rjmp .L9	 ; 
.L17:
	ldi r18,lo8(32)	 ;  D.2523,
.L9:
	sts ApuPulse2DutyLimit,r18	 ;  ApuPulse2DutyLimit, D.2523
	lds r18,ApuStatus	 ;  D.2522, ApuStatus
	sbrs r18,0	 ;  D.2522,
	rjmp .L18	 ; 
	andi r25,lo8(15)	 ;  amp,
	lsl r25	 ;  D.2521
	rjmp .L10	 ; 
.L18:
	ldi r25,0	 ;  D.2521
.L10:
	sts ApuPulse1Amp,r25	 ;  ApuPulse1Amp, D.2521
	lds r25,ApuStatus	 ;  D.2522, ApuStatus
	sbrs r25,1	 ;  D.2522,
	rjmp .L19	 ; 
	andi r24,lo8(15)	 ;  amp,
	lsl r24	 ;  D.2521
	rjmp .L11	 ; 
.L19:
	ldi r24,0	 ;  D.2521
.L11:
	sts ApuPulse2Amp,r24	 ;  ApuPulse2Amp, D.2521
	lds r24,ApuStatus	 ;  D.2522, ApuStatus
	sbrs r24,2	 ;  D.2522,
	rjmp .L21	 ; 
	lds r24,ApuTriLinear	 ;  ApuTriLinear, ApuTriLinear
	andi r24,lo8(127)	 ;  D.2522,
	breq .L21	 ; ,
	ldi r24,lo8(12)	 ;  D.2521,
	rjmp .L12	 ; 
.L21:
	ldi r24,0	 ;  D.2521
.L12:
	sts ApuTriBaseAmp,r24	 ;  ApuTriBaseAmp, D.2521
	lds r24,ApuTriGateFrames	 ;  D.2522, ApuTriGateFrames
	tst r24	 ;  D.2522
	breq .L22	 ; ,
	lds r24,ApuTriBaseAmp	 ;  D.2521, ApuTriBaseAmp
	rjmp .L13	 ; 
.L22:
	ldi r24,0	 ;  D.2521
.L13:
	sts ApuTriAmp,r24	 ;  ApuTriAmp, D.2521
	lds r24,ApuStatus	 ;  D.2522, ApuStatus
	sbrs r24,3	 ;  D.2522,
	rjmp .L23	 ; 
	lds r24,ApuNoiseCtrl	 ;  ApuNoiseCtrl, ApuNoiseCtrl
	andi r24,lo8(15)	 ;  amp,
	lsr r24	 ;  D.2521
	lsr r24	 ;  D.2521
	rjmp .L14	 ; 
.L23:
	ldi r24,0	 ;  D.2521
.L14:
	sts ApuNoiseBaseAmp,r24	 ;  ApuNoiseBaseAmp, D.2521
	lds r24,ApuNoiseGateFrames	 ;  D.2522, ApuNoiseGateFrames
	tst r24	 ;  D.2522
	breq .L24	 ; ,
	lds r24,ApuNoiseBaseAmp	 ;  D.2521, ApuNoiseBaseAmp
	rjmp .L15	 ; 
.L24:
	ldi r24,0	 ;  D.2521
.L15:
	sts ApuNoiseAmp,r24	 ;  ApuNoiseAmp, D.2521
	ret
	.size	ApuRefreshHotAmps, .-ApuRefreshHotAmps
	.section	.text.ApuSetTriangleGate,"ax",@progbits
.global	ApuSetTriangleGate
	.type	ApuSetTriangleGate, @function
ApuSetTriangleGate:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts ApuTriGateFrames,r24	 ;  ApuTriGateFrames, frames
	tst r24	 ;  frames
	breq .L40	 ; ,
	lds r24,ApuTriBaseAmp	 ;  D.2526, ApuTriBaseAmp
	rjmp .L39	 ; 
.L40:
	ldi r24,0	 ;  D.2526
.L39:
	sts ApuTriAmp,r24	 ;  ApuTriAmp, D.2526
	ret
	.size	ApuSetTriangleGate, .-ApuSetTriangleGate
	.section	.text.ApuFrameTick,"ax",@progbits
.global	ApuFrameTick
	.type	ApuFrameTick, @function
ApuFrameTick:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,ApuTriGateFrames	 ;  D.2530, ApuTriGateFrames
	tst r24	 ;  D.2530
	breq .L42	 ; ,
	lds r24,ApuTriGateFrames	 ;  D.2530, ApuTriGateFrames
	cpi r24,lo8(2)	 ;  D.2530,
	brsh .L43	 ; ,
	sts ApuTriGateFrames,__zero_reg__	 ;  ApuTriGateFrames,
	sts ApuTriAmp,__zero_reg__	 ;  ApuTriAmp,
	rjmp .L42	 ; 
.L43:
	lds r24,ApuTriGateFrames	 ;  D.2530, ApuTriGateFrames
	subi r24,lo8(-(-1))	 ;  D.2530,
	sts ApuTriGateFrames,r24	 ;  ApuTriGateFrames, D.2530
	lds r24,ApuTriBaseAmp	 ;  D.2530, ApuTriBaseAmp
	sts ApuTriAmp,r24	 ;  ApuTriAmp, D.2530
.L42:
	lds r24,ApuNoiseGateFrames	 ;  D.2530, ApuNoiseGateFrames
	tst r24	 ;  D.2530
	breq .L41	 ; ,
	lds r24,ApuNoiseGateFrames	 ;  D.2530, ApuNoiseGateFrames
	subi r24,lo8(-(-1))	 ;  D.2530,
	sts ApuNoiseGateFrames,r24	 ;  ApuNoiseGateFrames, D.2530
	lds r24,ApuNoiseGateFrames	 ;  D.2530, ApuNoiseGateFrames
	tst r24	 ;  D.2530
	breq .L46	 ; ,
	lds r24,ApuNoiseBaseAmp	 ;  D.2529, ApuNoiseBaseAmp
	rjmp .L45	 ; 
.L46:
	ldi r24,0	 ;  D.2529
.L45:
	sts ApuNoiseAmp,r24	 ;  ApuNoiseAmp, D.2529
.L41:
	ret
	.size	ApuFrameTick, .-ApuFrameTick
	.section	.text.ApuSilence,"ax",@progbits
.global	ApuSilence
	.type	ApuSilence, @function
ApuSilence:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(-128)	 ;  tmp42,
	sts ApuLastSample,r24	 ;  ApuLastSample, tmp42
	sts ApuStatus,__zero_reg__	 ;  ApuStatus,
	sts ApuPulse1Amp,__zero_reg__	 ;  ApuPulse1Amp,
	sts ApuPulse2Amp,__zero_reg__	 ;  ApuPulse2Amp,
	sts ApuPulse1DutyLimit,r24	 ;  ApuPulse1DutyLimit, tmp42
	sts ApuPulse2DutyLimit,r24	 ;  ApuPulse2DutyLimit, tmp42
	sts ApuTriAmp,__zero_reg__	 ;  ApuTriAmp,
	sts ApuTriBaseAmp,__zero_reg__	 ;  ApuTriBaseAmp,
	sts ApuTriGateFrames,__zero_reg__	 ;  ApuTriGateFrames,
	sts ApuNoiseAmp,__zero_reg__	 ;  ApuNoiseAmp,
	sts ApuNoiseBaseAmp,__zero_reg__	 ;  ApuNoiseBaseAmp,
	sts ApuNoiseGateFrames,__zero_reg__	 ;  ApuNoiseGateFrames,
	ret
	.size	ApuSilence, .-ApuSilence
	.section	.text.ApuReset,"ax",@progbits
.global	ApuReset
	.type	ApuReset, @function
ApuReset:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts ApuPulse1Ctrl,__zero_reg__	 ;  ApuPulse1Ctrl,
	sts ApuPulse2Ctrl,__zero_reg__	 ;  ApuPulse2Ctrl,
	sts ApuTriLinear,__zero_reg__	 ;  ApuTriLinear,
	sts ApuNoiseCtrl,__zero_reg__	 ;  ApuNoiseCtrl,
	sts ApuPulse1Timer+1,__zero_reg__	 ;  ApuPulse1Timer,
	sts ApuPulse1Timer,__zero_reg__	 ;  ApuPulse1Timer,
	sts ApuPulse2Timer+1,__zero_reg__	 ;  ApuPulse2Timer,
	sts ApuPulse2Timer,__zero_reg__	 ;  ApuPulse2Timer,
	sts ApuTriTimer+1,__zero_reg__	 ;  ApuTriTimer,
	sts ApuTriTimer,__zero_reg__	 ;  ApuTriTimer,
	sts ApuPulse1PhaseLo,__zero_reg__	 ;  ApuPulse1PhaseLo,
	sts ApuPulse1PhaseHi,__zero_reg__	 ;  ApuPulse1PhaseHi,
	sts ApuPulse1StepLo,__zero_reg__	 ;  ApuPulse1StepLo,
	sts ApuPulse1StepHi,__zero_reg__	 ;  ApuPulse1StepHi,
	sts ApuPulse2PhaseLo,__zero_reg__	 ;  ApuPulse2PhaseLo,
	sts ApuPulse2PhaseHi,__zero_reg__	 ;  ApuPulse2PhaseHi,
	sts ApuPulse2StepLo,__zero_reg__	 ;  ApuPulse2StepLo,
	sts ApuPulse2StepHi,__zero_reg__	 ;  ApuPulse2StepHi,
	sts ApuTriPhaseLo,__zero_reg__	 ;  ApuTriPhaseLo,
	sts ApuTriPhaseHi,__zero_reg__	 ;  ApuTriPhaseHi,
	sts ApuTriStepLo,__zero_reg__	 ;  ApuTriStepLo,
	sts ApuTriStepHi,__zero_reg__	 ;  ApuTriStepHi,
	ldi r24,lo8(1)	 ;  tmp42,
	ldi r25,0	 ; 
	sts ApuNoiseLfsr+1,r25	 ;  ApuNoiseLfsr, tmp42
	sts ApuNoiseLfsr,r24	 ;  ApuNoiseLfsr, tmp42
	sts ApuNoiseDivider+1,r25	 ;  ApuNoiseDivider, tmp42
	sts ApuNoiseDivider,r24	 ;  ApuNoiseDivider, tmp42
	sts ApuNoiseReload+1,r25	 ;  ApuNoiseReload, tmp42
	sts ApuNoiseReload,r24	 ;  ApuNoiseReload, tmp42
	sts ApuNoiseMode,__zero_reg__	 ;  ApuNoiseMode,
	sts ApuNoiseDivider8,r24	 ;  ApuNoiseDivider8, tmp45
	sts ApuNoiseReload8,r24	 ;  ApuNoiseReload8, tmp45
	jmp ApuSilence	 ; 
	.size	ApuReset, .-ApuReset
	.section	.text.ApuWrite,"ax",@progbits
.global	ApuWrite
	.type	ApuWrite, @function
ApuWrite:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r18,r24	 ;  D.2600, addr
	subi r19,64	 ;  D.2600,
	cpi r18,24	 ;  D.2600,
	cpc r19,__zero_reg__	 ;  D.2600
	brlo .+2	 ; 
	rjmp .L55	 ; 
	clr r25	 ;  D.2601
	cpi r24,22	 ;  D.2601,
	cpc r25,__zero_reg__	 ;  D.2601
	brlo .+2	 ; 
	rjmp .L55	 ; 
	movw r30,r24	 ;  tmp168, D.2601
	subi r30,lo8(-(gs(.L59)))	 ;  tmp168,
	sbci r31,hi8(-(gs(.L59)))	 ;  tmp168,
	jmp __tablejump2__
	.section	.progmem.gcc_sw_table.ApuWrite,"a",@progbits
	.p2align	1
.L59:
	.word gs(.L58)
	.word gs(.L55)
	.word gs(.L60)
	.word gs(.L61)
	.word gs(.L62)
	.word gs(.L55)
	.word gs(.L63)
	.word gs(.L64)
	.word gs(.L65)
	.word gs(.L55)
	.word gs(.L66)
	.word gs(.L67)
	.word gs(.L68)
	.word gs(.L55)
	.word gs(.L69)
	.word gs(.L70)
	.word gs(.L55)
	.word gs(.L55)
	.word gs(.L55)
	.word gs(.L55)
	.word gs(.L55)
	.word gs(.L71)
	.section	.text.ApuWrite
.L58:
	sts ApuPulse1Ctrl,r22	 ;  ApuPulse1Ctrl, val
	rjmp .L95	 ; 
.L60:
	lds r18,ApuPulse1Timer	 ;  ApuPulse1Timer, ApuPulse1Timer
	lds r19,ApuPulse1Timer+1	 ;  ApuPulse1Timer, ApuPulse1Timer
	clr r18	 ;  D.2600
	andi r19,7	 ;  D.2600,
	or r18,r22	 ;  D.2600, val
	sts ApuPulse1Timer+1,r19	 ;  ApuPulse1Timer, D.2600
	sts ApuPulse1Timer,r18	 ;  ApuPulse1Timer, D.2600
	cpi r18,8	 ;  D.2600,
	cpc r19,__zero_reg__	 ;  D.2600
	brlo .L83	 ; ,
	subi r18,-1	 ;  denom,
	sbci r19,-1	 ;  denom,
	movw r22,r18	 ;  D.2600, denom
	lsr r23	 ;  D.2600
	ror r22	 ;  D.2600
	movw r24,r22	 ;  D.2607, D.2600
	ldi r26,0	 ;  D.2607
	ldi r27,0	 ;  D.2607
	movw r22,r24	 ;  D.2607, D.2607
	movw r24,r26	 ;  D.2607, D.2607
	subi r22,-8	 ;  D.2607,
	sbci r23,-29	 ;  D.2607,
	sbci r24,-8	 ;  D.2607,
	sbci r25,-1	 ;  D.2607,
	ldi r20,0	 ;  D.2607
	ldi r21,0	 ;  D.2607
	call __udivmodsi4
	rjmp .L72	 ; 
.L83:
	ldi r18,0	 ;  D.2601
	ldi r19,0	 ;  D.2601
.L72:
	in r24,__SREG__	 ;  sreg, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  166 "/home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuPulse1StepLo,r18	 ;  ApuPulse1StepLo, D.2601
	sts ApuPulse1StepHi,r19	 ;  ApuPulse1StepHi, D.2601
	rjmp .L96	 ; 
.L61:
	lds r18,ApuPulse1Timer	 ;  ApuPulse1Timer, ApuPulse1Timer
	andi r22,lo8(7)	 ;  D.2602,
	ldi r19,0	 ;  D.2600
	or r19,r22	 ;  D.2600, D.2602
	sts ApuPulse1Timer+1,r19	 ;  ApuPulse1Timer, D.2600
	sts ApuPulse1Timer,r18	 ;  ApuPulse1Timer, D.2600
	cpi r18,8	 ;  D.2600,
	cpc r19,__zero_reg__	 ;  D.2600
	brlo .L84	 ; ,
	subi r18,-1	 ;  denom,
	sbci r19,-1	 ;  denom,
	movw r22,r18	 ;  D.2600, denom
	lsr r23	 ;  D.2600
	ror r22	 ;  D.2600
	movw r24,r22	 ;  D.2607, D.2600
	ldi r26,0	 ;  D.2607
	ldi r27,0	 ;  D.2607
	movw r22,r24	 ;  D.2607, D.2607
	movw r24,r26	 ;  D.2607, D.2607
	subi r22,-8	 ;  D.2607,
	sbci r23,-29	 ;  D.2607,
	sbci r24,-8	 ;  D.2607,
	sbci r25,-1	 ;  D.2607,
	ldi r20,0	 ;  D.2607
	ldi r21,0	 ;  D.2607
	call __udivmodsi4
	rjmp .L73	 ; 
.L84:
	ldi r18,0	 ;  D.2601
	ldi r19,0	 ;  D.2601
.L73:
	in r24,__SREG__	 ;  sreg, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  177 "/home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuPulse1StepLo,r18	 ;  ApuPulse1StepLo, D.2601
	sts ApuPulse1StepHi,r19	 ;  ApuPulse1StepHi, D.2601
	sts ApuPulse1PhaseLo,__zero_reg__	 ;  ApuPulse1PhaseLo,
	sts ApuPulse1PhaseHi,__zero_reg__	 ;  ApuPulse1PhaseHi,
	rjmp .L96	 ; 
.L62:
	sts ApuPulse2Ctrl,r22	 ;  ApuPulse2Ctrl, val
	rjmp .L95	 ; 
.L63:
	lds r18,ApuPulse2Timer	 ;  ApuPulse2Timer, ApuPulse2Timer
	lds r19,ApuPulse2Timer+1	 ;  ApuPulse2Timer, ApuPulse2Timer
	clr r18	 ;  D.2600
	andi r19,7	 ;  D.2600,
	or r18,r22	 ;  D.2600, val
	sts ApuPulse2Timer+1,r19	 ;  ApuPulse2Timer, D.2600
	sts ApuPulse2Timer,r18	 ;  ApuPulse2Timer, D.2600
	cpi r18,8	 ;  D.2600,
	cpc r19,__zero_reg__	 ;  D.2600
	brlo .L85	 ; ,
	subi r18,-1	 ;  denom,
	sbci r19,-1	 ;  denom,
	movw r22,r18	 ;  D.2600, denom
	lsr r23	 ;  D.2600
	ror r22	 ;  D.2600
	movw r24,r22	 ;  D.2607, D.2600
	ldi r26,0	 ;  D.2607
	ldi r27,0	 ;  D.2607
	movw r22,r24	 ;  D.2607, D.2607
	movw r24,r26	 ;  D.2607, D.2607
	subi r22,-8	 ;  D.2607,
	sbci r23,-29	 ;  D.2607,
	sbci r24,-8	 ;  D.2607,
	sbci r25,-1	 ;  D.2607,
	ldi r20,0	 ;  D.2607
	ldi r21,0	 ;  D.2607
	call __udivmodsi4
	rjmp .L74	 ; 
.L85:
	ldi r18,0	 ;  D.2601
	ldi r19,0	 ;  D.2601
.L74:
	in r24,__SREG__	 ;  sreg, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  166 "/home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuPulse2StepLo,r18	 ;  ApuPulse2StepLo, D.2601
	sts ApuPulse2StepHi,r19	 ;  ApuPulse2StepHi, D.2601
	rjmp .L96	 ; 
.L64:
	lds r18,ApuPulse2Timer	 ;  ApuPulse2Timer, ApuPulse2Timer
	andi r22,lo8(7)	 ;  D.2602,
	ldi r19,0	 ;  D.2600
	or r19,r22	 ;  D.2600, D.2602
	sts ApuPulse2Timer+1,r19	 ;  ApuPulse2Timer, D.2600
	sts ApuPulse2Timer,r18	 ;  ApuPulse2Timer, D.2600
	cpi r18,8	 ;  D.2600,
	cpc r19,__zero_reg__	 ;  D.2600
	brlo .L86	 ; ,
	subi r18,-1	 ;  denom,
	sbci r19,-1	 ;  denom,
	movw r22,r18	 ;  D.2600, denom
	lsr r23	 ;  D.2600
	ror r22	 ;  D.2600
	movw r24,r22	 ;  D.2607, D.2600
	ldi r26,0	 ;  D.2607
	ldi r27,0	 ;  D.2607
	movw r22,r24	 ;  D.2607, D.2607
	movw r24,r26	 ;  D.2607, D.2607
	subi r22,-8	 ;  D.2607,
	sbci r23,-29	 ;  D.2607,
	sbci r24,-8	 ;  D.2607,
	sbci r25,-1	 ;  D.2607,
	ldi r20,0	 ;  D.2607
	ldi r21,0	 ;  D.2607
	call __udivmodsi4
	rjmp .L75	 ; 
.L86:
	ldi r18,0	 ;  D.2601
	ldi r19,0	 ;  D.2601
.L75:
	in r24,__SREG__	 ;  sreg, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  177 "/home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuPulse2StepLo,r18	 ;  ApuPulse2StepLo, D.2601
	sts ApuPulse2StepHi,r19	 ;  ApuPulse2StepHi, D.2601
	sts ApuPulse2PhaseLo,__zero_reg__	 ;  ApuPulse2PhaseLo,
	sts ApuPulse2PhaseHi,__zero_reg__	 ;  ApuPulse2PhaseHi,
	rjmp .L96	 ; 
.L65:
	sts ApuTriLinear,r22	 ;  ApuTriLinear, val
	andi r22,lo8(127)	 ;  D.2602,
	breq .+2	 ; 
	rjmp .L95	 ; 
	sts ApuTriGateFrames,__zero_reg__	 ;  ApuTriGateFrames,
	rjmp .L95	 ; 
.L66:
	lds r18,ApuTriTimer	 ;  ApuTriTimer, ApuTriTimer
	lds r19,ApuTriTimer+1	 ;  ApuTriTimer, ApuTriTimer
	clr r18	 ;  D.2600
	andi r19,7	 ;  D.2600,
	or r18,r22	 ;  D.2600, val
	sts ApuTriTimer+1,r19	 ;  ApuTriTimer, D.2600
	sts ApuTriTimer,r18	 ;  ApuTriTimer, D.2600
	cpi r18,8	 ;  D.2600,
	cpc r19,__zero_reg__	 ;  D.2600
	brlo .L87	 ; ,
	subi r18,-1	 ;  denom,
	sbci r19,-1	 ;  denom,
	movw r22,r18	 ;  D.2600, denom
	lsr r23	 ;  D.2600
	ror r22	 ;  D.2600
	movw r24,r22	 ;  D.2607, D.2600
	ldi r26,0	 ;  D.2607
	ldi r27,0	 ;  D.2607
	movw r22,r24	 ;  D.2607, D.2607
	movw r24,r26	 ;  D.2607, D.2607
	subi r22,-4	 ;  D.2607,
	sbci r23,113	 ;  D.2607,
	sbci r24,-4	 ;  D.2607,
	sbci r25,-1	 ;  D.2607,
	ldi r20,0	 ;  D.2607
	ldi r21,0	 ;  D.2607
	call __udivmodsi4
	rjmp .L78	 ; 
.L87:
	ldi r18,0	 ;  D.2601
	ldi r19,0	 ;  D.2601
.L78:
	in r24,__SREG__	 ;  sreg, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  166 "/home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuTriStepLo,r18	 ;  ApuTriStepLo, D.2601
	sts ApuTriStepHi,r19	 ;  ApuTriStepHi, D.2601
.L96:
	out __SREG__,r24	 ; , sreg
	ret
.L67:
	lds r18,ApuTriTimer	 ;  ApuTriTimer, ApuTriTimer
	andi r22,lo8(7)	 ;  D.2602,
	ldi r19,0	 ;  D.2600
	or r19,r22	 ;  D.2600, D.2602
	sts ApuTriTimer+1,r19	 ;  ApuTriTimer, D.2600
	sts ApuTriTimer,r18	 ;  ApuTriTimer, D.2600
	cpi r18,8	 ;  D.2600,
	cpc r19,__zero_reg__	 ;  D.2600
	brlo .L88	 ; ,
	subi r18,-1	 ;  denom,
	sbci r19,-1	 ;  denom,
	movw r22,r18	 ;  D.2600, denom
	lsr r23	 ;  D.2600
	ror r22	 ;  D.2600
	movw r24,r22	 ;  D.2607, D.2600
	ldi r26,0	 ;  D.2607
	ldi r27,0	 ;  D.2607
	movw r22,r24	 ;  D.2607, D.2607
	movw r24,r26	 ;  D.2607, D.2607
	subi r22,-4	 ;  D.2607,
	sbci r23,113	 ;  D.2607,
	sbci r24,-4	 ;  D.2607,
	sbci r25,-1	 ;  D.2607,
	ldi r20,0	 ;  D.2607
	ldi r21,0	 ;  D.2607
	call __udivmodsi4
	rjmp .L79	 ; 
.L88:
	ldi r18,0	 ;  D.2601
	ldi r19,0	 ;  D.2601
.L79:
	in r24,__SREG__	 ;  sreg, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  177 "/home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuTriStepLo,r18	 ;  ApuTriStepLo, D.2601
	sts ApuTriStepHi,r19	 ;  ApuTriStepHi, D.2601
	sts ApuTriPhaseLo,__zero_reg__	 ;  ApuTriPhaseLo,
	sts ApuTriPhaseHi,__zero_reg__	 ;  ApuTriPhaseHi,
	out __SREG__,r24	 ;  MEM[(volatile uint8_t *)95B], sreg
	lds r24,ApuTriGateFrames	 ;  D.2603, ApuTriGateFrames
	cpse r24,__zero_reg__	 ;  D.2603,
	rjmp .L95	 ; 
	lds r24,ApuTriLinear	 ;  ApuTriLinear, ApuTriLinear
	andi r24,lo8(127)	 ;  D.2603,
	brne .+2	 ; 
	rjmp .L95	 ; 
	ldi r24,lo8(2)	 ;  tmp256,
	sts ApuTriGateFrames,r24	 ;  ApuTriGateFrames, tmp256
	rjmp .L95	 ; 
.L68:
	sts ApuNoiseCtrl,r22	 ;  ApuNoiseCtrl, val
	andi r22,lo8(15)	 ;  D.2602,
	brne .L95	 ; ,
	sts ApuNoiseGateFrames,__zero_reg__	 ;  ApuNoiseGateFrames,
	rjmp .L95	 ; 
.L69:
	mov r24,r22	 ;  D.2603, val
	rol r24	 ;  D.2603
	clr r24	 ;  D.2603
	rol r24	 ;  D.2603
	sts ApuNoiseMode,r24	 ;  ApuNoiseMode, D.2603
	andi r22,lo8(15)	 ;  reg,
	mov r30,r22	 ;  D.2605, reg
	ldi r31,0	 ;  D.2605
	subi r30,lo8(-(ApuNoiseReloadByPeriod))	 ;  D.2606,
	sbci r31,hi8(-(ApuNoiseReloadByPeriod))	 ;  D.2606,
/* #APP */
 ;  361 "/home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	sts ApuNoiseReload8,r30	 ;  ApuNoiseReload8, __result
	lds r24,ApuNoiseReload8	 ;  D.2603, ApuNoiseReload8
	ldi r25,0	 ;  D.2600
	sts ApuNoiseReload+1,r25	 ;  ApuNoiseReload, D.2600
	sts ApuNoiseReload,r24	 ;  ApuNoiseReload, D.2600
	lds r24,ApuNoiseDivider8	 ;  D.2603, ApuNoiseDivider8
	tst r24	 ;  D.2603
	breq .L81	 ; ,
	lds r25,ApuNoiseDivider8	 ;  D.2603, ApuNoiseDivider8
	lds r24,ApuNoiseReload8	 ;  D.2603, ApuNoiseReload8
	cp r24,r25	 ;  D.2603, D.2603
	brsh .L55	 ; ,
.L81:
	lds r24,ApuNoiseReload8	 ;  D.2603, ApuNoiseReload8
	sts ApuNoiseDivider8,r24	 ;  ApuNoiseDivider8, D.2603
	ret
.L70:
	lds r24,ApuNoiseReload	 ;  D.2600, ApuNoiseReload
	lds r25,ApuNoiseReload+1	 ;  D.2600, ApuNoiseReload
	sts ApuNoiseDivider+1,r25	 ;  ApuNoiseDivider, D.2600
	sts ApuNoiseDivider,r24	 ;  ApuNoiseDivider, D.2600
	lds r24,ApuNoiseReload8	 ;  D.2603, ApuNoiseReload8
	sts ApuNoiseDivider8,r24	 ;  ApuNoiseDivider8, D.2603
	ldi r24,lo8(3)	 ;  tmp262,
	sts ApuNoiseGateFrames,r24	 ;  ApuNoiseGateFrames, tmp262
	rjmp .L95	 ; 
.L71:
	sts ApuStatus,r22	 ;  ApuStatus, val
.L95:
	jmp ApuRefreshHotAmps	 ; 
.L55:
	ret
	.size	ApuWrite, .-ApuWrite
	.section	.text.Write2A03TimerPair,"ax",@progbits
.global	Write2A03TimerPair
	.type	Write2A03TimerPair, @function
Write2A03TimerPair:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	movw r18,r24	 ;  D.2625, low_addr
	subi r19,64	 ;  D.2625,
	cpi r18,24	 ;  D.2625,
	cpc r19,__zero_reg__	 ;  D.2625
	brlo .+2	 ; 
	rjmp .L97	 ; 
	movw r18,r24	 ;  D.2627, low_addr
	clr r19	 ;  D.2627
	cpi r18,6	 ;  D.2627,
	cpc r19,__zero_reg__	 ;  D.2627
	breq .L100	 ; ,
	cpi r18,10	 ;  D.2627,
	cpc r19,__zero_reg__	 ;  D.2627
	brne .+2	 ; 
	rjmp .L101	 ; 
	cpi r18,2	 ;  D.2627,
	cpc r19,__zero_reg__	 ;  D.2627
	breq .+2	 ; 
	rjmp .L113	 ; 
	andi r20,lo8(7)	 ;  D.2628,
	mov r18,r22	 ;  D.2625, low_val
	ldi r19,0	 ;  D.2625
	or r19,r20	 ;  D.2625, D.2628
	sts ApuPulse1Timer+1,r19	 ;  ApuPulse1Timer, D.2625
	sts ApuPulse1Timer,r18	 ;  ApuPulse1Timer, D.2625
	cpi r18,8	 ;  D.2625,
	cpc r19,__zero_reg__	 ;  D.2625
	brlo .L107	 ; ,
	subi r18,-1	 ;  denom,
	sbci r19,-1	 ;  denom,
	movw r22,r18	 ;  D.2625, denom
	lsr r23	 ;  D.2625
	ror r22	 ;  D.2625
	movw r24,r22	 ;  D.2629, D.2625
	ldi r26,0	 ;  D.2629
	ldi r27,0	 ;  D.2629
	movw r22,r24	 ;  D.2629, D.2629
	movw r24,r26	 ;  D.2629, D.2629
	subi r22,-8	 ;  D.2629,
	sbci r23,-29	 ;  D.2629,
	sbci r24,-8	 ;  D.2629,
	sbci r25,-1	 ;  D.2629,
	ldi r20,0	 ;  D.2629
	ldi r21,0	 ;  D.2629
	call __udivmodsi4
	rjmp .L103	 ; 
.L107:
	ldi r18,0	 ;  D.2627
	ldi r19,0	 ;  D.2627
.L103:
	in r24,__SREG__	 ;  sreg, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  177 "/home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuPulse1StepLo,r18	 ;  ApuPulse1StepLo, D.2627
	sts ApuPulse1StepHi,r19	 ;  ApuPulse1StepHi, D.2627
	sts ApuPulse1PhaseLo,__zero_reg__	 ;  ApuPulse1PhaseLo,
	sts ApuPulse1PhaseHi,__zero_reg__	 ;  ApuPulse1PhaseHi,
	rjmp .L114	 ; 
.L100:
	andi r20,lo8(7)	 ;  D.2628,
	mov r18,r22	 ;  D.2625, low_val
	ldi r19,0	 ;  D.2625
	or r19,r20	 ;  D.2625, D.2628
	sts ApuPulse2Timer+1,r19	 ;  ApuPulse2Timer, D.2625
	sts ApuPulse2Timer,r18	 ;  ApuPulse2Timer, D.2625
	cpi r18,8	 ;  D.2625,
	cpc r19,__zero_reg__	 ;  D.2625
	brlo .L108	 ; ,
	subi r18,-1	 ;  denom,
	sbci r19,-1	 ;  denom,
	movw r22,r18	 ;  D.2625, denom
	lsr r23	 ;  D.2625
	ror r22	 ;  D.2625
	movw r24,r22	 ;  D.2629, D.2625
	ldi r26,0	 ;  D.2629
	ldi r27,0	 ;  D.2629
	movw r22,r24	 ;  D.2629, D.2629
	movw r24,r26	 ;  D.2629, D.2629
	subi r22,-8	 ;  D.2629,
	sbci r23,-29	 ;  D.2629,
	sbci r24,-8	 ;  D.2629,
	sbci r25,-1	 ;  D.2629,
	ldi r20,0	 ;  D.2629
	ldi r21,0	 ;  D.2629
	call __udivmodsi4
	rjmp .L104	 ; 
.L108:
	ldi r18,0	 ;  D.2627
	ldi r19,0	 ;  D.2627
.L104:
	in r24,__SREG__	 ;  sreg, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  177 "/home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuPulse2StepLo,r18	 ;  ApuPulse2StepLo, D.2627
	sts ApuPulse2StepHi,r19	 ;  ApuPulse2StepHi, D.2627
	sts ApuPulse2PhaseLo,__zero_reg__	 ;  ApuPulse2PhaseLo,
	sts ApuPulse2PhaseHi,__zero_reg__	 ;  ApuPulse2PhaseHi,
.L114:
	out __SREG__,r24	 ; , sreg
	rjmp .L97	 ; 
.L101:
	andi r20,lo8(7)	 ;  D.2628,
	mov r18,r22	 ;  D.2625, low_val
	ldi r19,0	 ;  D.2625
	or r19,r20	 ;  D.2625, D.2628
	sts ApuTriTimer+1,r19	 ;  ApuTriTimer, D.2625
	sts ApuTriTimer,r18	 ;  ApuTriTimer, D.2625
	cpi r18,8	 ;  D.2625,
	cpc r19,__zero_reg__	 ;  D.2625
	brlo .L109	 ; ,
	subi r18,-1	 ;  denom,
	sbci r19,-1	 ;  denom,
	movw r22,r18	 ;  D.2625, denom
	lsr r23	 ;  D.2625
	ror r22	 ;  D.2625
	movw r24,r22	 ;  D.2629, D.2625
	ldi r26,0	 ;  D.2629
	ldi r27,0	 ;  D.2629
	movw r22,r24	 ;  D.2629, D.2629
	movw r24,r26	 ;  D.2629, D.2629
	subi r22,-4	 ;  D.2629,
	sbci r23,113	 ;  D.2629,
	sbci r24,-4	 ;  D.2629,
	sbci r25,-1	 ;  D.2629,
	ldi r20,0	 ;  D.2629
	ldi r21,0	 ;  D.2629
	call __udivmodsi4
	rjmp .L105	 ; 
.L109:
	ldi r18,0	 ;  D.2627
	ldi r19,0	 ;  D.2627
.L105:
	in r24,__SREG__	 ;  sreg, MEM[(volatile uint8_t *)95B]
/* #APP */
 ;  177 "/home/datastream/dev/uzebox-master/demos/Contra/src/audio/2a03.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts ApuTriStepLo,r18	 ;  ApuTriStepLo, D.2627
	sts ApuTriStepHi,r19	 ;  ApuTriStepHi, D.2627
	sts ApuTriPhaseLo,__zero_reg__	 ;  ApuTriPhaseLo,
	sts ApuTriPhaseHi,__zero_reg__	 ;  ApuTriPhaseHi,
	out __SREG__,r24	 ;  MEM[(volatile uint8_t *)95B], sreg
	lds r24,ApuTriGateFrames	 ;  D.2626, ApuTriGateFrames
	cpse r24,__zero_reg__	 ;  D.2626,
	rjmp .L106	 ; 
	lds r24,ApuTriLinear	 ;  ApuTriLinear, ApuTriLinear
	andi r24,lo8(127)	 ;  D.2626,
	breq .L106	 ; ,
	ldi r24,lo8(2)	 ;  tmp145,
	sts ApuTriGateFrames,r24	 ;  ApuTriGateFrames, tmp145
.L106:
/* epilogue start */
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	jmp ApuRefreshHotAmps	 ; 
.L113:
	mov r28,r20	 ;  high_val, high_val
	movw r16,r24	 ;  low_addr, low_addr
	call ApuWrite	 ; 
	mov r22,r28	 ; , high_val
	movw r24,r16	 ; , low_addr
	adiw r24,1	 ; ,
/* epilogue start */
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	jmp ApuWrite	 ; 
.L97:
/* epilogue start */
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	Write2A03TimerPair, .-Write2A03TimerPair
	.section	.text.Write2A03,"ax",@progbits
.global	Write2A03
	.type	Write2A03, @function
Write2A03:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	jmp ApuWrite	 ; 
	.size	Write2A03, .-Write2A03
	.section	.progmem.data.ApuNoiseReloadByPeriod,"a",@progbits
	.type	ApuNoiseReloadByPeriod, @object
	.size	ApuNoiseReloadByPeriod, 16
ApuNoiseReloadByPeriod:
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	3
	.byte	4
	.byte	7
	.byte	9
	.byte	18
	.byte	36
	.section	.bss.ApuTriTimer,"aw",@nobits
	.type	ApuTriTimer, @object
	.size	ApuTriTimer, 2
ApuTriTimer:
	.zero	2
	.section	.bss.ApuPulse2Timer,"aw",@nobits
	.type	ApuPulse2Timer, @object
	.size	ApuPulse2Timer, 2
ApuPulse2Timer:
	.zero	2
	.section	.bss.ApuPulse1Timer,"aw",@nobits
	.type	ApuPulse1Timer, @object
	.size	ApuPulse1Timer, 2
ApuPulse1Timer:
	.zero	2
	.section	.bss.ApuNoiseCtrl,"aw",@nobits
	.type	ApuNoiseCtrl, @object
	.size	ApuNoiseCtrl, 1
ApuNoiseCtrl:
	.zero	1
	.section	.bss.ApuTriLinear,"aw",@nobits
	.type	ApuTriLinear, @object
	.size	ApuTriLinear, 1
ApuTriLinear:
	.zero	1
	.section	.bss.ApuPulse2Ctrl,"aw",@nobits
	.type	ApuPulse2Ctrl, @object
	.size	ApuPulse2Ctrl, 1
ApuPulse2Ctrl:
	.zero	1
	.section	.bss.ApuPulse1Ctrl,"aw",@nobits
	.type	ApuPulse1Ctrl, @object
	.size	ApuPulse1Ctrl, 1
ApuPulse1Ctrl:
	.zero	1
.global	ApuNoiseReload8
	.section	.bss.ApuNoiseReload8,"aw",@nobits
	.type	ApuNoiseReload8, @object
	.size	ApuNoiseReload8, 1
ApuNoiseReload8:
	.zero	1
.global	ApuNoiseDivider8
	.section	.bss.ApuNoiseDivider8,"aw",@nobits
	.type	ApuNoiseDivider8, @object
	.size	ApuNoiseDivider8, 1
ApuNoiseDivider8:
	.zero	1
.global	ApuNoiseGateFrames
	.section	.bss.ApuNoiseGateFrames,"aw",@nobits
	.type	ApuNoiseGateFrames, @object
	.size	ApuNoiseGateFrames, 1
ApuNoiseGateFrames:
	.zero	1
.global	ApuNoiseBaseAmp
	.section	.bss.ApuNoiseBaseAmp,"aw",@nobits
	.type	ApuNoiseBaseAmp, @object
	.size	ApuNoiseBaseAmp, 1
ApuNoiseBaseAmp:
	.zero	1
.global	ApuNoiseAmp
	.section	.bss.ApuNoiseAmp,"aw",@nobits
	.type	ApuNoiseAmp, @object
	.size	ApuNoiseAmp, 1
ApuNoiseAmp:
	.zero	1
.global	ApuNoiseMode
	.section	.bss.ApuNoiseMode,"aw",@nobits
	.type	ApuNoiseMode, @object
	.size	ApuNoiseMode, 1
ApuNoiseMode:
	.zero	1
.global	ApuNoiseReload
	.section	.bss.ApuNoiseReload,"aw",@nobits
	.type	ApuNoiseReload, @object
	.size	ApuNoiseReload, 2
ApuNoiseReload:
	.zero	2
.global	ApuNoiseDivider
	.section	.bss.ApuNoiseDivider,"aw",@nobits
	.type	ApuNoiseDivider, @object
	.size	ApuNoiseDivider, 2
ApuNoiseDivider:
	.zero	2
.global	ApuNoiseLfsr
	.section	.bss.ApuNoiseLfsr,"aw",@nobits
	.type	ApuNoiseLfsr, @object
	.size	ApuNoiseLfsr, 2
ApuNoiseLfsr:
	.zero	2
.global	ApuTriGateFrames
	.section	.bss.ApuTriGateFrames,"aw",@nobits
	.type	ApuTriGateFrames, @object
	.size	ApuTriGateFrames, 1
ApuTriGateFrames:
	.zero	1
.global	ApuTriBaseAmp
	.section	.bss.ApuTriBaseAmp,"aw",@nobits
	.type	ApuTriBaseAmp, @object
	.size	ApuTriBaseAmp, 1
ApuTriBaseAmp:
	.zero	1
.global	ApuTriAmp
	.section	.bss.ApuTriAmp,"aw",@nobits
	.type	ApuTriAmp, @object
	.size	ApuTriAmp, 1
ApuTriAmp:
	.zero	1
.global	ApuTriStepHi
	.section	.bss.ApuTriStepHi,"aw",@nobits
	.type	ApuTriStepHi, @object
	.size	ApuTriStepHi, 1
ApuTriStepHi:
	.zero	1
.global	ApuTriStepLo
	.section	.bss.ApuTriStepLo,"aw",@nobits
	.type	ApuTriStepLo, @object
	.size	ApuTriStepLo, 1
ApuTriStepLo:
	.zero	1
.global	ApuTriPhaseHi
	.section	.bss.ApuTriPhaseHi,"aw",@nobits
	.type	ApuTriPhaseHi, @object
	.size	ApuTriPhaseHi, 1
ApuTriPhaseHi:
	.zero	1
.global	ApuTriPhaseLo
	.section	.bss.ApuTriPhaseLo,"aw",@nobits
	.type	ApuTriPhaseLo, @object
	.size	ApuTriPhaseLo, 1
ApuTriPhaseLo:
	.zero	1
.global	ApuPulse2DutyLimit
	.section	.bss.ApuPulse2DutyLimit,"aw",@nobits
	.type	ApuPulse2DutyLimit, @object
	.size	ApuPulse2DutyLimit, 1
ApuPulse2DutyLimit:
	.zero	1
.global	ApuPulse2Amp
	.section	.bss.ApuPulse2Amp,"aw",@nobits
	.type	ApuPulse2Amp, @object
	.size	ApuPulse2Amp, 1
ApuPulse2Amp:
	.zero	1
.global	ApuPulse2StepHi
	.section	.bss.ApuPulse2StepHi,"aw",@nobits
	.type	ApuPulse2StepHi, @object
	.size	ApuPulse2StepHi, 1
ApuPulse2StepHi:
	.zero	1
.global	ApuPulse2StepLo
	.section	.bss.ApuPulse2StepLo,"aw",@nobits
	.type	ApuPulse2StepLo, @object
	.size	ApuPulse2StepLo, 1
ApuPulse2StepLo:
	.zero	1
.global	ApuPulse2PhaseHi
	.section	.bss.ApuPulse2PhaseHi,"aw",@nobits
	.type	ApuPulse2PhaseHi, @object
	.size	ApuPulse2PhaseHi, 1
ApuPulse2PhaseHi:
	.zero	1
.global	ApuPulse2PhaseLo
	.section	.bss.ApuPulse2PhaseLo,"aw",@nobits
	.type	ApuPulse2PhaseLo, @object
	.size	ApuPulse2PhaseLo, 1
ApuPulse2PhaseLo:
	.zero	1
.global	ApuPulse1DutyLimit
	.section	.bss.ApuPulse1DutyLimit,"aw",@nobits
	.type	ApuPulse1DutyLimit, @object
	.size	ApuPulse1DutyLimit, 1
ApuPulse1DutyLimit:
	.zero	1
.global	ApuPulse1Amp
	.section	.bss.ApuPulse1Amp,"aw",@nobits
	.type	ApuPulse1Amp, @object
	.size	ApuPulse1Amp, 1
ApuPulse1Amp:
	.zero	1
.global	ApuPulse1StepHi
	.section	.bss.ApuPulse1StepHi,"aw",@nobits
	.type	ApuPulse1StepHi, @object
	.size	ApuPulse1StepHi, 1
ApuPulse1StepHi:
	.zero	1
.global	ApuPulse1StepLo
	.section	.bss.ApuPulse1StepLo,"aw",@nobits
	.type	ApuPulse1StepLo, @object
	.size	ApuPulse1StepLo, 1
ApuPulse1StepLo:
	.zero	1
.global	ApuPulse1PhaseHi
	.section	.bss.ApuPulse1PhaseHi,"aw",@nobits
	.type	ApuPulse1PhaseHi, @object
	.size	ApuPulse1PhaseHi, 1
ApuPulse1PhaseHi:
	.zero	1
.global	ApuPulse1PhaseLo
	.section	.bss.ApuPulse1PhaseLo,"aw",@nobits
	.type	ApuPulse1PhaseLo, @object
	.size	ApuPulse1PhaseLo, 1
ApuPulse1PhaseLo:
	.zero	1
.global	ApuStatus
	.section	.bss.ApuStatus,"aw",@nobits
	.type	ApuStatus, @object
	.size	ApuStatus, 1
ApuStatus:
	.zero	1
.global	ApuLastSample
	.section	.bss.ApuLastSample,"aw",@nobits
	.type	ApuLastSample, @object
	.size	ApuLastSample, 1
ApuLastSample:
	.zero	1
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
