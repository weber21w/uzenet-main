/* Initial assembly control-code import from src/net/network.c.
 * Kept as assembly in the cartridge; C remains the host behavior reference.
 * tools/import_reference_asm.py is a manual development utility, not a build step. */
#include "game_compat.h"
	.file	"network.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.section	.text.configure,"ax",@progbits
	.type	configure, @function
configure:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24
	sts 193,__zero_reg__
	call InitUartRxBuffer
	call InitUartTxBuffer
	ldi r24,lo8(2)
	sts 192,r24
	sts 197,r29
	sts 196,r28
	ldi r24,lo8(6)
	sts 194,r24
	sbi 0x1,6
	sbi 0x2,6
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	configure, .-configure
	.section	.rodata.str1.1,"aMS",@progbits,1
.LC0:
	.string	"OWSTAGE1"
	.section	.text.setup,"ax",@progbits
	.type	setup, @function
setup:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	ldi r28,lo8(request)
	ldi r29,hi8(request)
	ldi r24,lo8(25)
	movw r30,r28
	0:
	st Z+,__zero_reg__
	dec r24
	brne 0b
	ldi r24,lo8(1)
	std Y+2,r24
	ldi r24,lo8(8)
	ldi r30,lo8(.LC0)
	ldi r31,hi8(.LC0)
	ldi r26,lo8(request+3)
	ldi r27,hi8(request+3)
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	ldi r24,lo8(OW_COMPAT_0)
	std Y+11,r24
	ldi r24,lo8(OW_COMPAT_1)
	std Y+12,r24
	ldi r24,lo8(OW_COMPAT_2)
	std Y+13,r24
	ldi r24,lo8(OW_COMPAT_3)
	std Y+14,r24
	ldi r24,lo8(2)
	std Y+19,r24
	ldi r24,lo8(4)
	std Y+20,r24
	ldi r24,lo8(-62)
	std Y+21,r24
	ldi r24,lo8(-124)
	std Y+22,r24
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	setup, .-setup
	.section	.text.begin,"ax",@progbits
	.type	begin, @function
begin:
	push r14
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	movw r28,r24
	lds r17,um_session_reusable
	call setup
	ldi r24,lo8(2)
	mov r14,r24
	ldi r16,lo8(13)
	movw r18,r28
	ldi r20,lo8(request)
	ldi r21,hi8(request)
	ldi r22,lo8(pad)
	ldi r23,hi8(pad)
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call ump_begin
	tst r17
	breq .L4
	lds r17,um_session_reusable
	sts um_session_reusable,__zero_reg__
	ldi r18,lo8(2)
	ldi r20,lo8(13)
	movw r22,r28
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_start
	tst r17
	breq .L5
	ldi r24,lo8(6)
	sts wolf_serial+34,r24
.L5:
	ldi r24,lo8(request)
	ldi r25,hi8(request)
	sts wolf_serial+28+1,r25
	sts wolf_serial+28,r24
	ldi r24,lo8(3)
.L7:
	andi r24,lo8(3)
	mov r25,r24
	lsl r25
	lds r24,connection
	andi r24,lo8(-7)
	or r24,r25
	sts connection,r24
	ldi r24,lo8(3)
	sts wolf_net_state,r24
	sts requested+1,r29
	sts requested,r28
	sts since+1,r29
	sts since,r28
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r14
	ret
.L4:
	lds r25,connection
	andi r25,lo8(24)
	ldi r24,lo8(1)
	cpi r25,lo8(8)
	breq .L6
	ldi r24,0
.L6:
	neg r24
	andi r24,lo8(3)
	rjmp .L7
	.size	begin, .-begin
	.section	.text.flow,"ax",@progbits
	.type	flow, @function
flow:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	lds r24,132
	andi r24,lo8(-32)
	cpi r24,lo8(32)
	brne .L16
	in r28,__SREG__
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	call UartUnreadCount
	ldi r22,lo8(127)
	sub r22,r24
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_flow
	out __SREG__,r28
.L16:
/* epilogue start */
	pop r28
	ret
	.size	flow, .-flow
	.section	.text.um_write,"ax",@progbits
.global	um_write
	.type	um_write, @function
um_write:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call UartSendChar
	ldi r25,lo8(1)
	cpse r24,__zero_reg__
	ldi r25,0
.L19:
	mov r24,r25
	ret
	.size	um_write, .-um_write
	.section	.text.um_drive,"ax",@progbits
.global	um_drive
	.type	um_drive, @function
um_drive:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	cbi 0x2,7
	tst r24
	breq .L24
	sbi 0x1,7
	ret
.L24:
	cbi 0x1,7
	ret
	.size	um_drive, .-um_drive
	.section	.text.reset_esp,"ax",@progbits
	.type	reset_esp, @function
reset_esp:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	mov r28,r24
	ldi r24,0
	call um_drive
	cbi 0xb,3
	tst r28
	breq .L27
	sbi 0xa,3
	rjmp .L26
.L27:
	cbi 0xa,3
.L26:
/* epilogue start */
	pop r28
	ret
	.size	reset_esp, .-reset_esp
	.section	.text.fail,"ax",@progbits
	.type	fail, @function
fail:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts wolf_net_flow_pause,__zero_reg__
	sts wolf_net_error,r24
	ldi r24,lo8(6)
	sts wolf_net_state,r24
	sts um_session_reusable,__zero_reg__
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_abort
	sts 193,__zero_reg__
	ldi r24,lo8(1)
	jmp reset_esp
	.size	fail, .-fail
	.section	.text.retry_entry,"ax",@progbits
	.type	retry_entry, @function
retry_entry:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24
	lds r19,connection
	mov r25,r19
	lsr r25
	lsr r25
	lsr r25
	andi r25,lo8(3)
	mov r20,r25
	ldi r21,0
	cpi r20,2
	cpc r21,__zero_reg__
	brlt .L31
	ldi r24,lo8(2)
/* epilogue start */
	pop r29
	pop r28
	jmp fail
.L31:
	subi r25,lo8(-(1))
	andi r25,lo8(3)
	mov r18,r25
	lsl r18
	lsl r18
	lsl r18
	mov r25,r19
	andi r25,lo8(-25)
	or r25,r18
	sts connection,r25
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_abort
	sts 193,__zero_reg__
	ldi r24,lo8(1)
	call reset_esp
	sts wolf_net_flow_pause,__zero_reg__
	ldi r24,lo8(1)
	sts wolf_net_state,r24
	sts since+1,r29
	sts since,r28
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	retry_entry, .-retry_entry
	.section	.text.um_pin,"ax",@progbits
.global	um_pin
	.type	um_pin, @function
um_pin:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	in r24,0
	rol r24
	clr r24
	rol r24
	ret
	.size	um_pin, .-um_pin
	.section	.text.WolfNetStop,"ax",@progbits
.global	WolfNetStop
	.type	WolfNetStop, @function
WolfNetStop:
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	rcall .
	in r28,__SP_L__
	in r29,__SP_H__
/* prologue: function */
/* frame size = 2 */
/* stack size = 9 */
.L__stack_usage = 9
	lds r24,wolf_net_state
	tst r24
	brne .+2
	rjmp .L35
	sts um_session_reusable,__zero_reg__
	ldi r16,0
	ldi r17,0
	ldi r25,lo8(127)
	mov r14,r25
	ldi r18,lo8(17)
	mov r13,r18
.L36:
	lds r24,wolf_serial+34
	cpi r24,lo8(6)
	breq .+2
	rjmp .L40
	subi r16,lo8(-(1))
	cpi r16,lo8(-45)
	brne .+2
	rjmp .L40
	call UartUnreadCount
	mov r22,r14
	sub r22,r24
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_flow
	call GetVsyncCounter
	mul r13,r24
	movw r22,r0
	mul r13,r25
	add r23,r0
	clr __zero_reg__
	ldi r20,lo8(32)
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_poll
	ldi r24,lo8(64)
	mov r15,r24
