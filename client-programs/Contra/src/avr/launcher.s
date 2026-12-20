	.file	"launcher.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.section	.text.text_row,"ax",@progbits
	.type	text_row, @function
text_row:
	push r16
	push r17
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 3 */
.L__stack_usage = 3
	cp r24,r22
	brsh .+2
	rjmp .L1
	mov r30,r22
	ldi r31,0
	adiw r30,6
	mov r26,r24
	ldi r27,0
	cp r30,r26
	cpc r31,r27
	brge .+2
	rjmp .L1
	sub r24,r22
	tst r18
	breq .L4
	ldi r25,lo8(-18)
	sts work+1,r25
.L4:
	ldi r26,lo8(1)
	ldi r27,0
	rjmp 2f
	1:
	lsl r26
	rol r27
	2:
	dec r24
	brpl 1b
	movw r22,r20
	ldi r20,lo8(8)
	ldi r21,0
.L7:
	movw r30,r22
/* #APP */
 ;  30 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/launcher/launcher.c" 1
	lpm r24, Z
	
 ;  0 "" 2
/* #NOAPP */
	tst r24
	breq .L1
	ldi r18,lo8(-65)
	add r18,r24
	cpi r18,lo8(26)
	brlo .L5
	ldi r25,lo8(-48)
	add r25,r24
	cpi r25,lo8(10)
	brlo .L6
.L11:
	subi r22,-1
	sbci r23,-1
	subi r20,-6
	sbci r21,-1
	cpi r20,122
	cpc r21,__zero_reg__
	brne .L7
	rjmp .L1
.L6:
	ldi r18,lo8(-22)
	add r18,r24
.L5:
	ldi r31,lo8(5)
	mul r18,r31
	movw r18,r0
	clr __zero_reg__
	ldi r24,0
	ldi r25,0
.L10:
	movw r30,r18
	add r30,r24
	adc r31,r25
	subi r30,lo8(-(menu_font))
	sbci r31,hi8(-(menu_font))
/* #APP */
 ;  33 "/home/datastream/dev/uzebox-master/demos/Contra/split/src/launcher/launcher.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	ldi r31,0
	and r30,r26
	and r31,r27
	or r30,r31
	breq .L8
	movw r16,r20
	add r16,r24
	adc r17,r25
	movw r30,r16
	asr r31
	ror r30
	subi r30,lo8(-(work))
	sbci r31,hi8(-(work))
	ld r17,Z
	sbrc r16,0
	rjmp .L12
	ldi r28,lo8(-32)
	rjmp .L9
.L12:
	ldi r28,lo8(14)
.L9:
	or r28,r17
	st Z,r28
.L8:
	adiw r24,1
	cpi r24,5
	cpc r25,__zero_reg__
	brne .L10
	rjmp .L11
.L1:
/* epilogue start */
	pop r28
	pop r17
	pop r16
	ret
	.size	text_row, .-text_row
	.section	.text.draw,"ax",@progbits
	.type	draw, @function
draw:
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
	lds r24,video_high
	cpse r24,__zero_reg__
	rjmp .L38
	ldi r29,lo8(-128)
	rjmp .L26
.L38:
	ldi r29,0
.L26:
	mov r16,r29
	ldi r17,0
	ldi r28,0
	clr r14
	inc r14
.L36:
	ldi r20,lo8(64)
	ldi r21,0
	ldi r22,lo8(17)
	ldi r23,0
	ldi r24,lo8(work)
	ldi r25,hi8(work)
	call memset
	ldi r18,0
	ldi r20,lo8(__c.2450)
	ldi r21,hi8(__c.2450)
	ldi r22,lo8(8)
	mov r24,r28
	call text_row
	lds r30,error
	tst r30
	breq .L27
	subi r30,lo8(-(-1))
	cpi r30,lo8(4)
	brsh .L39
	ldi r31,0
	lsl r30
	rol r31
	subi r30,lo8(-(CSWTCH.40))
	sbci r31,hi8(-(CSWTCH.40))
	ld r20,Z
	ldd r21,Z+1
	rjmp .L28
.L39:
	ldi r20,lo8(__c.2443)
	ldi r21,hi8(__c.2443)
.L28:
	ldi r18,0
	ldi r22,lo8(40)
	mov r24,r28
	call text_row
	ldi r18,0
	ldi r20,lo8(__c.2452)
	ldi r21,hi8(__c.2452)
	ldi r22,lo8(64)
	rjmp .L61
.L27:
	lds r15,choice
	ldi r18,lo8(1)
	cpse r15,__zero_reg__
	ldi r18,0
.L30:
	ldi r20,lo8(__c.2454)
	ldi r21,hi8(__c.2454)
	ldi r22,lo8(32)
	mov r24,r28
	call text_row
	ldi r18,lo8(1)
	cpse r15,r18
	ldi r18,0
.L31:
	ldi r20,lo8(__c.2456)
	ldi r21,hi8(__c.2456)
	ldi r22,lo8(48)
	mov r24,r28
	call text_row
	ldi r18,lo8(1)
	ldi r24,lo8(2)
	cpse r15,r24
	ldi r18,0
.L32:
	ldi r20,lo8(__c.2458)
	ldi r21,hi8(__c.2458)
	ldi r22,lo8(64)
	mov r24,r28
	call text_row
	lds r24,level
	cpse r24,__zero_reg__
	rjmp .L40
	ldi r20,lo8(__c.2462)
	ldi r21,hi8(__c.2462)
	rjmp .L33
.L40:
	ldi r20,lo8(__c.2460)
	ldi r21,hi8(__c.2460)
.L33:
	ldi r18,0
	ldi r22,lo8(80)
	mov r24,r28
	call text_row
	ldi r18,0
	ldi r20,lo8(__c.2464)
	ldi r21,hi8(__c.2464)
	ldi r22,lo8(96)
.L61:
	mov r24,r28
	call text_row
.L35:
	lds r24,video_ready
	tst r24
	breq .L34
	lds r24,sync_phase
	tst r24
	breq .L34
	lds r24,sync_pulse
	cpi r24,lo8(8)
	brlo .L34
	lds r24,sync_pulse
	cpi r24,lo8(-22)
	brlo .L35
.L34:
	sts video_busy,r14
	ldi r18,lo8(64)
	ldi r19,0
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	ldi r22,0
	mov r23,r16
	ldi r24,0
	call SpiRamWriteFrom
	sts video_busy,__zero_reg__
	subi r28,lo8(-(1))
	subi r16,-1
	sbci r17,-1
	cpi r28,lo8(112)
	breq .+2
	rjmp .L36
	lds r24,video_ready
	tst r24
	breq .L37
	ldi r24,lo8(1)
	ldi r25,0
	call WaitVsync
.L37:
	in r24,__SREG__
/* #APP */
 ;  50 "/usr/lib/avr/include/util/atomic.h" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	sts video_high,r29
	sts video_row_base,r29
	subi r29,lo8(-(112))
	sts video_row_limit,r29
	out __SREG__,r24
/* epilogue start */
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	ret
	.size	draw, .-draw
	.section	.text.startup.main,"ax",@progbits
.global	main
	.type	main, @function
main:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts 193,__zero_reg__
	ldi r20,lo8(16)
	ldi r21,0
	ldi r22,lo8(palette)
	ldi r23,hi8(palette)
	ldi r24,lo8(jungle_palette)
	ldi r25,hi8(jungle_palette)
	call memcpy_P
	sbi 0x2,4
	sbi 0x1,4
	ldi r24,lo8(112)
	sts video_row_limit,r24
	call SpiRamInit
	tst r24
	breq .L97
	call BundleAttach
	tst r24
	breq .L66
	lds r22,bundle_choice
	sts choice,r22
	lds r24,bundle_result
	ldi r25,lo8(1)
	cpi r24,lo8(3)
	breq .L65
	ldi r25,0
.L65:
	sts level,r25
	cpi r24,lo8(1)
	brne .L66
	cpi r22,lo8(2)
	brsh .L66
	ldi r18,lo8(sector)
	ldi r19,hi8(sector)
	ldi r20,lo8(1)
	ldi r24,lo8(2)
	call BundleBoot
	sts error,r24
	rjmp .L66
