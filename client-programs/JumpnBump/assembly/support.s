/* SPDX-License-Identifier: GPL-3.0-or-later
 * Uzebox kernel portions Copyright (C) 2008-2009 Alec Bourque.
 * This program is free software: you can redistribute it and/or modify it
 * under the GNU General Public License, version 3 or any later version.
 * Distributed without any warranty; see kernel/uzeboxCore.c and its complete
 * license notice, retained with the reference sources.
 * Native AVR assembly baseline imported from support.
 * Compiler-derived from the retained C references; no speed gain implied.
 * Build 60 replaces the kernel startup/UART portions with the hand-written
 * includes in kernel/. Other routines retain their compiler-derived baseline.
 * Original copyright/license notices apply; see LICENSES.md.
 * This is a maintained production source, not a generated build artifact.
 */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
	.type	valid_bpb.constprop.1, @function
valid_bpb.constprop.1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,rcproam_vm_ram_tiles+11
	lds r25,rcproam_vm_ram_tiles+11+1
	cp r24,__zero_reg__
	sbci r25,2
	brne .L7
	lds r24,rcproam_vm_ram_tiles+13
	tst r24
	breq .L7
	ldi r25,0
	movw r18,r24
	subi r18,1
	sbc r19,__zero_reg__
	and r24,r18
	and r25,r19
	or r24,r25
	brne .L7
	lds r25,rcproam_vm_ram_tiles+16
	lds r18,rcproam_vm_ram_tiles+14
	lds r19,rcproam_vm_ram_tiles+14+1
	or r18,r19
	breq .L7
	subi r25,lo8(-(-1))
	ldi r24,lo8(1)
	cpi r25,lo8(2)
	brlo .L2
.L7:
	ldi r24,0
.L2:
/* epilogue start */
	ret
	.size	valid_bpb.constprop.1, .-valid_bpb.constprop.1
	.type	rcv_spi, @function
rcv_spi:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r24,lo8(-1)
	out 0x2e,r24
.L9:
	in __tmp_reg__,0x2d
	sbrs __tmp_reg__,7
	rjmp .L9
	in r24,0x2e
/* epilogue start */
	ret
	.size	rcv_spi, .-rcv_spi
	.type	xmit_spi, @function
xmit_spi:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	out 0x2e,r24
.L12:
	in __tmp_reg__,0x2d
	sbrs __tmp_reg__,7
	rjmp .L12
/* epilogue start */
	ret
	.size	xmit_spi, .-xmit_spi
	.type	send_cmd, @function
send_cmd:
	push r15
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 5 */
.L__stack_usage = 5
	mov r28,r24
	mov r29,r20
	mov r17,r21
	mov r16,r22
	mov r15,r23
	sbrs r24,7
	rjmp .L15
	ldi r20,0
	ldi r21,0
	movw r22,r20
	ldi r24,lo8(119)
	rcall send_cmd
	cpi r24,lo8(2)
	brsh .L14
	andi r28,lo8(127)
.L15:
	sbi 0xb,6
	rcall rcv_spi
	cbi 0xb,6
	rcall rcv_spi
	mov r24,r28
	rcall xmit_spi
	mov r24,r15
	rcall xmit_spi
	mov r24,r16
	rcall xmit_spi
	mov r24,r17
	rcall xmit_spi
	mov r24,r29
	rcall xmit_spi
	ldi r24,lo8(-107)
	cpi r28,lo8(64)
	breq .L17
	ldi r24,lo8(-121)
	cpi r28,lo8(72)
	breq .L17
	ldi r24,lo8(-111)
	cpi r28,lo8(123)
	breq .L17
	ldi r24,lo8(1)
.L17:
	rcall xmit_spi
	ldi r28,lo8(10)
.L18:
	rcall rcv_spi
	sbrs r24,7
	rjmp .L14
	subi r28,lo8(-(-1))
	brne .L18
.L14:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(5)
	jmp __epilogue_restores__ + ((18 - 5) * 2)
	.size	send_cmd, .-send_cmd
	.type	scan_dir_sector, @function
scan_dir_sector:
	push r12
	push r13
	push r14
	push r15
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 6 */
.L__stack_usage = 6
	movw r28,r24
	ldi r26,lo8(rcproam_vm_ram_tiles)
	ldi r27,hi8(rcproam_vm_ram_tiles)