.L39:
	call UartReadChar
	sbrc r25,7
	rjmp .L37
	mov r22,r24
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_byte
	cpi r24,lo8(2)
	brne .L38
	lds r17,wolf_serial+1
.L38:
	dec r15
	cpse r15,__zero_reg__
	rjmp .L39
.L37:
	cpi r17,lo8(2)
	breq .L40
	lds r24,wolf_serial+40
	cpi r17,lo8(1)
	brne .L41
	cpse r24,__zero_reg__
	rjmp .L42
	rjmp .L40
.L41:
	cpse r24,__zero_reg__
	rjmp .L42
	mov r24,r16
	andi r24,lo8(7)
	cpi r24,lo8(1)
	brne .L42
	movw r22,r28
	subi r22,-1
	sbci r23,-1
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_cancel
.L42:
	call WolfAudioPump
	ldi r24,lo8(1)
	ldi r25,0
	call WaitVsync
	rjmp .L36
.L40:
	ldi r22,0
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_flow
	cpi r17,lo8(1)
	brne .L47
	ldi r24,lo8(1)
	lds r25,wolf_serial+40
	cpse r25,__zero_reg__
.L47:
	ldi r24,0
.L44:
	sts um_session_reusable,r24
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_abort
	lds r24,um_session_reusable
	cpse r24,__zero_reg__
	rjmp .L35
	ldi r24,lo8(1)
	call reset_esp
.L35:
	sts wolf_net_flow_pause,__zero_reg__
	sts 193,__zero_reg__
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_abort
	sts wolf_net_state,__zero_reg__
	sts wolf_net_error,__zero_reg__
/* epilogue start */
	pop __tmp_reg__
	pop __tmp_reg__
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	ret
	.size	WolfNetStop, .-WolfNetStop
	.section	.text.WolfNetStart,"ax",@progbits
.global	WolfNetStart
	.type	WolfNetStart, @function
WolfNetStart:
	call WolfCoprocStop
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24
	lds r24,wolf_net_state
	cpse r24,__zero_reg__
	call WolfNetStop
.L59:
	lds r24,um_session_reusable
	cpse r24,__zero_reg__
	rjmp .L61
	ldi r24,lo8(116)
	ldi r25,lo8(1)
	rjmp .L60
.L61:
	ldi r24,lo8(30)
	ldi r25,0
.L60:
	call configure
	lds r24,connection
	sts wolf_net_error,__zero_reg__
	andi r24,lo8(-25)
	andi r24,lo8(~(1<<0))
	sts connection,r24
	sts wolf_net_frame+1,__zero_reg__
	sts wolf_net_frame,__zero_reg__
	sts wolf_net_local,__zero_reg__
	movw r24,r28
/* epilogue start */
	pop r29
	pop r28
	jmp begin
	.size	WolfNetStart, .-WolfNetStart
	.section	.text.WolfNetPoll,"ax",@progbits
.global	WolfNetPoll
	.type	WolfNetPoll, @function
WolfNetPoll:
/* Idle established waits have no producer work until RX arrives or the
 * first retry becomes due. Thereafter use the full path, preserving the
 * independent pending-request timeout. Keep READY and RUN timer refresh. */
 lds r18,wolf_net_state
 cpi r18,5
 brne .Lpoll_full
 lds r18,wolf_serial+40
 lds r19,uart_rx_faults
 or r18,r19
 brne .Lpoll_full
 lds r18,pad
 cpi r18,5
 breq .Lpoll_held
 cpi r18,3
 brne .Lpoll_full
 lds r18,uart_rx_head
 lds r19,uart_rx_tail
 cp r18,r19
 brne .Lpoll_full
 movw r30,r24
 lds r18,requested
 lds r19,requested+1
 sub r30,r18
 sbc r31,r19
 cpi r30,250
 cpc r31,__zero_reg__
 brsh .Lpoll_full
 jmp flow
.Lpoll_held:
 sts wolf_serial+32,r24
 sts wolf_serial+33,r25
 jmp flow
.Lpoll_full:
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	lds r18,wolf_net_state
	tst r18
	brne .+2
	rjmp .L65
	lds r18,wolf_net_state
	cpi r18,lo8(6)
	brne .+2
	rjmp .L65
	movw r28,r24
	lds r24,wolf_net_state
	cpi r24,lo8(1)
	brne .L69
	lds r24,since
	lds r25,since+1
	movw r18,r28
	sub r18,r24
	sbc r19,r25
	cpi r18,34
	cpc r19,__zero_reg__
	brsh .+2
	rjmp .L65
	ldi r24,0
	call reset_esp
	sts since+1,r29
	sts since,r28
	ldi r24,lo8(2)
	sts wolf_net_state,r24
.L69:
	lds r24,wolf_net_state
	cpi r24,lo8(2)
	brne .L70
	lds r24,since
	lds r25,since+1
	movw r18,r28
	sub r18,r24
	sbc r19,r25
	movw r24,r18
	cpi r24,-24
	sbci r25,3
	brsh .+2
	rjmp .L65
	lds r24,connection
	andi r24,lo8(24)
	cpi r24,lo8(8)
	breq .L104
	ldi r24,lo8(116)
	ldi r25,lo8(1)
	rjmp .L71
.L104:
	ldi r24,lo8(30)
	ldi r25,0
.L71:
	call configure
	movw r24,r28
	call begin
.L70:
	lds r24,uart_rx_faults
	tst r24
	breq .L72
	lds r24,wolf_net_state
	cpi r24,lo8(3)
	brne .L73
	lds r24,pad
	cpi r24,lo8(1)
	brne .L73
.L80:
	movw r24,r28
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	jmp retry_entry
.L73:
	ldi r24,lo8(1)
	rjmp .L125
.L72:
	lds r24,connection
	andi r24,lo8(6)
	cpi r24,lo8(4)
	brne .L74
	ldi r22,0
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_flow
	ldi r20,lo8(32)
	movw r22,r28
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_poll
	lds r24,wolf_serial+40
	cpse r24,__zero_reg__
	rjmp .L65
	lds r24,since
	lds r25,since+1
	movw r18,r28
	sub r18,r24
	sbc r19,r25
	cpi r18,34
	cpc r19,__zero_reg__
	brsh .+2
	rjmp .L65
	ldi r24,lo8(30)
	ldi r25,0
	call configure
	ldi r24,lo8(24)
	sts 193,r24
	call setup
	ldi r24,lo8(request)
	ldi r25,hi8(request)
	sts wolf_serial+28+1,r25
	sts wolf_serial+28,r24
	lds r24,connection
	ori r24,lo8(6)
	sts connection,r24
.L74:
	call flow
	lds r24,connection
	andi r24,lo8(6)
	cpi r24,lo8(6)
	brne .L75
	lds r24,pad
	cpi r24,lo8(1)
	brne .L76
	lds r24,requested
	lds r25,requested+1
	movw r18,r28
	sub r18,r24
	sbc r19,r25
	cpi r18,-6
	cpc r19,__zero_reg__
	brlo .L75
	lds r24,wolf_serial+40
	cpse r24,__zero_reg__
	rjmp .L75
.L76:
	ldi r18,lo8(32)
	movw r20,r28
	ldi r22,lo8(pad)
	ldi r23,hi8(pad)
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call ump_poll
	rjmp .L77
.L75:
	ldi r20,lo8(32)
	movw r22,r28
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_poll
.L77:
	lds r24,wolf_serial+34
	cpi r24,lo8(7)
	breq .L78
	lds r24,pad
	cpi r24,lo8(6)
	brne .L79
.L78:
	lds r24,wolf_net_state
	cpi r24,lo8(3)
	brne .+2
	rjmp .L80
	ldi r24,lo8(2)
	rjmp .L125
.L79:
	lds r24,wolf_serial+34
	cpi r24,lo8(5)
	brlo .L81
	ldi r24,lo8(1)
	sts wolf_net_flow_pause,r24
	ldi r24,lo8(24)
	sts 193,r24
.L81:
	ldi r17,lo8(33)
	clr r15
	inc r15
	ldi r24,lo8(4)
	mov r14,r24
.L82:
	subi r17,lo8(-(-1))
	breq .L86
	lds r24,pad
	subi r24,lo8(-(-4))
	cpi r24,lo8(2)
	brsh .L83
.L86:
	call flow
	lds r24,connection
	andi r24,lo8(6)
	brne .+2
	rjmp .L84
	rjmp .L85
.L83:
	call UartReadChar
	sbrc r25,7
	rjmp .L86
	mov r22,r24
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_byte
	lds r25,wolf_serial+34
	cpi r25,lo8(7)
	brne .L87
	ldi r24,lo8(3)
	rjmp .L125
.L87:
	tst r24
	breq .L82
	lds r25,connection
	andi r25,lo8(6)
	cpi r25,lo8(2)
	brne .L90
	cpi r24,lo8(6)
	breq .+2
	rjmp .L80
	lds r24,wolf_serial
	cpi r24,lo8(-119)
	breq .+2
	rjmp .L80
	lds r24,wolf_serial+1
	cpse r24,__zero_reg__
	rjmp .L80
	lds r24,wolf_serial+2
	cpi r24,lo8(-62)
	breq .+2
	rjmp .L80
	lds r24,wolf_serial+3
	cpi r24,lo8(1)
	breq .+2
	rjmp .L80
	lds r24,wolf_serial+4
	cpse r24,__zero_reg__
	rjmp .L80
	lds r24,wolf_serial+5
	cpi r24,lo8(13)
	brlo .+2
	rjmp .L80
	lds r24,connection
	andi r24,lo8(-7)
	ori r24,lo8(4)
	sts connection,r24
	sts since+1,r29
	sts since,r28
	ldi r22,0
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	jmp um_flow
.L90:
	lds r16,pad
	cpi r16,lo8(2)
	brne .L91
	cpi r24,lo8(4)
	brne .L91
	lds r25,wolf_serial
	cpi r25,lo8(-79)
	brne .L91
	lds r25,wolf_serial+2
	cpi r25,lo8(16)
	brne .L91
	lds r25,wolf_serial+3
	cpi r25,lo8(3)
	brne .L91
	sts pad,r15
	sts requested+1,r29
	sts requested,r28
	rjmp .L82
.L91:
	mov r20,r24
	ldi r22,lo8(pad)
	ldi r23,hi8(pad)
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call ump_accept
	lds r24,pad
	cpi r24,lo8(6)
	brne .L92
	ldi r24,lo8(4)
	rjmp .L125
.L92:
	cpi r16,lo8(2)
	breq .+2
	rjmp .L82
	cpi r24,lo8(4)
	breq .+2
	rjmp .L82
	lds r24,wolf_serial+4
	cpi r24,lo8(15)
	brne .L94
	lds r24,wolf_serial+5
	cpi r24,lo8(2)
	brne .L94
	lds r24,wolf_serial+3
	cpi r24,lo8(3)
	breq .L95
	cpi r24,lo8(12)
	breq .L95
.L94:
	ldi r24,lo8(5)
	rjmp .L125
.L95:
	ldi r25,lo8(1)
	cpi r24,lo8(3)
	brne .L96
	ldi r25,0
.L96:
	sts wolf_net_local,r25
	sts wolf_net_state,r14
	rjmp .L82
