.include	"const.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; actor_spawn_tbl - table of spawn groups for levels
	.export	actor_spawn_tbl
	.export	actor_spawn_tbl_00
	.export	actor_spawn_tbl_01
	.export	actor_spawn_tbl_02
	.export	actor_spawn_tbl_03
	.export	actor_spawn_tbl_04
	.export	actor_spawn_tbl_05
	.export	actor_spawn_tbl_06
	.export	actor_spawn_tbl_07
	.export	actor_spawn_tbl_08
	.export	actor_spawn_tbl_0A
	.export	actor_spawn_tbl_0B
actor_spawn_tbl:
actor_spawn_tbl_00:	.addr	actor_spawn_00
actor_spawn_tbl_01:	.addr	actor_spawn_01
.if	.defined(V2)
	.export	actor_spawn_tbl_v2_00
actor_spawn_tbl_v2_00:	.addr	actor_spawn_v2_00
.endif	; V2
actor_spawn_tbl_02:	.addr	actor_spawn_02
actor_spawn_tbl_03:	.addr	actor_spawn_03
actor_spawn_tbl_04:	.addr	actor_spawn_04
actor_spawn_tbl_05:	.addr	actor_spawn_05
actor_spawn_tbl_06:	.addr	actor_spawn_06
actor_spawn_tbl_07:	.addr	actor_spawn_07
actor_spawn_tbl_08:	.addr	actor_spawn_08
.if	!.defined(V2)
	.export	actor_spawn_tbl_09
actor_spawn_tbl_09:	.addr	actor_spawn_09
.endif	; V2
actor_spawn_tbl_0A:	.addr	actor_spawn_0A
actor_spawn_tbl_0B:	.addr	actor_spawn_0B
actor_spawn_tbl_end:
	.assert	(((actor_spawn_tbl_end-actor_spawn_tbl)/WORD_SIZE)=actor_spawn_groups::count)\
	,error\
	,"actor_spawn_tbl mis-sized"
; ----------------
actor_spawn_00:
.if	!.defined(PAL)
	.byte	5,  actor_enemies::shellcreeper
	.byte	18, actor_enemies::shellcreeper
	.byte	31, actor_enemies::shellcreeper
.else
	.byte	4,  actor_enemies::shellcreeper
	.byte	14, actor_enemies::shellcreeper
	.byte	25, actor_enemies::shellcreeper
.endif	; PAL
	.byte	LIST_END

actor_spawn_01:
.if	!.defined(PAL)
	.byte	5,  actor_enemies::shellcreeper
	.byte	18, actor_enemies::shellcreeper
	.byte	31, actor_enemies::shellcreeper
	.byte	25, actor_enemies::shellcreeper
.if	!.defined(V2)
	.byte	31, actor_enemies::shellcreeper
.endif	; V2
.else
	.byte	4,  actor_enemies::shellcreeper
	.byte	14, actor_enemies::shellcreeper
	.byte	25, actor_enemies::shellcreeper
	.byte	20, actor_enemies::shellcreeper
.if	!.defined(V2)
	.byte	25, actor_enemies::shellcreeper
.endif	; V2
.endif	; PAL
	.byte	LIST_END

.if	.defined(V2)
actor_spawn_v2_00:
.if	!.defined(PAL)
	.byte	5,  actor_enemies::shellcreeper
	.byte	18, actor_enemies::shellcreeper
	.byte	31, actor_enemies::shellcreeper
	.byte	5, actor_enemies::shellcreeper
	.byte	18, actor_enemies::shellcreeper
	.byte	31, actor_enemies::shellcreeper
.else
	.byte	4,  actor_enemies::shellcreeper
	.byte	14, actor_enemies::shellcreeper
	.byte	25, actor_enemies::shellcreeper
	.byte	4, actor_enemies::shellcreeper
	.byte	14, actor_enemies::shellcreeper
	.byte	25, actor_enemies::shellcreeper
.endif	; PAL
	.byte	LIST_END
.endif	; V2

actor_spawn_02:
.if	!.defined(PAL)
	.byte	5,  actor_enemies::sidestepper
	.byte	12, actor_enemies::sidestepper
	.byte	43, actor_enemies::sidestepper
	.byte	12, actor_enemies::sidestepper
.else
	.byte	4,  actor_enemies::sidestepper
	.byte	10, actor_enemies::sidestepper
	.byte	36, actor_enemies::sidestepper
	.byte	10,  actor_enemies::sidestepper
.endif	; PAL
	.byte	LIST_END

actor_spawn_03:
.if	!.defined(PAL)
	.byte	3,  actor_enemies::sidestepper
	.byte	12, actor_enemies::sidestepper
	.byte	49, actor_enemies::shellcreeper
	.byte	6,  actor_enemies::shellcreeper
	.byte	73, actor_enemies::sidestepper
	.byte	7,  actor_enemies::sidestepper
.else
	.byte	3,  actor_enemies::sidestepper
	.byte	10, actor_enemies::sidestepper
	.byte	40, actor_enemies::shellcreeper
	.byte	5,  actor_enemies::shellcreeper
	.byte	60, actor_enemies::sidestepper
	.byte	6,  actor_enemies::sidestepper
.endif	; PAL
	.byte	LIST_END

actor_spawn_04:
.if	!.defined(PAL)
	.byte	12, actor_enemies::fighterfly
	.byte	12, actor_enemies::fighterfly
	.byte	49, actor_enemies::fighterfly
	.byte	12, actor_enemies::fighterfly