.L97:
	rjmp .L97
.L66:
	call draw
.L68:
	lds r24,sync_phase
	tst r24
	breq .L67
	lds r24,sync_pulse
	cpi r24,lo8(8)
	brsh .L68
.L67:
	ldi r24,lo8(1)
	sts video_ready,r24
	ldi r28,lo8(-1)
	ldi r29,lo8(-1)
	clr r13
	inc r13
	ldi r24,lo8(3)
	mov r14,r24
	mov r15,__zero_reg__
.L69:
	ldi r24,lo8(1)
	ldi r25,0
	call WaitVsync
	sts launcher_ready,r13
	ldi r24,0
	call ReadJoypad
	movw r16,r24
	movw r18,r28
	com r18
	com r19
	and r18,r24
	and r19,r25
	lds r24,error
	tst r24
	breq .L70
	sbrc r18,3
	rjmp .L99
.L71:
	movw r28,r16
	rjmp .L69
.L99:
	sts error,__zero_reg__
	rjmp .L98
.L70:
	movw r24,r18
	andi r24,48
	clr r25
	or r24,r25
	breq .L72
	lds r24,choice
	ldi r25,0
	sbrc r18,5
	rjmp .L78
	ldi r18,lo8(2)
	ldi r19,0
	rjmp .L73
.L78:
	ldi r18,lo8(1)
	ldi r19,0
.L73:
	add r24,r18
	adc r25,r19
	movw r22,r14
	call __divmodhi4
	sts choice,r24
	cpi r24,lo8(2)
	brne .L98
	sts level,__zero_reg__
	rjmp .L98
.L72:
	movw r24,r18
	andi r24,192
	clr r25
	or r24,r25
	breq .L75
	lds r24,choice
	cpi r24,lo8(2)
	brsh .L75
	lds r24,level
	eor r24,r13
	sts level,r24
.L98:
	call draw
	rjmp .L71
.L75:
	sbrs r18,3
	rjmp .L71
.L91:
	ldi r24,0
	call ReadJoypad
	sbrs r24,3
	rjmp .L100
	ldi r24,lo8(1)
	ldi r25,0
	call WaitVsync
	rjmp .L91
.L100:
	sts video_ready,__zero_reg__
	lds r24,level
	ldi r18,lo8(sector)
	ldi r19,hi8(sector)
	ldi r20,0
	lds r22,choice
	subi r24,lo8(-(1))
	call BundleBoot
	sts error,r24
	call SpiRamInit
	call draw
	sts video_ready,r13
	rjmp .L71
	.size	main, .-main
	.section	.rodata.CSWTCH.40,"a",@progbits
	.type	CSWTCH.40, @object
	.size	CSWTCH.40, 8
CSWTCH.40:
	.word	__c.2431
	.word	__c.2434
	.word	__c.2437
	.word	__c.2440
	.section	.progmem.data.__c.2443,"a",@progbits
	.type	__c.2443, @object
	.size	__c.2443, 14
__c.2443:
	.string	"SD READ ERROR"
	.section	.progmem.data.__c.2440,"a",@progbits
	.type	__c.2440, @object
	.size	__c.2440, 19
__c.2440:
	.string	"CONTRA UZE MISSING"
	.section	.progmem.data.__c.2437,"a",@progbits
	.type	__c.2437, @object
	.size	__c.2437, 16
__c.2437:
	.string	"SPI RAM MISSING"
	.section	.progmem.data.__c.2434,"a",@progbits
	.type	__c.2434, @object
	.size	__c.2434, 18
__c.2434:
	.string	"SD CARD NOT READY"
	.section	.progmem.data.__c.2431,"a",@progbits
	.type	__c.2431, @object
	.size	__c.2431, 20
__c.2431:
	.string	"BOOTLOADER 5 NEEDED"
	.section	.progmem.data.__c.2464,"a",@progbits
	.type	__c.2464, @object
	.size	__c.2464, 17
__c.2464:
	.string	"ARROWS AND START"
	.section	.progmem.data.__c.2462,"a",@progbits
	.type	__c.2462, @object
	.size	__c.2462, 15
__c.2462:
	.string	"LEVEL 1 JUNGLE"
	.section	.progmem.data.__c.2460,"a",@progbits
	.type	__c.2460, @object
	.size	__c.2460, 13
__c.2460:
	.string	"LEVEL 2 BASE"
	.section	.progmem.data.__c.2458,"a",@progbits
	.type	__c.2458, @object
	.size	__c.2458, 19
__c.2458:
	.string	"TWO UZENET PLAYERS"
	.section	.progmem.data.__c.2456,"a",@progbits
	.type	__c.2456, @object
	.size	__c.2456, 18
__c.2456:
	.string	"TWO LOCAL PLAYERS"
	.section	.progmem.data.__c.2454,"a",@progbits
	.type	__c.2454, @object
	.size	__c.2454, 11
__c.2454:
	.string	"ONE PLAYER"
	.section	.progmem.data.__c.2452,"a",@progbits
	.type	__c.2452, @object
	.size	__c.2452, 15
__c.2452:
	.string	"START TO RETRY"
	.section	.progmem.data.__c.2450,"a",@progbits
	.type	__c.2450, @object
	.size	__c.2450, 7
__c.2450:
	.string	"CONTRA"
	.section	.progmem.data.palette,"a",@progbits
	.type	palette, @object
	.size	palette, 16
palette:
	.byte	0
	.byte	0
	.byte	-83
	.byte	14
	.byte	-1
	.byte	10
	.byte	-81
	.byte	-40
	.byte	32
	.byte	28
	.byte	-22
	.byte	-47
	.byte	52
	.byte	95
	.byte	111
	.byte	-1
	.section	.progmem.data.menu_font,"a",@progbits
	.type	menu_font, @object
	.size	menu_font, 180
menu_font:
	.byte	126
	.byte	9
	.byte	9
	.byte	9
	.byte	126
	.byte	127
	.byte	73
	.byte	73
	.byte	73
	.byte	54
	.byte	62
	.byte	65
	.byte	65
	.byte	65
	.byte	34
	.byte	127
	.byte	65
	.byte	65
	.byte	65
	.byte	62
	.byte	127
	.byte	73
	.byte	73
	.byte	73
	.byte	65
	.byte	127
	.byte	9
	.byte	9
	.byte	9
	.byte	1
	.byte	62
	.byte	65
	.byte	73
	.byte	73
	.byte	122
	.byte	127
	.byte	8
	.byte	8
	.byte	8
	.byte	127
	.byte	0
	.byte	65
	.byte	127
	.byte	65
	.byte	0
	.byte	48
	.byte	64
	.byte	65
	.byte	63
	.byte	1
	.byte	127
	.byte	8
	.byte	20
	.byte	34
	.byte	65
	.byte	127
	.byte	64
	.byte	64
	.byte	64
	.byte	64
	.byte	127
	.byte	2
	.byte	12
	.byte	2
	.byte	127
	.byte	127
	.byte	2
	.byte	4
	.byte	8
	.byte	127
	.byte	62
	.byte	65
	.byte	65
	.byte	65
	.byte	62
	.byte	127
	.byte	9
	.byte	9
	.byte	9
	.byte	6
	.byte	62
	.byte	65
	.byte	81
	.byte	33
	.byte	94
	.byte	127
	.byte	9
	.byte	25
	.byte	41
	.byte	70
	.byte	70
	.byte	73
	.byte	73
	.byte	73
	.byte	49
	.byte	1
	.byte	1
	.byte	127
	.byte	1
	.byte	1
	.byte	63
	.byte	64
	.byte	64
	.byte	64
	.byte	63
	.byte	31
	.byte	32
	.byte	64
	.byte	32
	.byte	31
	.byte	63
	.byte	64
	.byte	56
	.byte	64
	.byte	63
	.byte	99
	.byte	20
	.byte	8
	.byte	20
	.byte	99
	.byte	3
	.byte	4
	.byte	120
	.byte	4
	.byte	3
	.byte	97
	.byte	81
	.byte	73
	.byte	69
	.byte	67
	.byte	62
	.byte	81
	.byte	73
	.byte	69
	.byte	62
	.byte	0
	.byte	66
	.byte	127
	.byte	64
	.byte	0
	.byte	66
	.byte	97
	.byte	81
	.byte	73
	.byte	70
	.byte	33
	.byte	65
	.byte	69
	.byte	75
	.byte	49
	.byte	24
	.byte	20
	.byte	18
	.byte	127
	.byte	16
	.byte	39
	.byte	69
	.byte	69
	.byte	69
	.byte	57
	.byte	60
	.byte	74
	.byte	73
	.byte	73
	.byte	48
	.byte	1
	.byte	113
	.byte	9
	.byte	5
	.byte	3
	.byte	54
	.byte	73
	.byte	73
	.byte	73
	.byte	54
	.byte	6
	.byte	73
	.byte	73
	.byte	41
	.byte	30
