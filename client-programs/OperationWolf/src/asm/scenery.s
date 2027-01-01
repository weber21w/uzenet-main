	.file	"scenery.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
/* Confirmed weapon event. ABI: r24=0 bullet, nonzero grenade.
 * Uses only AVR caller-saved registers; never touches SPI or combat state. */
.section .text.WolfSceneryShot,"ax",@progbits
.global WolfSceneryShot
.type WolfSceneryShot,@function
WolfSceneryShot:
    lds r25,wolf_game+0x5a
    tst r25
    breq 1f
    ret
1:  tst r24
    breq 2f
    ldi r25,2
2:  lds r18,wolf_game+0x103
    lds r19,wolf_game+0x104
    lds r24,wolf_game+0x1a3
    add r18,r24
    adc r19,r1
    .rept 3
    lsr r19
    ror r18
    .endr
    andi r18,127
    lds r19,wolf_game+0x1a2
    .rept 3
    lsr r19
    .endr
    add r18,r25
    add r19,r25
    lsl r25
    lds r20,wolf_game+0x102
    ldi r26,lo8(wolf_scenery_pending)
    ldi r27,hi8(wolf_scenery_pending)
    ldi r30,lo8(regions)
    ldi r31,hi8(regions)
    ldi r21,1
    ldi r24,32
    mov r0,r24
.Lscenery_region:
    lpm r22,Z+
    cp r22,r20
    breq 3f
    adiw r30,4
    rjmp .Lscenery_next
3:  lpm r22,Z+
    lpm r23,Z+
    sub r23,r22
    add r23,r25
    mov r24,r18
    sub r24,r22
    andi r24,127
    cp r24,r23
    brlo 4f
    adiw r30,2
    rjmp .Lscenery_next
4:  lpm r22,Z+
    lpm r23,Z+
    sub r23,r22
    add r23,r25
    mov r24,r19
    sub r24,r22
    cp r24,r23
    brsh .Lscenery_next
    ld r22,X
    or r22,r21
    st X,r22
.Lscenery_next:
    lsl r21
    brne 5f
    ldi r21,1
    adiw r26,1
5:  dec r0
    brne .Lscenery_region
    ret
.size WolfSceneryShot,.-WolfSceneryShot

	.section	.text.WolfSceneryDraw,"ax",@progbits
.global	WolfSceneryDraw
	.type	WolfSceneryDraw, @function
WolfSceneryDraw:
	ldi r26,lo8(9)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 18) * 2)
1:
/* prologue: function */
/* frame size = 9 */
/* stack size = 27 */
.L__stack_usage = 27
	lds r24,wolf_scene
	tst r24
	brne .+2
	rjmp .L11
	lds r25,wolf_scenery_pending
	lds r24,wolf_scenery_pending+1
	or r24,r25
	lds r25,wolf_scenery_pending+2
	or r24,r25
	lds r25,wolf_scenery_pending+3
	or r24,r25
	brne .+2
	rjmp .L11
	lds r18,wolf_scenery_phase
	mov r19,r18
	andi r19,lo8(64)
	mov r6,r19
	sbrs r18,6
	rjmp .L30
	bst r18,5
	clr r24
	bld r24,0
	lds r25,back_buffer
	cp r24,r25
	brne .+2
	rjmp .L11
	mov r14,__zero_reg__
	ldi r24,lo8(regions)
	ldi r25,hi8(regions)
	ldi r19,lo8(-1)
	ldi r20,lo8(-128)
	std Y+8,r20
	rjmp .L13
.L30:
	mov r14,__zero_reg__
	ldi r24,lo8(regions)
	ldi r25,hi8(regions)
	ldi r19,lo8(-1)
	ldi r21,lo8(-128)
	std Y+8,r21
.L13:
	andi r18,lo8(31)
.L29:
	ldd r22,Y+8
	lsl r22
	std Y+8,r22
	cpse r22,__zero_reg__
	rjmp .L14
	subi r19,lo8(-(1))
	ldi r23,lo8(1)
	std Y+8,r23
.L14:
	movw r30,r24
	adiw r30,1
/* #APP */
 ;  39 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/scenery.c" 1
	lpm r20, Z
	
 ;  0 "" 2
/* #NOAPP */
	std Y+1,r20
	adiw r30,1
/* #APP */
 ;  40 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/scenery.c" 1
	lpm r16, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r30,1
/* #APP */
 ;  41 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/scenery.c" 1
	lpm r15, Z
	
 ;  0 "" 2
/* #NOAPP */
	adiw r24,5
	adiw r30,1
/* #APP */
 ;  41 "/home/datastream/dev/uzebox-master/demos/Operation Wolf/src/scenery.c" 1
	lpm r17, Z
	
 ;  0 "" 2
/* #NOAPP */
	mov r20,r19
	ldi r21,0
	movw r22,r20
	subi r22,lo8(-(wolf_scenery_pending))
	sbci r23,hi8(-(wolf_scenery_pending))
	movw r2,r22
	movw r30,r22
	ld r20,Z
	ldd r31,Y+8
	and r20,r31
	brne .+2
	rjmp .L15
	cpse r6,__zero_reg__
	rjmp .L16
.L20:
	ldd r18,Y+1
	lsl r18
	std Y+9,r18
	lsl r16
	sub r16,r18
	mov r30,r15
	lsl r30
	lsl r30
	ldi r25,lo8(8)
	mov r15,r25
	add r15,r30
	lsl r17
	lsl r17
	subi r17,lo8(-(8))
	mov r10,r18
	mov r11,__zero_reg__
	movw r24,r10
	subi r24,-64
	sbc r25,__zero_reg__
	cpi r18,lo8(-64)
	brsh .L18
	movw r24,r10
.L18:
	mov r7,r15
	mov r18,r17
	ldi r19,0
	movw r20,r18
	subi r20,1
	sbc r21,__zero_reg__
	std Y+5,r21
	std Y+4,r20
	mov r12,r16
	mov r13,__zero_reg__
	movw r4,r12
	ldi r21,1
	sub r4,r21
	sbc r5,__zero_reg__
	movw r22,r4
	subi r22,lo8(-(work))
	sbci r23,hi8(-(work))
	std Y+2,r23
	std Y+1,r22
	movw r30,r24
	subi r30,-64
	sbci r31,-2
	std Y+7,r31
	std Y+6,r30
	rjmp .L19
.L16:
	cpse r18,r14
	rjmp .L15
	rjmp .L20
.L27:
	mov r18,r16
	ldi r20,0
	ldd r22,Y+9
	mov r24,r7
	call WolfBackground
	cpse r7,r15
	rjmp .L44
.L21:
	inc r7
.L19:
	cp r7,r17
	brlo .L27
	rjmp .L45
.L44:
	mov r8,r7
	mov r9,__zero_reg__
	ldd r18,Y+4
	ldd r19,Y+5
	cp r8,r18
	cpc r9,r19
	breq .L21
	lds r24,work
	mov r18,r24
	andi r18,lo8(15)
	andi r24,lo8(-16)
	sts work,r24
	ldi r19,lo8(1)
.L22:
	mov r24,r19
	ldi r25,0
	cp r24,r4
	cpc r25,r5
	brge .L46
	movw r30,r24
	subi r30,lo8(-(work))
	sbci r31,hi8(-(work))
	ld r24,Z
	or r18,r24
	st Z,__zero_reg__
	subi r19,lo8(-(1))
	rjmp .L22
.L46:
	ldd r30,Y+1
	ldd r31,Y+2
	ld r24,Z
	mov r25,r24
	andi r25,lo8(-16)
	or r25,r18
	std Y+3,r25
	andi r24,lo8(15)
	st Z,r24
	call bus_wait
	ldi r31,lo8(1)
	sts video_busy,r31
	mov r9,r8
	clr r8
	lsl r9
	ldd r18,Y+3
	tst r18
	breq .L24
	ldd r22,Y+6
	ldd r23,Y+7
	add r22,r8
	adc r23,r9
	ldi r24,lo8(1)
	ldd r19,Y+9
	cpi r19,lo8(-64)
	brsh .L25
	ldi r24,0
