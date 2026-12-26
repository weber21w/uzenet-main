/*
 *  Uzebox Kernel - Mode 3
 *  Copyright (C) 2009  Alec Bourque
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 *  Uzebox is a reserved trade mark
*/

;***************************************************
; Video Mode 3: 28x28 (224x224 pixels) using 8x8 tiles
; with overlay & sprites X flipping.
;
; If the SCROLLING build parameter=0, the scrolling 
; code is removed and the screen resolution 
; increase to 30*28 tiles.
; 
;***************************************************	

.global vram
.global ram_tiles
.global ram_tiles_restore
.global sprites
.global overlay_vram
.global Screen
.global SetSpritesTileTable
.global CopyTileToRam
.global BlitSprite4bpp
.extern pallet
#if MAP == 2 || MAP == 9 || MAP == 27
#include "foreground_mask.s"
#endif
#if MAP == 4 || MAP == 7
.global BlitSprite
.extern SpecialSprites
#endif
#if MAP == 20
#include "../../data/graphics/map20/tileoffsets.inc"
.extern MapTiles
#endif

;Screen Sections Struct offsets
#define scrollX				0
#define scrollY				1
#define sectionHeight		2
#define vramBaseAdressLo	3
#define vramBaseAdressHi	4
#define tileTableAdressLo	5
#define tileTableAdressHi	6
#define wrapLine			7
#define flags				8
#define scrollXcoarse		9
#define scrollXfine			10		
#define vramRenderAdressLo	11
#define vramRenderAdressHi	12
#define vramWrapAdressLo	13
#define vramWrapAdressHi	14

;Sprites Struct offsets
#define sprPosX  0
#define sprPosY  1
#define sprTileIndex_lo 2
#define sprFlags 3

#define SPRITE_FLIP_X_BIT 0


.section .bss
	.align 5
	vram: 	  				.space VRAM_SIZE ;MUST be aligned to 32 bytes
	
	#if SCROLLING == 1
		overlay_vram:			.space VRAM_TILES_H*OVERLAY_LINES
	#endif

	.align 1
	sprites:				.space SPRITE_STRUCT_SIZE*MAX_SPRITES
	ram_tiles:				.space RAM_TILES_COUNT*TILE_HEIGHT*TILE_WIDTH
	ram_tiles_restore:  	.space RAM_TILES_COUNT*3 ;vram addr|Tile
; GCC14-PORT (upstream candidate): binutils >= 2.38 rejects data values in .bss
;   ("attempt to store non-zero value in section .bss"). Old gas silently
;   reserved one byte per '.byte N' / two per '.word N' and discarded N, so
;   '.space 1' / '.space 2' below give an identical RAM layout on old and new
;   toolchains.
	sprites_tiletable_lo: 	.space 1
	sprites_tiletable_hi: 	.space 1
#ifdef MEGABOMBER_COPROC
	.global mb_chat_color
	.global mb_chat_line
	mb_chat_color:			.space 1
	mb_chat_line:			.space 38
#endif
	#if SCROLLING == 1
	vram_linear_buf:		.space 30
	#endif

	#if SCROLLING == 1
		;ScreenType struct members
	Screen:
		overlay_height:			.space 1
		screen_scrollX:			.space 1
		screen_scrollY:			.space 1
	#endif

.section .text

#if SCROLLING == 1

	;***************************************************
	; Mode 3 WITH scrolling
	;***************************************************

	sub_video_mode3:
		;de-activate sync timer interrupts
		;we will need to use the I flag to branch in a critical loop
		ldi ZL,(0<<OCIE1A)
		sts _SFR_MEM_ADDR(TIMSK1),ZL

		;wait cycles to align with next hsync
		ldi r26,lo8(204-2-35+8)
		ldi r27,hi8(204-2-35+8)
		sbiw r26,1
		brne .-4		
		rjmp .

	
		;**********************
		; This block updates the ram_tiles_restore buffer
		; with the actual VRAM. This is required because since the time
		; the process_sprite is executed at VSYNC, the main program may 
		; have altered the vram and wrong/old bakground tiles could
		; be restored.
		;***********************

		;Set ramtiles indexes in VRAM 
		ldi ZL,lo8(ram_tiles_restore);
		ldi ZH,hi8(ram_tiles_restore);

		ldi YL,lo8(vram)
		ldi YH,hi8(vram)

		lds r18,free_tile_index


		clr r16
	upd_loop:	
		ldd XL,Z+0
		ldd XH,Z+1
	
		add XL,YL
		adc XH,YH

		ld r17,X	;currbgtile
		std Z+2,r17

		cp r16,r18
		brsh noov
		mov r17,r16
	noov:
		st X,r17
	
		adiw ZL,3 ;sizeof(ram_tiles_restore)

		inc r16
		cpi r16,RAM_TILES_COUNT
		brlo upd_loop ;23


		;align in time with maximum numbers of ramtile possible
		ldi r16,32
		subi r16,RAM_TILES_COUNT
	wait_loop:
	
		ldi r17,6		;wait same as previous upd_loop
		dec r17
		brne .-4

		dec r16
		brne wait_loop



		;**********************
		; setup scroll stuff
		;**********************
	
		ldi YL,lo8(vram)
		ldi YH,hi8(vram)

		//add X scroll (coarse)
		lds r18,screen_scrollX ;ScreenScrollX
		mov r25,r18
		lsr r18
		lsr r18
		lsr r18 ;/8
		clr r17
		add YL,r18
		adc YH,r17

		;save wrap adress
		movw r12,YL
	

		//add Y scroll (corse)
		lds r16,screen_scrollY ;ScreenScrollY
		mov r22,r16
		lsr r16
		lsr r16
		lsr r16 ;/8
		ldi r17,VRAM_TILES_H
		mul r16,r17
		add YL,r0
		adc YH,r1	
		andi r22,0x7	;fine Y scrolling


		ldi r17,VRAM_TILES_V
		sub r17,r16
		mov r15,r17	;Y tiles to draw before wrapping


		lds r20,tile_table_lo
		lds r21,tile_table_hi
		out _SFR_IO_ADDR(GPIOR1),r20 ;store for later
		out _SFR_IO_ADDR(GPIOR2),r21

		;save main section value	
		movw r10,YL
		mov r23,r22
		mov r24,r15
		mov r9,r25

		;load value for overlay if it's activated (overlay_height>0)
		lds r19,overlay_height	
		cpi r19,0
		in r0, _SFR_IO_ADDR(SREG)

		sbrs r0,SREG_Z
		clr r22
		sbrs r0,SREG_Z
		ldi YL,lo8(overlay_vram)
		sbrs r0,SREG_Z
		ldi YH,hi8(overlay_vram)
		sbrs r0,SREG_Z
		ldi r24,OVERLAY_LINES
		sbrs r0,SREG_Z
		clr r9

		ldi r16,SCREEN_TILES_V*TILE_HEIGHT; total scanlines to draw (28*8)
		mov r8,r16


	;*************************************************************
	; Rendering main loop starts here
	;*************************************************************
	;r8      = Total scanlines to draw
	;r9      = Current section scrollX
	;r10:r11 = Main area begin address
	;r12:r13 = Main area Y wrap adress
	;r15 = Main Y tiles to draw before wrapping
	;r19 = Overlay tiles to draw
	;r22 = Current section tile row
	;r23 = Main section tile row
	;r24 = Current Y tiles to draw before wrapping
	;r25 = Main section scrollX

	next_text_line:	
		;***draw scanline***
		call render_tile_line

		ldi r18,4+11+2
		dec r18
		brne .-4
		nop

		inc r22
		dec r8
		breq text_frame_end

		cpi r22,TILE_HEIGHT ;last char line? 1
		breq next_text_row 

		ldi r16,4
		dec r16
		brne .-4 ;27
		
		;wait to align with next_tile_row instructions (+1 cycle for the breq)
		rjmp .
		rjmp .
		rjmp next_text_line	

	next_text_row:

		clr r22		;current char line			;1	
		adiw YL,VRAM_TILES_H 	;process next line in VRAM ;2

		dec r24		;wrap section?
		brne .+2
		movw YL,r12

		dec r19
		brne .+2
		mov r22,r23	;section tile row
		brne .+2
		movw YL,r10 ;vram adress
		brne .+2
		mov r24,r15 ;Y wrapping
		brne .+2
		mov r9,r25  ;scrollX
			
		rjmp next_text_line






	text_frame_end:

		ldi r18,13
		dec r18
		brne .-4
		nop

		rcall hsync_pulse ;145
	
		clr r1
		call RestoreBackground

		;set vsync flag if beginning of next frame (each two fields)
		ldi r17,1
		lds r16,curr_field
		eor r16,r17
		sts curr_field,r16

		lds r18,curr_frame
		tst r16
		breq .+2
		eor r18,r17
		sts curr_frame,r18

		;set vsync flag if beginning of next frame
		ldi ZL,1
		sts vsync_flag,ZL
	
		cli 

		lds r20,sync_pulse
		subi r20,SCREEN_TILES_V*TILE_HEIGHT
		sts sync_pulse,r20

		;re-activate sync timer interrupts
		ldi ZL,(1<<OCIE1A)
		sts _SFR_MEM_ADDR(TIMSK1),ZL
			
		;clear any pending timer int
		ldi ZL,(1<<OCF1A)
		sts _SFR_MEM_ADDR(TIFR1),ZL






		ret





	;*************************************************
	; RENDER TILE LINE
	;
	; r10     = render line counter (decrementing)
	; r22     = Y offset in tiles
	; Y       = VRAM adress to draw from (must not be modified)
	;
	; Can destroy: r0,r1,r2,r3,r4,r5,r6,r7,r13,r16,r17,r18,r19,r20,r21,Z
	; 
	; cycles  = 1495
	;*************************************************
	render_tile_line:
		push YL
		push YH
		push r23
		push r22
		push r19
		push r13
		push r12
		push r9
	


		;fill the linear line buffer with 29 tiles
		mov r19,YL
		andi r19,0xe0 ;restore bits mask
		ldi XL,lo8(vram_linear_buf)
		ldi XH,hi8(vram_linear_buf)


		cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ;2	
		rcall update_sound_buffer_fast ;27 (destroys Z, r16,r17)
	
	.rept 15
		ld r18,Y
		st X+,r18
		inc YL
		andi YL,31
		or YL,r19 ;restore hi bits
	.endr

		ld r18,Y


		sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN ;2

	.rept 13
		st X+,r18
		inc YL
		andi YL,31
		or YL,r19 ;restore hi bits
		ld r18,Y
	.endr

		st X+,r18


		ldi r18,12
		dec r18
		brne .-4

		;--------------------------
		; Rendering 
		;---------------------------
		ldi YL,lo8(vram_linear_buf)
		ldi YH,hi8(vram_linear_buf)

		;get tile row offset
		ldi r23,TILE_WIDTH ;tile width in pixels
		mul r22,r23

		;compute base adresses for ROM and RAM tiles
		in r16,_SFR_IO_ADDR(GPIOR1) ;tile_table_lo
		in r17,_SFR_IO_ADDR(GPIOR2) ;tile_table_hi
		subi r16,lo8(RAM_TILES_COUNT*TILE_HEIGHT*TILE_WIDTH)
		sbci r17,hi8(RAM_TILES_COUNT*TILE_HEIGHT*TILE_WIDTH)

		add r16,r0
		adc r17,r1
		movw r2,r16			;rom tiles adress

		ldi r16,lo8(ram_tiles)
		ldi r17,hi8(ram_tiles)
		add r16,r0
		adc r17,r1
		movw r4,r16			;ram tiles adress

		ldi r19,TILE_HEIGHT*TILE_WIDTH
		ldi r17,SCREEN_TILES_H-1	;main loop counter


		;handle fine scroll offset
		;lds r22,screenSections+scrollX
		mov r22,r9
		andi r22,0x7		
		mov r14,r22	;pixels to draw on last tile	
		cli			;no trailing pixel to draw (hack, see end: )
		breq .+2
		sei			;some trailing pixel to draw (hack, see end: )

		;get first pixel of last tile in ROM (for ROM tiles fine scroll)
		;and adress of next pixel
		ldd r18,Y+SCREEN_TILES_H
		mul r18,r19 	;tile*width*height
	    add r0,r2    ;add ROM title table address +row offset
	    adc r1,r3
		movw ZL,r0
		lpm r9,Z+	;hold first pixel until end 
		movw r12,ZL ;hold second pixel adress until end

		;compute first tile adress
	    ld r18,Y+     	;load next tile # from VRAM
		cpi r18,RAM_TILES_COUNT
		in r16,_SFR_IO_ADDR(SREG)	;save the carry flag	
		mul r18,r19 	;tile*width*height
		movw r20,r2		;rom tiles	
		sbrc r16,SREG_C
		movw r20,r4		;ram tiles
	    add r0,r20    ;add title table address +row offset
	    adc r1,r21
		movw XL,r0


		;compute second tile adress
	    ld r18,Y+     	;load next tile # from VRAM
		cpi r18,RAM_TILES_COUNT
		in r7,_SFR_IO_ADDR(SREG)	;save the carry flag
		bst r7,SREG_C
		mul r18,r19 	;tile*width*height
		movw r20,r2		;rom tiles
		brtc .+2
		movw r20,r4		;ram tiles
	    add r0,r20      ;add title table address +row offset
	    adc r1,r21
		movw ZL,r0
		movw r6,ZL		;push Z


	do_fine_scroll:
		;output 1st tile with fine scroll offset 
		clr r0
		add XL,r22	;add fine offset
		adc XH,r0

		;compute jump offset
		ldi r23,3
		mul r22,r23 ;3 instructions
	
		sbrs r16,SREG_C
		rjmp rom_fine_scroll

	/***FINE SCROLL RAM LOOP***/
	ram_fine_scroll:
		rjmp .
		ldi r22,lo8(pm(ram_fine_scroll_loop))
		ldi r23,hi8(pm(ram_fine_scroll_loop))
		add r22,r0
		adc r23,r1
		push r22
		push r23	
		ret
 ;jump into ram_fine_scroll_loop
	ram_fine_scroll_loop:
		.rept 8
			ld r16,X+
			lpm
			out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 
		.endr

		;branch to tile #2
		brtc romloop
		rjmp ramloop

	/***FINE SCROLL ROM LOOP***/
	rom_fine_scroll:
		movw ZL,XL
		ldi r22,lo8(pm(rom_fine_scroll_loop))	
		ldi r23,hi8(pm(rom_fine_scroll_loop))
		add r22,r0
		adc r23,r1
		push r22
		push r23	
		ret

	rom_fine_scroll_loop:
		.rept 8
			lpm r16,Z+
			rjmp .
			out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 
		.endr 
	
		movw ZL,r6		;restore Z for tile #2

		;branch to tile #2
		brts ramloop


	
	romloop:
	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 1
	    ld r18,Y+     ;load next tile # from VRAM


	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 2
		mul r18,r19 ;tile*width*height


	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 3
		cpi r18,RAM_TILES_COUNT		;is tile in RAM or ROM? (RAM tiles have indexes<RAM_TILES_COUNT)
		in r6,_SFR_IO_ADDR(SREG)	;save the carry flag


	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 4
		brsh .+2		;skip if next tile is in ROM	
		movw r20,r4 	;load RAM title table address +row offset	
   
	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 5
	    bst r6,SREG_C	;store carry state in T flag for later branch
		add r0,r20		;add tile table address +row offset lsb
    
	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 6
		adc r1,r21		;add title table address +row offset msb
		dec r17			;decrement tiles to draw on line

   
	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 7   
	    lpm r16,Z+

		breq end	
	    movw ZL,r0   	;copy next tile adress

	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 8   
	    brtc romloop
	
		rjmp .

	ramloop:

	    ld r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 1
	    ld r18,Y+     ;load next tile # from VRAM

	    ld r16,Z+ 
		nop   
		out _SFR_IO_ADDR(DATA_PORT),r16 		;pixel 2
		mul r18,r19 ;tile*width*height


	    ld r16,Z+
		nop
		out _SFR_IO_ADDR(DATA_PORT),r16         ;pixel 3
		cpi r18,RAM_TILES_COUNT
		in r6,_SFR_IO_ADDR(SREG)	;save the carry flag
		bst r6,SREG_C
   

	    ld r16,Z+
		out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 4
		brts .+2 
		movw r20,r2 	;ROM title table address +row offset	
   
   
	    ld r16,Z+
	    add r0,r20    ;add title table address +row offset
		out _SFR_IO_ADDR(DATA_PORT),r16       ;pixel 5
	    adc r1,r21
		rjmp .
    
		ld r16,Z+		
		out _SFR_IO_ADDR(DATA_PORT),r16       ;pixel 6
		ld r7,Z+
	    ld r16,Z+	
	
		movw ZL,r0
		out _SFR_IO_ADDR(DATA_PORT),r7      ;pixel 7   
	    rjmp .
	
	    dec r17
	    breq end
	
		nop
		out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 8   
	
	    brtc romloop
		rjmp ramloop
	
	end:
		out _SFR_IO_ADDR(DATA_PORT),r16  	;pixel 8
		brid end_fine_scroll				;hack: interrupt flag=0 => no fine offset pixel to draw
		brtc end_rom_fine_scroll_loop

	/***END RAM LOOP***/
		movw ZL,r0
	end_ram_fine_scroll_loop:
		ld r16,Z+
		out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 
		dec r14
		brne end_ram_fine_scroll_loop
		rjmp end_fine_scroll_ram

	/***END ROM LOOP***/
	end_rom_fine_scroll_loop:
		movw ZL,r12
		nop
		out _SFR_IO_ADDR(DATA_PORT),r9        ;output saved 1st pixel
		dec r14
		breq end_fine_scroll_rom
	
	.rept 6
		lpm r16,Z+		
		out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 
		dec r14
		breq end_fine_scroll_rom
	.endr

	end_fine_scroll:	
		nop
	end_fine_scroll_rom:
		nop
	end_fine_scroll_ram:
		clr r16	
		out _SFR_IO_ADDR(DATA_PORT),r16   

		pop r9
		pop r12
		pop r13
		pop r19
		pop r22
		pop r23
		pop YH
		pop YL

		ret


