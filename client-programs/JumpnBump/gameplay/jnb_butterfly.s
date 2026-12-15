/* Sparse admission retains the build-59 compiler-derived structure.
 * Build 73 adds native SPI motion and computes destination pointers per row. */
	.file	"jnb_butterfly_ref.c"
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
	.section	.text.find_cell,"ax",@progbits
	.type	find_cell, @function
find_cell:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	movw r26,r20
	ldi r30,lo8(rcproam_vm_row_stream)
	ldi r31,hi8(rcproam_vm_row_stream)
.L2:
	subi r24,1
	brcc .L3
	st X,__zero_reg__
.L4:
	ld r24,Z
	cpi r24,lo8(-1)
	breq .L1
	ld r25,X
	add r24,r25
	cp r24,r22
	brlo .L6
.L1:
	movw r24,r30
/* epilogue start */
	ret
.L3:
	ld r25,Z
	adiw r30,2
	cpi r25,lo8(-1)
	brne .L3
	rjmp .L2
.L6:
	subi r24,lo8(-(1))
	st X,r24
	adiw r30,2
	rjmp .L4
	.size	find_cell, .-find_cell
	.section	.text.run_at,"ax",@progbits
	.type	run_at, @function
run_at:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	mov r18,r24
	lds r20,m18_raster_run_count
	ldi r30,lo8(rcproam_vm_row_start+1)
	ldi r31,hi8(rcproam_vm_row_start+1)
	ldi r24,0
.L12:
	ldi r25,lo8(1)
	add r25,r24
	cp r25,r20
	brsh .L10
	ld r19,Z+
	cp r18,r19
	brsh .L13
.L10:
/* epilogue start */
	ret
.L13:
	mov r24,r25
	rjmp .L12
	.size	run_at, .-run_at
	.section	.text.JnbButterflies,"ax",@progbits
.global	JnbButterflies
	.type	JnbButterflies, @function
JnbButterflies:
	ldi r26,lo8(34)
	ldi r27,0
	ldi r30,lo8(gs(1f))
	ldi r31,hi8(gs(1f))
	jmp __prologue_saves__+((18 - 18) * 2)
1:
/* prologue: function */
/* frame size = 34 */
/* stack size = 52 */
.L__stack_usage = 52
	std Y+9,r24
	sts jnb_butterfly_drawn,__zero_reg__
	lds r24,jnb_un_stage
	cpi r24,lo8(3)
	breq .+2
	rjmp .L14
	lds r24,rcproam_vm_ram_tile_used
	cpi r24,lo8(36)
	brne .+2
	rjmp .L14
	/* SPI-only motion state occupies Y+13..32; row base is Y+33. */
	rcall .Lbf_state_args
	call SpiRamReadInto
	movw r24,r28
	adiw r24,13
	rcall JnbButterflyAdvance
	rcall .Lbf_state_args
	call SpiRamWriteFrom
	ldd r17,Y+29
	ldd r15,Y+14
	ldd r4,Y+15
.L18:
	/* World X is a full 16-bit integer; fine phase remains in r15. */
	swap r4
	lsl r4
	mov r18,r15
	lsr r18
	lsr r18
	lsr r18
	or r4,r18
	lds r24,camera_px
	lsr r24
	lsr r24
	lsr r24
	mov r19,r4
	sub r19,r24
	std Y+8,r19
	mov r24,r19
	subi r24,lo8(-(-2))
	cpi r24,lo8(27)
	brlo .+2
	rjmp .L14
	ldd r16,Y+21
	mov r18,r16
	andi r18,248
	std Y+33,r18
	lds r24,camera_py
	mov r30,r16
	sub r30,r24
	sbc r31,r31
	movw r8,r30
	sbrc r31,7
	rjmp .L14
	cpi r30,153
	brlo .+2
	rjmp .L14
	call JnbPrepLinesLeft
	cpi r24,lo8(16)
	brsh .+2
	rjmp .L14
	mov r31,r15
	andi r31,lo8(7)
	std Y+12,r31
	tst r31
	brne .+2
	rjmp .L44
	ldi r18,lo8(2)
	std Y+6,r18
.L20:
	andi r16,lo8(7)
	mov r24,r16
	ldi r25,0
	std Y+11,r25
	std Y+10,r24
	tst r16
	brne .+2
	rjmp .L45
	ldi r25,lo8(2)
	std Y+7,r25
.L21:
	movw r18,r28
	subi r18,-1
	sbci r19,-1
	movw r12,r18
	mov r3,__zero_reg__
	ldi r24,0
.L22:
	movw r10,r12
	mov r6,r24
	mov r5,__zero_reg__
.L28:
	lds r25,camera_py
	ldd r24,Y+33
	subi r24,-8
	sub r24,r25
	cpse r3,__zero_reg__
	rjmp .L24
	movw r24,r8
	ldd r30,Y+10
	ldd r31,Y+11
	sub r24,r30
	sbc r25,r31
	sbrc r25,7
	ldi r24,0
