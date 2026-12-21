	.export	palette_tbl_lo
palette_tbl_lo:
	.byte	<dlist_palette_title
	.byte	<dlist_palette_game
	.byte	<dlist_palette_v2_a
	.byte	<dlist_palette_v2_b
	.byte	<dlist_palette_v2_c
	.byte	<dlist_palette_v2_d

	.export	palette_tbl_hi
palette_tbl_hi:
	.byte	>dlist_palette_title
	.byte	>dlist_palette_game
	.byte	>dlist_palette_v2_a
	.byte	>dlist_palette_v2_b
	.byte	>dlist_palette_v2_c
	.byte	>dlist_palette_v2_d