.L25:
	movw r18,r12
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	call SpiRamWriteFrom
.L24:
	add r8,r10
	adc r9,r11
	movw r18,r12
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	movw r22,r8
	lds r24,back_buffer
	call SpiRamWriteFrom
	ldd r20,Y+9
	cpi r20,lo8(64)
	brsh .L26
	movw r22,r8
	inc r23
	movw r18,r12
	ldi r20,lo8(work)
	ldi r21,hi8(work)
	lds r24,back_buffer
	call SpiRamWriteFrom
.L26:
	sts video_busy,__zero_reg__
	rjmp .L21
.L45:
	tst r6
	breq .L28
	ldd r21,Y+8
	com r21
	movw r30,r2
	ld r24,Z
	and r21,r24
	st Z,r21
	sts wolf_scenery_phase,__zero_reg__
	rjmp .L11
.L28:
	lds r24,back_buffer
	ldi r31,lo8(32)
	mul r24,r31
	movw r24,r0
	clr __zero_reg__
	ori r24,lo8(64)
	or r14,r24
	sts wolf_scenery_phase,r14
	rjmp .L11
.L15:
	inc r14
	ldi r20,lo8(32)
	cpse r14,r20
	rjmp .L29
.L11:
/* epilogue start */
	adiw r28,9
	ldi r30, lo8(18)
	jmp __epilogue_restores__ + ((18 - 18) * 2)
	.size	WolfSceneryDraw, .-WolfSceneryDraw
	.section	.progmem.data.regions,"a",@progbits
	.type	regions, @object
	.size	regions, 160
regions:
	.byte	0
	.byte	57
	.byte	60
	.byte	6
	.byte	8
	.byte	0
	.byte	61
	.byte	64
	.byte	6
	.byte	8
	.byte	0
	.byte	65
	.byte	68
	.byte	6
	.byte	8
	.byte	0
	.byte	100
	.byte	103
	.byte	1
	.byte	4
	.byte	0
	.byte	105
	.byte	108
	.byte	1
	.byte	4
	.byte	0
	.byte	100
	.byte	103
	.byte	6
	.byte	9
	.byte	0
	.byte	105
	.byte	108
	.byte	6
	.byte	9
	.byte	2
	.byte	9
	.byte	13
	.byte	9
	.byte	11
	.byte	2
	.byte	53
	.byte	57
	.byte	9
	.byte	11
	.byte	2
	.byte	90
	.byte	93
	.byte	9
	.byte	11
	.byte	3
	.byte	82
	.byte	85
	.byte	9
	.byte	12
	.byte	3
	.byte	87
	.byte	90
	.byte	9
	.byte	12
	.byte	3
	.byte	40
	.byte	42
	.byte	3
	.byte	5
	.byte	3
	.byte	104
	.byte	106
	.byte	3
	.byte	5
	.byte	4
	.byte	48
	.byte	52
	.byte	8
	.byte	10
	.byte	4
	.byte	54
	.byte	58
	.byte	8
	.byte	10
	.byte	4
	.byte	80
	.byte	84
	.byte	8
	.byte	10
	.byte	4
	.byte	86
	.byte	90
	.byte	8
	.byte	10
	.byte	4
	.byte	112
	.byte	116
	.byte	8
	.byte	10
	.byte	4
	.byte	118
	.byte	122
	.byte	8
	.byte	10
	.byte	4
	.byte	17
	.byte	19
	.byte	5
	.byte	8
	.byte	4
	.byte	21
	.byte	23
	.byte	5
	.byte	8
	.byte	5
	.byte	34
	.byte	37
	.byte	6
	.byte	7
	.byte	5
	.byte	38
	.byte	41
	.byte	6
	.byte	7
	.byte	5
	.byte	42
	.byte	45
	.byte	6
	.byte	7
	.byte	5
	.byte	34
	.byte	37
	.byte	8
	.byte	9
	.byte	5
	.byte	38
	.byte	41
	.byte	8
	.byte	9
	.byte	5
	.byte	42
	.byte	45
	.byte	8
	.byte	9
	.byte	5
	.byte	39
	.byte	40
	.byte	1
	.byte	3
	.byte	5
	.byte	41
	.byte	42
	.byte	1
	.byte	3
	.byte	0
	.byte	57
	.byte	60
	.byte	9
	.byte	10
	.byte	0
	.byte	65
	.byte	68
	.byte	9
	.byte	10
	.ident	"GCC: (GNU) 5.4.0"
