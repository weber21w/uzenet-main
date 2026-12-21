.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"math.i"
.include	"const.i"
.include	"mem.i"
.include	"mem_low.i"
.include	"joypad.i"
.include	"chr_ext.i"
.include	"charmap.menu.i"
.include	"loading.i"

.linecont	+

.segment	"PR_SIDEA_CODE"

; ----------------------------------------------------------------------
; kt_load_screen_fill_tile - blanking tile for load screen
kt_load_screen_fill_tile:	.byte	0
; kt_load_screen_chr_bank - BG bank to load for loading screen
	.export	kt_load_screen_chr_bank
kt_load_screen_chr_bank:	.byte	>0
; ----------------
; kt_load_screen_init - game loading screen
	.export	kt_load_screen_init
kt_load_screen_init:
	lda	#1
	sta	kt_load_screen_req

	lda	#0
	sta	kt_load_screen_mode
	sta	kt_load_screen_a_wait_count
	sta	kt_load_screen_a_nmi_ptr
	sta	kt_irq_req
	sta	pos_x_game
	sta	kt_irq_scroll

	: ; while ((rand() % 4) = 3) {
		jsr	lib_rand_b
		and	#MOD_4
		cmp	#3
		bcs	:-
	; }
	sta	kt_load_screen_id

	lda	#ppu_ctlr0::int\
		|ppu_ctlr0::sprite_8\
		|ppu_ctlr0::bg_seg0\
		|ppu_ctlr0::obj_seg1\
		|ppu_ctlr0::inc_1\
		|ppu_ctlr0::bg1
	sta	ppu_ctlr0_b
	jsr	lib_disp_ppu_off
	jsr	oam_init_fds

	ldy	kt_load_screen_id
	lda	kt_load_screen_dlist_lo, y
	sta	kt_load_screen_dlist
        lda     kt_load_screen_dlist_hi, y
        sta     kt_load_screen_dlist+1
        lda     kt_load_screen_palettes, y
        sta     game_palette_req_kt
	lda	kt_load_screen_fill_tiles, y
	sta	kt_load_screen_fill_tile
	lda	kt_load_screen_pos_y, y
	sta	pos_y_game
	lda	kt_load_screen_timer_hi, y
	sta	kt_irq_timer+1
	lda	kt_load_screen_timer_lo, y
	sta	kt_irq_timer
	lda	#>(PPU_VRAM_BG4+PPU_BG_ROW_24)
	sta	kt_irq_addr+1
	lda	kt_load_screen_irq_pos, y
	sta	kt_irq_addr
	lda	kt_load_screen_irq_req, y
	sta	kt_irq_req
	lda	kt_load_screen_chr_banks, y
	sta	kt_load_screen_chr_bank
	tay
	ldx	#>PPU_VRAM_CHR_SIZE
	lda	#>PPU_VRAM_CHR0
	jsr	lib_chr_swap

	ldx	kt_load_screen_fill_tile
	lda	#>PPU_VRAM_BG1
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	ldx	kt_load_screen_fill_tile
	lda	#>PPU_VRAM_BG4
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	jsr	fdsbios_ppu_displist_write
	kt_load_screen_dlist:	.addr	0

	inc	kt_mode

	jsr	lib_fds_mirror_h
	jmp	lib_disp_ppu_on
; ----------------
kt_load_screen_dlist_lo:
kt_load_screen_a_lo:	.byte	<dlist_load_screen_a
kt_load_screen_b_lo:	.byte	<dlist_load_screen_b
kt_load_screen_c_lo:	.byte	<dlist_load_screen_c

kt_load_screen_dlist_hi:
	.byte	>dlist_load_screen_a
	.byte	>dlist_load_screen_b
	.byte	>dlist_load_screen_c

kt_load_screen_palettes:
	.byte	game_palette_reqs_kt::palette_a
	.byte	game_palette_reqs_kt::palette_b
	.byte	game_palette_reqs_kt::palette_c

kt_load_screen_fill_tiles:
	.byte	chr_pr_sidea_a::blank
	.byte	chr_pr_sidea_b::blank
	.byte	chr_pr_sidea_c::blank

kt_load_screen_pos_y:
	.byte	208
	.byte	0
	.byte	208

kt_load_screen_timer_hi:
	.byte	>LOAD_A_IRQ_TIMER_BASE
	.byte	>LOAD_B_IRQ_TIMER_BASE
	.byte	>LOAD_C_IRQ_TIMER_BASE

kt_load_screen_timer_lo:
	.byte	<LOAD_A_IRQ_TIMER_BASE
	.byte	<LOAD_B_IRQ_TIMER_BASE
	.byte	<LOAD_C_IRQ_TIMER_BASE

kt_load_screen_irq_pos:
	.byte	<(PPU_VRAM_BG4+PPU_BG_ROW_26)
	.byte	<(PPU_VRAM_BG4+PPU_BG_ROW_26)
	.byte	<(PPU_VRAM_BG4+PPU_BG_ROW_24)

kt_load_screen_irq_req:
	.byte	1
	.byte	0
	.byte	1

kt_load_screen_chr_banks:
	.byte	>chr_pr_sidea_a
	.byte	>chr_pr_sidea_b
	.byte	>chr_pr_sidea_c
; ----------------------------------------------------------------------
; kt_load_screen_proc - standard processing during init
	.export	kt_load_screen_proc
kt_load_screen_proc:
	lda	joypad_p1_b
	and	#joypad_button::start
	beq	:+ ; if (joypad[0].start) {
		lda	#1
		sta	kt_apu_pause_b

		lda	#kt_modes::load_screen_pause
		sta	kt_mode
		rts
	: ; } else {
		jmp	kt_load_screen_proc_do
	; }
; ----------------------------------------------------------------------
; kt_load_screen_pause - load screen processing during pause
	.export	kt_load_screen_pause
kt_load_screen_pause:
	lda	joypad_p1_b
	and	#joypad_button::start
	beq	:+ ; if (joypad[0].start) {
		lda	#0
		sta	kt_apu_pause_b

		lda	#kt_modes::load_screen_proc
		sta	kt_mode
	: ; }
	
	rts
