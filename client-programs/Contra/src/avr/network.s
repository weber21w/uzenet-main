/* AVR assembly baseline derived from src/net/network.c.
 * GPL-3.0-or-later; normal builds assemble this source directly. */
	.file	"network.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
 ;  GNU C99 (GCC) version 5.4.0 (avr)
 ; 	compiled by GNU C version 11.2.0, GMP version 6.2.1, MPFR version 4.1.0, MPC version 1.2.1
 ;  GGC heuristics: --param ggc-min-expand=100 --param ggc-min-heapsize=131072
 ;  options passed:  -I /home/datastream/dev/uzebox-master/kernel
 ;  -I /home/datastream/dev/uzenet-main/client-programs/Contra/src
 ;  -I /home/datastream/dev/uzenet-main/client-programs/Contra/src/net/shared
 ;  -I /home/datastream/dev/uzenet-main/client-programs/Contra/build/jungle
 ;  -imultilib avr5 -D__AVR_ATmega644__ -D__AVR_DEVICE_NAME__=atmega644
 ;  -D CONTRA_RELEASE=1 -D F_CPU=28636360UL -D VIDEO_MODE=0
 ;  -D VIDEO_MODE_PATH=/home/datastream/dev/uzenet-main/client-programs/Contra/src/video
 ;  -D INTRO_LOGO=0 -D NO_EEPROM_FORMAT=1 -D SOUND_MIXER=3
 ;  -D CUSTOM_SOUND_MIXER=1 -D NO_CHANNELS=1 -D AUDIO_OUT_HSYNC_CYCLES=207
 ;  -D AUDIO_OUT_VSYNC_CYCLES=66 -D SCROLLING=0 -D UART=0 -D ENABLE_MIXER=0
 ;  -D PF_USE_LSEEK=1
 ;  /home/datastream/dev/uzenet-main/client-programs/Contra/src/net/network.c
 ;  -mn-flash=1 -mno-skip-bug -mmcu=avr5
 ;  -auxbase-strip /tmp/contra-exp/network.s -Os -Wall -Wextra -std=gnu99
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

	.section	.text.fail,"ax",@progbits
	.type	fail, @function
fail:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts network_error,r24	 ;  network_error, error
	ldi r24,lo8(8)	 ;  tmp43,
	sts network_phase,r24	 ;  network_phase, tmp43
	ldi r24,lo8(1)	 ;  tmp44,
	sts network_pause_rx,r24	 ;  network_pause_rx, tmp44
	sts network_input_ready,__zero_reg__	 ;  network_input_ready,
	ret
	.size	fail, .-fail
	.section	.text.request,"ax",@progbits
	.type	request, @function
request:
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24	 ;  phase, phase
	mov r20,r22	 ;  n, n
	ldi r22,lo8(un_uart+86)	 ; ,
	ldi r23,hi8(un_uart+86)	 ; ,
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_request	 ; 
	tst r24	 ;  D.3104
	breq .L3	 ; ,
	sts network_phase,r28	 ;  network_phase, phase
	call GetVsyncCounter	 ; 
	ldi r18,lo8(17)	 ;  tmp50,
	movw r20,r24	 ; ,
	mul r18,r20	 ;  tmp50,
	movw r24,r0	 ;  D.3106
	mul r18,r21	 ;  tmp50,
	add r25,r0	 ;  D.3106
	clr __zero_reg__
	sts un_uart+32+1,r25	 ;  un_uart.serial.since, D.3106
	sts un_uart+32,r24	 ;  un_uart.serial.since, D.3106
	ldi r24,lo8(1)	 ;  D.3104,
.L3:
/* epilogue start */
	pop r28	 ; 
	ret
	.size	request, .-request
	.section	.text.GamePad,"ax",@progbits
.global	GamePad
	.type	GamePad, @function
GamePad:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call ReadJoypad	 ; 
	movw r20,r24	 ;  p,
	movw r18,r24	 ;  tmp70, p
	lsl r18	 ;  tmp70
	mov r18,r19	 ;  tmp70
	rol r18	 ;  tmp70
	sbc r19,r19	 ;  tmp70
	neg r19	 ;  tmp70
	andi r18,lo8(1)	 ;  D.3109,
	sbrc r20,6	 ;  p,
	rjmp .L16	 ; 
	ldi r25,0	 ;  D.3109
	rjmp .L9	 ; 
.L16:
	ldi r25,lo8(2)	 ;  D.3109,
.L9:
	or r18,r25	 ;  D.3109, D.3109
	sbrc r20,5	 ;  p,
	rjmp .L17	 ; 
	ldi r25,0	 ;  D.3109
	rjmp .L10	 ; 
.L17:
	ldi r25,lo8(4)	 ;  D.3109,
.L10:
	or r25,r18	 ;  D.3109, D.3109
	sbrc r20,4	 ;  p,
	rjmp .L18	 ; 
	ldi r24,0	 ;  D.3109
	rjmp .L11	 ; 
.L18:
	ldi r24,lo8(8)	 ;  D.3109,
.L11:
	or r25,r24	 ;  D.3109, D.3109
	sbrc r20,3	 ;  p,
	rjmp .L19	 ; 
	ldi r24,0	 ;  D.3109
	rjmp .L12	 ; 
.L19:
	ldi r24,lo8(16)	 ;  D.3109,
.L12:
	or r25,r24	 ;  D.3109, D.3109
	sbrc r20,2	 ;  p,
	rjmp .L20	 ; 
	ldi r24,0	 ;  D.3109
	rjmp .L13	 ; 
.L20:
	ldi r24,lo8(32)	 ;  D.3109,
.L13:
	or r25,r24	 ;  D.3109, D.3109
	sbrc r20,0	 ;  p,
	rjmp .L21	 ; 
	ldi r24,0	 ;  D.3109
	rjmp .L14	 ; 
.L21:
	ldi r24,lo8(64)	 ;  D.3109,
.L14:
	or r25,r24	 ;  D.3109, D.3109
	sbrc r21,0	 ;  p,
	rjmp .L22	 ; 
	ldi r24,0	 ;  D.3109
	rjmp .L15	 ; 
.L22:
	ldi r24,lo8(-128)	 ;  D.3109,
