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
 ;  options passed:  -I client-programs/Contra/src/net/shared
 ;  -imultilib avr5 -D__AVR_ATmega644__ -D__AVR_DEVICE_NAME__=atmega644
 ;  -D F_CPU=28636360UL
 ;  client-programs/Contra/src/net/shared/uzenet_boot_client.c -mn-flash=1
 ;  -mno-skip-bug -mmcu=avr5 -auxbase-strip /tmp/contra_bootstrap.s -Os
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

	.section	.text.un_crc8_step,"ax",@progbits
	.type	un_crc8_step, @function
un_crc8_step:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	eor r24,r22	 ;  crc, b
	ldi r25,lo8(8)	 ;  D.2266,
	ldi r19,lo8(7)	 ;  tmp54,
.L4:
	mov r18,r24	 ;  crc, crc
	lsl r18	 ;  crc
	sbrs r24,7	 ;  crc,
	rjmp .L2	 ; 
	mov r24,r18	 ;  crc, crc
	eor r24,r19	 ;  crc, tmp54
	rjmp .L3	 ; 
.L2:
	mov r24,r18	 ;  crc, crc
.L3:
	subi r25,lo8(-(-1))	 ;  D.2266,
	brne .L4	 ; ,
/* epilogue start */
	ret
	.size	un_crc8_step, .-un_crc8_step
	.section	.text.un_tx_escaped,"ax",@progbits
	.type	un_tx_escaped, @function
un_tx_escaped:
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	ldi r25,lo8(-125)	 ;  D.2272,
	add r25,r24	 ;  D.2272, b
	cpi r25,lo8(2)	 ;  D.2272,
	brsh .L8	 ; ,
	mov r28,r24	 ;  b, b
	ldi r24,lo8(125)	 ; ,
	call UzenetPlatformUartPut	 ; 
	ldi r24,lo8(32)	 ;  tmp47,
	eor r24,r28	 ; , b
.L8:
/* epilogue start */
	pop r28	 ; 
	jmp UzenetPlatformUartPut	 ; 
	.size	un_tx_escaped, .-un_tx_escaped
	.section	.text.un_send_frame,"ax",@progbits
	.type	un_send_frame, @function
un_send_frame:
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
	mov r28,r24	 ;  type, type
	movw r14,r22	 ; ,
	mov r16,r20	 ;  len, len
	mov r22,r24	 ; , type
	ldi r24,0	 ; 
	call un_crc8_step	 ; 
	mov r17,r24	 ;  crc,
	ldi r24,lo8(126)	 ; ,
	call UzenetPlatformUartPut	 ; 
	mov r24,r28	 ; , type
	call un_tx_escaped	 ; 
	movw r28,r14	 ; ,
	add r14,r16	 ;  D.2288, len
	adc r15,__zero_reg__	 ;  D.2288
.L10:
	cp r28,r14	 ;  ivtmp.66, D.2288
	cpc r29,r15	 ;  ivtmp.66, D.2288
	breq .L12	 ; ,
	ld r16,Y+	 ;  D.2285, MEM[base: _26, offset: 0B]
	mov r22,r16	 ; , D.2285
	mov r24,r17	 ; , crc
	call un_crc8_step	 ; 
	mov r17,r24	 ;  crc,
	mov r24,r16	 ; , D.2285
	call un_tx_escaped	 ; 
	rjmp .L10	 ; 
.L12:
	mov r24,r17	 ; , crc
	call un_tx_escaped	 ; 
	ldi r24,lo8(126)	 ; ,
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	jmp UzenetPlatformUartPut	 ; 
	.size	un_send_frame, .-un_send_frame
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
	.section	.text.un_recv_frame,"ax",@progbits
	.type	un_recv_frame, @function
un_recv_frame:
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
	movw r14,r24	 ;  buf, buf
	mov r9,r22	 ;  max_len, max_len
	movw r12,r20	 ;  timeout_frames, timeout_frames
	movw r10,r18	 ;  cancelled, cancelled
	movw r30,r18	 ; , cancelled
	st Z,__zero_reg__	 ;  *cancelled_19(D),
	ldi r28,0	 ;  count
	ldi r29,0	 ;  flags
	ldi r24,lo8(32)	 ; ,
	mov r8,r24	 ;  tmp85,
	mov r7,r14	 ;  ivtmp.76, buf
.L15:
	cp r12,__zero_reg__	 ;  timeout_frames
	cpc r13,__zero_reg__	 ;  timeout_frames
	brne .+2	 ; 
	rjmp .L36	 ; 
	call UzenetPlatformCancelled	 ; 
	tst r24	 ; 
	breq .L17	 ; ,
	ldi r24,lo8(1)	 ;  tmp70,
	movw r30,r10	 ; , cancelled
	st Z,r24	 ;  *cancelled_19(D), tmp70
	rjmp .L36	 ; 
.L26:
	mov r18,r24	 ;  b, r
	cpi r24,lo8(126)	 ;  b,
	breq .L37	 ; ,
	sbrc r29,0	 ;  flags,
	rjmp .L38	 ; 
