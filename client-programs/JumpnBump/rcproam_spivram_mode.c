#include "rcproam_spivram_mode.h"
#include "videoModeRcProAm/m18_frame.h"
#include <string.h>
#if JNB_AUDIO
#include "audio/JnbAudio.h"
#if !M18_FAST_ROW_COMPOSITE
#error The SD foreground-mask path requires M18_FAST_ROW_COMPOSITE
#endif
#endif

#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#define RCPROAM_VM_PGM_READ8(a) pgm_read_byte((const uint8_t *)(uintptr_t)(a))
#elif defined(RCPROAM_VM_HOST_PGM_IS_RAM)
/* Host pixel-equivalence tests keep "flash" data in ordinary memory. */
#define RCPROAM_VM_PGM_READ8(a) (*(const uint8_t *)(uintptr_t)(a))
#else
/* Host validation cannot dereference AVR program space; pixel cache contents
 * are timing-neutral there, so use zero while preserving address generation. */
#define RCPROAM_VM_PGM_READ8(a) ((void)(a),0u)
#endif

/* Stock Uzebox SPI-RAM ABI.  Kept as externs here so this directory still
 * host-compiles for structural validation without importing the AVR kernel. */
extern uint8_t SpiRamReadU8(uint8_t bank, uint16_t addr);
extern void SpiRamSeqReadStart(uint8_t bank, uint16_t addr);
extern uint8_t SpiRamSeqReadU8(void);
extern void SpiRamSeqReadEnd(void);

/* Material palettes live in SRAM by default; M18_SPRITE_PALETTE_PGM=1 reads
 * them from flash instead (one extra cycle per opaque pixel, frees SRAM). */
#if M18_SPRITE_PALETTE_PGM
#define M18_PAL_READ(pal,v) RCPROAM_VM_PGM_READ8((uintptr_t)(pal)+(uint8_t)(v))
#else
#define M18_PAL_READ(pal,v) ((pal)[(v)])
#endif

#ifndef M18_ADPCM4
#define M18_ADPCM4 0
#endif
#if M18_ADPCM4
extern volatile uint8_t spiram_adpcm_spi_enabled;
extern volatile uint8_t spiram_adpcm_spi_transaction_open;
/* Foreground SPI map reads share the bus with the scanline ADPCM refill.
 * Wait for a freshly completed HSync phase whose split audio transaction is
 * closed, then complete the short map-ID transaction before the next HSync.
 * Pixel copies happen only after CS is high, so even a 31-column run keeps
 * the live SPI ownership window comfortably below one scanline. */
static inline void m18_wait_foreground_spi_slot(void){
    uint8_t e;
    if(!spiram_adpcm_spi_enabled) return;
    e=(uint8_t)(GPIOR2&0x0fu);
    for(;;){
        while((uint8_t)(GPIOR2&0x0fu)==e){}
        e=(uint8_t)(GPIOR2&0x0fu);
        if(!spiram_adpcm_spi_transaction_open) return;
    }
}
#else
static inline void m18_wait_foreground_spi_slot(void){}
#endif

RcProAmVmState rcproam_vm;
#if M18_ROW_VRAM16
uint8_t m18_edge_patch_first=0xffu;
uint8_t m18_edge_patch_end=0u;
#endif
#if !M18_ROW_VRAM16
uint16_t rcproam_vm_row_addr[RCPROAM_VM_SCAN_ROWS];
uint8_t rcproam_vm_row_bank[RCPROAM_VM_SCAN_ROWS];
#else
#if JNB_AUDIO
uint8_t m18_exact_edge_ptrs[M18_VISIBLE_LINES * 3u];
#if defined(__AVR__) && M18_ASM_BLIT
extern void M18PatchEdgeStrip(uint8_t *,uint16_t,uint16_t,uint8_t);
#endif
void M18EdgeSet(uint16_t index,uint16_t pointer){
    uint16_t v=pointer>>3;uint8_t *p=m18_exact_edge_ptrs+index*3u/2u;
    if(index&1){p[0]=(p[0]&15)|(v<<4);p[1]=v>>4;}
    else{p[0]=v;p[1]=(p[1]&240)|(v>>8);}
}
#else
uint16_t m18_exact_edge_ptrs[M18_VISIBLE_LINES * 2u];
#endif
#endif
volatile uint16_t rcproam_vm_test_camera_base;
volatile uint8_t rcproam_vm_test_fine_x;
volatile uint8_t rcproam_vm_test_fine_y;
volatile uint8_t rcproam_vm_prearm_addr[3];
volatile uint8_t rcproam_vm_prearm_enable;
volatile uint8_t rcproam_vm_prefetch0;
#if !M18_ROW_VRAM16
uint8_t rcproam_vm_row_head[RCPROAM_VM_SCAN_ROWS * 2u];
#endif
uint8_t rcproam_vm_hot_rows[RCPROAM_VM_HOT_ROWS_STORAGE];
uint8_t rcproam_vm_overlay_first_row;
uint8_t rcproam_vm_overlay_row_count;
volatile uint8_t rcproam_vm_scan_source_row;
volatile uint8_t rcproam_vm_scan_tile_y;
volatile uint8_t rcproam_vm_scan_row_stream;
volatile uint8_t rcproam_vm_scan_fine_x;
volatile uint16_t rcproam_vm_flash_tiles_base;
#if M18_LOADING_RASTER
volatile uint8_t m18_loading_raster;
volatile uint8_t m18_loading_lines=M18_LOADING_LINES;
#endif

uint8_t rcproam_vm_ram_tiles[RCPROAM_VM_RAM_TILE_STORAGE * RCPROAM_VM_TILE_BYTES] __attribute__((aligned(8)));
#if M18_KEEP_RAM_TILES_LIST
uint16_t rcproam_vm_ram_tiles_list[M18_RAM_TILES];
#endif
uint8_t rcproam_vm_ram_tile_used;
#if M18_DISPLAY_LIST
volatile uint8_t rcproam_vm_row_start[RCPROAM_VM_ROW_START_STORAGE];
#else
uint8_t rcproam_vm_row_start[RCPROAM_VM_ROW_START_STORAGE];
#endif
uint8_t rcproam_vm_row_stream[RCPROAM_VM_STREAM_STORAGE];
uint8_t m18_sprite_overflow;
#if M18_DISPLAY_LIST
volatile uint8_t m18_raster_run_count;
volatile uint8_t m18_raster_run_index;
#if M18_DISPLAY_LIST_PGM
#define M18_DL8(p,f) pgm_read_byte(&(p)->f)
#define M18_DL16(p,f) pgm_read_word(&(p)->f)
#else
#define M18_DL8(p,f) ((p)->f)
#define M18_DL16(p,f) ((p)->f)
#endif
static const M18DisplayListEntry *m18_display_list;
#endif

static uint8_t m18_camera_heads_valid;
static uint16_t m18_camera_tile_x_cache;
static uint16_t m18_camera_tile_y_cache;
#if !M18_ROW_VRAM16
static const uint8_t *m18_static_map;
static uint16_t m18_static_map_width;
static uint16_t m18_static_map_height;
#endif

static uint8_t *rcproam_vm_build_ram_base(void){
    return rcproam_vm_ram_tiles;
}

static uint8_t *rcproam_vm_build_stream_base(void){
    return rcproam_vm_row_stream;
}

static uint8_t *rcproam_vm_build_hot_base(void){
    return rcproam_vm_hot_rows;
}

uint8_t *RcProAmVmBuildRamTilePtr(uint8_t index){
    if(index>=M18_RAM_TILES) return 0;
    return rcproam_vm_ram_tiles + (uint16_t)index*RCPROAM_VM_TILE_BYTES;
}

static uint16_t rcproam_vm_max_camera_x(void){
    uint32_t map_px=(uint32_t)rcproam_vm.width*8u;
    return map_px>RCPROAM_VM_VISIBLE_W_PX ? (uint16_t)(map_px-RCPROAM_VM_VISIBLE_W_PX) : 0;
}
static uint16_t rcproam_vm_max_camera_y(void){
    uint32_t map_px=(uint32_t)rcproam_vm.height*8u;
    return map_px>RCPROAM_VM_VISIBLE_H_PX ? (uint16_t)(map_px-RCPROAM_VM_VISIBLE_H_PX) : 0;
}

uint8_t RcProAmVmSetMap(uint32_t spi_base,uint16_t width,uint16_t height){
    uint32_t cells=(uint32_t)width*(uint32_t)height;
    if(width==0 || height==0 || cells>65536UL) return 0;
#if M18_ROW_VRAM16
    /* Row-pointer VRAM is scanline-major: 8 source scanlines per logical tile
     * row and two bytes per 8-pixel chunk. Jump'n Bump's complete 44x33
     * arena+HUD table is only 23,232 bytes and stays in bank 0. */
    if(((spi_base & 0xffffUL)+cells*16UL)>65536UL) return 0;
#else
    if(((spi_base & 0xffffUL)+cells)>65536UL) return 0;
#endif
    rcproam_vm.spi_base=spi_base;
    rcproam_vm.width=width;
    rcproam_vm.height=height;
    m18_camera_heads_valid=0;
    RcProAmVmSetCamera(0,0);
    return 1;
}

void M18SetStaticMap(const uint8_t *map,uint16_t width,uint16_t height){
#if M18_ROW_VRAM16
    (void)map; (void)width; (void)height;
#else
    m18_static_map=map;
    m18_static_map_width=width;
    m18_static_map_height=height;
    m18_camera_heads_valid=0u;
#endif
}

void RcProAmVmSetFlashTilesBase(uint16_t flash_base){
    rcproam_vm_flash_tiles_base=flash_base;
}

void RcProAmVmSetCamera(uint16_t x_px,uint16_t y_px){
    uint16_t mx=rcproam_vm_max_camera_x();
    uint16_t my=rcproam_vm_max_camera_y();
    if(x_px>mx) x_px=mx;
    if(y_px>my) y_px=my;
    rcproam_vm.camera_x_px=x_px;
    rcproam_vm.camera_y_px=y_px;
    rcproam_vm.fine_x=(uint8_t)(x_px&7u);
    rcproam_vm.fine_y=(uint8_t)(y_px&7u);
    rcproam_vm_scan_fine_x=rcproam_vm.fine_x;
    rcproam_vm_scan_tile_y=rcproam_vm.fine_y;
    RcProAmVmBuildRowAddresses();
}

void RcProAmVmBuildRowAddresses(void){
#if !M18_ROW_VRAM16
    uint16_t tile_x=(uint16_t)(rcproam_vm.camera_x_px>>3);
    uint16_t tile_y=(uint16_t)(rcproam_vm.camera_y_px>>3);
    uint32_t base=rcproam_vm.spi_base;
    for(uint8_t r=0;r<RCPROAM_VM_SCAN_ROWS;r++){
        uint16_t y=(uint16_t)(tile_y+r);
        if(y>=rcproam_vm.height) y=(uint16_t)(rcproam_vm.height-1u);
        uint32_t a=base+(uint32_t)y*rcproam_vm.width+tile_x;
        rcproam_vm_row_addr[r]=(uint16_t)a;
        rcproam_vm_row_bank[r]=(uint8_t)(a>>16);
    }
#endif
}


void RcProAmVmRefreshRowHeads(void){
#if !M18_ROW_VRAM16
    for(uint8_t r=0;r<RCPROAM_VM_SCAN_ROWS;r++){
        uint16_t a=rcproam_vm_row_addr[r];
        uint8_t bank=rcproam_vm_row_bank[r];
        rcproam_vm_row_head[(uint8_t)(r*2u)]=SpiRamReadU8(bank,a);
        a++;
        if(a==0) bank++;
        rcproam_vm_row_head[(uint8_t)(r*2u+1u)]=SpiRamReadU8(bank,a);
    }
#endif
}

/* Read one contiguous run of mutable map TILE IDs from SPI RAM. Pixel graphics
 * are not stored in SPI RAM; background pixels are copied from the flash tile
 * table after these IDs are known. */
#if !M18_ROW_VRAM16
static void m18_read_map_id_run(uint16_t map_y,uint16_t map_x,
                                uint8_t count,uint8_t *ids){
    if(!count) return;
    if(map_y>=rcproam_vm.height) map_y=(uint16_t)(rcproam_vm.height-1u);
    if(map_x>=rcproam_vm.width) map_x=(uint16_t)(rcproam_vm.width-1u);

    /* Immutable maps can supply foreground/background IDs straight from
     * flash.  The active raster may still stream its live VRAM from SPI RAM;
     * this path merely avoids re-reading static arena metadata during sprite
     * preparation.  Rows beyond static_map_height (for example the mutable
     * HUD row) fall through to SPI RAM. */
    if(m18_static_map && map_y<m18_static_map_height &&
       (uint32_t)map_x+(uint32_t)count <= m18_static_map_width){
        uintptr_t a=(uintptr_t)m18_static_map+
                    (uint32_t)map_y*m18_static_map_width+map_x;
#ifdef __AVR__
        for(uint8_t i=0;i<count;i++) ids[i]=pgm_read_byte((const uint8_t *)(a+i));
#else
        for(uint8_t i=0;i<count;i++) ids[i]=((const uint8_t *)a)[i];
#endif
    }else if((uint32_t)map_x+(uint32_t)count <= rcproam_vm.width){
        uint32_t a=rcproam_vm.spi_base+(uint32_t)map_y*rcproam_vm.width+map_x;
        m18_wait_foreground_spi_slot();
        SpiRamSeqReadStart((uint8_t)(a>>16),(uint16_t)a);
        for(uint8_t i=0;i<count;i++) ids[i]=SpiRamSeqReadU8();
        SpiRamSeqReadEnd();
    }else{
        for(uint8_t i=0;i<count;i++){
            uint16_t x=(uint16_t)(map_x+i);
            if(x>=rcproam_vm.width) x=(uint16_t)(rcproam_vm.width-1u);
            uint32_t a=rcproam_vm.spi_base+(uint32_t)map_y*rcproam_vm.width+x;
            m18_wait_foreground_spi_slot();
            ids[i]=SpiRamReadU8((uint8_t)(a>>16),(uint16_t)a);
        }
    }
}
#endif

#if !M18_ROW_VRAM16
static void m18_refresh_row_heads_sequential(void){
    uint16_t tx=(uint16_t)(rcproam_vm.camera_x_px>>3);
    uint16_t ty=(uint16_t)(rcproam_vm.camera_y_px>>3);
    for(uint8_t r=0;r<RCPROAM_VM_SCAN_ROWS;r++){
        uint16_t my=(uint16_t)(ty+r);
        uint8_t ids[2];
        if(my>=rcproam_vm.height) my=(uint16_t)(rcproam_vm.height-1u);
        m18_read_map_id_run(my,tx,2u,ids);
        rcproam_vm_row_head[(uint8_t)(r*2u)]=ids[0];
        rcproam_vm_row_head[(uint8_t)(r*2u+1u)]=ids[1];
    }
}
#endif

void M18PrepareCamera(uint16_t x_px,uint16_t y_px){
    uint16_t mx=rcproam_vm_max_camera_x();
    uint16_t my=rcproam_vm_max_camera_y();
    uint16_t tx,ty;
    if(x_px>mx) x_px=mx;
    if(y_px>my) y_px=my;

    tx=(uint16_t)(x_px>>3);
    ty=(uint16_t)(y_px>>3);
    rcproam_vm.camera_x_px=x_px;
    rcproam_vm.camera_y_px=y_px;
    rcproam_vm.fine_x=(uint8_t)(x_px&7u);
    rcproam_vm.fine_y=(uint8_t)(y_px&7u);
    rcproam_vm_scan_fine_x=rcproam_vm.fine_x;
    rcproam_vm_scan_tile_y=rcproam_vm.fine_y;

#if M18_ROW_VRAM16
    /* Exact-row hot records fetch their two edge row pointers directly from
     * SPI during foreground preparation; no 8-bit tile-head cache exists. */
    m18_camera_tile_x_cache=tx;
    m18_camera_tile_y_cache=ty;
    m18_camera_heads_valid=1u;
#else
    if(!m18_camera_heads_valid || tx!=m18_camera_tile_x_cache || ty!=m18_camera_tile_y_cache){
        RcProAmVmBuildRowAddresses();
        m18_refresh_row_heads_sequential();
        m18_camera_tile_x_cache=tx;
        m18_camera_tile_y_cache=ty;
        m18_camera_heads_valid=1u;
    }
#endif
}

#if M18_DISPLAY_LIST
void M18SetDisplayList(const M18DisplayListEntry *list){
    m18_display_list=list;
}

const M18DisplayListEntry *M18GetDisplayList(void){
    return m18_display_list;
}
#endif

void RcProAmVmBuildHotRows(void){
#if M18_ROW_VRAM16
    /* Exact-row display-list builds hot records in m18_build_hot_run(). */
    return;
#else
    /* Sparse hot-row builder. Rows outside the union of current sprite
     * rectangles bypass override-stream parsing and use the straight ROM path. */
    uint8_t *hot=rcproam_vm_build_hot_base();
    uint8_t *stream=rcproam_vm_build_stream_base();
    uint8_t *rbase=rcproam_vm_build_ram_base();
    const uint8_t first=rcproam_vm_overlay_first_row;
    const uint8_t last=(uint8_t)(first+rcproam_vm_overlay_row_count);
    const uint8_t fine=rcproam_vm.fine_x;

    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++){
        uint8_t *d=&hot[(uint16_t)row*RCPROAM_VM_HOT_ROW_BYTES];

        if(row<first || row>=last){
            uint16_t p0=(uint16_t)(rcproam_vm_flash_tiles_base+
                (uint16_t)rcproam_vm_row_head[(uint8_t)(row*2u)]*64u+fine+1u);
            uint16_t p1=(uint16_t)(rcproam_vm_flash_tiles_base+
                (uint16_t)rcproam_vm_row_head[(uint8_t)(row*2u+1u)]*64u+1u);
            uint16_t yp=(uint16_t)(uintptr_t)&stream[(uint8_t)(rcproam_vm_row_start[row]+2u)];
            uint16_t a=(uint16_t)(rcproam_vm_row_addr[row]+1u);
            uint8_t bank=rcproam_vm_row_bank[row];
            if(a==0) bank++;

            d[RCPROAM_VM_HOT_GAP]=fine?0xfeu:RCPROAM_VM_ROW_END;
            d[RCPROAM_VM_HOT_RAMOFF_LO]=0;
            d[RCPROAM_VM_HOT_RAMOFF_HI]=0;
            d[RCPROAM_VM_HOT_STREAM_LO]=(uint8_t)yp;
            d[RCPROAM_VM_HOT_STREAM_HI]=(uint8_t)(yp>>8);
#if !JNB_AUDIO
            d[RCPROAM_VM_HOT_TILE0PTR_LO]=(uint8_t)p0;
            d[RCPROAM_VM_HOT_TILE0PTR_HI]=(uint8_t)(p0>>8);
            d[RCPROAM_VM_HOT_TILE1PTR_LO]=(uint8_t)p1;
            d[RCPROAM_VM_HOT_TILE1PTR_HI]=(uint8_t)(p1>>8);
#endif
            d[RCPROAM_VM_HOT_ADDR_LO]=(uint8_t)a;
            d[RCPROAM_VM_HOT_ADDR_HI]=(uint8_t)(a>>8);
            d[RCPROAM_VM_HOT_ADDR_BANK]=bank;
            d[RCPROAM_VM_HOT_COMBO]=0;
            d[RCPROAM_VM_HOT_TARGET_LO]=0;
            d[RCPROAM_VM_HOT_TARGET_HI]=0;
            continue;
        }

        {
            uint8_t pos=rcproam_vm_row_start[row];
            uint8_t gap=stream[pos++];
            uint8_t idx=stream[pos++];
            uint8_t tile0_ram=(gap==0u);
            uint8_t tile0_idx=idx;

            if(fine!=0u){
                if(tile0_ram){
                    gap=stream[pos++];
                    idx=stream[pos++];
                }else{
                    gap=(uint8_t)(gap-1u);
                }
            }
            {
                uint8_t tile1_ram=(fine!=0u && gap==0u);
                uint8_t tile1_idx=idx;
                uint16_t roff=(uint16_t)idx*RCPROAM_VM_TILE_BYTES;
                uint16_t yp=(uint16_t)(uintptr_t)&stream[pos];
                uint16_t p0=tile0_ram
                    ? (uint16_t)(uintptr_t)&rbase[(uint16_t)tile0_idx*64u+fine+1u]
                    : (uint16_t)(rcproam_vm_flash_tiles_base+
                        (uint16_t)rcproam_vm_row_head[(uint8_t)(row*2u)]*64u+fine+1u);
                uint16_t p1=tile1_ram
                    ? (uint16_t)(uintptr_t)&rbase[(uint16_t)tile1_idx*64u+1u]
                    : (uint16_t)(rcproam_vm_flash_tiles_base+
                        (uint16_t)rcproam_vm_row_head[(uint8_t)(row*2u+1u)]*64u+1u);
                uint16_t a=(uint16_t)(rcproam_vm_row_addr[row]+1u);
                uint8_t bank=rcproam_vm_row_bank[row];
                if(a==0) bank++;

                d[RCPROAM_VM_HOT_GAP]=gap;
                d[RCPROAM_VM_HOT_RAMOFF_LO]=(uint8_t)roff;
                d[RCPROAM_VM_HOT_RAMOFF_HI]=(uint8_t)(roff>>8);
                d[RCPROAM_VM_HOT_STREAM_LO]=(uint8_t)yp;
                d[RCPROAM_VM_HOT_STREAM_HI]=(uint8_t)(yp>>8);
#if !JNB_AUDIO
                d[RCPROAM_VM_HOT_TILE0PTR_LO]=(uint8_t)p0;
                d[RCPROAM_VM_HOT_TILE0PTR_HI]=(uint8_t)(p0>>8);
                d[RCPROAM_VM_HOT_TILE1PTR_LO]=(uint8_t)p1;
                d[RCPROAM_VM_HOT_TILE1PTR_HI]=(uint8_t)(p1>>8);
#endif
                d[RCPROAM_VM_HOT_ADDR_LO]=(uint8_t)a;
                d[RCPROAM_VM_HOT_ADDR_HI]=(uint8_t)(a>>8);
                d[RCPROAM_VM_HOT_ADDR_BANK]=bank;
                d[RCPROAM_VM_HOT_COMBO]=(uint8_t)(tile0_ram | (uint8_t)(tile1_ram<<1));
                d[RCPROAM_VM_HOT_TARGET_LO]=0;
                d[RCPROAM_VM_HOT_TARGET_HI]=0;
            }
        }
    }
    RcProAmVmFinalizeHotTargets();
#endif
}

void RcProAmVmResetRamTiles(void){
    /* Single-frame scratch semantics: previous sprite positions are simply
     * forgotten. Both stream builders overwrite every row_start[] entry, so
     * clearing all 25 offsets here only burns foreground preparation cycles. */
    rcproam_vm_ram_tile_used=0;
}

#if M18_KEEP_RAM_TILES_LIST
int8_t RcProAmVmFindRamTile(uint8_t col,uint8_t row){
    uint16_t cell=((uint16_t)row<<8)|col;
    for(uint8_t i=0;i<rcproam_vm_ram_tile_used;i++)
        if(rcproam_vm_ram_tile_cell[i]==cell) return (int8_t)i;
    return -1;
}

int8_t RcProAmVmAllocRamTile(uint8_t col,uint8_t row){
    int8_t old;
    if(col>=RCPROAM_VM_SCAN_COLS || row>=RCPROAM_VM_SCAN_ROWS) return -1;
    old=RcProAmVmFindRamTile(col,row);
    if(old>=0) return old;
    if(rcproam_vm_ram_tile_used>=M18_RAM_TILES) return -1;
    uint8_t i=rcproam_vm_ram_tile_used++;
    rcproam_vm_ram_tile_cell[i]=((uint16_t)row<<8)|col;
    return (int8_t)i;
}

void RcProAmVmBuildRamTileStream(void){
    uint8_t *stream=rcproam_vm_build_stream_base();
    uint8_t out=0;
    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++){
        uint8_t previous_col=0;
        uint8_t have_previous=0;
        rcproam_vm_row_start[row]=out;

        /* Select the next override from this frame's compact tile list.
         * column by scanning only those entries instead of the old
         * instead of a 25*31*N nested search. */
        for(;;){
            uint8_t best_col=0xffu;
            uint8_t best_idx=0xffu;
            for(uint8_t i=0;i<rcproam_vm_ram_tile_used;i++){
                uint16_t c=rcproam_vm_ram_tile_cell[i];
                uint8_t crow=(uint8_t)(c>>8);
                uint8_t ccol=(uint8_t)c;
                if(crow!=row) continue;
                if(have_previous && ccol<=previous_col) continue;
                if(ccol<best_col){ best_col=ccol; best_idx=i; }
            }
            if(best_idx==0xffu) break;
            {
                uint8_t gap=have_previous
                    ? (uint8_t)(best_col-previous_col-1u)
                    : best_col;
                stream[out++]=gap;
                stream[out++]=best_idx;
                previous_col=best_col;
                have_previous=1;
            }
        }
        stream[out++]=RCPROAM_VM_ROW_END;
        stream[out++]=0;
    }
}


/* Fast path for a deterministic row-major sprite rectangle. Each allocated
 * RAM tile is visited exactly once instead of rescanning the whole list. */
void RcProAmVmBuildRamTileStreamSorted(void){
    uint8_t *stream=rcproam_vm_build_stream_base();
    uint8_t out=0;
    uint8_t i=0;
    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++){
        uint8_t previous_col=0;
        uint8_t have_previous=0;
        rcproam_vm_row_start[row]=out;
        while(i<rcproam_vm_ram_tile_used){
            uint16_t c=rcproam_vm_ram_tile_cell[i];
            uint8_t crow=(uint8_t)(c>>8);
            uint8_t ccol=(uint8_t)c;
            if(crow<row){ i++; continue; }
            if(crow>row) break;
            stream[out++]=have_previous
                ? (uint8_t)(ccol-previous_col-1u)
                : ccol;
            stream[out++]=i;
            previous_col=ccol;
            have_previous=1u;
            i++;
        }
        stream[out++]=RCPROAM_VM_ROW_END;
        stream[out++]=0;
    }
}

#else
int8_t RcProAmVmFindRamTile(uint8_t col,uint8_t row){
    (void)col; (void)row; return -1;
}
int8_t RcProAmVmAllocRamTile(uint8_t col,uint8_t row){
    (void)col; (void)row; return -1;
}
static void m18_build_empty_stream(void){
    uint8_t out=0;
    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++){
        rcproam_vm_row_start[row]=out;
        rcproam_vm_row_stream[out++]=RCPROAM_VM_ROW_END;
        rcproam_vm_row_stream[out++]=0;
    }
}
void RcProAmVmBuildRamTileStream(void){ m18_build_empty_stream(); }
void RcProAmVmBuildRamTileStreamSorted(void){ m18_build_empty_stream(); }
#endif /* M18_KEEP_RAM_TILES_LIST */

#if !M18_ROW_VRAM16
static void m18_copy_background_tile(uint8_t ram_index,uint8_t tile_id){
    uint8_t *dst=&rcproam_vm_ram_tiles[(uint16_t)ram_index*RCPROAM_VM_TILE_BYTES];
#ifdef __AVR__
    const uint8_t *src=(const uint8_t *)(uintptr_t)(rcproam_vm_flash_tiles_base+
                         (uint16_t)tile_id*RCPROAM_VM_TILE_BYTES);
    memcpy_P(dst,src,RCPROAM_VM_TILE_BYTES);
#else
    (void)tile_id;
    memset(dst,0,RCPROAM_VM_TILE_BYTES);
#endif
}
#endif

/* Initialize a contiguous run of destination RAM tiles. Exact-row mode keeps
 * a scanline-major RGB332 source cache in SPI RAM. Only rows actually visible
 * in this raster run are restored; rows outside [first_py, first_py+py_count)
 * can never be sampled by this run and therefore cost no foreground cycles. */
void m18_init_background_run(uint16_t map_y,uint16_t map_x,
                                    uint8_t first_col,uint8_t run,
                                    const uint8_t *row_tile_index,
                                    uint8_t first_py,uint8_t py_count){
    if(!run || !py_count) return;
    if(run>RCPROAM_VM_SCAN_COLS) run=RCPROAM_VM_SCAN_COLS;
#if M18_ROW_VRAM16 && M18_FLASH_BG_FETCH
#if defined(__AVR__) && JNB_AUDIO && M18_ASM_BLIT
    /* Sorted allocation normally makes a horizontal span consecutive in
     * RAM too. Validate that contract before batching its SPI row pointers.
     * Keep the existing path for other map widths or nonconsecutive tiles. */
    extern uint8_t M18TryBackgroundSpan(uint16_t,uint16_t,uint8_t,uint8_t,const uint8_t *,uint8_t,uint8_t);
    typedef char BackgroundSetupLayout[(__builtin_offsetof(RcProAmVmState,spi_base)==0 &&
        __builtin_offsetof(RcProAmVmState,width)==4 && RCPROAM_VM_SCAN_COLS==31 &&
        RCPROAM_VM_TILE_BYTES==64)?1:-1];
    (void)sizeof(BackgroundSetupLayout);
    if(M18TryBackgroundSpan(map_y,map_x,first_col,run,row_tile_index,first_py,py_count))return;
#endif
    /* Pass 22: the game supplies exact background rows straight from flash.
     * LPM costs ~5 cycles/byte with no per-row SPI command/address setup and
     * no 32-bit address multiply, versus ~30 cycles/byte through the raw SPI
     * cache.  Background restoration dominated M18ProcessSprites(). */
    for(uint8_t j=0;j<run;j++){
        uint8_t ri=row_tile_index[(uint8_t)(first_col+j)];
        if(ri==0xffu) continue;
        m18_fetch_bg_rows((uint8_t)(map_x+first_col+j),(uint8_t)map_y,
                          first_py,py_count,
                          &rcproam_vm_ram_tiles[(uint16_t)ri*64u+(uint16_t)first_py*8u]);
    }
#elif M18_ROW_VRAM16
    for(uint8_t ry=0;ry<py_count;ry++){
        const uint8_t py=(uint8_t)(first_py+ry);
        uint32_t a=(uint32_t)M18_EXACT_RAW_SPI_BASE+
            ((uint32_t)map_y*8u+py)*(uint32_t)rcproam_vm.width*8u+
            ((uint32_t)map_x+first_col)*8u;
        m18_wait_foreground_spi_slot();
        SpiRamSeqReadStart((uint8_t)(a>>16),(uint16_t)a);
        for(uint8_t j=0;j<run;j++){
            uint8_t ri=row_tile_index[(uint8_t)(first_col+j)];
            uint8_t *dst=&rcproam_vm_ram_tiles[(uint16_t)ri*64u+(uint16_t)py*8u];
            for(uint8_t k=0;k<8u;k++) dst[k]=SpiRamSeqReadU8();
        }
        SpiRamSeqReadEnd();
    }
#else
    uint8_t ids[RCPROAM_VM_SCAN_COLS];
    uint16_t x=(uint16_t)(map_x+first_col);
    (void)first_py; (void)py_count;
    m18_read_map_id_run(map_y,x,run,ids);
    for(uint8_t j=0;j<run;j++)
        m18_copy_background_tile(row_tile_index[(uint8_t)(first_col+j)],ids[j]);
#endif
}


static inline uint8_t m18_sprite_pixel_value(const M18Sprite *s, uintptr_t src){
    uint8_t v=RCPROAM_VM_PGM_READ8(src);
#if M18_SPRITE_MATERIALS
    if(s->palette) v=M18_PAL_READ(s->palette,v);
#else
    (void)s;
#endif
    return v;
}

static inline uint8_t m18_sprite_supported(const M18Sprite *s){
    if(!s || !s->pixels || !s->width || !s->height) return 0;
    if(s->width>M18_MAX_SPRITE_WIDTH || s->height>M18_MAX_SPRITE_HEIGHT) return 0;
    return 1;
}

#if M18_DISPLAY_LIST && M18_SPRITE_VIEW_MASKS
static inline uint8_t m18_sprite_visible_in_view(const M18Sprite *s,uint8_t view_mask){
    return (uint8_t)((s->view_mask & view_mask)!=0u);
}
#endif

static inline uint8_t m18_source_x(const M18Sprite *s,uint8_t sx){
#if M18_SPRITE_FLIPS
    if(s->flags&M18_SPRITE_FLIP_X) return (uint8_t)(s->width-1u-sx);
#else
    (void)s;
#endif
    return sx;
}

static inline uint8_t m18_source_y(const M18Sprite *s,uint8_t sy){
#if M18_SPRITE_FLIPS
    if(s->flags&M18_SPRITE_FLIP_Y) return (uint8_t)(s->height-1u-sy);
#else
    (void)s;
#endif
    return sy;
}

#if M18_SPRITE_MASKS
static inline uint8_t m18_mask_pixel(const M18Sprite *s,uint8_t sx,uint8_t sy){
    if(s->mask){
        uint8_t mx=m18_source_x(s,sx);
        uint8_t my=m18_source_y(s,sy);
        uint8_t stride=s->mask_stride ? s->mask_stride : (uint8_t)((s->width+7u)>>3);
        uintptr_t a=(uintptr_t)s->mask+(uint16_t)my*stride+(uint8_t)(mx>>3);
        uint8_t b=RCPROAM_VM_PGM_READ8(a);
        return (uint8_t)(b & (uint8_t)(0x80u>>(mx&7u)));
    }
    return 1u;
}
#endif

#if !M18_DISPLAY_LIST
static void m18_copy_sprite_run(const M18Sprite *s,uint8_t sy,uint8_t sx,
                                uint8_t count,uint8_t py,
                                const uint8_t *row_tile_index){
    const uint8_t stride=s->pixel_stride ? s->pixel_stride : s->width;
    while(count){
        int16_t screen_x=(int16_t)(s->x+sx);
        uint16_t gx=(uint16_t)((int16_t)rcproam_vm.fine_x+screen_x);
        uint8_t col=(uint8_t)(gx>>3);
        uint8_t px=(uint8_t)(gx&7u);
        uint8_t n=(uint8_t)(8u-px);
        uint8_t ri;
        if(n>count) n=count;
        ri=(col<RCPROAM_VM_SCAN_COLS)?row_tile_index[col]:0xffu;
        if(ri!=0xffu){
            uint8_t *dst=&rcproam_vm_ram_tiles[(uint16_t)ri*64u+(uint16_t)py*8u+px];
#if M18_SPRITE_FLIPS
            if(s->flags&M18_SPRITE_FLIP_X){
                for(uint8_t i=0;i<n;i++){
                    uint8_t src_x=m18_source_x(s,(uint8_t)(sx+i));
                    uintptr_t src=(uintptr_t)s->pixels+(uint16_t)src_y*stride+src_x;
                    dst[i]=m18_sprite_pixel_value(s,src);
                }
            }else
#endif
            {
                uintptr_t src=(uintptr_t)s->pixels+(uint16_t)src_y*stride+sx;
                for(uint8_t i=0;i<n;i++) dst[i]=m18_sprite_pixel_value(s,src+i);
            }
        }else{
            m18_sprite_overflow=1u;
        }
        sx=(uint8_t)(sx+n);
        count=(uint8_t)(count-n);
    }
}