.L84:
	lds r24,wolf_serial+34
	cpi r24,lo8(6)
	breq .+2
	rjmp .L85
	lds r24,wolf_serial+34
	cpi r24,lo8(6)
	breq .+2
	rjmp .L85
	lds r24,wolf_serial+39
	cpse r24,__zero_reg__
	rjmp .L85
	lds r24,wolf_serial+40
	cpse r24,__zero_reg__
	rjmp .L85
	ldi r24,lo8(9)
	sts request,r24
	sts request+1,__zero_reg__
	ldi r24,lo8(-62)
	sts request+2,r24
	ldi r24,lo8(1)
	sts request+3,r24
	sts request+4,__zero_reg__
	ldi r25,lo8(12)
	sts request+5,r25
	sts request+6,r24
	ldi r30,lo8(request)
	ldi r31,hi8(request)
	ldi r24,0
	ldi r19,lo8(7)
.L101:
	ld r25,Z+
	eor r24,r25
	ldi r25,lo8(8)
.L100:
	mov r18,r24
	lsl r18
	sbrs r24,7
	rjmp .L98
	mov r24,r18
	eor r24,r19
	rjmp .L99
.L98:
	mov r24,r18
.L99:
	subi r25,lo8(-(-1))
	brne .L100
	ldi r25,hi8(request+7)
	cpi r30,lo8(request+7)
	cpc r31,r25
	brne .L101
	sts request+7,r24
	ldi r24,lo8(request)
	ldi r25,hi8(request)
	sts wolf_serial+28+1,r25
	sts wolf_serial+28,r24
	ldi r24,lo8(8)
	sts wolf_serial+40,r24
	sts wolf_serial+41,__zero_reg__
	ldi r24,lo8(3)
	sts wolf_serial+39,r24
	lds r24,connection
	andi r24,lo8(-7)
	ori r24,lo8(2)
	sts connection,r24
	sts requested+1,r29
	sts requested,r28
.L85:
	lds r24,connection
	andi r24,lo8(6)
	cpi r24,lo8(2)
	brne .L102
	lds r24,requested
	lds r25,requested+1
	movw r18,r28
	sub r18,r24
	sbc r19,r25
	movw r24,r18
	cpi r24,-48
	sbci r25,7
	brlo .+2
	rjmp .L80
.L102:
	lds r24,wolf_net_state
	cpi r24,lo8(3)
	brne .L103
	lds r24,since
	lds r25,since+1
	sub r28,r24
	sbc r29,r25
	cpi r28,48
	sbci r29,117
	brlo .L65
	ldi r24,lo8(6)
	rjmp .L125
.L103:
	lds r24,wolf_serial+39
	tst r24
	breq .L65
	lds r24,requested
	lds r25,requested+1
	sub r28,r24
	sbc r29,r25
	cpi r28,-120
	sbci r29,19
	brlo .L65
	ldi r24,lo8(7)
.L125:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	jmp fail
.L65:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	ret
	.size	WolfNetPoll, .-WolfNetPoll
	.section	.text.WolfNetStep,"ax",@progbits
.global	WolfNetStep
	.type	WolfNetStep, @function
WolfNetStep:
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	movw r14,r24
	movw r28,r22
	movw r16,r20
	movw r24,r20
	call WolfNetPoll
	lds r24,wolf_net_state
	cpi r24,lo8(4)
	breq .L127
	lds r24,wolf_net_state
	cpi r24,lo8(5)
	brne .L147
.L127:
	lds r24,pad
	cpi r24,lo8(4)
	breq .L129
	cpi r24,lo8(5)
	brne .L147
	lds r24,connection
	sbrs r24,0
	rjmp .L131
.L129:
	movw r18,r14
	ldi r20,lo8(request)
	ldi r21,hi8(request)
	ldi r22,lo8(pad)
	ldi r23,hi8(pad)
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call ump_exchange
	tst r24
	breq .L147
	lds r24,connection
	andi r24,lo8(~(1<<0))
	sts connection,r24
	sts requested+1,r17
	sts requested,r16
	ldi r24,lo8(5)
	sts wolf_net_state,r24
	ldi r20,lo8(32)
	movw r22,r16
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_poll
.L147:
	ldi r17,0
	rjmp .L128
