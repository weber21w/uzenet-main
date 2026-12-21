#include "joust_video_mode24_rle.h"

#include "videoMode24.h"

#include <string.h>

static JoustUzeboxFrame s_backend_frame;
static JoustVideoMode24RleStats s_stats;
static u8 *s_rle_buffer;
static u16 s_rle_buffer_size;
static u16 s_rle_offset;

#if JOUST_VM24_INTERNAL_RLE_BUFFER_SIZE != 0u
static u8 s_internal_rle_buffer[JOUST_VM24_INTERNAL_RLE_BUFFER_SIZE];
#endif

static u8 tile_color(u8 tile)
{
	switch(tile){
	case JOUST_UZEBOX_TILE_PLATFORM:
		return 0x22u;
	case JOUST_UZEBOX_TILE_PLATFORM_DISSOLVE:
		return 0x23u;
	case JOUST_UZEBOX_TILE_BRIDGE:
		return 0x24u;
	case JOUST_UZEBOX_TILE_LAVA:
		return 0x45u;
	case JOUST_UZEBOX_TILE_HUD_TEXT:
		return 0x0Fu;
	case JOUST_UZEBOX_TILE_MESSAGE_TEXT:
		return 0x0Eu;
	case JOUST_UZEBOX_TILE_PLATFORM_SPAWN:
		return 0x26u;
	case JOUST_UZEBOX_TILE_LAVA_BRIDGE_GAP:
		return JOUST_VM24_RLE_BLACK;
	default:
		return JOUST_VM24_RLE_BLACK;
	}
}

static u8 sprite_color(const JoustUzeboxSprite *sprite)
{
	switch(sprite->source_sprite_id){
	case JoustViewSpriteId_Player0Bird:
	case JoustViewSpriteId_Player0Rider:
		return 0x6Cu;
	case JoustViewSpriteId_Player1Bird:
	case JoustViewSpriteId_Player1Rider:
		return 0x8Cu;
	case JoustViewSpriteId_BounderBird:
		return 0x32u;
	case JoustViewSpriteId_HunterBird:
		return 0x36u;
	case JoustViewSpriteId_ShadowLordBird:
		return 0x3Au;
	case JoustViewSpriteId_EnemyRider:
		return 0x3Eu;
	case JoustViewSpriteId_Egg:
	case JoustViewSpriteId_HatchingEgg:
		return 0x0Au;
	case JoustViewSpriteId_EggRider:
		return 0x0Cu;
	case JoustViewSpriteId_Pterry:
		return 0x5Au;
	case JoustViewSpriteId_Troll:
		return 0x58u;
	case JoustViewSpriteId_PlayerExplosion:
	case JoustViewSpriteId_PlatformDissolveParticle:
		return 0x0Fu;
	case JoustViewSpriteId_ScorePopup:
		return 0x0Eu;
	default:
		return 0x0Fu;
	}
}

static bool append_pair(u8 color, u8 len)
{
	if(s_rle_buffer == 0 || (u16)(s_rle_offset + 2u) > s_rle_buffer_size){
		s_stats.frame_overflow = 1u;
		return false;
	}
	s_rle_buffer[s_rle_offset++] = color;
	s_rle_buffer[s_rle_offset++] = len;
	return true;
}

static void clear_row_pixels(u8 *row_pixels, u8 row_index)
{
	u8 tile_y = (u8)(row_index >> 3u);
	u8 col;

	for(col = 0u; col < JOUST_VM24_TILE_COLUMNS; col++){
		u8 color = tile_color(s_backend_frame.vram[tile_y][col]);
		u8 x;
		for(x = 0u; x < 8u; x++){
			row_pixels[(u8)((col << 3u) + x)] = color;
		}
	}
}

static void overlay_sprites_for_row(u8 *row_pixels, u8 row_index)
{
	u8 i;

	for(i = 0u; i < s_backend_frame.sprite_count; i++){
		const JoustUzeboxSprite *sprite = &s_backend_frame.sprites[i];
		u8 local_y = (u8)(row_index - sprite->y);
		u8 color;
		u8 x;

		if(row_index < sprite->y || local_y >= 8u){
			continue;
		}
		color = sprite_color(sprite);
		for(x = 0u; x < 8u; x++){
			u8 px = (u8)(sprite->x + x);
			if(px < JOUST_VM24_WIDTH_PIXELS){
				row_pixels[px] = color;
			}
		}
	}
}

static void encode_row_pixels(const u8 *row_pixels)
{
	u16 row_start = s_rle_offset;
	u8 x = 0u;

	while(x < JOUST_VM24_WIDTH_PIXELS){
		u8 color = row_pixels[x];
		u8 len = 1u;

		while((u8)(x + len) < JOUST_VM24_WIDTH_PIXELS && row_pixels[(u8)(x + len)] == color && len < 254u){
			len++;
		}

		x = (u8)(x + len);
		if(x >= JOUST_VM24_WIDTH_PIXELS){
			len = 255u;
		}
		if(!append_pair(color, len)){
			s_stats.row_overflow_count++;
			return;
		}
	}

	if((u16)(s_rle_offset - row_start) > s_stats.max_row_bytes){
		s_stats.max_row_bytes = (u16)(s_rle_offset - row_start);
	}
}

void JoustVideoMode24Rle_SetFrameBuffer(u8 *buffer, u16 buffer_size)
{
	s_rle_buffer = buffer;
	s_rle_buffer_size = buffer_size;
	s_stats.rle_buffer_size = buffer_size;
}

void JoustVideoMode24Rle_Init(void)
{
	JoustUzebox_ClearFrame(&s_backend_frame);
	memset(&s_stats, 0, sizeof(s_stats));
	s_rle_offset = 0u;

#if JOUST_VM24_INTERNAL_RLE_BUFFER_SIZE != 0u
	JoustVideoMode24Rle_SetFrameBuffer(s_internal_rle_buffer, (u16)sizeof(s_internal_rle_buffer));
#else
	JoustVideoMode24Rle_SetFrameBuffer(0, 0u);
#endif
	JoustVideoMode24Rle_ClearFrameBuffer();
}

void JoustVideoMode24Rle_ClearFrameBuffer(void)
{
	u16 row;

	s_rle_offset = 0u;
	memset(&s_stats, 0, sizeof(s_stats));
	s_stats.rle_buffer_size = s_rle_buffer_size;

	if(s_rle_buffer == 0){
		s_stats.frame_overflow = 1u;
		return;
	}

	for(row = 0u; row < JOUST_VM24_HEIGHT_PIXELS; row++){
		if(!append_pair(JOUST_VM24_RLE_BLACK, 255u)){
			s_stats.row_overflow_count++;
			return;
		}
	}
	s_stats.rle_bytes_used = s_rle_offset;
	s_stats.max_row_bytes = 2u;
}

void JoustVideoMode24Rle_BuildFrame(void)
{
	u8 row_pixels[JOUST_VM24_WIDTH_PIXELS];
	u16 row;

	JoustUzebox_BuildFrame(&s_backend_frame);

	s_rle_offset = 0u;
	memset(&s_stats, 0, sizeof(s_stats));
	s_stats.rle_buffer_size = s_rle_buffer_size;
	s_stats.sprite_count = s_backend_frame.sprite_count;
	s_stats.sprite_overflow_count = s_backend_frame.overflow_count;
	s_stats.source_view_sprite_count = s_backend_frame.view_sprite_count;
	s_stats.source_view_overflow_count = s_backend_frame.view_overflow_count;
	s_stats.highest_priority = s_backend_frame.highest_priority;

	if(s_rle_buffer == 0 || s_rle_buffer_size == 0u){
		s_stats.frame_overflow = 1u;
		return;
	}

	for(row = 0u; row < JOUST_VM24_HEIGHT_PIXELS; row++){
		clear_row_pixels(row_pixels, (u8)row);
		overlay_sprites_for_row(row_pixels, (u8)row);
		encode_row_pixels(row_pixels);
		if(s_stats.frame_overflow != 0u){
			break;
		}
	}
	s_stats.rle_bytes_used = s_rle_offset;
}

void JoustVideoMode24Rle_PresentFrame(void)
{
	if(s_rle_buffer != 0){
		SetVramPointer(s_rle_buffer);
	}
}

void JoustVideoMode24Rle_BuildAndPresent(void)
{
	JoustVideoMode24Rle_BuildFrame();
	JoustVideoMode24Rle_PresentFrame();
}

const u8 *JoustVideoMode24Rle_GetRleBuffer(void)
{
	return s_rle_buffer;
}

u16 JoustVideoMode24Rle_GetRleBytesUsed(void)
{
	return s_stats.rle_bytes_used;
}

const JoustVideoMode24RleStats *JoustVideoMode24Rle_GetStats(void)
{
	return &s_stats;
}

const JoustUzeboxFrame *JoustVideoMode24Rle_GetBackendFrame(void)
{
	return &s_backend_frame;
}
