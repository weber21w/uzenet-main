/* Hand-optimized stage_cache.o routines:
 *   ArcadeStageCacheInit, ArcadeStageCacheRead, ArcadeStageCacheWrite.
 * Single saved byte register (high byte of 1024-byte-aligned SPI RAM slot). */

	.section .text.ArcadeStageCacheInit,"ax",@progbits
.global ArcadeStageCacheInit
	.type ArcadeStageCacheInit,@function
ArcadeStageCacheInit:
	push r28
	sts arcade_cache_lookup,r1
	sts arcade_spiram_ready,r1
	rcall .L_sd_idle
	rcall SpiRamInitGetSize
	sts arcade_spiram_banks,r24
	cpi r24,2
	brlo .L_sci_ret
	ldi r20,89
	clr r24
	rcall .L_sci_wr_fe
	ldi r20,90
	ldi r24,1
	rcall .L_sci_wr_fe
	clr r24
	rcall .L_sci_rd_fe
	cpi r24,89
	brne .L_sci_ret
	ldi r24,1
	rcall .L_sci_rd_fe
	cpi r24,90
	brne .L_sci_ret
	ldi r28,3
1:
	clr r20
	ldi r22,0xf0
	mov r23,r28
	clr r24
	rcall SpiRamWriteU8
	subi r28,lo8(-4)
	cpi r28,63
	brne 1b
	ldi r24,1
	sts arcade_spiram_ready,r24
.L_sci_ret:
	pop r28
	ret
.L_sci_wr_fe:
	ldi r22,0xfe
	ldi r23,0xff
	rjmp SpiRamWriteU8
.L_sci_rd_fe:
	ldi r22,0xfe
	ldi r23,0xff
	rjmp SpiRamReadU8
/* Compact hardware-accurate SD idle/deselect (~66 B) before probing SPI RAM. */
.L_sd_idle:
	sbi 0x05,7                   /* PORTB SCK/MOSI/MISO pullup */
	sbi 0x05,5
	sbi 0x05,6
	sbi 0x04,7                   /* DDRB SCK/MOSI out */
	sbi 0x04,5
	sbi 0x0b,6                   /* PORTD SD_CS high */
	sbi 0x0a,6                   /* DDRD SD_CS out */
	ldi r30,0
	ldi r31,0x20
1:
	sbiw r30,1
	brne 1b
	ldi r24,0x53                 /* SPCR slow SPI Master */
	out 0x2c,r24
	ldi r25,10                   /* 80 dummy clocks with CS high */
2:
	rcall .L_sd_ff
	dec r25
	brne 2b
	ldi r19,32                   /* CMD0 up to 32 tries */
3:
	ldi r24,0x40
	rcall .L_sd_cmd
	cpi r24,1
	breq 4f
	dec r19
	brne 3b
	rjmp 6f
4:
	ldi r19,255                  /* CMD1 up to 255 tries */
5:
	ldi r24,0x41
	rcall .L_sd_cmd
	tst r24
	breq 6f
	dec r19
	brne 5b
6:
	cbi 0x05,6                   /* release MISO pullup */
	sbi 0x0b,6                   /* SD_CS high */
	rcall .L_sd_ff
	ldi r24,0x50                 /* fast SPI Master */
	out 0x2c,r24
	ldi r24,1                    /* SPI2X */
	out 0x2d,r24
	ret
.L_sd_cmd:
	cbi 0x0b,6                   /* SD_CS low */
	rcall .L_sd_tx               /* cmd byte */
	ldi r25,4
7:
	clr r24
	rcall .L_sd_tx               /* 4 zero arg bytes */
	dec r25
	brne 7b
	ldi r24,0x95                 /* CMD0 CRC */
	rcall .L_sd_tx
	ldi r25,16                   /* poll R1 response */
8:
	rcall .L_sd_ff
	sbrs r24,7
	rjmp 9f
	dec r25
	brne 8b
9:
	sbi 0x0b,6                   /* SD_CS high */
	mov r25,r24
	rcall .L_sd_ff
	mov r24,r25
	ret
.L_sd_ff:
	ldi r24,0xff
.L_sd_tx:
	out 0x2e,r24
10:
	in r0,0x2d
	sbrs r0,7
	rjmp 10b
	in r24,0x2e
	ret
	.size ArcadeStageCacheInit,.-ArcadeStageCacheInit

	.section .text.ArcadeStageCacheRead,"ax",@progbits
.global ArcadeStageCacheRead
	.type ArcadeStageCacheRead,@function
ArcadeStageCacheRead:
	sts arcade_cache_lookup,r1
	lds r25,arcade_spiram_ready
	tst r25
	breq .L_scr_zero
	tst r24
	breq .L_scr_zero
	push r28
	rcall .L_sc_slot
	rcall SpiRamReadU8
	cpi r24,0xa7
	breq 1f
	ldi r24,1
	sts arcade_cache_lookup,r24
	pop r28
.L_scr_zero:
	clr r24
	ret
1:
	rcall .L_sc_buf
	rcall SpiRamReadInto
	ldi r24,2
	sts arcade_cache_lookup,r24
	ldi r24,1
	pop r28
	ret
.L_sc_slot:
	rcall ArcadeRoundIndex
	lsl r24
	lsl r24
	mov r28,r24
.L_sc_tag_addr:
	ldi r22,0xf0
	mov r23,r28
	subi r23,lo8(-3)
	clr r24
	ret
.L_sc_buf:
	ldi r18,lo8(1008)
	ldi r19,hi8(1008)
	ldi r20,lo8(vram)
	ldi r21,hi8(vram)
	clr r22
	mov r23,r28
	clr r24
	ret
	.size ArcadeStageCacheRead,.-ArcadeStageCacheRead

	.section .text.ArcadeStageCacheWrite,"ax",@progbits
.global ArcadeStageCacheWrite
	.type ArcadeStageCacheWrite,@function
ArcadeStageCacheWrite:
	lds r25,arcade_spiram_ready
	tst r25
	breq .L_scw_ret
	tst r24
	breq .L_scw_ret
	push r28
	rcall .L_sc_slot
	rcall .L_sc_buf
	rcall SpiRamWriteFrom
	ldi r20,0xa7
	rcall .L_sc_tag_addr
	pop r28
	rjmp SpiRamWriteU8
.L_scw_ret:
	ret
	.size ArcadeStageCacheWrite,.-ArcadeStageCacheWrite
