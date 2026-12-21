.include	"mem.i"

; ----------------------------------------------------------------------
; bonus_stats - handle items and counters in bonus stages
	.export	bonus_stats
bonus_stats:
	jsr	game_score_calc

	lda	bonus_stats_state
	jsr	tbljmp
	.addr	bonus_stats_init
	.addr	bonus_stats_player_a
	.addr	bonus_stats_player_b
	.addr	bonus_stats_points
