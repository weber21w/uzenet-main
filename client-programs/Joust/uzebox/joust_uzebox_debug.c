#include "joust_uzebox_debug.h"
#include "joust_uzebox_assets.h"

#if defined(__AVR__)
#include <avr/pgmspace.h>
#ifndef JOUST_UZEBOX_ASSET_PROGMEM
#define JOUST_UZEBOX_ASSET_PROGMEM PROGMEM
#endif
#define JOUST_DEBUG_READ_ASSET_BYTE(ptr) pgm_read_byte(ptr)
#else
#define JOUST_DEBUG_READ_ASSET_BYTE(ptr) (*(const unsigned char *)(ptr))
#endif

#include "joust_uzebox_asset_banks.h"

#include <string.h>

static char glyph_tile_to_char(u8 glyph)
{
	if(glyph >= 0x01u && glyph <= 0x0Au){
		return (char)('0' + (glyph - 0x01u));
	}
	if(glyph >= 0x0Cu && glyph <= 0x15u){
		return (char)('0' + (glyph - 0x0Cu));
	}
	if(glyph == 0x0Bu || glyph == 0x16u){
		return '*';
	}
	if(glyph >= 0x17u && glyph <= 0x30u){
		return (char)('A' + (glyph - 0x17u));
	}
	return '?';
}

static char tile_to_char(u8 tile)
{
	if(tile >= JOUST_UZEBOX_TILE_GLYPH_BASE && tile < (u8)(JOUST_UZEBOX_TILE_GLYPH_BASE + JOUST_UZEBOX_TILE_GLYPH_COUNT)){
		return glyph_tile_to_char((u8)(tile - JOUST_UZEBOX_TILE_GLYPH_BASE));
	}
	switch(tile){
		case JOUST_UZEBOX_TILE_EMPTY: return '.';
		case JOUST_UZEBOX_TILE_PLATFORM: return '=';
		case JOUST_UZEBOX_TILE_PLATFORM_DISSOLVE: return '-';
		case JOUST_UZEBOX_TILE_BRIDGE: return '#';
		case JOUST_UZEBOX_TILE_LAVA: return '~';
		case JOUST_UZEBOX_TILE_HUD_TEXT: return 'h';
		case JOUST_UZEBOX_TILE_MESSAGE_TEXT: return 'm';
		case JOUST_UZEBOX_TILE_PLATFORM_SPAWN: return '+';
		case JOUST_UZEBOX_TILE_LAVA_BRIDGE_GAP: return ' ';
		default: return '?';
	}
}

static char sprite_to_char(u8 sprite_id)
{
	switch(sprite_id){
		case JoustViewSpriteId_Player0Bird: return '0';
		case JoustViewSpriteId_Player1Bird: return '1';
		case JoustViewSpriteId_Player0Rider: return 'p';
		case JoustViewSpriteId_Player1Rider: return 'q';
		case JoustViewSpriteId_BounderBird: return 'b';
		case JoustViewSpriteId_HunterBird: return 'h';
		case JoustViewSpriteId_ShadowLordBird: return 's';
		case JoustViewSpriteId_EnemyRider: return 'r';
		case JoustViewSpriteId_Egg: return 'e';
		case JoustViewSpriteId_HatchingEgg: return 'w';
		case JoustViewSpriteId_EggRider: return 'R';
		case JoustViewSpriteId_Pterry: return 'P';
		case JoustViewSpriteId_Troll: return 'T';
		case JoustViewSpriteId_PlayerExplosion: return '*';
		case JoustViewSpriteId_PlatformDissolveParticle: return ':';
		case JoustViewSpriteId_ScorePopup: return '$';
		default: return '@';
	}
}

static void debug_palette_rgb(u8 logical_color, u8 out_rgb[3])
{
	u8 packed;
	u8 r;
	u8 g;
	u8 b;

	if(logical_color >= JOUST_UZEBOX_GENERATED_MODE13_COLOR_COUNT){
		logical_color = 0u;
	}
	packed = JOUST_DEBUG_READ_ASSET_BYTE(&JoustUzeboxMode13Palette[logical_color]);
	r = (u8)((packed >> 5u) & 7u);
	g = (u8)((packed >> 2u) & 7u);
	b = (u8)(packed & 3u);
	out_rgb[0] = (u8)((r * 255u + 3u) / 7u);
	out_rgb[1] = (u8)((g * 255u + 3u) / 7u);
	out_rgb[2] = (u8)((b * 255u + 1u) / 3u);
}