.L28:
	ld r24,X
	tst r24
	brne .+2
	rjmp .L31
	cpi r24,lo8(-27)
	brne .+2
	rjmp .L25
	cpi r24,lo8(5)
	brne .+2
	rjmp .L25
	adiw r26,11
	ld r24,X
	sbiw r26,11
	cpi r24,lo8(15)
	brne .+2
	rjmp .L25
	andi r24,lo8(24)
	breq .+2
	rjmp .L25
	ldi r22,lo8(self_name)
	ldi r23,hi8(self_name)
	movw r18,r26
	subi r18,-11
	sbci r19,-1
	movw r24,r26
.L26:
	movw r30,r24
	ld r21,Z+
	movw r24,r30
	movw r30,r22
/* #APP */
 ;  146 "../audio/jnb_bootfs.c" 1
	lpm r20, Z
	
 ;  0 "" 2
/* #NOAPP */
	cpse r21,r20
	rjmp .L25
	subi r22,-1
	sbci r23,-1
	cp r24,r18
	cpc r25,r19
	brne .L26
	adiw r26,26
	ld r20,X+
	ld r21,X
	sbiw r26,26+1
	ldi r23,0
	ldi r22,0
	ldd r24,Y+28
	cpi r24,lo8(32)
	brne .L30
	adiw r26,20
	ld r12,X+
	ld r13,X
	sbiw r26,20+1
	mov r15,__zero_reg__
	mov r14,__zero_reg__
	movw r14,r12
	clr r13
	clr r12
	or r20,r12
	or r21,r13
	or r22,r14
	or r23,r15
.L30:
	andi r23,15
	cpi r20,2
	cpc r21,__zero_reg__
	cpc r22,__zero_reg__
	cpc r23,__zero_reg__
	brlo .L25
	std Y+16,r20
	std Y+17,r21
	std Y+18,r22
	std Y+19,r23
	std Y+27,__zero_reg__
	movw r18,r20
	movw r20,r22
	subi r18,2
	sbc r19,__zero_reg__
	sbc r20,__zero_reg__
	sbc r21,__zero_reg__
	ldd r26,Y+26
	ldi r27,0
	call __muluhisi3
	ldd r12,Y+4
	ldd r13,Y+5
	ldd r14,Y+6
	ldd r15,Y+7
	add r12,r22
	adc r13,r23
	adc r14,r24
	adc r15,r25
	std Y+20,r12
	std Y+21,r13
	std Y+22,r14
	std Y+23,r15
	ldi r24,lo8(1)
.L23:
/* epilogue start */
	pop r29
	pop r28
	pop r15
	pop r14
	pop r13
	pop r12
	ret
.L25:
	adiw r26,32
	ldi r31,hi8(rcproam_vm_ram_tiles+512)
	cpi r26,lo8(rcproam_vm_ram_tiles+512)
	cpc r27,r31
	breq .+2
	rjmp .L28
	ldi r24,0
	rjmp .L23
.L31:
	ldi r24,lo8(2)
	rjmp .L23
	.size	scan_dir_sector, .-scan_dir_sector
	.type	rd32, @function
rd32:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	ld r22,Z
	ldd r23,Z+1
	ldd r24,Z+2
	ldd r25,Z+3
/* epilogue start */
	ret
	.size	rd32, .-rd32
	.global JnbNetFree
	.section	.text.unlikely,"ax",@progbits
	.text
	.global JnbNetTime
	.section	.rodata.str1.1,"aMS",@progbits,1
.LC0:
	.string	"JNBBOT01"
	.text
.global	M18BootFsSharedSpiIdle
	.type	M18BootFsSharedSpiIdle, @function
M18BootFsSharedSpiIdle:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sbi 0x2,4
	sbi 0xb,6
	sbi 0x1,4
	sbi 0xa,6
	in r24,0x2d
	in r24,0x2e
/* epilogue start */
	ret
	.size	M18BootFsSharedSpiIdle, .-M18BootFsSharedSpiIdle
.global	M18BootFsSpiRamEarlySetup
	.type	M18BootFsSpiRamEarlySetup, @function
M18BootFsSpiRamEarlySetup:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	rcall M18BootFsSharedSpiIdle
	in r24,0x4
	ori r24,lo8(-96)
	out 0x4,r24
	cbi 0x4,6
	ldi r24,lo8(80)
	out 0x2c,r24
	ldi r24,lo8(1)
	out 0x2d,r24
/* epilogue start */
	ret
	.size	M18BootFsSpiRamEarlySetup, .-M18BootFsSpiRamEarlySetup
	.type	read_lba, @function
read_lba:
	ldi r27,0
	ldi r26,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 13) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 13 */
.L__stack_usage = 13
	movw r12,r22
	movw r14,r24
	movw r8,r22
	movw r10,r24
	ldi r24,9
	1:
	lsl r8
	rol r9
	rol r10
	rol r11
	dec r24
	brne 1b
	ldi r25,lo8(3)
	mov r7,r25
	ldi r16,lo8(rcproam_vm_ram_tiles)
	ldi r17,hi8(rcproam_vm_ram_tiles)
.L248:
	rcall M18BootFsSharedSpiIdle
	lds r24,CardType
	movw r20,r8
	movw r22,r10
	sbrs r24,3
	rjmp .L238
	movw r20,r12
	movw r22,r14
.L238:
	ldi r24,lo8(81)
	rcall send_cmd
	ldi r28,lo8(64)
	ldi r29,lo8(-100)
	tst r24
	breq .L239
.L242:
	ldi r28,lo8(1)
	ldi r29,0
.L240:
	sbi 0xb,6
	rcall rcv_spi
	or r28,r29
	brne .L246
	rcall M18BootFsSharedSpiIdle
	rcall M18BootFsSpiRamEarlySetup
	ldi r24,0
.L237:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(13)
	jmp __epilogue_restores__ + ((18 - 13) * 2)
.L239:
	rcall rcv_spi
	cpi r24,lo8(-1)
	brne .L241
	sbiw r28,1
	brne .L239
	rjmp .L242
.L241:
	cpi r24,lo8(-2)
	brne .L242
	cp r16,__zero_reg__
	cpc r17,__zero_reg__
	breq .L251
	ldi r28,lo8(rcproam_vm_ram_tiles)
	ldi r29,hi8(rcproam_vm_ram_tiles)
.L244:
	rcall rcv_spi
	st Y+,r24
	ldi r24,hi8(rcproam_vm_ram_tiles+512)
	cpi r28,lo8(rcproam_vm_ram_tiles+512)
	cpc r29,r24
	brne .L244
.L245:
	rcall rcv_spi
	rcall rcv_spi
	ldi r29,0
	ldi r28,0
	rjmp .L240
.L251:
	ldi r28,0
	ldi r29,lo8(2)
.L243:
	rcall rcv_spi
	rcall xmit_spi
	sbiw r28,1
	brne .L243
	rjmp .L245
.L246:
	dec r7
	cpse r7,__zero_reg__
	rjmp .L248
	rcall M18BootFsSharedSpiIdle
	rcall M18BootFsSpiRamEarlySetup
	ldi r24,lo8(1)
	rjmp .L237
	.size	read_lba, .-read_lba
.global	M18FSReadSector
	.type	M18FSReadSector, @function
M18FSReadSector:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r30,r24
	ldd r22,Z+20
	ldd r23,Z+21
	ldd r24,Z+22
	ldd r25,Z+23
	cp r22,__zero_reg__
	cpc r23,__zero_reg__
	cpc r24,__zero_reg__
	cpc r25,__zero_reg__
	breq .L259
	rcall read_lba
	ldi r25,lo8(1)
	cpse r24,__zero_reg__
	rjmp .L258
	ldi r25,0
.L258:
	mov r24,r25
	ret
.L259:
	ldi r24,lo8(1)
/* epilogue start */
	ret
	.size	M18FSReadSector, .-M18FSReadSector
.global	M18BootFsMount
	.type	M18BootFsMount, @function
M18BootFsMount:
	ldi r26,lo8(12)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 17) * 2)
1:
/* prologue: function */
/* frame size = 12 */
/* stack size = 29 */
.L__stack_usage = 29
	movw r16,r24
	rcall M18BootFsSharedSpiIdle
	sbi 0x5,5
	in r24,0x4
	ori r24,lo8(-96)
	out 0x4,r24
	sbi 0xb,6
	sbi 0xa,6
	ldi r24,lo8(83)
	out 0x2c,r24
	out 0x2d,__zero_reg__
	sbi 0xb,6
	ldi r21,lo8(100)
	mov r15,r21