.global	launcher_ready
	.section	.bss.launcher_ready,"aw",@nobits
	.type	launcher_ready, @object
	.size	launcher_ready, 1
launcher_ready:
	.zero	1
	.section	.bss.level,"aw",@nobits
	.type	level, @object
	.size	level, 1
level:
	.zero	1
	.section	.bss.error,"aw",@nobits
	.type	error, @object
	.size	error, 1
error:
	.zero	1
	.section	.bss.choice,"aw",@nobits
	.type	choice, @object
	.size	choice, 1
choice:
	.zero	1
	.section	.bss.sector,"aw",@nobits
	.type	sector, @object
	.size	sector, 512
sector:
	.zero	512
	.section	.bss.work,"aw",@nobits
	.type	work, @object
	.size	work, 64
work:
	.zero	64
.global	network_pause_rx
	.section	.data.network_pause_rx,"aw",@progbits
	.type	network_pause_rx, @object
	.size	network_pause_rx, 1
network_pause_rx:
	.byte	1
.global	pcm_underruns
	.section	.bss.pcm_underruns,"aw",@nobits
	.type	pcm_underruns, @object
	.size	pcm_underruns, 1
pcm_underruns:
	.zero	1
.global	pcm_head_address
	.section	.bss.pcm_head_address,"aw",@nobits
	.type	pcm_head_address, @object
	.size	pcm_head_address, 2
pcm_head_address:
	.zero	2
.global	pcm_tail
	.section	.bss.pcm_tail,"aw",@nobits
	.type	pcm_tail, @object
	.size	pcm_tail, 2
pcm_tail:
	.zero	2
.global	pcm_ring
	.section	.bss.pcm_ring,"aw",@nobits
	.p2align	8
	.type	pcm_ring, @object
	.size	pcm_ring, 512
pcm_ring:
	.zero	512
.global	video_row_limit
	.section	.bss.video_row_limit,"aw",@nobits
	.type	video_row_limit, @object
	.size	video_row_limit, 1
video_row_limit:
	.zero	1
.global	video_row_base
	.section	.bss.video_row_base,"aw",@nobits
	.type	video_row_base, @object
	.size	video_row_base, 1
video_row_base:
	.zero	1
.global	video_xbyte
	.section	.bss.video_xbyte,"aw",@nobits
	.type	video_xbyte, @object
	.size	video_xbyte, 1
video_xbyte:
	.zero	1
.global	video_high
	.section	.bss.video_high,"aw",@nobits
	.type	video_high, @object
	.size	video_high, 1
video_high:
	.zero	1
.global	video_bank
	.section	.bss.video_bank,"aw",@nobits
	.type	video_bank, @object
	.size	video_bank, 1
video_bank:
	.zero	1
.global	video_misses
	.section	.bss.video_misses,"aw",@nobits
	.type	video_misses, @object
	.size	video_misses, 1
video_misses:
	.zero	1
.global	video_busy
	.section	.bss.video_busy,"aw",@nobits
	.type	video_busy, @object
	.size	video_busy, 1
video_busy:
	.zero	1
.global	video_ready
	.section	.bss.video_ready,"aw",@nobits
	.type	video_ready, @object
	.size	video_ready, 1
video_ready:
	.zero	1
	.ident	"GCC: (GNU) 5.4.0"
.global __do_copy_data
.global __do_clear_bss