.L17:
	call UzenetPlatformUartGet	 ; 
	sbrs r25,7	 ;  r,
	rjmp .L26	 ; 
	rjmp .L39	 ; 
.L37:
	cpi r29,lo8(1)	 ;  flags,
	brne .L28	 ; ,
	cpi r28,lo8(2)	 ;  count,
	brlo .L30	 ; ,
	movw r16,r14	 ; ,
	ldi r24,0	 ;  crc
.L21:
	movw r30,r16	 ; , ivtmp.76
	ld r22,Z+	 ;  D.2304, MEM[base: _56, offset: 0B]
	movw r16,r30	 ;  ivtmp.76,
	call un_crc8_step	 ; 
	mov r25,r16	 ;  i,
	sub r25,r7	 ;  i, ivtmp.76
	cp r25,r28	 ;  i, count
	brlo .L21	 ; ,
	cpse r24,__zero_reg__	 ;  crc,
	rjmp .L30	 ; 
	ldi r24,lo8(-1)	 ;  D.2305,
	add r24,r28	 ;  D.2305, count
	rjmp .L18	 ; 
.L38:
	sbrc r29,2	 ;  flags,
	rjmp .L17	 ; 
	sbrs r29,1	 ;  flags,
	rjmp .L22	 ; 
	andi r29,lo8(-3)	 ;  flags,
	ldi r18,lo8(-93)	 ;  D.2304,
	add r18,r24	 ;  D.2304, r
	cpi r18,lo8(2)	 ;  D.2304,
	brsh .L35	 ; ,
	mov r18,r8	 ;  b, tmp85
	eor r18,r24	 ;  b, r
	rjmp .L24	 ; 
.L22:
	cpi r24,lo8(125)	 ;  b,
	brne .L24	 ; ,
	ori r29,lo8(2)	 ;  flags,
	rjmp .L17	 ; 
.L24:
	cp r28,r9	 ;  count, max_len
	brlo .L25	 ; ,
.L35:
	ori r29,lo8(4)	 ;  flags,
	rjmp .L17	 ; 
.L25:
	movw r30,r14	 ;  tmp78, buf
	add r30,r28	 ;  tmp78, count
	adc r31,__zero_reg__	 ;  tmp78
	st Z,r18	 ;  *_52, b
	subi r28,lo8(-(1))	 ;  count,
	rjmp .L17	 ; 
.L28:
	ldi r28,0	 ;  count
	ldi r29,lo8(1)	 ;  flags,
	rjmp .L17	 ; 
.L30:
	ldi r28,0	 ;  count
	rjmp .L17	 ; 
.L39:
	ldi r31,1	 ; ,
	sub r12,r31	 ;  timeout_frames,
	sbc r13,__zero_reg__	 ;  timeout_frames
	call UzenetPlatformWaitFrame	 ; 
	rjmp .L15	 ; 
.L36:
	ldi r24,0	 ;  D.2305
.L18:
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
	.size	un_recv_frame, .-un_recv_frame
	.section	.text.pa7_query_link,"ax",@progbits
	.type	pa7_query_link, @function
pa7_query_link:
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	sbiw r28,14	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
/* prologue: function */
/* frame size = 14 */
/* stack size = 20 */
.L__stack_usage = 20
	movw r14,r24	 ;  timeout_frames, timeout_frames
	movw r16,r22	 ;  info, info
	std Y+14,__zero_reg__	 ;  action,
	std Y+13,__zero_reg__	 ;  cancelled,
	ldi r20,lo8(1)	 ; ,
	movw r22,r28	 ; ,
	subi r22,-14	 ; ,
	sbci r23,-1	 ; ,
	ldi r24,lo8(11)	 ; ,
	call un_send_frame	 ; 
	movw r18,r28	 ; ,
	subi r18,-13	 ; ,
	sbci r19,-1	 ; ,
	movw r20,r14	 ; , timeout_frames
	ldi r22,lo8(12)	 ; ,
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call un_recv_frame	 ; 
	ldd r25,Y+13	 ;  cancelled, cancelled
	cpse r25,__zero_reg__	 ;  cancelled,
	rjmp .L42	 ; 
	cpi r24,lo8(9)	 ;  n,
	brne .L44	 ; ,
	ldd r24,Y+1	 ;  rx, rx
	cpi r24,lo8(-117)	 ;  rx,
	brne .L44	 ; ,
	cp r16,__zero_reg__	 ;  info
	cpc r17,__zero_reg__	 ;  info
	breq .L45	 ; ,
	ldd r24,Y+2	 ;  rx, rx
	movw r30,r16	 ; , info
	st Z,r24	 ;  info_12(D)->saved, rx
	ldd r24,Y+3	 ;  rx, rx
	std Z+1,r24	 ;  info_12(D)->state, rx
	ldd r24,Y+4	 ;  rx, rx
	std Z+2,r24	 ;  info_12(D)->wifi_connected, rx
	ldd r24,Y+5	 ;  rx, rx
	std Z+3,r24	 ;  info_12(D)->tls_open, rx
	ldd r24,Y+6	 ;  MEM[(uint8_t[12] *)&rx + 5B], MEM[(uint8_t[12] *)&rx + 5B]
	ldd r25,Y+7	 ;  MEM[(uint8_t[12] *)&rx + 5B], MEM[(uint8_t[12] *)&rx + 5B]
	ldd r26,Y+8	 ;  MEM[(uint8_t[12] *)&rx + 5B], MEM[(uint8_t[12] *)&rx + 5B]
	ldd r27,Y+9	 ;  MEM[(uint8_t[12] *)&rx + 5B], MEM[(uint8_t[12] *)&rx + 5B]
	std Z+4,r24	 ;  info_12(D)->build_id, MEM[(uint8_t[12] *)&rx + 5B]
	std Z+5,r25	 ;  info_12(D)->build_id, MEM[(uint8_t[12] *)&rx + 5B]
	std Z+6,r26	 ;  info_12(D)->build_id, MEM[(uint8_t[12] *)&rx + 5B]
	std Z+7,r27	 ;  info_12(D)->build_id, MEM[(uint8_t[12] *)&rx + 5B]
	rjmp .L45	 ; 
.L42:
	ldi r24,lo8(6)	 ;  D.2311,
	ldi r25,0	 ;  D.2311
	rjmp .L41	 ; 
.L44:
	ldi r24,lo8(5)	 ;  D.2311,
	ldi r25,0	 ;  D.2311
	rjmp .L41	 ; 
.L45:
	ldi r24,0	 ;  D.2311
	ldi r25,0	 ;  D.2311
.L41:
/* epilogue start */
	adiw r28,14	 ; ,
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
	ret
	.size	pa7_query_link, .-pa7_query_link
	.section	.text.UzenetPlatformLinkPin,"ax",@progbits
	.weak	UzenetPlatformLinkPin
	.type	UzenetPlatformLinkPin, @function
UzenetPlatformLinkPin:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cbi 0x2,7	 ; ,
	tst r24	 ;  low
	breq .L47	 ; ,
	sbi 0x1,7	 ; ,
	ret
.L47:
	cbi 0x1,7	 ; ,
	ret
	.size	UzenetPlatformLinkPin, .-UzenetPlatformLinkPin
	.section	.text.pa7_exit,"ax",@progbits
	.type	pa7_exit, @function
pa7_exit:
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
/* stack size = 14 */
.L__stack_usage = 14
	std Y+10,r24	 ;  mode, mode
	movw r16,r22	 ;  timeout_frames, timeout_frames
	std Y+9,__zero_reg__	 ;  cancelled,
	ldi r20,lo8(1)	 ; ,
	movw r22,r28	 ; ,
	subi r22,-10	 ; ,
	sbci r23,-1	 ; ,
	ldi r24,lo8(3)	 ; ,
	call un_send_frame	 ; 
	movw r18,r28	 ; ,
	subi r18,-9	 ; ,
	sbci r19,-1	 ; ,
	movw r20,r16	 ; , timeout_frames
	ldi r22,lo8(8)	 ; ,
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call un_recv_frame	 ; 
	ldd r25,Y+9	 ;  cancelled, cancelled
	tst r25	 ;  cancelled
	breq .L50	 ; ,
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
	ldi r24,lo8(6)	 ;  D.2326,
	ldi r25,0	 ;  D.2326
	rjmp .L51	 ; 
.L50:
	cpi r24,lo8(1)	 ;  n,
	brne .L52	 ; ,
	ldd r24,Y+1	 ;  rx, rx
	cpi r24,lo8(-125)	 ;  rx,
	breq .L53	 ; ,
.L52:
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
	ldi r24,lo8(5)	 ;  D.2326,
	ldi r25,0	 ;  D.2326
	rjmp .L51	 ; 
.L53:
	call UzenetPlatformWaitFrame	 ; 
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
	call UzenetPlatformUartFlushRx	 ; 
	ldi r24,0	 ;  D.2326
	ldi r25,0	 ;  D.2326
.L51:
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
	ret
	.size	pa7_exit, .-pa7_exit
	.section	.text.UzenetPlatformLinkPinRead,"ax",@progbits
	.weak	UzenetPlatformLinkPinRead
	.type	UzenetPlatformLinkPinRead, @function
UzenetPlatformLinkPinRead:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	in r24,0	 ;  D.2330, MEM[(volatile uint8_t *)32B]
	rol r24	 ; 
	clr r24	 ; 
	rol r24	 ; 
	ret
	.size	UzenetPlatformLinkPinRead, .-UzenetPlatformLinkPinRead
	.section	.text.pa7_enter,"ax",@progbits
	.type	pa7_enter, @function
pa7_enter:
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
	sbiw r28,17	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
