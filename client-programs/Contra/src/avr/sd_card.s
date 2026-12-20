/* AVR assembly baseline derived from petitfatfs/diskio.c.
 * GPL-3.0-or-later; normal builds assemble this source directly. */
	.file	"diskio.c"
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
 ;  /home/datastream/dev/uzebox-master/kernel/petitfatfs/diskio.c
 ;  -mn-flash=1 -mno-skip-bug -mmcu=avr5 -auxbase-strip src/avr/sd_card.s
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

	.section	.text.xmit_spi,"ax",@progbits
.global	xmit_spi
	.type	xmit_spi, @function
xmit_spi:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	out 0x2e,r24	 ;  MEM[(volatile uint8_t *)78B], dat
.L2:
	in __tmp_reg__,0x2d	 ; 
	sbrs __tmp_reg__,7	 ; 
	rjmp .L2	 ; 
/* epilogue start */
	ret
	.size	xmit_spi, .-xmit_spi
	.section	.text.rcv_spi,"ax",@progbits
.global	rcv_spi
	.type	rcv_spi, @function
rcv_spi:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(-1)	 ;  tmp47,
	out 0x2e,r24	 ;  MEM[(volatile uint8_t *)78B], tmp47
.L6:
	in __tmp_reg__,0x2d	 ; 
	sbrs __tmp_reg__,7	 ; 
	rjmp .L6	 ; 
	in r24,0x2e	 ;  D.2334, MEM[(volatile uint8_t *)78B]
	ret
	.size	rcv_spi, .-rcv_spi
	.section	.text.send_cmd,"ax",@progbits
.global	send_cmd
	.type	send_cmd, @function
send_cmd:
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	mov r28,r24	 ;  cmd, cmd
	mov r29,r20	 ;  arg, arg
	mov r17,r21	 ;  arg, arg
	mov r16,r22	 ;  arg, arg
	mov r15,r23	 ;  arg, arg
	in r24,0x2d	 ;  D.2343, MEM[(volatile uint8_t *)77B]
	in r24,0x2e	 ;  D.2343, MEM[(volatile uint8_t *)78B]
	sbrs r28,7	 ;  cmd,
	rjmp .L9	 ; 
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	movw r22,r20	 ; 
	ldi r24,lo8(119)	 ; ,
	call send_cmd	 ; 
	cpi r24,lo8(2)	 ;  res,
	brsh .L10	 ; ,
	andi r28,lo8(127)	 ;  cmd,
.L9:
	sbi 0xb,6	 ; ,
	call rcv_spi	 ; 
	cbi 0xb,6	 ; ,
	call rcv_spi	 ; 
	mov r24,r28	 ; , cmd
	call xmit_spi	 ; 
	mov r24,r15	 ; , arg
	call xmit_spi	 ; 
	mov r24,r16	 ; , arg
	call xmit_spi	 ; 
	mov r24,r17	 ; , arg
	call xmit_spi	 ; 
	mov r24,r29	 ; , arg
	call xmit_spi	 ; 
	cpi r28,lo8(64)	 ;  cmd,
	breq .L14	 ; ,
	cpi r28,lo8(72)	 ;  cmd,
	brne .L15	 ; ,
	ldi r24,lo8(-121)	 ;  n,
	rjmp .L11	 ; 
.L14:
	ldi r24,lo8(-107)	 ;  n,
	rjmp .L11	 ; 
.L15:
	ldi r24,lo8(1)	 ;  n,
.L11:
	call xmit_spi	 ; 
	ldi r28,lo8(10)	 ;  D.2342,
.L12:
	call rcv_spi	 ; 
	sbrs r24,7	 ;  res,
	rjmp .L10	 ; 
	subi r28,lo8(-(-1))	 ;  D.2342,
	brne .L12	 ; ,
.L10:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	ret
	.size	send_cmd, .-send_cmd
	.section	.text.disk_initialize,"ax",@progbits
.global	disk_initialize
	.type	disk_initialize, @function
disk_initialize:
	push r12	 ; 
	push r13	 ; 
	push r14	 ; 
	push r15	 ; 
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
	 ; SP -= 4	 ; 
	rcall .
	rcall .
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
/* prologue: function */
/* frame size = 4 */
/* stack size = 12 */
.L__stack_usage = 12
	sbi 0x5,5	 ; ,
	in r24,0x4	 ;  D.2379, MEM[(volatile uint8_t *)36B]
	ori r24,lo8(-96)	 ;  D.2379,
	out 0x4,r24	 ;  MEM[(volatile uint8_t *)36B], D.2379
	sbi 0xb,6	 ; ,
	sbi 0xa,6	 ; ,
	ldi r24,lo8(83)	 ;  tmp126,
	out 0x2c,r24	 ;  MEM[(volatile uint8_t *)76B], tmp126
	out 0x2d,__zero_reg__	 ;  MEM[(volatile uint8_t *)77B],
	sbi 0xb,6	 ; ,
	ldi r17,lo8(100)	 ;  D.2384,