#else


	;***************************************************
	; Mode 3 with NO scrolling
	;***************************************************	
	sub_video_mode3:

		;wait cycles to align with next hsync
		; The normal EX scanline mixer keeps the same HSYNC rising edge as the
		; MIDI inline mixer but returns 80 cycles later.  Compensation is made
		; in the fixed maximum-RAM-tile wait below so the first rendered line
		; begins at the same phase.
		; render_lines_count's normal-video gate in uzeboxVideoEngineCore.s adds
		; three cycles before this call. Seven loop iterations make this wait
		; 22 cycles instead of 25, preserving the original visible-line phase.
		ldi r16,7
		dec r16
		brne .-4		
		nop


		;Set ramtiles indexes in VRAM 
		ldi ZL,lo8(ram_tiles_restore);
		ldi ZH,hi8(ram_tiles_restore);

		ldi YL,lo8(vram)
		ldi YH,hi8(vram)

		lds r18,free_tile_index


		clr r16
	upd_loop:	
		ldd XL,Z+0
		ldd XH,Z+1
	
		add XL,YL
		adc XH,YH

		ld r17,X	;currbgtile
		std Z+2,r17

		cp r16,r18
		brsh noov
		mov r17,r16
	noov:
		st X,r17
	
		adiw ZL,3 ;sizeof(ram_tiles_restore)

		inc r16
		cpi r16,RAM_TILES_COUNT
		brlo upd_loop ;23



