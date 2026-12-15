#ifndef RCPROAM_SPIVRAM_MODE_H
#define RCPROAM_SPIVRAM_MODE_H

#include <stdint.h>
#ifndef JNB_AUDIO
#define JNB_AUDIO 0
#endif

/* Video Mode 18 build-time tuning knobs. These are intentionally mode-named,
 * not game-named, so other games can use the same implementation. */
#ifndef M18_AUDIO_PLAYBACK
#define M18_AUDIO_PLAYBACK 0
#endif

#ifndef M18_RAM_TILES
#define M18_RAM_TILES 36
#endif
#ifndef M18_MAX_SPRITES
#define M18_MAX_SPRITES 16
#endif
#ifndef M18_MAX_SPRITE_WIDTH
#define M18_MAX_SPRITE_WIDTH 64
#endif
#ifndef M18_MAX_SPRITE_HEIGHT
#define M18_MAX_SPRITE_HEIGHT 64
#endif
#ifndef M18_DIRECT_ROW_STREAM
#define M18_DIRECT_ROW_STREAM 1
#endif
#ifndef M18_KEEP_RAM_TILES_LIST
#define M18_KEEP_RAM_TILES_LIST 0
#endif
#ifndef M18_SPRITE_MASKS
#define M18_SPRITE_MASKS 1
#endif
#ifndef M18_MASK16_ROW_CACHE
#define M18_MASK16_ROW_CACHE 0
#endif
#ifndef M18_SPRITE_FLIPS
#define M18_SPRITE_FLIPS 0
#endif
#ifndef M18_SPRITE_MATERIALS
#define M18_SPRITE_MATERIALS 0
#endif
#define M18_SPRITE_FLIP_X 0x01u
#define M18_SPRITE_FLIP_Y 0x02u
#ifndef M18_DISPLAY_LIST
#define M18_DISPLAY_LIST 0
#endif
#ifndef M18_DISPLAY_LIST_PGM
#define M18_DISPLAY_LIST_PGM 0
#endif
#ifndef M18_SPARSE_COLUMN_LIST
#define M18_SPARSE_COLUMN_LIST 0
#endif
#ifndef M18_SPRITE_VIEW_MASKS
#define M18_SPRITE_VIEW_MASKS 0
#endif

#ifndef M18_ROW_VRAM16
#define M18_ROW_VRAM16 0
#endif
/* Optional game-supplied background source for sprite restoration.  When
 * enabled the game must implement m18_fetch_bg_rows(): copy rows
 * [py0, py0+count) of map cell (tx,ty) into dst (8 bytes per row, dst already
 * points at row py0 of the RAM tile). */
/* Pass 22: direct per-row compositor for sprites up to 16 pixels wide. */
#ifndef M18_FAST_ROW_COMPOSITE
#define M18_FAST_ROW_COMPOSITE 0
#endif
#ifndef M18_SPRITE_PALETTE_PGM
#define M18_SPRITE_PALETTE_PGM 0
#endif
/* Pass 22 particles: tiny (<=8x16) masked sprites positioned in MAP pixel
 * coordinates and sharing descriptor templates kept in flash.  They cost a
 * few bytes each in SRAM instead of a full M18Sprite, and are composited only
 * in raster runs they touch. */
#ifndef M18_PARTICLES
#define M18_PARTICLES 0
#endif
#ifndef M18_MAX_PARTICLES
#define M18_MAX_PARTICLES 5
#endif
#ifndef M18_FLASH_BG_FETCH
#define M18_FLASH_BG_FETCH 0
#endif
#ifndef M18_EXACT_RAW_SPI_BASE
#define M18_EXACT_RAW_SPI_BASE 0x6000UL
#endif

#ifndef M18_LOADING_RASTER
#define M18_LOADING_RASTER 0
#endif
#ifndef M18_LOADING_LINES
#define M18_LOADING_LINES 8
#endif
#ifndef M18_MAX_SPLITS
#define M18_MAX_SPLITS 4
#endif

#if !M18_DIRECT_ROW_STREAM && !M18_KEEP_RAM_TILES_LIST
#error M18_DIRECT_ROW_STREAM=0 requires M18_KEEP_RAM_TILES_LIST=1
#endif
#if M18_DISPLAY_LIST && !M18_DIRECT_ROW_STREAM
#error M18_DISPLAY_LIST=1 currently requires M18_DIRECT_ROW_STREAM=1
#endif
#if M18_SPRITE_VIEW_MASKS && !M18_DISPLAY_LIST
#error M18_SPRITE_VIEW_MASKS=1 requires M18_DISPLAY_LIST=1
#endif
#if M18_RAM_TILES < 1
#error M18_RAM_TILES must be at least 1
#endif
#if M18_MAX_SPRITES < 1 || M18_MAX_SPRITES > 255
#error M18_MAX_SPRITES must be 1..255
#endif
#if M18_MAX_SPRITE_WIDTH < 1 || M18_MAX_SPRITE_WIDTH > 255
#error M18_MAX_SPRITE_WIDTH must be 1..255
#endif
#if M18_MAX_SPRITE_HEIGHT < 1 || M18_MAX_SPRITE_HEIGHT > 255
#error M18_MAX_SPRITE_HEIGHT must be 1..255
#endif
#if M18_MAX_SPLITS > 16
#error M18_MAX_SPLITS must be 0..16
#endif
#if M18_PARTICLES && !(M18_SPARSE_COLUMN_LIST && M18_DISPLAY_LIST)
#error M18_PARTICLES currently requires M18_SPARSE_COLUMN_LIST and M18_DISPLAY_LIST
#endif
#if M18_SPARSE_COLUMN_LIST && M18_MAX_SPRITE_WIDTH > 16
#error M18_SPARSE_COLUMN_LIST currently requires M18_MAX_SPRITE_WIDTH<=16
#endif

#ifndef M18_VISIBLE_LINES
#define M18_VISIBLE_LINES 192u
#endif
#define RCPROAM_VM_TILE_W             8u
#define RCPROAM_VM_TILE_H             8u
#define RCPROAM_VM_VISIBLE_W_PX       240u
#define RCPROAM_VM_VISIBLE_H_PX       ((uint16_t)M18_VISIBLE_LINES)
#define RCPROAM_VM_VISIBLE_COLS       30u
#define RCPROAM_VM_VISIBLE_ROWS       ((M18_VISIBLE_LINES + 7u) / 8u)
#define RCPROAM_VM_SCAN_ROWS          (RCPROAM_VM_VISIBLE_ROWS + 1u)
#define RCPROAM_VM_SCAN_COLS          31u
#define RCPROAM_VM_TILE_BYTES         64u
#define RCPROAM_VM_RAM_TILE_STORAGE   M18_RAM_TILES
#define RCPROAM_VM_ROW_END            0xffu
#if M18_DISPLAY_LIST
#define M18_RASTER_RUNS_MAX            (RCPROAM_VM_SCAN_ROWS + M18_MAX_SPLITS)
#define RCPROAM_VM_ROW_START_STORAGE   (M18_RASTER_RUNS_MAX + 1u)
#else
#define M18_RASTER_RUNS_MAX            RCPROAM_VM_SCAN_ROWS
#define RCPROAM_VM_ROW_START_STORAGE   RCPROAM_VM_SCAN_ROWS
#endif
#define RCPROAM_VM_STREAM_BYTES       (M18_RAM_TILES*2u + M18_RASTER_RUNS_MAX*2u)
#define RCPROAM_VM_STREAM_STORAGE     RCPROAM_VM_STREAM_BYTES
#define RCPROAM_VM_HOT_ROW_BYTES      (JNB_AUDIO ? 11u : 15u)
#define RCPROAM_VM_HOT_ROWS_BYTES     (M18_RASTER_RUNS_MAX*RCPROAM_VM_HOT_ROW_BYTES)
#define RCPROAM_VM_HOT_ROWS_STORAGE   RCPROAM_VM_HOT_ROWS_BYTES

#define RCPROAM_VM_HOT_GAP            0u
#define RCPROAM_VM_HOT_RAMOFF_LO      1u
#define RCPROAM_VM_HOT_RAMOFF_HI      2u
#define RCPROAM_VM_HOT_STREAM_LO      3u
#define RCPROAM_VM_HOT_STREAM_HI      4u
#define RCPROAM_VM_HOT_TILE0PTR_LO    5u
#define RCPROAM_VM_HOT_TILE0PTR_HI    6u
#define RCPROAM_VM_HOT_TILE1PTR_LO    7u
#define RCPROAM_VM_HOT_TILE1PTR_HI    8u
#define RCPROAM_VM_HOT_ADDR_LO        (9u - (JNB_AUDIO ? 4u : 0u))
#define RCPROAM_VM_HOT_ADDR_HI        (10u - (JNB_AUDIO ? 4u : 0u))
#define RCPROAM_VM_HOT_ADDR_BANK      (11u - (JNB_AUDIO ? 4u : 0u))
#define RCPROAM_VM_HOT_COMBO          (12u - (JNB_AUDIO ? 4u : 0u))
#define RCPROAM_VM_HOT_TARGET_LO      (13u - (JNB_AUDIO ? 4u : 0u))
#define RCPROAM_VM_HOT_TARGET_HI      (14u - (JNB_AUDIO ? 4u : 0u))

#if M18_LOADING_RASTER
extern volatile uint8_t m18_loading_raster;
extern volatile uint8_t m18_loading_lines;
#endif

#if RCPROAM_VM_STREAM_BYTES > 255
#error Video Mode 18 row-stream offsets are uint8_t; reduce M18_RAM_TILES or widen row offsets
#endif

typedef struct {
    uint32_t spi_base;
    uint16_t width;
    uint16_t height;
    uint16_t camera_x_px;
    uint16_t camera_y_px;
    uint8_t  fine_x;
    uint8_t  fine_y;
} RcProAmVmState;

/* General-purpose Mode 18 sprite descriptor. Coordinates are screen-space
 * coordinates for the CURRENT frame. The mode never restores or scroll-fixes
 * old coordinates. Pixel and mask data are in flash/PROGMEM.
 *
 * pixel_stride==0 means width bytes per source row.
 * mask_stride==0 means ceil(width/8) bytes per source row.
 * mask==0 means fully opaque when M18_SPRITE_MASKS is enabled.
 * When M18_SPRITE_FLIPS is enabled, flags may contain M18_SPRITE_FLIP_X/Y;
 * these flip the source image/mask only and never change screen coordinates. */

#if M18_DISPLAY_LIST
#define M18_DL_CMD_SET_CAMERA 1u
#if M18_SPRITE_VIEW_MASKS
#define M18_DL_CMD_SET_VIEW   2u
#define M18_VIEW_ALL          0xffu
#define M18_VIEW_BIT(n)       ((uint8_t)(1u << (n)))
#endif
#define M18_DL_END_SCANLINE   0xffu

/* Optional per-frame raster list. Entries are sorted by scanline. A camera
 * command means that the named camera coordinate becomes the TOP-LEFT of the
 * section beginning on that screen scanline. scanline=0xff terminates the
 * list. A NULL list means no user raster events and produces the ordinary
 * single-camera view.
 *
 * M18ProcessSprites() compiles this user list into fixed-cost internal raster
 * runs before active video. The scanline renderer therefore never parses a
 * variable-length user command during the raster: it only compares the current
 * line with the next precompiled run start. This is what makes arbitrary-line
 * split screens practical without making HSync timing depend on the command. */
typedef struct {
    uint8_t scanline;
    uint8_t command;
    uint16_t camera_x_px;
    uint16_t camera_y_px;
#if M18_SPRITE_VIEW_MASKS
    /* Used by M18_DL_CMD_SET_VIEW. The command changes which logical sprite
     * views are visible in the section beginning at scanline. Camera and view
     * changes are independent commands and may share the same scanline. */
    uint8_t view_mask;
#endif
} M18DisplayListEntry;
#endif

typedef struct {
    int16_t x;
    int16_t y;
    uint8_t width;
    uint8_t height;
    uint8_t pixel_stride;
    uint8_t mask_stride;
    const uint8_t *pixels;
    const uint8_t *mask;
#if M18_SPRITE_MATERIALS
    /* Optional SRAM RGB332 lookup.  pixels[] contains small material IDs. */
    const uint8_t *palette;
#endif
#if M18_SPRITE_FLIPS
    /* Optional whole-sprite source flips. Coordinates remain screen-space. */
    uint8_t flags;
#endif
#if M18_SPRITE_VIEW_MASKS
    /* Logical split-screen membership. A sprite is considered for a section
     * when (sprite.view_mask & section_view_mask) != 0. */
    uint8_t view_mask;
#endif
} M18Sprite;

extern RcProAmVmState rcproam_vm;
extern volatile uint8_t rcproam_vm_ready;
#if !M18_ROW_VRAM16
extern uint16_t rcproam_vm_row_addr[RCPROAM_VM_SCAN_ROWS];
extern uint8_t rcproam_vm_row_bank[RCPROAM_VM_SCAN_ROWS];
#endif
extern volatile uint16_t rcproam_vm_test_camera_base;
extern volatile uint8_t rcproam_vm_test_fine_x;
extern volatile uint8_t rcproam_vm_test_fine_y;
extern volatile uint8_t rcproam_vm_prearm_addr[3];
extern volatile uint8_t rcproam_vm_prearm_enable;
extern volatile uint8_t rcproam_vm_prefetch0;
#if !M18_ROW_VRAM16
extern uint8_t rcproam_vm_row_head[RCPROAM_VM_SCAN_ROWS * 2u];
#else
/* Absolute flash row-start pointers for source tile0/tile1 on every visible
 * scanline. Foreground code fills this before VSync; the raster never has to
 * spend four SPI bytes discovering its two left-edge rows. */
#if JNB_AUDIO
extern uint8_t m18_exact_edge_ptrs[M18_VISIBLE_LINES * 3u];
void M18EdgeSet(uint16_t index,uint16_t pointer);
#else
extern uint16_t m18_exact_edge_ptrs[M18_VISIBLE_LINES * 2u];
#define M18EdgeSet(index,pointer) (m18_exact_edge_ptrs[index]=(pointer))
#endif
/* Visible-line span [first, end) whose edge pointers M18ProcessSprites()
 * replaced with RAM-tile rows this frame (first=0xff: none).  The game resets
 * it before each M18ProcessSprites() and restores those lines next frame. */
extern uint8_t m18_edge_patch_first;
extern uint8_t m18_edge_patch_end;
#endif
extern uint8_t rcproam_vm_hot_rows[RCPROAM_VM_HOT_ROWS_STORAGE];
extern uint8_t rcproam_vm_overlay_first_row;
extern uint8_t rcproam_vm_overlay_row_count;
extern volatile uint8_t rcproam_vm_scan_source_row;
extern volatile uint8_t rcproam_vm_scan_tile_y;
extern volatile uint8_t rcproam_vm_scan_row_stream;
extern volatile uint8_t rcproam_vm_scan_fine_x;
extern volatile uint16_t rcproam_vm_flash_tiles_base;

extern uint8_t rcproam_vm_ram_tiles[RCPROAM_VM_RAM_TILE_STORAGE * RCPROAM_VM_TILE_BYTES];
#if M18_KEEP_RAM_TILES_LIST
extern uint16_t rcproam_vm_ram_tiles_list[M18_RAM_TILES];
#define rcproam_vm_ram_tile_cell rcproam_vm_ram_tiles_list
#endif
extern uint8_t rcproam_vm_ram_tile_used;
#if M18_DISPLAY_LIST
/* Reuse the legacy row-start storage as the compact run-start list. This avoids
 * paying for a second ~25-byte index array when display-list support is built. */
extern volatile uint8_t rcproam_vm_row_start[RCPROAM_VM_ROW_START_STORAGE];
#define m18_raster_run_starts rcproam_vm_row_start
#else
extern uint8_t rcproam_vm_row_start[RCPROAM_VM_ROW_START_STORAGE];
#endif
extern uint8_t rcproam_vm_row_stream[RCPROAM_VM_STREAM_STORAGE];
extern uint8_t m18_sprite_overflow;
#if M18_DISPLAY_LIST
extern volatile uint8_t m18_raster_run_count;
extern volatile uint8_t m18_raster_run_index;
#endif

