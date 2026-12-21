.include	"chr.i"

; ----------------------------------------------------------------------
; actor_score_chr_ids - CHR IDs for hovering scores
	.export	actor_score_chr_ids, actor_score_chr_a, actor_score_chr_b
	.export	actor_score_chr_fire_a, actor_score_chr_fire_b
actor_score_chr_ids:
actor_score_chr_a:
	.byte	chr_obj::score+2
	.byte	chr_obj::score+4
	.byte	chr_obj::score+5
	.byte	chr_obj::score+6

actor_score_chr_fire_a:
	.byte	chr_obj::score+0

actor_score_chr_b:
	.byte	chr_obj::score+1

actor_score_chr_fire_b:
.if	.defined(CLS)
	.byte	chr_obj::score+3
.endif	; CLS