#ifdef MEGABOMBER_COPROC
		; Coprocessor scanline mixer (176 cycles): exact entry alignment so row 53
		; and row 230 both hit 1820 cycles with zero HSync phase error.
		ldi r16,73-9-RAM_TILES_COUNT-1
#elif defined(MEGABOMBER_ADPCM)
		; Tower scanline mixer returns 80 cycles later than the old inline path.
		; Four fewer 21-cycle wait iterations recover 84 cycles; the four NOPs
		; after the loop add four back for an exact -80-cycle compensation.
		ldi r16,73-10-RAM_TILES_COUNT-1
#else
		ldi r16,73-6-RAM_TILES_COUNT-1 ; timer-row removal pointer-select compensation
#endif
	wait_loop:
	
		ldi r17,6
		dec r17
		brne .-4

		dec r16
		brne wait_loop
#ifdef MEGABOMBER_COPROC
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
#elif defined(MEGABOMBER_ADPCM)
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
#else
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
		nop
#endif

		ldi YL,lo8(vram)
		ldi YH,hi8(vram)
		; Pass326: the timer/status row is fully gone. Gameplay and GUI both
		; scan VRAM row 0. Keep the retired selector's seven-cycle budget so the
		; established horizontal phase of Mode 3 is unchanged.
		nop
		nop
		nop
		nop
		nop
		nop
		nop

		ldi r16,SCREEN_TILES_V*TILE_HEIGHT; total scanlines to draw (22*8)
		mov r10,r16
		clr r22
		ldi r23,TILE_WIDTH ;tile width in pixels





	next_text_line:	
		rcall hsync_pulse ;3+144=147

#ifdef MEGABOMBER_COPROC
		; Coprocessor mixer (176 cycles) returns 32 cycles later than the
		; 144-cycle baseline after the unchanged HSYNC edge: -11 iterations + 1 NOP.
		ldi r19,43 - 4 + CENTER_ADJUSTMENT - 6 - 11
		dec r19
		brne .-4
		nop
#elif defined(MEGABOMBER_ADPCM)
		; Direct Tower ADPCM returns 80 cycles later after the unchanged HSYNC
		; edge.  Remove 27 loop iterations (-81) and add one NOP (+1).
		ldi r19,43 - 4 + CENTER_ADJUSTMENT - 6 - 27
		dec r19
		brne .-4
		nop
#else
		; MIDI inline mixer compensation.
#if SOUND_CHANNEL_5_ENABLE
#if MB_NET_TEST
		; UART adds 64 cycles after the audio sample/sync edge. Former
		; 66-cycle delay becomes two cycles (CENTER_ADJUSTMENT is zero).
		.rept 2 + 3 * CENTER_ADJUSTMENT
		nop
		.endr
#else
		; Fifth tone adds 32 cycles after HSYNC: -11 iterations + one NOP.
		ldi r19,43 - 4 + CENTER_ADJUSTMENT - 6 - 11
		dec r19
		brne .-4
		nop
#endif
#else
		ldi r19,43 - 4 + CENTER_ADJUSTMENT - 6
		dec r19
		brne .-4
#endif
#endif

		;***draw line***
		call render_tile_line

		ldi r19,7 + 4 - CENTER_ADJUSTMENT	
		dec r19			
		brne .-4
	
		rjmp .

		dec r10
		breq text_frame_end
	
		inc r22
		lpm ;3 nop

		cpi r22,TILE_HEIGHT ;last char line? 1
		breq next_text_row 
	
		;wait to align with next_tile_row instructions (+1 cycle for the breq)
		lpm ;3 nop
		lpm ;3 nop
		lpm ;3 nop
		nop
		rjmp next_text_line	

	next_text_row:
		clr r22		;current char line			;1	

		clr r0
		ldi r19,VRAM_TILES_H
		add YL,r19
		adc YH,r0

		lpm
		nop

		rjmp next_text_line

	text_frame_end:
#ifdef MEGABOMBER_COPROC
		lds r16,mb_chat_color	;2
		tst r16					;1
		brne chat_strip_begin	;1 (not taken) / 2 (taken)
		ldi r19,4				;1
		dec r19					;11 (4*3-1)
		brne .-4
		nop						;1 (total from dec r10: 1+2+2+1+1+1+11+1 = 20)
	text_frame_finish:
		rcall hsync_pulse ;145
#else
		ldi r19,5
		dec r19			
		brne .-4
		rjmp .

		rcall hsync_pulse ;145
#endif
	
		clr r1
		call RestoreBackground

		;set vsync flag if beginning of next frame (each two fields)
		ldi r17,1
		lds r16,curr_field
		eor r16,r17
		sts curr_field,r16

		lds r18,curr_frame
		tst r16
		breq .+2
		eor r18,r17
		sts curr_frame,r18

		;set vsync flag if beginning of next frame
		ldi ZL,1
		sts vsync_flag,ZL

		;clear any pending timer int
		ldi ZL,(1<<OCF1A)
		sts _SFR_MEM_ADDR(TIFR1),ZL



		clr r1


		ret
#ifdef MEGABOMBER_COPROC
	;*************************************************
	; 38-column 6x7 monochrome bottom-border chat strip
	; Draws 2 black gap lines + 7 glyph rows (9 lines total)
	; using zero Mode-3 RAM tiles and exact 1,820-cycle lines.
	;*************************************************
	chat_strip_begin:
		; 1+2+2+1+2 = 8 cycles elapsed since dec r10; need 12 more -> 20 total
		clr r22					;1 (0..1 = black gap, 2..8 = font rows 0..6)
		ldi r16,9				;1
		mov r10,r16				;1
		ldi r19,3				;1
		dec r19					;8 (3*3-1)
		brne .-4
	chat_strip_line:
		rcall hsync_pulse
		ldi r19,43 - 4 + CENTER_ADJUSTMENT - 6 - 11
		dec r19
		brne .-4
		nop
		call render_chat_line	;exact 1,495 cycles matching render_tile_line
		ldi r19,7 + 4 - CENTER_ADJUSTMENT
		dec r19
		brne .-4
		rjmp .
		dec r10					;1
		breq chat_strip_done	;1 (not taken) / 2 (taken)
		inc r22					;1
		ldi r19,5				;1
		dec r19					;14 (5*3-1)
		brne .-4
		rjmp chat_strip_line	;2 (total: 20 cycles)
	chat_strip_done:
		ldi r19,5				;1
		dec r19					;14 (5*3-1)
		brne .-4
		rjmp text_frame_finish	;2 (total: 1+2+1+14+2 = 20 cycles)

	; Exact 1,495-cycle 6 cy/px 38-column chat scanline renderer
	render_chat_line:
		lds r2,mb_chat_color	;2
		clr r3					;1
		mov r16,r22				;1
		subi r16,2				;1 (carry set on gap rows 0..1)
		brcc 1f					;1 (not taken) / 2 (taken)
		clr r2					;1 (gap rows render pure black)
		clr r16					;1
		rjmp 2f					;2 (path A: 1+1+1+2 = 5)
	1:
		nop						;1
		rjmp .					;2 (path B: 2+1+2 = 5)
	2:
		ldi r17,64				;1
		mul r16,r17				;2
		ldi r16,lo8(mb_chat_font) ;1
		ldi r17,hi8(mb_chat_font) ;1
		add r0,r16				;1
		adc r1,r17				;1
		movw r4,r0				;1 (r4:r5 = 64B-aligned font row base)
		ldi XL,lo8(mb_chat_line) ;1
		ldi XH,hi8(mb_chat_line) ;1
		ld r19,X+				;2
		movw ZL,r4				;1
		add ZL,r19				;1
		lpm r18,Z				;3
		ldi r17,38				;1 (prologue so far = 28 cycles)
		; Left margin delay: 45 cycles -> total prologue 73 cycles
		ldi r16,15				;1
		dec r16					;44 (15*3-1)
		brne .-4
	chat_char_loop:
		lsl r18					;1 (t=0)
		sbc r16,r16				;1 (t=1)
		and r16,r2				;1 (t=2)
		out _SFR_IO_ADDR(DATA_PORT),r16 ;1 (t=3) pixel 0
		ld r19,X+				;2 (t=4..5)
		lsl r18					;1 (t=6)
		sbc r16,r16				;1 (t=7)
		and r16,r2				;1 (t=8)
		out _SFR_IO_ADDR(DATA_PORT),r16 ;1 (t=9) pixel 1
		lsl r18					;1 (t=10)
		sbc r16,r16				;1 (t=11)
		and r16,r2				;1 (t=12)
		movw ZL,r4				;1 (t=13)
		add ZL,r19				;1 (t=14)
		out _SFR_IO_ADDR(DATA_PORT),r16 ;1 (t=15) pixel 2
		lsl r18					;1 (t=16)
		sbc r16,r16				;1 (t=17)
		and r16,r2				;1 (t=18)
		lsl r18					;1 (t=19)
		sbc r21,r21				;1 (t=20)
		out _SFR_IO_ADDR(DATA_PORT),r16 ;1 (t=21) pixel 3
		and r21,r2				;1 (t=22)
		lpm r20,Z				;3 (t=23..25)
		nop						;1 (t=26)
		out _SFR_IO_ADDR(DATA_PORT),r21 ;1 (t=27) pixel 4
		lsl r18					;1 (t=28)
		sbc r16,r16				;1 (t=29)
		and r16,r2				;1 (t=30)
		mov r18,r20				;1 (t=31)
		dec r17					;1 (t=32)
		out _SFR_IO_ADDR(DATA_PORT),r16 ;1 (t=33) pixel 5
		brne chat_char_loop		;2 (t=34..35) / 1 on exit (t=34)
		; Total loop = 37*36 + 35 = 1,367 cycles
		rjmp .					;2 (t=35..36)
		rjmp .					;2 (t=37..38)
		out _SFR_IO_ADDR(DATA_PORT),r3 ;1 (t=39) blank to black!
		; Pad 46 cycles + 4 (ret) -> 73 + 1367 + 5 + 46 + 4 = 1,495 exact!
		ldi r16,15				;1
		dec r16					;44 (15*3-1)
		brne .-4
		nop						;1
		ret						;4

	#include "../../data/chat_font_6x7.inc"
#endif




	;*************************************************
	; RENDER TILE LINE
	;
	; r22     = Y offset in tiles
	; r23 	  = tile width in bytes
	; Y       = VRAM adress to draw from (must not be modified)
	;
	; Can destroy: r0,r1,r2,r3,r4,r5,r6,r7,r13,r16,r17,r18,r19,r20,r21,Z
	; 
	; cycles  = 1495
	;*************************************************
	render_tile_line:

		;load first tile and determine if its a ROM or RAM tile

		movw XL,YL

		mul r22,r23

		nop

		lds r16,tile_table_lo 
		lds r17,tile_table_hi
		subi r16,lo8(RAM_TILES_COUNT*TILE_HEIGHT*TILE_WIDTH)
		sbci r17,hi8(RAM_TILES_COUNT*TILE_HEIGHT*TILE_WIDTH)

		add r16,r0
		adc r17,r1
		movw r2,r16			;rom tiles

		ldi r16,lo8(ram_tiles)
		ldi r17,hi8(ram_tiles)
		add r16,r0
		adc r17,r1
		movw r4,r16			;ram tiles

		ldi r19,TILE_HEIGHT*TILE_WIDTH
		ldi r17,SCREEN_TILES_H

	    ld r18,X+     	;load next tile # from VRAM
		cpi r18,RAM_TILES_COUNT
		in r6,_SFR_IO_ADDR(SREG)	;save the carry flag
		bst r6,SREG_C

		mul r18,r19 	;tile*width*height
		movw r20,r2		;rom tiles
		brtc .+2
		movw r20,r4		;ram tiles

	    add r0,r20    ;add title table address +row offset
	    adc r1,r21

		movw ZL,r0

		brts ramloop
	

	romloop:
	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 1
	    ld r18,X+     ;load next tile # from VRAM


	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 2
		mul r18,r19 ;tile*width*height


	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 3
		cpi r18,RAM_TILES_COUNT		;is tile in RAM or ROM? (RAM tiles have indexes<RAM_TILES_COUNT)
		in r6,_SFR_IO_ADDR(SREG)	;save the carry flag


	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 4
		brsh .+2		;skip in next tile is in ROM	
		movw r20,r4 	;load RAM title table address +row offset	
   
	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 5
	    bst r6,SREG_C	;store carry state in T flag for later branch
		add r0,r20		;add title table address +row offset lsb
    
	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 6
		adc r1,r21		;add title table address +row offset msb
		dec r17			;decrement tiles to draw on line

   
	    lpm r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 7   
	    lpm r16,Z+

		breq end	
	    movw ZL,r0   	;copy next tile adress

	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 8   
	    brtc romloop
	
		rjmp .

	ramloop:

	    ld r16,Z+
	    out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 1
	    ld r18,X+     ;load next tile # from VRAM

	    ld r16,Z+ 
		nop   
		out _SFR_IO_ADDR(DATA_PORT),r16 		;pixel 2
		mul r18,r19 ;tile*width*height


	    ld r16,Z+
		nop
		out _SFR_IO_ADDR(DATA_PORT),r16         ;pixel 3
		cpi r18,RAM_TILES_COUNT
		in r6,_SFR_IO_ADDR(SREG)	;save the carry flag
		bst r6,SREG_C
   

	    ld r16,Z+
		out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 4
		brts .+2 
		movw r20,r2 	;ROM title table address +row offset	
   
   
	    ld r16,Z+
	    add r0,r20    ;add title table address +row offset
		out _SFR_IO_ADDR(DATA_PORT),r16       ;pixel 5
	    adc r1,r21
		rjmp .
    
		ld r16,Z+		
		out _SFR_IO_ADDR(DATA_PORT),r16       ;pixel 6
		nop
		rjmp .  

	    ld r16,Z+	
		out _SFR_IO_ADDR(DATA_PORT),r16      ;pixel 7   
	    ld r16,Z+

	    dec r17
	    breq end
	
		movw ZL,r0
		out _SFR_IO_ADDR(DATA_PORT),r16        ;pixel 8   
	
	    brtc romloop
		rjmp ramloop
	
	end:
		out _SFR_IO_ADDR(DATA_PORT),r16  	;pixel 8
		clr r16	
		lpm	
		nop
		out _SFR_IO_ADDR(DATA_PORT),r16        

		;wait
		ldi r16,5
		dec r16
		brne .-4

	


		ret


#endif

;***********************************
; SET TILE 8bit mode
; C-callable
; r24=ROM tile index
; r22=RAM tile index
;************************************
CopyTileToRam:
/*
	src=tile_table_lo+((bt&0x7f)*64);
	dest=ram_tiles+(free_tile_index*TILE_HEIGHT*TILE_WIDTH);

	ram_tiles_restore[free_tile_index].addr=ramPtr;//(by*VRAM_TILES_H)+bx+x;
	ram_tiles_restore[free_tile_index].tileIndex=bt;

	for(j=0;j<64;j++){
		px=pgm_read_byte(src++);
		*dest++=px;
	}
*/

	ldi r18,TILE_HEIGHT*TILE_WIDTH

	;compute source adress
	lds ZL,tile_table_lo
	lds ZH,tile_table_hi
	;andi r24,0x7f
	subi r24,RAM_TILES_COUNT
	mul r24,r18
	add ZL,r0
	adc ZH,r1

	;compute destination adress
	ldi XL,lo8(ram_tiles)
	ldi XH,hi8(ram_tiles)
	mul r22,r18
	add XL,r0
	adc XH,r1

	clr r0
	;copy data (fastest possible)
