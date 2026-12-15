/* Native arena transport, compiled from JnbUzeNet.c with AVR GCC 7.3.0.
 * Maintained production assembly; no LTO or runtime C frontend. */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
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
	.section	.text.JnbNetBegin,"ax",@progbits
.global	JnbNetBegin
	.type	JnbNetBegin, @function
JnbNetBegin:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call InitUartRxBuffer
	call InitUartTxBuffer
	ldi r24,lo8(2)
	sts 192,r24
	sts 197,__zero_reg__
	ldi r24,lo8(61)
	sts 196,r24
	ldi r24,lo8(6)
	sts 194,r24
	ldi r24,lo8(24)
	sts 193,r24
	sbi 0xb,3
	cbi 0xa,3
/* epilogue start */
	ret
	.size	JnbNetBegin, .-JnbNetBegin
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
/* epilogue start */
	ret
	.size	fail_at, .-fail_at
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
	sts jnb_un_error,__zero_reg__
	call JnbInitGame
	sts jnb_chat_stamp,__zero_reg__
	sts jnb_chat_flags,__zero_reg__
	sts jnb_ui_row,__zero_reg__
	sts jnb_ui_owner,__zero_reg__
	sts jnb_ui_menu,__zero_reg__
	sts capture_pending,__zero_reg__
	sts changed,__zero_reg__
	sts run,__zero_reg__
	sts jnb_un_local_mask,__zero_reg__
	sts jnb_un_network_mask,__zero_reg__
/* epilogue start */
	ret
	.size	JnbUzeNet_Title, .-JnbUzeNet_Title
	.section	.text.JnbUzeNet_Init,"ax",@progbits
.global	JnbUzeNet_Init
	.type	JnbUzeNet_Init, @function
JnbUzeNet_Init:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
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
	sts jnb_un_error,__zero_reg__
	sts jnb_un_local_mask,__zero_reg__
	sts jnb_un_network_mask,__zero_reg__
	call JnbNetBegin
	call JnbNetTime
	lds r28,um_session_reusable
	sts um_session_reusable,__zero_reg__
	ldi r18,lo8(2)
	ldi r20,lo8(7)
	movw r22,r24
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_start
	tst r28
	breq .L8
	ldi r24,lo8(6)
	sts rcproam_vm_ram_tiles+34,r24
.L8:
	sts capture_pending,__zero_reg__
	sts changed,__zero_reg__
	sts run,__zero_reg__
	ldi r20,lo8(12)
	ldi r21,0
	ldi r22,lo8(48)
	ldi r23,0
	ldi r24,lo8(rcproam_vm_ram_tiles+42)
	ldi r25,hi8(rcproam_vm_ram_tiles+42)
	call memset
	ldi r24,lo8(32)
	sts rcproam_vm_ram_tiles+45,r24
	ldi r24,lo8(75)
	sts rcproam_vm_ram_tiles+46,r24
	ldi r24,lo8(80)
	sts rcproam_vm_ram_tiles+47,r24
	ldi r24,lo8(72)
	sts rcproam_vm_ram_tiles+48,r24
	ldi r28,lo8(-60)
	ldi r29,lo8(-48)
.L9:
	ldi r18,lo8(12)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles+42)
	ldi r21,hi8(rcproam_vm_ram_tiles+42)
	movw r22,r28
	ldi r24,0
	call SpiRamWriteFrom
	adiw r28,12
	cpi r28,-12
	ldi r24,-48
	cpc r29,r24
	brne .L9
	sts jnb_net_tx_frames+1,__zero_reg__
	sts jnb_net_tx_frames,__zero_reg__
	ldi r20,lo8(8)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(jnb_net_rx_updates)
	ldi r25,hi8(jnb_net_rx_updates)
	call memset
	ldi r18,lo8(-121)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r22,0
	ldi r23,lo8(-48)
	ldi r24,0
	call SpiRamWriteFrom
/* epilogue start */
	pop r29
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
	breq .L14
	sts rcproam_vm_ram_tiles+121,r28
	call JnbNetTime
	sts rcproam_vm_ram_tiles+32+1,r25
	sts rcproam_vm_ram_tiles+32,r24
	sts rcproam_vm_ram_tiles+112+1,r25
	sts rcproam_vm_ram_tiles+112,r24
.L14:
/* epilogue start */
	pop r28
	ret
	.size	request, .-request
	.section	.text.roster,"ax",@progbits
	.type	roster, @function
roster:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	mov r29,r24
	mov r28,r22
	ldi r24,lo8(-1)
	add r24,r29
	cpi r24,lo8(15)
	brsh .L20
	cpi r22,lo8(3)
	brlo .L21
.L20:
	ldi r24,lo8(-74)
	call fail_at
.L19:
/* epilogue start */
	pop r29
	pop r28
	ret
.L21:
	lds r24,rcproam_vm_ram_tiles+114
	lds r25,rcproam_vm_ram_tiles+114+1
	cp r24,r20
	cpc r25,r21
	breq .L23
	sts rcproam_vm_ram_tiles+114+1,r21
	sts rcproam_vm_ram_tiles+114,r20
	sts rcproam_vm_ram_tiles+134,__zero_reg__
	sts rcproam_vm_ram_tiles+127,__zero_reg__
	sts rcproam_vm_ram_tiles+126,__zero_reg__
	ldi r20,lo8(4)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles+104)
	ldi r25,hi8(rcproam_vm_ram_tiles+104)
	call memset
	ldi r20,lo8(4)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles+108)
	ldi r25,hi8(rcproam_vm_ram_tiles+108)
	call memset
	sts rcproam_vm_ram_tiles+119,__zero_reg__
	sts rcproam_vm_ram_tiles+118,__zero_reg__
.L23:
	sts jnb_un_network_mask,r29
	sts rcproam_vm_ram_tiles+122,r28
	cpi r28,lo8(2)
	brne .L24
	ldi r24,lo8(1)
	sts rcproam_vm_ram_tiles+124,r24
	ldi r24,lo8(3)
.L30:
	sts jnb_un_stage,r24
	rjmp .L19
.L24:
	cpi r28,lo8(1)
	breq .L25
	lds r24,rcproam_vm_ram_tiles+124
	tst r24
	breq .L26
.L25:
	ldi r24,lo8(2)
	rjmp .L30
.L26:
	ldi r24,lo8(1)
	rjmp .L30
	.size	roster, .-roster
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
	brne .L35
	lds r24,rcproam_vm_ram_tiles+123
	cpse r24,__zero_reg__
	rjmp .L35
	ldi r24,lo8(1)
	lds r25,rcproam_vm_ram_tiles+127
	cpse r25,__zero_reg__
.L35:
	ldi r24,0
.L32:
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
	.section	.rodata.JnbUzeNet_Service.str1.1,"aMS",@progbits,1
.LC0:
	.string	"JNBBOT01"
	.section	.text.JnbUzeNet_Service,"ax",@progbits
.global	JnbUzeNet_Service
	.type	JnbUzeNet_Service, @function
JnbUzeNet_Service:
	ldi r27,0
	ldi r26,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 15) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 15 */
.L__stack_usage = 15
	movw r16,r24
	lds r28,last_menu_pad
	ldi r29,0
	com r28
	com r29
	and r28,r24
	sts last_menu_pad,r24
	mov r22,r24
	mov r24,r28
	call JnbUiControl
	lds r24,jnb_ui_menu
	tst r24
	breq .L40
	ldi r17,0
	ldi r16,0
.L40:
	lds r24,jnb_un_stage
	cpi r24,lo8(5)
	brlo .L41
	sbrs r28,4
	rjmp .L42
	ldi r24,lo8(5)
	sts jnb_un_stage,r24
.L42:
	sbrs r28,5
	rjmp .L43
	ldi r24,lo8(6)
	sts jnb_un_stage,r24
.L43:
	sbrs r28,3
	rjmp .L39
	lds r24,jnb_un_stage
	cpi r24,lo8(6)
	brne .L46