uint8_t RcProAmVmSetMap(uint32_t spi_base, uint16_t width, uint16_t height);
void M18SetStaticMap(const uint8_t *map, uint16_t width, uint16_t height);
void RcProAmVmSetFlashTilesBase(uint16_t flash_base);
void RcProAmVmSetCamera(uint16_t x_px, uint16_t y_px);
void RcProAmVmBuildRowAddresses(void);
void RcProAmVmRefreshRowHeads(void);
void RcProAmVmBuildHotRows(void);

/* General Mode 18 camera path. It republishes fine scrolling every call, but
 * only rebuilds row addresses / first-two-tile caches when coarse tile X/Y
 * changes. */
void M18PrepareCamera(uint16_t x_px, uint16_t y_px);
#if M18_DISPLAY_LIST
void M18SetDisplayList(const M18DisplayListEntry *list);
const M18DisplayListEntry *M18GetDisplayList(void);
#endif

/* General Mode 18 manual sprite path. It processes arbitrary rectangular
 * sprites row-by-row, uses a transient 31-byte column->RAM-tile lookup for O(1)
 * destination lookup, coalesces contiguous SPI map-ID reads, copies background
 * graphics from the flash tile table, generates the raster stream directly,
 * and publishes the frame. When M18_SPRITE_VIEW_MASKS is enabled, display-list
 * sections filter sprites before RAM-tile coverage/allocation, so sprites from
 * another view consume no RAM tiles in that section. Returns 1 when the full
 * sprite set fit; 0 means at least one destination tile or unsupported sprite
 * was dropped. */
uint8_t M18ProcessSprites(const M18Sprite *sprites, uint8_t count);
#if M18_PARTICLES
typedef struct {
    int16_t x;      /* map/world pixel X of the template's top-left */
    int16_t y;      /* map/world pixel Y */
    uint8_t tmpl;   /* bits0..4 template index, bits5..7 palette select
                       (0 = template's own, n = m18_particle_palettes[n-1]);
                       0xff = inactive */
} M18Particle;
/* Game-supplied PROGMEM template table (x/y fields ignored) and optional
 * palette table so one shape template serves several colourings. */
extern const M18Sprite m18_particle_templates[];
#if M18_SPRITE_MATERIALS
extern const uint8_t *const m18_particle_palettes[];
#endif
#define M18_PARTICLE_TMPL(t) ((uint8_t)((t) & 0x1fu))
#define M18_PARTICLE_PAL(t)  ((uint8_t)((t) >> 5))
/* Particles are read through base + i*stride so a game may embed M18Particle
 * as the first member of a larger object.  Templates must be <=8 px wide. */
void M18SetParticles(const void *base, uint8_t count, uint8_t stride);
#endif
#if M18_FLASH_BG_FETCH
void m18_fetch_bg_rows(uint8_t tx, uint8_t ty, uint8_t py0, uint8_t count, uint8_t *dst);
#endif

void RcProAmVmResetRamTiles(void);
/* Legacy list-oriented helpers. With M18_KEEP_RAM_TILES_LIST=0 the find/alloc
 * calls return -1 and the stream builders emit an empty override stream. */
int8_t RcProAmVmFindRamTile(uint8_t col, uint8_t row);
int8_t RcProAmVmAllocRamTile(uint8_t col, uint8_t row);
void RcProAmVmBuildRamTileStream(void);
void RcProAmVmBuildRamTileStreamSorted(void);
uint8_t *RcProAmVmBuildRamTilePtr(uint8_t index);

void RcProAmVmSelectScanRow(uint8_t source_row);
void RcProAmVmPrepareScanline(uint8_t visible_line);
void RcProAmVmFinalizeHotTargets(void);

/* Implemented by videoMode.c; M18ProcessSprites() uses it after its direct
 * stream/hot-row build. */
void RcProAmVmPublishFrame(void);

#endif
