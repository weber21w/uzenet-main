.include	"const.i"

; ----------------------------------------------------------------------
; actor_kick_veloc - velocity graph for actor hits
	.export	actor_kick_veloc
actor_kick_veloc:
	.byte	0, 3
	.byte	<-1, 3
	.byte	0, 3
	.byte	0, 3
	.byte	<-1, 3
	.byte	1, 3
	.byte	1, 3
	.byte	0, 3
	.byte	1, 3
	.byte	2, 3
	.byte	2, 3
	.byte	2, 2
	.byte	2, 2
	.byte	3, 2
	.byte	3, 2
	.byte	3, 2
	.byte	3, 1
	.byte	3, 1
	.byte	3, 1
	.byte	3, 1
	.byte	4, 0
	.byte	4, 1
	.byte	4, 0
	.byte	4, 1
	.byte	4, 1
	.byte	LIST_END
; ----------------------------------------------------------------------
; actor_pow_veloc_y - pow block vertical (y) velocity graph
	.export	actor_pow_veloc_y
actor_pow_veloc_y:
	.byte	0
	.byte	1
	.byte	2
	.byte	2
	.byte	1
	.byte	0
	.byte	LIST_END
; ----------------------------------------------------------------------
.if	!.defined(FDS)
	.include	"../demo_joypad.s"
.endif	; FDS
