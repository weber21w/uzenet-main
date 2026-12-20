#include <uzebox.h>
#include <avr/pgmspace.h>
#include "billiards_config.h"
#include "uze_billiards.h"
#include "pool_table.h"
#include "pool_ball_frames.h"
#include "pool_math_tables.h"
#include "pool_render_hooks.h"
#include "mode13_ball_assets.h"
#include "mode13_palette.h"

#ifndef POOL_RAM_TILE_BUDGET
#define POOL_RAM_TILE_BUDGET RAM_TILES_COUNT
#endif
#ifndef POOL_AIM_TILE_RESERVE
#define POOL_AIM_TILE_RESERVE 4
#endif
#ifndef POOL_DRAW_CUE_STICK
#define POOL_DRAW_CUE_STICK 1
#endif

#define OVERLAY_STAGE_COUNT       (MAX_SPRITES-MAX_BALLS)
#define OVERLAY_CRITICAL_FLAG     0x20
#define BALL_TILE_ALIGNED_FLAG    0x10
#ifndef POOL_SMOOTH_BALLS
#define POOL_SMOOTH_BALLS (POOL_RAM_TILE_BUDGET>=24 && POOL_LOW_FLICKER_BALLS)
#endif
#ifndef POOL_SPRITE_PRIORITY_HOLD
#define POOL_SPRITE_PRIORITY_HOLD 2
#endif

#if MAX_SPRITES < (MAX_BALLS+4)
#error Mode 13 compact renderer requires at least four overlay sprite slots
#endif
#if POOL_RAM_TILE_BUDGET > MAX_BALLS
/* Output is capped to MAX_BALLS before staged overlays are replayed. */
#endif

extern void ProcessSprites(void);
extern u8 free_tile_index;

static u8 priority_phase;
static u8 priority_hold;
static u8 overlay_count;
static u8 emit_index;
static u8 predicted_tiles;
static u8 rejected_sprites;
static u8 last_kernel_tiles;
static u8 peak_kernel_tiles;

static u8 logical_ball_x[MAX_BALLS];
static u8 logical_ball_y[MAX_BALLS];
static u8 logical_ball_tile[MAX_BALLS];
static u8 logical_ball_flags[MAX_BALLS];
static u16 moving_ball_bits;
static u8 occupied_cells[(MODE84_VRAM_W*MODE84_VRAM_H+7)/8];
static struct SpriteStruct overlay_stage[OVERLAY_STAGE_COUNT];
static struct SpriteStruct next_sprites[MAX_SPRITES];
static volatile u8 sprites_pending;
static volatile u8 sprites_dirty;

static void commit_sprites(void){
	if(!sprites_pending)return;
#ifdef __AVR__
	__asm__ __volatile__("" ::: "memory");
#endif
	for(u8 i=0;i<MAX_SPRITES;i++)sprites[i]=next_sprites[i];
	sprites_dirty=1;
#ifdef __AVR__
	__asm__ __volatile__("" ::: "memory");
#endif
	sprites_pending=0;
}

#ifdef __AVR__
extern void ProcessFading(void);
/* The stock compositor's RAM tiles remain valid until a complete new frame
 * is committed. Rebuilding identical tiles on every intervening video field
 * stole most of the CPU time needed for collisions. */
void VideoModeVsync(void){
	ProcessFading();
	if(sprites_dirty){ProcessSprites();sprites_dirty=0;}
}
#endif

#if !POOL_SMOOTH_BALLS
static u8 object_ball_for_rank(u8 rank){
	u8 id=(u8)(1+priority_phase+rank);
	while(id>15) id=(u8)(id-15);
	return id;
}
#endif

static u8 font_index(char ch){
	if(ch>='A' && ch<='Z') return (u8)(ch-'A');
	if(ch>='0' && ch<='9') return (u8)(26+(ch-'0'));
	return 0xff;
}

static void clear_occupancy(void){
	for(u8 i=0;i<sizeof occupied_cells;i++)occupied_cells[i]=0;
	predicted_tiles=0;
	rejected_sprites=0;
	emit_index=0;
}

static u8 occupancy_test(u16 cell){
	return occupied_cells[cell>>3]&(u8)(1U<<(cell&7));
}

static void occupancy_set(u16 cell){
	if(predicted_tiles<POOL_RAM_TILE_BUDGET)
		{occupied_cells[cell>>3]|=(u8)(1U<<(cell&7));predicted_tiles++;}
}

