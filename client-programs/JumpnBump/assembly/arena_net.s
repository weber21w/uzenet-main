/* Native arena transport, compiled from JnbUzeNet.c with AVR GCC 7.3.0.
 * Maintained production assembly; no LTO or runtime C frontend. */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
	.section	.text.net_load,"ax",@progbits
	.type	net_load, @function
net_load:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r18,lo8(-121)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r22,0
	ldi r23,lo8(-48)
	ldi r24,0
	call SpiRamReadInto
/* epilogue start */
	ret
	.size	net_load, .-net_load
	.section	.text.net_save,"ax",@progbits
	.type	net_save, @function
net_save:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r18,lo8(-121)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r22,0
	ldi r23,lo8(-48)
	ldi r24,0
	call SpiRamWriteFrom
/* epilogue start */
	ret
	.size	net_save, .-net_save
	.section	.bss.run,"aw",@nobits
	.type	run, @object
	.size	run, 1
run:
	.zero	1
	.section	.bss.changed,"aw",@nobits
	.type	changed, @object
	.size	changed, 1
changed:
	.zero	1
	.section	.bss.last_menu_pad,"aw",@nobits
	.type	last_menu_pad, @object
	.size	last_menu_pad, 1
last_menu_pad:
	.zero	1
	.section	.bss.fast_ubrr,"aw",@nobits
	.type	fast_ubrr, @object
	.size	fast_ubrr, 1
fast_ubrr:
	.zero	1
	.section	.bss.capture_pending,"aw",@nobits
	.type	capture_pending, @object
	.size	capture_pending, 1
capture_pending:
	.zero	1
	.section	.bss.input_epoch,"aw",@nobits
	.type	input_epoch, @object
	.size	input_epoch, 2
input_epoch:
	.zero	2
.global	jnb_net_tx_frames
	.section	.bss.arena_counters,"aw",@nobits
	.type	jnb_net_tx_frames, @object
	.size	jnb_net_tx_frames, 2
jnb_net_tx_frames:
	.zero	2
.global	jnb_net_rx_updates
	.type	jnb_net_rx_updates, @object
	.size	jnb_net_rx_updates, 8
jnb_net_rx_updates:
	.zero	8
	.comm	jnb_un_active,1,1
.global	jnb_un_seed
	.section	.data.jnb_un_seed,"aw",@progbits
	.type	jnb_un_seed, @object
	.size	jnb_un_seed, 1
jnb_un_seed:
	.byte	1
	.comm	jnb_un_network_mask,1,1
	.comm	jnb_un_local_mask,1,1
	.comm	jnb_un_stage,1,1
.global	jnb_un_error
	.section	.bss.arena_counters
	.type	jnb_un_error, @object
	.size	jnb_un_error, 1
jnb_un_error:
	.zero	1
	.section	.text.JnbNetTime,"ax",@progbits
.global	JnbNetTime
	.type	JnbNetTime, @function
JnbNetTime:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	in r28,__SREG__
/* #APP */
 ;  50 "/home/datastream/toolchains/avr-gcc-7.3/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	call GetVsyncCounter
	out __SREG__,r28
	ldi r18,lo8(17)
	movw r20,r24
	mul r18,r20
	movw r24,r0
	mul r18,r21
	add r25,r0
	clr __zero_reg__
/* epilogue start */
	pop r28
	ret
	.size	JnbNetTime, .-JnbNetTime
	.section	.text.JnbNetRead,"ax",@progbits
.global	JnbNetRead
	.type	JnbNetRead, @function
JnbNetRead:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call UartReadChar
/* epilogue start */
	ret
	.size	JnbNetRead, .-JnbNetRead
	.section	.text.JnbNetFree,"ax",@progbits
.global	JnbNetFree
	.type	JnbNetFree, @function
JnbNetFree:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call UartUnreadCount
	ldi r25,lo8(63)
	sub r25,r24
	mov r24,r25
/* epilogue start */
	ret
	.size	JnbNetFree, .-JnbNetFree
	.section	.text.JnbNetSetBaud,"ax",@progbits
.global	JnbNetSetBaud
	.type	JnbNetSetBaud, @function
JnbNetSetBaud:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24
	sbi 0xb,1
	sbi 0xa,1
	sts 193,__zero_reg__
	call InitUartRxBuffer
	call InitUartTxBuffer
	sbi 0xb,3
	cbi 0xa,3
	ldi r24,lo8(2)
	sts 192,r24
	ldi r24,lo8(1)
	cpse r28,__zero_reg__
	ldi r24,0
.L7:
	sts 197,r24
	ldi r24,lo8(116)
	cpse r28,__zero_reg__
	mov r24,r28
.L8:
	sts 196,r24
	ldi r24,lo8(6)
	sts 194,r24
	tst r28
	breq .L6
	ldi r24,lo8(24)
	sts 193,r24
.L6:
/* epilogue start */
	pop r28
	ret
	.size	JnbNetSetBaud, .-JnbNetSetBaud
	.section	.text.JnbNetBegin,"ax",@progbits
.global	JnbNetBegin
	.type	JnbNetBegin, @function
JnbNetBegin:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,0
	rcall JnbNetSetBaud
/* epilogue start */
	ret
	.size	JnbNetBegin, .-JnbNetBegin
	.section	.progmem.data.jnbStartCfg,"a",@progbits
	.type	jnbStartCfg, @object
	.size	jnbStartCfg, 21
jnbStartCfg:
	.byte	74
	.byte	78
	.byte	66
	.byte	66
	.byte	79
	.byte	84
	.byte	48
	.byte	49
	.byte	76
	.byte	0
	.byte	0
	.byte	0
	.byte	74
	.byte	66
	.byte	2
	.byte	0
	.byte	1
	.byte	4
	.byte	33
	.byte	0
	.byte	0
	.section	.progmem.data.jnbZeroStats,"a",@progbits
	.type	jnbZeroStats, @object
	.size	jnbZeroStats, 12
jnbZeroStats:
	.ascii	"000 KPH00000"
	.section	.progmem.data.jnbBaud,"a",@progbits
	.type	jnbBaud, @object
	.size	jnbBaud, 13
jnbBaud:
	.byte	9
	.byte	-100
	.byte	70
	.byte	2
	.byte	0
	.byte	12
	.byte	72
	.byte	9
	.byte	0
	.byte	-62
	.byte	1
	.byte	0
	.byte	53
	.section	.text.flow_free,"ax",@progbits
	.type	flow_free, @function
flow_free:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	rcall JnbNetFree
	mov r22,r24
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_flow
/* epilogue start */
	ret
	.size	flow_free, .-flow_free
	.section	.text.poll_tx,"ax",@progbits
	.type	poll_tx, @function
poll_tx:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r20,lo8(32)
	movw r22,r24
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_poll
/* epilogue start */
	ret
	.size	poll_tx, .-poll_tx
	.section	.text.fail_at,"ax",@progbits
	.type	fail_at, @function
fail_at:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts jnb_un_error,r24
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_flow
	ldi r24,lo8(4)
	sts jnb_un_stage,r24
	ldi r24,lo8(2)
	sts rcproam_vm_ram_tiles+131,r24
/* epilogue start */
	ret
	.size	fail_at, .-fail_at
	.section	.text.leave_loaded,"ax",@progbits
	.type	leave_loaded, @function
leave_loaded:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts rcproam_vm_ram_tiles+131,__zero_reg__
	lds r24,rcproam_vm_ram_tiles+128
	cpi r24,lo8(4)
	brne .L22
	lds r24,jnb_un_error
	cpi r24,lo8(1)
	brne .L23
.L22:
	ldi r24,lo8(7)
	sts rcproam_vm_ram_tiles+34,r24
.L23:
	rcall net_save
	call JnbUzeNet_Leave
	lds r24,um_session_reusable
	cpse r24,__zero_reg__
	rjmp .L25
	sts fast_ubrr,__zero_reg__
	ldi r24,lo8(5)
.L24:
	ldi r22,0
	call JnbAudioCoproc
	sts jnb_un_active,__zero_reg__
	sts run,__zero_reg__
/* epilogue start */
	ret
.L25:
	ldi r24,lo8(4)
	rjmp .L24
	.size	leave_loaded, .-leave_loaded
	.section	.text.start_entry,"ax",@progbits
	.type	start_entry, @function
start_entry:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r18,lo8(2)
	ldi r20,lo8(13)
	movw r22,r24
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_start
/* epilogue start */
	ret
	.size	start_entry, .-start_entry
	.section	.text.clear_common,"ax",@progbits
	.type	clear_common, @function
clear_common:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts jnb_un_local_mask,__zero_reg__
	sts jnb_un_network_mask,__zero_reg__
	sts capture_pending,__zero_reg__
	sts changed,__zero_reg__
	sts run,__zero_reg__
	sts jnb_un_error,__zero_reg__
/* epilogue start */
	ret
	.size	clear_common, .-clear_common
	.section	.text.JnbUzeNet_Title,"ax",@progbits
.global	JnbUzeNet_Title
	.type	JnbUzeNet_Title, @function
JnbUzeNet_Title:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts jnb_un_active,__zero_reg__
	ldi r24,lo8(5)
	sts jnb_un_stage,r24
	sts last_menu_pad,__zero_reg__
	call JnbInitGame
	sts jnb_chat_stamp,__zero_reg__
	sts jnb_chat_flags,__zero_reg__
	sts jnb_ui_row,__zero_reg__
	sts jnb_ui_owner,__zero_reg__
	sts jnb_ui_menu,__zero_reg__
	rcall clear_common
/* epilogue start */
	ret
	.size	JnbUzeNet_Title, .-JnbUzeNet_Title
	.section	.text.stats_write,"ax",@progbits
	.type	stats_write, @function
stats_write:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r20,r22
	ldi r25,lo8(12)
	mul r24,r25
	movw r22,r0
	clr __zero_reg__
	subi r22,60
	sbci r23,47
	ldi r18,lo8(12)
	ldi r19,0
	ldi r24,0
	call SpiRamWriteFrom
/* epilogue start */
	ret
	.size	stats_write, .-stats_write
	.section	.text.JnbUzeNet_Init,"ax",@progbits
.global	JnbUzeNet_Init
	.type	JnbUzeNet_Init, @function
JnbUzeNet_Init:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	lds r28,um_session_reusable
	tst r28
	breq .L34
	lds r28,fast_ubrr
	sts um_session_reusable,__zero_reg__
	ldi r24,lo8(3)
	cpse r28,__zero_reg__
	rjmp .L31
.L34:
	ldi r24,lo8(2)
.L31:
	ldi r22,0
	call JnbAudioCoproc
	ldi r20,lo8(-121)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call memset
	ldi r24,lo8(1)
	sts jnb_un_active,r24
	sts jnb_un_stage,__zero_reg__
	rcall clear_common
	mov r24,r28
	rcall JnbNetSetBaud
	rcall JnbNetTime
	rcall start_entry
	tst r28
	breq .L32
	ldi r24,lo8(6)
	sts rcproam_vm_ram_tiles+34,r24
	ldi r24,lo8(4)
	sts rcproam_vm_ram_tiles+128,r24
.L32:
	ldi r20,lo8(12)
	ldi r21,0
	ldi r22,lo8(jnbZeroStats)
	ldi r23,hi8(jnbZeroStats)
	ldi r24,lo8(rcproam_vm_ram_tiles+42)
	ldi r25,hi8(rcproam_vm_ram_tiles+42)
	call memcpy_P
	ldi r28,0
.L33:
	ldi r22,lo8(rcproam_vm_ram_tiles+42)
	ldi r23,hi8(rcproam_vm_ram_tiles+42)
	mov r24,r28
	rcall stats_write
	subi r28,lo8(-(1))
	cpi r28,lo8(4)
	brne .L33
	sts jnb_net_tx_frames+1,__zero_reg__
	sts jnb_net_tx_frames,__zero_reg__
	ldi r20,lo8(8)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(jnb_net_rx_updates)
	ldi r25,hi8(jnb_net_rx_updates)
	call memset
	rcall net_save
/* epilogue start */
	pop r28
	ret
	.size	JnbUzeNet_Init, .-JnbUzeNet_Init
	.section	.text.request,"ax",@progbits
	.type	request, @function
request:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24
	mov r20,r22
	sts rcproam_vm_ram_tiles+44,r24
	ldi r22,lo8(rcproam_vm_ram_tiles+42)
	ldi r23,hi8(rcproam_vm_ram_tiles+42)
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_request
	tst r24
	breq .L40
	sts rcproam_vm_ram_tiles+121,r28
	rcall JnbNetTime
	sts rcproam_vm_ram_tiles+32+1,r25
	sts rcproam_vm_ram_tiles+32,r24
	sts rcproam_vm_ram_tiles+112+1,r25
	sts rcproam_vm_ram_tiles+112,r24
.L40:
/* epilogue start */
	pop r28
	ret
	.size	request, .-request
	.section	.text.roster_p,"ax",@progbits
	.type	roster_p, @function
roster_p:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r28,r24
	mov r16,r22
	mov r17,r20
	ldi r24,lo8(-1)
	add r24,r22
	cpi r24,lo8(15)
	brsh .L46
	cpi r20,lo8(3)
	brlo .L47
.L46:
	ldi r24,lo8(2)
	rcall fail_at
.L45:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
.L47:
	ldd r24,Y+2
	ldd r25,Y+3
	cp r24,r18
	cpc r25,r19
	breq .L49
	std Y+3,r19
	std Y+2,r18
	std Y+22,__zero_reg__
	std Y+14,__zero_reg__
	ldi r20,lo8(8)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles+104)
	ldi r25,hi8(rcproam_vm_ram_tiles+104)
	call memset
	std Y+6,__zero_reg__
.L49:
	sts jnb_un_network_mask,r16
	std Y+10,r17
	cpi r17,lo8(2)
	brne .L50
	ldi r24,lo8(1)
	std Y+12,r24
	ldi r24,lo8(3)
.L56:
	sts jnb_un_stage,r24
	rjmp .L45
.L50:
	cpi r17,lo8(1)
	breq .L51
	ldd r24,Y+12
	tst r24
	breq .L52
.L51:
	ldi r24,lo8(2)
	rjmp .L56
.L52:
	ldi r24,lo8(1)
	rjmp .L56
	.size	roster_p, .-roster_p
	.section	.text.stream_frame_p,"ax",@progbits
	.type	stream_frame_p, @function
stream_frame_p:
	ldi r27,0
	ldi r26,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 9) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 9 */
.L__stack_usage = 9
	movw r28,r24
	mov r17,r22
	lds r18,rcproam_vm_ram_tiles+1
	lds r19,rcproam_vm_ram_tiles+1+1
	cpi r22,lo8(14)
	brne .L58
	lds r24,rcproam_vm_ram_tiles+3
	cpi r24,lo8(-1)
	brne .L58
	lds r20,rcproam_vm_ram_tiles+6
	lds r22,rcproam_vm_ram_tiles+4
	movw r24,r28
	rcall roster_p
	lds r24,rcproam_vm_ram_tiles+5
	std Y+11,r24
.L57:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(9)
	jmp __epilogue_restores__ + ((18 - 9) * 2)
.L58:
	ldd r24,Y+6
	tst r24
	breq .L57
	ldd r24,Y+2
	ldd r25,Y+3
	cp r24,r18
	cpc r25,r19
	brne .L57
	cpi r17,lo8(17)
	brne .L62
	lds r24,rcproam_vm_ram_tiles+3
	cpi r24,lo8(-2)
	brne .L62
	lds r24,rcproam_vm_ram_tiles+4
	cpi r24,lo8(4)
	brlo .L63
.L66:
	ldi r24,lo8(2)
	rcall fail_at
	rjmp .L57
.L63:
	ldi r22,lo8(rcproam_vm_ram_tiles+5)
	ldi r23,hi8(rcproam_vm_ram_tiles+5)
	rcall stats_write
	rjmp .L57
.L62:
	ldi r24,lo8(-3)
	add r24,r17
	cpi r24,lo8(2)
	brlo .L64
	cpi r17,lo8(14)
	breq .L74
	cpi r17,lo8(25)
	brne .L66
.L74:
	ldi r16,lo8(3)
	clr r12
	inc r12
	mov r13,__zero_reg__
	rjmp .L71
.L64:
	cpi r17,lo8(4)
	brne .L74
	std Y+6,__zero_reg__
	rcall JnbNetTime
	subi r24,-6
	sbc r25,__zero_reg__
	std Y+5,r25
	std Y+4,r24
	lds r24,rcproam_vm_ram_tiles+3
	cpi r24,lo8(3)
	breq .L57
	rjmp .L66
.L72:
	mov r24,r16
	ldi r25,0
	movw r18,r24
	subi r18,lo8(-(rcproam_vm_ram_tiles))
	sbci r19,hi8(-(rcproam_vm_ram_tiles))
	movw r14,r18
	movw r30,r18
	ld r11,Z
	ldi r31,lo8(3)
	cp r31,r11
	brlo .L66
	mov r24,r11
	lsl r24
	lsl r24
	lsl r24
	ldi r25,0
	movw r22,r18
	subi r24,lo8(-(rcproam_vm_ram_tiles+72))
	sbci r25,hi8(-(rcproam_vm_ram_tiles+72))
	call JnbStreamUnpack
	tst r24
	breq .L66
	ldd r24,Y+2
	sts rcproam_vm_ram_tiles+68,r24
	ldd r24,Y+3
	sts rcproam_vm_ram_tiles+69,r24
	movw r30,r14
	ldd r24,Z+10
	sts rcproam_vm_ram_tiles+70,r24
	ldd r24,Z+5
	swap r24
	andi r24,lo8(15)
	sts rcproam_vm_ram_tiles+71,r24
	mov r14,r11
	mov r15,__zero_reg__
	movw r18,r12
	mov r0,r11
	rjmp 2f
	1:
	lsl r18
	2:
	dec r0
	brpl 1b
	lds r20,rcproam_vm_ram_tiles+114
	lds r21,rcproam_vm_ram_tiles+114+1
	ldi r22,lo8(rcproam_vm_ram_tiles+68)
	ldi r23,hi8(rcproam_vm_ram_tiles+68)
	ldi r24,lo8(player)
	ldi r25,hi8(player)
	call JnbApplyWorld
	ldi r25,lo8(-2)
	add r25,r24
	cpi r25,lo8(2)
	brsh .L69
	ldi r24,lo8(2)
	rcall fail_at
.L70:
	movw r30,r14
	lsl r30
	rol r31
	subi r30,lo8(-(jnb_net_rx_updates))
	sbci r31,hi8(-(jnb_net_rx_updates))
	ld r24,Z
	ldd r25,Z+1
	adiw r24,1
	std Z+1,r25
	st Z,r24
	subi r16,lo8(-(11))
.L71:
	cp r16,r17
	brsh .+2
	rjmp .L72
	rjmp .L57
.L69:
	cpi r24,lo8(1)
	brne .L70
	sts rcproam_vm_ram_tiles+126,r24
	sts rcproam_vm_ram_tiles+134,r24
	rjmp .L70
	.size	stream_frame_p, .-stream_frame_p
	.section	.text.accept_p,"ax",@progbits
	.type	accept_p, @function
accept_p:
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	movw r28,r24
	ldd r25,Y+16
	lds r24,rcproam_vm_ram_tiles
	mov r18,r25
	andi r18,lo8(-3)
	cpi r18,lo8(1)
	brne .L79
	cpi r24,lo8(-119)
	brne .L80
	cpi r22,lo8(6)
	brne .L78
	lds r24,rcproam_vm_ram_tiles+5
	cpi r24,lo8(13)
	brsh .L78
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_flow
	ldi r24,lo8(2)
	ldi r25,0
	call WaitVsync
	ldd r24,Y+16
	cpi r24,lo8(1)
	brne .L110
	ldi r24,lo8(23)
.L84:
	sts fast_ubrr,r24
	rcall JnbNetSetBaud
	ldi r24,lo8(4)
	std Y+16,r24
	std Y+20,__zero_reg__
	ldi r22,0
	ldi r24,lo8(3)
	call JnbAudioCoproc
	rcall JnbNetTime
	subi r24,100
	sbc r25,__zero_reg__
	std Y+5,r25
	std Y+4,r24
.L78:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	ret
.L110:
	ldi r24,lo8(30)
	rjmp .L84
.L80:
	cpi r24,lo8(127)
	brne .L78
	lds r24,rcproam_vm_ram_tiles+1
	cpi r24,lo8(9)
	brne .L85
	cpi r25,lo8(1)
	brne .L85
	ldi r24,lo8(2)
	std Y+16,r24
	rjmp .L78
.L85:
	ldi r24,lo8(1)
.L135:
	rcall fail_at
	rjmp .L78
.L79:
	cpi r24,lo8(-78)
	brne .L86
	movw r24,r28
	rcall stream_frame_p
	rjmp .L78
.L86:
	cpi r22,lo8(3)
	brlo .L88
	cpi r24,lo8(-79)
	breq .L133
.L88:
	ldi r24,lo8(2)
	rjmp .L135
.L133:
	ldd r24,Y+9
	lds r25,rcproam_vm_ram_tiles+2
	mov r18,r25
	andi r18,lo8(48)
	std Y+9,__zero_reg__
	tst r18
	breq .L91
	std Y+17,__zero_reg__
	cpi r24,lo8(43)
	brne .L92
	ldd r24,Y+19
	cpi r24,lo8(1)
	breq .L93
	std Y+19,__zero_reg__
	ldi r24,lo8(1)
	std Y+18,r24
	rjmp .L78
.L92:
	ldd r24,Y+18
	cpse r24,__zero_reg__
	rjmp .L93
	ldi r24,lo8(1)
	std Y+19,r24
	rjmp .L78
.L93:
	ldi r24,lo8(3)
	rjmp .L135
.L91:
	sbrs r25,7
	rjmp .L78
	cpi r24,lo8(43)
	breq .+2
	rjmp .L94
	cpi r22,lo8(7)
	brsh .L95
.L98:
	ldd r24,Y+19
	cpi r24,lo8(1)
	breq .+2
	rjmp .L134
	ldi r24,lo8(3)
	rcall fail_at
