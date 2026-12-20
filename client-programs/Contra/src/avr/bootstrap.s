/* AVR assembly baseline derived from src/net/shared/uzenet_boot_client.c.
 * GPL-3.0-or-later; normal builds assemble this source directly. */
	.file	"uzenet_boot_client.c"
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
 ;  /home/datastream/dev/uzebox-master/demos/Contra/src/net/shared/uzenet_boot_client.c
 ;  -mn-flash=1 -mno-skip-bug -mmcu=avr5 -auxbase-strip src/avr/bootstrap.s
 ;  -Os -Wall -Wextra -std=gnu99 -fno-common -ffunction-sections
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

	.section	.text.uart_put_text,"ax",@progbits
	.type	uart_put_text, @function
uart_put_text:
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r30,r24	 ;  __addr16, text
.L2:
/* #APP */
 ;  29 "/home/datastream/dev/uzebox-master/demos/Contra/src/net/shared/uzenet_boot_client.c" 1
	lpm r24, Z	 ;  byte
	
 ;  0 "" 2
/* #NOAPP */
	movw r28,r30	 ;  ivtmp.35, __addr16
	adiw r28,1	 ;  ivtmp.35,
	tst r24	 ;  byte
	breq .L5	 ; ,
	call UzenetPlatformUartPut	 ; 
	movw r30,r28	 ;  __addr16, ivtmp.35
	rjmp .L2	 ; 
.L5:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	ret
	.size	uart_put_text, .-uart_put_text
	.section	.text.token_step,"ax",@progbits
	.type	token_step, @function
token_step:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24	 ;  D.2210, token
	add r30,r22	 ;  D.2210, pos
	adc r31,__zero_reg__	 ;  D.2210
/* #APP */
 ;  19 "/home/datastream/dev/uzebox-master/demos/Contra/src/net/shared/uzenet_boot_client.c" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	cpse r30,r20	 ;  __result, byte
	rjmp .L7	 ; 
	subi r22,lo8(-(1))	 ;  pos,
	movw r30,r24	 ;  D.2210, token
	add r30,r22	 ;  D.2210, pos
	adc r31,__zero_reg__	 ;  D.2210
/* #APP */
 ;  21 "/home/datastream/dev/uzebox-master/demos/Contra/src/net/shared/uzenet_boot_client.c" 1
	lpm r24, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	tst r24	 ;  __result
	breq .L10	 ; ,
	mov r24,r22	 ;  D.2208, pos
	ret
.L7:
	movw r30,r24	 ; , token
/* #APP */
 ;  24 "/home/datastream/dev/uzebox-master/demos/Contra/src/net/shared/uzenet_boot_client.c" 1
	lpm r25, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	ldi r24,lo8(1)	 ;  D.2208,
	cp r20,r25	 ;  byte, __result
	breq .L8	 ; ,
	ldi r24,0	 ;  D.2208
	ret
.L10:
	ldi r24,lo8(-1)	 ;  D.2208,
.L8:
	ret
	.size	token_step, .-token_step
	.section	.text.UzenetPlatformCancelled,"ax",@progbits
	.weak	UzenetPlatformCancelled
	.type	UzenetPlatformCancelled, @function
UzenetPlatformCancelled:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,0	 ; 
	ret
	.size	UzenetPlatformCancelled, .-UzenetPlatformCancelled
	.section	.text.wait_ok,"ax",@progbits
	.type	wait_ok, @function
wait_ok:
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
	movw r16,r24	 ;  timeout_frames, timeout_frames
	mov r13,__zero_reg__	 ;  fp
	mov r14,__zero_reg__	 ;  ep
	mov r15,__zero_reg__	 ;  op
.L13:
	cp r16,__zero_reg__	 ;  timeout_frames
	cpc r17,__zero_reg__	 ;  timeout_frames
	breq .L17	 ; ,
	call UzenetPlatformCancelled	 ; 
	tst r24	 ; 
	breq .L18	 ; ,
	rjmp .L26	 ; 
.L16:
	ldi r24,lo8(-1)	 ; ,
	cp r13,r24	 ;  fp,
	breq .L17	 ; ,
.L18:
	call UzenetPlatformUartGet	 ; 
	movw r28,r24	 ;  r,
	sbrc r25,7	 ;  r,
	rjmp .L27	 ; 
	mov r20,r28	 ; ,
	mov r22,r15	 ; , op
	ldi r24,lo8(ok_token.1901)	 ; ,
	ldi r25,hi8(ok_token.1901)	 ; ,
	call token_step	 ; 
	mov r15,r24	 ;  op,
	ldi r24,lo8(-1)	 ; ,
	cp r15,r24	 ;  op,
	breq .L22	 ; ,
	mov r20,r28	 ; ,
	mov r22,r14	 ; , ep
	ldi r24,lo8(error_token.1902)	 ; ,
	ldi r25,hi8(error_token.1902)	 ; ,
	call token_step	 ; 
	mov r14,r24	 ;  ep,
	mov r20,r28	 ; ,
	mov r22,r13	 ; , fp
	ldi r24,lo8(fail_token.1903)	 ; ,
	ldi r25,hi8(fail_token.1903)	 ; ,
	call token_step	 ; 
	mov r13,r24	 ;  fp,
	ldi r24,lo8(-1)	 ; ,
	cpse r14,r24	 ;  ep,
	rjmp .L16	 ; 
.L17:
	ldi r24,lo8(5)	 ;  D.2223,
	ldi r25,0	 ;  D.2223
	rjmp .L14	 ; 
.L27:
	subi r16,1	 ;  timeout_frames,
	sbc r17,__zero_reg__	 ;  timeout_frames
	call UzenetPlatformWaitFrame	 ; 
	rjmp .L13	 ; 
.L26:
	ldi r24,lo8(6)	 ;  D.2223,
	ldi r25,0	 ;  D.2223
	rjmp .L14	 ; 
.L22:
	ldi r24,0	 ;  D.2223
	ldi r25,0	 ;  D.2223
.L14:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	ret
	.size	wait_ok, .-wait_ok
	.section	.text.UzenetBootOpenDefault,"ax",@progbits
.global	UzenetBootOpenDefault
	.type	UzenetBootOpenDefault, @function
UzenetBootOpenDefault:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r22,lo8(-128)	 ; ,
	ldi r23,lo8(37)	 ; ,
	ldi r24,0	 ; 
	ldi r25,0	 ; 
	call UzenetPlatformUartReopen	 ; 
	jmp UzenetPlatformUartFlushRx	 ; 
	.size	UzenetBootOpenDefault, .-UzenetBootOpenDefault
	.section	.text.UzenetBootWaitForLink,"ax",@progbits
.global	UzenetBootWaitForLink
	.type	UzenetBootWaitForLink, @function
UzenetBootWaitForLink:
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
	movw r28,r24	 ;  timeout_frames, timeout_frames
.L30:
	sbiw r28,0	 ;  timeout_frames,
	breq .L43	 ; ,
	call UzenetPlatformCancelled	 ; 
	tst r24	 ; 
	breq .L31	 ; ,
.L39:
	ldi r24,lo8(6)	 ;  D.2240,
	ldi r25,0	 ;  D.2240
	rjmp .L42	 ; 
.L31:
	movw r16,r28	 ;  window, timeout_frames
	cpi r28,61	 ;  timeout_frames,
	cpc r29,__zero_reg__	 ;  timeout_frames
	brlo .L33	 ; ,
	ldi r16,lo8(60)	 ;  window,
	ldi r17,0	 ;  window
.L33:
	ldi r24,lo8(55)	 ; ,
	call UzenetPlatformUartPut	 ; 
	movw r14,r16	 ;  window, window
.L37:
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L34	 ; 
.L35:
	call UzenetPlatformUartGet	 ; 
	sbrc r25,7	 ;  r,
	rjmp .L44	 ; 
	cpi r24,lo8(56)	 ;  r,
	brne .L35	 ; ,
	ldi r24,0	 ;  D.2240
	ldi r25,0	 ;  D.2240
	rjmp .L42	 ; 
.L44:
	ldi r24,1	 ; ,
	sub r14,r24	 ;  window,
	sbc r15,__zero_reg__	 ;  window
	call UzenetPlatformWaitFrame	 ; 
	cp r14,__zero_reg__	 ;  window
	cpc r15,__zero_reg__	 ;  window
	brne .L37	 ; ,
	rjmp .L34	 ; 
.L43:
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L39	 ; 
	ldi r24,lo8(1)	 ;  D.2240,
	ldi r25,0	 ;  D.2240
	rjmp .L42	 ; 
.L34:
	sub r28,r16	 ;  timeout_frames, window
	sbc r29,r17	 ;  timeout_frames, window
	rjmp .L30	 ; 
.L42:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	ret
	.size	UzenetBootWaitForLink, .-UzenetBootWaitForLink
	.section	.text.UzenetBootRetriggerLink,"ax",@progbits
.global	UzenetBootRetriggerLink
	.type	UzenetBootRetriggerLink, @function
UzenetBootRetriggerLink:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	jmp UzenetBootWaitForLink	 ; 
	.size	UzenetBootRetriggerLink, .-UzenetBootRetriggerLink
	.section	.text.UzenetBootIdentify,"ax",@progbits
.global	UzenetBootIdentify
	.type	UzenetBootIdentify, @function
UzenetBootIdentify:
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
/* stack size = 11 */
.L__stack_usage = 11
	movw r28,r24	 ;  rom_id, rom_id
	mov r12,r22	 ;  auto_filter, auto_filter
	mov r9,r23	 ;  auto_filter, auto_filter
	mov r13,r20	 ;  probe_mode, probe_mode
	movw r24,r18	 ;  send_timeout_frames, send_timeout_frames
	sbiw r28,0	 ;  rom_id,
	brne .+2	 ; 
	rjmp .L58	 ; 
	call UzenetBootWaitForLink	 ; 
	sbiw r24,0	 ;  result,
	breq .+2	 ; 
	rjmp .L47	 ; 
	ldi r24,lo8(32)	 ; ,
	call UzenetPlatformUartPut	 ; 
	movw r10,r28	 ;  D.2272, ivtmp.73
	ldi r24,8	 ; ,
	add r10,r24	 ;  D.2272,
	adc r11,__zero_reg__	 ;  D.2272
.L48:
	ld r24,Y+	 ; , MEM[base: _71, offset: 0B]
	call UzenetPlatformUartPut	 ; 
	cp r28,r10	 ;  ivtmp.73, D.2272
	cpc r29,r11	 ;  ivtmp.73, D.2272
	brne .L48	 ; ,
	ldi r24,lo8(38)	 ; ,
	call UzenetPlatformUartPut	 ; 
	mov r24,r9	 ; , auto_filter
	call UzenetPlatformUartPut	 ; 
	mov r24,r12	 ; , auto_filter
	call UzenetPlatformUartPut	 ; 
	ldi r24,lo8(53)	 ; ,
	call UzenetPlatformUartPut	 ; 
	mov r24,r13	 ; , probe_mode
	call UzenetPlatformUartPut	 ; 
	sbrc r13,5	 ;  probe_mode,
	rjmp .L60	 ; 
	ldi r29,lo8(10)	 ;  D.2271,
	rjmp .L49	 ; 
.L60:
	ldi r29,lo8(3)	 ;  D.2271,
.L49:
	cp r14,__zero_reg__	 ;  reply
	cpc r15,__zero_reg__	 ;  reply
	breq .L50	 ; ,
	movw r30,r14	 ; , reply
	st Z,__zero_reg__	 ;  reply_29(D)->length,
.L50:
	mov r13,__zero_reg__	 ;  started
	ldi r28,0	 ;  stored
.L51:
	cp r16,__zero_reg__	 ;  reply_timeout_frames
	cpc r17,__zero_reg__	 ;  reply_timeout_frames
	breq .L71	 ; ,
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L72	 ; 
.L52:
	call UzenetPlatformUartGet	 ; 
	sbrc r25,7	 ;  r,
	rjmp .L73	 ; 
	cpse r13,__zero_reg__	 ;  started,
	rjmp .L53	 ; 
	cpi r24,lo8(54)	 ;  b,
	brne .L52	 ; ,
	clr r13	 ;  started
	inc r13	 ;  started
.L53:
	cp r14,__zero_reg__	 ;  reply
	cpc r15,__zero_reg__	 ;  reply
	breq .L55	 ; ,
	movw r30,r14	 ;  tmp97, reply
	add r30,r28	 ;  tmp97, stored
	adc r31,__zero_reg__	 ;  tmp97
	std Z+1,r24	 ;  reply_29(D)->bytes, r
.L55:
	subi r28,lo8(-(1))	 ;  stored,
	cpse r29,r28	 ;  D.2271, stored
	rjmp .L52	 ; 
	cp r14,__zero_reg__	 ;  reply
	cpc r15,__zero_reg__	 ;  reply
	breq .L62	 ; ,
	movw r30,r14	 ; , reply
	st Z,r29	 ;  reply_29(D)->length, D.2271
	rjmp .L62	 ; 
.L73:
	subi r16,1	 ;  reply_timeout_frames,
	sbc r17,__zero_reg__	 ;  reply_timeout_frames
	call UzenetPlatformWaitFrame	 ; 
	rjmp .L51	 ; 
.L71:
	ldi r24,lo8(4)	 ;  D.2270,
	rjmp .L70	 ; 
.L58:
	ldi r24,lo8(3)	 ;  D.2270,
	rjmp .L70	 ; 
.L72:
	ldi r24,lo8(6)	 ;  D.2270,
	rjmp .L70	 ; 
.L62:
	ldi r24,0	 ;  D.2270
.L70:
	ldi r25,0	 ;  D.2270
.L47:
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
	ret
	.size	UzenetBootIdentify, .-UzenetBootIdentify
	.section	.text.UzenetBootSetCurrentBaud,"ax",@progbits
.global	UzenetBootSetCurrentBaud
	.type	UzenetBootSetCurrentBaud, @function
UzenetBootSetCurrentBaud:
	push r3	 ; 
	push r4	 ; 
	push r5	 ; 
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
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	sbiw r28,10	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
/* prologue: function */
/* frame size = 10 */
/* stack size = 27 */
.L__stack_usage = 27
	movw r12,r22	 ;  D.2331, baud
	movw r14,r24	 ;  D.2331, baud
	ldi r30,44	 ; ,
	sub r12,r30	 ;  D.2331,
	ldi r30,1	 ; ,
	sbc r13,r30	 ;  D.2331,
	sbc r14,__zero_reg__	 ;  D.2331
	sbc r15,__zero_reg__	 ;  D.2331
	ldi r31,21	 ; ,
	cp r12,r31	 ;  D.2331,
	ldi r31,65	 ; ,
	cpc r13,r31	 ;  D.2331,
	ldi r31,15	 ; ,
	cpc r14,r31	 ;  D.2331,
	cpc r15,__zero_reg__	 ;  D.2331
	brlo .+2	 ; 
	rjmp .L93	 ; 
	mov r16,r19	 ;  verify_timeout_frames, verify_timeout_frames
	mov r15,r18	 ;  verify_timeout_frames, verify_timeout_frames
	mov r3,r21	 ;  settle_frames, settle_frames
	mov r14,r20	 ;  settle_frames, settle_frames
	movw r4,r22	 ;  baud, baud
	movw r6,r24	 ;  baud, baud
	call UzenetPlatformWaitFrame	 ; 
	call UzenetPlatformWaitFrame	 ; 
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L95	 ; 
	ldi r24,lo8(43)	 ; ,
	call UzenetPlatformUartPut	 ; 
	ldi r24,lo8(43)	 ; ,
	call UzenetPlatformUartPut	 ; 
	ldi r24,lo8(43)	 ; ,
	call UzenetPlatformUartPut	 ; 
	call UzenetPlatformWaitFrame	 ; 
	call UzenetPlatformWaitFrame	 ; 
	ldi r17,lo8(60)	 ;  D.2337,
.L77:
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L95	 ; 
	call UzenetPlatformWaitFrame	 ; 
	subi r17,lo8(-(-1))	 ;  D.2337,
	brne .L77	 ; ,
	call UzenetPlatformUartFlushRx	 ; 
	ldi r24,lo8(__c.1937)	 ; ,
	ldi r25,hi8(__c.1937)	 ; ,
	call uart_put_text	 ; 
	mov r24,r15	 ; , verify_timeout_frames
	mov r25,r16	 ; , verify_timeout_frames
	call wait_ok	 ; 
	sbiw r24,0	 ;  D.2330,
	breq .+2	 ; 
	rjmp .L96	 ; 
	ldi r24,lo8(__c.1950)	 ; ,
	ldi r25,hi8(__c.1950)	 ; ,
	call uart_put_text	 ; 
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	movw r12,r24	 ;  ivtmp.100,
	movw r24,r6	 ;  baud, baud
	movw r22,r4	 ;  baud, baud
	ldi r18,lo8(10)	 ; ,
	mov r8,r18	 ;  tmp105,
	mov r9,__zero_reg__	 ; 
	mov r10,__zero_reg__	 ; 
	mov r11,__zero_reg__	 ; 
.L80:
	subi r17,lo8(-(1))	 ;  n,
	movw r20,r10	 ; , tmp105
	movw r18,r8	 ; , tmp105
	call __udivmodsi4
	subi r22,lo8(-(48))	 ;  D.2333,
	movw r30,r12	 ; , ivtmp.100
	st Z+,r22	 ;  MEM[base: _40, offset: 0B], D.2333
	movw r12,r30	 ;  ivtmp.100,
	movw r22,r18	 ; ,
	movw r24,r20	 ; ,
	cp r22,__zero_reg__	 ;  baud
	cpc r23,__zero_reg__	 ;  baud
	cpc r24,__zero_reg__	 ;  baud
	cpc r25,__zero_reg__	 ;  baud
	breq .L79	 ; ,
	cpi r17,lo8(10)	 ;  n,
	brne .L80	 ; ,
.L79:
	subi r17,lo8(-(-1))	 ;  n,
	ldi r30,lo8(1)	 ;  tmp101,
	ldi r31,0	 ; 
	add r30,r28	 ;  tmp101,
	adc r31,r29	 ; ,
	add r30,r17	 ;  tmp101, n
	adc r31,__zero_reg__	 ;  tmp101
	ld r24,Z	 ; , digits
	call UzenetPlatformUartPut	 ; 
	cpse r17,__zero_reg__	 ;  n,
	rjmp .L79	 ; 
	ldi r24,lo8(__c.1952)	 ; ,
	ldi r25,hi8(__c.1952)	 ; ,
	call uart_put_text	 ; 
	mov r12,r14	 ;  ivtmp.83, settle_frames
	mov r13,r3	 ;  ivtmp.83, settle_frames
.L82:
	cp r12,__zero_reg__	 ;  ivtmp.83
	cpc r13,__zero_reg__	 ;  ivtmp.83
	breq .L101	 ; ,
	call UzenetPlatformCancelled	 ; 
	ldi r31,1	 ; ,
	sub r12,r31	 ;  ivtmp.83,
	sbc r13,__zero_reg__	 ;  ivtmp.83
	cpse r24,__zero_reg__	 ; ,
	rjmp .L95	 ; 
	call UzenetPlatformWaitFrame	 ; 
	rjmp .L82	 ; 