.else
	.byte	10, actor_enemies::fighterfly
	.byte	10, actor_enemies::fighterfly
	.byte	40, actor_enemies::fighterfly
	.byte	10, actor_enemies::fighterfly
.endif	; PAL
	.byte	LIST_END

actor_spawn_05:
.if	!.defined(PAL)
	.byte	12, actor_enemies::fighterfly
	.byte	12, actor_enemies::fighterfly
	.byte	49, actor_enemies::sidestepper
	.byte	6,  actor_enemies::sidestepper
.if	.defined(V2)
	.byte	32, actor_enemies::fighterfly
.endif	; V2
	.byte	49, actor_enemies::fighterfly
.else
	.byte	10, actor_enemies::fighterfly
	.byte	10, actor_enemies::fighterfly
	.byte	40, actor_enemies::sidestepper
	.byte	5,  actor_enemies::sidestepper
.if	.defined(V2)
	.byte	26, actor_enemies::fighterfly
.endif	; V2
	.byte	40, actor_enemies::fighterfly
.endif	; PAL
	.byte	LIST_END

actor_spawn_06:
.if	!.defined(PAL)
	.byte	3,  actor_enemies::shellcreeper
	.byte	12, actor_enemies::shellcreeper
	.byte	49, actor_enemies::fighterfly
	.byte	6,  actor_enemies::shellcreeper
	.byte	49, actor_enemies::shellcreeper
.else
	.byte	3,  actor_enemies::shellcreeper
	.byte	10, actor_enemies::shellcreeper
	.byte	40, actor_enemies::fighterfly
	.byte	5,  actor_enemies::shellcreeper
	.byte	40, actor_enemies::shellcreeper
.endif	; PAL
	.byte	LIST_END

actor_spawn_07:
.if	!.defined(PAL)
	.byte	3,  actor_enemies::sidestepper
	.byte	12, actor_enemies::sidestepper
	.byte	49, actor_enemies::fighterfly
	.byte	6,  actor_enemies::sidestepper
	.byte	49, actor_enemies::sidestepper
.else
	.byte	3,  actor_enemies::sidestepper
	.byte	10, actor_enemies::sidestepper
	.byte	40, actor_enemies::fighterfly
	.byte	5,  actor_enemies::sidestepper
	.byte	40, actor_enemies::sidestepper
.endif	; PAL
	.byte	LIST_END

actor_spawn_08:
.if	!.defined(PAL)
	.byte	12, actor_enemies::fighterfly
	.byte	12, actor_enemies::sidestepper
	.byte	49, actor_enemies::sidestepper
	.byte	6,  actor_enemies::sidestepper
	.byte	49, actor_enemies::fighterfly
	.byte	18, actor_enemies::sidestepper
.else
	.byte	10, actor_enemies::fighterfly
	.byte	10, actor_enemies::sidestepper
	.byte	40, actor_enemies::sidestepper
	.byte	5,  actor_enemies::sidestepper
	.byte	40, actor_enemies::fighterfly
	.if	!.defined(CLS)
	.byte	14, actor_enemies::sidestepper
	.else
	.byte	15, actor_enemies::sidestepper
	.endif	; CLS
.endif	; PAL
	.byte	LIST_END

.if	!.defined(V2)
actor_spawn_09:
.if	!.defined(PAL)
	.byte	3, actor_enemies::sidestepper
	.byte	12, actor_enemies::sidestepper
	.byte	49, actor_enemies::sidestepper
	.byte	6, actor_enemies::fighterfly
	.byte	49, actor_enemies::fighterfly
	.byte	18, actor_enemies::sidestepper
.else
	.byte	3, actor_enemies::sidestepper
	.byte	10, actor_enemies::sidestepper
	.byte	40, actor_enemies::sidestepper
	.byte	5, actor_enemies::fighterfly
	.byte	40, actor_enemies::fighterfly
	.byte	14, actor_enemies::sidestepper
.endif	; PAL
	.byte	LIST_END
.endif	; V2

actor_spawn_0A:
.if	!.defined(PAL)
	.byte	3,  actor_enemies::shellcreeper
	.byte	12, actor_enemies::shellcreeper
	.byte	49, actor_enemies::sidestepper
	.byte	6,  actor_enemies::shellcreeper
	.byte	6,  actor_enemies::shellcreeper
.else
	.byte	3,  actor_enemies::shellcreeper
	.byte	10, actor_enemies::shellcreeper
	.byte	40, actor_enemies::sidestepper
	.byte	5,  actor_enemies::shellcreeper
	.byte	5,  actor_enemies::shellcreeper
.endif	; PAL
	.byte	LIST_END

actor_spawn_0B:
.if	!.defined(PAL)
	.byte	1, actor_enemies::shellcreeper
	.byte	5, actor_enemies::shellcreeper
	.byte	64, actor_enemies::shellcreeper
	.byte	255, actor_enemies::shellcreeper
.else
	.byte	1, actor_enemies::shellcreeper
	.if	!.defined(CLS)
	.byte	5, actor_enemies::shellcreeper
	.byte	49, actor_enemies::shellcreeper
	.else
	.byte	4, actor_enemies::shellcreeper
	.byte	53, actor_enemies::shellcreeper
	.endif
	.byte	255, actor_enemies::shellcreeper
.endif	; PAL
	.byte	LIST_END
