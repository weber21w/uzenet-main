#ifndef JOUST_VIDEO_MODE24_RLE_H
#define JOUST_VIDEO_MODE24_RLE_H

#include "joust7800_types.h"
#include "joust_uzebox_backend.h"

#define JOUST_VM24_WIDTH_PIXELS JOUST_UZEBOX_SCREEN_WIDTH_PIXELS
#define JOUST_VM24_HEIGHT_PIXELS JOUST_UZEBOX_SCREEN_HEIGHT_PIXELS
#define JOUST_VM24_TILE_COLUMNS JOUST_UZEBOX_TILE_COLUMNS
#define JOUST_VM24_TILE_ROWS JOUST_UZEBOX_TILE_ROWS
#define JOUST_VM24_RLE_BLACK 0u

#if !defined(JOUST_VM24_INTERNAL_RLE_BUFFER_SIZE)
#if defined(__AVR__)
#define JOUST_VM24_INTERNAL_RLE_BUFFER_SIZE 0u
#else
#define JOUST_VM24_INTERNAL_RLE_BUFFER_SIZE 8192u
#endif
#endif

typedef struct JoustVideoMode24RleStats {
	u16 rle_bytes_used;
	u16 rle_buffer_size;
	u16 max_row_bytes;
	u8 sprite_count;
	u8 sprite_overflow_count;
	u8 source_view_sprite_count;
	u8 source_view_overflow_count;
	u8 highest_priority;
	u8 frame_overflow;
	u8 row_overflow_count;
} JoustVideoMode24RleStats;

void JoustVideoMode24Rle_Init(void);
void JoustVideoMode24Rle_SetFrameBuffer(u8 *buffer, u16 buffer_size);
void JoustVideoMode24Rle_ClearFrameBuffer(void);
void JoustVideoMode24Rle_BuildFrame(void);
void JoustVideoMode24Rle_PresentFrame(void);
void JoustVideoMode24Rle_BuildAndPresent(void);

const u8 *JoustVideoMode24Rle_GetRleBuffer(void);
u16 JoustVideoMode24Rle_GetRleBytesUsed(void);
const JoustVideoMode24RleStats *JoustVideoMode24Rle_GetStats(void);
const JoustUzeboxFrame *JoustVideoMode24Rle_GetBackendFrame(void);

#endif
