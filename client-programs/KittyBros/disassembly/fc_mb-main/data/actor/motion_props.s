.include	"const.i"

.linecont	+

; ----------------------------------------------------------------------
; player_bump_veloc_y_b - bump vertical (y) velocity long
	.export	player_bump_veloc_y_b
player_bump_veloc_y_b:
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
	.byte	0
; ----------------
; player_bump_veloc_y - bump vertical (y) velocity short
	.export	player_bump_veloc_y
player_bump_veloc_y:
.if	!.defined(PAL)
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	2
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	3
.else
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
	.byte	3
.endif	; PAL
	.byte	LIST_END
; ----------------------------------------------------------------------
; player_jump_veloc_y - jump vertical (y) velocity graph
	.export	player_jump_veloc_y
player_jump_veloc_y:
.if	!.defined(PAL)
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-3
	.byte	<-3
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	0
	.byte	0
.else
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-4
	.byte	<-3
	.byte	<-3
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
.endif	; PAL
	.byte	LIST_END
; ----------------------------------------------------------------------
; player_basic_veloc_y_b - player basic vertical (y) velocity graph long
	.export	player_basic_veloc_y_b
player_basic_veloc_y_b:
.if	!.defined(PAL)
	.byte	<-2
	.byte	<-2
	.byte	<-2
.else
	.byte	<-3
	.byte	<-2
	.byte	<-2
.endif	; PAL
; ----------------
; player_basic_veloc_y - player basic vertical (y) velocity graph short
	.export	player_basic_veloc_y
player_basic_veloc_y:
.if	!.defined(PAL)
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
	.byte	<-1
	.byte	0
.else
	.byte	<-2
	.byte	<-2
	.byte	<-1
	.byte	<-1
	.byte	<-1
	.byte	0
	.byte	<-1
.endif	; PAL
	.byte	LIST_END
; ----------------------------------------------------------------------
; actor_fighterfly_veloc_y - fighterfly vertical (y) velocity graph
	.export	actor_fighterfly_veloc_y
actor_fighterfly_veloc_y:
.if	!.defined(PAL)
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	1
	.byte	1
	.byte	2
	.byte	3
	.byte	3
	.byte	4
	.byte	4
	.byte	<-52
	.byte	4
	.byte	<-52
	.byte	<-52
	.byte	<-52
	.byte	4
	.byte	<-52
.else
	.byte	0
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	1
	.byte	2
	.byte	2
	.byte	2
	.byte	2
	.byte	3
	.byte	3
	.byte	4
	.byte	4
	.byte	<-52
	.byte	4
	.byte	<-52
	.byte	<-52
	.byte	<-52
	.byte	4
	.byte	<-52
.endif	; PAL
	.byte	LIST_END
; ----------------------------------------------------------------------
; actor_motion_x_tbl - horizontal (x) velocity tables
	.export	actor_motion_x_tbl
	.export	actor_motion_x_tbl_00
	.export	actor_motion_x_tbl_00_a
	.export	actor_motion_x_tbl_00_b
	.export	actor_motion_x_tbl_00_c
	.export	actor_motion_x_tbl_01
	.export	actor_motion_x_tbl_01_a
	.export	actor_motion_x_tbl_01_b
	.export	actor_motion_x_tbl_01_c
	.export	actor_motion_x_tbl_02
	.export	actor_motion_x_tbl_02_a
	.export	actor_motion_x_tbl_02_b
	.export	actor_motion_x_tbl_02_c
	.export	actor_motion_x_tbl_02_d
	.export	actor_motion_x_tbl_02_e
	.export	actor_motion_x_tbl_02_f
actor_motion_x_tbl:
actor_motion_x_tbl_00:
actor_motion_x_tbl_00_a:
.if	!.defined(PAL)
	.byte	1, 3, 0
.else
	.byte	1, 2, 0
.endif	; PAL
actor_motion_x_tbl_00_b:
.if	!.defined(PAL)
	.byte	1, 2, 0
.else
	.byte	1, 1, 0
.endif	; PAL
actor_motion_x_tbl_00_c:	
	.byte	1, 1, 0
	.byte	LIST_END

actor_motion_x_tbl_01:
actor_motion_x_tbl_01_a:
.if	!.defined(PAL)
	.byte	1, 3, 0
.else
	.byte	1, 2, 0
.endif	; PAL
actor_motion_x_tbl_01_b:
.if	!.defined(PAL)
	.byte	1, 2, 0
.else
	.byte	1, 1, <-1
.endif	; PAL
actor_motion_x_tbl_01_c:
.if	!.defined(PAL)
	.byte	1, 1, <-1
.else
	.byte	1, 1, 0
.endif	; PAL
	.byte	LIST_END

actor_motion_x_tbl_02:
actor_motion_x_tbl_02_a:
.if	!.defined(PAL)
	.byte	1, 2, 0
.else
	.byte	1, 1, <-1
.endif
actor_motion_x_tbl_02_b:
.if	!.defined(PAL)
	.byte	1, 1, <-1
.else
	.byte	1, 1, 0
.endif	; PAL
actor_motion_x_tbl_02_c:
.if	!.defined(PAL)
	.byte	1, 1, <-1
.else
	.byte	1, 1, 0
.endif	; PAL
actor_motion_x_tbl_02_d:
.if	!.defined(PAL)
	.byte	1, 1, 0
.else
	.byte	1, 1, 1
.endif	; PAL
actor_motion_x_tbl_02_e:
.if	!.defined(PAL)
	.byte	1, 1, 0
.else
	.byte	1, 1, 1
.endif	; PAL
actor_motion_x_tbl_02_f:
.if	!.defined(PAL)
	.byte	1, 1, 1
.else
	.byte	2, 1, <-1
.endif	; PAL
	.byte	LIST_END
