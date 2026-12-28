/* Hand-optimized core.o kernel routines:
 *   wdt_init (.init7 naked), Initialize (.init8 naked),
 *   ReadButtons, ReadControllers, FormatEeprom, isEepromFormatted.
 * Preserves exact SNES controller latch/clock lpm timing delays. */

	.section .init7,"ax",@progbits
.global wdt_init
	.type wdt_init,@function
wdt_init:
	out 0x34,r1
	in r0,__SREG__
	cli
	wdr
	lds r24,96
	ori r24,24
	sts 96,r24
	sts 96,r1
	out __SREG__,r0
	.size wdt_init,.-wdt_init

	.section .init8,"ax",@progbits
.global Initialize
	.type Initialize,@function
Initialize:
	cli
	ldi r30,lo8(io_table)
	ldi r31,hi8(io_table)
	clr r27
	ldi r24,25
1:
	lpm r26,Z+
	lpm r25,Z+
	st X,r25
	dec r24
	brne 1b
	rcall isEepromFormatted
	cpse r24,r1
	rjmp 2f
	rcall FormatEeprom
2:
	sts sync_phase,r1
	sts sync_flags,r1
	ldi r24,18
	sts sync_pulse,r24
	ldi r24,200
	sts render_lines_count,r24
	ldi r24,34
	sts first_render_line,r24
	ldi r24,1
	sts sound_enabled,r24
	rcall InitializeVideoMode
	sei
	.size Initialize,.-Initialize

	.section .text.ReadButtons,"ax",@progbits
.global ReadButtons
	.type ReadButtons,@function
ReadButtons:
	sbi 0x02,2
	lpm
	lpm
	lpm
	lpm
	cbi 0x02,2
	ldi r20,16
	clr r24
	clr r25
	clr r18
	clr r19
1:
	lsr r19
	ror r18
	lsr r25
	ror r24
	lpm
	lpm
	lpm
	lpm
	cbi 0x02,3
	sbis 0x00,0
	ori r19,0x80
	sbis 0x00,1
	ori r25,0x80
	sbi 0x02,3
	lpm
	lpm
	lpm
	lpm
	dec r20
	brne 1b
	sts joypad1_status_lo,r18
	sts joypad1_status_lo+1,r19
	sts joypad2_status_lo,r24
	sts joypad2_status_lo+1,r25
	cpi r18,15
	cpc r19,r1
	breq 2f
	sbiw r24,15
	brne 3f
2:
	rjmp SoftReset
3:
	ret
	.size ReadButtons,.-ReadButtons

	.section .text.ReadControllers,"ax",@progbits
.global ReadControllers
	.type ReadControllers,@function
ReadControllers:
	clr r24
	sbis 0x00,0
	ori r24,1
	sbis 0x00,1
	ori r24,2
	sts joypadsConnectionStatus,r24
	rjmp ReadButtons
	.size ReadControllers,.-ReadControllers

	.section .text.FormatEeprom,"ax",@progbits
.global FormatEeprom
	.type FormatEeprom,@function
FormatEeprom:
	push r28
	push r29
	ldi r28,0
1:
	ldi r30,lo8(eeprom_format_table)
	ldi r31,hi8(eeprom_format_table)
	add r30,r28
	adc r31,r1
	lpm r22,Z
	mov r24,r28
	clr r25
	rcall WriteEeprom
	inc r28
	cpi r28,32
	brne 1b
	ldi r28,32
	clr r29
2:
	ldi r22,0xff
	movw r24,r28
	rcall WriteEeprom
	adiw r28,1
	sbrs r28,1
	rjmp 2b
	subi r28,lo8(-30)
	sbci r29,hi8(-30)
	cpi r29,8
	brne 2b
	pop r29
	pop r28
	ret
	.size FormatEeprom,.-FormatEeprom

	.section .text.isEepromFormatted,"ax",@progbits
.global isEepromFormatted
	.type isEepromFormatted,@function
isEepromFormatted:
	clr r24
	clr r25
	rcall ReadEeprom
	cpi r24,90
	brne 1f
	ldi r24,1
	clr r25
	rcall ReadEeprom
	cpi r24,85
	brne 1f
	ldi r24,1
	ret
1:
	clr r24
	ret
	.size isEepromFormatted,.-isEepromFormatted
