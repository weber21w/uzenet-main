/* Native AVR assembly baseline imported from video.
 * Compiler-derived from the retained C references; no speed gain implied.
 * Original copyright/license notices apply; see LICENSES.md.
 * This is a maintained production source, not a generated build artifact.
 */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
.Ltext0:
	.comm	rcproam_vm_ready,1,1
	.comm	rcproam_vm_takeover_pending,1,1
	.comm	rcproam_vm_diag_color,1,1
	.section	.bss.font_tile_index,"aw",@nobits
	.type	font_tile_index, @object
	.size	font_tile_index, 1
font_tile_index:
	.zero	1
	.section	.text.InitializeVideoMode,"ax",@progbits
.global	InitializeVideoMode
	.type	InitializeVideoMode, @function
InitializeVideoMode:
.LFB0:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts rcproam_vm_ready,__zero_reg__
	sts rcproam_vm_takeover_pending,__zero_reg__
	sts rcproam_vm_diag_color,__zero_reg__
	sts font_tile_index,__zero_reg__
	sbi 0x2,4
	sbi 0xb,6
	sbi 0x1,4
	sbi 0xa,6
	ldi r24,lo8(80)
	out 0x2c,r24
	ldi r24,lo8(1)
	out 0x2d,r24
	in r24,0x4
	ori r24,lo8(-96)
	out 0x4,r24
	call RcProAmVmResetRamTiles
.LVL0:
	out 0x1e,__zero_reg__
	ldi r24,lo8(-128)
	out 0x2a,r24
	out 0x2b,__zero_reg__
/* epilogue start */
	ret
.LFE0:
	.size	InitializeVideoMode, .-InitializeVideoMode
	.section	.text.VideoModeVsync,"ax",@progbits
.global	VideoModeVsync
	.type	VideoModeVsync, @function
VideoModeVsync:
.LFB1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts rcproam_vm_takeover_pending,__zero_reg__
/* epilogue start */
	ret
.LFE1:
	.size	VideoModeVsync, .-VideoModeVsync
	.section	.text.DisplayLogo,"ax",@progbits
.global	DisplayLogo
	.type	DisplayLogo, @function
DisplayLogo:
.LFB2:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
/* epilogue start */
	ret
.LFE2:
	.size	DisplayLogo, .-DisplayLogo
	.section	.text.WaitVsync,"ax",@progbits
.global	WaitVsync
	.type	WaitVsync, @function
WaitVsync:
.LFB3:
.LVL1:
	push r28
.LCFI0:
	push r29
.LCFI1:
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	movw r28,r24
.LVL2:
.L5:
	cp __zero_reg__,r28
	cpc __zero_reg__,r29
	brlt .L6
/* epilogue start */
	pop r29
	pop r28
.LVL3:
	ret
.LVL4:
.L6:
	call GetVsyncFlag
.LVL5:
	tst r24
	breq .L6
	call ClearVsyncFlag
.LVL6:
	sbiw r28,1
.LVL7:
	rjmp .L5
.LFE3:
	.size	WaitVsync, .-WaitVsync
	.section	.text.RcProAmVmSetReady,"ax",@progbits
.global	RcProAmVmSetReady
	.type	RcProAmVmSetReady, @function
RcProAmVmSetReady:
.LFB4:
.LVL8:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r25,lo8(1)
	cpse r24,__zero_reg__
	rjmp .L11
	ldi r25,0
.L11:
	sts rcproam_vm_ready,r25
	cpse r24,__zero_reg__
	rjmp .L10
	sts rcproam_vm_takeover_pending,__zero_reg__
.L10:
/* epilogue start */
	ret
.LFE4:
	.size	RcProAmVmSetReady, .-RcProAmVmSetReady
	.section	.text.RcProAmVmSetDiagnostic,"ax",@progbits
.global	RcProAmVmSetDiagnostic
	.type	RcProAmVmSetDiagnostic, @function
RcProAmVmSetDiagnostic:
.LFB5:
.LVL9:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts rcproam_vm_diag_color,r24
	tst r24
	breq .L13
	sts rcproam_vm_ready,__zero_reg__
	sts rcproam_vm_takeover_pending,__zero_reg__
.L13:
/* epilogue start */
	ret
.LFE5:
	.size	RcProAmVmSetDiagnostic, .-RcProAmVmSetDiagnostic
	.section	.text.RcProAmVmPublishFrame,"ax",@progbits
