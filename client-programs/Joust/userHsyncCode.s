	push	ZH
	push	ZL

	lds	r18, hfx_stop_line	;(2)
	cp	r22, r18		;(3)	compare stop line against "scanlines remaining"
	brlo	NO_BMP			;(4/5)	branch if remaining lines is less than stop line

	lds	ZH, hfx_flash_ptr_hi
	lds	ZL, hfx_flash_ptr_lo

NO_BMP:
	WAIT	r18, (HSYNC_USABLE_CYCLES-AUDIO_OUT_HSYNC_CYCLES)-5

#if (RESOLUTION_EXT == 1)
	WAIT  r18,     16 + ((32 - SCREEN_TILES_H) * 22)
#endif