.L15:
	or r24,r25	 ; , D.3109
	ret
	.size	GamePad, .-GamePad
	.section	.text.exchange,"ax",@progbits
	.type	exchange, @function
exchange:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(3)	 ;  tmp45,
	sts un_uart+88,r24	 ;  un_uart.request, tmp45
	ldi r24,0	 ; 
	call GamePad	 ; 
	sts un_uart+89,r24	 ;  un_uart.request,
	ldi r22,lo8(1)	 ; ,
	ldi r24,lo8(5)	 ; ,
	jmp request	 ; 
	.size	exchange, .-exchange
	.section	.text.network_pump,"ax",@progbits
	.type	network_pump, @function
network_pump:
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
	call GetVsyncCounter	 ; 
	ldi r18,lo8(17)	 ;  tmp122,
	mul r18,r24	 ;  tmp122,
	movw r28,r0	 ;  D.3140
	mul r18,r25	 ;  tmp122,
	add r29,r0	 ;  D.3140
	clr __zero_reg__
	ldi r20,lo8(7)	 ; ,
	movw r22,r28	 ; , D.3140
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_poll	 ; 
	lds r24,un_uart+34	 ;  D.3134, un_uart.serial.phase
	cpi r24,lo8(7)	 ;  D.3134,
	brne .L25	 ; ,
	ldi r24,lo8(16)	 ; ,
	rjmp .L82	 ; 
.L25:
	lds r24,un_uart+34	 ;  D.3134, un_uart.serial.phase
	cpi r24,lo8(5)	 ;  D.3134,
	brlo .L26	 ; ,
	lds r24,un_uart+34	 ;  D.3134, un_uart.serial.phase
	cpi r24,lo8(7)	 ;  D.3134,
	brsh .L26	 ; ,
	ldi r24,lo8(24)	 ;  tmp127,
	sts 193,r24	 ;  MEM[(volatile uint8_t *)193B], tmp127
.L26:
	lds r24,un_uart+34	 ;  D.3134, un_uart.serial.phase
	cpi r24,lo8(6)	 ;  D.3134,
	brne .L28	 ; ,
	lds r24,network_phase	 ;  D.3134, network_phase
	cpi r24,lo8(2)	 ;  D.3134,
	brne .L30	 ; ,
	ldi r20,lo8(21)	 ; ,
	ldi r22,lo8(setup)	 ; ,
	ldi r23,hi8(setup)	 ; ,
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_request	 ; 
	tst r24	 ; 
	breq .L30	 ; ,
	ldi r24,lo8(3)	 ;  tmp129,
	sts network_phase,r24	 ;  network_phase, tmp129
.L30:
	lds r24,un_uart+39	 ;  un_uart.serial.pending, un_uart.serial.pending
	tst r24	 ;  un_uart.serial.pending
	breq .L28	 ; ,
	lds r24,un_uart+32	 ;  un_uart.serial.since, un_uart.serial.since
	lds r25,un_uart+32+1	 ;  un_uart.serial.since, un_uart.serial.since
	movw r18,r28	 ; , D.3140
	sub r18,r24	 ; , un_uart.serial.since
	sbc r19,r25	 ; , un_uart.serial.since
	cpi r18,-6	 ;  D.3135,
	cpc r19,__zero_reg__	 ;  D.3135
	brlo .L28	 ; ,
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_retry	 ; 
	tst r24	 ; 
	breq .L28	 ; ,
	sts un_uart+32+1,r29	 ;  un_uart.serial.since, D.3140
	sts un_uart+32,r28	 ;  un_uart.serial.since, D.3140
.L28:
	ldi r17,lo8(33)	 ;  D.3136,
	ldi r16,lo8(6)	 ;  tmp197,
	clr r15	 ;  tmp198
	inc r15	 ;  tmp198
	ldi r23,lo8(18)	 ; ,
	mov r14,r23	 ;  tmp199,
	ldi r30,lo8(4)	 ; ,
	mov r13,r30	 ;  tmp200,
	rjmp .L33	 ; 
.L84:
	lds r18,network_phase	 ;  D.3134, network_phase
	cpi r18,lo8(7)	 ;  D.3134,
	brne .L35	 ; ,
.L33:
	subi r17,lo8(-(-1))	 ;  D.3136,
	lds r24,un_uart+39	 ;  un_uart.serial.pending, un_uart.serial.pending
	tst r17	 ;  D.3136
	brne .+2	 ; 
	rjmp .L45	 ; 
	tst r24	 ;  un_uart.serial.pending
	breq .L83	 ; ,
.L46:
	lds r18,un_uart+43	 ;  D.3134, un_uart.rx_tail
	lds r25,un_uart+42	 ;  D.3134, un_uart.rx_head
	cp r18,r25	 ;  D.3134, D.3134
	brne .+2	 ; 
	rjmp .L45	 ; 
	call um_uart_read	 ; 
	tst r24	 ;  n
	breq .L33	 ; ,
	lds r25,un_uart	 ;  MEM[(uint8_t *)&un_uart], MEM[(uint8_t *)&un_uart]
	cpi r25,lo8(-79)	 ;  MEM[(uint8_t *)&un_uart],
	brne .L33	 ; ,
	lds r25,un_uart+2	 ;  D.3134, MEM[(uint8_t *)&un_uart + 2B]
	tst r25	 ;  D.3134
	breq .L84	 ; ,
.L35:
	andi r25,lo8(-80)	 ;  D.3134,
	cpi r25,lo8(-128)	 ;  D.3134,
	breq .L36	 ; ,
	ldi r24,lo8(17)	 ; ,
.L82:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	jmp fail	 ; 
.L83:
	lds r25,network_phase	 ;  D.3134, network_phase
	cpi r25,lo8(2)	 ;  D.3134,
	breq .L46	 ; ,
	rjmp .L71	 ; 
.L36:
	lds r25,network_phase	 ;  D.3134, network_phase
	cpi r25,lo8(3)	 ;  D.3134,
	brne .L37	 ; ,
	cpi r24,lo8(10)	 ;  n,
	brne .L38	 ; ,
	lds r25,un_uart+3	 ;  D.3134, MEM[(uint8_t *)&un_uart + 3B]
	ldi r24,lo8(-1)	 ;  D.3134,
	add r24,r25	 ;  D.3134, D.3134
	cpi r24,lo8(2)	 ;  D.3134,
	brsh .L38	 ; ,
	lds r24,un_uart+4	 ;  MEM[(uint8_t *)&un_uart + 4B], MEM[(uint8_t *)&un_uart + 4B]
	cpi r24,lo8(3)	 ;  MEM[(uint8_t *)&un_uart + 4B],
	brne .L38	 ; ,
	lds r24,un_uart+5	 ;  MEM[(uint8_t *)&un_uart + 5B], MEM[(uint8_t *)&un_uart + 5B]
	cpi r24,lo8(1)	 ;  MEM[(uint8_t *)&un_uart + 5B],
	breq .L39	 ; ,
.L38:
	ldi r24,lo8(18)	 ; ,
	rjmp .L82	 ; 
.L39:
	sts network_seat,r25	 ;  network_seat, D.3134
	sts jungle_loading,r24	 ;  jungle_loading, MEM[(uint8_t *)&un_uart + 5B]
	ldi r24,lo8(2)	 ; ,
	call JungleGameStart	 ; 
	lds r24,un_uart+6	 ;  MEM[(uint8_t *)&un_uart + 6B], MEM[(uint8_t *)&un_uart + 6B]
	lds r25,un_uart+6+1	 ;  MEM[(uint8_t *)&un_uart + 6B], MEM[(uint8_t *)&un_uart + 6B]
	sts jungle_game+335+1,r25	 ;  jungle_game.rng, MEM[(uint8_t *)&un_uart + 6B]
	sts jungle_game+335,r24	 ;  jungle_game.rng, MEM[(uint8_t *)&un_uart + 6B]
	sts network_phase,r13	 ;  network_phase, tmp200
	rjmp .L33	 ; 
.L37:
	lds r25,network_phase	 ;  D.3134, network_phase
	cpi r25,lo8(5)	 ;  D.3134,
	breq .+2	 ; 
	rjmp .L41	 ; 
	cpi r24,lo8(5)	 ;  n,
	breq .L42	 ; ,
	ldi r24,lo8(19)	 ; ,
	rjmp .L82	 ; 
.L42:
	lds r24,un_uart+3	 ;  MEM[(uint8_t *)&un_uart + 3B], MEM[(uint8_t *)&un_uart + 3B]
	sts pads,r24	 ;  pads, MEM[(uint8_t *)&un_uart + 3B]
	lds r24,un_uart+4	 ;  MEM[(uint8_t *)&un_uart + 4B], MEM[(uint8_t *)&un_uart + 4B]
	sts pads+1,r24	 ;  pads, MEM[(uint8_t *)&un_uart + 4B]
	sts network_phase,r16	 ;  network_phase, tmp197
	sts network_input_ready,r15	 ;  network_input_ready, tmp198
	lds r24,check_due	 ;  check_due, check_due
	tst r24	 ;  check_due
	brne .+2	 ; 
	rjmp .L33	 ; 
	lds r24,un_uart+40	 ;  un_uart.serial.length, un_uart.serial.length
	cpse r24,__zero_reg__	 ;  un_uart.serial.length,
	rjmp .L33	 ; 
	sts un_uart+88,r14	 ;  un_uart.request, tmp199
	lds r24,check_frame	 ;  MEM[(char * {ref-all})&check_frame], MEM[(char * {ref-all})&check_frame]
	lds r25,check_frame+1	 ;  MEM[(char * {ref-all})&check_frame], MEM[(char * {ref-all})&check_frame]
	lds r26,check_frame+2	 ;  MEM[(char * {ref-all})&check_frame], MEM[(char * {ref-all})&check_frame]
	lds r27,check_frame+3	 ;  MEM[(char * {ref-all})&check_frame], MEM[(char * {ref-all})&check_frame]
	sts un_uart+89,r24	 ;  MEM[(char * {ref-all})&un_uart + 89B], MEM[(char * {ref-all})&check_frame]
	sts un_uart+89+1,r25	 ;  MEM[(char * {ref-all})&un_uart + 89B], MEM[(char * {ref-all})&check_frame]
	sts un_uart+89+2,r26	 ;  MEM[(char * {ref-all})&un_uart + 89B], MEM[(char * {ref-all})&check_frame]
	sts un_uart+89+3,r27	 ;  MEM[(char * {ref-all})&un_uart + 89B], MEM[(char * {ref-all})&check_frame]
	lds r24,check_hash	 ;  MEM[(char * {ref-all})&check_hash], MEM[(char * {ref-all})&check_hash]
	lds r25,check_hash+1	 ;  MEM[(char * {ref-all})&check_hash], MEM[(char * {ref-all})&check_hash]
	lds r26,check_hash+2	 ;  MEM[(char * {ref-all})&check_hash], MEM[(char * {ref-all})&check_hash]
	lds r27,check_hash+3	 ;  MEM[(char * {ref-all})&check_hash], MEM[(char * {ref-all})&check_hash]
	sts un_uart+93,r24	 ;  MEM[(char * {ref-all})&un_uart + 93B], MEM[(char * {ref-all})&check_hash]
	sts un_uart+93+1,r25	 ;  MEM[(char * {ref-all})&un_uart + 93B], MEM[(char * {ref-all})&check_hash]
	sts un_uart+93+2,r26	 ;  MEM[(char * {ref-all})&un_uart + 93B], MEM[(char * {ref-all})&check_hash]
	sts un_uart+93+3,r27	 ;  MEM[(char * {ref-all})&un_uart + 93B], MEM[(char * {ref-all})&check_hash]
	ldi r22,lo8(8)	 ; ,
	ldi r24,lo8(7)	 ; ,
	call request	 ; 
	tst r24	 ; 
	brne .+2	 ; 
	rjmp .L33	 ; 
	sts check_due,__zero_reg__	 ;  check_due,
	rjmp .L33	 ; 
.L41:
	lds r25,network_phase	 ;  D.3134, network_phase
	cpi r25,lo8(7)	 ;  D.3134,
	brne .L43	 ; ,
	cpi r24,lo8(3)	 ;  n,
	breq .L44	 ; ,
	ldi r24,lo8(20)	 ; ,
	rjmp .L82	 ; 
.L44:
	sts network_phase,r16	 ;  network_phase, tmp197
	rjmp .L33	 ; 
.L43:
	ldi r24,lo8(21)	 ; ,
	rjmp .L82	 ; 
.L45:
	cpse r24,__zero_reg__	 ;  un_uart.serial.pending,
	rjmp .L24	 ; 
.L71:
	lds r24,un_uart+40	 ;  un_uart.serial.length, un_uart.serial.length
	cpse r24,__zero_reg__	 ;  un_uart.serial.length,
	rjmp .L24	 ; 
	lds r24,network_phase	 ;  D.3134, network_phase
	cpi r24,lo8(7)	 ;  D.3134,
	brne .L49	 ; ,
	lds r24,un_uart+32	 ;  un_uart.serial.since, un_uart.serial.since
	lds r25,un_uart+32+1	 ;  un_uart.serial.since, un_uart.serial.since
	sub r28,r24	 ;  D.3135, un_uart.serial.since
	sbc r29,r25	 ;  D.3135, un_uart.serial.since
	sbiw r28,17	 ;  D.3135,
	brsh .+2	 ; 
	rjmp .L24	 ; 
	ldi r22,lo8(8)	 ; ,
	ldi r24,lo8(7)	 ; ,
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	jmp request	 ; 
.L49:
	lds r24,network_phase	 ;  D.3134, network_phase
	cpi r24,lo8(4)	 ;  D.3134,
	brne .L50	 ; ,
	lds r24,jungle_loading	 ;  D.3134, jungle_loading
	cpse r24,__zero_reg__	 ;  D.3134,
	rjmp .L24	 ; 
.L51:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	jmp exchange	 ; 
.L50:
	lds r24,network_step_done	 ;  D.3134, network_step_done
	tst r24	 ;  D.3134
	brne .+2	 ; 
	rjmp .L24	 ; 
	sts network_step_done,__zero_reg__	 ;  network_step_done,
	lds r16,completed	 ;  D.3138, completed
	lds r17,completed+1	 ;  D.3138, completed
	lds r18,completed+2	 ;  D.3138, completed
	lds r19,completed+3	 ;  D.3138, completed
	movw r26,r18	 ;  D.3138, D.3138
	movw r24,r16	 ;  D.3138, D.3138
	andi r24,63	 ;  D.3138,
	clr r25	 ;  D.3138
	clr r26	 ;  D.3138
	clr r27	 ;  D.3138
	or r24,r25	 ;  D.3138
	or r24,r26	 ;  D.3138
	or r24,r27	 ;  D.3138
	brne .L51	 ; ,
	ldi r30,lo8(jungle_game)	 ;  ivtmp.71,
	ldi r31,hi8(jungle_game)	 ;  ivtmp.71,
	ldi r22,lo8(jungle_game+359)	 ;  D.3133,
	ldi r23,hi8(jungle_game+359)	 ;  D.3133,
	ldi r24,0	 ;  b
	ldi r25,0	 ;  b
	ldi r20,lo8(1)	 ;  a,
	ldi r21,0	 ;  a
.L52:
	ld r26,Z+	 ;  D.3134, MEM[base: _112, offset: 0B]
	add r20,r26	 ;  a, D.3134
	adc r21,__zero_reg__	 ;  a
	add r24,r20	 ;  b, a
	adc r25,r21	 ;  b, a
	cp r22,r30	 ;  D.3133, ivtmp.71
	cpc r23,r31	 ;  D.3133, ivtmp.71
	brne .L52	 ; ,
	ldi r26,0	 ;  D.3138
	ldi r27,0	 ;  D.3138
	movw r26,r24	 ;  D.3138, D.3138
	clr r25	 ;  D.3138
	clr r24	 ;  D.3138
	ldi r22,0	 ;  D.3138
	ldi r23,0	 ;  D.3138
	or r24,r20	 ;  D.3138, D.3138
	or r25,r21	 ;  D.3138, D.3138
	or r26,r22	 ;  D.3138, D.3138
	or r27,r23	 ;  D.3138, D.3138
	sts check_hash,r24	 ;  check_hash, D.3138
	sts check_hash+1,r25	 ;  check_hash, D.3138
	sts check_hash+2,r26	 ;  check_hash, D.3138
	sts check_hash+3,r27	 ;  check_hash, D.3138
	subi r16,1	 ;  D.3138,
	sbc r17,__zero_reg__	 ;  D.3138
	sbc r18,__zero_reg__	 ;  D.3138
	sbc r19,__zero_reg__	 ;  D.3138
	sts check_frame,r16	 ;  check_frame, D.3138
	sts check_frame+1,r17	 ;  check_frame, D.3138
	sts check_frame+2,r18	 ;  check_frame, D.3138
	sts check_frame+3,r19	 ;  check_frame, D.3138
	ldi r24,lo8(1)	 ;  tmp193,
	sts check_due,r24	 ;  check_due, tmp193
	rjmp .L51	 ; 
.L24:
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	pop r15	 ; 
	pop r14	 ; 
	pop r13	 ; 
	ret
	.size	network_pump, .-network_pump
	.section	.text.UzenetPlatformUartGet,"ax",@progbits
.global	UzenetPlatformUartGet
	.type	UzenetPlatformUartGet, @function
UzenetPlatformUartGet:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r25,un_uart+43	 ;  t, un_uart.rx_tail
	lds r24,un_uart+42	 ;  D.3144, un_uart.rx_head
	cp r25,r24	 ;  t, D.3144
	breq .L87	 ; ,
	mov r30,r25	 ;  D.3145, t
	ldi r31,0	 ;  D.3145
	subi r30,lo8(-(un_uart))	 ;  tmp53,
	sbci r31,hi8(-(un_uart))	 ;  tmp53,
	ldd r24,Z+46	 ;  b, un_uart.rx
	subi r25,lo8(-(1))	 ;  D.3146,
	andi r25,lo8(31)	 ;  D.3144,
	sts un_uart+43,r25	 ;  un_uart.rx_tail, D.3144
	ldi r25,0	 ;  D.3143
	ret
