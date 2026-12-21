.include	"const.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; course_offsets - course properties
	.export	course_offsets
course_offsets:
; course_offsets_normal - standard gameplay
	.export	course_offsets_normal
course_offsets_normal:
	.byte	actor_spawn_groups::no_00, game_platform_types::no_00, 0, 0
	.byte	actor_spawn_groups::no_01, game_platform_types::no_00, 0, 0
.if	.defined(V2)
	.byte	actor_spawn_groups::v2_00, game_platform_types::no_00, 0, 0
.endif	; V2

	.byte	COURSE_BONUS, game_platform_types::no_03, 32

.if	!.defined(V2)
	.byte	actor_spawn_groups::no_02, game_platform_types::no_01, 0, 0
	.byte	actor_spawn_groups::no_03, game_platform_types::no_01, 1, 0
	.byte	actor_spawn_groups::no_04, game_platform_types::no_02, 1, 1
	.byte	actor_spawn_groups::no_05, game_platform_types::no_02, 1, 1
.else
	.byte	actor_spawn_groups::no_02, game_platform_types::no_01, 1, 0
	.byte	actor_spawn_groups::no_03, game_platform_types::no_01, 1, 1
	.byte	actor_spawn_groups::no_04, game_platform_types::no_02, 1, 1
	.byte	actor_spawn_groups::no_05, game_platform_types::no_02, 2, 1
.endif	; V2

	.byte	COURSE_BONUS, game_platform_types::no_04, 32

.if	!.defined(V2)
	.byte	actor_spawn_groups::no_06, game_platform_types::no_03, 2, 1
	.byte	actor_spawn_groups::no_07, game_platform_types::no_03, 2, 1
	.byte	actor_spawn_groups::no_08, game_platform_types::no_03, 2, 2
	.byte	actor_spawn_groups::no_09, game_platform_types::no_03, 2, 2

	.byte	COURSE_BONUS, game_platform_types::no_04, 21

	.byte	actor_spawn_groups::no_0A, game_platform_types::no_03, 3, 2
	.byte	actor_spawn_groups::no_07, game_platform_types::no_03, 3, 2
	.byte	actor_spawn_groups::no_09, game_platform_types::no_03, 3, 3
	.byte	actor_spawn_groups::no_09, game_platform_types::no_03, 3, 4

; course_offsets_hard - hard mode entry
	.export	course_offsets_hard
course_offsets_hard:
	.byte	COURSE_BONUS, game_platform_types::no_04, 21

	.byte	actor_spawn_groups::no_0A, game_platform_types::no_03, 3, 4
	.byte	actor_spawn_groups::no_07, game_platform_types::no_03, 3, 4
	.byte	actor_spawn_groups::no_09, game_platform_types::no_03, 3, 4
	.byte	actor_spawn_groups::no_09, game_platform_types::no_03, 3, 4
.else
	.byte	actor_spawn_groups::no_06, game_platform_types::no_03, 2, 1
	.byte	actor_spawn_groups::no_07, game_platform_types::no_03, 2, 2
	.byte	actor_spawn_groups::no_08, game_platform_types::no_03, 2, 2
	.byte	actor_spawn_groups::no_06, game_platform_types::no_03, 3, 2
	.byte	actor_spawn_groups::no_07, game_platform_types::no_03, 3, 2
	.byte	actor_spawn_groups::no_08, game_platform_types::no_03, 3, 2

	.byte	COURSE_BONUS, game_platform_types::hi_bit|game_platform_types::no_03, 32

	.byte	actor_spawn_groups::no_0A, game_platform_types::no_03, 3, 4

; course_offsets_hard - hard mode entry
	.export	course_offsets_hard
course_offsets_hard:
	.byte	actor_spawn_groups::no_07, game_platform_types::no_03, 3, 4
	.byte	actor_spawn_groups::no_08, game_platform_types::no_03, 3, 4
	.byte	actor_spawn_groups::no_06, game_platform_types::no_03, 3, 4
	.byte	actor_spawn_groups::no_07, game_platform_types::no_03, 3, 4
	.byte	actor_spawn_groups::no_08, game_platform_types::no_03, 3, 4

	.byte	COURSE_BONUS, game_platform_types::hi_bit|game_platform_types::no_03, 21

	.byte	actor_spawn_groups::no_06, game_platform_types::no_03, 3, 4
.endif	; V2

	.byte	COURSE_LIST_END
; ----------------------------------------------------------------------
; course_offsets_demo - demo course properties
	.export	course_offsets_demo
course_offsets_demo:
	.byte	actor_spawn_groups::no_0B, game_platform_types::no_00, 0, 0
