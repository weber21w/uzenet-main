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
.L2:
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
	breq .L8
	sbi 0x1,7
	ret
.L8:
	cbi 0x1,7
	ret
	.size	um_drive, .-um_drive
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
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_abort
	sts 193,__zero_reg__
	ldi r24,0
	call um_drive
	cbi 0xb,3
	sbi 0xa,3
	ret
	.size	fail, .-fail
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
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts wolf_net_flow_pause,__zero_reg__
	sts 193,__zero_reg__
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_abort
	ldi r24,0
	call um_drive
	cbi 0xb,3
	sbi 0xa,3
	sts wolf_net_state,__zero_reg__
	sts wolf_net_error,__zero_reg__
	ret
	.size	WolfNetStop, .-WolfNetStop
	.section	.rodata.str1.1,"aMS",@progbits,1
.LC0:
	.string	"OWSTAGE1"
	.section	.text.WolfNetStart,"ax",@progbits
.global	WolfNetStart
	.type	WolfNetStart, @function
WolfNetStart:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r16,r24
	call WolfNetStop
	sts 193,__zero_reg__
	call InitUartRxBuffer
	call InitUartTxBuffer
	ldi r24,lo8(2)
	sts 192,r24
	sts 197,__zero_reg__
	ldi r25,lo8(30)
	sts 196,r25
	ldi r25,lo8(6)
	sts 194,r25
	sbi 0x1,6
	sbi 0x2,6
	ldi r28,lo8(request)
	ldi r29,hi8(request)
	ldi r25,lo8(25)
	movw r30,r28
	0:
	st Z+,__zero_reg__
	dec r25
	brne 0b
	ldi r25,lo8(8)
	ldi r30,lo8(.LC0)
	ldi r31,hi8(.LC0)
	ldi r26,lo8(request+3)
	ldi r27,hi8(request+3)
	0:
	ld r0,Z+
	st X+,r0
	dec r25
	brne 0b
	ldi r25,lo8(OW_COMPAT_0)
	std Y+11,r25
	ldi r25,lo8(OW_COMPAT_1)
	std Y+12,r25
	ldi r25,lo8(OW_COMPAT_2)
	std Y+13,r25
	ldi r25,lo8(OW_COMPAT_3)
	std Y+14,r25
	std Y+19,r24
	ldi r24,lo8(4)
	std Y+20,r24
	ldi r24,lo8(-62)
	std Y+21,r24
	ldi r24,lo8(-124)
	std Y+22,r24
	sts consumed,__zero_reg__
	sts wolf_net_frame+1,__zero_reg__
	sts wolf_net_frame,__zero_reg__
	sts wolf_net_local,__zero_reg__
	ldi r24,lo8(1)
	sts wolf_net_state,r24
	sts since+1,r17
	sts since,r16
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
	.size	WolfNetStart, .-WolfNetStart
	.section	.text.WolfNetPoll,"ax",@progbits
.global	WolfNetPoll
	.type	WolfNetPoll, @function
WolfNetPoll:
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
	rjmp .L14
	lds r18,wolf_net_state
	cpi r18,lo8(6)
	brne .+2
	rjmp .L14
	movw r28,r24
	lds r24,wolf_net_state
	cpi r24,lo8(1)
	brne .L18
	lds r24,since
	lds r25,since+1
	movw r18,r28
	sub r18,r24
	sbc r19,r25
	cpi r18,34
	cpc r19,__zero_reg__
	brsh .+2
	rjmp .L14
	ldi r24,0
	call um_drive
	cbi 0xb,3
	cbi 0xa,3
	sts since+1,r29
	sts since,r28
	ldi r24,lo8(2)
	sts wolf_net_state,r24
.L18:
	lds r24,wolf_net_state
	cpi r24,lo8(2)
	brne .L19
	lds r24,since
	lds r25,since+1
	movw r18,r28
	sub r18,r24
	sbc r19,r25
	movw r24,r18
	cpi r24,-24
	sbci r25,3
	brsh .+2
	rjmp .L14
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
	ldi r24,lo8(3)
	sts wolf_net_state,r24
	sts requested+1,r29
	sts requested,r28
	sts since+1,r29
	sts since,r28
.L19:
	lds r24,uart_rx_faults
	tst r24
	breq .L20
	ldi r24,lo8(1)
	rjmp .L54
.L20:
	call UartUnreadCount
	ldi r22,lo8(127)
	sub r22,r24
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_flow
	ldi r18,lo8(32)
	movw r20,r28
	ldi r22,lo8(pad)
	ldi r23,hi8(pad)
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call ump_poll
	lds r24,wolf_serial+34
	cpi r24,lo8(7)
	breq .L21
	lds r24,pad
	cpi r24,lo8(6)
	brne .L22
.L21:
	ldi r24,lo8(2)
	rjmp .L54
.L22:
	lds r24,wolf_serial+34
	cpi r24,lo8(5)
	brlo .L23
	ldi r24,lo8(1)
	sts wolf_net_flow_pause,r24
	ldi r24,lo8(24)
	sts 193,r24
.L23:
	ldi r17,lo8(33)
	ldi r16,lo8(4)
.L24:
	subi r17,lo8(-(-1))
	breq .L28
	lds r24,pad
	subi r24,lo8(-(-4))
	cpi r24,lo8(2)
	brsh .L25
.L28:
	call UartUnreadCount
	ldi r22,lo8(127)
	sub r22,r24
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_flow
	lds r24,wolf_net_state
	cpi r24,lo8(3)
	breq .+2
	rjmp .L53
	rjmp .L55
.L25:
	call UartReadChar
	sbrc r25,7
	rjmp .L28
	mov r22,r24
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_byte
	lds r25,wolf_serial+34
	cpi r25,lo8(7)
	brne .L29
	ldi r24,lo8(3)
	rjmp .L54
.L29:
	tst r24
	breq .L24
	lds r15,pad
	mov r20,r24
	ldi r22,lo8(pad)
	ldi r23,hi8(pad)
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call ump_accept
	lds r24,pad
	cpi r24,lo8(6)
	brne .L32
	ldi r24,lo8(4)
	rjmp .L54
.L32:
	ldi r25,lo8(2)
	cpse r15,r25
	rjmp .L24
	cpi r24,lo8(4)
	brne .L24
	lds r24,wolf_serial+4
	cpi r24,lo8(15)
	brne .L34
	lds r24,wolf_serial+5
	cpi r24,lo8(2)
	brne .L34
	lds r24,wolf_serial+3
	cpi r24,lo8(3)
	breq .L35
	cpi r24,lo8(12)
	breq .L35
.L34:
	ldi r24,lo8(5)
	rjmp .L54
.L35:
	ldi r25,lo8(1)
	cpi r24,lo8(3)
	brne .L36
	ldi r25,0
.L36:
	sts wolf_net_local,r25
	sts wolf_net_state,r16
	rjmp .L24
.L55:
	lds r24,since
	lds r25,since+1
	sub r28,r24
	sbc r29,r25
	cpi r28,48
	sbci r29,117
	brlo .L14
	ldi r24,lo8(6)
	rjmp .L54
.L53:
	lds r24,wolf_serial+39
	tst r24
	breq .L14
	lds r24,requested
	lds r25,requested+1
	sub r28,r24
	sbc r29,r25
	cpi r28,-120
	sbci r29,19
	brlo .L14
	ldi r24,lo8(7)
.L54:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	jmp fail
.L14:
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
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	in r28,__SP_L__
	in r29,__SP_H__
	sbiw r28,8
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
/* prologue: function */
/* frame size = 8 */
/* stack size = 16 */
.L__stack_usage = 16
	movw r12,r24
	movw r14,r22
	movw r16,r20
	movw r24,r20
	call WolfNetPoll
	lds r24,wolf_net_state
	cpi r24,lo8(4)
	breq .L57
	lds r24,wolf_net_state
	cpi r24,lo8(5)
	brne .L78