static const unsigned char *debug_generated_bank_data(u8 tile_bank)
{
	switch(tile_bank){
	case JOUST_UZEBOX_ASSET_BANK_BG:
		return JoustUzeboxTileBankBg;
	case JOUST_UZEBOX_ASSET_BANK_ACTORS:
		return JoustUzeboxTileBankActors;
	case JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS:
		return JoustUzeboxTileBankRidersEggs;
	case JOUST_UZEBOX_ASSET_BANK_LARGE_EFFECTS:
		return JoustUzeboxTileBankLargeEffects;
	case JOUST_UZEBOX_ASSET_BANK_HUD:
		return JoustUzeboxTileBankHud;
	default:
		return 0;
	}
}

static u16 debug_generated_tile_count(u8 tile_bank)
{
	switch(tile_bank){
	case JOUST_UZEBOX_ASSET_BANK_BG:
		return JOUST_UZEBOX_GENERATED_BANK_BG_TILE_COUNT;
	case JOUST_UZEBOX_ASSET_BANK_ACTORS:
		return JOUST_UZEBOX_GENERATED_BANK_ACTORS_TILE_COUNT;
	case JOUST_UZEBOX_ASSET_BANK_RIDERS_EGGS:
		return JOUST_UZEBOX_GENERATED_BANK_RIDERS_EGGS_TILE_COUNT;
	case JOUST_UZEBOX_ASSET_BANK_LARGE_EFFECTS:
		return JOUST_UZEBOX_GENERATED_BANK_LARGE_EFFECTS_TILE_COUNT;
	case JOUST_UZEBOX_ASSET_BANK_HUD:
		return JOUST_UZEBOX_GENERATED_BANK_HUD_TILE_COUNT;
	default:
		return 0u;
	}
}

static u8 debug_read_tile_packed_byte(u8 tile_bank, u8 tile, u8 row, u8 byte_col)
{
	const unsigned char *bank = debug_generated_bank_data(tile_bank);
	u16 tile_count = debug_generated_tile_count(tile_bank);
	u16 offset;

	if(bank == 0 || tile >= tile_count || row >= JOUST_UZEBOX_TILE_SIZE || byte_col >= 4u){
		return 0u;
	}
	offset = (u16)(((u16)tile * JOUST_UZEBOX_GENERATED_BYTES_PER_TILE) + ((u16)row << 2u) + byte_col);
	return JOUST_DEBUG_READ_ASSET_BYTE(&bank[offset]);
}

static u8 debug_read_tile_pixel(u8 tile_bank, u8 tile, u8 x, u8 y)
{
	u8 packed;

	if(x >= JOUST_UZEBOX_TILE_SIZE || y >= JOUST_UZEBOX_TILE_SIZE){
		return 0u;
	}
	packed = debug_read_tile_packed_byte(tile_bank, tile, y, (u8)(x >> 1u));
	if(tile_bank == JOUST_UZEBOX_ASSET_BANK_BG){
		packed = JOUST_DEBUG_READ_ASSET_BYTE(&JoustUzeboxMode13ExtendedToStandard[packed]);
	}
	if((x & 1u) == 0u){
		packed = (u8)(packed & 0x0Fu);
	}else{
		packed = (u8)(packed >> 4u);
	}
	if(tile_bank != JOUST_UZEBOX_ASSET_BANK_BG && packed == JOUST_UZEBOX_GENERATED_MODE13_SPRITE_TRANSPARENT){
		return 0u;
	}
	return packed;
}

static u8 debug_read_sprite_pixel(const JoustUzeboxSprite *sprite, u8 x, u8 y)
{
	if(sprite == 0 || x >= JOUST_UZEBOX_TILE_SIZE || y >= JOUST_UZEBOX_TILE_SIZE){
		return 0u;
	}
	if((sprite->flags & JOUST_UZEBOX_FLAG_FLIP_X) != 0u){
		x = (u8)(7u - x);
	}
	return debug_read_tile_pixel(sprite->tile_bank, sprite->tile, x, y);
}

static void put_rgb(u8 *rgb, u16 x, u16 y, const u8 color[3])
{
	size_t offset;

	if(x >= JOUST_UZEBOX_SCREEN_WIDTH_PIXELS || y >= JOUST_UZEBOX_SCREEN_HEIGHT_PIXELS){
		return;
	}
	offset = (((size_t)y * JOUST_UZEBOX_SCREEN_WIDTH_PIXELS) + x) * 3u;
	rgb[offset + 0u] = color[0];
	rgb[offset + 1u] = color[1];
	rgb[offset + 2u] = color[2];
}

