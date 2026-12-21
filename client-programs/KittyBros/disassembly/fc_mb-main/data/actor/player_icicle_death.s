.include	"sys/ppu.i"

.include	"actor.i"

	.export	player_icicle_death_chr
	.export	player_icicle_death_chr_a
	.export	player_icicle_death_chr_b
	.export	player_icicle_death_chr_c
player_icicle_death_chr:
player_icicle_death_chr_a:	.byte	actor_render_frames::player_j
player_icicle_death_chr_b:	.byte	actor_render_frames::player_l
player_icicle_death_chr_c:	.byte	actor_render_frames::player_j

	.export	player_icicle_death_attr_mask
player_icicle_death_attr_mask:
	.byte	<~0
	.byte	<~obj_attr::color_bits
	.byte	<~obj_attr::color_bits

	.export	player_icicle_death_color
player_icicle_death_color:
	.byte	obj_attr::color0
	.byte	obj_attr::color2
	.byte	obj_attr::color3
