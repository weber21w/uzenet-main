/* Hand-optimized video.o kernel routines:
 *   SetSpriteVisibility, ProcessSprites, DisplayLogo, InitializeVideoMode,
 *   VideoModeVsync, SetPalette, WaitVsync. */

	.section .text.SetSpriteVisibility,"ax",@progbits
.global SetSpriteVisibility
	.type SetSpriteVisibility,@function
SetSpriteVisibility:
	sts spritesOn,r24
	ret
	.size SetSpriteVisibility,.-SetSpriteVisibility

	.section .text.ProcessSprites,"ax",@progbits
.global ProcessSprites
	.type ProcessSprites,@function
ProcessSprites:
	sts free_tile_index,r1
	lds r24,spritesOn
	tst r24
	breq 1f
	sts arcade_draw_closed,r1
	jmp ArcadeDrawActors
1:
	ret
	.size ProcessSprites,.-ProcessSprites

	.section .text.DisplayLogo,"ax",@progbits
.global DisplayLogo
	.type DisplayLogo,@function
DisplayLogo:
	ret
	.size DisplayLogo,.-DisplayLogo

	.section .text.InitializeVideoMode,"ax",@progbits
.global InitializeVideoMode
	.type InitializeVideoMode,@function
InitializeVideoMode:
	ldi r24,0xe0
	sts sprites,r24
	ldi r30,lo8(vram)
	ldi r31,hi8(vram)
	ldi r24,0x85
	ldi r25,hi8(vram+1009)
1:
	st Z+,r24
	cpi r30,lo8(vram+1009)
	cpc r31,r25
	brne 1b
	ret
	.size InitializeVideoMode,.-InitializeVideoMode

	.section .text.VideoModeVsync,"ax",@progbits
.global VideoModeVsync
	.type VideoModeVsync,@function
VideoModeVsync:
	rjmp ProcessSprites
	.size VideoModeVsync,.-VideoModeVsync

	.section .text.SetPalette,"ax",@progbits
.global SetPalette
	.type SetPalette,@function
SetPalette:
	movw r20,r24
	ldi r18,lo8(PaletteExtendedToStandardTable)
	ldi r19,hi8(PaletteExtendedToStandardTable)
	ldi r26,lo8(palette)
	ldi r27,hi8(palette)
	ldi r23,226
1:
	movw r30,r18
	lpm r25,Z+
	movw r18,r30
	andi r25,15
	cp r25,r22
	brsh 2f
	movw r30,r20
	add r30,r25
	adc r31,r1
	lpm r24,Z
	st X+,r24
	rjmp 3f
2:
	st X+,r1
3:
	dec r23
	brne 1b
	ret
	.size SetPalette,.-SetPalette

	.section .text.WaitVsync,"ax",@progbits
.global WaitVsync
	.type WaitVsync,@function
WaitVsync:
	sbrc r25,7
	ret
	sbiw r24,0
	brne 1f
	ret
1:
	push r28
	push r29
	movw r28,r24
2:
	call NetTxPump
	rcall GetVsyncFlag
	tst r24
	breq 2b
	rcall ClearVsyncFlag
	sbiw r28,1
	brne 2b
	pop r29
	pop r28
	ret
	.size WaitVsync,.-WaitVsync