.L19:
	call rcv_spi	 ; 
	subi r17,lo8(-(-1))	 ;  D.2384,
	brne .L19	 ; ,
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	movw r22,r20	 ; 
	ldi r24,lo8(64)	 ; ,
	call send_cmd	 ; 
	cpi r24,lo8(1)	 ; ,
	breq .+2	 ; 
	rjmp .L20	 ; 
	ldi r20,lo8(-86)	 ; ,
	ldi r21,lo8(1)	 ; ,
	ldi r22,0	 ; 
	ldi r23,0	 ; 
	ldi r24,lo8(72)	 ; ,
	call send_cmd	 ; 
	cpi r24,lo8(1)	 ; ,
	brne .L21	 ; ,
	movw r16,r28	 ;  ivtmp.37,
	subi r16,-1	 ;  ivtmp.37,
	sbci r17,-1	 ;  ivtmp.37,
	movw r12,r28	 ;  D.2380,
	ldi r24,5	 ; ,
	add r12,r24	 ;  D.2380,
	adc r13,__zero_reg__	 ;  D.2380
	movw r14,r16	 ;  ivtmp.50, ivtmp.37
.L22:
	call rcv_spi	 ; 
	movw r30,r14	 ; , ivtmp.50
	st Z+,r24	 ;  MEM[base: _99, offset: 0B],
	movw r14,r30	 ;  ivtmp.50,
	cp r30,r12	 ;  ivtmp.50, D.2380
	cpc r31,r13	 ;  ivtmp.50, D.2380
	brne .L22	 ; ,
	ldd r24,Y+3	 ;  ocr, ocr
	cpi r24,lo8(1)	 ;  ocr,
	breq .+2	 ; 
	rjmp .L20	 ; 
	ldd r24,Y+4	 ;  ocr, ocr
	cpi r24,lo8(-86)	 ;  ocr,
	breq .+2	 ; 
	rjmp .L20	 ; 
	ldi r25,lo8(16)	 ; ,
	mov r14,r25	 ;  D.2378,
	ldi r25,lo8(39)	 ; ,
	mov r15,r25	 ;  D.2378,
.L24:
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	ldi r22,0	 ; 
	ldi r23,lo8(64)	 ; ,
	ldi r24,lo8(-23)	 ; ,
	call send_cmd	 ; 
	tst r24	 ; 
	breq .L52	 ; ,
	ldi r24,lo8(100)	 ; ,
	ldi r25,0	 ; 
	call WaitUs	 ; 
	ldi r31,1	 ; ,
	sub r14,r31	 ;  D.2378,
	sbc r15,__zero_reg__	 ;  D.2378
	brne .L24	 ; ,
	rjmp .L20	 ; 
.L21:
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	movw r22,r20	 ; 
	ldi r24,lo8(-23)	 ; ,
	call send_cmd	 ; 
	cpi r24,lo8(2)	 ; ,
	brlo .L35	 ; ,
	ldi r17,lo8(1)	 ;  ty,
	ldi r16,lo8(65)	 ;  cmd,
	rjmp .L29	 ; 
.L35:
	ldi r17,lo8(2)	 ;  ty,
	ldi r16,lo8(-23)	 ;  cmd,
.L29:
	ldi r24,lo8(16)	 ; ,
	mov r14,r24	 ;  D.2378,
	ldi r24,lo8(39)	 ; ,
	mov r15,r24	 ;  D.2378,
.L30:
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	movw r22,r20	 ; 
	mov r24,r16	 ; , cmd
	call send_cmd	 ; 
	tst r24	 ; 
	breq .L53	 ; ,
	ldi r24,lo8(100)	 ; ,
	ldi r25,0	 ; 
	call WaitUs	 ; 
	ldi r31,1	 ; ,
	sub r14,r31	 ;  D.2378,
	sbc r15,__zero_reg__	 ;  D.2378
	brne .L30	 ; ,
	rjmp .L20	 ; 
.L52:
	ldi r20,0	 ; 
	ldi r21,0	 ; 
	movw r22,r20	 ; 
	ldi r24,lo8(122)	 ; ,
	call send_cmd	 ; 
	tst r24	 ; 
	breq .L42	 ; ,
.L20:
	ldi r17,0	 ;  ty
	rjmp .L28	 ; 
.L42:
	call rcv_spi	 ; 
	movw r30,r16	 ; , ivtmp.37
	st Z+,r24	 ;  MEM[base: _96, offset: 0B],
	movw r16,r30	 ;  ivtmp.37,
	cp r12,r30	 ;  D.2380, ivtmp.37
	cpc r13,r31	 ;  D.2380, ivtmp.37
	brne .L42	 ; ,
	ldd r24,Y+1	 ;  ocr, ocr
	sbrc r24,6	 ;  ocr,
	rjmp .L34	 ; 
	ldi r17,lo8(4)	 ;  ty,
.L28:
	sts CardType,r17	 ;  CardType, ty
	sbi 0xb,6	 ; ,
	call rcv_spi	 ; 
	ldi r24,lo8(80)	 ;  tmp137,
	out 0x2c,r24	 ;  MEM[(volatile uint8_t *)76B], tmp137
	ldi r24,lo8(1)	 ;  tmp139,
	out 0x2d,r24	 ;  MEM[(volatile uint8_t *)77B], tmp139
	tst r17	 ;  ty
	breq .L39	 ; ,
	ldi r24,0	 ;  D.2381
	rjmp .L39	 ; 
.L34:
	ldi r17,lo8(12)	 ;  ty,
	rjmp .L28	 ; 
.L53:
	ldi r20,0	 ; 
	ldi r21,lo8(2)	 ; ,
	ldi r22,0	 ; 
	ldi r23,0	 ; 
	ldi r24,lo8(80)	 ; ,
	call send_cmd	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L20	 ; 
	rjmp .L28	 ; 
.L39:
/* epilogue start */
	 ; SP += 4	 ; 
	pop __tmp_reg__
	pop __tmp_reg__
	pop __tmp_reg__
	pop __tmp_reg__
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	pop r12	 ; 
	ret
	.size	disk_initialize, .-disk_initialize
	.section	.text.disk_readp,"ax",@progbits
.global	disk_readp
	.type	disk_readp, @function
disk_readp:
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
	movw r14,r24	 ;  buff, buff
	movw r12,r18	 ;  ofs, ofs
	lds r24,CardType	 ;  CardType, CardType
	sbrc r24,3	 ;  CardType,
	rjmp .L55	 ; 
	ldi r24,9	 ; ,
	1:
	lsl r20	 ;  lba
	rol r21	 ;  lba
	rol r22	 ;  lba
	rol r23	 ;  lba
	dec r24	 ; 
	brne 1b
.L55:
	ldi r24,lo8(81)	 ; ,
	call send_cmd	 ; 
	tst r24	 ; 
	breq .L56	 ; ,
.L60:
	ldi r28,lo8(1)	 ;  res,
	ldi r29,0	 ;  res
	rjmp .L57	 ; 
.L56:
	ldi r28,lo8(64)	 ;  D.2413,
	ldi r29,lo8(-100)	 ;  D.2413,
.L59:
	call rcv_spi	 ; 
	cpi r24,lo8(-1)	 ;  rc,
	brne .L58	 ; ,
	sbiw r28,1	 ;  D.2413,
	brne .L59	 ; ,
	rjmp .L60	 ; 
.L58:
	cpi r24,lo8(-2)	 ;  rc,
	brne .L60	 ; ,
	ldi r28,lo8(2)	 ;  tmp64,
	ldi r29,lo8(2)	 ; ,
	sub r28,r16	 ;  D.2412, cnt
	sbc r29,r17	 ;  D.2412, cnt
	sub r28,r12	 ;  bc, ofs
	sbc r29,r13	 ;  bc, ofs
.L76:
	cp r12,__zero_reg__	 ;  ofs
	cpc r13,__zero_reg__	 ;  ofs
	brne .L64	 ; ,
	cp r14,__zero_reg__	 ;  buff
	cpc r15,__zero_reg__	 ;  buff
	brne .L66	 ; ,
	rjmp .L68	 ; 
.L64:
	call rcv_spi	 ; 
	ldi r24,1	 ; ,
	sub r12,r24	 ;  ofs,
	sbc r13,__zero_reg__	 ;  ofs
	rjmp .L76	 ; 
.L66:
	call rcv_spi	 ; 
	movw r30,r14	 ; , ivtmp.72
	st Z+,r24	 ;  MEM[base: _59, offset: 0B],
	movw r14,r30	 ;  ivtmp.72,
	subi r16,1	 ;  cnt,
	sbc r17,__zero_reg__	 ;  cnt
	brne .L66	 ; ,
	rjmp .L67	 ; 
.L68:
	call rcv_spi	 ; 
	call xmit_spi	 ; 
	subi r16,1	 ;  cnt,
	sbc r17,__zero_reg__	 ;  cnt
	brne .L68	 ; ,
.L67:
	call rcv_spi	 ; 
	sbiw r28,1	 ;  bc,
	brne .L67	 ; ,
	ldi r28,0	 ;  res
	ldi r29,0	 ;  res
.L57:
	sbi 0xb,6	 ; ,
	call rcv_spi	 ; 
	movw r24,r28	 ; , res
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
	.size	disk_readp, .-disk_readp
.global	tokenWait
	.section	.bss.tokenWait,"aw",@nobits
	.type	tokenWait, @object
	.size	tokenWait, 1
tokenWait:
	.zero	1
	.section	.bss.CardType,"aw",@nobits
	.type	CardType, @object
	.size	CardType, 1
CardType:
	.zero	1
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