.L261:
	rcall rcv_spi
	dec r15
	cpse r15,__zero_reg__
	rjmp .L261
	ldi r20,0
	ldi r21,0
	movw r22,r20
	ldi r24,lo8(64)
	rcall send_cmd
	mov r15,r24
	ldi r18,lo8(1)
	cpse r24,r18
	rjmp .L262
	ldi r20,0
	ldi r21,0
	movw r22,r20
	ldi r24,lo8(123)
	rcall send_cmd
	ldi r20,lo8(-86)
	ldi r21,lo8(1)
	ldi r22,0
	ldi r23,0
	ldi r24,lo8(72)
	rcall send_cmd
	cpi r24,lo8(1)
	breq .+2
	rjmp .L263
	movw r20,r28
	subi r20,-1
	sbci r21,-1
	movw r12,r20
	movw r10,r28
	ldi r21,5
	add r10,r21
	adc r11,__zero_reg__
	movw r14,r12
.L264:
	rcall rcv_spi
	movw r26,r14
	st X+,r24
	movw r14,r26
	cp r10,r26
	cpc r11,r27
	brne .L264
	ldd r24,Y+3
	cpi r24,lo8(1)
	brne .L262
	ldd r24,Y+4
	cpi r24,lo8(-86)
	brne .L262
	ldi r20,lo8(16)
	mov r10,r20
	ldi r20,lo8(39)
	mov r11,r20
.L265:
	ldi r20,0
	ldi r21,0
	ldi r22,0
	ldi r23,lo8(64)
	ldi r24,lo8(-23)
	rcall send_cmd
	cpse r24,__zero_reg__
	rjmp .L266
	ldi r20,0
	ldi r21,0
	movw r22,r20
	ldi r24,lo8(122)
	rcall send_cmd
	cpse r24,__zero_reg__
	rjmp .L262
.L268:
	rcall rcv_spi
	movw r30,r12
	st Z+,r24
	movw r12,r30
	cp r14,r30
	cpc r15,r31
	brne .L268
	ldd r24,Y+1
	ldi r19,lo8(12)
	mov r15,r19
	sbrc r24,6
	rjmp .L269
	ldi r26,lo8(4)
	mov r15,r26
	rjmp .L269
.L266:
	ldi r24,lo8(100)
	ldi r25,0
	call WaitUs
	ldi r27,1
	sub r10,r27
	sbc r11,__zero_reg__
	brne .L265
.L262:
	mov r15,__zero_reg__
.L269:
	sts CardType,r15
	sbi 0xb,6
	rcall rcv_spi
	ldi r24,lo8(80)
	out 0x2c,r24
	ldi r24,lo8(1)
	out 0x2d,r24
	cpse r15,__zero_reg__
	rjmp .L274
.L330:
	ldi r24,0
	rjmp .L260
.L263:
	ldi r20,0
	ldi r21,0
	movw r22,r20
	ldi r24,lo8(-23)
	rcall send_cmd
	cpi r24,lo8(2)
	brsh .L294
	ldi r25,lo8(2)
	mov r15,r25
	ldi r18,lo8(-23)
	mov r14,r18
.L270:
	ldi r27,lo8(16)
	mov r12,r27
	ldi r27,lo8(39)
	mov r13,r27
.L271:
	ldi r20,0
	ldi r21,0
	movw r22,r20
	mov r24,r14
	rcall send_cmd
	cpse r24,__zero_reg__
	rjmp .L272
	ldi r20,0
	ldi r21,lo8(2)
	ldi r22,0
	ldi r23,0
	ldi r24,lo8(80)
	rcall send_cmd
	cpse r24,__zero_reg__
	rjmp .L262
	rjmp .L269
.L294:
	ldi r24,lo8(65)
	mov r14,r24
	rjmp .L270
.L272:
	ldi r24,lo8(100)
	ldi r25,0
	call WaitUs
	ldi r31,1
	sub r12,r31
	sbc r13,__zero_reg__
	brne .L271
	rjmp .L262