.L101:
	movw r24,r6	 ; , baud
	movw r22,r4	 ; , baud
	call UzenetPlatformUartReopen	 ; 
	call UzenetPlatformUartFlushRx	 ; 
	ldi r24,lo8(__c.1957)	 ; ,
	ldi r25,hi8(__c.1957)	 ; ,
	call uart_put_text	 ; 
	mov r24,r15	 ; , verify_timeout_frames
	mov r25,r16	 ; , verify_timeout_frames
	call wait_ok	 ; 
	sbiw r24,0	 ;  r,
	breq .+2	 ; 
	rjmp .L96	 ; 
	call UzenetPlatformUartFlushRx	 ; 
	ldi r24,lo8(__c.1942)	 ; ,
	ldi r25,hi8(__c.1942)	 ; ,
	call uart_put_text	 ; 
	mov r12,r15	 ;  verify_timeout_frames, verify_timeout_frames
	mov r13,r16	 ;  verify_timeout_frames, verify_timeout_frames
	ldi r17,0	 ;  ep
	mov r14,__zero_reg__	 ;  op
.L85:
	cp r12,__zero_reg__	 ;  verify_timeout_frames
	cpc r13,__zero_reg__	 ;  verify_timeout_frames
	breq .L93	 ; ,
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L95	 ; 
.L89:
	call UzenetPlatformUartGet	 ; 
	movw r10,r24	 ;  r,
	sbrc r25,7	 ;  r,
	rjmp .L102	 ; 
	ldi r24,lo8(62)	 ; ,
	cp r10,r24	 ;  r,
	breq .L88	 ; ,
	mov r20,r10	 ; , r
	mov r22,r14	 ; , op
	ldi r24,lo8(ok.1920)	 ; ,
	ldi r25,hi8(ok.1920)	 ; ,
	call token_step	 ; 
	mov r14,r24	 ;  op,
	mov r20,r10	 ; , r
	mov r22,r17	 ; , ep
	ldi r24,lo8(err.1921)	 ; ,
	ldi r25,hi8(err.1921)	 ; ,
	call token_step	 ; 
	mov r17,r24	 ;  ep,
	cpi r24,lo8(-1)	 ;  ep,
	brne .L89	 ; ,
	rjmp .L93	 ; 
.L102:
	ldi r25,1	 ; ,
	sub r12,r25	 ;  verify_timeout_frames,
	sbc r13,__zero_reg__	 ;  verify_timeout_frames
	call UzenetPlatformWaitFrame	 ; 
	rjmp .L85	 ; 
.L93:
	ldi r24,lo8(5)	 ;  D.2330,
	ldi r25,0	 ;  D.2330
	rjmp .L96	 ; 
.L88:
	mov r24,r15	 ; , verify_timeout_frames
	mov r25,r16	 ; , verify_timeout_frames
/* epilogue start */
	adiw r28,10	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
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
	pop r5	 ; 
	pop r4	 ; 
	pop r3	 ; 
	jmp UzenetBootWaitForLink	 ; 
.L95:
	ldi r24,lo8(6)	 ;  D.2330,
	ldi r25,0	 ;  D.2330
.L96:
/* epilogue start */
	adiw r28,10	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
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
	pop r5	 ; 
	pop r4	 ; 
	pop r3	 ; 
	ret
	.size	UzenetBootSetCurrentBaud, .-UzenetBootSetCurrentBaud
	.section	.text.UzenetBootRestoreDefaultBaud,"ax",@progbits
.global	UzenetBootRestoreDefaultBaud
	.type	UzenetBootRestoreDefaultBaud, @function
UzenetBootRestoreDefaultBaud:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r18,r22	 ;  verify_timeout_frames, verify_timeout_frames
	movw r20,r24	 ; , settle_frames
	ldi r22,lo8(-128)	 ; ,
	ldi r23,lo8(37)	 ; ,
	ldi r24,0	 ; 
	ldi r25,0	 ; 
	jmp UzenetBootSetCurrentBaud	 ; 
	.size	UzenetBootRestoreDefaultBaud, .-UzenetBootRestoreDefaultBaud
	.section	.rodata.str1.1,"aMS",@progbits,1
.LC0:
	.string	"UzeNet startup failed"
	.section	.text.UzenetBootResultText,"ax",@progbits
.global	UzenetBootResultText
	.type	UzenetBootResultText, @function
UzenetBootResultText:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cpi r24,7	 ;  result,
	cpc r25,__zero_reg__	 ;  result
	brsh .L106	 ; ,
	lsl r24	 ;  tmp46
	rol r25	 ;  tmp46
	movw r30,r24	 ;  tmp47, tmp46
	subi r30,lo8(-(CSWTCH.30))	 ;  tmp47,
	sbci r31,hi8(-(CSWTCH.30))	 ;  tmp47,
	ld r24,Z	 ;  D.2345, CSWTCH.30
	ldd r25,Z+1	 ;  D.2345, CSWTCH.30
	ret
.L106:
	ldi r24,lo8(.LC0)	 ;  D.2345,
	ldi r25,hi8(.LC0)	 ;  D.2345,
	ret
	.size	UzenetBootResultText, .-UzenetBootResultText
	.section	.rodata.str1.1
.LC1:
	.string	"connected"
.LC2:
	.string	"saved TLS link unavailable; run UNTool"
.LC3:
	.string	"saved TLS link failed; run UNTool"
.LC4:
	.string	"UzeNet raw send failed"
.LC5:
	.string	"UzeNet did not accept ROM identity"
.LC6:
	.string	"ESP current-baud switch failed"
.LC7:
	.string	"cancelled"
	.section	.rodata.CSWTCH.30,"a",@progbits
	.type	CSWTCH.30, @object
	.size	CSWTCH.30, 14
CSWTCH.30:
	.word	.LC1
	.word	.LC2
	.word	.LC3
	.word	.LC4
	.word	.LC5
	.word	.LC6
	.word	.LC7
	.section	.progmem.data.err.1921,"a",@progbits
	.type	err.1921, @object
	.size	err.1921, 8
err.1921:
	.string	"ERROR\r\n"
	.section	.progmem.data.ok.1920,"a",@progbits
	.type	ok.1920, @object
	.size	ok.1920, 5
ok.1920:
	.string	"OK\r\n"
	.section	.progmem.data.__c.1942,"a",@progbits
	.type	__c.1942, @object
	.size	__c.1942, 13
__c.1942:
	.string	"AT+CIPSEND\r\n"
	.section	.progmem.data.fail_token.1903,"a",@progbits
	.type	fail_token.1903, @object
	.size	fail_token.1903, 7
fail_token.1903:
	.string	"FAIL\r\n"
	.section	.progmem.data.error_token.1902,"a",@progbits
	.type	error_token.1902, @object
	.size	error_token.1902, 8
error_token.1902:
	.string	"ERROR\r\n"
	.section	.progmem.data.ok_token.1901,"a",@progbits
	.type	ok_token.1901, @object
	.size	ok_token.1901, 5
ok_token.1901:
	.string	"OK\r\n"
	.section	.progmem.data.__c.1937,"a",@progbits
	.type	__c.1937, @object
	.size	__c.1937, 5
__c.1937:
	.string	"AT\r\n"
	.section	.progmem.data.__c.1957,"a",@progbits
	.type	__c.1957, @object
	.size	__c.1957, 5
__c.1957:
	.string	"AT\r\n"
	.section	.progmem.data.__c.1952,"a",@progbits
	.type	__c.1952, @object
	.size	__c.1952, 11
__c.1952:
	.string	",8,1,0,0\r\n"
	.section	.progmem.data.__c.1950,"a",@progbits
	.type	__c.1950, @object
	.size	__c.1950, 13
__c.1950:
	.string	"AT+UART_CUR="
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