.L131:
	lds r17,wolf_serial+40
	cpse r17,__zero_reg__
	rjmp .L147
	lds r19,wolf_serial+3
	lds r18,wolf_serial+4
	lds r23,wolf_serial+5
	lds r22,wolf_serial+6
	cpse r19,__zero_reg__
	rjmp .L132
	cpse r18,__zero_reg__
	rjmp .L132
	cpse r23,__zero_reg__
	rjmp .L132
	cpse r22,__zero_reg__
	rjmp .L132
	ldi r18,lo8(72)
	ldi r19,lo8(120)
.L132:
	ldi r24,lo8(-8)
	add r24,r19
	cpi r24,lo8(-23)
	brsh .L133
	cpi r18,lo8(-127)
	brsh .L133
	sbrc r23,7
	rjmp .L133
	cpi r22,lo8(7)
	brsh .L133
	lds r25,wolf_serial+7
	lds r24,wolf_serial+8
	lds r21,wolf_serial+9
	lds r20,wolf_serial+10
	cpse r25,__zero_reg__
	rjmp .L134
	cpse r24,__zero_reg__
	rjmp .L134
	cpse r21,__zero_reg__
	rjmp .L134
	cpse r20,__zero_reg__
	rjmp .L134
	ldi r24,lo8(72)
	ldi r25,lo8(-96)
.L134:
	ldi r30,lo8(-8)
	add r30,r25
	cpi r30,lo8(-23)
	brsh .L133
	cpi r24,lo8(-127)
	brsh .L133
	sbrc r21,7
	rjmp .L133
	cpi r20,lo8(7)
	brsh .L133
	st Y,r19
	std Y+1,r18
	std Y+2,r23
	std Y+3,r22
	std Y+4,r25
	std Y+5,r24
	std Y+6,r21
	std Y+7,r20
	lds r24,connection
	ori r24,lo8(1<<0)
	sts connection,r24
	lds r24,wolf_net_frame
	lds r25,wolf_net_frame+1
	adiw r24,1
	sts wolf_net_frame+1,r25
	sts wolf_net_frame,r24
	ldi r17,lo8(1)
	rjmp .L128
.L133:
	ldi r24,lo8(8)
	call fail
.L128:
	mov r24,r17
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	ret
	.size	WolfNetStep, .-WolfNetStep
.global	wolf_net_frame
	.section	.bss.wolf_net_frame,"aw",@nobits
	.type	wolf_net_frame, @object
	.size	wolf_net_frame, 2
wolf_net_frame:
	.zero	2
.global	wolf_net_flow_pause
	.section	.bss.wolf_net_flow_pause,"aw",@nobits
	.type	wolf_net_flow_pause, @object
	.size	wolf_net_flow_pause, 1
wolf_net_flow_pause:
	.zero	1
.global	wolf_net_local
	.section	.bss.wolf_net_local,"aw",@nobits
	.type	wolf_net_local, @object
	.size	wolf_net_local, 1
wolf_net_local:
	.zero	1
.global	wolf_net_error
	.section	.bss.wolf_net_error,"aw",@nobits
	.type	wolf_net_error, @object
	.size	wolf_net_error, 1
wolf_net_error:
	.zero	1
.global	wolf_net_state
	.section	.bss.wolf_net_state,"aw",@nobits
	.type	wolf_net_state, @object
	.size	wolf_net_state, 1
wolf_net_state:
	.zero	1
/* Mutually exclusive offline audio packet workspace / online transport.
 * Keep all 76 bytes contiguous; enhanced audio is stopped before network entry. */
.global wolf_cp_packet
.section .bss.wolf_net_work,"aw",@nobits
wolf_cp_packet:
.global wolf_cp_tx_at,wolf_cp_skip
.set wolf_cp_tx_at,wolf_cp_packet+74
.set wolf_cp_skip,wolf_cp_packet+75
connection: .space 1
requested: .space 2
since: .space 2
request: .space 25
pad: .space 3
.global wolf_serial
wolf_serial: .space 42
um_session_reusable: .space 1
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