.L49:
	call JnbUzeNet_Init
.L39:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(15)
	jmp __epilogue_restores__ + ((18 - 15) * 2)
.L46:
	ldi r24,lo8(3)
	sts jnb_un_stage,r24
	rjmp .L39
.L41:
	mov r25,r24
	andi r25,lo8(-5)
	brne .L47
	sbrs r28,0
	rjmp .L48
	call JnbUzeNet_Title
	sts last_menu_pad,r16
	rjmp .L39
.L48:
	cpi r24,lo8(4)
	brne .L47
	sbrc r28,3
	rjmp .L49
.L47:
	lds r24,jnb_un_active
	tst r24
	breq .L39
	ldi r18,lo8(-121)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r22,0
	ldi r23,lo8(-48)
	ldi r24,0
	call SpiRamReadInto
	mov r9,r16
	mov r24,r16
	call sample
	lds r24,jnb_un_stage
	cpi r24,lo8(4)
	breq .L52
	sbrs r28,3
	rjmp .L53
	ldi r24,lo8(1)
	sts rcproam_vm_ram_tiles+125,r24
.L53:
	call JnbNetTime
	movw r14,r24
	call JnbNetFree
	mov r22,r24
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_flow
	ldi r20,lo8(32)
	movw r22,r14
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_poll
	ldi r29,lo8(64)
	clr r8
	inc r8
	clr r12
	inc r12
	mov r13,__zero_reg__
	ldi r20,lo8(12)
	mov r7,r20
.L54:
	subi r29,1
	brcs .L90
	call UartReadChar
	sbrs r25,7
	rjmp .L55
.L90:
	call JnbNetFree
	mov r22,r24
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_flow
	lds r24,rcproam_vm_ram_tiles+34
	cpi r24,lo8(7)
	breq .+2
	rjmp .L164
	ldi r24,lo8(33)
.L167:
	call fail_at
.L52:
	lds r24,jnb_un_stage
	cpi r24,lo8(4)
	breq .L100
	call JnbNetTime
	ldi r20,lo8(32)
	movw r22,r24
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_poll
.L100:
	mov r24,r9
	call sample
	ldi r18,lo8(-121)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles)
	ldi r21,hi8(rcproam_vm_ram_tiles)
	ldi r22,0
	ldi r23,lo8(-48)
	ldi r24,0
	call SpiRamWriteFrom
	lds r24,rcproam_vm_ram_tiles+40
	ldi r25,lo8(1)
	cpse r24,__zero_reg__
	rjmp .L101
	lds r24,rcproam_vm_ram_tiles+39
	ldi r25,lo8(1)
	cpse r24,__zero_reg__
	rjmp .L101
	lds r24,rcproam_vm_ram_tiles+119
	cpse r24,__zero_reg__
	rjmp .L101
	ldi r25,0
.L101:
	lds r24,capture_pending
	andi r24,lo8(3)
	ldi r18,lo8(4)
	cpse r25,__zero_reg__
	rjmp .L103
	ldi r18,0
.L103:
	or r24,r18
	sts capture_pending,r24
	lds r18,rcproam_vm_ram_tiles+114
	lds r19,rcproam_vm_ram_tiles+114+1
	sts input_epoch+1,r19
	sts input_epoch,r18
	lds r18,run
	tst r18
	brne .+2
	rjmp .L39
	lds r18,rcproam_vm_ram_tiles+118
	tst r18
	brne .+2
	rjmp .L39
	lds r18,rcproam_vm_ram_tiles+34
	cpi r18,lo8(6)
	breq .+2
	rjmp .L39
	cpse r25,__zero_reg__
	rjmp .L39
	ori r24,lo8(8)
	sts capture_pending,r24
	rjmp .L39
.L55:
	mov r22,r24
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_byte
	mov r28,r24
	tst r24
	breq .L59
	lds r24,rcproam_vm_ram_tiles
	cpi r24,lo8(-78)
	breq .+2
	rjmp .L60
	lds r20,rcproam_vm_ram_tiles+1
	lds r21,rcproam_vm_ram_tiles+1+1
	cpi r28,lo8(14)
	brne .L61
	lds r24,rcproam_vm_ram_tiles+3
	cpi r24,lo8(-1)
	brne .L61
	lds r22,rcproam_vm_ram_tiles+6
	lds r24,rcproam_vm_ram_tiles+4
	call roster
	lds r24,rcproam_vm_ram_tiles+5
	sts rcproam_vm_ram_tiles+123,r24
.L59:
	lds r24,jnb_un_stage
	cpi r24,lo8(4)
	brne .+2
	rjmp .L52
	mov r24,r29
	andi r24,lo8(7)
	breq .+2
	rjmp .L54
	call JnbNetFree
	mov r22,r24
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_flow
	rjmp .L54
.L61:
	lds r24,rcproam_vm_ram_tiles+118
	tst r24
	breq .L59
	lds r24,rcproam_vm_ram_tiles+114
	lds r25,rcproam_vm_ram_tiles+114+1
	cp r20,r24
	cpc r21,r25
	brne .L59
	cpi r28,lo8(17)
	brne .L63
	lds r24,rcproam_vm_ram_tiles+3
	cpi r24,lo8(-2)
	brne .L63
	lds r22,rcproam_vm_ram_tiles+4
	ldi r24,lo8(-21)
	cpi r22,lo8(4)
	brsh .L165
	mul r22,r7
	movw r22,r0
	clr __zero_reg__
	subi r22,60
	sbci r23,47
	ldi r18,lo8(12)
	ldi r19,0
	ldi r20,lo8(rcproam_vm_ram_tiles+5)
	ldi r21,hi8(rcproam_vm_ram_tiles+5)
	ldi r24,0
	call SpiRamWriteFrom
	rjmp .L59
.L63:
	ldi r24,lo8(-3)
	add r24,r28
	cpi r24,lo8(2)
	brlo .L65
	cpi r28,lo8(14)
	breq .L107
	ldi r24,lo8(-18)
	cpi r28,lo8(25)
	brne .L165
.L107:
	ldi r24,lo8(3)
	mov r6,r24
	rjmp .L71
.L65:
	cpi r28,lo8(4)
	brne .L107
	sts rcproam_vm_ram_tiles+118,__zero_reg__
	call JnbNetTime
	subi r24,-6
	sbc r25,__zero_reg__
	sts rcproam_vm_ram_tiles+116+1,r25
	sts rcproam_vm_ram_tiles+116,r24
	lds r24,rcproam_vm_ram_tiles+3
	cpi r24,lo8(3)
	brne .+2
	rjmp .L59
	ldi r24,lo8(-17)
.L165:
	call fail_at
	rjmp .L59
.L67:
	mov r16,r5
	ldi r17,0
	movw r24,r16
	ldi r18,3
	1:
	lsl r24
	rol r25
	dec r18
	brne 1b
	movw r22,r10
	subi r24,lo8(-(rcproam_vm_ram_tiles+72))
	sbci r25,hi8(-(rcproam_vm_ram_tiles+72))
	call JnbStreamUnpack
	cpse r24,__zero_reg__
	rjmp .L68
	ldi r24,lo8(-12)
	rjmp .L165
.L68:
	lds r20,rcproam_vm_ram_tiles+114
	lds r21,rcproam_vm_ram_tiles+115
	sts rcproam_vm_ram_tiles+68,r20
	sts rcproam_vm_ram_tiles+69,r21
	movw r30,r10
	ldd r24,Z+10
	sts rcproam_vm_ram_tiles+70,r24
	ldd r24,Z+5
	swap r24
	andi r24,lo8(15)
	sts rcproam_vm_ram_tiles+71,r24
	movw r18,r12
	mov r0,r5
	rjmp 2f
	1:
	lsl r18
	2:
	dec r0
	brpl 1b
	ldi r22,lo8(rcproam_vm_ram_tiles+68)
	ldi r23,hi8(rcproam_vm_ram_tiles+68)
	ldi r24,lo8(player)
	ldi r25,hi8(player)
	call JnbApplyWorld
	ldi r25,lo8(-2)
	add r25,r24
	cpi r25,lo8(2)
	brsh .L69
	ldi r24,lo8(-60)
	call fail_at
.L70:
	lsl r16
	rol r17
	movw r30,r16
	subi r30,lo8(-(jnb_net_rx_updates))
	sbci r31,hi8(-(jnb_net_rx_updates))
	ld r24,Z
	ldd r25,Z+1
	adiw r24,1
	std Z+1,r25
	st Z,r24
	ldi r31,lo8(11)
	add r6,r31
.L71:
	cp r6,r28
	brlo .+2
	rjmp .L59
	mov r24,r6
	ldi r25,0
	movw r18,r24
	subi r18,lo8(-(rcproam_vm_ram_tiles))
	sbci r19,hi8(-(rcproam_vm_ram_tiles))
	movw r10,r18
	movw r30,r18
	ld r5,Z
	ldi r31,lo8(3)
	cp r31,r5
	brlo .+2
	rjmp .L67
	ldi r24,lo8(-14)
	rjmp .L165
.L69:
	cpi r24,lo8(1)
	brne .L70
	sts rcproam_vm_ram_tiles+126,r24
	sts rcproam_vm_ram_tiles+134,r24
	rjmp .L70
.L60:
	cpi r28,lo8(3)
	brlo .L73
	cpi r24,lo8(-79)
	brne .L73
	lds r25,rcproam_vm_ram_tiles+2
	mov r24,r25
	andi r24,lo8(48)
	breq .L74
.L73:
	ldi r24,lo8(-3)
	rjmp .L165
.L74:
	lds r24,rcproam_vm_ram_tiles+121
	sts rcproam_vm_ram_tiles+121,__zero_reg__
	sbrs r25,7
	rjmp .L59
	ldi r25,lo8(-1)
	add r25,r24
	cpi r25,lo8(2)
	brsh .L75
	cpi r28,lo8(10)
	brne .L76
	lds r25,rcproam_vm_ram_tiles+3
	tst r25
	breq .L76
	mov r20,r25
	ldi r21,0
	movw r18,r20
	subi r18,1
	sbc r19,__zero_reg__
	and r18,r25
	and r19,r21
	or r18,r19
	brne .L76
	lds r24,rcproam_vm_ram_tiles+4
	mov r18,r25
	and r18,r24
	breq .L76
	lds r18,rcproam_vm_ram_tiles+5
	cpi r18,lo8(1)
	breq .L77
.L76:
	ldi r24,0
	rjmp .L165
.L77:
	sts jnb_un_local_mask,r25
	lds r25,rcproam_vm_ram_tiles+6
	sts jnb_un_seed,r25
	ldi r21,0
	ldi r20,0
	ldi r22,0
	call roster
	rjmp .L59
.L75:
	cpi r24,lo8(24)
	brne .L78
	cpi r28,lo8(9)
	brne .L79
	lds r25,rcproam_vm_ram_tiles+4
	cpi r25,lo8(16)
	brsh .L79
	lds r24,rcproam_vm_ram_tiles+3
	and r25,r24
	breq .L80
.L79:
	ldi r24,lo8(3)
	rjmp .L165
.L80:
	lds r28,rcproam_vm_ram_tiles+45
	lds r20,rcproam_vm_ram_tiles+7
	lds r21,rcproam_vm_ram_tiles+7+1
	lds r22,rcproam_vm_ram_tiles+5
	call roster
	lds r24,rcproam_vm_ram_tiles+4
	sts rcproam_vm_ram_tiles+123,r24
	cpi r28,lo8(2)
	brne .L81
	sts rcproam_vm_ram_tiles+126,r28
	rjmp .L59
.L81:
	cpi r28,lo8(3)
	breq .+2
	rjmp .L59
	sts rcproam_vm_ram_tiles+127,r8
	rjmp .L59
.L78:
	cpi r24,lo8(38)
	brne .L82
	lds r24,rcproam_vm_ram_tiles+45
	sts rcproam_vm_ram_tiles+118,r24
	rjmp .L59
.L82:
	subi r24,lo8(-(-6))
	cpi r24,lo8(2)
	brsh .L83
	cpi r28,lo8(3)
	brne .+2
	rjmp .L59
	cpi r28,lo8(9)
	brlo .L84
	lds r24,rcproam_vm_ram_tiles+4
	lds r25,jnb_un_local_mask
	and r24,r25
	brne .L85
.L84:
	ldi r24,lo8(14)
	rjmp .L165
.L85:
	lds r24,rcproam_vm_ram_tiles+5
	cpse r24,__zero_reg__
	rjmp .L86
	mov r24,r28
	call JnbChatReceive
	rjmp .L59
.L86:
	lds r24,jnb_chat_flags
	ori r24,lo8(64)
	sts jnb_chat_flags,r24
	rjmp .L59
.L83:
	ldi r24,lo8(20)
	rjmp .L165
.L164:
	lds r24,rcproam_vm_ram_tiles+39
	tst r24
	breq .L91
	lds r24,rcproam_vm_ram_tiles+112
	lds r25,rcproam_vm_ram_tiles+112+1
	movw r18,r14
	sub r18,r24
	sbc r19,r25
	movw r24,r18
	cpi r24,-119
	sbci r25,19
	brlo .L92
	ldi r24,lo8(35)
	rjmp .L167
.L92:
	lds r24,rcproam_vm_ram_tiles+32
	lds r25,rcproam_vm_ram_tiles+32+1
	movw r30,r14
	sub r30,r24
	sbc r31,r25
	cpi r30,-6
	cpc r31,__zero_reg__
	brsh .+2
	rjmp .L52
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_retry
	tst r24
	brne .+2
	rjmp .L52
	sts rcproam_vm_ram_tiles+32+1,r15
	sts rcproam_vm_ram_tiles+32,r14
	rjmp .L52
.L91:
	lds r24,rcproam_vm_ram_tiles+40
	cpse r24,__zero_reg__
	rjmp .L52
	lds r24,rcproam_vm_ram_tiles+34
	cpi r24,lo8(6)
	breq .+2
	rjmp .L52
	lds r24,jnb_un_local_mask
	cpse r24,__zero_reg__
	rjmp .L93
	lds r24,rcproam_vm_ram_tiles+133
	cpse r24,__zero_reg__
	rjmp .L94
	ldi r20,lo8(8)
	ldi r21,0
	ldi r22,lo8(.LC0)
	ldi r23,hi8(.LC0)
	ldi r24,lo8(rcproam_vm_ram_tiles+45)
	ldi r25,hi8(rcproam_vm_ram_tiles+45)
	call memcpy
	ldi r20,lo8(13)
	ldi r21,0
	ldi r23,0
	ldi r22,0
	ldi r24,lo8(rcproam_vm_ram_tiles+53)
	ldi r25,hi8(rcproam_vm_ram_tiles+53)
	call memset
	ldi r24,lo8(76)
	sts rcproam_vm_ram_tiles+53,r24
	ldi r28,lo8(1)
	sts rcproam_vm_ram_tiles+61,r28
	ldi r24,lo8(4)
	sts rcproam_vm_ram_tiles+62,r24
	ldi r24,lo8(33)
	sts rcproam_vm_ram_tiles+63,r24
	ldi r24,lo8(74)
	sts rcproam_vm_ram_tiles+57,r24
	ldi r24,lo8(66)
	sts rcproam_vm_ram_tiles+58,r24
	ldi r24,lo8(2)
	sts rcproam_vm_ram_tiles+59,r24
	ldi r22,lo8(21)
	ldi r24,lo8(1)
	call request
	sts rcproam_vm_ram_tiles+133,r28
	rjmp .L52
.L94:
	ldi r22,0
	ldi r24,lo8(2)
.L166:
	call request
	rjmp .L52
.L93:
	lds r24,rcproam_vm_ram_tiles+122
	tst r24
	breq .L95
	lds r24,rcproam_vm_ram_tiles+114
	lds r25,rcproam_vm_ram_tiles+114+1
	or r24,r25
	brne .L96
