#define JOUST_RAM_FAST_ACCESS 1
#include "joust7800_flash.h"
#include "joust7800_view.h"
#include "joust7800_consts.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"

#include <string.h>
#include <stddef.h>
#include "../generated/joust_rom_platforms.h"

#define VIEW_SPRITE_TILE_PLAYER_BIRD_BASE 0x20u
#define VIEW_SPRITE_TILE_ENEMY_BIRD_BASE 0x30u
#define VIEW_SPRITE_TILE_RIDER_BASE 0x40u
#define VIEW_SPRITE_TILE_EGG_BASE 0x50u
#define VIEW_SPRITE_TILE_PTERRY_BASE 0x60u
#define VIEW_SPRITE_TILE_TROLL_BASE 0x70u
#define VIEW_SPRITE_TILE_EXPLOSION_BASE 0x80u
#define VIEW_SPRITE_TILE_DISSOLVE_BASE 0x90u
#define VIEW_SPRITE_TILE_SCORE_BASE 0xA0u


u8 JoustView_GetScorePopupVariant(u8 char_data_lo)
{
	switch(char_data_lo){
		case 0xB3u: return 0u;
		case 0xB7u: return 1u;
		case 0xBBu: return 2u;
		case 0xBFu: return 3u;
		case 0xC3u: return 4u;
		case 0xC7u: return 5u;
		default: return 0u;
	}
}

/* Scenery tables point into the original MARIA background objects, never the
 * object flag arrays. Keep their dynamic reads on the ordinary RAM translator. */
#if defined(__AVR__) && JOUST_PACKED_BIRD_FLAGS
extern u8 JoustReadScenery(u16 addr);
static inline u8 read_scenery(u16 addr){return JoustReadScenery(addr);}
#else
static inline u8 read_scenery(u16 addr){return *RP(addr);}
#endif

static u8 screen_x_from_7800(u8 x)
{
	/* MARIA's eight-bit X coordinate clips through $FF to the left edge. */
	return (u8)(x - 0x20u);
}

static u8 screen_y_from_7800(u8 y, u8 offset)
{
	return (y >= offset) ? (u8)(y - offset) : 0u;
}

static u8 view_flags_from_object(u8 obj)
{
	u8 flags = JoustViewSpriteFlag_None;
	if(obj<2u && RP(GameObjectState)[obj]==State_Invincible){
		/* C1 is white even in Player 2's normal three-colour palette. C2
		 * distinguishes that palette from the uniform protected-spawn inks. */
		u8 ink=RP(P5C2_Ram)[obj*3u];
		if(ink==0x0Du)flags|=JoustViewSpriteFlag_PaletteFlash;
		else if(ink==0x1Eu)flags|=JoustViewSpriteFlag_PaletteYellow;
		else if(ink==0xBCu)flags|=JoustViewSpriteFlag_PaletteGreen;
	}
	else if(obj<10u && RP(GameObjectState)[obj]==State_Invincible)flags|=JoustViewSpriteFlag_PaletteFlash;
#if defined(__AVR__) && JOUST_NATIVE_VIDEO
	/* Hardware presentation consumes direction and the local spawn flash. */
	if(JoustObjectFlag(GameObjectDirection,obj) == Direction_Left)flags|=JoustViewSpriteFlag_FlipX;
	return flags;
#else
	u8 state = RP(GameObjectState)[obj];

	if(JoustObjectFlag(GameObjectDirection,obj) == Direction_Left){
		flags |= JoustViewSpriteFlag_FlipX;
	}
	if(R8Array(BirdInvulnerable,obj) != 0u || state == State_Invincible){
		flags |= JoustViewSpriteFlag_Invulnerable;
	}
	if(JoustObjectFlag(GameObjectInAir,obj) != 0u){
		flags |= JoustViewSpriteFlag_Airborne;
	}
	if(state == State_Hit || state == PterryState_DefeatedVisual){
		flags |= JoustViewSpriteFlag_Hit;
	}
	if(state == State_Born1 || state == State_Born2){
		flags |= JoustViewSpriteFlag_Born;
	}
	if(state == State_TrollHasBird){
		flags |= JoustViewSpriteFlag_TrollHeld;
	}
	return flags;
#endif
}

static u8 view_bird_sprite_id(u8 obj)
{
	u8 type;

	if(obj == 0u){
		return JoustViewSpriteId_Player0Bird;
	}
	if(obj == 1u){
		return JoustViewSpriteId_Player1Bird;
	}
	type = RP(ObjectBirdLevelAndType)[obj] & 0x03u;
	if(type == 0u){
		return JoustViewSpriteId_BounderBird;
	}
	if(type == 1u){
		return JoustViewSpriteId_HunterBird;
	}
	return JoustViewSpriteId_ShadowLordBird;
}

static u8 view_rider_sprite_id(u8 obj)
{
	if(obj == 0u){
		return JoustViewSpriteId_Player0Rider;
	}
	if(obj == 1u){
		return JoustViewSpriteId_Player1Rider;
	}
	return JoustViewSpriteId_EnemyRider;
}

static u8 view_bird_tile_id(u8 obj)
{
	if(RP(GameObjectState)[obj]==State_Invincible)return obj<2u?VIEW_SPRITE_TILE_PLAYER_BIRD_BASE+(obj<<3u)+2u:VIEW_SPRITE_TILE_ENEMY_BIRD_BASE+((RP(ObjectBirdLevelAndType)[obj]&3u)<<3u)+2u;
	u8 frame = JoustObjectFlag(GameObjectInAir,obj)
		? (u8)(RP(GameObjectAnimationFrame)[obj] % 3u)
		: (u8)(3u + R8Array(GameObjectFootstepAnimIndex,obj) % 5u);

	if(obj < 2u){
		return (u8)(VIEW_SPRITE_TILE_PLAYER_BIRD_BASE + (obj << 3u) + frame);
	}
	return (u8)(VIEW_SPRITE_TILE_ENEMY_BIRD_BASE + ((RP(ObjectBirdLevelAndType)[obj] & 0x03u) << 3u) + frame);
}

static u8 view_rider_tile_id(u8 obj)
{
	return (u8)(VIEW_SPRITE_TILE_RIDER_BASE + (RP(ObjectBirdLevelAndType)[obj] & 0x07u));
}

static u8 view_egg_tile_id(u8 obj, u8 state)
{
	if(state == EggState_Hatching){
		return (u8)(VIEW_SPRITE_TILE_EGG_BASE + 2u + (RP(ObjectWiggleAnimation)[obj] & 1u));
	}
	return (u8)(VIEW_SPRITE_TILE_EGG_BASE + (RP(ObjectWiggleAnimation)[obj] & 1u));
}

static void put_tile(JoustViewFrame *frame, u8 tx, u8 ty, u8 tile)
{
	if(tx < JOUST_VIEW_TILE_COLUMNS && ty < JOUST_VIEW_TILE_ROWS){
		if(frame->tile_sink != NULL){
			frame->tile_sink(frame->sink_context, tx, ty, tile);
		}
#if !JOUST_NATIVE_VIDEO
		else{
		frame->tiles[ty][tx] = tile;
		}
#endif
	}
}

static void fill_tile_span(JoustViewFrame *frame, u8 tx0, u8 tx1, u8 ty, u8 tile)
{
	if(ty >= JOUST_VIEW_TILE_ROWS){
		return;
	}
	if(tx0 >= JOUST_VIEW_TILE_COLUMNS){
		return;
	}
	if(tx1 >= JOUST_VIEW_TILE_COLUMNS){
		tx1 = (u8)(JOUST_VIEW_TILE_COLUMNS - 1u);
	}
	if(tx0>tx1)return;
	if(frame->span_sink){frame->span_sink(frame->sink_context,tx0,tx1,ty,tile);return;}
	for(u8 tx = tx0; tx <= tx1; tx++){
		put_tile(frame, tx, ty, tile);
		if(tx == tx1){
			break;
		}
	}
}

static u8 view_tile_from_hud_char(u8 value)
{
	/* The ROM alphabet omits F/O/Q and puts K after Z. UI ASCII glyphs
	 * retain their own ordering; translate ROM character codes here. */
	static const u8 alphabet[23] JOUST_FLASH = {0,1,2,3,4,6,7,8,9,11,12,13,15,17,18,19,20,21,22,23,24,25,10};
	if(value>=0x17u && value<=0x2Du)value=0x17u+JOUST_READ_BYTE(alphabet,value-0x17u);
	if(value == 0u || value >= JOUST_VIEW_TILE_GLYPH_COUNT){
		return JoustViewTile_Empty;
	}
	return (u8)(JOUST_VIEW_TILE_GLYPH_BASE + value);
}

static void put_glyph_value(JoustViewFrame *frame, u8 tx, u8 ty, u8 value)
{
	u8 tile = view_tile_from_hud_char(value);
	/* Spaces in overlay text must not erase the already drawn ledges. */
	if(tile != JoustViewTile_Empty)put_tile(frame, tx, ty, tile);
}

static void build_score_hud_tiles(JoustViewFrame *frame)
{
#if defined(__AVR__) && JOUST_NATIVE_VIDEO
    (void)frame; /* Native raster consumes packed original character codes. */
#else
	/* Scores store six BCD digits in tens; the seventh glyph is a fixed zero.
	 * Share one readable black row, with lives next to the selected score. */
	const u8 *buffer=RP(HudDisplayStringBuffer);
	u8 player=(R8(TimerLo)>>7)&(R8(PlayerCount)&1u);
	fill_tile_span(frame,4,15,21,JoustViewTile_Empty);
	put_tile(frame,4,21,JOUST_VIEW_TILE_GLYPH_BASE+0x26u); /* P */
	put_glyph_value(frame,5,21,player+2u);
	for(u8 col=0;col<6;col++){
		u8 value=buffer[player*13+col];
		if(col==5u && !value)value=1u;
		put_glyph_value(frame,6+col,21,value);
	}
	put_tile(frame,12,21,JOUST_VIEW_TILE_GLYPH_BASE+0x22u); /* L */
	u8 lives=RP(P0Lives)[player],x=13;
	if(lives&128u)lives=0;
	if(lives>=100u){put_glyph_value(frame,x++,21,2);lives-=100u;}
	u8 tens=0;
	while(lives>=10u){lives-=10u;tens++;}
	if(tens || x==14u)put_glyph_value(frame,x++,21,tens+1u);
	put_glyph_value(frame,x,21,lives+1u);
#endif
}

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_VIEW_MESSAGES_REFERENCE)
extern void JoustView_MessageGlyphs(JoustViewFrame *);
#define build_message_glyph_tiles JoustView_MessageGlyphs
#else
static void build_message_glyph_tiles(JoustViewFrame *frame)
{
	static const u8 message_rows[4] JOUST_FLASH = {4,7,9,16};
	static const u16 message_buffers[4] JOUST_FLASH = {
		MessageLine0Buffer, MessageLine1Buffer, MessageLine2Buffer, MessageLine3Buffer
	};
	for(u8 line = 0u; line < 4u; line++){
		u8 timer = RP(MessageLine0Timer)[line];
		u8 pending = RP(MessageLine0Enable)[line];
		if(timer != 0xFFu || (pending & 0x80u) == 0u){
			u8 row = JOUST_READ_BYTE(message_rows,line);
			const u8 *buffer=RP(JOUST_READ_WORD(message_buffers,line));
			for(u8 i = 0u; i < 16u; i++){
				put_glyph_value(frame, (u8)(2u + i), row, buffer[i]);
			}
		}
	}
}

#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO)
static void update_summary_for_sprite(JoustViewFrame *frame, u8 index, u8 type, u8 priority)
{
	if(priority > frame->summary.highest_priority){
		frame->summary.highest_priority = priority;
	}
	if(type == JoustViewSprite_ScorePopup){
		frame->summary.hud_sprites++;
		if(frame->summary.first_hud_index == 0xFFu){
			frame->summary.first_hud_index = index;
		}
	}else if(type == JoustViewSprite_PlayerExplosion || type == JoustViewSprite_PlatformDissolveParticle){
		frame->summary.effect_sprites++;
		if(frame->summary.first_effect_index == 0xFFu){
			frame->summary.first_effect_index = index;
		}
	}else{
		frame->summary.actor_sprites++;
		if(frame->summary.first_actor_index == 0xFFu){
			frame->summary.first_actor_index = index;
		}
	}
}

static void add_sprite_ext(JoustViewFrame *frame, u8 type, u8 object_index, u8 sprite_id, u8 tile_id, u8 x, u8 y, u8 w, u8 h, u8 bbox_x, u8 bbox_y, u8 bbox_w, u8 bbox_h, u8 direction, u8 variant, u8 palette, u8 priority, u8 flags)
{
	JoustViewSprite *sprite;
	JoustViewSprite temporary;
	u8 index;

	if(frame->sprite_count >= JOUST_VIEW_MAX_SPRITES){
		frame->summary.overflow_sprites++;
		return;
	}
	index = frame->sprite_count++;
	sprite = &temporary;
#if !JOUST_NATIVE_VIDEO
	if(frame->sprite_sink == NULL){
		sprite = &frame->sprites[index];
	}
#endif
	sprite->type = type;
	sprite->object_index = object_index;
	sprite->sprite_id = sprite_id;
	sprite->tile_id = tile_id;
	sprite->x = x;
	sprite->y = y;
	sprite->w = w;
	sprite->h = h;
	sprite->bbox_x = bbox_x;
	sprite->bbox_y = bbox_y;
	sprite->bbox_w = bbox_w;
	sprite->bbox_h = bbox_h;
	sprite->direction = direction;
	sprite->variant = variant;
	sprite->palette = palette;
	sprite->priority = priority;
	sprite->flags = flags;
	update_summary_for_sprite(frame, index, type, priority);
	if(frame->sprite_sink != NULL){
		frame->sprite_sink(frame->sink_context, sprite);
	}
}

#else
static void add_pixel_sprite(JoustViewFrame *frame,u8 type,u8 object_index,
	u8 sprite_id,u8 tile_id,u8 x,u8 y,u8 w,u8 h,u8 flags)
{
	JoustViewSprite sprite;
	if(frame->sprite_count >= JOUST_VIEW_MAX_SPRITES)return;
	frame->sprite_count++;
	sprite.type=type;sprite.object_index=object_index;sprite.sprite_id=sprite_id;
	sprite.tile_id=tile_id;sprite.x=x;sprite.y=y;sprite.w=w;sprite.h=h;sprite.flags=flags;
	if(frame->sprite_sink)frame->sprite_sink(frame->sink_context,&sprite);
}
/* AVR has no semantic frame cache. Avoid constructing collision boxes,
 * palette metadata and summary statistics that its presenter never reads. */
#define add_sprite_ext(frame,type,obj,id,tile,x,y,w,h,bx,by,bw,bh,dir,variant,palette,priority,flags) \
	add_pixel_sprite(frame,type,obj,id,tile,x,y,w,h,flags)
#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO)
static void build_lava_tiles(JoustViewFrame *frame)
{
	fill_tile_span(frame,0u,19u,23u,JoustViewTile_Lava);
	static const u16 levels[6] JOUST_FLASH = {LeftLavaLevelWave1,RightLavaLevelWave1,
		LeftLavaLevelWave2,RightLavaLevelWave2,LeftLavaLevelWave3,RightLavaLevelWave3};
	for(u8 i=0u;i<6u;i++){
		u16 addr=JOUST_READ_WORD(levels,i);
		u8 high=read_scenery(addr),x=read_scenery(addr+1u);
		/* These bytes are MARIA graphics-high pointers, not world Y values.
		 * $AF..$A8 reveal one through eight rasters in the existing zone. */
		if(high<0xA8u || high>0xAFu || (x>=160u && x<248u))continue;
		u8 left=x>=248u?0u:x;
		u8 right=left+35u;
		if(right>=160u)right=159u;
		fill_tile_span(frame,left>>3u,right>>3u,(u8)(23u-(i>>1u)),
			(u8)(JOUST_VIEW_TILE_LAVA_SURFACE_BASE+0xAFu-high));
	}
}

#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_VIEW_BRIDGE_REFERENCE)
extern void JoustView_BridgePatches(void (*sink)(void *,u8,u8,u8),void *context,const u8 *patterns);
#else
static void JoustView_BridgePatches(void (*sink)(void *,u8,u8,u8),void *context,const u8 *patterns)
{
 for(u8 side=0;side<2;side++){
  u8 step=side?(u8)(0x82u-R8(BridgeRightGfxByte2)):(u8)(R8(BridgeLeftGfxByte2)+3u);
  if(step>30u)step=0;
  for(u8 x=0;x<4;x++){
   u8 k=side?3u-x:x;
   s8 delta=(s8)step-(side?2:3)-k*8;
   if(delta<0)delta=0;
   u8 pattern=k==3u?9u+(u8)delta:delta>8?8u:(u8)delta;
   sink(context,x+(side?16u:0u),20u,JOUST_READ_BYTE(patterns,side*14u+pattern));
  }
 }
}
#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_VIEW_BACKGROUND_REFERENCE)
extern void JoustView_BackgroundPatches(void (*)(void *,u8,u8,u8),void *,const u8 *const *);
void JoustView_VisitBackgroundPatches(void (*sink)(void *,u8,u8,u8),void *context)
{
 static const u8 *const tables[3] JOUST_FLASH={JoustRomBridgePatterns,JoustRomSpawnPositions,JoustRomSpawnCells};
 JoustView_BackgroundPatches(sink,context,tables);
}
#else
void JoustView_VisitBackgroundPatches(void (*sink)(void *,u8,u8,u8),void *context)
{
 JoustView_BridgePatches(sink,context,JoustRomBridgePatterns);
 for(u8 pad=0;pad<4;pad++){
  static const u8 present_bits[4] JOUST_FLASH={0,0x10,0x08,0x04};
  if(pad && !(R8(PlatformPresentBitmask)&JOUST_READ_BYTE(present_bits,pad)))continue;
  u16 addr=((u16)JOUST_READ_BYTE(SpawnPlatformDLObjectHiLUT,pad)<<8)|JOUST_READ_BYTE(SpawnPlatformDLObjectLoLUT,pad);
  u8 pw=read_scenery(addr+1u),color;
  if(pw==0x9Cu)color=2;
  else if(pw==0x7Cu && read_scenery(addr)==0xB6u)color=0;
  else if(pw==0x7Cu)color=1;
  else continue;
  for(u8 x=0;x<3;x++)sink(context,JOUST_READ_BYTE(JoustRomSpawnPositions,pad*2)+x,
   JOUST_READ_BYTE(JoustRomSpawnPositions,pad*2+1),JOUST_READ_BYTE(JoustRomSpawnCells,pad*9+color*3+x));
 }
#if defined(__AVR__) && JOUST_NATIVE_VIDEO
 /* MARIA draws lava behind the opaque base. Keep full cells outside it;
  * only its two mixed boundary cells need a composited background tile. */
 static const u16 lava_levels[2] __attribute__((section(".joust_bg_tail")))={LeftLavaLevelWave2,LeftLavaLevelWave3};
 for(u8 i=0;i<2;i++){
  u16 addr=JOUST_READ_WORD(lava_levels,i);
  u8 high=read_scenery(addr),x=read_scenery(addr+1u);
  if(high<0xA8u || high>0xAFu || (x>=160u && x<248u))continue;
  u8 row=22u-i,height=0xAFu-high;
  for(u8 col=0;col<6;col++)sink(context,col<3?col:col+14,row,JOUST_VIEW_TILE_LAVA_SURFACE_BASE+height);
  sink(context,3u,row,0xE0u+height);
  sink(context,16u,row,0xE0u+height);
 }
#endif
}

#endif

static void patch_tile(void *context,u8 x,u8 y,u8 tile){put_tile(context,x,y,tile);}

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_VIEW_SHAKE_REFERENCE)
void JoustView_VisitShakeSpans(void (*sink)(void *,u8,u8,u8,s8),void *context)
{
 static const u16 coords[4] JOUST_FLASH={Platform0XCoordinate,Platform4XCoordinate,Platform5XCoordinate,Platform6XCoordinate};
 static const u8 original[4] JOUST_FLASH={0x37,0x2e,0,0x88};
 static const u8 spans[4][3] JOUST_FLASH={{6,11,14},{5,11,6},{0,2,5},{17,19,5}};
 static const u8 slots[4] JOUST_FLASH={16,14,15,15};
 static const u8 first[4] JOUST_FLASH={0x3e,0x1c,0x2d,0x2d};
 for(u8 i=0;i<4;i++){
  u8 es=RP(ESRoutineIndex)[JOUST_READ_BYTE(slots,i)]&127;
  u8 begin=JOUST_READ_BYTE(first,i);
  s8 shift=(s8)(read_scenery(JOUST_READ_WORD(coords,i))-JOUST_READ_BYTE(original,i));
  if(es>=begin && es<begin+8u && (shift==1 || shift==-1))sink(context,
   JOUST_READ_BYTE(spans[i],0),JOUST_READ_BYTE(spans[i],1),JOUST_READ_BYTE(spans[i],2),shift);
 }
}

#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO
const u8 *const JoustView_StaticTables[3] JOUST_FLASH __attribute__((used,externally_visible))={&JoustRomPlatforms[0][0],JoustRomPlatformCells,JoustRomBottomCells};
#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_VIEW_STATIC_REFERENCE)
typedef char JoustStaticTileLayout[(JOUST_VIEW_TILE_COLUMNS==20 && JOUST_VIEW_TILE_ROWS==24 &&
 offsetof(JoustViewFrame,tile_sink)==0 && offsetof(JoustViewFrame,sink_context)==4)?1:-1];
extern void JoustView_StaticTiles(JoustViewFrame *,const u8 *const *);
static void build_static_tiles(JoustViewFrame *frame)
{
 JoustView_StaticTiles(frame,JoustView_StaticTables);
}
#else
static void build_static_tiles(JoustViewFrame *frame)
{
	u8 present = R8(PlatformPresentBitmask);

	for(u8 platform = 0u; platform < 7u; platform++){
		u8 shake=0u;
		if(platform==4u){u8 es=RP(ESRoutineIndex)[14]&0x7Fu;shake=es>=0x1Cu && es<=0x23u;}
		else if(platform>=5u){u8 es=RP(ESRoutineIndex)[15]&0x7Fu;shake=es>=0x2Du && es<=0x34u;}
		else if(platform==0u){u8 es=RP(ESRoutineIndex)[16]&0x7Fu;shake=es>=0x3Eu && es<=0x45u;}

		/* Collision tables run bottom-to-top; bit 0 selects table entry 6. */
		if((present & (u8)(0x40u >> platform)) == 0u && !shake){
			continue;
		}
		u8 x0=JOUST_READ_BYTE(JoustRomPlatforms[platform],0),y0=JOUST_READ_BYTE(JoustRomPlatforms[platform],1);
		u8 cols=JOUST_READ_BYTE(JoustRomPlatforms[platform],2),rows=JOUST_READ_BYTE(JoustRomPlatforms[platform],3);
		u8 cell=JOUST_READ_BYTE(JoustRomPlatforms[platform],4);
		for(u8 y=0;y<rows;y++)for(u8 x=0;x<cols;x++){
			u8 tile=JOUST_READ_BYTE(JoustRomPlatformCells,cell++);
			if(tile)put_tile(frame,x0+x,y0+y,tile);
		}
	}

	for(u8 y=20u;y<23u;y++)for(u8 x=0;x<20u;x++)put_tile(frame,x,y,JOUST_READ_BYTE(JoustRomBottomCells,(y-20u)*20u+x));
	JoustView_VisitBackgroundPatches(patch_tile,frame);
	/* Bridge retreat must not clear the higher lava occupying the same row. */
#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO)
	build_lava_tiles(frame);
#endif
	build_score_hud_tiles(frame);
	build_message_glyph_tiles(frame);
}

#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_VIEW_BIRDS_REFERENCE)
typedef char JoustBirdViewLayout[(sizeof(JoustViewFrame)==13 &&
 offsetof(JoustViewFrame,sprite_sink)==2 && offsetof(JoustViewFrame,sink_context)==4 &&
 offsetof(JoustViewFrame,sprite_room)==6 && offsetof(JoustViewFrame,actor_rotation)==10 &&
 offsetof(JoustViewFrame,players_first)==11 && offsetof(JoustViewFrame,sprite_count)==12 &&
 sizeof(JoustViewSprite)==9 && JOUST_VIEW_MAX_SPRITES==64)?1:-1];
extern void JoustView_BirdRange(JoustViewFrame *,u8,u8);
#define build_bird_range JoustView_BirdRange
#else
static void build_bird_range(JoustViewFrame *frame,u8 begin,u8 end)
{
	for(u8 iteration = begin; iteration < end; iteration++){
		if(frame->sprite_room && begin>=2u && !frame->sprite_room(frame->sink_context))return;
		u8 y = (u8)(9u - iteration);
		if(frame->players_first != 0u){
			u8 rotation=frame->sprite_room ? frame->actor_rotation : frame->actor_rotation;
			y = iteration < 2u ? iteration : (u8)(2u + ((iteration - 2u + rotation) & 7u));
		}
		if(frame->sprite_room && y>=2u && ((JoustObjectFlag(GameObjectAlive,y)==0u)!=(frame->players_first==2u)))continue;
		u8 state = RP(GameObjectState)[y];
		if(state != State_Dead && state != State_Born1 && state != State_Born2){
			u8 flags = view_flags_from_object(y);
			add_sprite_ext(frame,
				JoustViewSprite_Bird,
				y,
				view_bird_sprite_id(y),
				view_bird_tile_id(y),
				screen_x_from_7800(RP(GameObjectXCoordHi)[y]),
				screen_y_from_7800(RP(GameObjectYCoordHi)[y], 0x10u),
				16u,
				16u,
				2u,
				3u,
				12u,
				10u,
				JoustObjectFlag(GameObjectDirection,y),
				RP(GameObjectAnimationFrame)[y],
				RP(BirdObjectPaletteAndWidth)[y],
				JoustViewPriority_Actor,
				flags);
			if(state==State_Invincible && !frame->sprite_room){
				add_sprite_ext(frame,JoustViewSprite_SpawnFeet,y,JoustViewSpriteId_SpawnFeet,
					(u8)(0xC0u+(y<2u?y:2u)),screen_x_from_7800((u8)(RP(GameObjectXCoordHi)[y]+(JoustObjectFlag(GameObjectDirection,y)==Direction_Right))),
					screen_y_from_7800(RP(GameObjectYCoordHi)[y],5u),8u,8u,
					0u,0u,8u,8u,JoustObjectFlag(GameObjectDirection,y),0u,0u,JoustViewPriority_Actor,flags);
			}
			if(JoustObjectFlag(GameObjectAlive,y) != 0u){
				add_sprite_ext(frame,
					JoustViewSprite_Rider,
					y,
					view_rider_sprite_id(y),
					view_rider_tile_id(y),
					screen_x_from_7800((u8)(RP(GameObjectXCoordHi)[y] + JoustObjectFlag(GameObjectDirection,y))),
					screen_y_from_7800(RP(GameObjectYCoordHi)[y], 0x0Fu),
					8u,
					8u,
					1u,
					0u,
					6u,
					8u,
					JoustObjectFlag(GameObjectDirection,y),
					RP(ObjectBirdLevelAndType)[y],
					RP(RiderObjectPaletteAndWidth)[y],
					JoustViewPriority_Rider,
					flags);
			}
		}
	}
}
#endif