.L274:
	ldi r22,0
	ldi r23,0
	movw r24,r22
	rcall read_lba
	cpse r24,__zero_reg__
	rjmp .L330
	rcall valid_bpb.constprop.1
	cpse r24,__zero_reg__
	rjmp .L295
	ldi r31,lo8(rcproam_vm_ram_tiles+454)
	mov r10,r31
	ldi r31,hi8(rcproam_vm_ram_tiles+454)
	mov r11,r31
.L280:
	movw r24,r10
	rcall rd32
	movw r12,r22
	movw r14,r24
	movw r30,r10
	sbiw r30,4
	ld r24,Z
	tst r24
	breq .L278
	cp r12,__zero_reg__
	cpc r13,__zero_reg__
	cpc r14,__zero_reg__
	cpc r15,__zero_reg__
	brne .L279
.L278:
	ldi r18,16
	add r10,r18
	adc r11,__zero_reg__
	ldi r19,lo8(rcproam_vm_ram_tiles+518)
	cp r10,r19
	ldi r19,hi8(rcproam_vm_ram_tiles+518)
	cpc r11,r19
	brne .L280
	rjmp .L330
.L295:
	mov r12,__zero_reg__
	mov r13,__zero_reg__
	movw r14,r12
	rjmp .L277
.L285:
	lsr r7
	ror r6
	ror r5
	ror r4
	lsr r24
	rjmp .L284
.L279:
	movw r24,r14
	movw r22,r12
	rcall read_lba
	cpse r24,__zero_reg__
	rjmp .L330
	rcall valid_bpb.constprop.1
	tst r24
	brne .+2
	rjmp .L330
.L277:
	lds r8,rcproam_vm_ram_tiles+22
	lds r9,rcproam_vm_ram_tiles+22+1
	mov r11,__zero_reg__
	mov r10,__zero_reg__
	cp r8,__zero_reg__
	cpc r9,__zero_reg__
	brne .L282
	ldi r24,lo8(rcproam_vm_ram_tiles+36)
	ldi r25,hi8(rcproam_vm_ram_tiles+36)
	rcall rd32
	movw r8,r22
	movw r10,r24
.L282:
	lds r4,rcproam_vm_ram_tiles+19
	lds r5,rcproam_vm_ram_tiles+19+1
	cp r4,__zero_reg__
	cpc r5,__zero_reg__
	breq .+2
	rjmp .L283
	ldi r24,lo8(rcproam_vm_ram_tiles+32)
	ldi r25,hi8(rcproam_vm_ram_tiles+32)
	rcall rd32
	movw r4,r22
	movw r6,r24
	cp r8,__zero_reg__
	cpc r9,__zero_reg__
	cpc r10,__zero_reg__
	cpc r11,__zero_reg__
	brne .+2
	rjmp .L330
	cp r4,__zero_reg__
	cpc r5,__zero_reg__
	cpc r6,__zero_reg__
	cpc r7,__zero_reg__
	brne .+2
	rjmp .L330
.L291:
	lds r3,rcproam_vm_ram_tiles+13
	lds r18,rcproam_vm_ram_tiles+16
	lds r24,rcproam_vm_ram_tiles+17
	lds r25,rcproam_vm_ram_tiles+17+1
	ldi r27,0
	ldi r26,0
	ldi r19,5
	1:
	lsl r24
	rol r25
	rol r26
	rol r27
	dec r19
	brne 1b
	subi r24,1
	sbci r25,-2
	sbci r26,-1
	sbci r27,-1
	movw r20,r24
	movw r22,r26
	ldi r30,9
	1:
	lsr r23
	ror r22
	ror r21
	ror r20
	dec r30
	brne 1b
	std Y+5,r20
	std Y+6,r21
	std Y+7,r22
	std Y+8,r23
	lds r24,rcproam_vm_ram_tiles+14
	lds r25,rcproam_vm_ram_tiles+14+1
	movw r22,r14
	movw r20,r12
	add r20,r24
	adc r21,r25
	adc r22,__zero_reg__
	adc r23,__zero_reg__
	std Y+9,r20
	std Y+10,r21
	std Y+11,r22
	std Y+12,r23
	movw r26,r16
	st X+,r20
	st X+,r21
	st X+,r22
	st X,r23
	sbiw r26,3
	mov r26,r18
	ldi r27,0
	movw r20,r10
	movw r18,r8
	call __muluhisi3
	ldd r18,Y+9
	ldd r19,Y+10
	ldd r20,Y+11
	ldd r21,Y+12
	add r18,r22
	adc r19,r23
	adc r20,r24
	adc r21,r25
	movw r26,r20
	movw r24,r18
	movw r30,r16
	std Z+8,r24
	std Z+9,r25
	std Z+10,r26
	std Z+11,r27
	ldd r18,Y+5
	ldd r19,Y+6
	ldd r20,Y+7
	ldd r21,Y+8
	add r24,r18
	adc r25,r19
	adc r26,r20
	adc r27,r21
	std Z+4,r24
	std Z+5,r25
	std Z+6,r26
	std Z+7,r27
	sub r12,r24
	sbc r13,r25
	sbc r14,r26
	sbc r15,r27
	add r4,r12
	adc r5,r13
	adc r6,r14
	adc r7,r15
	mov r24,r3
