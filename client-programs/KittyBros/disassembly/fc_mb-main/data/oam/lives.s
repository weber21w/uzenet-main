.include	"sys/ppu.i"

.include	"const.i"
.include	"chr.i"

; ----------------------------------------------------------------------
; oam_lives - lives indicator properties
	.export	oam_lives, oam_lives_end
oam_lives:
	.byte	OAM_INIT_SCANLINE, chr_obj::player_icon, obj_attr::color0, 64
	.byte	OAM_INIT_SCANLINE, chr_obj::player_icon, obj_attr::color0, 76
	.byte	OAM_INIT_SCANLINE, chr_obj::player_icon, obj_attr::color0, 88
	.byte	OAM_INIT_SCANLINE, chr_obj::player_icon, obj_attr::color1, 168
	.byte	OAM_INIT_SCANLINE, chr_obj::player_icon, obj_attr::color1, 180
	.byte	OAM_INIT_SCANLINE, chr_obj::player_icon, obj_attr::color1, 192
oam_lives_end:
; ----------------------------------------------------------------------
.if	!.defined(FDS)
	.include	"./title_cursor.s"
.endif	; FDS