static void m18_composite_sprite_row(const M18Sprite *s,uint8_t source_row,
                                     const uint8_t *row_tile_index){
    int16_t sprite_source_top;
    int16_t row_top=(int16_t)((uint16_t)source_row*8u);
    int16_t row_bottom=(int16_t)(row_top+7);
    int16_t sy0,sy1,sx0,sx1;

    if(!m18_sprite_supported(s)) return;

    /* Clip horizontally in SCREEN space; adding fine_x afterwards maps the
     * remaining pixels to the source-tile row/column grid. */
    sx0=(s->x<0)?(int16_t)-s->x:0;
    sx1=(int16_t)s->width-1;
    if((int16_t)(s->x+sx1)>=(int16_t)RCPROAM_VM_VISIBLE_W_PX)
        sx1=(int16_t)(RCPROAM_VM_VISIBLE_W_PX-1u)-s->x;
    if(sx0>sx1) return;

    sprite_source_top=(int16_t)((int16_t)rcproam_vm.fine_y+s->y);
    sy0=(int16_t)(row_top-sprite_source_top);
    sy1=(int16_t)(row_bottom-sprite_source_top);
    if(sy0<0) sy0=0;
    if(sy1>=(int16_t)s->height) sy1=(int16_t)s->height-1;

    /* Screen-space vertical clipping. */
    if(s->y<0 && sy0<(int16_t)-s->y) sy0=(int16_t)-s->y;
    if((int16_t)(s->y+sy1)>=(int16_t)RCPROAM_VM_VISIBLE_H_PX)
        sy1=(int16_t)(RCPROAM_VM_VISIBLE_H_PX-1u)-s->y;
    if(sy0>sy1) return;

    for(uint8_t sy=(uint8_t)sy0;sy<=(uint8_t)sy1;sy++){
        uint16_t gy=(uint16_t)((int16_t)rcproam_vm.fine_y+s->y+sy);
        uint8_t py=(uint8_t)(gy&7u);
#if M18_SPRITE_MASKS
        if(s->mask){
            uint8_t sx=(uint8_t)sx0;
            const uint8_t end=(uint8_t)sx1;
            while(sx<=end){
                while(sx<=end && !m18_mask_pixel(s,sx,sy)) sx++;
                if(sx>end) break;
                {
                    uint8_t start=sx;
                    while(sx<=end && m18_mask_pixel(s,sx,sy)) sx++;
                    m18_copy_sprite_run(s,sy,start,(uint8_t)(sx-start),py,row_tile_index);
                }
            }
        }else
#endif
        {
            m18_copy_sprite_run(s,sy,(uint8_t)sx0,
                                (uint8_t)(sx1-sx0+1),py,row_tile_index);
        }
    }
}

/* Generic row-local Mode 18 sprite compositor.
 *
 * No sprite-size or car-layout assumption is used. Each source tile row gets
 * one 31-byte transient column->RAM-tile table. The processor scans the sprite
 * descriptors to mark columns, allocates those columns left-to-right, emits the
 * renderer stream immediately, initializes contiguous background runs, then
 * composites every sprite fragment touching that row with O(1) tile lookup.
 * The table is discarded before the next row. */
uint8_t M18ProcessSprites(const M18Sprite *sprites,uint8_t count){
    uint8_t row_tile_index[RCPROAM_VM_SCAN_COLS];
#if M18_DIRECT_ROW_STREAM
    uint8_t *stream=rcproam_vm_row_stream;
    uint8_t out=0;
#endif
    uint8_t first_overlay=0xffu;
    uint8_t last_overlay=0u;
    const uint16_t map_tile_x=(uint16_t)(rcproam_vm.camera_x_px>>3);
    const uint16_t map_tile_y=(uint16_t)(rcproam_vm.camera_y_px>>3);

    if(!sprites && count){ m18_sprite_overflow=1u; count=0; }
    else m18_sprite_overflow=0u;
    if(count>M18_MAX_SPRITES){
        count=M18_MAX_SPRITES;
        m18_sprite_overflow=1u;
    }
    RcProAmVmResetRamTiles();

    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++){
        uint32_t touched=0;
#if M18_DIRECT_ROW_STREAM
        uint8_t previous_col=0;
        uint8_t have_previous=0;
#endif

#if M18_DIRECT_ROW_STREAM
        rcproam_vm_row_start[row]=out;
#endif

        /* Generic coverage pass: arbitrary rectangular sprites may contribute
         * any number of columns, including tiny projectiles and wide scenery. */
        for(uint8_t i=0;i<count;i++){
            const M18Sprite *s=&sprites[i];
            int16_t left,right,top,bottom;
            int16_t visible_left,visible_right,visible_top,visible_bottom;
            uint8_t first_col,last_col;
            if(!m18_sprite_supported(s)){
                if(s && (s->pixels || s->width || s->height)) m18_sprite_overflow=1u;
                continue;
            }

            left=(int16_t)((int16_t)rcproam_vm.fine_x+s->x);
            right=(int16_t)(left+s->width-1);
            top=(int16_t)((int16_t)rcproam_vm.fine_y+s->y);
            bottom=(int16_t)(top+s->height-1);
            visible_left=rcproam_vm.fine_x;
            visible_right=(int16_t)(rcproam_vm.fine_x+RCPROAM_VM_VISIBLE_W_PX-1u);
            visible_top=rcproam_vm.fine_y;
            visible_bottom=(int16_t)(rcproam_vm.fine_y+RCPROAM_VM_VISIBLE_H_PX-1u);
            if(left<visible_left) left=visible_left;
            if(right>visible_right) right=visible_right;
            if(top<visible_top) top=visible_top;
            if(bottom>visible_bottom) bottom=visible_bottom;
            if(left>right || top>bottom) continue;
            if((int16_t)((uint16_t)row*8u+7u)<top || (int16_t)((uint16_t)row*8u)>bottom) continue;

            first_col=(uint8_t)((uint16_t)left>>3);
            last_col=(uint8_t)((uint16_t)right>>3);
            if(last_col>=RCPROAM_VM_SCAN_COLS) last_col=RCPROAM_VM_SCAN_COLS-1u;
            for(uint8_t col=first_col;col<=last_col;col++)
                touched|=(uint32_t)1UL<<col;
        }

        /* Empty source rows need only their end sentinel. Avoid clearing the
         * 31-byte lookup or revisiting sprites for rows that contain no overlay. */
        if(!touched){
#if M18_DIRECT_ROW_STREAM
            stream[out++]=RCPROAM_VM_ROW_END;
            stream[out++]=0;
#endif
            continue;
        }

        memset(row_tile_index,0xff,sizeof(row_tile_index));

        /* Allocate touched columns directly in renderer order. */
        for(uint8_t col=0;col<RCPROAM_VM_SCAN_COLS;col++){
            if(!(touched&((uint32_t)1UL<<col))) continue;
            if(rcproam_vm_ram_tile_used>=M18_RAM_TILES){
                m18_sprite_overflow=1u;
                continue;
            }
            {
                uint8_t ri=rcproam_vm_ram_tile_used++;
                row_tile_index[col]=ri;
#if M18_KEEP_RAM_TILES_LIST
                rcproam_vm_ram_tile_cell[ri]=((uint16_t)row<<8)|col;
#endif
#if M18_DIRECT_ROW_STREAM
                stream[out++]=have_previous?(uint8_t)(col-previous_col-1u):col;
                stream[out++]=ri;
#endif
#if M18_DIRECT_ROW_STREAM
                previous_col=col;
                have_previous=1u;
#endif
                if(first_overlay==0xffu) first_overlay=row;
                last_overlay=row;
            }
        }
#if M18_DIRECT_ROW_STREAM
        stream[out++]=RCPROAM_VM_ROW_END;
        stream[out++]=0;
#endif

        /* Background initialization is also row-local. Neighboring allocated
         * columns share one SPI map-ID transaction regardless of which sprites
         * caused those columns to be touched. */
        {
            uint8_t col=0;
            while(col<RCPROAM_VM_SCAN_COLS){
                if(row_tile_index[col]==0xffu){ col++; continue; }
                {
                    uint8_t first=col;
                    uint8_t run=1u;
                    while((uint8_t)(first+run)<RCPROAM_VM_SCAN_COLS &&
                          row_tile_index[(uint8_t)(first+run)]!=0xffu) run++;
                    m18_init_background_run((uint16_t)(map_tile_y+row),map_tile_x,
                                            first,run,row_tile_index,0u,8u);
                    col=(uint8_t)(first+run);
                }
            }
        }

        /* Composite only the fragments that intersect this source tile row.
         * Destination lookup is O(1): row_tile_index[column]. */
        for(uint8_t i=0;i<count;i++) m18_composite_sprite_row(&sprites[i],row,row_tile_index);
    }

#if !M18_DIRECT_ROW_STREAM
    RcProAmVmBuildRamTileStreamSorted();
#endif

    if(first_overlay!=0xffu){
        rcproam_vm_overlay_first_row=first_overlay;
        rcproam_vm_overlay_row_count=(uint8_t)(last_overlay-first_overlay+1u);
    }else{
        rcproam_vm_overlay_first_row=0;
        rcproam_vm_overlay_row_count=0;
    }

    RcProAmVmBuildHotRows();
    RcProAmVmPublishFrame();
    return (uint8_t)!m18_sprite_overflow;
}

#else /* M18_DISPLAY_LIST */

#if !M18_FAST_ROW_COMPOSITE || M18_MAX_SPRITE_WIDTH > 16
static void m18_copy_sprite_run_split(const M18Sprite *s,uint8_t src_y,uint8_t sx,
                                      uint8_t count,uint8_t py,uint8_t fine_x,
                                      const uint8_t *row_tile_index){
    const uint8_t stride=s->pixel_stride ? s->pixel_stride : s->width;
    while(count){
        int16_t screen_x=(int16_t)(s->x+sx);
        uint16_t gx=(uint16_t)((int16_t)fine_x+screen_x);
        uint8_t col=(uint8_t)(gx>>3);
        uint8_t px=(uint8_t)(gx&7u);
        uint8_t n=(uint8_t)(8u-px);
        uint8_t ri;
        if(n>count) n=count;
        ri=(col<RCPROAM_VM_SCAN_COLS)?row_tile_index[col]:0xffu;
        if(ri!=0xffu){
            uint8_t *dst=&rcproam_vm_ram_tiles[(uint16_t)ri*64u+(uint16_t)py*8u+px];
#if M18_SPRITE_FLIPS
            if(s->flags&M18_SPRITE_FLIP_X){
                for(uint8_t i=0;i<n;i++){
                    uint8_t src_x=m18_source_x(s,(uint8_t)(sx+i));
                    uintptr_t src=(uintptr_t)s->pixels+(uint16_t)src_y*stride+src_x;
                    dst[i]=m18_sprite_pixel_value(s,src);
                }
            }else
#endif
            {
                uintptr_t src=(uintptr_t)s->pixels+(uint16_t)src_y*stride+sx;
                for(uint8_t i=0;i<n;i++) dst[i]=m18_sprite_pixel_value(s,src+i);
            }
        }else{
            m18_sprite_overflow=1u;
        }
        sx=(uint8_t)(sx+n);
        count=(uint8_t)(count-n);
    }
}
#endif

#if defined(__AVR__) && M18_ASM_BLIT && M18_SPRITE_PALETTE_PGM
extern uint16_t M18BlitMaterialForward(uint8_t *,const uint8_t *,const uint8_t *,uint16_t,uint8_t);
extern uint16_t M18BlitMaterialReverse(uint8_t *,const uint8_t *,const uint8_t *,uint16_t,uint8_t);
extern void M18BlitMaterialRow(const uint8_t *,const uint8_t *,uint16_t,const uint8_t *,uint8_t,uint16_t);
#if JNB_AUDIO && M18_SPRITE_MASKS && M18_SPRITE_MATERIALS && M18_SPRITE_FLIPS
extern void M18CompositeMaterialRows(const M18Sprite *,uint8_t,uint8_t,uint8_t,uint8_t,const uint8_t *,uint8_t);
typedef char M18MaterialRowsLayout[(sizeof(M18Sprite)==16 &&
    __builtin_offsetof(M18Sprite,pixel_stride)==6 && __builtin_offsetof(M18Sprite,mask_stride)==7 &&
    __builtin_offsetof(M18Sprite,pixels)==8 && __builtin_offsetof(M18Sprite,mask)==10 &&
    __builtin_offsetof(M18Sprite,palette)==12 && __builtin_offsetof(M18Sprite,flags)==14 &&
    __builtin_offsetof(RcProAmVmState,camera_x_px)==8 &&
    __builtin_offsetof(RcProAmVmState,camera_y_px)==10 && JNB_MENU_MAP==0x10000UL)?1:-1];