void JoustUzebox_DebugDumpAscii(const JoustUzeboxFrame *frame, FILE *out)
{
	char cells[JOUST_UZEBOX_TILE_ROWS][JOUST_UZEBOX_TILE_COLUMNS];
	u8 row;
	u8 col;
	u8 i;

	if(frame == NULL || out == NULL){
		return;
	}
	for(row = 0u; row < JOUST_UZEBOX_TILE_ROWS; row++){
		for(col = 0u; col < JOUST_UZEBOX_TILE_COLUMNS; col++){
			cells[row][col] = tile_to_char(frame->vram[row][col]);
		}
	}
	for(i = 0u; i < frame->sprite_count; i++){
		u8 sx = (u8)(frame->sprites[i].x >> 3u);
		u8 sy = (u8)(frame->sprites[i].y >> 3u);
		if(sx < JOUST_UZEBOX_TILE_COLUMNS && sy < JOUST_UZEBOX_TILE_ROWS){
			cells[sy][sx] = sprite_to_char(frame->sprites[i].source_sprite_id);
		}
	}
	fprintf(out, "Joust Uzebox debug frame: sprites=%u overflow=%u view=%u highest_priority=%u\n",
		(unsigned)frame->sprite_count,
		(unsigned)frame->overflow_count,
		(unsigned)frame->view_sprite_count,
		(unsigned)frame->highest_priority);
	for(row = 0u; row < JOUST_UZEBOX_TILE_ROWS; row++){
		for(col = 0u; col < JOUST_UZEBOX_TILE_COLUMNS; col++){
			fputc(cells[row][col], out);
		}
		fputc('\n', out);
	}
}

void JoustUzebox_DebugRenderRgb(const JoustUzeboxFrame *frame, u8 *rgb, size_t rgb_size)
{
	u8 row;
	u8 col;
	u8 i;

	if(frame == NULL || rgb == NULL || rgb_size < JOUST_UZEBOX_DEBUG_RGB_SIZE){
		return;
	}
	memset(rgb, 0, rgb_size);
	for(row = 0u; row < JOUST_UZEBOX_TILE_ROWS; row++){
		for(col = 0u; col < JOUST_UZEBOX_TILE_COLUMNS; col++){
			u8 tile = frame->vram[row][col];
			u8 py;
			u8 px;
			for(py = 0u; py < JOUST_UZEBOX_TILE_SIZE; py++){
				for(px = 0u; px < JOUST_UZEBOX_TILE_SIZE; px++){
					u8 ci = debug_read_tile_pixel(JOUST_UZEBOX_ASSET_BANK_BG, tile, px, py);
					u8 color[3];
					debug_palette_rgb(ci, color);
					put_rgb(rgb, (u16)((col << 3u) + px), (u16)((row << 3u) + py), color);
				}
			}
		}
	}
	for(i = 0u; i < frame->sprite_count; i++){
		u8 py;
		u8 px;
		for(py = 0u; py < JOUST_UZEBOX_TILE_SIZE; py++){
			for(px = 0u; px < JOUST_UZEBOX_TILE_SIZE; px++){
				u8 ci = debug_read_sprite_pixel(&frame->sprites[i], px, py);
				if(ci != 0u){
					u8 color[3];
					debug_palette_rgb(ci, color);
					put_rgb(rgb, (u16)(frame->sprites[i].x + px), (u16)(frame->sprites[i].y + py), color);
				}
			}
		}
	}
}

int JoustUzebox_DebugWriteAscii(const JoustUzeboxFrame *frame, const char *path)
{
	FILE *out;

	if(frame == NULL || path == NULL){
		return -1;
	}
	out = fopen(path, "w");
	if(out == NULL){
		return -1;
	}
	JoustUzebox_DebugDumpAscii(frame, out);
	if(fclose(out) != 0){
		return -1;
	}
	return 0;
}

int JoustUzebox_DebugWritePpm(const JoustUzeboxFrame *frame, const char *path)
{
	u8 rgb[JOUST_UZEBOX_DEBUG_RGB_SIZE];
	FILE *out;

	if(frame == NULL || path == NULL){
		return -1;
	}
	JoustUzebox_DebugRenderRgb(frame, rgb, sizeof(rgb));
	out = fopen(path, "wb");
	if(out == NULL){
		return -1;
	}
	fprintf(out, "P6\n%u %u\n255\n", (unsigned)JOUST_UZEBOX_SCREEN_WIDTH_PIXELS, (unsigned)JOUST_UZEBOX_SCREEN_HEIGHT_PIXELS);
	if(fwrite(rgb, 1u, sizeof(rgb), out) != sizeof(rgb)){
		(void)fclose(out);
		return -1;
	}
	if(fclose(out) != 0){
		return -1;
	}
	return 0;
}