/* Mode 13 spends one RAM tile for every distinct background tile cell touched
 * by at least one sprite. Pre-budget complete sprites so the kernel never runs
 * out midway through a ball and leaves a clipped half-ball on screen.
 */
static u8 try_emit_sprite(const struct SpriteStruct* src, u8 tile_limit){
	u8 tx0,tx1,ty0,ty1,tx,ty,new_tiles=0;
	u16 cells[4];
	u8 cell_count=0;
	struct SpriteStruct* dst;

	if(src->x==OFF_SCREEN) return 1;
	if(src->x>(SCR_W_PX-8) || src->y>(SCR_H_PX-8)) return 0;
	if(emit_index>=MAX_SPRITES) return 0;

	tx0=(u8)(src->x>>3);
	tx1=(u8)((src->x+7)>>3);
	ty0=(u8)(src->y>>3);
	ty1=(u8)((src->y+7)>>3);
	for(ty=ty0;ty<=ty1;ty++){
		for(tx=tx0;tx<=tx1;tx++){
			u16 cell=(u16)ty*(u16)MODE84_VRAM_W+(u16)tx;
			cells[cell_count++]=cell;
			if(!occupancy_test(cell)) new_tiles++;
		}
	}
	if((u8)(predicted_tiles+new_tiles)>tile_limit) return 0;
	for(tx=0;tx<cell_count;tx++)
		if(!occupancy_test(cells[tx])) occupancy_set(cells[tx]);

	dst=&next_sprites[emit_index++];
	*dst=*src;
	dst->flags&=(u8)~(OVERLAY_CRITICAL_FLAG|BALL_TILE_ALIGNED_FLAG);
	return 1;
}

static u8 try_emit_ball(struct SpriteStruct s,u8 limit){
	if(try_emit_sprite(&s,limit))return 1;
#if POOL_SMOOTH_BALLS
	/* Keep every ball visible. Use exact pixels first; crowded frames can
	 * align one axis, then both, rather than dropping a whole ball. */
	if(s.flags&BALL_TILE_ALIGNED_FLAG){
		u8 x=s.x,y=s.y;
		u8 ax=(u8)((x+4)&~7),ay=(u8)((y+4)&~7);
		u8 dx=ax>x?ax-x:x-ax,dy=ay>y?ay-y:y-ay;
		if(dx<dy)s.x=ax;else s.y=ay;
		if(try_emit_sprite(&s,limit))return 1;
		s.x=x;s.y=y;
		if(dx<dy)s.y=ay;else s.x=ax;
		if(try_emit_sprite(&s,limit))return 1;
		s.x=ax;s.y=ay;
		return try_emit_sprite(&s,limit);
	}
#endif
	return 0;
}

static struct SpriteStruct ball_sprite(u8 ball_id){
	struct SpriteStruct s;
	s.x=logical_ball_x[ball_id];
	s.y=logical_ball_y[ball_id];
	s.tileIndex=logical_ball_tile[ball_id];
	s.flags=logical_ball_flags[ball_id];
	return s;
}

void Pool_RenderInit(void){
	u8 i;
	for(i=0;i<MAX_BALLS;i++) logical_ball_x[i]=OFF_SCREEN;
	for(i=0;i<MAX_SPRITES;i++) sprites[i].x=OFF_SCREEN;
	last_kernel_tiles=0;
	peak_kernel_tiles=0;
	priority_phase=0;
	priority_hold=0;
	moving_ball_bits=0;
	sprites_pending=0;
	sprites_dirty=1;
#ifdef __AVR__
	SetUserPreVsyncCallback(commit_sprites);
#endif
	SetPalette(PoolMode13Palette,15);
	SetSpritesTileBank(0,(const char*)PoolBallBank0);
	SetSpritesTileBank(1,(const char*)PoolBallBank1);
	SetSpritesTileBank(2,(const char*)PoolBallBank2);
	SetSpritesTileBank(3,(const char*)PoolBallBank3);
}

