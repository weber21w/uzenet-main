; ----------------------------------------------------------------------
; fireball_timers - fireball spawn debounce timers
	.export	fireball_timers
fireball_timers:
.if	!.defined(PAL)
	.byte	40, 30, 10, 5
	.byte	15, 10, 7, 3
	.byte	50, 50, 40, 38
	.byte	30, 30, 28, 18
; ----------------
	.byte	40, 40, 28, 18
	.byte	28, 28, 18, 10
	.byte	30, 20, 20, 18
	.byte	20, 18, 10, 8
.else
	.byte	33, 25, 8, 4
	.byte	13, 8, 6, 3
	.byte	40, 40, 33, 31
	.byte	25, 25, 23, 15
; ----------------
	.byte	33, 33, 23, 15
	.byte	23, 23, 15, 8
	.byte	25, 16, 16, 15
	.byte	16, 15, 8, 6
.endif	; PAL
; ----------------------------------------------------------------------
; fireball_platform_pos_y - vertical (y) position for fireball spawn per platform level
	.export	fireball_platform_pos_y
fireball_platform_pos_y:
	.byte	204
	.byte	156
	.byte	108
	.byte	60
; ----------------------------------------------------------------------
.if	!.defined(FDS)
	.include	"../dlists/title.s"
.endif	; !FDS