.L284:
	cpi r24,lo8(2)
	brlo .+2
	rjmp .L285
	ldi r31,-11
	cp r4,r31
	ldi r31,15
	cpc r5,r31
	cpc r6,__zero_reg__
	cpc r7,__zero_reg__
	brsh .+2
	rjmp .L330
	ldi r25,lo8(16)
	mov r15,r25
	ldi r18,-11
	cp r4,r18
	ldi r18,-1
	cpc r5,r18
	cpc r6,__zero_reg__
	cpc r7,__zero_reg__
	brlo .L286
	ldi r24,lo8(32)
	mov r15,r24
.L286:
	movw r26,r16
	adiw r26,28
	st X,r15
	sbiw r26,28
	adiw r26,26
	st X,r3
	sbiw r26,26
	ldd r30,Y+5
	ldd r31,Y+6
	adiw r26,24+1
	st X,r31
	st -X,r30
	sbiw r26,24
	ldi r31,lo8(32)
	ldi r20,0
	ldi r21,0
	movw r22,r20
	cpse r15,r31
	rjmp .L287
	ldi r24,lo8(rcproam_vm_ram_tiles+44)
	ldi r25,hi8(rcproam_vm_ram_tiles+44)
	rcall rd32
	movw r20,r22
	movw r22,r24
	andi r23,15
.L287:
	movw r26,r16
	adiw r26,12
	st X+,r20
	st X+,r21
	st X+,r22
	st X,r23
	sbiw r26,12+3
	movw r30,r16
	std Z+16,__zero_reg__
	std Z+17,__zero_reg__
	std Z+18,__zero_reg__
	std Z+19,__zero_reg__
	adiw r26,20
	st X+,__zero_reg__
	st X+,__zero_reg__
	st X+,__zero_reg__
	st X,__zero_reg__
	sbiw r26,20+3
	adiw r26,27
	st X,__zero_reg__
	ldi r27,lo8(16)
	ldi r24,lo8(1)
	cp r15,r27
	breq .L260
	cpi r20,2
	cpc r21,__zero_reg__
	cpc r22,__zero_reg__
	cpc r23,__zero_reg__
	brsh .+2
	rjmp .L330
.L260:
/* epilogue start */
	adiw r28,12
	ldi r30, lo8(17)
	jmp __epilogue_restores__ + ((18 - 17) * 2)
.L283:
	cp r8,__zero_reg__
	cpc r9,__zero_reg__
	cpc r10,__zero_reg__
	cpc r11,__zero_reg__
	brne .+2
	rjmp .L330
	mov r7,__zero_reg__
	mov r6,__zero_reg__
	rjmp .L291
	.size	M18BootFsMount, .-M18BootFsMount
	.type	fat_next, @function
fat_next:
	ldi r27,0
	ldi r26,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 8) * 2)
1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 8 */
.L__stack_usage = 8
	movw r28,r24
	ldd r24,Y+28
	movw r12,r20
	movw r14,r22
	cpi r24,lo8(16)
	brne .L332
	lsl r12
	rol r13
	rol r14
	rol r15
