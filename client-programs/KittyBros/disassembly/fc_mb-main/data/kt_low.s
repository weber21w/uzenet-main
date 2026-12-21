.include	"const.i"
.include	"title.i"

.segment	"PR_SIDEA_CODE"

.if	.defined(OG_PAD)
	.res	123, $FF
.endif	; OG_PAD

; ----------------------------------------------------------------------
	.export	kt_mode
	.export	kt_lives_count
	.export	title_mode_sel_fds
	.export	kt_oiwai_mode
	.export	kt_owari_load_req
	.export	kt_score_hi_player_id
	.export	kt_player_count
	.export	lib_core_nmi_done
	.export	kt_mario_running
	.export	kt_mario_loaded
	.export	kt_scor_write_req
kt_mode:		.byte	kt_modes::title_render
kt_lives_count:		.byte	0
title_mode_sel_fds:	.byte	kt_title_modes::single
kt_oiwai_mode:		.byte	kt_oiwai_modes::owari_load
kt_owari_load_req:	.byte	0
kt_score_hi_player_id:	.byte	0
kt_player_count:	.byte	0
lib_core_nmi_done:	.byte	0
kt_mario_running:	.byte	0
kt_mario_loaded:	.byte	0
kt_scor_write_req:	.byte	0