.L87:
	ldi r24,lo8(-1)	 ;  D.3143,
	ldi r25,lo8(-1)	 ;  D.3143,
	ret
	.size	UzenetPlatformUartGet, .-UzenetPlatformUartGet
	.section	.text.UzenetPlatformUartPut,"ax",@progbits
.global	UzenetPlatformUartPut
	.type	UzenetPlatformUartPut, @function
UzenetPlatformUartPut:
	push r28	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24	 ;  b, b
.L89:
	mov r24,r28	 ; , b
	call um_write	 ; 
	cpse r24,__zero_reg__	 ; ,
	rjmp .L91	 ; 
	call NetworkIdle	 ; 
	rjmp .L89	 ; 
.L91:
/* epilogue start */
	pop r28	 ; 
	ret
	.size	UzenetPlatformUartPut, .-UzenetPlatformUartPut
	.section	.text.UzenetPlatformUartReopen,"ax",@progbits
.global	UzenetPlatformUartReopen
	.type	UzenetPlatformUartReopen, @function
UzenetPlatformUartReopen:
	push r16	 ; 
	push r17	 ; 
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r16,r22	 ;  baud, baud
	movw r18,r24	 ;  baud, baud
	ldi r28,lo8(-63)	 ;  tmp52,
	ldi r29,0	 ; 
	st Y,__zero_reg__	 ;  MEM[(volatile uint8_t *)193B],
	ldi r30,lo8(un_uart)	 ;  tmp53,
	ldi r31,hi8(un_uart)	 ; ,
	std Z+43,__zero_reg__	 ;  un_uart.rx_tail,
	std Z+42,__zero_reg__	 ;  un_uart.rx_head,
	std Z+45,__zero_reg__	 ;  un_uart.tx_tail,
	std Z+44,__zero_reg__	 ;  un_uart.tx_head,
	movw r26,r24	 ;  D.3152, baud
	movw r24,r22	 ;  D.3152, baud
	subi r24,-50	 ;  D.3152,
	sbci r25,-62	 ;  D.3152,
	sbci r26,-110	 ;  D.3152,
	sbci r27,-1	 ;  D.3152,
	movw r22,r24	 ;  D.3152, D.3152
	movw r24,r26	 ;  D.3152, D.3152
	ldi r20,2	 ; ,
	1:
	lsl r22	 ;  D.3152
	rol r23	 ;  D.3152
	rol r24	 ;  D.3152
	rol r25	 ;  D.3152
	dec r20	 ; 
	brne 1b
	movw r20,r18	 ;  D.3152, baud
	movw r18,r16	 ;  D.3152, baud
	ldi r30,3	 ; ,
	1:
	lsl r18	 ;  D.3152
	rol r19	 ;  D.3152
	rol r20	 ;  D.3152
	rol r21	 ;  D.3152
	dec r30	 ; 
	brne 1b
	call __udivmodsi4
	subi r18,1	 ;  divisor,
	sbc r19,__zero_reg__	 ;  divisor
	ldi r24,lo8(2)	 ;  tmp64,
	sts 192,r24	 ;  MEM[(volatile uint8_t *)192B], tmp64
	sts 197,r19	 ;  MEM[(volatile uint8_t *)197B], divisor
	sts 196,r18	 ;  MEM[(volatile uint8_t *)196B], divisor
	ldi r24,lo8(6)	 ;  tmp69,
	sts 194,r24	 ;  MEM[(volatile uint8_t *)194B], tmp69
	ldi r24,lo8(24)	 ;  tmp71,
	st Y,r24	 ;  MEM[(volatile uint8_t *)193B], tmp71
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	pop r17	 ; 
	pop r16	 ; 
	ret
	.size	UzenetPlatformUartReopen, .-UzenetPlatformUartReopen
	.section	.text.UzenetPlatformUartFlushRx,"ax",@progbits
.global	UzenetPlatformUartFlushRx
	.type	UzenetPlatformUartFlushRx, @function
UzenetPlatformUartFlushRx:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r30,lo8(un_uart)	 ;  tmp43,
	ldi r31,hi8(un_uart)	 ; ,
	ldd r24,Z+42	 ;  D.3158, un_uart.rx_head
	std Z+43,r24	 ;  un_uart.rx_tail, D.3158
	ret
	.size	UzenetPlatformUartFlushRx, .-UzenetPlatformUartFlushRx
	.section	.text.UzenetPlatformWaitFrame,"ax",@progbits
.global	UzenetPlatformWaitFrame
	.type	UzenetPlatformWaitFrame, @function
UzenetPlatformWaitFrame:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	call WaitVsync	 ; 
	jmp NetworkIdle	 ; 
	.size	UzenetPlatformWaitFrame, .-UzenetPlatformWaitFrame
	.section	.text.UzenetPlatformCancelled,"ax",@progbits
.global	UzenetPlatformCancelled
	.type	UzenetPlatformCancelled, @function
UzenetPlatformCancelled:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,0	 ; 
	call ReadJoypad	 ; 
	lsr r25	 ;  tmp48
	ror r24	 ;  tmp48
	lsr r25	 ;  tmp48
	ror r24	 ;  tmp48
	andi r24,lo8(1)	 ; ,
	ret
	.size	UzenetPlatformCancelled, .-UzenetPlatformCancelled
	.section	.text.NetworkJoin,"ax",@progbits
.global	NetworkJoin
	.type	NetworkJoin, @function
NetworkJoin:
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
	 ; SP -= 1	 ; 
	push __zero_reg__
	in r28,__SP_L__	 ; 
	in r29,__SP_H__	 ; 
/* prologue: function */
/* frame size = 1 */
/* stack size = 11 */
.L__stack_usage = 11
	ldi r30,lo8(contra_identity)	 ;  tmp90,
	ldi r31,hi8(contra_identity)	 ; ,
/* #APP */
 ;  45 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/net/network.c" 1
	lpm r30, Z	 ;  __result
	
 ;  0 "" 2