.L95:
	lds r24,rcproam_vm_ram_tiles+116
	lds r25,rcproam_vm_ram_tiles+116+1
	movw r18,r14
	sub r18,r24
	sbc r19,r25
	cpi r18,-6
	cpc r19,__zero_reg__
	brsh .+2
	rjmp .L52
	sts rcproam_vm_ram_tiles+45,__zero_reg__
	lds r25,rcproam_vm_ram_tiles+114
	lds r24,rcproam_vm_ram_tiles+115
	sts rcproam_vm_ram_tiles+46,r25
	sts rcproam_vm_ram_tiles+47,r24
	sts rcproam_vm_ram_tiles+116+1,r15
	sts rcproam_vm_ram_tiles+116,r14
	ldi r22,lo8(3)
	ldi r24,lo8(24)
	rjmp .L166
.L96:
	lds r24,rcproam_vm_ram_tiles+118
	cpse r24,__zero_reg__
	rjmp .L97
	ldi r24,lo8(1)
	sts rcproam_vm_ram_tiles+45,r24
	ldi r22,lo8(1)
	ldi r24,lo8(38)
	rjmp .L166
.L97:
	call JnbChatOp
	mov r28,r24
	tst r24
	breq .L98
	ldi r22,0
	rjmp .L166
.L98:
	lds r24,capture_pending
	sbrs r24,0
	rjmp .L52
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
	cpi r24,lo8(1)
	breq .L99
	ldi r28,lo8(1)
	cpi r24,lo8(2)
	breq .L99
	ldi r28,lo8(2)
	cpi r24,lo8(4)
	breq .L99
	ldi r28,lo8(3)
.L99:
	sts rcproam_vm_ram_tiles+45,r28
	lds r24,rcproam_vm_ram_tiles+104
	sts rcproam_vm_ram_tiles+52,r24
	lds r18,rcproam_vm_ram_tiles+114
	lds r19,rcproam_vm_ram_tiles+114+1
	ldi r20,lo8(11)
	ldi r22,lo8(rcproam_vm_ram_tiles+42)
	ldi r23,hi8(rcproam_vm_ram_tiles+42)
	ldi r24,lo8(rcproam_vm_ram_tiles)
	ldi r25,hi8(rcproam_vm_ram_tiles)
	call um_snapshot
	rjmp .L52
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
.L169:
	lds r24,run
	tst r24
	breq .L168
	lds r18,capture_pending
	mov r24,r18
	ori r24,lo8(3)
	sts capture_pending,r24
	bst r25,6
	clr r24
	bld r24,0
	sbrc r25,7
	ori r24,lo8(2)
.L171:
	andi r25,lo8(17)
	breq .L172
	ori r24,lo8(4)
.L172:
	sbrs r18,3
	rjmp .L174
	lds r20,input_epoch
	lds r21,input_epoch+1
	lds r22,jnb_un_local_mask
	call JnbQueueInput
	tst r24
	breq .L174
	lds r24,capture_pending
	andi r24,lo8(-2)
	sts capture_pending,r24
.L174:
	lds r24,jnb_net_tx_frames
	lds r25,jnb_net_tx_frames+1
	adiw r24,1
	sts jnb_net_tx_frames+1,r25
	sts jnb_net_tx_frames,r24
	lds r24,changed
	sts changed,__zero_reg__
.L168:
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
	lds r18,jnb_un_active
	tst r18
	breq .L186
	lds r18,jnb_un_stage
	cpi r18,lo8(3)
	brne .L186
	movw r28,r24
	lds r24,capture_pending
	andi r24,lo8(5)
	breq .L190
.L191:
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
	call JnbUzeNet_Service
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
.L186:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	ret
.L190:
	call UartUnreadCount
	cpi r24,lo8(8)
	brsh .L191
	rjmp .L186
	.size	JnbUzeNet_Pump, .-JnbUzeNet_Pump
.global __do_copy_data
.global __do_clear_bss
