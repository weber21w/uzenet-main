#ifndef JOUST_UZEBOX_BACKEND_H
#define JOUST_UZEBOX_BACKEND_H

#include "joust7800_view.h"

#define JOUST_UZEBOX_SCREEN_WIDTH_PIXELS 160u
#define JOUST_UZEBOX_SCREEN_HEIGHT_PIXELS 192u
#define JOUST_UZEBOX_TILE_SIZE 8u
#define JOUST_UZEBOX_TILE_COLUMNS 20u
#define JOUST_UZEBOX_TILE_ROWS 24u
#define JOUST_UZEBOX_MAX_SPRITES 96u

#define JOUST_UZEBOX_FLAG_FLIP_X 0x01u
#define JOUST_UZEBOX_FLAG_INVULNERABLE 0x02u
#define JOUST_UZEBOX_FLAG_AIRBORNE 0x04u
#define JOUST_UZEBOX_FLAG_HIT 0x08u
#define JOUST_UZEBOX_FLAG_BORN 0x10u
#define JOUST_UZEBOX_FLAG_TROLL_HELD 0x20u
#define JOUST_UZEBOX_FLAG_SECONDARY_CELL 0x40u

#define JOUST_UZEBOX_TILE_EMPTY 0x00u
#define JOUST_UZEBOX_TILE_PLATFORM 0x01u
#define JOUST_UZEBOX_TILE_PLATFORM_DISSOLVE 0x02u
#define JOUST_UZEBOX_TILE_BRIDGE 0x03u
#define JOUST_UZEBOX_TILE_LAVA 0x04u
#define JOUST_UZEBOX_TILE_HUD_TEXT 0x05u
#define JOUST_UZEBOX_TILE_MESSAGE_TEXT 0x06u
#define JOUST_UZEBOX_TILE_PLATFORM_SPAWN 0x07u
#define JOUST_UZEBOX_TILE_LAVA_BRIDGE_GAP 0x08u
#define JOUST_UZEBOX_TILE_SPRITE_BASE 0x20u
#define JOUST_UZEBOX_TILE_GLYPH_BASE 0x20u
#define JOUST_UZEBOX_TILE_GLYPH_COUNT 0x40u

typedef struct JoustUzeboxSprite {
	u8 x;
	u8 y;
	u8 tile;
	u8 tile_bank;
	u8 flags;
	u8 priority;
	u8 source_sprite_id;
	u8 source_object_index;
} JoustUzeboxSprite;

typedef struct JoustUzeboxFrame {
	u8 vram[JOUST_UZEBOX_TILE_ROWS][JOUST_UZEBOX_TILE_COLUMNS];
	JoustUzeboxSprite sprites[JOUST_UZEBOX_MAX_SPRITES];
	u8 sprite_count;
	u8 overflow_count;
	u8 highest_priority;
	u8 view_sprite_count;
	u8 view_overflow_count;
} JoustUzeboxFrame;

void JoustUzebox_ClearFrame(JoustUzeboxFrame *frame);
void JoustUzebox_BuildFrameFromView(const JoustViewFrame *view, JoustUzeboxFrame *out);
void JoustUzebox_BuildFrame(JoustUzeboxFrame *out);
u8 JoustUzebox_MapViewTile(u8 view_tile);
u8 JoustUzebox_MapViewSpriteTile(u8 view_tile);
u8 JoustUzebox_MapViewSpriteTileBank(u8 view_tile);

#endif