.L104:
	ldd r20,Y+17
	tst r20
	breq .L105
	lds r17,rcproam_vm+2
	ldi r24,lo8(1)
	sts rcproam_vm+2,r24
	ori r20,lo8(-128)
	ldi r22,lo8(rcproam_vm_ram_tiles+68)
	ldi r23,hi8(rcproam_vm_ram_tiles+68)
	ldi r24,0
	ldi r25,lo8(1)
	call jnb_text_row_n
	sts rcproam_vm+2,r17
	lds r24,jnb_un_stage
	ldi r25,lo8(16)
	mul r24,r25
	movw r18,r0
	clr __zero_reg__
	lds r24,jnb_un_network_mask
	or r24,r18
	sts hud_net_cache,r24
.L105:
	std Y+17,__zero_reg__
	rjmp .L78
.L95:
	lds r30,rcproam_vm_ram_tiles+6
	ldd r24,Y+17
	cpse r30,r24
	rjmp .L98
	lds r25,rcproam_vm_ram_tiles+5
	cpi r25,lo8(29)
	brlo .L99
	ldi r25,lo8(28)
.L99:
	ldi r18,lo8(-7)
	add r18,r22
	ldi r31,0
	subi r30,lo8(-(rcproam_vm_ram_tiles+68))
	sbci r31,hi8(-(rcproam_vm_ram_tiles+68))
	ldi r26,lo8(rcproam_vm_ram_tiles+7)
	ldi r27,hi8(rcproam_vm_ram_tiles+7)
.L100:
	subi r18,1
	brcs .L102
	ldd r24,Y+17
	cp r24,r25
	brsh .L98
	ld r24,X+
	cpi r24,lo8(10)
	breq .L111
	ldi r19,lo8(-97)
	add r19,r24
	cpi r19,lo8(26)
	brsh .L101
	subi r24,lo8(-(-32))
.L101:
	st Z+,r24
	ldd r24,Y+17
	subi r24,lo8(-(1))
	std Y+17,r24
	rjmp .L100
.L111:
	ldi r24,lo8(32)
	rjmp .L101
.L102:
	cpi r22,lo8(7)
	brne .+2
	rjmp .L98
	ldd r24,Y+17
	cp r24,r25
	brsh .+2
	rjmp .L78
	rjmp .L98
.L134:
	std Y+19,__zero_reg__
	rjmp .L104
.L94:
	ldi r25,lo8(-1)
	add r25,r24
	cpi r25,lo8(2)
	brsh .L106
	cpi r22,lo8(10)
	breq .+2
	rjmp .L88
	lds r24,rcproam_vm_ram_tiles+3
	tst r24
	brne .+2
	rjmp .L88
	ldi r25,lo8(-1)
	add r25,r24
	and r25,r24
	breq .+2
	rjmp .L88
	lds r25,rcproam_vm_ram_tiles+4
	and r25,r24
	brne .+2
	rjmp .L88
	lds r25,rcproam_vm_ram_tiles+5
	cpi r25,lo8(1)
	breq .+2
	rjmp .L88
	sts jnb_un_local_mask,r24
	lds r24,rcproam_vm_ram_tiles+6
	sts jnb_un_seed,r24
	rcall JnbNetTime
	subi r24,-6
	sbc r25,__zero_reg__
	std Y+5,r25
	std Y+4,r24
	ldi r19,0
	ldi r18,0
	ldi r20,0
	lds r22,rcproam_vm_ram_tiles+4
	movw r24,r28
	rcall roster_p
	rjmp .L78
.L106:
	cpi r24,lo8(24)
	brne .L107
	cpi r22,lo8(9)
	breq .+2
	rjmp .L88
	lds r24,rcproam_vm_ram_tiles+4
	cpi r24,lo8(16)
	brlo .+2
	rjmp .L88
	lds r22,rcproam_vm_ram_tiles+3
	and r24,r22
	breq .+2
	rjmp .L88
	lds r18,rcproam_vm_ram_tiles+7
	lds r19,rcproam_vm_ram_tiles+7+1
	lds r20,rcproam_vm_ram_tiles+5
	movw r24,r28
	rcall roster_p
	lds r24,rcproam_vm_ram_tiles+4
	std Y+11,r24
	rjmp .L78
.L107:
	cpi r24,lo8(38)
	brne .L108
	lds r24,rcproam_vm_ram_tiles+45
	std Y+6,r24
	rjmp .L78
.L108:
	subi r24,lo8(-(-6))
	cpi r24,lo8(2)
	brlo .+2
	rjmp .L88
	cpi r22,lo8(3)
	brne .+2
	rjmp .L78
	cpi r22,lo8(9)
	brsh .+2
	rjmp .L88
	lds r24,rcproam_vm_ram_tiles+4
	lds r25,jnb_un_local_mask
	and r24,r25
	brne .+2
	rjmp .L88
	lds r24,rcproam_vm_ram_tiles+5
	cpse r24,__zero_reg__
	rjmp .L109
	mov r24,r22
	call JnbChatReceive
	rjmp .L78
.L109:
	lds r24,jnb_chat_flags
	ori r24,lo8(64)
	sts jnb_chat_flags,r24
	rjmp .L78
	.size	accept_p, .-accept_p
	.section	.text.service_p,"ax",@progbits
	.type	service_p, @function
service_p:
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	lds r18,jnb_un_stage
	cpi r18,lo8(4)
	breq .L136
	movw r28,r24
	rcall JnbNetTime
	movw r16,r24
	rcall flow_free
	movw r24,r16
	rcall poll_tx
	lds r24,rcproam_vm_ram_tiles+34
	cpi r24,lo8(7)
	brne .L139
	ldd r24,Y+16
	cpse r24,__zero_reg__
	rjmp .L140
	ldd r24,Y+8
	cpi r24,lo8(3)
	brne .L140
	ldd r24,Y+20
	cpi r24,lo8(5)
	brsh .L140
	subi r24,lo8(-(1))
	std Y+20,r24
	ldi r24,0
	rcall JnbNetSetBaud
	movw r24,r16
	rcall start_entry
.L136:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(5)
	jmp __epilogue_restores__ + ((18 - 5) * 2)
.L140:
	ldi r24,lo8(1)
	rcall fail_at
	rjmp .L136
.L139:
	lds r24,rcproam_vm_ram_tiles+34
	std Y+8,r24
	lds r24,rcproam_vm_ram_tiles+34
	cpi r24,lo8(5)
	brlo .L141
	ldi r24,lo8(24)
	sts 193,r24
.L141:
	ldi r19,lo8(64)
	mov r15,r19
.L142:
	dec r15
	ldi r18,lo8(-1)
	cp r15,r18
	breq .L153
	call UartReadChar
	sbrs r25,7
	rjmp .L143
.L153:
	rcall flow_free
	lds r24,rcproam_vm_ram_tiles+39
	cpse r24,__zero_reg__
	rjmp .L144
	lds r24,rcproam_vm_ram_tiles+40
	cpse r24,__zero_reg__
	rjmp .L136
	lds r24,rcproam_vm_ram_tiles+34
	cpi r24,lo8(6)
	brne .L136
	ldd r24,Y+19
	andi r24,lo8(-3)
	cpi r24,lo8(1)
	breq .+2
	rjmp .L154
	ldi r24,lo8(28)
	sts rcproam_vm_ram_tiles+45,r24
	ldi r24,lo8(2)
	sts rcproam_vm_ram_tiles+46,r24
	sts rcproam_vm_ram_tiles+47,__zero_reg__
	ldd r24,Y+17
	sts rcproam_vm_ram_tiles+48,r24
	ldi r22,lo8(4)
	ldi r24,lo8(43)
.L186:
	rcall request
	rjmp .L136
.L143:
	lds r19,jnb_music_available
	tst r19
	breq .L146
	lds r19,jnb_audio_decode_state
	cpse r19,__zero_reg__
	rjmp .L147
	cpi r24,lo8(-90)
	brne .L146
	lds r18,rcproam_vm_ram_tiles+26
	cpse r18,__zero_reg__
	rjmp .L146
	lds r18,rcproam_vm_ram_tiles+27
	sbrc r18,1
	rjmp .L146
.L147:
	mov r22,r24
	ldi r24,lo8(1)
	call JnbAudioCoproc
.L148:
	mov r24,r15
	andi r24,lo8(7)
	breq .+2
	rjmp .L142
	rcall flow_free
	rjmp .L142
.L146:
	mov r22,r24
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_byte
	tst r24
	breq .L149
	mov r22,r24
	movw r24,r28
	rcall accept_p
.L149:
	lds r24,jnb_un_stage
	cpi r24,lo8(4)
	brne .L148
	rjmp .L136
.L144:
	ld r24,Y
	ldd r25,Y+1
	movw r18,r16
	sub r18,r24
	sbc r19,r25
	movw r24,r18
	cpi r24,-119
	sbci r25,19
	brlo .+2
	rjmp .L140
	lds r24,rcproam_vm_ram_tiles+32
	lds r25,rcproam_vm_ram_tiles+32+1
	movw r18,r16
	sub r18,r24
	sbc r19,r25
	cpi r18,-6
	cpc r19,__zero_reg__
	brsh .+2
	rjmp .L136
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_retry
	tst r24
	brne .+2
	rjmp .L136
	sts rcproam_vm_ram_tiles+32+1,r17
	sts rcproam_vm_ram_tiles+32,r16
	rjmp .L136
.L154:
	lds r24,jnb_un_local_mask
	cpse r24,__zero_reg__
	rjmp .L155
	ldd r24,Y+16
	cpi r24,lo8(4)
	breq .L156
	ldi r18,lo8(6)
	mov r15,r18
	cpi r24,lo8(2)
	breq .L157
	ldi r25,lo8(7)
	mov r15,r25
.L157:
	mov r20,r15
	ldi r21,0
	ldi r22,lo8(jnbBaud+7)
	ldi r23,hi8(jnbBaud+7)
	cpi r24,lo8(2)
	breq .L158
	ldi r22,lo8(jnbBaud)
	ldi r23,hi8(jnbBaud)
.L158:
	ldi r24,lo8(rcproam_vm_ram_tiles+42)
	ldi r25,hi8(rcproam_vm_ram_tiles+42)
	call memcpy_P
	ldi r24,lo8(rcproam_vm_ram_tiles+42)
	ldi r25,hi8(rcproam_vm_ram_tiles+42)
	sts rcproam_vm_ram_tiles+28+1,r25
	sts rcproam_vm_ram_tiles+28,r24
	sts rcproam_vm_ram_tiles+40,r15
	ldi r24,lo8(3)
	sts rcproam_vm_ram_tiles+39,r24
	sts rcproam_vm_ram_tiles+41,__zero_reg__
	ldd r24,Y+16
	subi r24,lo8(-(1))
	std Y+16,r24
	sts rcproam_vm_ram_tiles+32+1,r17
	sts rcproam_vm_ram_tiles+32,r16
	std Y+1,r17
	st Y,r16
	rjmp .L136
