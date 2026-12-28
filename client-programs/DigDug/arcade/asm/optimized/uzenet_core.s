/* Lean hand-assembled UzeNet UART-v4 lockstep client for Dig Dug Arcade 128K.
 * Wire-compatible with uzenet custom-firmware PROTOCOL_V4 (PA7 open-drain flow,
 * 57,600 baud U2X0 UBRR0L=61, tail=7 / hw=2 / reserve=9, 16-byte RX ring,
 * 0x7e/0x7d framing, CRC-8/ATM 0x07, deferred UM_START + UM_EXCHANGE + UM_CANCEL).
 * Static SRAM: 39 B .bss + 1 B aliased in unused sprites+1 (0 RAM tiles dropped).
 * Lock-free 3-stage TX pipeline: ArcadeFrame -> (net_tx_len) -> WaitVsync NetTxPump
 * -> (net_tx_flag) -> namco_mixer scanline UART -> UDR0 (full 57.6 kbps, 0 cli jitter). */

/* AVR I/O & memory-mapped UART addresses (ATmega644) */
.equ IO_PINA,    0x00
.equ IO_DDRA,    0x01
.equ IO_PORTA,   0x02
.equ IO_DDRD,    0x0a
.equ IO_PORTD,   0x0b
.equ IO_SREG,    0x3f
.equ MEM_UCSR0A, 0xc0
.equ MEM_UCSR0B, 0xc1
.equ MEM_UCSR0C, 0xc2
.equ MEM_UBRR0L, 0xc4
.equ MEM_UBRR0H, 0xc5

/* net_phase values */
.equ NP_OFF,      0
.equ NP_HIGH,     1
.equ NP_PULSE,    2
.equ NP_LOW_ACK,  3
.equ NP_HIGH_ACK, 4
.equ NP_ENTRY,    5
.equ NP_START,    6
.equ NP_ROOM,     7
.equ NP_RUN,      8
.equ NP_EXCH,     9
.equ NP_FAILED,  10
.equ NP_STOP,    11

/* net_flags bits */
.equ NF_INFRAME,  0
.equ NF_ESC,      1
.equ NF_BAD,      2
.equ NF_PENDING,  3
.equ NF_TXSETUP,  4
.equ NF_REUSE,    5
.equ NF_LOCALP2,  6
.equ NF_CANCEL,   7

/* Offsets from net_rx_head (all within 23 bytes for 2-byte ldd/std Y+k access) */
.equ U_HEAD,      0
.equ U_TAIL,      1
.equ U_ERR,       2
.equ U_RXBUF,     3
.equ U_REQ,       9
.equ U_PHASE,    14
.equ U_FLAGS,    15
.equ U_TAG,      16
.equ U_RXCNT,    17
.equ U_TXPOS,    18
.equ U_TXLEN,    19
.equ U_TXFLAG,   20
.equ U_TSTART,   21
.equ U_TSINCE,   22

/* 22-byte UM_START payload template (body[2..23] sans CRC) packed in .uzepgmorigin!
 * Game ID: DIGDUG82; compat: 44 44 02 (00 ^ diff); room: 0 (automatch);
 * local: 1, total: 2; flags: 0xC1 (width=1 | UM_DEFER | redundant);
 * delay: 0x88 (UM_AUTO_DELAY | max 8 -> smooth 60 FPS up to ~133 ms RTT); rollback: 0. */
	.section .uzepgmorigin,"a",@progbits
.L_un_start_cfg:
	.byte 1,'D','I','G','D','U','G','8','2'
	.byte 0x44,0x44,0x02,0x00
	.byte 0,0,0,0
	.byte 1,2,0xc1,0x88,0

	.section .bss.uzenet,"aw",@nobits
.global net_rx_ring,net_rx_head,net_rx_tail,net_rx_err
.global net_rx_buf,net_req,net_phase,net_flags,net_tx_len,net_tx_flag
.global net_t_start,net_in_pump,arcade_menu
net_rx_ring:   .zero 16
net_rx_head:   .zero 1
net_rx_tail:   .zero 1
net_rx_err:    .zero 1
net_rx_buf:    .zero 6
net_req:       .zero 5
net_phase:     .zero 1
net_flags:     .zero 1
net_tag:       .zero 1
net_rx_cnt:    .zero 1
net_tx_pos:    .zero 1
net_tx_len:    .zero 1
net_tx_flag:   .zero 1
net_t_start:   .zero 1
net_t_since:   .zero 1
net_in_pump:   .zero 1
arcade_menu:   .zero 1

	.section .text.uzenet,"ax",@progbits
.L_un_enter_hdr:
	.byte 'U','N',4,2

/* Internal: release PA7 open-drain & clear ready flag. */
.L_un_rel_pa7:
	cbi IO_DDRA,7
	cbi IO_PORTA,7
	ret

/* Internal: disable UART + clear TX pipeline + release PA7 (expects Y = net_rx_head). */
.L_un_hw_off:
	std Y+U_TXLEN,r1
	std Y+U_TXFLAG,r1
	sts MEM_UCSR0B,r1
	rjmp .L_un_rel_pa7

/* Internal: fault the transport cleanly (phase = NP_FAILED, UART/PA7 off). */
.L_un_fault:
	ldi r24,NP_FAILED
	std Y+U_PHASE,r24
	rjmp .L_un_hw_off

/* Internal: CRC-8/ATM (poly 0x07) over X[0..r19-1], returns CRC in r24; leaves X at end. */
.L_un_crc_span:
	clr r24
	ldi r21,7
1:
	ld r22,X+
	eor r24,r22
	ldi r20,8
2:
	lsl r24
	brcc 3f
	eor r24,r21
3:
	dec r20
	brne 2b
	dec r19
	brne 1b
	ret

/* Internal: lock-free PA7 receive-space update (0 cli -> 0 HSYNC jitter; Y = net_rx_head).
 * namco_mixer.s handles pausing (1 -> 0) atomically at used >= 6; this only resumes (0 -> 1)
 * when free >= 11 (used <= 4, i.e. tail=7 + hw=2 + hysteresis=1). */
.L_un_flow:
	sbic IO_DDRA,7               /* already ready; namco_mixer pauses atomically */
	ret
	ldd r18,Y+U_PHASE
	subi r18,NP_ENTRY
	cpi r18,5
	brsh .L_un_flow_ret
	rcall .L_un_free
	cpi r18,11                   /* free >= 11 (used <= 4) => safe to resume */
	brlo .L_un_flow_ret
	cbi IO_PORTA,7
	sbi IO_DDRA,7
	/* Recheck in case VSync ISR preempted and filled ring past threshold. */
	rcall .L_un_free
	cpi r18,10
	brsh .L_un_flow_ret
	cbi IO_DDRA,7
.L_un_flow_ret:
	ret
.L_un_free:
	ldd r18,Y+U_TAIL
	ldd r19,Y+U_HEAD
	sub r18,r19
	dec r18
	andi r18,15
	ret

/* Internal: launch UM_START request (shared by warm reuse & ENTERED; Y = net_rx_head). */
.L_un_send_start:
	ldi r24,NP_START
	std Y+U_PHASE,r24
	ldd r24,Y+U_FLAGS
	ori r24,(1<<NF_TXSETUP)
	std Y+U_FLAGS,r24
	ldi r26,lo8(arcade_enemies)
	ldi r27,hi8(arcade_enemies)
	ldi r19,21
	/* fall through to .L_un_send_req */

/* Internal: prepare request in active TX buffer (X = buf, r19 = arg_count, Y = net_rx_head).
 * Writes net_tx_pos=0 BEFORE publishing net_tx_len (lock-free handoff to NetTxPump). */