void Pool_RenderBegin(void){
	/* Keep the live sprite list intact while game logic and physics build the
	 * next frame.  Break-shot physics can cross one or more video boundaries on
	 * AVR; clearing sprites here made those intervening frames completely empty.
	 * The compact list is replaced only in Pool_RenderEnd(). */
	last_kernel_tiles=free_tile_index;
	if(last_kernel_tiles>peak_kernel_tiles) peak_kernel_tiles=last_kernel_tiles;
	priority_hold++;
	if(priority_hold>=POOL_SPRITE_PRIORITY_HOLD){
		priority_hold=0;
		priority_phase++;
		if(priority_phase>=15) priority_phase=0;
	}
	overlay_count=0;
}

void Pool_RenderEnd(void){
#ifdef __AVR__
	/* Physics can run while the preceding frame waits for vertical blank.
	 * Only the final staging-buffer write needs to wait for its commit. */
	while(sprites_pending)WaitVsync(1);
	__asm__ __volatile__("" ::: "memory");
#endif
	u8 i;
	u8 regular_overlays=0;
	u8 object_limit=POOL_RAM_TILE_BUDGET;
	u8 remaining=0;
	struct SpriteStruct s;

	clear_occupancy();
	for(i=0;i<MAX_BALLS;i++)if(logical_ball_x[i]!=OFF_SCREEN)remaining++;

	/* Cue ball is always first. A placement/contact ghost is next because it is
	 * essential feedback. Object balls then receive rotating priority. Ordinary
	 * guide dots use only the reserved tail of the RAM-tile budget.
	 */
	s=ball_sprite(0);
	if(s.x!=OFF_SCREEN)remaining--;
	if(!try_emit_ball(s,POOL_SMOOTH_BALLS && POOL_RAM_TILE_BUDGET>remaining?
		POOL_RAM_TILE_BUDGET-remaining:POOL_RAM_TILE_BUDGET) && s.x!=OFF_SCREEN) rejected_sprites++;

	for(i=0;i<overlay_count;i++){
		struct SpriteStruct* staged=&overlay_stage[i];
		if(staged->flags&OVERLAY_CRITICAL_FLAG){
			if(!try_emit_sprite(staged,POOL_RAM_TILE_BUDGET)) rejected_sprites++;
		}else regular_overlays++;
	}

	if(regular_overlays && POOL_RAM_TILE_BUDGET>POOL_AIM_TILE_RESERVE)
		object_limit=(u8)(POOL_RAM_TILE_BUDGET-POOL_AIM_TILE_RESERVE);

	/* Moving balls receive first admission so a late rolling ball does not vanish
	 * behind already-stopped balls.  Within each class the phase still rotates,
	 * distributing the unavoidable 16-tile multiplexing fairly. */
	{
		u8 pass;
		for(pass=0;pass<2;pass++){
			for(i=0;i<15;i++){
				u8 id;
				u8 moving;
				if(emit_index>=(POOL_SMOOTH_BALLS?MAX_SPRITES:MAX_BALLS)) break;
#if POOL_SMOOTH_BALLS
				id=(u8)(i+1); /* stable admission avoids stationary position shimmer */
#else
				id=object_ball_for_rank(i);
#endif
				moving=(u8)((moving_ball_bits&(u16)(1U<<id))!=0);
				if(moving!=(u8)(pass==0)) continue;
				s=ball_sprite(id);
				if(s.x!=OFF_SCREEN)remaining--;
				if(!try_emit_ball(s,POOL_SMOOTH_BALLS?(object_limit>remaining?object_limit-remaining:0):object_limit) && s.x!=OFF_SCREEN) rejected_sprites++;
			}
		}
	}

	/* Ordinary overlays are committed last.  They live in a private staging
	 * array, so the previous live Mode 13 list remains intact until this compact
	 * replacement list is ready. */
	for(i=0;i<overlay_count;i++){
		struct SpriteStruct* staged=&overlay_stage[i];
		if(!(staged->flags&OVERLAY_CRITICAL_FLAG)){
			if(!try_emit_sprite(staged,POOL_RAM_TILE_BUDGET)) rejected_sprites++;
		}
	}

	while(emit_index<MAX_SPRITES) next_sprites[emit_index++].x=OFF_SCREEN;
#ifdef __AVR__
	__asm__ __volatile__("" ::: "memory");
#endif
	sprites_pending=1;
#if !defined(__AVR__) && !defined(POOL_HOST_RENDER_DEFER)
	commit_sprites();
#endif
}