/* #NOAPP */
	std Y+1,r30	 ;  uzenet_rom_identity_keep_byte, __result
	ldd r24,Y+1	 ;  D.3170, uzenet_rom_identity_keep_byte
	ldi r24,lo8(1)	 ;  tmp91,
	sts network_phase,r24	 ;  network_phase, tmp91
	sts network_pause_rx,__zero_reg__	 ;  network_pause_rx,
	sts network_input_ready,__zero_reg__	 ;  network_input_ready,
	sts network_step_done,__zero_reg__	 ;  network_step_done,
	sts network_error,__zero_reg__	 ;  network_error,
	sts 193,__zero_reg__	 ;  MEM[(volatile uint8_t *)193B],
	ldi r24,lo8(98)	 ;  tmp94,
	ldi r30,lo8(un_uart)	 ;  tmp93,
	ldi r31,hi8(un_uart)	 ; ,
	movw r26,r30	 ; , tmp93
	0:
	st X+,__zero_reg__	 ; 
	dec r24	 ;  tmp94
	brne 0b
	cbi 0x2,7	 ; ,
	cbi 0x1,7	 ; ,
	cbi 0xb,3	 ; ,
	sbi 0xa,3	 ; ,
	call UzenetPlatformWaitFrame	 ; 
	call UzenetPlatformWaitFrame	 ; 
	cbi 0xa,3	 ; ,
	call UzenetBootOpenDefault	 ; 
	ldi r24,lo8(-124)	 ; ,
	ldi r25,lo8(3)	 ; ,
	call UzenetBootWaitForLink	 ; 
	cpse r24,__zero_reg__	 ;  D.3171,
	rjmp .L120	 ; 
	lds r24,un_uart+42	 ;  D.3170, un_uart.rx_head
	sts un_uart+43,r24	 ;  un_uart.rx_tail, D.3170
	call GetVsyncCounter	 ; 
	movw r10,r24	 ;  start,
	call GetVsyncCounter	 ; 
	ldi r18,lo8(17)	 ;  tmp109,
	mul r18,r24	 ;  tmp109,
	movw r22,r0	 ;  D.3173
	mul r18,r25	 ;  tmp109,
	add r23,r0	 ;  D.3173
	clr __zero_reg__
	ldi r18,lo8(2)	 ; ,
	ldi r20,lo8(13)	 ; ,
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_start	 ; 
	ldi r17,0	 ;  step
	mov r12,__zero_reg__	 ;  sent
	mov r13,__zero_reg__	 ;  sent
	ldi r16,lo8(17)	 ;  tmp151,
.L99:
	call GetVsyncCounter	 ; 
	sub r24,r10	 ;  D.3172, start
	sbc r25,r11	 ;  D.3172, start
	cpi r24,-16	 ;  D.3172,
	cpc r25,__zero_reg__	 ;  D.3172
	brlo .+2	 ; 
	rjmp .L103	 ; 
	call UzenetPlatformCancelled	 ; 
	tst r24	 ; 
	breq .L100	 ; ,
	ldi r24,lo8(6)	 ; ,
	rjmp .L120	 ; 
.L100:
	call GetVsyncCounter	 ; 
	mul r16,r24	 ;  tmp151,
	movw r14,r0	 ;  sent
	mul r16,r25	 ;  tmp151,
	add r15,r0	 ;  sent
	clr __zero_reg__
	lds r22,un_uart+43	 ;  D.3170, un_uart.rx_tail
	lds r24,un_uart+42	 ;  D.3170, un_uart.rx_head
	subi r22,lo8(-(-1))	 ;  D.3170,
	sub r22,r24	 ;  D.3170, D.3170
	andi r22,lo8(31)	 ;  D.3170,
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_flow	 ; 
	ldi r20,lo8(7)	 ; ,
	movw r22,r14	 ; , sent
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_poll	 ; 
	lds r24,un_uart+34	 ;  D.3170, un_uart.serial.phase
	cpi r24,lo8(7)	 ;  D.3170,
	brne .+2	 ; 
	rjmp .L103	 ; 
.L116:
	lds r25,un_uart+43	 ;  D.3170, un_uart.rx_tail
	lds r24,un_uart+42	 ;  D.3170, un_uart.rx_head
	cp r25,r24	 ;  D.3170, D.3170
	brne .+2	 ; 
	rjmp .L122	 ; 
	call um_uart_read	 ; 
	tst r24	 ;  n
	breq .L116	 ; ,
	cpi r17,lo8(1)	 ;  step,
	brne .L116	 ; ,
	cpi r24,lo8(6)	 ;  n,
	breq .+2	 ; 
	rjmp .L103	 ; 
	lds r24,un_uart	 ;  un_uart.serial.rx.data, un_uart.serial.rx.data
	cpi r24,lo8(-119)	 ;  un_uart.serial.rx.data,
	breq .+2	 ; 
	rjmp .L103	 ; 
	ldi r22,0	 ; 
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_flow	 ; 
	call UzenetPlatformWaitFrame	 ; 
	call UzenetPlatformWaitFrame	 ; 
	ldi r22,0	 ; 
	ldi r23,lo8(-62)	 ; ,
	ldi r24,lo8(1)	 ; ,
	ldi r25,0	 ; 
	call UzenetPlatformUartReopen	 ; 
	ldi r24,lo8(setup)	 ; ,
	mov r14,r24	 ;  tmp119,
	ldi r24,hi8(setup)	 ; ,
	mov r15,r24	 ; ,
	ldi r24,lo8(25)	 ;  tmp120,
	movw r30,r14	 ; , tmp119
	0:
	st Z+,__zero_reg__	 ; 
	dec r24	 ;  tmp120
	brne 0b
	ldi r20,lo8(8)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(contra_identity+8)	 ; ,
	ldi r23,hi8(contra_identity+8)	 ; ,
	ldi r24,lo8(setup+3)	 ; ,
	ldi r25,hi8(setup+3)	 ; ,
	call memcpy_P	 ; 
	ldi r20,lo8(4)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(network_compat)	 ; ,
	ldi r23,hi8(network_compat)	 ; ,
	ldi r24,lo8(setup+11)	 ; ,
	ldi r25,hi8(setup+11)	 ; ,
	call memcpy_P	 ; 
	sts setup+19,r17	 ;  setup, step
	ldi r24,lo8(2)	 ;  tmp125,
	sts setup+20,r24	 ;  setup, tmp125
	ldi r25,lo8(-63)	 ;  tmp127,
	sts setup+21,r25	 ;  setup, tmp127
	ldi r25,lo8(-124)	 ;  tmp129,
	sts setup+22,r25	 ;  setup, tmp129
	sts setup+2,r17	 ;  setup, step
	sts un_uart+28+1,r15	 ;  un_uart.serial.tx, tmp119
	sts un_uart+28,r14	 ;  un_uart.serial.tx, tmp119
	sts completed,__zero_reg__	 ;  completed,
	sts completed+1,__zero_reg__	 ;  completed,
	sts completed+2,__zero_reg__	 ;  completed,
	sts completed+3,__zero_reg__	 ;  completed,
	sts check_due,__zero_reg__	 ;  check_due,
	sts network_phase,r24	 ;  network_phase, tmp125
	rjmp .L96	 ; 
.L122:
	lds r22,un_uart+43	 ;  D.3170, un_uart.rx_tail
	lds r24,un_uart+42	 ;  D.3170, un_uart.rx_head
	subi r22,lo8(-(-1))	 ;  D.3170,
	sub r22,r24	 ;  D.3170, D.3170
	andi r22,lo8(31)	 ;  D.3170,
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_flow	 ; 
	cpse r17,__zero_reg__	 ;  step,
	rjmp .L105	 ; 
	lds r24,un_uart+34	 ;  D.3170, un_uart.serial.phase
	cpi r24,lo8(6)	 ;  D.3170,
	brne .L106	 ; ,
	lds r24,un_uart+40	 ;  un_uart.serial.length, un_uart.serial.length
	cpse r24,__zero_reg__	 ;  un_uart.serial.length,
	rjmp .L106	 ; 
	ldi r18,0	 ; 
	ldi r19,lo8(-62)	 ; ,
	ldi r20,lo8(1)	 ; ,
	ldi r21,0	 ; 
	ldi r22,lo8(un_uart+86)	 ; ,
	ldi r23,hi8(un_uart+86)	 ; ,
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_set_baud	 ; 
	tst r24	 ; 
	breq .L106	 ; ,
	rjmp .L121	 ; 
.L105:
	lds r24,un_uart+39	 ;  un_uart.serial.pending, un_uart.serial.pending
	tst r24	 ;  un_uart.serial.pending
	breq .L110	 ; ,
	movw r24,r14	 ;  D.3172, sent
	sub r24,r12	 ;  D.3172, sent
	sbc r25,r13	 ;  D.3172, sent
	cpi r24,-6	 ;  D.3172,
	cpc r25,__zero_reg__	 ;  D.3172
	brlo .L110	 ; ,
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_retry	 ; 
	cpse r24,__zero_reg__	 ; 
.L121:
	movw r12,r14	 ;  sent, sent
.L110:
	ldi r17,lo8(1)	 ;  step,
.L106:
	call UzenetPlatformWaitFrame	 ; 
	rjmp .L99	 ; 
.L103:
	ldi r24,lo8(5)	 ; ,
.L120:
	call fail	 ; 
.L96:
/* epilogue start */
	 ; SP += 1	 ; 
	pop __tmp_reg__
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
	ret
	.size	NetworkJoin, .-NetworkJoin
	.section	.text.NetworkTick,"ax",@progbits
.global	NetworkTick
	.type	NetworkTick, @function
NetworkTick:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,network_input_ready	 ;  D.3177, network_input_ready
	tst r24	 ;  D.3177
	breq .L124	 ; ,
	lds r24,jungle_loading	 ;  D.3177, jungle_loading
	cpse r24,__zero_reg__	 ;  D.3177,
	rjmp .L126	 ; 
	lds r25,network_phase	 ;  D.3178, network_phase
	cpi r25,lo8(6)	 ;  D.3178,
	breq .L125	 ; ,
	lds r25,network_phase	 ;  D.3178, network_phase
	cpi r25,lo8(7)	 ;  D.3178,
	brne .L124	 ; ,
.L125:
	lds r22,pads+1	 ; , pads
	lds r24,pads	 ; , pads
	call JungleGameTickPair	 ; 
	lds r24,completed	 ;  completed, completed
	lds r25,completed+1	 ;  completed, completed
	lds r26,completed+2	 ;  completed, completed
	lds r27,completed+3	 ;  completed, completed
	adiw r24,1	 ;  D.3179,
	adc r26,__zero_reg__	 ;  D.3179
	adc r27,__zero_reg__	 ;  D.3179
	sts completed,r24	 ;  completed, D.3179
	sts completed+1,r25	 ;  completed, D.3179
	sts completed+2,r26	 ;  completed, D.3179
	sts completed+3,r27	 ;  completed, D.3179
	sts network_input_ready,__zero_reg__	 ;  network_input_ready,
	ldi r24,lo8(1)	 ;  tmp54,
	sts network_step_done,r24	 ;  network_step_done, tmp54
/* #APP */
 ;  101 "/home/datastream/dev/uzenet-main/client-programs/Contra/src/net/network.c" 1
	.global NetworkStepDone
NetworkStepDone:
 ;  0 "" 2
/* #NOAPP */
	ret
.L126:
	ldi r24,0	 ;  D.3177
.L124:
	ret
	.size	NetworkTick, .-NetworkTick
	.section	.text.NetworkPoll,"ax",@progbits
.global	NetworkPoll
	.type	NetworkPoll, @function
NetworkPoll:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,network_phase	 ;  D.3182, network_phase
	cpi r24,lo8(2)	 ;  D.3182,
	brlo .L133	 ; ,
	lds r24,network_phase	 ;  D.3182, network_phase
	cpi r24,lo8(8)	 ;  D.3182,
	brsh .L133	 ; ,
	lds r24,network_step_done	 ;  D.3182, network_step_done
	cpse r24,__zero_reg__	 ;  D.3182,
	rjmp .L135	 ; 
	lds r24,network_poll_due	 ;  D.3182, network_poll_due
	cpse r24,__zero_reg__	 ;  D.3182,
	rjmp .L135	 ; 
	lds r25,un_uart+42	 ;  D.3182, un_uart.rx_head
	lds r24,un_uart+43	 ;  D.3182, un_uart.rx_tail
	cpse r25,r24	 ;  D.3182, D.3182
	rjmp .L135	 ; 
	lds r24,un_uart+40	 ;  un_uart.serial.length, un_uart.serial.length
	tst r24	 ;  un_uart.serial.length
	breq .L133	 ; ,
