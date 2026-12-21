.include	"const.i"
.include	"chr.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; fireball_ani_norm - normal poof-in animation
	.export	fireball_ani_norm
fireball_ani_norm:
	.byte	chr_obj::poof+1, LIST_NULL
	.byte	chr_obj::poof+2, LIST_NULL
	.byte	chr_obj::poof+4, LIST_NULL
	.byte	LIST_NULL

	.byte	chr_obj::poof+2, LIST_NULL
	.byte	chr_obj::poof+0, LIST_NULL
	.byte	LIST_NULL

	.byte	chr_obj::fireball+0, LIST_NULL
	.byte	LIST_NULL

	.byte	chr_obj::fireball+1, LIST_NULL
	.byte	LIST_NULL

	.byte	chr_obj::fireball+2, LIST_NULL
	.byte	LIST_NULL

	.byte	chr_obj::fireball+3, LIST_NULL
	.byte	chr_obj::fireball+0, LIST_NULL
	.byte	chr_obj::fireball+1, LIST_NULL
	.byte	chr_obj::fireball+2, LIST_NULL

	.byte	FIREBALL_SPEC_F