void Pool_RenderProcess(void){
	/* Mode 13 calls ProcessSprites() from VideoModeVsync(). Calling it here as
	 * well rebuilds all RAM tiles twice per frame. */
}

u8 Pool_RenderLastRamTiles(void){ return last_kernel_tiles; }
u8 Pool_RenderPeakRamTiles(void){ return peak_kernel_tiles; }
u8 Pool_RenderRejectedSprites(void){ return rejected_sprites; }

void Pool_HideBall(u8 ball_id){
	if(ball_id<MAX_BALLS) logical_ball_x[ball_id]=OFF_SCREEN;
}

void Pool_SetBallMotionPriority(u8 ball_id, u8 moving){
	if(ball_id>=MAX_BALLS) return;
	if(moving) moving_ball_bits|=(u16)(1U<<ball_id);
	else moving_ball_bits&=(u16)~(u16)(1U<<ball_id);
}

u8 Pool_LoadBallFrame4bpp(u8 ball_id, u8 ball_kind, u8 ball_number,
	u8 frame_key, u8 frame_px, u8 visible_px){
	u8 tile;
	u8 flags;
	if(ball_id>=MAX_BALLS || frame_px!=8) return 0;

	if(visible_px<8){
		u8 slot=(visible_px>=6)?0:((visible_px>=4)?1:2);
		tile=(u8)(POOL_M13_SHRINK_BASE+(ball_number&15)*3+slot);
		flags=SPRITE_BANK3;
#if POOL_LOW_FLICKER_BALLS
	}else if(ball_kind==BALL_STRIPE && ball_number>=9 && ball_number<=12){
		u8 rot=(u8)((frame_key>>2)&(POOL_M13_STRIPE_FRAMES-1));
		tile=(u8)((ball_number-9)*(POOL_M13_STRIPE_FRAMES*POOL_M13_POSITION_FRAMES)+
			rot*POOL_M13_POSITION_FRAMES);
		flags=(u8)(SPRITE_BANK0|BALL_TILE_ALIGNED_FLAG);
	}else if(ball_kind==BALL_STRIPE && ball_number>=13 && ball_number<=15){
		u8 rot=(u8)((frame_key>>2)&(POOL_M13_STRIPE_FRAMES-1));
		tile=(u8)((ball_number-13)*(POOL_M13_STRIPE_FRAMES*POOL_M13_POSITION_FRAMES)+
			rot*POOL_M13_POSITION_FRAMES);
		flags=(u8)(SPRITE_BANK1|BALL_TILE_ALIGNED_FLAG);
	}else{
		u8 az=(u8)(frame_key%POOL_BALL_AZ_FRAMES);
		u8 tilt=(u8)(frame_key/POOL_BALL_AZ_FRAMES);
		u8 hi_slot=(u8)(tilt*4+(az>>1));
		u8 rot=(u8)(hi_slot>>2);
		if(rot>=POOL_M13_SPOT_FRAMES) rot=POOL_M13_SPOT_FRAMES-1;
		if(ball_kind==BALL_CUE || ball_number==0) tile=0;
		else if(ball_kind==BALL_EIGHT || ball_number==8)
			tile=(u8)((1+rot)*POOL_M13_POSITION_FRAMES);
		else
			tile=(u8)((1+POOL_M13_SPOT_FRAMES)*POOL_M13_POSITION_FRAMES+((ball_number-1)&7)*
				(POOL_M13_SPOT_FRAMES*POOL_M13_POSITION_FRAMES)+
				rot*POOL_M13_POSITION_FRAMES);
		flags=(u8)(SPRITE_BANK2|BALL_TILE_ALIGNED_FLAG);
#else
	}else if(ball_kind==BALL_STRIPE && ball_number>=9 && ball_number<=12){
		tile=(u8)((ball_number-9)*POOL_M13_STRIPE_FRAMES+
			(frame_key&(POOL_M13_STRIPE_FRAMES-1)));
		flags=SPRITE_BANK0;
	}else if(ball_kind==BALL_STRIPE && ball_number>=13 && ball_number<=15){
		tile=(u8)((ball_number-13)*POOL_M13_STRIPE_FRAMES+
			(frame_key&(POOL_M13_STRIPE_FRAMES-1)));
		flags=SPRITE_BANK1;
	}else{
		u8 az=(u8)(frame_key%POOL_BALL_AZ_FRAMES);
		u8 tilt=(u8)(frame_key/POOL_BALL_AZ_FRAMES);
		u8 slot=(u8)(tilt*4+(az>>1));
		if(slot>=POOL_M13_SPOT_FRAMES) slot=POOL_M13_SPOT_FRAMES-1;
		if(ball_kind==BALL_CUE || ball_number==0) tile=0;
		else if(ball_kind==BALL_EIGHT || ball_number==8) tile=(u8)(1+slot);
		else tile=(u8)(17+((ball_number-1)&7)*POOL_M13_SPOT_FRAMES+slot);
		flags=SPRITE_BANK2;
#endif
	}
	logical_ball_tile[ball_id]=tile;
	logical_ball_flags[ball_id]=flags;
	return 1;
}