.rept TILE_HEIGHT*TILE_WIDTH
	lpm r0,Z+	
	st X+,r0
.endr


	clr r1
	ret




;***********************************
; BLIT PACKED 4BPP PALETTED SPRITE
; C-callable
; r24=SpriteNo
; r22=RAM tile index (bt)
; r21:r20=Y:X overlap quadrant
; r19:r18=DY:DX pixel offsets
;
; Shared MegaBomber sprites store two palette indices per flash byte,
; high nibble first. Index 0 is transparent. Flags bits 2..7 contain
; the palette offset and bit 0 is horizontal flip.
;
; This replaces the old C PalletBlitSprite() pixel loop.  X holds the
; four-byte packed source row, Y the destination RAM tile, and Z is used
; transiently for LPM source/palette reads.  No SRAM scratch buffer is used.
;************************************
BlitSprite4bpp:
	push r16
	push r17
	push r28
	push r29

	; Locate SpriteStruct.
	ldi r25,SPRITE_STRUCT_SIZE
	mul r24,r25
	ldi ZL,lo8(sprites)
	ldi ZH,hi8(sprites)
	add ZL,r0
	adc ZH,r1
	ldd r16,Z+sprFlags
	ldd r24,Z+sprTileIndex_lo

#ifdef MB_RESIDENT_MIDI
    ; Source points at ProcessSprites' 32-byte stack cache for this tile.
    lds XL,sprites_tiletable_lo
    lds XH,sprites_tiletable_hi
#else
	; X = packed source tile: sprites_tiletable + tileIndex*32.
	ldi r25,32
	mul r24,r25
	lds XL,sprites_tiletable_lo
	lds XH,sprites_tiletable_hi
	add XL,r0
	adc XH,r1

#endif

	; Y = destination RAM tile: ram_tiles + ramTileNo*64.
	ldi r25,TILE_WIDTH*TILE_HEIGHT
	mul r22,r25
	ldi YL,lo8(ram_tiles)
	ldi YH,hi8(ram_tiles)
	add YL,r0
	adc YH,r1
	clr r1

	; r17 = palette offset encoded in sprite flags bits 2..7.
	mov r17,r16
	lsr r17
	lsr r17

	; Horizontal clipping.
	; r24 = first logical source X before flip
	; r23 = width
	; r18 = destination row skip after width pixels
	cpi r20,0
	brne blit4_x_second
	clr r24
	add YL,r18
	adc YH,r1
	ldi r23,TILE_WIDTH
	sub r23,r18
	; r18 already equals DX = 8-width
	rjmp blit4_x_done
blit4_x_second:
	ldi r24,TILE_WIDTH
	sub r24,r18
	mov r23,r18
	ldi r18,TILE_WIDTH
	sub r18,r23
blit4_x_done:

	; Convert to actual first source X and choose +/-1 source step.
	ldi r22,1
	sbrs r16,SPRITE_FLIP_X_BIT
	rjmp blit4_flip_done
	ldi r20,TILE_WIDTH-1
	sub r20,r24
	mov r24,r20
	ldi r22,0xff
blit4_flip_done:

	; Vertical clipping.
	; r25 = row count. Advance source or destination to first visible row.
	cpi r21,0
	brne blit4_y_second
	ldi r25,TILE_HEIGHT
	sub r25,r19
	ldi r20,TILE_WIDTH
	mul r19,r20
	add YL,r0
	adc YH,r1
	clr r1
	rjmp blit4_y_done
blit4_y_second:
	mov r25,r19
	ldi r20,TILE_HEIGHT
	sub r20,r19
	lsl r20
	lsl r20                 ; packed row is four bytes
	add XL,r20
	adc XH,r1
blit4_y_done:

blit4_row_loop:
	mov r19,r23             ; pixels this row
	mov r21,r24             ; current source X
blit4_pixel_loop:
	; Load packed source byte X[(source_x >> 1)].
	movw ZL,XL
	mov r20,r21
	lsr r20
	add ZL,r20
	adc ZH,r1
#ifdef MB_RESIDENT_MIDI
	ld r20,Z
#else
	lpm r20,Z
#endif

	; Even X uses high nibble, odd X low nibble.
	sbrc r21,0
	rjmp blit4_low_nibble
	swap r20
blit4_low_nibble:
	andi r20,0x0f
	breq blit4_transparent

	; Translate palette index to BBGGGRRR. Palette index zero was handled
	; above, so every flash lookup here produces an opaque output pixel.
	add r20,r17
	ldi ZL,lo8(pallet)
	ldi ZH,hi8(pallet)
	add ZL,r20
	adc ZH,r1
	lpm r20,Z
	st Y,r20
blit4_transparent:
	adiw YL,1
	add r21,r22
	dec r19
	brne blit4_pixel_loop

	; Next destination row and packed source row.
	add YL,r18
	adc YH,r1
	adiw XL,4
	dec r25
	brne blit4_row_loop

	clr r1
	pop r29
	pop r28
	pop r17
	pop r16
	ret


#if MAP == 4 || MAP == 7
;***********************************
#ifdef MB_RESIDENT_PROTOTYPE
.section .mbslot.helpers,"ax",@progbits
#endif
; SET TILE 8bit mode
; C-callable
; r24=SpriteNo
; r22=RAM tile index (bt)
; r21:r20=Y:X
; r19:r18=DY:DX
;************************************
BlitSprite:
	push r16
	push r17

	;src=sprites_tiletable_lo+(sprites[i].tileIndex*TILE_HEIGHT*TILE_WIDTH)
	ldi r25,SPRITE_STRUCT_SIZE
	mul r24,r25

	ldi ZL,lo8(sprites)	
	ldi ZH,hi8(sprites)	
	add ZL,r0
	adc ZH,r1

	ldd r16,Z+sprFlags

	;8-bit tile index (all MegaBomber sprite tables are below 256 tiles)
	ldd r24,Z+sprTileIndex_lo
#if MAP != 5
	ldi r30,TILE_WIDTH*TILE_HEIGHT
	mul r24,r30
	movw r26,r0
	ldi ZL,lo8(SpecialSprites)
	ldi ZH,hi8(SpecialSprites)
#else
	ldi r30,TILE_WIDTH*TILE_HEIGHT
	mul r24,r30
	movw r26,r0
	; MAP5 direct-color portal sprites are sourced from RAM by SlowBlitSprite().
	lds ZL,sprites_tiletable_lo
	lds ZH,sprites_tiletable_hi
#endif
	add ZL,r26	;src
	adc ZH,r27

	;dest=ram_tiles+(bt*TILE_HEIGHT*TILE_WIDTH)
	ldi XL,lo8(ram_tiles)	
	ldi XH,hi8(ram_tiles)
	ldi r25,TILE_WIDTH*TILE_HEIGHT
	mul r22,r25
	add XL,r0
	adc XH,r1

	;if(x==0){
	;	dest+=dx;
	;	xdiff=dx;
	;}else{
	;	src+=(8-dx);
	;	xdiff=(8-dx);
	;}	
	clr r1;r1 = 0

	cpi r20,0;x == 0
	brne x_2nd_tile;else
;if(x == 0){	
	add XL,r18;dest += dx
	adc XH,r1;dest...
	mov r24,r18	;r24 = dx
	mov r17,r18	;r17 = dx
;   if(SPRITE_FLIP_X){
	sbrs r16,SPRITE_FLIP_X_BIT;if(SPRITE_FLIP_X
	rjmp x_check_end;else

	adiw ZL,(TILE_WIDTH-1);src += 7
	ldi r17,16
	sub r17,r18	;16-dx xdiff for src = 16-xdiff
	rjmp x_check_end
;}else{//x == 1

x_2nd_tile:
	ldi r24,TILE_WIDTH
	sub r24,r18	;8-DX = xdiff for dest

	sbrc r16,SPRITE_FLIP_X_BIT
	rjmp x2_flip_x
;if(!SPRITE_FLIP_X){
	mov r17,r24	;xdiff for src x-dx
	add ZL,r24;src += 8-xdiff
	adc ZH,r1	
	rjmp x_check_end
;}else{
x2_flip_x:
	ldi r17,TILE_WIDTH
	add r17,r18	;xdiff for src
	
	add ZL,r18
	adc ZH,r1
	sbiw ZL,1
;};
x_check_end:





	;if(y==0){
	;	dest+=(dy*TILE_WIDTH);
	;	ydiff=dy;
	;}else{
	;	src+=((8-dy)*TILE_WIDTH);
	;	ydiff=(8-dy);
	;}
	cpi r21,0
	brne y_2nd_tile
	ldi r25,TILE_WIDTH
	mul r25,r19
	add XL,r0
	adc XH,r1
	mov r25,r19	;ydiff
	rjmp y_check_end
y_2nd_tile:
	ldi r25,TILE_HEIGHT
	sub r25,r19	;ydiff
	ldi r21,TILE_WIDTH
	mul r21,r25
	add ZL,r0
	adc ZH,r1	
y_check_end:	

/*
	for(y2=ydiff;y2<TILE_HEIGHT;y2++){
		for(x2=xdiff;x2<TILE_WIDTH;x2++){
							
			px=pgm_read_byte(src++);
			if(px!=TRANSLUCENT_COLOR){
				*dest=px;
			}
			dest++;

		}		
		src+=xdiff;
		dest+=xdiff;

	}
*/

	clr r1
	ldi r19,TRANSLUCENT_COLOR

	clt;clear T flag
	sbrc r16,SPRITE_FLIP_X_BIT;if !SPRITE_FLIP_X(skip if bit in register cleared)
	set;set T flag in S reg if not SPRITE_FLIP_X

	ldi r21,TILE_HEIGHT ;8
	sub r21,r25 ;y2

y2_loop:
	ldi r20,TILE_WIDTH ;8
	sub r20,r24 ;x2

	brts x2_loop_flip;branch if T flag set(if not SPRITE_FLIP_X

	;normal X loop (11 cycles)
x2_loop:
	lpm r18,Z+
	cpse r18,r19
	st X,r18
	adiw XL,1;dest++
	dec r20
	brne x2_loop
	rjmp x2_loop_end

	;flipped X loop (13 cycles)
x2_loop_flip:
	lpm r18,Z;r18 = px = pgm_read_byte(src)
	sbiw ZL,1;src--
	cpse r18,r19;if(px != COLOR_KEY
	st X,r18;*dest = px;
	adiw XL,1;dest++
	dec r20;loopcount--
	brne x2_loop_flip

x2_loop_end:
	add ZL,r17
	adc ZH,r1
	add XL,r24
	adc XH,r1
	dec r21
	brne y2_loop




	clr r1

	pop r17
	pop r16
	ret




#endif

;*****************************
; Defines where the sprites tile are defined.
; C-callable
; r25:r24=pointer to sprites pixel data.
;*****************************
.section .text.SetSpritesTileTable
SetSpritesTileTable:
	sts sprites_tiletable_lo,r24
	sts sprites_tiletable_hi,r25
	ret

#ifdef MB_RESIDENT_MIDI
.global MbReadSpriteTile
.type MbReadSpriteTile,@function
MbReadSpriteTile:
    lds r18,sync_phase
    cpi r18,SYNC_PHASE_HSYNC
    brne .Lsprite_spi_safe
    lds r18,sync_pulse
    cpi r18,3
    brlo MbReadSpriteTile
.Lsprite_spi_safe:
    movw r20,r22
    ldi r25,32
    mul r24,r25
    movw r22,r0
    subi r22,lo8(-0xd100)
    sbci r23,hi8(-0xd100)
    clr r1
    ldi r24,1
    ldi r18,32
    clr r19
    jmp SpiRamReadInto
.size MbReadSpriteTile,.-MbReadSpriteTile
#endif
