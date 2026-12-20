#ifndef RCPROAM_SPIVRAM_MODE_H
#define RCPROAM_SPIVRAM_MODE_H

#include <stdint.h>

/* Retain the C builders as a reference and an AVR diagnostic fallback. */
#ifndef RCP_VM_ASM_BUILDERS
#define RCP_VM_ASM_BUILDERS 1
#endif

#ifndef RCPROAM_VM_RAM_TILES
#define RCPROAM_VM_RAM_TILES 36
#endif

#define RCPROAM_VM_TILE_W             8u
#define RCPROAM_VM_TILE_H             8u
#define RCPROAM_VM_VISIBLE_W_PX       224u
#define RCPROAM_VM_VISIBLE_H_PX       192u
#define RCPROAM_VM_VISIBLE_COLS       28u
#define RCPROAM_VM_VISIBLE_ROWS       24u
/* Fine Y needs one additional source tile row. */
#define RCPROAM_VM_SCAN_ROWS          25u
/* Fine X can expose one additional source tile column. */
#define RCPROAM_VM_SCAN_COLS          29u
#define RCPROAM_VM_TILE_BYTES         64u
/* RAM tiles are a single per-frame scratch pool.  There is deliberately no
 * second bank and no restore buffer: user code supplies the current sprite
 * coordinates, ResetRamTiles() discards the previous frame's list, and the
 * next frame is composited from scratch.  Games with a light SRAM footprint
 * may raise RCPROAM_VM_RAM_TILES further (45 is valid for the compact stream format).
 * The demo defaults to 36 so four independently positioned 16x16 cars can
 * each occupy their worst-case 3x3 source-tile footprint. */
#define RCPROAM_VM_RAM_TILE_STORAGE   RCPROAM_VM_RAM_TILES
#define RCPROAM_VM_ROW_END            0xffu
#define RCPROAM_VM_STREAM_BYTES       (RCPROAM_VM_RAM_TILES*2u + RCPROAM_VM_SCAN_ROWS*2u)
#define RCPROAM_VM_STREAM_STORAGE     RCPROAM_VM_STREAM_BYTES
#define RCPROAM_VM_HOT_ROW_BYTES      15u
#define RCPROAM_VM_HOT_ROWS_BYTES     (RCPROAM_VM_SCAN_ROWS*RCPROAM_VM_HOT_ROW_BYTES)
#define RCPROAM_VM_HOT_ROWS_STORAGE   RCPROAM_VM_HOT_ROWS_BYTES

/* Hot-row record consumed directly by the scanline mixer. */
#define RCPROAM_VM_HOT_GAP            0u
#define RCPROAM_VM_HOT_RAMOFF_LO      1u
#define RCPROAM_VM_HOT_RAMOFF_HI      2u
#define RCPROAM_VM_HOT_STREAM_LO      3u
#define RCPROAM_VM_HOT_STREAM_HI      4u
#define RCPROAM_VM_HOT_TILE0PTR_LO    5u
#define RCPROAM_VM_HOT_TILE0PTR_HI    6u
#define RCPROAM_VM_HOT_TILE1PTR_LO    7u
#define RCPROAM_VM_HOT_TILE1PTR_HI    8u
#define RCPROAM_VM_HOT_ADDR_LO        9u
#define RCPROAM_VM_HOT_ADDR_HI        10u
#define RCPROAM_VM_HOT_ADDR_BANK      11u
#define RCPROAM_VM_HOT_COMBO          12u
#define RCPROAM_VM_HOT_TARGET_LO      13u
#define RCPROAM_VM_HOT_TARGET_HI      14u

#if RCPROAM_VM_STREAM_BYTES > 255
#error RAM-tile stream offsets are uint8_t; reduce RCPROAM_VM_RAM_TILES or widen row offsets
#endif

typedef struct {
    uint32_t spi_base;        /* absolute SPI-RAM address; lower 16 bits span the <=64K map */
    uint16_t width;           /* tiles */
    uint16_t height;          /* tiles */
    uint16_t camera_x_px;
    uint16_t camera_y_px;
    uint8_t  fine_x;
    uint8_t  fine_y;
} RcProAmVmState;

extern RcProAmVmState rcproam_vm;
extern uint8_t rcproam_vm_hud_fine_x,rcproam_vm_hud_fine_y;
extern uint8_t rcproam_vm_hud_active;
extern uint8_t rcproam_vm_analysis;
extern volatile uint8_t rcproam_vm_ready;
extern uint16_t rcproam_vm_row_addr[RCPROAM_VM_SCAN_ROWS];
extern uint8_t rcproam_vm_map_bank;
/* Pass147 coarse-scroll diagnostic: one atomic map-cell base consumed
 * directly by the active assembly renderer. */
extern volatile uint16_t rcproam_vm_test_camera_base;
/* Pass152 live fine-scroll publication. test_fine_x is the actual 0..7
 * camera phase. The ROM/RAM renderer has dedicated aligned and fine-X entry
 * targets, so no encoded phase is required. */
extern volatile uint8_t rcproam_vm_test_fine_x;
extern volatile uint8_t rcproam_vm_test_fine_y;

/* Legacy/debug prearm publication retained for standalone tests. The current
 * visible hot path reads its 24-bit address directly from rcproam_vm_hot_rows
 * during the custom mixer's mandatory SPI transfer waits. */
extern volatile uint8_t rcproam_vm_prearm_addr[3];
extern volatile uint8_t rcproam_vm_prearm_enable;
extern volatile uint8_t rcproam_vm_prefetch0;
/* Two cached map cells per possible source row are used to build hot records
 * during frame preparation. */