.L_un_send_req:
	ldi r18,0x30
	st X+,r18
	ldd r18,Y+U_TAG
	inc r18
	std Y+U_TAG,r18
	st X,r18
	sbiw r26,1
	subi r19,lo8(-4)             /* total body len including CRC */
	push r19
	dec r19
	rcall .L_un_crc_span
	st X,r24
	std Y+U_TXPOS,r1
	ldd r18,Y+U_FLAGS
	ori r18,(1<<NF_PENDING)
	std Y+U_FLAGS,r18
	lds r18,arcade_world_frame
	std Y+U_TSINCE,r18
	pop r19
	std Y+U_TXLEN,r19            /* publish last! */
	ret

/* Internal: return active RX decode buffer in Z (arcade_enemies+25 on Title/Connect,
 * net_rx_buf during gameplay) and max buffer size in r21 (Y = net_rx_head). */
.L_un_rx_ptr:
	ldd r21,Y+U_PHASE
	cpi r21,NP_ROOM
	brsh 1f
	ldi r30,lo8(arcade_enemies+25)
	ldi r31,hi8(arcade_enemies+25)
	ldi r21,13
	ret
1:
	ldi r30,lo8(net_rx_buf)
	ldi r31,hi8(net_rx_buf)
	ldi r21,6
	ret

/* Public: NetTxPump — called from WaitVsync spin loop in main().
 * Lock-free feed of 1-byte scanline UART TX mailbox at full 57,600 baud (0 pushes). */
.global NetTxPump
	.type NetTxPump,@function
NetTxPump:
	ldi r30,lo8(net_rx_head)
	ldi r31,hi8(net_rx_head)
	ldd r18,Z+U_TXLEN
	tst r18
	breq .L_ntp_ret
	ldd r19,Z+U_TXFLAG
	tst r19
	brne .L_ntp_ret
	ldd r25,Z+U_TXPOS
	mov r19,r25
	andi r19,127
	ldi r24,0x7e
	tst r19
	breq .L_ntp_next             /* pos == 0: opening 0x7e */
	cp r18,r19
	brlo .L_ntp_end              /* pos > len: closing 0x7e */
	ldd r20,Z+U_FLAGS
	ldi r26,lo8(net_req-1)
	ldi r27,hi8(net_req-1)
	sbrs r20,NF_TXSETUP
	rjmp 1f
	ldi r26,lo8(arcade_enemies-1)
	ldi r27,hi8(arcade_enemies-1)
1:
	add r26,r19
	adc r27,r1
	ld r24,X
	sbrc r25,7
	rjmp .L_ntp_esc2
	cpi r24,0x7d
	breq .L_ntp_esc1
	cpi r24,0x7e
	brne .L_ntp_next
.L_ntp_esc1:
	ori r25,128
	ldi r24,0x7d
	rjmp .L_ntp_put
.L_ntp_esc2:
	ldi r20,0x20
	eor r24,r20
.L_ntp_next:
	mov r25,r19
	inc r25
	rjmp .L_ntp_put
.L_ntp_end:
	clr r25                      /* finished closing 0x7e */
.L_ntp_put:
	sts net_tx_byte,r24
	ldi r20,1
	std Z+U_TXFLAG,r20
	tst r25
	breq 2f
	std Z+U_TXPOS,r25
	ret
2:
	std Z+U_TXLEN,r1             /* retain net_tx_pos for retry rewind! */
.L_ntp_ret:
	/* Continuous main-thread RX drain during WaitVsync: prevents net_rx_ring
	 * from ever hitting the 6-byte PA7 pause wall mid-frame (enabling full 60 FPS
	 * single-frame UM_EXCHANGE round trips and saving 1-2 VBlank scanlines). */
	ldd r18,Z+U_HEAD
	ldd r19,Z+U_TAIL
	cp r18,r19
	breq .L_ntp_done
	ldd r18,Z+U_PHASE
	subi r18,NP_ENTRY
	cpi r18,5
	brsh .L_ntp_done
	ldi r24,1
	sts net_in_pump,r24
	push r28
	push r29
	movw r28,r30
	rcall .L_un_drain_rx
	pop r29
	pop r28
	sts net_in_pump,r1
.L_ntp_done:
	ret
	.size NetTxPump,.-NetTxPump

