#ifndef PREVIEWSTREAM_H
#define PREVIEWSTREAM_H

#include <uzebox.h>
#include "bundle.h"

#define PREVIEW_W 14
#define PREVIEW_H 14
/* Conservative max distinct stage-name glyphs for the generic pack rule. */
#define PREVIEW_UI_TILES 10
#define PREVIEW_COUNT 29
#define PREVIEW_SPI_SLOT_SIZE 2560UL
/* PASS369: follow the bundle layout.  This was a literal 0x2000 (the old
   16-sector MUSIC slot); with the 72-sector MIDI music slot the previews,
   stage names and TROPHY/title assets moved to 0x9000+, and the literal made
   map select read MUSIC.DAT bytes instead (blank previews, wrong child ROM). */
#define PREVIEW_SPI_BASE ((u32)MB_BUNDLE_PREVIEW_SPI_BASE)
#define PREVIEW_STAGE_META_BYTES 16UL
#define PREVIEW_STAGE_META_OFFSET (PREVIEW_SPI_SLOT_SIZE-PREVIEW_STAGE_META_BYTES)

/* Battle Setup and the GUI font share a six-sector common-cache slot after
   TROPHY.DAT. The first 660 bytes are the fixed 30x22 setup VRAM image; the
   next 2048 bytes are the 32 font glyphs already expanded to Mode-3 8bpp RAM
   tiles. Dynamic option values/cursors are overlaid by SetupMenu(). */
#define SETUP_TEMPLATE_BYTES ((u16)VRAM_TILES_H*(u16)VRAM_TILES_V)
#define SETUP_TEMPLATE_SPI_BASE MB_BUNDLE_SETUP_SPI_BASE
#define FONT_SPI_BASE MB_BUNDLE_FONT_SPI_BASE
#define FONT_GLYPHS MB_BUNDLE_FONT_GLYPHS
#define FONT_TILE_BYTES MB_BUNDLE_FONT_TILE_BYTES

/* Result/title assets share the former TROPHY.DAT slot. Victory uses one
   white 16x16 head template, recolored into four 2x2 RAM-tile portraits, plus
   the authored 16x24 small trophy (six RAM tiles). During the trophy entrance
   the remaining 14 Mode-3 RAM tiles are temporary compositor scratch. Only
   after the motion finishes are those scratch slots reused for the flashing
   WINNER or DRAW glyphs. This phase reuse keeps RAM_TILES_COUNT at 36. */
#define TROPHY_SPI_BASE (PREVIEW_SPI_BASE+(PREVIEW_COUNT*PREVIEW_SPI_SLOT_SIZE))
#define TROPHY_TILE_BYTES 512U
#define RESULT_HEAD_TEMPLATE_BYTES 256U
#define RESULT_HEAD_SPI_BASE (TROPHY_SPI_BASE+TROPHY_TILE_BYTES)
#define RESULT_PLAYER_COUNT 4U
#define RESULT_HEAD_TILES_PER_PLAYER 4U
#define RESULT_HEAD_RAM_TILES (RESULT_PLAYER_COUNT*RESULT_HEAD_TILES_PER_PLAYER)
#define RESULT_HEAD_RAM_FIRST 0U
#define RESULT_TROPHY_RAM_TILES 6U
#define RESULT_TROPHY_RAM_FIRST (RESULT_HEAD_RAM_FIRST+RESULT_HEAD_RAM_TILES)
#define RESULT_LABEL_RAM_FIRST (RESULT_TROPHY_RAM_FIRST+RESULT_TROPHY_RAM_TILES)
#define RESULT_LABEL_RAM_TILES 5U
/* Match victory reuses the same phase-local scratch area for the wider
   MATCH WIN label. With fireworks removed, only eight generated glyph tiles
   are needed and the remainder stays available to the trophy compositor. */
#define RESULT_MATCH_LABEL_RAM_TILES 8U
#define RESULT_ANIM_RAM_FIRST RESULT_LABEL_RAM_FIRST
#define RESULT_ANIM_RAM_TILES (RAM_TILES_COUNT-RESULT_ANIM_RAM_FIRST)

/* TROPHY.DAT is also the compact title-asset container.  Keeping the logo
   external avoids spending ~1.7K of application flash on direct-color pixels. */
#define TITLE_FONT_RAM_TILES 9U
#define TITLE_LOGO_W 9U
#define TITLE_LOGO_H 3U
#define TITLE_LOGO_TILES (TITLE_LOGO_W*TITLE_LOGO_H)
#define TITLE_LOGO_BYTES ((u16)TITLE_LOGO_TILES*64U)
#define TITLE_LOGO_SPI_BASE (RESULT_HEAD_SPI_BASE+RESULT_HEAD_TEMPLATE_BYTES)
#define TITLE_LOGO_RAM_FIRST TITLE_FONT_RAM_TILES
#define RESULT_DATA_SIZE (TROPHY_TILE_BYTES+RESULT_HEAD_TEMPLATE_BYTES+TITLE_LOGO_BYTES)

u8 PreviewStreamInit(void);
void SetupPrepareVram(void);
u8 PreviewLoad(u8 index,u8 x,u8 y);
u8 PreviewDrawText(u8 x,u8 y,const char *text,u8 textBase,u8 nextTile);
char *PreviewStageName(void);
u8 ResultPrepareRam(void);
void ResultPrepareLabels(u8 draw);
void ResultPrepareMatchCelebration(void);
#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT) && !defined(MEGABOMBER_ADPCM)
u8 TitlePrepareRam(void);
void TitleDrawLogo(u8 x,u8 y);
void TitleDrawText(u8 x,u8 y,const char *text);
#endif

#endif
