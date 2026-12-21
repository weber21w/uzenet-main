.include	"sys/ppu.i"
.include	"sys/fds.i"

.include	"mem.i"
.include	"chr_ext.i"
.include	"sound.i"

.segment	"PRG_OSHIRASE_CODE"

; ----------------------------------------------------------------------
; name_reg_init - initialize name registration mode
	.export name_reg_init
name_reg_init:
	jsr	lib_disp_vblk_off

	lda	ppu_ctlr0_b
	and	#<~ppu_ctlr0::inc_bit
	sta	ppu_ctlr0_b

	jsr	oam_init_fds

	lda	#game_palette_reqs_kt::palette_d
	sta	game_palette_req_kt

	lda	#>PPU_VRAM_BG1
	ldx	#chr_oshirase_b::blank
	ldy	#PPU_BG_COLOR_LINE_0_ALL
	jsr	fdsbios_ppu_fill

	jsr	fdsbios_ppu_displist_write
	.addr	dlist_kt_name_reg

	ldy	#<(oam_name_reg_end-oam_name_reg)-1
	: ; for (entry of oam_name_reg) {
		lda	oam_name_reg, y
		sta	oam_buffer+(OBJ_SIZE*8), y
		dey
		bpl	:-
	; }

	lda	#ppu_ctlr0::int\
		|ppu_ctlr0::sprite_8\
		|ppu_ctlr0::bg_seg0\
		|ppu_ctlr0::obj_seg1\
		|ppu_ctlr0::inc_1\
		|ppu_ctlr0::bg1
	sta	ppu_ctlr0_b

	lda	#0
	sta	pos_y_game
	sta	name_reg_state
	sta	name_reg_player_id

	jsr	name_reg_dlist_update

	jsr	lib_disp_vblk_on
	jsr	lib_disp_blk_off

	lda	#kt_fds_music_base::title
	sta	kt_apu_music_base_req_b

	inc	kt_mode

	rts
