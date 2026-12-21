.segment	"CHR01DATA"

	.export	chr_bg
chr_bg:
	.include	"./chr/bg/font_a.s"
	.include	"./chr/bg/dialog.s"

.if	!.defined(V2)
	.include	"./chr/bg/pipes.s"
.else
	.include	"./chr/bg/pipes_new.s"
.endif	; V2

	.include	"./chr/bg/font_b.s"
	.include	"./chr/bg/title_logo.s"
	.include	"./chr/bg/pow_bottom.s"
	.include	"./chr/bg/platform.s"
	.include	"./chr/bg/font_c.s"
	.include	"./chr/bg/ice_crack.s"
	.export	chr_bg_bump, chr_bg_bump_end
chr_bg_bump:
	.include	"./chr/bg/bump_a.s"
	.include	"./chr/bg/bump_b.s"
	.include	"./chr/bg/bump_c.s"
	.include	"./chr/bg/bump_d.s"

.if	!.defined(V2)
	.include	"./chr/bg/bump_e.s"
.else
	.include	"./chr/bg/bump_e_new.s"
.endif	; V2

chr_bg_bump_end:
	.include	"./chr/bg/pow_top.s"