.L57:
	lds r24,pad
	cpi r24,lo8(4)
	breq .L59
	cpi r24,lo8(5)
	brne .L78
	lds r24,consumed
	tst r24
	breq .L61
.L59:
	movw r18,r12
	ldi r20,lo8(request)
	ldi r21,hi8(request)
	ldi r22,lo8(pad)
	ldi r23,hi8(pad)
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call ump_exchange
	tst r24
	breq .L78
	sts consumed,__zero_reg__
	sts requested+1,r17
	sts requested,r16
	ldi r24,lo8(5)
	sts wolf_net_state,r24
	ldi r20,lo8(32)
	movw r22,r16
	ldi r24,lo8(wolf_serial)
	ldi r25,hi8(wolf_serial)
	call um_poll
.L78:
	ldi r17,0
	rjmp .L58
.L61:
	lds r17,wolf_serial+40
	cpse r17,__zero_reg__
	rjmp .L78
	lds r25,wolf_serial+3
	lds r24,wolf_serial+4
	lds r18,wolf_serial+5
	lds r19,wolf_serial+6
	cpse r25,__zero_reg__
	rjmp .L62
	cpse r24,__zero_reg__
	rjmp .L62
	cpse r18,__zero_reg__
	rjmp .L62
	cpse r19,__zero_reg__
	rjmp .L62
	ldi r24,lo8(72)
	ldi r25,lo8(120)
.L62:
	ldi r20,lo8(-8)
	add r20,r25
	cpi r20,lo8(-23)
	brsh .L63
	cpi r24,lo8(-127)
	brsh .L63
	mov r20,r18
	andi r20,lo8(-64)
	brne .L63
	cpse r19,__zero_reg__
	rjmp .L63
	std Y+1,r25
	std Y+2,r24
	std Y+3,r18
	std Y+4,__zero_reg__
	lds r25,wolf_serial+7
	lds r24,wolf_serial+8
	lds r18,wolf_serial+9
	lds r19,wolf_serial+10
	cpse r25,__zero_reg__
	rjmp .L64
	cpse r24,__zero_reg__
	rjmp .L64
	cpse r18,__zero_reg__
	rjmp .L64
	cpse r19,__zero_reg__
	rjmp .L64
	ldi r24,lo8(72)
	ldi r25,lo8(-96)
.L64:
	ldi r20,lo8(-8)
	add r20,r25
	cpi r20,lo8(-23)
	brsh .L63
	cpi r24,lo8(-127)
	brsh .L63
	mov r20,r18
	andi r20,lo8(-64)
	brne .L63
	tst r19
	breq .L65
.L63:
	ldi r24,lo8(8)
	call fail
	rjmp .L58
.L65:
	std Y+5,r25
	std Y+6,r24
	std Y+7,r18
	std Y+8,__zero_reg__
	ldi r24,lo8(8)
	movw r30,r28
	adiw r30,1
	movw r26,r14
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	ldi r24,lo8(1)
	sts consumed,r24
	lds r24,wolf_net_frame
	lds r25,wolf_net_frame+1
	adiw r24,1
	sts wolf_net_frame+1,r25
	sts wolf_net_frame,r24
	ldi r17,lo8(1)
.L58:
	mov r24,r17
/* epilogue start */
	adiw r28,8
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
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
	.section	.bss.requested,"aw",@nobits
	.type	requested, @object
	.size	requested, 2
requested:
	.zero	2
	.section	.bss.since,"aw",@nobits
	.type	since, @object
	.size	since, 2
since:
	.zero	2
	.section	.bss.consumed,"aw",@nobits
	.type	consumed, @object
	.size	consumed, 1
consumed:
	.zero	1
	.section	.bss.request,"aw",@nobits
	.type	request, @object
	.size	request, 25
request:
	.zero	25
	.section	.bss.pad,"aw",@nobits
	.type	pad, @object
	.size	pad, 3
pad:
	.zero	3
.global	wolf_serial
	.section	.bss.wolf_serial,"aw",@nobits
	.type	wolf_serial, @object
	.size	wolf_serial, 42
wolf_serial:
	.zero	42
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