void Pool_LoadBallRamTiles4bpp(u8 ball_id, const u8* pixels_4bpp, u8 frame_px){
	(void)ball_id; (void)pixels_4bpp; (void)frame_px;
}

#if POOL_LOW_FLICKER_BALLS && !POOL_SMALL_BALL_ASSETS
/* Quantize a seven-pixel ball to positions {0,1,8} within each eight-pixel
 * interval. The descriptor remains tile-aligned and the ROM frame supplies
 * the internal 0- or 1-pixel offset. Maximum visual error is three pixels while
 * each full-size ball costs exactly one Mode 13 RAM tile.
 */
static u8 quantize_ball_axis(s16 desired, u8* base){
	u8 rem;
	if(desired<0) desired=0;
	rem=(u8)desired&7;
	*base=(u8)desired&0xf8;
	if(rem==0) return 0;
	if(rem<=4) return 1;
	*base=(u8)(*base+8);
	return 0;
}
#endif

void Pool_StampBallBlock(u8 ball_id, s16 sx, s16 sy, u8 frame_px){
	(void)frame_px;
	if(ball_id>=MAX_BALLS) return;
	if(sx<=-8 || sy<=-8 || sx>=SCR_W_PX || sy>=SCR_H_PX){
		logical_ball_x[ball_id]=OFF_SCREEN;
		return;
	}
#if POOL_LOW_FLICKER_BALLS
	if(logical_ball_flags[ball_id]&BALL_TILE_ALIGNED_FLAG){
#if POOL_SMOOTH_BALLS
		logical_ball_x[ball_id]=(u8)(sx+1);
		logical_ball_y[ball_id]=(u8)(sy+1);
#elif POOL_SMALL_BALL_ASSETS
		logical_ball_x[ball_id]=(u8)((sx+5)&~7);
		logical_ball_y[ball_id]=(u8)((sy+5)&~7);
#else
		u8 qx,qy,bx,by;
		/* Center the seven-pixel visual approximately on the original eight-pixel physics ball. */
		qx=quantize_ball_axis((s16)(sx+1),&bx);
		qy=quantize_ball_axis((s16)(sy+1),&by);
		logical_ball_x[ball_id]=bx;
		logical_ball_y[ball_id]=by;
		logical_ball_tile[ball_id]=(u8)(logical_ball_tile[ball_id]+(qy<<1)+qx);
#endif
		return;
	}
#endif
	logical_ball_x[ball_id]=(u8)sx;
	logical_ball_y[ball_id]=(u8)sy;
}

void Pool_DrawBallShadow(s16 sx, s16 sy, u8 size_px){
	(void)sx; (void)sy; (void)size_px;
}

static struct SpriteStruct* alloc_overlay(void){
	if(overlay_count>=OVERLAY_STAGE_COUNT) return 0;
	return &overlay_stage[overlay_count++];
}

void Pool_DrawAimDot(s16 x, s16 y, u8 color_idx){
	struct SpriteStruct* s;
	u8 dx,dy;
	(void)color_idx;
	if(x<0 || y<0 || x>=SCR_W_PX || y>=SCR_H_PX) return;
	s=alloc_overlay();
	if(!s) return;
	dx=(u8)x&7;
	dy=(u8)y&7;
	s->x=(u8)x&0xf8;
	s->y=(u8)y&0xf8;
	s->tileIndex=(u8)(POOL_M13_AIM_DOT_BASE+(dy<<3)+dx);
	s->flags=SPRITE_BANK3;
}