extern uint8_t rcproam_vm_row_head[RCPROAM_VM_SCAN_ROWS * 2u];
extern uint8_t rcproam_vm_hot_rows[RCPROAM_VM_HOT_ROWS_STORAGE];
/* Two already-composited left-edge pixels for every possible source scanline.
 * The fused ADPCM/VRAM HSync consumes these while the SPI address shifts. */
#define RCPROAM_VM_EDGE_BYTES (RCPROAM_VM_SCAN_ROWS*8u*2u)
extern uint8_t rcproam_vm_edge_pixels[RCPROAM_VM_EDGE_BYTES];
/* Pass232: top-of-screen band streamed from its own SPI map (see .c). */
extern uint8_t  rcproam_vm_band_rows;
extern uint8_t  rcproam_vm_band_stride;
extern uint8_t  rcproam_vm_band_sprites;
extern uint16_t rcproam_vm_band_addr;
extern uint8_t rcproam_vm_overlay_first_row;
extern uint8_t rcproam_vm_overlay_row_count;

/* Published scanline descriptor. This is prepared outside the cycle-critical
 * renderer and consumed by the video-core wrapper. */
extern volatile uint8_t rcproam_vm_scan_source_row;
extern volatile uint8_t rcproam_vm_scan_tile_y;
extern volatile uint8_t rcproam_vm_scan_row_stream;
extern volatile uint8_t rcproam_vm_scan_fine_x;
extern volatile uint16_t rcproam_vm_flash_tiles_base;

extern uint8_t rcproam_vm_ram_tiles[RCPROAM_VM_RAM_TILE_STORAGE * RCPROAM_VM_TILE_BYTES];
/* One 16-bit source-cell entry per RAM tile. This is the no-VRAM equivalent
 * of Mode 3's restore/list bookkeeping; it records only what the CURRENT
 * frame uses and contains no old sprite coordinates. */
extern uint16_t rcproam_vm_ram_tiles_list[RCPROAM_VM_RAM_TILES];
#define rcproam_vm_ram_tile_cell rcproam_vm_ram_tiles_list
extern uint8_t rcproam_vm_ram_tile_used;
extern uint8_t rcproam_vm_row_start[RCPROAM_VM_SCAN_ROWS];
extern uint8_t rcproam_vm_row_stream[RCPROAM_VM_STREAM_STORAGE];

/* Map setup. Returns 0 for invalid dimensions/base span. */
uint8_t RcProAmVmSetMap(uint32_t spi_base, uint16_t width, uint16_t height);
void RcProAmVmSetFlashTilesBase(uint16_t flash_base);
void RcProAmVmSetCamera(uint16_t x_px, uint16_t y_px);
void RcProAmVmBuildRowAddresses(void);
void RcProAmVmRefreshRowHeads(void);
void RcProAmVmBuildHotRows(void);
void RcProAmVmBuildEdgePixels(void);
/* Foreground preparation-window publication; supplied by the AVR builders. */
void RcProAmVmPublishFrame(void);

/* RAM-tile overlay. Coordinates are visible source-tile coordinates (0..30,
 * 0..24), after fine-scroll expansion. BuildRamTileStream emits compact
 * [gap,ramTile] pairs; 0xff is the per-row end sentinel. */
void RcProAmVmResetRamTiles(void);
int8_t RcProAmVmFindRamTile(uint8_t col, uint8_t row);
int8_t RcProAmVmAllocRamTile(uint8_t col, uint8_t row);
void RcProAmVmBuildRamTileStream(void);
void RcProAmVmBuildRamTileStreamSorted(void);
/* Foreground mask-to-list builder. The existing prefix plus the masks' set
 * bits must fit the RAM-tile pool, as guaranteed by the sprite claim pass. */
void RcProAmVmBuildMaskTileList(const uint32_t *masks);
/* Claim a 1..3 by 1..3 sprite rectangle in 25 little-endian row masks.
 * Columns 0..31, rows 0..24; 255 means insufficient capacity, with no writes. */
uint8_t RcpClaimSpriteRect(uint32_t *masks,uint8_t fc,uint8_t lc,
                          uint8_t fr,uint8_t lr,uint8_t available);
/* Eight five-byte descriptors: four 16x16 cars, then four 8x8 effects.
 * Writes only the first 32 bytes of the existing edge-cache scratch. */
void RcpBuildSpriteFootprints(const uint8_t *sprites,uint8_t fine_x,uint8_t fine_y);
/* Three coverage bytes per sprite at edge scratch 192..215. */
void RcpBuildSpriteOpacity(const uint8_t *sprites,uint8_t fine_x,uint8_t fine_y);
uint8_t RcpClaimSpriteCells(uint32_t *masks,const uint8_t *cells,uint8_t fc,uint8_t fr,uint8_t available);
void RcpSpriteTileIndices(uint8_t *out,uint8_t fc,uint8_t fr,uint8_t cols,uint8_t rows);
uint8_t *RcProAmVmBuildRamTilePtr(uint8_t index);

/* Compatibility/debug helpers. The hot kernel does NOT call these per
 * visible line; rcproam_vm_prime_frame_start seeds persistent state once. */
void RcProAmVmSelectScanRow(uint8_t source_row);
void RcProAmVmPrepareScanline(uint8_t visible_line);
/* Assembly helper: fills HOT_TARGET_LO/HI from HOT_COMBO and fine_x. */
void RcProAmVmFinalizeHotTargets(void);

#endif
