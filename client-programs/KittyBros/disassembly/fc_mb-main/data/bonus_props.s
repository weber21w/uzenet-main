.include	"charmap.i"
.include	"actor.i"

; ----------------------------------------------------------------------
; bonus_coin_props - coin positions and animation cues
	.export	bonus_coin_props
bonus_coin_props:
	.byte	56,   36,  actor_ani_ids::coin+0
	.byte	<-56, 36,  actor_ani_ids::coin+2
	.byte	24,   90,  actor_ani_ids::coin+1
	.byte	44,   90,  actor_ani_ids::coin+4
	.byte	<-44, 90,  actor_ani_ids::coin+4
	.byte	<-24, 90,  actor_ani_ids::coin+1
	.byte	96,   138, actor_ani_ids::coin+3
	.byte	<-96, 138, actor_ani_ids::coin+2
	.byte	40,   186, actor_ani_ids::coin+1
	.byte	<-40, 186, actor_ani_ids::coin+4
; ----------------------------------------------------------------------
; rlist_bonus_coin_multi - coin multiplier string
	.export	rlist_bonus_coin_multi
rlist_bonus_coin_multi:
	.byte	((((:++)-(:+))/((:++)-(:+)))<<4)|(((:++)-(:+))<<0)
	: .byte	"X 800"
	:
