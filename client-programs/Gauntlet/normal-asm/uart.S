/* Maintained AVR assembly for the canonical normal128K cartridge.
 * Migrated from network/uart.c using the verified
 * existing instruction sequence. This initial conversion is behavior/size
 * neutral; it is not a claim that compiler-emitted code is hand-optimized.
 * The C original remains a reference for alternate builds and regression work.
 * Do not regenerate over manual assembly changes. See normal-asm/README.md.
 */
	.file	"uart.c"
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
 ;  -D VRAM_TILES_V=24 -D RTLIST_ENABLE=0 ../network/uart.c -mn-flash=1
 ;  -mno-skip-bug -mstrict-X -mcall-prologues -mmcu=avr5
 ;  -auxbase-strip /home/datastream/dev/uzebox-master/demos/Gauntlet/normal-asm/uart.S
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

.global	link_rx
	.section	.bss.link_rx,"aw",@nobits
	.type	link_rx, @object
	.size	link_rx, 32
link_rx:
	.zero	32
.global	link_rx_head
	.section	.bss.link_rx_head,"aw",@nobits
	.type	link_rx_head, @object
	.size	link_rx_head, 1
link_rx_head:
	.zero	1
.global	link_rx_large
	.section	.bss.link_rx_large,"aw",@nobits
	.type	link_rx_large, @object
	.size	link_rx_large, 1
link_rx_large:
	.zero	1
.global	link_tx
	.section	.bss.link_tx,"aw",@nobits
	.type	link_tx, @object
	.size	link_tx, 1
link_tx:
	.zero	1
.global	link_tx_left
	.section	.bss.link_tx_left,"aw",@nobits
	.type	link_tx_left, @object
	.size	link_tx_left, 1
link_tx_left:
	.zero	1
	.section	.bss.tail,"aw",@nobits
	.type	tail, @object
	.size	tail, 1
tail:
	.zero	1
	.section	.text.GnUartInit,"ax",@progbits
.global	GnUartInit
	.type	GnUartInit, @function
GnUartInit:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call GnUartStop	 ;  PD1 idle-high, UCSR0B=0, release PA7, link_tx_left=0
	sts link_rx_large,__zero_reg__	 ;  link_rx_large,
	sts tail,__zero_reg__	 ;  tail,
	sts link_rx_head,__zero_reg__	 ;  link_rx_head,
	ldi r30,lo8(192)	 ;  UCSR0A base (0xC0)
	ldi r31,0	 ; 
	ldi r18,lo8(2)	 ;  U2X0
	std Z+0,r18	 ;  UCSR0A = U2X0
	std Z+5,r25	 ;  UBRR0H = divider >> 8
	std Z+4,r24	 ;  UBRR0L = divider
	ldi r24,lo8(6)	 ;  UCSZ01|UCSZ00
	std Z+2,r24	 ;  UCSR0C
	ldi r24,lo8(24)	 ;  RXEN0|TXEN0
	std Z+1,r24	 ;  UCSR0B
	ret
	.size	GnUartInit, .-GnUartInit
	.section	.text.GnUartStop,"ax",@progbits
.global	GnUartStop
	.type	GnUartStop, @function
GnUartStop:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sbi 0xb,1	 ;  PORTD |= _BV(PD1) idle-high guard
	sbi 0xa,1	 ;  DDRD |= _BV(PD1)
	sts 193,__zero_reg__	 ;  MEM[(volatile uint8_t *)193B],
	cbi 0x1,7	 ; ,
	cbi 0x2,7	 ; ,
	sts link_tx_left,__zero_reg__	 ;  link_tx_left,
	ret
	.size	GnUartStop, .-GnUartStop
	.section	.text.um_write,"ax",@progbits
.global	um_write
	.type	um_write, @function
um_write:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r25,link_tx_left	 ;  D.1901, link_tx_left
	cpse r25,__zero_reg__	 ;  D.1901,
	rjmp .L5	 ; 
	lds r25,192	 ;  D.1901, MEM[(volatile uint8_t *)192B]
	ori r25,lo8(64)	 ;  D.1901,
	sts 192,r25	 ;  MEM[(volatile uint8_t *)192B], D.1901
	sts link_tx,r24	 ;  link_tx, byte
	ldi r24,lo8(1)	 ;  tmp50,
	sts link_tx_left,r24	 ;  link_tx_left, tmp50
	ret
.L5:
	ldi r24,0	 ;  D.1900
	ret
	.size	um_write, .-um_write
	.section	.text.GnUartTxIdle,"ax",@progbits
