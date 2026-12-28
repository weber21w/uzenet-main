/* Hand-optimized namco.o routines:
 *   NamcoWriteFrequency, NamcoFillQueue.
 * Preserves exact 125/133 HSYNC fractional cadence mod 29,120,000 and
 * steady-state 3-packet queue cap when arcade_load_state == 0. */

	.section .text.NamcoWriteFrequency,"ax",@progbits
.global NamcoWriteFrequency
	.type NamcoWriteFrequency,@function
NamcoWriteFrequency:
	push r28
	mov r28,r24
	movw r24,r22
	movw r22,r20
	call NamcoFrequencyStep
	ldi r30,lo8(namco_controls)
	ldi r31,hi8(namco_controls)
	add r30,r28
	adc r31,r1
	st Z,r22
	std Z+1,r23
	ldd r25,Z+2
	andi r25,0xe0
	andi r24,0x1f
	or r24,r25
	std Z+2,r24
	pop r28
	ret
	.size NamcoWriteFrequency,.-NamcoWriteFrequency

	.section .text.NamcoFillQueue,"ax",@progbits
.global NamcoFillQueue
	.type NamcoFillQueue,@function
NamcoFillQueue:
	push r28
.L_nfq_loop:
	lds r28,namco_queue_write
	lds r24,namco_queue_read
	subi r28,lo8(-13)
	cpi r28,52
	brne 2f
	clr r28
2:
	cp r28,r24
	breq .L_nfq_done
	sts namco_build_offset,r28
	rcall ArcadeSoundTick
	rcall ArcadeSoundApply
	ldi r30,lo8(interval_remainder)
	ldi r31,hi8(interval_remainder)
	ld r24,Z
	ldd r25,Z+1
	ldd r26,Z+2
	ldd r27,Z+3
	lds r18,interval_phase
	tst r18
	breq .L_nfq_p0
	subi r24,lo8(-64)
	sbci r25,lo8(-93)
	sbci r26,lo8(-74)
	sbci r27,lo8(-2)
	ldi r19,133
	rjmp .L_nfq_mod
.L_nfq_p0:
	subi r25,lo8(-102)
	sbci r26,123
	sbci r27,lo8(-2)
	ldi r19,125
.L_nfq_mod:
	ldi r20,1
	eor r18,r20
	sts interval_phase,r18
	cpi r25,0x56
	ldi r20,0xbc
	cpc r26,r20
	ldi r20,0x01
	cpc r27,r20
	brlo 3f
	subi r25,0x56
	sbci r26,0xbc
	sbci r27,0x01
	inc r19
3:
	st Z,r24
	std Z+1,r25
	std Z+2,r26
	std Z+3,r27
	ldi r30,lo8(namco_controls+12)
	ldi r31,hi8(namco_controls+12)
	add r30,r28
	adc r31,r1
	st Z,r19
	sts namco_queue_write,r28
	rjmp .L_nfq_loop
.L_nfq_done:
	pop r28
	ret
	.size NamcoFillQueue,.-NamcoFillQueue
