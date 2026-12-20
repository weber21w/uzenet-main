#include "pool_ball_palette.h"

u8 Pool_BallBaseColor(u8 ball_number, BallKind kind){
	if(kind==BALL_CUE) return POOL_COL_BALL_WHITE;
	if(kind==BALL_EIGHT || ball_number==8) return POOL_COL_BALL_BLACK;

	/* Standard color pairs: 1/9 yellow, 2/10 blue, 3/11 red,
	 * 4/12 purple, 5/13 orange, 6/14 green, 7/15 maroon/red.
	 * The default 16-color scaffold reuses red for maroon to preserve white.
	 */
	switch(ball_number % 8){
	case 1: return POOL_COL_BALL_YELLOW;
	case 2: return POOL_COL_BALL_BLUE;
	case 3: return POOL_COL_BALL_RED;
	case 4: return POOL_COL_BALL_PURPLE;
	case 5: return POOL_COL_BALL_ORANGE;
	case 6: return POOL_COL_BALL_GREEN;
	case 7: return POOL_COL_BALL_DARK_RED;
	default: return POOL_COL_BALL_BLACK;
	}
}

u8 Pool_BallShadeColor(u8 ball_number, BallKind kind){
	if(kind==BALL_CUE) return POOL_COL_BALL_SHADE;
	if(kind==BALL_EIGHT || ball_number==8) return POOL_COL_BALL_SHADE;
	/* With a tight 16-color palette, retaining the base hue usually looks less
	 * muddy than forcing every colored ball through one dark neutral.  Palette
	 * artists can replace this with per-hue darks later.
	 */
	return Pool_BallBaseColor(ball_number,kind);
}

u8 Pool_BallWhiteShadeColor(void){
	return POOL_COL_BALL_SHADE;
}

u8 Pool_AtlasRemapColor(u8 ball_number, BallKind kind, u8 atlas_col){
	switch(atlas_col & 0x0f){
	case POOL_ATLAS_TRANSPARENT: return POOL_COL_TRANSPARENT;
	case POOL_ATLAS_WHITE_BASE: return POOL_COL_BALL_WHITE;
	case POOL_ATLAS_STRIPE_BASE: return Pool_BallBaseColor(ball_number,kind);
	case POOL_ATLAS_WHITE_SHADE: return Pool_BallWhiteShadeColor();
	case POOL_ATLAS_STRIPE_SHADE: return Pool_BallShadeColor(ball_number,kind);
	default: return atlas_col & 0x0f;
	}
}
