#include "rcp_input.h"
#include <avr/pgmspace.h>
#include "../../uzenet-uzebox-client/uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(rcf1_release_metadata,"RCF1SNP2",RCF1_ROM_BUILD);
#include <string.h>
#include <stddef.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <uzebox.h>
#include <spiram.h>
#include "rcproam_spivram_mode.h"
#include "videoModeRcProAm/videoMode.h"
#include "assets/track_assets.h"
#include "assets/car_sprites.h"
/* Pass222 flip flags understood by RcpBlitCar4 (bit0 X, bit1 Y). */
#define M18_SPRITE_FLIP_X 1u
#define M18_SPRITE_FLIP_Y 2u
#define CAR_NATIVE_PACKED_SPRITES
#include "assets/car_orientations.h"
#include "car_physics.h"
#include "rcproam_spimap.h"
#include "rcp_ai.h"
#include "rcp_contact.h"
#include "rcp_banner.h"
#include "rcp_link.h"
#include "rcp_online.h"
#include "rcf1_netplay.h"
#include "rcp_frontend.h"
#include "rcp_tracks.h"
#include "rcp_race_feedback.h"
#include "rcp_results.h"
#include "rcp_series.h"
#include "assets/results_assets.h"
#define RCP_BANNER_NO_LAYOUT
#include "assets/banner_tiles.h"
#define RCP_GUI_BANNER_OVERLAYS
#include "assets/gui_bank.h"


/* Assembly compositor (rcproam_car_blit.s). */
extern void RcpBlitCar4(const uint8_t *frame,const uint8_t *tile_index,
                        uint8_t cols,uint8_t xoff,uint8_t yoff,uint8_t flags);
extern void RcpCopyTile64(uint8_t *dst,const uint8_t *src_flash);
extern void RcpCopyTilesFromIds(uint8_t first,uint8_t count,const uint8_t *ids);
extern void RcpBlitParticle4(const uint8_t *frame,const uint8_t *tile_index,
                            uint8_t cols,uint8_t xoff,uint8_t yoff);
extern uint8_t rcproam_car_palette[16];
#if RCPROAM_ADPCM4
#include "audio/m18_adpcm_audio.h"
#endif

#define TRACK_MAP_W RCPROAM_TRACK_W_TILES
#define TRACK_MAP_H RCPROAM_TRACK_H_TILES

/* Four independent 16x16 screen-space cars. User code owns every current
 * coordinate; the video mode never restores or adjusts a previous position. */
#define TEST_CAR_COUNT 4u
#define TEST_SPRITE_START_X 112u
#define TEST_SPRITE_START_Y 104u
#define TEST_SPRITE_MAX_X ((uint8_t)(RCPROAM_VM_VISIBLE_W_PX-RCPROAM_CAR_W))
#define TEST_SPRITE_MAX_Y ((uint8_t)(RCPROAM_VM_VISIBLE_H_PX-RCPROAM_CAR_H))

/* Pass235: sprite slots.
 *   0..3                 cars
 *   4..RCP_MUX_SLOTS-1   other gameplay sprites (missiles, pickups...)
 *   RCP_MUX_SLOTS..      particles (dust, flying tires): always claimed and
 *                        drawn LAST -- they only use RAM tiles left over after
 *                        every gameplay sprite, and when drawn sit on top.
 * Gameplay slots beyond the RAM-tile pool are multiplexed (alternating
 * claim order, see ProcessSpritesCustom). */
#ifndef RCP_MUX_SLOTS
#define RCP_MUX_SLOTS 8u
#endif
#ifndef RCP_PARTICLE_SLOTS
#define RCP_PARTICLE_SLOTS 0u
#endif
#define RCP_SPRITE_SLOTS (RCP_MUX_SLOTS+RCP_PARTICLE_SLOTS)
/* Slots below RCP_CAR_SLOTS hold 16x16 car frames; every later slot holds an
 * 8x8 particle-style frame (orientation = frame, palette = ink for index 7).
 * The slot index is the kind. Pass237: slots 4..7 carry the position-change
 * badges, one per car, drawn after (over) the cars. */
#ifdef RCP_TEST_EXTRA_SPRITES
#define RCP_CAR_SLOTS RCP_MUX_SLOTS      /* test: 8 cars, no badges */
#else
#define RCP_CAR_SLOTS TEST_CAR_COUNT
#define RCP_BADGE_SLOT0 TEST_CAR_COUNT
#endif
#if RCPROAM_VM_RAM_TILES < 9
#error the pool must hold at least one 16x16 sprite (9 tiles)
#endif

/* Per-frame sprite record handed to the compositor (screen space). */
typedef struct {
    uint8_t x;
    uint8_t y;
    uint8_t visible;       /* 0 = off screen this frame (not drawn) */
    uint8_t orientation;   /* 0..63, 0=N, 16=E, 32=S, 48=W */
    uint8_t palette;       /* RCPROAM_CAR_PALETTE_* (cars) */
} TestCar;

/* Pass223: starting grid (car centres, track pixels). Brackets on the start
 * straight open to the right; cars face -X (NES heading 0x40). */
/* Grid positions now come from the selected SD track descriptor. */

#if RCPROAM_ADPCM4
/* Speed bands for the procedural motor loops. Separate entry/exit speeds give
 * the sound its own hysteresis so small speed changes cannot chatter tiers. */
static uint8_t engine_tier_for_speed(uint8_t speed){
    static uint8_t tier=M18_AUDIO_ENGINE_OFF;
    if(tier==M18_AUDIO_ENGINE_OFF){
        if(speed>=5u) tier=M18_AUDIO_SFX_ENGINE_LOW;
    }else if(tier==M18_AUDIO_SFX_ENGINE_LOW){
        if(speed>=36u) tier=M18_AUDIO_SFX_ENGINE_MEDIUM;
        else if(speed<=2u) tier=M18_AUDIO_ENGINE_OFF;
    }else if(tier==M18_AUDIO_SFX_ENGINE_MEDIUM){
        if(speed>=58u) tier=M18_AUDIO_SFX_ENGINE_HIGH;
        else if(speed<=30u) tier=M18_AUDIO_SFX_ENGINE_LOW;
    }else if(tier==M18_AUDIO_SFX_ENGINE_HIGH){
        if(speed<=50u) tier=M18_AUDIO_SFX_ENGINE_MEDIUM;
    }
    return tier;
}
#endif

volatile uint8_t rcproam_foreground_spi_busy;
/* Pass225: frames whose camera/sprite prepare ended after the first render
 * line (read by the emulator harness; must stay 0). */
volatile uint8_t rcp_late_prepares;
#ifdef RCP_STAGE_TRACE
volatile uint8_t rcp_trace_mark;
#define RCP_TRACE_STAGE(n) (rcp_trace_mark=(n))
#else
#define RCP_TRACE_STAGE(n) ((void)0)
#endif
#ifdef RCP_TEST_TIMING
volatile uint8_t rcp_dbg_line[3];
#endif
extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;
extern volatile uint8_t first_render_line;


/* Pass158: row addresses / row-head map cells only change when the camera
 * crosses an 8-pixel source-tile boundary.  Keep those expensive tables
 * cached while fine X/Y move inside the same tile. */
static uint8_t camera_heads_valid;
static uint8_t camera_tile_x_cache;
static uint8_t camera_tile_y_cache;


static inline void prepare_shared_spi_bus(void){
    PORTA |= _BV(PA4);
    PORTD |= _BV(PD6);
    DDRA  |= _BV(DDA4);
    DDRD  |= _BV(DDD6);
    SPCR=(1<<SPE)|(1<<MSTR);
    SPSR=(1<<SPI2X);
    DDRB |= _BV(DDB7)|_BV(DDB5);
}

/* Pass169 custom sprite processor.
 *
 * MAX_SPRITES=0 / RAM_TILES_COUNT=0 disable only the STOCK Uzebox sprite and
 * Mode-3 RAM-tile allocation. They do not disable this mode's independent
 * rcproam_vm_ram_tiles[] pool, whose size is RCPROAM_VM_RAM_TILES. There is no
 * stock user_ram_tiles[] pool or stock restore pass in this mode.
 *
 * ProcessSpritesCustom() is called explicitly by user code after that frame's
 * game logic and camera update. WaitVsync() is the synchronization point at the
 * START of the next preparation window, not a barrier inserted between game
 * logic and camera/sprite preparation. Nothing sprite-related runs
 * automatically from VideoModeVsync().
 */

/* Build-time row lookup. During sprite composition rcproam_vm_row_start[]
 * temporarily holds the first RAM-tile LIST index for each source row. The
 * final stream builder overwrites all 25 entries with byte offsets afterward,
 * so this costs no additional SRAM. */
#if !RCP_SPRITE_OPACITY
static uint8_t find_ram_cell_in_row(uint8_t row,uint8_t col){
    uint8_t i=rcproam_vm_row_start[row];
    while(i<rcproam_vm_ram_tile_used){
        uint16_t cell=rcproam_vm_ram_tile_cell[i];
        if((uint8_t)(cell>>8)!=row) break;
        if((uint8_t)cell==col) return i;
        if((uint8_t)cell>col) break;
        i++;
    }
    return 0xffu;
}
#endif

/* Read a short horizontal run of VRAM MAP TILE IDs with one SPI transaction.
 * The map/layout is mutable and therefore lives in SPI RAM. The 8x8 pixel data
 * itself remains in flash and is copied with memcpy_P() below. A 16x16 sprite
 * can touch up to three source columns under fine X, so adjacent IDs are read
 * under one open SPI transaction instead of reopening READ for each tile. */
static void read_map_id_run(uint8_t map_y,uint8_t map_x,
                            uint8_t count,uint8_t *ids){
    /* Pass224: the map lives only in SPI RAM (loaded from SD). One short
     * READ in a safe foreground window; clamp at the right/bottom edge. */
    if(map_y>=TRACK_MAP_H) map_y=(uint8_t)(TRACK_MAP_H-1u);
    if(map_x>=TRACK_MAP_W) map_x=(uint8_t)(TRACK_MAP_W-1u);
    {
        uint8_t n=count;
        if((uint8_t)(map_x+n)>TRACK_MAP_W) n=(uint8_t)(TRACK_MAP_W-map_x);
        RcpMapRead(map_x,map_y,n,ids);
        for(uint8_t i=n;i<count;i++) ids[i]=ids[(uint8_t)(n-1u)];
    }
}

/* Pass235: one SPI read per sprite row (the span from its first to last
 * claimed column) instead of one per 1-3 tile run: each foreground SPI read
 * waits for a safe HSync window, so fewer, longer reads cut that waiting. */
__attribute__((optimize("O2"))) static void init_ram_tile_backgrounds(uint8_t map_tile_x,uint8_t map_tile_y,uint8_t first){
    uint8_t bg_ids[RCPROAM_VM_VISIBLE_W_PX/8u+2u];
    /* The next 32 edge-cache bytes are free until commit: footprints use
     * 0..31 and decoded cars use 64..191. Prefetch IDs before the CPU-only
     * tile copies, keeping those copies available during the SPI VSync gap. */
    uint8_t *tile_ids=rcproam_vm_edge_pixels+32u;
    uint8_t i=first;     /* Pass236: GUI tiles 0..first-1 keep their art */
#if !defined(__AVR__) || !RCP_VM_ASM_BUILDERS
    uint8_t *ram_base=RcProAmVmBuildRamTilePtr(0);
#endif

    while(i<rcproam_vm_ram_tile_used){
        uint8_t row=(uint8_t)(rcproam_vm_ram_tile_cell[i]>>8);
        uint8_t c0=(uint8_t)rcproam_vm_ram_tile_cell[i];
        uint8_t end=i, c1;
        while((uint8_t)(end+1u)<rcproam_vm_ram_tile_used &&
              (uint8_t)(rcproam_vm_ram_tile_cell[(uint8_t)(end+1u)]>>8)==row) end++;
        c1=(uint8_t)rcproam_vm_ram_tile_cell[end];
        read_map_id_run((uint8_t)(map_tile_y+row),(uint8_t)(map_tile_x+c0),
                        (uint8_t)(c1-c0+1u),bg_ids);
        for(;i<=end;i++){
            tile_ids[i]=bg_ids[(uint8_t)((uint8_t)rcproam_vm_ram_tile_cell[i]-c0)];
        }
    }
    /* Background pixels come straight from the flash tile table via the
     * unrolled assembly copy (5 clocks/byte instead of memcpy_P's ~8). */
#if defined(__AVR__) && RCP_VM_ASM_BUILDERS
    RcpCopyTilesFromIds(first,(uint8_t)(rcproam_vm_ram_tile_used-first),tile_ids+first);
#else
    for(i=first;i<rcproam_vm_ram_tile_used;i++)
        RcpCopyTile64(ram_base+(uint16_t)i*RCPROAM_VM_TILE_BYTES,
                      &rcproam_track_tiles[(uint16_t)tile_ids[i]*RCPROAM_VM_TILE_BYTES]);
#endif
}

static void prepare_track_row_heads(uint16_t camera_x,uint16_t camera_y){
    uint8_t tx=(uint8_t)(camera_x>>3);
    uint8_t ty=(uint8_t)(camera_y>>3);

    /* A vertical tile step only exposes one new map row. Keep the HUD and
     * slide the cached playfield rows instead of refetching the whole view. */
    if(camera_heads_valid && tx==camera_tile_x_cache && rcproam_vm_band_rows<RCPROAM_VM_SCAN_ROWS){
        uint8_t first=rcproam_vm_band_rows;
        int8_t step=(int8_t)(ty-camera_tile_y_cache);
        if(step==1 || step==-1){
            uint8_t down=(uint8_t)(step==1);
            memmove(rcproam_vm_row_head+(uint8_t)((first+!down)*2u),
                    rcproam_vm_row_head+(uint8_t)((first+down)*2u),
                    (uint8_t)((RCPROAM_VM_SCAN_ROWS-first-1u)*2u));
            uint8_t row=down?RCPROAM_VM_SCAN_ROWS-1u:first;
            uint8_t my=(uint8_t)(ty+row);
            if(my>=TRACK_MAP_H)my=TRACK_MAP_H-1u;
            read_map_id_run(my,tx,2u,rcproam_vm_row_head+(uint8_t)(row*2u));
            return;
        }
    }

    /* First two map IDs for each source row are cached because the renderer
     * needs them before the streaming SPI pipeline has produced tile2.
     * Pass235: read them four rows at a time from the column-quad copy of
     * the map (one 16-byte window = 4 rows x 4 columns), 7 gated SPI reads
     * instead of 25 -- each read waits for a safe HSync window, and this ran
     * on every camera tile step. */
    for(uint8_t r=0;r<RCPROAM_VM_SCAN_ROWS;){
        uint8_t my=(uint8_t)(ty+r);
        if(r>=rcproam_vm_band_rows && tx<=124u && my<=124u){
            uint8_t w[8];
            RcpMapReadHeads(tx,my,w);
            for(uint8_t k=0;k<4u && r<RCPROAM_VM_SCAN_ROWS;k++,r++){
                if(r<rcproam_vm_band_rows) break;
                rcproam_vm_row_head[(uint8_t)(r*2u)]=w[k];
                rcproam_vm_row_head[(uint8_t)(r*2u+1u)]=w[(uint8_t)(4u+k)];
            }
            continue;
        }
        {
            uint8_t ids[2];
            if(my>=TRACK_MAP_H) my=(uint8_t)(TRACK_MAP_H-1u);
            if(r<rcproam_vm_band_rows)          /* Pass232: banner band row */
                RcpSpiRead((uint32_t)rcproam_vm_band_addr+(uint16_t)r*rcproam_vm_band_stride,2u,ids);
            else
                read_map_id_run(my,tx,2u,ids);
            rcproam_vm_row_head[(uint8_t)(r*2u)]=ids[0];
            rcproam_vm_row_head[(uint8_t)(r*2u+1u)]=ids[1];
            r++;
        }
    }
}

static uint8_t gui_n;
__attribute__((optimize("O2"))) static void prepare_track_camera(uint16_t x_px,uint16_t y_px){
    uint8_t tx=(uint8_t)(x_px>>3);
    uint8_t ty=(uint8_t)(y_px>>3);

    rcproam_vm.camera_x_px=x_px;
    rcproam_vm.camera_y_px=y_px;
    rcproam_vm.fine_x=(uint8_t)(x_px&7u);
    rcproam_vm.fine_y=(uint8_t)(y_px&7u);
    rcproam_vm_hud_fine_x=rcproam_vm.fine_x;
    rcproam_vm_hud_fine_y=rcproam_vm.fine_y;
    rcproam_vm_hud_active=(rcproam_vm_band_rows==1u)?(gui_n?1u:2u):0u;
    rcproam_vm_scan_fine_x=rcproam_vm_band_rows==1u?0u:rcproam_vm.fine_x;
    rcproam_vm_scan_tile_y=rcproam_vm_band_rows==1u?0u:rcproam_vm.fine_y;

    if(!camera_heads_valid || tx!=camera_tile_x_cache || ty!=camera_tile_y_cache){
        RcProAmVmBuildRowAddresses();
        prepare_track_row_heads(x_px,y_px);
        camera_tile_x_cache=tx;
        camera_tile_y_cache=ty;
        camera_heads_valid=1u;
    }
}

/* Pass235: 8x8 particles (dust puffs, flying tires). 4bpp packed, high
 * nibble = left pixel, index 0 transparent, own 16-colour palette. Drawn by
 * short assembly spans over the 1-2 x 1-2 RAM tiles the particle touches
 * (the original C blitter remains for diagnostic builds). */
#define RCP_PARTICLE_FRAMES 8u
#define RCP_PFRAME_DUST0 0u      /* dust: small -> large -> thin */
#define RCP_PFRAME_TIRE  3u
#define RCP_PFRAME_POS1  4u      /* Pass237: position badges 1..4 (ink = index 7) */
/* index 7 = badge ink (passed in), index 8 = badge plate (black) */
static const uint8_t particle_pal[16] PROGMEM={ 0x00,0xf6,0xb6,0xad,0x5b,0x09,0x52,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00 };
static const uint8_t particle_px[RCP_PARTICLE_FRAMES][32] PROGMEM={
    { 0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x03,0x30,0x00,0x00,0x32,0x23,0x00,0x00,0x32,0x23,0x00,0x00,0x03,0x30,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
    { 0x00,0x00,0x00,0x00,0x00,0x03,0x30,0x00,0x00,0x32,0x23,0x00,0x03,0x21,0x12,0x30,0x03,0x21,0x12,0x30,0x00,0x32,0x23,0x00,0x00,0x03,0x30,0x00,0x00,0x00,0x00,0x00 },
    { 0x00,0x03,0x30,0x00,0x03,0x32,0x23,0x30,0x03,0x21,0x12,0x30,0x32,0x10,0x01,0x23,0x32,0x10,0x01,0x23,0x03,0x21,0x12,0x30,0x03,0x32,0x23,0x30,0x00,0x03,0x30,0x00 },
    { 0x00,0x00,0x00,0x00,0x00,0x55,0x55,0x00,0x05,0x55,0x55,0x50,0x05,0x56,0x65,0x50,0x05,0x56,0x65,0x50,0x05,0x55,0x55,0x50,0x00,0x55,0x55,0x00,0x00,0x00,0x00,0x00 },
    { 0x08,0x88,0x88,0x80,0x88,0x87,0x88,0x88,0x88,0x77,0x88,0x88,0x88,0x87,0x88,0x88,0x88,0x87,0x88,0x88,0x88,0x87,0x88,0x88,0x88,0x77,0x78,0x88,0x08,0x88,0x88,0x80 },   /* position 1 */
    { 0x08,0x88,0x88,0x80,0x88,0x77,0x78,0x88,0x88,0x88,0x87,0x88,0x88,0x88,0x78,0x88,0x88,0x87,0x88,0x88,0x88,0x78,0x88,0x88,0x88,0x77,0x77,0x88,0x08,0x88,0x88,0x80 },   /* position 2 */
    { 0x08,0x88,0x88,0x80,0x88,0x77,0x78,0x88,0x88,0x88,0x87,0x88,0x88,0x87,0x78,0x88,0x88,0x88,0x87,0x88,0x88,0x88,0x87,0x88,0x88,0x77,0x78,0x88,0x08,0x88,0x88,0x80 },   /* position 3 */
    { 0x08,0x88,0x88,0x80,0x88,0x78,0x78,0x88,0x88,0x78,0x78,0x88,0x88,0x78,0x78,0x88,0x88,0x77,0x77,0x88,0x88,0x88,0x78,0x88,0x88,0x88,0x78,0x88,0x08,0x88,0x88,0x80 },   /* position 4 */
};

static void BlitParticle8(uint8_t frame,const uint8_t *tile_index,uint8_t cols,
                          uint8_t xoff,uint8_t yoff,uint8_t ink){
#if defined(__AVR__) && RCP_VM_ASM_BUILDERS
    /* Particle slots follow every car slot; the car palette is free now and
     * is reloaded before the first car next frame. Index zero stays transparent
     * while index eight draws opaque black on the position-badge plate. */
    rcproam_car_palette[7]=ink;
    RcpBlitParticle4(particle_px[frame],tile_index,cols,xoff,yoff);
#else
    uint8_t *base=RcProAmVmBuildRamTilePtr(0);
    const uint8_t *src=particle_px[frame];
    for(uint8_t y=0;y<8u;y++){
        uint8_t sy=(uint8_t)(y+yoff), tr=(uint8_t)(sy>>3), ry=(uint8_t)(sy&7u);
        for(uint8_t x=0;x<8u;x++){
            uint8_t b=pgm_read_byte(&src[(uint8_t)(y*4u+(x>>1))]);
            uint8_t ci=(x&1u)?(uint8_t)(b&15u):(uint8_t)(b>>4);
            if(ci){
                uint8_t sx=(uint8_t)(x+xoff), t=tile_index[(uint8_t)(tr*cols+(sx>>3))];
                base[(uint16_t)t*RCPROAM_VM_TILE_BYTES+(uint8_t)(ry*8u+(sx&7u))]=
                    (ci==7u)?ink:pgm_read_byte(&particle_pal[ci]);
            }
        }
    }
#endif
}
/* Explicit custom ProcessSprites path. There is deliberately no automatic
 * sprite blit in VideoModeVsync().
 *
 * Pass166 allocated the union by scanning the entire bounding rectangle of
 * four cars, then did linear RAM-tile searches for every car tile. With cars
 * spread around the screen that burned time on hundreds of untouched cells.
 *
 * Pass169 builds those <=36 cells directly in row-major order using tiny
 * per-row candidate sets and reuses row_start[] as a temporary row index. */
/* Pass235: RAM-tile multiplexing.
 *
 * Cars claim RAM tiles before badges and effects. Their priority alternates:
 * first->last on even frames, last->first on odd frames. A sprite is drawn
 * only if ALL the cells it needs (beyond cells already claimed by earlier
 * sprites in the order) still fit in the pool; otherwise it is skipped this
 * frame. When the pool is oversubscribed the skipped sprites differ between
 * the two orders, so every sprite is shown at least every other frame (30 Hz
 * flicker) instead of being lost or corrupting memory. When everything fits,
 * nothing flickers. Drawing (z-order) stays in slot order regardless, so
 * overlapping cars never swap depth.
 *
 * Cells are claimed into one 32-bit mask per screen row (O(1) per row), then
 * listed in the row-major order the raster's per-row RAM-tile stream needs. */
static uint8_t mux_phase;
uint8_t rcp_mux_skipped;                /* diagnostic: sprites skipped last frame */
uint8_t rcp_mux_late;                   /* diagnostic: frames that hit the blit deadline */
/* Pass236: per-sprite footprints are frame-prep scratch. They live in the
 * edge-pixel cache, which only the raster reads and which the commit at the
 * end of ProcessSpritesCustom() rebuilds completely (48 bytes of .bss back). */
#define spr_fc (rcproam_vm_edge_pixels)
#define spr_fr (rcproam_vm_edge_pixels+RCP_SPRITE_SLOTS)
#define spr_lc (rcproam_vm_edge_pixels+2u*RCP_SPRITE_SLOTS)
#define spr_lr (rcproam_vm_edge_pixels+3u*RCP_SPRITE_SLOTS)

/* Pass236: GUI overlay. Fixed RAM-tile cells (banner lettering, later HUD
 * text) whose art is copied from the SPI GUI bank instead of flash tiles.
 * Used only in band rows with band sprites off, so the GUI cells are always
 * the first RAM tiles in row-major order and keep their pixels between
 * frames: art is fetched from SPI once (at most RCP_GUI_LOADS_PER_FRAME per
 * frame), and when the banner slides a tile left the surviving cells are just
 * moved down the pool. gui_art[j] = art held by RAM tile j (bit 7: fetch it
 * this frame). */
#define RCP_GUI_MAX 13u
#define RCP_GUI_LOADS_PER_FRAME 4u
#define local_player (rcp_series.local)
RcpCar phys[TEST_CAR_COUNT];
#if RCP_SPRITE_OPACITY
_Static_assert(TEST_SPRITE_MAX_X==208u && TEST_SPRITE_MAX_Y==176u,"assembly car viewport");
void RcpProjectCar(const RcpCar *,uint16_t,uint16_t,uint8_t *);
#define project_car(c,x,y,out) RcpProjectCar(c,x,y,(uint8_t *)(out))
#else
static void project_car(const RcpCar *,uint16_t,uint16_t,TestCar *);
#endif
static uint8_t hud_digit(uint8_t field);
static const uint8_t (*gui_list)[2];
static uint8_t gui_shift, gui_have;
static uint8_t gui_art[RCP_GUI_MAX];

/* bit c = cell (row,c) claimed. Scratch lives in the LAST RAM tile: the pool
 * is free during frame preparation (the raster only reads it during the
 * visible frame) and the masks are consumed before any tile is written. */
#define claim_mask ((uint32_t *)(rcproam_vm_ram_tiles+RCPROAM_VM_RAM_TILES*RCPROAM_VM_TILE_BYTES-RCPROAM_VM_SCAN_ROWS*4u))

/* Lines left before the next fused visible frame starts reading the frame
 * being prepared (VSync flag is raised as the visible frame ends: ~24 bottom
 * blank lines, ~9 VSync lines, then the top blank down to the first render
 * line). Conservative; used to stop blitting before the raster catches up. */
static uint8_t prep_lines_left(void){
    uint8_t sp=sync_pulse;
    uint8_t first=(uint8_t)(SYNC_HSYNC_PULSES-1u-first_render_line);
    if(!sync_phase) return (uint8_t)(SYNC_HSYNC_PULSES-first); /* in VSync */
    if(sp>first) return (uint8_t)(sp-first);                    /* top blank */
    if(sp<=24u) return (uint8_t)(sp+9u+(SYNC_HSYNC_PULSES-first)); /* bottom blank */
    return 0;                                                    /* raster ran */
}

/* Keep the commit plus roughly 44,000 cycles of logic ahead of scanout.
 * Stop only between complete sprites; backgrounds and renderer tables still
 * finish coherently. Override for the deterministic timing comparison. */
#ifndef RCP_SPRITE_LOGIC_RESERVE_LINES
#define RCP_SPRITE_LOGIC_RESERVE_LINES 32u
#endif

#if RCP_SPRITE_OPACITY
/* Coverage, claims, indexing and pixel work now have assembly loops. */
__attribute__((optimize("Os")))
#else
__attribute__((optimize("O2")))
#endif
static void ProcessSpritesCustom(const TestCar *cars){
    const uint8_t map_tile_x=(uint8_t)(rcproam_vm.camera_x_px>>3);
    const uint8_t map_tile_y=(uint8_t)(rcproam_vm.camera_y_px>>3);
    const uint8_t fine_x=rcproam_vm.fine_x;
    const uint8_t fine_y=rcproam_vm.fine_y;
    uint8_t skipped=0;
    RcProAmVmResetRamTiles();

    /* footprints in screen tile cells */
#if defined(__AVR__) && RCP_VM_ASM_BUILDERS && RCP_SPRITE_SLOTS==8 && RCP_CAR_SLOTS==4 && RCPROAM_CAR_W==16
    _Static_assert(sizeof(TestCar)==5 && offsetof(TestCar,visible)==2,"footprint assembly descriptor layout");
    RcpBuildSpriteFootprints((const uint8_t *)cars,fine_x,fine_y);
#else
    for(uint8_t i=0;i<RCP_SPRITE_SLOTS;i++){
        uint8_t left=(uint8_t)(fine_x+cars[i].x);
        uint8_t top=(uint8_t)(fine_y+cars[i].y);
        spr_fr[i]=0xffu;
        if(!cars[i].visible) continue;
        /* Pass232: no sprite blits over a screen band (race banner) unless
         * the band allows them. A sprite touching the band is not drawn. */
        if(!rcproam_vm_band_sprites && (uint8_t)(top>>3)<rcproam_vm_band_rows) continue;
        spr_fc[i]=(uint8_t)(left>>3);
        spr_fr[i]=(uint8_t)(top>>3);
        {
            uint8_t sz=(i>=RCP_CAR_SLOTS)?7u:(uint8_t)(RCPROAM_CAR_W-1u);
            spr_lc[i]=(uint8_t)((left+sz)>>3);
            spr_lr[i]=(uint8_t)((top+sz)>>3);
        }
    }
#endif

#if RCP_SPRITE_OPACITY
    RcpBuildSpriteOpacity((const uint8_t *)cars,fine_x,fine_y);
#endif
    /* claim cells in the alternating order (row bitmasks: O(1) per cell) */
    for(uint8_t r=0;r<RCPROAM_VM_SCAN_ROWS;r++) claim_mask[r]=0;
    mux_phase^=1u;
    {
        uint8_t used=0;
        /* GUI cells claim first: they are always shown */
        if(rcproam_vm_band_rows && !rcproam_vm_band_sprites){
            uint8_t loads=0;
            for(uint8_t k=0;k<gui_n && used<RCP_GUI_MAX;k++){
                uint8_t rc=pgm_read_byte(&gui_list[k][0]);
                uint8_t art=pgm_read_byte(&gui_list[k][1]);
                uint8_t j=used;
                if((uint8_t)(rc&31u)<gui_shift) continue;      /* slid off */
                while(j<gui_have && gui_art[j]!=art) j++;
                if(j<gui_have){
                    if(j!=used) memcpy(RcProAmVmBuildRamTilePtr(used),RcProAmVmBuildRamTilePtr(j),RCPROAM_VM_TILE_BYTES);
                    gui_art[used]=art;
                }else if(loads<RCP_GUI_LOADS_PER_FRAME || gui_n==6u){
                    loads++; gui_art[used]=(uint8_t)(art|0x80u);
                }else continue;                                 /* next frame */
                claim_mask[rc>>5]|=(uint32_t)1u<<((uint8_t)(rc&31u)-gui_shift);
                used++;
            }
        }
        gui_have=used;
        for(uint8_t k=0;k<RCP_SPRITE_SLOTS;k++){
            /* multiplexed slots rotate; particle slots (after them) always
             * claim last, so they only ever use leftover RAM tiles */
            uint8_t i=(k<RCP_CAR_SLOTS && mux_phase)?(uint8_t)(RCP_CAR_SLOTS-1u-k):k;
            uint8_t need=0;
            if(spr_fr[i]==0xffu) continue;
#if defined(__AVR__) && RCP_VM_ASM_BUILDERS
#if RCP_SPRITE_OPACITY
            need=RcpClaimSpriteCells(claim_mask,rcproam_vm_edge_pixels+192u+i*3u,
                    spr_fc[i],spr_fr[i],(uint8_t)(RCPROAM_VM_RAM_TILES-used));
#else
            need=RcpClaimSpriteRect(claim_mask,spr_fc[i],spr_lc[i],
                    spr_fr[i],spr_lr[i],(uint8_t)(RCPROAM_VM_RAM_TILES-used));
#endif
            if(need==0xffu){
#else
            uint32_t span;
            span=(((uint32_t)2u<<(spr_lc[i]-spr_fc[i]))-1u)<<spr_fc[i];
            for(uint8_t r=spr_fr[i];r<=spr_lr[i];r++){
                uint32_t nw=span&~claim_mask[r];
                while(nw){ need++; nw&=nw-1u; }
            }
            if((uint8_t)(used+need)>RCPROAM_VM_RAM_TILES){
#endif
                spr_fr[i]=0xfeu;             /* skipped this frame */
                skipped++;
                continue;
            }
#if !defined(__AVR__) || !RCP_VM_ASM_BUILDERS
            for(uint8_t r=spr_fr[i];r<=spr_lr[i];r++) claim_mask[r]|=span;
#endif
            used=(uint8_t)(used+need);
        }
    }
    rcp_mux_skipped=skipped;

    /* row-major cell list straight from the masks, plus per-row starts */
#if defined(__AVR__) && RCP_VM_ASM_BUILDERS
    RcProAmVmBuildMaskTileList(claim_mask);
#else
    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++){
        uint32_t m=claim_mask[row];
        rcproam_vm_row_start[row]=rcproam_vm_ram_tile_used;
        for(uint8_t c=0;m;c++,m>>=1)
            if(m&1u) rcproam_vm_ram_tile_cell[rcproam_vm_ram_tile_used++]=((uint16_t)row<<8)|c;
    }

    if(rcproam_vm_ram_tile_used){
        rcproam_vm_overlay_first_row=
            (uint8_t)(rcproam_vm_ram_tile_cell[0]>>8);
        rcproam_vm_overlay_row_count=(uint8_t)(
            (uint8_t)(rcproam_vm_ram_tile_cell[
                (uint8_t)(rcproam_vm_ram_tile_used-1u)]>>8)
            - rcproam_vm_overlay_first_row + 1u);
    }else{
        rcproam_vm_overlay_first_row=0;
        rcproam_vm_overlay_row_count=0;
    }
#endif

    /* Deadline guard: if the frame is already this late, show it without
     * sprites rather than risk the raster reading a half-built frame. */
    if(prep_lines_left()<28u){
        rcp_mux_late++;
        gui_have=0;                         /* GUI fetches did not happen */
        rcproam_vm_ram_tile_used=0;
        for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++) rcproam_vm_row_start[row]=0;
        rcproam_vm_overlay_first_row=0; rcproam_vm_overlay_row_count=0;
        RcProAmVmCommitPreparedHeadsFast();
        return;
    }
    RCP_TRACE_STAGE(20);
    init_ram_tile_backgrounds(map_tile_x,map_tile_y,gui_have);
    for(uint8_t j=0;j<gui_have;j++){
        if(gui_art[j]&0x80u){
            gui_art[j]&=0x7fu;
            RcpSpiRead(RCP_GUI_SPI+(uint16_t)gui_art[j]*RCPROAM_VM_TILE_BYTES,RCPROAM_VM_TILE_BYTES,RcProAmVmBuildRamTilePtr(j));
        }
    }

    RCP_TRACE_STAGE(21);
    /* Composite each current car with the Pass222 assembly blitter: packed
     * 4bpp frame + per-car palette + X/Y flip from the 64-step orientation
     * table. No old positions are read or restored. */
    {
        uint8_t loaded_palette=0xffu,loaded_frame=0xffu;
        for(uint8_t car=0;car<RCP_SPRITE_SLOTS;car++){
            if(spr_fr[car]>=0xfeu) continue;     /* hidden or multiplexed out */
            /* Leave time for commit AND logic, rather than drawing every
             * sprite right up to the raster safety margin. */
            /* Keep the local car when it fits the original safe window.
             * Continue in slot order so overlapping cars keep their depth. */
            if(prep_lines_left()<(car==local_player?16u:RCP_SPRITE_LOGIC_RESERVE_LINES)){ rcp_mux_late++; continue; }
            uint8_t left=(uint8_t)(fine_x+cars[car].x);
            uint8_t top=(uint8_t)(fine_y+cars[car].y);
            uint8_t cols=(uint8_t)(spr_lc[car]-spr_fc[car]+1u);
            uint8_t rows=(uint8_t)(spr_lr[car]-spr_fr[car]+1u);
            uint8_t tile_index[9];
            uint8_t o=(uint8_t)(cars[car].orientation&63u);

#if RCP_SPRITE_OPACITY
            RcpSpriteTileIndices(tile_index,spr_fc[car],spr_fr[car],cols,rows);
#else
            for(uint8_t tr=0;tr<rows;tr++){
                uint8_t row=(uint8_t)(spr_fr[car]+tr);
                /* Whole sprite spans were claimed before the row-major list
                 * was built, so adjacent columns have consecutive indices. */
                uint8_t index=find_ram_cell_in_row(row,spr_fc[car]);
                for(uint8_t tc=0;tc<cols;tc++){
                    tile_index[(uint8_t)(tr*cols+tc)]=(uint8_t)(index+tc);
                }
            }
#endif
            if(car>=RCP_CAR_SLOTS){
#if defined(__AVR__) && RCP_VM_ASM_BUILDERS
                /* All cars precede particles. Load the common palette once;
                 * each following badge changes only its dynamic ink entry. */
                if(loaded_palette!=0xfeu){
                    memcpy_P(rcproam_car_palette,particle_pal,16u);
                    loaded_palette=0xfeu;
                }
#endif
                BlitParticle8(cars[car].orientation,tile_index,cols,
                              (uint8_t)(left&7u),(uint8_t)(top&7u),cars[car].palette);
                continue;
            }
            if(cars[car].palette!=loaded_palette){
                loaded_palette=cars[car].palette;
                memcpy_P(rcproam_car_palette,rcproam_car_palette3[loaded_palette],8u);
            }
            if(loaded_frame!=CarOrientationSourceFrame(o)){
                loaded_frame=CarOrientationSourceFrame(o);
                RcpExpandCar3(rcproam_vm_edge_pixels+64u,rcproam_car_frames_lz+pgm_read_word(rcproam_car_frame_offsets+loaded_frame));
            }
            RcpBlitCar4(rcproam_vm_edge_pixels+64u,
                        tile_index,cols,(uint8_t)(left&7u),(uint8_t)(top&7u),
                        (uint8_t)((o>32u?M18_SPRITE_FLIP_X:0u)|((o>16u && o<=48u)?M18_SPRITE_FLIP_Y:0u)));
        }
    }

    RCP_TRACE_STAGE(22);
    RcProAmVmCommitPreparedHeadsFast();
}

static __attribute__((noinline)) void draw_race(TestCar *cars,uint16_t x,uint16_t y){
    for(uint8_t i=0;i<TEST_CAR_COUNT;i++) project_car(&phys[i],x,y,&cars[i]);
    prepare_track_camera(x,y); ProcessSpritesCustom(cars);
}

/* Wait for a NEW VSync edge, not merely a flag left pending by a frame that
 * sprite preparation already overran. With a single scratch buffer this is an
 * important recovery rule: consuming a stale flag would immediately begin a
 * second rebuild without ever regaining a clean frame boundary. If a frame was
 * missed, discard that stale event and intentionally wait for the following
 * one. The result is a dropped frame rather than a self-sustaining corrupt
 * rebuild loop. */
static void WaitFreshVsync(void){
    /* Poll during the old idle window, before committing the next sprite
     * preparation window. Mouse clocks can replace time spent waiting here;
     * the fresh-edge gate still guarantees enough time for preparation. */
    if(ui.screen==RCP_UI_RACE)RcpReadControllers();
    /* Logic can finish just after the raster returns. Reuse that edge only
     * while a complete 55-line preparation window remains; otherwise discard
     * it as before. This avoids needlessly idling an entire extra field. */
    if(ui.screen==RCP_UI_RACE && GetVsyncFlag() && prep_lines_left()>=55u){ClearVsyncFlag();return;}
    ClearVsyncFlag();
    while(!GetVsyncFlag()){ RcpFrontendPump(); }
    ClearVsyncFlag();
}

#if !RCPROAM_ADPCM4
static uint8_t probe_spiram_128k(void){
    SpiRamWriteU8(0,0x0000,0x5a);
    SpiRamWriteU8(1,0x0000,0xa5);
    if(SpiRamReadU8(0,0x0000)!=0x5a) return 0;
    if(SpiRamReadU8(1,0x0000)!=0xa5) return 0;
    return 1;
}
#endif

/* Project a physics car into the 224x192 view. Cars that would cross the
 * view edge are not drawn (no partial-sprite clipping yet). */
#if !RCP_SPRITE_OPACITY
static void project_car(const RcpCar *c,uint16_t cam_x,uint16_t cam_y,TestCar *out){
    int16_t sx=(int16_t)(c->x-8u-cam_x);
    int16_t sy=(int16_t)(c->y-8u-cam_y);
    out->orientation=RcpCarOrientation(c);
    out->visible=(uint8_t)(sx>=0 && sy>=0 &&
                           sx<=(int16_t)TEST_SPRITE_MAX_X && sy<=(int16_t)TEST_SPRITE_MAX_Y);
    out->x=(uint8_t)sx; out->y=(uint8_t)sy;
}
#endif

/* Pass229: three SELECT camera modes. The default preserves Pass226's
 * turn-aware look-ahead; the second mode looks farther ahead; the third
 * smoothly returns to the centered camera.
 * The camera leads the player toward the racing line some distance up the
 * track -- further at speed -- so an approaching corner comes into view
 * early while a strip behind the car stays visible. The lead is eased
 * (1/8 per frame) so the view swings smoothly into turns instead of
 * snapping, and it relaxes back to centred when the car stops or the
 * feature is off. Units: 1/16 px. */
#define CAM_LEAD_MAX_X  56     /* default px: leaves at least 56 px behind */
#define CAM_LEAD_MAX_Y  44     /* default px: of 96 half-height */
#define CAM_LEAD_EXTREME_X 80  /* leaves at least 32 px behind in the 224px view */
#define CAM_LEAD_EXTREME_Y 64  /* leaves at least 32 px behind in the 192px view */
#define CAM_LEAD_SPEED  76u    /* NES speed giving the full lead */
#define CAM_MODE_CENTERED 0u
#define CAM_MODE_DEFAULT  1u
#define CAM_MODE_EXTREME  2u
static uint8_t cam_mode=CAM_MODE_DEFAULT;
static int16_t cam_lead_x, cam_lead_y;

static int16_t clamp16(int16_t v,int16_t lim){ return v>lim?lim:(v<-lim?(int16_t)-lim:v); }

static __attribute__((noinline)) void update_camera_lead(const RcpCar *c,const RcpProgress *pr){
    int16_t tx=0,ty=0;
    if(cam_mode!=CAM_MODE_CENTERED){
        int16_t ax,ay,dx,dy;
        uint16_t adx,ady,len,lead;
        uint8_t extreme=(uint8_t)(cam_mode==CAM_MODE_EXTREME);
        uint8_t ahead=extreme?(uint8_t)(4u+(c->speed>>3)):
                              (uint8_t)(2u+(c->speed>>4));
        uint8_t max_x=extreme?CAM_LEAD_EXTREME_X:CAM_LEAD_MAX_X;
        uint8_t max_y=extreme?CAM_LEAD_EXTREME_Y:CAM_LEAD_MAX_Y;
        RcpLineAhead(pr,ahead,&ax,&ay);
        dx=(int16_t)(ax-(int16_t)c->x); dy=(int16_t)(ay-(int16_t)c->y);
        adx=(uint16_t)(dx<0?-dx:dx); ady=(uint16_t)(dy<0?-dy:dy);
        len=(adx>ady)?(uint16_t)(adx+(ady>>1)):(uint16_t)(ady+(adx>>1));
        lead=(uint16_t)(((uint16_t)(c->speed>CAM_LEAD_SPEED?CAM_LEAD_SPEED:c->speed)*max_x)/CAM_LEAD_SPEED);
        if(len>8u && lead){
            /* target lead in 1/16 px along the direction to the line point */
            int16_t scale=(int16_t)((lead<<8)/len);
            /* len >= max(|dx|,|dy|), so each product is bounded by
             * lead*256 <= 20480 and fits signed 16 bits. */
            tx=clamp16((int16_t)((dx*scale)>>4),max_x*16);
            ty=clamp16((int16_t)((dy*scale)>>4),max_y*16);
        }
    }
    cam_lead_x=(int16_t)(cam_lead_x+((int16_t)(tx-cam_lead_x)>>3));
    cam_lead_y=(int16_t)(cam_lead_y+((int16_t)(ty-cam_lead_y)>>3));
}

static uint16_t lead_pos(uint16_t p,int16_t lead16){
    int16_t v=(int16_t)((int16_t)p+(lead16>>4));
    return (uint16_t)(v<0?0:v);
}

static uint16_t follow(uint16_t p,uint16_t half,uint16_t max){
    if(p<=half) return 0;
    p=(uint16_t)(p-half);
    return p>max?max:p;
}

static void place_on_grid(RcpCar *car,uint8_t i){
    RcpGrid grid;
    RcpTrackGrid(i,&grid);
    RcpCarInit(car,grid.x,grid.y,grid.heading);
}

/* Pass225: race state. race_prog[] for every car (player = 0); race_ai[]
 * drives cars 1..3 (personalities steady / hothead / smooth). */
RcpProgress race_prog[TEST_CAR_COUNT];
RcpResults results;
#include "assets/ai_line.h"
_Static_assert(sizeof(RcpProgress)==2 && RCP_LINE_N<256u,"positions_sort reads RcpProgress as lap*256+wp");
static RcpAi race_ai[TEST_CAR_COUNT-1u
#ifdef RCP_TEST_PLAYER_AI
    +1u
#endif
];

/* Pass237: race positions. race_order[k] = car in position k+1. One bubble
 * pass per frame swaps a pair only when the car behind is two racing-line
 * points ahead (lap*256+point), so side-by-side cars do not flicker between
 * places. Each swap flashes a badge with the new
 * position over both cars for POS_FLASH_FRAMES (1 frame on, 1 off): green
 * ink when a place was gained, red when lost. */
#define POS_FLASH_FRAMES 64u
#define POS_GAINED 0x80u
#define POS_INK_GAINED 0x38u    /* bright green (BBGGGRRR) */
#define POS_INK_LOST   0x07u    /* bright red */
static uint8_t race_order[TEST_CAR_COUNT];
static uint8_t pos_flash[TEST_CAR_COUNT];   /* frames left | POS_GAINED */
static RcpRaceFeedback feedback;
RcpCar phys[TEST_CAR_COUNT];
static uint8_t hud_speed;
static uint8_t hud_digit(uint8_t field){
    uint8_t value=hud_speed;
    if(field==0){ value=0;while(race_order[value]!=local_player) value++; return value+1u; }
    if(field==1) return feedback.lap;
    if(field==2) return value>=100u;
    if(field==3) value/=10u;
    return value%10u;
}

/* The HUD streams ROM glyph IDs, never compositor tiles. Reuse three unused
 * GUI cache bytes to write only changed position, lap and speed values. */
static void hud_update(void){
    uint8_t digits[3];
    digits[0]=hud_digit(0);
    if(gui_art[0]!=digits[0]){gui_art[0]=digits[0];RcpSpiWrite(RCP_BANNER_SPI+3u,1,digits);}
    digits[0]=hud_digit(1);
    if(gui_art[1]!=digits[0]){gui_art[1]=digits[0];RcpSpiWrite(RCP_BANNER_SPI+10u,1,digits);}
    if(gui_art[2]!=hud_speed){
        gui_art[2]=hud_speed;
        for(uint8_t i=0;i<3;i++)digits[i]=hud_digit(i+2u);
        RcpSpiWrite(RCP_BANNER_SPI+18u,3,digits);
    }
}

/* Bubble/gnome pass over race_order. flash=0 (race start): sort fully, no
 * badges. flash=1 (racing): at most one swap per pair per frame, flashing. */
static __attribute__((noinline)) void positions_sort(uint8_t flash){
    /* RcpProgress is {wp, lap}: read as a little-endian word it is
     * lap*256+wp, which orders like lap*RCP_LINE_N+wp (RCP_LINE_N < 256). */
    const uint16_t *v=(const uint16_t *)race_prog;
    for(uint8_t k=0;k+1u<TEST_CAR_COUNT;k++){
        uint8_t a=race_order[k], b=race_order[k+1u];
        /* racing: the car behind must lead by 2+ line points (~20 px), so
         * waypoint jitter between side-by-side cars does not swap them */
        if(v[b]>(uint16_t)(v[a]+flash)){
            race_order[k]=b; race_order[k+1u]=a;
            if(flash){
                pos_flash[b]=(uint8_t)(POS_FLASH_FRAMES|POS_GAINED);
                pos_flash[a]=POS_FLASH_FRAMES;
                k++;
            }else k=(uint8_t)(k-2u);             /* step back (wraps to -1) */
        }
    }
}

static void positions_init(void){
    for(uint8_t i=0;i<TEST_CAR_COUNT;i++){ race_order[i]=i; pos_flash[i]=0; }
    positions_sort(0);
}

static void positions_update(void){
    positions_sort(feedback.warmup==0u);
    for(uint8_t i=0;i<TEST_CAR_COUNT;i++)
        if(pos_flash[i]&0x7fu) pos_flash[i]--;
        else pos_flash[i]=0;
}

#ifdef RCP_BADGE_SLOT0
/* Rear-wheel offsets for eight NES heading octants. Y is X advanced by six
 * octants; the short table avoids a full movement-vector calculation. */
static const int8_t dust_offset[8] PROGMEM={0,11,15,11,0,-11,-15,-11};
/* Badge sprites (slots RCP_BADGE_SLOT0+car): the car's new position,
 * centred over it, shown on even frames only while flashing. */
static __attribute__((noinline)) void badges_step(TestCar *slots,uint8_t frame){
    for(uint8_t k=0;k<TEST_CAR_COUNT;k++){
        uint8_t i=race_order[k];
        TestCar *b=&slots[RCP_BADGE_SLOT0+i];
        const RcpCar *c=&phys[i];
        if(!(pos_flash[i]&0x7fu) && slots[i].visible && c->speed>=32u &&
           ((c->surf_left|c->surf_right)&RCP_SURF_SAND)){
            /* Borrow the badge descriptor for an animated rear-wheel puff.
             * No additional slots, world-particle state or RAM tiles reserved. */
            uint8_t puff=(frame>>3)&3u;
            b->visible=0;
            if(puff==3u) continue;
            uint8_t a=(uint8_t)(c->heading+16u)>>5;
            /* Visible cars are clipped to x<=208/y<=176; a negative rear
             * offset wraps above 240, which these unsigned bounds reject. */
            uint8_t x=slots[i].x+4+(int8_t)pgm_read_byte(dust_offset+a);
            uint8_t y=slots[i].y+4+(int8_t)pgm_read_byte(dust_offset+((a+6u)&7u));
            if(x<=RCPROAM_VM_VISIBLE_W_PX-8u && y<=RCPROAM_VM_VISIBLE_H_PX-8u){
                b->x=x;b->y=y;b->orientation=puff;b->palette=0;b->visible=1;
            }
            continue;
        }
        b->visible=(uint8_t)((pos_flash[i]&0x7fu) && !(frame&1u) && slots[i].visible);
        b->x=(uint8_t)(slots[i].x+4u); b->y=(uint8_t)(slots[i].y+4u);
        b->orientation=(uint8_t)(RCP_PFRAME_POS1+k);
        b->palette=(pos_flash[i]&POS_GAINED)?POS_INK_GAINED:POS_INK_LOST;
    }
}
#endif

/* Pass235: particle effects (dust from hard power slides; flying tires for
 * wrecks later). World-space, short-lived, drawn in the particle sprite
 * slots so they only appear when RAM tiles are left over. */
#if RCP_PARTICLE_SLOTS>0
typedef struct {
    uint16_t x,y;          /* world pixels (centre) */
    int8_t   vx,vy;        /* 1/8 px per frame */
    uint8_t  life;         /* frames left, 0 = free */
    uint8_t  type;         /* RCP_PFRAME_DUST0 / RCP_PFRAME_TIRE */
} RcpParticle;
static RcpParticle particles[RCP_PARTICLE_SLOTS];
#define DUST_LIFE 24u

static void particle_spawn(uint16_t x,uint16_t y,int8_t vx,int8_t vy,uint8_t type,uint8_t life){
    for(uint8_t i=0;i<RCP_PARTICLE_SLOTS;i++){
        if(particles[i].life) continue;
        particles[i].x=x; particles[i].y=y; particles[i].vx=vx; particles[i].vy=vy;
        particles[i].type=type; particles[i].life=life;
        return;
    }
}

/* An especially hard power slide -- slip pinned at its speed/2 limit at
 * speed for 1/3 s -- kicks up a dust cloud behind the car, and a second one
 * if the slide is still held 12 frames later. Normal cornering slides (the
 * NES model turns by sliding) never get that far, so dust stays special. */
static uint8_t slide_frames[TEST_CAR_COUNT];
static void dust_from_slides(const RcpCar *phys){
    for(uint8_t i=0;i<TEST_CAR_COUNT;i++){
        const RcpCar *c=&phys[i];
        uint8_t as=(uint8_t)(c->slip<0?-c->slip:c->slip);
        uint8_t lim=(uint8_t)(c->speed>>1);
        if(c->speed>=52u && as+2u>=lim){
            if(slide_frames[i]<255u) slide_frames[i]++;
        }else if(as+8u<lim || c->speed<40u) slide_frames[i]=0;
        if(slide_frames[i]==20u || slide_frames[i]==32u){
            int8_t fx,fy;
            RcpPolar(c->heading,&fx,&fy);           /* |f| ~ 127 */
            particle_spawn((uint16_t)(c->x-(fx>>4)),(uint16_t)(c->y-(fy>>4)),
                           (int8_t)(-(fx>>5)),(int8_t)(-(fy>>5)),RCP_PFRAME_DUST0,DUST_LIFE);
        }
    }
}

static void particles_step(uint16_t cam_x,uint16_t cam_y,TestCar *slots){
    for(uint8_t i=0;i<RCP_PARTICLE_SLOTS;i++){
        RcpParticle *p=&particles[i];
        TestCar *s=&slots[RCP_MUX_SLOTS+i];
        s->visible=0;
        if(!p->life) continue;
        p->life--;
        /* 1/8 px velocity, decaying: dust settles, tires roll out */
        if(!(p->life&7u)){ p->x=(uint16_t)(p->x+(p->vx>>3)); p->y=(uint16_t)(p->y+(p->vy>>3)); }
        if(!(p->life&3u)){ p->vx=(int8_t)(p->vx-(p->vx>>2)); p->vy=(int8_t)(p->vy-(p->vy>>2)); }
        if(p->type==RCP_PFRAME_TIRE) s->orientation=RCP_PFRAME_TIRE;
        else s->orientation=(uint8_t)(p->life>DUST_LIFE-6u?0u:(p->life>DUST_LIFE-14u?1u:2u));
        {
            int16_t sx=(int16_t)(p->x-4u-cam_x), sy=(int16_t)(p->y-4u-cam_y);
            if(sx<0 || sy<0 || sx>(int16_t)(RCPROAM_VM_VISIBLE_W_PX-8u) || sy>(int16_t)(RCPROAM_VM_VISIBLE_H_PX-8u)) continue;
            s->x=(uint8_t)sx; s->y=(uint8_t)sy; s->visible=1u;
        }
    }
}
#endif

/* Pass232: race start sequence.
 *   COUNTDOWN  READY (1 s, red) -> SET (2 s, red+amber) -> GO (green):
 *              cars held on the grid, camera locked tile-aligned so the
 *              banner band is pixel-exact.
 *   GO         cars released; after 0.5 s the banner slides off to the left
 *              one tile per frame (28 frames) while the track copy behind it
 *              scrolls in, then the band is switched off and the camera is
 *              handed back to the follow/look-ahead logic without a jump.
 *   ON         normal racing. */
