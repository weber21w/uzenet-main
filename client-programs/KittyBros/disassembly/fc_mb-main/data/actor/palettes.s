.include	"sys/ppu.i"

.include	"actor.i"

.linecont	+

; ----------------------------------------------------------------------
; actor_palette_tbl - palette assignments
	.export	actor_palette_tbl
	.export	actor_palette_a_1
	.export	actor_palette_a_2
	.export	actor_palette_a_3
	.export	actor_palette_p_3_a
	.export	actor_palette_b_2
	.export	actor_palette_b_1
	.export	actor_palette_b_3
	.export	actor_palette_p_3_b
	.export	actor_palette_c_0
	.export	actor_palette_c_3
	.export	actor_palette_p_3_c
actor_palette_tbl:
actor_palette_a_1:	.byte	obj_attr::color1
actor_palette_a_2:	.byte	obj_attr::color2
actor_palette_a_3:	.byte	obj_attr::color3
actor_palette_p_3_a:	.byte	ACTOR_PALETTE_PREV

actor_palette_b_2:	.byte	obj_attr::color2
actor_palette_b_1:	.byte	obj_attr::color1
actor_palette_b_3:	.byte	obj_attr::color3
actor_palette_p_3_b:	.byte	ACTOR_PALETTE_PREV

actor_palette_c_0:	.byte	obj_attr::color0
actor_palette_c_3:	.byte	obj_attr::color3
actor_palette_p_3_c:	.byte	ACTOR_PALETTE_PREV
actor_palette_tbl_end:
	.assert	((actor_palette_tbl_end-actor_palette_tbl)=actor_palette_ids::count)\
	,error\
	,"actor_palette_tbl mis-sized"