/* prologue: function */
/* frame size = 17 */
/* stack size = 22 */
.L__stack_usage = 22
	movw r16,r24	 ;  timeout_frames, timeout_frames
	std Y+17,__zero_reg__	 ;  cancelled,
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
	call UzenetPlatformUartFlushRx	 ; 
	mov r15,__zero_reg__	 ;  high_frames
.L60:
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L81	 ; 
	cp r16,__zero_reg__	 ;  timeout_frames
	cpc r17,__zero_reg__	 ;  timeout_frames
	brne .+2	 ; 
	rjmp .L82	 ; 
	subi r16,1	 ;  timeout_frames,
	sbc r17,__zero_reg__	 ;  timeout_frames
	call UzenetPlatformLinkPinRead	 ; 
	tst r24	 ; 
	breq .L71	 ; ,
	inc r15	 ;  high_frames
	rjmp .L59	 ; 
.L71:
	mov r15,__zero_reg__	 ;  high_frames
.L59:
	call UzenetPlatformWaitFrame	 ; 
	ldi r24,lo8(6)	 ; ,
	cp r24,r15	 ; , high_frames
	brsh .L60	 ; ,
	ldi r24,lo8(1)	 ; ,
	call UzenetPlatformLinkPin	 ; 
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L69	 ; 
	call UzenetPlatformWaitFrame	 ; 
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L69	 ; 
	call UzenetPlatformWaitFrame	 ; 
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
	rjmp .L62	 ; 
.L65:
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L81	 ; 
	cp r16,__zero_reg__	 ;  timeout_frames
	cpc r17,__zero_reg__	 ;  timeout_frames
	brne .+2	 ; 
	rjmp .L82	 ; 
	subi r16,1	 ;  timeout_frames,
	sbc r17,__zero_reg__	 ;  timeout_frames
	call UzenetPlatformWaitFrame	 ; 
.L62:
	call UzenetPlatformLinkPinRead	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L65	 ; 
.L66:
	call UzenetPlatformLinkPinRead	 ; 
	tst r24	 ; 
	breq .L67	 ; ,
	call UzenetPlatformUartFlushRx	 ; 
	ldi r24,lo8(1)	 ; ,
	call UzenetPlatformLinkPin	 ; 
	cp r16,__zero_reg__	 ;  timeout_frames
	cpc r17,__zero_reg__	 ;  timeout_frames
	breq .L72	 ; ,
	movw r20,r16	 ; ,
.L68:
	movw r18,r28	 ; ,
	subi r18,-17	 ; ,
	sbci r19,-1	 ; ,
	ldi r22,lo8(16)	 ; ,
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call un_recv_frame	 ; 
	ldd r25,Y+17	 ;  cancelled, cancelled
	tst r25	 ;  cancelled
	breq .L83	 ; ,
.L69:
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
.L81:
	ldi r24,lo8(6)	 ;  D.2356,
	ldi r25,0	 ;  D.2356
	rjmp .L57	 ; 
.L67:
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L81	 ; 
	cp r16,__zero_reg__	 ;  timeout_frames
	cpc r17,__zero_reg__	 ;  timeout_frames
	breq .L82	 ; ,
	subi r16,1	 ;  timeout_frames,
	sbc r17,__zero_reg__	 ;  timeout_frames
	call UzenetPlatformWaitFrame	 ; 
	rjmp .L66	 ; 
.L72:
	ldi r20,lo8(30)	 ;  D.2357,
	ldi r21,0	 ;  D.2357
	rjmp .L68	 ; 
.L83:
	cpi r24,lo8(11)	 ;  i,
	brne .L70	 ; ,
	ldd r24,Y+1	 ;  rx, rx
	cpi r24,lo8(-128)	 ;  rx,
	brne .L70	 ; ,
	ldd r24,Y+2	 ;  rx, rx
	cpi r24,lo8(85)	 ;  rx,
	brne .L70	 ; ,
	ldd r24,Y+3	 ;  rx, rx
	cpi r24,lo8(78)	 ;  rx,
	brne .L70	 ; ,
	ldd r24,Y+4	 ;  rx, rx
	cpi r24,lo8(4)	 ;  rx,
	breq .L73	 ; ,
.L70:
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
.L82:
	ldi r24,lo8(5)	 ;  D.2356,
	ldi r25,0	 ;  D.2356
	rjmp .L57	 ; 
.L73:
	ldi r24,0	 ;  D.2356
	ldi r25,0	 ;  D.2356
.L57:
/* epilogue start */
	adiw r28,17	 ; ,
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
	ret
	.size	pa7_enter, .-pa7_enter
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
/* stack size = 9 */
.L__stack_usage = 9
	movw r28,r24	 ;  timeout_frames, timeout_frames
	ldi r17,0	 ;  windows
	ldi r24,lo8(3)	 ; ,
	mov r11,r24	 ;  tmp65,
.L86:
	sbiw r28,0	 ;  timeout_frames,
	brne .+2	 ; 
	rjmp .L108	 ; 
	call UzenetPlatformCancelled	 ; 
	tst r24	 ; 
	breq .L87	 ; ,
.L99:
	ldi r24,lo8(6)	 ;  D.2382,
	ldi r25,0	 ;  D.2382
	rjmp .L107	 ; 
.L87:
	cpse r17,__zero_reg__	 ;  windows,
	rjmp .L100	 ; 
	ldi r24,lo8(20)	 ;  timeout_frames,
	ldi r25,0	 ;  timeout_frames
	rjmp .L89	 ; 
.L100:
	ldi r24,lo8(60)	 ;  timeout_frames,
	ldi r25,0	 ;  timeout_frames
.L89:
	movw r14,r28	 ;  timeout_frames, timeout_frames
	cp r24,r28	 ;  timeout_frames, timeout_frames
	cpc r25,r29	 ;  timeout_frames, timeout_frames
	brsh .L90	 ; ,
	movw r14,r24	 ;  timeout_frames, timeout_frames
.L90:
	mov r24,r17	 ; , windows
	mov r22,r11	 ; , tmp65
	call __udivmodqi4
	cpi r25,lo8(1)	 ;  D.2383,
	brne .L91	 ; ,
	ldi r24,lo8(1)	 ; ,
	call UzenetPlatformLinkPin	 ; 
	ldi r16,lo8(12)	 ;  D.2385,
.L92:
	call UzenetPlatformWaitFrame	 ; 
	subi r16,lo8(-(-1))	 ;  D.2385,
	brne .L92	 ; ,
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
.L91:
	cpi r17,lo8(-1)	 ;  windows,
	breq .L93	 ; ,
	subi r17,lo8(-(1))	 ;  windows,
.L93:
	ldi r24,lo8(55)	 ; ,
	call UzenetPlatformUartPut	 ; 
	movw r12,r14	 ;  timeout_frames, timeout_frames
.L97:
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L94	 ; 
.L95:
	call UzenetPlatformUartGet	 ; 
	sbrc r25,7	 ;  r,
	rjmp .L109	 ; 
	cpi r24,lo8(56)	 ;  r,
	brne .L95	 ; ,
	ldi r24,0	 ;  D.2382
	ldi r25,0	 ;  D.2382
	rjmp .L107	 ; 
.L109:
	ldi r24,1	 ; ,
	sub r12,r24	 ;  timeout_frames,
	sbc r13,__zero_reg__	 ;  timeout_frames
	call UzenetPlatformWaitFrame	 ; 
	cp r12,__zero_reg__	 ;  timeout_frames
	cpc r13,__zero_reg__	 ;  timeout_frames
	brne .L97	 ; ,
	rjmp .L94	 ; 
.L108:
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L99	 ; 
	ldi r24,lo8(1)	 ;  D.2382,
	ldi r25,0	 ;  D.2382
	rjmp .L107	 ; 
.L94:
	sub r28,r14	 ;  timeout_frames, timeout_frames
	sbc r29,r15	 ;  timeout_frames, timeout_frames
	rjmp .L86	 ; 
.L107:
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
	rjmp .L123	 ; 
	call UzenetBootWaitForLink	 ; 
	sbiw r24,0	 ;  result,
	breq .+2	 ; 
	rjmp .L112	 ; 
	ldi r24,lo8(32)	 ; ,
	call UzenetPlatformUartPut	 ; 
	movw r10,r28	 ;  D.2416, ivtmp.141
	ldi r24,8	 ; ,
	add r10,r24	 ;  D.2416,
	adc r11,__zero_reg__	 ;  D.2416
.L113:
	ld r24,Y+	 ; , MEM[base: _71, offset: 0B]
	call UzenetPlatformUartPut	 ; 
	cp r28,r10	 ;  ivtmp.141, D.2416
	cpc r29,r11	 ;  ivtmp.141, D.2416
	brne .L113	 ; ,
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
	rjmp .L125	 ; 
	ldi r29,lo8(10)	 ;  D.2415,
	rjmp .L114	 ; 
.L125:
	ldi r29,lo8(3)	 ;  D.2415,
.L114:
	cp r14,__zero_reg__	 ;  reply
	cpc r15,__zero_reg__	 ;  reply
	breq .L115	 ; ,
	movw r30,r14	 ; , reply
	st Z,__zero_reg__	 ;  reply_29(D)->length,
.L115:
	mov r13,__zero_reg__	 ;  started
	ldi r28,0	 ;  stored
.L116:
	cp r16,__zero_reg__	 ;  reply_timeout_frames
	cpc r17,__zero_reg__	 ;  reply_timeout_frames
	breq .L136	 ; ,
	call UzenetPlatformCancelled	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L137	 ; 
.L117:
	call UzenetPlatformUartGet	 ; 
	sbrc r25,7	 ;  r,
	rjmp .L138	 ; 
	cpse r13,__zero_reg__	 ;  started,
	rjmp .L118	 ; 
	cpi r24,lo8(54)	 ;  b,
	brne .L117	 ; ,
	clr r13	 ;  started
	inc r13	 ;  started
.L118:
	cp r14,__zero_reg__	 ;  reply
	cpc r15,__zero_reg__	 ;  reply
	breq .L120	 ; ,
	movw r30,r14	 ;  tmp78, reply
	add r30,r28	 ;  tmp78, stored
	adc r31,__zero_reg__	 ;  tmp78
	std Z+1,r24	 ;  reply_29(D)->bytes, r
.L120:
	subi r28,lo8(-(1))	 ;  stored,
	cpse r29,r28	 ;  D.2415, stored
	rjmp .L117	 ; 
	cp r14,__zero_reg__	 ;  reply
	cpc r15,__zero_reg__	 ;  reply
	breq .L127	 ; ,
	movw r30,r14	 ; , reply
	st Z,r29	 ;  reply_29(D)->length, D.2415
	rjmp .L127	 ; 
.L138:
	subi r16,1	 ;  reply_timeout_frames,
	sbc r17,__zero_reg__	 ;  reply_timeout_frames
	call UzenetPlatformWaitFrame	 ; 
	rjmp .L116	 ; 
.L136:
	ldi r24,lo8(4)	 ;  D.2414,
	rjmp .L135	 ; 
.L123:
	ldi r24,lo8(3)	 ;  D.2414,
	rjmp .L135	 ; 
.L137:
	ldi r24,lo8(6)	 ;  D.2414,
	rjmp .L135	 ; 
.L127:
	ldi r24,0	 ;  D.2414
.L135:
	ldi r25,0	 ;  D.2414
.L112:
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
	.section	.text.UzenetBootQueryLink,"ax",@progbits
.global	UzenetBootQueryLink
	.type	UzenetBootQueryLink, @function
UzenetBootQueryLink:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r16,r22	 ;  info, info
	movw r28,r24	 ;  cmd_frames, timeout_frames
	cpi r24,120	 ;  cmd_frames,
	cpc r25,__zero_reg__	 ;  cmd_frames
	brsh .L140	 ; ,
	ldi r28,lo8(120)	 ;  cmd_frames,
	ldi r29,0	 ;  cmd_frames
.L140:
	movw r24,r28	 ; , cmd_frames
	call pa7_enter	 ; 
	sbiw r24,0	 ;  r,
	brne .L141	 ; ,
	movw r22,r16	 ; , info
	movw r24,r28	 ; , cmd_frames
	call pa7_query_link	 ; 
	movw r16,r24	 ;  r,
	or r24,r25	 ;  r
	breq .L142	 ; ,
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
	movw r24,r16	 ; ,
	rjmp .L141	 ; 
.L142:
	movw r22,r28	 ; , cmd_frames
	ldi r24,0	 ; 
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	jmp pa7_exit	 ; 
.L141:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	UzenetBootQueryLink, .-UzenetBootQueryLink
	.section	.text.UzenetBootConfigurePassthrough,"ax",@progbits
.global	UzenetBootConfigurePassthrough
	.type	UzenetBootConfigurePassthrough, @function
UzenetBootConfigurePassthrough:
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
	sbiw r28,17	 ; ,
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29	 ; ,
	out __SREG__,__tmp_reg__
	out __SP_L__,r28	 ; ,
/* prologue: function */
/* frame size = 17 */
/* stack size = 34 */
.L__stack_usage = 34
	movw r6,r12	 ;  info, info
	std Y+17,__zero_reg__	 ;  cancelled,
	cp r22,__zero_reg__	 ;  baud
	cpc r23,__zero_reg__	 ;  baud
	cpc r24,__zero_reg__	 ;  baud
	cpc r25,__zero_reg__	 ;  baud
	breq .L145	 ; ,
	movw r8,r22	 ;  D.2437, baud
	movw r10,r24	 ;  D.2437, baud
	ldi r21,44	 ; ,
	sub r8,r21	 ;  D.2437,
	ldi r21,1	 ; ,
	sbc r9,r21	 ;  D.2437,
	sbc r10,__zero_reg__	 ;  D.2437
	sbc r11,__zero_reg__	 ;  D.2437
	ldi r21,21	 ; ,
	cp r8,r21	 ;  D.2437,
	ldi r21,65	 ; ,
	cpc r9,r21	 ;  D.2437,
	ldi r21,15	 ; ,
	cpc r10,r21	 ;  D.2437,
	cpc r11,__zero_reg__	 ;  D.2437
	brlo .+2	 ; 
	rjmp .L157	 ; 
.L145:
	mov r5,r14	 ;  cmd_frames, verify_timeout_frames
	mov r13,r15	 ;  cmd_frames, verify_timeout_frames
	ldi r21,120	 ; ,
	cp r14,r21	 ;  verify_timeout_frames,
	cpc r15,__zero_reg__	 ;  verify_timeout_frames
	brsh .L147	 ; ,
	ldi r21,lo8(120)	 ; ,
	mov r5,r21	 ;  cmd_frames,
	mov r13,__zero_reg__	 ;  cmd_frames
.L147:
	mov r3,r17	 ;  settle_frames, settle_frames
	mov r17,r16	 ;  settle_frames, settle_frames
	mov r16,r19	 ;  features_mask, features_mask
	mov r12,r18	 ;  features_mask, features_mask
	mov r4,r20	 ;  set_features, set_features
	movw r8,r22	 ;  baud, baud
	movw r10,r24	 ;  baud, baud
	mov r24,r5	 ; , cmd_frames
	mov r25,r13	 ; , cmd_frames
	call pa7_enter	 ; 
	sbiw r24,0	 ;  r,
	breq .+2	 ; 
	rjmp .L146	 ; 
	cp r6,__zero_reg__	 ;  info
	cpc r7,__zero_reg__	 ;  info
	breq .L148	 ; ,
	movw r22,r6	 ; , info
	mov r24,r5	 ; , cmd_frames
	mov r25,r13	 ; , cmd_frames
	call pa7_query_link	 ; 
	movw r6,r24	 ;  r,
	or r24,r25	 ;  r
	breq .L148	 ; ,
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
	movw r24,r6	 ; ,
	rjmp .L146	 ; 
.L148:
	tst r4	 ;  set_features
	breq .L149	 ; ,
	std Y+13,r12	 ;  payload, features_mask
	std Y+14,r16	 ;  payload, features_mask
	ldi r20,lo8(2)	 ; ,
	movw r22,r28	 ; ,
	subi r22,-13	 ; ,
	sbci r23,-1	 ; ,
	ldi r24,lo8(10)	 ; ,
	call un_send_frame	 ; 
	movw r18,r28	 ; ,
	subi r18,-17	 ; ,
	sbci r19,-1	 ; ,
	mov r20,r5	 ; , cmd_frames
	mov r21,r13	 ; , cmd_frames
	ldi r22,lo8(12)	 ; ,
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call un_recv_frame	 ; 
	ldd r25,Y+17	 ;  cancelled, cancelled
	tst r25	 ;  cancelled
	breq .L150	 ; ,
.L154:
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
	ldi r24,lo8(6)	 ;  D.2436,
	rjmp .L177	 ; 
.L150:
	cpi r24,lo8(3)	 ;  n,
	breq .L151	 ; ,
.L152:
	ldi r24,0	 ; 
	call UzenetPlatformLinkPin	 ; 
	rjmp .L157	 ; 
.L151:
	ldd r24,Y+1	 ;  rx, rx
	cpi r24,lo8(-118)	 ;  rx,
	brne .L152	 ; ,
.L149:
	cp r8,__zero_reg__	 ;  baud
	cpc r9,__zero_reg__	 ;  baud
	cpc r10,__zero_reg__	 ;  baud
	cpc r11,__zero_reg__	 ;  baud
	breq .L153	 ; ,
	std Y+13,r8	 ;  payload, baud
	std Y+14,r9	 ;  payload, baud
	std Y+15,r10	 ;  payload, baud
	std Y+16,r11	 ;  payload, baud
	ldi r20,lo8(4)	 ; ,
	movw r22,r28	 ; ,
	subi r22,-13	 ; ,
	sbci r23,-1	 ; ,
	ldi r24,lo8(9)	 ; ,
	call un_send_frame	 ; 
	movw r18,r28	 ; ,
	subi r18,-17	 ; ,
	sbci r19,-1	 ; ,
	mov r20,r5	 ; , cmd_frames
	mov r21,r13	 ; , cmd_frames
	ldi r22,lo8(12)	 ; ,
	movw r24,r28	 ; ,
	adiw r24,1	 ; ,
	call un_recv_frame	 ; 
	ldd r25,Y+17	 ;  cancelled, cancelled
	cpse r25,__zero_reg__	 ;  cancelled,
	rjmp .L154	 ; 
	cpi r24,lo8(6)	 ;  n,
	brne .L152	 ; ,
	ldd r24,Y+1	 ;  rx, rx
	cpi r24,lo8(-119)	 ;  rx,
	brne .L152	 ; ,
	mov r24,r17	 ;  wait, settle_frames
	mov r25,r3	 ;  wait, settle_frames
	cpi r24,2	 ;  wait,
	cpc r25,__zero_reg__	 ;  wait
	brsh .L155	 ; ,
	ldi r24,lo8(2)	 ;  wait,
	ldi r25,0	 ;  wait
.L155:
	movw r16,r24	 ;  ivtmp.149, wait
.L156:
	call UzenetPlatformCancelled	 ; 
	subi r16,1	 ;  ivtmp.149,
	sbc r17,__zero_reg__	 ;  ivtmp.149
	cpse r24,__zero_reg__	 ; ,
	rjmp .L154	 ; 
	call UzenetPlatformWaitFrame	 ; 
	cp r16,__zero_reg__	 ;  ivtmp.149
	cpc r17,__zero_reg__	 ;  ivtmp.149
	brne .L156	 ; ,
	movw r24,r10	 ; , baud
	movw r22,r8	 ; , baud
	call UzenetPlatformUartReopen	 ; 
	call UzenetPlatformUartFlushRx	 ; 