void Pool_DrawGhostCue(const u8* pixels_4bpp, s16 sx, s16 sy, u8 size_px){
	struct SpriteStruct* s;
	(void)pixels_4bpp; (void)size_px;
	if(sx<=-8 || sy<=-8 || sx>=SCR_W_PX || sy>=SCR_H_PX) return;
	s=alloc_overlay();
	if(!s) return;
	if(sx<0) sx=0;
	if(sy<0) sy=0;
	if(sx>SCR_W_PX-8) sx=SCR_W_PX-8;
	if(sy>SCR_H_PX-8) sy=SCR_H_PX-8;
	s->x=(u8)sx;
	s->y=(u8)sy;
	s->tileIndex=POOL_M13_GHOST_TILE;
	s->flags=(u8)(SPRITE_BANK3|OVERLAY_CRITICAL_FLAG);
}


#if POOL_DRAW_CUE_STICK
static void stage_cue_segment(s16 center_x, s16 center_y, u8 tile, u8 critical){
	struct SpriteStruct* s;
	s16 x=(s16)(center_x-4);
	s16 y=(s16)(center_y-4);
	if(x<0 || y<0 || x>SCR_W_PX-8 || y>SCR_H_PX-8) return;
	s=alloc_overlay();
	if(!s) return;
	s->x=(u8)x;
	s->y=(u8)y;
	s->tileIndex=tile;
	s->flags=(u8)(SPRITE_BANK3|(critical?OVERLAY_CRITICAL_FLAG:0));
}
#endif

void Pool_DrawCueStick(s16 cue_x, s16 cue_y, u16 angle_deg,
	u8 pullback_px, u8 critical){
#if POOL_DRAW_CUE_STICK
	u8 bin;
	u8 shaft_bin;
	s16 c,st;
	s16 d1,d2;
	s16 x1,y1,x2,y2;
	angle_deg%=360U;
	bin=(u8)(((u32)angle_deg*16UL+180UL)/360UL);
	if(bin>=POOL_M13_CUE_TIP_FRAMES) bin=0;
	shaft_bin=(u8)(bin&(POOL_M13_CUE_SHAFT_FRAMES-1));
	c=(s16)pgm_read_word(&pool_cos360_q15[angle_deg]);
	st=(s16)pgm_read_word(&pool_cos360_q15[(angle_deg+90U)%360U]);

	/* Segment one carries the chalked tip and stops just short of the cue ball.
	 * Segment two extends the butt without requiring a 16x8 metasprite format.
	 */
	d1=(s16)(BALL_RADIUS+4U+pullback_px);
	d2=(s16)(d1+7);
	x1=(s16)(cue_x-(((s32)c*d1)>>15));
	y1=(s16)(cue_y-(((s32)st*d1)>>15));
	x2=(s16)(cue_x-(((s32)c*d2)>>15));
	y2=(s16)(cue_y-(((s32)st*d2)>>15));
	stage_cue_segment(x1,y1,(u8)(POOL_M13_CUE_TIP_BASE+bin),critical);
#if OVERLAY_STAGE_COUNT >= 6
	stage_cue_segment(x2,y2,(u8)(POOL_M13_CUE_SHAFT_BASE+shaft_bin),critical);
#else
	(void)x2; (void)y2; (void)shaft_bin;
#endif
#else
	(void)cue_x; (void)cue_y; (void)angle_deg; (void)pullback_px; (void)critical;
#endif
}

void Pool_DrawHudText(u8 x_tile, u8 y_tile, const char* text){
	while(*text && x_tile<MODE84_VRAM_W){
		u8 gi=font_index(*text++);
		if(gi==0xff) vram[PoolVramIndex(x_tile,y_tile)]=
			(u8)(POOL_TILE_BASE+POOL_TILE_HUD);
		else vram[PoolVramIndex(x_tile,y_tile)]=
			(u8)(POOL_TILE_BASE+POOL_FONT_TILE_BASE+gi);
		x_tile++;
	}
}

void Pool_DrawHudText_P(u8 x_tile, u8 y_tile, const char* text){
	u8 ch;
	while(x_tile<MODE84_VRAM_W && (ch=pgm_read_byte(text++))){
		u8 gi=font_index(ch);
		vram[PoolVramIndex(x_tile++,y_tile)]=(u8)(POOL_TILE_BASE+
			(gi==0xff?POOL_TILE_HUD:POOL_FONT_TILE_BASE+gi));
	}
}