.global	GnUartTxIdle
	.type	GnUartTxIdle, @function
GnUartTxIdle:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,link_tx_left	 ;  D.1905, link_tx_left
	cpse r24,__zero_reg__	 ;  D.1905,
	rjmp .L9	 ; 
	lds r24,192	 ;  D.1905, MEM[(volatile uint8_t *)192B]
	bst r24,6	 ;  D.1905,
	clr r24	 ;  D.1904
	bld r24,0	 ;  D.1904
	ret
.L9:
	ldi r24,0	 ;  D.1904
	ret
	.size	GnUartTxIdle, .-GnUartTxIdle
	.section	.text.GnUartRead,"ax",@progbits
.global	GnUartRead
	.type	GnUartRead, @function
GnUartRead:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	/* Lock-free ring pop and idle poll (0 cycles cli). Only the direct
	 * UDR0 fallback briefly masks interrupts (<= 12 cycles, well below the
	 * 34-cycle false-VSync threshold) while re-checking ring/RXC0 order. */
	clr r25	 ;  byte high = 0
	lds r18,tail
	lds r24,link_rx_head
	cp r18,r24
	breq .Lrx_direct
.Lrx_ring:
	mov r30,r18
	ldi r31,0
	subi r30,lo8(-(link_rx))
	sbci r31,hi8(-(link_rx))
	ld r24,Z
	inc r18
	andi r18,lo8(31)
	sts tail,r18
	ret
.Lrx_direct:
	ldi r30,lo8(192)	 ;  UCSR0A (0xC0)
	ldi r31,0
	ld r24,Z
	sbrs r24,7	 ;  RXC0
	rjmp .Lrx_none
	in r19,__SREG__
	cli
	lds r24,link_rx_head
	cp r18,r24
	brne .Lrx_raced
	ldd r24,Z+6	 ;  UDR0 (0xC6); RXC0 cannot clear without ISR advancing head
	cbi 0x1,7	 ;  release PA7 (match ISR)
	out __SREG__,r19
	ret
.Lrx_raced:
	out __SREG__,r19
	rjmp .Lrx_ring
.Lrx_none:
	ser r24
	ser r25
	ret
	.size	GnUartRead, .-GnUartRead
	.section	.text.GnUartFlow,"ax",@progbits
.global	GnUartFlow
	.type	GnUartFlow, @function
GnUartFlow:
    /* Keep HSYNC IRQ latency <= 6 cycles (0 cycles when PA7 already low or
     * releasing flow) so spinning in Pump never delays TIMER1_COMPA into the
     * 1718..1786-cycle false-VSync window. Preserves r22:r23 for LinkPollByte. */
    movw r30,r24
    ldd r19,Z+34
    ldi r18,8                 /* TXEN0 only while arming/pulsing GPIO0. */
    cpi r19,3                 /* UM_LOW_ACK: receive before ENTERED. */
    brlo 1f
    ori r18,16                /* RXEN0 */
1:  sts 193,r18
    subi r19,5                /* UM_ENTERED (5) or UM_READY (6)? */
    cpi r19,2
    brsh .Lflow_clr
.Lflow_active:
    lds r20,link_rx_head
    lds r21,tail
    dec r21
    sub r21,r20
    andi r21,31
    ldd r19,Z+37              /* serial->threshold */
    inc r19                   /* hysteresis reserve (matches ready=0) */
    cp r19,r21                /* (threshold + 1) < free? */
    brlo .Lflow_ready
    cbi 0x1,7                 /* release PA7 (atomic) */
    cbi 0x2,7
.Lflow_clr:
    std Z+35,__zero_reg__
    ret
.Lflow_ready:
    ldi r18,1
    sbis 0x1,7                /* already asserted low & no RX raced? */
    rjmp .Lflow_assert
.Lflow_done:
    std Z+35,r18
    ret
.Lflow_assert:
    cbi 0x2,7                 /* PORTA.7 = 0 before cli */
    in r0,__SREG__
    cli
    lds r19,link_rx_head      /* verify no RX arrived since snapshot */
    cpse r19,r20
    rjmp .Lflow_raced
    sbi 0x1,7                 /* assert PA7 low (CTS ready) */
    out __SREG__,r0
    rjmp .Lflow_done
.Lflow_raced:
    out __SREG__,r0
    rjmp .Lflow_active
	.size	GnUartFlow, .-GnUartFlow
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