.global	RcProAmVmPublishFrame
	.type	RcProAmVmPublishFrame, @function
RcProAmVmPublishFrame:
.LFB6:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
.LVL10:
	sts rcproam_vm_test_camera_base+1,__zero_reg__
	sts rcproam_vm_test_camera_base,__zero_reg__
	ldi r30,lo8(rcproam_vm)
	ldi r31,hi8(rcproam_vm)
	ldd r24,Z+12
	sts rcproam_vm_test_fine_x,r24
	ldd r24,Z+13
	sts rcproam_vm_test_fine_y,r24
/* epilogue start */
	ret
.LFE6:
	.size	RcProAmVmPublishFrame, .-RcProAmVmPublishFrame
	.section	.text.RcProAmVmCommit,"ax",@progbits
.global	RcProAmVmCommit
	.type	RcProAmVmCommit, @function
RcProAmVmCommit:
.LFB7:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call RcProAmVmBuildRowAddresses
.LVL11:
	call RcProAmVmRefreshRowHeads
.LVL12:
	call RcProAmVmBuildRamTileStream
.LVL13:
	call RcProAmVmBuildHotRows
.LVL14:
	call RcProAmVmPublishFrame
.LVL15:
/* epilogue start */
	ret
.LFE7:
	.size	RcProAmVmCommit, .-RcProAmVmCommit
	.section	.text.RcProAmVmCommitPreparedHeads,"ax",@progbits
.global	RcProAmVmCommitPreparedHeads
	.type	RcProAmVmCommitPreparedHeads, @function
RcProAmVmCommitPreparedHeads:
.LFB8:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call RcProAmVmBuildRowAddresses
.LVL16:
	call RcProAmVmBuildRamTileStream
.LVL17:
	call RcProAmVmBuildHotRows
.LVL18:
	call RcProAmVmPublishFrame
.LVL19:
/* epilogue start */
	ret
.LFE8:
	.size	RcProAmVmCommitPreparedHeads, .-RcProAmVmCommitPreparedHeads
	.section	.text.RcProAmVmCommitPreparedHeadsFast,"ax",@progbits
.global	RcProAmVmCommitPreparedHeadsFast
	.type	RcProAmVmCommitPreparedHeadsFast, @function
RcProAmVmCommitPreparedHeadsFast:
.LFB9:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call RcProAmVmBuildHotRows
.LVL20:
	call RcProAmVmPublishFrame
.LVL21:
/* epilogue start */
	ret
.LFE9:
	.size	RcProAmVmCommitPreparedHeadsFast, .-RcProAmVmCommitPreparedHeadsFast
	.section	.text.SetTileTable,"ax",@progbits
.global	SetTileTable
	.type	SetTileTable, @function
SetTileTable:
.LFB10:
.LVL22:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call RcProAmVmSetFlashTilesBase
.LVL23:
/* epilogue start */
	ret
.LFE10:
	.size	SetTileTable, .-SetTileTable
	.section	.text.SetFontTable,"ax",@progbits
.global	SetFontTable
	.type	SetFontTable, @function
SetFontTable:
.LFB19:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	call RcProAmVmSetFlashTilesBase
/* epilogue start */
	ret
.LFE19:
	.size	SetFontTable, .-SetFontTable
	.section	.text.SetFontTilesIndex,"ax",@progbits
.global	SetFontTilesIndex
	.type	SetFontTilesIndex, @function
SetFontTilesIndex:
.LFB12:
.LVL24:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	sts font_tile_index,r24
/* epilogue start */
	ret
.LFE12:
	.size	SetFontTilesIndex, .-SetFontTilesIndex
	.section	.text.SetTile,"ax",@progbits
.global	SetTile
	.type	SetTile, @function
SetTile:
.LFB13:
.LVL25:
	push r16
.LCFI2:
	push r17
.LCFI3:
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	sbrc r24,7
	rjmp .L25
	sbrc r22,7
	rjmp .L25
.LVL26:
.LBB6:
.LBB7:
	lds r18,rcproam_vm+4
	lds r19,rcproam_vm+4+1
	mov r30,r24
	mov __tmp_reg__,r24
	lsl r0
	sbc r31,r31
	cp r30,r18
	cpc r31,r19
	brsh .L25
	mov r26,r22
	lsl r22
	sbc r27,r27
	lds r22,rcproam_vm+6
	lds r23,rcproam_vm+6+1
