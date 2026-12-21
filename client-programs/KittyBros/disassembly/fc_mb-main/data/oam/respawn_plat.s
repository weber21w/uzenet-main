.include	"sys/ppu.i"

.include	"const.i"
.include	"chr.i"

.if	!.defined(V2)
RESPAWN_PLAT_COLOR	= obj_attr::color3
.else
RESPAWN_PLAT_COLOR	= obj_attr::color2
.endif	; V2

; ----------------------------------------------------------------------
; oam_respawn_plat - respawn platform properties
	.export	oam_respawn_plat, oam_respawn_plat_end, oam_respawn_plat_b_end
oam_respawn_plat:
	.byte	16, chr_obj::respawn_plat+0, obj_attr::no_flip|RESPAWN_PLAT_COLOR, 108
	.byte	16, chr_obj::respawn_plat+0, obj_attr::h_flip|RESPAWN_PLAT_COLOR,  115
oam_respawn_plat_end:
	.byte	16, chr_obj::respawn_plat+0, obj_attr::no_flip|RESPAWN_PLAT_COLOR, 132
	.byte	16, chr_obj::respawn_plat+0, obj_attr::h_flip|RESPAWN_PLAT_COLOR,  139
oam_respawn_plat_b_end:
