.include	"const.i"
.include	"actor.i"

.linecont	+

; ----------------------------------------------------------------------
; actor_render_types - sprite shapes
	.export	actor_render_types
	.export	actor_render_types_vec_x16_y24
	.export	actor_render_types_vec_x16_y16
	.export	actor_render_types_vec_sidestepper_fighterfly_b
	.export	actor_render_types_vec_sidestepper_fighterfly
	.export	actor_render_types_vec_sidestepper_fighterfly_flipped
	.export	actor_render_types_vec_x8_y16
	.export	actor_render_types_vec_shellcreeper
	.export	actor_render_types_vec_x8_y8
actor_render_types:
actor_render_types_vec_x16_y24:	.addr	actor_render_type_x16_y24
actor_render_types_vec_x16_y16:	.addr	actor_render_type_x16_y16
actor_render_types_vec_sidestepper_fighterfly_b:	.addr	actor_render_type_sidestepper_fighterfly
actor_render_types_vec_sidestepper_fighterfly:	.addr	actor_render_type_sidestepper_fighterfly
actor_render_types_vec_sidestepper_fighterfly_flipped: .addr	actor_render_type_sidestepper_fighterfly_flipped
actor_render_types_vec_x8_y16:		.addr	actor_render_type_x8_y16
actor_render_types_vec_shellcreeper:		.addr	actor_render_type_shellcreeper
actor_render_types_vec_x8_y8:		.addr	actor_render_type_x8_y8
actor_render_types_end:
	.assert	(((actor_render_types_end-actor_render_types)/WORD_SIZE)=actor_render_types::count)\
	,error\
	,"actor_render_types mis-sized"
; ----------------
; actor_render_type_x16_y24 - 16x24 rectangle
actor_render_type_x16_y24:
	.byte	0, <-17, <-8
	.byte	0, <-17, 0
	.byte	0, <-9, <-8
	.byte	0, <-9, 0
	.byte	0, 0, <-8
	.byte	0, 0, 0
	.byte	LIST_END
; ----------------
; actor_render_type_x16_y16 - 16x16 square
actor_render_type_x16_y16:
	.byte	0, <-9, <-8
	.byte	0, <-9, 0
	.byte	0, 0, <-8
	.byte	0, 0, 0
	.byte	LIST_END
; ----------------
; actor_render_type_sidestepper_fighterfly - sidestepper/fighterfly shape
actor_render_type_sidestepper_fighterfly:
	.byte	ACTOR_RENDER_DOUBLE_FLAG|0, <-9, <-8
	.byte	1, <-9, 0
	.byte	0, 0, <-4
	.byte	LIST_END
; ----------------
; actor_render_type_sidestepper_fighterfly - sidestepper/fighterfly, flipped
actor_render_type_sidestepper_fighterfly_flipped:
	.byte	0, <-9, <-4
	.byte	ACTOR_RENDER_DOUBLE_FLAG|0, 0, <-8
	.byte	1, 0, 0
	.byte	LIST_END
; ----------------
; actor_render_type_x8_y16 - 8x16 rectangle
actor_render_type_x8_y16:
	.byte	0, <-9, <-4
	.byte	0, 0, <-4
	.byte	LIST_END
; ----------------
; actor_render_type_shellcreeper - offset shellcreeper shape
actor_render_type_shellcreeper:
	.byte	0, <-9, <-8
	.byte	0, 0, <-4
	.byte	LIST_END
; ----------------
; actor_render_type_x8_y8 - 8x8 square
actor_render_type_x8_y8:
	.byte	0, <-4, <-4
	.byte	LIST_END