.L156:
	ldd r24,Y+21
	cpse r24,__zero_reg__
	rjmp .L159
	ldi r20,lo8(21)
	ldi r21,0
	ldi r22,lo8(jnbStartCfg)
	ldi r23,hi8(jnbStartCfg)
	ldi r24,lo8(rcproam_vm_ram_tiles+45)
	ldi r25,hi8(rcproam_vm_ram_tiles+45)
	call memcpy_P
	ldi r22,lo8(21)
	ldi r24,lo8(1)
	rcall request
	ldi r24,lo8(1)
	std Y+21,r24
	std Y+5,r17
	std Y+4,r16
	rjmp .L136
.L159:
	ldd r24,Y+4
	ldd r25,Y+5
	movw r18,r16
	sub r18,r24
	sbc r19,r25
	cpi r18,100
	cpc r19,__zero_reg__
	brsh .+2
	rjmp .L136
	std Y+5,r17
	std Y+4,r16
	ldd r24,Y+18
	cpse r24,__zero_reg__
	rjmp .L160
	ldd r24,Y+20
	subi r24,lo8(-(1))
	std Y+20,r24
	andi r24,lo8(3)
	brne .L160
	std Y+17,__zero_reg__
	ldi r24,lo8(3)
	std Y+19,r24
	rjmp .L136
.L160:
	ldi r22,0
	ldi r24,lo8(2)
	rjmp .L186
.L155:
	ldd r24,Y+10
	tst r24
	breq .L161
	ldd r24,Y+2
	ldd r25,Y+3
	or r24,r25
	brne .L162
.L161:
	ldd r24,Y+4
	ldd r25,Y+5
	movw r18,r16
	sub r18,r24
	sbc r19,r25
	cpi r18,-6
	cpc r19,__zero_reg__
	brsh .+2
	rjmp .L136
	sts rcproam_vm_ram_tiles+45,__zero_reg__
	ldd r24,Y+2
	sts rcproam_vm_ram_tiles+46,r24
	ldd r24,Y+3
	sts rcproam_vm_ram_tiles+47,r24
	std Y+5,r17
	std Y+4,r16
	ldi r22,lo8(3)
	ldi r24,lo8(24)
	rjmp .L186
.L162:
	ldd r24,Y+6
	cpse r24,__zero_reg__
	rjmp .L163
	ldi r24,lo8(1)
	sts rcproam_vm_ram_tiles+45,r24
	ldi r22,lo8(1)
	ldi r24,lo8(38)
	rjmp .L186
.L163:
	call JnbChatOp
	ldi r22,0
	cpse r24,__zero_reg__
	rjmp .L186
	lds r24,capture_pending
	sbrs r24,0
	rjmp .L165
	andi r24,lo8(-2)
	sts capture_pending,r24
	ldi r20,lo8(11)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles+45)
	ldi r25,hi8(rcproam_vm_ram_tiles+45)
	call memset
	lds r24,jnb_un_local_mask
	cpi r24,lo8(8)
	breq .L169
	lsr r24
.L166:
	sts rcproam_vm_ram_tiles+45,r24
	lds r24,rcproam_vm_ram_tiles+104
	sts rcproam_vm_ram_tiles+52,r24
	ldd r18,Y+2
	ldd r19,Y+3
	ldi r20,lo8(11)
	ldi r22,lo8(rcproam_vm_ram_tiles+42)
	ldi r23,hi8(rcproam_vm_ram_tiles+42)
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_snapshot
	rjmp .L136
.L169:
	ldi r24,lo8(3)
	rjmp .L166
.L165:
	ldd r24,Y+16
	cpi r24,lo8(4)
	breq .+2
	rjmp .L136
	ldi r22,0
	ldi r24,0
	call JnbAudioCoproc
	rjmp .L136
	.size	service_p, .-service_p
	.section	.text.sample,"ax",@progbits
	.type	sample, @function
sample:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r18,r24
	lds r20,capture_pending
	ldi r22,lo8(rcproam_vm_ram_tiles+108)
	ldi r23,hi8(rcproam_vm_ram_tiles+108)
	ldi r24,lo8(rcproam_vm_ram_tiles+104)
	ldi r25,hi8(rcproam_vm_ram_tiles+104)
	call JnbNetSample
	lds r24,jnb_un_stage
	cpi r24,lo8(3)
	brne .L190
	ldi r24,lo8(1)
	lds r25,rcproam_vm_ram_tiles+123
	cpse r25,__zero_reg__
.L190:
	ldi r24,0
.L188:
	sts run,r24
	lds r24,changed
	lds r25,rcproam_vm_ram_tiles+134
	or r24,r25
	sts changed,r24
	sts rcproam_vm_ram_tiles+134,__zero_reg__
	lds r24,capture_pending
	andi r24,lo8(-3)
	sts capture_pending,r24
/* epilogue start */
	ret
	.size	sample, .-sample
	.section	.text.JnbUzeNet_Service,"ax",@progbits
.global	JnbUzeNet_Service
	.type	JnbUzeNet_Service, @function
JnbUzeNet_Service:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	mov r29,r24
	lds r28,last_menu_pad
	com r28
	and r28,r24
	sts last_menu_pad,r24
	mov r22,r24
	mov r24,r28
	call JnbUiControl
	lds r24,jnb_ui_menu
	cpse r24,__zero_reg__
	ldi r29,0
.L195:
	lds r24,jnb_un_stage
	cpi r24,lo8(5)
	brlo .L196
	sbrs r28,4
	rjmp .L197
	ldi r24,lo8(5)
	sts jnb_un_stage,r24
.L197:
	sbrs r28,5
	rjmp .L198
	ldi r24,lo8(6)
	sts jnb_un_stage,r24
.L198:
	sbrs r28,3
	rjmp .L194
	lds r24,jnb_un_stage
	cpi r24,lo8(6)
	brne .L201
.L205:
	rcall JnbUzeNet_Init
.L194:
/* epilogue start */
	pop r29
	pop r28
	ret
.L201:
	ldi r24,lo8(3)
	sts jnb_un_stage,r24
	rjmp .L194
.L196:
	cpi r24,lo8(3)
	breq .L202
	sbrs r28,0
	rjmp .L203
	lds r24,jnb_un_active
	tst r24
	breq .L204
	rcall net_load
	rcall leave_loaded
.L204:
	rcall JnbUzeNet_Title
	sts last_menu_pad,r29
	rjmp .L194
.L203:
	cpi r24,lo8(4)
	brne .L202
	sbrc r28,3
	rjmp .L205
.L202:
	lds r24,jnb_un_active
	tst r24
	breq .L194
	rcall net_load
	mov r24,r29
	rcall sample
	ldi r24,lo8(rcproam_vm_ram_tiles+112)
	ldi r25,hi8(rcproam_vm_ram_tiles+112)
	rcall service_p
	lds r24,rcproam_vm_ram_tiles+131
	cpi r24,lo8(2)
	brne .L207
	rcall leave_loaded
	rjmp .L194
.L207:
	lds r24,jnb_un_stage
	cpi r24,lo8(4)
	breq .L208
	rcall JnbNetTime
	rcall poll_tx
.L208:
	mov r24,r29
	rcall sample
	rcall net_save
	lds r24,rcproam_vm_ram_tiles+40
	ldi r25,lo8(1)
	cpse r24,__zero_reg__
	rjmp .L209
	lds r24,rcproam_vm_ram_tiles+39
	cpse r24,__zero_reg__
	rjmp .L209
	ldi r25,0
.L209:
	lds r24,capture_pending
	andi r24,lo8(3)
	ldi r18,0
	cpse r25,__zero_reg__
	ldi r18,lo8(4)
.L211:
	or r24,r18
	sts capture_pending,r24
	lds r18,rcproam_vm_ram_tiles+114
	lds r19,rcproam_vm_ram_tiles+114+1
	sts input_epoch+1,r19
	sts input_epoch,r18
	lds r18,run
	tst r18
	brne .+2
	rjmp .L194
	lds r18,rcproam_vm_ram_tiles+118
	tst r18
	brne .+2
	rjmp .L194
	lds r18,rcproam_vm_ram_tiles+34
	cpi r18,lo8(6)
	breq .+2
	rjmp .L194
	cpse r25,__zero_reg__
	rjmp .L194
	ori r24,lo8(8)
	sts capture_pending,r24
	rjmp .L194
	.size	JnbUzeNet_Service, .-JnbUzeNet_Service
	.section	.text.JnbUzeNet_Field,"ax",@progbits
.global	JnbUzeNet_Field
	.type	JnbUzeNet_Field, @function
JnbUzeNet_Field:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r25,r24
	lds r24,jnb_ui_menu
	cpse r24,__zero_reg__
	ldi r25,0
.L242:
	lds r24,run
	tst r24
	breq .L241
	lds r18,capture_pending
	mov r24,r18
	ori r24,lo8(3)
	sts capture_pending,r24
	mov r24,r25
	andi r24,lo8(17)
	breq .L244
	ldi r24,lo8(4)
.L244:
	sbrs r18,3
	rjmp .L246
	lds r20,input_epoch
	lds r21,input_epoch+1
	swap r25
	lsr r25
	lsr r25
	andi r25,lo8(3)
	lds r22,jnb_un_local_mask
	or r24,r25
	call JnbQueueInput
	tst r24
	breq .L246
	lds r24,capture_pending
	andi r24,lo8(-2)
	sts capture_pending,r24
.L246:
	lds r24,jnb_net_tx_frames
	lds r25,jnb_net_tx_frames+1
	adiw r24,1
	sts jnb_net_tx_frames+1,r25
	sts jnb_net_tx_frames,r24
	lds r24,changed
	sts changed,__zero_reg__
.L241:
/* epilogue start */
	ret
	.size	JnbUzeNet_Field, .-JnbUzeNet_Field
	.section	.text.JnbUzeNet_Pump,"ax",@progbits
.global	JnbUzeNet_Pump
	.type	JnbUzeNet_Pump, @function
JnbUzeNet_Pump:
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	movw r28,r24
	lds r24,jnb_un_active
	cpse r24,__zero_reg__
	rjmp .L257
	lds r24,jnb_music_available
	cpse r24,__zero_reg__
	call JnbAudioService
.L256:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	ret
.L257:
	lds r24,jnb_un_stage
	cpi r24,lo8(3)
	brne .L256
	lds r24,capture_pending
	andi r24,lo8(5)
	breq .L261
.L262:
	lds r17,m18_loading_raster
	ldi r24,lo8(1)
	sts m18_loading_raster,r24
	ldi r18,lo8(-121)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r22,lo8(64)
	ldi r23,lo8(-47)
	ldi r24,0
	call SpiRamWriteFrom
	movw r24,r28
	rcall JnbUzeNet_Service
	call JnbAudioFill
	ldi r18,lo8(-121)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r22,lo8(64)
	ldi r23,lo8(-47)
	ldi r24,0
	call SpiRamReadInto
	sts m18_loading_raster,r17
	rjmp .L256
.L261:
	call UartUnreadCount
	cpi r24,lo8(8)
	brsh .L262
	rjmp .L256
	.size	JnbUzeNet_Pump, .-JnbUzeNet_Pump
.global __do_copy_data
.global __do_clear_bss