/* Public: NetStart — begin UART-v4 session from Title screen.
 * Refuses hardware UzeNet if IsRunningInEmulator() >= 2 (emulator netplay active). */
.global NetStart
	.type NetStart,@function
NetStart:
	push r28
	push r29
	ldi r28,lo8(net_rx_head)
	ldi r29,hi8(net_rx_head)
	call IsRunningInEmulator
	cpi r24,2
	brlo 1f
	ldi r24,0x20                 /* mark emulator-netplay block for Title notice */
	sts arcade_menu,r24
	rcall .L_un_fault
	rjmp .L_nst_ret
1:
	sts arcade_menu,r1
	rcall .L_un_hw_off
	ldd r20,Y+U_FLAGS
	andi r20,(1<<NF_REUSE)
	movw r26,r28
	ldi r24,23                   /* clear net_rx_head..net_t_since incl. net_tx_flag */
2:
	st X+,r1
	dec r24
	brne 2b
	/* Copy 22-byte UM_START template into arcade_enemies[2..23], XORing difficulty. */
	ldi r30,lo8(.L_un_start_cfg)
	ldi r31,hi8(.L_un_start_cfg)
	ldi r26,lo8(arcade_enemies+2)
	ldi r27,hi8(arcade_enemies+2)
	ldi r24,22
3:
	lpm r25,Z+
	st X+,r25
	dec r24
	brne 3b
	lds r24,arcade_difficulty_dip
	andi r24,3
	sts arcade_enemies+14,r24    /* base compat[3] is 0x00, so 0 ^ diff == diff */
	/* Configure 57,600 baud (U2X0=1, UBRR0L=61, 8N1) and ESP enable PA6 high. */
	ldi r30,lo8(MEM_UCSR0A)
	ldi r31,hi8(MEM_UCSR0A)
	ldi r24,2
	st Z,r24                     /* UCSR0A = U2X0 */
	std Z+5,r1                   /* UBRR0H = 0 */
	ldi r24,61
	std Z+4,r24                  /* UBRR0L = 61 */
	ldi r24,6
	std Z+2,r24                  /* UCSR0C = 8N1 */
	sbi IO_DDRA,6
	sbi IO_PORTA,6
	lds r24,arcade_world_frame
	std Y+U_TSTART,r24
	std Y+U_TSINCE,r24
	/* Warm reuse skips PA7 handshake and issues UM_START immediately. */
	sbrs r20,NF_REUSE
	rjmp 4f
	ldi r24,0x18                 /* RXEN0|TXEN0 */
	std Z+1,r24
	rcall .L_un_send_start
	rcall .L_un_flow
	rjmp .L_nst_ret
4:
	ldi r24,NP_HIGH
	std Y+U_PHASE,r24
.L_nst_ret:
	pop r29
	pop r28
	ret
	.size NetStart,.-NetStart

/* Public: NetStop — called ONLY from main() (uses WaitVsync).
 * Sends bounded UM_CANCEL (preserving warm session on 0x85 0x01), else resets ESP. */
.global NetStop
	.type NetStop,@function
NetStop:
	push r28
	push r29
	ldi r28,lo8(net_rx_head)
	ldi r29,hi8(net_rx_head)
	ldd r24,Y+U_PHASE
	tst r24
	brne 1f
	rcall .L_un_rel_pa7
	rjmp .L_ns_pop
1:
	push r17
	clr r17
	lds r25,MEM_UCSR0B
	sbrs r25,4                   /* RXEN0 set => ESP was entered */
	rjmp .L_ns_reset
	cpi r24,NP_FAILED
	breq .L_ns_reset
	/* Switch to CANCEL state (net_phase = NP_EXCH so NetPoll drains RX). */
	ldi r24,NP_EXCH
	std Y+U_PHASE,r24
	std Y+U_TXLEN,r1
	ldi r24,5
	std Y+U_REQ,r24
	ldi r24,0x1b
	std Y+U_REQ+1,r24
	std Y+U_TXPOS,r1
	ldd r24,Y+U_FLAGS
	andi r24,~((1<<NF_TXSETUP)|(1<<NF_PENDING)|(1<<NF_REUSE))
	ori r24,(1<<NF_CANCEL)
	std Y+U_FLAGS,r24
	ldi r24,2
	std Y+U_TXLEN,r24            /* WaitVsync pumps TX; ArcadeFrame calls NetPoll */
	ldi r17,36