#endif
#endif
#if defined(__AVR__) && M18_ASM_BLIT && JNB_AUDIO && M18_MAX_SPRITE_WIDTH<=16 && M18_MAX_SPRITE_HEIGHT<=16
typedef struct {uint8_t x,y,width,height;} M18ClipResult;
extern M18ClipResult M18ClipSpriteRun(const M18Sprite *,uint8_t,uint8_t);
typedef char M18ClipLayout[(sizeof(M18ClipResult)==4 &&
    __builtin_offsetof(M18Sprite,x)==0 && __builtin_offsetof(M18Sprite,y)==2 &&
    __builtin_offsetof(M18Sprite,width)==4 && __builtin_offsetof(M18Sprite,height)==5 &&
    RCPROAM_VM_VISIBLE_W_PX==240 && RCPROAM_VM_VISIBLE_H_PX==168)?1:-1];
#endif
void m18_composite_sprite_run_split(const M18Sprite *s,
                                           uint8_t screen_y0,uint8_t run_len,
                                           uint8_t tile_y0,uint8_t fine_x,
                                           const uint8_t *row_tile_index){
    int16_t sx0,sx1,sy0,sy1;
    uint8_t screen_y1=(uint8_t)(screen_y0+run_len-1u);
    if(!m18_sprite_supported(s)) return;

#if defined(__AVR__) && M18_ASM_BLIT && JNB_AUDIO && M18_MAX_SPRITE_WIDTH<=16 && M18_MAX_SPRITE_HEIGHT<=16
    const M18ClipResult clip=M18ClipSpriteRun(s,screen_y0,screen_y1);
    if(!clip.width)return;
    sx0=clip.x;sx1=sx0+clip.width-1;
    sy0=clip.y;sy1=sy0+clip.height-1;
#else
    sx0=(s->x<0)?(int16_t)-s->x:0;
    sx1=(int16_t)s->width-1;
    if((int16_t)(s->x+sx1)>=(int16_t)RCPROAM_VM_VISIBLE_W_PX)
        sx1=(int16_t)(RCPROAM_VM_VISIBLE_W_PX-1u)-s->x;
    if(sx0>sx1) return;

    sy0=(int16_t)screen_y0-s->y;
    sy1=(int16_t)screen_y1-s->y;
    if(sy0<0) sy0=0;
    if(sy1>=(int16_t)s->height) sy1=(int16_t)s->height-1;
    if(s->y<0 && sy0<(int16_t)-s->y) sy0=(int16_t)-s->y;
    if((int16_t)(s->y+sy1)>=(int16_t)RCPROAM_VM_VISIBLE_H_PX)
        sy1=(int16_t)(RCPROAM_VM_VISIBLE_H_PX-1u)-s->y;
    if(sy0>sy1) return;
#endif

#if M18_FAST_ROW_COMPOSITE
    /* Pass 22 direct row compositor for sprites <=16 pixels wide whose mask
     * row fits in two bytes (or which have no mask).  One pass per source row:
     * the mask is shifted so the current display pixel is always in the same
     * bit, the source pointer walks forward (or backward when X-flipped), and
     * the destination pointer only re-resolves its RAM tile when it crosses an
     * 8-pixel cell boundary.  No per-span function calls, no per-pixel source
     * X transforms.  Output is pixel-identical to the span path below. */
#if M18_MAX_SPRITE_WIDTH > 16
    if(s->width<=16u)
#endif
    {
        const uint8_t stride=s->pixel_stride ? s->pixel_stride : s->width;
        const uint8_t count=(uint8_t)(sx1-sx0+1);
        const uint16_t gx0=(uint16_t)((int16_t)fine_x+s->x+sx0);
        const uint8_t col0=(uint8_t)(gx0>>3);
        const uint8_t px0=(uint8_t)(gx0&7u);
#if M18_SPRITE_FLIPS
        const uint8_t flip=(uint8_t)((s->flags&M18_SPRITE_FLIP_X)!=0u);
#else
        const uint8_t flip=0u;
#endif
#if M18_SPRITE_MATERIALS
        const uint8_t *pal=s->palette;
#endif
#if defined(__AVR__) && M18_ASM_BLIT && M18_SPRITE_PALETTE_PGM && JNB_AUDIO && M18_SPRITE_MASKS && M18_SPRITE_MATERIALS && M18_SPRITE_FLIPS
#if !(M18_MAX_SPRITE_WIDTH<=16 && M18_MAX_SPRITE_HEIGHT<=16 && M18_SPARSE_COLUMN_LIST && !M18_PARTICLES)
        if(s->width==16u && s->height==16u && s->mask && pal &&
           (s->pixel_stride==0u || s->pixel_stride==16u) &&
           (s->mask_stride==0u || s->mask_stride==2u)){
            M18CompositeMaterialRows(s,(uint8_t)sy0,(uint8_t)(sy1-sy0+1),
                (uint8_t)(((uint8_t)(tile_y0+(uint8_t)(s->y+sy0-screen_y0)))*8u+px0),
                (uint8_t)sx0,row_tile_index+col0,count);
            return;
        }
#endif
#endif
        for(uint8_t sy=(uint8_t)sy0;sy<=(uint8_t)sy1;sy++){
            const uint8_t screen_y=(uint8_t)(s->y+sy);
            const uint8_t py=(uint8_t)(tile_y0+(uint8_t)(screen_y-screen_y0));
            const uint8_t src_y=m18_source_y(s,sy);
            uint16_t bits=0xffffu;
#if M18_SPRITE_MASKS
            if(s->mask){
                const uint8_t mstride=s->mask_stride ? s->mask_stride : (uint8_t)((s->width+7u)>>3);
                uintptr_t ma=(uintptr_t)s->mask+(uint16_t)src_y*mstride;
                bits=(uint16_t)((uint16_t)RCPROAM_VM_PGM_READ8(ma)<<8);
                if(s->width>8u) bits|=(uint16_t)RCPROAM_VM_PGM_READ8(ma+1u);
                if(!bits) continue;
            }
#endif
            /* Source x for display x: sx (normal) or width-1-sx (flip). The
             * mask bit for source x is 0x8000>>x.  Normal: pre-shift left by
             * sx0 and test bit15.  Flip: source x = w-1-sx so bit index from
             * MSB decreases; re-align so bit0 tracks the current pixel. */
            uintptr_t src=(uintptr_t)s->pixels+(uint16_t)src_y*stride;
            if(flip){
                bits=(uint16_t)(bits>>(uint8_t)(16u-s->width));
                bits=(uint16_t)(bits>>(uint8_t)sx0);
                src+=(uint8_t)(s->width-1u-(uint8_t)sx0);
            }else{
                bits=(uint16_t)(bits<<(uint8_t)sx0);
                src+=(uint8_t)sx0;
            }
#if JNB_AUDIO
            /* Reject hidden sprite pixels before they can replace scenery.
             * Coordinates are arena/world coordinates, independent of flip. */
            if(rcproam_vm.spi_base!=JNB_MENU_MAP)
            bits&=JnbForegroundVisible((uint16_t)(rcproam_vm.camera_x_px+s->x+sx0),
                                      (uint16_t)(rcproam_vm.camera_y_px+screen_y),flip);
            if(!bits)continue;
#endif
#if defined(__AVR__) && M18_ASM_BLIT && M18_SPRITE_PALETTE_PGM && M18_SPRITE_MATERIALS
            if(pal){
                M18BlitMaterialRow((const uint8_t *)src,pal,bits,row_tile_index+col0,
                    (uint8_t)(py*8u+px0),(uint16_t)count|((uint16_t)flip<<8));
                continue;
            }
#endif
            {
                uint8_t col=col0;
                uint8_t px=px0;
                uint8_t remaining=count;
                while(remaining){
                    uint8_t seg=(uint8_t)(8u-px);
                    uint8_t ri;
                    uint8_t *dst;
                    if(seg>remaining) seg=remaining;
                    ri=(col<RCPROAM_VM_SCAN_COLS)?row_tile_index[col]:0xffu;
                    remaining=(uint8_t)(remaining-seg);
                    /* Unallocated columns already raised overflow. Advance
                     * the source/mask without allocating a discarded row. */
                    if(ri==0xffu){
                        if(flip){bits>>=seg;src-=seg;}else{bits<<=seg;src+=seg;}
                        px=0u;col++;continue;
                    }
                    dst=&rcproam_vm_ram_tiles[(uint16_t)ri*64u+(uint16_t)py*8u+px];
#if M18_SPRITE_MATERIALS
                    if(pal){
#if defined(__AVR__) && M18_ASM_BLIT && M18_SPRITE_PALETTE_PGM
                        if(flip){
                            bits=M18BlitMaterialReverse(dst,(const uint8_t *)src,pal,bits,seg);
                            src-=seg;
                        }else{
                            bits=M18BlitMaterialForward(dst,(const uint8_t *)src,pal,bits,seg);
                            src+=seg;
                        }
#else
                        if(flip){
                            do{ if(bits&1u) *dst=M18_PAL_READ(pal,RCPROAM_VM_PGM_READ8(src));
                                bits>>=1; src--; dst++; }while(--seg);
                        }else{
                            do{ if(bits&0x8000u) *dst=M18_PAL_READ(pal,RCPROAM_VM_PGM_READ8(src));
                                bits<<=1; src++; dst++; }while(--seg);
                        }
#endif
                    }else
#endif
                    {
                        if(flip){
                            do{ if(bits&1u) *dst=RCPROAM_VM_PGM_READ8(src);
                                bits>>=1; src--; dst++; }while(--seg);
                        }else{
                            do{ if(bits&0x8000u) *dst=RCPROAM_VM_PGM_READ8(src);
                                bits<<=1; src++; dst++; }while(--seg);
                        }
                    }
                    px=0u;
                    col++;
                }
            }
        }
        return;
    }
#endif
#if !M18_FAST_ROW_COMPOSITE || M18_MAX_SPRITE_WIDTH > 16
    for(uint8_t sy=(uint8_t)sy0;sy<=(uint8_t)sy1;sy++){
        uint8_t screen_y=(uint8_t)(s->y+sy);
        uint8_t py=(uint8_t)(tile_y0+(uint8_t)(screen_y-screen_y0));
        uint8_t src_y=m18_source_y(s,sy);
#if M18_SPRITE_MASKS
        if(s->mask){
#if M18_MASK16_ROW_CACHE
            /* 16-pixel sprites are common enough to deserve a mask hot path.
             * The old generic span finder called m18_mask_pixel() for nearly
             * every source pixel; each call re-read one PROGMEM mask byte and
             * repeated source-X/Y transforms. For a four-rabbit frame that is
             * roughly a thousand tiny flash mask reads.
             *
             * Here a complete 16-bit mask row is fetched exactly once. Bits
             * then walk in registers while the same opaque spans are emitted.
             * Horizontal flip needs no bit-reversal pass: display x=0 maps to
             * source bit 0 for normal orientation and source bit 15 for flip,
             * so the walking bit simply shifts right or left respectively. */
            if(s->width==16u && (s->mask_stride==0u || s->mask_stride==2u)){
                const uint8_t stride=s->mask_stride ? s->mask_stride : 2u;
                uintptr_t ma=(uintptr_t)s->mask+(uint16_t)src_y*stride;
                uint16_t bits=(uint16_t)((uint16_t)RCPROAM_VM_PGM_READ8(ma)<<8) |
                              (uint16_t)RCPROAM_VM_PGM_READ8(ma+1u);
                uint8_t sx=(uint8_t)sx0;
                if(!bits) continue;
                const uint8_t finish=(uint8_t)sx1;
                uint16_t bit;
                uint8_t flip=0u;
#if M18_SPRITE_FLIPS
                flip=(uint8_t)((s->flags&M18_SPRITE_FLIP_X)!=0u);
#endif
                if(flip){
                    bit=1u;
                    for(uint8_t k=0;k<sx;k++) bit=(uint16_t)(bit<<1);
                }else{
                    bit=0x8000u;
                    for(uint8_t k=0;k<sx;k++) bit=(uint16_t)(bit>>1);
                }
                while(sx<=finish){
                    while(sx<=finish && !(bits&bit)){
                        sx++;
                        bit=flip?(uint16_t)(bit<<1):(uint16_t)(bit>>1);
                    }
                    if(sx>finish) break;
                    {
                        uint8_t first=sx;
                        while(sx<=finish && (bits&bit)){
                            sx++;
                            bit=flip?(uint16_t)(bit<<1):(uint16_t)(bit>>1);
                        }
                        m18_copy_sprite_run_split(s,src_y,first,
                                                  (uint8_t)(sx-first),py,
                                                  fine_x,row_tile_index);
                    }
                }
                continue;
            }
#endif
            {
                uint8_t sx=(uint8_t)sx0;
                const uint8_t finish=(uint8_t)sx1;
                while(sx<=finish){
                    while(sx<=finish && !m18_mask_pixel(s,sx,sy)) sx++;
                    if(sx>finish) break;
                    {
                        uint8_t first=sx;
                        while(sx<=finish && m18_mask_pixel(s,sx,sy)) sx++;
                        m18_copy_sprite_run_split(s,src_y,first,
                                                  (uint8_t)(sx-first),py,
                                                  fine_x,row_tile_index);
                    }
                }
            }
        }else
#endif
        {
            m18_copy_sprite_run_split(s,src_y,(uint8_t)sx0,
                                      (uint8_t)(sx1-sx0+1),py,fine_x,row_tile_index);
        }
    }
#endif
}


#if !M18_ROW_VRAM16
static void m18_get_hot_head_ids(uint16_t map_y,uint16_t map_x,uint8_t ids[2]){
    /* The ordinary single-camera case should not pay another SPI transaction
     * per raster run just to reconstruct tile0/tile1. M18PrepareCamera() has
     * already cached those two IDs for the base camera's 25 source rows.
     * Split sections with a different coarse camera fall back to one 2-byte
     * sequential read for that run. */
    if(m18_camera_heads_valid && map_x==m18_camera_tile_x_cache &&
       map_y>=m18_camera_tile_y_cache){
        uint16_t row=(uint16_t)(map_y-m18_camera_tile_y_cache);
        if(row<RCPROAM_VM_SCAN_ROWS){
            ids[0]=rcproam_vm_row_head[(uint8_t)(row*2u)];
            ids[1]=rcproam_vm_row_head[(uint8_t)(row*2u+1u)];
            return;
        }
    }
    m18_read_map_id_run(map_y,map_x,2u,ids);
}
#endif

#if defined(__AVR__) && M18_ASM_BLIT && JNB_AUDIO && M18_ROW_VRAM16 && RCPROAM_VM_STREAM_BYTES<=252
extern void M18BuildHotRun(uint8_t,uint8_t,uint16_t,uint16_t,uint8_t,uint8_t,uint8_t,uint8_t);
typedef char M18HotLayout[(RCPROAM_VM_HOT_ROW_BYTES==11 &&
    RCPROAM_VM_HOT_GAP==0 && RCPROAM_VM_HOT_RAMOFF_LO==1 &&
    RCPROAM_VM_HOT_RAMOFF_HI==2 && RCPROAM_VM_HOT_STREAM_LO==3 &&
    RCPROAM_VM_HOT_STREAM_HI==4 && RCPROAM_VM_HOT_ADDR_LO==5 &&
    RCPROAM_VM_HOT_ADDR_HI==6 && RCPROAM_VM_HOT_ADDR_BANK==7 &&
    RCPROAM_VM_HOT_COMBO==8 && RCPROAM_VM_HOT_TARGET_LO==9 &&
    RCPROAM_VM_HOT_TARGET_HI==10 &&
    sizeof(m18_exact_edge_ptrs)==M18_VISIBLE_LINES*3u &&
    __builtin_offsetof(RcProAmVmState,spi_base)==0 &&
    __builtin_offsetof(RcProAmVmState,width)==4)?1:-1];
#define m18_build_hot_run M18BuildHotRun
#else
static void m18_build_hot_run(uint8_t run,uint8_t stream_start,
                              uint16_t map_y,uint16_t map_x,
                              uint8_t fine_x,uint8_t tile_y0,
                              uint8_t screen_y0,uint8_t run_len){
    uint8_t *d=&rcproam_vm_hot_rows[(uint16_t)run*RCPROAM_VM_HOT_ROW_BYTES];
    uint8_t *stream=rcproam_vm_row_stream;
    uint8_t *rbase=rcproam_vm_ram_tiles;
    uint8_t pos=stream_start;
    uint8_t gap=stream[pos++];
    uint8_t idx=stream[pos++];
    uint8_t tile0_ram=(uint8_t)(gap==0u);
    uint8_t tile0_idx=idx;
    uint8_t tile1_ram=0u;
    uint8_t tile1_idx=idx;
    uint16_t roff,yp,p0,p1;
    uint32_t aa;
    uint16_t a;
    uint8_t bank;
#if !M18_ROW_VRAM16
    (void)screen_y0;
    (void)run_len;
#endif

    if(fine_x!=0u){
        if(tile0_ram){ gap=stream[pos++]; idx=stream[pos++]; }
        else gap=(uint8_t)(gap-1u);
        tile1_ram=(uint8_t)(gap==0u);
        tile1_idx=idx;
    }

    roff=(uint16_t)idx*RCPROAM_VM_TILE_BYTES;
    yp=(uint16_t)(uintptr_t)&stream[pos];
#if M18_ROW_VRAM16
    {
        uint16_t sy=(uint16_t)(map_y*8u+tile_y0);
        /* Pass 18: ROM tile0/tile1 pointers come from the per-visible-line
         * edge cache, not from this run descriptor.  For RAM overrides keep
         * only the row-0 pointer here; the raster adds its current 0..7 row
         * offset so one descriptor remains valid for the whole <=8-line run. */
        p0=tile0_ram
            ? (uint16_t)(uintptr_t)&rbase[(uint16_t)tile0_idx*64u+fine_x+1u]
            : 0u;
        p1=tile1_ram
            ? (uint16_t)(uintptr_t)&rbase[(uint16_t)tile1_idx*64u+1u]
            : 0u;
        /* tile0/tile1 are supplied by m18_exact_edge_ptrs. Aligned scanlines
         * still stream tile1 because the aligned hot loop consumes that
         * pointer while tile0 is emitted; fine-X already stages tile1 and
         * therefore starts at tile2. The raster adds the source-row stride on
         * each scanline inside this <=8-line run. */
        /* SetMap bounds the complete row-pointer table to one 64-KiB bank,
         * so its row index fits in 16 bits; avoid a 32-bit multiply here. */
        aa=rcproam_vm.spi_base+(uint16_t)(
            (uint16_t)(sy*rcproam_vm.width+map_x+(fine_x?2u:1u))*2u);

        /* Pass 21: patch the already-prepared exact edge cache with the final
         * RAM-tile row starts before the raster sees it.  This moves the two
         * left-edge RAM selections out of active video entirely.  The raster
         * applies fine_x/+1 after loading these row starts, exactly as it does
         * for background row pointers.  Aligned mode never stages tile1, so a
         * tile1 patch is only required for fine-X. */
        if(tile0_ram || (fine_x && tile1_ram)){
            /* Pass 22: report the patched span so the game can restore plain
             * background pointers there next frame (it skips untouched lines
             * when the camera does not move). */
            if(screen_y0<m18_edge_patch_first) m18_edge_patch_first=screen_y0;
            if((uint8_t)(screen_y0+run_len)>m18_edge_patch_end)
                m18_edge_patch_end=(uint8_t)(screen_y0+run_len);
#if defined(__AVR__) && M18_ASM_BLIT && JNB_AUDIO
            M18PatchEdgeStrip(m18_exact_edge_ptrs+(uint16_t)screen_y0*3u,
                (uint16_t)(uintptr_t)&rbase[(uint16_t)tile0_idx*64u+(uint16_t)tile_y0*8u],
                (uint16_t)(uintptr_t)&rbase[(uint16_t)tile1_idx*64u+(uint16_t)tile_y0*8u],
                (uint8_t)(run_len | (tile0_ram?16u:0u) | ((fine_x && tile1_ram)?32u:0u)));
#else
            for(uint8_t q=0u;q<run_len;q++){
                uint8_t py=(uint8_t)(tile_y0+q);
                uint16_t ei=(uint16_t)(screen_y0+q)*2u;
                if(tile0_ram)
                    M18EdgeSet(ei,(uint16_t)(uintptr_t)
                        &rbase[(uint16_t)tile0_idx*64u+(uint16_t)py*8u]);
                if(fine_x && tile1_ram)
                    M18EdgeSet((uint16_t)(ei+1u),(uint16_t)(uintptr_t)
                        &rbase[(uint16_t)tile1_idx*64u+(uint16_t)py*8u]);
            }
#endif
        }
    }
#else
    {
        uint8_t ids[2];
        m18_get_hot_head_ids(map_y,map_x,ids);
        p0=tile0_ram
            ? (uint16_t)(uintptr_t)&rbase[(uint16_t)tile0_idx*64u+fine_x+1u]
            : (uint16_t)(rcproam_vm_flash_tiles_base+(uint16_t)ids[0]*64u+fine_x+1u);
        p1=tile1_ram
            ? (uint16_t)(uintptr_t)&rbase[(uint16_t)tile1_idx*64u+1u]
            : (uint16_t)(rcproam_vm_flash_tiles_base+(uint16_t)ids[1]*64u+1u);
        aa=rcproam_vm.spi_base+(uint32_t)map_y*rcproam_vm.width+map_x+1u;
    }
#endif
    a=(uint16_t)aa;
    bank=(uint8_t)(aa>>16);

    d[RCPROAM_VM_HOT_GAP]=gap;
    d[RCPROAM_VM_HOT_RAMOFF_LO]=(uint8_t)roff;
    d[RCPROAM_VM_HOT_RAMOFF_HI]=(uint8_t)(roff>>8);
    d[RCPROAM_VM_HOT_STREAM_LO]=(uint8_t)yp;
    d[RCPROAM_VM_HOT_STREAM_HI]=(uint8_t)(yp>>8);
#if JNB_AUDIO
    (void)p0;(void)p1;
#endif
#if !JNB_AUDIO
    d[RCPROAM_VM_HOT_TILE0PTR_LO]=(uint8_t)p0;
    d[RCPROAM_VM_HOT_TILE0PTR_HI]=(uint8_t)(p0>>8);
    d[RCPROAM_VM_HOT_TILE1PTR_LO]=(uint8_t)p1;
    d[RCPROAM_VM_HOT_TILE1PTR_HI]=(uint8_t)(p1>>8);
#endif
    d[RCPROAM_VM_HOT_ADDR_LO]=(uint8_t)a;
    d[RCPROAM_VM_HOT_ADDR_HI]=(uint8_t)(a>>8);
    d[RCPROAM_VM_HOT_ADDR_BANK]=bank;
    d[RCPROAM_VM_HOT_COMBO]=(uint8_t)((tile0_ram?1u:0u) |
        (tile1_ram?2u:0u) | (uint8_t)(fine_x<<2) | (uint8_t)(tile_y0<<5));
    d[RCPROAM_VM_HOT_TARGET_LO]=0;
    d[RCPROAM_VM_HOT_TARGET_HI]=0;
}
#endif

#if M18_SPARSE_COLUMN_LIST
#if M18_PARTICLES
#define M18_SPARSE_COL_CAP ((uint8_t)(M18_MAX_SPRITES*3u+M18_MAX_PARTICLES*2u))
#else
#define M18_SPARSE_COL_CAP ((uint8_t)(M18_MAX_SPRITES*3u))
#endif
static uint8_t m18_sparse_add_col(uint8_t *cols,uint8_t n,uint8_t col){
    uint8_t i=0u;
    while(i<n && cols[i]<col) i++;
    if(i<n && cols[i]==col) return n;
    if(n>=M18_SPARSE_COL_CAP){ m18_sprite_overflow=1u; return n; }
    for(uint8_t j=n;j>i;j--) cols[j]=cols[(uint8_t)(j-1u)];
    cols[i]=col;
    return (uint8_t)(n+1u);
}
#endif