.L333:
	ld r16,Y
	ldd r17,Y+1
	ldd r18,Y+2
	ldd r19,Y+3
	movw r24,r14
	movw r22,r12
	ldi r20,9
	1:
	lsr r25
	ror r24
	ror r23
	ror r22
	dec r20
	brne 1b
	add r22,r16
	adc r23,r17
	adc r24,r18
	adc r25,r19
	rcall read_lba
	cpse r24,__zero_reg__
	rjmp .L336
	movw r24,r12
	andi r25,1
	subi r24,lo8(-(rcproam_vm_ram_tiles))
	sbci r25,hi8(-(rcproam_vm_ram_tiles))
	ldd r18,Y+28
	cpi r18,lo8(16)
	brne .L335
	movw r30,r24
	ld r22,Z
	ldd r23,Z+1
	ldi r25,0
	ldi r24,0
	movw r12,r22
	movw r14,r24
	ldi r31,2
	sub r12,r31
	sbc r13,__zero_reg__
	sbc r14,__zero_reg__
	sbc r15,__zero_reg__
	ldi r18,-10
	cp r12,r18
	ldi r18,-1
	cpc r13,r18
	cpc r14,__zero_reg__
	cpc r15,__zero_reg__
	brlo .L331
.L336:
	ldi r22,0
	ldi r23,0
	movw r24,r22
	rjmp .L331
.L332:
	ldi r21,2
	1:
	lsl r12
	rol r13
	rol r14
	rol r15
	dec r21
	brne 1b
	rjmp .L333
.L335:
	rcall rd32
	andi r25,15
	movw r12,r22
	movw r14,r24
	ldi r30,2
	sub r12,r30
	sbc r13,__zero_reg__
	sbc r14,__zero_reg__
	sbc r15,__zero_reg__
	ldi r31,-10
	cp r12,r31
	ldi r31,-1
	cpc r13,r31
	cpc r14,r31
	ldi r31,15
	cpc r15,r31
	brsh .L336
.L331:
/* epilogue start */
	in r28,__SP_L__
	in r29,__SP_H__
	ldi r30, lo8(8)
	jmp __epilogue_restores__ + ((18 - 8) * 2)
	.size	fat_next, .-fat_next
.global	M18FSNextSector
	.type	M18FSNextSector, @function
M18FSNextSector:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r28,r24
	ldd r24,Y+27
	subi r24,lo8(-(1))
	ldd r25,Y+26
	cp r24,r25
	brsh .L338
	std Y+27,r24
	ldd r24,Y+20
	ldd r25,Y+21
	ldd r26,Y+22
	ldd r27,Y+23
	adiw r24,1
	adc r26,__zero_reg__
	adc r27,__zero_reg__
	std Y+20,r24
	std Y+21,r25
	std Y+22,r26
	std Y+23,r27
.L341:
	ldi r24,0
.L337:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
.L338:
	ldd r20,Y+16
	ldd r21,Y+17
	ldd r22,Y+18
	ldd r23,Y+19
	movw r24,r28
	rcall fat_next
	cpi r22,2
	cpc r23,__zero_reg__
	cpc r24,__zero_reg__
	cpc r25,__zero_reg__
	brlo .L340
	std Y+16,r22
	std Y+17,r23
	std Y+18,r24
	std Y+19,r25
	std Y+27,__zero_reg__
	movw r18,r22
	movw r20,r24
	subi r18,2
	sbc r19,__zero_reg__
	sbc r20,__zero_reg__
	sbc r21,__zero_reg__
	ldd r26,Y+26
	ldi r27,0
	call __muluhisi3
	ldd r16,Y+4
	ldd r17,Y+5
	ldd r18,Y+6
	ldd r19,Y+7
	add r16,r22
	adc r17,r23
	adc r18,r24
	adc r19,r25
	std Y+20,r16
	std Y+21,r17
	std Y+22,r18
	std Y+23,r19
	rjmp .L341
.L340:
	ldi r24,lo8(1)
	rjmp .L337
	.size	M18FSNextSector, .-M18FSNextSector
.global	M18BootFsSkipSectors
	.type	M18BootFsSkipSectors, @function
M18BootFsSkipSectors:
	push r16
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	movw r16,r24
	movw r28,r22
.L343:
	sbiw r28,0
	brne .L345
	ldi r24,lo8(1)
.L342:
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	ret
.L345:
	movw r24,r16
	rcall M18FSNextSector
	sbiw r28,1
	tst r24
	breq .L343
	ldi r24,0
	rjmp .L342
	.size	M18BootFsSkipSectors, .-M18BootFsSkipSectors
.global	M18BootFsOpenSelf
	.type	M18BootFsOpenSelf, @function