.L_ns_loop:
	ldd r24,Y+U_FLAGS
	sbrc r24,NF_REUSE
	rjmp .L_ns_reused
	ldd r24,Y+U_PHASE
	cpi r24,NP_FAILED
	breq .L_ns_reset
	ldi r24,1
	rcall .L_ns_vsync
	dec r17
	brne .L_ns_loop
	rjmp .L_ns_reset
.L_ns_reused:
	ldi r17,0xff                 /* bit 7 set => reused! */
.L_ns_reset:
	rcall .L_un_hw_off
	sbrc r17,7
	rjmp .L_ns_done
	/* Hard-reset ESP via PD3 low pulse (2 VSyncs) so next join starts clean. */
	cbi IO_PORTD,3
	sbi IO_DDRD,3
	ldi r24,2
	rcall .L_ns_vsync
	cbi IO_DDRD,3
.L_ns_done:
	std Y+U_PHASE,r1
	clr r24
	sbrc r17,7
	ldi r24,(1<<NF_REUSE)
	std Y+U_FLAGS,r24
	pop r17
.L_ns_pop:
	pop r29
	pop r28
	ret
.L_ns_vsync:
	clr r25
	jmp WaitVsync
	.size NetStop,.-NetStop

/* Public: NetPoll — advance PA7 entry, retry timeouts, drain RX ring, update PA7 flow.
 * Called every VSync from ArcadeFrame. */
.global NetPoll
	.type NetPoll,@function
NetPoll:
	lds r18,net_phase
	tst r18
	breq .L_np_fast_ret
	cpi r18,NP_FAILED
	brsh .L_np_fast_ret          /* NP_FAILED or NP_STOP */
	lds r19,net_in_pump
	tst r19
	brne .L_np_fast_ret          /* WaitVsync is actively draining RX: skip safely */
	push r28
	push r29
	ldi r28,lo8(net_rx_head)
	ldi r29,hi8(net_rx_head)
	ldd r19,Y+U_ERR
	tst r19
	breq .L_np_no_err
	cpi r18,NP_ROOM
	brlo .L_np_fault
	lds r19,arcade_menu
	sbrc r19,4                   /* local QUIT in progress -> silent */
	rjmp .L_np_fault
	ldi r19,0x08                 /* RX/framing error during match -> PEER LOST */
	sts arcade_menu,r19
	rjmp .L_np_fault
.L_np_no_err:
	lds r22,arcade_world_frame
	cpi r18,NP_START
	brlo .+2
	rjmp .L_np_ready
	/* --- Phases 1..5: PA7 entry + ENTERED timeout (120 frames = 2.0 s) --- */
	ldd r19,Y+U_TSTART
	mov r24,r22
	sub r24,r19
	cpi r24,120
	brsh .L_np_fault
	cpi r18,NP_ENTRY
	brne .+2
	rjmp .L_np_rx_chk
	cpi r18,NP_HIGH_ACK
	breq .L_np_high_ack
	cpi r18,NP_LOW_ACK
	breq .L_np_low_ack
	ldd r19,Y+U_TSINCE
	mov r24,r22
	sub r24,r19
	cpi r18,NP_PULSE
	breq .L_np_pulse
	/* NP_HIGH: require PA7 high continuously for 7 frames (~117 ms > 100 ms). */
	sbis IO_PINA,7
	rjmp .L_np_reset_since
	cpi r24,7
	brlo .L_np_pop
	ldi r18,NP_PULSE
	std Y+U_PHASE,r18
	cbi IO_PORTA,7
	sbi IO_DDRA,7
.L_np_reset_since:
	std Y+U_TSINCE,r22
.L_np_pop:
	pop r29
	pop r28
.L_np_fast_ret:
	ret