.L153:
	mov r22,r5	 ; , cmd_frames
	mov r23,r13	 ; , cmd_frames
	ldi r24,lo8(1)	 ; ,
	call pa7_exit	 ; 
	sbiw r24,0	 ;  r,
	brne .L146	 ; ,
	cp r14,__zero_reg__	 ;  verify_timeout_frames
	cpc r15,__zero_reg__	 ;  verify_timeout_frames
	breq .L160	 ; ,
	movw r24,r14	 ; , verify_timeout_frames
	call UzenetBootWaitForLink	 ; 
	rjmp .L146	 ; 
.L157:
	ldi r24,lo8(5)	 ;  D.2436,
	rjmp .L177	 ; 
.L160:
	ldi r24,0	 ;  D.2436
.L177:
	ldi r25,0	 ;  D.2436
.L146:
/* epilogue start */
	adiw r28,17	 ; ,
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
	.size	UzenetBootConfigurePassthrough, .-UzenetBootConfigurePassthrough
	.section	.text.UzenetBootSetCurrentBaud,"ax",@progbits
.global	UzenetBootSetCurrentBaud
	.type	UzenetBootSetCurrentBaud, @function
UzenetBootSetCurrentBaud:
	push r12	 ; 
	push r13	 ; 
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	movw r12,r22	 ;  D.2447, baud
	movw r14,r24	 ;  D.2447, baud
	ldi r30,44	 ; ,
	sub r12,r30	 ;  D.2447,
	ldi r30,1	 ; ,
	sbc r13,r30	 ;  D.2447,
	sbc r14,__zero_reg__	 ;  D.2447
	sbc r15,__zero_reg__	 ;  D.2447
	ldi r30,21	 ; ,
	cp r12,r30	 ;  D.2447,
	ldi r30,65	 ; ,
	cpc r13,r30	 ;  D.2447,
	ldi r30,15	 ; ,
	cpc r14,r30	 ;  D.2447,
	cpc r15,__zero_reg__	 ;  D.2447
	brsh .L180	 ; ,
	movw r14,r18	 ;  verify_timeout_frames, verify_timeout_frames
	movw r16,r20	 ;  settle_frames, settle_frames
	mov r12,__zero_reg__	 ; 
	mov r13,__zero_reg__	 ; 
	ldi r18,0	 ; 
	ldi r19,0	 ; 
	ldi r20,0	 ; 
	call UzenetBootConfigurePassthrough	 ; 
	rjmp .L179	 ; 
.L180:
	ldi r24,lo8(5)	 ;  D.2446,
	ldi r25,0	 ;  D.2446
.L179:
/* epilogue start */
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	ret
	.size	UzenetBootSetCurrentBaud, .-UzenetBootSetCurrentBaud
	.section	.text.UzenetBootRestoreDefaultBaud,"ax",@progbits
.global	UzenetBootRestoreDefaultBaud
	.type	UzenetBootRestoreDefaultBaud, @function
UzenetBootRestoreDefaultBaud:
	push r12	 ; 
	push r13	 ; 
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	mov r12,__zero_reg__	 ; 
	mov r13,__zero_reg__	 ; 
	movw r14,r22	 ; , verify_timeout_frames
	movw r16,r24	 ; , settle_frames
	ldi r18,0	 ; 
	ldi r19,0	 ; 
	ldi r20,0	 ; 
	ldi r22,lo8(-128)	 ; ,
	ldi r23,lo8(37)	 ; ,
	ldi r24,0	 ; 
	ldi r25,0	 ; 
	call UzenetBootConfigurePassthrough	 ; 
/* epilogue start */
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	ret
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
	cpi r24,9	 ;  result,
	cpc r25,__zero_reg__	 ;  result
	brsh .L184	 ; ,
	lsl r24	 ;  tmp46
	rol r25	 ;  tmp46
	movw r30,r24	 ;  tmp47, tmp46
	subi r30,lo8(-(CSWTCH.44))	 ;  tmp47,
	sbci r31,hi8(-(CSWTCH.44))	 ;  tmp47,
	ld r24,Z	 ;  D.2457, CSWTCH.44
	ldd r25,Z+1	 ;  D.2457, CSWTCH.44
	ret
.L184:
	ldi r24,lo8(.LC0)	 ;  D.2457,
	ldi r25,hi8(.LC0)	 ;  D.2457,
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
.LC8:
	.string	"ESP has no Wi-Fi connection"
.LC9:
	.string	"saved UzeNet link not configured; run UNTool"
	.section	.rodata.CSWTCH.44,"a",@progbits
	.type	CSWTCH.44, @object
	.size	CSWTCH.44, 18
CSWTCH.44:
	.word	.LC1
	.word	.LC2
	.word	.LC3
	.word	.LC4
	.word	.LC5
	.word	.LC6
	.word	.LC7
	.word	.LC8
	.word	.LC9
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
