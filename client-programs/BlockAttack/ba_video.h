#ifndef BA_VIDEO_H
#define BA_VIDEO_H

#include <uzebox.h>
#include "ba_game.h"

#define BA_FIELD_COUNT 2u

#define BA_START_OVERLAY_NONE 0u
#define BA_START_OVERLAY_PRESS_START 1u
#define BA_START_OVERLAY_3 2u
#define BA_START_OVERLAY_2 3u
#define BA_START_OVERLAY_1 4u
#define BA_START_OVERLAY_GO 5u

#define BA_TITLE_STATUS_NONE 0u
#define BA_TITLE_STATUS_WAIT 1u
#define BA_TITLE_STATUS_NET_OFF 2u
#define BA_TITLE_STATUS_NET_ERROR 3u

#ifndef BA_EXPERIMENTAL_SPLIT_SCROLL
#define BA_EXPERIMENTAL_SPLIT_SCROLL 0
#endif
#ifndef BA_STOCK_MODE3
#define BA_STOCK_MODE3 0
#endif

#define BA_VIDEO_SHADOW_INVALID 0xffu

/*
 * Gameplay logic remains 6x13 logical cells per player. The visible 12 logical
 * rows are expanded directly into vram[] as 12x24 tile regions. Only the extra
 * scrolling-in logical row is stored separately as two 12-tile guard rows per
 * player. This saves 576 bytes versus full fields[2][12*26].
 */
#define BA_FIELD_LOGICAL_ROWS (BA_VISIBLE_ROWS + 1u)
#define BA_FIELD_LOGICAL_SIZE (BA_PLAY_COLS * BA_FIELD_LOGICAL_ROWS)
/* Shadow cache follows BA_Game column-major order so both source cells and
 * visual keys are contiguous in the normal full-field rebuild. */
#define BA_VIDEO_SHADOW_INDEX(x, logical_y) \
	((u8)(((u8)(x) * BA_FIELD_LOGICAL_ROWS) + (u8)(logical_y)))
#ifndef BA_FIELD_TILE_COLS
#define BA_FIELD_TILE_COLS (BA_PLAY_COLS * 2u)
#endif
#define BA_FIELD_VISIBLE_TILE_ROWS (BA_VISIBLE_ROWS * 2u)
#define BA_FIELD_GUARD_TILE_ROWS 2u
#define BA_FIELD_GUARD_SIZE (BA_FIELD_TILE_COLS * BA_FIELD_GUARD_TILE_ROWS)

#define BA_FIELD_P1 0u
#define BA_FIELD_P2 1u

/*
 * Custom video mode control.
 *
 * field_start is the scanline where the gameplay fields begin. 0..254 means
 * gameplay field scanout is enabled for BA_FIELD_VISIBLE_SCANLINES lines.
 * 255 means no field scanout; every visible scanline uses normal vram[].
 */
#define BA_FIELD_START_NORMAL 255u
#define BA_FIELD_DEFAULT_START 16u
#define BA_FIELD_VISIBLE_SCANLINES (BA_VISIBLE_ROWS * 16u)

/* Tile-space field positions used by C and by the custom mode. */
#define BA_FIELD_P1_TILE_X 1u
#define BA_FIELD_P2_TILE_X 17u
#define BA_FIELD_TILE_Y (BA_FIELD_DEFAULT_START / 8u)
#define BA_FIELD_TILE_W BA_FIELD_TILE_COLS
#define BA_FIELD_TILE_H BA_FIELD_VISIBLE_TILE_ROWS

/* One background-only tile at each horizontal edge protects gameplay from
 * NTSC overscan.  The two 12-tile wells are preserved by shrinking the center
 * status strip from six tiles to four. */
#define BA_FIELD_CENTER_GAP_X 13u
#define BA_FIELD_CENTER_GAP_W 4u

/* Pixel-space copies for scanline code. */
#define BA_FIELD_P1_LEFT_PX (BA_FIELD_P1_TILE_X * 8u)
#define BA_FIELD_P2_LEFT_PX (BA_FIELD_P2_TILE_X * 8u)
#define BA_FIELD_WIDTH_PX (BA_FIELD_TILE_COLS * 8u)

typedef struct {
	/* 255 = normal vram[] screen. Otherwise top scanline of the 2 fields. */
	u8 field_start;

	/* Cached end scanline: field_start + 192 for 12 visible 16px rows. */
	u8 field_end;

	/* Independent vertical fine scroll per gameplay field, normally 0..15 px. */
	u8 scroll[BA_FIELD_COUNT];

	/* Prepared per frame: first source tile row and fine pixel row. */
	u8 start_row[BA_FIELD_COUNT];
	u8 fine_y[BA_FIELD_COUNT];
	u8 visible_rows_left[BA_FIELD_COUNT];
	u8 *start_addr[BA_FIELD_COUNT];
	u8 *guard_start_addr[BA_FIELD_COUNT];

	/* Only the scrolling-in bottom logical row, expanded as 12x2 tile rows. */
	u8 guard[BA_FIELD_COUNT][BA_FIELD_GUARD_SIZE];

	/* One byte per logical cell caches its rendered visual key. */
	u8 shadow[BA_FIELD_COUNT][BA_FIELD_LOGICAL_SIZE];
} BA_VideoState;

extern BA_VideoState ba_video;

/*
 * Hot globals mirrored for the timed assembly rasterizer.  The rasterizer can
 * avoid struct-offset math and only load these simple symbols.  C code keeps
 * them synchronized through BA_VideoPrepareFrame().
 */
extern u8 ba_vm_field_start;
extern u8 ba_vm_field_end;
extern u8 ba_vm_lines_until_field;
extern u8 ba_vm_field_lines_left;
extern u8 ba_vm_fine_y[BA_FIELD_COUNT];
extern u8 ba_vm_p1_start_lo;
extern u8 ba_vm_p1_start_hi;
extern u8 ba_vm_p2_start_lo;
extern u8 ba_vm_p2_start_hi;
extern u8 ba_vm_p1_guard_lo;
extern u8 ba_vm_p1_guard_hi;
extern u8 ba_vm_p2_guard_lo;
extern u8 ba_vm_p2_guard_hi;
extern u8 ba_vm_p1_visible_rows_left;
extern u8 ba_vm_p2_visible_rows_left;

void BA_VideoInit(void);
void BA_VideoUseNormalVram(u8 enabled);
void BA_VideoSetFieldStart(u8 scanline);
void BA_VideoSetScroll(u8 field, u8 scroll_px);
void BA_VideoSetScrollFromPixels(u8 field, u8 pixels);
void BA_VideoApplyGarbageShake(u8 field, u8 shake_frames, u32 tick);
void BA_VideoPrepareFrame(void);
void BA_VideoSetGameplayBackground(u8 theme);
void BA_VideoRebuildFieldRow(u8 field, const BA_Game *g, u8 logical_y);
void BA_VideoUpdatePanelAnimation(const BA_Versus *vs);
void BA_VideoRebuildFields(const BA_Versus *vs);
u8 BA_VideoGetFieldTile(u8 field, u8 x, u8 y);
void BA_VideoSetScreenTile(u8 tx, u8 ty, u8 tile);
#define BA_VIDEO_DRAW_KEY_INVALID 0xffffu
u16 BA_VideoParticleDrawKeyQ4(s16 x_q4, s16 y_q4, s16 vy_q4);
u16 BA_VideoSetParticleTileQ4(s16 x_q4, s16 y_q4, s16 vy_q4, u8 tile);
void BA_VideoRestoreParticleTile(const BA_Versus *vs, u16 draw_key);
void BA_VideoInvalidateParticleDrawKey(u16 draw_key);
void BA_VideoInvalidateScreenTile(u8 tx, u8 ty);
void BA_VideoInvalidateAllFields(void);
void BA_VideoDrawGameplayStatic(void);
void BA_VideoDrawTopStatus(const BA_Versus *vs);
void BA_VideoDrawCenterStatus(const BA_Versus *vs);
void BA_VideoDrawStartOverlay(const BA_Versus *vs, u8 overlay);
void BA_VideoDrawResultFillRow(const BA_Versus *vs, u8 row_from_bottom);
void BA_VideoDrawResultBanner(const BA_Versus *vs, u8 visible);
void BA_VideoDrawResultPrompt(u8 visible, u8 retry_level);
void BA_VideoDrawPauseMenu(u8 visible, u8 selected);
void BA_VideoClearPauseMenu(void);
void BA_VideoEnterTitle(void);
void BA_VideoDrawTitleMenu(u8 selected, u8 ai_level, u8 status);
void BA_VideoDrawNetStatus(u8 player, u8 waiting);
void BA_VideoBeginGameplay(void);

#if BA_ROOM
#include "ba_async.h"
void BA_VideoSetNetwork(const BA_Async *play);
#endif

#endif