.L_np_fault:
	rcall .L_un_fault
	rjmp .L_np_pop
.L_np_pulse:
	cpi r24,3                    /* ~50 ms (dead-center of 20..100 ms) */
	brlo .L_np_pop
	cpi r24,6                    /* > 90 ms -> fault */
	brsh .L_np_fault
	ldi r18,NP_LOW_ACK
	std Y+U_PHASE,r18
	rcall .L_un_rel_pa7
	rjmp .L_np_pop
.L_np_low_ack:
	sbic IO_PINA,7
	rjmp .L_np_pop
	ldi r18,NP_HIGH_ACK
	std Y+U_PHASE,r18
	rjmp .L_np_pop
.L_np_high_ack:
	sbis IO_PINA,7
	rjmp .L_np_pop
	ldi r18,NP_ENTRY
	std Y+U_PHASE,r18
	ldi r24,0x18                 /* RXEN0|TXEN0 */
	sts MEM_UCSR0B,r24
	rcall .L_un_flow
	rjmp .L_np_pop

	/* --- Phases 6..9: 250ms retry check + fallback RX ring drain --- */
.L_np_ready:
	ldd r18,Y+U_TXLEN
	tst r18
	brne .L_np_rx
	ldd r19,Y+U_FLAGS
	sbrs r19,NF_PENDING
	rjmp .L_np_rx
	ldd r20,Y+U_TSINCE
	mov r24,r22
	sub r24,r20
	cpi r24,15                   /* 15 frames = 250 ms retry */
	brlo .L_np_rx
	ldd r24,Y+U_TXPOS
	dec r24
	std Y+U_TXPOS,r1
	std Y+U_TSINCE,r22
	std Y+U_TXLEN,r24            /* publish rewind last! */
.L_np_rx_chk:
.L_np_rx:
	rcall .L_un_drain_rx
	rjmp .L_np_pop

/* Internal: drain up to 16 bytes from net_rx_ring and refresh PA7 flow (Y = net_rx_head). */
.L_un_drain_rx:
	ldi r23,16
.L_np_rx_loop:
	ldd r18,Y+U_PHASE
	cpi r18,NP_ENTRY
	brlo .L_np_rx_done
	cpi r18,NP_ROOM
	brlo 1f
	cpi r18,NP_EXCH
	brne .L_np_rx_done
1:
	ldd r19,Y+U_TAIL
	ldd r20,Y+U_HEAD
	cp r19,r20
	breq .L_np_rx_done
	ldi r30,lo8(net_rx_ring)
	ldi r31,hi8(net_rx_ring)
	add r30,r19
	adc r31,r1
	ld r24,Z
	inc r19
	andi r19,15
	std Y+U_TAIL,r19
	push r23
	rcall .L_un_feed_byte
	pop r23
	dec r23
	brne .L_np_rx_loop
.L_np_rx_done:
	rjmp .L_un_flow

/* Internal: feed 1 raw byte (r24) into 0x7e/0x7d frame decoder & dispatch replies (Y = net_rx_head). */
.L_un_feed_byte:
	ldd r18,Y+U_FLAGS
	ldd r19,Y+U_RXCNT
	cpi r24,0x7e
	breq .L_ufb_end
	sbrs r18,NF_INFRAME
	ret
	sbrc r18,NF_BAD
	ret
	sbrs r18,NF_ESC
	rjmp 1f
	andi r18,~(1<<NF_ESC)
	cpi r24,0x5d
	breq 2f
	cpi r24,0x5e
	brne .L_ufb_bad
2:
	ldi r20,0x20
	eor r24,r20
	rjmp 3f
1:
	cpi r24,0x7d
	brne 3f
	ori r18,(1<<NF_ESC)
	rjmp .L_ufb_stf
3:
	rcall .L_un_rx_ptr           /* Z = rx_buf, r21 = max_len */
	cp r19,r21
	brsh .L_ufb_bad
	add r30,r19
	adc r31,r1
	st Z,r24
	inc r19
	std Y+U_RXCNT,r19
	rjmp .L_ufb_stf
