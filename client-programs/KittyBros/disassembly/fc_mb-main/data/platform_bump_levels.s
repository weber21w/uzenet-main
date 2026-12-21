.include	"const.i"

; platform_bump_levels - platform level assignment for bumps
	.export	platform_bump_levels, platform_bump_levels_end
platform_bump_levels:
	.byte	platform_bump_levels::level_01
	.byte	platform_bump_levels::level_03
	.byte	platform_bump_levels::level_02
platform_bump_levels_end:
