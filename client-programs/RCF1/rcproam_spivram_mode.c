#include "rcproam_spivram_mode.h"
#include "assets/results_assets.h"
#if defined(__AVR__) && RCP_VM_ASM_BUILDERS
#include <stddef.h>
/* Fixed offsets used by rcproam_vm_builders.s; fail on an ABI change. */
_Static_assert(sizeof(RcProAmVmState)==14 &&
    offsetof(RcProAmVmState,spi_base)==0 && offsetof(RcProAmVmState,width)==4 &&
    offsetof(RcProAmVmState,height)==6 && offsetof(RcProAmVmState,camera_x_px)==8 &&
    offsetof(RcProAmVmState,camera_y_px)==10,"frame-builder state ABI");
_Static_assert(RCPROAM_VM_SCAN_ROWS==25 && RCPROAM_VM_HOT_ROW_BYTES==15 &&
    RCPROAM_VM_HOT_TILE0PTR_LO==5 && RCPROAM_VM_HOT_TILE0PTR_HI==6 &&
    RCPROAM_VM_HOT_TILE1PTR_LO==7 && RCPROAM_VM_HOT_TILE1PTR_HI==8 &&
    RCPROAM_VM_HOT_COMBO==12 && RCPROAM_VM_EDGE_BYTES==400 &&
    offsetof(RcProAmVmState,fine_x)==12,"frame-builder hot-row ABI");
#endif

#ifdef __AVR__
#include <avr/pgmspace.h>
#define RCPROAM_VM_PGM_READ8(a) pgm_read_byte((const uint8_t *)(uintptr_t)(a))
#else
/* Host validation cannot dereference AVR program space; pixel cache contents
 * are timing-neutral there, so use zero while preserving address generation. */
#define RCPROAM_VM_PGM_READ8(a) ((void)(a),0u)
#endif

/* Stock Uzebox SPI-RAM ABI.  Kept as externs here so this directory still
 * host-compiles for structural validation without importing the AVR kernel. */
extern uint8_t SpiRamReadU8(uint8_t bank, uint16_t addr);

RcProAmVmState rcproam_vm;
uint16_t rcproam_vm_row_addr[RCPROAM_VM_SCAN_ROWS];
/* Pass232: SetMap keeps the whole map (and the screen band) inside one
 * 64 KiB bank, so one bank byte replaces the old 25-entry row_bank[]
 * (24 bytes of SRAM back for the stack). */
uint8_t rcproam_vm_map_bank;
volatile uint16_t rcproam_vm_test_camera_base;
volatile uint8_t rcproam_vm_test_fine_x;
volatile uint8_t rcproam_vm_test_fine_y;
volatile uint8_t rcproam_vm_prearm_addr[3];
volatile uint8_t rcproam_vm_prearm_enable;
volatile uint8_t rcproam_vm_prefetch0;
uint8_t rcproam_vm_row_head[RCPROAM_VM_SCAN_ROWS * 2u];
uint8_t rcproam_vm_hot_rows[RCPROAM_VM_HOT_ROWS_STORAGE];
uint8_t rcproam_vm_edge_pixels[RCPROAM_VM_EDGE_BYTES];
uint8_t rcproam_vm_overlay_first_row;
uint8_t rcproam_vm_overlay_row_count;
volatile uint8_t rcproam_vm_scan_source_row;
volatile uint8_t rcproam_vm_scan_tile_y;
uint8_t rcproam_vm_hud_fine_x,rcproam_vm_hud_fine_y;
uint8_t rcproam_vm_hud_active;
uint8_t rcproam_vm_analysis;
volatile uint8_t rcproam_vm_scan_row_stream;
volatile uint8_t rcproam_vm_scan_fine_x;
volatile uint16_t rcproam_vm_flash_tiles_base;

/* Pass222: rcproam_vm_ram_tiles is defined in rcproam_car_blit.s inside the
 * page-aligned .rcp_aligned section (with the car palette buffer), so the
 * assembly compositor can address tiles and palette without carries. */
/* Pass235: the pool size comes from the Makefile (RCPROAM_RAM_TILES), which
 * also places the palette page right after the tiles. */
#if RCPROAM_VM_RAM_TILE_STORAGE < 16 || RCPROAM_VM_RAM_TILE_STORAGE > 36
#error RCPROAM_VM_RAM_TILES must be 16..36 (the Makefile places the palette page after the pool)
#endif
uint16_t rcproam_vm_ram_tiles_list[RCPROAM_VM_RAM_TILES];
uint8_t rcproam_vm_ram_tile_used;
uint8_t rcproam_vm_row_start[RCPROAM_VM_SCAN_ROWS];
uint8_t rcproam_vm_row_stream[RCPROAM_VM_STREAM_STORAGE];

static uint8_t *rcproam_vm_build_stream_base(void){
    return rcproam_vm_row_stream;
}

uint8_t *RcProAmVmBuildRamTilePtr(uint8_t index){
    if(index>=RCPROAM_VM_RAM_TILES) return 0;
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
    /* Keep the complete <=64K logical map inside one 64K SPI window.  This
     * makes every row address a 16-bit add while retaining a full 24-bit base. */
    if(((spi_base & 0xffffUL)+cells)>65536UL) return 0;
    rcproam_vm.spi_base=spi_base;
    rcproam_vm_map_bank=(uint8_t)(spi_base>>16);
    rcproam_vm.width=width;
    rcproam_vm.height=height;
    RcProAmVmSetCamera(0,0);
    return 1;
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

/* Pass232: screen band. The top band_rows screen rows stream from their own
 * SPI map (band_addr + row*band_stride, bank 0) instead of the camera's
 * track rows: a static or independently scrolled section (race banner, HUD)
 * with no raster change -- every row record already carries its own SPI
 * address. The band shares the camera's fine X/Y, so it is pixel-exact when
 * the camera is tile-aligned (the race start does that). */
uint8_t  rcproam_vm_band_rows;
uint8_t  rcproam_vm_band_stride;
uint8_t  rcproam_vm_band_sprites;
uint16_t rcproam_vm_band_addr;

#if !defined(__AVR__) || !RCP_VM_ASM_BUILDERS
void RcProAmVmBuildRowAddresses(void){
    uint16_t tile_x=(uint16_t)(rcproam_vm.camera_x_px>>3);
    uint16_t tile_y=(uint16_t)(rcproam_vm.camera_y_px>>3);
    uint32_t base=rcproam_vm.spi_base;
    for(uint8_t r=0;r<RCPROAM_VM_SCAN_ROWS;r++){
        uint16_t y=(uint16_t)(tile_y+r);
        if(y>=rcproam_vm.height) y=(uint16_t)(rcproam_vm.height-1u);
        uint32_t a=base+(uint32_t)y*rcproam_vm.width+tile_x;
        if(r<rcproam_vm_band_rows) a=(uint32_t)rcproam_vm_band_addr+(uint16_t)r*rcproam_vm_band_stride;
        rcproam_vm_row_addr[r]=(uint16_t)a;
    }
}
#endif


void RcProAmVmRefreshRowHeads(void){
    for(uint8_t r=0;r<RCPROAM_VM_SCAN_ROWS;r++){
        uint16_t a=rcproam_vm_row_addr[r];
        uint8_t bank=r<rcproam_vm_band_rows?0u:rcproam_vm_map_bank;
        rcproam_vm_row_head[(uint8_t)(r*2u)]=SpiRamReadU8(bank,a);
        a++;
        if(a==0) bank++;
        rcproam_vm_row_head[(uint8_t)(r*2u+1u)]=SpiRamReadU8(bank,a);
    }
}

/* Analysis records intentionally retain the fields used by its independent
 * scrolling background. Keep this infrequent path in C; the original builder
 * below remains an independent reference for both race and analysis records. */
__attribute__((optimize("Os"),noinline)) void RcProAmVmBuildAnalysisRows(void){
    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++){
        uint8_t *d=&rcproam_vm_hot_rows[(uint16_t)row*RCPROAM_VM_HOT_ROW_BYTES];
        uint8_t combo=0;
        for(uint8_t k=0;k<2;k++){
            uint8_t id=rcproam_vm_row_head[row*2u+k];
            uint16_t p;
            if(id&128u){ p=(uint16_t)(uintptr_t)(rcproam_vm_ram_tiles+(uint16_t)(id&127u)*64u+1u); combo|=(uint8_t)(1u<<k); }
            else p=(uint16_t)(rcproam_vm_flash_tiles_base+1u);
            d[5u+k*2u]=(uint8_t)p; d[6u+k*2u]=(uint8_t)(p>>8);
        }
        uint16_t a=(uint16_t)(rcproam_vm_row_addr[row]+1u);
        d[9]=(uint8_t)a; d[10]=(uint8_t)(a>>8); d[11]=0; d[12]=combo;
    }
    RcProAmVmFinalizeHotTargets();
}

#if !defined(__AVR__) || !RCP_VM_ASM_BUILDERS
void RcProAmVmBuildHotRows(void){
    /* Sparse hot-row builder. Rows outside the union of current sprite
     * rectangles bypass override-stream parsing and use the straight ROM path. */
    uint8_t *hot=rcproam_vm_hot_rows;
    uint8_t *stream=rcproam_vm_build_stream_base();
    uint8_t *rbase=rcproam_vm_ram_tiles;
    const uint8_t first=rcproam_vm_overlay_first_row;
    const uint8_t last=(uint8_t)(first+rcproam_vm_overlay_row_count);

    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++){
        const uint8_t fine=(rcproam_vm_band_rows==1u && row==0u)?0u:rcproam_vm.fine_x;
        uint8_t *d=&hot[(uint16_t)row*RCPROAM_VM_HOT_ROW_BYTES];
        if(rcproam_vm_analysis){
            uint8_t combo=0;
            for(uint8_t k=0;k<2;k++){
                uint8_t id=rcproam_vm_row_head[row*2u+k];
                uint16_t p;
                if(id&128u){ p=(uint16_t)(uintptr_t)(rbase+(uint16_t)(id&127u)*64u+1u); combo|=(uint8_t)(1u<<k); }
                else p=(uint16_t)(rcproam_vm_flash_tiles_base+1u);
                d[5u+k*2u]=(uint8_t)p; d[6u+k*2u]=(uint8_t)(p>>8);
            }
            uint16_t a=(uint16_t)(rcproam_vm_row_addr[row]+1u);
            d[9]=(uint8_t)a; d[10]=(uint8_t)(a>>8); d[11]=0; d[12]=combo;
            continue;
        }
        if(row<first || row>=last){
            uint16_t p0=(uint16_t)(rcproam_vm_flash_tiles_base+
                (uint16_t)rcproam_vm_row_head[(uint8_t)(row*2u)]*64u+fine+1u);
            uint16_t p1=(uint16_t)(rcproam_vm_flash_tiles_base+
                (uint16_t)rcproam_vm_row_head[(uint8_t)(row*2u+1u)]*64u+1u);
            uint16_t yp=(uint16_t)(uintptr_t)&stream[(uint8_t)(rcproam_vm_row_start[row]+2u)];
            uint16_t a=(uint16_t)(rcproam_vm_row_addr[row]+1u);
            uint8_t bank=row<rcproam_vm_band_rows?0u:rcproam_vm_map_bank;
            if(a==0) bank++;

            d[RCPROAM_VM_HOT_GAP]=fine?0xfeu:RCPROAM_VM_ROW_END;
            d[RCPROAM_VM_HOT_RAMOFF_LO]=0;
            d[RCPROAM_VM_HOT_RAMOFF_HI]=0;
            d[RCPROAM_VM_HOT_STREAM_LO]=(uint8_t)yp;
            d[RCPROAM_VM_HOT_STREAM_HI]=(uint8_t)(yp>>8);
            d[RCPROAM_VM_HOT_TILE0PTR_LO]=(uint8_t)p0;
            d[RCPROAM_VM_HOT_TILE0PTR_HI]=(uint8_t)(p0>>8);
            d[RCPROAM_VM_HOT_TILE1PTR_LO]=(uint8_t)p1;
            d[RCPROAM_VM_HOT_TILE1PTR_HI]=(uint8_t)(p1>>8);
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
                uint8_t bank=row<rcproam_vm_band_rows?0u:rcproam_vm_map_bank;
                if(a==0) bank++;

                d[RCPROAM_VM_HOT_GAP]=gap;
                d[RCPROAM_VM_HOT_RAMOFF_LO]=(uint8_t)roff;
                d[RCPROAM_VM_HOT_RAMOFF_HI]=(uint8_t)(roff>>8);
                d[RCPROAM_VM_HOT_STREAM_LO]=(uint8_t)yp;
                d[RCPROAM_VM_HOT_STREAM_HI]=(uint8_t)(yp>>8);
                d[RCPROAM_VM_HOT_TILE0PTR_LO]=(uint8_t)p0;
                d[RCPROAM_VM_HOT_TILE0PTR_HI]=(uint8_t)(p0>>8);
                d[RCPROAM_VM_HOT_TILE1PTR_LO]=(uint8_t)p1;
                d[RCPROAM_VM_HOT_TILE1PTR_HI]=(uint8_t)(p1>>8);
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
}
#endif

/* The assembly race builder tail-calls this unchanged analysis path. */
__attribute__((optimize("Os"),noinline)) void RcProAmVmBuildAnalysisEdges(void){
    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++) for(uint8_t k=0;k<2;k++){
        uint8_t id=rcproam_vm_row_head[row*2u+k];
        uint8_t color=0,*src=rcproam_vm_ram_tiles+(uint16_t)(id&127u)*64u;
        uint8_t *dst=rcproam_vm_edge_pixels+(uint16_t)row*16u+k;
        if(!(id&128u)) color=RCPROAM_VM_PGM_READ8((uintptr_t)&rcp_results_tiles[id]);
        for(uint8_t py=0;py<8;py++,src+=8,dst+=2) *dst=(id&128u)?*src:color;
    }
}
#if !defined(__AVR__) || !RCP_VM_ASM_BUILDERS
void RcProAmVmBuildEdgePixels(void){
    if(rcproam_vm_analysis){ RcProAmVmBuildAnalysisEdges(); return; }
    for(uint8_t row=0;row<RCPROAM_VM_SCAN_ROWS;row++){
        const uint8_t *d=&rcproam_vm_hot_rows[(uint16_t)row*RCPROAM_VM_HOT_ROW_BYTES];
        uint16_t p0=(uint16_t)d[RCPROAM_VM_HOT_TILE0PTR_LO] | ((uint16_t)d[RCPROAM_VM_HOT_TILE0PTR_HI]<<8);
        uint16_t p1=(uint16_t)d[RCPROAM_VM_HOT_TILE1PTR_LO] | ((uint16_t)d[RCPROAM_VM_HOT_TILE1PTR_HI]<<8);
        uint8_t combo=d[RCPROAM_VM_HOT_COMBO];
        p0--; p1--;
        for(uint8_t py=0;py<8u;py++){
            uint16_t a0=(uint16_t)(p0+(uint16_t)py*8u);
            uint16_t a1=(uint16_t)(p1+(uint16_t)py*8u);
            uint16_t e=((uint16_t)row*8u+py)*2u;
#ifdef __AVR__
            rcproam_vm_edge_pixels[e]=(combo&1u) ? *(const uint8_t *)(uintptr_t)a0 : RCPROAM_VM_PGM_READ8(a0);
            rcproam_vm_edge_pixels[e+1u]=(combo&2u) ? *(const uint8_t *)(uintptr_t)a1 : RCPROAM_VM_PGM_READ8(a1);
#else
            rcproam_vm_edge_pixels[e]=0u; rcproam_vm_edge_pixels[e+1u]=0u;
#endif
        }
    }
}
#endif

void RcProAmVmResetRamTiles(void){
    /* Single-frame scratch semantics: previous sprite positions are simply
     * forgotten. Both stream builders overwrite every row_start[] entry, so
     * clearing all 25 offsets here only burns foreground preparation cycles. */
    rcproam_vm_ram_tile_used=0;
}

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
    if(rcproam_vm_ram_tile_used>=RCPROAM_VM_RAM_TILES) return -1;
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
#if !defined(__AVR__) || !RCP_VM_ASM_BUILDERS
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
#endif

void RcProAmVmSelectScanRow(uint8_t source_row){
    uint16_t a=(uint16_t)(rcproam_vm_row_addr[source_row]+1u);
    uint8_t bank=source_row<rcproam_vm_band_rows?0u:rcproam_vm_map_bank;
    if(a==0) bank++;
    rcproam_vm_prearm_addr[0]=(uint8_t)a;
    rcproam_vm_prearm_addr[1]=(uint8_t)(a>>8);
    rcproam_vm_prearm_addr[2]=bank;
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