.LVL27:
	cp r26,r22
	cpc r27,r23
	brsh .L25
	mov r21,r24
	call __usmulhisi3
	lds r16,rcproam_vm
	lds r17,rcproam_vm+1
	lds r18,rcproam_vm+2
	lds r19,rcproam_vm+3
	add r16,r22
	adc r17,r23
	adc r18,r24
	adc r19,r25
	mov r24,r21
	lsl r21
	sbc r25,r25
	sbc r26,r26
	sbc r27,r27
.LVL28:
	add r24,r16
	adc r25,r17
	adc r26,r18
	adc r27,r19
	movw r22,r24
	mov r24,r26
	call SpiRamWriteU8
.LVL29:
.L25:
/* epilogue start */
.LBE7:
.LBE6:
	pop r17
	pop r16
	ret
.LFE13:
	.size	SetTile, .-SetTile
	.section	.text.SetFont,"ax",@progbits
.global	SetFont
	.type	SetFont, @function
SetFont:
.LFB14:
.LVL30:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	lds r25,font_tile_index
	mov r18,r25
	add r18,r20
	clr r19
	rol r19
	movw r20,r18
.LVL31:
	call SetTile
.LVL32:
/* epilogue start */
	ret
.LFE14:
	.size	SetFont, .-SetFont
	.section	.text.GetTile,"ax",@progbits
.global	GetTile
	.type	GetTile, @function
GetTile:
.LFB15:
.LVL33:
	push r16
.LCFI4:
	push r17
.LCFI5:
/* prologue: function */
/* frame size = 0 */
/* stack size = 2 */
.L__stack_usage = 2
	lds r26,rcproam_vm+4
	lds r27,rcproam_vm+4+1
	cp r24,r26
	cpc __zero_reg__,r27
	brsh .L31
	mov r18,r22
	ldi r19,0
	lds r20,rcproam_vm+6
	lds r21,rcproam_vm+6+1
	cp r18,r20
	cpc r19,r21
	brsh .L31
	mov r20,r24
	call __umulhisi3
.LVL34:
	lds r16,rcproam_vm
	lds r17,rcproam_vm+1
	lds r18,rcproam_vm+2
	lds r19,rcproam_vm+3
	movw r26,r24
	movw r24,r22
.LVL35:
	add r24,r16
	adc r25,r17
	adc r26,r18
	adc r27,r19
	add r24,r20
	adc r25,__zero_reg__
	adc r26,__zero_reg__
	adc r27,__zero_reg__
	movw r22,r24
	mov r24,r26
	call SpiRamReadU8
.LVL36:
.L28:
/* epilogue start */
	pop r17
	pop r16
	ret
.LVL37:
.L31:
	ldi r24,0
.LVL38:
	rjmp .L28
.LFE15:
	.size	GetTile, .-GetTile
	.section	.text.ClearVram,"ax",@progbits
.global	ClearVram
	.type	ClearVram, @function
ClearVram:
.LFB16:
	push r12
.LCFI6:
	push r13
.LCFI7:
	push r14
.LCFI8:
	push r15
.LCFI9:
/* prologue: function */
/* frame size = 0 */
/* stack size = 4 */
.L__stack_usage = 4
	lds r18,rcproam_vm+4
	lds r19,rcproam_vm+4+1
	lds r26,rcproam_vm+6
	lds r27,rcproam_vm+6+1
	call __umulhisi3
	movw r12,r22
	movw r14,r24
.LVL39:
	cp r12,__zero_reg__
	cpc r13,__zero_reg__
	cpc r14,__zero_reg__
	cpc r15,__zero_reg__
	breq .L32
	lds r18,rcproam_vm
	lds r25,rcproam_vm+1
	lds r24,rcproam_vm+2
	mov r22,r18
	mov r23,r25
	call SpiRamSeqWriteStart
.LVL40:
.L34:
	ldi r24,1
	sub r12,r24
	sbc r13,__zero_reg__
	sbc r14,__zero_reg__
	sbc r15,__zero_reg__
.LVL41:
	ldi r24,-1
	cp r12,r24
	cpc r13,r24
	cpc r14,r24
	cpc r15,r24
	brne .L35
	call SpiRamSeqWriteEnd
.LVL42:
.L32:
/* epilogue start */
	pop r15
	pop r14
	pop r13
	pop r12
.LVL43:
	ret
.LVL44:
.L35:
	ldi r24,0
	call SpiRamSeqWriteU8
.LVL45:
	rjmp .L34
.LFE16:
	.size	ClearVram, .-ClearVram
	.text
.Letext0:
