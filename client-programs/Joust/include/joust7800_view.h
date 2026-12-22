#ifndef JOUST7800_VIEW_H
#define JOUST7800_VIEW_H

#include "joust7800_config.h"
#include "joust7800_types.h"

typedef enum JoustViewTileId {
	JoustViewTile_Empty = 0,
	JoustViewTile_Platform = 1,
	JoustViewTile_PlatformDissolving = 2,
	JoustViewTile_Bridge = 3,
	JoustViewTile_Lava = 4,
	JoustViewTile_HudText = 5,
	JoustViewTile_MessageText = 6,
	JoustViewTile_PlatformSpawn = 7,
	JoustViewTile_LavaBridgeGap = 8
} JoustViewTileId;

#define JOUST_VIEW_TILE_ROM_BASE 23u
#define JOUST_UZEBOX_TILE_ROM_BASE 96u
#define JOUST_VIEW_TILE_GLYPH_BASE 0xA0u
#define JOUST_VIEW_TILE_LAVA_SURFACE_BASE 9u /* Eight visible heights, 1..8. */
#define JOUST_VIEW_TILE_LAVA_ANIM_BASE 17u /* Four sparkle phases. */
#define JOUST_VIEW_TILE_SHAKE_BASE 21u
#define JOUST_VIEW_SPRITE_FLAME_BASE 0xB0u
#define JOUST_VIEW_TILE_GLYPH_COUNT 0x40u
void JoustView_VisitShakeSpans(void (*sink)(void *,u8,u8,u8,s8),void *context);

#define JOUST_VIEW_SCORE_POPUP_VARIANT_COUNT 6u

void JoustView_VisitBackgroundPatches(void (*sink)(void *,u8,u8,u8),void *context);

typedef enum JoustViewSpriteType {
	JoustViewSprite_Bird = 0,
	JoustViewSprite_Rider = 1,
	JoustViewSprite_Egg = 2,
	JoustViewSprite_Pterry = 3,
	JoustViewSprite_Troll = 4,
	JoustViewSprite_PlayerExplosion = 5,
	JoustViewSprite_PlatformDissolveParticle = 6,
	JoustViewSprite_ScorePopup = 7,
	JoustViewSprite_Flame = 8,
	JoustViewSprite_SpawnFeet = 9,
	JoustViewSprite_LavaSparkle = 10
} JoustViewSpriteType;

typedef enum JoustViewSpriteId {
	JoustViewSpriteId_None = 0x00,
	JoustViewSpriteId_Player0Bird = 0x10,
	JoustViewSpriteId_Player1Bird = 0x11,
	JoustViewSpriteId_Player0Rider = 0x12,
	JoustViewSpriteId_Player1Rider = 0x13,
	JoustViewSpriteId_BounderBird = 0x20,
	JoustViewSpriteId_HunterBird = 0x21,
	JoustViewSpriteId_ShadowLordBird = 0x22,
	JoustViewSpriteId_EnemyRider = 0x23,
	JoustViewSpriteId_Egg = 0x30,
	JoustViewSpriteId_HatchingEgg = 0x31,
	JoustViewSpriteId_EggRider = 0x32,
	JoustViewSpriteId_Pterry = 0x40,
	JoustViewSpriteId_Troll = 0x50,
	JoustViewSpriteId_PlayerExplosion = 0x60,
	JoustViewSpriteId_PlatformDissolveParticle = 0x70,
	JoustViewSpriteId_ScorePopup = 0x80,
	JoustViewSpriteId_Flame = 0x90,
	JoustViewSpriteId_SpawnFeet = 0x91,
	JoustViewSpriteId_LavaSparkle = 0x92,
	JoustViewSpriteId_EggShell = 0x93
} JoustViewSpriteId;

typedef enum JoustViewPriority {
	JoustViewPriority_Background = 0,
	JoustViewPriority_Platform = 1,
	JoustViewPriority_Lava = 2,
	JoustViewPriority_ActorBack = 3,
	JoustViewPriority_Actor = 4,
	JoustViewPriority_Rider = 5,
	JoustViewPriority_Effect = 6,
	JoustViewPriority_Hud = 7
} JoustViewPriority;

typedef enum JoustViewSpriteFlags {
	JoustViewSpriteFlag_None = 0x00,
	JoustViewSpriteFlag_FlipX = 0x01,
	JoustViewSpriteFlag_Invulnerable = 0x02,
	JoustViewSpriteFlag_Airborne = 0x04,
	JoustViewSpriteFlag_Hit = 0x08,
	JoustViewSpriteFlag_Born = 0x10,
	JoustViewSpriteFlag_TrollHeld = 0x20,
	JoustViewSpriteFlag_PaletteFlash = 0x40,
	JoustViewSpriteFlag_PaletteYellow = 0x80,
	JoustViewSpriteFlag_PaletteGreen = 0xC0,
	JoustViewSpriteFlag_PaletteTintMask = 0xC0
} JoustViewSpriteFlags;

typedef struct JoustViewSprite {
	u8 type;
	u8 object_index;
	u8 sprite_id;
	u8 tile_id;
	u8 x;
	u8 y;
	u8 w;
	u8 h;
#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO)
	u8 bbox_x;
	u8 bbox_y;
	u8 bbox_w;
	u8 bbox_h;
	u8 direction;
	u8 variant;
	u8 palette;
	u8 priority;
#endif
	u8 flags;
} JoustViewSprite;

typedef struct JoustViewFrameSummary {
	u8 actor_sprites;
	u8 effect_sprites;
	u8 hud_sprites;
	u8 overflow_sprites;
	u8 highest_priority;
	u8 first_actor_index;
	u8 first_effect_index;
	u8 first_hud_index;
} JoustViewFrameSummary;

typedef struct JoustViewFrame {
#if !JOUST_NATIVE_VIDEO
	u8 tiles[JOUST_VIEW_TILE_ROWS][JOUST_VIEW_TILE_COLUMNS];
	JoustViewSprite sprites[JOUST_VIEW_MAX_SPRITES];
#endif
	void (*tile_sink)(void *context, u8 x, u8 y, u8 tile);
	void (*sprite_sink)(void *context, const JoustViewSprite *sprite);
	void *sink_context;
	bool (*sprite_room)(void *context);
	void (*span_sink)(void *context, u8 x0, u8 x1, u8 y, u8 tile);
	u8 actor_rotation;
	u8 players_first;
	u8 sprite_count;
#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO)
	u8 mode_width_pixels;
	u8 tile_columns;
	u8 tile_rows;
	JoustViewFrameSummary summary;
#endif
} JoustViewFrame;

u8 JoustView_GetScorePopupVariant(u8 char_data_lo);
void JoustView_ClearFrame(JoustViewFrame *frame);
void JoustView_BuildMode3LikeFrame(JoustViewFrame *frame);
/* Visit directly into the hardware tilemap/sprite list without frame copies. */
void JoustView_VisitFrame(void (*tile_sink)(void *, u8, u8, u8),
	void (*sprite_sink)(void *, const JoustViewSprite *), void *context);
void JoustView_VisitFrameOrdered(void (*tile_sink)(void *, u8, u8, u8),
	void (*sprite_sink)(void *, const JoustViewSprite *), void *context, u8 rotation);
/* Caller has already cleared the destination tilemap. */
void JoustView_VisitPreparedFrameOrdered(void (*tile_sink)(void *, u8, u8, u8),
	void (*sprite_sink)(void *, const JoustViewSprite *), void *context, u8 rotation,
	bool (*sprite_room)(void *));
/* Native two-field pipeline: commands do not modify the displayed image. */
void JoustView_VisitSpriteCommands(void (*sprite_sink)(void *, const JoustViewSprite *),
	void *context, u8 rotation, bool (*sprite_room)(void *));
void JoustView_VisitBackground(void (*tile_sink)(void *, u8, u8, u8), void *context);
void JoustView_VisitBackgroundSpans(void (*tile_sink)(void *, u8, u8, u8),
	void (*span_sink)(void *, u8, u8, u8, u8), void *context);

#endif