#if M18_SPARSE_COLUMN_LIST && !M18_PARTICLES
#if defined(__AVR__) && M18_ASM_BLIT && !M18_KEEP_RAM_TILES_LIST
extern uint8_t M18AllocateSpriteColumns(const uint8_t *,uint8_t,uint8_t *,uint8_t);
#define M18_USE_ASM_ALLOCATE 1
#else
#define M18_USE_ASM_ALLOCATE 0
#endif
#if defined(__AVR__) && M18_ASM_BLIT && M18_SPRITE_VIEW_MASKS && M18_SPRITE_MATERIALS && M18_SPRITE_FLIPS && M18_MAX_SPRITES==4 && M18_MAX_SPRITE_WIDTH==16 && M18_MAX_SPRITE_HEIGHT==16 && RCPROAM_VM_VISIBLE_W_PX==240 && M18_VISIBLE_LINES<=168
#include "videoModeRcProAm/m18_collect.h"
#define M18_USE_ASM_COLLECT 1
#include <stddef.h>
typedef char M18CollectLayout[(sizeof(M18Sprite)==16 && offsetof(M18Sprite,x)==0 &&
    offsetof(M18Sprite,y)==2 && offsetof(M18Sprite,width)==4 && offsetof(M18Sprite,height)==5 &&
    offsetof(M18Sprite,pixels)==8 && offsetof(M18Sprite,view_mask)==15)?1:-1];
#else
#define M18_USE_ASM_COLLECT 0
#include "videoModeRcProAm/m18_collect_ref.inc"
#endif
#endif

static uint16_t m18_clamp_section_x(uint16_t x){
    uint32_t map_px=(uint32_t)rcproam_vm.width*8u;
    uint16_t max=map_px>RCPROAM_VM_VISIBLE_W_PX
        ? (uint16_t)(map_px-RCPROAM_VM_VISIBLE_W_PX) : 0u;
    return x>max?max:x;
}

static uint16_t m18_clamp_section_y(uint16_t y,uint8_t section_h){
    uint32_t map_px=(uint32_t)rcproam_vm.height*8u;
    uint16_t max=map_px>section_h ? (uint16_t)(map_px-section_h) : 0u;
    return y>max?max:y;
}

#if M18_PARTICLES
static const uint8_t *m18_particle_base;
static uint8_t m18_particle_count;
static uint8_t m18_particle_stride;
void M18SetParticles(const void *base,uint8_t count,uint8_t stride){
    if(count>M18_MAX_PARTICLES) count=M18_MAX_PARTICLES;
    m18_particle_base=(const uint8_t *)base;
    m18_particle_count=base?count:0u;
    m18_particle_stride=stride;
}
static inline const M18Particle *m18_particle(uint8_t i){
    return (const M18Particle *)(const void *)(m18_particle_base+(uint16_t)i*m18_particle_stride);
}
#endif

#if M18_USE_ASM_FRAME
typedef char M18FrameLayout[(sizeof(M18Sprite)==16 && sizeof(M18DisplayListEntry)==7 &&
    __builtin_offsetof(M18DisplayListEntry,scanline)==0 &&
    __builtin_offsetof(M18DisplayListEntry,command)==1 &&
    __builtin_offsetof(M18DisplayListEntry,camera_x_px)==2 &&
    __builtin_offsetof(M18DisplayListEntry,camera_y_px)==4 &&
    __builtin_offsetof(M18DisplayListEntry,view_mask)==6 &&
    __builtin_offsetof(RcProAmVmState,width)==4 &&
    __builtin_offsetof(RcProAmVmState,height)==6 &&
    __builtin_offsetof(RcProAmVmState,camera_x_px)==8 &&
    __builtin_offsetof(RcProAmVmState,camera_y_px)==10 &&
    RCPROAM_VM_SCAN_COLS==31 && M18_SPARSE_COL_CAP==12 && M18_RASTER_RUNS_MAX==23)?1:-1];