.L135:
	sts network_poll_due,__zero_reg__	 ;  network_poll_due,
	jmp network_pump	 ; 
.L133:
	ret
	.size	NetworkPoll, .-NetworkPoll
	.section	.text.NetworkClose,"ax",@progbits
.global	NetworkClose
	.type	NetworkClose, @function
NetworkClose:
	push r28	 ; 
	push r29	 ; 
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	sts network_input_ready,__zero_reg__	 ;  network_input_ready,
	ldi r24,lo8(1)	 ;  tmp53,
	sts network_phase,r24	 ;  network_phase, tmp53
	sts network_pause_rx,__zero_reg__	 ;  network_pause_rx,
	ldi r28,0	 ;  f
	ldi r29,0	 ;  result
.L140:
	lds r24,un_uart+34	 ;  D.3192, un_uart.serial.phase
	cpi r24,lo8(6)	 ;  D.3192,
	brne .L146	 ; ,
	ldi r20,lo8(32)	 ; ,
	ldi r22,0	 ; 
	ldi r23,0	 ; 
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_poll	 ; 
.L141:
	lds r25,un_uart+43	 ;  D.3192, un_uart.rx_tail
	lds r24,un_uart+42	 ;  D.3192, un_uart.rx_head
	cp r25,r24	 ;  D.3192, D.3192
	breq .L156	 ; ,
	call um_uart_read	 ; 
	cpi r24,lo8(2)	 ; ,
	brne .L141	 ; ,
	lds r29,un_uart+1	 ;  result, un_uart.serial.rx.data
	rjmp .L141	 ; 
.L156:
	cpi r29,lo8(2)	 ;  result,
	brne .L144	 ; ,
.L146:
	sts 193,__zero_reg__	 ;  MEM[(volatile uint8_t *)193B],
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_abort	 ; 
	sts network_phase,__zero_reg__	 ;  network_phase,
	ldi r24,lo8(1)	 ;  tmp58,
	sts network_pause_rx,r24	 ;  network_pause_rx, tmp58
/* epilogue start */
	pop r29	 ; 
	pop r28	 ; 
	ret
.L144:
	lds r24,un_uart+40	 ;  un_uart.serial.length, un_uart.serial.length
	cpi r29,lo8(1)	 ;  result,
	brne .L145	 ; ,
	cpse r24,__zero_reg__	 ;  un_uart.serial.length,
	rjmp .L147	 ; 
	rjmp .L146	 ; 
.L145:
	cpse r24,__zero_reg__	 ;  un_uart.serial.length,
	rjmp .L147	 ; 
	mov r24,r28	 ;  D.3191, f
	andi r24,lo8(7)	 ;  D.3191,
	brne .L147	 ; ,
	ldi r22,lo8(un_uart+86)	 ; ,
	ldi r23,hi8(un_uart+86)	 ; ,
	ldi r24,lo8(un_uart)	 ; ,
	ldi r25,hi8(un_uart)	 ; ,
	call um_cancel	 ; 
.L147:
	call UzenetPlatformWaitFrame	 ; 
	subi r28,lo8(-(1))	 ;  f,
	cpi r28,lo8(-46)	 ;  f,
	breq .+2	 ; 
	rjmp .L140	 ; 
	rjmp .L146	 ; 
	.size	NetworkClose, .-NetworkClose
	.section	.bss.check_hash,"aw",@nobits
	.type	check_hash, @object
	.size	check_hash, 4
check_hash:
	.zero	4
	.section	.bss.check_frame,"aw",@nobits
	.type	check_frame, @object
	.size	check_frame, 4
check_frame:
	.zero	4
	.section	.bss.completed,"aw",@nobits
	.type	completed, @object
	.size	completed, 4
completed:
	.zero	4
	.section	.bss.check_due,"aw",@nobits
	.type	check_due, @object
	.size	check_due, 1
check_due:
	.zero	1
	.section	.bss.pads,"aw",@nobits
	.type	pads, @object
	.size	pads, 2
pads:
	.zero	2
	.section	.bss.setup,"aw",@nobits
	.type	setup, @object
	.size	setup, 25
setup:
	.zero	25
.global	network_error
	.section	.bss.network_error,"aw",@nobits
	.type	network_error, @object
	.size	network_error, 1
network_error:
	.zero	1
.global	network_seat
	.section	.bss.network_seat,"aw",@nobits
	.type	network_seat, @object
	.size	network_seat, 1
network_seat:
	.zero	1
.global	network_poll_due
	.section	.bss.network_poll_due,"aw",@nobits
	.type	network_poll_due, @object
	.size	network_poll_due, 1
network_poll_due:
	.zero	1
.global	network_pause_rx
	.section	.bss.network_pause_rx,"aw",@nobits
	.type	network_pause_rx, @object
	.size	network_pause_rx, 1
network_pause_rx:
	.zero	1
.global	network_step_done
	.section	.bss.network_step_done,"aw",@nobits
	.type	network_step_done, @object
	.size	network_step_done, 1
network_step_done:
	.zero	1
.global	network_input_ready
	.section	.bss.network_input_ready,"aw",@nobits
	.type	network_input_ready, @object
	.size	network_input_ready, 1
network_input_ready:
	.zero	1
.global	network_phase
	.section	.bss.network_phase,"aw",@nobits
	.type	network_phase, @object
	.size	network_phase, 1
network_phase:
	.zero	1
	.section	.progmem.data.contra_identity,"a",@progbits
	.type	contra_identity, @object
	.size	contra_identity, 20
contra_identity:
#include "rom_identity.inc"
	.section	.progmem.data.network_compat,"a",@progbits
	.type	network_compat, @object
	.size	network_compat, 4
network_compat:
#include "network_identity.inc"
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