.L24:
	rcall run_at
	ldd r2,Y+8
	add r2,r5
	movw r20,r28
	subi r20,-5
	sbci r21,-1
	mov r22,r2
	rcall find_cell
	movw r30,r24
	ld r25,Z
	cpi r25,lo8(-1)
	brne .+2
	rjmp .L47
	ldd r24,Y+5
	add r25,r24
	cpse r2,r25
	rjmp .L47
	ldd r24,Z+1
.L26:
	movw r30,r10
	st Z+,r24
	movw r10,r30
	ldi r25,lo8(1)
	cpi r24,lo8(-1)
	breq .L27
	ldi r25,0
.L27:
	add r6,r25
	inc r5
	ldd r31,Y+6
	cpse r31,r5
	rjmp .L28
	mov r24,r6
	inc r3
	ldi r18,2
	add r12,r18
	adc r13,__zero_reg__
	ldd r19,Y+7
	cpse r19,r3
	rjmp .L22
	lds r24,rcproam_vm_ram_tile_used
	add r24,r6
	cpi r24,lo8(37)
	brlo .+2
	rjmp .L14
	movw r24,r28
	adiw r24,1
	movw r2,r24
	/* Row address divided by two, then combined with the world tile X. */
	ldd r24,Y+33
	ldi r25,44
	mul r24,r25
	add r4,r0
	mov r5,r1
	clr __zero_reg__
	adc r5,__zero_reg__
	mov r7,__zero_reg__
	ldi r24,0
.L30:
	movw r14,r2
	mov r22,r24
	mov r11,__zero_reg__
	mov r10,__zero_reg__
.L36:
	movw r30,r14
	ld r24,Z+
	movw r14,r30
	cpi r24,lo8(-1)
	breq .+2
	rjmp .L31
	lds r25,camera_py
	ldd r24,Y+33
	subi r24,-8
	sub r24,r25
	cpse r7,__zero_reg__
	rjmp .L33
	movw r24,r8
	ldd r18,Y+10
	ldd r19,Y+11
	sub r24,r18
	sbc r25,r19
	sbrc r25,7
	ldi r24,0
.L33:
	rcall run_at
	movw r20,r28
	subi r20,-5
	sbci r21,-1
	ldd r6,Y+8
	add r6,r10
	mov r22,r6
	rcall find_cell
	movw r12,r24
	ldd r24,Y+5
	sub r6,r24
	movw r30,r12
	ld r25,Z
	cpi r25,lo8(-1)
	breq .L35
	mov r24,r6
	com r24
	add r24,r25
	st Z,r24
.L35:
	movw r24,r12
	subi r24,lo8(rcproam_vm_row_stream)
	sbci r25,hi8(rcproam_vm_row_stream)
	ldd r18,Y+9
	sub r18,r24
	sbc r19,r19
	movw r20,r18
	movw r22,r12
	movw r24,r12
	adiw r24,2
	call memmove
	ldd r19,Y+9
	subi r19,lo8(-(2))
	std Y+9,r19
	lds r18,rcproam_vm_ram_tile_used
	ldi r24,lo8(1)
	add r24,r18
	sts rcproam_vm_ram_tile_used,r24
	movw r30,r12
	st Z,r6
	std Z+1,r18
	movw r30,r14
	sbiw r30,1
	st Z,r18
	ldi r31,lo8(64)
	mul r18,r31
	movw r18,r0
	clr __zero_reg__
	subi r18,lo8(-(rcproam_vm_ram_tiles))
	sbci r19,hi8(-(rcproam_vm_ram_tiles))
	movw r24,r4
	add r24,r10
	adc r25,r11
	ldi r20,lo8(8)
	ldi r22,0
	lsl r24
	rol r25
	call JnbFetchBackgroundRows
	ldi r22,lo8(1)
.L31:
	ldi r18,-1
	sub r10,r18
	sbc r11,r18
	ldd r19,Y+6
	cp r10,r19
	brsh .+2
	rjmp .L36
	mov r24,r22
	inc r7
	ldi r25,2
	add r2,r25
	adc r3,__zero_reg__
	ldi r30,-96
	sub r4,r30
	ldi r30,-2
	sbc r5,r30
	ldd r31,Y+7
	cpse r31,r7
	rjmp .L30
	mov r15,r17
	andi r17,lo8(127)
	cpi r17,lo8(6)
	brlo .L38
	ldi r24,lo8(10)
	sub r24,r17
	mov r17,r24
.L38:
    /* One destination row pointer per touched cell, not per opaque pixel. */
    mov r2,r22
    ldd r14,Y+12
    ldi r18,16
    mul r17,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(jnb_butterfly_bits))
    sbci r31,hi8(-(jnb_butterfly_bits))
    movw r10,r30
    mov r30,r17
    lsl r30
    lsl r30
    clr r31
    subi r30,lo8(-(jnb_butterfly_palettes))
    sbci r31,hi8(-(jnb_butterfly_palettes))
    movw r6,r30
    clr r17
.Lbf_pixel_row:
    mov r19,r16
    add r19,r17
    mov r24,r19
    andi r24,8
    lsr r24
    lsr r24
    movw r30,r28
    adiw r30,1
    add r30,r24
    adc r31,r1
    ld r20,Z+
    ld r21,Z
    andi r19,7
    lsl r19
    lsl r19
    lsl r19
    ldi r18,64
    mul r20,r18
    movw r24,r0
    clr r1
    add r24,r19
    adc r25,r1
    subi r24,lo8(-(rcproam_vm_ram_tiles))
    sbci r25,hi8(-(rcproam_vm_ram_tiles))
    movw r4,r24
    mul r21,r18
    movw r24,r0
    clr r1
    add r24,r19
    adc r25,r1
    subi r24,lo8(-(rcproam_vm_ram_tiles))
    sbci r25,hi8(-(rcproam_vm_ram_tiles))
    movw r12,r24
    movw r30,r10
    lpm r9,Z+
    lpm r8,Z+
    movw r10,r30
    clr r3
.Lbf_pixel:
    mov r24,r9
    swap r24
    lsr r24
    lsr r24
    andi r24,3
    breq .Lbf_transparent
    movw r30,r6
    add r30,r24
    adc r31,r1
    lpm r18,Z
    mov r24,r3
    sbrs r15,7
    rjmp 1f
    ldi r24,7
    sub r24,r3
1:  add r24,r14
    movw r26,r4
    sbrc r24,3
    movw r26,r12
    andi r24,7
    add r26,r24
    adc r27,r1
    st X,r18
.Lbf_transparent:
    lsl r8
    rol r9
    lsl r8
    rol r9
    inc r3
    ldi r18,8
    cp r3,r18
    brne .Lbf_pixel
    inc r17
    cpi r17,8
    breq 2f
    rjmp .Lbf_pixel_row
2:
    ldi r24,1
    sts jnb_butterfly_drawn,r24
    cpse r2,r1
    rcall JnbRefreshHotHeads
.L14:
/* epilogue start */
	adiw r28,34
	ldi r30, lo8(18)
	jmp __epilogue_restores__ + ((18 - 18) * 2)
.L44:
	ldi r19,lo8(1)
	std Y+6,r19
	rjmp .L20
.L45:
	ldi r30,lo8(1)
	std Y+7,r30
	rjmp .L21
.L47:
	ldi r24,lo8(-1)
	rjmp .L26
	.size	JnbButterflies, .-JnbButterflies
.Lbf_state_args:
    ldi r18,20
    clr r19
    movw r20,r28
    subi r20,-13
    sbci r21,-1
    ldi r22,0xb0
    ldi r23,0xd0
    clr r24
    ret
.global	jnb_butterfly_drawn
	.section	.bss.jnb_butterfly_drawn,"aw",@nobits
	.type	jnb_butterfly_drawn, @object
	.size	jnb_butterfly_drawn, 1
jnb_butterfly_drawn:
	.zero	1
.global	jnb_butterfly_palettes
	.section	.progmem.data.jnb_butterfly_palettes,"a",@progbits
	.type	jnb_butterfly_palettes, @object
	.size	jnb_butterfly_palettes, 24
jnb_butterfly_palettes:
 .byte 0,47,55,1,0,47,63,1,0,31,63,1,0,1,63,31,0,1,63,47,0,1,55,47
.global	jnb_butterfly_bits
	.section	.progmem.data.jnb_butterfly_bits,"a",@progbits
	.type	jnb_butterfly_bits, @object
	.size	jnb_butterfly_bits, 96
jnb_butterfly_bits:
	.byte	5
	.byte	32
	.byte	21
	.byte	-96
	.byte	85
	.byte	-95
	.byte	21
	.byte	112
	.byte	15
	.byte	-4
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	20
	.byte	-88
	.byte	85
	.byte	-96
	.byte	85
	.byte	112
	.byte	15
	.byte	-4
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	86
	.byte	-86
	.byte	85
	.byte	120
	.byte	15
	.byte	-4
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	84
	.byte	42
	.byte	-91
	.byte	-86
	.byte	-1
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	84
	.byte	42
	.byte	-91
	.byte	-86
	.byte	-68
	.byte	10
	.byte	63
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	1
	.byte	84
	.byte	10
	.byte	-91
	.byte	42
	.byte	-68
	.byte	10
	.byte	-68
	.byte	2
	.byte	-116
	.ident	"GCC: (GNU) 7.3.0"
.global __do_clear_bss
