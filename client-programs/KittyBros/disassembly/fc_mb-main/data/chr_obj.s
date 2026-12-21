.include	"sys/ppu.i"

.segment	"CHR00DATA"

	.export	chr_obj
chr_obj:
.if	!.defined(V2)
	.include	"./chr/obj/player_a.s"
	.include	"./chr/obj/score.s"
	.include	"./chr/obj/sparkle.s"
	.include	"./chr/obj/money.s"
	.include	"./chr/obj/actors.s"
	.include	"./chr/obj/poof.s"
	.include	"./chr/obj/coin.s"
	.include	"./chr/obj/platform_bump.s"
	.include	"./chr/obj/splash.s"
	.include	"./chr/obj/icicle_a.s"
	.include	"./chr/obj/bonus_coin.s"
	.include	"./chr/obj/icicle_b.s"
	.include	"./chr/obj/respawn_plat.s"
	.include	"./chr/obj/sidestepper_agro.s"
	.include	"./chr/obj/player_icon.s"
	.include	"./chr/obj/fighterfly_agro.s"
	.include	"./chr/obj/shellcreeper_turn.s"
	.include	"./chr/obj/ice_break.s"
	.include	"./chr/obj/cursor.s"
	.include	"./chr/obj/ice_dust.s"
	.include	"./chr/obj/fireball_unk.s"
.else
	.if	.defined(KT)
		.include	"./chr/obj/player_a_kt.s"
	.elseif	.defined(CLS)
		.include	"./chr/obj/player_a_cls.s"
	.endif	; KT|CLS
	.include	"./chr/obj/shellcreeper_v2.s"
	.include	"./chr/obj/cursor_v2.s"
	.include	"./chr/obj/sidestepper_v2.s"
	.include	"./chr/obj/ice_v2.s"
	.include	"./chr/obj/actors_v2.s"
	.include	"./chr/obj/poof_v2.s"
	.include	"./chr/obj/coin_v2.s"
	.include	"./chr/obj/score_v2.s"
	.include	"./chr/obj/sparkle_v2.s"
	.include	"./chr/obj/money_v2.s"
	.include	"./chr/obj/splash_v2.s"
	.include	"./chr/obj/respawn_plat_v2.s"
	.include	"./chr/obj/player_icon_v2.s"
	.include	"./chr/obj/cursor_v2_b.s"
	.include	"./chr/obj/shellcreeper_turn_v2.s"
	.include	"./chr/obj/sidestepper_b_v2.s"
; ----------------------------------------------------------------------
	.export	chr_obj_blank
chr_obj_blank:
	.res	PPU_CHR_SIZE, 0
.endif	; V2