M18BootFsOpenSelf:
	push r8
	push r9
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r17
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 11 */
.L__stack_usage = 11
	movw r28,r24
	ldd r24,Y+28
	cpi r24,lo8(16)
	brne .L369
	mov r15,__zero_reg__
	mov r14,__zero_reg__
	rjmp .L348
.L350:
	movw r24,r28
	rcall scan_dir_sector
	tst r24
	breq .L352
.L371:
	ldi r25,lo8(1)
	cpi r24,lo8(1)
	brne .L370
.L347:
	mov r24,r25
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	pop r9
	pop r8
	ret
.L352:
	ldi r24,-1
	sub r14,r24
	sbc r15,r24
.L348:
	ldd r24,Y+24
	ldd r25,Y+25
	cp r14,r24
	cpc r15,r25
	brsh .L370
	ldd r22,Y+8
	ldd r23,Y+9
	ldd r24,Y+10
	ldd r25,Y+11
	add r22,r14
	adc r23,r15
	adc r24,__zero_reg__
	adc r25,__zero_reg__
	rcall read_lba
	tst r24
	breq .L350
.L370:
	ldi r25,0
	rjmp .L347
.L369:
	ldd r12,Y+12
	ldd r13,Y+13
	ldd r14,Y+14
	ldd r15,Y+15
.L356:
	ldi r24,2
	cp r12,r24
	cpc r13,__zero_reg__
	cpc r14,__zero_reg__
	cpc r15,__zero_reg__
	brlo .L370
	ldd r26,Y+26
	ldi r27,0
	movw r20,r14
	movw r18,r12
	subi r18,2
	sbc r19,__zero_reg__
	sbc r20,__zero_reg__
	sbc r21,__zero_reg__
	call __muluhisi3
	ldd r8,Y+4
	ldd r9,Y+5
	ldd r10,Y+6
	ldd r11,Y+7
	add r8,r22
	adc r9,r23
	adc r10,r24
	adc r11,r25
	ldi r17,0
.L357:
	ldd r24,Y+26
	cp r17,r24
	brlo .L360
	movw r22,r14
	movw r20,r12
	movw r24,r28
	rcall fat_next
	movw r12,r22
	movw r14,r24
	rjmp .L356
.L360:
	movw r24,r10
	movw r22,r8
	add r22,r17
	adc r23,__zero_reg__
	adc r24,__zero_reg__
	adc r25,__zero_reg__
	rcall read_lba
	cpse r24,__zero_reg__
	rjmp .L370
	movw r24,r28
	rcall scan_dir_sector
	cpse r24,__zero_reg__
	rjmp .L371
	subi r17,lo8(-(1))
	rjmp .L357
	.size	M18BootFsOpenSelf, .-M18BootFsOpenSelf
.global	JnbUzeNet_Field
.global	JnbUzeNet_Title
.global	JnbUzeNet_Service
.global	JnbUzeNet_Pump
.include "../kernel/uart_tx.s"
.include "../kernel/startup.s"
	.section	.rodata
	.type	debug_port1, @object
	.size	debug_port1, 2
debug_port1:
	.word	57
	.type	debug_port2, @object
	.size	debug_port2, 2
debug_port2:
	.word	58
	.local	prng_state.1904
	.comm	prng_state.1904,2,1
	.local	tokenWait
	.comm	tokenWait,1,1
	.section	.progmem.data,"a",@progbits
.include "../kernel/io_table.inc"
	.comm	uart_tx_buf,64,1
	.comm	uart_tx_head,1,1
	.comm	uart_tx_tail,1,1
	.global um_session_reusable
	.comm	um_session_reusable,1,1
	.comm	jnb_un_active,1,1
	.comm	uart_rx_buf,64,1
	.comm	uart_rx_tail,1,1
	.comm	uart_rx_head,1,1
	.comm	jnb_un_network_mask,1,1
	.comm	jnb_un_local_mask,1,1
	.comm	jnb_un_stage,1,1
	.local	CardType
	.comm	CardType,1,1
	.section	.progmem.data,"a",@progbits
	.type	self_name, @object
	.size	self_name, 11
self_name:
	.byte	74
	.byte	85
	.byte	77
	.byte	80
	.byte	78
	.byte	66
	.byte	77
	.byte	80
	.byte	85
	.byte	90
	.byte	69
.global __do_copy_data
.global __do_clear_bss
