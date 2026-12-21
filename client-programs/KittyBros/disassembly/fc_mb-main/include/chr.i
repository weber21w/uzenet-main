.ifndef	CHR_I
CHR_I	= 1

.include	"sys/ppu.i"

	.enum	chr_bg
		blank		= <((chr_bg_blank-chr_bg)/PPU_CHR_SIZE)
		period_comma	= <((chr_bg_period_comma-chr_bg)/PPU_CHR_SIZE)
		top		= <((chr_bg_top-chr_bg)/PPU_CHR_SIZE)
		dialog		= <((chr_bg_dialog-chr_bg)/PPU_CHR_SIZE)
		pipes		= <((chr_bg_pipes-chr_bg)/PPU_CHR_SIZE)
		period_b	= <((chr_bg_period_b-chr_bg)/PPU_CHR_SIZE)
		title_logo	= <((chr_bg_title_logo-chr_bg)/PPU_CHR_SIZE)
		blanked_title	= <((chr_bg_blanked_title-chr_bg)/PPU_CHR_SIZE)
		pow_bottom	= <((chr_bg_pow_bottom-chr_bg)/PPU_CHR_SIZE)
		platform	= <((chr_bg_platform-chr_bg)/PPU_CHR_SIZE)
		bump		= <((chr_bg_bump-chr_bg)/PPU_CHR_SIZE)
		bump_end	= <((chr_bg_bump_end-chr_bg)/PPU_CHR_SIZE)
		pow_top		= <((chr_bg_pow_top-chr_bg)/PPU_CHR_SIZE)

		.if	!.defined(KT)
		title_border	= <((chr_bg_title_border-chr_bg)/PPU_CHR_SIZE)
		.endif

		.if	.defined(KT)
		kt_wait		= <((chr_bg_kt_wait-chr_bg)/PPU_CHR_SIZE)
		.endif
	.endenum

	.enum	chr_obj
		player		= <((chr_obj_player_a-chr_obj)/PPU_CHR_SIZE)
		score		= <((chr_obj_score-chr_obj)/PPU_CHR_SIZE)
		sparkle		= <((chr_obj_sparkle-chr_obj)/PPU_CHR_SIZE)
		money		= <((chr_obj_money-chr_obj)/PPU_CHR_SIZE)
		shellcreeper	= <((chr_obj_shellcreeper-chr_obj)/PPU_CHR_SIZE)
		sidestepper	= <((chr_obj_sidestepper-chr_obj)/PPU_CHR_SIZE)
		freezing	= <((chr_obj_freezing-chr_obj)/PPU_CHR_SIZE)
		fighterfly	= <((chr_obj_fighterfly-chr_obj)/PPU_CHR_SIZE)
		slipice		= <((chr_obj_slipice-chr_obj)/PPU_CHR_SIZE)
		fireball	= <((chr_obj_fireball-chr_obj)/PPU_CHR_SIZE)
		poof		= <((chr_obj_poof-chr_obj)/PPU_CHR_SIZE)
		coin		= <((chr_obj_coin-chr_obj)/PPU_CHR_SIZE)
		splash		= <((chr_obj_splash-chr_obj)/PPU_CHR_SIZE)
		icicle_a	= <((chr_obj_icicle_a-chr_obj)/PPU_CHR_SIZE)
		icicle_b	= <((chr_obj_icicle_b-chr_obj)/PPU_CHR_SIZE)
		respawn_plat	= <((chr_obj_respawn_plat-chr_obj)/PPU_CHR_SIZE)
		sidestepper_agro = <((chr_obj_sidestepper_agro-chr_obj)/PPU_CHR_SIZE)
		player_icon	= <((chr_obj_player_icon-chr_obj)/PPU_CHR_SIZE)
		shellcreeper_turn = <((chr_obj_shellcreeper_turn-chr_obj)/PPU_CHR_SIZE)
		cursor		= <((chr_obj_cursor-chr_obj)/PPU_CHR_SIZE)

		.if	!.defined(V2)
		bonus_coin	= <((chr_obj_bonus_coin-chr_obj)/PPU_CHR_SIZE)
		fighterfly_agro	= <((chr_obj_fighterfly_agro-chr_obj)/PPU_CHR_SIZE)
		fireball_unk	= <((chr_obj_fireball_unk-chr_obj)/PPU_CHR_SIZE)
		ice_break	= <((chr_obj_ice_break-chr_obj)/PPU_CHR_SIZE)
		ice_dust	= <((chr_obj_ice_dust-chr_obj)/PPU_CHR_SIZE)
		platform_bump	= <((chr_obj_platform_bump-chr_obj)/PPU_CHR_SIZE)
		player_weird	= <((chr_obj_player_weird-chr_obj)/PPU_CHR_SIZE)
		.endif	; KT

		.if	.defined(V2)
		sidestepper_b	= <((chr_obj_sidestepper_b-chr_obj)/PPU_CHR_SIZE)
		blank		= <((chr_obj_blank-chr_obj)/PPU_CHR_SIZE)
		.endif	; V2

		.if	.defined(KT)
		cursor_kt	= <((chr_obj_cursor_kt-chr_obj)/PPU_CHR_SIZE)
		.endif	; KT
	.endenum

.endif	; CHR_I