#define RACE_COUNTDOWN 0u
#define RACE_GO        1u
#define RACE_ON        2u
#define RACE_LAP       3u
#define RACE_FINISHED  4u
#define RACE_FLYBY     255u
#define RACE_READY_FRAMES 60u
#define RACE_SET_FRAMES   120u
#define RACE_GO_HOLD      30u
static uint8_t  race_phase, race_timer;
static uint16_t cam_lock_x, cam_lock_y;
static RcpOnline net;
RcpFrontend ui={RCP_UI_TITLE,0,RCP_MODE_SOLO,0,CAM_MODE_DEFAULT,1,0};
uint8_t human_mask=1;
static __attribute__((noinline)) void init_race_ai(void){
    uint8_t ai=0;
    for(uint8_t i=0;i<4;i++)if(!(human_mask&(1u<<i)) && ai<3)RcpAiInit(&race_ai[ai++],i?i-1u:2u);
}
void Rcf1NetHumans(uint8_t mask){if(mask!=human_mask){human_mask=mask;init_race_ai();}}
__attribute__((noinline)) uint8_t Rcf1NetOwned(uint8_t car){return ui.mode!=RCP_MODE_NET || (RcpOnlineOwned(&net)&(1u<<car));}
void RcpFrontendPump(void){ if(ui.mode==RCP_MODE_NET) RcpOnlineService(&net); }
static void menu_draw(void){
    /* Menu construction pumps UART. A CONFIG received inside the draw may
     * change screens: render a stable view and preserve any new dirty flags. */
    RcpFrontend view=ui;
    ui.dirty=0;
    if(!(view.dirty&RCP_UI_DIRTY_FULL)){
        RcpFrontendUpdate(&view);
    }else{
    RcProAmVmSetReady(0);
    rcproam_vm_analysis=0; RcProAmVmSetFlashTilesBase((uint16_t)(uintptr_t)rcproam_track_tiles);
    RcpTrackSelect(RcpSeriesTrack(view.track));
    RcProAmVmSetMap(rcp_track_base,TRACK_MAP_W,TRACK_MAP_H);
    RcpFrontendDraw(&view); camera_heads_valid=0;
    prepare_track_camera(0,0); RcProAmVmCommitPreparedHeadsFast();
    RcProAmVmSetReady(1);
    }
}
static void menu_screen(uint8_t screen){ ui.screen=screen; ui.cursor=0; ui.dirty=1; }
static uint8_t cycle3(uint8_t value,uint8_t reverse){
    return reverse?(value?value-1u:2u):(value==2u?0u:value+1u);
}
static uint8_t pad_input(uint16_t pad){
    return ((pad&BTN_LEFT)?RCP_IN_LEFT:0)|((pad&BTN_RIGHT)?RCP_IN_RIGHT:0)|
           ((pad&BTN_B)?RCP_IN_THROTTLE:0);
}
static void menu_leave(void){
    if(ui.mode==RCP_MODE_NET) RcpOnlineLeave(&net); else RcpLinkUartStop();
    memset(&rcp_series,0,sizeof rcp_series);
    memset(results.points,0,sizeof results.points);
#if RCPROAM_ADPCM4
    M18AudioPlayMusic(0u);
#endif
    ui.mode=RCP_MODE_SOLO; menu_screen(RCP_UI_TITLE);
}
static uint8_t transport_tick(uint8_t input,uint8_t *inputs){
    if(ui.mode==RCP_MODE_NET){
        RcpOnlineService(&net); uint8_t tick=RcpOnlineTick(&net,input,inputs);
        return tick?RCP_LINK_FRAME:RCP_LINK_WAIT;
    }

    inputs[0]=input; return RCP_LINK_FRAME;
}

static uint16_t follow(uint16_t p,uint16_t half,uint16_t max);

/* Pass236: show the banner lettering for a state (or none: state>=STATES). */
static void gui_banner(uint8_t state){
    if(state==RCP_BANNER_HUD)memset(gui_art,255,3);
    if(state>=RCP_BANNER_STATES){ gui_n=0; return; }
    uint8_t a=pgm_read_byte(&rcp_banner_gui_ofs[state]);
    gui_list=&rcp_banner_gui[a];
    gui_n=(uint8_t)(pgm_read_byte(&rcp_banner_gui_ofs[state+1u])-a);
    gui_shift=0;
}

static __attribute__((noinline)) void race_banner(uint8_t state,uint8_t rows){
    RcpBannerSetState(state);gui_banner(state);
    rcproam_vm_band_addr=RCP_BANNER_SPI;rcproam_vm_band_rows=rows;camera_heads_valid=0;
}
void Rcf1NetCountdown(uint8_t seconds){race_banner(seconds?(uint8_t)(RCP_BANNER_REJOIN+seconds-1u):RCP_BANNER_HUD,1);}

static void race_start(RcpCar *phys){
    rcproam_vm_analysis=0;
    hud_speed=0;
    RcpResultsStart(&results);
#ifdef RCP_TEST_PLAYER_AI
    RcpAiInit(&race_ai[3],2u);
#endif
    RcpAiSeed(ui.mode==RCP_MODE_NET?(uint16_t)(0xAC00u|net.seed):0xACE1u);
    for(uint8_t i=0;i<TEST_CAR_COUNT;i++){
        place_on_grid(&phys[i],i);
        RcpProgressInit(&race_prog[i],&phys[i]);
    }
    init_race_ai();
    race_phase=RACE_FLYBY; race_timer=0;
#if RCP_PARTICLE_SLOTS>0
    for(uint8_t i=0;i<RCP_PARTICLE_SLOTS;i++) particles[i].life=0;
#endif
    positions_init();
    RcpRaceFeedbackInit(&feedback);
    cam_lead_x=0; cam_lead_y=0;
    cam_lock_x=(uint16_t)(follow(phys[local_player].x,RCPROAM_VM_VISIBLE_W_PX/2u,
                     (uint16_t)(TRACK_MAP_W*8u-RCPROAM_VM_VISIBLE_W_PX))&~7u);
    cam_lock_y=(uint16_t)(follow(phys[local_player].y,RCPROAM_VM_VISIBLE_H_PX/2u,
                     (uint16_t)(TRACK_MAP_H*8u-RCPROAM_VM_VISIBLE_H_PX))&~7u);
    RcpBannerCompose((uint8_t)(cam_lock_x>>3),(uint8_t)(cam_lock_y>>3),RCP_BANNER_READY);
    gui_have=0;                       /* RAM tiles were reused (menu, last race) */
    gui_n=0;
    rcproam_vm_band_addr=RCP_BANNER_SPI;
    rcproam_vm_band_stride=RCP_BANNER_STRIDE;
    rcproam_vm_band_sprites=0;
    rcproam_vm_band_rows=0;
    camera_heads_valid=0u;
    M18AudioPlayMusic(0u);
}

/* One canonical driving pass, shared by visible racing and the solo
 * black-screen finish simulation. Finished cars stay parked. */
static __attribute__((noinline)) void drive_cars(RcpCar *phys,const uint8_t *inputs,uint8_t go,uint8_t frame){
    uint8_t ai=0;
    uint8_t owned=ui.mode==RCP_MODE_NET?RcpOnlineOwned(&net):15u;
    int16_t player_value=RcpProgressValue(&race_prog[0]);
    for(uint8_t i=0;i<TEST_CAR_COUNT;i++){
        uint8_t in=0;
        RCP_TRACE_STAGE(40u+i);
#ifdef RCP_TEST_PLAYER_AI
        if(i==0) in=go?RcpAiDrive(&race_ai[3],phys,race_prog,0,TEST_CAR_COUNT,player_value):0;
        else
#endif
        if(human_mask&(1u<<i)){ if(go && inputs) in=inputs[i]&7u; }
        else{
#ifndef RCP_TEST_NOAI
            if(go && (owned&(1u<<i)) && !(results.done&(1u<<i))) in=RcpAiDrive(&race_ai[ai],phys,race_prog,i,TEST_CAR_COUNT,player_value);
#endif
            ai++;
        }
        RCP_TRACE_STAGE(50u+i);
        if((owned&(1u<<i)) && !(results.done&(1u<<i))) RcpCarUpdate(&phys[i],&rcp_series.car[i],in,frame);
        RCP_TRACE_STAGE(60u+i);
    }
    /* One bounded drain after the driving pass, plus the pre-input drain and
     * idle-window pumping. Applying remote snapshots between individual cars
     * needlessly repeats UART work and changes contact geometry mid-step. */
    RcpFrontendPump();
}
static void finish_simulate(RcpCar *phys,uint8_t frame){
    uint8_t hit;
    drive_cars(phys,0,1,frame);
    RcpCarsCollide(phys,4,&hit);
    for(uint8_t i=0;i<4;i++) if(Rcf1NetOwned(i) && !(results.done&(1u<<i))) RcpProgressUpdate(&race_prog[i],&phys[i]);
    positions_sort(0); RcpResultsStep(&results,race_prog,race_order,(uint8_t)(human_mask|(ui.mode==RCP_MODE_NET?128u:0u)));
}

/* One frame of the start sequence; returns nonzero once cars may drive. */
static uint8_t race_tick(const RcpCar *player){
    if(race_phase==RACE_FLYBY){
        if(++race_timer<RCP_LINE_N) return 0;
        race_phase=RACE_COUNTDOWN; race_timer=0;
        rcproam_vm_band_rows=RCP_BANNER_ROWS;
        gui_banner(RCP_BANNER_READY); camera_heads_valid=0;
        M18AudioPlayCue(M18_AUDIO_SFX_COUNTDOWN); if(ui.mode!=RCP_MODE_NET)ClearVsyncCounter();
        return 0;
    }
    if(race_phase==RACE_LAP && !feedback.notice){
        race_banner(RCP_BANNER_HUD,1);
        race_phase=RACE_ON;
    }
    if(race_phase==RACE_COUNTDOWN){
        /* Solo lights follow audio time; network cars use shared logic ticks. */
        uint8_t elapsed=ui.mode==RCP_MODE_SOLO?(uint8_t)GetVsyncCounter():(uint8_t)(race_timer+1u);
        if(race_timer<RACE_READY_FRAMES && elapsed>=RACE_READY_FRAMES){ race_banner(RCP_BANNER_SET,RCP_BANNER_ROWS); }
        race_timer=elapsed;
        if(elapsed>=RACE_READY_FRAMES+RACE_SET_FRAMES){
            race_banner(RCP_BANNER_GO,RCP_BANNER_ROWS);
            race_phase=RACE_GO; race_timer=0;
        }
        return 0;
    }
    if(race_phase==RACE_GO){
        if(race_timer<RACE_GO_HOLD) race_timer++;
        else if(rcproam_vm_band_addr<RCP_BANNER_SPI+RCP_BANNER_COLS){
            rcproam_vm_band_addr++;               /* slide one tile left */
            gui_shift++;                          /* lettering slides with it */
            camera_heads_valid=0u;
        }else{
            /* band now shows exactly the track: drop it and hand the camera
             * back with the lead set so the view does not jump */
            race_banner(RCP_BANNER_HUD,1);
            cam_lead_x=(int16_t)(((int16_t)(cam_lock_x+RCPROAM_VM_VISIBLE_W_PX/2u)-(int16_t)player->x)*16);
            cam_lead_y=(int16_t)(((int16_t)(cam_lock_y+RCPROAM_VM_VISIBLE_H_PX/2u)-(int16_t)player->y)*16);
            race_phase=RACE_ON; M18AudioPlayMusic(1u);
        }
    }
    return 1;
}

__attribute__((optimize("Os","no-tree-loop-optimize"))) int main(void){
    UZENET_ROM_IDENTITY_KEEP(rcf1_release_metadata);
    /* Pass235: sprite slots; 0..3 are the cars, the rest start hidden. */
    static TestCar cars[RCP_SPRITE_SLOTS]={
        { 0,0,0,0, RCPROAM_CAR_PALETTE_RED },
        { 0,0,0,0, RCPROAM_CAR_PALETTE_GREEN },
        { 0,0,0,0, RCPROAM_CAR_PALETTE_BLUE },
        { 0,0,0,0, RCPROAM_CAR_PALETTE_WHITE }
    };
    uint8_t frame=0;
    uint8_t was_skidding=0;
    uint16_t camera_x;
    uint16_t camera_y;
    const uint16_t max_x=(uint16_t)(TRACK_MAP_W*8u-RCPROAM_VM_VISIBLE_W_PX);
    const uint16_t max_y=(uint16_t)(TRACK_MAP_H*8u-RCPROAM_VM_VISIBLE_H_PX);

    RcProAmVmSetReady(0);
    prepare_shared_spi_bus();

#if RCPROAM_ADPCM4
    /* BL5 initializes SD at full height; the loader then shows one progress line. */
    {
        EmulatorHint(EMU_HINT_SPEED,1);
        uint8_t audio_load=M18AudioLoadBegin();
        while(audio_load==M18_AUDIO_LOAD_BUSY)
            audio_load=M18AudioLoadStep();
        EmulatorHint(EMU_HINT_SPEED,0);
        if(audio_load!=M18_AUDIO_LOAD_OK){
            RcProAmVmSetDiagnostic((uint8_t)(0xe0u+(audio_load&0x1fu)));
            for(;;){ asm volatile("nop"); }
        }
        SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
    }
#else
    if(!probe_spiram_128k()){
        RcProAmVmSetDiagnostic(0x07);
        for(;;){ asm volatile("nop"); }
    }
#endif

    if(!RcProAmVmSetMap(rcp_track_base,TRACK_MAP_W,TRACK_MAP_H)){
        RcProAmVmSetDiagnostic(0x38);
        for(;;){ asm volatile("nop"); }
    }

    /* The selected map and AI route were loaded from the SD catalog. */
    RcProAmVmSetFlashTilesBase((uint16_t)(uintptr_t)rcproam_track_tiles);
    RcpLinkUartStop();
    camera_x=0; camera_y=0;
#if RCPROAM_ADPCM4
    /* Fused ADPCM: initialize only compact predictor/refill state. The scanline
     * mixer fetches and decodes incrementally during HSync; no PCM bank exists. */
    M18AudioPlayMusic(0u);
#endif
#ifdef RCP_TEST_PLAYER_AI
    /* Preserve the existing unattended driving diagnostic. */
    race_start(phys); camera_x=cam_lock_x; camera_y=cam_lock_y;
    for(uint8_t i=0;i<TEST_CAR_COUNT;i++) project_car(&phys[i],camera_x,camera_y,&cars[i]);
    prepare_track_camera(camera_x,camera_y); ProcessSpritesCustom(cars);
    ui.screen=RCP_UI_RACE; ui.dirty=0;
#else
    menu_draw();
#endif
    RcProAmVmSetDiagnostic(0);
    RcProAmVmSetReady(1);

    {
        uint16_t prev_pad=0;
    for(;;){
        uint16_t pad;

        /* Synchronize ONCE at the start of the preparation window. The frame
         * that was already prepared above has just finished displaying. */
        WaitFreshVsync();

        if(ui.mode==RCP_MODE_NET && net.stage==RCP_NET_ERROR && ui.screen!=RCP_UI_ERROR){
            menu_screen(RCP_UI_ERROR);menu_draw();continue;
        }
        if(ui.screen==RCP_UI_CAR){
            if(ui.mode==RCP_MODE_NET){human_mask=net.mask;}
            RcpReadControllers(); pad=ReadJoypad(0);
            uint16_t pressed=pad&~prev_pad;
            uint8_t input=0,inputs[4]={0,0,0,0},tick=1;
            if(pressed&BTN_B){ menu_leave(); menu_draw(); prev_pad=pad; continue; }
            if(pressed&(BTN_UP|BTN_DOWN)){
                ui.cursor=cycle3(ui.cursor,(uint8_t)((pressed&BTN_DOWN)==0)); ui.dirty|=RCP_UI_DIRTY_CURSOR;
            }
            if(pressed&BTN_A) input=(uint8_t)(32u<<ui.cursor);
            else if(pressed&BTN_START) input=RCP_SETUP_READY;
            tick=(uint8_t)(transport_tick(input,inputs)==RCP_LINK_FRAME);
            if(tick) for(uint8_t i=0;i<4u;i++) if(RcpSeriesApply(i,inputs[i]) && i==rcp_series.local) ui.dirty|=RCP_UI_DIRTY_DATA;
            if(rcp_series.ready==15u && (ui.mode!=RCP_MODE_NET || RcpOnlineLoaded(&net))){
                RcProAmVmSetReady(0); RcpAiSetDifficulty(ui.difficulty); cam_mode=ui.camera;
                RcpTrackSelect(RcpSeriesTrack(ui.track)); RcProAmVmSetMap(rcp_track_base,TRACK_MAP_W,TRACK_MAP_H);
                race_start(phys); frame=0; was_skidding=0;
                camera_x=cam_lock_x; camera_y=cam_lock_y;
                draw_race(cars,camera_x,camera_y);
                ui.screen=RCP_UI_RACE; ui.dirty=0; RcProAmVmSetReady(1);
            }else if(ui.dirty) menu_draw();
            prev_pad=pad; continue;
        }

        if(ui.screen==RCP_UI_PAUSE){
            if(ui.mode==RCP_MODE_NET && results.clock<65535u)results.clock++;
            RcpReadControllers(); pad=ReadJoypad(0);
            uint16_t pressed=pad&~prev_pad;
            if(pressed&(BTN_UP|BTN_DOWN)){ ui.cursor^=1u; ui.dirty|=RCP_UI_DIRTY_CURSOR; }
            RcpFrontendPump();
            if(pressed&(BTN_A|BTN_START|BTN_B)){
                if(!(pressed&BTN_B) && ui.cursor){ menu_leave(); menu_draw(); }
                else{
                    rcproam_vm_analysis=0; rcproam_vm_band_sprites=0;gui_have=0;
                    RcProAmVmSetFlashTilesBase((uint16_t)(uintptr_t)rcproam_track_tiles);
                    race_banner(RCP_BANNER_HUD,1);
                    draw_race(cars,camera_x,camera_y);
                    menu_screen(RCP_UI_RACE);ui.dirty=0;
                }
            }
            if(ui.screen==RCP_UI_PAUSE && ui.dirty) menu_draw();
            prev_pad=pad;continue;
        }

        if(ui.screen==RCP_UI_ANALYSIS || ui.screen==RCP_UI_POSTMENU){
            RcpReadControllers(); pad=ReadJoypad(0);
            uint16_t pressed=pad&~prev_pad;
            if(ui.screen==RCP_UI_ANALYSIS){
                if(ui.mode==RCP_MODE_NET && (pressed&BTN_SELECT)){ui.cursor^=1u;ui.dirty=1;}
                if(pressed&(BTN_A|BTN_START|BTN_B)){menu_screen(RCP_UI_POSTMENU);menu_draw();}
                else{ RcpAnalysisDraw(&results,frame++,ui.dirty); ui.dirty=0; }
            }else{
                if(pressed&(BTN_UP|BTN_DOWN)){ui.cursor^=1u;ui.dirty|=RCP_UI_DIRTY_CURSOR;}
                if(pressed&BTN_B)menu_screen(RCP_UI_ANALYSIS);
                else if((pressed&(BTN_A|BTN_START)) &&
                   (ui.cursor || ui.mode!=RCP_MODE_NET || (RcpOnlineHost(&net) && !net.phase))){
                    uint8_t quit=ui.cursor;
                    if(!quit && (ui.track&RCP_GP_FLAG) && rcp_series.round<2u){
                        rcp_series.round++; if(ui.mode==RCP_MODE_NET)human_mask=net.mask;
                        RcpSeriesTune(human_mask);
                        if(ui.mode==RCP_MODE_NET){RcpOnlineRound(&net,rcp_series.round);net.track=ui.track;RcpOnlineReady(&net,ui.difficulty);}
                        menu_screen(RCP_UI_CAR);
                    }else if(ui.mode==RCP_MODE_NET && !quit){net.stage=RCP_NET_LOBBY;menu_screen(RCP_UI_SETUP);}
                    else{ menu_leave(); if(!quit) menu_screen(RCP_UI_SETUP); }
                    menu_draw();
                }
                if(ui.dirty && ui.screen==RCP_UI_POSTMENU)menu_draw();
            }
            prev_pad=pad; continue;
        }
        if(race_phase==RACE_FINISHED && ui.screen==RCP_UI_RACE){
            if(!race_timer){
                prepare_track_camera(camera_x,camera_y); ProcessSpritesCustom(cars);
                race_timer=1;
            }
            if(!M18AudioSfxBusy()){
                /* Hold the crossing image until the cue ends, then give the
                 * solo finish simulation the full field outside sync/audio. */
                RcProAmVmSetReady(0);
                SetRenderingParameters(FIRST_RENDER_LINE,0);
                if(ui.mode==RCP_MODE_SOLO)
                    while(!results.complete) finish_simulate(phys,frame++);
                RcpResultsFinish(&results,race_order);
                RcpSeriesAward(&results,ui.track);
                M18AudioPlayMusic(0u);
                SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
                ui.screen=RCP_UI_ANALYSIS;ui.cursor=(ui.mode==RCP_MODE_NET);ui.dirty=0; frame=0;
                RcpAnalysisDraw(&results,frame,1);
            }
            continue;
        }

        if(ui.screen!=RCP_UI_RACE){
            RcpReadControllers(); pad=ReadJoypad(0);
            uint16_t pressed=pad&~prev_pad;
            uint8_t start=0, unused[4];
            if(ui.mode==RCP_MODE_NET){
                RcpOnlineService(&net);
                if(net.stage<RCP_NET_PLAY) RcpOnlineTick(&net,0,unused);
                if(net.stage==RCP_NET_ERROR && ui.screen!=RCP_UI_ERROR) menu_screen(RCP_UI_ERROR);
                else if(ui.screen==RCP_UI_WAIT){
                    uint8_t state=RcpOnlineWaitState(&net);
                    uint8_t can_start=(uint8_t)(state==1u);
                    if(ui.cursor!=state){ui.cursor=state;ui.dirty|=RCP_UI_DIRTY_DATA;}
                    if(can_start && (pressed&BTN_START)){menu_screen(RCP_UI_SETUP);pressed&=(uint16_t)~BTN_START;}
                }
                        }
            if(pressed&BTN_B){
                if(ui.screen==RCP_UI_PREVIEW) menu_screen(RCP_UI_SETUP);
                else menu_leave();
                start=0;
            }else if(ui.screen==RCP_UI_TITLE){
                if(pressed&(BTN_UP|BTN_DOWN)){ ui.cursor^=1u; ui.dirty=2; }
                if(pressed&(BTN_A|BTN_START)){
                    if(ui.cursor){
#if UART
                        ui.mode=RCP_MODE_NET; RcpOnlineBegin(&net,4u);
                        menu_screen(RCP_UI_WAIT);
#else
                        menu_screen(RCP_UI_ERROR);
#endif
                    }else { ui.mode=RCP_MODE_SOLO; menu_screen(RCP_UI_SETUP); }
                }
            }else if(ui.screen==RCP_UI_SETUP){
                if(pressed&BTN_DOWN){ ui.cursor=(uint8_t)((ui.cursor+1u)&3u); ui.dirty|=RCP_UI_DIRTY_CURSOR; }
                if(pressed&BTN_UP){ ui.cursor=(uint8_t)((ui.cursor+3u)&3u); ui.dirty|=RCP_UI_DIRTY_CURSOR; }
                if(pressed&(BTN_LEFT|BTN_RIGHT)){
                    uint8_t reverse=!(pressed&BTN_RIGHT);
                    if(ui.cursor==0 && ui.mode!=RCP_MODE_NET){
#if UART
                        ui.mode=RCP_MODE_SOLO;
#else
                        ui.mode=RCP_MODE_SOLO;
#endif
                    }else if(ui.cursor==1) ui.difficulty=cycle3(ui.difficulty,reverse);
                    else if(ui.cursor==2) ui.camera=cycle3(ui.camera,reverse);
                    else if(ui.cursor==3) ui.track=(ui.track&RCP_GP_FLAG)?0u:RCP_GP_FLAG;
                    ui.dirty|=RCP_UI_DIRTY_DATA;
                }
                if(pressed&(BTN_A|BTN_START)){ rcp_series.round=0; menu_screen(RCP_UI_PREVIEW); }
            }else if(ui.screen==RCP_UI_PREVIEW){
                if(pressed&(BTN_LEFT|BTN_RIGHT)){
                    uint8_t n=(ui.track&RCP_GP_FLAG)?RCP_GP_COUNT:RCP_TRACK_COUNT;
                    uint8_t selection=(uint8_t)((ui.track&63u)+((pressed&BTN_RIGHT)?1u:n-1u));
                    if(selection>=n) selection-=n;
                    ui.track=(uint8_t)((ui.track&192u)|selection);
                    ui.dirty=1;
                }
                if((pressed&BTN_SELECT) && !(ui.track&RCP_GP_FLAG)){ ui.track^=RCP_MIRROR_FLAG; ui.dirty=1; }
                if(pressed&(BTN_A|BTN_START)){
                if(ui.mode==RCP_MODE_NET){ net.track=ui.track; RcpOnlineReady(&net,ui.difficulty); menu_screen(RCP_UI_WAIT); }
                else { local_player=0; human_mask=1; start=1; }
                }
            }
            if(start){
                uint8_t network=(uint8_t)(ui.mode!=RCP_MODE_SOLO);
                RcpSeriesBegin(network,ui.track);
                memset(results.points,0,sizeof results.points);
                RcpSeriesTune(human_mask); if(ui.mode==RCP_MODE_NET)RcpOnlineRound(&net,rcp_series.round); menu_screen(RCP_UI_CAR);
            }
            if(ui.dirty) menu_draw();
            prev_pad=pad; continue;
        }

        /* Pass225: prepare FIRST, from the state the previous iteration's
         * logic produced. The VSync flag is published as the fused visible
         * frame ends, leaving ~68 lines (bottom blank, VSync, top blank)
         * before the next one. Logic-then-prepare had to fit both in that
         * window; with four cars, AI and contact it sometimes did not, and
         * the raster then dispatched through a half-built hot row (target 0
         * -> reset). Prepare now always runs first (~30 lines) and the
         * logic gets the rest; a logic overrun only drops a frame. Cost:
         * one frame of input latency. */
#ifdef RCP_TEST_TIMING
        rcp_dbg_line[0]=sync_phase?sync_pulse:0xFFu;
#endif
        /* Numeric speed needs a readable 15 Hz update, not a new SPI glyph
         * load on every physics step. Position/lap still update every frame. */
        RCP_TRACE_STAGE(1);
        if(!(frame&3u))hud_speed=phys[local_player].speed;
        if(rcproam_vm_band_rows==1u && !gui_n
#if RCP_NET_RECOVERY
           && !(ui.mode==RCP_MODE_NET && net.countdown)
#endif
        )hud_update();
        prepare_track_camera(camera_x,camera_y);
#ifdef RCP_TEST_TIMING
        rcp_dbg_line[1]=sync_phase?sync_pulse:0xFFu;
#endif
        RCP_TRACE_STAGE(2);
        ProcessSpritesCustom(cars);
        RCP_TRACE_STAGE(3);
#ifdef RCP_TEST_TIMING
        rcp_dbg_line[2]=sync_phase?sync_pulse:0xFFu;
#endif
        /* This mode publishes VSync as the fused visible frame ends, so a
         * flag already set here means a visible frame ran mid-prepare. */
        if(GetVsyncFlag()) rcp_late_prepares++;   /* diagnostic: stays 0 */

        pad=ReadJoypad(0);
        uint16_t pressed=pad&~prev_pad;
        uint8_t inputs[4]={0,0,0,0}, simulate=1;
        inputs[0]=pad_input(pad);
        if((pressed&BTN_START) && (race_phase==RACE_ON || race_phase==RACE_LAP)) inputs[0]|=8u;
        if((pressed&BTN_SELECT) && !(pad&BTN_START)){
            cam_mode=(uint8_t)(cam_mode+1u);
            if(cam_mode>CAM_MODE_EXTREME) cam_mode=CAM_MODE_CENTERED;
        }
        uint8_t transport_result=transport_tick(inputs[0],inputs);
        RCP_TRACE_STAGE(4);
        simulate=(uint8_t)(transport_result==RCP_LINK_FRAME);
        /* Pass233: red/green are humans in cable mode, blue/white remain AI.
         * B = gas (NES layout), left/right = steering ramp, START opens the shared
         * race menu; restart and quit are chosen there.
         * Solo keeps cars 1-3 as AI. Both consoles update cars in canonical
         * order; AI rubber band uses red's progress on both consoles. */
        if(simulate){
            uint8_t hit_mask,hit;
            uint8_t events=inputs[0]|inputs[1]|inputs[2]|inputs[3];
            if(events&8u){ menu_screen(RCP_UI_PAUSE);menu_draw();prev_pad=pad;continue; }
            uint8_t go=race_tick(&phys[local_player]);
            drive_cars(phys,inputs,go,frame);
            RCP_TRACE_STAGE(5);
#ifdef RCP_TEST_NOCOLLIDE
            hit=0; hit_mask=0;
#else
            hit=RcpCarsCollideOwned(phys,TEST_CAR_COUNT,&hit_mask,ui.mode==RCP_MODE_NET?RcpOnlineOwned(&net):15u);
#endif
            for(uint8_t i=0;i<TEST_CAR_COUNT;i++) if(Rcf1NetOwned(i) && !(results.done&(1u<<i))) RcpProgressUpdate(&race_prog[i],&phys[i]);
            RCP_TRACE_STAGE(31);
            uint8_t lap_event=0;
            if(go){
                positions_update();
                if(ui.mode==RCP_MODE_NET && !RcpOnlineHost(&net))results.deadline=0;
                RcpResultsStep(&results,race_prog,race_order,(uint8_t)(human_mask|(ui.mode==RCP_MODE_NET?128u:0u)));
                lap_event=RcpRaceFeedbackStep(&feedback,race_prog[local_player].lap);
                if(lap_event){
                    uint8_t state=(uint8_t)(RCP_BANNER_LAP2+feedback.lap-2u);
                    if(state>RCP_BANNER_FINISH) state=RCP_BANNER_FINISH;
                    race_banner(state,1);
                    race_phase=RACE_LAP;
                }
            }
            RCP_TRACE_STAGE(6);
            frame++;
#if RCPROAM_ADPCM4 && !defined(RCP_TEST_NOSFX)
            /* The player SFX voice also carries a quiet speed-tiered engine
             * loop. Skids/impacts replace that loop; it resumes after the
             * one-shot ends. AI cars do not issue SFX requests. */
            M18AudioSetEngineTier(engine_tier_for_speed(phys[local_player].speed));
            M18AudioEngineService();
            /* NES queues its skid sound when |slip| >= 0x18 (CarSlip_UpdateCore). */
            if(phys[local_player].skid && !was_skidding && !M18AudioSfxBusy())
                M18AudioTriggerSfx(M18_AUDIO_SFX_SKID_SHORT);
            if(phys[local_player].hard_hit || ((hit_mask&(1u<<local_player)) && hit>=24u))
                M18AudioTriggerSfx(M18_AUDIO_SFX_SKID_LONG);
            if(lap_event) M18AudioTriggerSfx(M18_AUDIO_SFX_LAP);
#else
            (void)hit;
#endif
            was_skidding=phys[local_player].skid;
            if(go && (ui.mode==RCP_MODE_NET?results.complete:(results.done&human_mask)==human_mask)){
                race_phase=RACE_FINISHED; race_timer=0; M18AudioFinishCue();
            }
#ifdef RCP_TEST_SFXLOOP
            /* audio test: alternate the two SFX every 2 s */
            if(!(frame&127u)) M18AudioTriggerSfx((uint8_t)((frame>>7)&1u));
#endif
        }
        prev_pad=pad;

        RCP_TRACE_STAGE(7);
        if(rcproam_vm_band_rows && race_phase<RACE_ON){
            camera_x=cam_lock_x; camera_y=cam_lock_y;  /* banner up: locked */
        }else{
            int16_t target_x,target_y;
            if(race_phase==RACE_FLYBY){
                RcpLineAhead(&race_prog[local_player],race_timer,&target_x,&target_y);
            }else{
                if(simulate) update_camera_lead(&phys[local_player],&race_prog[local_player]);
                target_x=lead_pos(phys[local_player].x,cam_lead_x);
                target_y=lead_pos(phys[local_player].y,cam_lead_y);
            }
            camera_x=follow(target_x,RCPROAM_VM_VISIBLE_W_PX/2u,max_x);
            camera_y=follow(target_y,RCPROAM_VM_VISIBLE_H_PX/2u+(rcproam_vm_band_rows==1u?4u:0u),max_y);
        }
        for(uint8_t i=0;i<TEST_CAR_COUNT;i++) project_car(&phys[i],camera_x,camera_y,&cars[i]);
#if RCP_PARTICLE_SLOTS>0
        dust_from_slides(phys);
#ifdef RCP_TEST_DUST
        if(!(frame%24u)) particle_spawn((uint16_t)(phys[0].x+12u),phys[0].y,0,0,RCP_PFRAME_DUST0,DUST_LIFE);
        if(!(frame%24u)) particle_spawn((uint16_t)(phys[0].x-12u),phys[0].y,24,-24,RCP_PFRAME_TIRE,40u);
#endif
        particles_step(camera_x,camera_y,cars);
#endif
#ifdef RCP_BADGE_SLOT0
        badges_step(cars,(uint8_t)frame);
#endif
#ifdef RCP_TEST_EXTRA_SPRITES
        /* multiplexing test: four extra cars circling the screen centre, so
         * up to eight 16x16 sprites compete for the RAM-tile pool */
        for(uint8_t i=TEST_CAR_COUNT;i<RCP_MUX_SLOTS;i++){
            int8_t dx,dy;
            uint8_t a=(uint8_t)(frame+i*64u);
            RcpPolar(a,&dx,&dy);
            cars[i].x=(uint8_t)(104+(dx*60/127)+(i&1u)*3u);
            cars[i].y=(uint8_t)(100+(dy*60/127)+(i&2u));
            cars[i].orientation=(uint8_t)((a>>2)+16u);
            cars[i].palette=(uint8_t)(i&3u);
            cars[i].visible=1u;
        }
#endif
        RCP_TRACE_STAGE(8);
        /* camera_x/y and cars[] are committed at the top of the next frame */
    }
    }
}