static void build_bird_sprites(JoustViewFrame *frame)
{
	build_bird_range(frame,0u,10u);
}

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_VIEW_ACTORS_REFERENCE)
extern void JoustView_Pterries(JoustViewFrame *);
#define build_pterry_sprites JoustView_Pterries
#else
static void build_pterry_sprites(JoustViewFrame *frame)
{
	for(u8 iteration=0u;iteration<3u;iteration++){
		u8 y=(u8)(2u-iteration);
		if(frame->sprite_room)y=(u8)((iteration+frame->actor_rotation)%3u);
		if(frame->sprite_room && !frame->sprite_room(frame->sink_context))return;
		u8 obj = (u8)(0x0Au + y);
		if(RP(GameObjectState)[obj] != State_Dead){
			/* The ROM's directional frames are not exact mirror images. */
			u8 flags = view_flags_from_object(obj) & (u8)~JoustViewSpriteFlag_FlipX;
			add_sprite_ext(frame,
				JoustViewSprite_Pterry,
				obj,
				JoustViewSpriteId_Pterry,
				(u8)(VIEW_SPRITE_TILE_PTERRY_BASE + (RP(GameObjectAnimationFrame)[obj] % 6u) + (JoustObjectFlag(GameObjectDirection,obj)==Direction_Left?6u:0u)),
				screen_x_from_7800(RP(GameObjectXCoordHi)[obj]),
				screen_y_from_7800(RP(GameObjectYCoordHi)[obj], 0x10u),
				16u,
				16u,
				4u,
				3u,
				16u,
				10u,
				JoustObjectFlag(GameObjectDirection,obj),
				RP(GameObjectAnimationFrame)[obj],
				RP(ObjectBirdLevelAndType)[obj],
				JoustViewPriority_ActorBack,
				flags);
		}
	}
}
#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_VIEW_ACTORS_REFERENCE)
extern void JoustView_EggRiders(JoustViewFrame *);
#define build_egg_and_rider_sprites JoustView_EggRiders
#else
static void build_egg_and_rider_sprites(JoustViewFrame *frame)
{
	for(u8 iteration=0u;iteration<12u;iteration++){
		u8 y=(u8)(11u-iteration);
		if(frame->sprite_room)y=(u8)((iteration+frame->actor_rotation)%12u);
		if(frame->sprite_room && !frame->sprite_room(frame->sink_context))return;
		u8 state = RP(EggStateBase)[y];
		u8 obj = (u8)(0x0Du + y);
		if(state == EggState_None){
			/* no object */
		}else if(state == EggState_RiderOnShell || state == EggState_StandingRider){
			/* PrepareRiderSpriteForRenderList inserts these directly into an
			 * eight-line MARIA zone; it does not retain AddSprite's Y offset. */
			if(state==EggState_RiderOnShell){
				add_sprite_ext(frame,JoustViewSprite_Egg,obj,JoustViewSpriteId_EggShell,0xD0u,
					screen_x_from_7800((u8)(RP(EggX)[y]-1u)),(u8)((RP(EggY)[y]-12u)&0xF8u),
					8u,8u,0u,0u,8u,8u,Direction_Right,0u,0u,JoustViewPriority_ActorBack,JoustViewSpriteFlag_None);
			}

			add_sprite_ext(frame,
				JoustViewSprite_Rider,
				obj,
				JoustViewSpriteId_EggRider,
				(u8)(VIEW_SPRITE_TILE_RIDER_BASE + 0x08u + (RP(EggLevelAndType)[y] & 0x07u)),
				screen_x_from_7800(RP(EggX)[y]),
				(u8)((RP(EggY)[y]-12u)&0xF8u),
				8u,
				8u,
				1u,
				0u,
				6u,
				8u,
				Direction_Right,
				RP(EggLevelAndType)[y],
				0x5Eu,
				JoustViewPriority_Rider,
				JoustViewSpriteFlag_None);
		}else{
			u8 id = (state == EggState_Hatching) ? JoustViewSpriteId_HatchingEgg : JoustViewSpriteId_Egg;
			add_sprite_ext(frame,
				JoustViewSprite_Egg,
				obj,
				id,
				view_egg_tile_id(obj, state),
				screen_x_from_7800(RP(EggX)[y]),
				screen_y_from_7800(RP(EggY)[y], 0x0Fu),
				8u,
				8u,
				1u,
				1u,
				6u,
				6u,
				Direction_Right,
				RP(ObjectWiggleAnimation)[obj],
				0x9Fu,
				JoustViewPriority_ActorBack,
				JoustViewSpriteFlag_None);
		}
	}
}
#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_VIEW_EFFECTS_REFERENCE)
extern void JoustView_Flames(JoustViewFrame *);
#define build_flame_sprites JoustView_Flames
#else
static void build_flame_sprites(JoustViewFrame *frame)
{
	if(R8(BridgeBurningWidth)<0x1Eu || !R8(ESRoutineIndex+7u))return;
	for(u8 side=0u;side<2u;side++){
		if(frame->sprite_room && !frame->sprite_room(frame->sink_context))return;
		u8 low=side?R8(RightTopFlameGfxLo):R8(LeftTopFlameGfxLo);
		u8 x=side?R8(RightTopFlameGfxLo+3u):R8(LeftTopFlameGfxLo+3u);
		if(low<0x20u || low>0x3Au || (x>=160u && x<249u))continue;
		add_sprite_ext(frame,JoustViewSprite_Flame,side,JoustViewSpriteId_Flame,
			(u8)(JOUST_VIEW_SPRITE_FLAME_BASE+((low-0x20u)>>1u)),x,160u,8u,16u,
			0u,0u,8u,16u,Direction_Right,low,0x3Eu,JoustViewPriority_Effect,JoustViewSpriteFlag_None);
	}
}
#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_VIEW_EFFECTS_REFERENCE)
extern void JoustView_Effects(JoustViewFrame *);
#define build_effect_sprites JoustView_Effects
#else
static __attribute__((noinline,noclone)) void build_effect_sprites(JoustViewFrame *frame)
{
	if(!frame->sprite_room)build_flame_sprites(frame);
	for(u8 sparkle=0u;sparkle<3u;sparkle++){
		if(frame->sprite_room && !frame->sprite_room(frame->sink_context))return;
		u16 addr=sparkle==0u?0x1FB2u:sparkle==1u?0x1FC9u:0x1FCDu;
		u8 low=read_scenery(addr),x=read_scenery(addr+3u);
		if(x>=160u || low<0xBEu || low>0xC3u)continue;
		add_sprite_ext(frame,JoustViewSprite_LavaSparkle,sparkle,JoustViewSpriteId_LavaSparkle,
			(u8)(0xD1u+low-0xBEu),x,sparkle?176u:168u,8u,8u,0u,0u,8u,8u,
			Direction_Right,low,0u,JoustViewPriority_Effect,JoustViewSpriteFlag_None);
	}

	if(frame->sprite_room && !frame->sprite_room(frame->sink_context))return;
	for(u8 y = 1u; y != 0xFFu; y--){
		if(frame->sprite_room && !frame->sprite_room(frame->sink_context))return;
		if(RP(P0DeathState)[y] != 0u){
			add_sprite_ext(frame,
				JoustViewSprite_PlayerExplosion,
				y,
				JoustViewSpriteId_PlayerExplosion,
				(u8)(VIEW_SPRITE_TILE_EXPLOSION_BASE + ((RP(P0DeathState)[y]-1u) & 3u)),
				screen_x_from_7800(RP(PlayerExplosionXCoord)[y]),
				screen_y_from_7800(RP(PlayerExplosionYCoord)[y], 0x10u),
				8u,
				8u,
				0u,
				0u,
				8u,
				8u,
				Direction_Right,
				RP(P0DeathState)[y],
				0x7Eu,
				JoustViewPriority_Effect,
				JoustViewSpriteFlag_None);
		}
		if(y == 0u){
			break;
		}
	}

	for(u8 y = 5u; y != 0xFFu; y--){
		if(frame->sprite_room && !frame->sprite_room(frame->sink_context))return;
		u8 flag = RP(PlatformDissolveAnimationFlag0)[y];
		if(flag != 0u){
			add_sprite_ext(frame,
				JoustViewSprite_PlatformDissolveParticle,
				y,
				JoustViewSpriteId_PlatformDissolveParticle,
				(u8)(VIEW_SPRITE_TILE_DISSOLVE_BASE + ((flag-1u)&1u)),
				RP(PlatformDissolveAnimationXCoord0)[y],
				screen_y_from_7800(RP(PlatformDissolveAnimationYCoord0)[y], 0x10u),
				16u,
				8u,
				0u,
				0u,
				16u,
				8u,
				Direction_Right,
				flag,
				0x1Cu,
				JoustViewPriority_Effect,
				JoustViewSpriteFlag_None);
		}
		if(y == 0u){
			break;
		}
	}

	if(frame->sprite_room && !frame->sprite_room(frame->sink_context))return;
	if(R8(TrollState) != 0u){
		add_sprite_ext(frame,
			JoustViewSprite_Troll,
			0u,
			JoustViewSpriteId_Troll,
			(u8)(VIEW_SPRITE_TILE_TROLL_BASE + ((R8(TrollGfxOffset)>>1u)&3u)),
			screen_x_from_7800(R8(TrollXCoord)),
			screen_y_from_7800(R8(TrollYCoord), (u8)(0x10u+(R8(TrollTargetIndex)==1u?2u:0u))),
			16u,
			16u,
			2u,
			2u,
			12u,
			14u,
			Direction_Right,
			R8(TrollGfxOffset),
			0x1Eu,
			JoustViewPriority_ActorBack,
			JoustViewSpriteFlag_None);
	}

	for(u8 y = 0u; y < 0x0Cu; y++){
		if(frame->sprite_room && !frame->sprite_room(frame->sink_context))return;
		if(RP(ScorePopup_ActiveTimerBase)[y] != 0u){
			add_sprite_ext(frame,
				JoustViewSprite_ScorePopup,
				y,
				JoustViewSpriteId_ScorePopup,
				(u8)(VIEW_SPRITE_TILE_SCORE_BASE + JoustView_GetScorePopupVariant(RP(ScorePopup_CharDataLoBase)[y])),
				RP(ScorePopup_XCoordBase)[y],
				(u8)(RP(ScorePopup_ZoneIndexBase)[y] << 3u),
				16u,
				8u,
				0u,
				0u,
				16u,
				8u,
				Direction_Right,
				RP(ScorePopup_CharDataLoBase)[y],
				0x60u,
				JoustViewPriority_Hud,
				JoustViewSpriteFlag_None);
		}
	}
}
#endif

void JoustView_ClearFrame(JoustViewFrame *frame)
{
	if(frame == NULL){
		return;
	}
	memset(frame, 0, sizeof(*frame));
#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO)
	frame->mode_width_pixels = JOUST_VIEW_WIDTH_PIXELS;
	frame->tile_columns = JOUST_VIEW_TILE_COLUMNS;
	frame->tile_rows = JOUST_VIEW_TILE_ROWS;
	frame->summary.first_actor_index = 0xFFu;
	frame->summary.first_effect_index = 0xFFu;
	frame->summary.first_hud_index = 0xFFu;
#endif
}

void JoustView_BuildMode3LikeFrame(JoustViewFrame *frame)
{
	if(frame == NULL){
		return;
	}
	JoustView_ClearFrame(frame);
	build_static_tiles(frame);
	build_bird_sprites(frame);
	build_pterry_sprites(frame);
	build_egg_and_rider_sprites(frame);
	build_effect_sprites(frame);
}

void JoustView_VisitFrame(void (*tile_sink)(void *, u8, u8, u8),
	void (*sprite_sink)(void *, const JoustViewSprite *), void *context)
{
	JoustViewFrame frame;
	JoustView_ClearFrame(&frame);
	frame.tile_sink = tile_sink;
	frame.sprite_sink = sprite_sink;
	frame.sink_context = context;
	for(u8 y = 0u; y < JOUST_VIEW_TILE_ROWS; y++){
		for(u8 x = 0u; x < JOUST_VIEW_TILE_COLUMNS; x++){
			put_tile(&frame, x, y, JoustViewTile_Empty);
		}
	}
	build_static_tiles(&frame);
	build_bird_sprites(&frame);
	build_pterry_sprites(&frame);
	build_egg_and_rider_sprites(&frame);
	build_effect_sprites(&frame);
}

static void visit_ordered(void (*tile_sink)(void *, u8, u8, u8),
	void (*sprite_sink)(void *, const JoustViewSprite *), void *context, u8 rotation, bool clear_tiles,
	bool (*sprite_room)(void *))
{
	JoustViewFrame frame;
	JoustView_ClearFrame(&frame);
	frame.tile_sink = tile_sink;
	frame.sprite_sink = sprite_sink;
	frame.sink_context = context;
	frame.players_first = 1u;
	frame.actor_rotation = rotation;
	frame.sprite_room = sprite_room;
	for(u8 y = 0u; clear_tiles && y < JOUST_VIEW_TILE_ROWS; y++){
		for(u8 x = 0u; x < JOUST_VIEW_TILE_COLUMNS; x++){
			put_tile(&frame, x, y, JoustViewTile_Empty);
		}
	}
	if(tile_sink)build_static_tiles(&frame);
	if(sprite_room){
		/* Admission order protects occupied birds from decorative effects. */
		build_bird_range(&frame,0u,2u);
		build_bird_range(&frame,2u,10u);
		if(rotation&1u){build_pterry_sprites(&frame);build_egg_and_rider_sprites(&frame);}
		else{build_egg_and_rider_sprites(&frame);build_pterry_sprites(&frame);}
		/* Reuse the existing ordering byte for the riderless pass. */
		frame.players_first=2u;
		build_bird_range(&frame,2u,10u);
		frame.players_first=1u;
		build_effect_sprites(&frame);
		build_flame_sprites(&frame);
	}else{
		build_bird_sprites(&frame);build_pterry_sprites(&frame);
		build_egg_and_rider_sprites(&frame);build_effect_sprites(&frame);
	}
}

void JoustView_VisitFrameOrdered(void (*tile_sink)(void *, u8, u8, u8),
	void (*sprite_sink)(void *, const JoustViewSprite *), void *context, u8 rotation)
{
	visit_ordered(tile_sink, sprite_sink, context, rotation, true, NULL);
}

void JoustView_VisitPreparedFrameOrdered(void (*tile_sink)(void *, u8, u8, u8),
	void (*sprite_sink)(void *, const JoustViewSprite *), void *context, u8 rotation,
	bool (*sprite_room)(void *))
{
	visit_ordered(tile_sink, sprite_sink, context, rotation, false, sprite_room);
}

void JoustView_VisitSpriteCommands(void (*sprite_sink)(void *, const JoustViewSprite *),
	void *context, u8 rotation, bool (*sprite_room)(void *))
{
	visit_ordered(NULL, sprite_sink, context, rotation, false, sprite_room);
}

#if defined(__AVR__) && JOUST_NATIVE_VIDEO && defined(JOUST_C_VIEW_SCENE_REFERENCE)
/* Both native passes supply a room callback, including replay's always-true
 * callback. Keep that contract visible when assembly supplies the arguments,
 * so the compiler can discard the unused generic traversal branch. */
void JoustView_VisitNativeCommands(void (*sprite_sink)(void *, const JoustViewSprite *),
    void *context, u8 rotation, bool (*sprite_room)(void *)) __attribute__((nonnull(4)));
void JoustView_VisitNativeCommands(void (*sprite_sink)(void *, const JoustViewSprite *),
    void *context, u8 rotation, bool (*sprite_room)(void *))
{
    visit_ordered(NULL,sprite_sink,context,rotation,false,sprite_room);
}
#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_VIEW_BACKGROUND_FRAME_REFERENCE)
void JoustView_VisitBackground(void (*tile_sink)(void *, u8, u8, u8), void *context)
{
	JoustViewFrame frame;
	JoustView_ClearFrame(&frame);
	frame.tile_sink = tile_sink;
	frame.sink_context = context;
	build_static_tiles(&frame);
}

void JoustView_VisitBackgroundSpans(void (*tile_sink)(void *, u8, u8, u8),
	void (*span_sink)(void *, u8, u8, u8, u8), void *context)
{
	JoustViewFrame frame;
	JoustView_ClearFrame(&frame);
	frame.tile_sink=tile_sink;frame.span_sink=span_sink;frame.sink_context=context;
	build_static_tiles(&frame);
}


#endif