.L_ufb_bad:
	ori r18,(1<<NF_BAD)
.L_ufb_stf:
	std Y+U_FLAGS,r18
	ret
.L_ufb_end:
	mov r20,r18
	andi r18,~((1<<NF_ESC)|(1<<NF_BAD))
	ori r18,(1<<NF_INFRAME)
	std Y+U_FLAGS,r18
	std Y+U_RXCNT,r1
	andi r20,7
	cpi r20,1                    /* must be INFRAME=1, ESC=0, BAD=0 */
	brne .L_ufb_ret
	cpi r19,2
	brlo .L_ufb_ret
	rcall .L_un_rx_ptr
	movw r26,r30
	push r19
	rcall .L_un_crc_span
	pop r19
	tst r24
	brne .L_ufb_ret              /* bad CRC: ignore */
	dec r19                      /* payload len excluding CRC */
	rcall .L_un_rx_ptr
	ld r20,Z
	/* --- 0x80: ENTERED --- */
	cpi r20,0x80
	brne .L_ufb_not_ent
	ldd r24,Y+U_PHASE
	cpi r24,NP_ENTRY
	brne .L_ufb_fault
	cpi r19,11
	brne .L_ufb_fault
	/* Verify Z[1..4] == 'U','N',4,2 using compact 4-byte table loop. */
	movw r26,r30
	adiw r26,1
	ldi r30,lo8(.L_un_enter_hdr)
	ldi r31,hi8(.L_un_enter_hdr)
	ldi r21,4
4:
	ld r24,X+
	lpm r25,Z+
	cp r24,r25
	brne .L_ufb_fault
	dec r21
	brne 4b
	rcall .L_un_rx_ptr
	ldd r24,Z+5
	andi r24,0xe5
	cpi r24,0xe5
	brne .L_ufb_fault
	ldd r24,Z+9
	subi r24,1
	cpi r24,54
	brsh .L_ufb_fault
	subi r24,lo8(-2)
	ldd r25,Z+8
	cp r25,r24
	brne .L_ufb_fault
	cpi r25,8                    /* require tail <= 7 */
	brsh .L_ufb_fault
	ldd r24,Z+10
	cpi r24,40
	brlo .L_ufb_fault
	rjmp .L_un_send_start
.L_ufb_fault:
	rjmp .L_un_fault
.L_ufb_ret:
	ret
.L_ufb_not_ent:
	/* --- 0x85: CANCEL reply --- */
	cpi r20,0x85
	brne .L_ufb_not_can
	ldd r24,Y+U_FLAGS
	sbrs r24,NF_CANCEL
	ret
	cpi r19,2
	brne .L_ufb_ret
	ldd r25,Z+1
	cpi r25,1
	brne .L_ufb_ret
	andi r24,~(1<<NF_CANCEL)
	ori r24,(1<<NF_REUSE)
	std Y+U_FLAGS,r24
	std Y+U_TAG,r1
	ret
.L_ufb_not_can:
	/* --- 0xb1: REPLY --- */
	cpi r20,0xb1
	brne .L_ufb_ret
	cpi r19,3
	brlo .L_ufb_ret
	ldd r24,Y+U_FLAGS
	sbrs r24,NF_PENDING
	ret
	ldd r25,Y+U_TAG
	ldd r20,Z+1
	cp r25,r20
	brne .L_ufb_ret
	andi r24,~(1<<NF_PENDING)
	std Y+U_FLAGS,r24
	ldd r20,Z+2
	andi r20,0xb0                /* UM_OK | UM_REPAIR | UM_ERROR */
	cpi r20,0x80
	breq .L_ufb_ok
	/* Record remote peer quit (UE_ENDED=9) vs disconnect/error during active match. */
	ldd r25,Y+U_PHASE
	cpi r25,NP_ROOM
	brlo .L_ufb_fault
	lds r25,arcade_menu
	sbrc r25,4                   /* local QUIT in progress -> complete cleanly */
	rjmp .L_ufb_local_quit_done
	ldi r24,0x08                 /* PEER LOST */
	cpi r19,4
	brlo 6f
	ldd r21,Z+3
	cpi r21,9                    /* UE_ENDED => remote player selected QUIT */
	brne 6f
	ldi r24,0x04                 /* PEER QUIT */
6:
	sts arcade_menu,r24
	rjmp .L_ufb_fault
.L_ufb_local_quit_done:
	ldi r24,NP_STOP
	std Y+U_PHASE,r24
	ret
.L_ufb_ok:
	ldd r25,Y+U_PHASE
	cpi r25,NP_START
	brne .L_ufb_chk_exch
	/* Validate START ready reply: len==10, local in {1,2}, all==3, width==1. */
	cpi r19,10
	brne .L_ufb_fault2
	ldd r20,Z+3
	cpi r20,1
	breq 5f
	cpi r20,2
	brne .L_ufb_fault2
	ori r24,(1<<NF_LOCALP2)
	std Y+U_FLAGS,r24
5:
	ldd r20,Z+4
	cpi r20,3
	brne .L_ufb_fault2
	ldd r20,Z+5
	cpi r20,1
	brne .L_ufb_fault2
	ldi r24,NP_ROOM
	std Y+U_PHASE,r24
	ret
.L_ufb_chk_exch:
	cpi r25,NP_EXCH
	brne .L_ufb_fault2
	cpi r19,3                    /* graceful UE_END reply (len==3) when local QUIT active */
	brne 7f
	lds r20,arcade_menu
	sbrc r20,4
	rjmp .L_ufb_local_quit_done
7:
	cpi r19,5                    /* 3 header + 2 seat pad bytes */
	brne .L_ufb_fault2
	ldi r24,NP_RUN
	std Y+U_PHASE,r24
	ret
.L_ufb_fault2:
	rjmp .L_un_fault
	.size NetPoll,.-NetPoll

/* Public: NetExchangeLocal — pack local P1 pad (A|B -> bit 0, D-pad bits 4..7)
 * and submit deferred UM_EXCHANGE if idle (or neutral 0x00 while in-game menu open,
 * or graceful UE_END op=23 when local QUIT confirmed). Returns r24=1 queued, 0 busy. */
.global NetExchangeLocal
	.type NetExchangeLocal,@function
NetExchangeLocal:
	push r28
	push r29
	ldi r28,lo8(net_rx_head)
	ldi r29,hi8(net_rx_head)
	ldd r18,Y+U_PHASE
	subi r18,NP_ROOM
	cpi r18,2
	brsh 2f
	ldd r19,Y+U_TXLEN
	ldd r20,Y+U_FLAGS
	sbrc r20,NF_PENDING
	rjmp 2f
	tst r19
	brne 2f
	andi r20,~(1<<NF_TXSETUP)
	std Y+U_FLAGS,r20
	ldi r26,lo8(net_req)
	ldi r27,hi8(net_req)
	lds r21,arcade_menu
	sbrs r21,4                   /* local QUIT -> send UE_END (op=23, 0 args) to notify peer! */
	rjmp 1f
	ldi r18,23                   /* UE_END */
	std Y+U_REQ+2,r18
	clr r19
	rjmp 4f
1:
	clr r24
	sbrc r21,0                   /* in-game menu open -> send neutral 0x00 pad */
	rjmp 5f
	call ReadJoypad
	sbrc r25,0                   /* merge BTN_A (0x100) into BTN_B (0x01) */
	ori r24,1
	andi r24,0xf1                /* keep UP/DOWN/LEFT/RIGHT + PUMP */
5:
	ldi r18,3                    /* UM_EXCHANGE */
	std Y+U_REQ+2,r18
	std Y+U_REQ+3,r24
	ldi r19,1
4:
	rcall .L_un_send_req
	ldi r24,NP_EXCH
	std Y+U_PHASE,r24
	ldi r24,1
	rjmp 3f
2:
	clr r24
3:
	pop r29
	pop r28
	ret
	.size NetExchangeLocal,.-NetExchangeLocal