#else
uint8_t M18ProcessSprites(const M18Sprite *sprites,uint8_t count){
    uint8_t row_tile_index[RCPROAM_VM_SCAN_COLS];
#if M18_PARTICLES
    /* Per-frame template geometry cache: width (0 = inactive), height, view. */
    uint8_t part_w[M18_MAX_PARTICLES], part_h[M18_MAX_PARTICLES], part_v[M18_MAX_PARTICLES];
    for(uint8_t i=0;i<M18_MAX_PARTICLES;i++){
        part_w[i]=0u;
        if(i>=m18_particle_count) continue;
        {
            const M18Particle *p=m18_particle(i);
            const M18Sprite *t;
            if(p->tmpl==0xffu) continue;
            t=&m18_particle_templates[M18_PARTICLE_TMPL(p->tmpl)];
            part_w[i]=RCPROAM_VM_PGM_READ8((uintptr_t)&t->width);
            part_h[i]=RCPROAM_VM_PGM_READ8((uintptr_t)&t->height);
#if M18_SPRITE_VIEW_MASKS
            part_v[i]=RCPROAM_VM_PGM_READ8((uintptr_t)&t->view_mask);
#else
            part_v[i]=0xffu;
#endif
        }
    }
#endif
    uint8_t out=0;
    uint8_t run=0;
    uint8_t section_start=0;
    uint16_t section_x=rcproam_vm.camera_x_px;
    uint16_t section_y=rcproam_vm.camera_y_px;
#if M18_SPRITE_VIEW_MASKS
    uint8_t section_view=M18_VIEW_ALL;
#endif
    const M18DisplayListEntry *dl=m18_display_list;
    uint8_t split_count=0;

    /* Scanline-zero commands establish the first section; they are not a
     * split and therefore do not consume M18_MAX_SPLITS. Multiple commands on
     * one line are legal, which leaves room for future non-camera commands. */
    while(dl && M18_DL8(dl,scanline)==0u){
        if(M18_DL8(dl,command)==M18_DL_CMD_SET_CAMERA){
            section_x=M18_DL16(dl,camera_x_px);
            section_y=M18_DL16(dl,camera_y_px);
#if M18_SPRITE_VIEW_MASKS
        }else if(M18_DL8(dl,command)==M18_DL_CMD_SET_VIEW){
            section_view=M18_DL8(dl,view_mask);
#endif
        }
        dl++;
    }

    if(!sprites && count){ m18_sprite_overflow=1u; count=0; }
    else m18_sprite_overflow=0u;
    if(count>M18_MAX_SPRITES){ count=M18_MAX_SPRITES; m18_sprite_overflow=1u; }
    RcProAmVmResetRamTiles();

    while(section_start<RCPROAM_VM_VISIBLE_H_PX){
        uint8_t section_end=RCPROAM_VM_VISIBLE_H_PX;
        const M18DisplayListEntry *event=0;

        if(dl && M18_DL8(dl,scanline)!=M18_DL_END_SCANLINE){
            if(M18_DL8(dl,scanline)<section_start){
                m18_sprite_overflow=1u;
                while(dl && M18_DL8(dl,scanline)<section_start && M18_DL8(dl,scanline)!=M18_DL_END_SCANLINE) dl++;
            }
            if(dl && M18_DL8(dl,scanline)!=M18_DL_END_SCANLINE){
                section_end=M18_DL8(dl,scanline);
                event=dl;
            }
        }
        if(section_end>RCPROAM_VM_VISIBLE_H_PX) section_end=RCPROAM_VM_VISIBLE_H_PX;

        if(section_end>section_start){
            uint8_t section_h=(uint8_t)(section_end-section_start);
            uint16_t cx=m18_clamp_section_x(section_x);
            uint16_t cy=m18_clamp_section_y(section_y,section_h);
            uint8_t line=section_start;
            while(line<section_end){
#if JNB_AUDIO && defined(__AVR__)
                /* Between runs the previous column map is dead. Borrow its
                 * 31 bytes for the audio decoder state, keeping music fed
                 * through long sprite rebuilds without growing the stack. */
                if(!JNB_STREAMING() && /* live music: by interrupt */
                   (uint8_t)(jnb_audio_write-GPIOR0)<192u)
                    JnbAudioFillBorrow(row_tile_index);
#endif
                uint16_t world_y=(uint16_t)(cy+(uint16_t)(line-section_start));
                uint16_t map_y=(uint16_t)(world_y>>3);
                uint16_t map_x=(uint16_t)(cx>>3);
                uint8_t tile_y0=(uint8_t)(world_y&7u);
                uint8_t fine_x=(uint8_t)(cx&7u);
                uint8_t run_len=(uint8_t)(8u-tile_y0);
#if M18_SPARSE_COLUMN_LIST
                uint8_t touched_cols[M18_SPARSE_COL_CAP];
                uint8_t touched_count=0u;
                uint8_t active_sprites[M18_MAX_SPRITES];
                uint8_t active_count=0u;
#if M18_PARTICLES
                uint8_t active_parts[M18_MAX_PARTICLES];
                uint8_t part_count=0u;
#endif
#else
                uint32_t touched=0;
#endif
#if !M18_USE_ASM_ALLOCATE
                uint8_t previous_col=0,have_previous=0;
#endif
                uint8_t stream_start=out;

                if(run_len>(uint8_t)(section_end-line)) run_len=(uint8_t)(section_end-line);
                if(run>=M18_RASTER_RUNS_MAX){
                    m18_sprite_overflow=1u;
                    goto finish_runs;
                }
                m18_raster_run_starts[run]=line;

#if M18_SPARSE_COLUMN_LIST && !M18_PARTICLES
#if !M18_SPRITE_VIEW_MASKS
                const uint8_t section_view=0xffu;
#endif
#if M18_USE_ASM_COLLECT
                uint16_t collected=M18CollectSpriteColumns(sprites,count,section_view,line,
                    run_len,fine_x,active_sprites,touched_cols
#if M18_OPAQUE_CELLS
                    ,row_tile_index
#endif
                    );
#else
                uint16_t collected=m18_collect_sprite_columns_c(sprites,count,section_view,line,
                    run_len,fine_x,active_sprites,touched_cols);
#endif
                touched_count=(uint8_t)collected;
                active_count=(uint8_t)(collected>>8);
#else
                for(uint8_t i=0;i<count;i++){
                    const M18Sprite *s=&sprites[i];
                    int16_t left,right;
                    uint8_t first_col,last_col;
#if M18_SPRITE_VIEW_MASKS
                    if(!m18_sprite_visible_in_view(s,section_view)) continue;
#endif
                    if(!m18_sprite_supported(s)){
                        if(s && (s->pixels || s->width || s->height)) m18_sprite_overflow=1u;
                        continue;
                    }
                    if((int16_t)(s->y+s->height-1)<(int16_t)line ||
                       s->y>=(int16_t)(line+run_len)) continue;
                    left=(int16_t)(fine_x+s->x);
                    right=(int16_t)(left+s->width-1);
                    if(left<(int16_t)fine_x) left=fine_x;
                    if(right>(int16_t)(fine_x+RCPROAM_VM_VISIBLE_W_PX-1u))
                        right=(int16_t)(fine_x+RCPROAM_VM_VISIBLE_W_PX-1u);
                    if(left>right) continue;
                    first_col=(uint8_t)((uint16_t)left>>3);
                    last_col=(uint8_t)((uint16_t)right>>3);
                    if(last_col>=RCPROAM_VM_SCAN_COLS) last_col=RCPROAM_VM_SCAN_COLS-1u;
#if M18_SPARSE_COLUMN_LIST
                    if(active_count<M18_MAX_SPRITES) active_sprites[active_count++]=i;
                    else m18_sprite_overflow=1u;
                    for(uint8_t col=first_col;col<=last_col;col++)
                        touched_count=m18_sparse_add_col(touched_cols,touched_count,col);
#else
                    for(uint8_t col=first_col;col<=last_col;col++) touched|=(uint32_t)1UL<<col;
#endif
                }

#endif

#if M18_PARTICLES && M18_SPARSE_COLUMN_LIST
                for(uint8_t i=0;i<M18_MAX_PARTICLES;i++){
                    const uint8_t w=part_w[i];
                    const M18Particle *p;
                    int16_t sx,sy,left,right;
                    uint8_t first_col,last_col;
                    if(!w) continue;
#if M18_SPRITE_VIEW_MASKS
                    if(!(part_v[i]&section_view)) continue;
#endif
                    p=m18_particle(i);
                    sy=(int16_t)((int16_t)section_start+p->y-(int16_t)cy);
                    if((int16_t)(sy+part_h[i]-1)<(int16_t)line || sy>=(int16_t)(line+run_len)) continue;
                    sx=(int16_t)(p->x-(int16_t)cx);
                    left=(int16_t)(fine_x+sx);
                    right=(int16_t)(left+w-1);
                    if(left<(int16_t)fine_x) left=fine_x;
                    if(right>(int16_t)(fine_x+RCPROAM_VM_VISIBLE_W_PX-1u))
                        right=(int16_t)(fine_x+RCPROAM_VM_VISIBLE_W_PX-1u);
                    if(left>right) continue;
                    first_col=(uint8_t)((uint16_t)left>>3);
                    last_col=(uint8_t)((uint16_t)right>>3);
                    if(last_col>=RCPROAM_VM_SCAN_COLS) last_col=RCPROAM_VM_SCAN_COLS-1u;
                    active_parts[part_count++]=i;
                    for(uint8_t col=first_col;col<=last_col;col++)
                        touched_count=m18_sparse_add_col(touched_cols,touched_count,col);
                }
#endif
                /* Most raster runs do not intersect a sprite.  The original
                 * display-list path still paid the full 31-column lookup clear,
                 * 31 variable 32-bit bit tests, and a second all-sprite pass for
                 * those empty runs.  On AVR that constant work dominates a
                 * sparse scene (and explains why one rabbit cost almost as much
                 * as four).  An empty run needs only an end sentinel plus its
                 * ordinary hot descriptor. */
#if M18_SPARSE_COLUMN_LIST
                if(!touched_count){
#else
                if(!touched){
#endif
                    rcproam_vm_row_stream[out++]=RCPROAM_VM_ROW_END;
                    rcproam_vm_row_stream[out++]=0;
                    m18_build_hot_run(run,stream_start,map_y,map_x,fine_x,tile_y0,line,run_len);
                    run++;
                    line=(uint8_t)(line+run_len);
                    continue;
                }

#if M18_SPARSE_COLUMN_LIST
                /* The 16x16/four-sprite profile can contribute at most three
                 * source columns per sprite. Keep a sorted unique list rather
                 * than clearing/scanning all 31 columns and doing variable
                 * 32-bit bit shifts on an 8-bit AVR. */
#if M18_USE_ASM_ALLOCATE
                out=M18AllocateSpriteColumns(touched_cols,touched_count,row_tile_index,out);
#else
                for(uint8_t k=0;k<touched_count;k++){
                    uint8_t col=touched_cols[k];
                    row_tile_index[col]=0xffu;
                    if(rcproam_vm_ram_tile_used>=M18_RAM_TILES){
                        m18_sprite_overflow=1u;
                        continue;
                    }
                    {
                        uint8_t ri=rcproam_vm_ram_tile_used++;
                        row_tile_index[col]=ri;
#if M18_KEEP_RAM_TILES_LIST
                        rcproam_vm_ram_tile_cell[ri]=((uint16_t)run<<8)|col;
#endif
                        rcproam_vm_row_stream[out++]=have_previous
                            ? (uint8_t)(col-previous_col-1u) : col;
                        rcproam_vm_row_stream[out++]=ri;
                        previous_col=col; have_previous=1u;
                    }
                }
                rcproam_vm_row_stream[out++]=RCPROAM_VM_ROW_END;
                rcproam_vm_row_stream[out++]=0;
#endif

#if defined(__AVR__) && M18_ASM_BLIT && JNB_AUDIO
                extern void M18RestoreSpriteColumns(uint16_t,uint16_t,const uint8_t *,uint8_t,const uint8_t *,uint8_t,uint8_t);
                M18RestoreSpriteColumns(map_y,map_x,touched_cols,touched_count,row_tile_index,tile_y0,run_len);
#else
                for(uint8_t k=0;k<touched_count;){
                    uint8_t first=touched_cols[k];
                    if(row_tile_index[first]==0xffu){ k++; continue; }
                    uint8_t span=1u;
                    while((uint8_t)(k+span)<touched_count &&
                          touched_cols[(uint8_t)(k+span)]==(uint8_t)(first+span) &&
                          row_tile_index[touched_cols[(uint8_t)(k+span)]]!=0xffu)
                        span++;
                    m18_init_background_run(map_y,map_x,first,span,row_tile_index,tile_y0,run_len);
                    k=(uint8_t)(k+span);
                }
#endif
                for(uint8_t k=0;k<active_count;k++){
                    uint8_t i=active_sprites[k];
#if defined(__AVR__) && M18_ASM_BLIT && M18_SPRITE_PALETTE_PGM && JNB_AUDIO && M18_SPRITE_MASKS && M18_SPRITE_MATERIALS && M18_SPRITE_FLIPS && M18_MAX_SPRITE_WIDTH<=16 && M18_MAX_SPRITE_HEIGHT<=16 && !M18_PARTICLES
                    extern void M18CompositeSpriteRun(const M18Sprite *,uint8_t,uint8_t,uint8_t,uint8_t,const uint8_t *);
                    M18CompositeSpriteRun(&sprites[i],line,run_len,tile_y0,fine_x,row_tile_index);
#else
                    m18_composite_sprite_run_split(&sprites[i],line,run_len,tile_y0,fine_x,row_tile_index);
#endif
                }
#if M18_PARTICLES
                for(uint8_t k=0;k<part_count;k++){
                    const M18Particle *p=m18_particle(active_parts[k]);
                    M18Sprite tmp;
#ifdef __AVR__
                    memcpy_P(&tmp,&m18_particle_templates[M18_PARTICLE_TMPL(p->tmpl)],sizeof(tmp));
#else
                    memcpy(&tmp,&m18_particle_templates[M18_PARTICLE_TMPL(p->tmpl)],sizeof(tmp));
#endif
#if M18_SPRITE_MATERIALS
                    if(M18_PARTICLE_PAL(p->tmpl)){
                        const uint8_t *const *pp=&m18_particle_palettes[M18_PARTICLE_PAL(p->tmpl)-1u];
#ifdef __AVR__
                        tmp.palette=(const uint8_t *)pgm_read_word(pp);
#else
                        tmp.palette=*pp;
#endif
                    }
#endif
                    tmp.x=(int16_t)(p->x-(int16_t)cx);
                    tmp.y=(int16_t)((int16_t)section_start+p->y-(int16_t)cy);
                    m18_composite_sprite_run_split(&tmp,line,run_len,tile_y0,fine_x,row_tile_index);
                }
#endif
#else
                memset(row_tile_index,0xff,sizeof(row_tile_index));
                for(uint8_t col=0;col<RCPROAM_VM_SCAN_COLS;col++){
                    if(!(touched&((uint32_t)1UL<<col))) continue;
                    if(rcproam_vm_ram_tile_used>=M18_RAM_TILES){ m18_sprite_overflow=1u; continue; }
                    {
                        uint8_t ri=rcproam_vm_ram_tile_used++;
                        row_tile_index[col]=ri;
#if M18_KEEP_RAM_TILES_LIST
                        rcproam_vm_ram_tile_cell[ri]=((uint16_t)run<<8)|col;
#endif
                        rcproam_vm_row_stream[out++]=have_previous
                            ? (uint8_t)(col-previous_col-1u) : col;
                        rcproam_vm_row_stream[out++]=ri;
                        previous_col=col; have_previous=1u;
                    }
                }
                rcproam_vm_row_stream[out++]=RCPROAM_VM_ROW_END;
                rcproam_vm_row_stream[out++]=0;

                {
                    uint8_t col=0;
                    while(col<RCPROAM_VM_SCAN_COLS){
                        if(row_tile_index[col]==0xffu){ col++; continue; }
                        {
                            uint8_t first=col,span=1u;
                            while((uint8_t)(first+span)<RCPROAM_VM_SCAN_COLS &&
                                  row_tile_index[(uint8_t)(first+span)]!=0xffu) span++;
                            m18_init_background_run(map_y,map_x,first,span,row_tile_index,tile_y0,run_len);
                            col=(uint8_t)(first+span);
                        }
                    }
                }
                for(uint8_t i=0;i<count;i++){
#if M18_SPRITE_VIEW_MASKS
                    if(!m18_sprite_visible_in_view(&sprites[i],section_view)) continue;
#endif
                    m18_composite_sprite_run_split(&sprites[i],line,run_len,tile_y0,fine_x,row_tile_index);
                }
#endif

                m18_build_hot_run(run,stream_start,map_y,map_x,fine_x,tile_y0,line,run_len);
                run++;
                line=(uint8_t)(line+run_len);
            }
        }

        section_start=section_end;
        if(section_start>=RCPROAM_VM_VISIBLE_H_PX) break;
        if(!event){ break; }

        if(split_count>=M18_MAX_SPLITS){
            m18_sprite_overflow=1u;
            dl=0;
            break;
        }
        split_count++;
        do{
            if(M18_DL8(event,command)==M18_DL_CMD_SET_CAMERA){
                section_x=M18_DL16(event,camera_x_px);
                section_y=M18_DL16(event,camera_y_px);
#if M18_SPRITE_VIEW_MASKS
            }else if(M18_DL8(event,command)==M18_DL_CMD_SET_VIEW){
                section_view=M18_DL8(event,view_mask);
#endif
            }
            dl++;
            event=(dl && M18_DL8(dl,scanline)==section_start &&
                   M18_DL8(dl,scanline)!=M18_DL_END_SCANLINE)?dl:0;
        }while(event);
    }

finish_runs:
    if(run==0u){
        /* A malformed list must never leave the raster without a valid run. */
        m18_raster_run_starts[0]=0u;
        m18_raster_run_starts[1]=M18_DL_END_SCANLINE;
        m18_raster_run_count=1u;
        m18_sprite_overflow=1u;
    }else{
        m18_raster_run_starts[run]=M18_DL_END_SCANLINE;
        m18_raster_run_count=run;
    }
    m18_raster_run_index=0u;
    RcProAmVmFinalizeHotTargets();
    RcProAmVmPublishFrame();
    return (uint8_t)!m18_sprite_overflow;
}

#endif /* M18_USE_ASM_FRAME */
#endif /* M18_DISPLAY_LIST */


void RcProAmVmSelectScanRow(uint8_t source_row){
#if M18_ROW_VRAM16
    (void)source_row;
    rcproam_vm_prearm_addr[0]=0u;
    rcproam_vm_prearm_addr[1]=0u;
    rcproam_vm_prearm_addr[2]=0u;
#else
    uint16_t a=(uint16_t)(rcproam_vm_row_addr[source_row]+1u);
    uint8_t bank=rcproam_vm_row_bank[source_row];
    if(a==0) bank++;
    rcproam_vm_prearm_addr[0]=(uint8_t)a;
    rcproam_vm_prearm_addr[1]=(uint8_t)(a>>8);
    rcproam_vm_prearm_addr[2]=bank;
#endif
}

void RcProAmVmPrepareScanline(uint8_t visible_line){
    uint16_t sy=(uint16_t)rcproam_vm.fine_y+(uint16_t)visible_line;
    uint8_t source_row=(uint8_t)(sy>>3);
    if(source_row>=RCPROAM_VM_SCAN_ROWS) source_row=RCPROAM_VM_SCAN_ROWS-1u;
    rcproam_vm_scan_source_row=source_row;
    rcproam_vm_scan_tile_y=(uint8_t)(sy&7u);
    rcproam_vm_scan_row_stream=rcproam_vm_row_start[source_row];
    rcproam_vm_scan_fine_x=rcproam_vm.fine_x;
    RcProAmVmSelectScanRow(source_row);
    rcproam_vm_prearm_enable=1;
}
