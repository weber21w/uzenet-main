	.file	"bundle.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.section	.text.slow_poll,"ax",@progbits
	.type	slow_poll, @function
slow_poll:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r24,busy.2515
	cpse r24,__zero_reg__
	rjmp .L1
	ldi r24,lo8(1)
	sts busy.2515,r24
	ldi r24,lo8(-8264)
	ldi r25,hi8(-8264)
1:	sbiw r24,1
	brne 1b
	rjmp .
	sts busy.2515,__zero_reg__
.L1:
	ret
	.size	slow_poll, .-slow_poll
	.section	.text.fs_read,"ax",@progbits
	.type	fs_read, @function
fs_read:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	ldi r18,lo8(81)
	out 0x2c,r18
	ldi r28,lo8(1)
	out 0x2d,r28
	ldi r30,lo8(16)
	ldi r31,lo8(120)
	icall
	ldi r25,lo8(80)
	out 0x2c,r25
	out 0x2d,r28
/* epilogue start */
	pop r28
	ret
	.size	fs_read, .-fs_read
	.section	.text.fs_next,"ax",@progbits
	.type	fs_next, @function
fs_next:
	push r28
/* prologue: function */
/* frame size = 0 */
/* stack size = 1 */
.L__stack_usage = 1
	ldi r18,lo8(81)
	out 0x2c,r18
	ldi r28,lo8(1)
	out 0x2d,r28
	ldi r30,lo8(18)
	ldi r31,lo8(120)
	icall
	ldi r25,lo8(80)
	out 0x2c,r25
	out 0x2d,r28
/* epilogue start */
	pop r28
	ret
	.size	fs_next, .-fs_next
	.section	.text.attach_card,"ax",@progbits
	.type	attach_card, @function
attach_card:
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
/* stack size = 9 */
.L__stack_usage = 9
	lds r18,bundle_card+1
	lds r19,bundle_card+1+1
	or r18,r19
	breq .+2
	rjmp .L7
	ldi r30,lo8(2)
	ldi r31,lo8(-16)
/* #APP */
 ;  48 "src/bundle.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
	cpi r18,-80
	sbci r19,7
	breq .+2
	rjmp .L20
	ldi r30,lo8(4)
	ldi r31,lo8(-16)
/* #APP */
 ;  48 "src/bundle.c" 1
	lpm r18, Z+
	lpm r19, Z
	
 ;  0 "" 2
/* #NOAPP */
	cpi r18,16
	sbci r19,-83
	breq .+2
	rjmp .L20
	ldi r30,lo8(6)
	ldi r31,lo8(-16)
/* #APP */
 ;  49 "src/bundle.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	cpi r30,lo8(80)
	brsh .+2
	rjmp .L20
	cpi r30,lo8(80)
	brne .L9
	ldi r30,lo8(7)
	ldi r31,lo8(-16)
/* #APP */
 ;  50 "src/bundle.c" 1
	lpm r30, Z
	
 ;  0 "" 2
/* #NOAPP */
	cpi r30,lo8(6)
	brsh .+2
	rjmp .L20
.L9:
	movw r12,r22
	movw r28,r24
	sbi 0x2,4
	sbi 0x1,4
	ldi r24,lo8(23)
	movw r30,r28
	0:
	st Z+,__zero_reg__
	dec r24
	brne 0b
	std Y+2,r23
	std Y+1,r22
	ldi r24,lo8(gs(slow_poll))
	ldi r25,hi8(gs(slow_poll))
	call SetUserPostVsyncCallback
	movw r24,r28
	ldi r30,lo8(14)
	ldi r31,lo8(120)
	icall
	mov r17,r24
	ldi r24,lo8(80)
	out 0x2c,r24
	ldi r24,lo8(1)
	out 0x2d,r24
	ldi r24,0
	ldi r25,0
	call SetUserPostVsyncCallback
	cpse r17,__zero_reg__
	rjmp .L21
	movw r24,r28
	ldi r30,lo8(20)
	ldi r31,lo8(120)
	icall
.L16:
	movw r24,r28
	call fs_read
	cpse r24,__zero_reg__
	rjmp .L22
	mov r10,__zero_reg__
	mov r11,__zero_reg__
.L13:
	movw r14,r10
	ldi r24,5
	1:
	lsl r14
	rol r15
	dec r24
	brne 1b
	add r14,r12
	adc r15,r13
	movw r30,r14
	ld r24,Z
	cpse r24,__zero_reg__
	rjmp .L10
.L15:
	ldi r17,lo8(4)
	rjmp .L8
.L10:
	cpi r24,lo8(-27)
	breq .L11
	movw r30,r14
	ldd r17,Z+11
	andi r17,lo8(24)
	brne .L11
	ldi r20,lo8(11)
	ldi r21,0
	ldi r22,lo8(name.2520)
	ldi r23,hi8(name.2520)
	movw r24,r14
	call memcmp_P
	or r24,r25
	breq .L12
.L11:
	ldi r31,-1
	sub r10,r31
	sbc r11,r31
	ldi r20,16
	cp r10,r20
	cpc r11,__zero_reg__
	brne .L13
	rjmp .L33
.L12:
	movw r22,r14
	movw r24,r28
	ldi r30,lo8(22)
	ldi r31,lo8(120)
	icall
	movw r20,r22
	movw r22,r24
	cp r20,__zero_reg__
	cpc r21,__zero_reg__
	cpc r22,__zero_reg__
	cpc r23,__zero_reg__
	breq .L15
	movw r24,r28
	ldi r30,lo8(21)
	ldi r31,lo8(120)
	icall
	ldi r24,lo8(23)
	movw r30,r28
	ldi r26,lo8(bundle_card)
	ldi r27,hi8(bundle_card)
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	rjmp .L8
.L33:
	movw r24,r28
	call fs_next
	tst r24
	brne .+2
	rjmp .L16
	rjmp .L15
.L7:
	ldi r18,lo8(23)
	ldi r30,lo8(bundle_card)
	ldi r31,hi8(bundle_card)
	movw r26,r24
	0:
	ld r0,Z+
	st X+,r0
	dec r18
	brne 0b
	movw r30,r24
	std Z+2,r23
	std Z+1,r22
	ldi r17,0
	rjmp .L8
.L20:
	ldi r17,lo8(1)
	rjmp .L8
.L21:
	ldi r17,lo8(2)
	rjmp .L8
.L22:
	ldi r17,lo8(6)
.L8:
	mov r24,r17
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
	ret
	.size	attach_card, .-attach_card
	.section	.text.load_level,"ax",@progbits
	.type	load_level, @function
load_level:
	push r10
	push r11
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	in r28,__SP_L__
	in r29,__SP_H__
	sbiw r28,23
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
/* prologue: function */
/* frame size = 23 */
/* stack size = 32 */
.L__stack_usage = 32
	movw r10,r24
	movw r22,r24
	movw r24,r28
	adiw r24,1
	call attach_card
	cpse r24,__zero_reg__
	rjmp .L49
	ldi r16,lo8(bundle_level_sector)
	ldi r17,hi8(bundle_level_sector)
.L36:
	cp r16,__zero_reg__
	cpc r17,__zero_reg__
	breq .L50
	movw r24,r28
	adiw r24,1
	call fs_next
	subi r16,1
	sbc r17,__zero_reg__
	tst r24
	breq .L36
	rjmp .L45
.L50:
	ldi r24,lo8(bundle_level_sectors)
	mov r14,r24
	ldi r24,hi8(bundle_level_sectors)
	mov r15,r24
	mov r13,__zero_reg__
	ldi r16,0
	ldi r17,0
.L42:
	cp r14,__zero_reg__
	cpc r15,__zero_reg__
	breq .L51
	movw r24,r28
	adiw r24,1
	call fs_read
	cpse r24,__zero_reg__
	rjmp .L46
	ldi r18,0
	ldi r19,lo8(2)
	movw r20,r10
	movw r22,r16
	mov r24,r13
	call SpiRamWriteFrom
	subi r17,-2
	cp r16,__zero_reg__
	cpc r17,__zero_reg__
	brne .L40
	inc r13
.L40:
	ldi r24,1
	cp r14,r24
	cpc r15,__zero_reg__
	brne .L41
.L43:
	ldi r24,1
	sub r14,r24
	sbc r15,__zero_reg__
	rjmp .L42
.L41:
	movw r24,r28
	adiw r24,1
	call fs_next
	tst r24
	breq .L43
	rjmp .L45
.L51:
	ldi r24,0
	rjmp .L49
.L46:
	ldi r24,lo8(6)
	rjmp .L49
.L45:
	ldi r24,lo8(5)
.L49:
/* epilogue start */
	adiw r28,23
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
	pop r11
	pop r10
	ret
	.size	load_level, .-load_level
	.section	.text.BundleAttach,"ax",@progbits
.global	BundleAttach
	.type	BundleAttach, @function
BundleAttach:
	push r28
	push r29
	in r28,__SP_L__
	in r29,__SP_H__
	sbiw r28,39
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
/* prologue: function */
/* frame size = 39 */
/* stack size = 41 */
.L__stack_usage = 41
	ldi r18,lo8(39)
	ldi r19,0
	movw r20,r28
	subi r20,-1
	sbci r21,-1
	ldi r22,lo8(-64)
	ldi r23,lo8(-1)
	ldi r24,lo8(1)
	call SpiRamReadInto
	ldi r20,0
	ldi r22,lo8(-64)
	ldi r23,lo8(-1)
	ldi r24,lo8(1)
	call SpiRamWriteU8
	ldi r20,lo8(4)
	ldi r21,0
	ldi r22,lo8(__c.2568)
	ldi r23,hi8(__c.2568)
	movw r24,r28
	adiw r24,1
	call memcmp_P
	or r24,r25
	brne .L58
	ldd r18,Y+5
	ldi r19,0
	ldi r24,lo8(bundle_this_record)
	ldi r25,hi8(bundle_this_record)
	clr r25
	cp r18,r24
	cpc r19,r25
	brne .L58
	ldd r25,Y+6
	cpi r25,lo8(3)
	brsh .L58
	ldd r18,Y+39
	movw r30,r28
	adiw r30,1
	movw r20,r28
	subi r20,-39
	sbci r21,-1
	ldi r24,0
.L54:
	ld r19,Z+
	eor r24,r19
	cp r30,r20
	cpc r31,r21
	brne .L54
	cpse r18,r24
	rjmp .L58
	ldi r24,lo8(23)
	movw r30,r28
	adiw r30,16
	ldi r26,lo8(bundle_card)
	ldi r27,hi8(bundle_card)
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	ldi r18,lo8(1)
	ldi r19,0
	sts bundle_card+1+1,r19
	sts bundle_card+1,r18
	sts bundle_choice,r25
	ldi r24,lo8(1)
	sts bundle_launched,r24
	rjmp .L53
.L58:
	ldi r24,0
.L53:
/* epilogue start */
	adiw r28,39
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
	pop r29
	pop r28
	ret
	.size	BundleAttach, .-BundleAttach
	.section	.text.BundleLoadLevel,"ax",@progbits
.global	BundleLoadLevel
	.type	BundleLoadLevel, @function
BundleLoadLevel:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24
	call SpiRamInit
	tst r24
	breq .L65
	call BundleAttach
	tst r24
	breq .L62
	ldi r24,lo8(16)
	sts bundle_start,r24
.L62:
	movw r24,r28
	call load_level
	cpse r24,__zero_reg__
	rjmp .L63
.L64:
	ldi r18,lo8(16)
	ldi r19,0
	ldi r20,lo8(jungle_palette)
	ldi r21,hi8(jungle_palette)
	ldi r22,0
	ldi r23,lo8(112)
	ldi r24,0
	call SpiRamReadInto
	ldi r20,lo8(-96)
	ldi r21,lo8(2)
	ldi r22,lo8(-1)
	ldi r23,0
	movw r24,r28
	call memset
	ldi r24,0
	rjmp .L61
.L63:
	lds r18,bundle_card+1
	lds r19,bundle_card+1+1
	or r18,r19
	breq .L61
	sts bundle_card+1+1,__zero_reg__
	sts bundle_card+1,__zero_reg__
	movw r24,r28
	call load_level
	cpse r24,__zero_reg__
	rjmp .L61
	rjmp .L64
.L65:
	ldi r24,lo8(3)
.L61:
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	BundleLoadLevel, .-BundleLoadLevel
	.section	.text.BundleBoot,"ax",@progbits
.global	BundleBoot
	.type	BundleBoot, @function
BundleBoot:
	push r11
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
	sbiw r28,62
	in __tmp_reg__,__SREG__
	cli
	out __SP_H__,r29
	out __SREG__,__tmp_reg__
	out __SP_L__,r28
/* prologue: function */
/* frame size = 62 */
/* stack size = 71 */
.L__stack_usage = 71
	mov r15,r24
	mov r11,r22
	mov r14,r20
	movw r12,r18
	movw r22,r18
	movw r24,r28
	adiw r24,40
	call attach_card
	cpse r24,__zero_reg__
	rjmp .L86
	ldi r24,lo8(121)
	mul r15,r24
	movw r16,r0
	clr __zero_reg__
.L75:
	subi r16,1
	sbc r17,__zero_reg__
	brcs .L90
	movw r24,r28
	adiw r24,40
	call fs_next
	tst r24
	breq .L75
	ldi r24,lo8(5)
	rjmp .L86
.L90:
	movw r24,r28
	adiw r24,40
	call fs_read
	tst r24
	breq .L91
	ldi r24,lo8(6)
	rjmp .L86
.L91:
	ldi r20,lo8(6)
	ldi r21,0
	ldi r22,lo8(__c.2594)
	ldi r23,hi8(__c.2594)
	movw r24,r12
	call memcmp_P
	or r24,r25
	breq .L83
	ldi r24,lo8(7)
	rjmp .L86
.L83:
	movw r16,r28
	subi r16,-1
	sbci r17,-1
	ldi r24,lo8(39)
	movw r30,r16
	0:
	st Z+,__zero_reg__
	dec r24
	brne 0b
	ldi r20,lo8(4)
	ldi r21,0
	ldi r22,lo8(__c.2596)
	ldi r23,hi8(__c.2596)
	movw r24,r16
	call memcpy_P
	std Y+5,r15
	std Y+6,r11
	std Y+7,r14
	ldi r24,lo8(23)
	ldi r30,lo8(bundle_card)
	ldi r31,hi8(bundle_card)
	movw r26,r28
	adiw r26,16
	0:
	ld r0,Z+
	st X+,r0
	dec r24
	brne 0b
	movw r30,r16
	movw r18,r28
	subi r18,-39
	sbci r19,-1
	ldi r24,0
.L78:
	ld r25,Z+
	eor r24,r25
	cp r18,r30
	cpc r19,r31
	brne .L78
	std Y+39,r24
	ldi r18,lo8(39)
	ldi r19,0
	movw r20,r16
	ldi r22,lo8(-64)
	ldi r23,lo8(-1)
	ldi r24,lo8(1)
	call SpiRamWriteFrom
	/* the game record, for the lives and weapons of the next level */
	ldi r18,lo8(359)
	ldi r19,hi8(359)
	ldi r20,lo8(jungle_game)
	ldi r21,hi8(jungle_game)
	ldi r22,0x00
	ldi r23,0xfe
	ldi r24,lo8(1)
	call SpiRamWriteFrom
	sts 193,__zero_reg__
	ldi r24,lo8(81)
	out 0x2c,r24
	ldi r24,lo8(1)
	out 0x2d,r24
/* #APP */
 ;  136 "src/bundle.c" 1
	cli
 ;  0 "" 2
/* #NOAPP */
	movw r24,r28
	adiw r24,40
	ldi r30,lo8(24)
	ldi r31,lo8(120)
	icall
.L79:
	rjmp .L79
.L86:
/* epilogue start */
	adiw r28,62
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
	pop r11
	ret
	.size	BundleBoot, .-BundleBoot
	.section	.text.BundleReturn,"ax",@progbits
.global	BundleReturn
	.type	BundleReturn, @function
BundleReturn:
	push r28
	push r29
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	lds r18,bundle_launched
	tst r18
	breq .L92
	lds r18,runtime_mode
	cpse r18,__zero_reg__
	rjmp .L92
	lds r18,network_error
	cpse r18,__zero_reg__
	rjmp .L92
	movw r28,r24
	sts video_ready,__zero_reg__
	sts runtime_ready,__zero_reg__
	call ApuReset
	lds r24,jungle_game+328
	cpi r24,lo8(9)
	breq .L95
	lds r24,jungle_game+13
	cpi r24,lo8(2)
	breq .L96
	ldi r20,0
	rjmp .L94
.L95:
	ldi r20,lo8(1)
	rjmp .L94
.L96:
	ldi r20,lo8(2)
.L94:
	movw r18,r28
	lds r22,bundle_choice
	ldi r24,0
	call BundleBoot
	ldi r20,lo8(-96)
	ldi r21,lo8(2)
	ldi r22,lo8(-1)
	ldi r23,0
	movw r24,r28
	call memset
	sts bundle_launched,__zero_reg__
	ldi r24,lo8(1)
	sts runtime_ready,r24
	sts video_ready,r24
.L92:
/* epilogue start */
	pop r29
	pop r28
	ret
	.size	BundleReturn, .-BundleReturn
	.section	.progmem.data.__c.2596,"a",@progbits
	.type	__c.2596, @object
	.size	__c.2596, 5
__c.2596:
	.string	"CTR1"
	.section	.progmem.data.__c.2594,"a",@progbits
	.type	__c.2594, @object
	.size	__c.2594, 7
__c.2594:
	.string	"UZEBOX"
	.section	.bss.busy.2515,"aw",@nobits
	.type	busy.2515, @object
	.size	busy.2515, 1
busy.2515:
	.zero	1
	.section	.progmem.data.name.2520,"a",@progbits
	.type	name.2520, @object
	.size	name.2520, 12
name.2520:
	.string	"CONTRA  UZE"
	.section	.progmem.data.__c.2568,"a",@progbits
	.type	__c.2568, @object
	.size	__c.2568, 5
__c.2568:
	.string	"CTR1"
	.section	.bss.bundle_card,"aw",@nobits
	.type	bundle_card, @object
	.size	bundle_card, 23
bundle_card:
	.zero	23
.global	bundle_launched
	.section	.bss.bundle_launched,"aw",@nobits
	.type	bundle_launched, @object
	.size	bundle_launched, 1
bundle_launched:
	.zero	1
.global	bundle_choice
	.section	.bss.bundle_choice,"aw",@nobits
	.type	bundle_choice, @object
	.size	bundle_choice, 1
bundle_choice:
	.zero	1
.global	bundle_start
	.section	.bss.bundle_start,"aw",@nobits
	.type	bundle_start, @object
	.size	bundle_start, 1
bundle_start:
	.zero	1
	.ident	"GCC: (GNU) 5.4.0"
.global __do_clear_bss
